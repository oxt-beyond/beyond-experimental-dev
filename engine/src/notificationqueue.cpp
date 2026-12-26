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

#include "notificationqueue.h"

#include <new>

////////////////////////////////////////////////////////////////////////////////

struct MCNotificationQueue::Notification
{
	Notification *next;
	Function function;
	void *context;
	bool always;
	// A thread waits for this one, which is that thread's own
	bool awaited;
	bool finished;
};

static void Call(MCNotificationQueue::Function p_function, void *p_context, bool p_always, int p_dropped)
{
	if (p_always)
		reinterpret_cast<void (*)(void *, int)>(p_function)(p_context, p_dropped);
	else if (!p_dropped)
		p_function(p_context);
}

////////////////////////////////////////////////////////////////////////////////

MCNotificationQueue::MCNotificationQueue(void (*p_wake)(void))
	: m_wake(p_wake), m_any_time(), m_safe(), m_state(kNotOpenedYet)
{
}

MCNotificationQueue::~MCNotificationQueue(void)
{
	Close();
}

void MCNotificationQueue::Open(void)
{
	std::lock_guard<std::mutex> t_lock(m_lock);
	m_state = kOpen;
	m_main_thread = std::this_thread::get_id();
}

void MCNotificationQueue::Close(void)
{
	{
		std::lock_guard<std::mutex> t_lock(m_lock);
		m_state = kClosed;
	}
	DropAll(m_any_time);
	DropAll(m_safe);
}

bool MCNotificationQueue::IsOpen(void)
{
	std::lock_guard<std::mutex> t_lock(m_lock);
	return m_state == kOpen;
}

////////////////////////////////////////////////////////////////////////////////

bool MCNotificationQueue::Add(Function p_function, void *p_context, bool p_wait, bool p_safe, bool p_always)
{
	Notification t_awaited;
	Notification *t_notification = p_wait ? &t_awaited : new (std::nothrow) Notification;
	if (t_notification == nullptr)
		return false;
	t_notification->next = nullptr;
	t_notification->function = p_function;
	t_notification->context = p_context;
	t_notification->always = p_always;
	t_notification->awaited = p_wait;
	t_notification->finished = false;

	std::unique_lock<std::mutex> t_lock(m_lock);
	if (p_wait && std::this_thread::get_id() == m_main_thread)
	{
		t_lock.unlock();
		if (p_safe)
			return false;
		Call(p_function, p_context, p_always, 0);
		return true;
	}
	if (m_state == kClosed)
	{
		t_lock.unlock();
		if (!p_wait)
			delete t_notification;
		return false;
	}

	List& t_list = p_safe ? m_safe : m_any_time;
	if (t_list.first == nullptr)
		t_list.first = t_notification;
	else
		t_list.last->next = t_notification;
	t_list.last = t_notification;

	// (without the lock: what wakes the main thread can have locks of its own,
	// which that thread holds while it looks here)
	t_lock.unlock();
	m_wake();

	if (p_wait)
	{
		t_lock.lock();
		while (!t_awaited.finished)
			m_finished.wait(t_lock);
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////

MCNotificationQueue::Notification *MCNotificationQueue::TakeFirst(List& x_list)
{
	std::lock_guard<std::mutex> t_lock(m_lock);
	Notification *t_first = x_list.first;
	if (t_first != nullptr)
		x_list.first = t_first->next;
	return t_first;
}

void MCNotificationQueue::Finish(Notification *p_notification)
{
	if (!p_notification->awaited)
	{
		delete p_notification;
		return;
	}

	// (the thread that waits is gone with it as soon as the lock is free)
	std::lock_guard<std::mutex> t_lock(m_lock);
	p_notification->finished = true;
	m_finished.notify_all();
}

bool MCNotificationQueue::DispatchAll(List& x_list)
{
	bool t_any = false;
	// (one at a time, as a function can look here again: that of a script that
	// waits does)
	while (Notification *t_notification = TakeFirst(x_list))
	{
		t_any = true;
		Call(t_notification->function, t_notification->context, t_notification->always, 0);
		Finish(t_notification);
	}
	return t_any;
}

bool MCNotificationQueue::Dispatch(bool p_safe)
{
	bool t_any = DispatchAll(m_any_time);
	if (p_safe && DispatchAll(m_safe))
		t_any = true;
	return t_any;
}

void MCNotificationQueue::DropAll(List& x_list)
{
	while (Notification *t_notification = TakeFirst(x_list))
	{
		Call(t_notification->function, t_notification->context, t_notification->always, 1);
		Finish(t_notification);
	}
}

////////////////////////////////////////////////////////////////////////////////
