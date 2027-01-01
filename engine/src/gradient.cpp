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
#include "exec-interface-types.h"
#include "objectstream.h"
#include "variable.h"

#include "path.h"

#include "meta.h"

#include "gradient.h"
#include "packed.h"
#include "nomemory.h"

typedef struct _GradientPropList
{
	const char *token;
	OXTGradientFillProperty value;
}
GradientPropList;

static GradientPropList gradientprops[] =
{
	{"type", P_GRADIENT_FILL_TYPE},
	{"ramp", P_GRADIENT_FILL_RAMP},
	{"from", P_GRADIENT_FILL_ORIGIN},
	{"to", P_GRADIENT_FILL_PRIMARY_POINT},
	{"via", P_GRADIENT_FILL_SECONDARY_POINT},
	{"quality", P_GRADIENT_FILL_QUALITY},
	{"mirror", P_GRADIENT_FILL_MIRROR},
	{"repeat", P_GRADIENT_FILL_REPEAT},
	{"wrap", P_GRADIENT_FILL_WRAP},
};

static Exec_stat OXTGradientFillLookupProperty(OXTNameRef p_token, OXTGradientFillProperty& r_prop)
{
	uint4 tablesize = ELEMENTS(gradientprops);
	while (tablesize--)
	{
		if (OXTStringIsEqualToCString(OXTNameGetString(p_token), gradientprops[tablesize].token, kOXTCompareCaseless))
		{
			r_prop = gradientprops[tablesize].value;
			return ES_NORMAL;
		}
	}
	
	OXTeerror->add(EE_GRAPHIC_BADGRADIENTKEY, 0, 0, p_token);
	return ES_ERROR;
}

void OXTGradientFillInit(OXTGradientFill *&r_gradient, OXTRectangle p_rect)
{
	r_gradient = new (nothrow) OXTGradientFill;
	r_gradient->kind = kOXTGradientKindLinear;
	r_gradient->quality = kOXTGradientQualityNormal;
	r_gradient->mirror = false;
	r_gradient->wrap = false;
	r_gradient->repeat = 1;
	r_gradient->ramp = new (nothrow) OXTGradientFillStop[2];
	r_gradient->ramp[0].offset = 0;
	r_gradient->ramp[0].color = OXTGPixelPack(kOXTGPixelFormatBGRA, 0, 0, 0, 255); // black
	r_gradient->ramp[0].hw_color = OXTGPixelPackNative(0, 0, 0, 255);
	r_gradient->ramp[1].offset = STOP_INT_MAX;
	// OXT-Beyond: from white to black. Since LiveCode 7 the first color has
	//   been white, not black, and the second one was never set: it was
	//   whatever was in memory there.
	r_gradient->ramp[1].color = r_gradient->ramp[0].color;
	r_gradient->ramp[1].hw_color = r_gradient->ramp[0].hw_color;
	r_gradient->ramp[1].difference = 0;
	r_gradient->ramp[0].color = OXTGPixelPack(kOXTGPixelFormatBGRA, 255, 255, 255, 255); // white
	r_gradient->ramp[0].hw_color = OXTGPixelPackNative(255, 255, 255, 255);
	r_gradient->ramp[0].difference = STOP_DIFF_MULT / STOP_INT_MAX;
	r_gradient->ramp_length = 2;
	r_gradient->origin.x = p_rect.x + p_rect.width / 2;
	r_gradient->origin.y = p_rect.y + p_rect.height / 2;
	r_gradient->primary.x = p_rect.x + p_rect.width * 7 / 8;
	r_gradient->primary.y = p_rect.y + p_rect.height / 2;
	r_gradient->secondary.x = p_rect.x + p_rect.width / 2;
	r_gradient->secondary.y = p_rect.y + p_rect.height * 7 / 8;
	r_gradient->old_origin.x = MININT2;
	r_gradient->old_origin.y = MININT2;
}

void OXTGradientFillFree(OXTGradientFill *p_gradient)
{
	delete[] p_gradient -> ramp;
	delete p_gradient;
}

OXTGradientFill *OXTGradientFillCopy(const OXTGradientFill *p_gradient)
{
	if (p_gradient == NULL)
		return NULL;

	OXTGradientFill *t_gradient = new (nothrow) OXTGradientFill;
	t_gradient->kind = p_gradient->kind;
	
	t_gradient->ramp_length = p_gradient->ramp_length;
	t_gradient->ramp = new (nothrow) OXTGradientFillStop[t_gradient->ramp_length];

	memcpy(t_gradient->ramp, p_gradient->ramp, sizeof(OXTGradientFillStop)*t_gradient->ramp_length);

	t_gradient->origin = p_gradient->origin;
	t_gradient->primary = p_gradient->primary;
	t_gradient->secondary = p_gradient->secondary;
	t_gradient->old_origin.x = MININT2;
	t_gradient->old_origin.y = MININT2;

	t_gradient->quality = p_gradient->quality;
	t_gradient->mirror = p_gradient->mirror;
	t_gradient->repeat = p_gradient->repeat;
	t_gradient->wrap = p_gradient->wrap;

	return t_gradient;
}

// (exec-interface-types.h)
static OXTExecEnumTypeElementInfo _kOXTInterfaceGradientFillKindElementInfo[] =
{
	{ "linear", kOXTGradientKindLinear, false },
    { "radial", kOXTGradientKindRadial, false },
	{ "conical", kOXTGradientKindConical, false },
    { "diamond", kOXTGradientKindDiamond, false },
	{ "spiral", kOXTGradientKindSpiral, false },
    { "xy", kOXTGradientKindXY, false },
	{ "sqrtxy", kOXTGradientKindSqrtXY, false },
    { "none", kOXTGradientKindNone, false },
    { "0", kOXTGradientKindNone, false },
};

static OXTExecEnumTypeInfo _kOXTInterfaceGradientFillKindTypeInfo =
{
	"Interface.GradientFillKind",
	sizeof(_kOXTInterfaceGradientFillKindElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
	_kOXTInterfaceGradientFillKindElementInfo
};

//////////

static OXTExecEnumTypeElementInfo _kOXTInterfaceGradientFillQualityElementInfo[] =
{
	{ "normal", kOXTGradientQualityNormal, false },
	{ "good", kOXTGradientQualityGood, false },
};

static OXTExecEnumTypeInfo _kOXTInterfaceGradientFillQualityTypeInfo =
{
	"Interface.GradientFillQuality",
	sizeof(_kOXTInterfaceGradientFillQualityElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
	_kOXTInterfaceGradientFillQualityElementInfo
};

////////////////////////////////////////////////////////////////////////////////

OXTExecEnumTypeInfo *kOXTInterfaceGradientFillKindTypeInfo = &_kOXTInterfaceGradientFillKindTypeInfo;
OXTExecEnumTypeInfo *kOXTInterfaceGradientFillQualityTypeInfo = &_kOXTInterfaceGradientFillQualityTypeInfo;

////////////////////////////////////////////////////////////////////////////////

static bool OXTGradientFillFetchProperty(OXTExecContext& ctxt, OXTGradientFill* p_gradient, OXTGradientFillProperty p_property, OXTExecValue& r_value)
{
	if (p_gradient == nil)
	{
		r_value . stringref_value = OXTValueRetain(kOXTEmptyString);
        r_value . type = kOXTExecValueTypeStringRef;
        return true;
	}
    
	switch (p_property)
	{
        case P_GRADIENT_FILL_TYPE:
        {
            uint1 t_gradient_kind;
            t_gradient_kind = p_gradient->kind;
            
            OXTExecFormatEnum(ctxt, kOXTInterfaceGradientFillKindTypeInfo, (intenum_t)t_gradient_kind, r_value);
			if (ctxt.HasError())
				return false;
        }
            break;
        case P_GRADIENT_FILL_RAMP:
        {
            OXTAutoStringRef t_data;
			if (!OXTGradientFillRampUnparse(p_gradient->ramp,p_gradient->ramp_length, &t_data))
				return false;
			
            r_value . stringref_value = OXTValueRetain(*t_data);
            r_value . type = kOXTExecValueTypeStringRef;
        }
            break;
        case P_GRADIENT_FILL_ORIGIN:
        {
            r_value . point_value . x = p_gradient->origin.x;
            r_value . point_value . y = p_gradient->origin.y;
            r_value . type = kOXTExecValueTypePoint;
        }
            break;
        case P_GRADIENT_FILL_PRIMARY_POINT:
        {
            r_value . point_value . x = p_gradient->primary.x;
            r_value . point_value . y = p_gradient->primary.y;
            r_value . type = kOXTExecValueTypePoint;
        }
            break;
        case P_GRADIENT_FILL_SECONDARY_POINT:
        {
            r_value . point_value . x = p_gradient->secondary.x;
            r_value . point_value . y = p_gradient->secondary.y;
            r_value . type = kOXTExecValueTypePoint;
        }
            break;
        case P_GRADIENT_FILL_QUALITY:
		{
			uint1 t_gradient_quality;
            t_gradient_quality = p_gradient->quality;
                
            OXTExecFormatEnum(ctxt, kOXTInterfaceGradientFillQualityTypeInfo, (intenum_t)t_gradient_quality, r_value);
			if (ctxt.HasError())
				return false;
		}
            break;
        case P_GRADIENT_FILL_MIRROR:
            r_value . bool_value = p_gradient -> mirror;
            r_value . type = kOXTExecValueTypeBool;
            break;
        case P_GRADIENT_FILL_REPEAT:
            r_value . uint_value = p_gradient -> repeat;
            r_value . type = kOXTExecValueTypeUInt;
            break;
        case P_GRADIENT_FILL_WRAP:
            r_value . bool_value = p_gradient -> wrap;
            r_value . type = kOXTExecValueTypeBool;
            break;
	}
	
	return true;
}

bool OXTGradientFillGetElement(OXTExecContext& ctxt, OXTGradientFill* p_gradient, OXTNameRef p_prop, OXTExecValue& r_value)
{
    OXTGradientFillProperty t_property;
    if (OXTGradientFillLookupProperty(p_prop, t_property) != ES_NORMAL)
        return false;
    
    return OXTGradientFillFetchProperty(ctxt, p_gradient, t_property, r_value);
}

bool OXTGradientFillGetProperties(OXTExecContext& ctxt, OXTGradientFill* p_gradient, OXTExecValue& r_value)
{
	if (p_gradient == nil)
	{
        r_value . arrayref_value = OXTValueRetain(kOXTEmptyArray);
        r_value . type = kOXTExecValueTypeArrayRef;
        return true;
	}
	uint4 tablesize = ELEMENTS(gradientprops);
    
    OXTAutoArrayRef v;
    if (!OXTArrayCreateMutable(&v))
        return false;
    
    bool t_success;
    t_success = true;
    
    {
        OXTErrorsLocked t_locked;
        while (t_success && tablesize--)
        {
            OXTValueRef t_prop_value;

            OXTExecValue t_value;
            t_success = OXTGradientFillFetchProperty(ctxt, p_gradient, gradientprops[tablesize].value, t_value);
            if (t_success)
            {
                OXTExecTypeConvertAndReleaseAlways(ctxt, t_value . type, &t_value , kOXTExecValueTypeValueRef, &t_prop_value);
                t_success = !ctxt . HasError();
            }
            if (t_success)
                t_success = OXTArrayStoreValue(*v, false, OXTNAME(gradientprops[tablesize].token), t_prop_value);
        }
    }
    
    if (t_success)
    {
        r_value . arrayref_value = OXTValueRetain(*v);
        r_value . type = kOXTExecValueTypeArrayRef;
        return true;
    }
    
    return false;
}

static void OXTGradientFillSetEnumProperty(OXTExecContext& ctxt, OXTGradientFill*& p_gradient, OXTGradientFillProperty which, OXTExecValue p_value, bool& x_dirty)
{
    intenum_t t_value;
    switch (which)
    {
        case P_GRADIENT_FILL_TYPE:
        {
            OXTExecParseEnum(ctxt, kOXTInterfaceGradientFillKindTypeInfo, p_value, t_value);
            if (!ctxt . HasError())
            {
                OXTGradientFillKind t_new_gradient_kind;
                t_new_gradient_kind = (OXTGradientFillKind)t_value;
                if (t_new_gradient_kind != p_gradient->kind)
                {
                    p_gradient->kind = t_new_gradient_kind;
                    x_dirty = true;
                }
            }
        }
            break;
            
        case P_GRADIENT_FILL_QUALITY:
        {
            OXTExecParseEnum(ctxt, kOXTInterfaceGradientFillQualityTypeInfo, p_value, t_value);
            if (!ctxt . HasError())
            {
                OXTGradientFillQuality t_new_gradient_quality;
                t_new_gradient_quality = (OXTGradientFillQuality)t_value;
                if (t_new_gradient_quality != p_gradient->quality)
                {
                    p_gradient->quality = t_new_gradient_quality;
                    x_dirty = true;
                }
            }
        }
            break;
        default:
            break;
    }
}

static void OXTGradientFillSetPointProperty(OXTGradientFill*& p_gradient, OXTGradientFillProperty which, OXTPoint p_value, bool& x_dirty)
{
    switch (which)
    {
        case P_GRADIENT_FILL_ORIGIN:
            p_gradient->origin.x = p_value . x;
            p_gradient->origin.y = p_value . y;
            x_dirty = true;
            break;
        case P_GRADIENT_FILL_PRIMARY_POINT:
            p_gradient->primary.x = p_value . x;
            p_gradient->primary.y = p_value . y;
            x_dirty = true;
            break;
        case P_GRADIENT_FILL_SECONDARY_POINT:
            p_gradient->secondary.x = p_value . x;
            p_gradient->secondary.y = p_value . y;
            x_dirty = true;
            break;
            
        default:
            break;
    }
}

static void OXTGradientFillSetBoolProperty(OXTGradientFill*& p_gradient, OXTGradientFillProperty which, bool p_value, bool& x_dirty)
{
    switch (which)
    {
        case P_GRADIENT_FILL_MIRROR:
            if (p_gradient->mirror != p_value)
            {
                p_gradient->mirror = p_value;
                x_dirty = true;
            }
            break;
        case P_GRADIENT_FILL_WRAP:
            if (p_gradient->wrap != p_value)
            {
                p_gradient->wrap = p_value;
                x_dirty = true;
            }
            break;
            
        default:
            break;
    }
}

static void OXTGradientFillSetUIntProperty(OXTGradientFill*& p_gradient, OXTGradientFillProperty which, uinteger_t p_uint, bool& x_dirty)
{
    switch (which)
    {
        case P_GRADIENT_FILL_REPEAT:
        {
            uint4 t_new_repeat;
            t_new_repeat = OXTU_max(1U, OXTU_min(p_uint, 255U));
            if (p_gradient->repeat != t_new_repeat)
            {
                p_gradient->repeat = (uint1)t_new_repeat;
                x_dirty = true;
            }
        }
            break;
            
        default:
            break;
    }
}

static bool OXTGradientFillStoreProperty(OXTExecContext& ctxt, OXTGradientFill*& p_gradient, OXTGradientFillProperty which, OXTRectangle rect, OXTExecValue p_value, bool &dirty)
{
	OXTGradientFill *t_gradient = nil;
	bool t_success = true;
    
	if (p_gradient == nil)
    {
		OXTGradientFillInit(t_gradient, rect);
        dirty = true;
    }
	else
		t_gradient = p_gradient;
       
	switch (which)
	{
        case P_GRADIENT_FILL_TYPE:
        case P_GRADIENT_FILL_QUALITY:
            OXTGradientFillSetEnumProperty(ctxt, t_gradient, which, p_value, dirty);
            break;
        case P_GRADIENT_FILL_RAMP:
        {
            OXTAutoStringRef t_data;
            OXTExecTypeConvertAndReleaseAlways(ctxt, p_value . type, &p_value , kOXTExecValueTypeStringRef, &(&t_data));
            if (!OXTGradientFillRampParse(t_gradient->ramp, t_gradient->ramp_length, *t_data))
            {
                ctxt . LegacyThrow(EE_GRAPHIC_BADGRADIENTRAMP);
                t_success = false;
            }
            dirty = true;
        }
            break;
        case P_GRADIENT_FILL_ORIGIN:
        case P_GRADIENT_FILL_PRIMARY_POINT:
        case P_GRADIENT_FILL_SECONDARY_POINT:
        {
            OXTPoint t_value;
            OXTExecTypeConvertAndReleaseAlways(ctxt, p_value . type, &p_value , kOXTExecValueTypePoint, &t_value);
            if (!ctxt . HasError())
                OXTGradientFillSetPointProperty(t_gradient, which, t_value, dirty);
            else
            {
                // OXT-Beyond: t_gradient, as p_gradient is nil when the graphic
                //   has no gradient yet, and the engine ended here then.
                t_gradient->old_origin.x = MININT2;
                t_gradient->old_origin.y = MININT2;
                dirty = true;
            }
        }
            break;
        case P_GRADIENT_FILL_MIRROR:
        case P_GRADIENT_FILL_WRAP:
        {
            // OXT-Beyond: a value that is no boolean is false here, and one
            //   that is no number is the most below (255). The conversion sets
            //   nothing then, and what happened to be in memory was taken:
            //   these in LiveCode's versions for Windows, and others in ours.
            bool t_value = false;
            OXTExecTypeConvertAndReleaseAlways(ctxt, p_value . type, &p_value , kOXTExecValueTypeBool, &t_value);
            OXTGradientFillSetBoolProperty(t_gradient, which, t_value, dirty);
        }
            break;
        case P_GRADIENT_FILL_REPEAT:
        {
            uinteger_t t_value = UINT32_MAX;
            OXTExecTypeConvertAndReleaseAlways(ctxt, p_value . type, &p_value , kOXTExecValueTypeUInt, &t_value);
            OXTGradientFillSetUIntProperty(t_gradient, which, t_value, dirty);
        }
            break;
            
        default:
            break;
	}
	if (!t_success)
	{
		if (p_gradient == nil)
			OXTGradientFillFree(t_gradient);
		return false;
	}
    
	if (dirty)
	{
		if (p_gradient == nil)
			p_gradient = t_gradient;
	}
	else
	{
		if (p_gradient == nil)
			OXTGradientFillFree(t_gradient);
	}
	return t_success;
}

bool OXTGradientFillSetElement(OXTExecContext& ctxt, OXTGradientFill*& x_gradient, OXTNameRef p_prop, OXTRectangle rect, OXTExecValue p_setting, bool &dirty)
{
    OXTGradientFillProperty t_property;
    if (OXTGradientFillLookupProperty(p_prop, t_property) != ES_NORMAL)
        return false;
    
    return OXTGradientFillStoreProperty(ctxt, x_gradient, t_property, rect, p_setting, dirty);
}

bool OXTGradientFillSetProperties(OXTExecContext& ctxt, OXTGradientFill*& x_gradient, OXTRectangle rect, OXTExecValue p_value, bool& r_dirty)
{
	OXTGradientFill *t_gradient = nil;
	
	if (x_gradient == nil)
	{
		OXTGradientFillInit(t_gradient, rect);
		r_dirty = true;
	}
	else
		t_gradient = x_gradient;
    
	uint4 tablesize = ELEMENTS(gradientprops);

    // AL-2014-05-21: [[ Bug 12459 ]] Ensure setting gradient property to anything
    //  that isn't an array does the same as setting it to 'empty'.
    if (p_value . type == kOXTExecValueTypeValueRef &&
        (OXTValueIsEmpty(p_value . valueref_value) ||
         (OXTValueGetTypeCode(p_value . valueref_value) != kOXTValueTypeCodeArray)))
    {
        // OXT-Beyond: with its ramp, which was left in memory here and below.
        OXTGradientFillFree(t_gradient);
        t_gradient = nil;
        x_gradient = nil;
        r_dirty = true;
    }
    else
    {
        OXTAutoArrayRef t_array;
        OXTExecTypeConvertAndReleaseAlways(ctxt, p_value . type, &p_value , kOXTExecValueTypeArrayRef, &(&t_array));
        if (ctxt . HasError())
        {
            // OXT-Beyond: only the one made above. The graphic keeps its own.
            if (x_gradient == nil)
                OXTGradientFillFree(t_gradient);
            return false;
        }
        
        if (OXTArrayIsEmpty(*t_array))
        {
            OXTGradientFillFree(t_gradient);
            t_gradient = nil;
            x_gradient = nil;
            r_dirty = true;
        }
        else
        {
            OXTErrorsLocked t_locked;
            while (tablesize--)
            {
                OXTValueRef t_prop_value;
                
                if (OXTArrayFetchValue(*t_array, false, OXTNAME(gradientprops[tablesize].token), t_prop_value))
                {
                    OXTExecValue t_value;
                    t_value . valueref_value = OXTValueRetain(t_prop_value);
                    t_value . type = kOXTExecValueTypeValueRef;
                    OXTGradientFillStoreProperty(ctxt, t_gradient, gradientprops[tablesize].value, rect, t_value, r_dirty);
                    ctxt . IgnoreLastError();
                }
            }
        }
    }
    
	if (r_dirty)
	{
		if (x_gradient == nil)
			x_gradient = t_gradient;
	}
	else
	{
		if (x_gradient == nil)
			OXTGradientFillFree(t_gradient);
	}
    
    return true;
}


int cmp_gradient_fill_stops(const void *a, const void *b)
{
	return ((OXTGradientFillStop*)a)->offset - ((OXTGradientFillStop*)b)->offset;
}

Boolean OXTGradientFillRampParse(OXTGradientFillStop* &r_stops, uint1 &r_stop_count, OXTStringRef p_data)
{
	Boolean allvalid = True;
	bool ordered = true;
	uint4 t_nstops = 0;
    uint4 l = OXTStringGetLength(p_data);

	OXTAutoMallocPointer<char>t_data;
    if (!OXTStringConvertToCString(p_data, &t_data))
    {
        OXTNoMemoryTellScript();
        r_stops = nullptr;
        r_stop_count = 0;
        return False;
    }
    const char *sptr = *t_data;
    // avoid overflow in the case of extremely long ramps
	while(t_nstops < 255 && (l != 0))
	{
		Boolean done1, done2;
		uint4 offset;
        offset = (uint4) (STOP_INT_MAX * (GRADIENT_ROUND_EPSILON + OXTU_fmin(1.0,OXTU_fmax(0.0,OXTU_strtor8(sptr, l, ',', done1)))));
		uint1 r, g, b, a;
		r = OXTU_max(0, OXTU_min(255, OXTU_strtol(sptr, l, ',', done2)));
		done1 &= done2;	
		g = OXTU_max(0, OXTU_min(255, OXTU_strtol(sptr, l, ',', done2)));
		done1 &= done2;
		b = OXTU_max(0, OXTU_min(255, OXTU_strtol(sptr, l, ',', done2)));
		done1 &= done2;

		// OXT-Beyond: (a ramp that does not start with a number leaves sptr at its
		//   first character, and there is none before that)
		if (l == 0 || (sptr != *t_data && *(sptr-1) == '\n'))
			a = 255;
		else
			a = OXTU_max(0, OXTU_min(255, OXTU_strtol(sptr, l, ',', done2)));
		
		while (l && !isdigit((uint1)*sptr) && *sptr != '-' && *sptr != '+')
		{
			l--;
			sptr++;
		}
		if (!done1 || !done2)
			allvalid = False;
		if (t_nstops > 0 && offset < r_stops[t_nstops-1].offset)
			ordered = false;
		
		if (t_nstops+1 > r_stop_count)
			OXTU_realloc((char **)&r_stops, t_nstops, t_nstops + 1, sizeof(OXTGradientFillStop));
		r_stops[t_nstops].offset = offset;
		if (t_nstops > 0 && offset != r_stops[t_nstops-1].offset)
			r_stops[t_nstops-1].difference = STOP_DIFF_MULT / (offset - r_stops[t_nstops-1].offset);
		r_stops[t_nstops].color =  OXTGPixelPack(kOXTGPixelFormatBGRA, r, g, b, a);
		r_stops[t_nstops++].hw_color = OXTGPixelPackNative(r, g, b, a);
	}
	r_stop_count = t_nstops;
	if (!ordered)
	{
		qsort(r_stops, r_stop_count, sizeof(OXTGradientFillStop), cmp_gradient_fill_stops);
		for (uint4 i = 1; i < r_stop_count; i++)
			if (r_stops[i].offset != r_stops[i - 1].offset)
				r_stops[i - 1].difference = STOP_DIFF_MULT / (r_stops[i].offset - r_stops[i - 1].offset);
	}
	return allvalid;
}

bool OXTGradientFillRampUnparse(OXTGradientFillStop* p_stops, uint1 p_stop_count, OXTStringRef& r_data)
{
	uint4 i;

    OXTAutoListRef t_ramp;
    if (!OXTListCreateMutable('\n', &t_ramp))
        return false;
    
	for (i=0; i<p_stop_count; i++)
	{
        OXTAutoStringRef t_string;
		uint1 r, g, b, a;
		
		a = (p_stops[i].color >> 24) & 0xFF;
		r = (p_stops[i].color >> 16) & 0xFF;
		g = (p_stops[i].color >> 8) & 0xFF;
		b = (p_stops[i].color) & 0xFF;
		
		// MW-2008-08-07: Adjusting the precision of the stop value since we have at most 65535 values
		//   which therefore need no more than 100000 decimal values.
        const char *t_format;
        t_format = a == 255 ? "%.5f,%d,%d,%d" : "%.5f,%d,%d,%d,%d";
		if (!OXTStringFormat(&t_string, t_format, (p_stops[i].offset * (1.0 / STOP_INT_MAX) + GRADIENT_ROUND_EPSILON), r, g, b, a))
			return false;
		
		if (!OXTListAppend(*t_ramp, *t_string))
			return false;
	}

	return OXTListCopyAsString(*t_ramp, r_data);
}

uint4 OXTGradientFillMeasure(OXTGradientFill *p_gradient)
{
	return 3 + 4 * 3 + p_gradient -> ramp_length * 6;
}

IO_stat OXTGradientFillSerialize(OXTGradientFill *p_gradient, OXTObjectOutputStream& p_stream)
{
	IO_stat t_stat;

	t_stat = p_stream . WriteU8((p_gradient->kind << 4) | (p_gradient->quality << 2) | (p_gradient->mirror << 1) | (p_gradient->wrap));
	if (t_stat == IO_NORMAL)
		t_stat = p_stream . WriteU8(p_gradient -> repeat);
	if (t_stat == IO_NORMAL)
		t_stat = p_stream . WriteU8(p_gradient -> ramp_length);

    if (t_stat == IO_NORMAL)
        t_stat = p_stream.WritePoint(p_gradient->origin);
    if (t_stat == IO_NORMAL)
        t_stat = p_stream.WritePoint(p_gradient->primary);
    if (t_stat == IO_NORMAL)
        t_stat = p_stream.WritePoint(p_gradient->secondary);

	for(int i = 0; i < p_gradient -> ramp_length; ++i)
	{
		t_stat = p_stream . WriteU16((uint16_t)p_gradient -> ramp[i] . offset);
		if (t_stat == IO_NORMAL)
			t_stat = p_stream . WriteU32(p_gradient -> ramp[i] . color);
	}

	return t_stat;
}

IO_stat OXTGradientFillUnserialize(OXTGradientFill *p_gradient, OXTObjectInputStream& p_stream)
{
	IO_stat t_stat;

	uint1 t_packed;
	t_stat = p_stream . ReadU8(t_packed);
	if (t_stat == IO_NORMAL)
		t_stat = p_stream . ReadU8(p_gradient -> repeat);
	if (t_stat == IO_NORMAL)
		t_stat = p_stream . ReadU8(p_gradient -> ramp_length);

	OXTPoint *t_points;
	t_points = &p_gradient -> origin;
	for(int i = 0; i < 3 && t_stat == IO_NORMAL; ++i)
	{
		t_stat = p_stream . ReadS16(t_points[i] . x);
		if (t_stat == IO_NORMAL)
			t_stat = p_stream . ReadS16(t_points[i] . y);
	}

	if (t_stat == IO_NORMAL)
	{
		if (p_gradient != NULL)
			delete[] p_gradient -> ramp; /* Allocated with new[] */
		p_gradient -> ramp = new (nothrow) OXTGradientFillStop[p_gradient -> ramp_length];
		for(int i = 0; i < p_gradient -> ramp_length && t_stat == IO_NORMAL; ++i)
		{
			uint16_t t_offset;
			t_stat = p_stream . ReadU16(t_offset);
			if (t_stat == IO_NORMAL)
			{
				p_gradient -> ramp[i] . offset = t_offset;
				
				uint32_t t_color;
				t_stat = p_stream . ReadU32(t_color);
				if (t_stat == IO_NORMAL)
				{
					p_gradient -> ramp[i] . color = t_color;
					
					uint8_t r, g, b, a;
					OXTGPixelUnpack(kOXTGPixelFormatBGRA, t_color, r, g, b, a);
					p_gradient -> ramp[i] . hw_color = OXTGPixelPackNative(r, g, b, a);
				}
			}
		}
	}

	if (t_stat == IO_NORMAL)
	{
		p_gradient->kind = t_packed >> 4;
		p_gradient->quality = (t_packed >> 2) & 0x03;
		p_gradient->mirror = (t_packed >> 1) & 0x01;
		p_gradient->wrap = t_packed & 0x01;

		for (uint4 i = 1; i < p_gradient->ramp_length; i++)
			if (p_gradient->ramp[i].offset != p_gradient->ramp[i - 1].offset)
				p_gradient->ramp[i - 1].difference = STOP_DIFF_MULT / (p_gradient->ramp[i].offset - p_gradient->ramp[i - 1].offset);
	}

	return t_stat;
}
