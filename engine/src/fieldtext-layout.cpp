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

// How the text of a field is laid out: where the lines of a paragraph break, how
// large each part of it is, and which place lists, borders and margins take. The
// lines and the segments between two tabs have source files of their own (line.cpp
// and segment.cpp).

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "oxtio.h"

#include "scrolbar.h"
#include "scrollmessages.h"
#include "field.h"
#include "paragraf.h"
#include "line.h"
#include "segment.h"
#include "OXTBlock.h"
#include "util.h"
#include "font.h"
#include "oxttheme.h"
#include "context.h"
#include "globals.h"
#include "nomemory.h"

////////////////////////////////////////////////////////////////////////////////

void OXTField::recompute()
{
    do_recompute(false);
}

void OXTField::do_recompute(bool p_force_layout)
{
	OXTScrollMessagesWait t_wait;

	if (!opened)
		return;

	uint2 fheight;
	fheight = gettextheight();

	int32_t t_old_fixeda;
	t_old_fixeda = fixeda;
	int32_t t_old_above, t_old_below;
	gettextoverhang(t_old_above, t_old_below);

	bool t_old_leaves_room;
	t_old_leaves_room = textleavesroom();

	OXTParagraph *pgptr = paragraphs;
	fixeda = fixedd = 0;
	textwidth = 0;
	m_widest_gone = false;
	m_text_ascent = m_text_descent = m_label_overhang = 0;
	bool t_has_room;
	t_has_room = true;
	do
	{
		// MW-2012-01-25: [[ ParaStyles ]] Whether to flow or noflow is decided on a
		//   per-paragraph basis.
		// (Where there is no memory for the lines of all of them, the others have none
		// until they are asked for a place in them, or the field is laid out again)
		t_has_room = t_has_room && OXTOrTellScript(OXTMemoryHasRoom());
		if (t_has_room)
			pgptr -> layout(p_force_layout);
		else if (p_force_layout || pgptr -> getneedslayout())
			pgptr -> leavewithoutlines();

		uint2 ascent, descent, t_label_overhang;
		int32_t width;
		pgptr->getmaxline(width, ascent, descent);
		if (ascent > fixeda)
			fixeda = ascent;
		if (descent > fixedd)
			fixedd = descent;
		if (width > textwidth)
			textwidth = width;

		// OXT-Beyond: (also of those that are not laid out again. The field
		//   forgot how large their labels are)
		pgptr->includelabel(ascent, descent, t_label_overhang);
		growtextheights(ascent, descent, t_label_overhang);
		pgptr = pgptr->next();
	}
	while (pgptr != paragraphs);
	if (flags & F_FIXED_HEIGHT)
	{
		fixedheight = fheight;
		fixeda = fixedheight - fixedd;

		// OXT-Beyond: all lines have one baseline then, which is right for the
		//   deepest of them. When that is another now, all of them have moved.
		if (fixeda != t_old_fixeda)
			layer_redrawrect(getshownrect());
	}
	else
		fixedheight = 0;
	textheight = 0;
	do
	{
		textheight += pgptr->getheight(fixedheight);
		pgptr = pgptr->next();
	}
	while (pgptr != paragraphs);

	// OXT-Beyond: when the lines show less above or below their places than before, the
	//   rest of that would stay on the screen.
	int32_t t_above, t_below;
	gettextoverhang(t_above, t_below);
	if (t_above < t_old_above || t_below < t_old_below)
		layer_redrawrect(getshownrect());

	// OXT-Beyond: the lines of vGrid come and go in all of the field (drawrect).
	if (getflag(F_VGRID) && textleavesroom() != t_old_leaves_room)
		layer_redrawrect(getshownrect());

	resetscrollbars(False);
	if (clickedfield == this)
		clickedfield = nil;

	// MW-2006-03-21: Bug 3344/3377 - Fix the focus border lingering
	if (cursorfield == this)
		replacecursor(False, False);
}

void OXTField::textchanged(void)
{
	if (isdeleted() || getstate(CS_IN_TEXTCHANGED))
		return;

	// (A handler of it may delete the field)
	OXTObjectKeeper t_keeper(this);
	signallisteners(P_TEXT);

	setstate(True, CS_IN_TEXTCHANGED);
	message(OXTM_text_changed);
	setstate(False, CS_IN_TEXTCHANGED);
}

int32_t OXTField::gettextwidth(void)
{
	if (m_widest_gone)
	{
		m_widest_gone = false;
		textwidth = 0;
		OXTParagraph *t_paragraph = paragraphs;
		do
		{
			textwidth = OXTMax(textwidth, t_paragraph -> getwidth());
			t_paragraph = t_paragraph -> next();
		}
		while (t_paragraph != paragraphs);
	}
	return textwidth;
}

void OXTField::findfocusedy(void)
{
	if (focusedparagraph != NULL)
		focusedy = paragraphtoy(focusedparagraph);
	if (firstparagraph != NULL)
		firsty = paragraphtoy(firstparagraph);
}

void OXTField::uncountparagraph(OXTParagraph *p_paragraph)
{
	textheight -= p_paragraph -> getheight(fixedheight);
	if (p_paragraph -> getwidth() == textwidth)
		m_widest_gone = true;
}

// OXT-Beyond: whether the text ends above the bottom of the field, as it is
//   scrolled. Then the field itself draws the lines of vGrid, from its top
//   (drawrect).
bool OXTField::textleavesroom(void) const
{
    OXTRectangle t_rect;
    t_rect = getfrect();
    return getcontenty() + topmargin - texty + (int32_t)textheight < t_rect . y + t_rect . height;
}

void OXTField::growtextheights(uint2 p_ascent, uint2 p_descent, uint2 p_label_overhang)
{
    m_text_ascent = OXTMax(m_text_ascent, p_ascent);
    m_text_descent = OXTMax(m_text_descent, p_descent);
    m_label_overhang = OXTMax(m_label_overhang, p_label_overhang);
}

void OXTField::gettextoverhang(int32_t& r_above, int32_t& r_below)
{
    // (The edge of a box style is a pixel outside of its text, and the place
    // of a baseline is rounded.)
    r_above = r_below = 2 + m_label_overhang;

    // With a fixed height all lines have the baseline that is right for the
    // highest of them when the text was laid out. (fixeda is less than nothing
    // when even its descent is higher than the line.)
    if (fixedheight != 0)
    {
        r_above += OXTMax(m_text_ascent - fixeda, 0);
        r_below += OXTMax(m_text_descent - fixedd, 0);
    }
}

////////////////////////////////////////////////////////////////////////////////

void OXTField::resetparagraphs()
{
	findex_t si = 0;
	findex_t ei = 0;

    OXTAutoArray<uint32_t> t_lines;
    
	// MW-2005-05-13: [[Fix bug 2766]] We always need to retrieve the hilitedLines
	//   to prevent phantom selections w.r.t. focused paragraph.
	if (flags & F_LIST_BEHAVIOR)
		hilitedlines(t_lines);

	if (activefield == this && focusedparagraph != NULL)
	{
		selectedmark(False, si, ei, True);
		if (flags & F_LIST_BEHAVIOR)
			sethilitedlines(NULL, 0);
		unselect(False, True);
	}
	curparagraph = focusedparagraph = paragraphs;
	firstparagraph = lastparagraph = NULL;
	cury = focusedy = topmargin;
	textx = texty = 0;

	// TS-2005-01-06: Fix for bug 2381
	//   A) reset focusedparagraph and focusedy and restore oldhilitelines if this
	//      was the active field with sethilitedlines
	//   B) pass false for second parameter to sethilitedlines so it doesn't force
	//      a scroll and cause redraw issues while resizing.

	// MW-2005-01-28: Correct small integration error, != instead of ==
	if ((flags & F_LIST_BEHAVIOR) != 0)
	{
		if (t_lines.Ptr() != nil)
        {
			sethilitedlines(t_lines.Ptr(), t_lines.Size(), False);
        }
	}
	else if (ei != 0)
		seltext(si, ei, False);
}

void OXTField::gettabs(uint2 *&t, uint2 &n, Boolean &fixed)
{
	static uint2 ttabs;
	if (ntabs == 0)
	{
		// MW-2012-02-14: [[ FontRefs ]] Compute the width of a space in the field's
		//   font.
		// MW-2012-02-17: If we aren't opened, then just use a default value.
		// MM-2014-04-16: [[ Bug 11964 ]] Pass through the transform of the stack to make sure the measurment is correct for scaled text.
		int4 t_space_width;
		if (opened)
            t_space_width = OXTFontMeasureText(m_font, OXTSTR(" "), getstack() -> getdevicetransform());
		else
			t_space_width = 8;
		 
		if (t_space_width == 0)
			t_space_width = 8;
		   
		ttabs = t_space_width * DEFAULT_TAB_SPACING;

		t = &ttabs;
		n = 1;
	}
	else
	{
		t = tabs;
		n = ntabs;
	}

	fixed = (flags & F_VGRID) != 0;
}

void OXTField::gettabaligns(intenum_t *&a, uint16_t &n)
{
    a = alignments;
    n = nalignments;
}

// MW-2012-01-25: [[ FieldMetrics ]] Compute the x-offset of the left of the
//   field content.
int32_t OXTField::getcontentx(void) const
{
	return rect . x + borderwidth - DEFAULT_BORDER - textx + leftmargin;
}

// MW-2012-01-25: [[ FieldMetrics ]] Compute the y-offset of the top of the
//   field content.
int32_t OXTField::getcontenty(void) const
{
	return rect . y + borderwidth - TEXT_Y_OFFSET;
}

// MW-2012-01-25: [[ FieldMetrics ]] Compute the optimal layoutwidth for any
//   given line.
int32_t OXTField::getlayoutwidth(void) const
{
	return OXTU_max(getfwidth() - (leftmargin + rightmargin), 1);
}

// MW-2012-01-25: [[ ParaStyles ]] Return the indent set at the field level.
int32_t OXTField::getfirstindent(void) const
{
	return indent;
}

int32_t OXTField::gettexty(void) const
{
	return texty;
}

// On a Mac a field has no vertical scrollbar while there is nothing to scroll,
// and its text has that room. On the other systems the scrollbar stays, disabled
bool OXTField::showsvscrollbar() const
{
	if (!(flags & F_VSCROLLBAR))
		return false;
#if defined(_MACOSX)
	return !vscrollbar->issbdisabled();
#else
	return true;
#endif
}

uint2 OXTField::getfwidth() const
{
	int4 width = rect.width;
	if (borderwidth != 0)
		width -= (borderwidth - DEFAULT_BORDER) * 2;
	if (flags & F_SHADOW)
		width -= shadowoffset;
	if (showsvscrollbar())
		width -= vscrollbar->getrect().width;
	if (width > 0 && width < (int4) MAXUINT2)
		return (uint2)width;
	else
		return 0;
}

uint2 OXTField::getfheight() const
{
	int4 height = rect.height;
	if (borderwidth != 0)
		height -= borderwidth << 1;
	if (flags & F_SHADOW)
		height -= shadowoffset;
	if (flags & F_HSCROLLBAR)
		height -= hscrollbar->getrect().height;
	if (height > 0 && height < (int4) MAXUINT2)
		return (uint2)height;
	else
		return 0;
}

OXTRectangle OXTField::getfrect() const
{
	OXTRectangle trect = rect;
	if (borderwidth != 0)
		trect = OXTU_reduce_rect(trect, borderwidth);
	uint2 soffset = shadowoffset;
	if (flags & F_SHADOW && trect.width > soffset && trect.height > soffset)
	{
		trect.width -= soffset;
		trect.height -= soffset;
	}
	if (flags & F_HSCROLLBAR && trect.height > scrollbarwidth)
		trect.height -= hscrollbar->getrect().height - 1;
	if (showsvscrollbar() && trect.width > scrollbarwidth)
		trect.width -= vscrollbar->getrect().width - 1;
	return trect;
}

OXTRectangle OXTField::getshownrect() const
{
	OXTRectangle t_rect;
	t_rect = getfrect();
	if ((flags & F_SHOW_BORDER) == 0)
		t_rect = OXTU_reduce_rect(t_rect, -DEFAULT_BORDER);
	return t_rect;
}

void OXTField::updateparagraph(Boolean flow, Boolean all, Boolean dodraw)
{
	OXTScrollMessagesWait t_wait;

	if (flow)
	{
		// MW-2012-02-27: [[ Bug ]] If the paragraph has no lines, then don't
		//   take into account its current height (otherwise spacing gets
		//   accounted for multiple times).
		// OXT-Beyond: (so it was taken out of the text's size before its lines went)
		int32_t oldheight, oldwidth;
		oldheight = oldwidth = 0;
		if (focusedparagraph -> getlines() != nil)
		{
			oldheight = focusedparagraph->getheight(fixedheight);
			oldwidth = focusedparagraph->getwidth();
		}
		
		// MW-2012-01-25: [[ ParaStyles ]] Get the paragraph to flow itself.
		focusedparagraph -> layout(all);
		int32_t newheight = focusedparagraph->getheight(fixedheight);
		if (newheight != oldheight)
		{
			textheight += newheight;
			textheight -= oldheight;
			all = True;
		}
		int32_t newwidth = focusedparagraph->getwidth();
		if (newwidth > textwidth)
		{
			if (newwidth > getfwidth())
				all = True;
			textwidth = newwidth;
		}
		// OXT-Beyond: and the text can be less wide, which the scrollbar shows as well (inherited from LiveCode)
		else if (newwidth < oldwidth && oldwidth == textwidth)
			m_widest_gone = true;
		if (m_widest_gone && textwidth > getfwidth())
		{
			gettextwidth();
			all = True;
		}
	}
	// MW-2011-08-18: [[ Layers ]] Invalidate the dirty rect.
	if (all)
	{
		resetscrollbars(False);
		if (dodraw)
			layer_redrawrect(rect);
	}
	else if (dodraw)
		// MW-2012-01-25: [[ FieldMetrics ]] Convert the dirty y coord to card.
		layer_redrawlines(getcontenty() + focusedy, focusedparagraph->getdirtyheight(fixedheight));
	focusedparagraph->clean();
}

////////////////////////////////////////////////////////////////////////////////

// **** mutate lines
void OXTParagraph::deletelines()
{
	// OXT-Beyond: the blocks keep a pointer to the segment they were in, and
	//   a legacy save (OXTBlock::save) asked it whether the paragraph had more
	//   than one segment even once the segments below were freed: it read
	//   freed memory when it saved a field of a card that was not open, and
	//   its answer was whatever the allocator had left there. The answer is
	//   kept here instead, and the blocks' pointers are only read while the
	//   paragraph has segments.
	if (segments != NULL)
		had_several_segments = segments -> next() != segments;

	while (segments != NULL)
    {
        OXTSegment *sptr = segments->remove(segments);
        delete sptr;
    }
    
    while (lines != NULL)
	{
		OXTLine *lptr = lines->remove(lines);
		delete lptr;
	}
	
    segments = NULL;
    lines = NULL;
    
	// MP-2013-09-02: [[ FasterField ]] Deleting the lines means layout is needed.
	needs_layout = true;
}

// MW-2012-01-25: [[ ParaStyles ]] This method causes a reflow of the paragraph depending
//   on the setting of 'dontWrap'.
// AL-2014-09-22: [[ Bug 11817 ]] Added cascade parameter to enable conditional r
//  of subsequent paragraphs if the number of lines changes
bool OXTParagraph::layout(bool p_force, bool p_check_redraw)
{
	// MP-2013-09-02: [[ FasterField ]] If we don't need layout, and layout isn't being forced,
	//   do nothing.
	if (!needs_layout && !p_force)
		return false;

    uindex_t t_count = 0;
    if (p_check_redraw)
        t_count = countlines();
    
    // Update the text direction properties of the paragraph
    resolvetextdirections();
    
	if (getdontwrap())
		noflow();
	else
		flow();
    
	// MP-2013-09-02: [[ FasterField ]] We've layed out the paragraph, so it doesn't need to
	//   be again until mutated.
	needs_layout = false;
    
	// OXT-Beyond: the field has to know how high its lines are, for what is
	//   drawn anew after an edit
	int32_t t_width;
	uint2 t_ascent, t_descent, t_label_overhang;
	getmaxline(t_width, t_ascent, t_descent);
	includelabel(t_ascent, t_descent, t_label_overhang);
	parent -> growtextheights(t_ascent, t_descent, t_label_overhang);
    
    if (p_check_redraw)
        return t_count != countlines();
    
    return false;
}

// OXT-Beyond: the label of a list is in the field's font, which can be larger than the
//   text of its line
void OXTParagraph::includelabel(uint2& x_ascent, uint2& x_descent, uint2& r_label_overhang)
{
	r_label_overhang = 0;
	// (It stands in the first line, and where there was no memory for the lines there is none)
	if (lines == NULL || getliststyle() == kOXTParagraphListStyleNone || getliststyle() == kOXTParagraphListStyleSkip)
		return;

	coord_t t_label_ascent, t_label_descent;
	t_label_ascent = OXTFontGetAscent(parent -> getfontref());
	t_label_descent = OXTFontGetDescent(parent -> getfontref());
	x_ascent = OXTMax(x_ascent, OXTRealToInteger<uint2>(ceilf(t_label_ascent)));
	x_descent = OXTMax(x_descent, OXTRealToInteger<uint2>(ceilf(t_label_descent)));
	r_label_overhang = OXTRealToInteger<uint2>(ceilf(OXTMax(0.0f, OXTMax(t_label_ascent - lines -> GetAscent(), t_label_descent - lines -> GetDescent()))));
}

uindex_t OXTParagraph::countlines()
{
    if (lines == NULL)
        return 0;

    OXTLine *t_line = lines;
    uindex_t t_count = 0;
    do
    {
        t_count++;
        t_line = t_line -> next();
    }
    while (t_line != lines);
    return t_count;
}

// Whether a text has a zero width space or an Ethiopic wordspace. Few texts have,
// and it is quicker to look once than for each line
static bool OXTParagraphTextHasMarksInWords(OXTStringRef p_text)
{
	// (neither is in MacRoman, Latin 1 or Windows-1252)
	if (OXTStringIsNative(p_text))
		return false;

	const unichar_t *t_chars;
	t_chars = OXTStringGetCharPtr(p_text);
	uindex_t t_length;
	t_length = OXTStringGetLength(p_text);
	for(uindex_t i = 0; i < t_length; i++)
		if (t_chars[i] == 0x200B || t_chars[i] == 0x1361)
			return true;

	return false;
}

//reflow paragraph with wrapping
void OXTParagraph::flow(void)
{
	// MW-2008-03-24: [[ Bug 6194 ]] Make sure we clean the paragraph of broken blocks and empty
	//   blocks before we reflow - failing to do this causes strange effects when wrapping unicode
	//   text.
	defrag();

	// MW-2012-01-25: [[ ParaStyles ]] Compute the normal and first line layout width for
	//   wrapping purposes.
	int32_t pwidth, twidth;
    computelayoutwidths(pwidth, twidth);

    has_word_too_wide = false;
    has_marks_in_words = OXTParagraphTextHasMarksInWords(*m_text);

    // SN-2015-01-21: [[ Bug 14229 ]] We want to keep the former lines, to be able
    //  to update the dirtywidth of a newly empty line with the former line length.
    OXTLine *t_old_line;
    t_old_line = lines;
    lines = NULL;
    
    // Delete all existing lines and segments
    deletelines();
    
    // Initially, add all of the blocks to the one line (this segments them)
    OXTLine *lptr = new (nothrow) OXTLine(this);
    lptr->appendall(blocks, true);
    
    // Do the line wrapping
    do
    {
        // Add this line to the list of lines in this paragraph
        lptr->appendto(lines);
        
        // Do block fitting on this line and get back a line containing the
        // left-overs that would not fit into the line
        
        // (If there is no memory for more lines, this one has the rest of the text)
        bool t_is_last;
        t_is_last = !OXTOrTellScript(OXTMemoryHasRoom());

        // SN-2015-01-21: [[ Bug 14229 ]] We update the dirtywidth of the
        // the new line with the former line.
        OXTLine* t_leftover = NULL;
        if (!t_is_last)
            t_leftover = lptr->Fit(twidth);
        else
            lptr->NoFlowLayout();
        if (lptr->HasWordTooWide())
            has_word_too_wide = true;
        
        if (t_old_line != NULL)
        {
            OXTLine *t_line_to_remove;
            t_line_to_remove = t_old_line->remove(t_old_line);
            lptr -> takewidth(t_line_to_remove);
            delete t_line_to_remove;
        }
        
        lptr = t_leftover;
        
        // MW-2008-06-12: [[ Bug 6482 ]] Make sure we only take the firstIndent into account
		//   on the first line of the paragraph.
		twidth = pwidth;
    }
    while (lptr != NULL);
    
	state &= ~PS_LINES_NOT_SYNCHED;
}

//flow paragraph and don't wrap
void OXTParagraph::noflow(void)
{
	// MW-2008-04-01: [[ Bug ]] Calling clearzeros meant styling of empty 
	// selections didn't work.
	defrag();
	deletelines();
    lines = new (nothrow) OXTLine(this);
	lines->appendall(blocks, false);
    lines->NoFlowLayout();

	// MW-2012-02-10: [[ FixedTable ]] If there is a non-zero table width then
	//   use that as the line width.
	int32_t t_table_width;
	t_table_width = gettablewidth();
	if (t_table_width != 0)
		lines -> setwidth(t_table_width);

	state &= ~PS_LINES_NOT_SYNCHED;
}

// OXT-Beyond: this was a rectangle (getdirty), too small for a long paragraph.
//   Only its top and height were used, and its top was that of the text.
int32_t OXTParagraph::getdirtyheight(uint2 fixedheight)
{
    ensurelines();
    
	// MW-2012-01-08: [[ ParaStyles ]] Text starts after the spacing.
	int32_t y;
	y = computetopmargin();

	int32_t t_height;
	t_height = 0;

	OXTLine *lptr = lines;
	do
	{
		y = OXTMin(y + lptr->GetHeightInParagraph(fixedheight), (int32_t)kOXTFieldFarthestPlace);

		// SN-2014-08-25: [[ Bug 13263 ]] We want to have a height, even if the line is empty - that ensures
		//  that a line is redrawn when the last remaining char is deleted
		if (lptr == lines || lptr->getdirtywidth() != 0)
		{
			t_height = y;

			// MW-2012-01-08: [[ Paragraph Spacing ]] If on the last line, adjust for spacing after.
			if (lptr->next() == lines)
				t_height += computebottommargin();
		}

		lptr = lptr->next();
	}
	while (lptr != lines);

	return t_height;
}

void OXTParagraph::clean()
{
	if (lines == NULL)
		return;

	OXTLine *lptr = lines;
	do
	{
		lptr->clean();
		lptr = lptr->next();
	}
	while (lptr != lines);
}

void OXTParagraph::marklines(findex_t si, findex_t ei)
{
	if (lines == NULL || si == PARAGRAPH_MAX_LEN || ei == PARAGRAPH_MAX_LEN)
		return;

	if ((state & PS_LINES_NOT_SYNCHED) != 0)
		return;

	OXTLine *slptr = indextoline(si);
	OXTLine *elptr = indextoline(ei);
	while (slptr != elptr)
	{
		slptr->makedirty();
		slptr = slptr->next();
	}
	slptr->makedirty();
}

void OXTParagraph::getmaxline(int32_t &width, uint2 &aheight, uint2 &dheight)
{
	width = 0;
	aheight = dheight = 0;
	if (lines != NULL)
	{
		int32_t t_first_indent;
		t_first_indent = getfirstindent();

		OXTLine *lptr = lines;
		do
		{
			int32_t t_line_width;
			t_line_width = lptr -> getwidth();

			// MW-2012-03-16: [[ Bug 10001 ]] Adjust the line width to take into
			//   account any extra width added by first indent (-ve first indent
			//   widens non-first lines; +ve first indent widens first line).
			if (lines == lptr)
				t_line_width += OXTMax(0, t_first_indent);
			else
				t_line_width -= OXTMin(0, t_first_indent);

			width = OXTU_max(width, t_line_width);
			aheight = OXTU_max(aheight, OXTRealToInteger<uint16_t>(ceilf(lptr->GetAscent() + lptr->GetLeading())));
			dheight = OXTU_max(dheight, OXTRealToInteger<uint16_t>(ceilf(lptr->GetDescent())));
			lptr = lptr->next();
		}
		while (lptr != lines);
	}

	width += computeleftmargin() + computerightmargin();
}

int32_t OXTParagraph::getwidth() const
{
	int32_t t_width = 0;

	if (lines != NULL)
	{
		int32_t t_first_indent;
		t_first_indent = getfirstindent();

		OXTLine *lptr = lines;
		do
		{
			int32_t t_line_width;
			t_line_width = lptr -> getwidth();

			// MW-2012-03-16: [[ Bug 10001 ]] Adjust the line width to take into
			//   account any extra width added by first indent (-ve first indent
			//   widens non-first lines; +ve first indent widens first line).
			if (lines == lptr)
				t_line_width += OXTMax(0, t_first_indent);
			else
				t_line_width -= OXTMin(0, t_first_indent);

			t_width = OXTU_max(t_width, t_line_width);
			lptr = lptr->next();
		}
		while (lptr != lines);
	}

	t_width += computeleftmargin() + computerightmargin();

	return t_width;
}

int32_t OXTParagraph::getheight(uint2 fixedheight) const
{
	int32_t height = 0;

	// MW-2012-03-05: [[ HiddenText ]] If the paragraph is currently hidden, then it
	//   is of height 0.
	if (gethidden())
		return 0;

	// MW-2012-01-08: [[ ParaStyles ]] Height of paragraph includes spacing
	//   before.
	height += computetopmargin();

	if (lines != NULL)
	{
		OXTLine *lptr = lines;
		do
		{
			height = OXTMin(height + lptr->GetHeightInParagraph(fixedheight), (int32_t)kOXTFieldFarthestPlace);
			lptr = lptr->next();
		}
		while (lptr != lines);
	}

	// MW-2012-01-08: [[ ParaStyles ]] Height of paragraph includes spacing
	//   after.
	height += computebottommargin();

	// (A paragraph that overlaps the one beside it by more than its own height)
	return OXTMax(height, 0);
}

Boolean OXTParagraph::pageheight(uint2 fixedheight, uint2 &theight,
                                OXTLine *&lptr)
{
	ensurelines();
	if (lptr == NULL)
		lptr = lines;
    
    // FG-2014-12-03: [[ Bug 11688 ]] Hidden paragraphs have a zero height
    if (gethidden())
    {
        lptr = NULL;
        return True;
    }
    
    // SN-2014-09-17: [[ Bug 13462 ]] Added the space above and below each paragraph
    // FG-2014-11-03: [[ Bug 11688 ]] Take all of the top margin into account
    if (attrs != nil)
        theight = OXTU_max(((int32_t)theight) - computetopmargin(), 0);
    
	do
	{
        uint2 lheight = OXTRealToInteger<uint2>(fixedheight == 0 ? ceilf(lptr->GetHeight()) : fixedheight);
		if (lheight > theight)
			return False;
		theight -= lheight;
		lptr = lptr->next();
	}
	while (lptr != lines);
	lptr = NULL;
    
    // SN-2014-09-17: [[ Bug 13462 ]] Added the space above and below each paragraph.
    // There is no failure for this paragraph if only the space below does not fit in the field
    // FG-2014-12-03: [[ Bug 11688 ]] Take all of the bottom margin into account
    if (attrs != nil)
        theight = OXTU_max(((int32_t)theight) - computebottommargin(), 0);
    
	return True;
}

// JS-2013-05-15: [[ PageRanges ]] pagerange as variant of pageheight
// MW-2014-04-11: [[ Bug 12182 ]] Make sure we use uint4 for field indicies.
Boolean OXTParagraph::pagerange(uint2 fixedheight, uint2 &theight,
                               uint4 &tend, OXTLine *&lptr)
{
	ensurelines();
	if (lptr == NULL)
		lptr = lines;
    
    // SN-2014-09-17: [[ Bug 13462 ]] Added the space above and below each paragraph
    // FG-2014-12-03: [[ Bug 11688 ]] Hidden paragraphs have a zero height
    if (gethidden())
    {
        lptr = NULL;
        return True;
    }
    
    // FG-2014-11-03: [[ Bug 11688 ]] Take all of the top margin into account
    if (attrs != nil)
        theight = OXTU_max(((int32_t)theight) - computetopmargin(), 0);
    
	do
	{
		uint2 lheight = OXTRealToInteger<uint2>(fixedheight == 0 ? ceilf(lptr->GetHeight()) : fixedheight);
		if (lheight > theight)
			return False;
		theight -= lheight;
        findex_t li, ll;
        lptr->GetRange(li, ll);
        tend += ll;
		lptr = lptr->next();
	}
	while (lptr != lines);
	lptr = NULL;
    
    // SN-2014-09-17: [[ Bug 13462 ]] Added the space above and below each paragraph.
    // There is no failure for this paragraph if only the space below does not fit in the field
    // FG-2014-12-03: [[ Bug 11688 ]] Take all of the bottom margin into account
    if (attrs != nil)
        theight = OXTU_max(((int32_t)theight) - computebottommargin(), 0);
    
	return True;
}

void OXTParagraph::pagerest(uint2 fixedheight, OXTLine *firstline, uint4 &r_height, uint4 &r_length)
{
	coord_t t_height;
	t_height = firstline == NULL ? computetopmargin() : 0;
	r_length = 0;

	OXTLine *lptr;
	lptr = firstline == NULL ? lines : firstline;
	do
	{
		t_height += fixedheight == 0 ? ceilf(lptr -> GetHeight()) : fixedheight;
		findex_t t_index, t_line_length;
		lptr -> GetRange(t_index, t_line_length);
		r_length += t_line_length;
		lptr = lptr -> next();
	}
	while (lptr != lines);

	r_height = OXTRealToInteger<uint4>(t_height + computebottommargin());
}

// The part of the range that is in the line that it begins in. (OXT-Beyond: both of these
// asked whether the line begins behind the place, and not before it. So they went on to
// the next line or found none, and the window of an input method opened at the start of
// the paragraph)
void OXTParagraph::restricttoline(findex_t& si, findex_t& ei)
{
	findex_t i, l;
	indextoline(si) -> GetRange(i, l);
	si = OXTMax(si, i);
	ei = OXTMax(si, OXTMin(ei, i + l));
}

int32_t OXTParagraph::heightoflinewithindex(findex_t si, uint2 fixedheight)
{
	return indextoline(si) -> GetHeightInParagraph(fixedheight);
}

////////////////////////////////////////////////////////////////////////////////

int32_t OXTParagraph::getlistindent(void) const
{
	if (attrs != nil && (attrs -> flags & PA_HAS_LIST_INDENT) != 0)
		return OXTAbs(attrs -> first_indent);

    // MM-2014-04-16: [[ Bug 11964 ]] Pass through the transform of the stack to make sure the measurment is correct for scaled text.
    return 8 * OXTFontMeasureText(parent -> getfontref(), OXTSTR(" "), parent -> getstack() -> getdevicetransform());
}

int32_t OXTParagraph::getlistlabelwidth(void) const
{
	if (attrs != nil && (attrs -> flags & PA_HAS_FIRST_INDENT) != 0)
		return OXTMax(-attrs -> first_indent, 0);

	return getlistindent();
}

void OXTParagraph::computelayoutwidths(int32_t& r_normal_line, int32_t& r_first_line) const
{
	int32_t t_left_margin, t_right_margin;
	t_left_margin = computeleftmargin();
	t_right_margin = computerightmargin();
	if (getliststyle() != kOXTParagraphListStyleNone)
	{
		r_normal_line = OXTMax(parent -> getlayoutwidth() - t_left_margin - t_right_margin - getlistlabelwidth(), 1);
		r_first_line = r_normal_line;
	}
	else
	{
		int32_t t_first_indent;
		t_first_indent = getfirstindent();

		r_first_line = OXTMax(parent -> getlayoutwidth() - t_left_margin - t_right_margin - OXTMax(t_first_indent, 0), 1);
		r_normal_line = OXTMax(parent -> getlayoutwidth() - t_left_margin - t_right_margin + OXTMin(t_first_indent, 0), 1);
	}
}

int32_t OXTParagraph::computeleftmargin(void) const
{
	int32_t t_left_margin;
	if (getliststyle() != kOXTParagraphListStyleNone)
	{
		int32_t t_list_offset;
		if (attrs != nil && ((attrs -> flags & PA_HAS_FIRST_INDENT) != 0))
			t_list_offset = OXTMin(attrs -> first_indent, 0);
		else
			t_list_offset = getlistindent() * getlistdepth();

		t_left_margin = getleftindent() + t_list_offset;
	}
	else
		t_left_margin = OXTMin(getleftindent(), getleftindent() + getfirstindent());

	// MW-2012-02-09: [[ ParaStyles ]] Adjust the margin for any padding.
	// MW-2012-03-19: [[ Bug 10069 ]] Use the horizontal padding here.
	t_left_margin += getborderwidth() + gethpadding();

	return t_left_margin;
}

int32_t OXTParagraph::computerightmargin(void) const
{
	// MW-2012-02-09: [[ ParaStyles ]] Adjust the margin for any padding.
	// MW-2012-03-19: [[ Bug 10069 ]] Use the horizontal padding here.
	return getrightindent() + getborderwidth() + gethpadding();
}

int32_t OXTParagraph::computetopmargin(void) const
{
	// MW-2012-02-09: [[ ParaStyles ]] Adjust the margin for any padding.
	// MW-2012-03-19: [[ Bug 10069 ]] Use the vertical padding here.
	return getspaceabove() + computetopborder() + getvpadding();
}

int32_t OXTParagraph::computebottommargin(void) const
{
	// MW-2012-02-09: [[ ParaStyles ]] Adjust the margin for any padding.
	// MW-2012-03-19: [[ Bug 10069 ]] Use the vertical padding here.
	return computebottomborder() + getspacebelow() + getvpadding();
}

bool OXTParagraph::elidetopborder(void) const
{
	if (getspaceabove() == 0 &&
		this != parent -> getparagraphs() &&
		prev() -> getspacebelow() == 0 &&
		prev() -> getborderwidth() == getborderwidth() &&
		prev() -> gethgrid())
		return true;

	return false;
}

bool OXTParagraph::elidebottomborder(void) const
{
	// MW-2012-03-15: [[ Bug 10069 ]] If the next para has hgrid and the parent
	//   doesn't then we must not elide as otherwise the grid line will not draw.
	if (getspacebelow() == 0 &&
		this != parent -> getparagraphs() -> prev() &&
		next() -> getspaceabove() == 0 &&
		next() -> getborderwidth() == getborderwidth() &&
		next() -> gethgrid() && parent -> getflag(F_HGRID) == False)
		return true;

	return false;
}

int32_t OXTParagraph::computetopborder(void) const
{
	int32_t t_border;
	t_border = getborderwidth();
	if (gethgrid())
	{
		if (elidetopborder())
		{
			if (!parent -> getflag(F_FIXED_HEIGHT))
				return 1;
			return 0;
		}

		if (!parent -> getflag(F_FIXED_HEIGHT))
			t_border = OXTMax(t_border, 1);
	}

	return t_border;
}

int32_t OXTParagraph::computebottomborder(void) const
{
	int32_t t_border;
	t_border = getborderwidth();
	if (gethgrid())
	{
		if (elidebottomborder())
			return 0;

		if (!parent -> getflag(F_FIXED_HEIGHT))
			t_border = OXTMax(t_border, 1);
	}

	return t_border;
}

void OXTParagraph::computerects(int32_t x, int32_t y, int32_t p_layout_width, int32_t p_pg_width, int32_t p_pg_height, OXTRectangle32& r_outer, OXTRectangle32& r_inner) const
{
	int32_t t_left_margin, t_right_margin, t_top_margin, t_bottom_margin;
	t_left_margin = computeleftmargin();
	t_right_margin = computerightmargin();
	t_top_margin = computetopmargin();
	t_bottom_margin = computebottommargin();

	r_inner . x = x + t_left_margin;
	r_inner . width = OXTMax(p_layout_width, p_pg_width) - t_left_margin - t_right_margin;
	r_inner . y = y + t_top_margin;
	r_inner . height = p_pg_height - t_top_margin - t_bottom_margin;

	r_outer = r_inner;
	r_outer . x -= getborderwidth();
	r_outer . width += 2 * getborderwidth();

	int32_t t_top_border, t_bottom_border;
	t_top_border = computetopborder();
	t_bottom_border = computebottomborder();

	// MW-2012-02-09: [[ ParaStyles ]] The inner rect includes padding, so remove it to
	//   compute outer rect.
	// MW-2012-03-19: [[ Bug 10069 ]] Use the appropriate h/v padding to reduce the rect.
	r_outer . x -= gethpadding();
	r_outer . width += 2 * gethpadding();
	r_outer . y -= getvpadding();
	r_outer . height += 2 * getvpadding();

	r_outer . y -= t_top_border;
	r_outer . height += t_top_border;
	r_outer . height += t_bottom_border;

	// MW-2012-02-16: [[ Bug 10001 ]] Adjust for alignment in the case that the paragraph
	//   is too wide.
	int32_t t_total_width;
	t_total_width = r_inner . width + t_left_margin + t_right_margin;
	if (t_total_width > p_layout_width)
	{
		int32_t t_offset = 0;
		switch(gettextalign())
		{
		case kOXTParagraphTextAlignLeft:
		case kOXTParagraphTextAlignJustify:
			t_offset = 0;
			break;
		case kOXTParagraphTextAlignCenter:
			t_offset = (p_layout_width - t_total_width) / 2;
			break;
		case kOXTParagraphTextAlignRight:
			t_offset = p_layout_width - t_total_width;
			break;
		default:
			{ OXTUnreachable(); return; }
		}
		r_inner . x += t_offset;
		r_outer . x += t_offset;
	}
}

void OXTParagraph::adjustrectsfortable(OXTRectangle32& x_inner_rect, OXTRectangle32& x_outer_rect)
{
	// MW-2012-02-10: [[ FixedTable ]] Check to see if this paragraph is a fixed
	//   width table.
	int32_t t_table_width;
	t_table_width = gettablewidth();
	
	// MW-2012-02-10: [[ FixedTable ]] If we are in fixed table mode then adjust the
	//   rects appropriately to take this into account.
	if (t_table_width != 0)
	{
		ensurelines();
		int32_t t_offset;
		t_offset = computelineinneroffset(x_inner_rect . width, lines);
		x_outer_rect . width = t_table_width + (x_outer_rect . width - x_inner_rect . width);
		x_outer_rect . x += t_offset;
		x_inner_rect . x += t_offset;
		x_inner_rect . width = t_table_width;
	}
}

// This method computes the offset from the left-hand margin of the field to the left of
// the paragraph. It also returns the (minimal) textwidth of the paragraph.
void OXTParagraph::computeparaoffsetandwidth(int32_t& r_offset, int32_t& r_width) const
{
	int32_t t_layout_width, t_para_width;
	t_layout_width = parent -> getlayoutwidth();
	t_para_width = getwidth();

    int32_t t_offset = 0;
	if (getdontwrap())
	{
		switch(gettextalign())
		{
		case kOXTParagraphTextAlignLeft:
		case kOXTParagraphTextAlignJustify:
			t_offset = 0;
			break;
		case kOXTParagraphTextAlignCenter:
			t_offset = (t_layout_width - t_para_width) / 2;
			break;
		case kOXTParagraphTextAlignRight:
			t_offset = t_layout_width - t_para_width;
			break;
		}
	}
	else
		t_offset = 0;
    
	r_offset = t_offset;
	r_width = t_para_width;
}

// This method computes the offset from the left-hand margin of the field to the
// left of the inner paragraph box. It also returns the width of the paragraph box.
void OXTParagraph::computeboxoffsetandwidth(int32_t& r_offset, int32_t& r_width) const
{
	OXTRectangle32 t_outer, t_inner;
	computerects(0, 0, parent -> getlayoutwidth(), getwidth(), 0, t_outer, t_inner);
	r_offset = t_inner . x;
	r_width = t_inner . width;
}

// This method computes the offset from the leftmargin of the given line in this
// paragraph.
int32_t OXTParagraph::computelineoffset(OXTLine *p_line) const
{
	int32_t t_box_offset, t_box_width;
	computeboxoffsetandwidth(t_box_offset, t_box_width);
	return t_box_offset + computelineinneroffset(t_box_width, p_line);
}

// This method computes the offset of the given line from the left (inside) edge
// of the paragrahp box, assuming the box is layout_width wide.
int32_t OXTParagraph::computelineinneroffset(int32_t p_layout_width, OXTLine *p_line) const
{
	int32_t t_offset;
	t_offset = 0;

	int32_t t_line_width;
	t_line_width = p_line -> getwidth();
	if (getliststyle() != kOXTParagraphListStyleNone)
	{
		t_offset += getlistlabelwidth();
		p_layout_width -= getlistlabelwidth();
	}
	else
	{
		int32_t t_first_indent;
		t_first_indent = getfirstindent();

		if (t_first_indent < 0)
		{
			if (p_line != lines)
			{
				p_layout_width -= -t_first_indent;
				t_offset += -t_first_indent;
			}
		}
		else if (t_first_indent > 0)
		{
			if (p_line == lines)
			{
				p_layout_width -= t_first_indent;
				t_offset += t_first_indent;
			}
		}
	}


    // FG-2014-05-06: [[ TabAlignments ]]
    // Lines now handle offsets themselves unless they are non-flowed
    if (getdontwrap())
    {
        if (p_layout_width > t_line_width)
            switch(gettextalign())
            {
            case kOXTParagraphTextAlignLeft:
            case kOXTParagraphTextAlignJustify:
                break;
            case kOXTParagraphTextAlignCenter:
                t_offset += (p_layout_width - t_line_width) / 2;
                break;
            case kOXTParagraphTextAlignRight:
                t_offset += p_layout_width - t_line_width;
                break;
            }
    }
    else
    {
           t_offset += p_line->GetLineOffset(); 

		// OXT-Beyond: the line's own offset is from the left of the width that
		// the text wraps at. A word that is wider than that makes the box of
		// the paragraph wider, and computerects moves the box to the left with
		// all the lines in it (centred text by half of what is too much). So
		// every line went that way twice: right-aligned text left the right
		// edge as soon as a word was too long, and went out of sight.
		// (Spaces at the end of a line can make it a little too wide as well,
		// in any text. Those lines stand where they always did.)
		if (has_word_too_wide && !getvgrid())
		{
			int32_t t_normal_width, t_first_width, t_excess;
			computelayoutwidths(t_normal_width, t_first_width);
			t_excess = OXTMax(p_layout_width - (p_line == lines ? t_first_width : t_normal_width), 0);
			if (gettextalign() == kOXTParagraphTextAlignCenter)
				t_offset += t_excess / 2;
			else if (gettextalign() == kOXTParagraphTextAlignRight)
				t_offset += t_excess;
		}
    }

	return t_offset;
}

void OXTParagraph::computelistindex(OXTParagraph *sentinal, uint32_t& r_index)
{
	// MW-2012-11-13: [[ ParaListIndex ]] If we have a list index, then use that.
	if (haslistindex())
	{
		r_index = getlistindex();
		return;
	}

	uint32_t t_list_style, t_list_depth;
	t_list_style = getliststyle();
	t_list_depth = getlistdepth();

	uint32_t t_index;
	t_index = 1;
	for(OXTParagraph *t_para = prev(); t_para != sentinal; t_para = t_para -> prev())
	{
		uint32_t t_other_list_style, t_other_list_depth;
		t_other_list_style = t_para -> getliststyle();
		t_other_list_depth = t_para -> getlistdepth();

		// If the other paragraph has no liststyle we are done.
		if (t_other_list_style == kOXTParagraphListStyleNone)
			break;

		// If the other list style is skip and of the same depth, continue.
		if (t_other_list_style == kOXTParagraphListStyleSkip && t_other_list_depth == t_list_depth)
			continue;

		// If other list depth is greater, we skip over.
		if (t_other_list_depth > t_list_depth)
			continue;

		// If other list style is not equal to this or has lesser depth, we are done.
		if (t_other_list_style != t_list_style || t_other_list_depth < t_list_depth)
			break;

		// MW-2012-11-13: [[ ParaListIndex ]] If the other paragraph has a list index then
		//   take that + 1.
		if (t_para -> haslistindex())
		{
			t_index += t_para -> getlistindex();
			break;
		}

		// Otherwise its a list of same depth and type, so increment index.
		t_index += 1;
	}

	r_index = t_index;
}

void OXTParagraph::computeliststyleindex(OXTParagraph *sentinal, char r_index_buffer[PG_MAX_INDEX_SIZE], const char*& r_string, uint32_t& r_length)
{
	uint32_t t_list_style;
	t_list_style = getliststyle();

	uint32_t t_index;
	computelistindex(sentinal, t_index);

	// MW-2012-02-21: [[ FieldExport ]] Use a common method to format the list label.
	formatliststyleindex(t_list_style, t_index, r_index_buffer, r_string, r_length);
}

// MW-2012-02-21: [[ FieldExport ]] This method returns the appropriate bullet char
//   for the given style, taking into account whether the target is unicode or not.
uint32_t OXTParagraph::getliststylebullet(uint32_t p_list_style, bool p_as_unicode)
{
	if (p_as_unicode)
		return (p_list_style == kOXTParagraphListStyleDisc ? 0x2022 : (p_list_style == kOXTParagraphListStyleCircle ? 0x25E6 : 0x25AA));
	
#ifdef _MACOSX
	return 0xA5;
#else
	return 0x95;
#endif
}

// MW-2012-02-21: [[ FieldExport ]] This method formats a paragarph number based on
//   the given list style.
void OXTParagraph::formatliststyleindex(uint32_t p_list_style, uint32_t p_index, char r_index_buffer[PG_MAX_INDEX_SIZE], const char*& r_string, uint32_t& r_length)
{
	if (p_list_style == kOXTParagraphListStyleNumeric)
	{
		snprintf(r_index_buffer, PG_MAX_INDEX_SIZE, "%d.", p_index);
		r_string = r_index_buffer;
	}
	else if (p_list_style == kOXTParagraphListStyleLowerCase || p_list_style == kOXTParagraphListStyleUpperCase)
	{
		// Base character depends on case
		char t_base;
		t_base = (p_list_style == kOXTParagraphListStyleLowerCase) ? 'a' : 'A';

		// Start at the end of the buffer and work backwards.
		char *t_buffer;
		t_buffer = r_index_buffer + U4L;
		t_buffer[1] = '\0';
		*t_buffer = '.';
		while(p_index != 0)
		{
			// OXT-Beyond: there is no letter for 0, so one is taken off for each
			//   letter. Without that, "az." came after "y.", and "bz." after "ay."
			//   (inherited from LiveCode).
			p_index -= 1;
			t_buffer -= 1;
			*t_buffer = t_base + (p_index % 26);
			p_index /= 26;
		}

		r_string = t_buffer;
	}
	else
	{
		// Significant values have specific numeral sequences. As roman numerals
		// are additive we simply subtract each in turn until we reach zero.
		static uint32_t s_values[] = { 1000, 900, 500, 400, 100, 90, 50, 40, 10, 9, 5, 4, 1 };
		static const char *s_ucase_numerals[] = { "M", "CM", "D", "CD", "C", "XC", "L", "XL", "X", "IX", "V", "IV", "I" };
		static const char *s_lcase_numerals[] = { "m", "cm", "d", "cd", "c", "xc", "l", "xl", "x", "ix", "v", "iv", "i" };
		
		// Maximum value allowed is 4000
		if (p_index > 4000)
			p_index = 4000;

		// Choose the correct case
		const char **t_numerals;
		t_numerals = (p_list_style == kOXTParagraphListStyleLowerRoman ? s_lcase_numerals : s_ucase_numerals);

		// Now build the string
		char *t_buffer;
		t_buffer = r_index_buffer;
		for(uint32_t i = 0; i < 13; i++)
		{
			while(p_index >= s_values[i])
			{
				p_index -= s_values[i];
				strcpy(t_buffer, t_numerals[i]);
				t_buffer += strlen(t_buffer);
			}
		}

		t_buffer[0] = '.';
		t_buffer[1] = '\0';
		r_string = r_index_buffer;
	}

	r_length = OXTCStringLength(r_string);
}

////////////////////////////////////////////////////////////////////////////////

#define IMAGE_BLOCK_LEADING  2

// (fit asks this for each character, so it is not to be a call)
static inline bool OXTUnicodeCanBreakBetween(uint2 x, uint2 y)
{
	// MW-2013-12-19: [[ Bug 11606 ]] We only check for breaks between chars and spaces
	//   where the space follows the char. This is because a break will consume all space
	//   chars after it thus we want to measure up to but not including the spaces.
	bool t_x_isspace, t_y_isspace;
    // AL-2014-09-03: [[ Bug 13332 ]] Don't break before a non-breaking space
    t_x_isspace = OXTUnicodeIsWhitespace(x);
    t_y_isspace = y != 0x00A0 && OXTUnicodeIsWhitespace(y);

	if (t_x_isspace && t_y_isspace)
		return false;
	if (t_y_isspace)
		return true;

	bool t_xid;
	t_xid = OXTUnicodeCodepointIsIdeographic(x);
	
	bool t_yid;
	t_yid = OXTUnicodeCodepointIsIdeographic(y);
	
	if (!t_xid && !t_yid)
		return false;

	bool t_prohibit_break_after_x;
	t_prohibit_break_after_x = (OXTUnicodeCodepointGetBreakClass(x) & 2) != 0;
	
	bool t_prohibit_break_before_y;
	t_prohibit_break_before_y = (OXTUnicodeCodepointGetBreakClass(y) & 1) != 0;
	
	return !t_prohibit_break_after_x && !t_prohibit_break_before_y;
}

bool OXTBlock::fit(coord_t x, coord_t maxwidth, findex_t& r_break_index, bool& r_break_fits)
{
	// If the block of zero length, then it can't be broken and must be kept with previous blocks.
	if (m_size == 0)
	{
		if (next() != parent -> getblocks())
			r_break_fits = false;
		else
			r_break_fits = true;
		r_break_index = m_index;
		return true;
	}
			
	if ((flags & F_HAS_IMAGE) && atts -> image != NULL)
	{
		r_break_index = m_index + m_size;
		r_break_fits = getwidth(NULL, x) <= maxwidth;
		return r_break_fits;
	}

	// Fetch the first character of the next block
	codepoint_t t_next_block_char;
	OXTBlock *t_next_block;
	t_next_block = next();
	if (t_next_block != parent -> getblocks())
	{
		if (t_next_block -> GetLength() == 0)
			t_next_block_char = CODEPOINT_NONE-1;
		else
			t_next_block_char = parent->GetCodepointAtIndex(t_next_block -> m_index);
	}
	else
		t_next_block_char = CODEPOINT_NONE;

    // FG-2013-10-21 [[ Field speedups ]]
    // Previously, we used to calculate the length of the entire block here in order
    // to determine if splitting was required. Unfortunately, this tends to bypass
    // the text layout cache resulting in very slow laying out now that the "proper"
    // Unicode text layout APIs are in use.
    //
    // Now, all text is laid out word-at-a-time.
	
	// We don't completely fit within maxwidth, so compute the last break point in
	// the block by measuring
	// MW-2013-12-19: [[ Bug 11606 ]] Track the width of the text within the block as a float
	//   but use the integer width to break. This ensures measure(a & b) == measure(a) + measure(b)
	//   (otherwise you get drift as the accumulated width the block calculates is different
	//    from the width of the text that is drawn). 

	coord_t t_width_float;
	t_width_float = 0;

	findex_t i;
	i = m_index;
	
	codepoint_t t_next_char;
	t_next_char = parent->GetCodepointAtIndex(i);
	
	findex_t t_break_index;
	t_break_index = m_index;

	bool t_can_fit;
	t_can_fit = false;
	
	// MW-2013-08-01: [[ Bug 10932 ]] Optimized loop only measuring between potential break
	//   points, rather than char by char.
    bool t_whole_block;
    t_whole_block = false;
	while(i < m_index + m_size)
	{
		findex_t initial_i;
		initial_i = i;
		
		bool t_can_break;
		t_can_break = false;
		
		codepoint_t t_this_char;
        bool t_end_of_block;
        t_end_of_block = false;
        
        // If this is the first block of a segment that was created by a tab,
        // we can use the first position in the block as a break position,
        // unless this is the first segment on a line.
        if (!t_can_fit
            && this == segment->GetFirstBlock()
            && i == m_index
            && segment->GetParent()->GetFirstSegment() != segment
            && parent->GetCodepointAtIndex(i - 1) == '\t')
        {
            t_can_fit = t_can_break = true;
        }
        else
        {
            while(i < m_index + m_size)
            {
                t_this_char = t_next_char;
                
                i = parent->IncrementIndex(i);
            
                if (i < m_index + m_size)
                    t_next_char = parent->GetCodepointAtIndex(i);
                else
                {
                    t_next_char = t_next_block_char;
                    t_end_of_block = true;
                }
                
                if (t_next_char == CODEPOINT_NONE ||
                    OXTUnicodeCanBreakBetween(t_this_char, t_next_char))
                {
                    t_can_break = true;
                    break;
                }
            }
		}

		// MW-2013-11-07: [[ Bug 11393 ]] Previous per-platform implementations all fold into the optimized
		//   case now (previously iOS / Windows printer were measuring break by break, which is what we do
		//   generally now).
        // FG-2014-04-30: [[ TabAlignments ]] Blocks no longer contain tabs
		/*if (t_this_char == '\t')
		{
			twidth += gettabwidth(x + twidth, initial_i);
			twidth_float = (OXTGFloat)twidth;

			t_last_break_width = twidth;
			t_last_break_i = i;
		}
		else*/
        {
            OXTRange t_range;
            t_range = OXTRangeMakeMinMax(initial_i, i);
            // MM-2014-04-16: [[ Bug 11964 ]] Pass through the transform of the stack to make sure the measurment is correct for scaled text.
            t_width_float += OXTFontMeasureTextSubstringFloat(m_font,  parent->GetInternalStringRef(), t_range, parent -> getparent() -> getstack() -> getdevicetransform());
        }
        
		if (t_can_fit && t_width_float > maxwidth)
			break;

		if (t_can_break)
			t_break_index = i;

        if (t_width_float <= maxwidth)
        {
            t_can_fit = true;
            t_whole_block = t_end_of_block;
        }

		if (t_width_float >= maxwidth)
			break;
	}

	// We now have a suitable break point in t_break_index. This could be index if
	// there are none in the block. We now loop forward until we get to the end of
	// any suitable run of spaces.
	while(t_break_index < m_index + m_size && parent->TextIsWordBreak(parent->GetCodepointAtIndex(t_break_index)))
		t_break_index = parent->IncrementIndex(t_break_index);

	r_break_fits = t_can_fit;
	r_break_index = t_break_index;
	
    // If we found a break, was it before the end of the block?
    return t_whole_block;
}

OXTBlock::MarkFit OXTBlock::fitmark(coord_t p_max_width, findex_t p_index)
{
	coord_t t_width;
	t_width = OXTFontMeasureTextSubstringFloat(m_font, parent -> GetInternalStringRef(), OXTRangeMakeMinMax(m_index, p_index), parent -> getparent() -> getstack() -> getdevicetransform());
	if (t_width <= p_max_width)
		return kMarkFits;
	if (t_width <= p_max_width + 2 * (OXTFontGetAscent(m_font) + OXTFontGetDescent(m_font)))
		return kMarkTooWide;
	return kMarkFarTooWide;
}

bool OXTBlock::fitinword(coord_t p_max_width, findex_t p_end, bool p_at_end, findex_t& r_break_index)
{
	if ((flags & F_HAS_IMAGE) && atts -> image != NULL)
		return false;

	bool t_found;
	t_found = false;

	findex_t t_index, t_end;
	t_index = m_index;
	t_end = m_index + m_size;
	while(t_index < t_end && t_index < p_end)
	{
		codepoint_t t_char;
		t_char = parent -> GetCodepointAtIndex(t_index);
		t_index = parent -> IncrementIndex(t_index);
		if ((t_char != 0x200B && t_char != 0x1361) || (t_index >= t_end && !p_at_end))
			continue;

		MarkFit t_fit;
		t_fit = fitmark(p_max_width, t_index);
		if (t_fit == kMarkFarTooWide)
			break;

		if (t_fit == kMarkFits)
		{
			r_break_index = t_index;
			t_found = true;
		}
	}

	return t_found;
}

OXTBlock::WordEnd OXTBlock::followword(coord_t p_max_width, findex_t& x_break_index, bool& x_found)
{
	if ((flags & F_HAS_IMAGE) && atts -> image != NULL)
		return kWordEnded;

	// Spaces that begin a block can end a line, even where a word goes on behind
	// them: fit has them as a place to break if it finds no other in the block
	if (m_size != 0 && parent -> TextIsWordBreak(parent -> GetCodepointAtIndex(m_index)))
		return kWordEnded;

	findex_t t_index, t_end;
	t_index = m_index;
	t_end = m_index + m_size;
	while(t_index < t_end)
	{
		codepoint_t t_char;
		t_char = parent -> GetCodepointAtIndex(t_index);
		t_index = parent -> IncrementIndex(t_index);
		if (t_char == 0x200B || t_char == 0x1361)
		{
			MarkFit t_fit;
			t_fit = fitmark(p_max_width, t_index);
			if (t_fit == kMarkFarTooWide)
				return kWordTooWide;

			if (t_fit == kMarkFits)
			{
				x_break_index = t_index;
				x_found = true;
			}
		}

		// As fit has it: what stands behind the last character of the block is
		// the first one of the next, if there is one
		if (t_index >= t_end)
		{
			OXTBlock *t_next;
			t_next = next();
			if (t_next == parent -> getblocks() || t_next -> GetLength() == 0)
				return kWordEnded;
		}
		if (OXTUnicodeCanBreakBetween(t_char, parent -> GetCodepointAtIndex(t_index < t_end ? t_index : next() -> m_index)))
			return kWordEnded;
	}

	return kWordGoesOn;
}

static int32_t OXTBlockGetJoining(codepoint_t p_codepoint)
{
	// (nothing below the first marks is joined)
	if (p_codepoint < 0x0300)
		return kOXTUnicodeJoiningNone;
	return OXTUnicodeGetIntegerProperty(p_codepoint, kOXTUnicodePropertyJoiningType);
}

bool OXTBlock::isjoinedat(findex_t p_index)
{
	if (p_index <= m_index || p_index >= m_index + m_size)
		return false;

	int32_t t_after = kOXTUnicodeJoiningTransparent;
	for (findex_t i = p_index; i < m_index + m_size && t_after == kOXTUnicodeJoiningTransparent; i = parent -> IncrementIndex(i))
		t_after = OXTBlockGetJoining(parent -> GetCodepointAtIndex(i));
	if (t_after != kOXTUnicodeJoiningCausing && t_after != kOXTUnicodeJoiningDual && t_after != kOXTUnicodeJoiningRight)
		return false;

	int32_t t_before = kOXTUnicodeJoiningTransparent;
	for (findex_t i = p_index; i > m_index && t_before == kOXTUnicodeJoiningTransparent; )
	{
		i = parent -> DecrementIndex(i);
		t_before = OXTBlockGetJoining(parent -> GetCodepointAtIndex(i));
	}
	return t_before == kOXTUnicodeJoiningCausing || t_before == kOXTUnicodeJoiningDual || t_before == kOXTUnicodeJoiningLeft;
}

// OXT-Beyond: A letter that is joined to the next one has another form there than alone, and
//   another width. The text up to it was measured as if it ended with that letter, so in
//   Arabic the places of the letters were not those where they are drawn: a click in the
//   middle of a letter put the insertion point beside another (inherited from LiveCode).
//   A ZERO WIDTH JOINER in the place of the letter on the other side gives each side the
//   form that it has in the word. Where a font has one sign for both letters, as for lam
//   and alef, or sets them closer together, each has its share of the width.
coord_t OXTBlock::getjoinedwidth(findex_t p_from, findex_t p_to)
{
	const codepoint_t kZeroWidthJoiner = 0x200D;

	// The joined letters that these two are among, and the marks on them
	findex_t t_start, t_end;
	t_start = parent -> DecrementIndex(p_to);
	while (t_start > p_from &&
	       (isjoinedat(t_start) || OXTBlockGetJoining(parent -> GetCodepointAtIndex(t_start)) == kOXTUnicodeJoiningTransparent))
		t_start = parent -> DecrementIndex(t_start);
	t_end = parent -> IncrementIndex(p_to);
	while (t_end < m_index + m_size &&
	       (isjoinedat(t_end) || OXTBlockGetJoining(parent -> GetCodepointAtIndex(t_end)) == kOXTUnicodeJoiningTransparent))
		t_end = parent -> IncrementIndex(t_end);

	OXTStringRef t_text = parent -> GetInternalStringRef();
	OXTGAffineTransform t_transform = parent -> getparent() -> getstack() -> getdevicetransform();
	coord_t t_before, t_with;
	t_before = OXTFontMeasureTextSubstringFloat(m_font, t_text, OXTRangeMakeMinMax(p_from, t_start), t_transform);
	t_with = OXTFontMeasureTextSubstringFloat(m_font, t_text, OXTRangeMakeMinMax(p_from, t_end), t_transform);

	OXTAutoStringRef t_first_text, t_second_text;
	if (!OXTStringCreateMutable(0, &t_first_text) ||
	    !OXTStringAppendSubstring(*t_first_text, t_text, OXTRangeMakeMinMax(t_start, p_to)) ||
	    !OXTStringAppendCodepoint(*t_first_text, kZeroWidthJoiner) ||
	    !OXTStringCreateMutable(0, &t_second_text) ||
	    !OXTStringAppendCodepoint(*t_second_text, kZeroWidthJoiner) ||
	    !OXTStringAppendSubstring(*t_second_text, t_text, OXTRangeMakeMinMax(p_to, t_end)))
		return t_with;

	coord_t t_first, t_second;
	t_first = OXTFontMeasureTextFloat(m_font, *t_first_text, t_transform);
	t_second = OXTFontMeasureTextFloat(m_font, *t_second_text, t_transform);
	if (t_first + t_second <= 0)
		return t_with;
	return t_before + (t_with - t_before) * t_first / (t_first + t_second);
}

coord_t OXTBlock::getsubwidth(OXTDC *dc, coord_t x /* IGNORED */, findex_t i, findex_t l)
{
	if (l == 0)
		return 0;
	if (flags & F_HAS_IMAGE && atts->image != NULL)
		return atts->image->getrect().width;
	else
	{
		findex_t sptr = i;
        
		// MW-2012-02-12: [[ Bug 10662 ]] If the last char is a VTAB then ignore it.
        if (parent->TextIsLineBreak(parent->GetCodepointAtIndex(sptr + l - 1)))
			l--;
        
        // AL-2014-07-18: [[ Bug 12828 ]] If the last char is a tab character then ignore it.
        // SN-2014-07-24: [[ Bug 12948 ]] Fix for the crash (negative length possible)
        if (l && parent->GetCodepointAtIndex(sptr + l - 1) == '\t')
			l--;

		// MW-2012-08-29: [[ Bug 10325 ]] Use 32-bit int to compute the width, then clamp
		//   to 65535 - this means that we force wrapping when the line is too long.
		// MW-2013-08-08: [[ Bug 10654 ]] Make sure we use a signed integer here, otherwise
		//   we get incorrect clamping when converted to unsigned.
        // FG-2014-04-30: [[ TabAlignments ]] Blocks no longer contain tabs
		coord_t twidth = 0;
		/*if (flags & F_HAS_TAB)
		{
			uindex_t eptr;
			while (OXTStringFirstIndexOfChar(parent->GetInternalStringRef(), '\t', sptr, kOXTStringOptionCompareExact, eptr))
			{
				// Break if we've gone past the end of this block
                if (eptr >= i + t_length)
					break;
				
				OXTRange t_range;
				t_range = OXTRangeMakeMinMax(sptr, eptr);
                // MM-2014-04-16: [[ Bug 11964 ]] Pass through the transform of the stack to make sure the measurment is correct for scaled text.
                twidth += OXTFontMeasureTextSubstringFloat(m_font, parent->GetInternalStringRef(), t_range, parent -> getparent() -> getstack() -> getdevicetransform());

				twidth += gettabwidth(x + twidth, eptr);

				// Adjust for the tab character.
				eptr = parent->IncrementIndex(eptr);
				findex_t sl = eptr - sptr;

				sptr += sl;
				l -= sl;
			}
		}*/
		if (isjoinedat(sptr + l))
			return twidth + getjoinedwidth(sptr, sptr + l);

		OXTRange t_range;
		t_range = OXTRangeMake(sptr, l);
        // MM-2014-04-16: [[ Bug 11964 ]] Pass through the transform of the stack to make sure the measurment is correct for scaled text.
        return twidth + OXTFontMeasureTextSubstringFloat(m_font, parent->GetInternalStringRef(), t_range, parent -> getparent() -> getstack() -> getdevicetransform());
	}
}

coord_t OXTBlock::getwidth(OXTDC *dc, coord_t x)
{
	if (flags & F_HAS_IMAGE && atts->image != NULL)
		return atts->image->getrect().width;
	else if (dc != NULL && dc -> gettype() == CONTEXT_TYPE_PRINTER)
		return getsubwidth(dc, x, m_index, m_size);
    // FG-2014-04-30 [[ TabAlignments ]] Blocks no longer contain tabs
	else if (width == 0 /*|| flags & F_HAS_TAB*/) 
		return width = getsubwidth(dc, x, m_index, m_size);
	else
		return width;
}

// OXT-Beyond: The width is measured when the block is laid out. A setting that needs no
//   layout, such as a colour, closes the block and opens it again, and it was 0 from then
//   on where only the text's place is asked for: a letter that goes from right to left
//   was as far off as its block is wide (inherited from LiveCode). So was a picture
//   between such letters, whose block has the width of the picture and none of its own.
coord_t OXTBlock::gettextwidth()
{
	return getwidth(NULL, 0);
}

void OXTBlock::reset()
{
	width = 0;
}

coord_t OXTBlock::GetAscent() const
{
   	int2 shift = flags & F_HAS_SHIFT ? atts->shift : 0;
    // MW-2007-07-05: [[ Bug 1943 ]] - Images do not have correct ascent height *MIGHT NEED REVERSION*
    if (flags & F_HAS_IMAGE && atts->image != NULL)
        return OXTU_max(0, atts->image->getrect().height - shift + 2);
    else
        return OXTU_max(0.0f, OXTFontGetAscent(m_font) - shift);
}

coord_t OXTBlock::GetDescent() const
{
    int2 shift = flags & F_HAS_SHIFT ? atts->shift : 0;
    if (flags & F_HAS_IMAGE && atts->image != NULL)
        return OXTU_max(0, shift);
    else
        return OXTU_max(0.0f, OXTFontGetDescent(m_font) + shift);
}

coord_t OXTBlock::GetLeading() const
{
	// PM-2016-02-15: [[ Bug 16754 ]] Use same value for leading as in pre-LC 8 when an image is present 
    if (flags & F_HAS_IMAGE && atts->image != NULL)
        return IMAGE_BLOCK_LEADING;
    else
        return OXTFontGetLeading(m_font);
}

// Where the text goes on after the first line break of the block, if that is no further than p_limit
bool OXTBlock::GetFirstLineBreak(findex_t p_limit, findex_t& r_index)
{
	uindex_t t_offset;
    // AL-2014-08-21: [[ Bug 13247 ]] Don't repeatedly search to the end of the paragraph to find line break.
    //  The search should only be in the range of the block.
    // OXT-Beyond: and only in the line. The block that a line ends in has all of the text after it too, so
    //  each line of a long paragraph looked through the rest of the paragraph.
    findex_t t_end = OXTMin(m_index + m_size, p_limit);
    if (t_end <= m_index || !OXTStringFirstIndexOfCharInRange(parent->GetInternalStringRef(), '\v', OXTRangeMakeMinMax(m_index, t_end), kOXTStringOptionCompareExact, t_offset))
        return false;
    
    // SN-2014-03-20: [[ bug 11947 ]] ensure the index is incremented to avoid an infinite loop...
	r_index = parent -> IncrementIndex(t_offset);
    return r_index <= t_end;
}
