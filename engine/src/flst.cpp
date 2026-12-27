/* Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */


#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "flst.h"
#include "systemfonts.h"

////////////////////////////////////////////////////////////////////////////////

struct MCFontlist::Entry
{
	MCNewAutoNameRef name;
	uint2 size = 0;
	uint2 style = 0;
	bool printer = false;
	// The system gave it, so it is not found by its name, and not unmade
	bool adopted = false;

	MCFontStruct font;

	Entry *next = nullptr;
};

MCFontlist::MCFontlist(MCSystemFonts *p_system)
	: m_system(p_system), m_first(nullptr), m_last(nullptr)
{
}

MCFontlist::~MCFontlist(void)
{
	while (m_first != nullptr)
	{
		Entry *t_entry = m_first;
		m_first = t_entry -> next;
		if (!t_entry -> adopted)
			m_system -> unmake(t_entry -> font);
		delete t_entry;
	}
	delete m_system;
}

// A new one, the last
MCFontlist::Entry *MCFontlist::add(void)
{
	Entry *t_entry = new (nothrow) Entry;
	if (m_last == nullptr)
		m_first = t_entry;
	else
		m_last -> next = t_entry;
	m_last = t_entry;
	return t_entry;
}

////////////////////////////////////////////////////////////////////////////////

MCFontStruct *MCFontlist::getfont(MCNameRef p_name, uint2 p_size, uint2 p_style, Boolean p_printer)
{
	if (m_system == nullptr)
		return nullptr;

	bool t_printer = p_printer && m_system -> hasprinterfonts();
	MCSystemFonts::NoSize t_nosize = p_size == 0 ? m_system -> nosize() : MCSystemFonts::kNoSizeIsASize;

	for (Entry *t_entry = m_first; t_entry != nullptr; t_entry = t_entry -> next)
		if (!t_entry -> adopted &&
			t_entry -> printer == t_printer &&
			(t_entry -> size == p_size || t_nosize != MCSystemFonts::kNoSizeIsASize) &&
			(t_entry -> style == p_style || t_nosize == MCSystemFonts::kNoSizeIsAnyOfTheName) &&
			MCNameIsEqualToCaseless(p_name, *t_entry -> name))
			return &t_entry -> font;

	Entry *t_entry = add();
	t_entry -> name = p_name;
	t_entry -> size = p_size;
	t_entry -> style = p_style;
	t_entry -> printer = t_printer;
	t_entry -> font . size = p_size;
	t_entry -> font . printer = t_printer;
	m_system -> make(p_name, p_size, p_style, t_printer, t_entry -> font);
	return &t_entry -> font;
}

MCFontStruct *MCFontlist::getfontbyhandle(MCSysFontHandle p_handle, MCNameRef p_name)
{
	if (m_system == nullptr)
		return nullptr;

	for (Entry *t_entry = m_first; t_entry != nullptr; t_entry = t_entry -> next)
		if (t_entry -> font . fid == p_handle)
			return &t_entry -> font;

	MCNewAutoNameRef t_name;
	uint2 t_size, t_style;
	MCFontStruct t_font;
	if (!m_system -> adopt(p_handle, p_name, t_name, t_size, t_style, t_font))
		return nullptr;

	Entry *t_entry = add();
	t_entry -> name = *t_name;
	t_entry -> size = t_size;
	t_entry -> style = t_style;
	t_entry -> adopted = true;
	t_entry -> font = t_font;
	return &t_entry -> font;
}

bool MCFontlist::getfontstructinfo(MCNameRef& r_name, uint2& r_size, uint2& r_style, Boolean& r_printer, const MCFontStruct *p_font) const
{
	for (Entry *t_entry = m_first; t_entry != nullptr; t_entry = t_entry -> next)
		if (&t_entry -> font == p_font)
		{
			r_name = *t_entry -> name;
			r_size = t_entry -> size;
			r_style = t_entry -> style;
			r_printer = t_entry -> printer;
			return true;
		}
	return false;
}

////////////////////////////////////////////////////////////////////////////////

bool MCFontlist::getfontnames(MCStringRef p_type, MCListRef& r_names)
{
	return m_system != nullptr && m_system -> listnames(p_type, r_names);
}

bool MCFontlist::getfontsizes(MCStringRef p_name, MCListRef& r_sizes)
{
	return m_system != nullptr && m_system -> listsizes(p_name, r_sizes);
}

bool MCFontlist::getfontstyles(MCStringRef p_name, uint2 p_size, MCListRef& r_styles)
{
	return m_system != nullptr && m_system -> liststyles(p_name, p_size, r_styles);
}

bool MCFontlist::getfontfaces(MCStringRef p_name, MCListRef& r_faces)
{
	return m_system != nullptr && m_system -> listfaces(p_name, r_faces);
}

////////////////////////////////////////////////////////////////////////////////

bool MCFontNameWithoutEncoding(MCNameRef p_name, MCStringRef& r_name)
{
	MCStringRef t_name = MCNameGetString(p_name);
	uindex_t t_comma;
	if (!MCStringFirstIndexOfChar(t_name, ',', 0, kMCStringOptionCompareExact, t_comma))
		return MCStringCopy(t_name, r_name);
	return MCStringCopySubstring(t_name, MCRangeMake(0, t_comma), r_name);
}

bool MCFontListAnySize(MCListRef& r_sizes)
{
	MCAutoListRef t_list;
	return MCListCreateMutable('\n', &t_list) &&
		MCListAppendInteger(*t_list, 0) &&
		MCListCopy(*t_list, r_sizes);
}
