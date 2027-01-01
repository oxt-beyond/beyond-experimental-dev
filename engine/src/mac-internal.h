/* Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
   (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
   Seth Morrow (2026), Emily-Elizabeth Howard (2026) and Tom Perry (2026);
   its Git history and CHANGELOG.md say what changed. */

#ifndef __OXT_MAC_PLATFORM__
#define __OXT_MAC_PLATFORM__

#import <AppKit/NSColorPanel.h>

////////////////////////////////////////////////////////////////////////////////

class OXTMacPlatformWindow;
class OXTMacPlatformSurface;

////////////////////////////////////////////////////////////////////////////////

@interface OXTPendingAppleEvent: NSObject
{
    AppleEvent m_event;
    AppleEvent m_reply;
}

- (id)initWithEvent: (const AppleEvent *)event andReply: (AppleEvent *)reply;
- (void)dealloc;

@end


@interface OXTApplicationDelegate: NSObject<NSApplicationDelegate>
{
	int m_argc;
	OXTStringRef *m_argv;
	OXTStringRef *m_envp;
    
    bool m_explicit_quit : 1;
    bool m_running : 1;
    
    NSMutableArray *m_pending_apple_events;
}

- (id)initWithArgc: (int)argc argv: (OXTStringRef *)argv envp: (OXTStringRef *)envp;

// Platform init / finit.
- (void)initializeModules;
- (void)finalizeModules;

// Shutdown and reopening handling
- (NSApplicationTerminateReply)applicationShouldTerminate:(NSApplication *)sender;
- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication *)sender;
- (BOOL)applicationShouldHandleReopen:(NSApplication *)sender hasVisibleWindows:(BOOL)flag;

// File opening related requests.
- (BOOL)application:(NSApplication *)sender openFile:(NSString *)filename;
- (void)application:(NSApplication *)sender openFiles:(NSArray *)filenames;
- (BOOL)application:(NSApplication *)sender openTempFile:(NSString *)filename;
- (BOOL)applicationShouldOpenUntitledFile:(NSApplication *)sender;
- (BOOL)applicationOpenUntitledFile:(NSApplication *)sender;
- (BOOL)application:(id)sender openFileWithoutUI:(NSString *)filename;

// Printing handling
// DEPRECATED - (BOOL)application:(NSApplication *)sender printFile:(NSString *)filename;
- (NSApplicationPrintReply)application:(NSApplication *)application printFiles:(NSArray *)fileNames withSettings:(NSDictionary *)printSettings showPrintPanels:(BOOL)showPrintPanels;

// Dock menu handling.
- (NSMenu *)applicationDockMenu:(NSApplication *)sender;

- (void)applicationWillFinishLaunching:(NSNotification *)notification;
- (void)applicationDidFinishLaunching:(NSNotification *)notification;
- (void)applicationWillHide:(NSNotification *)notification;
- (void)applicationDidHide:(NSNotification *)notification;
- (void)applicationWillUnhide:(NSNotification *)notification;
- (void)applicationDidUnhide:(NSNotification *)notification;
- (void)applicationWillBecomeActive:(NSNotification *)notification;
- (void)applicationDidBecomeActive:(NSNotification *)notification;
- (void)applicationWillResignActive:(NSNotification *)notification;
- (void)applicationDidResignActive:(NSNotification *)notification;
- (void)applicationWillUpdate:(NSNotification *)notification;
- (void)applicationDidUpdate:(NSNotification *)notification;
- (void)applicationWillTerminate:(NSNotification *)notification;
- (void)applicationDidChangeScreenParameters:(NSNotification *)notification;

- (NSError *)application:(NSApplication *)application willPresentError:(NSError *)error;

@end


////////////////////////////////////////////////////////////////////////////////

// The subtypes of the events that the engine sends to itself
enum
{
	kOXTMacPlatformBreakEvent = 0,
	kOXTMacPlatformMouseSyncEvent = 1,
	kOXTMacPlatformDrawSyncEvent = 2,
	kOXTMacPlatformMouseResyncEvent = 3,
};

// MW-2014-04-22: [[ Bug 12259 ]] Override sendEvent so that we always get a chance
//   at the MouseSync event.
@interface OXTApplication: NSApplication

- (void)sendEvent:(NSEvent *)event;

@end

@protocol OXTMovingFrame <NSObject>

- (NSRect)movingFrame;
- (void)setMovingFrame:(NSRect)p_moving_frame;

@end

// Whether a person's keys can go to the window is for the engine to say
@protocol OXTKeyWindowChoice <NSObject>

- (void)setCanBecomeKeyWindow: (BOOL)value;

@end

@interface OXTWindow: NSWindow <OXTMovingFrame, OXTKeyWindowChoice>
{
	bool m_can_become_key : 1;
    NSRect m_moving_frame;
}

- (id)initWithContentRect:(NSRect)contentRect styleMask:(NSUInteger)windowStyle backing:(NSBackingStoreType)bufferingType defer:(BOOL)deferCreation;

- (BOOL)canBecomeKeyWindow;
- (BOOL)makeFirstResponder: (NSResponder *)responder;

// MW-2014-04-23: [[ Bug 12270 ]] Override so we can stop constraining.
- (NSRect)constrainFrameRect: (NSRect)frameRect toScreen: (NSScreen *)screen;

@end

void OXTMacPlatformWindowWindowMoved(NSWindow *p_self, OXTPlatformWindowRef p_window);

@interface OXTPanel: NSPanel <OXTMovingFrame, OXTKeyWindowChoice>
{
	bool m_can_become_key : 1;
    bool m_is_popup : 1;
    id m_monitor;
    NSRect m_moving_frame;
}

- (void)dealloc;

- (BOOL)canBecomeKeyWindow;
- (BOOL)makeFirstResponder: (NSResponder *)responder;

// MW-2014-04-23: [[ Bug 12270 ]] Override so we can stop constraining.
- (NSRect)constrainFrameRect: (NSRect)frameRect toScreen: (NSScreen *)screen;

// A panel that is a popup closes when the mouse is pressed outside it
- (void)popupAndMonitor;
- (void)popupWindowClosed: (NSNotification *)notification;
- (bool)isPopupWindow;

@end

bool OXTMacPlatformApplicationSendEvent(NSEvent *p_event);
bool OXTMacPlatformApplicationWindowIsMoving(OXTPlatformWindowRef p_window);
void OXTMacPlatformApplicationWindowStartedMoving(OXTPlatformWindowRef p_window);
void OXTMacPlatformApplicationWindowStoppedMoving(OXTPlatformWindowRef p_window);
void OXTMacPlatformApplicationBecomePseudoModalFor(NSWindow *p_window);
NSWindow *OXTMacPlatformApplicationPseudoModalFor(void);

////////////////////////////////////////////////////////////////////////////////

// SN-2014-12-05: [[ Bug 14019 ]] Interface declaration moved to be available from mac-menu.mm

// SN-2014-10-20: [[ Bug 13628 ]] ColorDelegate to react when the colour picker window is closed
@interface OXTColorPanelDelegate: NSObject<NSWindowDelegate>
{
    NSButton *mCancelButton;
    NSButton *mOkButton;
    NSView   *mColorPickerView;
    NSView   *mUpdatedView;
    NSColorPanel *mColorPanel;
    
    OXTPlatformDialogResult mResult;
    OXTColor mColorPicked;
	id eventMonitor;
}

-(id)   initWithColorPanel: (NSColorPanel*)p_panel
               contentView: (NSView*) p_view;
-(void) dealloc;
-(void) windowDidBecomeKey:(NSNotification *)notification;
-(void) windowWillClose: (NSNotification *)notification;
-(void) windowDidResize:(NSNotification *)notification;
-(void) getColor;
//-(void) changeColor:(id)sender;
-(void) pickerCancelClicked;
-(void) pickerOkClicked;
-(void) processEscKeyDown;
-(void) relayout;

@end


////////////////////////////////////////////////////////////////////////////////

@interface OXTWindowDelegate: NSObject<NSWindowDelegate>
{
	OXTMacPlatformWindow *m_window;
    
    // MW-2014-04-23: [[ Bug 12270 ]] If true the size / position of the window is
    //   being changed by the user.
    bool m_user_reshape : 1;
}

//////////

- (id)initWithPlatformWindow: (OXTMacPlatformWindow *)window;
- (void)dealloc;

- (OXTMacPlatformWindow *)platformWindow;

// MW-2014-04-23: [[ Bug 12270 ]] Returns the value of 'm_user_reshape'
- (bool)inUserReshape;

- (void)windowMoveFinished;

//////////

- (BOOL)windowShouldClose:(id)sender;

- (NSSize)windowWillResize:(NSWindow *)sender toSize:(NSSize)frameSize;

- (void)windowWillMove:(NSNotification *)notification;
- (void)windowDidMove:(NSNotification *)notification;

- (void)windowWillStartLiveResize:(NSNotification *)notification;
- (void)windowDidEndLiveResize:(NSNotification *)notification;

- (void)windowDidMiniaturize:(NSNotification *)notification;
- (void)windowDidDeminiaturize:(NSNotification *)notification;

- (void)windowDidBecomeKey:(NSNotification *)notification;
- (void)windowDidResignKey:(NSNotification *)notification;

- (void)windowDidChangeBackingProperties:(NSNotification *)notification;

//////////

- (void)viewFocusSwitched: (uint32_t)id;

@end


////////////////////////////////////////////////////////////////////////////////

// The view of an external (that of revBrowser) answers to this. No view of the
// engine does, so ask with respondsToSelector: first.
@interface NSView (OXTExternalView)

- (uintptr_t)com_runrev_livecode_nativeViewId;

@end

////////////////////////////////////////////////////////////////////////////////

@interface OXTWindowContainerView: NSView
{
    OXTMacPlatformWindow *m_window;
}

- (id)initWithPlatformWindow:(OXTMacPlatformWindow *)window;

// Forget the platform window: its destructor calls this, since the view can
// outlive it (see OXTMacPlatformWindow::~OXTMacPlatformWindow).
- (void)detachPlatformWindow;

- (void)setFrameSize: (NSSize)size;

@end


@interface OXTWindowView: NSView
{
    OXTMacPlatformWindow *m_window;
    
	NSTrackingArea *m_tracking_area;
    
    // The last event that was passed to the IME.
	NSEvent *m_input_method_event;
    // Whether to pass events through the IME or not.
    bool m_use_input_method : 1;
    
	NSDragOperation m_allowed_drag_operations;
	// What was done with what was dragged from here last
	NSDragOperation m_drag_operation;
}

- (id)initWithPlatformWindow:(OXTMacPlatformWindow *)window;
- (void)dealloc;

// Forget the platform window: its destructor calls this, since the view can
// outlive it (see OXTMacPlatformWindow::~OXTMacPlatformWindow). Every method
// then does nothing, and the view stops being a text input client.
- (void)detachPlatformWindow;
- (OXTMacPlatformWindow *)platformWindow;
- (NSTextInputContext *)inputContext;

- (void)updateTrackingAreas;

- (BOOL)isFlipped;

- (BOOL)canBecomeKeyView;

- (BOOL)acceptsFirstMouse:(NSEvent *)theEvent;
- (BOOL)acceptsFirstResponder;
- (BOOL)becomeFirstResponder;
- (BOOL)resignFirstResponder;

- (void)undo:(id)sender;
- (void)redo:(id)sender;
- (void)cut:(id)sender;
- (void)copy:(id)sender;
- (void)paste:(id)sender;
- (void)selectAll:(id)sender;
- (void)delete:(id)sender;

//////////

- (BOOL)wantsPeriodicDraggingUpdates;
- (NSDragOperation)draggingEntered: (id<NSDraggingInfo>)sender;
- (void)draggingExited: (id<NSDraggingInfo>)sender;
- (NSDragOperation)draggingUpdated: (id<NSDraggingInfo>)sender;

- (BOOL)performDragOperation: (id<NSDraggingInfo>)sender;
- (BOOL)prepareForDragOperation: (id<NSDraggingInfo>)sender;
- (void)concludeDragOperation:(id<NSDraggingInfo>)sender;

//////////

- (BOOL)shouldDelayWindowOrderingForEvent: (NSEvent *)event;
- (NSDragOperation)draggingSourceOperationMaskForLocal: (BOOL)isLocal;
- (BOOL)ignoreModifierKeysWhileDragging;
- (void)draggedImage:(NSImage *)image beganAt:(NSPoint)point;
- (void)draggedImage:(NSImage *)image movedTo:(NSPoint)point;
- (void)draggedImage:(NSImage *)image endedAt:(NSPoint)point operation:(NSDragOperation)operation;
- (NSDragOperation)dragImage:(NSImage *)image offset:(NSSize)offset allowing:(NSDragOperation)operations pasteboard:(NSPasteboard *)pboard;

//////////

- (void)handleAction:(SEL)selector with:(id)sender;

//////////

- (void)setFrameSize: (NSSize)size;
- (void)drawRect: (NSRect)dirtyRect;

//////////

- (OXTRectangle)mapNSRectToOXTRectangle: (NSRect)r;
- (NSRect)mapOXTRectangleToNSRect: (OXTRectangle)r;

- (OXTPoint)mapNSPointToOXTPoint: (NSPoint)r;
- (NSPoint)mapOXTPointToNSPoint: (OXTPoint)r;

@end

// (mac-mouse.mm)
@interface OXTWindowView (Mouse)

- (void)mouseDown: (NSEvent *)event;
- (void)mouseUp: (NSEvent *)event;
- (void)mouseMoved: (NSEvent *)event;
- (void)mouseDragged: (NSEvent *)event;

- (void)rightMouseDown: (NSEvent *)event;
- (void)rightMouseUp: (NSEvent *)event;
- (void)rightMouseMoved: (NSEvent *)event;
- (void)rightMouseDragged: (NSEvent *)event;

- (void)otherMouseDown: (NSEvent *)event;
- (void)otherMouseUp: (NSEvent *)event;
- (void)otherMouseMoved: (NSEvent *)event;
- (void)otherMouseDragged: (NSEvent *)event;

- (void)mouseEntered: (NSEvent *)event;
- (void)mouseExited: (NSEvent *)event;

- (void)scrollWheel: (NSEvent *)event;

- (void)handleMouseMove: (NSEvent *)event;
- (void)handleMousePress: (NSEvent *)event isDown: (BOOL)pressed;

@end

// (mac-keyboard.mm)
@interface OXTWindowView (Keyboard) <NSTextInputClient>

- (void)flagsChanged: (NSEvent *)event;

- (void)keyDown: (NSEvent *)event;
- (void)keyUp: (NSEvent *)event;

//////////

- (BOOL)useTextInput;

- (void)insertText:(id)aString replacementRange:(NSRange)replacementRange;
- (void)doCommandBySelector:(SEL)aSelector;
- (void)setMarkedText:(id)aString selectedRange:(NSRange)newSelection replacementRange:(NSRange)replacementRange;
- (void)unmarkText;
- (NSRange)selectedRange;
- (NSRange)markedRange;
- (BOOL)hasMarkedText;
- (NSAttributedString *)attributedSubstringForProposedRange:(NSRange)aRange actualRange:(NSRangePointer)actualRange;
- (NSArray*)validAttributesForMarkedText;
- (NSRect)firstRectForCharacterRange:(NSRange)aRange actualRange:(NSRangePointer)actualRange;
- (NSUInteger)characterIndexForPoint:(NSPoint)aPoint;

//////////

- (void)handleKeyPress: (NSEvent *)event isDown: (BOOL)pressed;

@end


////////////////////////////////////////////////////////////////////////////////

@interface OXTMenuDelegate: NSObject<NSMenuDelegate>
{
	OXTPlatformMenuRef m_menu;
}

//////////

- (id)initWithPlatformMenuRef: (OXTPlatformMenuRef)p_menu_ref;
- (void)dealloc;

//////////

- (OXTPlatformMenuRef)platformMenuRef;

//////////

- (void)menuNeedsUpdate: (NSMenu *)menu;
- (void)menuItemSelected: (id)sender;

- (BOOL)validateMenuItem: (NSMenuItem *)item;

- (BOOL)worksWhenModal;

- (BOOL)menuHasKeyEquivalent:(NSMenu *)menu forEvent:(NSEvent *)event target:(id *)target action:(SEL *)action;

@end


@interface OXTAppMenuDelegate: NSObject<NSMenuDelegate>

- (id)init;
- (void)dealloc;

- (void)shadowedMenuItemSelected:(NSString*)tag;
- (NSMenuItem *)findShadowedMenuItem: (NSString *)tag;

- (void)aboutMenuItemSelected: (id)sender;
- (void)preferencesMenuItemSelected: (id)sender;
// SN-2014-11-06: [[ Bug 13940 ]] Added declaration for quitMenuItemSelected
//  and quitApplicationSelected, the latter quitting the app straight.
- (void)quitMenuItemSelected: (id)sender;
- (void)quitApplicationSelected: (id)sender;

- (void)menuNeedsUpdate: (NSMenu *)menu;

- (BOOL)validateMenuItem: (NSMenuItem *)item;

- (BOOL)menuHasKeyEquivalent:(NSMenu *)menu forEvent:(NSEvent *)event target:(id *)target action:(SEL *)action;

@end


////////////////////////////////////////////////////////////////////////////////

// MM-2014-07-31: [[ ThreadedRendering ]] Updated to use the new platform surface API.
class OXTMacPlatformSurface: public OXTPlatformSurface
{
public:
	OXTMacPlatformSurface(OXTMacPlatformWindow *window, CGContextRef cg_context, OXTGRegionRef update_rgn);
	~OXTMacPlatformSurface(void);
	
	virtual bool LockGraphics(OXTGIntegerRectangle area, OXTGContextRef& r_context, OXTGRaster &r_raster);
	virtual void UnlockGraphics(OXTGIntegerRectangle area, OXTGContextRef context, OXTGRaster &raster);
	
	virtual bool LockPixels(OXTGIntegerRectangle area, OXTGRaster& r_raster, OXTGIntegerRectangle &r_locked_area);
	virtual void UnlockPixels(OXTGIntegerRectangle area, OXTGRaster& raster);
	
	virtual bool LockSystemContext(void*& r_context);
	virtual void UnlockSystemContext(void);
	
	virtual bool Composite(OXTGRectangle dst_rect, OXTGImageRef src_image, OXTGRectangle src_rect, OXTGFloat opacity, OXTGBlendMode blend);
	
	virtual OXTGFloat GetBackingScaleFactor(void);
	   
private:
    void Lock(void);
	void Unlock(void);
	
	// IM-2014-10-03: [[ Bug 13432 ]] Convenience method to clear context and clip to the window mask
	void ApplyMaskToCGContext(void);
    
	OXTMacPlatformWindow *m_window;
	CGContextRef m_cg_context;
	OXTGRegionRef m_update_rgn;
    
    OXTGRaster m_raster;
	
	bool m_cg_context_first_lock;
	
	bool m_opaque;
};

////////////////////////////////////////////////////////////////////////////////

class OXTMacPlatformWindow: public OXTPlatformWindow
{
public:
	OXTMacPlatformWindow(void);
	virtual ~OXTMacPlatformWindow(void);

	OXTWindowView *GetView(void);
    OXTWindowContainerView *GetContainerView(void);
    
	id GetHandle(void);
	
    bool IsSynchronizing(void);
    
	void ProcessCloseRequest(void);
	void ProcessDidMove(void);
	void ProcessDidResize(void);
	void ProcessWillMiniaturize(void);
	void ProcessDidMiniaturize(void);
	void ProcessDidDeminiaturize(void);
	void ProcessDidBecomeKey(void);
	void ProcessDidResignKey(void);
	
	void ProcessMouseMove(NSPoint location);
	void ProcessMousePress(NSInteger button, bool is_down);
	void ProcessMouseScroll(CGFloat dx, CGFloat dy);
	
    // SN-2014-07-11: [[ Bug 12747 ]] Shortcuts: the uncomment script shortcut cmd _ does not work
    // Changed parameters order to follow *KeyDown functions consistency
	void ProcessKeyDown(OXTPlatformKeyCode key_code, codepoint_t mapped_char, codepoint_t unmapped_char);
	void ProcessKeyUp(OXTPlatformKeyCode key_code, codepoint_t mapped_char, codepoint_t unmapped_char);
	// OXT-Beyond: a modifier key pressed or let go of alone (modifierRawKeys)
	void ProcessModifierKey(OXTPlatformKeyCode key_code, bool is_down);
    
	void MapOXTPointToNSPoint(OXTPoint location, NSPoint& r_ns_location);
	void MapNSPointToOXTPoint(NSPoint location, OXTPoint& r_mc_location);
	
	void MapNSRectToOXTRectangle(NSRect rect, OXTRectangle& r_mc_rect);
	
	// IM-2015-01-30: [[ Bug 14140 ]] Locking the frame will prevent the window from being moved or resized
	void SetFrameLocked(bool p_locked);
	
	void DrawSync(void);
	
protected:
	virtual void DoRealize(void);
	virtual void DoSynchronize(void);
	
	virtual bool DoSetProperty(OXTPlatformWindowProperty property, OXTPlatformPropertyType type, const void *value);
	virtual bool DoGetProperty(OXTPlatformWindowProperty property, OXTPlatformPropertyType type, void *r_value);
	
	virtual void DoShow(void);
	virtual void DoShowAsSheet(OXTPlatformWindowRef parent);
	virtual void DoHide(void);
	virtual void DoFocus(void);
	virtual void DoRaise(void);
	virtual void DoUpdate(void);
	virtual void DoIconify(void);
	virtual void DoUniconify(void);
	
	virtual void DoConfigureTextInput(void);
	virtual void DoResetTextInput(void);
	
public:
	// Flush any pending asynchronous screen updates (wait for completion)
	void FlushPendingDraws(void);
	
	virtual void DoMapContentRectToFrameRect(OXTRectangle content, OXTRectangle& r_frame);
	virtual void DoMapFrameRectToContentRect(OXTRectangle frame, OXTRectangle& r_content);
	
private:
	// Compute the Cocoa window style from the window's current properties.
	void ComputeCocoaStyle(NSUInteger& r_window_style);
    // MERG-2015-10-11: [[ DocumentFilename ]] Set documentFilename.
    void UpdateDocumentFilename(void);
    
	// The window delegate object.
	OXTWindowDelegate *m_delegate;
	
	// The window container view.
	OXTWindowContainerView *m_container_view;
	
    // The window's content view.
    OXTWindowView *m_view;
	
	struct
	{
		// When the mask changes and the window has a shadow we have to
		// explicitly invalidate when updating. If this is true, the Update()
		// method will ensure this is done.
		bool m_shadow_changed : 1;
		
		// When set to true, the window's properties are being synced. This
		// stops events being propagated for state changes caused by script.
		bool m_synchronizing : 1;
		
		// When set to true, the window has a sheet.
		bool m_has_sheet : 1;
		
		// When the frame is locked, any changes to the window rect will be prevented.
		bool m_frame_locked : 1;

		// This is used to signal to DoUpdate that a redraw has been performed
		// in response to an update request.
		bool m_waiting_for_draw : 1;
		
		// Track if we have a pending asynchronous draw that hasn't completed yet
		bool m_has_pending_draw : 1;
	};
	
	// A window might map to one of several different classes, so we use a
	// union for the different types to avoid casts everywhere.
	union 
	{
		id m_handle;
		NSWindow<OXTKeyWindowChoice> *m_window_handle;
		OXTPanel *m_panel_handle;
	};
	
	// The parent pointer for sheets and drawers.
	OXTPlatformWindowRef m_parent;
	
	friend class OXTMacPlatformSurface;
	
	static bool s_hiding;
	static OXTMacPlatformWindow *s_hiding_focused;
	static OXTMacPlatformWindow *s_hiding_unfocused;
	static bool s_showing_sheet;
};

////////////////////////////////////////////////////////////////////////////////

void OXTMacPlatformScheduleCallback(void (*)(void*), void *);

// For the engine's wait itself (mac-wait.mm). The first is for the start of the program. The
// second is for the beginning of a wait: it does what was scheduled, and what breaks a wait
// from then on breaks this one. After the third it is the next one that breaks.
void OXTMacPlatformInitializeBreakWait(void);
void OXTMacPlatformRunScheduledCallbacks(void);
void OXTMacPlatformWaitHasEnded(void);

// What is to be done when OXTMacPlatformShowMessageDialog has shown its dialog (mac-system.mm)
void OXTMacPlatformAfterMessageDialog(void (*p_callback)(void));

void OXTMacPlatformBeginModalSession(OXTMacPlatformWindow *window);
void OXTMacPlatformEndModalSession(OXTMacPlatformWindow *window);

void OXTMacPlatformHandleMouseCursorChange(OXTPlatformWindowRef window);
void OXTMacPlatformHandleMousePress(uint32_t p_button, bool p_is_down);
void OXTMacPlatformHandleMouseMove(OXTPoint p_screen_location);
void OXTMacPlatformHandleMouseScroll(CGFloat dx, CGFloat dy);
void OXTMacPlatformHandleMouseSync(void);
void OXTMacPlatformHandleDrawSync(NSWindow *window);

// What the program's windows show stays as it is between the two (osxmisc.mm)
void OXTMacDisableScreenUpdates(void);
void OXTMacEnableScreenUpdates(void);

void OXTMacPlatformHandleMouseAfterWindowHidden(void);

void OXTMacPlatformHandleMouseForResizeStart(void);
void OXTMacPlatformHandleMouseForResizeEnd(void);

void OXTMacPlatformSyncMouseBeforeDragging(void);
void OXTMacPlatformSyncMouseAfterTracking(void);
// [[ Bug 525 ]] Resync mouse window/cursor after a native modal panel closes.
void OXTMacPlatformSyncMouseAfterModal(void);
void OXTMacPlatformHandleMouseResync(void);

void OXTMacPlatformSyncUpdateAfterDraw(NSInteger windowNumber);
bool OXTMacPlatformIsDrawSyncEvent(NSEvent *event);

void OXTMacPlatformHandleModifiersChanged(OXTPlatformModifiers modifiers);
OXTPlatformModifiers OXTMacPlatformGetLastModifiers(void);

bool OXTMacPlatformMapKeyCode(uint32_t mac_key_code, uint32_t modifier_flags, OXTPlatformKeyCode& r_key_code);
// What a key event is to the engine: the key, what it types, and what it types without
// Shift and the like
void OXTMacPlatformMapKeyEvent(NSEvent *event, OXTPlatformKeyCode& r_key_code, codepoint_t& r_mapped, codepoint_t& r_unmapped);

bool OXTMacMapNSStringToCodepoint(NSString *string, codepoint_t& r_codepoint);
bool OXTMacMapCodepointToNSString(codepoint_t p_codepoint, NSString*& r_string);
bool OXTMacMapSelectorToTextInputAction(SEL p_selector, OXTPlatformTextInputAction& r_action);

// The places on the computer's screens (mac-screens.mm). macOS counts from the bottom of the
// main one up, so it is looked again how high that is when the screens have changed
void OXTMacPlatformHandleScreensChanged(void);
void OXTMacPlatformMapScreenOXTPointToNSPoint(OXTPoint point, NSPoint& r_point);
void OXTMacPlatformMapScreenNSPointToOXTPoint(NSPoint point, OXTPoint& r_point);

void OXTMacPlatformMapScreenOXTRectangleToNSRect(OXTRectangle rect, NSRect& r_rect);
void OXTMacPlatformMapScreenNSRectToOXTRectangle(NSRect rect, OXTRectangle& r_rect);

OXTPlatformModifiers OXTMacPlatformMapNSModifiersToModifiers(NSUInteger p_modifiers);

void OXTMacPlatformSetLastMouseEvent(NSEvent *p_event);
NSEvent *OXTMacPlatformGetLastMouseEvent(void);

NSMenu *OXTMacPlatformGetIconMenu(void);

void OXTMacPlatformLockMenuSelect(void);
void OXTMacPlatformUnlockMenuSelect(void);

bool OXTMacPlatformMapMenuItemActionToSelector(OXTPlatformMenuItemAction action, SEL& r_selector);

void OXTMacPlatformResetCursor(void);

void OXTMacPlatformGetGlobalVolume(double& r_volume);
void OXTMacPlatformSetGlobalVolume(double volume);

// MW-2014-04-23: [[ CocoaBackdrop ]] Ensures the windows are stacked correctly.
void OXTMacPlatformSyncBackdrop(void);

// Puts the backdrop back behind our windows when the window server has
// raised it in front of one of them, as it does after a click on it.
void OXTMacPlatformSyncBackdropIfRaised(void);
void OXTMacPlatformBackdropMouseReleased(OXTPlatformWindowRef p_window);

// MW-2014-06-11: [[ Bug 12436 ]] These are used to ensure that the cursor doesn't get clobbered whilst in an user area snapshot.
void OXTMacPlatformLockCursor(void);
void OXTMacPlatformUnlockCursor(void);

////////////////////////////////////////////////////////////////////////////////

NSDragOperation OXTMacPlatformMapDragOperationToNSDragOperation(OXTPlatformDragOperation);
// The same for the program that drags something here, which allows only these
NSDragOperation OXTMacPlatformDragOperationForSource(OXTPlatformDragOperation operation, NSDragOperation allowed);
OXTPlatformDragOperation OXTMacPlatformMapNSDragOperationToDragOperation(NSDragOperation);

////////////////////////////////////////////////////////////////////////////////

bool OXTPlatformInitializeMenu(void);
void OXTPlatformFinalizeMenu(void);

bool OXTPlatformInitializeAbortKey(void);
void OXTPlatformFinalizeAbortKey(void);

bool OXTPlatformInitializeColorTransform(void);
void OXTPlatformFinalizeColorTransform(void);

////////////////////////////////////////////////////////////////////////////////

// IM-2014-09-29: [[ Bug 13451 ]] Return the standard colorspace for images on OSX
bool OXTMacPlatformGetImageColorSpace(CGColorSpaceRef &r_colorspace);

////////////////////////////////////////////////////////////////////////////////

// IM-2014-10-03: [[ Bug 13432 ]] Store both alpha data and derived cg image in the mask.
struct OXTMacPlatformWindowMask
{
	OXTGRaster mask;
	CGImageRef cg_mask;
	
	uint32_t references;
};

// IM-2014-09-30: [[ Bug 13501 ]] Allow system event checking to be enabled/disabled
void OXTMacPlatformEnableEventChecking(void);
void OXTMacPlatformDisableEventChecking(void);
bool OXTMacPlatformIsEventCheckingEnabled(void);

////////////////////////////////////////////////////////////////////////////////

#endif
