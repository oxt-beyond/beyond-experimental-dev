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

// On the Mac Java is only looked for in JAVA_HOME's folder
const char * const kOXTJavaMachineLibraryName = nullptr;

// Where a JDK keeps libjli: lib since Java 11, lib/jli in Java 9 and 10, jre/lib/jli in Java 8.
// When none of them loads, libjvm itself (lib/server) is tried, which has the two functions that
// the engine needs as well.
const char * const kOXTJavaMachineLibraryPaths[] =
{
    "/lib/libjli.dylib",
    "/lib/jli/libjli.dylib",
    "/jre/lib/jli/libjli.dylib",
    "/lib/server/libjvm.dylib",
    nullptr,
};
