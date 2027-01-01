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

OXTPropertyInfo OXTWidget::kProperties[] =
{
	DEFINE_RO_OBJ_PROPERTY(P_KIND, Name, OXTWidget, Kind)
};

OXTObjectPropertyTable OXTWidget::kPropertyTable =
{
	&OXTControl::kPropertyTable,
	sizeof(kProperties) / sizeof(kProperties[0]),
	&kProperties[0],
	nil,
};

////////////////////////////////////////////////////////////////////////////////

static void lookup_name_for_prop(Properties p_which, OXTNameRef& r_name)
{
    extern const LT factor_table[];
    extern const uint4 factor_table_size;
    // OXT-Beyond: of a property's two words, "oxt..." and "rev...", the
    //   widget and its custom properties go on having the old one
    const char *t_token = nil;
    for(uindex_t i = 0; i < factor_table_size; i++)
        if (factor_table[i] . type == TT_PROPERTY && factor_table[i] . which == p_which)
        {
            t_token = factor_table[i] . token;
            if (strncmp(t_token, "oxt", 3) != 0)
                break;
        }
    if (t_token != nil)
    {
        r_name = OXTNAME(t_token);
        return;
    }
	
	extern bool lookup_property_override_name(uint16_t p_property, OXTNameRef &r_name);
	if (lookup_property_override_name(p_which, r_name))
		return;

    assert(false);
}

// OXT-Beyond: the graphic effects (dropShadow, innerShadow, outerGlow,
// innerGlow and colorOverlay) are the engine's on a widget, as on every
// other control: OXTControl holds them, OXTWidget::draw draws them, and a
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
static bool is_engine_effect_prop(OXTWidget *p_widget, OXTWidgetRef p_widget_ref, Properties p_which)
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

    OXTNewAutoNameRef t_name;
    lookup_name_for_prop(p_which, &t_name);
    if (*t_name == nil)
        return true;

    if (p_widget_ref != nil && OXTWidgetHasProperty(p_widget_ref, *t_name))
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

bool OXTWidget::getprop(OXTExecContext& ctxt, uint32_t p_part_id, Properties p_which, OXTNameRef p_index, Boolean p_effective, OXTExecValue& r_value)
{
    if (is_engine_prop(p_which, true) || is_engine_effect_prop(this, m_widget, p_which))
        return OXTControl::getprop(ctxt, p_part_id, p_which, p_index, p_effective, r_value);

    OXTNewAutoNameRef t_name_for_prop;
    lookup_name_for_prop(p_which, &t_name_for_prop);
    
    // Forward to the custom property handler
    return getcustomprop(ctxt, kOXTEmptyName, *t_name_for_prop, nil, r_value);
}

bool OXTWidget::setprop(OXTExecContext& ctxt, uint32_t p_part_id, Properties p_which, OXTNameRef p_index, Boolean p_effective, OXTExecValue p_value)
{
    if (is_engine_prop(p_which, false) || is_engine_effect_prop(this, m_widget, p_which))
        return OXTControl::setprop(ctxt, p_part_id, p_which, p_index, p_effective, p_value);

    OXTNewAutoNameRef t_name_for_prop;
    lookup_name_for_prop(p_which, &t_name_for_prop);
    
    // Forward to the custom property handler
    return setcustomprop(ctxt, kOXTEmptyName, *t_name_for_prop, nil, p_value);
}

static bool is_custom_prop(OXTWidgetRef self, OXTNameRef p_set_name, OXTNameRef p_prop_name, OXTProperListRef p_path, bool p_is_get_operation)
{
    if (self == nil)
        return true;
    
    if (!OXTNameIsEmpty(p_set_name))
        return true;
    
    if (p_path == nil)
        return !OXTWidgetHasProperty(self, p_prop_name);
    
    return !OXTWidgetHasPropertyOfChunk(self, p_prop_name, OXTNAME("Element"), p_is_get_operation);
}

bool OXTWidget::getcustomprop(OXTExecContext& ctxt, OXTNameRef p_set_name, OXTNameRef p_prop_name, OXTProperListRef p_path, OXTExecValue& r_value)
{
    // Treat as a normal custom property if not a widget property
    if (is_custom_prop(m_widget, p_set_name, p_prop_name, p_path, true))
        return OXTObject::getcustomprop(ctxt, p_set_name, p_prop_name, p_path, r_value);
    
    bool t_success;
    t_success = true;
    
    OXTValueRef t_value;
    if (t_success)
    {
        if (p_path != nil)
        {
            t_success = OXTWidgetGetPropertyOfChunk(m_widget, p_prop_name, OXTNAME("Element"), p_path, t_value);
        }
        else
        {
            t_success = OXTWidgetGetProperty(m_widget, p_prop_name, t_value);
        }
    }
    
    if (!t_success)
    {
        CatchError(ctxt);
        return false;
    }
    
    if (!OXTExtensionConvertToScriptType(ctxt, t_value))
    {
        OXTValueRelease(t_value);
        CatchError(ctxt);
        return false;
    }
    
    r_value.valueref_value = t_value;
    r_value.type = kOXTExecValueTypeValueRef;
    
    return true;
}

bool OXTWidget::setcustomprop(OXTExecContext& ctxt, OXTNameRef p_set_name, OXTNameRef p_prop_name, OXTProperListRef p_path, OXTExecValue p_value)
{
    // Treat as a normal custom property if not a widget property
    if (is_custom_prop(m_widget, p_set_name, p_prop_name, p_path, false))
        return OXTObject::setcustomprop(ctxt, p_set_name, p_prop_name, p_path, p_value);
    
    OXTAutoValueRef t_value;
    OXTExecTypeConvertToValueRefAndReleaseAlways(ctxt, p_value.type, &p_value.valueref_value, Out(t_value));
    if (ctxt . HasError())
        return false;
    
    OXTTypeInfoRef t_get_type, t_set_type;
    if (p_path != nil)
    {
        if (!OXTWidgetQueryPropertyOfChunk(m_widget, p_prop_name, OXTNAME("Element"), false, t_set_type))
            return false;
    }
    else
    {
        if (!OXTWidgetQueryProperty(m_widget, p_prop_name, t_get_type, t_set_type))
            return false;
    }
    
    if (t_set_type != nil &&
        !OXTExtensionConvertFromScriptType(ctxt, t_set_type, InOut(t_value)))
    {
        CatchError(ctxt);
        
        Exec_errors t_error;
        bool t_throw = false;
        
        OXTResolvedTypeInfo t_resolved_type;
        if (!OXTTypeInfoResolve(t_set_type, t_resolved_type))
            return false;
        
        if ( t_resolved_type . named_type == kOXTBooleanTypeInfo)
        {
            t_error = EE_PROPERTY_NAB;
            t_throw = true;
        }
        else if (t_resolved_type . named_type == kOXTNumberTypeInfo)
        {
            t_error = EE_PROPERTY_NAN;
            t_throw = true;
        }
        else if (t_resolved_type . named_type == kOXTStringTypeInfo)
        {
            t_error = EE_PROPERTY_NAS;
            t_throw = true;
        }
        else if (t_resolved_type . named_type == kOXTArrayTypeInfo || t_resolved_type . named_type == kOXTProperListTypeInfo)
        {
            t_error = EE_PROPERTY_NOTANARRAY;
            t_throw = true;
        }
        else if (t_resolved_type . named_type == kOXTDataTypeInfo)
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
        if (!OXTWidgetSetPropertyOfChunk(m_widget, p_prop_name, OXTNAME("Element"), p_path, In(t_value)))
        {
            CatchError(ctxt);
            return false;
        }
    }
    else
    {
        if (!OXTWidgetSetProperty(m_widget, p_prop_name, In(t_value)))
        {
            CatchError(ctxt);
            return false;
        }
    }
    
    return true;
}

void OXTWidget::SetName(OXTExecContext& ctxt, OXTStringRef p_name)
{
    OXTNewAutoNameRef t_old_name = getname();

    OXTControl::SetName(ctxt, p_name);
    
    if (!OXTNameIsEqualTo(*t_old_name, getname(), kOXTStringOptionCompareExact))
    {
        recompute();
    }
}

void OXTWidget::SetDisabled(OXTExecContext& ctxt, uint32_t p_part_id, bool p_flag)
{
    bool t_is_disabled;
    t_is_disabled = getflag(F_DISABLED);
    
    OXTControl::SetDisabled(ctxt, p_part_id, p_flag);
    
    if (t_is_disabled != getflag(F_DISABLED))
        recompute();
}

void OXTWidget::GetKind(OXTExecContext& ctxt, OXTNameRef& r_kind)
{
    r_kind = OXTValueRetain(m_kind);
}

void OXTWidget::GetState(OXTExecContext& ctxt, OXTArrayRef& r_state)
{
    OXTAutoValueRef t_value;
    if (m_widget == nil)
    {
        // A widget whose kind is not loaded has no implementation to ask for
        // its state: it exports the state it was loaded or imported with.
        // One created by script (create widget as a kind that is not loaded)
        // has none, and asking the missing implementation crashed.
        if (m_rep == nil || !OXTValueCopy(m_rep, &t_value))
        {
            r_state = OXTValueRetain(kOXTEmptyArray);
            return;
        }
    }
    else
    {
        if (!OXTWidgetOnSave(m_widget, &t_value) || 
            // A widget might not have an OnSave handler (e.g. colorswatch widget)
            (*t_value == nil))
        {
            r_state = OXTValueRetain(kOXTEmptyArray);
            return;
        }
    }
    
    if (!OXTExtensionConvertToScriptType(ctxt, InOut(t_value)))
    {
        CatchError(ctxt);
        return;
    }
    
    // A saved state need not be an array (a widget saved without one has
    // null, an imported one whatever $state held).
    if (OXTValueGetTypeCode(*t_value) != kOXTValueTypeCodeArray)
    {
        r_state = OXTValueRetain(kOXTEmptyArray);
        return;
    }

    r_state = (OXTArrayRef)t_value . Take();
}

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: a widget whose extension is not loaded has no instance; these
// commands do nothing for it, as the widget's other actions do, rather than
// posting to no instance (which crashed the engine)
void OXTInterfaceExecGoBackInWidget(OXTExecContext& ctxt, OXTWidget *p_widget)
{
	if (p_widget->getwidget() == nil)
		return;

	OXTWidgetPost(p_widget->getwidget(), OXTNAME("OnGoBack"), kOXTEmptyProperList);
}

void OXTInterfaceExecGoForwardInWidget(OXTExecContext& ctxt, OXTWidget *p_widget)
{
	if (p_widget->getwidget() == nil)
		return;

	OXTWidgetPost(p_widget->getwidget(), OXTNAME("OnGoForward"), kOXTEmptyProperList);
}

void OXTInterfaceExecLaunchUrlInWidget(OXTExecContext& ctxt, OXTStringRef p_url, OXTWidget *p_widget)
{
	if (p_widget->getwidget() == nil)
		return;

	OXTAutoProperListRef t_list;
	
	if (!OXTProperListCreate((OXTValueRef*)&p_url, 1, &t_list))
		return;
	
	OXTWidgetPost(p_widget->getwidget(), OXTNAME("OnLaunchUrl"), *t_list);
}

void OXTInterfaceExecDoInWidget(OXTExecContext& ctxt, OXTStringRef p_script, OXTWidget *p_widget)
{
	if (p_widget->getwidget() == nil)
		return;

	OXTAutoProperListRef t_list;
	
	if (!OXTProperListCreate((OXTValueRef*)&p_script, 1, &t_list))
		return;
	
	OXTWidgetPost(p_widget->getwidget(), OXTNAME("OnDo"), *t_list);
}
