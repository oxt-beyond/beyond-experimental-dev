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

#ifndef __OXT_BITMAP_EFFECT__
#define __OXT_BITMAP_EFFECT__

struct OXTBitmapEffects;
struct OXTExecValue;
typedef OXTBitmapEffects *OXTBitmapEffectsRef;

void OXTBitmapEffectsInitialize(OXTBitmapEffectsRef& r_dst);
void OXTBitmapEffectsFinalize(OXTBitmapEffectsRef dst);

void OXTBitmapEffectsClear(OXTBitmapEffectsRef& x_dst);
bool OXTBitmapEffectsAssign(OXTBitmapEffectsRef& x_dst, OXTBitmapEffectsRef src);

// This method returns 'true' if the bitmap effects only affect the interior
// of the shape. (i.e. contain no drop-shadow or outerglow effects).
bool OXTBitmapEffectsIsInteriorOnly(OXTBitmapEffectsRef effects);

bool OXTBitmapEffectsGetProperty(OXTExecContext& ctxt, OXTBitmapEffectsRef& self, OXTNameRef p_index, Properties which, OXTExecValue& r_color);
bool OXTBitmapEffectsSetProperty(OXTExecContext& ctxt, OXTBitmapEffectsRef& self, OXTNameRef p_index, Properties which, OXTExecValue p_color, bool& r_dirty);

uint32_t OXTBitmapEffectsWeigh(OXTBitmapEffectsRef self);
IO_stat OXTBitmapEffectsPickle(OXTBitmapEffectsRef self, OXTObjectOutputStream& p_stream);
IO_stat OXTBitmapEffectsUnpickle(OXTBitmapEffectsRef& self, OXTObjectInputStream& p_stream);

// This method computes the required clipping region required in the source
// layer to correctly render the 'clip' in the destination assuming the shape
// being affects has rect 'shape'.
void OXTBitmapEffectsComputeClip(OXTBitmapEffectsRef self, const OXTRectangle& shape, const OXTRectangle& clip, OXTRectangle& r_layer_clip);

// This method computes the region covered by the given shape taking into
// account the effects.
void OXTBitmapEffectsComputeBounds(OXTBitmapEffectsRef self, const OXTRectangle& shape, OXTRectangle& r_bounds);

// This record contains details about a layer which the render method uses to
// do the drawing.
struct OXTBitmapEffectLayer
{
	OXTRectangle bounds;
	uint32_t stride;
	void *bits;
	bool has_alpha;
};

// This method renders the source layer to the destination with the specified
// bitmap effects.
void OXTBitmapEffectsRender(OXTBitmapEffectsRef self, const OXTRectangle& shape, OXTBitmapEffectLayer& dst, OXTBitmapEffectLayer& src);

////////////////////////////////////////////////////////////////////////////////
// MM-2013-08-16: [[ RefactorGraphics ]] Refactored effect types from bitmapeffect.cpp. Used by graphicscontext.

// The list of all possible bitmap effect types.
enum OXTBitmapEffectType
{
	kOXTBitmapEffectTypeDropShadow,
	kOXTBitmapEffectTypeInnerShadow,
	kOXTBitmapEffectTypeOuterGlow,
	kOXTBitmapEffectTypeInnerGlow,
	kOXTBitmapEffectTypeColorOverlay,
	// kOXTBitmapEffectTypeBevelAndEmboss, // NOT YET SUPPORTED
	// kOXTBitmapEffectTypeGradientOverlay, // NOT YET SUPPORTED
	// kOXTBitmapEffectTypePatternOverlay, // NOT YET SUPPORTED
	// kOXTBitmapEffectTypeStroke, // NOT YET SUPPORTED
	kOXTBitmapEffectType_Count
};

// The list of all possible bitmap effect properties.
enum OXTBitmapEffectProperty
{
	kOXTBitmapEffectPropertyColor, // ALL
	kOXTBitmapEffectPropertyOpacity, // ALL
	kOXTBitmapEffectPropertyBlendMode, // ALL
	kOXTBitmapEffectPropertyFilter, // BLUR EFFECTS
	kOXTBitmapEffectPropertySize, // BLUR EFFECTS
	kOXTBitmapEffectPropertySpread, // BLUR EFFECTS
	kOXTBitmapEffectPropertyRange, // GLOW EFFECTS
	kOXTBitmapEffectPropertyKnockOut, // DROP SHADOW EFFECT
	kOXTBitmapEffectPropertyDistance, // SHADOW EFFECTS
	kOXTBitmapEffectPropertyAngle, // SHADOW EFFECTS
	kOXTBitmapEffectPropertySource, // INNER GLOW EFFECT
};

// The list of blend modes applicable to the bitmap effects.
enum OXTBitmapEffectBlendMode
{
	kOXTBitmapEffectBlendModeNormal,
	kOXTBitmapEffectBlendModeMultiply,
	kOXTBitmapEffectBlendModeScreen,
	kOXTBitmapEffectBlendModeOverlay,
	kOXTBitmapEffectBlendModeDarken,
	kOXTBitmapEffectBlendModeLighten,
	kOXTBitmapEffectBlendModeColorDodge,
	kOXTBitmapEffectBlendModeColorBurn,
	kOXTBitmapEffectBlendModeHardLight,
	kOXTBitmapEffectBlendModeSoftLight,
	kOXTBitmapEffectBlendModeDifference,
	kOXTBitmapEffectBlendModeExclusion,
	kOXTBitmapEffectBlendModeHue,
	kOXTBitmapEffectBlendModeSaturation,
	kOXTBitmapEffectBlendModeColor,
	kOXTBitmapEffectBlendModeLuminosity
};

enum OXTBitmapEffectSource
{
	kOXTBitmapEffectSourceEdge,
	kOXTBitmapEffectSourceCenter
};

enum
{
	kOXTBitmapEffectTypeDropShadowBit = 1 << kOXTBitmapEffectTypeDropShadow,
	kOXTBitmapEffectTypeInnerShadowBit = 1 << kOXTBitmapEffectTypeInnerShadow,
	kOXTBitmapEffectTypeOuterGlowBit = 1 << kOXTBitmapEffectTypeOuterGlow,
	kOXTBitmapEffectTypeInnerGlowBit = 1 << kOXTBitmapEffectTypeInnerGlow,
	kOXTBitmapEffectTypeColorOverlayBit = 1 << kOXTBitmapEffectTypeColorOverlay,
	
	kOXTBitmapEffectTypeAllShadowBits = kOXTBitmapEffectTypeDropShadowBit | kOXTBitmapEffectTypeInnerShadowBit,
	kOXTBitmapEffectTypeAllGlowBits = kOXTBitmapEffectTypeOuterGlowBit | kOXTBitmapEffectTypeInnerGlowBit,
	kOXTBitmapEffectTypeAllBlurBits = kOXTBitmapEffectTypeAllShadowBits | kOXTBitmapEffectTypeAllGlowBits,
	kOXTBitmapEffectTypeAllBits = (1 << (kOXTBitmapEffectType_Count + 1)) - 1
};

////////////////////////////////////////////////////////////////////////////////
// MM-2013-08-16: [[ RefactorGraphics ]] Refactored effect structs from bitmapeffect.cpp. Used by graphicscontext.

// Fields common to all effects
struct OXTLayerEffect
{
	uint4 color;
	unsigned blend_mode : 4;
	unsigned : 28;
};
#define kOXTLayerEffectPickleSize 5

// How the edge of a shadow or a glow is made soft. The numbers are kept in stack files
enum OXTBitmapEffectFilter
{
	// The faster (separated) 2*s*w*h algorithm.
	kOXTBitmapEffectFilterFastGaussian,

	// One pass box blur filter
	kOXTBitmapEffectFilterOnePassBox,

	// Two pass box blur filter
	kOXTBitmapEffectFilterTwoPassBox,

	// Three pass box blur filter
	kOXTBitmapEffectFilterThreePassBox
};

// Fields common to all blur-based effects (shadow and glow)
struct OXTBlurEffect
{
	uint4 color;
	unsigned blend_mode : 4;
	unsigned filter : 3;
	unsigned size : 8;
	unsigned spread : 8;
	unsigned : 8;
};
#define kOXTBlurEffectPickleSize 8

// Fields common to all shadow effects
struct OXTShadowEffect
{
	uint4 color;
	unsigned blend_mode : 4;
	unsigned filter : 3;
	unsigned size : 8; // blurs only
	unsigned spread : 8; // blurs only
	unsigned angle : 9; // shadows only
	unsigned distance : 15; // shadows only
	bool knockout: 1; // drop shadow only
	unsigned : 16;
};
#define kOXTShadowEffectPickleSize 10

// Fields common to all glow effects
struct OXTGlowEffect
{
	uint4 color;
	unsigned blend_mode : 4;
	unsigned filter : 3;
	unsigned size : 8; // blurs only
	unsigned spread : 8; // blurs only
	unsigned range : 8; // glows only
	unsigned source : 1; // innerGlow only
};
#define kOXTGlowEffectPickleSize 8

union OXTBitmapEffect
{
	OXTLayerEffect layer;
	OXTBlurEffect blur;
	OXTShadowEffect shadow;
	OXTGlowEffect glow;
};

// The opaque OXTBitmapEffects object that gets managed by the public API. For
// now we'll just make this a flat array, although it could be improved to be a
// bit-field compressed one (like the color arrays on objects).
struct OXTBitmapEffects
{
	// The mask determines which of the effects is present.
	uint32_t mask;
	
	// The effect fields.
	OXTBitmapEffect effects[kOXTBitmapEffectType_Count];
};

////////////////////////////////////////////////////////////////////////////////

#endif
