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

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "inputstate.h"
#include "stack.h"

////////////////////////////////////////////////////////////////////////////////

struct OXTInputState
{
	OXTStackHandle mouse_stack;
	int2 mouse_x = 0;
	int2 mouse_y = 0;

	OXTStackHandle click_stack;
	int2 click_x = 0;
	int2 click_y = 0;
	bool triple_click = false;
	uint32_t script_click = 0;

	uint2 buttons = 0;
	uint2 modifiers = 0;
	bool dragging = false;

	uint4 event_time = 0;
};

static OXTInputState s_input;

void OXTInputInitialize(void)
{
	s_input = OXTInputState();
}

////////////////////////////////////////////////////////////////////////////////

OXTStack *OXTInputGetMouseStack(void)
{
	return s_input . mouse_stack . IsValid() ? s_input . mouse_stack . Get() : nil;
}

void OXTInputSetMouseStack(OXTStack *p_stack)
{
	s_input . mouse_stack = p_stack;
}

int2 OXTInputGetMouseX(void)
{
	return s_input . mouse_x;
}

int2 OXTInputGetMouseY(void)
{
	return s_input . mouse_y;
}

void OXTInputSetMouseLoc(int2 p_x, int2 p_y)
{
	s_input . mouse_x = p_x;
	s_input . mouse_y = p_y;
}

OXTStack *OXTInputGetClickStack(void)
{
	return s_input . click_stack . IsValid() ? s_input . click_stack . Get() : nil;
}

void OXTInputSetClickStack(OXTStack *p_stack)
{
	s_input . click_stack = p_stack;
}

int2 OXTInputGetClickX(void)
{
	return s_input . click_x;
}

int2 OXTInputGetClickY(void)
{
	return s_input . click_y;
}

void OXTInputSetClickLoc(int2 p_x, int2 p_y)
{
	s_input . click_x = p_x;
	s_input . click_y = p_y;
}

bool OXTInputIsTripleClick(void)
{
	return s_input . triple_click;
}

void OXTInputSetTripleClick(bool p_triple)
{
	s_input . triple_click = p_triple;
}

uint32_t OXTInputGetScriptClick(void)
{
	return s_input . script_click;
}

OXTInputPress::OXTInputPress(OXTInputPresser p_presser)
	: m_outer_click(s_input . script_click)
{
	static uint32_t s_script_clicks = 0;
	s_input . script_click = p_presser == kOXTInputPresserScript ? ++s_script_clicks : 0;
}

OXTInputPress::~OXTInputPress(void)
{
	s_input . script_click = m_outer_click;
}

////////////////////////////////////////////////////////////////////////////////

uint2 OXTInputGetButtons(void)
{
	return s_input . buttons;
}

void OXTInputSetButtons(uint2 p_buttons)
{
	s_input . buttons = p_buttons;
}

void OXTInputAddButtons(uint2 p_buttons)
{
	s_input . buttons |= p_buttons;
}

void OXTInputRemoveButtons(uint2 p_buttons)
{
	s_input . buttons &= ~p_buttons;
}

uint2 OXTInputGetModifiers(void)
{
	return s_input . modifiers;
}

void OXTInputSetModifiers(uint2 p_modifiers)
{
	s_input . modifiers = p_modifiers;
}

bool OXTInputIsDragging(void)
{
	return s_input . dragging;
}

void OXTInputSetDragging(bool p_dragging)
{
	s_input . dragging = p_dragging;
}

////////////////////////////////////////////////////////////////////////////////

uint4 OXTInputGetEventTime(void)
{
	return s_input . event_time;
}

void OXTInputSetEventTime(uint4 p_time)
{
	s_input . event_time = p_time;
}
