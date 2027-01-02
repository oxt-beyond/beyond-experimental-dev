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

#include "lnxprefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "parsedef.h"
#include "objdefs.h"


#include "font.h"
#include "util.h"
#include "oxtstring.h"

#include "lnxdc.h"
#include "lnxflst.h"
#include "packed.h"
#include "platform.h"

#include <glib.h>

// OXT-Beyond: in Pango since 1.18, after the headers in thirdparty/headers
//   (linked weakly, by linux.stubs, as the rest of Pango is)
extern "C" gboolean pango_font_face_is_synthesized(PangoFontFace *face);

////////////////////////////////////////////////////////////////////////////////

// IMPORTANT: Pango (like GTK) will call exit() on memory allocation failure.
//   For this reason we do not check return values, as any errors will terminate
//   the engine.
// TODO: We need to revise the situation periodically and implement
//   a fix should this become feasable

////////////////////////////////////////////////////////////////////////////////

extern "C" int initialise_weak_link_xft();
extern "C" int initialise_weak_link_pango();
extern "C" int initialise_weak_link_pangoxft();
extern "C" int initialise_weak_link_pangoft2();
extern "C" int initialise_weak_link_pangocairo();
extern "C" int initialise_weak_link_glib();
extern "C" int initialise_weak_link_gobject();

////////////////////////////////////////////////////////////////////////////////

OXTSystemFonts *OXTSystemFonts::open(void)
{
	OXTLinuxFonts *t_fonts;
	t_fonts = new (nothrow) OXTLinuxFonts;
	
	// MW-2013-12-19: [[ Bug 11559 ]] There are none if the libraries that they
	//   need cannot be loaded.
	if (t_fonts == nil || !t_fonts -> create())
	{
		delete t_fonts;
		return nil;
	}

	return t_fonts;
}

// OXT-Beyond: Pango has the names of fonts and of their faces as UTF-8,
//   whatever the system's encoding is, and in the user's own language where a
//   font has one in it: many Japanese, Chinese and Korean fonts do, and the
//   fontNames had nothing that one could read for them, nor was such a font
//   found by what it had.
static bool lnx_font_name(const char *p_name, OXTStringRef& r_name)
{
	return OXTStringCreateWithBytes((const byte_t *)p_name, p_name == nil ? 0 : strlen(p_name), kOXTStringEncodingUTF8, false, r_name);
}

static bool lnx_append_font_name(OXTListRef p_list, const char *p_name)
{
	OXTAutoStringRef t_name;
	return lnx_font_name(p_name, &t_name) && OXTListAppend(p_list, *t_name);
}

OXTLinuxFonts::~OXTLinuxFonts(void)
{
    // The font map object is owned by Pango so we don't release it
    
    if (m_layout != nil)
		g_object_unref(m_layout);
	if (m_pango != nil)
		g_object_unref(m_pango);
}

bool OXTLinuxFonts::create(void)
{
#ifdef _SERVER
	// Unlike on desktop, the server build does not require GLib to run so it
	// needs to be loaded here
	if (!initialise_weak_link_glib() ||
		!initialise_weak_link_gobject() ||
		!initialise_weak_link_pango() ||
		!initialise_weak_link_pangoft2() ||
		!initialise_weak_link_pangocairo())
		return false;
#else
	if (initialise_weak_link_pango() == 0 ||
        initialise_weak_link_pangocairo() == 0 ||
		initialise_weak_link_pangoft2() == 0)
		return false;
	
#endif
	
    // Note that we do not own this font map and should not release it
    m_font_map = pango_cairo_font_map_get_default();
	if (m_font_map == nil)
		return false;
	
    m_pango = pango_context_new();
	if (m_pango == nil)
		return false;
    
    pango_context_set_font_map(m_pango, m_font_map);

	m_layout = pango_layout_new(m_pango);
	if (m_layout == nil)
		return false;

	return true;
}

////////////////////////////////////////////////////////////////////////////////

void OXTLinuxFonts::make(OXTNameRef p_family, uint2 p_size, uint2 p_style, bool p_printer, OXTFontStruct& r_font)
{
    // If the font name identifies one of the special fonts, resolve it
    OXTAutoStringRef t_family_name;
    if (OXTNameIsEqualToCaseless(p_family, OXTN_font_usertext))
        OXTPlatformGetControlThemePropString(kOXTPlatformControlTypeInputField, kOXTPlatformControlPartNone, kOXTPlatformControlStateNormal, kOXTPlatformThemePropertyTextFont, &t_family_name);
    else if (OXTNameIsEqualToCaseless(p_family, OXTN_font_menutext))
        OXTPlatformGetControlThemePropString(kOXTPlatformControlTypeMenu, kOXTPlatformControlPartNone, kOXTPlatformControlStateNormal, kOXTPlatformThemePropertyTextFont, &t_family_name);
    else if (OXTNameIsEqualToCaseless(p_family, OXTN_font_content))
        OXTPlatformGetControlThemePropString(kOXTPlatformControlTypeInputField, kOXTPlatformControlPartNone, kOXTPlatformControlStateNormal, kOXTPlatformThemePropertyTextFont, &t_family_name);
    else if (OXTNameIsEqualToCaseless(p_family, OXTN_font_message))
        OXTPlatformGetControlThemePropString(kOXTPlatformControlTypeButton, kOXTPlatformControlPartNone, kOXTPlatformControlStateNormal, kOXTPlatformThemePropertyTextFont, &t_family_name);
    else if (OXTNameIsEqualToCaseless(p_family, OXTN_font_tooltip))
        OXTPlatformGetControlThemePropString(kOXTPlatformControlTypeLabel, kOXTPlatformControlPartNone, kOXTPlatformControlStateNormal, kOXTPlatformThemePropertyTextFont, &t_family_name);
    else if (OXTNameIsEqualToCaseless(p_family, OXTN_font_system))
        OXTPlatformGetControlThemePropString(kOXTPlatformControlTypeGeneric, kOXTPlatformControlPartNone, kOXTPlatformControlStateNormal, kOXTPlatformThemePropertyTextFont, &t_family_name);
    else if (!OXTFontNameWithoutEncoding(p_family, &t_family_name))
        t_family_name.Reset();

    // The special names above take their family from the GTK theme, which
    // has none to give when there is no screen (-ui, as the IDE compile
    // check runs the engine) or no GTK: OXTPlatformGetControlThemePropString
    // then fails and leaves t_family_name nil (or empty, for a theme font
    // without a family), and converting nil below crashes the engine. So
    // any stack whose textFont is "(System)" (the Quick Dictionary plugin)
    // killed a headless engine as soon as it was loaded. Fall back to the
    // default family, as OXTPlatformGetControlThemePropFont does when there
    // is no theme; fontconfig maps it to the system's sans-serif font.
    if (*t_family_name == nil || OXTStringIsEmpty(*t_family_name))
        t_family_name.Reset(OXTSTR(DEFAULT_TEXT_FONT));

    OXTAutoStringRefAsUTF8String t_font_family;
    // (Pango takes its own font for none)
    const char *t_font_family_name;
    t_font_family_name = t_font_family.Lock(*t_family_name) ? *t_font_family : nil;

	// OXT-Beyond: a name that is no family but a family and one of its
	//   faces, as fontNames("faces") lists it ("DejaVu Sans Bold Oblique",
	//   "Noto Sans Thin"), is that face, its weight, slant and width (asked
	//   for by neville, openxtalk.org p=27108). Before, Pango was handed the
	//   whole name as a family and fontconfig drew it in the default font. A
	//   name that is a family, or that no family and face make, is as before.
	PangoFontDescription *t_description;
	t_description = findface(t_font_family_name);
	if (t_description != nil)
	{
		pango_font_description_set_absolute_size(t_description, p_size * PANGO_SCALE);
		// A bold or italic textStyle is added to a face that is not
		// already as bold or as slanted
		if ((p_style & (FA_ITALIC | FA_OBLIQUE)) != 0 &&
			pango_font_description_get_style(t_description) == PANGO_STYLE_NORMAL)
			pango_font_description_set_style(t_description, PANGO_STYLE_ITALIC);
		if ((p_style & FA_WEIGHT) > 0x05 &&
			pango_font_description_get_weight(t_description) < PANGO_WEIGHT_BOLD)
			pango_font_description_set_weight(t_description, PANGO_WEIGHT_BOLD);
	}
	else
	{
		t_description = pango_font_description_new();
		pango_font_description_set_family(t_description, t_font_family_name);
		pango_font_description_set_absolute_size(t_description, p_size * PANGO_SCALE);
		if ((p_style & (FA_ITALIC | FA_OBLIQUE)) != 0)
			pango_font_description_set_style(t_description, PANGO_STYLE_ITALIC);
		if ((p_style & FA_WEIGHT) > 0x05)
			pango_font_description_set_weight(t_description, PANGO_WEIGHT_BOLD);
		if ((p_style & FA_EXPAND) > 0x50)
			pango_font_description_set_stretch(t_description, PANGO_STRETCH_EXPANDED);
		else if ((p_style & FA_EXPAND) < 0x50)
			pango_font_description_set_stretch(t_description, PANGO_STRETCH_CONDENSED);
	}
	r_font . fid = (OXTSysFontHandle)t_description;
	r_font . typeface = t_description;

	PangoFont *t_p_font;
	t_p_font = pango_context_load_font(m_pango, t_description);

	FT_Face t_face;
	t_face = pango_fc_font_lock_face((PangoFcFont*)t_p_font);

	// OXT-Beyond: a font of pictures, as those of emoji are, has them in one
	//   size, and what it says of its lines is for that size: for Noto Color
	//   Emoji they are 128 pixels high. A field whose textFont it is had lines
	//   as high as that, whatever its textSize, or its text above its top (with
	//   the fixedLineHeight). The pictures are drawn as large as the text is
	//   (libgraphics/src/lnxtext.cpp), so its lines are as high as that too.
	float t_scale;
	t_scale = 1.0f;
	if (FT_HAS_COLOR(t_face) && !FT_IS_SCALABLE(t_face) && t_face -> size -> metrics . y_ppem != 0)
		t_scale = float(p_size) / t_face -> size -> metrics . y_ppem;

    r_font . m_ascent = t_scale * t_face -> size -> metrics.ascender / 64.0f;
    r_font . m_descent = t_scale * t_face -> size -> metrics.descender / -64.0f; // Note: descender is negative in FT!
    r_font . m_leading = (t_scale * t_face -> size -> metrics.height / 64.0f) - r_font . m_ascent - r_font . m_descent;

    // Guess the x-height based on the strikethrough position
    PangoFontDescription* t_desc;
    PangoFontMetrics* t_metrics;
    int t_strikepos, t_strikewidth;
    t_desc = pango_font_describe(t_p_font);
    t_metrics = pango_context_get_metrics(m_pango, t_desc, NULL);
    t_strikepos = pango_font_metrics_get_strikethrough_position(t_metrics);
    t_strikewidth = pango_font_metrics_get_underline_thickness(t_metrics);
    pango_font_metrics_unref(t_metrics);
    pango_font_description_free(t_desc);
    r_font . m_xheight = 2 * (float(t_strikepos - t_strikewidth/2) / PANGO_SCALE);
    
	pango_fc_font_unlock_face((PangoFcFont*)t_p_font);

	g_object_unref(t_p_font);
}

void OXTLinuxFonts::unmake(OXTFontStruct& p_font)
{
	pango_font_description_free((PangoFontDescription *)p_font . fid);
}

// OXT-Beyond: font faces by name (neville, openxtalk.org p=27108; LiveCode
//   bugs 21804 and 10650). fontNames("faces") lists every family and, after
//   it, each face of the family that is not its regular one, as the family
//   name, a space and the face name ("DejaVu Sans Bold Oblique"); a textFont
//   of such a name draws in that face (getfont, findface).

// glib is weak-linked (linux.stubs binds only the calls it lists), so the
// names are compared here rather than by g_ascii_strcasecmp: ASCII case
// only, as Pango's own family lookup does.
static bool lnx_names_equal_caseless(const char *p_left, const char *p_right)
{
	for (;; p_left++, p_right++)
	{
		char l = *p_left, r = *p_right;
		if (l >= 'A' && l <= 'Z') l += 'a' - 'A';
		if (r >= 'A' && r <= 'Z') r += 'a' - 'A';
		if (l != r)
			return false;
		if (l == '\0')
			return true;
	}
}

// The face names a family's plain face goes by: a family lists it by the
// family name alone.
static bool lnx_face_is_regular(const char *p_face)
{
	static const char *s_regular[] = { "Regular", "Normal", "Book", "Roman", "Plain" };
	for (uindex_t i = 0; i < sizeof(s_regular) / sizeof(s_regular[0]); i++)
		if (lnx_names_equal_caseless(p_face, s_regular[i]))
			return true;
	return false;
}

PangoFontFamily *OXTLinuxFonts::findfamily(const char *p_name, PangoFontFamily **p_families, int p_count)
{
	for(int i = 0; i < p_count; i++)
		if (lnx_names_equal_caseless(p_name, pango_font_family_get_name(p_families[i])))
			return p_families[i];
	return nil;
}

// The face a name made of a family and one of its faces names, as a new
// description with no size (the caller frees it); nil for a name that is a
// family, or that no family and face make. The longest family the name
// begins with is tried first ("Noto Sans Mono Bold" is Noto Sans Mono's Bold,
// not a face "Mono Bold" of Noto Sans).
PangoFontDescription *OXTLinuxFonts::findface(const char *p_name)
{
	if (p_name == nil || *p_name == '\0')
		return nil;

	PangoFontFamily **t_families;
	int t_family_count;
	pango_context_list_families(m_pango, &t_families, &t_family_count);

	PangoFontDescription *t_description = nil;
	if (findfamily(p_name, t_families, t_family_count) == nil)
	{
		size_t t_length = strlen(p_name);
		OXTAutoMallocPointer<char> t_family;
		t_family = strdup(p_name);
		for (size_t t_space = t_length; t_family && t_description == nil && t_space > 0; t_space--)
		{
			if (p_name[t_space - 1] != ' ' || t_space >= t_length)
				continue;
			(*t_family)[t_space - 1] = '\0';
			const char *t_face_name = p_name + t_space;
			PangoFontFamily *t_match = findfamily(*t_family, t_families, t_family_count);
			(*t_family)[t_space - 1] = ' ';
			if (t_match == nil)
				continue;

			PangoFontFace **t_faces;
			int t_face_count;
			pango_font_family_list_faces(t_match, &t_faces, &t_face_count);
			for (int j = 0; t_description == nil && j < t_face_count; j++)
				if (!pango_font_face_is_synthesized(t_faces[j]) &&
					lnx_names_equal_caseless(t_face_name, pango_font_face_get_face_name(t_faces[j])))
					t_description = pango_font_face_describe(t_faces[j]);
			g_free(t_faces);
		}
	}

	g_free(t_families);
	return t_description;
}

static compare_t lnx_compare_names(const OXTValueRef *p_left, const OXTValueRef *p_right)
{
	return OXTStringCompareTo((OXTStringRef)*p_left, (OXTStringRef)*p_right, kOXTStringOptionCompareCaseless);
}

// Every family and the faces fontNames("faces") adds, sorted with no name
// twice.
static bool lnx_get_face_names(PangoContext *p_pango, OXTListRef& r_names)
{
	OXTAutoProperListRef t_names;
	if (!OXTProperListCreateMutable(&t_names))
		return false;

	bool t_success = true;
	PangoFontFamily **t_families;
	int t_family_count;
	pango_context_list_families(p_pango, &t_families, &t_family_count);
	for (int i = 0; t_success && i < t_family_count; i++)
	{
		const char *t_family = pango_font_family_get_name(t_families[i]);
		OXTAutoStringRef t_family_string;
		t_success = lnx_font_name(t_family, &t_family_string) &&
			OXTProperListPushElementOntoBack(*t_names, *t_family_string);

		PangoFontFace **t_faces;
		int t_face_count;
		pango_font_family_list_faces(t_families[i], &t_faces, &t_face_count);
		for (int j = 0; t_success && j < t_face_count; j++)
		{
			const char *t_face = pango_font_face_get_face_name(t_faces[j]);
			if (t_face == nil || pango_font_face_is_synthesized(t_faces[j]) || lnx_face_is_regular(t_face))
				continue;
			OXTAutoStringRef t_face_string, t_name;
			t_success = lnx_font_name(t_face, &t_face_string) &&
				OXTStringFormat(&t_name, "%@ %@", *t_family_string, *t_face_string) &&
				OXTProperListPushElementOntoBack(*t_names, *t_name);
		}
		g_free(t_faces);
	}
	g_free(t_families);

	if (t_success)
		t_success = OXTProperListSort(*t_names, false, lnx_compare_names);

	OXTAutoListRef t_list;
	if (t_success)
		t_success = OXTListCreateMutable('\n', &t_list);

	OXTStringRef t_last = nil;
	uintptr_t t_index = 0;
	OXTValueRef t_element;
	while (t_success && OXTProperListIterate(*t_names, t_index, t_element))
	{
		if (t_last != nil && OXTStringIsEqualTo(t_last, (OXTStringRef)t_element, kOXTStringOptionCompareCaseless))
			continue;
		t_success = OXTListAppend(*t_list, t_element);
		t_last = (OXTStringRef)t_element;
	}

	if (t_success)
		t_success = OXTListCopy(*t_list, r_names);
	return t_success;
}

bool OXTLinuxFonts::listfaces(OXTStringRef p_name, OXTListRef& r_faces)
{
	OXTAutoListRef t_list;
	if (!OXTListCreateMutable('\n', &t_list))
		return false;

	OXTAutoStringRefAsUTF8String t_name;
	if (!t_name.Lock(p_name))
		return false;

	bool t_success = true;
	PangoFontFamily **t_families;
	int t_family_count;
	pango_context_list_families(m_pango, &t_families, &t_family_count);

	// A family's faces; for the name of one face, its family's
	PangoFontFamily *t_family;
	t_family = findfamily(*t_name, t_families, t_family_count);
	if (t_family == nil)
	{
		PangoFontDescription *t_description = findface(*t_name);
		if (t_description != nil)
		{
			t_family = findfamily(pango_font_description_get_family(t_description), t_families, t_family_count);
			pango_font_description_free(t_description);
		}
	}

	if (t_family != nil)
	{
		PangoFontFace **t_faces;
		int t_face_count;
		pango_font_family_list_faces(t_family, &t_faces, &t_face_count);
		for (int j = 0; t_success && j < t_face_count; j++)
			if (!pango_font_face_is_synthesized(t_faces[j]))
				t_success = lnx_append_font_name(*t_list, pango_font_face_get_face_name(t_faces[j]));
		g_free(t_faces);
	}
	g_free(t_families);

	if (t_success)
		t_success = OXTListCopy(*t_list, r_faces);
	return t_success;
}

bool OXTLinuxFonts::listnames(OXTStringRef p_type, OXTListRef& r_names)
{
	// OXT-Beyond: fontNames("faces"); any other type is as it was
	if (OXTStringIsEqualToCString(p_type, "faces", kOXTCompareCaseless))
		return lnx_get_face_names(m_pango, r_names);

	OXTAutoListRef t_list;
	if (!OXTListCreateMutable('\n', &t_list))
		return true;

	bool t_success = true;

	PangoFontFamily **t_families;
	int t_family_count;
	pango_context_list_families(m_pango, &t_families, &t_family_count);
	for(int i = 0; t_success && i < t_family_count; i++)
		t_success = lnx_append_font_name(*t_list, pango_font_family_get_name(t_families[i]));

	g_free(t_families);

	if (t_success)
		t_success = OXTListCopy(*t_list, r_names);
	return t_success;
}

bool OXTLinuxFonts::listsizes(OXTStringRef p_name, OXTListRef& r_sizes)
{
	OXTAutoListRef t_list;
	if (!OXTListCreateMutable('\n', &t_list))
		return false;

	OXTAutoStringRefAsUTF8String t_name;
	if (!t_name.Lock(p_name))
		return false;

	bool t_success = true;

	PangoFontFamily **t_families;
	int t_family_count;
	pango_context_list_families(m_pango, &t_families, &t_family_count);
	for(int i = 0; t_success && i < t_family_count; i++)
		if (lnx_names_equal_caseless(*t_name, pango_font_family_get_name(t_families[i])))
		{
			PangoFontFace **t_faces;
			int t_face_count;
			pango_font_family_list_faces(t_families[i], &t_faces, &t_face_count);
			if (t_face_count > 0)
			{
				int *t_sizes;
				int t_size_count;
				pango_font_face_list_sizes(t_faces[0], &t_sizes, &t_size_count);
				if (t_sizes == nil)
					t_success = OXTListAppendInteger(*t_list, 0);
				else
				{
					for(int i = 0; t_success && i < t_size_count; i++)
						t_success = OXTListAppendInteger(*t_list, t_sizes[i] / PANGO_SCALE);
					g_free(t_sizes);
				}
				g_free(t_faces);
			}
			break;
		}
	g_free(t_families);

	if (t_success)
		t_success = OXTListCopy(*t_list, r_sizes);
	return t_success;
}

bool OXTLinuxFonts::liststyles(OXTStringRef p_name, uint2 p_size, OXTListRef& r_styles)
{
	OXTAutoListRef t_list;
	if (!OXTListCreateMutable('\n', &t_list))
		return false;

	OXTAutoStringRefAsUTF8String t_name;
	if (!t_name.Lock(p_name))
		return false;

	bool t_success = true;
	PangoFontFamily **t_families;
	int t_family_count;
	pango_context_list_families(m_pango, &t_families, &t_family_count);
	for(int i = 0; t_success && i < t_family_count; i++)
		if (lnx_names_equal_caseless(*t_name, pango_font_family_get_name(t_families[i])))
		{
			PangoFontFace **t_faces;
			int t_face_count;
			pango_font_family_list_faces(t_families[i], &t_faces, &t_face_count);
			for(int i = 0; t_success && i < t_face_count; i++)
				t_success = lnx_append_font_name(*t_list, pango_font_face_get_face_name(t_faces[i]));
			g_free(t_faces);
		}

	g_free(t_families);
	if (t_success)
		t_success = OXTListCopy(*t_list, r_styles);
	return t_success;
}

////////////////////////////////////////////////////////////////////////////////
