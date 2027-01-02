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
   Seth Morrow (2026), Tom Perry (2026) and Emily-Elizabeth Howard (2026);
   its Git history and CHANGELOG.md say what changed. */

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"


#include "sellst.h"
#include "util.h"
#include "font.h"
#include "date.h"
#include "dispatch.h"
#include "stack.h"
#include "card.h"
#include "group.h"
#include "cdata.h"
#include "image.h"
#include "button.h"
#include "nomemory.h"
#include "field.h"
#include "stacklst.h"
#include "undolst.h"
#include "oxterror.h"
#include "param.h"

#include "globals.h"
#include "inputstate.h"
#include "oxttheme.h"

#include "context.h"
#include "graphics_util.h"

// OXT-Beyond: the colour of a disabled label on a background that the
// theme makes dark. The Windows look draws a disabled label etched: once
// a point down and right in the top colour, then in the bottom colour.
// On Windows' dark mode those are the theme's white and grey, so a
// disabled label read as a bold white one, as if enabled (the menu bar's
// Group and Edit Group, every disabled check box of Preferences); on a
// dark GTK theme they are a little lighter and darker than its dark
// background, so the label all but vanished. On such a background the
// label is drawn once, in the grey halfway from the background to white:
// dimmer than an enabled label, and seen. A light theme, and a button,
// group, card or stack with a background colour or pattern of its own,
// keep the etched label, as before, and so does the web, whose dark theme
// has edge colours of its own for it (em-theme.cpp). The background is the
// one getforecolor gives the label, as OXTButtonMenuItemIsOnDarkTheme reads it
static bool OXTButtonDisabledInkOnDarkTheme(OXTButton *p_button, OXTDC *p_dc, OXTColor &r_ink)
{
#if defined(__EMSCRIPTEN__)
	return false;
#else
	// The objects getforecolor looks to for the colour, in its order
	for (OXTObject *t_object = p_button; t_object != nil && t_object != OXTdispatcher; t_object = t_object -> getparent())
	{
		uint2 t_index;
		if (t_object -> getcindex(DI_BACK, t_index) || t_object -> getpindex(DI_BACK, t_index))
			return false;
	}

	OXTColor t_back;
	OXTPatternRef t_pattern = nil;
	int2 t_x, t_y;
	if (!p_button -> getforecolor(DI_BACK, False, False, t_back, t_pattern, t_x, t_y, p_dc -> gettype(), p_button))
		return false;

	// Rec. 601 luma, out of 65535
	uint32_t t_luma;
	t_luma = (299 * uint32_t(t_back . red) + 587 * uint32_t(t_back . green) + 114 * uint32_t(t_back . blue)) / 1000;
	if (t_luma >= 32768)
		return false;

	r_ink . red = t_back . red + (0xFFFF - t_back . red) / 2;
	r_ink . green = t_back . green + (0xFFFF - t_back . green) / 2;
	r_ink . blue = t_back . blue + (0xFFFF - t_back . blue) / 2;
	return true;
#endif
}

#if defined(TARGET_PLATFORM_LINUX)
static bool OXTButtonMenuItemTextInkOnOwnColour(OXTButton *p_item, OXTDC *p_dc, OXTColor &r_ink);
#endif

// What the parts of OXTButton::draw know of the button
struct OXTButtonDrawing
{
	OXTRectangle dirty;
	// The button without its shadow and the label beside it, and the part of it where an option
	// menu has its words
	OXTRectangle shadowrect;
	OXTRectangle content_rect;
	// How far what is in it moves while it is pressed
	uint2 loff;
	int2 centerx;
	int2 centery;
	uint2 style;
	// A check box or a radio button
	Boolean indicator;
	// A push button that looks as the system's do, and has no colour of its own
	Boolean isstdbtn;
	Boolean noback;
	// An option menu as on an old Mac
	Boolean macoption;
	// What is filled with the hilite, or with white
	Boolean white;
	// The theme has drawn it, as a menu or an item of one
	bool themed_menu;
};

// The lines of its label
struct OXTButtonLines
{
	uindex_t count;
	coord_t ascent;
	coord_t descent;
	coord_t height;
	// Where the next one begins, and how wide the last one is
	coord_t sx;
	coord_t sy;
	coord_t width;
	// The height of all of them
	coord_t theight;
};

// MW-2011-09-06: [[ Redraw ]] Added 'sprite' option - if true, ink and opacity are not set.
void OXTButton::draw(OXTDC *dc, const OXTRectangle& p_dirty, bool p_isolated, bool p_sprite)
{
	OXTButtonDrawing d;
	d.dirty = p_dirty;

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
			d.dirty = dc -> getclip();
		}
	}

	d.shadowrect = rect;
	d.content_rect = rect;
	if (labelwidth != 0)
	{
		d.shadowrect.x += labelwidth;
		d.shadowrect.width -= labelwidth;
	}
	if (flags & F_SHADOW)
	{
		if ((signed char)shadowoffset < 0)
		{
			d.shadowrect.x -= shadowoffset;
			d.shadowrect.y -= shadowoffset;
			d.shadowrect.width += shadowoffset;
			d.shadowrect.height += shadowoffset;
		}
		else
		{
			d.shadowrect.width -= shadowoffset;
			d.shadowrect.height -= shadowoffset;
		}
	}
	d.indicator = getstyleint(flags) == F_CHECK
	              || getstyleint(flags) == F_RADIO;
	if (needfocus())
		drawfocus(dc, p_dirty);

	d.isstdbtn = standardbtn();
	uint2 i;
	d.noback = d.isstdbtn && !getcindex(DI_BACK, i) && !getpindex(DI_BACK,i);

	if (entry != NULL)
	{
		drawcombo(dc, d.shadowrect);
		entry->draw(dc, d.dirty, false, false);
	}
	else
		drawbutton(dc, d);

	if (!p_isolated)
    {
		dc -> end();
    }
}

// A button of any style but the one with a field to type in
void OXTButton::drawbutton(OXTDC *dc, OXTButtonDrawing& d)
{
	d.centerx =  d.shadowrect.x + leftmargin
	                + ((d.shadowrect.width - leftmargin - rightmargin) >> 1);
	d.centery =  d.shadowrect.y + topmargin
	                + ((d.shadowrect.height - topmargin - bottommargin) >> 1);
	d.style = getstyleint(flags);
	d.macoption = IsMacEmulatedLF() && d.style == F_MENU
	                    && (menumode == WM_OPTION || menumode == WM_COMBO);
	bool t_isvista = OXTOSVersionGetCurrent() >= OXTOSVersionMake(6,0,0) && OXTThemeGetCurrent() != NULL;
	d.white = OXTThemeGetLook() != LF_MOTIF && !d.macoption && !(t_isvista && d.style == F_MENU && menumode == WM_OPTION)
	                && ((d.style == F_MENU && (menumode == WM_OPTION || menumode == WM_COMBO))
	                    || (flags & F_AUTO_ARM && state & CS_ARMED
	                    && !(flags & F_SHOW_BORDER)));
	d.loff = 0;
	if (flags & F_3D && OXTThemeGetLook() == LF_WIN95
	        && state & CS_HILITED && (d.style == F_STANDARD
	                                  || (d.indicator && flags & F_SHOW_ICON)))
		d.loff = 1;

	bool t_use_alpha_layer = false;
	d.themed_menu = drawthemedmenu(dc, d);
	if (!d.themed_menu)
	{
		drawbackground(dc, d);
		if (state & CS_SHOW_DEFAULT && !OXTThemeGetCurrent())
			drawdefault(dc, d.shadowrect);
		drawstyle(dc, d);
		t_use_alpha_layer = setlabelcolor(dc, d);
	}

	// MW-2009-06-14: We will assume (perhaps unwisely) that is 'opaque' is set
	//   then the background is now, completely opaque.
	bool t_was_opaque = false;
	if (getflag(F_OPAQUE))
		t_was_opaque = dc -> changeopaque(true);

	OXTStringRef t_label = getlabeltext();
	Boolean icondrawed = False;
	
	if (drawiconwithgravity(dc))
		icondrawed = True;

	if (flags & F_SHOW_NAME && !OXTStringIsEmpty(t_label) && menucontrol != MENUCONTROL_SEPARATOR)
	{
		if (drawname(dc, d, t_label))
			icondrawed = True;
	}

    if (t_use_alpha_layer)
    {
        dc->end();
    }
    
	if (flags & F_DISABLED && OXTThemeGetLook() == LF_MOTIF)
		dc->setfillstyle(FillSolid, nil, 0 , 0);
	if (d.indicator && !(flags & F_SHOW_ICON)
	        && (state & CS_HILITED || !(flags & F_SHOW_HILITE)))
	{
		if (getstyleint(flags) == F_CHECK)
			drawcheck(dc, d.shadowrect, d.white);
		if (getstyleint(flags) == F_RADIO)
			drawradio(dc, d.shadowrect, d.white);
	}

	if (!icondrawed &&flags & F_SHOW_ICON && icons != NULL && icons->curicon != NULL)
		icons->curicon->drawcentered(dc, d.centerx + d.loff, d.centery + d.loff,
		                             (state & CS_HILITED) != 0);

	// MW-2009-06-14: Reset opaqueness
	if (getflag(F_OPAQUE))
		dc -> changeopaque(t_was_opaque);
}

// The theme draws the button, as one in the menu bar or as an item of a menu. Then it has no
// other background or border
bool OXTButton::drawthemedmenu(OXTDC *dc, OXTButtonDrawing& d)
{
	// (the theme draws with the menu's own colour, where it has one)
	OXTThemeMenuHilite t_own_hilite;
	const OXTThemeMenuHilite *t_menu_hilite = nil;
	if ((d.style == F_MENU || menucontrol != MENUCONTROL_NONE) &&
		getmenuhilite(t_own_hilite . back, t_own_hilite . words))
		t_menu_hilite = &t_own_hilite;

	if (d.style == F_MENU && menumode == WM_PULLDOWN && OXTThemeGetCurrent() != NULL &&
		getstack() -> hasmenubar() && getparent() -> hasname(getstack() -> getmenubar()) &&
		OXTThemeGetCurrent() -> drawmenuheaderbackground(dc, d.dirty, this, t_menu_hilite))
	{
        //dc -> setforeground(getflag(F_DISABLED) ? dc -> getgray() : dc -> getblack());
        setforeground(dc, DI_PSEUDO_BUTTON_TEXT, False);
		setmenuhiliteink(dc);
		return true;
	}

	if (menucontrol != MENUCONTROL_NONE && OXTThemeGetCurrent() != NULL &&
			OXTThemeGetCurrent() -> drawmenuitembackground(dc, d.dirty, this, t_menu_hilite))
	{
		d.indicator = False;
        //dc -> setforeground(getflag(F_DISABLED) ? dc -> getgray() : dc -> getblack());
        setforeground(dc, DI_PSEUDO_BUTTON_TEXT, False);
		setmenuhiliteink(dc);
		return true;
	}

	return false;
}

void OXTButton::drawbackground(OXTDC *dc, const OXTButtonDrawing& d)
{
	bool t_skip_background_fill = false;
#if defined(_MACOSX)
	// tperry 2nd November 2025: Don't fill background for menu buttons when theme rendering is available
	t_skip_background_fill = (d.style == F_MENU && OXTThemeGetCurrent() != NULL && 
	                          (OXTThemeGetCurrent()->iswidgetsupported(WTHEME_TYPE_OPTIONBUTTON) ||
	                           OXTThemeGetCurrent()->iswidgetsupported(WTHEME_TYPE_PULLDOWN) ||
	                           OXTThemeGetCurrent()->iswidgetsupported(WTHEME_TYPE_COMBOBUTTON)));
#endif
	//define when to not draw using themes
	if (t_skip_background_fill || !(flags & F_OPAQUE && (OXTThemeGetCurrent() == NULL || !d.noback
	                         || ((d.style == F_STANDARD && (OXTThemeGetCurrent() != NULL &&
	                                                     !OXTThemeGetCurrent()->iswidgetsupported(WTHEME_TYPE_PUSHBUTTON))) ||
	                             (d.style == F_RECTANGLE && (OXTThemeGetCurrent() != NULL &&
	                                                      !OXTThemeGetCurrent()->iswidgetsupported(WTHEME_TYPE_BEVELBUTTON))))
	                         || !(flags & F_SHOW_BORDER)
	                         || flags & F_SHADOW)))
		return;

	OXTRectangle trect = d.shadowrect;
	if (d.style != F_ROUNDRECT)
	{
		if (flags & F_SHOW_BORDER && !(d.isstdbtn && d.noback))
			trect = OXTU_reduce_rect(trect, borderwidth);
	}
	else
		if (flags & F_SHOW_BORDER)
			trect = OXTU_reduce_rect(trect, borderwidth >> 1);
	bool t_fill_rev = (((state & CS_HILITED && flags & F_HILITE_FILL)
	               || (state & CS_ARMED && flags & F_ARM_FILL)
	               || (state & CS_ARMED && !(flags & F_SHOW_BORDER)
	               && OXTThemeGetLook() != LF_MOTIF)) && d.loff == 0
	              && (flags & F_SHOW_ICON || !d.indicator))
	              || (d.white && state & CS_KFOCUSED && !(state & CS_SUBMENU))
	              || (d.macoption && state & CS_SUBMENU);
	bool t_fill_hilite = (d.white || ((state & CS_ARMED && !(flags & F_SHOW_BORDER))
	                                && !d.macoption));
	setforeground(dc, DI_BACK, t_fill_rev, t_fill_hilite);
	// OXT-Beyond: on the web, a push button or a tab panel that would
	// take its colour from the card takes the theme's face instead
	// (getwebthemeface); its hilited fill is as before
	OXTColor t_web_face;
	if (!t_fill_rev && !t_fill_hilite && getwebthemeface(dc -> gettype(), t_web_face))
	{
		dc -> setforeground(t_web_face);
		dc -> setfillstyle(FillSolid, nil, 0, 0);
	}
	switch (d.style)
	{
	case F_MENU:
	case F_CHECK:
	case F_RADIO:
	case F_RECTANGLE:
	case F_STANDARD:
            if ((d.isstdbtn && (state & CS_HILITED))
                || OXTThemeGetCurrent() == NULL
                || !((getstack()->ismetal() && OXTThemeGetCurrent()->drawmetalbackground(dc, d.dirty, trect, this))
                      || (d.style == F_MENU && menumode == WM_TOP_LEVEL && OXTThemeGetCurrent()->iswidgetsupported(WTHEME_TYPE_TABPANE))))

		{
			if (d.isstdbtn && d.noback)
			{
				trect = OXTU_reduce_rect(trect, 1);
				if (state & CS_HILITED)
				{
                    uint2 t_index;
					if (getcindex(DI_HILITE, t_index) || getpindex(DI_HILITE, t_index))
						setforeground(dc, DI_HILITE, False, False);
					else
						dc->setforeground(dc->getgray());
				}
				dc->fillrect(trect);
			}
			else
			{
				if (d.style == F_MENU && menumode == WM_TOP_LEVEL)
				{
					uint2 theight = OXTRealToInteger<uint2>(OXTFontGetAscent(m_font) + 8 - 1);
					trect.y += theight;
					trect.height -= theight;
				}
				dc->fillrect(trect);
			}
			}
		break;
	case F_ROUNDRECT:
		dc->fillroundrect(trect, DEFAULT_RADIUS);
		break;
	case F_OVAL_BUTTON:
		dc->fillarc(trect, 0, 360);
		break;
	}
}

// The border around the default button, where no theme draws one
void OXTButton::drawdefault(OXTDC *dc, const OXTRectangle& p_rect)
{
	switch (OXTThemeGetLook())
	{
	case LF_MOTIF:
		draw3d(dc, OXTU_reduce_rect(p_rect, -MOTIF_DEFAULT_WIDTH), ETCH_SUNKEN, borderwidth >> 1);
		drawborder(dc,  OXTU_reduce_rect(p_rect, -MOTIF_DEFAULT_WIDTH), borderwidth >> 1);
		break;
	case LF_MAC:
		drawmacdefault(dc, OXTU_reduce_rect(p_rect, -3));
		break;
	case LF_WIN95:
		drawborder(dc, OXTU_reduce_rect(p_rect, -WIN95_DEFAULT_WIDTH), WIN95_DEFAULT_WIDTH);
	default:
		break;
	}
}

// The border of each style, and all of a menu
void OXTButton::drawstyle(OXTDC *dc, OXTButtonDrawing& d)
{
	switch (getstyleint(flags))
	{
	case F_MENU:
		switch (menumode)
		{
		case WM_PULLDOWN:
                if ((state & CS_ARMED && !(flags & F_SHOW_BORDER) &&
                     (OXTThemeGetLook() == LF_MOTIF || (OXTThemeGetCurrent() && OXTThemeGetCurrent()->getthemeid() == LF_NATIVEGTK)))
			        || flags & F_SHOW_BORDER)
				drawpulldown(dc, d.shadowrect);
			break;
		case WM_OPTION:
			drawoption(dc, d.shadowrect, d.content_rect);
			break;
		case WM_COMBO:
			break;
		case WM_TOP_LEVEL:
			drawtabs(dc, d.shadowrect);
			break;
		}
		if (menumode != WM_CASCADE || !(flags & F_AUTO_ARM))
			break;
		[[fallthrough]];
	case F_CHECK:
	case F_RADIO:
	case F_RECTANGLE:
	case F_STANDARD:
		if (flags & F_SHADOW)
			drawshadow(dc, rect, shadowoffset);
		if (flags & F_3D)
			draw3dborder(dc, d);
		else
			if ((state & CS_HILITED && flags & F_HILITE_BORDER)
			        || flags & F_SHOW_BORDER
			        || ((state & (CS_ARMED | CS_KFOCUSED)) && flags & F_ARM_BORDER))
				drawborder(dc, d.shadowrect, borderwidth);
		break;
	case F_ROUNDRECT:
		if (borderwidth != 0)
		{
			// MM-2014-04-08: [[ Bug 11662/11398 ]] Let the context take care of insetting the rectangle.
			//  This solves 2 bugs. Round rect buttons are drawn at the wrong size (compared to square buttons) (11662)
			//  and the corners of round rect buttons are inconsistent (11398).
			dc->setlineatts(borderwidth - 1, LineSolid, CapButt, JoinBevel);
			setforeground(dc, DI_FORE, False);
			dc->drawroundrect(d.shadowrect, DEFAULT_RADIUS, true);
			dc->setlineatts(0, LineSolid, CapButt, JoinBevel);
		}
		break;
	case F_OVAL_BUTTON:
		if ((state & CS_HILITED && flags & F_HILITE_BORDER)
		        || flags & F_SHOW_BORDER
		        || ((state & (CS_ARMED | CS_KFOCUSED)) && flags & F_ARM_BORDER))
		{
			setforeground(dc, DI_FORE, False);
			dc->drawarc(d.shadowrect, 0, 360);
		}
		break;
	}
}

void OXTButton::draw3dborder(OXTDC *dc, OXTButtonDrawing& d)
{
	uint2 i;
	if ((state & CS_HILITED && flags & F_HILITE_BORDER)
	        || (flags & F_AUTO_ARM && state & CS_ARMED && flags & F_ARM_BORDER
	        && !d.indicator && OXTThemeGetLook() == LF_MOTIF))
		if (d.isstdbtn && d.noback)
			drawstandardbutton(dc, d.shadowrect);
		else
			if (OXTThemeGetLook() != LF_MOTIF && state & CS_SHOW_DEFAULT
			        && borderwidth == DEFAULT_BORDER)
			{
				setforeground(dc, DI_BOTTOM, False);
				dc->drawrect(d.shadowrect);
			}
			else
				draw3d(dc, d.shadowrect, flags & F_SHOW_BORDER ? ETCH_SUNKEN_BUTTON
				       : ETCH_RAISED, borderwidth);
	else
		if (flags & F_SHOW_BORDER || (OXTThemeGetLook() == LF_MOTIF
		        && (state & (CS_ARMED | CS_KFOCUSED)) && flags & F_ARM_BORDER))
		{
			if (d.isstdbtn && d.noback)
				drawstandardbutton(dc, d.shadowrect);
			else
			{
				uint2 bwidth = borderwidth;
				draw3d(dc, d.shadowrect, d.shadowrect.height <= bwidth
				       || (state & CS_HILITED && flags & F_HILITE_BORDER)
				       ? ETCH_SUNKEN_BUTTON : ETCH_RAISED, bwidth);
			}
		}
		else if (!(flags & F_SHOW_BORDER) && OXTThemeGetCurrent() && OXTThemeGetCurrent()->getthemeid() == LF_NATIVEGTK
                 && (!getcindex(DI_BACK, i) && !getpindex(DI_BACK,i))
		         && flags & MENU_ITEM_FLAGS && flags & F_AUTO_ARM)
		{
			// FG-2014-07-30: [[ Bugfix 9405 ]]
			// Clear the previously drawn highlight before drawing GTK highlight
			setforeground(dc, DI_BACK, False, False);
			dc->fillrect(d.shadowrect);

            if (state & CS_ARMED && !fillmenuhilite(dc, d.shadowrect))
            {
                OXTWidgetInfo winfo;
                winfo.type = WTHEME_TYPE_MENUITEMHIGHLIGHT;
                getwidgetthemeinfo(winfo);
                OXTThemeGetCurrent()->drawwidget(dc, winfo, d.shadowrect);
            }
		}
}

// The colour that its words are drawn in. True when they are drawn into a layer of their own,
// which ends after them
bool OXTButton::setlabelcolor(OXTDC *dc, const OXTButtonDrawing& d)
{
	if (flags & F_DISABLED)
    {
		if (OXTThemeGetLook() == LF_MOTIF)
		{
			setforeground(dc, DI_FORE, False);
			dc->setopacity(127);
			dc->begin(false);
			return true;
		}
		else if (IsMacLF())
		{
			// OXT-Beyond: a grey that can be told from the colour
			// under the words, in a window that takes it from the stack
			// that owns its own (getreadablewords)
			OXTColor t_gray = dc->getgray();
			OXTColor t_words;
			if (!getreadablewords(DI_PSEUDO_BUTTON_TEXT, dc->gettype(), &t_gray, t_words))
				t_words = t_gray;
			dc->setforeground(t_words);
			dc->setfillstyle(FillSolid, nil, 0, 0);
		}
		else
			setforeground(dc, DI_TOP, False);
    }
	else
    {
		// OXT-Beyond: an option menu that has the focus is filled with
		// the hilite, and its words are of the colour for that. A GTK
		// theme draws the whole menu over the fill, so there the words
		// were white on its light grey, and stayed so after a choice,
		// as the menu keeps the focus: they are as without the focus
		bool t_theme_covers_fill = IsNativeGTK() && d.style == F_MENU && menumode == WM_OPTION;
		if ((d.white && !t_theme_covers_fill && state & CS_KFOCUSED && !(state & CS_SUBMENU)) ||
			(d.isstdbtn && d.noback && (OXTThemeGetCurrent() == NULL || (OXTThemeGetCurrent()->getthemeid() != LF_NATIVEWIN && OXTThemeGetCurrent()->getthemeid() != LF_NATIVEGTK)) && state & CS_HILITED && !kOXTThemeIsAqua) ||
			(OXTThemeGetLook() != LF_MOTIF && d.style == F_MENU && flags & F_OPAQUE && state & CS_ARMED && !(flags & F_SHOW_BORDER)))
		{
			setforeground(dc, DI_PSEUDO_BUTTON_TEXT_SEL, False, True);
			// OXT-Beyond: a menu item hilited on the theme's hilite in
			// the theme's hilited words when the colour it takes
			// cannot be read there (getmenuitemarmedink)
			OXTColor t_armed_ink;
			if (getmenuitemarmedink(dc, t_armed_ink))
			{
				dc->setforeground(t_armed_ink);
				dc->setfillstyle(FillSolid, nil, 0, 0);
			}
			setmenuhiliteink(dc);
		}
		else
		{
			setforeground(dc, DI_FORE, ((state & CS_HILITED && flags & F_HILITE_FILL)
			                            || ((state & CS_ARMED && flags & F_ARM_FILL) && flags & F_OPAQUE && ((OXTThemeGetLook() != LF_WIN95 && !kOXTThemeIsAqua)))
			                            || d.style != F_STANDARD), False);
#if defined(TARGET_PLATFORM_LINUX)
			// OXT-Beyond: a menu item's words on a colour of its own
			// that the theme's text colour cannot be read on, black or
			// white by that colour, as its tick
			// (OXTButtonMenuItemTextInkOnOwnColour)
			OXTColor t_ink;
			if (OXTButtonMenuItemTextInkOnOwnColour(this, dc, t_ink))
			{
				dc->setforeground(t_ink);
				dc->setfillstyle(FillSolid, nil, 0, 0);
			}
#endif
		}
    }

	return false;
}

bool OXTButton::drawiconwithgravity(OXTDC *dc)
{
    // SN-2014-08-12: [[ Bug 13155 ]] Don't try to draw the icons if the button has not got any
    // SN-2014-12-17: [[ Bug 14249 ]] Do not try to draw the curicon if there is no current
    //  icon (as it may after loading a stack).
	if (icons == NULL || !icons -> curicon || m_icon_gravity == kOXTGravityNone)
		return false;

	// MW-2014-06-19: [[ IconGravity ]] Use iconGravity to place the icon.
	int t_left, t_top, t_right, t_bottom;
	t_left = rect . x + leftmargin + borderwidth;
	t_top = rect . y + topmargin + borderwidth;
	t_right = rect . x + rect . width - rightmargin - borderwidth;
	t_bottom = rect . y + rect . height - bottommargin - borderwidth;
	
	OXTRectangle t_rect;
	if (t_left < t_right)
		t_rect . x = t_left, t_rect . width = t_right - t_left;
	else
		t_rect . x = (t_left + t_right) / 2, t_rect . width = 0;
	if (t_top < t_bottom)
		t_rect . y = t_top, t_rect . height = t_bottom - t_top;
	else
		t_rect . y = (t_top + t_bottom) / 2, t_rect . height = 0;
	icons -> curicon -> drawwithgravity(dc, t_rect, m_icon_gravity);
	return true;
}

// OXT-Beyond: how far a button's label is drawn above its centre: 2 pixels on a Mac, or none for
// the label of a check box or radio button whose box AppKit draws (OXTButton::placename)
static coord_t OXTButtonLabelLift(bool p_beside_native_box)
{
#if defined(_MACOSX)
	return p_beside_native_box ? 0 : 2;
#else
	return 0;
#endif
}

// Where the lines of its label begin, and how high they are
void OXTButton::placename(const OXTButtonDrawing& d, OXTButtonLines& n)
{
	n.ascent = OXTFontGetAscent(m_font);
	n.descent = OXTFontGetDescent(m_font);
	coord_t fleading;
	fleading = OXTFontGetLeading(m_font);
	n.height = n.ascent + n.descent + fleading;

    // OXT-Beyond: the Mac's labels are drawn 2 pixels higher than
    // their centre (below), which suits a push button's bezel. A
    // check box's or radio button's box is drawn by AppKit in the
    // middle of the button, so its label sat 2 pixels above its box
    // (micmac, openxtalk.org p=27436; since the native Mac controls
    // came in, 0.2.7 and 0.2.8 alike). Such a label is centred as
    // LiveCode Community centres it, level with its box. A check box
    // with an icon (no native box) or a menu's item is as before
	coord_t t_lift;
	t_lift = OXTButtonLabelLift(d.indicator && !(flags & F_SHOW_ICON) && !(flags & F_AUTO_ARM) && IsMacLFAM());

	n.sx = d.shadowrect.x + leftmargin + borderwidth - DEFAULT_BORDER;
    if (n.count == 1)
    {
        // Centre things on the middle of the ascent. OXT-Beyond: Half a pixel is rounded
        // down the page beside the window's edges too, where 'roundf' goes up.
		n.sy = floorf(d.centery + (n.ascent-n.descent)/2 + 0.5f) - t_lift;
        n.theight = n.ascent;
    }
    else
    {
        // Centre things by centring the bounding box of the text
		n.sy = d.centery - (n.count * n.height / 2) + fleading/2 + n.ascent - t_lift;
        n.theight = n.count * n.height;
    }
}

// Where its icon is beside its label, and where the label is then
void OXTButton::placeicon(OXTButtonDrawing& d, OXTButtonLines& n)
{
	switch (flags & F_ALIGNMENT)
	{
	case F_ALIGN_LEFT:
	case F_ALIGN_JUSTIFY:
		d.centerx = d.shadowrect.x + d.shadowrect.width - rightmargin
		          - (icons->curicon->getrect().width >> 1);
		break;
	case F_ALIGN_CENTER:
            // OXT-Beyond: (rounded the same way above the window's edge)
            d.centery = OXTRealToInteger<int2>(floorf(d.centery - ((n.theight / 2) + 1)));
            n.sy = d.shadowrect.y + d.shadowrect.height - bottommargin - n.theight
                + n.ascent - n.descent - 1;
		break;
	case F_ALIGN_RIGHT:
		d.centerx = d.shadowrect.x + leftmargin
		          + (icons->curicon->getrect().width >> 1);
		break;
	}
}

// Where the line begins that is n.width wide
void OXTButton::placeline(const OXTButtonDrawing& d, OXTButtonLines& n, bool p_is_first)
{
	switch (flags & F_ALIGNMENT)
	{
	case F_ALIGN_LEFT:
	case F_ALIGN_JUSTIFY:
		if (p_is_first)
		{
			if (d.indicator && !(flags & F_SHOW_ICON))
			{
				n.sx += GetCheckSize() + leftmargin;
				if (OXTThemeGetLook() == LF_WIN95)
				{
					n.sy++;
					n.sx--;
				}
			}
			if (IsMacLFAM()
                && ((d.style == F_STANDARD && d.noback)|| (d.style == F_MENU
                                                       && menumode == WM_OPTION)))
				n.sx += 5;
		}
		break;
	case F_ALIGN_CENTER:
		n.sx = floorf(d.centerx - (n.width / 2));
		if (menumode == WM_OPTION || menumode == WM_COMBO)
			n.sx -= optionrect.width;
		// MH-2007-03-16 [[ Bug 3598 ]] Centering of the label did not work correctly on mac os classic and non vista windows option buttons.
		if (menumode == WM_OPTION && ((OXTThemeGetLook() == LF_WIN95 && !d.themed_menu) || OXTThemeGetLook() == LF_MAC))
			n.sx = d.content_rect . x + (d.content_rect . width - leftmargin) / 2 - n.width / 2;
		if (menumode == WM_CASCADE)
			n.sx -= rect.height >> 1;
		break;
	case F_ALIGN_RIGHT:
		n.sx = d.shadowrect.x + d.shadowrect.width - rightmargin - n.width
		     - (borderwidth - DEFAULT_BORDER);
		if (menumode == WM_OPTION)
			n.sx -= optionrect.width << 1;
		if (menumode == WM_CASCADE)
			n.sx -= rect.height;
		break;
	}
}

#if defined(_MACOSX)
// Whether its words are white, as they are on the accent colour
bool OXTButton::haswhitelabel(const OXTButtonDrawing& d)
{
	// FG-2014-10-29: [[ Bugfix 13842 ]] On Yosemite, glowing buttons
	// should draw with white text.
	// tperry 18th October 2025: Extended to handle default buttons with accent color
	// OXT-Beyond: a hilited one only before macOS 11. From
	// macOS 11 AppKit draws a hilited push button (setHighlighted,
	// mac-theme-draw.mm) a light grey in the light appearance, not in
	// the accent colour, and a white label on it could hardly be
	// seen (the Dictionary's chosen syntax, "xTalk Script"); it
	// takes the label's own colour there, as an unhilited one
	// does. A default button keeps its white label on the accent
	// colour, and macOS 10.10 to 10.15 are as before
	if (IsMacLFAM() && OXTOSVersionGetCurrent() >= OXTOSVersionMake(10,10,0)
		&& !(flags & F_DISABLED) && d.isstdbtn && getstyleint(flags) == F_STANDARD
		&& (((state & CS_HILITED) && OXTOSVersionGetCurrent() < OXTOSVersionMake(10,16,0))
			|| (state & CS_SHOW_DEFAULT))
		&& rect.height <= 24 && OXTUIDC::isapplicationactive())
		return true;
	
	// tperry 18th October 2025: Default button with accent color needs white text
	// OXT-Beyond: only while the app is active, as above. In
	// the background the theme draws a default button plain,
	// without its accent colour (drawstandardbutton:
	// WTHEME_STATE_SUPPRESSDEFAULT), and a white label on it
	// could not be seen: after a script launched another app
	// every default button was white on white (Skids,
	// openxtalk.org p=26152). It has the label's own colour
	// there, as any other button has
	uint2 t_index;
	if ((state & CS_SHOW_DEFAULT) && !(flags & F_DISABLED) && d.isstdbtn
		&& getstyleint(flags) == F_STANDARD
		&& !getcindex(DI_FORE, t_index) && !getpindex(DI_FORE, t_index)
		&& OXTUIDC::isapplicationactive())
	{
		return true;
	}

	return false;
}
#endif

// The lines of its name or label, and its icon beside them. True when its icon is drawn
bool OXTButton::drawname(OXTDC *dc, OXTButtonDrawing& d, OXTStringRef p_label)
{
	// Split the string on the newlines
	OXTAutoArrayRef lines;
	if (!OXTStringSplit(p_label, OXTSTR("\n"), nil, kOXTCompareExact, &lines))
	{
		// (The button is drawn without its name)
		lines = kOXTEmptyArray;
		OXTNoMemoryTellScript();
	}
	OXTButtonLines n;
	n.count = OXTArrayGetCount(*lines);
	placename(d, n);

	coord_t starty = n.sy;
	n.width = 0;

	dc->save();
	dc->cliprect(d.content_rect);

	// MW-2014-06-19: [[ IconGravity ]] Use old method of calculating icon location if gravity is none.
	bool t_icon_is_drawn = false;
	if (flags & F_SHOW_ICON && icons != NULL && icons->curicon != NULL && m_icon_gravity == kOXTGravityNone)
	{
		placeicon(d, n);
		icons->curicon->drawcentered(dc, d.centerx + d.loff, d.centery + d.loff, (state & CS_HILITED) != 0);
		t_icon_is_drawn = true;
	}

	// OXT-Beyond: a disabled label on a background the theme makes
	// dark is drawn once, in a grey, not etched
	// (OXTButtonDisabledInkOnDarkTheme)
	OXTColor t_disabled_ink = {0, 0, 0};
	bool t_flat_disabled;
	t_flat_disabled = (flags & F_DISABLED) != 0 && !d.themed_menu && OXTThemeGetLook() == LF_WIN95
	                  && OXTButtonDisabledInkOnDarkTheme(this, dc, t_disabled_ink);

	uindex_t t_totallen = 0;
	for (uindex_t t_line = 0 ; t_line < n.count ; t_line++)
	{
		// Note: 'lines' is an array of strings
		OXTValueRef lineval = nil;
		OXTArrayFetchValueAtIndex(*lines, t_line + 1, lineval);
		OXTStringRef line = (OXTStringRef)(lineval);
        // MM-2014-04-16: [[ Bug 11964 ]] Pass through the transform of the stack to make sure the measurment is correct for scaled text.
        n.width = OXTFontMeasureTextFloat(m_font, line, getstack() -> getdevicetransform());
		
		// Mnemonic position calculation
		uindex_t t_mnemonic = 0;
		uindex_t t_linelen = OXTStringGetLength(line);
		if (mnemonic > t_totallen && mnemonic <= t_totallen + t_linelen)
			t_mnemonic = mnemonic - t_totallen;
		
		placeline(d, n, t_line == 0);
		uint2 fontstyle;
		fontstyle = gettextstyle();
		if (t_flat_disabled)
			dc -> setforeground(t_disabled_ink);
		else if ((flags & F_DISABLED) != 0 && !d.themed_menu && OXTThemeGetLook() == LF_WIN95)
		{
			drawlabel(dc, OXTRealToInteger<int2>(floorf(n.sx + 1 + d.loff)), OXTRealToInteger<int>(floorf(n.sy + 1 + d.loff)), OXTRealToInteger<uint2>(n.width), d.shadowrect, line, fontstyle, t_mnemonic);
			if (getstyleint(flags) == F_MENU && menumode == WM_CASCADE)
			{
				d.shadowrect.x++;
				d.shadowrect.y++;
				drawcascade(dc, d.shadowrect); // draw arrow in text color
				d.shadowrect.x--;
				d.shadowrect.y--;
			}
			setforeground(dc, DI_BOTTOM, False);
		}
#if defined(_MACOSX)
		if (haswhitelabel(d))
		{
			OXTColor t_white;
			t_white.red = t_white.green = t_white.blue = 0xFFFF;
			dc->setforeground(t_white);
		}
		// PM-2014-11-26: [[ Bug 14070 ]] [Removed code] Make sure text color in menuButton inverts when hilited
#endif
		drawlabel(dc, OXTRealToInteger<int2>(floorf(n.sx + d.loff)), OXTRealToInteger<int>(floorf(n.sy + d.loff)), OXTRealToInteger<uint2>(n.width), d.shadowrect, line, fontstyle, t_mnemonic);

		if (getstyleint(flags) == F_MENU && menumode == WM_CASCADE && !d.themed_menu)
			drawcascade(dc, d.shadowrect); // draw arrow in text color
		if ((flags & F_DISABLED && OXTThemeGetLook() == LF_WIN95) || d.themed_menu)
			setforeground(dc, DI_TOP, False);
		n.sy += n.height;
		
		t_totallen += t_linelen;
	}

	dc->restore();

	if (labelwidth != 0 && !isunnamed())
	{
		OXTStringRef t_name = OXTNameGetString(getname());
        drawdirectionaltext(dc, rect.x + leftmargin, OXTRealToInteger<int2>(starty), t_name, m_font);
	}
	
	// MW-2012-01-27: [[ Bug 9432 ]] Native GTK handles focus borders itself
	//   so don't render the win95-style one.
	if (OXTThemeGetLook() == LF_WIN95 && !IsNativeGTK() && state & CS_KFOCUSED && !(flags & F_AUTO_ARM) && !d.white)
	{
		OXTRectangle trect;
		if (d.indicator && n.count == 1)
			OXTU_set_rect(trect, OXTRealToInteger<int2>(n.sx - 1), OXTRealToInteger<int2>(starty - n.ascent), OXTRealToInteger<uint2>(n.width + 2), OXTRealToInteger<uint2>(n.ascent + n.descent));
		else
			trect = OXTU_reduce_rect(d.shadowrect, 3);

		drawnamefocus(dc, trect);
	}

	return t_icon_is_drawn;
}

// The dots around it, or around its words, while it has the focus
void OXTButton::drawnamefocus(OXTDC *dc, OXTRectangle trect)
{
#if defined(X11) || defined(_WINDOWS)
	dc->setforeground(dc->getblack());
	dc->setfillstyle(FillSolid, nil, 0, 0);
	dc->setlineatts(1, LineOnOffDash, CapButt, JoinBevel);				
	dc->setdashes(0, dotlist, 2);
	dc->setfunction(GXinvert);

	// MM-2013-11-05: [[ Bug 11355 ]] - Handle the insetting of the dashed border manually - was causing drawing artefacts previously.
	trect . width -= 1; trect . height -= 1;
	dc->drawrect(trect, false);

	dc->setfunction(GXcopy);
	dc->setlineatts(0, LineSolid, CapButt, JoinBevel);
#else
	// Windows 95 and Mac don't support user line styles, so kludge away
	setforeground(dc, DI_BACK, False);
	dc->setbackground(dc->getblack());
	dc->setfillstyle(FillOpaqueStippled, nil, 0, 0);
	OXTRectangle xrect = trect;
	xrect.height = 1;
	dc->fillrect(xrect);
	xrect.y = trect.y + trect.height - 1;
	dc->fillrect(xrect);
	xrect = trect;
	xrect.width = 1;
	dc->fillrect(xrect);
	xrect.x = trect.x + trect.width - 1;
	dc->fillrect(xrect);
	dc->setbackground(OXTscreen->zero_pixel);
	dc->setfillstyle(FillSolid, nil, 0 , 0);
#endif
}

void OXTButton::drawlabel(OXTDC *dc, int2 sx, int sy, uint2 twidth, const OXTRectangle &srect, OXTStringRef p_label, uint2 fstyle, uindex_t p_mnemonic)
{
	if (getstyleint(flags) == F_MENU && menumode == WM_OPTION
	        && OXTThemeGetLook() != LF_WIN95)
		sx += 2;
	/*if (IsMacLFAM()
	        && (getstyleint(flags) == F_STANDARD  || getstyleint(flags) == F_MENU
	            && menumode == WM_OPTION))
		sy--;*/

    drawdirectionaltext(dc, sx, sy, p_label, m_font);
	
	if (!OXTStringIsEmpty(*acceltext))
	{
        // MM-2014-04-16: [[ Bug 11964 ]] Pass through the transform of the stack to make sure the measurment is correct for scaled text.
        uint2 awidth = OXTFontMeasureText(m_font, *acceltext, getstack() -> getdevicetransform());
		if (rightmargin == defaultmargin || menucontrol == MENUCONTROL_ITEM)
            drawdirectionaltext(dc, srect.x + srect.width - rightmargin - awidth, sy, *acceltext, m_font);
		else
            drawdirectionaltext(dc, srect.x + srect.width - rightmargin, sy, *acceltext, m_font);
	}

	if (fstyle & FA_UNDERLINE)
		dc->drawline(sx, sy + 1, sx + twidth, sy + 1);
	if (fstyle & FA_STRIKEOUT)
	{
		int32_t fascent;
		fascent = OXTRealToInteger<int32_t>(OXTFontGetAscent(m_font));
		dc->drawline(sx, sy - (fascent >> 1), sx + twidth, sy - (fascent >> 1));
	}
	if (!IsMacLF() && mnemonic
        && (gettheme() == kOXTInterfaceThemeLegacy || (OXTscreen->querymods() & MS_ALT)))
	{
		if (p_mnemonic > 0)
		{
			OXTRange t_before = OXTRangeMake(0, mnemonic - 1);
			OXTRange t_letter = OXTRangeMake(mnemonic - 1, 1);
            
			// MM-2014-04-16: [[ Bug 11964 ]] Pass through the transform of the stack to make sure the measurment is correct for scaled text.
            int32_t mstart = sx + OXTFontMeasureTextSubstring(m_font, p_label, t_before, getstack() -> getdevicetransform());
            int32_t mwidth = OXTFontMeasureTextSubstring(m_font, p_label, t_letter, getstack() -> getdevicetransform());

#ifdef TARGET_PLATFORM_WINDOWS
			// No idea why this fudge-factor is required on Windows...
			// Without it, the mnemonic underlines are drawn too far
			// to the left, mis-aligning them with the mnemonic letter.
			mstart -= 1;
#endif

			sy += mnemonicoffset;
			dc->drawline(mstart, sy, mstart + mwidth - 1, sy);
		}
	}
}

#if defined(TARGET_PLATFORM_LINUX)
// OXT-Beyond: whether one of the engine's menu items sits on a dark colour.
// A menu item's tick, its radio dot and a submenu's arrow are white on a
// dark appearance and black on a light one (tperry, January 2026). Linux's
// systemAppearance is always light, though (OXTUIDC::getsystemappearance): a
// dark GTK theme comes in as the theme's colours, not as an appearance, so
// they were black on a dark theme's menu (forum, rc.6.3: File >
// Import Stack's HyperCard options looked unticked). There the colour behind
// the item decides: the one the item fills its background with (OXTButton::
// draw: menu items are opaque), which is the first colour from the item up
// (the item's, its menu's, then from the menu's button up) or the theme's.
// Until 0.2.7-rc.6.14 a colour of its own anywhere on that way kept the
// marks black whatever the colour, so in a window of a dark colour of its
// own a menu's marks were black on dark, though its text was the theme's
// white (forum, p=25972, rc.6.13 on Ubuntu MATE in the dark).
// A light colour, a pattern (no one colour to read) and a stack used as a
// menu keep their black marks, as before
static bool OXTButtonMenuItemIsOnDarkTheme(OXTButton *p_item, OXTDC *p_dc)
{
	if (p_item -> getmenucontrol() != MENUCONTROL_ITEM)
		return false;

	// The colour the item fills its background with: its own or the first
	// above it (OXTObject::getforecolor), else the theme's
	OXTColor t_color;
	OXTPatternRef t_pattern = nil;
	int2 t_x, t_y;
	if (!p_item -> getforecolor(DI_BACK, False, False, t_color, t_pattern, t_x, t_y, p_dc -> gettype(), p_item))
		return false;
	if (t_pattern != nil)
		return false;

	// Rec. 601 luma, out of 65535
	uint32_t t_luma;
	t_luma = (299 * uint32_t(t_color . red) + 587 * uint32_t(t_color . green) + 114 * uint32_t(t_color . blue)) / 1000;
	return t_luma < 32768;
}

// OXT-Beyond: the colour of a menu item's words when the colour behind them
// is one of the user's own that the theme's text colour cannot be read on.
// An item's words are the first text colour from the item up, else the
// theme's; the colour behind them is the first background colour from the
// item up (its menu's, then from the menu's button up: a window's colour of
// its own reaches its menus), else the theme's. Until 0.2.7-rc.6.16 the
// words were the theme's whatever that colour was, so in a window of a
// light colour of its own in a dark theme they were light grey on near
// white (Adwaita-dark's 238 on 236,236,236), and in a window of a dark one
// in a light theme the theme's dark grey on dark (Adwaita's on 48,52,58).
// When the theme's text and that colour are both dark or both light, the
// words are drawn white or black by that colour, as the item's tick
// (OXTButtonMenuItemIsOnDarkTheme). Nothing changes for an item with a text
// colour or pattern of its own anywhere on the way, for one on the theme's
// colour or on a pattern, for an armed item (drawn on the theme's hilite
// colour, as before), nor where the theme's text can already be read
static bool OXTButtonMenuItemTextInkOnOwnColour(OXTButton *p_item, OXTDC *p_dc, OXTColor &r_ink)
{
	if (p_item -> getmenucontrol() != MENUCONTROL_ITEM)
		return false;

	// The objects getforecolor looks to for both colours, in its order: a
	// text colour or pattern of the user's anywhere keeps the words as they
	// are, and so does a background that is the theme's or a pattern
	bool t_own_back = false;
	for (OXTObject *t_object = p_item; t_object != nil && t_object != OXTdispatcher; t_object = t_object -> getparent())
	{
		uint2 t_index;
		if (t_object -> getcindex(DI_FORE, t_index) || t_object -> getpindex(DI_FORE, t_index))
			return false;
		if (!t_own_back)
		{
			if (t_object -> getpindex(DI_BACK, t_index) && !t_object -> getcindex(DI_BACK, t_index))
				return false;
			if (t_object -> getcindex(DI_BACK, t_index))
				t_own_back = true;
		}
	}
	if (!t_own_back)
		return false;

	OXTColor t_back, t_fore;
	OXTPatternRef t_pattern = nil;
	int2 t_x, t_y;
	if (!p_item -> getforecolor(DI_BACK, False, False, t_back, t_pattern, t_x, t_y, p_dc -> gettype(), p_item) || t_pattern != nil)
		return false;
	if (!p_item -> getforecolor(DI_FORE, False, False, t_fore, t_pattern, t_x, t_y, p_dc -> gettype(), p_item) || t_pattern != nil)
		return false;

	// Rec. 601 luma, out of 65535
	uint32_t t_back_luma, t_fore_luma;
	t_back_luma = (299 * uint32_t(t_back . red) + 587 * uint32_t(t_back . green) + 114 * uint32_t(t_back . blue)) / 1000;
	t_fore_luma = (299 * uint32_t(t_fore . red) + 587 * uint32_t(t_fore . green) + 114 * uint32_t(t_fore . blue)) / 1000;
	bool t_dark_back = t_back_luma < 32768;
	if (t_dark_back != (t_fore_luma < 32768))
		return false;

	r_ink = t_dark_back ? p_dc -> getwhite() : p_dc -> getblack();
	return true;
}
#endif

#if defined(__EMSCRIPTEN__)
// em-theme.cpp: the colour of a check box's box in the dark appearance
bool OXTEmscriptenThemeGetCheckBoxColor(bool p_pressed, OXTColor& r_color);
#endif

void OXTButton::drawcheck(OXTDC *dc, OXTRectangle &srect, Boolean white)
{
	OXTRectangle trect;
	trect.x = srect.x + leftmargin - 2;
	trect.y = srect.y + ((srect.height - CHECK_SIZE) >> 1) + 1;
	trect.width = trect.height = CHECK_SIZE;
	uint2 index;
#if defined(__EMSCRIPTEN__)
	// True when the check box's box is filled white (or grey), its own
	// colours having none, in the light appearance (LF_WIN95, below)
	bool t_white_box = false;
#endif
	if (!(flags & F_AUTO_ARM) && OXTThemeGetCurrent() &&
	        OXTThemeGetCurrent()->iswidgetsupported(WTHEME_TYPE_CHECKBOX))
	{
        if (IsNativeGTK())
        {
            int32_t t_size, t_spacing;
            t_size = OXTThemeGetCurrent() -> getmetric(WTHEME_METRIC_CHECKBUTTON_INDICATORSIZE);
            t_spacing = OXTThemeGetCurrent() -> getmetric(WTHEME_METRIC_CHECKBUTTON_INDICATORSPACING);
            trect . x = srect . x + leftmargin - t_spacing;
            trect . y = srect . y;
            trect . width = t_size + 2*t_spacing;
            trect . height = srect . height;
        }
        
		OXTWidgetInfo widgetinfo;
		widgetinfo.type = WTHEME_TYPE_CHECKBOX;
		getwidgetthemeinfo(widgetinfo);
		OXTThemeGetCurrent()->drawwidget(dc, widgetinfo, IsMacLFAM()?rect:trect);
		return;
	}
	switch (OXTThemeGetLook())
	{
	case LF_MAC:
		if (!(flags & F_AUTO_ARM))
		{
			trect.width--;
			trect.height--;
			trect = OXTU_reduce_rect(trect, 1);
			if (flags & F_DISABLED)
			{
				dc->setfillstyle(FillSolid, nil, 0, 0);
				dc->setforeground(dc->getgray());
				dc->setfillstyle(FillSolid, nil, 0, 0);
				dc->drawrect(trect);
				break;
			}
			if (state & CS_MFOCUSED && !(state & CS_SELECTED)
			        && OXTU_point_in_rect(rect, mx, my))
			{
				dc->setforeground(maccolors[MAC_SHADOW]);
				dc->setfillstyle(FillSolid, nil, 0, 0);
				dc->fillrect(trect);
				draw3d(dc, trect, ETCH_SUNKEN, 1);
			}
			else
			{
				setforeground(dc, DI_BACK, False);
				dc->fillrect(trect);
				draw3d(dc, trect, ETCH_RAISED, 1);
			}
			if (state & CS_HILITED)
			{
				OXTPoint p[6];
				p[0].x = trect.x + 1;
				p[1].x = p[4].x = trect.x + 4;
				p[2].x = trect.x + 11;
				p[3].x = trect.x + 10;
				p[5].x = trect.x + 2;
				p[0].y = p[5].y = trect.y + 4;
				p[1].y = trect.y + 7;
				p[2].y = p[3].y = trect.y;
				p[4].y = trect.y + 6;
				dc->setforeground(dc->getblack());
				dc->setfillstyle(FillSolid, nil, 0, 0);
				dc->drawlines(p, 6);
				p[0].x = trect.x + 2;
				p[1].x = p[0].x + 2;
				p[2].x = p[0].x + 3;
				p[3].x = p[0].x + 10;
				p[0].y = trect.y + 6;
				p[1].y = p[2].y = p[0].y + 2;
				p[3].y = trect.y + 1;
				setforeground(dc, DI_SHADOW, False);
				dc->drawlines(p, 4);
				p[0] = p[1];
				p[1] = p[3];
				p[1].x--;
				dc->setforeground(maccolors[MAC_SHADOW]);
				dc->setfillstyle(FillSolid, nil, 0, 0);
				dc->drawlines(p, 2);
			}
			trect = OXTU_reduce_rect(trect, -1);
			dc->setforeground(dc->getblack());
			dc->setfillstyle(FillSolid, nil, 0, 0);
			dc->drawrect(trect);
			break;
		}
		// fall through
	case LF_WIN95:
		if (flags & F_AUTO_ARM)
			trect = OXTU_reduce_rect(trect, 2);
		else
		{
			draw3d(dc, trect, ETCH_SUNKEN, DEFAULT_BORDER);
			trect = OXTU_reduce_rect(trect, 2);
			if (getcindex(DI_BACK, index) || getpindex(DI_BACK, index))
				setforeground(dc, DI_BACK, False);
			else
			{
				bool t_pressed;
				t_pressed = state & CS_MFOCUSED && !(state & CS_SELECTED)
				            && OXTU_point_in_rect(rect, mx, my);
#if defined(__EMSCRIPTEN__)
				// OXT-Beyond: on the web, in the dark appearance, the box is
				// dark (em-theme.cpp), so an unticked box no longer looks
				// ticked, and its tick is white (below). In the light
				// appearance it is white, as before
				OXTColor t_box_color;
				if (OXTEmscriptenThemeGetCheckBoxColor(t_pressed, t_box_color))
					dc->setforeground(t_box_color);
				else
#endif
				{
#if defined(__EMSCRIPTEN__)
					t_white_box = true;
#endif
					if (t_pressed)
						dc->setforeground(dc->getgray());
					else
						dc->setforeground(dc->getwhite());
				}
				dc->setfillstyle(FillSolid, nil, 0, 0);
			}
			if (!(flags & F_DISABLED))
				dc->fillrect(trect);
		}
		if (state & CS_HILITED)
		{
			// MM-2013-12-16: [[ Bug 11558 ]] Convert checkmark drawing to use polygons rather than lines.
			OXTPoint p[6];
			p[0].x = p[5].x = trect.x + 1;
			p[1].x = p[4].x = p[0].x + 2;
			p[2].x = p[3].x = p[1].x + 5;
			p[0].y = trect.y + 3;
			p[1].y = p[0].y + 2;
			p[2].y = p[1].y - 5;
			p[3].y = p[2].y + 3;
			p[4].y = p[1].y + 3;
			p[5].y = p[0].y + 3;
#if defined(_MACOSX) /* OXT-TOM: macOS */

#else /* OXT-TOM: Windows */

			//-- tperry 21st January 2026: Make checkmark dark mode aware
#endif /* OXT-TOM */
			OXTColor t_hilite, t_hilite_ink;
			if (state & CS_ARMED && getmenuhilite(t_hilite, t_hilite_ink))
				dc->setforeground(t_hilite_ink);
			else if (white && state & CS_ARMED)
				dc->setforeground(dc->getwhite());
#if defined(_MACOSX) /* OXT-TOM: macOS */
			else
				dc->setforeground(dc->getblack());
#else /* OXT-TOM: Windows */
			else
			{
				OXTSystemAppearance t_appearance;
				OXTscreen->getsystemappearance(t_appearance);
#if defined(TARGET_PLATFORM_LINUX)
				// OXT-Beyond: a menu item's tick, on Linux by the theme's
				// menu (OXTButtonMenuItemIsOnDarkTheme); a check box's stays
				// black on its white box. The theme alone decides, not the
				// systemAppearance, which can say "dark" on a light GTK
				// theme when a script follows the desktop's setting (the
				// useDesktopAppearance)
				t_appearance = OXTButtonMenuItemIsOnDarkTheme(this, dc) ? kOXTSystemAppearanceDark : kOXTSystemAppearanceLight;
#elif defined(__EMSCRIPTEN__)
				// OXT-Beyond: a tick in a white box is always black. Until
				// 0.2.7-rc.6.11 the box was white in the dark appearance too
				// (a page that follows a dark browser: em-dc.cpp), and its
				// tick white on white (the web IDE's Property Inspector
				// showed every check box unticked); since rc.6.12 the box is
				// dark there (above), so this keeps a white box's tick black
				// whatever the appearance. A tick in the dark box, a menu
				// item's tick and one in a box of a colour of its own are
				// white in the dark appearance
				if (t_white_box)
					t_appearance = kOXTSystemAppearanceLight;
#endif
				if (t_appearance == kOXTSystemAppearanceDark)
					dc->setforeground(dc->getwhite());
				else
					dc->setforeground(dc->getblack());
			}
#endif /* OXT-TOM */
			dc->setfillstyle(FillSolid, nil, 0, 0);
			dc->fillpolygon(p, 6);
		}
		break;
	case LF_MOTIF:
		trect.x += 2;
		trect.y--;
		if (flags & F_3D)
			draw3d(dc, trect, state & CS_HILITED ? ETCH_SUNKEN : ETCH_RAISED,
			       DEFAULT_BORDER);
		else
			drawborder(dc, trect, DEFAULT_BORDER);
		trect = OXTU_reduce_rect(trect, 2);
		setforeground(dc, DI_BACK, (state & CS_HILITED) != 0);
		dc->fillrect(trect);
		break;
	}
}

void OXTButton::drawradio(OXTDC *dc, OXTRectangle &srect, Boolean white)
{
	OXTPoint p[12];
	OXTRectangle trect;

	int2 lx = srect.x + leftmargin - 1;
	int2 cy = srect.y + (srect.height >> 1);
	int2 ty = cy - (CHECK_SIZE >> 1);
	uint2 index;
	if (!(flags & F_AUTO_ARM) && OXTThemeGetCurrent() &&
	        OXTThemeGetCurrent()->iswidgetsupported(WTHEME_TYPE_RADIOBUTTON))
	{
		if (!IsNativeGTK())
		{
			trect.x = srect.x + leftmargin - 2;
			trect.y = srect.y + ((srect.height - CHECK_SIZE) >> 1) + 1;
			trect.width = trect.height = CHECK_SIZE;
		}
		else
		{
			int32_t t_size, t_spacing;
			t_size = OXTThemeGetCurrent() -> getmetric(WTHEME_METRIC_RADIOBUTTON_INDICATORSIZE);
			t_spacing = OXTThemeGetCurrent() -> getmetric(WTHEME_METRIC_RADIOBUTTON_INDICATORSPACING);
			trect . x = srect . x + leftmargin - t_spacing;
			trect . y = srect . y;
			trect . width = t_size + 2*t_spacing;
			trect . height = srect . height;
		}

		OXTWidgetInfo widgetinfo;
		widgetinfo.type = WTHEME_TYPE_RADIOBUTTON;
		getwidgetthemeinfo(widgetinfo);
		OXTThemeGetCurrent()->drawwidget(dc, widgetinfo, IsMacLFAM()?rect:trect);
		return;
	}
	switch (OXTThemeGetLook())
	{
	case LF_MAC:
		if (!(flags & F_AUTO_ARM))
		{
			if (flags & F_DISABLED)
			{
				dc->setforeground(dc->getgray());
				dc->setfillstyle(FillSolid, nil, 0, 0);
			}
			else
			{
				lx += 5;
				if (state & CS_MFOCUSED && !(state & CS_SELECTED)
				        && OXTU_point_in_rect(rect, mx, my))
					if (state & CS_HILITED)
						macrbhilitetrack->drawcentered(dc, lx, cy, False);
					else
						macrbtrack->drawcentered(dc, lx, cy, False);
				else
					if (state & CS_HILITED)
						macrbhilite->drawcentered(dc, lx, cy, False);
					else
						macrb->drawcentered(dc, lx, cy, False);
				break;
			}
		}
		// fall through
	case LF_WIN95:
		if (!(flags & F_AUTO_ARM))
		{
			p[0].x = p[1].x = p[4].x = p[5].x = lx + 1;
			p[2].x = p[3].x = lx;
			p[6].x = lx + 2;
			p[7].x = lx + 3;
			p[8].x = lx + 4;
			p[9].x = lx + 7;
			p[10].x = lx + 8;
			p[11].x = lx + 9;

			p[0].y = ty + 9;
			p[1].y = ty + 8;
			p[2].y = ty + 7;
			p[3].y = ty + 4;
			p[4].y = ty + 3;
			p[5].y = ty + 2;
			p[6].y = p[7].y = p[10].y = p[11].y = ty + 1;
			p[8].y = p[9].y = ty;
			if (!IsMacEmulatedLF() || !(flags & F_DISABLED))
				setforeground(dc, DI_BOTTOM, False);
			dc->drawlines(p, 12);
			p[0].x = lx + 2;
			p[1].x = lx + 3;
			p[2].x = lx + 4;
			p[3].x = lx + 7;
			p[4].x = lx + 8;
			p[5].x = lx + 9;
			p[6].x = p[7].x = p[10].x = p[11].x = lx + 10;
			p[8].x = p[9].x = lx + 11;
			p[0].y = p[1].y = p[4].y = p[5].y = ty + 10;
			p[2].y = p[3].y = ty + 11;
			p[6].y = ty + 9;
			p[7].y = ty + 8;
			p[8].y = ty + 7;
			p[9].y = ty + 4;
			p[10].y = ty + 3;
			p[11].y = ty + 2;
			if (!IsMacEmulatedLF() || !(flags & F_DISABLED))
				setforeground(dc, DI_TOP, False);
			dc->drawlines(p, 12);
			if (IsMacEmulatedLF() && flags & F_DISABLED)
				break;
			p[0].x = p[3].x = p[4].x = lx + 2;
			p[1].x = p[2].x = lx + 1;
			p[5].x = lx + 3;
			p[6].x = lx + 4;
			p[7].x = lx + 7;
			p[8].x = lx + 8;
			p[9].x = lx + 9;
			p[0].y = ty + 8;
			p[1].y = ty + 7;
			p[2].y = ty + 4;

			p[3].y = ty + 3;
			p[4].y = p[5].y = p[8].y = p[9].y = ty + 2;
			p[6].y = p[7].y = ty + 1;
			dc->setforeground(dc->getblack());
			dc->setfillstyle(FillSolid, nil, 0, 0);
			dc->drawlines(p, 10);
			p[0].x = p[1].x = lx + 2;
			p[2].x = p[7].x = lx + 4;
			p[3].x = p[6].x = lx + 7;
			p[4].x = p[5].x = lx + 9;
			p[0].y = p[5].y = ty + 7;
			p[1].y = p[4].y = ty + 4;
			p[2].y = p[3].y = ty + 2;
			p[6].y = p[7].y = ty + 9;
			p[8] = p[0];

			if (getcindex(DI_BACK, index) || getpindex(DI_BACK, index))
				setforeground(dc, DI_BACK, False);
			else
			{
				if (state & CS_MFOCUSED && !(state & CS_SELECTED)

				        && OXTU_point_in_rect(rect, mx, my))
					dc->setforeground(dc->getgray());
				else
					dc->setforeground(dc->getwhite());
				dc->setfillstyle(FillSolid, nil, 0, 0);
			}
			if (!(flags & F_DISABLED))
			{
				dc->fillpolygon(p, 9);
				dc->drawlines(p, 9);
			}
		}

		if (state & CS_HILITED)
		{
			if (getcindex(DI_HILITE, index) || getpindex(DI_HILITE, index))
				setforeground(dc, DI_HILITE, False);
			else
				if (flags & F_DISABLED)
					setforeground(dc, DI_BOTTOM, False);
				else
				{
					OXTColor t_hilite, t_hilite_ink;
					if (state & CS_ARMED && getmenuhilite(t_hilite, t_hilite_ink))
						dc->setforeground(t_hilite_ink);
					else if (white && state & CS_ARMED)
						dc->setforeground(dc->getwhite());
#if defined(TARGET_PLATFORM_LINUX)
					// OXT-Beyond: a menu item's dot, which has no circle
					// behind it, white on a dark theme's menu, as the tick
					// in drawcheck (OXTButtonMenuItemIsOnDarkTheme)
					else if (OXTButtonMenuItemIsOnDarkTheme(this, dc))
						dc->setforeground(dc->getwhite());
#endif
					else
						dc->setforeground(dc->getblack());
					dc->setfillstyle(FillSolid, nil, 0, 0);
				}
			trect.x = lx + 4;
			trect.y = ty + 5;
			trect.width = 4;
			trect.height = 2;
			dc->fillrect(trect);
			trect.x = lx + 5;
			trect.y = ty + 4;
			trect.width = 2;
			trect.height = 4;
			dc->fillrect(trect);
		}
		break;
	case LF_MOTIF:
		// IM-2013-09-09: [[ RefactorGraphics ]] draw with polygons to improve scaled appearance
		p[0].x = ++lx;
		p[0].y = --cy;
		p[1].x = lx + (CHECK_SIZE >> 1);
		p[1].y = ty;
		p[2].x = lx + CHECK_SIZE - 1;
		p[2].y = cy;
		p[3].x = lx + (CHECK_SIZE >> 1);
		p[3].y = cy + (CHECK_SIZE >> 1);
		//p[4].x = lx + 1;
		//p[4].y = cy + 1;
		setforeground(dc, DI_BACK, (state & CS_HILITED) != 0);
		//dc->fillpolygon(p, 5);
		dc->fillpolygon(p, 4);

		OXTPoint t_top_points[6];
		t_top_points[0] = p[0];
		t_top_points[1] = p[1];
		t_top_points[2] = p[2];
		t_top_points[3] = p[2];
		t_top_points[3].x -= 3;
		t_top_points[4] = p[1];
		t_top_points[4].y += 3;
		t_top_points[5] = p[0];
		t_top_points[5].x += 3;

		OXTPoint t_bottom_points[6];
		t_bottom_points[0] = p[2];
		t_bottom_points[1] = p[3];
		t_bottom_points[2] = p[0];
		t_bottom_points[3] = p[0];
		t_bottom_points[3].x += 3;
		t_bottom_points[4] = p[3];
		t_bottom_points[4].y -= 3;
		t_bottom_points[5] = p[2];
		t_bottom_points[5].x -= 3;
		if (flags & F_3D)
		{
			setforeground(dc, DI_TOP, (state & CS_HILITED) != 0);
			dc->fillpolygon(t_top_points, 6);
			setforeground(dc, DI_BOTTOM, (state & CS_HILITED) != 0);
			dc->fillpolygon(t_bottom_points, 6);
		}
		else
		{
			setforeground(dc, DI_BORDER, False);
			dc->fillpolygon(t_top_points, 6);
			dc->fillpolygon(t_bottom_points, 6);
		}
		break;
	}
}

void OXTButton::drawpulldown(OXTDC *dc, OXTRectangle &srect)
{
#if defined(TARGET_PLATFORM_LINUX)
	if (OXTThemeGetCurrent() && OXTThemeGetCurrent()->getthemeid() == LF_NATIVEGTK &&
	        state & CS_ARMED && !(flags & F_SHOW_BORDER))
	{
		// FG-2014-07-30: [[ Bugfix 9405 ]]
		// Clear the previously drawn highlight before drawing GTK highlight
		setforeground(dc, DI_BACK, False, False);
		dc->fillrect(srect);

		if (!fillmenuhilite(dc, srect))
		{
			OXTWidgetInfo winfo;
			winfo.type = WTHEME_TYPE_MENUITEMHIGHLIGHT;
			getwidgetthemeinfo(winfo);
			OXTThemeGetCurrent()->drawwidget(dc, winfo, srect);
		}
	}
	else
#endif
		if (borderwidth)
		{
			if (OXTThemeGetCurrent() && OXTThemeGetCurrent()->iswidgetsupported(WTHEME_TYPE_PULLDOWN))
			{
				OXTWidgetInfo widgetinfo;
				widgetinfo.type = WTHEME_TYPE_PULLDOWN;
				getwidgetthemeinfo(widgetinfo);
#ifdef _MACOSX
				uint2 i;
				if (!getcindex(DI_BACK, i) && !getpindex(DI_BACK, i))
					OXTThemeGetCurrent()->drawwidget(dc, widgetinfo, srect);
				else
					draw3d(dc, srect, ETCH_RAISED, borderwidth);
#else
				OXTThemeGetCurrent()->drawwidget(dc, widgetinfo, srect);
#endif

			}
			else
				draw3d(dc, srect, ETCH_RAISED, borderwidth);
		}
}

// MH-2007-03-16: [[ Bug 3598 ]] Added r_content_rect parameter to return the content rect of the option button.
void OXTButton::drawoption(OXTDC *dc, OXTRectangle &srect, OXTRectangle& r_content_rect)
{
	OXTRectangle trect;
	r_content_rect = rect;
	if (OXTThemeGetCurrent() && OXTThemeGetCurrent()->iswidgetsupported(WTHEME_TYPE_OPTIONBUTTON))
	{
		OXTWidgetInfo widgetinfo;
		widgetinfo.type = WTHEME_TYPE_OPTIONBUTTON;
		getwidgetthemeinfo(widgetinfo);
		
		r_content_rect . width -= OXTThemeGetCurrent() -> getmetric(WTHEME_METRIC_OPTIONBUTTONARROWSIZE);
		OXTThemeGetCurrent()->drawwidget(dc, widgetinfo, rect);
		return;
	}
	switch (OXTThemeGetLook())
	{
	case LF_MOTIF:
		optionrect.y = srect.y + ((srect.height - optionrect.height) >> 1);
		optionrect.x = srect.x + srect.width - optionrect.width
		               - (optionrect.width >> 1) - (borderwidth - DEFAULT_BORDER);
		if (flags & F_3D)
		{

			draw3d(dc, optionrect, ETCH_RAISED, DEFAULT_BORDER);
			draw3d(dc, srect, ETCH_RAISED, borderwidth);
		}
		else
		{
			drawborder(dc, optionrect, DEFAULT_BORDER);
			drawborder(dc, srect, borderwidth);
		}
		r_content_rect . width -= (25 + borderwidth);
		break;
	case LF_MAC:
		trect = OXTU_reduce_rect(srect, 1);
		trect.width -= trect.height;
		if (!(flags & F_DISABLED))
			draw3d(dc, trect, state & CS_SUBMENU ? ETCH_SUNKEN : ETCH_RAISED, 1);
		drawmacborder(dc, srect);
		trect.x += trect.width;
		trect = OXTU_reduce_rect(trect, 1);
		trect.width = trect.height;
		drawmacpopup(dc, trect);
		
		r_content_rect . width -= rect . height;
		break;
	case LF_WIN95:
		drawcombo(dc, srect);
		
		// MW-2008-02-27: [[ Bug 5854 ]] Adjust for border appropriately to stop text
		//   overlapping left hand side.
		r_content_rect . width -= rect . height + 4;
		r_content_rect . x += 4;
		break;
	}
}

void OXTButton::drawcascade(OXTDC *dc, OXTRectangle &srect)
{
	OXTPoint arrow[3];
	switch (OXTThemeGetLook())
	{
	case LF_MOTIF:
		{
			arrow[0].x = srect.x + srect.width - (srect.height >> 2) - 1;
			arrow[1].x = arrow[2].x = arrow[0].x - (srect.height >> 1) + 3;
			arrow[0].y = srect.y + (srect.height >> 1);
			arrow[1].y = arrow[0].y - (srect.height >> 2) + 2;
			arrow[2].y = arrow[0].y + (srect.height >> 2) - 2;
			Boolean hilite = state & CS_ARMED || state & CS_KFOCUSED;
			if (hilite)
			{
				setforeground(dc, DI_HILITE, False);
				dc->fillpolygon(arrow, 3);
			}
			uint1 i;
			for (i = 0 ; i < borderwidth ; i++)
			{
				setforeground(dc, DI_TOP, hilite);
				dc->drawlines(arrow, 3);
				setforeground(dc, DI_BOTTOM, hilite);
				dc->drawline(arrow[0].x, arrow[0].y, arrow[2].x, arrow[2].y);
				arrow[0].x++;
				arrow[1].y--;
				arrow[1].x--;
				arrow[2].y++;
				arrow[2].x--;
			}
		}
		break;
	default:
		arrow[0].x = srect.x + srect.width - 9;
		arrow[1].x = arrow[2].x = arrow[0].x - 4;
		arrow[0].y = srect.y + (srect.height >> 1);
		arrow[1].y = arrow[0].y + 4;
#if defined(_MACOSX) /* OXT-TOM: macOS */
		arrow[2].y = arrow[0].y - 4;
#else /* OXT-TOM: Windows */
		arrow[2].y = arrow[0].y - 4;
		
		//-- tperry 21st January 2026: Make cascade arrow dark mode aware
		OXTSystemAppearance t_appearance;
		OXTscreen->getsystemappearance(t_appearance);
#if defined(TARGET_PLATFORM_LINUX)
		// OXT-Beyond: a submenu's arrow, on Linux by the theme's menu alone,
		// as the tick in drawcheck (OXTButtonMenuItemIsOnDarkTheme)
		t_appearance = OXTButtonMenuItemIsOnDarkTheme(this, dc) ? kOXTSystemAppearanceDark : kOXTSystemAppearanceLight;
#endif
		if (t_appearance == kOXTSystemAppearanceDark)
			dc->setforeground(dc->getwhite());
		else
			dc->setforeground(dc->getblack());
		setmenuhiliteink(dc);
		
#endif /* OXT-TOM */
		dc->fillpolygon(arrow, 3);
		break;
	}
	if (flags & F_SHOW_BORDER && !IsMacLFAM())
		draw3d(dc, srect, ETCH_RAISED, borderwidth);
}

void OXTButton::drawcombo(OXTDC *dc, OXTRectangle &srect)
{
	OXTRectangle trect = srect;
	if (OXTThemeGetCurrent() && OXTThemeGetCurrent()->iswidgetsupported(WTHEME_TYPE_COMBO))
	{
		//draw frame around combobobox
		OXTWidgetInfo winfo;
		winfo.type = WTHEME_TYPE_COMBO;
		getwidgetthemeinfo(winfo);
		winfo.data = this;
		winfo.datatype = WTHEME_DATA_OXTOBJECT;
		// OXT-Beyond: the inside of the field's frame, as OXTField::draw has it
		if (entry != NULL && entry->getflag(F_OPAQUE) && IsNativeGTK() &&
		    OXTThemeGetCurrent()->iswidgetsupported(WTHEME_TYPE_TEXTFIELD_FILL))
		{
			OXTRectangle t_entry_rect;
			winfo.part = WTHEME_PART_COMBOTEXT;
			OXTThemeGetCurrent()->getwidgetrect(winfo, WTHEME_METRIC_PARTSIZE, srect, t_entry_rect);
			winfo.type = WTHEME_TYPE_TEXTFIELD_FILL;
			entry->setfillforeground(dc);
			OXTThemeGetCurrent()->drawwidget(dc, winfo, t_entry_rect);
			winfo.type = WTHEME_TYPE_COMBO;
			winfo.part = WTHEME_PART_UNDEFINED;
		}
		OXTThemeGetCurrent()->drawwidget(dc, winfo, srect);
		return;
	}
	switch (OXTThemeGetLook())
	{
	case LF_MOTIF:
		trect.x += trect.width - trect.height;
		trect.width = trect.height;
		setforeground(dc, DI_BACK, False);
		dc->fillrect(trect);
		drawarrow(dc, srect.x + srect.width - srect.height + borderwidth,
		          srect.y + borderwidth * 2 + 1,srect.height - borderwidth * 2 - 6,
		          AD_DOWN, True, (state & CS_HILITED) != 0);
		draw3d(dc, srect, ETCH_SUNKEN, borderwidth);
		break;
	case LF_MAC:
		{
			trect.width -= trect.height + 2;
			drawborder(dc, trect, 1);
			trect.x = srect.x + srect.width - srect.height;
			trect.width = trect.height;
			setforeground(dc, DI_BACK, (state & CS_SUBMENU) != 0, False);
			dc->fillrect(trect);
			drawmacborder(dc, trect);
			trect = OXTU_reduce_rect(trect, 2);
			drawmacpopup(dc, trect);
		}
		break;
	case LF_WIN95:
		drawarrow(dc, srect.x + srect.width - srect.height + borderwidth,
		          srect.y + borderwidth, srect.height - borderwidth * 2,
		          AD_DOWN, True, (state & CS_HILITED) != 0);
		draw3d(dc, srect, ETCH_SUNKEN, borderwidth);
		break;
	}
}

/* OXT-Beyond: the colour of its own that a menu is hilited in. A theme draws
 * the menus on Windows and on Linux (GTK): the name of a menu in the menu bar
 * that the pointer is on or whose menu is open, and the item that the pointer
 * or the keyboard has come to, have the system's hilite behind them, and no
 * hiliteColor changed that. A menu bar can be given another: the hiliteColor
 * of the group that is its window's menu bar (the stack's menubar), or of one
 * menu's button in it, is for that menu's name, for its items and for those of
 * its submenus. A pop-up menu's is its button's own. Each says with its
 * menuUsesHiliteColor that it is meant so: a hiliteColor that did nothing
 * there before does nothing still. Only those: a card, a
 * stack or any other group has its hiliteColor for the lists and the texts in
 * it, and their menus stay as they were.
 *
 * The words on it are black or white, whichever can be read there (Rec. 601
 * luma, as OXTButtonMenuItemTextInkOnOwnColour). False for every other menu,
 * which is drawn as it was. Only the drawing changes. */
bool OXTButton::getmenuhilite(OXTColor &r_hilite, OXTColor &r_ink)
{
	// From an item to the button whose menu it is in: a menu is a stack that
	// belongs to that button, and a submenu's is an item itself (makemenu)
	OXTObject *t_menu = this;
	while (static_cast<OXTButton *>(t_menu) -> menucontrol != MENUCONTROL_NONE)
	{
		OXTStack *t_panel = t_menu -> getstack();
		t_menu = t_panel != nil ? t_panel -> getparent() : nil;
		if (t_menu == nil || t_menu -> gettype() != CT_BUTTON)
			return false;
	}

	// (a menu bar can hold a line or a picture as well)
	OXTButton *t_button = static_cast<OXTButton *>(t_menu);
	if (getstyleint(t_button -> flags) != F_MENU)
		return false;

	OXTObject *t_bar = t_menu -> getparent();
	if (t_bar == nil || t_bar -> gettype() != CT_GROUP || !t_menu -> getstack() -> hasmenubar() ||
	    !t_bar -> hasname(t_menu -> getstack() -> getmenubar()))
	{
		if (t_button -> menumode != WM_POPUP)
			return false;
		t_bar = nil;
	}

	// Only of one whose menuUsesHiliteColor is true
	uint2 t_index;
	OXTObject *t_from = t_menu;
	if (!t_from -> menuuseshilitecolor() || !t_from -> getcindex(DI_HILITE, t_index))
		t_from = t_bar;
	if (t_from == nil || !t_from -> menuuseshilitecolor() || !t_from -> getcindex(DI_HILITE, t_index))
		return false;

	OXTPatternRef t_pattern = nil;
	int2 t_x, t_y;
	if (!t_from -> getforecolor(DI_HILITE, False, False, r_hilite, t_pattern, t_x, t_y, CONTEXT_TYPE_SCREEN, t_from))
		return false;

	// Rec. 601 luma, out of 65535
	uint32_t t_luma;
	t_luma = (299 * uint32_t(r_hilite . red) + 587 * uint32_t(r_hilite . green) + 114 * uint32_t(r_hilite . blue)) / 1000;
	r_ink = t_luma < 32768 ? OXTscreen -> getwhite() : OXTscreen -> getblack();
	return true;
}

// Fills p_rect with that colour. False, with nothing drawn, without one
bool OXTButton::fillmenuhilite(OXTDC *dc, const OXTRectangle &p_rect)
{
	OXTColor t_hilite, t_ink;
	if (!getmenuhilite(t_hilite, t_ink))
		return false;
	dc -> setforeground(t_hilite);
	dc -> setfillstyle(FillSolid, nil, 0, 0);
	dc -> fillrect(p_rect);
	return true;
}

// The colour of the words of a menu that is hilited so, and of its marks
void OXTButton::setmenuhiliteink(OXTDC *dc)
{
	if (!(state & CS_ARMED) && !(menucontrol == MENUCONTROL_NONE && ishovering))
		return;
	OXTColor t_hilite, t_ink;
	if (!getmenuhilite(t_hilite, t_ink))
		return;
	dc -> setforeground(t_ink);
	dc -> setfillstyle(FillSolid, nil, 0, 0);
}

/* OXT-Beyond: the words of a menu item that is hilited (armed, by the mouse
 * or the keyboard: both give it the keyboard focus) on Linux, where the
 * engine draws a GTK theme's menus: the item is filled with the theme's
 * hilite, GTK's selection colour (draw, WTHEME_TYPE_MENUITEMHIGHLIGHT, for
 * an item with no background of its own), and its words are
 * DI_PSEUDO_BUTTON_TEXT_SEL, which inherits as a background colour does:
 * the first background colour from the item up, else the theme's hilited
 * words. So a window's colour of its own reached the hilited item's words,
 * and until 0.2.7-rc.6.17 a dark one drew them dark on the selection blue
 * (48,52,58 on Adwaita's 74,144,217 and Adwaita-dark's 33,93,156, where
 * the theme draws white: rc.6.16's screenshot review). When the colour
 * the words would take and the theme's hilited words are not both dark or
 * both light (Rec. 601 luma, as OXTButtonMenuItemTextInkOnOwnColour), the
 * words are the theme's. Nothing changes for a colour that is (a light
 * window's 236,236,236 on that blue, as before), for a pattern, for an
 * item with a background of its own (not on the theme's hilite), for one
 * that is not hilited, nor off Linux's GTK theme. Only the drawing
 * changes. */
bool OXTButton::getmenuitemarmedink(OXTDC *dc, OXTColor &r_ink)
{
#if defined(TARGET_PLATFORM_LINUX)
	if (menucontrol != MENUCONTROL_ITEM)
		return false;
	if (OXTThemeGetCurrent() == NULL || OXTThemeGetCurrent() -> getthemeid() != LF_NATIVEGTK)
		return false;
	if (!(state & CS_ARMED) || (flags & F_SHOW_BORDER))
		return false;
	uint2 t_index;
	if (getcindex(DI_BACK, t_index) || getpindex(DI_BACK, t_index))
		return false;

	// The words it would take, as draw sets them
	OXTColor t_words;
	OXTPatternRef t_pattern = nil;
	int2 t_x, t_y;
	if (!getforecolor(DI_PSEUDO_BUTTON_TEXT_SEL, False, True, t_words, t_pattern, t_x, t_y, dc -> gettype(), this) ||
	    t_pattern != nil)
		return false;

	// The theme's hilited words, as getforecolor reaches them when nothing
	// on the way has a background colour of its own
	OXTColor t_theme;
	OXTPlatformControlType t_type;
	OXTPlatformControlPart t_part;
	OXTPlatformControlState t_state;
	OXTPlatformThemeProperty t_prop;
	OXTPlatformThemePropertyType t_prop_type;
	if (!getthemeselectorsforprop(P_FORE_COLOR, t_type, t_part, t_state, t_prop, t_prop_type) ||
	    !OXTPlatformGetControlThemePropColor(t_type, t_part, OXTPlatformControlState(t_state | kOXTPlatformControlStateSelected), t_prop, t_theme))
		return false;

	// Rec. 601 luma, out of 65535
	uint32_t t_words_luma, t_theme_luma;
	t_words_luma = (299 * uint32_t(t_words . red) + 587 * uint32_t(t_words . green) + 114 * uint32_t(t_words . blue)) / 1000;
	t_theme_luma = (299 * uint32_t(t_theme . red) + 587 * uint32_t(t_theme . green) + 114 * uint32_t(t_theme . blue)) / 1000;
	if ((t_words_luma < 32768) == (t_theme_luma < 32768))
		return false;

	r_ink = t_theme;
	return true;
#else
	return false;
#endif
}

// The tabs of a tab panel, and the one that is being drawn
struct OXTButtonTabs
{
	// What they are measured by: the height of their words, the height of a tab, how far down its
	// pane begins, and a theme's margins
	uint2 height;
	uint2 button_height;
	uint2 pane_y_offset;
	int2 overlap;
	int2 rightmargin;
	int2 leftmargin;
	// How many there are, and which of them the mouse is down on (MAXUINT2 for none)
	uindex_t count;
	uint2 pressed;
	OXTWidgetInfo winfo;
	// The one that is being drawn: where it begins, and how wide it is
	int2 x;
	uint2 width;
	// Its words: where they begin (less than 0 where the tab begins left of the window), their
	// baseline, how much lower they are than those of the chosen tab, and whether they are light
	int2 textx;
	int2 y;
	int2 yoffset;
	Boolean reversetext;
	// Where the pane's outline has its gap: in the Mac's look, and in the look of Windows and Motif
	OXTPoint box[6];
	int2 topx;
	uint2 topwidth;
};

void OXTButton::measuretabs(const OXTRectangle& srect, OXTButtonTabs& t)
{
	t.height = OXTRealToInteger<uint2>(ceilf(OXTFontGetAscent(m_font) + OXTFontGetDescent(m_font)));
	t.button_height = t.height + 4;      // Magic number for padding
	t.pane_y_offset = t.button_height;
	t.overlap = t.rightmargin = t.leftmargin = 0;
	int2 tabstartoffset = 2;
	//catch the values here
	if (OXTThemeGetCurrent() && OXTThemeGetCurrent()->iswidgetsupported(WTHEME_TYPE_TAB))
	{
		t.overlap = OXTThemeGetCurrent()->getmetric(WTHEME_METRIC_TABOVERLAP);
		t.rightmargin = OXTThemeGetCurrent()->getmetric(WTHEME_METRIC_TABRIGHTMARGIN);
		t.leftmargin = OXTThemeGetCurrent()->getmetric(WTHEME_METRIC_TABLEFTMARGIN);
		tabstartoffset = OXTThemeGetCurrent()->getmetric(WTHEME_METRIC_TABSTARTOFFSET);
        
        // If the theme uses a fixed tab button height, force the height to it
        uint2 t_fixed_height = OXTThemeGetCurrent()->getmetric(WTHEME_METRIC_TABBUTTON_HEIGHT);
        if (t_fixed_height != 0)
            t.button_height = t_fixed_height;
        
        // If the theme uses tab buttons that overlap the pane, adjust the
        // offset at which the pane is drawn.
        if (OXTThemeGetCurrent()->getthemepropbool(WTHEME_PROP_TABBUTTONSOVERLAPPANE))
            t.pane_y_offset = t.button_height / 2;
	}
	t.x = srect.x + tabstartoffset;
	t.y = OXTRealToInteger<int2>(srect.y + (t.button_height - t.height + 1)/2 + ceilf(OXTFontGetAscent(m_font) + OXTFontGetLeading(m_font)));
	t.yoffset = 0;
	t.pressed = MAXUINT2;
	t.reversetext = False;
	uint2 t_mousetab;
	t_mousetab = getmousetab(t.x);
	if (state & CS_MFOCUSED && tabselectonmouseup())
		t.pressed = t_mousetab == starttab ? starttab : MAXUINT2;
	if (IsMacEmulatedLF())
	{
		t.height -= 2;

		// The box below the tabs has a gap where the chosen one is. Where none is, its two
		// ends lie one on the other
		t.box[0].x = srect.x + srect.width / 2 + 1;
		t.box[5].x = t.box[0].x - 2;
		t.box[0].y = t.box[5].y = srect.y + t.height;
	}

	t.winfo.type = WTHEME_TYPE_TAB;
	getwidgetthemeinfo(t.winfo);

	t.count = OXTArrayGetCount(*tabs);
	t.topx = 0;
	t.topwidth = 0;
}

void OXTButton::drawtabs(OXTDC *dc, OXTRectangle &srect)
{
	OXTButtonTabs t;
	measuretabs(srect, t);

	bool t_themed;
	t_themed = OXTThemeGetCurrent() && OXTThemeGetCurrent()->iswidgetsupported(WTHEME_TYPE_TABPANE) &&
	           OXTThemeGetCurrent()->iswidgetsupported(WTHEME_TYPE_TAB);
	for (uint2 i = 0 ; i < t.count ; i++)
	{
		Boolean disabled = False;
		OXTStringRef t_tab = gettab(i + 1);
		OXTRange t_range = OXTRangeMake(0, OXTStringGetLength(t_tab));
		if (OXTStringGetCharAtIndex(t_tab, 0) == '(')
		{
			disabled = True;
			t_range.offset++;
			t_range.length--;
		}
        // MM-2014-04-16: [[ Bug 11964 ]] Pass through the transform of the stack to make sure the measurment is correct for scaled text.
		t.width = OXTFontMeasureTextSubstring(m_font, t_tab, t_range, getstack() -> getdevicetransform());

		if (t_themed)
			drawthemedtab(dc, srect, t, i, disabled == True);
		else if (OXTThemeGetLook() == LF_MAC)
			drawmactab(dc, srect, t, i);
		else
			drawplaintab(dc, srect, t, i);

		drawtabtext(dc, t, t_tab, t_range, disabled == True);
		t.x += t.width;
	}

	// (a theme has drawn the pane with the tabs)
	if (t_themed)
		return;

	if (OXTThemeGetLook() == LF_MAC)
		drawmactabpane(dc, srect, t);
	else
		drawplaintabpane(dc, srect, t);
}

// A tab as the theme draws it, and the pane with the first or the chosen one
void OXTButton::drawthemedtab(OXTDC *dc, const OXTRectangle& srect, OXTButtonTabs& t, uint2 i, bool disabled)
{
	t.textx = t.x + t.leftmargin;
	t.width += t.leftmargin + t.rightmargin;
	t.winfo.state = disabled || flags & F_DISABLED? WTHEME_STATE_DISABLED: WTHEME_STATE_CLEAR;
	t.winfo.attributes = WTHEME_ATT_CLEAR;
	if (i == menuhistory)
		t.winfo.attributes |= WTHEME_ATT_TABRIGHTEDGE;
	else if (i + 2 == menuhistory)
		t.winfo.attributes |= WTHEME_ATT_TABLEFTEDGE;


	//some themes require that you draw tab pane first to avoid major hacks
	if ((OXTThemeGetCurrent()->getthemepropbool( WTHEME_PROP_DRAWTABPANEFIRST) && i == 0) ||
	        (i + 1 == menuhistory && !OXTThemeGetCurrent()->getthemepropbool( WTHEME_PROP_DRAWTABPANEFIRST)))
	{
		// MW-2010-04-26: [[ Bug ]] This rect was being computed with an extra pixel width
		//   and height - 'compute_rect' treats corners as *inclusive*.
		OXTRectangle tabpanelrect = OXTU_compute_rect(srect.x, srect.y + t.pane_y_offset,
		                           srect.x + srect.width - 1, srect.y + srect.height - 1);
		OXTWidgetInfo tabpanelwinfo;
		tabpanelwinfo.type = WTHEME_TYPE_TABPANE;
		getwidgetthemeinfo(tabpanelwinfo);
		tabpanelwinfo.state = flags & F_DISABLED? WTHEME_STATE_DISABLED: 0;
		OXTWidgetTabPaneInfo inf = { 0, 0 };
		if (i + 1 == menuhistory)
		{
			//tell tab pane where not to draw border for selected tab
			inf.gap_start = t.x - srect.x;
			inf.gap_length = t.width;
		}
		tabpanelwinfo.datatype = WTHEME_DATA_TABPANE;
		tabpanelwinfo.data = &inf;
		OXTThemeGetCurrent()->drawwidget(dc, tabpanelwinfo,tabpanelrect);
	}
	if (i + 1 == menuhistory)
	{
		t.winfo.state |= WTHEME_STATE_HILITED;
		t.yoffset = 0;
	}
	else
	{
		if (i == t.pressed)
			t.winfo.state |= WTHEME_STATE_PRESSED | WTHEME_STATE_HOVER;
		else if (i == focusedtab && ishovering)
			t.winfo.state |= WTHEME_STATE_HOVER;
		t.yoffset = OXTThemeGetCurrent()->getmetric(WTHEME_METRIC_TABNONSELECTEDOFFSET);

	}
	if (i == 0)
		t.winfo.attributes |= WTHEME_ATT_TABFIRSTSELECTED;
	//

	if (i==0)
        t.winfo.attributes |= WTHEME_ATT_FIRSTTAB;
    // MW-2014-04-25: [[ Bug 6400 ]] A tab can be both first and last :)
    if (i == (t.count - 1))
		t.winfo.attributes |= WTHEME_ATT_LASTTAB;
    
	OXTRectangle tabrect = OXTU_compute_rect(t.x, srect.y + t.yoffset, t.x + t.width, srect.y + t.button_height);
	if (OXTThemeGetCurrent()->getthemeid() != LF_NATIVEGTK || (srect.x + srect.width > t.x + t.width + 5 &&
	        srect.y + srect.height > (srect.y + t.height * 2)))
		OXTThemeGetCurrent()->drawwidget(dc, t.winfo, tabrect);
	t.width -= t.overlap;

#ifdef _MACOSX
    // FG-2014-10-24: [[ Bugfix 11912 ]]
    // On OSX, reverse the text colour for selected tab buttons
    if (i+1 == menuhistory)
        t.reversetext = True;
    else
        t.reversetext = False;
#endif
}

// A tab in the look of the Mac before Mac OS X
void OXTButton::drawmactab(OXTDC *dc, const OXTRectangle& srect, OXTButtonTabs& t, uint2 i)
{
	OXTPoint p[8];
	t.textx = t.x + t.height / 2 + 2;
	//draw black line (the outer most line)
	p[0].x = t.x;
	p[0].y = p[7].y = srect.y + t.height;

	p[1].x = p[0].x + (t.height - 2) / 3;
	p[1].y = p[6].y = srect.y + 3;

	p[2].x = p[1].x + 2;
	p[2].y = p[5].y = p[1].y - 2;

	p[3].x = p[2].x + 2;
	p[3].y = p[4].y = srect.y;
	//p[3] is the straight line on top of the tab/button
	p[4].x = p[3].x + t.width + 2;
	p[5].x = p[4].x + 2;
	p[6].x = p[5].x + 2;
	p[7].x = p[6].x + (t.height - 2) / 3;

	//fill tab with color
	p[0].y += 2;
	p[7].y = p[0].y;
	t.reversetext = False;

	if (i + 1 == menuhistory) //the tab that is on top(current tab)
		setforeground(dc, DI_BACK, False); //fill with background color
	else
		if (i == t.pressed)
		{
			dc->setforeground(maccolors[MAC_SHADOW]);
			dc->setfillstyle(FillSolid, nil, 0, 0);
			t.reversetext = True;
		}
		else
			setforeground(dc, DI_SHADOW, False);
	dc->fillpolygon(p, 8);
	p[0].y -= 2;
	p[7].y = p[0].y;

	//draw Black outline
	dc->setforeground(dc->getblack());
	dc->setfillstyle(FillSolid, nil, 0, 0);
	dc->drawlines(p, 8);

	if (i + 1 == menuhistory)
	{//Set the coord of Black box under the tab.


		//keep the first point and last point of the current tab button
		t.box[0] = p[0];
		t.box[5] = p[7];
	}

	//define gray polygon (inside of black line)
	p[0].x += 1;
	//p[0].y and p[7].y no change
	p[1].x += 1;
	p[6].y = p[1].y;
	p[2].y += 1;
	p[5].y = p[2].y;
	p[3].y += 1;
	p[4].y += 1;
	p[4].x -= 1;
	p[5].x -= 1;
	p[6].x -= 1;
	p[7].x -= 1;
	if (i + 1 != menuhistory)
	{//if not current tab, draw this polygon
		setforeground(dc, DI_BOTTOM, False);
		dc->drawlines(p, 8);
	}
	//draw white plygon (inside of gray line)
	p[0].x += 1; //only draw to p[4] point
	p[1].y += 2; //p[1].x and p[3].x are unchanged
	p[2].x += 1;
	p[2].y += 1;
	p[3].y += 1;
	p[4].y += 1;
	p[4].x += 1;
	setforeground(dc, DI_TOP, False);
	dc->drawlines(p, 5);

	t.width += t.height * 2 / 3 + 9;
}

// A tab in the look of Windows 95 or of Motif
void OXTButton::drawplaintab(OXTDC *dc, const OXTRectangle& srect, OXTButtonTabs& t, uint2 i)
{
	OXTPoint p[4];
	t.width += 12;
	uint2 index;
	if (i + 1 == menuhistory
	        || (!getcindex(DI_SHADOW, index) && !getpindex(DI_SHADOW, index)))
	{
		setforeground(dc, DI_BACK, False); //fill with background color
		// OXT-Beyond: on the web, the theme's face rather than
		// the card's colour, as the tab panel's pane
		// (getwebthemeface)
		OXTColor t_web_face;
		if (getwebthemeface(dc -> gettype(), t_web_face))
		{
			dc -> setforeground(t_web_face);
			dc -> setfillstyle(FillSolid, nil, 0, 0);
		}
	}
	else
		setforeground(dc, DI_SHADOW, False);
	OXTRectangle trect;
	if (i + 1 == menuhistory)
	{
		trect.x = t.x + 1;
		trect.width = t.width + 4;
		trect.y = srect.y + 1;
		trect.height = t.height + 2;
		t.yoffset = 0;
	}


	else
	{
		trect.x = t.x + 3;
		trect.width = t.width - 5;
		trect.y = srect.y + 2;
		trect.height = t.height - 3;
		t.yoffset = 2;
	}
	dc->fillrect(trect);
	setforeground(dc, DI_TOP, False);
	t.textx = t.x + 8; //set the x coord of the button text
	if (i + 1 == menuhistory)
	{
		t.topx = t.x;
		t.topwidth = t.width + 2;
		p[0].x = p[1].x = t.x;
		p[2].x = t.x + 2;
		p[3].x = t.x + t.width;
		p[0].y = srect.y + t.height;

		p[1].y = srect.y + 2;
		p[2].y = p[3].y = srect.y;
		dc->drawlines(p, 4);
		p[0].x = p[1].x = t.x + t.width + 1;
		p[0].y = srect.y + 2;
		p[1].y = srect.y + t.height;
		setforeground(dc, DI_BOTTOM, False);
		dc->drawlines(p, 2);
		p[2].x = ++p[1].x;
		p[2].y = p[1].y;
		p[0].y--;
		p[1].y = p[0].y + 1;
		dc->setforeground(dc->getblack());
		dc->setfillstyle(FillSolid, nil, 0, 0);
		dc->drawlines(p, 3);
	}

	else
	{
		p[0].x = p[1].x = t.x + 2;
		p[2].x = t.x + 4;
		p[3].x = t.x + t.width - 1;
		p[0].y = srect.y + t.height - 1;
		p[1].y = srect.y + 4;
		p[2].y = p[3].y = srect.y + 2;
		if (i == menuhistory)
		{
			p[1].x++;
			p[1].y--;
			dc->drawlines(&p[1], 3);
		}
		else
			dc->drawlines(p, 4);
		if (i + 2 != menuhistory)
		{
			p[0].x = p[1].x = t.x + t.width;
			p[0].y = srect.y + 4;
			p[1].y = srect.y + t.height - 1;
			setforeground(dc, DI_BOTTOM, False);
			dc->drawlines(p, 2);
			p[2].x = ++p[1].x;
			p[2].y = p[1].y;
			p[0].y--;
			p[1].y = p[0].y + 1;
			dc->setforeground(dc->getblack());
			dc->setfillstyle(FillSolid, nil, 0, 0);
			dc->drawlines(p, 3);
		}
	}
}

void OXTButton::drawtabtext(OXTDC *dc, const OXTButtonTabs& t, OXTStringRef t_tab, OXTRange t_range, bool disabled)
{
	if (disabled || flags & F_DISABLED)
	{

		switch (OXTThemeGetLook())
		{
		case LF_MOTIF:
			setforeground(dc, DI_FORE, False);
			dc->setopacity(127);
			break;
		case LF_MAC:
			dc->setforeground(dc->getgray());
			dc->setfillstyle(FillSolid, nil, 0, 0);
			break;
		default:
			setforeground(dc, DI_TOP, False);
            dc -> drawtext_substring(t.textx, t.y + t.yoffset + 1, t_tab, t_range, m_font, false, kOXTDrawTextNoBreak);
			setforeground(dc, DI_BOTTOM, False);
			break;
		}
	}
	else
		if (t.reversetext)
			setforeground(dc, DI_PSEUDO_BUTTON_TEXT_SEL, False, True);
		else
			setforeground(dc, DI_PSEUDO_BUTTON_TEXT, False);
    // AL-2014-09-24: [[ Bug 13528 ]] Don't draw character indicating button is disabled
    dc -> drawtext_substring(t.textx, t.y + t.yoffset, t_tab, t_range, m_font, false, kOXTDrawTextNoBreak);
	if ((disabled || flags & F_DISABLED) && OXTThemeGetLook() == LF_MOTIF)
		dc->setfillstyle(FillSolid, nil, 0 , 0);
}

// The outline of the pane below the tabs, with its gap where the chosen one is
void OXTButton::drawmactabpane(OXTDC *dc, const OXTRectangle& srect, OXTButtonTabs& t)
{
	//draw the Black box first
	t.box[1].x = t.box[2].x = srect.x;
	t.box[1].y = t.box[0].y;
	t.box[2].y = t.box[3].y = srect.y + srect.height - 1;
	t.box[3].x = t.box[4].x = srect.x + srect.width - 1;
	t.box[4].y = t.box[5].y;
	dc->setforeground(dc->getblack());
	dc->setfillstyle(FillSolid, nil, 0, 0);
	dc->drawlines(t.box, 6);
	//draw gray box(inside of black box) under the tab
	t.box[0].x += 1;
	t.box[0].y = t.box[1].y = t.box[4].y = t.box[5].y += 1;
	t.box[2].x = t.box[1].x += 1;
	t.box[2].y = t.box[3].y -= 1;
	t.box[3].x = t.box[4].x -= 1;
	setforeground(dc, DI_BOTTOM, False);
	dc->drawlines(t.box, 6);
	//draw white box(inside of black box) under the tab
	t.box[1].x = t.box[2].x += 1;
	t.box[0].y = t.box[1].y = t.box[4].y = t.box[5].y += 1;
	t.box[2].y = t.box[3].y -= 1;
	t.box[3].x = t.box[4].x -= 1;
	setforeground(dc, DI_TOP, False);
	dc->drawlines(t.box, 6);
}

// The same in the look of Windows 95 or of Motif. What is left of srect is the pane
void OXTButton::drawplaintabpane(OXTDC *dc, OXTRectangle& srect, const OXTButtonTabs& t)
{
	OXTPoint p[3];
	srect.y += t.height;
	srect.height -= t.height;
	setforeground(dc, DI_TOP, False);
	p[0].x = p[1].x = srect.x + 2;
	p[2].x = t.topx;
	p[0].y = srect.y + srect.height - 2;
	p[1].y = p[2].y = srect.y;
	dc->drawlines(p, 3);
	p[0].x = t.topx + t.topwidth + 1;
	p[1].x = srect.x + srect.width - 2;
	p[0].y = srect.y;
	dc->drawlines(p, 2);
	setforeground(dc, DI_BOTTOM, False);
	p[0].x = srect.x + 2;
	p[1].x = p[2].x = srect.x + srect.width - 2;
	p[0].y = p[1].y = srect.y + srect.height - 2;
	p[2].y = srect.y + 1;
	dc->drawlines(p, 3);
	dc->setforeground(dc->getblack());

	dc->setfillstyle(FillSolid, nil, 0, 0);
	p[0].x--;
	p[0].y = ++p[1].y;
	p[1].x = ++p[2].x;
	dc->drawlines(p, 3);
}

void OXTButton::drawmacdefault(OXTDC *dc, const OXTRectangle &srect)
{
	int2 rx = srect.x + srect.width - 1;
	int2 by = srect.y + srect.height - 1;
	OXTPoint p[20];
	p[0].x = p[5].x = srect.x + 3;
	p[1].x = p[4].x = rx - 3;
	p[2].x = p[3].x = rx;
	p[6].x = p[7].x = srect.x;
	p[0].y = p[1].y = srect.y;
	p[2].y = p[7].y = srect.y + 3;
	p[3].y = p[6].y = by - 3;
	p[4].y = p[5].y = by;
	p[8] = p[0];
	if (flags & F_DISABLED)
	{
		dc->setforeground(dc->getgray());
		dc->setfillstyle(FillSolid, nil, 0, 0);
		dc->drawlines(p, 9);
		return;
	}
	dc->setforeground(dc->getblack());
	dc->setfillstyle(FillSolid, nil, 0, 0);
	dc->drawlines(p, 9);
	p[0].x = p[12].x = p[19].x = srect.x + 4;
	p[1].x = p[2].x = p[9].x = rx - 4;
	p[3].x = p[4].x = p[7].x = p[8].x = p[10].x = rx - 3;
	p[5].x = p[6].x = rx - 2;
	p[13].x = p[14].x = p[17].x = p[18].x = srect.x + 3;
	p[15].x = p[16].x = p[11].x = srect.x + 2;
	p[0].y = p[1].y = srect.y + 2;
	p[2].y = p[3].y = p[5].y = p[18].y = p[19].y = srect.y + 3;
	p[4].y = p[16].y = p[17].y = srect.y + 4;
	p[7].y = p[14].y = by - 4;
	p[6].y = p[8].y = p[9].y = p[12].y = p[13].y = p[15].y = by - 3;
	p[10].y = p[11].y = by - 2;
	setforeground(dc, DI_BOTTOM, False);
	dc->drawlines(p, 20);
	p[0].x = srect.x + 3;
	p[1].x = rx - 3;
	p[2].x = p[3].x = rx - 1;
	p[0].y = p[1].y = by - 1;
	p[2].y = by - 3;
	p[3].y = srect.y + 3;
	dc->setforeground(maccolors[MAC_SHADOW]);
	dc->setfillstyle(FillSolid, nil, 0, 0);
	dc->drawlines(p, 4);
}


void OXTButton::drawstandardbutton(OXTDC *dc, OXTRectangle &srect)
#if defined(_MACOSX) /* OXT-TOM: macOS */
{
	//-- tperry 2nd November 2025
	// Let native NSButton rendering handle standard 3D buttons for proper antialiasing and shadows
	// The theme rendering path (OXTThemeGetCurrent()->drawwidget) will use NSButton on macOS 10.14+
	
#else /* OXT-TOM: Windows */
{
#endif /* OXT-TOM */
	if (OXTThemeGetCurrent())
	{
		OXTWidgetInfo winfo;
		winfo.type = getstyleint(flags) == F_STANDARD ? WTHEME_TYPE_PUSHBUTTON:WTHEME_TYPE_BEVELBUTTON;
		if (OXTThemeGetCurrent()->iswidgetsupported(winfo.type))
		{
			getwidgetthemeinfo(winfo);
			if (state & CS_SHOW_DEFAULT)
			{
				winfo.state |= WTHEME_STATE_HASDEFAULT;
			}
			
			if (OXTInputGetMouseStack() != nil && OXTInputGetMouseStack() == this->getstack())
			{
				// if the mouse button is down after clicking on a button, don't draw the default button animation
				OXTControl *t_control = OXTInputGetMouseStack()->getcard()->getmfocused();
				if (OXTInputGetButtons() && t_control && t_control->gettype() == CT_BUTTON)
                {
                    // FG-2014-11-05: [[ Bugfix 13909 ]]
                    // Don't suppress the default on OSX Yosemite if it is this
                    // button being pressed but the mouse is outside the button.
                    if (rect.x > OXTInputGetMouseX() && OXTInputGetMouseX() >= rect.x+rect.width
                              && rect.y > OXTInputGetMouseY() && OXTInputGetMouseY() >= rect.y+rect.height)
                        winfo.state |= WTHEME_STATE_SUPPRESSDEFAULT;
                }
			}
	
            // On Yosemite, the default button theme is only suppressed when the
            // app is not active.
            if (getflag(F_DEFAULT) && IsMacLFAM() && OXTOSVersionGetCurrent() >= OXTOSVersionMake(10,10,0))
            {
                winfo.state &= ~WTHEME_STATE_SUPPRESSDEFAULT;
                winfo.state |= WTHEME_STATE_HASDEFAULT;
            }
            
#ifdef _MACOSX
			// MW-2010-12-05: [[ Bug 9210 ]] Make sure we disable the default look when the app is
			//   in the background.
			if (!OXTUIDC::isapplicationactive())
				winfo.state |= WTHEME_STATE_SUPPRESSDEFAULT;
#endif
			
			OXTThemeGetCurrent()->drawwidget(dc, winfo, srect);

#ifdef _MAC_DESKTOP
			if ((winfo.state & WTHEME_STATE_HASDEFAULT) != 0 && (winfo.state & WTHEME_STATE_PRESSED) == 0 &&
			    dc -> gettype() == CONTEXT_TYPE_SCREEN && (flags & F_DISABLED) == 0 && getstyleint(flags) == F_STANDARD)
				posttick(OXTM_internal, THROB_RATE);
#endif

			return;
		}
	}

	drawmacborder(dc, srect);
	if (flags & F_DISABLED)
		return;
	int2 rx = srect.x + srect.width - 1;
	int2 by = srect.y + srect.height - 1;
	OXTPoint p[5];
	p[0].x = srect.x + 1;
	p[1].x = p[2].x = rx - 3;
	p[3].x = p[4].x = rx - 2;

	p[0].y = p[1].y = by - 2;
	p[2].y = p[3].y = by - 3;
	p[4].y = srect.y + 1;
	if (state & CS_HILITED)
	{
		dc->setforeground(maccolors[MAC_SHADOW]);
		dc->setfillstyle(FillSolid, nil, 0, 0);
	}
	else
		setforeground(dc, DI_BOTTOM, False);
	dc->drawlines(p, 5);
	if (!(state & CS_HILITED))
	{
		p[0].x = p[1].x = srect.x + 2;
		p[2].x = srect.x + 3;
		p[4].x = rx - 2;
		p[0].y = by - 2;
		p[1].y = p[4].y = srect.y + 2;
		p[2].y = srect.y + 3;
		p[3] = p[1];
		setforeground(dc, DI_TOP, False);
		dc->drawlines(p, 5);
	}
	p[0].x = srect.x + 2;
	p[1].x = p[2].x = rx - 2;
	p[3].x = p[4].x = rx - 1;
	p[0].y = p[1].y = by - 1;
	p[2].y = p[3].y = by - 2;
	p[4].y = srect.y + 2;
	if (state & CS_HILITED)
		setforeground(dc, DI_BOTTOM, False);
	else
	{

		dc->setforeground(maccolors[MAC_SHADOW]);
		dc->setfillstyle(FillSolid, nil, 0, 0);
	}
	dc->drawlines(p, 5);
}

void OXTButton::drawmacborder(OXTDC *dc, OXTRectangle &srect)
{
	int2 rx = srect.x + srect.width - 1;
	int2 by = srect.y + srect.height - 1;
	OXTPoint p[9];

	p[0].x = p[5].x = srect.x + 2;
	p[1].x = p[4].x = rx - 2;
	p[2].x = p[3].x = rx;
	p[6].x = p[7].x = srect.x;
	p[0].y = p[1].y = srect.y;
	p[2].y = p[7].y = srect.y + 2;
	p[3].y = p[6].y = by - 2;
	p[4].y = p[5].y = by;
	p[8] = p[0];
	if (flags & F_DISABLED)
		dc->setforeground(dc->getgray());
	else
		dc->setforeground(dc->getblack());
	dc->setfillstyle(FillSolid, nil, 0, 0);
	dc->drawlines(p, 9);
}

void OXTButton::drawmacpopup(OXTDC *dc, OXTRectangle &srect)
{
	if (flags & F_DISABLED)
	{
		dc->setforeground(dc->getgray());
		dc->setfillstyle(FillSolid, nil, 0, 0);
		dc->drawline(srect.x, srect.y - 1, srect.x, srect.y + srect.height);
	}
	else
	{
		draw3d(dc, srect, state & CS_SUBMENU ? ETCH_SUNKEN : ETCH_RAISED, 1);
		dc->setforeground(maccolors[MAC_SHADOW]);
		dc->setfillstyle(FillSolid, nil, 0, 0);
		OXTPoint p[5];
		p[0].x = srect.x;
		p[1].x = p[2].x = srect.x + srect.width - 1;
		p[3].x = p[4].x = p[1].x + 1;
		p[0].y = p[1].y = srect.y + srect.height;
		p[2].y = p[3].y = p[0].y - 1;
		p[4].y = srect.y;
		dc->drawlines(p, 5);
	}
	uint2 q = srect.width >> 2;
	drawarrow(dc, srect.x + q / 2, srect.y - 1, srect.width - q, AD_UP,
	          False, (state & CS_SUBMENU) != 0);
	drawarrow(dc, srect.x + q / 2, srect.y + q + 1, srect.width - q, AD_DOWN,
	          False, (state & CS_SUBMENU) != 0);
}


void OXTButton::getwidgetthemeinfo(OXTWidgetInfo &widgetinfo)
{
	//sets the widgetinfo structure based on the objects current state & flags
	//developer should always pass in structure with widgetinfo.type set because we
	//may optimize in future and only set attributes based on type..in addition this should
	//always be called before manipulating the widgetinfo structure directly just
	//in case structure changes
	uint4 wstate = 0;

	OXTControl::getwidgetthemeinfo(widgetinfo);
	if (flags & F_DISABLED)
		wstate |= WTHEME_STATE_DISABLED;
	else
		if (state & CS_MFOCUSED && !(state & CS_SELECTED)
		        && OXTU_point_in_rect(rect, mx, my) &&
		        (entry == NULL || !OXTU_point_in_rect(entry->getrect(), mx, my))
		        && (widgetinfo.type != WTHEME_TYPE_PUSHBUTTON || state & CS_HILITED))
			wstate |= WTHEME_STATE_PRESSED;
	if (state & CS_HILITED)
		wstate |= WTHEME_STATE_HILITED;
	if (!(state & CS_SELECTED) && OXTU_point_in_rect(rect, mx, my) && ishovering)
		wstate |= WTHEME_STATE_HOVER;
	if (state & CS_KFOCUSED)
		wstate |= WTHEME_STATE_HASFOCUS;
	
	// MW-2005-07-25: [[Bug 2574]] A 'hilited' push-button, should actually be pressed
	if (widgetinfo . type == WTHEME_TYPE_PUSHBUTTON && state & CS_HILITED)
		wstate |= WTHEME_STATE_PRESSED;
	
	widgetinfo.state = wstate;
}


// MW-2011-09-30: [[ Redraw ]] This method is used when state potentially changes
//   to issue a redraw. It only does so if the button is not unadorned.
void OXTButton::mayberedrawall(void)
{
	// If the button consists of potentially more than an icon, then redraw all.
	if (!getflag(F_SHOW_ICON) ||
		getflag(F_OPAQUE | F_SHOW_BORDER | F_SHOW_NAME | F_SHADOW) ||
		(getflag(F_HILITE_BORDER) && getstate(CS_HILITED)) ||
		(getflag(F_ARM_BORDER) && getstate(CS_ARMED)) ||
		((extraflags & EF_NO_FOCUS_BORDER) == 0 && getstate(CS_KFOCUSED)) ||
		entry != nil)
	{
		layer_redrawall();
		return;
	}

	// If the button has auto hilite on, and has a hilite icon then redraw all.
	if (getflag(F_AUTO_HILITE) && getflag(F_HAS_ICONS) &&
		icons -> iconids[CI_HILITED] != 0)
	{
		layer_redrawall();
		return;
	}

	// Otherwise if the button has a hover icon, redraw all.
	if (getflag(F_HAS_ICONS) &&
		icons -> iconids[CI_HOVER] != 0)
	{
		layer_redrawall();
		return;
	}
}

// MW-2011-09-20: [[ Collision ]] The button's shape could possibly be the icon it
//   references so optimize for that.
bool OXTButton::lockshape(OXTObjectShape& r_shape)
{
	// Make sure we only consider the case where the button has only an icon.
	if (!getflag(F_SHOW_ICON) ||
		getflag(F_OPAQUE | F_SHOW_BORDER | F_SHOW_NAME | F_SHADOW) ||
		(getflag(F_HILITE_BORDER) && getstate(CS_HILITED)) ||
		(getflag(F_ARM_BORDER) && getstate(CS_ARMED)) ||
		((extraflags & EF_NO_FOCUS_BORDER) == 0 && getstate(CS_KFOCUSED)) ||
		entry != nil)
	{
		// More work needed here to optimize opaque case.
		r_shape . type = kOXTObjectShapeComplex;
		r_shape . bounds = getrect();
		return true;
	}
	
	// Assuming the dissection of the draw method is correct, then when here we
	// should be a transparent button with just an icon!
	
	// Compute the center of the icon (taken from buttondraw).
	OXTRectangle shadowrect;
	shadowrect = rect;
	int2 centerx =  shadowrect.x + leftmargin + ((shadowrect.width - leftmargin - rightmargin) >> 1);
	int2 centery =  shadowrect.y + topmargin + ((shadowrect.height - topmargin - bottommargin) >> 1);
	
	// Get the image object - if none, we must be empty.
	OXTImage *t_image;
	t_image = icons -> curicon;
	if (t_image == nil)
	{
		r_shape . type = kOXTObjectShapeEmpty;
		return true;
	}
	
	OXTRectangle t_image_rect;
	t_image_rect = t_image -> getrect();
	
	OXTRectangle t_bounds;
	t_bounds = getrect();
	
	OXTPoint t_origin;
	t_origin = OXTPointMake(centerx - t_image_rect . width / 2, centery - t_image_rect . height / 2);

	return t_image -> lockbitmapshape(t_bounds, t_origin, r_shape);
}

void OXTButton::unlockshape(OXTObjectShape& p_shape)
{
	if (p_shape . type == kOXTObjectShapeMask)
		icons -> curicon -> unlockbitmap(p_shape . mask . bits);
}

int16_t OXTButton::GetCheckSize() const
{
    // If we aren't using GTK at the theming engine, return the fixed size
    if (!IsNativeGTK())
        return CHECK_SIZE;
    
    return OXTThemeGetCurrent() -> getmetric(WTHEME_METRIC_CHECKBUTTON_INDICATORSIZE);
}
