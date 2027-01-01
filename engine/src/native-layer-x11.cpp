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

#include "context.h"

#include "lnxdc.h"
#include "graphicscontext.h"
#include "graphics_util.h"

#include "native-layer-x11.h"

#include <gdk/gdk.h>
#include <gtk/gtk.h>


OXTNativeLayerX11::OXTNativeLayerX11(OXTObject *p_object, x11::Window p_view) :
  m_child_window(NULL),
  m_input_shape(NULL),
  m_socket(NULL),
  m_widget_xid(p_view)
{
	m_object = p_object;
	m_intersect_rect = OXTRectangleMake(0,0,0,0);
}

OXTNativeLayerX11::~OXTNativeLayerX11()
{
    if (m_socket != NULL)
    {
        g_object_unref(m_socket);
    }
    if (m_child_window != NULL)
    {
        gtk_widget_destroy(GTK_WIDGET(m_child_window));

        // OXT-Beyond: This puts the window that was in the socket back on the desktop, and GTK 3
        // sends that to the X server only with what comes next. By then a new page's window can
        // have its number (see doAttach), and that one was taken out of its socket instead.
        gdk_display_sync(gdk_display_get_default());
    }
    if (m_input_shape != NULL)
    {
        gdk_region_destroy(m_input_shape);
    }
}

void OXTNativeLayerX11::OnToolChanged(Tool p_new_tool)
{
    updateInputShape();
	OXTNativeLayer::OnToolChanged(p_new_tool);
}

void OXTNativeLayerX11::updateInputShape()
{
    if (!m_show_for_tool)
        // In edit mode. Mask out all input events
        gdk_window_input_shape_combine_region(gtk_widget_get_window(GTK_WIDGET(m_child_window)), m_input_shape, 0, 0);
    else
        // In run mode. Unset the input event mask
        gdk_window_input_shape_combine_region(gtk_widget_get_window(GTK_WIDGET(m_child_window)), NULL, 0, 0);
}

// OXT-Beyond: [[ HiDPI ]] A rect in the stack's coords in its window's pixels,
// as on Windows (IM-2016-02-18: [[ Bug 16603 ]]): through the stack's view
// transform (its scaleFactor, a fullscreenMode) and the window's backing
// scale, which is 1 unless the desktop scales. Before, the view transform was
// left out, so a native layer (the browser widget, the player) kept its size
// and place at 1 when the stack's scaleFactor was not. With no scaleFactor or
// fullscreenMode, at a backing scale of 1, the rect is returned untouched.
static OXTRectangle OXTNativeLayerX11ScaleRect(OXTObject *p_object, const OXTRectangle &p_rect)
{
	OXTGAffineTransform t_transform;
	t_transform = p_object->getstack()->getdevicetransform();
	if (OXTGAffineTransformIsIdentity(t_transform))
		return p_rect;
	// The floor and ceiling rect, as the window's own geometry is scaled
	// (OXTScreenDC::logicaltoscreenrect), so the layer keeps its pixel size
	// wherever it is
	return OXTRectangleGetTransformedFloorRect(p_rect, t_transform);
}

void OXTNativeLayerX11::doAttach()
{
    if (m_socket == NULL)
    {
        // Create a new GTK socket to deal with the XEMBED protocol
        GtkSocket *t_socket;
		t_socket = GTK_SOCKET(gtk_socket_new());
        
        // Create a new GTK window to hold the socket
        OXTRectangle t_rect;
        t_rect = OXTNativeLayerX11ScaleRect(m_object, m_object->getrect());
        m_child_window = GTK_WINDOW(gtk_window_new(GTK_WINDOW_POPUP));
#ifndef _LINUX_GTK3
        // (GTK 2 makes a window's own window on the root whatever this says;
        // GTK 3 takes such a window for a part of the other one, and makes no
        // window for it)
        gtk_widget_set_parent_window(GTK_WIDGET(m_child_window), getStackGdkWindow());
#endif
        gtk_widget_realize(GTK_WIDGET(m_child_window));
        gdk_window_reparent(gtk_widget_get_window(GTK_WIDGET(m_child_window)), getStackGdkWindow(), t_rect.x, t_rect.y);
        
        // Add the socket to the window
        gtk_container_add(GTK_CONTAINER(m_child_window), GTK_WIDGET(t_socket));
        
        // The socket needs to be realised before going any further or any
        // operations on it will fail.
        gtk_widget_realize(GTK_WIDGET(t_socket));
        
        // Show the socket (we'll control visibility at the window level)
        gtk_widget_show(GTK_WIDGET(t_socket));
        
        // Create an empty region to act as an input mask while in edit mode
        m_input_shape = gdk_region_new();

		// Retain a reference to the socket
		m_socket = GTK_SOCKET(g_object_ref(G_OBJECT(t_socket)));
    }
    
    // Attach the X11 window to this socket
    if (gtk_socket_get_plug_window(m_socket) == NULL)
    {
        // OXT-Beyond: The X server gives the numbers that the windows of a program had to the next
        // one, once the first has ended. Each page of WebKitGTK is in a program of its own, so the
        // window of a new page has the number of the last one's, and GTK took what it had still to
        // read of that one's end for the end of the new one: the page stayed empty for good after
        // a script had gone to another card and come back. So what is left of an end is put aside
        // first. (GTK reads it over its own connection to the server, which is not the engine's.)
        static const int kEnds[] = { UnmapNotify, ReparentNotify, DestroyNotify };
        GdkDisplay *t_display = gdk_display_get_default();
        x11::XEvent t_event;
        gdk_display_sync(t_display);
        for (int t_end : kEnds)
            while (x11::XCheckTypedWindowEvent(x11::gdk_x11_display_get_xdisplay(t_display), m_widget_xid, t_end, &t_event))
                ;

        gtk_socket_add_id(m_socket, m_widget_xid);
    }
    //fprintf(stderr, "XID: %u\n", gtk_socket_get_id(m_socket));
    
    // Act as if there were a re-layer to put the widget in the right place
    doRelayer();
    doSetViewportGeometry(m_viewport_rect);
    doSetGeometry(m_rect);
    doSetVisible(ShouldShowLayer());
}

void OXTNativeLayerX11::doDetach()
{
    // We don't really detach; just stop showing the socket
    doSetVisible(false);
}

// We can't get a snapshot of X11 windows so override this to return false
bool OXTNativeLayerX11::GetCanRenderToContext()
{
	return false;
}

bool OXTNativeLayerX11::doPaint(OXTGContextRef p_context)
{
    return false;
}

void OXTNativeLayerX11::updateContainerGeometry()
{
	m_intersect_rect = OXTU_intersect_rect(m_viewport_rect, m_rect);

	OXTRectangle t_intersect_rect;
	t_intersect_rect = OXTNativeLayerX11ScaleRect(m_object, m_intersect_rect);

    // Clear any minimum size parameters for the GTK widgets
    gtk_widget_set_size_request(GTK_WIDGET(m_child_window), -1, -1);

    // Resize by adjusting the widget's containing GtkWindow
    gdk_window_move_resize(gtk_widget_get_window(GTK_WIDGET(m_child_window)), t_intersect_rect.x, t_intersect_rect.y, t_intersect_rect.width, t_intersect_rect.height);

    // We need to set the requested minimum size in order to get in-process GTK
    // widgets to re-size automatically. Unfortunately, that is the only widget
    // category that this works for... others need to do it themselves.
    gtk_widget_set_size_request(GTK_WIDGET(m_child_window), t_intersect_rect.width, t_intersect_rect.height);
}

void OXTNativeLayerX11::doSetViewportGeometry(const OXTRectangle &p_rect)
{
	m_viewport_rect = p_rect;
	updateContainerGeometry();
}

// IM-2016-01-21: [[ NativeLayer ]] Place the socket window relative to its
//    container, so only the visible area (clipped by any containing groups)
//    is displayed.
void OXTNativeLayerX11::doSetGeometry(const OXTRectangle& p_rect)
{
	m_rect = p_rect;
	updateContainerGeometry();
	
	OXTRectangle t_rect, t_intersect_rect;
	t_rect = OXTNativeLayerX11ScaleRect(m_object, m_rect);
	t_intersect_rect = OXTNativeLayerX11ScaleRect(m_object, m_intersect_rect);
	t_rect.x -= t_intersect_rect.x;
	t_rect.y -= t_intersect_rect.y;
	
    // Move the overlay window first, to ensure events don't get stolen

    // Clear any minimum size parameters for the GTK widgets
    gtk_widget_set_size_request(GTK_WIDGET(m_socket), -1, -1);
    
    // Resize the socket
    gdk_window_move_resize(gtk_widget_get_window(GTK_WIDGET(m_socket)), t_rect.x, t_rect.y, t_rect.width, t_rect.height);
    
    // We need to set the requested minimum size in order to get in-process GTK
    // widgets to re-size automatically. Unfortunately, that is the only widget
    // category that this works for... others need to do it themselves.
    gtk_widget_set_size_request(GTK_WIDGET(m_socket), t_rect.width, t_rect.height);
    
    // Update the contained window too
    GdkWindow* t_remote;
    t_remote = gtk_socket_get_plug_window(m_socket);
    if (t_remote != NULL)
        gdk_window_move_resize(t_remote, t_rect.x, t_rect.y, t_rect.width, t_rect.height);
}

void OXTNativeLayerX11::doSetVisible(bool p_visible)
{
    if (p_visible)
        gtk_widget_show(GTK_WIDGET(m_child_window));
    else
    {
        // OXT-Beyond: The stack has the keyboard first, if this has it (a page that was
        // clicked). The X server would give it to the window around one that goes, but with
        // that one's end to none: once the stack closed, GNOME's window manager left it there,
        // and no other stack could be typed into until it was clicked.
        GdkWindow *t_window = getStackGdkWindow();
        if (m_child_window != NULL && t_window != NULL)
            OXTLinuxTakeKeyboardFrom(gtk_widget_get_window(GTK_WIDGET(m_child_window)), t_window);

        gtk_widget_hide(GTK_WIDGET(m_child_window));
    }

	if (p_visible)
		doSetGeometry(m_object->getrect());
		
	updateInputShape();
}

void OXTNativeLayerX11::doRelayer()
{
    // Ensure that the input mask for the widget is up to date
    updateInputShape();
    
    // Insert the widget in the correct place (but only if the card is current)
    if (isAttached() && m_object->getstack()->getcard() == m_object->getstack()->getcurcard())
    {
        // OXT-Beyond: The one that it goes below. All of them are in the stack's window, those of
        // groups too. With none above it, it is the one in front. (It went behind all the others.)
        OXTObject *t_before = m_object;
        GtkWindow *t_before_window = NULL;
        while (t_before_window == NULL && (t_before = findNextLayerAboveOnCard(t_before)) != NULL)
            // (one that has not been shown yet has no window)
            t_before_window = reinterpret_cast<OXTNativeLayerX11*>(t_before->getNativeLayer())->m_child_window;

        GdkWindow *t_window = gtk_widget_get_window(GTK_WIDGET(m_child_window));
        if (t_before_window != NULL)
            gdk_window_restack(t_window, gtk_widget_get_window(GTK_WIDGET(t_before_window)), FALSE);
        else
            gdk_window_raise(t_window);

#ifdef _LINUX_GTK3
        // GTK 3 cuts out of a window what those above it cover, but does not see to that when they
        // change places. It does when a window's shape is set (to all of it here, and to none).
        GdkRectangle t_all = { 0, 0, INT16_MAX, INT16_MAX };
        GdkRegion *t_shape = gdk_region_new();
        gdk_region_union_with_rect(t_shape, &t_all);
        gdk_window_shape_combine_region(t_window, t_shape, 0, 0);
        gdk_window_shape_combine_region(t_window, NULL, 0, 0);
        gdk_region_destroy(t_shape);
#endif
    }
}

////////////////////////////////////////////////////////////////////////////////

bool OXTNativeLayerX11::GetNativeView(void *&r_view)
{
    r_view = (void*)m_widget_xid;
    return true;
}

////////////////////////////////////////////////////////////////////////////////

GdkWindow* OXTNativeLayerX11::getStackGdkWindow()
{
    return m_object->getstack()->getwindow();
}

////////////////////////////////////////////////////////////////////////////////

OXTNativeLayer* OXTNativeLayer::CreateNativeLayer(OXTObject *p_object, void *p_native_view)
{
    return new OXTNativeLayerX11(p_object, (x11::Window)p_native_view);
}

bool OXTNativeLayer::CreateNativeContainer(OXTObject *p_object, void *&r_view)
{
	return false;
}

void OXTNativeLayer::ReleaseNativeView(void *p_view)
{
}

////////////////////////////////////////////////////////////////////////////////
