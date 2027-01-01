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

#include "graphics.h"
#include "graphics-internal.h"

#include <SkShader.h>
#include <SkGradientShader.h>
#include <SkMallocPixelRef.h>
#include <SkData.h>

////////////////////////////////////////////////////////////////////////////////

OXTGSolidColorRef kOXTGBlackSolidColor = nullptr;

#ifdef _DEBUG
size_t OXTGObject::s_object_count = 0;
#endif

void OXTGraphicsInitialize(void)
{
	OXTGPlatformInitialize();
	OXTGTextMeasureCacheInitialize();
	OXTGBlendModesInitialize();
    
    OXTGSolidColor::Create(0.0, 0.0, 0.0, 1.0, kOXTGBlackSolidColor);
}

void OXTGraphicsFinalize(void)
{
    OXTGRelease(kOXTGBlackSolidColor);
    kOXTGBlackSolidColor = nullptr;
    
	OXTGPlatformFinalize();
	OXTGTextMeasureCacheFinalize();
	OXTGBlendModesFinalize();
    
#ifdef _DEBUG
    OXTLog("Graphic object count = %d", OXTGObject::s_object_count);
#endif
}

void OXTGraphicsCompact(void)
{
	OXTGTextMeasureCacheCompact();
}

////////////////////////////////////////////////////////////////////////////////

bool OXTGSolidColor::Apply(SkPaint& r_paint)
{
    r_paint.setColor(OXTGColorToSkColor(m_color));
    return true;
}

bool OXTGSolidColor::Create(OXTGFloat p_red, OXTGFloat p_green, OXTGFloat p_blue, OXTGFloat p_alpha, OXTGSolidColorRef& r_solid_color)
{
    OXTGSolidColorRef t_color = new (nothrow) OXTGSolidColor;
    if (t_color == nullptr)
    {
        return false;
    }
    
    t_color->m_color = OXTGColorMakeRGBA(p_red, p_green, p_blue, p_alpha);
    
    r_solid_color = t_color;
    
    return true;
}

////////////////////////////////////////////////////////////////////////////////

OXTGPattern::~OXTGPattern(void)
{
    OXTGImageRelease(m_image);
}

bool OXTGPattern::Create(OXTGImageRef p_image, OXTGAffineTransform p_transform, OXTGImageFilter p_filter, OXTGPatternRef& r_pattern)
{
    OXTGPatternRef t_pattern = new (nothrow) OXTGPattern;
    if (t_pattern == nullptr)
    {
        return false;
    }
    
    t_pattern->m_image = OXTGImageRetain(p_image);
    t_pattern->m_transform = p_transform;
    t_pattern->m_filter = p_filter;
    
    r_pattern = t_pattern;
    
    return true;
}

bool OXTGPattern::Apply(SkPaint& r_paint)
{
	SkMatrix t_transform;
    OXTGAffineTransformToSkMatrix(m_transform, t_transform);

    sk_sp<SkShader> t_shader =
            SkShader::MakeBitmapShader(*m_image->bitmap, SkShader::kRepeat_TileMode, SkShader::kRepeat_TileMode, &t_transform);
    if (t_shader == nullptr)
    {
        return false;
    }

    switch (m_filter)
    {
        case kOXTGImageFilterNone:
            r_paint.setFilterQuality(SkFilterQuality::kNone_SkFilterQuality);
            break;
        case kOXTGImageFilterLow:
            r_paint.setFilterQuality(SkFilterQuality::kLow_SkFilterQuality);
            break;
        case kOXTGImageFilterMedium:
            r_paint.setFilterQuality(SkFilterQuality::kMedium_SkFilterQuality);
            break;
        case kOXTGImageFilterHigh:
            r_paint.setFilterQuality(SkFilterQuality::kHigh_SkFilterQuality);
            break;
    }

    r_paint.setShader(t_shader);

	return true;
}

////////////////////////////////////////////////////////////////////////////////

OXTGRamp::~OXTGRamp(void)
{
    OXTMemoryDeleteArray(m_stops);
    OXTMemoryDeleteArray(m_colors);
}

bool OXTGRamp::Create(const OXTGFloat *p_stops, const OXTGColor *p_colors, uindex_t p_ramp_length, OXTGRampRef& r_ramp)
{
    OXTGRampRef t_ramp = new (nothrow) OXTGRamp;
    if (t_ramp == nullptr)
    {
        return false;
    }
    
    if (OXTMemoryNewArray(p_ramp_length, t_ramp->m_stops) &&
        OXTMemoryNewArray(p_ramp_length, t_ramp->m_colors))
    {
        for(size_t i = 0; i < p_ramp_length; i++)
        {
            t_ramp->m_stops[i] = p_stops[i];
            t_ramp->m_colors[i] = OXTGColorToSkColor(p_colors[i]);
        }
        t_ramp->m_ramp_length = p_ramp_length;
    }
    else
    {
        OXTGRelease(t_ramp);
        return false;
    }
    
    r_ramp = t_ramp;
    
    return true;
}

bool OXTGRamp::Create4f(const OXTGFloat *p_stops, const OXTGColor4f *p_colors, uindex_t p_ramp_length, OXTGRampRef& r_ramp)
{
    OXTGRampRef t_ramp = new (nothrow) OXTGRamp;
    if (t_ramp == nullptr)
    {
        return false;
    }
    
    if (OXTMemoryNewArray(p_ramp_length, t_ramp->m_stops) &&
        OXTMemoryNewArray(p_ramp_length, t_ramp->m_colors))
    {
        for(size_t i = 0; i < p_ramp_length; i++)
        {
            t_ramp->m_stops[i] = p_stops[i];
            t_ramp->m_colors[i] = OXTGColorMakeRGBA(p_colors[i].red, p_colors[i].green, p_colors[i].blue, p_colors[i].alpha);
        }
        t_ramp->m_ramp_length = p_ramp_length;
    }
    else
    {
        OXTGRelease(t_ramp);
        return false;
    }
    
    r_ramp = t_ramp;
    
    return true;
}

/**/

static SkShader::TileMode OXTGGradientSpreadMethodToSkTileMode(OXTGGradientSpreadMethod p_method)
{
    switch(p_method)
    {
    case kOXTGGradientSpreadMethodPad:
        return SkShader::kClamp_TileMode;
    case kOXTGGradientSpreadMethodRepeat:
        return SkShader::kRepeat_TileMode;
    case kOXTGGradientSpreadMethodReflect:
        return SkShader::kMirror_TileMode;
    }
    
    OXTUnreachableReturn(SkShader::kClamp_TileMode);
}

OXTGGradient::~OXTGGradient(void)
{
    OXTGRelease(m_ramp);
}

/**/

bool OXTGLinearGradient::Create(OXTGPoint p_from, OXTGPoint p_to, OXTGRampRef p_ramp, OXTGGradientSpreadMethod p_spread_method, OXTGAffineTransform p_transform, OXTGGradientRef& r_gradient)
{
    OXTGLinearGradientRef t_gradient = new (nothrow) OXTGLinearGradient;
    if (t_gradient == nullptr)
    {
        return false;
    }
    
    t_gradient->m_from = p_from;
    t_gradient->m_to = p_to;
    t_gradient->m_ramp = OXTGRetain(p_ramp);
    t_gradient->m_spread_method = p_spread_method;
    t_gradient->m_transform = p_transform;
    
    r_gradient = t_gradient;
    
    return true;
}

bool OXTGLinearGradient::Apply(SkPaint& r_paint)
{
	SkMatrix t_transform;
    OXTGAffineTransformToSkMatrix(m_transform, t_transform);

    SkPoint t_points[2] = {OXTGPointToSkPoint(m_from), OXTGPointToSkPoint(m_to)};
    sk_sp<SkShader> t_shader =
            SkGradientShader::MakeLinear(t_points,
                                         m_ramp->GetColors(),
                                         m_ramp->GetStops(),
                                         (int)m_ramp->GetLength(),
                                         OXTGGradientSpreadMethodToSkTileMode(m_spread_method),
                                         0,
                                         &t_transform);
    if (t_shader == nullptr)
    {
        return false;
    }

    r_paint.setShader(t_shader);
    
    return true;
}

/**/

bool OXTGRadialGradient::Create(OXTGPoint p_focal_point, OXTGFloat p_radius, OXTGRampRef p_ramp, OXTGGradientSpreadMethod p_spread_method, OXTGAffineTransform p_transform, OXTGGradientRef& r_gradient)
{
    OXTGRadialGradientRef t_gradient = new (nothrow) OXTGRadialGradient;
    if (t_gradient == nullptr)
    {
        return false;
    }
    
    t_gradient->m_focal_point = p_focal_point;
    t_gradient->m_radius = p_radius;
    t_gradient->m_ramp = OXTGRetain(p_ramp);
    t_gradient->m_spread_method = p_spread_method;
    t_gradient->m_transform = p_transform;
    
    r_gradient = t_gradient;
    
    return true;
}

bool OXTGRadialGradient::Apply(SkPaint& r_paint)
{
	SkMatrix t_transform;
    OXTGAffineTransformToSkMatrix(m_transform, t_transform);

    sk_sp<SkShader> t_shader =
            SkGradientShader::MakeRadial(OXTGPointToSkPoint(m_focal_point),
                                         m_radius,
                                         m_ramp->GetColors(),
                                         m_ramp->GetStops(),
                                         (int)m_ramp->GetLength(),
                                         OXTGGradientSpreadMethodToSkTileMode(m_spread_method),
                                         0,
                                         &t_transform);
    if (t_shader == nullptr)
    {
        return false;
    }

    r_paint.setShader(t_shader);
    
    return true;
}

/**/

bool OXTGConicalGradient::Create(OXTGPoint p_center_point, OXTGFloat p_radius, OXTGPoint p_focal_point, OXTGFloat p_focal_radius, OXTGRampRef p_ramp, OXTGGradientSpreadMethod p_spread_method, OXTGAffineTransform p_transform, OXTGGradientRef& r_gradient)
{
    OXTGConicalGradientRef t_gradient = new (nothrow) OXTGConicalGradient;
    if (t_gradient == nullptr)
    {
        return false;
    }
    
    t_gradient->m_center_point = p_center_point;
    t_gradient->m_radius = p_radius;
    t_gradient->m_focal_point = p_focal_point;
    t_gradient->m_focal_radius = p_focal_radius;
    t_gradient->m_ramp = OXTGRetain(p_ramp);
    t_gradient->m_spread_method = p_spread_method;
    t_gradient->m_transform = p_transform;
    
    r_gradient = t_gradient;
    
    return true;
}

bool OXTGConicalGradient::Apply(SkPaint& r_paint)
{
	SkMatrix t_transform;
    OXTGAffineTransformToSkMatrix(m_transform, t_transform);

    sk_sp<SkShader> t_shader =
            SkGradientShader::MakeTwoPointConical(OXTGPointToSkPoint(m_center_point),
                                                  m_radius,
                                                  OXTGPointToSkPoint(m_focal_point),
                                                  m_focal_radius,
                                                  m_ramp->GetColors(),
                                                  m_ramp->GetStops(),
                                                  (int)m_ramp->GetLength(),
                                                  OXTGGradientSpreadMethodToSkTileMode(m_spread_method),
                                                  0,
                                                  &t_transform);
    if (t_shader == nullptr)
    {
        return false;
    }

    r_paint.setShader(t_shader);
    
    return true;
}

/**/

bool OXTGSweepGradient::Create(OXTGPoint p_center, OXTGRampRef p_ramp, OXTGGradientSpreadMethod p_spread_method, OXTGAffineTransform p_transform, OXTGGradientRef& r_gradient)
{
    OXTGSweepGradientRef t_gradient = new (nothrow) OXTGSweepGradient;
    if (t_gradient == nullptr)
    {
        return false;
    }
    
    t_gradient->m_center = p_center;
    t_gradient->m_ramp = OXTGRetain(p_ramp);
    t_gradient->m_spread_method = p_spread_method;
    t_gradient->m_transform = p_transform;
    
    r_gradient = t_gradient;
    
    return true;
}

bool OXTGSweepGradient::Apply(SkPaint& r_paint)
{
	SkMatrix t_transform;
    OXTGAffineTransformToSkMatrix(m_transform, t_transform);

    sk_sp<SkShader> t_shader =
            SkGradientShader::MakeSweep(m_center.x, m_center.y,
                                        m_ramp->GetColors(),
                                        m_ramp->GetStops(),
                                        (int)m_ramp->GetLength(),
                                        0,
                                        &t_transform);
    if (t_shader == nullptr)
    {
        return false;
    }

    r_paint.setShader(t_shader);
    
    return true;
}

bool OXTGGeneralizedGradient::Create(OXTGGradientFunction p_function, OXTGRampRef p_ramp, bool p_mirror, bool p_wrap, uint32_t p_repeats, OXTGAffineTransform p_transform, OXTGImageFilter p_filter, OXTGGradientRef& r_gradient)
{
    OXTGGeneralizedGradientRef t_gradient = new (nothrow) OXTGGeneralizedGradient;
    if (t_gradient == nullptr)
    {
        return false;
    }

    t_gradient->m_function = p_function;
    t_gradient->m_ramp = OXTGRetain(p_ramp);
    t_gradient->m_mirror = p_mirror;
    t_gradient->m_wrap = p_wrap;
    t_gradient->m_repeats = p_repeats;
    t_gradient->m_filter = p_filter;
    t_gradient->m_transform = p_transform;

    r_gradient = t_gradient;
    
    return true;
}

bool OXTGGeneralizedGradient::Apply(SkPaint& r_paint)
{
    return OXTGGeneralizedGradientShaderApply(this, r_paint);
}

////////////////////////////////////////////////////////////////////////////////

static void OXTGDashesDestroy(OXTGDashesRef self)
{
	if (self != NULL)
	{
		OXTMemoryDeleteArray(self -> lengths);
		OXTMemoryDelete(self);
	}
}

bool OXTGDashesCreate(OXTGFloat p_phase, const OXTGFloat *p_lengths, uindex_t p_arity, OXTGDashesRef& r_dashes)
{
	bool t_success;
	t_success = true;
	
	__OXTGDashes *t_dashes;
	t_dashes = NULL;
	if (t_success)
		t_success = OXTMemoryNew(t_dashes);	
	
	OXTGFloat *t_lengths = NULL;
	if (t_success)
		t_success = OXTMemoryNewArray(p_arity, t_lengths);
	
	if (t_success)
	{
		for (uint32_t i = 0; i < p_arity; i++)
			t_lengths[i] = p_lengths[i];
		
		t_dashes -> lengths = t_lengths;
		t_dashes -> count = p_arity;
		t_dashes -> phase = p_phase;
		t_dashes -> references = 1;
	}
	
	if (t_success)
		r_dashes = t_dashes;
	else
	{
		OXTMemoryDeleteArray(t_lengths);
		OXTMemoryDelete(t_dashes);
	}
		
	return t_success;
}

OXTGDashesRef OXTGDashesRetain(OXTGDashesRef self)
{
	if (self != NULL)
		self -> references++;
	return self;	
}

void OXTGDashesRelease(OXTGDashesRef self)
{
	if (self != NULL)
	{
		self -> references--;
		if (self -> references <= 0)
			OXTGDashesDestroy(self);
	}	
}

bool OXTGDashesToSkDashPathEffect(OXTGDashesRef self, sk_sp<SkPathEffect>& r_path_effect)
{
	if (self -> count <= 0)
	{
		r_path_effect = nullptr;
		return true;
	}

    // Skia won't except odd numbers of dashes, so we must replicate in that case.
    uint32_t t_dash_count =
        (self -> count % 2) == 0 ? self -> count : self -> count * 2;

    OXTAutoPointer<SkScalar[]> t_dashes = new (nothrow) SkScalar[t_dash_count];
    if (!t_dashes)
        return false;

    for (uint32_t i = 0; i < t_dash_count; i++)
        t_dashes[i] = OXTGFloatToSkScalar(self -> lengths[i % self -> count]);
    
    sk_sp<SkPathEffect> t_dash_effect =
        SkDashPathEffect::Make(*t_dashes, (int)t_dash_count, OXTGFloatToSkScalar(self -> phase));

    if (t_dash_effect == nullptr)
        return false;

    r_path_effect = t_dash_effect;
    return true;
}

////////////////////////////////////////////////////////////////////////////////

OXTGRectangle OXTGMaskGetBounds(OXTGMaskRef self)
{
	if (self == NULL)
		return OXTGRectangleMake(0.0f, 0.0f, 0.0f, 0.0f);
	
	OXTGRectangle t_bounds;
	t_bounds . origin . x = (OXTGFloat)self -> mask . fBounds . x();
	t_bounds . origin . y = (OXTGFloat)self -> mask . fBounds . y();
	t_bounds . size . width = (OXTGFloat)self -> mask . fBounds . width();
	t_bounds . size . height = (OXTGFloat)self -> mask . fBounds . height();
	
	return t_bounds;
}

////////////////////////////////////////////////////////////////////////////////

void OXTGBlendModesInitialize(void)
{
}

void OXTGBlendModesFinalize(void)
{
}

SkBlendMode OXTGBlendModeToSkBlendMode(OXTGBlendMode p_mode)
{
	switch (p_mode)
	{
	case kOXTGBlendModeClear:
		return SkBlendMode::kClear;
	case kOXTGBlendModeCopy:
	case kOXTGBlendModeSourceOver:
		return SkBlendMode::kSrcOver;
	case kOXTGBlendModeSourceIn:
		return SkBlendMode::kSrcIn;
	case kOXTGBlendModeSourceOut:
		return SkBlendMode::kSrcOut;
	case kOXTGBlendModeSourceAtop:
		return SkBlendMode::kSrcATop;
	case kOXTGBlendModeDestinationOver:
		return SkBlendMode::kDstOver;
	case kOXTGBlendModeDestinationIn:
		return SkBlendMode::kDstIn;
	case kOXTGBlendModeDestinationOut:
		return SkBlendMode::kDstOut;
	case kOXTGBlendModeDestinationAtop:
		return SkBlendMode::kDstATop;
	case kOXTGBlendModeXor:
		return SkBlendMode::kXor;
	case kOXTGBlendModePlusDarker:
	case kOXTGBlendModePlusLighter:
		return SkBlendMode::kPlus;
	case kOXTGBlendModeMultiply:
		return SkBlendMode::kMultiply;
	case kOXTGBlendModeScreen:
		return SkBlendMode::kScreen;
	case kOXTGBlendModeOverlay:
		return SkBlendMode::kOverlay;
	case kOXTGBlendModeDarken:
		return SkBlendMode::kDarken;
	case kOXTGBlendModeLighten:
		return SkBlendMode::kLighten;
	case kOXTGBlendModeColorDodge:
		return SkBlendMode::kColorDodge;
	case kOXTGBlendModeColorBurn:
		return SkBlendMode::kColorBurn;
	case kOXTGBlendModeSoftLight:
		return SkBlendMode::kSoftLight;
	case kOXTGBlendModeHardLight:
		return SkBlendMode::kHardLight;
	case kOXTGBlendModeDifference:
		return SkBlendMode::kDifference;
	case kOXTGBlendModeExclusion:
		return SkBlendMode::kExclusion;
	case kOXTGBlendModeHue:
		return SkBlendMode::kHue;
	case kOXTGBlendModeSaturation:
		return SkBlendMode::kSaturation;
	case kOXTGBlendModeColor:
		return SkBlendMode::kColor;
	case kOXTGBlendModeLuminosity:
		return SkBlendMode::kLuminosity;

	default:
            return SkBlendMode::kSrcOver;
		OXTUnreachableReturn(SkBlendMode::kSrcOver);
	}
}

////////////////////////////////////////////////////////////////////////////////

uint8_t *OXTGMaskAllocImage(size_t p_size)
{
	void *t_image = sk_malloc_flags(SkAlign4(p_size) + 4, 0);
	OXTGMadeWithMemory(t_image != nullptr);
	return static_cast<uint8_t *>(t_image);
}

bool OXTGHasMemoryFor(size_t p_size)
{
	if (p_size <= kOXTMemorySmallBlock)
		return true;
	
	void *t_block;
	if (!OXTMemoryAllocate(p_size, t_block))
		return false;
	OXTMemoryDeallocate(t_block);
	return true;
}

bool OXTGRasterToSkBitmap(const OXTGRaster& p_raster, OXTGPixelOwnershipType p_ownership, SkBitmap& r_bitmap)
{
	bool t_success;
	t_success = true;
	
	if (t_success)
	{		
		SkColorType t_color_type = OXTGRasterFormatToSkBitmapConfig(p_raster . format);
		SkImageInfo t_info = SkImageInfo::Make(p_raster.width, p_raster.height, t_color_type, p_raster.format == kOXTGRasterFormat_xRGB ? kOpaque_SkAlphaType : kPremul_SkAlphaType);
		r_bitmap.setInfo(t_info);
		
		// for non-premultiplied bitmaps, allocate the space then set pixels one by one
		// for premultiplied bitmaps, just set the pixels in the target directly
		// if the copy pixels flag is set, allocate space and copy the pixels from the raster first, then set in target

		// IM-2014-09-16: [[ Bug 13458 ]] Don't copy if we're taking ownership. instead we'll premultiply in place below
		if (p_raster . format == kOXTGRasterFormat_U_ARGB && p_ownership != kOXTGPixelOwnershipTypeTake)
			p_ownership = kOXTGPixelOwnershipTypeCopy;
		
		switch (p_ownership)
		{
			case kOXTGPixelOwnershipTypeBorrow:
				r_bitmap.installPixels(t_info, p_raster.pixels, p_raster.stride);
				break;
				
			case kOXTGPixelOwnershipTypeTake:
            {
                sk_sp<SkData> t_data;
                if (t_success)
                {
                    t_data = SkData::MakeFromMalloc(p_raster.pixels, p_raster.stride * p_raster.height);
                    t_success = t_data != nullptr;
                }
                
				SkMallocPixelRef *t_pixelref = nullptr;
                if (t_success)
                {
                    t_pixelref = SkMallocPixelRef::NewWithData(t_info, p_raster.stride, nullptr, t_data.get());
                    t_success = t_pixelref != nullptr;
                }
                if (t_success)
				{
					r_bitmap.setPixelRef(t_pixelref);
					t_pixelref -> unref();
				}
                
                if (!t_success)
                {
                    if (t_pixelref != NULL)
                        t_pixelref -> unref();
                }
                
                break;
            }
				
			case kOXTGPixelOwnershipTypeCopy:
				t_success = OXTGMadeWithMemory(r_bitmap.tryAllocPixels(t_info));
				break;
		}
	}
	
	if (t_success)
	{
		if (p_raster . format == kOXTGRasterFormat_U_ARGB)
		{
			r_bitmap.lockPixels();
			
			// for non-premultiplied bitmaps, loop through the source bitmap pixel by pixel
			// premultiplying each pixel before writing to destination bitmap
			uint8_t *t_dst_ptr;
			t_dst_ptr = (uint8_t*)r_bitmap.getPixels();
			uint32_t t_dst_stride;
			t_dst_stride = (uint32_t)r_bitmap.rowBytes();
			
			uint8_t *t_src_ptr;
			uint32_t t_src_stride;
			// IM-2014-09-16: [[ Bug 13458 ]] If we're taking ownership then the bitmap pixels are
			//     both source and destination
			if (p_ownership == kOXTGPixelOwnershipTypeTake)
			{
				t_src_ptr = t_dst_ptr;
				t_src_stride = t_dst_stride;
			}
			else
			{
				t_src_ptr = (uint8_t*)p_raster.pixels;
				t_src_stride = p_raster.stride;
			}
			
			for (uint32_t y = 0; y < p_raster . height; y++)
			{
				uint32_t *t_src_pixel;
				t_src_pixel = (uint32_t*)t_src_ptr;
				uint32_t *t_dst_pixel;
				t_dst_pixel = (uint32_t*)t_dst_ptr;
				
				// IM-2014-07-23: [[ Bug 12892 ]] Use OXTGPixel function to premultiply native format pixels
				for (uint32_t x = 0; x < p_raster . width; x++)
					*t_dst_pixel++ = OXTGPixelPreMultiplyNative(*t_src_pixel++);
                
				t_dst_ptr += t_dst_stride;
				t_src_ptr += t_src_stride;
			}
			
			r_bitmap.unlockPixels();
		}
		else if (p_ownership == kOXTGPixelOwnershipTypeCopy)
		{
			// The bitmap's rows are as long as its pixels need, and a raster's
			// may be longer (rows of a wider picture, or rows padded to a
			// word): copying height * stride bytes then wrote past the end
			// of the bitmap. Rows of the same length are copied as before.
			size_t t_dst_stride;
			t_dst_stride = r_bitmap . rowBytes();
			if (r_bitmap . getPixels() == nullptr || p_raster . pixels == nullptr)
				;
			else if (t_dst_stride == p_raster . stride)
				OXTMemoryCopy(r_bitmap . getPixels(), p_raster . pixels, (size_t)p_raster . height * p_raster . stride);
			else
			{
				size_t t_row_bytes;
				t_row_bytes = t_dst_stride < p_raster . stride ? t_dst_stride : p_raster . stride;
				for (uint32_t y = 0; y < p_raster . height; y++)
					OXTMemoryCopy((uint8_t *)r_bitmap . getPixels() + y * t_dst_stride,
								 (const uint8_t *)p_raster . pixels + (size_t)y * p_raster . stride,
								 t_row_bytes);
			}
		}
	}
	
	return t_success;	
}

////////////////////////////////////////////////////////////////////////////////

OXTGPoint OXTGPointApplyAffineTransform(const OXTGPoint& p_point, const OXTGAffineTransform& p_transform)
{
	OXTGPoint t_transformed_pt;
	t_transformed_pt . x = p_transform . a * p_point . x + p_transform . c * p_point . y + p_transform . tx;
	t_transformed_pt . y = p_transform . b * p_point . x + p_transform . d * p_point . y + p_transform . ty;
	return t_transformed_pt;
}

OXTGSize OXTGSizeApplyAffineTransform(const OXTGSize& p_point, const OXTGAffineTransform& p_transform)
{
	OXTGSize t_transformed_pt;
	t_transformed_pt . width = p_transform . a * p_point . width + p_transform . c * p_point . height;
	t_transformed_pt . height = p_transform . b * p_point . width + p_transform . d * p_point . height;
	return t_transformed_pt;
}

OXTGRectangle OXTGRectangleApplyAffineTransform(const OXTGRectangle& p_rect, const OXTGAffineTransform& p_transform)
{
	OXTGRectangle t_transformed_rect;
	if (p_transform . b == 0.0f && p_transform . c == 0.0f)
	{
		// we are just translating or scaling (or both) the rectangle
		// so the basic rectangle shape remains the same, we just need to translate the origin and scale the width and height
		t_transformed_rect . origin = OXTGPointApplyAffineTransform(p_rect . origin, p_transform);
		t_transformed_rect . size = OXTGSizeApplyAffineTransform(p_rect . size, p_transform);

		// OXT-Beyond: a transform that mirrors puts the corner on the other
		// side. The rectangle had a width or a height below 0 then, which
		// nothing that it was given to could do anything with: a flipped
		// picture's imageData was empty, and so was a text on a canvas that
		// is mirrored.
		if (p_transform . a < 0.0f)
		{
			t_transformed_rect . origin . x += t_transformed_rect . size . width;
			t_transformed_rect . size . width = -t_transformed_rect . size . width;
		}
		if (p_transform . d < 0.0f)
		{
			t_transformed_rect . origin . y += t_transformed_rect . size . height;
			t_transformed_rect . size . height = -t_transformed_rect . size . height;
		}
	}
	else
	{
		// we are skewing the rectangle
		// so we'll need to work out where the four new corners of the skewed rectangle lie
		// and then return the rectangle which bounds the new skewed rectangle
		OXTGPoint t_top_left;
		t_top_left = OXTGPointApplyAffineTransform(p_rect . origin, p_transform);
		
		OXTGPoint t_top_right;
		t_top_right . x = p_rect . origin . x + p_rect . size . width;
		t_top_right . y = p_rect . origin . y;
		t_top_right = OXTGPointApplyAffineTransform(t_top_right, p_transform);
		
		OXTGPoint t_bottom_left;
		t_bottom_left . x = p_rect . origin . x;
		t_bottom_left . y = p_rect . origin . y + p_rect . size . height;
		t_bottom_left = OXTGPointApplyAffineTransform(t_bottom_left, p_transform);
		
		OXTGPoint t_bottom_right;
		t_bottom_right . x = p_rect . origin . x + p_rect . size . width;
		t_bottom_right . y = p_rect . origin . y + p_rect . size . height;
		t_bottom_right = OXTGPointApplyAffineTransform(t_bottom_right, p_transform);
		
		OXTGFloat t_max_x;
		t_max_x = OXTMax(OXTMax(OXTMax(t_top_left . x, t_top_right . x), t_bottom_left . x), t_bottom_right . x);
		
		OXTGFloat t_min_x;
		t_min_x = OXTMin(OXTMin(OXTMin(t_top_left . x, t_top_right . x), t_bottom_left . x), t_bottom_right . x);
		
		OXTGFloat t_max_y;
		t_max_y = OXTMax(OXTMax(OXTMax(t_top_left . y, t_top_right . y), t_bottom_left . y), t_bottom_right . y);
		
		OXTGFloat t_min_y;
		t_min_y = OXTMin(OXTMin(OXTMin(t_top_left . y, t_top_right . y), t_bottom_left . y), t_bottom_right . y);
		
		t_transformed_rect . origin . x = t_min_x;
		t_transformed_rect . origin . y = t_min_y;
		t_transformed_rect . size . width = t_max_x - t_min_x;
		t_transformed_rect . size . height = t_max_y - t_min_y;
	}
	return t_transformed_rect;
}

////////////////////////////////////////////////////////////////////////////////

OXTGRectangle OXTGRectangleIntersection(const OXTGRectangle &p_rect_1, const OXTGRectangle &p_rect_2)
{
	OXTGRectangle t_intersection;
	t_intersection . origin . x = OXTMax(p_rect_1 . origin . x, p_rect_2 . origin . x);
	t_intersection . origin . y = OXTMax(p_rect_1 . origin . y, p_rect_2 . origin . y);
	
	OXTGFloat t_right, t_bottom;
	t_right = OXTMin(p_rect_1 . origin . x + p_rect_1 . size . width, p_rect_2 . origin . x + p_rect_2 . size . width);
	t_bottom = OXTMin(p_rect_1 . origin . y + p_rect_1 . size . height, p_rect_2 . origin . y + p_rect_2 . size . height);
	
	t_intersection . size . width = OXTMax(0.0f, t_right - t_intersection . origin . x);
	t_intersection . size . height = OXTMax(0.0f, t_bottom - t_intersection . origin . y);
	
	return t_intersection;
}

OXTGRectangle OXTGRectangleUnion(const OXTGRectangle &p_rect_1, const OXTGRectangle &p_rect_2)
{
	if (OXTGRectangleIsEmpty(p_rect_1))
		return p_rect_2;
	else if (OXTGRectangleIsEmpty(p_rect_2))
		return p_rect_1;
	
	OXTGRectangle t_union;
	t_union . origin . x = OXTMin(p_rect_1 . origin . x, p_rect_2 . origin . x);
	t_union . origin . y = OXTMin(p_rect_1 . origin . y, p_rect_2 . origin . y);
	
	OXTGFloat t_right, t_bottom;
	t_right = OXTMax(p_rect_1 . origin . x + p_rect_1 . size . width, p_rect_2 . origin . x + p_rect_2 . size . width);
	t_bottom = OXTMax(p_rect_1 . origin . y + p_rect_1 . size . height, p_rect_2 . origin . y + p_rect_2 . size . height);
	
	t_union . size . width = t_right - t_union . origin . x;
	t_union . size . height = t_bottom - t_union . origin . y;
	
	return t_union;
}

OXTGIntegerRectangle OXTGIntegerRectangleIntersection(const OXTGIntegerRectangle &p_rect_1, const OXTGIntegerRectangle &p_rect_2)
{
	int32_t t_left, t_top;
	t_left = OXTMax(p_rect_1.origin.x, p_rect_2.origin.x);
	t_top = OXTMax(p_rect_1.origin.y, p_rect_2.origin.y);
	
	// IM-2014-10-22: [[ Bug 13746 ]] Cast to signed ints to fix unsigned arithmetic overflow
	int32_t t_right, t_bottom;
	t_right = OXTMin(p_rect_1.origin.x + (int32_t)p_rect_1.size.width, p_rect_2.origin.x + (int32_t)p_rect_2.size.width);
	t_bottom = OXTMin(p_rect_1.origin.y + (int32_t)p_rect_1.size.height, p_rect_2.origin.y + (int32_t)p_rect_2.size.height);
	
	t_right = OXTMax(t_left, t_right);
	t_bottom = OXTMax(t_top, t_bottom);
	
	return OXTGIntegerRectangleMake(t_left, t_top, t_right - t_left, t_bottom - t_top);
}

OXTGIntegerRectangle OXTGRectangleGetBounds(const OXTGRectangle &p_rect)
{
	int32_t t_left, t_right, t_top, t_bottom;
	t_left = OXTRealToInteger<int32_t>(floor(p_rect.origin.x));
	t_top = OXTRealToInteger<int32_t>(floor(p_rect.origin.y));
	t_right = OXTRealToInteger<int32_t>(ceil(p_rect.origin.x + p_rect.size.width));
	t_bottom = OXTRealToInteger<int32_t>(ceil(p_rect.origin.y + p_rect.size.height));
	
	// (Without a sign, as from one end of the numbers to the other is further than an
	// int32_t goes)
	int32_t t_width, t_height;
	t_width = (int32_t)((uint32_t)t_right - (uint32_t)t_left);
	t_height = (int32_t)((uint32_t)t_bottom - (uint32_t)t_top);
	
	// [[ Bug 11349 ]] Out of bounds content displayed since getting integer
	//   bounds of an empty rect is not empty.
	if (p_rect . size . width == 0.0f || p_rect . size . height == 0.0f)
	{
		t_width = 0;
		t_height = 0;
	}
	
	return OXTGIntegerRectangleMake(t_left, t_top, t_width, t_height);
}

OXTGIntegerRectangle OXTGIntegerRectangleGetTransformedBounds(const OXTGIntegerRectangle &p_rect, const OXTGAffineTransform &p_transform)
{
	return OXTGRectangleGetBounds(OXTGRectangleApplyAffineTransform(OXTGIntegerRectangleToOXTGRectangle(p_rect), p_transform));
}

////////////////////////////////////////////////////////////////////////////////

void OXTGAffineTransformToSkMatrix(const OXTGAffineTransform &p_transform, SkMatrix &r_matrix)
{
	r_matrix . setAll(OXTGFloatToSkScalar(p_transform . a),
					  OXTGFloatToSkScalar(p_transform . c),
					  OXTGFloatToSkScalar(p_transform . tx),
					  OXTGFloatToSkScalar(p_transform . b),
					  OXTGFloatToSkScalar(p_transform . d),
					  OXTGFloatToSkScalar(p_transform . ty),
					  SkIntToScalar(0),
					  SkIntToScalar(0),
					  SK_Scalar1);
}

void OXTGAffineTransformFromSkMatrix(const SkMatrix &p_matrix, OXTGAffineTransform &r_transform)
{
	r_transform . a = p_matrix[0];
	r_transform . c = p_matrix[1];
	r_transform . tx = p_matrix[2];
	r_transform . b = p_matrix[3];
	r_transform . d = p_matrix[4];
	r_transform . ty = p_matrix[5];
}

OXTGAffineTransform OXTGAffineTransformMakeIdentity(void)
{
	OXTGAffineTransform t_transform;
	t_transform . a = 1.0f;
	t_transform . b = 0.0f;
	t_transform . c = 0.0f;
	t_transform . d = 1.0f;
	t_transform . tx = 0.0f;
	t_transform . ty = 0.0f;
	return t_transform;
}

OXTGAffineTransform OXTGAffineTransformMakeRotation(OXTGFloat p_angle)
{
	OXTGAffineTransform t_transform;
	p_angle = OXTGFloatDegreesToRadians(p_angle);
	t_transform . a = OXTGFloatCos(p_angle);
	t_transform . b = OXTGFloatSin(p_angle);
	t_transform . c = -1.0f * t_transform . b;
	t_transform . d = t_transform . a;
	t_transform . tx = 0.0f;
	t_transform . ty = 0.0f;
	return t_transform;
}

OXTGAffineTransform OXTGAffineTransformMakeTranslation(OXTGFloat p_xoffset, OXTGFloat p_yoffset)
{
	OXTGAffineTransform t_transform;
	t_transform . a = 1.0f;
	t_transform . b = 0.0f;
	t_transform . c = 0.0f;
	t_transform . d = 1.0f;
	t_transform . tx = p_xoffset;
	t_transform . ty = p_yoffset;
	return t_transform;
}

OXTGAffineTransform OXTGAffineTransformMakeScale(OXTGFloat p_xscale, OXTGFloat p_yscale)
{
	OXTGAffineTransform t_transform;
	t_transform . a = p_xscale;
	t_transform . b = 0.0f;
	t_transform . c = 0.0f;
	t_transform . d = p_yscale;
	t_transform . tx = 0.0f;
	t_transform . ty = 0.0f;
	return t_transform;
}

OXTGAffineTransform OXTGAffineTransformMakeSkew(OXTGFloat p_xskew, OXTGFloat p_yskew)
{
	return OXTGAffineTransformMake(1, p_yskew, p_xskew, 1, 0, 0);
}

OXTGAffineTransform OXTGAffineTransformConcat(const OXTGAffineTransform& p_transform_1, const OXTGAffineTransform& p_transform_2)
{
	OXTGAffineTransform t_result;
	t_result . a = p_transform_1 . a * p_transform_2 . a + p_transform_1 . c * p_transform_2 . b;
	t_result . b = p_transform_1 . b * p_transform_2 . a + p_transform_1 . d * p_transform_2 . b;
	t_result . c = p_transform_1 . a * p_transform_2 . c + p_transform_1 . c * p_transform_2 . d;
	t_result . d = p_transform_1 . b * p_transform_2 . c + p_transform_1 . d * p_transform_2 . d;
	t_result . tx = p_transform_1 . a * p_transform_2 . tx + p_transform_1 . c * p_transform_2 . ty + p_transform_1 . tx;
	t_result . ty = p_transform_1 . b * p_transform_2 . tx + p_transform_1 . d * p_transform_2 . ty + p_transform_1 . ty;
	return t_result;
}

OXTGAffineTransform OXTGAffineTransformPreRotate(const OXTGAffineTransform &p_transform, OXTGFloat p_angle)
{
	return OXTGAffineTransformConcat(OXTGAffineTransformMakeRotation(p_angle), p_transform);
}

OXTGAffineTransform OXTGAffineTransformPreTranslate(const OXTGAffineTransform &p_transform, OXTGFloat p_xoffset, OXTGFloat p_yoffset)
{
	return OXTGAffineTransformConcat(OXTGAffineTransformMakeTranslation(p_xoffset, p_yoffset), p_transform);
}

OXTGAffineTransform OXTGAffineTransformPostTranslate(const OXTGAffineTransform &p_transform, OXTGFloat p_xoffset, OXTGFloat p_yoffset)
{
	return OXTGAffineTransformConcat(p_transform, OXTGAffineTransformMakeTranslation(p_xoffset, p_yoffset));
}

OXTGAffineTransform OXTGAffineTransformPreScale(const OXTGAffineTransform &p_transform, OXTGFloat p_xscale, OXTGFloat p_yscale)
{
	return OXTGAffineTransformConcat(OXTGAffineTransformMakeScale(p_xscale, p_yscale), p_transform);
}

OXTGAffineTransform OXTGAffineTransformPostScale(const OXTGAffineTransform &p_transform, OXTGFloat p_xscale, OXTGFloat p_yscale)
{
	return OXTGAffineTransformConcat(p_transform, OXTGAffineTransformMakeScale(p_xscale, p_yscale));
}

OXTGAffineTransform OXTGAffineTransformPreSkew(const OXTGAffineTransform &p_transform, OXTGFloat p_xskew, OXTGFloat p_yskew)
{
	return OXTGAffineTransformConcat(OXTGAffineTransformMakeSkew(p_xskew, p_yskew), p_transform);
}

OXTGAffineTransform OXTGAffineTransformInvert(const OXTGAffineTransform& p_transform)
{
	OXTGFloat t_det = p_transform.a * p_transform.d - p_transform.c * p_transform.b;

	OXTAssert(t_det != 0.0);

	OXTGAffineTransform t_result;
	//t_result.a = p_transform.d / t_det;
	//t_result.b = -p_transform.b / t_det;
	//t_result.c = -p_transform.c / t_det;
	//t_result.d = p_transform.a / t_det;
	//t_result.tx = (p_transform.c * p_transform.ty - p_transform.tx * p_transform.d) / t_det;
	//t_result.ty = (p_transform.tx * p_transform.b - p_transform.a * p_transform.ty) / t_det;

	OXTGFloat t_a = p_transform.a / t_det;
	OXTGFloat t_b = p_transform.b / t_det;
	OXTGFloat t_c = p_transform.c / t_det;
	OXTGFloat t_d = p_transform.d / t_det;

	t_result.a = t_d;
	t_result.b = -t_b;
	t_result.c = -t_c;
	t_result.d = t_a;
	t_result.tx = t_c * p_transform.ty - p_transform.tx * t_d;
	t_result.ty = p_transform.tx * t_b - t_a * p_transform.ty;
	return t_result;
}

//////////

OXTGAffineTransform OXTGAffineTransformFromRectangles(const OXTGRectangle &p_a, const OXTGRectangle &p_b)
{
	OXTGFloat t_x_scale, t_y_scale;
	t_x_scale = p_b.size.width / p_a.size.width;
	t_y_scale = p_b.size.height / p_a.size.height;
	
	OXTGFloat t_dx, t_dy;
	t_dx = p_b.origin.x - (p_a.origin.x * t_x_scale);
	t_dy = p_b.origin.y - (p_a.origin.y * t_y_scale);
	
	return OXTGAffineTransformMake(t_x_scale, 0, 0, t_y_scale, t_dx, t_dy);
}

////////////////////////////////////////////////////////////////////////////////

bool OXTGPaintCreateWithSolidColor(OXTGFloat p_red, OXTGFloat p_green, OXTGFloat p_blue, OXTGFloat p_alpha, OXTGPaintRef& r_paint)
{
    return OXTGSolidColor::Create(p_red, p_green, p_blue, p_alpha, (OXTGSolidColorRef&)r_paint);
}

bool OXTGPaintCreateWithPattern(OXTGImageRef p_image, OXTGAffineTransform p_transform, OXTGImageFilter p_filter, OXTGPaintRef& r_paint)
{
    return OXTGPattern::Create(p_image, p_transform, p_filter, (OXTGPatternRef&)r_paint);
}

bool OXTGPaintCreateWithGradient(OXTGGradientFunction p_function, const OXTGFloat* p_stops, const OXTGColor* p_colors, uindex_t p_ramp_length, bool p_mirror, bool p_wrap, uint32_t p_repeats, OXTGAffineTransform p_transform, OXTGImageFilter p_filter, OXTGPaintRef& r_paint)
{
    bool t_success = true;
    OXTGRampRef t_ramp = nullptr;
    OXTGGradientRef t_gradient = nullptr;
    
    /* If the gradient is Skia-supported and the image filter is none, then use
     * Skia shaders, else use our generalized gradient shader. */
    if (p_function < kOXTGLegacyGradientDiamond && p_filter == kOXTGImageFilterNone)
    {
        OXTGGradientSpreadMethod t_spread = kOXTGGradientSpreadMethodPad;
        OXTGFloat t_gradient_scale = 1.0;
        size_t t_repeats = OXTMax(1U, p_repeats);
        if (p_wrap)
        {
            t_spread = kOXTGGradientSpreadMethodRepeat;
        }
        if (t_repeats == 1 && !p_mirror)
        {
            if (!OXTGRamp::Create(p_stops, p_colors, p_ramp_length, t_ramp))
            {
                return false;
            }
        }
        else
        {
            if (p_wrap && p_mirror && p_function != kOXTGGradientFunctionSweep)
            {
                t_gradient_scale = 2.0 / t_repeats;
                t_repeats = 2;
            }
            
            // The ramp is written out once for each repeat. A widget can
            // ask for any number of repeats, and thousands of millions of
            // them took all the memory there is, or all the time; past
            // sixteen million stops there is no paint, as when the memory
            // for one cannot be had.
            if (t_repeats > ((size_t)1 << 24) / (p_ramp_length != 0 ? p_ramp_length : 1))
            {
                return false;
            }
            
            uindex_t t_length = p_ramp_length * (uindex_t)t_repeats;
            OXTGFloat t_scale = OXTGFloat(1) / t_repeats;
            OXTAutoArray<OXTGColor> t_colors;
            OXTAutoArray<OXTGFloat> t_stops;
            if (!t_colors.Extend(t_length) ||
                !t_stops.Extend(t_length))
            {
                return false;
            }
            
            for(uindex_t i = 0; i < t_repeats; i++)
            {
                // Offset added to stops
                OXTGFloat t_offset = t_scale * i;
                
                // If mirrored, odd-numbered repeats need to be handled specially
                if (p_mirror && (i % 2))
                {
                    // Copy the colours and stops in reverse order
                    for (uindex_t j = 0; j < p_ramp_length; j++)
                    {
                        t_colors[i * p_ramp_length + j] = p_colors[p_ramp_length - j - 1];
                        t_stops[i * p_ramp_length + j] = t_offset + t_scale * (1 - p_stops[p_ramp_length - j - 1]);
                    }
                }
                else
                {
                    // Copy the colours and stops in original order
                    for (uindex_t j = 0; j < p_ramp_length; j++)
                    {
                        t_colors[i * p_ramp_length + j] = p_colors[j];
                        t_stops[i * p_ramp_length + j] = t_offset + t_scale * p_stops[j];
                    }
                }
            }
            
            if (!OXTGRamp::Create(t_stops.Ptr(), t_colors.Ptr(), t_length, t_ramp))
            {
                return false;
            }
        }
        
        switch(p_function)
        {
            case kOXTGLegacyGradientXY:
            case kOXTGLegacyGradientSpiral:
            case kOXTGLegacyGradientSqrtXY:
            case kOXTGLegacyGradientDiamond:
                t_success = false;
                break;
            case kOXTGGradientFunctionLinear:
                t_success = OXTGLinearGradient::Create({0, 0}, {t_gradient_scale, 0}, t_ramp, t_spread, p_transform, t_gradient);
                break;
            case kOXTGGradientFunctionRadial:
                t_success = OXTGRadialGradient::Create({0, 0}, t_gradient_scale, t_ramp, t_spread, p_transform, t_gradient);
                break;
            case kOXTGGradientFunctionSweep:
                t_success = OXTGSweepGradient::Create({0, 0}, t_ramp, t_spread, p_transform, t_gradient);
                break;
        }
    }
    else
    {
        if (!OXTGRamp::Create(p_stops, p_colors, p_ramp_length, t_ramp))
        {
            return false;
        }
        
        t_success = OXTGGeneralizedGradient::Create(p_function, t_ramp, p_mirror, p_wrap, p_repeats, p_transform, p_filter, t_gradient);
    }
    
    if (t_success)
    {
        r_paint = t_gradient;
    }
    
    OXTGRelease(t_ramp);
    
    return t_success;
}

void OXTGPaintRelease(OXTGPaintRef paint)
{
    OXTGRelease(paint);
}
