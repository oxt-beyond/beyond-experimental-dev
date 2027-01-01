/* Copyright (C) 2003-2015 LiveCode Ltd.
 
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

#include "platform.h"

#include "globdefs.h"
#include "filedefs.h"
#include "osspec.h"
#include "typedefs.h"
#include "parsedef.h"
#include "objdefs.h"

#include "exec.h"
#include "scriptpt.h"
#include "oxterror.h"
#include "globals.h"
#include "lockmessages.h"
#include "startup.h"
#include "interface-settings.h"
#include "util.h"
#include "stack.h"
#include "stacklst.h"
#include "stack-surface.h"
#include "card.h"
#include "resolution.h"
#include "player.h"
#include "dispatch.h"
#include "dragdrop.h"
#include "redraw.h"

#include "dskstack.h"

////////////////////////////////////////////////////////////////////////////////

// We have:
//   topLevel
//   topLevelLocked
//   modeless
//   closed
//			=> document
//   palette => floating
//
//   modal => modal
//
//   drawer => drawer
//
//   sheet => sheet
//
// decorations & UTILITY => system
// decorations & CLOSE
// decorations & METAL
// decorations & NOSHADOW
// decorations & MINIMIZE
// decorations & MAXIMIZE
// decorations & LIVERESIZING
// decorations & RESIZABLE

// TITLE
// MENU

OXTMacWindowStyle OXTMacGetWindowStyle(const OXTWindowTraits& p_traits)
{
	OXTMacWindowStyle t_style;

	// Compute the level of the window
	// MW-2014-06-11: [[ Bug 12297 ]] Make sure 'popup' mode means PopUp window (i.e. no decorations!)
	if (p_traits.has_decorations && (p_traits.decorations & WD_UTILITY) != 0)
		t_style.style = kOXTPlatformWindowStyleUtility;
	else
		switch (p_traits.mode)
		{
		case WM_PALETTE:
		case WM_DRAWER: // COCOA-TODO: Implement drawers
			t_style.style = kOXTPlatformWindowStylePalette;
			break;
		case WM_MODAL:
		case WM_SHEET:
			t_style.style = kOXTPlatformWindowStyleDialog;
			break;
		case WM_PULLDOWN:
		case WM_POPUP:
		case WM_OPTION:
		case WM_CASCADE:
		case WM_COMBO:
			t_style.style = kOXTPlatformWindowStylePopUp;
			break;
		case WM_TOOLTIP:
			t_style.style = kOXTPlatformWindowStyleToolTip;
			break;
		default:
			t_style.style = kOXTPlatformWindowStyleDocument;
			break;
		}

	bool t_is_document, t_is_palette, t_is_utility, t_is_dialog;
	t_is_document = t_style.style == kOXTPlatformWindowStyleDocument;
	t_is_palette = t_style.style == kOXTPlatformWindowStylePalette;
	t_is_utility = t_style.style == kOXTPlatformWindowStyleUtility;
	t_is_dialog = t_style.style == kOXTPlatformWindowStyleDialog;

	if (p_traits.has_decorations)
	{
		t_style.has_title = (p_traits.decorations & WD_TITLE) != 0;
		t_style.has_close_box = (p_traits.decorations & WD_CLOSE) != 0;
		t_style.has_collapse_box = (p_traits.decorations & WD_MINIMIZE) != 0;
		// MW-2014-04-22: [[ Bug 12264 ]] Wrong test for maximize (was == 0!).
		t_style.has_zoom_box = (p_traits.decorations & WD_MAXIMIZE) != 0;
	}
	else
	{
		t_style.has_title = t_is_document || t_is_palette || t_is_dialog;
		t_style.has_close_box = t_is_document || t_is_palette;
		t_style.has_collapse_box = t_is_document;
		t_style.has_zoom_box = t_is_document;
	}

	// MW-2014-04-22: [[ Bug 12264 ]] Make sure we use the resizable property in all cases, to be
	//   switched off for certain window types.
	t_style.has_size_box = p_traits.is_resizable;
	if (p_traits.has_decorations && (p_traits.decorations & (WD_TITLE | WD_MENU | WD_CLOSE | WD_MINIMIZE | WD_MAXIMIZE)) == 0)
		t_style.has_size_box = false;

	// If the window is not normal, utility or floating we don't have close or zoom boxes.
	if (!t_is_document && !t_is_utility && !t_is_palette)
		t_style.has_close_box = t_style.has_zoom_box = false;

	// If the window is not normal level, we don't have a collapse box.
	if (!t_is_document)
		t_style.has_collapse_box = false;

	// If the window has a windowshape, we don't have any decorations. Nor has a tooltip or a
	// menu, which no one resizes either.
	if (p_traits.has_shape || (!t_is_document && !t_is_palette && !t_is_utility && !t_is_dialog))
		t_style.has_title = t_style.has_close_box = t_style.has_collapse_box = t_style.has_zoom_box = t_style.has_size_box = false;

	return t_style;
}

// What AppKit has for the window of a stack. Most of it is a property of the window there
// (platform-window.cpp, mac-window.mm)
class OXTMacStackWindow: public OXTDesktopStackWindow
{
public:
	using OXTDesktopStackWindow::OXTDesktopStackWindow;

	void Make(void) override;
	void Detach(void) override;

	void UpdateModifiedMark(void) override;
	void UpdateIgnoresMouse(void) override;
	void UpdateDocumentFilename(void) override;

	void SetRect(const OXTRectangle& p_rect) override;
	void Draw(OXTRegionRef p_region) override;
	void DrawWith(OXTRegionRef p_region, OXTStackUpdateCallback p_callback, void *p_context) override;
	void SetOpacity(uint8_t p_level) override;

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
	void ShapeChanged(void) override;
	void FreeShapeHandle(OXTWindowShape& x_shape) override;
};

OXTStackWindow *OXTStackWindow::Create(OXTStack& p_stack)
{
	return new (nothrow) OXTMacStackWindow(p_stack);
}

void OXTMacStackWindow::Make(void)
{
	if (!OXTStartupHasUI())
		return;

	// Sort out fullscreen mode
	
	// IM-2013-08-01: [[ ResIndependence ]] scale stack rect to device coords
	OXTRectangle t_device_rect;
	// IM-2014-06-06: [[ Bug 12321 ]] Get the window rect from the view rather than the stack
	t_device_rect = m_stack.view_getrect();

	// Sort out name ?
	
	m_stack.loadwindowshape();
	
	// (The shape counts for the style: it is loaded above)
	OXTMacWindowStyle t_style;
	t_style = OXTMacGetWindowStyle(GetTraits());
	
	OXTPlatformWindowRef t_window;
	OXTPlatformCreateWindow(t_window);
	
	m_handle = t_window;
	
	OXTPlatformSetWindowContentRect(t_window, t_device_rect);
	
	if (GetShape() != nil)
		ShapeChanged();
	OXTPlatformSetWindowBoolProperty(t_window, kOXTPlatformWindowPropertyIsOpaque, m_stack.isopaque());
	OXTPlatformSetWindowProperty(t_window, kOXTPlatformWindowPropertyStyle, kOXTPlatformPropertyTypeWindowStyle, &t_style . style);
	OXTPlatformSetWindowBoolProperty(t_window, kOXTPlatformWindowPropertyHasTitleWidget, t_style . has_title);
	OXTPlatformSetWindowBoolProperty(t_window, kOXTPlatformWindowPropertyHasCloseWidget, t_style . has_close_box);
	OXTPlatformSetWindowBoolProperty(t_window, kOXTPlatformWindowPropertyHasCollapseWidget, t_style . has_collapse_box);
	OXTPlatformSetWindowBoolProperty(t_window, kOXTPlatformWindowPropertyHasZoomWidget, t_style . has_zoom_box);
	OXTPlatformSetWindowBoolProperty(t_window, kOXTPlatformWindowPropertyHasSizeWidget, t_style . has_size_box);
	OXTPlatformSetWindowBoolProperty(t_window, kOXTPlatformWindowPropertyHasShadow, (m_stack.getdecorations() & WD_NOSHADOW) == 0);
	OXTPlatformSetWindowBoolProperty(t_window, kOXTPlatformWindowPropertyUseLiveResizing, (m_stack.getdecorations() & WD_LIVERESIZING) != 0);
    
    // MW-2014-04-23: [[ Bug 12080 ]] If the window is a palette and hidePalettes is true then HideOnSuspend.
    OXTPlatformSetWindowBoolProperty(t_window, kOXTPlatformWindowPropertyHideOnSuspend, OXTInterfaceWindowSettings() . hide_palettes && t_style . style == kOXTPlatformWindowStylePalette);
	
	SetOpacity(m_stack.getopacity());
	// OXT-Beyond: the opacity the window has (OXTStack::SetBlendLevel)
	SetBlendLevel(m_stack.getblendlevel());
	
	// Sort out drawers
	
	UpdateModifiedMark();
    
    // MERG-2014-06-02: [[ IgnoreMouseEvents ]] update the window with the ignore mouse events property
    UpdateIgnoresMouse();
    
    // MW-2014-06-11: [[ Bug 12467 ]] Make sure we reset the cursor property of the window.
    m_stack.resetcursor(True);
    
    // MERG-2015-10-11: [[ DocumentFilename ]] update the window with the document filename property
    UpdateDocumentFilename();
}

////////////////////////////////////////////////////////////////////////////////

void OXTMacStackWindow::DoOpen(bool p_override)
{
	// (The stack is not among those that the engine knows)
	if (OXTdispatcher -> findstackd(m_handle) == nil)
		return;

	if (m_stack.getmode() != WM_SHEET)
		OXTPlatformShowWindow(m_handle);
	else
		OXTPlatformShowWindowAsSheet(m_handle, m_stack.getparentwindow());
}

void OXTMacStackWindow::DoClose(void)
{
	OXTPlatformHideWindow(m_handle);
}

void OXTMacStackWindow::DoRaise(void)
{
	OXTPlatformRaiseWindow(m_handle);
}

void OXTMacStackWindow::DoIconify(void)
{
	OXTPlatformIconifyWindow(m_handle);
}

void OXTMacStackWindow::DoUniconify(void)
{
	OXTPlatformUniconifyWindow(m_handle);
}

void OXTMacStackWindow::DoSetTitle(OXTStringRef p_title)
{
	OXTPlatformSetWindowProperty(m_handle, kOXTPlatformWindowPropertyTitle, kOXTPlatformPropertyTypeOXTString, &p_title);
}

void OXTMacStackWindow::DoSetCursor(OXTCursorRef p_cursor)
{
	// While something is dragged over the window, the cursor is that of the drag
	if (OXTDragDropIsTarget())
		return;

	OXTPlatformSetWindowProperty(m_handle, kOXTPlatformWindowPropertyCursor, kOXTPlatformPropertyTypeCursorRef, &p_cursor);
}

void OXTMacStackWindow::DoTakeKeyboard(void)
{
	OXTPlatformFocusWindow(m_handle);
}

void OXTMacStackWindow::DoDestroy(void)
{
	OXTPlatformReleaseWindow(m_handle);
}

////////////////////////////////////////////////////////////////////////////////

OXTRectangle OXTMacStackWindow::GetContentRect(void) const
{
	OXTRectangle t_rect;
	OXTPlatformGetWindowContentRect(m_handle, t_rect);
	return t_rect;
}

void OXTMacStackWindow::GetFrame(OXTRectangle& r_content, OXTRectangle& r_frame) const
{
	OXTPlatformGetWindowFrameRect(m_handle, r_frame);
	r_content = GetContentRect();
}

// IM-2013-09-23: [[ FullscreenMode ]] Factor out device-specific window sizing
void OXTMacStackWindow::SetRect(const OXTRectangle &p_rect)
{
	OXTPlatformSetWindowContentRect(m_handle, p_rect);
}

void OXTMacStackWindow::Detach(void)
{
	OXTMessagesLocked t_locked;
	OXTPlayer::SyncPlayers(&m_stack, nil);
	OXTPlayer::StopPlayers(&m_stack);
	OXTStackWindow::Detach();
}

void OXTMacStackWindow::SetOpacity(uint8_t p_level)
{
	if (m_handle == nil)
		return;
	
	OXTPlatformSetWindowFloatProperty(m_handle, kOXTPlatformWindowPropertyOpacity, p_level / 255.0f);
}

void OXTMacStackWindow::UpdateModifiedMark(void)
{
	if (m_handle == nil)
		return;
	
	OXTPlatformSetWindowBoolProperty(m_handle, kOXTPlatformWindowPropertyHasModifiedMark, m_stack.getextendedstate(ECS_MODIFIED_MARK) == True);
}

// MERG-2014-06-02: [[ IgnoreMouseEvents ]] update the window with the ignore mouse events property
void OXTMacStackWindow::UpdateIgnoresMouse(void)
{
	if (m_handle == nil)
		return;
	
	OXTPlatformSetWindowBoolProperty(m_handle, kOXTPlatformWindowPropertyIgnoreMouseEvents, m_stack.getextendedstate(ECS_IGNORE_MOUSE_EVENTS) == True);
}

// MW-2011-09-11: [[ Redraw ]] Force an immediate update of the window within the given
//   region. The actual rendering is done by deferring to the 'redrawwindow' method.
void OXTMacStackWindow::Draw(OXTRegionRef p_region)
{
	if (m_handle == nil)
		return;
    
    if (!m_stack.getopened())
        return;
    
    if (!m_stack.isvisible())
        return;
    
	OXTPlatformInvalidateWindow(m_handle, p_region);
	OXTPlatformUpdateWindow(m_handle);
}

void OXTMacStackWindow::DrawWith(OXTRegionRef p_region, OXTStackUpdateCallback p_callback, void *p_context)
{
	OXTStackPaintedBy t_painter(&m_stack, p_callback, p_context);
	Draw(p_region);
	// The callback draws only while it is set: OXTDispatch::wredraw asks for it
	// when the window's view draws. On macOS 11 and later the update above
	// asks AppKit for the draw and returns before it happens (DoUpdate in
	// mac-window.mm), so with the callback cleared at once the draw came
	// later, at the next wait, and drew the card as it is now: every frame
	// of a visual effect showed the end card, and the effect was a jump
	// (the forum's report on 0.2.7 with macOS 15). Wait here for the draw
	// asked for, as DoUpdate did before macOS 11 and still does on older
	// ones (where this returns at once, there being nothing pending), so
	// each frame is drawn by the callback that renders it. Only the
	// effect's frames come this way; other updates stay asynchronous.
	if (m_handle != nil)
		OXTPlatformFlushWindowPendingDraws(m_handle);
}

void OXTMacStackWindow::UpdateDocumentFilename(void)
{
	if (m_handle == nil)
		return;

	OXTStringRef t_filename;
	t_filename = m_stack.getdocumentfilename();
	OXTPlatformSetWindowProperty(m_handle, kOXTPlatformWindowPropertyDocumentFilename, kOXTPlatformPropertyTypeOXTString, &t_filename);
}

////////////////////////////////////////////////////////////////////////////////

// MW-2014-06-11: [[ Bug 12495 ]] Update windowshape by setting window property.
void OXTMacStackWindow::ShapeChanged(void)
{
	// IM-2014-10-22: [[ Bug 13746 ]] Check for platform window before setting mask
	if (m_handle != nil)
		OXTPlatformSetWindowProperty(m_handle, kOXTPlatformWindowPropertyMask, kOXTPlatformPropertyTypeWindowMask, (OXTPlatformWindowMaskRef *)&GetShape() -> handle);
}

void OXTMacStackWindow::FreeShapeHandle(OXTWindowShape& x_shape)
{
	if (x_shape . handle != nil)
		OXTPlatformWindowMaskRelease((OXTPlatformWindowMaskRef)x_shape . handle);
}

////////////////////////////////////////////////////////////////////////////////

class OXTDesktopStackSurface: public OXTStackSurface
{
	OXTPlatformSurfaceRef m_surface;
public:
	OXTDesktopStackSurface(OXTPlatformSurfaceRef p_surface)
	{
		m_surface = p_surface;
	}
	
	~OXTDesktopStackSurface(void)
	{
	}
	
	bool Lock(void)
	{
		return true;
	}
	
	void Unlock(void)
	{
	}
	
    // MM-2014-07-31: [[ ThreadedRendering ]] Updated to wrap new platform surface API.
	bool LockGraphics(OXTGIntegerRectangle p_region, OXTGContextRef& r_context, OXTGRaster &r_raster)
	{
		return OXTPlatformSurfaceLockGraphics(m_surface, p_region, r_context, r_raster);
	}
    
    // MM-2014-07-31: [[ ThreadedRendering ]] Updated to wrap new platform surface API.
	void UnlockGraphics(OXTGIntegerRectangle p_region, OXTGContextRef p_context, OXTGRaster &p_raster)
	{
		OXTPlatformSurfaceUnlockGraphics(m_surface, p_region, p_context, p_raster);
	}
	
    // MM-2014-07-31: [[ ThreadedRendering ]] Updated to wrap new platform surface API.
	bool LockPixels(OXTGIntegerRectangle p_area, OXTGRaster& r_raster, OXTGIntegerRectangle &r_locked_area)
	{
		return OXTPlatformSurfaceLockPixels(m_surface, p_area, r_raster, r_locked_area);
	}
	
    // MM-2014-07-31: [[ ThreadedRendering ]] Updated to wrap new platform surface API.
	void UnlockPixels(OXTGIntegerRectangle p_area, OXTGRaster& p_raster)
	{
		OXTPlatformSurfaceUnlockPixels(m_surface, p_area, p_raster);
	}
	
	bool LockTarget(OXTStackSurfaceTargetType p_type, void*& r_context)
	{
		assert(p_type == kOXTStackSurfaceTargetCoreGraphics);
		return OXTPlatformSurfaceLockSystemContext(m_surface, r_context);
	}
	
	void UnlockTarget(void)
	{
		OXTPlatformSurfaceUnlockSystemContext(m_surface);
	}
	
	bool Composite(OXTGRectangle p_dst_rect, OXTGImageRef p_source, OXTGRectangle p_src_rect, OXTGFloat p_alpha, OXTGBlendMode p_blend)
	{
		return OXTPlatformSurfaceComposite(m_surface, p_dst_rect, p_source, p_src_rect, p_alpha, p_blend);
	}
};

// This method is not an OXTStack method, however it is related to the file locals
// in here to do with update. At some point it should be refactored appropriately.
void OXTDispatch::wredraw(Window p_window, OXTPlatformSurfaceRef p_surface, OXTGRegionRef p_update_rgn)
{
	OXTStack *t_stack;
	t_stack = findstackd(p_window);
	if (t_stack == nil)
		return;
	
	// IM-2014-01-24: [[ HiRes ]] Update the view backing scale to match the surface
	t_stack -> view_setbackingscale(OXTPlatformSurfaceGetBackingScaleFactor(p_surface));
	
	OXTDesktopStackSurface t_stack_surface(p_surface);
	
	t_stack -> view_surface_paint(&t_stack_surface, p_update_rgn);
}

void OXTDispatch::wiconify(Window p_window)
{
	OXTStack *t_stack;
	t_stack = findstackd(p_window);
	if (t_stack == nil)
		return;
	
	t_stack -> iconify();
}

void OXTDispatch::wuniconify(Window p_window)
{
	OXTStack *t_stack;
	t_stack = findstackd(p_window);
	if (t_stack == nil)
		return;
	
	t_stack -> uniconify();
}

////////////////////////////////////////////////////////////////////////////////

// MW-2014-04-23: [[ Bug 12080 ]] Make sure the HideOnSuspend property of all
//   palettes is in sync with hidePalettes.
void OXTOpenStacksHidePalettesChanged(void)
{
	for (uindex_t i = 0; i < OXTOpenStacksGetCount(); i++)
	{
		OXTStack *t_stack;
		t_stack = OXTOpenStacksGet(i);
		if (t_stack->getwindow() != nil)
			OXTPlatformSetWindowBoolProperty(t_stack -> getwindow(), kOXTPlatformWindowPropertyHideOnSuspend, OXTInterfaceWindowSettings() . hide_palettes && t_stack -> getrealmode() == WM_PALETTE);
	}
}

////////////////////////////////////////////////////////////////////////////////
