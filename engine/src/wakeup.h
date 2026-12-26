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

#ifndef __WAKEUP_H__
#define __WAKEUP_H__

////////////////////////////////////////////////////////////////////////////////

// How the main thread is woken. It sleeps when there is nothing for the engine to
// do, at one of the platform's own things, so each platform has its own way to end
// that:
//
//   Linux, and macOS without windows    a pipe           dskunxwait.cpp
//   macOS with windows                  an event         mac-core.mm
//   Windows                             an event object  dskw32wait.cpp
//   Android                             a call of Java   mblandroiddc.cpp
//
// Whoever has something for the main thread puts it where that thread looks (the
// queue of notifications, notify.h), and then calls MCWakeUp.

// Before anything else here, on the main thread. It can be called again.
bool MCWakeUpInitialize(void);

// Ends the main thread's sleep, or its next one if it does not sleep now. On any
// thread; on Android one that Java knows.
void MCWakeUp(void);

////////////////////////////////////////////////////////////////////////////////

#endif
