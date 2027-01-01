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
#include "toolstate.h"
#include "context.h"

#include "widget-ref.h"
#include "widget-events.h"
#include "native-layer.h"

#include "module-canvas.h"

#include "module-engine.h"

#include "dispatch.h"
#include "graphics_util.h"

////////////////////////////////////////////////////////////////////////////////

bool OXTWidgetThrowNoCurrentWidgetError(void)
{
	return OXTErrorCreateAndThrow(kOXTWidgetNoCurrentWidgetErrorTypeInfo, nil);
}

bool OXTWidgetThrowNotSupportedInChildWidgetError(void)
{
	return OXTErrorCreateAndThrow(kOXTWidgetNoCurrentWidgetErrorTypeInfo, nil);
}

bool OXTWidgetThrowNotAChildOfThisWidgetError(void)
{
	return OXTErrorCreateAndThrow(kOXTWidgetNoCurrentWidgetErrorTypeInfo, nil);
}

bool OXTWidgetEnsureCurrentWidget(void)
{
    if (OXTWidgetGetCurrent() == nil)
        return OXTWidgetThrowNoCurrentWidgetError();
    
    return true;
}

bool OXTWidgetEnsureCurrentWidgetIsRoot(void)
{
    if (!OXTWidgetEnsureCurrentWidget())
        return false;
    
    if (!OXTWidgetIsRoot(OXTWidgetGetCurrent()))
        return OXTWidgetThrowNotSupportedInChildWidgetError();
    
    return true;
}

bool OXTWidgetEnsureCanManipulateWidget(OXTWidgetRef p_other_widget)
{
    OXTWidgetRef t_owner;
    t_owner = OXTWidgetGetOwner(p_other_widget);
    
    if (t_owner != nil &&
        t_owner != OXTWidgetGetCurrent())
        return OXTWidgetThrowNotAChildOfThisWidgetError();
    
    return true;
}

////////////////////////////////////////////////////////////////////////////////

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetExecRedrawAll(void)
{
    if (!OXTWidgetEnsureCurrentWidget())
        return;
    
    OXTWidgetRedrawAll(OXTWidgetGetCurrent());
}

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetExecScheduleTimerIn(double p_after)
{
    if (!OXTWidgetEnsureCurrentWidget())
        return;
    
    OXTWidgetScheduleTimerIn(OXTWidgetGetCurrent(), p_after);
}

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetExecCancelTimer(void)
{
    if (!OXTWidgetEnsureCurrentWidget())
        return;
    
    OXTWidgetCancelTimer(OXTWidgetGetCurrent());
}

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetEvalInEditMode(bool& r_in_edit_mode)
{
    r_in_edit_mode = OXTToolsGetCurrent() != T_BROWSE;
}

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetExecTriggerAll(void)
{
    if (!OXTWidgetEnsureCurrentWidget())
        return;
    
    OXTWidgetTriggerAll(OXTWidgetGetCurrent());
}

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetExecTriggerAllInWidget(OXTWidgetRef p_widget)
{
	OXTWidgetTriggerAll(p_widget);
}

////////////////////////////////////////////////////////////////////////////////

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetGetMyScriptObject(OXTScriptObjectRef& r_script_object)
{
    if (!OXTWidgetEnsureCurrentWidgetIsRoot())
        return;
    
    if (!OXTEngineScriptObjectCreate(OXTWidgetGetHost(OXTWidgetGetCurrent()), 0, r_script_object))
        return;
}

// This should only be called internally when OXTWidgetGetCurrent() is known
// to be a non-root widget.
void OXTWidgetExecPostToParentWithArguments(OXTStringRef p_message, OXTProperListRef p_arguments)
{
    if (!OXTWidgetEnsureCurrentWidget())
        return;
    
    OXTAssert(!OXTWidgetIsRoot(OXTWidgetGetCurrent()));
    
    OXTAutoStringRef t_modified_name;
    if (!OXTStringFormat(&t_modified_name, "On%@", p_message))
        return;
    
    OXTNewAutoNameRef t_message;
    if (!OXTNameCreate(*t_modified_name, &t_message))
        return;
    
    // Note: At the moment 'post' isn't really a post in this case - it calls
    //   the handler immediately.
    OXTWidgetRef t_old_target;
    t_old_target = OXTWidgetGetEventManager() -> SetTargetWidget(OXTWidgetGetCurrent());
    OXTWidgetPost(OXTWidgetGetOwner(OXTWidgetGetCurrent()), *t_message, p_arguments);
    OXTWidgetGetEventManager() -> SetTargetWidget(t_old_target);
}

////////////////////////////////////////////////////////////////////////////////

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetGetMyName(OXTStringRef& r_name)
{
	if (!OXTWidgetEnsureCurrentWidget())
		return;
	
	r_name = OXTValueRetain(OXTNameGetString(OXTWidgetGetHost(OXTWidgetGetCurrent()) -> getname()));
}

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetGetMyBounds(OXTCanvasRectangleRef& r_rect)
{
    if (!OXTWidgetEnsureCurrentWidget())
        return;
    
    OXTGRectangle t_frame;
    t_frame = OXTWidgetGetFrame(OXTWidgetGetCurrent());
    OXTCanvasRectangleCreateWithOXTGRectangle(OXTGRectangleMake(0.0f, 0.0f, t_frame . size . width, t_frame . size . height), r_rect);
}

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetGetMyWidth(OXTNumberRef& r_width)
{
    if (!OXTWidgetEnsureCurrentWidget())
        return;
    
    OXTNumberCreateWithReal(OXTWidgetGetFrame(OXTWidgetGetCurrent()) . size . width, r_width);
}

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetGetMyHeight(OXTNumberRef& r_height)
{
    if (!OXTWidgetEnsureCurrentWidget())
        return;
    
    OXTNumberCreateWithReal(OXTWidgetGetFrame(OXTWidgetGetCurrent()) . size . height, r_height);
}

// AL-2015-08-27: [[ Bug 15773 ]] Reinstate OXTWidgetGetMyRectangle
extern "C" OXT_DLLEXPORT_DEF void OXTWidgetGetMyRectangle(OXTCanvasRectangleRef& r_rect)
{
    if (!OXTWidgetEnsureCurrentWidget())
        return;
    
    OXTCanvasRectangleCreateWithOXTGRectangle(OXTWidgetGetFrame(OXTWidgetGetCurrent()), r_rect);
}

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetGetMyFont(OXTCanvasFontRef& r_canvas_font)
{
    if (!OXTWidgetEnsureCurrentWidget())
        return;
    
    OXTAutoCustomPointer<struct OXTFont, OXTFontRelease> t_font;
    if (!OXTWidgetCopyFont(OXTWidgetGetCurrent(), &t_font))
        return;
    
    if (!OXTCanvasFontCreateWithOXTFont(*t_font, r_canvas_font))
        return;
}

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetGetMyEnabled(bool& r_enabled)
{
    if (!OXTWidgetEnsureCurrentWidget())
        return;
    
    r_enabled = !OXTWidgetGetDisabled(OXTWidgetGetCurrent());
}

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetGetMyDisabled(bool& r_disabled)
{
    if (!OXTWidgetEnsureCurrentWidget())
        return;
    
    r_disabled = OXTWidgetGetDisabled(OXTWidgetGetCurrent());
}

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetGetMyPaint(uinteger_t p_type, OXTCanvasPaintRef& r_paint)
{
    if (!OXTWidgetEnsureCurrentWidget())
        return;
    
    OXTWidget *t_host;
    t_host = OXTWidgetGetHost(OXTWidgetGetCurrent());
    
    // If getforecolor() returns true then we have a solid color.
    OXTColor t_color;
    OXTPatternRef t_pattern = nil;
    int2 x, y;
    if (t_host -> getforecolor((uint2)p_type,
                               False,
                               False,
                               t_color,
                               t_pattern,
                               x, y,
                               CONTEXT_TYPE_SCREEN,
                               t_host,
                               False))
    {
        OXTAutoValueRefBase<OXTCanvasColorRef> t_canvas_color;
        if (!OXTCanvasColorCreateWithRGBA(t_color . red / 65535.0f,
                                         t_color . green / 65535.0f,
                                         t_color . blue / 65535.0f,
                                         1.0f,
                                         &t_canvas_color))
            return;
        
        OXTCanvasSolidPaintMakeWithColor(*t_canvas_color,
                                        (OXTCanvasSolidPaintRef&)r_paint);
        return;
    }
    
    // If t_pattern is not nil we have a pattern, offset by
    // (x, y).
    if (t_pattern != nil)
    {
        // We have to adjust the x, y offset here as it is in card
        // co-ordinates, but canvas's operate in object co-ordinates.
        OXTAutoValueRefBase<OXTCanvasTransformRef> t_canvas_transform;
        if (!OXTCanvasTransformCreateWithOXTGAffineTransform(OXTGAffineTransformPreTranslate(OXTPatternGetTransform(t_pattern),
                                                                                          x - t_host -> getrect() . x,
                                                                                          y - t_host -> getrect() . y),
                                                           &t_canvas_transform))
            return;
        
        OXTAutoValueRefBase<OXTCanvasImageRef> t_canvas_image;
        if (!OXTCanvasImageCreateWithImageRep(OXTPatternGetSource(t_pattern),
                                             &t_canvas_image))
            return;
        
        OXTCanvasPatternCreateWithImage(*t_canvas_image,
                                       *t_canvas_transform,
                                       (OXTCanvasPatternRef&)r_paint);
        return;
    }

    // In all other cases just return solid black.
    OXTCanvasSolidPaintMakeWithColor(kOXTCanvasColorBlack, (OXTCanvasSolidPaintRef&)r_paint);
}

// OXT-Beyond: whether the widget p_host is drawn in the dark appearance:
// the systemAppearance is dark and what is behind the widget, its owner's
// background as the engine draws it, is dark (as the web's arrows decide
// it: OXTControlArrowIsWhite in control.cpp). A light card in the dark
// appearance, and every card in the light one, give false, so nothing
// drawn in the light appearance changes.
static bool OXTWidgetIsInDarkAppearance(OXTWidget *p_host)
{
    if (OXTscreen == nil || p_host == nil)
        return false;
    
    OXTSystemAppearance t_appearance;
    OXTscreen -> getsystemappearance(t_appearance);
    if (t_appearance != kOXTSystemAppearanceDark)
        return false;
    
    OXTObject *t_back;
    t_back = p_host -> getparent();
    if (t_back == nil || t_back == OXTdispatcher)
        return false;
    
    // (a pattern behind it counts as light)
    OXTColor t_color;
    OXTPatternRef t_pattern = nil;
    int2 t_x, t_y;
    if (!t_back -> getforecolor(DI_BACK, False, False, t_color, t_pattern, t_x, t_y, CONTEXT_TYPE_SCREEN, t_back, False))
        return false;
    
    // Rec. 601 luma, out of 65535
    uint32_t t_luma;
    t_luma = (299 * uint32_t(t_color . red) + 587 * uint32_t(t_color . green) + 114 * uint32_t(t_color . blue)) / 1000;
    return t_luma < 32768;
}

// OXT-Beyond: whether the engine colour p_color is the canvas colour
// p_canvas_color, to the nearest of 255 steps (its alpha aside)
static bool OXTWidgetColorIsCanvasColor(const OXTColor& p_color, OXTCanvasColorRef p_canvas_color)
{
    OXTCanvasFloat t_red, t_green, t_blue;
    OXTCanvasColorGetRed(p_canvas_color, t_red);
    OXTCanvasColorGetGreen(p_canvas_color, t_green);
    OXTCanvasColorGetBlue(p_canvas_color, t_blue);
    const OXTCanvasFloat t_step = 0.5f / 255.0f + 0.0001f;
    return fabs(p_color . red / 65535.0f - t_red) <= t_step &&
           fabs(p_color . green / 65535.0f - t_green) <= t_step &&
           fabs(p_color . blue / 65535.0f - t_blue) <= t_step;
}

// OXT-Beyond: the widget's paint p_type, as 'my ... paint' gives it
// (OXTWidgetGetMyPaint), except that in the dark appearance a colour of the
// widget's own that is still p_light, the light default the widget gives
// it (its metadata's default, which the IDE sets on a new widget), is drawn
// as p_dark. So a widget whose colours nobody set by hand follows light
// and dark, and a colour set by hand to anything else stays as it is
// (seth's choice 2A of 2026-10-31; bwmilby, openxtalk.org p=25665,
// p=25680). A colour the widget inherits is the appearance's already. The
// widget's properties read what they did; in the light appearance it is
// drawn as before.
extern "C" OXT_DLLEXPORT_DEF void OXTWidgetGetMyPaintForAppearance(uinteger_t p_type, OXTCanvasColorRef p_light, OXTCanvasColorRef p_dark, OXTCanvasPaintRef& r_paint)
{
    if (!OXTWidgetEnsureCurrentWidget())
        return;
    
    OXTWidget *t_host;
    t_host = OXTWidgetGetHost(OXTWidgetGetCurrent());
    
    uint2 t_index;
    if (t_host != nil && t_host -> getcindex((uint2)p_type, t_index) && OXTWidgetIsInDarkAppearance(t_host))
    {
        OXTColor t_color;
        OXTPatternRef t_pattern = nil;
        int2 x, y;
        if (t_host -> getforecolor((uint2)p_type, False, False, t_color, t_pattern, x, y, CONTEXT_TYPE_SCREEN, t_host, False) &&
            OXTWidgetColorIsCanvasColor(t_color, p_light))
        {
            OXTCanvasSolidPaintMakeWithColor(p_dark, (OXTCanvasSolidPaintRef&)r_paint);
            return;
        }
    }
    
    OXTWidgetGetMyPaint(p_type, r_paint);
}

// OXT-Beyond: whether the current widget is drawn in the dark appearance,
// as OXTWidgetGetMyPaintForAppearance decides it (OXTWidgetIsInDarkAppearance:
// the systemAppearance is dark and the card behind the widget is drawn
// dark). For a widget with no colour properties of its own, whose colours
// are its source's, to pick its dark ones by; false in the light
// appearance, so nothing drawn there changes (the SVG icon picker; bwmilby,
// openxtalk.org p=26194).
extern "C" OXT_DLLEXPORT_DEF void OXTWidgetGetMyAppearanceIsDark(bool& r_dark)
{
    r_dark = false;
    if (!OXTWidgetEnsureCurrentWidget())
        return;
    
    r_dark = OXTWidgetIsInDarkAppearance(OXTWidgetGetHost(OXTWidgetGetCurrent()));
}

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetGetMyPixelScale(OXTCanvasFloat& r_pixel_scale)
{
    if (!OXTWidgetEnsureCurrentWidget())
        return;
    
    r_pixel_scale = OXTWidgetGetHost(OXTWidgetGetCurrent())->getstack()->view_getbackingscale();
}

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetGetMousePosition(bool p_current, OXTCanvasPointRef& r_point)
{
    if (!OXTWidgetEnsureCurrentWidget())
        return;
    
    // TODO - coordinate transform
    
    coord_t t_x, t_y;
    if (p_current)
        OXTWidgetGetEventManager()->GetAsynchronousMousePosition(t_x, t_y);
    else
        OXTWidgetGetEventManager()->GetSynchronousMousePosition(t_x, t_y);
    
    OXTGPoint t_gpoint;
    t_gpoint = OXTGPointMake(t_x, t_y);
    /* UNCHECKED */ OXTCanvasPointCreateWithOXTGPoint(OXTWidgetMapPointFromGlobal(OXTWidgetGetCurrent(), t_gpoint), r_point);
}

////////////////////////////////////////////////////////////////////////////////

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetGetClickPosition(bool p_current, OXTCanvasPointRef& r_point)
{
    if (!OXTWidgetEnsureCurrentWidget())
        return;
    
    // TODO - coordinate transforms
    
    coord_t t_x, t_y;
    if (p_current)
        OXTWidgetGetEventManager()->GetAsynchronousClickPosition(t_x, t_y);
    else
        OXTWidgetGetEventManager()->GetSynchronousClickPosition(t_x, t_y);
    
    OXTGPoint t_gpoint;
    t_gpoint = OXTGPointMake(t_x, t_y);
    /* UNCHECKED */ OXTCanvasPointCreateWithOXTGPoint(OXTWidgetMapPointFromGlobal(OXTWidgetGetCurrent(), t_gpoint), r_point);
}

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetGetClickButton(bool p_current, unsigned int& r_button)
{
    if (!OXTWidgetEnsureCurrentWidget())
        return;
    
    // TODO: Implement asynchronous version.
    if (!p_current)
        OXTWidgetGetEventManager() -> GetSynchronousClickButton(r_button);
    else
        OXTErrorThrowGeneric(OXTSTR("'the current click button' is not implemented yet"));
}

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetGetClickCount(bool p_current, unsigned int& r_count)
{
    if (!OXTWidgetEnsureCurrentWidget())
        return;
    
    // TODO: Implement asynchronous version.
    if (!p_current)
        OXTWidgetGetEventManager() -> GetSynchronousClickCount(r_count);
    else
        OXTErrorThrowGeneric(OXTSTR("'the current click count' is not implemented yet"));
}

////////////////////////////////////////////////////////////////////////////////

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetGetTouchId(OXTValueRef& r_id)
{
    if (!OXTWidgetEnsureCurrentWidget())
        return;
    
    integer_t t_id;
    if (!OXTWidgetGetEventManager()->GetActiveTouch(t_id))
    {
        r_id = OXTValueRetain(kOXTNull);
        return;
    }
    
    OXTNumberCreateWithInteger(t_id, (OXTNumberRef&)r_id);
}

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetGetTouchPosition(OXTValueRef& r_point)
{
    if (!OXTWidgetEnsureCurrentWidget())
        return;
    
    integer_t t_id;
    OXTPoint t_position;
    if (!OXTWidgetGetEventManager()->GetActiveTouch(t_id) ||
        !OXTWidgetGetEventManager()->GetTouchPosition(t_id, t_position))
    {
        r_point = OXTValueRetain(kOXTNull);
        return;
    }

    /* UNCHECKED */ OXTCanvasPointCreateWithOXTGPoint(OXTWidgetMapPointFromGlobal(OXTWidgetGetCurrent(), OXTPointToOXTGPoint(t_position)), (OXTCanvasPointRef&)r_point);
}

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetGetNumberOfTouches(uinteger_t& r_count)
{
    if (!OXTWidgetEnsureCurrentWidget())
        return;
    
    r_count = OXTWidgetGetEventManager()->GetTouchCount();
}

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetGetPositionOfTouch(integer_t p_id, OXTValueRef& r_point)
{
    if (!OXTWidgetEnsureCurrentWidget())
        return;
    
    OXTPoint t_position;
    if (!OXTWidgetGetEventManager()->GetTouchPosition(p_id, t_position))
    {
        r_point = OXTValueRetain(kOXTNull);
        return;
    }
    
    /* UNCHECKED */ OXTCanvasPointCreateWithOXTGPoint(OXTWidgetMapPointFromGlobal(OXTWidgetGetCurrent(), OXTPointToOXTGPoint(t_position)), (OXTCanvasPointRef&)r_point);
}

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetGetTouchIDs(OXTValueRef& r_touch_ids)
{
    if (!OXTWidgetEnsureCurrentWidget())
        return;
    
    OXTAutoProperListRef t_touch_ids;
    if (!OXTWidgetGetEventManager()->GetTouchIDs(&t_touch_ids) ||
        OXTProperListIsEmpty(*t_touch_ids))
    {
        r_touch_ids = OXTValueRetain(kOXTNull);
        return;
    }
    
    r_touch_ids = t_touch_ids.Take();
}

////////////////////////////////////////////////////////////////////////////////

typedef struct __OXTPressedState* OXTPressedStateRef;
OXTTypeInfoRef kOXTPressedState;

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetGetMouseButtonState(uinteger_t p_index, OXTPressedStateRef r_state)
{
    if (!OXTWidgetEnsureCurrentWidget())
        return;
    
    // TODO: implement
    OXTAssert(false);
}

////////////////////////////////////////////////////////////////////////////////

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetEvalThisWidget(OXTWidgetRef& r_widget)
{
	if (!OXTWidgetEnsureCurrentWidget())
		return;
	
	r_widget = OXTValueRetain(OXTWidgetGetCurrent());
}

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetEvalTheTarget(OXTWidgetRef& r_widget)
{
    if (!OXTWidgetEnsureCurrentWidget())
        return;
    
    OXTWidgetRef t_target;
    t_target = OXTWidgetGetEventManager() -> GetTargetWidget();
    if (t_target != nil)
        OXTValueRetain(t_target);
    r_widget = t_target;
}

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetEvalMyChildren(OXTProperListRef& r_children)
{
    if (!OXTWidgetEnsureCurrentWidget())
        return;
    
    OXTWidgetCopyChildren(OXTWidgetGetCurrent(), r_children);
}

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetEvalANewWidget(OXTStringRef p_kind, OXTWidgetRef& r_widget)
{
    OXTNewAutoNameRef t_kind;
    if (!OXTNameCreate(p_kind, &t_kind))
        return;
    OXTWidgetCreateChild(*t_kind, r_widget);
}

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetExecPlaceWidget(OXTWidgetRef p_widget)
{
    if (!OXTWidgetEnsureCurrentWidget())
        return;
    
    OXTWidgetPlaceWidget(OXTWidgetGetCurrent(), p_widget, nil, false);
}

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetExecPlaceWidgetAt(OXTWidgetRef p_widget, bool p_at_bottom)
{
    if (!OXTWidgetEnsureCurrentWidget())
        return;
    
    OXTWidgetPlaceWidget(OXTWidgetGetCurrent(), p_widget, nil, p_at_bottom);
}

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetExecPlaceWidgetRelative(OXTWidgetRef p_widget, bool p_is_below, OXTWidgetRef p_other_widget)
{
    if (!OXTWidgetEnsureCurrentWidget())
        return;
    
    OXTWidgetPlaceWidget(OXTWidgetGetCurrent(), p_widget, p_other_widget, p_is_below);
}

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetExecUnplaceWidget(OXTWidgetRef p_widget)
{
    if (!OXTWidgetEnsureCurrentWidget())
        return;
    
    OXTWidgetUnplaceWidget(OXTWidgetGetCurrent(), p_widget);
}

//////////

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetGetPropertyOfWidget(OXTStringRef p_property, OXTWidgetRef p_widget, OXTValueRef& r_value)
{
    if (!OXTWidgetEnsureCanManipulateWidget(p_widget))
        return;
    
    OXTNewAutoNameRef t_property;
    if (!OXTNameCreate(p_property, &t_property))
        return;
    
    OXTWidgetGetProperty(p_widget, *t_property, r_value);
}

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetSetPropertyOfWidget(OXTValueRef p_value, OXTStringRef p_property, OXTWidgetRef p_widget)
{
    if (!OXTWidgetEnsureCanManipulateWidget(p_widget))
        return;
    
    OXTNewAutoNameRef t_property;
    if (!OXTNameCreate(p_property, &t_property))
        return;
    
    OXTWidgetSetProperty(p_widget, *t_property, p_value);
}

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetGetRectangleOfWidget(OXTWidgetRef p_widget, OXTCanvasRectangleRef& r_value)
{
    if (!OXTWidgetEnsureCanManipulateWidget(p_widget))
        return;
    
    OXTCanvasRectangleCreateWithOXTGRectangle(OXTWidgetGetFrame(p_widget), r_value);
}

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetSetRectangleOfWidget(OXTCanvasRectangleRef p_rect, OXTWidgetRef p_widget)
{
    if (!OXTWidgetEnsureCanManipulateWidget(p_widget))
        return;
    
    OXTGRectangle t_frame;
    OXTCanvasRectangleGetOXTGRectangle(p_rect, t_frame);
    OXTChildWidgetSetFrame(p_widget, t_frame);
}

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetGetWidthOfWidget(OXTWidgetRef p_widget, OXTCanvasFloat& r_width)
{
    if (!OXTWidgetEnsureCanManipulateWidget(p_widget))
        return;
    
    r_width = OXTWidgetGetFrame(p_widget) . size . width;
}

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetSetWidthOfWidget(OXTCanvasFloat p_width, OXTWidgetRef p_widget)
{
    if (!OXTWidgetEnsureCanManipulateWidget(p_widget))
        return;
    
    OXTGRectangle t_frame;
    t_frame = OXTWidgetGetFrame(p_widget);
    t_frame . origin . x = t_frame . origin . x + t_frame . size . width / 2.0f - p_width / 2.0f;
    t_frame . size . width = p_width;
    OXTChildWidgetSetFrame(p_widget, t_frame);
}

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetGetHeightOfWidget(OXTWidgetRef p_widget, OXTCanvasFloat& r_height)
{
    if (!OXTWidgetEnsureCanManipulateWidget(p_widget))
        return;
    
    r_height = OXTWidgetGetFrame(p_widget) . size . height;
}

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetSetHeightOfWidget(OXTCanvasFloat p_height, OXTWidgetRef p_widget)
{
    if (!OXTWidgetEnsureCanManipulateWidget(p_widget))
        return;
    
    OXTGRectangle t_frame;
    t_frame = OXTWidgetGetFrame(p_widget);
    t_frame . origin . x = t_frame . origin . y + t_frame . size . height / 2.0f - p_height / 2.0f;
    t_frame . size . height = p_height;
    OXTChildWidgetSetFrame(p_widget, t_frame);
}

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetGetLocationOfWidget(OXTWidgetRef p_widget, OXTCanvasPointRef& r_location)
{
    if (!OXTWidgetEnsureCanManipulateWidget(p_widget))
        return;
    
    OXTCanvasPointCreateWithOXTGPoint(OXTGRectangleGetCenter(OXTWidgetGetFrame(p_widget)), r_location);
}

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetSetLocationOfWidget(OXTCanvasPointRef p_location, OXTWidgetRef p_widget)
{
    if (!OXTWidgetEnsureCanManipulateWidget(p_widget))
        return;
    
    OXTGPoint t_location;
    OXTCanvasPointGetOXTGPoint(p_location, t_location);
    
    OXTGRectangle t_frame;
    t_frame = OXTWidgetGetFrame(p_widget);
    t_frame . origin . x = t_location . x - t_frame . size . width / 2.0f;
    t_frame . origin . y = t_location . y - t_frame . size . height / 2.0f;
    OXTChildWidgetSetFrame(p_widget, t_frame);
}

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetGetEnabledOfWidget(OXTWidgetRef p_widget, bool& r_enabled)
{
    if (!OXTWidgetEnsureCanManipulateWidget(p_widget))
        return;
    
    r_enabled = !OXTWidgetGetDisabled(p_widget);
}

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetSetEnabledOfWidget(bool p_enabled, OXTWidgetRef p_widget)
{
    if (!OXTWidgetEnsureCanManipulateWidget(p_widget))
        return;
    
    OXTChildWidgetSetDisabled(p_widget, !p_enabled);
}

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetGetDisabledOfWidget(OXTWidgetRef p_widget, bool& r_disabled)
{
    if (!OXTWidgetEnsureCanManipulateWidget(p_widget))
        return;
    
    r_disabled = OXTWidgetGetDisabled(p_widget);
}

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetSetDisabledOfWidget(bool p_disabled, OXTWidgetRef p_widget)
{
    if (!OXTWidgetEnsureCanManipulateWidget(p_widget))
        return;
    
    OXTChildWidgetSetDisabled(p_widget, p_disabled);
}

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetGetAnnotationOfWidget(OXTStringRef p_annotation, OXTWidgetRef p_widget, OXTValueRef& r_value)
{
    if (!OXTWidgetEnsureCanManipulateWidget(p_widget))
        return;
    
    OXTNewAutoNameRef t_annotation;
    if (!OXTNameCreate(p_annotation, &t_annotation))
        return;
    
    OXTWidgetCopyAnnotation(p_widget, *t_annotation, r_value);
}

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetSetAnnotationOfWidget(OXTValueRef p_value, OXTStringRef p_annotation, OXTWidgetRef p_widget)
{
    if (!OXTWidgetEnsureCanManipulateWidget(p_widget))
        return;
    
    OXTNewAutoNameRef t_annotation;
    if (!OXTNameCreate(p_annotation, &t_annotation))
        return;
    
    OXTWidgetSetAnnotation(p_widget, *t_annotation, p_value);
}

////////////////////////////////////////////////////////////////////////////////

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetEvalIsPointWithinRect(OXTCanvasPointRef p_point, OXTCanvasRectangleRef p_rect, bool& r_within)
{
    OXTGPoint t_p;
    OXTGRectangle t_r;
    OXTCanvasPointGetOXTGPoint(p_point, t_p);
    OXTCanvasRectangleGetOXTGRectangle(p_rect, t_r);
    
    r_within = (t_r.origin.x <= t_p.x && t_p.x < t_r.origin.x+t_r.size.width)
    && (t_r.origin.y <= t_p.y && t_p.y < t_r.origin.y+t_r.size.height);
}

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetEvalIsPointNotWithinRect(OXTCanvasPointRef p_point, OXTCanvasRectangleRef p_rect, bool& r_not_within)
{
    bool t_within;
    OXTWidgetEvalIsPointWithinRect(p_point, p_rect, t_within);
    r_not_within = !t_within;
}

////////////////////////////////////////////////////////////////////////////////

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetGetNativeLayerOfWidget(OXTWidgetRef p_widget, void *&r_native_layer)
{
	if (!OXTWidgetEnsureCanManipulateWidget(p_widget))
		return;
	
	/* UNCHECKED */
	OXTWidgetGetHost(p_widget)->GetNativeView(r_native_layer);
}

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetSetNativeLayerOfWidget(void *p_native_layer, OXTWidgetRef p_widget)
{
	if (!OXTWidgetEnsureCanManipulateWidget(p_widget))
		return;
	
	/* UNCHECKED */
	OXTWidgetGetHost(p_widget)->SetNativeView(p_native_layer);
}

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetGetNativeLayerCanRenderToContext(OXTWidgetRef p_widget, bool &r_can_render)
{
	if (!OXTWidgetEnsureCanManipulateWidget(p_widget))
		return;
	
	if (OXTWidgetGetHost(p_widget)->getNativeLayer() == nil)
	{
		// TODO - throw error: no native layer
		return;
	}
	
	r_can_render = OXTWidgetGetHost(p_widget)->getNativeLayer()->GetCanRenderToContext();
}

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetSetNativeLayerCanRenderToContext(bool p_can_render, OXTWidgetRef p_widget)
{
	if (!OXTWidgetEnsureCanManipulateWidget(p_widget))
		return;
	
	if (OXTWidgetGetHost(p_widget)->getNativeLayer() == nil)
	{
		// TODO - throw error: no native layer
		return;
	}
	
	OXTWidgetGetHost(p_widget)->getNativeLayer()->SetCanRenderToContext(p_can_render);
}

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetGetStackNativeViewOfWidget(OXTWidgetRef p_widget, void *&r_native_view)
{
	if (!OXTWidgetEnsureCanManipulateWidget(p_widget))
		return;
	
	/* UNCHECKED */
	r_native_view = OXTscreen->GetNativeWindowHandle(OXTWidgetGetHost(p_widget)->getw());
}

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetGetStackNativeDisplayOfWidget(OXTWidgetRef p_widget, void *&r_display)
{
	if (!OXTWidgetEnsureCanManipulateWidget(p_widget))
		return;
	
	/* UNCHECKED */
	if (!OXTscreen->platform_get_display_handle(r_display))
	{
		// TODO - throw error
		return;
	}
}

//////////

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetGetMyNativeLayer(void *&r_native_layer)
{
	if (!OXTWidgetEnsureCurrentWidget())
		return;
	
	OXTWidgetGetNativeLayerOfWidget(OXTWidgetGetCurrent(), r_native_layer);
}

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetSetMyNativeLayer(void *p_native_layer)
{
	if (!OXTWidgetEnsureCurrentWidget())
		return;
	
	OXTWidgetSetNativeLayerOfWidget(p_native_layer, OXTWidgetGetCurrent());
}

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetGetMyNativeLayerCanRenderToContext(bool &r_can_render)
{
	if (!OXTWidgetEnsureCurrentWidget())
		return;
	
	OXTWidgetGetNativeLayerCanRenderToContext(OXTWidgetGetCurrent(), r_can_render);
}

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetSetMyNativeLayerCanRenderToContext(bool p_can_render)
{
	if (!OXTWidgetEnsureCurrentWidget())
		return;
	
	OXTWidgetSetNativeLayerCanRenderToContext(p_can_render, OXTWidgetGetCurrent());
}

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetGetMyStackNativeView(void *&r_view)
{
	if (!OXTWidgetEnsureCurrentWidget())
		return;
	
	OXTWidgetGetStackNativeViewOfWidget(OXTWidgetGetCurrent(), r_view);
}

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetGetMyStackNativeDisplay(void *&r_display)
{
	if (!OXTWidgetEnsureCurrentWidget())
		return;
	
	OXTWidgetGetStackNativeDisplayOfWidget(OXTWidgetGetCurrent(), r_display);
}

////////////////////////////////////////////////////////////////////////////////

static void __OXTWidgetDestroy(OXTValueRef p_value)
{
    OXTWidgetBase *t_widget;
    t_widget = (OXTWidgetBase *)OXTValueGetExtraBytesPtr(p_value);
    t_widget -> Destroy();
    t_widget -> ~OXTWidgetBase();
}

static bool __OXTWidgetCopy(OXTValueRef p_value, bool p_release, OXTValueRef& r_new_value)
{
    if (p_release)
        r_new_value = p_value;
    else
        r_new_value = OXTValueRetain(p_value);
    
    return true;
}

static bool __OXTWidgetEqual(OXTValueRef p_left, OXTValueRef p_right)
{
    if (p_left != p_right)
        return false;
    return true;
}

static hash_t __OXTWidgetHash(OXTValueRef p_value)
{
    return OXTHashPointer(p_value);
}

static bool __OXTWidgetDescribe(OXTValueRef p_value, OXTStringRef& r_desc)
{
    return OXTStringFormat(r_desc, "<widget>");
}

static OXTValueCustomCallbacks kOXTWidgetCustomValueCallbacks =
{
    false,
    __OXTWidgetDestroy,
    __OXTWidgetCopy,
    __OXTWidgetEqual,
    __OXTWidgetHash,
    __OXTWidgetDescribe,
    nil,
    nil,
};

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTWidgetNoCurrentWidgetErrorTypeInfo = nil;
OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTWidgetSizeFormatErrorTypeInfo = nil;
OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTWidgetTypeInfo = nil;

extern "C" OXT_DLLEXPORT_DEF OXTTypeInfoRef OXTWidgetTypeInfo()
{ return kOXTWidgetTypeInfo; }

bool com_livecode_widget_InitializePopups(void);
void com_livecode_widget_FinalizePopups(void);

extern "C" bool com_livecode_widget_Initialize(void)
{
	if (!OXTNamedErrorTypeInfoCreate(OXTNAME("com.livecode.widget.NoCurrentWidgetError"), OXTNAME("widget"), OXTSTR("No current widget."), kOXTWidgetNoCurrentWidgetErrorTypeInfo))
		return false;
	
	if (!OXTNamedErrorTypeInfoCreate(OXTNAME("com.livecode.widget.WidgetSizeFormatError"), OXTNAME("widget"), OXTSTR("Size must be a list of two numbers"), kOXTWidgetSizeFormatErrorTypeInfo))
		return false;
	
    if (!OXTNamedCustomTypeInfoCreate(OXTNAME("com.livecode.widget.Widget"), kOXTNullTypeInfo, &kOXTWidgetCustomValueCallbacks, kOXTWidgetTypeInfo))
        return false;

    com_livecode_widget_InitializePopups();
    
	return true;
}

extern "C" void com_livecode_widget_Finalize(void)
{
    OXTValueRelease(kOXTWidgetTypeInfo);
    kOXTWidgetTypeInfo = nil;
    
	OXTValueRelease(kOXTWidgetNoCurrentWidgetErrorTypeInfo);
	kOXTWidgetNoCurrentWidgetErrorTypeInfo = nil;
	
	OXTValueRelease(kOXTWidgetSizeFormatErrorTypeInfo);
	kOXTWidgetSizeFormatErrorTypeInfo = nil;
    
    com_livecode_widget_FinalizePopups();
}

////////////////////////////////////////////////////////////////////////////////

