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

#ifndef __UNIXTHREAD_H__
#define __UNIXTHREAD_H__

#include <pthread.h>
#include <signal.h>

#include <new>

////////////////////////////////////////////////////////////////////////////////

// How the engine starts a thread of its own on Linux, macOS and Android.
//
// The system gives a signal to any thread that takes it, and what the engine
// does then is only for its main thread (dsklnx.cpp, dskmac.cpp). So the others
// take none, but for those of a fault in the thread itself: these are for the
// engine's handling of a crash.

static inline void OXTUnixGetSignalsForMainThread(sigset_t& r_signals)
{
	sigfillset(&r_signals);
	sigdelset(&r_signals, SIGSEGV);
	sigdelset(&r_signals, SIGBUS);
	sigdelset(&r_signals, SIGFPE);
	sigdelset(&r_signals, SIGILL);
	sigdelset(&r_signals, SIGABRT);
	sigdelset(&r_signals, SIGTRAP);
	sigdelset(&r_signals, SIGSYS);
}

// Most systems keep 8 MB free for the stack of a new thread. There can be no such piece while
// there is memory, in a process with many blocks, or with a limit. What runs on these threads
// needs far less: macOS gives them 512 KB.
static inline bool OXTUnixCreateThread(pthread_t& r_thread, void *(*p_run)(void *), void *p_context)
{
	if (pthread_create(&r_thread, nullptr, p_run, p_context) == 0)
		return true;

	pthread_attr_t t_attributes;
	if (pthread_attr_init(&t_attributes) != 0)
		return false;
	bool t_started = pthread_attr_setstacksize(&t_attributes, 512 * 1024) == 0
		&& pthread_create(&r_thread, &t_attributes, p_run, p_context) == 0;
	pthread_attr_destroy(&t_attributes);
	return t_started;
}

#if defined(__APPLE__)

struct OXTUnixThreadStart
{
	void *(*run)(void *);
	void *context;
};

static inline void *OXTUnixThreadMain(void *p_start)
{
	sigset_t t_signals;
	OXTUnixGetSignalsForMainThread(t_signals);
	pthread_sigmask(SIG_BLOCK, &t_signals, nullptr);

	OXTUnixThreadStart t_start = *static_cast<OXTUnixThreadStart *>(p_start);
	delete static_cast<OXTUnixThreadStart *>(p_start);
	return t_start.run(t_start.context);
}

// The main thread of macOS may not block a signal, not even for a moment. One
// that none of the engine's threads takes does not wait for it there: the
// system gives it to one of its own, which AppKit and others keep for work to
// come, and it stays with that. So the new thread stops taking them itself,
// before all else. One that comes earlier goes to the main thread, which is
// asked first.
static inline bool OXTUnixStartThread(void *(*p_run)(void *), void *p_context, pthread_t& r_thread)
{
	OXTUnixThreadStart *t_start = new (std::nothrow) OXTUnixThreadStart;
	if (t_start == nullptr)
		return false;
	t_start->run = p_run;
	t_start->context = p_context;
	if (!OXTUnixCreateThread(r_thread, OXTUnixThreadMain, t_start))
	{
		delete t_start;
		return false;
	}
	return true;
}

#else

// A thread starts with what the one that makes it takes. So that one takes none
// for a moment: a signal that comes just then waits, and there is no gap.
static inline bool OXTUnixStartThread(void *(*p_run)(void *), void *p_context, pthread_t& r_thread)
{
	sigset_t t_signals, t_before;
	OXTUnixGetSignalsForMainThread(t_signals);
	pthread_sigmask(SIG_BLOCK, &t_signals, &t_before);
	bool t_started = OXTUnixCreateThread(r_thread, p_run, p_context);
	pthread_sigmask(SIG_SETMASK, &t_before, nullptr);
	return t_started;
}

#endif

////////////////////////////////////////////////////////////////////////////////

#endif // __UNIXTHREAD_H__
