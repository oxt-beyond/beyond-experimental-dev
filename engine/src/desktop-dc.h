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

#ifndef __OXT_DESKTOP_DC__
#define __OXT_DESKTOP_DC__

#include "uidc.h"
#include "platform.h"

class OXTScreenDC: public OXTUIDC
{
private:
	Boolean menubarhidden;
	
	// Whether a script has asked for the backdrop, and whether it is away nonetheless, while
	// another program is in front (the hideBackdrop)
	bool backdrop_enabled;
	bool m_backdrop_away = false;
	OXTColor backdrop_colour;
	OXTPatternRef backdrop_pattern;
	OXTPlatformWindowRef backdrop_window;
	
	OXTPlatformMenuRef icon_menu;
	
public:
	OXTScreenDC(void);
	virtual ~OXTScreenDC(void);
	
	virtual bool hasfeature(OXTPlatformFeature p_feature);
	
	virtual Boolean open();
	virtual Boolean close(Boolean force);

	virtual OXTNameRef getdisplayname();
	virtual uint2 getmaxpoints(void);
	virtual uint2 getvclass(void);
	virtual uint2 getdepth(void);
	virtual OXTNameRef getvendorname(void);
	virtual uint2 getpad();
	
	virtual OXTColor *getaccentcolors();
	
	virtual uint16_t platform_getwidth(void);
	virtual uint16_t platform_getheight(void);
	virtual bool platform_getdisplays(bool p_effective, OXTDisplayList& x_displays);
	virtual void platform_boundrect(OXTRectangle &rect, Boolean title, Window_mode m, Boolean resizable);
	
	virtual void resetcursors();
	virtual OXTCursorRef createcursor(OXTImageBitmap *image, int2 xhot, int2 yhot);
	virtual void freecursor(OXTCursorRef c);
	
	virtual uintptr_t dtouint(Drawable d);
	virtual Boolean uinttowindow(uintptr_t, Window &w);
	
	virtual void *GetNativeWindowHandle(Window p_window);
	
	virtual void enablebackdrop(void);
	virtual void disablebackdrop(void);
	virtual void configurebackdrop(const OXTColor& p_colour, OXTPatternRef p_pattern);
	virtual void assignbackdrop(Window_mode p_mode, Window p_window);
	virtual void hidebackdrop(bool p_hide);
	virtual void placebackdrop(void);

	virtual void bringprogramtofront(void);
	
	virtual void hidemenu();
	virtual void showmenu();
	virtual void updatemenubar(Boolean force);
	
	virtual OXTColorTransformRef createcolortransform(const OXTColorSpaceInfo& info);
	virtual void destroycolortransform(OXTColorTransformRef transform);
	virtual bool transformimagecolors(OXTColorTransformRef transform, OXTImageBitmap *image);
	
	virtual void beep();
	virtual void getbeep(uint4 which, int4 &r_beep);
	virtual void setbeep(uint4 which, int4 beep);
	
	virtual OXTStack *platform_getstackatpoint(int32_t x, int32_t y);
	virtual void platform_querymouse(int16_t &r_x, int16_t &r_y);
	virtual void platform_setmouse(int16_t p_x, int16_t p_y);
	virtual void grabpointer(Window w);
	virtual void ungrabpointer();
	virtual Boolean abortkey();
	virtual uint2 querymods();
	virtual bool getkeysdown(OXTListRef& r_list);
	virtual Boolean getmouse(uint2 button, Boolean& r_abort);
	virtual Boolean getmouseclick(uint2 button, Boolean& r_abort);
	virtual Boolean wait(real8 duration, Boolean dispatch, Boolean anyevent);
	virtual void flushevents(uint2 e);
	
	virtual void clearIME(Window w);
	virtual void activateIME(Boolean activate);
	virtual void closeIME();
	
	virtual void seticon(uint4 p_icon);
	virtual void seticonmenu(OXTStringRef p_menu);
	virtual void configurestatusicon(uint32_t icon_id, OXTStringRef menu, OXTStringRef tooltip);
	virtual void enactraisewindows(void);
	
	virtual bool listprinters(OXTStringRef& r_printers);
	virtual OXTPrinter *createprinter(void);
	
	virtual bool loadfont(OXTStringRef p_path, bool p_globally, void*& r_loaded_font_handle);
    virtual bool unloadfont(OXTStringRef p_path, bool p_globally, void *r_loaded_font_handle);
	
    // SN-2014-07-23: [[ Bug 12907 ]] File > Import as control > Snapshot from screen
    //  Mismatching types - thus the 'unimplemented' OXTUICDC::snapshot was called instead of the OXTScreenDC one
	virtual OXTImageBitmap *snapshot(OXTRectangle &r, uint4 window, OXTStringRef displayname, OXTPoint *size);
	virtual OXTImageBitmap *snapshotforscript(OXTRectangle &r, uint4 window, OXTStringRef displayname, OXTPoint *size, OXTSnapshotOutcome& r_outcome);
	
	virtual OXTDragAction dodragdrop(Window w, OXTDragActionSet p_allowed_actions, OXTImage *p_image, const OXTPoint* p_image_offset);
    // SN-2014-07-23: [[ Bug 12907 ]] File > Import as control > Snapshot from screen
    //  Update as well OXTSreenDC::createscriptenvironment (and callees)
	virtual OXTScriptEnvironment *createscriptenvironment(OXTStringRef p_language);
	
	// IM-2014-01-28: [[ HiDPI ]] Return true if the platform can detect
	//   desktop changes and will clear the cache when changes occur.
	virtual bool platform_displayinfocacheable(void);
	
	virtual void controlgainedfocus(OXTStack *s, uint32_t id);
	virtual void controllostfocus(OXTStack *s, uint32_t id);
    
    // MW-2014-04-26: [[ Bug 5545 ]] Override this method to defer to the OXTPlatform method.
    virtual void hidecursoruntilmousemoves(void);

    // OXT-Beyond: the macOS cursor's reach below its hot spot (mac-cursor.mm).
    virtual int32_t getcursorextentbelowhotspot(void);
	
	virtual void getsystemappearance(OXTSystemAppearance &r_appearance);

	// OXT-Beyond: the light appearance for a page that is printed
	// (mac-core.mm)
	virtual bool forcelightappearance(bool p_force);
	
	//////////
	
	void showbackdrop(void);
	bool isbackdrop(OXTPlatformWindowRef window);
	void redrawbackdrop(OXTPlatformSurfaceRef p_surface, OXTGRegionRef p_region);
	void mousedowninbackdrop(uint32_t button, uint32_t count);
	void mouseupinbackdrop(uint32_t button, uint32_t count);
	void mousereleaseinbackdrop(uint32_t button);
	
	/////////
	
	bool isiconmenu(OXTPlatformMenuRef menu);
};

#endif
