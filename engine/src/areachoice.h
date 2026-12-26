/* Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

#ifndef __MC_AREA_CHOICE__
#define __MC_AREA_CHOICE__

#include "sysdefs.h"

// The area of the screen that a user draws with the mouse, for a picture of it: a button
// goes down at one corner and up at the opposite one. (On Linux and Windows. macOS has a
// window for it that draws, mac-snapshot.mm.)
//
// An outline on the screen shows how far it is. It inverts what is there, so inverting it
// once more takes it away, and none is left when this is done.
class MCAreaChoice
{
public:
	virtual ~MCAreaChoice(void) = default;

	void Press(MCPoint p_place);
	void Move(MCPoint p_place);

	// False when the button was down already before this began: it is not for this then
	bool Release(MCPoint p_place);

	// The user, or the system, ends it without an area
	void Cancel(void);

	bool IsDone(void) const
	{
		return m_state == kDone || m_state == kCancelled;
	}

	bool IsCancelled(void) const
	{
		return m_state == kCancelled;
	}

	// From where the button went down to where it came up, both of them in it. A click
	// (less than four pixels in both directions) has a place, but no width and height
	const MCRectangle& GetArea(void) const
	{
		return m_area;
	}

protected:
	virtual void InvertOutline(const MCRectangle& p_area) = 0;

private:
	enum
	{
		kWaiting,
		kDrawing,
		kDone,
		kCancelled
	}
	m_state = kWaiting;

	MCPoint m_start = {0, 0};
	MCRectangle m_area = {0, 0, 0, 0};
};

#endif
