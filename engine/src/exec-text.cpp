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
#include "objdefs.h"
#include "parsedef.h"
#include "oxtio.h"

#include "globals.h"
#include "dispatch.h"
#include "flst.h"
#include "uidc.h"
#include "util.h"
#include "font.h"
#include "osspec.h"

#include "exec.h"

////////////////////////////////////////////////////////////////////////////////

bool OXTTextBaseFontName(OXTStringRef p_font, OXTStringRef& r_base_name)
{
	uindex_t t_index;
	if (OXTStringFirstIndexOfChar(p_font, ',', 0, kOXTStringOptionCompareExact, t_index))
		return OXTStringCopySubstring(p_font, OXTRangeMake(0, t_index), r_base_name);
	else
		return OXTStringCopy(p_font, r_base_name);
}

////////////////////////////////////////////////////////////////////////////////

void OXTTextEvalFontNames(OXTExecContext& ctxt, OXTStringRef p_type, OXTStringRef& r_names)
{
	// OXT-Beyond: with the fonts that were installed since the last time
	OXTFontFollowSystem();

	OXTAutoListRef t_name_list;
    OXTAutoStringRef t_names;
	if (OXTdispatcher->getfontlist()->getfontnames(p_type, &t_name_list) &&
		OXTListCopyAsString(*t_name_list, &t_names))
    {
        // Prepend the special UI font names
        if (OXTStringFormat(r_names, "%@\n%@\n%@\n%@\n%@\n%@\n%@\n%@",
                           OXTN_font_default, OXTN_font_usertext, OXTN_font_menutext,
                           OXTN_font_content, OXTN_font_message, OXTN_font_tooltip,
                           OXTN_font_system, *t_names))
        {
            return;
        }
    }

	ctxt . Throw();
}

//////////

void OXTTextEvalFontLanguage(OXTExecContext& ctxt, OXTStringRef p_font, OXTNameRef& r_lang)
{
	OXTAutoStringRef t_fontname;
	if (!OXTTextBaseFontName(p_font, &t_fontname))
	{
		ctxt . Throw();
		return;
	}
	uint1 charset = OXTscreen->fontnametocharset(*t_fontname);
	r_lang = OXTU_charsettolanguage(charset);
	OXTValueRetain(r_lang);
}

//////////

void OXTTextEvalFontSizes(OXTExecContext& ctxt, OXTStringRef p_font, OXTStringRef& r_sizes)
{
	OXTAutoStringRef t_fontname;
	OXTAutoListRef t_size_list;
	if (OXTTextBaseFontName(p_font, &t_fontname) &&
		OXTdispatcher->getfontlist()->getfontsizes(*t_fontname, &t_size_list) &&
		OXTListCopyAsString(*t_size_list, r_sizes))
		return;

	ctxt . Throw();
}

//////////

void OXTTextEvalFontStyles(OXTExecContext& ctxt, OXTStringRef p_font, integer_t p_size, OXTStringRef& r_styles)
{
	OXTAutoStringRef t_fontname;
	OXTAutoListRef t_style_list;
	if (OXTTextBaseFontName(p_font, &t_fontname) &&
		OXTdispatcher->getfontlist()->getfontstyles(*t_fontname, p_size, &t_style_list) &&
		OXTListCopyAsString(*t_style_list, r_styles))
		return;

	ctxt . Throw();
}

// OXT-Beyond: fontStyles(fontName, fontSize, "faces"): the names of the
//   faces of the font's family, as the platform names them
void OXTTextEvalFontFaces(OXTExecContext& ctxt, OXTStringRef p_font, OXTStringRef& r_faces)
{
	OXTAutoStringRef t_fontname;
	OXTAutoListRef t_face_list;
	if (OXTTextBaseFontName(p_font, &t_fontname) &&
		OXTdispatcher->getfontlist()->getfontfaces(*t_fontname, &t_face_list) &&
		OXTListCopyAsString(*t_face_list, r_faces))
		return;

	ctxt . Throw();
}

////////////////////////////////////////////////////////////////////////////////

void OXTTextEvalMeasureText(OXTExecContext& ctxt, OXTObject *p_obj, OXTStringRef p_text, OXTStringRef p_mode, bool p_unicode, OXTStringRef& r_result)
{
    OXTRectangle t_bounds = p_obj -> measuretext(p_text, p_unicode);
    
    bool t_success;
    t_success = false;
    
    // AL-2014-10-27: [[ Bug 13809 ]] Can specify "width" to get width, as well as leaving parameter empty
    if (p_mode == nil || OXTStringIsEqualTo(p_mode, OXTSTR("width"), kOXTStringOptionCompareCaseless))
        t_success = OXTStringFormat(r_result, "%d", t_bounds . width);
    else if (OXTStringIsEqualTo(p_mode, OXTSTR("size"), kOXTStringOptionCompareCaseless))
        t_success = OXTStringFormat(r_result, "%d,%d", t_bounds . width, t_bounds . height);
    else if (OXTStringIsEqualTo(p_mode, OXTSTR("bounds"), kOXTStringOptionCompareCaseless))
        t_success = OXTStringFormat(r_result, "%d,%d,%d,%d", t_bounds . x, t_bounds . y, t_bounds . x + t_bounds . width, t_bounds . y + t_bounds . height);

    if (t_success)
        return;
    
    ctxt . Throw();
}

void OXTTextGetFontfilesInUse(OXTExecContext& ctxt, uindex_t& r_count, OXTStringRef*& r_list)
{
    if (!OXTFontListLoaded(r_count, r_list))
        ctxt . Throw();
}

void OXTTextExecStartUsingFont(OXTExecContext& ctxt, OXTStringRef p_path, bool p_is_globally)
{
    // MERG-2013-08-14: [[ DynamicFonts ]] Refactored to use OXTFontLoad
    OXTAutoStringRef t_resolved_path;
    if (!OXTS_resolvepath(p_path, &t_resolved_path))
    {
        ctxt . Throw();
        return;
    }
    if (!OXTFontLoad(*t_resolved_path , p_is_globally))
        ctxt . SetTheResultToStaticCString("can't load font file");
    else
        ctxt . SetTheResultToEmpty();
}
void OXTTextExecStopUsingFont(OXTExecContext& ctxt, OXTStringRef p_path)
{
    // MERG-2013-08-14: [[ DynamicFonts ]] Refactored to use OXTFontUnload
    OXTAutoStringRef t_resolved_path;
    if (!OXTS_resolvepath(p_path, &t_resolved_path))
    {
        ctxt . Throw();
        return;
    }
    if (!OXTFontUnload(*t_resolved_path))
        ctxt . SetTheResultToStaticCString("can't unload font file");
    else
        ctxt . SetTheResultToEmpty();
}

////////////////////////////////////////////////////////////////////////////////
