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

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "parsedef.h"
#include "objdefs.h"

#include "font.h"
#include "util.h"

#include "globals.h"
#include "startup.h"

#include "systemfonts.h"
#include "w32printer.h"
#include "w32dc.h"

#include <strsafe.h>

typedef struct _x2W32Font
{
	const unichar_t *Xfontname;
	const unichar_t *W32fontname;
}
X2W32FontTable;



/* Can't use GetDeviceCaps() to set the screen width because the width is different */
/* in "small font" and "large font" modes. The screen width is 120 in large font mode */
/* which mass up the MC display. The workarround is to fix the screen width to 96 */
/* which is the small font mode size*/
#define SCREEN_WIDTH_FOR_FONT_USE  96

#define MAX_XFONT2W32FONT    14
#define MAX_ENCODING2FONT    14

static X2W32FontTable XWfonts[MAX_XFONT2W32FONT] =
    { //X&WIN font table
        { L"Charter", L"Courier New" },
        { L"Chicago", L"MS Sans Serif" },
        { L"Charcoal", L"MS Sans Serif" },
        { L"Clean", L"Courier New" },
        { L"Courier", L"Courier New" },
        { L"fixed", L"MS Sans Serif" },
        { L"Geneva", L"MS Sans Serif" },
        { L"Helvetica", L"Arial" },
        { L"Lucida", L"Lucida Console" },
        { L"LucidaBright", L"Lucida Console" },
        { L"LucidaTypewriter", L"Lucida Console" },
        { L"New Century Schoolbook", L"Times New Roman" },
        { L"terminal", L"Courier New" },
        { L"Times", L"Times New Roman" }
    };

uint2 weighttable[] =
    {
        FW_DONTCARE,
        FW_THIN,
        FW_EXTRALIGHT,
        FW_LIGHT,
        FW_NORMAL,
        FW_MEDIUM,
        FW_SEMIBOLD,
        FW_BOLD,
        FW_EXTRABOLD,
        FW_HEAVY,
    };

/* W32 does not have this
   uint2 widthtable[] = {
   FWIDTH_DONT_CARE,
   FWIDTH_ULTRA_CONDENSED,
   FWIDTH_EXTRA_CONDENSED,
   FWIDTH_CONDENSED,
   FWIDTH_SEMI_CONDENSED,
   FWIDTH_NORMAL,
   FWIDTH_SEMI_EXPANDED,
   FWIDTH_EXPANDED,
   FWIDTH_EXTRA_EXPANDED,
   FWIDTH_ULTRA_EXPANDED,
   };*/

static void mapfacename(unichar_t *buffer, const unichar_t *source, bool printer)
{
	for (int i = 0; i < MAX_XFONT2W32FONT; i++)
	{
		if (lstrcmpiW(source, XWfonts[i].Xfontname) == 0)
		{
			/* UNCHECKED */ StringCchCopyW(buffer, LF_FACESIZE, XWfonts[i].W32fontname);
			return;
		}
	}

	// Mapping not found
	if (printer)
		StringCchCopyW(buffer, LF_FACESIZE, L"Arial");
	else if (buffer != source)
		StringCchCopyW(buffer, LF_FACESIZE, source);
}

struct Language2FontCharset
{
	Lang_charset language;
	uint1 charset;
};

static Language2FontCharset s_fontcharsetmap[] =
{
	{LCH_ENGLISH, ANSI_CHARSET},
	{LCH_ROMAN, ANSI_CHARSET},
	{LCH_JAPANESE, SHIFTJIS_CHARSET},
	{LCH_CHINESE, CHINESEBIG5_CHARSET},
	{LCH_KOREAN, HANGUL_CHARSET},
	{LCH_ARABIC, ARABIC_CHARSET},
	{LCH_HEBREW, HEBREW_CHARSET},
	{LCH_RUSSIAN, RUSSIAN_CHARSET},
	{LCH_TURKISH, TURKISH_CHARSET},
	{LCH_BULGARIAN, RUSSIAN_CHARSET},
	{LCH_UKRAINIAN, RUSSIAN_CHARSET},
	{LCH_POLISH, EASTEUROPE_CHARSET},
	{LCH_GREEK, GREEK_CHARSET},
	{LCH_SIMPLE_CHINESE, GB2312_CHARSET},
	{LCH_THAI, THAI_CHARSET},
	{LCH_VIETNAMESE, VIETNAMESE_CHARSET},
	{LCH_LITHUANIAN, BALTIC_CHARSET},
	{LCH_UNICODE, ANSI_CHARSET}
};

// OXT-Beyond: see w32dc.h. Defined here because the server engine compiles
// this file (and not w32dc.cpp); its MCscreen is always a plain MCUIDC
// (srvmain.cpp), whether or not there are windows. The DCs made here are made
// as MCScreenDC::open makes its own.
static bool MCWin32ScreenHasDCs(void)
{
#ifdef _SERVER
	return false;
#else
	return MCStartupHasUI();
#endif
}

HDC MCWin32GetScreenSourceDC(void)
{
	if (MCWin32ScreenHasDCs())
		return static_cast<MCScreenDC *>(MCscreen)->getsrchdc();

	static HDC s_src_dc = CreateCompatibleDC(NULL);
	return s_src_dc;
}

HDC MCWin32GetScreenDestinationDC(void)
{
	if (MCWin32ScreenHasDCs())
		return static_cast<MCScreenDC *>(MCscreen)->getdsthdc();

	static HDC s_dst_dc = CreateCompatibleDC(NULL);
	return s_dst_dc;
}

// Sets the lfFaceName of a LOGFONT structure to the correct name for the
// appropriate special UI font
static void set_facename_for_status_font(LOGFONTW& x_logfont)
{
    // Cache the face name to avoid repeated queries
    static WCHAR s_facename[sizeof(x_logfont.lfFaceName) / sizeof(x_logfont.lfFaceName[0])];
    if (s_facename[0] == 0)
    {
        NONCLIENTMETRICSW ncm;
        ncm.cbSize = sizeof(ncm);
        SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0);
        memcpy(s_facename, ncm.lfStatusFont.lfFaceName, sizeof(s_facename));
    }
    
    memcpy(x_logfont.lfFaceName, s_facename, sizeof(s_facename));
}

static void set_facename_for_menu_font(LOGFONTW& x_logfont)
{
    // Cache the face name to avoid repeated queries
    static WCHAR s_facename[sizeof(x_logfont.lfFaceName) / sizeof(x_logfont.lfFaceName[0])];
    if (s_facename[0] == 0)
    {
        NONCLIENTMETRICSW ncm;
        ncm.cbSize = sizeof(ncm);
        SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0);
        memcpy(s_facename, ncm.lfMenuFont.lfFaceName, sizeof(s_facename));
    }
    
    memcpy(x_logfont.lfFaceName, s_facename, sizeof(s_facename));
}

static void set_facename_for_message_font(LOGFONTW& x_logfont)
{
    // Cache the face name to avoid repeated queries
    static WCHAR s_facename[sizeof(x_logfont.lfFaceName) / sizeof(x_logfont.lfFaceName[0])];
    if (s_facename[0] == 0)
    {
        NONCLIENTMETRICSW ncm;
        ncm.cbSize = sizeof(ncm);
        SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0);
        memcpy(s_facename, ncm.lfMessageFont.lfFaceName, sizeof(s_facename));
    }
    
    memcpy(x_logfont.lfFaceName, s_facename, sizeof(s_facename));
}

////////////////////////////////////////////////////////////////////////////////

class MCWindowsFonts: public MCSystemFonts
{
public:
	void make(MCNameRef p_name, uint2 p_size, uint2 p_style, bool p_printer, MCFontStruct& r_font) override;
	void unmake(MCFontStruct& p_font) override;

	bool hasprinterfonts(void) const override { return true; }

	bool listnames(MCStringRef p_type, MCListRef& r_names) override;
	bool listsizes(MCStringRef p_name, MCListRef& r_sizes) override;
	bool liststyles(MCStringRef p_name, uint2 p_size, MCListRef& r_styles) override;
	bool listfaces(MCStringRef p_name, MCListRef& r_faces) override;
};

MCSystemFonts *MCSystemFonts::open(void)
{
	return new (nothrow) MCWindowsFonts;
}

void MCWindowsFonts::make(MCNameRef fname, uint2 size, uint2 style, bool printer, MCFontStruct& r_font)
{
	LOGFONTW logfont;
	memset(&logfont, 0, sizeof(LOGFONTW));

	// OXT-Beyond: a face's name too long for a LOGFONT, found by its GDI
	//   family (below)
	bool t_long_face = false;
	int32_t t_long_face_weight = 0;
	bool t_long_face_italic = false;
	int32_t t_long_face_stretch = 5;
	// the width of the face the font is made for (DWRITE_FONT_STRETCH; 5
	// is normal), which the LOGFONT cannot hold, for DirectWrite
	// (MCGFontSetPlatformFaceStretch)
	int32_t t_face_stretch = 5;

    // Is the font name one of the special UI font names?
    if (MCNameIsEqualToCaseless(fname, MCN_font_usertext))
        set_facename_for_message_font(logfont);
    else if (MCNameIsEqualToCaseless(fname, MCN_font_menutext))
        set_facename_for_menu_font(logfont);
    else if (MCNameIsEqualToCaseless(fname, MCN_font_content))
        set_facename_for_message_font(logfont);
    else if (MCNameIsEqualToCaseless(fname, MCN_font_message))
        set_facename_for_message_font(logfont);
    else if (MCNameIsEqualToCaseless(fname, MCN_font_tooltip))
        set_facename_for_status_font(logfont);
    else if (MCNameIsEqualToCaseless(fname, MCN_font_system))
        set_facename_for_message_font(logfont);
    else
    {
        //parse font and encoding
        MCAutoStringRef t_name;
        MCAutoStringRefAsWString t_fname_wstr;
        if (!MCFontNameWithoutEncoding(fname, &t_name) ||
            !t_fname_wstr.Lock(*t_name))
            return;

        // Copy the family name
        if (StringCchCopyW(logfont.lfFaceName, LF_FACESIZE, *t_fname_wstr) != S_OK)
        {
            // OXT-Beyond: a name of LF_FACESIZE characters or more, such as
            //   the face "Source Code Pro ExtraLight Italic" that
            //   fontNames("faces") lists, is that face's GDI family, weight
            //   and slant (MCGFontResolvePlatformFaceName). Before, the font
            //   was left with no handle and no metrics; a long name that is
            //   no face now takes the default font, as an unknown name does.
            MCAutoStringRef t_gdi_family;
            MCAutoStringRefAsWString t_gdi_family_wstr;
            if (MCGFontResolvePlatformFaceName(*t_name, weighttable[MCF_getweightint(style)], (style & FA_ITALIC) != 0,
                                               &t_gdi_family, t_long_face_weight, t_long_face_italic, t_long_face_stretch) &&
                t_gdi_family_wstr.Lock(*t_gdi_family) &&
                StringCchCopyW(logfont.lfFaceName, LF_FACESIZE, *t_gdi_family_wstr) == S_OK)
                t_long_face = true;
            else
                logfont.lfFaceName[0] = 0;
        }
    }

	// MW-2012-05-03: [[ Bug 10180 ]] Make sure the default charset for the font
	//   is chosen - otherwise things like WingDings don't work!
	logfont.lfCharSet = DEFAULT_CHARSET;

	HDC hdc;

	// MW-2013-11-07: [[ Bug 11393 ]] 'printer' in the fontstruct now means use ideal
	//   metrics for rendering and measuring.
	// OXT-Beyond: MCWin32GetScreenSourceDC, which has a DC in no-UI mode
	// too (w32dc.h); a garbage DC left the metrics below uninitialised.
	hdc = MCWin32GetScreenSourceDC();
	logfont.lfHeight = MulDiv(MulDiv(size, 7, 8),
	                          SCREEN_WIDTH_FOR_FONT_USE, 72);

	logfont.lfWeight = weighttable[MCF_getweightint(style)];
	if (style & FA_ITALIC)
		logfont.lfItalic = TRUE;
	if (t_long_face)
	{
		logfont.lfWeight = t_long_face_weight;
		logfont.lfItalic = t_long_face_italic ? TRUE : FALSE;
		t_face_stretch = t_long_face_stretch;
	}
	if (style & FA_OBLIQUE)
		logfont.lfOrientation = 3600 - 150; /* 15 degree forward slant */
	
	HFONT newfont = CreateFontIndirectW(&logfont);
	SelectObject(hdc, newfont);

	unichar_t t_testname[LF_FACESIZE];
	memset(t_testname, 0, LF_FACESIZE * sizeof(unichar_t));
	GetTextFaceW(hdc, LF_FACESIZE, t_testname);

	// MW-2012-02-13: If we failed to find an exact match then remap the font name and
	//   try again.
	if (newfont == NULL || lstrcmpiW(t_testname, logfont.lfFaceName) != 0)
	{
		if (newfont != NULL)
			DeleteObject(newfont);
		newfont = NULL;

		// OXT-Beyond: a name GDI does not know as a family but DirectWrite
		//   knows as a face ("Segoe UI Semibold Italic", "Bahnschrift Light
		//   Condensed") is that face's GDI family, weight and slant, so that
		//   GDI's metrics, which lay the lines out, are the face's
		//   (MCGFontResolvePlatformFaceName, libgraphics/src/directwrite-skia.cpp)
		MCAutoStringRef t_gdi_family;
		int32_t t_face_weight = 0;
		bool t_face_italic = false;
		int32_t t_face_width = 5;
		MCAutoStringRef t_requested;
		if (MCStringCreateWithWString(logfont.lfFaceName, &t_requested) &&
			MCGFontResolvePlatformFaceName(*t_requested, logfont.lfWeight, logfont.lfItalic != 0, &t_gdi_family, t_face_weight, t_face_italic, t_face_width))
		{
			MCAutoStringRefAsWString t_gdi_family_wstr;
			LOGFONTW t_face_logfont = logfont;
			if (t_gdi_family_wstr.Lock(*t_gdi_family) &&
				StringCchCopyW(t_face_logfont.lfFaceName, LF_FACESIZE, *t_gdi_family_wstr) == S_OK)
			{
				t_face_logfont.lfWeight = t_face_weight;
				t_face_logfont.lfItalic = t_face_italic ? TRUE : FALSE;
				newfont = CreateFontIndirectW(&t_face_logfont);
				if (newfont != NULL)
				{
					SelectObject(hdc, newfont);
					memset(t_testname, 0, LF_FACESIZE * sizeof(unichar_t));
					GetTextFaceW(hdc, LF_FACESIZE, t_testname);
					if (lstrcmpiW(t_testname, t_face_logfont.lfFaceName) == 0)
					{
						logfont = t_face_logfont;
						t_face_stretch = t_face_width;
					}
					else
					{
						DeleteObject(newfont);
						newfont = NULL;
					}
				}
			}
		}
	}

	if (newfont == NULL || lstrcmpiW(t_testname, logfont.lfFaceName) != 0)
	{
		if (newfont != NULL)
			DeleteObject(newfont);

		// the face asked for was not found: the default font's own width
		t_face_stretch = 5;
		mapfacename(logfont.lfFaceName, logfont.lfFaceName, printer);

		// Force the resulting font to be TrueType and with ANSI charset (otherwise
		// we get strange UI symbol font on XP).
		logfont.lfCharSet = ANSI_CHARSET;
		logfont.lfOutPrecision = OUT_TT_ONLY_PRECIS;
		newfont = CreateFontIndirectW(&logfont);
		SelectObject(hdc, newfont);
	}

	// At this point we will have either found an exact match for the textFont, mapped
	// using the defaults table and found a match, or been given a default truetype font.

	TEXTMETRICW tm;
	GetTextMetricsW(hdc, &tm);
	r_font.fid = (MCSysFontHandle)newfont;
	r_font.typeface = newfont;
	MCGFontSetPlatformFaceStretch(newfont, t_face_stretch);
    
    // We divide the internal leading evenly over ascent and descent. This is
    // done because we need to account for it but the text layout code doesn't
    // know about internal leading.
    r_font.m_ascent = tm.tmAscent + (tm.tmInternalLeading+1)/2;
    r_font.m_descent = tm.tmDescent + (tm.tmInternalLeading)/2;
    r_font.m_leading = tm.tmExternalLeading;
    r_font.m_xheight = tm.tmAveCharWidth;
}

void MCWindowsFonts::unmake(MCFontStruct& p_font)
{
	if (!MCStartupHasUI())
		return;
	// before the handle can be made again for another font
	MCGFontSetPlatformFaceStretch(p_font.fid, 5);
	DeleteObject((HFONT)p_font.fid);
}

////////////////////////////////////////////////////////////////////////////////

static compare_t _MCFontListCompareNames(const MCValueRef *p_left, const MCValueRef *p_right)
{
	MCAssert(MCValueGetTypeCode(*p_left) == kMCValueTypeCodeString);
	MCAssert(MCValueGetTypeCode(*p_right) == kMCValueTypeCodeString);

	return MCStringCompareTo(MCStringRef(*p_left), MCStringRef(*p_right), kMCStringOptionCompareExact);
}

static compare_t _MCFontListCompareNamesCaseless(const MCValueRef *p_left, const MCValueRef *p_right)
{
	return MCStringCompareTo(MCStringRef(*p_left), MCStringRef(*p_right), kMCStringOptionCompareCaseless);
}

bool MCWindowsFonts::listnames(MCStringRef p_type, MCListRef& r_names)
{
	if (!MCStartupHasUI())
	{
		r_names = MCValueRetain(kMCEmptyList);
		return true;
	}

	// OXT-Beyond: fontNames("faces"): every family and every face by the
	//   names a textFont finds it by (its full name, its family and face
	//   names, its GDI family), sorted, with no name twice. Any other type is
	//   as it was (LiveCode bug 21804: the families alone)
	bool t_faces = MCStringIsEqualToCString(p_type, "faces", kMCCompareCaseless);

	MCAutoProperListRef t_names;
	if (t_faces ? !MCGFontGetPlatformFaceList(&t_names) : !MCGFontGetPlatformFontList(&t_names))
		return false;

	MCAssert(MCProperListIsListOfType(*t_names, kMCValueTypeCodeString));
	// sort list (of strings) alphabetically
	if (!MCProperListSort(*t_names, false, t_faces ? _MCFontListCompareNamesCaseless : _MCFontListCompareNames))
		return false;

	MCAutoListRef t_name_list;
	if (!MCListCreateMutable('\n', &t_name_list))
		return false;

	MCStringRef t_last = nil;
	uintptr_t t_index = 0;
	MCValueRef t_element = nil;
	while (MCProperListIterate(*t_names, t_index, t_element))
	{
		if (t_faces && t_last != nil && MCStringIsEqualTo(t_last, MCStringRef(t_element), kMCStringOptionCompareCaseless))
			continue;
		if (!MCListAppend(*t_name_list, t_element))
			return false;
		t_last = MCStringRef(t_element);
	}

	r_names = t_name_list.Take();
	return true;
}

// OXT-Beyond: fontStyles(name, size, "faces"): the face names of the family
//   (or of the face's family) as DirectWrite names them
bool MCWindowsFonts::listfaces(MCStringRef p_name, MCListRef& r_faces)
{
	if (!MCStartupHasUI())
	{
		r_faces = MCValueRetain(kMCEmptyList);
		return true;
	}

	MCAutoProperListRef t_styles;
	if (!MCGFontGetPlatformFaceStyles(p_name, &t_styles))
		return false;

	MCAutoListRef t_list;
	if (!MCListCreateMutable('\n', &t_list))
		return false;

	uintptr_t t_index = 0;
	MCValueRef t_element = nil;
	while (MCProperListIterate(*t_styles, t_index, t_element))
		if (!MCListAppend(*t_list, t_element))
			return false;

	r_faces = t_list.Take();
	return true;
}

bool MCWindowsFonts::listsizes(MCStringRef p_name, MCListRef& r_sizes)
{
	if (!MCStartupHasUI())
	{
		r_sizes = MCValueRetain(kMCEmptyList);
		return true;
	}

	// All DirectWrite fonts are scalable, so size is always 0.
	return MCFontListAnySize(r_sizes);
}

bool MCWindowsFonts::liststyles(MCStringRef p_name, uint2 p_size, MCListRef& r_styles)
{
	if (!MCStartupHasUI())
	{
		r_styles = MCValueRetain(kMCEmptyList);
		return true;
	}

	MCAutoListRef t_list;
	if (!MCListCreateMutable('\n', &t_list))
		return false;

	bool t_success = true;
	t_success = MCListAppend(*t_list, MCN_plain) &&
		MCListAppend(*t_list, MCN_bold) &&
		MCListAppend(*t_list, MCN_italic) &&
		MCListAppend(*t_list, MCN_bold_italic);

	return t_success && MCListCopy(*t_list, r_styles);
}
