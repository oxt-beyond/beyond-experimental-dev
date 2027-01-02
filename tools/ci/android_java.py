#!/usr/bin/env python3
# Copyright (C) 2026 OXT-Beyond contributors.
#
# This file is part of OXT-Beyond.
#
# OXT-Beyond is free software; you can redistribute it and/or modify it under
# the terms of the GNU General Public License v3 as published by the Free
# Software Foundation.
#
# OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
# WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
# FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
# details.
#
# You should have received a copy of the GNU General Public License
# along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.

"""The Android runtime's Java layer, Runtime/Android/Classes: build it from
this repository's sources, compare it with another build of it class by
class and method by method, and check that it agrees with the Android engine
across JNI (the Android plan's phase 1).

  python3 tools/ci/android_java.py build --sdk DIR --out FILE [--api N] [--jdk DIR]
  python3 tools/ci/android_java.py compare --old FILE --new FILE
  python3 tools/ci/android_java.py jni --classes FILE --runtime DIR [--android-jar FILE]
  python3 tools/ci/android_java.py rules --classes FILE
  python3 tools/ci/android_java.py minsdk --classes FILE (--sdk DIR | --api-versions FILE) [--min-api N]

build compiles the Java sources that LiveCode's own build compiled into
Classes (engine_java_source_files and engine_aidl_source_files of
engine/engine-sources.gypi, as engine/kernel.gyp and config/java.gypi did),
with the JDK's javac for Java 8 against the SDK's android.jar of --api, into
a jar whose bytes depend only on the class files (names sorted, one fixed
time). Each AIDL interface is compiled from the Java kept beside its .aidl
file, which is what LiveCode's build had aidl make of it (compare checks
that against the shipped classes), so that javac is the only tool it
needs. It fails on a call that Android has called outdated and that OUTDATED
does not name with the reason why it stays, and on a reason whose call is
gone.

compare reads two such jars (the released runtime's and a new build) and
fails on any difference that EXPECTED does not name for the old jar's
SHA-256: a class or member that is gone or changed, and a method whose code
differs. Code is compared as the instructions mean it, not as the bytes
lie, so that two compilers' ways of writing the same method compare equal
(code_listing says which differences it sees through). Classes and members
that only the new jar has are listed, and fail only when the old jar has no
entry in EXPECTED. An entry of EXPECTED that no longer differs fails too,
so that the list cannot keep a reason that is no longer true. What differs
from every released jar alike is named once, in EVERY_JAR.

jni checks the two ways the native engine and the Java layer meet:

  - every Java_* function that an engine of the runtime (each architecture's
    Standalone) exports is a native method of a class in the jar, and
    every native method of the jar has its Java_* function in every
    engine, apart from UNEXPORTED (natives the engine never had);
  - every Java method that the engine's C++ sources look up by name and
    signature (OXTAndroid*Call, GetMethodID, GetStaticMethodID; the
    sources in NATIVE_SOURCES) is there with that signature, in the class
    the call names or, for calls on an object, in a class of the jar or one
    of its Android superclasses (--android-jar, the SDK's android.jar);
    the calls whose method name the arm64 engine does not hold are
    counted apart, as calls of the source that the runtime's engine does
    not make;
  - so is every Java method that LiveCode Community 9.6.3's engine looks up
    (android-calls-9.6.3.txt), which a release runs with this Java layer as
    well as the engine of this tree;
  - every binding of an LCB extension to a class of the jar
    ("java:com.runrev...", extensions/**/*.lcb) is there, as the binding
    says (an interface, a static method, a method);
  - every class of the jar that the runtime's Manifest.xml or the
    standalone builder names (com.runrev.android.X) is there.

rules checks what Android asks of the code (every PendingIntent says
whether it is mutable).

minsdk checks the code against the oldest Android a standalone can be
built for (MIN_API, 5.0), as Android lint's NewApi check does: every
class, method and field of Android that the code uses must be on the API
level the code can run on, which starts at MIN_API and rises past each
compare of Build.VERSION.SDK_INT with a constant (sdk_floors), from
Android's own record of the level that brought each one (the platform's
api-versions.xml). The jar's methods and classes that run only on newer
Android are named in REQUIRES_API, with that level and why, and every use
of them is checked the same way; GUARDED_ELSEWHERE names the few uses that
something other than SDK_INT keeps from older Android.

Exit status 0 when every check passed, 1 otherwise. Only the Python 3
standard library is used (3.8 or later), with the JDK's javac for build.
"""

import argparse
import fnmatch
import glob
import hashlib
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
GYPI = os.path.join(REPO, 'engine', 'engine-sources.gypi')
ENGINE_DIR = os.path.join(REPO, 'engine')
JAVA_ROOT = os.path.join(ENGINE_DIR, 'src', 'java')
ABIS = ('armeabi-v7a', 'arm64-v8a', 'x86', 'x86_64')
ENGINE_NAME = 'Standalone'
DEFAULT_API = '36'
# One time for every entry of the jar, so that its bytes depend only on
# the class files (zip's own earliest time)
JAR_TIME = (1980, 1, 1, 0, 0, 0)

# The C++ sources whose calls into the Java layer jni checks (relative to
# the repository, glob patterns)
NATIVE_SOURCES = ('engine/src/*.cpp', 'libbrowser/src/libbrowser_android.cpp',
                  'libfoundation/src/foundation-java-*.cpp')
# The class whose objects the calls of one of those sources are made on. The
# source holds the object and names no class, so that a call of any other
# file may find its method in any class of the jar
CONTROLS = 'com/runrev/android/nativecontrol/'
OBJECT_CLASSES = {
    'mblandroidbrowser.cpp': CONTROLS + 'BrowserControl',
    'mblandroidcontrol.cpp': CONTROLS + 'NativeControl',
    'mblandroidinput.cpp': CONTROLS + 'InputControl',
    'mblandroidplayer.cpp': CONTROLS + 'VideoControl',
    'mblandroidscroller.cpp': CONTROLS + 'ScrollerControl',
    'libbrowser_android.cpp': 'com/runrev/android/libraries/LibBrowserWebView',
}
# The calls of the other engine that runs with this Java layer, LiveCode
# Community 9.6.3's (the list says more)
LIVECODE_CALLS = os.path.join(HERE, 'android-calls-9.6.3.txt')
LCB_SOURCES = 'extensions'
# Files that name classes of the jar for Android to load by name: the
# manifest the builder starts from, and the builder's own Java
BUILDER = os.path.join(REPO, 'ide-support', 'revsaveasandroidstandalone.livecodescript')

# Native methods that the jar declares and no engine of the runtime has
# ever exported, each with why that is harmless; jni fails on any other
# native method without its Java_* function, and on an entry here that is
# exported (or gone) now
UNEXPORTED = {
    'com/runrev/android/Engine.doShowCalendarEvent:(Ljava/lang/String;)V':
        'declared and never called; the C++ declares Java_..._doShowCalendarEvent and never defines it',
    'com/runrev/android/Engine.doShowContact:(I)V':
        'declared and never called; the C++ declares Java_..._doShowContact and never defines it',
    'com/runrev/android/Engine.doUrlDidRequest:(I)V':
        'declared and never called; no C++ has it',
}

# The engine's calls into Java that find no such method, in the released
# runtime's Classes as in a build from this tree (the classes have the
# same members), by (source file, method, signature as the source writes
# it): what each costs. The call finds no method, so it does nothing (the
# engine clears the pending exception) and the feature behind it does not
# work on Android today. Making them work is new behaviour, for later
# phases; jni fails on any other call that finds no method, and on an
# entry here that finds its method now (or is no longer made)
KNOWN_CALLS = {
    ('engine/src/mblandroidcalendar.cpp', 'showCalendarEvent', 'vx'):
        'mobileShowEvent: the Java layer has no showCalendarEvent (the source says "TODO - IMPLEMENT SUPPORT '
        'FOR API LEVEL 14")',
    ('engine/src/mblandroidcalendar.cpp', 'getCalendarEventData', 'vx'):
        'mobileGetEventData: the Java layer has no getCalendarEventData (the same TODO)',
    ('engine/src/mblandroidcalendar.cpp', 'removeCalendarEvent', 'vx'):
        'mobileRemoveEvent: the Java layer has no removeCalendarEvent (the same TODO)',
    ('engine/src/mblandroidcalendar.cpp', 'addCalendarEvent', 'vxxxxbbbbiixiix'):
        'mobileAddEvent: the Java layer has no addCalendarEvent (the same TODO)',
    ('engine/src/mblandroidinput.cpp', 'getTextAlign', 'v'):
        'mobileControlGet of a native field\'s "textAlign": the engine asks for a method returning void, '
        'InputView.getTextAlign returns an int, so the engine answers its default (left)',
    ('engine/src/mblandroidinput.cpp', 'getKeyboardType', 'v'):
        'mobileControlGet of a native field\'s "keyboardType": as getTextAlign, the engine answers its default',
}

# compare: from Android 17 on the app's service is in the foreground while
# something sounds, as Android asks there of an app that plays sound in the
# background (LiveCodeService), with the reason: a difference from every
# Classes built here before it alike
SOUND_GOES_ON = (
    'an app with the Android Background Audio library goes on sounding when it is not on the screen: from Android 17 on '
    'its service is in the foreground while something sounds. On older Android, and in any other app, nothing changes')
SOUND_GOES_ON_SERVICE = {
    'code com/runrev/android/LiveCodeService.<init>:()V':
        'the service has the handler and the task with which it listens whether something sounds; ' + SOUND_GOES_ON,
}
SOUND_GOES_ON_ACTIVITY = {
    'code com/runrev/android/LiveCodeActivity.onPause:()V':
        'it tells the service that the app leaves the screen: ' + SOUND_GOES_ON,
    'code com/runrev/android/LiveCodeActivity.onResume:()V':
        'it tells the service that the app is on the screen: ' + SOUND_GOES_ON,
}

# compare: the LiveCodeActivity methods that pass nothing to an engine the
# activity did not start (one that started the app again in a new process,
# RelaunchActivity), each with the reason: a difference from LiveCode
# 9.6.3's Classes and from the first Classes built here alike
RELAUNCH_GUARDS = {
    'code com/runrev/android/LiveCodeActivity.onRestart:()V':
        'in an activity that started the app again in a new process (onCreate), which has no engine, it '
        'passes nothing to one: Android can still call that activity before it is destroyed, as it did '
        'with the configuration change of a density\'s return, which crashed on the null engine; an '
        'activity that started the engine does what it did',
    'code com/runrev/android/LiveCodeActivity.onResume:()V':
        'the same as onRestart: nothing to an engine the activity did not start. And ' +
        SOUND_GOES_ON_ACTIVITY['code com/runrev/android/LiveCodeActivity.onResume:()V'],
    'code com/runrev/android/LiveCodeActivity.onPause:()V':
        'the same as onRestart: nothing to an engine the activity did not start. And ' +
        SOUND_GOES_ON_ACTIVITY['code com/runrev/android/LiveCodeActivity.onPause:()V'],
    'code com/runrev/android/LiveCodeActivity.onNewIntent:(Landroid/content/Intent;)V':
        'the same as onRestart: nothing to an engine the activity did not start',
    'code com/runrev/android/LiveCodeActivity.onLowMemory:()V':
        'the same as onRestart: nothing to an engine the activity did not start',
    'code com/runrev/android/LiveCodeActivity.onConfigurationChanged:(Landroid/content/res/Configuration;)V':
        'the same as onRestart: nothing to an engine the activity did not start',
    'code com/runrev/android/LiveCodeActivity.onBackPressed:()V':
        'the same as onRestart: nothing to an engine the activity did not start',
    'code com/runrev/android/LiveCodeActivity.onKeyDown:(ILandroid/view/KeyEvent;)Z':
        'the same, and the key is Android\'s there (super.onKeyDown)',
    'code com/runrev/android/LiveCodeActivity.onActivityResult:(IILandroid/content/Intent;)V':
        'the same as onRestart: nothing to an engine the activity did not start',
    'code com/runrev/android/LiveCodeActivity.onRequestPermissionsResult:(I[Ljava/lang/String;[I)V':
        'the same as onRestart: nothing to an engine the activity did not start',
}

# compare: a wait that another thread asked to break is not put off
# (Engine.breakWait, which OXTAndroidBreakWait calls), with the reason: a
# difference from LiveCode 9.6.3's Classes and from every one built here
# before it alike
BREAK_WAIT_REASON = (
    'a wake-up asked for after another thread asked that the wait end (breakWait: the socket thread, with a '
    'socket that has data) is due at once, once: the engine\'s thread, on its way to wait as that was asked, '
    'took the wake-up due at once away with its own, and the socket was not looked at until the wait ended by '
    'itself (a "post" to a server in the same app stood still for a minute, a "get" until it timed out). With '
    'no such request the wake-up is scheduled as before')
BREAK_WAIT = {
    'code com/runrev/android/Engine.scheduleWakeUp:(IZ)V': BREAK_WAIT_REASON,
}

# compare: what the engine view and the activity do so that the engine
# finishes showing what it drew before the activity is destroyed
# (Engine.finishDrawing), each with the reason: a difference from LiveCode
# 9.6.3's Classes and from every one built here before it alike
FINISH_DRAWING = {
    'code com/runrev/android/Engine.scheduleWakeUp:(IZ)V':
        'it notes that the engine has not drawn as it yielded (m_wake_after_drawing), which invalidateBitmap '
        'then notes it has, for finishDrawing; the wake-up is scheduled as before. And ' + BREAK_WAIT_REASON,
    'code com/runrev/android/Engine.invalidateBitmap:(IIII)V':
        'it notes that the engine drew as it yielded (m_wake_after_drawing, for finishDrawing); it invalidates '
        'as before',
}
FINISH_DRAWING_ON_DESTROY = (
    'before the wake-up is cleared and the engine destroyed, the activity lets the engine finish showing what it '
    'drew (Engine.finishDrawing runs the wake-up the engine asked for as it drew, as the handler would have): '
    'Android 16 made the activity again for a density change while the engine was in the middle of that, and '
    'LiveCode 9.6.3\'s engine, destroyed there, went on from the drawing only to wait again, so Android\'s thread '
    'waited for it for good and the screen stayed black. An activity whose engine yielded without drawing is '
    'destroyed as before')

# compare: a stack made for one orientation keeps its shape on the large
# screens of Android 17 and newer, which leave an app that targets API 37 no
# orientation (LiveCodeActivity.ShapeLayout), each with the reason: a
# difference from LiveCode 9.6.3's Classes and from every one built here
# before it alike. No other app has that layout, nor has older Android, and
# there each of them does what it did
KEPT_SHAPE = {
    'code com/runrev/android/Engine.getDisplayOrientation:()I':
        'for a stack that keeps its shape it is the shape of the part of the window that the stack has '
        '(LiveCodeActivity.keptShape); for any other the configuration\'s orientation, as before',
    'code com/runrev/android/Engine.getDisplayRotation:()I':
        'for a stack that keeps its shape it is the display\'s rotation as that part sees it '
        '(LiveCodeActivity.keptRotation), so that the engine finds the orientation that the stack has; for any '
        'other the display\'s, as before',
}
KEPT_SHAPE_WORKAREA = (
    'for a stack that keeps its shape, only what its part of the window has of that (LiveCodeActivity.keepToPart)')
KEPT_SHAPE_VIEWPORT = (
    'for a stack that keeps its shape, the size of its part of the window (LiveCodeActivity.keepShape), as those '
    'metrics had it while Android itself kept the app\'s orientation')
KEPT_SHAPE_ON_CREATE = (
    'for an app that targets API 37, on Android 17 and newer, the layout that holds the stack is a ShapeLayout '
    'where the builder has written that the app is not made for every shape (losesOrientation), else the '
    'FrameLayout it was')
KEPT_SHAPE_ON_DESTROY = 'it lets go of that layout (s_shape_layout) as of the other views'
KEPT_SHAPE_SINCE_EDGE_TO_EDGE = {
    'code com/runrev/android/Engine.getEffectiveWorkarea:()Landroid/graphics/Rect;': KEPT_SHAPE_WORKAREA,
    'code com/runrev/android/Engine.getViewport:()Landroid/graphics/Rect;': KEPT_SHAPE_VIEWPORT,
    'code com/runrev/android/LiveCodeActivity.edgeToEdgeWindowBounds:(Landroid/graphics/Rect;)Z':
        'the window of a stack drawn edge to edge: ' + KEPT_SHAPE_WORKAREA,
    'code com/runrev/android/LiveCodeActivity.onCreate:(Landroid/os/Bundle;)V': KEPT_SHAPE_ON_CREATE,
    'code com/runrev/android/LiveCodeActivity.onDestroy:()V': KEPT_SHAPE_ON_DESTROY,
}

# compare: the user's permission for the local network, which Android 17 and
# newer want for an app that targets API 37 (LocalNetwork), each with the
# reason: a difference from LiveCode 9.6.3's Classes and from every one built
# here before it alike. An app that does not declare the permission, one that
# targets less, and any on older Android goes on at once, as before
LOCAL_NETWORK_REASON = (
    'the user\'s permission for the local network is asked for first, once in a run, by an app that targets API 37 '
    'and declares it, on Android 17 and newer (LocalNetwork); any other goes on at once, as before')
LOCAL_NETWORK = {
    'code com/runrev/android/URLLoader.run:()V':
        'before it connects to a host of the local network, ' + LOCAL_NETWORK_REASON + '. After a connection that '
        'was not made in time it says in Android\'s log when the missing permission is why; the script is told '
        '"timeout", as before',
    'code com/runrev/android/nativecontrol/BrowserControl.setUrl:(Ljava/lang/String;)V':
        'before it loads a page of the local network, ' + LOCAL_NETWORK_REASON,
    'code com/runrev/android/libraries/LibBrowserWebView.setUrl:(Ljava/lang/String;)V':
        'before it loads a page of the local network, ' + LOCAL_NETWORK_REASON,
    'code com/runrev/android/nativecontrol/VideoControl.setUrl:(Ljava/lang/String;)Z':
        'before it plays a video of the local network, ' + LOCAL_NETWORK_REASON,
    'code com/runrev/android/nativecontrol/VideoControl.setFile:(Ljava/lang/String;Z)Z':
        'a video of the local network that waits for that permission does not come in place of the file; the rest as '
        'before',
}
LOCAL_NETWORK_ANSWER = 'the answer to the request for the local network (its own code, 3) goes to LocalNetwork'
LOCAL_NETWORK_SINCE_PERMISSIONS = {
    'code com/runrev/android/Engine.onRequestPermissionsResult:(I[Ljava/lang/String;[I)V':
        LOCAL_NETWORK_ANSWER + '; any other as before',
}

# compare: a difference from a Classes that has LocalNetwork already, with the reason
LOCAL_NETWORK_WORDS = {
    'code com/runrev/android/LocalNetwork.explain:(Ljava/lang/String;)V':
        'the line in Android\'s log that says where to ask for the permission has the words that the Standalone '
        'Settings have now',
}

# compare: the camera app may read the file it writes the picture to, with the
# reason: a difference from every Classes built here before it alike
CAMERA_READS = {
    'code com/runrev/android/Engine.showCamera:(Ljava/lang/String;)V':
        'the camera app is allowed to read the picture\'s file as well as to write it, which Android has allowed it '
        'by itself so far: Android 17 announces that a later one stops to, and asks for both to be named',
}

# compare: a service that a script starts again right after it has stopped it, each with
# the reason: a difference from every Classes built here before it alike
SERVICE_STARTS_AGAIN = {
    'code com/runrev/android/Engine.startService:(Lcom/runrev/android/Engine$ServiceListener;)V':
        'who waits for a service that has not started yet goes on waiting when another one is asked for, where it was '
        'forgotten; and nobody waits for a service that Android refuses',
}
SERVICE_STARTS_AGAIN_ON_FINISH = (
    'who waits for the next service is not forgotten when the last one ends, which Android does after the script '
    'that stopped it has gone on: a service started again right after it was stopped did nothing')

# compare: the app's service (LiveCodeService), which Android starts and ends by
# itself too, each with the reason: a difference from every Classes built here
# before it alike
SERVICE_WITHOUT_APP = {
    'code com/runrev/android/LiveCodeService.onStartCommand:(Landroid/content/Intent;II)I':
        'a service that Android starts again by itself, when the app\'s process has ended, ends at once: it has no '
        'engine, and it stopped with a NullPointerException before. And ' + SOUND_GOES_ON,
    'code com/runrev/android/LiveCodeService.onDestroy:()V':
        'nor does it need one to end. And it stops listening whether something sounds',
    'code com/runrev/android/Engine.serviceListFind:(Ljava/util/ArrayList;'
    'Lcom/runrev/android/Engine$ServiceListener;)I':
        'nobody is found in a list that is not there: before a service has started, and once Android has ended it',
    'code com/runrev/android/Engine.stopService:(Lcom/runrev/android/Engine$ServiceListener;)V':
        'a service is stopped that Android has ended already, or that has not started yet, where it threw',
    'code com/runrev/android/Engine.handleFinishService:(Landroid/content/Context;)V':
        'a service that is stopped before anything has started in it ends, where it threw. And ' +
        SERVICE_STARTS_AGAIN_ON_FINISH,
}

# compare: what the activity and the engine view do to draw a stack edge to
# edge where the app asks for it (LiveCodeActivity.drawEdgeToEdge), each
# with the reason: a difference from LiveCode 9.6.3's Classes and from every
# one built here before it alike
EDGE_TO_EDGE = {
    'code com/runrev/android/Engine.getEffectiveWorkarea:()Landroid/graphics/Rect;':
        'for a stack drawn edge to edge it is the part of the engine view that no system bar, display cutout or '
        'keyboard covers (LiveCodeActivity.edgeToEdgeUncoveredArea), which the effective working screenRect '
        'gives a script; for any other stack the window\'s visible display frame, as before. And ' + KEPT_SHAPE_WORKAREA,
    'code com/runrev/android/Engine.getViewport:()Landroid/graphics/Rect;':
        'for a stack drawn edge to edge it is the whole of its window where it is on the screen, the bars and the '
        'cutout included (LiveCodeActivity.edgeToEdgeWindowBounds), which the screenRect gives a script; for any '
        'other stack the default display\'s metrics, as before. And ' + KEPT_SHAPE_VIEWPORT,
}
EDGE_TO_EDGE_ON_CREATE = (
    'on Android 11 and newer, an app whose manifest asks for it (the meta-data com.runrev.android.EDGE_TO_EDGE, '
    'which the builder writes for the Android card\'s "Edge to edge") is drawn edge to edge (drawEdgeToEdge): '
    'under the see-through status and navigation bars and into the cutout, padded by the keyboard only; an app '
    'that does not ask is laid out as before')
EDGE_TO_EDGE_ON_CONFIGURATION = (
    'for a stack drawn edge to edge, the bars\' icons follow the appearance (showBarsForAppearance, dark in the '
    'light one) when night mode changes; for any other stack it does what it did')

# compare: whether a permission exists (androidPermissionExists, and what
# androidHasPermission and androidRequestPermission ask first): a
# difference from every Classes compare knows
PERMISSION_EXISTS = {
    'code com/runrev/android/Engine.checkPermissionExists:(Ljava/lang/String;)Z':
        'the package manager is asked of the name first (permissionIsKnown, getPermissionInfo), and the walk of '
        'the permission groups is done only when it does not know it: Android 10 and newer list most permissions '
        'in no group (INTERNET, ACCESS_NETWORK_STATE), so the walk alone answered false for them, '
        'androidHasPermission returned empty and androidRequestPermission asked for nothing. A name either way '
        'knew is answered true as before, and one neither knows false',
}

# compare: whether the keyboard shows, where the stack is laid out by the
# window's insets (LiveCodeActivity.laysOutByInsets): a difference from
# LiveCode 9.6.3's Classes and from every one built here before it alike
KEYBOARD_BY_INSETS = {
    'code com/runrev/android/Engine.keyboardIsVisible:()Z':
        'on Android 11 and newer, where the activity lays the stack out by the window\'s insets '
        '(keepOutOfSystemBars, drawEdgeToEdge), the insets say whether the keyboard shows: there the window '
        'goes under the navigation bar, which Android 15\'s display metrics count in, so the sum took the '
        'navigation bar for a keyboard, the stack was told the keyboard showed at launch, and its working area '
        'fell back to the whole screen, the bottom of a stack under the navigation bar. Any other window is '
        'measured as before',
}
KEYBOARD_BY_INSETS_KEEP_OUT = (
    'it marks the stack laid out by the window\'s insets (laysOutByInsets), where the engine\'s view asks them '
    'whether the keyboard shows (Engine.keyboardIsVisible); the padding is as before')
KEYBOARD_BY_INSETS_DRAW = (
    'it marks the stack laid out by the window\'s insets (laysOutByInsets), as keepOutOfSystemBars does; the '
    'window is drawn as before')

# A browser control's page asks for a file (<input type="file">) or hands
# one over to download: before, a WebView with no onShowFileChooser and no
# DownloadListener did nothing for either, and the tap was lost. Now the
# phone's chooser opens (with its camera for pictures), and a download is
# fetched with the page's cookies and opened (BrowserFiles). No script sees a
# difference: no message, no property; a page that asks for neither is as
# before
FILES_FROM_PAGES = {
    'code com/runrev/android/nativecontrol/BrowserControl.createView:(Landroid/content/Context;)Landroid/view/View;':
        'the browser control\'s WebView gets a DownloadListener (BrowserFiles.Downloads), so a file the page '
        'hands over is downloaded and opened, where before the tap did nothing; its chrome client answers '
        'onShowFileChooser (an addition), where before a file input did nothing. And the page is no longer told to '
        'play plugins (NEWER_CALLS)',
    'code com/runrev/android/Engine.onActivityResult:(IILandroid/content/Intent;)V':
        'the result of the chooser a browser control\'s page opened (BrowserFiles.RESULT, 16001, a code no '
        'other activity of the engine uses) goes to BrowserFiles.onChooserResult; every other code as before',
}

# compare: the stack is given every size of its window (StackSize): a
# difference from LiveCode 9.6.3's Classes and from every one built here
# before it alike
WINDOW_SIZES = {
    'code com/runrev/android/Engine.<init>:(Landroid/content/Context;)V':
        'the engine\'s view makes the note of which size the stack has, in which window (StackSize), with nothing '
        'in it yet, and of the shape it keeps, none yet; and the handler of its wake-ups is told its thread '
        '(NEWER_CALLS); the rest as before',
    'code com/runrev/android/Engine.onSizeChanged:(IIII)V':
        'the stack is given every size of its window (StackSize.changes): a foldable opened or closed, another app '
        'beside it, a window dragged larger, and a turn that the engine had not asked for, all of which left it as '
        'it was before, partly out of sight or in a corner of its window. Its first size and those of a turn that '
        'the engine asked for are found as before, bar in another window than the last, whose space is measured '
        'anew. What only the keyboard makes of the view is still not given to it: whether it shows, the window\'s '
        'insets say on Android 11 and newer, and it is measured before that. A stack that is given a part of its '
        'window to keep its shape in, or the whole of it again (LiveCodeActivity.keptShape), finds its size as in '
        'another window',
}
WINDOW_SIZES_PADDING = (
    'it notes how much of the view the keyboard takes (LiveCodeActivity.keyboardHeight), which the engine\'s view '
    'adds to the height of a new window while the keyboard shows (Engine.onSizeChanged); the padding is as before')
WINDOW_SIZES_KEEP_OUT = {
    'code com/runrev/android/LiveCodeActivity$SystemBarsPadding.onApplyWindowInsets:(Landroid/view/View;'
    'Landroid/view/WindowInsets;)Landroid/view/WindowInsets;':
        WINDOW_SIZES_PADDING + '. Where the bars below the keyboard change and the padding does not, which gives '
        'the engine\'s view no new size, it tells that view so (Engine.barsBelowKeyboardChanged)',
}
WINDOW_SIZES_EDGE_TO_EDGE = {
    'code com/runrev/android/LiveCodeActivity$EdgeToEdge.onApplyWindowInsets:(Landroid/view/View;'
    'Landroid/view/WindowInsets;)Landroid/view/WindowInsets;': WINDOW_SIZES_PADDING,
}

# compare: calls that Android has called outdated, replaced by the ones it has
# in their place from MIN_API on. Both were asked the same things on Android 5,
# 9, 13 and 16, and answered the same: a difference from every released jar
NEWER_CALLS = {
    'member com/runrev/android/Engine$1.<init>:(Lcom/runrev/android/Engine;)V':
        'the handler of the engine\'s wake-ups is told the thread it is made on, which it took by itself before',
    'member com/runrev/android/Engine.m_view_layout:Landroid/widget/AbsoluteLayout;':
        'what holds the native views of widgets is a FrameLayout, whose views keep their place by their margins '
        '(Engine.nativeViewPlace); 363 views in 120 such holders were where they were in an AbsoluteLayout, and '
        'looked the same',
    'code com/runrev/android/Engine.getNativeLayerContainer:()Ljava/lang/Object;': 'a FrameLayout, as m_view_layout',
    'code com/runrev/android/Engine.createNativeLayerContainer:()Ljava/lang/Object;':
        'a FrameLayout, as m_view_layout',
    'code com/runrev/android/Engine.addNativeViewToContainer:(Ljava/lang/Object;Ljava/lang/Object;'
    'Ljava/lang/Object;)V': 'the view\'s first place, of no size, is one in a FrameLayout',
    'code com/runrev/android/Engine.setNativeViewRect:(Ljava/lang/Object;IIII)V':
        'the view\'s place is one in a FrameLayout',
    'code com/runrev/android/Engine.getPixelDensity:()F':
        'the density is that of the app\'s resources, the same number as the display\'s',
    'code com/runrev/android/Engine.setStatusbarVisibility:(Z)V':
        'Integer.valueOf in place of new Integer, which Java is to lose',
    'code com/runrev/android/billing/google/GoogleBillingProvider.addPurchaseToLocalInventory:'
    '(Lcom/runrev/android/billing/google/Purchase;)Z': 'Long.toString in place of new Long, which Java is to lose',
    'code com/runrev/android/nativecontrol/BrowserControl.setCanBounce:(Z)V':
        'Integer.valueOf in place of new Integer, which Java is to lose',
    'code com/runrev/android/libraries/LibBrowserWebView.<init>:(Landroid/content/Context;)V':
        'the browser widget\'s page is no longer told to play plugins (setPluginState), which does nothing since '
        'Android 4.3',
    'code com/runrev/android/BitmapView.initialize:()V':
        'the view\'s drawing cache is no longer switched off, which it is as it comes',
    'code com/runrev/android/BitmapView.drawSplashScreen:(Landroid/graphics/Canvas;)V':
        'the pictures are asked for with no theme, as they were without saying so',
    'code com/runrev/android/OpenGLView.initialize:()V':
        'the kind of surface is no longer given, which Android chooses by itself since version 3',
    'code com/runrev/android/nativecontrol/ExtVideoView.initVideoView:()V':
        'the kind of surface is no longer given, which Android chooses by itself since version 3',
    'code com/runrev/android/billing/google/IabHelper.queryInventoryAsync:(ZLjava/util/List;'
    'Lcom/runrev/android/billing/google/IabHelper$QueryInventoryFinishedListener;)V':
        'its handler names the thread it is made on, which it took by itself before',
    'code com/runrev/android/billing/google/IabHelper.consumeAsyncInternal:(Ljava/util/List;'
    'Lcom/runrev/android/billing/google/IabHelper$OnConsumeFinishedListener;'
    'Lcom/runrev/android/billing/google/IabHelper$OnConsumeMultiFinishedListener;)V':
        'its handler names the thread it is made on, which it took by itself before',
    'code com/runrev/android/CameraCompat.getNumberOfCameras:()I':
        'Android\'s Camera is asked as it is, not by the names of its methods, which Android 2.2 did not have',
    'code com/runrev/android/CameraCompat.getCameraInfo:(ILcom/runrev/android/CameraCompat$CameraInfo;)V':
        'the same',
    'member com/runrev/android/CameraCompat.<clinit>:()V': 'nothing is looked up by name any more',
    'member com/runrev/android/CameraCompat.initCompatibility:()V': 'nothing is looked up by name any more',
    'member com/runrev/android/CameraCompat.mCamera_getNumberOfCameras:Ljava/lang/reflect/Method;':
        'nothing is looked up by name any more',
    'member com/runrev/android/CameraCompat.mCamera_getCameraInfo:Ljava/lang/reflect/Method;':
        'nothing is looked up by name any more',
    'member com/runrev/android/CameraCompat.mCameraInfo_class:Ljava/lang/Class;':
        'nothing is looked up by name any more',
    'member com/runrev/android/CameraCompat.mCameraInfo_instance:Ljava/lang/Object;':
        'nothing is looked up by name any more',
    'member com/runrev/android/CameraCompat.mCameraInfo_facing:Ljava/lang/reflect/Field;':
        'nothing is looked up by name any more',
    'member com/runrev/android/CameraCompat.mCameraInfo_orientation:Ljava/lang/reflect/Field;':
        'nothing is looked up by name any more',
}
# (a jar that FILES_FROM_PAGES is for has the reason of this one there)
NEWER_CALLS_SINCE_FILES_FROM_PAGES = {
    'code com/runrev/android/nativecontrol/BrowserControl.createView:(Landroid/content/Context;)Landroid/view/View;':
        'the browser control\'s page is no longer told to play plugins, as the browser widget\'s',
}

# compare: a script's JavaScript for a page, of a browser control and of the
# browser widget
TABS_IN_JAVASCRIPT = {
    'code com/runrev/android/nativecontrol/BrowserControl.escapeJSString:(Ljava/lang/String;)Ljava/lang/String;':
        'a tab, a backspace and a form feed are given to the page as they are. Each was a return, which is an error in '
        'a text, and which ends a comment that begins with // and a statement such as return; between other words '
        'the two are the same to JavaScript',
    'code com/runrev/android/libraries/LibBrowserWebView.escapeJSString:(Ljava/lang/String;)Ljava/lang/String;':
        'the same, for the browser widget',
}

# build: the calls that Android has called outdated and that stay, as javac
# names them, each with the reason, by the source they are in (below
# OUTDATED_IN, or with a / before it below JAVA_ROOT). A class that is
# outdated itself stands for all that is in it.
OUTDATED_IN = 'com/runrev/android/'
OUTDATED = (
    ('the cameras a script asks about. What came in its place lists others too (one that only measures depth, one '
     'on USB), so some phones would answer otherwise',
     {'CameraCompat.java': ('Camera in android.hardware',)}),
    ('the app\'s size on the screen. The window\'s own (WindowMetrics, Android 11) has the system\'s bars in it, so '
     'the numbers are others: 2340 high for 2138 on Android 13',
     {'Engine.java': ('getDefaultDisplay() in WindowManager', 'getMetrics(DisplayMetrics) in Display',
                      'getRealMetrics(DisplayMetrics) in Display')}),
    ('what came in its place does the same, and is there from a newer Android on than an app can ask for',
     {'LiveCodeActivity.java': ('getDefaultDisplay() in WindowManager',),
      'Alert.java': ('VIBRATOR_SERVICE in Context', 'vibrate(long[],int) in Vibrator'),
      'Email.java': ('fromHtml(String) in Html',),
      'NotificationModule.java': ('Builder(Context) in Builder', 'setDefaults(int) in Builder'),
      'RelaunchActivity.java': ('overridePendingTransition(int,int) in Activity',),
      'SensorModule.java': ('Criteria in android.location',
                            'requestLocationUpdates(long,float,Criteria,LocationListener,Looper) in LocationManager')}),
    ('older Android asks for it, and newer does it by itself, or asks another way too',
     {'LiveCodeActivity.java': ('onBackPressed() in Activity', 'setDecorFitsSystemWindows(boolean) in Window',
                                'FLAG_TRANSLUCENT_STATUS in LayoutParams',
                                'FLAG_TRANSLUCENT_NAVIGATION in LayoutParams', 'setStatusBarColor(int) in Window',
                                'setNavigationBarColor(int) in Window',
                                'setStatusBarContrastEnforced(boolean) in Window'),
      'SensorModule.java': ('onStatusChanged(String,int,Bundle) in LocationListener',
                            'LocationProvider in android.location'),
      'BitmapView.java': ('setDither(boolean) in Drawable',)}),
    ('which of the phone\'s volumes the sound has. Nobody has compared by ear what the one in its place does',
     {'Alert.java': ('setAudioStreamType(int) in MediaPlayer',),
      'nativecontrol/ExtVideoView.java': ('setAudioStreamType(int) in MediaPlayer',)}),
    ('the box with the turning wheel that a script shows. Android has no other that looks the same',
     {'BusyIndicator.java': ('ProgressDialog in android.app',)}),
    ('the colour that a script reads of a control. Android has no other call with the same answer',
     {'nativecontrol/NativeControl.java': ('getDrawingCacheBackgroundColor() in View',)}),
    ('Samsung\'s own file, as it came',
     {'/com/sec/android/iap/sample/helper/SamsungIapHelper.java': ('ProgressDialog in android.app',
                                                                  'AsyncTask in android.os')}),
    ('keeps the screen on for a script (mobileLockIdleTimer). What came in its place is a flag of the window, which '
     'Android lets go of with the window',
     {'Engine.java': ('FULL_WAKE_LOCK in PowerManager',)}),
    ('text that comes as one key event with all its characters, as Android sent it up to version 9',
     {'Engine.java': ('ACTION_MULTIPLE in KeyEvent', 'getCharacters() in KeyEvent')}),
    ('shows the keyboard where the screen lies on its side, which SHOW_IMPLICIT does not',
     {'Engine.java': ('SHOW_FORCED in InputMethodManager',)}),
    ('leaves the room for the keyboard to the app (the keyboard drawn over the stack). What came in its place is '
     'there from Android 11 on',
     {'Engine.java': ('SOFT_INPUT_ADJUST_RESIZE in LayoutParams',),
      'LiveCodeActivity.java': ('SOFT_INPUT_ADJUST_RESIZE in LayoutParams',)}),
    ('whether the window has the whole screen. What came in its place is there from Android 11 on, and does not say',
     {'Engine.java': ('FLAG_FULLSCREEN in LayoutParams',)}),
    ('says which part of the stack is drawn again. Android looks at it only where an app draws without the graphics '
     'chip, and there the whole would be slower',
     {'Engine.java': ('invalidate(int,int,int,int) in View',)}),
    ('reads what another program sent, of whatever kind it is. What came in its place needs to know the kind, or is '
     'there from Android 13 on',
     {'Engine.java': ('get(String) in BaseBundle',),
      'NFCModule.java': ('<T>getParcelableExtra(String) in Intent',),
      'RelaunchActivity.java': ('<T>getParcelableExtra(String) in Intent',),
      'billing/google/IabHelper.java': ('<T>getParcelable(String) in Bundle', 'get(String) in BaseBundle')}),
    ('runs on older Android alone, where there is no other',
     {'Engine.java': ('ACTION_MEDIA_SCANNER_SCAN_FILE in Intent', 'getAllNetworks() in ConnectivityManager')}),
    ('Android 5 and 6 call only this one, and newer Android calls it from the one in its place',
     {'nativecontrol/BrowserControl.java': ('shouldOverrideUrlLoading(WebView,String) in WebViewClient',
                                            'onReceivedError(WebView,int,String,String) in WebViewClient'),
      'libraries/LibBrowser.java': ('shouldOverrideUrlLoading(WebView,String) in WebViewClient',
                                    'onReceivedError(WebView,int,String,String) in WebViewClient')}),
    ('lets a page that is a file read the files beside it, as stacks have their pages. There is nothing in its place '
     'for a file: address',
     {'nativecontrol/BrowserControl.java': ('setAllowFileAccessFromFileURLs(boolean) in WebSettings',
                                            'setAllowUniversalAccessFromFileURLs(boolean) in WebSettings'),
      'libraries/LibBrowser.java': ('setAllowFileAccessFromFileURLs(boolean) in WebSettings',
                                    'setAllowUniversalAccessFromFileURLs(boolean) in WebSettings')}),
)

# The name in a certificate beside that of the host, for a secure socket
CERTIFICATE_NAMES = {
    'code com/runrev/android/Engine.hostNameMatchesCertificateDNSName:(Ljava/lang/String;Ljava/lang/String;)Z':
        'a name for all hosts of a domain ("*.example.com") is for the domain, too, when the host\'s name is the '
        'domain\'s as a whole; and a capital "I" is an "i" in every language of the phone, in Turkish too',
}

# What the engine, a database, a page or a server reads is the same text in
# every language of the phone. String.format and SimpleDateFormat write the
# digits of Arabic, Persian, Bengali and some others there. A difference from
# every released jar (test_android_phone_language.py)
NOTIFICATION_NUMBERS = 'the number in what it asks of the notifications\' database has the digits that SQL knows'
PHONE_LANGUAGE = {
    'code com/runrev/android/Engine.rectToString:(IIII)Ljava/lang/String;':
        'the rects of the screen have the digits that the engine reads (OXTScreenDC::platform_getdisplays)',
    'code com/runrev/android/NotificationModule.getNotificationDetails:(J)Z': NOTIFICATION_NUMBERS,
    'code com/runrev/android/NotificationModule.dispatchNotifications:()V': NOTIFICATION_NUMBERS,
    'code com/runrev/android/NotificationModule.removeNotification:(Landroid/content/Context;J)V':
        NOTIFICATION_NUMBERS,
    'code com/runrev/android/NotificationModule.setupStatusBarNotification:(Landroid/content/Context;)V':
        NOTIFICATION_NUMBERS,
    'code com/runrev/android/libraries/LibBrowserWebView.executeJavaScript:(Ljava/lang/String;)Ljava/lang/String;':
        'the page gives its answer the number that the engine waits for, in the same digits',
    'code com/runrev/android/nativecontrol/BrowserControl.executeJavaScript:(Ljava/lang/String;)Ljava/lang/String;':
        'the page gives its answer the number that the engine waits for, in the same digits',
    'code com/runrev/android/billing/samsung/SamsungBillingProvider$2.onSucceedGetItemList:'
    '(Ljava/util/ArrayList;)V': 'the date that Samsung\'s server is given has the digits that it reads',
}

# compare: another app that a script waits for, and that is not there or can't be started
OTHER_APPS_CANCEL = (
    'where no app does this, or this one may not start it, it is as if the user had canceled '
    '(Engine.startActivityOrCancel). Android throws there, which the engine forgets, and the script waited for ever')
OTHER_APPS_PHOTO = (
    'where no app takes or has photos, or this one may not start it, mobilePickPhoto gives "source not available" '
    '(Engine.startPhotoActivity). Android throws there, which the engine forgets, and the script waited for ever')
OTHER_APPS = {
    'code com/runrev/android/Engine.sendEmail:()V': OTHER_APPS_CANCEL,
    'code com/runrev/android/Engine.composeTextMessage:(Ljava/lang/String;Ljava/lang/String;)V': OTHER_APPS_CANCEL,
    'code com/runrev/android/Engine.pickMedia:(Ljava/lang/String;)V': OTHER_APPS_CANCEL,
    'code com/runrev/android/Contact.pickContact:()V': OTHER_APPS_CANCEL,
    'code com/runrev/android/Contact.showContact:(I)V': OTHER_APPS_CANCEL,
    'code com/runrev/android/Contact.createContact:()V': OTHER_APPS_CANCEL,
    'code com/runrev/android/Contact.updateContact:(Ljava/util/Map;Ljava/lang/String;Ljava/lang/String;'
    'Ljava/lang/String;)V': OTHER_APPS_CANCEL,
    'code com/runrev/android/CalendarEvents.createCalendarEvent:()V': OTHER_APPS_CANCEL,
    'code com/runrev/android/Engine.showLibrary:()V': OTHER_APPS_PHOTO,
    'code com/runrev/android/Engine.showCamera:(Ljava/lang/String;)V': OTHER_APPS_PHOTO,
    'code com/runrev/android/Engine.runActivity:(Landroid/content/Intent;'
    'Lcom/runrev/android/EngineApi$ActivityResultCallback;)V':
        'an external or a library that runs an activity which can\'t be started gets the exception, as before, and '
        'the next one runs: it was told that one was running already, for as long as the app ran',
    'code com/runrev/android/Engine.onDestroy:()V':
        'whoever waits for the activity that runActivity has started waits no more when Android destroys the app\'s: '
        'the app hung there',
}

# compare: what another app, or Android, answers that is empty or can't be read here. What is thrown
# where Android calls the app ends it
ANSWERS_OF_A_CONTACT = (
    'an app that says that all went well and names nothing that can be read here gives 0 (Engine.contactOfResult), '
    'as one that names nothing at all did. The others ended this app')
ANSWERS_OF_AN_EVENT = (
    'an app that says that all went well and names no event that can be read here gives the number that the '
    'event\'s address ends with, or none (Engine.eventOfResult). It ended this app')
ANSWERS_LATE = (
    'Android can make the activity anew while another app is in front. The answer comes to an engine that has '
    'asked for nothing then, and no longer ends the app')
ANSWERS_WITHOUT_ACTION = 'an intent that does not say what it is for is for nothing here. It ended the app'
ENGINE_THEN = (
    'the engine that is told is the one that was there when this came. There may be none any more when it is its '
    'turn, which ended the app')
ANSWERS = {
    'code com/runrev/android/Engine.onPickContactResult:(ILandroid/content/Intent;)V': ANSWERS_OF_A_CONTACT,
    'code com/runrev/android/Engine.onUpdateContactResult:(ILandroid/content/Intent;)V': ANSWERS_OF_A_CONTACT,
    'code com/runrev/android/Engine.onCreateContactResult:(ILandroid/content/Intent;)V': ANSWERS_OF_A_CONTACT,
    'code com/runrev/android/Engine.onShowContactResult:(ILandroid/content/Intent;)V': ANSWERS_OF_A_CONTACT,
    'code com/runrev/android/Engine.onCreateCalendarEventResult:(ILandroid/content/Intent;)V': ANSWERS_OF_AN_EVENT,
    'code com/runrev/android/Engine.onUpdateCalendarEventResult:(ILandroid/content/Intent;)V': ANSWERS_OF_AN_EVENT,
    'code com/runrev/android/Engine.onShowCalendarEventResult:(ILandroid/content/Intent;)V': ANSWERS_OF_AN_EVENT,
    'code com/runrev/android/Engine.onMediaResult:(ILandroid/content/Intent;)V':
        'an app that says that all went well and names no sound or film that can be read here gives an empty path, '
        'as one that names nothing at all did. The others ended this app',
    'code com/runrev/android/Engine.onImageResult:(ILandroid/content/Intent;)V':
        'every answer but "all went well" is a cancel, and the file for the camera\'s picture is forgotten then, '
        'too: the next picture from the library was read from it. A picture that is too large for the memory gives '
        'the error of one that can\'t be read. It ended the app',
    'code com/runrev/android/Engine.onEmailResult:(ILandroid/content/Intent;)V': ANSWERS_LATE,
    'code com/runrev/android/Engine.onActivityResult:(IILandroid/content/Intent;)V': ANSWERS_LATE,
    'code com/runrev/android/billing/google/GoogleBillingProvider.onActivityResult:(IILandroid/content/Intent;)V':
        ANSWERS_LATE,
    'code com/runrev/android/Engine.getLaunchData:()Ljava/util/Map;':
        'what another app has put beside the address, and can\'t be read here, is left out. There was no launch '
        'data at all then',
    'code com/runrev/android/Engine$6.sendKeyEvent:(Landroid/view/KeyEvent;)Z':
        'a key event of many characters that has none is none. It ended the app',
    'code com/runrev/android/NFCModule.handleIntent:(Landroid/content/Intent;)V':
        'an intent that says that there is a tag, and has none that can be read, is none. It ended the app',
    'code com/runrev/android/PushReceiver.onReceive:(Landroid/content/Context;Landroid/content/Intent;)V':
        ANSWERS_WITHOUT_ACTION,
    'code com/runrev/android/NotificationModule.onReceive:(Landroid/content/Context;Landroid/content/Intent;)Z':
        ANSWERS_WITHOUT_ACTION + '. And ' + ENGINE_THEN,
    'code com/runrev/android/NotificationModule.handleRemoteRegistration:(Landroid/content/Context;'
    'Ljava/lang/String;)V': ENGINE_THEN,
    'code com/runrev/android/NotificationModule.handleRemoteRegistrationError:(Landroid/content/Context;'
    'Ljava/lang/String;)V': ENGINE_THEN,
    'member com/runrev/android/NotificationModule$1.<init>:()V': ENGINE_THEN,
    'code com/runrev/android/NotificationModule$1.run:()V': ENGINE_THEN,
    'member com/runrev/android/NotificationModule$2.<init>:(Ljava/lang/String;)V': ENGINE_THEN,
    'code com/runrev/android/NotificationModule$2.run:()V': ENGINE_THEN,
    'member com/runrev/android/NotificationModule$3.<init>:()V': ENGINE_THEN,
    'code com/runrev/android/NotificationModule$3.run:()V': ENGINE_THEN,
    'code com/runrev/android/SensorModule$LocationTracker$2.run:()V':
        'the last place may be forgotten again when it is its turn to be told. It ended the app',
    'code com/runrev/android/SensorModule$LocationTracker.register:(Z)Z':
        'where nothing on the phone knows the place, it is not tracked, as where the app may not. Android threw '
        'there, which also ended the app as it came to the front again',
    'code com/runrev/android/Engine.onSizeChanged:(IIII)V':
        'a window that is being put away, and has no width or no height, changes nothing. There is no picture of '
        'that size, and asking Android for it ended the app',
    'code com/runrev/android/LCBInvocationHandler.invoke:(Ljava/lang/Object;Ljava/lang/reflect/Method;'
    '[Ljava/lang/Object;)Ljava/lang/Object;':
        'an xTalk Builder handler that gives Java nothing where a number or a boolean is due has answered 0 or '
        'false. Java threw, which ended the app where Android had called it',
}

# compare: what a page's link starts
PAGES_LINKS = (
    'a link that Android starts nothing for, whatever the reason, is an address that the page can\'t load. Some of '
    'the reasons ended the app. And the selector of an intent is held to what a browser may start, as Android\'s '
    'own browser does')
PAGES = {
    'code com/runrev/android/nativecontrol/BrowserControl.useExternalHandler:(Ljava/lang/String;)Z': PAGES_LINKS,
    'code com/runrev/android/libraries/LibBrowserWebView.useExternalHandler:(Landroid/content/Context;'
    'Ljava/lang/String;)Z': PAGES_LINKS,
}

# compare: files, and what a database has answered, that are given back once they are not needed. Java
# does so only when it looks for what nobody holds, and Android refuses an app more than it may have open
CLOSED_SOUND = (
    'the sound\'s file is closed once the player has it (SoundModule.setSource). It stayed open until Java looked '
    'for what nobody holds')
CLOSED_HANDLE = (
    'the handle of the object that hears of the end is given back wherever it lies in memory: one that is less than '
    '0, as Android 11 and newer make them, never was')
CLOSED_VIDEO = (
    'the video\'s file is held until there is another video, and closed then. Java could close it while the view '
    'had still to open it again, as after a "stop", and the video did not play')
CLOSED_CONTACTS = 'what the contacts\' database has answered is closed'
CLOSED_QUEUED_SOUND = (
    'a queued sound that Android can\'t play leaves the queue. It ended the one that played, and the channel said that '
    'it played, without a sound')
CLOSED = {
    'code com/runrev/android/SoundModule.playSound:(Ljava/lang/String;ZZ)Z': CLOSED_SOUND,
    'code com/runrev/android/SoundModule$SoundChannel$SoundPlayer.setSound:(Ljava/lang/String;ZZLjava/lang/String;'
    'ZJ)Z': CLOSED_SOUND + '. And the handle of the object that hears of the end is Java\'s only for a sound that '
            'plays: the engine gives back that of any other',
    'code com/runrev/android/SoundModule$SoundChannel$SoundPlayer.release:()V': CLOSED_HANDLE,
    'code com/runrev/android/SoundModule$SoundChannel$SoundPlayer.reset:()V': CLOSED_HANDLE,
    'code com/runrev/android/nativecontrol/VideoControl.setFile:(Ljava/lang/String;Z)Z': CLOSED_VIDEO,
    'code com/runrev/android/nativecontrol/VideoControl$8.run:()V': CLOSED_VIDEO,
    'member com/runrev/android/SoundModule$SoundChannel.playerComplete:(J)V': CLOSED_QUEUED_SOUND,
    'code com/runrev/android/SoundModule$SoundChannel$SoundPlayer$1.onCompletion:(Landroid/media/MediaPlayer;)V':
        CLOSED_QUEUED_SOUND,
    'code com/runrev/android/nativecontrol/NativeControlModule.removeControl:(Ljava/lang/Object;)V':
        'a browser that is deleted ends its page (BrowserControl.onRemoved), which went on, with its sound for example, '
        'until Java looked for what nobody holds',
    'code com/runrev/android/NotificationModule.getNotificationDetails:(J)Z':
        'the notifications\' database, and what it has answered, are closed',
    'code com/runrev/android/Contact.getContactData:(I)Ljava/util/Map;': CLOSED_CONTACTS,
    'code com/runrev/android/Contact.addContact:(Ljava/util/Map;)I':
        CLOSED_CONTACTS + '. And its number is that of the contact that has what was added. It was that of the last one '
        'in the list, which is somebody else when Android adds it to a contact that is there already',
    'code com/runrev/android/Contact.findContact:(Ljava/lang/String;)V':
        CLOSED_CONTACTS + '. And a contact that has no name is passed by: the search ended at it, and gave what the '
        'one before had found',
}
CLOSED_INDICATORS = 'a busy indicator that is hidden is forgotten. Each one stayed, with all that it shows'
CLOSED.update({key: CLOSED_INDICATORS for key in (
    'member com/runrev/android/BusyIndicator.m_progress_dialog_array_pos:I',
    'code com/runrev/android/BusyIndicator.<init>:(Lcom/runrev/android/Engine;)V',
    'code com/runrev/android/BusyIndicator.showBusyIndicator:(Ljava/lang/String;)V',
    'code com/runrev/android/BusyIndicator.hideBusyIndicator:()V',
    'code com/runrev/android/BusyIndicator.backPressed:()V')})

# compare: what fails, and where that is looked at now
FAILS_TO_LOAD = (
    'whatever Android throws for an address, a header or a timeout that it does not take, or for an app that may not '
    'use the network, is an error for the script. Some of it was forgotten, and the script waited for ever')
FAILS_TO_SHARE = (
    'the app that reads a shared file asks on a thread of its own, while this one may share another: the list is '
    'one that several threads can use, and a file that is not in it (any more) is not there. That threw in the other '
    'app')
FAILS = {
    'code com/runrev/android/NetworkModule.loadURL:(ILjava/lang/String;Ljava/lang/String;)Z': FAILS_TO_LOAD,
    'code com/runrev/android/NetworkModule.postURL:(ILjava/lang/String;Ljava/lang/String;[B)Z': FAILS_TO_LOAD,
    'code com/runrev/android/NetworkModule.putURL:(ILjava/lang/String;Ljava/lang/String;[B)Z': FAILS_TO_LOAD,
    'code com/runrev/android/URLLoader.<init>:(ILjava/lang/String;)V':
        'the name and the password of an address are one line, however long they are. Android refused those of more '
        'than 57 characters',
    'code com/runrev/android/URLLoader.run:()V': FAILS_TO_LOAD + '. And nothing at all can be put into an address, '
        'and the connection is given back also after an error. A put is over when the server has answered for an engine '
        'that asks for it so (putURLAndWait), and when all is sent for LiveCode\'s. Nothing is told of it after that',
    'code com/runrev/android/URLLoader.setMethod:(Ljava/lang/String;)V':
        'the answer to a put is asked for, which takes a connection with input by Java\'s rules. Android does not look '
        'at that until now',
    'code com/runrev/android/Engine.launchUrl:(Ljava/lang/String;)V':
        'tryLaunchUrl does it, which tells this tree\'s engine whether an app opens the address. And the file that it '
        'looks into for its kind is closed',
    'code com/runrev/android/nativecontrol/ExtVideoView.openVideo:()V':
        'a video that the app may not open is one that can\'t be opened (playerError). It ended the app when the '
        'player came into sight',
    'code com/runrev/android/Alert.doBeep:(I)V':
        'a beep that can\'t be heard leaves the player as it was at first. No later one was heard either',
    'code com/runrev/android/Email.addAttachment:(Landroid/net/Uri;Ljava/lang/String;Ljava/lang/String;)Z':
        'a file that there is not has no address, and is left out. The mail app was given none for it',
    'member com/runrev/android/FileProvider.m_infos:Ljava/util/HashMap;': FAILS_TO_SHARE,
    'code com/runrev/android/FileProvider.<init>:(Landroid/content/Context;)V': FAILS_TO_SHARE,
    'code com/runrev/android/FileProvider.addPath:(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;ZI)'
    'Landroid/net/Uri;': FAILS_TO_SHARE,
    'code com/runrev/android/FileProvider.removePath:(Ljava/lang/String;)V': FAILS_TO_SHARE,
    'code com/runrev/android/FileProvider.doGetType:(Landroid/net/Uri;)Ljava/lang/String;': FAILS_TO_SHARE,
    'code com/runrev/android/FileProvider.doOpenFile:(Landroid/net/Uri;)Landroid/os/ParcelFileDescriptor;':
        FAILS_TO_SHARE,
    'code com/runrev/android/FileProvider.doQuery:(Landroid/net/Uri;[Ljava/lang/String;Ljava/lang/String;'
    '[Ljava/lang/String;Ljava/lang/String;)Landroid/database/Cursor;': FAILS_TO_SHARE,
}

# compare: what differs from every released jar alike, where it has such code. The reason comes beside
# the one that EXPECTED has for that jar (expected_of). The jar of a release that has all this itself
# is named in HAVE_EVERY_JAR when EXPECTED gets it
EVERY_JAR = {**OTHER_APPS, **ANSWERS, **PAGES, **CLOSED, **FAILS}
HAVE_EVERY_JAR = ()

# compare: what a build from this repository's sources does differently
# from a released runtime's Classes, by the released jar's SHA-256, each
# with the reason. A key is "class X", "member X.name:descriptor" (gone or
# changed) or "code X.name:descriptor" (the method's code differs).
EXPECTED = {
    # oxt-runtimes-1.15's Runtime/Android/Classes (LiveCode Community
    # 9.6.3's, built 2021-07-26), carried in every runtimes asset since
    'c10841215d429fdc084025805c1abfcaef2e2f8086da4af9cf5935f36159dbc0': {
        **CERTIFICATE_NAMES,
        **PHONE_LANGUAGE,
        **TABS_IN_JAVASCRIPT,
        **WINDOW_SIZES,
        **NEWER_CALLS,
        **KEPT_SHAPE,
        **LOCAL_NETWORK,
        **CAMERA_READS,
        **SERVICE_WITHOUT_APP,
        **SERVICE_STARTS_AGAIN,
        **SOUND_GOES_ON_SERVICE,
        **FILES_FROM_PAGES,
        # LiveCode's later edits of the same code, which this tree has
        'code com/runrev/android/Engine.updateKeyboardVisible:()V':
            'LiveCode\'s later fix: when the keyboard shows or hides while the engine waits for an event, '
            'it wakes the engine (doProcess, as every other event here does), so keyboardActivated and '
            'keyboardDeactivated are sent then, not at the next event',
        'code com/runrev/android/FileProvider.validQuery:([Ljava/lang/String;)Z':
            'LiveCode\'s later fix: another app that asks for a file the app shares (mobileComposeMail\'s '
            'attachments) with no projection, which Android\'s contract reads as every column, got an '
            'exception (projection.length of null), and now gets the columns',
        'code com/runrev/android/FileProvider.doQuery:(Landroid/net/Uri;[Ljava/lang/String;Ljava/lang/String;'
        '[Ljava/lang/String;Ljava/lang/String;)Landroid/database/Cursor;':
            'the same fix: with no projection, every column the file has',
        # OXT-Beyond's changes for API 31 and newer
        'code com/runrev/android/NotificationModule.resetTimer:(Landroid/content/Context;)V':
            'the alarm\'s PendingIntent says FLAG_IMMUTABLE on Android 12 and newer, which threw without it '
            '(Utils.immutablePendingIntentFlags); older Android is given 0 as before',
        'code com/runrev/android/NotificationModule.createNotificationContentIntent:(Landroid/content/Context;)'
        'Landroid/app/PendingIntent;':
            'the notification\'s PendingIntent: FLAG_IMMUTABLE on Android 12 and newer, as resetTimer',
        'code com/runrev/android/NotificationModule.createNotificationCancelIntent:(Landroid/content/Context;I)'
        'Landroid/app/PendingIntent;':
            'the notification\'s cancel PendingIntent: FLAG_IMMUTABLE on Android 12 and newer, as resetTimer',
        'code com/runrev/android/NotificationModule.registerForRemoteNotifications:(Ljava/lang/String;)Z':
            'the C2DM registration\'s PendingIntent: FLAG_IMMUTABLE on Android 12 and newer, as resetTimer',
        'code com/runrev/android/NFCModule.startDispatch:()V':
            'NFC foreground dispatch\'s PendingIntent says FLAG_MUTABLE on Android 12 and newer (Android adds '
            'the tag to it), which threw without it (Utils.mutablePendingIntentFlags)',
        # OXT-Beyond's changes for API 33 and newer
        'code com/runrev/android/NotificationModule.createLocalNotification:(Ljava/lang/String;Ljava/lang/String;'
        'Ljava/lang/String;JZI)J':
            'on Android 13 and newer, an app whose manifest declares POST_NOTIFICATIONS (the Android card\'s '
            '"Post Notifications") asks the user once a run to let it post notifications when it schedules one '
            'and may not (requestPostNotifications); an app that does not declare it is never asked, as before, '
            'and the notification is scheduled as before either way',
        'code com/runrev/android/Engine.onRequestPermissionsResult:(I[Ljava/lang/String;[I)V':
            'only androidRequestPermission\'s request code answers it, not the notification module\'s; and '
            'a request that Android answers with no results (interrupted, or made while another showed) answers '
            'false, where reading the first result threw. And ' + LOCAL_NETWORK_ANSWER,
        'code com/runrev/android/Engine.askPermission:(Ljava/lang/String;)Z':
            'on Android 13 and newer, WRITE_EXTERNAL_STORAGE counts as granted without asking for an app that '
            'declares it (the Android card\'s "Write External Storage") and targets API 30 or newer '
            '(grantedWithoutAsking): Android refuses it there without asking, and it gives such an app nothing, '
            'so what the engine asks for it first (specialFolderPath("external documents") and ("external '
            'cache"), mobileExportImageToAlbum, androidRequestPermission) failed; every other permission, an app '
            'that does not declare it, and Android 12 and older are asked as before',
        'code com/runrev/android/Engine.checkHasPermissionGranted:(Ljava/lang/String;)Z':
            'the same: androidHasPermission answers true for WRITE_EXTERNAL_STORAGE there',
        'code com/runrev/android/Engine.exportImageToAlbum:([BLjava/lang/String;Ljava/lang/String;)'
        'Ljava/lang/String;':
            'on Android 10 and newer the image is added to the shared Pictures folder through MediaStore '
            '(exportImageToMediaStore), as Android asks; writing the file there failed on Android 10, and on '
            'Android 11 and newer for a name that another app\'s picture has (MediaStore names the new one '
            'apart). The same folder, name and answer otherwise, a picture the app added before is written over '
            'as before, and Android 9 and older write the file as before',
        # OXT-Beyond's changes for API 35 and 36
        'code com/runrev/android/LiveCodeActivity.onCreate:(Landroid/os/Bundle;)V':
            'on Android 13 and newer it registers a back callback that does what onBackPressed does '
            '(registerBackCallback): Android 16 and newer call only that for an app that targets API 36, and '
            'ignore it below that, where onBackPressed is called as before; and on Android 15 and newer, for an '
            'app that targets API 35 or newer, which Android draws edge to edge, it pads the view that holds the '
            'stack by the system bars, the cutout and the keyboard (keepOutOfSystemBars), so the stack keeps the '
            'area it had; an app that targets less is laid out as before. Made again in a process whose engine '
            'has run, it starts the app again in a new process (RelaunchActivity) where the manifest declares '
            'that, instead of starting the engine a second time, which Android 11 and newer stop for an app '
            'that targets API 30 or newer (fdsan); without the declaration it starts the engine as before. '
            'And ' + KEPT_SHAPE_ON_CREATE + '. And ' + EDGE_TO_EDGE_ON_CREATE,
        # OXT-Beyond: the engine runs once in a process
        'code com/runrev/android/LiveCodeActivity.onDestroy:()V':
            'once the engine has finished and the activity is finishing (the stack quit, as an unhandled '
            'backKey quits it, or the user closed the app), the process ends (endProcess), so that the app '
            'opened again starts its engine in a new process, as after Android ends the process: opened again '
            'in the same one, its second engine was stopped on Android 11 and newer (fdsan). Not for a '
            'configuration change; and an activity that started the app again in a new process (onCreate) has '
            'no engine to finish. And ' + FINISH_DRAWING_ON_DESTROY + '. And ' + KEPT_SHAPE_ON_DESTROY,
        **RELAUNCH_GUARDS,
        **FINISH_DRAWING,
        **EDGE_TO_EDGE,
        **PERMISSION_EXISTS,
        **KEYBOARD_BY_INSETS,
        'code com/runrev/android/LiveCodeActivity.onConfigurationChanged:(Landroid/content/res/Configuration;)V':
            RELAUNCH_GUARDS['code com/runrev/android/LiveCodeActivity.onConfigurationChanged:'
                            '(Landroid/content/res/Configuration;)V'] + '. And ' + EDGE_TO_EDGE_ON_CONFIGURATION,
        'code com/runrev/android/BusyIndicator.showBusyIndicator:(Ljava/lang/String;)V':
            'the busy indicator\'s dialog gets the same back callback on Android 13 and newer (Android 16 sends '
            'an app that targets API 36 no KEYCODE_BACK), which does what its key listener does',
        'code com/runrev/android/BusyIndicator$1.onKey:(Landroid/content/DialogInterface;ILandroid/view/KeyEvent;)Z':
            'the key listener calls backPressed, which does what it did (every busy indicator dismissed, then '
            'the stack\'s backKey), so that the back callback can do the same',
        # OXT-Beyond's engine built from this tree (the Android plan's phase 2)
        'code com/runrev/android/OpenGLView.start:()V':
            'start() calls startGLES(1), whose code is start()\'s with one branch added: for 1 it makes the '
            'same context, OpenGL ES 1 asked for with no attributes, which this engine draws in; startGLES(3) '
            'makes the OpenGL ES 3 context an engine built from this tree asks for (mblandroidopengl.cpp)',
    },
    # oxt-runtimes-0.2.7-rc.6.18b's Runtime/Android/Classes, built here
    # (android_java.py build) from commit b970cad06, the first asset with
    # a Java layer of this repository's: what has changed since
    'e28f35a674222e798ed824ab2a22b0c6370dc37e86573a34565af0dbd6050360': {
        **CERTIFICATE_NAMES,
        **PHONE_LANGUAGE,
        **TABS_IN_JAVASCRIPT,
        **WINDOW_SIZES,
        **NEWER_CALLS,
        **KEPT_SHAPE,
        **LOCAL_NETWORK,
        **CAMERA_READS,
        **SERVICE_WITHOUT_APP,
        **SERVICE_STARTS_AGAIN,
        **SOUND_GOES_ON_SERVICE,
        **WINDOW_SIZES_KEEP_OUT,
        **LOCAL_NETWORK_SINCE_PERMISSIONS,
        **FILES_FROM_PAGES,
        **RELAUNCH_GUARDS,
        **FINISH_DRAWING,
        **EDGE_TO_EDGE,
        **PERMISSION_EXISTS,
        **KEYBOARD_BY_INSETS,
        'code com/runrev/android/LiveCodeActivity.keepOutOfSystemBars:()V': KEYBOARD_BY_INSETS_KEEP_OUT,
        'code com/runrev/android/LiveCodeActivity.onDestroy:()V':
            FINISH_DRAWING_ON_DESTROY + '. And ' + KEPT_SHAPE_ON_DESTROY,
        'code com/runrev/android/LiveCodeActivity.onCreate:(Landroid/os/Bundle;)V':
            KEPT_SHAPE_ON_CREATE + '. And ' + EDGE_TO_EDGE_ON_CREATE,
        'code com/runrev/android/LiveCodeActivity.onConfigurationChanged:(Landroid/content/res/Configuration;)V':
            RELAUNCH_GUARDS['code com/runrev/android/LiveCodeActivity.onConfigurationChanged:'
                            '(Landroid/content/res/Configuration;)V'] + '. And ' + EDGE_TO_EDGE_ON_CONFIGURATION,
    },
    # oxt-runtimes-0.2.7-rc.6.19's Runtime/Android/Classes, built here
    # from commit 7f5d3e6c5 (its PROVENANCE.md gives this SHA-256)
    '328a531ae3d1f5845fbaa4174760187f2e7435855a5481541f9f8927880e414d': {
        **CERTIFICATE_NAMES,
        **PHONE_LANGUAGE,
        **TABS_IN_JAVASCRIPT,
        **WINDOW_SIZES,
        **NEWER_CALLS,
        **KEPT_SHAPE,
        **LOCAL_NETWORK,
        **CAMERA_READS,
        **SERVICE_WITHOUT_APP,
        **SERVICE_STARTS_AGAIN,
        **SOUND_GOES_ON_SERVICE,
        **WINDOW_SIZES_KEEP_OUT,
        **LOCAL_NETWORK_SINCE_PERMISSIONS,
        **SOUND_GOES_ON_ACTIVITY,
        **FILES_FROM_PAGES,
        **FINISH_DRAWING,
        **EDGE_TO_EDGE,
        **PERMISSION_EXISTS,
        **KEYBOARD_BY_INSETS,
        'code com/runrev/android/LiveCodeActivity.keepOutOfSystemBars:()V': KEYBOARD_BY_INSETS_KEEP_OUT,
        'code com/runrev/android/LiveCodeActivity.onDestroy:()V':
            FINISH_DRAWING_ON_DESTROY + '. And ' + KEPT_SHAPE_ON_DESTROY,
        'code com/runrev/android/LiveCodeActivity.onCreate:(Landroid/os/Bundle;)V':
            KEPT_SHAPE_ON_CREATE + '. And ' + EDGE_TO_EDGE_ON_CREATE,
        'code com/runrev/android/LiveCodeActivity.onConfigurationChanged:(Landroid/content/res/Configuration;)V':
            EDGE_TO_EDGE_ON_CONFIGURATION,
    },
    # oxt-runtimes-0.2.8-dp.1's Runtime/Android/Classes (android-java.yml
    # compared against it with ADDITIONS_ONLY until the keyboard change).
    # Since it, also added: Engine.getDNSServers, the dnsServers on Android
    # (OXTAndroidSystem::GetDNSservers), which 9.6.3's engine and dp.1's did
    # not have (the function threw there), and LiveCodeActivity's
    # laysOutByInsets
    '21d7e424af1d19470144f84382ba0ec0a2792e49ee513997dfd3f1c1cb306abe': {
        **CERTIFICATE_NAMES,
        **PHONE_LANGUAGE,
        **TABS_IN_JAVASCRIPT,
        **WINDOW_SIZES,
        **NEWER_CALLS,
        **KEPT_SHAPE,
        **LOCAL_NETWORK,
        **CAMERA_READS,
        **SERVICE_WITHOUT_APP,
        **SERVICE_STARTS_AGAIN,
        **SOUND_GOES_ON_SERVICE,
        **WINDOW_SIZES_KEEP_OUT,
        **LOCAL_NETWORK_SINCE_PERMISSIONS,
        **SOUND_GOES_ON_ACTIVITY,
        **WINDOW_SIZES_EDGE_TO_EDGE,
        **KEPT_SHAPE_SINCE_EDGE_TO_EDGE,
        **FILES_FROM_PAGES,
        **BREAK_WAIT,
        **PERMISSION_EXISTS,
        **KEYBOARD_BY_INSETS,
        'code com/runrev/android/LiveCodeActivity.keepOutOfSystemBars:()V': KEYBOARD_BY_INSETS_KEEP_OUT,
        'code com/runrev/android/LiveCodeActivity.drawEdgeToEdge:()V': KEYBOARD_BY_INSETS_DRAW,
    },
    # oxt-runtimes-0.2.8-dp.2's Runtime/Android/Classes, built from commit
    # 24c8e5bae (the runtimes asset pinned now): dp.1's code with
    # getDNSServers added, so the same changes since; laysOutByInsets added
    '763a89804b090c24e4916f3fb753e36c2b49e2fa1971d47f01a9e233f0f81e54': {
        **CERTIFICATE_NAMES,
        **PHONE_LANGUAGE,
        **TABS_IN_JAVASCRIPT,
        **WINDOW_SIZES,
        **NEWER_CALLS,
        **KEPT_SHAPE,
        **LOCAL_NETWORK,
        **CAMERA_READS,
        **SERVICE_WITHOUT_APP,
        **SERVICE_STARTS_AGAIN,
        **SOUND_GOES_ON_SERVICE,
        **WINDOW_SIZES_KEEP_OUT,
        **LOCAL_NETWORK_SINCE_PERMISSIONS,
        **SOUND_GOES_ON_ACTIVITY,
        **WINDOW_SIZES_EDGE_TO_EDGE,
        **KEPT_SHAPE_SINCE_EDGE_TO_EDGE,
        **FILES_FROM_PAGES,
        **BREAK_WAIT,
        **PERMISSION_EXISTS,
        **KEYBOARD_BY_INSETS,
        'code com/runrev/android/LiveCodeActivity.keepOutOfSystemBars:()V': KEYBOARD_BY_INSETS_KEEP_OUT,
        'code com/runrev/android/LiveCodeActivity.drawEdgeToEdge:()V': KEYBOARD_BY_INSETS_DRAW,
    },
    # oxt-runtimes-0.2.9's Runtime/Android/Classes, which
    # oxt-runtimes-0.2.8-experimental.6 carries too: this tree's Java layer before the browser control's
    # file chooser and downloads, the wait that another thread ends, and the
    # sizes of the window, so only those differ
    '056eb6c6847ff6116fed65eaeff974fa4fc4f19ad33d717a8b400d6f2e7a6406': {
        **CERTIFICATE_NAMES,
        **PHONE_LANGUAGE,
        **TABS_IN_JAVASCRIPT,
        **WINDOW_SIZES,
        **NEWER_CALLS,
        **KEPT_SHAPE,
        **LOCAL_NETWORK,
        **CAMERA_READS,
        **SERVICE_WITHOUT_APP,
        **SERVICE_STARTS_AGAIN,
        **SOUND_GOES_ON_SERVICE,
        **WINDOW_SIZES_KEEP_OUT,
        **LOCAL_NETWORK_SINCE_PERMISSIONS,
        **SOUND_GOES_ON_ACTIVITY,
        **WINDOW_SIZES_EDGE_TO_EDGE,
        **KEPT_SHAPE_SINCE_EDGE_TO_EDGE,
        **FILES_FROM_PAGES,
        **BREAK_WAIT,
    },
    # oxt-runtimes-0.2.10-experimental.1's Runtime/Android/Classes: this
    # tree's Java layer before the sizes of the window, so only those differ
    'c421ea2e7a5db5c730b5132d78a799841820c20c9fab669736689da6369ed908': {
        **CERTIFICATE_NAMES,
        **PHONE_LANGUAGE,
        **TABS_IN_JAVASCRIPT,
        **WINDOW_SIZES,
        **NEWER_CALLS,
        **NEWER_CALLS_SINCE_FILES_FROM_PAGES,
        **KEPT_SHAPE,
        **LOCAL_NETWORK,
        **CAMERA_READS,
        **SERVICE_WITHOUT_APP,
        **SERVICE_STARTS_AGAIN,
        **SOUND_GOES_ON_SERVICE,
        **WINDOW_SIZES_KEEP_OUT,
        **LOCAL_NETWORK_SINCE_PERMISSIONS,
        **SOUND_GOES_ON_ACTIVITY,
        **WINDOW_SIZES_EDGE_TO_EDGE,
        **KEPT_SHAPE_SINCE_EDGE_TO_EDGE,
    },
    # oxt-runtimes-0.2.10-experimental.4's Runtime/Android/Classes: this
    # tree's Java layer before the newer calls and the service that is started
    # again, so only those differ
    '6a176d843e1014a023ccb2f44dde7d11b574be4589c713b0a2711c6b97678144': {
        **CERTIFICATE_NAMES,
        **PHONE_LANGUAGE,
        **TABS_IN_JAVASCRIPT,
        **LOCAL_NETWORK_WORDS,
        **NEWER_CALLS,
        **NEWER_CALLS_SINCE_FILES_FROM_PAGES,
        'code com/runrev/android/Engine.<init>:(Landroid/content/Context;)V': 'it has a FrameLayout, as m_view_layout',
        **SERVICE_STARTS_AGAIN,
        'code com/runrev/android/Engine.handleFinishService:(Landroid/content/Context;)V': SERVICE_STARTS_AGAIN_ON_FINISH,
    },
}

# compare: released Classes built here from which a build may differ only by
# additions (new classes or members); nothing of them may change or go. By
# the released jar's SHA-256, each with what the builds since have added.
# (EXPECTED's entries are the jars that predate changes still named there.)
ADDITIONS_ONLY = {
    # (none now: dp.1's and dp.2's differ in checkPermissionExists and in
    # the keyboard's insets, so they are in EXPECTED)
}


class CheckError(Exception):
    pass


def log(msg=''):
    print(msg, flush=True)


def gha():
    return os.environ.get('GITHUB_ACTIONS') == 'true'


def annotate(kind, msg):
    if gha():
        print('::%s::%s' % (kind, msg.replace('%', '%25').replace('\r', '%0D').replace('\n', '%0A')), flush=True)


def summary(text):
    path = os.environ.get('GITHUB_STEP_SUMMARY')
    if path:
        with open(path, 'a', encoding='utf-8') as f:
            f.write(text + '\n')


def sha256(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        for chunk in iter(lambda: f.read(1 << 20), b''):
            h.update(chunk)
    return h.hexdigest()


# ---------------------------------------------------------------------------
# Class files

ACC_PUBLIC = 0x0001
ACC_PRIVATE = 0x0002
ACC_PROTECTED = 0x0004
ACC_STATIC = 0x0008
ACC_FINAL = 0x0010
ACC_SUPER = 0x0020
ACC_NATIVE = 0x0100
ACC_INTERFACE = 0x0200
ACC_ABSTRACT = 0x0400
ACC_SYNTHETIC = 0x1000

ACCESS_WORDS = ((0x0001, 'public'), (0x0002, 'private'), (0x0004, 'protected'), (0x0008, 'static'),
                (0x0010, 'final'), (0x0100, 'native'), (0x0200, 'interface'), (0x0400, 'abstract'),
                (0x4000, 'enum'), (0x2000, 'annotation'))
# Method flags compared besides those: synchronized (0x0020) and strictfp
# (0x0800); volatile and transient (0x0040, 0x0080) for fields. Bridge and
# varargs (0x0040, 0x0080 of a method) say how javac wrote it, not what it
# is
MEMBER_MASK = {'method': 0x0001 | 0x0002 | 0x0004 | 0x0008 | 0x0010 | 0x0020 | 0x0100 | 0x0400 | 0x0800,
               'field': 0x0001 | 0x0002 | 0x0004 | 0x0008 | 0x0010 | 0x0040 | 0x0080 | 0x4000}
CLASS_MASK = 0x0001 | 0x0010 | 0x0200 | 0x0400 | 0x2000 | 0x4000
ANONYMOUS = re.compile(r'\$\d+$')


def access_words(flags):
    return ' '.join(w for bit, w in ACCESS_WORDS if flags & bit)


class JavaClass(object):
    """What compare and jni need of one class file: its name, flags,
    superclass and interfaces, its fields and methods (name, descriptor,
    flags, and a method's Code attribute), its constant pool and its class
    file version."""

    def __init__(self, name, access, super_name, interfaces, fields, methods, pool, major):
        self.name = name
        self.access = access
        self.super_name = super_name
        self.interfaces = interfaces
        self.fields = fields      # {(name, desc): (access, constant value or None)}
        self.methods = methods    # {(name, desc): (access, code bytes or None, exception table)}
        self.pool = pool
        self.major = major


def parse_class(data):
    """A JavaClass from a class file's bytes."""
    if data[:4] != b'\xca\xfe\xba\xbe':
        raise CheckError('not a class file')

    def u2(pos):
        return struct.unpack('>H', data[pos:pos + 2])[0]

    def u4(pos):
        return struct.unpack('>I', data[pos:pos + 4])[0]

    major = u2(6)
    count = u2(8)
    pool = [None] * count
    pos = 10
    i = 1
    while i < count:
        tag = data[pos]
        if tag == 1:
            n = u2(pos + 1)
            pool[i] = ('utf8', data[pos + 3:pos + 3 + n].decode('utf-8', 'replace'))
            pos += 3 + n
        elif tag == 3:
            pool[i] = ('int', struct.unpack('>i', data[pos + 1:pos + 5])[0])
            pos += 5
        elif tag == 4:
            pool[i] = ('float', data[pos + 1:pos + 5].hex())
            pos += 5
        elif tag == 5:
            pool[i] = ('long', struct.unpack('>q', data[pos + 1:pos + 9])[0])
            pos += 9
            i += 1
        elif tag == 6:
            pool[i] = ('double', data[pos + 1:pos + 9].hex())
            pos += 9
            i += 1
        elif tag in (7, 8, 16, 19, 20):
            pool[i] = ({7: 'class', 8: 'string', 16: 'methodtype', 19: 'module', 20: 'package'}[tag], u2(pos + 1))
            pos += 3
        elif tag in (9, 10, 11, 12, 17, 18):
            pool[i] = ({9: 'field', 10: 'method', 11: 'imethod', 12: 'nameandtype', 17: 'dynamic',
                        18: 'indy'}[tag], u2(pos + 1), u2(pos + 3))
            pos += 5
        elif tag == 15:
            pool[i] = ('handle', data[pos + 1], u2(pos + 2))
            pos += 4
        else:
            raise CheckError('unknown constant pool tag %d' % tag)
        i += 1

    def utf8(idx):
        return pool[idx][1]

    def class_name(idx):
        return utf8(pool[idx][1]) if idx else None

    access = u2(pos)
    name = class_name(u2(pos + 2))
    super_name = class_name(u2(pos + 4))
    pos += 6
    interfaces = []
    for _ in range(u2(pos)):
        interfaces.append(class_name(u2(pos + 2)))
        pos += 2
    pos += 2

    def members(pos, kind):
        out = {}
        n = u2(pos)
        pos += 2
        for _ in range(n):
            acc, ni, di, ac = u2(pos), u2(pos + 2), u2(pos + 4), u2(pos + 6)
            pos += 8
            code = None
            handlers = []
            value = None
            for _ in range(ac):
                an = utf8(u2(pos))
                alen = u4(pos + 2)
                body = data[pos + 6:pos + 6 + alen]
                if kind == 'method' and an == 'Code':
                    code_len = struct.unpack('>I', body[4:8])[0]
                    code = body[8:8 + code_len]
                    p = 8 + code_len
                    for k in range(struct.unpack('>H', body[p:p + 2])[0]):
                        handlers.append(struct.unpack('>HHHH', body[p + 2 + 8 * k:p + 10 + 8 * k]))
                elif kind == 'field' and an == 'ConstantValue':
                    value = struct.unpack('>H', body[:2])[0]
                pos += 6 + alen
            key = (utf8(ni), utf8(di))
            out[key] = (acc, code, handlers) if kind == 'method' else (acc, value)
        return out, pos

    fields, pos = members(pos, 'field')
    methods, pos = members(pos, 'method')
    return JavaClass(name, access, super_name, interfaces, fields, methods, pool, major)


def read_jar(path):
    """{class name: JavaClass} of a jar (or zip) of class files."""
    out = {}
    try:
        with zipfile.ZipFile(path) as z:
            for info in z.infolist():
                if info.filename.endswith('.class'):
                    c = parse_class(z.read(info))
                    out[c.name] = c
    except zipfile.BadZipFile:
        raise CheckError('%s is not a jar' % path)
    return out


def constant(pool, idx):
    """A constant pool entry as text that does not depend on where it is in
    the pool: a class name, a string, a number, owner.name:descriptor."""
    e = pool[idx]
    kind = e[0]
    if kind == 'utf8':
        return e[1]
    if kind in ('int', 'long', 'float', 'double'):
        return '%s %s' % (kind, e[1])
    if kind == 'class':
        return pool[e[1]][1]
    if kind == 'string':
        return 'string ' + repr(pool[e[1]][1])
    if kind == 'methodtype':
        return 'methodtype ' + pool[e[1]][1]
    if kind in ('field', 'method', 'imethod'):
        owner = pool[pool[e[1]][1]][1]
        nt = pool[e[2]]
        return '%s.%s:%s' % (owner, pool[nt[1]][1], pool[nt[2]][1])
    if kind == 'nameandtype':
        return '%s:%s' % (pool[e[1]][1], pool[e[2]][1])
    if kind in ('indy', 'dynamic'):
        nt = pool[e[2]]
        return '%s #%d %s:%s' % (kind, e[1], pool[nt[1]][1], pool[nt[2]][1])
    if kind == 'handle':
        return 'handle %d %s' % (e[1], constant(pool, e[2]))
    return '%s %r' % (kind, e[1:])


# ---------------------------------------------------------------------------
# Code, as the instructions mean it

OPCODES = {
    0x00: 'nop', 0x01: 'aconst_null', 0x2e: 'iaload', 0x2f: 'laload', 0x30: 'faload', 0x31: 'daload',
    0x32: 'aaload', 0x33: 'baload', 0x34: 'caload', 0x35: 'saload', 0x4f: 'iastore', 0x50: 'lastore',
    0x51: 'fastore', 0x52: 'dastore', 0x53: 'aastore', 0x54: 'bastore', 0x55: 'castore', 0x56: 'sastore',
    0x57: 'pop', 0x58: 'pop2', 0x59: 'dup', 0x5a: 'dup_x1', 0x5b: 'dup_x2', 0x5c: 'dup2', 0x5d: 'dup2_x1',
    0x5e: 'dup2_x2', 0x5f: 'swap', 0x60: 'iadd', 0x61: 'ladd', 0x62: 'fadd', 0x63: 'dadd', 0x64: 'isub',
    0x65: 'lsub', 0x66: 'fsub', 0x67: 'dsub', 0x68: 'imul', 0x69: 'lmul', 0x6a: 'fmul', 0x6b: 'dmul',
    0x6c: 'idiv', 0x6d: 'ldiv', 0x6e: 'fdiv', 0x6f: 'ddiv', 0x70: 'irem', 0x71: 'lrem', 0x72: 'frem',
    0x73: 'drem', 0x74: 'ineg', 0x75: 'lneg', 0x76: 'fneg', 0x77: 'dneg', 0x78: 'ishl', 0x79: 'lshl',
    0x7a: 'ishr', 0x7b: 'lshr', 0x7c: 'iushr', 0x7d: 'lushr', 0x7e: 'iand', 0x7f: 'land', 0x80: 'ior',
    0x81: 'lor', 0x82: 'ixor', 0x83: 'lxor', 0x85: 'i2l', 0x86: 'i2f', 0x87: 'i2d', 0x88: 'l2i',
    0x89: 'l2f', 0x8a: 'l2d', 0x8b: 'f2i', 0x8c: 'f2l', 0x8d: 'f2d', 0x8e: 'd2i', 0x8f: 'd2l', 0x90: 'd2f',
    0x91: 'i2b', 0x92: 'i2c', 0x93: 'i2s', 0x94: 'lcmp', 0x95: 'fcmpl', 0x96: 'fcmpg', 0x97: 'dcmpl',
    0x98: 'dcmpg', 0xac: 'ireturn', 0xad: 'lreturn', 0xae: 'freturn', 0xaf: 'dreturn', 0xb0: 'areturn',
    0xb1: 'return', 0xbe: 'arraylength', 0xbf: 'athrow', 0xc2: 'monitorenter', 0xc3: 'monitorexit',
}
BRANCHES = {0x99: 'ifeq', 0x9a: 'ifne', 0x9b: 'iflt', 0x9c: 'ifge', 0x9d: 'ifgt', 0x9e: 'ifle',
            0x9f: 'if_icmpeq', 0xa0: 'if_icmpne', 0xa1: 'if_icmplt', 0xa2: 'if_icmpge', 0xa3: 'if_icmpgt',
            0xa4: 'if_icmple', 0xa5: 'if_acmpeq', 0xa6: 'if_acmpne', 0xa7: 'goto', 0xa8: 'jsr',
            0xc6: 'ifnull', 0xc7: 'ifnonnull'}
POOL_OPS = {0xb2: 'getstatic', 0xb3: 'putstatic', 0xb4: 'getfield', 0xb5: 'putfield', 0xb6: 'invokevirtual',
            0xb7: 'invokespecial', 0xb8: 'invokestatic', 0xbb: 'new', 0xbd: 'anewarray', 0xc0: 'checkcast',
            0xc1: 'instanceof'}
LOADS = 'ilfda'
# java.lang.Object's methods, which javac calls through the receiver's own
# static type (an interface's invokeinterface) or through Object
# (invokevirtual) as its version chose: the same method at run time
OBJECT_METHODS = ('toString:()Ljava/lang/String;', 'hashCode:()I', 'equals:(Ljava/lang/Object;)Z',
                  'getClass:()Ljava/lang/Class;')


def code_listing(cls, code, handlers, descriptor, static, casts=False):
    """A method's code as a list of instructions that two compilers that
    mean the same thing write the same way, whatever the bytes (with casts,
    checkcast is kept, for minsdk, which asks what each class it names
    needs):

      - constant pool references by what they name, not their index (ldc
        and ldc_w are one instruction, as are goto and goto_w);
      - a branch's target by instruction, not byte offset, and a switch as
        its keys and targets (tableswitch or lookupswitch, as javac chose);
      - small constants by value (iconst_2, bipush 2 and sipush 2 alike);
      - local variables past the parameters numbered in the order the code
        first uses them (javac's versions give them different slots);
      - a call of java.lang.Object's toString, hashCode, equals or getClass
        by name only (javac names the receiver's interface, or Object);
      - checkcast left out (newer javac drops casts it proves redundant);
      - the exception table as instruction ranges and handler."""
    if code is None:
        return []
    pool = cls.pool
    params = parameter_slots(descriptor) + (0 if static else 1)
    slots = {}

    def local(n):
        if n < params:
            return 'p%d' % n
        if n not in slots:
            slots[n] = 'v%d' % len(slots)
        return slots[n]

    insns = []      # (offset, [parts]) with branch targets as offsets for now
    pos = 0
    n = len(code)
    while pos < n:
        op = code[pos]
        start = pos
        if op in OPCODES:
            parts = [OPCODES[op]]
            pos += 1
        elif 0x02 <= op <= 0x08:
            parts = ['const', op - 3]
            pos += 1
        elif op in (0x09, 0x0a):
            parts = ['lconst', op - 0x09]
            pos += 1
        elif 0x0b <= op <= 0x0d:
            parts = ['fconst', op - 0x0b]
            pos += 1
        elif op in (0x0e, 0x0f):
            parts = ['dconst', op - 0x0e]
            pos += 1
        elif op == 0x10:
            parts = ['const', struct.unpack('>b', code[pos + 1:pos + 2])[0]]
            pos += 2
        elif op == 0x11:
            parts = ['const', struct.unpack('>h', code[pos + 1:pos + 3])[0]]
            pos += 3
        elif op == 0x12:
            parts = ['ldc', constant(pool, code[pos + 1])]
            pos += 2
        elif op in (0x13, 0x14):
            parts = ['ldc', constant(pool, struct.unpack('>H', code[pos + 1:pos + 3])[0])]
            pos += 3
        elif 0x15 <= op <= 0x19:
            parts = [LOADS[op - 0x15] + 'load', local(code[pos + 1])]
            pos += 2
        elif 0x1a <= op <= 0x2d:
            parts = [LOADS[(op - 0x1a) // 4] + 'load', local((op - 0x1a) % 4)]
            pos += 1
        elif 0x36 <= op <= 0x3a:
            parts = [LOADS[op - 0x36] + 'store', local(code[pos + 1])]
            pos += 2
        elif 0x3b <= op <= 0x4e:
            parts = [LOADS[(op - 0x3b) // 4] + 'store', local((op - 0x3b) % 4)]
            pos += 1
        elif op == 0x84:
            parts = ['iinc', local(code[pos + 1]), struct.unpack('>b', code[pos + 2:pos + 3])[0]]
            pos += 3
        elif op in BRANCHES:
            parts = [BRANCHES[op], ('to', start + struct.unpack('>h', code[pos + 1:pos + 3])[0])]
            pos += 3
        elif op in (0xc8, 0xc9):
            parts = ['goto' if op == 0xc8 else 'jsr', ('to', start + struct.unpack('>i', code[pos + 1:pos + 5])[0])]
            pos += 5
        elif op == 0xa9:
            parts = ['ret', local(code[pos + 1])]
            pos += 2
        elif op in (0xaa, 0xab):
            pos = start + 1 + ((4 - (start + 1) % 4) % 4)
            default = start + struct.unpack('>i', code[pos:pos + 4])[0]
            cases = []
            if op == 0xaa:
                low, high = struct.unpack('>ii', code[pos + 4:pos + 12])
                pos += 12
                for k in range(high - low + 1):
                    target = start + struct.unpack('>i', code[pos:pos + 4])[0]
                    pos += 4
                    if target != default:
                        cases.append((low + k, ('to', target)))
            else:
                npairs = struct.unpack('>i', code[pos + 4:pos + 8])[0]
                pos += 8
                for _ in range(npairs):
                    key, off = struct.unpack('>ii', code[pos:pos + 8])
                    pos += 8
                    if start + off != default:
                        cases.append((key, ('to', start + off)))
            parts = ['switch', ('to', default), cases]
        elif op in POOL_OPS:
            ref = constant(pool, struct.unpack('>H', code[pos + 1:pos + 3])[0])
            name = POOL_OPS[op]
            if name == 'invokevirtual' and ref.split('.', 1)[-1] in OBJECT_METHODS:
                parts = ['invoke-object', ref.split('.', 1)[-1]]
            elif name == 'checkcast' and not casts:
                parts = None
            else:
                parts = [name, ref]
            pos += 3
        elif op == 0xb9:
            ref = constant(pool, struct.unpack('>H', code[pos + 1:pos + 3])[0])
            method = ref.split('.', 1)[-1]
            parts = ['invoke-object', method] if method in OBJECT_METHODS else ['invokeinterface', ref]
            pos += 5
        elif op == 0xba:
            parts = ['invokedynamic', constant(pool, struct.unpack('>H', code[pos + 1:pos + 3])[0])]
            pos += 5
        elif op == 0xbc:
            parts = ['newarray', code[pos + 1]]
            pos += 2
        elif op == 0xc4:
            sub = code[pos + 1]
            idx = struct.unpack('>H', code[pos + 2:pos + 4])[0]
            if sub == 0x84:
                parts = ['iinc', local(idx), struct.unpack('>h', code[pos + 4:pos + 6])[0]]
                pos += 6
            elif 0x15 <= sub <= 0x19:
                parts = [LOADS[sub - 0x15] + 'load', local(idx)]
                pos += 4
            elif 0x36 <= sub <= 0x3a:
                parts = [LOADS[sub - 0x36] + 'store', local(idx)]
                pos += 4
            else:
                parts = ['ret', local(idx)]
                pos += 4
        elif op == 0xc5:
            parts = ['multianewarray', constant(pool, struct.unpack('>H', code[pos + 1:pos + 3])[0]), code[pos + 3]]
            pos += 4
        else:
            raise CheckError('%s: unknown instruction 0x%02x at %d' % (cls.name, op, start))
        insns.append((start, parts))

    # Offsets to instruction numbers. A cast that is left out still counts
    # as an instruction for branches that land on it: it maps to the next
    # one that is kept
    kept = [(off, parts) for off, parts in insns if parts is not None]
    index = {}
    k = 0
    for off, parts in insns:
        index[off] = k
        if parts is not None:
            k += 1
    index[n] = k

    def target(x):
        if isinstance(x, tuple) and x and x[0] == 'to':
            return 'L%d' % index[x[1]]
        if isinstance(x, list):
            return [(key, target(t)) for key, t in x]
        return x

    out = [' '.join(str(target(p)) for p in parts) for _, parts in kept]
    for start_pc, end_pc, handler_pc, catch in handlers:
        out.append('catch %s L%d-L%d -> L%d' % (constant(pool, catch) if catch else 'any', index[start_pc],
                                                index[end_pc], index[handler_pc]))
    return out


def parameter_types(descriptor):
    """The parameter types of a method descriptor, each as written in it."""
    m = re.match(r'\((.*)\)', descriptor)
    if not m:
        raise CheckError('not a method descriptor: %s' % descriptor)
    return re.findall(r'\[*(?:L[^;]+;|[ZBCSIJFD])', m.group(1))


def parameter_slots(descriptor):
    return sum(2 if t in ('J', 'D') else 1 for t in parameter_types(descriptor))


# ---------------------------------------------------------------------------
# compare

def class_header(c):
    access = c.access & CLASS_MASK
    if ANONYMOUS.search(c.name):
        # javac 9 and newer leave out the final of an anonymous class
        access &= ~ACC_FINAL
    return '%s class %s extends %s implements %s' % (access_words(access), c.name, c.super_name,
                                                      ', '.join(sorted(c.interfaces)) or '-')


def member_line(kind, flags, name, desc):
    return '%s %s:%s (%s)' % (kind, name, desc, access_words(flags & MEMBER_MASK[kind]) or 'package')


def compare_jars(old, new):
    """The differences between two jars' classes ({name: JavaClass}): a list
    of (key, text) for what is gone or changed (key as EXPECTED has them),
    and a list of lines for what only the new one has."""
    gone = []
    added = []
    for name in sorted(set(old) | set(new)):
        if name not in new:
            gone.append(('class ' + name, 'class %s is gone' % name))
            continue
        if name not in old:
            added.append('class %s' % name)
            continue
        a, b = old[name], new[name]
        if class_header(a) != class_header(b):
            gone.append(('class ' + name, 'class %s was "%s", is "%s"' % (name, class_header(a), class_header(b))))
        for kind, am, bm in (('field', a.fields, b.fields), ('method', a.methods, b.methods)):
            for key in sorted(set(am) | set(bm)):
                fa = am[key][0] if key in am else None
                fb = bm[key][0] if key in bm else None
                if (fa or 0) & ACC_SYNTHETIC and (fb is None or fb & ACC_SYNTHETIC):
                    continue
                if fb is not None and fb & ACC_SYNTHETIC and fa is None:
                    continue
                mkey = 'member %s.%s:%s' % (name, key[0], key[1])
                if fb is None:
                    gone.append((mkey, '%s.%s:%s is gone' % (name, key[0], key[1])))
                elif fa is None:
                    added.append('%s.%s' % (name, member_line(kind, fb, key[0], key[1])))
                elif (fa & MEMBER_MASK[kind]) != (fb & MEMBER_MASK[kind]):
                    gone.append((mkey, '%s.%s:%s was %s, is %s' % (
                        name, key[0], key[1], access_words(fa & MEMBER_MASK[kind]) or 'package',
                        access_words(fb & MEMBER_MASK[kind]) or 'package')))
                elif kind == 'field' and constant_value(a, am[key]) != constant_value(b, bm[key]):
                    gone.append((mkey, '%s.%s:%s was %s, is %s' % (name, key[0], key[1], constant_value(a, am[key]),
                                                                   constant_value(b, bm[key]))))
                elif kind == 'method' and not fa & ACC_SYNTHETIC:
                    static = bool(fa & ACC_STATIC)
                    la = code_listing(a, am[key][1], am[key][2], key[1], static)
                    lb = code_listing(b, bm[key][1], bm[key][2], key[1], static)
                    if la != lb:
                        gone.append(('code %s.%s:%s' % (name, key[0], key[1]),
                                     'the code of %s.%s:%s differs:\n%s' % (name, key[0], key[1],
                                                                            code_diff(la, lb))))
    return gone, added


def constant_value(cls, field):
    return constant(cls.pool, field[1]) if field[1] else None


def code_diff(a, b, context=2, keep=40):
    """The lines that differ between two code listings, as a short unified
    diff."""
    import difflib
    lines = list(difflib.unified_diff(a, b, 'old', 'new', n=context, lineterm=''))[2:]
    if len(lines) > keep:
        lines = lines[:keep] + ['... (%d more lines)' % (len(lines) - keep)]
    return '\n'.join('    ' + x for x in lines)


def expected_of(sha, old):
    """What is expected to differ from the old jar (its classes) with this SHA-256, each with the
    reason: what EXPECTED has for it, and what EVERY_JAR has of what is in it. None without EXPECTED."""
    if sha not in EXPECTED:
        return None
    expected = dict(EXPECTED[sha])
    for key, reason in EVERY_JAR.items() if sha not in HAVE_EVERY_JAR else ():
        kind, name, member = re.fullmatch(r'(code|member) ([^.]+)\.(.+)', key).groups()
        has = old.get(name)
        if has is not None and tuple(member.split(':', 1)) in {**has.fields, **has.methods}:
            expected[key] = expected[key] + '. And ' + reason if key in expected else reason
    return expected


def compare(args):
    old_sha = sha256(args.old)
    old = read_jar(args.old)
    new = read_jar(args.new)
    log('old: %s (%d classes, SHA-256 %s)' % (args.old, len(old), old_sha))
    log('new: %s (%d classes)' % (args.new, len(new)))
    versions = sorted({c.major for c in old.values()}), sorted({c.major for c in new.values()})
    log('class file versions: old %s, new %s' % versions)
    gone, added = compare_jars(old, new)
    expected = expected_of(old_sha, old)
    problems = []
    log()
    if expected is None and old_sha in ADDITIONS_ONLY:
        log('Only additions are expected from this old jar (ADDITIONS_ONLY): %s' % ADDITIONS_ONLY[old_sha])
        expected = {}
    elif expected is None:
        log('No differences are expected from this old jar (EXPECTED has no entry for its SHA-256), '
            'so every one is a problem.')
        expected = {}
        for line in added:
            problems.append('only the new jar has %s' % line)
    seen = set()
    for key, text in gone:
        if key in expected:
            seen.add(key)
            log('EXPECTED: %s\n    because %s' % (text, expected[key]))
        else:
            problems.append(text)
    for key in sorted(set(expected) - seen):
        problems.append('EXPECTED names "%s" (%s), but it does not differ' % (key, expected[key]))
    log()
    log('Only in the new jar (%d):' % len(added))
    for line in added:
        log('  ' + line)
    log()
    log('%d difference(s) gone or changed, %d of them expected; %d addition(s)'
        % (len(gone), len(seen), len(added)))
    return problems


# ---------------------------------------------------------------------------
# build

def gyp_list(text, key):
    """The quoted items of a list in a .gypi file, without the ones that a
    # comments out."""
    m = re.search(r"'%s'\s*:\s*\[(.*?)\]" % re.escape(key), text, re.S)
    if not m:
        raise CheckError('%s has no list %s' % (GYPI, key))
    return [x for x in re.findall(r"^\s*'([^']+)'", m.group(1), re.M)]


def java_sources(gypi=GYPI):
    """The Java and AIDL sources that LiveCode's build compiled into
    Classes, relative to engine/."""
    with open(gypi, encoding='utf-8') as f:
        text = f.read()
    return gyp_list(text, 'engine_java_source_files'), gyp_list(text, 'engine_aidl_source_files')


def find_tool(folder, name):
    for x in (name, name + '.exe', name + '.bat'):
        p = os.path.join(folder, x)
        if os.path.isfile(p):
            return p
    return None


def run(cmd, quiet=None):
    """Runs cmd and gives what it wrote, which is logged too, but, when it
    went well, not if quiet is in it."""
    log('$ ' + ' '.join(cmd))
    p = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, universal_newlines=True)
    if p.stdout.strip() and not (quiet and p.returncode == 0 and quiet in p.stdout):
        log(p.stdout.rstrip())
    if p.returncode != 0:
        raise CheckError('%s exited with status %d' % (os.path.basename(cmd[0]), p.returncode))
    return p.stdout


def write_jar(classes_dir, out):
    """A jar of every class file under classes_dir, whose bytes depend only
    on the class files: names sorted, every entry at JAR_TIME."""
    files = []
    for root, _dirs, names in os.walk(classes_dir):
        for x in names:
            if x.endswith('.class'):
                path = os.path.join(root, x)
                files.append((os.path.relpath(path, classes_dir).replace(os.sep, '/'), path))
    files.sort()
    folder = os.path.dirname(os.path.abspath(out))
    os.makedirs(folder, exist_ok=True)
    with zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED) as z:
        info = zipfile.ZipInfo('META-INF/MANIFEST.MF', JAR_TIME)
        info.compress_type = zipfile.ZIP_DEFLATED
        z.writestr(info, 'Manifest-Version: 1.0\r\nCreated-By: tools/ci/android_java.py\r\n\r\n')
        for name, path in files:
            info = zipfile.ZipInfo(name, JAR_TIME)
            info.compress_type = zipfile.ZIP_DEFLATED
            info.external_attr = 0o644 << 16
            with open(path, 'rb') as f:
                z.writestr(info, f.read())
    return len(files)


def outdated_calls(output):
    """The calls that javac says are outdated, as a set of (source below
    JAVA_ROOT, call). What is in a class that is outdated itself is left out:
    the SDK marks some of it, and the class is there already."""
    found = set()
    for m in re.finditer(r'^(.+?\.java):\d+: warning: \[(?:deprecation|removal)\] (.+?) has been deprecated',
                         output, re.M):
        path = m.group(1).replace('\\', '/')
        found.add((path.split('/src/java/')[-1], m.group(2)))
    # ("Camera in android.hardware" is the class that "open() in Camera" and
    # the class "CameraInfo in Camera" are in)
    return set((path, call) for path, call in found
               if not any(other == path and name.startswith(call.rsplit(' in ', 1)[1] + ' in ')
                          for other, name in found))


def check_outdated(found, named=OUTDATED):
    """What is wrong with the outdated calls that a build has: one without a
    reason in named, and a reason in named for one it does not have."""
    reasons = {}
    for reason, sources in named:
        for source, calls in sources.items():
            path = source[1:] if source.startswith('/') else OUTDATED_IN + source
            for call in calls:
                reasons[path, call] = reason
    problems = []
    for path, call in sorted(found - set(reasons)):
        problems.append('%s uses %s, which Android has called outdated. Use what came in its place, or name it in '
                        'OUTDATED with the reason why it stays' % (path, call))
    for path, call in sorted(set(reasons) - found):
        problems.append('OUTDATED names %s in %s (%s), but it is not used there' % (call, path, reasons[path, call]))
    log('%d outdated call(s) stay, each with its reason (OUTDATED)' % len(found & set(reasons)))
    return problems


def build(args):
    platform = os.path.join(args.sdk, 'platforms', 'android-' + args.api)
    android_jar = os.path.join(platform, 'android.jar')
    if not os.path.isfile(android_jar):
        raise CheckError('there is no %s (sdkmanager "platforms;android-%s")' % (android_jar, args.api))
    javac = find_tool(os.path.join(args.jdk, 'bin'), 'javac') if args.jdk else shutil.which('javac')
    if not javac:
        raise CheckError('no javac (give --jdk)')
    sources, aidls = java_sources()
    generated = []
    for x in aidls:
        java = os.path.splitext(os.path.join(ENGINE_DIR, x))[0] + '.java'
        if not os.path.isfile(java):
            raise CheckError('%s has no Java beside it (%s): write it as aidl makes it' % (x, java))
        generated.append(java)
    work = tempfile.mkdtemp(prefix='android-java-')
    try:
        classes = os.path.join(work, 'classes')
        os.makedirs(classes)
        # As config/java.gypi: the AIDL interfaces before the sources that
        # use them, the sources' own folder to look in, and nothing
        # compiled that is not listed
        cmd = [javac, '-source', '8', '-target', '8', '-Xlint:-options', '-Xlint:deprecation', '-Xmaxwarns', '9999',
               '-encoding', 'utf8',
               '-implicit:none', '-bootclasspath', android_jar, '-classpath', android_jar,
               '-sourcepath', JAVA_ROOT, '-d', classes]
        cmd += generated + [os.path.join(ENGINE_DIR, x) for x in sources]
        outdated = check_outdated(outdated_calls(run(cmd, quiet=' warning: [')))
        count = write_jar(classes, args.out)
    finally:
        shutil.rmtree(work, ignore_errors=True)
    log('%s: %d classes from %d sources and %d AIDL interfaces, against android-%s (SHA-256 %s)'
        % (args.out, count, len(sources), len(aidls), args.api, sha256(args.out)))
    return outdated


# ---------------------------------------------------------------------------
# jni: the engines' exports

def elf_dynamic(data):
    """What an ELF file says to the dynamic linker: the names it exports
    (its .dynsym entries that are defined) and the libraries it needs
    (DT_NEEDED of its .dynamic section)."""
    if data[:4] != b'\x7fELF':
        raise CheckError('not an ELF file')
    is64 = data[4] == 2
    end = '<' if data[5] == 1 else '>'
    if is64:
        shoff, = struct.unpack(end + 'Q', data[40:48])
        shentsize, shnum = struct.unpack(end + 'HH', data[58:62])
    else:
        shoff, = struct.unpack(end + 'I', data[32:36])
        shentsize, shnum = struct.unpack(end + 'HH', data[46:50])
    sections = []
    for i in range(shnum):
        h = data[shoff + i * shentsize:shoff + (i + 1) * shentsize]
        if is64:
            _n, sh_type, _f, _a, off, size, link, _i, _al, entsize = struct.unpack(end + 'IIQQQQIIQQ', h[:64])
        else:
            _n, sh_type, _f, _a, off, size, link, _i, _al, entsize = struct.unpack(end + 'IIIIIIIIII', h[:40])
        sections.append((sh_type, off, size, link, entsize))

    def string(table, at):
        _t, stroff, strsize, _l, _e = sections[table]
        strtab = data[stroff:stroff + strsize]
        return strtab[at:strtab.index(b'\0', at)].decode('ascii', 'replace')

    exports = set()
    needed = []
    for sh_type, off, size, link, entsize in sections:
        if sh_type == 11 and entsize:   # SHT_DYNSYM
            for k in range(1, size // entsize):
                e = data[off + k * entsize:off + (k + 1) * entsize]
                if is64:
                    st_name, _info, _other, shndx = struct.unpack(end + 'IBBH', e[:8])
                else:
                    st_name, = struct.unpack(end + 'I', e[:4])
                    shndx, = struct.unpack(end + 'H', e[14:16])
                if shndx != 0:
                    exports.add(string(link, st_name))
        elif sh_type == 6:              # SHT_DYNAMIC
            size_one = 16 if is64 else 8
            for k in range(size // size_one):
                e = data[off + k * size_one:off + (k + 1) * size_one]
                tag, value = struct.unpack(end + ('qQ' if is64 else 'iI'), e)
                if tag == 0:
                    break
                if tag == 1:            # DT_NEEDED
                    needed.append(string(link, value))
    return exports, needed


def jni_mangle(text):
    """A class or method name as a JNI function name writes it."""
    out = []
    for ch in text:
        if ch == '/':
            out.append('_')
        elif ch == '_':
            out.append('_1')
        elif ch == ';':
            out.append('_2')
        elif ch == '[':
            out.append('_3')
        elif ch.isascii() and ch.isalnum():
            out.append(ch)
        else:
            out.append('_0%04x' % ord(ch))
    return ''.join(out)


def jni_names(cls, name, desc):
    """The two names a native method's function can have: the short one,
    and the one with the parameter types (for overloaded natives)."""
    short = 'Java_%s_%s' % (jni_mangle(cls), jni_mangle(name))
    return short, short + '__' + jni_mangle(''.join(parameter_types(desc)))


def natives(classes):
    """[(class, name, descriptor)] of the native methods of a jar."""
    out = []
    for c in classes.values():
        for (name, desc), (acc, _code, _h) in c.methods.items():
            if acc & ACC_NATIVE:
                out.append((c.name, name, desc))
    return sorted(out)


def check_exports(classes, engines):
    """Problems and lines for the natives of the jar against each engine's
    exports ({abi: set of names})."""
    problems = []
    lines = []
    declared = natives(classes)
    names = {}
    for cls, name, desc in declared:
        for x in jni_names(cls, name, desc):
            names[x] = (cls, name, desc)
    for abi in sorted(engines):
        exports = {x for x in engines[abi] if x.startswith('Java_')}
        orphans = sorted(x for x in exports if x not in names)
        for x in orphans:
            problems.append('%s: the engine exports %s, which no native method of the jar declares' % (abi, x))
        missing = []
        for cls, name, desc in declared:
            if not any(x in exports for x in jni_names(cls, name, desc)):
                missing.append('%s.%s:%s' % (cls, name, desc))
        for key in missing:
            if key not in UNEXPORTED:
                problems.append('%s: the native method %s has no function in the engine' % (abi, key))
        for key in sorted(UNEXPORTED):
            if key not in missing:
                problems.append('%s: UNEXPORTED names %s, which the engine exports or the jar no longer declares'
                                % (abi, key))
        lines.append('%s: %d Java_* exports, %d native methods, %d of them not in the engine (UNEXPORTED)'
                     % (abi, len(exports), len(declared), len(missing)))
    return problems, lines


# ---------------------------------------------------------------------------
# jni: the engine's calls into Java

# OXTAndroid*Call's signature letters (mblandroidjava.cpp,
# native_sigchar_to_returntype and return_type_to_java_sig). '@' is a
# value whose Java type is chosen when it is called
SIGCHARS = {'v': 'V', 's': 'Ljava/lang/String;', 't': 'Ljava/lang/String;', 'S': 'Ljava/lang/String;',
            'U': 'Ljava/lang/String;', 'x': 'Ljava/lang/String;', 'd': '[B', 'i': 'I', 'j': 'J', 'b': 'Z',
            'l': 'Ljava/util/List;', 'm': 'Ljava/util/Map;', 'o': 'Ljava/lang/Object;', 'f': 'F', 'r': 'D',
            '@': None}
ANY_TYPE = r'\[*(?:L[^;]+;|[ZBCSIJFD])'


def signature_pattern(sig):
    """A regular expression for the descriptors that OXTAndroid*Call's
    signature letters can ask for (the first letter is the return type)."""
    def one(ch, is_return):
        if ch not in SIGCHARS:
            raise CheckError('unknown signature letter %r in %r' % (ch, sig))
        t = SIGCHARS[ch]
        if t is None:
            return 'Ljava/lang/Object;' if is_return else ANY_TYPE
        return re.escape(t)
    return '^\\(' + ''.join(one(ch, False) for ch in sig[1:]) + '\\)' + one(sig[0], True) + '$'


def strip_comments(text):
    """C++ source without its comments; strings and line breaks kept."""
    out = []
    i = 0
    n = len(text)
    while i < n:
        ch = text[i]
        if ch == '"' or ch == "'":
            j = i + 1
            while j < n and text[j] != ch:
                j += 2 if text[j] == '\\' else 1
            out.append(text[i:j + 1])
            i = j + 1
        elif text.startswith('//', i):
            j = text.find('\n', i)
            i = n if j < 0 else j
        elif text.startswith('/*', i):
            j = text.find('*/', i + 2)
            j = n if j < 0 else j + 2
            out.append('\n' * text.count('\n', i, j))
            i = j
        else:
            out.append(ch)
            i += 1
    return ''.join(out)


STR = r'"((?:[^"\\]|\\.)*)"'
CALL_PATTERNS = (
    ('engine', re.compile(r'\bOXTAndroidEngine(?:Remote)?Call\s*\(\s*' + STR + r'\s*,\s*' + STR)),
    ('object', re.compile(r'\bOXTAndroidObject(?:Remote)?Call\s*\(\s*[^,()]+(?:\([^()]*\))?\s*,\s*' + STR
                          + r'\s*,\s*' + STR)),
    ('static', re.compile(r'\bOXTAndroidStatic(?:Remote)?Call\s*\(\s*' + STR + r'\s*,\s*' + STR + r'\s*,\s*' + STR)),
    ('jni', re.compile(r'\b(Get(?:Static)?MethodID)\s*\(\s*([^,]+?)\s*,\s*' + STR + r'\s*,\s*' + STR)),
)
FIND_CLASS = re.compile(r'(\w+)\s*=\s*[^;]*?FindClass\s*\(\s*(?:OXTNAME\s*\(\s*)?"([^"]+)"')
GLOBAL_REF = re.compile(r'(\w+)\s*=\s*(?:\(\s*jclass\s*\)\s*)?\w+\s*->\s*NewGlobalRef\s*\(\s*(\w+)\s*\)')
ENGINE_CLASS = 'com/runrev/android/Engine'


def repo_path(path):
    """path as the checkout names it (tools/ci/x.py), or whole when it is
    not in the checkout (on Windows the temporary folder can be on another
    drive, where relpath has no answer)."""
    try:
        rel = os.path.relpath(path, REPO)
    except ValueError:
        return path.replace(os.sep, '/')
    return rel.replace(os.sep, '/')


class Call(object):
    def __init__(self, where, kind, cls, name, pattern, static, text):
        self.where = where
        self.file = where.rsplit(':', 1)[0]
        self.kind = kind
        self.cls = cls          # None: any class (a call on an object)
        self.name = name
        self.pattern = pattern  # a regular expression for the descriptor
        self.static = static
        self.text = text        # the signature as the source writes it


def source_calls(paths):
    """The engine's calls into Java that name their method and signature in
    the source (Call objects), from C++ files."""
    calls = []
    for path in paths:
        with open(path, encoding='utf-8', errors='replace') as f:
            text = strip_comments(f.read())
        rel = repo_path(path)
        found = {}
        for var, cls in FIND_CLASS.findall(text):
            found.setdefault(var, set()).add(cls.replace('.', '/'))
        # s_x_class = (jclass)env->NewGlobalRef(t_x_class): the same class
        for var, other in GLOBAL_REF.findall(text):
            if other in found:
                found.setdefault(var, set()).update(found[other])
        for kind, pattern in CALL_PATTERNS:
            for m in pattern.finditer(text):
                where = '%s:%d' % (rel, text.count('\n', 0, m.start()) + 1)
                if kind == 'engine':
                    name, sig = m.group(1), m.group(2)
                    calls.append(Call(where, kind, ENGINE_CLASS, name, signature_pattern(sig), False, sig))
                elif kind == 'object':
                    name, sig = m.group(1), m.group(2)
                    calls.append(Call(where, kind, OBJECT_CLASSES.get(os.path.basename(path)), name,
                                      signature_pattern(sig), False, sig))
                elif kind == 'static':
                    cls, name, sig = m.group(1), m.group(2), m.group(3)
                    calls.append(Call(where, kind, cls.replace('.', '/'), name, signature_pattern(sig), True, sig))
                else:
                    func, target, name, desc = m.groups()
                    lit = re.search(r'FindClass\s*\(\s*(?:OXTNAME\s*\(\s*)?"([^"]+)"', target)
                    var = re.match(r'^(?:\(\s*\w+\s*\))?\s*(\w+)$', target)
                    cls = None
                    if lit:
                        cls = lit.group(1).replace('.', '/')
                    elif var and len(found.get(var.group(1), ())) == 1:
                        cls = next(iter(found[var.group(1)]))
                    calls.append(Call(where, 'jni', cls, name, '^' + re.escape(desc) + '$',
                                      func == 'GetStaticMethodID', desc))
    return calls


def livecode_calls(path=None):
    """The calls into Java of LiveCode Community 9.6.3's engine (Call
    objects), from the list of them."""
    path = path or LIVECODE_CALLS
    calls = []
    with open(path, encoding='utf-8') as f:
        for number, line in enumerate(f, 1):
            words = line.split('#', 1)[0].split()
            if not words:
                continue
            if len(words) != 4 or not re.match(r'^[^:]+:\d+$', words[0]):
                raise CheckError('%s:%d is not a source file and line, a class, a method and a signature'
                                 % (repo_path(path), number))
            where, cls, name, text = words
            static = cls.startswith('static:')
            pattern = '^' + re.escape(text) + '$' if text.startswith('(') else signature_pattern(text)
            calls.append(Call('LiveCode 9.6.3\'s ' + where, 'listed', cls[7:] if static else cls, name, pattern,
                              static, text))
    return calls


class Classes(object):
    """The jar's classes, and Android's (the SDK's android.jar), read when a
    lookup reaches them."""

    def __init__(self, jar, android_jar=None):
        self.jar = jar
        self.android = zipfile.ZipFile(android_jar) if android_jar else None
        self.cache = {}

    def get(self, name):
        if name in self.jar:
            return self.jar[name]
        if name in self.cache:
            return self.cache[name]
        c = None
        if self.android is not None:
            try:
                c = parse_class(self.android.read(name + '.class'))
            except KeyError:
                c = None
        self.cache[name] = c
        return c

    def find_method(self, cls, name, pattern, static=None):
        """The descriptor of a method named name whose descriptor matches
        pattern, in cls or the classes and interfaces above it, as JNI's
        GetMethodID looks; None when there is none, and 'unknown' when a
        class on the way cannot be read (no android.jar given)."""
        seen = set()
        todo = [cls]
        unknown = False
        while todo:
            c_name = todo.pop(0)
            if c_name is None or c_name in seen:
                continue
            seen.add(c_name)
            c = self.get(c_name)
            if c is None:
                unknown = True
                continue
            for (m_name, desc), (acc, _code, _h) in c.methods.items():
                if m_name == name and re.match(pattern, desc):
                    if static is None or bool(acc & ACC_STATIC) == static:
                        return desc
            todo.append(c.super_name)
            todo.extend(c.interfaces)
        return 'unknown' if unknown else None


def check_calls(calls, classes, engine_strings, known=None):
    """Problems and lines for the engine's calls into Java against the
    jar. A call whose method name the runtime's engine does not hold
    (engine_strings, its bytes) is one this source makes and that engine
    does not; one that finds no method is listed and is not a problem."""
    known = KNOWN_CALLS if known is None else known
    problems = []
    lines = []
    counts = {'checked': 0, 'unknown': 0, 'not in engine': 0}
    seen = set()
    for call in calls:
        in_engine = engine_strings is None or call.name.encode('ascii') in engine_strings
        if call.cls is not None:
            found = classes.find_method(call.cls, call.name, call.pattern, call.static)
            where = call.cls
        else:
            found = None
            for c in sorted(classes.jar):
                found = classes.find_method(c, call.name, call.pattern, call.static)
                if found and found != 'unknown':
                    break
            where = 'any class of the jar or above one'
        if found == 'unknown':
            counts['unknown'] += 1
            lines.append('cannot say (no android.jar): %s %s %s in %s' % (call.where, call.name, call.text, where))
            continue
        counts['checked'] += 1
        key = (call.file, call.name, call.text)
        if found is not None:
            if key in known:
                problems.append('KNOWN_CALLS names %s %s %s, which finds its method now' % key)
                seen.add(key)
            continue
        text = '%s calls %s with the signature %s (%s), and %s has no such method' % (
            call.where, call.name, call.text, call.pattern, where)
        if key in known:
            seen.add(key)
            lines.append('KNOWN: %s\n    (%s)' % (text, known[key]))
        elif not in_engine:
            counts['not in engine'] += 1
            lines.append('not in the runtime\'s engine: %s' % text)
        else:
            problems.append(text)
    for key in sorted(set(known) - seen):
        problems.append('KNOWN_CALLS names %s %s %s, which the source no longer makes' % key)
    lines.append('%d calls into Java checked, %d not (no android.jar); %d find no method and the runtime\'s '
                 'engine does not make them, %d are KNOWN_CALLS'
                 % (counts['checked'], counts['unknown'], counts['not in engine'], len(seen)))
    return problems, lines


LCB_BINDING = re.compile(r'binds\s+to\s+"java:(com\.runrev\.[^">]+)>([^"(]+)\(([^")]*)\)([^"!]*)(?:!(\w+))?"')


def lcb_bindings(root):
    """[(where, class, method, parameters, return, call type)] of the
    bindings of LCB sources to classes of the Java layer."""
    out = []
    for dirpath, dirs, names in os.walk(root):
        dirs.sort()
        for x in sorted(names):
            if not x.endswith('.lcb'):
                continue
            path = os.path.join(dirpath, x)
            with open(path, encoding='utf-8', errors='replace') as f:
                text = f.read()
            rel = repo_path(path)
            for m in LCB_BINDING.finditer(text):
                where = '%s:%d' % (rel, text.count('\n', 0, m.start()) + 1)
                out.append((where, m.group(1).replace('.', '/'), m.group(2), m.group(3), m.group(4),
                            m.group(5) or 'instance'))
    return out


def check_bindings(bindings, classes):
    problems = []
    lines = []
    for where, cls, method, params, ret, call in bindings:
        c = classes.get(cls)
        if c is None:
            problems.append('%s binds to %s, which the jar does not have' % (where, cls))
            continue
        if method == 'interface':
            if not c.access & ACC_INTERFACE:
                problems.append('%s binds to %s as an interface, which it is not' % (where, cls))
            continue
        if call not in ('instance', 'static', 'nonvirtual'):
            problems.append('%s: a binding of the call type %s, which this check does not read' % (where, call))
            continue
        name, desc = ('<init>', '(%s)V' % params) if method == 'new' else (method, '(%s)%s' % (params, ret))
        found = classes.find_method(cls, name, '^' + re.escape(desc) + '$', call == 'static')
        if found == 'unknown':
            lines.append('cannot say (no android.jar): %s %s.%s:%s' % (where, cls, name, desc))
        elif found is None:
            problems.append('%s binds to %s.%s:%s (%s), which the jar does not have' % (where, cls, name, desc, call))
    return problems, lines + ['%d LCB bindings to the Java layer checked' % len(bindings)]


def code_of(path):
    """The text of a file, less the builder's lines that a comment starts
    (the builder keeps old code so); '' when there is no such file."""
    if not os.path.isfile(path):
        return ''
    with open(path, encoding='utf-8', errors='replace') as f:
        text = f.read()
    if path.endswith('.livecodescript'):
        text = '\n'.join(x for x in text.split('\n') if not re.match(r'\s*(--|#|//)', x))
    return text


def named_classes(runtime):
    """[(where, class)] of the classes of the Java layer that Android loads
    by name: those the manifest and the builder name."""
    out = []
    for path in (os.path.join(runtime, 'Manifest.xml'), BUILDER):
        for m in re.finditer(r'com\.runrev\.android(?:\.[A-Za-z_]\w*)+', code_of(path)):
            out.append((os.path.basename(path), m.group(0).replace('.', '/')))
    return sorted(set(out))


def looked_for_classes():
    """The classes whose entries the builder looks for in the runtime's jar
    (androidJavaLayerHas, by the entry's name, com/runrev/android/X.class):
    those it names only where the jar has them, as it declares
    RelaunchActivity only with a layer that has it (LiveCode Community
    9.6.3's has not). That the declaration follows the jar is the device
    check's (verify: the manifest declares RelaunchActivity exactly when
    the package's dex has it); this is only which names may be missing."""
    return {m.group(1) for m in re.finditer(r'(com/runrev/android/[\w/$]+)\.class', code_of(BUILDER))}


# The names under com.runrev.android that the builder writes and that are
# no class: meta-data of the application that the Java layer reads, each
# with what reads it. check_named says each, and asks the jar for none
META_DATA = {
    'com/runrev/android/EDGE_TO_EDGE':
        'LiveCodeActivity.asksForEdgeToEdge reads it (LiveCodeActivity.EDGE_TO_EDGE), which the builder writes '
        'for the Android card\'s "Edge to edge"',
}


def check_named(named, classes, looked_for=()):
    """Problems for the named classes the jar does not have, bar those of
    looked_for that only the builder names: it names them only where the
    jar has them, so a jar without one is said, and is no problem. A name
    of META_DATA is no class: said, and not looked for."""
    problems, lines = [], []
    builder = os.path.basename(BUILDER)
    checked = 0
    for where, cls in named:
        if where == builder and cls in META_DATA:
            lines.append('%s names %s, meta-data and no class: %s' % (where, cls, META_DATA[cls]))
            continue
        checked += 1
        if classes.get(cls) is not None:
            continue
        if where == builder and cls in looked_for:
            lines.append('%s names %s only where the jar has it, and this jar has not' % (where, cls))
        else:
            problems.append('%s names %s, which the jar does not have' % (where, cls))
    return problems, lines + ['%d classes named by the manifest and the builder checked' % checked]


# The OpenGL ES library an engine loads, and the version of the context
# OpenGLView must make for it. One Java layer serves two engines: LiveCode
# 9.6.3's, which the runtime carries, loads libGLESv1_CM and calls start();
# one built from this tree loads a later OpenGL ES library and calls what
# its source says, startGLES(kOXTAndroidOpenGLESVersion)
GLES_LIBRARIES = {'libGLESv1_CM.so': 1, 'libGLESv2.so': 2, 'libGLESv3.so': 3}
GLES_CLASS = 'com/runrev/android/OpenGLView'
GLES_SOURCE = 'engine/src/mblandroidopengl.cpp'
GLES_WITH_VERSION = 'startGLES'
EGL_CONTEXT_CLIENT_VERSION = 0x3098


def context_version(listing, argument=None):
    """The OpenGL ES version of the context a start method's code makes: the
    value it puts after EGL_CONTEXT_CLIENT_VERSION in the attributes it
    gives eglCreateContext (`argument` where that is its int parameter), or
    1 when it gives none (EGL's default); 0 when this check cannot read
    it."""
    for i, insn in enumerate(listing):
        # dup, const 0, const EGL_CONTEXT_CLIENT_VERSION, iastore, dup,
        # const 1, <the version>, iastore
        if insn == 'const %d' % EGL_CONTEXT_CLIENT_VERSION and i + 4 < len(listing):
            if listing[i + 3] != 'const 1':
                return 0
            m = re.match(r'const (\d+)$', listing[i + 4])
            if m:
                return int(m.group(1))
            if listing[i + 4] == 'iload p1' and argument is not None:
                return argument
            return 0
    return 1


def gles_contexts(classes, argument=None):
    """The OpenGL ES versions of the contexts OpenGLView makes: (start()'s,
    startGLES(argument)'s), each None where the view has no such method (or
    no argument is given) and 0 where this check cannot read it. start()
    may call startGLES with a constant, as this tree's does."""
    c = classes.get(GLES_CLASS)
    if c is None:
        return None, None

    def listing(name, desc):
        m = c.methods.get((name, desc))
        return None if m is None else code_listing(c, m[1], m[2], desc, False)
    plain, with_version = listing('start', '()V'), listing(GLES_WITH_VERSION, '(I)V')

    def started(value):
        return context_version(with_version, value) if with_version is not None else 0
    of_plain = None
    if plain is not None:
        call = 'invokevirtual %s.%s:(I)V' % (GLES_CLASS, GLES_WITH_VERSION)
        if call in plain:
            i = plain.index(call)
            m = re.match(r'const (\d+)$', plain[i - 1]) if i else None
            of_plain = started(int(m.group(1))) if m else 0
        else:
            of_plain = context_version(plain)
    of_version = started(argument) if argument is not None and with_version is not None else None
    return of_plain, of_version


def gles_version(classes):
    """The OpenGL ES version of the contexts OpenGLView.start() makes (see
    gles_contexts)."""
    return gles_contexts(classes)[0]


def source_gles_version(text=None):
    """The OpenGL ES version the engine's source asks OpenGLView for: None
    when it calls start(), kOXTAndroidOpenGLESVersion when it calls
    startGLES with it, 0 when this check cannot tell."""
    if text is None:
        with open(os.path.join(REPO, GLES_SOURCE), encoding='utf-8', errors='replace') as f:
            text = f.read()
    if re.search(r'GetMethodID\(\s*\w+\s*,\s*"start"\s*,\s*"\(\)V"\s*\)', text):
        return None
    if not re.search(r'GetMethodID\(\s*\w+\s*,\s*"%s"\s*,\s*"\(I\)V"\s*\)' % GLES_WITH_VERSION, text):
        return 0
    m = re.search(r'static const jint kOXTAndroidOpenGLESVersion = (\d+);', text)
    if not m or not re.search(r'CallVoidMethod\(\s*s_android_opengl_view\s*,\s*s_openglview_start_method\s*,'
                              r'\s*kOXTAndroidOpenGLESVersion\s*\)', text):
        return 0
    return int(m.group(1))


def check_gles(classes, needed, source=None):
    """Problems and lines for the OpenGL ES version of the contexts
    OpenGLView makes against the library each engine loads ({abi: [the
    libraries it needs]}). An engine that loads libGLESv1_CM (or none) is
    LiveCode 9.6.3's, which calls start(); one that loads a later library
    is built from this tree, whose source asks for `source`
    (source_gles_version: None when it calls start())."""
    of_plain = gles_contexts(classes)[0]
    if of_plain is None:
        return ['the jar has no %s.start' % GLES_CLASS], []
    problems = []
    lines = []
    if of_plain:
        lines.append('OpenGLView.start() makes OpenGL ES %d contexts' % of_plain)
    else:
        problems.append('%s.start asks for an OpenGL ES version this check cannot read' % GLES_CLASS)
    for abi in sorted(needed):
        libs = [x for x in needed[abi] if x in GLES_LIBRARIES]
        engine = max(GLES_LIBRARIES[x] for x in libs) if libs else None
        drawn = '%s (%s)' % (engine, ', '.join(libs) or 'no OpenGL ES library')
        lines.append('%s: the engine loads %s' % (abi, ', '.join(libs) or 'no OpenGL ES library'))
        if engine is not None and engine > 1 and source is not None:
            # built from this tree: it calls what its source says
            if not source:
                problems.append('%s: %s asks OpenGLView for an OpenGL ES version this check cannot read'
                                % (abi, GLES_SOURCE))
                continue
            call = '%s(%d)' % (GLES_WITH_VERSION, source)
            made = gles_contexts(classes, source)[1]
            if made is None:
                problems.append('%s: the engine calls OpenGLView.%s (%s), which the jar does not have'
                                % (abi, call, GLES_SOURCE))
                continue
            if not made:
                problems.append('%s: OpenGLView.%s asks for an OpenGL ES version this check cannot read'
                                % (abi, call))
                continue
        else:
            call, made = 'start()', of_plain
            if not made:
                continue
        if engine != made:
            problems.append('%s: the engine draws with OpenGL ES %s, and OpenGLView.%s makes OpenGL ES %d '
                            'contexts' % (abi, drawn, call, made))
        else:
            lines.append('%s: it calls OpenGLView.%s, which makes OpenGL ES %d contexts' % (abi, call, made))
    return problems, lines


def report(sections):
    problems = []
    for title, p, lines in sections:
        log()
        log('== %s' % title)
        for line in lines:
            log(line)
        for x in p:
            log('PROBLEM: ' + x)
        problems.extend(p)
    return problems


def jni(args):
    jar = read_jar(args.classes)
    log('jar: %s (%d classes, %d native methods)' % (args.classes, len(jar), len(natives(jar))))
    classes = Classes(jar, args.android_jar)
    engines = {}
    needed = {}
    strings = None
    for abi in ABIS:
        path = os.path.join(args.runtime, abi, ENGINE_NAME)
        if not os.path.isfile(path):
            continue
        with open(path, 'rb') as f:
            data = f.read()
        engines[abi], needed[abi] = elf_dynamic(data)
        if abi == 'arm64-v8a' or strings is None:
            strings = data
    if not engines:
        raise CheckError('%s has no engine (%s) for any of %s' % (args.runtime, ENGINE_NAME, ', '.join(ABIS)))
    sections = []
    p, lines = check_exports(jar, engines)
    sections.append(('Java_* functions of the engines', p, lines))
    paths = []
    for pattern in NATIVE_SOURCES:
        paths.extend(sorted(glob.glob(os.path.join(REPO, pattern))))
    p, lines = check_calls(source_calls(paths), classes, strings)
    sections.append(('the engine\'s calls into Java', p, lines))
    p, lines = check_calls(livecode_calls(), classes, None, {})
    sections.append(('the calls of LiveCode 9.6.3\'s engine, which a release runs with the same Java layer', p, lines))
    p, lines = check_bindings(lcb_bindings(os.path.join(REPO, LCB_SOURCES)), classes)
    sections.append(('LCB bindings', p, lines))
    # This checkout's jar must have every class the builder can name
    # (--every-named); a release's may lack those the builder looks for
    p, lines = check_named(named_classes(args.runtime), classes,
                           () if args.every_named else looked_for_classes())
    sections.append(('classes named by the manifest and the builder', p, lines))
    p, lines = check_gles(classes, needed, source_gles_version())
    sections.append(('OpenGL ES', p, lines))
    return report(sections)


# ---------------------------------------------------------------------------
# rules: what Android asks of the code, read in its instructions

PENDING_INTENT_GETS = ('getActivity', 'getActivities', 'getBroadcast', 'getService', 'getForegroundService')
PENDING_INTENT_FLAGS = ('com/runrev/android/Utils.immutablePendingIntentFlags:(I)I',
                        'com/runrev/android/Utils.mutablePendingIntentFlags:(I)I')


def check_pending_intents(classes):
    """Every PendingIntent.get* call of the jar takes its flags (its last
    argument, so the instruction just before the call) from Utils's
    immutablePendingIntentFlags or mutablePendingIntentFlags: Android 12 and
    newer refuse a PendingIntent that says neither FLAG_IMMUTABLE nor
    FLAG_MUTABLE, for an app that targets API 31 or newer."""
    problems = []
    count = 0
    for name in sorted(classes):
        c = classes[name]
        for (m_name, desc), (acc, code, handlers) in sorted(c.methods.items()):
            listing = code_listing(c, code, handlers, desc, bool(acc & ACC_STATIC))
            for i, insn in enumerate(listing):
                parts = insn.split(' ', 1)
                if parts[0] != 'invokestatic' or not parts[1].startswith('android/app/PendingIntent.'):
                    continue
                method = parts[1].split('.', 1)[1].split(':')[0]
                if method not in PENDING_INTENT_GETS:
                    continue
                count += 1
                before = listing[i - 1] if i else ''
                if before.split(' ', 1)[-1] not in PENDING_INTENT_FLAGS or not before.startswith('invokestatic'):
                    problems.append('%s.%s:%s makes a PendingIntent (%s) with flags that are not '
                                    'Utils.immutablePendingIntentFlags or mutablePendingIntentFlags (the '
                                    'instruction before: %s)' % (name, m_name, desc, method, before or 'none'))
    return problems, ['%d PendingIntent.get* calls checked' % count]


def rules(args):
    jar = read_jar(args.classes)
    log('jar: %s (%d classes)' % (args.classes, len(jar)))
    p, lines = check_pending_intents(jar)
    return report([('PendingIntent mutability', p, lines)])


# ---------------------------------------------------------------------------
# minsdk: what the code needs of Android, against the oldest Android an app
# can ask for

# The oldest Android a standalone can be built for: the first of the
# Android card's "Minimum Android Version" choices (5.0 - Lollipop, in
# ide/Toolset/resources/supporting_files/standalone_settings/
# standaloneSettings.tsv), which the builder writes into the manifest's
# minSdkVersion. Its apps run the jar on Android this old
MIN_API = 21

# The jar's own methods and classes that run only on newer Android, each
# with that API level and why: a method's code is checked at that level,
# and every reference to it (a call, or for a class any use: new, a
# static call, a cast) must itself be reached only on that level or newer,
# so that the claim is checked where the method is called, as Android
# lint's @RequiresApi is. A class is named alone, a method as
# class.name:descriptor
A = 'com/runrev/android/LiveCodeActivity'
REQUIRES_API = {
    A + '.onRequestPermissionsResult:(I[Ljava/lang/String;[I)V':
        (23, 'Android calls it only on 6.0 and newer, answering requestPermissions, which Engine calls only where '
             'SDK_INT >= 23'),
    A + '.registerBackCallback:()V':
        (33, 'onCreate calls it only where SDK_INT >= 33: the back callback of Android 13'),
    A + '$BackCallback':
        (33, 'an OnBackInvokedCallback (Android 13), made only by registerBackCallback'),
    'com/runrev/android/BusyIndicator.registerBackCallback:(Landroid/app/Dialog;)V':
        (33, 'showBusyIndicator calls it only where SDK_INT >= 33'),
    'com/runrev/android/BusyIndicator$BackCallback':
        (33, 'an OnBackInvokedCallback (Android 13), made only by BusyIndicator.registerBackCallback'),
    A + '.keepOutOfSystemBars:()V':
        (35, 'onCreate calls it only where SDK_INT >= 35, where Android 15 draws an app edge to edge'),
    A + '$SystemBarsPadding':
        (35, 'its insets are Android 11\'s; made only by keepOutOfSystemBars (Android 15 and newer)'),
    A + '.drawEdgeToEdge:()V':
        (30, 'onCreate calls it only where SDK_INT >= 30: the opt-in edge to edge layout is Android 11\'s'),
    A + '.showBarsForAppearance:(Landroid/content/res/Configuration;)V':
        (30, 'the bars\' appearance of a stack drawn edge to edge (WindowInsetsController, Android 11)'),
    A + '$EdgeToEdge':
        (30, 'its insets are Android 11\'s; made only by drawEdgeToEdge'),
    A + '.losesOrientation:()Z':
        (37, 'onCreate calls it only where SDK_INT >= 37, where Android leaves an app no orientation'),
    A + '$ShapeLayout':
        (37, 'its insets and window metrics are Android 11\'s; made only by onCreate, where losesOrientation says'),
    A + '$ShapeLayout$1':
        (37, 'the layout\'s own m_settle'),
    A + '$ShapeLayout$2':
        (37, 'made only by the layout\'s ask'),
    'com/runrev/android/LocalNetwork.isKeptOut:(Landroid/content/Context;)Z':
        (37, 'mustAsk and explain call it only where SDK_INT >= 37, where Android wants a permission for it'),
    'com/runrev/android/LocalNetwork.mustAsk:(Landroid/content/Context;)Z':
        (37, 'askFor and show call it only where SDK_INT >= 37'),
    'com/runrev/android/LocalNetwork$Question':
        (37, 'made only by askFor, past its check of SDK_INT'),
    'com/runrev/android/LiveCodeService.createNotice:()Landroid/app/Notification;':
        (37, 'goToForeground calls it only where SDK_INT >= 37: the notice of sound in the background'),
}

# Uses of newer Android, or of REQUIRES_API's methods, that no compare of
# SDK_INT keeps from older Android but something else does, each as (the
# method that has the use, what it uses) with why it runs only there. The
# check fails on an entry it no longer needs
GUARDED_ELSEWHERE = {
    (A + '.onConfigurationChanged:(Landroid/content/res/Configuration;)V',
     A + '.showBarsForAppearance:(Landroid/content/res/Configuration;)V'):
        'only where s_edge_to_edge is set, which only drawEdgeToEdge does (API 30 and newer)',
    (A + '.edgeToEdgeUncoveredArea:(Landroid/view/View;Landroid/graphics/Rect;)Z',
     A + '$EdgeToEdge.uncoveredArea:(Landroid/view/View;Landroid/graphics/Rect;)Z'):
        'only where s_edge_to_edge is set, which only drawEdgeToEdge does (API 30 and newer)',
    (A + '.edgeToEdgeWindowBounds:(Landroid/graphics/Rect;)Z',
     'android/view/WindowManager.getCurrentWindowMetrics:()Landroid/view/WindowMetrics;'):
        'only where s_edge_to_edge is set, which only drawEdgeToEdge does (API 30 and newer)',
    (A + '.edgeToEdgeWindowBounds:(Landroid/graphics/Rect;)Z',
     'android/view/WindowMetrics.getBounds:()Landroid/graphics/Rect;'):
        'only where s_edge_to_edge is set, which only drawEdgeToEdge does (API 30 and newer)',
    (A + '.setRequestedOrientation:(I)V',
     A + '$ShapeLayout.ask:(I)V'):
        'only where s_shape_layout is set, which only onCreate does (API 37 and newer)',
    (A + '.keepToPart:(Landroid/graphics/Rect;)V',
     A + '$ShapeLayout.getPart:(Landroid/graphics/Rect;)V'):
        'only where keptShape has one, for which s_shape_layout is set (API 37 and newer)',
    (A + '.keyboardHeight:()I',
     A + '$ShapeLayout.keyboardHeight:(I)I'):
        'only where s_shape_layout is set, which only onCreate does (API 37 and newer)',
}
del A

SDK_INT = 'android/os/Build$VERSION.SDK_INT:I'
# if_icmp<cond> on SDK_INT (pushed first) and a constant: the floor its
# jump (True) and its fall through (False) give, from the constant
SDK_BRANCHES = {
    'if_icmplt': lambda n: (None, n), 'if_icmpge': lambda n: (n, None),
    'if_icmple': lambda n: (None, n + 1), 'if_icmpgt': lambda n: (n + 1, None),
    'if_icmpeq': lambda n: (n, None), 'if_icmpne': lambda n: (None, n),
}
# the same with the constant pushed first (n < SDK_INT is SDK_INT > n)
SDK_BRANCHES_SWAPPED = {'if_icmplt': 'if_icmpgt', 'if_icmpge': 'if_icmple', 'if_icmple': 'if_icmpge',
                        'if_icmpgt': 'if_icmplt', 'if_icmpeq': 'if_icmpeq', 'if_icmpne': 'if_icmpne'}
ENDS = ('return', 'ireturn', 'lreturn', 'freturn', 'dreturn', 'areturn', 'athrow')


def api_versions_path(sdk, api=DEFAULT_API):
    """Android's record of the API level that brought each class, method
    and field (api-versions.xml, which Android lint reads): the
    platform's own (platforms/android-N/data), else platform-tools/api."""
    for path in (os.path.join(sdk, 'platforms', 'android-%s' % api, 'data', 'api-versions.xml'),
                 os.path.join(sdk, 'platform-tools', 'api', 'api-versions.xml')):
        if os.path.isfile(path):
            return path
    raise CheckError('no api-versions.xml in %s (platforms/android-%s/data or platform-tools/api)' % (sdk, api))


def read_api_versions(path):
    """{class: (since, [(superclass or interface, since)], {member: since})}
    of an api-versions.xml; a member is name(descriptor)return for a
    method, its name for a field, and a since that is not given, of a
    member or of an extends or implements, is the class's (a class's own
    is 1)."""
    import xml.etree.ElementTree as ET
    out = {}
    try:
        for _event, el in ET.iterparse(path):
            if el.tag != 'class':
                continue
            since = int(el.get('since', '1'))
            parents = [(x.get('name'), int(x.get('since', since)))
                       for x in el if x.tag in ('extends', 'implements')]
            members = {}
            for x in el:
                if x.tag in ('method', 'field'):
                    members[x.get('name')] = int(x.get('since', since))
            out[el.get('name')] = (since, parents, members)
            el.clear()
    except (ET.ParseError, ValueError) as e:
        raise CheckError('%s: %s' % (path, e))
    if not out:
        raise CheckError('%s names no class' % path)
    return out


class ApiLevels(object):
    """The API level a reference of the jar needs: the jar's own classes
    and methods need none, unless REQUIRES_API names them; Android's
    (api-versions.xml) need the level that brought the class and the
    member, looked for in the class, then its superclasses and interfaces.
    A member a class inherits by more than one path needs the lowest of
    them, as lint's NewApi takes it: on API 26 Method came to extend
    Executable, whose getName is API 26, but Method implements Member,
    whose getName is API 1, and the call works everywhere. A path counts
    from the level its extends or implements gives. None for a member that
    neither knows (a hidden API, or a library the app may not have)."""

    def __init__(self, jar, db, requires=None):
        self.jar = jar
        self.db = db
        self.requires = REQUIRES_API if requires is None else requires

    def of_class(self, name):
        name = name.lstrip('[').strip(';')
        if name.startswith('L'):
            name = name[1:]
        if name in self.jar:
            return self.requires.get(name, (0,))[0]
        if name in self.db:
            return self.db[name][0]
        return None if '/' in name else 0      # a primitive array

    def of_member(self, owner, member, method, initializes=False):
        """member: name:descriptor for a method, name:type for a field;
        initializes: the use is getstatic or putstatic, which runs the
        static initializer of the class that declares the field"""
        name, desc = member.split(':', 1)
        key = name + desc if method else name
        # what a class gives, whatever path reached it (the hierarchy has
        # no cycles; a class being looked at counts as giving nothing)
        found = {}

        def lowest(paths):
            levels = []
            for parent, since in paths:
                got = look(parent)
                if got is not None:
                    levels.append(max(since, got))
            return min(levels) if levels else None

        def look(cls):
            if cls is None:
                return None
            if cls in found:
                return found[cls]
            found[cls] = None
            got = None
            if cls in self.jar:
                c = self.jar[cls]
                # an instance field of the jar's own class needs what
                # REQUIRES_API gives the field alone: reading one runs none
                # of the class's code. A static field's use runs the static
                # initializer of the class that declares it, so it needs
                # what that class needs
                level = self.requires.get(cls, (0,))[0]
                own = level if method else 0
                mine = (name, desc) in (c.methods if method else c.fields)
                if mine:
                    got = max(level if method or initializes else 0,
                              self.requires.get('%s.%s' % (cls, member), (0,))[0])
                else:
                    got = lowest((p, own) for p in [c.super_name] + list(c.interfaces))
            elif cls in self.db:
                since, parents, members = self.db[cls]
                if key in members:
                    got = max(since, members[key])
                else:
                    got = lowest((p, max(since, s)) for p, s in parents)
            found[cls] = got
            return got
        return look(owner)


def sdk_floors(listing, start):
    """The lowest API level each instruction of a method's code (a
    code_listing, with its catch lines) can run on, given the level the
    method starts on: every compare of Build.VERSION.SDK_INT with a
    constant raises the floor on the branch it takes, and where paths meet
    the lowest floor holds (so an early return, an else and || or && all
    count). None for an instruction no path reaches."""
    insns = [x.split(' ') for x in listing if not x.startswith('catch ')]
    catches = []
    for x in listing:
        m = re.match(r'catch \S+ L(\d+)-L(\d+) -> L(\d+)$', x)
        if m:
            catches.append(tuple(int(g) for g in m.groups()))
    n = len(insns)

    def label(t):
        return int(t[1:])

    # where a jump or a handler enters: a compare whose operands a jump
    # can bring from elsewhere, as in (b ? 99 : SDK_INT) >= 30, raises
    # nothing
    entered = set(h for _lo, _hi, h in catches)
    for x in insns:
        if x[0] == 'goto' or x[0].startswith('if') or x[0] == 'switch':
            entered.update(label(t) for t in re.findall(r'L\d+', ' '.join(x[1:])))

    def edges(i):
        op = insns[i][0]
        out = []
        if op in ENDS or op == 'ret':
            pass
        elif op == 'goto':
            out.append((label(insns[i][1]), None))
        elif op == 'switch':
            out.append((label(insns[i][1]), None))
            out.extend((label(t), None) for t in re.findall(r"'(L\d+)'", ' '.join(insns[i][2:])))
        elif op.startswith('if'):
            taken, falls = None, None
            if op in SDK_BRANCHES and i >= 2 and i - 1 not in entered and i not in entered:
                a, b = insns[i - 2], insns[i - 1]
                if a == ['getstatic', SDK_INT] and b[0] == 'const':
                    taken, falls = SDK_BRANCHES[op](int(b[1]))
                elif a[0] == 'const' and b == ['getstatic', SDK_INT]:
                    taken, falls = SDK_BRANCHES[SDK_BRANCHES_SWAPPED[op]](int(a[1]))
            out.append((label(insns[i][1]), taken))
            out.append((i + 1, falls))
        else:
            out.append((i + 1, None))
        for lo, hi, handler in catches:
            if lo <= i < hi:
                out.append((handler, None))
        return [(j, f) for j, f in out if j < n]

    floors = [None] * n
    if not n:
        return floors
    floors[0] = start
    work = [0]
    while work:
        i = work.pop()
        for j, raised in edges(i):
            f = floors[i] if raised is None else max(floors[i], raised)
            if floors[j] is None or f < floors[j]:
                floors[j] = f
                work.append(j)
    return floors


REFS = {'invokevirtual': 'method', 'invokespecial': 'method', 'invokestatic': 'method',
        'invokeinterface': 'method', 'getstatic': 'field', 'putstatic': 'field', 'getfield': 'field',
        'putfield': 'field', 'new': 'class', 'anewarray': 'class', 'checkcast': 'class',
        'instanceof': 'class', 'multianewarray': 'class', 'ldc': 'class'}


def check_min_api(jar, db, min_api=MIN_API, requires=None, elsewhere=None):
    """minsdk: every class, method and field of Android that the jar's code
    uses is there on the API level that code can run on (sdk_floors, from
    min_api, or the level REQUIRES_API gives the method or its class);
    every class of the jar whose superclass or interface is newer than
    min_api is named by REQUIRES_API, at that level or above; and every
    entry of REQUIRES_API is in the jar and needed. Android loads a class
    whose method calls what it lacks, and throws only when the call runs,
    so a call that a check of SDK_INT keeps from older Android is safe."""
    requires = REQUIRES_API if requires is None else requires
    elsewhere = GUARDED_ELSEWHERE if elsewhere is None else elsewhere
    levels = ApiLevels(jar, db, requires)
    problems = []
    lines = []
    unknown = set()
    used = set()
    refs = 0
    guarded = 0
    for name in sorted(jar):
        c = jar[name]
        own = requires.get(name, (min_api,))[0]
        for parent in [c.super_name] + list(c.interfaces):
            need = levels.of_class(parent) if parent else 0
            if need is not None and need > own:
                problems.append('%s extends or implements %s, which is API %d, and REQUIRES_API does not say it '
                                'runs only on API %d or newer (Android cannot load it before)' % (
                                    name, parent, need, need))
        if name in requires:
            used.add(name)
        for (m_name, desc), (acc, code, handlers) in sorted(c.methods.items()):
            key = '%s.%s:%s' % (name, m_name, desc)
            start = max(own, requires.get(key, (min_api,))[0])
            if key in requires:
                used.add(key)
            listing = code_listing(c, code, handlers, desc, bool(acc & ACC_STATIC), casts=True)
            floors = sdk_floors(listing, start)
            insns = [x for x in listing if not x.startswith('catch ')]
            for i, insn in enumerate(insns):
                parts = insn.split(' ', 1)
                kind = REFS.get(parts[0])
                if kind is None or len(parts) < 2 or floors[i] is None:
                    continue
                target = parts[1]
                if parts[0] == 'ldc':
                    if ' ' in target or target.startswith('string'):
                        continue                    # a number or a string
                if parts[0] == 'multianewarray':
                    target = target.rsplit(' ', 1)[0]
                if kind == 'class':
                    need = levels.of_class(target)
                    what = target
                else:
                    owner, member = target.split('.', 1)
                    need = levels.of_member(owner, member, kind == 'method',
                                            parts[0] in ('getstatic', 'putstatic'))
                    what = target
                    if need is None:
                        unknown.add(target)
                refs += 1
                if need is None or need <= min_api:
                    continue
                if need > floors[i] and (key, what) in elsewhere:
                    used.add((key, what))
                    guarded += 1
                elif need > floors[i]:
                    problems.append('%s uses %s, which is API %d, where it can run on API %d (%s)' % (
                        key, what, need, floors[i], parts[0]))
                else:
                    guarded += 1
            for line in listing:
                m = re.match(r'catch (\S+) L', line)
                if m and m.group(1) != 'any':
                    need = levels.of_class(m.group(1))
                    if need is not None and need > start:
                        problems.append('%s catches %s, which is API %d, where it can run on API %d' % (
                            key, m.group(1), need, start))
    for key in sorted(requires):
        if key not in used:
            problems.append('REQUIRES_API names %s, which the jar does not have' % key)
    for key in sorted(elsewhere):
        if key not in used:
            problems.append('GUARDED_ELSEWHERE names %s using %s, which it no longer does where its SDK_INT '
                            'check falls short' % key)
    lines.append('%d references to classes, methods and fields checked against API %d; %d of them newer, each '
                 'reached only where SDK_INT is high enough' % (refs, min_api, guarded))
    lines.append('%d of the jar\'s methods and classes run only on newer Android (REQUIRES_API), and %d uses are '
                 'kept from older Android by something other than SDK_INT (GUARDED_ELSEWHERE)' % (
                     len(requires), len(elsewhere)))
    if unknown:
        lines.append('%d references that api-versions.xml does not know (not checked): %s' % (
            len(unknown), ', '.join(sorted(unknown)[:40]) + (' ...' if len(unknown) > 40 else '')))
    return problems, lines


def minsdk(args):
    jar = read_jar(args.classes)
    path = args.api_versions or api_versions_path(args.sdk)
    db = read_api_versions(path)
    log('jar: %s (%d classes); api-versions: %s (%d classes); minimum API %d' % (
        args.classes, len(jar), path, len(db), args.min_api))
    p, lines = check_min_api(jar, db, args.min_api)
    return report([('API levels against API %d' % args.min_api, p, lines)])


# ---------------------------------------------------------------------------

def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    sub = ap.add_subparsers(dest='command', required=True)
    b = sub.add_parser('build')
    b.add_argument('--sdk', required=True)
    b.add_argument('--out', required=True)
    b.add_argument('--api', default=DEFAULT_API)
    b.add_argument('--jdk')
    c = sub.add_parser('compare')
    c.add_argument('--old', required=True)
    c.add_argument('--new', required=True)
    j = sub.add_parser('jni')
    j.add_argument('--classes', required=True)
    j.add_argument('--runtime', required=True, help='a Runtime/Android folder')
    j.add_argument('--android-jar', help="the SDK's android.jar, for methods of Android's own classes")
    j.add_argument('--every-named', action='store_true',
                   help='the jar must have every class the builder names, those it names only '
                        'where the jar has them too (for a jar built from this checkout)')
    r = sub.add_parser('rules')
    r.add_argument('--classes', required=True)
    m = sub.add_parser('minsdk')
    m.add_argument('--classes', required=True)
    where = m.add_mutually_exclusive_group(required=True)
    where.add_argument('--sdk', help='an Android SDK, whose api-versions.xml it reads')
    where.add_argument('--api-versions', help='an api-versions.xml')
    m.add_argument('--min-api', type=int, default=MIN_API)
    args = ap.parse_args(argv)
    try:
        problems = {'build': build, 'compare': compare, 'jni': jni, 'rules': rules,
                    'minsdk': minsdk}[args.command](args)
    except CheckError as e:
        problems = [str(e)]
    log()
    if problems:
        for x in problems:
            log('PROBLEM: %s' % x)
            annotate('error', 'Android Java %s: %s' % (args.command, x.split('\n')[0]))
        summary('**Android Java %s**: %d problem(s)\n\n%s' % (
            args.command, len(problems), '\n'.join('- ' + x.split('\n')[0] for x in problems)))
        log('Android Java %s: failed' % args.command)
        return 1
    summary('**Android Java %s**: passed' % args.command)
    log('Android Java %s: passed' % args.command)
    return 0


if __name__ == '__main__':
    sys.exit(main())
