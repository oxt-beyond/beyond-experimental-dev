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
#include "oxtio.h"
#include "sysdefs.h"
#include "oxtstring.h"

#include "object.h"
#include "stack.h"
#include "cdata.h"
#include "objptr.h"
#include "field.h"
#include "object.h"
#include "button.h"
#include "card.h"
#include "exec.h"
#include "util.h"
#include "group.h"
#include "image.h"
#include "graphic.h"

#include "exec-interface.h"

////////////////////////////////////////////////////////////////////////////////

OXTPropertyInfo OXTGraphic::kProperties[] =
{
	DEFINE_RW_OBJ_PROPERTY(P_ANTI_ALIASED, Bool, OXTGraphic, AntiAliased)
	DEFINE_RW_OBJ_ENUM_PROPERTY(P_FILL_RULE, InterfaceGraphicFillRule, OXTGraphic, FillRule)
	DEFINE_RW_OBJ_ENUM_PROPERTY(P_EDIT_MODE, InterfaceGraphicEditMode, OXTGraphic, EditMode)
	DEFINE_RW_OBJ_ENUM_PROPERTY(P_CAP_STYLE, InterfaceGraphicCapStyle, OXTGraphic, CapStyle)
	DEFINE_RW_OBJ_ENUM_PROPERTY(P_JOIN_STYLE, InterfaceGraphicJoinStyle, OXTGraphic, JoinStyle)
	DEFINE_RW_OBJ_PROPERTY(P_MITER_LIMIT, Double, OXTGraphic, MiterLimit)
	DEFINE_RW_OBJ_PROPERTY(P_LINE_SIZE, Int16, OXTGraphic, LineSize)
	DEFINE_RW_OBJ_PROPERTY(P_PEN_WIDTH, Int16, OXTGraphic, LineSize)
	DEFINE_RW_OBJ_PROPERTY(P_PEN_HEIGHT, Int16, OXTGraphic, LineSize)
	DEFINE_RW_OBJ_PROPERTY(P_POLY_SIDES, Int16, OXTGraphic, PolySides)
	DEFINE_RW_OBJ_PROPERTY(P_ANGLE, Int16, OXTGraphic, Angle)
	DEFINE_RW_OBJ_PROPERTY(P_START_ANGLE, Int16, OXTGraphic, StartAngle)
	DEFINE_RW_OBJ_PROPERTY(P_ARC_ANGLE, Int16, OXTGraphic, ArcAngle)
	DEFINE_RW_OBJ_PROPERTY(P_ROUND_RADIUS, Int16, OXTGraphic, RoundRadius)
	DEFINE_RW_OBJ_PROPERTY(P_ARROW_SIZE, Int16, OXTGraphic, ArrowSize)
	DEFINE_RW_OBJ_PROPERTY(P_START_ARROW, Bool, OXTGraphic, StartArrow)
	DEFINE_RW_OBJ_PROPERTY(P_END_ARROW, Bool, OXTGraphic, EndArrow)
	DEFINE_RW_OBJ_PROPERTY(P_MARKER_LSIZE, Int16, OXTGraphic, MarkerLineSize)
	DEFINE_RW_OBJ_PROPERTY(P_MARKER_DRAWN, Bool, OXTGraphic, MarkerDrawn)
	DEFINE_RW_OBJ_PROPERTY(P_MARKER_OPAQUE, Bool, OXTGraphic, MarkerOpaque)
	DEFINE_RW_OBJ_PROPERTY(P_ROUND_ENDS, Bool, OXTGraphic, RoundEnds)
	DEFINE_RW_OBJ_PROPERTY(P_DONT_RESIZE, Bool, OXTGraphic, DontResize)
	DEFINE_RW_OBJ_ENUM_PROPERTY(P_STYLE, InterfaceGraphicStyle, OXTGraphic, Style)
	DEFINE_RW_OBJ_PROPERTY(P_SHOW_NAME, Bool, OXTGraphic, ShowName)
	DEFINE_RW_OBJ_NON_EFFECTIVE_PROPERTY(P_LABEL, String, OXTGraphic, Label)
	DEFINE_RO_OBJ_EFFECTIVE_PROPERTY(P_LABEL, String, OXTGraphic, Label)
	DEFINE_RW_OBJ_NON_EFFECTIVE_PROPERTY(P_UNICODE_LABEL, BinaryString, OXTGraphic, UnicodeLabel)
	DEFINE_RO_OBJ_EFFECTIVE_PROPERTY(P_UNICODE_LABEL, BinaryString, OXTGraphic, UnicodeLabel)
	DEFINE_RW_OBJ_NON_EFFECTIVE_PROPERTY(P_TEXT, String, OXTGraphic, Label)
	DEFINE_RO_OBJ_EFFECTIVE_PROPERTY(P_TEXT, String, OXTGraphic, Label)
	DEFINE_RW_OBJ_NON_EFFECTIVE_PROPERTY(P_UNICODE_TEXT, BinaryString, OXTGraphic, UnicodeLabel)
	DEFINE_RO_OBJ_EFFECTIVE_PROPERTY(P_UNICODE_TEXT, BinaryString, OXTGraphic, UnicodeLabel)
	DEFINE_RW_OBJ_PROPERTY(P_FILLED, Bool, OXTGraphic, Filled)
	DEFINE_RW_OBJ_PROPERTY(P_OPAQUE, Bool, OXTGraphic, Filled)
    
    DEFINE_RW_OBJ_RECORD_PROPERTY(P_GRADIENT_FILL, OXTGraphic, GradientFill)
    DEFINE_RW_OBJ_RECORD_PROPERTY(P_GRADIENT_STROKE, OXTGraphic, GradientStroke)
    
    DEFINE_RW_OBJ_LIST_PROPERTY(P_MARKER_POINTS, LegacyPoints, OXTGraphic, MarkerPoints)
    DEFINE_RW_OBJ_LIST_PROPERTY(P_DASHES, ItemsOfLooseUInt, OXTGraphic, Dashes)
    // AL-2014-09-23: [[ Bug 13521 ]] Mark non-effective versions of properties as such
    DEFINE_RW_OBJ_NON_EFFECTIVE_LIST_PROPERTY(P_POINTS, LegacyPoints, OXTGraphic, Points)
    DEFINE_RW_OBJ_NON_EFFECTIVE_LIST_PROPERTY(P_RELATIVE_POINTS, LegacyPoints, OXTGraphic, RelativePoints)
    // SN-2014-06-24: [[ rect_point ]] allow effective [relative] points as read-only
    DEFINE_RO_OBJ_EFFECTIVE_LIST_PROPERTY(P_POINTS, LegacyPoints, OXTGraphic, Points)
    DEFINE_RO_OBJ_EFFECTIVE_LIST_PROPERTY(P_RELATIVE_POINTS, LegacyPoints, OXTGraphic, RelativePoints)
};

OXTObjectPropertyTable OXTGraphic::kPropertyTable =
{
	&OXTControl::kPropertyTable,
	sizeof(kProperties) / sizeof(kProperties[0]),
	&kProperties[0],
	nil,
};

////////////////////////////////////////////////////////////////////////////////

enum OXTInterfaceGraphicStyle
{
	kOXTGraphicStyleRectangle = F_G_RECTANGLE,
	kOXTGraphicStyleRoundrect = F_ROUNDRECT,
	kOXTGraphicStylePolygon = F_POLYGON,
	kOXTGraphicStyleCurve = F_CURVE,
	kOXTGraphicStyleOval = F_OVAL,
	kOXTGraphicStyleRegular = F_REGULAR,
	kOXTGraphicStyleLine = F_LINE,
	kOXTGraphicStyleText,
	kOXTGraphicStyleArc,
};

//////////

static OXTExecEnumTypeElementInfo _kOXTInterfaceGraphicFillRuleElementInfo[] =
{	
	{ "none", kOXTFillRuleNone, false },
	{ "nonzero", kOXTFillRuleNonZero, false },
	{ "evenodd", kOXTFillRuleEvenOdd, false },
};

static OXTExecEnumTypeInfo _kOXTInterfaceGraphicFillRuleTypeInfo =
{
	"Interface.GraphicFillRule",
	sizeof(_kOXTInterfaceGraphicFillRuleElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
	_kOXTInterfaceGraphicFillRuleElementInfo
};

//////////

static OXTExecEnumTypeElementInfo _kOXTInterfaceGraphicEditModeElementInfo[] =
{	
	{ "none", kOXTEditModeNone, false },
	{ "fillgradient", kOXTEditModeFillGradient, false },
	{ "strokegradient", kOXTEditModeStrokeGradient, false },
	{ "polygon", kOXTEditModePolygon, false },
};

static OXTExecEnumTypeInfo _kOXTInterfaceGraphicEditModeTypeInfo =
{
	"Interface.GraphicEditMode",
	sizeof(_kOXTInterfaceGraphicEditModeElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
	_kOXTInterfaceGraphicEditModeElementInfo
};

//////////

static OXTExecEnumTypeElementInfo _kOXTInterfaceGraphicCapStyleElementInfo[] =
{	
	{ "round", CapRound, false },
	{ "square", CapProjecting, false },
	{ "butt", CapButt, false },
};

static OXTExecEnumTypeInfo _kOXTInterfaceGraphicCapStyleTypeInfo =
{
	"Interface.GraphicCapStyle",
	sizeof(_kOXTInterfaceGraphicCapStyleElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
	_kOXTInterfaceGraphicCapStyleElementInfo
};

//////////

static OXTExecEnumTypeElementInfo _kOXTInterfaceGraphicJoinStyleElementInfo[] =
{	
	{ "round", JoinRound, false },
	{ "bevel", JoinBevel, false },
	{ "miter", JoinMiter, false },
};

static OXTExecEnumTypeInfo _kOXTInterfaceGraphicJoinStyleTypeInfo =
{
	"Interface.GraphicJoinStyle",
	sizeof(_kOXTInterfaceGraphicJoinStyleElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
	_kOXTInterfaceGraphicJoinStyleElementInfo
};

//////////

static OXTExecEnumTypeElementInfo _kOXTInterfaceGraphicStyleElementInfo[] =
{	
	{ OXTrectanglestring, kOXTGraphicStyleRectangle, false },
	{ OXTroundrectstring, kOXTGraphicStyleRoundrect, false },
	{ OXTpolygonstring, kOXTGraphicStylePolygon, false },
	{ OXTcurvestring, kOXTGraphicStyleCurve, false },
	{ OXTovalstring, kOXTGraphicStyleOval, false },
	{ OXTregularstring, kOXTGraphicStyleRegular, false },
	{ OXTlinestring, kOXTGraphicStyleLine, false },
	{ OXTtextstring, kOXTGraphicStyleText, false },
	{ OXTarcstring, kOXTGraphicStyleArc, false },
};

static OXTExecEnumTypeInfo _kOXTInterfaceGraphicStyleTypeInfo =
{
	"Interface.GraphicStyle",
	sizeof(_kOXTInterfaceGraphicStyleElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
	_kOXTInterfaceGraphicStyleElementInfo
};


////////////////////////////////////////////////////////////////////////////////

OXTExecEnumTypeInfo *kOXTInterfaceGraphicFillRuleTypeInfo = &_kOXTInterfaceGraphicFillRuleTypeInfo;
OXTExecEnumTypeInfo *kOXTInterfaceGraphicEditModeTypeInfo = &_kOXTInterfaceGraphicEditModeTypeInfo;
OXTExecEnumTypeInfo *kOXTInterfaceGraphicCapStyleTypeInfo = &_kOXTInterfaceGraphicCapStyleTypeInfo;
OXTExecEnumTypeInfo *kOXTInterfaceGraphicJoinStyleTypeInfo = &_kOXTInterfaceGraphicJoinStyleTypeInfo;
OXTExecEnumTypeInfo *kOXTInterfaceGraphicStyleTypeInfo = &_kOXTInterfaceGraphicStyleTypeInfo;

////////////////////////////////////////////////////////////////////////////////

void OXTGraphic::Redraw(OXTRectangle drect)
{
	if (rect.x != drect.x || rect.y != drect.y || 
		rect.width != drect.width || rect.height != drect.height)
    {
        /* If the rect has changed, then notify the change to the selection
         * layer. */
        if (opened && (getselected() || m_edit_tool != nullptr))
        {
            getcard()->dirtyselection(drect);
            getcard()->dirtyselection(rect);
        }
        
        if (resizeparent())
            return;
    }
    
	if (!opened)
		return;

	// MW-2011-08-18: [[ Layers ]] Notify of rect changed and invalidate.
	layer_rectchanged(drect, true);
}

void OXTGraphic::Redraw()
{
	Redraw(rect);
}

////////////////////////////////////////////////////////////////////////////////

void OXTGraphic::GetAntiAliased(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_G_ANTI_ALIASED);
}

void OXTGraphic::SetAntiAliased(OXTExecContext& ctxt, bool setting)
{
	if (changeflag(setting, F_G_ANTI_ALIASED))
		Redraw();
}

void OXTGraphic::GetFillRule(OXTExecContext& ctxt, intenum_t& r_rule)
{
	r_rule = getfillrule();
}

void OXTGraphic::SetFillRule(OXTExecContext& ctxt, intenum_t rule)
{
	uint1 t_new_fill_rule;
	t_new_fill_rule = (uint1)rule;

	if (t_new_fill_rule != getfillrule())
	{
		setfillrule(t_new_fill_rule);
		Redraw();
	}
}

void OXTGraphic::GetEditMode(OXTExecContext& ctxt, intenum_t& r_mode)
{
	if (m_edit_tool == NULL)
		r_mode = kOXTEditModeNone;
	else
		r_mode = m_edit_tool -> type();
}

void OXTGraphic::SetEditMode(OXTExecContext& ctxt, intenum_t mode)
{
	OXTEditMode t_old_mode;
	if (m_edit_tool == NULL)
		t_old_mode = kOXTEditModeNone;
	else
		t_old_mode = m_edit_tool->type();

	OXTEditMode t_new_mode = (OXTEditMode)mode;

	if (t_old_mode != t_new_mode)
	{
		if (m_edit_tool != NULL)
		{
            /* Dirty the previous edit tool's rect. */
            getcard()->dirtyselection(m_edit_tool->drawrect());
        
			delete m_edit_tool;
			m_edit_tool = NULL;
		}

		OXTEditTool *t_new_tool = NULL;
		switch (t_new_mode)
		{
		case kOXTEditModeFillGradient:
			if (m_fill_gradient != NULL)
				t_new_tool = new (nothrow) OXTGradientEditTool(this, t_new_mode);
			break;
		case kOXTEditModeStrokeGradient:
			if (m_stroke_gradient != NULL)
				t_new_tool = new (nothrow) OXTGradientEditTool(this, t_new_mode);
			break;
		case kOXTEditModePolygon:
			t_new_tool = new (nothrow) OXTPolygonEditTool(this);
			break;
		case kOXTEditModeNone:
			break;
		}
		m_edit_tool = t_new_tool;

        if (m_edit_tool != nullptr)
        {
            /* Dirty the new edit tool's rect. */
            getcard()->dirtyselection(m_edit_tool->drawrect());
        }
	}
}

void OXTGraphic::GetCapStyle(OXTExecContext& ctxt, intenum_t& r_style)
{
	uint2 style;
	style = getcapstyle();
	r_style = (intenum_t)style;
}

void OXTGraphic::SetCapStyle(OXTExecContext& ctxt, intenum_t style)
{
	uint2 t_new_style;
	t_new_style = (uint2)style;
	if (t_new_style != getcapstyle())
	{
		OXTRectangle t_oldrect = rect;
		setcapstyle(t_new_style);
		compute_minrect();
		Redraw(t_oldrect);
	}
}

void OXTGraphic::GetJoinStyle(OXTExecContext& ctxt, intenum_t& r_style)
{
	uint2 style;
	style = getjoinstyle();
	r_style = (intenum_t)style;
}

void OXTGraphic::SetJoinStyle(OXTExecContext& ctxt, intenum_t style)
{
	uint2 t_new_style;
	t_new_style = (uint2)style;
	if (t_new_style != getjoinstyle())
	{
		OXTRectangle t_oldrect = rect;
		setjoinstyle(t_new_style);
		compute_minrect();
		Redraw(t_oldrect);
	}
}

void OXTGraphic::GetMiterLimit(OXTExecContext& ctxt, double& r_limit)
{
	r_limit = m_stroke_miter_limit;
}

void OXTGraphic::SetMiterLimit(OXTExecContext& ctxt, double limit)
{
	real8 t_new_limit;
	t_new_limit = OXTU_fmax(1, limit);
	if (m_stroke_miter_limit != t_new_limit)
	{
		OXTRectangle t_oldrect = rect;
		m_stroke_miter_limit = (real4)t_new_limit;
		compute_minrect();
		Redraw(t_oldrect);
	}
}

void OXTGraphic::GetLineSize(OXTExecContext& ctxt, integer_t& r_size)
{
	r_size = linesize;
}

void OXTGraphic::SetLineSize(OXTExecContext& ctxt, integer_t size)
{
	OXTRectangle t_oldrect = rect;
	linesize = size;
	compute_minrect();
	delpoints();
	Redraw(t_oldrect);
}

void OXTGraphic::GetPolySides(OXTExecContext& ctxt, integer_t& r_sides)
{
	r_sides = nsides;
}

void OXTGraphic::SetPolySides(OXTExecContext& ctxt, integer_t p_sides)
{
	nsides = OXTU_max(p_sides, 3);
	delpoints();
	Redraw();
}

void OXTGraphic::GetAngle(OXTExecContext& ctxt, integer_t& r_angle)
{
	if (getstyleint(flags) == F_OVAL)
		r_angle = startangle;
	else
		r_angle = angle;
}

void OXTGraphic::SetAngle(OXTExecContext& ctxt, integer_t p_angle)
{
	while (p_angle < 0)
		p_angle += 360;
	p_angle %= 360;
	if (getstyleint(flags) == F_OVAL)
		startangle = p_angle;
	else
		angle = p_angle;
	delpoints();
	Redraw();
}

void OXTGraphic::GetStartAngle(OXTExecContext& ctxt, integer_t& r_angle)
{
	r_angle = startangle;
}

void OXTGraphic::SetStartAngle(OXTExecContext& ctxt, integer_t p_angle)
{
	while (p_angle < 0)
		p_angle += 360;
	startangle = p_angle % 360;
	Redraw();
}

void OXTGraphic::GetArcAngle(OXTExecContext& ctxt, integer_t& r_angle)
{
	r_angle = arcangle;
}

void OXTGraphic::SetArcAngle(OXTExecContext& ctxt, integer_t p_angle)
{
	arcangle = OXTU_max(OXTU_min(360, p_angle), 0);
	Redraw();
}

void OXTGraphic::GetRoundRadius(OXTExecContext& ctxt, integer_t& r_radius)
{
	r_radius = roundradius;
}

void OXTGraphic::SetRoundRadius(OXTExecContext& ctxt, integer_t p_radius)
{
	roundradius = p_radius;
	delpoints();
	Redraw();
}

void OXTGraphic::GetArrowSize(OXTExecContext& ctxt, integer_t& r_size)
{
	r_size = arrowsize;
}

void OXTGraphic::SetArrowSize(OXTExecContext& ctxt, integer_t p_size)
{
	OXTRectangle t_oldrect = rect;
	arrowsize = p_size;
	compute_minrect();
	Redraw(t_oldrect);
}

void OXTGraphic::GetStartArrow(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_START_ARROW);
}

void OXTGraphic::SetStartArrow(OXTExecContext& ctxt, bool setting)
{
	bool t_dirty;
	t_dirty = changeflag(setting, F_START_ARROW);

	OXTRectangle t_oldrect = rect;
	compute_minrect();
	if (t_dirty)
		Redraw(t_oldrect);
}

void OXTGraphic::GetEndArrow(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_END_ARROW);	
}

void OXTGraphic::SetEndArrow(OXTExecContext& ctxt, bool setting)
{
	bool t_dirty;
	t_dirty = changeflag(setting, F_END_ARROW);

	OXTRectangle t_oldrect = rect;
	compute_minrect();
	if (t_dirty)
		Redraw(t_oldrect);
}

void OXTGraphic::GetMarkerLineSize(OXTExecContext& ctxt, integer_t& r_size)
{
	r_size = markerlsize;
}

void OXTGraphic::SetMarkerLineSize(OXTExecContext& ctxt, integer_t size)
{
	OXTRectangle t_oldrect = rect;
	markerlsize = size;
	compute_minrect();
	Redraw(t_oldrect);
}

void OXTGraphic::GetMarkerDrawn(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_MARKER_DRAWN);
}

void OXTGraphic::SetMarkerDrawn(OXTExecContext& ctxt, bool setting)
{
	bool t_dirty;
	t_dirty = changeflag(setting, F_MARKER_DRAWN);

	OXTRectangle t_oldrect = rect;
	compute_minrect();
	if (t_dirty)
		Redraw(t_oldrect);
}

void OXTGraphic::GetMarkerOpaque(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_MARKER_OPAQUE);
}

void OXTGraphic::SetMarkerOpaque(OXTExecContext& ctxt, bool setting)
{
    if (!getflag(F_MARKER_OPAQUE) && setting)
    {
        bool t_succ = closepolygon(markerpoints, nmarkerpoints);
        if (!t_succ)
        {
            ctxt . LegacyThrow(EE_GRAPHIC_TOOMANYPOINTS);
            return;
        }
    }
	if (changeflag(setting, F_MARKER_OPAQUE))
	{
		Redraw();
	}
}

void OXTGraphic::GetRoundEnds(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_CAPROUND);
}

void OXTGraphic::SetRoundEnds(OXTExecContext& ctxt, bool setting)
{
	if (changeflag(setting, F_CAPROUND))
		Redraw();
}

void OXTGraphic::GetDontResize(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_DONT_RESIZE);
}

void OXTGraphic::SetDontResize(OXTExecContext& ctxt, bool setting)
{
	if (changeflag(setting, F_DONT_RESIZE))
		Redraw();
}

void OXTGraphic::GetStyle(OXTExecContext& ctxt, intenum_t& r_style)
{
	uint4 style;
	style = getstyleint(flags);

	if (style == F_G_RECTANGLE && linesize == 0 && flags & F_G_SHOW_NAME)
		r_style = kOXTGraphicStyleText;
	else
		r_style = (intenum_t)style;
}

void OXTGraphic::SetStyle(OXTExecContext& ctxt, intenum_t p_style)
{
	flags &= ~F_STYLE;
	OXTRectangle t_oldrect = rect;

	if (p_style == kOXTGraphicStyleText)
	{
		flags |= F_G_RECTANGLE | F_G_SHOW_NAME;
		linesize = 0;
	}
	else if (p_style == kOXTGraphicStyleArc)
	{
		flags |= F_OVAL;
		arcangle = 90;
	}
	else
	{
		flags |= (uint4)p_style;
		switch (p_style)
		{
		case kOXTGraphicStylePolygon:
		case kOXTGraphicStyleCurve:
		case kOXTGraphicStyleLine:
			compute_minrect();
			break;
		default: 
			break;
		}
	}
	delpoints();
	Redraw(t_oldrect);
}

void OXTGraphic::GetShowName(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_G_SHOW_NAME);
}

void OXTGraphic::SetShowName(OXTExecContext& ctxt, bool setting)
{
	if (changeflag(setting, F_G_SHOW_NAME))
		Redraw();
}

void OXTGraphic::GetLabel(OXTExecContext& ctxt, OXTStringRef& r_label)
{
	r_label = OXTValueRetain(label);
}

void OXTGraphic::SetLabel(OXTExecContext& ctxt, OXTStringRef p_label)
{
	if (OXTStringIsEqualTo(p_label, label, kOXTStringOptionCompareExact))
		return;
	
	OXTValueAssign(label, p_label);
	Redraw();
}

void OXTGraphic::GetEffectiveLabel(OXTExecContext& ctxt, OXTStringRef& r_label)
{
	r_label = OXTValueRetain(getlabeltext());
}

void OXTGraphic::GetUnicodeLabel(OXTExecContext& ctxt, OXTDataRef& r_label)
{
	OXTStringRef t_label = nil;
	GetLabel(ctxt, t_label);
	if (OXTStringEncodeAndRelease(t_label, kOXTStringEncodingUTF16, false, r_label))
		return;
	OXTValueRelease(t_label);
	
	ctxt.Throw();
}

void OXTGraphic::SetUnicodeLabel(OXTExecContext& ctxt, OXTDataRef p_label)
{
	OXTAutoStringRef t_new_label;
	if (OXTStringDecode(p_label, kOXTStringEncodingUTF16, false, &t_new_label))
	{
		SetLabel(ctxt, *t_new_label);
		return;
	}
	
	ctxt.Throw();
}

void OXTGraphic::GetEffectiveUnicodeLabel(OXTExecContext& ctxt, OXTDataRef& r_label)
{
	OXTStringRef t_label = nil;
	GetEffectiveLabel(ctxt, t_label);
	if (OXTStringEncodeAndRelease(t_label, kOXTStringEncodingUTF16, false, r_label))
		return;
	OXTValueRelease(t_label);
	
	ctxt.Throw();
}

void OXTGraphic::GetFilled(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_OPAQUE);
}

void OXTGraphic::SetFilled(OXTExecContext& ctxt, bool setting)
{
    if (!getflag(F_OPAQUE) && setting)
    {
        bool t_succ = closepolygon(realpoints, nrealpoints);
        if (!t_succ)
        {
            ctxt . LegacyThrow(EE_GRAPHIC_TOOMANYPOINTS);
            return;
        }
    }
	if (changeflag(setting, F_OPAQUE))
	{
		sync_mfocus(false, false);
		Redraw();
	}
}

void OXTGraphic::DoGetGradientFill(OXTExecContext& ctxt, OXTGradientFill*& p_fill, OXTNameRef p_prop, OXTExecValue& r_value)
{
    if ((p_prop == nil || OXTNameIsEmpty(p_prop)) && OXTGradientFillGetProperties(ctxt, p_fill, r_value))
        return;
    
    if (OXTGradientFillGetElement(ctxt, p_fill, p_prop, r_value))
        return;
    
    ctxt . Throw();
}

void OXTGraphic::DoSetGradientFill(OXTExecContext& ctxt, OXTGradientFill*& p_fill, Draw_index p_di, OXTNameRef p_prop, OXTExecValue p_value)
{
    bool t_dirty = false;
    bool t_success = true;
    
    if (p_prop == nil || OXTNameIsEmpty(p_prop))
        t_success = OXTGradientFillSetProperties(ctxt, p_fill, rect, p_value, t_dirty);
    else
        t_success = OXTGradientFillSetElement(ctxt, p_fill, p_prop, rect, p_value, t_dirty);
    
    if (t_success)
    {
        if (p_fill != nil)
		{
			OXTInterfaceNamedColor t_empty_color;
            t_empty_color . name = OXTValueRetain(kOXTEmptyString);
            SetColor(ctxt, p_di, t_empty_color);
            SetPattern(ctxt, p_di, nil);
		}
        if (t_dirty && opened)
        {
            // MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
            layer_redrawall();
        }
        return;
    }
    
    ctxt . Throw();
}

void OXTGraphic::GetGradientFillProperty(OXTExecContext& ctxt, OXTNameRef p_prop, OXTExecValue& r_value)
{
    DoGetGradientFill(ctxt, m_fill_gradient, p_prop, r_value);
}

void OXTGraphic::SetGradientFillProperty(OXTExecContext& ctxt, OXTNameRef p_prop, OXTExecValue p_value)
{
    /* If the editMode is the fill gradient we must ensure we update the selection
     * layer. */
    bool t_is_editing =
            opened && m_edit_tool != nullptr && m_edit_tool->type() == kOXTEditModeFillGradient;
    
    if (t_is_editing)
    {
        getcard()->dirtyselection(m_edit_tool->drawrect());
    }
    
    DoSetGradientFill(ctxt, m_fill_gradient, DI_BACK, p_prop, p_value);
    
    if (t_is_editing)
    {
        getcard()->dirtyselection(m_edit_tool->drawrect());
    }
}

void OXTGraphic::GetGradientStrokeProperty(OXTExecContext& ctxt, OXTNameRef p_prop, OXTExecValue& r_value)
{
    DoGetGradientFill(ctxt, m_stroke_gradient, p_prop, r_value);
}

void OXTGraphic::SetGradientStrokeProperty(OXTExecContext& ctxt, OXTNameRef p_prop, OXTExecValue p_value)
{
    /* If the editMode is the fill gradient we must ensure we update the selection
     * layer. */
    bool t_is_editing =
            opened && m_edit_tool != nullptr && m_edit_tool->type() == kOXTEditModeStrokeGradient;
    
    if (t_is_editing)
    {
        getcard()->dirtyselection(m_edit_tool->drawrect());
    }
    
    DoSetGradientFill(ctxt, m_stroke_gradient, DI_FORE, p_prop, p_value);
    
    if (t_is_editing)
    {
        getcard()->dirtyselection(m_edit_tool->drawrect());
    }
}

void OXTGraphic::DoCopyPoints(OXTExecContext& ctxt, uindex_t p_count, OXTPoint* p_points, uindex_t& r_count, OXTPoint*& r_points)
{
    if (p_count > 65535)
    {
        ctxt . LegacyThrow(EE_GRAPHIC_TOOMANYPOINTS);
        return;
    }
    
    OXTAutoArray<OXTPoint> t_points;
    
    if (!t_points . New(p_count))
    {
        ctxt . Throw();
        return;
    }
    for (uindex_t i = 0; i < p_count; i++)
        t_points[i] = p_points[i];
    
    t_points . Take(r_points, r_count);
}

void OXTGraphic::GetMarkerPoints(OXTExecContext& ctxt, uindex_t& r_count, OXTPoint*& r_points)
{
    DoCopyPoints(ctxt, nmarkerpoints, markerpoints, r_count, r_points);
}

void OXTGraphic::SetMarkerPoints(OXTExecContext& ctxt, uindex_t p_count, OXTPoint* p_points)
{
    if (p_count > 65535)
    {
        ctxt.LegacyThrow(EE_GRAPHIC_TOOMANYPOINTS);
        return;
    }
    
    // OXT-Beyond: a graphic's points and dashes are C heap memory (OXTAutoArray
    //   makes them here, OXTMemoryNewArray in the copy and the load), so they
    //   are freed with OXTMemoryDeleteArray, not delete or delete[].
    if (p_count == 0)
    {
        flags &= ~F_MARKER_DRAWN;
        OXTMemoryDeleteArray(markerpoints);
		markerpoints = NULL;
        nmarkerpoints = 0;
    }
    else
    {
        OXTPoint *t_closed_points;
        uindex_t t_r_count;
        uint2 t_newcount;
        DoCopyPoints(ctxt, p_count, p_points, t_r_count, t_closed_points);
        t_newcount = uint2(t_r_count);
        if (flags & F_MARKER_OPAQUE)
        {
            if (!closepolygon(t_closed_points, t_newcount))
            {
                OXTMemoryDeleteArray(t_closed_points);
                ctxt.LegacyThrow(EE_GRAPHIC_TOOMANYPOINTS);
                return;
            }
        }
        OXTMemoryDeleteArray(markerpoints);
        markerpoints = t_closed_points;
        nmarkerpoints = t_newcount;
        flags |= F_MARKER_DRAWN;
    }
    
    // SN-2014-06-02 [[ Bug 12576 ]] drawing_bug_when_rotating_graphic
    // Ensure that the functions which might change the size of the graphic redraw the former rectangle
    OXTRectangle t_oldrect = rect;
    compute_minrect();
    Redraw(t_oldrect);
}

void OXTGraphic::GetDashes(OXTExecContext& ctxt, uindex_t& r_count, uinteger_t*& r_dashes)
{
    OXTAutoArray<uinteger_t> t_dashes;
    
    for (uindex_t i = 0; i < ndashes; i++)
        if (!t_dashes . Push(dashes[i]))
        {
            ctxt . Throw();
            return;
        }
    
    t_dashes . Take(r_dashes, r_count);
}

void OXTGraphic::SetDashes(OXTExecContext& ctxt, uindex_t p_count, uinteger_t* p_dashes)
{
    OXTAutoArray<uint1> t_dashes;
    
    uint1 *newdashes = nil;
    uint2 newndashes = 0;
    uint4 t_dash_length = 0;
    uindex_t t_new_count;
    
    for (uindex_t i = 0; i < p_count; i++)
    {
        if (p_dashes[i] >= 256)
        {
            ctxt . LegacyThrow(EE_GRAPHIC_NAN);
            return;
        }
        if (!t_dashes . Push((uint1)p_dashes[i]))
        {
            ctxt . Throw();
            return;
        }
        t_dash_length += p_dashes[i];
    }
    
    t_dashes . Take(newdashes, t_new_count);
    newndashes = t_new_count;
    
    // OXT-Beyond: C heap memory, as SetMarkerPoints says.
    if (newndashes > 0 && t_dash_length == 0)
    {
        OXTMemoryDeleteArray(newdashes);
        newdashes = nil;
        newndashes = 0;
    }
    OXTMemoryDeleteArray(dashes);
    dashes = newdashes;
    ndashes = newndashes;
    if (newndashes == 0)
        flags &= ~F_DASHES;
    else
        flags |= F_DASHES;
    
    Redraw();
}

// MDW-2014-06-21: [[ oval_points ]] refactoring
static bool effective_points_only(int graphic_type)
{
	bool effective_only = False;
	
	switch (graphic_type)
	{
		case F_ROUNDRECT:
		case F_G_RECTANGLE:
		case F_REGULAR:
		case F_OVAL:
			effective_only = True;
	}
	return (effective_only);
}


void OXTGraphic::GetPoints(OXTExecContext& ctxt, uindex_t& r_count, OXTPoint*& r_points)
{
    // SN-2014-06-25: [[ MERGE-6.7 ]] P_POINTS getter updated
    // MDW-2014-06-18: [[ rect_points ]] allow effective points as read-only
    uint4 t_graphic_type;
    
    t_graphic_type = getstyleint(flags);
    
    if (effective_points_only(t_graphic_type))
    {
        r_count = 0;
        r_points = nil;
        return;
    }
    
    DoCopyPoints(ctxt, nrealpoints, realpoints, r_count, r_points);
}

void OXTGraphic::SetPoints(OXTExecContext& ctxt, uindex_t p_count, OXTPoint* p_points)
{
    SetPointsCommon(ctxt, p_count, p_points, false);
}

void OXTGraphic::GetRelativePoints(OXTExecContext& ctxt, uindex_t& r_count, OXTPoint*& r_points)
{
    // SN-2014-06-25: [[ MERGE-6.7 ]]
    // MDW-2014-06-18: [[ rect_points ]] allow effective relativepoints as read-only
    uint4 t_graphic_type;
    
    t_graphic_type = getstyleint(flags);
    
    if (effective_points_only(t_graphic_type))
    {
        r_count = 0;
        r_points = nil;
        return;
    }
    
    OXTRectangle trect = reduce_minrect(rect);
    OXTU_offset_points(realpoints, nrealpoints, -trect.x, -trect.y);
    
    DoCopyPoints(ctxt, nrealpoints, realpoints, r_count, r_points);
    
    OXTU_offset_points(realpoints, nrealpoints, trect.x, trect.y);
}

void OXTGraphic::SetRelativePoints(OXTExecContext& ctxt, uindex_t p_count, OXTPoint* p_points)
{
    if (p_count > 65535)
    {
        ctxt . LegacyThrow(EE_GRAPHIC_TOOMANYPOINTS);
        return;
    }
        
    
    // OXT-Beyond: C heap memory, as SetMarkerPoints says.
    if (oldpoints != nil)
    {
        OXTMemoryDeleteArray(oldpoints);
        oldpoints = nil;
    }
    
    OXTRectangle trect = reduce_minrect(rect);
    
    OXTPoint *t_closed_points;
    uindex_t t_r_count;
    uint2 t_newcount;
    DoCopyPoints(ctxt, p_count, p_points, t_r_count, t_closed_points);
    t_newcount = uint2(t_r_count);
    OXTU_offset_points(t_closed_points, t_newcount, trect.x, trect.y);
    if (flags & F_OPAQUE)
    {
        if (!closepolygon(t_closed_points, t_newcount))
        {
            OXTMemoryDeleteArray(t_closed_points);
            ctxt . LegacyThrow(EE_GRAPHIC_TOOMANYPOINTS);
            return;
        }
    }
    OXTMemoryDeleteArray(realpoints);
    realpoints = t_closed_points;
    nrealpoints = t_newcount;
    
    // SN-2014-06-02 [[ Bug 12576 ]] drawing_bug_when_rotating_graphic
    // Ensure that the functions which might change the size of the graphic redraw the former rectangle
    OXTRectangle t_oldrect = rect;
    compute_minrect();
    Redraw(t_oldrect);
}

void OXTGraphic::SetPointsCommon(OXTExecContext& ctxt, uindex_t p_count, OXTPoint* p_points, bool p_is_relative)
{
    if (p_count > 65535)
    {
        ctxt . LegacyThrow(EE_GRAPHIC_TOOMANYPOINTS);
        return;
    }
    
    // OXT-Beyond: C heap memory, as SetMarkerPoints says.
    if (oldpoints != nil)
    {
        OXTMemoryDeleteArray(oldpoints);
        oldpoints = nil;
    }
    
    OXTPoint *t_closed_points;
    uindex_t t_r_count;
    uint2 t_newcount;
    DoCopyPoints(ctxt, p_count, p_points, t_r_count, t_closed_points);
    t_newcount = uint2(t_r_count);
    
    if (p_is_relative)
    {
        OXTRectangle trect = reduce_minrect(rect);
        OXTU_offset_points(t_closed_points, t_newcount, trect.x, trect.y);
    }
    
    if (flags & F_OPAQUE)
    {
        if (!closepolygon(t_closed_points, t_newcount))
        {
            OXTMemoryDeleteArray(t_closed_points);
            ctxt . LegacyThrow(EE_GRAPHIC_TOOMANYPOINTS);
            return;
        }
    }
    
    /* If we are editing the points, then we must update the edit tool's
     * part of the selection layer. */
    bool t_is_editing =
            m_edit_tool != nullptr && m_edit_tool->type() == kOXTEditModePolygon;
    
    if (t_is_editing)
    {
        getcard()->dirtyselection(m_edit_tool->drawrect());
    }
    
    OXTMemoryDeleteArray(realpoints);
    realpoints = t_closed_points;
    nrealpoints = t_newcount;
    
    if (t_is_editing)
    {
        getcard()->dirtyselection(m_edit_tool->drawrect());
    }
    
    // SN-2014-06-02 [[ Bug 12576 ]] drawing_bug_when_rotating_graphic
    // The rectangle might change, we need to redraw what was the previous size.
    OXTRectangle t_oldrect = rect;
    compute_minrect();
    Redraw(t_oldrect);
}

// SN-2014-06-25: [[ MERGE-6.7 ]] Effective points getter udpated
// MDW-2014-06-18: [[ rect_points ]] allow effective points as read-only
void OXTGraphic::GetEffectivePoints(OXTExecContext &ctxt, uindex_t &r_count, OXTPoint *&r_points)
{
    bool t_success = true;
    switch (getstyleint(flags))
    {
        case F_ROUNDRECT:
        {
            t_success = get_points_for_roundrect(r_points, r_count);
            break;
        }
        case F_G_RECTANGLE:
        {
            t_success = get_points_for_rect(r_points, r_count);
            break;
        }
        case F_REGULAR:
        {
			t_success = get_points_for_regular_polygon(r_points, r_count);
            break;
        }
        // MDW-2014-06-21: [[ oval_points ]] allow effective points for ovals
        case F_OVAL:
        {
            t_success = get_points_for_oval(r_points, r_count);
            break;
        }
        default:
            DoCopyPoints(ctxt, nrealpoints, realpoints, r_count, r_points);
    }
    if (!t_success)
        ctxt . Throw();
}


// SN-2014-06-25: [[ MERGE-6.7 ]] Effective relative point getter updated
// MDW-2014-06-18: [[ rect_points ]] allow effective points as read-only
void OXTGraphic::GetEffectiveRelativePoints(OXTExecContext &ctxt, uindex_t &r_count, OXTPoint *&r_points)
{
    bool t_success = true;
    OXTRectangle trect;
    trect = reduce_minrect(rect);
    
    switch (getstyleint(flags))
    {
        case F_ROUNDRECT:
        {
            t_success = get_points_for_roundrect(r_points, r_count);
            break;
        }
        case F_G_RECTANGLE:
        {
            t_success = get_points_for_rect(r_points, r_count);
            break;
        }
        case F_REGULAR:
        {
			t_success = get_points_for_regular_polygon(r_points, r_count);
            break;
        }
        // MDW-2014-06-21: [[ oval_points ]] allow effective points for ovals
        case F_OVAL:
        {
            t_success = get_points_for_oval(r_points, r_count);
            break;
        }
        default:
        {
            DoCopyPoints(ctxt, nrealpoints, realpoints, r_count, r_points);
        }
    }
    if (!t_success)
        ctxt . Throw();
    if (!ctxt . HasError())
        OXTU_offset_points(r_points, r_count, -trect.x, -trect.y);
}

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: a graphic that is given a color or a pattern has no gradient any
// more, so its handles are not drawn any more either (editMode)
void OXTGraphic::deletegradient(OXTEditMode p_mode)
{
    OXTGradientFill *&t_gradient = p_mode == kOXTEditModeStrokeGradient ? m_stroke_gradient : m_fill_gradient;
    if (t_gradient == nil)
        return;
    if (opened && m_edit_tool != nullptr && m_edit_tool->type() == p_mode)
        getcard()->dirtyselection(m_edit_tool->drawrect());
    OXTGradientFillFree(t_gradient);
    t_gradient = nil;
}

void OXTGraphic::SetForeColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& color)
{
    // PM-2015-21-01: When the graphic has a strokegradient, make sure we can set a fore color of the form "rrr,ggg,bbb" (where color.name == nil)
    deletegradient(kOXTEditModeStrokeGradient);
    OXTObject::SetForeColor(ctxt, color);
}

void OXTGraphic::SetBackColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& color)
{
    // PM-2015-21-01: [[ Bug 14399 ]] Remove fillgradient when setting the bg color of a graphic
    // Also make sure we can set a bg color of the form "rrr,ggg,bbb" (where color.name == nil)
    deletegradient(kOXTEditModeFillGradient);
    OXTObject::SetBackColor(ctxt, color);
}

void OXTGraphic::SetForePattern(OXTExecContext& ctxt, uinteger_t* pattern)
{
    deletegradient(kOXTEditModeStrokeGradient);
    OXTObject::SetForePattern(ctxt, pattern);
}

void OXTGraphic::SetBackPattern(OXTExecContext& ctxt, uinteger_t* pattern)
{
    // PM-2015-21-01: [[ Bug 14399 ]] Remove fillgradient when setting the bg pattern of a graphic
    deletegradient(kOXTEditModeFillGradient);
    OXTObject::SetBackPattern(ctxt, pattern);
}

