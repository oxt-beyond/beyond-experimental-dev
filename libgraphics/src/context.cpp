#include "graphics.h"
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

#include "graphics-internal.h"

#include <SkCanvas.h>
#include <SkDevice.h>
#include <SkPaint.h>
#include <SkBitmap.h>
#include <SkShader.h>
#include <SkLayerDrawLooper.h>
#include <SkBlurMaskFilter.h>
#include <SkColorFilter.h>
#include <SkDevice.h>
#include <SkImageFilter.h>
#include <SkOffsetImageFilter.h>
#include <SkBlurImageFilter.h>
#include <SkTypeface.h>
#include <SkColorPriv.h>
#include <SkSurface.h>

#include <time.h>

#include "SkStippleMaskFilter.h"

////////////////////////////////////////////////////////////////////////////////


struct OXTGIRectangle
{
	int32_t left;
	int32_t top;
	int32_t right;
	int32_t bottom;
};

OXTGIRectangle OXTGIRectangleMake(int32_t left, int32_t top, int32_t right, int32_t bottom)
{
	OXTGIRectangle r;
	r . left = left;
	r . top = top;
	r . right = right;
	r . bottom = bottom;
	return r;
}

OXTGIRectangle OXTGRectangleComputeHull(const OXTGRectangle& self)
{
	return OXTGIRectangleMake(OXTRealToInteger<int>(floor(self . origin . x)), OXTRealToInteger<int>(floor(self . origin . y)), OXTRealToInteger<int>(ceil(self . origin . x + self . size . width)), OXTRealToInteger<int>(ceil(self . origin . y + self . size . height)));
}

OXTGIRectangle OXTGIRectangleUnion(const OXTGIRectangle& left, const OXTGIRectangle& right)
{
	return OXTGIRectangleMake(SkMin32(left . left, right . left), SkMin32(left . top, right . top), SkMax32(left . right, right . right), SkMax32(left . bottom, right . bottom));
}

OXTGIRectangle OXTGIRectangleIntersect(const OXTGIRectangle& left, const OXTGIRectangle& right)
{
	return OXTGIRectangleMake(SkMax32(left . left, right . left), SkMax32(left . top, right . top), SkMin32(left . right, right . right), SkMin32(left . bottom, right . bottom));
}

// Sums and differences of coordinates that wrap round, as these always have
// on the machines the engine runs on, but said so that a compiler may not
// assume they never do (a shape or an effect can be given any size).
static inline int32_t OXTGIWrapAdd(int32_t a, int32_t b)
{
	return (int32_t)((uint32_t)a + (uint32_t)b);
}

static inline int32_t OXTGIWrapSub(int32_t a, int32_t b)
{
	return (int32_t)((uint32_t)a - (uint32_t)b);
}

// (The distances are those of an effect, which can be given any size and offset, also one
// that no integer has room for)
OXTGIRectangle OXTGIRectangleOffset(const OXTGIRectangle& self, OXTGFloat p_dx, OXTGFloat p_dy)
{
	int32_t dx = OXTRealToInteger<int32_t>(p_dx), dy = OXTRealToInteger<int32_t>(p_dy);
	return OXTGIRectangleMake(OXTGIWrapAdd(self . left, dx), OXTGIWrapAdd(self . top, dy), OXTGIWrapAdd(self . right, dx), OXTGIWrapAdd(self . bottom, dy));
}

OXTGIRectangle OXTGIRectangleExpand(const OXTGIRectangle& self, OXTGFloat p_dx, OXTGFloat p_dy)
{
	int32_t dx = OXTRealToInteger<int32_t>(p_dx), dy = OXTRealToInteger<int32_t>(p_dy);
	return OXTGIRectangleMake(OXTGIWrapSub(self . left, dx), OXTGIWrapSub(self . top, dy), OXTGIWrapAdd(self . right, dx), OXTGIWrapAdd(self . bottom, dy));
}

////////////////////////////////////////////////////////////////////////////////

static void OXTGContextStateDestroy(OXTGContextStateRef self)
{
	if (self != NULL)
	{
        OXTGRelease(self->fill_paint);
        OXTGRelease(self->stroke_paint);
		OXTGDashesRelease(self -> stroke_attr . dashes);
	}
	OXTMemoryDelete(self);		
}

static bool OXTGContextStateCreate(OXTGContextStateRef& r_state)
{
	bool t_success;
	t_success = true;
	
	__OXTGContextState *t_state;
	t_state = NULL;
	if (t_success)
		t_success = OXTMemoryNew(t_state);
	
	if (t_success)
	{
        t_state -> base_transform = OXTGAffineTransformMakeIdentity();
        t_state -> transform = OXTGAffineTransformMakeIdentity();
        
		t_state -> opacity = 1.0f;
		t_state -> blend_mode = kOXTGBlendModeSourceOver;		
		t_state -> flatness = 0.0f;
		t_state -> should_antialias = false;
		
		t_state -> fill_paint = OXTGRetain(kOXTGBlackSolidColor);
		t_state -> fill_opacity = 1.0f;
		t_state -> fill_rule = kOXTGFillRuleNonZero;
		t_state -> fill_style = kOXTGPaintStyleOpaque;
		
        t_state -> stroke_paint = nullptr;
		t_state -> stroke_opacity = 1.0f;
		t_state -> stroke_attr . width = 0.0f;
		t_state -> stroke_attr . join_style = kOXTGJoinStyleBevel;
		t_state -> stroke_attr . cap_style = kOXTGCapStyleButt;
		t_state -> stroke_attr . miter_limit = 0.0f;
		t_state -> stroke_attr . dashes = NULL;
		t_state -> stroke_style = kOXTGPaintStyleOpaque;
		
		t_state -> is_layer_begin_pt = false;
		t_state -> parent = NULL;		
	}
	
	if (t_success)
		r_state = t_state;
	else
		OXTGContextStateDestroy(t_state);
	
	return t_success;
}

static bool OXTGContextStateCopy(OXTGContextStateRef p_state, OXTGContextStateRef& r_new_state)
{
	bool t_success;
	t_success = true;
	
	__OXTGContextState *t_state;
	t_state = NULL;
	if (t_success)
		t_success = OXTMemoryNew(t_state);
	
	if (t_success)
	{
        t_state->base_transform = OXTGAffineTransformMakeIdentity();
        t_state->transform = OXTGAffineTransformMakeIdentity();
    
		t_state -> opacity = p_state -> opacity;
		t_state -> blend_mode = p_state -> blend_mode;		
		t_state -> flatness = p_state -> flatness;
		t_state -> should_antialias = p_state -> should_antialias;
		
		t_state -> fill_paint = OXTGRetain(p_state->fill_paint);
		t_state -> fill_opacity = p_state -> fill_opacity;
		t_state -> fill_rule = p_state -> fill_rule;
		t_state -> fill_style = p_state -> fill_style;
		
		t_state -> stroke_paint = OXTGRetain(p_state->stroke_paint);
		t_state -> stroke_opacity = p_state -> stroke_opacity;
		t_state -> stroke_attr . width = p_state -> stroke_attr . width;
		t_state -> stroke_attr . join_style = p_state -> stroke_attr . join_style;
		t_state -> stroke_attr . cap_style = p_state -> stroke_attr . cap_style;
		t_state -> stroke_attr . miter_limit = p_state -> stroke_attr . miter_limit;
		t_state -> stroke_attr . dashes = OXTGDashesRetain(p_state -> stroke_attr . dashes);
		t_state -> stroke_style = p_state -> stroke_style;
		
		t_state -> is_layer_begin_pt = false;
		t_state -> parent = NULL;		
	}
	
	if (t_success)
		r_new_state = t_state;
	else
		OXTGContextStateDestroy(t_state);
	
	return t_success;
}
////////////////////////////////////////////////////////////////////////////////

static void OXTGContextLayerDestroy(OXTGContextLayerRef self)
{
	if (self == nil)
		return;
		
	// If there is a surface, it manages the canvas' lifetime
	if (self->m_surface == nullptr)
		self -> canvas -> unref();

	self->m_surface.reset();
	
	OXTMemoryDelete(self);
}

static bool OXTGContextLayerCreateUnbound(OXTGContextLayerRef& r_layer)
{
	bool t_success;
	t_success = true;

	__OXTGContextLayer *t_layer;
	t_layer = NULL;
	if (t_success)
		t_success = OXTMemoryNew(t_layer);

	if (t_success)
	{
		t_layer->nesting = 0;
		t_layer->parent = nil;
	}

	if (t_success)
		r_layer = t_layer;
	else
		OXTGContextLayerDestroy(t_layer);

	return t_success;
}

static bool OXTGContextLayerCreateWithCanvas(sk_sp<SkCanvas> p_canvas, OXTGContextLayerRef& r_layer)
{
	if (p_canvas == nullptr || !OXTGContextLayerCreateUnbound(r_layer))
		return false;

	r_layer->canvas = p_canvas.release();

	return true;
}

static bool OXTGContextLayerCreateSoftware(uint32_t p_width, uint32_t p_height, bool p_alpha, OXTGContextLayerRef& r_layer)
{
	// Create the image information for native-endian RGB with or without alpha
	SkImageInfo t_info = SkImageInfo::MakeN32(p_width, p_height, p_alpha ? kPremul_SkAlphaType : kOpaque_SkAlphaType);

	// Create the bitmap and set its info
	SkBitmap t_bitmap;
	t_bitmap.setInfo(t_info);

	// Allocate the pixels for the bitmap
	if (OXTGMadeWithMemory(t_bitmap.tryAllocPixels()))
	{
		t_bitmap.eraseARGB(0, 0, 0, 0);
		sk_sp<SkCanvas> t_canvas(new (nothrow) SkCanvas(t_bitmap));
		return OXTGContextLayerCreateWithCanvas(std::move(t_canvas), r_layer);
	}
	else
		return false;
}

static bool OXTGContextLayerCreate(uint32_t p_width, uint32_t p_height, bool p_alpha, OXTGContextLayerRef& r_layer)
{
	// This function contains hooks for adding OpenGL-accelerated drawing support
    
    //if (!OXTGPrepareOpenGL())
		return OXTGContextLayerCreateSoftware(p_width, p_height, p_alpha, r_layer);

	// Get the GPU context
	//GrContext* t_context = OXTGGetGrContext();

	// Create a GPU-backed surface as the render target
	//SkImageInfo t_info = SkImageInfo::MakeN32(p_width, p_height, p_alpha ? kPremul_SkAlphaType : kOpaque_SkAlphaType);
	//sk_sp<SkSurface> t_surface(SkSurface::MakeRenderTarget(t_context, SkBudgeted::kNo, t_info));
	//if (t_surface == nullptr)
	//	return false;

	// Create a context from the surface
	//return OXTGContextLayerCreateWithSurface(t_surface, r_layer);
}

////////////////////////////////////////////////////////////////////////////////

static bool OXTGContextPushState(OXTGContextRef self)
{
	bool t_success;
	t_success = true;	
	
	OXTGContextStateRef t_state;
	if (t_success)		
		t_success = OXTGContextStateCopy(self -> state, t_state);
	
	if (t_success)
	{		
		t_state -> parent = self -> state;
        t_state->base_transform = OXTGContextGetDeviceTransform(self);
		self -> state = t_state;
	}
	
	return t_success;
}

static bool OXTGContextPopState(OXTGContextRef self)
{
	bool t_success;
	t_success = true;
	
	if (t_success)
	{
		OXTGContextStateRef t_parent_state;
		t_parent_state = self -> state -> parent;
		OXTGContextStateDestroy(self -> state);
		self -> state = t_parent_state;
	}
	
	return t_success;
}

////////////////////////////////////////////////////////////////////////////////

static void OXTGContextDestroy(OXTGContextRef self)
{
	if (self != NULL)
	{
		while (self -> state != NULL)
		{
			OXTGContextStateRef t_tmp_state;
			t_tmp_state = self -> state -> parent;
			OXTGContextStateDestroy(self -> state);
			self -> state = t_tmp_state;
		}
		
		while(self -> layer != NULL)
		{
			OXTGContextLayerRef t_tmp_layer;
			t_tmp_layer = self -> layer -> parent;
			OXTGContextLayerDestroy(self -> layer);
			self -> layer = t_tmp_layer;
		}

		if (self -> path != NULL)
			OXTGPathRelease(self -> path);
	}
	
	OXTMemoryDelete(self);
}

static bool OXTGContextCreateUnbound(OXTGContextRef& r_context)
{
	bool t_success;
	t_success = true;

	__OXTGContext *t_context;
	t_context = NULL;
	if (t_success)
		t_success = OXTMemoryNew(t_context);

	if (t_success)
		t_success = OXTGContextStateCreate(t_context->state);

	if (t_success)
	{
		t_context->references = 1;
		t_context->path = NULL;
		t_context->is_valid = true;
	}

	if (t_success)
	{
		r_context = t_context;
	}
	else
		OXTGContextDestroy(t_context);

	return t_success;
}

static bool OXTGContextCreateWithBitmap(SkBitmap& p_bitmap, OXTGContextRef& r_context)
{
	bool t_success = true;

	OXTGContextRef t_context = nullptr;
	t_success = OXTGContextCreateUnbound(t_context);

	SkCanvas *t_canvas = nil;

	if (t_success)
	{
		t_canvas = new (nothrow) SkCanvas(p_bitmap);
		t_success = t_canvas != nil;
	}
	
	if (t_success)
		t_success = OXTGContextLayerCreateWithCanvas(sk_sp<SkCanvas>(t_canvas), t_context->layer);

	if (t_success)
		r_context = t_context;
	else
		OXTGContextDestroy(t_context);
	
	return t_success;
}

static bool OXTGContextCreateSoftware(uint32_t p_width, uint32_t p_height, bool p_alpha, OXTGContextRef& r_context)
{
	// Create the image information for native-endian RGB with or without alpha
	SkImageInfo t_info = SkImageInfo::MakeN32(p_width, p_height, p_alpha ? kPremul_SkAlphaType : kOpaque_SkAlphaType);

	// Create the bitmap and set its info
	SkBitmap t_bitmap;
	t_bitmap.setInfo(t_info);

	// Allocate the pixels for the bitmap
	if (OXTGMadeWithMemory(t_bitmap.tryAllocPixels()))
	{
		t_bitmap.eraseARGB(0, 0, 0, 0);
		return OXTGContextCreateWithBitmap(t_bitmap, r_context);
	}
	else
		return false;
}

bool OXTGContextCreate(uint32_t p_width, uint32_t p_height, bool p_alpha, OXTGContextRef& r_context)
{
	// This function contains hooks for adding OpenGL-accelerated drawing support
    
    //if (!OXTGPrepareOpenGL())
		return OXTGContextCreateSoftware(p_width, p_height, p_alpha, r_context);

	// Get the GPU context
	//GrContext* t_context = OXTGGetGrContext();

	// Create a GPU-backed surface as the render target
	//SkImageInfo t_info = SkImageInfo::MakeN32(p_width, p_height, p_alpha ? kPremul_SkAlphaType : kOpaque_SkAlphaType);
	//sk_sp<SkSurface> t_surface(SkSurface::MakeRenderTarget(t_context, SkBudgeted::kNo, t_info));
	//if (t_surface == nullptr)
	//	return false;

	// Create a context from the surface
	//return OXTGContextCreateWithSurface(t_surface, r_context);
}

bool OXTGContextCreateWithRaster(const OXTGRaster& p_raster, OXTGContextRef& r_context)
{
	SkBitmap t_bitmap;
	if (OXTGRasterToSkBitmap(p_raster, kOXTGPixelOwnershipTypeBorrow, t_bitmap))
		return OXTGContextCreateWithBitmap(t_bitmap, r_context);
	else
		return false;
}

bool OXTGContextCreateWithPixels(uint32_t p_width, uint32_t p_height, uint32_t p_stride, void *p_pixels, bool p_alpha, OXTGContextRef& r_context)
{	
	// Create the image information for native-endian RGB with or without alpha
	SkImageInfo t_info = SkImageInfo::MakeN32(p_width, p_height, p_alpha ? kPremul_SkAlphaType : kOpaque_SkAlphaType);

	// Create the bitmap and set its info
	SkBitmap t_bitmap;
	t_bitmap.setInfo(t_info);

	// Tell the bitmap to use the given pixels
	t_bitmap.installPixels(t_info, p_pixels, p_stride);
	
	return OXTGContextCreateWithBitmap(t_bitmap, r_context);	
}

void *OXTGContextGetPixelPtr(OXTGContextRef context)
{
    OXTGContextLayerRef t_layer;
    t_layer = context -> layer;
    while(t_layer -> parent != nil)
        t_layer = t_layer -> parent;
    
	const SkBitmap& t_bitmap = t_layer -> canvas -> getTopDevice() -> accessBitmap(false);
    
    return t_bitmap . getPixels();
}

uint32_t OXTGContextGetWidth(OXTGContextRef context)
{
    OXTGContextLayerRef t_layer;
    t_layer = context -> layer;
    while(t_layer -> parent != nil)
        t_layer = t_layer -> parent;
    
	const SkBitmap& t_bitmap = t_layer -> canvas -> getTopDevice() -> accessBitmap(false);
    
    return t_bitmap . width();
}

uint32_t OXTGContextGetHeight(OXTGContextRef context)
{
    OXTGContextLayerRef t_layer;
    t_layer = context -> layer;
    while(t_layer -> parent != nil)
        t_layer = t_layer -> parent;
    
	const SkBitmap& t_bitmap = t_layer -> canvas -> getTopDevice() -> accessBitmap(false);
    
    return t_bitmap . height();
}

OXTGContextRef OXTGContextRetain(OXTGContextRef self)
{
	if (self != NULL)
		self -> references++;
	return self;
}

void OXTGContextRelease(OXTGContextRef self)
{
	if (self != NULL)
	{
		self -> references--;
		if (self -> references <= 0)
			OXTGContextDestroy(self);
	}
}

////////////////////////////////////////////////////////////////////////////////

// Returns whether the current context context is valid. If an error
// occurs when calling any method on a context context, it will become
// invalid and all further operations will be no-ops.
bool OXTGContextIsValid(OXTGContextRef self)
{
	return self != NULL && self -> is_valid;
}

bool OXTGContextIsLayerOpaque(OXTGContextRef self)
{
	return SkAlphaTypeIsOpaque(self->layer->canvas->imageInfo().alphaType());
}

////////////////////////////////////////////////////////////////////////////////
// Graphics state operations

void OXTGContextSave(OXTGContextRef self)
{
	if (!OXTGContextIsValid(self))
		return;
	
	bool t_success;
	t_success = true;	
	
	if (t_success)
	{
		// we use skia to manage the clip and matrix between states, everything else is held in the state directly 		
		self -> layer -> canvas -> save();
		t_success = OXTGContextPushState(self);
	}
	
	self -> is_valid = t_success;
}

void OXTGContextRestore(OXTGContextRef self)
{
	if (!OXTGContextIsValid(self))
		return;
	
	bool t_success;
	t_success = true;
	
	if (t_success)
		t_success = self -> state -> parent != NULL;
	
	// make sure we don't restore to a state before the current layer was begun
	if (t_success)
		if (!self -> state -> parent -> is_layer_begin_pt)
			t_success = OXTGContextPopState(self);
	
	// we use skia to maintain a state's clip and transform, so calling restore ensures that the parent state's clip and CTM are restored properly 
	if (t_success)
		self -> layer -> canvas -> restore();	
	
	self -> is_valid = t_success;	
}

////////////////////////////////////////////////////////////////////////////////
// General attributes

void OXTGContextSetFlatness(OXTGContextRef self, OXTGFloat p_flatness)
{
	if (!OXTGContextIsValid(self))
		return;
	
	self -> state -> flatness = p_flatness;
}

void OXTGContextSetShouldAntialias(OXTGContextRef self, bool p_should_antialias)
{
	if (!OXTGContextIsValid(self))
		return;
	
	self -> state -> should_antialias = p_should_antialias;
}

////////////////////////////////////////////////////////////////////////////////
// Layer attributes and manipulation - bitmap effect options would be added here also.

// Now replay the clip from the parent layer.
class CanvasClipVisitor: public SkCanvas::ClipVisitor
{
public:
	CanvasClipVisitor(SkCanvas *p_target_canvas)
	{
		m_target_canvas = p_target_canvas;
	}

	void clipRect(const SkRect& p_rect, SkRegion::Op p_op, bool p_antialias) override
	{
		m_target_canvas -> clipRect(p_rect, p_op, false);
	}

	void clipRRect(const SkRRect& p_rrect, SkRegion::Op p_op, bool p_antialias) override
	{
		// Todo: support rounded rect clip regions
		clipRect(p_rrect.getBounds(), p_op, p_antialias);
	}
	
	void clipPath(const SkPath& p_path, SkRegion::Op p_op, bool p_antialias) override
	{
		m_target_canvas -> clipPath(p_path, p_op, false);
	}
	
private:
	SkCanvas *m_target_canvas;
};
	
void OXTGContextBegin(OXTGContextRef self, bool p_need_layer)
{
	if (!OXTGContextIsValid(self))
		return;
	
	// If we are blending sourceOver
	if (!p_need_layer && self -> state -> blend_mode == kOXTGBlendModeSourceOver && self -> state -> opacity == 1.0)
	{
		//OXTGContextSave(self);
		self -> layer -> nesting += 1;
		return;
	}
	
	// Fetch the bounds of the current clip in device co-ords and if the
	// clip is empty, then just increase the nesting level.
	SkIRect t_device_clip;
	if (!self -> layer -> canvas -> getClipDeviceBounds(&t_device_clip))
	{
		//OXTGContextSave(self);
		self -> layer -> nesting += 1;
		return;
	}
	
	// Fetch the total matrix of the canvas.
	SkMatrix t_device_matrix;
	t_device_matrix = self -> layer -> canvas -> getTotalMatrix();
	
	// Create a new layer the same size as the device clip
	OXTGContextLayerRef t_new_layer;
	SkIRect t_clip_rect;
	self->layer->canvas->getClipDeviceBounds(&t_clip_rect);
	if (!OXTGContextLayerCreate(OXTGIWrapSub(t_clip_rect.fRight, t_clip_rect.fLeft), OXTGIWrapSub(t_clip_rect.fBottom, t_clip_rect.fTop), true, t_new_layer))
	{
		self->is_valid = false;
		return;
	}

	// Get the canvas from the new layer
	SkCanvas* t_new_canvas = t_new_layer->canvas;

	// Next translate the canvas by the translation factor of the matrix.
	t_new_canvas -> translate(OXTGIWrapSub(0, t_device_clip . x()), OXTGIWrapSub(0, t_device_clip . y()));
	
	// Replay the clip.
	CanvasClipVisitor t_clip_visitor(t_new_canvas);
	self -> layer -> canvas -> replayClips(&t_clip_visitor);
	
	// Set the matrix.
	t_new_canvas -> concat(t_device_matrix);
	
	// Make a save point in the new canvas.
	t_new_canvas -> save();
	
	// Set the current state as the layer being pt.
	self -> state -> is_layer_begin_pt = true;
	
	// Push the current state onto the attribute stack.
	OXTGContextPushState(self);
	self -> state -> opacity = 1.0;
	self -> state -> blend_mode = kOXTGBlendModeSourceOver;
	
	t_new_layer -> parent = self -> layer;
	t_new_layer -> origin_x = t_device_clip . x();
	t_new_layer -> origin_y = t_device_clip . y();
	t_new_layer -> has_effects = false;
	self -> layer = t_new_layer;
}

// OXT-Beyond: how far a blur of these radii reaches to the side and up or down on the
// device. (They were transformed as a distance is, which gives one below 0 where the
// canvas is mirrored or turned over, and none where it is turned by an eighth: a shadow
// or a glow was not drawn there.)
static OXTGSize OXTGContextGetDeviceRadii(OXTGSize p_radii, const OXTGAffineTransform& p_transform)
{
	return OXTGSizeMake(hypotf(p_transform . a * p_radii . width, p_transform . c * p_radii . height),
						hypotf(p_transform . b * p_radii . width, p_transform . d * p_radii . height));
}

// The 'shape' parameter is the rectangle in user-space of the area to which the effect
// is to be applied.
//
// This shape is unrelated to the current clip, and the resulting rect of the layer which
// is to be rendered into must be big enough to ensure that any pixels rendered as a result
// of the bitmap effects have source pixels to operate on.
//
void OXTGContextBeginWithEffects(OXTGContextRef self, OXTGRectangle p_shape, const OXTGBitmapEffects& p_effects)
{
	if (!OXTGContextIsValid(self))
		return;
	
	OXTGAffineTransform t_device_transform;
	t_device_transform = OXTGContextGetDeviceTransform(self);
	
	OXTGIRectangle t_device_clip;
	t_device_clip = OXTGRectangleComputeHull(OXTGContextGetDeviceClipBounds(self));

	// First transform the shape rect by the total transform to get it's rectangle in device space.
	OXTGIRectangle t_device_shape;
	t_device_shape = OXTGRectangleComputeHull(OXTGRectangleApplyAffineTransform(p_shape, t_device_transform));
	
	// This is the rectangle of pixels not related to bitmap effects which are needed.
	OXTGIRectangle t_layer_clip;
	t_layer_clip = OXTGIRectangleIntersect(t_device_clip, t_device_shape);
	
	// This calculates the rect of pixels needed from the layer to draw the drop shadow.
	// We offset the shape by the drop shadow x/y and intersect with the clip.
	// We then offset it back and expand by the blur radius.
	// We then intersect with the shape.
	// Finally add this rectangle to the layer clip (union).
	if (p_effects . has_drop_shadow)
	{
		OXTGSize t_radii, t_offset;
		t_radii = OXTGContextGetDeviceRadii(OXTGSizeMake(p_effects . drop_shadow . size, p_effects . drop_shadow . size), t_device_transform);
		t_offset = OXTGSizeApplyAffineTransform(OXTGSizeMake(p_effects . drop_shadow . x_offset, p_effects . drop_shadow . y_offset), t_device_transform);
		
		t_layer_clip = OXTGIRectangleUnion(
							t_layer_clip,
							OXTGIRectangleIntersect(
								t_device_shape,
								OXTGIRectangleExpand(
									OXTGIRectangleUnion(
										OXTGIRectangleOffset(
											OXTGIRectangleIntersect(
												t_device_clip,
												OXTGIRectangleOffset(
													t_device_shape,
													floor(t_offset . width), floor(t_offset . height))),
											-floor(t_offset . width), -floor(t_offset . height)),
										OXTGIRectangleOffset(
											OXTGIRectangleIntersect(
												t_device_clip,
												OXTGIRectangleOffset(
													t_device_shape,
													ceil(t_offset . width), ceil(t_offset . height))),
											-ceil(t_offset . width), -ceil(t_offset . height))),
										ceil(t_radii . width), ceil(t_radii . height))));
	}
	
	
	// Next process the inner shadow.
	// We intersect the shape with the clip to determine the visible pixels (as inner shadow only works internally).
	// We then offset it by the inner shadow x/y (to work out what source pixels are needed)
	// We then expand by the blur radius.
	// We then intersect with the shape.
	// Finally add this rectangle to the layer clip (union).
	if (p_effects . has_inner_shadow)
	{
		OXTGSize t_radii, t_offset;
		t_radii = OXTGContextGetDeviceRadii(OXTGSizeMake(p_effects . inner_shadow . size, p_effects . inner_shadow . size), t_device_transform);
		t_offset = OXTGSizeApplyAffineTransform(OXTGSizeMake(p_effects . inner_shadow . x_offset, p_effects . inner_shadow . y_offset), t_device_transform);
		
		// MW-2013-10-31: [[ Bug 11359 ]] Offset by -t_offset, not t_offset.
		t_layer_clip = OXTGIRectangleUnion(
							t_layer_clip,
							OXTGIRectangleIntersect(
								t_device_shape,
								OXTGIRectangleExpand(
									OXTGIRectangleUnion(
										OXTGIRectangleOffset(
											OXTGIRectangleIntersect(t_device_shape, t_device_clip),
											-floor(t_offset . width), -floor(t_offset . height)),
										OXTGIRectangleOffset(
											OXTGIRectangleIntersect(t_device_shape, t_device_clip),
											-ceil(t_offset . width), -ceil(t_offset . height))),
									ceil(t_radii . width), ceil(t_radii . height))));
	}
	
	// Next process outer glow.
	// We intersect the shape with the clip to determine visible pixels
	// We then expand by the radii.
	// We then intersect with the device shape to restrict to renderable pixels.
	// Finally we add this rectangle to the layer clip (union).
	if (p_effects . has_outer_glow)
	{
		OXTGSize t_radii;
		t_radii = OXTGContextGetDeviceRadii(OXTGSizeMake(p_effects . outer_glow . size, p_effects . outer_glow . size), t_device_transform);
		
		t_layer_clip = OXTGIRectangleUnion(
							t_layer_clip,
							OXTGIRectangleIntersect(
									t_device_shape,
									OXTGIRectangleExpand(
										OXTGIRectangleIntersect(t_device_shape, t_device_clip),
										ceil(t_radii . width), ceil(t_radii . height))));
	}
	
	// Next process inner glow.
	// We intersect the shape with the clip to determine visible pixels (inner glow only works internally).
	// We then expand by the radii.
	// We then intersect with the shape
	// Finally we add this rectangle to the layer clip (union).
	if (p_effects . has_inner_glow)
	{
		// MW-2013-10-31: [[ Bug 11359 ]] Make sure we use the inner_glow size size field, not the outer_glow one.
		OXTGSize t_radii;
		t_radii = OXTGContextGetDeviceRadii(OXTGSizeMake(p_effects . inner_glow . size, p_effects . inner_glow . size), t_device_transform);
		
		t_layer_clip = OXTGIRectangleUnion(
							t_layer_clip,
							OXTGIRectangleIntersect(
									t_device_shape,
									OXTGIRectangleExpand(
											OXTGIRectangleIntersect(t_device_clip, t_device_shape),
											ceil(t_radii . width), ceil(t_radii . height))));
	}

	t_layer_clip = OXTGIRectangleIntersect(t_layer_clip, t_device_shape);

	// IM-2014-06-24: [[ GraphicsPerformance ]] If the clip is empty then don't try to create a new layer
	if ((t_layer_clip.left >= t_layer_clip.right) || (t_layer_clip.top >= t_layer_clip.bottom))
	{
		self -> layer -> nesting += 1;
		return;
	}
	
	// Allocate a new layer the same size as the device clip
	OXTGContextLayerRef t_new_layer;
	if (!OXTGContextLayerCreate(OXTGIWrapSub(t_layer_clip.right, t_layer_clip.left), OXTGIWrapSub(t_layer_clip.bottom, t_layer_clip.top), true, t_new_layer))
	{
		self->is_valid = false;
		return;
	}

	// Get the canvas from the new layer
	SkCanvas* t_new_canvas = t_new_layer->canvas;
	
	// Next translate the canvas by the translation factor of the matrix.
	t_new_canvas -> translate(OXTGIWrapSub(0, t_layer_clip . left), OXTGIWrapSub(0, t_layer_clip . top));
	
	// Set the matrix.
	t_new_canvas -> concat(self -> layer -> canvas -> getTotalMatrix());
	
	// Make a save point in the new canvas.
	t_new_canvas -> save();
	
	// Set the current state as the layer being pt.
	self -> state -> is_layer_begin_pt = true;
	
	// Push the current state onto the attribute stack.
	OXTGContextPushState(self);
	self -> state -> opacity = 1.0;
	self -> state -> blend_mode = kOXTGBlendModeSourceOver;
	
	t_new_layer -> parent = self -> layer;
	t_new_layer -> origin_x = t_layer_clip . left;
	t_new_layer -> origin_y = t_layer_clip . top;
	t_new_layer -> has_effects = true;
	t_new_layer -> effects = p_effects;
	self -> layer = t_new_layer;
}

// Utility methods for drawing against a raster mask
static void OXTGMaskedDeviceFill(SkCanvas& p_canvas, const SkMask& p_mask, const SkPaint& p_paint)
{
	SkRect t_bounds = SkRect::Make(p_mask.fBounds);
	SkImageInfo t_info = SkImageInfo::MakeA8(p_mask.fBounds.width(), p_mask.fBounds.height());
	SkBitmap t_mask_bitmap;
	t_mask_bitmap.setInfo(t_info);
	t_mask_bitmap.installMaskPixels(p_mask);

	p_canvas.save();
	p_canvas.resetMatrix();
	p_canvas.drawBitmap(t_mask_bitmap, t_bounds.x(), t_bounds.y(), &p_paint);
	p_canvas.restore();
}

static void OXTGContextRenderEffect(OXTGContextRef self, const SkMask& p_mask, OXTGSize p_radii, OXTGSize p_offset, OXTGFloat p_spread, OXTGBlurType p_attenuation, OXTGColor p_color, OXTGBlendMode p_blend)
{
	// Get the device transform.
	OXTGAffineTransform t_transform;
	t_transform = OXTGContextGetDeviceTransform(self);
	
	// Compute the transforms of the radii and offset.
	OXTGSize t_transformed_radii, t_transformed_offset;
	t_transformed_radii = OXTGContextGetDeviceRadii(p_radii, t_transform);
	t_transformed_offset = OXTGSizeApplyAffineTransform(p_offset, t_transform);
	
	// Now blur the mask.
	SkMask t_blurred_mask;
	if (!OXTGBlurBox(p_mask, t_transformed_radii . width, t_transformed_radii . height, p_spread, p_spread, t_blurred_mask))
		return;
	
	// Offset the blur mask appropriately.
	// TODO: Handle sub-pixel case!
	// An offset that would carry the mask past the whole numbers there are
	// draws nothing (it is some two thousand million pixels away); the
	// sum used to wrap round, and the mask's size with it.
	{
		int32_t t_dx, t_dy;
		t_dx = OXTRealToInteger<int32_t>(t_transformed_offset . width);
		t_dy = OXTRealToInteger<int32_t>(t_transformed_offset . height);
		
		int64_t t_left, t_top, t_right, t_bottom;
		t_left = (int64_t)t_blurred_mask . fBounds . fLeft + t_dx;
		t_top = (int64_t)t_blurred_mask . fBounds . fTop + t_dy;
		t_right = (int64_t)t_blurred_mask . fBounds . fRight + t_dx;
		t_bottom = (int64_t)t_blurred_mask . fBounds . fBottom + t_dy;
		if (t_left < INT32_MIN || t_top < INT32_MIN || t_right > INT32_MAX || t_bottom > INT32_MAX ||
			t_left > INT32_MAX || t_top > INT32_MAX || t_right < INT32_MIN || t_bottom < INT32_MIN)
		{
			SkMask::FreeImage(t_blurred_mask . fImage);
			return;
		}
		t_blurred_mask . fBounds . setLTRB((int32_t)t_left, (int32_t)t_top, (int32_t)t_right, (int32_t)t_bottom);
	}
	
	// Compute the intersection.
	SkIRect t_inside;
	bool t_overlap;
	t_overlap = t_inside . intersect(p_mask . fBounds, t_blurred_mask . fBounds);
	
	// MW-2013-10-31: [[ Bug 11325 ]] An outer blur with no intersection is just a normal
	//   blur.
	if (!t_overlap && (p_attenuation == kOXTGBlurTypeOuter))
		p_attenuation = kOXTGBlurTypeNormal;
	
	// Now process the mask according to the attenuation.
	uint8_t *t_old_blurred_mask_fImage;
	t_old_blurred_mask_fImage = t_blurred_mask . fImage;
	switch(p_attenuation)
	{
		case kOXTGBlurTypeNormal:
		{
			uint8_t *t_blur_ptr;
			t_blur_ptr = t_blurred_mask . fImage;
			
			// MW-2013-10-31: [[ Bug 11325 ]] Attenuate the mask appropriately, including
			//   applying the opacity.
			for(int y = 0; y < t_blurred_mask . fBounds . height(); y++)
			{
				for(int x = 0; x < t_blurred_mask . fBounds . width(); x++)
					t_blur_ptr[x] = SkAlphaMul(t_blur_ptr[x], SkAlpha255To256(p_color >> 24));
				
				t_blur_ptr += t_blurred_mask . fRowBytes;
			}
		}
		break;
			
		case kOXTGBlurTypeInner:
		{
			// We process the generated mask so that the mask consists only of pixels
			// in the intersection of blur-mask and mask.
			if (t_overlap)
			{
				uint8_t *t_blur_ptr, *t_mask_ptr;
				t_blur_ptr = t_blurred_mask . getAddr8(t_inside . x(), t_inside . y());
				t_mask_ptr = p_mask . getAddr8(t_inside . x(), t_inside . y());
				
				// MW-2013-10-31: [[ Bug 11325 ]] Attenuate the mask appropriately, including
				//   applying the opacity.
				for(int y = 0; y < t_inside . height(); y++)
				{
					for(int x = 0; x < t_inside . width(); x++)
					{
						t_blur_ptr[x] = SkAlphaMul(t_blur_ptr[x], SkAlpha255To256(t_mask_ptr[x]));
						t_blur_ptr[x] = SkAlphaMul(t_blur_ptr[x], SkAlpha255To256(p_color >> 24));
					}
					
					t_blur_ptr += t_blurred_mask . fRowBytes;
					t_mask_ptr += p_mask . fRowBytes;
				}
				
				t_blurred_mask . fImage = t_blurred_mask . getAddr8(t_inside . x(), t_inside . y());
				t_blurred_mask . fBounds = t_inside;
			}
		}
		break;
			
		case kOXTGBlurTypeInvertedInner:
		{
			// We process the generated mask so that the mask consists only of pixels
			// in the intersection of not(blur-mask) and mask.
			SkMask t_tmp_mask;
			t_tmp_mask . fFormat = p_mask . fFormat;
			t_tmp_mask . fBounds = p_mask . fBounds;
			t_tmp_mask . fRowBytes = p_mask . fRowBytes;
			t_tmp_mask . fImage = OXTGMaskAllocImage(p_mask . computeImageSize());
			if (t_tmp_mask . fImage == nullptr)
			{
				SkMask::FreeImage(t_old_blurred_mask_fImage);
				return;
			}
			
			uint8_t *t_mask_ptr = nullptr;
			uint8_t *t_shape_ptr =
				(p_mask . fImage - p_mask . fBounds . left());
			uint8_t *t_blur_ptr =
				(t_tmp_mask . fImage - t_tmp_mask . fBounds . left());
			if (t_overlap)
			{
				t_mask_ptr = t_blurred_mask . getAddr8(t_inside . x(), t_inside . y());
				t_mask_ptr -= t_inside . left();
			}
			
			// MW-2013-10-31: [[ Bug 11325 ]] Attenuate the mask appropriately, including
			//   applying the opacity.
			for(int y = t_tmp_mask . fBounds . top(); y < t_tmp_mask . fBounds . bottom(); y++)
			{
				if (!t_overlap || y < t_inside . top() || y >= t_inside . bottom())
				{
					for(int x = t_tmp_mask . fBounds . left(); x < t_tmp_mask . fBounds . right(); x++)
						t_blur_ptr[x] = SkAlphaMul(t_shape_ptr[x], SkAlpha255To256(p_color >> 24));
				}
				else
				{
					int x;
					for(x = t_tmp_mask . fBounds . left(); x < t_inside . left(); x++)
						t_blur_ptr[x] = SkAlphaMul(t_shape_ptr[x], SkAlpha255To256(p_color >> 24));
					
					for(x = t_inside . left(); x < t_inside . right(); x++)
					{
						t_blur_ptr[x] = SkAlphaMul(t_shape_ptr[x], SkAlpha255To256(255 - t_mask_ptr[x]));
						t_blur_ptr[x] = SkAlphaMul(t_blur_ptr[x], SkAlpha255To256(p_color >> 24));
					}
					
					for(x = t_inside . right(); x < t_tmp_mask . fBounds . right(); x++)
						t_blur_ptr[x] = SkAlphaMul(t_shape_ptr[x], SkAlpha255To256(p_color >> 24));
					
					t_mask_ptr += t_blurred_mask . fRowBytes;
				}
				
				t_blur_ptr += t_tmp_mask . fRowBytes;
				t_shape_ptr += p_mask . fRowBytes;
			}
			
			/*if (t_overlap)
			{
				uint8_t *t_blur_ptr, *t_tmp_mask_ptr;
				t_blur_ptr = t_blurred_mask . getAddr8(t_inside . x(), t_inside . y());
				t_tmp_mask_ptr = t_tmp_mask . getAddr8(t_inside . x(), t_inside . y());
				for(int y = 0; y < t_inside . height(); y++)
				{
					for(int x = 0; x < t_inside . width(); x++)
						t_tmp_mask_ptr[x] = SkAlphaMul(255 - t_blur_ptr[x], SkAlpha255To256(t_tmp_mask_ptr[x]));
					
					t_blur_ptr += t_blurred_mask . fRowBytes;
					t_tmp_mask_ptr += t_tmp_mask . fRowBytes;
				}
			}*/
			
			SkMask::FreeImage(t_blurred_mask . fImage);
			
			t_blurred_mask . fImage = t_tmp_mask . fImage;
			t_blurred_mask . fBounds = t_tmp_mask . fBounds;
			t_blurred_mask . fRowBytes = t_tmp_mask . fRowBytes;
			t_old_blurred_mask_fImage = t_blurred_mask . fImage;
		}
		break;
			
		case kOXTGBlurTypeOuter:
		{
			// We process the generated mask so that the mask consists only of pixels
			// in the intersection of blur-mask and not(mask).
			
			uint8_t *t_blur_ptr, *t_mask_ptr;
			t_blur_ptr = t_blurred_mask . fImage;
			t_blur_ptr -= t_blurred_mask . fBounds . left();
			t_mask_ptr = p_mask . getAddr8(t_inside . x(), t_inside . y());
			t_mask_ptr -= t_inside . left();
			
			// MW-2013-10-31: [[ Bug 11325 ]] Attenuate the mask appropriately, including
			//   applying the opacity.
			for(int y = t_blurred_mask . fBounds . top(); y < t_blurred_mask . fBounds . bottom(); y++)
			{
				if (y < t_inside . top() || y >= t_inside . bottom())
				{
					for(int x = t_blurred_mask . fBounds . left(); x < t_blurred_mask . fBounds . right(); x++)
						t_blur_ptr[x] = SkAlphaMul(t_blur_ptr[x], SkAlpha255To256(p_color >> 24));
				}
				else
				{
					int x;
					for(x = t_blurred_mask . fBounds . left(); x < t_inside . left(); x++)
						t_blur_ptr[x] = SkAlphaMul(t_blur_ptr[x], SkAlpha255To256(p_color >> 24));
					
					for(x = t_inside . left(); x < t_inside . right(); x++)
					{
						t_blur_ptr[x] = SkAlphaMul(t_blur_ptr[x], SkAlpha255To256(255 - t_mask_ptr[x]));
						t_blur_ptr[x] = SkAlphaMul(t_blur_ptr[x], SkAlpha255To256(p_color >> 24));
					}
					
					for(x = t_inside . right(); x < t_blurred_mask . fBounds . right(); x++)
						t_blur_ptr[x] = SkAlphaMul(t_blur_ptr[x], SkAlpha255To256(p_color >> 24));
					
					t_mask_ptr += p_mask . fRowBytes;
				}
				
				t_blur_ptr += t_blurred_mask . fRowBytes;
			}
		}
		break;
			
		default:
			break;
	}
		
	// MW-2013-10-31: [[ Bug 11325 ]] We fill the mask with a solid color.
	p_color |= 0xff000000;
	
	// Configure the paint.
	SkPaint t_paint;
	t_paint . setStyle(SkPaint::kFill_Style);
	t_paint . setColor(OXTGColorToSkColor(p_color));
	//t_paint . setShader(&t_shader);
	
	t_paint.setBlendMode(OXTGBlendModeToSkBlendMode(p_blend));

	// Now paint.
	OXTGMaskedDeviceFill(*self->layer->canvas, t_blurred_mask, t_paint);
	
	// Free the blurred mask.
	SkMask::FreeImage(t_old_blurred_mask_fImage);
}

static void OXTGContextRenderEffects(OXTGContextRef self, OXTGContextLayerRef p_child, const OXTGBitmapEffects& p_effects)
{
	const SkBitmap& t_child_bitmap = p_child -> canvas -> getTopDevice() -> accessBitmap(false);
	
	SkMask t_child_mask;
	t_child_mask . fFormat = SkMask::kA8_Format;
	t_child_mask . fBounds . set(p_child -> origin_x, p_child -> origin_y, p_child -> origin_x + t_child_bitmap . width(), p_child -> origin_y + t_child_bitmap . height());
	t_child_mask . fRowBytes = t_child_mask . fBounds . width();
	t_child_mask . fImage = OXTGMaskAllocImage(t_child_mask . computeImageSize());
	
	// (Without memory for the mask the layer is drawn without its effects)
	OXTGBitmapEffects t_effects = p_effects;
	if (t_child_mask . fImage == nullptr)
	{
		t_effects . has_color_overlay = false;
		t_effects . has_inner_glow = false;
		t_effects . has_inner_shadow = false;
		t_effects . has_outer_glow = false;
		t_effects . has_drop_shadow = false;
	}
	
	for(int y = 0; t_child_mask . fImage != nullptr && y < t_child_bitmap . height(); y++)
		for(int x = 0; x < t_child_bitmap . width(); x++)
			t_child_mask . fImage[y * t_child_mask . fRowBytes + x] = *(((uint32_t *)t_child_bitmap . getPixels()) + y * t_child_bitmap . rowBytes() / 4 + x) >> 24;
	
	if (t_effects . has_drop_shadow)
		OXTGContextRenderEffect(self,
							   t_child_mask,
							   OXTGSizeMake(t_effects . drop_shadow . size, t_effects . drop_shadow . size),
							   OXTGSizeMake(t_effects . drop_shadow . x_offset, t_effects . drop_shadow . y_offset),
							   t_effects . drop_shadow . spread,
							   t_effects . drop_shadow . knockout ? kOXTGBlurTypeOuter : kOXTGBlurTypeNormal,
							   t_effects . drop_shadow . color,
							   t_effects . drop_shadow . blend_mode);
	
	if (t_effects . has_outer_glow)
		OXTGContextRenderEffect(self,
							   t_child_mask,
							   OXTGSizeMake(t_effects . outer_glow . size, t_effects . outer_glow . size),
							   OXTGSizeMake(0.0, 0.0),
							   t_effects . outer_glow . spread,
							   kOXTGBlurTypeNormal,
							   t_effects . outer_glow . color,
							   t_effects . outer_glow . blend_mode);
							   
	if (!t_effects . isolated)
	{
		// Render the layer itself (using the layer's alpha and blend mode - well, if we can agree that's a good change!).
		self->layer->canvas->save();
		self->layer->canvas->resetMatrix();
		self->layer->canvas->drawBitmap(t_child_bitmap, p_child->origin_x, p_child->origin_y, NULL);
		self->layer->canvas->restore();
	}
	
	if (t_effects . has_inner_shadow)
		OXTGContextRenderEffect(self,
							   t_child_mask,
							   OXTGSizeMake(t_effects . inner_shadow . size, t_effects . inner_shadow . size),
							   OXTGSizeMake(t_effects . inner_shadow . x_offset, t_effects . inner_shadow . y_offset),
							   t_effects . inner_shadow . spread,
							   kOXTGBlurTypeInvertedInner,
							   t_effects . inner_shadow . color,
							   t_effects . inner_shadow . blend_mode);
	
	if (t_effects . has_inner_glow)
		OXTGContextRenderEffect(self,
							   t_child_mask,
							   OXTGSizeMake(t_effects . inner_glow . size, t_effects . inner_glow . size),
							   OXTGSizeMake(0.0, 0.0),
							   t_effects . inner_glow . spread,
							   t_effects . inner_glow . inverted ? kOXTGBlurTypeInvertedInner : kOXTGBlurTypeInner,
							   t_effects . inner_glow . color,
							   t_effects . inner_glow . blend_mode);
	
	if (t_effects . has_color_overlay)
	{
		OXTGColor t_color;
		t_color = t_effects . color_overlay . color;
		
		// MW-2013-10-31: [[ Bug 11325 ]] Apply the opacity to the mask.
		uint8_t *t_blur_ptr;
		t_blur_ptr = t_child_mask . fImage;
		for(int y = 0; y < t_child_mask . fBounds . height(); y++)
		{
			for(int x = 0; x < t_child_mask . fBounds . width(); x++)
				t_blur_ptr[x] = SkAlphaMul(t_blur_ptr[x], SkAlpha255To256(t_color >> 24));
			
			t_blur_ptr += t_child_mask . fRowBytes;
		}
		
		t_color |= 0xff000000;
		
		SkPaint t_paint;
		t_paint . setStyle(SkPaint::kFill_Style);
		t_paint . setColor(OXTGColorToSkColor(t_color));
		
		t_paint.setBlendMode(OXTGBlendModeToSkBlendMode(t_effects.color_overlay.blend_mode));

		OXTGMaskedDeviceFill(*self->layer->canvas, t_child_mask, t_paint);
	}
	
	SkMask::FreeImage(t_child_mask . fImage);
}

void OXTGContextEnd(OXTGContextRef self)
{
	if (!OXTGContextIsValid(self))
		return;
		
	if (self -> layer -> nesting > 0)
	{
		//OXTGContextRestore(self);
		self -> layer -> nesting -= 1;
		return;
	}
	
	if (self -> layer -> parent == nil)
		return;
		
	// Pop pack the attribute stack to the top state for the previous layer.
	while(!self -> state -> is_layer_begin_pt)
		OXTGContextPopState(self);
	self -> state -> is_layer_begin_pt = false;
	
	OXTGContextLayerRef t_child_layer;
	t_child_layer = self -> layer;
	self -> layer = self -> layer -> parent;
	
	SkPaint t_paint;
	t_paint . setAlpha((U8CPU)(self -> state -> opacity * 255));
	
	t_paint.setBlendMode(OXTGBlendModeToSkBlendMode(self->state->blend_mode));
	
	if (t_child_layer -> has_effects)
	{
		bool t_in_layer;
		t_in_layer = false;	
		if (self -> state -> opacity != 1.0f || self -> state -> blend_mode != kOXTGBlendModeSourceOver)
		{
			SkBaseDevice *t_device = self -> layer -> canvas -> getTopDevice();
			self -> layer -> canvas -> saveLayer(NULL, &t_paint);
			t_in_layer = true;
			// (Skia goes on without the layer when there is no memory for it)
			if (self -> layer -> canvas -> getTopDevice() == t_device && !self -> layer -> canvas -> isClipEmpty())
				self -> is_valid = OXTGMadeWithMemory(false);
		}
		OXTGContextRenderEffects(self, t_child_layer, t_child_layer -> effects);
		if (t_in_layer)
			self -> layer -> canvas -> restore();
	}
	else if (t_child_layer->m_surface == nil)
	{
		// Software-backed layer
		const SkBitmap& t_child_bitmap = t_child_layer->canvas->getTopDevice()->accessBitmap(false);
		self->layer->canvas->save();
		self->layer->canvas->resetMatrix();
		self->layer->canvas->drawBitmap(t_child_bitmap, t_child_layer->origin_x, t_child_layer->origin_y, &t_paint);
		self->layer->canvas->restore();
	}
	else
	{
		// Hardware-backed layer - copy it into RAM
		self->layer->canvas->save();
		self->layer->canvas->resetMatrix();
		t_child_layer->m_surface->draw(self->layer->canvas, t_child_layer->origin_x, t_child_layer->origin_y, &t_paint);
		self->layer->canvas->restore();
	}
	
	OXTGContextLayerDestroy(t_child_layer);
}

void OXTGContextSetOpacity(OXTGContextRef self, OXTGFloat p_opacity)
{	
	if (!OXTGContextIsValid(self))
		return;
	
	self -> state -> opacity = OXTClamp(p_opacity, 0.0f, 1.0f);
}

void OXTGContextSetBlendMode(OXTGContextRef self, OXTGBlendMode p_mode)
{	
	if (!OXTGContextIsValid(self))
		return;

	self -> state -> blend_mode = p_mode;	
}

// Skia ends the program when it has no memory for the edges of a path. (A stroke has an edge on each
// side of the line, and its joins. A line without a width is drawn as it is.)
static bool OXTGPathHasMemoryForEdges(OXTGPathRef p_path, int p_edges_per_point)
{
	size_t t_points = size_t(p_path -> path -> countPoints());
	return t_points <= kOXTGPathSmallSize ||
			OXTGHasMemoryFor(t_points * p_edges_per_point * kOXTGPathEdgeBytesPerPoint);
}

// IM-2013-09-03: [[ RefactorGraphics ]] add new function to replace the context clip rect
void OXTGContextSetClipToRect(OXTGContextRef self, OXTGRectangle p_rect)
{
	if (!OXTGContextIsValid(self))
		return;
	
	self -> layer ->canvas -> clipRect(OXTGRectangleToSkRect(p_rect), SkRegion::kReplace_Op, self -> state -> should_antialias);
}

void OXTGContextClipToRect(OXTGContextRef self, OXTGRectangle p_rect)
{
	if (!OXTGContextIsValid(self))
		return;
	
	// IM-2013-09-03: [[ RefactorGraphics ]] revert clipping region op to intersect
	
	// we use skia to manage the clip entirely rather than storing in state
	// this means any transforms to the clip are handled by skia allowing for more complex clips (rather than just a rect)
	self -> layer -> canvas -> clipRect(OXTGRectangleToSkRect(p_rect), SkRegion::kIntersect_Op, self -> state -> should_antialias);
}

void OXTGContextClipToPath(OXTGContextRef self, OXTGPathRef p_path)
{
    if (!OXTGContextIsValid(self) || !OXTGPathIsValid(p_path))
        return;
    
    if (!OXTGPathHasMemoryForEdges(p_path, 1))
    {
        self -> is_valid = false;
        return;
    }
    
    self -> layer -> canvas -> clipPath(*p_path -> path, SkRegion::kIntersect_Op, self -> state -> should_antialias);
}

void OXTGContextClipToDeviceRegion(OXTGContextRef self, OXTGRegionRef p_region)
{
	if (!OXTGContextIsValid(self) || p_region == nil)
		return;
	
	self -> layer -> canvas -> clipRegion(p_region->region, SkRegion::kIntersect_Op);
}

void OXTGContextClipToRegion(OXTGContextRef self, OXTGRegionRef p_region)
{
	OXTGAffineTransform t_transform;
	t_transform = OXTGContextGetDeviceTransform(self);
	
	OXTGRegionRef t_transformed;
	t_transformed = nil;
	
	if (OXTGAffineTransformIsIdentity(t_transform))
	{
		OXTGContextClipToDeviceRegion(self, p_region);
		return;
	}
	
	if (!OXTGRegionCopyWithTransform(p_region, t_transform, t_transformed))
	{
		self -> is_valid = false;
		return;
	}
	
	OXTGContextClipToDeviceRegion(self, t_transformed);
	
	OXTGRegionDestroy(t_transformed);
}

OXTGRectangle OXTGContextGetClipBounds(OXTGContextRef self)
{	
	// MM-2013-11-25: [[ Bug 11496 ]] When using getClipBounds, Skia outsets the clip by 1 pixel to take account of antialiasing.
	//  This is worked out by get the device clip, outsetting and revesing the transform on the canvas, meanining if there is a scale factor, the outset is scaled.
	//  Instead, we just fetch the device clip and reverse the transform ourselves.
	SkIRect t_dev_i_clip;
	self -> layer -> canvas -> getClipDeviceBounds(&t_dev_i_clip);	
	SkRect t_dev_clip;
	t_dev_clip = SkRect::MakeLTRB(SkIntToScalar(t_dev_i_clip . left()), SkIntToScalar(t_dev_i_clip . top()), SkIntToScalar(t_dev_i_clip . right()), SkIntToScalar(t_dev_i_clip . bottom()));
	
	const SkMatrix t_transfom = self -> layer -> canvas -> getTotalMatrix();
	SkMatrix t_inverse_transform;
	if (t_transfom . invert(&t_inverse_transform))
	{
		SkRect t_clip;
		t_inverse_transform . mapRect(&t_clip, t_dev_clip);
		// (a rectangle of fractions: its width and height cannot overflow,
		// and are not whole numbers under a scale)
		return OXTGRectangleMake(t_clip . x(), t_clip . y(), t_clip . width(), t_clip . height());
	}
	else
		return OXTGRectangleMake(0.0f, 0.0f, 0.0f, 0.0f);
}

OXTGRectangle OXTGContextGetDeviceClipBounds(OXTGContextRef self)
{
	SkIRect t_clip;
	self -> layer -> canvas -> getClipDeviceBounds(&t_clip);
	return OXTGRectangleMake(t_clip . x(), t_clip . y(), OXTGIWrapSub(t_clip . fRight, t_clip . fLeft), OXTGIWrapSub(t_clip . fBottom, t_clip . fTop));
}

////////////////////////////////////////////////////////////////////////////////

static inline void
OXTGContextSetPaintAndRelease(OXTGContextRef self, OXTGPaintRef p_paint, OXTGPaintRef& x_target)
{
    if (!self->is_valid)
    {
        OXTGRelease(p_paint);
        return;
    }
    
    OXTGAssignAndRelease(x_target, p_paint);
}

static inline void
OXTGContextSetNonePaint(OXTGContextRef self, OXTGPaintRef& x_target)
{
    OXTGContextSetPaintAndRelease(self, nullptr, x_target);
}

static inline void
OXTGContextSetRGBAColorPaint(OXTGContextRef self, OXTGFloat p_red, OXTGFloat p_green, OXTGFloat p_blue, OXTGFloat p_alpha, OXTGPaintRef& x_target)
{
    OXTGPaintRef t_solid_color = nullptr;
    if (!OXTGPaintCreateWithSolidColor(p_red, p_green, p_blue, p_alpha, t_solid_color))
    {
        self->is_valid = false;
        return;
    }
    OXTGContextSetPaintAndRelease(self, t_solid_color, x_target);
}

static inline void
OXTGContextSetPatternPaint(OXTGContextRef self, OXTGImageRef p_image, OXTGAffineTransform p_transform, OXTGImageFilter p_filter, OXTGPaintRef& x_target)
{
    OXTGPaintRef t_pattern = nullptr;
    if (!OXTGPaintCreateWithPattern(p_image, p_transform, p_filter, t_pattern))
    {
        self->is_valid = false;
        return;
    }
    OXTGContextSetPaintAndRelease(self, t_pattern, x_target);
}

static inline void
OXTGContextSetGradientPaint(OXTGContextRef self, OXTGGradientFunction p_function, const OXTGFloat* p_stops, const OXTGColor* p_colors, uindex_t p_ramp_length, bool p_mirror, bool p_wrap, uint32_t p_repeats, OXTGAffineTransform p_transform, OXTGImageFilter p_filter, OXTGPaintRef& x_target)
{
    OXTGPaintRef t_gradient = nullptr;
    if (!OXTGPaintCreateWithGradient(p_function, p_stops, p_colors, p_ramp_length, p_mirror, p_wrap, p_repeats, p_transform, p_filter, t_gradient))
    {
        self->is_valid = false;
        return;
    }
    OXTGContextSetPaintAndRelease(self, t_gradient, x_target);
}

////////////////////////////////////////////////////////////////////////////////
// Fill attributes

void OXTGContextSetFillRule(OXTGContextRef self, OXTGFillRule p_rule)
{
	if (!OXTGContextIsValid(self))
		return;
	
	self -> state -> fill_rule = p_rule;	
}

void OXTGContextSetFillOpacity(OXTGContextRef self, OXTGFloat p_opacity)
{	
	if (!OXTGContextIsValid(self))
		return;
	
	self -> state -> fill_opacity = OXTClamp(p_opacity, 0.0f, 1.0f);
}

void OXTGContextSetFillPaint(OXTGContextRef self, OXTGPaintRef p_paint)
{
    OXTGRetain(p_paint);
    OXTGContextSetPaintAndRelease(self, p_paint, self->state->fill_paint);
}

void OXTGContextSetFillNone(OXTGContextRef self)
{
    OXTGContextSetNonePaint(self, self->state->fill_paint);
}

void OXTGContextSetFillRGBAColor(OXTGContextRef self, OXTGFloat p_red, OXTGFloat p_green, OXTGFloat p_blue, OXTGFloat p_alpha)
{
    OXTGContextSetRGBAColorPaint(self, p_red, p_green, p_blue, p_alpha, self->state->fill_paint);
}

void OXTGContextSetFillPattern(OXTGContextRef self, OXTGImageRef p_image, OXTGAffineTransform p_transform, OXTGImageFilter p_filter)
{
    OXTGContextSetPatternPaint(self, p_image, p_transform, p_filter, self->state->fill_paint);
}

void OXTGContextSetFillGradient(OXTGContextRef self, OXTGGradientFunction p_function, const OXTGFloat* p_stops, const OXTGColor* p_colors, uindex_t p_ramp_length, bool p_mirror, bool p_wrap, uint32_t p_repeats, OXTGAffineTransform p_transform, OXTGImageFilter p_filter)
{
    OXTGContextSetGradientPaint(self, p_function, p_stops, p_colors, p_ramp_length, p_mirror, p_wrap, p_repeats, p_transform, p_filter, self->state->fill_paint);
}

void OXTGContextSetFillPaintStyle(OXTGContextRef self, OXTGPaintStyle p_paint_style)
{
	if (!OXTGContextIsValid(self))
		return;
	
	self -> state -> fill_style = p_paint_style;
}

////////////////////////////////////////////////////////////////////////////////
// Stroke attributes

void OXTGContextSetStrokeOpacity(OXTGContextRef self, OXTGFloat p_opacity)
{	
	if (!OXTGContextIsValid(self))
		return;
	
	self -> state -> stroke_opacity = OXTClamp(p_opacity, 0.0f, 1.0f);
}

void OXTGContextSetStrokePaint(OXTGContextRef self, OXTGPaintRef p_paint)
{
    OXTGRetain(p_paint);
    OXTGContextSetPaintAndRelease(self, p_paint, self->state->stroke_paint);
}

void OXTGContextSetStrokeNone(OXTGContextRef self)
{
    OXTGContextSetNonePaint(self, self->state->stroke_paint);
}

void OXTGContextSetStrokeRGBAColor(OXTGContextRef self, OXTGFloat p_red, OXTGFloat p_green, OXTGFloat p_blue, OXTGFloat p_alpha)
{	
    OXTGContextSetRGBAColorPaint(self, p_red, p_green, p_blue, p_alpha, self->state->stroke_paint);
}

void OXTGContextSetStrokePattern(OXTGContextRef self, OXTGImageRef p_image, OXTGAffineTransform p_transform, OXTGImageFilter p_filter)
{
    OXTGContextSetPatternPaint(self, p_image, p_transform, p_filter, self->state->stroke_paint);
}

void OXTGContextSetStrokeGradient(OXTGContextRef self, OXTGGradientFunction p_function, const OXTGFloat* p_stops, const OXTGColor* p_colors, uindex_t p_ramp_length, bool p_mirror, bool p_wrap, uint32_t p_repeats, OXTGAffineTransform p_transform, OXTGImageFilter p_filter)
{
    OXTGContextSetGradientPaint(self, p_function, p_stops, p_colors, p_ramp_length, p_mirror, p_wrap, p_repeats, p_transform, p_filter, self->state->stroke_paint);
}

void OXTGContextSetStrokeWidth(OXTGContextRef self, OXTGFloat p_width)
{	
	if (!OXTGContextIsValid(self))
		return;
	
	self -> state -> stroke_attr . width = p_width;
}

void OXTGContextSetStrokeMiterLimit(OXTGContextRef self, OXTGFloat p_limit)
{
	if (!OXTGContextIsValid(self))
		return;
	
	self -> state -> stroke_attr . miter_limit = p_limit;
}

void OXTGContextSetStrokeJoinStyle(OXTGContextRef self, OXTGJoinStyle p_style)
{	
	if (!OXTGContextIsValid(self))
		return;
	
	self -> state -> stroke_attr . join_style = p_style;
}

void OXTGContextSetStrokeCapStyle(OXTGContextRef self, OXTGCapStyle p_style)
{	
	if (!OXTGContextIsValid(self))
		return;
	
	self -> state -> stroke_attr . cap_style = p_style;
}

void OXTGContextSetStrokeDashOffset(OXTGContextRef self, OXTGFloat p_offset)
{
	if (self->state->stroke_attr.dashes != nullptr)
	{
		OXTGContextSetStrokeDashes(self,
								  p_offset,
								  self->state->stroke_attr.dashes->lengths,
								  self->state->stroke_attr.dashes->count);
	}
	else
	{
		OXTGContextSetStrokeDashes(self, p_offset, nullptr, 0);
	}
}

void OXTGContextSetStrokeDashArray(OXTGContextRef self, const OXTGFloat *p_lengths, uindex_t p_arity)
{
    OXTGContextSetStrokeDashes(self, self->state->stroke_attr.dashes != nullptr ? self->state->stroke_attr.dashes->phase : 0, p_lengths, p_arity);
}

void OXTGContextSetStrokeDashes(OXTGContextRef self, OXTGFloat p_phase, const OXTGFloat *p_lengths, uindex_t p_arity)
{
	if (!OXTGContextIsValid(self))
		return;

	bool t_success = true;

	OXTGDashesRef t_dashes = nullptr;
	if (t_success)
	{
		t_success = OXTGDashesCreate(p_phase, p_lengths, p_arity, t_dashes);
	}

	if (t_success)
    {
		OXTGDashesRelease(self -> state -> stroke_attr . dashes);
		self -> state -> stroke_attr . dashes = t_dashes;
    }

	self -> is_valid = t_success;
}

void OXTGContextSetStrokePaintStyle(OXTGContextRef self, OXTGPaintStyle p_paint_style)
{
	if (!OXTGContextIsValid(self))
		return;

	self -> state -> stroke_style = p_paint_style;
}

////////////////////////////////////////////////////////////////////////////////
// Transforms - concatenated with the current CTM.

inline static bool OXTGContextSetCTM(OXTGContextRef self, OXTGAffineTransform p_transform)
{
    self->state->transform = p_transform;
	
	SkMatrix t_matrix;
	OXTGAffineTransformToSkMatrix(OXTGAffineTransformConcat(self->state->base_transform, p_transform), t_matrix);
	self -> layer -> canvas -> setMatrix(t_matrix);
    
	// no need to transform the clip at this point as this is handled internally by skia
	return true;
}

void OXTGContextSetTransform(OXTGContextRef self, OXTGAffineTransform p_transform)
{
	if (!OXTGContextIsValid(self))
		return;
    
    OXTGContextSetCTM(self, p_transform);
}

void OXTGContextConcatCTM(OXTGContextRef self, OXTGAffineTransform p_transform)
{
	if (!OXTGContextIsValid(self))
		return;
	
    OXTGContextSetCTM(self, OXTGAffineTransformConcat(self->state->transform, p_transform));
}

void OXTGContextRotateCTM(OXTGContextRef self, OXTGFloat p_angle)
{
	if (!OXTGContextIsValid(self))
		return;
	
	OXTGContextConcatCTM(self, OXTGAffineTransformMakeRotation(p_angle));
}

void OXTGContextTranslateCTM(OXTGContextRef self, OXTGFloat p_xoffset, OXTGFloat p_yoffset)
{
	if (!OXTGContextIsValid(self))
		return;
	
	OXTGContextConcatCTM(self, OXTGAffineTransformMakeTranslation(p_xoffset, p_yoffset));
}

void OXTGContextScaleCTM(OXTGContextRef self, OXTGFloat p_xscale, OXTGFloat p_yscale)
{
	if (!OXTGContextIsValid(self))
		return;
	
	OXTGContextConcatCTM(self, OXTGAffineTransformMakeScale(p_xscale, p_yscale));
}

void OXTGContextResetCTM(OXTGContextRef self)
{
	if (!OXTGContextIsValid(self))
		return;
	
	self -> is_valid = OXTGContextSetCTM(self, OXTGAffineTransformMakeIdentity());	
}

OXTGAffineTransform OXTGContextGetDeviceTransform(OXTGContextRef self)
{
	OXTGAffineTransform t_transform;
	OXTGAffineTransformFromSkMatrix(self -> layer -> canvas -> getTotalMatrix(), t_transform);
	return t_transform;
}

////////////////////////////////////////////////////////////////////////////////
// Path primitives

static void OXTGContextEnsurePath(OXTGContextRef self)
{
	if (self -> path == NULL)
		OXTGContextBeginPath(self);
}

void OXTGContextBeginPath(OXTGContextRef self)
{
	if (!OXTGContextIsValid(self))
		return;
	
	bool t_success;
	t_success = true;
	
	if (t_success)
		t_success = self -> path == NULL;
	
	if (t_success)
		t_success = OXTGPathCreateMutable(self -> path);
	
	self -> is_valid = t_success;	
}

void OXTGContextMoveTo(OXTGContextRef self, OXTGPoint p_end_point)
{
	if (!OXTGContextIsValid(self))
		return;
	
	bool t_success;
	t_success = true;
	
	if (t_success)
	{
		OXTGContextEnsurePath(self);
		OXTGPathMoveTo(self -> path, p_end_point);
		t_success = OXTGPathIsValid(self -> path);
	}	
	
	self -> is_valid = t_success;	
}

void OXTGContextLineTo(OXTGContextRef self, OXTGPoint p_end_point)
{
	if (!OXTGContextIsValid(self))
		return;
	
	bool t_success;
	t_success = true;
	
	if (t_success)
	{
		OXTGContextEnsurePath(self);
		OXTGPathLineTo(self -> path, p_end_point);
		t_success = OXTGPathIsValid(self -> path);
	}	
	
	self -> is_valid = t_success;	
}

void OXTGContextQuadraticTo(OXTGContextRef self, OXTGPoint p_control_point, OXTGPoint p_end_point)
{
	if (!OXTGContextIsValid(self))
		return;
	
	bool t_success;
	t_success = true;
	
	if (t_success)
	{
		OXTGContextEnsurePath(self);
		OXTGPathQuadraticTo(self -> path, p_control_point, p_end_point);
		t_success = OXTGPathIsValid(self -> path);
	}	
	
	self -> is_valid = t_success;	
}

void OXTGContextCubicTo(OXTGContextRef self, OXTGPoint p_first_control_point, OXTGPoint p_second_control_point, OXTGPoint p_end_point)
{
	if (!OXTGContextIsValid(self))
		return;
	
	bool t_success;
	t_success = true;
	
	if (t_success)
	{
		OXTGContextEnsurePath(self);
		OXTGPathCubicTo(self -> path, p_first_control_point, p_second_control_point, p_end_point);
		t_success = OXTGPathIsValid(self -> path);
	}
	
	self -> is_valid = t_success;	
}

void OXTGContextArcTo(OXTGContextRef self, OXTGSize p_radii, OXTGFloat p_rotation, bool p_large_arc, bool p_sweep, OXTGPoint end_point)
{
	if (!OXTGContextIsValid(self))
		return;
	
	bool t_success;
	t_success = true;
	
	if (t_success)
	{
		OXTGContextEnsurePath(self);
		OXTGPathArcTo(self -> path, p_radii, p_rotation, p_large_arc, p_sweep, end_point);
		t_success = OXTGPathIsValid(self -> path);
	}	
	
	self -> is_valid = t_success;	
}

void OXTGContextCloseSubpath(OXTGContextRef self)
{
	if (!OXTGContextIsValid(self))
		return;
	
	bool t_success;
	t_success = true;
	
	if (t_success)
	{
		OXTGContextEnsurePath(self);
		OXTGPathCloseSubpath(self -> path);
		t_success = OXTGPathIsValid(self -> path);
	}	
	
	self -> is_valid = t_success;	
}

////////////////////////////////////////////////////////////////////////////////
// Shape primitives - these add to the current path.

void OXTGContextAddRectangle(OXTGContextRef self, OXTGRectangle p_bounds)
{
	if (!OXTGContextIsValid(self))
		return;
	
	bool t_success;
	t_success = true;
	
	if (t_success)
	{
		OXTGContextEnsurePath(self);
		OXTGPathAddRectangle(self -> path, p_bounds);
		t_success = OXTGPathIsValid(self -> path);
	}
	
	self -> is_valid = t_success;	
}

void OXTGContextAddRoundedRectangle(OXTGContextRef self, OXTGRectangle p_bounds, OXTGSize p_corner_radii)
{
	if (!OXTGContextIsValid(self))
		return;
	
	bool t_success;
	t_success = true;
	
	if (t_success)
	{
		OXTGContextEnsurePath(self);
		OXTGPathAddRoundedRectangle(self -> path, p_bounds, p_corner_radii);
		t_success = OXTGPathIsValid(self -> path);
	}
	
	self -> is_valid = t_success;
}

void OXTGContextAddEllipse(OXTGContextRef self, OXTGPoint p_center, OXTGSize p_radii, OXTGFloat p_rotation)
{
	if (!OXTGContextIsValid(self))
		return;
	
	bool t_success;
	t_success = true;
	
	if (t_success)
	{
		OXTGContextEnsurePath(self);
		OXTGPathAddEllipse(self -> path, p_center, p_radii, p_rotation);
		t_success = OXTGPathIsValid(self -> path);
	}
	
	self -> is_valid = t_success;
}

void OXTGContextAddArc(OXTGContextRef self, OXTGPoint p_center, OXTGSize p_radii, OXTGFloat p_rotation, OXTGFloat p_start_angle, OXTGFloat p_finish_angle)
{
	if (!OXTGContextIsValid(self))
		return;
	
	bool t_success;
	t_success = true;
	
	if (t_success)
	{
		OXTGContextEnsurePath(self);
		OXTGPathAddArc(self -> path, p_center, p_radii, p_rotation, p_start_angle, p_finish_angle);
		t_success = OXTGPathIsValid(self -> path);
	}
	
	self -> is_valid = t_success;
}

void OXTGContextAddSector(OXTGContextRef self, OXTGPoint p_center, OXTGSize p_radii, OXTGFloat p_rotation, OXTGFloat p_start_angle, OXTGFloat p_finish_angle)
{
	if (!OXTGContextIsValid(self))
		return;
	
	bool t_success;
	t_success = true;
	
	if (t_success)
	{
		OXTGContextEnsurePath(self);
		OXTGPathAddSector(self -> path, p_center, p_radii, p_rotation, p_start_angle, p_finish_angle);
		t_success = OXTGPathIsValid(self -> path);
	}
	
	self -> is_valid = t_success;	
}

void OXTGContextAddSegment(OXTGContextRef self, OXTGPoint p_center, OXTGSize p_radii, OXTGFloat p_rotation, OXTGFloat p_start_angle, OXTGFloat p_finish_angle)
{
	if (!OXTGContextIsValid(self))
		return;
	
	bool t_success;
	t_success = true;
	
	if (t_success)
	{
		OXTGContextEnsurePath(self);
		OXTGPathAddSegment(self -> path, p_center, p_radii, p_rotation, p_start_angle, p_finish_angle);
		t_success = OXTGPathIsValid(self -> path);
	}
	
	self -> is_valid = t_success;	
}

void OXTGContextAddLine(OXTGContextRef self, OXTGPoint p_start, OXTGPoint p_finish)
{
	if (!OXTGContextIsValid(self))
		return;
	
	bool t_success;
	t_success = true;
	
	if (t_success)
	{
		OXTGContextEnsurePath(self);
		OXTGPathAddLine(self -> path, p_start, p_finish);
		t_success = OXTGPathIsValid(self -> path);
	}	
	
	self -> is_valid = t_success;
}

void OXTGContextAddPolygon(OXTGContextRef self, const OXTGPoint *p_points, uindex_t p_arity)
{
	if (!OXTGContextIsValid(self))
		return;
	
	bool t_success;
	t_success = true;
	
	if (t_success)
	{
		OXTGContextEnsurePath(self);
		OXTGPathAddPolygon(self -> path, p_points, p_arity);
		t_success = OXTGPathIsValid(self -> path);
	}	
	
	self -> is_valid = t_success;
}

void OXTGContextAddPolyline(OXTGContextRef self, const OXTGPoint *p_points, uindex_t p_arity)
{
	if (!OXTGContextIsValid(self))
		return;
	
	bool t_success;
	t_success = true;
	
	if (t_success)
	{
		OXTGContextEnsurePath(self);
		OXTGPathAddPolyline(self -> path, p_points, p_arity);
		t_success = OXTGPathIsValid(self -> path);
	}	
	
	self -> is_valid = t_success;	
}

void OXTGContextAddDot(OXTGContextRef self, OXTGPoint p_location)
{
	if (!OXTGContextIsValid(self))
		return;
	
	bool t_success;
	t_success = true;
	
	if (t_success)
	{		
		// MM-2013-11-25: [[ Bug 11395 ]] Updated dot drawing to be half pixel rectangle.
		OXTGContextEnsurePath(self);
		OXTGPathAddRectangle(self -> path, OXTGRectangleMake(p_location . x, p_location. y, 0.25f, 0.25f));
		t_success = OXTGPathIsValid(self -> path);
	}	
	
	self -> is_valid = t_success;	
}

void OXTGContextAddPath(OXTGContextRef self, OXTGPathRef p_path)
{
	if (!OXTGContextIsValid(self))
		return;
	
	bool t_success;
	t_success = true;
	
	if (t_success)
	{
		OXTGContextEnsurePath(self);
		OXTGPathAddPath(self -> path, p_path);
		t_success = OXTGPathIsValid(self -> path);
	}	
	
	self -> is_valid = t_success;	
}

////////////////////////////////////////////////////////////////////////////////
// Paint setup

static bool
OXTGContextSetupCommon(OXTGContextRef self, OXTGFloat p_opacity, OXTGPaintRef p_paint, OXTGPaintStyle p_paint_style, bool p_is_path, SkPaint &r_paint)
{
    if (!p_paint->Apply(r_paint))
    {
        return false;
    }
    
    switch(p_paint_style)
    {
    case kOXTGPaintStyleOpaque:
        break;
    case kOXTGPaintStyleStippled:
        sk_sp<SkMaskFilter> t_stipple(new (nothrow) SkStippleMaskFilter(p_is_path));
        if (t_stipple == nullptr)
        {
            return false;
        }
        r_paint.setMaskFilter(t_stipple);
        break;
    }
    
    r_paint.setAlpha((U8CPU)(r_paint.getAlpha() * p_opacity));
    r_paint.setAntiAlias(self -> state -> should_antialias);
    r_paint.setBlendMode(OXTGBlendModeToSkBlendMode(self->state->blend_mode));
    
    return true;
}
    

bool OXTGContextSetupFill(OXTGContextRef self, SkPaint &r_paint, bool p_is_path)
{
    if (!OXTGContextSetupCommon(self, self->state->fill_opacity, self->state->fill_paint, self->state->fill_style, p_is_path, r_paint))
    {
        return false;
    }
	
    r_paint . setStyle(SkPaint::kFill_Style);
	
    return true;
}

bool OXTGContextSetupStroke(OXTGContextRef self, SkPaint &r_paint)
{
    if (!OXTGContextSetupCommon(self, self->state->stroke_opacity, self->state->stroke_paint, self->state->stroke_style, true, r_paint))
    {
        return false;
    }
    
    if (self -> state -> stroke_attr . dashes != NULL)
    {
        sk_sp<SkPathEffect> t_dash_effect;
        if (!OXTGDashesToSkDashPathEffect(self -> state -> stroke_attr . dashes, t_dash_effect))
        {
            return false;
        }
        r_paint.setPathEffect(t_dash_effect);
    }
        
    r_paint . setStrokeWidth(OXTGFloatToSkScalar(self -> state -> stroke_attr . width));
    r_paint . setStrokeMiter(OXTGFloatToSkScalar(self -> state -> stroke_attr . miter_limit));
    r_paint . setStrokeJoin(OXTGJoinStyleToSkJoinStyle(self -> state -> stroke_attr . join_style));
    r_paint . setStrokeCap(OXTGCapStyleToSkCapStyle(self -> state -> stroke_attr . cap_style));
    
    r_paint . setStyle(SkPaint::kStroke_Style);
	
    return true;
}

////////////////////////////////////////////////////////////////////////////////
// Operations

static bool OXTGContextFillPath(OXTGContextRef self, OXTGPathRef p_path)
{
    if (self->state->fill_paint == nullptr)
    {
        return true;
    }
    
	SkPaint t_paint;
	if (!OXTGContextSetupFill(self, t_paint, true) || !OXTGPathHasMemoryForEdges(p_path, 1))
    {
        return false;
    }

    // should probably be careful of setting the fill type and path mutability here
    p_path -> path -> setFillType(OXTGFillRuleToSkFillType(self -> state -> fill_rule));
    self -> layer -> canvas -> drawPath(*p_path -> path, t_paint);

    return true;
}

static bool OXTGContextStrokePath(OXTGContextRef self, OXTGPathRef p_path)
{	
    if (self->state->stroke_paint == nullptr)
    {
        return true;
    }
		
	SkPaint t_paint;
	if (!OXTGContextSetupStroke(self, t_paint) ||
		(t_paint . getStrokeWidth() != 0 && !OXTGPathHasMemoryForEdges(p_path, 4)))
    {
        return false;
    }

	self -> layer -> canvas -> drawPath(*p_path -> path, t_paint);
		
	return true;
}

// Copy the current path as an (immutable) path object. If the context is invalid, or
// the path could not be copied the (empty) error path is returned. Note that failure
// to copy the path does *not* cause the context to become invalid, rather the returned
// path is.
void OXTGContextCopyPath(OXTGContextRef self, OXTGPathRef& r_path)
{
	if (!OXTGContextIsValid(self))
		return;
	
	bool t_success;
	t_success = true;
	
	if (t_success)
	{
		OXTGPathCopy(self -> path, r_path);
		t_success = OXTGPathIsValid(r_path);
	}
	
	self -> is_valid = t_success;
}

// Fill the current path using the current paint and fill rule. This discards the path.
void OXTGContextFill(OXTGContextRef self)
{
	if (!OXTGContextIsValid(self))
		return;
	
    if (self -> path == nil)
        return;
    
	bool t_success;
	t_success = true;
	
	if (t_success)
		t_success = OXTGContextFillPath(self, self -> path);
	
	if (t_success)
	{
		OXTGPathRelease(self -> path);
		self -> path = NULL;
	}
	
	self -> is_valid = t_success;	
}

// Thicken the current path using the current stroke attributes and fill the resulting
// path using the non-zero rule. This discards the path.
void OXTGContextStroke(OXTGContextRef self)
{
	if (!OXTGContextIsValid(self))
		return;
	
    if (self -> path == nil)
        return;
    
	bool t_success;
	t_success = true;
    
	if (t_success)
		t_success = OXTGContextStrokePath(self, self -> path);
	
	if (t_success)
	{
		OXTGPathRelease(self -> path);
		self -> path = NULL;
	}	
	
	self -> is_valid = t_success;
}

// Fills the current path using the current paint and fill rule. Then thicken the current
// path using the current stroke attributes and fill the resulting path using the non-zero
// rule. This discards the path.
void OXTGContextFillAndStroke(OXTGContextRef self)
{
	if (!OXTGContextIsValid(self))
		return;
	
    if (self -> path == nil)
        return;
    
	bool t_success;
	t_success = true;
	
	if (t_success)
		t_success = OXTGContextFillPath(self, self -> path);
	
	if (t_success)
		t_success = OXTGContextStrokePath(self, self -> path);
	
	if (t_success)
	{
		OXTGPathRelease(self -> path);
		self -> path = NULL;
	}
	
	self -> is_valid = t_success;
}

// Intersects the current clipping path with the current path; the inside of the current
// path is determined with the current fill rule. This discards the path.
void OXTGContextClip(OXTGContextRef self)
{
	if (!OXTGContextIsValid(self))
		return;
	
	if (!OXTGPathIsValid(self -> path) || !OXTGPathHasMemoryForEdges(self -> path, 1))
	{
		self -> is_valid = false;
		return;
	}
	
	self -> path -> path -> setFillType(OXTGFillRuleToSkFillType(self -> state -> fill_rule));
	self -> layer -> canvas -> clipPath(*self -> path -> path, SkRegion::kIntersect_Op, self -> state -> should_antialias);
	OXTGPathRelease(self -> path);
	self -> path = NULL;
}

////////////////////////////////////////////////////////////////////////////////

static bool OXTGContextDrawSkBitmap(OXTGContextRef self, const SkBitmap &p_bitmap, const OXTGRectangle *p_center, const OXTGRectangle *p_src, const OXTGRectangle &p_dst, OXTGImageFilter p_filter)
{
	bool t_success;
	t_success = true;
	
	// (A mask that is painted with nothing isn't seen)
	if (p_bitmap . colorType() == SkColorType::kAlpha_8_SkColorType && self -> state -> fill_paint == nullptr)
		return true;

	SkPaint t_paint;
	if (t_success)
	{
		if (p_bitmap . colorType() == SkColorType::kAlpha_8_SkColorType)
			t_success = OXTGContextSetupFill(self, t_paint);
		else
		{			
			t_paint . setAlpha((U8CPU) (self -> state -> opacity * 255));
			t_paint . setBlendMode(OXTGBlendModeToSkBlendMode(self->state->blend_mode));
		}
	}

	if (t_success)
	{
		// MM-2014-03-12: [[ Bug 11892 ]] If we are not transforming the image, there's no need to apply any filtering.
		//  Was causing issues in Skia with non null blend modes.

		// IM-2014-06-19: [[ Bug 12557 ]] More rigourous check to see if we need a filter - Skia will complain if a filter
		// is used for translation-only transforms or scaling transforms close to the identity.
		SkMatrix t_matrix;
		t_matrix = self->layer->canvas->getTotalMatrix();

		OXTGRectangle t_tmp_src;
		if (p_src != nil)
			t_tmp_src = *p_src;
		else
			t_tmp_src = OXTGRectangleMake(0, 0, p_bitmap.width(), p_bitmap.height());

		// preconcat the current transform with the transformation from source -> dest rect to obtain the total transformation.
		SkMatrix t_rect_to_rect;
		t_rect_to_rect.setRectToRect(OXTGRectangleToSkRect(t_tmp_src), OXTGRectangleToSkRect(p_dst), SkMatrix::kFill_ScaleToFit);

		t_matrix.preConcat(t_rect_to_rect);

		bool t_no_filter = false;

		// Translation only - no filter
		if ((t_matrix.getType() & ~SkMatrix::kTranslate_Mask) == 0)
			t_no_filter = true;
		else if ((t_matrix.getType() & ~(SkMatrix::kTranslate_Mask | SkMatrix::kScale_Mask)) == 0)
		{
			// Translate and scale - if the transformed & rounded destination is the same size as the source then don't filter
			SkRect src, dst;
			src.setXYWH(t_tmp_src.origin.x, t_tmp_src.origin.y, t_tmp_src.size.width, t_tmp_src.size.height);

			t_matrix.mapPoints(SkTCast<SkPoint*>(&dst),
				SkTCast<const SkPoint*>(&src),
				2);

			SkIRect idst = OXTGSkRectRound(dst);
			t_no_filter = OXTGIWrapSub(idst.fRight, idst.fLeft) == t_tmp_src.size.width && OXTGIWrapSub(idst.fBottom, idst.fTop) == t_tmp_src.size.height;
		}

		if (t_no_filter)
		{
			t_paint . setAntiAlias(false);
			t_paint . setFilterQuality(SkFilterQuality::kNone_SkFilterQuality);
		}
		else
		{
			// MM-2014-01-09: [[ ImageFilterUpdate ]] Updated filters to use Skia's new filter levels.
			switch (p_filter)
			{
				case kOXTGImageFilterNone:
					t_paint . setAntiAlias(false);
					t_paint . setFilterQuality(SkFilterQuality::kNone_SkFilterQuality);
					break;
				case kOXTGImageFilterLow:
					t_paint . setAntiAlias(false);
					t_paint . setFilterQuality(SkFilterQuality::kLow_SkFilterQuality);
					break;
				case kOXTGImageFilterMedium:
					t_paint . setAntiAlias(true);
					t_paint . setFilterQuality(SkFilterQuality::kMedium_SkFilterQuality);
					break;
				case kOXTGImageFilterHigh:
					t_paint . setAntiAlias(true);
					t_paint  .setFilterQuality(SkFilterQuality::kHigh_SkFilterQuality);
					break;
			}
			
			// (Skia makes smaller copies of the bitmap, a third of its size together, and ends the
			// program when there is no memory for them)
			if (p_filter >= kOXTGImageFilterMedium && t_matrix . getMinScale() < 1)
				t_success = OXTGHasMemoryFor(p_bitmap . getSize() / 3);
		}
		
		if (!t_success)
			return false;
		
		SkRect t_src_rect = SkRect::Make(p_bitmap.bounds());
		if (p_src != nil)
		{
			t_src_rect = OXTGRectangleToSkRect(*p_src);
		}

        if (p_src != nil || p_center == nil)
            self -> layer -> canvas -> drawBitmapRect(p_bitmap, t_src_rect, OXTGRectangleToSkRect(p_dst), &t_paint);
        else
        {
            SkIRect t_center;
            t_center . fLeft = OXTRealToInteger<int32_t>(ceilf(p_center -> origin . x));
            t_center . fTop = OXTRealToInteger<int32_t>(ceilf(p_center -> origin . y));
            t_center . fRight = OXTRealToInteger<int32_t>(floorf(p_center -> origin . x + p_center -> size . width));
            t_center . fBottom = OXTRealToInteger<int32_t>(floorf(p_center -> origin . y + p_center -> size . height));
            self -> layer -> canvas -> drawBitmapNine(p_bitmap, t_center, OXTGRectangleToSkRect(p_dst), &t_paint);
        }
	}
	
	return t_success;
}

void OXTGContextDrawImage(OXTGContextRef self, OXTGImageRef p_image, OXTGRectangle p_dst, OXTGImageFilter p_filter)
{
	if (!OXTGImageIsValid(p_image))
		return;

	self -> is_valid = OXTGContextDrawSkBitmap(self, *p_image->bitmap, nil, nil, p_dst, p_filter);
}

void OXTGContextDrawImageWithCenter(OXTGContextRef self, OXTGImageRef p_image, OXTGRectangle p_center, OXTGRectangle p_dst, OXTGImageFilter p_filter)
{
	if (!OXTGImageIsValid(p_image))
		return;
    
	self -> is_valid = OXTGContextDrawSkBitmap(self, *p_image->bitmap, &p_center, nil, p_dst, p_filter);
}
void OXTGContextDrawRectOfImage(OXTGContextRef self, OXTGImageRef p_image, OXTGRectangle p_src, OXTGRectangle p_dst, OXTGImageFilter p_filter)
{
	if (!OXTGImageIsValid(p_image))
		return;

	self -> is_valid = OXTGContextDrawSkBitmap(self, *p_image->bitmap, nil, &p_src, p_dst, p_filter);
}

void OXTGContextDrawPixels(OXTGContextRef self, const OXTGRaster& p_raster, OXTGRectangle p_dst, OXTGImageFilter p_filter)
{
	if (!OXTGContextIsValid(self))
		return;
	
	bool t_success;
	t_success = true;
	
	SkBitmap t_bitmap;
	if (t_success)
		t_success = OXTGRasterToSkBitmap(p_raster, kOXTGPixelOwnershipTypeBorrow, t_bitmap);

	if (t_success)
		t_success = OXTGContextDrawSkBitmap(self, t_bitmap, nil, nil, p_dst, p_filter);
	
	self -> is_valid = t_success;
}

////////////////////////////////////////////////////////////////////////////////

static OXTGCacheTableRef s_measure_cache = NULL;

void OXTGTextMeasureCacheInitialize(void)
{
    // MM-2014-01-09: [[ Bug 11623 ]] Make sure we initialise globals otherwise old values will be present on Android after restart.
    s_measure_cache = NULL;
	srand(time(NULL));
	// (Each text is measured anew without it)
	OXTGCacheTableCreate(kOXTGTextMeasureCacheTableSize, kOXTGTextMeasureCacheMaxOccupancy, kOXTGTextMeasureCacheByteSize, s_measure_cache);
}

void OXTGTextMeasureCacheFinalize(void)
{
	OXTGCacheTableDestroy(s_measure_cache);
    s_measure_cache = NULL;
}

void OXTGTextMeasureCacheCompact(void)
{
	OXTGCacheTableCompact(s_measure_cache);
}

// MM-2014-04-16: [[ Bug 11964 ]] Updated prototype to take transform parameter.
//  The transform is used when we are measuring text with the intention of drawing it scaled. The width is still returned in logical units.
//  (i.e. we measure the text as if scaled, the transform back to logical units - needed where text doesn't scale linearly).
OXTGFloat OXTGContextMeasurePlatformText(OXTGContextRef self, const unichar_t *p_text, uindex_t p_length, const OXTGFont &p_font, const OXTGAffineTransform &p_transform)
{
	if (p_length == 0 || p_text == NULL)
		return 0.0;
	
	if (p_length >= kOXTGTextMeasureCacheMaxStringLength)
		return __OXTGContextMeasurePlatformText(self, p_text, p_length, p_font, p_transform);
	
	bool t_success;
	t_success = true;
	
	if (t_success)
		t_success = s_measure_cache != NULL;
	
	void *t_key;
	t_key = NULL;
	uint32_t t_key_length;
	if (t_success)
	{
        // MM-2014-06-02: [[ CoreText ]] We no no longer need to store the style - was only needed by Mac/ATSUI.
		t_key_length = p_length + sizeof(p_length) + sizeof(p_font . fid) + sizeof(p_font . size) + sizeof(p_transform . a) * 4;
		t_success = OXTMemoryNew(t_key_length, t_key);
	}
	
	if (t_success)
	{
		uint8_t *t_key_ptr;
		t_key_ptr = (uint8_t *)t_key;
		
		OXTMemoryCopy(t_key_ptr, p_text, p_length);
		t_key_ptr += p_length;

		OXTMemoryCopy(t_key_ptr, &p_length, sizeof(p_length));
		t_key_ptr += sizeof(p_length);

		OXTMemoryCopy(t_key_ptr, &p_font . fid, sizeof(p_font . fid));
		t_key_ptr += sizeof(p_font . fid);

		// MW-2013-11-07: [[ Bug 11393 ]] Make sure we take into account the 'ideal' flag
		//   when looking up metrics.
		// MW-2013-11-12: [[ Bug 11415 ]] Make sure we use p_font.size and not t_size if not
		//   ideal - otherwise uninitialized values abound...
		uint16_t t_size;
		t_size = p_font . size & 0x3fff;
		if (p_font . ideal)
			t_size |= 1 << 15;
		// MW-2013-12-05: [[ Bug 11535 ]] Set the bit to indicate its got a fixed advance
		//   (fixed advance never varies for a given font at the moment, so this is safe).
		if (p_font . fixed_advance != 0)
			t_size |= 1 << 14;
		OXTMemoryCopy(t_key_ptr, &t_size, sizeof(p_font . size));
		t_key_ptr += sizeof(p_font . size);

		// MM-2014-04-16: [[ Bug 11964 ]] Store the scale of the transform in the key.
		// Don't store translation component of transform as it has no effect on bounds
		OXTMemoryCopy(t_key_ptr, &p_transform . a, sizeof(p_transform . a));
		t_key_ptr += sizeof(p_transform . a);
		OXTMemoryCopy(t_key_ptr, &p_transform . b, sizeof(p_transform . b));
		t_key_ptr += sizeof(p_transform . b);
		OXTMemoryCopy(t_key_ptr, &p_transform . c, sizeof(p_transform . c));
		t_key_ptr += sizeof(p_transform . c);
		OXTMemoryCopy(t_key_ptr, &p_transform . d, sizeof(p_transform . d));
		
		OXTGFloat *t_width_ptr;
		t_width_ptr = (OXTGFloat *) OXTGCacheTableGet(s_measure_cache, t_key, t_key_length);		
		if (t_width_ptr != NULL)
		{
			OXTMemoryDelete(t_key);
			return *t_width_ptr;
		}		
	
		OXTGFloat t_width;
		t_width = __OXTGContextMeasurePlatformText(self, p_text, p_length, p_font, p_transform);
        
        // MM-2014-08-05: [[ Bug 13101 ]] Make sure only 1 thread mutates the measure cache at the time.
		OXTGCacheTableSet(s_measure_cache, t_key, t_key_length, &t_width, sizeof(OXTGFloat));
        
        return t_width;
	}
	
	// (Without the cache, or a key for it)
	return __OXTGContextMeasurePlatformText(self, p_text, p_length, p_font, p_transform);
}

////////////////////////////////////////////////////////////////////////////////

bool OXTGContextCopyImage(OXTGContextRef self, OXTGImageRef &r_image)
{
	if (!OXTGContextIsValid(self))
		return false;
	
	return OXTGImageCreateWithSkBitmap(self->layer->canvas->getDevice()->accessBitmap(false), r_image);
}

////////////////////////////////////////////////////////////////////////////////

