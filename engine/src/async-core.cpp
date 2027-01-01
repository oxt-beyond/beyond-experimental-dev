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

/* Background jobs, the part that runs off the main thread: see async-core.h.
 *
 * How it is put together:
 *
 * - One Core holds everything, behind one lock. It is counted, and every
 *   thread holds a count, so that a thread the system has not let go of
 *   when the engine quits (a read from a share that stopped answering)
 *   finds the Core still there when it comes back, sees that it is shut
 *   down, and ends.
 * - A file job waits in a queue for one of a few threads, made as they are
 *   first needed. A process has a thread of its own, which waits on its
 *   pipes: it never blocks in a read or a write, so it can always be told
 *   to stop.
 * - A process is STARTED on the main thread, inside the call that asks for
 *   it. The engine starts its own processes there too (shell, open
 *   process), so no two starts overlap and neither hands the other's pipes
 *   to its child.
 * - What a job did is queued as events and the main thread is woken once
 *   for however many there are. A job's Done event is allocated when the
 *   job is made, so that the end of a job can always be told.
 *
 * Nothing here uses the C++ library's containers, threads or locks
 * (docs/development/C++-features.md); the engine's own values are out of
 * bounds too (async-core.h says why). */

#include "async-core-system.h"

namespace OXTAsync
{

////////////////////////////////////////////////////////////////////////////////
//
//  THREADS
//

void
ThreadRun(ThreadStart *p_start)
{
	ThreadStart t_start = *p_start;
	free(p_start);

	if (t_start.callback != nullptr)
		t_start.callback(true);
	t_start.entry(t_start.argument);
	if (t_start.callback != nullptr)
		t_start.callback(false);
}

/* Start a thread that nothing joins: it ends when its entry returns. */
bool
ThreadCreate(ThreadEntry p_entry, void *p_argument,
             OXTAsyncThreadCallback p_callback)
{
	ThreadStart *t_start =
			static_cast<ThreadStart *>(malloc(sizeof(ThreadStart)));
	if (t_start == nullptr)
		return false;
	t_start->entry = p_entry;
	t_start->argument = p_argument;
	t_start->callback = p_callback;

	if (!ThreadBegin(t_start))
	{
		free(t_start);
		return false;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////
//
//  A BUFFER THAT GROWS
//

void
BufferInit(Buffer& x_buffer)
{
	x_buffer.bytes = nullptr;
	x_buffer.length = 0;
	x_buffer.capacity = 0;
}

void
BufferFree(Buffer& x_buffer)
{
	free(x_buffer.bytes);
	BufferInit(x_buffer);
}

/* Make room for p_extra more bytes. False if there is no memory, or the
 * buffer would be more than a job can give. */
bool
BufferReserve(Buffer& x_buffer, size_t p_extra)
{
	if (p_extra > kOXTAsyncDataLimit ||
	    x_buffer.length > kOXTAsyncDataLimit - p_extra)
		return false;

	size_t t_needed = x_buffer.length + p_extra;
	if (t_needed <= x_buffer.capacity)
		return true;

	size_t t_capacity = x_buffer.capacity < 4096 ? 4096 : x_buffer.capacity;
	while (t_capacity < t_needed)
	{
		if (t_capacity > (size_t)-1 / 2)
		{
			t_capacity = t_needed;
			break;
		}
		t_capacity *= 2;
	}

	char *t_bytes = static_cast<char *>(realloc(x_buffer.bytes, t_capacity));
	if (t_bytes == nullptr)
	{
		/* Doubling asked for more than there is: ask for what is needed */
		t_capacity = t_needed;
		t_bytes = static_cast<char *>(realloc(x_buffer.bytes, t_capacity));
		if (t_bytes == nullptr)
			return false;
	}
	x_buffer.bytes = t_bytes;
	x_buffer.capacity = t_capacity;
	return true;
}

bool
BufferAppend(Buffer& x_buffer, const void *p_bytes, size_t p_length)
{
	if (p_length == 0)
		return true;
	if (!BufferReserve(x_buffer, p_length))
		return false;
	memcpy(x_buffer.bytes + x_buffer.length, p_bytes, p_length);
	x_buffer.length += p_length;
	return true;
}

/* Hand the buffer's bytes over, cut to their length (nullptr if empty) */
char *
BufferTake(Buffer& x_buffer, size_t& r_length)
{
	char *t_bytes = x_buffer.bytes;
	r_length = x_buffer.length;
	if (r_length == 0)
	{
		free(t_bytes);
		t_bytes = nullptr;
	}
	else if (x_buffer.capacity - r_length > r_length / 8)
	{
		char *t_cut = static_cast<char *>(realloc(t_bytes, r_length));
		if (t_cut != nullptr)
			t_bytes = t_cut;
	}
	BufferInit(x_buffer);
	return t_bytes;
}

////////////////////////////////////////////////////////////////////////////////
//
//  THE CORE, ITS JOBS AND ITS EVENTS
//

/* The main thread's, and only its */
static Core *s_core = nullptr;

#if defined(__EMSCRIPTEN__)
static unsigned int s_thread_limits[kPoolCount] = {0, 0};
#else
static unsigned int s_thread_limits[kPoolCount] = {4, 8};
#endif

static void ProcessFree(Process *p_process);

void
CoreRelease(Core *p_core)
{
	if (p_core->references.fetch_sub(1) == 1)
		delete p_core;
}

static Job *
JobCreate(JobKind p_kind, void *p_context)
{
	Job *t_job = new (std::nothrow) Job;
	if (t_job == nullptr)
		return nullptr;

	t_job->references.store(1);
	t_job->id = 0;
	t_job->kind = p_kind;
	t_job->context = p_context;
	t_job->cancelled.store(false);
	t_job->path = nullptr;
	t_job->other_path = nullptr;
	t_job->bytes = nullptr;
	t_job->length = 0;
	t_job->append = false;
	t_job->recursive = false;
	t_job->function = nullptr;
	t_job->function_context = nullptr;
	t_job->process = nullptr;
	t_job->pool = kPoolFiles;
	t_job->table_next = nullptr;
	t_job->queue_next = nullptr;
	t_job->status = kOXTAsyncStatusNone;
	t_job->done = 0;
	t_job->total = 0;

	t_job->done_event =
			static_cast<QueuedEvent *>(calloc(1, sizeof(QueuedEvent)));
	if (t_job->done_event == nullptr)
	{
		delete t_job;
		return nullptr;
	}
	return t_job;
}

void
JobRelease(Job *p_job)
{
	if (p_job->references.fetch_sub(1) != 1)
		return;

	free(p_job->path);
	free(p_job->other_path);
	free(p_job->done_event);
	if (p_job->process != nullptr)
		ProcessFree(p_job->process);
	delete p_job;
}

/* With the lock held */
static Job *
JobFind(Core *p_core, OXTAsyncJobId p_id)
{
	if (p_id == 0)
		return nullptr;
	for (Job *t_job = p_core->table[p_id & (kOXTAsyncTableSize - 1)];
	     t_job != nullptr; t_job = t_job->table_next)
	{
		if (t_job->id == p_id)
			return t_job;
	}
	return nullptr;
}

/* With the lock held: give the job its number and put it in the table,
 * which holds the count the job was made with */
static void
JobRegister(Core *p_core, Job *p_job)
{
	do
	{
		p_core->last_id += 1;
	}
	while (p_core->last_id == 0 || JobFind(p_core, p_core->last_id) != nullptr);

	p_job->id = p_core->last_id;
	Job*& t_slot = p_core->table[p_job->id & (kOXTAsyncTableSize - 1)];
	p_job->table_next = t_slot;
	t_slot = p_job;
}

/* With the lock held: take the job out of the table. The caller has the
 * table's count to release. */
static void
JobUnregister(Core *p_core, Job *p_job)
{
	Job **t_link = &p_core->table[p_job->id & (kOXTAsyncTableSize - 1)];
	while (*t_link != nullptr && *t_link != p_job)
		t_link = &(*t_link)->table_next;
	if (*t_link == p_job)
		*t_link = p_job->table_next;
	p_job->table_next = nullptr;
	p_job->status = kOXTAsyncStatusNone;
}

/* With the lock held: wake the main thread, unless it has been woken and
 * has not drained since */
static void
CoreWake(Core *p_core)
{
	if (!p_core->wake_sent && p_core->wake != nullptr)
	{
		p_core->wake_sent = true;
		p_core->wake(p_core->wake_context);
	}
}

/* With the lock held: queue an event and wake the main thread */
static void
EventQueue(Core *p_core, QueuedEvent *p_event)
{
	p_event->next = nullptr;
	if (p_core->events_last != nullptr)
		p_core->events_last->next = p_event;
	else
		p_core->events_first = p_event;
	p_core->events_last = p_event;

	CoreWake(p_core);
}

/* End a job: queue its Done event. p_data is handed over. On any thread. */
static void
JobFinish(Core *p_core, Job *p_job, OXTAsyncError p_error, uint32_t p_code,
          char *p_data, size_t p_length)
{
	p_core->lock.Enter();

	QueuedEvent *t_event = p_job->done_event;
	p_job->done_event = nullptr;
	p_job->status = kOXTAsyncStatusFinished;

	if (t_event == nullptr || p_core->shutdown)
	{
		/* Shut down: there is no one to tell */
		p_core->lock.Leave();
		free(t_event);
		free(p_data);
		return;
	}

	t_event->event.job = p_job->id;
	t_event->event.context = p_job->context;
	t_event->event.kind = kOXTAsyncEventDone;
	t_event->event.stream = 0;
	t_event->event.data = p_data;
	t_event->event.length = p_length;
	t_event->event.error = p_error;
	t_event->event.code = p_code;
	EventQueue(p_core, t_event);

	p_core->lock.Leave();
}

void
JobSetProgress(Core *p_core, Job *p_job, uint64_t p_done, uint64_t p_total)
{
	p_core->lock.Enter();
	p_job->done = p_done;
	p_job->total = p_total;
	p_core->lock.Leave();
}

bool
OutcomeFail(Outcome& r_outcome, OXTAsyncError p_error, uint32_t p_code)
{
	r_outcome.error = p_error;
	r_outcome.code = p_code;
	return false;
}

////////////////////////////////////////////////////////////////////////////////
//
//  FILE JOBS
//

static void
ListEntriesFree(ListEntries& x_list)
{
	for (size_t i = 0; i < x_list.count; i++)
		free(x_list.entries[i].name);
	free(x_list.entries);
	x_list.entries = nullptr;
	x_list.count = 0;
	x_list.capacity = 0;
}

/* Takes p_name, also when it fails */
bool
ListEntriesAdd(ListEntries& x_list, char *p_name, bool p_folder, bool p_enter)
{
	if (p_name == nullptr)
		return false;
	if (x_list.count == x_list.capacity)
	{
		size_t t_capacity = x_list.capacity == 0 ? 64 : x_list.capacity * 2;
		ListEntry *t_entries = static_cast<ListEntry *>(
				realloc(x_list.entries, t_capacity * sizeof(ListEntry)));
		if (t_entries == nullptr)
		{
			free(p_name);
			return false;
		}
		x_list.entries = t_entries;
		x_list.capacity = t_capacity;
	}
	x_list.entries[x_list.count].name = p_name;
	x_list.entries[x_list.count].folder = p_folder;
	x_list.entries[x_list.count].enter = p_enter;
	x_list.count += 1;
	return true;
}

static int
ListEntryCompare(const void *p_left, const void *p_right)
{
	return strcmp(static_cast<const ListEntry *>(p_left)->name,
	              static_cast<const ListEntry *>(p_right)->name);
}

/* Folders inside folders are listed by a function that calls itself, this
 * deep at most: a deeper folder is listed and not entered */
static const unsigned int kOXTAsyncListDepthLimit = 256;

struct ListState
{
	Core *core;
	Job *job;
	Buffer listing;
	uint64_t count;
};

/* List p_folder, whose path from the folder asked for is p_prefix (empty,
 * or ending in '/'). Only the folder asked for (p_depth 0) fails the job
 * when it cannot be read: a folder inside it that cannot (no permission, or
 * gone since it was listed) is in the listing with nothing after it. */
static bool
ListFolderWalk(ListState& x_state, const PathChar *p_folder,
               const char *p_prefix, unsigned int p_depth, Outcome& r_outcome)
{
	ListEntries t_entries = {nullptr, 0, 0};
	uint32_t t_code = 0;
	bool t_no_memory = false;
	if (!ListFolderRead(p_folder, t_entries, t_code, t_no_memory))
	{
		ListEntriesFree(t_entries);
		if (t_no_memory)
			return OutcomeFail(r_outcome, kOXTAsyncErrorOutOfMemory, 0);
		if (p_depth == 0)
			return OutcomeFail(r_outcome, kOXTAsyncErrorList, t_code);
		return true;
	}

	if (t_entries.count > 1)
		qsort(t_entries.entries, t_entries.count, sizeof(ListEntry),
		      ListEntryCompare);

	size_t t_prefix_length = strlen(p_prefix);
	bool t_success = true;
	for (size_t i = 0; t_success && i < t_entries.count; i++)
	{
		const ListEntry& t_entry = t_entries.entries[i];

		if (x_state.job->cancelled.load())
		{
			t_success = OutcomeFail(r_outcome, kOXTAsyncErrorCancelled, 0);
			break;
		}

		size_t t_name_length = strlen(t_entry.name);
		if (!BufferAppend(x_state.listing, p_prefix, t_prefix_length) ||
		    !BufferAppend(x_state.listing, t_entry.name, t_name_length) ||
		    !BufferAppend(x_state.listing, t_entry.folder ? "/\n" : "\n",
		                  t_entry.folder ? 2 : 1))
		{
			/* No memory, or a listing larger than a value can hold */
			t_success = OutcomeFail(r_outcome,
			                        x_state.listing.length > kOXTAsyncDataLimit / 2
			                                ? kOXTAsyncErrorTooLarge
			                                : kOXTAsyncErrorOutOfMemory, 0);
			break;
		}

		x_state.count += 1;
		if ((x_state.count & 255) == 0)
			JobSetProgress(x_state.core, x_state.job, x_state.count, 0);

		if (!x_state.job->recursive || !t_entry.enter ||
		    p_depth + 1 >= kOXTAsyncListDepthLimit)
			continue;

		PathChar *t_child = ListFolderChild(p_folder, t_entry.name);
		char *t_child_prefix = static_cast<char *>(
				malloc(t_prefix_length + t_name_length + 2));
		if (t_child == nullptr || t_child_prefix == nullptr)
		{
			free(t_child);
			free(t_child_prefix);
			t_success = OutcomeFail(r_outcome, kOXTAsyncErrorOutOfMemory, 0);
			break;
		}
		memcpy(t_child_prefix, p_prefix, t_prefix_length);
		memcpy(t_child_prefix + t_prefix_length, t_entry.name, t_name_length);
		t_child_prefix[t_prefix_length + t_name_length] = '/';
		t_child_prefix[t_prefix_length + t_name_length + 1] = '\0';

		t_success = ListFolderWalk(x_state, t_child, t_child_prefix,
		                           p_depth + 1, r_outcome);

		free(t_child);
		free(t_child_prefix);
	}

	ListEntriesFree(t_entries);
	return t_success;
}

static void
RunListFolder(Core *p_core, Job *p_job, Outcome& r_outcome)
{
	ListState t_state;
	t_state.core = p_core;
	t_state.job = p_job;
	BufferInit(t_state.listing);
	t_state.count = 0;

	if (ListFolderWalk(t_state, p_job->path, "", 0, r_outcome))
	{
		JobSetProgress(p_core, p_job, t_state.count, 0);
		r_outcome.data = BufferTake(t_state.listing, r_outcome.length);
	}
	else
		BufferFree(t_state.listing);
}

/* Run a job of a pool to its end, on whatever thread */
static void
RunQueuedJob(Core *p_core, Job *p_job)
{
	Outcome t_outcome = {kOXTAsyncErrorNone, 0, nullptr, 0};

	/* Cancelled while it waited */
	if (p_job->cancelled.load())
		t_outcome.error = kOXTAsyncErrorCancelled;
	else
	{
		switch (p_job->kind)
		{
		case kJobRead:
			RunReadFile(p_core, p_job, t_outcome);
			break;
		case kJobWrite:
			if (p_job->append)
				p_core->append_lock.Enter();
			RunWriteFile(p_core, p_job, t_outcome);
			if (p_job->append)
				p_core->append_lock.Leave();
			break;
		case kJobCopy:
			RunCopyFile(p_core, p_job, t_outcome);
			break;
		case kJobList:
			RunListFolder(p_core, p_job, t_outcome);
			break;
		case kJobCall:
			p_job->function(p_job->function_context);
			break;
		case kJobProcess:
			break;
		}
	}

	JobFinish(p_core, p_job, t_outcome.error, t_outcome.code, t_outcome.data,
	          t_outcome.length);
}

/* With the lock held: the next job that waits in a pool, or nullptr */
static Job *
QueuePop(Pool *p_pool)
{
	Job *t_job = p_pool->queue_first;
	if (t_job == nullptr)
		return nullptr;
	p_pool->queue_first = t_job->queue_next;
	if (p_pool->queue_first == nullptr)
		p_pool->queue_last = nullptr;
	p_pool->queue_length -= 1;
	t_job->queue_next = nullptr;
	return t_job;
}

/* With the lock held: a thread is ending */
void
ThreadEnded(Core *p_core)
{
	p_core->threads -= 1;
	p_core->ended.Broadcast();
}

/* What a pool's thread is started with: the thread frees it */
struct PoolThreadStart
{
	Core *core;
	Pool *pool;
};

static void
PoolThread(void *p_argument)
{
	PoolThreadStart *t_start = static_cast<PoolThreadStart *>(p_argument);
	Core *t_core = t_start->core;
	Pool *t_pool = t_start->pool;
	free(t_start);

	t_core->lock.Enter();
	for (;;)
	{
		while (!t_core->shutdown && t_pool->queue_first == nullptr)
			t_pool->work.Wait(t_core->lock);
		if (t_core->shutdown)
			break;

		Job *t_job = QueuePop(t_pool);
		t_job->status = kOXTAsyncStatusRunning;
		t_pool->threads_busy += 1;
		t_core->lock.Leave();

		RunQueuedJob(t_core, t_job);
		JobRelease(t_job);

		t_core->lock.Enter();
		t_pool->threads_busy -= 1;
	}
	t_pool->threads -= 1;
	ThreadEnded(t_core);
	t_core->lock.Leave();

	CoreRelease(t_core);
}

/* Put a new job in the table and in its pool's queue, and see that a
 * thread will take it; without threads, run it here. Takes the job. */
static OXTAsyncJobId
QueuedJobStart(Job *p_job, unsigned int p_pool)
{
	Core *t_core = s_core;
	Pool *t_pool = &t_core->pools[p_pool];

	/* Before the lock: a thread is given this, and frees it */
	PoolThreadStart *t_start = static_cast<PoolThreadStart *>(
			malloc(sizeof(PoolThreadStart)));

	t_core->lock.Enter();

	JobRegister(t_core, p_job);
	OXTAsyncJobId t_id = p_job->id;
	p_job->status = kOXTAsyncStatusQueued;
	p_job->pool = p_pool;

	/* The queue's count, which the thread that runs the job releases */
	p_job->references.fetch_add(1);
	if (t_pool->queue_last != nullptr)
		t_pool->queue_last->queue_next = p_job;
	else
		t_pool->queue_first = p_job;
	t_pool->queue_last = p_job;
	t_pool->queue_length += 1;

	/* A thread for the job, when every thread there is has a job to take
	 * or to finish. (To ask instead whether a thread is waiting would count
	 * one thread for every job queued before it has woken: six jobs asked
	 * for together were then run one after another.) */
	if (t_start != nullptr &&
	    t_pool->queue_length > t_pool->threads - t_pool->threads_busy &&
	    t_pool->threads < t_pool->thread_limit)
	{
		t_start->core = t_core;
		t_start->pool = t_pool;
		t_core->references.fetch_add(1);
		if (ThreadCreate(PoolThread, t_start, t_core->thread_callback))
		{
			t_pool->threads += 1;
			t_core->threads += 1;
			t_start = nullptr;
		}
		else
			t_core->references.fetch_sub(1);
	}

	bool t_here = t_pool->threads == 0;
	if (!t_here)
		t_pool->work.Signal();

	t_core->lock.Leave();

	free(t_start);

	while (t_here)
	{
		t_core->lock.Enter();
		Job *t_job = QueuePop(t_pool);
		if (t_job != nullptr)
			t_job->status = kOXTAsyncStatusRunning;
		t_core->lock.Leave();
		if (t_job == nullptr)
			break;

		RunQueuedJob(t_core, t_job);
		JobRelease(t_job);
	}

	return t_id;
}

////////////////////////////////////////////////////////////////////////////////
//
//  WAKES
//

/* The wakes are not the core's. A thread of some library may signal one at
 * any time, when there may be no core to ask, so they are in a table that
 * is never freed, behind a lock that is never destroyed (it is made with
 * the first core, on the main thread). That lock is taken before the
 * core's, never after it. */

enum
{
	kWakeIndexBits = 8,
	kWakeLimit = 1 << kWakeIndexBits,
};

struct Wake
{
	/* 0 while the entry is free. The entry's index is in the low bits and
	 * the count of the wakes it has been in the rest, so that the number of
	 * a wake that was destroyed names no later one. */
	OXTAsyncWakeId id;
	uint32_t uses;
	void *context;
	/* Signalled, with its event not yet given */
	bool signalled;
};

static Wake s_wakes[kWakeLimit];
static std::atomic<Lock *> s_wake_lock(nullptr);
/* Behind the wake lock: the core whose main thread the signals wake, and
 * how many wakes are signalled */
static Core *s_wake_core = nullptr;
static unsigned int s_wakes_signalled = 0;

/* With the wake lock held */
static Wake *
WakeFind(OXTAsyncWakeId p_id)
{
	if (p_id == 0)
		return nullptr;
	Wake *t_wake = &s_wakes[p_id & (kWakeLimit - 1)];
	return t_wake->id == p_id ? t_wake : nullptr;
}

////////////////////////////////////////////////////////////////////////////////
//
//  PROCESSES
//

#if OXTASYNC_PROCESSES

static Process *
ProcessCreate(const OXTAsyncProcessOptions& p_options)
{
	Process *t_process = static_cast<Process *>(calloc(1, sizeof(Process)));
	if (t_process == nullptr)
		return nullptr;

	t_process->stream = p_options.stream;
	t_process->merge = p_options.merge_error;
	t_process->input_open = true;
	t_process->close_input = p_options.close_input;

	if (p_options.input_length > 0)
	{
		t_process->input =
				static_cast<char *>(malloc(p_options.input_length));
		if (t_process->input == nullptr)
		{
			free(t_process);
			return nullptr;
		}
		memcpy(t_process->input, p_options.input, p_options.input_length);
		t_process->input_length = p_options.input_length;
		t_process->input_capacity = p_options.input_length;
	}

	ProcessClear(t_process);
	return t_process;
}

static void
ProcessFree(Process *p_process)
{
	free(p_process->input);
	free(p_process);
}

/* Queue output of the process as a Data event. It joins the event before
 * it in the queue where that is of the same job and stream and not yet
 * large. False if there is no memory. On the process's thread. */
static bool
ProcessPostData(Core *p_core, Job *p_job, int p_stream, const char *p_bytes,
                size_t p_length)
{
	Process *t_process = p_job->process;

	p_core->lock.Enter();
	if (p_core->shutdown)
	{
		p_core->lock.Leave();
		return true;
	}
	QueuedEvent *t_last = p_core->events_last;
	if (t_last != nullptr && t_last->event.kind == kOXTAsyncEventData &&
	    t_last->event.job == p_job->id && t_last->event.stream == p_stream &&
	    t_last->event.length + p_length <= kOXTAsyncDataEventLimit)
	{
		char *t_grown = static_cast<char *>(
				realloc(t_last->event.data, t_last->event.length + p_length));
		if (t_grown != nullptr)
		{
			memcpy(t_grown + t_last->event.length, p_bytes, p_length);
			t_last->event.data = t_grown;
			t_last->event.length += p_length;
			t_process->waiting += p_length;
			p_core->lock.Leave();
			return true;
		}
	}
	p_core->lock.Leave();

	QueuedEvent *t_event =
			static_cast<QueuedEvent *>(calloc(1, sizeof(QueuedEvent)));
	char *t_data = static_cast<char *>(malloc(p_length));
	if (t_event == nullptr || t_data == nullptr)
	{
		free(t_event);
		free(t_data);
		return false;
	}
	memcpy(t_data, p_bytes, p_length);

	t_event->event.job = p_job->id;
	t_event->event.context = p_job->context;
	t_event->event.kind = kOXTAsyncEventData;
	t_event->event.stream = p_stream;
	t_event->event.data = t_data;
	t_event->event.length = p_length;

	p_core->lock.Enter();
	if (p_core->shutdown)
	{
		p_core->lock.Leave();
		free(t_data);
		free(t_event);
		return true;
	}
	t_process->waiting += p_length;
	EventQueue(p_core, t_event);
	p_core->lock.Leave();
	return true;
}

void
ProcessOutputTake(ProcessOutput& x_output, int p_stream, const char *p_bytes,
                  size_t p_length)
{
	if (x_output.failed || p_length == 0)
		return;

	x_output.total += p_length;
	JobSetProgress(x_output.core, x_output.job, x_output.total, 0);

	if (x_output.job->process->stream)
	{
		if (!ProcessPostData(x_output.core, x_output.job, p_stream, p_bytes,
		                     p_length))
			x_output.failed = true;
	}
	else if (!BufferAppend(x_output.gathered[p_stream - 1], p_bytes, p_length))
		x_output.failed = true;
}

/* p_may_write: the thread is not in the middle of a write */
void
ProcessTurnBegin(Core *p_core, Process *p_process, bool p_may_write,
                 char *p_write_buffer, ProcessTurn& r_turn)
{
	p_core->lock.Enter();

	r_turn.write_length = 0;
	if (p_process->input_open && p_may_write &&
	    p_process->input_length > p_process->input_offset)
	{
		r_turn.write_length =
				p_process->input_length - p_process->input_offset;
		if (r_turn.write_length > kOXTAsyncPipeChunk)
			r_turn.write_length = kOXTAsyncPipeChunk;
		memcpy(p_write_buffer, p_process->input + p_process->input_offset,
		       r_turn.write_length);
	}

	r_turn.close_input = p_process->input_open && p_process->close_input &&
			p_may_write && r_turn.write_length == 0;

	r_turn.throttled = p_process->stream &&
			p_process->waiting > kOXTAsyncHighWater;
	p_process->throttled = r_turn.throttled;

	p_core->lock.Leave();
}

/* p_written bytes of the queue's front reached the process */
void
ProcessInputWritten(Core *p_core, Process *p_process, size_t p_written)
{
	p_core->lock.Enter();
	p_process->input_offset += p_written;
	if (p_process->input_offset >= p_process->input_length)
	{
		p_process->input_offset = 0;
		p_process->input_length = 0;
	}
	p_core->lock.Leave();
}

/* The input is closed: nothing more is taken for it */
void
ProcessInputClosed(Core *p_core, Process *p_process)
{
	p_core->lock.Enter();
	p_process->input_open = false;
	p_process->input_offset = 0;
	p_process->input_length = 0;
	p_core->lock.Leave();
}

/* End the process's job, with what it wrote */
void
ProcessFinish(ProcessOutput& x_output, uint32_t p_exit_code)
{
	Job *t_job = x_output.job;

	char *t_data = nullptr;
	size_t t_length = 0;
	if (!x_output.failed && !t_job->process->stream)
	{
		/* The error output after the output */
		if (BufferAppend(x_output.gathered[0], x_output.gathered[1].bytes,
		                 x_output.gathered[1].length))
			t_data = BufferTake(x_output.gathered[0], t_length);
		else
			x_output.failed = true;
	}
	BufferFree(x_output.gathered[0]);
	BufferFree(x_output.gathered[1]);

	OXTAsyncError t_error = kOXTAsyncErrorNone;
	if (t_job->cancelled.load())
		t_error = kOXTAsyncErrorCancelled;
	else if (x_output.failed)
		t_error = kOXTAsyncErrorOutOfMemory;

	JobFinish(x_output.core, t_job, t_error, p_exit_code, t_data, t_length);
}

#else  // !OXTASYNC_PROCESSES

static void
ProcessFree(Process *)
{
}

#endif

}  // namespace OXTAsync

using namespace OXTAsync;

////////////////////////////////////////////////////////////////////////////////
//
//  THE MAIN THREAD'S CALLS
//

bool
OXTAsyncCoreInitialize(OXTAsyncWakeCallback p_wake, void *p_context,
                      OXTAsyncThreadCallback p_thread)
{
	if (s_core != nullptr)
		return false;

	Core *t_core = new (std::nothrow) Core;
	if (t_core == nullptr)
		return false;

	t_core->references.store(1);
	t_core->shutdown = false;
	t_core->wake = p_wake;
	t_core->wake_context = p_context;
	t_core->wake_sent = false;
	t_core->thread_callback = p_thread;
	for (unsigned int i = 0; i < kOXTAsyncTableSize; i++)
		t_core->table[i] = nullptr;
	t_core->last_id = 0;
	for (unsigned int i = 0; i < kPoolCount; i++)
	{
		t_core->pools[i].queue_first = nullptr;
		t_core->pools[i].queue_last = nullptr;
		t_core->pools[i].threads = 0;
		t_core->pools[i].queue_length = 0;
		t_core->pools[i].threads_busy = 0;
		t_core->pools[i].thread_limit = s_thread_limits[i];
	}
	t_core->threads = 0;
	t_core->events_first = nullptr;
	t_core->events_last = nullptr;

	/* The lock of the wakes, made once and kept for good: a thread may
	 * signal a wake long after this core has gone */
	Lock *t_wake_lock = s_wake_lock.load();
	if (t_wake_lock == nullptr)
	{
		t_wake_lock = new (std::nothrow) Lock;
		if (t_wake_lock == nullptr)
		{
			delete t_core;
			return false;
		}
		s_wake_lock.store(t_wake_lock);
	}
	t_wake_lock->Enter();
	s_wake_core = t_core;
	t_wake_lock->Leave();

	s_core = t_core;
	return true;
}

bool
OXTAsyncCoreIsInitialized(void)
{
	return s_core != nullptr;
}

bool
OXTAsyncThreadStart(void (*p_entry)(void *), void *p_argument)
{
	return ThreadCreate(p_entry, p_argument, nullptr);
}

bool
OXTAsyncCoreFinishWrites(unsigned int p_wait_ms)
{
	Core *t_core = s_core;
	if (t_core == nullptr)
		return true;

	t_core->lock.Enter();
	uint64_t t_until = NowMs() + p_wait_ms;
	bool t_finished;
	for (;;)
	{
		t_finished = true;
		for (unsigned int i = 0; i < kOXTAsyncTableSize && t_finished; i++)
			for (Job *t_job = t_core->table[i]; t_job != nullptr;
			     t_job = t_job->table_next)
				if (t_job->kind == kJobWrite &&
				    (t_job->status == kOXTAsyncStatusQueued ||
				     t_job->status == kOXTAsyncStatusRunning))
				{
					t_finished = false;
					break;
				}

		uint64_t t_now = NowMs();
		if (t_finished || t_now >= t_until)
			break;

		/* Nothing signals the end of one job: look again in a moment (the
		 * wait gives up the lock meanwhile) */
		uint64_t t_left = t_until - t_now;
		t_core->ended.WaitFor(t_core->lock,
		                      t_left < 10 ? (unsigned int)t_left : 10);
	}
	t_core->lock.Leave();
	return t_finished;
}

bool
OXTAsyncCoreFinalize(unsigned int p_wait_ms)
{
	Core *t_core = s_core;
	if (t_core == nullptr)
		return true;
	s_core = nullptr;

	/* The wakes first: once the lock is let go, no thread that signals one
	 * is in this core, or will be */
	Lock *t_wake_lock = s_wake_lock.load();
	if (t_wake_lock != nullptr)
	{
		t_wake_lock->Enter();
		s_wake_core = nullptr;
		s_wakes_signalled = 0;
		for (unsigned int i = 0; i < kWakeLimit; i++)
		{
			s_wakes[i].id = 0;
			s_wakes[i].context = nullptr;
			s_wakes[i].signalled = false;
		}
		t_wake_lock->Leave();
	}

	t_core->lock.Enter();

	t_core->shutdown = true;
	t_core->wake = nullptr;

	/* The jobs that never got a thread */
	Job *t_dropped = nullptr;
	for (unsigned int i = 0; i < kPoolCount; i++)
	{
		for (Job *t_job = QueuePop(&t_core->pools[i]); t_job != nullptr;
		     t_job = QueuePop(&t_core->pools[i]))
		{
			t_job->queue_next = t_dropped;
			t_dropped = t_job;
		}
	}

	/* Every job that runs is told to stop, and every process is killed
	 * here and now: its thread may not get to run again before the engine
	 * has gone */
	for (unsigned int i = 0; i < kOXTAsyncTableSize; i++)
	{
		for (Job *t_job = t_core->table[i]; t_job != nullptr;
		     t_job = t_job->table_next)
		{
			t_job->cancelled.store(true);
#if OXTASYNC_PROCESSES
			if (t_job->process != nullptr)
			{
				ProcessKill(t_job->process);
				ProcessWake(t_job->process);
			}
#endif
		}
	}

	for (unsigned int i = 0; i < kPoolCount; i++)
		t_core->pools[i].work.Broadcast();

	uint64_t t_until = NowMs() + p_wait_ms;
	while (t_core->threads > 0)
	{
		uint64_t t_now = NowMs();
		if (t_now >= t_until)
			break;
		t_core->ended.WaitFor(t_core->lock, (unsigned int)(t_until - t_now));
	}
	bool t_all_ended = t_core->threads == 0;

	QueuedEvent *t_events = t_core->events_first;
	t_core->events_first = nullptr;
	t_core->events_last = nullptr;

	Job *t_jobs = nullptr;
	for (unsigned int i = 0; i < kOXTAsyncTableSize; i++)
	{
		while (t_core->table[i] != nullptr)
		{
			Job *t_job = t_core->table[i];
			t_core->table[i] = t_job->table_next;
			t_job->table_next = t_jobs;
			t_job->status = kOXTAsyncStatusNone;
			t_jobs = t_job;
		}
	}

	t_core->lock.Leave();

	while (t_events != nullptr)
	{
		QueuedEvent *t_event = t_events;
		t_events = t_event->next;
		free(t_event->event.data);
		free(t_event);
	}
	while (t_dropped != nullptr)
	{
		Job *t_job = t_dropped;
		t_dropped = t_job->queue_next;
		t_job->queue_next = nullptr;
		JobRelease(t_job);
	}
	while (t_jobs != nullptr)
	{
		Job *t_job = t_jobs;
		t_jobs = t_job->table_next;
		t_job->table_next = nullptr;
		JobRelease(t_job);
	}

	CoreRelease(t_core);
	return t_all_ended;
}

void
OXTAsyncCoreSetThreadLimit(unsigned int p_limit)
{
	for (unsigned int i = 0; i < kPoolCount; i++)
		s_thread_limits[i] = p_limit;
	if (s_core != nullptr)
	{
		s_core->lock.Enter();
		for (unsigned int i = 0; i < kPoolCount; i++)
			s_core->pools[i].thread_limit = p_limit;
		s_core->lock.Leave();
	}
}

OXTAsyncJobId
OXTAsyncCoreReadFile(const char *p_path, void *p_context)
{
	if (s_core == nullptr || p_path == nullptr)
		return 0;

	Job *t_job = JobCreate(kJobRead, p_context);
	if (t_job == nullptr)
		return 0;
	t_job->path = PathCopy(p_path);
	if (t_job->path == nullptr)
	{
		JobRelease(t_job);
		return 0;
	}
	return QueuedJobStart(t_job, kPoolFiles);
}

OXTAsyncJobId
OXTAsyncCoreWriteFile(const char *p_path, const void *p_bytes, size_t p_length,
                     bool p_append, void *p_context)
{
	if (s_core == nullptr || p_path == nullptr ||
	    (p_bytes == nullptr && p_length != 0))
		return 0;

	Job *t_job = JobCreate(kJobWrite, p_context);
	if (t_job == nullptr)
		return 0;
	t_job->path = PathCopy(p_path);
	if (t_job->path == nullptr)
	{
		JobRelease(t_job);
		return 0;
	}
	t_job->bytes = p_bytes;
	t_job->length = p_length;
	t_job->append = p_append;
	return QueuedJobStart(t_job, kPoolFiles);
}

OXTAsyncJobId
OXTAsyncCoreCopyFile(const char *p_from, const char *p_to, void *p_context)
{
	if (s_core == nullptr || p_from == nullptr || p_to == nullptr)
		return 0;

	Job *t_job = JobCreate(kJobCopy, p_context);
	if (t_job == nullptr)
		return 0;
	t_job->path = PathCopy(p_from);
	t_job->other_path = PathCopy(p_to);
	if (t_job->path == nullptr || t_job->other_path == nullptr)
	{
		JobRelease(t_job);
		return 0;
	}
	return QueuedJobStart(t_job, kPoolFiles);
}

OXTAsyncJobId
OXTAsyncCoreListFolder(const char *p_path, bool p_recursive, void *p_context)
{
	if (s_core == nullptr || p_path == nullptr)
		return 0;

	Job *t_job = JobCreate(kJobList, p_context);
	if (t_job == nullptr)
		return 0;
	t_job->path = PathCopy(p_path);
	if (t_job->path == nullptr)
	{
		JobRelease(t_job);
		return 0;
	}
	t_job->recursive = p_recursive;
	return QueuedJobStart(t_job, kPoolFiles);
}

OXTAsyncJobId
OXTAsyncCoreCall(OXTAsyncNativeFunction p_function, void *p_function_context,
                void *p_context)
{
	if (s_core == nullptr || p_function == nullptr)
		return 0;

	Job *t_job = JobCreate(kJobCall, p_context);
	if (t_job == nullptr)
		return 0;
	t_job->function = p_function;
	t_job->function_context = p_function_context;
	return QueuedJobStart(t_job, kPoolCalls);
}

OXTAsyncWakeId
OXTAsyncCoreWakeCreate(void *p_context)
{
	Lock *t_lock = s_wake_lock.load();
	if (s_core == nullptr || t_lock == nullptr)
		return 0;

	OXTAsyncWakeId t_id = 0;
	t_lock->Enter();
	for (unsigned int i = 0; i < kWakeLimit && t_id == 0; i++)
	{
		Wake *t_wake = &s_wakes[i];
		if (t_wake->id != 0)
			continue;

		/* Never 0, so that no wake's number is */
		t_wake->uses = (t_wake->uses + 1) &
				((1u << (32 - kWakeIndexBits)) - 1);
		if (t_wake->uses == 0)
			t_wake->uses = 1;
		t_wake->id = (t_wake->uses << kWakeIndexBits) | i;
		t_wake->context = p_context;
		t_wake->signalled = false;
		t_id = t_wake->id;
	}
	t_lock->Leave();
	return t_id;
}

bool
OXTAsyncCoreWakeDestroy(OXTAsyncWakeId p_wake)
{
	Lock *t_lock = s_wake_lock.load();
	if (t_lock == nullptr)
		return false;

	t_lock->Enter();
	Wake *t_wake = WakeFind(p_wake);
	if (t_wake != nullptr)
	{
		if (t_wake->signalled)
			s_wakes_signalled -= 1;
		t_wake->id = 0;
		t_wake->context = nullptr;
		t_wake->signalled = false;
	}
	t_lock->Leave();
	return t_wake != nullptr;
}

void
OXTAsyncCoreWakeSignal(OXTAsyncWakeId p_wake)
{
	Lock *t_lock = s_wake_lock.load();
	if (t_lock == nullptr)
		return;

	t_lock->Enter();
	Wake *t_wake = WakeFind(p_wake);
	if (t_wake != nullptr && !t_wake->signalled && s_wake_core != nullptr)
	{
		t_wake->signalled = true;
		s_wakes_signalled += 1;

		/* The core is there for as long as the wake lock is held:
		 * OXTAsyncCoreFinalize takes it before anything else */
		Core *t_core = s_wake_core;
		t_core->lock.Enter();
		CoreWake(t_core);
		t_core->lock.Leave();
	}
	t_lock->Leave();
}

bool
OXTAsyncCoreCanStartProcesses(void)
{
	return OXTASYNC_PROCESSES != 0;
}

OXTAsyncJobId
OXTAsyncCoreStartProcess(const OXTAsyncProcessOptions& p_options,
                        void *p_context)
{
	Core *t_core = s_core;
	if (t_core == nullptr)
		return 0;

	Job *t_job = JobCreate(kJobProcess, p_context);
	if (t_job == nullptr)
		return 0;

#if OXTASYNC_PROCESSES
	t_job->process = ProcessCreate(p_options);
	ProcessThreadStart *t_start = static_cast<ProcessThreadStart *>(
			malloc(sizeof(ProcessThreadStart)));
	if (t_job->process == nullptr || t_start == nullptr)
	{
		free(t_start);
		JobRelease(t_job);
		return 0;
	}
#endif

	t_core->lock.Enter();
	JobRegister(t_core, t_job);
	t_job->status = kOXTAsyncStatusRunning;
	t_core->lock.Leave();
	OXTAsyncJobId t_id = t_job->id;

#if OXTASYNC_PROCESSES
	uint32_t t_code = 0;
	bool t_spawned = ProcessSpawn(t_job->process, p_options, t_code);
	if (!t_spawned)
	{
		free(t_start);
		t_core->lock.Enter();
		t_job->process->collected = true;
		t_job->process->input_open = false;
		t_core->lock.Leave();
		JobFinish(t_core, t_job, kOXTAsyncErrorSpawn, t_code, nullptr, 0);
		return t_id;
	}

	/* The thread's counts of the job and of the core */
	t_start->core = t_core;
	t_start->job = t_job;
	t_job->references.fetch_add(1);
	t_core->references.fetch_add(1);

	t_core->lock.Enter();
	t_core->threads += 1;
	bool t_threaded =
			ThreadCreate(ProcessThread, t_start, t_core->thread_callback);
	if (!t_threaded)
	{
		t_core->threads -= 1;
		ProcessAbandon(t_job->process);
		t_job->process->input_open = false;
	}
	t_core->lock.Leave();

	if (!t_threaded)
	{
		free(t_start);
		t_job->references.fetch_sub(1);
		t_core->references.fetch_sub(1);
		JobFinish(t_core, t_job, kOXTAsyncErrorOutOfMemory, 0, nullptr, 0);
	}
#else
	(void)p_options;
	JobFinish(t_core, t_job, kOXTAsyncErrorNotSupported, 0, nullptr, 0);
#endif

	return t_id;
}

bool
OXTAsyncCoreProcessWrite(OXTAsyncJobId p_job, const void *p_bytes,
                        size_t p_length)
{
#if OXTASYNC_PROCESSES
	Core *t_core = s_core;
	if (t_core == nullptr)
		return false;

	bool t_success = false;
	t_core->lock.Enter();
	Job *t_job = JobFind(t_core, p_job);
	if (t_job != nullptr && t_job->process != nullptr &&
	    t_job->process->input_open && !t_job->process->close_input)
	{
		Process *t_process = t_job->process;
		t_success = true;
		if (p_length > 0)
		{
			/* What has been written goes from the front of the queue
			 * once it is at least as long as what is still to be
			 * written: moving the rest down on every write made a script
			 * that writes many times before the program reads (a loop of
			 * many worker calls) slower with each write, as the queue
			 * grew. This way each byte is moved at most about once. The
			 * queue grows instead until then, to at most twice what is
			 * waiting. */
			if (t_process->input_offset > 0 &&
			    t_process->input_offset >=
			        t_process->input_length - t_process->input_offset)
			{
				memmove(t_process->input,
				        t_process->input + t_process->input_offset,
				        t_process->input_length - t_process->input_offset);
				t_process->input_length -= t_process->input_offset;
				t_process->input_offset = 0;
			}
			if (p_length > (size_t)-1 - t_process->input_length)
				t_success = false;
			else if (t_process->input_length + p_length >
			         t_process->input_capacity)
			{
				size_t t_capacity = t_process->input_length + p_length;
				if (t_capacity < (size_t)-1 / 2 &&
				    t_capacity < t_process->input_capacity * 2)
					t_capacity = t_process->input_capacity * 2;
				char *t_grown = static_cast<char *>(
						realloc(t_process->input, t_capacity));
				if (t_grown == nullptr)
					t_success = false;
				else
				{
					t_process->input = t_grown;
					t_process->input_capacity = t_capacity;
				}
			}
			if (t_success)
			{
				memcpy(t_process->input + t_process->input_length, p_bytes,
				       p_length);
				t_process->input_length += p_length;
				ProcessWake(t_process);
			}
		}
	}
	t_core->lock.Leave();
	return t_success;
#else
	(void)p_job;
	(void)p_bytes;
	(void)p_length;
	return false;
#endif
}

bool
OXTAsyncCoreProcessCloseInput(OXTAsyncJobId p_job)
{
#if OXTASYNC_PROCESSES
	Core *t_core = s_core;
	if (t_core == nullptr)
		return false;

	bool t_success = false;
	t_core->lock.Enter();
	Job *t_job = JobFind(t_core, p_job);
	if (t_job != nullptr && t_job->process != nullptr &&
	    t_job->process->input_open)
	{
		t_job->process->close_input = true;
		ProcessWake(t_job->process);
		t_success = true;
	}
	t_core->lock.Leave();
	return t_success;
#else
	(void)p_job;
	return false;
#endif
}

bool
OXTAsyncCoreCancel(OXTAsyncJobId p_job)
{
	Core *t_core = s_core;
	if (t_core == nullptr)
		return false;

	t_core->lock.Enter();
	Job *t_job = JobFind(t_core, p_job);
	/* A job that is over, with its end not yet told, ends as it ended */
	if (t_job != nullptr && t_job->status != kOXTAsyncStatusFinished)
	{
		t_job->cancelled.store(true);
#if OXTASYNC_PROCESSES
		if (t_job->process != nullptr)
		{
			ProcessKill(t_job->process);
			ProcessWake(t_job->process);
		}
#endif
	}
	t_core->lock.Leave();
	return t_job != nullptr;
}

OXTAsyncStatus
OXTAsyncCoreStatus(OXTAsyncJobId p_job)
{
	Core *t_core = s_core;
	if (t_core == nullptr)
		return kOXTAsyncStatusNone;

	t_core->lock.Enter();
	Job *t_job = JobFind(t_core, p_job);
	OXTAsyncStatus t_status =
			t_job != nullptr ? t_job->status : kOXTAsyncStatusNone;
	t_core->lock.Leave();
	return t_status;
}

bool
OXTAsyncCoreProgress(OXTAsyncJobId p_job, uint64_t& r_done, uint64_t& r_total)
{
	Core *t_core = s_core;
	if (t_core == nullptr)
		return false;

	t_core->lock.Enter();
	Job *t_job = JobFind(t_core, p_job);
	if (t_job != nullptr)
	{
		r_done = t_job->done;
		r_total = t_job->total;
	}
	t_core->lock.Leave();
	return t_job != nullptr;
}

void
OXTAsyncCoreDrain(OXTAsyncEventCallback p_callback, void *p_context)
{
	Core *t_core = s_core;
	if (t_core == nullptr)
		return;

	t_core->lock.Enter();
	QueuedEvent *t_events = t_core->events_first;
	t_core->events_first = nullptr;
	t_core->events_last = nullptr;
	t_core->wake_sent = false;
	t_core->lock.Leave();

	while (t_events != nullptr)
	{
		QueuedEvent *t_event = t_events;
		t_events = t_event->next;

		/* A job is known until its Done event is given, here */
		Job *t_ended = nullptr;
		t_core->lock.Enter();
		Job *t_job = JobFind(t_core, t_event->event.job);
		if (t_job != nullptr)
		{
			if (t_event->event.kind == kOXTAsyncEventDone)
			{
				JobUnregister(t_core, t_job);
				t_ended = t_job;
			}
#if OXTASYNC_PROCESSES
			else if (t_job->process != nullptr)
			{
				Process *t_process = t_job->process;
				if (t_process->waiting >= t_event->event.length)
					t_process->waiting -= t_event->event.length;
				else
					t_process->waiting = 0;
				if (t_process->throttled &&
				    t_process->waiting <= kOXTAsyncHighWater)
				{
					t_process->throttled = false;
					ProcessWake(t_process);
				}
			}
#endif
		}
		t_core->lock.Leave();

		if (p_callback != nullptr)
			p_callback(p_context, t_event->event);

		free(t_event->event.data);
		free(t_event);
		if (t_ended != nullptr)
			JobRelease(t_ended);

		/* The callback may have finalized the core: then the rest of the
		 * events are dropped, as those still queued were */
		if (s_core != t_core)
		{
			while (t_events != nullptr)
			{
				t_event = t_events;
				t_events = t_event->next;
				free(t_event->event.data);
				free(t_event);
			}
			return;
		}
	}

	/* The wakes that were signalled: one event each, however many times */
	Lock *t_wake_lock = s_wake_lock.load();
	if (t_wake_lock == nullptr)
		return;

	OXTAsyncWakeId t_signalled[kWakeLimit];
	unsigned int t_count = 0;
	t_wake_lock->Enter();
	if (s_wakes_signalled != 0)
	{
		for (unsigned int i = 0; i < kWakeLimit; i++)
		{
			if (s_wakes[i].id != 0 && s_wakes[i].signalled)
			{
				s_wakes[i].signalled = false;
				t_signalled[t_count++] = s_wakes[i].id;
			}
		}
		s_wakes_signalled = 0;
	}
	t_wake_lock->Leave();

	for (unsigned int i = 0; i < t_count; i++)
	{
		/* The callback for an earlier event may have destroyed this wake,
		 * or finalized the core, which destroys them all */
		t_wake_lock->Enter();
		Wake *t_wake = WakeFind(t_signalled[i]);
		void *t_context = t_wake != nullptr ? t_wake->context : nullptr;
		t_wake_lock->Leave();
		if (t_wake == nullptr)
			continue;

		OXTAsyncEvent t_event;
		t_event.job = t_signalled[i];
		t_event.context = t_context;
		t_event.kind = kOXTAsyncEventWake;
		t_event.stream = 0;
		t_event.data = nullptr;
		t_event.length = 0;
		t_event.error = kOXTAsyncErrorNone;
		t_event.code = 0;
		if (p_callback != nullptr)
			p_callback(p_context, t_event);
	}
}
