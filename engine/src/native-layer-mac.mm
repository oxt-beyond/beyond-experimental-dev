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
#include "param.h"
#include "osspec.h"
#include "cmds.h"
#include "scriptpt.h"
#include "hndlrlst.h"
#include "redraw.h"
#include "font.h"
#include "chunk.h"
#include "graphicscontext.h"
#include "objptr.h"

#include "globals.h"
#include "context.h"

#include "group.h"
#include "widget.h"
#include "native-layer-mac.h"

#import <AppKit/NSWindow.h>
#import <AppKit/NSPanel.h>
#import <AppKit/NSMenu.h>
#import <AppKit/NSTextInputClient.h>
#import <AppKit/NSImage.h>
#include "platform.h"
#include "platform-internal.h"
#include "mac-internal.h"

#include "graphics_util.h"


OXTNativeLayerMac::OXTNativeLayerMac(OXTObject *p_object, NSView *p_view) :
  m_view(p_view),
  m_cached(nil)
{
	m_object = p_object;
	[m_view retain];
}

OXTNativeLayerMac::~OXTNativeLayerMac()
{
    if (m_view != nil)
    {
        doDetach();
        [m_view release];
    }
    if (m_cached != nil)
    {
        [m_cached release];
    }
}

void OXTNativeLayerMac::doAttach()
{
    // Act as if there was a re-layer to put the widget in the right place
    // *** Can we assume open happens in back-to-front order? ***
    doRelayer();
    
    // Restore the visibility state of the widget (in case it changed due to a
    // tool change while on another card - we don't get a message then)
	
	doSetGeometry(m_rect);
	doSetVisible(ShouldShowLayer());
}

void OXTNativeLayerMac::doDetach()
{
    // Remove the view from the stack's content view
    [m_view removeFromSuperview];
}

bool OXTNativeLayerMac::doPaint(OXTGContextRef p_context)
{
    NSRect t_bounds = [m_view bounds];
    
    // Get an image rep suitable for storing the cached bitmap
    if (m_cached == nil)
    {
        m_cached = [[m_view bitmapImageRepForCachingDisplayInRect:t_bounds] retain];
    }
    
    // Draw the widget
    bzero([m_cached bitmapData], [m_cached bytesPerRow] * [m_cached pixelsHigh]);
    [m_view cacheDisplayInRect:t_bounds toBitmapImageRep:m_cached];
    
    // Turn the NSBitmapImageRep into something we can actually draw
    OXTGRaster t_raster;
    OXTGImageRef t_gimage;
    t_raster.format = kOXTGRasterFormat_ARGB;
    t_raster.width = [m_cached pixelsWide];
    t_raster.height = [m_cached pixelsHigh];
    t_raster.stride = [m_cached bytesPerRow];
    t_raster.pixels = [m_cached bitmapData];
    
    if (!OXTGImageCreateWithRasterNoCopy(t_raster, t_gimage))
		return false;
    
    // Draw the image - we use the bounds width/height as the cached bitmap
    // might be retina sized (NSBitmapImageRep has not concept of resolution)
    OXTGRectangle rect = {{0, 0}, {OXTGFloat(t_bounds.size.width), OXTGFloat(t_bounds.size.height)}};
    OXTGContextDrawImage(p_context, t_gimage, rect, kOXTGImageFilterNone);
    OXTGImageRelease(t_gimage);
    
    return true;
}

NSRect OXTNativeLayerMac::calculateFrameRect(const OXTRectangle &p_rect)
{
	// IM-2017-04-20: [[ Bug 19327 ]] Transform rect to ui view coords
	OXTRectangle t_view_rect;
	t_view_rect = OXTRectangleGetTransformedBounds(p_rect, m_object->getstack()->getviewtransform());
	
    OXTRectangle t_parent_view_rect;
    t_parent_view_rect = OXTRectangleGetTransformedBounds(m_object->getparent()->getrect(), m_object->getstack()->getviewtransform());
    
    // First compute rect of this object relative to parent
    t_view_rect.y -= t_parent_view_rect.y;
    t_view_rect.x -= t_parent_view_rect.x;
    
    // Now compute the (y-inverted) NSView rect
	NSRect t_rect;
	t_rect = NSMakeRect(t_view_rect.x, t_parent_view_rect.height - (t_view_rect.y + t_view_rect.height), t_view_rect.width, t_view_rect.height);
	
	return t_rect;
}

void OXTNativeLayerMac::doSetViewportGeometry(const OXTRectangle &p_rect)
{
    doSetGeometry(m_rect);
}

void OXTNativeLayerMac::doSetGeometry(const OXTRectangle &p_rect)
{
    [m_view setFrame:calculateFrameRect(p_rect)];
    [m_view setNeedsDisplay:YES];
    [m_cached release];
    m_cached = nil;
}

void OXTNativeLayerMac::doSetVisible(bool p_visible)
{
    [m_view setHidden:!p_visible];
}

void OXTNativeLayerMac::doRelayer()
{
    // Find which native layer this should be inserted below
    OXTObject *t_before;
    t_before = findNextLayerAbove(m_object);
	
	NSView *t_parent_view;
	t_parent_view = nil;
	
	if (!getParentView(t_parent_view))
		return;
	
    // Insert the widget in the correct place (but only if the card is current)
    if (isAttached() && m_object->getcard() == m_object->getstack()->getcurcard())
    {
        [m_view removeFromSuperview];
        NSView *t_before_view;
        t_before_view = nil;
        if (t_before != nil && t_before->GetNativeView((void*&)t_before_view))
        {
            // There is another native layer above this one
            [t_parent_view addSubview:m_view positioned:NSWindowBelow relativeTo:t_before_view];
        }
        else
        {
            // This is the top-most native layer
            [t_parent_view addSubview:m_view];
        }
        [t_parent_view setNeedsDisplay:YES];
    }
}

NSWindow* OXTNativeLayerMac::getStackWindow()
{
    OXTMacPlatformWindow *t_window;
    t_window = (OXTMacPlatformWindow*)(m_object->getstack()->getwindow());
    
    if (t_window != nil)
        return t_window -> GetHandle();
    
    return nil;
}

bool OXTNativeLayerMac::getParentView(NSView *&r_view)
{
	if (m_object->getparent()->gettype() == CT_GROUP)
	{
		OXTNativeLayer *t_container;
		t_container = nil;
		
		if (((OXTGroup*)m_object->getparent())->getNativeContainerLayer(t_container))
            return t_container->GetNativeView((void*&)r_view);
	}
	else
	{
        NSWindow* t_window;
        t_window = getStackWindow();
        
        if (t_window != nil)
        {
            r_view = [t_window contentView];
            return true;
        }
	}

    return false;
}

bool OXTNativeLayerMac::GetNativeView(void *&r_view)
{
	r_view = m_view;
	return true;
}

////////////////////////////////////////////////////////////////////////////////

OXTNativeLayer* OXTNativeLayer::CreateNativeLayer(OXTObject *p_object, void *p_view)
{
	if (p_view == nil)
		return nil;
	
    return new OXTNativeLayerMac(p_object, (NSView*)p_view);
}

//////////

@interface OXTContainerView: NSView

@end


@implementation OXTContainerView

@end

bool OXTNativeLayer::CreateNativeContainer(OXTObject *p_object, void *&r_view)
{
	NSView *t_view;
	t_view = [[[ OXTContainerView alloc] init] autorelease];
	
	if (t_view == nil)
		return false;
	
	[t_view setAutoresizesSubviews:NO];
	r_view = t_view;
	
	return true;
}

//////////

void OXTNativeLayer::ReleaseNativeView(void *p_view)
{
	if (p_view == nil)
		return;
	
	[(NSView*)p_view release];
}
