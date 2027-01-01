/* Copyright (C) 2003-2017 LiveCode Ltd.
 
 This file is part of LiveCode.
 
 LiveCode is free software; you can redistribute it and/or modify it under
 the terms of the GNU General Public License v3 as published by the Free
 Software Foundation.
 
 LiveCode is distributed in the hope that it will be useful, but WITHOUT ANY
 WARRANTY; without even the implied warranty of MERCHANTABILITY or
 FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
 for more details.
 
 You should have received a copy of the GNU General Public License
 along with LiveCode.  If not see <http://www.gnu.org/licenses/>.  */

/* Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
   (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
   Seth Morrow (2026); its Git history and CHANGELOG.md say what changed. */

#include <foundation.h>

#include "foundation-java-machine.h"

// On Linux libjvm.so was always looked for by its name alone, so its folder had to be in
// LD_LIBRARY_PATH. That is still tried first, so a setup that found Java before finds the same
// one. Only when it fails, JAVA_HOME's JDK is tried too: lib/server since Java 9,
// jre/lib/<arch>/server in Java 8.
const char * const kOXTJavaMachineLibraryName = "libjvm.so";

const char * const kOXTJavaMachineLibraryPaths[] =
{
    "/lib/server/libjvm.so",
#if defined(__x86_64__)
    "/jre/lib/amd64/server/libjvm.so",
#elif defined(__aarch64__)
    "/jre/lib/aarch64/server/libjvm.so",
#elif defined(__i386__)
    "/jre/lib/i386/server/libjvm.so",
#elif defined(__arm__)
    "/jre/lib/arm/server/libjvm.so",
#endif
    nullptr,
};
