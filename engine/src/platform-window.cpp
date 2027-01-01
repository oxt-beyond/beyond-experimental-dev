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
   Seth Morrow (2026) and Tom Perry (2026); its Git history and CHANGELOG.md
   say what changed. */

#include "platform.h"
#include "platform-internal.h"

#include "region.h"

#include "graphics_util.h"

////////////////////////////////////////////////////////////////////////////////
//
//  Platform Window Class Implementation
//

OXTPlatformWindow::OXTPlatformWindow(void)
{
    //OXTLog("Create window %p", this);
	
	m_references = 1;
	
	OXTMemoryClear(&m_changes, sizeof(m_changes));
	m_style = kOXTPlatformWindowStyleDocument;
    // SN-2014-06-23: Title updated to StringRef
	m_title = nil;
	m_opacity = 1.0f;
	m_content = OXTRectangleMake(0, 0, 0, 0);
	m_mask = nil;
	m_cursor = nil;
	m_has_title_widget = false;
	m_has_close_widget = false;
	m_has_collapse_widget = false;
	m_has_zoom_widget = false;
	m_has_size_widget = false;
	m_has_shadow = false;
	m_has_modified_mark = false;
	m_use_live_resizing = false;
    m_hides_on_suspend = false;
    // MERG-2014-06-02: [[ IgnoreMouseEvents ]] Default ignoreMouseEvents to false
    m_ignore_mouse_events = false;
	
    // MW-2014-05-02: [[ Bug 12348 ]] Make sure we initialize this value appropriately.
    m_use_text_input = false;
    
	/* UNCHECKED */ OXTRegionCreate(m_dirty_region);
	m_is_visible = false;
	m_is_focused = false;
	m_is_iconified = false;
    m_is_realized = false;
	
	m_is_opaque = true;
    
    // MERG-2015-10-11: [[ DocumentFilename ]] documentFilename property
    m_document_filename = OXTValueRetain(kOXTEmptyString);
}

OXTPlatformWindow::~OXTPlatformWindow(void)
{
    //OXTLog("Destroy window %p", this);
	
    if (m_cursor != nullptr)
    {
        OXTPlatformReleaseCursor(m_cursor);
    }
    
	OXTRegionDestroy(m_dirty_region);
	
	OXTPlatformWindowMaskRelease(m_mask);
    // SN-2014-06-23: Title updated to StringRef
	OXTValueRelease(m_title);
	
    // MERG-2015-10-11: [[ DocumentFilename ]] documentFilename property
    OXTValueRelease(m_document_filename);
}

void OXTPlatformWindow::Retain(void)
{
	m_references += 1;
}

void OXTPlatformWindow::Release(void)
{
	m_references -= 1;
	if (m_references == 0)
		delete this;
}

void OXTPlatformWindow::Update(void)
{
	// If the window is not visible, there is nothing to do.
	if (!m_is_visible)
		return;
	
	// If the window dirty region is empty, there is nothing to do.
	if (OXTRegionIsEmpty(m_dirty_region))
		return;
	
	DoUpdate();

	// Now that we have updated, make sure we empty the dirty region!
	OXTRegionSetEmpty(m_dirty_region);
}

void OXTPlatformWindow::Invalidate(OXTRegionRef p_region)
{
	// If the window is not visible, there is nothing to do.
	if (!m_is_visible)
		return;
    
	// Union the dirty region.
    if (p_region == nil)
        OXTRegionIncludeRect(m_dirty_region, m_content);
    else
        OXTRegionAddRegion(m_dirty_region, p_region);
}

void OXTPlatformWindow::Show(void)
{
	// If the window is already visible, do nothing.
	if (m_is_visible)
		return;
	
	// Make sure the window has been created.
    if (!m_is_realized)
        RealizeAndNotify();
	
	// Update the state.
	m_is_visible = true;
	
	// Show the window.
	DoShow();
}

void OXTPlatformWindow::ShowAsSheet(OXTPlatformWindowRef p_parent)
{
	// If the window is already visible, do nothing.
	if (m_is_visible)
		return;
	
	// If the parent isn't visible, or isn't a suitable parent then
	// dispatch a close event.
	if (!p_parent -> m_is_visible ||
		(p_parent -> m_style != kOXTPlatformWindowStyleDocument &&
		 p_parent -> m_style != kOXTPlatformWindowStyleDialog &&
		 p_parent -> m_style != kOXTPlatformWindowStylePalette &&
		 p_parent -> m_style != kOXTPlatformWindowStyleUtility))
	{
		OXTPlatformCallbackSendWindowClose(this);
		return;
	}
		
	// Make sure the window has been created.
	RealizeAndNotify();
	
	// Update the state.
	m_is_visible = true;
	
	// Show the window.
	DoShowAsSheet(p_parent);
}

void OXTPlatformWindow::Hide(void)
{
	// Do nothing if the window is not visible.
	if (!m_is_visible)
		return;
	
	// Update the state.
	m_is_visible = false;
    
	// CW-2015-19-22: [[ Bug 15979 ]] Reset m_is_iconified, otherwise if the window is reopened, it cannot be iconified.
	m_is_iconified = false;
	
	// Hide the window.
	DoHide();
}

void OXTPlatformWindow::Focus(void)
{
	// Do nothing if the window is not visible.
	if (!m_is_visible)
		return;
	
	// Do nothing if the window is currently focused.
	if (m_is_focused)
		return;
	
	// Focus the window.
	DoFocus();
	
	// Update the state.
	m_is_focused = true;
}

void OXTPlatformWindow::Raise(void)
{
	// Do nothing if the window is not visible.
	if (!m_is_visible)
		return;
	
	// Raise the window.
	DoRaise();
}

void OXTPlatformWindow::Iconify(void)
{
	// Do nothing if the window is not visible.
	if (!m_is_visible)
		return;
	
	// Do nothing if the window is iconified.
	if (m_is_iconified)
		return;
	
	// Iconify the window.
	DoIconify();
	
	// Update the state.
	m_is_iconified = true;
}

void OXTPlatformWindow::Uniconify(void)
{
	// Do nothing if the window is not visible.
	if (!m_is_visible)
		return;
	
	// Do nothing if the window is not iconified.
	if (!m_is_iconified)
		return;
	
	// Iconify the window.
	DoUniconify();
	
	// Update the state.
	m_is_iconified = false;
}

bool OXTPlatformWindow::IsTextInputActive(void)
{
	return m_use_text_input;
}

void OXTPlatformWindow::ConfigureTextInput(bool p_activate)
{
	if (p_activate == m_use_text_input)
		return;
	
	m_use_text_input = p_activate;
	
	DoConfigureTextInput();
}

void OXTPlatformWindow::ResetTextInput(void)
{
	if (!m_use_text_input)
		return;
	
	DoResetTextInput();
}

bool OXTPlatformWindow::IsVisible(void)
{
	return m_is_visible;
}

void OXTPlatformWindow::SetProperty(OXTPlatformWindowProperty p_property, OXTPlatformPropertyType p_type, const void *p_value)
{
	// First see if a descendent wants to manage the property.
	if (DoSetProperty(p_property, p_type, p_value))
		return;
	
	// Otherwise perform default handling for the known properties.
	switch(p_property)
	{
		case kOXTPlatformWindowPropertyStyle:
			assert(p_type == kOXTPlatformPropertyTypeWindowStyle);
			m_style = *(OXTPlatformWindowStyle *)p_value;
			m_changes . style_changed = true;
			break;
		case kOXTPlatformWindowPropertyTitle:
			assert(p_type == kOXTPlatformPropertyTypeOXTString);
            // SN-2014-06-23: Title updated to StringRef
            OXTValueAssign(m_title, *(OXTStringRef*)p_value);
			m_changes . title_changed = true;
			break;
		case kOXTPlatformWindowPropertyOpacity:
			assert(p_type == kOXTPlatformPropertyTypeFloat);
			m_opacity = *(float *)p_value;
			m_changes . opacity_changed = true;
			break;
		case kOXTPlatformWindowPropertyMask:
			assert(p_type == kOXTPlatformPropertyTypeWindowMask);
			if (m_mask != nil)
				OXTPlatformWindowMaskRelease(m_mask);
			m_mask = *(OXTPlatformWindowMaskRef *)p_value;
			if (m_mask != nil)
				OXTPlatformWindowMaskRetain(m_mask);
			m_changes . mask_changed = true;
			break;
		case kOXTPlatformWindowPropertyIsOpaque:
			assert(p_type == kOXTPlatformPropertyTypeBool);
			m_is_opaque = *(bool *)p_value;
			m_changes . is_opaque_changed = true;
			break;
		case kOXTPlatformWindowPropertyContentRect:
			assert(p_type == kOXTPlatformPropertyTypeRectangle);
			m_content = *(OXTRectangle *)p_value;
			m_changes . content_changed = true;
			break;
        // MW-2014-06-11: [[ Bug 12593 ]] No need to be platform-specific as uses
        //   virtual method to compute.
		case kOXTPlatformWindowPropertyFrameRect:
			assert(p_type == kOXTPlatformPropertyTypeRectangle);
			DoMapFrameRectToContentRect(*(OXTRectangle *)p_value, m_content);
			m_changes . content_changed = true;
			break;
		case kOXTPlatformWindowPropertyHasTitleWidget:
			assert(p_type == kOXTPlatformPropertyTypeBool);
			m_has_title_widget = *(bool *)p_value;
			m_changes . has_title_widget_changed = true;
			break;
		case kOXTPlatformWindowPropertyHasCloseWidget:
			assert(p_type == kOXTPlatformPropertyTypeBool);
			m_has_close_widget = *(bool *)p_value;
			m_changes . has_close_widget_changed = true;
			break;
		case kOXTPlatformWindowPropertyHasCollapseWidget:
			assert(p_type == kOXTPlatformPropertyTypeBool);
			m_has_collapse_widget = *(bool *)p_value;
			m_changes . has_collapse_widget_changed = true;
			break;
		case kOXTPlatformWindowPropertyHasZoomWidget:
			assert(p_type == kOXTPlatformPropertyTypeBool);
			m_has_zoom_widget = *(bool *)p_value;
			m_changes . has_zoom_widget_changed = true;
			break;
		case kOXTPlatformWindowPropertyHasSizeWidget:
			assert(p_type == kOXTPlatformPropertyTypeBool);
			m_has_size_widget = *(bool *)p_value;
			m_changes . has_size_widget_changed = true;
			break;
		case kOXTPlatformWindowPropertyHasShadow:
			assert(p_type == kOXTPlatformPropertyTypeBool);
			m_has_shadow = *(bool *)p_value;
			m_changes . has_shadow_changed = true;
			break;
		case kOXTPlatformWindowPropertyHasModifiedMark:
			assert(p_type == kOXTPlatformPropertyTypeBool);
			m_has_modified_mark = *(bool *)p_value;
			m_changes . has_modified_mark_changed = true;
			break;
		case kOXTPlatformWindowPropertyUseLiveResizing:
			assert(p_type == kOXTPlatformPropertyTypeBool);
			m_use_live_resizing = *(bool *)p_value;
			m_changes . use_live_resizing_changed = true;
			break;
		case kOXTPlatformWindowPropertyCursor:
			if (m_cursor != nil)
				OXTPlatformReleaseCursor(m_cursor);
			m_cursor = *(OXTPlatformCursorRef *)p_value;
			if (m_cursor != nil)
				OXTPlatformRetainCursor(m_cursor);
            
            // MW-2014-04-08: [[ Bug 12073 ]] Mark the cursor as changed.
            m_changes . cursor_changed = true;
			break;
		case kOXTPlatformWindowPropertyHideOnSuspend:
			assert(p_type == kOXTPlatformPropertyTypeBool);
			m_hides_on_suspend = *(bool *)p_value;
			m_changes . hides_on_suspend_changed = true;
			break;
        // MERG-2014-06-02: [[ IgnoreMouseEvents ]] Handle ignoreMouseEvents.
        case kOXTPlatformWindowPropertyIgnoreMouseEvents:
			assert(p_type == kOXTPlatformPropertyTypeBool);
			m_ignore_mouse_events = *(bool *)p_value;
			m_changes . ignore_mouse_events_changed = true;
			break;
        // MERG-2015-10-11: [[ DocumentFilename ]] Handle document filename
        case kOXTPlatformWindowPropertyDocumentFilename:
            assert(p_type == kOXTPlatformPropertyTypeOXTString);
            OXTValueAssign(m_document_filename, *(OXTStringRef*)p_value);
            m_changes . document_filename_changed = true;
            break;
		default:
			assert(false);
			break;
	}
	
	DoSynchronize();
	OXTMemoryClear(&m_changes, sizeof(m_changes));
}

void OXTPlatformWindow::GetProperty(OXTPlatformWindowProperty p_property, OXTPlatformPropertyType p_type, void *r_value)
{
	if (DoGetProperty(p_property, p_type, r_value))
		return;
	
	switch(p_property)
	{
		case kOXTPlatformWindowPropertyTitle:
			assert(p_type == kOXTPlatformPropertyTypeOXTString);
            // SN-2014-06-23: Title updated to StringRef
            *(OXTStringRef*)r_value = OXTValueRetain(m_title);
			break;
		case kOXTPlatformWindowPropertyStyle:
			assert(p_type == kOXTPlatformPropertyTypeWindowStyle);
			*(OXTPlatformWindowStyle *)r_value = m_style;
			break;
		case kOXTPlatformWindowPropertyOpacity:
			assert(p_type == kOXTPlatformPropertyTypeFloat);
			break;
		case kOXTPlatformWindowPropertyMask:
			assert(p_type == kOXTPlatformPropertyTypeWindowMask);
			break;
		case kOXTPlatformWindowPropertyIsOpaque:
			assert(p_type == kOXTPlatformPropertyTypeBool);
			*(bool *)r_value = m_is_opaque;
			break;
		case kOXTPlatformWindowPropertyFrameRect:
			assert(p_type == kOXTPlatformPropertyTypeRectangle);
            DoMapContentRectToFrameRect(m_content, *(OXTRectangle *)r_value);
			break;
		case kOXTPlatformWindowPropertyContentRect:
			assert(p_type == kOXTPlatformPropertyTypeRectangle);
			*(OXTRectangle *)r_value = m_content;
			break;
		case kOXTPlatformWindowPropertyHasTitleWidget:
			assert(p_type == kOXTPlatformPropertyTypeBool);
			break;
		case kOXTPlatformWindowPropertyHasCloseWidget:
			assert(p_type == kOXTPlatformPropertyTypeBool);
			break;
		case kOXTPlatformWindowPropertyHasCollapseWidget:
			assert(p_type == kOXTPlatformPropertyTypeBool);
			break;
		case kOXTPlatformWindowPropertyHasZoomWidget:
			assert(p_type == kOXTPlatformPropertyTypeBool);
			break;
		case kOXTPlatformWindowPropertyHasSizeWidget:
			assert(p_type == kOXTPlatformPropertyTypeBool);
            *(bool *)r_value = m_has_size_widget;
			break;
		case kOXTPlatformWindowPropertyHasShadow:
			assert(p_type == kOXTPlatformPropertyTypeBool);
			break;
		case kOXTPlatformWindowPropertyHasModifiedMark:
			assert(p_type == kOXTPlatformPropertyTypeBool);
			break;
		case kOXTPlatformWindowPropertyUseLiveResizing:
			assert(p_type == kOXTPlatformPropertyTypeBool);
			break;
		case kOXTPlatformWindowPropertyCursor:
			*(OXTPlatformCursorRef *)r_value = m_cursor;
			break;
        // MERG-2015-10-11: [[ DocumentFilename ]] Handle document filename
        case kOXTPlatformWindowPropertyDocumentFilename:
            assert(p_type == kOXTPlatformPropertyTypeOXTString);
            *(OXTStringRef*)r_value = OXTValueRetain(m_document_filename);
            break;
		default:
			assert(false);
			break;
	}
}

//////////

void OXTPlatformWindow::MapPointFromScreenToWindow(OXTPoint p_screen_point, OXTPoint& r_window_point)
{
	r_window_point . x = p_screen_point . x - m_content . x;
	r_window_point . y = p_screen_point . y - m_content . y;
}

void OXTPlatformWindow::MapPointFromWindowToScreen(OXTPoint p_window_point, OXTPoint& r_screen_point)
{
	r_screen_point . x = p_window_point . x + m_content . x;
	r_screen_point . y = p_window_point . y + m_content . y;
}

//////////

void OXTPlatformWindow::RealizeAndNotify(void)
{
    m_is_realized = true;
	
    DoRealize();
}

//////////

void OXTPlatformWindow::HandleCloseRequest(void)
{
	OXTPlatformCallbackSendWindowCloseRequest(this);
}

void OXTPlatformWindow::HandleRedraw(OXTPlatformSurfaceRef p_surface, OXTGRegionRef p_region)
{
	OXTPlatformCallbackSendWindowRedraw(this, p_surface, p_region);
}

void OXTPlatformWindow::HandleReshape(OXTRectangle p_new_content)
{
	// Update the content rect field and mark it as unchanged.
	m_content = p_new_content;
	m_changes . content_changed = false;
	
	// Dispatch the callback.
	OXTPlatformCallbackSendWindowReshape(this, m_content);
}

void OXTPlatformWindow::HandleIconify(void)
{
	// Update the iconified state.
	m_is_iconified = true;
	
	// Dispatch the callback.
	OXTPlatformCallbackSendWindowIconify(this);
}

void OXTPlatformWindow::HandleUniconify(void)
{
	// Update the iconified state.
	m_is_iconified = false;
	
	// Dispatch the callback.
	OXTPlatformCallbackSendWindowUniconify(this);
}

void OXTPlatformWindow::HandleFocus(void)
{
	// Update the focused state.
	m_is_focused = true;
	
	// Dispatch the callback.
	OXTPlatformCallbackSendWindowFocus(this);
}

void OXTPlatformWindow::HandleUnfocus(void)
{
	// Update the focused state.
	m_is_focused = false;
	
	// Dispatch the callback.
	OXTPlatformCallbackSendWindowUnfocus(this);
}

void OXTPlatformWindow::HandleKeyDown(OXTPlatformKeyCode p_key_code, codepoint_t p_mapped_char, codepoint_t p_unmapped_char)
{
	OXTPlatformCallbackSendKeyDown(this, p_key_code, p_mapped_char, p_unmapped_char);
}

void OXTPlatformWindow::HandleKeyUp(OXTPlatformKeyCode p_key_code, codepoint_t p_mapped_char, codepoint_t p_unmapped_char)
{
	OXTPlatformCallbackSendKeyUp(this, p_key_code, p_mapped_char, p_unmapped_char);
}

void OXTPlatformWindow::HandleModifierKey(OXTPlatformKeyCode p_key_code, bool p_is_down)
{
	OXTPlatformCallbackSendModifierKey(this, p_key_code, p_is_down);
}

void OXTPlatformWindow::HandleDragEnter(OXTRawClipboard* p_dragboard, OXTPlatformDragOperation& r_operation)
{
	OXTPlatformCallbackSendDragEnter(this, p_dragboard, r_operation);
}

void OXTPlatformWindow::HandleDragMove(OXTPoint p_location, OXTPlatformDragOperation& r_operation)
{
	OXTPlatformCallbackSendDragMove(this, p_location, r_operation);
}

void OXTPlatformWindow::HandleDragLeave(void)
{
	OXTPlatformCallbackSendDragLeave(this);
}

void OXTPlatformWindow::HandleDragDrop(bool& r_accepted)
{
	OXTPlatformCallbackSendDragDrop(this, r_accepted);
}

////////////////////////////////////////////////////////////////////////////////
//
//  Platform Window Procedural Wrappers
//

extern void OXTMacPlatformCreateWindow(OXTPlatformWindowRef& r_window);

void OXTPlatformCreateWindow(OXTPlatformWindowRef& r_window)
{
	OXTMacPlatformCreateWindow(r_window);
}

void OXTPlatformRetainWindow(OXTPlatformWindowRef p_window)
{
	p_window -> Retain();
}

void OXTPlatformReleaseWindow(OXTPlatformWindowRef p_window)
{
	p_window -> Release();
}

void OXTPlatformUpdateWindow(OXTPlatformWindowRef p_window)
{
	p_window -> Update();
}

void OXTPlatformInvalidateWindow(OXTPlatformWindowRef p_window, OXTRegionRef p_region)
{
	p_window -> Invalidate(p_region);
}

void OXTPlatformShowWindow(OXTPlatformWindowRef p_window)
{
	p_window -> Show();
}

void OXTPlatformShowWindowAsSheet(OXTPlatformWindowRef p_window, OXTPlatformWindowRef p_parent_window)
{
	p_window -> ShowAsSheet(p_parent_window);
}

void OXTPlatformHideWindow(OXTPlatformWindowRef p_window)
{
	p_window -> Hide();
}

void OXTPlatformFocusWindow(OXTPlatformWindowRef p_window)
{
	p_window -> Focus();
}

void OXTPlatformRaiseWindow(OXTPlatformWindowRef p_window)
{
	p_window -> Raise();
}

void OXTPlatformIconifyWindow(OXTPlatformWindowRef p_window)
{
	p_window -> Iconify();
}

void OXTPlatformUniconifyWindow(OXTPlatformWindowRef p_window)
{
	p_window -> Uniconify();
}

void OXTPlatformConfigureTextInputInWindow(OXTPlatformWindowRef p_window, bool p_activate)
{
	p_window -> ConfigureTextInput(p_activate);
}

void OXTPlatformResetTextInputInWindow(OXTPlatformWindowRef p_window)
{
	p_window -> ResetTextInput();
}

bool OXTPlatformIsWindowVisible(OXTPlatformWindowRef p_window)
{
	return p_window -> IsVisible();
}

//////////

void OXTPlatformMapPointFromScreenToWindow(OXTPlatformWindowRef p_window, OXTPoint p_screen_point, OXTPoint& r_window_point)
{
	p_window -> MapPointFromScreenToWindow(p_screen_point, r_window_point);
}

void OXTPlatformMapPointFromWindowToScreen(OXTPlatformWindowRef p_window, OXTPoint p_window_point, OXTPoint& r_screen_point)
{
	p_window -> MapPointFromWindowToScreen(p_window_point, r_screen_point);
}

//////////

void OXTPlatformSetWindowProperty(OXTPlatformWindowRef p_window, OXTPlatformWindowProperty p_property, OXTPlatformPropertyType p_type, const void *p_value)
{
	p_window -> SetProperty(p_property, p_type, p_value);
}

void OXTPlatformGetWindowProperty(OXTPlatformWindowRef p_window, OXTPlatformWindowProperty p_property, OXTPlatformPropertyType p_type, void *r_value)
{
	p_window -> GetProperty(p_property, p_type, r_value);
}

void OXTPlatformSetWindowContentRect(OXTPlatformWindowRef p_window, OXTRectangle p_content_rect)
{
	p_window -> SetProperty(kOXTPlatformWindowPropertyContentRect, kOXTPlatformPropertyTypeRectangle, &p_content_rect);
}

void OXTPlatformGetWindowContentRect(OXTPlatformWindowRef p_window, OXTRectangle& r_content_rect)
{
	p_window -> GetProperty(kOXTPlatformWindowPropertyContentRect, kOXTPlatformPropertyTypeRectangle, &r_content_rect);
}

void OXTPlatformGetWindowFrameRect(OXTPlatformWindowRef p_window, OXTRectangle& r_frame_rect)
{
	p_window -> GetProperty(kOXTPlatformWindowPropertyFrameRect, kOXTPlatformPropertyTypeRectangle, &r_frame_rect);
}

void OXTPlatformSetWindowBoolProperty(OXTPlatformWindowRef p_window, OXTPlatformWindowProperty p_property, bool p_value)
{
	p_window -> SetProperty(p_property, kOXTPlatformPropertyTypeBool, &p_value);
}

void OXTPlatformSetWindowFloatProperty(OXTPlatformWindowRef p_window, OXTPlatformWindowProperty p_property, float p_value)
{
	p_window -> SetProperty(p_property, kOXTPlatformPropertyTypeFloat, &p_value);
}

////////////////////////////////////////////////////////////////////////////////
