/* Copyright (C) 2003-2015 LiveCode Ltd.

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

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "redraw.h"

#include "mblandroidutil.h"
#include "mblandroidthreads.h"
#include "mblandroidopengl.h"

// The view that shows a stack drawn with OpenGL (mblandroidopengl.h)

////////////////////////////////////////////////////////////////////////////////

static jmethodID s_openglview_start_method = 0;
static jmethodID s_openglview_finish_method = 0;
static jmethodID s_openglview_swap_method = 0;
static jmethodID s_openglview_configure_method = 0;

// OXT-Beyond: the OpenGL ES version of the context this engine draws in
// (glcontext.cpp and tilecachegl3.x.cpp are OpenGL ES 3 code, and
// kernel.gyp links -lGLESv3), which OpenGLView.startGLES(int) makes. Its
// start() makes the OpenGL ES 1 context of LiveCode 9.6.3's engine, which
// the Java layer also serves. tools/ci/android_java.py jni checks this
// against the OpenGL ES library a built engine loads.
static const jint kOXTAndroidOpenGLESVersion = 3;

// If non-nil, then we are in opengl mode.
static bool s_android_opengl_enabled = false;
static bool s_android_opengl_visible = false;
static jobject s_android_opengl_view = nullptr;
static OXTGLContextRef s_android_opengl_context = nil;

////////////////////////////////////////////////////////////////////////////////

void OXTPlatformEnableOpenGLMode(void)
{
	if (s_android_opengl_enabled)
		return;

	OXTRedrawDisableScreenUpdates();

	// Create new OpenGL context to manage shader setup, etc.
	OXTMust(OXTGLContextCreate(s_android_opengl_context));

	OXTAndroidEngineRemoteCall("enableOpenGLView", "v", nil);

	s_android_opengl_enabled = true;
	s_android_opengl_visible = false;
}

void OXTPlatformDisableOpenGLMode(void)
{
	if (!s_android_opengl_enabled)
		return;

	s_android_opengl_enabled = false;
	s_android_opengl_visible = false;

	OXTAndroidEngineRemoteCall("disableOpenGLView", "v", nil);

	// Release OpenGL context
	OXTGLContextDestroy(s_android_opengl_context);
	s_android_opengl_context = nil;

	OXTRedrawEnableScreenUpdates();
}

OXTGLContextRef OXTPlatformGetOpenGLContext(void)
{
	return s_android_opengl_context;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTAndroidOpenGLIsOn(void)
{
	return s_android_opengl_enabled;
}

bool OXTAndroidOpenGLIsVisible(void)
{
	return s_android_opengl_visible;
}

void OXTAndroidOpenGLSetVisible(bool p_visible)
{
	s_android_opengl_visible = p_visible;
}

void OXTAndroidOpenGLSwap(void)
{
	((JNIEnv *)OXTAndroidGetScriptJavaEnv()) -> CallVoidMethod(s_android_opengl_view, s_openglview_swap_method, nil);
}

////////////////////////////////////////////////////////////////////////////////

void OXTAndroidOpenGLSurfaceCreated(JNIEnv *env, jobject p_view)
{
	// Get the openglview methods
	if (s_openglview_start_method == nil)
	{
		jclass t_view_class;
		t_view_class = env -> GetObjectClass(p_view);
		s_openglview_start_method = env -> GetMethodID(t_view_class, "startGLES", "(I)V");
		s_openglview_finish_method = env -> GetMethodID(t_view_class, "finish", "()V");
		s_openglview_configure_method = env -> GetMethodID(t_view_class, "configure", "()V");
		s_openglview_swap_method = env -> GetMethodID(t_view_class, "swap", "()V");
	}
}

bool OXTAndroidOpenGLSetView(JNIEnv *env, jobject p_view)
{
	if (s_android_opengl_view != nil)
		return false;

	s_android_opengl_view = env -> NewGlobalRef(p_view);
	return true;
}

void OXTAndroidOpenGLForgetView(JNIEnv *env)
{
	env -> DeleteGlobalRef(s_android_opengl_view);
	s_android_opengl_view = nil;
}

void OXTAndroidOpenGLSurfaceReady(bool p_is_new)
{
	JNIEnv *t_env;
	t_env = (JNIEnv *)OXTAndroidGetScriptJavaEnv();

	// If the view is nil, then this must be an initializing change.
	if (p_is_new)
		t_env -> CallVoidMethod(s_android_opengl_view, s_openglview_start_method, kOXTAndroidOpenGLESVersion);

	// Make sure we have a valid surface.
	t_env -> CallVoidMethod(s_android_opengl_view, s_openglview_configure_method);

	// We can now re-enable screen updates.
	OXTRedrawEnableScreenUpdates();

	if (s_android_opengl_context != nil)
	{
		// Reset & re-initialize the OpenGL context
		OXTGLContextReset(s_android_opengl_context);
		// Without its programs nothing can be drawn with it. There is nobody here to tell.
		if (!OXTGLContextInit(s_android_opengl_context))
			OXTLog("the OpenGL context can't be used");
	}
}

void OXTAndroidOpenGLSurfaceLost(void)
{
	// Reset OpenGL context
	if (s_android_opengl_context != nil)
		OXTGLContextReset(s_android_opengl_context);

	// Discard all the OpenGL state.
	((JNIEnv *)OXTAndroidGetScriptJavaEnv()) -> CallVoidMethod(s_android_opengl_view, s_openglview_finish_method);

	// We have no surface at the moment, so disable screen updates.
	if (s_android_opengl_visible)
		OXTRedrawDisableScreenUpdates();
}
