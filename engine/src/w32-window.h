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

#ifndef __OXT_WINDOWS_WINDOW__
#define __OXT_WINDOWS_WINDOW__

#include "dskstack.h"

// The window of a stack on Windows (w32-window.cpp; what is drawn into it is in w32stack.cpp).
//
// Most windows are painted when Windows says so (WM_PAINT). One whose shape has soft edges, or
// whose card isn't opaque, is layered: all of it is in a bitmap, which Windows gets with its
// alpha channel.
class OXTWindowsStackWindow: public OXTDesktopStackWindow
{
public:
	using OXTDesktopStackWindow::OXTDesktopStackWindow;
	~OXTWindowsStackWindow(void) override;

	void Make(void) override;
	void Attach(void) override;
	void Detach(void) override;

	void UpdateStyle(void) override;
	void UpdateIgnoresMouse(void) override;
	void SetEnabled(bool p_enable) override;

	void SetRect(const OXTRectangle& p_rect) override;
	void Draw(OXTRegionRef p_region) override;
	void SetOpacity(uint8_t p_level) override;

	// Windows asks for what it has to show (WM_PAINT), and how small and how large a person
	// may make the window (WM_GETMINMAXINFO: p_info is that of its MINMAXINFO)
	void Paint(void);
	void Constrain(intptr_t p_info);

	// The WS_... and the WS_EX_... for what the stack is now
	void GetStyle(uint32_t& r_style, uint32_t& r_ex_style) const;

protected:
	void DoOpen(bool p_override) override;
	void DoClose(void) override;
	void DoRaise(void) override;
	void DoIconify(void) override;
	void DoUniconify(void) override;
	void DoSetTitle(OXTStringRef p_title) override;
	void DoSetCursor(OXTCursorRef p_cursor) override;
	void DoTakeKeyboard(void) override;
	void DoDestroy(void) override;

	OXTRectangle GetContentRect(void) const override;
	void GetFrame(OXTRectangle& r_content, OXTRectangle& r_frame) const override;
	void FreeShapeHandle(OXTWindowShape& x_shape) override;

private:
	// The bitmap of a layered window. Other windows have none
	bool ConfigureBuffer(void);
	void ShowBuffer(void);
	void ReleaseBuffer(void);

	CDropTarget *m_drop_target = nil;
	OXTSysBitmapHandle m_buffer = nil;
};

#endif
