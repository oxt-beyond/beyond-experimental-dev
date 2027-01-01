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

#include <Cocoa/Cocoa.h>
#include <CoreVideo/CVDisplayLink.h>

#include <unistd.h>

#include "globdefs.h"
#include "parsedef.h"
#include "globals.h"
#include "desktop-dc.h"

#include "imagebitmap.h"

#include "platform.h"
#include "platform-internal.h"

#include "mac-internal.h"

#include "graphics_util.h"

////////////////////////////////////////////////////////////////////////////////

extern bool OXTOSXCreateCGContextForBitmap(OXTImageBitmap *p_bitmap, CGContextRef &r_context);

////////////////////////////////////////////////////////////////////////////////

// What Carbon calls kVK_Escape
static const unsigned short kEscapeKey = 0x35;

static float menu_screen_height(void)
{
	NSArray *t_screens;
	t_screens = [NSScreen screens];
	
	NSScreen *t_screen;
	for(uint32_t i = 0; i < [t_screens count]; i++)
	{
		t_screen = (NSScreen *)[t_screens objectAtIndex: i];
		if (NSPointInRect(NSZeroPoint, [t_screen frame]))
			break;
	}
	
	return NSMaxY([t_screen frame]);
}

static CGRect carbon_rect_from_mcrect(OXTRectangle p_rect)
{
	return CGRectMake(p_rect.x, p_rect.y, p_rect.width, p_rect.height);
}

static OXTRectangle mcrect_from_cocoa(NSRect p_rect)
{
	return OXTRectangleMake(p_rect.origin.x, menu_screen_height() - (p_rect.origin.y + p_rect.size.height),
						   p_rect.size.width, p_rect.size.height);
}

// The window over all the screens in which the user draws the area
@interface OXTSnapshotWindow : NSWindow
{
	NSBox *m_region;

	// Where the button went down, and where the mouse is now (on the screen, from its bottom)
	NSPoint m_start;
	NSPoint m_end;

	bool m_pressed;
	bool m_done;
	bool m_cancelled;
}

- (id)init;
- (void)dealloc;

- (bool)isDone;
- (bool)isCancelled;
// (without its last row and column: a click is an area without a size)
- (NSRect)area;

- (void)finish;
- (void)cancel;

- (void)mouseDown: (NSEvent *)event;
- (void)mouseUp: (NSEvent *)event;
- (void)mouseDragged: (NSEvent *)event;
@end

@implementation OXTSnapshotWindow

- (id)init
{
	// Compute the desktop bounds.
	NSRect t_bounds;
	t_bounds = NSZeroRect;
	NSArray *t_screens;
	t_screens = [NSScreen screens];
	for(uint32_t i = 0; i < [t_screens count]; i++)
	{
		NSScreen *t_screen;
		t_screen = (NSScreen *)[t_screens objectAtIndex: i];
		t_bounds = NSUnionRect(t_bounds, [t_screen frame]);
	}
	
	// Initialize the window.
	self = [super initWithContentRect: t_bounds styleMask: NSWindowStyleMaskBorderless backing: NSBackingStoreBuffered defer: NO];
	
	// Make sure the window is not opaque to events, and renders everything
	// at 50% transparency.
	[self setOpaque: NO];
	[self setAlphaValue: 0.5];
	[self setBackgroundColor: [NSColor clearColor]];
	[self setLevel: NSScreenSaverWindowLevel];
	[self setIgnoresMouseEvents: NO];
	
	// Setup the region used to display the selected area.
	m_region = [[NSBox alloc] initWithFrame: NSZeroRect];
	[m_region setTitlePosition: NSNoTitle];
	[m_region setBorderType: NSLineBorder];
	[m_region setBoxType: NSBoxCustom];
	[m_region setBorderWidth: 1];
	[m_region setBorderColor: [NSColor whiteColor]];
	[m_region setFillColor: [NSColor grayColor]];
	[[self contentView] addSubview: m_region];
	
	// Remember to return the window.
	return self;
}

- (void)dealloc
{
	[m_region release];
	[super dealloc];
}

- (bool)isDone
{
	return m_done;
}

- (bool)isCancelled
{
	return m_cancelled;
}

- (NSRect)area
{
	return NSMakeRect(OXTMin(m_start . x, m_end . x), OXTMin(m_start . y, m_end . y),
					  fabs(m_end . x - m_start . x), fabs(m_end . y - m_start . y));
}

- (void)finish
{
	m_done = true;

	// Remove the region from display and force an update to ensure in QD mode, we don't get
	// partial grayness over the selected area.
	[m_region setHidden: YES];
	[[self contentView] setNeedsDisplayInRect: [m_region frame]];
	[self displayIfNeeded];

	// MW-2014-03-11: [[ Bug 11654 ]] Make sure we force the wait to finish.
	OXTPlatformBreakWait();
}

- (void)cancel
{
	m_cancelled = true;
	[self finish];
}

- (void)mouseDown: (NSEvent *)event
{
	// Start the snapshot region.
	m_start = [self convertPointToScreen: [event locationInWindow]];
	m_end = m_start;
	m_pressed = true;
}

- (void)mouseUp: (NSEvent *)event
{
	// (one that was down before the window came belongs to a stack)
	if (!m_pressed)
		return;

	// Finish the snapshot region.
	m_end = [self convertPointToScreen: [event locationInWindow]];
	[self finish];
}

- (void)mouseDragged: (NSEvent *)event
{
	if (!m_pressed)
		return;

	// Update the snapshot end point
	m_end = [self convertPointToScreen: [event locationInWindow]];

	// Get the old and new frames.
	NSRect t_old_frame, t_new_frame;
	t_old_frame = [m_region frame];
	t_new_frame = [self convertRectFromScreen: [self area]];

	// Update the frames
	[m_region setFrame: t_new_frame];
	[m_region setNeedsDisplay: YES];

	// Make sure the contentview is redrawn in the appropriate places.
	[[self contentView] setNeedsDisplayInRect: t_old_frame];
	[[self contentView] setNeedsDisplayInRect: t_new_frame];
}

@end

////////////////////////////////////////////////////////////////////////////////

static void OXTMacPlatformCGImageToOXTImageBitmap(CGImageRef p_image, OXTPoint p_size, OXTImageBitmap*& r_bitmap)
{
	if (p_image != nil)
	{
		uint32_t t_width, t_height;
		uint32_t t_image_width, t_image_height;
		t_image_width = CGImageGetWidth(p_image);
		t_image_height = CGImageGetHeight(p_image);
		t_width = p_size . x;
		t_height = p_size . y;
		
		OXTGFloat t_hscale, t_vscale;
		t_hscale = (OXTGFloat)t_width / (OXTGFloat)t_image_width;
		t_vscale = (OXTGFloat)t_height / (OXTGFloat)t_image_height;
		
		// (without memory for it there is no picture)
		r_bitmap = nil;
		
		OXTImageBitmap *t_bitmap;
		if (!OXTImageBitmapCreate(t_width, t_height, t_bitmap))
			return;
		
		OXTImageBitmapClear(t_bitmap);
		
		CGContextRef t_context;
		if (!OXTOSXCreateCGContextForBitmap(t_bitmap, t_context))
		{
			OXTImageFreeBitmap(t_bitmap);
			return;
		}
		
		// Draw the image scaled down onto the bitmap
		CGContextScaleCTM(t_context, t_hscale, t_vscale);
		CGContextDrawImage(t_context, CGRectMake(0, 0, t_image_width, t_image_height), p_image);
		
		CGContextRelease(t_context);

		r_bitmap = t_bitmap;
	}
	else
		r_bitmap = nil;
}

//////////

// MW-2014-06-11: [[ Bug 12436 ]] This code uses a displaylink to wait for screen update.

static bool s_display_link_fired;

static CVReturn MyDisplayLinkCallback(CVDisplayLinkRef displayLink, const CVTimeStamp* now, const CVTimeStamp* outputTime, CVOptionFlags flagsIn, CVOptionFlags* flagsOut, void* displayLinkContext)
{
    s_display_link_fired = true;
    OXTPlatformBreakWait();
    return kCVReturnSuccess;
}

static void wait_for_refresh(void)
{
    CVDisplayLinkRef t_link;
    // Create a display link capable of being used with all active displays
    CVDisplayLinkCreateWithActiveCGDisplays(&t_link);
    // Set the renderer output callback function
    CVDisplayLinkSetOutputCallback(t_link, &MyDisplayLinkCallback, nil);
    
    CVDisplayLinkStart(t_link);
    
    // We wait for two display link firings as the first will likely be before the
    // screen is updated, and the second will be after. i.e. The screen buffer is
    // up to date at some point between the two firings.
    
    s_display_link_fired = false;
    
    while(!s_display_link_fired)
		OXTPlatformWaitForEvent(60.0, true);
    
    s_display_link_fired = false;
    
    while(!s_display_link_fired)
		OXTPlatformWaitForEvent(60.0, true);
    
    CVDisplayLinkStop(t_link);
    
    CVDisplayLinkRelease(t_link);
}

//////////

// macOS leaves it to the user whether a program sees what others show. Without their leave
// CGWindowListCreateImage gives the windows of this program, the menu bar and the desktop, which is
// gray since macOS 27. The first time that it is called for the screen macOS asks the user, even if
// nothing but windows of this program is there

// Whether an area of the screen has only windows of this program in it, as far as these windows
// of the screen tell, from that one on. (They are in order, from the one in front)
static bool OXTMacPlatformIsOwnArea(CGRect p_area, NSArray *p_windows, NSUInteger p_first)
{
	if (CGRectIsEmpty(p_area))
		return true;

	for(NSUInteger i = p_first; i < [p_windows count]; i++)
	{
		NSDictionary *t_window;
		t_window = (NSDictionary *)[p_windows objectAtIndex: i];

		CGRect t_part;
		if (!CGRectMakeWithDictionaryRepresentation((CFDictionaryRef)[t_window objectForKey: (id)kCGWindowBounds], &t_part))
			continue;
		t_part = CGRectIntersection(t_part, p_area);
		if (CGRectIsEmpty(t_part))
			continue;

		if ([[t_window objectForKey: (id)kCGWindowOwnerPID] intValue] != getpid())
		{
			// (The Dock, say, has a window over all of the screen, of which most can't be seen. So
			// what is above the windows of programs, as that is, doesn't count)
			int32_t t_level;
			t_level = [[t_window objectForKey: (id)kCGWindowLayer] intValue];
			if (t_level >= CGWindowLevelForKey(kCGNormalWindowLevelKey) && t_level < CGWindowLevelForKey(kCGDockWindowLevelKey))
				return false;
			continue;
		}

		// (What is behind one that can be seen through counts, too)
		NSWindow *t_own;
		t_own = [NSApp windowWithWindowNumber: [[t_window objectForKey: (id)kCGWindowNumber] integerValue]];
		if (t_own == nil || ![t_own isOpaque] || [t_own alphaValue] < 1.0)
			continue;

		// What is left of the area is above the window, below it, and on both sides
		return OXTMacPlatformIsOwnArea(CGRectMake(CGRectGetMinX(p_area), CGRectGetMinY(p_area),
												 CGRectGetWidth(p_area), CGRectGetMinY(t_part) - CGRectGetMinY(p_area)), p_windows, i + 1) &&
			   OXTMacPlatformIsOwnArea(CGRectMake(CGRectGetMinX(p_area), CGRectGetMaxY(t_part),
												 CGRectGetWidth(p_area), CGRectGetMaxY(p_area) - CGRectGetMaxY(t_part)), p_windows, i + 1) &&
			   OXTMacPlatformIsOwnArea(CGRectMake(CGRectGetMinX(p_area), CGRectGetMinY(t_part),
												 CGRectGetMinX(t_part) - CGRectGetMinX(p_area), CGRectGetHeight(t_part)), p_windows, i + 1) &&
			   OXTMacPlatformIsOwnArea(CGRectMake(CGRectGetMaxX(t_part), CGRectGetMinY(t_part),
												 CGRectGetMaxX(p_area) - CGRectGetMaxX(t_part), CGRectGetHeight(t_part)), p_windows, i + 1);
	}
	return false;
}

// The same for all that an area has on the screens. (Beside them there is nothing to see for anybody)
static bool OXTMacPlatformIsOwnAreaOfScreens(CGRect p_area, NSArray *p_windows)
{
	CGDirectDisplayID t_screens[32];
	uint32_t t_count;
	if (CGGetActiveDisplayList(32, t_screens, &t_count) != kCGErrorSuccess)
		return false;

	for(uint32_t i = 0; i < t_count; i++)
		if (!OXTMacPlatformIsOwnArea(CGRectIntersection(p_area, CGDisplayBounds(t_screens[i])), p_windows, 0))
			return false;
	return true;
}

// The picture that CGWindowListCreateImage gives without the user's leave, of these windows of the
// screen. As they are named here, macOS doesn't ask for it
static CGImageRef OXTMacPlatformCreateImageOfSharedWindows(CGRect p_area, NSArray *p_windows)
{
	CFMutableArrayRef t_shared;
	t_shared = CFArrayCreateMutable(kCFAllocatorDefault, 0, NULL);
	for(NSDictionary *t_window in p_windows)
		if ([[t_window objectForKey: (id)kCGWindowSharingState] unsignedIntValue] != kCGWindowSharingNone)
			CFArrayAppendValue(t_shared, (const void *)(uintptr_t)[[t_window objectForKey: (id)kCGWindowNumber] unsignedIntValue]);

	CGImageRef t_image;
	t_image = CGWindowListCreateImageFromArray(p_area, t_shared, kCGWindowImageDefault);
	CFRelease(t_shared);
	return t_image;
}

//////////

void OXTPlatformScreenSnapshotOfUserArea(OXTPoint *p_size, OXTSnapshotOutcome& r_outcome, OXTImageBitmap*& r_bitmap)
{
	// Create a window that covers the whole screen.
	OXTSnapshotWindow *t_window;
	t_window = [[OXTSnapshotWindow alloc] init];
	[t_window orderFront: nil];
	
    OXTMacPlatformLockCursor();
    
	// Set the cursor to cross.
	[[NSCursor crosshairCursor] push];
	
	// The stack keeps the keyboard, so its Escape key is looked at before it gets there
	id t_monitor;
	t_monitor = [NSEvent addLocalMonitorForEventsMatchingMask: NSEventMaskKeyDown
													  handler: ^NSEvent *(NSEvent *event)
													  {
														  if ([event keyCode] != kEscapeKey)
															  return event;
														  [t_window cancel];
														  return nil;
													  }];

	// Wait until the mouse has been released.
	while(![t_window isDone])
		OXTPlatformWaitForEvent(60.0, false);

	[NSEvent removeMonitor: t_monitor];

	// The rectangle to grab, in screen co-ords.
	bool t_cancelled;
	t_cancelled = [t_window isCancelled];
	OXTRectangle t_screen_rect;
	t_screen_rect = mcrect_from_cocoa([t_window area]);

	// Remove the window from display.
	[t_window orderOut: nil];
	[t_window release];
	
	// Return the cursor to arrow.
	[NSCursor pop];
    
    OXTMacPlatformUnlockCursor();
    
	if (t_cancelled)
	{
		r_outcome = kOXTSnapshotOutcomeComplete;
		r_bitmap = nil;
		return;
	}

	// AL-2014-05-23: [[ Bug 12443 ]] Import snapshot crashes when no rect is selected.
	//  6.1 behaviour was to default to snapshot of the whole screen.
	if (t_screen_rect . width == 0 || t_screen_rect . height == 0)
	{
		t_screen_rect = OXTscreen -> getdisplays() . get_main() . viewport;
	}
    
	OXTPlatformScreenSnapshot(t_screen_rect, p_size, r_outcome, r_bitmap);
}

void OXTMacPlatformScreenSnapshotOfWindowWithinBounds(uint32_t p_window_id, OXTRectangle p_bounds, OXTPoint *p_size, OXTImageBitmap *&r_bitmap)
{
    // MW-2014-06-11: [[ Bug 12436 ]] Wait for the screen to be up to date.
    wait_for_refresh();
    
	CGImageRef t_image;
	t_image = CGWindowListCreateImage(carbon_rect_from_mcrect(p_bounds), kCGWindowListOptionIncludingWindow, p_window_id, kCGWindowImageBoundsIgnoreFraming);
	
	OXTPoint t_size;
	if (p_size == 0)
		t_size = OXTPointMake(p_bounds . width, p_bounds . height);
	else
		t_size = *p_size;
	
	OXTMacPlatformCGImageToOXTImageBitmap(t_image, t_size, r_bitmap);
	CGImageRelease(t_image);
}

void OXTPlatformScreenSnapshotOfWindow(uint32_t p_window_id, OXTPoint *p_size, OXTImageBitmap*& r_bitmap)
{
	// IM-2014-04-03: [[ Bug 12085 ]] Update to use Cocoa API to get window bounds
	NSWindow *t_window;
	t_window = [NSApp windowWithWindowNumber: p_window_id];
	
	if (t_window == nil)
	{
		r_bitmap = nil;
		return;
	}
	
	NSRect t_frame_rect = [t_window frame];
	NSRect t_content_rect = [[t_window contentView] frame];
	
	NSRect t_rect = NSOffsetRect(t_content_rect, t_frame_rect.origin.x, t_frame_rect.origin.y);
	
	OXTMacPlatformScreenSnapshotOfWindowWithinBounds(p_window_id, mcrect_from_cocoa(t_rect), p_size, r_bitmap);
}

// IM-2014-04-03: [[ Bug 12115 ]] Implement snapshot of rect of window
void OXTPlatformScreenSnapshotOfWindowArea(uint32_t p_window_id, OXTRectangle p_area, OXTPoint *p_size, OXTImageBitmap*& r_bitmap)
{
	NSWindow *t_window;
	t_window = [NSApp windowWithWindowNumber: p_window_id];
	
	if (t_window == nil)
	{
		r_bitmap = nil;
		return;
	}
	
	NSRect t_frame_rect = [t_window frame];
	NSRect t_content_rect = [[t_window contentView] frame];
	
	CGFloat t_content_top, t_content_left;
	t_content_top = menu_screen_height() - (t_frame_rect.origin.y + t_content_rect.origin.y + t_content_rect.size.height);
	t_content_left = t_frame_rect.origin.x + t_content_rect.origin.x;
	
	OXTRectangle t_rect;
	t_rect = OXTRectangleMake(p_area.x + t_content_left, p_area.y + t_content_top, p_area.width, p_area.height);
	
	OXTMacPlatformScreenSnapshotOfWindowWithinBounds(p_window_id, t_rect, p_size, r_bitmap);
}

void OXTPlatformScreenSnapshot(OXTRectangle p_screen_rect, OXTPoint *p_size, OXTSnapshotOutcome& r_outcome, OXTImageBitmap*& r_bitmap)
{
    // MW-2014-06-11: [[ Bug 12436 ]] Wait for the screen to be up to date.
    wait_for_refresh();
    
	// IM-2017-04-21: [[ Bug 19529 ]] CGWindowListCreateImage assumes coords with origin at top-left of primary screen,
	//    so our capture area needs to be offset onto that coordinate system
	OXTRectangle t_origin;
	OXTPlatformGetScreenViewport(0, t_origin);
	
	CGRect t_area;
	t_area = CGRectMake(p_screen_rect.x - t_origin.x, p_screen_rect.y - t_origin.y, p_screen_rect.width, p_screen_rect.height);
	
	CGImageRef t_image;
	t_image = nil;
	r_outcome = kOXTSnapshotOutcomeComplete;
	if (!CGPreflightScreenCaptureAccess())
	{
		NSArray *t_windows;
		t_windows = (NSArray *)CGWindowListCopyWindowInfo(kCGWindowListOptionOnScreenOnly, kCGNullWindowID);
		if (OXTMacPlatformIsOwnAreaOfScreens(t_area, t_windows))
			t_image = OXTMacPlatformCreateImageOfSharedWindows(t_area, t_windows);
		else if (@available(macOS 27.0, *))
			r_outcome = kOXTSnapshotOutcomeNotAllowed;
		[t_windows release];
	}
	if (t_image == nil)
		t_image = CGWindowListCreateImage(t_area, kCGWindowListOptionOnScreenOnly, kCGNullWindowID, kCGWindowImageDefault);
	
	OXTPoint t_size;
	if (p_size == nil)
		t_size = OXTPointMake(p_screen_rect . width, p_screen_rect . height);
	else
		t_size = *p_size;
	
	OXTMacPlatformCGImageToOXTImageBitmap(t_image, t_size, r_bitmap);
	CGImageRelease(t_image);
}

////////////////////////////////////////////////////////////////////////////////
