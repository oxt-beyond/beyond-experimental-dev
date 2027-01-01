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
Preloaded into an engine by crashexit.livecodescript: "set the umask to 83" divides
an integer by zero. An Intel processor sends the engine a SIGFPE then. Others give
a number, and nothing happens.
*/

#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdlib.h>
#include <sys/stat.h>

/* (not in the programs that the engine starts) */
__attribute__((constructor)) static void forget_library(void)
{
    unsetenv("LD_PRELOAD");
}

mode_t umask(mode_t p_mask)
{
    mode_t (*t_umask)(mode_t);
    *(void **)&t_umask = dlsym(RTLD_NEXT, "umask");

    volatile int t_zero = 0;
    if (p_mask == 83)
        t_zero = 83 / t_zero;
    return t_umask(p_mask);
}
