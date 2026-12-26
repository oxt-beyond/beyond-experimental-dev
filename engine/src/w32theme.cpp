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

#include "prefix.h"

#include "globdefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "filedefs.h"

#include "mcstring.h"
#include "mctheme.h"
#include "util.h"
#include "globals.h"
#include "osspec.h"

#include "context.h"
#include "button.h"

#include "w32dc.h"
#include "w32theme.h"

#include "exec.h"
#include "graphics_util.h"
#include "resolution.h"
#include "theme-pixels.h"

// The header contains nothing without this define for the Win7 SDK
#undef _WIN32_WINNT
#define _WIN32_WINNT 0x600

#include <uxtheme.h>

////////////////////////////////////////////////////////////////////////////////

// Generic state constants
#define TS_NORMAL    1
 #define TS_HOVER     2
 #define TS_ACTIVE    3
 #define TS_DISABLED  4
 #define TS_FOCUSED   5
#define TS_CONTROL_HOVER 5 // 'Hover' state for scrollbars

// Button constants
#define BP_BUTTON    1
 #define BP_RADIO     2
 #define BP_CHECKBOX  3
#define BP_GROUPBOX 4

// Textfield constants
#define TFP_TEXTFIELD 1
 #define TFS_READONLY  6

// Treeview/listbox constants
#define TREEVIEW_BODY 1

// Scrollbar constants
#define SP_BUTTON          1
 #define SP_THUMBHOR        2
 #define SP_THUMBVERT       3
 #define SP_TRACKSTARTHOR   4
 #define SP_TRACKENDHOR     5
 #define SP_TRACKSTARTVERT  6
 #define SP_TRACKENDVERT    7
 #define SP_GRIPPERHOR      8
 #define SP_GRIPPERVERT     9

#define SLIDERP_TRACKHOR 1
#define SLIDERP_TRACKVERT 2
#define SLIDERP_THUMBHOR 4
#define SLIDERP_THUMBVERT 8

#define SLIDERP_THUMBDISABLED 5



// Progress bar constants
#define PP_BAR             1
 #define PP_BARVERT         2
 #define PP_CHUNK           3
 #define PP_CHUNKVERT       4


// Tab constants
#define TABP_TAB             4
#define TABP_TAB_SELECTED    5
#define TABP_PANELS          9
#define TABP_PANEL           9


// Tooltip constants
#define TTP_STANDARD         1

// Dropdown constants
#define CBP_DROPMARKER       1
#define CBP_READONLY		 5
#define CBP_DROPDOWNBUTTONRIGHT 6


enum {
	MENU_MENUITEM_TMSCHEMA = 1,
	MENU_MENUDROPDOWN_TMSCHEMA = 2,
	MENU_MENUBARITEM_TMSCHEMA = 3,
	MENU_MENUBARDROPDOWN_TMSCHEMA = 4,
	MENU_CHEVRON_TMSCHEMA = 5,
	MENU_SEPARATOR_TMSCHEMA = 6,
	MENU_BARBACKGROUND = 7,
	MENU_BARITEM = 8,
	MENU_POPUPBACKGROUND = 9,
	MENU_POPUPBORDERS = 10,
	MENU_POPUPCHECK = 11,
	MENU_POPUPCHECKBACKGROUND = 12,
	MENU_POPUPGUTTER = 13,
	MENU_POPUPITEM = 14,
	MENU_POPUPSEPARATOR = 15,
	MENU_POPUPSUBMENU = 16,
	MENU_SYSTEMCLOSE = 17,
	MENU_SYSTEMMAXIMIZE = 18,
	MENU_SYSTEMMINIMIZE = 19,
	MENU_SYSTEMRESTORE = 20,
};

enum {
	MB_ACTIVE = 1,
	MB_INACTIVE = 2,
};

enum {
	MBI_NORMAL = 1,
	MBI_HOT = 2,
	MBI_PUSHED = 3,
	MBI_DISABLED = 4,
	MBI_DISABLEDHOT = 5,
	MBI_DISABLEDPUSHED = 6,
};

enum {
	MC_CHECKMARKNORMAL = 1,
	MC_CHECKMARKDISABLED = 2,
	MC_BULLETNORMAL = 3,
	MC_BULLETDISABLED = 4,
};

enum {
	MCB_DISABLED = 1,
	MCB_NORMAL = 2,
	MCB_BITMAP = 3,
};

enum {
	MPI_NORMAL = 1,
	MPI_HOT = 2,
	MPI_DISABLED = 3,
	MPI_DISABLEDHOT = 4,
};

enum {
	MSM_NORMAL = 1,
	MSM_DISABLED = 2,
};

typedef HANDLE HPAINTBUFFER;

typedef HANDLE (WINAPI*OpenThemeDataPtr)(HWND hwnd, LPCWSTR pszClassList);
typedef HRESULT (WINAPI*CloseThemeDataPtr)(HANDLE hTheme);
typedef HRESULT (WINAPI*DrawThemeBackgroundPtr)(HANDLE hTheme, HDC hdc, int iPartId,
        int iStateId, const RECT *pRect,
        const RECT* pClipRect);
typedef HRESULT (WINAPI*GetThemeContentRectPtr)(HANDLE hTheme, HDC hdc, int iPartId,
        int iStateId, const RECT* pRect,
        RECT* pContentRect);
typedef HRESULT (WINAPI*GetThemePartSizePtr)(HANDLE hTheme, HDC hdc, int iPartId,
        int iStateId, RECT* prc, int ts,
        SIZE* psz);
typedef HRESULT (WINAPI*GetThemeFontPtr)(HANDLE hTheme, HDC hdc, int iPartId,
        int iStateId, int iPropId, OUT LOGFONT* pFont);
typedef HRESULT (WINAPI*GetThemeSysFontPtr)(HANDLE hTheme, int iFontId, OUT LOGFONT* pFont);
typedef HRESULT (WINAPI*GetThemeColorPtr)(HANDLE hTheme, HDC hdc, int iPartId,
        int iStateId, int iPropId, OUT COLORREF* pFont);
typedef HRESULT (WINAPI*GetThemeTextMetricsPtr)(HANDLE hTheme, OPTIONAL HDC hdc, int iPartId,
        int iStateId, OUT TEXTMETRICA* ptm);
typedef HRESULT (WINAPI *GetThemeBackgroundRegionPtr)(HANDLE hTheme, OPTIONAL HDC hdc, int iPartId,
				int iStateId, const RECT *pRect, HRGN *pRegion);
typedef HRESULT (WINAPI *DrawThemeBackgroundExPtr)(HANDLE hTheme, HDC hdc, 
    int iPartId, int iStateId, const RECT *pRect, OPTIONAL const DTBGOPTS *pOptions);
typedef HPAINTBUFFER (WINAPI *BeginBufferedPaintPtr)(HDC hdcTarget, const RECT *prcTarget, BP_BUFFERFORMAT dwFormat,
												BP_PAINTPARAMS *pPaintParams, HDC *phdc);
typedef HRESULT (WINAPI *EndBufferedPaintPtr)(HPAINTBUFFER hBufferedPaint, BOOL fUpdateTarget);
typedef HRESULT (WINAPI *BufferedPaintClearPtr)(HPAINTBUFFER hBufferedPaint, const RECT *prc);
typedef HRESULT (WINAPI *GetBufferedPaintBitsPtr)(HPAINTBUFFER hBufferedPaint, RGBQUAD **ppbBuffer, int *pcxRow);

static OpenThemeDataPtr openTheme = NULL;
static CloseThemeDataPtr closeTheme = NULL;
static DrawThemeBackgroundPtr drawThemeBG = NULL;
static DrawThemeBackgroundExPtr drawThemeBGEx = NULL;
static GetThemeContentRectPtr getThemeContentRect = NULL;
static GetThemePartSizePtr getThemePartSize = NULL;
static GetThemeFontPtr getThemeFont = NULL;
static GetThemeSysFontPtr getThemeSysFont = NULL;
static GetThemeColorPtr getThemeColor = NULL;
static GetThemeTextMetricsPtr getThemeTextMetrics = NULL;
static GetThemeBackgroundRegionPtr getThemeBackgroundRegion = NULL;
static BeginBufferedPaintPtr beginBufferedPaint = NULL;
static EndBufferedPaintPtr endBufferedPaint = NULL;
static BufferedPaintClearPtr bufferedPaintClear = NULL;
static GetBufferedPaintBitsPtr getBufferedPaintBits = NULL;

#define NMENUCOLORS 4
static MCStringRef menucolors[NMENUCOLORS];


static char menucolorsregs[][255] = {
                                        "HKEY_CURRENT_USER\\Control Panel\\Colors\\MenuText",
                                        "HKEY_CURRENT_USER\\Control Panel\\Colors\\MenuHilight",
                                        "HKEY_CURRENT_USER\\Control Panel\\Colors\\Menu",
                                        "HKEY_CURRENT_USER\\Control Panel\\Colors\\ButtonShadow"
                                    };

#define FIXED_THUMB_SIZE 17

Boolean MCNativeTheme::load()
{
	if (mThemeDLL != NULL)
		return True;
	mThemeDLL = NULL;
	mButtonTheme = NULL;
	mTextFieldTheme = NULL;
	mTooltipTheme = NULL;
	mToolbarTheme = NULL;
	mRebarTheme = NULL;
	mProgressTheme = NULL;
	mScrollbarTheme = NULL;
	mSmallScrollbarTheme = NULL;
	mStatusbarTheme = NULL;
	mTabTheme = NULL;
	mTreeViewTheme = NULL;
	mComboBoxTheme = NULL;
	mSliderTheme = NULL;
	mHeaderTheme = NULL;
	mMenuTheme = NULL;
	mSpinTheme = NULL;
	mThemeDLL = (MCSysModuleHandle)LoadLibraryA("UxTheme.dll");
	if (mThemeDLL == NULL)
		return False;

	openTheme = (OpenThemeDataPtr)GetProcAddress((HMODULE)mThemeDLL, "OpenThemeData");
	closeTheme = (CloseThemeDataPtr)GetProcAddress((HMODULE)mThemeDLL, "CloseThemeData");
	drawThemeBG = (DrawThemeBackgroundPtr)GetProcAddress((HMODULE)mThemeDLL, "DrawThemeBackground");
	getThemeContentRect = (GetThemeContentRectPtr)GetProcAddress((HMODULE)mThemeDLL, "GetThemeBackgroundContentRect");
	getThemePartSize = (GetThemePartSizePtr)GetProcAddress((HMODULE)mThemeDLL, "GetThemePartSize");
	getThemeSysFont = (GetThemeSysFontPtr)GetProcAddress((HMODULE)mThemeDLL, "GetThemeSysFont");
	getThemeColor = (GetThemeColorPtr)GetProcAddress((HMODULE)mThemeDLL, "GetThemeColor");
	getThemeBackgroundRegion = (GetThemeBackgroundRegionPtr)GetProcAddress((HMODULE)mThemeDLL, "GetThemeBackgroundRegion");
	beginBufferedPaint = (BeginBufferedPaintPtr)GetProcAddress((HMODULE)mThemeDLL, "BeginBufferedPaint");
	endBufferedPaint = (EndBufferedPaintPtr)GetProcAddress((HMODULE)mThemeDLL, "EndBufferedPaint");
	bufferedPaintClear = (BufferedPaintClearPtr)GetProcAddress((HMODULE)mThemeDLL, "BufferedPaintClear");
	getBufferedPaintBits = (GetBufferedPaintBitsPtr)GetProcAddress((HMODULE)mThemeDLL, "GetBufferedPaintBits");

	drawThemeBGEx = (DrawThemeBackgroundExPtr)GetProcAddress((HMODULE)mThemeDLL, "DrawThemeBackgroundEx");

	uint2 i;
    MCExecContext ctxt(nil, nil, nil);
	for (i = 0; i < NMENUCOLORS; i++)
	{
		menucolors[i] = nil;

        MCAutoStringRef t_type, t_error, t_string_value;
        MCAutoValueRef t_value;
        if (MCS_query_registry(MCSTR(menucolorsregs[i]), &t_value, &t_type, &t_error)
            && *t_value != nil
            && ctxt . ConvertToMutableString(*t_value, &t_string_value)
            && MCStringFindAndReplaceChar(*t_string_value, ' ', ',', kMCCompareExact))
		{
			/* UNCHECKED */ MCStringCopy(*t_string_value, menucolors[i]);
		}
	}
	
	if (MCmajorosversion >= MCOSVersionMake(6,0,0))
		mMenuTheme = (MCWinSysHandle)openTheme(NULL, L"Menu");

	return GetTheme(WTHEME_TYPE_PUSHBUTTON) != NULL;
}


void MCNativeTheme::unload()
{
	if (mThemeDLL == NULL)
		return;
	uint2 i;
	for (i = 0; i < NMENUCOLORS; i++)
	{
		if (menucolors[i] != nil)
		{
			MCValueRelease(menucolors[i]);
			menucolors[i] = nil;
		}
	}
	CloseData();
	if (mThemeDLL)
		FreeLibrary((HMODULE)mThemeDLL);
	mThemeDLL = NULL;
}

MCWinSysHandle MCNativeTheme::GetTheme(Widget_Type wtype)
{
	if (!mThemeDLL)
		return NULL;
	switch (wtype)
	{

	case WTHEME_TYPE_CHECKBOX:
	case WTHEME_TYPE_PUSHBUTTON:
	case WTHEME_TYPE_RADIOBUTTON:
	case WTHEME_TYPE_GROUP_FRAME:
	case WTHEME_TYPE_GROUP_FILL:
	case WTHEME_TYPE_SECONDARYGROUP_FRAME:
	case WTHEME_TYPE_SECONDARYGROUP_FILL:
		{
			if (!mButtonTheme)
				mButtonTheme = (MCWinSysHandle)openTheme(NULL, L"Button");
			return mButtonTheme;
		}
	case WTHEME_TYPE_TEXTFIELD:
	case WTHEME_TYPE_TEXTFIELD_FRAME:
	case WTHEME_TYPE_TEXTFIELD_FILL:
	case WTHEME_TYPE_COMBOFRAME:
	case WTHEME_TYPE_COMBOTEXT:
		{
			if (!mTextFieldTheme)
				mTextFieldTheme = (MCWinSysHandle)openTheme(NULL, L"Edit");
			return mTextFieldTheme;
		}
	case WTHEME_TYPE_TOOLTIP:
		{
			if (!mTooltipTheme)
				mTooltipTheme = (MCWinSysHandle)openTheme(NULL, L"Tooltip");
			return mTooltipTheme;
		}
	case WTHEME_TYPE_PROGRESSBAR:
	case WTHEME_TYPE_PROGRESSBAR_HORIZONTAL:
	case WTHEME_TYPE_PROGRESSBAR_VERTICAL:
	case WTHEME_TYPE_PROGRESSBAR_CHUNK:
	case WTHEME_TYPE_PROGRESSBAR_CHUNK_VERTICAL:
		{
			if (!mProgressTheme)
				mProgressTheme = (MCWinSysHandle)openTheme(NULL, L"Progress");
			return mProgressTheme;
		}
	case WTHEME_TYPE_TAB:
	case WTHEME_TYPE_TABPANE:
		{
			if (!mTabTheme)
				mTabTheme = (MCWinSysHandle)openTheme(NULL, L"Tab");
			return mTabTheme;
		}

	case WTHEME_TYPE_SMALLSCROLLBAR:
	case WTHEME_TYPE_SMALLSCROLLBAR_BUTTON_UP:
	case WTHEME_TYPE_SMALLSCROLLBAR_BUTTON_DOWN:
	case WTHEME_TYPE_SMALLSCROLLBAR_BUTTON_LEFT:
	case WTHEME_TYPE_SMALLSCROLLBAR_BUTTON_RIGHT:

		{
			if (!mSmallScrollbarTheme)
				mSmallScrollbarTheme = (MCWinSysHandle)openTheme(NULL, L"Spin");
			return mSmallScrollbarTheme;
		}
	case WTHEME_TYPE_SCROLLBAR:
	case WTHEME_TYPE_SCROLLBAR_TRACK_VERTICAL:
	case WTHEME_TYPE_SCROLLBAR_TRACK_HORIZONTAL:
	case WTHEME_TYPE_SCROLLBAR_BUTTON_UP:
	case WTHEME_TYPE_SCROLLBAR_BUTTON_DOWN:
	case WTHEME_TYPE_SCROLLBAR_BUTTON_LEFT:
	case WTHEME_TYPE_SCROLLBAR_BUTTON_RIGHT:
	case WTHEME_TYPE_SCROLLBAR_THUMB_VERTICAL:
	case WTHEME_TYPE_SCROLLBAR_THUMB_HORIZONTAL:
	case WTHEME_TYPE_SCROLLBAR_GRIPPER_VERTICAL:
	case WTHEME_TYPE_SCROLLBAR_GRIPPER_HORIZONTAL:
		{
			if (!mScrollbarTheme)
				mScrollbarTheme = (MCWinSysHandle)openTheme(NULL, L"Scrollbar");
			return mScrollbarTheme;
		}
	case WTHEME_TYPE_SLIDER:
	case WTHEME_TYPE_SLIDER_TRACK_HORIZONTAL:
	case WTHEME_TYPE_SLIDER_TRACK_VERTICAL:
	case WTHEME_TYPE_SLIDER_THUMB_HORIZONTAL:
	case WTHEME_TYPE_SLIDER_THUMB_VERTICAL:
		{
			if (!mSliderTheme)
				mSliderTheme = (MCWinSysHandle)openTheme(NULL, L"Trackbar");
			return mSliderTheme;
		}
	case WTHEME_TYPE_OPTIONBUTTON:
	case WTHEME_TYPE_OPTIONBUTTONTEXT:
	case WTHEME_TYPE_OPTIONBUTTONARROW:
		if (MCmajorosversion < MCOSVersionMake(6,0,0))
			return NULL;
	case WTHEME_TYPE_COMBOBUTTON:
	case WTHEME_TYPE_COMBO:
		{
			if (!mComboBoxTheme)
				mComboBoxTheme = (MCWinSysHandle)openTheme(NULL, L"Combobox");
			return mComboBoxTheme;
		}
	case WTHEME_TYPE_TREEVIEW_HEADER_CELL:
	case WTHEME_TYPE_TREEVIEW_HEADER_SORTARROW:
		{
			if (!mHeaderTheme)
				mHeaderTheme = (MCWinSysHandle)openTheme(NULL, L"Header");
			return mHeaderTheme;
		}
	case WTHEME_TYPE_LISTBOX:
	case WTHEME_TYPE_LISTBOX_LISTITEM:
	case WTHEME_TYPE_TREEVIEW:
	case WTHEME_TYPE_TREEVIEW_TWISTY_OPEN:
	case WTHEME_TYPE_TREEVIEW_TREEITEM:
		{
			if (!mTreeViewTheme)
				mTreeViewTheme = (MCWinSysHandle)openTheme(NULL, L"Listview");
			return mTreeViewTheme;
		}
	case WTHEME_TYPE_SPIN:
		{
			if (!mSpinTheme)
				mSpinTheme = (MCWinSysHandle)openTheme(NULL, L"Spin");
			return mSpinTheme;
		}
	}
	return NULL;
}

void MCNativeTheme::CloseData()
{
	if (mToolbarTheme)
	{
		closeTheme(mToolbarTheme);
		mToolbarTheme = NULL;
	}
	if (mScrollbarTheme)
	{
		closeTheme(mScrollbarTheme);
		mScrollbarTheme = NULL;
	}
	if (mSmallScrollbarTheme)
	{
		closeTheme(mSmallScrollbarTheme);
		mSmallScrollbarTheme = NULL;
	}
	if (mRebarTheme)
	{
		closeTheme(mRebarTheme);
		mRebarTheme = NULL;
	}
	if (mProgressTheme)
	{
		closeTheme(mProgressTheme);
		mProgressTheme = NULL;
	}
	if (mButtonTheme)
	{
		closeTheme(mButtonTheme);
		mButtonTheme = NULL;
	}
	if (mTextFieldTheme)
	{
		closeTheme(mTextFieldTheme);
		mTextFieldTheme = NULL;
	}
	if (mTooltipTheme)
	{
		closeTheme(mTooltipTheme);
		mTooltipTheme = NULL;
	}
	if (mSliderTheme)
	{
		closeTheme(mSliderTheme);
		mTooltipTheme = NULL;
	}
	if (mStatusbarTheme)
	{
		closeTheme(mStatusbarTheme);
		mStatusbarTheme = NULL;
	}
	if (mTabTheme)
	{
		closeTheme(mTabTheme);
		mTabTheme = NULL;
	}
	if (mTreeViewTheme)
	{
		closeTheme(mTreeViewTheme);
		mTreeViewTheme = NULL;
	}
	if (mComboBoxTheme)
	{
		closeTheme(mComboBoxTheme);
		mComboBoxTheme = NULL;
	}
	if (mHeaderTheme)
	{
		closeTheme(mHeaderTheme);
		mHeaderTheme = NULL;
	}
}

Boolean MCNativeTheme::iswidgetsupported(Widget_Type wtype)
{

	HANDLE htheme = GetTheme(wtype);
	return htheme != NULL;

}

int4 MCNativeTheme::getmetric(Widget_Metric wmetric)
{
	switch (wmetric)
	{
	case WTHEME_METRIC_TABSTARTOFFSET:
		return 2;
		break;
	case WTHEME_METRIC_TABOVERLAP:
		return -1;
		break;
	case WTHEME_METRIC_TABNONSELECTEDOFFSET:
		return 2;
		break;
	case WTHEME_METRIC_TABRIGHTMARGIN:
		return 12;
	case WTHEME_METRIC_TABLEFTMARGIN:
		return 11;
		break;
	case WTHEME_METRIC_COMBOSIZE:
		return -1;
		break;
	// MH-2007-03-16 [[ Bug 3598 ]] Adding in support for option menu button arrow size for appropriate clipping.
	case WTHEME_METRIC_OPTIONBUTTONARROWSIZE:
		return 20;
		break;
	}
	return 0;
}

int4 MCNativeTheme::getwidgetmetric(const MCWidgetInfo &winfo, Widget_Metric wmetric)
{
	return 0;
}

Boolean MCNativeTheme::getthemepropbool(Widget_ThemeProps themeprop)
{
	if (themeprop == WTHEME_PROP_SUPPORTHOVERING)
		return True;
	return False;
}

Widget_Part MCNativeTheme::hittest(const MCWidgetInfo &winfo, int2 mx, int2 my, const MCRectangle &drect)
{

	switch (winfo.type)
	{
	case WTHEME_TYPE_SLIDER:
	case WTHEME_TYPE_SCROLLBAR:
	case WTHEME_TYPE_SMALLSCROLLBAR:
		return hittestscrollcontrols(winfo,mx,my,drect);
		break;
	default:
		return MCU_point_in_rect(drect, mx, my)?WTHEME_PART_ALL:WTHEME_PART_UNDEFINED;
		break;
	}
}



Widget_Part MCNativeTheme::hittestscrollcontrols(const MCWidgetInfo &winfo, int2 mx,int2 my, const MCRectangle &drect)
{
	Widget_Part wpart = WTHEME_PART_UNDEFINED;
	MCRectangle sbincarrowrect,sbdecarrowrect, sbthumbrect, sbinctrackrect, sbdectrackrect;
	getscrollbarrects(winfo, drect, sbincarrowrect, sbdecarrowrect, sbthumbrect,sbinctrackrect,sbdectrackrect);
	if (MCU_point_in_rect(sbincarrowrect, mx, my))
		wpart = WTHEME_PART_ARROW_INC;
	else if (MCU_point_in_rect(sbinctrackrect, mx, my))
		wpart = WTHEME_PART_TRACK_INC;
	else if (MCU_point_in_rect(sbthumbrect, mx, my))
		wpart = WTHEME_PART_THUMB;
	else if (MCU_point_in_rect(sbdectrackrect, mx, my))
		wpart = WTHEME_PART_TRACK_DEC;
	else if (MCU_point_in_rect(sbdecarrowrect, mx, my))
		wpart = WTHEME_PART_ARROW_DEC;

	bool t_vertical;
	t_vertical = (winfo . attributes & WTHEME_ATT_SBVERTICAL) != 0;
	if ((t_vertical && drect . width * 2 >= drect . height) || (!t_vertical && drect . height * 2 >= drect . width))
	{
		if (wpart == WTHEME_PART_ARROW_INC)
			wpart = WTHEME_PART_ARROW_DEC;
		else if (wpart == WTHEME_PART_ARROW_DEC)
			wpart = WTHEME_PART_ARROW_INC;
	}

	return wpart;
}

// OXT-Beyond: the dots per inch that the theme's sizes and pictures are for:
// 144 at 150 percent, when the engine draws in the pixels of the screen. When
// it doesn't, Windows enlarges what the engine has drawn, and they are those
// of 96. (A DC is asked, and not MCscreen, which is a plain MCUIDC without a
// user interface: w32dc.h.)
static int32_t MCThemeGetScreenDPI(HDC p_dc)
{
	return MCResGetUsePixelScaling() ? GetDeviceCaps(p_dc, LOGPIXELSX) : 96;
}


void MCNativeTheme::getwidgetrect(const MCWidgetInfo &winfo, Widget_Metric wmetric, const MCRectangle &srect,
                                  MCRectangle &drect)
{
	if (wmetric == WTHEME_METRIC_PARTSIZE || wmetric == WTHEME_METRIC_CONTENTSIZE && winfo.type == WTHEME_TYPE_COMBOTEXT && winfo . part == WTHEME_PART_COMBOTEXT)
	{
		switch (winfo.type)
		{
		case WTHEME_TYPE_SCROLLBAR:
		case WTHEME_TYPE_PROGRESSBAR:
		case WTHEME_TYPE_SLIDER:
			{
				MCRectangle sbincarrowrect,sbdecarrowrect, sbthumbrect, sbinctrackrect, sbdectrackrect;
				getscrollbarrects(winfo, srect, sbincarrowrect, sbdecarrowrect, sbthumbrect,sbinctrackrect,sbdectrackrect);
				switch (winfo.part)
				{
				case WTHEME_PART_ARROW_DEC:
					drect = sbdecarrowrect;
					break;
				case WTHEME_PART_ARROW_INC:
					drect = sbincarrowrect;
					break;
				case WTHEME_PART_TRACK_DEC:
					drect = sbdectrackrect;
					break;
				case WTHEME_PART_TRACK_INC:
					drect = sbinctrackrect;
					break;
				case WTHEME_PART_THUMB:
					drect = sbthumbrect;
					break;
				}
				return;
			}
		case WTHEME_TYPE_COMBO:
		case WTHEME_TYPE_COMBOTEXT:
			{
				MCRectangle combobuttonrect = srect;
				MCWidgetInfo twinfo = winfo;
				twinfo.type = WTHEME_TYPE_COMBOBUTTON;
				uint1 comboframesize = 1;//we should query comboframe value
				int4 t_button_size;
				t_button_size = srect . height - 2;

				combobuttonrect.x = srect . x + srect . width - comboframesize - t_button_size;
				combobuttonrect.y = srect . y + 1 + ((srect . height - 2) - t_button_size) / 2;
				combobuttonrect.width = t_button_size;
				combobuttonrect.height = t_button_size;
				if (winfo.part == WTHEME_PART_COMBOTEXT)
				{
					if (wmetric == WTHEME_METRIC_CONTENTSIZE)
					{
						drect = MCU_reduce_rect(srect,comboframesize);
						drect.width -= combobuttonrect . width;
					}
					else
						drect = srect;
				}
				else if (winfo.part == WTHEME_PART_COMBOBUTTON)
					drect = combobuttonrect;
				return;
			}
		}
		MCTheme::getwidgetrect(winfo,wmetric,srect,drect);
	}
	else
	{
		RECT trect;
		HANDLE htheme = GetTheme(winfo.type);
		if (!htheme)
			return;
		int4 part, state;
		Boolean res = GetThemePartAndState(winfo, part, state);
		if (!res)
			return;
		SetRect(&trect,srect.x,srect.y,
		        srect.width+srect.x,srect.height+srect.y);
		// OXT-Beyond: has a DC in no-UI mode too (w32dc.h)
		HDC tdc = MCWin32GetScreenSourceDC();
		if (!tdc)
			return;
		if (wmetric == WTHEME_METRIC_CONTENTSIZE)
		{
			RECT contentrect;
			if (getThemeContentRect && getThemeContentRect(htheme, tdc, part, state, &trect,&contentrect) == S_OK)
			{
				drect.x = (int2)contentrect.left;
				drect.y = (int2)contentrect.top;
				drect.width = uint2(contentrect.right - contentrect.left);
				drect.height = uint2(contentrect.bottom - contentrect.top);
			}
			return;
		}
		else
		{
			THEMESIZE themesize = TS_MIN;
			if (wmetric == WTHEME_METRIC_OPTIMUMSIZE)
				themesize = TS_TRUE;
			else if (wmetric == WTHEME_METRIC_DRAWSIZE)
				themesize = TS_DRAW;
			SIZE tsize;
			if (getThemePartSize && getThemePartSize(htheme, tdc, part, state, &trect, themesize, &tsize) == S_OK)
			{
				drect.x = srect.x;
				drect.y = srect.y;
				// OXT-Beyond: the size is in pixels of the screen, and was
				// taken for points: at 150 percent a slider's knob was half
				// as large again, and its tip was cut off (theme-pixels.h)
				int32_t t_dpi;
				t_dpi = MCThemeGetScreenDPI(tdc);
				drect.width = (uint2)MCThemePointsForPixels(tsize.cx, t_dpi);
				drect.height = (uint2)MCThemePointsForPixels(tsize.cy, t_dpi);
				return;
			}
		}
		MCTheme::getwidgetrect(winfo,wmetric,srect,drect);
	}
}

uint2 MCNativeTheme::getthemeid()
{
	return LF_NATIVEWIN; //it's a native windows theme
}

void MCNativeTheme::getthemecolor(const MCWidgetInfo &winfo, Widget_Color ctype, MCStringRef &r_colorbuf)
{
	if (winfo.type == WTHEME_TYPE_MENU)
	{
		switch (ctype)
		{
            case WCOLOR_TEXT:
                {
                    //-- tperry 11th November 2025: Check dark mode first, ignore registry colors
                    MCSystemAppearance t_appearance;
                    MCscreen->getsystemappearance(t_appearance);
                    bool t_is_dark = (t_appearance == kMCSystemAppearanceDark);
                    
                    if (t_is_dark)
                        /* UNCHECKED */ MCStringCreateWithCString("255,255,255", r_colorbuf);
                    else if (menucolors[0] != nil)
                        r_colorbuf = MCValueRetain(menucolors[0]);
                    else
                        /* UNCHECKED */ MCStringCreateWithCString("0,0,0", r_colorbuf);
                }
                break;
            case WCOLOR_HILIGHT:
                if (menucolors[1] != nil)
                    r_colorbuf = MCValueRetain(menucolors[1]);
                else
                    /* UNCHECKED */ MCStringCreateWithCString("255,0,0", r_colorbuf);
                break;
            case WCOLOR_BACK:
                {
                    //-- tperry 11th November 2025: Check dark mode first, ignore registry colors
                    MCSystemAppearance t_appearance;
                    MCscreen->getsystemappearance(t_appearance);
                    bool t_is_dark = (t_appearance == kMCSystemAppearanceDark);
                    
                    if (t_is_dark)
                        /* UNCHECKED */ MCStringCreateWithCString("32,32,32", r_colorbuf);
                    else if (menucolors[2] != nil)
                        r_colorbuf = MCValueRetain(menucolors[2]);
                    else
                        /* UNCHECKED */ MCStringCreateWithCString("240,240,240", r_colorbuf);
                }
                break;
            case WCOLOR_BORDER:
                if (menucolors[3] != nil)
                    r_colorbuf = MCValueRetain(menucolors[3]);
                else
                    /* UNCHECKED */ MCStringCreateWithCString("155,155,155", r_colorbuf);
                break;
		}
	}
	else if (winfo.type == WTHEME_TYPE_OPTIONBUTTON || winfo.type == WTHEME_TYPE_OPTIONBUTTONTEXT)
	{
		//-- tperry 11th November 2025: Handle option menu colors for dark mode
		MCSystemAppearance t_appearance;
		MCscreen->getsystemappearance(t_appearance);
		bool t_is_dark = (t_appearance == kMCSystemAppearanceDark);
		
		switch (ctype)
		{
			case WCOLOR_TEXT:
				if (t_is_dark)
					/* UNCHECKED */ MCStringCreateWithCString("255,255,255", r_colorbuf);
				else
					/* UNCHECKED */ MCStringCreateWithCString("0,0,0", r_colorbuf);
				break;
			case WCOLOR_BACK:
				if (t_is_dark)
					/* UNCHECKED */ MCStringCreateWithCString("32,32,32", r_colorbuf);
				else
					/* UNCHECKED */ MCStringCreateWithCString("255,255,255", r_colorbuf);
				break;
			default:
				r_colorbuf = MCValueRetain(kMCEmptyString);
				break;
		}
	}
	else if (winfo.type == WTHEME_TYPE_PUSHBUTTON || 
	         winfo.type == WTHEME_TYPE_CHECKBOX || 
	         winfo.type == WTHEME_TYPE_RADIOBUTTON)
	{
		//-- tperry 11th November 2025: Handle button/checkbox/radio colors for dark mode
		MCSystemAppearance t_appearance;
		MCscreen->getsystemappearance(t_appearance);
		bool t_is_dark = (t_appearance == kMCSystemAppearanceDark);
		
		switch (ctype)
		{
			case WCOLOR_TEXT:
				if (t_is_dark)
					/* UNCHECKED */ MCStringCreateWithCString("255,255,255", r_colorbuf);
				else
					/* UNCHECKED */ MCStringCreateWithCString("0,0,0", r_colorbuf);
				break;
			case WCOLOR_BACK:
				if (t_is_dark)
					/* UNCHECKED */ MCStringCreateWithCString("32,32,32", r_colorbuf);
				else
					/* UNCHECKED */ MCStringCreateWithCString("240,240,240", r_colorbuf);
				break;
			default:
				r_colorbuf = MCValueRetain(kMCEmptyString);
				break;
		}
	}
    else
        r_colorbuf = MCValueRetain(kMCEmptyString);
}




uint2 MCNativeTheme::getthemefamilyid()
{
	return LF_WIN95; //however it belongs to the win32 theme family
}

// OXT-Beyond: the parts of a scrollbar in Windows' dark mode. The theme's
// Scrollbar and Spin classes are light whatever the appearance, so in dark
// mode a scrollbar, a field's own among them, was a light grey track with
// white arrows on the dark window (the Script Editor, the Message Box, a
// user's scrolling field). In dark mode they are drawn as Windows' own
// dark scrollbars are: the track a little darker than the window, the
// thumb grey, lighter under the mouse and when dragged, and each arrow a
// grey triangle on the track, lighter under the mouse. A short scrollbar's
// spin arrows are boxes as the dark push buttons are. Light mode still
// draws the theme's. Returns false for a part that is not a scrollbar's
static void MCWin32DarkGrey(MCColor &r_colour, uint2 p_level)
{
	r_colour.red = r_colour.green = r_colour.blue = (p_level << 8) | p_level;
}

static void MCWin32DarkArrow(MCDC *dc, const MCRectangle &p_rect, int p_direction, uint2 p_level)
{
	// p_direction: 0 up, 1 down, 2 left, 3 right. The triangle is at most
	// 8 points across and 4 deep, smaller in a smaller box
	int4 t_half = MCMin(4, (MCMin(p_rect.width, p_rect.height) - 4) / 2);
	if (t_half < 2)
		return;
	int4 t_depth = t_half / 2;
	int2 t_cx = p_rect.x + p_rect.width / 2;
	int2 t_cy = p_rect.y + p_rect.height / 2;
	MCPoint t_arrow[3];
	switch (p_direction)
	{
	case 0:
		t_arrow[0].x = t_cx - t_half; t_arrow[0].y = t_cy + t_depth;
		t_arrow[1].x = t_cx + t_half; t_arrow[1].y = t_cy + t_depth;
		t_arrow[2].x = t_cx; t_arrow[2].y = t_cy - t_depth;
		break;
	case 1:
		t_arrow[0].x = t_cx - t_half; t_arrow[0].y = t_cy - t_depth;
		t_arrow[1].x = t_cx + t_half; t_arrow[1].y = t_cy - t_depth;
		t_arrow[2].x = t_cx; t_arrow[2].y = t_cy + t_depth;
		break;
	case 2:
		t_arrow[0].x = t_cx + t_depth; t_arrow[0].y = t_cy - t_half;
		t_arrow[1].x = t_cx + t_depth; t_arrow[1].y = t_cy + t_half;
		t_arrow[2].x = t_cx - t_depth; t_arrow[2].y = t_cy;
		break;
	default:
		t_arrow[0].x = t_cx - t_depth; t_arrow[0].y = t_cy - t_half;
		t_arrow[1].x = t_cx - t_depth; t_arrow[1].y = t_cy + t_half;
		t_arrow[2].x = t_cx + t_depth; t_arrow[2].y = t_cy;
		break;
	}
	MCColor t_ink;
	MCWin32DarkGrey(t_ink, p_level);
	dc->setforeground(t_ink);
	dc->setfillstyle(FillSolid, nil, 0, 0);
	dc->fillpolygon(t_arrow, 3);
}

static bool MCWin32DrawDarkScrollPart(MCDC *dc, const MCWidgetInfo &winfo, const MCRectangle &drect)
{
	const uint2 kTrack = 0x17;
	bool t_disabled = (winfo.state & WTHEME_STATE_DISABLED) != 0;
	bool t_pressed = (winfo.state & WTHEME_STATE_PRESSED) != 0;
	bool t_hover = (winfo.state & WTHEME_STATE_HOVER) != 0;
	MCColor t_fill;
	switch (winfo.type)
	{
	case WTHEME_TYPE_SCROLLBAR_TRACK_VERTICAL:
	case WTHEME_TYPE_SCROLLBAR_TRACK_HORIZONTAL:
		MCWin32DarkGrey(t_fill, kTrack);
		dc->setforeground(t_fill);
		dc->fillrect(drect);
		return true;

	case WTHEME_TYPE_SCROLLBAR_THUMB_VERTICAL:
	case WTHEME_TYPE_SCROLLBAR_THUMB_HORIZONTAL:
	{
		// The track shows round the thumb, one point each side across it
		MCWin32DarkGrey(t_fill, kTrack);
		dc->setforeground(t_fill);
		dc->fillrect(drect);
		MCRectangle t_thumb = drect;
		if (winfo.type == WTHEME_TYPE_SCROLLBAR_THUMB_VERTICAL && t_thumb.width > 4)
		{
			t_thumb.x += 1;
			t_thumb.width -= 2;
		}
		else if (winfo.type == WTHEME_TYPE_SCROLLBAR_THUMB_HORIZONTAL && t_thumb.height > 4)
		{
			t_thumb.y += 1;
			t_thumb.height -= 2;
		}
		uint2 t_level;
		if (t_disabled)
			t_level = 0x30;
		else if (t_pressed)
			t_level = 0x9E;
		else if (t_hover)
			t_level = 0x7A;
		else
			t_level = 0x4D;
		MCWin32DarkGrey(t_fill, t_level);
		dc->setforeground(t_fill);
		dc->fillrect(t_thumb);
		return true;
	}

	case WTHEME_TYPE_SCROLLBAR_GRIPPER_VERTICAL:
	case WTHEME_TYPE_SCROLLBAR_GRIPPER_HORIZONTAL:
		// Windows' dark thumbs have no gripper
		return true;

	case WTHEME_TYPE_SCROLLBAR_BUTTON_UP:
	case WTHEME_TYPE_SCROLLBAR_BUTTON_DOWN:
	case WTHEME_TYPE_SCROLLBAR_BUTTON_LEFT:
	case WTHEME_TYPE_SCROLLBAR_BUTTON_RIGHT:
	{
		uint2 t_back = kTrack;
		if (!t_disabled && t_pressed && t_hover)
			t_back = 0x4D;
		else if (!t_disabled && t_hover)
			t_back = 0x2D;
		MCWin32DarkGrey(t_fill, t_back);
		dc->setforeground(t_fill);
		dc->fillrect(drect);
		uint2 t_level;
		if (t_disabled)
			t_level = 0x50;
		else if (t_hover)
			t_level = 0xD0;
		else
			t_level = 0xA0;
		MCWin32DarkArrow(dc, drect, winfo.type - WTHEME_TYPE_SCROLLBAR_BUTTON_UP, t_level);
		return true;
	}

	case WTHEME_TYPE_SPIN:
	{
		uint2 t_back = 0x2D;
		if (!t_disabled && t_pressed && t_hover)
			t_back = 0x4D;
		else if (!t_disabled && t_hover)
			t_back = 0x3C;
		MCWin32DarkGrey(t_fill, t_back);
		dc->setforeground(t_fill);
		dc->fillrect(drect);
		dc->setforeground(dc->getgray());
		dc->drawrect(drect);
		int t_direction;
		switch (winfo.part)
		{
		case WTHEME_PART_SPIN_ARROW_UP: t_direction = 0; break;
		case WTHEME_PART_SPIN_ARROW_DOWN: t_direction = 1; break;
		case WTHEME_PART_SPIN_ARROW_LEFT: t_direction = 2; break;
		default: t_direction = 3; break;
		}
		MCWin32DarkArrow(dc, drect, t_direction, t_disabled ? 0x50 : (t_hover ? 0xD0 : 0xA0));
		return true;
	}

	default:
		return false;
	}
}

// OXT-Beyond: which parts of the theme are pictures that have the same size in
// every place, for MCThemeDraw (MCThemeDrawInfo's picture)
static int32_t MCWin32ThemePictureOf(Widget_Type p_type)
{
	switch (p_type)
	{
	case WTHEME_TYPE_CHECKBOX:
	case WTHEME_TYPE_RADIOBUTTON:
	case WTHEME_TYPE_SLIDER_THUMB_HORIZONTAL:
	case WTHEME_TYPE_SLIDER_THUMB_VERTICAL:
	case WTHEME_TYPE_SCROLLBAR_GRIPPER_VERTICAL:
	case WTHEME_TYPE_SCROLLBAR_GRIPPER_HORIZONTAL:
		return kMCThemePictureWhole;

	// The arrow alone: the line at the edge of the button goes on along the
	// bar, which Windows draws in any size, as it does the thumb. The bar can
	// be so thin that the arrow leaves only a pixel of it at each side
	case WTHEME_TYPE_SCROLLBAR_BUTTON_UP:
	case WTHEME_TYPE_SCROLLBAR_BUTTON_DOWN:
	case WTHEME_TYPE_SCROLLBAR_BUTTON_LEFT:
	case WTHEME_TYPE_SCROLLBAR_BUTTON_RIGHT:
	// Its button shows nothing but the arrow
	case WTHEME_TYPE_OPTIONBUTTONARROW:
		return 1;

	case WTHEME_TYPE_COMBOBUTTON:
	case WTHEME_TYPE_SPIN:
		return 2;

	default:
		return kMCThemePictureNone;
	}
}

Boolean MCNativeTheme::drawwidget(MCDC *dc, const MCWidgetInfo &winfo, const MCRectangle &drect)
{
	// OXT-Beyond: a scrollbar's parts in dark mode (MCWin32DrawDarkScrollPart)
	switch (winfo.type)
	{
	case WTHEME_TYPE_SCROLLBAR_TRACK_VERTICAL:
	case WTHEME_TYPE_SCROLLBAR_TRACK_HORIZONTAL:
	case WTHEME_TYPE_SCROLLBAR_BUTTON_UP:
	case WTHEME_TYPE_SCROLLBAR_BUTTON_DOWN:
	case WTHEME_TYPE_SCROLLBAR_BUTTON_LEFT:
	case WTHEME_TYPE_SCROLLBAR_BUTTON_RIGHT:
	case WTHEME_TYPE_SCROLLBAR_THUMB_VERTICAL:
	case WTHEME_TYPE_SCROLLBAR_THUMB_HORIZONTAL:
	case WTHEME_TYPE_SCROLLBAR_GRIPPER_VERTICAL:
	case WTHEME_TYPE_SCROLLBAR_GRIPPER_HORIZONTAL:
	case WTHEME_TYPE_SPIN:
		{
			MCSystemAppearance t_appearance;
			MCscreen->getsystemappearance(t_appearance);
			if (t_appearance == kMCSystemAppearanceDark && MCWin32DrawDarkScrollPart(dc, winfo, drect))
				return True;
			break;
		}
	default:
		break;
	}

	//-- tperry 18th November 2025: Custom draw widgets in dark mode
	if (winfo.type == WTHEME_TYPE_PUSHBUTTON || 
	    winfo.type == WTHEME_TYPE_OPTIONBUTTON ||
	    winfo.type == WTHEME_TYPE_COMBO)
	{
		MCSystemAppearance t_appearance;
		MCscreen->getsystemappearance(t_appearance);
		if (t_appearance == kMCSystemAppearanceDark)
		{
			// Draw widget manually in dark mode with our dark colors
			// Fill background with dark gray
			dc->setforeground(dc->getbg()); // Use our dark background color (32,32,32)
			dc->fillrect(drect);
			
			// Draw a simple border
			dc->setforeground(dc->getgray()); // Use gray for border
			dc->drawrect(drect);

			// OXT-Beyond: an option menu and a combo box show their arrow,
			// as the theme draws one in light mode: a light grey triangle
			// pointing down, in the middle of the part the label is kept
			// out of (an option menu's right WTHEME_METRIC_OPTIONBUTTONARROWSIZE
			// points, a combo box's button, square and as tall as it less
			// its frame: getwidgetrect). They were plain boxes that did not
			// say they open a menu. Greyer when disabled
			if (winfo.type == WTHEME_TYPE_OPTIONBUTTON || winfo.type == WTHEME_TYPE_COMBO)
			{
				int4 t_part;
				if (winfo.type == WTHEME_TYPE_COMBO)
					t_part = MCMax(drect.height - 2, 0);
				else
					t_part = getmetric(WTHEME_METRIC_OPTIONBUTTONARROWSIZE);
				int2 t_cx = drect.x + drect.width - 1 - t_part / 2;
				int2 t_cy = drect.y + drect.height / 2;
				MCPoint t_arrow[3];
				t_arrow[0].x = t_cx - 4;
				t_arrow[0].y = t_cy - 2;
				t_arrow[1].x = t_cx + 4;
				t_arrow[1].y = t_cy - 2;
				t_arrow[2].x = t_cx;
				t_arrow[2].y = t_cy + 2;
				MCColor t_ink;
				if (winfo.state & WTHEME_STATE_DISABLED)
					t_ink.red = t_ink.green = t_ink.blue = 0x7070;
				else
					t_ink.red = t_ink.green = t_ink.blue = 0xC8C8;
				dc->setforeground(t_ink);
				dc->setfillstyle(FillSolid, nil, 0, 0);
				dc->fillpolygon(t_arrow, 3);
			}

			return True; // Skip Windows native theme drawing
		}
	}

	// OXT-Beyond: tabbed buttons in dark mode. The Windows theme draws its
	// tabs and their pane light whatever the appearance, under names in the
	// dark mode's white, so a tabbed button (the Object Library's, or one in
	// a user's stack) was a white box with names that could not be read.
	// In dark mode they are drawn as the buttons above are: the pane in the
	// window's dark colour with a grey border, the chosen tab joined to it,
	// the others a little lighter. Light mode still draws the theme's.
	if (winfo.type == WTHEME_TYPE_TAB || winfo.type == WTHEME_TYPE_TABPANE)
	{
		MCSystemAppearance t_appearance;
		MCscreen->getsystemappearance(t_appearance);
		if (t_appearance == kMCSystemAppearanceDark)
		{
			if (winfo.type == WTHEME_TYPE_TABPANE)
			{
				dc->setforeground(dc->getbg());
				dc->fillrect(drect);
				dc->setforeground(dc->getgray());
				dc->drawrect(drect);
				return True;
			}

			MCRectangle t_tab = drect;
			if (winfo.state & WTHEME_STATE_HILITED)
			{
				// The chosen tab's last row is the pane's top border: it is
				// filled, so the tab opens into the pane, and the tab's
				// sides and top are drawn
				dc->setforeground(dc->getbg());
				dc->fillrect(t_tab);
				dc->setforeground(dc->getgray());
				int2 t_left = t_tab.x;
				int2 t_right = t_tab.x + t_tab.width - 1;
				int2 t_top = t_tab.y;
				int2 t_bottom = t_tab.y + t_tab.height - 1;
				dc->drawline(t_left, t_bottom, t_left, t_top);
				dc->drawline(t_left, t_top, t_right, t_top);
				dc->drawline(t_right, t_top, t_right, t_bottom);
				return True;
			}

			// The other tabs stop above the pane, as the theme's do
			if (t_tab.height > 1)
				t_tab.height--;
			MCColor t_fill;
			if (winfo.state & (WTHEME_STATE_HOVER | WTHEME_STATE_PRESSED))
				t_fill.red = t_fill.green = t_fill.blue = 0x3C3C;
			else
				t_fill.red = t_fill.green = t_fill.blue = 0x2D2D;
			dc->setforeground(t_fill);
			dc->fillrect(t_tab);
			dc->setforeground(dc->getgray());
			dc->drawrect(t_tab);
			return True;
		}
	}

	HANDLE htheme = GetTheme(winfo.type);
	if (!htheme)
		return False;
	if (!drawThemeBG)
		return False;
	int4 part, state;
	Boolean res = GetThemePartAndState(winfo, part, state);
	if (!res)
		return False;
		
	MCRectangle crect = drect;
	MCRectangle trect = drect;
	bool t_clip_interior = false;
	MCRectangle t_interior;

	switch (winfo.type)
	{
	case WTHEME_TYPE_COMBO:
		{
			MCWidgetInfo twinfo = winfo;
			MCRectangle comboentryrect,combobuttonrect;
			//draw text box
			twinfo.part = WTHEME_PART_COMBOTEXT;
			getwidgetrect(twinfo, WTHEME_METRIC_PARTSIZE,drect,comboentryrect);
			twinfo.part = WTHEME_PART_COMBOBUTTON;
			getwidgetrect(twinfo, WTHEME_METRIC_PARTSIZE,drect,combobuttonrect);

			twinfo.type = WTHEME_TYPE_COMBOBUTTON;
			drawwidget(dc, twinfo, combobuttonrect);
			
			twinfo.type = WTHEME_TYPE_COMBOTEXT;

			drawwidget(dc, twinfo, comboentryrect);
			return True;
		}

	case WTHEME_TYPE_OPTIONBUTTON:
		{
			MCWidgetInfo twinfo = winfo;
			MCRectangle arrowrect;
			
			MCU_set_rect(arrowrect, trect . x + trect . width - 4 - 7 - 4 - 2, trect . y, 4 + 7 + 4, trect . height);

			twinfo.type = WTHEME_TYPE_OPTIONBUTTONTEXT;
			drawwidget(dc, twinfo, trect);

			twinfo.type = WTHEME_TYPE_OPTIONBUTTONARROW;
			drawwidget(dc, twinfo, arrowrect);
			return True;
		}

	case WTHEME_TYPE_TAB:
		{
			if (winfo.attributes & WTHEME_ATT_TABFIRSTSELECTED &&
			        winfo.state & WTHEME_STATE_HILITED)
			{
				//align to edge of pane
				trect.x -= 2;
				trect.height++;
				;
				trect.width +=2;
				crect = trect;
				crect.height--;
			}
			if (!(winfo.state & WTHEME_STATE_HILITED))
				crect.height--; //make sure non hilited tab doesn't draw over tab pane
			if (winfo.attributes & WTHEME_ATT_TABRIGHTEDGE ||
			        winfo.attributes & WTHEME_ATT_TABLEFTEDGE)
			{
				//hardcoded to make it draw correctly
				uint1 edgeSize = 2;
				// Armed with the size of the edge, we now need to either shift to the left or to the
				// right.  The clip rect won't include this extra area, so we know that we're
				// effectively shifting the edge out of view (such that it won't be painted).
				if (winfo.attributes & WTHEME_ATT_TABLEFTEDGE)
					// The right edge should not be drawn.  Extend our rect by the edge size.
					trect.width += edgeSize;
				else
				{
					// The left edge should not be drawn.  Move the widget rect's left coord back.
					trect.x -= edgeSize;
					trect.width += edgeSize;
				}
			}
			break;
		}
	case WTHEME_TYPE_SCROLLBAR:
	case WTHEME_TYPE_SMALLSCROLLBAR:
		return drawscrollcontrols(dc, winfo, drect);
		break;
	case WTHEME_TYPE_PROGRESSBAR:
		return drawprogressbar(dc, winfo, drect);
		break;
	case WTHEME_TYPE_SLIDER:
		return drawslider(dc, winfo, drect);
		break;
	case WTHEME_TYPE_COMBOTEXT:
	case WTHEME_TYPE_TEXTFIELD_FRAME:
	case WTHEME_TYPE_TEXTFIELD_FILL:
		//this is used to draw border of text fields and not contents..
		//there is a drawthemebackex call which can do this, but only in win2000!.
		MCRectangle tfcontentrect;
		getwidgetrect(winfo,WTHEME_METRIC_CONTENTSIZE,crect,tfcontentrect);
		if (winfo . type == WTHEME_TYPE_TEXTFIELD_FRAME || winfo . type == WTHEME_TYPE_COMBOTEXT)
		{
			t_clip_interior = true;
			t_interior = tfcontentrect;

			// MW-2007-07-05: [[ Bug 2508 ]] - Missing single pixel border on XP fields
			t_interior = MCU_reduce_rect(t_interior, 1);
		}
		else
			crect = tfcontentrect;
		break;
	case WTHEME_TYPE_SECONDARYGROUP_FRAME:
	case WTHEME_TYPE_GROUP_FRAME:
	case WTHEME_TYPE_GROUP_FILL:
	case WTHEME_TYPE_SECONDARYGROUP_FILL:
		if (winfo . datatype == WTHEME_DATA_RECT)
		{
			t_clip_interior = true;
			t_interior = *(MCRectangle *)winfo . data;
		}
		break;
	}

	MCThemeDrawInfo t_info;
	t_info . theme = (MCWinSysHandle)htheme;
	t_info . part = part;
	t_info . state = state;
	t_info . bounds = trect;
	t_info . clip = crect;
	t_info . clip_interior = t_clip_interior;
	if (t_clip_interior)
		t_info . interior = t_interior;
	t_info . picture = MCWin32ThemePictureOf(winfo . type);
	dc -> drawtheme(THEME_DRAW_TYPE_BACKGROUND, &t_info);

	return True;
}


Boolean MCNativeTheme::drawprogressbar(MCDC *dc, const MCWidgetInfo &winfo, const MCRectangle &drect)
{
	if (winfo.datatype != WTHEME_DATA_SCROLLBAR)
		return False;
	uint4 pbpartdefaultstate = winfo.state & WTHEME_STATE_DISABLED? WTHEME_STATE_DISABLED: WTHEME_STATE_CLEAR;
	MCWidgetScrollBarInfo *sbinfo = (MCWidgetScrollBarInfo *)winfo.data;
	MCWidgetInfo twinfo = winfo;
	twinfo.type = winfo.attributes & WTHEME_ATT_SBVERTICAL ? WTHEME_TYPE_PROGRESSBAR_VERTICAL:
	              WTHEME_TYPE_PROGRESSBAR_HORIZONTAL;
	twinfo.state = pbpartdefaultstate;
	drawwidget(dc, twinfo, drect);
	MCRectangle progressbarrect;
	getwidgetrect(twinfo,WTHEME_METRIC_CONTENTSIZE,drect,progressbarrect);
	if (progressbarrect.width && progressbarrect.height)
	{
		int2 endpos = 0;
		if (winfo.attributes & WTHEME_ATT_SBVERTICAL)
		{
			endpos = (int2)(sbinfo->thumbpos / (sbinfo->endvalue - sbinfo->startvalue)
			                * (real8)progressbarrect.height) + progressbarrect.y;
			uint2 ty = (progressbarrect.y+progressbarrect.height) - (endpos - progressbarrect.y);
			progressbarrect.height =  endpos - progressbarrect.y;
			progressbarrect.y = ty;
		}
		else
		{
			endpos = (int2)(sbinfo->thumbpos / (sbinfo->endvalue - sbinfo->startvalue)
			                * (real8)progressbarrect.width) + progressbarrect.x;
			progressbarrect.width =  endpos - progressbarrect.x;
		}
		twinfo.type = winfo.attributes & WTHEME_ATT_SBVERTICAL ? WTHEME_TYPE_PROGRESSBAR_CHUNK_VERTICAL:
		              WTHEME_TYPE_PROGRESSBAR_CHUNK;
		twinfo.state = pbpartdefaultstate;
		drawwidget(dc, twinfo, progressbarrect);
	}
	return True;
}




Boolean MCNativeTheme::drawslider(MCDC *dc, const MCWidgetInfo &winfo, const MCRectangle &drect)
{
	if (winfo.datatype != WTHEME_DATA_SCROLLBAR &&
	        winfo.type != WTHEME_TYPE_SMALLSCROLLBAR)
		return False;
	MCWidgetScrollBarInfo *sbinfo = (MCWidgetScrollBarInfo *)winfo.data;
	//draw arrows
	MCWidgetInfo twinfo = winfo;
	MCRectangle sbincarrowrect,sbdecarrowrect, sbthumbrect, sbinctrackrect, sbdectrackrect;
	getscrollbarrects(winfo, drect, sbincarrowrect, sbdecarrowrect, sbthumbrect,sbinctrackrect,sbdectrackrect);
	uint4 sbpartdefaultstate = winfo.state & WTHEME_STATE_DISABLED? WTHEME_STATE_DISABLED: WTHEME_STATE_CLEAR;
	memset(&twinfo,0,sizeof(MCWidgetInfo)); //clear widget info
	//draw upper and lower tracks first
	twinfo.type = winfo.attributes & WTHEME_ATT_SBVERTICAL ? WTHEME_TYPE_SLIDER_TRACK_VERTICAL: WTHEME_TYPE_SLIDER_TRACK_HORIZONTAL;
	twinfo.state = sbpartdefaultstate;
	if (winfo.part == WTHEME_PART_TRACK_DEC || winfo.part == WTHEME_PART_TRACK_INC)
		twinfo.state = winfo.state;
	MCRectangle trect;
	getwidgetrect(twinfo,WTHEME_METRIC_OPTIMUMSIZE,drect,trect);
	if (winfo.attributes & WTHEME_ATT_SBVERTICAL)
	{
		trect.height = drect.height;
		trect.x += (sbthumbrect.width - trect.width) >> 1;
	}
	else
	{
		trect.width = drect.width;
		trect.y += (sbthumbrect.height - trect.height) >> 1;
	}
	drawwidget(dc, twinfo, trect);
	twinfo.state = sbpartdefaultstate;
	twinfo.type = winfo.attributes & WTHEME_ATT_SBVERTICAL ? WTHEME_TYPE_SLIDER_THUMB_VERTICAL: WTHEME_TYPE_SLIDER_THUMB_HORIZONTAL;
	if (winfo.part == WTHEME_PART_THUMB)
		twinfo.state = winfo.state;
	drawwidget(dc, twinfo, sbthumbrect);

	return True;
}

Boolean MCNativeTheme::drawscrollcontrols(MCDC *dc, const MCWidgetInfo &winfo, const MCRectangle &drect)
{
	if (winfo.datatype != WTHEME_DATA_SCROLLBAR &&
	        winfo.type != WTHEME_TYPE_SMALLSCROLLBAR)
		return False;
	MCWidgetScrollBarInfo *sbinfo = (MCWidgetScrollBarInfo *)winfo.data;

	//draw arrows
	MCWidgetInfo twinfo = winfo;
	MCRectangle sbincarrowrect, sbdecarrowrect, sbthumbrect, sbinctrackrect, sbdectrackrect;
	getscrollbarrects(winfo, drect, sbincarrowrect, sbdecarrowrect, sbthumbrect,sbinctrackrect,sbdectrackrect);

	uint4 sbpartdefaultstate = winfo.state & WTHEME_STATE_DISABLED ? WTHEME_STATE_DISABLED: WTHEME_STATE_CLEAR;
	if ((winfo . state & WTHEME_STATE_CONTROL_HOVER) != 0 && MCmajorosversion >= MCOSVersionMake(6,0,0))
		sbpartdefaultstate |= WTHEME_STATE_CONTROL_HOVER;
	
	memset(&twinfo,0,sizeof(MCWidgetInfo)); //clear widget info

	bool t_vertical;
	t_vertical = (winfo . attributes & WTHEME_ATT_SBVERTICAL) != 0;

	if ((t_vertical && drect . width * 2 >= drect . height) || (!t_vertical && drect . height * 2 >= drect . width))
	{
		twinfo . type = WTHEME_TYPE_SPIN;
		twinfo . part = t_vertical ? WTHEME_PART_SPIN_ARROW_UP : WTHEME_PART_SPIN_ARROW_LEFT;
		twinfo . state = (winfo . part == WTHEME_PART_ARROW_DEC ? winfo . state : sbpartdefaultstate);
		drawwidget(dc, twinfo, sbincarrowrect);

		twinfo . type = WTHEME_TYPE_SPIN;
		twinfo . part = t_vertical ? WTHEME_PART_SPIN_ARROW_DOWN : WTHEME_PART_SPIN_ARROW_RIGHT;
		twinfo . state = (winfo . part == WTHEME_PART_ARROW_INC ? winfo . state : sbpartdefaultstate);
		drawwidget(dc, twinfo, sbdecarrowrect);
	}
	else
	{
		twinfo . type = t_vertical ? WTHEME_TYPE_SCROLLBAR_BUTTON_UP : WTHEME_TYPE_SCROLLBAR_BUTTON_LEFT;
		twinfo . state = winfo . part == WTHEME_PART_ARROW_DEC ? winfo . state : sbpartdefaultstate;
		drawwidget(dc, twinfo, sbdecarrowrect);

		twinfo . type = t_vertical ? WTHEME_TYPE_SCROLLBAR_TRACK_VERTICAL : WTHEME_TYPE_SCROLLBAR_TRACK_HORIZONTAL;
		twinfo . part = WTHEME_PART_TRACK_DEC;
		twinfo . state = winfo . part == WTHEME_PART_TRACK_DEC ? winfo . state : sbpartdefaultstate;
		drawwidget(dc, twinfo, sbdectrackrect);

		if ((sbthumbrect . height != 0 && sbthumbrect . width != 0) || (winfo . state & WTHEME_STATE_DISABLED) == 0)
		{
			twinfo . type =  t_vertical ? WTHEME_TYPE_SCROLLBAR_THUMB_VERTICAL : WTHEME_TYPE_SCROLLBAR_THUMB_HORIZONTAL;
			twinfo . state = winfo . part == WTHEME_PART_THUMB ? winfo . state : sbpartdefaultstate;
			drawwidget(dc, twinfo, sbthumbrect);

			MCRectangle sbgripperrect;
			twinfo.type = t_vertical ? WTHEME_TYPE_SCROLLBAR_GRIPPER_VERTICAL : WTHEME_TYPE_SCROLLBAR_GRIPPER_HORIZONTAL;
			twinfo.state = sbpartdefaultstate;
			getwidgetrect(twinfo, WTHEME_METRIC_OPTIMUMSIZE, sbthumbrect, sbgripperrect);

			sbgripperrect . x += (sbthumbrect . width - sbgripperrect . width) / 2;
			sbgripperrect . y += (sbthumbrect . height - sbgripperrect . height) / 2;

			if (t_vertical && sbgripperrect . y > sbthumbrect . y || !t_vertical && sbgripperrect . x > sbthumbrect . x)
				drawwidget(dc, twinfo, sbgripperrect);
		}

		twinfo . type = t_vertical ? WTHEME_TYPE_SCROLLBAR_TRACK_VERTICAL : WTHEME_TYPE_SCROLLBAR_TRACK_HORIZONTAL;
		twinfo . part = WTHEME_PART_TRACK_INC;
		twinfo . state = winfo . part == WTHEME_PART_TRACK_INC ? winfo . state : sbpartdefaultstate;
		drawwidget(dc, twinfo, sbinctrackrect);

		twinfo . type = t_vertical ? WTHEME_TYPE_SCROLLBAR_BUTTON_DOWN : WTHEME_TYPE_SCROLLBAR_BUTTON_RIGHT;
		twinfo . state = winfo . part == WTHEME_PART_ARROW_INC ? winfo . state : sbpartdefaultstate;
		drawwidget(dc, twinfo, sbincarrowrect);
	}

	return True;
}


void MCNativeTheme::getsliderrects(const MCWidgetInfo &winfo, const MCRectangle &srect,
                                   MCRectangle &sbincarrowrect,MCRectangle &sbdecarrowrect, MCRectangle &sbthumbrect,
                                   MCRectangle &sbinctrackrect,MCRectangle &sbdectrackrect)
{

	if (winfo.datatype != WTHEME_DATA_SCROLLBAR)
		return;

	MCWidgetScrollBarInfo *sbinfo = (MCWidgetScrollBarInfo *)winfo.data;
	MCWidgetInfo twinfo;
	memset(&twinfo,0,sizeof(MCWidgetInfo));
	
	bool t_vertical;
	t_vertical = (winfo . attributes & WTHEME_ATT_SBVERTICAL) != 0;

	MCU_set_rect(sbdecarrowrect, 0, 0, 0, 0);

	twinfo . type = t_vertical ? WTHEME_TYPE_SLIDER_THUMB_VERTICAL : WTHEME_TYPE_SLIDER_THUMB_HORIZONTAL;
	getwidgetrect(twinfo, WTHEME_METRIC_OPTIMUMSIZE, srect, sbthumbrect);

	int4 t_track_size;
	t_track_size = t_vertical ? srect . height : srect . width;

	int4 t_thumb_size;
	t_thumb_size = t_vertical ? sbthumbrect . height : sbthumbrect . width;

	int4 t_thumb_offset;
	if (sbinfo -> endvalue - sbinfo -> startvalue != 0)
	{
		t_thumb_offset = t_thumb_size / 2 + (int4)floor((t_track_size - t_thumb_size) * (sbinfo -> thumbpos - sbinfo -> startvalue) / (sbinfo -> endvalue - sbinfo -> startvalue));

		if (t_vertical)
			MCU_set_rect(sbthumbrect, srect . x, srect . y + t_thumb_offset - sbthumbrect . height / 2, sbthumbrect . width, sbthumbrect . height);
		else
			MCU_set_rect(sbthumbrect, srect . x + t_thumb_offset - sbthumbrect . width / 2, srect . y, sbthumbrect . width, sbthumbrect . height);
	}
	else
	{
		t_thumb_offset = t_track_size;
		t_thumb_size = 0;
		MCU_set_rect(sbthumbrect, 0, 0, 0, 0);
	}

	if (t_vertical)
	{
		MCU_set_rect(sbdectrackrect, srect . x, srect . y, srect . width, t_thumb_offset - t_thumb_size / 2);
		MCU_set_rect(sbinctrackrect, srect . x, srect . y + t_thumb_offset - t_thumb_size / 2 + t_thumb_size, srect . width, t_track_size - (t_thumb_offset - t_thumb_size / 2 + t_thumb_size));
	}
	else
	{
		MCU_set_rect(sbdectrackrect, srect . x, srect . y, t_thumb_offset - t_thumb_size / 2, srect . height);
		MCU_set_rect(sbinctrackrect, srect . x + t_thumb_offset - t_thumb_size / 2 + t_thumb_size, srect . y, t_track_size - (t_thumb_offset - t_thumb_size / 2 + t_thumb_size), srect . height);
	}

	MCU_set_rect(sbincarrowrect, 0, 0, 0, 0);
}


void MCNativeTheme::getscrollbarrects(const MCWidgetInfo &winfo, const MCRectangle &srect,
                                      MCRectangle &sbincarrowrect,MCRectangle &sbdecarrowrect, MCRectangle &sbthumbrect,
                                      MCRectangle &sbinctrackrect,MCRectangle &sbdectrackrect)
{
	if (winfo.type == WTHEME_TYPE_SLIDER)
	{
		getsliderrects(winfo,srect,sbincarrowrect,sbdecarrowrect,sbthumbrect,sbinctrackrect,sbdectrackrect);
		return;
	}

	if (winfo.datatype != WTHEME_DATA_SCROLLBAR && winfo.type != WTHEME_TYPE_SMALLSCROLLBAR)
		return;

	MCWidgetScrollBarInfo *sbinfo = (MCWidgetScrollBarInfo *)winfo.data;

	if ((winfo . attributes & WTHEME_ATT_SBVERTICAL) != 0 && srect . width * 2 >= srect . height)
	{
		MCU_set_rect(sbincarrowrect, srect . x, srect . y, srect . width, srect . height / 2);
		MCU_set_rect(sbdecarrowrect, srect . x, srect . y + srect . height / 2, srect . width, srect . height / 2);
		MCU_set_rect(sbthumbrect, 0, 0, 0, 0);
		MCU_set_rect(sbinctrackrect, 0, 0, 0, 0);
		MCU_set_rect(sbdectrackrect, 0, 0, 0, 0);
	}
	else if ((winfo . attributes & WTHEME_ATT_SBVERTICAL) == 0 && srect . height * 2 >= srect . width)
	{
		MCU_set_rect(sbincarrowrect, srect . x, srect . y, srect . width / 2, srect . height);
		MCU_set_rect(sbdecarrowrect, srect . x + srect . width / 2, srect . y, srect . width / 2, srect . height);
		MCU_set_rect(sbthumbrect, 0, 0, 0, 0);
		MCU_set_rect(sbinctrackrect, 0, 0, 0, 0);
		MCU_set_rect(sbdectrackrect, 0, 0, 0, 0);
	}
	else
	{
		int4 t_track_size;
		if ((winfo . attributes & WTHEME_ATT_SBVERTICAL) != 0)
			t_track_size = srect . height - 2 * srect . width;
		else
			t_track_size = srect . width - 2 * srect . height;

		int4 t_thumb_size;
		int4 t_thumb_offset;
		if ((winfo.state & WTHEME_STATE_DISABLED) != 0 || (sbinfo -> endvalue - sbinfo -> startvalue) == 0)
		{
			t_thumb_offset = t_track_size;
			t_thumb_size = 0;
		}
		else
		{
			MCRectangle sbminthumbrect;
			MCWidgetInfo twinfo;
			twinfo.type = (winfo . attributes & WTHEME_ATT_SBVERTICAL) != 0 ? WTHEME_TYPE_SCROLLBAR_THUMB_VERTICAL : WTHEME_TYPE_SCROLLBAR_THUMB_HORIZONTAL;
			twinfo.state = TS_NORMAL;
			getwidgetrect(twinfo, WTHEME_METRIC_OPTIMUMSIZE, srect, sbminthumbrect);

			int4 t_thumb_minimum_size;
			t_thumb_minimum_size = (winfo . attributes & WTHEME_ATT_SBVERTICAL) != 0 ? sbminthumbrect . height : sbminthumbrect . width;

			t_thumb_size = (int4)ceil(t_track_size * sbinfo -> thumbsize / (sbinfo -> endvalue - sbinfo -> startvalue));
			if (t_thumb_size < t_thumb_minimum_size || !MCproportionalthumbs)
			{
				t_thumb_size = t_thumb_minimum_size;
				t_thumb_offset = (int4)floor((t_track_size - t_thumb_size) * (sbinfo -> thumbpos - sbinfo -> startvalue) / (sbinfo -> endvalue - sbinfo -> startvalue - (sbinfo -> endvalue > sbinfo -> startvalue ? sbinfo -> thumbsize : -sbinfo -> thumbsize)));
			}
			else
				t_thumb_offset = (int4)floor(t_track_size * (sbinfo -> thumbpos - sbinfo -> startvalue) / (sbinfo -> endvalue - sbinfo -> startvalue));


			if (t_thumb_size > t_track_size)
			{
				t_thumb_size = 0;
				t_thumb_offset = t_track_size;
			}
		}

		if ((winfo . attributes & WTHEME_ATT_SBVERTICAL) != 0)
		{
			MCU_set_rect(sbdecarrowrect, srect . x, srect . y, srect . width, srect . width);
			MCU_set_rect(sbincarrowrect, srect . x, srect . y + srect . height - srect . width, srect . width, srect . width);
			MCU_set_rect(sbdectrackrect, srect . x, srect . y + srect . width, srect . width, t_thumb_offset);
			MCU_set_rect(sbthumbrect, srect . x, srect . y + srect . width + t_thumb_offset, srect . width, t_thumb_size);
			MCU_set_rect(sbinctrackrect, srect . x, srect . y + srect . width + t_thumb_offset + t_thumb_size, srect . width, t_track_size - t_thumb_size - t_thumb_offset);
		}
		else
		{
			MCU_set_rect(sbdecarrowrect, srect . x, srect . y, srect . height, srect . height);
			MCU_set_rect(sbincarrowrect, srect . x + srect . width - srect . height, srect . y, srect . height, srect . height);
			MCU_set_rect(sbdectrackrect, srect . x + srect . height, srect . y, t_thumb_offset, srect . height);
			MCU_set_rect(sbthumbrect, srect . x + srect . height + t_thumb_offset, srect . y, t_thumb_size, srect . height);
			MCU_set_rect(sbinctrackrect, srect . x + srect . height + t_thumb_offset + t_thumb_size, srect . y, t_track_size - t_thumb_size - t_thumb_offset, srect . height);
		}
	}
}

Boolean MCNativeTheme::GetThemePartAndState(const MCWidgetInfo &winfo, int4& aPart, int4& aState)
{
	// MW-2006-04-21: [[ Purify ]] aPart, aState should be 0
	aPart = 0;
	aState = 0;
	switch (winfo.type)
	{
	case WTHEME_TYPE_PUSHBUTTON:
		aPart = BP_BUTTON;
		if (winfo.state & WTHEME_STATE_DISABLED)
			aState = TS_DISABLED;
		else
		{
			aState = TS_NORMAL;

			if (winfo.state & WTHEME_STATE_PRESSED &&
			        winfo.state & WTHEME_STATE_HOVER)
				aState = TS_ACTIVE;
			else if (winfo.state & WTHEME_STATE_HASFOCUS)
				aState = TS_FOCUSED;
			else if (winfo.state & WTHEME_STATE_HOVER)
				aState = TS_HOVER;
			else
				aState = TS_NORMAL;
			if (aState == TS_NORMAL && winfo.state & WTHEME_STATE_HASDEFAULT)
				aState = TS_FOCUSED;
		}
		break;
	case WTHEME_TYPE_CHECKBOX:
	case WTHEME_TYPE_RADIOBUTTON:
		aPart = (winfo.type == WTHEME_TYPE_CHECKBOX) ? BP_CHECKBOX : BP_RADIO;
		if (winfo.state & WTHEME_STATE_DISABLED)
			aState = TS_DISABLED;

		else
		{
			if (winfo.state & WTHEME_STATE_PRESSED &&
			        winfo.state & WTHEME_STATE_HOVER)
				aState = TS_ACTIVE;
			else if (winfo.state & WTHEME_STATE_HOVER)
				aState = TS_HOVER;
			else
				aState = TS_NORMAL;
		}
		if (winfo.state & WTHEME_STATE_HILITED)
			aState += 4; // 4 unchecked states, 4 checked states.
		break;
	case WTHEME_TYPE_GROUP_FRAME:
	case WTHEME_TYPE_GROUP_FILL:
	case WTHEME_TYPE_SECONDARYGROUP_FRAME:
	case WTHEME_TYPE_SECONDARYGROUP_FILL:
		aPart = BP_GROUPBOX;
		aState = winfo.state & WTHEME_STATE_DISABLED? TS_DISABLED: TS_NORMAL;
		break;
	case WTHEME_TYPE_COMBOFRAME:
	case WTHEME_TYPE_COMBOTEXT:
	case WTHEME_TYPE_TEXTFIELD:
	case WTHEME_TYPE_TEXTFIELD_FRAME:
	case WTHEME_TYPE_TEXTFIELD_FILL:
		aPart = TFP_TEXTFIELD;
		if (winfo.state & WTHEME_STATE_DISABLED)
			aState = TS_DISABLED;
		else
		{

			if (winfo.state & WTHEME_STATE_READONLY)
				aState = TFS_READONLY;
			else
			{
				if (winfo.state & WTHEME_STATE_PRESSED &&
				        winfo.state & WTHEME_STATE_HOVER)
					aState = TS_ACTIVE;
				else if (winfo.state & WTHEME_STATE_HASFOCUS)
					aState = TS_FOCUSED;
				else if (winfo.state & WTHEME_STATE_HOVER)
					aState = TS_HOVER;
				else
					aState = TS_NORMAL;
			}
		}
		break;
	case WTHEME_TYPE_TOOLTIP:
		aPart = TTP_STANDARD;
		aState = TS_NORMAL;
		break;
	case WTHEME_TYPE_PROGRESSBAR:
	case WTHEME_TYPE_PROGRESSBAR_HORIZONTAL:
		aPart = PP_BAR;
		aState = winfo.state & WTHEME_STATE_DISABLED? TS_DISABLED: TS_NORMAL;
		break;
	case WTHEME_TYPE_PROGRESSBAR_CHUNK:
		aPart = PP_CHUNK;
		aState = winfo.state & WTHEME_STATE_DISABLED? TS_DISABLED: TS_NORMAL;
		break;
	case WTHEME_TYPE_PROGRESSBAR_VERTICAL:
		aPart = PP_BARVERT;
		aState = winfo.state & WTHEME_STATE_DISABLED? TS_DISABLED: TS_NORMAL;
		break;
	case WTHEME_TYPE_PROGRESSBAR_CHUNK_VERTICAL:
		aPart = PP_CHUNKVERT;
		aState = winfo.state & WTHEME_STATE_DISABLED? TS_DISABLED: TS_NORMAL;
		break;
	case WTHEME_TYPE_SMALLSCROLLBAR_BUTTON_UP:
	case WTHEME_TYPE_SMALLSCROLLBAR_BUTTON_DOWN:
	case WTHEME_TYPE_SMALLSCROLLBAR_BUTTON_LEFT:
	case WTHEME_TYPE_SMALLSCROLLBAR_BUTTON_RIGHT:
		if (winfo.type == WTHEME_TYPE_SMALLSCROLLBAR_BUTTON_UP ||
		        winfo.type == WTHEME_TYPE_SMALLSCROLLBAR_BUTTON_DOWN)
			aPart =   winfo.type == WTHEME_TYPE_SMALLSCROLLBAR_BUTTON_UP? 1: 2;
		else
			aPart =  winfo.type == WTHEME_TYPE_SMALLSCROLLBAR_BUTTON_RIGHT? 3: 4;

		if (winfo.state & WTHEME_STATE_DISABLED)
			aState = TS_DISABLED;
		else
		{
			if (winfo.state & WTHEME_STATE_PRESSED && winfo.state & WTHEME_STATE_HOVER)
				aState = TS_ACTIVE;
			else if (winfo.state & WTHEME_STATE_HOVER)
				aState = TS_HOVER;
			else if (winfo.state & WTHEME_STATE_CONTROL_HOVER)
				aState = TS_CONTROL_HOVER;
			else
				aState = TS_NORMAL;
		}
		break;
	case WTHEME_TYPE_SCROLLBAR_BUTTON_UP:
	case WTHEME_TYPE_SCROLLBAR_BUTTON_DOWN:
	case WTHEME_TYPE_SCROLLBAR_BUTTON_LEFT:
	case WTHEME_TYPE_SCROLLBAR_BUTTON_RIGHT:
		aPart = SP_BUTTON;
		aState = (winfo.type - WTHEME_TYPE_SCROLLBAR_BUTTON_UP)*4;
		if (winfo.state & WTHEME_STATE_DISABLED)
			aState += TS_DISABLED;
		else
		{
			if (winfo.state & WTHEME_STATE_PRESSED && winfo.state & WTHEME_STATE_HOVER)
				aState += TS_ACTIVE;
			else if (winfo.state & WTHEME_STATE_HOVER)
				aState += TS_HOVER;
			else if (winfo.state & WTHEME_STATE_CONTROL_HOVER)
				aState = 17 + (winfo.type - WTHEME_TYPE_SCROLLBAR_BUTTON_UP);
			else
				aState += TS_NORMAL;
		}
		break;
	case WTHEME_TYPE_SCROLLBAR_TRACK_HORIZONTAL:
	case WTHEME_TYPE_SCROLLBAR_TRACK_VERTICAL:
		if (winfo . type == WTHEME_TYPE_SCROLLBAR_TRACK_HORIZONTAL)
			aPart = winfo . part == WTHEME_PART_TRACK_DEC ? SP_TRACKSTARTHOR : SP_TRACKSTARTHOR;
		else
			aPart = winfo . part == WTHEME_PART_TRACK_INC ? SP_TRACKENDVERT : SP_TRACKENDVERT;

		if (winfo.state & WTHEME_STATE_DISABLED)
			aState += TS_DISABLED;
		else 	if (winfo.state & WTHEME_STATE_PRESSED && winfo.state & WTHEME_STATE_HOVER)
			aState = TS_ACTIVE;
		else
			aState = TS_NORMAL;
		break;
	case WTHEME_TYPE_SCROLLBAR_THUMB_HORIZONTAL:
	case WTHEME_TYPE_SCROLLBAR_THUMB_VERTICAL:
		aPart = (winfo.type == WTHEME_TYPE_SCROLLBAR_THUMB_HORIZONTAL) ? SP_THUMBHOR : SP_THUMBVERT;
		if (winfo.state & WTHEME_STATE_DISABLED)
			aState = TS_DISABLED;
		else
		{
			if (winfo.state & WTHEME_STATE_PRESSED)
				aState = TS_ACTIVE;
			else if (winfo.state & WTHEME_STATE_HOVER)
				aState = TS_HOVER;
			else if (winfo.state & WTHEME_STATE_CONTROL_HOVER)
				aState = TS_CONTROL_HOVER;
			else
				aState = TS_NORMAL;
		}
		break;
	case WTHEME_TYPE_SCROLLBAR_GRIPPER_VERTICAL:
	case WTHEME_TYPE_SCROLLBAR_GRIPPER_HORIZONTAL:
		aPart = (winfo.type == WTHEME_TYPE_SCROLLBAR_GRIPPER_HORIZONTAL) ? SP_GRIPPERHOR : SP_GRIPPERVERT;
		if (winfo.state & WTHEME_STATE_DISABLED)
			aState = TS_DISABLED;
		else
		{
			if (winfo.state & WTHEME_STATE_PRESSED)
				aState = TS_ACTIVE;
			else if (winfo.state & WTHEME_STATE_HOVER)
				aState = TS_HOVER;
			else if (winfo.state & WTHEME_STATE_CONTROL_HOVER)
				aState = TS_CONTROL_HOVER;
			else
				aState = TS_NORMAL;
		}
		break;
	case WTHEME_TYPE_SLIDER_TRACK_HORIZONTAL:
	case WTHEME_TYPE_SLIDER_TRACK_VERTICAL:
		aPart = (winfo.type == WTHEME_TYPE_SLIDER_TRACK_HORIZONTAL)? SLIDERP_TRACKHOR : SLIDERP_TRACKVERT;
		if (winfo.state & WTHEME_STATE_DISABLED)
			aState += TS_DISABLED;
		else 	if (winfo.state & WTHEME_STATE_PRESSED && winfo.state & WTHEME_STATE_HOVER)
			aState = TS_ACTIVE;
		else
			aState = TS_NORMAL;
		break;
	case WTHEME_TYPE_SLIDER_THUMB_HORIZONTAL:
	case WTHEME_TYPE_SLIDER_THUMB_VERTICAL:
		aPart = (winfo.type == WTHEME_TYPE_SLIDER_THUMB_HORIZONTAL)? SLIDERP_THUMBHOR : SLIDERP_THUMBVERT;
		if (winfo.state & WTHEME_STATE_DISABLED)
			aState = SLIDERP_THUMBDISABLED;
		else
		{
			if (winfo.state & WTHEME_STATE_PRESSED)
				aState = TS_ACTIVE;
			else if (winfo.state & WTHEME_STATE_HOVER)
				aState = TS_HOVER;
			else
				aState = TS_NORMAL;
		}
		break;


	case WTHEME_TYPE_SMALLSCROLLBAR:
	case WTHEME_TYPE_SCROLLBAR:
	case WTHEME_TYPE_SLIDER:
	case WTHEME_TYPE_COMBO:
	case WTHEME_TYPE_OPTIONBUTTON:
		aPart = aState = 0;
		break;
	case WTHEME_TYPE_TREEVIEW:
	case WTHEME_TYPE_LISTBOX:
		aPart = TREEVIEW_BODY;
		aState = TS_NORMAL;
		break;
	case WTHEME_TYPE_TABPANE:
		aPart = TABP_PANEL;
		aState = TS_NORMAL;
		break;
	case WTHEME_TYPE_TAB:
		aPart = TABP_TAB;
		if (winfo.state & WTHEME_STATE_DISABLED)
		{
			aState = TS_DISABLED;
			break;
		}
		if (winfo.state & WTHEME_STATE_HILITED)
		{
			aPart = TABP_TAB_SELECTED;
			aState = TS_ACTIVE;
		}
		else
		{
			if (winfo.state & WTHEME_STATE_HOVER && winfo.state & WTHEME_STATE_PRESSED)
				aState = TS_ACTIVE;
			else if (winfo.state & WTHEME_STATE_HASFOCUS)
				aState = TS_FOCUSED;
			else if (winfo.state & WTHEME_STATE_HOVER)
				aState = TS_HOVER;
			else
				aState = TS_NORMAL;
		}
		break;
	case WTHEME_TYPE_TREEVIEW_HEADER_SORTARROW:
		aPart = 4;
		aState = 1;
		break;
	case WTHEME_TYPE_COMBOBUTTON:
		aPart = CBP_DROPMARKER;
		if (winfo.state & WTHEME_STATE_DISABLED)
			aState = TS_DISABLED;
		else
		{
			if (winfo.state & WTHEME_STATE_HOVER && winfo.state & WTHEME_STATE_PRESSED)
				aState = TS_ACTIVE;
			else if (winfo.state & WTHEME_STATE_HOVER)
				aState = TS_HOVER;
			else
				aState = TS_NORMAL;
		}
		break;
	case WTHEME_TYPE_OPTIONBUTTONTEXT:
		aPart = CBP_READONLY;
		if (winfo.state & WTHEME_STATE_DISABLED)
			aState = TS_DISABLED;
		else if (winfo.state & WTHEME_STATE_HOVER && winfo.state & WTHEME_STATE_PRESSED)
			aState = TS_ACTIVE;
		else if (winfo . state & WTHEME_STATE_HOVER)
			aState = TS_HOVER;
		else
			aState = TS_NORMAL;
		break;
	case WTHEME_TYPE_OPTIONBUTTONARROW:
		aPart = CBP_DROPDOWNBUTTONRIGHT;
		aState = TS_NORMAL;
		break;
	case WTHEME_TYPE_SPIN:
		aPart = 1 + (winfo.part - WTHEME_PART_SPIN_ARROW_UP);
		if (winfo.state & WTHEME_STATE_DISABLED)
			aState = TS_DISABLED;
		else if (winfo.state & WTHEME_STATE_HOVER && winfo.state & WTHEME_STATE_PRESSED)
			aState = TS_ACTIVE;
		else if (winfo . state & WTHEME_STATE_HOVER)
			aState = TS_HOVER;
		else
			aState = TS_NORMAL;
		break;
	default:
		aPart = 0;
		aState = 0;
		return False;
	}
	return True;
}

////////////////////////////////////////////////////////////////////////////////

// MW-2011-09-14: [[ Bug 9719 ]] Override to return the actual sizeof(MCThemeDrawInfo).
uint32_t MCNativeTheme::getthemedrawinfosize(void)
{
	return sizeof(MCThemeDrawInfo);
}

int32_t MCNativeTheme::fetchtooltipstartingheight(void)
{
	if (MCmajorosversion < MCOSVersionMake(5,0,0))
		return 0;

	// MW-2012-09-19: [[ Bug ]] Adjustment to tooltip metrics for XP.
	if (MCmajorosversion < MCOSVersionMake(6,0,0))
		return 2;

	return 3;
}

bool MCNativeTheme::applythemetotooltipwindow(Window p_window, const MCRectangle& p_rect)
{
	if (MCmajorosversion < MCOSVersionMake(6,0,0))
		return false;

	// IM-2014-04-21: [[ Bug 12235 ]] Scale themed tooltip rect to screen coords
	MCRectangle t_screen_rect;
	t_screen_rect = MCscreen->logicaltoscreenrect(p_rect);

	RECT t_win_rect;
	SetRect(&t_win_rect, 0, 0, t_screen_rect . width, t_screen_rect . height);

	HDC t_dc;
	t_dc = GetDC(NULL);

	HRGN t_region;
	getThemeBackgroundRegion(mTooltipTheme, t_dc, TTP_STANDARD, TS_NORMAL, &t_win_rect, &t_region);

	ReleaseDC(NULL, t_dc);

	SetWindowRgn((HWND)p_window -> handle . window, t_region, TRUE);

	return true;
}

bool MCNativeTheme::drawtooltipbackground(MCContext *p_context, const MCRectangle& p_rect)
{
	if (MCmajorosversion < MCOSVersionMake(6,0,0))
		return false;

	MCWidgetInfo t_info;
	t_info . attributes = 0;
	t_info . data = NULL;
	t_info . datatype = WTHEME_DATA_NONE;
	t_info . part = WTHEME_PART_ALL;
	t_info . state = 0;
	t_info . type = WTHEME_TYPE_TOOLTIP;
	t_info . whichobject = 0;
	drawwidget(p_context, t_info, p_rect);

	
	return true;
}

bool MCNativeTheme::settooltiptextcolor(MCContext *p_context)
{
	if (MCmajorosversion < MCOSVersionMake(6,0,0))
		return false;

	MCColor t_color;
	t_color . red = 64;
	t_color . green = 64;
	t_color . blue = 64;
	p_context -> setforeground(t_color);

	return true;
}

bool MCNativeTheme::drawmenubackground(MCDC *dc, const MCRectangle& dirty, const MCRectangle& rect, bool p_gutter)
{
	//-- tperry 8th November 2025: Draw dropdown menu with dark/light mode colors
	MCSystemAppearance t_appearance;
	MCscreen->getsystemappearance(t_appearance);
	bool t_is_dark = (t_appearance == kMCSystemAppearanceDark);
	
	MCColor t_bg_color;
	MCColor t_border_color;
	
	if (t_is_dark)
	{
		// Dark mode: RGB(32,32,32) background
		t_bg_color.red = t_bg_color.green = t_bg_color.blue = 0x2020;
		// Slightly lighter border
		t_border_color.red = t_border_color.green = t_border_color.blue = 0x4040;
	}
	else
	{
		// Light mode: RGB(240,240,240) background
		t_bg_color.red = t_bg_color.green = t_bg_color.blue = 0xF0F0;
		// Slightly darker border
		t_border_color.red = t_border_color.green = t_border_color.blue = 0xC0C0;
	}
	
	// Draw border
	dc->setforeground(t_border_color);
	dc->setfillstyle(FillSolid, nil, 0, 0);
	dc->drawrect(rect);
	
	// Draw background
	// OXT-Beyond: only the part that is asked for. The whole menu was filled
	// each time, so the card of a menu that is longer than its window painted
	// over the arrows at its ends, which are drawn first (MCStack::clipmenu),
	// and nothing showed that the menu goes on. A point more all round: on a
	// scaled screen the part's edge can be in the middle of a pixel, which
	// two halves would not quite cover
	MCRectangle t_inner_rect;
	MCU_set_rect(t_inner_rect, rect.x + 1, rect.y + 1, rect.width - 2, rect.height - 2);
	t_inner_rect = MCU_intersect_rect(t_inner_rect, MCU_reduce_rect(dirty, -1));
	dc->setforeground(t_bg_color);
	dc->fillrect(t_inner_rect);
	
	return true;
}

bool MCNativeTheme::drawmenubarbackground(MCDC *dc, const MCRectangle& dirty, const MCRectangle& rect, bool is_active)
{
	//-- tperry 8th November 2025: Draw menubar with dark/light mode colors
	MCSystemAppearance t_appearance;
	MCscreen->getsystemappearance(t_appearance);
	bool t_is_dark = (t_appearance == kMCSystemAppearanceDark);
	
	// Set the background color based on dark/light mode
	MCColor t_bg_color;
	if (t_is_dark)
	{
		// Dark mode: RGB(32,32,32)
		t_bg_color.red = t_bg_color.green = t_bg_color.blue = 0x2020;
	}
	else
	{
		// Light mode: RGB(240,240,240)
		t_bg_color.red = t_bg_color.green = t_bg_color.blue = 0xF0F0;
	}
	
	// Fill the menubar background with the appropriate color
	dc->setforeground(t_bg_color);
	dc->setfillstyle(FillSolid, nil, 0, 0);
	dc->fillrect(rect);
	
	return true;
}

bool MCNativeTheme::drawmenuheaderbackground(MCContext *p_context, const MCRectangle& p_dirty, MCButton *p_button)
{
	//-- tperry 8th November 2025: Draw menubar items with system accent color for hover/pressed
	
	// Only draw background for hover or pressed states
	if (p_button -> getstate(CS_ARMED) || p_button -> gethovering())
	{
		// Use the system accent color (hilite color)
		p_context->setforeground(MChilitecolor);
		p_context->setfillstyle(FillSolid, nil, 0, 0);
		p_context->fillrect(p_button -> getrect());
	}
	
	return true;
}

bool MCNativeTheme::drawmenuitembackground(MCContext *p_context, const MCRectangle& p_dirty, MCButton *p_button)
{
	//-- tperry 21st January 2026: Draw menu items for pulldown menus (File, Edit, Tools) and cascading submenus
	//   This handles the background, checkmarks, and submenu arrows
	
	if (p_button -> getmenucontrol() == MENUCONTROL_ITEM)
	{
		MCRectangle t_rect = p_button -> getrect();
		
		// Draw background for hovered/armed state
		if (p_button -> getstate(CS_ARMED))
		{
			// Use system accent color for hover
			p_context->setforeground(MChilitecolor);
			p_context->setfillstyle(FillSolid, nil, 0, 0);
			p_context->fillrect(t_rect);
		}
		
		// Draw checkmark if menu item is hilited (checked)
		if (p_button -> getstate(CS_HILITED))
		{
			MCSystemAppearance t_appearance;
			MCscreen->getsystemappearance(t_appearance);
			bool t_is_dark = (t_appearance == kMCSystemAppearanceDark);
			
			// Set checkmark color based on dark mode
			if (t_is_dark)
				p_context->setforeground(p_context->getwhite());
			else
				p_context->setforeground(p_context->getblack());
			
			// Draw checkmark polygon (✓)
			MCPoint p[6];
			int2 check_x = t_rect.x + 4;
			int2 check_y = t_rect.y + (t_rect.height >> 1) - 3;
			p[0].x = p[5].x = check_x;
			p[1].x = p[4].x = check_x + 2;
			p[2].x = p[3].x = check_x + 7;
			p[0].y = check_y + 3;
			p[1].y = check_y + 5;
			p[2].y = check_y;
			p[3].y = check_y + 3;
			p[4].y = check_y + 8;
			p[5].y = check_y + 6;
			
			p_context->setfillstyle(FillSolid, nil, 0, 0);
			p_context->fillpolygon(p, 6);
		}
		
		// Draw cascade arrow if menu item has submenu
		if (p_button -> getmenumode() == WM_CASCADE)
		{
			MCSystemAppearance t_appearance;
			MCscreen->getsystemappearance(t_appearance);
			bool t_is_dark = (t_appearance == kMCSystemAppearanceDark);
			
			// Set arrow color based on dark mode
			if (t_is_dark)
				p_context->setforeground(p_context->getwhite());
			else
				p_context->setforeground(p_context->getblack());
			
			// Draw cascade arrow (>)
			MCPoint arrow[3];
			arrow[0].x = t_rect.x + t_rect.width - 9;
			arrow[1].x = arrow[2].x = arrow[0].x - 4;
			arrow[0].y = t_rect.y + (t_rect.height >> 1);
			arrow[1].y = arrow[0].y + 4;
			arrow[2].y = arrow[0].y - 4;
			
			p_context->fillpolygon(arrow, 3);
		}
		
		return true; // We handled the drawing
	}
	else
	{
		// Draw separator line
		MCSystemAppearance t_appearance;
		MCscreen->getsystemappearance(t_appearance);
		bool t_is_dark = (t_appearance == kMCSystemAppearanceDark);
		
		MCColor t_sep_color;
		if (t_is_dark)
		{
			t_sep_color.red = t_sep_color.green = t_sep_color.blue = 0x4040;
		}
		else
		{
			t_sep_color.red = t_sep_color.green = t_sep_color.blue = 0xC0C0;
		}
		
		MCRectangle t_rect = p_button -> getrect();
		p_context->setforeground(t_sep_color);
		p_context->setfillstyle(FillSolid, nil, 0, 0);
		MCRectangle t_line;
		MCU_set_rect(t_line, t_rect.x + 2, t_rect.y + t_rect.height / 2, t_rect.width - 4, 1);
		p_context->fillrect(t_line);
		return true;
	}
}

////////////////////////////////////////////////////////////////////////////////

MCTheme *MCThemeCreateNative(void)
{
	return new MCNativeTheme;
}

////////////////////////////////////////////////////////////////////////////////

typedef void (*MCGDIDrawFunc)(HDC p_hdc, void *p_context);
bool MCGDIDrawAlpha(uint32_t p_width, uint32_t p_height, MCGDIDrawFunc p_draw, void *p_context, MCImageBitmap *&r_bitmap);
void MCGDIDrawTheme(HDC p_dc, void *p_context);

typedef struct
{
	MCThemeDrawType type;
	MCThemeDrawInfo *info;
	MCPoint origin;
} MCGDIThemeDrawContext;

bool MCWin32ThemeDrawBuffered(MCGContextRef p_context, MCThemeDrawType p_type, MCThemeDrawInfo *p_info_ptr)
{
	bool t_success = true;

	int32_t t_x, t_y;
	uint32_t t_width, t_height;

	MCGDIThemeDrawContext t_context;
	t_context.type = p_type;
	t_context.info = p_info_ptr;

	t_x = p_info_ptr->bounds.x;
	t_y = p_info_ptr->bounds.y;
	t_width = p_info_ptr->bounds.width;
	t_height = p_info_ptr->bounds.height;

	// OXT-Beyond: has a DC in no-UI mode too (w32dc.h)
	HDC t_dc = MCWin32GetScreenDestinationDC();
	t_success = t_dc != nil;

	HDC t_paintdc = nil;
	HPAINTBUFFER t_buffer = nil;
	RECT t_target_rect;

	if (t_success)
	{
		SetRect(&t_target_rect, 0, 0, p_info_ptr->bounds.width, p_info_ptr->bounds.height);
		t_buffer = beginBufferedPaint(t_dc, &t_target_rect, BPBF_TOPDOWNDIB, NULL, &t_paintdc);
		t_success = t_buffer != nil;
	}

	RGBQUAD *t_bits = nil;
	int t_row_width = 0;
	if (t_success)
		t_success = S_OK == bufferedPaintClear(t_buffer, NULL);

	if (t_success)
	{
		MCGDIDrawTheme(t_paintdc, &t_context);
		t_success = S_OK == getBufferedPaintBits(t_buffer, &t_bits, &t_row_width);
	}

	if (t_success)
	{
		MCGRaster t_raster;
		t_raster.width = t_width;
		t_raster.height = t_height;
		t_raster.stride = t_row_width * sizeof(uint32_t);
		t_raster.pixels = t_bits;
		t_raster.format = kMCGRasterFormat_ARGB;

		MCGRectangle t_dst = MCGRectangleMake(t_x, t_y, t_width, t_height);
		
		// MM-2013-12-16: [[ Bug 11567 ]] Use bilinear filter when drawing theme elements.
        // MM-2014-01-27: [[ UpdateImageFilters ]] Updated to use new libgraphics image filter types (was bilinear).
		MCGContextDrawPixels(p_context, t_raster, t_dst, kMCGImageFilterMedium);
	}

	if (t_buffer != nil)
		endBufferedPaint(t_buffer, FALSE);

	return t_success;
}

// OXT-Beyond: whether Windows itself enlarges a part that is a picture as a
// whole, p_width by p_height pixels on the screen, for p_place. At 100 percent
// it leaves a check box, a radio button or a knob in its own size. From 125
// percent on it enlarges them, and draws them sharper than the picture of the
// screen would be in that size.
static bool MCThemePictureIsEnlarged(const MCThemeDrawInfo &p_info, uint32_t p_width, uint32_t p_height, const MCRectangle &p_place)
{
	HDC t_dc;
	t_dc = MCWin32GetScreenSourceDC();
	if (getThemePartSize == NULL || t_dc == NULL)
		return false;

	RECT t_usual_place, t_place;
	SetRect(&t_usual_place, 0, 0, p_width, p_height);
	SetRect(&t_place, 0, 0, p_place.width, p_place.height);

	SIZE t_usual, t_size;
	return getThemePartSize((HANDLE)p_info.theme, t_dc, p_info.part, p_info.state, &t_usual_place, TS_DRAW, &t_usual) == S_OK &&
		getThemePartSize((HANDLE)p_info.theme, t_dc, p_info.part, p_info.state, &t_place, TS_DRAW, &t_size) == S_OK &&
		MCThemePictureGrows(t_usual.cx, p_width, t_size.cx, p_place.width) &&
		MCThemePictureGrows(t_usual.cy, p_height, t_size.cy, p_place.height);
}

// OXT-Beyond: draws a part of the theme as the screen has it, p_width by
// p_height pixels, and fits it into p_dst without the p_frame pixels at each of
// its sides.
static bool MCThemeDrawPicture(MCGContextRef p_context, MCThemeDrawType p_type, const MCThemeDrawInfo &p_info, uint32_t p_width, uint32_t p_height, uint32_t p_frame, MCGRectangle p_dst)
{
	MCThemeDrawInfo t_info;
	t_info = p_info;
	t_info.bounds = MCRectangleMake(0, 0, p_width, p_height);
	t_info.clip = t_info.bounds;
	t_info.clip_interior = false;

	MCGDIThemeDrawContext t_context;
	t_context.type = p_type;
	t_context.info = &t_info;
	t_context.origin = MCPointMake(0, 0);

	MCImageBitmap *t_bitmap = nil;
	if (!MCGDIDrawAlpha(p_width, p_height, MCGDIDrawTheme, &t_context, t_bitmap))
		return false;

	MCGRaster t_raster;
	t_raster = MCImageBitmapGetMCGRaster(t_bitmap, true);
	t_raster.format = kMCGRasterFormat_ARGB;
	t_raster.pixels = (uint8_t *)t_raster.pixels + p_frame * t_raster.stride + p_frame * sizeof(uint32_t);
	t_raster.width -= 2 * p_frame;
	t_raster.height -= 2 * p_frame;

	MCGContextDrawPixels(p_context, t_raster, p_dst, kMCGImageFilterHigh);

	MCImageFreeBitmap(t_bitmap);

	return true;
}

bool MCThemeDraw(MCGContextRef p_context, MCThemeDrawType p_type, MCThemeDrawInfo *p_info_ptr)
{
	bool t_success = true;

	/* OVERHAUL - REVISIT: This does not seem to fix the issue of alpha-transparency with windows GDI calls, disabling for now */
	//if (beginBufferedPaint != nil)
	//	return MCWin32ThemeDrawBuffered(p_context, p_type, p_info_ptr);

	MCImageBitmap *t_bitmap = nil;
	int32_t t_x, t_y;
	uint32_t t_width, t_height;

	MCGRectangle t_dst;

	MCRectangle t_old_bounds, t_old_interior, t_old_clip;
	t_old_bounds = p_info_ptr->bounds;
	t_old_clip = p_info_ptr->clip;
	t_old_interior = p_info_ptr->interior;

	MCGAffineTransform t_transform;
	t_transform = MCGContextGetDeviceTransform(p_context);

	// OXT-Beyond: the theme has a check mark, the arrow of a menu or a slider's
	// knob as a picture for the screen's scale, and leaves it that small in a
	// larger place. A printed page is drawn at four times the card's size, so
	// they were a quarter of their size there, and half of it in a stack whose
	// scaleFactor is 2. (LiveCode's own code did that.) In a larger place such
	// a part is drawn as the screen has it, and that is fitted into the place
	// (theme-pixels.h), unless Windows does it.
	int32_t t_picture;
	t_picture = kMCThemePictureNone;
	uint32_t t_picture_width, t_picture_height, t_picture_frame;
	t_picture_width = t_picture_height = t_picture_frame = 0;
	MCRectangle t_picture_place;
	t_picture_place = MCRectangleMake(0, 0, 0, 0);
	// The scale at which every stack is drawn on the screen, 1.5 at 150 percent.
	// (MCResGetPixelScale is 1 on Windows, whatever the screen's scale is)
	MCGFloat t_screen_scale;
	t_screen_scale = MCThemeGetScreenDPI(MCWin32GetScreenSourceDC()) / 96.0f;
	if (MCGAffineTransformIsRectangular(t_transform) && !MCU_empty_rect(p_info_ptr->bounds) &&
		MCThemePictureNeedsFitting(MCMax(t_transform.a, t_transform.d), t_screen_scale))
		t_picture = p_info_ptr->picture;
	if (t_picture != kMCThemePictureNone)
	{
		t_picture_width = MCThemePicturePixels(p_info_ptr->bounds.width, t_screen_scale);
		t_picture_height = MCThemePicturePixels(p_info_ptr->bounds.height, t_screen_scale);
		t_picture_place = MCGRectangleGetIntegerRect(MCGRectangleApplyAffineTransform(MCRectangleToMCGRectangle(p_info_ptr->bounds), t_transform));
		if (t_picture == kMCThemePictureWhole && MCThemePictureIsEnlarged(*p_info_ptr, t_picture_width, t_picture_height, t_picture_place))
			t_picture = kMCThemePictureNone;
	}
	if (t_picture != kMCThemePictureNone)
	{
		t_picture_frame = MCThemePictureFrame(t_picture_width, t_picture_height, t_picture, t_screen_scale);
		if (t_picture_frame == 0)
			return MCThemeDrawPicture(p_context, p_type, *p_info_ptr, t_picture_width, t_picture_height, 0,
				MCGRectangleApplyAffineTransform(MCRectangleToMCGRectangle(t_picture_place), MCGAffineTransformInvert(t_transform)));
	}

	// IM-2013-12-13: [[ HiDPI ]] Improve scaled UI appearance by rendering at transformed size.
	if (MCGAffineTransformIsRectangular(t_transform))
	{
		// render theme elements at scaled size

		MCGRectangle t_scaled_bounds;
		t_scaled_bounds = MCGRectangleApplyAffineTransform(MCRectangleToMCGRectangle(p_info_ptr->bounds), t_transform);

		MCGRectangle t_scaled_interior;
		t_scaled_interior = MCGRectangleApplyAffineTransform(MCRectangleToMCGRectangle(p_info_ptr->interior), t_transform);

		MCGRectangle t_scaled_clip;
		t_scaled_clip = MCGRectangleApplyAffineTransform(MCRectangleToMCGRectangle(p_info_ptr->clip), t_transform);

		MCRectangle t_int_bounds;
		t_int_bounds = MCGRectangleGetIntegerInterior(t_scaled_bounds);

		MCRectangle t_int_interior;
		t_int_interior = MCGRectangleGetIntegerBounds(t_scaled_interior);

		MCRectangle t_int_clip;
		t_int_clip = MCGRectangleGetIntegerBounds(t_scaled_clip);
		t_int_clip = MCU_intersect_rect(t_int_clip, t_int_bounds);


		t_width = t_int_clip.width;
		t_height = t_int_clip.height;

		p_info_ptr->bounds = t_int_bounds;
		p_info_ptr->interior = t_int_interior;
		p_info_ptr->clip = t_int_clip;

		t_x = t_int_clip.x;
		t_y = t_int_clip.y;

		t_dst = MCGRectangleApplyAffineTransform(MCRectangleToMCGRectangle(t_int_clip), MCGAffineTransformInvert(t_transform));

		// OXT-Beyond: where the picture inside the frame goes
		if (t_picture_frame != 0)
		{
			int32_t t_left, t_top, t_right, t_bottom;
			t_left = MCThemePictureLine(t_picture_frame, t_picture_width, t_int_bounds.width);
			t_top = MCThemePictureLine(t_picture_frame, t_picture_height, t_int_bounds.height);
			t_right = MCThemePictureLine(t_picture_width - t_picture_frame, t_picture_width, t_int_bounds.width);
			t_bottom = MCThemePictureLine(t_picture_height - t_picture_frame, t_picture_height, t_int_bounds.height);
			t_picture_place = MCRectangleMake(t_int_bounds.x + t_left, t_int_bounds.y + t_top, t_right - t_left, t_bottom - t_top);
		}
	}
	else
	{
		// render at normalsize & draw into target rect
	t_x = p_info_ptr->bounds.x;
	t_y = p_info_ptr->bounds.y;

	t_width = p_info_ptr->bounds.width;
	t_height = p_info_ptr->bounds.height;

		t_dst = MCGRectangleMake(t_x, t_y, t_width, t_height);
	}

	MCGDIThemeDrawContext t_context;
	t_context.type = p_type;
	t_context.info = p_info_ptr;
	t_context.origin = MCPointMake(t_x, t_y);


	// render theme to bitmap
	t_success = MCGDIDrawAlpha(t_width, t_height, MCGDIDrawTheme, &t_context, t_bitmap);
	if (t_success)
	{
		// OXT-Beyond: the theme's own small picture is taken out of the frame
		if (t_picture_frame != 0)
		{
			MCRectangle t_hole;
			t_hole = MCU_intersect_rect(t_picture_place, MCRectangleMake(t_x, t_y, t_width, t_height));
			for (int32_t y = t_hole.y - t_y; y < t_hole.y - t_y + t_hole.height; y++)
				MCMemoryClear((uint8_t *)t_bitmap->data + y * t_bitmap->stride + (t_hole.x - t_x) * sizeof(uint32_t), t_hole.width * sizeof(uint32_t));
		}

		MCGRaster t_raster;
		t_raster = MCImageBitmapGetMCGRaster(t_bitmap, true);
		t_raster.format = kMCGRasterFormat_ARGB;

		
		// MM-2013-12-16: [[ Bug 11567 ]] Use bilinear filter when drawing theme elements.
        // MM-2014-01-27: [[ UpdateImageFilters ]] Updated to use new libgraphics image filter types (was bilinear).
		MCGContextDrawPixels(p_context, t_raster, t_dst, kMCGImageFilterMedium);

		if (t_picture_frame != 0)
			t_success = MCThemeDrawPicture(p_context, p_type, *p_info_ptr, t_picture_width, t_picture_height, t_picture_frame,
				MCGRectangleApplyAffineTransform(MCRectangleToMCGRectangle(t_picture_place), MCGAffineTransformInvert(t_transform)));
	}

	p_info_ptr->bounds = t_old_bounds;
	p_info_ptr->interior = t_old_interior;
	p_info_ptr->clip = t_old_clip;

	MCImageFreeBitmap(t_bitmap);

	return t_success;
}

void MCGDIDrawTheme(HDC p_dc, void *p_context)
{
	MCGDIThemeDrawContext *t_context = (MCGDIThemeDrawContext*)p_context;

	MCThemeDrawInfo& p_info = *t_context->info;

	HRGN t_clip_region = NULL;

	// IM-2013-12-13: [[ HiDPI ]] Use context origin to offset drawing rects
	int32_t t_xoff, t_yoff;
	t_xoff = t_context->origin.x;
	t_yoff = t_context->origin.y;

	MCRectangle t_bounds, t_interior, t_clip;
	t_bounds = MCU_offset_rect(p_info.bounds, -t_xoff, -t_yoff);
	t_interior = MCU_offset_rect(p_info.interior, -t_xoff, -t_yoff);
	t_clip = MCU_offset_rect(p_info.clip, -t_xoff, -t_yoff);

	if (p_info . clip_interior)
	{
		HRGN t_outside_region;
		t_outside_region = CreateRectRgn(t_bounds.x, t_bounds.y, t_bounds.x + t_bounds.width, t_bounds.y + t_bounds.height);

		HRGN t_inside_region;
		t_inside_region = CreateRectRgn(t_interior.x, t_interior.y, t_interior.x + t_interior.width, t_interior.y + t_interior.height);

		CombineRgn(t_inside_region, t_outside_region, t_inside_region, RGN_DIFF);
		DeleteObject(t_outside_region);

		t_clip_region = t_inside_region;
	}

	SaveDC(p_dc);

	if (t_clip_region != NULL)
		SelectClipRgn(p_dc, t_clip_region);

	RECT t_widget_rect;
	RECT t_clip_rect;
	SetRect(&t_widget_rect, t_bounds.x, t_bounds.y, t_bounds.x + t_bounds.width, t_bounds.y + t_bounds.height);
	SetRect(&t_clip_rect, t_clip.x, t_clip.y, t_clip.x + t_clip.width, t_clip.y + t_clip.height);
	drawThemeBG(p_info . theme, p_dc, p_info . part, p_info . state, &t_widget_rect, &t_clip_rect);

	RestoreDC(p_dc, -1);

	if (t_clip_region != NULL)
		DeleteObject(t_clip_region);
}

////////////////////////////////////////////////////////////////////////////////
