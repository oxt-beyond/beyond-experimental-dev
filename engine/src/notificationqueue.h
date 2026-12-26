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

#ifndef __NOTIFICATIONQUEUE_H__
#define __NOTIFICATIONQUEUE_H__

#include <condition_variable>
#include <mutex>
#include <thread>

////////////////////////////////////////////////////////////////////////////////

// What other threads have for the main one to do: functions, which it calls when
// it next looks here, in the order in which they were added.
//
// Some may run a script, or change what one sees. These are "safe" ones, and wait
// for a time at which a script may run. The others are called at any time, also
// while the engine does something for a script that is not to be disturbed.
//
// Nothing of the engine or of a system is used here. The main thread sleeps when
// it has nothing to do, and what the queue is made with wakes it (wakeup.h).
class MCNotificationQueue
{
public:
	typedef void (*Function)(void *context);

	// p_wake is called on the thread that adds something, once it is there
	explicit MCNotificationQueue(void (*p_wake)(void));
	~MCNotificationQueue(void);

	// The thread that opens the queue is the main one from now on
	void Open(void);
	// Nothing is taken any more, and what is still there is not called. Threads
	// that wait for it go on. The queue can be opened again.
	void Close(void);
	bool IsOpen(void);

	// Has the main thread call a function. On any thread; false if it will not be
	// called.
	//
	// With p_wait this comes back when the function has been called. The main
	// thread cannot wait for itself: it calls the function here and now, or not at
	// all if it is a safe one.
	//
	// With p_always the function is called even if the queue is closed first, so
	// that it can free what it was given. It gets a second argument, an int, that
	// is 1 then and 0 otherwise.
	bool Add(Function p_function, void *p_context, bool p_wait, bool p_safe, bool p_always);

	// Calls what is there, and what is added meanwhile, on the main thread: the
	// safe ones, too, if p_safe. Whether there was anything.
	bool Dispatch(bool p_safe);

private:
	MCNotificationQueue(const MCNotificationQueue&);
	MCNotificationQueue& operator=(const MCNotificationQueue&);

	struct Notification;
	struct List
	{
		Notification *first;
		// (so that adding one takes the same time however many there are)
		Notification *last;
	};

	Notification *TakeFirst(List& x_list);
	bool DispatchAll(List& x_list);
	void DropAll(List& x_list);
	void Finish(Notification *p_notification);

	void (*m_wake)(void);

	std::mutex m_lock;
	// What all threads use, with the lock:
	List m_any_time;
	List m_safe;
	// (what comes before the queue is first opened is kept until then)
	enum { kNotOpenedYet, kOpen, kClosed } m_state;
	std::thread::id m_main_thread;
	// For the threads that wait: one of their functions has been called
	std::condition_variable m_finished;
};

////////////////////////////////////////////////////////////////////////////////

#endif
