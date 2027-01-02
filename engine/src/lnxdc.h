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
   Seth Morrow (2026) and Emily-Elizabeth Howard (2026); its Git history and
   CHANGELOG.md say what changed. */

#ifndef	XDC_H
#define	XDC_H

#include "uidc.h"
#include "lnx-clipboard.h"
#include "lnx-selection.h"
#include "clickcounter.h"

#include <memory>
#include <string>
#include <vector>

#define XLOOKUPSTRING_SIZE 32
#define CONFIGURE_WAIT 0.5
#define FOCUS_WAIT 0.5
#define REFRESH_RATE 10.0
#define SELECTION_WAIT 5000

#define MAX_CELLS 4096
#define COL_QUANT 12

#define fixmaskrop(a) (a)
#define fixmaskcolor(a) (a)

#include <gtk/gtk.h>

class OXTField;

// OXT-Beyond: What an input method says: a text for the field, or what it composes so far
// and where the caret is in that. (Nothing, when it does not compose any more)
struct OXTLinuxInputText
{
    OXTLinuxInputText(OXTStringRef p_text, bool p_composing, int32_t p_caret)
        : composing(p_composing), caret(p_caret)
    {
        text = OXTValueRetain(p_text);
    }

    OXTAutoStringRef text;
    bool composing;
    int32_t caret;
};

// What it says at once when it is to begin anew: a text, and whether it composes nothing any more
struct OXTLinuxInputReset
{
    OXTAutoStringRef text;
    bool ends = false;
};

// A key that an input method has. It comes again when that leaves it to the engine.
struct OXTLinuxGivenKey
{
    GdkEventType type;
    guint32 time;
    guint16 keycode;
};

class OXTEventnode : public OXTDLlist
{
public:
	GdkEvent* event;
    // OXT-Beyond: What an input method said, where the event is nothing (GDK_NOTHING), or what
    // it said to this key
    std::unique_ptr<OXTLinuxInputText> said;
    // Whether the event is a key that it has had already
    bool had_by_input_method = false;
    // Whether this is an answer of the input method, or a key that it gives back. It is older
    // than all that waits, as it is for a key that has had its turn
    bool is_answer = false;

	OXTEventnode(GdkEvent* e)
	{
		event = e;
	}
    ~OXTEventnode()
    {
        if (event != nil)
            gdk_event_free(event);
    }

    // The event, which is the caller's then
    GdkEvent *takeevent(void)
    {
        GdkEvent *t_event = event;
        event = nil;
        return t_event;
    }

	OXTEventnode *next()
	{
		return (OXTEventnode *)OXTDLlist::next();
	}
	OXTEventnode *prev()
	{
		return (OXTEventnode *)OXTDLlist::prev();
	}
	void totop(OXTEventnode *&list)
	{
		OXTDLlist::totop((OXTDLlist *&)list);
	}
	void insertto(OXTEventnode *&list)
	{
		OXTDLlist::insertto((OXTDLlist *&)list);
	}
	void appendto(OXTEventnode *&list)
	{
		OXTDLlist::appendto((OXTDLlist *&)list);
	}
	void append(OXTEventnode *node)
	{
		OXTDLlist::append((OXTDLlist *)node);
	}
	void splitat(OXTEventnode *node)
	{
		OXTDLlist::splitat((OXTDLlist *)node) ;
	}
	OXTEventnode *remove
	(OXTEventnode *&list)
	{
		return (OXTEventnode *)OXTDLlist::remove
			       ((OXTDLlist *&)list);
	}
};

// OXT-Beyond: [[ HiDPI ]] The desktop's scale (GDK_SCALE, or the desktop's
// window scaling setting), read when the display is opened, and the factor
// from logical (stack) coordinates to the screen's pixels: that scale while
// usePixelScaling is true, else 1. It is exactly 1 on a desktop that does not
// scale, and every conversion then leaves its input as it is.
void OXTLinuxReadDesktopScale(GdkDisplay *p_display);

// The selection that what is dragged from this program is given through
GdkAtom OXTLinuxGetDragSelection(void);

// Initialise GDK as the engine needs it: whoever uses GDK first calls this
void OXTLinuxInitGDK(void);

// Open a display as the engine needs it, instead of with gdk_display_open
GdkDisplay *OXTLinuxOpenDisplay(const char *p_name);

// The visual that the screen has without a compositor: no transparency (lnxdcs.cpp)
GdkVisual *OXTLinuxGetScreenVisual(GdkDisplay *p_display);

// OXT-Beyond: Draws a picture that createimage has made, its top left corner at (p_x, p_y). False
// where there is no memory for that. Some of it may be drawn then.
//
// (gdk_cairo_set_source_pixbuf copies all of the picture for cairo, and ends the program where there
// is no memory for it. This copies no more than p_most_pixels at once)
bool OXTLinuxDrawPicture(cairo_t *p_context, GdkPixbuf *p_picture, int32_t p_x, int32_t p_y,
                         size_t p_most_pixels = 16 * 1024 * 1024);

#ifdef _LINUX_GTK3
// OXT-Beyond: [[ HiDPI ]] What the desktop itself says of its scale, whatever
// GDK_SCALE is: the factor that GTK 3 programs scale their windows by, and how
// much larger the desktop's fonts are for a program that does not (such as the
// engine is for GTK). Both are 1 on a desktop that does not scale.
void OXTLinuxGetDesktopOwnScale(GdkDisplay *p_display, int &r_window_scale, int &r_font_scale);
#endif

// While one of these is in scope, a TERM signal (a desktop that logs out,
// kill) is not answered between two statements of a script (dsklnx.cpp). It goes
// around the browsers' loop, which can have a script run in the middle of a
// call of its own: the engine is not to end there, but as soon as that loop has
// done, in the engine's own.
class OXTLinuxTermHold
{
public:
	OXTLinuxTermHold(void);
	~OXTLinuxTermHold(void);

private:
	// (these can be inside one another)
	bool m_was_held;
};

// OXT-Beyond: While one of these is in scope, the C library has the characters of the user's
// locale. Otherwise it has those of "C" once GTK runs (gtk_init_check in lnxans.cpp), for all that
// the engine does itself. An input method of X11 (XIM) gives only the characters of the locale
// that is set when GTK opens it: none but those of ASCII.
class OXTLinuxUserCharacters
{
public:
	OXTLinuxUserCharacters(void);
	~OXTLinuxUserCharacters(void);

private:
	std::string m_own;
};

// OXT-Beyond: While one of these is in scope, what the input method says is for the field that has
// the keyboard now, and does not wait for its turn (OXTScreenDC::m_im_is_asked), or it does wait
class OXTLinuxInputMethodIsAsked
{
public:
	OXTLinuxInputMethodIsAsked(bool& x_is_asked, bool& x_has_said, bool p_is_asked = true)
		: m_is_asked(x_is_asked), m_has_said(x_has_said), m_was_asked(x_is_asked), m_had_said(x_has_said)
	{
		m_is_asked = p_is_asked;
		m_has_said = false;
	}
	~OXTLinuxInputMethodIsAsked(void)
	{
		// (A handler that waits for messages can have had it asked in the middle of this)
		m_is_asked = m_was_asked;
		m_has_said = m_had_said;
	}
	OXTLinuxInputMethodIsAsked(const OXTLinuxInputMethodIsAsked&) = delete;
	OXTLinuxInputMethodIsAsked& operator=(const OXTLinuxInputMethodIsAsked&) = delete;

private:
	bool& m_is_asked;
	bool& m_has_said;
	bool m_was_asked;
	bool m_had_said;
};

OXTGFloat OXTLinuxGetLogicalToScreenScale(void);

// The <id> field holds the PI_* index of the required cursor. The handle is
// the XCursor that we want to use. If <handle> is nil, then it means this
// cursor has yet to be resolved (will be nil initially for all 'standard'
// cursors).
struct OXTCursor
{
	Pixmap_ids id;
	GdkCursor *handle;
};

class OXTScreenDC : public OXTUIDC
{
	bool m_application_has_focus = false; // This allows us to track if the application is at the front.
	
	Boolean opened = false;
	
	Window NULLWindow = None;
	
	OXTEventnode *pendingevents = nullptr;
	// Whether Control-period can be among those that have come since a script last
	// looked for it (takeabortkey)
	bool m_has_abort_key = false;

	// What other programs are being given in pieces of what was copied here
	OXTLinuxSelectionTransfers m_selection_transfers;
	
	OXTClickCounter m_clicks;

	// Whether there are windows to look at again after some time (LookAtWindows)
	bool m_looks_at_windows = false;

#ifndef _LINUX_GTK3
	GdkColormap *cmap = nullptr;			// Native colourmap
#endif

	GdkVisual *vis = nullptr;		// Native visual

	// Whether a script has asked for the backdrop, and whether it is away nonetheless, while
	// another program is in front (the hideBackdrop)
	bool backdrop_active = false;
	bool m_backdrop_away = false;
	Window backdrop = None;
	OXTColor backdropcolor {0, 0, 0};
	// IM-2014-04-15: [[ Bug 11603 ]] Store converted backdrop pattern pixmap
	Pixmap m_backdrop_pixmap = nullptr;

	Window last_window = None; 	//XDND - Used for the moment to shunt the ID
	
	bool m_has_native_theme = false;
	bool m_has_native_color_dialogs = false;
	bool m_has_native_print_dialogs = false;
	bool m_has_native_file_dialogs = false;
    
    // Set if GTK is available
    bool m_has_gtk = false;
    
    // Input context for IME integration
    GtkIMContext *m_im_context = nullptr;

    // OXT-Beyond: The window that it works for, and where on the screen it was told that one writes
    Window m_im_window = nullptr;
    OXTRectangle m_im_place = {};
    // Whether the input method is given a key whose turn it is. What it says to that
    // is dealt with at once. But it can be another program, and then what it says comes later,
    // when the engine or a dialog of GTK looks for events, which is in the middle of a script
    // too: that waits for its turn among the events.
    bool m_im_is_asked = false;
    // Whether it has said something since it is asked, and whether it composes something, be it
    // that it does not show it
    bool m_im_has_said = false;
    bool m_im_composes = false;
    // Whether it is another program, which answers later (those that GTK brings along answer at
    // once), and whether it is one of X11 itself, which answers with keys
    bool m_im_answers_later = false;
    bool m_im_is_of_x11 = false;
    // How long the next event waits for what it says to the last key (0: not at all)
    double m_im_awaited_until = 0.0;
    // Whether it has had the key that is dealt with, or has given it back
    bool m_im_had_key = false;
    bool m_im_gave_key = false;
    // While the field that shows what it composes has it begin anew
    OXTLinuxInputReset *m_im_reset = nullptr;
    // The key that it is given at the moment, those that it has, and whether what it says is for
    // no field
    GdkEventKey *m_im_key = nullptr;
    std::vector<OXTLinuxGivenKey> m_im_has_keys;
    bool m_im_is_left = false;
    // The field that a text of its goes into at the moment (only to compare it), and what it
    // composes since then
    OXTField *m_im_field = nullptr;
    std::unique_ptr<OXTLinuxInputText> m_im_composes_next;
    // What the field shows of what is composed. It keeps that when the user clicks elsewhere
    OXTAutoStringRef m_im_shown;

public:
	
	GdkDisplay *dpy = nullptr;

	OXTNewAutoNameRef displayname;
	OXTNewAutoNameRef vendorname;

	OXTScreenDC();
	virtual ~OXTScreenDC();

	virtual bool hasfeature(OXTPlatformFeature p_feature);

	virtual uint2 getdepth();
	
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
	// OXT-Beyond: "dark" only while the useDesktopAppearance is true
	virtual void getsystemappearance(OXTSystemAppearance &r_appearance);
	virtual void sync(Window w);
	virtual void flush(Window w);
	virtual void beep();
	virtual void freepixmap(Pixmap &pixmap);
	virtual Pixmap createpixmap(uint2 width, uint2 height,
	                            uint2 depth, Boolean purge);
    
	// (OXT-Beyond: a picture can have more rows or columns than a uint2 has room for)
	virtual OXTBitmap *createimage(uint2 depth, int32_t width, int32_t height, bool set, uint1 value);
	virtual void destroyimage(OXTBitmap *image);
	
	virtual OXTColorTransformRef createcolortransform(const OXTColorSpaceInfo& info);
	virtual void destroycolortransform(OXTColorTransformRef transform);
	virtual bool transformimagecolors(OXTColorTransformRef transform, OXTImageBitmap *image);

	OXTCursorRef createcursor(OXTImageBitmap *p_image, int2 p_xhot, int2 p_yhot);
	virtual void freecursor(OXTCursorRef c);

	virtual uintptr_t dtouint(Drawable d);
    virtual Boolean uinttowindow(uintptr_t, Window &w);
    virtual void getbeep(uint4 property, int4& r_value);
	virtual void setbeep(uint4 property, int4 beep);
	virtual OXTNameRef getvendorname(void);
	virtual uint2 getpad();
	virtual Window getroot();

	virtual OXTImageBitmap *snapshot(OXTRectangle &r, uint4 window, OXTStringRef displayname, OXTPoint *size);
	virtual OXTImageBitmap *snapshotforscript(OXTRectangle &r, uint4 window, OXTStringRef displayname, OXTPoint *size, OXTSnapshotOutcome& r_outcome);
	
	void destroybackdrop();
	
	void createbackdrop_window(void);
	Window get_backdrop(void) { return backdrop; };
	bool isbackdropshown(void) const { return backdrop != DNULL && backdrop_active && !m_backdrop_away; }
	void showbackdrop(void);
	void raisestacks(Window p_active);

	virtual void enablebackdrop(void);
	virtual void disablebackdrop(void);
	virtual void configurebackdrop(const OXTColor& p_colour, OXTPatternRef p_pattern);
	virtual void assignbackdrop(Window_mode p_mode, Window p_window);
	virtual void hidebackdrop(bool p_hide);
	virtual void placebackdrop(void);

	// IM-2014-01-29: [[ HiDPI ]] Update device_* methods to platform-specific logical coord based methods
	virtual uint16_t platform_getwidth(void);
	virtual uint16_t platform_getheight(void);
	virtual bool platform_getdisplays(bool p_effective, OXTDisplayList& x_displays);
	// Has desktopChanged sent when the list of the displays changes
	void watchdisplays(void);
	virtual void platform_boundrect(OXTRectangle &rect, Boolean title, Window_mode m, Boolean resizable);
	virtual void platform_querymouse(int16_t &r_x, int16_t &r_y);
	virtual void platform_setmouse(int16_t p_x, int16_t p_y);
	
	virtual bool platform_get_display_handle(void *&r_display);

	virtual void *GetNativeWindowHandle(Window p_window);
	
	// IM-2014-01-29: [[ HiDPI ]] Convenience methods to convert logical to screen coords and back
	OXTPoint logicaltoscreenpoint(const OXTPoint &p_point);
	OXTPoint screentologicalpoint(const OXTPoint &p_point);
	OXTRectangle logicaltoscreenrect(const OXTRectangle &p_rect);
	OXTRectangle screentologicalrect(const OXTRectangle &p_rect);

	// OXT-Beyond: the X cursor's reach below its hot spot (lnxcursor.cpp).
	virtual int32_t getcursorextentbelowhotspot(void);
	
	// IM-2013-08-12: [[ ResIndependence ]] refactored methods that return device coordinates
	virtual uint16_t device_getwidth(void);
	virtual uint16_t device_getheight(void);
	virtual bool device_getwindowgeometry(Window w, OXTRectangle &drect);
	virtual void device_boundrect(OXTRectangle &rect, Boolean title, Window_mode m);
	virtual void device_querymouse(int16_t &r_x, int16_t &r_y);
	virtual void device_setmouse(int16_t p_x, int16_t p_y);
	
	virtual void expose();
	virtual Boolean abortkey();
	virtual void waitfocus();
	virtual uint2 querymods();
	virtual Boolean getmouse(uint2 button, Boolean& r_abort);
	virtual Boolean getmouseclick(uint2 button, Boolean& r_abort);
	virtual Boolean wait(real8 duration, Boolean dispatch, Boolean anyevent);
	virtual void flushevents(uint2 e);

    virtual OXTDragAction dodragdrop(Window w, OXTDragActionSet p_allowed_actions, OXTImage *p_image, const OXTPoint* p_image_offset);

	GdkScreen* getscreen();
#ifndef _LINUX_GTK3
	GdkColormap* getcmap();
#endif
	GdkVisual* getvisual();
	KeySym translatekeysym(KeySym sym, uint4 keycode);
	virtual bool getkeysdown(OXTListRef& r_list);
	void setmods(guint state, KeySym sym, uint2 button, Boolean release);
	Boolean handle(Boolean& r_abort);
	
	GdkDisplay *getDisplay() { return dpy; };
	
	Window  GetNullWindow (void ) { return NULLWindow ; } ;
	
	// Some utility functions used for ARGB windows and composite window manager stuff.
	Bool is_composite_wm ( int screen_id ) ;
	
#ifndef _LINUX_GTK3
	GdkColormap* getcmapnative ( void ) { return cmap ; } ;
#endif

	
	virtual bool listprinters(OXTStringRef& r_printers);
	virtual OXTPrinter *createprinter(void);

    // Processes all outstanding GDK events and adds them to the event queue
    void EnqueueGdkEvents(bool p_may_block = false);
    
    // Searches the event queue for an event that passes the given filter
    typedef bool (*event_filter)(GdkEvent*, void *);
    bool GetFilteredEvent(event_filter, GdkEvent* &r_event, void *, bool p_may_block = false);
    // The same, for the events that are in the queue already
    bool TakeFilteredEvent(event_filter, GdkEvent* &r_event, void *);
    // What the events that wait say is to be drawn of this window, added to the region,
    // which is made with the first of them. They are done with then
    void TakeExposed(GdkWindow *p_window, OXTRegionRef& x_region);
    
    // Queues an event as a pending event
    void EnqueueEvent(GdkEvent *);
    void EnqueueInputText(OXTStringRef p_text, bool p_composing, int32_t p_caret);
    OXTEventnode *GetLastAnswer(void);
    void EnqueueAnswer(OXTEventnode *p_node);
    
    // What a window manager has said of a window can turn out to be true
    // after all when it says nothing more (lnx-window.cpp)
    void LookAtWindowsLater() { m_looks_at_windows = true; }
    void LookAtWindows(real8 p_now, real8& x_next);
    void LookAtWindow(GdkWindow *p_window, real8 p_now, real8& x_next);
    Boolean takeabortkey(void);
    
    // Answers a request for one of the selections (PRIMARY, CLIPBOARD and
    // the drag-and-drop one) that this application owns
    void HandleSelectionRequest(GdkEvent *);
    
    // Goes on with an answer that is sent in pieces, if the event (that a
    // property of a window has changed, or that it is gone) is about one
    bool IsSelectionTransfer(const GdkEvent *) const;
    void HandleSelectionTransfer(const GdkEvent *);
    
    // IME events
    void IME_OnCommit(GtkIMContext*, gchar *p_utf8_string);
    bool IME_OnDeleteSurrounding(GtkIMContext*, gint p_offset, gint p_count);
    void IME_OnPreeditChanged(GtkIMContext*);
    void IME_OnPreeditEnd(GtkIMContext*);
    void IME_OnPreeditStart(GtkIMContext*);
    void IME_OnRetrieveSurrounding(GtkIMContext*);
    void IME_Say(OXTStringRef p_text, bool p_composing, int32_t p_caret);
    bool IME_Shows(OXTStringRef p_text);
    void IME_Insert(OXTStringRef p_text);
    void IME_Compose(OXTStringRef p_text, int32_t p_caret);
    static OXTField *IME_GetField(void);
    bool IME_FilterKey(GdkEventKey& p_event, bool p_given_back);
    bool IME_GivesBack(const GdkEvent *p_event);
    void IME_AwaitAnswer(void);
    void IME_TakeBack(GdkEventKey& p_event);
    void IME_SetWindow(Window p_window);
    void IME_LeaveWindow(Window p_window);
    void IME_TellPlace(void);
    bool IME_IsAwaited(real8& x_sleep);
    // OXT-Beyond: Whether the input method is one of X11 itself, which GTK waits for in its calls
    bool IME_IsOfX11(void) const { return m_im_is_of_x11; }
    
    virtual void clearIME(Window w);
	virtual void activateIME(Boolean activate);
	//virtual void closeIME();
    
    virtual bool loadfont(OXTStringRef p_path, bool p_globally, void*& r_loaded_font_handle);
    virtual bool unloadfont(OXTStringRef p_path, bool p_globally, void *r_loaded_font_handle);
	virtual bool takechangedfonts(void);

private:

	// When takechangedfonts last looked at the font folders (clocktime)
	real8 m_fonts_looked_at = 0.0;

    // A picture of the screen, for which the user can be asked if r_outcome is not nil, and
    // the area that they draw for one (lnx-snapshot.cpp)
    OXTImageBitmap *Snapshot(OXTRectangle& x_area, uint32_t p_window, OXTStringRef p_display_name, const OXTPoint *p_size, OXTSnapshotOutcome *r_outcome);
    OXTImageBitmap *SnapshotOfDisplay(GdkDisplay *p_display, OXTRectangle& x_area, uint32_t p_window, OXTSnapshotOutcome *r_outcome);
    bool LetUserDrawArea(GdkDisplay *p_display, GdkWindow *p_root, OXTRectangle& r_area);
    bool LetUserDrawAreaInWindow(GdkDisplay *p_display, GdkWindow *p_window, bool p_is_screen, OXTRectangle& r_area);

    // What is done with an event (lnx-events.cpp), and whether it is one that a wait
    // for messages ends with. It can be replaced by a newer one of its kind
    bool HandleEvent(GdkEvent*& x_event, Boolean& x_abort);
    void HandleFocusIn(const GdkEventFocus&);
    void HandleFocusOut(const GdkEventFocus&);
    void HandleKey(GdkEventKey&, Boolean& x_abort);
    void HandleCrossing(const GdkEventCrossing&);
    void HandleMotion(GdkEvent*& x_event);
    void HandleScroll(const GdkEventScroll&);
    void HandleButtonPress(const GdkEventButton&);
    void HandleButtonRelease(const GdkEventButton&);
    void HandleWindowState(const GdkEventWindowState&);
    void HandleConfigure(const GdkEventConfigure&);
    void HandleSelectionClear(const GdkEventSelection&);
    void DnDClientEvent(GdkEvent*);
};

// Gives p_window the keyboard if p_layer has it, a window in it, or one of another program that
// is embedded there (lnx-keyboard.cpp)
void OXTLinuxTakeKeyboardFrom(GdkWindow *p_layer, GdkWindow *p_window);

// An image of the pixels of that picture, which has 8 bits for each of red, green, blue and
// alpha; all of the image is opaque (lnximage.cpp)
bool OXTImageBitmapCreateWithGdkPixbuf(GdkPixbuf *p_image, OXTImageBitmap *&r_bitmap);

// The window of ours that the keyboard belongs in when the window manager has put it in the
// backdrop (lnx-backdrop.cpp); nil when no stack is on the screen
Window OXTLinuxGetFocusOfBackdrop(void);

// The cursors of a drag that began in this app (lnx-drag-cursors.cpp): made as the first one
// starts, and freed with the screen
void OXTLinuxDragAndDropInitialize(GdkDisplay *p_display);
void OXTLinuxDragAndDropFinalize(void);
void OXTLinuxDragAndDropSetCursorDragStart(GdkWindow *p_window, OXTImage *p_image);
void OXTLinuxDragAndDropSetCursorForAction(GdkWindow *p_window, OXTDragAction p_action, OXTImage *p_image);

// Whether libgnome is there to open a document or a URL with (LaunchUrl in
// dsklnx.cpp). An engine without windows does not look for it
bool OXTLinuxHasLibGnome(void);

#endif
