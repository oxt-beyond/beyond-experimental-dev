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
#include "oxtio.h"

#include "stack.h"
#include "OXTBlock.h"
#include "line.h"
#include "field.h"
#include "paragraf.h"

#include "util.h"
#include "nomemory.h"
#include "oxterror.h"
#include "segment.h"

#include "exec-interface.h"


#include <stddef.h>

////////////////////////////////////////////////////////////////////////////////

bool OXTParagraph::hasattrs(void)
{
	return attrs != nil;
}

void OXTParagraph::cleanattrs(void)
{
	if (attrs != nil && attrs -> flags == 0)
        clearattrs();
}

void OXTParagraph::fetchattrs(OXTArrayRef src)
{
    intenum_t t_intenum_value;
    uinteger_t t_uint_value;
    integer_t t_integer_value;
    OXTStringRef t_stringref_value;
    OXTBooleanRef t_boolean_value;
    OXTInterfaceNamedColor t_color;
    OXTExecContext ctxt(nil, nil, nil);
    
    // OXT-Beyond: a style whose value is none of its kind is taken as an empty
    //   one is: no color, left, and no list (0 is both). Nothing sets these
    //   for it, and what happened to be in memory was taken: left and no list
    //   in the 32-bit versions for Windows, LiveCode's too, and other styles
    //   in others, up to a list style that there is not, which ended the
    //   engine.
    t_color . name = kOXTEmptyString;
    t_intenum_value = F_ALIGN_LEFT;

    // AL-2014-09-30: [[ Bug 13559 ]] Don't explicitly set any paragraph styles that aren't in the array (even to empty)
	// PM-2015-10-14: [[ Bug 16210 ]] Make sure textAlign is respected when setting the styledText
	if (ctxt.CopyElementAsEnum(src, OXTNAME("textAlign"), false, kOXTInterfaceTextAlignTypeInfo, t_intenum_value))
		SetTextAlign(ctxt, &t_intenum_value);
    
	// PM-2015-10-14: [[ Bug 16210 ]] Make sure listStyle is respected when setting the styledText
	if (ctxt.CopyElementAsEnum(src, OXTNAME("listStyle"), false, kOXTInterfaceListStyleTypeInfo, t_intenum_value))
		SetListStyle(ctxt, t_intenum_value);
	
    if (ctxt . CopyElementAsUnsignedInteger(src, OXTNAME("listDepth"), false, t_uint_value))
        SetListDepth(ctxt, &t_uint_value);

    if (ctxt . CopyElementAsInteger(src, OXTNAME("listIndent"), false, t_integer_value))
        SetListIndent(ctxt, &t_integer_value);

    if (ctxt . CopyElementAsInteger(src, OXTNAME("firstIndent"), false, t_integer_value))
        SetFirstIndent(ctxt, &t_integer_value);

    if (ctxt . CopyElementAsInteger(src, OXTNAME("leftIndent"), false, t_integer_value))
        SetLeftIndent(ctxt, &t_integer_value);

    if (ctxt . CopyElementAsInteger(src, OXTNAME("rightIndent"), false, t_integer_value))
        SetRightIndent(ctxt, &t_integer_value);

    if (ctxt . CopyElementAsUnsignedInteger(src, OXTNAME("spaceAbove"), false, t_uint_value))
        SetSpaceAbove(ctxt, &t_uint_value);

    if (ctxt . CopyElementAsUnsignedInteger(src, OXTNAME("spaceBelow"), false, t_uint_value))
        SetSpaceBelow(ctxt, &t_uint_value);

    if (ctxt . CopyElementAsString(src, OXTNAME("tabStops"), false, t_stringref_value))
    {
        uint16_t t_count;
        uint16_t *t_uint16_tabs;

        if (OXTField::parsetabstops(P_TAB_STOPS, t_stringref_value, t_uint16_tabs, t_count))
        {
            OXTAutoArray<uinteger_t> t_stops;
            bool t_has_room = t_stops . New(t_count);
            OXTOrTellScript(t_has_room);
            if (t_has_room)
            {
                for (uint16_t i = 0; i < t_count; ++i)
                    t_stops[i] = t_uint16_tabs[i];

                vector_t<uinteger_t> t_tabstops;
                t_tabstops . elements = t_stops . Ptr();
                t_tabstops . count = t_count;
                SetTabStops(ctxt, t_tabstops);
            }
            OXTMemoryDeallocate(t_uint16_tabs);
        }

        OXTValueRelease(t_stringref_value);
    }

    if (ctxt . CopyElementAsString(src, OXTNAME("tabAlign"), false, t_stringref_value))
    {
		OXTInterfaceFieldTabAlignments t_alignments;
		OXTMemoryClear(t_alignments);

		if (OXTField::parsetabalignments(t_stringref_value, t_alignments.m_alignments, t_alignments.m_count))
        {
			SetTabAlignments(ctxt, t_alignments);
			OXTMemoryDeallocate(t_alignments.m_alignments);
        }

        OXTValueRelease(t_stringref_value);
    }

    if (ctxt . CopyElementAsString(src, OXTNAME("backgroundColor"), false, t_stringref_value))
    {
        OXTInterfaceNamedColorParse(ctxt, t_stringref_value, t_color);
        SetBackColor(ctxt, t_color);
        
        OXTValueRelease(t_stringref_value);
    }

    if (ctxt . CopyElementAsUnsignedInteger(src, OXTNAME("borderWidth"), false, t_uint_value))
        SetBorderWidth(ctxt, &t_uint_value);

    if (ctxt . CopyElementAsString(src, OXTNAME("borderColor"), false, t_stringref_value))
    {
        OXTInterfaceNamedColorParse(ctxt, t_stringref_value, t_color);
        SetBorderColor(ctxt, t_color);
        
        OXTValueRelease(t_stringref_value);
    }

    if (ctxt . CopyElementAsBoolean(src, OXTNAME("hGrid"), false, t_boolean_value))
    {
        bool t_bool;
        t_bool = t_boolean_value == kOXTTrue;
        SetHGrid(ctxt, &t_bool);
        OXTValueRelease(t_boolean_value);
    }

    if (ctxt . CopyElementAsBoolean(src, OXTNAME("vGrid"), false, t_boolean_value))
    {
        bool t_bool;
        t_bool = t_boolean_value == kOXTTrue;
        SetVGrid(ctxt, &t_bool);
        OXTValueRelease(t_boolean_value);
    }

    if (ctxt . CopyElementAsBoolean(src, OXTNAME("dontWrap"), false, t_boolean_value))
    {
        bool t_bool;
        t_bool = t_boolean_value == kOXTTrue;
        SetDontWrap(ctxt, &t_bool);
    }

    if (ctxt . CopyElementAsUnsignedInteger(src, OXTNAME("padding"), false, t_uint_value))
        SetPadding(ctxt, &t_uint_value);

	// PM-2016-02-26: [[ Bug 17019 ]] Make sure listIndex is set correctly
    if (ctxt . CopyElementAsUnsignedInteger(src, OXTNAME("listIndex"), false, t_uint_value))
        SetListIndex(ctxt, &t_uint_value);
    
    if (ctxt . CopyElementAsBoolean(src, OXTNAME("hidden"), false, t_boolean_value))
    {
        bool t_bool;
        t_bool = t_boolean_value == kOXTTrue;
        SetInvisible(ctxt, t_bool);
        OXTValueRelease(t_boolean_value);
    }
}

bool OXTParagraph::hasextraflag(void)
{
    if (attrs == NULL)
        return false;
    
    return (attrs -> flags > UINT16_MAX);
}

// The tab stops, or what the tabs align, for the attrs of a paragraph that has none yet. If there
// is no memory for them it goes without, and the script is told.
template<typename T, typename C>
static void copytabs(const T *p_from, uindex_t p_count, T*& r_to, C& r_count)
{
	r_to = nil;
	r_count = C(p_count);
	if (OXTMemoryAllocateCopy(p_from, sizeof(T) * p_count, r_to))
		return;

	r_to = nil;
	r_count = 0;
	OXTNoMemoryTellScript();
}

void OXTParagraph::copyattrs(const OXTParagraph& other)
{
	// Get rid of any attrs we have.
	clearattrs();

	// If the other side has no attrs, we are done.
	if (other . attrs == nil)
		return;

	// Make a new attrs structure.
	attrs = new (nothrow) OXTParagraphAttrs;
	
	// Copy across all the fields byte-wise.
	memcpy(attrs, other . attrs, sizeof(OXTParagraphAttrs));

	// If the struct has tabs, then copy them properly.
	// OXT-Beyond: a paragraph's tab stops are C heap memory, as setting the
	//   tabStops of a line makes them (OXTAutoArray), so the copy, the load and
	//   importattrs make them the same way and clearattrs frees them with
	//   OXTMemoryDeleteArray. (They were made with new[] here and freed with
	//   delete.)
	if ((other . attrs -> flags & PA_HAS_TABS) != 0)
	{
		copytabs(other . attrs -> tabs, other . attrs -> tab_count, attrs -> tabs, attrs -> tab_count);
	}

	// If the struct has tabalignments then copy them properly
	if ((other . attrs -> flags & PA_HAS_TAB_ALIGNMENTS) != 0)
		copytabs(other . attrs -> alignments, other . attrs -> alignments_count, attrs -> alignments, attrs -> alignments_count);

	// MW-2012-12-04: [[ Bug 10577 ]] If the struct has metadata, then copy it properly.
	if ((other . attrs -> flags & PA_HAS_METADATA) != 0)
		attrs -> metadata = OXTValueRetain(other . attrs -> metadata);
}

void OXTParagraph::clearattrs(void)
{
	// If we have no attrs, we are done.
	if (attrs == nil)
		return;

	// If we have tabs, then delete them.
	// OXT-Beyond: C heap memory, as copyattrs says.
	if ((attrs -> flags & PA_HAS_TABS) != 0)
		OXTMemoryDeleteArray(attrs -> tabs);

	// If we have tab alignments then delete them.
	if ((attrs -> flags & PA_HAS_TAB_ALIGNMENTS) != 0)
		OXTMemoryDeallocate(attrs -> alignments);

	// MW-2012-11-13: [[ ParaMetadata ]] If we have metadata, delete it.
	if ((attrs -> flags & PA_HAS_METADATA) != 0)
        OXTValueRelease(attrs -> metadata);

	// Delete the structure.
	delete attrs;

	// Remove dangling reference.
	attrs = nil;
}

// MW-2012-02-21: [[ FieldExport ]] Extract the current paragraph styles of this
//   object into the given struct.
void OXTParagraph::exportattrs(OXTFieldParagraphStyle& x_style)
{
	if (attrs == nil)
		return;

	if ((attrs -> flags & PA_HAS_TEXT_ALIGN) != 0)
	{
		x_style . has_text_align = true;
		x_style . text_align = attrs -> text_align;
	}
	if ((attrs -> flags & PA_HAS_LIST_STYLE) != 0)
	{
		x_style . has_list_style = true;
		x_style . list_style = attrs -> list_style;
		x_style . list_depth = attrs -> list_depth;
	}
	if ((attrs -> flags & PA_HAS_FIRST_INDENT) != 0)
	{
		x_style . has_first_indent = true;
		x_style . first_indent = attrs -> first_indent;
	}
	if ((attrs -> flags & PA_HAS_LEFT_INDENT) != 0)
	{
		x_style . has_left_indent = true;
		x_style . left_indent = attrs -> left_indent;
	}
	if ((attrs -> flags & PA_HAS_RIGHT_INDENT) != 0)
	{
		x_style . has_right_indent = true;
		x_style . right_indent = attrs -> right_indent;
	}
	if ((attrs -> flags & PA_HAS_SPACE_ABOVE) != 0)
	{
		x_style . has_space_above = true;
		x_style . space_above = attrs -> space_above;
	}
	if ((attrs -> flags & PA_HAS_SPACE_BELOW) != 0)
	{
		x_style . has_space_below = true;
		x_style . space_below = attrs -> space_below;
	}
	if ((attrs -> flags & PA_HAS_TABS) != 0)
	{
		x_style . has_tabs = true;	
		x_style . tabs = attrs -> tabs;
		x_style . tab_count = attrs -> tab_count;
	}
	if ((attrs -> flags & PA_HAS_TAB_ALIGNMENTS) != 0)
	{
		x_style . has_tab_alignments = true;
		x_style . tab_alignments = attrs -> alignments;
		x_style . tab_alignment_count = attrs -> alignments_count;
	}
	if ((attrs -> flags & PA_HAS_BACKGROUND_COLOR) != 0)
	{
		x_style . has_background_color = true;
		x_style . background_color = attrs -> background_color;
	}
	if ((attrs -> flags & PA_HAS_BORDER_WIDTH) != 0)
	{
		x_style . has_border_width = true;
		x_style . border_width = attrs -> border_width;
	}
	if ((attrs -> flags & PA_HAS_LIST_INDENT) != 0)
	{
		x_style . has_list_indent = true;
		x_style . list_indent = OXTAbs(attrs -> first_indent);
	}
	if ((attrs -> flags & PA_HAS_HGRID) != 0)
	{
		x_style . has_hgrid = true;
		x_style . hgrid = attrs -> hgrid;
	}
	if ((attrs -> flags & PA_HAS_VGRID) != 0)
	{
		x_style . has_vgrid = true;
		x_style . vgrid = attrs -> vgrid;
	}
	if ((attrs -> flags & PA_HAS_BORDER_COLOR) != 0)
	{
		x_style . has_border_color = true;
		x_style . border_color = attrs -> border_color;
	}
	if ((attrs -> flags & PA_HAS_DONT_WRAP) != 0)
	{
		x_style . has_dont_wrap = true;
		x_style . dont_wrap = attrs -> dont_wrap;
	}
	if ((attrs -> flags & PA_HAS_PADDING) != 0)
	{
		x_style . has_padding = true;
		x_style . padding = attrs -> padding;
	}
	// MW-2012-03-07: [[ HiddenText ]] Make sure the 'hidden' attribute is set.
	if ((attrs -> flags & PA_HAS_HIDDEN) != 0)
		x_style . hidden = attrs -> hidden;
	else
		x_style . hidden = false;
	// MW-2012-11-13: [[ ParaMetadata ]] Fetch the metadata attr.
	if ((attrs -> flags & PA_HAS_METADATA) != 0)
	{
		x_style . has_metadata = true;
		x_style . metadata = attrs -> metadata;
	}
	// MW-2012-11-13: [[ ParaListIndex ]] Fetch the list index.
	if ((attrs -> flags & PA_HAS_LIST_INDEX) != 0)
	{
		x_style . has_list_index = true;
		x_style . list_index = attrs -> list_index;
	}
}

// MW-2012-03-04: [[ FieldImport ]] Set the attributes of the paragraph to those
//   described by the style.
void OXTParagraph::importattrs(const OXTFieldParagraphStyle& p_style)
{
	clearattrs();
	
	attrs = new (nothrow) OXTParagraphAttrs;
	if (p_style . has_text_align)
	{
		attrs -> flags |= PA_HAS_TEXT_ALIGN;
		attrs -> text_align = p_style . text_align;
	}
	if (p_style . has_list_style)
	{
		attrs -> flags |= PA_HAS_LIST_STYLE;
		attrs -> list_style = p_style . list_style;
		attrs -> list_depth = p_style . list_depth;
	}
	if (p_style . has_first_indent)
	{
		attrs -> flags |= PA_HAS_FIRST_INDENT;
		attrs -> first_indent = p_style . first_indent;
	}
	if (p_style . has_left_indent)
	{
		attrs -> flags |= PA_HAS_LEFT_INDENT;
		attrs -> left_indent = p_style . left_indent;
	}
	if (p_style . has_right_indent)
	{
		attrs -> flags |= PA_HAS_RIGHT_INDENT;
		attrs -> right_indent = p_style . right_indent;
	}
	if (p_style . has_space_above)
	{
		attrs -> flags |= PA_HAS_SPACE_ABOVE;
		attrs -> space_above = p_style . space_above;
	}
	if (p_style . has_space_below)
	{
		attrs -> flags |= PA_HAS_SPACE_BELOW;
		attrs -> space_below = p_style . space_below;
	}
	if (p_style . has_tabs)
	{
		// OXT-Beyond: C heap memory, as copyattrs says.
		attrs -> flags |= PA_HAS_TABS;
		copytabs(p_style . tabs, p_style . tab_count, attrs -> tabs, attrs -> tab_count);
	}
	if (p_style . has_tab_alignments)
	{
		attrs -> flags |= PA_HAS_TAB_ALIGNMENTS;
		copytabs(p_style . tab_alignments, p_style . tab_alignment_count, attrs -> alignments, attrs -> alignments_count);
	}
	if (p_style . has_background_color)
	{
		attrs -> flags |= PA_HAS_BACKGROUND_COLOR;
		attrs -> background_color = p_style . background_color;
	}
	if (p_style . has_border_width)
	{
		attrs -> flags |= PA_HAS_BORDER_WIDTH;
		attrs -> border_width = p_style . border_width;
	}
	if (p_style . has_list_indent)
	{
		attrs -> flags |= PA_HAS_LIST_INDENT;
		attrs -> first_indent = p_style . list_indent;
	}
	if (p_style . has_hgrid)
	{
		attrs -> flags |= PA_HAS_HGRID;
		attrs -> hgrid = p_style . hgrid;
	}
	if (p_style . has_vgrid)
	{
		attrs -> flags |= PA_HAS_VGRID;
		attrs -> vgrid = p_style . vgrid;
	}
	if (p_style . has_border_color)
	{
		attrs -> flags |= PA_HAS_BORDER_COLOR;
		attrs -> border_color = p_style . border_color;
	}
	if (p_style . has_dont_wrap)
	{
		attrs -> flags |= PA_HAS_DONT_WRAP;
		attrs -> dont_wrap = p_style . dont_wrap;
	}
	if (p_style . has_padding)
	{
		attrs -> flags |= PA_HAS_PADDING;
		attrs -> padding = p_style . padding;
	}
	if (p_style . hidden)
	{
		attrs -> flags |= PA_HAS_HIDDEN;
		attrs -> hidden = true;
	}
	// MW-2012-11-13: [[ ParaMetadata ]] Import the metadata setting.
	if (p_style . has_metadata)
	{
		attrs -> flags |= PA_HAS_METADATA;
		attrs -> metadata = OXTValueRetain(p_style . metadata);
	}
	// MW-2012-11-13: [[ ParaListIndex ]] Import the listIndex setting.
	if (p_style . has_list_index)
	{
		attrs -> flags |= PA_HAS_LIST_INDEX;
		attrs -> list_index = p_style . list_index;
	}
	
	if (attrs -> flags == 0)
	{
		delete attrs;
		attrs = nil;
	}
}

void OXTParagraph::setliststyle(uint32_t p_new_list_style)
{
	if (p_new_list_style == kOXTParagraphListStyleNone)
	{
		if (attrs == nil)
			return;

		attrs -> flags &= ~PA_HAS_LIST_STYLE;
		attrs -> list_style = kOXTParagraphListStyleNone;
		attrs -> list_depth = 0;
	}
	else
	{
		if (attrs == nil)
			attrs = new (nothrow) OXTParagraphAttrs;
		if ((attrs -> flags & PA_HAS_LIST_STYLE) == 0)
		{
			attrs -> flags |= PA_HAS_LIST_STYLE;
			attrs -> list_depth = 0;
		}
		attrs -> list_style = p_new_list_style;
	}
}

void OXTParagraph::setmetadata(OXTStringRef p_metadata)
{
	if (attrs != nil && (attrs -> flags & PA_HAS_METADATA) != 0)
	{
		attrs -> flags &= ~PA_HAS_METADATA;
        OXTValueRelease(attrs -> metadata);
		attrs -> metadata = nil;
	}

    if (p_metadata == nil || OXTStringIsEmpty(p_metadata))
		return;

	if (attrs == nil)
		attrs = new (nothrow) OXTParagraphAttrs;
	if (OXTValueInter(p_metadata, attrs -> metadata))
		attrs -> flags |= PA_HAS_METADATA;
	else
		OXTNoMemoryTellScript();
}

void OXTParagraph::setlistindex(uint32_t p_new_list_index)
{
	if (p_new_list_index == 0)
	{
		if (attrs == nil)
			return;

		attrs -> flags &= ~PA_HAS_LIST_INDEX;
		attrs -> list_index = 0;
	}
	else
	{
		if (attrs == nil)
			attrs = new (nothrow) OXTParagraphAttrs;

		attrs -> flags |= PA_HAS_LIST_INDEX;
		attrs -> list_index = p_new_list_index;
	}
}

////////////////////////////////////////////////////////////////////////////////

uint32_t OXTParagraph::gettextalign(void) const
{
	if (attrs != nil && (attrs -> flags & PA_HAS_TEXT_ALIGN) != 0)
		return attrs -> text_align;
	if (parent != nil)
		return (parent -> getflags() & F_ALIGNMENT) >> F_ALIGNMENT_SHIFT;
	return kOXTParagraphTextAlignLeft;
}

uint32_t OXTParagraph::getliststyle(void) const
{
	if (attrs != nil && (attrs -> flags & PA_HAS_LIST_STYLE) != 0)
		return attrs -> list_style;
	return kOXTParagraphListStyleNone;
}

bool OXTParagraph::haslistindex(void) const
{
	return attrs != nil && (attrs -> flags & PA_HAS_LIST_INDEX) != 0;
}

uint32_t OXTParagraph::getlistindex(void) const
{
	if (attrs != nil && (attrs -> flags & PA_HAS_LIST_INDEX) != 0)
		return attrs -> list_index;
	return 0;
}

uint32_t OXTParagraph::getlistdepth(void) const
{
	if (attrs != nil && (attrs -> flags & PA_HAS_LIST_STYLE) != 0)
		return attrs -> list_depth;
	return 0;
}

// A space above or below a paragraph, of which 16 bits are kept. Scripts can set up to 65535
// pixels. And a text with styles, such as html, can have a few pixels less than none, with
// which a paragraph overlaps the one beside it: what is far below nothing is a large space.
static int32_t OXTParagraphGetSpace(int16_t p_space)
{
	return p_space < -1000 ? p_space + 65536 : p_space;
}

int32_t OXTParagraph::getspaceabove(void) const
{
	if (attrs != nil && (attrs -> flags & PA_HAS_SPACE_ABOVE) != 0)
		return OXTParagraphGetSpace(attrs -> space_above);
	return 0;
}

int32_t OXTParagraph::getspacebelow(void) const
{
	if (attrs != nil && (attrs -> flags & PA_HAS_SPACE_BELOW) != 0)
		return OXTParagraphGetSpace(attrs -> space_below);
	return 0;
}

int32_t OXTParagraph::getborderwidth(void) const
{
	if (attrs != nil && (attrs -> flags & PA_HAS_BORDER_WIDTH) != 0)
		return attrs -> border_width;
	return 0;
}

int32_t OXTParagraph::getpadding(void) const
{
	if (attrs != nil && (attrs -> flags & PA_HAS_PADDING) != 0)
		return attrs -> padding;
	return 0;
}

// MW-2012-03-19: [[ Bug 10069 ]] The horizontal padding is a function of the leftMargin
//   of the field if the padding and vgrid props are not set on the paragraph but vgrid
//   is set on the field.
int32_t OXTParagraph::gethpadding(void) const
{
	if (attrs != nil && (attrs -> flags & PA_HAS_PADDING) != 0)
		return attrs -> padding;
	if ((attrs == nil || (attrs -> flags & PA_HAS_VGRID) == 0) && parent -> getflag(F_VGRID))
		return OXTU_max(0, parent -> getleftmargin() - 3);
	return 0;
}

// MW-2012-03-19: [[ Bug 10069 ]] The vertical padding always defaults to zero.
int32_t OXTParagraph::getvpadding(void) const
{
	if (attrs != nil && (attrs -> flags & PA_HAS_PADDING) != 0)
		return attrs -> padding;
	return 0;
}

int32_t OXTParagraph::getfirstindent(void) const
{
	if (getvgrid())
		return 0;
	if (attrs != nil && (attrs -> flags & PA_HAS_FIRST_INDENT) != 0)
		return attrs -> first_indent;
	return parent -> getfirstindent();
}

int32_t OXTParagraph::getleftindent(void) const
{
	if (attrs != nil && (attrs -> flags & PA_HAS_LEFT_INDENT) != 0)
		return attrs -> left_indent;
	return 0;
}

int32_t OXTParagraph::getrightindent(void) const
{
	if (attrs != nil && (attrs -> flags & PA_HAS_RIGHT_INDENT) != 0)
		return attrs -> right_indent;
	return 0;
}

// A list of tab stops that has none in it, such as html's tabstops="" makes, counts as no list: the
// field's are used. Everything that lays out or draws a line counts on at least one.
bool OXTParagraph::hastabs(void) const
{
	return attrs != nil && (attrs -> flags & PA_HAS_TABS) != 0 && attrs -> tab_count != 0;
}

void OXTParagraph::gettabs(uint16_t*& r_tabs, uint16_t& r_tab_count, Boolean& r_fixed) const
{
	if (hastabs())
	{
		r_tabs = attrs -> tabs;
		r_tab_count = attrs -> tab_count;
	}
	else
		parent -> gettabs(r_tabs, r_tab_count, r_fixed);

	r_fixed = getvgrid();
}

void OXTParagraph::gettabaligns(intenum_t*& r_tab_aligns, uint16_t& r_tab_count) const
{
    if (attrs != nil && (attrs -> flags & PA_HAS_TAB_ALIGNMENTS) != 0)
    {
        r_tab_aligns = attrs -> alignments;
        r_tab_count = attrs -> alignments_count;
    }
    else
        parent -> gettabaligns(r_tab_aligns, r_tab_count);
}

bool OXTParagraph::getvgrid(void) const
{
	if (attrs != nil && (attrs -> flags & PA_HAS_LIST_STYLE) != 0)
		return false;
	if (attrs != nil && (attrs -> flags & PA_HAS_VGRID) != 0)
		return attrs -> vgrid;
	return (parent -> getflags() & F_VGRID) != 0;
}

bool OXTParagraph::gethgrid(void) const
{
	if (attrs != nil && (attrs -> flags & PA_HAS_HGRID) != 0)
		return attrs -> hgrid;
	return (parent -> getflags() & F_HGRID) != 0;
}

bool OXTParagraph::getdontwrap(void) const
{
	if (getvgrid())
		return true;

	if (attrs != nil && (attrs -> flags & PA_HAS_DONT_WRAP) != 0)
		return attrs -> dont_wrap;

	return (parent -> getflags() & F_DONT_WRAP) != 0;
}

// MW-2012-03-05: [[ HiddenText ]] Compute whether the paragraph is hidden or not.
//   If there are no attributes, its not hidden; otherwise take the value in the
//   attrs struct.
bool OXTParagraph::gethidden(void) const
{
	if (attrs == nil)
		return false;
	return attrs -> hidden;
}

// MW-2012-02-10: [[ FixedTable ]] Compute the fixed table width (if there is one).
int32_t OXTParagraph::gettablewidth(void) const
{
	if (getvgrid())
	{
		Boolean t_fixed;
		uint16_t *t_tabs;
		uint16_t t_tab_count;
		gettabs(t_tabs, t_tab_count, t_fixed);
		if (t_tab_count > 1 && t_tabs[t_tab_count - 1] == t_tabs[t_tab_count - 2])
			return t_tabs[t_tab_count - 1] - 1;
	}

	return 0;
}

OXTStringRef OXTParagraph::getmetadata(void) const
{
	if (attrs != nil && (attrs -> flags & PA_HAS_METADATA) && attrs -> metadata != nil)
		return attrs -> metadata;
    return kOXTEmptyString;
}
