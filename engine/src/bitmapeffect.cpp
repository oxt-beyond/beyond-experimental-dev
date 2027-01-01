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


#include "dispatch.h"
#include "image.h"
#include "stack.h"
#include "util.h"
#include "oxterror.h"
#include "objectstream.h"
#include "packed.h"

#include "bitmapeffect.h"
#include "exec.h"
#include "exec-interface-types.h"

////////////////////////////////////////////////////////////////////////////////
//
// Bitmap effects act on the alpha channel of a layer, producing several layers
// that are composited together to form the final result. Motivation for these
// effects comes from PhotoShop and the syntax/features available at the
// language level reflects this. At present we provide for effects that are
// based on a simple alpha-mask blur - further research is needed to implement
// other effects such as Bevel and Emboss.
//
// Each blur effect involves the following steps:
//   1) Translate the alpha mask of the layer
//   2) Blur the new alpha mask
//   2) Attenuate the new alpha mask by the original alpha mask
//   3) Combine the source color and the new alpha mask
//   4) Composite the resulting src with the dst using a given blend mode.
//

////////////////////////////////////////////////////////////////////////////////

// This record represents a mapping from token to property.
struct OXTBitmapEffectPropertyMap
{
	// The string key for the property
	const char *token;
	// The corresponding property value
	OXTBitmapEffectProperty value;
	// The bit-mask determining which effect types it is applicable to
	uint32_t mask;
};

// The list of properties applicable to the various bitmap effect arrays.
static OXTBitmapEffectPropertyMap s_bitmap_effect_properties[] =
{
	{ "color", kOXTBitmapEffectPropertyColor, kOXTBitmapEffectTypeAllBits },
	{ "opacity", kOXTBitmapEffectPropertyOpacity, kOXTBitmapEffectTypeAllBits },
	{ "blendmode", kOXTBitmapEffectPropertyBlendMode, kOXTBitmapEffectTypeAllBits },
	{ "filter", kOXTBitmapEffectPropertyFilter, kOXTBitmapEffectTypeAllBlurBits },
	{ "size", kOXTBitmapEffectPropertySize, kOXTBitmapEffectTypeAllBlurBits },
	{ "spread", kOXTBitmapEffectPropertySpread, kOXTBitmapEffectTypeAllBlurBits },
	{ "range", kOXTBitmapEffectPropertyRange, kOXTBitmapEffectTypeAllGlowBits },
	{ "knockout", kOXTBitmapEffectPropertyKnockOut, kOXTBitmapEffectTypeDropShadowBit },
	{ "distance", kOXTBitmapEffectPropertyDistance, kOXTBitmapEffectTypeAllShadowBits },
	{ "angle", kOXTBitmapEffectPropertyAngle, kOXTBitmapEffectTypeAllShadowBits },
	{ "source", kOXTBitmapEffectPropertySource, kOXTBitmapEffectTypeInnerGlowBit }
};

// Search the properties array for the given property applicable to the given type.
static Exec_stat OXTBitmapEffectLookupProperty(OXTBitmapEffectType p_type, OXTNameRef p_token, OXTBitmapEffectProperty& r_prop)
{
	// If a lookup error occurs, we store it in this var so we can add it to the
	// error list.
	Exec_errors t_error;
	t_error = EE_BITMAPEFFECT_BADKEY;

	for(uint4 i = 0; i < ELEMENTS(s_bitmap_effect_properties); i++)
	{
		// Check to see if we've found a match.
		if (OXTStringIsEqualToCString(OXTNameGetString(p_token), s_bitmap_effect_properties[i] . token, kOXTCompareCaseless))
		{
			// Check to see if its applicable to this type.
			if ((s_bitmap_effect_properties[i] . mask & (1 << p_type)) != 0)
			{
				r_prop = s_bitmap_effect_properties[i] . value;
				return ES_NORMAL;
			}

			// The key wasn't applicable to this type.
			t_error = EE_BITMAPEFFECT_BADKEYFORTYPE;
			break;
		}
	}

	// Add the error to the error list.
	OXTeerror -> add(t_error, 0, 0, p_token);
	return ES_ERROR;
}

////////////////////////////////////////////////////////////////////////////////

void OXTBitmapEffectsInitialize(OXTBitmapEffectsRef& self)
{
	// Initialize ourselves to empty.
	self = NULL;
}

void OXTBitmapEffectsFinalize(OXTBitmapEffectsRef self)
{
	// If we are the empty list, there is nothing to do.
	if (self == NULL)
		return;

	// Free the effects object.
	delete self;
}

void OXTBitmapEffectsClear(OXTBitmapEffectsRef& self)
{
	// Get rid of any effects object that is present.
	OXTBitmapEffectsFinalize(self);

	// Set ourselves to empty.
	self = NULL;
}

// This method returns true if the bitmap effects object contains effects
// which only affect the interior of the shape.
bool OXTBitmapEffectsIsInteriorOnly(OXTBitmapEffectsRef self)
{
	// No effects are interior only (they have no effect at all!).
	if (self == nil)
		return true;

	// Only interior if mask does not contain outerglow / drop-shadow.
	return (self -> mask & (kOXTBitmapEffectTypeDropShadowBit | kOXTBitmapEffectTypeOuterGlowBit)) == 0;
}

bool OXTBitmapEffectsAssign(OXTBitmapEffectsRef& self, OXTBitmapEffectsRef src)
{
	// We will first build our new value.
	OXTBitmapEffects *t_new_self;

	// If the source is not NULL, then we allocate a new object
	if (src != NULL)
	{
		// Allocate, returning false if it fails.
		t_new_self = new (nothrow) OXTBitmapEffects;
		if (t_new_self == NULL)
			return false;

		// Copy across the source - since OXTBitmapEffects is just a POD type
		// at the moment this is easy.
		memcpy(t_new_self, src, sizeof(OXTBitmapEffects));
	}
	else
		t_new_self = NULL;

	// Get rid of any effects object that we are currently attached to.
	OXTBitmapEffectsFinalize(self);

	// Now assign our new self.
	self = t_new_self;

	return true;
}

static void OXTBitmapEffectColorToOXTColor(uint32_t, OXTColor &) ATTRIBUTE_UNUSED;
static void OXTBitmapEffectColorFromOXTColor(OXTColor &, uint32_t &) ATTRIBUTE_UNUSED;

// MM-2013-12-10: [[ Bug  11568 ]] Store colors as BGRA instead of native since never directly rasterized.
static void OXTBitmapEffectColorToOXTColor(uint32_t p_color, OXTColor &r_color)
{
	OXTColorSetPixel(r_color, p_color, kOXTGPixelFormatBGRA);
}

// MM-2013-12-10: [[ Bug  11568 ]] Store colors as BGRA instead of native since never directly rasterized.
static void OXTBitmapEffectColorFromOXTColor(OXTColor &p_color, uint32_t &r_color)
{
	r_color = OXTColorGetPixel(p_color, kOXTGPixelFormatBGRA);
}

// Set the given effect to default values for its type.
static void OXTBitmapEffectDefault(OXTBitmapEffect *p_effect, OXTBitmapEffectType p_type)
{
	// Default color is 75% black
	p_effect -> layer . color = OXTGPixelPackNative(0, 0, 0, 0xbf);

	// Default blend mode is normal
	p_effect -> layer . blend_mode = kOXTBitmapEffectBlendModeNormal;

	if (((1 << p_type) & kOXTBitmapEffectTypeAllBlurBits) != 0)
	{
		// Default filter is 3-pass box filter
		p_effect -> blur . filter = kOXTBitmapEffectFilterThreePassBox;

		// Default size is 5
		p_effect -> blur . size = 5;

		// Default spread is 0% as we want consistency of look between the
		// filters, and box filter doesn't do spread yet.
		p_effect -> blur . spread = 0x00;

		if (((1 << p_type) & kOXTBitmapEffectTypeAllShadowBits) != 0)
		{
			// Default angle is 60
			p_effect -> shadow . angle = 60;

			// Default distance is 5
			p_effect -> shadow . distance = 5;

			// Default knockout is true
			p_effect -> shadow . knockout = true;
		}
		else if (((1 << p_type) & kOXTBitmapEffectTypeAllGlowBits) != 0)
		{
			// Default range is 255
			p_effect -> glow . range = 255;

			// Default source is edge
			p_effect -> glow . source = kOXTBitmapEffectSourceEdge;
		}
	}
}

uint32_t OXTBitmapEffectsWeigh(OXTBitmapEffectsRef self)
{
	uint32_t t_size;
	t_size = sizeof(uint32_t);

	// Weigh the drop shadow
	if ((self -> mask & kOXTBitmapEffectTypeDropShadowBit) != 0)
		t_size += kOXTShadowEffectPickleSize;

	// Weigh the outer glow
	if ((self -> mask & kOXTBitmapEffectTypeOuterGlowBit) != 0)
		t_size += kOXTGlowEffectPickleSize;

	// Weigh the inner shadow
	if ((self -> mask & kOXTBitmapEffectTypeInnerShadowBit) != 0)
		t_size += kOXTShadowEffectPickleSize;

	// Weigh the inner glow
	if ((self -> mask & kOXTBitmapEffectTypeInnerGlowBit) != 0)
		t_size += kOXTGlowEffectPickleSize;

	// Weigh the color overlay
	if ((self -> mask & kOXTBitmapEffectTypeColorOverlayBit) != 0)
		t_size += kOXTLayerEffectPickleSize;

	// Return the weight
	return t_size;
}

static IO_stat OXTLayerEffectPickle(OXTLayerEffect *self, OXTObjectOutputStream& p_stream)
{
	IO_stat t_stat;
    // MM-2013-12-10: [[ Bug  11568 ]] Colors are now BGRA so no longer need to convert to standard form.
	t_stat = p_stream . WriteU32(self -> color);
	if (t_stat == IO_NORMAL)
		t_stat = p_stream . WriteU8(self -> blend_mode << 4);
	return t_stat;
}

static IO_stat OXTShadowEffectPickle(OXTShadowEffect *self, OXTObjectOutputStream& p_stream)
{
	IO_stat t_stat;
    // MM-2013-12-10: [[ Bug  11568 ]] Colors are now BGRA so no longer need to convert to standard form.
    t_stat = p_stream . WriteU32(self -> color);
	if (t_stat == IO_NORMAL)
		t_stat = p_stream . WriteU32((self -> blend_mode << 28) | (self -> filter << 25) | (self -> size << 17) | (self -> spread << 9) | (self -> angle << 0));
	if (t_stat == IO_NORMAL)
		t_stat = p_stream . WriteU16((self -> distance << 1) | (self -> knockout << 0));
	return t_stat;
}

static IO_stat OXTGlowEffectPickle(OXTGlowEffect *self, OXTObjectOutputStream& p_stream)
{
	IO_stat t_stat;
    // MM-2013-12-10: [[ Bug  11568 ]] Colors are now BGRA so no longer need to convert to standard form.
    t_stat = p_stream . WriteU32(self -> color);
	if (t_stat == IO_NORMAL)
		t_stat = p_stream . WriteU32((self -> blend_mode << 28) | (self -> filter << 25) | (self -> size << 17) | (self -> spread << 9) | (self -> range << 1) | (self -> source << 0));
	return t_stat;
}

IO_stat OXTBitmapEffectsPickle(OXTBitmapEffectsRef self, OXTObjectOutputStream& p_stream)
{
	IO_stat t_stat;
	t_stat = IO_NORMAL;

	// Write out the size
	if (t_stat == IO_NORMAL)
		t_stat = p_stream . WriteU16(OXTBitmapEffectsWeigh(self));

	// Write out the mask
	if (t_stat == IO_NORMAL)
		t_stat = p_stream . WriteU16(self -> mask);

	// Weigh the drop shadow
	if (t_stat == IO_NORMAL && (self -> mask & kOXTBitmapEffectTypeDropShadowBit) != 0)
		t_stat = OXTShadowEffectPickle(&self -> effects[kOXTBitmapEffectTypeDropShadow] . shadow, p_stream);

	// Weigh the outer glow
	if (t_stat == IO_NORMAL && (self -> mask & kOXTBitmapEffectTypeOuterGlowBit) != 0)
		t_stat = OXTGlowEffectPickle(&self -> effects[kOXTBitmapEffectTypeOuterGlow] . glow, p_stream);

	// Weigh the inner shadow
	if (t_stat == IO_NORMAL && (self -> mask & kOXTBitmapEffectTypeInnerShadowBit) != 0)
		t_stat = OXTShadowEffectPickle(&self -> effects[kOXTBitmapEffectTypeInnerShadow] . shadow, p_stream);

	// Weigh the inner glow
	if (t_stat == IO_NORMAL && (self -> mask & kOXTBitmapEffectTypeInnerGlowBit) != 0)
		t_stat = OXTGlowEffectPickle(&self -> effects[kOXTBitmapEffectTypeInnerGlow] . glow, p_stream);

	// Weigh the color overlay
	if (t_stat == IO_NORMAL && (self -> mask & kOXTBitmapEffectTypeColorOverlayBit) != 0)
		t_stat = OXTLayerEffectPickle(&self -> effects[kOXTBitmapEffectTypeColorOverlay] . layer, p_stream);

	return t_stat;
}

static IO_stat OXTLayerEffectUnpickle(OXTLayerEffect *self, OXTObjectInputStream& p_stream)
{
	IO_stat t_stat;
	uint32_t t_color;
	t_stat = p_stream . ReadU32(t_color);
    // MM-2013-12-10: [[ Bug  11568 ]] Colors are now BGRA so no longer need to convert from standard form.
	self -> color = t_color;
	
	uint8_t t_flags;
	if (t_stat == IO_NORMAL)
		t_stat = p_stream . ReadU8(t_flags);

	if (t_stat == IO_NORMAL)
	{
		self -> blend_mode = (OXTBitmapEffectBlendMode)(t_flags >> 4);
	}

	return t_stat;
}

static IO_stat OXTShadowEffectUnpickle(OXTShadowEffect *self, OXTObjectInputStream& p_stream)
{
	IO_stat t_stat;
	uint32_t t_color;
	t_stat = p_stream . ReadU32(t_color);
    // MM-2013-12-10: [[ Bug  11568 ]] Colors are now BGRA so no longer need to convert from standard form.
    self -> color = t_color;
	
	uint32_t t_data_a;
	if (t_stat == IO_NORMAL)
		t_stat = p_stream . ReadU32(t_data_a);

	uint16_t t_data_b;
	if (t_stat == IO_NORMAL)
		t_stat = p_stream . ReadU16(t_data_b);

	if (t_stat == IO_NORMAL)
	{
		self -> blend_mode = (OXTBitmapEffectBlendMode)((t_data_a >> 28) & 0x0f);
		self -> filter = (OXTBitmapEffectFilter)((t_data_a >> 25) & 0x07);
		self -> size = (t_data_a >> 17) & 0xff;
		self -> spread = (t_data_a >> 9) & 0xff;
		self -> angle = (t_data_a >> 0) & 0x01ff;
		self -> distance = (t_data_b >> 1) & 0x7fff;
		self -> knockout = (t_data_b & 0x01);
	}

	return t_stat;
}

static IO_stat OXTGlowEffectUnpickle(OXTGlowEffect *self, OXTObjectInputStream& p_stream)
{
	IO_stat t_stat;
	uint32_t t_color;
	t_stat = p_stream . ReadU32(t_color);
    // MM-2013-12-10: [[ Bug  11568 ]] Colors are now BGRA so no longer need to convert from standard form.
    self -> color = t_color;
	
	uint32_t t_data;
	if (t_stat == IO_NORMAL)
		t_stat = p_stream . ReadU32(t_data);

	if (t_stat == IO_NORMAL)
	{
		self -> blend_mode = (OXTBitmapEffectBlendMode)((t_data >> 28) & 0x0f);
		self -> filter = (OXTBitmapEffectFilter)((t_data >> 25) & 0x07);
		self -> size = (t_data >> 17) & 0xff;
		self -> spread = (t_data >> 9) & 0xff;
		self -> range = (t_data >> 1) & 0xff;
		self -> source = (OXTBitmapEffectSource)((t_data >> 0) & 0x01);
	}

	return t_stat;
}

IO_stat OXTBitmapEffectsUnpickle(OXTBitmapEffectsRef& self, OXTObjectInputStream& p_stream)
{
	// Create a new instance
	OXTBitmapEffects *t_new_self;
	t_new_self = new (nothrow) OXTBitmapEffects;
	if (t_new_self == NULL)
		return IO_ERROR;

	t_new_self -> mask = 0;

	// Now read in the contents
	IO_stat t_stat;
	t_stat = IO_NORMAL;

	// Read the size
	uint16_t t_size;
	if (t_stat == IO_NORMAL)
		t_stat = p_stream . ReadU16(t_size);

	if (t_stat == IO_NORMAL)
	{
		uint16_t t_mask;
		t_stat = p_stream . ReadU16(t_mask);
		if (t_stat == IO_NORMAL)
			t_new_self -> mask = t_mask;
	}

	// Keep track of how much is left.
	if (t_stat == IO_NORMAL)
		t_size -= 4;

	// Extract the drop shadow
	if ((t_stat == IO_NORMAL && t_new_self -> mask & kOXTBitmapEffectTypeDropShadowBit) != 0)
	{
		t_size -= kOXTShadowEffectPickleSize;
		t_stat = OXTShadowEffectUnpickle(&t_new_self -> effects[kOXTBitmapEffectTypeDropShadow] . shadow, p_stream);
	}

	// Extract the outer glow
	if (t_stat == IO_NORMAL && (t_new_self -> mask & kOXTBitmapEffectTypeOuterGlowBit) != 0)
	{
		t_size -= kOXTGlowEffectPickleSize;
		t_stat = OXTGlowEffectUnpickle(&t_new_self -> effects[kOXTBitmapEffectTypeOuterGlow] . glow, p_stream);
	}

	// Extract the inner shadow
	if (t_stat == IO_NORMAL && (t_new_self -> mask & kOXTBitmapEffectTypeInnerShadowBit) != 0)
	{
		t_size -= kOXTShadowEffectPickleSize;
		t_stat = OXTShadowEffectUnpickle(&t_new_self -> effects[kOXTBitmapEffectTypeInnerShadow] . shadow, p_stream);
	}

	// Extract the inner glow
	if (t_stat == IO_NORMAL && (t_new_self -> mask & kOXTBitmapEffectTypeInnerGlowBit) != 0)
	{
		t_size -= kOXTGlowEffectPickleSize;
		t_stat = OXTGlowEffectUnpickle(&t_new_self -> effects[kOXTBitmapEffectTypeInnerGlow] . glow, p_stream);
	}

	// Extract the color overlay
	if (t_stat == IO_NORMAL && (t_new_self -> mask & kOXTBitmapEffectTypeColorOverlayBit) != 0)
	{
		t_size -= kOXTLayerEffectPickleSize;
		t_stat = OXTLayerEffectUnpickle(&t_new_self -> effects[kOXTBitmapEffectTypeColorOverlay] . layer, p_stream);
	}

	if (t_stat == IO_NORMAL && t_size > 0)
		t_stat = p_stream . Read(NULL, t_size);

	// Assign the effects to the output pointer
	if (t_stat == IO_NORMAL)
		OXTMust(OXTBitmapEffectsAssign(self, t_new_self));

	// And finalize the temporary copy.
	OXTBitmapEffectsFinalize(t_new_self);

	return t_stat;
}

////////////////////////////////////////////////////////////////////////////////

// Compute the region of the source required to render the shape into clipped
// with the given glow effect.
static OXTRectangle OXTGlowEffectComputeClip(OXTGlowEffect *self, const OXTRectangle& p_shape, const OXTRectangle& p_clip)
{
	return OXTU_reduce_rect(OXTU_intersect_rect(p_shape, p_clip), -(signed)self -> size);
}

// Compute the region of the source required to render the shape into clip with
// the given shadow effect,
static OXTRectangle OXTShadowEffectComputeClip(OXTShadowEffect *self, const OXTRectangle& p_shape, const OXTRectangle& p_clip)
{
	// Compute the displacement of the shadow from the shape
	int32_t t_delta_x, t_delta_y;
	t_delta_x = (int32_t)floor(0.5 + self -> distance * cos(self -> angle * M_PI / 180.0));
	t_delta_y = (int32_t)floor(0.5 + self -> distance * sin(self -> angle * M_PI / 180.0));

	// Now inversely displace the clip and intersect with the shape to get the
	// unblurred region of the shape we need to render the shadow. The expand.
	return OXTU_reduce_rect(OXTU_intersect_rect(p_shape, OXTU_offset_rect(p_clip, -t_delta_x, -t_delta_y)), -(signed)self -> size);
}

void OXTBitmapEffectsComputeClip(OXTBitmapEffectsRef self, const OXTRectangle& p_shape, const OXTRectangle& p_clip, OXTRectangle& r_layer_clip)
{
	OXTRectangle t_layer_clip;
	t_layer_clip = OXTU_intersect_rect(p_clip, p_shape);

	// Drop shadows require pixels from a displaced region
	if ((self -> mask & kOXTBitmapEffectTypeDropShadowBit) != 0)
		t_layer_clip = OXTU_union_rect(t_layer_clip, OXTShadowEffectComputeClip(&self -> effects[kOXTBitmapEffectTypeDropShadow] . shadow, p_shape, p_clip));

	// Inner shadows require pixels from a displaced region
	if ((self -> mask & kOXTBitmapEffectTypeInnerShadowBit) != 0)
		t_layer_clip = OXTU_union_rect(t_layer_clip, OXTShadowEffectComputeClip(&self -> effects[kOXTBitmapEffectTypeInnerShadow] . shadow, p_shape, p_clip));

	// Outer glows require extra pixels for the blur
	if ((self -> mask & kOXTBitmapEffectTypeOuterGlowBit) != 0)
		t_layer_clip = OXTU_union_rect(t_layer_clip, OXTGlowEffectComputeClip(&self -> effects[kOXTBitmapEffectTypeOuterGlow] . glow, p_shape, p_clip));

	// Inner glows require extra pixels for the blur
	if ((self -> mask & kOXTBitmapEffectTypeInnerGlowBit) != 0)
		t_layer_clip = OXTU_union_rect(t_layer_clip, OXTGlowEffectComputeClip(&self -> effects[kOXTBitmapEffectTypeInnerGlow] . glow, p_shape, p_clip));

	r_layer_clip = OXTU_intersect_rect(p_shape, t_layer_clip);
}

static OXTRectangle OXTOuterGlowEffectComputeBounds(OXTGlowEffect *self, const OXTRectangle& p_shape)
{
	return OXTU_reduce_rect(p_shape, -(signed)self -> size);
}

static OXTRectangle OXTDropShadowEffectComputeBounds(OXTShadowEffect *self, const OXTRectangle& p_shape)
{
	// Compute the displacement of the shadow from the shape
	int32_t t_delta_x, t_delta_y;
	t_delta_x = (int32_t)floor(0.5 + self -> distance * cos(self -> angle * M_PI / 180.0));
	t_delta_y = (int32_t)floor(0.5 + self -> distance * sin(self -> angle * M_PI / 180.0));
	return OXTU_reduce_rect(OXTU_offset_rect(p_shape, t_delta_x, t_delta_y), -(signed)self -> size);
}

void OXTBitmapEffectsComputeBounds(OXTBitmapEffectsRef self, const OXTRectangle& p_shape, OXTRectangle& r_bounds)
{
	// The bounds are at least as big as the shape.
	OXTRectangle t_bounds;
	t_bounds = p_shape;

	// Only drop shadows and outer glows have an effect on the exterior bounds.

	if ((self -> mask & kOXTBitmapEffectTypeDropShadowBit) != 0)
		t_bounds = OXTU_union_rect(t_bounds, OXTDropShadowEffectComputeBounds(&self -> effects[kOXTBitmapEffectTypeDropShadow] . shadow, p_shape));

	if ((self -> mask & kOXTBitmapEffectTypeOuterGlowBit) != 0)
		t_bounds = OXTU_union_rect(t_bounds, OXTOuterGlowEffectComputeBounds(&self -> effects[kOXTBitmapEffectTypeOuterGlow] . glow, p_shape));

	r_bounds = t_bounds;
}

////////////////////////////////////////////////////////////////////////////////

// (exec-interface-types.h)
static OXTExecEnumTypeElementInfo _kOXTInterfaceBitmapEffectBlendModeElementInfo[] =
{
	{ "normal", kOXTBitmapEffectBlendModeNormal, false },
	{ "multiply", kOXTBitmapEffectBlendModeMultiply, false },
	{ "colordodge", kOXTBitmapEffectBlendModeColorDodge, false },
};

static OXTExecEnumTypeInfo _kOXTInterfaceBitmapEffectBlendModeTypeInfo =
{
	"Interface.BitmapEffectBlendMode",
	sizeof(_kOXTInterfaceBitmapEffectBlendModeElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
	_kOXTInterfaceBitmapEffectBlendModeElementInfo
};

////////////////////////////////////////////////////////////////////////////////

static OXTExecEnumTypeElementInfo _kOXTInterfaceBitmapEffectFilterElementInfo[] =
{
	{ "gaussian", kOXTBitmapEffectFilterFastGaussian, false },
	{ "box1pass", kOXTBitmapEffectFilterOnePassBox, false },
	{ "box2pass", kOXTBitmapEffectFilterTwoPassBox, false },
	{ "box3pass", kOXTBitmapEffectFilterThreePassBox, false },
};

static OXTExecEnumTypeInfo _kOXTInterfaceBitmapEffectFilterTypeInfo =
{
	"Interface.BitmapEffectFilter",
	sizeof(_kOXTInterfaceBitmapEffectFilterElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
	_kOXTInterfaceBitmapEffectFilterElementInfo
};

////////////////////////////////////////////////////////////////////////////////

static OXTExecEnumTypeElementInfo _kOXTInterfaceBitmapEffectSourceElementInfo[] =
{
	{ "edge", kOXTBitmapEffectSourceEdge, false },
	{ "center", kOXTBitmapEffectSourceCenter, false },
};

static OXTExecEnumTypeInfo _kOXTInterfaceBitmapEffectSourceTypeInfo =
{
	"Interface.BitmapEffectSource",
	sizeof(_kOXTInterfaceBitmapEffectSourceElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
	_kOXTInterfaceBitmapEffectSourceElementInfo
};

////////////////////////////////////////////////////////////////////////////////

OXTExecEnumTypeInfo *kOXTInterfaceBitmapEffectBlendModeTypeInfo = &_kOXTInterfaceBitmapEffectBlendModeTypeInfo;
OXTExecEnumTypeInfo *kOXTInterfaceBitmapEffectFilterTypeInfo = &_kOXTInterfaceBitmapEffectFilterTypeInfo;
OXTExecEnumTypeInfo *kOXTInterfaceBitmapEffectSourceTypeInfo = &_kOXTInterfaceBitmapEffectSourceTypeInfo;

////////////////////////////////////////////////////////////////////////////////

static void OXTBitmapEffectFetchProperty(OXTExecContext& ctxt, OXTBitmapEffect *effect, OXTBitmapEffectProperty p_prop, OXTExecValue& r_value)
{
    if (effect == nil)
    {
        r_value . stringref_value = OXTValueRetain(kOXTEmptyString);
        r_value . type = kOXTExecValueTypeStringRef;
        return;
    }
    switch(p_prop)
    {
        case kOXTBitmapEffectPropertyColor:
            OXTBitmapEffectColorToOXTColor(effect->layer.color, r_value . color_value);
            r_value . type = kOXTExecValueTypeColor;
            break;
            
        case kOXTBitmapEffectPropertyBlendMode:
            OXTExecFormatEnum(ctxt, kOXTInterfaceBitmapEffectBlendModeTypeInfo, (intenum_t)effect->layer.blend_mode, r_value);
            break;
            
        case kOXTBitmapEffectPropertyFilter:
            OXTExecFormatEnum(ctxt, kOXTInterfaceBitmapEffectFilterTypeInfo, (intenum_t)effect->blur.filter, r_value);
            break;
            
        case kOXTBitmapEffectPropertySource:
            OXTExecFormatEnum(ctxt, kOXTInterfaceBitmapEffectSourceTypeInfo, (intenum_t)effect -> glow . source, r_value);
            break;
            
        case kOXTBitmapEffectPropertyOpacity:
            // MM-2013-12-10: [[ Bug  11568 ]] Store colors as BGRA instead of native since never directly rasterized.
            r_value . uint_value = OXTGPixelGetAlpha(kOXTGPixelFormatBGRA, effect -> layer . color);
            r_value . type = kOXTExecValueTypeUInt;
            break;
            
        case kOXTBitmapEffectPropertySize:
            r_value . uint_value = effect -> blur . size;
            r_value . type = kOXTExecValueTypeUInt;
            break;
            
        case kOXTBitmapEffectPropertySpread:
            r_value . uint_value = effect -> blur . spread;
            r_value . type = kOXTExecValueTypeUInt;
            break;
            
        case kOXTBitmapEffectPropertyDistance:
            r_value . uint_value = effect -> shadow . distance;
            r_value . type = kOXTExecValueTypeUInt;
            break;
            
        case kOXTBitmapEffectPropertyAngle:
            r_value . uint_value = effect -> shadow . angle;
            r_value . type = kOXTExecValueTypeUInt;
            break;
            
        case kOXTBitmapEffectPropertyRange:
            r_value . uint_value = effect -> glow . range;
            r_value . type = kOXTExecValueTypeUInt;
            break;
            
        case kOXTBitmapEffectPropertyKnockOut:
            r_value . bool_value = effect -> shadow . knockout;
            r_value . type = kOXTExecValueTypeBool;
            break;
            
        default:
            break;
    }
}

bool OXTBitmapEffectsGetProperty(OXTExecContext& ctxt, OXTBitmapEffectsRef& self, OXTNameRef p_index, Properties which, OXTExecValue& r_value)
{
    // First map the property type
	OXTBitmapEffectType t_type;
	t_type = (OXTBitmapEffectType)(which - P_BITMAP_EFFECT_DROP_SHADOW);
    
    // If 'p_index' is the empty name, this is a whole array op.
    bool t_is_array;
    t_is_array = OXTNameIsEmpty(p_index);
    
	// Now fetch the bitmap effect we are processing - note that if this is
	// NULL it means it isn't set. In this case we still carry on since we
	// need to report a invalid key error (if applicable).
	OXTBitmapEffect *t_effect;
	if (self != nil && (self  -> mask & (1 << t_type)) != 0)
		t_effect = &self -> effects[t_type];
	else
		t_effect = nil;

    if (t_is_array)
    {
        if (t_effect == nil)
        {
            r_value . stringref_value = OXTValueRetain(kOXTEmptyString);
            r_value . type = kOXTExecValueTypeStringRef;
            return true;
        }
        
        // Otherwise we have an array get, so first create a new value
        OXTAutoArrayRef v;
        if (OXTArrayCreateMutable(&v))
        {
            // Now loop through all the properties, getting the ones applicable to this type.
            for(uint32_t i = 0; i < ELEMENTS(s_bitmap_effect_properties); i++)
            {
                if ((s_bitmap_effect_properties[i] . mask & (1 << t_type)) != 0)
                {
                    OXTExecValue t_value;
                    OXTAutoValueRef t_valueref;
                    // Fetch the property, then store it into the array.
                    OXTBitmapEffectFetchProperty(ctxt, t_effect, s_bitmap_effect_properties[i] . value, t_value);
                    OXTExecTypeConvertAndReleaseAlways(ctxt, t_value . type, &t_value , kOXTExecValueTypeValueRef, &(&t_valueref));
                    OXTMust(OXTArrayStoreValue(*v, false, OXTNAME(s_bitmap_effect_properties[i] . token), *t_valueref));
                }
            }
            r_value . arrayref_value = OXTValueRetain(*v);
            r_value . type = kOXTExecValueTypeArrayRef;
            return true;
        }
    }
    else
    {
        OXTBitmapEffectProperty t_prop;
        if (OXTBitmapEffectLookupProperty(t_type, p_index,
                                         t_prop) != ES_NORMAL)
            return false;
        OXTBitmapEffectFetchProperty(ctxt, t_effect, t_prop, r_value);
        return true;
    }

    return false;
}

static void OXTBitmapEffectsSetColorProperty(OXTBitmapEffect& x_effect, OXTBitmapEffectProperty p_prop, OXTColor p_color, bool& x_dirty)
{
    switch (p_prop)
    {
        case kOXTBitmapEffectPropertyColor:
        {
            // MM-2013-12-10: [[ Bug  11568 ]] Store colors as BGRA instead of native since never directly rasterized.
			uint4 t_new_color;
			t_new_color = OXTGPixelPack(kOXTGPixelFormatBGRA, p_color.red >> 8, p_color.green >> 8, p_color.blue >> 8, OXTGPixelGetAlpha(kOXTGPixelFormatBGRA, x_effect . layer . color));
            
            if (t_new_color != x_effect . layer . color)
            {
                x_effect . layer . color = t_new_color;
                x_dirty = true;
            }
        }
            break;
            
        default:
            break;
    }
}

static void OXTBitmapEffectsSetEnumProperty(OXTExecContext& ctxt, OXTBitmapEffect& x_effect, OXTBitmapEffectProperty p_prop, OXTExecValue p_value, bool& x_dirty)
{
    intenum_t t_value;
    switch (p_prop)
    {
        case kOXTBitmapEffectPropertyBlendMode:
        {
            OXTExecParseEnum(ctxt, kOXTInterfaceBitmapEffectBlendModeTypeInfo, p_value, t_value);
            if (!ctxt . HasError())
            {
                OXTBitmapEffectBlendMode t_new_mode;
                t_new_mode = (OXTBitmapEffectBlendMode)t_value;
                if (t_new_mode != x_effect . layer . blend_mode)
                {
                    x_effect . layer . blend_mode = t_new_mode;
                    x_dirty = true;
                }
            }
        }
            break;
            
        case kOXTBitmapEffectPropertyFilter:
        {
            OXTExecParseEnum(ctxt, kOXTInterfaceBitmapEffectFilterTypeInfo, p_value, t_value);
            if (!ctxt . HasError())
            {
                OXTBitmapEffectFilter t_new_filter;
                t_new_filter = (OXTBitmapEffectFilter)t_value;
                if (t_new_filter != x_effect . blur . filter)
                {
                    x_effect . blur . filter = t_new_filter;
                    x_dirty = true;
                }
            }
        }
            break;
            
        case kOXTBitmapEffectPropertySource:
        {
            OXTExecParseEnum(ctxt, kOXTInterfaceBitmapEffectSourceTypeInfo, p_value, t_value);
            if (!ctxt . HasError())
            {
                OXTBitmapEffectSource t_new_source;
                t_new_source = (OXTBitmapEffectSource)t_value;
                if (t_new_source != x_effect . glow . source)
                {
                    x_effect . glow . source = t_new_source;
                    x_dirty = true;
                }
            }
        }
            break;
            
        default:
            break;
    }
}

static void OXTBitmapEffectsSetUIntProperty(OXTBitmapEffect& x_effect, OXTBitmapEffectProperty p_prop, uinteger_t p_uint, bool& x_dirty)
{
    switch (p_prop)
    {
        case kOXTBitmapEffectPropertyOpacity:
        {
            p_uint = OXTU_min(p_uint, (uint4)255);
            // MM-2013-12-10: [[ Bug  11568 ]] Store colors as BGRA instead of native since never directly rasterized.
            if (p_uint != OXTGPixelGetAlpha(kOXTGPixelFormatBGRA, x_effect . layer . color))
            {
                uint8_t r, g, b, a;
                OXTGPixelUnpack(kOXTGPixelFormatBGRA, x_effect . layer . color, r, g, b, a);
                
                x_effect . layer . color = OXTGPixelPack(kOXTGPixelFormatBGRA, r, g, b, p_uint);
                x_dirty = true;
            }
        }
            break;
            
        case kOXTBitmapEffectPropertySize:
        {
            p_uint = OXTU_min(p_uint, (uint4)255);
            if (p_uint != x_effect . blur . size)
            {
                x_effect . blur . size = p_uint;
                x_dirty = true;
            }
        }
            break;
            
        case kOXTBitmapEffectPropertySpread:
        {
            p_uint = OXTU_min(p_uint, (uint4)255);
            if (p_uint != x_effect . blur . spread)
            {
                x_effect . blur . spread = p_uint;
                x_dirty = true;
            }
        }
            break;
            
        case kOXTBitmapEffectPropertyDistance:
        {
            p_uint = OXTU_min(p_uint, (uint4)32767);
            if (p_uint != x_effect . shadow . distance)
            {
                x_effect . shadow . distance = p_uint;
                x_dirty = true;
            }
        }
            break;
            
        case kOXTBitmapEffectPropertyAngle:
        {
            p_uint %= 360;
            if (p_uint != x_effect . shadow . angle)
            {
                x_effect . shadow . angle = p_uint;
                x_dirty = true;
            }
        }
            break;
            
        // AL-2014-11-25: [[ Bug 14092 ]] Can't set glow range property
        case kOXTBitmapEffectPropertyRange:
        {
            p_uint = OXTU_min(p_uint, (uint4)255);
            if (p_uint != x_effect . glow . range)
            {
                x_effect . glow . range = p_uint;
                x_dirty = true;
            }
        }
            break;
		default:
			{ OXTUnreachable(); return; }
			break;
    }
}

static void OXTBitmapEffectsSetBooleanProperty(OXTBitmapEffect& x_effect, OXTBitmapEffectProperty p_prop, bool p_setting, bool& x_dirty)
{
    switch (p_prop)
    {
        // AL-2014-11-25: [[ Bug 14092 ]] Can't set shadow knockout property
        case kOXTBitmapEffectPropertyKnockOut:
        {
            if (p_setting != x_effect . shadow . knockout)
            {
                x_effect . shadow . knockout = p_setting;
                x_dirty = true;
            }
        }
            break;
            
        default:
            break;
    }
}

static void OXTBitmapEffectStoreProperty(OXTExecContext& ctxt, OXTBitmapEffect& x_effect, OXTBitmapEffectProperty p_prop, OXTExecValue p_value, bool& r_dirty)
{
    // OXT-Beyond: an effect keeps the color, the number or the knockout it has
    //   when the value is none (the script gets the error), as it keeps its
    //   blend mode, filter and source, and as those, the ones that come after
    //   it in an array. It got what happened to be in memory: 1 or 255 for a
    //   number, by the platform, and any color.
    switch (p_prop)
    {
        case kOXTBitmapEffectPropertyColor:
        {
            OXTColor t_color;
            OXTExecTypeConvertAndReleaseAlways(ctxt, p_value . type, &p_value , kOXTExecValueTypeColor, &t_color);
            if (!ctxt . HasError())
                OXTBitmapEffectsSetColorProperty(x_effect, p_prop, t_color, r_dirty);
        }
            break;
        case kOXTBitmapEffectPropertyBlendMode:
        case kOXTBitmapEffectPropertyFilter:
        case kOXTBitmapEffectPropertySource:
            OXTBitmapEffectsSetEnumProperty(ctxt, x_effect, p_prop, p_value, r_dirty);
            break;
        case kOXTBitmapEffectPropertyOpacity:
        case kOXTBitmapEffectPropertySize:
        case kOXTBitmapEffectPropertySpread:
        case kOXTBitmapEffectPropertyDistance:
        case kOXTBitmapEffectPropertyAngle:
        // AL-2014-11-25: [[ Bug 14092 ]] Can't set glow range property
        case kOXTBitmapEffectPropertyRange:
        {
            uinteger_t t_value;
            OXTExecTypeConvertAndReleaseAlways(ctxt, p_value . type, &p_value , kOXTExecValueTypeUInt, &t_value);
            if (!ctxt . HasError())
                OXTBitmapEffectsSetUIntProperty(x_effect, p_prop, t_value, r_dirty);
        }
            break;
        // AL-2014-11-25: [[ Bug 14092 ]] Can't set shadow knockout property
        case kOXTBitmapEffectPropertyKnockOut:
        {
            bool t_value;
            OXTExecTypeConvertAndReleaseAlways(ctxt, p_value . type, &p_value, kOXTExecValueTypeBool, &t_value);
            if (!ctxt . HasError())
                OXTBitmapEffectsSetBooleanProperty(x_effect, p_prop, t_value, r_dirty);
        }
            break;
        default:
            break;
    }
}

bool OXTBitmapEffectsSetProperty(OXTExecContext& ctxt, OXTBitmapEffectsRef& self, OXTNameRef p_index, Properties which, OXTExecValue p_value, bool& r_dirty)
{
    // First map the property type
	OXTBitmapEffectType t_type;
	t_type = (OXTBitmapEffectType)(which - P_BITMAP_EFFECT_DROP_SHADOW);
    
    // If 'p_index' is the empty name, this is a whole array op.
    bool t_is_array;
    t_is_array = OXTNameIsEmpty(p_index);

    // AL-2014-05-21: [[ Bug 12459 ]] Ensure setting bitmap effect array to anything
    //  that isn't an array does the same as setting it to 'empty'.
    // AL_2014-05-23: [[ Bug 12483 ]] Only do this if we are setting all the properties at once.
    if (t_is_array &&
        (p_value . type == kOXTExecValueTypeValueRef &&
        (OXTValueIsEmpty(p_value . valueref_value) ||
         (OXTValueGetTypeCode(p_value . valueref_value) != kOXTValueTypeCodeArray))))
    {
        if (self == nil || (self -> mask & (1 << t_type)) == 0)
        {
            r_dirty = false;
            return true;
        }

		// We are set, so just unset our bit in the mask
		self -> mask &= ~(1 << t_type);
        
		// If we are now empty, then clear.
		if (self -> mask == 0)
			OXTBitmapEffectsClear(self);
		
		// Mark the object as dirty
		r_dirty = true;
        
		return true;
    }
    
    OXTBitmapEffect effect;
    bool t_dirty;
    
    // Now fetch the bitmap effect we are processing - note that if this is
    // NULL it means it isn't set. In this case we still carry on since we
    // need to report a invalid key error (if applicable).
    if (self != nil && (self  -> mask & (1 << t_type)) != 0)
    {
        effect = self -> effects[t_type];
        t_dirty = false;
    }
    else
    {
        OXTBitmapEffectDefault(&effect, t_type);
        // If the effect doesn't yet exist, it means we will dirty the object
        // regardless.
        t_dirty = true;
    }
    
    if (t_is_array)
    {
        bool t_dirty_array;
        t_dirty_array = false;
        OXTAutoArrayRef t_array;
        OXTExecTypeConvertAndReleaseAlways(ctxt, p_value . type, &p_value , kOXTExecValueTypeArrayRef, &(&t_array));
        // Loop through all the properties in the table and apply the relevant
        // ones.
        for(uint32_t i = 0; i < ELEMENTS(s_bitmap_effect_properties); i++)
            if ((s_bitmap_effect_properties[i] . mask & (1 << t_type)) != 0)
            {
                OXTValueRef t_prop_value;
                
                // If we don't have the given element, then move to the next one
                if (!OXTArrayFetchValue(*t_array, false, OXTNAME(s_bitmap_effect_properties[i] . token), t_prop_value))
                    continue;
                
                // Otherwise, fetch the keys value and attempt to set the property
                OXTExecValue t_value;
                t_value . valueref_value = OXTValueRetain(t_prop_value);
                t_value . type = kOXTExecValueTypeValueRef;
                OXTBitmapEffectStoreProperty(ctxt, effect, s_bitmap_effect_properties[i] . value, t_value, t_dirty_array);
            }
        if (t_dirty_array)
            t_dirty = true;
        
    }
    else
    {
        OXTBitmapEffectProperty t_prop;
        if (OXTBitmapEffectLookupProperty(t_type, p_index,
                                         t_prop) != ES_NORMAL)
            return false;

        OXTBitmapEffectStoreProperty(ctxt, effect, t_prop, p_value, t_dirty);
    }

    if (t_dirty)
    {
        // If we are currently empty, then allocate a new object
        if (self == nil)
        {
            self = new (nothrow) OXTBitmapEffects;
            if (self == nil)
                return false;
            
            // Only need to initialize the mask.
            self -> mask = 0;
        }
        
        // Now copy in the updated effect.
        self -> mask |= (1 << t_type);
        self -> effects[t_type] = effect;
    }
    
    r_dirty = t_dirty;
    return true;
}

////////////////////////////////////////////////////////////////////////////////
