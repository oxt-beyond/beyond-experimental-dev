/* Copyright (C) 2015 LiveCode Ltd.
 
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

#include "scriptpt.h"
#include "widget.h"
#include "widget-ref.h"

#include "exec.h"
#include "exec-extension.h"

#include "exec-interface.h"

////////////////////////////////////////////////////////////////////////////////

MCPropertyInfo MCWidget::kProperties[] =
{
	DEFINE_RO_OBJ_PROPERTY(P_KIND, Name, MCWidget, Kind)
};

MCObjectPropertyTable MCWidget::kPropertyTable =
{
	&MCControl::kPropertyTable,
	sizeof(kProperties) / sizeof(kProperties[0]),
	&kProperties[0],
	nil,
};

////////////////////////////////////////////////////////////////////////////////

static void lookup_name_for_prop(Properties p_which, MCNameRef& r_name)
{
    extern const LT factor_table[];
    extern const uint4 factor_table_size;
    for(uindex_t i = 0; i < factor_table_size; i++)
        if (factor_table[i] . type == TT_PROPERTY && factor_table[i] . which == p_which)
        {
            r_name = MCNAME(factor_table[i] . token);
            return;
        }
	
	extern bool lookup_property_override_name(uint16_t p_property, MCNameRef &r_name);
	if (lookup_property_override_name(p_which, r_name))
		return;

    assert(false);
}

// OXT-Beyond: the graphic effects (dropShadow, innerShadow, outerGlow,
// innerGlow and colorOverlay) are the engine's on a widget, as on every
// other control: MCControl holds them, MCWidget::draw draws them, and a
// stack file keeps them with the object. Before, the engine passed them to
// the widget, and a widget whose module has no property of that name kept
// what was set as a custom property, which nothing drew. So a property of
// that name stays the widget's, or the custom property, when:
//   - the widget's module declares it (the module keeps it, as before), or
//   - the widget already holds a custom property of that name in its
//     current set (an older stack's, or one a script set before: it reads
//     back and is kept as before, and draws nothing, as before).
// From HyperXTalk (Stam Kapetanakis, pull request #604, "Make graphic
// effects work on widgets"), with the second case added for older stacks
static bool is_engine_effect_prop(MCWidget *p_widget, MCWidgetRef p_widget_ref, Properties p_which)
{
    switch(p_which)
    {
        case P_BITMAP_EFFECT_DROP_SHADOW:
        case P_BITMAP_EFFECT_INNER_SHADOW:
        case P_BITMAP_EFFECT_OUTER_GLOW:
        case P_BITMAP_EFFECT_INNER_GLOW:
        case P_BITMAP_EFFECT_COLOR_OVERLAY:
            break;

        default:
            return false;
    }

    MCNewAutoNameRef t_name;
    lookup_name_for_prop(p_which, &t_name);
    if (*t_name == nil)
        return true;

    if (p_widget_ref != nil && MCWidgetHasProperty(p_widget_ref, *t_name))
        return false;

    return !p_widget -> hascustomprop(*t_name);
}

// The properties that every control has of the engine. The widget is told of a change to one
// of them, and has no other part in them. All others are the widget's own, or custom ones
static bool is_engine_prop(Properties p_which, bool p_is_get_operation)
{
	switch (p_which)
	{
		case P_ID:
		case P_SHORT_ID:
		case P_LONG_ID:
		case P_ABBREV_ID:
		case P_NAME:
		case P_SHORT_NAME:
		case P_ABBREV_NAME:
		case P_LONG_NAME:
		case P_ALT_ID:
		case P_LAYER:
		case P_SCRIPT:
		case P_PARENT_SCRIPT:
		case P_NUMBER:
		case P_FORE_PIXEL:
		case P_BACK_PIXEL:
		case P_HILITE_PIXEL:
		case P_BORDER_PIXEL:
		case P_TOP_PIXEL:
		case P_BOTTOM_PIXEL:
		case P_SHADOW_PIXEL:
		case P_FOCUS_PIXEL:
		case P_PEN_COLOR:
		case P_BRUSH_COLOR:
		case P_FORE_COLOR:
		case P_BACK_COLOR:
		case P_HILITE_COLOR:
		case P_BORDER_COLOR:
		case P_TOP_COLOR:
		case P_BOTTOM_COLOR:
		case P_SHADOW_COLOR:
		case P_FOCUS_COLOR:
		case P_COLORS:
		case P_FORE_PATTERN:
		case P_BACK_PATTERN:
		case P_HILITE_PATTERN:
		case P_BORDER_PATTERN:
		case P_TOP_PATTERN:
		case P_BOTTOM_PATTERN:
		case P_SHADOW_PATTERN:
		case P_FOCUS_PATTERN:
		case P_PATTERNS:
		case P_TEXT_FONT:
		case P_TEXT_SIZE:
		case P_TEXT_STYLE:
		case P_LOCK_LOCATION:
		case P_VISIBLE:
		case P_INVISIBLE:
		case P_ENABLED:
		case P_DISABLED:
		case P_SELECTED:
		case P_TRAVERSAL_ON:
		case P_OWNER:
		case P_SHORT_OWNER:
		case P_ABBREV_OWNER:
		case P_LONG_OWNER:
		case P_PROPERTIES:
		case P_CUSTOM_PROPERTIES:
		case P_CUSTOM_PROPERTY_SET:
		case P_CUSTOM_PROPERTY_SETS:
		case P_CUSTOM_KEYS:
		case P_INK:
		case P_CANT_SELECT:
		case P_BLEND_LEVEL:
		case P_LOCATION:
		case P_LEFT:
		case P_TOP:
		case P_RIGHT:
		case P_BOTTOM:
		case P_TOP_LEFT:
		case P_TOP_RIGHT:
		case P_BOTTOM_LEFT:
		case P_BOTTOM_RIGHT:
		case P_WIDTH:
		case P_HEIGHT:
		case P_RECTANGLE:
		case P_TOOL_TIP:
		case P_UNICODE_TOOL_TIP:
		case P_LAYER_MODE:
		case P_LAYER_CLIP_RECT:
		case P_KIND:
		case P_THEME_CONTROL_TYPE:
			return true;

		// (in the development engine only)
		case P_REV_AVAILABLE_HANDLERS:
		case P_REV_AVAILABLE_VARIABLES:
			return p_is_get_operation;

		default:
			return false;
	}
}

bool MCWidget::getprop(MCExecContext& ctxt, uint32_t p_part_id, Properties p_which, MCNameRef p_index, Boolean p_effective, MCExecValue& r_value)
{
    if (is_engine_prop(p_which, true) || is_engine_effect_prop(this, m_widget, p_which))
        return MCControl::getprop(ctxt, p_part_id, p_which, p_index, p_effective, r_value);

    MCNewAutoNameRef t_name_for_prop;
    /* UNCHECKED */ lookup_name_for_prop(p_which, &t_name_for_prop);
    
    // Forward to the custom property handler
    return getcustomprop(ctxt, kMCEmptyName, *t_name_for_prop, nil, r_value);
}

bool MCWidget::setprop(MCExecContext& ctxt, uint32_t p_part_id, Properties p_which, MCNameRef p_index, Boolean p_effective, MCExecValue p_value)
{
    if (is_engine_prop(p_which, false) || is_engine_effect_prop(this, m_widget, p_which))
        return MCControl::setprop(ctxt, p_part_id, p_which, p_index, p_effective, p_value);

    MCNewAutoNameRef t_name_for_prop;
    /* UNCHECKED */ lookup_name_for_prop(p_which, &t_name_for_prop);
    
    // Forward to the custom property handler
    return setcustomprop(ctxt, kMCEmptyName, *t_name_for_prop, nil, p_value);
}

static bool is_custom_prop(MCWidgetRef self, MCNameRef p_set_name, MCNameRef p_prop_name, MCProperListRef p_path, bool p_is_get_operation)
{
    if (self == nil)
        return true;
    
    if (!MCNameIsEmpty(p_set_name))
        return true;
    
    if (p_path == nil)
        return !MCWidgetHasProperty(self, p_prop_name);
    
    return !MCWidgetHasPropertyOfChunk(self, p_prop_name, MCNAME("Element"), p_is_get_operation);
}

bool MCWidget::getcustomprop(MCExecContext& ctxt, MCNameRef p_set_name, MCNameRef p_prop_name, MCProperListRef p_path, MCExecValue& r_value)
{
    // Treat as a normal custom property if not a widget property
    if (is_custom_prop(m_widget, p_set_name, p_prop_name, p_path, true))
        return MCObject::getcustomprop(ctxt, p_set_name, p_prop_name, p_path, r_value);
    
    bool t_success;
    t_success = true;
    
    MCValueRef t_value;
    if (t_success)
    {
        if (p_path != nil)
        {
            t_success = MCWidgetGetPropertyOfChunk(m_widget, p_prop_name, MCNAME("Element"), p_path, t_value);
        }
        else
        {
            t_success = MCWidgetGetProperty(m_widget, p_prop_name, t_value);
        }
    }
    
    if (!t_success)
    {
        CatchError(ctxt);
        return false;
    }
    
    if (!MCExtensionConvertToScriptType(ctxt, t_value))
    {
        MCValueRelease(t_value);
        CatchError(ctxt);
        return false;
    }
    
    r_value.valueref_value = t_value;
    r_value.type = kMCExecValueTypeValueRef;
    
    return true;
}

bool MCWidget::setcustomprop(MCExecContext& ctxt, MCNameRef p_set_name, MCNameRef p_prop_name, MCProperListRef p_path, MCExecValue p_value)
{
    // Treat as a normal custom property if not a widget property
    if (is_custom_prop(m_widget, p_set_name, p_prop_name, p_path, false))
        return MCObject::setcustomprop(ctxt, p_set_name, p_prop_name, p_path, p_value);
    
    MCAutoValueRef t_value;
    MCExecTypeConvertToValueRefAndReleaseAlways(ctxt, p_value.type, &p_value.valueref_value, Out(t_value));
    if (ctxt . HasError())
        return false;
    
    MCTypeInfoRef t_get_type, t_set_type;
    if (p_path != nil)
    {
        if (!MCWidgetQueryPropertyOfChunk(m_widget, p_prop_name, MCNAME("Element"), false, t_set_type))
            return false;
    }
    else
    {
        if (!MCWidgetQueryProperty(m_widget, p_prop_name, t_get_type, t_set_type))
            return false;
    }
    
    if (t_set_type != nil &&
        !MCExtensionConvertFromScriptType(ctxt, t_set_type, InOut(t_value)))
    {
        CatchError(ctxt);
        
        Exec_errors t_error;
        bool t_throw = false;
        
        MCResolvedTypeInfo t_resolved_type;
        if (!MCTypeInfoResolve(t_set_type, t_resolved_type))
            return false;
        
        if ( t_resolved_type . named_type == kMCBooleanTypeInfo)
        {
            t_error = EE_PROPERTY_NAB;
            t_throw = true;
        }
        else if (t_resolved_type . named_type == kMCNumberTypeInfo)
        {
            t_error = EE_PROPERTY_NAN;
            t_throw = true;
        }
        else if (t_resolved_type . named_type == kMCStringTypeInfo)
        {
            t_error = EE_PROPERTY_NAS;
            t_throw = true;
        }
        else if (t_resolved_type . named_type == kMCArrayTypeInfo || t_resolved_type . named_type == kMCProperListTypeInfo)
        {
            t_error = EE_PROPERTY_NOTANARRAY;
            t_throw = true;
        }
        else if (t_resolved_type . named_type == kMCDataTypeInfo)
        {
            t_error = EE_PROPERTY_NOTADATA;
            t_throw = true;
        }
        
        if (t_throw)
            ctxt . LegacyThrow(t_error);
        return false;
    }
    
    if (p_path != nil)
    {
        if (!MCWidgetSetPropertyOfChunk(m_widget, p_prop_name, MCNAME("Element"), p_path, In(t_value)))
        {
            CatchError(ctxt);
            return false;
        }
    }
    else
    {
        if (!MCWidgetSetProperty(m_widget, p_prop_name, In(t_value)))
        {
            CatchError(ctxt);
            return false;
        }
    }
    
    return true;
}

void MCWidget::SetName(MCExecContext& ctxt, MCStringRef p_name)
{
    MCNewAutoNameRef t_old_name = getname();

    MCControl::SetName(ctxt, p_name);
    
    if (!MCNameIsEqualTo(*t_old_name, getname(), kMCStringOptionCompareExact))
    {
        recompute();
    }
}

void MCWidget::SetDisabled(MCExecContext& ctxt, uint32_t p_part_id, bool p_flag)
{
    bool t_is_disabled;
    t_is_disabled = getflag(F_DISABLED);
    
    MCControl::SetDisabled(ctxt, p_part_id, p_flag);
    
    if (t_is_disabled != getflag(F_DISABLED))
        recompute();
}

void MCWidget::GetKind(MCExecContext& ctxt, MCNameRef& r_kind)
{
    r_kind = MCValueRetain(m_kind);
}

void MCWidget::GetState(MCExecContext& ctxt, MCArrayRef& r_state)
{
    MCAutoValueRef t_value;
    if (m_widget == nil)
    {
        // A widget whose kind is not loaded has no implementation to ask for
        // its state: it exports the state it was loaded or imported with.
        // One created by script (create widget as a kind that is not loaded)
        // has none, and asking the missing implementation crashed.
        if (m_rep == nil || !MCValueCopy(m_rep, &t_value))
        {
            r_state = MCValueRetain(kMCEmptyArray);
            return;
        }
    }
    else
    {
        if (!MCWidgetOnSave(m_widget, &t_value) || 
            // A widget might not have an OnSave handler (e.g. colorswatch widget)
            (*t_value == nil))
        {
            r_state = MCValueRetain(kMCEmptyArray);
            return;
        }
    }
    
    if (!MCExtensionConvertToScriptType(ctxt, InOut(t_value)))
    {
        CatchError(ctxt);
        return;
    }
    
    // A saved state need not be an array (a widget saved without one has
    // null, an imported one whatever $state held).
    if (MCValueGetTypeCode(*t_value) != kMCValueTypeCodeArray)
    {
        r_state = MCValueRetain(kMCEmptyArray);
        return;
    }

    r_state = (MCArrayRef)t_value . Take();
}

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: a widget whose extension is not loaded has no instance; these
// commands do nothing for it, as the widget's other actions do, rather than
// posting to no instance (which crashed the engine)
void MCInterfaceExecGoBackInWidget(MCExecContext& ctxt, MCWidget *p_widget)
{
	if (p_widget->getwidget() == nil)
		return;

	MCWidgetPost(p_widget->getwidget(), MCNAME("OnGoBack"), kMCEmptyProperList);
}

void MCInterfaceExecGoForwardInWidget(MCExecContext& ctxt, MCWidget *p_widget)
{
	if (p_widget->getwidget() == nil)
		return;

	MCWidgetPost(p_widget->getwidget(), MCNAME("OnGoForward"), kMCEmptyProperList);
}

void MCInterfaceExecLaunchUrlInWidget(MCExecContext& ctxt, MCStringRef p_url, MCWidget *p_widget)
{
	if (p_widget->getwidget() == nil)
		return;

	MCAutoProperListRef t_list;
	
	if (!MCProperListCreate((MCValueRef*)&p_url, 1, &t_list))
		return;
	
	MCWidgetPost(p_widget->getwidget(), MCNAME("OnLaunchUrl"), *t_list);
}

void MCInterfaceExecDoInWidget(MCExecContext& ctxt, MCStringRef p_script, MCWidget *p_widget)
{
	if (p_widget->getwidget() == nil)
		return;

	MCAutoProperListRef t_list;
	
	if (!MCProperListCreate((MCValueRef*)&p_script, 1, &t_list))
		return;
	
	MCWidgetPost(p_widget->getwidget(), MCNAME("OnDo"), *t_list);
}
