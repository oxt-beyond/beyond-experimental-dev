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

#include <jni.h>

#include "mblandroidutil.h"
#include "mblandroidjava.h"
#include "mblcontrol.h"
#include "graphics_util.h"

#include "native-layer-android.h"

////////////////////////////////////////////////////////////////////////////////

void OXTAndroidViewSetRect(jobject p_view, const OXTGRectangle &p_rect)
{
	int16_t x, y, w, h;
	x = (int16_t) roundf(p_rect . origin . x);
	y = (int16_t) roundf(p_rect . origin . y);
	w = (int16_t) roundf(p_rect . size . width);
	h = (int16_t) roundf(p_rect . size . height);

	OXTAndroidEngineRemoteCall("setNativeViewRect", "voiiii", nil, p_view, x, y, w, h);
}

void OXTAndroidViewSetRect(jobject p_view, const OXTRectangle& p_rect)
{
    // MM-2013-11-26: [[ Bug 11485 ]] The rect of the control is passed in user space. Convert to device space when setting on view.
	OXTAndroidViewSetRect(p_view, OXTNativeControlUserRectToDeviceRect(OXTRectangleToOXTGRectangle(p_rect)));
}

void OXTAndroidViewSetRect(jobject p_view, const OXTRectangle &p_rect, const OXTRectangle &p_parent_rect)
{
	OXTGRectangle t_rect = OXTNativeControlUserRectToDeviceRect(OXTRectangleToOXTGRectangle(p_rect));
	OXTGRectangle t_parent_rect = OXTNativeControlUserRectToDeviceRect(OXTRectangleToOXTGRectangle(p_parent_rect));
	
	t_rect.origin.x -= t_parent_rect.origin.x;
	t_rect.origin.y -= t_parent_rect.origin.y;

	OXTAndroidViewSetRect(p_view, t_rect);
}

void OXTAndroidViewAddToContainer(jobject p_view, jobject p_view_above, jobject p_container)
{
    OXTAndroidEngineRemoteCall("addNativeViewToContainer", "vooo", nil, p_view, p_view_above, p_container);
}

void OXTAndroidViewRemoveFromContainer(jobject p_view)
{
	OXTAndroidEngineRemoteCall("removeNativeViewFromContainer", "vo", nil, p_view);
}

void OXTAndroidViewSetVisible(jobject p_view, bool p_visible)
{
    OXTAndroidObjectRemoteCall(p_view, "setVisibility", "vi", nil, p_visible ? 0 : 4);
}

////////////////////////////////////////////////////////////////////////////////

OXTNativeLayerAndroid::OXTNativeLayerAndroid(OXTObject *p_object, jobject p_view) :
  m_view(NULL)
{
	m_object = p_object;
	m_view = OXTJavaGetThreadEnv()->NewGlobalRef(p_view);
}

OXTNativeLayerAndroid::~OXTNativeLayerAndroid()
{
	if (m_view != nil)
		OXTJavaGetThreadEnv()->DeleteGlobalRef(m_view);
}

void OXTNativeLayerAndroid::doAttach()
{
	if (m_view == nil)
		return;

	// Act as if there was a re-layer to put the widget in the right place
	doRelayer();

	doSetVisible(ShouldShowLayer());
}

void OXTNativeLayerAndroid::doDetach()
{
    if (m_view == NULL)
        return;
    
    // Remove the view from the stack's content view
    OXTAndroidViewRemoveFromContainer(m_view);
}

// Rendering view to context not supported on Android.
bool OXTNativeLayerAndroid::GetCanRenderToContext()
{
	return false;
}

bool OXTNativeLayerAndroid::doPaint(OXTGContextRef p_context)
{
	return false;
}

void OXTNativeLayerAndroid::doSetViewportGeometry(const OXTRectangle& p_rect)
{
	doSetGeometry(m_rect);
}

void OXTNativeLayerAndroid::doSetGeometry(const OXTRectangle &p_rect)
{
    if (m_view == NULL)
        return;
	
	if (m_object->getparent()->gettype() == CT_GROUP)
	{
		// Set rectangle relative to parent object
		OXTAndroidViewSetRect(m_view, p_rect, m_object->getparent()->getrect());
	}
	else
		OXTAndroidViewSetRect(m_view, p_rect);
}

void OXTNativeLayerAndroid::doSetVisible(bool p_visible)
{
    if (m_view == NULL)
        return;

	OXTAndroidViewSetVisible(m_view, p_visible);

	if (p_visible)
	{
		doSetGeometry(m_object->getrect());
	}
}

void OXTNativeLayerAndroid::doRelayer()
{
    // Find which native layer this should be inserted below
    OXTObject *t_before;
    t_before = findNextLayerAbove(m_object);
	
	jobject t_parent_view;
	t_parent_view = nil;
	
	if (!getParentView(t_parent_view))
		return;
	
    // Insert the widget in the correct place (but only if the card is current)
    if (isAttached() && m_object->getstack()->getcard() == m_object->getstack()->getcurcard())
    {
		OXTAndroidViewRemoveFromContainer(m_view);
		
		jobject t_before_view;
		t_before_view = nil;
		
        // (If there is none above this one, or it has no view, this one is the top)
        if (t_before == NULL || !t_before->GetNativeView((void*&)t_before_view))
            t_before_view = nil;
		
		OXTAndroidViewAddToContainer(m_view, t_before_view, t_parent_view);
		doSetGeometry(m_object->getrect());
    }
}

bool OXTNativeLayerAndroid::getParentView(jobject &r_view)
{
	if (m_object->getparent()->gettype() == CT_GROUP)
	{
		OXTNativeLayer *t_container;
		t_container = nil;
		
		if (!((OXTGroup*)m_object->getparent())->getNativeContainerLayer(t_container))
			return false;
		
		return t_container->GetNativeView((void*&)r_view);
	}
	else
	{
		jobject t_view;
		t_view = nil;
		OXTAndroidEngineRemoteCall("getNativeLayerContainer", "o", &t_view);
		if (t_view == nil)
			return false;
		
		r_view = t_view;
		return true;
	}
}

bool OXTNativeLayerAndroid::GetNativeView(void *&r_view)
{
	if (m_view == nil)
		return false;
	
	r_view = m_view;
	
	return true;
}

////////////////////////////////////////////////////////////////////////////////

OXTNativeLayer* OXTNativeLayer::CreateNativeLayer(OXTObject *p_object, void *p_view)
{
    return new OXTNativeLayerAndroid(p_object, (jobject)p_view);
}

bool OXTNativeLayer::CreateNativeContainer(OXTObject *p_object, void *&r_view)
{
	jobject t_view;
	t_view = nil;
	
	OXTAndroidEngineRemoteCall("createNativeLayerContainer", "o", &t_view);
	
	if (t_view == nil)
		return false;
	
	r_view = OXTJavaGetThreadEnv()->NewGlobalRef(t_view);
	return true;
}

void OXTNativeLayer::ReleaseNativeView(void *p_view)
{
	if (p_view != nil)
		OXTJavaGetThreadEnv()->DeleteGlobalRef((jobject)p_view);
}

////////////////////////////////////////////////////////////////////////////////
