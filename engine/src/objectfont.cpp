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
   Seth Morrow (2026), Emily-Elizabeth Howard (2026) and Tom Perry (2026);
   its Git history and CHANGELOG.md say what changed. */

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "card.h"
#include "currentstacks.h"
#include "dispatch.h"
#include "flst.h"
#include "font.h"
#include "globals.h"
#include "mode.h"
#include "object.h"
#include "platform.h"
#include "stack.h"
#include "util.h"

////////////////////////////////////////////////////////////////////////////////

// The font that an object has been given: its name, its size and its style. What it has not been
// given, it has from its owner

// MW-2012-02-19: [[ SplitTextAttrs ]] This method returns true if any of the font
//   attrs are set.
bool OXTObject::hasfontattrs(void) const
{
	return (m_font_flags & FF_HAS_ALL_FATTR) != 0;
}

bool OXTObject::inheritfont() const
{
    return !hasfontattrs()
        && (gettheme() == kOXTInterfaceThemeLegacy)  /* Fonts depend on control type in non-legacy themes */
        && (m_theme == kOXTInterfaceThemeEmpty)      /* Can only inherit if theme is inherited too */
        /*&& (m_theme_type == kOXTPlatformControlTypeGeneric)*/;
}

// MW-2012-02-17: [[ LogFonts ]] Set the logical font attrs to the given values. Note
//   that we ignore the object's settings of the font flags here since they might not
//   reflect reality (i.e. on load).
void OXTObject::setfontattrs(uint32_t p_which, OXTNameRef p_textfont, uint2 p_textsize, uint2 p_textstyle)
{
	if (p_which == 0)
	{
		if (m_font_attrs != nil)
			OXTValueRelease(m_font_attrs -> name);
		delete m_font_attrs;
		m_font_attrs = nil;
		m_font_flags &= ~FF_HAS_ALL_FATTR;
		return;
	}

	if (m_font_attrs == nil)
		/* UNCHECKED */ OXTMemoryNew(m_font_attrs);

	if ((p_which & FF_HAS_TEXTFONT) != 0)
	{
		OXTValueRelease(m_font_attrs -> name);
		if (p_textfont != nil && !OXTNameIsEmpty(p_textfont))
		{
            m_font_attrs -> name = OXTValueRetain(p_textfont);
			m_font_flags |= FF_HAS_TEXTFONT;
		}
		else
		{
			m_font_attrs -> name = nil;
			m_font_flags &= ~FF_HAS_TEXTFONT;
		}
	}

	if ((p_which & FF_HAS_TEXTSIZE) != 0)
	{
		if (p_textsize != 0)
		{
			m_font_attrs -> size = p_textsize;
			m_font_flags |= FF_HAS_TEXTSIZE;
		}
		else
		{
			m_font_attrs -> size = 0;
			m_font_flags &= ~FF_HAS_TEXTSIZE;
		}
	}

	if ((p_which & FF_HAS_TEXTSTYLE) != 0)
	{
		if (p_textstyle != 0)
		{
			m_font_attrs -> style = p_textstyle;
			m_font_flags |= FF_HAS_TEXTSTYLE;
		}
		else
		{
			m_font_attrs -> style = 0;
			m_font_flags &= ~FF_HAS_TEXTSTYLE;
		}
	}
}

// MW-2012-02-17: [[ LogFonts ]] Set the logical font attrs to the given values
//   using a c-string for the name.
void OXTObject::setfontattrs(OXTStringRef p_textfont, uint2 p_textsize, uint2 p_textstyle)
{
	OXTNewAutoNameRef t_textfont_name;
    /* UNCHECKED */ OXTNameCreate(p_textfont, &t_textfont_name);
	setfontattrs(FF_HAS_ALL_FATTR, *t_textfont_name, p_textsize, p_textstyle);
}

// MW-2012-02-17: [[ LogFonts ]] Set all font attrs to empty.
void OXTObject::clearfontattrs(void)
{
	if (m_font_attrs == nil)
		return;

	OXTValueRelease(m_font_attrs -> name);
	OXTMemoryDelete(m_font_attrs); /* Allocated with OXTMemoryNew() */
	m_font_attrs = nil;

	// MW-2012-02-19: [[ SplitTextAttrs ]] Unset all the individual fontattr flags.
	m_font_flags &= ~FF_HAS_ALL_FATTR;
}

// MW-2012-02-17: [[ LogFonts ]] Copy the font attrs from the other object - this
//   assumes m_font_attrs hasn't been initialized. Note that this is callled 
//   from object-copy constructor, and the font flags for this are already the
//   same as other.
void OXTObject::copyfontattrs(const OXTObject& p_other)
{
	// If there are no font attrs, then do nothing.
	if (!hasfontattrs())
	{
		m_font_attrs = nil;
		return;
	}

	/* UNCHECKED */ OXTMemoryNew(m_font_attrs);
	if ((m_font_flags & FF_HAS_TEXTFONT) != 0)
        m_font_attrs -> name = OXTValueRetain(p_other . m_font_attrs -> name);
	if ((m_font_flags & FF_HAS_TEXTSIZE) != 0)
		m_font_attrs -> size = p_other . m_font_attrs -> size;
	if ((m_font_flags & FF_HAS_TEXTSTYLE) != 0)
		m_font_attrs -> style = p_other . m_font_attrs -> style;
}

// MW-2012-02-14: [[ FontRefs ]] New method for getting the font props from the
//   object without creating a fontstruct.
uint32_t OXTObject::getfontattsnew(OXTNameRef& fname, uint2 &size, uint2 &style)
{
    // Flags for which font properties have been set explicitly at some level
    uint32_t t_explicit_flags;
    t_explicit_flags = 0;
    
    // MW-2012-02-19: [[ SplitTextAttrs ]] If we don't have all the attrs at this
	//   level, we must fetch the parent attrs first.
	if ((m_font_flags & FF_HAS_ALL_FATTR) != FF_HAS_ALL_FATTR)
	{
		if (this != OXTdispatcher)
		{
			if (parent)
				t_explicit_flags = parent -> getfontattsnew(fname, size, style);
            else if (OXTDefaultStackGet() != nil)
                t_explicit_flags = OXTDefaultStackGet() -> getfontattsnew(fname, size, style);
		}

        OXTFontRef t_default_font;
        Boolean t_printer;
        OXTNameRef t_fname;
        uint2 t_size, t_style;
        
        OXTFontStruct* t_font_struct = nil;
        
        if (OXTPlatformGetControlThemePropFont(getcontroltype(), getcontrolsubpart(), getcontrolstate(), kOXTPlatformThemePropertyTextFont, t_default_font))
            t_font_struct = OXTFontGetFontStruct(t_default_font);

        if (t_font_struct != nil)
        {
            OXTdispatcher->getfontlist()->getfontstructinfo(t_fname, t_size, t_style, t_printer, t_font_struct);
        }
        else
        {
            t_fname = OXTNAME(DEFAULT_TEXT_FONT);
            t_size = DEFAULT_TEXT_SIZE;
            t_style = 0;
            t_printer = false;
        }
        
        if ((t_explicit_flags & FF_HAS_TEXTFONT) == 0)
            fname = t_fname;
        
        if ((t_explicit_flags & FF_HAS_TEXTSIZE) == 0)
            size = t_size;
        
        if ((t_explicit_flags & FF_HAS_TEXTSTYLE) == 0)
            style = t_style;
        
        // This should never happen as the dispatcher always has font props set.
        //OXTUnreachable();
	}

    // These flags have been set explicitly
    t_explicit_flags |= m_font_flags & FF_HAS_ALL_FATTR;
    
	// If we have a textfont, replace that value.
	if ((m_font_flags & FF_HAS_TEXTFONT) != 0)
		fname = m_font_attrs -> name;

	// If we have a textsize, replace that value.
	if ((m_font_flags & FF_HAS_TEXTSIZE) != 0)
		size = m_font_attrs -> size;

	// If we have a textstyle, replace that value.
	if ((m_font_flags & FF_HAS_TEXTSTYLE) != 0)
		style = m_font_attrs -> style;
    
    return t_explicit_flags;
}

uint2 OXTObject::gettextsize(void)
{
	OXTNameRef fname;
	uint2 fsize, fstyle;
	getfontattsnew(fname, fsize, fstyle);
	return fsize;
}

uint2 OXTObject::gettextstyle(void)
{
	OXTNameRef fname;
	uint2 fsize, fstyle;
	getfontattsnew(fname, fsize, fstyle);
	return fstyle;
}

uint2 OXTObject::gettextheight(void)
{
	if (fontheight == 0)
		return heightfromsize(gettextsize());
	return fontheight;
}

////////////////////////////////////////////////////////////////////////////////

// The font that it is drawn with, while it is open

// MW-2012-02-14: [[ FontRefs ]] New method which maps the object's concrete font
//   on open.
bool OXTObject::mapfont(bool recursive)
{
    // This may be called even when the font has already been mapped
    if (m_font != nil)
    {
        if (!inheritfont())
            return true;
        if (!parent)
            return false;
        return parent->mapfont(true);
    }
    
    // MW-2012-02-24: [[ FontRefs ]] Fix a problem with images used as icons.
	//   Images don't use the fontref, so don't do anything if we are an image.

	if (gettype() == CT_IMAGE)
		return false;
	
    // This is only set if an explicitly-set font was found at some point
    bool t_explicit_font;
    t_explicit_font = false;
    
	// MW-2012-03-02: [[ Bug 10044 ]] If the parent isn't open, then we won't have a
	//   font. This causes problems for some things (like import snapshot) so in this
	//   case we ask the parent to map it's font.
	// MW-2012-03-12: [[ Bug 10078 ]] Only map the parent if the font is nil otherwise
	//   stacks with substacks have their fonts unmapped incorrectly.
	bool t_mapped_parent;
	t_mapped_parent = false;
	if (parent && parent -> m_font == nil)
	{
		t_mapped_parent = true;
	}
    if (parent)
        t_explicit_font = parent -> mapfont(true);
	
	// MW-2013-12-19: [[ Bug 11606 ]] Make sure we check for a stack using ideal layout
	//   as this requires new font computation.
	// If we have a font setting, then we create a new font. Otherwise we just
	// copy the parent's font.
	if (!inheritfont() || (gettype() == CT_STACK && static_cast<OXTStack *>(this) -> getuseideallayout()))
	{
        t_explicit_font = true;
        
        // MW-2012-02-19: [[ SplitTextAttrs ]] Compute the attrs to write out. If we don't
		//   have all of the attrs, fetch the inherited ones.
		OXTNameRef t_textfont;
		uint2 t_textstyle, t_textsize;
		getfontattsnew(t_textfont, t_textsize, t_textstyle);

		// Map the font style from a text style.
		OXTFontStyle t_font_style;
		t_font_style = OXTFontStyleFromTextStyle(t_textstyle);

		// If the parent has printer metrics, make sure we do too.
		// MW-2012-08-30: [[ Bug 10295 ]] If this is a stack and it has formatForPrinting
		//   set, make sure we create a printer font.
		// MW-2013-12-04: [[ Bug 11513 ]] Make sure we check for ideal layout, rather than
		//   just for formatForPrinting.
		if ((parent && parent -> m_font != nil && OXTFontHasPrinterMetrics(parent -> m_font)) ||
		    (gettype() == CT_STACK && ((OXTStack *)this) -> getuseideallayout()))
			t_font_style |= kOXTFontStylePrinterMetrics;

        // If the font is explicitly requesting the default font for this
        // control type, use the themed font
        if (OXTNameIsEqualToCaseless(t_textfont, OXTN_font_default))
        {
            // Don't inherit the parent's themed font
            if (recursive)
                return false;
            
            // Get the appropriate themed font
            OXTPlatformGetControlThemePropFont(getcontroltype(), getcontrolsubpart(), getcontrolstate(), kOXTPlatformThemePropertyTextFont, m_font);
        }
        else
        {
            // Explicit non-default font
            /* UNCHECKED */ OXTFontCreate(t_textfont, t_font_style, t_textsize, m_font);
        }
	}
	else if (parent && t_explicit_font)
	{
		if (parent -> m_font == nil)
		{
			OXTLog("[ %p ] parent font == nil (%d)", this, gettype());
		}
		else
			m_font = OXTFontRetain(parent -> m_font);
	}
    else if (recursive)
    {
        // No font style font - it will be resolved after unwinding
        return false;
    }
    else
    {
        // No font style was found. Use the themed font
        OXTPlatformGetControlThemePropFont(getcontroltype(), getcontrolsubpart(), getcontrolstate(), kOXTPlatformThemePropertyTextFont, m_font);
    }
	
	// MW-2012-03-02: [[ Bug 10044 ]] If we had to temporarily map the parent's font
	//   then unmap it here.
	// MW-2012-03-12: [[ Bug 10078 ]] Only unmap the parent if we mapped it in the
	//   first place.
	if (t_mapped_parent)
		parent -> unmapfont();
    
    return t_explicit_font;
}

// MW-2012-02-14: [[ FontRefs ]] New method which unmaps the object's concrete font
//   on close.
void OXTObject::unmapfont(void)
{
	OXTFontRelease(m_font);
	m_font = nil;
}

// MW-2012-02-14: [[ FontRefs ]] New method which updates the object's concrete font
//   when a text property, or inherited text property changes.
bool OXTObject::recomputefonts(OXTFontRef p_parent_font, bool p_force)
{
	// MW-2012-02-19: [[ SplitTextAttrs ]] If the object has no font attrs, then just
	//   inherit.
	if (p_parent_font != nil && inheritfont())
	{
		if (p_parent_font == m_font)
			return p_force;

		OXTFontRelease(m_font);
		m_font = OXTFontRetain(p_parent_font);

		return true;
	}

	OXTFontRef t_current_font;
    t_current_font = m_font ? OXTFontRetain(m_font) : nil;
	
	unmapfont();
	mapfont();
	
	bool t_changed;
	t_changed = t_current_font != m_font;

	OXTFontRelease(t_current_font);

	return t_changed || p_force;
}

void OXTObject::copyfont(OXTFontRef& r_font)
{
    bool t_need_unmap;
    t_need_unmap = false;
    if (m_font == nil)
    {
        mapfont();
        t_need_unmap = true;
    }
    
    if (m_font != nil)
        r_font = OXTFontRetain(m_font);
    else
        r_font = nil;
    
    if (t_need_unmap)
        unmapfont();
}

OXTRectangle OXTObject::measuretext(OXTStringRef p_text, bool p_is_unicode)
{
    bool t_mapped_font;
    t_mapped_font = false;
    if (!opened && m_font == nil)
    {
        mapfont();
        t_mapped_font = true;
    }
    
    OXTRectangle t_bounds;
    t_bounds . x = 0;
	// MW-2013-08-23: [[ MeasureText ]] Shortcut if no text - useful for just
	//   getting the font ascent/descent (as used in OXTGroup methods).
    // MM-2014-04-16: [[ Bug 11964 ]] Pass through the transform of the stack to make sure the measurment is correct for scaled text.
	if (OXTStringGetLength(p_text) != 0)
        t_bounds . width = OXTFontMeasureText(m_font, p_text, getstack() -> getdevicetransform());
	else
		t_bounds . width = 0;
    t_bounds . y = OXTRealToInteger<int2>(-OXTFontGetAscent(m_font));
    t_bounds . height = OXTRealToInteger<uint2>(OXTFontGetDescent(m_font) + OXTFontGetAscent(m_font));
    
    if (t_mapped_font)
        unmapfont();
    
    return t_bounds;
}

////////////////////////////////////////////////////////////////////////////////

// The same for all that is on a stack. Text is laid out as the printer would on some of them

// MW-2013-11-07: [[ Bug 11393 ]] If the stack is formatForPrinting or has fullscreenmode
//   set then ideal layout should be used (on Windows).
bool OXTStack::getuseideallayout(void)
{
#if !defined(_WINDOWS)
	// If we are not on Windows, then we are already using ideal layout.
	return false;
#else
	if (getflag(F_FORMAT_FOR_PRINTING))
		return true;

	// IM-2014-02-12: [[ Bug 11783 ]] Only use ideal layout if stack is fullscreen and has a scaling fullscreenmode
	if (view_getfullscreen() && m_view_fullscreenmode != kOXTStackFullscreenResize && m_view_fullscreenmode != kOXTStackFullscreenNoScale)
		return true;

	return false;
#endif
}

// MW-2012-02-14: [[ FontRefs ]] This method causes recursion throughout all the
//   children (cards, controls and substacks) of the stack updating the font
//   allocations.
bool OXTStack::recomputefonts(OXTFontRef p_parent_font, bool p_force)
{
	// MW-2012-02-17: [[ FontRefs ]] If the stack has formatForPrinting set,
	//   make sure all its children inherit from a font with printer metrics
	//   set.
	if (getuseideallayout())
	{
		OXTNameRef t_textfont;
		uint2 t_textsize;
		uint2 t_textstyle;
		getfontattsnew(t_textfont, t_textsize, t_textstyle);

		OXTFontStyle t_fontstyle;
		t_fontstyle = OXTFontStyleFromTextStyle(t_textstyle) | kOXTFontStylePrinterMetrics;

		OXTFontRef t_printer_parent_font;
		/* UNCHECKED */ OXTFontCreate(t_textfont, t_fontstyle, t_textsize, t_printer_parent_font);

		OXTObject::recomputefonts(t_printer_parent_font, p_force);

		OXTFontRelease(t_printer_parent_font);
	}
	else
	{
		// A stack's font is determined by the object, so defer there first and
		// only continue if something changes.
		if (!OXTObject::recomputefonts(p_parent_font, p_force))
			return false;
	}

	// MW-2012-12-14: [[ Bug ]] Only recompute the card if we are open.
	// Now iterate through the current card, updating that.
	if (opened != 0 && curcard != nil)
		curcard -> recomputefonts(m_font, p_force);
	
	// Now iterate through all the sub-stacks, updating them.
	if (substacks != NULL)
	{
		OXTStack *sptr = substacks;
		do
		{
			if (sptr -> getopened() != 0)
				sptr -> recomputefonts(m_font, p_force);
			sptr = sptr->next();
		}
		while (sptr != substacks);
	}
	
	// If we are in the IDE engine and this is the home stack, we must update all
	// stacks.
	if (OXTModeHasHomeStack() && OXTdispatcher -> gethome() == this)
	{
		OXTStack *t_stack;
		t_stack = OXTdispatcher -> gethome() -> next();
		if (t_stack != OXTdispatcher -> gethome())
		{
			do
			{
				if (t_stack -> getopened() != 0)
					t_stack -> recomputefonts(m_font, p_force);
				t_stack = t_stack -> next();
			}
			while(t_stack != OXTdispatcher -> gethome());
		}
	}

	// The return value indicates something changed. This is only used when
	// descending the hierarchy to eliminate unnecessary updates.
	return true;
}

void OXTStack::purgefonts()
{
	recomputefonts(parent -> getfontref(), true);
	recompute();
	
	// MW-2011-08-17: [[ Redraw ]] Tell the stack to dirty all of itself.
	dirtyall();
}

////////////////////////////////////////////////////////////////////////////////
