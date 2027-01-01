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

////////////////////////////////////////////////////////////////////////////////

#include "prefix.h"

#include "image.h"
#include "stack.h"
#include "widget.h"

#include "module-canvas.h"
#include "module-canvas-internal.h"
#include "module-engine.h"

//////////

////////////////////////////////////////////////////////////////////////////////

// SVG Path Parsing

enum OXTSVGPathCommand
{
	kOXTSVGPathMoveTo,
	kOXTSVGPathRelativeMoveTo,
	kOXTSVGPathLineTo,
	kOXTSVGPathRelativeLineTo,
	kOXTSVGPathHorizontalLineTo,
	kOXTSVGPathRelativeHorizontalLineTo,
	kOXTSVGPathVerticalLineTo,
	kOXTSVGPathRelativeVerticalLineTo,
	kOXTSVGPathCurveTo,
	kOXTSVGPathRelativeCurveTo,
	kOXTSVGPathShorthandCurveTo,
	kOXTSVGPathRelativeShorthandCurveTo,
	kOXTSVGPathQuadraticCurveTo,
	kOXTSVGPathRelativeQuadraticCurveTo,
	kOXTSVGPathShorthandQuadraticCurveTo,
	kOXTSVGPathRelativeShorthandQuadraticCurveTo,
	kOXTSVGPathEllipticalCurveTo,
	kOXTSVGPathRelativeEllipticalCurveTo,
    kOXTSVGPathClose,
};

typedef bool (*OXTSVGParseCallback)(void *p_context, OXTSVGPathCommand p_command, float32_t *p_args, uint32_t p_arg_count);

bool OXTSVGParse(OXTStringRef p_string, OXTSVGParseCallback p_callback, void *p_context);

inline bool OXTSVGPathCommandIsCubic(OXTSVGPathCommand p_command)
{
	return p_command == kOXTSVGPathCurveTo || p_command == kOXTSVGPathRelativeCurveTo || p_command == kOXTSVGPathShorthandCurveTo || p_command == kOXTSVGPathRelativeShorthandCurveTo;
}

inline bool OXTSVGPathCommandIsQuadratic(OXTSVGPathCommand p_command)
{
	return p_command == kOXTSVGPathQuadraticCurveTo || p_command == kOXTSVGPathRelativeQuadraticCurveTo || p_command == kOXTSVGPathShorthandQuadraticCurveTo || p_command == kOXTSVGPathRelativeShorthandQuadraticCurveTo;
}

inline bool OXTSVGPathCommandIsRelative(OXTSVGPathCommand p_command)
{
	// Odd numbered commands are relative
	return (p_command & 1) != 0;
}

//////////

bool OXTGPathGetSVGData(OXTGPathRef p_path, OXTStringRef &r_string);

////////////////////////////////////////////////////////////////////////////////

// Useful stuff

bool OXTMemoryAllocateArray(uint32_t p_size, uint32_t p_count, void *&r_array)
{
	return OXTMemoryAllocate(p_size * p_count, r_array);
}

template <class T>
bool OXTMemoryAllocateArray(uint32_t p_count, T *&r_array)
{
	void *t_array;
	if (!OXTMemoryAllocateArray(sizeof(T), p_count, t_array))
		return false;
	
	r_array = (T*)t_array;
	return true;
}

//////////

bool OXTProperListGetNumberAtIndex(OXTProperListRef p_list, uindex_t p_index, OXTNumberRef &r_number)
{
	if (p_index >= OXTProperListGetLength(p_list))
		return false;
		
	OXTValueRef t_value;
	t_value = OXTProperListFetchElementAtIndex(p_list, p_index);
	if (t_value == nil)
		return false;
	
    // Is the value already a (boxed) number?
    OXTTypeInfoRef t_typeinfo = OXTValueGetTypeInfo(t_value);
	if (t_typeinfo == kOXTNumberTypeInfo)
    {
        r_number = OXTValueRetain((OXTNumberRef)t_value);
        return true;
    }
	
    // Is the value something that can be bridged to a number?
    if (OXTTypeInfoConforms(t_typeinfo, kOXTNumberTypeInfo))
    {
        // Get the underlying type
        if (OXTTypeInfoIsNamed(t_typeinfo))
            t_typeinfo = OXTNamedTypeInfoGetBoundTypeInfo(t_typeinfo);
        
        if (OXTTypeInfoIsForeign(t_typeinfo))
        {
            const OXTForeignTypeDescriptor* t_desc = OXTForeignTypeInfoGetDescriptor(t_typeinfo);
            if (t_desc->doimport(t_desc, OXTForeignValueGetContentsPtr(t_value), false, (OXTValueRef&)r_number))
                return true;
        }
    }
    
    // If we get here, we didn't know how to handle the type
    return false;
}

bool OXTProperListFetchRealAtIndex(OXTProperListRef p_list, uindex_t p_index, real64_t &r_real)
{
	OXTAutoNumberRef t_number;
	if (!OXTProperListGetNumberAtIndex(p_list, p_index, &t_number))
		return false;
	
	r_real = OXTNumberFetchAsReal(*t_number);
	
	return true;
}

inline bool OXTProperListFetchFloatAtIndex(OXTProperListRef p_list, uindex_t p_index, float32_t &r_float)
{
	real64_t t_real;
	if (!OXTProperListFetchRealAtIndex(p_list, p_index, t_real))
		return false;
	
	r_float = float32_t(t_real);
	return true;
}

bool OXTProperListFetchIntegerAtIndex(OXTProperListRef p_list, uindex_t p_index, integer_t &r_integer)
{
	OXTAutoNumberRef t_number;
	if (!OXTProperListGetNumberAtIndex(p_list, p_index, &t_number))
		return false;

	r_integer = OXTNumberFetchAsInteger(*t_number);
	
	return true;
}

bool OXTProperListFetchAsArrayOfReal(OXTProperListRef p_list, uindex_t p_size, real64_t *r_reals)
{
	if (p_size != OXTProperListGetLength(p_list))
		return false;
	
	for (uindex_t i = 0; i < p_size; i++)
		if (!OXTProperListFetchRealAtIndex(p_list, i, r_reals[i]))
			return false;
	
	return true;
}

bool OXTProperListCreateWithArrayOfReal(const real64_t *p_reals, uindex_t p_size, OXTProperListRef &r_list)
{
	bool t_success;
	t_success = true;
	
	OXTAutoNumberRefArray t_numbers;
	
	if (t_success)
		t_success = t_numbers.New(p_size);
	
	for (uindex_t i = 0; t_success && i < p_size; i++)
		t_success = OXTNumberCreateWithReal(p_reals[i], t_numbers[i]);
	
	if (t_success)
		t_success = OXTProperListCreate((OXTValueRef*)*t_numbers, p_size, r_list);
	
	return t_success;
}

bool OXTProperListFetchAsArrayOfFloat(OXTProperListRef p_list, uindex_t p_size, float32_t *x_floats)
{
	if (p_size != OXTProperListGetLength(p_list))
		return false;
	
	for (uindex_t i = 0; i < p_size; i++)
		if (!OXTProperListFetchFloatAtIndex(p_list, i, x_floats[i]))
			return false;
	
	return true;
}

bool OXTProperListFetchAsArrayOfInteger(OXTProperListRef p_list, uindex_t p_size, integer_t *r_integers)
{
	if (p_size != OXTProperListGetLength(p_list))
		return false;
	
	for (uindex_t i = 0; i < p_size; i++)
		if (!OXTProperListFetchIntegerAtIndex(p_list, i, r_integers[i]))
			return false;
	
	return true;
}

bool OXTProperListToArrayOfFloat(OXTProperListRef p_list, uindex_t &r_count, float32_t *&r_values)
{
	bool t_success;
	t_success = true;
	
	uindex_t t_count;
	t_count = OXTProperListGetLength(p_list);
	
	float32_t *t_values;
	t_values = nil;
	
	if (t_success)
		t_success = OXTMemoryAllocateArray(t_count, t_values);
	
	if (t_success)
		t_success = OXTProperListFetchAsArrayOfFloat(p_list, t_count, t_values);
	
	if (t_success)
	{
		r_count = t_count;
		r_values = t_values;
	}
	else
		OXTMemoryDeleteArray(t_values);
	
	return t_success;
}

////////////////////////////////////////////////////////////////////////////////

inline OXTGPoint OXTGPointRelativeToAbsolute(const OXTGPoint &origin, const OXTGPoint &point)
{
	return OXTGPointMake(origin.x + point.x, origin.y + point.y);
}

inline OXTGPoint OXTGPointReflect(const OXTGPoint &origin, const OXTGPoint &point)
{
	return OXTGPointMake(origin.x - (point.x - origin.x), origin.y - (point.y - origin.y));
}

inline OXTGFloat OXTGAffineTransformGetEffectiveScale(const OXTGAffineTransform &p_transform)
{
	return OXTMax(OXTAbs(p_transform.a) + OXTAbs(p_transform.c), OXTAbs(p_transform.d) + OXTAbs(p_transform.b));
}

////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////

// Custom Types

bool OXTCanvasTypesInitialize();
void OXTCanvasTypesFinalize();

OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTCanvasRectangleTypeInfo;
OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTCanvasPointTypeInfo;
OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTCanvasColorTypeInfo;
OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTCanvasTransformTypeInfo;
OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTCanvasImageTypeInfo;
OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTCanvasPaintTypeInfo;
OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTCanvasSolidPaintTypeInfo;
OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTCanvasPatternTypeInfo;
OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTCanvasGradientTypeInfo;
OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTCanvasGradientStopTypeInfo;
OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTCanvasPathTypeInfo;
OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTCanvasEffectTypeInfo;
OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTCanvasFontTypeInfo;
OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTCanvasTypeInfo;

extern "C" OXT_DLLEXPORT_DEF OXTTypeInfoRef OXTCanvasRectangleTypeInfo(void) { return kOXTCanvasRectangleTypeInfo; }
extern "C" OXT_DLLEXPORT_DEF OXTTypeInfoRef OXTCanvasPointTypeInfo(void) { return kOXTCanvasPointTypeInfo; }
extern "C" OXT_DLLEXPORT_DEF OXTTypeInfoRef OXTCanvasColorTypeInfo(void) { return kOXTCanvasColorTypeInfo; }
extern "C" OXT_DLLEXPORT_DEF OXTTypeInfoRef OXTCanvasTransformTypeInfo(void) { return kOXTCanvasTransformTypeInfo; }
extern "C" OXT_DLLEXPORT_DEF OXTTypeInfoRef OXTCanvasImageTypeInfo(void) { return kOXTCanvasImageTypeInfo; }
extern "C" OXT_DLLEXPORT_DEF OXTTypeInfoRef OXTCanvasPaintTypeInfo(void) { return kOXTCanvasPaintTypeInfo; }
extern "C" OXT_DLLEXPORT_DEF OXTTypeInfoRef OXTCanvasSolidPaintTypeInfo(void) { return kOXTCanvasSolidPaintTypeInfo; }
extern "C" OXT_DLLEXPORT_DEF OXTTypeInfoRef OXTCanvasPatternTypeInfo(void) { return kOXTCanvasPatternTypeInfo; }
extern "C" OXT_DLLEXPORT_DEF OXTTypeInfoRef OXTCanvasGradientTypeInfo(void) { return kOXTCanvasGradientTypeInfo; }
extern "C" OXT_DLLEXPORT_DEF OXTTypeInfoRef OXTCanvasGradientStopTypeInfo(void) { return kOXTCanvasGradientStopTypeInfo; }
extern "C" OXT_DLLEXPORT_DEF OXTTypeInfoRef OXTCanvasPathTypeInfo(void) { return kOXTCanvasPathTypeInfo; }
extern "C" OXT_DLLEXPORT_DEF OXTTypeInfoRef OXTCanvasEffectTypeInfo(void) { return kOXTCanvasEffectTypeInfo; }
extern "C" OXT_DLLEXPORT_DEF OXTTypeInfoRef OXTCanvasFontTypeInfo(void) { return kOXTCanvasFontTypeInfo; }
extern "C" OXT_DLLEXPORT_DEF OXTTypeInfoRef OXTCanvasTypeInfo(void) { return kOXTCanvasTypeInfo; }


////////////////////////////////////////////////////////////////////////////////

// Error types

bool OXTCanvasErrorsInitialize();
void OXTCanvasErrorsFinalize();

OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTCanvasRectangleListFormatErrorTypeInfo;
OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTCanvasPointListFormatErrorTypeInfo;
OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTCanvasColorListFormatErrorTypeInfo;
OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTCanvasScaleListFormatErrorTypeInfo;
OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTCanvasTranslationListFormatErrorTypeInfo;
OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTCanvasSkewListFormatErrorTypeInfo;
OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTCanvasRadiiListFormatErrorTypeInfo;
OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTCanvasImageSizeListFormatErrorTypeInfo;

OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTCanvasTransformMatrixListFormatErrorTypeInfo;
OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTCanvasTransformDecomposeErrorTypeInfo;

OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTCanvasImageRepReferencedErrorTypeInfo;
OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTCanvasImageRepDataErrorTypeInfo;
OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTCanvasImageRepPixelsErrorTypeInfo;
OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTCanvasImageRepGetGeometryErrorTypeInfo;
OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTCanvasImageRepGetMetadataErrorTypeInfo;
OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTCanvasImageRepGetDensityErrorTypeInfo;
OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTCanvasImageRepLockErrorTypeInfo;

OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTCanvasGradientInvalidRampErrorTypeInfo;
OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTCanvasGradientStopRangeErrorTypeInfo;
OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTCanvasGradientStopOrderErrorTypeInfo;
OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTCanvasGradientTypeErrorTypeInfo;

OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTCanvasEffectInvalidPropertyErrorTypeInfo;
OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTCanvasEffectPropertyNotAvailableErrorTypeInfo;
OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTCanvasEffectPropertyInvalidValueErrorTypeInfo;

OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTCanvasPathPointListFormatErrorTypeInfo;
OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTCanvasSVGPathParseErrorTypeInfo;

////////////////////////////////////////////////////////////////////////////////

// Constant refs

OXTCanvasTransformRef kOXTCanvasIdentityTransform = nil;
OXTCanvasColorRef kOXTCanvasColorBlack = nil;
OXTCanvasFontRef kOXTCanvasFont12PtHelvetica = nil;
OXTCanvasPathRef kOXTCanvasEmptyPath = nil;

bool OXTCanvasConstantsInitialize();
void OXTCanvasConstantsFinalize();

////////////////////////////////////////////////////////////////////////////////

bool OXTCanvasBlendModeFromString(OXTStringRef p_string, OXTGBlendMode &r_blend_mode);
bool OXTCanvasBlendModeToString(OXTGBlendMode p_blend_mode, OXTStringRef &r_string);
bool OXTCanvasEffectTypeToString(OXTCanvasEffectType p_type, OXTStringRef &r_string);
bool OXTCanvasEffectPropertyToString(OXTCanvasEffectProperty p_property, OXTStringRef &r_string);
bool OXTCanvasEffectPropertyFromString(OXTStringRef p_string, OXTCanvasEffectProperty &r_property);
bool OXTCanvasEffectSourceToString(OXTCanvasEffectSource p_source, OXTStringRef &r_string);
bool OXTCanvasEffectSourceFromString(OXTStringRef p_string, OXTCanvasEffectSource &r_source);
bool OXTCanvasGradientTypeFromString(OXTStringRef p_string, OXTGGradientFunction &r_type);
bool OXTCanvasGradientTypeToString(OXTGGradientFunction p_type, OXTStringRef &r_string);
bool OXTCanvasFillRuleFromString(OXTStringRef p_string, OXTGFillRule &r_fill_rule);
bool OXTCanvasFillRuleToString(OXTGFillRule p_fill_rule, OXTStringRef &r_string);
bool OXTCanvasImageFilterFromString(OXTStringRef p_string, OXTGImageFilter &r_filter);
bool OXTCanvasImageFilterToString(OXTGImageFilter p_filter, OXTStringRef &r_string);
bool OXTCanvasJoinStyleToString(OXTGJoinStyle p_style, OXTStringRef &r_string);
bool OXTCanvasJoinStyleFromString(OXTStringRef p_string, OXTGJoinStyle &r_style);
bool OXTCanvasCapStyleToString(OXTGCapStyle p_style, OXTStringRef &r_string);
bool OXTCanvasCapStyleFromString(OXTStringRef p_string, OXTGCapStyle &r_style);

OXTCanvasFloat OXTCanvasColorGetRed(OXTCanvasColorRef color);
OXTCanvasFloat OXTCanvasColorGetGreen(OXTCanvasColorRef color);
OXTCanvasFloat OXTCanvasColorGetBlue(OXTCanvasColorRef color);
OXTCanvasFloat OXTCanvasColorGetAlpha(OXTCanvasColorRef color);

////////////////////////////////////////////////////////////////////////////////

static OXTNameRef s_blend_mode_map[kOXTGBlendModeCount];
static OXTNameRef s_transform_matrix_keys[9];
static OXTNameRef s_effect_type_map[_OXTCanvasEffectTypeCount];
static OXTNameRef s_effect_property_map[_OXTCanvasEffectPropertyCount];
static OXTNameRef s_effect_source_map[_OXTCanvasEffectSourceCount];
static OXTNameRef s_gradient_type_map[kOXTGGradientFunctionCount];
static OXTNameRef s_canvas_fillrule_map[kOXTGFillRuleCount];
static OXTNameRef s_image_filter_map[kOXTGImageFilterCount];
static OXTNameRef s_join_style_map[kOXTGJoinStyleCount];
static OXTNameRef s_cap_style_map[kOXTGCapStyleCount];

////////////////////////////////////////////////////////////////////////////////

bool OXTCanvasStringsInitialize();
void OXTCanvasStringsFinalize();

extern "C" bool com_livecode_canvas_Initialize()
{
	if (!OXTCanvasErrorsInitialize())
		return false;
	if (!OXTCanvasStringsInitialize())
		return false;
	if (!OXTCanvasTypesInitialize())
		return false;
	if (!OXTCanvasConstantsInitialize())
		return false;
    return true;
}

extern "C" void com_livecode_canvas_Finalize()
{
	OXTCanvasConstantsFinalize();
	OXTCanvasTypesFinalize();
	OXTCanvasStringsFinalize();
	OXTCanvasErrorsFinalize();
}

////////////////////////////////////////////////////////////////////////////////

OXTGColor OXTCanvasColorToOXTGColor(OXTCanvasColorRef p_color)
{
	__OXTCanvasColorImpl *t_color;
	t_color = OXTCanvasColorGet(p_color);
	return OXTGColorMakeRGBA(t_color->red, t_color->green, t_color->blue, t_color->alpha);
}

////////////////////////////////////////////////////////////////////////////////

// Rectangle

static void __OXTCanvasRectangleDestroy(OXTValueRef p_value)
{
	// no-op
}

static bool __OXTCanvasRectangleCopy(OXTValueRef p_value, bool p_release, OXTValueRef &r_copy)
{
	if (p_release)
		r_copy = p_value;
	else
		r_copy = OXTValueRetain(p_value);
	return true;
}

static bool __OXTCanvasRectangleEqual(OXTValueRef p_left, OXTValueRef p_right)
{
	if (p_left == p_right)
		return true;
	
	return OXTMemoryCompare(OXTValueGetExtraBytesPtr(p_left), OXTValueGetExtraBytesPtr(p_right), sizeof(__OXTCanvasRectangleImpl)) == 0;
}

static hash_t __OXTCanvasRectangleHash(OXTValueRef p_value)
{
	return OXTHashBytes(OXTValueGetExtraBytesPtr(p_value), sizeof(__OXTCanvasRectangleImpl));
}

static bool __OXTCanvasRectangleDescribe(OXTValueRef p_value, OXTStringRef &r_desc)
{
	OXTGRectangle t_rectangle;
	OXTCanvasRectangleGetOXTGRectangle (static_cast<OXTCanvasRectangleRef>(p_value), t_rectangle);

	return OXTStringFormat (r_desc, "<rectangle (%g, %g) - (%g, %g)>",
	                       double(t_rectangle.origin.x),
	                       double(t_rectangle.origin.y),
	                       double(t_rectangle.origin.x + t_rectangle.size.width),
	                       double(t_rectangle.origin.y + t_rectangle.size.height));
}

bool OXTCanvasRectangleCreateWithOXTGRectangle(const OXTGRectangle &p_rect, OXTCanvasRectangleRef &r_rectangle)
{
	bool t_success;
	t_success = true;
	
	OXTCanvasRectangleRef t_rectangle;
	t_rectangle = nil;
	
	if (t_success)
		t_success = OXTValueCreateCustom(kOXTCanvasRectangleTypeInfo, sizeof(__OXTCanvasRectangleImpl), t_rectangle);
	
	if (t_success)
	{
		*(OXTCanvasRectangleGet(t_rectangle)) = p_rect;
		t_success = OXTValueInter(t_rectangle, r_rectangle);
	}
	
	OXTValueRelease(t_rectangle);
	
	return t_success;
}

__OXTCanvasRectangleImpl *OXTCanvasRectangleGet(OXTCanvasRectangleRef p_rect)
{
	return (__OXTCanvasRectangleImpl*)OXTValueGetExtraBytesPtr(p_rect);
}

void OXTCanvasRectangleGetOXTGRectangle(OXTCanvasRectangleRef p_rect, OXTGRectangle &r_rect)
{
	r_rect = *OXTCanvasRectangleGet(p_rect);
}

//////////

bool OXTProperListToRectangle(OXTProperListRef p_list, OXTGRectangle &r_rectangle)
{
	bool t_success;
	t_success = true;
	
	real64_t t_rect[4];
	
	if (t_success)
		t_success = OXTProperListFetchAsArrayOfReal(p_list, 4, t_rect);
		
	if (t_success)
		r_rectangle = OXTGRectangleMake(t_rect[0], t_rect[1], t_rect[2] - t_rect[0], t_rect[3] - t_rect[1]);
	else
		OXTCanvasThrowError(kOXTCanvasRectangleListFormatErrorTypeInfo);
	
	return t_success;
}

// Constructors

OXT_DLLEXPORT_DEF
void OXTCanvasRectangleMakeWithLTRB(OXTCanvasFloat p_left, OXTCanvasFloat p_top, OXTCanvasFloat p_right, OXTCanvasFloat p_bottom, OXTCanvasRectangleRef &r_rect)
{
	OXTOrThrow(OXTCanvasRectangleCreateWithOXTGRectangle(OXTGRectangleMake(p_left, p_top, p_right - p_left, p_bottom - p_top), r_rect));
}

OXT_DLLEXPORT_DEF
void OXTCanvasRectangleMakeWithList(OXTProperListRef p_list, OXTCanvasRectangleRef &r_rect)
{
	OXTGRectangle t_rect;
	if (!OXTProperListToRectangle(p_list, t_rect))
		return;
	
	OXTOrThrow(OXTCanvasRectangleCreateWithOXTGRectangle(t_rect, r_rect));
}

// Properties

void OXTCanvasRectangleSetOXTGRectangle(const OXTGRectangle &p_rect, OXTCanvasRectangleRef &x_rect)
{
	OXTCanvasRectangleRef t_rect;
	if (!OXTCanvasRectangleCreateWithOXTGRectangle(p_rect, t_rect))
		return;
	
	OXTValueAssign(x_rect, t_rect);
	OXTValueRelease(t_rect);
}

OXT_DLLEXPORT_DEF
void OXTCanvasRectangleGetLeft(OXTCanvasRectangleRef p_rect, OXTCanvasFloat &r_left)
{
	OXTGRectangle t_rect;
	OXTCanvasRectangleGetOXTGRectangle(p_rect, t_rect);
	r_left = t_rect.origin.x;
}

OXT_DLLEXPORT_DEF
void OXTCanvasRectangleSetLeft(OXTCanvasFloat p_left, OXTCanvasRectangleRef &x_rect)
{
	OXTGRectangle t_rect;
	OXTCanvasRectangleGetOXTGRectangle(x_rect, t_rect);
	t_rect.origin.x = p_left;

	OXTCanvasRectangleSetOXTGRectangle(t_rect, x_rect);
}

OXT_DLLEXPORT_DEF
void OXTCanvasRectangleGetTop(OXTCanvasRectangleRef p_rect, OXTCanvasFloat &r_top)
{
	OXTGRectangle t_rect;
	OXTCanvasRectangleGetOXTGRectangle(p_rect, t_rect);
	r_top = t_rect.origin.y;
}

OXT_DLLEXPORT_DEF
void OXTCanvasRectangleSetTop(OXTCanvasFloat p_top, OXTCanvasRectangleRef &x_rect)
{
	OXTGRectangle t_rect;
	OXTCanvasRectangleGetOXTGRectangle(x_rect, t_rect);
	t_rect.origin.y = p_top;
	
	OXTCanvasRectangleSetOXTGRectangle(t_rect, x_rect);
}

OXT_DLLEXPORT_DEF
void OXTCanvasRectangleGetRight(OXTCanvasRectangleRef p_rect, OXTCanvasFloat &r_right)
{
	OXTGRectangle t_rect;
	OXTCanvasRectangleGetOXTGRectangle(p_rect, t_rect);
	r_right = t_rect.origin.x + t_rect.size.width;
}

OXT_DLLEXPORT_DEF
void OXTCanvasRectangleSetRight(OXTCanvasFloat p_right, OXTCanvasRectangleRef &x_rect)
{
	OXTGRectangle t_rect;
	OXTCanvasRectangleGetOXTGRectangle(x_rect, t_rect);
	t_rect.origin.x = p_right - t_rect.size.width;
	
	OXTCanvasRectangleSetOXTGRectangle(t_rect, x_rect);
}

OXT_DLLEXPORT_DEF
void OXTCanvasRectangleGetBottom(OXTCanvasRectangleRef p_rect, OXTCanvasFloat &r_bottom)
{
	OXTGRectangle t_rect;
	OXTCanvasRectangleGetOXTGRectangle(p_rect, t_rect);
	r_bottom = t_rect.origin.y + t_rect.size.height;
}

OXT_DLLEXPORT_DEF
void OXTCanvasRectangleSetBottom(OXTCanvasFloat p_bottom, OXTCanvasRectangleRef &x_rect)
{
	OXTGRectangle t_rect;
	OXTCanvasRectangleGetOXTGRectangle(x_rect, t_rect);
	t_rect.origin.y = p_bottom - t_rect.size.height;
	
	OXTCanvasRectangleSetOXTGRectangle(t_rect, x_rect);
}

OXT_DLLEXPORT_DEF
void OXTCanvasRectangleGetWidth(OXTCanvasRectangleRef p_rect, OXTCanvasFloat &r_width)
{
	OXTGRectangle t_rect;
	OXTCanvasRectangleGetOXTGRectangle(p_rect, t_rect);
	r_width = t_rect.size.width;
}

OXT_DLLEXPORT_DEF
void OXTCanvasRectangleSetWidth(OXTCanvasFloat p_width, OXTCanvasRectangleRef &x_rect)
{
	OXTGRectangle t_rect;
	OXTCanvasRectangleGetOXTGRectangle(x_rect, t_rect);
	t_rect.size.width = p_width;
	
	OXTCanvasRectangleSetOXTGRectangle(t_rect, x_rect);
}

OXT_DLLEXPORT_DEF
void OXTCanvasRectangleGetHeight(OXTCanvasRectangleRef p_rect, OXTCanvasFloat &r_height)
{
	OXTGRectangle t_rect;
	OXTCanvasRectangleGetOXTGRectangle(p_rect, t_rect);
	r_height = t_rect.size.height;
}

OXT_DLLEXPORT_DEF
void OXTCanvasRectangleSetHeight(OXTCanvasFloat p_height, OXTCanvasRectangleRef &x_rect)
{
	OXTGRectangle t_rect;
	OXTCanvasRectangleGetOXTGRectangle(x_rect, t_rect);
	t_rect.size.height = p_height;
	
	OXTCanvasRectangleSetOXTGRectangle(t_rect, x_rect);
}

////////////////////////////////////////////////////////////////////////////////

// Point

static void __OXTCanvasPointDestroy(OXTValueRef p_value)
{
	// no-op
}

static bool __OXTCanvasPointCopy(OXTValueRef p_value, bool p_release, OXTValueRef &r_copy)
{
	if (p_release)
		r_copy = p_value;
	else
		r_copy = OXTValueRetain(p_value);
	return true;
}

static bool __OXTCanvasPointEqual(OXTValueRef p_left, OXTValueRef p_right)
{
	if (p_left == p_right)
		return true;
	
	return OXTMemoryCompare(OXTValueGetExtraBytesPtr(p_left), OXTValueGetExtraBytesPtr(p_right), sizeof(__OXTCanvasPointImpl)) == 0;
}

static hash_t __OXTCanvasPointHash(OXTValueRef p_value)
{
	return OXTHashBytes(OXTValueGetExtraBytesPtr(p_value), sizeof(__OXTCanvasPointImpl));
}

static bool __OXTCanvasPointDescribe(OXTValueRef p_value, OXTStringRef &r_desc)
{
	OXTGPoint t_point;
	OXTCanvasPointGetOXTGPoint (static_cast<OXTCanvasPointRef>(p_value), t_point);

	return OXTStringFormat (r_desc, "(%g, %g)",
	                       double(t_point.x), double(t_point.y));
}

bool OXTCanvasPointCreateWithOXTGPoint(const OXTGPoint &p_point, OXTCanvasPointRef &r_point)
{
	bool t_success;
	t_success = true;
	
	OXTCanvasPointRef t_point;
	t_point = nil;
	
	if (t_success)
		t_success = OXTValueCreateCustom(kOXTCanvasPointTypeInfo, sizeof(__OXTCanvasPointImpl), t_point);
	
	if (t_success)
	{
		*OXTCanvasPointGet(t_point) = p_point;
		t_success = OXTValueInter(t_point, r_point);
	}
	
	OXTValueRelease(t_point);
	
	return t_success;
}

__OXTCanvasPointImpl *OXTCanvasPointGet(OXTCanvasPointRef p_point)
{
	return (__OXTCanvasPointImpl*)OXTValueGetExtraBytesPtr(p_point);
}

void OXTCanvasPointGetOXTGPoint(OXTCanvasPointRef p_point, OXTGPoint &r_point)
{
	r_point = *OXTCanvasPointGet(p_point);
}

//////////

bool OXTProperListToPoint(OXTProperListRef p_list, OXTGPoint &r_point)
{
	real64_t t_point[2];
	if (!OXTProperListFetchAsArrayOfReal(p_list, 2, t_point))
	{
		OXTCanvasThrowError(kOXTCanvasPointListFormatErrorTypeInfo);
		return false;
	}

	r_point = OXTGPointMake(t_point[0], t_point[1]);
	
	return true;
}

bool OXTProperListFromPoint(const OXTGPoint &p_point, OXTProperListRef &r_list)
{
	real64_t t_point[2];
	t_point[0] = p_point.x;
	t_point[1] = p_point.y;
	
	return OXTProperListCreateWithArrayOfReal(t_point, 2, r_list);
}

// Constructors

OXT_DLLEXPORT_DEF
void OXTCanvasPointMake(OXTCanvasFloat p_x, OXTCanvasFloat p_y, OXTCanvasPointRef &r_point)
{
	OXTOrThrow(OXTCanvasPointCreateWithOXTGPoint(OXTGPointMake(p_x, p_y), r_point));
}

OXT_DLLEXPORT_DEF
void OXTCanvasPointMakeWithList(OXTProperListRef p_list, OXTCanvasPointRef &r_point)
{
	OXTGPoint t_point;
	if (!OXTProperListToPoint(p_list, t_point))
		return;
	
	OXTOrThrow(OXTCanvasPointCreateWithOXTGPoint(t_point, r_point));
}

// Properties

void OXTCanvasPointSetOXTGPoint(const OXTGPoint &p_point, OXTCanvasPointRef &x_point)
{
	OXTCanvasPointRef t_point;
	if (!OXTCanvasPointCreateWithOXTGPoint(p_point, t_point))
		return;
	OXTValueAssign(x_point, t_point);
	OXTValueRelease(t_point);
}

OXT_DLLEXPORT_DEF
void OXTCanvasPointGetX(OXTCanvasPointRef p_point, OXTCanvasFloat &r_x)
{
	OXTGPoint t_point;
	OXTCanvasPointGetOXTGPoint(p_point, t_point);
	r_x = t_point.x;
}

OXT_DLLEXPORT_DEF
void OXTCanvasPointSetX(OXTCanvasFloat p_x, OXTCanvasPointRef &x_point)
{
	OXTGPoint t_point;
	OXTCanvasPointGetOXTGPoint(x_point, t_point);
	t_point.x = p_x;
	
	OXTCanvasPointSetOXTGPoint(t_point, x_point);
}

OXT_DLLEXPORT_DEF
void OXTCanvasPointGetY(OXTCanvasPointRef p_point, OXTCanvasFloat &r_y)
{
	OXTGPoint t_point;
	OXTCanvasPointGetOXTGPoint(p_point, t_point);
	r_y = t_point.y;
}

OXT_DLLEXPORT_DEF
void OXTCanvasPointSetY(OXTCanvasFloat p_y, OXTCanvasPointRef &x_point)
{
	OXTGPoint t_point;
	OXTCanvasPointGetOXTGPoint(x_point, t_point);
	t_point.y = p_y;
	
	OXTCanvasPointSetOXTGPoint(t_point, x_point);
}

////////////////////////////////////////////////////////////////////////////////

// Color

// OXTCanvasColorRef Type methods

static void __OXTCanvasColorDestroy(OXTValueRef p_value)
{
	// no-op
}

static bool __OXTCanvasColorCopy(OXTValueRef p_value, bool p_release, OXTValueRef &r_copy)
{
	if (p_release)
		r_copy = p_value;
	else
		r_copy = OXTValueRetain(p_value);
	return true;
}

static bool __OXTCanvasColorEqual(OXTValueRef p_left, OXTValueRef p_right)
{
	if (p_left == p_right)
		return true;
	
	return OXTMemoryCompare(OXTValueGetExtraBytesPtr(p_left), OXTValueGetExtraBytesPtr(p_right), sizeof(__OXTCanvasColorImpl)) == 0;
}

static hash_t __OXTCanvasColorHash(OXTValueRef p_value)
{
	return OXTHashBytes(OXTValueGetExtraBytesPtr(p_value), sizeof(__OXTCanvasColorImpl));
}

static bool __OXTCanvasColorDescribe(OXTValueRef p_value, OXTStringRef &r_desc)
{
	OXTCanvasColorRef t_color = static_cast<OXTCanvasColorRef>(p_value);

	if (1 <= OXTCanvasColorGetAlpha (t_color)) /* Opaque case */
		return OXTStringFormat (r_desc, "<color: %g, %g, %g>",
		                       double(OXTCanvasColorGetRed (t_color)),
		                       double(OXTCanvasColorGetGreen (t_color)),
		                       double(OXTCanvasColorGetBlue (t_color)));
	else
		return OXTStringFormat (r_desc, "<color: %g, %g, %g, %g>",
		                       double(OXTCanvasColorGetRed (t_color)),
		                       double(OXTCanvasColorGetGreen (t_color)),
		                       double(OXTCanvasColorGetBlue (t_color)),
		                       double(OXTCanvasColorGetAlpha (t_color)));
}

//////////

bool OXTCanvasColorCreate(const __OXTCanvasColorImpl &p_color, OXTCanvasColorRef &r_color)
{
	bool t_success;
	
	OXTCanvasColorRef t_color;
	t_color = nil;
	
	t_success = OXTValueCreateCustom(kOXTCanvasColorTypeInfo, sizeof(__OXTCanvasColorImpl), t_color);
	
	if (t_success)
	{
		*OXTCanvasColorGet(t_color) = p_color;
		t_success = OXTValueInterAndRelease(t_color, r_color);
        if (!t_success)
            OXTValueRelease(t_color);
	}
	return t_success;
}

__OXTCanvasColorImpl *OXTCanvasColorGet(OXTCanvasColorRef p_color)
{
	return (__OXTCanvasColorImpl*)OXTValueGetExtraBytesPtr(p_color);
}

static inline __OXTCanvasColorImpl OXTCanvasColorImplMake(OXTCanvasFloat p_red, OXTCanvasFloat p_green, OXTCanvasFloat p_blue, OXTCanvasFloat p_alpha)
{
	__OXTCanvasColorImpl t_color;
	t_color.red = p_red;
	t_color.green = p_green;
	t_color.blue = p_blue;
	t_color.alpha = p_alpha;
	
	return t_color;
}

bool OXTCanvasColorCreateWithRGBA(OXTCanvasFloat p_red, OXTCanvasFloat p_green, OXTCanvasFloat p_blue, OXTCanvasFloat p_alpha, OXTCanvasColorRef &r_color)
{
	return OXTCanvasColorCreate(OXTCanvasColorImplMake(p_red, p_green, p_blue, p_alpha), r_color);
}

OXTCanvasFloat OXTCanvasColorGetRed(OXTCanvasColorRef color)
{
	return OXTCanvasColorGet(color)->red;
}

OXTCanvasFloat OXTCanvasColorGetGreen(OXTCanvasColorRef color)
{
	return OXTCanvasColorGet(color)->green;
}

OXTCanvasFloat OXTCanvasColorGetBlue(OXTCanvasColorRef color)
{
	return OXTCanvasColorGet(color)->blue;
}

OXTCanvasFloat OXTCanvasColorGetAlpha(OXTCanvasColorRef color)
{
	return OXTCanvasColorGet(color)->alpha;
}

bool OXTProperListToRGBA(OXTProperListRef p_list, OXTCanvasFloat &r_red, OXTCanvasFloat &r_green, OXTCanvasFloat &r_blue, OXTCanvasFloat &r_alpha)
{
	bool t_success;
	t_success = true;
	
	uindex_t t_length;
	t_length = OXTProperListGetLength(p_list);
	
	real64_t t_rgba[4];
	
	if (t_success)
		t_success = t_length == 3 || t_length == 4;
	
	if (t_success)
		t_success = OXTProperListFetchAsArrayOfReal(p_list, t_length, t_rgba);
	
	if (t_success)
	{
		if (t_length == 3)
			t_rgba[3] = 1.0; // set default alpha value of 1.0
	}
	
	if (t_success)
	{
		r_red = t_rgba[0];
		r_green = t_rgba[1];
		r_blue = t_rgba[2];
		r_alpha = t_rgba[3];
	}
	else
		OXTCanvasThrowError(kOXTCanvasColorListFormatErrorTypeInfo);
	
	return t_success;
}

// Constructors

OXT_DLLEXPORT_DEF
void OXTCanvasColorMakeRGBA(OXTCanvasFloat p_red, OXTCanvasFloat p_green, OXTCanvasFloat p_blue, OXTCanvasFloat p_alpha, OXTCanvasColorRef &r_color)
{
	OXTOrThrow(OXTCanvasColorCreate(OXTCanvasColorImplMake(p_red, p_blue, p_green, p_alpha), r_color));
}

OXT_DLLEXPORT_DEF
void OXTCanvasColorMakeWithList(OXTProperListRef p_color, OXTCanvasColorRef &r_color)
{
	OXTCanvasFloat t_red, t_green, t_blue, t_alpha;
	if (!OXTProperListToRGBA(p_color, t_red, t_green, t_blue, t_alpha))
		return;
	
	OXTOrThrow(OXTCanvasColorCreateWithRGBA(t_red, t_green, t_blue, t_alpha, r_color));
}

//////////

// Properties

void OXTCanvasColorSet(const __OXTCanvasColorImpl &p_color, OXTCanvasColorRef &x_color)
{
	OXTCanvasColorRef t_color;
	if (!OXTCanvasColorCreate(p_color, t_color))
		return;
	OXTValueAssign(x_color, t_color);
	OXTValueRelease(t_color);
}

OXT_DLLEXPORT_DEF
void OXTCanvasColorGetRed(OXTCanvasColorRef p_color, OXTCanvasFloat &r_red)
{
	r_red = OXTCanvasColorGetRed(p_color);
}

OXT_DLLEXPORT_DEF
void OXTCanvasColorSetRed(OXTCanvasFloat p_red, OXTCanvasColorRef &x_color)
{
	__OXTCanvasColorImpl t_color;
	t_color = *OXTCanvasColorGet(x_color);
	
	if (t_color.red == p_red)
		return;
	
	t_color.red = p_red;
	OXTCanvasColorSet(t_color, x_color);
}

OXT_DLLEXPORT_DEF
void OXTCanvasColorGetGreen(OXTCanvasColorRef p_color, OXTCanvasFloat &r_green)
{
	r_green = OXTCanvasColorGetGreen(p_color);
}

OXT_DLLEXPORT_DEF
void OXTCanvasColorSetGreen(OXTCanvasFloat p_green, OXTCanvasColorRef &x_color)
{
	__OXTCanvasColorImpl t_color;
	t_color = *OXTCanvasColorGet(x_color);
	
	if (t_color.green == p_green)
		return;
	
	t_color.green = p_green;
	OXTCanvasColorSet(t_color, x_color);
}

OXT_DLLEXPORT_DEF
void OXTCanvasColorGetBlue(OXTCanvasColorRef p_color, OXTCanvasFloat &r_blue)
{
	r_blue = OXTCanvasColorGetBlue(p_color);
}

OXT_DLLEXPORT_DEF
void OXTCanvasColorSetBlue(OXTCanvasFloat p_blue, OXTCanvasColorRef &x_color)
{
	__OXTCanvasColorImpl t_color;
	t_color = *OXTCanvasColorGet(x_color);
	
	if (t_color.blue == p_blue)
		return;
	
	t_color.blue = p_blue;
	OXTCanvasColorSet(t_color, x_color);
}

OXT_DLLEXPORT_DEF
void OXTCanvasColorGetAlpha(OXTCanvasColorRef p_color, OXTCanvasFloat &r_alpha)
{
	r_alpha = OXTCanvasColorGetAlpha(p_color);
}

OXT_DLLEXPORT_DEF
void OXTCanvasColorSetAlpha(OXTCanvasFloat p_alpha, OXTCanvasColorRef &x_color)
{
	__OXTCanvasColorImpl t_color;
	t_color = *OXTCanvasColorGet(x_color);
	
	if (t_color.alpha == p_alpha)
		return;
	
	t_color.alpha = p_alpha;
	OXTCanvasColorSet(t_color, x_color);
}

////////////////////////////////////////////////////////////////////////////////

// Transform

// OXTCanvasColorRef Type methods

static void __OXTCanvasTransformDestroy(OXTValueRef p_value)
{
	// no-op
}

static bool __OXTCanvasTransformCopy(OXTValueRef p_value, bool p_release, OXTValueRef &r_copy)
{
	if (p_release)
		r_copy = p_value;
	else
		r_copy = OXTValueRetain(p_value);
	return true;
}

static bool __OXTCanvasTransformEqual(OXTValueRef p_left, OXTValueRef p_right)
{
	if (p_left == p_right)
		return true;
	
	return OXTMemoryCompare(OXTValueGetExtraBytesPtr(p_left), OXTValueGetExtraBytesPtr(p_right), sizeof(__OXTCanvasTransformImpl)) == 0;
}

static hash_t __OXTCanvasTransformHash(OXTValueRef p_value)
{
	return OXTHashBytes(OXTValueGetExtraBytesPtr(p_value), sizeof(__OXTCanvasTransformImpl));
}

static bool __OXTCanvasTransformDescribe(OXTValueRef p_value, OXTStringRef &r_desc)
{
	const __OXTCanvasTransformImpl *t_transform;
	t_transform = OXTCanvasTransformGet(static_cast<OXTCanvasTransformRef>(p_value));

	return OXTStringFormat (r_desc, "<transform: %g, %g, %g, %g, %g, %g>",
	                       double(t_transform->a), double(t_transform->b),
	                       double(t_transform->c), double(t_transform->d),
	                       double(t_transform->tx), double(t_transform->ty));
}

//////////

bool OXTCanvasTransformCreateWithOXTGAffineTransform(const OXTGAffineTransform &p_transform, OXTCanvasTransformRef &r_transform)
{
	bool t_success;
	
	OXTCanvasTransformRef t_transform;
	t_transform = nil;
	
	t_success = OXTValueCreateCustom(kOXTCanvasTransformTypeInfo, sizeof(__OXTCanvasTransformImpl), t_transform);
	
	if (t_success)
	{
		*OXTCanvasTransformGet(t_transform) = p_transform;
		t_success = OXTValueInter(t_transform, r_transform);
	}
	
	OXTValueRelease(t_transform);
	
	return t_success;
}

__OXTCanvasTransformImpl *OXTCanvasTransformGet(OXTCanvasTransformRef p_transform)
{
	return (__OXTCanvasTransformImpl*)OXTValueGetExtraBytesPtr(p_transform);
}

//////////

// special case for scale parameters, which may have one or two values
bool OXTProperListToScale(OXTProperListRef p_list, OXTGPoint &r_scale)
{
	bool t_success;
	t_success = true;
	
	uindex_t t_length;
	t_length = OXTProperListGetLength(p_list);
	
	real64_t t_scale[2];
	
	if (t_success)
		t_success = t_length == 1 || t_length == 2;
	
	if (t_success)
		t_success = OXTProperListFetchAsArrayOfReal(p_list, t_length, t_scale);
	
	if (t_success)
	{
		if (t_length == 1)
			t_scale[1] = t_scale[0];
		r_scale = OXTGPointMake(t_scale[0], t_scale[1]);
	}
	else
		OXTCanvasThrowError(kOXTCanvasScaleListFormatErrorTypeInfo);
	
	return t_success;
}

bool OXTProperListToSkew(OXTProperListRef p_list, OXTGPoint &r_skew)
{
	bool t_success;
	
	real64_t t_skew[2];
	
	t_success = OXTProperListFetchAsArrayOfReal(p_list, 2, t_skew);
	
	if (t_success)
		r_skew = OXTGPointMake(t_skew[0], t_skew[1]);
	else
		OXTCanvasThrowError(kOXTCanvasSkewListFormatErrorTypeInfo);
	
	return t_success;
}

bool OXTProperListToTranslation(OXTProperListRef p_list, OXTGPoint &r_translation)
{
	bool t_success;
	
	real64_t t_translation[2];
	
	t_success = OXTProperListFetchAsArrayOfReal(p_list, 2, t_translation);
	
	if (t_success)
		r_translation = OXTGPointMake(t_translation[0], t_translation[1]);
	else
		OXTCanvasThrowError(kOXTCanvasTranslationListFormatErrorTypeInfo);
	
	return t_success;
}

bool OXTProperListToTransform(OXTProperListRef p_list, OXTGAffineTransform &r_transform)
{
	bool t_success;
	
	real64_t t_matrix[6];
	
	t_success = OXTProperListFetchAsArrayOfReal(p_list, 6, t_matrix);
	
	if (t_success)
		r_transform = OXTGAffineTransformMake(t_matrix[0], t_matrix[1], t_matrix[2], t_matrix[3], t_matrix[4], t_matrix[5]);
	else
		OXTCanvasThrowError(kOXTCanvasTransformMatrixListFormatErrorTypeInfo);
	
	return t_success;
}

bool OXTProperListFromTransform(const OXTGAffineTransform &p_transform, OXTProperListRef &r_list)
{
	real64_t t_matrix[6];
	t_matrix[0] = p_transform.a;
	t_matrix[1] = p_transform.b;
	t_matrix[2] = p_transform.c;
	t_matrix[3] = p_transform.d;
	t_matrix[4] = p_transform.tx;
	t_matrix[5] = p_transform.ty;
	
	return OXTProperListCreateWithArrayOfReal(t_matrix, 6, r_list);
}

// Constructors

void OXTCanvasTransformMake(const OXTGAffineTransform &p_transform, OXTCanvasTransformRef &r_transform)
{
	OXTOrThrow(OXTCanvasTransformCreateWithOXTGAffineTransform(p_transform, r_transform));
}

OXT_DLLEXPORT_DEF
void OXTCanvasTransformMakeIdentity(OXTCanvasTransformRef &r_transform)
{
	r_transform = OXTValueRetain(kOXTCanvasIdentityTransform);
}

OXT_DLLEXPORT_DEF
void OXTCanvasTransformMakeScale(OXTCanvasFloat p_xscale, OXTCanvasFloat p_yscale, OXTCanvasTransformRef &r_transform)
{
	OXTCanvasTransformMake(OXTGAffineTransformMakeScale(p_xscale, p_yscale), r_transform);
}

OXT_DLLEXPORT_DEF
void OXTCanvasTransformMakeScaleWithList(OXTProperListRef p_scale, OXTCanvasTransformRef &r_transform)
{
	OXTGPoint t_scale;
	if (!OXTProperListToScale(p_scale, t_scale))
		return;
	
	OXTCanvasTransformMakeScale(t_scale.x, t_scale.y, r_transform);
}

OXT_DLLEXPORT_DEF
void OXTCanvasTransformMakeRotation(OXTCanvasFloat p_angle, OXTCanvasTransformRef &r_transform)
{
	OXTCanvasTransformMake(OXTGAffineTransformMakeRotation(OXTCanvasAngleToDegrees(p_angle)), r_transform);
}

OXT_DLLEXPORT_DEF
void OXTCanvasTransformMakeTranslation(OXTCanvasFloat p_x, OXTCanvasFloat p_y, OXTCanvasTransformRef &r_transform)
{
	OXTCanvasTransformMake(OXTGAffineTransformMakeTranslation(p_x, p_y), r_transform);
}

OXT_DLLEXPORT_DEF
void OXTCanvasTransformMakeTranslationWithList(OXTProperListRef p_translation, OXTCanvasTransformRef &r_transform)
{
	OXTGPoint t_translation;
	if (!OXTProperListToTranslation(p_translation, t_translation))
		return;
	
	OXTCanvasTransformMakeTranslation(t_translation.x, t_translation.y, r_transform);
}

OXT_DLLEXPORT_DEF
void OXTCanvasTransformMakeSkew(OXTCanvasFloat p_x, OXTCanvasFloat p_y, OXTCanvasTransformRef &r_transform)
{
	OXTCanvasTransformMake(OXTGAffineTransformMakeSkew(p_x, p_y), r_transform);
}

OXT_DLLEXPORT_DEF
void OXTCanvasTransformMakeSkewWithList(OXTProperListRef p_skew, OXTCanvasTransformRef &r_transform)
{
	OXTGPoint t_skew;
	if (!OXTProperListToSkew(p_skew, t_skew))
		return;
	
	OXTCanvasTransformMakeSkew(t_skew.x, t_skew.y, r_transform);
}

OXT_DLLEXPORT_DEF
void OXTCanvasTransformMakeWithMatrixValues(OXTCanvasFloat p_a, OXTCanvasFloat p_b, OXTCanvasFloat p_c, OXTCanvasFloat p_d, OXTCanvasFloat p_tx, OXTCanvasFloat p_ty, OXTCanvasTransformRef &r_transform)
{
	OXTCanvasTransformMake(OXTGAffineTransformMake(p_a, p_b, p_c, p_d, p_tx, p_ty), r_transform);
}

OXT_DLLEXPORT_DEF
void OXTCanvasTransformMakeWithMatrixAsList(OXTProperListRef p_matrix, OXTCanvasTransformRef &r_transform)
{
	OXTGAffineTransform t_transform;
	if (!OXTProperListToTransform(p_matrix, t_transform))
		return;
	
	OXTCanvasTransformMake(t_transform, r_transform);
}

//////////

// Properties

void OXTCanvasTransformSetOXTGAffineTransform(const OXTGAffineTransform &p_transform, OXTCanvasTransformRef &x_transform)
{
	OXTCanvasTransformRef t_transform;
	if (!OXTCanvasTransformCreateWithOXTGAffineTransform(p_transform, t_transform))
		return;
	OXTValueAssign(x_transform, t_transform);
	OXTValueRelease(t_transform);
}

OXT_DLLEXPORT_DEF
void OXTCanvasTransformGetMatrixAsList(OXTCanvasTransformRef p_transform, OXTProperListRef &r_matrix)
{
	OXTOrThrow(OXTProperListFromTransform(*OXTCanvasTransformGet(p_transform), r_matrix));
}

OXT_DLLEXPORT_DEF
void OXTCanvasTransformSetMatrixAsList(OXTProperListRef p_matrix, OXTCanvasTransformRef &x_transform)
{
	OXTGAffineTransform t_transform;
	if (!OXTProperListToTransform(p_matrix, t_transform))
		return;
	
	OXTCanvasTransformSetOXTGAffineTransform(t_transform, x_transform);
}

OXT_DLLEXPORT_DEF
void OXTCanvasTransformGetInverse(OXTCanvasTransformRef p_transform, OXTCanvasTransformRef &r_transform)
{
	OXTCanvasTransformMake(OXTGAffineTransformInvert(*OXTCanvasTransformGet(p_transform)), r_transform);
}

// T = Ttranslate * Trotate * Tskew * Tscale

OXTGAffineTransform OXTCanvasTransformCompose(const OXTGPoint &p_scale, OXTCanvasFloat p_rotation, const OXTGPoint &p_skew, const OXTGPoint &p_translation)
{
	OXTGAffineTransform t_transform;
	t_transform = OXTGAffineTransformMakeScale(p_scale.x, p_scale.y);
	t_transform = OXTGAffineTransformPreSkew(t_transform, p_skew.x, p_skew.y);
	t_transform = OXTGAffineTransformPreRotate(t_transform, OXTCanvasAngleFromRadians(p_rotation));
	t_transform = OXTGAffineTransformPreTranslate(t_transform, p_translation.x, p_translation.y);
	
	return t_transform;
}

bool OXTCanvasTransformDecompose(const OXTGAffineTransform &p_transform, OXTGPoint &r_scale, OXTCanvasFloat &r_rotation, OXTGPoint &r_skew, OXTGPoint &r_translation)
{
	OXTGAffineTransform t_transform;
	t_transform = p_transform;
	
	OXTGPoint t_scale, t_skew, t_translation;
	OXTCanvasFloat t_rotation;

	// Remove translation component.
	t_translation = OXTGPointMake(t_transform.tx, t_transform.ty);
	t_transform.tx = t_transform.ty = 0;
	
	// Calculate rotation of transformed unit vector
	OXTGPoint t_point;
	t_point = OXTGPointApplyAffineTransform(OXTGPointMake(1, 0), t_transform);
	
	t_rotation = atan2f(t_point.y, t_point.x);
	
	// remove rotation component from transform by applying rotation in the opposite direction
	t_transform = OXTGAffineTransformPreRotate(t_transform, OXTCanvasAngleFromRadians(-t_rotation));
	
	if (t_transform.a == 0 || t_transform.d == 0)
		return false;
	
	// scale and skew can now be obtained directly from the transform
	t_scale = OXTGPointMake(t_transform.a, t_transform.d);
	t_skew = OXTGPointMake(t_transform.c / t_transform.d, t_transform.b / t_transform.a);
	
	r_scale = t_scale;
	r_rotation = t_rotation;
	r_skew = t_skew;
	r_translation = t_translation;
	
	return true;
}

OXT_DLLEXPORT_DEF
void OXTCanvasTransformGetScaleAsList(OXTCanvasTransformRef p_transform, OXTProperListRef &r_scale)
{
	OXTGPoint t_scale, t_skew, t_translation;
	OXTCanvasFloat t_rotation;
	
	if (!OXTCanvasTransformDecompose(*OXTCanvasTransformGet(p_transform), t_scale, t_rotation, t_skew, t_translation))
	{
		OXTCanvasThrowError(kOXTCanvasTransformDecomposeErrorTypeInfo);
		return;
	}
	
	OXTOrThrow(OXTProperListFromPoint(t_scale, r_scale));
}

OXT_DLLEXPORT_DEF
void OXTCanvasTransformSetScaleAsList(OXTProperListRef p_scale, OXTCanvasTransformRef &x_transform)
{
	OXTGPoint t_scale, t_skew, t_translation;
	OXTCanvasFloat t_rotation;
	
	if (!OXTCanvasTransformDecompose(*OXTCanvasTransformGet(x_transform), t_scale, t_rotation, t_skew, t_translation))
	{
		OXTCanvasThrowError(kOXTCanvasTransformDecomposeErrorTypeInfo);
		return;
	}
	
	if (!OXTProperListToScale(p_scale, t_scale))
		return;
		
	OXTCanvasTransformSetOXTGAffineTransform(OXTCanvasTransformCompose(t_scale, t_rotation, t_skew, t_translation), x_transform);
}

OXT_DLLEXPORT_DEF
void OXTCanvasTransformGetRotation(OXTCanvasTransformRef p_transform, OXTCanvasFloat &r_rotation)
{
	OXTGPoint t_scale, t_skew, t_translation;
	OXTCanvasFloat t_rotation;
	
	if (!OXTCanvasTransformDecompose(*OXTCanvasTransformGet(p_transform), t_scale, t_rotation, t_skew, t_translation))
	{
		OXTCanvasThrowError(kOXTCanvasTransformDecomposeErrorTypeInfo);
		return;
	}
	r_rotation = OXTCanvasAngleFromRadians(t_rotation);
}

OXT_DLLEXPORT_DEF
void OXTCanvasTransformSetRotation(OXTCanvasFloat p_rotation, OXTCanvasTransformRef &x_transform)
{
	OXTGPoint t_scale, t_skew, t_translation;
	OXTCanvasFloat t_rotation;
	
	if (!OXTCanvasTransformDecompose(*OXTCanvasTransformGet(x_transform), t_scale, t_rotation, t_skew, t_translation))
	{
		OXTCanvasThrowError(kOXTCanvasTransformDecomposeErrorTypeInfo);
		return;
	}
	
	OXTCanvasTransformSetOXTGAffineTransform(OXTCanvasTransformCompose(t_scale, OXTCanvasAngleToRadians(p_rotation), t_skew, t_translation), x_transform);
}

OXT_DLLEXPORT_DEF
void OXTCanvasTransformGetSkewAsList(OXTCanvasTransformRef p_transform, OXTProperListRef &r_skew)
{
	OXTGPoint t_scale, t_skew, t_translation;
	OXTCanvasFloat t_rotation;
	
	if (!OXTCanvasTransformDecompose(*OXTCanvasTransformGet(p_transform), t_scale, t_rotation, t_skew, t_translation))
	{
		OXTCanvasThrowError(kOXTCanvasTransformDecomposeErrorTypeInfo);
		return;
	}
	
	OXTOrThrow(OXTProperListFromPoint(t_skew, r_skew));
}

OXT_DLLEXPORT_DEF
void OXTCanvasTransformSetSkewAsList(OXTProperListRef p_skew, OXTCanvasTransformRef &x_transform)
{
	OXTGPoint t_scale, t_skew, t_translation;
	OXTCanvasFloat t_rotation;
	
	if (!OXTCanvasTransformDecompose(*OXTCanvasTransformGet(x_transform), t_scale, t_rotation, t_skew, t_translation))
	{
		OXTCanvasThrowError(kOXTCanvasTransformDecomposeErrorTypeInfo);
		return;
	}
	
	if (!OXTProperListToSkew(p_skew, t_skew))
		return;
	
	OXTCanvasTransformSetOXTGAffineTransform(OXTCanvasTransformCompose(t_scale, t_rotation, t_skew, t_translation), x_transform);
}

OXT_DLLEXPORT_DEF
void OXTCanvasTransformGetTranslationAsList(OXTCanvasTransformRef p_transform, OXTProperListRef &r_translation)
{
	OXTGPoint t_scale, t_skew, t_translation;
	OXTCanvasFloat t_rotation;
	
	if (!OXTCanvasTransformDecompose(*OXTCanvasTransformGet(p_transform), t_scale, t_rotation, t_skew, t_translation))
	{
		OXTCanvasThrowError(kOXTCanvasTransformDecomposeErrorTypeInfo);
		return;
	}
	
	OXTOrThrow(OXTProperListFromPoint(t_translation, r_translation));
}

OXT_DLLEXPORT_DEF
void OXTCanvasTransformSetTranslationAsList(OXTProperListRef p_translation, OXTCanvasTransformRef &x_transform)
{
	OXTGPoint t_scale, t_skew, t_translation;
	OXTCanvasFloat t_rotation;
	
	if (!OXTCanvasTransformDecompose(*OXTCanvasTransformGet(x_transform), t_scale, t_rotation, t_skew, t_translation))
	{
		OXTCanvasThrowError(kOXTCanvasTransformDecomposeErrorTypeInfo);
		return;
	}
	
	if (!OXTProperListToTranslation(p_translation, t_translation))
		return;
	
	OXTCanvasTransformSetOXTGAffineTransform(OXTCanvasTransformCompose(t_scale, t_rotation, t_skew, t_translation), x_transform);
}

//////////

// Operations

void OXTCanvasTransformConcat(OXTCanvasTransformRef &x_transform, const OXTGAffineTransform &p_transform)
{
	OXTCanvasTransformSetOXTGAffineTransform(OXTGAffineTransformConcat(*OXTCanvasTransformGet(x_transform), p_transform), x_transform);
}

OXT_DLLEXPORT_DEF
void OXTCanvasTransformConcat(OXTCanvasTransformRef &x_transform, OXTCanvasTransformRef p_transform)
{
	OXTCanvasTransformConcat(x_transform, *OXTCanvasTransformGet(p_transform));
}

OXT_DLLEXPORT_DEF
void OXTCanvasTransformScale(OXTCanvasTransformRef &x_transform, OXTCanvasFloat p_x_scale, OXTCanvasFloat p_y_scale)
{
	OXTCanvasTransformConcat(x_transform, OXTGAffineTransformMakeScale(p_x_scale, p_y_scale));
}

OXT_DLLEXPORT_DEF
void OXTCanvasTransformScaleWithList(OXTCanvasTransformRef &x_transform, OXTProperListRef p_scale)
{
	OXTGPoint t_scale;
	if (!OXTProperListToScale(p_scale, t_scale))
		return;
	
	OXTCanvasTransformScale(x_transform, t_scale.x, t_scale.y);
}

OXT_DLLEXPORT_DEF
void OXTCanvasTransformRotate(OXTCanvasTransformRef &x_transform, OXTCanvasFloat p_rotation)
{
	OXTCanvasTransformConcat(x_transform, OXTGAffineTransformMakeRotation(OXTCanvasAngleToDegrees(p_rotation)));
}

OXT_DLLEXPORT_DEF
void OXTCanvasTransformTranslate(OXTCanvasTransformRef &x_transform, OXTCanvasFloat p_dx, OXTCanvasFloat p_dy)
{
	OXTCanvasTransformConcat(x_transform, OXTGAffineTransformMakeTranslation(p_dx, p_dy));
}

OXT_DLLEXPORT_DEF
void OXTCanvasTransformTranslateWithList(OXTCanvasTransformRef &x_transform, OXTProperListRef p_translation)
{
	OXTGPoint t_translation;
	if (!OXTProperListToTranslation(p_translation, t_translation))
		return;
	
	OXTCanvasTransformTranslate(x_transform, t_translation.x, t_translation.y);
}

OXT_DLLEXPORT_DEF
void OXTCanvasTransformSkew(OXTCanvasTransformRef &x_transform, OXTCanvasFloat p_xskew, OXTCanvasFloat p_yskew)
{
	OXTCanvasTransformConcat(x_transform, OXTGAffineTransformMakeSkew(p_xskew, p_yskew));
}

OXT_DLLEXPORT_DEF
void OXTCanvasTransformSkewWithList(OXTCanvasTransformRef &x_transform, OXTProperListRef p_skew)
{
	OXTGPoint t_skew;
	if (!OXTProperListToSkew(p_skew, t_skew))
		return;
	
	OXTCanvasTransformSkew(x_transform, t_skew.x, t_skew.y);
}

OXT_DLLEXPORT_DEF
void OXTCanvasTransformMultiply(OXTCanvasTransformRef p_left, OXTCanvasTransformRef p_right, OXTCanvasTransformRef &r_transform)
{
	OXTGAffineTransform t_transform;
	t_transform = OXTGAffineTransformConcat(*OXTCanvasTransformGet(p_left), *OXTCanvasTransformGet(p_right));
	
	OXTCanvasTransformMake(t_transform, r_transform);
}

////////////////////////////////////////////////////////////////////////////////

// Image

static void __OXTCanvasImageDestroy(OXTValueRef p_image)
{
	OXTImageRepRelease(OXTCanvasImageGetImageRep((OXTCanvasImageRef) p_image));
}

static bool __OXTCanvasImageCopy(OXTValueRef p_image, bool p_release, OXTValueRef &r_copy)
{
	if (p_release)
		r_copy = p_image;
	else
		r_copy = OXTValueRetain(p_image);
	
	return true;
}

static bool __OXTCanvasImageEqual(OXTValueRef p_left, OXTValueRef p_right)
{
	if (p_left == p_right)
		return true;
	
	return OXTMemoryCompare(OXTValueGetExtraBytesPtr(p_left), OXTValueGetExtraBytesPtr(p_right), sizeof(__OXTCanvasImageImpl)) == 0;
}

static hash_t __OXTCanvasImageHash(OXTValueRef p_value)
{
	return OXTHashBytes(OXTValueGetExtraBytesPtr(p_value), sizeof(__OXTCanvasImageImpl));
}

static bool __OXTCanvasImageDescribe(OXTValueRef p_value, OXTStringRef &r_desc)
{
	OXTCanvasImageRef t_image = static_cast<OXTCanvasImageRef>(p_value);

	uint32_t t_width, t_height;
	if (!OXTImageRepGetGeometry(OXTCanvasImageGetImageRep (t_image),
	                           t_width, t_height))
		return OXTStringCopy (OXTSTR("<image>"), r_desc);

	return OXTStringFormat(r_desc, "<image %ux%u>", t_width, t_height);
}

bool OXTCanvasImageCreateWithImageRep(OXTImageRep *p_image, OXTCanvasImageRef &r_image)
{
	bool t_success;
	t_success = true;
	
	OXTCanvasImageRef t_image;
	t_image = nil;
	
	if (t_success)
		t_success = OXTValueCreateCustom(kOXTCanvasImageTypeInfo, sizeof(__OXTCanvasImageImpl), t_image);
	
	if (t_success)
	{
		*OXTCanvasImageGet(t_image) = OXTImageRepRetain(p_image);
		t_success = OXTValueInter(t_image, r_image);
	}
	
	OXTValueRelease(t_image);
	
	return t_success;
}

__OXTCanvasImageImpl *OXTCanvasImageGet(OXTCanvasImageRef p_image)
{
	return (__OXTCanvasImageImpl*)OXTValueGetExtraBytesPtr(p_image);
}

OXTImageRep *OXTCanvasImageGetImageRep(OXTCanvasImageRef p_image)
{
	return *OXTCanvasImageGet(p_image);
}

// Constructors

void OXTCanvasImageMake(OXTImageRep *p_image, OXTCanvasImageRef &r_image)
{
	OXTOrThrow(OXTCanvasImageCreateWithImageRep(p_image, r_image));
}

OXT_DLLEXPORT_DEF
void OXTCanvasImageMakeWithPath(OXTStringRef p_path, OXTCanvasImageRef &r_image)
{
	OXTImageRep *t_image_rep;
	t_image_rep = nil;
    
    OXTObject *t_object = OXTEngineCurrentContextObject();
    if (t_object == nullptr)
    {
        return;
    }
    
	if (!OXTImageGetRepForFileWithStackContext(p_path, t_object->getstack(), t_image_rep))
	{
		OXTCanvasThrowError(kOXTCanvasImageRepReferencedErrorTypeInfo);
		return;
	}
	
	OXTCanvasImageMake(t_image_rep, r_image);
	OXTImageRepRelease(t_image_rep);
}

OXT_DLLEXPORT_DEF
void OXTCanvasImageMakeWithResourceFile(OXTStringRef p_resource, OXTCanvasImageRef &r_image)
{
	OXTImageRep *t_image_rep;
	t_image_rep = nil;
	
	if (!OXTImageGetRepForResource(p_resource, t_image_rep))
	{
		OXTCanvasThrowError(kOXTCanvasImageRepReferencedErrorTypeInfo);
		return;
	}
	
	OXTCanvasImageMake(t_image_rep, r_image);
	OXTImageRepRelease(t_image_rep);
}

OXT_DLLEXPORT_DEF
void OXTCanvasImageMakeWithData(OXTDataRef p_data, OXTCanvasImageRef &r_image)
{
	OXTImageRep *t_image_rep;
	t_image_rep = nil;
	
	if (!OXTImageRepCreateWithData(p_data, t_image_rep))
	{
		OXTCanvasThrowError(kOXTCanvasImageRepDataErrorTypeInfo);
		return;
	}
	
	OXTCanvasImageMake(t_image_rep, r_image);
	OXTImageRepRelease(t_image_rep);
}

// Input should be unpremultiplied ARGB pixels

OXT_DLLEXPORT_DEF
void OXTCanvasImageMakeWithPixels(integer_t p_width, integer_t p_height, OXTDataRef p_pixels, OXTCanvasImageRef &r_image)
{
    OXTCanvasImageMakeWithPixelsInFormat(p_width, p_height, p_pixels, kOXTGPixelFormatARGB, r_image);
}

OXT_DLLEXPORT_DEF
void OXTCanvasImageMakeWithPixelsInFormat(integer_t p_width, integer_t p_height, OXTDataRef p_pixels, OXTGPixelFormat p_format, OXTCanvasImageRef &r_image)
{
	OXTImageRep *t_image_rep;
	t_image_rep = nil;
	
	if (!OXTImageRepCreateWithPixels(p_pixels, p_width, p_height, p_format, false, t_image_rep))
	{
		OXTCanvasThrowError(kOXTCanvasImageRepPixelsErrorTypeInfo);
		return;
	}
	
	OXTCanvasImageMake(t_image_rep, r_image);
	OXTImageRepRelease(t_image_rep);
}

OXT_DLLEXPORT_DEF
void OXTCanvasImageMakeWithPixelsWithSizeAsList(OXTProperListRef p_size, OXTDataRef p_pixels, OXTCanvasImageRef &r_image)
{
	integer_t t_size[2];
	if (!OXTProperListFetchAsArrayOfInteger(p_size, 2, t_size))
	{
		OXTCanvasThrowError(kOXTCanvasImageSizeListFormatErrorTypeInfo);
		return;
	}
	
	OXTCanvasImageMakeWithPixels(t_size[0], t_size[1], p_pixels, r_image);
}

// Properties

OXT_DLLEXPORT_DEF
void OXTCanvasImageGetWidth(OXTCanvasImageRef p_image, uint32_t &r_width)
{
	uint32_t t_width, t_height;
	if (!OXTImageRepGetGeometry(OXTCanvasImageGetImageRep(p_image), t_width, t_height))
	{
		OXTCanvasThrowError(kOXTCanvasImageRepGetGeometryErrorTypeInfo);
		return;
	}
	r_width = t_width;
}

OXT_DLLEXPORT_DEF
void OXTCanvasImageGetHeight(OXTCanvasImageRef p_image, uint32_t &r_height)
{
	uint32_t t_width, t_height;
	if (!OXTImageRepGetGeometry(OXTCanvasImageGetImageRep(p_image), t_width, t_height))
	{
		OXTCanvasThrowError(kOXTCanvasImageRepGetGeometryErrorTypeInfo);
		return;
	}
	r_height = t_height;
}

OXT_DLLEXPORT_DEF
void OXTCanvasImageGetMetadata(OXTCanvasImageRef p_image, OXTArrayRef &r_metadata)
{
	if (!OXTImageRepGetMetadata(OXTCanvasImageGetImageRep(p_image), r_metadata))
		OXTCanvasThrowError(kOXTCanvasImageRepGetMetadataErrorTypeInfo);
}

OXT_DLLEXPORT_DEF
void OXTCanvasImageGetDensity(OXTCanvasImageRef p_image, double &r_density)
{
	if (!OXTImageRepGetDensity(OXTCanvasImageGetImageRep(p_image), r_density))
		OXTCanvasThrowError(kOXTCanvasImageRepGetDensityErrorTypeInfo);
}

OXT_DLLEXPORT_DEF
void OXTCanvasImageGetPixels(OXTCanvasImageRef p_image, OXTDataRef &r_pixels)
{
	OXTImageRep *t_image_rep;
	t_image_rep = OXTCanvasImageGetImageRep(p_image);
	
	OXTImageBitmap *t_raster;
	
	// TODO - handle case of missing normal density image
	
	if (!OXTImageRepLockRaster(t_image_rep, 0, 1.0, t_raster))
	{
		OXTCanvasThrowError(kOXTCanvasImageRepLockErrorTypeInfo);
		return;
	}
	
	uint8_t *t_buffer;
	t_buffer = nil;
	
	uint32_t t_buffer_size;
	t_buffer_size = t_raster->height * t_raster->width * sizeof(uint32_t);
	
	if (!OXTMemoryAllocate(t_buffer_size, t_buffer))
	{
		OXTImageRepUnlockRaster(t_image_rep, 0, t_raster);
		return;
	}
    uint32_t *t_buffer_ptr = (uint32_t *)t_buffer;
	uint8_t *t_pixel_row;
	t_pixel_row = (uint8_t*)t_raster->data;
	
	for (uint32_t y = 0; y < t_raster->height; y++)
	{
		uint32_t *t_pixel_ptr;
		t_pixel_ptr = (uint32_t*)t_pixel_row;
		
		for (uint32_t x = 0; x < t_raster->width; x++)
		{
			*t_buffer_ptr++ = OXTGPixelFromNative(kOXTGPixelFormatARGB, *t_pixel_ptr);
			t_pixel_ptr++;
		}
		
		t_pixel_row += t_raster->stride;
	}
	
	if (!OXTDataCreateWithBytesAndRelease(t_buffer, t_buffer_size, r_pixels))
		OXTMemoryDeallocate(t_buffer);
	
	OXTImageRepUnlockRaster(t_image_rep, 0, t_raster);
}

////////////////////////////////////////////////////////////////////////////////

// Solid Paint

static void __OXTCanvasSolidPaintDestroy(OXTValueRef p_value)
{
	OXTValueRelease(OXTCanvasSolidPaintGet((OXTCanvasSolidPaintRef)p_value)->color);
}

static bool __OXTCanvasSolidPaintCopy(OXTValueRef p_value, bool p_release, OXTValueRef &r_copy)
{
	if (p_release)
		r_copy = p_value;
	else
		r_copy = OXTValueRetain(p_value);
	
	return true;
}

static bool __OXTCanvasSolidPaintEqual(OXTValueRef p_left, OXTValueRef p_right)
{
	if (p_left == p_right)
		return true;
	
	return OXTValueIsEqualTo(OXTCanvasSolidPaintGet((OXTCanvasSolidPaintRef)p_left)->color, OXTCanvasSolidPaintGet((OXTCanvasSolidPaintRef)p_right)->color);
}

static hash_t __OXTCanvasSolidPaintHash(OXTValueRef p_value)
{
	return OXTValueHash(OXTCanvasSolidPaintGet((OXTCanvasSolidPaintRef)p_value)->color);
}

static bool __OXTCanvasSolidPaintDescribe(OXTValueRef p_value, OXTStringRef &r_string)
{
	return OXTStringCopy (OXTSTR("<solid paint>"), r_string);
}

bool OXTCanvasSolidPaintCreateWithColor(OXTCanvasColorRef p_color, OXTCanvasSolidPaintRef &r_paint)
{
	bool t_success;
	t_success = true;
	
	OXTCanvasSolidPaintRef t_paint;
	t_paint = nil;
	
	if (t_success)
		t_success = OXTValueCreateCustom(kOXTCanvasSolidPaintTypeInfo, sizeof(__OXTCanvasSolidPaintImpl), t_paint);
	
	if (t_success)
	{
		__OXTCanvasSolidPaintImpl *t_impl;
		t_impl = OXTCanvasSolidPaintGet(t_paint);
		
		t_impl->color = OXTValueRetain(p_color);

		t_success = OXTValueInter(t_paint, r_paint);
	}
	
	OXTValueRelease(t_paint);
	
	return t_success;
}

__OXTCanvasSolidPaintImpl *OXTCanvasSolidPaintGet(OXTCanvasSolidPaintRef p_paint)
{
	return (__OXTCanvasSolidPaintImpl*)OXTValueGetExtraBytesPtr(p_paint);
}

bool OXTCanvasPaintIsSolidPaint(OXTCanvasPaintRef p_paint)
{
	return OXTValueGetTypeInfo(p_paint) == kOXTCanvasSolidPaintTypeInfo;
}

// Constructor

OXT_DLLEXPORT_DEF
void OXTCanvasSolidPaintMakeWithColor(OXTCanvasColorRef p_color, OXTCanvasSolidPaintRef &r_paint)
{
	OXTOrThrow(OXTCanvasSolidPaintCreateWithColor(p_color, r_paint));
}

// Properties

OXT_DLLEXPORT_DEF
void OXTCanvasSolidPaintGetColor(OXTCanvasSolidPaintRef p_paint, OXTCanvasColorRef &r_color)
{
	r_color = OXTValueRetain(OXTCanvasSolidPaintGet(p_paint)->color);
}

OXT_DLLEXPORT_DEF
void OXTCanvasSolidPaintSetColor(OXTCanvasColorRef p_color, OXTCanvasSolidPaintRef &x_paint)
{
	OXTCanvasSolidPaintRef t_paint;
	t_paint = nil;
	
	if (!OXTCanvasSolidPaintCreateWithColor(p_color, t_paint))
		return;
	
	OXTValueAssign(x_paint, t_paint);
	OXTValueRelease(t_paint);
}

////////////////////////////////////////////////////////////////////////////////

// Pattern

static void __OXTCanvasPatternDestroy(OXTValueRef p_value)
{
	OXTValueRelease(OXTCanvasPatternGet((OXTCanvasPatternRef)p_value)->image);
}

static bool __OXTCanvasPatternCopy(OXTValueRef p_value, bool p_release, OXTValueRef &r_copy)
{
	if (p_release)
		r_copy = p_value;
	else
		r_copy = OXTValueRetain(p_value);
	
	return true;
}

static bool __OXTCanvasPatternEqual(OXTValueRef p_left, OXTValueRef p_right)
{
	if (p_left == p_right)
		return true;
	
	return OXTValueIsEqualTo(OXTCanvasPatternGet((OXTCanvasPatternRef)p_left)->image, OXTCanvasPatternGet((OXTCanvasPatternRef)p_right)->image);
}

static hash_t __OXTCanvasPatternHash(OXTValueRef p_value)
{
	__OXTCanvasPatternImpl *t_pattern;
	t_pattern = OXTCanvasPatternGet((OXTCanvasPatternRef)p_value);
	
	// TODO - ask Mark how to combine hash values
	return OXTValueHash(t_pattern->image) ^ OXTValueHash(t_pattern->transform);
}

static bool __OXTCanvasPatternDescribe(OXTValueRef p_value, OXTStringRef &r_string)
{
	return OXTStringCopy (OXTSTR("<pattern>"), r_string);
}

bool OXTCanvasPatternCreateWithImage(OXTCanvasImageRef p_image, OXTCanvasTransformRef p_transform, OXTCanvasPatternRef &r_paint)
{
	bool t_success;
	t_success = true;
	
	OXTCanvasPatternRef t_paint;
	t_paint = nil;
	
	if (t_success)
		t_success = OXTValueCreateCustom(kOXTCanvasPatternTypeInfo, sizeof(__OXTCanvasPatternImpl), t_paint);
	
	if (t_success)
	{
		__OXTCanvasPatternImpl *t_impl;
		t_impl = OXTCanvasPatternGet(t_paint);
		
		t_impl->image = OXTValueRetain(p_image);
		t_impl->transform = OXTValueRetain(p_transform);
		
		t_success = OXTValueInter(t_paint, r_paint);
	}
	
	OXTValueRelease(t_paint);
	
	return t_success;
}

__OXTCanvasPatternImpl *OXTCanvasPatternGet(OXTCanvasPatternRef p_paint)
{
	return (__OXTCanvasPatternImpl*)OXTValueGetExtraBytesPtr(p_paint);
}

bool OXTCanvasPaintIsPattern(OXTCanvasPaintRef p_paint)
{
	return OXTValueGetTypeInfo(p_paint) == kOXTCanvasPatternTypeInfo;
}

// Constructor

void OXTCanvasPatternMakeWithTransformedImage(OXTCanvasImageRef p_image, OXTCanvasTransformRef p_transform, OXTCanvasPatternRef &r_pattern)
{
	OXTOrThrow(OXTCanvasPatternCreateWithImage(p_image, p_transform, r_pattern));
}

OXT_DLLEXPORT_DEF
void OXTCanvasPatternMakeWithTransformedImage(OXTCanvasImageRef p_image, const OXTGAffineTransform &p_transform, OXTCanvasPatternRef &r_pattern)
{
	OXTCanvasTransformRef t_transform;
	t_transform = nil;
	
	OXTCanvasTransformMake(p_transform, t_transform);
	if (!OXTErrorIsPending())
		OXTCanvasPatternMakeWithTransformedImage(p_image, t_transform, r_pattern);
	OXTValueRelease(t_transform);
}

OXT_DLLEXPORT_DEF
void OXTCanvasPatternMakeWithImage(OXTCanvasImageRef p_image, OXTCanvasPatternRef &r_pattern)
{
	OXTCanvasPatternMakeWithTransformedImage(p_image, kOXTCanvasIdentityTransform, r_pattern);
}

OXT_DLLEXPORT_DEF
void OXTCanvasPatternMakeWithScaledImage(OXTCanvasImageRef p_image, OXTCanvasFloat p_xscale, OXTCanvasFloat p_yscale, OXTCanvasPatternRef &r_pattern)
{
	OXTCanvasPatternMakeWithTransformedImage(p_image, OXTGAffineTransformMakeScale(p_xscale, p_yscale), r_pattern);
}

OXT_DLLEXPORT_DEF
void OXTCanvasPatternMakeWithImageScaledWithList(OXTCanvasImageRef p_image, OXTProperListRef p_scale, OXTCanvasPatternRef &r_pattern)
{
	OXTGPoint t_scale;
	if (!OXTProperListToScale(p_scale, t_scale))
		return;
	
	OXTCanvasPatternMakeWithScaledImage(p_image, t_scale.x, t_scale.y, r_pattern);
}

OXT_DLLEXPORT_DEF
void OXTCanvasPatternMakeWithRotatedImage(OXTCanvasImageRef p_image, OXTCanvasFloat p_angle, OXTCanvasPatternRef &r_pattern)
{
	OXTCanvasPatternMakeWithTransformedImage(p_image, OXTGAffineTransformMakeRotation(OXTCanvasAngleToDegrees(p_angle)), r_pattern);
}

OXT_DLLEXPORT_DEF
void OXTCanvasPatternMakeWithTranslatedImage(OXTCanvasImageRef p_image, OXTCanvasFloat p_x, OXTCanvasFloat p_y, OXTCanvasPatternRef &r_pattern)
{
	OXTCanvasPatternMakeWithTransformedImage(p_image, OXTGAffineTransformMakeTranslation(p_x, p_y), r_pattern);
}

OXT_DLLEXPORT_DEF
void OXTCanvasPatternMakeWithImageTranslatedWithList(OXTCanvasImageRef p_image, OXTProperListRef p_translation, OXTCanvasPatternRef &r_pattern)
{
	OXTGPoint t_translation;
	if (!OXTProperListToTranslation(p_translation, t_translation))
		return;
	
	OXTCanvasPatternMakeWithTranslatedImage(p_image, t_translation.x, t_translation.y, r_pattern);
}

// Properties

void OXTCanvasPatternSet(OXTCanvasImageRef p_image, OXTCanvasTransformRef p_transform, OXTCanvasPatternRef &x_pattern)
{
	OXTCanvasPatternRef t_pattern;
	if (!OXTCanvasPatternCreateWithImage(p_image, p_transform, t_pattern))
		return;
	
	OXTValueAssign(x_pattern, t_pattern);
	OXTValueRelease(t_pattern);
}

OXT_DLLEXPORT_DEF
void OXTCanvasPatternGetImage(OXTCanvasPatternRef p_pattern, OXTCanvasImageRef &r_image)
{
	r_image = OXTValueRetain(OXTCanvasPatternGet(p_pattern)->image);
}

OXT_DLLEXPORT_DEF
void OXTCanvasPatternSetImage(OXTCanvasImageRef p_image, OXTCanvasPatternRef &x_pattern)
{
	OXTCanvasPatternSet(p_image, OXTCanvasPatternGet(x_pattern)->transform, x_pattern);
}

OXT_DLLEXPORT_DEF
void OXTCanvasPatternGetTransform(OXTCanvasPatternRef p_pattern, OXTCanvasTransformRef &r_transform)
{
	r_transform = OXTValueRetain(OXTCanvasPatternGet(p_pattern)->transform);
}

OXT_DLLEXPORT_DEF
void OXTCanvasPatternSetTransform(OXTCanvasTransformRef p_transform, OXTCanvasPatternRef &x_pattern)
{
	OXTCanvasPatternSet(OXTCanvasPatternGet(x_pattern)->image, p_transform, x_pattern);
}

// Operators

void OXTCanvasPatternTransform(OXTCanvasPatternRef &x_pattern, const OXTGAffineTransform &p_transform)
{
	OXTCanvasTransformRef t_transform;
	t_transform = OXTValueRetain(OXTCanvasPatternGet(x_pattern)->transform);
	
	OXTCanvasTransformConcat(t_transform, p_transform);
	
	if (!OXTErrorIsPending())
		OXTCanvasPatternSetTransform(t_transform, x_pattern);
	
	OXTValueRelease(t_transform);
}

OXT_DLLEXPORT_DEF
void OXTCanvasPatternTransform(OXTCanvasPatternRef &x_pattern, OXTCanvasTransformRef p_transform)
{
	OXTCanvasPatternTransform(x_pattern, *OXTCanvasTransformGet(p_transform));
}

OXT_DLLEXPORT_DEF
void OXTCanvasPatternScale(OXTCanvasPatternRef &x_pattern, OXTCanvasFloat p_xscale, OXTCanvasFloat p_yscale)
{
	OXTCanvasPatternTransform(x_pattern, OXTGAffineTransformMakeScale(p_xscale, p_yscale));
}

OXT_DLLEXPORT_DEF
void OXTCanvasPatternScaleWithList(OXTCanvasPatternRef &x_pattern, OXTProperListRef p_scale)
{
	OXTGPoint t_scale;
	if (!OXTProperListToScale(p_scale, t_scale))
		return;
	
	OXTCanvasPatternScale(x_pattern, t_scale.x, t_scale.y);
}

OXT_DLLEXPORT_DEF
void OXTCanvasPatternRotate(OXTCanvasPatternRef &x_pattern, OXTCanvasFloat p_angle)
{
	OXTCanvasPatternTransform(x_pattern, OXTGAffineTransformMakeRotation(OXTCanvasAngleToDegrees(p_angle)));
}

OXT_DLLEXPORT_DEF
void OXTCanvasPatternTranslate(OXTCanvasPatternRef &x_pattern, OXTCanvasFloat p_x, OXTCanvasFloat p_y)
{
	OXTCanvasPatternTransform(x_pattern, OXTGAffineTransformMakeTranslation(p_x, p_y));
}

OXT_DLLEXPORT_DEF
void OXTCanvasPatternTranslateWithList(OXTCanvasPatternRef &x_pattern, OXTProperListRef p_translation)
{
	OXTGPoint t_translation;
	if (!OXTProperListToTranslation(p_translation, t_translation))
		return;
	
	OXTCanvasPatternTranslate(x_pattern, t_translation.x, t_translation.y);
}

////////////////////////////////////////////////////////////////////////////////

// Gradient Stop

static void __OXTCanvasGradientStopDestroy(OXTValueRef p_stop)
{
	OXTValueRelease(OXTCanvasGradientStopGet((OXTCanvasGradientStopRef)p_stop)->color);
}

static bool __OXTCanvasGradientStopCopy(OXTValueRef p_value, bool p_release, OXTValueRef &r_copy)
{
	if (p_release)
		r_copy = p_value;
	else
		r_copy = OXTValueRetain(p_value);
	
	return true;
}

static bool __OXTCanvasGradientStopEqual(OXTValueRef p_left, OXTValueRef p_right)
{
	if (p_left == p_right)
		return true;
	
	__OXTCanvasGradientStopImpl *t_left, *t_right;
	t_left = (__OXTCanvasGradientStopImpl*)OXTValueGetExtraBytesPtr(p_left);
	t_right = (__OXTCanvasGradientStopImpl*)OXTValueGetExtraBytesPtr(p_right);
	
	return t_left->offset == t_right->offset && OXTValueIsEqualTo(t_left->color, t_right->color);
}

static hash_t __OXTCanvasGradientStopHash(OXTValueRef p_value)
{
	__OXTCanvasGradientStopImpl *t_stop;
	t_stop = (__OXTCanvasGradientStopImpl*)OXTValueGetExtraBytesPtr(p_value);

	return OXTValueHash(t_stop->color) ^ OXTHashDouble(t_stop->offset);
}

static bool __OXTCanvasGradientStopDescribe(OXTValueRef p_value, OXTStringRef &r_desc)
{
	return OXTStringCopy (OXTSTR("<gradient stop>"), r_desc);
}

bool OXTCanvasGradientStopCreate(OXTCanvasFloat p_offset, OXTCanvasColorRef p_color, OXTCanvasGradientStopRef &r_stop)
{
	bool t_success;
	t_success = true;
	
	OXTCanvasGradientStopRef t_stop;
	t_stop = nil;
	
	if (t_success)
		t_success = OXTValueCreateCustom(kOXTCanvasGradientStopTypeInfo, sizeof(__OXTCanvasGradientStopImpl), t_stop);
	
	if (t_success)
	{
		__OXTCanvasGradientStopImpl *t_impl;
		t_impl = OXTCanvasGradientStopGet(t_stop);
		t_impl->offset = p_offset;
		t_impl->color = OXTValueRetain(p_color);
		t_success = OXTValueInter(t_stop, r_stop);
	}
	
	OXTValueRelease(t_stop);
	
	return t_success;
}

__OXTCanvasGradientStopImpl *OXTCanvasGradientStopGet(OXTCanvasGradientStopRef p_stop)
{
	return (__OXTCanvasGradientStopImpl*)OXTValueGetExtraBytesPtr(p_stop);
}

// Constructors

OXT_DLLEXPORT_DEF
void OXTCanvasGradientStopMake(OXTCanvasFloat p_offset, OXTCanvasColorRef p_color, OXTCanvasGradientStopRef &r_stop)
{
	OXTOrThrow(OXTCanvasGradientStopCreate(p_offset, p_color, r_stop));
}

//	Properties

void OXTCanvasGradientStopSet(OXTCanvasFloat p_offset, OXTCanvasColorRef p_color, OXTCanvasGradientStopRef &x_stop)
{
	OXTCanvasGradientStopRef t_stop;
	if (!OXTCanvasGradientStopCreate(p_offset, p_color, t_stop))
		return;
	OXTValueAssign(x_stop, t_stop);
	OXTValueRelease(t_stop);
}

OXT_DLLEXPORT_DEF
void OXTCanvasGradientStopGetOffset(OXTCanvasGradientStopRef p_stop, OXTCanvasFloat &r_offset)
{
	r_offset = OXTCanvasGradientStopGet(p_stop)->offset;
}

OXT_DLLEXPORT_DEF
void OXTCanvasGradientStopSetOffset(OXTCanvasFloat p_offset, OXTCanvasGradientStopRef &x_stop)
{
	__OXTCanvasGradientStopImpl *t_stop;
	t_stop = OXTCanvasGradientStopGet(x_stop);
	
	OXTCanvasGradientStopSet(p_offset, t_stop->color, x_stop);
}

OXT_DLLEXPORT_DEF
void OXTCanvasGradientStopGetColor(OXTCanvasGradientStopRef p_stop, OXTCanvasColorRef &r_color)
{
	r_color = OXTValueRetain(OXTCanvasGradientStopGet(p_stop)->color);
}

OXT_DLLEXPORT_DEF
void OXTCanvasGradientStopSetColor(OXTCanvasColorRef p_color, OXTCanvasGradientStopRef &x_stop)
{
	__OXTCanvasGradientStopImpl *t_stop;
	t_stop = OXTCanvasGradientStopGet(x_stop);
	
	OXTCanvasGradientStopSet(t_stop->offset, p_color, x_stop);
}

// Gradient

static void __OXTCanvasGradientDestroy(OXTValueRef p_value)
{
	__OXTCanvasGradientImpl *t_gradient;
	t_gradient = OXTCanvasGradientGet((OXTCanvasGradientRef)p_value);
	
	OXTValueRelease(t_gradient->ramp);
	OXTValueRelease(t_gradient->transform);
}

static bool __OXTCanvasGradientCopy(OXTValueRef p_value, bool p_release, OXTValueRef &r_copy)
{
	if (p_release)
		r_copy = p_value;
	else
		r_copy = OXTValueRetain(p_value);
	
	return true;
}

static bool __OXTCanvasGradientEqual(OXTValueRef p_left, OXTValueRef p_right)
{
	if (p_left == p_right)
		return true;
	
	__OXTCanvasGradientImpl *t_left, *t_right;
	t_left = OXTCanvasGradientGet((OXTCanvasGradientRef)p_left);
	t_right = OXTCanvasGradientGet((OXTCanvasGradientRef)p_right);
	
	return t_left->function == t_right->function &&
	OXTValueIsEqualTo(t_left->ramp, t_right->ramp) &&
	t_left->mirror == t_right->mirror &&
	t_left->wrap == t_right->wrap &&
	t_left->repeats == t_right->repeats &&
	OXTValueIsEqualTo(t_left->transform, t_right->transform) &&
	t_left->filter == t_right->filter;
}

static hash_t __OXTCanvasGradientHash(OXTValueRef p_value)
{
	__OXTCanvasGradientImpl *t_gradient;
	t_gradient = OXTCanvasGradientGet((OXTCanvasGradientRef)p_value);
	// TODO - ask Mark how to combine hash values
	return OXTHashInteger((t_gradient->mirror ? 1 : 0) | (t_gradient->wrap ? 2 : 0)) ^ OXTHashInteger(t_gradient->filter) ^ OXTValueHash(t_gradient->ramp) ^ OXTHashInteger(t_gradient->repeats) ^ OXTValueHash(t_gradient->transform) ^ OXTHashInteger(t_gradient->filter);
}

static bool __OXTCanvasGradientDescribe(OXTValueRef p_value, OXTStringRef &r_string)
{
	return OXTStringCopy (OXTSTR("<gradient>"), r_string);
}

bool OXTCanvasGradientCreate(const __OXTCanvasGradientImpl &p_gradient, OXTCanvasGradientRef &r_paint)
{
	bool t_success;
	t_success = true;
	
	OXTCanvasGradientRef t_paint;
	t_paint = nil;
	
	if (t_success)
		t_success = OXTValueCreateCustom(kOXTCanvasGradientTypeInfo, sizeof(__OXTCanvasGradientImpl), t_paint);
	
	if (t_success)
	{
		__OXTCanvasGradientImpl *t_impl;
		t_impl = OXTCanvasGradientGet(t_paint);
		
		*t_impl = p_gradient;
		OXTValueRetain(t_impl->ramp);
		OXTValueRetain(t_impl->transform);
		
		t_success = OXTValueInter(t_paint, r_paint);
	}
	
	OXTValueRelease(t_paint);
	
	return t_success;
}

__OXTCanvasGradientImpl *OXTCanvasGradientGet(OXTCanvasGradientRef p_paint)
{
	return (__OXTCanvasGradientImpl*)OXTValueGetExtraBytesPtr(p_paint);
}

bool OXTCanvasPaintIsGradient(OXTCanvasPaintRef p_paint)
{
	return OXTValueGetTypeInfo(p_paint) == kOXTCanvasGradientTypeInfo;
}

// Gradient

bool OXTProperListFetchGradientStopAt(OXTProperListRef p_list, uindex_t p_index, OXTCanvasGradientStopRef &r_stop)
{
	if (p_index >= OXTProperListGetLength(p_list))
		return false;
	
	OXTValueRef t_value;
	t_value = OXTProperListFetchElementAtIndex(p_list, p_index);
	
	if (OXTValueGetTypeInfo(t_value) != kOXTCanvasGradientStopTypeInfo)
		return false;
	
	r_stop = (OXTCanvasGradientStopRef)t_value;
	
	return true;
}

bool OXTCanvasGradientCheckStopOrder(OXTProperListRef p_ramp)
{
	uindex_t t_length;
	t_length = OXTProperListGetLength(p_ramp);

	if (t_length == 0)
		return true;
	
	OXTCanvasGradientStopRef t_prev_stop;
	if (!OXTProperListFetchGradientStopAt(p_ramp, 0, t_prev_stop))
		return false;
	
	for (uint32_t i = 1; i < t_length; i++)
	{
		OXTCanvasGradientStopRef t_stop;
		if (!OXTProperListFetchGradientStopAt(p_ramp, i, t_stop))
			return false;
		
		OXTCanvasFloat t_stop_offset;
		OXTCanvasGradientStopGetOffset(t_stop, t_stop_offset);
		
		if (t_stop_offset < 0 || t_stop_offset > 1)
		{
			OXTCanvasThrowError(kOXTCanvasGradientStopRangeErrorTypeInfo);
			return false;
		}
		
		// (t_prev_stop stays the first stop: a stop that is before some later one is
		// let through, and drawn where that one is. Widgets have such ramps, and would
		// draw nothing at all if this were an error for them now)
		if (t_stop_offset < OXTCanvasGradientStopGet(t_prev_stop)->offset)
		{
			OXTCanvasThrowError(kOXTCanvasGradientStopOrderErrorTypeInfo);
			return false;
		}
	}
	
	return true;
}

//////////

OXT_DLLEXPORT_DEF
void OXTCanvasGradientEvaluateType(integer_t p_type, integer_t& r_type)
{
    r_type = p_type;
}

// Constructor

OXT_DLLEXPORT_DEF
void OXTCanvasGradientMakeWithRamp(integer_t p_type, OXTProperListRef p_ramp, OXTCanvasGradientRef &r_gradient)
{
	if (OXTProperListGetLength(p_ramp) == 0)
	{
		OXTCanvasThrowError(kOXTCanvasGradientInvalidRampErrorTypeInfo);
		return;
	}
	
	if (!OXTCanvasGradientCheckStopOrder(p_ramp))
	{
		return;
	}
	
	__OXTCanvasGradientImpl t_gradient_impl;
	OXTMemoryClear(&t_gradient_impl, sizeof(__OXTCanvasGradientImpl));
	t_gradient_impl.function = (OXTGGradientFunction)p_type;
	t_gradient_impl.mirror = false;
	t_gradient_impl.wrap = false;
	t_gradient_impl.repeats = 1;
	t_gradient_impl.transform = kOXTCanvasIdentityTransform;
	t_gradient_impl.filter = kOXTGImageFilterNone;
    t_gradient_impl.ramp = p_ramp;
	
	OXTOrThrow(OXTCanvasGradientCreate(t_gradient_impl, r_gradient));
}

// Properties

void OXTCanvasGradientSet(const __OXTCanvasGradientImpl &p_gradient, OXTCanvasGradientRef &x_gradient)
{
	OXTCanvasGradientRef t_gradient;
	if (!OXTCanvasGradientCreate(p_gradient, t_gradient))
		return;
	
	OXTValueAssign(x_gradient, t_gradient);
	OXTValueRelease(t_gradient);
}

OXT_DLLEXPORT_DEF
void OXTCanvasGradientGetRamp(OXTCanvasGradientRef p_gradient, OXTProperListRef &r_ramp)
{
	r_ramp = OXTValueRetain(OXTCanvasGradientGet(p_gradient)->ramp);
}

OXT_DLLEXPORT_DEF
void OXTCanvasGradientSetRamp(OXTProperListRef p_ramp, OXTCanvasGradientRef &x_gradient)
{
	if (!OXTCanvasGradientCheckStopOrder(p_ramp))
		return;
	
	__OXTCanvasGradientImpl t_gradient;
	t_gradient = *OXTCanvasGradientGet(x_gradient);
	
	t_gradient.ramp = p_ramp;
	
	OXTCanvasGradientSet(t_gradient, x_gradient);
}

OXT_DLLEXPORT_DEF
void OXTCanvasGradientGetTypeAsString(OXTCanvasGradientRef p_gradient, OXTStringRef &r_string)
{
	OXTOrThrow(OXTCanvasGradientTypeToString(OXTCanvasGradientGet(p_gradient)->function, r_string));
}

OXT_DLLEXPORT_DEF
void OXTCanvasGradientSetTypeAsString(OXTStringRef p_string, OXTCanvasGradientRef &x_gradient)
{
	__OXTCanvasGradientImpl t_gradient;
	t_gradient = *OXTCanvasGradientGet(x_gradient);
	
	if (!OXTCanvasGradientTypeFromString(p_string, t_gradient.function))
	{
		OXTCanvasThrowError(kOXTCanvasGradientTypeErrorTypeInfo);
		return;
	}
	
	OXTCanvasGradientSet(t_gradient, x_gradient);
}

OXT_DLLEXPORT_DEF
void OXTCanvasGradientGetRepeat(OXTCanvasGradientRef p_gradient, integer_t &r_repeat)
{
	r_repeat = OXTCanvasGradientGet(p_gradient)->repeats;
}

OXT_DLLEXPORT_DEF
void OXTCanvasGradientSetRepeat(integer_t p_repeat, OXTCanvasGradientRef &x_gradient)
{
	__OXTCanvasGradientImpl t_gradient;
	t_gradient = *OXTCanvasGradientGet(x_gradient);
	
	t_gradient.repeats = p_repeat;
	
	OXTCanvasGradientSet(t_gradient, x_gradient);
}

OXT_DLLEXPORT_DEF
void OXTCanvasGradientGetWrap(OXTCanvasGradientRef p_gradient, bool &r_wrap)
{
	r_wrap = OXTCanvasGradientGet(p_gradient)->wrap;
}

OXT_DLLEXPORT_DEF
void OXTCanvasGradientSetWrap(bool p_wrap, OXTCanvasGradientRef &x_gradient)
{
	__OXTCanvasGradientImpl t_gradient;
	t_gradient = *OXTCanvasGradientGet(x_gradient);
	
	t_gradient.wrap = p_wrap;
	
	OXTCanvasGradientSet(t_gradient, x_gradient);
}

OXT_DLLEXPORT_DEF
void OXTCanvasGradientGetMirror(OXTCanvasGradientRef p_gradient, bool &r_mirror)
{
	r_mirror = OXTCanvasGradientGet(p_gradient)->mirror;
}

OXT_DLLEXPORT_DEF
void OXTCanvasGradientSetMirror(bool p_mirror, OXTCanvasGradientRef &x_gradient)
{
	__OXTCanvasGradientImpl t_gradient;
	t_gradient = *OXTCanvasGradientGet(x_gradient);
	
	t_gradient.mirror = p_mirror;
	
	OXTCanvasGradientSet(t_gradient, x_gradient);
}

void OXTCanvasGradientTransformToPoints(const OXTGAffineTransform &p_transform, OXTGPoint &r_from, OXTGPoint &r_to, OXTGPoint &r_via)
{
	r_from = OXTGPointApplyAffineTransform(OXTGPointMake(0, 0), p_transform);
	r_to = OXTGPointApplyAffineTransform(OXTGPointMake(1, 0), p_transform);
	r_via = OXTGPointApplyAffineTransform(OXTGPointMake(0, 1), p_transform);
}

void OXTCanvasGradientTransformFromPoints(const OXTGPoint &p_from, const OXTGPoint &p_to, const OXTGPoint &p_via, OXTGAffineTransform &r_transform)
{
	OXTGAffineTransform t_transform;
	t_transform . a = p_to . x - p_from . x;
	t_transform . b = p_to . y - p_from . y;
	t_transform . c = p_via . x - p_from . x;
	t_transform . d = p_via . y - p_from . y;
	t_transform . tx = p_from . x;
	t_transform . ty = p_from . y;
	
	r_transform = t_transform;
}

void OXTCanvasGradientGetTransform(OXTCanvasGradientRef p_gradient, OXTGAffineTransform &r_transform)
{
	r_transform = *OXTCanvasTransformGet(OXTCanvasGradientGet(p_gradient)->transform);
}

void OXTCanvasGradientSetTransform(OXTCanvasGradientRef &x_gradient, const OXTGAffineTransform &p_transform)
{
	OXTCanvasTransformRef t_transform;
	t_transform = nil;
	
	OXTCanvasTransformMake(p_transform, t_transform);
	if (!OXTErrorIsPending())
		OXTCanvasGradientSetTransform(t_transform, x_gradient);
	OXTValueRelease(t_transform);
}

void OXTCanvasGradientGetPoints(OXTCanvasGradientRef p_gradient, OXTGPoint &r_from, OXTGPoint &r_to, OXTGPoint &r_via)
{
	OXTGAffineTransform t_transform;
	OXTCanvasGradientGetTransform(p_gradient, t_transform);
	OXTCanvasGradientTransformToPoints(t_transform, r_from, r_to, r_via);
}

void OXTCanvasGradientSetPoints(OXTCanvasGradientRef &x_gradient, const OXTGPoint &p_from, const OXTGPoint &p_to, const OXTGPoint &p_via)
{
	OXTGAffineTransform t_transform;
	OXTCanvasGradientTransformFromPoints(p_from, p_to, p_via, t_transform);
	OXTCanvasGradientSetTransform(x_gradient, t_transform);
}

OXT_DLLEXPORT_DEF
void OXTCanvasGradientGetFrom(OXTCanvasGradientRef p_gradient, OXTCanvasPointRef &r_from)
{
	OXTGPoint t_from, t_to, t_via;
	OXTCanvasGradientGetPoints(p_gradient, t_from, t_to, t_via);
	
	OXTOrThrow(OXTCanvasPointCreateWithOXTGPoint(t_from, r_from));
}

OXT_DLLEXPORT_DEF
void OXTCanvasGradientGetTo(OXTCanvasGradientRef p_gradient, OXTCanvasPointRef &r_to)
{
	OXTGPoint t_from, t_to, t_via;
	OXTCanvasGradientGetPoints(p_gradient, t_from, t_to, t_via);
	
	OXTOrThrow(OXTCanvasPointCreateWithOXTGPoint(t_to, r_to));
}

OXT_DLLEXPORT_DEF
void OXTCanvasGradientGetVia(OXTCanvasGradientRef p_gradient, OXTCanvasPointRef &r_via)
{
	OXTGPoint t_from, t_to, t_via;
	OXTCanvasGradientGetPoints(p_gradient, t_from, t_to, t_via);
	
	OXTOrThrow(OXTCanvasPointCreateWithOXTGPoint(t_via, r_via));
}

OXT_DLLEXPORT_DEF
void OXTCanvasGradientSetFrom(OXTCanvasPointRef p_from, OXTCanvasGradientRef &x_gradient)
{
	OXTGPoint t_from, t_to, t_via;
	OXTCanvasGradientGetPoints(x_gradient, t_from, t_to, t_via);
	OXTCanvasGradientSetPoints(x_gradient, *OXTCanvasPointGet(p_from), t_to, t_via);
}

OXT_DLLEXPORT_DEF
void OXTCanvasGradientSetTo(OXTCanvasPointRef p_to, OXTCanvasGradientRef &x_gradient)
{
	OXTGPoint t_from, t_to, t_via;
	OXTCanvasGradientGetPoints(x_gradient, t_from, t_to, t_via);
	OXTCanvasGradientSetPoints(x_gradient, t_from, *OXTCanvasPointGet(p_to), t_via);
}

OXT_DLLEXPORT_DEF
void OXTCanvasGradientSetVia(OXTCanvasPointRef p_via, OXTCanvasGradientRef &x_gradient)
{
	OXTGPoint t_from, t_to, t_via;
	OXTCanvasGradientGetPoints(x_gradient, t_from, t_to, t_via);
	OXTCanvasGradientSetPoints(x_gradient, t_from, t_to, *OXTCanvasPointGet(p_via));
}

OXT_DLLEXPORT_DEF
void OXTCanvasGradientGetTransform(OXTCanvasGradientRef p_gradient, OXTCanvasTransformRef &r_transform)
{
	r_transform = OXTValueRetain(OXTCanvasGradientGet(p_gradient)->transform);
}

OXT_DLLEXPORT_DEF
void OXTCanvasGradientSetTransform(OXTCanvasTransformRef p_transform, OXTCanvasGradientRef &x_gradient)
{
	__OXTCanvasGradientImpl t_gradient;
	t_gradient = *OXTCanvasGradientGet(x_gradient);
	t_gradient.transform = p_transform;
	OXTCanvasGradientSet(t_gradient, x_gradient);
}

// Operators

// TODO - replace this with a binary search :)
bool OXTProperListGetGradientStopInsertionPoint(OXTProperListRef p_list, OXTCanvasGradientStopRef p_stop, uindex_t &r_index)
{
	uindex_t t_length;
	t_length = OXTProperListGetLength(p_list);
	
	OXTCanvasFloat t_offset;
	t_offset = OXTCanvasGradientStopGet(p_stop)->offset;
	
	for (uindex_t i = 0; i < t_length; i++)
	{
		OXTCanvasGradientStopRef t_stop;
		if (!OXTProperListFetchGradientStopAt(p_list, i, t_stop))
			return false;
		if (t_offset < OXTCanvasGradientStopGet(t_stop)->offset)
		{
			r_index = i;
			return true;
		}
	}
	
	r_index = t_length;
	
	return true;
}

OXT_DLLEXPORT_DEF
void OXTCanvasGradientAddStop(OXTCanvasGradientStopRef p_stop, OXTCanvasGradientRef &x_gradient)
{
	bool t_success;
	t_success = true;
	
	__OXTCanvasGradientStopImpl *t_new_stop;
	t_new_stop = OXTCanvasGradientStopGet(p_stop);
	
	if (t_new_stop->offset < 0 || t_new_stop->offset > 1)
	{
		OXTCanvasThrowError(kOXTCanvasGradientStopRangeErrorTypeInfo);
		return;
	}
	
	__OXTCanvasGradientImpl t_gradient;
	t_gradient = *OXTCanvasGradientGet(x_gradient);
	
	OXTProperListRef t_mutable_ramp;
	t_mutable_ramp = nil;
	
	if (t_success)
		t_success = OXTProperListMutableCopy(t_gradient.ramp, t_mutable_ramp);
	
	uindex_t t_index;
	
	if (t_success)
		t_success = OXTProperListGetGradientStopInsertionPoint(t_mutable_ramp, p_stop, t_index);
	
	if (t_success)
		t_success = OXTProperListInsertElement(t_mutable_ramp, p_stop, t_index);
	
	OXTProperListRef t_new_ramp;
	t_new_ramp = nil;
	
	if (t_success)
		t_success = OXTProperListCopyAndRelease(t_mutable_ramp, t_new_ramp);
	
	if (t_success)
	{
		t_gradient.ramp = t_new_ramp;
		OXTCanvasGradientSet(t_gradient, x_gradient);
		OXTValueRelease(t_new_ramp);
	}
	else
		OXTValueRelease(t_mutable_ramp);
}

void OXTCanvasGradientTransform(OXTCanvasGradientRef &x_gradient, const OXTGAffineTransform &p_transform)
{
	OXTCanvasTransformRef t_transform;
	t_transform = OXTValueRetain(OXTCanvasGradientGet(x_gradient)->transform);
	
	OXTCanvasTransformConcat(t_transform, p_transform);
	
	if (!OXTErrorIsPending())
		OXTCanvasGradientSetTransform(t_transform, x_gradient);
	
	OXTValueRelease(t_transform);
}

OXT_DLLEXPORT_DEF
void OXTCanvasGradientTransform(OXTCanvasGradientRef &x_gradient, OXTCanvasTransformRef p_transform)
{
	OXTCanvasGradientTransform(x_gradient, *OXTCanvasTransformGet(p_transform));
}

OXT_DLLEXPORT_DEF
void OXTCanvasGradientScale(OXTCanvasGradientRef &x_gradient, OXTCanvasFloat p_xscale, OXTCanvasFloat p_yscale)
{
	OXTCanvasGradientTransform(x_gradient, OXTGAffineTransformMakeScale(p_xscale, p_yscale));
}

OXT_DLLEXPORT_DEF
void OXTCanvasGradientScaleWithList(OXTCanvasGradientRef &x_gradient, OXTProperListRef p_scale)
{
	OXTGPoint t_scale;
	if (!OXTProperListToScale(p_scale, t_scale))
		return;
	
	OXTCanvasGradientScale(x_gradient, t_scale.x, t_scale.y);
}

OXT_DLLEXPORT_DEF
void OXTCanvasGradientRotate(OXTCanvasGradientRef &x_gradient, OXTCanvasFloat p_angle)
{
	OXTCanvasGradientTransform(x_gradient, OXTGAffineTransformMakeRotation(OXTCanvasAngleToDegrees(p_angle)));
}

OXT_DLLEXPORT_DEF
void OXTCanvasGradientTranslate(OXTCanvasGradientRef &x_gradient, OXTCanvasFloat p_x, OXTCanvasFloat p_y)
{
	OXTCanvasGradientTransform(x_gradient, OXTGAffineTransformMakeTranslation(p_x, p_y));
}

OXT_DLLEXPORT_DEF
void OXTCanvasGradientTranslateWithList(OXTCanvasGradientRef &x_gradient, OXTProperListRef p_translation)
{
	OXTGPoint t_translation;
	if (!OXTProperListToTranslation(p_translation, t_translation))
		return;
	
	OXTCanvasGradientTranslate(x_gradient, t_translation.x, t_translation.y);
}

////////////////////////////////////////////////////////////////////////////////

// Path

static void __OXTCanvasPathDestroy(OXTValueRef p_value)
{
	OXTGPathRelease(OXTCanvasPathGetOXTGPath((OXTCanvasPathRef) p_value));
}

static bool __OXTCanvasPathCopy(OXTValueRef p_value, bool p_release, OXTValueRef &r_copy)
{
	if (p_release)
		r_copy = p_value;
	else
		r_copy = OXTValueRetain(p_value);
	
	return true;
}

static bool __OXTCanvasPathEqual(OXTValueRef p_left, OXTValueRef p_right)
{
	if (p_left == p_right)
		return true;
	
	return OXTGPathIsEqualTo(OXTCanvasPathGetOXTGPath((OXTCanvasPathRef)p_left), OXTCanvasPathGetOXTGPath((OXTCanvasPathRef)p_right));
}

static bool __OXTCanvasPathHashCallback(void *p_context, OXTGPathCommand p_command, OXTGPoint *p_points, uint32_t p_point_count)
{
	hash_t *t_hash;
	t_hash = static_cast<hash_t*>(p_context);
	
	*t_hash ^= OXTHashInteger(p_command);
	for (uint32_t i = 0; i < p_point_count; i++)
	{
		*t_hash ^= OXTHashDouble(p_points[i].x);
		*t_hash ^= OXTHashDouble(p_points[i].y);
	}
	
	return true;
}

static hash_t __OXTCanvasPathHash(OXTValueRef p_value)
{
	hash_t t_hash;
	t_hash = 0;
	
	// (one that libgraphics could not make has none of its commands in it)
	(void)OXTGPathIterate(OXTCanvasPathGetOXTGPath((OXTCanvasPathRef)p_value), __OXTCanvasPathHashCallback, &t_hash);
	
	return t_hash;
}

static bool __OXTCanvasPathDescribe(OXTValueRef p_value, OXTStringRef &r_desc)
{
	return OXTStringCopy (OXTSTR("<path>"), r_desc);
}

bool OXTCanvasPathCreateWithOXTGPath(OXTGPathRef p_path, OXTCanvasPathRef &r_path)
{
	bool t_success;
	t_success = true;
	
	OXTCanvasPathRef t_path;
	t_path = nil;
	
	if (t_success)
		t_success = OXTValueCreateCustom(kOXTCanvasPathTypeInfo, sizeof(__OXTCanvasPathImpl), t_path);
	
	if (t_success)
	{
		OXTGPathCopy(p_path, *OXTCanvasPathGet(t_path));
		t_success = OXTGPathIsValid(*OXTCanvasPathGet(t_path));
	}
	
	if (t_success)
		t_success = OXTValueInter(t_path, r_path);
	
	OXTValueRelease(t_path);
	
	return t_success;
}

__OXTCanvasPathImpl *OXTCanvasPathGet(OXTCanvasPathRef p_path)
{
	return (__OXTCanvasPathImpl*)OXTValueGetExtraBytesPtr(p_path);
}

OXTGPathRef OXTCanvasPathGetOXTGPath(OXTCanvasPathRef p_path)
{
	return *OXTCanvasPathGet(p_path);
}

bool OXTCanvasPathCreateEmpty(OXTCanvasPathRef &r_path)
{
	bool t_success;
	t_success = true;
	
	OXTGPathRef t_gpath;
	t_gpath = nil;
	
	OXTCanvasPathRef t_path;
	t_path = nil;
	
	if (t_success)
		t_success = OXTGPathCreateMutable(t_gpath);
	
	if (t_success)
		t_success = OXTCanvasPathCreateWithOXTGPath(t_gpath, t_path);
	
	OXTGPathRelease(t_gpath);
	
	if (t_success)
		r_path = t_path;
	
	return t_success;
}

//////////

bool OXTProperListToRadii(OXTProperListRef p_list, OXTGPoint &r_radii)
{
	bool t_success;
	t_success = true;
	
	real64_t t_radii[2];
	
	if (t_success)
		t_success = OXTProperListFetchAsArrayOfReal(p_list, 2, t_radii);
	
	if (t_success)
		r_radii = OXTGPointMake(t_radii[0], t_radii[1]);
	else
		OXTCanvasThrowError(kOXTCanvasRadiiListFormatErrorTypeInfo);
	
	return t_success;
}

// Constructors

OXT_DLLEXPORT_DEF
void OXTCanvasPathMakeEmpty(OXTCanvasPathRef &r_path)
{
	r_path = OXTValueRetain(kOXTCanvasEmptyPath);
}

struct OXTCanvasPathSVGParseContext
{
	OXTGPathRef path;
	OXTGPoint first_point;
	OXTGPoint last_point;
	OXTGPoint last_control;
	OXTSVGPathCommand last_command;
};

bool OXTCanvasPathSVGParseCallback(void *p_context, OXTSVGPathCommand p_command, float32_t *p_params, uindex_t p_param_count)
{
	OXTCanvasPathSVGParseContext *t_context;
	t_context = static_cast<OXTCanvasPathSVGParseContext*>(p_context);
	
	OXTGPoint t_origin;
	if (OXTSVGPathCommandIsRelative(p_command))
		t_origin = t_context->last_point;
	else
		t_origin = OXTGPointMake(0, 0);
	
	switch (p_command)
	{
		case kOXTSVGPathMoveTo:
		case kOXTSVGPathRelativeMoveTo:
		{
			OXTGPoint t_point;
			t_point = OXTGPointRelativeToAbsolute(t_origin, OXTGPointMake(p_params[0], p_params[1]));
			OXTGPathMoveTo(t_context->path, t_point);
			t_context->last_point = t_context->first_point = t_point;
			break;
		}
			
		case kOXTSVGPathClose:
			OXTGPathCloseSubpath(t_context->path);
			t_context->last_point = t_context->first_point;
			break;
			
		case kOXTSVGPathLineTo:
		case kOXTSVGPathRelativeLineTo:
		{
			OXTGPoint t_point;
			t_point = OXTGPointRelativeToAbsolute(t_origin, OXTGPointMake(p_params[0], p_params[1]));
			OXTGPathLineTo(t_context->path, t_point);
			t_context->last_point = t_point;
			break;
		}
			
		case kOXTSVGPathHorizontalLineTo:
		case kOXTSVGPathRelativeHorizontalLineTo:
		{
			OXTGPoint t_point;
			t_point = t_context->last_point;
			t_point.x = t_origin.x + p_params[0];
			OXTGPathLineTo(t_context->path, t_point);
			t_context->last_point = t_point;
			break;
		}
			
		case kOXTSVGPathVerticalLineTo:
		case kOXTSVGPathRelativeVerticalLineTo:
		{
			OXTGPoint t_point;
			t_point = t_context->last_point;
			t_point.y = t_origin.y + p_params[0];
			OXTGPathLineTo(t_context->path, t_point);
			t_context->last_point = t_point;
			break;
		}
			
		case kOXTSVGPathCurveTo:
		case kOXTSVGPathRelativeCurveTo:
		{
			OXTGPoint t_point[3];
			t_point[0] = OXTGPointRelativeToAbsolute(t_origin, OXTGPointMake(p_params[0], p_params[1]));
			t_point[1] = OXTGPointRelativeToAbsolute(t_origin, OXTGPointMake(p_params[2], p_params[3]));
			t_point[2] = OXTGPointRelativeToAbsolute(t_origin, OXTGPointMake(p_params[4], p_params[5]));
			
			OXTGPathCubicTo(t_context->path, t_point[0], t_point[1], t_point[2]);
			t_context->last_point = t_point[2];
			t_context->last_control = t_point[1];
			break;
		}
			
		case kOXTSVGPathShorthandCurveTo:
		case kOXTSVGPathRelativeShorthandCurveTo:
		{
			OXTGPoint t_point[3];
			t_point[1] = OXTGPointRelativeToAbsolute(t_origin, OXTGPointMake(p_params[0], p_params[1]));
			t_point[2] = OXTGPointRelativeToAbsolute(t_origin, OXTGPointMake(p_params[2], p_params[3]));
			// (After anything but another such curve, SVG has the first control point
			// where the curve begins)
			if (OXTSVGPathCommandIsCubic(t_context->last_command))
				t_point[0] = OXTGPointReflect(t_context->last_point, t_context->last_control);
			else
				t_point[0] = t_context->last_point;
			
			OXTGPathCubicTo(t_context->path, t_point[0], t_point[1], t_point[2]);
			t_context->last_point = t_point[2];
			t_context->last_control = t_point[1];
			break;
		}
			
		case kOXTSVGPathQuadraticCurveTo:
		case kOXTSVGPathRelativeQuadraticCurveTo:
		{
			OXTGPoint t_point[2];
			t_point[0] = OXTGPointRelativeToAbsolute(t_origin, OXTGPointMake(p_params[0], p_params[1]));
			t_point[1] = OXTGPointRelativeToAbsolute(t_origin, OXTGPointMake(p_params[2], p_params[3]));

			OXTGPathQuadraticTo(t_context->path, t_point[0], t_point[1]);
			t_context->last_point = t_point[1];
			t_context->last_control = t_point[0];
			break;
		}
			
		case kOXTSVGPathShorthandQuadraticCurveTo:
		case kOXTSVGPathRelativeShorthandQuadraticCurveTo:
		{
			OXTGPoint t_point[2];
			t_point[1] = OXTGPointRelativeToAbsolute(t_origin, OXTGPointMake(p_params[0], p_params[1]));
			if (OXTSVGPathCommandIsQuadratic(t_context->last_command))
				t_point[0] = OXTGPointReflect(t_context->last_point, t_context->last_control);
			else
				t_point[0] = t_context->last_point;
			
			OXTGPathQuadraticTo(t_context->path, t_point[0], t_point[1]);
			t_context->last_point = t_point[1];
			t_context->last_control = t_point[0];
			break;
		}
			
		case kOXTSVGPathEllipticalCurveTo:
		case kOXTSVGPathRelativeEllipticalCurveTo:
		{
			OXTCanvasFloat t_rx, t_ry;
			OXTCanvasFloat t_xrotation;
			bool t_large_arc, t_sweep;
			OXTGPoint t_point;
			t_rx = p_params[0]; t_ry = p_params[1];
			t_xrotation = p_params[2];
			t_large_arc = p_params[3] != 0;
			t_sweep = p_params[4] != 0;
			t_point = OXTGPointRelativeToAbsolute(t_origin, OXTGPointMake(p_params[5], p_params[6]));
			
			OXTGPathArcTo(t_context->path, OXTGSizeMake(t_rx, t_ry), t_xrotation, t_large_arc, t_sweep, t_point);
			t_context->last_point = t_point;
			break;
		}
			
		default:
			OXTUnreachable();
			break;
	}
	
	t_context->last_command = p_command;
	
	return OXTGPathIsValid(t_context->path);
}

void OXTCanvasPathMakeWithOXTGPath(OXTGPathRef p_path, OXTCanvasPathRef &r_path)
{
	OXTOrThrow(OXTCanvasPathCreateWithOXTGPath(p_path, r_path));
}

// TODO - investigate error handling in libgraphics, libskia - don't think skia mem errors are tested for
OXT_DLLEXPORT_DEF
void OXTCanvasPathMakeWithInstructionsAsString(OXTStringRef p_instructions, OXTCanvasPathRef &r_path)
{
	bool t_success;
	t_success = true;
	
	OXTGPathRef t_path;
	t_path = nil;
	
	if (t_success)
		t_success = OXTGPathCreateMutable(t_path);
	
	if (t_success)
	{
		OXTCanvasPathSVGParseContext t_context;
		t_context.path = t_path;
		t_context.first_point = t_context.last_point = OXTGPointMake(0, 0);
		t_success = OXTSVGParse(p_instructions, OXTCanvasPathSVGParseCallback, &t_context);
	}
	
	if (t_success)
		OXTCanvasPathMakeWithOXTGPath(t_path, r_path);
	
	OXTGPathRelease(t_path);
}

OXT_DLLEXPORT_DEF
void OXTCanvasPathMakeWithRoundedRectangleWithRadii(OXTCanvasRectangleRef p_rect, OXTCanvasFloat p_x_radius, OXTCanvasFloat p_y_radius, OXTCanvasPathRef &r_path)
{
	OXTGPathRef t_path;
	t_path = nil;
	
	if (!OXTGPathCreateMutable(t_path))
		return;
	
	OXTGPathAddRoundedRectangle(t_path, *OXTCanvasRectangleGet(p_rect), OXTGSizeMake(p_x_radius, p_y_radius));
	if (OXTGPathIsValid(t_path))
		OXTCanvasPathMakeWithOXTGPath(t_path, r_path);
	
	OXTGPathRelease(t_path);
}

OXT_DLLEXPORT_DEF
void OXTCanvasPathMakeWithRoundedRectangle(OXTCanvasRectangleRef p_rect, OXTCanvasFloat p_radius, OXTCanvasPathRef &r_path)
{
	OXTCanvasPathMakeWithRoundedRectangleWithRadii(p_rect, p_radius, p_radius, r_path);
}

OXT_DLLEXPORT_DEF
void OXTCanvasPathMakeWithRoundedRectangleWithRadiiAsList(OXTCanvasRectangleRef p_rect, OXTProperListRef p_radii, OXTCanvasPathRef &r_path)
{
	OXTGPoint t_radii;
	if (!OXTProperListToRadii(p_radii, t_radii))
		return;
	
	OXTCanvasPathMakeWithRoundedRectangleWithRadii(p_rect, t_radii.x, t_radii.y, r_path);
}

OXT_DLLEXPORT_DEF
void OXTCanvasPathMakeWithRectangle(OXTCanvasRectangleRef p_rect, OXTCanvasPathRef &r_path)
{
	OXTGPathRef t_path;
	t_path = nil;
	
	if (!OXTGPathCreateMutable(t_path))
		return;
	
	OXTGPathAddRectangle(t_path, *OXTCanvasRectangleGet(p_rect));
	if (OXTGPathIsValid(t_path))
		OXTCanvasPathMakeWithOXTGPath(t_path, r_path);

	OXTGPathRelease(t_path);
}

OXT_DLLEXPORT_DEF
void OXTCanvasPathMakeWithEllipse(OXTCanvasPointRef p_center, OXTCanvasFloat p_radius_x, OXTCanvasFloat p_radius_y, OXTCanvasPathRef &r_path)
{
	OXTGPathRef t_path;
	t_path = nil;
	
	if (!OXTGPathCreateMutable(t_path))
		return;
	
	OXTGPathAddEllipse(t_path, *OXTCanvasPointGet(p_center), OXTGSizeMake(p_radius_x, p_radius_y), 0);
	if (OXTGPathIsValid(t_path))
		OXTCanvasPathMakeWithOXTGPath(t_path, r_path);
	
	OXTGPathRelease(t_path);
}

OXT_DLLEXPORT_DEF
void OXTCanvasPathMakeWithEllipseWithRadiiAsList(OXTCanvasPointRef p_center, OXTProperListRef p_radii, OXTCanvasPathRef &r_path)
{
	OXTGPoint t_radii;
	if (!OXTProperListToRadii(p_radii, t_radii))
		return;
	
	OXTCanvasPathMakeWithEllipse(p_center, t_radii.x, t_radii.y, r_path);
}

OXT_DLLEXPORT_DEF
void OXTCanvasPathMakeWithCircle(OXTCanvasPointRef p_center, OXTCanvasFloat p_radius, OXTCanvasPathRef &r_path)
{
	OXTCanvasPathMakeWithEllipse(p_center, p_radius, p_radius, r_path);
}

OXT_DLLEXPORT_DEF
void OXTCanvasPathMakeWithLine(OXTCanvasPointRef p_start, OXTCanvasPointRef p_end, OXTCanvasPathRef &r_path)
{
	OXTGPathRef t_path;
	t_path = nil;
	
	if (!OXTGPathCreateMutable(t_path))
		return;
	
	OXTGPathAddLine(t_path, *OXTCanvasPointGet(p_start), *OXTCanvasPointGet(p_end));
	if (OXTGPathIsValid(t_path))
		OXTCanvasPathMakeWithOXTGPath(t_path, r_path);
	
	OXTGPathRelease(t_path);
}

bool OXTCanvasPointsListToOXTGPoints(OXTProperListRef p_points, OXTGPoint *&r_points)
{
	bool t_success;
	t_success = true;
	
	OXTGPoint *t_points;
	t_points = nil;
	
	uint32_t t_point_count;
	t_point_count = OXTProperListGetLength(p_points);
	
	if (t_success)
		t_success = OXTMemoryNewArray(t_point_count, t_points);
	
	for (uint32_t i = 0; t_success && i < t_point_count; i++)
	{
		OXTValueRef t_value;
		t_value = OXTProperListFetchElementAtIndex(p_points, i);
		
		if (OXTValueGetTypeInfo(t_value) == kOXTCanvasPointTypeInfo)
		{
			OXTCanvasPointGetOXTGPoint((OXTCanvasPointRef)t_value, t_points[i]);
		}
		else
		{
			OXTCanvasThrowError(kOXTCanvasPathPointListFormatErrorTypeInfo);
			t_success = false;
		}
	}
	
	if (t_success)
		r_points = t_points;
	else
		OXTMemoryDeleteArray(t_points);
	
	return t_success;
}

OXT_DLLEXPORT_DEF
void OXTCanvasPathMakeWithPoints(bool p_close, OXTProperListRef p_points, OXTCanvasPathRef &r_path)
{
	bool t_success;
	t_success = true;
	
	OXTGPathRef t_path;
	t_path = nil;
	
	if (t_success)
		t_success = OXTGPathCreateMutable(t_path);
	
	OXTGPoint *t_points;
	t_points = nil;
	
	if (t_success)
		t_success = OXTCanvasPointsListToOXTGPoints(p_points, t_points);
	
	if (t_success)
	{
		if (p_close)
			OXTGPathAddPolygon(t_path, t_points, OXTProperListGetLength(p_points));
		else
			OXTGPathAddPolyline(t_path, t_points, OXTProperListGetLength(p_points));
		
		t_success = OXTGPathIsValid(t_path);
	}
	
	if (t_success)
		OXTCanvasPathMakeWithOXTGPath(t_path, r_path);
	
	OXTGPathRelease(t_path);
	OXTMemoryDeleteArray(t_points);
}

static void OXTCanvasPathMakeWithArcWithRadii(const OXTGPoint &p_center, OXTGFloat p_radius_x, OXTGFloat p_radius_y, OXTCanvasFloat p_start_angle, OXTCanvasFloat p_end_angle, OXTCanvasPathRef &r_path)
{
	OXTGPathRef t_path;
	t_path = nil;
	
	if (!OXTGPathCreateMutable(t_path))
		return;
	
	OXTGPathAddArc(t_path, p_center, OXTGSizeMake(p_radius_x, p_radius_y), 0, p_start_angle, p_end_angle);
	if (OXTGPathIsValid(t_path))
		OXTCanvasPathMakeWithOXTGPath(t_path, r_path);
	
	OXTGPathRelease(t_path);
}

OXT_DLLEXPORT_DEF
void OXTCanvasPathMakeWithArcWithRadius(OXTCanvasPointRef p_center, OXTCanvasFloat p_radius, OXTCanvasFloat p_start_angle, OXTCanvasFloat p_end_angle, OXTCanvasPathRef &r_path)
{
	OXTCanvasPathMakeWithArcWithRadii(*OXTCanvasPointGet(p_center), p_radius, p_radius, p_start_angle, p_end_angle, r_path);
}

OXT_DLLEXPORT_DEF
void OXTCanvasPathMakeWithArcWithRadiiAsList(OXTCanvasPointRef p_center, OXTProperListRef p_radii, OXTCanvasFloat p_start_angle, OXTCanvasFloat p_end_angle, OXTCanvasPathRef &r_path)
{
	OXTGPoint t_radii;
	if (!OXTProperListToRadii(p_radii, t_radii))
		return;
	
	OXTCanvasPathMakeWithArcWithRadii(*OXTCanvasPointGet(p_center), t_radii.x, t_radii.y, p_start_angle, p_end_angle, r_path);
}

static void OXTCanvasPathMakeWithSectorWithRadii(const OXTGPoint &p_center, OXTGFloat p_radius_x, OXTGFloat p_radius_y, OXTCanvasFloat p_start_angle, OXTCanvasFloat p_end_angle, OXTCanvasPathRef &r_path)
{
	OXTGPathRef t_path;
	t_path = nil;
	
	if (!OXTGPathCreateMutable(t_path))
		return;
	
	OXTGPathAddArc(t_path, p_center, OXTGSizeMake(p_radius_x, p_radius_y), 0, p_start_angle, p_end_angle);
	OXTGPathLineTo(t_path, p_center);
	OXTGPathCloseSubpath(t_path);
	if (OXTGPathIsValid(t_path))
		OXTCanvasPathMakeWithOXTGPath(t_path, r_path);
	
	OXTGPathRelease(t_path);
}

OXT_DLLEXPORT_DEF
void OXTCanvasPathMakeWithSectorWithRadius(OXTCanvasPointRef p_center, OXTCanvasFloat p_radius, OXTCanvasFloat p_start_angle, OXTCanvasFloat p_end_angle, OXTCanvasPathRef &r_path)
{
	OXTCanvasPathMakeWithSectorWithRadii(*OXTCanvasPointGet(p_center), p_radius, p_radius, p_start_angle, p_end_angle, r_path);
}

OXT_DLLEXPORT_DEF
void OXTCanvasPathMakeWithSectorWithRadiiAsList(OXTCanvasPointRef p_center, OXTProperListRef p_radii, OXTCanvasFloat p_start_angle, OXTCanvasFloat p_end_angle, OXTCanvasPathRef &r_path)
{
	OXTGPoint t_radii;
	if (!OXTProperListToRadii(p_radii, t_radii))
		return;
	
	OXTCanvasPathMakeWithSectorWithRadii(*OXTCanvasPointGet(p_center), t_radii.x, t_radii.y, p_start_angle, p_end_angle, r_path);
}

static void OXTCanvasPathMakeWithSegmentWithRadii(const OXTGPoint &p_center, OXTGFloat p_radius_x, OXTGFloat p_radius_y, OXTCanvasFloat p_start_angle, OXTCanvasFloat p_end_angle, OXTCanvasPathRef &r_path)
{
	OXTGPathRef t_path;
	t_path = nil;
	
	if (!OXTGPathCreateMutable(t_path))
		return;
	
	OXTGPathAddArc(t_path, p_center, OXTGSizeMake(p_radius_x, p_radius_y), 0, p_start_angle, p_end_angle);
	OXTGPathCloseSubpath(t_path);
	if (OXTGPathIsValid(t_path))
		OXTCanvasPathMakeWithOXTGPath(t_path, r_path);
	
	OXTGPathRelease(t_path);
}

OXT_DLLEXPORT_DEF
void OXTCanvasPathMakeWithSegmentWithRadius(OXTCanvasPointRef p_center, OXTCanvasFloat p_radius, OXTCanvasFloat p_start_angle, OXTCanvasFloat p_end_angle, OXTCanvasPathRef &r_path)
{
	OXTCanvasPathMakeWithSegmentWithRadii(*OXTCanvasPointGet(p_center), p_radius, p_radius, p_start_angle, p_end_angle, r_path);
}

OXT_DLLEXPORT_DEF
void OXTCanvasPathMakeWithSegmentWithRadiiAsList(OXTCanvasPointRef p_center, OXTProperListRef p_radii, OXTCanvasFloat p_start_angle, OXTCanvasFloat p_end_angle, OXTCanvasPathRef &r_path)
{
	OXTGPoint t_radii;
	if (!OXTProperListToRadii(p_radii, t_radii))
		return;
	
	OXTCanvasPathMakeWithSegmentWithRadii(*OXTCanvasPointGet(p_center), t_radii.x, t_radii.y, p_start_angle, p_end_angle, r_path);
}

// Properties

void OXTCanvasPathSetOXTGPath(OXTGPathRef p_path, OXTCanvasPathRef &x_path)
{
	OXTCanvasPathRef t_path;
	if (!OXTCanvasPathCreateWithOXTGPath(p_path, t_path))
		return;
	OXTValueAssign(x_path, t_path);
	OXTValueRelease(t_path);
}

static bool OXTCanvasPathCountSubpathsCallback(void *p_context, OXTGPathCommand p_command, OXTGPoint *p_points, uint32_t p_point_count)
{
	if (p_command == kOXTGPathCommandMoveTo)
		(*static_cast<integer_t *>(p_context))++;
	
	return true;
}

// The first subpath is 0
OXT_DLLEXPORT_DEF
void OXTCanvasPathGetSubpaths(integer_t p_start, integer_t p_end, OXTCanvasPathRef p_path, OXTCanvasPathRef &r_subpaths)
{
	// A last subpath below 0 is counted from the end of the path, -1 being the last
	// one, and so is then a first one below 0
	if (p_end < 0)
	{
		integer_t t_count;
		t_count = 0;
		if (!OXTGPathIterate(*OXTCanvasPathGet(p_path), OXTCanvasPathCountSubpathsCallback, &t_count))
			return;
		
		p_end += t_count;
		if (p_start < 0)
			p_start = OXTMax(p_start + t_count, 0);
	}
	
	OXTGPathRef t_path;
	t_path = nil;
	
	if (!OXTGPathMutableCopySubpaths(*OXTCanvasPathGet(p_path), p_start, p_end, t_path))
		return;
	
	OXTCanvasPathMakeWithOXTGPath(t_path, r_subpaths);
	OXTGPathRelease(t_path);
}

OXT_DLLEXPORT_DEF
void OXTCanvasPathGetSubpath(integer_t p_index, OXTCanvasPathRef p_path, OXTCanvasPathRef &r_subpath)
{
	OXTCanvasPathGetSubpaths(p_index, p_index, p_path, r_subpath);
}

OXT_DLLEXPORT_DEF
void OXTCanvasPathGetBoundingBox(OXTCanvasPathRef p_path, OXTCanvasRectangleRef &r_bounds)
{
	OXTGRectangle t_rect;
	// (one that libgraphics could not make has nothing to be around)
	if (!OXTGPathGetBoundingBox(*OXTCanvasPathGet(p_path), t_rect))
		t_rect = OXTGRectangleMake(0.0f, 0.0f, 0.0f, 0.0f);
	
	OXTOrThrow(OXTCanvasRectangleCreateWithOXTGRectangle(t_rect, r_bounds));
}

OXT_DLLEXPORT_DEF
void OXTCanvasPathGetInstructionsAsString(OXTCanvasPathRef p_path, OXTStringRef &r_instruction_string)
{
	OXTAutoStringRef t_instruction_string;
	if (OXTGPathGetSVGData(OXTCanvasPathGetOXTGPath(p_path), &t_instruction_string))
		r_instruction_string = OXTValueRetain(*t_instruction_string);
}

// Operations

void OXTCanvasPathTransform(OXTCanvasPathRef &x_path, const OXTGAffineTransform &p_transform)
{
	// Path transformations are applied immediately
	bool t_success;
	t_success = true;
	
	OXTGPathRef t_path;
	t_path = nil;

	if (t_success)
	{
		OXTGPathMutableCopy(*OXTCanvasPathGet(x_path), t_path);
		t_success = OXTGPathIsValid(t_path);
	}
	
	if (t_success)
		t_success = OXTGPathTransform(t_path, p_transform);
	
	if (t_success)
		OXTCanvasPathSetOXTGPath(t_path, x_path);
	
	OXTGPathRelease(t_path);
}

OXT_DLLEXPORT_DEF
void OXTCanvasPathTransform(OXTCanvasPathRef &x_path, OXTCanvasTransformRef p_transform)
{
	OXTCanvasPathTransform(x_path, *OXTCanvasTransformGet(p_transform));
}

OXT_DLLEXPORT_DEF
void OXTCanvasPathScale(OXTCanvasPathRef &x_path, OXTCanvasFloat p_xscale, OXTCanvasFloat p_yscale)
{
	OXTCanvasPathTransform(x_path, OXTGAffineTransformMakeScale(p_xscale, p_yscale));
}

OXT_DLLEXPORT_DEF
void OXTCanvasPathScaleWithList(OXTCanvasPathRef &x_path, OXTProperListRef p_scale)
{
	OXTGPoint t_scale;
	if (!OXTProperListToScale(p_scale, t_scale))
		return;
	
	OXTCanvasPathScale(x_path, t_scale.x, t_scale.y);
}

OXT_DLLEXPORT_DEF
void OXTCanvasPathRotate(OXTCanvasPathRef &x_path, OXTCanvasFloat p_angle)
{
	OXTCanvasPathTransform(x_path, OXTGAffineTransformMakeRotation(OXTCanvasAngleToDegrees(p_angle)));
}

OXT_DLLEXPORT_DEF
void OXTCanvasPathTranslate(OXTCanvasPathRef &x_path, OXTCanvasFloat p_x, OXTCanvasFloat p_y)
{
	OXTCanvasPathTransform(x_path, OXTGAffineTransformMakeTranslation(p_x, p_y));
}

OXT_DLLEXPORT_DEF
void OXTCanvasPathTranslateWithList(OXTCanvasPathRef &x_path, OXTProperListRef p_translation)
{
	OXTGPoint t_translation;
	if (!OXTProperListToTranslation(p_translation, t_translation))
		return;
	
	OXTCanvasPathTranslate(x_path, t_translation.x, t_translation.y);
}

OXT_DLLEXPORT_DEF
void OXTCanvasPathAddPath(OXTCanvasPathRef p_source, OXTCanvasPathRef &x_dest)
{
	bool t_success;
	t_success = true;
	
	OXTGPathRef t_path;
	t_path = nil;
	
	if (t_success)
	{
		OXTGPathMutableCopy(*OXTCanvasPathGet(x_dest), t_path);
		t_success = OXTGPathIsValid(t_path);
	}
	
	if (t_success)
	{
		OXTGPathAddPath(t_path, *OXTCanvasPathGet(p_source));
		t_success = OXTGPathIsValid(t_path);
	}
	
	if (t_success)
		OXTCanvasPathSetOXTGPath(t_path, x_dest);
	
	OXTGPathRelease(t_path);
}

OXT_DLLEXPORT_DEF
void OXTCanvasPathMoveTo(OXTCanvasPointRef p_point, OXTCanvasPathRef &x_path)
{
	bool t_success;
	t_success = true;
	
	OXTGPathRef t_path;
	t_path = nil;
	
	if (t_success)
	{
		OXTGPathMutableCopy(*OXTCanvasPathGet(x_path), t_path);
		t_success = OXTGPathIsValid(t_path);
	}
	
	if (t_success)
	{
		OXTGPathMoveTo(t_path, *OXTCanvasPointGet(p_point));
		t_success = OXTGPathIsValid(t_path);
	}
	
	if (t_success)
		OXTCanvasPathSetOXTGPath(t_path, x_path);
	
	OXTGPathRelease(t_path);
}

OXT_DLLEXPORT_DEF
void OXTCanvasPathLineTo(OXTCanvasPointRef p_point, OXTCanvasPathRef &x_path)
{
	bool t_success;
	t_success = true;
	
	OXTGPathRef t_path;
	t_path = nil;
	
	if (t_success)
	{
		OXTGPathMutableCopy(*OXTCanvasPathGet(x_path), t_path);
		t_success = OXTGPathIsValid(t_path);
	}
	
	if (t_success)
	{
		OXTGPathLineTo(t_path, *OXTCanvasPointGet(p_point));
		t_success = OXTGPathIsValid(t_path);
	}
	
	if (t_success)
		OXTCanvasPathSetOXTGPath(t_path, x_path);
	
	OXTGPathRelease(t_path);
}

OXT_DLLEXPORT_DEF
void OXTCanvasPathCurveThroughPoint(OXTCanvasPointRef p_through, OXTCanvasPointRef p_to, OXTCanvasPathRef &x_path)
{
	bool t_success;
	t_success = true;
	
	OXTGPathRef t_path;
	t_path = nil;
	
	if (t_success)
	{
		OXTGPathMutableCopy(*OXTCanvasPathGet(x_path), t_path);
		t_success = OXTGPathIsValid(t_path);
	}
	
	if (t_success)
	{
		OXTGPathQuadraticTo(t_path, *OXTCanvasPointGet(p_through), *OXTCanvasPointGet(p_to));
		t_success = OXTGPathIsValid(t_path);
	}
	
	if (t_success)
		OXTCanvasPathSetOXTGPath(t_path, x_path);
	
	OXTGPathRelease(t_path);
}

OXT_DLLEXPORT_DEF
void OXTCanvasPathCurveThroughPoints(OXTCanvasPointRef p_through_a, OXTCanvasPointRef p_through_b, OXTCanvasPointRef p_to, OXTCanvasPathRef &x_path)
{
	bool t_success;
	t_success = true;
	
	OXTGPathRef t_path;
	t_path = nil;
	
	if (t_success)
	{
		OXTGPathMutableCopy(*OXTCanvasPathGet(x_path), t_path);
		t_success = OXTGPathIsValid(t_path);
	}
	
	if (t_success)
	{
		OXTGPathCubicTo(t_path, *OXTCanvasPointGet(p_through_a), *OXTCanvasPointGet(p_through_b), *OXTCanvasPointGet(p_to));
		t_success = OXTGPathIsValid(t_path);
	}
	
	if (t_success)
		OXTCanvasPathSetOXTGPath(t_path, x_path);
	
	OXTGPathRelease(t_path);
}

OXT_DLLEXPORT_DEF
void OXTCanvasPathClosePath(OXTCanvasPathRef &x_path)
{
	bool t_success;
	t_success = true;
	
	OXTGPathRef t_path;
	t_path = nil;
	
	if (t_success)
	{
		OXTGPathMutableCopy(*OXTCanvasPathGet(x_path), t_path);
		t_success = OXTGPathIsValid(t_path);
	}
	
	if (t_success)
	{
		OXTGPathCloseSubpath(t_path);
		t_success = OXTGPathIsValid(t_path);
	}
	
	if (t_success)
		OXTCanvasPathSetOXTGPath(t_path, x_path);
	
	OXTGPathRelease(t_path);
}

OXT_DLLEXPORT_DEF
void OXTCanvasPathArcTo(OXTCanvasPointRef p_tangent, OXTCanvasPointRef p_to, OXTCanvasFloat p_radius, OXTCanvasPathRef &x_path)
{
	bool t_success;
	t_success = true;
	
	OXTGPathRef t_path;
	t_path = nil;
	
	if (t_success)
	{
		OXTGPathMutableCopy(*OXTCanvasPathGet(x_path), t_path);
		t_success = OXTGPathIsValid(t_path);
	}
	
	if (t_success)
	{
		OXTGPathArcToTangent(t_path, *OXTCanvasPointGet(p_tangent), *OXTCanvasPointGet(p_to), p_radius);
		t_success = OXTGPathIsValid(t_path);
	}
	
	if (t_success)
		OXTCanvasPathSetOXTGPath(t_path, x_path);
	
	OXTGPathRelease(t_path);
}

OXT_DLLEXPORT_DEF
void OXTCanvasPathEllipticArcToWithFlagsWithRadiiAsList(OXTCanvasPointRef p_to, OXTProperListRef p_radii, OXTCanvasFloat p_rotation, bool p_largest, bool p_clockwise, OXTCanvasPathRef &x_path)
{
	bool t_success;
	t_success = true;
	
	OXTGPathRef t_path;
	t_path = nil;
	
	if (t_success)
	{
		OXTGPathMutableCopy(*OXTCanvasPathGet(x_path), t_path);
		t_success = OXTGPathIsValid(t_path);
	}
	
	OXTGPoint t_radii;
	if (t_success)
		t_success = OXTProperListToRadii(p_radii, t_radii);
	
	if (t_success)
	{
		OXTGPathArcTo(t_path, OXTGSizeMake(t_radii.x, t_radii.y), p_rotation, p_largest, p_clockwise, *OXTCanvasPointGet(p_to));
		t_success = OXTGPathIsValid(t_path);
	}
	
	if (t_success)
		OXTCanvasPathSetOXTGPath(t_path, x_path);
	
	OXTGPathRelease(t_path);
}

OXT_DLLEXPORT_DEF
void OXTCanvasPathEllipticArcToWithRadiiAsList(OXTCanvasPointRef p_to, OXTProperListRef p_radii, OXTCanvasFloat p_rotation, OXTCanvasPathRef &x_path)
{
	bool t_success;
	t_success = true;
	
	OXTGPathRef t_path;
	t_path = nil;
	
	if (t_success)
	{
		OXTGPathMutableCopy(*OXTCanvasPathGet(x_path), t_path);
		t_success = OXTGPathIsValid(t_path);
	}
	
	OXTGPoint t_radii;
	if (t_success)
		t_success = OXTProperListToRadii(p_radii, t_radii);
	
	if (t_success)
	{
		OXTGPathArcToBestFit(t_path, OXTGSizeMake(t_radii.x, t_radii.y), p_rotation, *OXTCanvasPointGet(p_to));
		t_success = OXTGPathIsValid(t_path);
	}
	
	if (t_success)
		OXTCanvasPathSetOXTGPath(t_path, x_path);
	
	OXTGPathRelease(t_path);
}



////////////////////////////////////////////////////////////////////////////////

// Effect

bool OXTCanvasEffectHasSizeAndSpread(OXTCanvasEffectType p_type)
{
	return p_type == kOXTCanvasEffectTypeInnerShadow || p_type == kOXTCanvasEffectTypeOuterShadow || p_type == kOXTCanvasEffectTypeInnerGlow || p_type == kOXTCanvasEffectTypeOuterGlow;
}

bool OXTCanvasEffectHasDistanceAndAngle(OXTCanvasEffectType p_type)
{
	return p_type == kOXTCanvasEffectTypeInnerShadow || p_type == kOXTCanvasEffectTypeOuterShadow;
}

bool OXTCanvasEffectHasKnockOut(OXTCanvasEffectType p_type)
{
	return p_type == kOXTCanvasEffectTypeOuterShadow;
}

bool OXTCanvasEffectHasSource(OXTCanvasEffectType p_type)
{
	return p_type == kOXTCanvasEffectTypeInnerGlow;
}

//////////

static void __OXTCanvasEffectDestroy(OXTValueRef p_value)
{
	OXTValueRelease(OXTCanvasEffectGet((OXTCanvasEffectRef)p_value)->color);
}

static bool __OXTCanvasEffectCopy(OXTValueRef p_value, bool p_release, OXTValueRef &r_copy)
{
	if (p_release)
		r_copy = p_value;
	else
		r_copy = OXTValueRetain(p_value);
	
	return true;
}

static bool __OXTCanvasEffectEqual(OXTValueRef p_left, OXTValueRef p_right)
{
	if (p_left == p_right)
		return true;
	
	__OXTCanvasEffectImpl *t_left, *t_right;
	t_left = OXTCanvasEffectGet((OXTCanvasEffectRef)p_left);
	t_right = OXTCanvasEffectGet((OXTCanvasEffectRef)p_right);
	
	if (t_left->type != t_right->type)
		return false;
	
	if (!OXTValueIsEqualTo(t_left->color, t_right->color) || t_left->blend_mode != t_right->blend_mode)
		return false;
	
	if (OXTCanvasEffectHasSizeAndSpread(t_left->type) &&
		(t_left->size != t_right->size || t_left->spread != t_right->spread))
		return false;

	if (OXTCanvasEffectHasDistanceAndAngle(t_left->type) &&
		(t_left->distance != t_right->distance || t_left->angle != t_right->angle))
		return false;
	
	if (OXTCanvasEffectHasKnockOut(t_left->type) &&
		(t_left->knockout != t_right->knockout))
		return false;
	
	if (OXTCanvasEffectHasSource(t_left->type) &&
		(t_left->source != t_right->source))
		return false;
	
	return true;
}

static hash_t __OXTCanvasEffectHash(OXTValueRef p_value)
{
	__OXTCanvasEffectImpl *t_effect;
	t_effect = OXTCanvasEffectGet((OXTCanvasEffectRef)p_value);
	
	hash_t t_hash;
	t_hash = OXTHashInteger(t_effect->type) ^ OXTValueHash(t_effect->color) ^ OXTHashInteger(t_effect->blend_mode);
	
	if (OXTCanvasEffectHasSizeAndSpread(t_effect->type))
		t_hash ^= OXTHashDouble(t_effect->size) ^ OXTHashDouble(t_effect->spread);

	if (OXTCanvasEffectHasDistanceAndAngle(t_effect->type))
		t_hash ^= OXTHashDouble(t_effect->distance) ^ OXTHashDouble(t_effect->angle);

	if (OXTCanvasEffectHasKnockOut(t_effect->type))
		t_hash ^= OXTHashInteger(t_effect->knockout);

	if (OXTCanvasEffectHasSource(t_effect->type))
		t_hash ^= OXTHashInteger(t_effect->source);
	
	return t_hash;
}

static bool __OXTCanvasEffectDescribe(OXTValueRef p_value, OXTStringRef &r_desc)
{
	return OXTStringCopy (OXTSTR("<effect>"), r_desc);
}

bool OXTCanvasEffectCreate(const __OXTCanvasEffectImpl &p_effect, OXTCanvasEffectRef &r_effect)
{
	bool t_success;
	t_success = true;
	
	OXTCanvasEffectRef t_effect;
	t_effect = nil;
	
	if (t_success)
		t_success = OXTValueCreateCustom(kOXTCanvasEffectTypeInfo, sizeof(__OXTCanvasEffectImpl), t_effect);
	
	if (t_success)
	{
		*OXTCanvasEffectGet(t_effect) = p_effect;
		OXTValueRetain(OXTCanvasEffectGet(t_effect)->color);
		t_success = OXTValueInter(t_effect, r_effect);
	}
	
	OXTValueRelease(t_effect);
	
	return t_success;
}

__OXTCanvasEffectImpl *OXTCanvasEffectGet(OXTCanvasEffectRef p_effect)
{
	return (__OXTCanvasEffectImpl*)OXTValueGetExtraBytesPtr(p_effect);
}

//////////

OXT_DLLEXPORT_DEF
void OXTCanvasEffectEvaluateType(integer_t p_type, integer_t& r_type)
{
	r_type = p_type;
}

// Constructors

void OXTCanvasEffectDefault(OXTCanvasEffectType p_type, __OXTCanvasEffectImpl &x_effect)
{
	x_effect.color = kOXTCanvasColorBlack;
	x_effect.blend_mode = kOXTGBlendModeSourceOver;
	
	if (OXTCanvasEffectHasSizeAndSpread(p_type))
	{
		x_effect.size = 5;
		x_effect.spread = 0;
	}
	
	if (OXTCanvasEffectHasDistanceAndAngle(p_type))
	{
		x_effect.distance = 5;
		x_effect.angle = 60;
	}
	
	if (OXTCanvasEffectHasKnockOut(p_type))
	{
		x_effect.knockout = true;
	}
	
	if (OXTCanvasEffectHasSource(p_type))
	{
		x_effect.source = kOXTCanvasEffectSourceEdge;
	}
}

OXT_DLLEXPORT_DEF
void OXTCanvasEffectMake(integer_t p_type, OXTCanvasEffectRef &r_effect)
{
	__OXTCanvasEffectImpl t_effect;
	t_effect.type = (OXTCanvasEffectType)p_type;
	
	// Set default values for the effect type
	OXTCanvasEffectDefault(t_effect.type, t_effect);
	
	OXTCanvasEffectCreate(t_effect, r_effect);
}

//////////

bool OXTCanvasEffectThrowPropertyInvalidValueError(OXTCanvasEffectProperty p_property, OXTValueRef p_value)
{
	OXTStringRef t_prop_name;
	if (!OXTCanvasEffectPropertyToString(p_property, t_prop_name))
	{
		return false;
	}
	
	return OXTErrorCreateAndThrow(kOXTCanvasEffectPropertyInvalidValueErrorTypeInfo,
								 "property", t_prop_name,
								 "value", p_value,
								 nil);
}

bool OXTCanvasEffectThrowPropertyNotAvailableError(OXTCanvasEffectProperty p_property, OXTCanvasEffectType p_type)
{
	OXTStringRef t_prop_name;
	if (!OXTCanvasEffectPropertyToString(p_property, t_prop_name))
	{
		return false;
	}
	
	OXTStringRef t_type_name;
	if (!OXTCanvasEffectTypeToString(p_type, t_type_name))
	{
		return false;
	}
	
	return OXTErrorCreateAndThrow(kOXTCanvasEffectPropertyNotAvailableErrorTypeInfo,
								 "property", t_prop_name,
								 "type", t_type_name,
								 nil);
}

bool OXTCanvasEffectSetBlendModeProperty(__OXTCanvasEffectImpl &x_effect, OXTStringRef p_blend_mode)
{
	OXTGBlendMode t_mode;
	if (!OXTCanvasBlendModeFromString(p_blend_mode, t_mode))
		return OXTCanvasEffectThrowPropertyInvalidValueError(kOXTCanvasEffectPropertyBlendMode, p_blend_mode);
	
	x_effect.blend_mode = t_mode;
	
	return true;
}

bool OXTCanvasEffectSetSizeProperty(__OXTCanvasEffectImpl &x_effect, OXTCanvasFloat p_size)
{
	if (!OXTCanvasEffectHasSizeAndSpread(x_effect.type))
		return OXTCanvasEffectThrowPropertyNotAvailableError(kOXTCanvasEffectPropertySize, x_effect.type);
	
	x_effect.size = p_size;
	
	return true;
}

bool OXTCanvasEffectSetSpreadProperty(__OXTCanvasEffectImpl &x_effect, OXTCanvasFloat p_spread)
{
	if (!OXTCanvasEffectHasSizeAndSpread(x_effect.type))
		return OXTCanvasEffectThrowPropertyNotAvailableError(kOXTCanvasEffectPropertySpread, x_effect.type);
	
	x_effect.spread = p_spread;
	
	return true;
}

bool OXTCanvasEffectSetDistanceProperty(__OXTCanvasEffectImpl &x_effect, OXTCanvasFloat p_distance)
{
	if (!OXTCanvasEffectHasDistanceAndAngle(x_effect.type))
		return OXTCanvasEffectThrowPropertyNotAvailableError(kOXTCanvasEffectPropertyDistance, x_effect.type);
	
	x_effect.distance = p_distance;
	
	return true;
}

bool OXTCanvasEffectSetAngleProperty(__OXTCanvasEffectImpl &x_effect, OXTCanvasFloat p_angle)
{
	if (!OXTCanvasEffectHasDistanceAndAngle(x_effect.type))
		return OXTCanvasEffectThrowPropertyNotAvailableError(kOXTCanvasEffectPropertyAngle, x_effect.type);
	
	x_effect.angle = p_angle;
	
	return true;
}

bool OXTCanvasEffectSetKnockOutProperty(__OXTCanvasEffectImpl &x_effect, bool p_knockout)
{
	if (!OXTCanvasEffectHasKnockOut(x_effect.type))
		return OXTCanvasEffectThrowPropertyNotAvailableError(kOXTCanvasEffectPropertyKnockOut, x_effect.type);
	
	x_effect.knockout = p_knockout;
	
	return true;
}

bool OXTCanvasEffectSetSourceProperty(__OXTCanvasEffectImpl &x_effect, OXTStringRef p_source)
{
	if (!OXTCanvasEffectHasSource(x_effect.type))
		return OXTCanvasEffectThrowPropertyNotAvailableError(kOXTCanvasEffectPropertySource, x_effect.type);
	
	OXTCanvasEffectSource t_source;
	if (!OXTCanvasEffectSourceFromString(p_source, t_source))
		return OXTCanvasEffectThrowPropertyInvalidValueError(kOXTCanvasEffectPropertySource, p_source);
	
	x_effect.source = t_source;
	
	return true;
}

OXT_DLLEXPORT_DEF
void OXTCanvasEffectMakeWithPropertyArray(integer_t p_type, OXTArrayRef p_properties, OXTCanvasEffectRef &r_effect)
{
	bool t_success;
	t_success = true;
	
	__OXTCanvasEffectImpl t_effect;
	t_effect.type = (OXTCanvasEffectType)p_type;
	
	// Set default values for the effect type
	OXTCanvasEffectDefault(t_effect.type, t_effect);
	
	uintptr_t t_iter;
	t_iter = 0;
	
	OXTNameRef t_key;
	OXTValueRef t_value;
	
	// Set effect properties from the array
	while (t_success && OXTArrayIterate(p_properties, t_iter, t_key, t_value))
	{
		OXTCanvasEffectProperty t_property;
		if (!OXTCanvasEffectPropertyFromString(OXTNameGetString(t_key), t_property))
		{
			t_success = OXTErrorCreateAndThrow(kOXTCanvasEffectInvalidPropertyErrorTypeInfo,
											  "property", t_key,
											  nil);
			break;
		}
		
		switch (t_property)
		{
			case kOXTCanvasEffectPropertyColor:
				if (OXTValueGetTypeInfo(t_value) != kOXTCanvasColorTypeInfo)
					t_success = OXTCanvasEffectThrowPropertyInvalidValueError(t_property, t_value);
				else
					t_effect.color = (OXTCanvasColorRef)t_value;
				break;
				
			case kOXTCanvasEffectPropertyBlendMode:
				if (OXTValueGetTypeCode(t_value) != kOXTValueTypeCodeString)
					t_success = OXTCanvasEffectThrowPropertyInvalidValueError(t_property, t_value);
				else
					t_success = OXTCanvasEffectSetBlendModeProperty(t_effect, (OXTStringRef)t_value);
				break;
				
			case kOXTCanvasEffectPropertySize:
				if (OXTValueGetTypeCode(t_value) != kOXTValueTypeCodeNumber)
					t_success = OXTCanvasEffectThrowPropertyInvalidValueError(t_property, t_value);
				else
					t_success = OXTCanvasEffectSetSizeProperty(t_effect, OXTNumberFetchAsReal((OXTNumberRef)t_value));
				break;
				
			case kOXTCanvasEffectPropertySpread:
				if (OXTValueGetTypeCode(t_value) != kOXTValueTypeCodeNumber)
					t_success = OXTCanvasEffectThrowPropertyInvalidValueError(t_property, t_value);
				else
					t_success = OXTCanvasEffectSetSpreadProperty(t_effect, OXTNumberFetchAsReal((OXTNumberRef)t_value));
				break;
				
			case kOXTCanvasEffectPropertyDistance:
				if (OXTValueGetTypeCode(t_value) != kOXTValueTypeCodeNumber)
					t_success = OXTCanvasEffectThrowPropertyInvalidValueError(t_property, t_value);
				else
					t_success = OXTCanvasEffectSetDistanceProperty(t_effect, OXTNumberFetchAsReal((OXTNumberRef)t_value));
				break;
				
			case kOXTCanvasEffectPropertyAngle:
				if (OXTValueGetTypeCode(t_value) != kOXTValueTypeCodeNumber)
					t_success = OXTCanvasEffectThrowPropertyInvalidValueError(t_property, t_value);
				else
					t_success = OXTCanvasEffectSetAngleProperty(t_effect, OXTNumberFetchAsReal((OXTNumberRef)t_value));
				break;
				
			case kOXTCanvasEffectPropertyKnockOut:
				if (OXTValueGetTypeCode(t_value) != kOXTValueTypeCodeBoolean)
					t_success = OXTCanvasEffectThrowPropertyInvalidValueError(t_property, t_value);
				else
					t_success = OXTCanvasEffectSetKnockOutProperty(t_effect, kOXTTrue == t_value);
				break;
				
			case kOXTCanvasEffectPropertySource:
				if (OXTValueGetTypeCode(t_value) != kOXTValueTypeCodeString)
					t_success = OXTCanvasEffectThrowPropertyInvalidValueError(t_property, t_value);
				else
					t_success = OXTCanvasEffectSetSourceProperty(t_effect, (OXTStringRef)t_value);
				break;
		}
	}
	
	if (t_success)
		OXTOrThrow(OXTCanvasEffectCreate(t_effect, r_effect));
}

//////////

// Properties

void OXTCanvasEffectSet(const __OXTCanvasEffectImpl &p_effect, OXTCanvasEffectRef &x_effect)
{
	OXTCanvasEffectRef t_effect;
	t_effect = nil;
	
	if (!OXTCanvasEffectCreate(p_effect, t_effect))
		return;
	
	OXTValueAssign(x_effect, t_effect);
	OXTValueRelease(t_effect);
}

OXT_DLLEXPORT_DEF
void OXTCanvasEffectGetTypeAsString(OXTCanvasEffectRef p_effect, OXTStringRef &r_type)
{
	OXTOrThrow(OXTCanvasEffectTypeToString(OXTCanvasEffectGet(p_effect)->type, r_type));
}

OXT_DLLEXPORT_DEF
void OXTCanvasEffectGetColor(OXTCanvasEffectRef p_effect, OXTCanvasColorRef &r_color)
{
	r_color = OXTValueRetain(OXTCanvasEffectGet(p_effect)->color);
}

OXT_DLLEXPORT_DEF
void OXTCanvasEffectSetColor(OXTCanvasColorRef p_color, OXTCanvasEffectRef &x_effect)
{
	__OXTCanvasEffectImpl t_effect;
	t_effect = *OXTCanvasEffectGet(x_effect);
	t_effect.color = p_color;
	OXTCanvasEffectSet(t_effect, x_effect);
}

OXT_DLLEXPORT_DEF
void OXTCanvasEffectGetBlendModeAsString(OXTCanvasEffectRef p_effect, OXTStringRef &r_blend_mode)
{
	OXTOrThrow(OXTCanvasBlendModeToString(OXTCanvasEffectGet(p_effect)->blend_mode, r_blend_mode));
}

OXT_DLLEXPORT_DEF
void OXTCanvasEffectSetBlendModeAsString(OXTStringRef p_blend_mode, OXTCanvasEffectRef &x_effect)
{
	__OXTCanvasEffectImpl t_effect;
	t_effect = *OXTCanvasEffectGet(x_effect);
	
	if (!OXTCanvasEffectSetBlendModeProperty(t_effect, p_blend_mode))
		return;

	OXTCanvasEffectSet(t_effect, x_effect);
}

OXT_DLLEXPORT_DEF
void OXTCanvasEffectGetSize(OXTCanvasEffectRef p_effect, OXTCanvasFloat &r_size)
{
	if (!OXTCanvasEffectHasSizeAndSpread(OXTCanvasEffectGet(p_effect)->type))
	{
		OXTCanvasEffectThrowPropertyNotAvailableError(kOXTCanvasEffectPropertySize, OXTCanvasEffectGet(p_effect)->type);
		return;
	}
	
	r_size = OXTCanvasEffectGet(p_effect)->size;
}

OXT_DLLEXPORT_DEF
void OXTCanvasEffectSetSize(OXTCanvasFloat p_size, OXTCanvasEffectRef &x_effect)
{
	__OXTCanvasEffectImpl t_effect;
	t_effect = *OXTCanvasEffectGet(x_effect);
	
	if (!OXTCanvasEffectSetSizeProperty(t_effect, p_size))
		return;

	OXTCanvasEffectSet(t_effect, x_effect);
}

OXT_DLLEXPORT_DEF
void OXTCanvasEffectGetSpread(OXTCanvasEffectRef p_effect, OXTCanvasFloat &r_spread)
{
	if (!OXTCanvasEffectHasSizeAndSpread(OXTCanvasEffectGet(p_effect)->type))
	{
		OXTCanvasEffectThrowPropertyNotAvailableError(kOXTCanvasEffectPropertySpread, OXTCanvasEffectGet(p_effect)->type);
		return;
	}
	
	r_spread = OXTCanvasEffectGet(p_effect)->spread;
}

OXT_DLLEXPORT_DEF
void OXTCanvasEffectSetSpread(OXTCanvasFloat p_spread, OXTCanvasEffectRef &x_effect)
{
	__OXTCanvasEffectImpl t_effect;
	t_effect = *OXTCanvasEffectGet(x_effect);

	if (!OXTCanvasEffectSetSpreadProperty(t_effect, p_spread))
		return;

	OXTCanvasEffectSet(t_effect, x_effect);
}

OXT_DLLEXPORT_DEF
void OXTCanvasEffectGetDistance(OXTCanvasEffectRef p_effect, OXTCanvasFloat &r_distance)
{
	if (!OXTCanvasEffectHasDistanceAndAngle(OXTCanvasEffectGet(p_effect)->type))
	{
		OXTCanvasEffectThrowPropertyNotAvailableError(kOXTCanvasEffectPropertyDistance, OXTCanvasEffectGet(p_effect)->type);
		return;
	}
	
	r_distance = OXTCanvasEffectGet(p_effect)->distance;
}

OXT_DLLEXPORT_DEF
void OXTCanvasEffectSetDistance(OXTCanvasFloat p_distance, OXTCanvasEffectRef &x_effect)
{
	__OXTCanvasEffectImpl t_effect;
	t_effect = *OXTCanvasEffectGet(x_effect);
	
	if (!OXTCanvasEffectSetDistanceProperty(t_effect, p_distance))
		return;

	OXTCanvasEffectSet(t_effect, x_effect);
}

OXT_DLLEXPORT_DEF
void OXTCanvasEffectGetAngle(OXTCanvasEffectRef p_effect, OXTCanvasFloat &r_angle)
{
	if (!OXTCanvasEffectHasDistanceAndAngle(OXTCanvasEffectGet(p_effect)->type))
	{
		OXTCanvasEffectThrowPropertyNotAvailableError(kOXTCanvasEffectPropertyAngle, OXTCanvasEffectGet(p_effect)->type);
		return;
	}
	
	r_angle = OXTCanvasEffectGet(p_effect)->angle;
}

OXT_DLLEXPORT_DEF
void OXTCanvasEffectSetAngle(OXTCanvasFloat p_angle, OXTCanvasEffectRef &x_effect)
{
	__OXTCanvasEffectImpl t_effect;
	t_effect = *OXTCanvasEffectGet(x_effect);
	
	if (!OXTCanvasEffectSetAngleProperty(t_effect, p_angle))
		return;
	
	OXTCanvasEffectSet(t_effect, x_effect);
}

OXT_DLLEXPORT_DEF
void OXTCanvasEffectGetKnockOut(OXTCanvasEffectRef p_effect, bool &r_knockout)
{
	if (!OXTCanvasEffectHasKnockOut(OXTCanvasEffectGet(p_effect)->type))
	{
		OXTCanvasEffectThrowPropertyNotAvailableError(kOXTCanvasEffectPropertyKnockOut, OXTCanvasEffectGet(p_effect)->type);
		return;
	}
	
	r_knockout = OXTCanvasEffectGet(p_effect)->knockout;
}

OXT_DLLEXPORT_DEF
void OXTCanvasEffectSetKnockOut(bool p_knockout, OXTCanvasEffectRef &x_effect)
{
	__OXTCanvasEffectImpl t_effect;
	t_effect = *OXTCanvasEffectGet(x_effect);
	
	if (!OXTCanvasEffectSetKnockOutProperty(t_effect, p_knockout))
		return;
	
	OXTCanvasEffectSet(t_effect, x_effect);
}

OXT_DLLEXPORT_DEF
void OXTCanvasEffectGetSourceAsString(OXTCanvasEffectRef p_effect, OXTStringRef &r_source)
{
	if (!OXTCanvasEffectHasSource(OXTCanvasEffectGet(p_effect)->type))
	{
		OXTCanvasEffectThrowPropertyNotAvailableError(kOXTCanvasEffectPropertySource, OXTCanvasEffectGet(p_effect)->type);
		return;
	}
	
	OXTOrThrow(OXTCanvasEffectSourceToString(OXTCanvasEffectGet(p_effect)->source, r_source));
}

OXT_DLLEXPORT_DEF
void OXTCanvasEffectSetSourceAsString(OXTStringRef p_source, OXTCanvasEffectRef &x_effect)
{
	__OXTCanvasEffectImpl t_effect;
	t_effect = *OXTCanvasEffectGet(x_effect);
	
	if (!OXTCanvasEffectSetSourceProperty(t_effect, p_source))
		return;
	
	OXTCanvasEffectSet(t_effect, x_effect);
}

////////////////////////////////////////////////////////////////////////////////

// Font

static void __OXTCanvasFontDestroy(OXTValueRef p_value)
{
	OXTFontRelease(OXTCanvasFontGet((OXTCanvasFontRef)p_value)->font);
}

static bool __OXTCanvasFontCopy(OXTValueRef p_value, bool p_release, OXTValueRef &r_copy)
{
	if (p_release)
		r_copy = p_value;
	else
		r_copy = OXTValueRetain(p_value);
	
	return true;
}

static bool __OXTCanvasFontEqual(OXTValueRef p_left, OXTValueRef p_right)
{
	if (p_left == p_right)
		return true;
	
	// TODO - compare fonts
	return false;
}

static hash_t __OXTCanvasFontHash(OXTValueRef p_value)
{
	// TODO - compute font hash
	return OXTHashPointer(OXTCanvasFontGetOXTFont((OXTCanvasFontRef)p_value));
}

static bool __OXTCanvasFontDescribe(OXTValueRef p_value, OXTStringRef &r_string)
{
	return OXTStringCopy (OXTSTR("<font>"), r_string);
}

bool OXTCanvasFontCreateWithOXTFont(OXTFontRef p_font, OXTCanvasFontRef &r_font)
{
	bool t_success;
	t_success = true;
	
	OXTCanvasFontRef t_font;
	t_font = nil;
	
	if (t_success)
		t_success = OXTValueCreateCustom(kOXTCanvasFontTypeInfo, sizeof(__OXTCanvasFontImpl), t_font);
	
	if (t_success)
	{
		__OXTCanvasFontImpl *t_impl;
		t_impl = OXTCanvasFontGet(t_font);
		
		t_impl->font = OXTFontRetain(p_font);
		
		t_success = OXTValueInter(t_font, r_font);
	}
	
	OXTValueRelease(t_font);
	
	return t_success;
}

bool OXTCanvasFontCreate(OXTStringRef p_name, OXTFontStyle p_style, int32_t p_size, OXTCanvasFontRef &r_font)
{
	OXTNewAutoNameRef t_name;
	if (!OXTNameCreate(p_name, &t_name))
		return false;
	
	OXTFontRef t_font;
	if (!OXTFontCreate(*t_name, p_style, p_size, t_font))
	{
		// TODO - throw font creation error
		return false;
	}
	
	bool t_success;
	t_success = OXTCanvasFontCreateWithOXTFont(t_font, r_font);
	
	OXTFontRelease(t_font);
	
	return t_success;
}

__OXTCanvasFontImpl *OXTCanvasFontGet(OXTCanvasFontRef p_font)
{
	return (__OXTCanvasFontImpl*)OXTValueGetExtraBytesPtr(p_font);
}

OXTFontRef OXTCanvasFontGetOXTFont(OXTCanvasFontRef p_font)
{
	return OXTCanvasFontGet(p_font)->font;
}

static inline OXTFontStyle OXTFontStyleMake(bool p_bold, bool p_italic)
{
	return (p_bold ? kOXTFontStyleBold : 0) | (p_italic ? kOXTFontStyleItalic : 0);
}

static inline bool OXTFontStyleIsBold(OXTFontStyle p_style)
{
	return p_style & kOXTFontStyleBold;
}

static inline bool OXTFontStyleIsItalic(OXTFontStyle p_style)
{
	return p_style & kOXTFontStyleItalic;
}

static inline OXTFontStyle OXTFontStyleSetFlag(OXTFontStyle p_style, OXTFontStyle p_flag, bool p_set)
{
	return (p_style & ~p_flag) | (p_set ? p_flag : 0);
}

//////////

bool OXTCanvasFontGetDefault(OXTCanvasFontRef &r_font)
{
	if (kOXTCanvasFont12PtHelvetica == nil)
	{
		if (!OXTCanvasFontCreate(OXTSTR(DEFAULT_TEXT_FONT), 0, 12, kOXTCanvasFont12PtHelvetica))
			return false;
	}
	
	r_font = OXTValueRetain(kOXTCanvasFont12PtHelvetica);
	
	return true;
}

// Constructors
OXT_DLLEXPORT_DEF
void OXTCanvasFontMakeWithSize(OXTStringRef p_name, bool p_bold, bool p_italic, integer_t p_size, OXTCanvasFontRef &r_font)
{
	OXTOrThrow(OXTCanvasFontCreate(p_name, OXTFontStyleMake(p_bold, p_italic), p_size, r_font));
}

OXT_DLLEXPORT_DEF
void OXTCanvasFontMakeWithStyle(OXTStringRef p_name, bool p_bold, bool p_italic, OXTCanvasFontRef &r_font)
{
	// TODO - confirm default font size - make configurable?
	OXTOrThrow(OXTCanvasFontCreate(p_name, OXTFontStyleMake(p_bold, p_italic), 12, r_font));
}

OXT_DLLEXPORT_DEF
void OXTCanvasFontMake(OXTStringRef p_name, OXTCanvasFontRef &r_font)
{
	OXTCanvasFontMakeWithStyle(p_name, false, false, r_font);
}

// Properties

void OXTCanvasFontGetProps(OXTCanvasFontRef p_font, OXTStringRef &r_name, OXTFontStyle &r_style, int32_t &r_size)
{
	OXTFontRef t_font;
	t_font = OXTCanvasFontGetOXTFont(p_font);
	
	r_name = OXTNameGetString(OXTFontGetName(t_font));
	r_style = OXTFontGetStyle(t_font);
	r_size = OXTFontGetSize(t_font);
}

void OXTCanvasFontSetProps(OXTCanvasFontRef &x_font, OXTStringRef p_name, OXTFontStyle p_style, int32_t p_size)
{
	OXTCanvasFontRef t_font;
	if (!OXTCanvasFontCreate(p_name, p_style, p_size, t_font))
		return;
	
	OXTValueAssign(x_font, t_font);
	OXTValueRelease(t_font);
}

OXT_DLLEXPORT_DEF
void OXTCanvasFontGetName(OXTCanvasFontRef p_font, OXTStringRef &r_name)
{
	r_name = OXTValueRetain(OXTNameGetString(OXTFontGetName(OXTCanvasFontGetOXTFont(p_font))));
}

OXT_DLLEXPORT_DEF
void OXTCanvasFontSetName(OXTStringRef p_name, OXTCanvasFontRef &x_font)
{
	OXTStringRef t_name;
	OXTFontStyle t_style;
	int32_t t_size;
	
	OXTCanvasFontGetProps(x_font, t_name, t_style, t_size);
	OXTCanvasFontSetProps(x_font, p_name, t_style, t_size);
}

OXT_DLLEXPORT_DEF
void OXTCanvasFontGetBold(OXTCanvasFontRef p_font, bool &r_bold)
{
	r_bold = OXTFontStyleIsBold(OXTFontGetStyle(OXTCanvasFontGetOXTFont(p_font)));
}

OXT_DLLEXPORT_DEF
void OXTCanvasFontSetBold(bool p_bold, OXTCanvasFontRef &x_font)
{
	OXTStringRef t_name;
	OXTFontStyle t_style;
	int32_t t_size;
	
	OXTCanvasFontGetProps(x_font, t_name, t_style, t_size);
	OXTCanvasFontSetProps(x_font, t_name, OXTFontStyleSetFlag(t_style, kOXTFontStyleBold, p_bold), t_size);
}

OXT_DLLEXPORT_DEF
void OXTCanvasFontGetItalic(OXTCanvasFontRef p_font, bool &r_italic)
{
	r_italic = OXTFontStyleIsItalic(OXTFontGetStyle(OXTCanvasFontGetOXTFont(p_font)));
}

OXT_DLLEXPORT_DEF
void OXTCanvasFontSetItalic(bool p_italic, OXTCanvasFontRef &x_font)
{
	OXTStringRef t_name;
	OXTFontStyle t_style;
	int32_t t_size;
	
	OXTCanvasFontGetProps(x_font, t_name, t_style, t_size);
	OXTCanvasFontSetProps(x_font, t_name, OXTFontStyleSetFlag(t_style, kOXTFontStyleItalic, p_italic), t_size);
}

OXT_DLLEXPORT_DEF
void OXTCanvasFontGetSize(OXTCanvasFontRef p_font, uinteger_t &r_size)
{
	r_size = OXTFontGetSize(OXTCanvasFontGetOXTFont(p_font));
}

OXT_DLLEXPORT_DEF
void OXTCanvasFontSetSize(uinteger_t p_size, OXTCanvasFontRef &x_font)
{
	OXTStringRef t_name;
	OXTFontStyle t_style;
	int32_t t_size;
	
	OXTCanvasFontGetProps(x_font, t_name, t_style, t_size);
	OXTCanvasFontSetProps(x_font, t_name, t_style, p_size);
}

OXT_DLLEXPORT_DEF
void OXTCanvasFontGetHandle(OXTCanvasFontRef p_font, void*& r_handle)
{
    r_handle = OXTFontGetHandle(OXTCanvasFontGetOXTFont(p_font));
}

// Operations

OXTCanvasRectangleRef OXTCanvasFontMeasureTextTypographicBoundsWithTransform(OXTStringRef p_text, OXTCanvasFontRef p_font, const OXTGAffineTransform &p_transform)
{
	OXTFontRef t_font;
	t_font = OXTCanvasFontGetOXTFont(p_font);
	
	OXTGRectangle t_bounds;
	t_bounds.origin.x = 0;
	t_bounds.size.width = OXTFontMeasureTextFloat(t_font, p_text, p_transform);
	t_bounds.origin.y = -OXTFontGetAscent(t_font);
	t_bounds.size.height = OXTFontGetDescent(t_font) + OXTFontGetAscent(t_font);
	
	OXTCanvasRectangleRef t_rect;
	if (!OXTCanvasRectangleCreateWithOXTGRectangle(t_bounds, t_rect))
		return nil;
	
	return t_rect;
}

OXT_DLLEXPORT_DEF
void OXTCanvasFontMeasureTextTypographicBounds(OXTStringRef p_text, OXTCanvasFontRef p_font, OXTCanvasRectangleRef& r_rect)
{
	r_rect = OXTCanvasFontMeasureTextTypographicBoundsWithTransform(p_text, p_font, OXTGAffineTransformMakeIdentity());
}

OXT_DLLEXPORT_DEF
void OXTCanvasFontMeasureTextTypographicBoundsOnCanvas(OXTStringRef p_text, OXTCanvasRef p_canvas, OXTCanvasRectangleRef& r_rect)
{
	__OXTCanvasImpl *t_canvas;
	t_canvas = OXTCanvasGet(p_canvas);
	
	r_rect = OXTCanvasFontMeasureTextTypographicBoundsWithTransform(p_text, t_canvas->props().font, OXTGContextGetDeviceTransform(t_canvas->context));
}

OXTCanvasRectangleRef OXTCanvasFontMeasureTextImageBoundsWithTransform(OXTStringRef p_text, OXTCanvasFontRef p_font, const OXTGAffineTransform &p_transform)
{
	OXTFontRef t_font;
	t_font = OXTCanvasFontGetOXTFont(p_font);
	
	OXTGRectangle t_bounds;
	if (!OXTFontMeasureTextImageBounds(t_font, p_text, p_transform, t_bounds))
	{
		// TODO - throw text measure error
		return nil;
	}
	
	OXTCanvasRectangleRef t_rect;
	if (!OXTCanvasRectangleCreateWithOXTGRectangle(t_bounds, t_rect))
		return nil;
	
	return t_rect;
}

OXT_DLLEXPORT_DEF
void OXTCanvasFontMeasureTextImageBounds(OXTStringRef p_text, OXTCanvasFontRef p_font, OXTCanvasRectangleRef& r_rect)
{
	r_rect = OXTCanvasFontMeasureTextImageBoundsWithTransform(p_text, p_font, OXTGAffineTransformMakeIdentity());
}

OXT_DLLEXPORT_DEF
void OXTCanvasFontMeasureTextImageBoundsOnCanvas(OXTStringRef p_text, OXTCanvasRef p_canvas, OXTCanvasRectangleRef& r_rect)
{
	__OXTCanvasImpl *t_canvas;
	t_canvas = OXTCanvasGet(p_canvas);
	
	r_rect = OXTCanvasFontMeasureTextImageBoundsWithTransform(p_text, t_canvas->props().font, OXTGContextGetDeviceTransform(t_canvas->context));
}

////////////////////////////////////////////////////////////////////////////////

// Canvas

void OXTCanvasDirtyProperties(__OXTCanvasImpl &p_canvas)
{
	p_canvas.antialias_changed = p_canvas.blend_mode_changed = p_canvas.fill_rule_changed = p_canvas.opacity_changed = p_canvas.paint_changed = true;
	p_canvas.stroke_width_changed = p_canvas.join_style_changed = p_canvas.cap_style_changed = p_canvas.miter_limit_changed = p_canvas.dashes_changed = true;
}

bool OXTCanvasPropertiesInit(OXTCanvasProperties &p_properties)
{
	bool t_success;
	t_success = true;
	
	OXTCanvasSolidPaintRef t_black_paint;
	t_black_paint = nil;
	
	OXTCanvasFontRef t_default_font;
	t_default_font = nil;
	
	if (t_success)
		t_success = OXTCanvasFontGetDefault(t_default_font);
	
	if (t_success)
		t_success = OXTCanvasSolidPaintCreateWithColor(kOXTCanvasColorBlack, t_black_paint);
	
	if (t_success)
	{
		p_properties.antialias = true;
		p_properties.blend_mode = kOXTGBlendModeSourceOver;
		p_properties.fill_rule = kOXTGFillRuleNonZero;
		p_properties.opacity = 1.0;
		p_properties.paint = nil;
		p_properties.stippled = false;
		p_properties.image_filter = kOXTGImageFilterMedium;
		p_properties.font = t_default_font;
		
		p_properties.stroke_width = 0;
		p_properties.join_style = kOXTGJoinStyleBevel;
		p_properties.cap_style = kOXTGCapStyleButt;
		p_properties.miter_limit = 0;
		p_properties.dash_lengths = OXTValueRetain(kOXTEmptyProperList);
		p_properties.dash_phase = 0;

		// TODO - check this cast to supertype?
		p_properties.paint = (OXTCanvasPaintRef)t_black_paint;
	}
	else
	{
		// TODO - throw error
		OXTValueRelease(t_black_paint);
		OXTValueRelease(t_default_font);
	}
	
	return t_success;
}

bool OXTCanvasPropertiesCopy(OXTCanvasProperties &p_src, OXTCanvasProperties &p_dst)
{
	OXTCanvasProperties t_properties;
	t_properties.antialias = p_src.antialias;
	t_properties.blend_mode = p_src.blend_mode;
	t_properties.fill_rule = p_src.fill_rule;
	t_properties.opacity = p_src.opacity;
	t_properties.stippled = p_src.stippled;
	t_properties.image_filter = p_src.image_filter;
	t_properties.paint = OXTValueRetain(p_src.paint);
	t_properties.font = OXTValueRetain(p_src.font);
	
	t_properties.stroke_width = p_src.stroke_width;
	t_properties.join_style = p_src.join_style;
	t_properties.cap_style = p_src.cap_style;
	t_properties.miter_limit = p_src.miter_limit;
	t_properties.dash_lengths = OXTValueRetain(p_src.dash_lengths);
	t_properties.dash_phase = p_src.dash_phase;
	
	p_dst = t_properties;
	
	return true;
}

void OXTCanvasPropertiesClear(OXTCanvasProperties &p_properties)
{
	OXTValueRelease(p_properties.paint);
	OXTValueRelease(p_properties.font);
	OXTValueRelease(p_properties.dash_lengths);
	OXTMemoryClear(&p_properties, sizeof(OXTCanvasProperties));
}

bool OXTCanvasPropertiesPush(__OXTCanvasImpl &x_canvas)
{
	if (x_canvas.prop_index <= x_canvas.prop_max)
	{
		if (!OXTMemoryResizeArray(x_canvas.prop_max + 1, x_canvas.prop_stack, x_canvas.prop_max))
			return false;
	}
	
	if (!OXTCanvasPropertiesCopy(x_canvas.prop_stack[x_canvas.prop_index], x_canvas.prop_stack[x_canvas.prop_index + 1]))
		return false;
	
	x_canvas.prop_index++;
	
	return true;
}

bool OXTCanvasPropertiesPop(__OXTCanvasImpl &x_canvas)
{
	if (x_canvas.prop_index == 0)
	{
		// TODO - throw canvas pop error
		return false;
	}
	
	OXTCanvasPropertiesClear(x_canvas.prop_stack[x_canvas.prop_index]);
	x_canvas.prop_index--;
	
	OXTCanvasDirtyProperties(x_canvas);

	return true;
}

OXT_DLLEXPORT_DEF
bool OXTCanvasCreate(OXTGContextRef p_context, OXTCanvasRef &r_canvas)
{
	bool t_success;
	t_success = true;
	
	OXTCanvasRef t_canvas;
	t_canvas = nil;
	
	if (t_success)
		t_success = OXTValueCreateCustom(kOXTCanvasTypeInfo, sizeof(__OXTCanvasImpl), t_canvas);
	
	__OXTCanvasImpl *t_canvas_impl;
	t_canvas_impl = nil;

	if (t_success)
	{
		// init property stack with 5 levels
		t_canvas_impl = OXTCanvasGet(t_canvas);
		t_success = OXTMemoryNewArray(5, t_canvas_impl->prop_stack);
	}
	
	if (t_success)
	{
		t_canvas_impl->prop_max = 5;
		t_success = OXTCanvasPropertiesInit(t_canvas_impl->prop_stack[0]);
	}
	
	if (t_success)
	{
		t_canvas_impl->prop_index = 0;
		t_canvas_impl->context = OXTGContextRetain(p_context);
		OXTCanvasDirtyProperties(*t_canvas_impl);
		
		r_canvas = t_canvas;
	}
	else
		OXTValueRelease(t_canvas);
	
	return t_success;
}

__OXTCanvasImpl *OXTCanvasGet(OXTCanvasRef p_canvas)
{
	return (__OXTCanvasImpl*)OXTValueGetExtraBytesPtr(p_canvas);
}

// OXTCanvasRef Type Methods

static void __OXTCanvasDestroy(OXTValueRef p_canvas)
{
	__OXTCanvasImpl *t_canvas;
	t_canvas = (__OXTCanvasImpl*)OXTValueGetExtraBytesPtr(p_canvas);
	
	if (t_canvas->prop_stack != nil)
	{
		for (uint32_t i = 0; i <= t_canvas->prop_index; i++)
			OXTCanvasPropertiesClear(t_canvas->prop_stack[i]);
		OXTMemoryDeleteArray(t_canvas->prop_stack);
	}
	
    OXTGPaintRelease(t_canvas->last_paint);
    
	OXTGContextRelease(t_canvas->context);
}

static bool __OXTCanvasCopy(OXTValueRef p_canvas, bool p_release, OXTValueRef &r_copy)
{
	if (p_release)
		r_copy = p_canvas;
	else
		r_copy = OXTValueRetain(p_canvas);
	
	return true;
}

static bool __OXTCanvasEqual(OXTValueRef p_left, OXTValueRef p_right)
{
	return p_left == p_right;
}

static hash_t __OXTCanvasHash(OXTValueRef p_canvas)
{
	return OXTHashPointer (p_canvas);
}

static bool __OXTCanvasDescribe(OXTValueRef p_canvas, OXTStringRef &r_description)
{
	return OXTStringCopy (OXTSTR("<canvas>"), r_description);
}

// Properties

static inline OXTCanvasProperties &OXTCanvasGetProps(OXTCanvasRef p_canvas)
{
	return OXTCanvasGet(p_canvas)->props();
}

OXT_DLLEXPORT_DEF
void OXTCanvasGetPaint(OXTCanvasRef p_canvas, OXTCanvasPaintRef &r_paint)
{
	r_paint = OXTValueRetain(OXTCanvasGetProps(p_canvas).paint);
}

OXT_DLLEXPORT_DEF
void OXTCanvasSetPaint(OXTCanvasPaintRef p_paint, OXTCanvasRef p_canvas)
{
	__OXTCanvasImpl *t_canvas;
	t_canvas = OXTCanvasGet(p_canvas);
	OXTValueAssign(t_canvas->props().paint, p_paint);
	t_canvas->paint_changed = true;
}

OXT_DLLEXPORT_DEF
void OXTCanvasGetFillRuleAsString(OXTCanvasRef p_canvas, OXTStringRef &r_string)
{
	if (!OXTCanvasFillRuleToString(OXTCanvasGetProps(p_canvas).fill_rule, r_string))
	{
		// TODO - throw error
	}
}

OXT_DLLEXPORT_DEF
void OXTCanvasSetFillRuleAsString(OXTStringRef p_string, OXTCanvasRef p_canvas)
{
	__OXTCanvasImpl *t_canvas;
	t_canvas = OXTCanvasGet(p_canvas);
	
	if (!OXTCanvasFillRuleFromString(p_string, t_canvas->props().fill_rule))
	{
		// TODO - throw error
		return;
	}
	
	t_canvas->fill_rule_changed = true;
}

OXT_DLLEXPORT_DEF
void OXTCanvasGetAntialias(OXTCanvasRef p_canvas, bool &r_antialias)
{
	r_antialias = OXTCanvasGetProps(p_canvas).antialias;
}

OXT_DLLEXPORT_DEF
void OXTCanvasSetAntialias(bool p_antialias, OXTCanvasRef p_canvas)
{
	__OXTCanvasImpl *t_canvas;
	t_canvas = OXTCanvasGet(p_canvas);
	
	t_canvas->props().antialias = p_antialias;
	t_canvas->antialias_changed = true;
}

OXT_DLLEXPORT_DEF
void OXTCanvasGetOpacity(OXTCanvasRef p_canvas, OXTCanvasFloat &r_opacity)
{
	r_opacity = OXTCanvasGetProps(p_canvas).opacity;
}

OXT_DLLEXPORT_DEF
void OXTCanvasSetOpacity(OXTCanvasFloat p_opacity, OXTCanvasRef p_canvas)
{
	__OXTCanvasImpl *t_canvas;
	t_canvas = OXTCanvasGet(p_canvas);
	
	t_canvas->props().opacity = p_opacity;
	t_canvas->opacity_changed = true;
}

OXT_DLLEXPORT_DEF
void OXTCanvasGetBlendModeAsString(OXTCanvasRef p_canvas, OXTStringRef &r_blend_mode)
{
	OXTOrThrow(OXTCanvasBlendModeToString(OXTCanvasGetProps(p_canvas).blend_mode, r_blend_mode));
}

OXT_DLLEXPORT_DEF
void OXTCanvasSetBlendModeAsString(OXTStringRef p_blend_mode, OXTCanvasRef p_canvas)
{
	__OXTCanvasImpl *t_canvas;
	t_canvas = OXTCanvasGet(p_canvas);
	
	// (another name leaves it as it is)
	if (!OXTCanvasBlendModeFromString(p_blend_mode, t_canvas->props().blend_mode))
		return;
	t_canvas->blend_mode_changed = true;
}

OXT_DLLEXPORT_DEF
void OXTCanvasGetStippled(OXTCanvasRef p_canvas, bool &r_stippled)
{
	r_stippled = OXTCanvasGetProps(p_canvas).stippled;
}

OXT_DLLEXPORT_DEF
void OXTCanvasSetStippled(bool p_stippled, OXTCanvasRef p_canvas)
{
	__OXTCanvasImpl *t_canvas;
	t_canvas = OXTCanvasGet(p_canvas);
	
	t_canvas->props().stippled = p_stippled;
	// Stippled property only applies to solid paint
	// TODO - make stippled a property of solid paint instead of canvas
	if (OXTCanvasPaintIsSolidPaint(t_canvas->props().paint))
		t_canvas->paint_changed = true;
}

OXT_DLLEXPORT_DEF
void OXTCanvasGetImageResizeQualityAsString(OXTCanvasRef p_canvas, OXTStringRef &r_quality)
{
	OXTOrThrow(OXTCanvasImageFilterToString(OXTCanvasGetProps(p_canvas).image_filter, r_quality));
}

OXT_DLLEXPORT_DEF
void OXTCanvasSetImageResizeQualityAsString(OXTStringRef p_quality, OXTCanvasRef p_canvas)
{
	__OXTCanvasImpl *t_canvas;
	t_canvas = OXTCanvasGet(p_canvas);
	
	// (another name leaves it as it is)
	if (!OXTCanvasImageFilterFromString(p_quality, t_canvas->props().image_filter))
		return;
	// need to re-apply pattern paint if quality changes
	if (OXTCanvasPaintIsPattern(t_canvas->props().paint))
		t_canvas->paint_changed = true;
}

OXT_DLLEXPORT_DEF
void OXTCanvasGetStrokeWidth(OXTCanvasRef p_canvas, OXTGFloat& r_stroke_width)
{
	r_stroke_width = OXTCanvasGetProps(p_canvas).stroke_width;
}

OXT_DLLEXPORT_DEF
void OXTCanvasSetStrokeWidth(OXTGFloat p_stroke_width, OXTCanvasRef p_canvas)
{
	__OXTCanvasImpl *t_canvas;
	t_canvas = OXTCanvasGet(p_canvas);
	
	t_canvas->props().stroke_width = p_stroke_width;
	t_canvas->stroke_width_changed = true;
}

OXT_DLLEXPORT_DEF
void OXTCanvasGetFont(OXTCanvasRef p_canvas, OXTCanvasFontRef &r_font)
{
	r_font = OXTValueRetain(OXTCanvasGetProps(p_canvas).font);
}

OXT_DLLEXPORT_DEF
void OXTCanvasSetFont(OXTCanvasFontRef p_font, OXTCanvasRef p_canvas)
{
	OXTValueAssign(OXTCanvasGetProps(p_canvas).font, p_font);
}

OXT_DLLEXPORT_DEF
void OXTCanvasGetJoinStyleAsString(OXTCanvasRef p_canvas, OXTStringRef &r_join_style)
{
	OXTOrThrow(OXTCanvasJoinStyleToString(OXTCanvasGetProps(p_canvas).join_style, r_join_style));
}

OXT_DLLEXPORT_DEF
void OXTCanvasSetJoinStyleAsString(OXTStringRef p_join_style, OXTCanvasRef p_canvas)
{
	if (!OXTCanvasJoinStyleFromString(p_join_style, OXTCanvasGetProps(p_canvas).join_style))
	{
		// TODO - throw join style error
		return;
	}
	
	OXTCanvasGet(p_canvas)->join_style_changed = true;
}

OXT_DLLEXPORT_DEF
void OXTCanvasGetCapStyleAsString(OXTCanvasRef p_canvas, OXTStringRef &r_cap_style)
{
	OXTOrThrow(OXTCanvasCapStyleToString(OXTCanvasGetProps(p_canvas).cap_style, r_cap_style));
}

OXT_DLLEXPORT_DEF
void OXTCanvasSetCapStyleAsString(OXTStringRef p_cap_style, OXTCanvasRef p_canvas)
{
	if (!OXTCanvasCapStyleFromString(p_cap_style, OXTCanvasGetProps(p_canvas).cap_style))
	{
		// TODO - throw cap style error
		return;
	}
	
	OXTCanvasGet(p_canvas)->cap_style_changed = true;
}

OXT_DLLEXPORT_DEF
void OXTCanvasGetMiterLimit(OXTCanvasRef p_canvas, OXTCanvasFloat &r_limit)
{
	r_limit = OXTCanvasGetProps(p_canvas).miter_limit;
}

OXT_DLLEXPORT_DEF
void OXTCanvasSetMiterLimit(OXTCanvasFloat p_limit, OXTCanvasRef p_canvas)
{
	OXTCanvasGetProps(p_canvas).miter_limit = p_limit;
	OXTCanvasGet(p_canvas)->miter_limit_changed = true;
}

OXT_DLLEXPORT_DEF
void OXTCanvasGetDashes(OXTCanvasRef p_canvas, OXTProperListRef &r_dashes)
{
	r_dashes = OXTValueRetain(OXTCanvasGetProps(p_canvas).dash_lengths);
}

bool OXTCanvasDashesCheckList(OXTProperListRef p_list)
{
	uindex_t t_length;
	t_length = OXTProperListGetLength(p_list);
	
	for (uindex_t i = 0; i < t_length; i++)
	{
		if (OXTValueGetTypeInfo(OXTProperListFetchElementAtIndex(p_list, i)) != kOXTNumberTypeInfo)
			return false;
	}
	
	return true;
}

OXT_DLLEXPORT_DEF
void OXTCanvasSetDashes(OXTProperListRef p_dashes, OXTCanvasRef p_canvas)
{
	if (!OXTCanvasDashesCheckList(p_dashes))
	{
		// TODO - throw dashes list type error
		return;
	}
	
	OXTValueAssign(OXTCanvasGetProps(p_canvas).dash_lengths, p_dashes);
	OXTCanvasGet(p_canvas)->dashes_changed = true;
}

OXT_DLLEXPORT_DEF
void OXTCanvasGetDashPhase(OXTCanvasRef p_canvas, OXTCanvasFloat &r_phase)
{
	r_phase = OXTCanvasGetProps(p_canvas).dash_phase;
}

OXT_DLLEXPORT_DEF
void OXTCanvasSetDashPhase(OXTCanvasFloat p_phase, OXTCanvasRef p_canvas)
{
	OXTCanvasGetProps(p_canvas).dash_phase = p_phase;
	OXTCanvasGet(p_canvas)->dashes_changed = true;
}

//////////

OXT_DLLEXPORT_DEF
void OXTCanvasGetClipBounds(OXTCanvasRef p_canvas, OXTCanvasRectangleRef &r_bounds)
{
	__OXTCanvasImpl *t_canvas;
	t_canvas = OXTCanvasGet(p_canvas);
	
	OXTGRectangle t_bounds;
	t_bounds = OXTGContextGetClipBounds(t_canvas->context);
	
	OXTOrThrow(OXTCanvasRectangleCreateWithOXTGRectangle(t_bounds, r_bounds));
}

//////////

void OXTCanvasCreateSolidPaint(__OXTCanvasImpl &x_canvas, OXTCanvasSolidPaintRef p_paint, OXTGPaintRef& r_paint)
{
    __OXTCanvasColorImpl *t_color;
    t_color = OXTCanvasColorGet(OXTCanvasSolidPaintGet(p_paint)->color);
    
    (void)OXTGPaintCreateWithSolidColor(t_color->red, t_color->green, t_color->blue, t_color->alpha, r_paint);
}

void OXTCanvasCreatePatternPaint(__OXTCanvasImpl &x_canvas, OXTCanvasPatternRef p_pattern, OXTGPaintRef& r_paint)
{
	__OXTCanvasPatternImpl *t_pattern;
	t_pattern = OXTCanvasPatternGet(p_pattern);
	
	OXTGImageFrame t_frame;
	
	OXTGAffineTransform t_pattern_transform;
	t_pattern_transform = *OXTCanvasTransformGet(t_pattern->transform);
	
	OXTImageRep *t_pattern_image;
	t_pattern_image = OXTCanvasImageGetImageRep(t_pattern->image);
	
	OXTGAffineTransform t_transform;
	
	OXTGAffineTransform t_combined;
	t_combined = OXTGAffineTransformConcat(t_pattern_transform, OXTGContextGetDeviceTransform(x_canvas.context));
	
	OXTGFloat t_scale;
	t_scale = OXTGAffineTransformGetEffectiveScale(t_combined);
	
	if (OXTImageRepLock(t_pattern_image, 0, t_scale, t_frame))
	{
		t_transform = OXTGAffineTransformMakeScale(1.0 / t_frame.x_scale, 1.0 / t_frame.y_scale);
		
		// return image & transform scaled for image density
		t_transform = OXTGAffineTransformConcat(t_pattern_transform, t_transform);
		
        (void)OXTGPaintCreateWithPattern(t_frame.image, t_transform, x_canvas.props().image_filter, r_paint);
        
		OXTImageRepUnlock(t_pattern_image, 0, t_frame);
	}
}

void OXTCanvasCreateGradientPaint(__OXTCanvasImpl &x_canvas, OXTCanvasGradientRef p_gradient, OXTGPaintRef& r_paint)
{
	bool t_success;
	t_success = true;
	
	__OXTCanvasGradientImpl *t_gradient;
	t_gradient = OXTCanvasGradientGet(p_gradient);
	
	OXTGFloat *t_offsets;
	t_offsets = nil;
	
	OXTGColor *t_colors;
	t_colors = nil;
	
	OXTGAffineTransform t_gradient_transform;
	t_gradient_transform = *OXTCanvasTransformGet(t_gradient->transform);
	
	uint32_t t_ramp_length;
	t_ramp_length = OXTProperListGetLength(t_gradient->ramp);
	
	if (t_success)
		t_success = OXTMemoryNewArray(t_ramp_length, t_offsets) && OXTMemoryNewArray(t_ramp_length, t_colors);
	
	if (t_success)
	{
		for (uint32_t i = 0; i < t_ramp_length; i++)
		{
			OXTCanvasGradientStopRef t_stop;
			if (OXTProperListFetchGradientStopAt(t_gradient->ramp, i, t_stop))
			{
					t_offsets[i] = OXTCanvasGradientStopGet(t_stop)->offset;
					t_colors[i] = OXTCanvasColorToOXTGColor(OXTCanvasGradientStopGet(t_stop)->color);
			}
		}
        
        (void)OXTGPaintCreateWithGradient(t_gradient->function, t_offsets, t_colors, t_ramp_length, t_gradient->mirror, t_gradient->wrap, t_gradient->repeats, t_gradient_transform, t_gradient->filter, r_paint);
	}

	OXTMemoryDeleteArray(t_offsets);
	OXTMemoryDeleteArray(t_colors);
}

void OXTCanvasCreatePaint(__OXTCanvasImpl &x_canvas, OXTCanvasPaintRef& p_paint, OXTGPaintRef& r_paint)
{
    if (OXTCanvasPaintIsSolidPaint(p_paint))
        OXTCanvasCreateSolidPaint(x_canvas, (OXTCanvasSolidPaintRef)p_paint, r_paint);
    else if (OXTCanvasPaintIsPattern(p_paint))
        OXTCanvasCreatePatternPaint(x_canvas, (OXTCanvasPatternRef)p_paint, r_paint);
    else if (OXTCanvasPaintIsGradient(p_paint))
        OXTCanvasCreateGradientPaint(x_canvas, (OXTCanvasGradientRef)p_paint, r_paint);
    else
        OXTAssert(false);
}

void OXTCanvasApplyPaint(__OXTCanvasImpl &x_canvas, OXTCanvasPaintRef &p_paint)
{
    // (Nothing is seen of what is painted with a paint that can't be had: a pattern whose image
    // can't be read, or a gradient that there is no memory for)
    OXTGPaintRelease(x_canvas.last_paint);
    x_canvas.last_paint = nullptr;
    
    OXTCanvasCreatePaint(x_canvas, p_paint, x_canvas.last_paint);
    OXTGContextSetFillPaint(x_canvas.context, x_canvas.last_paint);
    OXTGContextSetStrokePaint(x_canvas.context, x_canvas.last_paint);
    
    OXTGPaintStyle t_style;
    t_style = x_canvas.props().stippled ? kOXTGPaintStyleStippled : kOXTGPaintStyleOpaque;
    
    OXTGContextSetFillPaintStyle(x_canvas.context, t_style);
    OXTGContextSetStrokePaintStyle(x_canvas.context, t_style);
}

void OXTCanvasApplyChanges(__OXTCanvasImpl &x_canvas)
{
	if (x_canvas.paint_changed)
	{
		OXTCanvasApplyPaint(x_canvas, x_canvas.props().paint);
		x_canvas.paint_changed = false;
	}
	
	if (x_canvas.fill_rule_changed)
	{
		OXTGContextSetFillRule(x_canvas.context, x_canvas.props().fill_rule);
		x_canvas.fill_rule_changed = false;
	}
	
	if (x_canvas.antialias_changed)
	{
		OXTGContextSetShouldAntialias(x_canvas.context, x_canvas.props().antialias);
		x_canvas.antialias_changed = false;
	}
	
	if (x_canvas.opacity_changed)
	{
		OXTGContextSetOpacity(x_canvas.context, x_canvas.props().opacity);
		x_canvas.opacity_changed = false;
	}
	
	if (x_canvas.blend_mode_changed)
	{
		OXTGContextSetBlendMode(x_canvas.context, x_canvas.props().blend_mode);
		x_canvas.blend_mode_changed = false;
	}
	
    if (x_canvas . stroke_width_changed)
    {
        OXTGContextSetStrokeWidth(x_canvas.context, x_canvas.props().stroke_width);
        x_canvas.stroke_width_changed = false;
    }
	
	if (x_canvas.join_style_changed)
	{
		OXTGContextSetStrokeJoinStyle(x_canvas.context, x_canvas.props().join_style);
		x_canvas.join_style_changed = false;
	}
	
	if (x_canvas.cap_style_changed)
	{
		OXTGContextSetStrokeCapStyle(x_canvas.context, x_canvas.props().cap_style);
		x_canvas.cap_style_changed = false;
	}
	
	if (x_canvas.miter_limit_changed)
	{
		OXTGContextSetStrokeMiterLimit(x_canvas.context, x_canvas.props().miter_limit);
		x_canvas.miter_limit_changed = false;
	}
	
	if (x_canvas.dashes_changed)
	{
		OXTCanvasFloat *t_lengths;
		t_lengths = nil;
		uindex_t t_count;
		t_count = 0;
		
		// (a list in which something is no number gives no dashes)
		if (!OXTProperListToArrayOfFloat(x_canvas.props().dash_lengths, t_count, t_lengths))
			t_count = 0;
		OXTGContextSetStrokeDashes(x_canvas.context, x_canvas.props().dash_phase, t_lengths, t_count);
		x_canvas.dashes_changed = false;
		
		OXTMemoryDeleteArray(t_lengths);
	}
}

//////////

void OXTCanvasTransform(OXTCanvasRef p_canvas, const OXTGAffineTransform &p_transform)
{
	__OXTCanvasImpl *t_canvas;
	t_canvas = OXTCanvasGet(p_canvas);
	
	OXTGContextConcatCTM(t_canvas->context, p_transform);
	// Need to re-apply pattern paint when transform changes
	if (OXTCanvasPaintIsPattern(t_canvas->props().paint))
		t_canvas->paint_changed = true;
}

OXT_DLLEXPORT_DEF
void OXTCanvasTransform(OXTCanvasRef p_canvas, OXTCanvasTransformRef p_transform)
{
	OXTCanvasTransform(p_canvas, *OXTCanvasTransformGet(p_transform));
}

OXT_DLLEXPORT_DEF
void OXTCanvasScale(OXTCanvasRef p_canvas, OXTCanvasFloat p_scale_x, OXTCanvasFloat p_scale_y)
{
	OXTCanvasTransform(p_canvas, OXTGAffineTransformMakeScale(p_scale_x, p_scale_y));
}

OXT_DLLEXPORT_DEF
void OXTCanvasScaleWithList(OXTCanvasRef p_canvas, OXTProperListRef p_scale)
{
	OXTGPoint t_scale;
	if (!OXTProperListToScale(p_scale, t_scale))
		return;
	
	OXTCanvasScale(p_canvas, t_scale.x, t_scale.y);
}

OXT_DLLEXPORT_DEF
void OXTCanvasRotate(OXTCanvasRef p_canvas, OXTCanvasFloat p_angle)
{
	OXTCanvasTransform(p_canvas, OXTGAffineTransformMakeRotation(OXTCanvasAngleToDegrees(p_angle)));
}

OXT_DLLEXPORT_DEF
void OXTCanvasTranslate(OXTCanvasRef p_canvas, OXTCanvasFloat p_x, OXTCanvasFloat p_y)
{
	OXTCanvasTransform(p_canvas, OXTGAffineTransformMakeTranslation(p_x, p_y));
}

OXT_DLLEXPORT_DEF
void OXTCanvasTranslateWithList(OXTCanvasRef p_canvas, OXTProperListRef p_translation)
{
	OXTGPoint t_translation;
	if (!OXTProperListToTranslation(p_translation, t_translation))
		return;
	
	OXTCanvasTranslate(p_canvas, t_translation.x, t_translation.y);
}

//////////

OXT_DLLEXPORT_DEF
void OXTCanvasSaveState(OXTCanvasRef p_canvas)
{
	__OXTCanvasImpl *t_canvas;
	t_canvas = OXTCanvasGet(p_canvas);
	
	if (!OXTCanvasPropertiesPush(*t_canvas))
		return;

	OXTGContextSave(t_canvas->context);
}

OXT_DLLEXPORT_DEF
void OXTCanvasRestoreState(OXTCanvasRef p_canvas)
{
	__OXTCanvasImpl *t_canvas;
	t_canvas = OXTCanvasGet(p_canvas);
	
	if (!OXTCanvasPropertiesPop(*t_canvas))
		return;

	OXTGContextRestore(t_canvas->context);
}

OXT_DLLEXPORT_DEF
void OXTCanvasBeginLayer(OXTCanvasRef p_canvas)
{
	__OXTCanvasImpl *t_canvas;
	t_canvas = OXTCanvasGet(p_canvas);
	
	OXTCanvasApplyChanges(*t_canvas);
	if (!OXTCanvasPropertiesPush(*t_canvas))
		return;

	OXTGContextBegin(t_canvas->context, true);
}

static void OXTPolarCoordsToCartesian(OXTGFloat p_distance, OXTGFloat p_angle, OXTGFloat &r_x, OXTGFloat &r_y)
{
	r_x = p_distance * cos(p_angle);
	r_y = p_distance * sin(p_angle);
}

void _OXTCanvasBeginLayerWithEffect(OXTCanvasEffectRef p_effect, OXTCanvasRef p_canvas, bool p_isolated);

OXT_DLLEXPORT_DEF
void OXTCanvasBeginLayerWithEffect(OXTCanvasEffectRef p_effect, OXTCanvasRef p_canvas)
{
	_OXTCanvasBeginLayerWithEffect(p_effect, p_canvas, false);
}

OXT_DLLEXPORT_DEF
void OXTCanvasBeginEffectOnlyLayerWithEffect(OXTCanvasEffectRef p_effect, OXTCanvasRef p_canvas)
{
	_OXTCanvasBeginLayerWithEffect(p_effect, p_canvas, true);
}

void _OXTCanvasBeginLayerWithEffect(OXTCanvasEffectRef p_effect, OXTCanvasRef p_canvas, bool p_isolated)
{
	__OXTCanvasImpl *t_canvas;
	t_canvas = OXTCanvasGet(p_canvas);
	
	OXTCanvasApplyChanges(*t_canvas);
	if (!OXTCanvasPropertiesPush(*t_canvas))
		return;

	OXTGBitmapEffects t_effects = OXTGBitmapEffects();

	__OXTCanvasEffectImpl *t_effect_impl;
	t_effect_impl = OXTCanvasEffectGet(p_effect);
	
	OXTCanvasFloat t_spread;
	t_spread = OXTClamp(t_effect_impl->spread, 0.0, 1.0);
	
	t_effects.isolated = p_isolated;
	
	switch (t_effect_impl->type)
	{
		case kOXTCanvasEffectTypeColorOverlay:
		{
			t_effects.has_color_overlay = true;
			t_effects.color_overlay.blend_mode = t_effect_impl->blend_mode;
			t_effects.color_overlay.color = OXTCanvasColorToOXTGColor(t_effect_impl->color);
			break;
		}
			
		case kOXTCanvasEffectTypeInnerGlow:
		{
			t_effects.has_inner_glow = true;
			t_effects.inner_glow.blend_mode = t_effect_impl->blend_mode;
			t_effects.inner_glow.color = OXTCanvasColorToOXTGColor(t_effect_impl->color);
			t_effects.inner_glow.inverted = t_effect_impl->source == kOXTCanvasEffectSourceEdge;
			t_effects.inner_glow.size = t_effect_impl->size;
			t_effects.inner_glow.spread = t_spread;
			break;
		}
			
		case kOXTCanvasEffectTypeInnerShadow:
		{
			t_effects.has_inner_shadow = true;
			t_effects.inner_shadow.blend_mode = t_effect_impl->blend_mode;
			t_effects.inner_shadow.color = OXTCanvasColorToOXTGColor(t_effect_impl->color);
			t_effects.inner_shadow.size = t_effect_impl->size;
			t_effects.inner_shadow.spread = t_spread;
			OXTPolarCoordsToCartesian(t_effect_impl->distance, OXTCanvasAngleToRadians(t_effect_impl->angle), t_effects.inner_shadow.x_offset, t_effects.inner_shadow.y_offset);
			break;
		}
			
		case kOXTCanvasEffectTypeOuterGlow:
		{
			t_effects.has_outer_glow = true;
			t_effects.outer_glow.blend_mode = t_effect_impl->blend_mode;
			t_effects.outer_glow.color = OXTCanvasColorToOXTGColor(t_effect_impl->color);
			t_effects.outer_glow.size = t_effect_impl->size;
			t_effects.outer_glow.spread = t_spread;
			break;
		}
			
		case kOXTCanvasEffectTypeOuterShadow:
		{
			t_effects.has_drop_shadow = true;
			t_effects.drop_shadow.blend_mode = t_effect_impl->blend_mode;
			t_effects.drop_shadow.color = OXTCanvasColorToOXTGColor(t_effect_impl->color);
			t_effects.drop_shadow.knockout = t_effect_impl->knockout;
			t_effects.drop_shadow.size = t_effect_impl->size;
			t_effects.drop_shadow.spread = t_spread;
			OXTPolarCoordsToCartesian(t_effect_impl->distance, OXTCanvasAngleToRadians(t_effect_impl->angle), t_effects.drop_shadow.x_offset, t_effects.drop_shadow.y_offset);
			break;
		}
			
		default:
			OXTAssert(false);
	}
	
	OXTGRectangle t_rect;
	t_rect = OXTGContextGetClipBounds(t_canvas->context);
	OXTGContextBeginWithEffects(t_canvas->context, t_rect, t_effects);
}

OXT_DLLEXPORT_DEF
void OXTCanvasEndLayer(OXTCanvasRef p_canvas)
{
	__OXTCanvasImpl *t_canvas;
	t_canvas = OXTCanvasGet(p_canvas);
	
	if (!OXTCanvasPropertiesPop(*t_canvas))
		return;

	OXTGContextEnd(t_canvas->context);
}

OXT_DLLEXPORT_DEF
void OXTCanvasFill(OXTCanvasRef p_canvas)
{
	__OXTCanvasImpl *t_canvas;
	t_canvas = OXTCanvasGet(p_canvas);
	
	OXTCanvasApplyChanges(*t_canvas);
	OXTGContextBegin(t_canvas->context, false);
	OXTGContextFill(t_canvas->context);
	OXTGContextEnd(t_canvas->context);
}

OXT_DLLEXPORT_DEF
void OXTCanvasStroke(OXTCanvasRef p_canvas)
{
	__OXTCanvasImpl *t_canvas;
	t_canvas = OXTCanvasGet(p_canvas);
	
	OXTCanvasApplyChanges(*t_canvas);
	OXTGContextBegin(t_canvas->context, false);
	OXTGContextStroke(t_canvas->context);
	OXTGContextEnd(t_canvas->context);
}

OXT_DLLEXPORT_DEF
void OXTCanvasClipToRect(OXTCanvasRectangleRef p_rect, OXTCanvasRef p_canvas)
{
	__OXTCanvasImpl *t_canvas;
	t_canvas = OXTCanvasGet(p_canvas);
	
	OXTGContextClipToRect(t_canvas->context, *OXTCanvasRectangleGet(p_rect));
}

OXT_DLLEXPORT_DEF
void OXTCanvasClipToPath(OXTCanvasPathRef p_path, OXTCanvasRef p_canvas)
{
    __OXTCanvasImpl *t_canvas;
    t_canvas = OXTCanvasGet(p_canvas);
    
    OXTGContextClipToPath(t_canvas->context, *OXTCanvasPathGet(p_path));
}

OXT_DLLEXPORT_DEF
void OXTCanvasAddPath(OXTCanvasPathRef p_path, OXTCanvasRef p_canvas)
{
	__OXTCanvasImpl *t_canvas;
	t_canvas = OXTCanvasGet(p_canvas);
	
	OXTGContextAddPath(t_canvas->context, *OXTCanvasPathGet(p_path));
}

OXT_DLLEXPORT_DEF
void OXTCanvasFillPath(OXTCanvasPathRef p_path, OXTCanvasRef p_canvas)
{
	OXTCanvasAddPath(p_path, p_canvas);
	OXTCanvasFill(p_canvas);
}

OXT_DLLEXPORT_DEF
void OXTCanvasStrokePath(OXTCanvasPathRef p_path, OXTCanvasRef p_canvas)
{
	OXTCanvasAddPath(p_path, p_canvas);
	OXTCanvasStroke(p_canvas);
}

void OXTCanvasDrawRectOfImage(OXTCanvasRef p_canvas, OXTCanvasImageRef p_image, const OXTGRectangle &p_src_rect, const OXTGRectangle &p_dst_rect)
{
	__OXTCanvasImpl *t_canvas;
	t_canvas = OXTCanvasGet(p_canvas);
	
	OXTImageRep *t_image;
	t_image = OXTCanvasImageGetImageRep(p_image);
	
	OXTCanvasApplyChanges(*t_canvas);

    OXTImageRepRender(t_image, t_canvas->context, 0, p_src_rect, p_dst_rect, t_canvas->props().image_filter, t_canvas->last_paint);
}

OXT_DLLEXPORT_DEF
void OXTCanvasDrawRectOfImage(OXTCanvasRectangleRef p_src_rect, OXTCanvasImageRef p_image, OXTCanvasRectangleRef p_dst_rect, OXTCanvasRef p_canvas)
{
	OXTCanvasDrawRectOfImage(p_canvas, p_image, *OXTCanvasRectangleGet(p_src_rect), *OXTCanvasRectangleGet(p_dst_rect));
}

OXT_DLLEXPORT_DEF
void OXTCanvasDrawImage(OXTCanvasImageRef p_image, OXTCanvasRectangleRef p_dst_rect, OXTCanvasRef p_canvas)
{
	OXTGRectangle t_src_rect;
	uint32_t t_width = 0;
	uint32_t t_height = 0;
	OXTCanvasImageGetWidth(p_image, t_width);
	OXTCanvasImageGetHeight(p_image, t_height);
	t_src_rect = OXTGRectangleMake(0, 0, t_width, t_height);
	OXTCanvasDrawRectOfImage(p_canvas, p_image, t_src_rect, *OXTCanvasRectangleGet(p_dst_rect));
}

OXT_DLLEXPORT_DEF
void OXTCanvasMoveTo(OXTCanvasPointRef p_point, OXTCanvasRef p_canvas)
{
	__OXTCanvasImpl *t_canvas;
	t_canvas = OXTCanvasGet(p_canvas);
	
	OXTGContextMoveTo(t_canvas->context, *OXTCanvasPointGet(p_point));
}

OXT_DLLEXPORT_DEF
void OXTCanvasLineTo(OXTCanvasPointRef p_point, OXTCanvasRef p_canvas)
{
	__OXTCanvasImpl *t_canvas;
	t_canvas = OXTCanvasGet(p_canvas);
	
	OXTGContextLineTo(t_canvas->context, *OXTCanvasPointGet(p_point));
}

OXT_DLLEXPORT_DEF
void OXTCanvasCurveThroughPoint(OXTCanvasPointRef p_through, OXTCanvasPointRef p_to, OXTCanvasRef p_canvas)
{
	__OXTCanvasImpl *t_canvas;
	t_canvas = OXTCanvasGet(p_canvas);
	
	OXTGContextQuadraticTo(t_canvas->context, *OXTCanvasPointGet(p_through), *OXTCanvasPointGet(p_to));
}

OXT_DLLEXPORT_DEF
void OXTCanvasCurveThroughPoints(OXTCanvasPointRef p_through_a, OXTCanvasPointRef p_through_b, OXTCanvasPointRef p_to, OXTCanvasRef p_canvas)
{
	__OXTCanvasImpl *t_canvas;
	t_canvas = OXTCanvasGet(p_canvas);
	
	OXTGContextCubicTo(t_canvas->context, *OXTCanvasPointGet(p_through_a), *OXTCanvasPointGet(p_through_b), *OXTCanvasPointGet(p_to));
}

OXT_DLLEXPORT_DEF
void OXTCanvasClosePath(OXTCanvasRef p_canvas)
{
	__OXTCanvasImpl *t_canvas;
	t_canvas = OXTCanvasGet(p_canvas);
	
	OXTGContextCloseSubpath(t_canvas->context);
}

OXT_DLLEXPORT_DEF
void OXTCanvasFillText(OXTStringRef p_text, OXTCanvasPointRef p_point, OXTCanvasRef p_canvas)
{
	OXTGPoint t_point;
	t_point = *OXTCanvasPointGet(p_point);
	
	OXTGContextRef t_context;
	t_context = OXTCanvasGet(p_canvas)->context;
	
	OXTFontRef t_font;
	t_font = OXTCanvasFontGetOXTFont(OXTCanvasGetProps(p_canvas).font);

	OXTCanvasApplyChanges(*OXTCanvasGet(p_canvas));
	OXTFontDrawText(t_context, t_point.x, t_point.y, p_text, t_font, false, false);
}

void OXTCanvasFillTextAligned(OXTStringRef p_text, integer_t p_halign, integer_t p_valign, OXTCanvasRectangleRef p_rect, OXTCanvasRef p_canvas)
{
	OXTFontRef t_font;
	t_font = OXTCanvasFontGetOXTFont(OXTCanvasGetProps(p_canvas).font);
	
	OXTGContextRef t_context;
	t_context = OXTCanvasGet(p_canvas)->context;
	
	OXTGRectangle t_rect;
	t_rect = *OXTCanvasRectangleGet(p_rect);
	
	int32_t t_text_width;
	t_text_width = OXTFontMeasureText(t_font, p_text, OXTGContextGetDeviceTransform(t_context));
	
	int32_t t_x;
	switch(p_halign)
	{
		case -1:
			t_x = 0;
			break;
		case 0:
			t_x = OXTRealToInteger<int32_t>((t_rect . size . width - t_text_width) / 2);
			break;
		case 1:
			t_x = OXTRealToInteger<int32_t>(t_rect . size . width - t_text_width);
			break;
		default:
			{ OXTUnreachable(); return; }
	}
	
	int32_t t_y;
	switch(p_valign)
	{
		case -1:
			t_y = OXTRealToInteger<int32_t>(OXTFontGetAscent(t_font));
			break;
		case 0:
			t_y = OXTRealToInteger<int32_t>((t_rect . size . height - (OXTFontGetAscent(t_font) + OXTFontGetDescent(t_font))) / 2 + OXTFontGetAscent(t_font));
			break;
		case 1:
			t_y = OXTRealToInteger<int32_t>(t_rect . size . height - OXTFontGetDescent(t_font));
			break;
		default:
			{ OXTUnreachable(); return; }
	}
	
	OXTCanvasApplyChanges(*OXTCanvasGet(p_canvas));
	OXTFontDrawText(t_context, t_rect.origin.x + t_x, t_rect.origin.y + t_y, p_text, t_font, false, false);
}

OXT_DLLEXPORT_DEF
void OXTCanvasAlignmentEvaluate(integer_t p_h_align, integer_t p_v_align, integer_t &r_align)
{
	// range of h/v align is -1, 0, 1 so shift to 0,1,2 and combine
	r_align = (p_h_align + 1) | ((p_v_align + 1) << 2);
}

void OXTCanvasAlignmentSplit(integer_t p_align, integer_t &r_h_align, integer_t &r_v_align)
{
	r_h_align = (0x3 & p_align) - 1;
	r_v_align = (0x3 & (p_align >> 2)) - 1;
}

OXT_DLLEXPORT_DEF
void OXTCanvasFillTextAligned(OXTStringRef p_text, integer_t p_align, OXTCanvasRectangleRef p_rect, OXTCanvasRef p_canvas)
{
	integer_t t_h_aligh, t_v_align;
	OXTCanvasAlignmentSplit(p_align, t_h_aligh, t_v_align);
	OXTCanvasFillTextAligned(p_text, t_h_aligh, t_v_align, p_rect, p_canvas);
}

OXT_DLLEXPORT_DEF
OXTCanvasRectangleRef OXTCanvasMeasureText(OXTStringRef p_text, OXTCanvasRef p_canvas)
{
	OXTCanvasRectangleRef t_rect;
	t_rect = nil;
	
	OXTCanvasFontMeasureTextTypographicBoundsOnCanvas(p_text, p_canvas, t_rect);
	
	return t_rect;
}

////////////////////////////////////////////////////////////////////////////////

static OXTCanvasRef s_current_canvas = nil;

void OXTCanvasPush(OXTGContextRef p_gcontext, uintptr_t& r_cookie)
{
    OXTCanvasRef t_new_canvas = nil;
    OXTMust(OXTCanvasCreate(p_gcontext, t_new_canvas));
    r_cookie = (uintptr_t)s_current_canvas;
    s_current_canvas = t_new_canvas;
}

void OXTCanvasPop(uintptr_t p_cookie)
{
    OXTCanvasRef t_canvas;
    t_canvas = s_current_canvas;
    s_current_canvas = (OXTCanvasRef)p_cookie;
    OXTValueRelease(t_canvas);
}

extern "C" OXT_DLLEXPORT_DEF void OXTCanvasThisCanvas(OXTCanvasRef& r_canvas)
{
    if (s_current_canvas == nil)
    {
        OXTErrorThrowGeneric(OXTSTR("no current canvas"));
        return;
    }
    
    r_canvas = OXTValueRetain(s_current_canvas);
}

extern "C" OXT_DLLEXPORT_DEF void OXTCanvasPretendToAssignToThisCanvas(OXTCanvasRef p_canvas)
{
}

extern "C" OXT_DLLEXPORT_DEF void OXTCanvasNewCanvasWithSize(OXTProperListRef p_list, OXTCanvasRef& r_canvas)
{
	OXTGPoint t_scale;
	if (!OXTProperListToScale(p_list, t_scale))
		return;

    OXTGContextRef t_gcontext;
    if (!OXTGContextCreate(OXTRealToInteger<uint32_t>(ceil(t_scale . x)), OXTRealToInteger<uint32_t>(ceil(t_scale . y)), false, t_gcontext))
    {
        if (!OXTErrorIsPending())
            OXTErrorThrowGeneric(OXTSTR("could not create gcontext"));
        return;
    }
    
    OXTCanvasRef t_canvas;
    if (!OXTCanvasCreate(t_gcontext, t_canvas))
    {
        OXTGContextRelease(t_gcontext);
        return;
    }
    
    OXTGContextRelease(t_gcontext);
    
    r_canvas = t_canvas;
}

extern "C" OXT_DLLEXPORT_DEF void OXTCanvasGetPixelDataOfCanvas(OXTCanvasRef p_canvas, OXTDataRef& r_data)
{
	__OXTCanvasImpl *t_canvas;
	t_canvas = OXTCanvasGet(p_canvas);
    
    uint32_t t_width, t_height;
    t_width = OXTGContextGetWidth(t_canvas -> context);
    t_height = OXTGContextGetHeight(t_canvas -> context);
    
    void *t_pixels;
    t_pixels = OXTGContextGetPixelPtr(t_canvas -> context);
    
    uint32_t t_pixel_count;
    t_pixel_count = t_width * t_height;
    
    // (The data keeps this memory and frees it with OXTMemoryDeallocate. It was made with
    // new[] before.)
    uint32_t *t_my_pixels, *t_data_ptr;
    if (!OXTMemoryAllocate(size_t(t_pixel_count) * sizeof(uint32_t), t_my_pixels))
        return;
    memcpy(t_my_pixels, t_pixels, size_t(t_pixel_count) * sizeof(uint32_t));
    
    t_data_ptr = t_my_pixels;
#if (kOXTGPixelFormatNative != kOXTGPixelFormatARGB)
    while (t_pixel_count--)
    {
        uint8_t t_r, t_g, t_b, t_a;
        OXTGPixelUnpackNative(*t_data_ptr, t_r, t_g, t_b, t_a);
        *t_data_ptr++ = OXTGPixelPack(kOXTGPixelFormatARGB, t_r, t_g, t_b, t_a);
    }
#endif
    
    if (!OXTDataCreateWithBytesAndRelease((byte_t *)t_my_pixels, t_width * t_height * sizeof(uint32_t), r_data))
        OXTMemoryDeallocate(t_my_pixels);
}

extern "C" OXT_DLLEXPORT_DEF void OXTCanvasGetPixelWidthOfCanvas(OXTCanvasRef p_canvas, uinteger_t& r_width)
{
	__OXTCanvasImpl *t_canvas;
	t_canvas = OXTCanvasGet(p_canvas);
    r_width = OXTGContextGetWidth(t_canvas -> context);
}

extern "C" OXT_DLLEXPORT_DEF void OXTCanvasGetPixelHeightOfCanvas(OXTCanvasRef p_canvas, uinteger_t& r_height)
{
	__OXTCanvasImpl *t_canvas;
	t_canvas = OXTCanvasGet(p_canvas);
    r_height = OXTGContextGetHeight(t_canvas -> context);
}

////////////////////////////////////////////////////////////////////////////////

static OXTValueCustomCallbacks kOXTCanvasRectangleCustomValueCallbacks =
{
	false,
	__OXTCanvasRectangleDestroy,
	__OXTCanvasRectangleCopy,
	__OXTCanvasRectangleEqual,
	__OXTCanvasRectangleHash,
	__OXTCanvasRectangleDescribe,
    nil,
    nil,
};

static OXTValueCustomCallbacks kOXTCanvasPointCustomValueCallbacks =
{
	false,
	__OXTCanvasPointDestroy,
	__OXTCanvasPointCopy,
	__OXTCanvasPointEqual,
	__OXTCanvasPointHash,
	__OXTCanvasPointDescribe,
    nil,
    nil,
};

static OXTValueCustomCallbacks kOXTCanvasColorCustomValueCallbacks =
{
	false,
	__OXTCanvasColorDestroy,
	__OXTCanvasColorCopy,
	__OXTCanvasColorEqual,
	__OXTCanvasColorHash,
	__OXTCanvasColorDescribe,
    nil,
    nil,
};

static OXTValueCustomCallbacks kOXTCanvasTransformCustomValueCallbacks =
{
	false,
	__OXTCanvasTransformDestroy,
	__OXTCanvasTransformCopy,
	__OXTCanvasTransformEqual,
	__OXTCanvasTransformHash,
	__OXTCanvasTransformDescribe,
    nil,
    nil,
};

static OXTValueCustomCallbacks kOXTCanvasImageCustomValueCallbacks =
{
	false,
	__OXTCanvasImageDestroy,
	__OXTCanvasImageCopy,
	__OXTCanvasImageEqual,
	__OXTCanvasImageHash,
	__OXTCanvasImageDescribe,
    nil,
    nil,
};

static OXTValueCustomCallbacks kOXTCanvasPaintCustomValueCallbacks =
{
	false,
	nil,
	nil,
	nil,
	nil,
	nil,
    nil,
    nil,
};

static OXTValueCustomCallbacks kOXTCanvasSolidPaintCustomValueCallbacks =
{
	false,
	__OXTCanvasSolidPaintDestroy,
	__OXTCanvasSolidPaintCopy,
	__OXTCanvasSolidPaintEqual,
	__OXTCanvasSolidPaintHash,
	__OXTCanvasSolidPaintDescribe,
    nil,
    nil,
};

static OXTValueCustomCallbacks kOXTCanvasPatternCustomValueCallbacks =
{
	false,
	__OXTCanvasPatternDestroy,
	__OXTCanvasPatternCopy,
	__OXTCanvasPatternEqual,
	__OXTCanvasPatternHash,
	__OXTCanvasPatternDescribe,
    nil,
    nil,
};

static OXTValueCustomCallbacks kOXTCanvasGradientCustomValueCallbacks =
{
	false,
	__OXTCanvasGradientDestroy,
	__OXTCanvasGradientCopy,
	__OXTCanvasGradientEqual,
	__OXTCanvasGradientHash,
	__OXTCanvasGradientDescribe,
    nil,
    nil,
};

static OXTValueCustomCallbacks kOXTCanvasGradientStopCustomValueCallbacks =
{
	false,
	__OXTCanvasGradientStopDestroy,
	__OXTCanvasGradientStopCopy,
	__OXTCanvasGradientStopEqual,
	__OXTCanvasGradientStopHash,
	__OXTCanvasGradientStopDescribe,
    nil,
    nil,
};

static OXTValueCustomCallbacks kOXTCanvasPathCustomValueCallbacks =
{
	false,
	__OXTCanvasPathDestroy,
	__OXTCanvasPathCopy,
	__OXTCanvasPathEqual,
	__OXTCanvasPathHash,
	__OXTCanvasPathDescribe,
    nil,
    nil,
};

static OXTValueCustomCallbacks kOXTCanvasEffectCustomValueCallbacks =
{
	false,
	__OXTCanvasEffectDestroy,
	__OXTCanvasEffectCopy,
	__OXTCanvasEffectEqual,
	__OXTCanvasEffectHash,
	__OXTCanvasEffectDescribe,
    nil,
    nil,
};

// 2019-11-05 mdw [[ font_callback ]] fixed typo
static OXTValueCustomCallbacks kOXTCanvasFontCustomValueCallbacks =
{
	false,
	__OXTCanvasFontDestroy,
	__OXTCanvasFontCopy,
	__OXTCanvasFontEqual,
	__OXTCanvasFontHash,
	__OXTCanvasFontDescribe,
    nil,
    nil,
};

static OXTValueCustomCallbacks kOXTCanvasCustomValueCallbacks =
{
	true,
	__OXTCanvasDestroy,
	__OXTCanvasCopy,
	__OXTCanvasEqual,
	__OXTCanvasHash,
	__OXTCanvasDescribe,
    nil,
    nil,
};

bool OXTCanvasTypesInitialize()
{
	if (!OXTNamedCustomTypeInfoCreate(OXTNAME("com.livecode.canvas.Rectangle"), kOXTNullTypeInfo, &kOXTCanvasRectangleCustomValueCallbacks, kOXTCanvasRectangleTypeInfo))
		return false;
	if (!OXTNamedCustomTypeInfoCreate(OXTNAME("com.livecode.canvas.Point"), kOXTNullTypeInfo, &kOXTCanvasPointCustomValueCallbacks, kOXTCanvasPointTypeInfo))
		return false;
	if (!OXTNamedCustomTypeInfoCreate(OXTNAME("com.livecode.canvas.Color"), kOXTNullTypeInfo, &kOXTCanvasColorCustomValueCallbacks, kOXTCanvasColorTypeInfo))
		return false;
	if (!OXTNamedCustomTypeInfoCreate(OXTNAME("com.livecode.canvas.Transform"), kOXTNullTypeInfo, &kOXTCanvasTransformCustomValueCallbacks, kOXTCanvasTransformTypeInfo))
		return false;
	if (!OXTNamedCustomTypeInfoCreate(OXTNAME("com.livecode.canvas.Image"), kOXTNullTypeInfo, &kOXTCanvasImageCustomValueCallbacks, kOXTCanvasImageTypeInfo))
		return false;
	if (!OXTNamedCustomTypeInfoCreate(OXTNAME("com.livecode.canvas.Paint"), kOXTNullTypeInfo, &kOXTCanvasPaintCustomValueCallbacks, kOXTCanvasPaintTypeInfo))
		return false;
	if (!OXTNamedCustomTypeInfoCreate(OXTNAME("com.livecode.canvas.SolidPaint"), kOXTCanvasPaintTypeInfo, &kOXTCanvasSolidPaintCustomValueCallbacks, kOXTCanvasSolidPaintTypeInfo))
		return false;
	if (!OXTNamedCustomTypeInfoCreate(OXTNAME("com.livecode.canvas.Pattern"), kOXTCanvasPaintTypeInfo, &kOXTCanvasPatternCustomValueCallbacks, kOXTCanvasPatternTypeInfo))
		return false;
	if (!OXTNamedCustomTypeInfoCreate(OXTNAME("com.livecode.canvas.Gradient"), kOXTCanvasPaintTypeInfo, &kOXTCanvasGradientCustomValueCallbacks, kOXTCanvasGradientTypeInfo))
		return false;
	if (!OXTNamedCustomTypeInfoCreate(OXTNAME("com.livecode.canvas.GradientStop"), kOXTNullTypeInfo, &kOXTCanvasGradientStopCustomValueCallbacks, kOXTCanvasGradientStopTypeInfo))
		return false;
	if (!OXTNamedCustomTypeInfoCreate(OXTNAME("com.livecode.canvas.Path"), kOXTNullTypeInfo, &kOXTCanvasPathCustomValueCallbacks, kOXTCanvasPathTypeInfo))
		return false;
	if (!OXTNamedCustomTypeInfoCreate(OXTNAME("com.livecode.canvas.Effect"), kOXTNullTypeInfo, &kOXTCanvasEffectCustomValueCallbacks, kOXTCanvasEffectTypeInfo))
		return false;
// 2019-11-05 mdw [[ font_callback ]] fixed typo
	if (!OXTNamedCustomTypeInfoCreate(OXTNAME("com.livecode.canvas.Font"), kOXTNullTypeInfo, &kOXTCanvasFontCustomValueCallbacks, kOXTCanvasFontTypeInfo))
		return false;
	if (!OXTNamedCustomTypeInfoCreate(OXTNAME("com.livecode.canvas.Canvas"), kOXTNullTypeInfo, &kOXTCanvasCustomValueCallbacks, kOXTCanvasTypeInfo))
		return false;
	return true;
}

void OXTCanvasTypesFinalize()
{
	OXTValueRelease(kOXTCanvasRectangleTypeInfo);
	OXTValueRelease(kOXTCanvasPointTypeInfo);
	OXTValueRelease(kOXTCanvasColorTypeInfo);
	OXTValueRelease(kOXTCanvasTransformTypeInfo);
	OXTValueRelease(kOXTCanvasImageTypeInfo);
	OXTValueRelease(kOXTCanvasPaintTypeInfo);
	OXTValueRelease(kOXTCanvasSolidPaintTypeInfo);
	OXTValueRelease(kOXTCanvasPatternTypeInfo);
	OXTValueRelease(kOXTCanvasGradientTypeInfo);
	OXTValueRelease(kOXTCanvasGradientStopTypeInfo);
	OXTValueRelease(kOXTCanvasPathTypeInfo);
	OXTValueRelease(kOXTCanvasEffectTypeInfo);
	OXTValueRelease(kOXTCanvasFontTypeInfo);
	OXTValueRelease(kOXTCanvasTypeInfo);
}

////////////////////////////////////////////////////////////////////////////////

bool OXTCanvasThrowError(OXTTypeInfoRef p_error_type)
{
	// (That there is no memory is why what was asked for could not be had, and says more.)
	if (OXTErrorIsOutOfMemoryPending())
		return false;

	OXTAutoErrorRef t_error;
	if (!OXTErrorCreate(p_error_type, nil, &t_error))
		return false;
	
	return OXTErrorThrow(*t_error);
}

bool OXTCanvasErrorsInitialize()
{
	kOXTCanvasRectangleListFormatErrorTypeInfo = nil;
	if (!OXTNamedErrorTypeInfoCreate(OXTNAME("com.livecode.canvas.RectangleListFormatError"), OXTNAME("canvas"), OXTSTR("Rectangle parameter must be a list of 4 numbers."), kOXTCanvasRectangleListFormatErrorTypeInfo))
		return false;
	
	kOXTCanvasPointListFormatErrorTypeInfo = nil;
	if (!OXTNamedErrorTypeInfoCreate(OXTNAME("com.livecode.canvas.PointListFormatError"), OXTNAME("canvas"), OXTSTR("Point parameter must be a list of 2 numbers."), kOXTCanvasPointListFormatErrorTypeInfo))
		return false;
	
	kOXTCanvasColorListFormatErrorTypeInfo = nil;
	if (!OXTNamedErrorTypeInfoCreate(OXTNAME("com.livecode.canvas.ColorListFormatError"), OXTNAME("canvas"), OXTSTR("Color parameter must be a list of 3 or 4 numbers between 0 and 1."), kOXTCanvasColorListFormatErrorTypeInfo))
		return false;
	
	kOXTCanvasScaleListFormatErrorTypeInfo = nil;
	if (!OXTNamedErrorTypeInfoCreate(OXTNAME("com.livecode.canvas.ScaleListFormatError"), OXTNAME("canvas"), OXTSTR("Scale parameter must be a list of 1 or 2 numbers."), kOXTCanvasScaleListFormatErrorTypeInfo))
		return false;

	kOXTCanvasTranslationListFormatErrorTypeInfo = nil;
	if (!OXTNamedErrorTypeInfoCreate(OXTNAME("com.livecode.canvas.TranslationListFormatError"), OXTNAME("canvas"), OXTSTR("Translation parameter must be a list of 2 numbers."), kOXTCanvasTranslationListFormatErrorTypeInfo))
		return false;

	kOXTCanvasSkewListFormatErrorTypeInfo = nil;
	if (!OXTNamedErrorTypeInfoCreate(OXTNAME("com.livecode.canvas.SkewListFormatError"), OXTNAME("canvas"), OXTSTR("Skew parameter must be a list of 2 numbers."), kOXTCanvasSkewListFormatErrorTypeInfo))
		return false;

	kOXTCanvasRadiiListFormatErrorTypeInfo = nil;
	if (!OXTNamedErrorTypeInfoCreate(OXTNAME("com.livecode.canvas.RadiiListFormatError"), OXTNAME("canvas"), OXTSTR("Radii parameter must be a list of 2 numbers."), kOXTCanvasRadiiListFormatErrorTypeInfo))
		return false;
	
	kOXTCanvasImageSizeListFormatErrorTypeInfo = nil;
	if (!OXTNamedErrorTypeInfoCreate(OXTNAME("com.livecode.canvas.ImageSizeListFormatError"), OXTNAME("canvas"), OXTSTR("image size parameter must be a list of 2 integers greater than 0."), kOXTCanvasImageSizeListFormatErrorTypeInfo))
		return false;
	
	kOXTCanvasTransformMatrixListFormatErrorTypeInfo = nil;
	if (!OXTNamedErrorTypeInfoCreate(OXTNAME("com.livecode.canvas.TransformMatrixListFormatError"), OXTNAME("canvas"), OXTSTR("transform matrix parameter must be a list of 6 numbers."), kOXTCanvasTransformMatrixListFormatErrorTypeInfo))
		return false;
	
	kOXTCanvasTransformDecomposeErrorTypeInfo = nil;
	if (!OXTNamedErrorTypeInfoCreate(OXTNAME("com.livecode.canvas.TransformDecomposeError"), OXTNAME("canvas"), OXTSTR("Unable to decompose transform matrix."), kOXTCanvasTransformDecomposeErrorTypeInfo))
		return false;
	
	kOXTCanvasImageRepReferencedErrorTypeInfo = nil;
	if (!OXTNamedErrorTypeInfoCreate(OXTNAME("com.livecode.canvas.ImageRepReferencedError"), OXTNAME("canvas"), OXTSTR("Unable to create image from reference."), kOXTCanvasImageRepReferencedErrorTypeInfo))
		return false;
	
	kOXTCanvasImageRepDataErrorTypeInfo = nil;
	if (!OXTNamedErrorTypeInfoCreate(OXTNAME("com.livecode.canvas.ImageRepDataError"), OXTNAME("canvas"), OXTSTR("Unable to create image from data."), kOXTCanvasImageRepDataErrorTypeInfo))
		return false;
	
	kOXTCanvasImageRepPixelsErrorTypeInfo = nil;
	if (!OXTNamedErrorTypeInfoCreate(OXTNAME("com.livecode.canvas.ImageRepPixelsError"), OXTNAME("canvas"), OXTSTR("Unable to create image with pixels."), kOXTCanvasImageRepPixelsErrorTypeInfo))
		return false;
	
	kOXTCanvasImageRepGetGeometryErrorTypeInfo = nil;
	if (!OXTNamedErrorTypeInfoCreate(OXTNAME("com.livecode.canvas.ImageRepGetGeometryError"), OXTNAME("canvas"), OXTSTR("Unable to get image geometry."), kOXTCanvasImageRepGetGeometryErrorTypeInfo))
		return false;
	
	kOXTCanvasImageRepGetMetadataErrorTypeInfo = nil;
	if (!OXTNamedErrorTypeInfoCreate(OXTNAME("com.livecode.canvas.ImageRepGetMetadataError"), OXTNAME("canvas"), OXTSTR("Unable to get image metadata."), kOXTCanvasImageRepGetMetadataErrorTypeInfo))
		return false;
	
	kOXTCanvasImageRepGetDensityErrorTypeInfo = nil;
	if (!OXTNamedErrorTypeInfoCreate(OXTNAME("com.livecode.canvas.ImageRepGetDensityError"), OXTNAME("canvas"), OXTSTR("Unable to get image density."), kOXTCanvasImageRepGetDensityErrorTypeInfo))
		return false;
	
	kOXTCanvasImageRepLockErrorTypeInfo = nil;
	if (!OXTNamedErrorTypeInfoCreate(OXTNAME("com.livecode.canvas.ImageRepLockError"), OXTNAME("canvas"), OXTSTR("Unable to lock image pixels."), kOXTCanvasImageRepLockErrorTypeInfo))
		return false;
	
	kOXTCanvasGradientInvalidRampErrorTypeInfo = nil;
	if (!OXTNamedErrorTypeInfoCreate(OXTNAME("com.livecode.canvas.GradientInvalidRampError"),
									OXTNAME("canvas"),
									OXTSTR("Gradient ramps must have at least one stop."),
									kOXTCanvasGradientInvalidRampErrorTypeInfo))
		return false;
	
	kOXTCanvasGradientStopRangeErrorTypeInfo = nil;
	if (!OXTNamedErrorTypeInfoCreate(OXTNAME("com.livecode.canvas.GradientStopRangeError"), OXTNAME("canvas"), OXTSTR("Gradient stop offset must be between 0 and 1."), kOXTCanvasGradientStopRangeErrorTypeInfo))
		return false;
	
	kOXTCanvasGradientStopOrderErrorTypeInfo = nil;
	if (!OXTNamedErrorTypeInfoCreate(OXTNAME("com.livecode.canvas.GradientStopOrderError"), OXTNAME("canvas"), OXTSTR("Gradient stops must be provided in order of increasing offset."), kOXTCanvasGradientStopOrderErrorTypeInfo))
		return false;
	
	kOXTCanvasGradientTypeErrorTypeInfo = nil;
	if (!OXTNamedErrorTypeInfoCreate(OXTNAME("com.livecode.canvas.GradientTypeError"), OXTNAME("canvas"), OXTSTR("Unrecognised gradient type."), kOXTCanvasGradientTypeErrorTypeInfo))
		return false;
	
	kOXTCanvasEffectInvalidPropertyErrorTypeInfo = nil;
	if (!OXTNamedErrorTypeInfoCreate(OXTNAME("com.livecode.canvas.EffectInvalidPropertyError"), OXTNAME("canvas"), OXTSTR("Unrecognised effect property \"%{property}\"."), kOXTCanvasEffectInvalidPropertyErrorTypeInfo))
		return false;
	
	kOXTCanvasEffectPropertyNotAvailableErrorTypeInfo = nil;
	if (!OXTNamedErrorTypeInfoCreate(OXTNAME("com.livecode.canvas.EffectPropertyNotAvailableError"), OXTNAME("canvas"), OXTSTR("Property \"%{property}\" not valid for effect type %{type}"), kOXTCanvasEffectPropertyNotAvailableErrorTypeInfo))
		return false;
	
	kOXTCanvasEffectPropertyInvalidValueErrorTypeInfo = nil;
	if (!OXTNamedErrorTypeInfoCreate(OXTNAME("com.livecode.canvas.EffectPropertyInvalidValueError"), OXTNAME("canvas"), OXTSTR("Invalid value for effect property \"%{property}\" - %{value}"), kOXTCanvasEffectPropertyInvalidValueErrorTypeInfo))
		return false;
	
	kOXTCanvasPathPointListFormatErrorTypeInfo = nil;
	if (!OXTNamedErrorTypeInfoCreate(OXTNAME("com.livecode.canvas.PathPointListFormatError"), OXTNAME("canvas"), OXTSTR("Invalid value in list of points."), kOXTCanvasPathPointListFormatErrorTypeInfo))
		return false;
	
	kOXTCanvasSVGPathParseErrorTypeInfo = nil;
	if (!OXTNamedErrorTypeInfoCreate(OXTNAME("com.livecode.canvas.SVGPathParseError"), OXTNAME("canvas"), OXTSTR("Unable to parse path data: \"%{reason}\" at position %{position}"), kOXTCanvasSVGPathParseErrorTypeInfo))
		return false;
	
	return true;
}

void OXTCanvasErrorsFinalize()
{
	OXTValueRelease(kOXTCanvasRectangleListFormatErrorTypeInfo);
	OXTValueRelease(kOXTCanvasPointListFormatErrorTypeInfo);
	OXTValueRelease(kOXTCanvasColorListFormatErrorTypeInfo);
	OXTValueRelease(kOXTCanvasScaleListFormatErrorTypeInfo);
	OXTValueRelease(kOXTCanvasTranslationListFormatErrorTypeInfo);
	OXTValueRelease(kOXTCanvasSkewListFormatErrorTypeInfo);
	OXTValueRelease(kOXTCanvasRadiiListFormatErrorTypeInfo);
	OXTValueRelease(kOXTCanvasImageSizeListFormatErrorTypeInfo);
	
	OXTValueRelease(kOXTCanvasTransformMatrixListFormatErrorTypeInfo);
	OXTValueRelease(kOXTCanvasTransformDecomposeErrorTypeInfo);
	
	OXTValueRelease(kOXTCanvasImageRepReferencedErrorTypeInfo);
	OXTValueRelease(kOXTCanvasImageRepDataErrorTypeInfo);
	OXTValueRelease(kOXTCanvasImageRepPixelsErrorTypeInfo);
	OXTValueRelease(kOXTCanvasImageRepGetGeometryErrorTypeInfo);
	OXTValueRelease(kOXTCanvasImageRepGetMetadataErrorTypeInfo);
	OXTValueRelease(kOXTCanvasImageRepGetDensityErrorTypeInfo);
	OXTValueRelease(kOXTCanvasImageRepLockErrorTypeInfo);
	
	OXTValueRelease(kOXTCanvasGradientStopRangeErrorTypeInfo);
	OXTValueRelease(kOXTCanvasGradientStopOrderErrorTypeInfo);
	OXTValueRelease(kOXTCanvasGradientTypeErrorTypeInfo);
	
	OXTValueRelease(kOXTCanvasEffectInvalidPropertyErrorTypeInfo);
	OXTValueRelease(kOXTCanvasEffectPropertyNotAvailableErrorTypeInfo);
	OXTValueRelease(kOXTCanvasEffectPropertyInvalidValueErrorTypeInfo);

	OXTValueRelease(kOXTCanvasPathPointListFormatErrorTypeInfo);
	OXTValueRelease(kOXTCanvasSVGPathParseErrorTypeInfo);
}

////////////////////////////////////////////////////////////////////////////////

bool OXTCanvasConstantsInitialize()
{
	if (!OXTCanvasTransformCreateWithOXTGAffineTransform(OXTGAffineTransformMakeIdentity(), kOXTCanvasIdentityTransform))
		return false;
	if (!OXTCanvasColorCreateWithRGBA(0, 0, 0, 1, kOXTCanvasColorBlack))
		return false;
	// Defer creation until after initialize
	kOXTCanvasFont12PtHelvetica = nil;
//	if (!OXTCanvasFontCreate(OXTNAME("Helvetica"), 0, 12, kOXTCanvasFont12PtHelvetica))
//		return false;
	if (!OXTCanvasPathCreateEmpty(kOXTCanvasEmptyPath))
		return false;
	
	return true;
}

void OXTCanvasConstantsFinalize()
{
	OXTValueRelease(kOXTCanvasIdentityTransform);
	OXTValueRelease(kOXTCanvasColorBlack);
	OXTValueRelease(kOXTCanvasEmptyPath);
}

////////////////////////////////////////////////////////////////////////////////

bool OXTCanvasStringsInitialize()
{
	OXTMemoryClear(s_blend_mode_map, sizeof(s_blend_mode_map));
	OXTMemoryClear(s_transform_matrix_keys, sizeof(s_transform_matrix_keys));
	OXTMemoryClear(s_effect_type_map, sizeof(s_effect_type_map));
	OXTMemoryClear(s_effect_property_map, sizeof(s_effect_property_map));
	OXTMemoryClear(s_effect_source_map, sizeof(s_effect_source_map));
	OXTMemoryClear(s_gradient_type_map, sizeof(s_gradient_type_map));
	OXTMemoryClear(s_canvas_fillrule_map, sizeof(s_canvas_fillrule_map));
	OXTMemoryClear(s_image_filter_map, sizeof(s_image_filter_map));
	OXTMemoryClear(s_join_style_map, sizeof(s_join_style_map));
	OXTMemoryClear(s_cap_style_map, sizeof(s_cap_style_map));
	
	s_blend_mode_map[kOXTGBlendModeClear] = OXTNAME("clear");
	s_blend_mode_map[kOXTGBlendModeCopy] = OXTNAME("copy");
	s_blend_mode_map[kOXTGBlendModeSourceOver] = OXTNAME("source over");
	s_blend_mode_map[kOXTGBlendModeSourceIn] = OXTNAME("source in");
	s_blend_mode_map[kOXTGBlendModeSourceOut] = OXTNAME("source out");
	s_blend_mode_map[kOXTGBlendModeSourceAtop] = OXTNAME("source atop");
	s_blend_mode_map[kOXTGBlendModeDestinationOver] = OXTNAME("destination over");
	s_blend_mode_map[kOXTGBlendModeDestinationIn] = OXTNAME("destination in");
	s_blend_mode_map[kOXTGBlendModeDestinationOut] = OXTNAME("destination out");
	s_blend_mode_map[kOXTGBlendModeDestinationAtop] = OXTNAME("destination atop");
	s_blend_mode_map[kOXTGBlendModeXor] = OXTNAME("xor");
	s_blend_mode_map[kOXTGBlendModePlusDarker] = OXTNAME("plus darker");
	s_blend_mode_map[kOXTGBlendModePlusLighter] = OXTNAME("plus lighter");
	s_blend_mode_map[kOXTGBlendModeMultiply] = OXTNAME("multiply");
	s_blend_mode_map[kOXTGBlendModeScreen] = OXTNAME("screen");
	s_blend_mode_map[kOXTGBlendModeOverlay] = OXTNAME("overlay");
	s_blend_mode_map[kOXTGBlendModeDarken] = OXTNAME("darken");
	s_blend_mode_map[kOXTGBlendModeLighten] = OXTNAME("lighten");
	s_blend_mode_map[kOXTGBlendModeColorDodge] = OXTNAME("color dodge");
	s_blend_mode_map[kOXTGBlendModeColorBurn] = OXTNAME("color burn");
	s_blend_mode_map[kOXTGBlendModeSoftLight] = OXTNAME("soft light");
	s_blend_mode_map[kOXTGBlendModeHardLight] = OXTNAME("hard light");
	s_blend_mode_map[kOXTGBlendModeDifference] = OXTNAME("difference");
	s_blend_mode_map[kOXTGBlendModeExclusion] = OXTNAME("exclusion");
	s_blend_mode_map[kOXTGBlendModeHue] = OXTNAME("hue");
	s_blend_mode_map[kOXTGBlendModeSaturation] = OXTNAME("saturation");
	s_blend_mode_map[kOXTGBlendModeColor] = OXTNAME("color");
	s_blend_mode_map[kOXTGBlendModeLuminosity] = OXTNAME("luminosity");
	
	s_transform_matrix_keys[0] = OXTNAME("0,0");
	s_transform_matrix_keys[1] = OXTNAME("1,0");
	s_transform_matrix_keys[2] = OXTNAME("2,0");
	s_transform_matrix_keys[3] = OXTNAME("0,1");
	s_transform_matrix_keys[4] = OXTNAME("1,1");
	s_transform_matrix_keys[5] = OXTNAME("2,1");
	s_transform_matrix_keys[6] = OXTNAME("0,2");
	s_transform_matrix_keys[7] = OXTNAME("1,2");
	s_transform_matrix_keys[8] = OXTNAME("2,2");

	s_effect_type_map[kOXTCanvasEffectTypeColorOverlay] = OXTNAME("color overlay");
	s_effect_type_map[kOXTCanvasEffectTypeInnerShadow] = OXTNAME("inner shadow");
	s_effect_type_map[kOXTCanvasEffectTypeOuterShadow] = OXTNAME("outer shadow");
	s_effect_type_map[kOXTCanvasEffectTypeInnerGlow] = OXTNAME("inner glow");
	s_effect_type_map[kOXTCanvasEffectTypeOuterGlow] = OXTNAME("outer glow");
	
	s_effect_property_map[kOXTCanvasEffectPropertyColor] = OXTNAME("color");
	s_effect_property_map[kOXTCanvasEffectPropertyBlendMode] = OXTNAME("blend mode");
	s_effect_property_map[kOXTCanvasEffectPropertySize] = OXTNAME("size");
	s_effect_property_map[kOXTCanvasEffectPropertySpread] = OXTNAME("spread");
	s_effect_property_map[kOXTCanvasEffectPropertyDistance] = OXTNAME("distance");
	s_effect_property_map[kOXTCanvasEffectPropertyAngle] = OXTNAME("angle");
	s_effect_property_map[kOXTCanvasEffectPropertyKnockOut] = OXTNAME("knockout");
	s_effect_property_map[kOXTCanvasEffectPropertySource] = OXTNAME("source");
	
	s_effect_source_map[kOXTCanvasEffectSourceCenter] = OXTNAME("center");
	s_effect_source_map[kOXTCanvasEffectSourceEdge] = OXTNAME("edge");
	
	s_gradient_type_map[kOXTGGradientFunctionLinear] = OXTNAME("linear");
	s_gradient_type_map[kOXTGGradientFunctionRadial] = OXTNAME("radial");
	s_gradient_type_map[kOXTGGradientFunctionSweep] = OXTNAME("conical");
	s_gradient_type_map[kOXTGLegacyGradientDiamond] = OXTNAME("diamond");
	s_gradient_type_map[kOXTGLegacyGradientSpiral] = OXTNAME("spiral");
	s_gradient_type_map[kOXTGLegacyGradientXY] = OXTNAME("xy");
	s_gradient_type_map[kOXTGLegacyGradientSqrtXY] = OXTNAME("sqrtxy");
	
	s_canvas_fillrule_map[kOXTGFillRuleEvenOdd] = OXTNAME("even odd");
	s_canvas_fillrule_map[kOXTGFillRuleNonZero] = OXTNAME("non-zero");
	
	s_image_filter_map[kOXTGImageFilterNone] = OXTNAME("none");
	s_image_filter_map[kOXTGImageFilterLow] = OXTNAME("low");
	s_image_filter_map[kOXTGImageFilterMedium] = OXTNAME("medium");
	s_image_filter_map[kOXTGImageFilterHigh] = OXTNAME("high");
	
	s_join_style_map[kOXTGJoinStyleBevel] = OXTNAME("bevel");
	s_join_style_map[kOXTGJoinStyleMiter] = OXTNAME("miter");
	s_join_style_map[kOXTGJoinStyleRound] = OXTNAME("round");
	
	s_cap_style_map[kOXTGCapStyleButt] = OXTNAME("butt");
	s_cap_style_map[kOXTGCapStyleRound] = OXTNAME("round");
	s_cap_style_map[kOXTGCapStyleSquare] = OXTNAME("square");
	
	return true;
}

void OXTCanvasStringsFinalize()
{
	for (uint32_t i = 0; i < kOXTGBlendModeCount; i++)
		OXTValueRelease(s_blend_mode_map[i]);
	
	for (uint32_t i = 0; i < 9; i++)
		OXTValueRelease(s_transform_matrix_keys[i]);

	for (uint32_t i = 0; i < _OXTCanvasEffectTypeCount; i++)
		OXTValueRelease(s_effect_type_map[i]);
	
	for (uint32_t i = 0; i < _OXTCanvasEffectPropertyCount; i++)
		OXTValueRelease(s_effect_property_map[i]);
	
	for (uint32_t i = 0; i < _OXTCanvasEffectSourceCount; i++)
		OXTValueRelease(s_effect_source_map[i]);
	
	for (uint32_t i = 0; i < kOXTGGradientFunctionCount; i++)
		OXTValueRelease(s_gradient_type_map[i]);
	
	for (uint32_t i = 0; i < kOXTGFillRuleCount; i++)
		OXTValueRelease(s_canvas_fillrule_map[i]);
		
	for (uint32_t i = 0; i < kOXTGImageFilterCount; i++)
		OXTValueRelease(s_image_filter_map[i]);
	
	for (uint32_t i = 0; i < kOXTGJoinStyleCount; i++)
		OXTValueRelease(s_join_style_map);
	
	for (uint32_t i = 0; i < kOXTGCapStyleSquare; i++)
		OXTValueRelease(s_cap_style_map);
}

template <typename T, int C>
bool _mcenumfromstring(OXTNameRef *N, OXTStringRef p_string, T &r_value)
{
	for (uint32_t i = 0; i < C; i++)
	{
		if (N[i] != nil && OXTStringIsEqualTo(p_string, OXTNameGetString(N[i]), kOXTStringOptionCompareCaseless))
		{
			r_value = (T)i;
			return true;
		}
	}
	
	return false;
}

template <typename T, int C>
bool _mcenumtostring(OXTNameRef *N, T p_value, OXTStringRef &r_string)
{
	if (p_value >= C)
		return false;
	
	if (N[p_value] == nil)
		return false;
	
	r_string = OXTValueRetain(OXTNameGetString(N[p_value]));
    return true;
}

bool OXTCanvasBlendModeFromString(OXTStringRef p_string, OXTGBlendMode &r_blend_mode)
{
	return _mcenumfromstring<OXTGBlendMode, kOXTGBlendModeCount>(s_blend_mode_map, p_string, r_blend_mode);
}

bool OXTCanvasBlendModeToString(OXTGBlendMode p_blend_mode, OXTStringRef &r_string)
{
	return _mcenumtostring<OXTGBlendMode, kOXTGBlendModeCount>(s_blend_mode_map, p_blend_mode, r_string);
}

bool OXTCanvasGradientTypeFromString(OXTStringRef p_string, OXTGGradientFunction &r_type)
{
	return _mcenumfromstring<OXTGGradientFunction, kOXTGGradientFunctionCount>(s_gradient_type_map, p_string, r_type);
}

bool OXTCanvasGradientTypeToString(OXTGGradientFunction p_type, OXTStringRef &r_string)
{
	return _mcenumtostring<OXTGGradientFunction, kOXTGGradientFunctionCount>(s_gradient_type_map, p_type, r_string);
}

bool OXTCanvasEffectTypeToString(OXTCanvasEffectType p_type, OXTStringRef &r_string)
{
	return _mcenumtostring<OXTCanvasEffectType, _OXTCanvasEffectTypeCount>(s_effect_type_map, p_type, r_string);
}

bool OXTCanvasEffectPropertyToString(OXTCanvasEffectProperty p_property, OXTStringRef &r_string)
{
	return _mcenumtostring<OXTCanvasEffectProperty, _OXTCanvasEffectPropertyCount>(s_effect_property_map, p_property, r_string);
}

bool OXTCanvasEffectPropertyFromString(OXTStringRef p_string, OXTCanvasEffectProperty &r_property)
{
	return _mcenumfromstring<OXTCanvasEffectProperty, _OXTCanvasEffectPropertyCount>(s_effect_property_map, p_string, r_property);
}

bool OXTCanvasEffectSourceToString(OXTCanvasEffectSource p_source, OXTStringRef &r_string)
{
	return _mcenumtostring<OXTCanvasEffectSource, _OXTCanvasEffectSourceCount>(s_effect_source_map, p_source, r_string);
}

bool OXTCanvasEffectSourceFromString(OXTStringRef p_string, OXTCanvasEffectSource &r_source)
{
	return _mcenumfromstring<OXTCanvasEffectSource, _OXTCanvasEffectSourceCount>(s_effect_source_map, p_string, r_source);
}

bool OXTCanvasFillRuleToString(OXTGFillRule p_fill_rule, OXTStringRef &r_string)
{
	return _mcenumtostring<OXTGFillRule, kOXTGFillRuleCount>(s_canvas_fillrule_map, p_fill_rule, r_string);
}

bool OXTCanvasFillRuleFromString(OXTStringRef p_string, OXTGFillRule &r_fill_rule)
{
	// "non-zero" is the documented name (and the one the SVG icon widget
	// sets), but only "non zero" was accepted before, so keep both.
	if (OXTStringIsEqualToCString(p_string, "non zero", kOXTStringOptionCompareCaseless))
	{
		r_fill_rule = kOXTGFillRuleNonZero;
		return true;
	}
	
	return _mcenumfromstring<OXTGFillRule, kOXTGFillRuleCount>(s_canvas_fillrule_map, p_string, r_fill_rule);
}

bool OXTCanvasImageFilterToString(OXTGImageFilter p_filter, OXTStringRef &r_string)
{
	return _mcenumtostring<OXTGImageFilter, kOXTGImageFilterCount>(s_image_filter_map, p_filter, r_string);
}

bool OXTCanvasImageFilterFromString(OXTStringRef p_string, OXTGImageFilter &r_filter)
{
	return _mcenumfromstring<OXTGImageFilter, kOXTGImageFilterCount>(s_image_filter_map, p_string, r_filter);
}

bool OXTCanvasJoinStyleToString(OXTGJoinStyle p_style, OXTStringRef &r_string)
{
	return _mcenumtostring<OXTGJoinStyle, kOXTGJoinStyleCount>(s_join_style_map, p_style, r_string);
}

bool OXTCanvasJoinStyleFromString(OXTStringRef p_string, OXTGJoinStyle &r_style)
{
	return _mcenumfromstring<OXTGJoinStyle, kOXTGJoinStyleCount>(s_join_style_map, p_string, r_style);
}

bool OXTCanvasCapStyleToString(OXTGCapStyle p_style, OXTStringRef &r_string)
{
	return _mcenumtostring<OXTGCapStyle, kOXTGCapStyleCount>(s_cap_style_map, p_style, r_string);
}

bool OXTCanvasCapStyleFromString(OXTStringRef p_string, OXTGCapStyle &r_style)
{
	return _mcenumfromstring<OXTGCapStyle, kOXTGCapStyleCount>(s_cap_style_map, p_string, r_style);
}

////////////////////////////////////////////////////////////////////////////////

bool OXTSVGThrowPathParseError(uint32_t p_char_position, OXTStringRef p_error)
{
	OXTAutoNumberRef t_number;
	if (!OXTNumberCreateWithUnsignedInteger(p_char_position + 1, &t_number))
		return false;
	
	return OXTErrorCreateAndThrow(kOXTCanvasSVGPathParseErrorTypeInfo,
								 "position", *t_number,
								 "reason", p_error,
								 nil);
}

struct OXTSVGPathCommandMap
{
	char letter;
	OXTSVGPathCommand command;
};

static OXTSVGPathCommandMap s_svg_command_map[] = {
	{'M', kOXTSVGPathMoveTo},
	{'m', kOXTSVGPathRelativeMoveTo},
	{'Z', kOXTSVGPathClose},
	{'z', kOXTSVGPathClose},
	{'L', kOXTSVGPathLineTo},
	{'l', kOXTSVGPathRelativeLineTo},
	{'H', kOXTSVGPathHorizontalLineTo},
	{'h', kOXTSVGPathRelativeHorizontalLineTo},
	{'V', kOXTSVGPathVerticalLineTo},
	{'v', kOXTSVGPathRelativeVerticalLineTo},
	{'C', kOXTSVGPathCurveTo},
	{'c', kOXTSVGPathRelativeCurveTo},
	{'S', kOXTSVGPathShorthandCurveTo},
	{'s', kOXTSVGPathRelativeShorthandCurveTo},
	{'Q', kOXTSVGPathQuadraticCurveTo},
	{'q', kOXTSVGPathRelativeQuadraticCurveTo},
	{'T', kOXTSVGPathShorthandQuadraticCurveTo},
	{'t', kOXTSVGPathRelativeShorthandQuadraticCurveTo},
	{'A', kOXTSVGPathEllipticalCurveTo},
	{'a', kOXTSVGPathRelativeEllipticalCurveTo},
};

bool OXTSVGLookupPathCommand(char p_char, OXTSVGPathCommand &r_command)
{
	for (uint32_t i = 0; i < sizeof(s_svg_command_map) / sizeof(s_svg_command_map[0]); i++)
		if (p_char == s_svg_command_map[i].letter)
		{
			r_command = s_svg_command_map[i].command;
			return true;
		}
	
	return false;
}

bool OXTSVGParsePathCommand(const char *p_string, OXTRange &x_range, OXTSVGPathCommand &r_command)
{
	if (OXTRangeIsEmpty(x_range))
		return false;
	
	if (!OXTSVGLookupPathCommand(p_string[x_range.offset], r_command))
		return false;
	
	x_range = OXTRangeIncrementOffset(x_range, 1);
	return true;
}

bool OXTSVGTryToParseRangeAsReal(const char *p_string, const OXTRange &p_range, OXTRange *r_out_range, real64_t &r_real)
{
	const char *t_start;
	t_start = p_string + p_range.offset;
	
	char *t_end;
	t_end = nil;
	
	// IM-2015-08-04: [[ Bug 15681 ]] clear errno to avoid spurious ERANGE error.
	errno = 0;
	
	real64_t t_real;
	t_real = strtod(t_start, &t_end);
	
	if ((errno == ERANGE) || (r_out_range == nil && (uindex_t)(t_end - t_start) != p_range.length) || t_end == (p_string + p_range.offset))
		return false;
	
	r_real = t_real;
	if (r_out_range != nil)
		*r_out_range = OXTRangeMake(p_range.offset, t_end - t_start);
	
	return true;
}

bool OXTSVGParseReal(const char *p_string, OXTRange &x_range, real64_t &r_real)
{
	OXTRange t_used;
	
	if (!OXTSVGTryToParseRangeAsReal(p_string, x_range, &t_used, r_real))
		return false;
	
	x_range = OXTRangeSetMinimum(x_range, t_used.offset + t_used.length);
	
	return true;
}

bool OXTSVGIsWhiteSpace(char p_char)
{
	return p_char == ' ' || p_char == '\t' || p_char == '\r' || p_char == '\n';
}

void OXTSVGSkipWhitespace(const char *p_string, OXTRange &x_range)
{
	while (!OXTRangeIsEmpty(x_range) && OXTSVGIsWhiteSpace(p_string[x_range.offset]))
		x_range = OXTRangeIncrementOffset(x_range, 1);
}

void OXTSVGSkipComma(const char *p_string, OXTRange &x_range)
{
	if (!OXTRangeIsEmpty(x_range) && p_string[x_range.offset] == ',')
		x_range = OXTRangeIncrementOffset(x_range, 1);
}

bool OXTSVGConsumeWSPCommaWSP(const char *p_string, OXTRange &x_range)
{
	OXTRange t_range;
	t_range = x_range;
	
	OXTSVGSkipWhitespace(p_string, x_range);
	OXTSVGSkipComma(p_string, x_range);
	OXTSVGSkipWhitespace(p_string, x_range);
	
	return !OXTRangeIsEqual(x_range, t_range);
}

bool OXTSVGParseParams(const char *p_string, OXTRange &x_range, OXTSVGPathCommand p_command, float32_t r_params[7], uindex_t &r_param_count)
{
	uindex_t t_param_count;
	OXTRange t_range;
	t_range = x_range;
	
	switch (p_command)
	{
		case kOXTSVGPathMoveTo:
		case kOXTSVGPathRelativeMoveTo:
			t_param_count = 2;
			break;
			
		case kOXTSVGPathClose:
			t_param_count = 0;
			break;
			
		case kOXTSVGPathLineTo:
		case kOXTSVGPathRelativeLineTo:
			t_param_count = 2;
			break;
			
		case kOXTSVGPathHorizontalLineTo:
		case kOXTSVGPathRelativeHorizontalLineTo:
			t_param_count = 1;
			break;
			
		case kOXTSVGPathVerticalLineTo:
		case kOXTSVGPathRelativeVerticalLineTo:
			t_param_count = 1;
			break;
			
		case kOXTSVGPathCurveTo:
		case kOXTSVGPathRelativeCurveTo:
			t_param_count = 6;
			break;
			
		case kOXTSVGPathShorthandCurveTo:
		case kOXTSVGPathRelativeShorthandCurveTo:
			t_param_count = 4;
			break;
			
		case kOXTSVGPathQuadraticCurveTo:
		case kOXTSVGPathRelativeQuadraticCurveTo:
			t_param_count = 4;
			break;
			
		case kOXTSVGPathShorthandQuadraticCurveTo:
		case kOXTSVGPathRelativeShorthandQuadraticCurveTo:
			t_param_count = 2;
			break;
			
		case kOXTSVGPathEllipticalCurveTo:
		case kOXTSVGPathRelativeEllipticalCurveTo:
			t_param_count = 7;
			break;
			
		default:
			OXTUnreachable();
			break;
	}
	
	for (uint32_t i = 0; i < t_param_count; i++)
	{
		real64_t t_real;
		OXTAutoNumberRef t_number;
		if (!OXTSVGParseReal(p_string, t_range, t_real))
			return OXTSVGThrowPathParseError(t_range.offset, OXTSTR("Expected number value"));
		
		OXTSVGConsumeWSPCommaWSP(p_string, t_range);
		
		r_params[i] = t_real;
	}
	
	r_param_count = t_param_count;
	x_range = t_range;
	
	return true;
}

bool OXTSVGParse(OXTStringRef p_string, OXTSVGParseCallback p_callback, void *p_context)
{
	
	// Lock the string as native - only ASCII characters are valid in SVG path data.
	// The resulting string will be the same length as the input, but with ? where
	// any non-native chars are. Since an error will be thrown at the point of the
	// first non-ASCII char, we don't have to worry about char index mapping.
	OXTAutoStringRefAsCString t_native_string;
	if (!t_native_string.Lock(p_string))
		return false;
	
	// Compute the initial range of the string.
	OXTRange t_range;
	t_range = OXTRangeMake(0, OXTCStringLength(*t_native_string));
	
	bool t_first_command;
	t_first_command = true;
	OXTSVGPathCommand t_command;
	while (!OXTRangeIsEmpty(t_range))
	{
		// First skip any whitespace in the string. After this we know that we should
		// be expecting a path command, anything else is an error.
		OXTSVGSkipWhitespace(*t_native_string, t_range);
		
		// If we don't manage to parse a path command then we assume it is a sequence
		// of the previous command.
		bool t_have_command;
		t_have_command = OXTSVGParsePathCommand(*t_native_string, t_range, t_command);
		
		if (t_first_command)
		{
			// If this is the first command then it must exist and it must be a moveto.
			if (!t_have_command ||
				(t_command != kOXTSVGPathMoveTo &&
				 t_command != kOXTSVGPathRelativeMoveTo))
				return OXTSVGThrowPathParseError(t_range.offset, OXTSTR("Path must begin with moveto command"));
			
			t_first_command = false;
		}
		else
		{
			// If this is subsequent command and we did not parse a command then we
			// must map a move to to the corresponding line to. If we previously had
			// a close, then it is an error (since you can't have multiple closes -
			// they have no params!).
			if (!t_have_command)
			{
				if (t_command == kOXTSVGPathMoveTo)
					t_command = kOXTSVGPathLineTo;
				else if (t_command == kOXTSVGPathRelativeMoveTo)
					t_command = kOXTSVGPathRelativeLineTo;
				else if (t_command == kOXTSVGPathClose)
					return OXTSVGThrowPathParseError(t_range.offset, OXTSTR("Path command character expected"));
			}
		}
		
		// Attempt to parse the parameters.
		float32_t t_params[7];
		uindex_t t_param_count;
		if (!OXTSVGParseParams(*t_native_string, t_range, t_command, t_params, t_param_count))
			return false;
		
		if (!p_callback(p_context, t_command, t_params, t_param_count))
			return false;
        
        // Skip any trailing whitespace in the string
        OXTSVGSkipWhitespace(*t_native_string, t_range);
        
	}
	
	return true;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTSVGAppendValueToString(OXTStringRef p_string, bool p_need_separator, float32_t p_value)
{
	// negative values don't need a separator due to the leading minus sign.
	if (p_need_separator && p_value >= 0)
		return OXTStringAppendFormat(p_string, " %f", p_value);
	else
		return OXTStringAppendFormat(p_string, "%f", p_value);
}

struct OXTGPathToSVGDataContext
{
	OXTStringRef string;
	OXTGPathCommand last_command;
};

bool OXTGPathToSVGDataCallback(void *p_context, OXTGPathCommand p_command, OXTGPoint *p_points, uint32_t p_point_count)
{
	OXTGPathToSVGDataContext *t_context;
	t_context = static_cast<OXTGPathToSVGDataContext*>(p_context);
	
	bool t_success;
	t_success = true;
	
	bool t_repeat_command;
	t_repeat_command = p_command == t_context->last_command;
	
	if (!t_repeat_command)
	{
		char t_command;
		switch (p_command)
		{
			case kOXTGPathCommandMoveTo:
				t_command = 'M';
				break;
				
			case kOXTGPathCommandLineTo:
				t_command = 'L';
				break;
				
			case kOXTGPathCommandQuadCurveTo:
				t_command = 'Q';
				break;
				
			case kOXTGPathCommandCubicCurveTo:
				t_command = 'C';
				break;
				
			case kOXTGPathCommandCloseSubpath:
				t_command = 'Z';
				break;
				
			case kOXTGPathCommandEnd:
				return true;
				
			default:
				OXTUnreachable();
				break;
		}
		
		t_success = OXTStringAppendNativeChar(t_context->string, t_command);
		t_context->last_command = p_command;
	}
	
	for (uint32_t i = 0; t_success && i < p_point_count; i++)
	{
		t_success = OXTSVGAppendValueToString(t_context->string, t_repeat_command || i != 0, p_points[i].x) &&
			OXTSVGAppendValueToString(t_context->string, true, p_points[i].y);
	}
	
	return t_success;
}

bool OXTGPathGetSVGData(OXTGPathRef p_path, OXTStringRef &r_string)
{
	if (OXTGPathIsEmpty(p_path))
		return OXTStringCopy(kOXTEmptyString, r_string);
	
	bool t_success;
	t_success = true;
	
	OXTStringRef t_string;
	t_string = nil;
	
	if (t_success)
		t_success = OXTStringCreateMutable(0, t_string);
	
	if (t_success)
	{
		OXTGPathToSVGDataContext t_context;
		t_context.string = t_string;
		t_context.last_command = kOXTGPathCommandEnd;
		
		t_success = OXTGPathIterate(p_path, OXTGPathToSVGDataCallback, &t_context);
	}
	
	if (t_success)
		t_success = OXTStringCopyAndRelease(t_string, r_string);
	
	if (!t_success)
		OXTValueRelease(t_string);
	
	return t_success;
}

////////////////////////////////////////////////////////////////////////////////
