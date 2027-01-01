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

// What a card draws, for a printer that the engine drives itself: which marks its
// device can do, and those as its paths, pictures and groups. The text is in
// customprinter-text.cpp.

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "customprinter-context.h"

#include "exec.h"
#include "path.h"
#include "pathprivate.h"
#include "gradient.h"
#include "imagelist.h"
#include "graphics_util.h"

////////////////////////////////////////////////////////////////////////////////

static bool OXTCustomPrinterBlendModeFromInk(uint1 p_function, OXTCustomPrinterBlendMode& r_mode)
{
	switch(p_function)
	{
	case GXcopy: r_mode = kOXTCustomPrinterBlendSrcOver; break;
	case GXblendSrc: r_mode = kOXTCustomPrinterBlendSrc; break;
	case GXblendDst: r_mode = kOXTCustomPrinterBlendDst; break;
	case GXblendSrcOver: r_mode = kOXTCustomPrinterBlendSrcOver; break;
	case GXblendDstOver: r_mode = kOXTCustomPrinterBlendDstOver; break;
	case GXblendSrcIn: r_mode = kOXTCustomPrinterBlendSrcIn; break;
	case GXblendDstIn: r_mode = kOXTCustomPrinterBlendDstIn; break;
	case GXblendSrcOut: r_mode = kOXTCustomPrinterBlendSrcOut; break;
	case GXblendDstOut: r_mode = kOXTCustomPrinterBlendDstOut; break;
	case GXblendSrcAtop: r_mode = kOXTCustomPrinterBlendSrcAtop; break;
	case GXblendDstAtop: r_mode = kOXTCustomPrinterBlendDstAtop; break;
	case GXblendXor: r_mode = kOXTCustomPrinterBlendXor; break;
	case GXblendPlus: r_mode = kOXTCustomPrinterBlendPlus; break;
	case GXblendMultiply: r_mode = kOXTCustomPrinterBlendMultiply; break;
	case GXblendScreen: r_mode = kOXTCustomPrinterBlendScreen; break;
	case GXblendOverlay: r_mode = kOXTCustomPrinterBlendOverlay; break;
	case GXblendDarken: r_mode = kOXTCustomPrinterBlendDarken; break;
	case GXblendLighten: r_mode = kOXTCustomPrinterBlendLighten; break;
	case GXblendDodge: r_mode = kOXTCustomPrinterBlendDodge; break;
	case GXblendBurn: r_mode = kOXTCustomPrinterBlendBurn; break;
	case GXblendHardLight: r_mode = kOXTCustomPrinterBlendHardLight; break;
	case GXblendSoftLight: r_mode = kOXTCustomPrinterBlendSoftLight; break;
	case GXblendDifference: r_mode = kOXTCustomPrinterBlendDifference; break;
	case GXblendExclusion: r_mode = kOXTCustomPrinterBlendExclusion; break;
	default:
		return false;
	}
	return true;
}

static bool OXTCustomPrinterGradientFromOXTGradient(OXTGradientFillKind p_kind, OXTCustomPrinterGradientType& r_type)
{
	switch(p_kind)
	{
	case kOXTGradientKindLinear: r_type = kOXTCustomPrinterGradientLinear; break;
	case kOXTGradientKindRadial: r_type = kOXTCustomPrinterGradientRadial; break;
	case kOXTGradientKindConical: r_type = kOXTCustomPrinterGradientConical; break;
	case kOXTGradientKindDiamond: r_type = kOXTCustomPrinterGradientDiamond; break;
	case kOXTGradientKindSpiral: r_type = kOXTCustomPrinterGradientSpiral; break;
	case kOXTGradientKindXY: r_type = kOXTCustomPrinterGradientXY; break;
	case kOXTGradientKindSqrtXY: r_type = kOXTCustomPrinterGradientSqrtXY; break;
	default:
		return false;
	}

	return true;
}

////////////////////////////////////////////////////////////////////////////////

static OXTCustomPrinterTransform OXTCustomPrinterTransformFromOXTGAffineTransform(const OXTGAffineTransform &p_transform)
{
	OXTCustomPrinterTransform t_transform;
	t_transform.scale_x = p_transform.a;
	t_transform.skew_x = p_transform.c;
	t_transform.translate_x = p_transform.tx;
	t_transform.skew_y = p_transform.b;
	t_transform.scale_y = p_transform.d;
	t_transform.translate_y = p_transform.ty;

	return t_transform;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTCustomPrinterImageFromOXTGImage(OXTGImageRef p_image, OXTCustomPrinterImage &r_image, void *&r_pixel_cache)
{
	OXTGRaster t_raster;
	if (!OXTGImageGetRaster(p_image, t_raster))
		return false;
	
	void *t_pixels;
	t_pixels = nil;
	
	void *t_pixel_cache;
	t_pixel_cache = nil;

#if kOXTCustomPrinterImagePixelFormat == kOXTGPixelFormatNative
    t_pixels = t_raster.pixels;
#else
    if (!OXTMemoryAllocate(t_raster.stride * t_raster.height, t_pixel_cache))
        return false;
    
    uint8_t *t_src;
    t_src = (uint8_t*)t_raster.pixels;
    
    uint8_t *t_dst;
    t_dst = (uint8_t*)t_pixel_cache;
    
    for (uint32_t i = 0; i < t_raster.height; i++)
    {
        uint32_t *t_src_row;
        t_src_row = (uint32_t*)t_src;
        
        uint32_t *t_dst_row;
        t_dst_row = (uint32_t*)t_dst;
        
		for (uint32_t j = 0; j < t_raster.width; j++)
			*t_dst_row++ = OXTGPixelFromNative(kOXTCustomPrinterImagePixelFormat, *t_src_row++);
		
        t_src += t_raster.stride;
        t_dst += t_raster.stride;
    }
    
    t_pixels = t_pixel_cache;
#endif

	// Fill in the printer image info
	r_image.width = t_raster.width;
	r_image.height = t_raster.height;
	
	bool t_mask, t_alpha;
	t_mask = !OXTGImageIsOpaque(p_image);
	t_alpha = t_mask && OXTGImageHasPartialTransparency(p_image);
	// IM-2014-06-26: [[ Bug 12699 ]] Set image type appropriately.
	r_image . type = t_alpha ? kOXTCustomPrinterImageRawARGB : (t_mask ? kOXTCustomPrinterImageRawMRGB : kOXTCustomPrinterImageRawXRGB);
	r_image . id = (uint32_t)(intptr_t)p_image;
	r_image . data = t_pixels;
	r_image . data_size = t_raster.stride * t_raster.height;
	
	r_pixel_cache = t_pixel_cache;
	
	return true;
}

////////////////////////////////////////////////////////////////////////////////

OXTCustomMetaContext::OXTCustomMetaContext(const OXTRectangle& p_page)
	: OXTMetaContext(p_page)
{
	m_composite_context = nil;
}

OXTCustomMetaContext::~OXTCustomMetaContext(void)
{
	OXTGContextRelease(m_composite_context);
}

bool OXTCustomMetaContext::render(OXTCustomPrintingDevice *p_device, const OXTPrinterRectangle& p_src_rect, const OXTPrinterRectangle& p_dst_rect, const OXTPrinterRectangle& p_page_rect)
{
	// OXT-Beyond: nothing of a card, or a card made as small as nothing, leaves the page as it
	//   is. (There is no scale for that. The job failed, with all its pages.)
	if (OXTPrinterRectangleIsEmpty(p_src_rect) || OXTPrinterRectangleIsEmpty(p_dst_rect))
		return true;

	m_execute_error = false;
	m_device = p_device;
	m_scale_x = (p_dst_rect . right - p_dst_rect . left) / (p_src_rect . right - p_src_rect . left);
	m_scale_y = (p_dst_rect . bottom - p_dst_rect . top) / (p_src_rect . bottom - p_src_rect . top);
	m_translate_x = -p_src_rect . left * m_scale_x + p_dst_rect . left;
	m_translate_y = -p_src_rect . top * m_scale_y + p_dst_rect . top;

	m_page_rect = p_page_rect;

	// Run the display list
	execute();

	return !m_execute_error;
}

bool OXTCustomMetaContext::candomark(OXTMark *p_mark)
{
	// If an error has occurred during this execution, just return true to minimize
	// unnecessary rasterization (this is to make up for a lack of error handling
	// during the super-classes execution process).
	if (m_execute_error)
		return true;

	// This method is called for every mark to see if it needs rasterization.
	switch(p_mark -> type)
	{
	case MARK_TYPE_LINE:
	case MARK_TYPE_POLYGON:
	case MARK_TYPE_TEXT:
	case MARK_TYPE_RECTANGLE:
	case MARK_TYPE_ROUND_RECTANGLE:
	case MARK_TYPE_ARC:
	case MARK_TYPE_PATH:
		{
			OXTCustomPrinterPaint t_paint;

			// Check to see if its a gradient
			if (p_mark -> fill -> gradient != nil)
			{
				if (!OXTCustomPrinterGradientFromOXTGradient((OXTGradientFillKind)p_mark -> fill -> gradient -> kind, t_paint . gradient . type))
					return false;

				t_paint . type = kOXTCustomPrinterPaintGradient;

				return m_device -> CanRenderPaint(t_paint);
			}

			// Check to see if its a pattern
			if (p_mark -> fill -> style == FillTiled)
			{
				t_paint . type = kOXTCustomPrinterPaintPattern;
				t_paint . pattern . image . type = kOXTCustomPrinterImageRawARGB;
				return m_device -> CanRenderPaint(t_paint);
			}

			// It is a solid color. (OXT-Beyond: the dots of FillStippled and
			// FillOpaqueStippled do not come here. They were printed black.)
			return true;
		}
	case MARK_TYPE_IMAGE:
		{
			// Devices have to support unmasked images (otherwise we couldn't
			// rasterize!).
			bool t_mask, t_alpha;
			t_mask = !OXTGImageIsOpaque(p_mark->image.descriptor.image);
			t_alpha = t_mask && OXTGImageHasPartialTransparency(p_mark->image.descriptor.image);

			if (!t_mask)
				return true;

			// Now check to see if the appropriate type of masked (raw) image
			// is supported.
			OXTCustomPrinterImage t_image;
			if (t_alpha)
				t_image . type = kOXTCustomPrinterImageRawARGB;
			else
				t_image . type = kOXTCustomPrinterImageRawMRGB;

			return m_device -> CanRenderImage(t_image);
		}
	case MARK_TYPE_THEME:
		// These have to be rasterized!
		return false;
	case MARK_TYPE_GROUP:
		{
			// If the group has effects we can't do it (yet!)
			if (p_mark -> group . effects != nil)
				return false;

			// If the blend mode isn't a custom printer supported one, we can't
			// do it.
			OXTCustomPrinterBlendMode t_blend_mode;
			if (!OXTCustomPrinterBlendModeFromInk(p_mark -> group . function, t_blend_mode))
				return false;

			// Otherwise fill in the custom group struct and ask our device
			OXTCustomPrinterGroup t_group;
			t_group . blend_mode = t_blend_mode;
			t_group . opacity = p_mark -> group . opacity / 255.0;
			return m_device -> CanRenderGroup(t_group);
		}
	case MARK_TYPE_LINK:
		// We can always render links natively - even if this is a no-op.
		return true;
	case MARK_TYPE_END:
		// Unknown mark so return false.
		return false;
	}

	OXTUnreachableReturn(false);
}

// Where the path of a shape with bounds is, as the screen has it (graphicscontext.cpp): half the
// width of the border is taken off each side, and what is as thin as its border has nothing in
// between. (A border of no width is one dot wide.)
struct OXTCustomPrinterShape
{
	// What the path is made for. It takes half a dot off each side by itself when adjust is true
	OXTRectangle bounds;
	bool adjust;

	// The sides of the path
	int32_t width;
	int32_t height;

	OXTCustomPrinterShape(const OXTRectangle& p_rect, uint32_t p_inset, bool p_stroke)
	{
		if (p_stroke && p_inset == 0)
			p_inset = 1;

		int32_t t_half, t_rest;
		t_half = p_inset / 2;
		t_rest = p_inset % 2;

		adjust = t_rest != 0;
		width = OXTMax(0, (int32_t)p_rect . width - (int32_t)p_inset);
		height = OXTMax(0, (int32_t)p_rect . height - (int32_t)p_inset);

		// (there is nothing of a shape without a width or a height)
		if (p_rect . width == 0 || p_rect . height == 0)
			width = height = 0;

		bounds = OXTRectangleMake(p_rect . x + t_half, p_rect . y + t_half, width + t_rest, height + t_rest);
	}

	// Nothing for what is inside of a rectangle that is as thin as its border, and a line for
	// the border itself. Nil where it is not as thin
	OXTPath *thinpath(bool p_stroke) const
	{
		if (width != 0 && height != 0)
			return nil;
		if (!p_stroke || width == height)
			return OXTPath::create_empty();
		return OXTPath::create_line(bounds . x, bounds . y, bounds . x + width, bounds . y + height, adjust);
	}
};

void OXTCustomMetaContext::domark(OXTMark *p_mark)
{
	// If an error has occurred, we do nothing.
	if (m_execute_error)
		return;

	switch(p_mark -> type)
	{
	case MARK_TYPE_LINE:
		{
			OXTPath *t_path;
			t_path = OXTPath::create_line(p_mark -> line . start . x, p_mark -> line . start . y, p_mark -> line . end . x, p_mark -> line . end . y, true);
			if (t_path != nil)
			{
				dopathmark(p_mark, t_path);
				t_path -> release();
			}
			else
				m_execute_error = true;
		}
		break;
	case MARK_TYPE_POLYGON:
		{
			OXTPath *t_path;
			if (p_mark -> polygon . closed)
				t_path = OXTPath::create_polygon(p_mark -> polygon . vertices, p_mark -> polygon . count, true);
			else
				t_path = OXTPath::create_polyline(p_mark -> polygon . vertices, p_mark -> polygon . count, true);
			if (t_path != nil)
			{
				dopathmark(p_mark, t_path);
				t_path -> release();
			}
			else
				m_execute_error = true;
		}
		break;
	case MARK_TYPE_TEXT:
		dotextmark(p_mark);
		break;
	case MARK_TYPE_RECTANGLE:
		{
			OXTCustomPrinterShape t_shape(p_mark -> rectangle . bounds, p_mark -> rectangle . inset, p_mark -> stroke != nil);
			
			OXTPath *t_path;
			t_path = t_shape . thinpath(p_mark -> stroke != nil);
			if (t_path == nil)
				t_path = OXTPath::create_rectangle(t_shape . bounds, t_shape . adjust);
			if (t_path != nil)
			{
				dopathmark(p_mark, t_path);
				t_path -> release();
			}
			else
				m_execute_error = true;
		}
		break;
	case MARK_TYPE_ROUND_RECTANGLE:
		{
			OXTCustomPrinterShape t_shape(p_mark -> round_rectangle . bounds, p_mark -> round_rectangle . inset, p_mark -> stroke != nil);
			
			OXTPath *t_path;
			t_path = t_shape . thinpath(p_mark -> stroke != nil);
			if (t_path == nil)
				t_path = OXTPath::create_rounded_rectangle(t_shape . bounds, p_mark -> round_rectangle . radius, t_shape . adjust);
			if (t_path != nil)
			{
				dopathmark(p_mark, t_path);
				t_path -> release();
			}
			else
				m_execute_error = true;
		}
		break;
	case MARK_TYPE_ARC:
		{
			OXTCustomPrinterShape t_shape(p_mark -> arc . bounds, p_mark -> arc . inset, p_mark -> stroke != nil);
			
			// (the screen shows nothing of one that is as thin as its border, its border neither)
			OXTPath *t_path;
			if (t_shape . width == 0 || t_shape . height == 0)
				t_path = OXTPath::create_empty();
			else if (p_mark -> arc . complete)
				t_path = OXTPath::create_segment(t_shape . bounds, p_mark -> arc . start, p_mark -> arc . angle, t_shape . adjust);
			else
				t_path = OXTPath::create_arc(t_shape . bounds, p_mark -> arc . start, p_mark -> arc . angle, t_shape . adjust);
			if (t_path != nil)
			{
				dopathmark(p_mark, t_path);
				t_path -> release();
			}
			else
				m_execute_error = true;
		}
		break;
	case MARK_TYPE_PATH:
		dorawpathmark(p_mark, p_mark -> path . commands, p_mark -> path . command_count, p_mark -> path . ordinates, p_mark -> path . point_count, p_mark -> path . evenodd);
		break;

	case MARK_TYPE_IMAGE:
		doimagemark(p_mark);
		break;

	case MARK_TYPE_GROUP:
		{
			// Work out the custom group properties
			OXTCustomPrinterGroup t_group;
			// (An ink that is not a way to blend leaves it so)
			t_group . blend_mode = kOXTCustomPrinterBlendSrcOver;
			OXTCustomPrinterBlendModeFromInk(p_mark -> group . function, t_group . blend_mode);
			t_group . opacity = p_mark -> group . opacity / 255.0;
			compute_clip(p_mark -> clip, t_group . region);

			// If the opacity if not 1, or the blend mode is not srcOver then we
			// generate a group. Otherwise, there's no need.
			if (t_group . opacity != 1.0 || t_group . blend_mode != kOXTCustomPrinterBlendSrcOver)
			{
				if (!m_execute_error &&
					!m_device -> BeginGroup(t_group))
					m_execute_error = true;

				if (!m_execute_error)
					executegroup(p_mark);

				if (!m_execute_error &&
					!m_device -> EndGroup())
					m_execute_error = true;
			}
			else
				executegroup(p_mark);
		}
		break;

	case MARK_TYPE_LINK:
		dolinkmark(p_mark);
		break;

	default:
		break;
	}
}

void OXTCustomMetaContext::doimagemark(OXTMark *p_mark)
{
	// See if we can render the image using the original text
	OXTCustomPrinterImageType t_image_type;
	t_image_type = kOXTCustomPrinterImageNone;
	if (p_mark -> image . descriptor . data_type != kOXTImageDataNone)
	{
		switch(p_mark -> image . descriptor . data_type)
		{
		case kOXTImageDataGIF: t_image_type = kOXTCustomPrinterImageGIF; break;
		case kOXTImageDataPNG: t_image_type = kOXTCustomPrinterImagePNG; break;
		case kOXTImageDataJPEG: t_image_type = kOXTCustomPrinterImageJPEG; break;
		default: assert(false);
		}

		OXTCustomPrinterImage t_image;
		t_image . type = t_image_type;
		if (!m_device -> CanRenderImage(t_image))
			t_image_type = kOXTCustomPrinterImageNone;
	}

	void *t_pixel_cache;
	t_pixel_cache = nil;
	
	// Fill in the printer image info
	OXTCustomPrinterImage t_image;
	if (!m_execute_error)
	{
		if (t_image_type == kOXTCustomPrinterImageNone)
		{
			if (!OXTCustomPrinterImageFromOXTGImage(p_mark -> image . descriptor . image, t_image, t_pixel_cache))
				m_execute_error = true;
		}
		else
		{
			t_image . type = t_image_type;
			t_image . id = (uint32_t)(intptr_t)p_mark -> image . descriptor . data_bits;
			t_image . data = p_mark -> image . descriptor . data_bits;
			t_image . data_size = p_mark -> image . descriptor . data_size;
			t_image . width = OXTGImageGetWidth(p_mark -> image . descriptor . image);
			t_image . height = OXTGImageGetHeight(p_mark -> image . descriptor . image);
		}
	}
	
	if (!m_execute_error)
	{
		// Compute the transform that is needed - this transform goes from image
		// space to page space.
		// IM-2014-06-26: [[ Bug 12699 ]] Rework to ensure transforms are applied in the correct order - page transform -> image offset -> image transform
		OXTGAffineTransform t_transform;
		t_transform = OXTGAffineTransformMake(m_scale_x, 0, 0, m_scale_y, m_translate_x, m_translate_y);
		t_transform = OXTGAffineTransformConcat(t_transform, OXTGAffineTransformMakeTranslation(p_mark -> image . dx - p_mark -> image . sx, p_mark -> image . dy - p_mark -> image . sy));
		if (p_mark -> image . descriptor . has_transform)
			t_transform = OXTGAffineTransformConcat(t_transform, p_mark -> image . descriptor . transform);

		// OXT-Beyond: an image with two pixels to a point was printed twice as large
		t_transform = OXTGAffineTransformConcat(t_transform, OXTGAffineTransformMakeScale(1 / p_mark -> image . xscale(), 1 / p_mark -> image . yscale()));

		// Compute the clip that is needed - the mark alreay has the appropriate clip set.
		OXTCustomPrinterRectangle t_clip;
		compute_clip(p_mark -> clip, t_clip);

		// Render the primitive
		if (!m_device -> DrawImage(t_image, OXTCustomPrinterTransformFromOXTGAffineTransform(t_transform), t_clip))
			m_execute_error = true;
	}
	
	if (t_pixel_cache != nil)
		OXTMemoryDeallocate(t_pixel_cache);
}

void OXTCustomMetaContext::dolinkmark(OXTMark *p_mark)
{
	OXTCustomPrinterRectangle t_region;
	compute_clip(p_mark -> link . region, t_region);
	if (p_mark -> link . text == NULL ||
		!m_device -> MakeLink(t_region, p_mark -> link . text, kOXTCustomPrinterLinkUnspecified))
		m_execute_error = true;
}

#define SCALE 4

bool OXTCustomMetaContext::begincomposite(const OXTRectangle &p_mark_clip, OXTGContextRef &r_context)
{
	bool t_success = true;

	OXTGContextRef t_gcontext = nil;

	// TODO: Make the rasterization scale depend in some way on current scaling,
	//   after all there's no point in making a large rasterized bitmap if it ends
	//   up being printed really really small!
	uint4 t_scale;
	t_scale = SCALE;

	uint32_t t_width = p_mark_clip.width * t_scale;
	uint32_t t_height = p_mark_clip.height * t_scale;

	if (t_success)
		t_success = OXTGContextCreate(t_width, t_height, true, t_gcontext);

	if (t_success)
	{
		OXTGContextScaleCTM(t_gcontext, t_scale, t_scale);
		OXTGContextTranslateCTM(t_gcontext, -(OXTGFloat)p_mark_clip . x, -(OXTGFloat)p_mark_clip . y);
		
		m_composite_context = t_gcontext;
		m_composite_rect = p_mark_clip;
		m_composite_scale = t_scale;
		
		r_context = m_composite_context;
	}

	m_execute_error = !t_success;
	
	return t_success;
}

bool OXTCustomMetaContext::cancompositeclear(void)
{
	OXTCustomPrinterImage t_image;
	t_image . type = kOXTCustomPrinterImageRawARGB;
	return m_device -> CanRenderImage(t_image);
}

void OXTCustomMetaContext::endcomposite(void)
{
	bool t_success = true;
	
	OXTGImageRef t_image;
	t_image = nil;
	
	t_success = nil != m_composite_context;
	
	if (t_success)
		t_success = OXTGContextCopyImage(m_composite_context, t_image);
	
	OXTGContextRelease(m_composite_context);
	m_composite_context = nil;
	
	void *t_pixel_cache;
	t_pixel_cache = nil;
	
	if (t_success)
	{
		// The picture hides only what is behind the things that are in it, which how clear
		// each pixel is says
		OXTCustomPrinterImage t_img_data;
		
		t_success = OXTCustomPrinterImageFromOXTGImage(t_image, t_img_data, t_pixel_cache);
		
		OXTCustomPrinterTransform t_img_transform;
		t_img_transform . scale_x = m_scale_x / m_composite_scale;
		t_img_transform . scale_y = m_scale_y / m_composite_scale;
		t_img_transform . skew_x = 0.0;
		t_img_transform . skew_y = 0.0;
		t_img_transform . translate_x = m_scale_x * m_composite_rect . x + m_translate_x;
		t_img_transform . translate_y = m_scale_y * m_composite_rect . y + m_translate_y;
		
		OXTCustomPrinterRectangle t_img_clip;
		compute_clip(m_composite_rect, t_img_clip);
		
		if (t_success)
			t_success = m_device -> DrawImage(t_img_data, t_img_transform, t_img_clip);
	}

	if (t_image != nil)
		OXTGImageRelease(t_image);
	
	if (t_pixel_cache != nil)
		OXTMemoryDeallocate(t_pixel_cache);
	
	m_execute_error = !t_success;
}

void OXTCustomMetaContext::dofillbehind(OXTMark *p_mark, const OXTRectangle& p_rect, OXTMarkFill *p_fill)
{
	OXTPath *t_path;
	t_path = OXTPath::create_rectangle(p_rect, false);
	if (t_path == nil)
	{
		m_execute_error = true;
		return;
	}

	OXTMarkStroke *t_stroke;
	t_stroke = p_mark -> stroke;
	OXTMarkFill *t_fill;
	t_fill = p_mark -> fill;

	p_mark -> stroke = nil;
	p_mark -> fill = p_fill;
	dopathmark(p_mark, t_path);
	p_mark -> stroke = t_stroke;
	p_mark -> fill = t_fill;

	t_path -> release();
}

void OXTCustomMetaContext::dopathmark(OXTMark *p_mark, OXTPath *p_path)
{
	uint32_t t_command_count, t_point_count;
	p_path -> get_lengths(t_command_count, t_point_count);
	dorawpathmark(p_mark, p_path -> get_commands(), t_command_count, p_path -> get_ordinates(), t_point_count, false);
}

void OXTCustomMetaContext::dorawpathmark(OXTMark *p_mark, uint1 *p_commands, uint32_t p_command_count, int4 *p_ordinates, uint32_t p_point_count, bool p_evenodd)
{
	OXTCustomPrinterPathCommand *t_out_commands;
	t_out_commands = new (nothrow) OXTCustomPrinterPathCommand[p_command_count];

	OXTCustomPrinterPoint *t_out_coords;
	t_out_coords = new (nothrow) OXTCustomPrinterPoint[p_point_count];

	if (t_out_commands != nil && t_out_coords != nil)
	{
		for(uint32_t i = 0, j = 0; i < p_command_count; i++)
			switch(p_commands[i])
			{
			case PATH_COMMAND_END:
				t_out_commands[i] = kOXTCustomPrinterPathEnd;
				break;
			case PATH_COMMAND_MOVE_TO:
				t_out_commands[i] = kOXTCustomPrinterPathMoveTo;
				t_out_coords[j] . x = p_ordinates[j * 2] / 256.0;
				t_out_coords[j] . y = p_ordinates[j * 2 + 1] / 256.0;
				j++;
				break;
			case PATH_COMMAND_LINE_TO:
				t_out_commands[i] = kOXTCustomPrinterPathLineTo;
				t_out_coords[j] . x = p_ordinates[j * 2] / 256.0;
				t_out_coords[j] . y = p_ordinates[j * 2 + 1] / 256.0;
				j++;
				break;
			case PATH_COMMAND_CUBIC_TO:
				t_out_commands[i] = kOXTCustomPrinterPathCubicTo;
				t_out_coords[j] . x = p_ordinates[j * 2] / 256.0;
				t_out_coords[j] . y = p_ordinates[j * 2 + 1] / 256.0;
				j++;
				t_out_coords[j] . x = p_ordinates[j * 2] / 256.0;
				t_out_coords[j] . y = p_ordinates[j * 2 + 1] / 256.0;
				j++;
				t_out_coords[j] . x = p_ordinates[j * 2] / 256.0;
				t_out_coords[j] . y = p_ordinates[j * 2 + 1] / 256.0;
				j++;
				break;
			case PATH_COMMAND_QUADRATIC_TO:
				t_out_commands[i] = kOXTCustomPrinterPathQuadraticTo;
				t_out_coords[j] . x = p_ordinates[j * 2] / 256.0;
				t_out_coords[j] . y = p_ordinates[j * 2 + 1] / 256.0;
				j++;
				t_out_coords[j] . x = p_ordinates[j * 2] / 256.0;
				t_out_coords[j] . y = p_ordinates[j * 2 + 1] / 256.0;
				j++;
				break;
			case PATH_COMMAND_CLOSE:
				t_out_commands[i] = kOXTCustomPrinterPathClose;
				break;
			default:
				break;
			}

		// First construct the printer path.
		OXTCustomPrinterPath t_path;
		t_path . commands = t_out_commands;
		t_path . coords = t_out_coords;

		// Now construct the printer paint.
		OXTCustomPrinterPaint t_paint;
		t_paint . type = kOXTCustomPrinterPaintNone;

		// This is a temporary array containing the gradient stops (if any).
		OXTCustomPrinterGradientStop *t_paint_stops;
		t_paint_stops = nil;

		OXTGImageRef t_image;
		t_image = nil;
		
		void *t_pixel_cache;
		t_pixel_cache = nil;
		
		// Note we have to check the fill in this order since 'gradient' is not
		// a fill style and is indicated by the gradient field not being nil.
		if (p_mark -> fill -> gradient != nil)
		{
			t_paint . type = kOXTCustomPrinterPaintGradient;
			t_paint . gradient . mirror = p_mark -> fill -> gradient -> mirror != 0;
			t_paint . gradient . wrap = p_mark -> fill -> gradient -> wrap != 0;
			t_paint . gradient . repeat = p_mark -> fill -> gradient -> repeat;

			OXTCustomPrinterGradientFromOXTGradient((OXTGradientFillKind)p_mark->fill->gradient->kind, t_paint.gradient.type);

			// compute the affine transform of the gradient from the origin/primary/secondary points.

			t_paint . gradient . transform . scale_x = p_mark->fill->gradient->primary.x - p_mark->fill->gradient->origin.x;
			t_paint . gradient . transform . scale_y = p_mark->fill->gradient->secondary.y - p_mark->fill->gradient->origin.y;
			t_paint . gradient . transform . skew_x = p_mark->fill->gradient->secondary.x - p_mark->fill->gradient->origin.x;
			t_paint . gradient . transform . skew_y = p_mark->fill->gradient->primary.y - p_mark->fill->gradient->origin.y;
			t_paint . gradient . transform . translate_x = p_mark->fill->gradient->origin.x;
			t_paint . gradient . transform . translate_y = p_mark->fill->gradient->origin.y;

			// Map the paint stops appropriately
			t_paint_stops = new (nothrow) OXTCustomPrinterGradientStop[p_mark -> fill -> gradient -> ramp_length];
			if (t_paint_stops != nil)
			{
				for(uint32_t i = 0; i < p_mark -> fill -> gradient -> ramp_length; i++)
				{
					t_paint_stops[i] . color . red = ((p_mark -> fill -> gradient -> ramp[i] . color >> 16) & 0xff) / 255.0;
					t_paint_stops[i] . color . green = ((p_mark -> fill -> gradient -> ramp[i] . color >> 8) & 0xff) / 255.0;
					t_paint_stops[i] . color . blue = (p_mark -> fill -> gradient -> ramp[i] . color & 0xff) / 255.0;
					t_paint_stops[i] . alpha = (p_mark -> fill -> gradient -> ramp[i] . color >> 24) / 255.0;
					t_paint_stops[i] . offset = p_mark -> fill -> gradient -> ramp[i] . offset / 65535.0;
				}
				t_paint . gradient . stops = t_paint_stops;
				t_paint . gradient . stop_count = p_mark -> fill -> gradient -> ramp_length;
			}
			else
				m_execute_error = true;
		}
		else if (p_mark -> fill -> style == FillSolid)
		{
			t_paint . type = kOXTCustomPrinterPaintSolid;
			t_paint . solid . red = p_mark -> fill -> colour . red / 65535.0;
			t_paint . solid . green = p_mark -> fill -> colour . green / 65535.0;
			t_paint . solid . blue = p_mark -> fill -> colour . blue / 65535.0;
		}
		else if (p_mark -> fill -> style == FillTiled)
		{
			// Fetch the size of the tile, and its data.
			
			OXTGAffineTransform t_transform;
			
			// IM-2014-05-13: [[ HiResPatterns ]] Update pattern access to use lock function
			if (OXTPatternLockForContextTransform(p_mark->fill->pattern, OXTGAffineTransformMakeIdentity(), t_image, t_transform))
			{
				OXTGRaster t_tile_raster;
				/* UNCHECKED */ OXTGImageGetRaster(t_image, t_tile_raster);
				
				t_transform = OXTGAffineTransformPreTranslate(t_transform, p_mark->fill->origin.x, p_mark->fill->origin.y);
				
				// Construct the paint pattern.
				t_paint . type = kOXTCustomPrinterPaintPattern;
				t_paint . pattern . transform = OXTCustomPrinterTransformFromOXTGAffineTransform(t_transform);
				if (!OXTCustomPrinterImageFromOXTGImage(t_image, t_paint . pattern . image, t_pixel_cache))
					m_execute_error = true;
				
				OXTGImageRetain(t_image);
				OXTPatternUnlock(p_mark->fill->pattern, t_image);
			}
			else
				m_execute_error = true;
		}

		if (!m_execute_error)
		{
			// Compute the transform for the path. The path must be transformed by
			// the printing device because it needs to happen *after* a stroke has
			// been applied.
			OXTCustomPrinterTransform t_transform;
			t_transform . scale_x = m_scale_x;
			t_transform . scale_y = m_scale_y;
			t_transform . skew_x = 0.0;
			t_transform . skew_y = 0.0;
			t_transform . translate_x = m_translate_x;
			t_transform . translate_y = m_translate_y;

			// Compute the clip for the path - the clip is in page-space, so we
			// transform here.
			OXTCustomPrinterRectangle t_clip;
			compute_clip(p_mark -> clip, t_clip);

			if (p_mark -> stroke == nil)
			{
				if (!m_device -> FillPath(t_path, p_evenodd ? kOXTCustomPrinterFillEvenOdd : kOXTCustomPrinterFillNonZero, t_paint, t_transform, t_clip))
					m_execute_error = true;
			}
			else
			{
				OXTCustomPrinterStroke t_stroke;

				// MW-2010-02-01: [[ Bug 8564 ]] If the width of the stroke is zero width, then the stroke
				//   parameters are: thickness == 1, cap == butt, join == miter.
				if (p_mark -> stroke -> width != 0)
				{
					t_stroke . thickness = p_mark -> stroke -> width;
					t_stroke . cap_style = p_mark -> stroke -> cap == CapButt ? kOXTCustomPrinterCapButt :
											(p_mark -> stroke -> cap == CapRound ? kOXTCustomPrinterCapRound :
												kOXTCustomPrinterCapSquare);
					t_stroke . join_style = p_mark -> stroke -> join == JoinBevel ? kOXTCustomPrinterJoinBevel :
												(p_mark -> stroke -> join == JoinRound ? kOXTCustomPrinterJoinRound :
													kOXTCustomPrinterJoinMiter);
					t_stroke . miter_limit = p_mark -> stroke -> miter_limit;
				}
				else
				{
					t_stroke . thickness = 1.0;
					t_stroke . cap_style = kOXTCustomPrinterCapButt;
					t_stroke . join_style = kOXTCustomPrinterJoinMiter;
					t_stroke . miter_limit = 10;
				}

				if (p_mark -> stroke -> dash . length != 0)
				{
					t_stroke . dash_count = p_mark -> stroke -> dash . length;
					t_stroke . dash_offset = p_mark -> stroke -> dash . offset;
					t_stroke . dashes = new (nothrow) double[p_mark -> stroke -> dash . length];
					if (t_stroke . dashes != nil)
					{
						for(uint32_t i = 0; i < p_mark -> stroke -> dash . length; i++)
							t_stroke . dashes[i] = p_mark -> stroke -> dash . data[i];
					}
					else
						m_execute_error = true;
				}
				else
				{
					t_stroke . dashes = nil;
					t_stroke . dash_count = 0;
					t_stroke . dash_offset = 0.0;
				}
				
				if (!m_execute_error)
					if (!m_device -> StrokePath(t_path, t_stroke, t_paint, t_transform, t_clip))
						m_execute_error = true;

				delete[] t_stroke . dashes;
			}
		}

		if (t_paint_stops != nil)
			delete[] t_paint_stops;
		
		if (t_image != nil)
			OXTGImageRelease(t_image);
		
		if (t_pixel_cache != nil)
			OXTMemoryDeallocate(t_pixel_cache);
	}
	else
		m_execute_error = true;

	delete[] t_out_coords;
	delete[] t_out_commands;
}

//////////

void OXTCustomMetaContext::transform_rect(const OXTRectangle& p_rect, OXTCustomPrinterRectangle& r_out_rect)
{
	r_out_rect . left = p_rect . x * m_scale_x + m_translate_x;
	r_out_rect . top = p_rect . y * m_scale_y + m_translate_y;
	r_out_rect . right = r_out_rect . left + p_rect . width * m_scale_x;
	r_out_rect . bottom = r_out_rect . top + p_rect . height * m_scale_y;
}

void OXTCustomMetaContext::compute_clip(const OXTRectangle& p_rect, OXTCustomPrinterRectangle& r_out_rect)
{
	transform_rect(p_rect, r_out_rect);

	r_out_rect . left = OXTMax(r_out_rect . left, m_page_rect . left);
	r_out_rect . top = OXTMax(r_out_rect . top, m_page_rect . top);
	r_out_rect . right = OXTMin(r_out_rect . right, m_page_rect . right);
	r_out_rect . bottom = OXTMin(r_out_rect . bottom, m_page_rect . bottom);
}
