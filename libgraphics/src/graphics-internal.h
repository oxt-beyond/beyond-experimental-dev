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

#ifndef __OXT_GRAPHICS_INTERNAL__
#define __OXT_GRAPHICS_INTERNAL__

#include "graphics.h"
#include <SkCanvas.h>
#include <SkDashPathEffect.h>
#include <SkMask.h>
#include <SkShader.h>
#include <SkSurface.h>

#ifdef __MOBILE
#define kOXTGTextMeasureCacheTableSize 16384
#else
#define kOXTGTextMeasureCacheTableSize 65535
#endif

#define kOXTGTextMeasureCacheByteSize kOXTGTextMeasureCacheTableSize * 256
#define kOXTGTextMeasureCacheMaxOccupancy kOXTGTextMeasureCacheTableSize * 0.5
#define kOXTGTextMeasureCacheMaxStringLength 65536

////////////////////////////////////////////////////////////////////////////////

typedef class OXTGObject *OXTGObjectRef;

class OXTGObject
{
public:
#ifdef _DEBUG
    static size_t s_object_count;
#endif

    OXTGObject(void)
        : m_references(1)
    {
#ifdef _DEBUG
        s_object_count += 1;
#endif
    }

protected:
    virtual ~OXTGObject(void)
    {
#ifdef _DEBUG
        s_object_count -= 1;
#endif
    }

private:
    virtual void Retain(void)
    {
        m_references += 1;
    }
    
    virtual void Release(void)
    {
        m_references -= 1;
        if (m_references == 0)
        {
            delete this;
        }
    }
    
    template<typename T>
    friend T OXTGRetain(T p_object)
    {
        if (p_object == nullptr)
        {
            return nullptr;
        }
        
        p_object->Retain();
        
        return p_object;
    }
    
    template<typename T>
    friend void OXTGRelease(T p_object)
    {
        if (p_object == nullptr)
        {
            return;
        }
        
        p_object->Release();
    }
    
    template<typename T>
    friend void OXTGAssignAndRelease(T& x_target, T p_source)
    {
        if (x_target != nullptr)
        {
            x_target->Release();
        }
        
        x_target = p_source;
    }
    
    uint32_t m_references;
};

////////////////////////////////////////////////////////////////////////////////

typedef class OXTGPaint *OXTGPaintRef;

class OXTGPaint: public OXTGObject
{
public:
    virtual bool Apply(SkPaint& r_paint) = 0;
};

////////////////////////////////////////////////////////////////////////////////

typedef class OXTGSolidColor *OXTGSolidColorRef;

class OXTGSolidColor: public OXTGPaint
{
public:
    virtual bool Apply(SkPaint& r_paint);
    
    static bool Create(OXTGFloat p_red, OXTGFloat p_green, OXTGFloat p_blue, OXTGFloat p_alpha, OXTGSolidColorRef& r_solid_color);
    
private:
    OXTGColor m_color;
};

extern OXTGSolidColorRef kOXTGBlackSolidColor;

////////////////////////////////////////////////////////////////////////////////

typedef class OXTGPattern *OXTGPatternRef;

class OXTGPattern: public OXTGPaint
{
public:
    virtual ~OXTGPattern(void);
    
    virtual bool Apply(SkPaint& r_paint);
    
    static bool Create(OXTGImageRef image, OXTGAffineTransform transform, OXTGImageFilter filter, OXTGPatternRef& r_pattern);
    
private:
	OXTGImageRef			m_image;
	OXTGAffineTransform	m_transform;
	OXTGImageFilter		m_filter;
};

////////////////////////////////////////////////////////////////////////////////

typedef class OXTGRamp *OXTGRampRef;

class OXTGRamp: public OXTGObject
{
public:
    virtual ~OXTGRamp(void);

    static bool Create(const OXTGFloat *p_stops, const OXTGColor *p_colors, uindex_t p_ramp_length, OXTGRampRef& r_ramp);

    static bool Create4f(const OXTGFloat *p_stops, const OXTGColor4f *p_colors, uindex_t p_ramp_length, OXTGRampRef& r_ramp);

    const SkScalar* GetStops(void) const { return m_stops; }
    const SkColor* GetColors(void) const { return m_colors; }
    uindex_t GetLength(void) const { return m_ramp_length; }

private:
    SkScalar *m_stops = nullptr;
    SkColor *m_colors = nullptr;
    uindex_t m_ramp_length = 0;
};

typedef class OXTGGradient *OXTGGradientRef;

class OXTGGradient: public OXTGPaint
{
public:
    virtual ~OXTGGradient(void);

protected:
    OXTGRampRef m_ramp = nullptr;
    OXTGGradientSpreadMethod m_spread_method;
	OXTGAffineTransform m_transform;
};

typedef class OXTGGeneralizedGradient *OXTGGeneralizedGradientRef;

class OXTGGeneralizedGradient: public OXTGGradient
{
public:
    virtual bool Apply(SkPaint& r_paint);

    static bool Create(OXTGGradientFunction function, OXTGRampRef ramp, bool mirror, bool wrap, uint32_t repeats, OXTGAffineTransform transform, OXTGImageFilter filter, OXTGGradientRef& r_gradient);
    
private:
	OXTGGradientFunction	m_function;
	uint32_t			m_repeats;
    OXTGImageFilter		m_filter;
    bool m_mirror;
    bool m_wrap;
    
    friend class OXTGGeneralizedGradientShader;
};

extern bool OXTGGeneralizedGradientShaderApply(OXTGGeneralizedGradientRef p_gradient, SkPaint& r_paint);

typedef class OXTGLinearGradient *OXTGLinearGradientRef;

class OXTGLinearGradient: public OXTGGradient
{
public:
    virtual bool Apply(SkPaint& r_paint);
    
    static bool Create(OXTGPoint p_from, OXTGPoint p_to, OXTGRampRef p_ramp, OXTGGradientSpreadMethod p_spread_method, OXTGAffineTransform p_transform, OXTGGradientRef& r_gradient);
    
private:
    OXTGPoint m_from;
    OXTGPoint m_to;
};

typedef class OXTGRadialGradient *OXTGRadialGradientRef;

class OXTGRadialGradient: public OXTGGradient
{
public:
    virtual bool Apply(SkPaint& r_paint);

    static bool Create(OXTGPoint p_focal_point, OXTGFloat p_radius, OXTGRampRef p_ramp, OXTGGradientSpreadMethod p_tile_mode, OXTGAffineTransform p_transform, OXTGGradientRef& r_gradient);
    
private:
    OXTGPoint m_focal_point;
    OXTGFloat m_radius;
};

typedef class OXTGConicalGradient *OXTGConicalGradientRef;

class OXTGConicalGradient: public OXTGGradient
{
public:
    virtual bool Apply(SkPaint& r_paint);
    
    static bool Create(OXTGPoint p_center_point, OXTGFloat p_radius, OXTGPoint p_focal_point, OXTGFloat p_focal_radius, OXTGRampRef p_ramp, OXTGGradientSpreadMethod p_tile_mode, OXTGAffineTransform p_transform, OXTGGradientRef& r_gradient);
    
private:
    OXTGPoint m_center_point;
    OXTGFloat m_radius;
    OXTGPoint m_focal_point;
    OXTGFloat m_focal_radius;
};

typedef class OXTGSweepGradient *OXTGSweepGradientRef;

class OXTGSweepGradient: public OXTGGradient
{
public:
    virtual bool Apply(SkPaint& r_paint);

    static bool Create(OXTGPoint p_center, OXTGRampRef p_ramp, OXTGGradientSpreadMethod p_tile_mode, OXTGAffineTransform p_transform, OXTGGradientRef& r_gradient);
    
private:
    OXTGPoint m_center;
};

////////////////////////////////////////////////////////////////////////////////

typedef struct __OXTGContextState *OXTGContextStateRef;

struct __OXTGContextState
{
    OXTGAffineTransform  base_transform;
    OXTGAffineTransform  transform;

	OXTGFloat			opacity;
	OXTGBlendMode		blend_mode;
	OXTGFloat			flatness;
	bool				should_antialias;
	
    OXTGPaintRef         fill_paint;
	OXTGFloat			fill_opacity;
	OXTGFillRule			fill_rule;
	OXTGPaintStyle		fill_style;
	
    OXTGPaintRef         stroke_paint;
	OXTGFloat			stroke_opacity;
	OXTGStrokeAttr		stroke_attr;
	OXTGPaintStyle		stroke_style;
	
	bool				is_layer_begin_pt;
	OXTGContextStateRef	parent;
};

typedef struct __OXTGContextLayer *OXTGContextLayerRef;

struct __OXTGContextLayer
{
	SkCanvas *canvas;
	sk_sp<SkSurface> m_surface;
	
	uint32_t nesting;
	
	int32_t origin_x, origin_y;
	
	bool has_effects : 1;
	OXTGBitmapEffects effects;
	
	OXTGContextLayerRef parent;
};

////////////////////////////////////////////////////////////////////////////////

struct __OXTGImage
{
	SkBitmap	*bitmap;
	bool		is_valid;
	uint32_t	references;
};

struct __OXTGMask
{
	SkMask	mask;
};

struct __OXTGPath
{
	SkPath		*path;
	bool		is_valid;
	bool		is_mutable;
	uint32_t	references;
	// How many points and verbs the path has memory for, once it is a large one
	size_t		room;
};

struct __OXTGContext
{
	//uint32_t			width;
	//uint32_t			height;
	OXTGContextStateRef	state;
	OXTGContextLayerRef  layer;
	OXTGPathRef			path;
	
	bool				is_valid;
	uint32_t			references;
};

////////////////////////////////////////////////////////////////////////////////

struct __OXTGDashes
{
	OXTGFloat	phase;
	OXTGFloat	*lengths;
	uindex_t	count;
	uint32_t	references;
};

bool OXTGDashesCreate(OXTGFloat phase, const OXTGFloat *lengths, uindex_t arity, OXTGDashesRef& r_dashes);
OXTGDashesRef OXTGDashesRetain(OXTGDashesRef dashes);
void OXTGDashesRelease(OXTGDashesRef dashes);
bool OXTGDashesToSkDashPathEffect(OXTGDashesRef dashes, sk_sp<SkPathEffect>& r_path_effect);

////////////////////////////////////////////////////////////////////////////////

struct OXTGIntRectangle
{
	int32_t x;
	int32_t y;
	int32_t width;
	int32_t height;
};

inline OXTGIntRectangle OXTGRectangleIntegerBounds(const OXTGRectangle &p_rect)
{
	OXTGIntRectangle t_bounds;
	t_bounds .  x = OXTRealToInteger<int32_t>(floor(p_rect . origin . x));
	t_bounds .  y = OXTRealToInteger<int32_t>(floor(p_rect . origin . y));
	// IM-2013-09-02: [[ RefactorGraphics ]] don't expand size if width or height is zero
	if (p_rect . size . width == 0.0)
		t_bounds . width = 0;
	else
		t_bounds . width = OXTRealToInteger<int32_t>(ceil(p_rect . origin . x + p_rect . size . width) - t_bounds . x);
	if (p_rect . size . height == 0.0)
		t_bounds . height = 0;
	else
		t_bounds . height = OXTRealToInteger<int32_t>(ceil(p_rect . origin . y + p_rect . size . height) - t_bounds . y);
	return t_bounds;
}

// The pixels that are nearest to a rectangle. (As SkRect's round, which leaves it to the
// compiler what a number becomes that no integer has room for. A script can put a picture
// that far away.)
inline SkIRect OXTGSkRectRound(const SkRect& p_rect)
{
	return SkIRect::MakeLTRB(OXTRealToInteger<int32_t>(floorf(p_rect . fLeft + 0.5f)), OXTRealToInteger<int32_t>(floorf(p_rect . fTop + 0.5f)),
			OXTRealToInteger<int32_t>(floorf(p_rect . fRight + 0.5f)), OXTRealToInteger<int32_t>(floorf(p_rect . fBottom + 0.5f)));
}

////////////////////////////////////////////////////////////////////////////////

enum OXTGPixelOwnershipType
{
	kOXTGPixelOwnershipTypeBorrow,
	kOXTGPixelOwnershipTypeTake,
	kOXTGPixelOwnershipTypeCopy,
};

bool OXTGRasterToSkBitmap(const OXTGRaster& raster, OXTGPixelOwnershipType p_ownership, SkBitmap& bitmap);

// For a step of Skia's that fails when there is no memory for the pixels of a bitmap, which it does
// not say: what wants the bitmap is told why it can't have it.
inline bool OXTGMadeWithMemory(bool p_is_made)
{
	if (!p_is_made)
		OXTErrorThrowOutOfMemory();
	return p_is_made;
}

// The pixels of a mask, for SkMask::FreeImage to release, or null. (SkMask::AllocImage ends the
// program when there is no memory for them.)
uint8_t *OXTGMaskAllocImage(size_t p_size);

// For a step of Skia's that ends the program when there is no memory for it: this asks for the
// memory first and gives it back again, if it is much. What wants it is told when there is none.
bool OXTGHasMemoryFor(size_t p_size);

// What a path needs for each of its points, in itself and as the edges that it is filled by
constexpr size_t kOXTGPathBytesPerPoint = sizeof(SkPoint) + sizeof(uint8_t);
constexpr size_t kOXTGPathEdgeBytesPerPoint = 80;
// (Less than this many points is not much either way)
constexpr size_t kOXTGPathSmallSize = 512;
SkBlendMode OXTGBlendModeToSkBlendMode(OXTGBlendMode);
void OXTGAffineTransformToSkMatrix(const OXTGAffineTransform& transform, SkMatrix& r_matrix);
void OXTGAffineTransformFromSkMatrix(const SkMatrix &matrix, OXTGAffineTransform &r_transform);

////////////////////////////////////////////////////////////////////////////////

inline SkColor OXTGColorToSkColor(OXTGColor p_color)
{
	return p_color;
}

////////////////////////////////////////////////////////////////////////////////

inline OXTGFloat OXTGFloatDegreesToRadians(OXTGFloat p_degrees)
{
	return p_degrees * M_PI / 180;
}

inline OXTGFloat OXTGFloatCos(OXTGFloat p_angle)
{
	return cosf(p_angle);
}

inline OXTGFloat OXTGFloatSin(OXTGFloat p_angle)
{
	return sinf(p_angle);
}

////////////////////////////////////////////////////////////////////////////////

inline SkScalar OXTGFloatToSkScalar(OXTGFloat p_ploat)
{
	return p_ploat;
}

inline OXTGFloat OXTGFloatFromSkScalar(SkScalar p_scalar)
{
	return p_scalar;
}

inline SkScalar OXTGCoordToSkCoord(OXTGFloat p_coord)
{
	// TODO: Shift coordinate appropriately 
	return p_coord;
}

inline OXTGFloat OXTGCoordFromSkCoord(SkScalar p_coord)
{
	// TODO: Shift coordinate appropriately 
	return p_coord;
}

inline SkPaint::Join OXTGJoinStyleToSkJoinStyle(OXTGJoinStyle p_style)
{
	switch (p_style)
	{
		case kOXTGJoinStyleBevel:
			return SkPaint::kBevel_Join;
		case kOXTGJoinStyleRound:
			return SkPaint::kRound_Join;
		case kOXTGJoinStyleMiter:
            return SkPaint::kMiter_Join;
        default:
            OXTUnreachableReturn(SkPaint::kMiter_Join);
	}
}

inline SkPaint::Cap OXTGCapStyleToSkCapStyle(OXTGCapStyle p_style)
{
	switch (p_style)
	{
		case kOXTGCapStyleButt:
			return SkPaint::kButt_Cap;
		case kOXTGCapStyleRound:
			return SkPaint::kRound_Cap;
		case kOXTGCapStyleSquare:
			return SkPaint::kSquare_Cap;
        default:
            OXTUnreachableReturn(SkPaint::kButt_Cap);
	}
}

inline SkRect OXTGRectangleToSkRect(OXTGRectangle p_rect)
{
	return SkRect::MakeXYWH(OXTGCoordToSkCoord(p_rect . origin . x), OXTGCoordToSkCoord(p_rect . origin . y), OXTGFloatToSkScalar(p_rect . size . width), OXTGFloatToSkScalar(p_rect . size . height));
}

inline OXTGRectangle OXTGRectangleFromSkRect(SkRect p_rect)
{
	return OXTGRectangleMake(OXTGCoordFromSkCoord(p_rect . x()), OXTGCoordFromSkCoord(p_rect . y()), p_rect . width(), p_rect . height());
}

inline SkPoint OXTGPointToSkPoint(OXTGPoint p_point)
{
	return SkPoint::Make(OXTGCoordToSkCoord(p_point . x), OXTGCoordToSkCoord(p_point . y));
}

inline OXTGPoint OXTGPointFromSkPoint(SkPoint p_point)
{
	OXTGPoint t_point;
	t_point . x = OXTGCoordFromSkCoord(p_point . x());
	t_point . y = OXTGCoordFromSkCoord(p_point . y());
	return t_point;
}

inline SkPath::FillType OXTGFillRuleToSkFillType(OXTGFillRule p_rule)
{
	switch (p_rule)
	{
		case kOXTGFillRuleNonZero:
			return SkPath::kWinding_FillType;
		case kOXTGFillRuleEvenOdd:
			return SkPath::kEvenOdd_FillType;
        default:
            OXTUnreachableReturn(SkPath::kEvenOdd_FillType);
	}
}

inline OXTGFillRule OXTGFillRuleToSkFillType(SkPath::FillType p_fill_type)
{
	switch (p_fill_type)
	{
		case SkPath::kWinding_FillType:
			return kOXTGFillRuleNonZero;
		case SkPath::kEvenOdd_FillType:
		default:
			return kOXTGFillRuleEvenOdd;
	}
}

////////////////////////////////////////////////////////////////////////////////

inline SkColorType OXTGRasterFormatToSkBitmapConfig(OXTGRasterFormat p_format)
{
	switch (p_format)
	{
	case kOXTGRasterFormat_A:
		return kAlpha_8_SkColorType;
	case kOXTGRasterFormat_ARGB:
	case kOXTGRasterFormat_U_ARGB:
	case kOXTGRasterFormat_xRGB:
		return kN32_SkColorType;
    default:
        OXTUnreachableReturn(kAlpha_8_SkColorType);
	}
}

// IM-2014-05-20: [[ GraphicsPerformance ]] Use bitmap opaqueness when determining raster format
inline OXTGRasterFormat OXTGRasterFormatFromSkImageInfo(const SkImageInfo& p_config, bool p_opaque)
{
	switch (p_config.colorType())
	{
	case kAlpha_8_SkColorType:
		return kOXTGRasterFormat_A;
	case kBGRA_8888_SkColorType:
	case kRGBA_8888_SkColorType:
		return p_opaque ? kOXTGRasterFormat_xRGB : kOXTGRasterFormat_ARGB;
    default:
        OXTUnreachableReturn(kOXTGRasterFormat_A);
	}
}

////////////////////////////////////////////////////////////////////////////////

bool OXTGImageCreateWithSkBitmap(const SkBitmap &p_bitmap, OXTGImageRef &r_image);

////////////////////////////////////////////////////////////////////////////////

enum OXTGBlurType
{
	kOXTGBlurTypeNormal,
	kOXTGBlurTypeInner,
	kOXTGBlurTypeInvertedInner,
	kOXTGBlurTypeOuter,
};

bool OXTGBlurBox(const SkMask& p_src, SkScalar p_x_radius, SkScalar p_y_radius, SkScalar p_x_spread, SkScalar p_y_spread, SkMask& r_dst);

////////////////////////////////////////////////////////////////////////////////

typedef struct __OXTGCacheTable *OXTGCacheTableRef;

bool OXTGCacheTableCreate(uindex_t size, uindex_t max_occupancy, uindex_t max_bytes, OXTGCacheTableRef &r_cache_table);
void OXTGCacheTableDestroy(OXTGCacheTableRef cache_table);
void OXTGCacheTableCompact(OXTGCacheTableRef cache_table);
void OXTGCacheTableSet(OXTGCacheTableRef cache_table, void *key, uint32_t key_length, void *value, uint32_t value_length);
void *OXTGCacheTableGet(OXTGCacheTableRef cache_table, void *key, uint32_t key_length);

////////////////////////////////////////////////////////////////////////////////

void OXTGContextSetFillPaint(OXTGContextRef p_context, OXTGPaintRef p_paint);
void OXTGContextSetStrokePaint(OXTGContextRef p_context, OXTGPaintRef p_paint);

// OXT-Beyond: p_is_path is for a path, whose dots are the same whatever part of it is drawn
bool OXTGContextSetupFill(OXTGContextRef p_context, SkPaint& r_paint, bool p_is_path = false);

// MM-2014-04-16: [[ Bug 11964 ]] Updated prototype to take transform parameter.
OXTGFloat __OXTGContextMeasurePlatformText(OXTGContextRef self, const unichar_t *p_text, uindex_t p_length, const OXTGFont &p_font, const OXTGAffineTransform &p_transform);

////////////////////////////////////////////////////////////////////////////////

void OXTGPlatformInitialize(void);
void OXTGPlatformFinalize(void);

void OXTGTextMeasureCacheInitialize(void);
void OXTGTextMeasureCacheFinalize(void);
void OXTGTextMeasureCacheCompact(void);

void OXTGBlendModesInitialize(void);
void OXTGBlendModesFinalize(void);

////////////////////////////////////////////////////////////////////////////////

struct __OXTGRegion
{
	SkRegion region;
};

////////////////////////////////////////////////////////////////////////////////

#endif
