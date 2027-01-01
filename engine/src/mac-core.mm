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
   Seth Morrow (2026), Tom Perry (2026) and Emily-Elizabeth Howard (2026);
   its Git history and CHANGELOG.md say what changed. */

#include <Cocoa/Cocoa.h>
#include <Carbon/Carbon.h>
#include <QuartzCore/QuartzCore.h>

#include "typedefs.h"
#include "platform.h"
#include "platform-internal.h"

#include "mac-internal.h"

// Whether the system is set to Dark, read afresh (mac-system.mm)
bool OXTMacPlatformSystemStyleIsDark(void);

#include "graphics_util.h"
#include "pointer-settings.h"

#include "libscript/script.h"

#include <objc/objc-runtime.h>

////////////////////////////////////////////////////////////////////////////////

// MW-2014-08-14: [[ Bug 13016 ]] This holds the window that is currently being
//   moved by the windowserver.
static OXTPlatformWindowRef s_moving_window = nil;

static NSWindow *s_pseudo_modal_for = nil;

////////////////////////////////////////////////////////////////////////////////

@implementation OXTApplication

- (void)sendEvent:(NSEvent *)p_event
{
	if (!OXTMacPlatformApplicationSendEvent(p_event))
	{
        [super sendEvent: p_event];
    }
}

@end

// The Info.plist of an application says which class it is (NSPrincipalClass). One from before
// has the class's name from then, and finds it still.
@interface com_runrev_livecode_MCApplication: OXTApplication // an old name, kept
@end

@implementation com_runrev_livecode_MCApplication // an old name, kept
@end

bool OXTMacPlatformApplicationSendEvent(NSEvent *p_event)
{
    if ([p_event type] == NSEventTypeApplicationDefined &&
        [p_event subtype] == kOXTMacPlatformMouseSyncEvent)
	{
        OXTMacPlatformHandleMouseSync();
		return true;
	}

    // [[ Bug 525 ]] Non-destructive re-entry check posted after native modals.
    if ([p_event type] == NSEventTypeApplicationDefined &&
        [p_event subtype] == kOXTMacPlatformMouseResyncEvent)
	{
        OXTMacPlatformHandleMouseResync();
		return true;
	}

    if ([p_event type] == NSEventTypeApplicationDefined &&
        [p_event subtype] == kOXTMacPlatformDrawSyncEvent)
	{
		OXTMacPlatformHandleDrawSync([p_event window]);
		return true;
	}

	// MW-2014-08-14: [[ Bug 13016 ]] Whilst the windowserver moves a window
	//   we intercept mouseDragged events so we can keep script informed.
	NSWindow *t_window;
	t_window = [p_event window];
	if (s_moving_window != nil &&
		t_window == ((OXTMacPlatformWindow *)s_moving_window) -> GetHandle())
	{
		if ([p_event type] == NSEventTypeLeftMouseDragged)
			OXTMacPlatformWindowWindowMoved(t_window, s_moving_window);
		else if ([p_event type] == NSEventTypeLeftMouseUp)
			OXTMacPlatformApplicationWindowStoppedMoving(s_moving_window);
	}
	
	// No window hears from AppKit that a key has been let go while Command is down: a
	// view of ours does from here.
	if ([p_event type] == NSEventTypeKeyUp && ([p_event modifierFlags] & NSEventModifierFlagCommand) != 0)
	{
		NSResponder *t_view;
		t_view = [[NSApp keyWindow] firstResponder];
		if ([t_view isKindOfClass: [OXTWindowView class]])
		{
			[t_view keyUp: p_event];
			return true;
		}
	}
	
	return false;
}

bool OXTMacPlatformApplicationWindowIsMoving(OXTPlatformWindowRef p_window)
{
    return p_window == s_moving_window;
}

void OXTMacPlatformApplicationWindowStartedMoving(OXTPlatformWindowRef p_window)
{
    if (s_moving_window != nil)
        OXTMacPlatformApplicationWindowStoppedMoving(s_moving_window);
    
    OXTPlatformRetainWindow(p_window);
    s_moving_window = p_window;
}

void OXTMacPlatformApplicationWindowStoppedMoving(OXTPlatformWindowRef p_window)
{
    if (s_moving_window == nil)
        return;
    
	// IM-2014-10-29: [[ Bug 13814 ]] Call windowMoveFinished to signal end of dragging,
	//   which is not reported to the delegate when the window doesn't actually move.
	[[((OXTMacPlatformWindow*)s_moving_window)->GetHandle() delegate] windowMoveFinished];

    OXTPlatformReleaseWindow(s_moving_window);
    s_moving_window = nil;
}

void OXTMacPlatformApplicationBecomePseudoModalFor(NSWindow *p_window)
{
    // MERG-2016-03-04: ensure pseudo modals open above any calling modals
    [p_window setLevel: kCGPopUpMenuWindowLevel];
    s_pseudo_modal_for = p_window;
}

NSWindow *OXTMacPlatformApplicationPseudoModalFor(void)
{
    // MERG-2016-03-04: ensure pseudo modals remain above any calling modals
    // If we need to check whether we're pseudo-modal, it means we're in a
    // situation where that window needs to be forced to the front
    if (s_pseudo_modal_for != nil)
        [s_pseudo_modal_for orderFrontRegardless];
    
    return s_pseudo_modal_for;
}

////////////////////////////////////////////////////////////////////////////////

@implementation OXTPendingAppleEvent

- (id)initWithEvent: (const AppleEvent *)event andReply: (AppleEvent *)reply
{
    self = [super init];
    if (self == nil)
        return nil;
    
    m_event = *event;
    m_reply = *reply;
    
    return self;
}

- (void)dealloc
{
    AEDisposeDesc(&m_event);
    AEDisposeDesc(&m_reply);
    [super dealloc];
}

- (AppleEvent *)getEvent
{
    return &m_event;
}

- (AppleEvent *)getReply
{
    return &m_reply;
}

@end

////////////////////////////////////////////////////////////////////////////////

@implementation OXTApplicationDelegate

//////////

- (id)initWithArgc:(int)argc argv:(OXTStringRef *)argv envp:(OXTStringRef*)envp
{
	self = [super init];
	if (self == nil)
		return nil;
	
	m_argc = argc;
	m_argv = argv;
	m_envp = envp;
	
    m_explicit_quit = false;
    
    m_running = false;
    
    m_pending_apple_events = [[NSMutableArray alloc] initWithCapacity: 0];
    
	return self;
}

//////////

- (void)initializeModules
{
	OXTPlatformInitializeColorTransform();
	OXTPlatformInitializeAbortKey();
    OXTPlatformInitializeMenu();
}

- (void)finalizeModules
{
    OXTPlatformFinalizeMenu();
	OXTPlatformFinalizeAbortKey();
	OXTPlatformFinalizeColorTransform();
}

//////////

- (NSError *)application:(NSApplication *)application willPresentError:(NSError *)error
{
    return error;
}

//////////

- (BOOL)applicationShouldHandleReopen:(NSApplication *)sender hasVisibleWindows:(BOOL)flag
{
	return NO;
}

//////////

static OSErr preDispatchAppleEvent(const AppleEvent *p_event, AppleEvent *p_reply, SRefCon p_context)
{
    return [(OXTApplicationDelegate*)[NSApp delegate] preDispatchAppleEvent: p_event withReply: p_reply];
}

- (OSErr)preDispatchAppleEvent: (const AppleEvent *)p_event withReply: (AppleEvent *)p_reply
{
    extern OSErr OXTAppleEventHandlerDoAEAnswer(const AppleEvent *event, AppleEvent *reply, long refcon);
    extern OSErr OXTAppleEventHandlerDoSpecial(const AppleEvent *event, AppleEvent *reply, long refcon);
    extern OSErr OXTAppleEventHandlerDoOpenDoc(const AppleEvent *event, AppleEvent *reply, void (*p_open)(OXTStringRef p_path));
    
    if (!m_running)
    {
        OXTPendingAppleEvent *t_event;
        t_event = [[OXTPendingAppleEvent alloc] initWithEvent: p_event andReply: p_reply];
        [m_pending_apple_events addObject: t_event];
        AESuspendTheCurrentEvent(p_event);
        return noErr;
    }
    
	DescType rType;
	Size rSize;
	AEEventClass aeclass;
	AEGetAttributePtr(p_event, keyEventClassAttr, typeType, &rType, &aeclass, sizeof(AEEventClass), &rSize);
    
	AEEventID aeid;
	AEGetAttributePtr(p_event, keyEventIDAttr, typeType, &rType, &aeid, sizeof(AEEventID), &rSize);
    
    // MW-2014-08-12: [[ Bug 13140 ]] Handle the appleEvent to cause a termination otherwise
    //   we don't quit if the app is in the background (I think this is because we roll our
    //   own event handling loop and don't use [NSApp run]).
    if (aeclass == kCoreEventClass && aeid == kAEQuitApplication)
    {
        [NSApp terminate: self];
        return noErr;
    }
    
    if (aeclass == kCoreEventClass && aeid == kAEAnswer)
        return OXTAppleEventHandlerDoAEAnswer(p_event, p_reply, 0);
    
    // SN-2014-10-13: [[ Bug 13644 ]] Break the wait loop after we handled the Apple Event
    OSErr t_err;
    t_err = OXTAppleEventHandlerDoSpecial(p_event, p_reply, 0);
    if (t_err == errAEEventNotHandled)
    {
        if (aeclass == kCoreEventClass && aeid == kAEOpenDocuments)
            t_err = OXTAppleEventHandlerDoOpenDoc(p_event, p_reply, OXTPlatformCallbackSendApplicationOpenDocument);
    }
    
    if (t_err != errAEEventNotHandled)
        OXTPlatformBreakWait();
    
    return t_err;
}

- (void)applicationWillFinishLaunching: (NSNotification *)notification
{
    AEInstallSpecialHandler(keyPreDispatch, preDispatchAppleEvent, False);
}

- (void)applicationDidFinishLaunching: (NSNotification *)notification
{	
	// Initialize everything.
	[self initializeModules];
	
	NSAutoreleasePool *t_pool;
	t_pool = [[NSAutoreleasePool alloc] init];
	
    // MW-2014-04-23: [[ Bug 12080 ]] Always create a dummy window which should
    //   always sit at the bottom of our window list so that palettes have something
    //   to float above.
    NSWindow *t_dummy_window;
    t_dummy_window = [[NSWindow alloc] initWithContentRect: NSZeroRect styleMask: NSWindowStyleMaskBorderless backing:NSBackingStoreBuffered defer:YES];
    [t_dummy_window orderFront: nil];
    
	// Dispatch the startup callback.
	int t_error_code;
	OXTAutoStringRef t_error_message;
	OXTPlatformCallbackSendApplicationStartup(m_argc, m_argv, m_envp, t_error_code, &t_error_message);
	
	[t_pool release];
	
	// If the error code is non-zero, startup failed so quit.
	if (t_error_code != 0)
	{
		// If the error message is non-nil, report it in a suitable way.
		if (*t_error_message != nil)
        {
            OXTAutoStringRefAsUTF8String t_utf8_message;
            if (t_utf8_message . Lock(*t_error_message))
				fprintf(stderr, "Startup error - %s\n", *t_utf8_message);
        }
		
		// Finalize everything
		[self finalizeModules];
		
		// Now exit the application with the appropriate code.
		exit(t_error_code);
	}
    
    m_running = true;

    // Dispatch pending apple events
    while([m_pending_apple_events count] > 0)
    {
        OXTPendingAppleEvent *t_event;
        t_event = [m_pending_apple_events objectAtIndex: 0];
        [m_pending_apple_events removeObjectAtIndex: 0];
        
        [self preDispatchAppleEvent: [t_event getEvent] withReply: [t_event getReply]];
        AEResumeTheCurrentEvent([t_event getEvent], [t_event getReply], (AEEventHandlerUPP)kAENoDispatch, 0);
        
        //[t_event process];
        
        [t_event release];
    }
	
	[[NSDistributedNotificationCenter defaultCenter] addObserver:self
									 selector:@selector(interfaceThemeChangedNotification:)
								     name:@"AppleInterfaceThemeChangedNotification" object:nil];
	
	//-- tperry 11th October 2025
	// Also listen for the modern appearance change notification
	if (@available(macOS 10.14, *)) {
		[[NSNotificationCenter defaultCenter] addObserver:self
										 selector:@selector(interfaceThemeChangedNotification:)
										     name:NSSystemColorsDidChangeNotification object:nil];
		
		// Set initial application appearance for system dialogs
		NSAppearanceName t_appearance_name;
		if (OXTMacPlatformSystemStyleIsDark())
			t_appearance_name = NSAppearanceNameDarkAqua;
		else
			t_appearance_name = NSAppearanceNameAqua;
		
		NSAppearance *t_appearance = [NSAppearance appearanceNamed:t_appearance_name];
		[NSApp setAppearance:t_appearance];
	}
    
	if ([NSWindow respondsToSelector:@selector(allowsAutomaticWindowTabbing)])
		[NSWindow setAllowsAutomaticWindowTabbing: NO];
	
	// A window the backdrop covers changes its occlusion state, which is
	// when it is put back behind our windows (see
	// OXTMacPlatformSyncBackdropIfRaised).
	[[NSNotificationCenter defaultCenter] addObserver: self
											 selector: @selector(windowOcclusionChanged:)
												 name: NSWindowDidChangeOcclusionStateNotification
											   object: nil];

	// We started up successfully, so queue the root runloop invocation
	// message.
	[self performSelector: @selector(runMainLoop) withObject: nil afterDelay: 0];
}

- (void)windowOcclusionChanged:(NSNotification *)notification
{
	OXTMacPlatformSyncBackdropIfRaised();
}

- (void)syncBackdropIfRaised
{
	OXTMacPlatformSyncBackdropIfRaised();
}

- (void)interfaceThemeChangedNotification:(NSNotification *)notification
{
	//-- tperry 11th October 2025
	// Update all window appearances when system theme changes
	extern void OXTMacPlatformUpdateAllWindowAppearances(void);
	OXTMacPlatformUpdateAllWindowAppearances();
	
	OXTPlatformCallbackSendSystemAppearanceChanged();
}

- (void)runMainLoop
{
    for(;;)
    {
        bool t_continue;
    
        NSAutoreleasePool *t_pool;
        t_pool = [[NSAutoreleasePool alloc] init];
    
        OXTPlatformCallbackSendApplicationRun(t_continue);
        
        [t_pool release];
        
        if (!t_continue)
            break;
    }
    
    // If we get here then it was due to an exit from the main runloop caused
    // by an explicit quit. In this case, then we set a flag so that termination
    // happens without sending messages.
    m_explicit_quit = true;
	
    [NSApp terminate: self];
}

//////////

// This is sent when the last window closes - as LiveCode apps are expected
// to control termination (via quit), we always say 'NO' don't close.
- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication *)sender
{
	return NO;
}

- (NSApplicationTerminateReply)applicationShouldTerminate:(NSApplication *)sender
{
    // If the quit was explicit (runloop exited) then just terminate now.
    if (m_explicit_quit)
        return NSTerminateNow;
    
    if (OXTMacPlatformApplicationPseudoModalFor() != nil)
        return NSTerminateCancel;
    
    // There is an NSApplicationTerminateReplyLater result code which will place
	// the runloop in a modal loop for exit dialogs. We'll try the simpler
	// option for now of just sending the callback and seeing what AppKit does
	// with the (eventual) event loop that will result...
	bool t_terminate;
	OXTPlatformCallbackSendApplicationShutdownRequest(t_terminate);
	
	if (t_terminate)
		return NSTerminateNow;
	
	return NSTerminateCancel;
}

- (void)applicationWillTerminate:(NSNotification *)notification
{
	// Dispatch the shutdown callback.
	int t_exit_code;
	OXTPlatformCallbackSendApplicationShutdown(t_exit_code);
	
	// Finalize everything
	[self finalizeModules];
	
	// Now exit the application with the appropriate code.
	exit(t_exit_code);
}

// Dock menu handling.
- (NSMenu *)applicationDockMenu:(NSApplication *)sender
{
	return OXTMacPlatformGetIconMenu();
}

//////////

- (void)applicationWillHide:(NSNotification *)notification
{
}

- (void)applicationDidHide:(NSNotification *)notification
{
}

- (void)applicationWillUnhide:(NSNotification *)notification
{
}

- (void)applicationDidUnhide:(NSNotification *)notification
{
}

//////////

- (void)applicationWillBecomeActive:(NSNotification *)notification
{
    // MW-2014-04-23: [[ Bug 12080 ]] Loop through all our windows and any OXTPanels
    //   get set to not be floating. This is so that they sit behind the windows
    //   of other applications (like we did before).
    for(NSNumber *t_window_id in [[NSWindow windowNumbersWithOptions: 0] reverseObjectEnumerator])
    {
        NSWindow *t_window;
        t_window = [NSApp windowWithWindowNumber: [t_window_id longValue]];
        if (![t_window isKindOfClass: [OXTPanel class]])
        {
            continue;
        }
        
        [(OXTPanel *)t_window setFloatingPanel: YES];
    }
}

- (void)applicationDidBecomeActive:(NSNotification *)notification
{
	// With the backdrop showing, the app comes forward as a whole, as the
	// Dock and Command-Tab bring it (see OXTPlatformRaiseWindowsWithBackdrop).
	OXTPlatformRaiseWindowsWithBackdrop();

	OXTPlatformCallbackSendApplicationResume();
}

- (void)applicationWillResignActive:(NSNotification *)notification
{
    // MW-2014-04-23: [[ Bug 12080 ]] Loop through all our windows and move any
    //   OXTPanels to be above the top-most non-panel.
    NSInteger t_above_window_id;
    for(NSNumber *t_window_id in [[NSWindow windowNumbersWithOptions: 0] reverseObjectEnumerator])
    {
        NSWindow *t_window;
        t_window = [NSApp windowWithWindowNumber: [t_window_id longValue]];
        if (![t_window isKindOfClass: [OXTPanel class]])
        {
            t_above_window_id = [t_window_id longValue];
            continue;
        }
        
        [(OXTPanel *)t_window setFloatingPanel: NO];
        [t_window orderWindow: NSWindowAbove relativeTo: t_above_window_id];
        t_above_window_id = [t_window_id longValue];
    }
}

- (void)applicationDidResignActive:(NSNotification *)notification
{
	OXTPlatformCallbackSendApplicationSuspend();
}

//////////

- (void)applicationWillUpdate:(NSNotification *)notification
{
}

- (void)applicationDidUpdate:(NSNotification *)notification
{
}

//////////

- (void)applicationDidChangeScreenParameters:(NSNotification *)notification
{
	OXTMacPlatformHandleScreensChanged();
	
	// Dispatch the notification.
	OXTPlatformCallbackSendScreenParametersChanged();
}

//////////

- (BOOL)application:(NSApplication *)sender openFile:(NSString *)filename
{
	return NO;
}

- (void)application:(NSApplication *)sender openFiles:(NSArray *)filenames
{
	[NSApp replyToOpenOrPrint: NSApplicationDelegateReplyCancel];
}

- (BOOL)application:(NSApplication *)sender openTempFile:(NSString *)filename
{
	return NO;
}

- (BOOL)applicationShouldOpenUntitledFile:(NSApplication *)sender
{
	return NO;
}

- (BOOL)applicationOpenUntitledFile:(NSApplication *)sender
{
	return NO;
}

- (BOOL)application:(id)sender openFileWithoutUI:(NSString *)filename
{
	return NO;
}

//////////

- (NSApplicationPrintReply)application:(NSApplication *)application printFiles:(NSArray *)fileNames withSettings:(NSDictionary *)printSettings showPrintPanels:(BOOL)showPrintPanels
{
	return NSPrintingCancelled;
}

//////////

@end

////////////////////////////////////////////////////////////////////////////////

static CFRunLoopObserverRef s_observer = nil;
static bool s_in_blocking_wait = false;

struct OXTModalSession
{
	NSModalSession session;
	OXTMacPlatformWindow *window;
	bool is_done;
};

static OXTAutoArray<OXTModalSession> s_modal_sessions;
static OXTAutoArray<NSModalSession> s_running_modal_sessions;

void OXTPlatformBringProgramToFront(void)
{
	ProcessSerialNumber t_psn = { 0, kCurrentProcess };
	// OXT-Beyond: (this stays. It brings all of the program's windows, and a program that
	// has none yet. Of what AppKit has, -activateIgnoringOtherApps: brings the one window
	// that gets the keys, -activateWithOptions: leaves a program without a window where it
	// is, and -activate leaves another one in front that the user is at)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
	SetFrontProcess(&t_psn);
#pragma clang diagnostic pop
}

// OXT-Beyond: these two stay. What Apple names in their place (NSAnimationContext)
// is for changes that are made in one go, and between these the run loop may run.
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"

void OXTMacDisableScreenUpdates(void)
{
	NSDisableScreenUpdates();
}

void OXTMacEnableScreenUpdates(void)
{
	NSEnableScreenUpdates();
}

#pragma clang diagnostic pop

void OXTMacPlatformWaitEventObserverCallback(CFRunLoopObserverRef observer, CFRunLoopActivity activity, void *info)
{
 	if (s_in_blocking_wait)
		OXTPlatformBreakWait();
}

static uindex_t s_event_checking_disabled = 0;

void OXTMacPlatformEnableEventChecking(void)
{
	s_event_checking_disabled -= 1;
}

void OXTMacPlatformDisableEventChecking(void)
{
	s_event_checking_disabled += 1;
}

bool OXTMacPlatformIsEventCheckingEnabled(void)
{
	return s_event_checking_disabled == 0;
}

bool OXTPlatformWaitForEvent(double p_duration, bool p_blocking)
{
	if (!OXTMacPlatformIsEventCheckingEnabled())
		return false;
	
    // Make sure we have our observer and install it. This is used when we are
    // blocking and should break the event loop whenever a new event is added
    // to the queue.
    if (s_observer == nil)
    {
        s_observer = CFRunLoopObserverCreate(kCFAllocatorDefault, kCFRunLoopAfterWaiting, true, 0, OXTMacPlatformWaitEventObserverCallback, NULL);
        CFRunLoopAddObserver([[NSRunLoop currentRunLoop] getCFRunLoop], s_observer, (CFStringRef)NSEventTrackingRunLoopMode);
    }
    
	// Handle all the pending callbacks.
	OXTMacPlatformRunScheduledCallbacks();
	
	s_in_blocking_wait = true;
	
	// Track whether a modal session was closed or not
	bool t_modal_closed = false;
	
	// Check if there is a runnable modal session, this will be the most recently created
	//     session if it is not already being run.
	bool t_run_modal = false;
	if (s_modal_sessions.Size() > 0)
	{
		t_run_modal = true;
		OXTModalSession t_session = s_modal_sessions[s_modal_sessions.Size() - 1];
		// Test if the session is currently running. If it is then don't run it again
		for (uindex_t t_index = 0; t_index < s_running_modal_sessions.Size(); t_index++)
		{
			if (s_running_modal_sessions[t_index] == t_session.session)
			{
				t_run_modal = false;
				break;
			}
		}
	}

	NSAutoreleasePool *t_pool;
	t_pool = [[NSAutoreleasePool alloc] init];
	
	// MW-2014-07-24: [[ Bug 12939 ]] If we are running a modal session, then don't then wait
	//   for events - event handling happens inside the modal session.
	NSEvent *t_event = nil;
	if (t_run_modal)
	{
		// Wait for an event, but leave on the queue
		t_event = [NSApp nextEventMatchingMask: p_blocking ? NSEventMaskApplicationDefined : NSEventMaskAny
									 untilDate: [NSDate dateWithTimeIntervalSinceNow: p_duration]
										inMode: p_blocking ? NSEventTrackingRunLoopMode : NSDefaultRunLoopMode
									   dequeue: NO];
		
		// Fetch the most deeply-nested modal session to run
		OXTModalSession t_session = s_modal_sessions[s_modal_sessions.Size() - 1];

		// Run the modal session, if it has been created yet (it might not if this
		// wait was triggered by reacting to an event caused as part of creating
		// the modal session, e.g. when losing window focus).
		NSModalSession t_ns_session;
		t_ns_session = t_session.session;
		
		if (t_ns_session != nil)
		{
			OXTMust(s_running_modal_sessions.Push(t_ns_session));
			[NSApp runModalSession: t_ns_session];
			// (never empty here: what runs in between takes back what it has put there)
			(void)s_running_modal_sessions.Pop(t_ns_session);
			
			// Check if the session is still in the list of active sessions
			bool t_modal_session_open = false;
			for (uindex_t i = 0; i < s_modal_sessions.Size(); i++)
			{
				if (s_modal_sessions[i].session == t_ns_session)
				{
					t_modal_session_open = true;
					break;
				}
			}
			t_modal_closed = !t_modal_session_open;
		}

		t_event = nil;
	}
	else
	{
		// MW-2014-04-09: [[ Bug 10767 ]] Don't run in the modal panel runloop mode as this stops
		//   WebViews from working.    
		t_event = [NSApp nextEventMatchingMask: p_blocking ? NSEventMaskApplicationDefined : NSEventMaskAny
									 untilDate: [NSDate dateWithTimeIntervalSinceNow: p_duration]
										inMode: p_blocking ? NSEventTrackingRunLoopMode : NSDefaultRunLoopMode
									   dequeue: YES];
	}
    
	s_in_blocking_wait = false;

	// OXT-Beyond: what comes from now on breaks the next wait. Until that one
	// began OXTPlatformBreakWait did nothing, as this one was broken already: a
	// notification of another thread that came meanwhile, while the engine drew
	// the screen, say, did not wake it then.
	OXTMacPlatformWaitHasEnded();

	if (t_event != nil)
		[NSApp sendEvent: t_event];
	
	[t_pool release];
	
	return t_modal_closed || t_event != nil;
}

OXTPlatformAutoreleasePool::OXTPlatformAutoreleasePool(void)
	: m_pool([[NSAutoreleasePool alloc] init])
{
}

OXTPlatformAutoreleasePool::~OXTPlatformAutoreleasePool(void)
{
	[(NSAutoreleasePool *)m_pool release];
}

void OXTMacPlatformBeginModalSession(OXTMacPlatformWindow *p_window)
{
    // MW-2014-07-24: [[ Bug 12898 ]] The context of the click is changing, so make sure we sync
    //   mouse state - i.e. send a mouse release if in mouseDown and send a mouseLeave for the
    //   current mouse window.
	OXTMacPlatformSyncMouseBeforeDragging();
    
	OXTModalSession t_session;
	OXTMemoryClear(t_session);
	
	t_session.is_done = false;
	t_session.window = p_window;
	// IM-2015-01-30: [[ Bug 14140 ]] lock the window frame to prevent it from being centered on the screen.
	p_window->SetFrameLocked(true);

	t_session.session = [NSApp beginModalSessionForWindow: (NSWindow *)(p_window -> GetHandle())];
	OXTMust(s_modal_sessions.Push(t_session));

	p_window->SetFrameLocked(false);
}

void OXTMacPlatformEndModalSession(OXTMacPlatformWindow *p_window)
{
	uindex_t t_index;
	for(t_index = 0; t_index < s_modal_sessions.Size(); t_index++)
		if (s_modal_sessions[t_index].window == p_window)
			break;
	
	if (t_index == s_modal_sessions.Size())
		return;
	
	s_modal_sessions[t_index].is_done = true;
	
	/* Pop all modal sessions which are now complete. All those which are
	 * get pushed onto a list to be destroyed later. */
	while (s_modal_sessions.Size() > 0)
	{
		if (!s_modal_sessions[s_modal_sessions.Size() - 1].is_done)
			return;
		
		OXTModalSession t_session;
		if (!s_modal_sessions.Pop(t_session))
			return;
		
		[NSApp endModalSession: t_session.session];
	}
}

////////////////////////////////////////////////////////////////////////////////

typedef void (*OXTPlatformDeathGripFreeCallback)(void *);

@interface OXTPlatformDeathGrip: NSObject
{
	void *m_pointer;
	OXTPlatformDeathGripFreeCallback m_free;
}

- (id)initWithPointer: (void *)pointer freeWith: (OXTPlatformDeathGripFreeCallback)free;
- (void)dealloc;

@end

@implementation OXTPlatformDeathGrip

- (id)initWithPointer: (void *)pointer freeWith: (OXTPlatformDeathGripFreeCallback)free
{
	self = [super init];
	if (self == nil)
		return nil;
	
	m_pointer = pointer;
	m_free = free;

	return self;
}

- (void)dealloc
{
	m_free(m_pointer);
	[super dealloc];
}

@end

// When an event is dispatched to high-level it is possible for the main object
// to which it refers to be deleted. This can cause problems in the cocoa event
// handling chain. A deathgrip lasts for the scope of the current autorelease
// pool - so means such objects won't get completely destroyed until after event
// handling has completed.
void OXTPlatformWindowDeathGrip(OXTPlatformWindowRef p_window)
{
	// Retain the window.
	OXTPlatformRetainWindow(p_window);
	
	// Now push an autorelease object onto the stack that will release the object
	// after event dispatch.
	[[[OXTPlatformDeathGrip alloc] initWithPointer: p_window freeWith: (OXTPlatformDeathGripFreeCallback)OXTPlatformReleaseWindow] autorelease];
}

////////////////////////////////////////////////////////////////////////////////

// MW-2014-07-15: [[ Bug 12800 ]] Map a window number to a platform window - if there is one.
bool OXTPlatformGetWindowWithId(uint32_t p_id, OXTPlatformWindowRef& r_window)
{
    NSWindow *t_ns_window;
    t_ns_window = [NSApp windowWithWindowNumber: p_id];
    if (t_ns_window == nil)
        return false;
    
    id t_delegate;
    t_delegate = [t_ns_window delegate];
    if (t_delegate == nil)
        return false;
    
    if (![t_delegate isKindOfClass: [OXTWindowDelegate class]])
        return false;
    
    r_window = [(OXTWindowDelegate *)t_delegate platformWindow];
    
    return true;
}

uint32_t OXTPlatformGetEventTime(void)
{
	return [[NSApp currentEvent] timestamp] * 1000.0;
}

void OXTPlatformFlushEvents(OXTPlatformEventMask p_mask)
{
	NSUInteger t_ns_mask;
	t_ns_mask = 0;
	if ((p_mask & kOXTPlatformEventMouseDown) != 0)
		t_ns_mask |= NSEventMaskLeftMouseDown | NSEventMaskRightMouseDown | NSEventMaskOtherMouseDown;
	if ((p_mask & kOXTPlatformEventMouseUp) != 0)
		t_ns_mask |= NSEventMaskLeftMouseUp | NSEventMaskRightMouseUp | NSEventMaskOtherMouseUp;
	if ((p_mask & kOXTPlatformEventKeyDown) != 0)
		t_ns_mask |= NSEventMaskKeyDown;
	if ((p_mask & kOXTPlatformEventKeyUp) != 0)
		t_ns_mask |= NSEventMaskKeyUp;
	
	NSDate *t_distant_past = [NSDate distantPast];
	for(;;)
	{
		NSEvent *t_event;
		t_event = [NSApp nextEventMatchingMask: t_ns_mask
									untilDate: t_distant_past
									inMode: NSDefaultRunLoopMode
									dequeue: YES];
		if (t_event == nil)
			break;
	}
}

void OXTPlatformBeep(void)
{
    NSBeep();
}

////////////////////////////////////////////////////////////////////////////////


////////////////////////////////////////////////////////////////////////////////

void OXTMacPlatformSyncUpdateAfterDraw(NSInteger windowNumber)
{
	NSEvent *t_event;
	t_event = [NSEvent otherEventWithType:NSEventTypeApplicationDefined
								 location:NSMakePoint(0,0)
							modifierFlags:0
								timestamp:0
							 windowNumber:windowNumber
								  context:NULL
								  subtype:kOXTMacPlatformDrawSyncEvent
									data1:0
									data2:0];
	[NSApp postEvent:t_event atStart:YES];
}

bool OXTMacPlatformIsDrawSyncEvent(NSEvent *event)
{
	return [event type] == NSEventTypeApplicationDefined && [event subtype] == kOXTMacPlatformDrawSyncEvent;
}

////////////////////////////////////////////////////////////////////////////////
