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

//
// swallow graphics output (for non-GUI scripts)
//
#ifndef	UIDC_H
#define	UIDC_H

#include "clock.h"
#include "colornames.h"
#include "oxtsemaphore.h"
#include "dllst.h"
#include "filedefs.h"
#include "graphics.h"
#include "imagebitmap.h"
#include "object.h"
#include "screens.h"

enum
{
    DRAG_ACTION_MOVE_BIT = 0,
    DRAG_ACTION_COPY_BIT,
    DRAG_ACTION_LINK_BIT,
    
    DRAG_ACTION_NONE = 0,
    DRAG_ACTION_MOVE = 1 << DRAG_ACTION_MOVE_BIT,
    DRAG_ACTION_COPY = 1 << DRAG_ACTION_COPY_BIT,
    DRAG_ACTION_LINK = 1 << DRAG_ACTION_LINK_BIT,
};

enum Flush_events {
    FE_ALL,
    FE_MOUSEDOWN,
    FE_MOUSEUP,
    FE_KEYDOWN,
    FE_KEYUP,
    FE_AUTOKEY,
    FE_DISK,
    FE_ACTIVATE,
    FE_HIGHLEVEL,
    FE_SYSTEM,
    FE_LAST
};

enum Window_position
{ //Will use in the future for allowing scripter to specify position
    //of window when opening
    WP_DEFAULT,
    WP_ASRECT,
    WP_CENTERMAINSCREEN,
    WP_CENTERPARENT,
    WP_CENTERPARENTSCREEN,
    WP_PARENTRIGHT,
    WP_PARENTLEFT,
    WP_PARENTTOP,
    WP_PARENTBOTTOM
};

enum Window_mode {
    WM_CLOSED,
    WM_TOP_LEVEL,  // also button "tab" style
    WM_TOP_LEVEL_LOCKED,
    WM_MODELESS,
    WM_PALETTE,
    WM_MODAL,
    WM_SHEET,
    WM_PULLDOWN,
    WM_POPUP,
    WM_OPTION,     // also drop down list
    WM_CASCADE,
    WM_COMBO,
    WM_ICONIC,
    WM_DRAWER,
    WM_TOOLTIP,
    WM_LICENSE,
    WM_LAST
};

enum Transfer_type {
    TRT_UNDEFINED,
    TRT_HTML,
    TRT_IMAGE,
    TRT_OBJECT,
    TRT_TEXT,
    TRT_RTF,
    TRT_UNICODE,
    TRT_MAC_STYLED_TEXT,
    TRT_FILES
};

enum Transfer_mode {
    TRM_UNDEFINED,
    TRM_CLIPBOARD,
    TRM_DRAGDROP
};

// Converts a keysym to its lower-case equivalent
KeySym OXTKeySymToLower(KeySym p_key);

class OXTPendingMessage
{
public:
    
    OXTObjectHandle      m_object;
    OXTNewAutoNameRef    m_message;
    real64_t            m_time = 0;
    OXTParameter*        m_params = nullptr;
    uint32_t            m_id = 0;

    constexpr OXTPendingMessage() = default;

    OXTPendingMessage(const OXTPendingMessage& other) = default;

    // [[ C++11 ]] Replace with `OXTPendingMessage(OXTObject*, OXTNameRef, real64_t, OXTParameter*, uint32_t) = default;`
    OXTPendingMessage(OXTObject* p_object, OXTNameRef p_message, real64_t p_time, OXTParameter* p_params, uint32_t p_id) :
      m_object(p_object),
      m_message(p_message),
      m_time(p_time),
      m_params(p_params),
      m_id(p_id)
    {
    }

    OXTPendingMessage& operator= (const OXTPendingMessage& other)
    {
        m_object = other.m_object;
        m_message.Reset(*other.m_message);
        m_time = other.m_time;
        m_params = other.m_params;
        m_id = other.m_id;
        
        return *this;
    }
    
    void DeleteParameters();
};

// [[ C++ ]] This should probably be a std::vector
class OXTPendingMessagesList
{
public:
    
    OXTPendingMessagesList() :
      m_array(nil),
      m_capacity(0),
      m_first(0),
      m_count(0)
    {
    }
    
    ~OXTPendingMessagesList();
    
    const OXTPendingMessage& operator[] (size_t offset) const
    {
        OXTAssert(offset < m_count);
        return m_array[m_first + offset];
    }
    
    bool InsertMessageAtIndex(size_t index, const OXTPendingMessage&);
    void DeleteMessage(size_t index, bool delete_params);
    void ShiftMessageTo(size_t to, size_t from, real64_t newtime);
    
    size_t GetCount() const
    {
        return m_count;
    }
    
private:
    
    // OXT-Beyond: room for the messages after the last that grows to twice
    // its size, and messages that leave from the front (the next one due,
    // which is the one nearly always handled) without the others being
    // moved down. Grown by one and moved down every time, the list took
    // longer for each message added or handled when thousands were waiting
    // (a script that sends many messages, or starts many background jobs,
    // in one handler). The messages are m_array[m_first] on, m_count of
    // them, and m_array's other entries are empty.
    void Compact();
    
    OXTPendingMessage*   m_array;
    
    size_t m_capacity;
    size_t m_first;
    size_t m_count;
};

enum OXTColorSpaceType
{
	kOXTColorSpaceNone,
	kOXTColorSpaceCalibratedRGB,
	kOXTColorSpaceStandardRGB,
	kOXTColorSpaceEmbedded
};

enum OXTColorSpaceIntent
{
	kOXTColorSpaceIntentPerceptual,
	kOXTColorSpaceIntentRelativeColorimetric,
	kOXTColorSpaceIntentSaturation,
	kOXTColorSpaceIntentAbsoluteColorimetric
};

struct OXTColorSpaceInfo
{
	OXTColorSpaceType type;
	union
	{
		struct
		{
			double white_x, white_y;
			double red_x, red_y;
			double green_x, green_y;
			double blue_x, blue_y;
			double gamma;
		} calibrated;
		struct
		{
			OXTColorSpaceIntent intent;
		} standard;
		struct
		{
			void *data;
			uint32_t data_size;
		} embedded;
	};
};

typedef void *OXTColorTransformRef;

// Whether a picture of the screen has all that is there. On some systems it is for the user to
// decide whether a program sees what is not a window of its own
enum OXTSnapshotOutcome : uint32_t
{
	kOXTSnapshotOutcomeComplete,

	// Only windows are in it that the program can see, and the user does not let it see the rest
	kOXTSnapshotOutcomeNotAllowed,

	// The same, and there is no way to get the rest
	kOXTSnapshotOutcomeNotAvailable,
};

class OXTMovingList : public OXTDLlist
{
public:
	OXTObjectHandle object;
	OXTPoint *pts;
	uint2 lastpt;
	uint2 curpt;
	int2 donex, doney;
	real8 dx, dy;
	real8 starttime;
	real8 duration;
	real8 speed;
	Boolean waiting;
	OXTMovingList()
	{
		pts = NULL;
	}
	~OXTMovingList();
	OXTMovingList *next()
	{
		return (OXTMovingList *)OXTDLlist::next();
	}
	OXTMovingList *prev()
	{
		return (OXTMovingList *)OXTDLlist::prev();
	}
	void appendto(OXTMovingList *&list)
	{
		OXTDLlist::appendto((OXTDLlist *&)list);
	}
	OXTMovingList *remove(OXTMovingList *&list)
	{
		return (OXTMovingList *)OXTDLlist::remove((OXTDLlist *&)list);
	}
};

struct OXTImageBuffer;

//

// IM-2014-03-06: [[ revBrowserCEF ]] Actions to call during the runloop
typedef void (*OXTRunloopActionCallback)(void *context);

typedef struct _OXTRunloopAction
{
	OXTRunloopActionCallback callback;
	void *context;
	
	uint32_t references;

	_OXTRunloopAction *next;
} OXTRunloopAction, *OXTRunloopActionRef;

enum
{
	kOXTAnswerDialogButtonOk,
	kOXTAnswerDialogButtonCancel,
	kOXTAnswerDialogButtonRetry,
	kOXTAnswerDialogButtonYes,
	kOXTAnswerDialogButtonNo,
	kOXTAnswerDialogButtonAbort,
	kOXTAnswerDialogButtonIgnore
};

enum
{
	kOXTAnswerDialogTypeInformation,
	kOXTAnswerDialogTypeQuestion,
	kOXTAnswerDialogTypeWarning,
	kOXTAnswerDialogTypeError,
	/* No icon: the web engine's answer without an icon type (mobile's
	 * gets kOXTAnswerDialogTypeInformation) */
	kOXTAnswerDialogTypePlain
};

//

enum OXTPlatformFeature
{
	PLATFORM_FEATURE_WINDOW_TRANSPARENCY,
	PLATFORM_FEATURE_OS_FILE_DIALOGS,
	PLATFORM_FEATURE_OS_COLOR_DIALOGS,
	PLATFORM_FEATURE_OS_PRINT_DIALOGS,
	PLATFORM_FEATURE_NATIVE_THEMES,
	PLATFORM_FEATURE_TRANSIENT_SELECTION
};

enum OXTSystemAppearance
{
	kOXTSystemAppearanceLight = 0,
	kOXTSystemAppearanceDark = 1,
};

class OXTUIDC
{
public:
	// OXT-Beyond: whether this application is the one in front. Only macOS says so, from
	// before there is a screen, and its buttons and progress bars look otherwise when it
	// is not
	static bool isapplicationactive(void) { return s_application_is_active; }
	static void setapplicationisactive(bool p_active) { s_application_is_active = p_active; }
    
    typedef void (*modal_break_callback_fn)(void *);
    struct modal_loop
    {
        modal_break_callback_fn break_function;
        void* context;
        modal_loop* chain;
        bool broken;
    };
    
protected:
	OXTPendingMessagesList m_messages;
	OXTMovingList *moving;
	Boolean lockmoves;
	real8 locktime;
	uint4 messageid;

	// OXT-Beyond: the clock that the pending messages, the waits and the
	// moves go by: the machine's own, unless a test has given another
	OXTSystemClock m_system_clock;
	OXTClock *m_clock;

	// OXT-Beyond: how many waits go on, each within the one before (waitDepth)
	OXTSemaphore m_wait_depth;

	// wait() of an engine without windows. It ends for what comes from the descriptor
	// 'p_input' as well, if that is not -1.
	Boolean waitwithinput(real8 duration, Boolean dispatch, Boolean anyevent, int p_input);

	static bool s_application_is_active;

	Boolean modalclosed;
	Boolean lockmods;
	uint2 redshift;
	uint2 greenshift;
	uint2 blueshift;
	uint2 redbits;
	uint2 greenbits;
	uint2 bluebits;
	const char *  m_sound_internal ;
	
    modal_loop* m_modal_loops;
    
	// The computer's screens as the system said them last, and whether they were asked for as
	// "effective" (Android: without what the keyboard covers)
	OXTDisplayList m_displays;
	bool m_displays_effective = false;

	// IM-2014-03-06: [[ revBrowserCEF ]] List of actions to run during the runloop
	OXTRunloopAction *m_runloop_actions;
	
public:
	OXTColor white_pixel;
	OXTColor black_pixel;
	OXTColor gray_pixel;
	OXTColor background_pixel;
	// What is set as the color behind what is drawn, where that color is not to be seen
	OXTColor zero_pixel = {0, 0, 0};

	OXTUIDC();
	virtual ~OXTUIDC();
	
	virtual bool setbeepsound ( OXTStringRef p_beep_sound) ;
	virtual bool getbeepsound ( OXTStringRef& r_beep_sound );

	virtual bool hasfeature(OXTPlatformFeature p_feature);

	virtual Boolean open();
	virtual Boolean close(Boolean force);

	virtual OXTNameRef getdisplayname();
	
	virtual void resetcursors();
	
	virtual void grabpointer(Window w);
	virtual void ungrabpointer();
	
	virtual uint2 getwidthmm();
	virtual uint2 getheightmm();
	virtual uint2 getmaxpoints();
	virtual uint2 getvclass();
	virtual uint2 getdepth();

////////////////////////////////////////////////////////////////////////////////

	// IM-2013-09-23: [[ FullscreenMode ]] Part of view abstraction
	// get/set mouse location in view coordinates, translating to/from stack coordinates
	void setmouseloc(OXTStack *p_target, OXTPoint p_loc);
	void getmouseloc(OXTStack *&r_target, OXTPoint &r_loc);

	// get/set click location in view coordinates, translating to/from stack coordinates
	void setclickloc(OXTStack *p_target, OXTPoint p_loc);
	void getclickloc(OXTStack *&r_target, OXTPoint &r_loc);

////////////////////////////////////////////////////////////////////////////////
	
	// IM-2014-01-28: [[ HiDPI ]] Convenience methods to convert logical to screen coords and back
	// IM-2014-07-09: [[ Bug 12602 ]] Move screen coord conversion methods into OXTUIDC
	virtual OXTPoint logicaltoscreenpoint(const OXTPoint &p_point);
	virtual OXTPoint screentologicalpoint(const OXTPoint &p_point);
	virtual OXTRectangle logicaltoscreenrect(const OXTRectangle &p_rect);
	virtual OXTRectangle screentologicalrect(const OXTRectangle &p_rect);

	// IM-2013-07-31: [[ ResIndependence ]] refactor logical coordinate based methods
	uint2 getwidth();
	uint2 getheight();
	
	// The computer's screens. Where the system doesn't say when they change
	// (platform_displayinfocacheable) they are asked for anew each time.
	const OXTDisplayList& getdisplays(bool p_effective = false);
	
	// IM-2014-01-28: [[ HiDPI ]] Update the currently held display info, returning whether or not an changes have occurred
	void updatedisplayinfo(bool &r_changed);

	// IM-2014-01-24: [[ HiDPI ]] Clear the currently held display information. Should be called
	// when the display info needs to be refreshed, for example when a screen is (dis)connected
	// or screen resolution settings are changed.
	void cleardisplayinfocache(void);
	
	// IM-2014-01-28: [[ HiDPI ]] Return true if the platform can detect
	//   desktop changes and will clear the cache when changes occur.
	virtual bool platform_displayinfocacheable(void);
	
	// The screen that p_rect is on (OXTDisplayList::get_nearest)
	bool getnearestdisplay(const OXTRectangle& p_rect, OXTDisplay& r_display);
	void boundrect(OXTRectangle &rect, Boolean title, Window_mode m, Boolean resizable);
	void querymouse(int2 &x, int2 &y);
	void setmouse(int2 x, int2 y);

	// MW-2012-10-08: [[ HitTest ]] Get the stack at the given screen location.
	OXTStack *getstackatpoint(int32_t x, int32_t y);
	
//////////
	
	// IM-2014-01-23: [[ HiDPI ]] Change device methods to platform-specific logical-coordinate based methods
	
	virtual uint16_t platform_getwidth(void);
	virtual uint16_t platform_getheight(void);
	// Adds the screens, the main one first, to an empty list
	virtual bool platform_getdisplays(bool p_effective, OXTDisplayList& x_displays);
	virtual void platform_boundrect(OXTRectangle &rect, Boolean title, Window_mode m, Boolean resizable);
	virtual void platform_querymouse(int16_t &r_x, int16_t &r_y);
	virtual void platform_setmouse(int16_t p_x, int16_t p_y);

	// A script presses a button of the mouse from now on (click, drag), or does no longer. The mouse
	// itself can rest all the time, and a system that says where it is then, too, does not mean that
	// it has moved there, away from what the script presses. (Only Windows does)
	virtual void setscriptpress(bool p_presses);

	virtual OXTStack *platform_getstackatpoint(int32_t x, int32_t y);
	
	virtual bool platform_get_display_handle(void *&r_display);
	
////////////////////////////////////////////////////////////////////////////////
	
	// IM-2013-09-30: [[ FullscreenMode ]] Returns true if windows on this display are 
	// always fullscreen (i.e. on mobile devices)
	virtual bool fullscreenwindows(void);

	// IM-2013-09-30: [[ FullscreenMode ]] Return the rect that will be occupied by
	// fullscreen windows on the given display
	virtual OXTRectangle fullscreenrect(const OXTDisplay& p_display);

	virtual void sync(Window w);

	virtual void flush(Window w);

	virtual void beep();

	virtual OXTColorTransformRef createcolortransform(const OXTColorSpaceInfo& info);
	virtual void destroycolortransform(OXTColorTransformRef transform);
	virtual bool transformimagecolors(OXTColorTransformRef transform, OXTImageBitmap *image);

	virtual OXTCursorRef createcursor(OXTImageBitmap *image, int2 xhot, int2 yhot);
	virtual void freecursor(OXTCursorRef c);

	virtual uintptr_t dtouint(Drawable d);
	virtual Boolean uinttowindow(uintptr_t, Window &w);
	
	virtual void *GetNativeWindowHandle(Window p_window);

	virtual void getbeep(uint4 property, int4& r_value);
	virtual void setbeep(uint4 property, int4 beep);
	virtual OXTNameRef getvendorname(void);
	virtual uint2 getpad();
	virtual Window getroot();

	virtual OXTImageBitmap *snapshot(OXTRectangle &r, uint4 window, OXTStringRef displayname, OXTPoint *size);

	// The same, for a script that wants the picture itself and not just a color of it, say:
	// where the user decides what the program sees, they can be asked for it
	virtual OXTImageBitmap *snapshotforscript(OXTRectangle &r, uint4 window, OXTStringRef displayname, OXTPoint *size, OXTSnapshotOutcome& r_outcome);

	// The backdrop, a colour or a picture behind all stacks: shown, taken away, and what it
	// is. A stack's window is made one of its own by the last, or of nobody without it
	virtual void enablebackdrop(void);
	virtual void disablebackdrop(void);
	virtual void configurebackdrop(const OXTColor& p_colour, OXTPatternRef p_pattern);
	virtual void assignbackdrop(Window_mode p_mode, Window p_window);
	// Another program comes to the front, or this one does again (the hideBackdrop); and the
	// screen has another size
	virtual void hidebackdrop(bool p_hide);
	virtual void placebackdrop(void);

	// This program comes to the front of the others, as the IDE does when it has started
	virtual void bringprogramtofront(void);

	virtual void hidemenu();
	virtual void hidetaskbar();
	virtual void showmenu();
	virtual void showtaskbar();

	virtual OXTColor *getaccentcolors();

	virtual void expose();
	virtual Boolean abortkey();
	virtual void waitfocus();
	virtual uint2 querymods();
	virtual Boolean getmouse(uint2 button, Boolean& r_abort);
    virtual Boolean getmouseclick(uint2 button, Boolean& r_abort);
    virtual void addmessage(OXTObject *optr, OXTNameRef name, real8 time, OXTParameter *params);
    virtual void delaymessage(OXTObject *optr, OXTNameRef name, OXTStringRef p1 = nil, OXTStringRef p2 = nil);
	
    // When called, all modal loops should be exited and control should return
    // to the main event loop. The intended use of this method is to prevent UI
    // lockups when a script error occurs during a modal loop (e.g during
    // the drag-and-drop loop)
    void breakModalLoops();
    
    // Indicates that a modal event loop is being entered. A callback function
    // should be passed in order to allow the breaking of the loop.
    void modalLoopStart(modal_loop& info);
    
    // Indicates that the innermost modal loop is being exited
    void modalLoopEnd();
    
	// Wait for at most 'duration' seconds. If 'dispatch' is true then event
	// dispatch will occur. If 'anyevent' is true then the call will return
	// as soon as something notable happens. If an abort/quit occurs while the
	// wait is occuring, True will be returned.
	virtual Boolean wait(real8 duration, Boolean dispatch, Boolean anyevent);
	// OXT-Beyond: the same for a script's own "wait". With 'anyevent' it ends for what comes on
	// the standard input too in the server engine on Linux.
	Boolean waitforscript(real8 duration, Boolean dispatch, Boolean anyevent);
	integer_t getwaitdepth(void) const { return integer_t(int(m_wait_depth)); }
	// Notify any current wait loop that something has occurred that it might
	// not be aware of. This will cause any OS loop to be exited and events
	// and such to be processed. If the wait was called with 'anyevent' True
	// then it will cause termination of the wait.
	virtual void pingwait(void);

	bool FindRunloopAction(OXTRunloopActionCallback p_callback, void *p_context, OXTRunloopActionRef &r_action);
	// IM-2014-03-06: [[ revBrowserCEF ]] Add action to runloop
	bool AddRunloopAction(OXTRunloopActionCallback p_callback, void *p_context, OXTRunloopActionRef &r_action);
	// IM-2014-03-06: [[ revBrowserCEF ]] Remove action from runloop
	void RemoveRunloopAction(OXTRunloopActionRef p_action);
	// IM-2014-03-06: [[ revBrowserCEF ]] Perform runloop actions
	void DoRunloopActions(void);
	
	// IM-2014-06-25: [[ Bug 12671 ]] Return if any runloop actions are registered.
	bool HasRunloopActions(void);

	virtual void flushevents(uint2 e);
	virtual void updatemenubar(Boolean force);
	virtual Boolean istripleclick();
	virtual bool getkeysdown(OXTListRef& r_list);
	
	virtual uint1 fontnametocharset(OXTStringRef p_fontname);
//	virtual char *charsettofontname(uint1 charset, const char *oldfontname);
	
	virtual void clearIME(Window w);
    virtual void configureIME(int32_t x, int32_t y);
	virtual void activateIME(Boolean activate);
	virtual void closeIME();

	virtual void seticon(uint4 p_icon);
	virtual void seticonmenu(OXTStringRef p_menu);
	virtual void configurestatusicon(uint32_t icon_id, OXTStringRef menu, OXTStringRef tooltip);
	virtual void enactraisewindows(void);

	//

	virtual OXTPrinter *createprinter(void);
	virtual bool listprinters(OXTStringRef& r_printers);

	//

	// Begin a drag-drop operation with this application as source and with the
	// given list of data-types.
	//
	// If the datatypes list is empty, the drag-drop operation should still
	// occur, its just that no data should be published (in the same way as
	// for the other 'selection' related operations).
	//
	// The <p_allowed_actions> parameter indicates the set of operations that the source application
	// understands - these are used to negotiate with the target application what should occur
	// with the data.
	//
	// The method returns the actual result of the drag-drop operation - DRAG_ACTION_NONE meaning
	// that no drop occurred.
	//
	virtual OXTDragAction dodragdrop(Window w, OXTDragActionSet p_allowed_actions, OXTImage *p_image, const OXTPoint *p_image_offset);

	// The engine's queue of events has told a stack that a button of the mouse went down, or
	// that the mouse moved (maybe over an open menu). A screen whose system does not say when
	// a drag starts finds that out here. The others do nothing
	virtual void queuedmousedown(void);
	virtual void queuedmousemove(bool p_menu_is_open);
	
	//

	virtual OXTScriptEnvironment *createscriptenvironment(OXTStringRef p_language);

	//
    
    // Show an answer dialog using the native APIs. If 'blocking' is true
    // then messages will not be dispatched until the dialog is closed.
	virtual int32_t popupanswerdialog(OXTStringRef *p_buttons, uint32_t p_button_count, uint32_t p_type, OXTStringRef p_title, OXTStringRef p_message, bool p_blocking);
	virtual bool popupaskdialog(uint32_t p_type, OXTStringRef p_title, OXTStringRef p_message, OXTStringRef p_initial, bool p_hint, OXTStringRef& r_result);
	
	//
    
    // TD-2013-05-29: [[ DynamicFonts ]]
	virtual bool loadfont(OXTStringRef p_path, bool p_globally, void*& r_loaded_font_handle);
    virtual bool unloadfont(OXTStringRef p_path, bool p_globally, void *r_loaded_font_handle);

	// Takes the fonts that were put on the computer, or taken off it, while the engine ran. True
	// if there were any: every font has to be looked for again then (OXTFontFollowSystem). Only
	// Linux needs to be asked
	virtual bool takechangedfonts(void);
    
    //
	
	virtual void controlgainedfocus(OXTStack *s, uint32_t id);
	virtual void controllostfocus(OXTStack *s, uint32_t id);
	
	//
    
    // MW-2014-04-26: [[ Bug 5545 ]] Hides the cursor until the mouse moves on platforms which
    //   require this action.
    virtual void hidecursoruntilmousemoves(void);

	// OXT-Beyond: how far, in logical pixels, the cursor now shown reaches
	// below its hot spot, so that a tooltip opens clear of it
	// (tooltip-placement.h). 0 when the platform cannot say, which keeps the
	// engine's old 16.
	virtual int32_t getcursorextentbelowhotspot(void);
	
	virtual void getsystemappearance(OXTSystemAppearance &r_appearance);

	// OXT-Beyond: while p_force is true the appearance is light, whatever
	// the system's is: getsystemappearance says so, and what is drawn takes
	// the light colours, those the theme gives and those kept here. For a
	// page that is printed (OXTPrinter::DoPrint). Returns whether it was
	// forced before, to put it back. Windows, macOS and the web have it;
	// elsewhere it does nothing (on Linux a dark desktop's colours are its
	// GTK theme's, which has no light ones to give).
	virtual bool forcelightappearance(bool p_force);

	// Whether an arrow that a control draws on a dark background is white now: only on a web
	// page in the dark appearance
	virtual bool haswhitearrowsondark(void);

	// Whether "rotate" turns an image. It does nothing with Android, where it never has
	virtual bool canrotateimages(void);
    
    //

	// OXT-Beyond: the time now, by the clock that the pending messages go
	// by: what a message sent "in" a time is due from (clock.h)
	real8 clocktime(void) { return m_clock->Now(); }
	// Go by another clock (nil: the machine's own). It is the caller's.
	void setclock(OXTClock *p_clock) { m_clock = p_clock != nil ? p_clock : &m_system_clock; }

	void addtimer(OXTObject *optr, OXTNameRef name, uint4 delay);
	void cancelmessageindex(size_t i, bool dodelete);
	void cancelmessageid(uint4 id);
	void cancelmessageobject(OXTObject *optr, OXTNameRef name, OXTValueRef param = nil);
    bool listmessages(OXTExecContext& ctxt, OXTListRef& r_list);
    void doaddmessage(OXTObject *optr, OXTNameRef name, real8 time, uint4 id, OXTParameter *params = nil);
    size_t doshiftmessage(size_t index, real8 newtime);
    
    void addsubtimer(OXTObject *target, OXTValueRef subtarget, OXTNameRef name, uint4 delay);
    void cancelsubtimer(OXTObject *target, OXTNameRef name, OXTValueRef subtarget);

    // MW-2014-05-28: [[ Bug 12463 ]] This is used by 'send in time' - separating user sent messages from
    //   engine sent messages. The former are subject to a limit to stop pending message queue overflow.
    bool addusermessage(OXTObject *optr, OXTNameRef name, real8 time, OXTParameter *params);
    
    // Returns true if there are any pending messages to dispatch right now.
    bool hasmessagestodispatch(void);
    
	Boolean handlepending(real8 &curtime, real8 &eventtime, Boolean dispatch);
	Boolean getlockmoves() const;
	void setlockmoves(Boolean b);
	void addmove(OXTObject *optr, OXTPoint *pts, uint2 npts,
	             real8 &duration, Boolean waiting);
	bool listmoves(OXTExecContext& ctxt, OXTListRef& r_list);
	void stopmove(OXTObject *optr, Boolean finish);
	void handlemoves(real8 &curtime, real8 &eventtime);
	// Sends what a signal asks for: the signal message, for USR1 and USR2, and on
	// Linux shutDownRequest. True when it has: a script may have sent a message
	// that is due now
	bool siguser();
	void dropper(Window w, int2 mx, int2 my, OXTColor *cptr);

	// (These need no screen: colornames.h)
	Boolean lookupcolor(OXTStringRef s, OXTColor *color)
	{
		return OXTColorLookup(s, color);
	}
	bool parsecolor(OXTStringRef p_string, OXTColor& r_color)
	{
		return True == OXTColorParse(p_string, r_color, nil);
	}
	Boolean parsecolor(OXTStringRef s, OXTColor& r_color, OXTStringRef *cname)
	{
		return OXTColorParse(s, r_color, cname);
	}
	bool getcolornames(OXTStringRef& r_string)
	{
		return OXTColorListNames(r_string);
	}

    
	Boolean hasmessages()
	{
		return m_messages.GetCount() != 0;
	}
	void closemodal()
	{
		modalclosed = True;
	}
	void setlockmods(Boolean l)
	{
		lockmods = l;
	}
	void dodrop(OXTStack *dropstack);

	const OXTColor& getblack(void) const
	{
		return black_pixel;
	}

	const OXTColor& getwhite(void) const
	{
		return white_pixel;
	}

	const OXTColor& getgray(void) const
	{
		return gray_pixel;
	}
    
    const OXTColor& getbg(void) const
    {
        return background_pixel;
    }
};

////////////////////////////////////////////////////////////////////////////////

// The screen: the windows, the pointer, the messages that wait and what else the system
// gives. It is the OXTScreenDC of the platform, or an OXTUIDC in an engine without windows.
// All of the engine reads OXTscreen. Only the functions here say which one it is.
extern OXTUIDC *const& OXTscreen;

void OXTScreenInitialize(void);

// Makes that of the platform and opens it, or one without windows. False if there is none
bool OXTScreenOpen(bool p_has_windows);

// This one takes its place, and that is not closed
void OXTScreenReplace(OXTUIDC *p_screen);

// (The cursors go in between)
void OXTScreenClose(void);
void OXTScreenDelete(void);

////////////////////////////////////////////////////////////////////////////////

// OXTColor Utility functions
static inline uint32_t OXTColorGetPixel(const OXTColor &p_color, OXTGPixelFormat p_format = kOXTGPixelFormatNative)
{
	return OXTGPixelPack(p_format, p_color.red >> 8, p_color.green >> 8, p_color.blue >> 8, 0xFF);
}

static inline void OXTColorSetPixel(OXTColor &x_color, uint32_t p_pixel, OXTGPixelFormat p_format = kOXTGPixelFormatNative)
{
	uint8_t r, g, b, a;
	OXTGPixelUnpack(p_format, p_pixel, r, g, b, a);
	x_color.red = (uint16_t)((r << 8) | r);
	x_color.green = (uint16_t)((g << 8) | g);
	x_color.blue = (uint16_t)((b << 8) | b);
}

#endif
