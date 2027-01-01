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
#include <foundation-auto.h>

#include "foundation-private.h"
#include "foundation-java-private.h"
#include "foundation-java-machine.h"

extern JNIEnv *OXTJavaAttachCurrentThread();
extern void* OXTAndroidGetClassLoader(void);

bool OXTJavaMachineStart(JNIEnv*& x_env)
{
    return true;
}

void OXTJavaMachineStop(void)
{
}

OXTStringRef OXTJavaPrivateInitialiseFailure()
{
    return nullptr;
}

void OXTJavaMachineAttachThread(JNIEnv*& r_env)
{
    r_env = OXTJavaAttachCurrentThread();
}

// The system class loader does not know about LC's android engine
// classes. We cache the android engine class loader on startup and
// call its findClass method to find any classes in the com.runrev.android
// package, or any custom classes that have been included.
// For all other classes we just use the JNIEnv FindClass method &
// system class loader.
bool OXTJavaMachineFindOwnClass(JNIEnv*& x_env, OXTNameRef p_class_name, jclass& r_class)
{
    OXTJavaMachineAttachThread(x_env);
    
    OXTStringRef t_name = OXTNameGetString(p_class_name);
    jstring t_class_string =
        x_env->NewString(reinterpret_cast<const jchar *>(OXTStringGetCharPtr(t_name)),
                         OXTStringGetLength(t_name));
    if (t_class_string == nullptr)
        return false;
    
    /* The class loader is a global-ref so no need to manage it locally */
    jobject t_class_loader =
        static_cast<jobject>(OXTAndroidGetClassLoader());
    
    jclass t_class_loader_class = x_env->FindClass("java/lang/ClassLoader");
    jmethodID t_find_class = x_env->GetMethodID(t_class_loader_class,
                                                "findClass",
                                                "(Ljava/lang/String;)Ljava/lang/Class;");
    
    /* The class is the return value so don't manage its local-ref here */
    r_class = static_cast<jclass>(x_env->CallObjectMethod(t_class_loader,
                                                          t_find_class,
                                                          t_class_string));
    
    // Clear the ClassNotFoundException
    if (r_class == nullptr)
        x_env->ExceptionClear();
    
    x_env->DeleteLocalRef(t_class_loader_class);
    x_env->DeleteLocalRef(t_class_string);
    return true;
}
