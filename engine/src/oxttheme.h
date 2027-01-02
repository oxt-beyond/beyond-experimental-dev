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

#ifndef OXTTHEME_H
#define OXTTHEME_H

#include "parsedef.h"

enum Widget_Type {
    WTHEME_TYPE_UNDEFINED,
    WTHEME_TYPE_ARROW,

    WTHEME_TYPE_CHECKBOX,
    WTHEME_TYPE_PUSHBUTTON,
    WTHEME_TYPE_BEVELBUTTON,
    WTHEME_TYPE_RADIOBUTTON,
    WTHEME_TYPE_OPTIONBUTTON,
	WTHEME_TYPE_OPTIONBUTTONARROW,
	WTHEME_TYPE_OPTIONBUTTONTEXT,
    WTHEME_TYPE_COMBO,
    WTHEME_TYPE_COMBOBUTTON,
    WTHEME_TYPE_COMBOTEXT,
    WTHEME_TYPE_PULLDOWN,
    WTHEME_TYPE_TABPANE,
    WTHEME_TYPE_TAB,
    WTHEME_TYPE_TEXTFIELD_FRAME,
    WTHEME_TYPE_TEXTFIELD_FILL,
    WTHEME_TYPE_SMALLSCROLLBAR,
    WTHEME_TYPE_SCROLLBAR,
    WTHEME_TYPE_SCROLLBAR_TRACK_VERTICAL,
    WTHEME_TYPE_SCROLLBAR_TRACK_HORIZONTAL,
    WTHEME_TYPE_SCROLLBAR_BUTTON_UP,
    WTHEME_TYPE_SCROLLBAR_BUTTON_DOWN,
    WTHEME_TYPE_SCROLLBAR_BUTTON_LEFT,
    WTHEME_TYPE_SCROLLBAR_BUTTON_RIGHT,
    WTHEME_TYPE_SCROLLBAR_THUMB_VERTICAL,
    WTHEME_TYPE_SCROLLBAR_THUMB_HORIZONTAL,
    WTHEME_TYPE_SCROLLBAR_GRIPPER_VERTICAL,
    WTHEME_TYPE_SCROLLBAR_GRIPPER_HORIZONTAL,
    WTHEME_TYPE_LISTBOX_FRAME,
    WTHEME_TYPE_PROGRESSBAR,
    WTHEME_TYPE_PROGRESSBAR_HORIZONTAL,
    WTHEME_TYPE_PROGRESSBAR_VERTICAL,
    WTHEME_TYPE_PROGRESSBAR_CHUNK,
    WTHEME_TYPE_PROGRESSBAR_CHUNK_VERTICAL,
    WTHEME_TYPE_SLIDER,
    WTHEME_TYPE_SLIDER_TRACK_VERTICAL,
    WTHEME_TYPE_SLIDER_TRACK_HORIZONTAL,
    WTHEME_TYPE_SLIDER_THUMB_HORIZONTAL,
    WTHEME_TYPE_SLIDER_THUMB_VERTICAL,
    WTHEME_TYPE_TOOLTIP,
    WTHEME_TYPE_MENUITEMHIGHLIGHT,
    WTHEME_TYPE_GROUP_FRAME,
    WTHEME_TYPE_GROUP_FILL,
    WTHEME_TYPE_SECONDARYGROUP_FRAME,
    WTHEME_TYPE_SECONDARYGROUP_FILL,
    WTHEME_TYPE_MENU,
	WTHEME_TYPE_SPIN
};

enum Widget_DataType {
    WTHEME_DATA_NONE,
    //no extra data
    WTHEME_DATA_SCROLLBAR,
    //pointer to mcwidgetscrollbarinfo structure
    WTHEME_DATA_TABPANE,
    WTHEME_DATA_OXTOBJECT,
    WTHEME_DATA_RECT
    //pointer to mcobject
};


enum Widget_Color {
    WCOLOR_TEXT,
    WCOLOR_HILIGHT,
    WCOLOR_BACK,
    WCOLOR_BORDER
};

enum Widget_Metric {
    WTHEME_METRIC_TABOVERLAP,
    WTHEME_METRIC_TABRIGHTMARGIN,
    WTHEME_METRIC_TABLEFTMARGIN,
    WTHEME_METRIC_TABNONSELECTEDOFFSET,
    WTHEME_METRIC_TABSTARTOFFSET,
    WTHEME_METRIC_OPTIMUMSIZE,
    WTHEME_METRIC_DRAWSIZE,
    WTHEME_METRIC_CONTENTSIZE, //use instead of progressbarborder
    WTHEME_METRIC_PARTSIZE,
    WTHEME_METRIC_TRACKSIZE,
	WTHEME_METRIC_OPTIONBUTTONARROWSIZE,
	WTHEME_METRIC_RADIOBUTTON_INDICATORSIZE,
	WTHEME_METRIC_RADIOBUTTON_INDICATORSPACING,
	WTHEME_METRIC_CHECKBUTTON_INDICATORSIZE,
	WTHEME_METRIC_CHECKBUTTON_INDICATORSPACING,
    WTHEME_METRIC_TABBUTTON_HEIGHT,             // Height of tab buttons, if fixed
};

enum Widget_Part {
    //not related to state but more or less defines what the style of the control or a part in it
    WTHEME_PART_UNDEFINED,
    WTHEME_PART_ALL,
    //for hit testing when it is a hit but the part cannot be specified
    //SCROLLBARS
    WTHEME_PART_ARROW_DEC,
    WTHEME_PART_ARROW_INC,
    WTHEME_PART_TRACK_DEC,
    WTHEME_PART_TRACK_INC,
    WTHEME_PART_THUMB,
    // COMBO
    WTHEME_PART_COMBOBUTTON,
    WTHEME_PART_COMBOTEXT,
	// SPIN
	WTHEME_PART_SPIN_ARROW_UP,
	WTHEME_PART_SPIN_ARROW_DOWN,
	WTHEME_PART_SPIN_ARROW_RIGHT,
	WTHEME_PART_SPIN_ARROW_LEFT
};

enum Widget_ThemeProps {
    WTHEME_PROP_SUPPORTHOVERING,
    WTHEME_PROP_TABSELECTONMOUSEUP,
    WTHEME_PROP_DRAWTABPANEFIRST,
    WTHEME_PROP_TABBUTTONSOVERLAPPANE,
    //theme controls should redraw when mouse is over objects
};



//basic state stuff
#define WTHEME_STATE_CLEAR 0
#define WTHEME_STATE_DISABLED  (1UL << 0)
#define WTHEME_STATE_PRESSED (1UL << 1)
#define WTHEME_STATE_HILITED (1UL << 2)
#define WTHEME_STATE_HASDEFAULT (1UL << 3)
#define WTHEME_STATE_HOVER (1UL << 4)
#define WTHEME_STATE_HASFOCUS (1UL << 5)
#define WTHEME_STATE_READONLY (1UL << 6)
#define WTHEME_STATE_CONTROL_HOVER (1UL << 6)
#define WTHEME_STATE_SUPPRESSDEFAULT (1UL << 7)


//attributes start at 13
//TAB attributes
#define WTHEME_ATT_CLEAR 0
#define WTHEME_ATT_TABRIGHTEDGE (1UL << 13)
#define WTHEME_ATT_TABLEFTEDGE  (1UL << 14)
//#define WTHEME_ATT_TABBEFORESELECTED maps to tableftedge

#define WTHEME_ATT_TABFIRSTSELECTED (1UL << 15)

#define WTHEME_ATT_TABPOSTOP (1UL << 17)
#define WTHEME_ATT_TABPOSBOTTOM (1UL << 18)
#define WTHEME_ATT_TABPOSLEFT (1UL << 19)
#define WTHEME_ATT_TABPOSRIGHT (1UL << 20)
#define WTHEME_ATT_FIRSTTAB (1UL << 21)
#define WTHEME_ATT_LASTTAB (1UL << 22)

//SCROLLBAR attributes
#define WTHEME_ATT_SHOWVALUE (1UL << 13)
#define WTHEME_ATT_SBVERTICAL (1UL << 14)

typedef struct OXTWidgetInfo
{
	Widget_Type type;
	uint4 state;
	uint4 attributes;
	Widget_Part part;
	Widget_DataType datatype;
	void *data;
	OXTObject *whichobject;
	//optional object to be passed along with widget info
}
OXTWidgetInfo;

typedef struct OXTWidgetScrollBarInfo
{
	double startvalue;
	double thumbpos;
	double endvalue;
	double thumbsize;
	double pageinc;
	double lineinc;
}
OXTWidgetScrollbarInfo;


typedef struct _OXTWidgetTabPaneInfo
{
	int gap_start;
	int gap_length;
}
OXTWidgetTabPaneInfo;

// The colours of its own that a menu is hilited in (OXTButton::getmenuhilite):
// what is behind what the pointer is on, and the words on that. nil is the
// system's
struct OXTThemeMenuHilite
{
	OXTColor back;
	OXTColor words;
};

class OXTTheme //base class for all widgets
{
public:
	virtual ~OXTTheme(void) {};
	virtual Boolean load();
	virtual void unload();

	virtual uint2 getthemeid();
	virtual uint2 getthemefamilyid();
	virtual int4 getmetric(Widget_Metric wmetric);
	virtual Boolean iswidgetsupported(Widget_Type wtype);
	virtual void getwidgetrect(const OXTWidgetInfo &winfo, Widget_Metric wmetric, const OXTRectangle &srect, OXTRectangle &drect);
	virtual Boolean drawwidget(OXTDC *dc, const OXTWidgetInfo &winfo, const OXTRectangle &d);
	virtual Widget_Part hittest(const OXTWidgetInfo &winfo, int2 mx, int2 my, const OXTRectangle &drect);
	virtual Boolean getthemepropbool(Widget_ThemeProps themeprop);

	// MW-2011-09-14: [[ Bug 9719 ]] The OXTThemeDrawInfo structure is opaque, but
	//   the metacontext needs to know its size.
	virtual uint32_t getthemedrawinfosize(void);

	virtual bool applythemetotooltipwindow(Window window, const OXTRectangle& rect);
	virtual bool drawtooltipbackground(OXTContext *context, const OXTRectangle& rect);
	virtual bool settooltiptextcolor(OXTContext *context);
	virtual int32_t fetchtooltipstartingheight(void);
	
	virtual bool drawmenubackground(OXTContext *context, const OXTRectangle& dirty, const OXTRectangle& rect, bool with_gutter);
	virtual bool drawmenubarbackground(OXTContext *context, const OXTRectangle& dirty, const OXTRectangle& rect, bool is_active);
	virtual bool drawmenuheaderbackground(OXTContext *context, const OXTRectangle& dirty, OXTButton *button, const OXTThemeMenuHilite *hilite);
	virtual bool drawmenuitembackground(OXTContext *context, const OXTRectangle& dirty, OXTButton *button, const OXTThemeMenuHilite *hilite);
	// Of a menu, as text. It is empty where the theme says nothing of it
	virtual void getmenucolor(Widget_Color p_which, OXTStringRef& r_color);

	virtual bool drawfocusborder(OXTContext *context, const OXTRectangle& dirty, const OXTRectangle& rect);
	virtual bool drawmetalbackground(OXTContext *context, const OXTRectangle& dirty, const OXTRectangle& rect, OXTObject *object);
};

OXTTheme *OXTThemeCreateNative(void);

////////////////////////////////////////////////////////////////////////////////

// The look that controls have. It is one for all of the engine, as the lookAndFeel is

// What draws the controls of the system, or nil with a look that the engine draws
OXTTheme *OXTThemeGetCurrent(void);
// LF_MOTIF, LF_WIN95 or LF_MAC. With a theme it is the one that is the most like it
uint2 OXTThemeGetLook(void);
// (For the functions below, which make and delete the theme)
void OXTThemeSetCurrent(OXTTheme *p_theme, uint2 p_look);

// Chooses one of the three, or the theme of the system with LF_AM. Returns whether that is
// another than before: a system without a theme keeps the look it has
bool OXTThemeSetLook(uint2 p_look);

// Whether some things are drawn as on a Mac, whatever the look is
#if defined(_MACOSX)
const bool kOXTThemeIsAqua = true;
#else
const bool kOXTThemeIsAqua = false;
#endif

// Before anything is drawn
void OXTThemeClear(void);
// Once there is a screen: the theme of the system, if it has one. p_create is what makes it
// (OXTThemeCreateNative), now and when the lookAndFeel changes. It is handed over because the theme
// of a system can need much of the engine, and drawing with a theme needs the class OXTTheme only
typedef OXTTheme *(*OXTThemeCreateCallback)(void);
void OXTThemeOpen(OXTThemeCreateCallback p_create);
void OXTThemeClose(void);

inline bool IsNativeWin(void) { return OXTThemeGetCurrent() != nil && OXTThemeGetCurrent() -> getthemeid() == LF_NATIVEWIN; }
inline bool IsNativeGTK(void) { return OXTThemeGetCurrent() != nil && OXTThemeGetCurrent() -> getthemeid() == LF_NATIVEGTK; }

inline bool IsMacLFAM(void) { return OXTThemeGetCurrent() != nil && OXTThemeGetCurrent() -> getthemeid() == LF_NATIVEMAC; }
inline bool IsMacLF(void) { return OXTThemeGetLook() == LF_MAC || (OXTThemeGetCurrent() != nil && OXTThemeGetCurrent() -> getthemefamilyid() == LF_MAC); }
inline bool IsMacEmulatedLF(void) { return OXTThemeGetLook() == LF_MAC && OXTThemeGetCurrent() == nil; }

////////////////////////////////////////////////////////////////////////////////

#endif

