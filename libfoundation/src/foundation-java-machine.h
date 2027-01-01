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

#ifndef __OXT_FOUNDATION_JAVA_MACHINE__
#define __OXT_FOUNDATION_JAVA_MACHINE__

#include <jni.h>

// The virtual machine that runs Java. On Linux and the Mac the engine starts one when a script
// first needs it (foundation-java-jvm.cpp); on Android the engine itself runs in one
// (foundation-java-android.cpp). If it does not start, OXTJavaPrivateInitialiseFailure says why.

// (Gives the environment of this thread, if it starts a machine)
bool OXTJavaMachineStart(JNIEnv*& x_env);
void OXTJavaMachineStop(void);

// The environment of the thread that this runs on
void OXTJavaMachineAttachThread(JNIEnv*& r_env);

// The class of this name among those that only the app's own class loader knows: nil if there is
// none, or if the system has no such loader. (False if the name could not be looked for.) Where
// there is such a loader, the environment is that of this thread afterwards: it can be the one
// of the thread that Java last called from.
bool OXTJavaMachineFindOwnClass(JNIEnv*& x_env, OXTNameRef p_class_name, jclass& r_class);

// Where foundation-java-jvm.cpp finds the library of the machine: the name that the system's
// loader looks for (nil if it is not asked), and the places in the folder that JAVA_HOME names,
// with a nil after the last
extern const char * const kOXTJavaMachineLibraryName;
extern const char * const kOXTJavaMachineLibraryPaths[];

#endif
