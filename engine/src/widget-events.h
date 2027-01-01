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

#ifndef __OXT_WIDGET_EVENTS__
#define __OXT_WIDGET_EVENTS__

#include "widget.h"
#include "eventqueue.h"

class OXTWidgetEventManager;

// What tells the widgets of the mouse, the keys and all else that happens to them. It is there
// from the start of the engine, before any widget, to its end.
OXTWidgetEventManager *OXTWidgetGetEventManager(void);

void OXTWidgetEventsInitialize(void);
void OXTWidgetEventsFinalize(void);

enum OXTWidgetEventTriggerType
{
    kOXTWidgetEventTriggerTargetOnly,
    kOXTWidgetEventTriggerTargetFirst,
    kOXTWidgetEventTriggerTargetLast,
};

class OXTWidgetEventManager
{
public:
    
    OXTWidgetEventManager();
    
    // OXTWidget re-directs all events to these functions
    void event_open(OXTWidget*);
    void event_close(OXTWidget*);
    void event_kfocus(OXTWidget*);
    void event_kunfocus(OXTWidget*);
    Boolean event_kdown(OXTWidget*, OXTStringRef p_key_string, KeySym p_key);
    Boolean event_kup(OXTWidget*, OXTStringRef p_key_string, KeySym p_key);
    Boolean event_mdown(OXTWidget*, uint2 p_which);
    Boolean event_mup(OXTWidget*, uint2 p_which, bool p_release);
    Boolean event_mfocus(OXTWidget*, int2 p_x, int2 p_y);
    void event_munfocus(OXTWidget*);
    Boolean event_doubledown(OXTWidget*, uint2 p_which);
    Boolean event_doubleup(OXTWidget*, uint2 p_which);
    void event_timer(OXTWidget*, OXTNameRef p_message, OXTParameter *p_parameters);
    void event_setrect(OXTWidget*, const OXTRectangle& p_rectangle);
    void event_recompute(OXTWidget*);
    void event_paint(OXTWidget*, OXTGContextRef);
    
    OXTObject *event_hittest(OXTWidget*, int32_t x, int32_t y);
    void event_toolchanged(OXTWidget*, Tool);
    void event_layerchanged(OXTWidget*);
    void event_visibilitychanged(OXTWidget*, bool);
    
    // Non-OXTControl event for handling touches
    bool event_touch(OXTWidget*, uint32_t p_id, OXTEventTouchPhase, int2 p_x, int2 p_y);
    void event_cancel_touches(OXTWidgetRef widget);

    // OXT-Beyond: the mouse and the fingers that a widget has are its no more
    void event_cancel_all(void);
    
    // (Child) Widget appear / disappear notifications (used to ensure the widget
    // event manager syncs events and internal state appropriately).
    void widget_appearing(OXTWidgetRef widget);
    void widget_disappearing(OXTWidgetRef widget);
    
    OXTWidgetRef GetTargetWidget(void) const;
    OXTWidgetRef SetTargetWidget(OXTWidgetRef target);
    
    // Returns the synchronous mouse/click coordinates
    void GetSynchronousMousePosition(coord_t& r_x, coord_t& r_y) const;
    void GetSynchronousClickPosition(coord_t& r_x, coord_t& r_y) const;
    void GetSynchronousClickButton(unsigned int& r_button) const;
    void GetSynchronousClickCount(unsigned int& r_count) const;
    
    // Returns the asynchronous ("current") mouse/click coordinates
    void GetAsynchronousMousePosition(coord_t& r_x, coord_t& r_y) const;
    void GetAsynchronousClickPosition(coord_t& r_x, coord_t& r_y) const;
    
    // Returns touch state
    uindex_t GetTouchCount(void);
    bool GetActiveTouch(integer_t& r_index);
    bool GetTouchPosition(integer_t p_index, OXTPoint& r_point);
    bool GetTouchIDs(OXTProperListRef& r_touch_ids);
    
private:
    void TriggerEvent(OXTWidgetRef widget, OXTWidgetEventTriggerType type, OXTNameRef event);
    
    // State of the input devices at the last point an event was received
    coord_t     m_mouse_x, m_mouse_y;
    coord_t     m_click_x, m_click_y;
    uint32_t    m_click_time;
    uinteger_t  m_click_count;
    uinteger_t  m_click_button;
    uinteger_t  m_mouse_buttons;
    OXTWidgetRef m_mouse_focus;
    OXTWidgetRef m_mouse_grab;
    
    uinteger_t  m_keycode;
    uinteger_t  m_modifiers;
    OXTStringRef m_keystring;
    OXTWidgetRef  m_keyboard_focus;
    
    OXTWidgetRef m_drag_target;
    
    OXTWidgetRef m_target;
    
    // Parameters for controlling double-click time and position deltas
    uint32_t    m_doubleclick_time;
    coord_t     m_doubleclick_distance;
    
    // When set to true, widget-bound state (mouse focus etc.) will be recomputed
    // after the current event has finished.
    bool        m_check_mouse_focus : 1;

    // OXT-Beyond: event_cancel_all() is telling the widgets
    bool        m_cancelling : 1;
    
    // State for touch events
    struct OXTWidgetTouchEvent;
    OXTAutoArray<OXTWidgetTouchEvent> m_touches;
    uindex_t m_touch_count;
    uindex_t m_touch_sequence;
    OXTWidgetRef m_touched_widget;
    uindex_t m_touch_id;
    
    // Common functions for mouse gesture processing
    OXTWidgetRef hitTest(OXTWidgetRef, coord_t x, coord_t y);
    void mouseMove(OXTWidgetRef);
    void mouseEnter(OXTWidgetRef);
    void mouseLeave(OXTWidgetRef);
    bool mouseDown(OXTWidgetRef, uinteger_t p_which);
    bool mouseUp(OXTWidgetRef, uinteger_t p_which);
    void mouseClick(OXTWidgetRef, uinteger_t p_which);
    bool mouseCancel(OXTWidgetRef, uinteger_t p_which);
    bool mouseScroll(OXTWidgetRef, real32_t p_delta_x, real32_t p_delta_y);
    
    // Common functions for keyboard gesture processing
    bool keyDown(OXTWidgetRef, OXTStringRef, KeySym);
    bool keyUp(OXTWidgetRef, OXTStringRef, KeySym);
    
    // Utility functions for managing touch events
    uinteger_t allocateTouchSlot();
    bool findTouchSlotById(uinteger_t p_id, uinteger_t& r_which);
    bool findTouchSlotByIndex(uinteger_t p_index, uinteger_t& r_which);
    void freeTouchSlot(uinteger_t p_which);
    
    // Indicates whether the given widget is in run mode or not
    bool widgetIsInRunMode(OXTWidget *);
    
    // Bubble an event up from the target. This is used for things such as mouse
    // button presses and key presses. Each target has the ability to allow the
    // message to be bubbled by returning true in their event handlers.
    bool bubbleEvent(OXTWidgetRef target, bool (*action)(OXTWidgetRef, bool&));
    
    // Always bubble an event up from the target. This is used for things such as
    // mouseEnter/Leave events. Each target is called with the event and they do
    // not have a chance to block the bubbling.
    bool alwaysBubbleEvent(OXTWidgetRef target, bool (*action)(OXTWidgetRef, bool&));
    
    // The common implementation of event bubbling.
    bool doBubbleEvent(bool always_bubble, OXTWidgetRef target, bool (*action)(void *context, OXTWidgetRef widget, bool&), void *context);
	
	// A method to check for the problem when mouse_focus is not in-sync with
	// the script object's side of mouse_focus.
	bool check_mouse_focus(OXTWidget *widget, const char *event);
};

#endif // ifndef __OXT_WIDGET_EVENTS__

