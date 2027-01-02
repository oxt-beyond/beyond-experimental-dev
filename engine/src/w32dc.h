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
// Presentation Manager for graphics output
//

#ifndef	W32DC_H
#define	W32DC_H

#include "uidc.h"
#include "w32-events.h"

#define CWM_TASKBAR_NOTIFICATION (WM_USER + 1)
#define CWM_RELAUNCH (WM_USER + 3)
// OXT-Beyond: posted to the invisible window when the engine finds that
// Windows' appearance (light or dark) is not the one its colours and windows
// were last set for (OXTWin32FollowSystemAppearance, w32-appearance.cpp)
#define CWM_APPEARANCE_CHANGED (WM_USER + 7)

#define OXT_WIN_CLASS_NAME		"MCWinClass"
#define OXT_WIN_CLASS_NAME_W L"MCWinClassW"
#define OXT_VIDEO_WIN_CLASS_NAME		"MCVideoWinClass"
#define OXT_POPUP_WIN_CLASS_NAME		"MCPopupWinClass"
#define OXT_MENU_WIN_CLASS_NAME		"MCMenuWinClass"
#define OXT_SNAPSHOT_WIN_CLASS_NAME	"MCSnapshotWinClass"
#define OXT_BACKDROP_WIN_CLASS_NAME      "MCBackdropWinClass"
#define OXT_APP_NAME			"LiveCode"
#define OXT_APP_NAME_W		L"LiveCode"

#define REFRESH_RATE			10.0
#define SELECTION_WAIT			5000
#define COL_QUANT			12
#define XLOOKUPSTRING_SIZE		32
#define CONFIGURE_WAIT			0.5

#define fixmaskrop(a) ((a == GXand || a == GXor)?(a == GXand?GXor:GXand):(a == GXandInverted?GXorInverted:GXandInverted))//DEBUG


extern LRESULT CALLBACK OXTPlayerWindowProc(HWND hwnd, UINT msg, WPARAM wParam,
	        LPARAM lParam);
extern LRESULT CALLBACK OXTWindowProc(HWND hwnd, UINT msg,
	                                     WPARAM wParam, LPARAM lParam);
extern LRESULT CALLBACK OXTSnapshotWindowProc(HWND hwnd, UINT msg,
	        WPARAM wParam, LPARAM lParam);
extern LRESULT CALLBACK OXTBackdropWindowProc(HWND hwnd, UINT msg,
	        WPARAM wParam, LPARAM lParam);

// What another copy of the program sends to this one when it starts (w32relaunch.cpp)
extern LRESULT relaunch_receive(const COPYDATASTRUCT *p_data);

class OXTEventnode : public OXTDLlist
{
public:
	HWND hwnd;
	UINT msg;
	WPARAM wParam;
	LPARAM lParam;
	uint2 modifier;
	uint4 time;
	// What the engine found out about it when it came (OXTWindowsEventState)
	KeySym keysym;
	UINT key;
	KeyMove keymove;
	OXTEventnode(const MSG& p_message, const OXTWindowsEventState& p_event, uint2 mod, uint4 t)
	{
		hwnd = p_message.hwnd;
		msg = p_message.message;
		wParam = p_message.wParam;
		lParam = p_message.lParam;
		keysym = p_event.keysym;
		key = p_event.key;
		keymove = p_event.keymove;
		modifier = mod;
		time = t;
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

typedef struct
{
	uint4 red_mask;
	uint4 green_mask;
	uint4 blue_mask;
}
OXTVisualInfo;

#define MAX_POINT_IN_POLYGON   3500

enum OXTCursorKind
{
	// The hidden cursor
	kOXTCursorNone,

	// A standard 'theme' cursor
	kOXTCursorStandard,

	// A custom cursor made from an image
	kOXTCursorCustom
};

struct OXTCursor
{
	OXTCursorKind kind;
	union
	{
		LPCSTR standard;
		HCURSOR custom;
	};
};

// The cursor that the mouse has now (w32-window.cpp). Windows asks for it whenever the mouse
// has moved, and keeps none for a window
void OXTWin32SetCursor(OXTCursorRef p_cursor);

class OXTScreenDC : public OXTUIDC
{
	HDC f_src_dc;
	HDC f_dst_dc;

	OXTEventnode *pendingevents;
	OXTVisualInfo *vis;
	uint2 beeppitch;
	uint2 beepduration;
	Boolean grabbed;
	HANDLE mutex;
	HWND invisiblehwnd;
	UINT mousetimer;

	OXTWindowsEventState m_event;
	OXTWindowsKeyboardState m_keyboard;
	OXTWindowsMouseState m_mouse;

	bool backdrop_active;
	HWND backdrop_window;
	OXTColor backdrop_colour;

	// IM-2014-04-17: [[ Bug 12223 ]] Size and scale of backdrop window
	OXTRectangle m_backdrop_rect;
	OXTGFloat m_backdrop_scale;
	bool m_backdrop_over_taskbar = false;

	// MM-2014-04-08: [[ Bug 12058 ]] Update back_pattern to be a OXTPatternRef.
	OXTPatternRef backdrop_pattern;

	HDC m_printer_dc;

	HANDLE m_srgb_profile;

    int m_main_window_depth = 0;
    HWND m_main_window_current = nullptr;

	uint32_t m_metrics_x_dpi;
	uint32_t m_metrics_y_dpi;
	NONCLIENTMETRICSW m_metrics_non_client;

protected:
	uint2 opened;
public:

#ifdef FEATURE_TASKBAR_ICON
	Boolean f_has_icon;
	HMENU f_icon_menu;
#endif

	int4 input_codepage;

	// in w32dc.cc
	OXTScreenDC();
	virtual ~OXTScreenDC();

	virtual bool hasfeature(OXTPlatformFeature p_feature);

	// in w32dcs.cc
	virtual Boolean open();
	virtual Boolean close(Boolean force);
	
	virtual void resetcursors();
	
	virtual void grabpointer(Window w);
	virtual void ungrabpointer();
	
	virtual OXTNameRef getdisplayname();
	virtual uint2 getwidthmm();
	virtual uint2 getheightmm();
	virtual uint2 getmaxpoints();
	virtual uint2 getvclass();
	virtual uint2 getdepth();

	// IM-2014-01-28: [[ HiDPI ]] Update device_* methods to platform-specific logical coord based methods
	virtual uint16_t platform_getwidth(void);
	virtual uint16_t platform_getheight(void);
	virtual bool platform_getdisplays(bool p_effective, OXTDisplayList& x_displays);
	virtual bool platform_displayinfocacheable(void);
	virtual void platform_boundrect(OXTRectangle &rect, Boolean title, Window_mode m, Boolean resizable);
	virtual void platform_querymouse(int16_t &r_x, int16_t &r_y);
	virtual void platform_setmouse(int16_t p_x, int16_t p_y);
	void setscriptpress(bool p_presses) override;
	virtual OXTStack *platform_getstackatpoint(int32_t x, int32_t y);

	// IM-2014-01-28: [[ HiDPI ]] Convenience methods to convert logical to screen coords and back
	OXTPoint logicaltoscreenpoint(const OXTPoint &p_point);
	OXTPoint screentologicalpoint(const OXTPoint &p_point);
	OXTRectangle logicaltoscreenrect(const OXTRectangle &p_rect);
	OXTRectangle screentologicalrect(const OXTRectangle &p_rect);

	// OXT-Beyond: the Windows cursor's reach below its hot spot (w32dc.cpp).
	virtual int32_t getcursorextentbelowhotspot(void);

	virtual void *GetNativeWindowHandle(Window p_window);

	// A stack's window comes onto the screen, or leaves it, for the main window of a program
	// that has the engine in it (w32-window.cpp)
	void WindowOpens(HWND p_window);
	void WindowCloses(HWND p_window);
	
	virtual void sync(Window w);
	virtual void beep();
	virtual void showtaskbar();
	virtual void hidetaskbar();
	
	// --tperry 11th October 2025: Dark mode detection
	virtual void getsystemappearance(OXTSystemAppearance &r_appearance);

	// OXT-Beyond: the light appearance for a page that is printed (w32-appearance.cpp)
	virtual bool forcelightappearance(bool p_force);

	virtual OXTColorTransformRef createcolortransform(const OXTColorSpaceInfo& info);
	virtual void destroycolortransform(OXTColorTransformRef transform);
	virtual bool transformimagecolors(OXTColorTransformRef transform, OXTImageBitmap *image);

	virtual OXTCursorRef createcursor(OXTImageBitmap *image, int2 xhot, int2 yhot);
	virtual void freecursor(OXTCursorRef c);

    virtual uintptr_t dtouint(Drawable d);
    virtual Boolean uinttowindow(uintptr_t, Window &w);
    virtual void getbeep(uint4 property, int4& r_value);
	virtual void setbeep(uint4 property, int4 beep);
	virtual OXTNameRef getvendorname(void);
	virtual uint2 getpad();
	virtual Window getroot();

	//virtual bool selectrect(OXTRectangle &r_rect);
	virtual OXTImageBitmap *snapshot(OXTRectangle &r, uint4 window, OXTStringRef displayname, OXTPoint *size);

	virtual HRGN BitmapToRegion(OXTImageBitmap *p_bitmap);

	virtual void expose();
	virtual Boolean abortkey();
	virtual uint2 querymods();
	virtual bool getkeysdown(OXTListRef& r_list);
	virtual Boolean getmouse(uint2 button, Boolean& r_abort);
	virtual Boolean getmouseclick(uint2 button, Boolean& r_abort);
	virtual void addmessage(OXTObject *optr, OXTNameRef name, real8 time, OXTParameter *params);
	virtual Boolean wait(real8 duration, Boolean dispatch, Boolean anyevent);
	virtual void flushevents(uint2 e);
	virtual uint1 fontnametocharset(OXTStringRef p_fontname);
	virtual void clearIME(Window w);
	virtual void activateIME(Boolean activate);
	virtual void closeIME();

	virtual void enablebackdrop(void);
	virtual void disablebackdrop(void);

	// MM-2014-04-08: [[ Bug 12058 ]] Update prototype to take a OXTPatternRef.
	virtual void configurebackdrop(const OXTColor& p_color, OXTPatternRef p_pattern);

	virtual void assignbackdrop(enum Window_mode p_mode, Window p_window);
	virtual void hidebackdrop(bool p_hide);
	virtual void placebackdrop(void);

	virtual void bringprogramtofront(void);

	virtual void seticon(uint4 p_icon);
	virtual void seticonmenu(OXTStringRef p_menu);
	virtual void configurestatusicon(uint32_t icon_id, OXTStringRef menu, OXTStringRef tooltip);

	virtual void enactraisewindows(void);
	
	virtual OXTPrinter *createprinter(void);
	virtual bool listprinters(OXTStringRef& r_printers);

	//

    // TD-2013-07-01: [[ DynamicFonts ]]
    virtual bool loadfont(OXTStringRef p_path, bool p_globally, void*& r_loaded_font_handle);
    virtual bool unloadfont(OXTStringRef p_path, bool p_globally, void *r_loaded_font_handle);

	//

	// SN-2014-07-11: [[ Bug 12769 ]] Update the signature - the non-implemented UIDC dodragdrop was called otherwise
	virtual OXTDragAction dodragdrop(Window w, OXTDragActionSet p_allowed_actions, OXTImage *p_image, const OXTPoint* p_image_offset);

	//

	virtual OXTScriptEnvironment *createscriptenvironment(OXTStringRef p_language);

	//

	Boolean isgrabbed();
	void setgrabbed(Boolean newgrab);

	void appendevent(OXTEventnode *tptr);
	// Lets a message wait for its turn, with the modifier keys and the time as they are
	void queueevent(const MSG& p_message);
	void setmods();

	KeySym getkeysym(WPARAM wParam, LPARAM lParam);

	// ("p_taken": a message that has been taken from the queue of Windows already)
	Boolean handle(real8 sleep, Boolean dispatch, Boolean anyevent, Boolean &abort, Boolean &reset,
	               const MSG *p_taken = NULL);

	// Whether addmessage has posted this one: there is a message for a script
	bool iswakeup(const MSG& p_message) const
	{
		return p_message.hwnd == invisiblehwnd && p_message.message == WM_USER;
	}
	// Paints a window that needs it, or handles a timer, although something posted waits,
	// which Windows hands out first
	void handlebehindwakeups(Boolean dispatch, Boolean anyevent, Boolean &abort, Boolean &reset);

	OXTWindowsEventState& getevent(void) { return m_event; }

	// What the window procedure does for a message. Those that give false leave it to
	// Windows to do what it does itself with such a message.

	// (w32-keyboard.cpp)
	void HandleFocus(const MSG& p_message);
	void HandleDeadChar(const MSG& p_message);
	bool HandleChar(MSG& x_message);
	bool HandleKeyDown(const MSG& p_message);
	void HandleKeyUp(const MSG& p_message);
	// What a key has typed, for its keyUp
	void settyped(UINT p_key, uint32_t p_typed);
	bool HandleComposition(const MSG& p_message);
	void HandleInputMethodWindow(const MSG& p_message);

	// (w32-mouse.cpp)
	bool HandleSetCursor(const MSG& p_message);
	void HandleCaptureChanged(const MSG& p_message);
	void HandleCancelMode(const MSG& p_message);
	bool HandleMouseMove(const MSG& p_message);
	void HandleLeaveCheck(void);
	void HandleTimer(void);
	void HandleButton(const MSG& p_message);
	// From now on scripts know what the message says of a button: it is their turn to get
	// it, or they have thrown it away
	void tellbutton(UINT p_message);
	void HandleWheel(const MSG& p_message);

	Boolean getgrabbed();
	HWND getinvisiblewindow();
	void setmousetimer(UINT t);
	UINT getmousetimer();

	Boolean taskbarhidden;

	HDC getsrchdc(void) const;
	HDC getdsthdc(void) const;

	void restackwindows(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam);

	void redrawbackdrop(void);

	void settaskbarstate(bool p_visible);
	void processdesktopchanged(bool p_notify = true, bool p_update_fonts = true);
	void processtaskbarnotify(HWND hwnd, WPARAM wparam, LPARAM lparam);

	uint32_t getscreenxdpi(void) const { return m_metrics_x_dpi; }
	uint32_t getscreenydpi(void) const { return m_metrics_y_dpi; }
	const NONCLIENTMETRICSW& getnonclientmetrics(void) const { return m_metrics_non_client; }

private:
	void startleavecheck(void);
	// Whether the mouse itself rests since a script presses a button
	bool restsduringpress(void);
	// Somebody uses it after all
	void mouseisused(void);

	/* Refetch any system metric information that may be changed by either a
	 * WM_SETTINGCHANGE or WM_DISPALYCHANGE message. */
	void updatemetrics(void);

	void initialisebackdrop(void);
	void finalisebackdrop(void);
};

inline Boolean OXTScreenDC::isgrabbed()
{
	return grabbed;
}

inline void OXTScreenDC::setgrabbed(Boolean newgrab)
{
	grabbed = newgrab;
}

inline HWND OXTScreenDC::getinvisiblewindow(void)
{
	return invisiblehwnd;
}

inline Boolean OXTScreenDC::getgrabbed(void)
{
	return grabbed;
}

inline void OXTScreenDC::setmousetimer(UINT t)
{
	mousetimer = t;
}

inline UINT OXTScreenDC::getmousetimer(void)
{
	return mousetimer;
}

inline HDC OXTScreenDC::getsrchdc(void) const
{
	return f_src_dc;
}

inline HDC OXTScreenDC::getdsthdc(void) const
{
	return f_dst_dc;
}

// OXT-Beyond: the memory DCs, compatible with the screen, that the engine
// measures and draws with outside a window, OXTScreenDC's source and
// destination DCs. In no-UI mode (-ui), and always in the server engine,
// OXTscreen is a plain OXTUIDC, not an OXTScreenDC, and has no DCs (casting
// it to call getsrchdc or getdsthdc read past its end): these then return
// DCs made the same way, once. (Defined in w32flst.cpp.)
HDC OXTWin32GetScreenSourceDC(void);
HDC OXTWin32GetScreenDestinationDC(void);

// A bitmap of 32 bits a pixel, its first row at the top, whose bits the engine can read and
// write too (w32misc.cpp)
bool create_temporary_dib(HDC p_dc, uint4 p_width, uint4 p_height, HBITMAP& r_bitmap, void*& r_bits);

// What the backdrop covers: the main screen but for the taskbar, or with it when a script has
// hidden the taskbar before (w32-backdrop.cpp)
OXTRectangle OXTWindowsGetRectOfBackdrop(const OXTDisplay& p_main, bool p_over_taskbar);

#endif
