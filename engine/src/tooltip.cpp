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
   Seth Morrow (2026) and Emily-Elizabeth Howard (2026); its Git history and
   CHANGELOG.md say what changed. */

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "dispatch.h"

#include "stack.h"
#include "card.h"
#include "tooltip.h"
#include "tooltip-placement.h"
#include "util.h"
#include "globals.h"
#include "templateobjects.h"
#include "interface-settings.h"
#include "oxttheme.h"
#include "font.h"
#include "exec.h"

#include "context.h"
#include "nomemory.h"

// The tooltip's color, where the system's theme gives none
#define TOOLTIP_BACKGROUND_COLOR OXTSTR("255,255,207")

// Its font, where the theme has none for it
#ifdef _WINDOWS
#define TOOLTIP_TEXT_FONT "Tahoma"
#define TOOLTIP_TEXT_SIZE 11
#else
#define TOOLTIP_TEXT_FONT DEFAULT_TEXT_FONT
#define TOOLTIP_TEXT_SIZE 12
#endif

// How long it shows, in milliseconds
#define TOOLTIP_DURATION 5000

OXTTooltip::OXTTooltip()
{
	setname_cstring("Tool Tip");
	tip = OXTValueRetain(kOXTEmptyString);
	state |= CS_NO_MESSAGES;
	card = NULL;
	cards = OXTTemplatesGetCard()->clone(False, False);
	cards->setparent(this);
	cards->setstate(True, CS_NO_MESSAGES);

	m_font = nil;
}

OXTTooltip::~OXTTooltip()
{}

void OXTTooltip::close(void)
{
	OXTStack::close();
}

void OXTTooltip::timer(OXTNameRef mptr, OXTParameter *params)
{
#ifndef _MOBILE
	if (OXTNameIsEqualToCaseless(mptr, OXTM_internal))
		opentip();
	else
		close();
#endif
}

void OXTTooltip::mousemove(int2 x, int2 y, OXTCard *c)
{
	OXTscreen->cancelmessageobject(this, NULL);
	mx = x;
	my = y;
	card = c;
	if (!OXTStringIsEmpty(tip))
    {
		if (opened)
			OXTscreen->addtimer(this, OXTM_internal2, TOOLTIP_DURATION);
		else
			if (!(state & CS_NO_FOCUS) && OXTInterfaceRateSettings() . tool_tip_delay != 0)
				OXTscreen->addtimer(this, OXTM_internal, OXTInterfaceRateSettings() . tool_tip_delay);
    }
}

void OXTTooltip::clearmatch(OXTCard *c)
{
	if (card != c)
		return;

	// The card closes, or its stack closes or is hidden, and what the tip tells about goes
	// with it. No movement of the mouse says so: the window that it was over may be gone
	card = NULL;
	cleartip();
}


void OXTTooltip::cleartip()
{
	if (!OXTStringIsEmpty(tip))
	{
		state &= ~CS_NO_FOCUS;
		if (opened && !(state & CS_IGNORE_CLOSE))
			close();
		OXTscreen->cancelmessageobject(this, NULL);
	}
	OXTValueAssign(tip, kOXTEmptyString);
}

void OXTTooltip::settip(OXTStringRef p_tip)
{	
	if (OXTStringIsEqualTo(tip, p_tip, kOXTStringOptionCompareExact))
		return;
	
	if (OXTStringIsEmpty(p_tip))
	{
		cleartip();
		return;
	}
	
	OXTValueAssign(tip, p_tip);
	state &= ~CS_NO_FOCUS;
	if (opened && !(state & CS_IGNORE_CLOSE))
	{
		close();
		opentip();
	}
	else if (OXTInterfaceRateSettings() . tool_tip_delay != 0)
		OXTscreen->addtimer(this, OXTM_internal, OXTInterfaceRateSettings() . tool_tip_delay);
}

void OXTTooltip::opentip()
{
    // PM-2015-07-02: [[ Bug 15561 ]] Tooltip should not appear for controls out of the visible window
    if (OXTStringIsEmpty(tip) || card == NULL
             || !OXTU_point_in_rect(card -> getrect(), mx, my))
		return;

	OXTStack *sptr = card->getstack();
	if (sptr->getmode() != WM_PALETTE && !sptr->getstate(CS_KFOCUSED))
		return;

	OXTRectangle trect;
	OXTU_set_rect(trect, mx, my, kOXTTooltipLegacyCursorClearance, kOXTTooltipLegacyCursorClearance);
	trect = OXTU_recttoroot(card->getstack(), trect);

	// OXT-Beyond: the tooltip opens below trect (stack2.cpp, WM_TOOLTIP), so
	// make it reach just below the cursor, not 16 pixels below its hot spot,
	// where the pointer covered the tooltip's first line (tooltip-placement.h).
	// Where the platform cannot say how far its cursor reaches, or a scaled
	// stack's 16 is already further, nothing changes.
	trect . height = OXTTooltipCursorClearance(OXTscreen -> getcursorextentbelowhotspot(), trect . height);

	parent = OXTdispatcher;

	minheight = minwidth = 1;
    
    // Get the colour for the tooltip background
    OXTColor t_bg_color;
    if (OXTPlatformGetControlThemePropColor(getcontroltype(), getcontrolsubpart(), getcontrolstate(), kOXTPlatformThemePropertyBackgroundColor, t_bg_color))
    {
        OXTExecContext ctxt(this, nil, nil);
		uint32_t t_pixel = OXTColorGetPixel(t_bg_color);
        SetBackPixel(ctxt, &t_pixel);
    }
    else
        setsprop(P_BACK_COLOR, TOOLTIP_BACKGROUND_COLOR);

    // Get the font for the tooltip
    if (!OXTPlatformGetControlThemePropFont(getcontroltype(), getcontrolsubpart(), getcontrolstate(), kOXTPlatformThemePropertyTextFont, m_font))
    {
        OXTMust(OXTFontCreate(OXTNAME(TOOLTIP_TEXT_FONT), OXTFontStyleFromTextStyle(FA_DEFAULT_STYLE), TOOLTIP_TEXT_SIZE, m_font));
    }
    
	rect.width = 0;

	if (OXTThemeGetCurrent() != NULL)
		rect . height = OXTThemeGetCurrent() -> fetchtooltipstartingheight();
	else
		rect . height = 0;

	int32_t t_fheight;
	t_fheight = OXTRealToInteger<int32_t>(OXTFontGetAscent(m_font) + OXTFontGetDescent(m_font));

	// Split the tooltip into lines in order to measure its bounding box
	OXTAutoArrayRef lines;
	uindex_t nlines = 0;
	if (OXTStringSplit(tip, OXTSTR("\n"), nil, kOXTCompareExact, &lines))
		nlines = OXTArrayGetCount(*lines);
	else
		OXTNoMemoryTellScript();
	for (uindex_t i = 0; i < nlines; i++)
	{
		OXTStringRef t_line = nil;
		OXTValueRef t_lineval = nil;
		(void)OXTArrayFetchValueAtIndex(*lines, i + 1, t_lineval);
		t_line = (OXTStringRef)t_lineval;
        // MM-2014-04-16: [[ Bug 11964 ]] Pass through the transform of the stack to make sure the measurment is correct for scaled text.
        rect.width = OXTU_max(OXTFontMeasureText(m_font, t_line, getstack() -> getdevicetransform()) + 8, rect.width);
		rect.height += t_fheight +3;
	}

	openrect(trect, WM_TOOLTIP, NULL, WP_DEFAULT,OP_NONE);
	state |= CS_NO_FOCUS;

	if (OXTThemeGetCurrent() != NULL && haswindow())
		OXTThemeGetCurrent() -> applythemetotooltipwindow(getwindowalways(), rect);
}

void OXTTooltip::closetip()
{
	OXTFontRelease(m_font);
	m_font = nil;

	OXTscreen->cancelmessageobject(this, NULL);
	if (opened)
		close();
}

#if defined(__EMSCRIPTEN__)
// em-theme.cpp: the colour of a tooltip's text in the dark appearance
bool OXTEmscriptenThemeGetTooltipTextColor(OXTColor& r_color);
#endif

void OXTTooltip::render(OXTContext *dc, const OXTRectangle &dirty)
{
	// IM-2012-05-31 [[ Malte ]] fix linux crashes that can occur when the tooltip text is NULL
	// (probably shouldn't happen, but there you go)!
	// SJT-2014-05-29 Fix crash when m_font was NULL, seems we
	// were being called on a closed window.  Probably caused by
	// stale update events.
	if (!opened)
		return;

	OXTRectangle trect;
	OXTU_set_rect(trect, 0, 0, rect.width, rect.height);

	bool t_themed;
	t_themed = false;

	if (OXTThemeGetCurrent() != NULL &&
		OXTThemeGetCurrent() -> drawtooltipbackground(dc, trect))
	{
		OXTThemeGetCurrent() -> settooltiptextcolor(dc);
		t_themed = true;
	}
	else
	{
		setforeground(dc, DI_BACK, False);
		dc -> fillrect(trect);
#if defined(__EMSCRIPTEN__)
		// OXT-Beyond: on the web, in the dark appearance, the background is
		// dark (em-theme.cpp), so the text is white; in the light
		// appearance it is black, as before
		OXTColor t_text_color;
		if (OXTEmscriptenThemeGetTooltipTextColor(t_text_color))
			dc -> setforeground(t_text_color);
		else
#endif
		dc -> setforeground(OXTscreen -> black_pixel);
	}

	int32_t t_fheight;
	t_fheight = OXTRealToInteger<int32_t>(OXTFontGetAscent(m_font) + OXTFontGetDescent(m_font));

	// Split the tooltip into lines in order to measure its bounding box
	int t_y = 0;
	OXTAutoArrayRef lines;
	uindex_t nlines = 0;
	if (OXTStringSplit(tip, OXTSTR("\n"), nil, kOXTCompareExact, &lines))
		nlines = OXTArrayGetCount(*lines);
	else
		OXTNoMemoryTellScript();
	for (uindex_t i = 0; i < nlines; i++)
	{
		OXTStringRef t_line = nil;
		OXTValueRef t_lineval = nil;
		(void)OXTArrayFetchValueAtIndex(*lines, i + 1, t_lineval);
		t_line = (OXTStringRef)t_lineval;
        
        drawdirectionaltext(dc, 4, t_y + t_fheight, t_line, m_font);

		t_y += t_fheight + 3;
	}

	if (!kOXTThemeIsAqua && !t_themed)
		drawborder(dc, trect, 1);
}

OXTPlatformControlType OXTTooltip::getcontroltype()
{
    OXTPlatformControlType t_type;
    t_type = OXTObject::getcontroltype();
    
    if (t_type != kOXTPlatformControlTypeGeneric)
        return t_type;
    else
        return kOXTPlatformControlTypeTooltip;
}

////////////////////////////////////////////////////////////////////////////////

static OXTTooltip *s_tooltip = nil;

void OXTTooltipInitialize(void)
{
	s_tooltip = new (nothrow) OXTTooltip;
	if (s_tooltip != nil)
		OXTdispatcher -> add_transient_stack(s_tooltip);
}

void OXTTooltipFinalize(void)
{
	if (s_tooltip == nil)
		return;
	OXTdispatcher -> remove_transient_stack(s_tooltip);
	delete s_tooltip;
	s_tooltip = nil;
}

void OXTTooltipSetText(OXTStringRef p_text)
{
	if (s_tooltip != nil)
		s_tooltip -> settip(p_text);
}

void OXTTooltipClear(void)
{
	if (s_tooltip != nil)
		s_tooltip -> cleartip();
}

void OXTTooltipClose(void)
{
	if (s_tooltip != nil)
		s_tooltip -> closetip();
}

void OXTTooltipPointerMoved(int2 p_x, int2 p_y, OXTCard *p_card)
{
	if (s_tooltip != nil)
		s_tooltip -> mousemove(p_x, p_y, p_card);
}

void OXTTooltipForgetCard(OXTCard *p_card)
{
	if (s_tooltip != nil)
		s_tooltip -> clearmatch(p_card);
}
