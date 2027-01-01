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

//
// font style handling routines
//

#ifndef __OXT_FONT__
#define __OXT_FONT__

#include "graphics.h"
#include "parsedef.h"

////////////////////////////////////////////////////////////////////////////////

typedef struct OXTFont *OXTFontRef;

typedef uint32_t OXTFontStyle;
enum
{
	kOXTFontStyleBold = 1 << 0,
	kOXTFontStyleItalic = 1 << 1,
	kOXTFontStyleOblique = 1 << 2,
	kOXTFontStyleExpanded = 1 << 3,
	kOXTFontStyleCondensed = 1 << 4,

	kOXTFontStylePrinterMetrics = 1 << 5,
};

// (loadedfonts.cpp)
bool OXTFontInitialize(void);
void OXTFontFinalize(void);

// There is no font any more. (An engine can start in a process that had one before)
void OXTFontForgetAll(void);

// Every font is looked for again, as the system has one more font file, or one less
void OXTFontRemap(void);

bool OXTFontCreate(OXTNameRef name, OXTFontStyle style, int32_t size, OXTFontRef& r_font);
bool OXTFontCreateWithFontStruct(OXTNameRef name, OXTFontStyle style, int32_t size, OXTFontStruct*, OXTFontRef& r_font);
bool OXTFontCreateWithHandle(OXTSysFontHandle, OXTNameRef name, OXTFontRef& r_font);
OXTFontRef OXTFontRetain(OXTFontRef font);
void OXTFontRelease(OXTFontRef font);

OXTNameRef OXTFontGetName(OXTFontRef font);
OXTFontStyle OXTFontGetStyle(OXTFontRef font);
int32_t OXTFontGetSize(OXTFontRef font);
void *OXTFontGetHandle(OXTFontRef font);

bool OXTFontHasPrinterMetrics(OXTFontRef font);

coord_t OXTFontGetAscent(OXTFontRef font);
coord_t OXTFontGetDescent(OXTFontRef font);
coord_t OXTFontGetLeading(OXTFontRef font);
coord_t OXTFontGetXHeight(OXTFontRef font);

typedef void (*OXTFontBreakTextCallback)(OXTFontRef font, OXTStringRef p_text, OXTRange p_range, void *ctxt);
void OXTFontBreakText(OXTFontRef font, OXTStringRef p_text, OXTRange p_range, OXTFontBreakTextCallback callback, void *callback_data, bool p_rtl, bool p_measure);

// MW-2013-12-19: [[ Bug 11606 ]] This returns the unrounded width of the text as a float - its used by
//   the field to calculate accumulated width of text in blocks.
// MM-2014-04-16: [[ Bug 11964 ]] Updated prototype to take transform parameter.
OXTGFloat OXTFontMeasureTextSubstringFloat(OXTFontRef font, OXTStringRef p_text, OXTRange p_range, const OXTGAffineTransform &p_transform);
OXTGFloat OXTFontMeasureTextFloat(OXTFontRef font, OXTStringRef p_text, const OXTGAffineTransform &p_transform);
int32_t OXTFontMeasureTextSubstring(OXTFontRef font, OXTStringRef p_text, OXTRange p_range, const OXTGAffineTransform &p_transform);
int32_t OXTFontMeasureText(OXTFontRef font, OXTStringRef p_text, const OXTGAffineTransform &p_transform);

bool OXTFontMeasureTextImageBounds(OXTFontRef p_font, OXTStringRef p_string, const OXTGAffineTransform &p_transform, OXTGRectangle &r_bounds);
bool OXTFontMeasureTextSubstringImageBounds(OXTFontRef p_font, OXTStringRef p_string, OXTRange p_range, const OXTGAffineTransform &p_transform, OXTGRectangle &r_bounds);

void OXTFontDrawText(OXTGContextRef p_gcontext, coord_t x, coord_t y, OXTStringRef p_text, OXTFontRef font, bool p_rtl, bool p_can_break);
void OXTFontDrawTextSubstring(OXTGContextRef p_gcontext, coord_t x, coord_t y, OXTStringRef p_text, OXTRange p_range, OXTFontRef font, bool p_rtl, bool p_can_break);
OXTFontStyle OXTFontStyleFromTextStyle(uint2 text_style);
uint16_t OXTFontStyleToTextStyle(OXTFontStyle font_style);

/* LEGACY */
OXTFontStruct* OXTFontGetFontStruct(OXTFontRef font);

////////////////////////////////////////////////////////////////////////////////

// Initialize the logical font table.
bool OXTLogicalFontTableInitialize(void);
// Finalize the logical font table.
void OXTLogicalFontTableFinalize(void);

// Build the logical font table for object's starting at 'root'. This method
// recurses down the object hierarchy, creating entries for each font required
// by all the objects. It replaces any existing font table.
void OXTLogicalFontTableBuild(OXTObject *root, uint32_t part, uint32_t version);

// Read the logical font table from a stream. It replaces any existing font table.
IO_stat OXTLogicalFontTableLoad(IO_handle stream, uint32_t version);

// Save the logical font table out to a stream.
IO_stat OXTLogicalFontTableSave(IO_handle stream, uint32_t version);

// Finish with the logical font table.
void OXTLogicalFontTableFinish(void);

// Put the given font attrs in the logical font table, if they are not there yet.
void OXTLogicalFontTableAdd(OXTNameRef p_textfont, uint2 p_textstyle, uint2 p_textsize, bool p_unicode);

// Lookup the given font attrs in the logical font table and return the index
// for it.
uint2 OXTLogicalFontTableMap(OXTNameRef p_textfont, uint2 p_textstyle, uint2 p_textsize, bool p_unicode);

// Lookup the given index in the logical font table, and return its attrs.
void OXTLogicalFontTableLookup(uint2 index, OXTNameRef& r_textfont, uint2& r_textstyle, uint2& r_textsize, bool& r_unicode);


////////////////////////////////////////////////////////////////////////////////

typedef struct OXTLoadedFont *OXTLoadedFontRef;

// Attempt to load the given file as a font. If globally is true, the font is
// loaded for all applications, otherwise just for the current one. If the
// font is already loaded and the globally flag has changed an attempt is first
// made to unload it before loading it again.
bool OXTFontLoad(OXTStringRef p_path, bool p_globally);

// Attempt to unload the given file as a font.
bool OXTFontUnload(OXTStringRef p_path);

// Look for every font again if fonts were installed or removed since the engine
// last looked. Not to be called while text is laid out or drawn.
void OXTFontFollowSystem(void);

// List all currently loaded font files (loaded via OXTFontLoad).
bool OXTFontListLoaded(uindex_t& r_count, OXTStringRef*& r_list);

////////////////////////////////////////////////////////////////////////////////

enum Font_weight {
    OXTFW_UNDEFINED,
    OXTFW_ULTRALIGHT,
    OXTFW_EXTRALIGHT,
    OXTFW_LIGHT,
    OXTFW_SEMILIGHT,
    OXTFW_MEDIUM,
    OXTFW_SEMIBOLD,
    OXTFW_BOLD,
    OXTFW_EXTRABOLD,
    OXTFW_ULTRABOLD
};

enum Font_expand {
    FE_UNDEFINED,
    FE_ULTRACONDENSED,
    FE_EXTRACONDENSED,
    FE_CONDENSED,
    FE_SEMICONDENSED,
    FE_NORMAL,
    FE_SEMIEXPANDED,
    FE_EXPANDED,
    FE_EXTRAEXPANDED,
    FE_ULTRAEXPANDED
};

enum Font_textstyle {
	FTS_UNKNOWN,
	FTS_BOLD,
	FTS_CONDENSED,
	FTS_EXPANDED,
	FTS_ITALIC,
	FTS_OBLIQUE,
	FTS_BOX,
	FTS_3D_BOX,
	FTS_UNDERLINE,
	FTS_STRIKEOUT,
	FTS_LINK
};

extern uint2 OXTF_getweightint(uint2 style);
extern const char *OXTF_getweightstring(uint2 style);
extern Boolean OXTF_setweightstring(uint2 &style, OXTStringRef data);
extern uint2 OXTF_getexpandint(uint2 style);
extern const char *OXTF_getexpandstring(uint2 style);
extern Boolean OXTF_setexpandstring(uint2 &style, OXTStringRef data);
extern const char *OXTF_getslantlongstring(uint2 style);
extern Boolean OXTF_setslantlongstring(uint2 &style, OXTStringRef data);
extern Exec_stat OXTF_parsetextatts(Properties which, OXTStringRef data,
	                                   uint4 &flags, OXTStringRef &fname,
	                                   uint2 &height, uint2 &size, uint2 &style);
extern Exec_stat OXTF_unparsetextatts(Properties which,
                                     uint4 flags, OXTStringRef name,
	                                     uint2 height, uint2 size, uint2 style, OXTValueRef &r_result);

extern Exec_stat OXTF_parsetextstyle(OXTStringRef data, Font_textstyle &style);
extern void OXTF_changetextstyle(uint2& x_style_set, Font_textstyle p_style, bool p_new_state);
extern bool OXTF_istextstyleset(uint2 styleset, Font_textstyle style);

#endif
