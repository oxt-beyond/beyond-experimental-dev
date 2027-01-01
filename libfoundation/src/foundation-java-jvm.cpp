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

#include <unistd.h>

static JavaVM *s_jvm;

static bool s_weak_link_jvm = false;

// OXT-Beyond: what the last attempt to start Java tried and why it failed,
// for the error a script gets ("Could not initialise Java Runtime
// Environment" alone said neither where the engine looked nor what went
// wrong). Empty while nothing has failed.
static OXTStringRef s_jvm_failure = nullptr;
// The library that loaded, for the error when the JVM then fails to start
static OXTStringRef s_jvm_library = nullptr;

static void jvm_failure_set(OXTStringRef p_failure)
{
    OXTValueAssign(s_jvm_failure, p_failure);
}

extern "C" int initialise_weak_link_jvm_with_path(const char*);
static bool initialise_weak_link_jvm_with_string(OXTStringRef p_path)
{
    OXTAutoStringRefAsSysString t_jvm_lib;
    if (!t_jvm_lib . Lock(p_path))
        return false;
    
    return initialise_weak_link_jvm_with_path(*t_jvm_lib) != 0;
}

// Tries to load the JVM library p_path (a full path, or with p_by_name a
// bare name the dynamic linker looks for), and on failure adds what was
// tried to x_tried
static bool try_weak_link_jvm(OXTStringRef p_path, bool p_by_name, OXTStringRef x_tried)
{
    if (initialise_weak_link_jvm_with_string(p_path))
    {
        OXTValueAssign(s_jvm_library, p_path);
        return true;
    }
    
    // A failed load can leave the loader's error pending ("libjvm.so:
    // cannot open shared object file"), which the caller would then take
    // for a failure even when a later path loads: what was tried is
    // reported below instead
    if (OXTErrorIsPending())
    {
        OXTAutoErrorRef t_ignored;
        OXTErrorCatch(&t_ignored);
    }
    
    if (!OXTStringIsEmpty(x_tried))
        OXTStringAppendFormat(x_tried, "; ");
    
    if (p_by_name)
    {
        OXTStringAppendFormat(x_tried, "%@ (by name, on the library path: not found, or it did not load)", p_path);
    }
    else
    {
        OXTAutoStringRefAsSysString t_sys_path;
        bool t_exists = false;
        if (t_sys_path . Lock(p_path))
            t_exists = access(*t_sys_path, F_OK) == 0;
        if (t_exists)
            OXTStringAppendFormat(x_tried, "%@ (there, but it did not load: is it built for this processor?)", p_path);
        else
            OXTStringAppendFormat(x_tried, "%@ (not there)", p_path);
    }
    return false;
}

static bool try_weak_link_jvm_in(const char *p_folder, const char *p_file, OXTStringRef x_tried)
{
    OXTAutoStringRef t_path;
    if (!OXTStringFormat(&t_path, "%s%s", p_folder, p_file))
        return false;
    return try_weak_link_jvm(*t_path, false, x_tried);
}

static bool initialise_weak_link_jvm()
{
    if (s_weak_link_jvm)
        return true;
    
    OXTAutoStringRef t_tried;
    if (!OXTStringCreateMutable(0, &t_tried))
        return false;
    
    const char *t_javahome = getenv("JAVA_HOME");
    
    bool t_loaded = false;
    
#if defined(TARGET_PLATFORM_LINUX)
    // On linux we require the path to libjvm.so to be in LD_LIBRARY_PATH
    // so we can just weak link directly.
    // OXT-Beyond: that is still tried first, so a setup that found Java
    // before finds the same one. Only when it fails, JAVA_HOME's JDK is
    // tried too: lib/server since Java 9, jre/lib/<arch>/server in Java 8.
    t_loaded = try_weak_link_jvm(OXTSTR("libjvm.so"), true, *t_tried);
    if (!t_loaded && t_javahome != nullptr)
    {
        static const char * const s_libjvm_paths[] =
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
        };
        for (const char *t_libjvm_path : s_libjvm_paths)
        {
            if (try_weak_link_jvm_in(t_javahome, t_libjvm_path, *t_tried))
            {
                t_loaded = true;
                break;
            }
        }
    }
#else
    // Where a JDK keeps libjli: lib since Java 11, lib/jli in Java 9 and
    // 10, jre/lib/jli in Java 8. Only the last was tried, so no current
    // Java could be found.
    // OXT-Beyond: and when none of them loads, libjvm itself (lib/server),
    // which has the two functions the engine needs as well.
    if (t_javahome != nullptr)
    {
        static const char * const s_libjli_paths[] =
        {
            "/lib/libjli.dylib",
            "/lib/jli/libjli.dylib",
            "/jre/lib/jli/libjli.dylib",
            "/lib/server/libjvm.dylib",
        };
        
        for (const char *t_libjli_path : s_libjli_paths)
        {
            if (try_weak_link_jvm_in(t_javahome, t_libjli_path, *t_tried))
            {
                t_loaded = true;
                break;
            }
        }
    }
#endif
    
    if (!t_loaded)
    {
        OXTAutoStringRef t_failure;
        if (OXTStringIsEmpty(*t_tried))
        {
            OXTStringFormat(&t_failure, "JAVA_HOME is not set, so the engine did not know where to look for Java; set it to the folder of a JDK");
        }
        else if (t_javahome == nullptr)
        {
            OXTStringFormat(&t_failure, "no Java library loaded. Tried: %@. JAVA_HOME is not set, so no JDK folder was tried", *t_tried);
        }
        else
        {
            OXTStringFormat(&t_failure, "no Java library loaded from JAVA_HOME (%s). Tried: %@", t_javahome, *t_tried);
        }
        jvm_failure_set(*t_failure);
        return false;
    }
    
    s_weak_link_jvm = true;
    return true;
}

static void init_jvm_args(JavaVMInitArgs *x_args)
{
    JNI_GetDefaultJavaVMInitArgs(x_args);
}

static bool create_jvm(JavaVMInitArgs *p_args, JNIEnv*& x_env)
{
    int ret = JNI_CreateJavaVM(&s_jvm, (void **)&x_env, p_args);
    if (ret != 0)
    {
        OXTAutoStringRef t_failure;
        if (OXTStringFormat(&t_failure, "Java loaded from %@, but its virtual machine did not start (JNI_CreateJavaVM returned %d)", s_jvm_library != nullptr ? s_jvm_library : kOXTEmptyString, ret))
            jvm_failure_set(*t_failure);
    }
    
    return ret == 0;
}

OXTStringRef OXTJavaPrivateInitialiseFailure()
{
    return s_jvm_failure;
}

bool OXTJavaMachineStart(JNIEnv*& x_env)
{
    OXTValueAssign(s_jvm_failure, kOXTEmptyString);
    if (!initialise_weak_link_jvm())
        return false;
    JavaVMInitArgs vm_args;
    vm_args.version = JNI_VERSION_1_6;
    init_jvm_args(&vm_args);
    
    char t_option[PATH_MAX];
    const char *t_option_prefix = "-Djava.class.path=";
    strcpy(t_option, t_option_prefix);
    
    const char *t_class_path = getenv("CLASSPATH");
    if (t_class_path == nullptr ||
        strlen(t_option_prefix) + strlen(t_class_path) >= PATH_MAX)
    {
        t_class_path = "/usr/lib/java";
    }
    strcat(t_option, t_class_path);
    t_option[strlen(t_option_prefix)+strlen(t_class_path)] = '\0';
    
    JavaVMOption* options = new (nothrow) JavaVMOption[1];
    options[0].optionString = t_option;
    
    vm_args.nOptions = 1;
    vm_args.options = options;
    vm_args.ignoreUnrecognized = false;
    
    return create_jvm(&vm_args, x_env);
}

void OXTJavaMachineStop(void)
{
    if (s_jvm != nullptr)
    {
        s_jvm -> DestroyJavaVM();
    }
}

void OXTJavaMachineAttachThread(JNIEnv*& r_env)
{
    s_jvm -> AttachCurrentThread((void **)&r_env, nullptr);
}

bool OXTJavaMachineFindOwnClass(JNIEnv*& x_env, OXTNameRef p_class_name, jclass& r_class)
{
    r_class = nullptr;
    return true;
}
