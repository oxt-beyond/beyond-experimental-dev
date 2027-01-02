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

// How the text of a field is drawn: the field itself, its lines from the first that
// can be seen, the parts of a line, what is selected or found in it, and the
// insertion point.

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "oxtio.h"

#include "scrolbar.h"
#include "scrollmessages.h"
#include "field.h"
#include "field-host.h"
#include "paragraf.h"
#include "line.h"
#include "segment.h"
#include "OXTBlock.h"
#include "util.h"
#include "font.h"
#include "oxttheme.h"
#include "context.h"
#include "interface-settings.h"
#include "graphics_util.h"
#include "globals.h"

#include "foundation-bidi.h"

#include <utility>

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: the places in a text are counted in 32 bits, and a context takes them in 16. What is
// drawn is the part that has such places: that is all that can be seen.
static void OXTParagraphFillRect(OXTDC *dc, const OXTRectangle32& p_rect)
{
	dc -> fillrect(OXTRectangle32CropToOXTRectangle(p_rect));
}

static void OXTParagraphFillRect(OXTDC *dc, int32_t x, int32_t y, int32_t width, int32_t height)
{
	OXTParagraphFillRect(dc, OXTRectangle32Make(x, y, width, height));
}

// (This is for a line along an edge, from left to right or down)
static void OXTParagraphDrawEdge(OXTDC *dc, int32_t x1, int32_t y1, int32_t x2, int32_t y2)
{
	if (OXTMax(x1, x2) < INT16_MIN || OXTMin(x1, x2) > INT16_MAX ||
		OXTMax(y1, y2) < INT16_MIN || OXTMin(y1, y2) > INT16_MAX)
		return;

	dc -> drawline(OXTClamp(x1, INT16_MIN, INT16_MAX), OXTClamp(y1, INT16_MIN, INT16_MAX),
	               OXTClamp(x2, INT16_MIN, INT16_MAX), OXTClamp(y2, INT16_MIN, INT16_MAX));
}

////////////////////////////////////////////////////////////////////////////////

// MW-2011-09-06: [[ Redraw ]] Added 'sprite' option - if true, ink and opacity are not set.
void OXTField::draw(OXTDC *dc, const OXTRectangle& p_dirty, bool p_isolated, bool p_sprite)
{
	OXTRectangle dirty;
	dirty = p_dirty;

	if (!p_isolated)
	{
		// MW-2011-09-06: [[ Redraw ]] If rendering as a sprite, don't change opacity or ink.
		if (!p_sprite)
		{
			dc -> setopacity(blendlevel * 255 / 100);
			dc -> setfunction(ink);
		}

		// MW-2009-06-10: [[ Bitmap Effects ]]
		if (m_bitmap_effects == NULL)
			dc -> begin(false);
		else
		{
			if (!dc -> begin_with_effects(m_bitmap_effects, OXTU_reduce_rect(rect, -gettransient())))
				return;
			dirty = dc -> getclip();
		}
	}

	if ((state & CS_SIZE || state & CS_MOVE) && flags & F_SCROLLBAR)
		setsbrects();

    // MM-2014-08-11: [[ Bug 13149 ]] Make sure only the first thread calls do_recompute.
    if (m_recompute)
    {
        // MM-2014-08-05: [[ Bug 13012 ]] Put locks around recompute to prevent threading issues.
        if (m_recompute)
        {
            if (state & CS_SIZE)
            {
                resetparagraphs();
                do_recompute(true);
            }
            else if (state & CS_SELECTED && (texty != 0 || textx != 0))
            {
                resetparagraphs();
                do_recompute(false);
            }
            m_recompute = false;
        }
    }

	OXTRectangle frect = getfrect();
	
	dc->save();
	dc->cliprect(dirty);
	
	OXTRectangle trect = frect;
	if (flags & F_SHOW_BORDER && borderwidth)
	{
		trect = OXTU_reduce_rect(trect, -borderwidth);
		int2 offset = OXTThemeGetLook() == LF_MOTIF ? 0 : -1;
		if (flags & F_HSCROLLBAR && trect.height > scrollbarwidth)
			trect.height += scrollbarwidth + offset;
		if (showsvscrollbar() && trect.width > scrollbarwidth)
			trect.width += scrollbarwidth + offset;
		if (flags & F_3D)
		{
			if (OXTThemeGetCurrent()  && borderwidth == DEFAULT_BORDER && OXTThemeGetCurrent()->iswidgetsupported(WTHEME_TYPE_TEXTFIELD_FRAME))
			{
				OXTWidgetInfo winfo;
				// OXT-Beyond: a frame that is a line with round corners, as
				// GTK 3's, does not reach the inside, which drawrect fills from
				// 3 pixels in: the card showed through between them. So all
				// that is inside the line is filled here first. (The themes
				// of Windows and macOS have this type too, and no such gap.)
				if (flags & F_OPAQUE && IsNativeGTK() && OXTThemeGetCurrent()->iswidgetsupported(WTHEME_TYPE_TEXTFIELD_FILL))
				{
					winfo.type = WTHEME_TYPE_TEXTFIELD_FILL;
					getwidgetthemeinfo(winfo);
					setfillforeground(dc);
					OXTThemeGetCurrent()->drawwidget(dc, winfo, trect);
				}
				winfo.type = WTHEME_TYPE_TEXTFIELD_FRAME;
				if (OXTThemeGetCurrent()->iswidgetsupported(WTHEME_TYPE_LISTBOX_FRAME)
				        && flags & F_LIST_BEHAVIOR)
					winfo.type = WTHEME_TYPE_LISTBOX_FRAME;
				getwidgetthemeinfo(winfo);
				OXTThemeGetCurrent()->drawwidget(dc, winfo, trect);
			}
			else
				draw3d(dc, trect, ETCH_SUNKEN, borderwidth);
		}
		else
			drawborder(dc, trect, borderwidth);
	}
	
	dc->restore();

	// MW-2009-06-14: If the field is opaque, then render the contents with that
	//   marked.
	bool t_was_opaque = false;
	if (getflag(F_OPAQUE))
		t_was_opaque = dc -> changeopaque(true);
	drawrect(dc, dirty);
	if (getflag(F_OPAQUE))
		dc -> changeopaque(t_was_opaque);

	frect = getfrect();
	if (flags & F_SHADOW)
	{
		drawshadow(dc, rect, shadowoffset);
	}

	if (state & CS_KFOCUSED && borderwidth != 0
	        && !(extraflags & EF_NO_FOCUS_BORDER) &&
	        !(OXTThemeGetCurrent() && OXTThemeGetCurrent()->getthemeid() == LF_NATIVEGTK) )
		drawfocus(dc, p_dirty);

	if (!p_isolated)
	{
		dc -> end();
	}
}

void OXTField::layer_redrawrect(const OXTRectangle& m_dirty_rect)
{
    // If the parent of this field is a button, this is the entry field for
    // a combo-box. In that case, the text is vertically centred(-ish)
    // within the field so the y offsets we calculate here are wrong.
    // Calculating the correct position is fairly complicated so the simpler
    // solution is to just invalidate the whole field in that case.
    //
    // This doesn't make much of a difference performance-wise; the number
    // of pixels to be rasterised is higher but only by 3 or 4 rows in most
    // cases.
    if (getparent()->gettype() != CT_BUTTON)
        OXTControl::layer_redrawrect(m_dirty_rect);
    else
        OXTControl::layer_redrawrect(rect);
}

// OXT-Beyond: what lines show can be a little above or below their place, and
//   what the lines beside them show can be in it. Only the place itself was
//   drawn anew, so after an edit a line could be cut off, or the edge of a box
//   style could be missing, until the field was drawn whole (inherited from
//   LiveCode). In a long text the place was also put into an OXTRectangle,
//   which it does not fit when it begins or ends far out of view.
void OXTField::layer_redrawlines(int32_t p_top, int32_t p_height)
{
    OXTRectangle t_rect;
    t_rect = getshownrect();

    // (The text of a combo box is not where its lines are, see above.)
    if (getparent()->gettype() != CT_BUTTON)
    {
        int32_t t_above, t_below;
        gettextoverhang(t_above, t_below);

        int32_t t_top, t_bottom;
        t_top = OXTMax(p_top - t_above, (int32_t)t_rect . y);
        t_bottom = OXTMin(p_top + p_height + t_below, t_rect . y + t_rect . height);
        if (t_top >= t_bottom)
            return;

        t_rect . y = t_top;
        t_rect . height = t_bottom - t_top;
    }

    layer_redrawrect(t_rect);
}

////////////////////////////////////////////////////////////////////////////////

void OXTField::removecursor()
{
	// MW-2006-07-05: [[ Bug 4840 ]] Previous this wouldn't do anything if 'locktext' were true
	//   this meant that the cursor wouldn't be removed correctly when the property changed.
	if (!opened)
		return;
	if (cursorfield == this && (cursoron || flags & F_LIST_BEHAVIOR))
	{
		cursoron = False;
		cursorfield = NULL;
		// MW-2011-08-18: [[ Layers ]] Invalidate the cursor rect.
		layer_redrawrect(cursorrectp);
        layer_redrawrect(cursorrects);
	}
}

void OXTField::drawcursor(OXTContext *p_context, const OXTRectangle &dirty)
{
	setforeground(p_context, DI_FORE, False);
	if (flags & F_LIST_BEHAVIOR)
	{
		// MW-2012-01-27: [[ Bug 9511 ]] Make sure we don't render the win95-esque focus
		//   border in native GTK mode.
		// OXT-Beyond: only the primary rect. A list field's cursor is not split
		//   (replacecursor sets cursorrectp alone), so cursorrects, which all
		//   fields share, held the lower half of the last text caret of any
		//   field, and a focused list field on Windows drew it as a stray line
		//   at that place in its own window (in Preferences' list of panes).
		if (!focusedparagraph->IsEmpty() && !IsMacLF() && !IsNativeGTK() && !getstate(CS_MENUFIELD))
		{
			if (OXTThemeGetLook() == LF_WIN95)
			{
				p_context->setforeground(p_context->getwhite());
				p_context->setbackground(p_context->getblack());
				p_context->setfillstyle(FillSolid, nil, 0, 0);
				p_context->setlineatts(0, LineDoubleDash, CapButt, JoinBevel);
				p_context->setdashes(0, dotlist, 2);
				p_context->setfunction(GXxor);
				p_context->drawrect(cursorrectp);
				p_context->setfunction(GXcopy);
				p_context->setlineatts(0, LineSolid, CapButt, JoinBevel);
			}
			else
            {
				p_context->drawrect(cursorrectp);
            }
		}
	}
	else
	{
		// MW-2013-08-07: [[ Bug 10840 ]] If the background is opaque then use XOR otherwise
		//   just black (XORing against transparent has no effect).
		bool t_is_opaque;
		t_is_opaque = p_context -> changeopaque(true);
		p_context -> changeopaque(t_is_opaque);
		
		if (!t_is_opaque)
			p_context -> setforeground(p_context -> getblack());
		else
		{
			// MW-2012-08-06: Use XOR to render the caret so it remains visible regardless
			//   of background color (apart from 128,128,128!).
			p_context->setforeground(p_context->getwhite());
            
            /* The XOR blend is no longer supported, fortunately exlusion
             * (and difference) are the same as XOR when the source is white or
             * black. */
			p_context->setfunction(GXblendExclusion);
			
			// MW-2012-09-19: [[ Bug 10393 ]] Draw the caret inside a layer to ensure the XOR
			//   ink works correctly.
			p_context->begin(false);
		}
		
        // MW-2014-04-10: [[ Bug 12020 ]] Make sure we use a linesize of 1 rather than 0 (hairline)
        //   to ensure caret is not too thin on retina displays.
        p_context->setlineatts(1, LineSolid, CapButt, JoinBevel);
		p_context->drawline(cursorrectp.x, cursorrectp.y, cursorrectp.x, cursorrectp.y + cursorrectp.height - 1);
		// OXT-Beyond: (the lower half can be out of view, positioncursor)
		if (cursorrects.width != 0)
			p_context->drawline(cursorrects.x, cursorrects.y, cursorrects.x, cursorrects.y + cursorrects.height - 1);
        p_context->setlineatts(0, LineSolid, CapButt, JoinBevel);
		
		if (t_is_opaque)
		{
			p_context->end();
		
			p_context->setfunction(GXcopy);
		}
	}
}

void OXTField::replacecursor(Boolean force, Boolean goal)
{
	OXTScrollMessagesWait t_wait;

	if (!opened)
		return;

	OXTParagraphCursorRect drectp, drects;
    // AL-2014-03-21: [[ Bug 11963 ]] If the field has list behavior, don't split
    //  the cursor rect.
    if (flags & F_LIST_BEHAVIOR)
	{
		drectp = focusedparagraph->getcursorrect(-1, fixedheight, true);
		positioncursor(force, goal, drectp, focusedy, true);
		return;
	}
    
	if (composing && composelength)
	{
		findex_t compsi, compei;
		compsi = composeoffset + composecursorindex;
		compei = composeoffset + composelength;
		indextoparagraph(paragraphs,compsi,compei);
		// MW-2012-01-25: [[ ParaStyles ]] Request the cursor-rect of the line
		//   not including any space above/below.
		drectp = focusedparagraph->getcursorrect(compsi, fixedheight, false, kOXTParagraphCursorTypePrimary);
        drects = focusedparagraph->getcursorrect(compsi, fixedheight, false, kOXTParagraphCursorTypeSecondary);
	}
	else
	{
		// MW-2012-01-25: [[ ParaStyles ]] Request the cursor-rect of the line
		//   not including any space above/below.
		drectp = focusedparagraph->getcursorrect(-1, fixedheight, false, kOXTParagraphCursorTypePrimary);
        drects = focusedparagraph->getcursorrect(-1, fixedheight, false, kOXTParagraphCursorTypeSecondary);
	}
	positioncursor(force, goal, drects, focusedy, false);
    positioncursor(force, goal, drectp, focusedy, true);
}

void OXTField::adjustpixmapoffset(OXTContext *dc, uint2 index, int4 dy)
{
	uint2 i;
	if (!getpindex(index, i))
		return;
	
	uint2 t_current_style;
	OXTPatternRef t_current_pixmap;
	int2 t_current_x;
	int2 t_current_y;
	dc -> getfillstyle(t_current_style, t_current_pixmap, t_current_x, t_current_y);
	
	// IM-2014-05-13: [[ HiResPatterns ]] Update to use pattern geometry function
	// (A drawing can have no width or no height: then there is nothing to offset)
	uint32_t t_width, t_height;
	if (!OXTPatternGetGeometry(t_current_pixmap, t_width, t_height) || t_width == 0 || t_height == 0)
		return;

	int4 t_offset_x, t_offset_y;
	t_offset_x = t_current_x - textx;
	t_offset_y = t_current_y - texty + dy;
    
    // Ensure the offsets are in the 16-bit signed int range.
    t_offset_y = OXTSgn(t_offset_y) * (OXTAbs(t_offset_y) % t_height);
    t_offset_x = OXTSgn(t_offset_x) * (OXTAbs(t_offset_x) % t_width);
    
	dc -> setfillstyle(t_current_style, t_current_pixmap, t_offset_x, t_offset_y);
}

void OXTField::setfillforeground(OXTDC *dc)
{
	setforeground(dc, DI_BACK, False, flags & F_SHOW_BORDER && (!(flags & F_F_AUTO_ARM) || OXTThemeGetLook() == LF_WIN95));

	// MW-2012-09-04: [[ Bug 9759 ]] Make sure any pattern is offset correctly.
	adjustpixmapoffset(dc, DI_BACK);
}

// How far apart the grid lines are that follow the one at the last tab stop. None follow where that is
// no distance: the last two tab stops are at one place, or the only one is at 0 (a column that is hidden)
static int32_t OXTFieldGetGridStep(const uint2 *p_tabs, uint2 p_count)
{
	return p_count == 1 ? p_tabs[0] : p_tabs[p_count - 1] - p_tabs[p_count - 2];
}

void OXTField::drawrect(OXTDC *dc, const OXTRectangle &dirty)
{
	OXTRectangle frect = getfrect();
	OXTRectangle trect = OXTU_intersect_rect(getshownrect(), dirty);
	OXTRectangle grect = frect;
	OXTRectangle textrect = frect;
	if (trect.width != 0 && trect.height != 0)
	{
		dc->save();
		dc->cliprect(trect);
		
		// MW-2008-07-23: [[ Bug ]] Previously the background wouldn't be repainted if
		//   linkstart != NULL and this was the field containing it. This caused redraw
		//   oddness on Windows, so have removed the clause.
		if (flags & F_OPAQUE)
		{
			// MW-2010-07-20: Under GTK, field borders are actually 3 pixels, not 2. So
			//   here we take this into account by only filling from an extra pixel in.
			// (OXT-Beyond: but not those that the theme does not draw. They keep
			// theirs with GTK 2, whose look is as it was.)
			OXTRectangle t_fill_rect;
			if (getflag(F_SHOW_BORDER) && borderwidth == DEFAULT_BORDER && IsNativeGTK() &&
			    (getflag(F_3D) || !OXTThemeGetCurrent()->iswidgetsupported(WTHEME_TYPE_TEXTFIELD_FILL)))
				t_fill_rect = OXTU_intersect_rect(OXTU_reduce_rect(frect, 1), dirty);
			else
				t_fill_rect = trect;

			setfillforeground(dc);
			dc->fillrect(t_fill_rect);
		}

		// Reduce the textrect by horizontal margins.
		textrect.x += leftmargin;
		if (textrect.width > leftmargin + rightmargin)
			textrect.width -= leftmargin + rightmargin;
		else
			textrect.width = 0;

		// Draw the leader lines (if required).
		trect = OXTU_intersect_rect(trect, textrect);
		if (flags & F_FIXED_HEIGHT && (flags & F_SHOW_LINES || state & CS_SIZE))
		{
			dc->setforeground(dc->getblack());
			dc->setlineatts(1, LineOnOffDash, CapButt, JoinBevel);
			dc->setdashes(0, dotlist, 2);
			
			int32_t x, y;
			x = textrect . x - 2 - textx;
			// (fixeda is less than nothing when a line is lower than the deepest letter)
			y = cury + frect.y + fixeda - TEXT_Y_OFFSET;
			while(y <= trect.y + trect.height)
			{
				if (y >= trect.y)
					OXTParagraphDrawEdge(dc, x, y, x + OXTU_max(textrect . width + 4, gettextwidth()), y);
				y += fixedheight;
			}
			
			dc -> setlineatts(0, LineSolid, CapButt, JoinBevel);
		}

		uint2 fontstyle;
		fontstyle = gettextstyle();
		
		setforeground(dc, DI_FORE, False);

		// Compute the find range.
		OXTParagraph *foundpgptr = NULL;
		findex_t fstart = 0;
		findex_t fend = 0;
		if (foundlength != 0)
		{
			fstart = foundoffset;
			fend = foundoffset + foundlength;
			foundpgptr = indextoparagraph(paragraphs, fstart, fend);
		}

		// Compute the composition range.
		OXTParagraph *comppgptr = NULL;
		findex_t compstart,compend;
		compstart = compend = 0;
		if (composelength)
		{
			compstart = composeoffset;
			compend = composeoffset+composelength;
			comppgptr = indextoparagraph(paragraphs, compstart, compend);
		}

		// MW-2012-01-10: [[ Field Metrics ]] Compute the top-left of the current
		//   paragraph content in card co-ords.
		int32_t x, y;
		OXTParagraph *pgptr;
		pgptr = curparagraph;
		x = getcontentx();
		y = cury + getcontenty();

		// MW-2012-01-25: [[ FieldMetrics ]] Compute the layout width.
		int32_t t_layout_width;
		t_layout_width = getlayoutwidth();

		// MW-2012-01-25: [[ FieldMetrics ]] Compute the selection offset / width.
		int32_t sx, swidth;
		if (getflag(F_LIST_BEHAVIOR))
			sx = frect . x, swidth = frect . width;
		else
			sx = x, swidth = t_layout_width;

		int32_t a = 0;
		int32_t d = 0;
		if (flags & F_FIXED_HEIGHT)
		{
			a = fixeda;
			d = fixedd;
		}

        // Calculate the total heights of all paragraphs for vertical centring
        // purposes (this is currently only for combo box entry fields)
        if (parent && parent->gettype() == CT_BUTTON)
        {
            coord_t t_totalpgheight;
            t_totalpgheight = 0.0f;
            OXTParagraph* t_pg = pgptr;
            do
            {
                t_totalpgheight += pgptr->getheight(fixedheight);
                t_pg = t_pg->next();
            }
            while (t_pg != paragraphs);
            
            // Single-line fields look better when centred slightly differently
            bool t_single_line;
            t_single_line = paragraphs->next() == paragraphs && t_pg->getlines() != nil && t_pg->getlines()->next() == t_pg->getlines();
            if (t_single_line)
            {
                t_totalpgheight -= paragraphs->getlines()->GetLeading();
            }
            
            // Adjust the drawing y coordinate to account for centring
            if (t_totalpgheight < getfheight())
            {
                // Amount of unused space in the field
                coord_t t_spare;
                t_spare = getfheight() - t_totalpgheight;

                if (t_single_line)
                    y += t_spare/2 + (paragraphs->getlines()->GetAscent() - paragraphs->getlines()->GetDescent())/4;
                else
                    y += t_spare/2;
            }
        }
        
		// OXT-Beyond: what a line shows can be a little above or below its place
		//   (gettextoverhang). When only a part of the field is drawn anew, that
		//   part gets the same as when all of it is: from every paragraph that
		//   has its place in the field, also what is there of those beside it.
		//   And the grids below the text begin where it ends, not where the
		//   part does. The lines of vGrid are from the top of the field when
		//   the text leaves some of it free, so they were drawn across the
		//   paragraphs that have tabs of their own, wherever text was edited.
		int32_t t_above, t_below;
		gettextoverhang(t_above, t_below);
		int32_t t_field_bottom;
		t_field_bottom = textrect.y + textrect.height;

		int32_t pgheight;
		do
		{
            pgheight = pgptr->getheight(fixedheight);
			
			// MW-2012-03-15: [[ Bug 10069 ]] A paragraph might render a grid line above or below
			//   so make sure we render paragraphs above and below the apparant limits.
			if (y + pgheight >= textrect.y && y <= t_field_bottom &&
			    y + pgheight + t_below >= trect.y && y - t_above <= trect.y + trect.height)
			{
				pgptr->draw(dc, x, y, a, d,
				            pgptr == foundpgptr ? fstart : 0,
				            pgptr == foundpgptr ? fend : 0,
				            pgptr == comppgptr ? compstart : 0,
				            pgptr == comppgptr ? compend : 0,
				            pgptr == comppgptr ? composeconvertingsi : 0,
				            pgptr == comppgptr ? composeconvertingei : 0,
				            t_layout_width, pgheight, sx, swidth,
							fontstyle);
			}
			y += pgheight;
			pgptr = pgptr->next();
		}
		while (y < t_field_bottom && pgptr != paragraphs);

		// MW-2012-03-15: [[ Bug 10069 ]] If we have hGrid set on the field, then render grid lines
		//   to fill the rest of the field using the last pgheight we had.
		if (getflag(F_HGRID))
		{
			setforeground(dc, DI_BORDER, False);
			
            // SN-2014-09-10: [[ Bug 13374 ]] If the last line is hidden, the we take the field's lineheight.
            // OXT-Beyond: (that is 0 when the lines have no fixed height, and then this went on
            //   for ever: the height that they have by the field's font, in its place)
            if (pgheight == 0)
                pgheight = fixedheight != 0 ? fixedheight : OXTU_max(gettextheight(), 1);
            
            int32_t cy;
            cy = y + pgheight;
            while(cy < grect . y + grect . height)
            {
                if (y >= grect . y)
                    OXTParagraphDrawEdge(dc, grect . x, cy, grect . x + grect . width, cy);
                cy += pgheight;
            }
		}
		
		// MW-2012-03-15: [[ Bug 10069 ]] If we have vGrid set on the field, then render grid lines
		//   using field tabStops in bottom part of field.
		if (getflag(F_VGRID) && y < grect . y + grect . height)
		{
			uint2 *t;
			uint2 nt;
			Boolean fixed;
			gettabs(t, nt, fixed);
			const int32_t t_step = OXTFieldGetGridStep(t, nt);
			
			setforeground(dc, DI_BORDER, False);
			
			// MW-2012-03-19: [[ Bug 10069 ]] Replicate the exact same calculation as at paragraph
			//   level, otherwise a strange 'shift' occurs.
			int32_t t_delta;
			t_delta = getcontentx() - 1;
			
			uint2 ct = 0;
			int4 t_x;
			t_x = t_delta + t[0];
            
			while (t_x <= grect.x + grect.width)
			{
				// MW-2012-05-03: [[ Bug 10200 ]] If set at the field level, the vGrid should start
				//   just inside the border for backwards compatibility.
				if (t_x >= grect.x)
					OXTParagraphDrawEdge(dc, t_x, grect.y, t_x, grect.y + grect.height);

				if (ct < nt - 1)
					t_x = t_delta + t[++ct];
				else if (t_step > 0)
					t_x += t_step;
				else
					break;
				
				// MW-2012-03-19: [[ FixedTable ]] If we have reached the final tab in fixed
				//   table mode, we are done.
				// PM-2014-04-08: [[ Bug 12146 ]] Setting tabstops to 2 equal numbers and then
                //  turning VGrid on, hangs LC, because this while loop ran forever
                // MW-2015-05-28: [[ Bug 12341 ]] Only stop rendering lines if in 'fixed width table'
                //   mode - indicated by the last two tabstops being the same.
                if (nt >= 2 && t[nt - 1] == t[nt - 2] && ct == nt - 1)
                    break;
			}
		}

		if (cursoron && cursorfield == this)
			drawcursor(dc, dirty);

		dc->restore();
	}
	
	trect = OXTU_intersect_rect(rect, dirty);
	if (flags & F_HSCROLLBAR)
	{
		OXTRectangle hrect = OXTU_intersect_rect(hscrollbar->getrect(), trect);
		if (hrect.width != 0 && hrect.height != 0)
		{
			dc->save();
			dc->cliprect(hrect);
			
			// MW-2011-09-06: [[ Redraw ]] Render the scrollbar normally (not as a sprite).
			hscrollbar->draw(dc, hrect, false, false);
			
			dc->restore();
		}
	}
	if (showsvscrollbar())
	{
		OXTRectangle vrect = OXTU_intersect_rect(vscrollbar->getrect(), trect);
		if (vrect.width != 0 && vrect.height != 0)
		{
			dc->save();
			dc->cliprect(vrect);
			
			// MW-2011-09-06: [[ Redraw ]] Render the scrollbar normally (not as a sprite).
			vscrollbar->draw(dc, vrect, false, false);
			
			dc->restore();
		}
	}
}

// (The rect is what is selected beside the text of a line. Where the text goes on behind the
// edge of the field, the right edge of the rect is that of the field, and its left one is the
// end of the text: so there is an edge at the side of the field)
void OXTField::draw3dhilite(OXTDC *dc, const OXTRectangle32 &trect)
{
	if (flags & F_3D_HILITE)
	{
		draw3d(dc, trect, ETCH_RAISED, borderwidth);
		parent->setforeground(dc, DI_FORE, False);
	}
}

////////////////////////////////////////////////////////////////////////////////

// A part of a selection has a width below 0 where it ends before it begins: the
//   line begins left of where selections do, as one does that is wider than the
//   field and at its right side, or the selection begins in the text of a cell
//   that the cell has no room for. Nothing of such a part is seen. When all that
//   follows it in the row is selected too, the row is filled up to the edge of
//   the field.
static void OXTParagraphFillSelection(OXTDC *dc, const OXTRectangle32& p_rect, bool p_to_end)
{
	int32_t t_width;
	t_width = p_rect.width;
	if (t_width < 0)
		t_width = p_to_end ? UINT16_MAX : 0;
	OXTParagraphFillRect(dc, p_rect.x, p_rect.y, t_width, p_rect.height);
}

// MW-2008-04-02: [[ Bug 6259 ]] Make sure front and back hilites are only
//   drawn if appropriate.
void OXTParagraph::fillselect(OXTDC *dc, OXTLine *lptr, int32_t x, int32_t y, int32_t height, int32_t sx, int32_t swidth)
{
	findex_t i, l;
	lptr->GetRange(i, l);
	if ((state & PS_FRONT && lptr == lines)
	        || (state & PS_BACK && lptr == lines->prev())
	        || (endindex >= i && startindex < i + l))
	{
        OXTRectangle32 srect;
        
        bool t_show_front;
		t_show_front = (state & PS_FRONT) != 0 && (parent -> getflag(F_LIST_BEHAVIOR) || this != parent -> getparagraphs() || lptr != lines);

		bool t_show_back;
		t_show_back = (state & PS_BACK) != 0 && (parent -> getflag(F_LIST_BEHAVIOR) || this != parent -> getparagraphs() -> prev() || lptr != lines -> prev());

        bool t_show_all;
        t_show_all = t_show_front && t_show_back;
        
        // Whether the selection goes on behind the end of this line
        bool t_to_end;
        t_to_end = t_show_back || endindex > i + l;

        // Do some adjustment of the start/end indices for block drawing purposes
        // (This is needed so that we have valid indices when highlighting comboboxes)
        findex_t startindex_draw, endindex_draw;
        startindex_draw = t_show_front ? i : startindex;
        endindex_draw = t_show_back ? i + l : endindex;
		
		// MW-2012-03-19: [[ Bug 10069 ]] The padding to use vertically depends on
		//   the vgrid property and such.
		int32_t t_padding;
		t_padding = getvpadding();
		
		// MW-2012-03-16: [[ Bug ]] Make sure padding is taken into account for
		//   the first and last lines in a paragraph.
		if (lptr == lines)
		{
			y -= t_padding;
			height += t_padding;
		}
		
		if (lptr == lines -> prev())
			height += t_padding;

		srect.y = y;
		srect.height = height;

		// MW-2012-09-04: [[ Bug 9759 ]] Adjust any pattern origin to scroll with text.
		parent->setforeground(dc, DI_HILITE, False, True);
		// MW-2012-11-22: [[ Bug 9759 ]] In listBehavior fields make hilite pattern origin
		//   top left of line.
		parent->adjustpixmapoffset(dc, DI_HILITE, parent -> getflag(F_LIST_BEHAVIOR) ? y + parent -> gettexty() - parent -> getcontenty() - TEXT_Y_OFFSET : 0);

		// MW-2012-01-08: [[ Paragraph Spacing ]] If we are the first line and
		//   the 'front' selection is being shown, then render the hilite over
		//   the space above the paragraph.
		if (t_show_front && lptr == lines)
		{
			// MW-2012-03-16: [[ Bug ]] The topmargin includes padding, which we
			//   don't want.
			int32_t t_space_height;
			t_space_height = computetopmargin() - t_padding;

			OXTParagraphFillRect(dc, OXTRectangle32Make(sx, y - t_space_height, swidth, t_space_height));
		}
        
        // MW-2012-03-15: [[ Bug ]] If we have an implicit grid line, then don't fill over it!
		if (computetopborder() == 0 && gethgrid())
		{
			srect . y += 1;
			srect . height -= 1;
		}
        
        // Iterate over the blocks in the line
        OXTBlock *firstblock, *lastblock;
        lptr->getblocks(firstblock, lastblock);
        OXTBlock *bptr = firstblock;
        OXTSegment *sgptr = segments;
        
        // AL-2014-08-13: [[ Bug 13108 ]] Use left and right of segments for boundaries of fill rect if necessary
        bool t_segment_front, t_segment_back, t_whole_segment;
        
        do
        {
            t_segment_front = false;
            t_segment_back = false;
            t_whole_segment = false;
            
            // Is part of this block selected?
            findex_t bi, bl;
            bptr->GetRange(bi, bl);
            
            // AL-2014-07-29: [[ Bug 12951 ]] Selection rect should include whitespace between tabbed cells
            // If this is the first block of a segment, check if the selection covers the front of the segment.
            // SN-2014-08-22: [[ Bug 13249 ]] startindex and endindex are not set when hiliting the whole line of a field.
            if (bptr == sgptr -> GetFirstBlock() && endindex > bi && (startindex < bi || (t_show_front && (startindex == bi || startindex == INT32_MAX))))
            {
                t_segment_front = true;
                findex_t ei, el;
                OXTBlock *t_seg_last = sgptr -> GetLastBlock();
                t_seg_last -> GetRange(ei, el);
                
                if (endindex > ei + el || (t_show_back && endindex == bi + bl))
                    t_whole_segment = true;
            }
            
            // If this is the last block of a segment, check if the selection covers the back of the segment.
            // SN-2014-08-22: [[ Bug 13249 ]] startindex and endindex are not set when hiliting the whole line of a field.
            if (!t_whole_segment && bptr == sgptr -> GetLastBlock() && startindex < bi + bl &&
                ((sgptr -> next() != segments && endindex > bi + bl) || (t_show_back && (endindex == bi + bl || endindex == INT32_MAX))))
                t_segment_back = true;

             // If selection covers the whole segment, we can fill it and skip to the first block of the next segment.           
            if (t_whole_segment)
            {
                srect . x  = x + sgptr -> GetLeft();
                srect . width = sgptr -> GetWidth();
                OXTParagraphFillRect(dc, srect);
                
                bptr = sgptr -> GetLastBlock();
            }
            else if (t_show_all || (startindex <= bi + bl && endindex >= bi))
            {
                findex_t si, ei;
                if (startindex_draw > bi)
                    si = startindex_draw;
                else
                    si = bi;
                if (endindex_draw < bi + bl)
                    ei = endindex_draw;
                else
                    ei = bi + bl;
                
                // Get the X coordinates for the selection
                coord_t bix, bex;
                // SN-2014-08-14: [[ Bug 13106 ]] GetCursorX includes the cell padding, which we don't want
                bix = bptr->GetCursorX(si) - sgptr -> GetPadding();
                bex = bptr->GetCursorX(ei) - sgptr -> GetPadding();
                
                // AL-2014-07-17: [[ Bug 12823 ]] Include segment offset in the block coordinate calculation
                // Re-ordering will be required if the block is RTL
                if (bix > bex)
                {
                    coord_t t_temp;
                    t_temp = bix;
                    bix  = bex;
                    bex = t_temp;
                }
                
                coord_t temp_x,temp_width;

                if (t_segment_front)
                    temp_x = x + sgptr -> GetLeft();
                else
                    temp_x = x + sgptr -> GetLeftEdge() + bix;
                
                // AL-2014-07-29: [[ Bug 12951 ]] If selection traverses a segment boundary, include the boundary in the fill rect.
                
                srect.x = OXTFieldPlaceFromReal(temp_x);
                
                if (t_segment_back)
                    temp_width = x + sgptr -> GetRight() - srect . x;
                else
                    temp_width = x + sgptr -> GetLeftEdge() + bex - srect . x;
                
                srect.width = OXTFieldPlaceFromReal(temp_width);
                
                // Draw this block
                OXTParagraphFillSelection(dc, srect, t_to_end);
            }
            
            // AL-2014-03-28: [[ Bug 11960 ]] Break out of the loop if we have dealt with the last block
            //  in this line, otherwise GetCursorX will not be happy with the index passed to it.
            if (bptr == lastblock)
                break;
            
            bptr = bptr->next();
            
            // AL-2014-07-17: [[ Bug 12823 ]] Block origin is relative to the segment, so keep track
            //  of the current segment to get correct selection coordinates.
            // Advance to the next segment, if necessary
            if (sgptr->next()->GetFirstBlock() == bptr)
                sgptr = sgptr->next();
        }
        while (bptr != firstblock);
        
        // Draw the left-hand side, if required
        if (t_show_front || startindex < i)
        {
            // AL-2014-07-30: [[ Bug 12924 ]] Get first visual block in the line for front selection fill
            OXTBlock *t_first_visual = lptr -> GetFirstSegment() -> GetFirstVisualBlock();
            
            srect.x = sx;
            // AL-2014-07-17: [[ Bug 12951 ]] Include segment offset in the block coordinate calculation
            srect.width = OXTFieldPlaceFromReal(x + lptr -> GetFirstSegment() -> GetLeftEdge() + t_first_visual->getorigin() - sx);
            OXTParagraphFillSelection(dc, srect, t_to_end);
        }
        
        // Draw the right-hand side, if required
        if (t_to_end)
        {
            // AL-2014-07-17: [[ Bug 12951 ]] Include segment offset in the block coordinate calculation
            // SN-2014-09-11: [[ Bug 13407 ]] Include the part not drawn in case of text overflow
            srect.x = OXTFieldPlaceFromReal(x + lptr -> GetLastSegment() -> GetRightEdge());
            srect.width = swidth - (srect.x - sx);
            OXTParagraphFillSelection(dc, srect, t_to_end);
        }
        

		//dc->fillrect(srect);

		// MW-2012-01-08: [[ Paragraph Spacing ]] If we are the last line and
		//   the 'back' selection is being shown, then render the hilite over
		//   the space above the paragraph.
		if (t_show_back && lptr -> next() == lines)
		{
			// MW-2012-03-16: [[ Bug ]] The bottommargin includes padding, which
			//   we don't want.
			int32_t t_space_height;
			t_space_height = computebottommargin() - t_padding;

			OXTParagraphFillRect(dc, OXTRectangle32Make(sx, y + height, swidth, t_space_height));
		}
		parent->setforeground(dc, DI_FORE, False, True);
		if (srect.width >= 0 || t_to_end)
			parent->draw3dhilite(dc, srect);
	}
}

//draw box around found text
void OXTParagraph::drawcomposition(OXTDC *dc, OXTLine *lptr, int32_t x, int32_t y, int32_t height, findex_t compstart, findex_t compend, findex_t compconvstart, findex_t compconvend)
{
	findex_t i, l;
	lptr->GetRange(i, l);
	if (compstart >= i || compend >= i)
	{
		OXTRectangle32 srect;
		srect.x = x;
		srect.y = y;
		srect.height = height;
		if (compstart > i)
			srect.x = OXTFieldPlaceFromReal(srect.x + lptr->GetCursorXPrimary(compstart, moving_forward));
		if (compend > i + l)
			srect.width = lptr->getwidth() - (srect.x - x);
		else
			srect.width = OXTFieldPlaceFromReal(x + lptr->GetCursorXPrimary(compend, moving_forward) - srect.x);

		// OXT-Beyond: the same for text that goes from right to left as in drawfound.
		coord_t t_left, t_right;
		if (lptr->GetRightToLeftExtents(compstart, compend, t_left, t_right))
		{
			srect.x = OXTFieldPlaceFromReal(x + t_left);
			srect.width = OXTFieldPlaceFromReal(t_right - t_left);
		}
		dc->setforeground(dc->getgray());
		OXTParagraphDrawEdge(dc, srect.x, srect.y + srect.height - 1, srect.x + srect.width,
		                     srect.y + srect.height - 1);
		dc->setforeground(dc->getblack());
		dc->setlineatts(2, LineSolid, CapButt, JoinBevel);
		if (compconvstart != compconvend)
		{
			compconvstart += compstart;
			compconvend += compstart;
			srect.x = x;
			srect.y = y;
			srect.height = height;
			if (compconvstart > i)
				srect.x = OXTFieldPlaceFromReal(srect.x + lptr->GetCursorXPrimary(compconvstart, moving_forward));
			if (compconvend > i + l)
				srect.width = lptr->getwidth() - (srect.x - x);
			else
				srect.width = OXTFieldPlaceFromReal(x + lptr->GetCursorXPrimary(compconvend, moving_forward) - srect.x);
			if (lptr->GetRightToLeftExtents(compconvstart, compconvend, t_left, t_right))
			{
				srect.x = OXTFieldPlaceFromReal(x + t_left);
				srect.width = OXTFieldPlaceFromReal(t_right - t_left);
			}

			OXTParagraphDrawEdge(dc, srect.x, srect.y + srect.height - 1, srect.x + srect.width,
			                     srect.y + srect.height - 1);
		}
		else
			if (IsMacLFAM())
				OXTParagraphDrawEdge(dc, srect.x, srect.y + srect.height - 1, srect.x + srect.width,
				                     srect.y + srect.height - 1);
		dc->setlineatts(0, LineSolid, CapButt, JoinBevel);
		parent->setforeground(dc, DI_FORE, False, True);
	}
}

// MW-2007-07-05: [[ Bug 110 ]] - Make sure the find box is continued over multiple lines
void OXTParagraph::drawfound(OXTDC *dc, OXTLine *lptr, int32_t x, int32_t y, int32_t height, findex_t fstart, findex_t fend)
{
	findex_t i, l;
	lptr->GetRange(i, l);
	if (fstart < i + l && fend > i)
	{
		OXTRectangle32 srect;
		srect.x = x;
		srect.y = y;
		srect.height = height;

		bool t_has_start;
		t_has_start = fstart >= i;
		if (fstart > i)
			srect.x = OXTFieldPlaceFromReal(srect.x + lptr->GetCursorXPrimary(fstart, moving_forward));

		bool t_has_end;
		t_has_end = fend <= i + l;
		if (fend > i + l)
			srect.width = lptr->getwidth() - (srect.x - x);
		else
			srect.width = OXTFieldPlaceFromReal(x + lptr->GetCursorXPrimary(fend, moving_forward) - srect.x);

		// OXT-Beyond: where the letters go from right to left, the end is to the left of
		//   the start. The box went from there to the right edge of the field (inherited
		//   from LiveCode).
		coord_t t_left, t_right;
		if (lptr->GetRightToLeftExtents(fstart, fend, t_left, t_right))
		{
			srect.x = OXTFieldPlaceFromReal(x + t_left);
			srect.width = OXTFieldPlaceFromReal(t_right - t_left);

			// Where the text goes on in another line, the box is open on that side.
			if (getbasetextdirection() == kOXTTextDirectionRTL)
				std::swap(t_has_start, t_has_end);
		}

		parent->setforeground(dc, DI_FORE, False, True);
		if (t_has_start && t_has_end)
			dc->drawrect(OXTRectangle32CropToOXTRectangle(srect));
		else
		{
			OXTParagraphDrawEdge(dc, srect . x, srect . y, srect . x + srect . width - 1, srect . y);
			OXTParagraphDrawEdge(dc, srect . x, srect . y + srect . height - 1, srect . x + srect . width - 1, srect . y + srect . height - 1);
			if (t_has_start)
				OXTParagraphDrawEdge(dc, srect . x, srect . y, srect . x, srect . y + srect . height - 1);
			if (t_has_end)
				OXTParagraphDrawEdge(dc, srect . x + srect . width - 1, srect . y, srect . x + srect . width - 1, srect . y + srect . height - 1);
		}
	}
}

//draw text of paragraph
// OXT-Beyond: the paragraph's own backgroundColor, when it has one
bool OXTParagraph::getownbackcolor(OXTColor &r_color) const
{
	if (attrs == nil || (attrs -> flags & PA_HAS_BACKGROUND_COLOR) == 0)
		return false;
	OXTColorSetPixel(r_color, attrs -> background_color);
	return true;
}

void OXTParagraph::draw(OXTDC *dc, int32_t x, int32_t y, int32_t fixeda,
                       int32_t fixedd, findex_t fstart, findex_t fend, findex_t compstart,
                       findex_t compend, findex_t compconvstart, findex_t compconvend,
                       int32_t textwidth, int32_t pgheight, int32_t sx, int32_t swidth, uint2 pstyle)
{
	if (lines == NULL)
		return;
		
	// MW-2012-03-05: [[ HiddenText ]] If the paragraph is not visible, then don't draw
	//   anything.
	if (gethidden())
		return;

	OXTRectangle t_clip;
	t_clip = dc -> getclip();
	
	dc->save();

	coord_t ascent, descent, leading, linespace;
	ascent = fixeda;
	descent = fixedd;
    leading = 0;

	// MW-2012-03-16: [[ Bug 10001 ]] Compute the paragraph offset (from leftmargin) and minimal width.
	int32_t t_paragraph_offset, t_paragraph_width;
	computeparaoffsetandwidth(t_paragraph_offset, t_paragraph_width);

	// MW-2012-03-15: [[ Bug 10001 ]] Compute the selection offset and width. Notice that
	//   the width is at least the textwidth.
	// OXT-Beyond: it goes up to the right margin of what is seen. In a field that is scrolled to the right the color
	//   of the lines in a selection, and of a hilited one, ended as far before that, or none of it was seen
	//   (inherited from LiveCode).
	int32_t t_select_x, t_select_width;
	t_select_x = x;
	t_select_width = OXTMax(t_paragraph_width, OXTFieldPlaceFromReal(double(textwidth) + parent -> gettextx()));

	// If the field is in listbehavior mode the selection fill also covers the left and
	// right margins.
	if (parent -> getflag(F_LIST_BEHAVIOR))
	{
		t_select_x -= parent -> getleftmargin() + DEFAULT_BORDER - parent -> getborderwidth();
		t_select_width += parent -> getleftmargin() + parent -> getrightmargin() + 2 * DEFAULT_BORDER - 2 * parent -> getborderwidth();
	}

	// MW-2012-01-25: [[ ParaStyles ]] Compute the inner and outer rects of the
	//   paragraph.
	OXTRectangle32 t_outer_rect, t_inner_rect;
	computerects(x, y, textwidth, t_paragraph_width, pgheight, t_outer_rect, t_inner_rect); 

	// MW-2012-02-09: [[ ParaStyles ]] Compute the inner rect excluding padding (for
	//   border and background rendering).
	// MW-2012-03-19: [[ Bug 10069 ]] Make sure the appropriate h/v padding is used to
	//   adjust the rect.
	OXTRectangle32 t_inner_border_rect;
	t_inner_border_rect . x = t_inner_rect . x - gethpadding();
	t_inner_border_rect . width = t_inner_rect . width + 2 * gethpadding();
	t_inner_border_rect . y = t_inner_rect . y - getvpadding();
	t_inner_border_rect . height = t_inner_rect . height + 2 * getvpadding();

	// MW-2012-02-10: [[ FixedTable ]] Adjust the rects to take into account any
	//   fixed width table mode.
	adjustrectsfortable(t_inner_border_rect, t_outer_rect);

	// MW-2012-01-25: [[ ParaStyles ]] If the paragraph has a background color
	//   then fill it in.
	// OXT-Beyond: its words are on that colour until its lines are drawn
	//   (OXTField::setwordsback, getlegacywords)
	OXTColor t_words_back;
	const OXTColor *t_old_words_back = nil;
	bool t_has_words_back = false;
	if (attrs != nil && (attrs -> flags & PA_HAS_BACKGROUND_COLOR) != 0)
	{
		OXTColor t_color;
		OXTColorSetPixel(t_color, attrs -> background_color);
		dc -> setforeground(t_color);
		OXTParagraphFillRect(dc, t_inner_border_rect . x, t_inner_border_rect . y, t_inner_border_rect . width, t_inner_border_rect . height);
		t_words_back = t_color;
		t_old_words_back = parent -> setwordsback(&t_words_back);
		t_has_words_back = true;
		parent->setforeground(dc, DI_FORE, False, True);
	}

	// Compute the top of the first line.
	int32_t t_current_y;
	t_current_y = t_inner_rect . y;

	findex_t si, ei;
	getselectionindex(si, ei);

	// OXT-Beyond: the lines that are drawn are those that have their place in
	//   the field, and show something in the part of it that is drawn anew
	//   (OXTField::drawrect). The first and the last line also show the
	//   selection in the space around the paragraph.
	OXTRectangle t_field_rect;
	t_field_rect = parent -> getfrect();
	int32_t t_above, t_below;
	parent -> gettextoverhang(t_above, t_below);

	// OXT-Beyond: (this was asked of fixeda, which is 0 as well when the deepest
	//   text goes as far down as a line is high. The lines were then drawn with
	//   their own heights, in other places than those where a click finds them)
	bool t_own_heights;
	t_own_heights = parent -> getfixedheight() == 0;

	OXTLine *lptr;
	lptr = lines;
	do
	{
		if (t_own_heights)
		{
			ascent = lptr -> GetAscent();
			descent = lptr -> GetDescent();
            leading = lptr -> GetLeading();
		}
        
        linespace = ascent + descent + leading;

		int32_t t_shown_top, t_shown_bottom;
		t_shown_top = t_current_y - t_above - (lptr == lines ? computetopmargin() : 0);
		t_shown_bottom = OXTRealToInteger<int32_t>(t_current_y + ceilf(linespace) + t_below + (lptr -> next() == lines ? computebottommargin() : 0));

		if (t_current_y < t_field_rect . y + t_field_rect . height && t_current_y + ascent + descent > t_field_rect . y &&
		    t_shown_top < t_clip . y + t_clip . height && t_shown_bottom > t_clip . y)
		{
			int32_t t_current_x;
			t_current_x = t_inner_rect . x + computelineinneroffset(t_inner_rect . width, lptr);

			if (startindex != endindex || state & PS_FRONT || state & PS_BACK)
				fillselect(dc, lptr, t_current_x, t_current_y, OXTFieldPlaceFromReal(ceilf(linespace)), t_select_x, t_select_width);

			uint32_t t_list_style;
			t_list_style = getliststyle();
			if (t_list_style != kOXTParagraphListStyleNone && t_list_style != kOXTParagraphListStyleSkip && lptr == lines)
			{
				char t_index_buffer[PG_MAX_INDEX_SIZE];
				const char *t_string;
				uint32_t t_string_length;
				bool t_is_unicode;
				if (t_list_style < kOXTParagraphListStyleNumeric)
				{
					switch(t_list_style)
					{
					case kOXTParagraphListStyleDisc:
						t_string = (const char *)L"\u2022";
						break;
					case kOXTParagraphListStyleCircle:
						t_string = (const char *)L"\u25E6";
						break;
					case kOXTParagraphListStyleSquare:
						t_string = (const char *)L"\u25AA";
						break;
					}
					// OXT-Beyond: one character. This was 2, its bytes, from
					// when drawtext took bytes: the zero that ends the string
					// was drawn too, and Windows could not print a PDF of it.
					t_string_length = 1;
					t_is_unicode = true;
				}
				else
				{
					computeliststyleindex(parent -> getparagraphs() -> prev(), t_index_buffer, t_string, t_string_length);
					t_is_unicode = false;
				}

				// MW-2012-02-06: [[ Bug ]] If the front part of the paragraph is selected,
				//   then make sure we change color to background, draw text, then reset to
				//   foreground.
				if ((state & PS_FRONT) != 0 && this != parent -> getparagraphs())
				{
					// MW-2012-03-07: [[ Bug 10059 ]] Set the text color appropriately for the
					//   list labels.
					if (IsMacLF() && !parent->isautoarm())
					{
						OXTPatternRef t_pattern;
						int2 t_x, t_y;
						OXTColor fc, hc;
						// (as OXTBlock::draw)
						if (parent->getforecolor(DI_FORE, False, True, fc, t_pattern, t_x, t_y, dc -> gettype(), parent) &&
						    parent->getforecolor(DI_HILITE, False, True, hc, t_pattern, t_x, t_y, dc -> gettype(), parent) &&
						    OXTColorGetPixel(hc) == OXTColorGetPixel(fc))
							parent->setforeground(dc, DI_BACK, False, True);
					}
					else
						parent->setforeground(dc, DI_BACK, False, True);
				}
                
                OXTAutoStringRef t_stringref;
                if (t_is_unicode)
                    OXTMust(OXTStringCreateWithChars((const unichar_t*)t_string, t_string_length, &t_stringref));
                else
                    OXTMust(OXTStringCreateWithNativeChars((const char_t*)t_string, t_string_length, &t_stringref));
                
                dc -> drawtext(t_current_x - getlistlabelwidth(), OXTRealToInteger<int2>(ceilf(t_current_y + ascent - 1)), *t_stringref, parent->getfontref(), false);
                
				if ((state & PS_FRONT) != 0 && this != parent -> getparagraphs())
					parent -> setforeground(dc, DI_FORE, False, True);
			}

			// OXT-Beyond: a line above or below the part that is drawn is drawn for
			//   the ends of its letters. On a page, its links would be places to
			//   click where nobody sees them.
			bool t_links;
			t_links = t_current_y < t_clip . y + t_clip . height && t_current_y + ascent + descent > t_clip . y;

			lptr->draw(dc, t_current_x, OXTFieldPlaceFromReal(ceilf(t_current_y + ascent - 1)), si, ei, *m_text, pstyle, t_links);
			if (fstart != fend)
				drawfound(dc, lptr, t_current_x, t_current_y, OXTFieldPlaceFromReal(ceilf(linespace)), fstart, fend);
			if (compstart != compend)
				drawcomposition(dc, lptr, t_current_x, t_current_y, OXTFieldPlaceFromReal(ceilf(linespace)), compstart, compend, compconvstart, compconvend);
		}

		t_current_y = OXTMin(t_current_y + OXTFieldPlaceFromReal(ceilf(linespace)), (int32_t)kOXTFieldFarthestPlace);

		lptr = lptr->next();
	}
	while (lptr != lines);

	dc->restore();

	if (t_has_words_back)
		parent -> setwordsback(t_old_words_back);
	
	// MW-2012-01-08: [[ Paragraph Border ]] Render the paragraph's border (if
	//   any).
	if (!OXTU_equal_rect(t_inner_border_rect, t_outer_rect) || gethgrid() || getvgrid())
	{
		if (attrs != nil && (attrs -> flags & PA_HAS_BORDER_COLOR) != 0)
		{
			OXTColor t_color;
			OXTColorSetPixel(t_color, attrs -> border_color);
			dc -> setforeground(t_color);
		}
		else
		{
			// MW-2012-09-04: [[ Bug 9759 ]] Adjust any pattern origin to scroll with text.
			parent->setforeground(dc, DI_BORDER, False, True);
			parent->adjustpixmapoffset(dc, DI_BORDER);
		}

		// MW-2012-03-15: [[ Bug 10069 ]] If we have no border, and hgrid is set on the parent but not
		//   this paragraph we are in compatibility mode. This means:
		//     1) No top line is rendered.
		//     2) The hgrid lines extend full width of field.
		bool t_compat_hgrid;
		t_compat_hgrid = (attrs == nil || !(attrs -> flags & PA_HAS_HGRID)) && (parent -> getflags() & F_HGRID) != 0 && getborderwidth() == 0;

		// Fill the top border - slightly complicated by the need to handle the
		// implicit 'grid' case.
		// MW-2012-03-15: [[ Bug 10069 ]] Skip rendering the top border if in hgrid compat mode.
		if (!t_compat_hgrid)
		{
			if (!gethgrid() || !elidetopborder() || this == parent -> getparagraphs())
				OXTParagraphFillRect(dc, t_outer_rect . x, t_outer_rect . y, t_outer_rect . width, OXTMax(gethgrid() ? 1 : 0, t_inner_border_rect . y - t_outer_rect . y));
			else
			{
				OXTRectangle32 t_prev_inner, t_prev_outer;
				prev() -> computerects(x, y, textwidth, prev() -> getwidth(), pgheight, t_prev_outer, t_prev_inner);
				
				// MW-2012-02-10: [[ FixedTable ]] The adjustrects method uses both rects so make
				//   sure we adjust the prev inner rect for padding.
				// MW-2012-03-19: [[ Bug 10069 ]] Make sure the appropriate h/v padding is used to
				//   adjust the rect.
				// MW-2013-08-08: [[ Bug 10616 ]] Previously was making t_prev_inner equal to t_inner_rect
				//   adjusted for padding, causing incorrect length of hline.
				t_prev_inner . x = t_prev_inner . x - prev() -> gethpadding();
				t_prev_inner . width = t_prev_inner . width + 2 * prev() -> gethpadding();
				t_prev_inner . y = t_prev_inner . y - prev() -> getvpadding();
				t_prev_inner . height = t_prev_inner . height + 2 * prev() -> getvpadding();
				
				// MW-2012-02-10: [[ FixedTable ]] Adjust the outer rect to take into account any
				//   fixed width table mode.
				prev() -> adjustrectsfortable(t_prev_inner, t_prev_outer);

				int32_t t_left, t_right;
				t_left = OXTMin(t_outer_rect . x, t_prev_outer . x);
				t_right = OXTMax(t_outer_rect . x + t_outer_rect . width, t_prev_outer . x + t_prev_outer . width);
				OXTParagraphFillRect(dc, t_left, t_outer_rect . y, t_right - t_left, OXTMax(1, t_inner_border_rect . y - t_outer_rect . y));
			}
		}

		// Fill the left border.
		OXTParagraphFillRect(dc, t_outer_rect . x, t_inner_border_rect . y, t_inner_border_rect . x - t_outer_rect . x, t_inner_border_rect . height);

		// Fill the right border.
		OXTParagraphFillRect(dc, t_inner_border_rect . x + t_inner_border_rect . width, t_inner_border_rect . y, t_outer_rect . x + t_outer_rect . width - (t_inner_border_rect . x + t_inner_border_rect . width), t_inner_border_rect . height);
		
		// Fill the bottom border - slightly complicated by the need to handle the
		// implicit 'grid' case.
		// MW-2012-03-15: [[ Bug 10069 ]] If in hgrid compat mode, render a compatibility border.
		if (!t_compat_hgrid)
		{
			int32_t t_bottom_border;
			t_bottom_border = t_outer_rect . y + t_outer_rect . height - (t_inner_border_rect . y + t_inner_border_rect . height);
			if (gethgrid() && t_bottom_border == 0 && !elidebottomborder())
				t_bottom_border = 1;
			OXTParagraphFillRect(dc, t_outer_rect . x, t_inner_border_rect . y + t_inner_border_rect . height, t_outer_rect . width, t_bottom_border);
		}
		else
			OXTParagraphFillRect(dc, parent -> getrect() . x, t_inner_border_rect . y + t_inner_border_rect . height, parent -> getrect() . width, 1);
		
		// Render the cell boundaries (if vGrid set).
		if (getvgrid())
		{
			uint2 *t;
			uint2 nt;
			Boolean fixed;
			gettabs(t, nt, fixed);
			const int32_t t_step = OXTFieldGetGridStep(t, nt);

			// MW-2012-02-10: Compute the delta between tab and field offset.
			int32_t t_delta;
			t_delta = t_inner_border_rect . x + computelineinneroffset(t_inner_border_rect . width, lines) - 1;

			// MW-2012-03-15: [[ Bug 10069 ]] Continue the vgrid lines all the way across.
			int32_t t_limit;
			t_limit = parent -> getrect() . x + parent -> getrect() . width;

			uint2 ct = 0; 
			int4 t_x = t[0] + t_delta;
			while (t_x <= t_limit)
			{
				OXTParagraphDrawEdge(dc, t_x, t_inner_border_rect . y, t_x, t_inner_border_rect . y + t_inner_border_rect . height);
				
				if (ct < nt - 1)
					t_x = t_delta + t[++ct];
				else if (t_step > 0)
					t_x += t_step;
				else
					break;

				// MW-2012-02-10: [[ FixedTable ]] If we have reached the final tab in fixed
				//   table mode, we are done.
				// MW-2013-05-20: [[ Bug 10878 ]] Tweaked conditions to work for min two tabStops
				//   rather than 3.
                // MW-2015-05-28: [[ Bug 12341 ]] Only stop rendering lines if in 'fixed width table'
                //   mode - indicated by the last two tabstops being the same.
				if (nt >= 2 && t[nt - 1] == t[nt - 2] && ct == nt - 1)
					break;
			}
		}

		parent->setforeground(dc, DI_FORE, False, True);
	}
}

////////////////////////////////////////////////////////////////////////////////

void OXTLine::draw(OXTDC *dc, int32_t x, int32_t y, findex_t si, findex_t ei, OXTStringRef p_string, uint2 pstyle, bool p_links)
{
	OXTSegment *sgptr = firstsegment;
    do
    {
        sgptr->Draw(dc, x, y, si, ei, p_string, pstyle, p_links);
        sgptr = sgptr->next();
    }
    while (sgptr->prev() != lastsegment);
}

////////////////////////////////////////////////////////////////////////////////

void OXTSegment::Draw(OXTDC *dc, coord_t p_line_origin_x, int32_t p_line_origin_y, findex_t si, findex_t ei, OXTStringRef p_text, uint16_t p_style, bool p_links)
{
    OXTBlock *bptr = m_FirstBlock;
    
    uint32_t t_flags;
    
    bool t_is_flagged;
    t_is_flagged = false;
    int32_t t_flagged_sx, t_flagged_ex;
    t_flagged_sx = 0;
    t_flagged_ex = 0;

    // Calculate the coordinates for drawing the contents of the segment
    coord_t x, y;
    if (m_HAlign == kOXTSegmentTextHAlignLeft)
    {
        // Left-hand edge of the cell
        x = p_line_origin_x + m_LeftEdge;
    }
    else if (m_HAlign == kOXTSegmentTextHAlignCenter)
    {
        // Centre of the cell minus half the length of the content
        // SN-2014-08-14: [[ Bug 13106 ]] Update to GetInnerWidth
        x = p_line_origin_x + m_LeftEdge + (GetInnerWidth() / 2) - (GetContentLength() / 2);
    }
    else if (m_HAlign == kOXTSegmentTextHAlignRight)
    {
        // Right-hand edge of the cell
        // SN-2014-08-14: [[ Bug 13106 ]] Update to GetInnerWidth
        x = p_line_origin_x + m_LeftEdge + GetInnerWidth() - GetContentLength();
    }
    else    // m_HAlign == kOXTSegmentTextHAlignJustify
    {
        { OXTUnreachable(); return; }
    }
    
    // TODO: vertical alignment
    y = p_line_origin_y;
    
    do
    {
        // MW-2012-02-27: [[ Bug 2939 ]] We need to compute whether to render the left/right
		//   edge of the box style. This is determined by whether the previous block has such
		//   a style or not.
		
		// Fetch the style of this block.
		uint2 t_this_style;
		if (!bptr -> gettextstyle(t_this_style))
			t_this_style = p_style;
		
		// Start off with 0 flags.
		t_flags = 0;
		
		// If this block has a box style then we have something to do.
		if ((t_this_style & (FA_BOX | FA_3D_BOX)) != 0)
		{
			// If we are not the first block, check the text style of the previous one.
			// Otherwise we must render the left edge.
			if (bptr != m_FirstBlock)
			{
				uint2 t_prev_style;
				if (!bptr -> prev() -> gettextstyle(t_prev_style))
					t_prev_style = p_style;
				if ((t_this_style & FA_BOX) != 0 && (t_prev_style & FA_BOX) == 0)
					t_flags |= DBF_DRAW_LEFT_EDGE;
				else if ((t_this_style & FA_3D_BOX) != 0 && (t_prev_style & FA_3D_BOX) == 0)
					t_flags |= DBF_DRAW_LEFT_EDGE;
			}
			else
				t_flags |= DBF_DRAW_LEFT_EDGE;
			
			// If we are not the last block, check the text style of the next one.
			// Otherwise we must render the right edge.
			if (bptr != m_LastBlock)
			{
				uint2 t_next_style;
				if (!bptr -> next() -> gettextstyle(t_next_style))
					t_next_style = p_style;
				if ((t_this_style & FA_BOX) != 0 && (t_next_style & FA_BOX) == 0)
					t_flags |= DBF_DRAW_RIGHT_EDGE;
				else if ((t_this_style & FA_3D_BOX) != 0 && (t_next_style & FA_3D_BOX) == 0)
					t_flags |= DBF_DRAW_RIGHT_EDGE;
			}
			else
				t_flags |= DBF_DRAW_RIGHT_EDGE;
		}
        
		// Pass the computed flags to the block to draw.
        // SN-2014-08-13: [[ Bug 13016 ]] Added a parameter for the left of the cell
		bptr->draw(dc, x + bptr->getorigin(), p_line_origin_x + m_LeftEdge, p_line_origin_x + m_RightEdge, OXTRealToInteger<int2>(y), si, ei, p_text, p_style, t_flags, p_links);

		coord_t twidth;
		twidth = bptr->getwidth(dc);
		
		if (bptr -> getflagged())
		{
			// AL-2014-09-01: [[ Bug 13311 ]] Take block origin into account when drawing flagged range
			if (!t_is_flagged)
			{
				t_is_flagged = true;
				t_flagged_sx = OXTFieldPlaceFromReal(floorf(x + bptr -> getorigin()));
			}
			t_flagged_ex = OXTFieldPlaceFromReal(ceilf(x + bptr -> getorigin() + twidth));
		}
		
		if (t_is_flagged && (!bptr -> getflagged() || bptr == m_LastBlock))
		{
			static uint1 s_dashes[2] = {3, 2};
			OXTColor t_color;
			t_color . red = 255 << 8;
			t_color . green = 0 << 8;
			t_color . blue = 0 << 8;
			dc -> setforeground(t_color);
			dc -> setquality(QUALITY_SMOOTH);
			dc -> setlineatts(2, LineOnOffDash, CapButt, JoinRound);
			dc -> setdashes(0, s_dashes, 2);
			OXTParagraphDrawEdge(dc, t_flagged_sx, OXTFieldPlaceFromReal(y + 1), t_flagged_ex, OXTFieldPlaceFromReal(y + 1));
			dc -> setlineatts(0, LineSolid, CapButt, JoinBevel);
			dc -> setquality(QUALITY_DEFAULT);
			t_is_flagged = false;
			m_Parent->getparent()->getparent()->setforeground(dc, DI_FORE, False, True);
		}
        
        bptr = bptr->next();
    }
    while (bptr->prev() != m_LastBlock);
}

////////////////////////////////////////////////////////////////////////////////

static OXTRectangle
OXTBlockMakeRectangle(double x, double y,
                     double width, double height)
{
	return OXTRectangle32CropToOXTRectangle(OXTRectangle32Make(OXTFieldPlaceFromReal(x), OXTFieldPlaceFromReal(y),
	                                                        OXTFieldPlaceFromReal(width), OXTFieldPlaceFromReal(height)));
}

// OXT-Beyond: whether some of the characters go the other way than their block does. By
// themselves they never do, as a block has text of one level only: they are between an override
// (U+202D or U+202E) and its end. (A number goes from left to right in Hebrew text too.)
static bool
OXTBlockTextIsOverridden(OXTStringRef p_text, const OXTRange& p_range, bool p_rtl)
{
	// No override is in native text
	if (OXTStringIsNative(p_text))
		return false;

	uindex_t t_end = p_range . offset + p_range . length;
	for(uindex_t i = p_range . offset; i < t_end; i++)
	{
		codepoint_t t_char = OXTStringGetCharAtIndex(p_text, i);
		if (OXTUnicodeCodepointIsHighSurrogate(t_char) && i + 1 < t_end)
		{
			codepoint_t t_low = OXTStringGetCharAtIndex(p_text, i + 1);
			if (OXTUnicodeCodepointIsLowSurrogate(t_low))
			{
				t_char = OXTUnicodeSurrogatesToCodepoint(t_char, t_low);
				i++;
			}
		}

		switch(OXTUnicodeGetIntegerProperty(t_char, kOXTUnicodePropertyBidiClass))
		{
			case kOXTUnicodeDirectionLeftToRight:
			case kOXTUnicodeDirectionEuropeanNumber:
			case kOXTUnicodeDirectionArabicNumber:
				if (p_rtl)
					return true;
				break;
			case kOXTUnicodeDirectionRightToLeft:
			case kOXTUnicodeDirectionRightToLeftArabic:
				if (!p_rtl)
					return true;
				break;
			default:
				break;
		}
	}

	return false;
}

// OXT-Beyond: the characters in an override of their own, which is the direction of the block.
// What the text has of such controls is left out, as they are a part of what gave the block its
// direction.
static bool
OXTBlockCopyOverriddenText(OXTStringRef p_text, const OXTRange& p_range, bool p_rtl, OXTStringRef& r_text)
{
	OXTAutoStringRef t_text;
	if (!OXTStringCreateMutable(0, &t_text) ||
		!OXTStringAppendChar(*t_text, p_rtl ? kOXTBidiRLO : kOXTBidiLRO))
		return false;

	for(uindex_t i = 0; i < p_range . length; i++)
	{
		unichar_t t_char = OXTStringGetCharAtIndex(p_text, p_range . offset + i);
		if ((t_char >= kOXTBidiLRE && t_char <= kOXTBidiRLO) || (t_char >= kOXTBidiLRI && t_char <= kOXTBidiPDI))
			continue;
		if (!OXTStringAppendChar(*t_text, t_char))
			return false;
	}

	return OXTStringAppendChar(*t_text, kOXTBidiPDF) &&
		OXTStringCopy(*t_text, r_text);
}

// OXT-Beyond: a block hands on its characters and the direction that they go in, and whoever
// draws or prints them takes that for the direction of a text that can have others in it: the
// letters between U+202E and U+202C are drawn from left to right again, on the screen (Windows)
// and on paper and in a PDF (every system). So they take an override with them.
static void
OXTBlockDrawText(OXTDC *dc, coord_t x, int2 y, OXTStringRef p_text, const OXTRange& p_range, OXTFontRef p_font, bool p_image, bool p_rtl)
{
	OXTDrawTextDirection t_direction = p_rtl ? kOXTDrawTextDirectionRTL : kOXTDrawTextDirectionLTR;

	// (It can't break: the override would be around the first piece only.)
	OXTAutoStringRef t_overridden;
	if (OXTBlockTextIsOverridden(p_text, p_range, p_rtl) &&
		OXTBlockCopyOverriddenText(p_text, p_range, p_rtl, &t_overridden))
		dc -> drawtext(x, y, *t_overridden, p_font, p_image, kOXTDrawTextNoBreak, t_direction);
	else
		dc -> drawtext_substring(x, y, p_text, p_range, p_font, p_image, kOXTDrawTextBreak, t_direction);
}

// SN-2014-08-13: [[ Bug 13016 ]] Added a parameter for the left of the cell
void OXTBlock::drawstring(OXTDC *dc, coord_t x, coord_t p_cell_left, coord_t p_cell_right, int2 y, findex_t start, findex_t length, Boolean image, uint32_t style)
{
	// MW-2012-02-16: [[ FontRefs ]] Fetch the font metrics we need to draw.
	coord_t t_ascent, t_descent, t_xheight;
	t_ascent = OXTFontGetAscent(m_font);
	t_descent = OXTFontGetDescent(m_font);
    t_xheight = OXTFontGetXHeight(m_font);
    
    // Width for strike-through/underline lines. Factor is arbitrary...
    coord_t t_strikewidth;
    t_strikewidth = ceilf(OXTFontGetAscent(m_font)/16);
	
	// MW-2012-01-25: [[ ParaStyles ]] Fetch the vGrid setting from the owning paragraph.
	if (parent -> getvgrid())
	{
        OXTRectangle32 t_cell_clip;
        t_cell_clip = OXTRectangle32FromOXTRectangle(dc->getclip());
        dc -> save();

		findex_t t_index;
		t_index = start;
		while(t_index < start + length)
		{
			uindex_t t_next_tab;
            // FG-2014-04-30: [[ TabAlignments ]] Blocks no longer contain tabs
			/*if (OXTStringFirstIndexOfChar(parent->GetInternalStringRef(), '\t', t_index, kOXTStringOptionCompareExact, t_next_tab))
            {
                if (t_next_tab >= m_index + m_size)
					t_next_tab = -1;
            }
			else*/
				t_next_tab = UINDEX_MAX;

			findex_t t_next_index;
			if (t_next_tab == UINDEX_MAX)
				t_next_index = start + length;
			else
				t_next_index = t_next_tab;

			//int2 t_tab_width;
			//t_tab_width = 64; //gettabwidth(0, t_index);

			// MM-2014-04-16: [[ Bug 11964 ]] Pass through the transform of the stack to make sure the measurment is correct for scaled text.
            // FG-2014-07-16: [[ Bug 12539 ]] Make sure not to draw tab characters
			coord_t t_width;
			OXTRange t_range;
			t_range = OXTRangeMakeMinMax(t_index, t_next_index);
            if (length > 0 && parent->GetCodepointAtIndex(t_next_index - 1) == '\t')
                t_range.length--;
            t_width = OXTFontMeasureTextSubstringFloat(m_font, parent->GetInternalStringRef(), t_range, parent -> getparent() -> getstack() -> getdevicetransform());

			// MW-2012-02-09: [[ ParaStyles ]] Compute the cell clip, taking into account padding.
            // SN-2014-08-14: [[ Bug 13106 ]] Fix for the cell clipping and update to GetInnerWidth
            // SN-2015-09-07: [[ Bug 15273 ]] We clip from the origin of the block
            t_cell_clip . x = OXTFieldPlaceFromReal(p_cell_left + origin - 1);
            // AL-2014-07-29: [[ Bug 12952 ]] Clip to segment boundaries
			t_cell_clip . width = OXTFieldPlaceFromReal(OXTU_max(segment -> GetInnerWidth() - origin, 0.0f));

            dc -> cliprect(OXTRectangle32CropToOXTRectangle(t_cell_clip));
            OXTBlockDrawText(dc, x, y, parent->GetInternalStringRef(), t_range, m_font, image == True, is_rtl());

			// Only draw the various boxes/lines if there is any content.
			if (t_next_index - t_index > 0)
			{
				if ((style & FA_UNDERLINE) != 0)
                {
                    dc -> fillrect(OXTBlockMakeRectangle(x, y + t_strikewidth, t_width, t_strikewidth));
                }
				if ((style & FA_STRIKEOUT) != 0)
                {
                    dc -> fillrect(OXTBlockMakeRectangle(x, y - (t_xheight / 2) - (t_strikewidth / 2), t_width, t_strikewidth));
                }
				if ((style & FA_BOX) != 0)
				{
					// MW-2012-09-04: [[ Bug 9759 ]] Adjust any pattern origin to scroll with text.
					parent -> getparent() -> setforeground(dc, DI_BORDER, False, True);
					parent -> getparent() -> adjustpixmapoffset(dc, DI_BORDER);
					OXTRectangle trect = OXTBlockMakeRectangle(x - 1, y - t_ascent, t_width + 3, t_ascent + t_descent);
					dc->drawrect(trect);
					parent -> getparent() -> setforeground(dc, DI_FORE, False, True);
				}
				else if ((style & FA_3D_BOX) != 0)
				{
					OXTRectangle trect = OXTBlockMakeRectangle(x - 1, y - t_ascent, t_width + 2, t_ascent + t_descent);
					parent -> getparent() -> draw3d(dc, trect, ETCH_RAISED, 1);
					parent -> getparent() -> setforeground(dc, DI_FORE, False, True);
				}
			}

			x += t_width;

			if (t_next_tab != UINDEX_MAX)
			{
				x = p_cell_right;
				t_next_index = parent->IncrementIndex(t_next_index);
			}

            t_index = t_next_index;
		}

        dc -> restore();
	}
	else
	{
		findex_t sptr;
		findex_t size;
		sptr = start;
		size = length;
		
		// MW-2012-02-21: [[ LineBreak ]] Trim the block slightly if there is an explicit line break
		//   at the end of the block.
		// MW-2013-02-12: [[ Bug 10662 ]] Make sure we take into account unicode chars.
		if (size > 0 && parent->TextIsLineBreak(parent->GetCodepointAtIndex(sptr + size - 1)))
			size -= 1;
		
		// If we need an underline/strikeout then compute the start and width.
		int32_t t_line_width, t_line_x;
		t_line_width = 0;
		t_line_x = OXTFieldPlaceFromReal(x);
		if ((style & (FA_UNDERLINE | FA_STRIKEOUT)) != 0)
			t_line_width = OXTFieldPlaceFromReal(getsubwidth(dc, 0, start, size));
		
        // FG-2014-04-30: [[ TabAlignments ]] Blocks no longer contain tabs
		/*if (flags & F_HAS_TAB)
		{
			uindex_t eptr;
			while (OXTStringFirstIndexOfChar(parent->GetInternalStringRef(), '\t', sptr, kOXTStringOptionCompareExact, eptr))
			{
				// If beyond this block, ignore
				findex_t l = eptr - sptr;
				if (l >= size)
                    break;

                // MM-2014-04-16: [[ Bug 11964 ]] Pass through the transform of the stack to make sure the measurment is correct for scaled text.
                coord_t twidth;
				OXTRange t_range;
				t_range = OXTRangeMake(sptr, l);
                twidth = OXTFontMeasureTextSubstringFloat(m_font, parent->GetInternalStringRef(), t_range, parent -> getparent() -> getstack() -> getdevicetransform());
				twidth += gettabwidth(cx + twidth, eptr);

                dc -> drawtext_substring(x, y, parent->GetInternalStringRef(), t_range, m_font, image == True, kOXTDrawTextBreak, is_rtl() ? kOXTDrawTextDirectionRTL : kOXTDrawTextDirectionLTR);

				cx += twidth;
				x += twidth;
// FRAGILE ???
                // Adjust for the tab character.
                eptr = parent->IncrementIndex(eptr);
                findex_t sl = eptr - sptr;

                sptr += sl;
                size -= sl;

                // Adjust for the tab character.
//				l = parent->IncrementIndex(eptr);

//				sptr = l;
//                size = length - l;
			}
		}*/

        // FG-2014-07-16: [[ Bug 12539 ]] Make sure not to draw tab characters
        OXTRange t_range;
        t_range = OXTRangeMake(sptr, size);
        if (size > 0 && parent->GetCodepointAtIndex(sptr + size - 1) == '\t')
            t_range.length--;
        OXTBlockDrawText(dc, x, y, parent->GetInternalStringRef(), t_range, m_font, image == True, is_rtl());

		// Apply strike/underline.
		if ((style & FA_UNDERLINE) != 0)
        {
            dc -> fillrect(OXTBlockMakeRectangle(t_line_x, y + t_strikewidth, t_line_width, t_strikewidth));
        }
		if ((style & FA_STRIKEOUT) != 0)
        {
            dc -> fillrect(OXTBlockMakeRectangle(t_line_x, y - (t_xheight / 2) - (t_strikewidth / 2), t_line_width, t_strikewidth));
        }
	}
}


// SN-2014-08-13: [[ Bug 13016 ]] Added a parameter for the left of the cell
void OXTBlock::draw(OXTDC *dc, coord_t x, coord_t lx, coord_t cx, int2 y, findex_t si, findex_t ei, OXTStringRef p_string, uint2 pstyle, uint32_t p_border_flags, bool p_links)
{
	if (flags & F_HAS_SHIFT)
		y += atts->shift;

	if (flags & F_HAS_IMAGE && atts->image != NULL)
	{
		// store coordinates away so we can animate it (yeah, it's not a
		// good idea to store data in pointers, but it's better than
		// increasing the size of the atts structure...)
		// OXT-Beyond: (in a very long line the image can be farther away than
		// these numbers go. It is out of view then, and stays there)
		atts->x = OXTRealToInteger<int2>(OXTClamp(x, INT16_MIN, INT16_MAX));
		atts->y = y;
		OXTFieldGetHost() -> DrawImage(atts->image, dc, OXTRealToInteger<int2>(OXTClamp(x + (atts->image->getrect().width >> 1), INT16_MIN, INT16_MAX)), y - (atts->image->getrect().height >> 1));
		return;
	}

	// MW-2012-02-16: [[ FontRefs ]] Fetch the font metrics we need to draw.
	int32_t t_ascent, t_descent;
	t_ascent = OXTRealToInteger<int32_t>(OXTFontGetAscent(m_font));
	t_descent = OXTRealToInteger<int32_t>(OXTFontGetDescent(m_font));

	// MW-2012-02-17: [[ SplitTextAttrs ]] If we have a font style, then use that; otherwise
	//   use the parent's.
	uint2 fontstyle;
	if (getflag(F_HAS_FSTYLE))
		fontstyle = atts->fontstyle;
	else
		fontstyle = pstyle;

	OXTField *f = parent->getparent();
	Boolean ull = OXTInterfaceLinkSettings() . underline;

	const OXTColor *t_foreground_color;
	t_foreground_color = NULL;

	// MW-2008-02-05: [[ Bug 5821 ]] Compute the appropriate foreground color here and use
	//   it to set the foreground either side of the selected run.
	if (fontstyle & FA_LINK)
	{
		const Linkatts *a = f->getstack()->getlinkatts();
		// OXT-Beyond: in a stack whose hyperTalkCompatible is true, link
		//   text is HyperCard's grouped text, which HyperCard drew as the
		//   text it was, in its own colour, clicked or not, and underlined
		//   only after "show groups"; unless the stack has link colours or
		//   an underlineLinks of its own
		if (a == &OXTInterfaceLinkSettings() && f->getstack()->ishypertalkcompatible())
			ull = OXTInterfaceControlSettings() . underline_hypertalk_groups;
		else
		{
			if (flags & F_HILITED)
				t_foreground_color = &a -> hilitecolor;
			else
				if (flags & F_VISITED)
					t_foreground_color = &a -> visitedcolor;
				else
					t_foreground_color = &a -> color;
			ull = a->underline;
		}
	}

	// MM-2013-11-05: [[ Bug 11547 ]] We now pack alpha values into pixels meaning we shouldn't check against MAXUNIT4. Not sure why this check was here previously.
	if (flags & F_HAS_COLOR)
		t_foreground_color = atts -> color;

	// MM-2013-11-05: [[ Bug 11547 ]] We now pack alpha values into pixels meaning we shouldn't check against MAXUNIT4. Not sure why this check was here previously.
	// OXT-Beyond: the run's words are on its own colour until it is drawn
	//   (OXTField::setwordsback, getlegacywords)
	const OXTColor *t_old_words_back = nil;
	if (flags & F_HAS_BACK_COLOR)
	{
		dc->setbackground(*atts->backcolor);
		t_old_words_back = f -> setwordsback(atts -> backcolor);
	}

    setcolorfornormaltext(dc, t_foreground_color);
	
	uint32_t t_style;
	t_style = 0;
	if (fontstyle & FA_UNDERLINE || (fontstyle & FA_LINK && ull))
		t_style |= FA_UNDERLINE;
	if (fontstyle & FA_STRIKEOUT)
		t_style |= FA_STRIKEOUT;
	if (fontstyle & FA_3D_BOX)
		t_style |= FA_3D_BOX;
	if (fontstyle & FA_BOX)
		t_style |= FA_BOX;
	
	// If there is no selection, or the entire block is outside the selection, then
	// just draw normally. Otherwise use clipping to make change the hilite color of
	// the selected portion of text, thus stopping drawing the selection changing the
	// metrics of the text (due to sub-pixel positioning).
	if (ei == si || si >= m_index + m_size || ei <= m_index)
        // SN-2014-08-13: [[ Bug 13016 ]] Added a parameter for the left of the cell
		drawstring(dc, x, lx, cx, y, m_index, m_size, (flags & F_HAS_BACK_COLOR) != 0, t_style);
	else
	{
        // Save the current clip.
        // SN-2014-07-09: [[ MERGE-6.7 ]] Update to the new clipping methods
        dc->save();

        coord_t t_width;
        t_width = gettextwidth();

        // This will hold the clip for the selection.
        OXTRectangle32 t_sel_clip, t_old_clip;
        t_sel_clip = OXTRectangle32FromOXTRectangle(dc->getclip());
        t_old_clip = t_sel_clip;
		
		// If there is some unselected text at the start of the block, then render it.
		if (si > m_index)
		{
			int32_t t_start_dx;
			t_start_dx = OXTFieldPlaceFromReal(getsubwidth(dc, cx, m_index, si - m_index));
			
            OXTRectangle32 t_unsel_clip;
            t_unsel_clip = t_old_clip;

            if (is_rtl())
            {
                t_unsel_clip . x = OXTFieldPlaceFromReal(x + t_width - t_start_dx);
                t_unsel_clip . width = t_start_dx;
                t_sel_clip . x = OXTFieldPlaceFromReal(x);
                t_sel_clip . width = t_unsel_clip . x - t_sel_clip . x;
            }
            else
            {
                t_unsel_clip . x = OXTFieldPlaceFromReal(x);
                t_unsel_clip . width = t_start_dx;
                t_sel_clip . x = t_unsel_clip . x + t_unsel_clip . width;
                t_sel_clip . width = OXTFieldPlaceFromReal(t_width - t_start_dx);
            }

            // SN-2014-07-09: [[ MERGE-6.7 ]] Update to the new clipping methods
            dc -> cliprect(OXTRectangle32CropToOXTRectangle(t_unsel_clip));
            // SN-2014-08-13: [[ Bug 13016 ]] Added a parameter for the left of the cell
			drawstring(dc, x, lx, cx, y, m_index, m_size, (flags & F_HAS_BACK_COLOR) != 0, t_style);
        }

        // SN-2014-07-09: [[ MERGE-6.7 ]] Switch back to the initial clip
        dc -> restore();
        dc -> save();

		// If there is some unselected text at the end of the block, then render it.
		if (ei < m_index + m_size)
		{
			coord_t t_end_dx;
			t_end_dx = getsubwidth(dc, cx, m_index, ei - m_index);
			
            OXTRectangle32 t_unsel_clip;
            t_unsel_clip = OXTRectangle32FromOXTRectangle(dc -> getclip());
            
            // OXT-Beyond: where the selection began before this block, its clip
            //   is still the part of the field that is drawn anew, and all of
            //   that can be after the end of the selection. The width that is
            //   left was less than nothing then, which a rect has as 65,000
            //   pixels: the text after the selection was drawn once more in the
            //   colour of selected text, white on white mostly, until the field
            //   was drawn whole (inherited from LiveCode).
            int32_t t_sel_left, t_sel_width;
            if (is_rtl())
            {
                t_unsel_clip . x = OXTFieldPlaceFromReal(x);
                t_unsel_clip . width = OXTFieldPlaceFromReal(t_width - t_end_dx);
                t_sel_left = t_unsel_clip . x + t_unsel_clip . width;
                if (si > m_index)
                    t_sel_width = OXTFieldPlaceFromReal(t_sel_clip . width - (t_width - t_end_dx));
                else
                    t_sel_width = t_sel_clip . x + t_sel_clip . width - t_sel_left;
            }
            else
            {
                t_unsel_clip . x = OXTFieldPlaceFromReal(x + t_end_dx);
                t_unsel_clip . width = OXTFieldPlaceFromReal(t_width - t_end_dx);
                t_sel_left = t_sel_clip . x;
                t_sel_width = OXTFieldPlaceFromReal(x + t_end_dx - t_sel_left);
            }
            t_sel_clip . x = t_sel_left;
            t_sel_clip . width = t_sel_width > 0 ? t_sel_width : 0;

            dc -> cliprect(OXTRectangle32CropToOXTRectangle(t_unsel_clip));
            // SN-2014-08-13: [[ Bug 13016 ]] Added a parameter for the left of the cell
			drawstring(dc, x, lx, cx, y, m_index, m_size, (flags & F_HAS_BACK_COLOR) != 0, t_style);
        }

        // SN-2014-07-09: [[ MERGE-6.7 ]] Switch back to the initial clip
        dc -> restore();
        dc -> save();

        // Now use the clip rect we've computed for the selected portion.
        dc -> cliprect(OXTRectangle32CropToOXTRectangle(t_sel_clip));
		
		// OXT-Beyond: the colour of the selected words when it is their own, and
		//   whether they take the field's fill (below)
		const OXTColor *t_selected_words = t_foreground_color;
		bool t_words_are_fill = false;

		// Change the hilite color (if necessary).
		// MM-2013-11-05: [[ Bug 11547 ]] We now pack alpha values into pixels meaning we shouldn't check against MAXUNIT4. Not sure why this check was here previously.
		if (!(flags & F_HAS_COLOR))
		{
			if (IsMacLF() && !f->isautoarm())
			{
				OXTPatternRef t_pattern;
				int2 t_x, t_y;
				OXTColor fc, hc;
				t_selected_words = nil;
				// (a pattern sets no colour, so there is nothing to compare)
				if (f->getforecolor(DI_FORE, False, True, fc, t_pattern, t_x, t_y, dc -> gettype(), f) &&
				    f->getforecolor(DI_HILITE, False, True, hc, t_pattern, t_x, t_y, dc -> gettype(), f) &&
				    OXTColorGetPixel(hc) == OXTColorGetPixel(fc))
				{
					f->setforeground(dc, DI_BACK, False, True);
					t_words_are_fill = true;
				}
                else
                    setcolorforselectedtext(dc, nil);
			}
			else
                setcolorforselectedtext(dc, t_foreground_color);
		}

		// OXT-Beyond: the selected part of a run with a backgroundColor of its
		//   own is on the selection's colour, as that of a line with one is. It
		//   was drawn on its own, so in text pasted from a web page, whose runs
		//   are all on white, the selection showed only between the lines and
		//   after their ends (micmac, forum p28020). In a list field that colour
		//   stays: a hilited line is not a selection of text, and a run's colour
		//   there can be part of the list, such as a swatch
		bool t_on_selection;
		t_on_selection = (flags & F_HAS_BACK_COLOR) != 0 && !f -> getflag(F_LIST_BEHAVIOR);

		// (its words, when they could be read on that background and hardly can
		// on the selection's, such as white ones on black)
		OXTColor t_words;
		if (t_on_selection && !t_words_are_fill && getwordsonselection(dc, t_selected_words, t_words))
			dc -> setforeground(t_words);

		// Draw the selected text.
        // SN-2014-08-13: [[ Bug 13016 ]] Added a parameter for the left of the cell
		drawstring(dc, x, lx, cx, y, m_index, m_size, (flags & F_HAS_BACK_COLOR) != 0 && !t_on_selection, t_style);
		
		// MM-2013-11-05: [[ Bug 11547 ]] We now pack alpha values into pixels meaning we shouldn't check against MAXUNIT4. Not sure why this check was here previously.
		// Revert to the previous clip and foreground color.
		if (t_foreground_color != NULL)
			dc->setforeground(*t_foreground_color);
		else if (!(flags & F_HAS_COLOR))
			f->setforeground(dc, DI_FORE, False, True);
		
		dc->restore();
	}
	
	// MW-2012-01-25: [[ ParaStyles ]] Use the owning paragraph to test for vGrid-ness.
	if (!parent -> getvgrid() && (fontstyle & (FA_BOX | FA_3D_BOX)) != 0)
	{
		// MW-2012-02-27: [[ Bug 2939 ]] Setup a clipping rect so that we can clip out
		//   the left and/or right edge of the box style as determined by 'flags'.
		
		// Save the current clip setting.
		OXTRectangle t_old_clip;
        t_old_clip = dc -> getclip();
		
		// Compute the width of the block.
		coord_t t_width;
		t_width = getwidth(dc, cx);
		
		// Start off with the clip being that which it was previously.
		// OXT-Beyond: and never let it be larger. A block that begins or ends
		//   out of view moved the clip out there too, and the lines of the box
		//   were drawn across the card, beside the field (inherited from
		//   LiveCode).
		int32_t t_clip_left, t_clip_right;
		t_clip_left = t_old_clip . x;
		t_clip_right = t_old_clip . x + t_old_clip . width;
		
		// If we aren't drawing the left edge, move it inwards.
		if ((p_border_flags & DBF_DRAW_LEFT_EDGE) == 0)
			t_clip_left = OXTMax(t_clip_left, OXTFieldPlaceFromReal(x));
		
		// If we aren't drawing the right edge, move it inwards.
		if ((p_border_flags & DBF_DRAW_RIGHT_EDGE) == 0)
			t_clip_right = OXTMin(t_clip_right, OXTFieldPlaceFromReal(x + t_width));
		
		OXTRectangle t_clip;
		t_clip = t_old_clip;
		t_clip . x = OXTMin(t_clip_left, t_old_clip . x + t_old_clip . width);
		t_clip . width = OXTMax(t_clip_right - t_clip . x, 0);
		
		// Set the clip temporarily.
		dc->save();
        dc->setclip(t_clip);

		// OXT-Beyond: where a pixel of the stack is not a whole number of the
		//   screen's, as with the 125 to 175% of Windows, a clip is a little
		//   larger once it has been read and set again. The lines of the box
		//   went on into the field's frame.
		dc->cliprect(f->getshownrect());
		
		if (fontstyle & FA_BOX)
		{
			// MW-2012-09-04: [[ Bug 9759 ]] Adjust any pattern origin to scroll with text.
			f->setforeground(dc, DI_BORDER, False, True);
			f->adjustpixmapoffset(dc, DI_BORDER);
			OXTRectangle trect = OXTBlockMakeRectangle(x - 1, y - t_ascent, t_width + 2, t_ascent + t_descent);
			
			// MW-2014-03-11: [[ Bug 11882 ]] Ensure we use miter join for drawing the border.
			dc->setlineatts(1, LineSolid, CapButt, JoinMiter);
			dc->drawrect(trect, true);
			dc->setlineatts(0, LineSolid, CapButt, JoinBevel);
			
			f->setforeground(dc, DI_FORE, False, True);
		}
		else if (fontstyle & FA_3D_BOX)
		{
			OXTRectangle trect = OXTBlockMakeRectangle(x - 1, y - t_ascent, t_width + 2, t_ascent + t_descent);
			f->draw3d(dc, trect, ETCH_RAISED, 1);
			f->setforeground(dc, DI_FORE, False, True);
		}
		
		// Revert the clip back to the previous setting.
		dc->restore();
	}
	
	// MM-2013-11-05: [[ Bug 11547 ]] We now pack alpha values into pixels meaning we shouldn't check against MAXUNIT4. Not sure why this check was here previously.
	if (flags & F_HAS_BACK_COLOR)
	{
		f -> setwordsback(t_old_words_back);
		dc->setbackground(OXTscreen->zero_pixel);
	}

	// MM-2013-11-05: [[ Bug 11547 ]] We now pack alpha values into pixels meaning we shouldn't check against MAXUNIT4. Not sure why this check was here previously.
	if (flags & F_HAS_COLOR || fontstyle & FA_LINK)
		f->setforeground(dc, DI_FORE, False, True);

	// MW-2010-01-06: If there is link text, then draw a link
	if (p_links && (fontstyle & FA_LINK) != 0 && getlinktext() != nil)
	{
		dc -> drawlink(getlinktext(), OXTBlockMakeRectangle(x - 1, y - t_ascent, getwidth(dc, cx) + 3, t_ascent + t_descent));
	}
}

void OXTBlock::setcolorfornormaltext(OXTDC* dc, const OXTColor* p_color)
{
    OXTField* f = parent->getparent();
    
    if (p_color != nil)
        dc->setforeground(*p_color);
    else if (flags & F_HAS_COLOR)
    {
        OXTAssert(atts != nil && atts -> color != nil);
        dc->setforeground(*atts -> color);
    }
    else
        f->setforeground(dc, DI_PSEUDO_TEXT_COLOR, False, True);
}

void OXTBlock::setcolorforhilite(OXTDC* dc)
{
    OXTField* f = parent->getparent();
    
    f->setforeground(dc, DI_PSEUDO_TEXT_BACKGROUND_SEL, False, True);
}

// OXT-Beyond: black or white for selected words that would be hard to read on
//   the selection's colour, whichever of the two reads on it better; false
//   when they are to keep their colour. That is p_words when it is their own
//   (hard to read is under the 4.5 that the WCAG asks of words), or nil for the
//   one that the field gives all its selected words (setcolorforselectedtext),
//   which gives way only under the 3 that the WCAG asks of large words: the
//   white on a system's selection colour is often between the two
bool OXTBlock::getwordsonselection(OXTDC *dc, const OXTColor *p_words, OXTColor &r_words)
{
	OXTField *f = parent -> getparent();

	OXTColor t_selection;
	OXTPatternRef t_pattern = nil;
	int2 t_x, t_y;
	if (!f -> getforecolor(DI_HILITE, False, True, t_selection, t_pattern, t_x, t_y, dc -> gettype(), f) || t_pattern != nil)
		return false;

	OXTColor t_words;
	if (p_words != nil)
		t_words = *p_words;
	else if (!f -> getforecolor(IsMacLF() ? DI_PSEUDO_TEXT_COLOR_SEL_FORE : DI_PSEUDO_TEXT_COLOR_SEL_BACK,
	                            False, True, t_words, t_pattern, t_x, t_y, dc -> gettype(), f, true) || t_pattern != nil)
		return false;

	if (OXTObjectColorContrast(t_words, t_selection) >= (p_words != nil ? 4.5 : 3.0))
		return false;

	OXTColor t_black, t_white;
	t_black = OXTscreen -> getblack();
	t_white = OXTscreen -> getwhite();
	r_words = OXTObjectColorContrast(t_black, t_selection) >= OXTObjectColorContrast(t_white, t_selection) ? t_black : t_white;
	return true;
}

void OXTBlock::setcolorforselectedtext(OXTDC* dc, const OXTColor* p_color)
{
    OXTField* f = parent->getparent();
    
    if (p_color != nil)
        dc->setforeground(*p_color);
    else if (flags & F_HAS_COLOR)
    {
        OXTAssert(atts != nil && atts -> color != nil);
        dc->setforeground(*atts -> color);
    }
    else if (!IsMacLF()) // TODO: if platform reverses selected text
        f->setforeground(dc, DI_PSEUDO_TEXT_COLOR_SEL_BACK, False, True, true);
    else
        f->setforeground(dc, DI_PSEUDO_TEXT_COLOR_SEL_FORE, False, True, true);
}
