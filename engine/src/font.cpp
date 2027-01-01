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
   Tom Perry (2026); its Git history and CHANGELOG.md say what changed. */

#include "prefix.h"

#include "globdefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "filedefs.h"
#include "oxterror.h"


#include "util.h"
#include "font.h"
#include "fonttext.h"
#include "dispatch.h"
#include "globals.h"
#include "uidc.h"
#include "context.h"
#include "stacklst.h"
#include "flst.h"

#include "graphics_util.h"
#include "nomemory.h"

////////////////////////////////////////////////////////////////////////////////

#define kOXTFontBreakTextCharLimit   64

////////////////////////////////////////////////////////////////////////////////

struct OXTFont
{
	uint32_t references;

	OXTFont *next;

	OXTNameRef name;
	OXTFontStyle style;
	int32_t size;
	
	// MW-2013-12-05: [[ Bug 11535 ]] If non-zero, then each glyph will have the
	//   given fixed advance width (used for monospaced fonts).
	int32_t fixed_advance;
	
	OXTFontStruct *fontstruct;
};

static OXTFont *s_fonts = nil;

void OXTFontForgetAll(void)
{
	s_fonts = nil;
}

bool OXTFontCreate(OXTNameRef p_name, OXTFontStyle p_style, int32_t p_size, OXTFontRef& r_font)
{
	for(OXTFont *t_font = s_fonts; t_font != nil; t_font = t_font -> next)
	{
		if (p_name == t_font -> name &&
			p_style == t_font -> style &&
			p_size == t_font -> size)
		{
			t_font -> references += 1;
			r_font = t_font;
			return true;
		}
	}
    
    OXTFontStruct* t_font_struct;
    t_font_struct = OXTdispatcher -> loadfont(p_name, p_size, OXTFontStyleToTextStyle(p_style), (p_style & kOXTFontStylePrinterMetrics) != 0);
    
    return OXTFontCreateWithFontStruct(p_name, p_style, p_size, t_font_struct, r_font);
}

bool OXTFontCreateWithFontStruct(OXTNameRef p_name, OXTFontStyle p_style, int32_t p_size, OXTFontStruct* p_font_struct, OXTFontRef& r_font)
{
    for(OXTFont *t_font = s_fonts; t_font != nil; t_font = t_font -> next)
    {
        if (p_font_struct == t_font->fontstruct)
        {
            t_font -> references += 1;
            r_font = t_font;
            return true;
        }
    }
    
    OXTFontRef self;
	if (!OXTMemoryNew(self))
		return false;

	self -> references = 1;
    self->name = OXTValueRetain(p_name);
	self -> style = p_style;
	self -> size = p_size;

    self -> fontstruct = p_font_struct;

	// MW-2013-12-04: [[ Bug 11535 ]] Test to see if the font is fixed-width, at least for
	//   Roman script.
    OXTGFont t_gfont;
	t_gfont = OXTFontStructToOXTGFont(self -> fontstruct);
	t_gfont . fixed_advance = 0;

	// We check the width of ' ', i, l, m and w. If they are all the same width
	// we assume the font is monospaced and subsequently set the fixed_advance
	// field to a suitable value.
    OXTGAffineTransform t_id = OXTGAffineTransformMakeIdentity();
    auto t_measure_char_func =
        [&t_gfont, &t_id](unichar_t p_char) -> OXTGFloat {
        return OXTGContextMeasurePlatformText(nullptr, &p_char, 1*sizeof(p_char),
                                             t_gfont, t_id);
    };

    OXTGFloat t_space_width = OXTMax(t_measure_char_func(' '), 0.0f);
    if (t_space_width != 0)
    {
        static const unichar_t k_check_chars[] = {'i', 'l', 'm', 'w'};
        static const int k_check_count = sizeof(k_check_chars)/sizeof(*k_check_chars);
        for (int i = 0; i < k_check_count; ++i)
        {
            /* t_space_width is guaranteed to be non-zero, so if the
             * character width is measured to be zero it will not be
             * equal to t_space_width */
            if (t_measure_char_func(k_check_chars[i]) != t_space_width)
            {
                t_space_width = 0.0f;
                break;
            }
        }
    }
    self -> fixed_advance = OXTRealToInteger<int32_t>(floorf(t_space_width + 0.5));
	
	self -> next = s_fonts;
	s_fonts = self;

	r_font = self;

	return true;
}

bool OXTFontCreateWithHandle(OXTSysFontHandle p_handle, OXTNameRef p_name, OXTFontRef& r_font)
{
    OXTFontStruct* t_font_struct;
    t_font_struct = OXTdispatcher->loadfontwithhandle(p_handle, p_name);
    if (t_font_struct == nil)
        return false;
    
    OXTNameRef t_name;
    uint2 t_size, t_style;
    Boolean t_printer;
    if (!OXTdispatcher->getfontlist()->getfontstructinfo(t_name, t_size, t_style, t_printer, t_font_struct))
        return false;
    
    // The returned style is not the same as the OXTFont* style values
    t_style = 0;
    
    return OXTFontCreateWithFontStruct(t_name, t_style, t_size, t_font_struct, r_font);
}

OXTFontRef OXTFontRetain(OXTFontRef self)
{
	self -> references += 1;
	return self;
}

void OXTFontRelease(OXTFontRef self)
{
	if (self == nil)
		return;

	self -> references -= 1;
	if (self -> references > 0)
		return;

	if (s_fonts != self)
	{
		OXTFont *t_previous_font;
		for(t_previous_font = s_fonts; t_previous_font -> next != self; t_previous_font = t_previous_font -> next)
			;
		t_previous_font -> next = self -> next;
	}
	else
		s_fonts = self -> next;

	OXTValueRelease(self -> name);
	OXTMemoryDelete(self);
}

OXTNameRef OXTFontGetName(OXTFontRef self)
{
	return self->name;
}

OXTFontStyle OXTFontGetStyle(OXTFontRef self)
{
	return self->style;
}

int32_t OXTFontGetSize(OXTFontRef self)
{
	return self->size;
}

void *OXTFontGetHandle(OXTFontRef self)
{
    return OXTFontTextGetHandle(self->name, self->style, self->fontstruct);
}

bool OXTFontHasPrinterMetrics(OXTFontRef self)
{
	// MW-2013-12-19: [[ Bug 11559 ]] If the font has a nil font, do nothing.
    // PM-2015-04-16: [[ Bug 14244 ]] If the font is nil, do nothing
	if (self == nil || self -> fontstruct == nil)
		return false;
	
	return (self -> style & kOXTFontStylePrinterMetrics) != 0;
}

coord_t OXTFontGetAscent(OXTFontRef self)
{
	// MW-2013-12-19: [[ Bug 11559 ]] If the font has a nil font, do nothing.
    // PM-2015-04-16: [[ Bug 14244 ]] If the font is nil, do nothing
	if (self == nil || self -> fontstruct == nil)
		return 0;
	
	return self -> fontstruct -> m_ascent;
}

coord_t OXTFontGetDescent(OXTFontRef self)
{
	// MW-2013-12-19: [[ Bug 11559 ]] If the font has a nil font, do nothing.
    // PM-2015-04-16: [[ Bug 14244 ]] If the font is nil, do nothing
	if (self == nil || self -> fontstruct == nil)
		return 0;
	
	return self -> fontstruct -> m_descent;
}

coord_t OXTFontGetLeading(OXTFontRef self)
{
    // PM-2015-06-02: [[ Bug 14244 ]] If the font is nil, do nothing
    if (self == nil || self -> fontstruct == nil)
        return 0;
    
    return self -> fontstruct -> m_leading;
}

coord_t OXTFontGetXHeight(OXTFontRef self)
{
    // PM-2015-06-02: [[ Bug 14244 ]] If the font is nil, do nothing
    if (self == nil || self -> fontstruct == nil)
        return 0;
    
    return self -> fontstruct -> m_xheight;
}

void OXTFontBreakText(OXTFontRef p_font, OXTStringRef p_text, OXTRange p_range, OXTFontBreakTextCallback p_callback, void *p_callback_data, bool p_rtl, bool p_measure)
{
	// MW-2013-12-19: [[ Bug 11559 ]] If the font has a nil font, do nothing.
    // PM-2015-04-16: [[ Bug 14244 ]] If the font is nil, do nothing
	if (p_font == nil || p_font -> fontstruct == nil)
		return;

    // If the text is small enough, don't bother trying to break it
    /*if (p_length <= (kOXTFontBreakTextCharLimit * (p_is_unicode ? 2 : 1)))
    {
        p_callback(p_font, p_text, p_length, p_is_unicode, p_callback_data);
        return;
    }*/
    
    //p_callback(p_font, p_text, p_length, p_is_unicode, p_callback_data);
    //return;
    
    // Scan forward in the string for possible break locations. Breaks are
    // assigned a quality value as some locations are better for breaking than
    // others. The qualities are:
    //
    //  0.  no break found
    //  1.  grapheme break found
    //  2.  URL break found ('/' char)
    //  3.  word break found
    //
    // This isn't a particularly good algorithm but should suffice until full
    // Unicode support is added and a proper breaking algorithm implemented.
    uint32_t t_stride;
    t_stride = kOXTFontBreakTextCharLimit;
    
    uindex_t t_end = p_range.offset + p_range.length;
    
    uindex_t t_length = p_range.length;
    uindex_t t_offset = (p_rtl) ? 0 : p_range.offset;
    
    while (t_length > 0)
    {
        int t_break_quality;
        uindex_t t_break_point, t_index;

        t_break_quality = 0;
        t_break_point = 0;
        t_index = 0;

        // Find the best break within the next stride characters. If there are
        // no breaking points, extend beyond the stride until one is found.
        while ((t_index < t_stride || t_break_quality == 0) && t_index < t_length)
        {
            codepoint_t t_char;
            uindex_t t_advance;
            
            if (p_rtl)
                t_char = OXTStringGetCharAtIndex(p_text, t_end - t_index - t_offset);
            else
                t_char = OXTStringGetCharAtIndex(p_text, t_offset + t_index);
            
            if (OXTUnicodeCodepointIsHighSurrogate(t_char))
            {
                // Surrogate pair
                if (p_rtl)
                    t_char = OXTUnicodeSurrogatesToCodepoint(t_char, OXTStringGetCharAtIndex(p_text, t_end - t_index - t_offset - 1));
                else
                    t_char = OXTUnicodeSurrogatesToCodepoint(t_char, OXTStringGetCharAtIndex(p_text, t_offset + t_index + 1));
                
                t_advance = 2;
            }
            else
            {
                t_advance = 1;
            }
            
            // Prohibit breaks at the beginning of the string
            if (t_index == 0)
            {
                t_index += t_advance;
                continue;
            }
            
            if (t_char == ' ')
            {
                t_break_point = t_index;
                t_break_quality = 3;
            }
            else if (t_break_quality < 3 && t_char == '/')
            {
                t_break_point = t_index;
                t_break_quality = 2;
            }
            else if (t_break_quality < 2 && OXTUnicodeCodepointIsBase(t_char))
            {
                t_break_point = t_index;
                t_break_quality = 1;
            }
            else if (t_break_quality < 2 && t_char > 0xFFFF)
            {
                // Character outside BMP, assume can break here
                t_break_point = t_index;
                t_break_quality = 1;
            }
            
            // If the break point is a word boundary, don't look for a later
            // breaking point. Words are cached as-is where possible.
            if (t_break_quality == 3)
                break;
            
            // Advance to the next character
            t_index += t_advance;
        }
        
        // If no word break was found and the whole of the remaining text was
        // searched and the remaining text is smaller than the break size then
        // don't attempt a break just for the sake of it.
        if (t_break_quality < 3 && t_length < kOXTFontBreakTextCharLimit)
            t_break_point = t_length;
        
        // If no break point was found, just process the whole line
        if (t_break_quality == 0)
            t_break_point = t_length;
        
        // Process this chunk of text
        OXTRange t_range;
        if (p_rtl)
            t_range = OXTRangeMake(t_end - t_offset - t_break_point, t_break_point);
        else
            t_range = OXTRangeMake(t_offset, t_break_point);

        OXTAutoStringRef t_temp;
        if (!OXTFontTextCopyPiece(p_text, t_range, p_rtl, p_measure, &t_temp))
        {
            OXTNoMemoryTellScript();
            return;
        }
        p_callback(p_font, *t_temp, OXTRangeMake(0, OXTStringGetLength(*t_temp)), p_callback_data);
        
        // Explicitly show breaking points
        //p_callback(p_font, OXTSTR("|"), OXTRangeMake(0, 1), p_callback_data);
        
        // Move on to the next chunk
        t_offset += t_break_point;
        // SN-2014-07-23: [[ Bug 12910 ]] Script editor crashes
        //  Make sure we get 0 as a minimum, not a negative value since t_length is a uindex_t.
        if (t_length < t_break_point)
            t_length = 0;
        else
            t_length -= t_break_point;
    }
}

struct font_measure_text_context
{
	// MW-2013-12-19: [[ Bug 11606 ]] Make sure we use a float to accumulate the width.
    OXTGFloat m_width;

	// MM-2014-04-16: [[ Bug 11964 ]] Store the transform that effects the measurement.
	OXTGAffineTransform m_transform;
};

static void OXTFontMeasureTextCallback(OXTFontRef p_font, OXTStringRef p_string, OXTRange p_range, font_measure_text_context *ctxt)
{
    if (OXTStringIsEmpty(p_string) || p_range.length == 0)
        return;
	
    OXTGFont t_font;
	t_font = OXTFontStructToOXTGFont(p_font->fontstruct);
	
	// MW-2013-12-04: [[ Bug 11535 ]] Pass through the fixed advance.
	t_font . fixed_advance = p_font -> fixed_advance;
	
    ctxt -> m_width += OXTGContextMeasurePlatformText(NULL, OXTStringGetCharPtr(p_string) + p_range.offset, p_range.length*2, t_font, ctxt -> m_transform);
}

int32_t OXTFontMeasureTextSubstring(OXTFontRef p_font, OXTStringRef p_text, OXTRange p_range, const OXTGAffineTransform &p_transform)
{
    return OXTRealToInteger<int32_t>(floorf(OXTFontMeasureTextSubstringFloat(p_font, p_text, p_range, p_transform)));
}

int32_t OXTFontMeasureText(OXTFontRef p_font, OXTStringRef p_text, const OXTGAffineTransform &p_transform)
{
	OXTRange t_range = OXTRangeMake(0, OXTStringGetLength(p_text));
    return OXTFontMeasureTextSubstring(p_font, p_text, t_range, p_transform);
}

OXTGFloat OXTFontMeasureTextFloat(OXTFontRef p_font, OXTStringRef p_text, const OXTGAffineTransform &p_transform)
{
    OXTRange t_range = OXTRangeMake(0, OXTStringGetLength(p_text));
    return OXTFontMeasureTextSubstringFloat(p_font, p_text, t_range, p_transform);
}

OXTGFloat OXTFontMeasureTextSubstringFloat(OXTFontRef p_font, OXTStringRef p_string, OXTRange p_range, const OXTGAffineTransform &p_transform)
{
    font_measure_text_context ctxt;
    ctxt.m_width = 0;
    ctxt.m_transform = p_transform;
    
    OXTFontBreakText(p_font, p_string, p_range, (OXTFontBreakTextCallback)OXTFontMeasureTextCallback, &ctxt, false, true);
    
    return ctxt . m_width;
}

struct font_measure_text_image_bounds_context
{
	OXTGRectangle m_bounds;
	
	// MM-2014-04-16: [[ Bug 11964 ]] Store the transform that effects the measurement.
	OXTGAffineTransform m_transform;
};

static void OXTFontMeasureTextImageBoundsCallback(OXTFontRef p_font, OXTStringRef p_string, OXTRange p_range, void *p_ctxt)
{
	font_measure_text_image_bounds_context *ctxt;
	ctxt = static_cast<font_measure_text_image_bounds_context*>(p_ctxt);
	
	if (OXTStringIsEmpty(p_string) || p_range.length == 0)
		return;
	
	OXTGFont t_font;
	t_font = OXTFontStructToOXTGFont(p_font->fontstruct);
	
	// MW-2013-12-04: [[ Bug 11535 ]] Pass through the fixed advance.
	t_font . fixed_advance = p_font -> fixed_advance;
	
	OXTGRectangle t_bounds;
	if (OXTGContextMeasurePlatformTextImageBounds(NULL, OXTStringGetCharPtr(p_string) + p_range.offset, p_range.length*2, t_font, ctxt -> m_transform, t_bounds))
	{
		// OXT-Beyond: where letters that are joined go their own way (OXTFontTextCopyPiece), and that is
		//   from right to left, a space before them is at their right. The pieces of the text are put side by
		//   side from the left, with the space between them: so the picture is taken from the other side of
		//   the piece.
		if (OXTFontTextGoesItsOwnWay() &&
			OXTUnicodeIsWhitespace(OXTStringGetCharAtIndex(p_string, p_range.offset)) &&
			OXTFontTextIsJoined(p_string, p_range) && OXTBidiFirstStrongIsolate(p_string, p_range.offset) != 0)
		{
			OXTGFloat t_width;
			t_width = OXTGContextMeasurePlatformText(NULL, OXTStringGetCharPtr(p_string) + p_range.offset, p_range.length*2, t_font, ctxt -> m_transform);
			t_bounds.origin.x = t_width - (t_bounds.origin.x + t_bounds.size.width);
		}
		t_bounds.origin.x += ctxt->m_bounds.size.width;
		ctxt->m_bounds = OXTGRectangleUnion(ctxt->m_bounds, t_bounds);
	}
}

bool OXTFontMeasureTextImageBounds(OXTFontRef p_font, OXTStringRef p_string, const OXTGAffineTransform &p_transform, OXTGRectangle &r_bounds)
{
	return OXTFontMeasureTextSubstringImageBounds(p_font, p_string, OXTRangeMake(0, OXTStringGetLength(p_string)), p_transform, r_bounds);
}

bool OXTFontMeasureTextSubstringImageBounds(OXTFontRef p_font, OXTStringRef p_string, OXTRange p_range, const OXTGAffineTransform &p_transform, OXTGRectangle &r_bounds)
{
	font_measure_text_image_bounds_context ctxt;
	ctxt.m_transform = p_transform;
	ctxt.m_bounds = OXTGRectangleMake(0, 0, 0, 0);
	
	OXTFontBreakText(p_font, p_string, p_range, OXTFontMeasureTextImageBoundsCallback, &ctxt, false, true);
	
	r_bounds = ctxt.m_bounds;
	
	return true;
}

struct font_draw_text_context
{
    OXTGContextRef m_gcontext;
	// MW-2013-12-19: [[ Bug 11606 ]] Make sure we use a float to accumulate the x-offset.
    OXTGFloat x;
    OXTGFloat y;
    bool rtl;
};

static void OXTFontDrawTextCallback(OXTFontRef p_font, OXTStringRef p_text, OXTRange p_range, font_draw_text_context *ctxt)
{
    OXTGFont t_font;
	t_font = OXTFontStructToOXTGFont(p_font->fontstruct);

    // MW-2013-12-04: [[ Bug 11535 ]] Pass through the fixed advance.
	t_font . fixed_advance = p_font -> fixed_advance;
    
	// The drawing is done on the UTF-16 form of the text
	OXTGContextDrawPlatformText(ctxt->m_gcontext, OXTStringGetCharPtr(p_text) + p_range.offset, p_range.length*2, OXTGPointMake(ctxt->x, ctxt->y), t_font, ctxt->rtl);

    // The draw position needs to be advanced
    // MM-2014-04-16: [[ Bug 11964 ]] Pass through the scale of the context to make sure the measurment is correct.
    ctxt -> x += OXTGContextMeasurePlatformText(NULL, OXTStringGetCharPtr(p_text) + p_range.offset, p_range.length*2, t_font, OXTGContextGetDeviceTransform(ctxt->m_gcontext));
}

void OXTFontDrawText(OXTGContextRef p_gcontext, coord_t x, coord_t y, OXTStringRef p_text, OXTFontRef font, bool p_rtl, bool p_can_break)
{
	OXTRange t_range = OXTRangeMake(0, OXTStringGetLength(p_text));
	return OXTFontDrawTextSubstring(p_gcontext, x, y, p_text, t_range, font, p_rtl, p_can_break);
}

void OXTFontDrawTextSubstring(OXTGContextRef p_gcontext, coord_t x, coord_t y, OXTStringRef p_text, OXTRange p_range, OXTFontRef p_font, bool p_rtl, bool p_can_break)
{
    font_draw_text_context ctxt;
    ctxt.x = x;
    ctxt.y = y;
    ctxt.m_gcontext = p_gcontext;
    ctxt.rtl = p_rtl;
    
    if (p_can_break)
        OXTFontBreakText(p_font, p_text, p_range, (OXTFontBreakTextCallback)OXTFontDrawTextCallback, &ctxt, p_rtl, false);
    else
    {
        // OXT-Beyond: A field's text comes here in pieces of one direction each, and can break. What can't is
        //  all of a control's label, or of what a widget draws. Where the library of text does not put the
        //  pieces of such a text in order itself, it is drawn in them too. (Native text has nothing of the kind.)
        if ((p_rtl || !OXTStringIsNative(p_text)) && !OXTFontTextPutsPiecesInOrder())
        {
            OXTAutoStringRef t_text;
            OXTAutoArray<OXTBidiRun> t_runs;
            if (OXTStringMutableCopySubstring(p_text, p_range, &t_text) &&
                OXTBidiGetVisualRuns(*t_text, p_rtl ? kOXTTextDirectionRTL : kOXTTextDirectionLTR, t_runs . PtrRef(), t_runs . SizeRef()))
            {
                for (uindex_t i = 0; i < t_runs . Size(); i++)
                {
                    ctxt . rtl = (t_runs[i] . level & 1) != 0;
                    OXTFontDrawTextCallback(p_font, *t_text, t_runs[i] . range, &ctxt);
                }
                return;
            }
        }

        // AL-2014-08-20: [[ Bug 13186 ]] Ensure strings which skip go through the breaking algorithm
        //  don't get permanently converted to UTF-16 when drawn
        OXTAutoStringRef t_temp;
        if (OXTStringMutableCopy(p_text, &t_temp))
            OXTFontDrawTextCallback(p_font, *t_temp, p_range, &ctxt);
        else
            OXTNoMemoryTellScript();
    }
}

OXTFontStyle OXTFontStyleFromTextStyle(uint2 p_text_style)
{
	OXTFontStyle t_style;
	t_style = 0;

	if ((p_text_style & FA_ITALIC) != 0)
		t_style |= kOXTFontStyleItalic;
	if ((p_text_style & FA_OBLIQUE) != 0)
		t_style |= kOXTFontStyleOblique;
	if ((p_text_style & FA_WEIGHT) > 0x05)
		t_style |= kOXTFontStyleBold;
	if ((p_text_style & FA_EXPAND) > 0x50)
		t_style |= kOXTFontStyleExpanded;
	if ((p_text_style & FA_EXPAND) < 0x50)
		t_style |= kOXTFontStyleCondensed;

	return t_style;
}

uint16_t OXTFontStyleToTextStyle(OXTFontStyle p_font_style)
{
	uint16_t t_style;
	t_style = FA_DEFAULT_STYLE;
	if ((p_font_style & kOXTFontStyleItalic) != 0)
		t_style |= FA_ITALIC;
	if ((p_font_style & kOXTFontStyleOblique) != 0)
		t_style |= FA_OBLIQUE;
	if ((p_font_style & kOXTFontStyleBold) != 0)
		t_style = (t_style & ~FA_WEIGHT) | 0x07;
	if ((p_font_style & kOXTFontStyleExpanded) != 0)
		t_style = (t_style & ~FA_EXPAND) | 0x70;
	if ((p_font_style & kOXTFontStyleCondensed) != 0)
		t_style = (t_style & ~FA_EXPAND) | 0x30;
	return t_style;
}

void OXTFontRemap(void)
{
	// Make sure the fontlist is flushed (deletes all fontstructs).
	OXTdispatcher -> flushfonts();
	
	// Now reload the new fontstruct for each font.
	for(OXTFont *t_font = s_fonts; t_font != nil; t_font = t_font -> next)
	{
		uint2 t_temp_size;
		t_temp_size = t_font -> size;
		t_font -> fontstruct = OXTdispatcher -> loadfont(t_font -> name, t_temp_size, OXTFontStyleToTextStyle(t_font -> style), (t_font -> style & kOXTFontStylePrinterMetrics) != 0);
	}
}

////////////////////////////////////////////////////////////////////////////////

static const char *weightstrings[] =
    {
        "undefined",
        "ultralight",
        "extralight",
        "light",
        "semilight",
        "medium",
        "demibold",
        "bold",
        "extrabold",
        "ultrabold",
    };

static const char *expandstrings[] =
    {
        "undefined",
        "ultracondensed",
        "extracondensed",
        "condensed",
        "semicondensed",
        "normal",
        "semiexpanded",
        "expanded",
        "extraexpanded",
        "ultraexpanded",
    };

uint2 OXTF_getweightint(uint2 style)
{
	return style & FA_WEIGHT;
}

const char *OXTF_getweightstring(uint2 style)
{
	uint2 weight = OXTF_getweightint(style);
	if (weight > OXTFW_ULTRABOLD)
		weight = OXTFW_UNDEFINED;
	return weightstrings[weight];
}

Boolean OXTF_setweightstring(uint2 &style, OXTStringRef data)
{
	// Handle "semibold" as an alias for "demibold" (OXTFW_SEMIBOLD)
	if (OXTStringIsEqualToCString(data, "semibold", kOXTCompareCaseless))
	{
		style &= ~FA_WEIGHT;
		style |= OXTFW_SEMIBOLD;
		return True;
	}
	
	uint2 w;
	for (w = OXTFW_UNDEFINED ; w <= OXTFW_ULTRABOLD ; w++)
		if (OXTStringIsEqualToCString(data, weightstrings[w], kOXTCompareCaseless))
			break;
	if (w <= OXTFW_ULTRABOLD)
	{
		style &= ~FA_WEIGHT;
		style |= w;
		return True;
	}
	return False;
}

uint2 OXTF_getexpandint(uint2 style)
{
	return (style >> 4) & 0x0f;
}

const char *OXTF_getexpandstring(uint2 style)
{
	uint2 expand = OXTF_getexpandint(style);
	if (expand > FE_ULTRAEXPANDED)
		expand = FE_UNDEFINED;
	return expandstrings[expand];
}

Boolean OXTF_setexpandstring(uint2 &style, OXTStringRef data)
{
	uint2 w;
	for (w = FE_UNDEFINED ; w <= FE_ULTRAEXPANDED ; w++)
		if (OXTStringIsEqualToCString(data, expandstrings[w], kOXTCompareCaseless))
			break;
	if (w <= FE_ULTRAEXPANDED)
	{
		style &= ~FA_EXPAND;
		style |= w << 4;
		return True;
	}
	return False;
}

const char *OXTF_getslantlongstring(uint2 style)
{
	if (style & FA_ITALIC)
		return "italic";
	if (style & FA_OBLIQUE)
		return "oblique";
	return "";
}

Boolean OXTF_setslantlongstring(uint2 &style, OXTStringRef data)
{
	if (OXTStringIsEqualToCString(data, "oblique", kOXTCompareCaseless))
	{
		style |= FA_OBLIQUE;
		return True;
	}
	if (OXTStringIsEqualToCString(data, "italic", kOXTCompareCaseless))
	{
		style |= FA_ITALIC;
		return True;
	}
	return False;
}

Exec_stat OXTF_parsetextatts(Properties which, OXTStringRef data,
                            uint4 &flags, OXTStringRef &fname, uint2 &height,
                            uint2 &size, uint2 &style)
{
	int2 i1;
	switch (which)
	{
	case P_TEXT_ALIGN:
		flags &= ~F_ALIGNMENT;
		if (OXTStringIsEqualToCString(data, OXTleftstring, kOXTCompareCaseless) || OXTStringIsEmpty(data))
			flags |= F_ALIGN_LEFT;
		else
			if (OXTStringIsEqualToCString(data, OXTcenterstring, kOXTCompareCaseless))
				flags |= F_ALIGN_CENTER;
			else
				if (OXTStringIsEqualToCString(data, OXTrightstring, kOXTCompareCaseless))
					flags |= F_ALIGN_RIGHT;
				else
					if (OXTStringIsEqualToCString(data, OXTjustifystring, kOXTCompareCaseless))
						flags |= F_ALIGN_JUSTIFY;
					else
					{
						OXTeerror->add(EE_OBJECT_BADALIGN, 0, 0, data);
						return ES_ERROR;
					}
		break;
	case P_TEXT_FONT:
		{// MW-2012-02-17: [[ IntrinsicUnicode ]] Strip any lang tag from the
			//   fontname.
			uindex_t t_offset;
			if (OXTStringFirstIndexOfChar(data, ',', 0, kOXTCompareExact, t_offset))
			{
				if (!OXTStringCopySubstring(data, OXTRangeMakeMinMax(t_offset + 1, OXTStringGetLength(data)), fname))
					return ES_ERROR;
			}
			else
				fname = OXTValueRetain(data);
		}
		break;
	case P_TEXT_HEIGHT:
		if (!OXTU_stoi2(data, i1))
		{
			OXTeerror->add
			(EE_OBJECT_TEXTHEIGHTNAN, 0, 0, data);
			return ES_ERROR;
		}
		height = i1;
		break;
	case P_TEXT_SIZE:
		if (OXTStringIsEmpty(data))
			i1 = 0;
		else
			if (!OXTU_stoi2(data, i1))
			{
				OXTeerror->add
				(EE_OBJECT_TEXTSIZENAN, 0, 0, data);
				return ES_ERROR;
			}
		size = i1;
		break;
	case P_TEXT_STYLE:
		{
			// MW-2012-02-17: [[ SplitTextAttrs ]] If the string is empty, then
			//   return 0 for the style - indicating to unset the property.
            if (OXTStringIsEmpty(data))
				style = 0;
			else
            {
                style = FA_DEFAULT_STYLE;
                uindex_t t_start_pos, t_end_pos;
                t_end_pos = 0;
                
                while (t_end_pos < OXTStringGetLength(data))
                {
                    t_start_pos = t_end_pos;
                    // skip spaces at the beginning or after a comma (if any)
                    OXTU_skip_spaces(data, t_start_pos);
                    
                    uindex_t t_comma;
                    if (!OXTStringFirstIndexOfChar(data, ',', t_start_pos, kOXTCompareExact, t_comma))
                        t_end_pos = OXTStringGetLength(data);
                    else
                        t_end_pos = t_comma;
                    
                    OXTAutoStringRef tdata;
                    if (!OXTStringCopySubstring(data, OXTRangeMakeMinMax(t_start_pos, t_end_pos), &tdata))
                        return ES_ERROR;
                    t_end_pos++;
                    if (OXTF_setweightstring(style, *tdata))
						continue;
					if (OXTF_setexpandstring(style, *tdata))
						continue;
					if (OXTF_setslantlongstring(style, *tdata))
						continue;
					if (OXTStringIsEqualToCString(*tdata, OXTplainstring, kOXTCompareCaseless))
					{
						style = FA_DEFAULT_STYLE;
						continue;
					}
					if (OXTStringIsEqualToCString(*tdata, OXTmixedstring, kOXTCompareCaseless))
					{
						style = FA_DEFAULT_STYLE;
						continue;
					}
					if (OXTStringIsEqualToCString(*tdata, OXTboxstring, kOXTCompareCaseless))
					{
						style &= ~FA_3D_BOX;
						style |= FA_BOX;
						continue;
                    }
                
					if (OXTStringIsEqualToCString(*tdata, OXTthreedboxstring, kOXTCompareCaseless))
					{
						style &= ~FA_BOX;
						style |= FA_3D_BOX;
						continue;
					}
					if (OXTStringIsEqualToCString(*tdata, OXTunderlinestring, kOXTCompareCaseless))
					{
						style |= FA_UNDERLINE;
						continue;
					}
					if (OXTStringIsEqualToCString(*tdata, OXTstrikeoutstring, kOXTCompareCaseless))
					{
						style |= FA_STRIKEOUT;
						continue;
					}
					if (OXTStringIsEqualToCString(*tdata, OXTgroupstring, kOXTCompareCaseless) || OXTStringIsEqualToCString(*tdata, OXTlinkstring, kOXTCompareCaseless))
					{
						style |= FA_LINK;
						continue;
					}
					OXTeerror->add(EE_OBJECT_BADSTYLE, 0, 0, data);
					return ES_ERROR;
				}
			}
		}
		break;
	default:
		break;
	}
	return ES_NORMAL;
}

    
Exec_stat OXTF_unparsetextatts(Properties which, uint4 flags, OXTStringRef name, uint2 height, uint2 size, uint2 style, OXTValueRef &r_result)
{
	switch (which)
	{
	case P_TEXT_ALIGN:
		switch (flags & F_ALIGNMENT)
		{
		case F_ALIGN_LEFT:
            r_result = OXTSTR(OXTleftstring);
            break;
		case F_ALIGN_CENTER:
			r_result = OXTSTR(OXTcenterstring);
			break;
		case F_ALIGN_RIGHT:
			r_result = OXTSTR(OXTrightstring);
			break;
		case F_ALIGN_JUSTIFY:
			r_result = OXTSTR(OXTjustifystring);
            break;
		}
		break;
	case P_TEXT_FONT:
        r_result = OXTValueRetain(name);
		break;
	case P_TEXT_HEIGHT:
        {
        OXTAutoNumberRef t_height;
        OXTMust(OXTNumberCreateWithUnsignedInteger(height, &t_height));
        r_result = OXTValueRetain(*t_height);
		break;
        }
	case P_TEXT_SIZE:
        {
        OXTAutoNumberRef t_size;
        OXTMust(OXTNumberCreateWithUnsignedInteger(size, &t_size));
            r_result = OXTValueRetain(*t_size);
		break;
        }
	case P_TEXT_STYLE:
		{
			if (style == FA_DEFAULT_STYLE)
			{
                r_result = OXTSTR(OXTplainstring);
				return ES_NORMAL;
			}

			if (r_result != nil)
                OXTValueRelease(r_result);
            OXTAutoListRef t_list;
            OXTMust(OXTListCreateMutable(',', &t_list));
			if (OXTF_getweightint(style) != OXTFW_MEDIUM)
                OXTMust(OXTListAppendCString(*t_list, OXTF_getweightstring(style)));
			if (style & FA_ITALIC || style & FA_OBLIQUE)
                OXTMust(OXTListAppendCString(*t_list, OXTF_getslantlongstring(style)));
			if (style & FA_BOX)
                OXTMust(OXTListAppendCString(*t_list, OXTboxstring));
			if (style & FA_3D_BOX)
                OXTMust(OXTListAppendCString(*t_list, OXTthreedboxstring));
			if (style & FA_UNDERLINE)
                OXTMust(OXTListAppendCString(*t_list, OXTunderlinestring));
			if (style & FA_STRIKEOUT)
                OXTMust(OXTListAppendCString(*t_list, OXTstrikeoutstring));
			if (style & FA_LINK)
                OXTMust(OXTListAppendCString(*t_list, OXTlinkstring));
			if (OXTF_getexpandint(style) != FE_NORMAL)
                OXTMust(OXTListAppendCString(*t_list, OXTF_getexpandstring(style)));
            
            OXTAutoStringRef t_string;
            OXTMust(OXTListCopyAsString(*t_list, &t_string));
            r_result = OXTValueRetain(*t_string);
		}
		break;
	default:
		break;
	}
	return ES_NORMAL;
}

// MW-2011-11-23: [[ Array TextStyle ]] Convert a textStyle name into the enum.
Exec_stat OXTF_parsetextstyle(OXTStringRef data, Font_textstyle &style)
{
	if (OXTStringIsEqualToCString(data, "bold", kOXTCompareCaseless))
		style = FTS_BOLD;
	else if (OXTStringIsEqualToCString(data, "condensed", kOXTCompareCaseless))
		style = FTS_CONDENSED;
	else if (OXTStringIsEqualToCString(data, "expanded", kOXTCompareCaseless))
		style = FTS_EXPANDED;
	else if (OXTStringIsEqualToCString(data, "italic", kOXTCompareCaseless))
		style = FTS_ITALIC;
	else if (OXTStringIsEqualToCString(data, "oblique", kOXTCompareCaseless))
		style = FTS_OBLIQUE;
	else if (OXTStringIsEqualToCString(data, OXTboxstring, kOXTCompareCaseless))
		style = FTS_BOX;
	else if (OXTStringIsEqualToCString(data, OXTthreedboxstring, kOXTCompareCaseless))
		style = FTS_3D_BOX;
	else if (OXTStringIsEqualToCString(data, OXTunderlinestring, kOXTCompareCaseless))
		style = FTS_UNDERLINE;
	else if (OXTStringIsEqualToCString(data, OXTstrikeoutstring, kOXTCompareCaseless))
		style = FTS_STRIKEOUT;
	else if (OXTStringIsEqualToCString(data, OXTgroupstring, kOXTCompareCaseless) || OXTStringIsEqualToCString(data, OXTlinkstring, kOXTCompareCaseless))
		style = FTS_LINK;
	else
	{
		OXTeerror->add(EE_OBJECT_BADSTYLE, 0, 0, data);
		return ES_ERROR;
	}

	return ES_NORMAL;
}

// MW-2011-11-23: [[ Array TextStyle ]] Check to see if the given style set contains the
//   given style.
bool OXTF_istextstyleset(uint2 p_style, Font_textstyle style)
{
	switch(style)
	{
	case FTS_BOLD: return (p_style & FA_WEIGHT) == (FA_BOLD & FA_WEIGHT);
	case FTS_CONDENSED: return (p_style & FA_EXPAND) == (FA_EXPAND & FA_CONDENSED);
	case FTS_EXPANDED: return (p_style & FA_EXPAND) == (FA_EXPAND & FA_EXPANDED);
	case FTS_ITALIC: return (p_style & FA_ITALIC) != 0;
	case FTS_OBLIQUE: return (p_style & FA_OBLIQUE) != 0;
	case FTS_BOX: return (p_style & FA_BOX) != 0;
	case FTS_3D_BOX: return (p_style & FA_3D_BOX) != 0;
	case FTS_UNDERLINE: return (p_style & FA_UNDERLINE) != 0;
	case FTS_STRIKEOUT: return (p_style & FA_STRIKEOUT) != 0;
	case FTS_LINK: return (p_style & FA_LINK) != 0;
	default:
		break;
	}
	return false;
}

// MW-2011-11-23: [[ Array TextStyle ]] Turn the given style on or off in the style
//   set.
void OXTF_changetextstyle(uint2& x_style_set, Font_textstyle p_style, bool p_new_state)
{
	uint2 t_flag;
	t_flag = 0;
	switch(p_style)
	{
	case FTS_BOLD:
		OXTF_setweightstring(x_style_set, p_new_state ? OXTSTR("bold") : OXTSTR("medium"));
		return;
	case FTS_CONDENSED:
		OXTF_setexpandstring(x_style_set, p_new_state ? OXTSTR("condensed") : OXTSTR("normal"));
		return;
	case FTS_EXPANDED:
		OXTF_setexpandstring(x_style_set, p_new_state ? OXTSTR("expanded") : OXTSTR("normal"));
		return;
	case FTS_ITALIC:
		t_flag = FA_ITALIC;
		break;
	case FTS_OBLIQUE:
		t_flag = FA_OBLIQUE;
		break;
	case FTS_BOX:
		t_flag = FA_BOX;
		break;
	case FTS_3D_BOX:
		t_flag = FA_3D_BOX;
		break;
	case FTS_UNDERLINE:
		t_flag = FA_UNDERLINE;
		break;
	case FTS_STRIKEOUT:
		t_flag = FA_STRIKEOUT;
		break;
	case FTS_LINK:
		t_flag = FA_LINK;
		break;
	default:
		break;
	}
	if (p_new_state)
		x_style_set |= t_flag;
	else
		x_style_set &= ~t_flag;
}

/* LEGACY */
OXTFontStruct* OXTFontGetFontStruct(OXTFontRef font)
{
    return font->fontstruct;
}
