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

// Where a letter of a field is, and which letter is at a place: for the insertion
// point, for the mouse and for what scripts ask.

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "oxtio.h"

#include "field.h"
#include "paragraf.h"
#include "line.h"
#include "segment.h"
#include "OXTBlock.h"
#include "util.h"
#include "oxttheme.h"
#include "graphics_util.h"
#include "globals.h"

////////////////////////////////////////////////////////////////////////////////

void OXTField::positioncursor(Boolean force, Boolean goal, OXTParagraphCursorRect &drect, int4 yoffset, bool primary)
{
	if (flags & F_LIST_BEHAVIOR && OXTThemeGetLook() != LF_WIN95)
	{
		drect.y -= 2;
		drect.height += 4;
	}
	else
	{
		drect.y--;
		drect.height += 2;
	}

	// MW-2012-01-25: [[ FieldMetrics ]] The 'goalx' value is in field coords.
	// MW-2012-02-02: [[ Bug ]] Make sure we only set goal if it is requested.
	if (goal)
		goalx = drect . x;

	// MW-2012-01-25: [[ FieldMetrics ]] Compute the new position of the cursor
	//   in card coords.
	int32_t newx, newy;
	newx = drect . x + getcontentx();
	newy = yoffset + drect . y + getcontenty();

	OXTRectangle mrect = getfrect();
	if (force)
	{
		Boolean reset = False;
		// SMR 951 don't scroll if cursor won't fit in field
		int4 dy = mrect.y + mrect.height - drect.height - newy;

		// MW-2012-02-02: [[ Bug ]] 'newy' now incorporates the rect, so no need
		//   to adjust for it.
		if (newy < mrect.y + 1 && dy > 0)
		{
			int4 oldy = texty;
			vscroll(newy - (mrect.y + 1), True);
			newy += oldy - texty;
			reset = True;
		}
		else if (dy < 0)
		{
			int4 oldy = texty;
			vscroll(-dy, True);
			newy += oldy - texty;
			reset = True;
		}

		if (!(flags & F_LIST_BEHAVIOR))
		{
			// MW-2012-02-02: [[ Bug 9681 ]] Incorrect computations for the left
			//   hand edge of the field mean hscroll doesn't work correctly.
			if (newx < mrect.x + leftmargin - DEFAULT_BORDER)
			{
				hscroll(newx - (mrect.x + leftmargin - DEFAULT_BORDER), True);
				newx = mrect.x + leftmargin - DEFAULT_BORDER;
				reset = True;
			}
			else
			{
				int4 dx = mrect.x + mrect.width - drect.width - newx;
				if (dx < 0)
				{
					hscroll(-dx, True);
					newx += dx;
					reset = True;
				}
				else
				{
					// MW-2012-03-13: [[ Bug ]] Make sure we scroll the field towards
					//   the left edge if the longest line has got cropped.
					dx = (getcontentx() + gettextwidth() + rightmargin - DEFAULT_BORDER) - (mrect . x + mrect . width);
					if (dx < 0)
					{
						dx =  OXTU_max(-textx, dx);
						hscroll(dx, True);
						newx -= dx;
						reset = True;
					}
				}					
			}
		}

		if (reset)
			resetscrollbars(True);
	}

	// MW-2006-02-26: Even if the screen is locked we still want to set the cursor
	//   position, otherwise the repositioning gets deferred too much.
	if (!(state & (CS_KFOCUSED | CS_DRAG_TEXT))
	    || (!(flags & F_LIST_BEHAVIOR) && flags & F_LOCK_TEXT))
		return;

	// OK-2008-07-22 : Crash fix.
	if (!(state & CS_DRAG_TEXT) && (focusedparagraph != NULL) && focusedparagraph -> isselection() &&
			(IsMacLF() || IsMacLFAM()))
		return;

	// MW-2012-01-25: [[ FieldMetrics ]] Compute the dirty rect of the cursor.
	// (When the text is scrolled, its place can be far out of the field.)
	OXTRectangle t_shown;
	t_shown = OXTRectangle32ToOXTRectangle(OXTRectangle32Intersect(OXTRectangle32Make(newx, newy, drect.width, drect.height), OXTRectangle32FromOXTRectangle(mrect)));
	if (t_shown.width && t_shown.height
	        && opened && state & (CS_KFOCUSED | CS_DRAG_TEXT))
	{
		if (flags & F_LIST_BEHAVIOR)
		{
			t_shown.x = mrect.x + 2;
			t_shown.width = mrect.width - 4;
			if (OXTThemeGetLook() != LF_WIN95)
			{
				t_shown.x--;
				t_shown.width += 2;
			}
		}
        if (primary)
            cursorrectp = t_shown;
        else
            cursorrects = t_shown;
		cursorfield = this;
		cursoron = True;
		// MW-2011-08-18: [[ Layers ]] Invalidate the dirty rect.
		layer_redrawrect(t_shown);
	}
	else
	{
		cursoron = False;

		// OXT-Beyond: when only the lower half of the caret is out of view, the
		//   upper half is still shown. The lower half's place stayed where the
		//   last caret of any field had its own, and a stray line was drawn
		//   there. (Its height stays: freturn decides autoTab by it.)
		if (!primary)
			cursorrects.width = 0;
	}
}

////////////////////////////////////////////////////////////////////////////////

findex_t OXTField::ytooffset(int4 y)
{
	findex_t si = 0;
	OXTParagraph *tptr = paragraphs;
	while (True)
	{
		y -= tptr->getheight(fixedheight);
		if (y <= 0)
			break;
		si += tptr->gettextlengthcr();
		tptr = tptr->next();
	}
	return si;
}

int4 OXTField::paragraphtoy(OXTParagraph *target)
{
	int4 y = cury;
	OXTParagraph *tptr = curparagraph;
	
	while (tptr != target)
	{
		y += tptr->getheight(fixedheight);
		tptr = tptr->next();
		if (tptr == paragraphs)
			break;
	}
	if (tptr != target)
	{
		y = cury;
		tptr = curparagraph;
		while (tptr != target && tptr != paragraphs)
		{
			tptr = tptr->prev();
			y -= tptr->getheight(fixedheight);
		}
	}
	return y;
}

Boolean OXTField::locmarkpoint(OXTPoint p, Boolean wholeline, Boolean wholeword, Boolean chunk, Boolean inc_cr, int4 &si, int4 &ei)
{
	int4 cx, cy;
	
	cx = p . x;
	cy = p . y;
	
	// MW-2012-01-25: [[ FieldMetrics ]] Convert them to field coords.
	cx -= getcontentx();
	cy -= getcontenty() + cury;
	
	OXTParagraph *pgptr = paragraphs;
	si = 0;
	while (pgptr != curparagraph)
	{
		si += pgptr->gettextlengthcr();
		pgptr = pgptr->next();
	}
	int4 y = 0;
	int4 pgheight = pgptr->getheight(fixedheight);
	while (pgptr->next() != paragraphs && y + pgheight <= cy)
	{
		y += pgheight;
		si += pgptr->gettextlengthcr();
		pgptr = pgptr->next();
		pgheight = pgptr->getheight(fixedheight);
	}
	cy -= y;
	if (chunk && cy > pgptr->getheight(fixedheight))
		return False;
	if (wholeline || (wholeword && flags & F_LIST_BEHAVIOR))
	{
		ei = si + pgptr->gettextlengthcr();
		if (!inc_cr || flags & F_LIST_BEHAVIOR || pgptr->next() == paragraphs)
			ei--;
	}
	else
	{
		findex_t ssi, sei;
		ei = si;
		pgptr->getclickindex(cx, cy, fixedheight, ssi, sei, wholeword, chunk);
		si += ssi;
		ei += sei;
	}
	if (ei <= si && !wholeline)
		return False;
	return True;
}

OXTRectangle OXTField::firstRectForCharacterRange(int32_t& si, int32_t& ei)
{
	OXTParagraph *pgptr = resolveparagraphs(0);
	
	// These will be paragraph relative (after indextoparagraph).
	int32_t t_si, t_ei;
	t_si = si;
	t_ei = ei;
	
	// Fetch the paragraph and indicies within it.
	int4 t_line_index;
	OXTParagraph *sptr;
	sptr = indextoparagraph(pgptr, t_si, t_ei, &t_line_index);
	const int32_t t_paragraph_start = si - t_si;
	
	// Restrict the range to the line t_si starts on.
	sptr -> restricttoline(t_si, t_ei);
	
	// Now update the output range (the indices get munged in what follows)
	si = t_paragraph_start + t_si;
	ei = t_paragraph_start + t_ei;
	
	// Get the x, y of the initial index.
	coord_t x, y;
	sptr->indextoloc(t_si, fixedheight, x, y);
	
	// Get the offset for computing card coords.
	int4 yoffset = getcontenty() + paragraphtoy(sptr);
	
	// Get the extent of the range. (It gives none for a place behind the last letter,
	// which is where one writes: that is as wide as nothing)
	coord_t minx, maxx;
	minx = maxx = x;
	sptr -> getxextents(t_si, t_ei, minx, maxx);
	
	OXTRectangle32 t_rect;
	t_rect . x = OXTRealToInteger<int32_t>(minx + getcontentx());
	t_rect . y = OXTRealToInteger<int32_t>(y + yoffset);
	t_rect . width = OXTRealToInteger<int32_t>(maxx - minx);
	t_rect . height = sptr -> heightoflinewithindex(t_si, fixedheight);
	
	return OXTRectangle32ToOXTRectangle(t_rect);
}

////////////////////////////////////////////////////////////////////////////////

OXTLine *OXTParagraph::indextoline(findex_t tindex)
{
	ensurelines();
	OXTLine *lptr = lines;
	findex_t i, l;
	do
	{
		lptr->GetRange(i, l);
		if (tindex >= i && tindex < i + l)
			return lptr;
		lptr = lptr->next();
	}
	while (lptr != lines);
	return lines->prev();
}

// MW-2012-01-25: [[ ParaStyles ]] The 'include_space' parameter, if true, means that
//   the returned rect will take into account space before and after.
OXTParagraphCursorRect OXTParagraph::getcursorrect(findex_t fi, uint2 fixedheight, bool p_include_space, OXTParagraphCursorType p_type)
{
	if (fi < 0)
		fi = focusedindex;

	// MW-2005-08-31: If we get here even though we have no lines, 
	//   noflow to make up for it.
	if (lines == NULL)
		noflow();

	// MW-2012-01-08: [[ ParaStyles ]] Compute spacing before and after.
	int32_t t_space_above, t_space_below;
	t_space_above = computetopmargin();
	t_space_below = computebottommargin();

	// MW-2012-01-08: [[ ParaStyles ]] Top of text starts after spacing above.
	OXTParagraphCursorRect drect;
	drect.y = 1 + t_space_above;

	OXTLine *lptr;
	findex_t i, l;
	bool t_first_line;
	lptr = lines;
	lptr->GetRange(i, l);
	t_first_line = true;
	while (fi >= i + l && lptr->next() != lines)
	{
		if (fixedheight == 0)
			drect.y += OXTRealToInteger<int32_t>(ceilf(lptr->GetHeight()));
		else
			drect.y += fixedheight;
		lptr = lptr->next();
		lptr->GetRange(i, l);
		t_first_line = false;
	};
	if (fixedheight == 0)
		drect.height = OXTRealToInteger<uint2>(ceilf(lptr->GetHeight()) - 2);
	else
		drect.height = fixedheight - 2;
    if (p_type == kOXTParagraphCursorTypeFull ||
        p_type == kOXTParagraphCursorTypePrimary)
    {
        drect.x = OXTRealToInteger<int32_t>(lptr->GetCursorXPrimary(fi, moving_forward));
	}
    else
    {
        drect.x = OXTRealToInteger<int32_t>(lptr->GetCursorXSecondary(fi, moving_forward));
    }
    
	// MW-2012-01-08: [[ ParaStyles ]] If we want the 'full height' of the
	//   cursor (inc space), adjust appropriately depending on which line we are
	//   on.
	if (p_include_space)
	{
		if (t_first_line)
		{
			drect.y -= t_space_above;
			drect.height += t_space_above;
		}
		if (lptr -> next() == lines)
			drect.height += t_space_below;
	}
    
    // SN-2014-08-14: [[ Bug 13106 ]] Having a Vgrid discards the line offsets
    if (!getvgrid())
        drect.x += computelineoffset(lptr);

	drect.width = cursorwidth;

    // Adjust the height - if primary or secondary cursor is requested.
    if (p_type == kOXTParagraphCursorTypePrimary)
    {
        drect.height /= 2;
    }
    else if (p_type == kOXTParagraphCursorTypeSecondary)
    {
        drect.y += drect.height/2;
        drect.height /= 2;
    }

	return drect;
}

void OXTParagraph::indextoloc(findex_t tindex, uint2 fixedheight, coord_t &x, coord_t &y)
{
	// MW-2012-01-08: [[ ParaStyles ]] Text starts after spacing above.
	y = computetopmargin();
	
	ensurelines();
	OXTLine *lptr = lines;
	while (True)
	{
		findex_t i, l;
		lptr->GetRange(i, l);
		if (i + l > tindex || lptr->next() == lines)
		{
			x = getx(tindex, lptr);
			break;
		}
		if (fixedheight == 0)
            y += ceilf(lptr->GetHeight());
		else
			y += fixedheight;
		lptr = lptr->next();
	}
}

// OXT-Beyond: the baseline of the line that holds tindex, from the top of the
//   paragraph, for "the formattedBaseline" (OXTField::GetFormattedBaselineOfCharChunk).
//   The line's top is found as indextoloc finds it (so as the formattedTop
//   does), and the baseline is where draw() hands the line its text: the top
//   plus the line's ascent (the field's fixed ascent with a fixedLineHeight),
//   less one, rounded up.
coord_t OXTParagraph::indextobaseline(findex_t tindex, uint2 fixedheight, int32_t fixedascent)
{
	coord_t y = computetopmargin();
	OXTLine *lptr = lines;
	if (lptr == nil)
		return y;
	while (True)
	{
		findex_t i, l;
		lptr->GetRange(i, l);
		if (i + l > tindex || lptr->next() == lines)
			break;
		if (fixedheight == 0)
			y += ceilf(lptr->GetHeight());
		else
			y += fixedheight;
		lptr = lptr->next();
	}

	coord_t t_ascent;
	if (fixedheight == 0)
		t_ascent = lptr->GetAscent();
	else
		t_ascent = fixedascent;

	return y + t_ascent - 1;
}

int32_t OXTParagraph::getyextent(findex_t tindex, uint2 fixedheight)
{
	ensurelines();
	int32_t y;
	OXTLine *lptr = lines;
	findex_t i, l;

	// MW-2012-01-08: [[ ParaStyles ]] Text starts after spacing above.
	y = computetopmargin();
	do
	{
		if (fixedheight == 0)
			y += OXTRealToInteger<int32_t>(ceilf(lptr->GetHeight()));
		else
			y += fixedheight;
		lptr->GetRange(i, l);
		lptr = lptr->next();
	}
	while (lptr != lines && i + l < tindex);

	// MW-2012-01-08: [[ ParaStyles ]] If we finish on the last line,
	//   adjust for space below.
	if (lptr == lines && tindex > i + l)
		y += computebottommargin();

	return y;
}

coord_t OXTParagraph::getx(findex_t tindex, OXTLine *lptr)
{
	coord_t x = lptr->GetCursorXPrimary(tindex, moving_forward);

	// MW-2012-01-08: [[ ParaStyles ]] Adjust the x start taking into account
	//   indents, list indents and alignment. (Paragraph to Field so +ve)
    // SN-2014-08-14: [[ Bug 13106 ]] Having a Vgrid discards the line offsets
    if (!getvgrid())
        x += computelineoffset(lptr);

	return x;
}

void OXTParagraph::getxextents(findex_t &si, findex_t &ei, coord_t &minx, coord_t &maxx)
{
	if (lines == NULL)
	{
		minx = maxx = 0;
		return;
	}

	bool t_is_list;
	t_is_list = getliststyle() != kOXTParagraphListStyleNone;
	
	OXTLine *lptr = lines;
	findex_t i, l;
	do
	{
		lptr->GetRange(i, l);
		if (i + l > si)
		{
			// The part of the line that is in the range.
			findex_t t_start, t_end;
			t_start = OXTMax(si, i);
			if (ei <= i + l)
				t_end = ei;
			else
			{
				t_end = i + l;
				findex_t bindex, blength;

				// OXT-Beyond: the spaces that a line ends with are left out, but no
				//   more than the line has. One with nothing else, such as a tab
				//   that did not fit into the line before it, or a soft break right
				//   after another, went on into the line above, and a place that is
				//   not in the line was asked for: "the formattedRect of line 1"
				//   ended the engine (inherited from LiveCode).
				OXTBlock *bptr = indextoblock(t_end, False);
				bptr->GetRange(bindex, blength);
				while (t_end > i && TextIsWordBreak(GetCodepointAtIndex(DecrementIndex(t_end))))
				{
					t_end = DecrementIndex(t_end);
					if (t_end < bindex)
					{
						bptr = bptr->prev();
						bptr->GetRange(bindex, blength);
					}
				}
			}

			// OXT-Beyond: where the letters go from right to left, the end of the range
			//   is to the left of its start. Such a range had no width, or that of
			//   the text beside it (inherited from LiveCode).
			coord_t t_left, t_right;
			bool t_has_label;
			t_has_label = t_is_list && t_start == 0;
			if (lptr->GetRightToLeftExtents(t_start, t_end, t_left, t_right))
			{
				// The label of a list is left of the line, so the range has it only if
				//   it begins with the first letter and has the leftmost one too.
				coord_t t_line_left, t_line_right;
				if (t_has_label && lptr->GetRightToLeftExtents(i, i + l, t_line_left, t_line_right))
					t_has_label = t_left <= t_line_left;

				if (!getvgrid())
				{
					t_left += computelineoffset(lptr);
					t_right += computelineoffset(lptr);
				}
			}
			else
			{
				t_left = getx(t_start, lptr);
				t_right = getx(t_end, lptr);
			}

			// The first line of the range sets the extents, the others widen them.
			if (si >= i)
				minx = maxx = t_left;
			if (t_has_label)
				t_left -= getlistlabelwidth();
			if (t_left < minx)
				minx = t_left;
			if (t_right > maxx)
				maxx = t_right;
		}
		lptr = lptr->next();
	}
	while (i + l < ei && lptr != lines);
	
	si -= gettextlengthcr();
	ei -= gettextlengthcr();
}

void OXTParagraph::getclickindex(int4 x, int4 y,
                                   uint2 fixedheight, findex_t &si, findex_t &ei,
                                   Boolean wholeword, Boolean chunk)
{
	ensurelines();
	uint2 theight;
	if (fixedheight == 0)
        theight = OXTRealToInteger<uint2>(ceilf(lines->GetHeight()));
	else
		theight = fixedheight;

	// MW-2012-01-08: [[ ParaStyles ]] Text starts after spacing above.
	int4 ty = computetopmargin();

	OXTLine *lptr = lines;
	while (y > ty + theight && lptr->next() != lines)
	{
		ty += theight;
		lptr = lptr->next();
		if (fixedheight == 0)
            theight = OXTRealToInteger<uint2>(ceilf(lptr->GetHeight()));
	};

	// MW-2012-01-08: [[ Paragraph Align ]] Adjust the x start taking into account
	//   indents, list indents and alignment. (Field to Paragraph so -ve)
    // SN-2014-08-14: [[ Bug 13106 ]] Having a Vgrid discards the line offsets
    if (!getvgrid())
        x -= computelineoffset(lptr);

	si = lptr->GetCursorIndex(x, chunk, true);
	int4 lwidth = lptr->getwidth();
	if (x < 0 || x >= lwidth)
	{
		if (!chunk && x >= lwidth)
		{
			findex_t i, l;
			lptr->GetRange(i, l);
			ei = i + l;
		}
		else
			si = ei = 0;
		return;
	}

	OXTBlock *bptr = NULL;
	bptr = indextoblock(si, False);
	if (!wholeword)
	{
		ei = NextChar(si);
		return;
	}

	// MW-2012-02-17: [[ SplitTextAttrs ]] If the block is a link, then act
	//   accordingly.
	if (bptr -> islink())
	{
		extendup(bptr, si);
		extenddown(bptr, ei);
		return;
	}
	else
	{
		// If we are looking at a space - we return a single character.
		if (TextIsWordBreak(GetCodepointAtIndex(si)))
		{
			ei = si;
			return;
		}
        
        // SN-2014-05-16 [[ Bug 12432 ]]
        // If si is now a wordbreak, then it was a worbreak boundary beforehand - and nothing should have been done
        uindex_t t_si;
		t_si = findwordbreakbefore(bptr, si);
        if (!TextIsWordBreak(GetCodepointAtIndex(t_si)))
            si = t_si;
        
		ei = si;
		bptr = indextoblock(ei, False);
		ei = findwordbreakafter(bptr, ei);

		// AL-2014-04-07: [[ Bug 12143 ]] Advancing the index here causes the mouseChunk to report incorrect end index
        // bptr -> AdvanceIndex(ei);
		
		return;
	}
}

////////////////////////////////////////////////////////////////////////////////

coord_t OXTLine::GetCursorXHelper(findex_t fi, bool prefer_forward)
{
    OXTBlock *bptr = firstblock;
    OXTSegment *sgptr = firstsegment;
	findex_t i, l;
	bptr->GetRange(i, l);
    
    while (bptr != lastblock
           // SN-2014-08-11: [[ Bug 13124 ]] If we are the last visual block of the segment,
           //  we don't split the cursor
           // OXT-Beyond: the last block, which is where the next segment starts. In text from right to left
           //  the one that is seen last is another, and the end of that was drawn at the far side of the next.
           && (((bptr == sgptr -> GetLastBlock() || prefer_forward) && fi >= i + l)
           || (!prefer_forward && fi > i + l)))
    {
        bptr = bptr -> next();
        bptr -> GetRange(i, l);
        
        // Advance to the next segment, if necessary
        if (sgptr->next()->GetFirstBlock() == bptr)
            sgptr = sgptr->next();
    }
   
    // The position of the segment containing the block needs to be included
    return bptr->GetCursorX(fi) + sgptr->GetLeftEdge();
}

coord_t OXTLine::GetCursorXPrimary(findex_t fi, bool moving_forward)
{
	return GetCursorXHelper(fi, !moving_forward);
}

coord_t OXTLine::GetCursorXSecondary(findex_t fi, bool moving_forward)
{
    return GetCursorXHelper(fi, moving_forward);
}

// The outer edges of what the line has of these chars. Returns false where it has none of them
bool OXTLine::GetExtents(findex_t si, findex_t ei, coord_t& r_left, coord_t& r_right, bool& r_right_to_left)
{
    bool t_right_to_left = false;
    bool t_found = false;
    coord_t t_left = 0, t_right = 0;
    
    OXTSegment *sgptr = firstsegment;
    OXTBlock *bptr = firstblock;
    while (true)
    {
        if (bptr->is_rtl())
            t_right_to_left = true;
        
        findex_t i, l;
        bptr->GetRange(i, l);
        
        findex_t t_start, t_end;
        t_start = OXTMax(i, si);
        t_end = OXTMin(i + l, ei);
        if (t_start < t_end)
        {
            coord_t t_from, t_to;
            t_from = bptr->GetCursorX(t_start) + sgptr->GetLeftEdge();
            t_to = bptr->GetCursorX(t_end) + sgptr->GetLeftEdge();
            if (!t_found || OXTMin(t_from, t_to) < t_left)
                t_left = OXTMin(t_from, t_to);
            if (!t_found || OXTMax(t_from, t_to) > t_right)
                t_right = OXTMax(t_from, t_to);
            t_found = true;
        }
        
        if (bptr == lastblock)
            break;
        
        bptr = bptr->next();
        if (sgptr != lastsegment && sgptr->next()->GetFirstBlock() == bptr)
            sgptr = sgptr->next();
    }
    
    r_right_to_left = t_right_to_left;
    r_left = t_left;
    r_right = t_right;
    return t_found;
}

bool OXTLine::GetRightToLeftExtents(findex_t si, findex_t ei, coord_t& r_left, coord_t& r_right)
{
    coord_t t_left, t_right;
    bool t_right_to_left;
    if (!GetExtents(si, ei, t_left, t_right, t_right_to_left) || !t_right_to_left)
        return false;

    r_left = t_left;
    r_right = t_right;
    return true;
}

findex_t OXTLine::GetCursorIndex(coord_t cx, Boolean chunk, bool moving_forward)
{    
    // BIDIRECTIONAL SUPPORT -
    //  Blocks cannot be assumed to be in visual order
    
    OXTBlock *bptr = firstblock;
    OXTSegment *sgptr = firstsegment;
    bool done = false;
    do
    {
        // Temporaries for visual ordering
        OXTBlock *t_firstvisual, *t_lastvisual;
        t_firstvisual = t_lastvisual = bptr;
        
        bptr = sgptr->GetFirstBlock()->prev();
        do
        {
            bptr = bptr->next();

            // SN-2014-08-14: [[ Bug 13106 ]] We want the outside left edge
            coord_t origin = bptr->getorigin() + sgptr->GetLeft();

            // Different cases, according to the alignment:
            //  right-aligned: the origin belongs to the previous block
            //  others:        the origin belongs to the current block
            if ((sgptr -> GetHorizontalAlignment() == kOXTSegmentTextHAlignRight
                        && cx > origin && cx <= (origin + bptr->getwidth()))
                    || (cx >= origin && cx <= (origin + bptr->getwidth())))
            {
                done = true;
                break;
            }
            
            if (bptr->GetVisualIndex() < t_firstvisual->GetVisualIndex())
                t_firstvisual = bptr;
            if (bptr->GetVisualIndex() > t_lastvisual->GetVisualIndex())
                t_lastvisual = bptr;
        }
        while (bptr != sgptr->GetLastBlock());
        
        // It is possible to be within the segment but not within a block due to
        // alignment within the segment. Pick the appropriate block.
        if (!done && cx > sgptr->GetLeft() && cx <= sgptr->GetRight())
        {
            // SN-2014-08-11: [[ Bug 13124 ]] We want to get the right block,
            // which might the one right before this segment in case we are centred/right-aligned
            
            // AL-2014-07-29: [[ Bug 12896 ]] Wrong coordinate returned for clicks in segment align space
            if (cx <= sgptr -> GetLeftEdge())
            {
                // Before the first block in visual ordering
                if (sgptr == firstsegment)
                    bptr = sgptr -> GetFirstVisualBlock();
                else
                {
                    // We need to find the appropriate block in which the cursor must be rendered
                    coord_t t_limit;
                    t_limit = (sgptr -> prev() -> GetRightEdge() + sgptr -> GetLeftEdge()) / 2;
                    
                    if (cx < t_limit)
                    {
                        bptr = sgptr -> prev() -> GetLastVisualBlock();
                        sgptr = sgptr -> prev();
                    }
                    else
                        bptr = sgptr -> GetFirstVisualBlock();
                }
                done = true;
            }
            else
            {
                // Otherwise, must be after the last block in visual ordering
                if (sgptr == lastsegment)
                    bptr = sgptr -> GetLastVisualBlock();
                else
                {
                    // We need to find the appropriate block in which the cursor must be rendered
                    coord_t t_limit;
                    t_limit = (sgptr -> GetRightEdge() + sgptr -> next() -> GetLeftEdge()) / 2;
                    
                    if (cx < t_limit)
                        bptr = sgptr -> GetLastVisualBlock();
                    else
                    {
                        bptr = sgptr -> next() -> GetFirstVisualBlock();
                        sgptr = sgptr -> next();
                    }
                }
                done = true;
            }
        }
        
        if (done)
            break;
        
        sgptr = sgptr -> next();
    }
    while (sgptr->prev() != lastsegment);
    
    // OXT-Beyond: beside the line is the block that is seen at that end of it. The
    //   last one in the order of the text was taken: a click to the right of a line
    //   of Hebrew or Arabic, or the arrow keys from a longer line, put the cursor
    //   into its middle (inherited from LiveCode, whose TODO this was).
    if (!done)
    {
        if (cx <= firstsegment->GetLeft())
        {
            sgptr = firstsegment;
            bptr = sgptr->GetFirstVisualBlock();
        }
        else
        {
            sgptr = lastsegment;
            bptr = sgptr->GetLastVisualBlock();
        }
    }
    
    return bptr->GetCursorIndex(cx - sgptr->GetLeftEdge(), chunk, bptr == lastblock, moving_forward);
}

////////////////////////////////////////////////////////////////////////////////

coord_t OXTSegment::GetLeftEdge()
{
    // The offset depends on the alignment of the segment
    // SN-2014-08-14: [[ Bug 13106 ]] GetLeftEdge updated to adapt to the VGrid mode
    switch (m_HAlign)
    {
        case kOXTSegmentTextHAlignLeft:
        case kOXTSegmentTextHAlignJustify:
            return m_LeftEdge + m_Padding;
        case kOXTSegmentTextHAlignCenter:
            if (m_Parent -> getparent() -> getvgrid())
                return OXTMax(m_LeftEdge + (GetWidth() - GetContentLength()) / 2,
                             m_LeftEdge + m_Padding);
            else
                return m_LeftEdge + (GetWidth() - GetContentLength()) / 2;
        case kOXTSegmentTextHAlignRight:
            if (m_Parent -> getparent() -> getvgrid())
                return OXTMax(m_RightEdge - m_Padding - GetContentLength(),
                             m_LeftEdge + m_Padding);
            else
                return m_RightEdge - GetContentLength();
        default:
            OXTAssert(false);
            return 0;
    }
}

coord_t OXTSegment::GetRightEdge()
{
    // The right limit depends on the TAB alignment
    // SN-2014-08-14: [[ Bug 13106 ]] GetRightEdge updated to adapt to the VGrid mode
    switch(m_HAlign)
    {
        case kOXTSegmentTextHAlignLeft:   
            if (m_Parent -> getparent() -> getvgrid())
                return OXTMin(m_LeftEdge + m_Padding + GetContentLength(),
                             m_RightEdge - m_Padding);
            else
                return ((coord_t)m_LeftEdge + m_Padding) + GetContentLength();
        case kOXTSegmentTextHAlignCenter:
            if (m_Parent -> getparent() -> getvgrid())
                return OXTMin(m_RightEdge - (GetWidth() - GetContentLength()) / 2,
                             m_RightEdge - m_Padding);
            else
                return m_RightEdge - (GetWidth() - GetContentLength()) / 2;
        case kOXTSegmentTextHAlignRight:
            return m_RightEdge - m_Padding;
        default:
            OXTAssert(false);
            return 0;
    }
}

////////////////////////////////////////////////////////////////////////////////

coord_t OXTBlock::GetCursorX(findex_t fi)
{
	findex_t j = fi - m_index;
	if (j > m_size)
		j = m_size;
    
    // AL-2014-07-29: [[ Bug 12896 ]] Include tab width in block cursor calculation
    // SN-2014-08-08: [[ Bug 13124 ]] Ignore the last tab width if we are the empty, last block
    //  of a TAB-terminated paragraph
    if (m_size && j == m_size && fi > 0 && parent -> GetCodepointAtIndex(fi - 1) == '\t')
    {
        if (segment -> GetLastBlock() == this)
            return segment -> GetWidth() - origin;
    }
    
    // [[ BiDi Support ]]
    // If the block is RTL, x decreases as fi increases
    if (is_rtl())
        return origin + gettextwidth() - getsubwidth(NULL, tabpos, m_index, j);
    else
        return origin + getsubwidth(NULL, tabpos, m_index, j);
}

findex_t OXTBlock::GetCursorIndex(coord_t x, Boolean chunk, Boolean last, bool moving_forward)
{
    // The x coordinate is relative to the segment, not ourselves
    x -= getorigin();
    
    // MW-2007-07-05: [[ Bug 5099 ]] If we have an image and are unicode, the char
	//   we replace is two bytes long
	if (flags & F_HAS_IMAGE && atts->image != NULL)
    {
		// OXT-Beyond: between letters that go from right to left, the place before the
		//   picture is at its right side.
		if (chunk || (x < atts->image->getrect().width >> 1) != is_rtl())
			return m_index;
		else
			return m_index + 1;
    }

	findex_t i = m_index;
	
	// MW-2012-02-01: [[ Bug 9982 ]] iOS uses sub-pixel positioning, so make sure we measure
	//   complete runs.
	// MW-2013-11-07: [[ Bug 11393 ]] We only want to measure complete runs now regardless of
	//   platform.
	coord_t t_last_width;
	t_last_width = is_rtl() ? gettextwidth() : 0;
    
    coord_t t_pos = t_last_width;
    while(i < m_index + m_size)
    {
        findex_t t_new_i;
        
        // SN-2014-03-26 [[ CombiningChars ]] We need to find the size of a char, starting from a given codepoint
        t_new_i = parent -> NextChar(i);
        
        coord_t t_new_width;
        t_new_width = GetCursorX(t_new_i) - origin;
        
        if (chunk)
            t_pos = t_new_width;
        else if (t_last_width == t_new_width)
            // Don't update the position if this character was zero-width
            ;
        else
            t_pos = (t_last_width + t_new_width) / 2;
        
        if ((is_rtl() && x >= t_pos) || (!is_rtl() && x < t_pos))
        {
            // FG-2014-07-16: [[ Bugfix 12166 ]] Make sure that we don't return
            // an index pointing at a zero-width character.
            while (moving_forward && i < m_index + m_size && (GetCursorX(i) - origin) == t_new_width)
                i++;
            while (!moving_forward && i > m_index && (GetCursorX(i-1) - origin) == t_last_width)
                i--;

            break;
        }
        
        t_last_width = t_new_width;
        i = t_new_i;
    }

	if (i == m_index + m_size && last && (m_index + m_size != parent->gettextlength()))
        return parent -> PrevChar(i);
	else
		return i;
}
