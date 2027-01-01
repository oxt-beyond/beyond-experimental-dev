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

#include "globals.h"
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
#include "tilecache.h"
#include "scrolbar.h"
#include "scrollmessages.h"

#include "control-host.h"
#include "bitmapeffect.h"

#include "exec-interface.h"

////////////////////////////////////////////////////////////////////////////////

OXTPropertyInfo OXTControl::kProperties[] =
{
	DEFINE_RW_OBJ_PROPERTY(P_LEFT_MARGIN, Int16, OXTControl, LeftMargin)
	DEFINE_RW_OBJ_PROPERTY(P_RIGHT_MARGIN, Int16, OXTControl, RightMargin)
	DEFINE_RW_OBJ_PROPERTY(P_TOP_MARGIN, Int16, OXTControl, TopMargin)
	DEFINE_RW_OBJ_PROPERTY(P_BOTTOM_MARGIN, Int16, OXTControl, BottomMargin)
    DEFINE_RW_OBJ_CUSTOM_PROPERTY(P_MARGINS, InterfaceMargins, OXTControl, Margins)
	DEFINE_RW_OBJ_PROPERTY(P_TOOL_TIP, String, OXTControl, ToolTip)
	DEFINE_RW_OBJ_PROPERTY(P_UNICODE_TOOL_TIP, BinaryString, OXTControl, UnicodeToolTip)
    DEFINE_RW_OBJ_PROPERTY(P_LAYER_CLIP_RECT, OptionalRectangle, OXTControl, LayerClipRect)
	DEFINE_RW_OBJ_NON_EFFECTIVE_ENUM_PROPERTY(P_LAYER_MODE, InterfaceLayerMode, OXTControl, LayerMode)
	DEFINE_RO_OBJ_EFFECTIVE_ENUM_PROPERTY(P_LAYER_MODE, InterfaceLayerMode, OXTControl, LayerMode)
    
    DEFINE_RW_OBJ_RECORD_PROPERTY(P_BITMAP_EFFECT_DROP_SHADOW, OXTControl, DropShadow)
    DEFINE_RW_OBJ_RECORD_PROPERTY(P_BITMAP_EFFECT_OUTER_GLOW, OXTControl, OuterGlow)
    DEFINE_RW_OBJ_RECORD_PROPERTY(P_BITMAP_EFFECT_INNER_GLOW, OXTControl, InnerGlow)
    DEFINE_RW_OBJ_RECORD_PROPERTY(P_BITMAP_EFFECT_COLOR_OVERLAY, OXTControl, ColorOverlay)
    DEFINE_RW_OBJ_RECORD_PROPERTY(P_BITMAP_EFFECT_INNER_SHADOW, OXTControl, InnerShadow)
};

OXTObjectPropertyTable OXTControl::kPropertyTable =
{
	&OXTObject::kPropertyTable,
	sizeof(kProperties) / sizeof(kProperties[0]),
	&kProperties[0],
	nil,
};

////////////////////////////////////////////////////////////////////////////////

static void OXTInterfaceMarginsParse(OXTExecContext& ctxt, OXTStringRef p_input, OXTInterfaceMargins& r_output)
{
    if (OXTU_stoi2(p_input, r_output . margin))
    {
        r_output . type = kOXTInterfaceMarginsTypeSingle;
        return;
    }

    if (OXTU_stoi2x4(p_input, r_output . margins[0], r_output . margins[1], r_output . margins[2], r_output . margins[3]))
    {
        r_output . type = kOXTInterfaceMarginsTypeQuadruple;
        return;
    }
    
    ctxt . LegacyThrow(EE_OBJECT_MARGINNAN);
}

static void OXTInterfaceMarginsFormat(OXTExecContext& ctxt, const OXTInterfaceMargins& p_input, OXTStringRef& r_output)
{
    bool t_success;
    
    if (p_input . type == kOXTInterfaceMarginsTypeSingle)
        t_success = OXTStringFormat(r_output, "%d", p_input . margin);
    else
        t_success = OXTStringFormat(r_output, "%d,%d,%d,%d", p_input . margins[0], p_input . margins[1], p_input . margins[2], p_input . margins[3]);

    if (t_success)
        return;
    
    ctxt . Throw();
}

static void OXTInterfaceMarginsFree(OXTExecContext& ctxt, OXTInterfaceMargins& p_input)
{
}

static OXTExecCustomTypeInfo _kOXTInterfaceMarginsTypeInfo =
{
	"Interface.Margins",
	sizeof(OXTInterfaceMargins),
	(void *)OXTInterfaceMarginsParse,
	(void *)OXTInterfaceMarginsFormat,
	(void *)OXTInterfaceMarginsFree
};

//////////

static OXTExecEnumTypeElementInfo _kOXTInterfaceLayerModeElementInfo[] =
{
	{ "static", kOXTLayerModeHintStatic, false },
	{ "dynamic", kOXTLayerModeHintDynamic, false },
	{ "scrolling", kOXTLayerModeHintScrolling, false },
	{ "container", kOXTLayerModeHintContainer, false },
};

static OXTExecEnumTypeInfo _kOXTInterfaceLayerModeTypeInfo =
{
	"Interface.LayerMode",
	sizeof(_kOXTInterfaceLayerModeElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
	_kOXTInterfaceLayerModeElementInfo
};

////////////////////////////////////////////////////////////////////////////////

OXTExecCustomTypeInfo *kOXTInterfaceMarginsTypeInfo = &_kOXTInterfaceMarginsTypeInfo;
OXTExecEnumTypeInfo *kOXTInterfaceLayerModeTypeInfo = &_kOXTInterfaceLayerModeTypeInfo;

////////////////////////////////////////////////////////////////////////////////

void OXTControl::Redraw(void)
{
	if (!opened)
		return;
	
	// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
	layer_redrawall();
}

void OXTControl::DoSetHScroll(OXTExecContext& ctxt, int4 tx, integer_t scroll)
{
	if (opened)
	{
		if (hscroll(OXTU_wrapped_difference(scroll, tx), True) == ES_ERROR)
			ctxt . Throw();
		resetscrollbars(True);
	}
}

void OXTControl::DoSetVScroll(OXTExecContext& ctxt, int4 ty, integer_t scroll)
{
	if (opened)
	{
		if (vscroll(OXTU_wrapped_difference(scroll, ty), True) == ES_ERROR)
			ctxt . Throw();
		resetscrollbars(True);
	}	
}

void OXTControl::DoSetHScrollbar(OXTExecContext& ctxt, OXTScrollbar*& hsb, uint2& sbw)
{
	OXTScrollMessagesWait t_wait;

	if (flags & F_HSCROLLBAR)
	{
		hsb = OXTControlGetHost()->CreateScrollbar();
		hsb->setparent(this);
		hsb->setflag(False, F_TRAVERSAL_ON);
		hsb->setflag(flags & F_3D, F_3D);
		hsb->setflag(flags & F_DISABLED, F_DISABLED);
		if (opened)
		{
			// MW-2010-12-10: [[ Out-of-bound Scroll ]] Make sure we reset the scroll to be in
			//   bounds when we display the scrollbar.
			hscroll(0, True);
			
			hsb->open();
			OXTRectangle trect = hsb->getrect();
			sbw = trect . height;
			trect.width = trect . height + 1; // make sure SB is horizontal
			hsb->setrect(trect);
			setsbrects();
		}
		hsb->allowmessages(False);
	}
	else
	{
		discardscrollbar(hsb);
		if (opened)
			setsbrects();
	}

	// MW-2011-09-21: [[ Layers ]] Changing the property affects the
	//   object's adorned status.
	m_layer_attr_changed = true;
}
void OXTControl::DoSetVScrollbar(OXTExecContext& ctxt, OXTScrollbar*& vsb, uint2& sbw)
{
	OXTScrollMessagesWait t_wait;

	if (flags & F_VSCROLLBAR)
	{
		vsb = OXTControlGetHost()->CreateScrollbar();
		vsb->setparent(this);
		vsb->setflag(False, F_TRAVERSAL_ON);
		vsb->setflag(flags & F_3D, F_3D);
		vsb->setflag(flags & F_DISABLED, F_DISABLED);
		if (opened)
		{
			// MW-2010-12-10: [[ Out-of-bound Scroll ]] Make sure we reset the scroll to be in
			//   bounds when we display the scrollbar.
			vscroll(0, True);
			
			vsb->open();
			sbw = vsb->getrect().width;
			setsbrects();
		}
		vsb->allowmessages(False);
	}
	else
	{
		discardscrollbar(vsb);
		if (opened)
			setsbrects();
	}

	// MW-2011-09-21: [[ Layers ]] Changing the property affects the
	//   object's adorned status.
	m_layer_attr_changed = true;
}

void OXTControl::DoSetScrollbarWidth(OXTExecContext& ctxt, uint2& sbw, uinteger_t p_width)
{
	OXTScrollMessagesWait t_wait;

	sbw = p_width;
	setsbrects();
}

////////////////////////////////////////////////////////////////////////////////

void OXTControl::GetLeftMargin(OXTExecContext& ctxt, integer_t& r_margin)
{
	r_margin = leftmargin;
}

void OXTControl::SetLeftMargin(OXTExecContext& ctxt, integer_t p_margin)
{
	leftmargin = p_margin;
	Redraw();
}

void OXTControl::GetRightMargin(OXTExecContext& ctxt, integer_t& r_margin)
{
	r_margin = rightmargin;
}

void OXTControl::SetRightMargin(OXTExecContext& ctxt, integer_t p_margin)
{
	rightmargin = p_margin;
	Redraw();
}

void OXTControl::GetTopMargin(OXTExecContext& ctxt, integer_t& r_margin)
{
	r_margin = topmargin;
}

void OXTControl::SetTopMargin(OXTExecContext& ctxt, integer_t p_margin)
{
	topmargin = p_margin;
	Redraw();
}

void OXTControl::GetBottomMargin(OXTExecContext& ctxt, integer_t& r_margin)
{
	r_margin = bottommargin;
}

void OXTControl::SetBottomMargin(OXTExecContext& ctxt, integer_t p_margin)
{
	bottommargin = p_margin;
	Redraw();
}

void OXTControl::SetToolTip(OXTExecContext& ctxt, OXTStringRef p_tooltip)
{
	if (OXTStringIsEqualTo(tooltip, p_tooltip, kOXTStringOptionCompareExact))
		return;
	
	OXTValueAssign(tooltip, p_tooltip);
	
	if (focused.IsBoundTo(this))
		OXTControlGetHost()->SetToolTip(tooltip);
}

void OXTControl::GetToolTip(OXTExecContext& ctxt, OXTStringRef& r_tooltip)
{
	r_tooltip = OXTValueRetain(tooltip);
}

void OXTControl::GetUnicodeToolTip(OXTExecContext& ctxt, OXTDataRef& r_tooltip)
{
	// Convert the tooltip string into UTF-16 data
	OXTDataRef t_tooltip = nil;
	if (OXTStringEncode(tooltip, kOXTStringEncodingUTF16, false, t_tooltip))
	{
		r_tooltip = t_tooltip;
		return;
	}
	
	ctxt.Throw();
}

void OXTControl::SetUnicodeToolTip(OXTExecContext& ctxt, OXTDataRef p_tooltip)
{
	// Convert the supplied UTF-16 data into a string
	OXTStringRef t_tooltip = nil;
	if (OXTStringDecode(p_tooltip, kOXTStringEncodingUTF16, false, t_tooltip))
	{
		OXTValueAssign(tooltip, t_tooltip);
		return;
	}
	
	ctxt.Throw();
}

void OXTControl::GetLayerMode(OXTExecContext& ctxt, intenum_t& r_mode)
{
	r_mode = (intenum_t)m_layer_mode_hint;
}

void OXTControl::SetLayerMode(OXTExecContext& ctxt, intenum_t p_mode)
{
	// MW-2011-08-25: [[ TileCache ]] Handle layerMode property store.
	// MW-2011-09-21: [[ Layers ]] Updated to use new layermode hint system.

	OXTLayerModeHint t_mode = (OXTLayerModeHint)p_mode;

	// If the layer mode hint has changed, update and mark the attrs
	// for recompute. If the hint hasn't changed, then there's no need
	// to redraw.
	if (t_mode != m_layer_mode_hint)
	{
		m_layer_attr_changed = true;
		m_layer_mode_hint = t_mode;
		Redraw();
	}
}

void OXTControl::GetEffectiveLayerMode(OXTExecContext& ctxt, intenum_t& r_mode)
{
	r_mode = (intenum_t)layer_geteffectivemode();
}

void OXTControl::GetLayerClipRect(OXTExecContext& ctxt, OXTRectangle*& r_layer_clip_rect)
{
    if (m_layer_has_clip_rect)
    {
        *r_layer_clip_rect = m_layer_clip_rect;
    }
    else
    {
        r_layer_clip_rect = nullptr;
    }
}

void OXTControl::SetLayerClipRect(OXTExecContext& ctxt, OXTRectangle* p_layer_clip_rect)
{
    bool t_old_has_layer_clip_rect = m_layer_has_clip_rect;
    OXTRectangle t_old_layer_clip_rect = m_layer_clip_rect;
    
    bool t_redraw = false;
    if (p_layer_clip_rect != nullptr)
    {
        m_layer_clip_rect = *p_layer_clip_rect;
        m_layer_has_clip_rect = true;
        
        if (!t_old_has_layer_clip_rect ||
                !OXTU_equal_rect(m_layer_clip_rect, t_old_layer_clip_rect))
        {
            t_redraw = true;
        }
    }
    else
    {
        m_layer_has_clip_rect = false;
        if (t_old_has_layer_clip_rect)
        {
            t_redraw = true;
        }
    }
    
    if (t_redraw)
    {
        Redraw();
    }
}

void OXTControl::SetMargins(OXTExecContext& ctxt, const OXTInterfaceMargins& p_margins)
{
    if (p_margins . type == kOXTInterfaceMarginsTypeSingle)
        leftmargin = rightmargin = topmargin = bottommargin = p_margins . margin;
    else
    {
        leftmargin = p_margins . margins[0];
        topmargin = p_margins . margins[1];
        rightmargin = p_margins . margins[2];
        bottommargin = p_margins . margins[3];
    }
    Redraw();
}

void OXTControl::GetMargins(OXTExecContext& ctxt, OXTInterfaceMargins& r_margins)
{
    if (leftmargin == rightmargin && leftmargin == topmargin && leftmargin == bottommargin)
    {
        r_margins . type = kOXTInterfaceMarginsTypeSingle;
        r_margins . margin = leftmargin;
    }
    else
    {
        r_margins . type = kOXTInterfaceMarginsTypeQuadruple;
        r_margins . margins[0] = leftmargin;
        r_margins . margins[1] = topmargin;
        r_margins . margins[2] = rightmargin;
        r_margins . margins[3] = bottommargin;
    }
}

void OXTControl::SetInk(OXTExecContext& ctxt, intenum_t ink)
{
    OXTObject::SetInk(ctxt, ink);
    m_layer_attr_changed = true;
}

void OXTControl::SetShowBorder(OXTExecContext& ctxt, bool setting)
{
    OXTObject::SetShowBorder(ctxt, setting);
    m_layer_attr_changed = true;
}

void OXTControl::SetShowFocusBorder(OXTExecContext& ctxt, bool setting)
{
    OXTObject::SetShowFocusBorder(ctxt, setting);
    m_layer_attr_changed = true;
}

void OXTControl::SetOpaque(OXTExecContext& ctxt, bool setting)
{
    OXTObject::SetOpaque(ctxt, setting);
    m_layer_attr_changed = true;
}

void OXTControl::SetShadow(OXTExecContext& ctxt, const OXTInterfaceShadow& p_shadow)
{
    OXTObject::SetShadow(ctxt, p_shadow);
    m_layer_attr_changed = true;
}

////////////////////////////////////////////////////////////////////////////////

void OXTControl::EffectRedraw(OXTRectangle p_old_rect)
{
    // MW-2011-09-21: [[ Layers ]] Mark the attrs as needing redrawn.
    m_layer_attr_changed = true;
            
    // MW-2011-08-17: [[ Layers ]] Make sure any redraw needed due to effects
    //   changing occur.
    layer_effectschanged(p_old_rect);
}

void OXTControl::GetDropShadowProperty(OXTExecContext& ctxt, OXTNameRef index, OXTExecValue& r_value)
{
    if (OXTBitmapEffectsGetProperty(ctxt, m_bitmap_effects, index, P_BITMAP_EFFECT_DROP_SHADOW, r_value))
       return;
    
    ctxt . Throw();
}

void OXTControl::SetDropShadowProperty(OXTExecContext& ctxt, OXTNameRef index, OXTExecValue p_value)
{
    bool t_dirty = false;
    OXTRectangle t_old_effective_rect = geteffectiverect();
    
    if (OXTBitmapEffectsSetProperty(ctxt, m_bitmap_effects, index, P_BITMAP_EFFECT_DROP_SHADOW, p_value, t_dirty))
    {
        if (t_dirty)
            EffectRedraw(t_old_effective_rect);
        return;
    }
    
    ctxt . Throw();
}

void OXTControl::GetInnerShadowProperty(OXTExecContext& ctxt, OXTNameRef index, OXTExecValue& r_value)
{
    if (OXTBitmapEffectsGetProperty(ctxt, m_bitmap_effects, index, P_BITMAP_EFFECT_INNER_SHADOW, r_value))
        return;
    
    ctxt . Throw();
}

void OXTControl::SetInnerShadowProperty(OXTExecContext& ctxt, OXTNameRef index, OXTExecValue p_value)
{
    bool t_dirty = false;
    OXTRectangle t_old_effective_rect = geteffectiverect();
    
    if (OXTBitmapEffectsSetProperty(ctxt, m_bitmap_effects, index, P_BITMAP_EFFECT_INNER_SHADOW, p_value, t_dirty))
    {
        if (t_dirty)
            EffectRedraw(t_old_effective_rect);
        return;
    }
    
    ctxt . Throw();
}

void OXTControl::GetInnerGlowProperty(OXTExecContext& ctxt, OXTNameRef index, OXTExecValue& r_value)
{
    if (OXTBitmapEffectsGetProperty(ctxt, m_bitmap_effects, index, P_BITMAP_EFFECT_INNER_GLOW, r_value))
        return;
    
    ctxt . Throw();
}

void OXTControl::SetInnerGlowProperty(OXTExecContext& ctxt, OXTNameRef index, OXTExecValue p_value)
{
    bool t_dirty = false;
    OXTRectangle t_old_effective_rect = geteffectiverect();
    
    if (OXTBitmapEffectsSetProperty(ctxt, m_bitmap_effects, index, P_BITMAP_EFFECT_INNER_GLOW, p_value, t_dirty))
    {
        if (t_dirty)
            EffectRedraw(t_old_effective_rect);
        return;
    }
    
    ctxt . Throw();
}

void OXTControl::GetOuterGlowProperty(OXTExecContext& ctxt, OXTNameRef index, OXTExecValue& r_value)
{
    if (OXTBitmapEffectsGetProperty(ctxt, m_bitmap_effects, index, P_BITMAP_EFFECT_OUTER_GLOW, r_value))
        return;
    
    ctxt . Throw();
}

void OXTControl::SetOuterGlowProperty(OXTExecContext& ctxt, OXTNameRef index, OXTExecValue p_value)
{
    bool t_dirty = false;
    OXTRectangle t_old_effective_rect = geteffectiverect();
    
    if (OXTBitmapEffectsSetProperty(ctxt, m_bitmap_effects, index, P_BITMAP_EFFECT_OUTER_GLOW, p_value, t_dirty))
    {
        if (t_dirty)
            EffectRedraw(t_old_effective_rect);
        return;
    }
    
    ctxt . Throw();
}

void OXTControl::GetColorOverlayProperty(OXTExecContext& ctxt, OXTNameRef index, OXTExecValue& r_value)
{
    if (OXTBitmapEffectsGetProperty(ctxt, m_bitmap_effects, index, P_BITMAP_EFFECT_COLOR_OVERLAY, r_value))
        return;
    
    ctxt . Throw();
}

void OXTControl::SetColorOverlayProperty(OXTExecContext& ctxt, OXTNameRef index, OXTExecValue p_value)
{
    bool t_dirty = false;
    OXTRectangle t_old_effective_rect = geteffectiverect();
    
    if (OXTBitmapEffectsSetProperty(ctxt, m_bitmap_effects, index, P_BITMAP_EFFECT_COLOR_OVERLAY, p_value, t_dirty))
    {
        if (t_dirty)
            EffectRedraw(t_old_effective_rect);
        return;
    }
    
    ctxt . Throw();
}

