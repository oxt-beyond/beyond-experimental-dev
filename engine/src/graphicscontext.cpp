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
#include "oxtio.h"

#include "uidc.h"
#include "util.h"
#include "objectstream.h"
#include "bitmapeffect.h"
#include "globals.h"

#include "path.h"
#include "gradient.h"

#include "graphicscontext.h"
#include "graphics.h"
#include "graphics_util.h"
#include "font.h"

#include "pathprivate.h"

////////////////////////////////////////////////////////////////////////////////

static inline OXTGBlendMode OXTBitmapEffectBlendModeToOXTGBlendMode(OXTBitmapEffectBlendMode p_blend_mode)
{
	switch(p_blend_mode)
	{
		case kOXTBitmapEffectBlendModeNormal:
			return kOXTGBlendModeSourceOver;
		case kOXTBitmapEffectBlendModeMultiply:
			return kOXTGBlendModeMultiply;
		case kOXTBitmapEffectBlendModeScreen:
			return kOXTGBlendModeScreen;
		case kOXTBitmapEffectBlendModeOverlay:
			return kOXTGBlendModeOverlay;
		case kOXTBitmapEffectBlendModeDarken:
			return kOXTGBlendModeDarken;
		case kOXTBitmapEffectBlendModeLighten:
			return kOXTGBlendModeLighten;
		case kOXTBitmapEffectBlendModeColorDodge:
			return kOXTGBlendModeColorDodge;
		case kOXTBitmapEffectBlendModeColorBurn:
			return kOXTGBlendModeColorBurn;
		case kOXTBitmapEffectBlendModeHardLight:
			return kOXTGBlendModeHardLight;
		case kOXTBitmapEffectBlendModeSoftLight:
			return kOXTGBlendModeSoftLight;
		case kOXTBitmapEffectBlendModeDifference:
			return kOXTGBlendModeDifference;
		case kOXTBitmapEffectBlendModeExclusion:
			return kOXTGBlendModeExclusion;
		case kOXTBitmapEffectBlendModeHue:
			return kOXTGBlendModeHue;
		case kOXTBitmapEffectBlendModeSaturation:
			return kOXTGBlendModeSaturation;
		case kOXTBitmapEffectBlendModeColor:
			return kOXTGBlendModeColor;
		case kOXTBitmapEffectBlendModeLuminosity:
			return kOXTGBlendModeLuminosity;
        default:
            OXTUnreachableReturn(kOXTGBlendModeSourceOver);
	}
}

static void OXTGraphicsContextAngleAndDistanceToXYOffset(int p_angle, int p_distance, OXTGFloat &r_x_offset, OXTGFloat &r_y_offset)
{
	r_x_offset = floor(0.5f + p_distance * cos(p_angle * M_PI / 180.0));
	r_y_offset = floor(0.5f + p_distance * sin(p_angle * M_PI / 180.0));
}

static inline OXTGPoint extract_gpoint_from_legacy_path_ordinates(int32_t *&p_ordinates)
{
	OXTGFloat x, y;
	x = (*p_ordinates++ >> 7) / 2.0f;
	y = (*p_ordinates++ >> 7) / 2.0f;
	return OXTGPointMake(x, y);
}

static OXTGPathRef OXTGPathFromOXTPath(OXTPath *p_path)
{
	OXTGPathRef t_gpath;
	t_gpath = NULL;
		
	if (!OXTGPathCreateMutable(t_gpath))
		return NULL;

	uindex_t t_command_cnt, t_point_cnt;
	p_path -> get_lengths(t_command_cnt, t_point_cnt);
	
	uint8_t *t_commands;
	t_commands = p_path -> get_commands();
		
	int32_t *t_ordinates;
	t_ordinates = p_path -> get_ordinates();
	
	for (uindex_t t_command_pos = 0; t_command_pos < t_command_cnt; t_command_pos++)
	{
		switch (t_commands[t_command_pos])
		{
			case PATH_COMMAND_END:
				break;
			case PATH_COMMAND_MOVE_TO:
				OXTGPathMoveTo(t_gpath, extract_gpoint_from_legacy_path_ordinates(t_ordinates));
				break;
			case PATH_COMMAND_LINE_TO:
				OXTGPathLineTo(t_gpath, extract_gpoint_from_legacy_path_ordinates(t_ordinates));
				break;
			case PATH_COMMAND_CUBIC_TO:
				OXTGPathCubicTo(t_gpath, extract_gpoint_from_legacy_path_ordinates(t_ordinates), 
							   extract_gpoint_from_legacy_path_ordinates(t_ordinates), extract_gpoint_from_legacy_path_ordinates(t_ordinates));
				break;
			case PATH_COMMAND_QUADRATIC_TO:
				OXTGPathQuadraticTo(t_gpath, extract_gpoint_from_legacy_path_ordinates(t_ordinates), extract_gpoint_from_legacy_path_ordinates(t_ordinates));
				break;
			case PATH_COMMAND_CLOSE:
				OXTGPathCloseSubpath(t_gpath);
				break;				
		}
	}
	
	return t_gpath;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTGFloatIsInteger(OXTGFloat p_float)
{
	return floorf(p_float) == p_float;
}

bool OXTGAffineTransformIsInteger(const OXTGAffineTransform &p_transform)
{
	return OXTGFloatIsInteger(p_transform.a) &&
		OXTGFloatIsInteger(p_transform.b) &&
		OXTGFloatIsInteger(p_transform.c) &&
		OXTGFloatIsInteger(p_transform.d) &&
		OXTGFloatIsInteger(p_transform.tx) &&
		OXTGFloatIsInteger(p_transform.ty);
}

//////////

void OXTGraphicsContext::init(OXTGContextRef p_context)
{
	m_gcontext = OXTGContextRetain(p_context);
	m_pattern = nil;
	m_pattern_x = 0;
	m_pattern_y = 0;
	m_background = getblack();
	m_fill_style = FillSolid;
	
	m_line_width = 0;
	m_line_style = LineSolid;
	m_cap_style = CapButt;
	m_join_style = JoinBevel;

	m_miter_limit = 0.0;

	m_dash_phase = 0.0;
	m_dash_lengths = nil;
	m_dash_count = 0;
	
	// IM-2014-06-19: [[ Bug 12557 ]] Force antialiasing if the underlying context has a non-integer transform set
	m_force_antialiasing = !OXTGAffineTransformIsInteger(OXTGContextGetDeviceTransform(p_context));
	if (m_force_antialiasing)
		OXTGContextSetShouldAntialias(p_context, true);

	OXTGContextSetFlatness(p_context, 1 / 16.0f);
}

OXTGraphicsContext::OXTGraphicsContext(OXTGContextRef p_context)
{
	init(p_context);
}

OXTGraphicsContext::OXTGraphicsContext(uint32_t p_width, uint32_t p_height, bool p_alpha)
{
	OXTGContextRef t_context;
	/* UNCHECKED */ OXTGContextCreate(p_width, p_height, p_alpha, t_context);

	init(t_context);
	OXTGContextRelease(t_context);
}

OXTGraphicsContext::OXTGraphicsContext(uint32_t p_width, uint32_t p_height, uint32_t p_stride, void *p_pixels, bool p_alpha)
{
	OXTGContextRef t_context;
	/* UNCHECKED */ OXTGContextCreateWithPixels(p_width, p_height, p_stride, p_pixels, p_alpha, t_context);

	init(t_context);
	OXTGContextRelease(t_context);
}

OXTGraphicsContext::~OXTGraphicsContext()
{
	OXTPatternRelease(m_pattern);
	OXTGContextRelease(m_gcontext);
	OXTMemoryDeleteArray(m_dash_lengths);
}

OXTContextType OXTGraphicsContext::gettype() const
{
	return CONTEXT_TYPE_SCREEN;
}

OXTGContextRef OXTGraphicsContext::getgcontextref(void) const
{
	return m_gcontext;
}

////////////////////////////////////////////////////////////////////////////////

void OXTGraphicsContext::begin(bool p_group)
{
	OXTGContextBegin(m_gcontext, p_group);
}

bool OXTGraphicsContext::begin_with_effects(OXTBitmapEffectsRef p_effects, const OXTRectangle &p_shape)
{
	OXTGBitmapEffects t_effects = OXTGBitmapEffects();

	if ((p_effects -> mask & kOXTBitmapEffectTypeColorOverlayBit) != 0)
	{
		t_effects . has_color_overlay = true;
		t_effects . color_overlay . color = p_effects -> effects[kOXTBitmapEffectTypeColorOverlay] . layer . color;
		t_effects . color_overlay . blend_mode = OXTBitmapEffectBlendModeToOXTGBlendMode((OXTBitmapEffectBlendMode) p_effects -> effects[kOXTBitmapEffectTypeColorOverlay] . layer . blend_mode);

	}
	else
		t_effects . has_color_overlay = false;
	
	if ((p_effects -> mask & kOXTBitmapEffectTypeInnerGlowBit) != 0)
	{
		t_effects . has_inner_glow = true;
		t_effects . inner_glow . color = p_effects -> effects[kOXTBitmapEffectTypeInnerGlow] . glow . color;
		t_effects . inner_glow . blend_mode = OXTBitmapEffectBlendModeToOXTGBlendMode((OXTBitmapEffectBlendMode) p_effects -> effects[kOXTBitmapEffectTypeInnerGlow] . glow . blend_mode);
		t_effects . inner_glow . size = (OXTGFloat) p_effects -> effects[kOXTBitmapEffectTypeInnerGlow] . glow . size;
		t_effects . inner_glow . spread = (OXTGFloat) p_effects -> effects[kOXTBitmapEffectTypeInnerGlow] . glow . spread / 255.0f;
		t_effects . inner_glow . inverted = p_effects -> effects[kOXTBitmapEffectTypeInnerGlow] . glow . source == kOXTBitmapEffectSourceEdge;
	}
	else
		t_effects . has_inner_glow = false;

	if ((p_effects -> mask & kOXTBitmapEffectTypeInnerShadowBit) != 0)
	{
		t_effects . has_inner_shadow = true;
		t_effects . inner_shadow . color = p_effects -> effects[kOXTBitmapEffectTypeInnerShadow] . shadow . color;
		t_effects . inner_shadow . blend_mode = OXTBitmapEffectBlendModeToOXTGBlendMode((OXTBitmapEffectBlendMode) p_effects -> effects[kOXTBitmapEffectTypeInnerShadow] . shadow . blend_mode);
		t_effects . inner_shadow . size = (OXTGFloat) p_effects -> effects[kOXTBitmapEffectTypeInnerShadow] . shadow . size;
		t_effects . inner_shadow . spread = (OXTGFloat) p_effects -> effects[kOXTBitmapEffectTypeInnerShadow] . shadow . spread / 255.0f;
		
		OXTGFloat t_x_offset, t_y_offset;
		OXTGraphicsContextAngleAndDistanceToXYOffset(p_effects -> effects[kOXTBitmapEffectTypeInnerShadow] . shadow . angle, p_effects -> effects[kOXTBitmapEffectTypeInnerShadow] . shadow . distance,
													t_x_offset, t_y_offset);
		t_effects . inner_shadow . x_offset = t_x_offset;
		t_effects . inner_shadow . y_offset = t_y_offset;
	}
	else
		t_effects . has_inner_shadow = false;	
	
	if ((p_effects -> mask & kOXTBitmapEffectTypeOuterGlowBit) != 0)
	{
		t_effects . has_outer_glow = true;
		t_effects . outer_glow . color = p_effects -> effects[kOXTBitmapEffectTypeOuterGlow] . glow . color;
		t_effects . outer_glow . blend_mode = OXTBitmapEffectBlendModeToOXTGBlendMode((OXTBitmapEffectBlendMode) p_effects -> effects[kOXTBitmapEffectTypeOuterGlow] . glow . blend_mode);
		t_effects . outer_glow . size = (OXTGFloat) p_effects -> effects[kOXTBitmapEffectTypeOuterGlow] . glow . size;
		t_effects . outer_glow . spread = (OXTGFloat) p_effects -> effects[kOXTBitmapEffectTypeOuterGlow] . glow . spread / 255.0f;
	}
	else
		t_effects . has_outer_glow = false;
	
	if ((p_effects -> mask & kOXTBitmapEffectTypeDropShadowBit) != 0)
	{
		t_effects . has_drop_shadow = true;
		t_effects . drop_shadow . color = p_effects -> effects[kOXTBitmapEffectTypeDropShadow] . shadow . color;
		t_effects . drop_shadow . blend_mode = OXTBitmapEffectBlendModeToOXTGBlendMode((OXTBitmapEffectBlendMode) p_effects -> effects[kOXTBitmapEffectTypeDropShadow] . shadow . blend_mode);
		t_effects . drop_shadow . size = (OXTGFloat) p_effects -> effects[kOXTBitmapEffectTypeDropShadow] . shadow . size;
		t_effects . drop_shadow . spread = (OXTGFloat) p_effects -> effects[kOXTBitmapEffectTypeDropShadow] . shadow . spread / 255.0f;
		
		OXTGFloat t_x_offset, t_y_offset;
		OXTGraphicsContextAngleAndDistanceToXYOffset(p_effects -> effects[kOXTBitmapEffectTypeDropShadow] . shadow . angle, p_effects -> effects[kOXTBitmapEffectTypeDropShadow] . shadow . distance,
													t_x_offset, t_y_offset);
		t_effects . drop_shadow . x_offset = t_x_offset;
		t_effects . drop_shadow . y_offset = t_y_offset;
		t_effects . drop_shadow . knockout = p_effects -> effects[kOXTBitmapEffectTypeDropShadow] . shadow . knockout;
	}
	else
		t_effects . has_drop_shadow = false;
	
	OXTGContextBeginWithEffects(m_gcontext, OXTGRectangleMake(p_shape . x, p_shape . y, p_shape . width, p_shape . height), t_effects);
	return true;
}

void OXTGraphicsContext::end()
{
	OXTGContextEnd(m_gcontext);
}

////////////////////////////////////////////////////////////////////////////////

void OXTGraphicsContext::setprintmode(void)
{
}

bool OXTGraphicsContext::changeopaque(bool p_value)
{
	return true;
}

void OXTGraphicsContext::save()
{
	OXTGContextSave(m_gcontext);
}

void OXTGraphicsContext::restore()
{
	OXTGContextRestore(m_gcontext);
}

void OXTGraphicsContext::cliprect(const OXTRectangle &p_rect)
{
	OXTGContextClipToRect(m_gcontext, OXTRectangleToOXTGRectangle(p_rect));
}

void OXTGraphicsContext::setclip(const OXTRectangle& p_clip)
{
	// IM-2013-09-03: [[ RefactorGraphics ]] use OXTGContextSetClipToRect to replace current
	// clipping rect with p_clip (consistent with old OXTContext::setclip functionality)
    // MW-2014-06-19: [[ Bug 12557 ]] Round clip up to device pixel boundaries to stop compositing error accumulation on fringes.
    OXTGRectangle t_rect;
    t_rect = OXTRectangleToOXTGRectangle(p_clip);
    
    OXTGAffineTransform t_device_transform;
    t_device_transform = OXTGContextGetDeviceTransform(m_gcontext);
    
    OXTGRectangle t_device_rect;
    t_device_rect = OXTGRectangleApplyAffineTransform(t_rect, t_device_transform);
    
    OXTGRectangle t_pixel_device_rect;
    t_pixel_device_rect . origin . x = floorf(t_device_rect . origin . x);
    t_pixel_device_rect . origin . y = floorf(t_device_rect . origin . y);
    t_pixel_device_rect . size . width = ceilf(t_device_rect . origin . x + t_device_rect . size . width) - t_pixel_device_rect . origin . x;
    t_pixel_device_rect . size . height = ceilf(t_device_rect . origin . y + t_device_rect . size . height) - t_pixel_device_rect . origin . y;
    
    OXTGRectangle t_pixel_rect;
    t_pixel_rect = OXTGRectangleApplyAffineTransform(t_pixel_device_rect, OXTGAffineTransformInvert(t_device_transform));
    
	OXTGContextSetClipToRect(m_gcontext, t_pixel_rect);
}

OXTRectangle OXTGraphicsContext::getclip(void) const
{
	return OXTGRectangleGetIntegerBounds(OXTGContextGetClipBounds(m_gcontext));
}

void OXTGraphicsContext::clearclip(void)
{
}

void OXTGraphicsContext::setorigin(int2 x, int2 y)
{
	OXTGContextTranslateCTM(m_gcontext, 1.0f * x, 1.0f * y);
}

void OXTGraphicsContext::setquality(uint1 p_quality)
{
	if (!m_force_antialiasing)
		OXTGContextSetShouldAntialias(m_gcontext, p_quality == QUALITY_SMOOTH);
}

void OXTGraphicsContext::setfunction(uint1 p_function)
{
	m_function = p_function;
	OXTGBlendMode t_blend_mode;
	t_blend_mode = kOXTGBlendModeSourceOver;
	switch (p_function)
	{
		case GXblendClear:
        case GXclear:
			t_blend_mode = kOXTGBlendModeClear;
			break;
		case GXblendSrcOver:
		case GXcopy:
			t_blend_mode = kOXTGBlendModeSourceOver;
			break;
		case GXblendDstOver:
			t_blend_mode = kOXTGBlendModeDestinationOver;
			break;
		case GXblendSrcIn:
			t_blend_mode = kOXTGBlendModeSourceIn;
			break;
		case GXblendDstIn:
			t_blend_mode = kOXTGBlendModeDestinationIn;
			break;
		case GXblendSrcOut:
			t_blend_mode = kOXTGBlendModeSourceOut;
			break;
		case GXblendDstOut:
			t_blend_mode = kOXTGBlendModeDestinationOut;
			break;
		case GXblendSrcAtop:
			t_blend_mode = kOXTGBlendModeSourceAtop;
			break;
		case GXblendDstAtop:
			t_blend_mode = kOXTGBlendModeDestinationAtop;
			break;
		case GXblendXor:
        case GXxor:
			t_blend_mode = kOXTGBlendModeXor;
			break;
		case GXblendPlus:
			t_blend_mode = kOXTGBlendModePlusLighter;
			break;
		case GXblendMultiply:
			t_blend_mode = kOXTGBlendModeMultiply;
			break;
		case GXblendScreen:
			t_blend_mode = kOXTGBlendModeScreen;
			break;
		case GXblendOverlay:
			t_blend_mode = kOXTGBlendModeOverlay;
			break;
		case GXblendDarken:
			t_blend_mode = kOXTGBlendModeDarken;
			break;
		case GXblendLighten:
			t_blend_mode = kOXTGBlendModeLighten;
			break;
		case GXblendDodge:
			t_blend_mode = kOXTGBlendModeColorDodge;
			break;
		case GXblendBurn:
			t_blend_mode = kOXTGBlendModeColorBurn;
			break;
		case GXblendHardLight:
			t_blend_mode = kOXTGBlendModeHardLight;
			break;
		case GXblendSoftLight:
			t_blend_mode = kOXTGBlendModeSoftLight;
			break;
		case GXblendDifference:
			t_blend_mode = kOXTGBlendModeDifference;
			break;
		case GXblendExclusion:
			t_blend_mode = kOXTGBlendModeExclusion;
			break;
			
        // Legacy blend modes with no equivalent in Skia
            
		case GXand:
			t_blend_mode = kOXTGBlendModeLegacyAnd;
			break;
		case GXandReverse:
			t_blend_mode = kOXTGBlendModeLegacyAndReverse;
			break;
		case GXandInverted:
			t_blend_mode = kOXTGBlendModeLegacyInverted;
			break;
		case GXnoop:
			t_blend_mode = kOXTGBlendModeLegacyNoop;
			break;
		case GXor:
			t_blend_mode = kOXTGBlendModeLegacyOr;
			break;
		case GXnor:
			t_blend_mode = kOXTGBlendModeLegacyNor;
			break;
		case GXequiv:
			t_blend_mode = kOXTGBlendModeLegacyEquiv;
			break;
		case GXinvert:
			t_blend_mode = kOXTGBlendModeLegacyInvert;
			break;
		case GXorReverse:
			t_blend_mode = kOXTGBlendModeLegacyOrReverse;
			break;
		case GXcopyInverted:
			t_blend_mode = kOXTGBlendModeLegacyCopyInverted;
			break;
		case GXorInverted:
			t_blend_mode = kOXTGBlendModeLegacyOrInverted;
			break;
		case GXnand:
			t_blend_mode = kOXTGBlendModeLegacyNand;
			break;
		case GXset:
			t_blend_mode = kOXTGBlendModeLegacySet;
			break;
		case GXblend:
			t_blend_mode = kOXTGBlendModeLegacyBlend;
			break;
		case GXaddpin:
			t_blend_mode = kOXTGBlendModeLegacyAddPin;
			break;
		case GXaddOver:
			t_blend_mode = kOXTGBlendModeLegacyAddOver;
			break;
		case GXsubPin:
			t_blend_mode = kOXTGBlendModeLegacySubPin;
			break;
		case GXtransparent:
			t_blend_mode = kOXTGBlendModeLegacyTransparent;
			break;
		case GXaddMax:
			t_blend_mode = kOXTGBlendModeLegacyAdMax;
			break;
		case GXsubOver:
			t_blend_mode = kOXTGBlendModeLegacySubOver;
			break;
		case GXaddMin:
			t_blend_mode = kOXTGBlendModeLegacyAdMin;
			break;
		case GXblendSrc:
			t_blend_mode = kOXTGBlendModeLegacyBlendSource;
			break;
		case GXblendDst:
			t_blend_mode = kOXTGBlendModeLegacyBlendDestination;
			break;
			
	}
	OXTGContextSetBlendMode(m_gcontext, t_blend_mode);
}

uint1 OXTGraphicsContext::getfunction(void)
{
	return m_function;
}

void OXTGraphicsContext::setopacity(uint1 p_opacity)
{
	m_opacity = p_opacity;
	OXTGContextSetOpacity(m_gcontext, p_opacity / 255.0f);
}

uint1 OXTGraphicsContext::getopacity(void)
{
	/* TODO */
	return m_opacity;
}

////////////////////////////////////////////////////////////////////////////////

void OXTGraphicsContext::setforeground(const OXTColor& c)
{
	OXTGContextSetFillRGBAColor(m_gcontext, (c . red >> 8) / 255.0f, (c . green >> 8) / 255.0f, (c . blue >> 8) / 255.0f, 1.0f);
	OXTGContextSetStrokeRGBAColor(m_gcontext, (c . red >> 8) / 255.0f, (c . green >> 8) / 255.0f, (c . blue >> 8) / 255.0f, 1.0f);
}

void OXTGraphicsContext::setbackground(const OXTColor& c)
{
	m_background = c;
}

void OXTGraphicsContext::setdashes(uint16_t p_offset, const uint8_t *p_dashes, uint16_t p_length)
{
	OXTMemoryDeleteArray(m_dash_lengths);
	m_dash_lengths = nil;
	m_dash_count = 0;
	m_dash_phase = (OXTGFloat)p_offset;
	
	if (p_length > 0)
	{
		m_dash_count = p_length;
		/* UNCHECKED */ OXTMemoryNewArray(m_dash_count, m_dash_lengths);
		for (uint32_t i = 0; i < m_dash_count; i++)
		{
			// MM-2014-01-21: [[ Bug 11695 ]] Fudge a dash length of 0 to 0.01 - was used previoulsy as start/end cap.
			if (p_dashes[i] == 0)
				m_dash_lengths[i] = (OXTGFloat) (p_dashes[i] + 0.01f);
			else
				m_dash_lengths[i] = (OXTGFloat) p_dashes[i];
		}
	}
	
	if (m_line_style != LineSolid)
		OXTGContextSetStrokeDashes(m_gcontext, m_dash_phase, m_dash_lengths, m_dash_count);
}

void OXTGraphicsContext::setfillstyle(uint2 style, OXTPatternRef p, int2 x, int2 y)
{
	OXTPatternRelease(m_pattern);
	m_pattern = nil;
	
	// MM-2013-09-30: [[ Bug 11221 ]] Retain the fill style (and return in getfillstyle). Breaks backpatterns in fields otherwise.
	m_fill_style = style;

	// MW-2014-03-11: [[ Bug 11704 ]] Make sure we set both fill and stroke paints.
	if (style == FillTiled && p != NULL)
	{
		OXTGImageRef t_image;
		OXTGAffineTransform t_transform;
		
		// IM-2014-05-13: [[ HiResPatterns ]] Update pattern access to use lock function
		if (OXTPatternLockForContextTransform(p, OXTGContextGetDeviceTransform(m_gcontext), t_image, t_transform))
		{
			t_transform = OXTGAffineTransformPreTranslate(t_transform, x, y);
			// IM-2014-05-21: [[ HiResPatterns ]] Use the pattern filter value
			OXTGImageFilter t_filter;
			/* UNCHECKED */ OXTPatternGetFilter(p, t_filter);
			
			// MM-2014-01-27: [[ UpdateImageFilters ]] Updated to use new libgraphics image filter types (was nearest).
			OXTGContextSetFillPattern(m_gcontext, t_image, t_transform, t_filter);
			OXTGContextSetStrokePattern(m_gcontext, t_image, t_transform, t_filter);
			
			OXTPatternUnlock(p, t_image);
		}
		
		m_pattern = OXTPatternRetain(p);
		m_pattern_x = x;
		m_pattern_y = y;
	}
	else if (style == FillStippled || style == FillOpaqueStippled)
	{
		OXTGContextSetFillPaintStyle(m_gcontext, kOXTGPaintStyleStippled);
		OXTGContextSetStrokePaintStyle(m_gcontext, kOXTGPaintStyleStippled);
	}
	else
	{
		OXTGContextSetFillPaintStyle(m_gcontext, kOXTGPaintStyleOpaque);
		OXTGContextSetStrokePaintStyle(m_gcontext, kOXTGPaintStyleOpaque);
	}
}

void OXTGraphicsContext::getfillstyle(uint2& style, OXTPatternRef& p, int2& x, int2& y)
{
	style = m_fill_style;
	p = m_pattern;
	x = m_pattern_x;
	y = m_pattern_y;
}

void OXTGraphicsContext::setlineatts(uint2 linesize, uint2 linestyle, uint2 capstyle, uint2 joinstyle)
{
	// MM-2014-01-21: [[ Bug 11671 ]]
	if (capstyle & NoStartCap)
		capstyle = capstyle ^ NoStartCap;
	if (capstyle & NoEndCap)
		capstyle = capstyle ^ NoEndCap;	
	
	// IM-2013-09-03: [[ RefactorGraphics ]] track the current linewidth setting
	m_line_width = linesize;
	m_line_style = linestyle;
	m_cap_style = capstyle;
	m_join_style = joinstyle;
	
	OXTGContextSetStrokeWidth(m_gcontext, (OXTGFloat) linesize);
	
	switch (capstyle)
	{
		case CapButt:
			OXTGContextSetStrokeCapStyle(m_gcontext, kOXTGCapStyleButt);
			break;
		case CapRound:
			OXTGContextSetStrokeCapStyle(m_gcontext, kOXTGCapStyleRound);
			break;
		case CapProjecting:
			OXTGContextSetStrokeCapStyle(m_gcontext, kOXTGCapStyleSquare);
			break;
	}
	
	switch (linestyle)
	{
		case LineSolid:
			OXTGContextSetStrokeDashes(m_gcontext, 0, nil, 0);
			break;

		case LineOnOffDash:
			OXTGContextSetStrokeDashes(m_gcontext, m_dash_phase, m_dash_lengths, m_dash_count);
			break;

		case LineDoubleDash:
		{
			break;
		}
	}
	
	
	switch (joinstyle)
	{
		case JoinRound:
			OXTGContextSetStrokeJoinStyle(m_gcontext, kOXTGJoinStyleRound);
			break;
		case JoinMiter:
			OXTGContextSetStrokeJoinStyle(m_gcontext, kOXTGJoinStyleMiter);
			break;
		case JoinBevel:
			OXTGContextSetStrokeJoinStyle(m_gcontext, kOXTGJoinStyleBevel);
			break;
	}	
}

void OXTGraphicsContext::getlineatts(uint2& linesize, uint2& linestyle, uint2& capstyle, uint2& joinstyle)
{
	linesize = m_line_width;
	linestyle = m_line_style;
	capstyle = m_cap_style;
	joinstyle = m_join_style;
}

void OXTGraphicsContext::setmiterlimit(real8 p_limit)
{
	m_miter_limit = p_limit;

	OXTGContextSetStrokeMiterLimit(m_gcontext, (OXTGFloat) p_limit);
}

void OXTGraphicsContext::getmiterlimit(real8 &r_limit)
{
	r_limit = m_miter_limit;
}

void OXTGraphicsContext::setgradient(OXTGradientFill *p_gradient)
{
	// MM-2013-10-32: [[ Bug 11367 ]] Added check to make sure ramp lenght isn't 0. Was causing issues with gradient inspector.
	if (p_gradient != NULL && p_gradient -> kind != kOXTGradientKindNone && p_gradient -> ramp_length != 0)
	{	
		OXTGGradientFunction t_function;
		t_function = kOXTGGradientFunctionLinear;
		switch (p_gradient -> kind)
		{
			case kOXTGradientKindLinear:
				t_function = kOXTGGradientFunctionLinear;
				break;
			case kOXTGradientKindRadial:
				t_function = kOXTGGradientFunctionRadial;
				break;
			case kOXTGradientKindConical:
				t_function = kOXTGGradientFunctionSweep;
				break;
			case kOXTGradientKindDiamond:
				t_function = kOXTGLegacyGradientDiamond;
				break;
			case kOXTGradientKindSpiral:
				t_function = kOXTGLegacyGradientSpiral;
				break;
			case kOXTGradientKindXY:
				t_function = kOXTGLegacyGradientXY;
				break;
			case kOXTGradientKindSqrtXY:
				t_function = kOXTGLegacyGradientSqrtXY;
				break;
		}
		
        // MM-2014-01-27: [[ UpdateImageFilters ]] Updated to use new libgraphics image filter types.
		OXTGImageFilter t_filter;
		t_filter = kOXTGImageFilterNone;
		switch (p_gradient -> quality)
		{
			case kOXTGradientQualityNormal:
				t_filter = kOXTGImageFilterNone;
				break;
			case kOXTGradientQualityGood:
				t_filter = kOXTGImageFilterMedium;
				break;
		}
		
		/* UNCHECKED */ OXTAutoPointer<OXTGFloat[]> t_stops =
			new OXTGFloat[p_gradient->ramp_length]();
		/* UNCHECKED */ OXTAutoPointer<OXTGColor[]> t_colors =
			new OXTGColor[p_gradient->ramp_length]();
		for (uint32_t i = 0; i < p_gradient -> ramp_length; i++)
		{
			t_stops[i] = (OXTGFloat) p_gradient -> ramp[i] . offset / STOP_INT_MAX;
			t_colors[i] = p_gradient -> ramp[i] . color;
		}
						
		OXTGAffineTransform t_transform;
		t_transform . a = p_gradient -> primary . x - p_gradient -> origin . x;
		t_transform . b = p_gradient -> primary . y - p_gradient -> origin . y;
		t_transform . c = p_gradient -> secondary . x - p_gradient -> origin . x;
		t_transform . d = p_gradient -> secondary . y - p_gradient -> origin . y;
		t_transform . tx = p_gradient -> origin . x;
		t_transform . ty = p_gradient -> origin . y;

		OXTGContextSetFillGradient(m_gcontext, t_function, t_stops.Get(), t_colors.Get(), p_gradient -> ramp_length, p_gradient -> mirror, p_gradient -> wrap, p_gradient -> repeat, t_transform, t_filter);
		OXTGContextSetStrokeGradient(m_gcontext, t_function, t_stops.Get(), t_colors.Get(), p_gradient -> ramp_length, p_gradient -> mirror, p_gradient -> wrap, p_gradient -> repeat, t_transform, t_filter);
	}
}

////////////////////////////////////////////////////////////////////////////////
// MM-2013-11-06: [[ Bug 11389 ]] Add legacy drawing functions for rounded rects and arcs.

static void add_legacy_move_to(OXTGContextRef p_gcontext, int4 x, int4 y)
{
	OXTGContextMoveTo(p_gcontext, OXTGPointMake(x / 2.0f, y / 2.0f));
}

static void add_legacy_line_to(OXTGContextRef p_gcontext, int4 x, int4 y)
{
	OXTGContextLineTo(p_gcontext, OXTGPointMake(x / 2.0f, y / 2.0f));
}

static void add_legacy_cubic_to(OXTGContextRef p_gcontext, int4 ax, int4 ay, int4 bx, int4 by, int4 x, int4 y)
{
	OXTGContextCubicTo(p_gcontext, OXTGPointMake(ax / 2.0f, ay / 2.0f), OXTGPointMake(bx / 2.0f, by / 2.0f), OXTGPointMake(x / 2.0f, y / 2.0f));
}

static void add_legacy_arc_to(OXTGContextRef p_gcontext, int4 cx, int4 cy, int4 hr, int4 vr, int4 s, int4 e, bool first)
{
	int4 hk, vk;
	
	if (e - s == 90)
	{
		hk = hr * 36195 / 65536;
		vk = vr * 36195 / 65536;
	}
	else
	{
		double h = tan(M_PI * (e - s) / 720.0);
		hk = int4(4.0 * h * hr / 3.0);
		vk = int4(4.0 * h * vr / 3.0);
	}
	
	double ca, sa;
	double cb, sb;
	
	ca = cos(M_PI * s / 180);
	sa = sin(M_PI * s / 180);
	
	cb = cos(M_PI * e / 180);
	sb = sin(M_PI * e / 180);
	
	if (first)
		add_legacy_move_to(p_gcontext, int4(cx + hr * ca), int4(cy - vr * sa));
	
	add_legacy_cubic_to(p_gcontext, int4(cx + hr * ca - hk * sa), int4(cy - vr * sa - vk * ca), int4(cx + hr * cb + hk * sb), int4(cy - vr * sb + vk * cb), int4(cx + hr * cb), int4(cy - vr * sb));	
}

static void add_legacy_rounded_rectangle(OXTGContextRef p_gcontext, const OXTGRectangle& p_rect, OXTGFloat p_radius)
{
	int4 x, y;
	x = (int4)(p_rect . origin . x * 2);
	y = (int4)(p_rect . origin . y * 2);
	
	int4 aw, ah;
	aw = (int4)(p_rect . size . width * 2);
	ah = (int4)(p_rect . size . height * 2);
	
	int4 hr, vr;
	hr = OXTU_min(aw / 2, (int4)(p_radius * 2));
	vr = OXTU_min(ah / 2, (int4)(p_radius * 2));
	
	int4 h, v;
	h = aw - hr * 2;
	v = ah - vr * 2;
	
	int4 l, t, r, b;
	l = x + hr;
	t = y + vr;
	r = x + hr + h;
	b = y + vr + v;	
	
	int4 hk, vk;
	hk = signed(hr * 36195 / 65536);
	vk = signed(vr * 36195 / 65536);
	
	add_legacy_move_to(p_gcontext, r, t - vr);
	add_legacy_cubic_to(p_gcontext, r + hk, t - vr, r + hr, t - vk, r + hr, t);
	add_legacy_line_to(p_gcontext, r + hr, b);
	add_legacy_cubic_to(p_gcontext, r + hr, b + vk, r + hk, b + vr, r, b + vr);
	add_legacy_line_to(p_gcontext, l, b + vr);
	add_legacy_cubic_to(p_gcontext, l - hk, b + vr, l - hr, b + vk, l - hr, b);
	add_legacy_line_to(p_gcontext, l - hr, t);
	add_legacy_cubic_to(p_gcontext, l - hr, t - vk, l - hk, t - vr, l, t - vr);
	
	OXTGContextCloseSubpath(p_gcontext);
}

static void add_legacy_arc(OXTGContextRef p_gcontext, const OXTGRectangle& p_rect, uint2 p_start, uint2 p_angle, bool adjust)
{
	if (p_rect . size . width == 0.0f || p_rect . size . height == 0.0f)
		return;
	
	if (p_angle == 0)
		return;
	
	if (p_angle > 360)
		p_angle = 360;
	
	bool closed = (p_angle == 360);
	
	p_start = p_start % 360;
	
	int4 cx, cy, hr, vr;
	cx = (int4)(p_rect . origin . x * 2 + p_rect . size . width);
	cy = (int4)(p_rect . origin . y * 2 + p_rect . size . height);
	hr = (int4)p_rect . size . width;
	vr = (int4)p_rect . size . height;
	
	if (adjust)
		hr -= 1, vr -= 1;
	
	bool t_first = true;
	int4 t_delta;
	
	while(p_angle > 0)
	{
		t_delta = OXTU_min(90 - p_start % 90, p_angle);
		p_angle -= t_delta;
		add_legacy_arc_to(p_gcontext, cx, cy, hr, vr, p_start, p_start + t_delta, t_first);
		p_start += t_delta;
		t_first = false;
	}
	if (closed)
		OXTGContextCloseSubpath(p_gcontext);
}

static void add_legacy_segment(OXTGContextRef p_gcontext, const OXTGRectangle& p_rect, uint2 p_start, uint2 p_angle, bool adjust)
{
	if (p_rect . size . width == 0.0f || p_rect . size . height == 0.0f)
		return;
	
	if (p_angle == 0)
		return;
		
	if (p_angle > 360)
		p_angle = 360;
	
	p_start = p_start % 360;
	
	int4 cx, cy, hr, vr;
	cx = (int4)(p_rect . origin . x * 2 + p_rect . size . width);
	cy = (int4)(p_rect . origin . y * 2 + p_rect . size . height);
	hr = (int4)p_rect . size . width;
	vr = (int4)p_rect . size . height;	
	
	if (adjust)
		hr -= 1, vr -= 1;
	
	bool t_first = true;
	int4 t_delta;
	
	while(p_angle > 0)
	{
		t_delta = OXTU_min(90 - p_start % 90, p_angle);
		p_angle -= t_delta;
		add_legacy_arc_to(p_gcontext, cx, cy, hr, vr, p_start, p_start + t_delta, t_first);
		p_start += t_delta;
		t_first = false;
	}
	add_legacy_line_to(p_gcontext, cx, cy);
	OXTGContextCloseSubpath(p_gcontext);
}

////////////////////////////////////////////////////////////////////////////////

void OXTGraphicsContext::drawline(int2 x1, int2 y1, int2 x2, int2 y2)
{
	// MM-2013-11-14: [[ Bug 11457 ]] Adjust lines and polygons to make sure antialiased lines don't draw across pixels.
	OXTGPoint t_start;
	t_start . x = (OXTGFloat) x1 + 0.5f;
	t_start . y = (OXTGFloat) y1 + 0.5f;
	
	OXTGPoint t_finish;
	t_finish . x = (OXTGFloat) x2 + 0.5f;
	t_finish . y = (OXTGFloat) y2 + 0.5f;
	
	OXTGContextBeginPath(m_gcontext);
	OXTGContextAddLine(m_gcontext, t_start, t_finish);	
	OXTGContextStroke(m_gcontext);
}

void OXTGraphicsContext::drawlines(OXTPoint *points, uint2 npoints, bool p_closed)
{
	// MM-2013-11-21: [[ Bug 11395 ]] When only 1 point is passed, assume we are drawing a dot.
	if (npoints == 1)
	{
		// MM-2013-11-25: [[ Bug 11395 ]] For consitency with previous versions, make sure the dot has square edges.
		OXTGContextSave(m_gcontext);		
		OXTGContextSetStrokeJoinStyle(m_gcontext, kOXTGJoinStyleMiter);
		OXTGContextSetStrokeCapStyle(m_gcontext, kOXTGCapStyleButt);
		OXTGContextSetStrokeMiterLimit(m_gcontext, 4.0f);
		
		OXTGContextBeginPath(m_gcontext);
		OXTGContextAddDot(m_gcontext, OXTPointToOXTGPoint(points[0], 0.5f));
		OXTGContextStroke(m_gcontext);
		
		OXTGContextRestore(m_gcontext);
	}
	else
	{	
		// MM-2013-11-14: [[ Bug 11457 ]] Adjust lines and polygons to make sure antialiased lines don't draw across pixels.	
		/* UNCHECKED */ OXTAutoPointer<OXTGPoint[]> t_points =
			new OXTGPoint[npoints]();
		for (uint32_t i = 0; i < npoints; i++)
			t_points[i] = OXTPointToOXTGPoint(points[i], 0.5f);
		
		OXTGContextBeginPath(m_gcontext);
		if (p_closed)
			OXTGContextAddPolygon(m_gcontext, t_points.Get(), npoints);
		else
			OXTGContextAddPolyline(m_gcontext, t_points.Get(), npoints);
		OXTGContextStroke(m_gcontext);
	}
}

void OXTGraphicsContext::fillpolygon(OXTPoint *points, uint2 npoints)
{
	// MM-2013-11-26: [[ Bug 11501 ]] Adjust lines and polygons to make sure antialiased lines don't draw across pixels.
	//  Here the adjust is 0.25 - not the same path as draw lines but appears to solve the issue where the fill interfers with the stroke.
	/* UNCHECKED */ OXTAutoPointer<OXTGPoint[]> t_points =
		new OXTGPoint[npoints]();
	for (uint32_t i = 0; i < npoints; i++)
		t_points[i] = OXTPointToOXTGPoint(points[i], 0.25f);
	
	OXTGContextBeginPath(m_gcontext);
	OXTGContextAddPolygon(m_gcontext, t_points.Get(), npoints);
	OXTGContextFill(m_gcontext);
}

static OXTGRectangle OXTGRectangleInset(const OXTGRectangle &p_rect, OXTGFloat p_inset)
{
	OXTGRectangle t_rect;
	t_rect = OXTGRectangleMake(p_rect.origin.x + p_inset, p_rect.origin.y + p_inset, p_rect.size.width - (p_inset * 2.0), p_rect.size.height - (p_inset * 2.0));
	
	if (t_rect.size.width < 0.0)
		t_rect.size.width = 0.0;
	if (t_rect.size.height < 0.0)
		t_rect.size.height = 0.0;
	
	return t_rect;
}

void OXTGraphicsContext::drawarc(const OXTRectangle& rect, uint2 start, uint2 angle, bool inside)
{	
	OXTGRectangle t_rect = OXTRectangleToOXTGRectangle(rect);	
	OXTGFloat t_adjustment;
	if (m_line_width == 0.0f || inside)
		t_adjustment = (m_line_width == 0.0f ? 0.5f : m_line_width / 2.0f);
	else
		t_adjustment = 0.0f;	
	t_rect = OXTGRectangleInset(t_rect, t_adjustment);
	
	OXTGContextBeginPath(m_gcontext);
	add_legacy_arc(m_gcontext, t_rect, start, angle, false);
	OXTGContextStroke(m_gcontext);
}

void OXTGraphicsContext::fillarc(const OXTRectangle& rect, uint2 start, uint2 angle, bool inside)
{	
	// MM-2013-11-14: [[ Bug 11426 ]] Make sure we take account line width when filling arcs with a border.
	OXTGRectangle t_rect = OXTRectangleToOXTGRectangle(rect);	
	OXTGFloat t_adjustment;
	if (inside)
		t_adjustment = (m_line_width == 0.0f ? 0.5f : m_line_width / 2.0f);
	else
		t_adjustment = 0.0f;	
	t_rect = OXTGRectangleInset(t_rect, t_adjustment);	
	
	OXTGContextBeginPath(m_gcontext);
	// MM-2013-11-19: [[ Bug 11469 ]] Fill as a segment rather than an arc to make sure path is closed properly.
	add_legacy_segment(m_gcontext, t_rect, start, angle, false);
	OXTGContextFill(m_gcontext);
}

void OXTGraphicsContext::drawsegment(const OXTRectangle& rect, uint2 start, uint2 angle, bool inside)
{	
	OXTGRectangle t_rect = OXTRectangleToOXTGRectangle(rect);	
	OXTGFloat t_adjustment;
	if (m_line_width == 0.0f || inside)
		t_adjustment = (m_line_width == 0.0f ? 0.5f : m_line_width / 2.0f);
	else
		t_adjustment = 0.0f;	
	t_rect = OXTGRectangleInset(t_rect, t_adjustment);	
	
	OXTGContextBeginPath(m_gcontext);
	add_legacy_segment(m_gcontext, t_rect, start, angle, false);
	OXTGContextStroke(m_gcontext);
}

void OXTGraphicsContext::drawsegments(OXTLineSegment *segments, uint2 nsegs)
{
	OXTGContextBeginPath(m_gcontext);
	for (uint32_t i = 0; i < nsegs; i++)
	{
		OXTGPoint t_point;
		t_point . x = (OXTGFloat) segments[i] . x1;
		t_point . y = (OXTGFloat) segments[i] . y1;
		OXTGContextMoveTo(m_gcontext, t_point);		
		t_point . x = (OXTGFloat) segments[i] . x2;
		t_point . y = (OXTGFloat) segments[i] . y2;
		OXTGContextLineTo(m_gcontext, t_point);		
	}
	OXTGContextStroke(m_gcontext);
}

void OXTGraphicsContext::drawrect(const OXTRectangle& rect, bool inside)
{
	OXTGRectangle t_rect = OXTRectangleToOXTGRectangle(rect);
	
	OXTGFloat t_adjustment;
	if (m_line_width == 0.0f || inside)
		t_adjustment = (m_line_width == 0.0f ? 0.5f : m_line_width / 2.0f);
	else
		t_adjustment = 0.0f;
	
	t_rect = OXTGRectangleInset(t_rect, t_adjustment);
	
	OXTGContextBeginPath(m_gcontext);
	OXTGContextAddRectangle(m_gcontext, t_rect);
	OXTGContextStroke(m_gcontext);
}

void OXTGraphicsContext::fillrect(const OXTRectangle& rect, bool inside)
{
	// MM-2013-11-14: [[ Bug 11426 ]] Make sure we take account line width when filling rects with a border.
	OXTGRectangle t_rect = OXTRectangleToOXTGRectangle(rect);	
	OXTGFloat t_adjustment;
	if (inside)
		t_adjustment = (m_line_width == 0.0f ? 0.5f : m_line_width / 2.0f);
	else
		t_adjustment = 0.0f;	
	t_rect = OXTGRectangleInset(t_rect, t_adjustment);
	
	OXTGContextBeginPath(m_gcontext);
	OXTGContextAddRectangle(m_gcontext, t_rect);
	OXTGContextFill(m_gcontext);
}

void OXTGraphicsContext::fillrects(OXTRectangle *rects, uint2 nrects)
{
	OXTGContextBeginPath(m_gcontext);
	for (uint2 i = 0; i < nrects; i++)
		OXTGContextAddRectangle(m_gcontext, OXTRectangleToOXTGRectangle(rects[i]));
	OXTGContextFill(m_gcontext);
}

void OXTGraphicsContext::drawroundrect(const OXTRectangle& rect, uint2 radius, bool inside)
{
	OXTGRectangle t_rect = OXTRectangleToOXTGRectangle(rect);
	
	OXTGFloat t_adjustment;
	if (m_line_width == 0.0f || inside)
		t_adjustment = (m_line_width == 0.0f ? 0.5f : m_line_width / 2.0f);
	else
		t_adjustment = 0.0f;
	
	t_rect = OXTGRectangleInset(t_rect, t_adjustment);
	
	OXTGContextBeginPath(m_gcontext);	
	add_legacy_rounded_rectangle(m_gcontext, t_rect, radius * 0.5);			
	OXTGContextStroke(m_gcontext);
}

void OXTGraphicsContext::fillroundrect(const OXTRectangle& rect, uint2 radius, bool inside)
{		
	// MM-2013-11-14: [[ Bug 11426 ]] Make sure we take account line width when filling rects with a border.
	OXTGRectangle t_rect = OXTRectangleToOXTGRectangle(rect);	
	OXTGFloat t_adjustment;
	if (inside)
		t_adjustment = (m_line_width == 0.0f ? 0.5f : m_line_width / 2.0f);
	else
		t_adjustment = 0.0f;	
	t_rect = OXTGRectangleInset(t_rect, t_adjustment);
	
	OXTGContextBeginPath(m_gcontext);
	add_legacy_rounded_rectangle(m_gcontext, t_rect, radius * 0.5);
	OXTGContextFill(m_gcontext);
}

////////////////////////////////////////////////////////////////////////////////
// MM-2014-01-20: [[ Bug 11673 ]] Implement draw and fill path - there are still some cases where OXTPath is being used.

void OXTGraphicsContext::drawpath(OXTPath *path)
{
	OXTGPathRef t_path;
	t_path = OXTGPathFromOXTPath(path);
	
	if (t_path != NULL)
	{
		OXTGContextAddPath(m_gcontext, t_path);
		OXTGContextStroke(m_gcontext);
	}

	OXTGPathRelease (t_path);
}

void OXTGraphicsContext::fillpath(OXTPath *path, bool p_evenodd)
{
	OXTGPathRef t_path;
	t_path = OXTGPathFromOXTPath(path);
	
	if (t_path != NULL)
	{
		OXTGContextSave(m_gcontext);
		if (p_evenodd)
			OXTGContextSetFillRule(m_gcontext, kOXTGFillRuleEvenOdd);
		OXTGContextAddPath(m_gcontext, t_path);
		OXTGContextFill(m_gcontext);	
		OXTGContextRestore(m_gcontext);
	}

	OXTGPathRelease(t_path);
}

////////////////////////////////////////////////////////////////////////////////

static OXTGRectangle get_rect_pixel_exterior(OXTGRectangle r)
{
    OXTGRectangle rr;
    rr . origin . x = floorf(r . origin . x);
    rr . origin . y = floorf(r . origin . y);
    rr . size . width = ceilf(r . origin . x + r . size . width) - rr . origin . x;
    rr . size . height = ceilf(r . origin . y + r . size . height) - rr . origin . y;
    return rr;
}

static OXTGRectangle OXTGRectangleMakeLTRB(OXTGFloat l, OXTGFloat t, OXTGFloat r, OXTGFloat b)
{
    return OXTGRectangleMake(l, t, r - l, b - t);
}

void OXTGraphicsContext::drawimage(const OXTImageDescriptor& p_image, int2 sx, int2 sy, uint2 sw, uint2 sh, int2 dx, int2 dy)
{
	// IM-2014-08-01: [[ Bug 13021 ]] Set scale values to 1.0 if not set
	OXTGFloat t_x_scale, t_y_scale;
	t_x_scale = (p_image.x_scale == 0.0) ? 1.0 : p_image.x_scale;
	t_y_scale = (p_image.y_scale == 0.0) ? 1.0 : p_image.y_scale;
	
    if (!p_image . has_center || (p_image . transform . b != 0.0f || p_image . transform . c != 0.0f))
    {
        OXTGRectangle t_clip;
        t_clip . origin . x = dx;
        t_clip . origin . y = dy;
        t_clip . size . width = sw;
        t_clip . size . height = sh;
        
        OXTGRectangle t_dest;
        t_dest.origin.x = dx - sx;
        t_dest.origin.y = dy - sy;
        t_dest.size.width = OXTGImageGetWidth(p_image.image);
        t_dest.size.height = OXTGImageGetHeight(p_image.image);

        OXTGContextSave(m_gcontext);
        
        // MW-2014-06-19: [[ IconGravity ]] Only clip if we are drawing a partial image (we need to double-check, but I don't think sx/sy are ever non-zero).
        if (sx != 0 || sy != 0)
            OXTGContextClipToRect(m_gcontext, t_clip);
        
        // MM-2013-10-03: [[ Bug ]] Make sure we apply the images transform before taking into account it's scale factor.
        if (p_image.has_transform)
        {
            OXTGAffineTransform t_transform = OXTGAffineTransformMakeTranslation(-t_dest.origin.x, -t_dest.origin.y);
            t_transform = OXTGAffineTransformConcat(p_image.transform, t_transform);
            t_transform = OXTGAffineTransformPreTranslate(t_transform, t_dest.origin.x, t_dest.origin.y);
            
            OXTGContextConcatCTM(m_gcontext, t_transform);
        }
        
        // IM-2013-07-19: [[ ResIndependence ]] if image has a scale factor then we need to scale the context before drawing
        if (t_x_scale != 1.0 || t_y_scale != 1.0)
        {
            OXTGContextTranslateCTM(m_gcontext, t_dest.origin.x, t_dest.origin.y);
            OXTGContextScaleCTM(m_gcontext, 1.0 / t_x_scale, 1.0 / t_y_scale);
            OXTGContextTranslateCTM(m_gcontext, -t_dest.origin.x, -t_dest.origin.y);
        }
        
        OXTGContextDrawImage(m_gcontext, p_image.image, t_dest, p_image.filter);
        
        OXTGContextRestore(m_gcontext);
        
        return;
    }

    // We compute src and dest centers then align to the pixel grid. This ensures
    // no 'fringing' occurs when using a filter, or the transforms result in sub-pixel
    // coverage. The trade-off is a slight non-linearity in rendering nine-way bitmaps.
    
	OXTGContextSave(m_gcontext);
	
    OXTGRectangle t_src_center, t_src_rect;
    t_src_rect = OXTGRectangleMake(0, 0, OXTGImageGetWidth(p_image . image), OXTGImageGetHeight(p_image . image));
	t_src_center = p_image.center;
    
	// IM-2014-07-10: [[ Bug 12794 ]] Transform the context if the image has a scale factor so we don't need to account for it later
	if (t_x_scale != 1.0 || t_y_scale != 1.0)
	{
		int32_t t_dx, t_dy;
		t_dx = dx - sx;
		t_dy = dy - sy;
		
		OXTGContextTranslateCTM(m_gcontext, t_dx, t_dy);
		OXTGContextScaleCTM(m_gcontext, 1.0 / t_x_scale, 1.0 / t_y_scale);
		OXTGContextTranslateCTM(m_gcontext, -t_dx, -t_dy);
		
		// IM-2014-07-10: [[ Bug 12794 ]] Scale the center rect to match the image scale
		t_src_center = OXTGRectangleScale(t_src_center, t_x_scale, t_y_scale);
	}
	
    // Align the source center to the pixel grid.
    t_src_center = get_rect_pixel_exterior(t_src_center);
    
    OXTGAffineTransform t_device, t_inv_device;
    t_device = OXTGContextGetDeviceTransform(m_gcontext);
    t_inv_device = OXTGAffineTransformInvert(t_device);
    
    OXTGFloat t_scale_x, t_scale_y;
    if (p_image . has_transform)
    {
        t_scale_x = p_image . transform . a;
        t_scale_y = p_image . transform . d;
    }
    else
        t_scale_x = t_scale_y = 1.0;
    
    OXTGFloat t_top, t_left, t_right, t_bottom;
    t_left = OXTMax(0.0f, t_src_center . origin . x);
    t_top = OXTMax(0.0f, t_src_center . origin . y);
    t_right = OXTMax(0.0f, t_src_rect . size . width - (t_src_center . origin . x + t_src_center . size . width));
    t_bottom = OXTMax(0.0f, t_src_rect . size . height - (t_src_center . origin . y + t_src_center . size . height));
    
    OXTGRectangle t_dst_rect, t_dst_center;
    t_dst_rect = OXTGRectangleMake(dx - sx, dy - sy, OXTGImageGetWidth(p_image . image) * t_scale_x, OXTGImageGetHeight(p_image . image) * t_scale_y);
    t_dst_center . origin . x = t_dst_rect . origin . x + t_left;
    t_dst_center . origin . y = t_dst_rect . origin . y + t_top;
    t_dst_center . size . width = t_dst_rect . size . width - t_left - t_right;
    t_dst_center . size . height = t_dst_rect . size . height - t_bottom - t_top;
    
    // Align the destination center to the pixel grid.
    t_dst_center = OXTGRectangleApplyAffineTransform(get_rect_pixel_exterior(OXTGRectangleApplyAffineTransform(t_dst_center, t_device)), t_inv_device);

    OXTGContextDrawRectOfImage(m_gcontext, p_image . image,
                              OXTGRectangleMakeLTRB(t_src_rect . origin . x, t_src_rect . origin . y, t_src_center . origin . x, t_src_center . origin . y),
                              OXTGRectangleMakeLTRB(t_dst_rect . origin . x, t_dst_rect . origin . y, t_dst_center . origin . x, t_dst_center . origin . y),
                              p_image . filter);
    OXTGContextDrawRectOfImage(m_gcontext, p_image . image,
                              OXTGRectangleMakeLTRB(t_src_center . origin . x, t_src_rect . origin . y, t_src_center . origin . x + t_src_center . size . width, t_src_center . origin . y),
                              OXTGRectangleMakeLTRB(t_dst_center . origin . x, t_dst_rect . origin . y, t_dst_center . origin . x + t_dst_center . size . width, t_dst_center . origin . y),
                              p_image . filter);
    OXTGContextDrawRectOfImage(m_gcontext, p_image . image,
                              OXTGRectangleMakeLTRB(t_src_center . origin . x + t_src_center . size . width, t_src_rect . origin . y, t_src_rect . origin . x + t_src_rect . size . width, t_src_center . origin . y),
                              OXTGRectangleMakeLTRB(t_dst_center . origin . x + t_dst_center . size . width, t_dst_rect . origin . y, t_dst_rect . origin . x + t_dst_rect . size . width, t_dst_center . origin . y),
                              p_image . filter);
    
    OXTGContextDrawRectOfImage(m_gcontext, p_image . image,
                              OXTGRectangleMakeLTRB(t_src_rect . origin . x, t_src_center . origin . y, t_src_center . origin . x, t_src_center . origin . y + t_src_center . size . height),
                              OXTGRectangleMakeLTRB(t_dst_rect . origin . x, t_dst_center . origin . y, t_dst_center . origin . x, t_dst_center . origin . y + t_dst_center . size . height),
                              p_image . filter);
    OXTGContextDrawRectOfImage(m_gcontext, p_image . image,
                              t_src_center,
                              t_dst_center,
                              p_image . filter);
    OXTGContextDrawRectOfImage(m_gcontext, p_image . image,
                              OXTGRectangleMakeLTRB(t_src_center . origin . x + t_src_center . size . width, t_src_center . origin . y, t_src_rect . origin . x + t_src_rect . size . width, t_src_center . origin . y + t_src_center . size . height),
                              OXTGRectangleMakeLTRB(t_dst_center . origin . x + t_dst_center . size . width, t_dst_center . origin . y, t_dst_rect . origin . x + t_dst_rect . size . width, t_dst_center . origin . y + t_dst_center . size . height),
                              p_image . filter);
    
    OXTGContextDrawRectOfImage(m_gcontext, p_image . image,
                              OXTGRectangleMakeLTRB(t_src_rect . origin . x, t_src_center . origin . y + t_src_center . size . height, t_src_center . origin . x, t_src_rect . origin . y + t_src_rect . size . height),
                              OXTGRectangleMakeLTRB(t_dst_rect . origin . x, t_dst_center . origin . y + t_dst_center . size . height, t_dst_center . origin . x, t_dst_rect . origin . y + t_dst_rect . size . height),
                              p_image . filter);
    OXTGContextDrawRectOfImage(m_gcontext, p_image . image,
                              OXTGRectangleMakeLTRB(t_src_center . origin . x, t_src_center . origin . y + t_src_center . size . height, t_src_center . origin . x + t_src_center . size . width, t_src_rect . origin . y + t_src_rect . size . height),
                              OXTGRectangleMakeLTRB(t_dst_center . origin . x, t_dst_center . origin . y + t_dst_center . size . height, t_dst_center . origin . x + t_dst_center . size . width, t_dst_rect . origin . y + t_dst_rect . size . height),
                              p_image . filter);
    OXTGContextDrawRectOfImage(m_gcontext, p_image . image,
                              OXTGRectangleMakeLTRB(t_src_center . origin . x + t_src_center . size . width, t_src_center . origin . y + t_src_center . size . height, t_src_rect . origin . x + t_src_rect . size . width, t_src_rect . origin . y + t_src_rect . size . height),
                              OXTGRectangleMakeLTRB(t_dst_center . origin . x + t_dst_center . size . width, t_dst_center . origin . y + t_dst_center . size . height, t_dst_rect . origin . x + t_dst_rect . size . width, t_dst_rect . origin . y + t_dst_rect . size . height),
                              p_image . filter);
	
	OXTGContextRestore(m_gcontext);
}

////////////////////////////////////////////////////////////////////////////////

void OXTGraphicsContext::drawtheme(OXTThemeDrawType p_type, OXTThemeDrawInfo* p_info)
{
	OXTThemeDraw(m_gcontext, p_type, p_info);
}

void OXTGraphicsContext::applywindowshape(OXTWindowShape *p_mask, uint4 p_u_width, uint4 p_u_height)
{
}

////////////////////////////////////////////////////////////////////////////////

void OXTGraphicsContext::drawlink(OXTStringRef link, const OXTRectangle& region)
{
}

void OXTGraphicsContext::drawtext(coord_t x, int2 y, OXTStringRef p_string, OXTFontRef p_font, Boolean image, OXTDrawTextBreaking p_breaking, OXTDrawTextDirection p_direction)
{
    OXTRange t_range;
    t_range = OXTRangeMake(0, OXTStringGetLength(p_string));
    drawtext_substring(x, y, p_string, t_range, p_font, image, p_breaking, p_direction);
}	

void OXTGraphicsContext::drawtext_substring(coord_t x, int2 y, OXTStringRef p_string, OXTRange p_range, OXTFontRef p_font, Boolean p_image, OXTDrawTextBreaking p_break, OXTDrawTextDirection p_direction)
{
    // MW-2013-10-29: [[ Bug 11338 ]] If 'image' is true, then render the background
	//   rect.
	if (p_image)
	{
		// MM-2014-04-16: [[ Bug 11964 ]] Pass through the transform of the context to make sure we measure the width of scaled text correctly.
		coord_t t_widthf;
        t_widthf = OXTFontMeasureTextSubstring(p_font, p_string, p_range, OXTGContextGetDeviceTransform(m_gcontext));
        
        int32_t t_width = int32_t(ceilf(t_widthf));
		
		OXTGContextSave(m_gcontext);
		setforeground(m_background);
		fillrect(OXTU_make_rect(x, y - OXTFontGetAscent(p_font), t_width, OXTFontGetAscent(p_font) + OXTFontGetDescent(p_font)), false);
		OXTGContextRestore(m_gcontext);
	}
    
	OXTFontDrawTextSubstring(m_gcontext, x, y, p_string, p_range, p_font, p_direction == kOXTDrawTextDirectionRTL, p_break == kOXTDrawTextBreak);
}

////////////////////////////////////////////////////////////////////////////////

bool OXTGraphicsContext::lockgcontext(OXTGContextRef& r_gcontext)
{
	OXTGContextSave(m_gcontext);
	r_gcontext = m_gcontext;
	return true;
}

void OXTGraphicsContext::unlockgcontext(OXTGContextRef p_gcontext)
{
	OXTGContextRestore(p_gcontext);
}

OXTGAffineTransform OXTGraphicsContext::getdevicetransform()
{
	return OXTGContextGetDeviceTransform(m_gcontext);
}

////////////////////////////////////////////////////////////////////////////////

uint2 OXTGraphicsContext::getdepth(void) const
{
	return 32;
}

const OXTColor& OXTGraphicsContext::getblack(void) const
{
	return OXTscreen->black_pixel;
}

const OXTColor& OXTGraphicsContext::getwhite(void) const
{
	return OXTscreen->white_pixel;
}

const OXTColor& OXTGraphicsContext::getgray(void) const
{
	return OXTscreen->gray_pixel;
}

const OXTColor& OXTGraphicsContext::getbg(void) const
{
	return OXTscreen->background_pixel;
}

////////////////////////////////////////////////////////////////////////////////
