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


#include "util.h"
#include "oxterror.h"
#include "sellst.h"
#include "stack.h"
#include "card.h"
#include "image.h"
#include "widget.h"
#include "button.h"
#include "param.h"
#include "osspec.h"
#include "cmds.h"
#include "scriptpt.h"
#include "hndlrlst.h"
#include "redraw.h"
#include "font.h"
#include "chunk.h"
#include "graphicscontext.h"
#include "oxtio.h"
#include "system.h"
#include "globals.h"
#include "messagepath.h"
#include "currentstacks.h"
#include "context.h"

#include "widget-ref.h"
#include "widget-events.h"

#include "module-canvas.h"
#include "module-engine.h"

#include "dispatch.h"
#include "graphics_util.h"

#include "native-layer.h"

////////////////////////////////////////////////////////////////////////////////

OXTWidgetBase::OXTWidgetBase(void)
{
    m_instance = nil;
    m_children = nil;
    m_annotations = nil;
    m_has_timer = false;
    m_timer_deferred = false;
}

OXTWidgetBase::~OXTWidgetBase(void)
{
    // Nothing to do here as 'Destroy()' must be called first.
}

bool OXTWidgetBase::Create(OXTNameRef p_kind)
{
    OXTScriptModuleRef t_module;
    if (!OXTScriptLookupModule(p_kind, t_module))
        return OXTErrorThrowGenericWithMessage(OXTSTR("unknown module '%{module}'"), "module", p_kind, nil);
    
    if (!OXTScriptEnsureModuleIsUsable(t_module))
        return false;
    
    if (!OXTScriptCreateInstanceOfModule(t_module, m_instance))
        return false;
    
    OXTScriptSetInstanceHostPtr(m_instance, AsWidget());
    
    if (!DispatchRestricted(OXTNAME("OnCreate")))
    {
        OXTScriptReleaseInstance(m_instance);
        m_instance = nil;
        return false;
    }
    
    return true;
}

void OXTWidgetBase::Destroy(void)
{
    if (m_instance == nil)
        return;
    
    if (m_has_timer)
        CancelTimer();
    
    if (m_children != nil)
        for(uindex_t i = 0; i < OXTProperListGetLength(m_children); i++)
        {
            OXTWidgetRef t_child;
            t_child = (OXTWidgetRef)OXTProperListFetchElementAtIndex(m_children, i);
            
            OXTWidgetAsChild(t_child) -> SetOwner(nil);
        }
    
    OXTValueRelease(m_children);
    m_children = nil;
    
    DispatchRestrictedNoThrow(OXTNAME("OnDestroy"));
    OXTScriptReleaseInstance(m_instance);
    m_instance = nil;
    
    OXTValueRelease(m_annotations);
    m_annotations = nil;
}

OXTWidgetRef OXTWidgetBase::AsWidget(void)
{
    return (OXTWidgetRef)(((uint8_t *)this) - kOXTValueCustomHeaderSize);
}

//////////

bool OXTWidgetBase::QueryProperty(OXTNameRef p_property, OXTTypeInfoRef& r_getter, OXTTypeInfoRef& r_setter)
{
    return OXTScriptQueryPropertyOfModule(OXTScriptGetModuleOfInstance(m_instance), p_property, r_getter, r_setter);
}

bool OXTWidgetBase::HasProperty(OXTNameRef p_property)
{
    OXTTypeInfoRef t_setter, t_getter;
    return OXTScriptQueryPropertyOfModule(OXTScriptGetModuleOfInstance(m_instance), p_property, t_getter, t_setter);
}

bool OXTWidgetBase::HasHandler(OXTNameRef p_handler)
{
    OXTTypeInfoRef t_signature;
    return OXTScriptQueryHandlerSignatureOfModule(OXTScriptGetModuleOfInstance(m_instance), p_handler, t_signature);
}

bool OXTWidgetBase::SetProperty(OXTNameRef p_property, OXTValueRef p_value)
{
    return OXTScriptSetPropertyInInstance(m_instance, p_property, p_value);
}

bool OXTWidgetBase::GetProperty(OXTNameRef p_property, OXTValueRef& r_value)
{
    return OXTScriptGetPropertyInInstance(m_instance, p_property, r_value);
}

static bool chunk_property_handler(OXTNameRef p_property, OXTNameRef p_chunk_name, bool p_is_get_operation, OXTNameRef& r_handler)
{
    const char *t_handler_prefix;
    if (p_is_get_operation)
        t_handler_prefix = "Get";
    else
        t_handler_prefix = "Set";
    
    OXTAutoStringRef t_handler_string;
    if (!OXTStringFormat(&t_handler_string, "%s%@Of%@", t_handler_prefix, p_property, p_chunk_name))
        return false;
    
    return OXTNameCreate(*t_handler_string, r_handler);
}

bool OXTWidgetBase::HasPropertyOfChunk(OXTNameRef p_property, OXTNameRef p_chunk_name, bool p_is_getter)
{
    OXTTypeInfoRef t_typeinfo;
    return QueryPropertyOfChunk(p_property, p_chunk_name, p_is_getter, t_typeinfo);
}

bool OXTWidgetBase::QueryPropertyOfChunk(OXTNameRef p_property, OXTNameRef p_chunk_name, bool p_is_getter, OXTTypeInfoRef& r_type_info)
{
    OXTNewAutoNameRef t_handler;
    if (!chunk_property_handler(p_property, p_chunk_name, p_is_getter, &t_handler))
        return false;
    
    OXTTypeInfoRef t_handler_typeinfo;
    if (!OXTScriptQueryHandlerSignatureOfModule(OXTScriptGetModuleOfInstance(m_instance), *t_handler, t_handler_typeinfo))
        return false;

    if (p_is_getter)
    {
        if (OXTHandlerTypeInfoGetParameterCount(t_handler_typeinfo) != 1)
            return false;
        
        r_type_info = OXTHandlerTypeInfoGetReturnType(t_handler_typeinfo);
    }
    else
    {
        // Chunk property setter needs two parameters,
        if (OXTHandlerTypeInfoGetParameterCount(t_handler_typeinfo) != 2)
            return false;
        
        r_type_info = OXTHandlerTypeInfoGetParameterType(t_handler_typeinfo, 1);
    }

    return true;
}

bool OXTWidgetBase::SetPropertyOfChunk(OXTNameRef p_property, OXTNameRef p_chunk_name, OXTProperListRef p_path, OXTValueRef p_value)
{
    OXTAutoValueRefArray t_args;
    if (!t_args . New(2))
        return false;
    
    t_args[0] = OXTValueRetain(p_path);
    t_args[1] = OXTValueRetain(p_value);
    
    OXTNewAutoNameRef t_handler;
    if (!chunk_property_handler(p_property, p_chunk_name, false, &t_handler))
        return false;
    
    return DispatchRestricted(*t_handler, t_args . Ptr(), t_args . Count());
}

bool OXTWidgetBase::GetPropertyOfChunk(OXTNameRef p_property, OXTNameRef p_chunk_name, OXTProperListRef p_path, OXTValueRef& r_value)
{
    OXTAutoValueRefArray t_args;
    if (!t_args . New(1))
        return false;
    
    t_args[0] = OXTValueRetain(p_path);
    
    OXTNewAutoNameRef t_handler;
    if (!chunk_property_handler(p_property, p_chunk_name, true, &t_handler))
        return false;
    
    return DispatchRestricted(*t_handler, t_args . Ptr(), t_args . Count(), &r_value);
}

bool OXTWidgetBase::OnLoad(OXTValueRef p_rep)
{
    OXTAutoValueRefArray t_args;
    if (!t_args . New(1))
        return false;
    
    t_args[0] = OXTValueRetain(p_rep);
    
    return DispatchRestricted(OXTNAME("OnLoad"), t_args . Ptr(), t_args . Count());
}

bool OXTWidgetBase::OnSave(OXTValueRef& r_rep)
{
    OXTAutoValueRefArray t_args;
    if (!t_args . New(1))
        return false;
    
    if (!DispatchRestricted(OXTNAME("OnSave"), t_args . Ptr(), t_args . Count()))
        return false;
    
    r_rep = t_args[0];
    t_args[0] = nil;
    
    return true;
}

bool OXTWidgetBase::OnOpen(void)
{
    if (!DispatchRecursive(kDispatchOrderBeforeBottomUp, OXTNAME("OnOpen")))
		return false;

	return OnAttach();
}

bool OXTWidgetBase::OnClose(void)
{
	if (!OnDetach())
		return false;
	
    bool t_success;
    t_success = true;
    
    if (m_children != nil)
    {
        for(uindex_t i = OXTProperListGetLength(m_children); i > 0; i--)
        {
            OXTWidgetRef t_child;
            t_child = OXTProperListFetchElementAtIndex(m_children, i - 1);
            if (!OXTWidgetOnClose(t_child))
                t_success = false;
        }
    }
    
    if (!Dispatch(OXTNAME("OnClose")))
        t_success = false;
    
    if (m_has_timer)
        CancelTimer();
    
    return t_success;
}

bool OXTWidgetBase::OnAttach()
{
    if (!Dispatch(OXTNAME("OnAttach")))
		return false;

	if (GetHost()->getNativeLayer())
		GetHost()->getNativeLayer()->OnAttach();
	
	return true;
}

bool OXTWidgetBase::OnDetach()
{
    if (GetHost()->getNativeLayer())
        GetHost()->getNativeLayer()->OnDetach();
    
    return Dispatch(OXTNAME("OnDetach"));
}

bool OXTWidgetBase::OnTimer(void)
{
    // We no longer have a timer.
    m_has_timer = false;
    
    // If we aren't in run mode, then defer the timer.
    if (GetHost() -> getstack() -> gettool(GetHost()) != T_BROWSE)
    {
        m_timer_deferred = true;
        return true;
    }
    
    // Dispatch the event.
    return Dispatch(OXTNAME("OnTimer"));
}

bool OXTWidgetBase::OnPaint(OXTGContextRef p_gcontext)
{
    bool t_success;
    t_success = true;
    
    uintptr_t t_cookie;
    OXTCanvasPush(p_gcontext, t_cookie);
    
    OXTGRectangle t_frame;
    t_frame = GetFrame();
    
    OXTGContextSave(p_gcontext);
    OXTGContextClipToRect(p_gcontext, t_frame);
    OXTGContextTranslateCTM(p_gcontext, t_frame . origin . x, t_frame . origin . y);
    
    OXTWidget *t_widget;
    t_widget = GetHost();
    
    bool t_view_rendered;
    t_view_rendered = false;
    
	if (t_widget->getNativeLayer() != nil)
	{
		// If the widget is not in edit mode, we trust it to paint itself
		if (t_widget->isInRunMode())
			t_view_rendered = true;
		else if (t_widget->getNativeLayer()->GetCanRenderToContext())
			t_success = t_view_rendered = t_widget->getNativeLayer()->OnPaint(p_gcontext);
	}
	
	if (t_success && !t_view_rendered)
		t_success = DispatchRestricted(OXTNAME("OnPaint"));
    
    if (m_children != nil)
    {
        for(uindex_t i = 0; i < OXTProperListGetLength(m_children); i++)
        {
            OXTWidgetRef t_child;
            t_child = OXTProperListFetchElementAtIndex(m_children, i);
            if (!OXTWidgetOnPaint(t_child, p_gcontext))
                t_success = false;
        }
    }
    OXTGContextRestore(p_gcontext);
    
    OXTCanvasPop(t_cookie);
    
    return t_success;
}

bool OXTWidgetBase::OnHitTest(OXTGPoint p_location, OXTWidgetRef& r_target)
{
    bool t_success;
    t_success = true;
    
    OXTGRectangle t_frame;
    t_frame = GetFrame();
    
    if (!OXTGPointInRectangle(p_location, t_frame))
    {
        r_target = nil;
        return true;
    }
    
    OXTWidgetRef t_target;
    t_target = nil;
    if (m_children != nil)
    {
        p_location . x -= t_frame . origin . x;
        p_location . y -= t_frame . origin . y;
        for(uindex_t i = OXTProperListGetLength(m_children); i > 0; i--)
        {
            OXTWidgetRef t_child;
            t_child = OXTProperListFetchElementAtIndex(m_children, i - 1);
            if (!OXTWidgetOnHitTest(t_child, p_location, t_target))
            {
                t_success = false;
                t_target = nil;
            }
            
            if (t_target != nil)
                break;
        }
    }
    
    if (t_target == nil)
        t_target = AsWidget();
    
    r_target = t_target;
    
    return t_success;
}

bool OXTWidgetBase::OnMouseEnter(bool& r_bubble)
{
    return DispatchBubbly(OXTNAME("OnMouseEnter"), nil, 0, r_bubble);
}

bool OXTWidgetBase::OnMouseLeave(bool& r_bubble)
{
    return DispatchBubbly(OXTNAME("OnMouseLeave"), nil, 0, r_bubble);
}

bool OXTWidgetBase::OnMouseMove(bool& r_bubble)
{
    return DispatchBubbly(OXTNAME("OnMouseMove"), nil, 0, r_bubble);
}

bool OXTWidgetBase::OnMouseDown(bool& r_bubble)
{
    return DispatchBubbly(OXTNAME("OnMouseDown"), nil, 0, r_bubble);
}

bool OXTWidgetBase::OnMouseUp(bool& r_bubble)
{
    return DispatchBubbly(OXTNAME("OnMouseUp"), nil, 0, r_bubble);
}

bool OXTWidgetBase::OnMouseCancel(bool& r_bubble)
{
    return DispatchBubbly(OXTNAME("OnMouseCancel"), nil, 0, r_bubble);
}

bool OXTWidgetBase::OnClick(bool& r_bubble)
{
    return DispatchBubbly(OXTNAME("OnClick"), nil, 0, r_bubble);
}

bool OXTWidgetBase::OnMouseScroll(coord_t p_delta_x, coord_t p_delta_y, bool& r_bubble)
{
    OXTAutoValueRefArray t_args;
    if (!t_args . New(2))
        return false;
    
    if (!OXTNumberCreateWithReal(p_delta_x, (OXTNumberRef&)t_args[0]))
        return false;
    
    if (!OXTNumberCreateWithReal(p_delta_y, (OXTNumberRef&)t_args[1]))
        return false;
    
    return DispatchBubbly(OXTNAME("OnMouseScroll"), t_args . Ptr(), t_args . Count(), r_bubble);
}

bool OXTWidgetBase::HandlesTouchEvents(void)
{
    if (HasHandler(OXTNAME("OnTouchStart")) ||
        HasHandler(OXTNAME("OnTouchMove")) ||
        HasHandler(OXTNAME("OnTouchFinish")) ||
        HasHandler(OXTNAME("OnTouchCancel")))
    {
        return true;
    }
    
    OXTWidgetRef t_owner = GetOwner();
    if (t_owner != nullptr)
    {
        return OXTWidgetHandlesTouchEvents(t_owner);
    }
    
    return false;
}

bool OXTWidgetBase::OnTouchStart(bool& r_bubble)
{
    return DispatchBubbly(OXTNAME("OnTouchStart"), nil, 0, r_bubble);
}

bool OXTWidgetBase::OnTouchMove(bool& r_bubble)
{
    return DispatchBubbly(OXTNAME("OnTouchMove"), nil, 0, r_bubble);
}

bool OXTWidgetBase::OnTouchFinish(bool& r_bubble)
{
    return DispatchBubbly(OXTNAME("OnTouchFinish"), nil, 0, r_bubble);
}

bool OXTWidgetBase::OnTouchCancel(bool& r_bubble)
{
    return DispatchBubbly(OXTNAME("OnTouchCancel"), nil, 0, r_bubble);
}

bool OXTWidgetBase::OnGeometryChanged(void)
{
    return Dispatch(OXTNAME("OnGeometryChanged"));
}

bool OXTWidgetBase::OnLayerChanged()
{
    return Dispatch(OXTNAME("OnLayerChanged"));
}

bool OXTWidgetBase::OnVisibilityChanged(bool p_visible)
{
    OXTAutoValueRefArray t_args;
    if (!t_args . New(1))
        return false;
    
    if (p_visible)
        (OXTBooleanRef&)t_args[0] = OXTValueRetain(kOXTTrue);
    else
        (OXTBooleanRef&)t_args[0] = OXTValueRetain(kOXTFalse);
    
    return Dispatch(OXTNAME("OnVisibilityChanged"), t_args . Ptr(), t_args . Count());
}

bool OXTWidgetBase::OnParentPropertyChanged(void)
{
    return DispatchRecursive(kDispatchOrderBeforeBottomUp, OXTNAME("OnParentPropertyChanged"));
}

bool OXTWidgetBase::OnToolChanged(Tool p_tool)
{
    bool t_success;
    t_success = true;
    if (p_tool == T_BROWSE)
    {
        if (m_timer_deferred)
        {
            m_timer_deferred = false;
            OXTscreen -> addsubtimer(GetHost(), AsWidget(), OXTM_internal, 0);
        }
        
        if (!Dispatch(OXTNAME("OnStopEditing")))
            t_success = false;
        
        if (m_children != nil)
        {
            for(uindex_t i = 0; i < OXTProperListGetLength(m_children); i++)
            {
                OXTWidgetRef t_child;
                t_child = OXTProperListFetchElementAtIndex(m_children, i);
                if (!OXTWidgetOnToolChanged(t_child, p_tool))
                    t_success = false;
            }
        }
    }
    else if (p_tool != T_BROWSE)
    {
        if (!DispatchRecursive(kDispatchOrderBeforeBottomUp, OXTNAME("OnStartEditing")))
            t_success = false;
    }
    
    return t_success;
}

bool OXTWidgetBase::CopyAnnotation(OXTNameRef p_annotation, OXTValueRef& r_value)
{
    OXTValueRef t_value;
    if (m_annotations == nil ||
        !OXTArrayFetchValue(m_annotations, true, p_annotation, t_value))
    {
        r_value = OXTValueRetain(kOXTNull);
        return true;
    }
    
    r_value = OXTValueRetain(t_value);
    
    return true;
}

bool OXTWidgetBase::SetAnnotation(OXTNameRef p_annotation, OXTValueRef p_value)
{
    if (m_annotations == nil &&
        !OXTArrayCreateMutable(m_annotations))
        return false;
    
    if (!OXTArrayStoreValue(m_annotations, true, p_annotation, p_value))
        return false;
    
    return true;
}

bool OXTWidgetBase::Post(OXTNameRef p_event, OXTProperListRef p_args)
{
    OXTAutoValueRefArray t_args;
    if (!t_args . New(OXTProperListGetLength(p_args)))
        return false;
    
    for(uindex_t i = 0; i < OXTProperListGetLength(p_args); i++)
        t_args[i] = OXTValueRetain(OXTProperListFetchElementAtIndex(p_args, i));
    
    return Dispatch(p_event, t_args . Ptr(), t_args . Count(), nil);
}

void OXTWidgetBase::ScheduleTimerIn(double p_timeout)
{
    OXTWidget *t_host;
    t_host = GetHost();
    
    // Do nothing if we aren't embedded.
    if (t_host == nil)
        return;
    
    // Do nothing if the host isn't open.
    if (t_host -> getopened() == 0)
        return;
    
    OXTscreen -> addsubtimer(GetHost(), AsWidget(), OXTM_internal, OXTRealToInteger<uint4>(p_timeout * 1000));
    
    m_has_timer = true;
    m_timer_deferred = false;
}

void OXTWidgetBase::CancelTimer(void)
{
    OXTWidget *t_host;
    t_host = GetHost();
    
    // Do nothing if we aren't embedded.
    if (t_host == nil)
        return;
    
    // Do nothing if the host isn't open.
    if (t_host -> getopened() == 0)
        return;
    
    // Do nothing if we don't have a timer.
    if (!m_has_timer)
        return;
    
    OXTscreen -> cancelsubtimer(GetHost(), OXTM_internal, AsWidget());
    
    m_has_timer = false;
    m_timer_deferred = false;
}

void OXTWidgetBase::RedrawRect(OXTGRectangle *p_area)
{
    OXTGRectangle t_frame;
    t_frame = GetFrame();
    
    OXTGRectangle t_area;
    if (p_area == nil)
        t_area = t_frame;
    else
    {
        t_area = OXTGRectangleTranslate(*p_area, t_frame . origin . x, t_frame . origin . y);
        t_area = OXTGRectangleIntersection(*p_area, t_frame);
    }
    
    if (IsRoot())
    {
        GetHost() -> layer_redrawrect(OXTGRectangleGetIntegerExterior(t_area));
        return;
    }
    
    OXTWidgetRef t_owner;
    t_owner = GetOwner();
    if (t_owner == nil)
        return;
    
    OXTWidgetAsBase(t_owner) -> RedrawRect(p_area);
}

void OXTWidgetBase::TriggerAll()
{
    if (IsRoot())
    {
        GetHost() -> signallisteners(P_CUSTOM);
        return;
    }
    
    OXTWidgetRef t_owner;
    t_owner = GetOwner();
    if (t_owner == nil)
        return;
    
    OXTWidgetAsBase(t_owner) -> TriggerAll();
}

bool OXTWidgetBase::CopyChildren(OXTProperListRef& r_children)
{
    if (m_children == nil)
    {
        r_children = OXTValueRetain(kOXTEmptyProperList);
        return true;
    }
    
    return OXTProperListCopy(m_children, r_children);
}

void OXTWidgetBase::PlaceWidget(OXTWidgetRef p_child, OXTWidgetRef p_other_widget, bool p_is_below)
{
    // Make sure we have a children list (we create on demand).
    if (m_children == nil &&
        !OXTProperListCreateMutable(m_children))
        return;
    
    // Find out where the widget is going.
    uindex_t t_target_offset;
    if (p_other_widget == nil)
    {
        if (!p_is_below)
            t_target_offset = OXTProperListGetLength(m_children);
        else
            t_target_offset = 0;
    }
    else
    {
        if (!OXTProperListFirstIndexOfElement(m_children, p_other_widget, 0, t_target_offset))
        {
            OXTErrorThrowGeneric(OXTSTR("Relative widget is not a child of this widget"));
            return;
        }
        
        if (!p_is_below)
            t_target_offset += 1;
    }
    
    // A widget can be neither its own child nor that of a widget inside it.
    for(OXTWidgetRef t_widget = AsWidget(); t_widget != nil; t_widget = OXTWidgetGetOwner(t_widget))
        if (t_widget == p_child)
        {
            OXTErrorThrowGeneric(OXTSTR("Widget cannot be placed inside itself"));
            return;
        }
    
    // Remove the widget from its current location if necessary.
    OXTWidgetChild *t_child;
    t_child = OXTWidgetAsChild(p_child);
    if (t_child -> GetOwner() != nil)
    {
        if (t_child -> GetOwner() != AsWidget())
        {
            OXTErrorThrowGeneric(OXTSTR("Widget is already placed inside another widget"));
            return;
        }
        
        // Nothing to do if we are placing back in the same place.
        if (p_child == p_other_widget)
            return;
        
        uindex_t t_current_offset;
        (void)OXTProperListFirstIndexOfElement(m_children, p_child, 0, t_current_offset);
        if (!OXTProperListRemoveElement(m_children, t_current_offset))
            return;
        
        if (t_current_offset < t_target_offset)
            t_target_offset -= 1;
    }
    
    // Put the widget in the child list.
    if (!OXTProperListInsertElement(m_children, p_child, t_target_offset))
        return;
    
    // Reparent the widget if it does not already have a parent, and make sure it
    // is opened then, if the host is. (A child that only gets another layer is
    // open already.)
    if (t_child -> GetOwner() == nil)
    {
        t_child -> SetOwner(AsWidget());
        
        if (GetHost() != nil &&
            GetHost() -> getopened() != 0)
            t_child -> OnOpen();
    }
    
    // Tell the eventmanager that the child widget has been placed.
    OXTWidgetGetEventManager() -> widget_appearing(p_child);
    
    // Force a redraw.
    OXTWidgetRedrawAll(p_child);
}

void OXTWidgetBase::UnplaceWidget(OXTWidgetRef p_child)
{
    uindex_t t_current_offset;
    if (m_children == nil ||
        !OXTProperListFirstIndexOfElement(m_children, p_child, 0, t_current_offset))
    {
        OXTErrorThrowGeneric(OXTSTR("Widget is not a child of this widget"));
        return;
    }
    
    OXTWidgetChild *t_child;
    t_child = OXTWidgetAsChild(p_child);
    
    // Make sure the widget is closed, if the host is open.
    if (GetHost() != nil &&
        GetHost() -> getopened() != 0)
    {
        t_child -> OnClose();
        
        // (What the child does there can take it out, or another one.)
        if (!OXTProperListFirstIndexOfElement(m_children, p_child, 0, t_current_offset))
            return;
    }
    
    // Remove the widget.
    if (!OXTProperListRemoveElement(m_children, t_current_offset))
        return;
    
    // Tell the eventmanager that the child widget has been unplaced.
    OXTWidgetGetEventManager() -> widget_disappearing(p_child);
    
    // Reparent the widget.
    OXTWidgetRedrawAll(p_child);
    t_child -> SetOwner(nil);
}

OXTGPoint OXTWidgetBase::MapPointToGlobal(OXTGPoint p_point)
{
    OXTGRectangle t_frame;
    t_frame = GetFrame();
    
    p_point . x += t_frame . origin . x;
    p_point . y += t_frame . origin . y;
    
    OXTWidgetRef t_owner;
    t_owner = GetOwner();
    if (t_owner == nil)
        return p_point;
    
    return OXTWidgetAsBase(t_owner) -> MapPointToGlobal(p_point);
}

OXTGPoint OXTWidgetBase::MapPointFromGlobal(OXTGPoint p_point)
{
    OXTGRectangle t_frame;
    t_frame = GetFrame();
    
    p_point . x -= t_frame . origin . x;
    p_point . y -= t_frame . origin . y;
    
    OXTWidgetRef t_owner;
    t_owner = GetOwner();
    if (t_owner == nil)
        return p_point;
    
    return OXTWidgetAsBase(t_owner) -> MapPointFromGlobal(p_point);
}

//////////

bool OXTWidgetBase::DoDispatch(OXTNameRef p_event, OXTValueRef *x_args, uindex_t p_arg_count, OXTValueRef *r_result)
{
	bool t_success;
	OXTAutoValueRef t_retval;
	t_success = OXTScriptCallHandlerInInstanceIfFound(m_instance, p_event, x_args, p_arg_count, &t_retval);
	
	if (t_success)
	{
		if (r_result != NULL)
			*r_result = t_retval . Take();
	}
	
	return t_success;
	
}

bool OXTWidgetBase::Dispatch(OXTNameRef p_event, OXTValueRef *x_args, uindex_t p_arg_count, OXTValueRef *r_result)
{
	OXTStack *t_this_stack;
	OXTDefaultStackBefore t_default_before;
	
	// Preserve the host ptr we get across the dispatch so that
	// we definitely return things to the way they were.
	OXTWidget *t_host;
	t_host = GetHost();
	
    OXTMessageTarget t_target(t_host);
    if (t_host)
    {
        t_this_stack = t_host -> getstack();
        OXTDefaultStackSet(t_this_stack);
    }
    else
        OXTEngineScriptObjectPreventAccess();
	
    // Invoke event handler.
    bool t_success;
	t_success = DoDispatch(p_event, x_args, p_arg_count, r_result);
	
	if (t_host != nil)
	{
        t_target.giveback();
        t_default_before.givebackfrom(t_this_stack);
	}
	else
		OXTEngineScriptObjectAllowAccess();
	
    if (!t_success)
	{
		// Refetch the host pointer *just in case* something has happened
		// to it.
		t_host = GetHost();
		if (t_host != nil)
			t_host -> SendError();
	}
	
	return t_success;
}

bool OXTWidgetBase::DispatchRestricted(OXTNameRef p_event, OXTValueRef *x_args, uindex_t p_arg_count, OXTValueRef *r_result)
{
    OXTEngineScriptObjectPreventAccess();
    
	// Invoke event handler.
	bool t_success;
	t_success = DoDispatch(p_event, x_args, p_arg_count, r_result);
	
    OXTEngineScriptObjectAllowAccess();
	
	if (!t_success)
	{
		OXTWidget *t_host;
		t_host = GetHost();
		if (t_host != nil)
			t_host -> SendError();
		else
		{
			OXTAutoErrorRef t_error;
			OXTErrorCatch(&t_error);
		}
	}
	
	return t_success;
}

void OXTWidgetBase::DispatchRestrictedNoThrow(OXTNameRef p_event, OXTValueRef *x_args, uindex_t p_arg_count, OXTValueRef *r_result)
{
	OXTEngineScriptObjectPreventAccess();
	
	// Invoke event handler.
	bool t_success;
	t_success = DoDispatch(p_event, x_args, p_arg_count, r_result);
	
	OXTEngineScriptObjectAllowAccess();
	
	if (!t_success)
	{
		OXTAutoErrorRef t_error;
		OXTErrorCatch(&t_error);
	}
}

bool OXTWidgetBase::DispatchRecursive(DispatchOrder p_order, OXTNameRef p_event, OXTValueRef *x_args, uindex_t p_arg_count, OXTValueRef *r_result)
{
    bool t_success;
    t_success = true;
    if (p_order == kDispatchOrderBeforeBottomUp ||
        p_order == kDispatchOrderBeforeTopDown)
    {
        if (!Dispatch(p_event, x_args, p_arg_count, r_result))
            t_success = false;
    }
    
    if (m_children != nil)
    {
        if (p_order == kDispatchOrderBeforeBottomUp ||
            p_order == kDispatchOrderBottomUpAfter ||
            p_order == kDispatchOrderBottomUp)
        {
            for(uindex_t i = 0; i < OXTProperListGetLength(m_children); i++)
            {
                OXTWidgetRef t_child;
                t_child = OXTProperListFetchElementAtIndex(m_children, i);
                if (!OXTWidgetAsBase(t_child) -> DispatchRecursive(p_order, p_event, x_args, p_arg_count, r_result))
                    t_success = false;
            }
        }
        else if (p_order == kDispatchOrderBeforeTopDown ||
                 p_order == kDispatchOrderTopDownAfter ||
                 p_order == kDispatchOrderTopDown)
        {
            for(uindex_t i = OXTProperListGetLength(m_children); i > 0; i--)
            {
                OXTWidgetRef t_child;
                t_child = OXTProperListFetchElementAtIndex(m_children, i - 1);
                if (!OXTWidgetAsBase(t_child) -> DispatchRecursive(p_order, p_event, x_args, p_arg_count, r_result))
                    t_success = false;
            }
        }
    }
    
    if (p_order == kDispatchOrderBottomUpAfter ||
        p_order == kDispatchOrderTopDownAfter)
    {
        if (!Dispatch(p_event, x_args, p_arg_count, r_result))
            t_success = false;
    }
    
    return t_success;
}

bool OXTWidgetBase::DispatchBubbly(OXTNameRef p_event, OXTValueRef *x_args, uindex_t p_arg_count, bool& r_bubble)
{
    if (!HasHandler(p_event))
    {
        r_bubble = true;
        return true;
    }
    
    OXTAutoValueRef t_result;
    if (!Dispatch(p_event, x_args, p_arg_count, &(&t_result)))
        return false;
    
    r_bubble = (*t_result == kOXTTrue);
    
    return true;
}

////////////////////////////////////////////////////////////////////////////////

OXTWidgetRoot::OXTWidgetRoot(OXTWidget *p_host)
{
    m_host = p_host;
}

OXTWidgetRoot::~OXTWidgetRoot(void)
{
}

bool OXTWidgetRoot::IsRoot(void) const
{
    return true;
}

OXTWidget *OXTWidgetRoot::GetHost(void) const
{
	if (!m_host.IsValid())
	{
		return nullptr;
	}

    return m_host;
}

OXTWidgetRef OXTWidgetRoot::GetOwner(void) const
{
    return nil;
}

OXTGRectangle OXTWidgetRoot::GetFrame(void) const
{
    return OXTRectangleToOXTGRectangle(m_host -> getrect());
}

bool OXTWidgetRoot::GetDisabled(void) const
{
    return m_host -> isdisabled();
}

bool OXTWidgetRoot::CopyFont(OXTFontRef& r_font)
{
    OXTFontRef t_font;
    m_host -> copyfont(t_font);
    if (t_font == nil)
        return false;
    r_font = t_font;
    return true;
}

////////////////////////////////////////////////////////////////////////////////

OXTWidgetChild::OXTWidgetChild(void)
{
    m_frame = OXTGRectangleMake(0.0f, 0.0f, 0.0f, 0.0f);
    m_owner = nil;
    m_disabled = false;
}

OXTWidgetChild::~OXTWidgetChild(void)
{
}

void OXTWidgetChild::SetOwner(OXTWidgetRef p_owner)
{
    if (p_owner == m_owner)
        return;
    
    m_owner = p_owner;
}

bool OXTWidgetChild::SetFrame(OXTGRectangle p_frame)
{
    if (OXTGRectangleIsEqual(p_frame, m_frame))
        return true;
    
    m_frame = p_frame;
    
    return OnGeometryChanged();
}

bool OXTWidgetChild::SetDisabled(bool p_disabled)
{
    if (m_disabled == p_disabled)
        return true;
    
    m_disabled = p_disabled;
    return OnParentPropertyChanged();
}

bool OXTWidgetChild::IsRoot(void) const
{
    return false;
}

OXTWidget *OXTWidgetChild::GetHost(void) const
{
    if (m_owner != nil)
        return OXTWidgetGetHost(m_owner);
    return nil;
}

OXTWidgetRef OXTWidgetChild::GetOwner(void) const
{
    return m_owner;
}

OXTGRectangle OXTWidgetChild::GetFrame(void) const
{
    return m_frame;
}

bool OXTWidgetChild::GetDisabled(void) const
{
    return m_disabled;
}

bool OXTWidgetChild::CopyFont(OXTFontRef& r_font)
{
    return false;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTWidgetCreateRoot(OXTWidget *p_host, OXTNameRef p_kind, OXTWidgetRef& r_widget)
{
    OXTWidgetRef t_widget;
    if (!OXTValueCreateCustom(kOXTWidgetTypeInfo, sizeof(OXTWidgetRoot), t_widget))
        return false;
    
    OXTWidgetRoot *t_widget_root;
    t_widget_root = (OXTWidgetRoot *)OXTValueGetExtraBytesPtr(t_widget);
    
    new (t_widget_root) OXTWidgetRoot(p_host);
    
    if (!t_widget_root -> Create(p_kind))
    {
        OXTValueRelease(t_widget);
        return false;
    }
    
    r_widget = t_widget;
    
    return true;
}

bool OXTWidgetCreateChild(OXTNameRef p_kind, OXTWidgetRef& r_widget)
{
    OXTWidgetRef t_widget;
    if (!OXTValueCreateCustom(kOXTWidgetTypeInfo, sizeof(OXTWidgetChild), t_widget))
        return false;
    
    OXTWidgetChild *t_widget_child;
    t_widget_child = (OXTWidgetChild *)OXTValueGetExtraBytesPtr(t_widget);
    
    new (t_widget_child) OXTWidgetChild;
    
    if (!t_widget_child -> Create(p_kind))
    {
        OXTValueRelease(t_widget);
        return false;
    }
    
    r_widget = t_widget;
    
    return true;
}

bool OXTWidgetIsRoot(OXTWidgetRef self)
{
    return OXTWidgetAsBase(self) -> IsRoot();
}

bool OXTWidgetIsAncestorOf(OXTWidgetRef self, OXTWidgetRef p_child)
{
    for(;;)
    {
        if (self == p_child)
            return true;
        
        p_child = OXTWidgetGetOwner(p_child);
        if (p_child == nil)
            break;
    }
    
    return false;
}

OXTWidgetRef OXTWidgetGetOwner(OXTWidgetRef self)
{
    return OXTWidgetAsBase(self) -> GetOwner();
}

OXTGRectangle OXTWidgetGetFrame(OXTWidgetRef self)
{
    return OXTWidgetAsBase(self) -> GetFrame();
}

bool OXTWidgetGetDisabled(OXTWidgetRef self)
{
    return OXTWidgetAsBase(self) -> GetDisabled();
}

bool OXTWidgetCopyFont(OXTWidgetRef self, OXTFontRef& r_font)
{
    return OXTWidgetAsBase(self) -> CopyFont(r_font);
}

bool OXTWidgetHasProperty(OXTWidgetRef self, OXTNameRef p_property)
{
    return OXTWidgetAsBase(self) -> HasProperty(p_property);
}

bool OXTWidgetQueryProperty(OXTWidgetRef self, OXTNameRef p_property, OXTTypeInfoRef& r_getter, OXTTypeInfoRef& r_setter)
{
    return OXTWidgetAsBase(self) -> QueryProperty(p_property, r_getter, r_setter);
}

bool OXTWidgetSetProperty(OXTWidgetRef self, OXTNameRef p_property, OXTValueRef p_value)
{
    return OXTWidgetAsBase(self) -> SetProperty(p_property, p_value);
}

bool OXTWidgetGetProperty(OXTWidgetRef self, OXTNameRef p_property, OXTValueRef& r_value)
{
    return OXTWidgetAsBase(self) -> GetProperty(p_property, r_value);
}

bool OXTWidgetHasPropertyOfChunk(OXTWidgetRef self, OXTNameRef p_property, OXTNameRef p_chunk_name, bool p_getter)
{
    return OXTWidgetAsBase(self) -> HasPropertyOfChunk(p_property, p_chunk_name, p_getter);
}

bool OXTWidgetQueryPropertyOfChunk(OXTWidgetRef self, OXTNameRef p_property, OXTNameRef p_chunk_name, bool p_getter, OXTTypeInfoRef& r_type_info)
{
    OXTNewAutoNameRef t_handler;
    if (!chunk_property_handler(p_property, p_chunk_name, p_getter, &t_handler))
        return false;
    
    return OXTWidgetAsBase(self) -> QueryPropertyOfChunk(p_property, p_chunk_name, p_getter, r_type_info);
}

bool OXTWidgetSetPropertyOfChunk(OXTWidgetRef self, OXTNameRef p_property, OXTNameRef p_chunk_name, OXTProperListRef p_path, OXTValueRef p_value)
{
    return OXTWidgetAsBase(self) -> SetPropertyOfChunk(p_property, p_chunk_name, p_path, p_value);
}

bool OXTWidgetGetPropertyOfChunk(OXTWidgetRef self, OXTNameRef p_property, OXTNameRef p_chunk_name, OXTProperListRef p_path, OXTValueRef& r_value)
{
    return OXTWidgetAsBase(self) -> GetPropertyOfChunk(p_property, p_chunk_name, p_path, r_value);
}

bool OXTWidgetOnLoad(OXTWidgetRef self, OXTValueRef p_rep)
{
    return OXTWidgetAsBase(self) -> OnLoad(p_rep);
}

bool OXTWidgetOnSave(OXTWidgetRef self, OXTValueRef& r_rep)
{
    return OXTWidgetAsBase(self) -> OnSave(r_rep);
}

bool OXTWidgetOnOpen(OXTWidgetRef self)
{
    return OXTWidgetAsBase(self) -> OnOpen();
}

bool OXTWidgetOnClose(OXTWidgetRef self)
{
    return OXTWidgetAsBase(self) -> OnClose();
}

bool OXTWidgetOnTimer(OXTWidgetRef self)
{
    return OXTWidgetAsBase(self) -> OnTimer();
}

bool OXTWidgetOnPaint(OXTWidgetRef self, OXTGContextRef p_gcontext)
{
    return OXTWidgetAsBase(self) -> OnPaint(p_gcontext);
}

bool OXTWidgetOnHitTest(OXTWidgetRef self, OXTGPoint p_location, OXTWidgetRef& r_target)
{
    return OXTWidgetAsBase(self) -> OnHitTest(p_location, r_target);
}

bool OXTWidgetOnMouseEnter(OXTWidgetRef self, bool& r_bubble)
{
    return OXTWidgetAsBase(self) -> OnMouseEnter(r_bubble);
}

bool OXTWidgetOnMouseLeave(OXTWidgetRef self, bool& r_bubble)
{
    return OXTWidgetAsBase(self) -> OnMouseLeave(r_bubble);
}

bool OXTWidgetOnMouseMove(OXTWidgetRef self, bool& r_bubble)
{
    return OXTWidgetAsBase(self) -> OnMouseMove(r_bubble);
}

bool OXTWidgetOnMouseDown(OXTWidgetRef self, bool& r_bubble)
{
    return OXTWidgetAsBase(self) -> OnMouseDown(r_bubble);
}

bool OXTWidgetOnMouseUp(OXTWidgetRef self, bool& r_bubble)
{
    return OXTWidgetAsBase(self) -> OnMouseUp(r_bubble);
}

bool OXTWidgetOnMouseCancel(OXTWidgetRef self, bool& r_bubble)
{
    return OXTWidgetAsBase(self) -> OnMouseCancel(r_bubble);
}

bool OXTWidgetOnClick(OXTWidgetRef self, bool& r_bubble)
{
    return OXTWidgetAsBase(self) -> OnClick(r_bubble);
}

bool OXTWidgetOnMouseScroll(OXTWidgetRef self, real32_t p_delta_x, real32_t p_delta_y, bool& r_bubble)
{
    return OXTWidgetAsBase(self) -> OnMouseScroll(p_delta_x, p_delta_y, r_bubble);
}

/* TOUCH MESSAGE METHODS */

bool OXTWidgetHandlesTouchEvents(OXTWidgetRef self)
{
    return OXTWidgetAsBase(self)->HandlesTouchEvents();
}

bool OXTWidgetOnTouchStart(OXTWidgetRef self, bool& r_bubble)
{
    return OXTWidgetAsBase(self)->OnTouchStart(r_bubble);
}

bool OXTWidgetOnTouchMove(OXTWidgetRef self, bool& r_bubble)
{
    return OXTWidgetAsBase(self)->OnTouchMove(r_bubble);
}

bool OXTWidgetOnTouchFinish(OXTWidgetRef self, bool& r_bubble)
{
    return OXTWidgetAsBase(self)->OnTouchFinish(r_bubble);
}

bool OXTWidgetOnTouchCancel(OXTWidgetRef self, bool& r_bubble)
{
    return OXTWidgetAsBase(self)->OnTouchCancel(r_bubble);
}

bool OXTWidgetOnGeometryChanged(OXTWidgetRef self)
{
    return OXTWidgetAsBase(self) -> OnGeometryChanged();
}

bool OXTWidgetOnLayerChanged(OXTWidgetRef self)
{
    return OXTWidgetAsBase(self) -> OnLayerChanged();
}

bool OXTWidgetOnVisibilityChanged(OXTWidgetRef self, bool p_visible)
{
    return OXTWidgetAsBase(self) -> OnVisibilityChanged(p_visible);
}

bool OXTWidgetOnParentPropertyChanged(OXTWidgetRef self)
{
    return OXTWidgetAsBase(self) -> OnParentPropertyChanged();
}

bool OXTWidgetOnToolChanged(OXTWidgetRef self, Tool p_tool)
{
    return OXTWidgetAsBase(self) -> OnToolChanged(p_tool);
}

bool OXTWidgetCopyAnnotation(OXTWidgetRef self, OXTNameRef p_annotation, OXTValueRef& r_value)
{
    return OXTWidgetAsBase(self) -> CopyAnnotation(p_annotation, r_value);
}

bool OXTWidgetSetAnnotation(OXTWidgetRef self, OXTNameRef p_annotation, OXTValueRef p_value)
{
    return OXTWidgetAsBase(self) -> SetAnnotation(p_annotation, p_value);
}

void OXTWidgetRedrawAll(OXTWidgetRef self)
{
    return OXTWidgetAsBase(self) -> RedrawRect(nil);
}

void OXTWidgetTriggerAll(OXTWidgetRef self)
{
    return OXTWidgetAsBase(self) -> TriggerAll();
}

bool OXTWidgetPost(OXTWidgetRef self, OXTNameRef p_event, OXTProperListRef p_args)
{
    return OXTWidgetAsBase(self) -> Post(p_event, p_args);
}

void OXTWidgetScheduleTimerIn(OXTWidgetRef self, double p_timeout)
{
    OXTWidgetAsBase(self) -> ScheduleTimerIn(p_timeout);
}

void OXTWidgetCancelTimer(OXTWidgetRef self)
{
    OXTWidgetAsBase(self) -> CancelTimer();
}

void OXTWidgetCopyChildren(OXTWidgetRef self, OXTProperListRef& r_children)
{
    OXTWidgetAsBase(self) -> CopyChildren(r_children);
}

void OXTWidgetPlaceWidget(OXTWidgetRef self, OXTWidgetRef p_child, OXTWidgetRef p_relative_to, bool p_put_below)
{
    OXTWidgetAsBase(self) -> PlaceWidget(p_child, p_relative_to, p_put_below);
}

void OXTWidgetUnplaceWidget(OXTWidgetRef self,  OXTWidgetRef p_child)
{
    OXTWidgetAsBase(self) -> UnplaceWidget(p_child);
}

OXTGPoint OXTWidgetMapPointToGlobal(OXTWidgetRef self, OXTGPoint p_point)
{
    return OXTWidgetAsBase(self) -> MapPointToGlobal(p_point);
}

OXTGPoint OXTWidgetMapPointFromGlobal(OXTWidgetRef self, OXTGPoint p_point)
{
    return OXTWidgetAsBase(self) -> MapPointFromGlobal(p_point);
}

//////////

bool OXTChildWidgetSetFrame(OXTWidgetRef p_widget, OXTGRectangle p_frame)
{
    return OXTWidgetAsChild(p_widget) -> SetFrame(p_frame);
}

bool OXTChildWidgetSetDisabled(OXTWidgetRef p_widget, bool p_disabled)
{
    return OXTWidgetAsChild(p_widget) -> SetDisabled(p_disabled);
}

////////////////////////////////////////////////////////////////////////////////

OXTWidgetChild *OXTWidgetAsChild(OXTWidgetRef self)
{
    OXTWidgetBase *t_base;
    t_base = (OXTWidgetBase *)OXTValueGetExtraBytesPtr(self);
    OXTAssert(!t_base -> IsRoot());
    return static_cast<OXTWidgetChild *>(t_base);
}

////////////////////////////////////////////////////////////////////////////////
