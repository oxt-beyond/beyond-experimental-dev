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
#include "mcstring.h"

#include "lnxdc.h"
#include "lnxflst.h"
#include "packed.h"
#include "platform.h"

#include <pango/pangoft2.h>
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

class MCNewFontlist: public MCFontlist
{
public:
	MCNewFontlist();
	virtual ~MCNewFontlist();

	virtual bool create(void);
	virtual void destroy(void);

	virtual MCFontStruct *getfont(MCNameRef fname, uint2 &size, uint2 style, Boolean printer);
	virtual bool getfontnames(MCStringRef p_type, MCListRef& r_names);
	virtual bool getfontsizes(MCStringRef p_fname, MCListRef& r_sizes);
	virtual bool getfontstyles(MCStringRef p_fname, uint2 fsize, MCListRef& r_styles);
	virtual bool getfontfaces(MCStringRef p_fname, MCListRef& r_faces);
	virtual bool getfontstructinfo(MCNameRef& r_name, uint2 &r_size, uint2 &r_style, Boolean &r_printer, MCFontStruct *p_font);
	virtual void getfontreqs(MCFontStruct *f, MCNameRef& r_name, uint2& r_size, uint2& r_style);

	virtual int4 ctxt_textwidth(MCFontStruct *f, const char *s, uint2 l, bool p_unicode_override);
	virtual bool ctxt_layouttext(const unichar_t *chars, uint32_t char_count, MCFontStruct *font, MCTextLayoutCallback callback, void *context);
	
private:
	PangoFontFamily *findfamily(const char *p_name, PangoFontFamily **p_families, int p_count);
	PangoFontDescription *findface(const char *p_name);

	MCNewFontStruct *m_fonts;

	PangoContext *m_pango;
	PangoLayout *m_layout;
	PangoFontMap *m_font_map;
};

////////////////////////////////////////////////////////////////////////////////

MCNewFontlist::MCNewFontlist()
{
	m_font_map = nil;
	m_pango = nil;
	m_layout = nil;
	m_fonts = nil;
}

MCNewFontlist::~MCNewFontlist()
{
    // The font map object is owned by Pango so we don't release it
    
    if (m_layout != nil)
		g_object_unref(m_layout);
	if (m_pango != nil)
		g_object_unref(m_pango);

	while (m_fonts)
    {
		MCNewFontStruct* t_font = m_fonts;
        m_fonts = t_font -> next;
        MCValueRelease(t_font -> family);
		pango_font_description_free(t_font -> description);
		delete t_font;
	}
}

bool MCNewFontlist::create(void)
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

void MCNewFontlist::destroy(void)
{
	delete this;
}

////////////////////////////////////////////////////////////////////////////////

MCFontStruct *MCNewFontlist::getfont(MCNameRef p_family, uint2& p_size, uint2 p_style, Boolean p_printer)
{
	MCNewFontStruct *t_font;
	for(t_font = m_fonts; t_font != nil; t_font = t_font -> next)
		if (MCNameIsEqualToCaseless(p_family, t_font -> family) && p_size == t_font -> size && p_style == t_font -> style)
			return t_font;

	t_font = new (nothrow) MCNewFontStruct;
	t_font -> family = MCValueRetain(p_family);
	t_font -> size = p_size;
	t_font -> style = p_style;
	t_font -> next = m_fonts;
	m_fonts = t_font;

    // If the font name identifies one of the special fonts, resolve it
    MCAutoStringRef t_family_name;
    if (MCNameIsEqualToCaseless(p_family, MCN_font_usertext))
        MCPlatformGetControlThemePropString(kMCPlatformControlTypeInputField, kMCPlatformControlPartNone, kMCPlatformControlStateNormal, kMCPlatformThemePropertyTextFont, &t_family_name);
    else if (MCNameIsEqualToCaseless(p_family, MCN_font_menutext))
        MCPlatformGetControlThemePropString(kMCPlatformControlTypeMenu, kMCPlatformControlPartNone, kMCPlatformControlStateNormal, kMCPlatformThemePropertyTextFont, &t_family_name);
    else if (MCNameIsEqualToCaseless(p_family, MCN_font_content))
        MCPlatformGetControlThemePropString(kMCPlatformControlTypeInputField, kMCPlatformControlPartNone, kMCPlatformControlStateNormal, kMCPlatformThemePropertyTextFont, &t_family_name);
    else if (MCNameIsEqualToCaseless(p_family, MCN_font_message))
        MCPlatformGetControlThemePropString(kMCPlatformControlTypeButton, kMCPlatformControlPartNone, kMCPlatformControlStateNormal, kMCPlatformThemePropertyTextFont, &t_family_name);
    else if (MCNameIsEqualToCaseless(p_family, MCN_font_tooltip))
        MCPlatformGetControlThemePropString(kMCPlatformControlTypeLabel, kMCPlatformControlPartNone, kMCPlatformControlStateNormal, kMCPlatformThemePropertyTextFont, &t_family_name);
    else if (MCNameIsEqualToCaseless(p_family, MCN_font_system))
        MCPlatformGetControlThemePropString(kMCPlatformControlTypeGeneric, kMCPlatformControlPartNone, kMCPlatformControlStateNormal, kMCPlatformThemePropertyTextFont, &t_family_name);
    else
    {
        uindex_t t_offset;
        MCStringRef t_family_string = MCNameGetString(p_family);
        if (MCStringFirstIndexOfChar(t_family_string, ',', 0, kMCStringOptionCompareExact, t_offset))
        {
            MCStringCopySubstring(t_family_string, MCRangeMake(0, t_offset), &t_family_name);
        }
        else
        {
            t_family_name = t_family_string;
        }
    }

    // The special names above take their family from the GTK theme, which
    // has none to give when there is no screen (-ui, as the IDE compile
    // check runs the engine) or no GTK: MCPlatformGetControlThemePropString
    // then fails and leaves t_family_name nil (or empty, for a theme font
    // without a family), and converting nil below crashes the engine. So
    // any stack whose textFont is "(System)" (the Quick Dictionary plugin)
    // killed a headless engine as soon as it was loaded. Fall back to the
    // default family, as MCPlatformGetControlThemePropFont does when there
    // is no theme; fontconfig maps it to the system's sans-serif font.
    if (*t_family_name == nil || MCStringIsEmpty(*t_family_name))
        t_family_name.Reset(MCSTR(DEFAULT_TEXT_FONT));

    MCAutoStringRefAsSysString t_font_family;
    /* UNCHECKED */ t_font_family.Lock(*t_family_name);

	// OXT-Beyond: a name that is no family but a family and one of its
	//   faces, as fontNames("faces") lists it ("DejaVu Sans Bold Oblique",
	//   "Noto Sans Thin"), is that face, its weight, slant and width (asked
	//   for by neville, openxtalk.org p=27108). Before, Pango was handed the
	//   whole name as a family and fontconfig drew it in the default font. A
	//   name that is a family, or that no family and face make, is as before.
	PangoFontDescription *t_face_description;
	t_face_description = findface(*t_font_family);
	if (t_face_description != nil)
	{
		t_font -> description = t_face_description;
		pango_font_description_set_absolute_size(t_font -> description, p_size * PANGO_SCALE);
		// A bold or italic textStyle is added to a face that is not
		// already as bold or as slanted
		if ((p_style & (FA_ITALIC | FA_OBLIQUE)) != 0 &&
			pango_font_description_get_style(t_font -> description) == PANGO_STYLE_NORMAL)
			pango_font_description_set_style(t_font -> description, PANGO_STYLE_ITALIC);
		if ((p_style & FA_WEIGHT) > 0x05 &&
			pango_font_description_get_weight(t_font -> description) < PANGO_WEIGHT_BOLD)
			pango_font_description_set_weight(t_font -> description, PANGO_WEIGHT_BOLD);
	}
	else
	{
	t_font -> description = pango_font_description_new();
    pango_font_description_set_family(t_font -> description, *t_font_family);
	pango_font_description_set_absolute_size(t_font -> description, p_size * PANGO_SCALE);
	if ((p_style & (FA_ITALIC | FA_OBLIQUE)) != 0)
		pango_font_description_set_style(t_font -> description, PANGO_STYLE_ITALIC);
	if ((p_style & FA_WEIGHT) > 0x05)
		pango_font_description_set_weight(t_font -> description, PANGO_WEIGHT_BOLD);
	if ((p_style & FA_EXPAND) > 0x50)
		pango_font_description_set_stretch(t_font -> description, PANGO_STRETCH_EXPANDED);
	else if ((p_style & FA_EXPAND) < 0x50)
		pango_font_description_set_stretch(t_font -> description, PANGO_STRETCH_CONDENSED);
	}

	PangoFont *t_p_font;
	t_p_font = pango_context_load_font(m_pango, t_font -> description);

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

    t_font -> m_ascent = t_scale * t_face -> size -> metrics.ascender / 64.0f;
    t_font -> m_descent = t_scale * t_face -> size -> metrics.descender / -64.0f; // Note: descender is negative in FT!
    t_font -> m_leading = (t_scale * t_face -> size -> metrics.height / 64.0f) - t_font -> m_ascent - t_font -> m_descent;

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
    t_font -> m_xheight = 2 * (float(t_strikepos - t_strikewidth/2) / PANGO_SCALE);
    
	pango_fc_font_unlock_face((PangoFcFont*)t_p_font);

	g_object_unref(t_p_font);

	return t_font;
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

PangoFontFamily *MCNewFontlist::findfamily(const char *p_name, PangoFontFamily **p_families, int p_count)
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
PangoFontDescription *MCNewFontlist::findface(const char *p_name)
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
		char *t_family = strdup(p_name);
		for (size_t t_space = t_length; t_family != nil && t_description == nil && t_space > 0; t_space--)
		{
			if (p_name[t_space - 1] != ' ' || t_space >= t_length)
				continue;
			t_family[t_space - 1] = '\0';
			const char *t_face_name = p_name + t_space;
			PangoFontFamily *t_match = findfamily(t_family, t_families, t_family_count);
			t_family[t_space - 1] = ' ';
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
		free(t_family);
	}

	g_free(t_families);
	return t_description;
}

static compare_t lnx_compare_names(const MCValueRef *p_left, const MCValueRef *p_right)
{
	return MCStringCompareTo((MCStringRef)*p_left, (MCStringRef)*p_right, kMCStringOptionCompareCaseless);
}

// Every family and the faces fontNames("faces") adds, sorted with no name
// twice.
static bool lnx_get_face_names(PangoContext *p_pango, MCListRef& r_names)
{
	MCAutoProperListRef t_names;
	if (!MCProperListCreateMutable(&t_names))
		return false;

	bool t_success = true;
	PangoFontFamily **t_families;
	int t_family_count;
	pango_context_list_families(p_pango, &t_families, &t_family_count);
	for (int i = 0; t_success && i < t_family_count; i++)
	{
		const char *t_family = pango_font_family_get_name(t_families[i]);
		MCAutoStringRef t_family_string;
		t_success = MCStringCreateWithSysString(t_family, &t_family_string) &&
			MCProperListPushElementOntoBack(*t_names, *t_family_string);

		PangoFontFace **t_faces;
		int t_face_count;
		pango_font_family_list_faces(t_families[i], &t_faces, &t_face_count);
		for (int j = 0; t_success && j < t_face_count; j++)
		{
			const char *t_face = pango_font_face_get_face_name(t_faces[j]);
			if (t_face == nil || pango_font_face_is_synthesized(t_faces[j]) || lnx_face_is_regular(t_face))
				continue;
			MCAutoStringRef t_face_string, t_name;
			t_success = MCStringCreateWithSysString(t_face, &t_face_string) &&
				MCStringFormat(&t_name, "%@ %@", *t_family_string, *t_face_string) &&
				MCProperListPushElementOntoBack(*t_names, *t_name);
		}
		g_free(t_faces);
	}
	g_free(t_families);

	if (t_success)
		t_success = MCProperListSort(*t_names, false, lnx_compare_names);

	MCAutoListRef t_list;
	if (t_success)
		t_success = MCListCreateMutable('\n', &t_list);

	MCStringRef t_last = nil;
	uintptr_t t_index = 0;
	MCValueRef t_element;
	while (t_success && MCProperListIterate(*t_names, t_index, t_element))
	{
		if (t_last != nil && MCStringIsEqualTo(t_last, (MCStringRef)t_element, kMCStringOptionCompareCaseless))
			continue;
		t_success = MCListAppend(*t_list, t_element);
		t_last = (MCStringRef)t_element;
	}

	if (t_success)
		t_success = MCListCopy(*t_list, r_names);
	return t_success;
}

bool MCNewFontlist::getfontfaces(MCStringRef p_fname, MCListRef& r_faces)
{
	MCAutoListRef t_list;
	if (!MCListCreateMutable('\n', &t_list))
		return false;

	MCAutoStringRefAsSysString t_name;
	if (!t_name.Lock(p_fname))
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
			{
				MCAutoStringRef t_face;
				t_success = MCStringCreateWithSysString(pango_font_face_get_face_name(t_faces[j]), &t_face) &&
					MCListAppend(*t_list, *t_face);
			}
		g_free(t_faces);
	}
	g_free(t_families);

	if (t_success)
		t_success = MCListCopy(*t_list, r_faces);
	return t_success;
}

bool MCNewFontlist::getfontnames(MCStringRef p_type, MCListRef& r_names)
{
	// OXT-Beyond: fontNames("faces"); any other type is as it was
	if (MCStringIsEqualToCString(p_type, "faces", kMCCompareCaseless))
		return lnx_get_face_names(m_pango, r_names);

	MCAutoListRef t_list;
	if (!MCListCreateMutable('\n', &t_list))
		return true;

	bool t_success = true;

	PangoFontFamily **t_families;
	int t_family_count;
	pango_context_list_families(m_pango, &t_families, &t_family_count);
	for(int i = 0; t_success && i < t_family_count; i++)
		t_success = MCListAppendCString(*t_list, pango_font_family_get_name(t_families[i]));

	g_free(t_families);

	if (t_success)
		t_success = MCListCopy(*t_list, r_names);
	return t_success;
}

bool MCNewFontlist::getfontsizes(MCStringRef p_fname, MCListRef& r_sizes)
{
	MCAutoListRef t_list;
	if (!MCListCreateMutable('\n', &t_list))
		return false;

	bool t_success = true;

	PangoFontFamily **t_families;
	int t_family_count;
	pango_context_list_families(m_pango, &t_families, &t_family_count);
	for(int i = 0; t_success && i < t_family_count; i++)
		if (MCStringIsEqualToCString(p_fname, pango_font_family_get_name(t_families[i]), kMCCompareCaseless))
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
					t_success = MCListAppendInteger(*t_list, 0);
				else
				{
					for(int i = 0; t_success && i < t_size_count; i++)
						t_success = MCListAppendInteger(*t_list, t_sizes[i] / PANGO_SCALE);
					g_free(t_sizes);
				}
				g_free(t_faces);
			}
			break;
		}
	g_free(t_families);

	if (t_success)
		t_success = MCListCopy(*t_list, r_sizes);
	return t_success;
}

bool MCNewFontlist::getfontstyles(MCStringRef p_fname, uint2 fsize, MCListRef& r_styles)
{
	MCAutoListRef t_list;
	if (!MCListCreateMutable('\n', &t_list))
		return false;
	bool t_success = true;
	PangoFontFamily **t_families;
	int t_family_count;
	pango_context_list_families(m_pango, &t_families, &t_family_count);
	for(int i = 0; t_success && i < t_family_count; i++)
		if (MCStringIsEqualToCString(p_fname, pango_font_family_get_name(t_families[i]), kMCCompareCaseless))
		{
			PangoFontFace **t_faces;
			int t_face_count;
			pango_font_family_list_faces(t_families[i], &t_faces, &t_face_count);
			for(int i = 0; t_success && i < t_face_count; i++)
				t_success = MCListAppendCString(*t_list, pango_font_face_get_face_name(t_faces[i]));
			g_free(t_faces);
		}

	g_free(t_families);
	if (t_success)
		t_success = MCListCopy(*t_list, r_styles);
	return t_success;
}

bool MCNewFontlist::getfontstructinfo(MCNameRef &r_name, uint2 &r_size, uint2 &r_style, Boolean &r_printer, MCFontStruct *p_font)
{
	MCNewFontStruct *t_font;
	t_font = static_cast<MCNewFontStruct *>(p_font);
	r_name = t_font -> family;
	r_size = t_font -> size;
	r_style = t_font -> style;
	r_printer = False;
	return true;
}

void MCNewFontlist::getfontreqs(MCFontStruct *p_font, MCNameRef& r_name, uint2& r_size, uint2& r_style)
{
	MCNewFontStruct *t_font;
	t_font = static_cast<MCNewFontStruct *>(p_font);
	r_name = t_font -> family;
	r_size = t_font -> size;
	r_style = t_font -> style;
}

int4 MCNewFontlist::ctxt_textwidth(MCFontStruct *f, const char *s, uint2 l, bool p_unicode_override)
{
	bool t_is_unicode;
	t_is_unicode = p_unicode_override;

	char *t_utf8;
	if (t_is_unicode)
	{
		if (!MCCStringFromUnicodeSubstring((const unichar_t *)s, l / 2, t_utf8))
			return 0;
	}
	else
	{
		if (!MCCStringFromNativeSubstring(s, l, t_utf8))
			return 0;
	}
	pango_layout_set_text(m_layout, t_utf8, -1);
	MCCStringFree(t_utf8);

	pango_layout_set_font_description(m_layout, static_cast<MCNewFontStruct *>(f) -> description);

	// We want the logical size for textwidth.
	PangoRectangle t_logical;
	pango_layout_get_pixel_extents(m_layout, nil, &t_logical);

	return t_logical . width;
}

// OXT-Beyond: the characters of a run of Pango's as UTF-16, and for each of its
// bytes which of them it belongs to. Each array has room for as many as there are
// bytes; the number of characters is returned.
//
// Pango's text is not always the one that it was given. Half of a surrogate pair is
// no character: Pango has a byte of 0xff for each of the three that it was given for
// one, and shows U+FFFD for each, so that is what each is here. They were left out of
// the characters, but the clusters counted them, and were written past the end of
// their array.
static uint32_t MCLinuxMapCharactersOfRun(const uint8_t *p_bytes, uint32_t p_byte_count, unichar_t *r_chars, uint32_t *r_char_map)
{
	uint32_t t_char_count;
	t_char_count = 0;
	for(uint32_t i = 0; i < p_byte_count;)
	{
		// The first byte says how many there are
		uint32_t t_length;
		t_length = p_bytes[i] < 0xc0 || p_bytes[i] >= 0xf8 ? 1 : p_bytes[i] < 0xe0 ? 2 : p_bytes[i] < 0xf0 ? 3 : 4;
		if (t_length > p_byte_count - i)
			t_length = 1;

		uint32_t t_codepoint;
		if (t_length > 1)
			t_codepoint = p_bytes[i] & (0x7f >> t_length);
		else
			t_codepoint = p_bytes[i] < 0x80 ? p_bytes[i] : 0xfffd;

		r_char_map[i] = t_char_count;
		for(uint32_t j = 1; j < t_length; j++)
		{
			t_codepoint = t_codepoint << 6 | (p_bytes[i + j] & 0x3f);
			r_char_map[i + j] = t_char_count;
		}
		i += t_length;

		if (t_codepoint < 0x10000)
			r_chars[t_char_count++] = (unichar_t)t_codepoint;
		else
		{
			r_chars[t_char_count++] = (unichar_t)(0xd800 + ((t_codepoint - 0x10000) >> 10));
			r_chars[t_char_count++] = (unichar_t)(0xdc00 + ((t_codepoint - 0x10000) & 0x3ff));
		}
	}
	return t_char_count;
}

bool MCNewFontlist::ctxt_layouttext(const unichar_t *p_chars, uint32_t p_char_count, MCFontStruct *p_font, MCTextLayoutCallback p_callback, void *p_context)
{
	char *t_utf8;
	if (!MCCStringFromUnicodeSubstring(p_chars, p_char_count, t_utf8))
		return false;
	
	pango_layout_set_text(m_layout, t_utf8, -1);
	MCCStringFree(t_utf8);

	pango_layout_set_font_description(m_layout, static_cast<MCNewFontStruct *>(p_font) -> description);

	PangoLayoutIter *t_iter;
	t_iter = pango_layout_get_iter(m_layout);

	bool t_success;
	double t_running_x;
	t_running_x = 0.0;
	t_success = true;
	while(t_success)
	{
		PangoLayoutRun *t_run;
		t_run = pango_layout_iter_get_run(t_iter);
		if (t_run == nil)
			break;

		MCTextLayoutGlyph *t_glyphs = nullptr;
		if (!MCMemoryNewArray(t_run -> glyphs -> num_glyphs, t_glyphs))
			t_success = false;
        
		PangoFcFont *t_font;
		t_font = PANGO_FC_FONT(t_run -> item -> analysis . font);
		if (t_success)
			for(int i = 0; i < t_run -> glyphs -> num_glyphs; i++)
			{
				t_glyphs[i] . index = t_run -> glyphs -> glyphs[i] . glyph;
				t_glyphs[i] . x = t_running_x + (double)t_run -> glyphs -> glyphs[i] . geometry . x_offset / PANGO_SCALE;
				t_glyphs[i] . y = (double)t_run -> glyphs -> glyphs[i] . geometry . y_offset / PANGO_SCALE;
				t_running_x += (double)t_run -> glyphs -> glyphs[i] . geometry . width / PANGO_SCALE;
			}
        
		// We must now compute the cluster information. Pango gives this to us
		// as an array of byte offsets into the UTF-8 string for each glyph.
		// So first, we create a map from UTF-8 byte to UTF-16 char, then use this
		// to build the cluster array.
		uint32_t *t_char_map;
		uint16_t *t_clusters;
		unichar_t *t_chars;
		t_char_map = nil;
		t_clusters = nil;
		t_chars = nil;
		if (t_success)
			t_success =
				MCMemoryNewArray(t_run -> item -> length, t_char_map) &&
				MCMemoryNewArray(t_run -> item -> length, t_clusters) &&
				MCMemoryNewArray(t_run -> item -> length, t_chars);
		
		if (t_success)
		{
			uint32_t t_char_count;
			t_char_count = MCLinuxMapCharactersOfRun((const uint8_t *)pango_layout_get_text(m_layout) + t_run -> item -> offset,
													 t_run -> item -> length, t_chars, t_char_map);
			
			// Now we have the byte -> char mapping we can compute the clusters.
			for(uint32_t i = 0; i < t_char_count; i++)
				t_clusters[i] = 65535;
			for(int i = 0; i < t_run -> glyphs -> num_glyphs; i++)
			{
				uint32_t t_byte_offset;
				t_byte_offset = t_run -> glyphs -> log_clusters[i];
				t_clusters[t_char_map[t_byte_offset]] = MCMin(t_clusters[t_char_map[t_byte_offset]], i);
			}
			for(uint32_t i = 1; i < t_char_count; i++)
				if (t_clusters[i] == 65535)
					t_clusters[i] = t_clusters[i - 1];

			// Now emit the span
			MCTextLayoutSpan t_span;
			t_span . chars = t_chars;
			t_span . clusters = t_clusters;
			t_span . char_count = t_char_count;
			t_span . glyphs = t_glyphs;
			t_span . glyph_count = t_run -> glyphs -> num_glyphs;
			t_span . font = t_font;
			p_callback(p_context, &t_span);
		}

		MCMemoryDeleteArray(t_char_map);
		MCMemoryDeleteArray(t_clusters);
		MCMemoryDeleteArray(t_chars);
		MCMemoryDeleteArray(t_glyphs);

        if (t_success)
        {
            if (!pango_layout_iter_next_run(t_iter))
                break;
        }
	}
	
	pango_layout_iter_free(t_iter);

	return t_success;
}

////////////////////////////////////////////////////////////////////////////////

// MW-2013-12-19: [[ Bug 11559 ]] This is used if the necessary font libs
//   cannot be loaded.
class MCDummyFontlist: public MCFontlist
{
public:
	MCDummyFontlist() {}
	~MCDummyFontlist() {}
	
	virtual bool create(void) { return true; }
	virtual void destroy(void) {}
	
    virtual MCFontStruct *getfont(MCNameRef fname, uint2 &size, uint2 style, Boolean printer) { return nil; }
    virtual bool getfontnames(MCStringRef p_type, MCListRef& r_names) { return false; }
    virtual bool getfontsizes(MCStringRef p_fname, MCListRef& r_sizes) { return false; }
    virtual bool getfontstyles(MCStringRef p_fname, uint2 fsize, MCListRef& r_styles) { return false; }
    virtual bool getfontfaces(MCStringRef p_fname, MCListRef& r_faces) { return false; }
    virtual bool getfontstructinfo(MCNameRef &r_name, uint2 &r_size, uint2 &r_style, Boolean &r_printer, MCFontStruct *p_font) { return false; }
    virtual void getfontreqs(MCFontStruct *f, MCNameRef & r_name, uint2& r_size, uint2& r_style) { r_name = MCValueRetain(kMCEmptyName); r_size = 0; r_style = 0; }
	
	virtual int4 ctxt_textwidth(MCFontStruct *f, const char *s, uint2 l, bool p_unicode_override) { return 0; }
	virtual bool ctxt_layouttext(const unichar_t *chars, uint32_t char_count, MCFontStruct *font, MCTextLayoutCallback callback, void *context) { return false; }
};

////////////////////////////////////////////////////////////////////////////////

MCFontlist *MCFontlistCreateNew(void)
{
	MCNewFontlist *t_fontlist;
	t_fontlist = new (nothrow) MCNewFontlist;
	if (!t_fontlist -> create())
	{
		delete t_fontlist;
		
		// MW-2013-12-19: [[ Bug 11559 ]] If we couldn't setup the proper fontlist
		//   then return a dummy one.
		return new MCDummyFontlist;
	}

	return t_fontlist;
}

////////////////////////////////////////////////////////////////////////////////
