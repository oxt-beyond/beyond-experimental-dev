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

#ifndef _MODULE_CANVAS_INTERNAL_H_
#define _MODULE_CANVAS_INTERNAL_H_

#include "module-canvas.h"

// Rectangle type
typedef OXTGRectangle __OXTCanvasRectangleImpl;
__OXTCanvasRectangleImpl *OXTCanvasRectangleGet(OXTCanvasRectangleRef p_rect);

// Point type
typedef OXTGPoint __OXTCanvasPointImpl;
__OXTCanvasPointImpl *OXTCanvasPointGet(OXTCanvasPointRef p_point);

// Color type

struct __OXTCanvasColorImpl
{
	OXTCanvasFloat red, green, blue, alpha;
};

__OXTCanvasColorImpl *OXTCanvasColorGet(OXTCanvasColorRef p_color);

// Transform type
typedef OXTGAffineTransform __OXTCanvasTransformImpl;
__OXTCanvasTransformImpl *OXTCanvasTransformGet(OXTCanvasTransformRef p_transform);

// Image type
typedef OXTImageRep *__OXTCanvasImageImpl;
__OXTCanvasImageImpl *OXTCanvasImageGet(OXTCanvasImageRef p_image);

// Solid Paint type
struct __OXTCanvasSolidPaintImpl
{
	OXTCanvasColorRef color;
};

__OXTCanvasSolidPaintImpl *OXTCanvasSolidPaintGet(OXTCanvasSolidPaintRef p_paint);

// Pattern type
struct __OXTCanvasPatternImpl
{
	OXTCanvasImageRef image;
	OXTCanvasTransformRef transform;
};

__OXTCanvasPatternImpl *OXTCanvasPatternGet(OXTCanvasPatternRef p_paint);

// Gradient Stop type
struct __OXTCanvasGradientStopImpl
{
	OXTCanvasFloat offset;
	OXTCanvasColorRef color;
};

__OXTCanvasGradientStopImpl *OXTCanvasGradientStopGet(OXTCanvasGradientStopRef p_stop);

// Gradient type
struct __OXTCanvasGradientImpl
{
	OXTGGradientFunction function;
	OXTProperListRef ramp; // List of OXTGradientStopRef;
	bool mirror:1;
	bool wrap:1;
	uint32_t repeats;
	OXTCanvasTransformRef transform;
	OXTGImageFilter filter;
};

__OXTCanvasGradientImpl *OXTCanvasGradientGet(OXTCanvasGradientRef p_gradient);

// Path type
typedef OXTGPathRef __OXTCanvasPathImpl;
__OXTCanvasPathImpl *OXTCanvasPathGet(OXTCanvasPathRef p_path);

// Effect opaque type
enum OXTCanvasEffectType
{
	kOXTCanvasEffectTypeColorOverlay,
	kOXTCanvasEffectTypeInnerShadow,
	kOXTCanvasEffectTypeOuterShadow,
	kOXTCanvasEffectTypeInnerGlow,
	kOXTCanvasEffectTypeOuterGlow,
};

#define _OXTCanvasEffectTypeCount (kOXTCanvasEffectTypeOuterGlow + 1)

enum OXTCanvasEffectSource
{
	kOXTCanvasEffectSourceEdge,
	kOXTCanvasEffectSourceCenter,
};

#define _OXTCanvasEffectSourceCount (kOXTCanvasEffectSourceCenter + 1)

enum OXTCanvasEffectProperty
{
	kOXTCanvasEffectPropertyColor,
	kOXTCanvasEffectPropertyBlendMode,
	
	//	kOXTCanvasEffectPropertyFilter,
	kOXTCanvasEffectPropertySize,
	kOXTCanvasEffectPropertySpread,
	
	kOXTCanvasEffectPropertyDistance,
	kOXTCanvasEffectPropertyAngle,
	
	kOXTCanvasEffectPropertyKnockOut,
	kOXTCanvasEffectPropertySource,
};

#define _OXTCanvasEffectPropertyCount (kOXTCanvasEffectPropertySource + 1)

// (Each has a value, also what its kind of effect does not use: an overlay has no size)
struct __OXTCanvasEffectImpl
{
	OXTCanvasEffectType type = kOXTCanvasEffectTypeColorOverlay;
	
	OXTGBlendMode blend_mode = kOXTGBlendModeSourceOver;
	OXTCanvasColorRef color = nil;
	
	OXTCanvasFloat size = 0;
	OXTCanvasFloat spread = 0;
	
	OXTCanvasFloat distance = 0;
	OXTCanvasFloat angle = 0;
	
	bool knockout = false;
	OXTCanvasEffectSource source = kOXTCanvasEffectSourceEdge;
};

__OXTCanvasEffectImpl *OXTCanvasEffectGet(OXTCanvasEffectRef p_effect);

// Font opaque type
struct __OXTCanvasFontImpl
{
	OXTFontRef font;
};

__OXTCanvasFontImpl *OXTCanvasFontGet(OXTCanvasFontRef p_font);

// Canvas
struct OXTCanvasProperties
{
	OXTCanvasPaintRef paint;
	OXTGFillRule fill_rule;
	bool antialias;
	OXTCanvasFloat opacity;
	OXTGBlendMode blend_mode;
	bool stippled;
	OXTGImageFilter image_filter;
	OXTCanvasFontRef font;

	OXTGFloat stroke_width;
	OXTGJoinStyle join_style;
	OXTGCapStyle cap_style;
	OXTCanvasFloat miter_limit;
	OXTProperListRef dash_lengths;
	OXTCanvasFloat dash_phase;
};

struct __OXTCanvasImpl
{
	bool paint_changed : 1;
	bool fill_rule_changed : 1;
	bool antialias_changed : 1;
	bool opacity_changed : 1;
	bool blend_mode_changed : 1;
	// line stroke properties
    bool stroke_width_changed : 1;
	bool join_style_changed : 1;
	bool cap_style_changed : 1;
	bool miter_limit_changed : 1;
	bool dashes_changed : 1;
	
	OXTCanvasProperties *prop_stack;
	uint32_t prop_max;
	uint32_t prop_index;
	
	OXTCanvasProperties &props() { return prop_stack[prop_index]; }
	const OXTCanvasProperties &props() const { return prop_stack[prop_index]; }
	
	OXTGContextRef context;
    
    OXTGPaintRef last_paint;
};

__OXTCanvasImpl *OXTCanvasGet(OXTCanvasRef p_canvas);

//////////

bool OXTCanvasThrowError(OXTTypeInfoRef p_error_type);

//////////

#define CANVAS_ANGLE_RADIANS 0
#define CANVAS_ANGLE_DEGREES 1

#define CANVAS_ANGLE_TYPE CANVAS_ANGLE_DEGREES

inline OXTCanvasFloat OXTCanvasDegreesToRadians(OXTCanvasFloat p_degrees)
{
	return OXTCanvasFloat(p_degrees * M_PI / 180.0);
}

inline OXTCanvasFloat OXTCanvasRadiansToDegrees(OXTCanvasFloat p_radians)
{
	return OXTCanvasFloat(p_radians * 180.0 / M_PI);
}

#if CANVAS_ANGLE_TYPE == CANVAS_ANGLE_DEGREES

inline OXTCanvasFloat OXTCanvasAngleToDegrees(OXTCanvasFloat p_angle)
{
	return p_angle;
}

inline OXTCanvasFloat OXTCanvasAngleToRadians(OXTCanvasFloat p_angle)
{
	return OXTCanvasDegreesToRadians(p_angle);
}

inline OXTCanvasFloat OXTCanvasAngleFromRadians(OXTCanvasFloat p_radians)
{
	return OXTCanvasRadiansToDegrees(p_radians);
}

#else

inline OXTCanvasFloat OXTCanvasAngleToDegrees(OXTCanvasFloat p_angle)
{
	return OXTCanvasRadiansToDegrees(p_angle);
}

inline OXTCanvasFloat OXTCanvasAngleToRadians(OXTCanvasFloat p_angle)
{
	return p_angle;
}

inline OXTCanvasFloat OXTCanvasAngleFromRadians(OXTCanvasFloat p_radians)
{
	return p_radians;
}

#endif

#endif//_MODULE_CANVAS_INTERNAL_H_
