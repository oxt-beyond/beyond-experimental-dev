/* Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

/* Background jobs, the engine's side.
 *
 * A script starts a job (run a command, read, write or copy a file, list a
 * folder) with a handler of the Background Jobs library
 * (extensions/libraries/async), which binds to the functions at the end of
 * this file by name. The job runs on another thread (async-core.cpp, which
 * knows nothing of the engine) while the script goes on, and the object
 * whose script started it is sent a message when it is done.
 *
 * Nothing of the engine is touched on those threads. All that a thread
 * does to the engine is to set a flag and post a notification (notify.cpp),
 * from the core's wake callback. The notification wakes the main thread's
 * wait, and it is on the main thread that each event of the core becomes a
 * pending message (OXTAsyncDrain): where the notification is dispatched, and
 * at the top of every pass of a wait (OXTAsyncPostPending, which
 * OXTUIDC::handlepending calls before it looks for the messages that are
 * due). So a job's message arrives where a message sent "in 0 seconds"
 * would: when the handlers that are running have finished, or while one of
 * them waits "with messages".
 *
 * An extension with native code of its own has two more things here, which
 * it binds to by name as the library does (the OXTAsyncNative functions): it
 * can have a function of its native code called on one of the jobs'
 * threads, and it can make a wake, which its own threads signal when they
 * have something for the script. The signal is all that such a thread does
 * to the engine, and it comes to the script as a message, as a job's end
 * does. "Native code that takes time, or has threads of its own" in
 * ide/Documentation/guides/Extending OXT.md is the account for an
 * extension's author.
 *
 * Nothing here changes what an existing script does: shell(), "open
 * process", "put URL" and the rest block as they always have. These are
 * new calls, behind a library whose handlers come last in the message
 * path. */

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "oxtio.h"

#include "globals.h"
#include "util.h"
#include "osspec.h"
#include "object.h"
#include "param.h"
#include "uidc.h"
#include "exec.h"
#include "scriptcontexts.h"
#include "files-settings.h"
#include "notify.h"
#include "securemode.h"
#include "module-engine.h"

#include "async.h"
#include "async-core.h"

#include <cstdlib>
#include <cstring>

#if defined(_ANDROID_MOBILE)
#include "mblandroidjava.h"
#endif

#include <atomic>

////////////////////////////////////////////////////////////////////////////////

/* How long the engine waits, as it quits, for the files that scripts gave
 * it to write: a write that is cut short loses what only memory had. A
 * disk that takes longer than this for what is left is not answering. */
static const unsigned int kOXTAsyncQuitWriteWaitMs = 120 * 1000;

/* And then for the threads to end, once every job has been told to stop
 * and every process has been killed */
static const unsigned int kOXTAsyncQuitThreadWaitMs = 2 * 1000;

/* CreateProcess's CREATE_NEW_CONSOLE, which shell() and "open process"
 * start their programs with (dskw32.cpp); windows.h is not included here.
 * Only Windows uses it: clang refuses a constant that nothing uses. */
#if defined(_WINDOWS)
static const uint32_t kOXTAsyncCreateNewConsole = 0x00000010;
#endif

////////////////////////////////////////////////////////////////////////////////
//
//  THE JOBS THAT ARE RUNNING
//

enum OXTAsyncJobKind
{
	kOXTAsyncJobKindRead,
	kOXTAsyncJobKindWrite,
	kOXTAsyncJobKindCopy,
	kOXTAsyncJobKindList,
	/* A command given to the shell: its output comes whole, as text */
	kOXTAsyncJobKindShell,
	/* A program that is talked to: its output comes as it is written */
	kOXTAsyncJobKindProcess,
	/* A function of an extension's native code */
	kOXTAsyncJobKindCall,
};

/* What the engine keeps for a job from its start to its last event. The
 * core is given the record's address as the job's context. */
struct OXTAsyncJobRecord
{
	OXTAsyncJobRecord *next = nullptr;
	OXTAsyncJobRecord *previous = nullptr;

	OXTAsyncJobId job = 0;
	OXTAsyncJobKind kind = kOXTAsyncJobKindRead;

	/* The object whose script started the job, which gets its messages,
	 * and the name of the message */
	OXTObjectHandle target;
	OXTNameRef message = nullptr;

	/* The bytes of a write, which the core reads on its thread without a
	 * copy: kept until the job is over */
	OXTDataRef borrowed = nullptr;
};

/* Every job that has not had its last event, newest first. The main
 * thread's, as is everything in this file but OXTAsyncWake. */
static OXTAsyncJobRecord *s_jobs = nullptr;

/* Set by the wake: the core has events to drain. It is what tells the
 * engine where no notification can be posted (in a browser, or while the
 * engine starts or quits): the next call of the library drains then. */
static std::atomic<bool> s_drain_wanted(false);

/* When the messages of the drain under way are due: now, or the time that
 * the pass of the wait which fetches them is working to, so that it
 * delivers them itself rather than leaving them to the next pass */
static real8 s_message_time = 0.0;

/* When the messages of the last drain that brought any are due: no later
 * drain's are due before them (OXTAsyncDrainAt) */
static real8 s_last_message_time = 0.0;

static void OXTAsyncRecordLink(OXTAsyncJobRecord *p_record)
{
	p_record->next = s_jobs;
	p_record->previous = nullptr;
	if (s_jobs != nullptr)
		s_jobs->previous = p_record;
	s_jobs = p_record;
}

static void OXTAsyncRecordUnlink(OXTAsyncJobRecord *p_record)
{
	if (p_record->previous != nullptr)
		p_record->previous->next = p_record->next;
	else if (s_jobs == p_record)
		s_jobs = p_record->next;
	if (p_record->next != nullptr)
		p_record->next->previous = p_record->previous;
	p_record->next = p_record->previous = nullptr;
}

static void OXTAsyncRecordDestroy(OXTAsyncJobRecord *p_record)
{
	if (p_record == nullptr)
		return;
	OXTValueRelease(p_record->message);
	OXTValueRelease(p_record->borrowed);
	delete p_record;
}

/* What the engine keeps for a wake while it exists. The core is given the
 * record's address as the wake's context. */
struct OXTAsyncWakeRecord
{
	OXTAsyncWakeRecord *next = nullptr;

	OXTAsyncWakeId wake = 0;

	/* The object whose script made the wake, which gets its message */
	OXTObjectHandle target;
	OXTNameRef message = nullptr;
};

/* Every wake there is, newest first. The main thread's. */
static OXTAsyncWakeRecord *s_wakes = nullptr;

static OXTAsyncWakeRecord *OXTAsyncWakeRecordFind(OXTAsyncWakeId p_wake)
{
	if (p_wake == 0)
		return nullptr;
	for (OXTAsyncWakeRecord *t_record = s_wakes; t_record != nullptr;
	     t_record = t_record->next)
		if (t_record->wake == p_wake)
			return t_record;
	return nullptr;
}

/* End a wake: its record, and the core's wake if that is still there (a
 * signal that comes later, with the number it had, does nothing) */
static void OXTAsyncWakeRecordDestroy(OXTAsyncWakeRecord *p_record)
{
	if (p_record == nullptr)
		return;
	for (OXTAsyncWakeRecord **t_link = &s_wakes; *t_link != nullptr;
	     t_link = &(*t_link)->next)
		if (*t_link == p_record)
		{
			*t_link = p_record->next;
			break;
		}
	if (p_record->wake != 0)
		OXTAsyncCoreWakeDestroy(p_record->wake);
	OXTValueRelease(p_record->message);
	delete p_record;
}

////////////////////////////////////////////////////////////////////////////////
//
//  FROM THE CORE'S EVENTS TO MESSAGES
//

/* What a script is told went wrong, in the words the engine's own file
 * commands put in the result where it has them */
static OXTStringRef OXTAsyncErrorText(OXTAsyncError p_error, OXTAsyncJobKind p_kind)
{
	switch (p_error)
	{
	case kOXTAsyncErrorNone:
		return kOXTEmptyString;
	case kOXTAsyncErrorCancelled:
		return OXTSTR("cancelled");
	case kOXTAsyncErrorOutOfMemory:
		return OXTSTR("out of memory");
	case kOXTAsyncErrorNotSupported:
		return OXTSTR("not supported");
	case kOXTAsyncErrorOpen:
		return OXTSTR("can't open file");
	case kOXTAsyncErrorRead:
		return OXTSTR("error reading file");
	case kOXTAsyncErrorWrite:
		return OXTSTR("error writing file");
	case kOXTAsyncErrorList:
		return OXTSTR("can't open folder");
	case kOXTAsyncErrorSpawn:
		return p_kind == kOXTAsyncJobKindShell ? OXTSTR("can't run shell")
		                                      : OXTSTR("can't run program");
	case kOXTAsyncErrorTooLarge:
		return OXTSTR("file too large");
	}
	return OXTSTR("error");
}

/* The event's bytes as a Data value, which takes them where it can (the
 * core allocates with malloc, as the engine's values do) */
static bool OXTAsyncEventData(OXTAsyncEvent& x_event, OXTDataRef& r_data)
{
	if (x_event.length == 0 || x_event.data == nullptr)
	{
		r_data = OXTValueRetain(kOXTEmptyData);
		return true;
	}
	if (!OXTDataCreateWithBytesAndRelease(
				reinterpret_cast<byte_t *>(x_event.data),
				(uindex_t)x_event.length, r_data))
		return false;
	x_event.data = nullptr;
	return true;
}

/* The output of a shell command as shell() gives it */
static bool OXTAsyncEventShellText(const OXTAsyncEvent& p_event, OXTStringRef& r_text)
{
	if (p_event.length == 0 || p_event.data == nullptr)
	{
		r_text = OXTValueRetain(kOXTEmptyString);
		return true;
	}

	return OXTS_shelltext(p_event.data, p_event.length, r_text);
}

/* A folder's listing as text. The names are as the system gave them:
 * UTF-8, but on Linux, where they are in the encoding of the locale, as
 * the engine's own listings take them. */
static bool OXTAsyncEventListingText(OXTAsyncEvent& x_event, OXTStringRef& r_text)
{
	if (x_event.length == 0 || x_event.data == nullptr)
	{
		r_text = OXTValueRetain(kOXTEmptyString);
		return true;
	}

#if defined(_LINUX)
	/* Every line of the listing ends with a line feed, which is where each
	 * name is ended for the conversion, and then put back. All of it at
	 * once first: it fails only if some name is not in the locale's
	 * encoding, and then each line is taken on its own, and such a name as
	 * native text (the engine's "files" gives up on the folder there). */
	char *t_bytes = x_event.data;
	size_t t_length = x_event.length;
	if (t_bytes[t_length - 1] != '\n')
		return false;

	t_bytes[t_length - 1] = '\0';
	OXTAutoStringRef t_whole;
	bool t_converted = strlen(t_bytes) == t_length - 1 &&
			OXTStringCreateWithSysString(t_bytes, &t_whole);
	t_bytes[t_length - 1] = '\n';
	if (t_converted)
		return OXTStringFormat(r_text, "%@\n", *t_whole);

	OXTAutoStringRef t_text;
	if (!OXTStringCreateMutable(0, &t_text))
		return false;
	for (size_t t_start = 0; t_start < t_length;)
	{
		size_t t_end = t_start;
		while (t_bytes[t_end] != '\n')
			t_end += 1;

		t_bytes[t_end] = '\0';
		OXTAutoStringRef t_line;
		bool t_line_converted =
				strlen(t_bytes + t_start) == t_end - t_start &&
				OXTStringCreateWithSysString(t_bytes + t_start, &t_line);
		t_bytes[t_end] = '\n';
		if (!t_line_converted &&
		    !OXTStringCreateWithNativeChars(
					reinterpret_cast<const char_t *>(t_bytes + t_start),
					(uindex_t)(t_end - t_start), &t_line))
			return false;

		if (!OXTStringAppend(*t_text, *t_line) ||
		    !OXTStringAppendChar(*t_text, '\n'))
			return false;
		t_start = t_end + 1;
	}
	return OXTStringCopy(*t_text, r_text);
#else
	return OXTStringCreateWithBytes(
			reinterpret_cast<const byte_t *>(x_event.data),
			(uindex_t)x_event.length, kOXTStringEncodingUTF8, false, r_text);
#endif
}

/* Queue a message for an object with these parameters, as a socket's
 * message is queued: it is delivered in its turn among the pending
 * messages. False if there is no memory. */
static bool OXTAsyncQueueMessage(OXTObject *p_target, OXTNameRef p_message,
                                OXTValueRef *p_values, unsigned int p_count)
{
	OXTParameter *t_first = nullptr;
	OXTParameter *t_last = nullptr;
	for (unsigned int i = 0; i < p_count; i++)
	{
		OXTParameter *t_parameter = new (nothrow) OXTParameter;
		if (t_parameter == nullptr)
		{
			while (t_first != nullptr)
			{
				OXTParameter *t_next = t_first->getnext();
				delete t_first;
				t_first = t_next;
			}
			return false;
		}
		t_parameter->setvalueref_argument(p_values[i]);
		if (t_last == nullptr)
			t_first = t_parameter;
		else
			t_last->setnext(t_parameter);
		t_last = t_parameter;
	}

	/* The queue owns the parameters from here */
	OXTscreen->addmessage(p_target, p_message, s_message_time, t_first);
	return true;
}

/* The job's message, with the job's number and three more parameters */
static bool OXTAsyncPostMessage(OXTAsyncJobRecord *p_record, OXTValueRef p_second,
                               OXTValueRef p_third, OXTValueRef p_fourth)
{
	OXTAutoNumberRef t_job;
	if (!OXTNumberCreateWithUnsignedInteger(p_record->job, &t_job))
		return false;

	OXTValueRef t_values[4] = {*t_job, p_second, p_third, p_fourth};
	return OXTAsyncQueueMessage(p_record->target.Get(), p_record->message,
	                           t_values, 4);
}

/* A wake's message: <message> pWake */
static bool OXTAsyncPostWake(OXTAsyncWakeRecord *p_record)
{
	OXTAutoNumberRef t_wake;
	if (!OXTNumberCreateWithUnsignedInteger(p_record->wake, &t_wake))
		return false;

	OXTValueRef t_values[1] = {*t_wake};
	return OXTAsyncQueueMessage(p_record->target.Get(), p_record->message,
	                           t_values, 1);
}

/* An event's message. p_event's data may be taken. */
static bool OXTAsyncPostEvent(OXTAsyncJobRecord *p_record, OXTAsyncEvent& x_event)
{
	OXTAutoNumberRef t_code;
	if (!OXTNumberCreateWithUnsignedInteger(x_event.code, &t_code))
		return false;

	if (p_record->kind == kOXTAsyncJobKindProcess)
	{
		/* <message> pJob, pEvent, pData, pCode */
		if (x_event.kind == kOXTAsyncEventData)
		{
			OXTAutoDataRef t_data;
			if (!OXTAsyncEventData(x_event, &t_data))
				return false;
			return OXTAsyncPostMessage(
					p_record,
					x_event.stream == 2 ? OXTSTR("error") : OXTSTR("output"),
					*t_data, kOXTZero);
		}

		switch (x_event.error)
		{
		case kOXTAsyncErrorNone:
			return OXTAsyncPostMessage(p_record, OXTSTR("exit"), kOXTEmptyString,
			                          *t_code);
		case kOXTAsyncErrorCancelled:
			return OXTAsyncPostMessage(p_record, OXTSTR("cancelled"),
			                          kOXTEmptyString, kOXTZero);
		default:
			return OXTAsyncPostMessage(
					p_record, OXTSTR("failed"),
					OXTAsyncErrorText(x_event.error, p_record->kind), *t_code);
		}
	}

	/* <message> pJob, pResult, pError, pCode. A job of these kinds has one
	 * event, its last. */
	if (x_event.kind != kOXTAsyncEventDone)
		return true;

	OXTAutoValueRef t_result;
	switch (p_record->kind)
	{
	case kOXTAsyncJobKindRead:
	{
		OXTAutoDataRef t_data;
		if (!OXTAsyncEventData(x_event, &t_data))
			return false;
		t_result = *t_data;
		break;
	}
	case kOXTAsyncJobKindList:
	{
		OXTAutoStringRef t_text;
		if (!OXTAsyncEventListingText(x_event, &t_text))
			return false;
		t_result = *t_text;
		break;
	}
	case kOXTAsyncJobKindShell:
	{
		OXTAutoStringRef t_text;
		if (!OXTAsyncEventShellText(x_event, &t_text))
			return false;
		t_result = *t_text;
		break;
	}
	default:
		t_result = kOXTEmptyString;
		break;
	}

	return OXTAsyncPostMessage(p_record, *t_result,
	                          OXTAsyncErrorText(x_event.error, p_record->kind),
	                          *t_code);
}

/* One event of the core, on the main thread */
static void OXTAsyncHandleEvent(void *p_context, OXTAsyncEvent& x_event)
{
	bool *t_posted = static_cast<bool *>(p_context);

	if (x_event.kind == kOXTAsyncEventWake)
	{
		OXTAsyncWakeRecord *t_wake =
				static_cast<OXTAsyncWakeRecord *>(x_event.context);
		if (t_wake == nullptr)
			return;

		/* An object that has been deleted has no use for its wakes: the
		 * first signal after that ends the wake */
		if (!t_wake->target.IsValid())
			OXTAsyncWakeRecordDestroy(t_wake);
		else if (OXTscreen != nullptr)
		{
			if (OXTAsyncPostWake(t_wake))
				*t_posted = true;
			else
				OXTErrorReset();
		}
		return;
	}

	OXTAsyncJobRecord *t_record =
			static_cast<OXTAsyncJobRecord *>(x_event.context);
	if (t_record == nullptr)
		return;

	/* An object that has been deleted has no messages coming: what its
	 * jobs still give is dropped, as its pending messages were */
	if (t_record->target.IsValid() && OXTscreen != nullptr)
	{
		/* Not having the memory for a message means it is not sent: there
		 * is no one to tell. The error that says so must not stay for the
		 * next handler to trip over. */
		if (OXTAsyncPostEvent(t_record, x_event))
			*t_posted = true;
		else
			OXTErrorReset();
	}

	if (x_event.kind == kOXTAsyncEventDone)
	{
		OXTAsyncRecordUnlink(t_record);
		OXTAsyncRecordDestroy(t_record);
	}
}

/* The time the pending messages go by */
static real8 OXTAsyncNow(void)
{
	return OXTscreen != nullptr ? OXTscreen->clocktime() : OXTS_time();
}

/* Turn what the core has queued into pending messages, due at p_time.
 * True if there were any.
 *
 * Never due before the messages of the drain before this one. The pending
 * messages are kept in order of their time, and a job's events must reach
 * the script in the order they came. A pass of a wait drains at the time it
 * read before it began (OXTAsyncPostPending), which can be earlier than the
 * "now" of a drain made since, where a notification was dispatched
 * (OXTAsyncDrain): the events this one brought were put before the ones
 * that came before them. A program's output that came in many pieces was
 * then put together in the wrong order now and then (the Background
 * Workers library's reply of 3 MB, its test TestALotOfData), and its
 * "exit" could come before the last of it. Such messages wait for the next
 * pass instead, as one sent "in 0 seconds" would. Unless the clock has
 * gone back past that time: then p_time is used, as before, rather than
 * every message being held until the clock is there again. */
static bool OXTAsyncDrainAt(real8 p_time)
{
	/* Before the drain: a wake that comes during it sets it again */
	s_drain_wanted.store(false);

	if (p_time < s_last_message_time && s_last_message_time <= OXTAsyncNow())
		p_time = s_last_message_time;

	bool t_posted = false;
	s_message_time = p_time;
	OXTAsyncCoreDrain(OXTAsyncHandleEvent, &t_posted);
	if (t_posted)
		s_last_message_time = p_time;
	return t_posted;
}

/* The same, outside a wait's own pass: the messages are due now */
static void OXTAsyncDrain(void)
{
	/* A wait that is under way has worked out how long to sleep without
	 * these messages: have it look again (what LCB's "post" does) */
	if (OXTAsyncDrainAt(OXTAsyncNow()))
		OXTEngineRunloopBreakWait();
}

/* Each pass of a wait, before it handles the pending messages that are due
 * at p_time: what the jobs have ended with since the last pass joins them.
 * One read of a flag when there is nothing, which is nearly always. The
 * wait works out how long to sleep after this, so it needs no waking. */
void OXTAsyncPostPending(double p_time)
{
	if (s_drain_wanted.load(std::memory_order_relaxed))
		OXTAsyncDrainAt(p_time);
}

#if defined(FEATURE_NOTIFY)
static void OXTAsyncDrainNotification(void *)
{
	OXTAsyncDrain();
}
#endif

/* The core's wake. ON ANY THREAD, with the core's lock held: only what is
 * safe there. Posting a notification is (it is how a socket's thread
 * reaches the engine), while the notifications exist: OXTAsyncFinalize ends
 * the wakes before they are finalized. "Safe": it runs where a script may. */
static void OXTAsyncWake(void *)
{
	s_drain_wanted.store(true);
#if defined(_ANDROID_MOBILE)
	/* The notification wakes the engine through Java, which a thread Java
	 * does not know cannot call. The jobs' threads are known to it, and
	 * OXTAsyncNativeWakeSignal sees that an extension's is; if it could not,
	 * the flag is left for the engine to find when it next looks. */
	if (OXTJavaGetThreadEnv() == nil)
		return;
#endif
#if defined(FEATURE_NOTIFY)
	if (OXTNotifyIsInitialized())
		OXTNotifyPush(OXTAsyncDrainNotification, nullptr, false, true);
#endif
}

#if defined(_ANDROID_MOBILE)
/* A thread that posts a notification on Android wakes the engine through
 * Java, so it has to be known to the Java machine while it runs */
static void OXTAsyncThreadStartedOrEnding(bool p_starting)
{
	if (p_starting)
		OXTJavaAttachCurrentThread();
	else
		OXTJavaDetachCurrentThread();
}
#endif

////////////////////////////////////////////////////////////////////////////////
//
//  STARTING AND STOPPING
//

static bool OXTAsyncThrow(const char *p_handler, const char *p_reason)
{
	OXTAutoStringRef t_message;
	if (!OXTStringFormat(&t_message, "%s: %s", p_handler, p_reason))
		return false;
	return OXTErrorThrowGeneric(*t_message);
}

static bool OXTAsyncEnsureStarted(void)
{
	if (OXTAsyncCoreIsInitialized())
		return true;

	OXTAsyncThreadCallback t_thread_callback = nullptr;
#if defined(_ANDROID_MOBILE)
	t_thread_callback = OXTAsyncThreadStartedOrEnding;
#endif
	return OXTAsyncCoreInitialize(OXTAsyncWake, nullptr, t_thread_callback);
}

/* What a call of the library does once its own work is done: where no
 * notification brings the events (see s_drain_wanted), they are fetched
 * here. In a browser a file job has run inside the call that started it,
 * so its message is queued before that call returns. */
static void OXTAsyncDrainIfWanted(void)
{
	if (s_drain_wanted.load())
		OXTAsyncDrain();
}

void OXTAsyncFinalize(void)
{
	if (!OXTAsyncCoreIsInitialized())
		return;

	/* What scripts gave to be written is written; the rest is dropped */
	OXTAsyncCoreFinishWrites(kOXTAsyncQuitWriteWaitMs);
	bool t_ended = OXTAsyncCoreFinalize(kOXTAsyncQuitThreadWaitMs);
	s_drain_wanted.store(false);

	while (s_jobs != nullptr)
	{
		OXTAsyncJobRecord *t_record = s_jobs;
		OXTAsyncRecordUnlink(t_record);
		/* A thread the system has not let go may still be reading the
		 * bytes it was given: they stay, for the little time that is left */
		if (!t_ended)
			t_record->borrowed = nullptr;
		OXTAsyncRecordDestroy(t_record);
	}

	/* The core has destroyed its wakes: a thread that signals one now, or
	 * at any time after, does nothing */
	while (s_wakes != nullptr)
		OXTAsyncWakeRecordDestroy(s_wakes);
}

/* The object that gets the messages of a job started now: the one whose
 * script is running ("me" in the handler that called the library) */
static OXTObject *OXTAsyncCallerObject(void)
{
	if (OXTScriptCaller::IsScript() && OXTScriptCaller::Get()->GetObject() != nullptr)
		return OXTScriptCaller::Get()->GetObject();

	/* Not from a script (a widget's own code, or a message that none has
	 * sent): as LCB's "post" chooses. Throws if there is none. */
	return OXTEngineCurrentContextObject();
}

enum OXTAsyncAccess
{
	kOXTAsyncAccessDisk,
	kOXTAsyncAccessProcess,
	/* Nothing a secure mode refuses: a function of code already loaded */
	kOXTAsyncAccessNone,
};

/* The first half of starting a job: the checks, and the record. nullptr
 * with an error thrown. */
static OXTAsyncJobRecord *OXTAsyncBegin(const char *p_handler,
                                      OXTAsyncJobKind p_kind,
                                      OXTAsyncAccess p_access,
                                      OXTStringRef p_message)
{
	/* As the engine's own commands are refused in a secure mode */
	if (p_access == kOXTAsyncAccessDisk && !OXTSecureModeCanAccessDisk())
	{
		OXTAsyncThrow(p_handler, "disk access is not allowed");
		return nullptr;
	}
	if (p_access == kOXTAsyncAccessProcess &&
	    !OXTSecureModeCanStartProcesses())
	{
		OXTAsyncThrow(p_handler, "running a process is not allowed");
		return nullptr;
	}

	if (OXTStringIsEmpty(p_message))
	{
		OXTAsyncThrow(p_handler, "no message to send when the job is done");
		return nullptr;
	}

	OXTObject *t_target = OXTAsyncCallerObject();
	if (t_target == nullptr)
		return nullptr;

	if (!OXTAsyncEnsureStarted())
	{
		OXTAsyncThrow(p_handler, "out of memory");
		return nullptr;
	}

	OXTAsyncJobRecord *t_record = new (nothrow) OXTAsyncJobRecord;
	if (t_record == nullptr || !OXTNameCreate(p_message, t_record->message))
	{
		OXTAsyncRecordDestroy(t_record);
		OXTErrorReset();
		OXTAsyncThrow(p_handler, "out of memory");
		return nullptr;
	}
	t_record->kind = p_kind;
	t_record->target = t_target->GetHandle();
	return t_record;
}

/* Give up a job that was begun and not started, with an error thrown */
static uint32_t OXTAsyncAbandon(OXTAsyncJobRecord *p_record, const char *p_handler,
                               const char *p_reason)
{
	OXTAsyncRecordDestroy(p_record);
	OXTErrorReset();
	OXTAsyncThrow(p_handler, p_reason);
	return 0;
}

/* The second half: p_job is what the core returned for the job */
static uint32_t OXTAsyncStarted(OXTAsyncJobRecord *p_record, const char *p_handler,
                               OXTAsyncJobId p_job)
{
	if (p_job == 0)
		return OXTAsyncAbandon(p_record, p_handler, "out of memory");

	p_record->job = p_job;
	OXTAsyncRecordLink(p_record);
	OXTAsyncDrainIfWanted();
	return p_job;
}

////////////////////////////////////////////////////////////////////////////////
//
//  PATHS AND STRINGS FOR THE SYSTEM
//

/* A string as the bytes the core takes: UTF-8 on Windows (it converts
 * them), on macOS and on Android, and the encoding of the locale elsewhere;
 * as the engine's own file code gives the system its paths on each. */
#if defined(_WINDOWS) || defined(_MACOSX) || defined(_ANDROID_MOBILE)
typedef OXTAutoStringRefAsUTF8String OXTAsyncSystemString;
#else
typedef OXTAutoStringRefAsSysString OXTAsyncSystemString;
#endif

enum OXTAsyncPathUse
{
	kOXTAsyncPathRead,
	kOXTAsyncPathWrite,
	kOXTAsyncPathFolder,
};

/* A path of a script as the system takes it, as OXTS_loadbinaryfile makes
 * one: absolute (the job runs later, when the defaultFolder may be
 * another), and in the system's own form */
static bool OXTAsyncResolvePath(OXTStringRef p_path, OXTAsyncPathUse p_use,
                               OXTStringRef& r_native)
{
	OXTAutoStringRef t_resolved;
	OXTAutoStringRef t_native;
	if (!OXTS_resolvepath(p_path, &t_resolved) ||
	    !OXTS_pathtonative(*t_resolved, &t_native))
		return false;

#if defined(_MACOSX)
	/* A file that an application's script looks for beside its engine is
	 * in the bundle's Resources/_MacOS (dskmac.cpp): reading finds it
	 * there, as opening a file to read does */
	extern bool OXTS_apply_redirect(OXTStringRef p_path, bool p_is_file,
	                               OXTStringRef& r_redirected);
	OXTAutoStringRef t_redirected;
	if (p_use == kOXTAsyncPathRead &&
	    OXTS_apply_redirect(*t_native, true, &t_redirected))
	{
		r_native = OXTValueRetain(*t_redirected);
		return true;
	}
#endif

	r_native = OXTValueRetain(*t_native);
	return true;
}

/* A list of strings for the system, ended by nullptr: a program's
 * arguments */
class OXTAsyncArguments
{
public:
	OXTAsyncArguments() = default;

	~OXTAsyncArguments()
	{
		for (uindex_t i = 0; i < m_count; i++)
			free(m_strings[i]);
		free(m_strings);
	}

	bool Append(OXTStringRef p_string)
	{
		/* (An empty string has no bytes to lock) */
		char *t_copy;
		if (OXTStringIsEmpty(p_string))
			t_copy = strdup("");
		else
		{
			OXTAsyncSystemString t_bytes;
			if (!t_bytes.Lock(p_string))
				return false;
			t_copy = strdup(*t_bytes);
		}
		if (t_copy == nullptr)
			return false;

		char **t_grown = static_cast<char **>(
				realloc(m_strings, (m_count + 2) * sizeof(char *)));
		if (t_grown == nullptr)
		{
			free(t_copy);
			return false;
		}
		m_strings = t_grown;
		m_strings[m_count++] = t_copy;
		m_strings[m_count] = nullptr;
		return true;
	}

	const char *const *Ptr(void) const
	{
		return m_strings;
	}

private:
	char **m_strings = nullptr;
	uindex_t m_count = 0;
};

/* The arguments a script gave for a program, as a list of strings: an
 * array with the keys 1 to N (or the List that such an array arrives as),
 * or text with an argument on each line. Empty is none. */
static bool OXTAsyncArgumentList(OXTValueRef p_arguments, OXTProperListRef& r_list,
                                const char *& r_wrong)
{
	OXTAutoProperListRef t_list;
	if (!OXTProperListCreateMutable(&t_list))
		return false;

	OXTExecContext ctxt(nil, nil, nil);

	if (p_arguments == nullptr ||
	    OXTValueGetTypeCode(p_arguments) == kOXTValueTypeCodeNull)
	{
		/* none */
	}
	else if (OXTValueGetTypeCode(p_arguments) == kOXTValueTypeCodeArray ||
	         OXTValueGetTypeCode(p_arguments) == kOXTValueTypeCodeProperList)
	{
		bool t_is_array =
				OXTValueGetTypeCode(p_arguments) == kOXTValueTypeCodeArray;
		uindex_t t_count;
		if (t_is_array)
		{
			OXTArrayRef t_array = static_cast<OXTArrayRef>(p_arguments);
			t_count = OXTArrayGetCount(t_array);
			if (t_count != 0 && !OXTArrayIsSequence(t_array))
			{
				r_wrong = "the arguments are not an array with the keys 1 to N";
				return false;
			}
		}
		else
			t_count = OXTProperListGetLength(
					static_cast<OXTProperListRef>(p_arguments));

		for (uindex_t i = 0; i < t_count; i++)
		{
			OXTValueRef t_element = nullptr;
			if (t_is_array)
			{
				if (!OXTArrayFetchValueAtIndex(
							static_cast<OXTArrayRef>(p_arguments),
							(index_t)(i + 1), t_element))
				{
					r_wrong = "the arguments are not an array with the keys 1 to N";
					return false;
				}
			}
			else
				t_element = OXTProperListFetchElementAtIndex(
						static_cast<OXTProperListRef>(p_arguments), i);

			OXTValueTypeCode t_code = OXTValueGetTypeCode(t_element);
			if (t_code == kOXTValueTypeCodeArray ||
			    t_code == kOXTValueTypeCodeProperList)
			{
				r_wrong = "an argument is an array";
				return false;
			}

			OXTAutoStringRef t_string;
			if (!ctxt.ConvertToString(t_element, &t_string) ||
			    !OXTProperListPushElementOntoBack(*t_list, *t_string))
				return false;
		}
	}
	else
	{
		OXTAutoStringRef t_text;
		if (!ctxt.ConvertToString(p_arguments, &t_text))
			return false;

		/* As the lines of a chunk expression: a line feed at the very end
		 * ends the last line and starts no other */
		uindex_t t_length = OXTStringGetLength(*t_text);
		if (t_length != 0 && OXTStringGetCharAtIndex(*t_text, t_length - 1) == '\n')
			t_length -= 1;
		for (uindex_t t_start = 0; t_start <= t_length && t_length != 0;)
		{
			uindex_t t_end;
			if (!OXTStringFirstIndexOfChar(*t_text, '\n', t_start,
			                              kOXTStringOptionCompareExact, t_end) ||
			    t_end > t_length)
				t_end = t_length;

			OXTAutoStringRef t_line;
			if (!OXTStringCopySubstring(*t_text,
			                           OXTRangeMakeMinMax(t_start, t_end),
			                           &t_line) ||
			    !OXTProperListPushElementOntoBack(*t_list, *t_line))
				return false;
			t_start = t_end + 1;
		}
	}

	return OXTProperListCopy(*t_list, r_list);
}

#if defined(_WINDOWS)
/* Add an argument to a command line so that the program's runtime gives it
 * back as it is here (the rules of CommandLineToArgvW: an argument with a
 * space or a quote in it goes in quotes, and a backslash counts only
 * before a quote) */
static bool OXTAsyncAppendQuotedArgument(OXTStringRef x_line, OXTStringRef p_argument)
{
	uindex_t t_length = OXTStringGetLength(p_argument);
	bool t_plain = t_length != 0;
	for (uindex_t i = 0; i < t_length && t_plain; i++)
	{
		unichar_t t_char = OXTStringGetCharAtIndex(p_argument, i);
		t_plain = t_char != ' ' && t_char != '\t' && t_char != '\n' &&
				t_char != '\v' && t_char != '"';
	}
	if (t_plain)
		return OXTStringAppend(x_line, p_argument);

	if (!OXTStringAppendChar(x_line, '"'))
		return false;
	for (uindex_t i = 0;; i++)
	{
		uindex_t t_backslashes = 0;
		while (i < t_length && OXTStringGetCharAtIndex(p_argument, i) == '\\')
		{
			i += 1;
			t_backslashes += 1;
		}

		/* Before the quote that ends the argument, or one inside it, each
		 * backslash is doubled so that the quote stays what it is */
		if (i == t_length)
			t_backslashes *= 2;
		else if (OXTStringGetCharAtIndex(p_argument, i) == '"')
			t_backslashes = t_backslashes * 2 + 1;
		for (uindex_t j = 0; j < t_backslashes; j++)
			if (!OXTStringAppendChar(x_line, '\\'))
				return false;

		if (i == t_length)
			break;
		if (!OXTStringAppendChar(x_line, OXTStringGetCharAtIndex(p_argument, i)))
			return false;
	}
	return OXTStringAppendChar(x_line, '"');
}
#endif

/* A job's number from what a script passed for it. 0, which is no job, for
 * anything that is not the number of one: a variable still empty because
 * no job was started is not an error to cancel. */
static OXTAsyncJobId OXTAsyncJobFromValue(OXTValueRef p_value)
{
	if (p_value == nullptr)
		return 0;

	real64_t t_number = 0.0;
	if (OXTValueGetTypeCode(p_value) == kOXTValueTypeCodeNumber)
		t_number = OXTNumberFetchAsReal(static_cast<OXTNumberRef>(p_value));
	else if (OXTValueGetTypeCode(p_value) == kOXTValueTypeCodeString ||
	         OXTValueGetTypeCode(p_value) == kOXTValueTypeCodeName ||
	         OXTValueGetTypeCode(p_value) == kOXTValueTypeCodeData)
	{
		OXTExecContext ctxt(nil, nil, nil);
		OXTAutoStringRef t_string;
		if (!ctxt.ConvertToString(p_value, &t_string) ||
		    !OXTU_stor8(*t_string, t_number))
		{
			OXTErrorReset();
			return 0;
		}
	}
	else
		return 0;

	if (!(t_number >= 1.0 && t_number <= 4294967295.0) ||
	    t_number != (real64_t)(OXTAsyncJobId)t_number)
		return 0;
	return (OXTAsyncJobId)t_number;
}

////////////////////////////////////////////////////////////////////////////////
//
//  WHAT THE LIBRARY BINDS TO
//

extern "C" OXT_DLLEXPORT_DEF uint32_t OXTAsyncJobsReadFile(OXTStringRef p_path, OXTStringRef p_message)
{
	static const char *kHandler = "asyncReadFile";
	OXTAsyncJobRecord *t_record = OXTAsyncBegin(
			kHandler, kOXTAsyncJobKindRead, kOXTAsyncAccessDisk, p_message);
	if (t_record == nullptr)
		return 0;

	OXTAutoStringRef t_native;
	OXTAsyncSystemString t_path;
	if (!OXTAsyncResolvePath(p_path, kOXTAsyncPathRead, &t_native) ||
	    !t_path.Lock(*t_native))
		return OXTAsyncAbandon(t_record, kHandler, "can't use that path");

	return OXTAsyncStarted(t_record, kHandler,
	                      OXTAsyncCoreReadFile(*t_path, t_record));
}

extern "C" OXT_DLLEXPORT_DEF uint32_t OXTAsyncJobsWriteFile(OXTStringRef p_path, OXTDataRef p_data, bool p_append, OXTStringRef p_message)
{
	const char *t_handler = p_append ? "asyncAppendFile" : "asyncWriteFile";
	OXTAsyncJobRecord *t_record = OXTAsyncBegin(
			t_handler, kOXTAsyncJobKindWrite, kOXTAsyncAccessDisk, p_message);
	if (t_record == nullptr)
		return 0;

	OXTAutoStringRef t_native;
	OXTAsyncSystemString t_path;
	if (!OXTAsyncResolvePath(p_path, kOXTAsyncPathWrite, &t_native) ||
	    !t_path.Lock(*t_native))
		return OXTAsyncAbandon(t_record, t_handler, "can't use that path");

	/* The job's thread reads the value's own bytes: a copy that nothing
	 * can change, which for a value that nothing can change is the value */
	if (!OXTDataCopy(p_data, t_record->borrowed))
		return OXTAsyncAbandon(t_record, t_handler, "out of memory");

	return OXTAsyncStarted(
			t_record, t_handler,
			OXTAsyncCoreWriteFile(*t_path, OXTDataGetBytePtr(t_record->borrowed),
			                     OXTDataGetLength(t_record->borrowed), p_append,
			                     t_record));
}

extern "C" OXT_DLLEXPORT_DEF uint32_t OXTAsyncJobsCopyFile(OXTStringRef p_from, OXTStringRef p_to, OXTStringRef p_message)
{
	static const char *kHandler = "asyncCopyFile";
	OXTAsyncJobRecord *t_record = OXTAsyncBegin(
			kHandler, kOXTAsyncJobKindCopy, kOXTAsyncAccessDisk, p_message);
	if (t_record == nullptr)
		return 0;

	OXTAutoStringRef t_native_from;
	OXTAutoStringRef t_native_to;
	OXTAsyncSystemString t_from;
	OXTAsyncSystemString t_to;
	if (!OXTAsyncResolvePath(p_from, kOXTAsyncPathRead, &t_native_from) ||
	    !OXTAsyncResolvePath(p_to, kOXTAsyncPathWrite, &t_native_to) ||
	    !t_from.Lock(*t_native_from) || !t_to.Lock(*t_native_to))
		return OXTAsyncAbandon(t_record, kHandler, "can't use that path");

	return OXTAsyncStarted(t_record, kHandler,
	                      OXTAsyncCoreCopyFile(*t_from, *t_to, t_record));
}

extern "C" OXT_DLLEXPORT_DEF uint32_t OXTAsyncJobsListFolder(OXTStringRef p_path, bool p_recursive, OXTStringRef p_message)
{
	static const char *kHandler = "asyncListFolder";
	OXTAsyncJobRecord *t_record = OXTAsyncBegin(
			kHandler, kOXTAsyncJobKindList, kOXTAsyncAccessDisk, p_message);
	if (t_record == nullptr)
		return 0;

	OXTAutoStringRef t_native;
	OXTAsyncSystemString t_path;
	if (!OXTAsyncResolvePath(p_path, kOXTAsyncPathFolder, &t_native) ||
	    !t_path.Lock(*t_native))
		return OXTAsyncAbandon(t_record, kHandler, "can't use that path");

	return OXTAsyncStarted(
			t_record, kHandler,
			OXTAsyncCoreListFolder(*t_path, p_recursive, t_record));
}

/* The command is run as shell() runs one on each system (dsklnx.cpp,
 * dskmac.cpp, dskw32.cpp), so that a script can change one call for the
 * other: by the shellCommand, which is given the command on its input (on
 * Windows, after "/C"), with its error output joined to its output. */
extern "C" OXT_DLLEXPORT_DEF uint32_t OXTAsyncJobsShell(OXTStringRef p_command, OXTStringRef p_message)
{
	static const char *kHandler = "asyncShell";
	OXTAsyncJobRecord *t_record = OXTAsyncBegin(
			kHandler, kOXTAsyncJobKindShell, kOXTAsyncAccessProcess, p_message);
	if (t_record == nullptr)
		return 0;

	/* Where no program can be run (Android, iOS, a browser) there is no
	 * shellCommand either: the job's message says "not supported", as the
	 * core's does for a program there (asyncProcessOpen), rather than the
	 * call failing with an error */
	if (OXTStringIsEmpty(OXTFilesProcessSettings() . shell_command) && OXTAsyncCoreCanStartProcesses())
		return OXTAsyncAbandon(t_record, kHandler, "no shell");

	OXTAsyncProcessOptions t_options;
	memset(&t_options, 0, sizeof(t_options));
	t_options.close_input = true;
	t_options.merge_error = true;
	t_options.stream = false;

#if defined(_WINDOWS)
	OXTAutoStringRef t_line;
	OXTAsyncSystemString t_line_bytes;
	if (!OXTStringFormat(&t_line, "%@ /C \"%@\"", OXTFilesProcessSettings() . shell_command, p_command) ||
	    !t_line_bytes.Lock(*t_line))
		return OXTAsyncAbandon(t_record, kHandler, "out of memory");

	t_options.command_line = *t_line_bytes;
	t_options.creation_flags = kOXTAsyncCreateNewConsole;
	t_options.hide_window = OXTFilesProcessSettings() . hide_console_windows;
#else
	OXTAsyncSystemString t_shell;
	OXTAutoStringRef t_input;
	OXTAsyncSystemString t_input_bytes;
	if (!t_shell.Lock(OXTFilesProcessSettings() . shell_command) ||
	    !OXTStringFormat(&t_input, "%@\n", p_command) ||
	    !t_input_bytes.Lock(*t_input))
		return OXTAsyncAbandon(t_record, kHandler, "out of memory");

	const char *t_arguments[3] = {*t_shell, "-s", nullptr};
	t_options.arguments = t_arguments;
	t_options.input = *t_input_bytes;
	t_options.input_length = strlen(*t_input_bytes);
#endif

	return OXTAsyncStarted(t_record, kHandler,
	                      OXTAsyncCoreStartProcess(t_options, t_record));
}

extern "C" OXT_DLLEXPORT_DEF uint32_t OXTAsyncJobsProcessOpen(OXTStringRef p_program, OXTValueRef p_arguments, OXTStringRef p_message)
{
	static const char *kHandler = "asyncProcessOpen";
	OXTAsyncJobRecord *t_record = OXTAsyncBegin(
			kHandler, kOXTAsyncJobKindProcess, kOXTAsyncAccessProcess, p_message);
	if (t_record == nullptr)
		return 0;

	if (OXTStringIsEmpty(p_program))
		return OXTAsyncAbandon(t_record, kHandler, "no program");

	OXTAutoProperListRef t_list;
	const char *t_wrong = nullptr;
	if (!OXTAsyncArgumentList(p_arguments, &t_list, t_wrong))
		return OXTAsyncAbandon(t_record, kHandler,
		                      t_wrong != nullptr ? t_wrong : "out of memory");

	/* A program named with a folder is a path as a script writes one. A
	 * bare name is looked for by the system, in PATH. */
	OXTAutoStringRef t_program;
	uindex_t t_slash;
	if (OXTStringFirstIndexOfChar(p_program, '/', 0, kOXTStringOptionCompareExact,
	                             t_slash))
	{
		if (!OXTAsyncResolvePath(p_program, kOXTAsyncPathWrite, &t_program))
			return OXTAsyncAbandon(t_record, kHandler, "can't use that path");
	}
	else
		t_program = p_program;

	OXTAsyncProcessOptions t_options;
	memset(&t_options, 0, sizeof(t_options));
	t_options.stream = true;

#if defined(_WINDOWS)
	/* Windows runs a batch file by handing the whole command line to
	 * cmd.exe, which reads it by rules of its own that no quoting here
	 * can make safe: an argument could become a command */
	if (OXTStringEndsWithCString(*t_program, (const char_t *)".bat",
	                            kOXTStringOptionCompareCaseless) ||
	    OXTStringEndsWithCString(*t_program, (const char_t *)".cmd",
	                            kOXTStringOptionCompareCaseless))
		return OXTAsyncAbandon(t_record, kHandler,
		                      "a batch file is run with asyncShell");
	uindex_t t_quote;
	if (OXTStringFirstIndexOfChar(*t_program, '"', 0,
	                             kOXTStringOptionCompareExact, t_quote))
		return OXTAsyncAbandon(t_record, kHandler, "can't use that path");

	OXTAutoStringRef t_line;
	if (!OXTStringCreateMutable(0, &t_line) ||
	    !OXTStringAppendChar(*t_line, '"') ||
	    !OXTStringAppend(*t_line, *t_program) ||
	    !OXTStringAppendChar(*t_line, '"'))
		return OXTAsyncAbandon(t_record, kHandler, "out of memory");
	for (uindex_t i = 0; i < OXTProperListGetLength(*t_list); i++)
		if (!OXTStringAppendChar(*t_line, ' ') ||
		    !OXTAsyncAppendQuotedArgument(
					*t_line, static_cast<OXTStringRef>(
									 OXTProperListFetchElementAtIndex(*t_list, i))))
			return OXTAsyncAbandon(t_record, kHandler, "out of memory");

	OXTAsyncSystemString t_line_bytes;
	if (!t_line_bytes.Lock(*t_line))
		return OXTAsyncAbandon(t_record, kHandler, "out of memory");

	/* As "open process" starts a program: in a console of its own, which
	 * the hideConsoleWindows hides */
	t_options.command_line = *t_line_bytes;
	t_options.creation_flags = kOXTAsyncCreateNewConsole;
	t_options.hide_window = OXTFilesProcessSettings() . hide_console_windows;
#else
	OXTAsyncArguments t_arguments;
	if (!t_arguments.Append(*t_program))
		return OXTAsyncAbandon(t_record, kHandler, "out of memory");
	for (uindex_t i = 0; i < OXTProperListGetLength(*t_list); i++)
		if (!t_arguments.Append(static_cast<OXTStringRef>(
					OXTProperListFetchElementAtIndex(*t_list, i))))
			return OXTAsyncAbandon(t_record, kHandler, "out of memory");
	t_options.arguments = t_arguments.Ptr();
#endif

	return OXTAsyncStarted(t_record, kHandler,
	                      OXTAsyncCoreStartProcess(t_options, t_record));
}

extern "C" OXT_DLLEXPORT_DEF bool OXTAsyncJobsProcessWrite(OXTValueRef p_job, OXTDataRef p_data)
{
	bool t_written = OXTAsyncCoreProcessWrite(
			OXTAsyncJobFromValue(p_job), OXTDataGetBytePtr(p_data),
			OXTDataGetLength(p_data));
	OXTAsyncDrainIfWanted();
	return t_written;
}

extern "C" OXT_DLLEXPORT_DEF bool OXTAsyncJobsProcessCloseInput(OXTValueRef p_job)
{
	bool t_closed = OXTAsyncCoreProcessCloseInput(OXTAsyncJobFromValue(p_job));
	OXTAsyncDrainIfWanted();
	return t_closed;
}

extern "C" OXT_DLLEXPORT_DEF bool OXTAsyncJobsCancel(OXTValueRef p_job)
{
	bool t_cancelled = OXTAsyncCoreCancel(OXTAsyncJobFromValue(p_job));
	OXTAsyncDrainIfWanted();
	return t_cancelled;
}

/* A Background Workers worker asks to end as soon as the process that
 * started it does, however that ends (see OXTAsyncCoreEndWithParent). The
 * number is a process's, read as a job's number is. */
extern "C" OXT_DLLEXPORT_DEF bool OXTAsyncJobsEndWithParent(OXTValueRef p_parent)
{
	OXTAsyncJobId t_parent = OXTAsyncJobFromValue(p_parent);
	if (t_parent == 0)
		return false;
	return OXTAsyncCoreEndWithParent(t_parent);
}

/* A worker of the Background Workers library is the engine started with
 * OXT_WORKER set to 1 and OXT_WORKER_PARENT to the process that started
 * it, and ends with that process from the start (X_open calls this),
 * whether or not the worker loads the Background Jobs library, which a
 * worker started from a stack on the desktop does not: asyncEndWithParent
 * then never ran, and a busy worker outlived a stack that crashed or was
 * killed. Nothing else sets the two, so no other engine notices. */
void OXTAsyncEndWithParentIfWorker(void)
{
	const char *t_worker = getenv("OXT_WORKER");
	const char *t_parent = getenv("OXT_WORKER_PARENT");
	if (t_worker == nullptr || strcmp(t_worker, "1") != 0 ||
	    t_parent == nullptr || *t_parent == '\0')
		return;
	char *t_end = nullptr;
	unsigned long long t_number = strtoull(t_parent, &t_end, 10);
	if (t_end == t_parent || *t_end != '\0' || t_number == 0)
		return;
	OXTAsyncCoreEndWithParent(static_cast<uint64_t>(t_number));
}

extern "C" OXT_DLLEXPORT_DEF void OXTAsyncJobsStatus(OXTValueRef p_job, OXTStringRef& r_status)
{
	OXTAsyncJobId t_job = OXTAsyncJobFromValue(p_job);
	OXTAsyncStatus t_status = OXTAsyncCoreStatus(t_job);

	/* Over, with its last event still in the core: fetched now, so that a
	 * job that is neither waiting nor running has its last message queued
	 * (or has had it), which is all a script needs to tell apart */
	if (t_status == kOXTAsyncStatusFinished)
	{
		OXTAsyncDrain();
		t_status = OXTAsyncCoreStatus(t_job);
	}
	else
		OXTAsyncDrainIfWanted();

	switch (t_status)
	{
	case kOXTAsyncStatusQueued:
		r_status = OXTValueRetain(OXTSTR("queued"));
		break;
	case kOXTAsyncStatusRunning:
		r_status = OXTValueRetain(OXTSTR("running"));
		break;
	default:
		r_status = OXTValueRetain(kOXTEmptyString);
		break;
	}
}

extern "C" OXT_DLLEXPORT_DEF void OXTAsyncJobsProgress(OXTValueRef p_job, OXTStringRef& r_progress)
{
	OXTAsyncDrainIfWanted();
	uint64_t t_done = 0;
	uint64_t t_total = 0;
	if (!OXTAsyncCoreProgress(OXTAsyncJobFromValue(p_job), t_done, t_total) ||
	    !OXTStringFormat(r_progress, "%llu,%llu", (unsigned long long)t_done,
	                    (unsigned long long)t_total))
	{
		OXTErrorReset();
		r_progress = OXTValueRetain(kOXTEmptyString);
	}
}

/* The numbers of the jobs that have not had their last message queued, one
 * to a line, oldest first */
extern "C" OXT_DLLEXPORT_DEF void OXTAsyncJobsList(OXTStringRef& r_jobs)
{
	OXTAsyncDrainIfWanted();

	OXTAutoStringRef t_jobs;
	bool t_success = OXTStringCreateMutable(0, &t_jobs);

	OXTAsyncJobRecord *t_oldest = s_jobs;
	while (t_oldest != nullptr && t_oldest->next != nullptr)
		t_oldest = t_oldest->next;
	for (OXTAsyncJobRecord *t_record = t_oldest;
	     t_success && t_record != nullptr; t_record = t_record->previous)
		t_success = OXTStringAppendFormat(
				*t_jobs, t_record->previous != nullptr ? "%u\n" : "%u",
				(unsigned int)t_record->job);

	if (!t_success || !OXTStringCopy(*t_jobs, r_jobs))
	{
		OXTErrorReset();
		r_jobs = OXTValueRetain(kOXTEmptyString);
	}
}

////////////////////////////////////////////////////////////////////////////////
//
//  WHAT AN EXTENSION WITH NATIVE CODE BINDS TO
//
// For an extension whose native code would otherwise hold the engine up, or
// has threads of its own. Bound by name with "<builtin>", as the functions
// above are; on the main thread, bar OXTAsyncNativeWakeSignal.

/* Call a function of native code, void (*)(void *), with p_context on
 * another thread. The object whose script is running is sent
 * "<message> pJob, empty, pError, 0" when it has returned (pError is
 * "cancelled" if the call was cancelled before it was made, or else empty).
 * Returns the job's number, which the library's asyncCancel and asyncStatus
 * take, or 0 with an error thrown.
 *
 * The function must not touch the engine: no value, no handler, no call of
 * the engine but OXTAsyncNativeWakeSignal. What p_context points to must stay
 * until the message. In a browser, where there are no threads, the function
 * is called before this returns. */
extern "C" OXT_DLLEXPORT_DEF uint32_t OXTAsyncNativeCall(void *p_function, void *p_context, OXTStringRef p_message)
{
	static const char *kHandler = "MCAsyncNativeCall";
	if (p_function == nullptr)
	{
		OXTAsyncThrow(kHandler, "no function to call");
		return 0;
	}

	OXTAsyncJobRecord *t_record = OXTAsyncBegin(
			kHandler, kOXTAsyncJobKindCall, kOXTAsyncAccessNone, p_message);
	if (t_record == nullptr)
		return 0;

	return OXTAsyncStarted(
			t_record, kHandler,
			OXTAsyncCoreCall(reinterpret_cast<OXTAsyncNativeFunction>(p_function),
			                p_context, t_record));
}

/* Make a wake: the object whose script is running is sent "<message> pWake"
 * after the wake has been signalled, once for however many signals came
 * since the message was last queued. Returns the wake's number (never 0), or
 * 0 with an error thrown. A wake lasts until it is deleted, its object is
 * deleted, or the engine quits. */
extern "C" OXT_DLLEXPORT_DEF uint32_t OXTAsyncNativeWakeCreate(OXTStringRef p_message)
{
	static const char *kHandler = "MCAsyncNativeWakeCreate";
	if (OXTStringIsEmpty(p_message))
	{
		OXTAsyncThrow(kHandler, "no message to send when the wake is signalled");
		return 0;
	}

	OXTObject *t_target = OXTAsyncCallerObject();
	if (t_target == nullptr)
		return 0;

	if (!OXTAsyncEnsureStarted())
	{
		OXTAsyncThrow(kHandler, "out of memory");
		return 0;
	}

	OXTAsyncWakeRecord *t_record = new (nothrow) OXTAsyncWakeRecord;
	if (t_record == nullptr || !OXTNameCreate(p_message, t_record->message))
	{
		OXTAsyncWakeRecordDestroy(t_record);
		OXTErrorReset();
		OXTAsyncThrow(kHandler, "out of memory");
		return 0;
	}
	t_record->target = t_target->GetHandle();

	t_record->wake = OXTAsyncCoreWakeCreate(t_record);
	if (t_record->wake == 0)
	{
		OXTAsyncWakeRecordDestroy(t_record);
		OXTAsyncThrow(kHandler, "too many wakes");
		return 0;
	}

	t_record->next = s_wakes;
	s_wakes = t_record;
	OXTAsyncDrainIfWanted();
	return t_record->wake;
}

/* Delete a wake: no message of it is queued after this (one already queued
 * is still delivered), and signalling it does nothing. False if there is no
 * such wake. */
extern "C" OXT_DLLEXPORT_DEF bool OXTAsyncNativeWakeDelete(uint32_t p_wake)
{
	OXTAsyncWakeRecord *t_record = OXTAsyncWakeRecordFind(p_wake);
	if (t_record == nullptr)
		return false;
	OXTAsyncWakeRecordDestroy(t_record);
	return true;
}

/* Signal a wake. ON ANY THREAD, AT ANY TIME: it is what an extension's
 * native code calls from a thread of its own, with what
 * OXTAsyncNativeWakeContext gave for the wake. It takes a lock for a moment,
 * allocates nothing, waits for nothing and touches no value of the engine.
 * A wake that has been deleted, or any other pointer, does nothing. */
extern "C" OXT_DLLEXPORT_DEF void OXTAsyncNativeWakeSignal(void *p_wake_context)
{
	OXTAsyncWakeId t_wake = static_cast<OXTAsyncWakeId>(
			reinterpret_cast<uintptr_t>(p_wake_context));

#if defined(_ANDROID_MOBILE)
	/* The engine is woken through Java (OXTAsyncWake), which has to know
	 * the thread for as long as that takes */
	bool t_attached = false;
	if (OXTJavaGetThreadEnv() == nil)
		t_attached = OXTJavaAttachCurrentThread() != nil;
#endif

	OXTAsyncCoreWakeSignal(t_wake);

#if defined(_ANDROID_MOBILE)
	if (t_attached)
		OXTJavaDetachCurrentThread();
#endif
}

/* The address of OXTAsyncNativeWakeSignal, a void (*)(void *), for an
 * extension to give its native code: the engine's functions are found by
 * name from an extension's Builder code on every platform, and from native
 * code on few */
extern "C" OXT_DLLEXPORT_DEF void *OXTAsyncNativeWakeFunction(void)
{
	return reinterpret_cast<void *>(OXTAsyncNativeWakeSignal);
}

/* What to call that function with to signal p_wake. Not an address:
 * nothing is to be read from it, or freed. */
extern "C" OXT_DLLEXPORT_DEF void *OXTAsyncNativeWakeContext(uint32_t p_wake)
{
	return reinterpret_cast<void *>(static_cast<uintptr_t>(p_wake));
}
