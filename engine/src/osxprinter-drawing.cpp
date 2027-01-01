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

// What a card draws, on a printer of the Mac: lines, shapes, text and pictures, drawn
// with Quartz.

#include "osxprefix.h"

#include "globdefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "filedefs.h"

#include "util.h"
#include "font.h"
#include "globals.h"
#include "graphicscontext.h"
#include "path.h"
#include "pathprivate.h"
#include "nomemory.h"

#include "osxprinter-drawing.h"

///////////////////////////////////////////////////////////////////////////////

extern bool OXTGImageToCGImage(OXTGImageRef p_src, const OXTGIntegerRectangle &p_src_rect, bool p_invert, CGImageRef &r_image);

///////////////////////////////////////////////////////////////////////////////

CGAffineTransform OXTGAffineTransformToCGAffineTransform(const OXTGAffineTransform &p_transform)
{
	return CGAffineTransformMake(p_transform.a, p_transform.b, p_transform.c, p_transform.d, p_transform.tx, p_transform.ty);
}

OXTGAffineTransform OXTGAffineTransformFromCGAffineTransform(const CGAffineTransform &p_transform)
{
	return OXTGAffineTransformMake(p_transform.a, p_transform.b, p_transform.c, p_transform.d, p_transform.tx, p_transform.ty);
}

///////////////////////////////////////////////////////////////////////////////

#define GRAYSCALE(R,G,B) (0.3 * R + 0.59 * G + 0.11 * B)

///////////////////////////////////////////////////////////////////////////////

static void CGImagePatternDrawCallback(void *p_info, CGContextRef p_context)
{
	CGImageRef t_image;
	t_image = (CGImageRef)p_info;
	CGContextDrawImage(p_context, CGRectMake(0, 0, CGImageGetWidth(t_image), CGImageGetHeight(t_image)), t_image);
}

static OSStatus OSX_PMSessionGetCGGraphicsContext(PMPrintSession p_session, CGContextRef* r_context)
{
    return PMSessionGetCGGraphicsContext(p_session, r_context);
}

static void OSX_CGContextAddRoundedRect(CGContextRef p_context, CGRect p_rect, float p_radius)
{
	CGFloat hr;
	hr = OXTU_fmin(p_radius / 2.0, p_rect . size . width / 2.0);
	
	CGFloat vr;
	vr = OXTU_fmin(p_radius / 2.0, p_rect . size . height / 2.0);
	
	CGFloat l;
	l = p_rect . origin . x + hr;
	
	CGFloat t;
	t = p_rect . origin . y + vr;
	
	CGFloat r;
	r = p_rect . origin . x + p_rect . size . width - hr;
	
	CGFloat b;
	b = p_rect . origin . y + p_rect . size . height - vr;
	
	CGFloat hk;
	hk = hr * 36195.0 / 65536.0;
	
	CGFloat vk;
	vk = vr * 36195.0 / 65536.0;
	
	CGContextMoveToPoint(p_context, r, t - vr);
	CGContextAddCurveToPoint(p_context, r + hk, t - vr, r + hr, t - vk, r + hr, t);
	CGContextAddLineToPoint(p_context, r + hr, b);
	CGContextAddCurveToPoint(p_context, r + hr, b + vk, r + hk, b + vr, r, b + vr);
	CGContextAddLineToPoint(p_context, l, b + vr);
	CGContextAddCurveToPoint(p_context, l - hk, b + vr, l - hr, b + vk, l - hr, b);
	CGContextAddLineToPoint(p_context, l - hr, t);
	CGContextAddCurveToPoint(p_context, l - hr, t - vk, l - hk, t - vr, l, t - vr);
	CGContextClosePath(p_context);
}

static void OSX_CGContextAddArcSection(CGContextRef p_context, float cx, float cy, float hr, float vr, float s, float e, bool first)
{
	float hk, vk;

	if (e - s == 90.0f)
	{
		hk = hr * 36195.0f / 65536.0f;
		vk = vr * 36195.0f / 65536.0f;
	}
	else
	{
		float h = tan(M_PI * (e - s) / 720.0f);
		hk = 4.0f * h * hr / 3.0f;
		vk = 4.0f * h * vr / 3.0f;
	}

	float ca, sa;
	float cb, sb;

	ca = cos(M_PI * s / 180.0f);
	sa = sin(M_PI * s / 180.0f);

	cb = cos(M_PI * e / 180.0f);
	sb = sin(M_PI * e / 180.0f);

	if (first)
		CGContextMoveToPoint(p_context, cx + hr * ca, cy - vr * sa);

	CGContextAddCurveToPoint(p_context,
		cx + hr * ca - hk * sa, cy - vr * sa - vk * ca,
		cx + hr * cb + hk * sb, cy - vr * sb + vk * cb,
		cx + hr * cb, cy - vr * sb);
}

static void OSX_CGContextAddArc(CGContextRef p_context, CGRect p_rect, float p_start, float p_angle)
{
	if (p_angle > 360.0f)
		p_angle = 360.0f;
		
	p_start = fmod(p_start, 360.0f);
	
	float cx;
	cx = p_rect . origin . x + p_rect . size . width / 2.0f;
	
	float cy;
	cy = p_rect . origin . y + p_rect . size . height / 2.0f;
	
	float hr;
	hr = p_rect . size . width / 2.0f;
	
	float vr;
	vr = p_rect . size . height / 2.0f;
	
	bool t_first;
	t_first = true;
	
	float t_delta;
	
	while(p_angle > 0.0f)
	{
		t_delta = OXTU_fmin(90.0f - fmod(p_start, 90.0f), p_angle);
		p_angle -= t_delta;
		
		OSX_CGContextAddArcSection(p_context, cx, cy, hr, vr, p_start, p_start + t_delta, t_first);
		
		p_start += t_delta;
		t_first = false;
	}
}

static void OSX_CGContextAddSegment(CGContextRef p_context, CGRect p_rect, float p_start, float p_angle)
{
	if (p_angle > 360.0f)
		p_angle = 360.0f;
		
	p_start = fmod(p_start, 360.0f);
	
	float cx;
	cx = p_rect . origin . x + p_rect . size . width / 2.0f;
	
	float cy;
	cy = p_rect . origin . y + p_rect . size . height / 2.0f;
	
	float hr;
	hr = p_rect . size . width / 2.0f;
	
	float vr;
	vr = p_rect . size . height / 2.0f;
	
	bool t_first;
	t_first = true;
	
	float t_delta;
	
	while(p_angle > 0.0f)
	{
		t_delta = OXTU_fmin(90.0f - fmod(p_start, 90.0f), p_angle);
		p_angle -= t_delta;
		
		OSX_CGContextAddArcSection(p_context, cx, cy, hr, vr, p_start, p_start + t_delta, t_first);
		
		p_start += t_delta;
		t_first = false;
	}
	
	CGContextAddLineToPoint(p_context, cx, cy);
	CGContextClosePath(p_context);
}

// OXT-Beyond: adds what a path has. (Its points are in 256ths of the units that everything
//   else is in.)
static void OSX_CGContextAddPath(CGContextRef p_context, const OXTMarkPath& p_path)
{
	const int4 *t_next;
	t_next = p_path . ordinates;
	auto t_fetch = [&](void)
	{
		CGPoint t_point;
		t_point = CGPointMake(t_next[0] / 256.0, t_next[1] / 256.0);
		t_next += 2;
		return t_point;
	};

	for(uint32_t i = 0; i < p_path . command_count; i++)
		switch(p_path . commands[i])
		{
		case PATH_COMMAND_MOVE_TO:
		{
			CGPoint t_to = t_fetch();
			CGContextMoveToPoint(p_context, t_to . x, t_to . y);
			break;
		}
		case PATH_COMMAND_LINE_TO:
		{
			CGPoint t_to = t_fetch();
			CGContextAddLineToPoint(p_context, t_to . x, t_to . y);
			break;
		}
		case PATH_COMMAND_CUBIC_TO:
		{
			CGPoint t_a = t_fetch(), t_b = t_fetch(), t_to = t_fetch();
			CGContextAddCurveToPoint(p_context, t_a . x, t_a . y, t_b . x, t_b . y, t_to . x, t_to . y);
			break;
		}
		case PATH_COMMAND_QUADRATIC_TO:
		{
			CGPoint t_a = t_fetch(), t_to = t_fetch();
			CGContextAddQuadCurveToPoint(p_context, t_a . x, t_a . y, t_to . x, t_to . y);
			break;
		}
		case PATH_COMMAND_CLOSE:
			CGContextClosePath(p_context);
			break;
		default:
			break;
		}
}

// MW-2013-10-01: [[ ImprovedPrint ]] Create a CGImageRef from encoded image data. If
//   the image data type isn't supported false is returned.
static bool OXTImageDataToCGImage(OXTImageDataType p_type, void *p_data_bits, uint32_t p_data_size, CGImageRef& r_image)
{
	if (p_type == kOXTImageDataGIF)
		return false;
	
	CGDataProviderRef t_source;
	t_source = CGDataProviderCreateWithData(NULL, p_data_bits, p_data_size, NULL);
	if (t_source == nil)
		return false;
	
	CGImageRef t_image;
	if (p_type == kOXTImageDataPNG)
		t_image = CGImageCreateWithPNGDataProvider(t_source, nil, true, kCGRenderingIntentDefault);
	else
		t_image = CGImageCreateWithJPEGDataProvider(t_source, nil, true, kCGRenderingIntentDefault);
	
	CGDataProviderRelease(t_source);
	
	if (t_image != nil)
	{
		r_image = t_image;
		return true;
	}
	
	return false;
}

//

OXTQuartzMetaContext::OXTQuartzMetaContext(const OXTRectangle& p_rect, int p_page_width, int p_page_height)
	: OXTMetaContext(p_rect)
{
	m_color = true;
	m_page_height = p_page_height;
	m_page_width = p_page_width;
	m_context = NULL;
}

OXTQuartzMetaContext::~OXTQuartzMetaContext(void)
{
}

void OXTQuartzMetaContext::render(PMPrintSession p_session, const OXTPrinterRectangle& p_src_rect, const OXTPrinterRectangle& p_dst_rect, bool p_color)
{
	CGContextRef t_context;
	if (OSX_PMSessionGetCGGraphicsContext(p_session, &t_context) == noErr)
		render(t_context, p_src_rect, p_dst_rect, p_color);
}

void OXTQuartzMetaContext::render(CGContextRef p_context, const OXTPrinterRectangle& p_src_rect, const OXTPrinterRectangle& p_dst_rect, bool p_color)
{
	// OXT-Beyond: nothing of a card, or a card made as small as nothing, leaves the page as it
	//   is. (There is no scale for that.)
	if (OXTPrinterRectangleIsEmpty(p_src_rect) || OXTPrinterRectangleIsEmpty(p_dst_rect))
		return;

	m_color = p_color;
	m_context = p_context;

	CGContextSaveGState(m_context);

	CGContextTranslateCTM(m_context, 0.0f, m_page_height);
	CGContextScaleCTM(m_context, 1.0f, -1.0f);
	CGContextTranslateCTM(m_context, p_dst_rect . left, p_dst_rect . top);
	CGContextScaleCTM(m_context,
		(p_dst_rect . right - p_dst_rect . left) / (p_src_rect . right - p_src_rect . left),
		(p_dst_rect . bottom - p_dst_rect . top) / (p_src_rect . bottom - p_src_rect . top));
	CGContextTranslateCTM(m_context, -p_src_rect . left, -p_src_rect . top);

	execute();

	CGContextRestoreGState(m_context);
}

// MW-2013-10-01: [[ ImprovedPrint ]] As Quartz supports printing transparency, only refuse
//   to render blended or effect laden groups.
bool OXTQuartzMetaContext::candomark(OXTMark *p_mark)
{
	// We can definitely render all non-group marks.
	// OXT-Beyond: but for a shape with a gradient, of which there would be the plain colour
	//   only. (Text stays text, in its colour.)
	if (p_mark -> type != MARK_TYPE_GROUP)
		return p_mark -> type == MARK_TYPE_TEXT || p_mark -> fill == NULL || p_mark -> fill -> gradient == NULL;
	
	// If the group has effects we cannot render them directly.
	if (p_mark -> group . effects != nil)
		return false;
	
	// If the group does not have srcOver type blendmode then we cannot render them directly.
	if (p_mark -> group . function != GXcopy && p_mark -> group . function != GXblendSrcOver)
		return false;
	
	// MW-2013-11-11: [[ Bug ]] If the group contains a theme record, then rasterize.
	if (p_mark -> group . head -> type == MARK_TYPE_THEME)
		return false;
	
	// Otherwise we have a group which is potentially transparent which
	// Quartz does support.
	return true;
}

// OXT-Beyond: how the line of a shape is drawn
void OXTQuartzMetaContext::domark_stroke(const OXTMarkStroke *p_stroke)
{
	float t_line_width;
	t_line_width = p_stroke -> width == 0 ? 1.0f : p_stroke -> width;
	
	CGLineCap t_line_cap = kCGLineCapButt;
	switch(p_stroke -> cap)
	{
		case CapButt:
			t_line_cap = kCGLineCapButt;
		break;
		
		case CapRound:
			t_line_cap = kCGLineCapRound;
		break;
		
		case CapProjecting:
			t_line_cap = kCGLineCapSquare;
		break;
	}

	CGLineJoin t_line_join = kCGLineJoinRound;
	switch(p_stroke -> join)
	{
		case JoinRound:
			t_line_join = kCGLineJoinRound;
		break;
		
		case JoinMiter:
			t_line_join = kCGLineJoinMiter;
		break;
		
		case JoinBevel:
			t_line_join = kCGLineJoinBevel;
		break;
	}
	
	CGContextSetLineWidth(m_context, t_line_width);
	CGContextSetLineCap(m_context, t_line_cap);
	CGContextSetLineJoin(m_context, t_line_join);
	// OXT-Beyond: how long a corner can be is for the graphic to say
	CGContextSetMiterLimit(m_context, p_stroke -> width == 0 ? 10.0f : p_stroke -> miter_limit);
	
	// OXT-Beyond: (one length is that of the dashes and of the gaps. Without memory for
	// them the line has no gaps.)
	OXTAutoArray<CGFloat> t_lengths;
	if (p_stroke -> dash . length != 0 &&
		OXTOrTellScript(t_lengths . New(p_stroke -> dash . length)))
	{
		for(uint4 i = 0; i < p_stroke -> dash . length; i++)
			t_lengths[i] = p_stroke -> dash . data[i];
		CGContextSetLineDash(m_context, p_stroke -> dash . offset, t_lengths . Ptr(), p_stroke -> dash . length);
	}
}

// OXT-Beyond: the pattern that a shape is filled with, or its line drawn with. False when
// there is no picture of it, or no memory for that. Of the second the script is told.
bool OXTQuartzMetaContext::domark_pattern(const OXTMarkFill *p_fill, bool p_is_stroke)
{
	static CGPatternCallbacks s_pattern_callbacks =
	{
		0,
		CGImagePatternDrawCallback,
		(CGPatternReleaseInfoCallback)CGImageRelease
	};

	CGAffineTransform t_cg_transform;
	t_cg_transform = CGContextGetCTM(m_context);
	
	OXTGImageRef t_image;
	t_image = nil;
	OXTGAffineTransform t_pattern_transform;
	
	// IM-2014-05-14: [[ HiResPatterns ]] Update pattern access to use lock function
	if (!OXTPatternLockForContextTransform(p_fill -> pattern, OXTGAffineTransformFromCGAffineTransform(t_cg_transform), t_image, t_pattern_transform))
	{
		OXTOrTellIfNoMemory(false);
		return false;
	}
	
	// OXT-Beyond: in the colour space of all other pictures. (In another one, a pattern had
	//   other colours than on the screen.)
	CGImageRef t_tile_image;
	t_tile_image = nil;
	if (!OXTOrTellScript(OXTGImageToCGImage(t_image, OXTGIntegerRectangleMake(0, 0, OXTGImageGetWidth(t_image), OXTGImageGetHeight(t_image)), true, t_tile_image)))
	{
		OXTPatternUnlock(p_fill -> pattern, t_image);
		return false;
	}
	
	// IM-2013-08-14: [[ ResIndependence ]] Append pattern image scale to pattern transform
	
	t_cg_transform = CGAffineTransformConcat(CGAffineTransformMakeTranslation(p_fill -> origin . x, p_fill -> origin . y), t_cg_transform);
	t_cg_transform = CGAffineTransformConcat(OXTGAffineTransformToCGAffineTransform(t_pattern_transform), t_cg_transform);
	
	CGPatternRef t_pattern;
	t_pattern = CGPatternCreate(
		t_tile_image,
		CGRectMake(0, 0, CGImageGetWidth(t_tile_image), CGImageGetHeight(t_tile_image)),
		t_cg_transform,
		CGImageGetWidth(t_tile_image), CGImageGetHeight(t_tile_image),
		kCGPatternTilingNoDistortion,
		true,
		&s_pattern_callbacks);
	
	OXTPatternUnlock(p_fill->pattern, t_image);
	
	CGColorSpaceRef t_pattern_space;
	t_pattern_space = CGColorSpaceCreatePattern(NULL);
	
	CGFloat t_components[1];
	t_components[0] = 1.0f;
	
	if (p_is_stroke)
	{
		CGContextSetStrokeColorSpace(m_context, t_pattern_space);
		CGContextSetStrokePattern(m_context, t_pattern, t_components);
	}
	else
	{
		CGContextSetFillColorSpace(m_context, t_pattern_space);
		CGContextSetFillPattern(m_context, t_pattern, t_components);
	}
		
	CGColorSpaceRelease(t_pattern_space);
	CGPatternRelease(t_pattern);
	return true;
}

// OXT-Beyond: the colour that a shape is filled with, or its line drawn with
void OXTQuartzMetaContext::domark_colour(const OXTMarkFill *p_fill, bool p_is_stroke)
{
	CGFloat t_red;
	t_red = p_fill -> colour . red / 65535.0f;
	
	CGFloat t_green;
	t_green = p_fill -> colour . green / 65535.0f;
	
	CGFloat t_blue;
	t_blue = p_fill -> colour . blue / 65535.0f;
	
	if (m_color)
	{
		if (p_is_stroke)
			CGContextSetRGBStrokeColor(m_context, t_red, t_green, t_blue, 1.0f);
		else
			CGContextSetRGBFillColor(m_context, t_red, t_green, t_blue, 1.0f);
	}
	else
	{
		float t_level;
		t_level = GRAYSCALE(t_red, t_green, t_blue);
		
		if (p_is_stroke)
			CGContextSetGrayStrokeColor(m_context, t_level, 1.0f);
		else
			CGContextSetGrayFillColor(m_context, t_level, 1.0f);
	}
}

void OXTQuartzMetaContext::domark_polygon(const OXTMarkPolygon& p_polygon, bool p_is_stroke)
{
	CGContextMoveToPoint(m_context, p_polygon . vertices[0] . x + 0.5f, p_polygon . vertices[0] . y + 0.5f);
	for(uint2 i = 1; i < p_polygon . count; ++i)
		CGContextAddLineToPoint(m_context, p_polygon . vertices[i] . x + 0.5f, p_polygon . vertices[i] . y + 0.5f);
	// OXT-Beyond: the line around a closed polygon is closed as well
	if (!p_is_stroke || p_polygon . closed)
		CGContextClosePath(m_context);
	CGContextDrawPath(m_context, p_is_stroke ? kCGPathStroke : kCGPathFill);
}

void OXTQuartzMetaContext::domark_text_background(const OXTMarkText& p_text, OXTStringRef p_string)
{
	OXTFontStruct *f;
	f = OXTFontGetFontStruct(p_text . font);

	CGContextSaveGState(m_context);
	if (m_color)
		CGContextSetRGBFillColor(m_context,
			p_text . background -> colour . red / 65535.0f,
			p_text . background -> colour . green / 65535.0f,
			p_text . background -> colour . blue / 65535.0f,
			1.0f);
	else
		CGContextSetGrayFillColor(m_context,
			GRAYSCALE(p_text . background -> colour . red / 65535.0f,
				p_text . background -> colour . green / 65535.0f,
				p_text . background -> colour . blue / 65535.0f),
			1.0f);

	// MM-2014-04-16: [[ Bug 11964 ]] Prototype for OXTFontMeasureText now takes transform param. Pass through identity.
	CGContextFillRect(m_context,
		CGRectMake(p_text . position . x, p_text . position . y - f -> m_ascent - f -> m_leading,
                   OXTFontMeasureText(p_text . font, p_string, OXTGAffineTransformMakeIdentity()), f -> m_ascent + f -> m_descent + f -> m_leading));
	CGContextRestoreGState(m_context);
}

static CTTypesetterRef typesetter_from_text(OXTStringRef p_text, CTFontRef p_font)
{
    CFStringRef t_string = nil;
    if (!OXTOrTellScript(OXTStringConvertToCFStringRef(p_text, t_string)))
        return nil;
	
	// Attributed strings, by default, assume a black text color (if no color
	// attribute is present) and this overrides the current foreground color
	// in the CGContext. To ensure that the CGContext's current foreground is
	// used, the kCTForegroundColorFromContextAttributeName attribute must be
	// set to true for the string.
	
	CFStringRef t_attr_names[2] =
	{
		kCTFontAttributeName,
		kCTForegroundColorFromContextAttributeName,
	};
	
	void *t_attr_values[2] =
	{
		(void *)p_font,			/* kCTFontAttributeName */
		(void *)kCFBooleanTrue, /* kCTForegroundColorFromContextAttributeName */
	};
	
	OXTStaticAssert(sizeof(t_attr_names) / sizeof(t_attr_names[0]) ==
				   sizeof(t_attr_values) / sizeof(t_attr_values[0]));
	
    CFDictionaryRef t_attributes;
    t_attributes = CFDictionaryCreate(NULL,
									  (const void **)t_attr_names,
									  (const void **)t_attr_values,
									  sizeof(t_attr_names) / sizeof(t_attr_names[0]),
									  &kCFTypeDictionaryKeyCallBacks,
									  &kCFTypeDictionaryValueCallBacks);
    
    CFAttributedStringRef t_attributed_string;
    t_attributed_string = CFAttributedStringCreate(NULL, t_string, t_attributes);
    CFRelease(t_string);
    CFRelease(t_attributes);
    
    CTTypesetterRef t_typesetter;
    t_typesetter = CTTypesetterCreateWithAttributedString(t_attributed_string);
    CFRelease(t_attributed_string);
	return t_typesetter;
}

void OXTQuartzMetaContext::domark_text(const OXTMarkText& p_text)
{
	CGFloat x;
	x = p_text . position . x;
	
	CGFloat y;
	y = p_text . position . y;

	OXTFontStruct *f;
	f = OXTFontGetFontStruct(p_text . font);
	
    OXTAutoStringRef t_text;
    if (p_text . unicode_override ?
        !OXTStringCreateWithChars((const unichar_t*)p_text . data, p_text . length, &t_text) :
        !OXTStringCreateWithNativeChars((const char_t*)p_text . data, p_text . length, &t_text))
    {
        OXTNoMemoryTellScript();
        return;
    }
	
	if (p_text . background != NULL)
		domark_text_background(p_text, *t_text);
	
    bool t_success;
    t_success = true;
    
    // Make the font
    CTFontRef t_font = nil;
    if (t_success)
    {
        extern CTFontRef ctfont_from_fontstruct(OXTFontStruct *p_font_struct);
        t_font = ctfont_from_fontstruct(f);
        if (t_font == nil)
            t_success = false;
    }
    
    // Build the typesetter
    CTTypesetterRef t_typesetter = nil;
    if (t_success)
    {
        t_typesetter = typesetter_from_text(*t_text, t_font);
        t_success = (t_typesetter != nil);
    }
    
    CTLineRef t_line;
    t_line = nil;
    if (t_success)
    {
        t_line = CTTypesetterCreateLine(t_typesetter, CFRangeMake(0, 0));
        if (t_line == nil)
            t_success = false;
    }
    
    // Draw the line at the correct coordinates. Because we are drawing
    // with a reversed y-axis, we need to apply a scale, too.
    if (t_success)
    {
        CGContextConcatCTM(m_context, CGAffineTransformMake(1, 0, 0, -1, 0, m_page_height));
        CGContextSetTextPosition(m_context, x, m_page_height - y);
        CGContextSetTextDrawingMode(m_context, kCGTextFill);
        CTLineDraw(t_line, m_context);
    }
    
    if (t_line != nil)
        CFRelease(t_line);
    if (t_typesetter != nil)
        CFRelease(t_typesetter);
    if (t_font != nil)
        CFRelease(t_font);
}

void OXTQuartzMetaContext::domark_rectangle(const OXTMarkRectangle& p_rectangle, bool p_is_stroke)
{
    // MM-2014-04-23: [[ Bug 11884 ]] Inset the bounds.
	CGRect t_bounds;
	t_bounds = CGRectMake(p_rectangle . bounds . x + p_rectangle . inset / 2.0f, p_rectangle . bounds . y + p_rectangle . inset / 2.0f,
						  p_rectangle . bounds . width - p_rectangle . inset, p_rectangle . bounds . height - p_rectangle . inset);
	
	CGContextAddRect(m_context, t_bounds);
	if (p_is_stroke)
		CGContextDrawPath(m_context, kCGPathStroke);
	else
		CGContextDrawPath(m_context, kCGPathFill);
}

void OXTQuartzMetaContext::domark_round_rectangle(const OXTMarkRoundRectangle& p_rectangle, bool p_is_stroke)
{
    // MM-2014-04-23: [[ Bug 11884 ]] Inset the bounds.
	CGRect t_bounds;
	t_bounds = CGRectMake(p_rectangle . bounds . x + p_rectangle . inset / 2.0f, p_rectangle . bounds . y + p_rectangle . inset / 2.0f,
						  p_rectangle . bounds . width - p_rectangle . inset, p_rectangle . bounds . height - p_rectangle . inset);
	
	OSX_CGContextAddRoundedRect(m_context, t_bounds, p_rectangle . radius);
	if (p_is_stroke)
		CGContextDrawPath(m_context, kCGPathStroke);
	else
		CGContextDrawPath(m_context, kCGPathFill);
}

void OXTQuartzMetaContext::domark_arc(const OXTMarkArc& p_arc, bool p_is_stroke)
{
    // MM-2014-04-23: [[ Bug 11884 ]] Inset the bounds.
	CGRect t_bounds;
	t_bounds = CGRectMake(p_arc . bounds . x + p_arc . inset / 2.0f, p_arc . bounds . y + p_arc . inset / 2.0f,
						  p_arc . bounds . width - p_arc . inset, p_arc . bounds . height - p_arc . inset);
	
	if (p_is_stroke)
	{
		if (p_arc . complete)
			OSX_CGContextAddSegment(m_context, t_bounds, p_arc . start, p_arc . angle);
		else
			OSX_CGContextAddArc(m_context, t_bounds, p_arc . start, p_arc . angle);
		CGContextDrawPath(m_context, kCGPathStroke);
	}
	else
	{
		OSX_CGContextAddSegment(m_context, t_bounds, p_arc . start, p_arc . angle);
		CGContextDrawPath(m_context, kCGPathFill);
	}
}

void OXTQuartzMetaContext::domark_image(const OXTMarkImage& p_image)
{
	int32_t t_dst_x, t_dst_y;
	uint32_t t_dst_width, t_dst_height;

	t_dst_x = p_image.dx - p_image.sx;
	t_dst_y = p_image.dy - p_image.sy;
	
	// MW-2013-11-11: [[ Bug ]] Make sure we get the correct size of the image.
	t_dst_width = OXTGImageGetWidth(p_image . descriptor . image);
	t_dst_height = OXTGImageGetHeight(p_image . descriptor . image);

	// MW-2013-10-01: [[ ImprovedPrint ]] First attempt to create a CGImage with the input data (PNG etc.)
	CGImageRef t_image = nil;
	if (p_image . descriptor . data_type == kOXTImageDataNone ||
		!OXTImageDataToCGImage(p_image . descriptor . data_type, p_image . descriptor . data_bits, p_image . descriptor . data_size, t_image))
	{
		// MW-2013-10-01: [[ ImprovedPrint ]] If we didn't manage to use the input data, use the bitmap instead.
		if (!OXTOrTellScript(OXTGImageToCGImage(p_image.descriptor.image, OXTGIntegerRectangleMake(0, 0, t_dst_width, t_dst_height), false, t_image)))
			return;
	}

	CGContextClipToRect(m_context, CGRectMake(p_image . dx, p_image . dy, p_image . sw, p_image . sh));
	
	if (p_image.descriptor.has_transform)
	{
		CGAffineTransform t_transform = OXTGAffineTransformToCGAffineTransform(p_image.descriptor.transform);
		CGContextTranslateCTM(m_context, t_dst_x, t_dst_y);
		CGContextConcatCTM(m_context, t_transform);
		CGContextTranslateCTM(m_context, -t_dst_x, -t_dst_y);
	}

	// OXT-Beyond: an image with two pixels to a point was printed twice as large
	CGRect t_dst_rect;
	t_dst_rect = CGRectMake(t_dst_x, t_dst_y, t_dst_width / p_image . xscale(), t_dst_height / p_image . yscale());
	
	CGContextScaleCTM(m_context, 1.0f, -1.0f);
	t_dst_rect . origin . y = -(t_dst_rect . origin . y + t_dst_rect . size . height);
	CGContextDrawImage(m_context, t_dst_rect, t_image);

	// In theory this code should render hi-res including rotation, however something
	// is slightly wrong with the transform logic somewhere...
	/*CGContextSaveGState(m_context);
	CGContextTranslateCTM(m_context, t_dst_rect . origin . x + t_dst_rect . size . width / 2.0f, -(t_dst_rect . origin . y + t_dst_rect . size . height / 2.0f));
	CGContextScaleCTM(m_context, t_dst_width / CGImageGetWidth(t_image), t_dst_height / CGImageGetHeight(t_image));
	CGContextRotateCTM(m_context, p_image . descriptor . angle * M_PI / 180.0f);
	CGContextScaleCTM(m_context, 1.0f, -1.0f);
	CGContextDrawImage(m_context, CGRectMake(-CGImageGetWidth(t_image) / 2.0f, -CGImageGetHeight(t_image) / 2.0f, CGImageGetWidth(t_image), CGImageGetHeight(t_image)), t_image);
	CGContextRestoreGState(m_context);*/

	CGImageRelease(t_image);
}

void OXTQuartzMetaContext::domark_group(OXTMark *p_mark)
{
	if (p_mark -> group . opacity != 255)
	{
		CGContextSetAlpha(m_context, p_mark -> group . opacity / 255.0f);
		CGContextBeginTransparencyLayer(m_context, NULL);
		executegroup(p_mark);
		CGContextEndTransparencyLayer(m_context);
		CGContextSetAlpha(m_context, 1.0f);
	}
	else
		executegroup(p_mark);
}

void OXTQuartzMetaContext::domark(OXTMark *p_mark)
{
	CGContextSaveGState(m_context);
	
	CGContextClipToRect(m_context, CGRectMake(p_mark -> clip . x, p_mark -> clip . y, p_mark -> clip . width, p_mark -> clip . height));
	
	bool t_is_stroke;
	t_is_stroke = p_mark -> stroke != NULL;
	if (t_is_stroke)
		domark_stroke(p_mark -> stroke);
	
	if (p_mark -> fill != NULL)
	{
		bool t_has_pattern;
		t_has_pattern = p_mark -> fill -> style == FillTiled &&
			domark_pattern(p_mark -> fill, t_is_stroke);
		
		// OXT-Beyond: a shape is left out without the pattern that it is to have. A text is
		// in its colour then.
		if (!t_has_pattern && p_mark -> fill -> style == FillTiled && p_mark -> type != MARK_TYPE_TEXT)
		{
			CGContextRestoreGState(m_context);
			return;
		}
		
		if (!t_has_pattern)
			domark_colour(p_mark -> fill, t_is_stroke);
	}
	
	switch(p_mark -> type)
	{
		case MARK_TYPE_LINE:
			CGContextMoveToPoint(m_context, p_mark -> line . start . x + 0.5f, p_mark -> line . start . y + 0.5f);
			CGContextAddLineToPoint(m_context, p_mark -> line . end . x + 0.5f, p_mark -> line . end . y + 0.5f);
			CGContextDrawPath(m_context, kCGPathStroke);
		break;
		
		case MARK_TYPE_POLYGON:
			domark_polygon(p_mark -> polygon, t_is_stroke);
		break;
		
		// OXT-Beyond: a shape with a fillRule, which can have holes. It was not printed.
		case MARK_TYPE_PATH:
			OSX_CGContextAddPath(m_context, p_mark -> path);
			CGContextDrawPath(m_context, t_is_stroke ? kCGPathStroke : p_mark -> path . evenodd ? kCGPathEOFill : kCGPathFill);
		break;
		
		case MARK_TYPE_TEXT:
			domark_text(p_mark -> text);
		break;
		
		case MARK_TYPE_RECTANGLE:
			domark_rectangle(p_mark -> rectangle, t_is_stroke);
		break;
		
		case MARK_TYPE_ROUND_RECTANGLE:
			domark_round_rectangle(p_mark -> round_rectangle, t_is_stroke);
		break;
		
		case MARK_TYPE_ARC:
			domark_arc(p_mark -> arc, t_is_stroke);
		break;
		
		case MARK_TYPE_IMAGE:
			domark_image(p_mark -> image);
		break;
		
		case MARK_TYPE_GROUP:
			domark_group(p_mark);
		break;
		
		default:
			break;
	}
	
	CGContextRestoreGState(m_context);
}

#define SCALE 4

bool OXTQuartzMetaContext::begincomposite(const OXTRectangle &p_region, OXTGContextRef &r_context)
{
	bool t_success = true;
	
	uint4 t_scale = SCALE;
	
	OXTGContextRef t_context = nil;
	
	uint32_t t_width = p_region.width * t_scale;
	uint32_t t_height = p_region.height * t_scale;
	
	if (t_success)
		t_success = OXTGContextCreate(t_width, t_height, true, t_context);
	
	if (t_success)
	{
		OXTGContextScaleCTM(t_context, t_scale, t_scale);
		OXTGContextTranslateCTM(t_context, -(OXTGFloat)p_region.x, -(OXTGFloat)p_region.y);
		
		m_composite_context = t_context;
		m_composite_rect = p_region;
		
		r_context = m_composite_context;
	}
	else
	{
		OXTGContextRelease(t_context);
	}
	
	return t_success;
}


bool OXTQuartzMetaContext::cancompositeclear(void)
{
	return true;
}

void OXTQuartzMetaContext::endcomposite(void)
{
	OXTGImageRef t_image;
	t_image = nil;
	
	bool t_success;
	t_success = OXTGContextCopyImage(m_composite_context, t_image);
	OXTGContextRelease(m_composite_context);
	m_composite_context = nil;
	
	CGImageRef t_cgimage = nil;
	if (t_success)
		t_success = OXTGImageToCGImage(t_image, OXTGIntegerRectangleMake(0, 0, OXTGImageGetWidth(t_image), OXTGImageGetHeight(t_image)), true, t_cgimage);
	
	if (OXTOrTellScript(t_success))
	{
		CGContextDrawImage(m_context, CGRectMake(m_composite_rect . x, m_composite_rect . y, m_composite_rect . width, m_composite_rect . height), t_cgimage);
		CGImageRelease(t_cgimage);
	}
	
	OXTGImageRelease(t_image);
}
