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

#include "OXTBlock.h"
#include "field.h"
#include "font.h"
#include "object.h"
#include "paragraf.h"
#include "styledtext.h"

////////////////////////////////////////////////////////////////////////////////

// Which fonts are in the table that a stack file has: those of all objects in it, and of the text of
// its fields

class OXTLogicalFontTableBuildVisitor: public OXTObjectVisitor
{
public:
	OXTLogicalFontTableBuildVisitor(uint32_t p_version)
	{
		m_version = p_version;
		m_current_textfont = nil;
		m_current_textsize = 0;
		m_current_textstyle = 0;
	}

	~OXTLogicalFontTableBuildVisitor(void)
	{
	}

	bool OnObject(OXTObject *p_object)
	{
		// MW-2012-02-19: [[ SplitTextAttrs ]] If the object needs to save a
		//   font record, then register an entry in the font table.
		if (p_object -> needtosavefontrecord(m_version))
		{
			OXTNameRef t_textfont;
			uint2 t_textsize;
			uint2 t_textstyle;
			p_object -> getfontattsnew(t_textfont, t_textsize, t_textstyle);
			OXTLogicalFontTableAdd(t_textfont, t_textstyle, t_textsize, p_object -> savesasunicode(m_version));
		}

		return true;
	}

	bool OnField(OXTField *p_field)
	{
		// Record the current font atts for the field, in case blocks need to
		// inherit them.
		p_field -> getfontattsnew(m_current_textfont, m_current_textsize, m_current_textstyle);

		// MW-2012-02-19: [[ Bug ]] Make sure we call the object method so that
		//   the field's font details (if any) can be recorded.
		return OnObject(p_field);
	}

	bool OnStyledText(OXTStyledText *p_styled_text)
	{
		// Record the current font atts for the field, in case blocks need to
		// inherit them.
		// OXT-Beyond: (and they look for their fonts with those of the field that
		// their paragraphs are of. The styled text can have others: on a Mac each
		// kind of control has its own. None was found then, and all of the text
		// got the font, size and style of its last part)
		OXTParagraph *t_paragraphs;
		t_paragraphs = p_styled_text -> getparagraphs();
		if (t_paragraphs != nil && t_paragraphs -> getparent() != nil)
			t_paragraphs -> getparent() -> getfontattsnew(m_current_textfont, m_current_textsize, m_current_textstyle);
		else
			p_styled_text -> getfontattsnew(m_current_textfont, m_current_textsize, m_current_textstyle);

		return true;
	}

	bool OnBlock(OXTBlock *p_block)
	{
		// MW-2012-02-17: [[ SplitTextAttrs ]] Fetch each of the font attrs from the block in
		//   turn. Falling back on the parent attrs we have if necessary.
		OXTNameRef t_textfont;
		uint2 t_textsize;
		uint2 t_textstyle;
		if (!p_block -> gettextfont(t_textfont))
			t_textfont = m_current_textfont;
		if (!p_block -> gettextsize(t_textsize))
			t_textsize = m_current_textsize;
		if (!p_block -> gettextstyle(t_textstyle))
			t_textstyle = m_current_textstyle;

		OXTLogicalFontTableAdd(t_textfont, t_textstyle, t_textsize, true);
		
		return true;
	}

private:
	// The version of the stack file that the table is for.
	uint32_t m_version;

	OXTNameRef m_current_textfont;
	uint2 m_current_textsize;
	uint2 m_current_textstyle;
};

void OXTLogicalFontTableBuild(OXTObject *p_object, uint32_t p_part, uint32_t p_version)
{
	// Clear any existing font table.
	OXTLogicalFontTableFinish();

	// Visit the object in depth last order - this ensures fields are found
	// before their blocks.
	OXTLogicalFontTableBuildVisitor t_visitor(p_version);
	p_object -> visit(VISIT_STYLE_DEPTH_LAST, p_part, &t_visitor);
}

////////////////////////////////////////////////////////////////////////////////
