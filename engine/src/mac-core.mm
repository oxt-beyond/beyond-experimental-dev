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

// Below: whether the system is set to Dark, read afresh
bool MCMacPlatformSystemStyleIsDark(void);

#include "graphics_util.h"
#include "pointer-settings.h"

#include "libscript/script.h"

#include <objc/objc-runtime.h>

////////////////////////////////////////////////////////////////////////////////

static NSLock *s_callback_lock = nil;

// MW-2014-08-14: [[ Bug 13016 ]] This holds the window that is currently being
//   moved by the windowserver.
static MCPlatformWindowRef s_moving_window = nil;

static NSWindow *s_pseudo_modal_for = nil;

////////////////////////////////////////////////////////////////////////////////

@implementation com_runrev_livecode_MCApplication

- (void)sendEvent:(NSEvent *)p_event
{
	if (!MCMacPlatformApplicationSendEvent(p_event))
	{
        [super sendEvent: p_event];
    }
}

@end

bool MCMacPlatformApplicationSendEvent(NSEvent *p_event)
{
    if ([p_event type] == NSApplicationDefined &&
        [p_event subtype] == kMCMacPlatformMouseSyncEvent)
	{
        MCMacPlatformHandleMouseSync();
		return true;
	}

    // [[ Bug 525 ]] Non-destructive re-entry check posted after native modals.
    if ([p_event type] == NSApplicationDefined &&
        [p_event subtype] == kMCMacPlatformMouseResyncEvent)
	{
        MCMacPlatformHandleMouseResync();
		return true;
	}

    if ([p_event type] == NSApplicationDefined &&
        [p_event subtype] == kMCMacPlatformDrawSyncEvent)
	{
		MCMacPlatformHandleDrawSync([p_event window]);
		return true;
	}

	// MW-2014-08-14: [[ Bug 13016 ]] Whilst the windowserver moves a window
	//   we intercept mouseDragged events so we can keep script informed.
	NSWindow *t_window;
	t_window = [p_event window];
	if (s_moving_window != nil &&
		t_window == ((MCMacPlatformWindow *)s_moving_window) -> GetHandle())
	{
		if ([p_event type] == NSLeftMouseDragged)
			MCMacPlatformWindowWindowMoved(t_window, s_moving_window);
		else if ([p_event type] == NSLeftMouseUp)
			MCMacPlatformApplicationWindowStoppedMoving(s_moving_window);
	}
	
	// No window hears from AppKit that a key has been let go while Command is down: a
	// view of ours does from here.
	if ([p_event type] == NSKeyUp && ([p_event modifierFlags] & NSCommandKeyMask) != 0)
	{
		NSResponder *t_view;
		t_view = [[NSApp keyWindow] firstResponder];
		if ([t_view isKindOfClass: [com_runrev_livecode_MCWindowView class]])
		{
			[t_view keyUp: p_event];
			return true;
		}
	}
	
	return false;
}

bool MCMacPlatformApplicationWindowIsMoving(MCPlatformWindowRef p_window)
{
    return p_window == s_moving_window;
}

void MCMacPlatformApplicationWindowStartedMoving(MCPlatformWindowRef p_window)
{
    if (s_moving_window != nil)
        MCMacPlatformApplicationWindowStoppedMoving(s_moving_window);
    
    MCPlatformRetainWindow(p_window);
    s_moving_window = p_window;
}

void MCMacPlatformApplicationWindowStoppedMoving(MCPlatformWindowRef p_window)
{
    if (s_moving_window == nil)
        return;
    
	// IM-2014-10-29: [[ Bug 13814 ]] Call windowMoveFinished to signal end of dragging,
	//   which is not reported to the delegate when the window doesn't actually move.
	[[((MCMacPlatformWindow*)s_moving_window)->GetHandle() delegate] windowMoveFinished];

    MCPlatformReleaseWindow(s_moving_window);
    s_moving_window = nil;
}

void MCMacPlatformApplicationBecomePseudoModalFor(NSWindow *p_window)
{
    // MERG-2016-03-04: ensure pseudo modals open above any calling modals
    [p_window setLevel: kCGPopUpMenuWindowLevel];
    s_pseudo_modal_for = p_window;
}

NSWindow *MCMacPlatformApplicationPseudoModalFor(void)
{
    // MERG-2016-03-04: ensure pseudo modals remain above any calling modals
    // If we need to check whether we're pseudo-modal, it means we're in a
    // situation where that window needs to be forced to the front
    if (s_pseudo_modal_for != nil)
        [s_pseudo_modal_for orderFrontRegardless];
    
    return s_pseudo_modal_for;
}

////////////////////////////////////////////////////////////////////////////////

@implementation com_runrev_livecode_MCPendingAppleEvent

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

@implementation com_runrev_livecode_MCApplicationDelegate

//////////

- (id)initWithArgc:(int)argc argv:(MCStringRef *)argv envp:(MCStringRef*)envp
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
	MCPlatformInitializeColorTransform();
	MCPlatformInitializeAbortKey();
    MCPlatformInitializeMenu();
}

- (void)finalizeModules
{
    MCPlatformFinalizeMenu();
	MCPlatformFinalizeAbortKey();
	MCPlatformFinalizeColorTransform();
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
    return [(MCApplicationDelegate*)[NSApp delegate] preDispatchAppleEvent: p_event withReply: p_reply];
}

- (OSErr)preDispatchAppleEvent: (const AppleEvent *)p_event withReply: (AppleEvent *)p_reply
{
    extern OSErr MCAppleEventHandlerDoAEAnswer(const AppleEvent *event, AppleEvent *reply, long refcon);
    extern OSErr MCAppleEventHandlerDoSpecial(const AppleEvent *event, AppleEvent *reply, long refcon);
    extern OSErr MCAppleEventHandlerDoOpenDoc(const AppleEvent *event, AppleEvent *reply, long refcon);
    
    if (!m_running)
    {
        MCPendingAppleEvent *t_event;
        t_event = [[MCPendingAppleEvent alloc] initWithEvent: p_event andReply: p_reply];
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
        return MCAppleEventHandlerDoAEAnswer(p_event, p_reply, 0);
    
    // SN-2014-10-13: [[ Bug 13644 ]] Break the wait loop after we handled the Apple Event
    OSErr t_err;
    t_err = MCAppleEventHandlerDoSpecial(p_event, p_reply, 0);
    if (t_err == errAEEventNotHandled)
    {
        if (aeclass == kCoreEventClass && aeid == kAEOpenDocuments)
            t_err = MCAppleEventHandlerDoOpenDoc(p_event, p_reply, 0);
    }
    
    if (t_err != errAEEventNotHandled)
        MCPlatformBreakWait();
    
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
    t_dummy_window = [[NSWindow alloc] initWithContentRect: NSZeroRect styleMask: NSBorderlessWindowMask backing:NSBackingStoreBuffered defer:YES];
    [t_dummy_window orderFront: nil];
    
	// Dispatch the startup callback.
	int t_error_code;
	MCAutoStringRef t_error_message;
	MCPlatformCallbackSendApplicationStartup(m_argc, m_argv, m_envp, t_error_code, &t_error_message);
	
	[t_pool release];
	
	// If the error code is non-zero, startup failed so quit.
	if (t_error_code != 0)
	{
		// If the error message is non-nil, report it in a suitable way.
		if (*t_error_message != nil)
        {
            MCAutoStringRefAsUTF8String t_utf8_message;
            t_utf8_message . Lock(*t_error_message);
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
        MCPendingAppleEvent *t_event;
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
		if (MCMacPlatformSystemStyleIsDark())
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
	// MCMacPlatformSyncBackdropIfRaised).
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
	MCMacPlatformSyncBackdropIfRaised();
}

- (void)syncBackdropIfRaised
{
	MCMacPlatformSyncBackdropIfRaised();
}

- (void)interfaceThemeChangedNotification:(NSNotification *)notification
{
	//-- tperry 11th October 2025
	// Update all window appearances when system theme changes
	extern void MCMacPlatformUpdateAllWindowAppearances(void);
	MCMacPlatformUpdateAllWindowAppearances();
	
	MCPlatformCallbackSendSystemAppearanceChanged();
}

- (void)runMainLoop
{
    for(;;)
    {
        bool t_continue;
    
        NSAutoreleasePool *t_pool;
        t_pool = [[NSAutoreleasePool alloc] init];
    
        MCPlatformCallbackSendApplicationRun(t_continue);
        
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
    
    if (MCMacPlatformApplicationPseudoModalFor() != nil)
        return NSTerminateCancel;
    
    // There is an NSApplicationTerminateReplyLater result code which will place
	// the runloop in a modal loop for exit dialogs. We'll try the simpler
	// option for now of just sending the callback and seeing what AppKit does
	// with the (eventual) event loop that will result...
	bool t_terminate;
	MCPlatformCallbackSendApplicationShutdownRequest(t_terminate);
	
	if (t_terminate)
		return NSTerminateNow;
	
	return NSTerminateCancel;
}

- (void)applicationWillTerminate:(NSNotification *)notification
{
	// Dispatch the shutdown callback.
	int t_exit_code;
	MCPlatformCallbackSendApplicationShutdown(t_exit_code);
	
	// Finalize everything
	[self finalizeModules];
	
	// Now exit the application with the appropriate code.
	exit(t_exit_code);
}

// Dock menu handling.
- (NSMenu *)applicationDockMenu:(NSApplication *)sender
{
	return MCMacPlatformGetIconMenu();
}

//////////

- (void)applicationWillHide:(NSNotification *)notification;
{
}

- (void)applicationDidHide:(NSNotification *)notification;
{
}

- (void)applicationWillUnhide:(NSNotification *)notification;
{
}

- (void)applicationDidUnhide:(NSNotification *)notification
{
}

//////////

- (void)applicationWillBecomeActive:(NSNotification *)notification
{
    // MW-2014-04-23: [[ Bug 12080 ]] Loop through all our windows and any MCPanels
    //   get set to not be floating. This is so that they sit behind the windows
    //   of other applications (like we did before).
    for(NSNumber *t_window_id in [[NSWindow windowNumbersWithOptions: 0] reverseObjectEnumerator])
    {
        NSWindow *t_window;
        t_window = [NSApp windowWithWindowNumber: [t_window_id longValue]];
        if (![t_window isKindOfClass: [com_runrev_livecode_MCPanel class]])
        {
            continue;
        }
        
        [t_window setFloatingPanel: YES];
    }
}

- (void)applicationDidBecomeActive:(NSNotification *)notification
{
	// With the backdrop showing, the app comes forward as a whole, as the
	// Dock and Command-Tab bring it (see MCPlatformRaiseWindowsWithBackdrop).
	MCPlatformRaiseWindowsWithBackdrop();

	MCPlatformCallbackSendApplicationResume();
}

- (void)applicationWillResignActive:(NSNotification *)notification
{
    // MW-2014-04-23: [[ Bug 12080 ]] Loop through all our windows and move any
    //   MCPanels to be above the top-most non-panel.
    NSInteger t_above_window_id;
    for(NSNumber *t_window_id in [[NSWindow windowNumbersWithOptions: 0] reverseObjectEnumerator])
    {
        NSWindow *t_window;
        t_window = [NSApp windowWithWindowNumber: [t_window_id longValue]];
        if (![t_window isKindOfClass: [com_runrev_livecode_MCPanel class]])
        {
            t_above_window_id = [t_window_id longValue];
            continue;
        }
        
        [t_window setFloatingPanel: NO];
        [t_window orderWindow: NSWindowAbove relativeTo: t_above_window_id];
        t_above_window_id = [t_window_id longValue];
    }
}

- (void)applicationDidResignActive:(NSNotification *)notification
{
	MCPlatformCallbackSendApplicationSuspend();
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
	MCMacPlatformHandleScreensChanged();
	
	// Dispatch the notification.
	MCPlatformCallbackSendScreenParametersChanged();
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

void MCPlatformGetSystemProperty(MCPlatformSystemProperty p_property, MCPlatformPropertyType p_type, void *r_value)
{
	switch(p_property)
	{
		case kMCPlatformSystemPropertyDoubleClickInterval:
            // Get the double-click interval, in milliseconds
            *(uint16_t *)r_value = uint16_t([NSEvent doubleClickInterval] * 1000.0);
			break;
			
		case kMCPlatformSystemPropertyCaretBlinkInterval:
        {
            // Query the user's settings for the cursor blink rate
            NSInteger t_rate_ms = [[NSUserDefaults standardUserDefaults] integerForKey:@"NSTextInsertionPointBlinkPeriod"];
            
            // If the query failed, use the standard value (this seems to be
            // 567ms on OSX, not that this is documented anywhere).
            if (t_rate_ms == 0)
                t_rate_ms = 567;
            
            *(uint16_t *)r_value = uint16_t(t_rate_ms);
			break;
        }
			
		case kMCPlatformSystemPropertyHiliteColor:
		{
            NSColor *t_color;
            t_color = [[NSColor selectedTextBackgroundColor] colorUsingColorSpaceName: NSCalibratedRGBColorSpace];
			((MCColor *)r_value) -> red = [t_color redComponent] * 65535;
			((MCColor *)r_value) -> green = [t_color greenComponent] * 65535;
			((MCColor *)r_value) -> blue = [t_color blueComponent] * 65535;
		}
		break;
			
		case kMCPlatformSystemPropertyAccentColor:
		{
			//-- tperry 18th October 2025
			// Get the actual system accent color from NSColor
			if (@available(macOS 10.14, *))
			{
				NSColor *t_accent = [NSColor controlAccentColor];
				// Convert to RGB color space
				NSColor *t_rgb = [t_accent colorUsingColorSpace:[NSColorSpace sRGBColorSpace]];
				if (t_rgb != nil)
				{
					((MCColor *)r_value) -> red = [t_rgb redComponent] * 65535;
					((MCColor *)r_value) -> green = [t_rgb greenComponent] * 65535;
					((MCColor *)r_value) -> blue = [t_rgb blueComponent] * 65535;
				}
				else
				{
					// Fallback to blue if conversion fails
					((MCColor *)r_value) -> red = 0x0000;
					((MCColor *)r_value) -> green = 0x0000;
					((MCColor *)r_value) -> blue = 0x8080;
				}
			}
			else
			{
				// Pre-Mojave: always blue
				((MCColor *)r_value) -> red = 0x0000;
				((MCColor *)r_value) -> green = 0x0000;
				((MCColor *)r_value) -> blue = 0x8080;
			}
		}
			break;
			
		case kMCPlatformSystemPropertyMaximumCursorSize:
			*(int32_t *)r_value = 256;
			break;
		
		case kMCPlatformSystemPropertyCursorImageSupport:
			*(MCPlatformCursorImageSupport *)r_value = kMCPlatformCursorImageSupportAlpha; 
			break;
			
        case kMCPlatformSystemPropertyVolume:
            MCMacPlatformGetGlobalVolume(*(double *)r_value);
            break;
		
		case kMCPlatformSystemPropertySystemAppearance:
		{
			// OXT-Beyond: all 32 bits, as the caller asks for an Int32 (an
			// MCSystemAppearance, desktop-dc.cpp) and Windows writes one.
			// With 16 the other 16 were whatever the caller's stack held,
			// so the systemAppearance could come back empty, and the
			// Tools palette's modern look took its light colours in the
			// dark appearance (CI's IDE tour on Apple silicon)
			// (light while a page is printed: MCPlatformForceLightAppearance)
			if (MCPlatformLightAppearanceIsForced() || !MCMacPlatformSystemStyleIsDark())
			{
				*(int32_t *)r_value = kMCPlatformSystemAppearanceLight;
			}
			else
			{
				*(int32_t *)r_value = kMCPlatformSystemAppearanceDark;
			}
		}
			break;
		default:
			assert(false);
			break;
	}
}

void MCPlatformSetSystemProperty(MCPlatformSystemProperty p_property, MCPlatformPropertyType p_type, void *p_value)
{
    switch(p_property)
    {
        case kMCPlatformSystemPropertyVolume:
            MCMacPlatformSetGlobalVolume(*(double *)p_value);
            break;
        
        default:
            assert(false);
            break;
    }
}

// OXT-Beyond: true while a page is printed (MCPrinter::DoPrint)
static bool s_light_appearance_forced = false;

//-- tperry 11th October 2025
// Helper function to check if system is in dark mode
// tperry 7-12-2025 -- Fixed to use effectiveAppearance instead of NSUserDefaults
// NSUserDefaults is cached and doesn't update when appearance changes at runtime
static bool MCMacPlatformAppAppearanceIsDark(void)
{
	if (@available(macOS 10.14, *))
	{
		NSAppearance *t_appearance = [NSApp effectiveAppearance];
		NSString *t_name = [t_appearance bestMatchFromAppearancesWithNames:@[NSAppearanceNameAqua, NSAppearanceNameDarkAqua]];
		return [t_name isEqualToString:NSAppearanceNameDarkAqua];
	}
	
	// Fallback for older macOS versions
	return MCMacPlatformSystemStyleIsDark();
}

// OXT-Beyond: a page that is printed is drawn in the light appearance. All
// that asks whether the appearance is dark is told it is not, and the system's
// colours are resolved in the light one (MCPlatformGetControlThemePropColor,
// mac-theme.mm). Before, each part of a card that was drawn light on a page
// said so itself: the card and the bezels of buttons did, words and fields
// did not, so that a page printed in the dark appearance had the dark one's
// white words on its white card
bool MCPlatformForceLightAppearance(bool p_force)
{
	bool t_was_forced = s_light_appearance_forced;
	s_light_appearance_forced = p_force;
	return t_was_forced;
}

bool MCPlatformLightAppearanceIsForced(void)
{
	return s_light_appearance_forced && MCMacPlatformAppAppearanceIsDark();
}

bool MCPlatformGetSystemAppearanceIsDark(void)
{
	return !s_light_appearance_forced && MCMacPlatformAppAppearanceIsDark();
}

// OXT-Beyond: whether the system is set to Dark (System Settings >
// Appearance), read afresh each time. NSUserDefaults keeps the global
// domain's AppleInterfaceStyle in a cache that cfprefsd updates some time
// after the switch, so when AppleInterfaceThemeChangedNotification arrived
// the cache could still hold the old style: the windows and NSApp were set
// to the appearance being left, NSApp's effectiveAppearance (pinned by
// that) and the systemAppearance stayed on it, and the next switch
// seemed to do nothing (bwmilby, openxtalk.org p=25665, p=25668). The
// argument domain (a launch with -AppleInterfaceStyle Dark) still wins, as
// it did through NSUserDefaults.
bool MCMacPlatformSystemStyleIsDark(void)
{
	NSString *t_style = nil;
	NSDictionary *t_arguments = [[NSUserDefaults standardUserDefaults] volatileDomainForName: NSArgumentDomain];
	id t_argument = [t_arguments objectForKey: @"AppleInterfaceStyle"];
	if ([t_argument isKindOfClass: [NSString class]])
		t_style = t_argument;
	CFPropertyListRef t_value = NULL;
	if (t_style == nil)
	{
		CFPreferencesAppSynchronize(kCFPreferencesAnyApplication);
		t_value = CFPreferencesCopyAppValue(CFSTR("AppleInterfaceStyle"), kCFPreferencesAnyApplication);
		if (t_value != NULL && CFGetTypeID(t_value) == CFStringGetTypeID())
			t_style = (NSString *)t_value;
	}
	bool t_dark = (t_style != nil && [t_style isEqualToString: @"Dark"]);
	if (t_value != NULL)
		CFRelease(t_value);
	return t_dark;
}

////////////////////////////////////////////////////////////////////////////////

static CFRunLoopObserverRef s_observer = nil;
static bool s_in_blocking_wait = false;
static bool s_wait_broken = false;

struct MCModalSession
{
	NSModalSession session;
	MCMacPlatformWindow *window;
	bool is_done;
};

static MCAutoArray<MCModalSession> s_modal_sessions;
static MCAutoArray<NSModalSession> s_running_modal_sessions;

struct MCCallback
{
	void (*method)(void *);
	void *context;
};

static MCCallback *s_callbacks = nil;
static uindex_t s_callback_count;

static MCPlatformPreWaitForEventCallback s_pre_waitforevent_callback = nullptr;
static MCPlatformPostWaitForEventCallback s_post_waitforevent_callback = nullptr;

void MCPlatformSetWaitForEventCallbacks(MCPlatformPreWaitForEventCallback p_pre, MCPlatformPostWaitForEventCallback p_post)
{
    s_pre_waitforevent_callback = p_pre;
    s_post_waitforevent_callback = p_post;
}

void MCPlatformBringProgramToFront(void)
{
	ProcessSerialNumber t_psn = { 0, kCurrentProcess };
	SetFrontProcess(&t_psn);
}

void MCPlatformBreakWait(void)
{
    [s_callback_lock lock];
	if (s_wait_broken)
    {
        [s_callback_lock unlock];
        return;
    }
    s_wait_broken = true;
	[s_callback_lock unlock];
    
	NSAutoreleasePool *t_pool;
	t_pool = [[NSAutoreleasePool alloc] init];
	
	NSEvent *t_event;
	t_event = [NSEvent otherEventWithType:NSApplicationDefined
								 location:NSMakePoint(0, 0)
							modifierFlags:0
								timestamp:0
							 windowNumber:0
								  context:NULL
								  subtype:kMCMacPlatformBreakEvent
									data1:0
									data2:0];
	
	[NSApp postEvent: t_event
			 atStart: YES];
	
	[t_pool release];
}

void MCMacPlatformWaitEventObserverCallback(CFRunLoopObserverRef observer, CFRunLoopActivity activity, void *info)
{
 	if (s_in_blocking_wait)
		MCPlatformBreakWait();
}

static uindex_t s_event_checking_disabled = 0;

void MCMacPlatformEnableEventChecking(void)
{
	s_event_checking_disabled -= 1;
}

void MCMacPlatformDisableEventChecking(void)
{
	s_event_checking_disabled += 1;
}

bool MCMacPlatformIsEventCheckingEnabled(void)
{
	return s_event_checking_disabled == 0;
}

bool MCPlatformWaitForEvent(double p_duration, bool p_blocking)
{
	if (!MCMacPlatformIsEventCheckingEnabled())
		return false;
	
    if (s_pre_waitforevent_callback != nullptr)
    {
        if (!s_pre_waitforevent_callback(p_duration, p_blocking))
        {
            return false;
        }
    }
    else
    {
        // Make sure we have our observer and install it. This is used when we are
        // blocking and should break the event loop whenever a new event is added
        // to the queue.
        if (s_observer == nil)
        {
            s_observer = CFRunLoopObserverCreate(kCFAllocatorDefault, kCFRunLoopAfterWaiting, true, 0, MCMacPlatformWaitEventObserverCallback, NULL);
            CFRunLoopAddObserver([[NSRunLoop currentRunLoop] getCFRunLoop], s_observer, (CFStringRef)NSEventTrackingRunLoopMode);
        }
    }
    
	// Handle all the pending callbacks.
    MCCallback *t_callbacks;
    uindex_t t_callback_count;
    [s_callback_lock lock];
	s_wait_broken = false;
    t_callbacks = s_callbacks;
    t_callback_count = s_callback_count;
    s_callbacks = nil;
    s_callback_count = 0;
    [s_callback_lock unlock];
    
	for(uindex_t i = 0; i < t_callback_count; i++)
		t_callbacks[i] . method(t_callbacks[i] . context);
	MCMemoryDeleteArray(t_callbacks);
	t_callbacks = nil;
	t_callback_count = 0;
	
	s_in_blocking_wait = true;
	
	// Track whether a modal session was closed or not
	bool t_modal_closed = false;
	
	// Check if there is a runnable modal session, this will be the most recently created
	//     session if it is not already being run.
	bool t_run_modal = false;
	if (s_modal_sessions.Size() > 0)
	{
		t_run_modal = true;
		MCModalSession t_session = s_modal_sessions[s_modal_sessions.Size() - 1];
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
		t_event = [NSApp nextEventMatchingMask: p_blocking ? NSApplicationDefinedMask : NSAnyEventMask
									 untilDate: [NSDate dateWithTimeIntervalSinceNow: p_duration]
										inMode: p_blocking ? NSEventTrackingRunLoopMode : NSDefaultRunLoopMode
									   dequeue: NO];
		
		// Fetch the most deeply-nested modal session to run
		MCModalSession t_session = s_modal_sessions[s_modal_sessions.Size() - 1];

		// Run the modal session, if it has been created yet (it might not if this
		// wait was triggered by reacting to an event caused as part of creating
		// the modal session, e.g. when losing window focus).
		NSModalSession t_ns_session;
		t_ns_session = t_session.session;
		
		if (t_ns_session != nil)
		{
			s_running_modal_sessions.Push(t_ns_session);
			[NSApp runModalSession: t_ns_session];
			/* UNCHECKED */ s_running_modal_sessions.Pop(t_ns_session);
			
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
		t_event = [NSApp nextEventMatchingMask: p_blocking ? NSApplicationDefinedMask : NSAnyEventMask
									 untilDate: [NSDate dateWithTimeIntervalSinceNow: p_duration]
										inMode: p_blocking ? NSEventTrackingRunLoopMode : NSDefaultRunLoopMode
									   dequeue: YES];
	}
    
	s_in_blocking_wait = false;

	// OXT-Beyond: what comes from now on breaks the next wait. Until that one
	// began MCPlatformBreakWait did nothing, as this one was broken already: a
	// notification of another thread that came meanwhile, while the engine drew
	// the screen, say, did not wake it then.
	[s_callback_lock lock];
	s_wait_broken = false;
	[s_callback_lock unlock];

	if (t_event != nil)
		[NSApp sendEvent: t_event];
	
	[t_pool release];
	
    if (s_post_waitforevent_callback != nullptr)
    {
        return s_post_waitforevent_callback(t_event != nullptr);
    }
    
	return t_modal_closed || t_event != nil;
}

void MCMacPlatformBeginModalSession(MCMacPlatformWindow *p_window)
{
    // MW-2014-07-24: [[ Bug 12898 ]] The context of the click is changing, so make sure we sync
    //   mouse state - i.e. send a mouse release if in mouseDown and send a mouseLeave for the
    //   current mouse window.
	MCMacPlatformSyncMouseBeforeDragging();
    
	MCModalSession t_session;
	MCMemoryClear(t_session);
	
	t_session.is_done = false;
	t_session.window = p_window;
	// IM-2015-01-30: [[ Bug 14140 ]] lock the window frame to prevent it from being centered on the screen.
	p_window->SetFrameLocked(true);

	t_session.session = [NSApp beginModalSessionForWindow: (NSWindow *)(p_window -> GetHandle())];
	/* UNCHECKED */ s_modal_sessions.Push(t_session);

	p_window->SetFrameLocked(false);
}

void MCMacPlatformEndModalSession(MCMacPlatformWindow *p_window)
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
		
		MCModalSession t_session;
		/* UNCHECKED */ s_modal_sessions.Pop(t_session);
		
		[NSApp endModalSession: t_session.session];
	}
}

void MCMacPlatformScheduleCallback(void (*p_callback)(void *), void *p_context)
{
    [s_callback_lock lock];
	/* UNCHECKED */ MCMemoryResizeArray(s_callback_count + 1, s_callbacks, s_callback_count);
	s_callbacks[s_callback_count - 1] . method = p_callback;
	s_callbacks[s_callback_count - 1] . context = p_context;
    [s_callback_lock unlock];
    
    MCPlatformBreakWait();
}

////////////////////////////////////////////////////////////////////////////////

typedef void (*MCPlatformDeathGripFreeCallback)(void *);

@interface com_runrev_livecode_MCPlatformDeathGrip: NSObject
{
	void *m_pointer;
	MCPlatformDeathGripFreeCallback m_free;
}

- (id)initWithPointer: (void *)pointer freeWith: (MCPlatformDeathGripFreeCallback)free;
- (void)dealloc;

@end

@implementation com_runrev_livecode_MCPlatformDeathGrip

- (id)initWithPointer: (void *)pointer freeWith: (MCPlatformDeathGripFreeCallback)free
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
void MCPlatformWindowDeathGrip(MCPlatformWindowRef p_window)
{
	// Retain the window.
	MCPlatformRetainWindow(p_window);
	
	// Now push an autorelease object onto the stack that will release the object
	// after event dispatch.
	[[[com_runrev_livecode_MCPlatformDeathGrip alloc] initWithPointer: p_window freeWith: (MCPlatformDeathGripFreeCallback)MCPlatformReleaseWindow] autorelease];
}

////////////////////////////////////////////////////////////////////////////////

// MW-2014-07-15: [[ Bug 12800 ]] Map a window number to a platform window - if there is one.
bool MCPlatformGetWindowWithId(uint32_t p_id, MCPlatformWindowRef& r_window)
{
    NSWindow *t_ns_window;
    t_ns_window = [NSApp windowWithWindowNumber: p_id];
    if (t_ns_window == nil)
        return false;
    
    id t_delegate;
    t_delegate = [t_ns_window delegate];
    if (t_delegate == nil)
        return false;
    
    if (![t_delegate isKindOfClass: [MCWindowDelegate class]])
        return false;
    
    r_window = [(MCWindowDelegate *)t_delegate platformWindow];
    
    return true;
}

uint32_t MCPlatformGetEventTime(void)
{
	return [[NSApp currentEvent] timestamp] * 1000.0;
}

void MCPlatformFlushEvents(MCPlatformEventMask p_mask)
{
	NSUInteger t_ns_mask;
	t_ns_mask = 0;
	if ((p_mask & kMCPlatformEventMouseDown) != 0)
		t_ns_mask |= NSLeftMouseDownMask | NSRightMouseDownMask | NSOtherMouseDownMask;
	if ((p_mask & kMCPlatformEventMouseUp) != 0)
		t_ns_mask |= NSLeftMouseUpMask | NSRightMouseUpMask | NSOtherMouseUpMask;
	if ((p_mask & kMCPlatformEventKeyDown) != 0)
		t_ns_mask |= NSKeyDownMask;
	if ((p_mask & kMCPlatformEventKeyUp) != 0)
		t_ns_mask |= NSKeyUpMask;
	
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

void MCPlatformBeep(void)
{
    NSBeep();
}

////////////////////////////////////////////////////////////////////////////////


////////////////////////////////////////////////////////////////////////////////

void MCMacPlatformSyncUpdateAfterDraw(NSInteger windowNumber)
{
	NSEvent *t_event;
	t_event = [NSEvent otherEventWithType:NSApplicationDefined
								 location:NSMakePoint(0,0)
							modifierFlags:0
								timestamp:0
							 windowNumber:windowNumber
								  context:NULL
								  subtype:kMCMacPlatformDrawSyncEvent
									data1:0
									data2:0];
	[NSApp postEvent:t_event atStart:YES];
}

bool MCMacPlatformIsDrawSyncEvent(NSEvent *event)
{
	return [event type] == NSApplicationDefined && [event subtype] == kMCMacPlatformDrawSyncEvent;
}

////////////////////////////////////////////////////////////////////////////////

void MCMacPlatformShowMessageDialog(MCStringRef p_title,
                                    MCStringRef p_message)
{
    NSAlert *t_alert = [[NSAlert alloc] init];
    [t_alert addButtonWithTitle:@"OK"];
    [t_alert setMessageText: MCStringConvertToAutoreleasedNSString(p_title)];
    [t_alert setInformativeText: MCStringConvertToAutoreleasedNSString(p_message)];
    [t_alert setAlertStyle:NSInformationalAlertStyle];
    [t_alert runModal];
    [t_alert release];

    // [[ Bug 525 ]] Resync the mouse window after the modal alert closes.
    MCMacPlatformSyncMouseAfterModal();
}

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: "move file <path> to trash" and "show <path> in finder", for
// MCMacDesktop's MoveToTrash and RevealInFileManager (dskmac.cpp). From
// HyperXTalk (Emily-Elizabeth Howard, #538 and #539): the Finder's own Move
// to Trash, which can be put back from the Trash, and its reveal, which
// opens the folder that holds the file with the file selected

bool MCMacPlatformMoveToTrash(MCStringRef p_path)
{
    NSAutoreleasePool *t_pool = [[NSAutoreleasePool alloc] init];
    NSURL *t_url = [NSURL fileURLWithPath: MCStringConvertToAutoreleasedNSString(p_path)];
    NSError *t_error = nil;
    bool t_moved = t_url != nil &&
        [[NSFileManager defaultManager] trashItemAtURL: t_url resultingItemURL: nil error: &t_error];
    [t_pool release];
    return t_moved;
}

bool MCMacPlatformRevealInFinder(MCStringRef p_path)
{
    NSAutoreleasePool *t_pool = [[NSAutoreleasePool alloc] init];
    NSURL *t_url = [NSURL fileURLWithPath: MCStringConvertToAutoreleasedNSString(p_path)];
    bool t_shown = false;
    if (t_url != nil)
    {
        [[NSWorkspace sharedWorkspace] activateFileViewerSelectingURLs: [NSArray arrayWithObject: t_url]];
        t_shown = true;
    }
    [t_pool release];
    return t_shown;
}

////////////////////////////////////////////////////////////////////////////////

static void display_reconfiguration_callback(CGDirectDisplayID display, CGDisplayChangeSummaryFlags flags, void *userInfo)
{
	MCMacPlatformHandleScreensChanged();
}

////////////////////////////////////////////////////////////////////////////////

int platform_main(int argc, char *argv[], char *envp[])
{
	extern bool MCS_mac_elevation_bootstrap_main(int argc, char* argv[]);
	if (argc == 2 && strcmp(argv[1], "-elevated-slave") == 0)
		if (!MCS_mac_elevation_bootstrap_main(argc, argv))
			return -1;
	
	NSAutoreleasePool *t_pool;
	t_pool = [[NSAutoreleasePool alloc] init];
	
    s_callback_lock = [[NSLock alloc] init];
    
	// Create the normal NSApplication object.
	NSApplication *t_application;
	t_application = [com_runrev_livecode_MCApplication sharedApplication];
	
	// Register for reconfigurations.
	CGDisplayRegisterReconfigurationCallback(display_reconfiguration_callback, nil);
    
	if (!MCInitialize() ||
        !MCSInitialize() ||
	    !MCScriptInitialize())
		exit(-1);
    
	// On OSX, argv and envp are encoded as UTF8
	MCStringRef *t_new_argv;
	/* UNCHECKED */ MCMemoryNewArray(argc, t_new_argv);
	
	for (int i = 0; i < argc; i++)
	{
		/* UNCHECKED */ MCStringCreateWithBytes((const byte_t *)argv[i], strlen(argv[i]), kMCStringEncodingUTF8, false, t_new_argv[i]);
	}
	
	MCStringRef *t_new_envp;
	/* UNCHECKED */ MCMemoryNewArray(1, t_new_envp);
	
	int i = 0;
	uindex_t t_envp_count = 0;
	
	while (envp[i] != NULL)
	{
		t_envp_count++;
		uindex_t t_count = i;
		/* UNCHECKED */ MCMemoryResizeArray(i + 1, t_new_envp, t_count);
		/* UNCHECKED */ MCStringCreateWithBytes((const byte_t *)envp[i], strlen(envp[i]), kMCStringEncodingUTF8, false, t_new_envp[i]);
		i++;
	}
	
	/* UNCHECKED */ MCMemoryResizeArray(i + 1, t_new_envp, t_envp_count);
	t_new_envp[i] = nil;
	
	// Setup our delegate
	com_runrev_livecode_MCApplicationDelegate *t_delegate;
	t_delegate = [[com_runrev_livecode_MCApplicationDelegate alloc] initWithArgc: argc argv: t_new_argv envp: t_new_envp];
	
	// Assign our delegate
	[t_application setDelegate: t_delegate];
	
	// Run the application - this never returns!
	[t_application run];    
	
	for (i = 0; i < argc; i++)
		MCValueRelease(t_new_argv[i]);
	for (i = 0; i < t_envp_count; i++)
		MCValueRelease(t_new_envp[i]);    
	
	MCMemoryDeleteArray(t_new_argv);
	MCMemoryDeleteArray(t_new_envp);
	
	// Drain the autorelease pool.
	[t_pool release];
	
    MCScriptFinalize();
	MCFinalize();
	
	return 0;
}

////////////////////////////////////////////////////////////////////////////////

// MM-2014-07-31: [[ ThreadedRendering ]] Helper functions used to create an auto-release pool for each new thread.
void *MCMacPlatfromCreateAutoReleasePool()
{
    NSAutoreleasePool *t_pool;
    t_pool = [[NSAutoreleasePool alloc] init];
    return (void *) t_pool;
}

void MCMacPlatformReleaseAutoReleasePool(void *p_pool)
{
    NSAutoreleasePool *t_pool;
    t_pool = (NSAutoreleasePool *) p_pool;
    [t_pool release];
}
////////////////////////////////////////////////////////////////////////////////
