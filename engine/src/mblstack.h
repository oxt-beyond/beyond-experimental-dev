/* Copyright (C) 2027 OXT-Beyond contributors.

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

#ifndef __OXT_MOBILE_STACK__
#define __OXT_MOBILE_STACK__

#include "stack-window.h"

// The window of a stack on a phone or a tablet: all of the screen, which the stacks share. The
// stack in front draws on it
class OXTMobileStackWindow: public OXTStackWindow
{
public:
	using OXTStackWindow::OXTStackWindow;

	void Make(void) override;
	void Take(OXTStackWindow& x_other) override;

	// Another stack has taken its place on the screen
	void LeaveScreen(void);

	OXTRectangle GetRectWithFrame(OXTGAffineTransform& x_transform) const override;
	void Draw(OXTRegionRef p_region) override;

	// (the system's own: mblandroidstack.cpp)
	OXTRectangle GetRect(void) const override;
	void DrawWith(OXTRegionRef p_region, OXTStackUpdateCallback p_callback, void *p_context) override;
	void PrepareForEffect(const OXTRectangle& p_rect) override;

protected:
	void DoOpen(bool p_override) override;
	void DoClose(void) override;
	void DoRaise(void) override;
	void DoTakeKeyboard(void) override;

private:
	// (in the pixels of the screen)
	void DrawOnScreen(OXTRegionRef p_region);
};

#endif
