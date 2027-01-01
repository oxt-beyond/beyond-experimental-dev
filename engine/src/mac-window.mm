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
   Seth Morrow (2026), Emily-Elizabeth Howard (2026) and Tom Perry (2026);
   its Git history and CHANGELOG.md say what changed. */

#include <Cocoa/Cocoa.h>

#include <Carbon/Carbon.h>

#include "globdefs.h"
#include "region.h"
#include "graphics.h"
#include "unicode.h"
#include "globals.h"
#include "interface-settings.h"

#include "platform.h"
#include "platform-internal.h"

#include "mac-clipboard.h"
#include "mac-internal.h"

// mac-core.mm: whether the system is set to Dark, read afresh
extern bool OXTMacPlatformSystemStyleIsDark(void);

#include <objc/objc-runtime.h>

#include "graphics_util.h"

#include "osspec.h"

///////////////////////////////////////////////////////////////////////////

static bool s_inside_focus_event = false;

//static OXTMacPlatformWindow *s_focused_window = nil;

////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////

static bool s_lock_responder_change = false;

@implementation OXTWindow

- (id)initWithContentRect:(NSRect)contentRect styleMask:(NSUInteger)windowStyle backing:(NSBackingStoreType)bufferingType defer:(BOOL)deferCreation
{
    self = [super initWithContentRect: contentRect styleMask: windowStyle backing: bufferingType defer: deferCreation];
    if (self == nil)
        return nil;
    
    m_can_become_key = false;
    return self;
}

- (NSRect)movingFrame
{
    if (OXTMacPlatformApplicationWindowIsMoving([(OXTWindowDelegate *)[self delegate] platformWindow]))
        return m_moving_frame;
    else
        return [self frame];
}

- (void)setMovingFrame:(NSRect)p_moving_frame
{
    m_moving_frame = p_moving_frame;
}

- (void)setCanBecomeKeyWindow: (BOOL)p_value
{
	m_can_become_key = p_value;
}

// The default implementation doesn't allow borderless windows to become key.
- (BOOL)canBecomeKeyWindow
{
	if (OXTMacPlatformApplicationPseudoModalFor() != nil)
        return NO;
    
    return m_can_become_key;
}

- (BOOL)makeFirstResponder: (NSResponder *)p_responder
{
	if (OXTMacPlatformApplicationPseudoModalFor() != nil)
        return NO;
    
	if (![super makeFirstResponder: p_responder])
		return NO;
	
	if (s_lock_responder_change)
		return YES;
	
	if ([p_responder isKindOfClass: [NSView class]])
	{
		NSView *t_view;
		t_view = (NSView *)p_responder;
		while(t_view != nil)
		{
			if ([t_view respondsToSelector:@selector(com_runrev_livecode_nativeViewId)])
			{
				[(OXTWindowDelegate *)[self delegate] viewFocusSwitched: [t_view com_runrev_livecode_nativeViewId]];
				return YES;
			}
			
			t_view = [t_view superview];
		}
	}
	
	[(OXTWindowDelegate *)[self delegate] viewFocusSwitched: 0];
	
	return YES;
}

// MW-2014-04-23: [[ Bug 12270 ]] If user reshaping then apply standard
//   constrain, otherwise don't constrain.
- (NSRect)constrainFrameRect: (NSRect)frameRect toScreen: (NSScreen *)screen
{
    OXTWindowDelegate *t_delegate;
    t_delegate = (OXTWindowDelegate *)[self delegate];
    if ([t_delegate inUserReshape])
        return [super constrainFrameRect: frameRect toScreen: screen];
    
    return frameRect;
}

@end

@implementation OXTPanel

// SN-2014-10-01: [[ Bug 13522 ]] Popup menus changed to inherit NSPanel instead of NSWindow,
//   allowing us to set the workWhenModal to true.
//   All the popup-specific code has been moved from OXTWindow to OXTPanel

// MW-2014-06-11: [[ Bug 12451 ]] When we 'popup' a window we install a monitor to catch
//   other mouse events outside the host window. This allows us to close them and still
//   continue to process the event as normal.

// MW-2014-07-16: [[ Bug 12708 ]] Mouse events targeted as popup windows don't cancel popups
//   so that cascading menus work.
- (bool)isPopupWindow
{
    return m_is_popup;
}

- (id)initWithContentRect:(NSRect)contentRect styleMask:(NSUInteger)windowStyle backing:(NSBackingStoreType)bufferingType defer:(BOOL)deferCreation
{
    self = [super initWithContentRect: contentRect styleMask: windowStyle backing: bufferingType defer: deferCreation];
    if (self == nil)
        return nil;
    
    m_can_become_key = false;
    m_is_popup = false;
    m_monitor = nil;
    
    return self;
}

- (NSRect)movingFrame
{
    if (OXTMacPlatformApplicationWindowIsMoving([(OXTWindowDelegate *)[self delegate] platformWindow]))
        return m_moving_frame;
    else
        return [self frame];
}

- (void)setMovingFrame:(NSRect)p_moving_frame
{
    m_moving_frame = p_moving_frame;
}

- (void)dealloc
{
    if (m_monitor != nil)
        [NSEvent removeMonitor: m_monitor];
    [super dealloc];
}

- (void)setCanBecomeKeyWindow: (BOOL)p_value
{
	m_can_become_key = p_value;
}

// The default implementation doesn't allow borderless windows to become key.
- (BOOL)canBecomeKeyWindow
{
	if (OXTMacPlatformApplicationPseudoModalFor() != nil)
        return NO;
    
    return m_can_become_key;
}

- (BOOL)makeFirstResponder: (NSResponder *)p_responder
{
	if (OXTMacPlatformApplicationPseudoModalFor() != nil)
        return NO;
    
	if (![super makeFirstResponder: p_responder])
		return NO;
	
	if (s_lock_responder_change)
		return YES;
	
	if ([p_responder isKindOfClass: [NSView class]])
	{
		NSView *t_view;
		t_view = (NSView *)p_responder;
		while(t_view != nil)
		{
			if ([t_view respondsToSelector:@selector(com_runrev_livecode_nativeViewId)])
			{
				[(OXTWindowDelegate *)[self delegate] viewFocusSwitched: [t_view com_runrev_livecode_nativeViewId]];
				return YES;
			}
			
			t_view = [t_view superview];
		}
	}
	
	[(OXTWindowDelegate *)[self delegate] viewFocusSwitched: 0];
	
	return YES;
}

// MW-2014-04-23: [[ Bug 12270 ]] If user reshaping then apply standard
//   constrain, otherwise don't constrain.
- (NSRect)constrainFrameRect: (NSRect)frameRect toScreen: (NSScreen *)screen
{
    OXTWindowDelegate *t_delegate;
    t_delegate = (OXTWindowDelegate *)[self delegate];
    if ([t_delegate inUserReshape])
        return [super constrainFrameRect: frameRect toScreen: screen];
    
    return frameRect;
}

- (void)popupWindowClosed: (NSNotification *)notification
{
    if (m_monitor != nil)
    {
        [NSEvent removeMonitor: m_monitor];
        m_monitor = nil;
    }
    
    [[NSNotificationCenter defaultCenter] removeObserver:self name:NSWindowWillCloseNotification object:self];
    [[NSNotificationCenter defaultCenter] removeObserver:self name:NSApplicationDidResignActiveNotification object:nil];
    
    m_is_popup = false;
}

- (void)popupWindowShouldClose: (NSNotification *)notification
{
    [self close];
    OXTMacPlatformWindow *t_window;
    t_window = [(OXTWindowDelegate *)[self delegate] platformWindow];
    if (t_window != nil)
        OXTPlatformCallbackSendWindowCancel(t_window);
}

- (void)popupAndMonitor
{
    NSWindow *t_window;
    t_window = self;
    
    m_is_popup = true;
    
    // MW-2014-07-24: [[ Bug 12720 ]] We must not change focus if inside a focus/unfocus event
    //   as it seems to confuse Cocoa.
    if (s_inside_focus_event)
        [self orderFront: nil];
    else
        [self makeKeyAndOrderFront: nil];
    
    [[NSNotificationCenter defaultCenter] addObserver:self selector:@selector(popupWindowClosed:) name:NSWindowWillCloseNotification object:self];
    [[NSNotificationCenter defaultCenter] addObserver:self selector:@selector(popupWindowShouldClose:) name:NSApplicationDidResignActiveNotification object:nil];
    
    m_monitor = [NSEvent addLocalMonitorForEventsMatchingMask: NSEventMaskLeftMouseDown | NSEventMaskRightMouseDown | NSEventMaskOtherMouseDown
                                                      handler:^(NSEvent *incomingEvent)
                 {
                     NSEvent *result = incomingEvent;
                     NSWindow *targetWindowForEvent = [incomingEvent window];
                     
                     if (![targetWindowForEvent respondsToSelector: @selector(isPopupWindow)] ||
                         ![(OXTPanel *)targetWindowForEvent isPopupWindow])
                     {
                         if (targetWindowForEvent != t_window)
						 {
                             [self popupWindowShouldClose: nil];
							 // IM-2015-04-21: [[ Bug 15129 ]] Block mouse down event after cancelling popup
							 result = nil;
						 }
                     }
                     
                     return result;
                 }];
}

@end

////////////////////////////////////////////////////////////////////////////////

void OXTMacPlatformWindowWindowMoved(NSWindow *self, OXTPlatformWindowRef p_window)
{
    // The NSWindow's frame isn't updated whilst a window is being moved. However,
    // the window server's bounds *are*. Thus we ask for the updated bounds from
    // the window server each time we get a mouseDragged event (sent on the main
    // thread to the NSWindow from the OXTWindowTrackingThread event tap).
    
    uintptr_t t_window_ids[1];
    t_window_ids[0] = (uintptr_t)[self windowNumber];
    
    CFArrayRef t_window_id_array;
    t_window_id_array = CFArrayCreate(kCFAllocatorDefault, (const void **)t_window_ids, 1, NULL);
    
	NSArray *t_info_array;
	t_info_array = (NSArray *)CGWindowListCreateDescriptionFromArray(t_window_id_array);
	
    if ([t_info_array count] > 0)
    {
        NSDictionary *t_rect_dict;
        t_rect_dict = [[t_info_array objectAtIndex: 0] objectForKey: (NSString *)kCGWindowBounds];
        
        CGRect t_rect;
        CGRectMakeWithDictionaryRepresentation((CFDictionaryRef)t_rect_dict, &t_rect);
        
        NSScreen * t_screen = [[NSScreen screens] objectAtIndex:0];
        t_rect . origin . y = [t_screen frame] . size . height - t_rect . origin . y - t_rect . size . height;
        
        [(NSWindow <OXTMovingFrame> *)self setMovingFrame:NSRectFromCGRect(t_rect)];
        
        ((OXTMacPlatformWindow *)p_window) -> ProcessDidMove();
    }
    
    [t_info_array release];
    CFRelease(t_window_id_array);
}

@implementation OXTWindowDelegate

- (id)initWithPlatformWindow: (OXTMacPlatformWindow *)window
{
	self = [super init];
	if (self == nil)
		return nil;
	
	m_window = window;
    
    m_user_reshape = false;
	
	return self;
}

- (void)dealloc
{
	[super dealloc];
}

- (OXTMacPlatformWindow *)platformWindow
{
	return m_window;
}

- (bool)inUserReshape
{
    return m_user_reshape;
}

//////////

- (BOOL)windowShouldClose:(id)sender
{
	m_window -> ProcessCloseRequest();
	return NO;
}

// MW-2014-06-25: [[ Bug 12632 ]] Make sure we map frame to content rects and back
//   again (engine WindowConstrain expects content sizes, whereas Cocoa expects
//   frame sizes).
- (NSSize)windowWillResize:(NSWindow *)sender toSize:(NSSize)frameSize
{
    OXTRectangle t_frame;
    t_frame = OXTRectangleMake(0, 0, frameSize . width, frameSize . height);
    
    OXTRectangle t_content;
    m_window -> DoMapFrameRectToContentRect(t_frame, t_content);
    
	OXTPoint t_size;
	t_size . x = t_content . width;
    t_size . y = t_content . height;
	
	OXTPoint t_new_size;
	OXTPlatformCallbackSendWindowConstrain(m_window, t_size, t_new_size);
    
    t_content . width = t_new_size . x;
    t_content . height = t_new_size . y;
    
    m_window -> DoMapContentRectToFrameRect(t_content, t_frame);
	
	return NSMakeSize(t_frame . width, t_frame . height);
}

- (void)windowWillMove:(NSNotification *)notification
{
    
    NSWindow * t_window = m_window -> GetHandle();
    if ([t_window respondsToSelector: @selector(setMovingFrame:)])
        [((NSWindow <OXTMovingFrame> *)t_window) setMovingFrame:[t_window frame]];
    
    if (!m_window -> IsSynchronizing())
    {
        // MW-2014-04-23: [[ Bug 12270 ]] The user has started moving the window
        //   so set us as reshape by user.
        m_user_reshape = true;
        
        // MW-2014-08-14: [[ Bug 13016 ]] Ask our NSApp to start sending us windowMoved
        //   messages.
		OXTMacPlatformApplicationWindowStartedMoving(m_window);
    }
}

- (void)windowMoveFinished
{
    // IM-2014-10-29: [[ Bug 13814 ]] Make sure we unset the user reshape flag once dragging is finished.
	m_user_reshape = false;
}

- (void)windowDidMove:(NSNotification *)notification
{
    m_window -> ProcessDidMove();
}

- (void)windowWillStartLiveResize:(NSNotification *)notification
{
    // MW-2014-04-23: [[ Bug 12270 ]] The user has started sizing the window
    //   so set us as reshape by user.
    m_user_reshape = true;
    
    // MW-2014-06-27: [[ Bug 13284 ]] Make sure the mouse temporarily leaves the window.
    OXTMacPlatformHandleMouseForResizeStart();
}

- (void)windowDidEndLiveResize:(NSNotification *)notification
{
    // MW-2014-06-27: [[ Bug 13284 ]] Make sure the mouse returns to the window.
    OXTMacPlatformHandleMouseForResizeEnd();
    
    // MW-2014-04-23: [[ Bug 12270 ]] The user has stopped sizing the window
    //   so unset us as reshape by user.
    m_user_reshape = false;
}

- (void)windowWillMiniaturize:(NSNotification *)notification
{
	m_window -> ProcessWillMiniaturize();
}

- (void)windowDidMiniaturize:(NSNotification *)notification
{
	m_window -> ProcessDidMiniaturize();
}

- (void)windowDidDeminiaturize:(NSNotification *)notification
{
	m_window -> ProcessDidDeminiaturize();
}

// MW-2014-07-22: [[ Bug 12720 ]] Mark the period we are inside a focus event handler.
- (void)windowDidBecomeKey:(NSNotification *)notification
{
    if (s_inside_focus_event)
        m_window -> ProcessDidBecomeKey();
    else
    {
        s_inside_focus_event = true;
        m_window -> ProcessDidBecomeKey();
        s_inside_focus_event = false;
    }
}

// MW-2014-07-22: [[ Bug 12720 ]] Mark the period we are inside a focus event handler.
- (void)windowDidResignKey:(NSNotification *)notification
{
    if (s_inside_focus_event)
        m_window -> ProcessDidResignKey();
    else
    {
        s_inside_focus_event = true;
        m_window -> ProcessDidResignKey();
        s_inside_focus_event = false;
    }
}

- (void)windowDidChangeBackingProperties:(NSNotification *)notification
{
    //OXTLog("didChangeBacking %lf", objc_msgSend_fpret(m_window -> GetHandle(), @selector(backingScaleFactor)));
}

//////////

- (void)viewFocusSwitched:(uint32_t)p_id
{
	OXTPlatformCallbackSendViewFocusSwitched(m_window, p_id);
}

@end

////////////////////////////////////////////////////////////////////////////////

@implementation OXTWindowView

//////////

- (id)initWithPlatformWindow:(OXTMacPlatformWindow *)window
{
	self = [super initWithFrame: NSZeroRect];
	if (self == nil)
		return nil;
	
    m_window = window;
	m_tracking_area = nil;
	m_use_input_method = false;
	m_input_method_event = nil;
	
	// Register for all dragging types (well ones that convert to 'data' anyway).
	// MW-2014-06-10: [[ Bug 12388 ]] Make sure we respond to our private datatype.
    [self registerForDraggedTypes: [NSArray arrayWithObjects: (NSString *)kUTTypeData, @"com.runrev.livecode.private", nil]];
	
	return self;
}

- (void)dealloc
{
	[m_tracking_area release];
	[super dealloc];
}

// The platform window's destructor calls this. The view can outlive its
// platform window: the system's text input services (the Accessibility
// Keyboard's suggestions, the text cursor indicator) keep the view of the
// last text input client and call its NSTextInputClient methods later, from
// a delayed perform. With m_window left pointing at the deleted window those
// calls took a death grip on freed memory, and the grip's release deleted it
// a second time: a crash after pressing Apply in the script editor while
// typing with the Accessibility Keyboard (macOS 14). Every method already
// does nothing when platformWindow is nil.
- (void)detachPlatformWindow
{
    m_window = nil;
    m_input_method_event = nil;
}

// A view without a platform window is no longer a text input client, so the
// system stops asking it for text.
- (NSTextInputContext *)inputContext
{
    if (m_window == nil)
        return nil;
    return [super inputContext];
}

/////////

- (OXTMacPlatformWindow *)platformWindow
{
    return m_window;
}

/////////

- (void)updateTrackingAreas
{
	[super updateTrackingAreas];
	
	// COCOA-TODO: Make sure this is necessary, apparantly things should
	//   automagically resize with InVisibleRect.
	
	if (m_tracking_area != nil)
	{
		[self removeTrackingArea: m_tracking_area];
		[m_tracking_area release];
		m_tracking_area = nil;
	}
	
	m_tracking_area = [[NSTrackingArea alloc] initWithRect: [self bounds]
												   options: (NSTrackingMouseEnteredAndExited | 
															 NSTrackingMouseMoved | 
															 NSTrackingActiveAlways | 
															 NSTrackingInVisibleRect |
															 NSTrackingEnabledDuringMouseDrag)
													 owner: self
												  userInfo: nil];
	[self addTrackingArea: m_tracking_area];
}

//////////

- (BOOL)isFlipped
{
	return NO;
}

- (BOOL)canBecomeKeyView
{
	if (OXTMacPlatformApplicationPseudoModalFor() != nil)
        return NO;
    
    return YES;
}

- (BOOL)acceptsFirstMouse:(NSEvent *)theEvent
{
    if (OXTMacPlatformApplicationPseudoModalFor() != nil)
        return NO;
    
    // MW-2014-04-23: [[ CocoaBackdrop ]] This method is called after the window has
    //   been re-ordered but before anything else - an ideal time to sync the backdrop.
    OXTMacPlatformSyncBackdrop();
	return YES;
}

- (BOOL)acceptsFirstResponder
{
	if (OXTMacPlatformApplicationPseudoModalFor() != nil)
        return NO;
    
    return YES;
}

- (BOOL)becomeFirstResponder
{
	if (OXTMacPlatformApplicationPseudoModalFor() != nil)
        return NO;
    
    //OXTPlatformCallbackSendViewFocus([(OXTWindowDelegate *)[[self window] delegate] platformWindow]);
	return YES;
}

- (BOOL)resignFirstResponder
{
	//OXTPlatformCallbackSendViewUnfocus([(OXTWindowDelegate *)[[self window] delegate] platformWindow]);
	return YES;
}

- (BOOL)com_runrev_livecode_subviewBecomeFirstResponder: (uint32_t)p_id
{
	//OXTPlatformCallbackSendNativeViewFocus([(OXTWindowDelegate *)[[self window] delegate] platformWindow], p_id);
	return YES;
}

- (BOOL)com_runrev_livecode_subviewResignFirstResponder: (uint32_t)p_id
{
	//OXTPlatformCallbackSendNativeViewUnfocus([(OXTWindowDelegate *)[[self window] delegate] platformWindow], p_id);
	return YES;
}

//////////

// MW-2014-05-12: [[ Bug 12383 ]] We need these handlers to ensure things are
//   not disabled in menus when they have a standard tag.

- (void)undo:(id)sender
{
	[self handleAction: @selector(undo:) with: sender];
}

- (void)redo:(id)sender
{
	[self handleAction: @selector(redo:) with: sender];
}

- (void)cut:(id)sender
{
	[self handleAction: @selector(cut:) with: sender];
}

- (void)copy:(id)sender
{
	[self handleAction: @selector(copy:) with: sender];
}

- (void)paste:(id)sender
{
	[self handleAction: @selector(paste:) with: sender];
}

- (void)selectAll:(id)sender
{
	[self handleAction: @selector(selectAll:) with: sender];
}

- (void)delete:(id)sender
{
	[self handleAction: @selector(delete:) with: sender];
}

//////////

#if DEBUG_ACTION_MESSAGES
- (BOOL)respondsToSelector:(SEL)aSelector
{
    OXTLog("selector = %s", sel_getName(aSelector));
    return [super respondsToSelector: aSelector];
}
#endif

- (BOOL)validateMenuItem:(NSMenuItem *)menuItem
{
	return [menuItem isEnabled];
}

- (void)handleAction:(SEL)selector with:(id)sender
{
	if (![sender isKindOfClass: [NSMenuItem class]])
	{
		[super tryToPerform: selector with: sender];
		return;
	}
	
	NSMenuItem *t_item;
	t_item = (NSMenuItem *)sender;
	
	if (![[[t_item menu] delegate] isKindOfClass: [OXTMenuDelegate class]])
	{
		[super tryToPerform: selector with: sender];
		return;
	}
	
	[(OXTMenuDelegate *)[[t_item menu] delegate] menuItemSelected: sender];
}

//////////

- (BOOL)shouldDelayWindowOrderingForEvent: (NSEvent *)event
{
	return NO;
}

- (NSDragOperation)draggingSourceOperationMaskForLocal: (BOOL)isLocal
{
	return m_allowed_drag_operations;
}

- (BOOL)ignoreModifierKeysWhileDragging
{
	return YES;
}

- (void)draggedImage:(NSImage *)image beganAt:(NSPoint)point
{
}

- (void)draggedImage:(NSImage *)image movedTo:(NSPoint)point
{
}

- (void)draggedImage:(NSImage *)image endedAt:(NSPoint)point operation:(NSDragOperation)operation
{
	m_drag_operation = operation;
}

- (NSDragOperation)dragImage:(NSImage *)image offset:(NSSize)offset allowing:(NSDragOperation)operations pasteboard:(NSPasteboard *)pboard
{
	NSEvent *t_mouse_event;
	t_mouse_event = OXTMacPlatformGetLastMouseEvent();
	if (t_mouse_event == nil)
		return NSDragOperationNone;
		
	if ([t_mouse_event window] != [self window])
		return NSDragOperationNone;
	
	NSPoint t_image_loc;
	t_image_loc . x = [t_mouse_event locationInWindow] . x + offset . width;
	t_image_loc . y = [t_mouse_event locationInWindow] . y - ([image size] . height - offset . height);
	
	m_allowed_drag_operations = operations;
	m_drag_operation = NSDragOperationNone;
	
	// (This comes back when the drag is over. It stays, as the newer call comes back
	// at once, and the engine has to say here what became of the drag)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
	[self dragImage: image
				at: t_image_loc 
				offset: NSZeroSize 
				event: t_mouse_event
				pasteboard: pboard
				source: self
				slideBack: YES];
#pragma clang diagnostic pop
				
	// OXT-Beyond: the dragAction in dragEnd was "none" after every drag to
	// another program
	return m_drag_operation;
}

//////////

- (void)updateDraggingCursor: (NSDragOperation)op
{
	bool t_is_not_allowed_cursor;
	t_is_not_allowed_cursor = ([NSCursor currentCursor] == [NSCursor operationNotAllowedCursor]);
	if (op == NSDragOperationNone && !t_is_not_allowed_cursor)
		[[NSCursor operationNotAllowedCursor] push];
	else if (op != NSDragOperationNone && t_is_not_allowed_cursor)
		[[NSCursor operationNotAllowedCursor] pop];
}

- (BOOL)wantsPeriodicDraggingUpdates
{
	// We only want updates when the mouse moves, or similar.
	return NO;
}

- (NSDragOperation)draggingEntered: (id<NSDraggingInfo>)sender
{
    // Create a wrapper around the drag board for this operation if the drag
    // source is outside this instance of LiveCode.
    OXTAutoRefcounted<OXTMacRawClipboard> t_dragboard;
    if ([sender draggingSource] == nil)
        t_dragboard = new OXTMacRawClipboard([sender draggingPasteboard]);
    
	NSDragOperation t_ns_operation;
	
	OXTMacPlatformWindow *t_window;
	t_window = [self platformWindow];
	if (t_window != nil)
	{
		OXTPlatformDragOperation t_operation;
		t_window -> HandleDragEnter(t_dragboard, t_operation);
		t_ns_operation = OXTMacPlatformDragOperationForSource(t_operation, [sender draggingSourceOperationMask]);
	}
	else
		t_ns_operation = NSDragOperationNone;
	
	[self updateDraggingCursor: t_ns_operation];
	
	return t_ns_operation;
}

- (void)draggingExited: (id<NSDraggingInfo>)sender
{
	OXTMacPlatformWindow *t_window;
	t_window = [self platformWindow];
	if (t_window == nil)
		return;
	t_window -> HandleDragLeave();
}

- (NSDragOperation)draggingUpdated: (id<NSDraggingInfo>)sender
{
	OXTPoint t_location;
	OXTMacPlatformMapScreenNSPointToOXTPoint([[self window] convertPointToScreen: [sender draggingLocation]], t_location);
	
	OXTMacPlatformWindow *t_window;
	t_window = [self platformWindow];
	if (t_window == nil)
		return NSDragOperationNone;
	
	OXTPlatformMapPointFromScreenToWindow(t_window, t_location, t_location);
	
	// Update the modifier key state.
	OXTMacPlatformHandleModifiersChanged(OXTMacPlatformMapNSModifiersToModifiers([[NSApp currentEvent] modifierFlags]));
	
	OXTPlatformDragOperation t_operation;
	t_window -> HandleDragMove(t_location, t_operation);
	
	NSDragOperation t_ns_operation;
	t_ns_operation = OXTMacPlatformDragOperationForSource(t_operation, [sender draggingSourceOperationMask]);
	
	[self updateDraggingCursor: t_ns_operation];
	
	return t_ns_operation;
}

- (BOOL)performDragOperation: (id<NSDraggingInfo>)sender
{
	OXTMacPlatformWindow *t_window;
	t_window = [self platformWindow];
	if (t_window == nil)
		return NO;
	
	bool t_accepted;
	t_window -> HandleDragDrop(t_accepted);
	return t_accepted;
}

- (BOOL)prepareForDragOperation: (id<NSDraggingInfo>)sender
{
	// We alwasys return YES here since the last script handler must have been
	// happy with the dragAction for this to get to this point.
	return YES;
}

- (void)concludeDragOperation:(id<NSDraggingInfo>)sender
{
    // MW-2014-07-15: [[ Bug 12773 ]] Make sure mouseMove is sent after end of drag operation.
    OXTMacPlatformSyncMouseAfterTracking();
}

//////////

- (void)setFrameSize: (NSSize)size
{
	[super setFrameSize: size];
    
	if ([self window] == nil)
		return;
	
	OXTMacPlatformWindow *t_window;
	t_window = [self platformWindow];
	if (t_window == nil)
		return;
	
	t_window -> ProcessDidResize();
}
	
//////////

- (void)drawRect: (NSRect)dirtyRect
{	
	OXTMacPlatformWindow *t_window;
	t_window = [self platformWindow];
	if (t_window == nil)
		return;

	CGContextRef t_graphics;
	t_graphics = [[NSGraphicsContext currentContext] CGContext];
	
	const NSRect *t_update_rects;
	NSInteger t_update_rect_count;
	[self getRectsBeingDrawn: &t_update_rects count: &t_update_rect_count];
	
	OXTGRegionRef t_update_region;
	t_update_region = nil;
	
	OXTMust(OXTGRegionCreate(t_update_region));
	for(NSInteger i = 0; i < t_update_rect_count; i++)
		OXTGRegionAddRect(t_update_region, OXTRectangleToOXTGIntegerRectangle([self mapNSRectToOXTRectangle: t_update_rects[i]]));

	//////////
    
    // Save the context state
    CGContextSaveGState(t_graphics);

	{
		// IM-2014-09-30: [[ Bug 13501 ]] Prevent system event checking which can cause re-entrant calls to drawRect
		OXTMacPlatformDisableEventChecking();
        OXTMacPlatformSurface t_surface(t_window, t_graphics, t_update_region);
        t_window -> HandleRedraw(&t_surface, t_update_region);
		OXTMacPlatformEnableEventChecking();
    }
    
    // Restore the context state
    CGContextRestoreGState(t_graphics);

	//////////
	
	OXTGRegionDestroy(t_update_region);
	
	if (OXTOSVersionGetCurrent() >= OXTOSVersionMake(10,16,0))
	{
		// Notify platform window class of draw
		t_window->DrawSync();
	}
}

//////////
				  
- (OXTRectangle)mapNSRectToOXTRectangle: (NSRect)r
{
	return OXTRectangleMake(r . origin . x, [self bounds] . size . height - (r . origin . y + r . size . height), r . size . width, r . size . height);
}

- (NSRect)mapOXTRectangleToNSRect: (OXTRectangle)r
{
	return NSMakeRect(r . x, [self bounds] . size . height - (r . y + r . height), r . width, r . height);
}

- (OXTPoint)mapNSPointToOXTPoint: (NSPoint)p
{
	return OXTPointMake(p . x, [self bounds] . size . height - p . y);
}

- (NSPoint)mapOXTPointToNSPoint: (OXTPoint)p
{
	return NSMakePoint(p . x, [self bounds] . size . height - p . y);
}

@end

@implementation OXTWindowContainerView

- (id)initWithPlatformWindow:(OXTMacPlatformWindow *)window
{
    self = [super initWithFrame: NSZeroRect];
    if (self == nil)
        return nil;
    
    m_window = window;
    
    return self;
}

- (void)setFrameSize: (NSSize)size
{
	CGFloat t_height_diff = size.height - [self frame].size.height;
	
    [super setFrameSize: size];
    
	// IM-2015-09-01: [[ BrowserWidget ]] Adjust subviews upward to retain same height from top of view
	NSArray *t_subviews;
	t_subviews = [self subviews];
	for (uint32_t i = 0; i < [t_subviews count]; i++)
	{
		NSView *t_subview;
		t_subview = [t_subviews objectAtIndex:i];
		
        // Adjust any layers added by externals (revbrowser).
        if ([t_subview respondsToSelector:@selector(com_runrev_livecode_nativeViewId)])
        {
			NSPoint t_origin;
			t_origin = [t_subview frame].origin;
			
            t_origin.y += t_height_diff;
			
			[t_subview setFrameOrigin:t_origin];
		}
	}
    
	OXTMacPlatformWindow *t_window = m_window;
    if (t_window != nil)
        [t_window -> GetView() setFrameSize: size];
}

- (void)detachPlatformWindow
{
    m_window = nil;
}

@end

////////////////////////////////////////////////////////////////////////////////

OXTMacPlatformWindow::OXTMacPlatformWindow(void)
{
	m_delegate = nil;
	m_view = nil;
    m_container_view = nil;
	m_handle = nil;
	
	m_shadow_changed = false;
	m_synchronizing = false;
	m_has_sheet = false;
	m_frame_locked = false;
	
	m_waiting_for_draw = false;
	m_has_pending_draw = false;
	
	m_parent = nil;
}

OXTMacPlatformWindow::~OXTMacPlatformWindow(void)
{
	// The views can outlive this object (the system's text input services
	// keep the last text input client), so they must not keep pointing at it.
	// Detach them first, before anything below can call back into them: a
	// callback into a window being destroyed would take a death grip on it,
	// and the grip's release would delete it again.
	[m_view detachPlatformWindow];
	[m_container_view detachPlatformWindow];
	
	[m_handle setDelegate: nil];
	[m_handle setContentView: nil];
    
	[m_handle close];
	[m_handle release];
    [m_view removeFromSuperview];
    [m_view release];
	[m_container_view release];
	[m_delegate release];
}

bool OXTMacPlatformWindow::s_hiding = false;
OXTMacPlatformWindow *OXTMacPlatformWindow::s_hiding_focused = nil;
OXTMacPlatformWindow *OXTMacPlatformWindow::s_hiding_unfocused = nil;
bool OXTMacPlatformWindow::s_showing_sheet = false;

////////////////////////////////////////////////////////////////////////////////

OXTWindowView *OXTMacPlatformWindow::GetView(void)
{
	return m_view;
}

OXTWindowContainerView *OXTMacPlatformWindow::GetContainerView(void)
{
    return m_container_view;
}

id OXTMacPlatformWindow::GetHandle(void)
{
	// IM-2016-06-13: [[ Bug 17815 ]] Ensure the handle has been created before returning.
	if (m_handle == nil)
		RealizeAndNotify();
	return m_handle;
}

void OXTMacPlatformWindow::MapOXTPointToNSPoint(OXTPoint p_location, NSPoint& r_location)
{
	r_location . x = p_location . x;
	r_location . y = m_content . height - p_location . y;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTMacPlatformWindow::IsSynchronizing(void)
{
    return m_synchronizing;
}

void OXTMacPlatformWindow::ProcessCloseRequest(void)
{
	// Just pass the handling onto the universal imp.
	HandleCloseRequest();
}

void OXTMacPlatformWindow::ProcessDidMove(void)
{
	// Don't handle move/resize events when synchronizing properties.
	if (m_synchronizing)
		return;
	
	// IM-2015-01-30: [[ Bug 14140 ]] Reset any rect changes while the frame is locked.
	if (m_frame_locked)
	{
		m_changes.content_changed = true;
		DoSynchronize();
		return;
	}
	
	// Get the window's new content rect.
	NSRect t_new_cocoa_content;
	t_new_cocoa_content = [m_window_handle contentRectForFrameRect: [(NSWindow <OXTMovingFrame>*)m_window_handle movingFrame]];
	
	// Map from cocoa coords.
	OXTRectangle t_content;
	OXTMacPlatformMapScreenNSRectToOXTRectangle(t_new_cocoa_content, t_content);
	
	// Make sure we don't tickle the event queue whilst resizing, otherwise
	// redraws can be done by the OS during the process resulting in tearing
	// as the window resizes.
	OXTMacPlatformDisableEventChecking();
	
	// And get the super class to deal with it.
	HandleReshape(t_content);
	
	OXTMacPlatformEnableEventChecking();
}

void OXTMacPlatformWindow::ProcessDidResize(void)
{
	ProcessDidMove();
}

void OXTMacPlatformWindow::ProcessWillMiniaturize(void)
{
	// Unset the parent window to make sure things don't propagate.
	if ([m_window_handle parentWindow] != nil)
		[[m_window_handle parentWindow] removeChildWindow: m_window_handle];
}

void OXTMacPlatformWindow::ProcessDidMiniaturize(void)
{
	HandleIconify();
}

void OXTMacPlatformWindow::ProcessDidDeminiaturize(void)
{
	HandleUniconify();
}

void OXTMacPlatformWindow::ProcessDidBecomeKey(void)
{
	if (s_hiding)
	{
		this->Retain();
		if (s_hiding_focused != nil)
			s_hiding_focused->Release();
		s_hiding_focused = this;
	}
	else
		HandleFocus();
}

void OXTMacPlatformWindow::ProcessDidResignKey(void)
{
	if (s_hiding)
	{
		this->Retain();
		if (s_hiding_unfocused != nil)
			s_hiding_unfocused->Release();
		s_hiding_unfocused = this;
		
	}
	else
		HandleUnfocus();
}

void OXTMacPlatformWindow::ProcessMouseMove(NSPoint p_location_cocoa)
{
	OXTPoint t_location;
	OXTMacPlatformMapScreenNSPointToOXTPoint(p_location_cocoa, t_location);
	OXTMacPlatformHandleMouseMove(t_location);
}

void OXTMacPlatformWindow::ProcessMousePress(NSInteger p_button, bool p_is_down)
{
	OXTMacPlatformHandleMousePress(p_button, p_is_down);
}

void OXTMacPlatformWindow::ProcessMouseScroll(CGFloat dx, CGFloat dy)
{
	OXTMacPlatformHandleMouseScroll(dx, dy);
}

// SN-2014-07-11: [[ Bug 12747 ]] Shortcuts: the uncomment script shortcut cmd _ does not work
// Changed parameters order to follow *KeyDown functions consistency
void OXTMacPlatformWindow::ProcessKeyDown(OXTPlatformKeyCode p_key_code, codepoint_t p_mapped_char, codepoint_t p_unmapped_char)
{
	HandleKeyDown(p_key_code, p_mapped_char, p_unmapped_char);
}

void OXTMacPlatformWindow::ProcessKeyUp(OXTPlatformKeyCode p_key_code, codepoint_t p_mapped_char, codepoint_t p_unmapped_char)
{
	HandleKeyUp(p_key_code, p_mapped_char, p_unmapped_char);
}

void OXTMacPlatformWindow::ProcessModifierKey(OXTPlatformKeyCode p_key_code, bool p_is_down)
{
	HandleModifierKey(p_key_code, p_is_down);
}

////////////////////////////////////////////////////////////////////////////////

void OXTMacPlatformWindow::SetFrameLocked(bool p_locked)
{
	m_frame_locked = p_locked;
}

////////////////////////////////////////////////////////////////////////////////

void OXTMacPlatformWindow::DoRealize(void)
{
	// If the window already exists, we have nothing to do.
	if (m_handle != nil)
		return;
	
	// Compute the window level based on the window style.
	int t_window_level;
	switch(m_style)
	{
		case kOXTPlatformWindowStyleNone:
		case kOXTPlatformWindowStyleDocument:
			t_window_level = kCGNormalWindowLevel;
			break;
		case kOXTPlatformWindowStylePalette:
			t_window_level = kCGFloatingWindowLevel;
			break;
		case kOXTPlatformWindowStyleDialog:
			t_window_level = kCGModalPanelWindowLevel;
			break;
		case kOXTPlatformWindowStyleUtility:
			t_window_level = kCGUtilityWindowLevel;
			break;
		case kOXTPlatformWindowStylePopUp:
			t_window_level = kCGPopUpMenuWindowLevel;
			break;
		case kOXTPlatformWindowStyleToolTip:
			t_window_level = kCGStatusWindowLevel;
			break;
		default:
			assert(false);
			break;
	}
	
	// Compute the cocoa window style from our window style and widget options.
	NSUInteger t_window_style;
	ComputeCocoaStyle(t_window_style);
	
	// Compute the cocoa-oriented content rect.
	NSRect t_cocoa_content;
	OXTMacPlatformMapScreenOXTRectangleToNSRect(m_content, t_cocoa_content);
	
	// For floating window levels, we use a panel, otherwise a normal window will do.
	// (Note that NSPanel is a subclass of NSWindow)
    // MW-2014-04-30: [[ Bug 12328 ]] Don't defer window creation, otherwise we don't have a windowId.
	if (t_window_level == kCGFloatingWindowLevel)
		m_panel_handle = [[OXTPanel alloc] initWithContentRect: t_cocoa_content styleMask: t_window_style backing: NSBackingStoreBuffered defer: NO];
    // SN-2014-10-01: [[ Bug 13522 ]] We want all the pulldown menus to work, even when there is a modal window.
    else if (t_window_level == kCGPopUpMenuWindowLevel)
    {
		m_panel_handle = [[OXTPanel alloc] initWithContentRect: t_cocoa_content styleMask: t_window_style backing: NSBackingStoreBuffered defer: NO];
        [m_panel_handle setWorksWhenModal: YES];
    }
	else
		m_window_handle = [[OXTWindow alloc] initWithContentRect: t_cocoa_content styleMask: t_window_style backing: NSBackingStoreBuffered defer: NO];
    
    // AL-2014-07-23: [[ Bug 12131 ]] Explicitly set frame, since initWithContentRect
    //  assumes content is on primary screen.
    NSRect t_cocoa_frame;
    t_cocoa_frame = [m_window_handle frameRectForContentRect: t_cocoa_content];
    
    [m_window_handle setFrame: t_cocoa_frame display: YES];
    
	//-- tperry 11th October 2025
	// Apply system appearance to window on creation
	if (@available(macOS 10.14, *)) {
		NSAppearanceName t_appearance_name;
		if (OXTMacPlatformSystemStyleIsDark())
			t_appearance_name = NSAppearanceNameDarkAqua;
		else
			t_appearance_name = NSAppearanceNameAqua;
		
		NSAppearance *t_appearance = [NSAppearance appearanceNamed:t_appearance_name];
		// Use m_handle (the union base) which works for both NSWindow and NSPanel
		[(NSWindow *)m_handle setAppearance:t_appearance];
	}
    
    if (m_delegate == nil)
        m_delegate = [[OXTWindowDelegate alloc] initWithPlatformWindow: this];
	[m_window_handle setDelegate: m_delegate];
	
    m_container_view = [[OXTWindowContainerView alloc] initWithPlatformWindow: this];
    [m_container_view setAutoresizesSubviews: NO];
    
	m_view = [[OXTWindowView alloc] initWithPlatformWindow: this];
    [m_container_view addSubview: m_view];
    
	[m_window_handle setContentView: m_container_view];
    
    // MW-2014-04-23: [[ Bug 12080 ]] If the window is a palette and the app is active
    //   then make sure its floating (if app is not active it gets made floating on resume).
    if (t_window_level == kCGFloatingWindowLevelKey)
        [m_panel_handle setFloatingPanel: [NSApp isActive]];
    else
        [m_window_handle setLevel: t_window_level];
	bool t_is_opaque = m_is_opaque && m_mask == nil;
	[m_window_handle setOpaque: t_is_opaque];
	if (t_is_opaque)
		[m_window_handle setBackgroundColor: NSColor.windowBackgroundColor];
	else
		[m_window_handle setBackgroundColor: NSColor.clearColor];
	[m_window_handle setHasShadow: m_has_shadow];
	if (!m_has_zoom_widget)
		[[m_window_handle standardWindowButton: NSWindowZoomButton] setEnabled: NO];
	[m_window_handle setAlphaValue: m_opacity];
	[m_window_handle setDocumentEdited: m_has_modified_mark];
	[m_window_handle setReleasedWhenClosed: NO];

	// OXT-Beyond: the system need not note what this window is like, to open it again the
	// next time the program starts. No stack was ever opened that way, and the note of each
	// window stayed until the program ended.
	[m_window_handle setRestorable: NO];
	
	[m_window_handle setCanBecomeKeyWindow: m_style != kOXTPlatformWindowStylePopUp && m_style != kOXTPlatformWindowStyleToolTip];

	// OXT-Beyond: a tooltip lets the mouse through to the window under it, as
	// macOS's own help tags do. It opens below the pointer (tooltip.cpp), so
	// a pointer moved down, to the next tile of a palette say, met the
	// tooltip's window first: the press went to the tooltip and not to the
	// control under it, and a drag of the Tools palette's tile below began
	// nowhere (seen in the everyday IDE tasks, quick-start-dropped-shows).
	// No script sees the tooltip's window, which is the engine's own.
	if (m_style == kOXTPlatformWindowStyleToolTip)
		[m_window_handle setIgnoresMouseEvents: YES];
    
    // MW-2014-04-08: [[ Bug 12080 ]] Make sure we turn off automatic 'hiding on deactivate'.
    //   The engine handles this itself.
    [m_window_handle setHidesOnDeactivate: m_hides_on_suspend];
    
    // MERG-2015-10-11: [[ DocumentFilename ]] Set documentFilename.
    UpdateDocumentFilename();
}

void OXTMacPlatformWindow::DoSynchronize(void)
{
	// If we don't have a window handle at the moment, we have nothing to
	// synchronize.
	if (m_handle == nil)
		return;
	
	m_synchronizing = true;
	
	// COCOA-TODO: Sort out changes that affect window type (not needed at the moment
	//   since the engine recreates such).
	if (m_changes . style_changed)
	{
	}
	
	if (m_changes . opacity_changed)
		[m_window_handle setAlphaValue: m_opacity];
	
    if (m_changes . has_shadow_changed)
        [m_window_handle setHasShadow: m_has_shadow];
    
	if (m_changes . mask_changed || m_changes . is_opaque_changed)
	{
        // MW-2014-07-29: [ Bug 12997 ]] Make sure we invalidate the whole window when
        //   the mask changes.
        [[m_window_handle contentView] setNeedsDisplay: YES];
		bool t_is_opaque = m_is_opaque && m_mask == nil;
		[m_window_handle setOpaque: t_is_opaque];
		if (t_is_opaque)
			[m_window_handle setBackgroundColor: NSColor.windowBackgroundColor];
		else
			[m_window_handle setBackgroundColor: NSColor.clearColor];
		if (m_has_shadow)
			m_shadow_changed = true;
	}
	
    // MW-2014-08-14: [[ Bug 13016 ]] Ignore any changes to the window frame whilst user
    //   is moving / resizing otherwise bad things happen.
	if (m_changes . content_changed && ![m_delegate inUserReshape])
	{
		NSRect t_cocoa_content;
		OXTMacPlatformMapScreenOXTRectangleToNSRect(m_content, t_cocoa_content);
		
		NSRect t_cocoa_frame;
		t_cocoa_frame = [m_window_handle frameRectForContentRect: t_cocoa_content];
		
		// COCOA-TODO: At the moment force a re-display here to stop redraw artifacts.
		//   The engine will disable screen updates appropriately to ensure atomicity.
		[m_window_handle setFrame: t_cocoa_frame display: YES];

		// The new frame rect may be rejected or modified by the underlying NSWindow
		//   implementation, so query the new value and update m_content accordingly
		if (!NSEqualRects(t_cocoa_frame, m_window_handle.frame))
		{
			NSRect t_new_cocoa_content;
			t_new_cocoa_content = [m_window_handle contentRectForFrameRect:m_window_handle.frame];

			OXTMacPlatformMapScreenNSRectToOXTRectangle(t_new_cocoa_content, m_content);
		}
	}
	
	if (m_changes . title_changed)
		[m_window_handle setTitle: m_title != nil ? OXTStringConvertToAutoreleasedNSString(m_title) : @""];
	
	if (m_changes . has_modified_mark_changed)
		[m_window_handle setDocumentEdited: m_has_modified_mark];
	
	if (m_changes . use_live_resizing_changed)
		;
	
    // MW-2014-04-08: [[ Bug 12073 ]] If the cursor has changed, make sure we try to
    //   update it - should this window be the mouse window.
    if (m_changes . cursor_changed)
        OXTMacPlatformHandleMouseCursorChange(this);
    
    // MW-2014-04-23: [[ Bug 12080 ]] Sync hidesOnSuspend.
    if (m_changes . hides_on_suspend_changed)
        [m_window_handle setHidesOnDeactivate: m_hides_on_suspend];
    
    // MERG-2014-06-02: [[ IgnoreMouseEvents ]] Sync ignoreMouseEvents.
    if (m_changes . ignore_mouse_events_changed)
        [m_window_handle setIgnoresMouseEvents: m_ignore_mouse_events];
    
    if (m_changes . document_filename_changed)
    {
        UpdateDocumentFilename();
    }
    
    m_synchronizing = false;
}

bool OXTMacPlatformWindow::DoSetProperty(OXTPlatformWindowProperty p_property, OXTPlatformPropertyType p_type, const void *value)
{
	return false;
}

bool OXTMacPlatformWindow::DoGetProperty(OXTPlatformWindowProperty p_property, OXTPlatformPropertyType p_type, void *r_value)
{
	switch(p_property)
	{
		case kOXTPlatformWindowPropertySystemId:
			assert(p_type == kOXTPlatformPropertyTypeUInt32);
            // MW-2014-04-30: [[ Bug 12328 ]] If we don't have a handle yet make sure we create one.
            if (m_window_handle == nil)
                RealizeAndNotify();
			*(uint32_t *)r_value = m_window_handle != nil ? [m_window_handle windowNumber] : 0;
			return true;
			
		case kOXTPlatformWindowPropertySystemHandle:
			assert(p_type == kOXTPlatformPropertyTypePointer);
			// MW-2014-04-30: [[ Bug 12328 ]] If we don't have a handle yet make sure we create one.
			if (m_window_handle == nil)
				RealizeAndNotify();
			*(void**)r_value = m_window_handle;
			return true;
		
		default:
			return false;
	}
}

void OXTMacPlatformWindow::DoShow(void)
{
	if (m_style == kOXTPlatformWindowStyleDialog)
		OXTMacPlatformBeginModalSession(this);
	else if (m_style == kOXTPlatformWindowStylePopUp)
    {
        [m_panel_handle popupAndMonitor];
    }
	else
	{
		[m_view setNeedsDisplay: YES];
        // MW-2014-07-24: [[ Bug 12720 ]] We must not change focus if inside a focus/unfocus event
        //   as it seems to confuse Cocoa.
        if (s_inside_focus_event)
            [m_window_handle orderFront: nil];
        else
            [m_window_handle makeKeyAndOrderFront: nil];

        // Ensure the backdrop (if active) is pushed behind this newly shown
        // window.  Without this, new windows can appear beneath the backdrop
        // because SyncBackdrop is otherwise only triggered by user clicks.
        OXTMacPlatformSyncBackdrop();
	}
}

void OXTMacPlatformWindow::DoShowAsSheet(OXTPlatformWindowRef p_parent)
{
	if (p_parent == nil)
		return;
	
	OXTMacPlatformWindow *t_parent;
	t_parent = (OXTMacPlatformWindow *)p_parent;
	
	if (t_parent -> m_has_sheet)
	{
		m_is_visible = false;
		OXTPlatformCallbackSendWindowClose(this);
		return;
	}

	m_parent = t_parent;
	m_parent -> Retain();
	((OXTMacPlatformWindow *)m_parent) -> m_has_sheet = true;
	
	s_showing_sheet = true;
	[t_parent -> m_window_handle beginSheet: m_window_handle completionHandler: nil];
}

void OXTMacPlatformWindow::DoHide(void)
{
	s_hiding = true;
	
	// A hidden window gets no drawRect, so a deferred draw still pending
	// would never sync (see FlushPendingDraws); drop it with the window.
	m_waiting_for_draw = false;
	m_has_pending_draw = false;
	
	if (m_parent != nil)
	{
		[NSApp endSheet: m_window_handle];
		[m_window_handle orderOut: nil];
		((OXTMacPlatformWindow *)m_parent) -> m_has_sheet = false;
		m_parent -> Release();
		m_parent = nil;
		s_showing_sheet = false;
	}
	else if (m_style == kOXTPlatformWindowStyleDialog)
	{
		OXTMacPlatformEndModalSession(this);
		[m_window_handle orderOut: nil];
	}
    else if (m_style == kOXTPlatformWindowStylePopUp)
    {
        [m_panel_handle popupWindowClosed: nil];
        [m_window_handle orderOut: nil];
    }
	else
	{
		// Unset the parent window to make sure things don't propagate.
		if ([m_window_handle parentWindow] != nil)
			[[m_window_handle parentWindow] removeChildWindow: m_window_handle];
	
		// CW-2015-09-21: [[ Bug 15979 ]] Call close instead of orderOut here to properly close
		// windows that have been iconified.
		[m_window_handle close];
	}
	
	OXTMacPlatformWindow *t_window_losing_focus = s_hiding_unfocused;
	s_hiding_unfocused = nil;
	OXTMacPlatformWindow *t_window_gaining_focus = s_hiding_focused;
	s_hiding_focused = nil;
	s_hiding = false;
	if (t_window_losing_focus)
	{
		t_window_losing_focus->HandleUnfocus();
		t_window_losing_focus->Release();
	}
	if (t_window_gaining_focus)
	{
		t_window_gaining_focus->HandleFocus();
		t_window_gaining_focus->Release();
	}
	
	OXTMacPlatformHandleMouseAfterWindowHidden();
}

void OXTMacPlatformWindow::DoFocus(void)
{
    // MW-2014-07-24: [[ Bug 12720 ]] We must not change focus if inside a focus/unfocus event
    //   as it seems to confuse Cocoa.
    if (!s_inside_focus_event)
        [m_window_handle makeKeyWindow];
}

void OXTMacPlatformWindow::DoRaise(void)
{
	[m_window_handle orderFront: nil];
}

static uint32_t s_rect_count = 0;
bool OXTMacDoUpdateRegionCallback(void *p_context, const OXTRectangle &p_rect)
{
	OXTWindowView *t_view = static_cast<OXTWindowView*>(p_context);
	[t_view setNeedsDisplayInRect: [t_view mapOXTRectangleToNSRect: p_rect]];
	
	return true;
}

void OXTMacPlatformHandleDrawSync(NSWindow *window)
{
	/* NOOP */
}

void OXTMacPlatformWindow::DrawSync()
{
	if (!m_waiting_for_draw)
		return;
	
	m_waiting_for_draw = false;
	m_has_pending_draw = false;
	// Send event to break wait in NSApp::nextEventMatchingMask (if FlushPendingDraws is waiting)
	OXTMacPlatformSyncUpdateAfterDraw(m_window_handle.windowNumber);
}

void OXTMacPlatformWindow::FlushPendingDraws(void)
{
	// Only flush if we're on Big Sur+ and have a pending draw
	if (OXTOSVersionGetCurrent() < OXTOSVersionMake(10,16,0))
		return;
		
	if (!m_has_pending_draw || !m_waiting_for_draw)
		return;
	
	// A window hidden or closed before its deferred draw arrived never gets
	// drawRect, so DrawSync never clears m_waiting_for_draw, and the loop
	// below would spin forever: the engine sat idle in it at every wait and
	// the IDE's start-up never finished (the Mac CI's start-up stalls, most
	// often once the Tools palette drawn and then hidden at launch became
	// the default). Such a window has nothing left to show, so drop its
	// pending draw.
	if (m_window_handle == nil || ![m_window_handle isVisible])
	{
		m_waiting_for_draw = false;
		m_has_pending_draw = false;
		return;
	}
	
	// Wait for the pending draw to complete (same logic as old DoUpdate),
	// but not without end: AppKit may skip or postpone the draw of a window
	// that is still visible (occluded, mid-animation), and a draw that comes
	// later shows just the same; only the wait for it is given up.
	if (OXTMacPlatformIsEventCheckingEnabled() && !s_inside_focus_event)
	{
		NSDate *t_deadline = [NSDate dateWithTimeIntervalSinceNow: 0.5];
		NSMutableArray *t_popped_events = [[NSMutableArray alloc] init];
		while (m_waiting_for_draw)
		{
			if ([t_deadline timeIntervalSinceNow] <= 0)
			{
				m_waiting_for_draw = false;
				break;
			}
			
			NSEvent *t_event;
			t_event = [NSApp nextEventMatchingMask: NSEventMaskApplicationDefined
										 untilDate: [NSDate dateWithTimeIntervalSinceNow: 0.02]
											inMode: NSEventTrackingRunLoopMode
										   dequeue: YES];
			if (t_event != nil && !OXTMacPlatformIsDrawSyncEvent(t_event))
				[t_popped_events addObject:t_event];
			t_event = nil;
		}
		while (t_popped_events.count > 0)
		{
			[NSApp postEvent:t_popped_events.lastObject atStart:YES];
			[t_popped_events removeLastObject];
		}
		[t_popped_events release];
	}
	
	m_has_pending_draw = false;
}

void OXTMacPlatformWindow::DoUpdate(void)
{
	// If the shadow has changed (due to the mask changing) we must disable
	// screen updates otherwise we get a flicker.
	// IM-2015-02-23: [[ WidgetPopup ]] Assume shadow changes when redrawing a non-opaque widget
	bool t_shadow_changed;
	t_shadow_changed = (m_shadow_changed || !m_is_opaque) && m_has_shadow;
	
	if (t_shadow_changed)
		OXTMacDisableScreenUpdates();
	
	// Mark the bounding box of the dirty region for needing display.
	// COCOA-TODO: Make display update more specific.
	s_rect_count = 0;
	m_waiting_for_draw = true;
	OXTRegionForEachRect(m_dirty_region, OXTMacDoUpdateRegionCallback, m_view);
	
	if (OXTOSVersionGetCurrent() >= OXTOSVersionMake(10,16,0))
	{
		// PERFORMANCE FIX: Don't wait synchronously for the draw to complete.
		// Instead, just trigger the redraw and continue execution.
		// The OS will handle the actual screen update asynchronously.
		// This avoids the 60 FPS throttling that was causing slowdowns.
		
		// Mark that we have a pending draw
		m_has_pending_draw = true;
		
		// Trigger the runloop briefly to start the draw process, but don't wait for completion
		if (OXTMacPlatformIsEventCheckingEnabled() && !s_inside_focus_event)
		{
			[[NSRunLoop currentRunLoop] runMode:NSEventTrackingRunLoopMode 
									 beforeDate:[NSDate dateWithTimeIntervalSinceNow:0.001]];
		}
		
		// Don't set m_waiting_for_draw = false here
		// Let DrawSync() handle it when the draw actually completes
	}
	else
	{
		m_waiting_for_draw = false;
		// Use displayIfNeeded to trigger a redraw
		[m_view displayIfNeeded];
	}

	// Re-enable screen updates if needed.
	if (t_shadow_changed)
    {
        // MW-2014-06-11: [[ Bug 12495 ]] Turn the shadow off and on to force recaching.
        [m_window_handle setHasShadow: NO];
        [m_window_handle setHasShadow: YES];
		OXTMacEnableScreenUpdates();
    }
}

void OXTMacPlatformWindow::DoIconify(void)
{
	[m_window_handle miniaturize: nil];
}

void OXTMacPlatformWindow::DoUniconify(void)
{
	[m_window_handle deminiaturize: nil];
}

void OXTMacPlatformWindow::DoConfigureTextInput(void)
{
}

void OXTMacPlatformWindow::DoResetTextInput(void)
{
	[[GetView() inputContext] discardMarkedText];
}

void OXTMacPlatformWindow::DoMapContentRectToFrameRect(OXTRectangle p_content, OXTRectangle& r_frame)
{
	// This method must work for the potentially unapplied property changes
	// and when the window has not been created - thus we use the NSWindow
	// class method.
	
	// Compute the window style.
	NSUInteger t_window_style;
	ComputeCocoaStyle(t_window_style);
	
	// Map the content rect to cocoa coord system.
	NSRect t_cocoa_content;
	OXTMacPlatformMapScreenOXTRectangleToNSRect(p_content, t_cocoa_content);
	
	// Consult the window class to transform the rect.
	NSRect t_cocoa_frame;
	t_cocoa_frame = [NSWindow frameRectForContentRect: t_cocoa_content styleMask: t_window_style];
	
	// Map the rect from the cocoa coord system.
	OXTMacPlatformMapScreenNSRectToOXTRectangle(t_cocoa_frame, r_frame);
}

void OXTMacPlatformWindow::DoMapFrameRectToContentRect(OXTRectangle p_frame, OXTRectangle& r_content)
{
	// This method must work for the potentially unapplied property changes
	// and when the window has not been created - thus we use the NSWindow
	// class method.
	
	NSUInteger t_window_style;
	ComputeCocoaStyle(t_window_style);
	
	NSRect t_cocoa_frame;
	OXTMacPlatformMapScreenOXTRectangleToNSRect(p_frame, t_cocoa_frame);
	
	NSRect t_cocoa_content;
	t_cocoa_content = [NSWindow contentRectForFrameRect: t_cocoa_frame styleMask: t_window_style];
	
	OXTMacPlatformMapScreenNSRectToOXTRectangle(t_cocoa_content, r_content);
}

////////////////////////////////////////////////////////////////////////////////

void OXTMacPlatformWindow::ComputeCocoaStyle(NSUInteger& r_cocoa_style)
{
	NSUInteger t_window_style;
	t_window_style = NSWindowStyleMaskBorderless;
	if (m_has_title_widget)
		t_window_style |= NSWindowStyleMaskTitled;
	if (m_has_close_widget)
		t_window_style |= NSWindowStyleMaskClosable;
	if (m_has_collapse_widget)
		t_window_style |= NSWindowStyleMaskMiniaturizable;
	if (m_has_size_widget)
		t_window_style |= NSWindowStyleMaskResizable;
	if (m_style == kOXTPlatformWindowStylePalette)
		t_window_style |= NSWindowStyleMaskUtilityWindow;
	r_cocoa_style = t_window_style;
}

// MERG-2015-10-11: [[ DocumentFilename ]] Set documentFilename.
void OXTMacPlatformWindow::UpdateDocumentFilename(void)
{
    OXTStringRef t_native_filename;
    
    NSString * t_represented_filename;
    t_represented_filename = nil;
    
    if (!OXTStringIsEmpty(m_document_filename) && OXTS_pathtonative(m_document_filename, t_native_filename))
    {
        t_represented_filename = OXTStringConvertToAutoreleasedNSString(t_native_filename);
    }
    else
        t_represented_filename = @"";
    
    // It appears setRepresentedFilename can't be set to nil
    [m_window_handle setRepresentedFilename: t_represented_filename];
}

////////////////////////////////////////////////////////////////////////////////

static bool OXTAlphaToCGImageNoCopy(const OXTGRaster &p_alpha, CGImageRef &r_image)
{
	bool t_success = true;
	
	CGImageRef t_image = nil;
	CGColorSpaceRef t_colorspace = nil;
	CFDataRef t_data = nil;
	CGDataProviderRef t_dp = nil;
	
	if (t_success)
		t_success = nil != (t_data = CFDataCreateWithBytesNoCopy(kCFAllocatorDefault, (UInt8*)p_alpha.pixels, p_alpha.stride *  p_alpha.height, kCFAllocatorNull));
	
	if (t_success)
		t_success = nil != (t_dp = CGDataProviderCreateWithCFData(t_data));
	
	if (t_success)
		t_success = nil != (t_colorspace = CGColorSpaceCreateDeviceGray());
	
	if (t_success)
		t_success = nil != (t_image = CGImageCreate(p_alpha.width, p_alpha.height, 8, 8, p_alpha.stride, t_colorspace, kCGImageAlphaNone, t_dp, nil, false, kCGRenderingIntentDefault));
	
	CGColorSpaceRelease(t_colorspace);
	CGDataProviderRelease(t_dp);
	CFRelease(t_data);
	
	if (t_success)
		r_image = t_image;
	
	return t_success;
}

void OXTPlatformWindowMaskCreateWithAlphaAndRelease(int32_t p_width, int32_t p_height, int32_t p_stride, void *p_bits, OXTPlatformWindowMaskRef& r_mask)
{
	OXTMacPlatformWindowMask *t_mask;
	t_mask = nil;
	
	bool t_success;
	t_success = OXTMemoryNew(t_mask);
	
	if (t_success)
	{
		t_mask->references = 1;
		
		t_mask->mask.pixels = p_bits;
		t_mask->mask.stride = p_stride;
		t_mask->mask.width = p_width;
		t_mask->mask.height = p_height;
		t_mask->mask.format = kOXTGRasterFormat_A;
		
		t_success = OXTAlphaToCGImageNoCopy(t_mask->mask, t_mask->cg_mask);
	}
	
	if (t_success)
		r_mask = (OXTPlatformWindowMaskRef)t_mask;
	else
	{
		OXTPlatformWindowMaskRelease((OXTPlatformWindowMaskRef)t_mask);
		r_mask = nil;
	}
}

void OXTPlatformWindowMaskRetain(OXTPlatformWindowMaskRef p_mask)
{
	if (p_mask == nil)
		return;
	
	OXTMacPlatformWindowMask *t_mask;
	t_mask = (OXTMacPlatformWindowMask*)p_mask;
	
	t_mask->references++;
}

void OXTPlatformWindowMaskRelease(OXTPlatformWindowMaskRef p_mask)
{
	if (p_mask == nil)
		return;

	OXTMacPlatformWindowMask *t_mask;
	t_mask = (OXTMacPlatformWindowMask*)p_mask;
	
	if (t_mask->references > 1)
	{
        // PM-2015-02-13: [[ Bug 14588 ]] Decrease ref count
		t_mask->references--;
		return;
	}
	
	CGImageRelease(t_mask->cg_mask);
	OXTMemoryDeallocate(t_mask->mask.pixels);
	
	OXTMemoryDelete(t_mask);
}

////////////////////////////////////////////////////////////////////////////////

static NSView *OXTMacPlatformFindView(OXTPlatformWindowRef p_window, uint32_t p_id)
{
	OXTMacPlatformWindow *t_window;
	t_window = (OXTMacPlatformWindow *)p_window;

	NSView *t_parent_view;
	t_parent_view = t_window -> GetView();

	if (p_id != 0)
	{
		NSArray *t_subviews;
		t_subviews = [t_parent_view subviews];
		for(uindex_t i = 0; i < [t_subviews count]; i++)
		{
			NSView *t_view;
			t_view = (NSView *)[t_subviews objectAtIndex: i];
			if ([t_view respondsToSelector:@selector(com_runrev_livecode_nativeViewId)])
				if ([t_view com_runrev_livecode_nativeViewId] == p_id)
					return t_view;
		}
	}
	
	return t_parent_view;
}

void OXTPlatformSwitchFocusToView(OXTPlatformWindowRef p_window, uint32_t p_id)
{
	NSView *t_view;
	t_view = OXTMacPlatformFindView(p_window, p_id);
	
	OXTMacPlatformWindow *t_window;
	t_window = (OXTMacPlatformWindow *)p_window;
	
	s_lock_responder_change = true;
	if ([t_view nextValidKeyView] != nil &&
		[[t_view nextValidKeyView] previousValidKeyView] != t_view)
		t_view = [t_view nextValidKeyView];
	
	/*if (![t_view canBecomeKeyView])
	{
		NSView *t_next_view;
		t_next_view = [t_view nextValidKeyView];
		if (t_next_view != nil)
			t_view = t_next_view;
	}*/
	[(OXTWindow *)(t_window -> GetHandle()) makeFirstResponder: t_view];
	s_lock_responder_change = false;
}

////////////////////////////////////////////////////////////////////////////////

void OXTMacPlatformCreateWindow(OXTPlatformWindowRef& r_window)
{
	r_window = new OXTMacPlatformWindow;
}

////////////////////////////////////////////////////////////////////////////////

//-- tperry 11th October 2025
// Update all open windows' appearances when system theme changes
void OXTMacPlatformUpdateAllWindowAppearances(void)
{
	// Iterate through all NSWindows in the application
	if (@available(macOS 10.14, *)) {
		NSAppearanceName t_appearance_name;
		if (OXTMacPlatformSystemStyleIsDark())
			t_appearance_name = NSAppearanceNameDarkAqua;
		else
			t_appearance_name = NSAppearanceNameAqua;
		
		NSAppearance *t_appearance = [NSAppearance appearanceNamed:t_appearance_name];
		
		//-- tperry 11th October 2025
		// Set application-wide appearance for system dialogs (Save, Open, Print, etc.)
		[NSApp setAppearance:t_appearance];
		
		// Update all application windows
		for (NSWindow *t_window in [NSApp windows]) {
			[t_window setAppearance:t_appearance];
		}
	}
}

////////////////////////////////////////////////////////////////////////////////

// Platform wrapper for flushing pending asynchronous draws
void OXTPlatformFlushWindowPendingDraws(OXTPlatformWindowRef p_window)
{
	// On Mac, flush any pending asynchronous draws
	static_cast<OXTMacPlatformWindow*>(p_window) -> FlushPendingDraws();
}

////////////////////////////////////////////////////////////////////////////////

