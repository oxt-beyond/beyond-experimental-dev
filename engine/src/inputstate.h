/* Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

#ifndef __OXT_INPUT_STATE__
#define __OXT_INPUT_STATE__

// The mouse and the modifier keys as the objects are told of them (inputstate.cpp): which
// stack the mouse is in and where, what was clicked last, the buttons and the keys that are
// down, and when the last event was.
//
// The events of each system say so. The commands click, drag and type do too: they tell the
// objects of a mouse and of keys that are not there, and put back afterwards what was there.
// What the mouse and the keys do at this moment, the screen knows (querymouse, querymods and
// getmouse of OXTUIDC).
//
// All of it is on the thread that scripts run on. A script can close or delete any stack in
// each message that it gets: the stack of the mouse and that of the last click can be nil at
// any time.

////////////////////////////////////////////////////////////////////////////////

void OXTInputInitialize(void);

////////////////////////////////////////////////////////////////////////////////

// The stack that the mouse is in, nil when it is in none, and the place in that stack, in
// the coordinates of its card. The place stays when the mouse leaves the stack.
OXTStack *OXTInputGetMouseStack(void);
void OXTInputSetMouseStack(OXTStack *p_stack);
int2 OXTInputGetMouseX(void);
int2 OXTInputGetMouseY(void);
void OXTInputSetMouseLoc(int2 p_x, int2 p_y);

// The stack that was clicked last, nil when none was or when it is closed since, and the
// place in it (the clickStack and the clickLoc)
OXTStack *OXTInputGetClickStack(void);
void OXTInputSetClickStack(OXTStack *p_stack);
int2 OXTInputGetClickX(void);
int2 OXTInputGetClickY(void);
void OXTInputSetClickLoc(int2 p_x, int2 p_y);

// Whether the last click was the third of a quick three: a field then selects by lines
bool OXTInputIsTripleClick(void);
void OXTInputSetTripleClick(bool p_triple);

// The number of the script's click (the command click) that presses or lets go a button just now,
// 0 when it is the mouse itself. Each click has one of its own. It is a quick one: when the last
// event was says nothing of it.
uint32_t OXTInputGetScriptClick(void);

// Who presses or lets go a button, while that is handled. A handler that hears of a script's click
// can wait for somebody who uses the mouse itself, as in a dialog, and it can click as well.
enum OXTInputPresser
{
	kOXTInputPresserMouse,
	kOXTInputPresserScript
};

class OXTInputPress
{
public:
	explicit OXTInputPress(OXTInputPresser p_presser);
	~OXTInputPress(void);

	OXTInputPress(const OXTInputPress&) = delete;
	OXTInputPress& operator=(const OXTInputPress&) = delete;

private:
	uint32_t m_outer_click;
};

////////////////////////////////////////////////////////////////////////////////

// The buttons of the mouse that are down: 1 for the first, 2 for the second, 4 for the third
// and so on
uint2 OXTInputGetButtons(void);
void OXTInputSetButtons(uint2 p_buttons);
void OXTInputAddButtons(uint2 p_buttons);
void OXTInputRemoveButtons(uint2 p_buttons);

// The modifier keys that are down (MS_SHIFT and those that follow it)
uint2 OXTInputGetModifiers(void);
void OXTInputSetModifiers(uint2 p_modifiers);

// Whether the command drag moves the mouse, which takes a while when there is a dragSpeed.
// What is selected is shown without its handles until then.
bool OXTInputIsDragging(void);
void OXTInputSetDragging(bool p_dragging);

////////////////////////////////////////////////////////////////////////////////

// When the last event was, in milliseconds by the clock of the system's events
uint4 OXTInputGetEventTime(void);
void OXTInputSetEventTime(uint4 p_time);

////////////////////////////////////////////////////////////////////////////////

#endif
