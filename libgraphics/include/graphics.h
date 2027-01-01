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

#ifndef __OXT_GRAPHICS__
#define __OXT_GRAPHICS__

#include "foundation.h"
#include "foundation-auto.h"

////////////////////////////////////////////////////////////////////////////////

typedef struct __OXTGContext *OXTGContextRef;
typedef struct __OXTGPath *OXTGPathRef;
typedef struct __OXTGImage *OXTGImageRef;
typedef struct __OXTGMask *OXTGMaskRef;

typedef struct __OXTGDashes *OXTGDashesRef;
typedef struct __OXTGRegion *OXTGRegionRef;

typedef class OXTGPaint *OXTGPaintRef;

////////////////////////////////////////////////////////////////////////////////

// Pixel format (32bit)

// OrderRGB flag - true if colors are ordered RGB rather than BGR
#define kOXTGPixelOrderRGB (1 << 0)
// AlphaPositionFirst flag - true if alpha channel is in first byte rather than last
#define kOXTGPixelAlphaPositionFirst (1 << 1)

// Recognised pixel formats
#define kOXTGPixelFormatBGRA (0)
#define kOXTGPixelFormatRGBA (kOXTGPixelOrderRGB)
#define kOXTGPixelFormatABGR (kOXTGPixelAlphaPositionFirst)
#define kOXTGPixelFormatARGB (kOXTGPixelAlphaPositionFirst | kOXTGPixelOrderRGB)

typedef uint32_t OXTGPixelFormat;

#if defined(ANDROID) || defined(_LINUX) || defined(__EMSCRIPTEN__) || defined(__MAC__)
#  define kOXTGPixelFormatNative kOXTGPixelFormatRGBA
#elif defined(WIN32)
#  define kOXTGPixelFormatNative kOXTGPixelFormatBGRA
#else
#  error "Unknown pixel format for this platform"
#endif

// IM-2013-11-01: [[ RefactorGraphics ]] Reverse component shift values on big-endian architectures
static inline uint32_t __OXTGPixelPackComponents(uint8_t p_1, uint8_t p_2, uint8_t p_3, uint8_t p_4)
{
#ifdef __LITTLE_ENDIAN__
	return p_1 | (uint32_t(p_2) << 8) | (uint32_t(p_3) << 16) | (uint32_t(p_4) << 24);
#else
	return (uint32_t(p_1) << 24) | (uint32_t(p_2) << 16) | (uint32_t(p_3) << 8) | uint32_t(p_4);
#endif
}

static inline uint32_t OXTGPixelPack(OXTGPixelFormat p_format, uint8_t p_red, uint8_t p_green, uint8_t p_blue, uint8_t p_alpha)
{
	switch (p_format)
	{
		case kOXTGPixelFormatRGBA:
			return __OXTGPixelPackComponents(p_red, p_green, p_blue, p_alpha);
			
		case kOXTGPixelFormatBGRA:
			return __OXTGPixelPackComponents(p_blue, p_green, p_red, p_alpha);
			
		case kOXTGPixelFormatABGR:
			return __OXTGPixelPackComponents(p_alpha, p_blue, p_green, p_red);
			
		case kOXTGPixelFormatARGB:
			return __OXTGPixelPackComponents(p_alpha, p_red, p_green, p_blue);
        default:
            OXTUnreachableReturn(0);
	}
}

static inline uint32_t OXTGPixelPackNative(uint8_t p_red, uint8_t p_green, uint8_t p_blue, uint8_t p_alpha)
{
	return OXTGPixelPack(kOXTGPixelFormatNative, p_red, p_green, p_blue, p_alpha);
}

// IM-2013-11-01: [[ RefactorGraphics ]] Reverse component shift values on big-endian architectures
static inline void __OXTGPixelUnpackComponents(uint32_t p_pixel, uint8_t &r_1, uint8_t &r_2, uint8_t &r_3, uint8_t &r_4)
{
#ifdef __LITTLE_ENDIAN__
	r_1 = (p_pixel >>  0) & 0xFF;
	r_2 = (p_pixel >>  8) & 0xFF;
	r_3 = (p_pixel >> 16) & 0xFF;
	r_4 = (p_pixel >> 24) & 0xFF;
#else
	r_1 = (p_pixel >> 24) & 0xFF;
	r_2 = (p_pixel >> 16) & 0xFF;
	r_3 = (p_pixel >>  8) & 0xFF;
	r_4 = (p_pixel >>  0) & 0xFF;
#endif
}

static inline void OXTGPixelUnpack(OXTGPixelFormat p_format, uint32_t p_pixel, uint8_t &r_red, uint8_t &r_green, uint8_t &r_blue, uint8_t &r_alpha)
{
	switch (p_format)
	{
		case kOXTGPixelFormatRGBA:
			__OXTGPixelUnpackComponents(p_pixel, r_red, r_green, r_blue, r_alpha);
			return;
			
		case kOXTGPixelFormatBGRA:
			__OXTGPixelUnpackComponents(p_pixel, r_blue, r_green, r_red, r_alpha);
			return;
			
		case kOXTGPixelFormatABGR:
			__OXTGPixelUnpackComponents(p_pixel, r_alpha, r_blue, r_green, r_red);
			return;
			
		case kOXTGPixelFormatARGB:
			__OXTGPixelUnpackComponents(p_pixel, r_alpha, r_red, r_green, r_blue);
			return;
	}
	r_red = r_green = r_blue = r_alpha = 0;
	OXTUnreachable();
}

static inline void OXTGPixelUnpackNative(uint32_t p_pixel, uint8_t &r_red, uint8_t &r_green, uint8_t &r_blue, uint8_t &r_alpha)
{
	return OXTGPixelUnpack(kOXTGPixelFormatNative, p_pixel, r_red, r_green, r_blue, r_alpha);
}

// IM-2013-11-01: [[ RefactorGraphics ]] Reverse component shift values on big-endian architectures
static inline uint8_t OXTGPixelGetAlpha(OXTGPixelFormat p_format, uint32_t p_pixel)
{
#ifdef __LITTLE_ENDIAN__
	if (p_format & kOXTGPixelAlphaPositionFirst)
		return p_pixel & 0xFF;
	else
		return p_pixel >> 24;
#else
	if ((p_format & kOXTGPixelAlphaPositionFirst) == 0)
		return p_pixel & 0xFF;
	else
		return p_pixel >> 24;
#endif
}

static inline uint32_t OXTGPixelSetAlpha(OXTGPixelFormat p_format, uint32_t p_pixel, uint8_t p_new_alpha)
{
#ifdef __LITTLE_ENDIAN__
	if (p_format & kOXTGPixelAlphaPositionFirst)
		return (p_pixel & 0xFFFFFF00) | p_new_alpha;
	else
		return (p_pixel & 0x00FFFFFF) | (uint32_t(p_new_alpha) << 24);
#else
	if ((p_format & kOXTGPixelAlphaPositionFirst) == 0)
		return (p_pixel & 0xFFFFFF00) | p_new_alpha;
	else
		return (p_pixel & 0x00FFFFFF) | (uint32_t(p_new_alpha) << 24);
#endif
}

// IM-2013-11-01: [[ RefactorGraphics ]] Reverse component shift values on big-endian architectures
static inline uint8_t OXTGPixelGetNativeAlpha(uint32_t p_pixel)
{
#ifdef __LITTLE_ENDIAN__
	#if kOXTGPixelFormatNative & kOXTGPixelAlphaPositionFirst
		return p_pixel & 0xFF;
	#else
		return p_pixel >> 24;
	#endif
#else
	#if (kOXTGPixelFormatNative & kOXTGPixelAlphaPositionFirst) == 0
		return p_pixel & 0xFF;
	#else
		return p_pixel >> 24;
	#endif
#endif
}

static inline uint32_t OXTGPixelSetNativeAlpha(uint32_t p_pixel, uint8_t p_new_alpha)
{
#ifdef __LITTLE_ENDIAN__
	#if kOXTGPixelFormatNative & kOXTGPixelAlphaPositionFirst
		return (p_pixel & 0xFFFFFF00) | p_new_alpha;
	#else
		return (p_pixel & 0x00FFFFFF) | (uint32_t(p_new_alpha) << 24);
	#endif
#else
	#if (kOXTGPixelFormatNative & kOXTGPixelAlphaPositionFirst) == 0
		return (p_pixel & 0xFFFFFF00) | p_new_alpha;
	#else
		return (p_pixel & 0x00FFFFFF) | (uint32_t(p_new_alpha) << 24);
	#endif
#endif
}

static inline uint32_t OXTGPixelToNative(OXTGPixelFormat p_src_format, uint32_t p_src_pixel)
{
	uint8_t r, g, b, a;
	OXTGPixelUnpack(p_src_format, p_src_pixel, r, g, b, a);
	
	return OXTGPixelPackNative(r, g, b, a);
}

static inline uint32_t OXTGPixelFromNative(OXTGPixelFormat p_dst_format, uint32_t p_native_pixel)
{
	uint8_t r, g, b, a;
	OXTGPixelUnpackNative(p_native_pixel, r, g, b, a);
	
	return OXTGPixelPack(p_dst_format, r, g, b, a);
}

//////////

static inline uint32_t __mcgpixel_packed_scale_bounded(uint32_t x, uint8_t a)
{
	uint32_t u, v;
	
	u = ((x & 0xff00ff) * a) + 0x800080;
	u = ((u + ((u >> 8) & 0xff00ff)) >> 8) & 0xff00ff;
	
	v = (((x >> 8) & 0xff00ff) * a) + 0x800080;
	v = (v + ((v >> 8) & 0xff00ff)) & 0xff00ff00;
	
	return u + v;
}

// IM-2014-07-23: [[ Bug 12892 ]] Return the premultiplied pixel value assuming native pixel format
static inline uint32_t OXTGPixelPreMultiplyNative(uint32_t p_pixel)
{
	uint8_t t_alpha;
	t_alpha = OXTGPixelGetNativeAlpha(p_pixel);
	
	return OXTGPixelSetNativeAlpha(__mcgpixel_packed_scale_bounded(p_pixel, t_alpha), t_alpha);
}

////////////////////////////////////////////////////////////////////////////////

typedef float OXTGFloat;
typedef uint32_t OXTGColor;

struct OXTGColor4f
{
    OXTGFloat red;
    OXTGFloat green;
    OXTGFloat blue;
    OXTGFloat alpha;
};

struct OXTGPoint
{
    /* TODO[C++14] In C++11, aggregate initialisation of object types
     * with member variables that have static initialisers is
     * forbidden.  In C++14, this restriction is relaxed (so these
     * constructors can be removed). */
    constexpr OXTGPoint() = default;
    constexpr OXTGPoint(OXTGFloat p_x, OXTGFloat p_y) : x(p_x), y(p_y) {}

    OXTGFloat x = 0;
    OXTGFloat y = 0;
};

struct OXTGSize
{
    /* TODO[C++14] In C++11, aggregate initialisation of object types
     * with member variables that have static initialisers is
     * forbidden.  In C++14, this restriction is relaxed (so these
     * constructors can be removed). */
    constexpr OXTGSize() = default;
    constexpr OXTGSize(OXTGFloat p_width, OXTGFloat p_height)
        : width(p_width), height(p_height) {}

    OXTGFloat width = 0;
    OXTGFloat height = 0;
};

struct OXTGRectangle
{
    /* TODO[C++14] In C++11, aggregate initialisation of object types
     * with member variables that have static initialisers is
     * forbidden.  In C++14, this restriction is relaxed (so these
     * constructors can be removed). */
    constexpr OXTGRectangle() = default;
    constexpr OXTGRectangle(OXTGPoint p_origin, OXTGSize p_size)
        : origin(p_origin), size(p_size) {}

    OXTGPoint origin;
    OXTGSize size;
};

struct OXTGAffineTransform
{
	OXTGFloat a = 0;
	OXTGFloat b = 0;
	OXTGFloat c = 0;
	OXTGFloat d = 0;
	OXTGFloat tx = 0;
	OXTGFloat ty = 0;
};

struct OXTGIntegerPoint
{
	int32_t x = 0;
	int32_t y = 0;
};

struct OXTGIntegerSize
{
	uint32_t width = 0;
	uint32_t height = 0;
};

struct OXTGIntegerRectangle
{
	OXTGIntegerPoint origin;
	OXTGIntegerSize size;
};

////////////////////////////////////////////////////////////////////////////////

enum OXTGFillRule
{
	kOXTGFillRuleNonZero,
	kOXTGFillRuleEvenOdd,
};

static const intenum_t kOXTGFillRuleCount = 2;


enum OXTGPaintStyle
{
	kOXTGPaintStyleOpaque,
	kOXTGPaintStyleStippled,
};

enum OXTGBlendMode
{
	kOXTGBlendModeClear,
	kOXTGBlendModeCopy,
	kOXTGBlendModeSourceOver,
	kOXTGBlendModeSourceIn,
	kOXTGBlendModeSourceOut,
	kOXTGBlendModeSourceAtop,
	kOXTGBlendModeDestinationOver,
	kOXTGBlendModeDestinationIn,
	kOXTGBlendModeDestinationOut,
	kOXTGBlendModeDestinationAtop,
	kOXTGBlendModeXor,
	kOXTGBlendModePlusDarker,
	kOXTGBlendModePlusLighter,
	kOXTGBlendModeMultiply,
	kOXTGBlendModeScreen,
	kOXTGBlendModeOverlay,
	kOXTGBlendModeDarken,
	kOXTGBlendModeLighten,
	kOXTGBlendModeColorDodge,
	kOXTGBlendModeColorBurn,
	kOXTGBlendModeSoftLight,
	kOXTGBlendModeHardLight,
	kOXTGBlendModeDifference,
	kOXTGBlendModeExclusion,
	kOXTGBlendModeHue,
	kOXTGBlendModeSaturation,
	kOXTGBlendModeColor,
	kOXTGBlendModeLuminosity,
	
	// legacy blend modes	
	kOXTGBlendModeLegacyClear,
	kOXTGBlendModeLegacyAnd,
	kOXTGBlendModeLegacyAndReverse,
	kOXTGBlendModeLegacyCopy,
	kOXTGBlendModeLegacyInverted,
	kOXTGBlendModeLegacyNoop,
	kOXTGBlendModeLegacyXor,
	kOXTGBlendModeLegacyOr,
	kOXTGBlendModeLegacyNor,
	kOXTGBlendModeLegacyEquiv,
	kOXTGBlendModeLegacyInvert,
	kOXTGBlendModeLegacyOrReverse,
	kOXTGBlendModeLegacyCopyInverted,
	kOXTGBlendModeLegacyOrInverted,
	kOXTGBlendModeLegacyNand,
	kOXTGBlendModeLegacySet,
	kOXTGBlendModeLegacyBlend,
	kOXTGBlendModeLegacyAddPin,
	kOXTGBlendModeLegacyAddOver,
	kOXTGBlendModeLegacySubPin,
	kOXTGBlendModeLegacyTransparent,
	kOXTGBlendModeLegacyAdMax,
	kOXTGBlendModeLegacySubOver,
	kOXTGBlendModeLegacyAdMin,
	kOXTGBlendModeLegacyBlendSource,
	kOXTGBlendModeLegacyBlendDestination,
};

static const intenum_t kOXTGBlendModeCount = 54;


enum OXTGJoinStyle
{
	kOXTGJoinStyleBevel,
	kOXTGJoinStyleRound,
	kOXTGJoinStyleMiter,
};

static const intenum_t kOXTGJoinStyleCount = 3;


enum OXTGCapStyle
{
	kOXTGCapStyleButt,
	kOXTGCapStyleRound,
	kOXTGCapStyleSquare,
};

static const intenum_t kOXTGCapStyleCount = 3;


enum OXTGRasterFormat
{
	kOXTGRasterFormat_xRGB, // no alpha channel
	kOXTGRasterFormat_ARGB, // premultiplied alpha channel
	kOXTGRasterFormat_U_ARGB, // Unpremultipled alpha channel
	kOXTGRasterFormat_A, // alpha mask
};

// MM-2014-01-09: [[ ImageFilterUpdate ]] Updated filters to use Skia's new filter levels.
enum OXTGImageFilter
{
	kOXTGImageFilterNone,
	kOXTGImageFilterLow,
	kOXTGImageFilterMedium,
    kOXTGImageFilterHigh,
};

static const intenum_t kOXTGImageFilterCount = 4;


enum OXTGGradientFunction
{
	kOXTGGradientFunctionLinear,
	kOXTGGradientFunctionRadial,
	kOXTGGradientFunctionSweep,
	
	kOXTGLegacyGradientDiamond,
	kOXTGLegacyGradientSpiral,
	kOXTGLegacyGradientXY,
	kOXTGLegacyGradientSqrtXY,
};

static const intenum_t kOXTGGradientFunctionCount = 7;


enum OXTGGradientSpreadMethod
{
	kOXTGGradientSpreadMethodPad,
	kOXTGGradientSpreadMethodReflect,
	kOXTGGradientSpreadMethodRepeat,
};

enum OXTGMaskFormat
{
	kOXTGMaskFormat_A1,
	kOXTGMaskFormat_A8,
	kOXTGMaskFormat_LCD32,
};

struct OXTGRaster
{
	OXTGRasterFormat format = kOXTGRasterFormat_xRGB;
	uint32_t width = 0;
	uint32_t height = 0;
	uint32_t stride = 0;
	void *pixels = nullptr;
};

struct OXTGStrokeAttr
{
	OXTGFloat width = 0;
	OXTGJoinStyle join_style = kOXTGJoinStyleBevel;
	OXTGCapStyle cap_style = kOXTGCapStyleButt;
	OXTGFloat miter_limit = 0;
	OXTGDashesRef dashes = nullptr;
};

struct OXTGLayerEffect
{
	OXTGColor color = 0;
	OXTGBlendMode blend_mode = kOXTGBlendModeClear;
};

struct OXTGShadowEffect
{
	OXTGColor color = 0;
	OXTGBlendMode blend_mode = kOXTGBlendModeClear;
	OXTGFloat size = 0;
	OXTGFloat spread = 0;
	OXTGFloat x_offset = 0;
	OXTGFloat y_offset = 0;
	bool knockout = false;
};

struct OXTGGlowEffect
{
	OXTGColor color = 9;
	OXTGBlendMode blend_mode = kOXTGBlendModeClear;
	OXTGFloat size = 0;
	OXTGFloat spread = 0;
	bool inverted = false;
};

struct OXTGBitmapEffects
{
	OXTGLayerEffect color_overlay;
	OXTGGlowEffect inner_glow;
	OXTGShadowEffect inner_shadow;
	OXTGGlowEffect outer_glow;
	OXTGShadowEffect drop_shadow;

	bool has_color_overlay = false;
	bool has_inner_glow = false;
	bool has_inner_shadow = false;
	bool has_outer_glow = false;
	bool has_drop_shadow = false;
	
	bool isolated = false;
};

struct OXTGDeviceMaskInfo
{
	OXTGMaskFormat format = kOXTGMaskFormat_A1;
	int32_t x = 0;
	int32_t y = 0;
	int32_t width = 0;
	int32_t height = 0;
	void *data = nullptr;
};

struct OXTGFont
{
	void		*fid = nullptr;
	uint16_t	size = 0;
	uint16_t	fixed_advance = 0;
	OXTGFloat	m_ascent = 0;
	OXTGFloat	m_descent = 0;
    OXTGFloat    m_leading = 0;
    bool		ideal = false;
    /* OXT-Beyond: draw the text slanted, as an italic, because the
     * typeface (fid) is upright and italic was asked for. Only the web
     * engine sets it (OXTFontStructToOXTGFont, from em-font.cpp): its
     * default font, Droid Sans, has no italic face, so every italic was
     * drawn upright there. Only the drawing is slanted: the advances, so
     * the layout and the wrapping, are the upright face's. */
    bool		synthetic_italic = false;
};

////////////////////////////////////////////////////////////////////////////////

// Make the font resources contained in the specified file available for use.
bool OXTGFontAddPlatformFileResource(OXTStringRef p_file_resource_path);
bool OXTGFontRemovePlatformFileResource(OXTStringRef p_file_resource_path);

// Get list of available font families
bool OXTGFontGetPlatformFontList(OXTProperListRef &r_fonts);

// OXT-Beyond: Windows only, font faces by name (directwrite-skia.cpp). Every family and
// every face's names, unsorted; the face names of a family (or of the family
// of the face a name names); and, for a name that is no family but a face's,
// the GDI family, weight and slant that face has, for GDI's metrics of it.
bool OXTGFontGetPlatformFaceList(OXTProperListRef &r_names);
bool OXTGFontGetPlatformFaceStyles(OXTStringRef p_name, OXTProperListRef &r_styles);
bool OXTGFontResolvePlatformFaceName(OXTStringRef p_name, int32_t p_weight, bool p_italic, OXTStringRef &r_gdi_family, int32_t &r_weight, bool &r_italic, int32_t &r_stretch);
// The width (a DWRITE_FONT_STRETCH, 1 to 9) of the face an HFONT was made for,
// which a LOGFONT cannot hold: where a face's GDI family is its DirectWrite
// family too, the HFONT names the family alone. 5 (normal) forgets it; the
// engine does so before it deletes the HFONT.
void OXTGFontSetPlatformFaceStretch(void *p_hfont, int32_t p_stretch);
// The width recorded for an HFONT by OXTGFontSetPlatformFaceStretch, 5 (normal) if
// none: for GDI's own drawing of the text (engine/src/w32printer.cpp).
int32_t OXTGFontGetPlatformFaceStretch(void *p_hfont);

////////////////////////////////////////////////////////////////////////////////

struct OXTGGlyphInfo
{
	uindex_t codepoint;
	uindex_t cluster;

	OXTGFloat x_offset;
	OXTGFloat y_offset;
	OXTGFloat x_advance;
	OXTGFloat y_advance;
};

typedef bool (*OXTGFontLayoutTextCallback)(void *context, const OXTGFont &p_font, const OXTGGlyphInfo *p_glyphs, uindex_t p_glyph_count, const unichar_t *p_chars, uindex_t p_char_count);

bool OXTGFontLayoutText(const OXTGFont &p_font, const unichar_t *p_text, uindex_t p_char_count, bool p_rtl, OXTGFontLayoutTextCallback p_callback, void *p_context);

////////////////////////////////////////////////////////////////////////////////

inline bool OXTGPointIsEqual(const OXTGPoint &p_a, const OXTGPoint &p_b)
{
	return p_a.x == p_b.x && p_a.y == p_b.y;
}

inline bool OXTGSizeIsEqual(const OXTGSize &p_a, const OXTGSize &p_b)
{
	return p_a.width == p_b.width && p_a.height == p_b.height;
}

////////////////////////////////////////////////////////////////////////////////

inline OXTGColor OXTGColorComponentFromFloat(OXTGFloat p_component)
{
    return OXTGColor(OXTClamp(p_component * UINT8_MAX, 0, UINT8_MAX));
}

inline OXTGFloat OXTGColorComponentToFloat(OXTGColor p_component)
{
    return (p_component & UINT8_MAX) / OXTGFloat(UINT8_MAX);
}

inline OXTGColor OXTGColorMakeRGBA(OXTGFloat p_red, OXTGFloat p_green, OXTGFloat p_blue, OXTGFloat p_alpha)
{
    return ((OXTGColorComponentFromFloat(p_alpha) << 24) |
            (OXTGColorComponentFromFloat(p_red)   << 16) |
            (OXTGColorComponentFromFloat(p_green) <<  8) |
            (OXTGColorComponentFromFloat(p_blue)  <<  0));
}

inline void OXTGColorSetRed(OXTGColor& x_color, OXTGFloat p_red) {
    x_color = (x_color & 0xFF00FFFF) | (OXTGColorComponentFromFloat(p_red) << 16);
}

inline void OXTGColorSetGreen(OXTGColor& x_color, OXTGFloat p_green) {
    x_color = (x_color & 0xFFFF00FF) | (OXTGColorComponentFromFloat(p_green) << 8);
}

inline void OXTGColorSetBlue(OXTGColor& x_color, OXTGFloat p_blue) {
    x_color = (x_color & 0xFFFFFF00) | (OXTGColorComponentFromFloat(p_blue) << 0);
}

inline void OXTGColorSetAlpha(OXTGColor& x_color, OXTGFloat p_alpha) {
    x_color = (x_color & 0x00FFFFFF) | (OXTGColorComponentFromFloat(p_alpha) << 24);
}

inline OXTGFloat OXTGColorGetRed(OXTGColor p_color) {
    return OXTGColorComponentToFloat(p_color >> 16);
}

inline OXTGFloat OXTGColorGetGreen(OXTGColor p_color) {
    return OXTGColorComponentToFloat(p_color >> 8);
}

inline OXTGFloat OXTGColorGetBlue(OXTGColor p_color) {
    return OXTGColorComponentToFloat(p_color >> 0);
}

inline OXTGFloat OXTGColorGetAlpha(OXTGColor p_color) {
    return OXTGColorComponentToFloat(p_color >> 24);
}

////////////////////////////////////////////////////////////////////////////////

inline OXTGRectangle OXTGRectangleMake(OXTGFloat p_x, OXTGFloat p_y, OXTGFloat p_width, OXTGFloat p_height)
{
	OXTGRectangle t_rect;
	t_rect . origin . x = p_x;
	t_rect . origin . y = p_y;
	t_rect . size . width = p_width;
	t_rect . size . height = p_height;
	return t_rect;
}

inline OXTGRectangle OXTGRectangleTranslate(OXTGRectangle p_rect, OXTGFloat p_dx, OXTGFloat p_dy)
{
	OXTGRectangle t_rect = p_rect;
	t_rect.origin.x += p_dx;
	t_rect.origin.y += p_dy;
	
	return t_rect;
}

inline OXTGRectangle OXTGRectangleScale(const OXTGRectangle &p_rect, OXTGFloat p_h_scale, OXTGFloat p_v_scale)
{
	return OXTGRectangleMake(p_rect.origin.x * p_h_scale, p_rect.origin.y * p_v_scale, p_rect.size.width * p_h_scale, p_rect.size.height * p_v_scale);
}

inline OXTGRectangle OXTGRectangleScale(const OXTGRectangle &p_rect, OXTGFloat p_scale)
{
	return OXTGRectangleScale(p_rect, p_scale, p_scale);
}

inline bool OXTGRectangleIsEmpty(const OXTGRectangle &p_rect)
{
	return p_rect.size.width == 0.0 || p_rect.size.height == 0.0;
}

inline bool OXTGRectangleIsEqual(const OXTGRectangle &p_a, const OXTGRectangle &p_b)
{
	return OXTGPointIsEqual(p_a.origin, p_b.origin) && OXTGSizeIsEqual(p_a.size, p_b.size);
}

OXTGRectangle OXTGRectangleIntersection(const OXTGRectangle &rect_1, const OXTGRectangle &rect_2);
OXTGRectangle OXTGRectangleUnion(const OXTGRectangle &rect_1, const OXTGRectangle &rect_2);

inline OXTGPoint OXTGPointMake(OXTGFloat p_x, OXTGFloat p_y)
{
	OXTGPoint t_point;
	t_point . x = p_x;
	t_point . y = p_y;
	return t_point;
}

inline OXTGPoint OXTGPointTranslate(const OXTGPoint &p_point, OXTGFloat p_dx, OXTGFloat p_dy)
{
	return OXTGPointMake(p_point.x + p_dx, p_point.y + p_dy);
}

inline OXTGPoint OXTGPointScale(const OXTGPoint &p_point, OXTGFloat p_h_scale, OXTGFloat p_v_scale)
{
	return OXTGPointMake(p_point.x * p_h_scale, p_point.y * p_v_scale);
}

inline OXTGPoint OXTGPointScale(const OXTGPoint &p_point, OXTGFloat p_scale)
{
	return OXTGPointScale(p_point, p_scale, p_scale);
}

inline bool OXTGPointInRectangle(OXTGPoint p, OXTGRectangle r)
{
    return p . x >= r . origin . x &&
            p . y >= r . origin . y &&
             p . x < (r . origin . x + r . size . width) &&
              p . y < (r . origin . y + r . size . height);
}

inline OXTGSize OXTGSizeMake(OXTGFloat p_w, OXTGFloat p_h)
{
	OXTGSize t_size;
	t_size . width = p_w;
	t_size . height = p_h;
	return t_size;
}

inline OXTGIntegerPoint OXTGIntegerPointMake(int32_t x, int32_t y)
{
	OXTGIntegerPoint t_point;
	t_point.x = x;
	t_point.y = y;

	return t_point;
}

inline OXTGIntegerSize OXTGIntegerSizeMake(uint32_t width, uint32_t height)
{
	OXTGIntegerSize t_size;
	t_size.width = width;
	t_size.height = height;

	return t_size;
}

inline OXTGIntegerRectangle OXTGIntegerRectangleMake(int32_t x, int32_t y, uint32_t width, uint32_t height)
{
	OXTGIntegerRectangle t_rect;
	t_rect.origin.x = x;
	t_rect.origin.y = y;
	t_rect.size.width = width;
	t_rect.size.height = height;
	
	return t_rect;
}

// IM-2014-10-22: [[ Bug 13746 ]] Add convenience function to construct rectangle from left, top, right, bottom coords
inline OXTGIntegerRectangle OXTGIntegerRectangleMakeLTRB(int32_t l, int32_t t, int32_t r, int32_t b)
{
	return OXTGIntegerRectangleMake(l, t, uint32_t(r - l), uint32_t(b - t));
}

inline bool OXTGIntegerRectangleIsEmpty(const OXTGIntegerRectangle &p_rect)
{
	return p_rect.size.width == 0 || p_rect.size.height == 0;
}

OXTGIntegerRectangle OXTGIntegerRectangleIntersection(const OXTGIntegerRectangle &rect_1, const OXTGIntegerRectangle &rect_2);

inline OXTGRectangle OXTGIntegerRectangleToOXTGRectangle(const OXTGIntegerRectangle &p_rect)
{
	/* Possible loss of precision */
	return OXTGRectangleMake(OXTGFloat(p_rect.origin.x),
	                        OXTGFloat(p_rect.origin.y),
	                        OXTGFloat(p_rect.size.width),
	                        OXTGFloat(p_rect.size.height));
}

OXTGIntegerRectangle OXTGRectangleGetBounds(const OXTGRectangle &p_rect);

////////////////////////////////////////////////////////////////////////////////

void OXTGraphicsInitialize(void);
void OXTGraphicsFinalize(void);
void OXTGraphicsCompact(void);

////////////////////////////////////////////////////////////////////////////////

bool OXTGPaintCreateWithSolidColor(OXTGFloat p_red, OXTGFloat p_green, OXTGFloat p_blue, OXTGFloat p_alpha, OXTGPaintRef& r_paint);
bool OXTGPaintCreateWithPattern(OXTGImageRef p_image, OXTGAffineTransform p_transform, OXTGImageFilter p_filter, OXTGPaintRef& r_paint);
bool OXTGPaintCreateWithGradient(OXTGGradientFunction function, const OXTGFloat* stops, const OXTGColor* colors, uindex_t ramp_length, bool mirror, bool wrap, uint32_t repeats, OXTGAffineTransform transform, OXTGImageFilter filter, OXTGPaintRef& r_paint);

void OXTGPaintRelease(OXTGPaintRef paint);

////////////////////////////////////////////////////////////////////////////////

// Create new image with pixel data copied from raster
bool OXTGImageCreateWithRaster(const OXTGRaster& raster, OXTGImageRef& r_image);

// Create new image with pixel data provided by raster - raster retains ownership of pixel data
bool OXTGImageCreateWithRasterNoCopy(const OXTGRaster &raster, OXTGImageRef &r_image);

// Create new image with pixel data provided by raster - new image takes ownership of pixel data
bool OXTGImageCreateWithRasterAndRelease(const OXTGRaster &raster, OXTGImageRef &r_image);

bool OXTGImageGetRaster(OXTGImageRef image, OXTGRaster &r_raster);
bool OXTGImageGetPixel(OXTGImageRef image, uint32_t x, uint32_t y, uint32_t &r_pixel);

OXTGImageRef OXTGImageRetain(OXTGImageRef image);
void OXTGImageRelease(OXTGImageRef image);

bool OXTGImageIsValid(OXTGImageRef image);

int32_t OXTGImageGetWidth(OXTGImageRef image);
int32_t OXTGImageGetHeight(OXTGImageRef image);

OXTGSize OXTImageGetSize(OXTGImageRef image);

bool OXTGImageIsOpaque(OXTGImageRef image);
bool OXTGImageHasPartialTransparency(OXTGImageRef image);

////////////////////////////////////////////////////////////////////////////////

OXTGRectangle OXTGMaskGetBounds(OXTGMaskRef mask);

////////////////////////////////////////////////////////////////////////////////

enum OXTGPathCommand
{
	kOXTGPathCommandEnd,
	kOXTGPathCommandMoveTo,
	kOXTGPathCommandLineTo,
	kOXTGPathCommandCubicCurveTo,
	kOXTGPathCommandQuadCurveTo,
	kOXTGPathCommandCloseSubpath,
	
	kOXTGPathCommandCount
};

bool OXTGPathCreateMutable(OXTGPathRef& r_path);

OXTGPathRef OXTGPathRetain(OXTGPathRef path);
void OXTGPathRelease(OXTGPathRef path);

bool OXTGPathIsValid(OXTGPathRef path);
bool OXTGPathIsEmpty(OXTGPathRef path);
bool OXTGPathIsEqualTo(OXTGPathRef a, OXTGPathRef b);

void OXTGPathCopy(OXTGPathRef path, OXTGPathRef& r_new_path);
void OXTGPathCopyAndRelease(OXTGPathRef path, OXTGPathRef& r_new_path);
void OXTGPathMutableCopy(OXTGPathRef path, OXTGPathRef& r_new_path);

bool OXTGPathMutableCopySubpaths(OXTGPathRef self, uint32_t p_first, uint32_t p_last, OXTGPathRef &r_subpaths);

void OXTGPathAddRectangle(OXTGPathRef path, OXTGRectangle bounds);
void OXTGPathAddRoundedRectangle(OXTGPathRef path, OXTGRectangle bounds, OXTGSize corner_radii);
void OXTGPathAddEllipse(OXTGPathRef path, OXTGPoint center, OXTGSize radii, OXTGFloat rotation);
void OXTGPathAddArc(OXTGPathRef path, OXTGPoint center, OXTGSize radii, OXTGFloat rotation, OXTGFloat start_angle, OXTGFloat finish_angle);
void OXTGPathAddSector(OXTGPathRef path, OXTGPoint center, OXTGSize radii, OXTGFloat rotation, OXTGFloat start_angle, OXTGFloat finish_angle);
void OXTGPathAddSegment(OXTGPathRef path, OXTGPoint center, OXTGSize radii, OXTGFloat rotation, OXTGFloat start_angle, OXTGFloat finish_angle);
void OXTGPathAddLine(OXTGPathRef path, OXTGPoint start, OXTGPoint finish);
void OXTGPathAddPolygon(OXTGPathRef path, const OXTGPoint *points, uindex_t arity);
void OXTGPathAddPolyline(OXTGPathRef path, const OXTGPoint *points, uindex_t arity);
void OXTGPathAddPath(OXTGPathRef self, OXTGPathRef path);

void OXTGPathMoveTo(OXTGPathRef path, OXTGPoint end_point);
void OXTGPathLineTo(OXTGPathRef path, OXTGPoint end_point);
void OXTGPathQuadraticTo(OXTGPathRef path, OXTGPoint control_point, OXTGPoint end_point);
void OXTGPathCubicTo(OXTGPathRef path, OXTGPoint first_control_point, OXTGPoint second_control_point, OXTGPoint end_point);
void OXTGPathArcTo(OXTGPathRef path, OXTGSize radii, OXTGFloat rotation, bool large_arc, bool sweep, OXTGPoint end_point);
void OXTGPathArcToBestFit(OXTGPathRef path, OXTGSize p_radii, OXTGFloat p_rotation, OXTGPoint p_end_point);
void OXTGPathArcToTangent(OXTGPathRef path, const OXTGPoint &p_tangent, const OXTGPoint &p_end, OXTGFloat p_radius);
void OXTGPathCloseSubpath(OXTGPathRef path);

void OXTGPathThicken(OXTGPathRef path, const OXTGStrokeAttr& attr, OXTGPathRef& r_thick_path);
void OXTGPathFlatten(OXTGPathRef path, OXTGFloat flatness, OXTGPathRef& r_flat_path);
void OXTGPathSimplify(OXTGPathRef path, OXTGPathRef& r_simple_path);

bool OXTGPathTransform(OXTGPathRef path, const OXTGAffineTransform &p_transform);

bool OXTGPathGetCurrentPoint(OXTGPathRef self, OXTGPoint &r_current);
bool OXTGPathGetPreviousPoint(OXTGPathRef self, OXTGPoint &r_last);
bool OXTGPathGetBoundingBox(OXTGPathRef path, OXTGRectangle &r_bounds);

typedef bool (*OXTGPathIterateCallback)(void *p_context, OXTGPathCommand p_command, OXTGPoint *p_points, uint32_t p_point_count);
bool OXTGPathIterate(OXTGPathRef p_path, OXTGPathIterateCallback p_callback, void *p_context);

////////////////////////////////////////////////////////////////////////////////

extern "C" bool OXTGContextCreate(uint32_t width, uint32_t height, bool alpha, OXTGContextRef& r_context);
bool OXTGContextCreateWithPixels(uint32_t width, uint32_t height, uint32_t stride, void *pixels, bool alpha, OXTGContextRef& r_context);
bool OXTGContextCreateWithRaster(const OXTGRaster& raster, OXTGContextRef& r_context);

OXTGContextRef OXTGContextRetain(OXTGContextRef context);
void OXTGContextRelease(OXTGContextRef context);

// Return a pointer to the underlying pixel data
void *OXTGContextGetPixelPtr(OXTGContextRef context);

// Return the width, and height.
uint32_t OXTGContextGetWidth(OXTGContextRef context);
uint32_t OXTGContextGetHeight(OXTGContextRef context);

// Returns whether the current context context is valid. If an error
// occurs when calling any method on a context context, it will become
// invalid and all further operations will be no-ops.
bool OXTGContextIsValid(OXTGContextRef context);

// Returns whether the current context layer is fully opaque or contains a transparency channel.
bool OXTGContextIsLayerOpaque(OXTGContextRef context);

// Graphics state operations
void OXTGContextSave(OXTGContextRef context);
void OXTGContextRestore(OXTGContextRef context);

// General attributes
void OXTGContextSetFlatness(OXTGContextRef context, OXTGFloat flatness);
void OXTGContextSetShouldAntialias(OXTGContextRef context, bool should_antialias);

// Transform attribute
void OXTGContextSetTransform(OXTGContextRef context, OXTGAffineTransform p_transform);

// Layer attributes and manipulation - bitmap effect options would be added here also.
void OXTGContextSetOpacity(OXTGContextRef context, OXTGFloat opacity);
void OXTGContextSetBlendMode(OXTGContextRef context, OXTGBlendMode mode);

void OXTGContextBegin(OXTGContextRef context, bool p_need_layer);
void OXTGContextBeginWithEffects(OXTGContextRef context, OXTGRectangle shape, const OXTGBitmapEffects &effects);
void OXTGContextEnd(OXTGContextRef context);

void OXTGContextClipToRect(OXTGContextRef context, OXTGRectangle rect);
void OXTGContextClipToPath(OXTGContextRef context, OXTGPathRef path);
void OXTGContextSetClipToRect(OXTGContextRef context, OXTGRectangle rect);
OXTGRectangle OXTGContextGetClipBounds(OXTGContextRef context);
OXTGRectangle OXTGContextGetDeviceClipBounds(OXTGContextRef context);

void OXTGContextClipToDeviceRegion(OXTGContextRef self, OXTGRegionRef p_region);
void OXTGContextSetClipToRegion(OXTGContextRef self, OXTGRegionRef p_region);
void OXTGContextClipToRegion(OXTGContextRef self, OXTGRegionRef p_region);

// Fill attributes
void OXTGContextSetFillRule(OXTGContextRef context, OXTGFillRule rule);
void OXTGContextSetFillOpacity(OXTGContextRef context, OXTGFloat opacity);
void OXTGContextSetFillPaint(OXTGContextRef context, OXTGPaintRef paint);
void OXTGContextSetFillNone(OXTGContextRef context);
void OXTGContextSetFillRGBAColor(OXTGContextRef context, OXTGFloat red, OXTGFloat green, OXTGFloat blue, OXTGFloat alpha);
void OXTGContextSetFillPattern(OXTGContextRef context, OXTGImageRef image, OXTGAffineTransform transform, OXTGImageFilter filter);
void OXTGContextSetFillGradient(OXTGContextRef context, OXTGGradientFunction function, const OXTGFloat* stops, const OXTGColor* colors, uindex_t ramp_length, bool mirror, bool wrap, uint32_t repeats, OXTGAffineTransform transform, OXTGImageFilter filter);
void OXTGContextSetFillPaintStyle(OXTGContextRef context, OXTGPaintStyle style);

// Stroke attributes
void OXTGContextSetStrokeOpacity(OXTGContextRef context, OXTGFloat opacity);
void OXTGContextSetStrokePaint(OXTGContextRef context, OXTGPaintRef paint);
void OXTGContextSetStrokeNone(OXTGContextRef context);
void OXTGContextSetStrokeRGBAColor(OXTGContextRef context, OXTGFloat red, OXTGFloat green, OXTGFloat blue, OXTGFloat alpha);
void OXTGContextSetStrokePattern(OXTGContextRef context, OXTGImageRef image, OXTGAffineTransform transform, OXTGImageFilter filter);
void OXTGContextSetStrokeGradient(OXTGContextRef context, OXTGGradientFunction function, const OXTGFloat* stops, const OXTGColor* colors, uindex_t ramp_length, bool mirror, bool wrap, uint32_t repeats, OXTGAffineTransform transform, OXTGImageFilter filter);
void OXTGContextSetStrokeWidth(OXTGContextRef context, OXTGFloat width);
void OXTGContextSetStrokeMiterLimit(OXTGContextRef context, OXTGFloat limit);
void OXTGContextSetStrokeJoinStyle(OXTGContextRef context, OXTGJoinStyle style);
void OXTGContextSetStrokeCapStyle(OXTGContextRef context, OXTGCapStyle style);
void OXTGContextSetStrokeDashOffset(OXTGContextRef context, OXTGFloat offset);
void OXTGContextSetStrokeDashArray(OXTGContextRef context, const OXTGFloat* lengths, uindex_t length_count);
void OXTGContextSetStrokeDashes(OXTGContextRef context, OXTGFloat phase, const OXTGFloat *lengths, uindex_t arity);
void OXTGContextSetStrokePaintStyle(OXTGContextRef context, OXTGPaintStyle style);

// Transforms - concatenated with the current CTM.
void OXTGContextConcatCTM(OXTGContextRef context, OXTGAffineTransform transform);
void OXTGContextRotateCTM(OXTGContextRef context, OXTGFloat angle);
void OXTGContextTranslateCTM(OXTGContextRef context, OXTGFloat xoffset, OXTGFloat yoffset);
void OXTGContextScaleCTM(OXTGContextRef context, OXTGFloat xscale, OXTGFloat yscale);
void OXTGContextResetCTM(OXTGContextRef context);
OXTGAffineTransform OXTGContextGetDeviceTransform(OXTGContextRef context);

// Shape primitives - these add to the current path.
void OXTGContextAddRectangle(OXTGContextRef context, OXTGRectangle bounds);
void OXTGContextAddRoundedRectangle(OXTGContextRef context, OXTGRectangle bounds, OXTGSize corner_radii);
void OXTGContextAddEllipse(OXTGContextRef context, OXTGPoint center, OXTGSize radii, OXTGFloat rotation);
void OXTGContextAddArc(OXTGContextRef context, OXTGPoint center, OXTGSize radii, OXTGFloat p_rotation, OXTGFloat start_angle, OXTGFloat finish_angle);
void OXTGContextAddSector(OXTGContextRef context, OXTGPoint center, OXTGSize radii, OXTGFloat rotation, OXTGFloat start_angle, OXTGFloat finish_angle);
void OXTGContextAddSegment(OXTGContextRef context, OXTGPoint center, OXTGSize radii, OXTGFloat rotation, OXTGFloat start_angle, OXTGFloat finish_angle);
void OXTGContextAddLine(OXTGContextRef context, OXTGPoint start, OXTGPoint finish);
void OXTGContextAddPolygon(OXTGContextRef context, const OXTGPoint *points, uindex_t arity);
void OXTGContextAddPolyline(OXTGContextRef context, const OXTGPoint *points, uindex_t arity);
void OXTGContextAddRoundedPolygon(OXTGContextRef context, const OXTGPoint *points, uindex_t arity);
void OXTGContextAddRoundedPolyline(OXTGContextRef context, const OXTGPoint *points, uindex_t arity);
void OXTGContextAddDot(OXTGContextRef context, OXTGPoint location);
void OXTGContextAddPath(OXTGContextRef context, OXTGPathRef path);

// Path primitives
void OXTGContextBeginPath(OXTGContextRef context);
void OXTGContextMoveTo(OXTGContextRef context, OXTGPoint end_point);
void OXTGContextLineTo(OXTGContextRef context, OXTGPoint end_point);
void OXTGContextQuadraticTo(OXTGContextRef context, OXTGPoint control_point, OXTGPoint end_point);
void OXTGContextCubicTo(OXTGContextRef context, OXTGPoint first_control_point, OXTGPoint second_control_point, OXTGPoint end_point);
void OXTGContextArcTo(OXTGContextRef context, OXTGSize radii, OXTGFloat rotation, bool large_arc, bool sweep, OXTGPoint end_point);
void OXTGContextCloseSubpath(OXTGContextRef context);

// Operations

// Copy the current path as an (immutable) path object. If the context is invalid, or
// the path could not be copied the (empty) error path is returned. Note that failure
// to copy the path does *not* cause the context to become invalid, rather the returned
// path is.
void OXTGContextCopyPath(OXTGContextRef context, OXTGPathRef& r_path);

// Fill the current path using the current paint and fill rule. This discards the path.
void OXTGContextFill(OXTGContextRef context);
// Thicken the current path using the current stroke attributes and fill the resulting
// path using the non-zero rule. This discards the path.
void OXTGContextStroke(OXTGContextRef context);
// Fills the current path using the current paint and fill rule. Then thicken the current
// path using the current stroke attributes and fill the resulting path using the non-zero
// rule. This discards the path.
void OXTGContextFillAndStroke(OXTGContextRef context);
// Intersects the current clipping path with the current path; the inside of the current
// path is determined with the current fill rule. This discards the path.
void OXTGContextClip(OXTGContextRef context);

void OXTGContextDrawPixels(OXTGContextRef context, const OXTGRaster& raster, OXTGRectangle dst_rect, OXTGImageFilter filter);
void OXTGContextDrawImage(OXTGContextRef context, OXTGImageRef image, OXTGRectangle dst_rect, OXTGImageFilter filter);
void OXTGContextDrawImageWithCenter(OXTGContextRef context, OXTGImageRef image, OXTGRectangle image_center, OXTGRectangle dst_rect, OXTGImageFilter filter);
void OXTGContextDrawRectOfImage(OXTGContextRef self, OXTGImageRef p_image, OXTGRectangle p_src, OXTGRectangle p_dst, OXTGImageFilter p_filter);

bool OXTGContextCopyImage(OXTGContextRef context, OXTGImageRef &r_image);

void OXTGContextDrawPlatformText(OXTGContextRef context, const unichar_t *text, uindex_t length, OXTGPoint location, const OXTGFont &font, bool p_rtl);
// MM-2014-04-16: [[ Bug 11964 ]] Updated prototype to take transform parameter.
OXTGFloat OXTGContextMeasurePlatformText(OXTGContextRef context, const unichar_t *text, uindex_t length, const OXTGFont &p_font, const OXTGAffineTransform &p_transform);
bool OXTGContextMeasurePlatformTextImageBounds(OXTGContextRef context, const unichar_t *text, uindex_t length, const OXTGFont &p_font, const OXTGAffineTransform &p_transform, OXTGRectangle &r_bounds);

void OXTGContextPlaybackRectOfDrawing(OXTGContextRef context, OXTSpan<const byte_t> p_drawing, OXTGRectangle p_src, OXTGRectangle p_dst, OXTGPaintRef p_current_color);

////////////////////////////////////////////////////////////////////////////////

// Transforms

static inline void OXTGAffineTransformSet(OXTGAffineTransform &x_transform, OXTGFloat a, OXTGFloat b, OXTGFloat c, OXTGFloat d, OXTGFloat tx, OXTGFloat ty)
{
	x_transform.a = a;
	x_transform.b = b;
	x_transform.c = c;
	x_transform.d = d;
	x_transform.tx = tx;
	x_transform.ty = ty;
}

static inline OXTGAffineTransform OXTGAffineTransformMake(OXTGFloat a, OXTGFloat b, OXTGFloat c, OXTGFloat d, OXTGFloat tx, OXTGFloat ty)
{
	OXTGAffineTransform t_transform;
	OXTGAffineTransformSet(t_transform, a, b, c, d, tx, ty);
	
	return t_transform;
}

OXTGAffineTransform OXTGAffineTransformMakeIdentity(void);
OXTGAffineTransform OXTGAffineTransformMakeRotation(OXTGFloat p_angle);
OXTGAffineTransform OXTGAffineTransformMakeTranslation(OXTGFloat p_xoffset, OXTGFloat p_yoffset);
OXTGAffineTransform OXTGAffineTransformMakeScale(OXTGFloat p_xscale, OXTGFloat p_yscale);
OXTGAffineTransform OXTGAffineTransformMakeSkew(OXTGFloat p_xskew, OXTGFloat p_yskew);

OXTGAffineTransform OXTGAffineTransformConcat(const OXTGAffineTransform& transform_1, const OXTGAffineTransform& transform_2);
OXTGAffineTransform OXTGAffineTransformPreRotate(const OXTGAffineTransform& transform, OXTGFloat angle);
OXTGAffineTransform OXTGAffineTransformPreTranslate(const OXTGAffineTransform& transform, OXTGFloat xoffset, OXTGFloat yoffset);
OXTGAffineTransform OXTGAffineTransformPostTranslate(const OXTGAffineTransform& transform, OXTGFloat xoffset, OXTGFloat yoffset);
OXTGAffineTransform OXTGAffineTransformPreScale(const OXTGAffineTransform& transform, OXTGFloat xscale, OXTGFloat yscale);
OXTGAffineTransform OXTGAffineTransformPostScale(const OXTGAffineTransform& transform, OXTGFloat xscale, OXTGFloat yscale);
OXTGAffineTransform OXTGAffineTransformPreSkew(const OXTGAffineTransform &p_transform, OXTGFloat p_xskew, OXTGFloat p_yskew);
OXTGAffineTransform OXTGAffineTransformInvert(const OXTGAffineTransform& transform);

// IM-2014-06-11: [[ Bug 12557 ]] Returns transform that would convert rectangle a to rectangle b by scaling + translating
OXTGAffineTransform OXTGAffineTransformFromRectangles(const OXTGRectangle &p_a, const OXTGRectangle &p_b);

OXTGPoint OXTGPointApplyAffineTransform(const OXTGPoint& p_point, const OXTGAffineTransform& p_transform);
OXTGRectangle OXTGRectangleApplyAffineTransform(const OXTGRectangle& p_rect, const OXTGAffineTransform& p_transform);
OXTGSize OXTGSizeApplyAffineTransform(const OXTGSize& p_size, const OXTGAffineTransform& p_transform);

static inline bool OXTGAffineTransformHasSkew(const OXTGAffineTransform &p_transform)
{
	return p_transform.b != 0.0 || p_transform.c != 0.0;
}

//////////

static inline bool OXTGAffineTransformIsEqual(const OXTGAffineTransform &p_left, const OXTGAffineTransform &p_right)
{
	return p_left.a == p_right.a && p_left.b == p_right.b && p_left.c == p_right.c && p_left.d == p_right.d && p_left.tx == p_right.tx && p_left.ty == p_right.ty;
}

static inline bool OXTGAffineTransformIsRectangular(const OXTGAffineTransform &p_transform)
{
	return !OXTGAffineTransformHasSkew(p_transform);
}

static inline bool OXTGAffineTransformIsIdentity(const OXTGAffineTransform &p_transform)
{
	return p_transform.a == 1.0 && p_transform.b == 0.0 && p_transform.c == 0.0 && p_transform.d == 1.0 && p_transform.tx == 0.0 && p_transform.ty == 0.0;
}

////////////////////////////////////////////////////////////////////////////////

OXTGIntegerRectangle OXTGIntegerRectangleGetTransformedBounds(const OXTGIntegerRectangle &p_rect, const OXTGAffineTransform &p_transform);

////////////////////////////////////////////////////////////////////////////////

// Regions

extern bool OXTGRegionCreate(OXTGRegionRef &r_region);
extern void OXTGRegionDestroy(OXTGRegionRef p_region);

extern bool OXTGRegionIsEmpty(OXTGRegionRef p_region);
extern bool OXTGRegionIsRect(OXTGRegionRef p_region);
extern bool OXTGRegionIsComplex(OXTGRegionRef p_region);

extern OXTGIntegerRectangle OXTGRegionGetBounds(OXTGRegionRef p_region);

extern bool OXTGRegionSetEmpty(OXTGRegionRef p_region);
extern bool OXTGRegionSetRect(OXTGRegionRef p_region, const OXTGIntegerRectangle &p_rect);
extern bool OXTGRegionSetRegion(OXTGRegionRef p_region, OXTGRegionRef p_other);

extern bool OXTGRegionIntersectsRect(OXTGRegionRef p_region, const OXTGIntegerRectangle &p_rect);
extern bool OXTGRegionContainsRect(OXTGRegionRef p_region, const OXTGIntegerRectangle &p_rect);

extern bool OXTGRegionIntersectsRegion(OXTGRegionRef p_region, OXTGRegionRef p_other);
extern bool OXTGRegionContainsRegion(OXTGRegionRef p_region, OXTGRegionRef p_other);

extern bool OXTGRegionAddRect(OXTGRegionRef p_region, const OXTGIntegerRectangle &p_rect);
extern bool OXTGRegionAddRegion(OXTGRegionRef p_region, OXTGRegionRef p_other);

extern bool OXTGRegionIntersectRect(OXTGRegionRef p_region, const OXTGIntegerRectangle &p_rect);

extern bool OXTGRegionTranslate(OXTGRegionRef p_region, int32_t p_dx, int32_t p_dy);

typedef bool (*OXTGRegionIterateCallback)(void *p_context, const OXTGIntegerRectangle &p_rect);
extern bool OXTGRegionIterate(OXTGRegionRef p_region, OXTGRegionIterateCallback p_callback, void *p_context);

extern bool OXTGRegionCopyWithTransform(OXTGRegionRef p_region, const OXTGAffineTransform &p_transform, OXTGRegionRef &r_copy);

////////////////////////////////////////////////////////////////////////////////

#endif
