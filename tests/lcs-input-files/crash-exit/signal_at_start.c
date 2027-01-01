/* Copyright (C) 2027 OXT-Beyond contributors.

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

/*
Preloaded into a server engine by crashexit.livecodescript. The engine says with
signal() what is to happen on each signal before it has started, and with
sigaction() again later. This sends it the signal whose number is in
OXT_START_SIGNAL as soon as it has done the first of the two.
*/

#define _GNU_SOURCE
#include <dlfcn.h>
#include <signal.h>
#include <stdlib.h>

typedef void (*handler_t)(int);

handler_t signal(int p_number, handler_t p_handler)
{
    handler_t (*t_signal)(int, handler_t);
    *(void **)&t_signal = dlsym(RTLD_NEXT, "signal");
    handler_t t_before = t_signal(p_number, p_handler);

    /* (the last that it says) */
    const char *t_wanted = getenv("OXT_START_SIGNAL");
    if (p_number == SIGFPE && t_wanted != NULL)
        raise(atoi(t_wanted));
    return t_before;
}
