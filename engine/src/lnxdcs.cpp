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
   Seth Morrow (2026), Mark Wieder (2026) and Emily-Elizabeth Howard (2026);
   its Git history and CHANGELOG.md say what changed. */

//
// ScreenDC display specific functions
//

#include "lnxprefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "dispatch.h"
#include "image.h"
#include "stack.h"
#include "util.h"

#include "stacklst.h"

#include "sellst.h"

#include "globals.h"
#include "inputstate.h"
#include "exec.h"
#include "interface-settings.h"

#include "mctheme.h"
#include "osspec.h"

#include "lnx-appearance.h"
#include "lnxdc.h"
#include "diagnostics.h"
#include "graphics_util.h"

#include "license.h"
#include "revbuild.h"
#include "mode.h"
#include "variable.h"

#include <fcntl.h>
#include <sys/shm.h>

#include <libgnomevfs/gnome-vfs.h>
#include <libgnomevfs/gnome-vfs-utils.h>

namespace x11
{
#include <X11/extensions/Xv.h>
#include <X11/extensions/Xvlib.h>
}

#include <gdk/gdkkeysyms.h>

#undef STARTMSGS

#define REQUEST_SIZE 32   // size of request header for X calls
#define MAX_POINTS 8096U   // number of points in polygon
#define ICON_SIZE 48
#define XYCUTOFF 4        // plane based or packed pixel

////////////////////////////////////////////////////////////////////////////////

GdkDisplay *MCdpy;

GdkAtom MCdndselectionatom;

////////////////////////////////////////////////////////////////////////////////

extern "C" int initialise_required_weak_link_X11();
extern "C" int initialise_required_weak_link_gobject();
extern "C" int initialise_required_weak_link_gdk();
extern "C" int initialise_required_weak_link_gdk_pixbuf();
extern "C" int initialise_required_weak_link_cairo();

extern "C" int initialise_weak_link_gtk(void);
extern "C" int initialise_weak_link_gtk_color_dialog(void);
extern "C" int initialise_weak_link_gtk_file_dialog(void);
extern "C" int initialise_weak_link_gtk_print_dialog(void);
extern "C" int initialise_weak_link_gnome_vfs ( void ) ;
extern "C" int initialise_weak_link_libgnome ( void ) ;
extern "C" int initialise_weak_link_libgnome ( void ) ;
extern "C" int initialise_weak_link_libxv ( void ) ;

////////////////////////////////////////////////////////////////////////////////

static uint4 cmap_scale[17] =
    {
        65535, 65535, 21845, 9362,
        4369,  2114,  1040,  516,
        257,   128,    64,   32,
        16,     8,     4,    2,   1
    };

////////////////////////////////////////////////////////////////////////////////

void MCScreenDC::setupcolors()
{
	ncolors = MCU_min(gdk_visual_get_colormap_size(vis), MAX_CELLS);
	colors = new (nothrow) MCColor[ncolors];
    colornames = new (nothrow) MCStringRef[ncolors];
	allocs = new (nothrow) int2[ncolors];
	int2 i;
	for (i = 0 ; i < ncolors ; i++)
	{
        colornames[i] = MCValueRetain(kMCEmptyString);
		allocs[i] = 0;
	}
}

GdkScreen* MCScreenDC::getscreen()
{
	return gdk_visual_get_screen(vis);
}

#ifndef _LINUX_GTK3
GdkColormap* MCScreenDC::getcmap()
{
	return cmap;
}
#endif

GdkVisual* MCScreenDC::getvisual()
{
	return vis;
}

extern "C"
{
void gtk_main_do_event(GdkEvent*);
}

void gdk_event_fn(GdkEvent *p_event, gpointer dc)
{
    // Let GTK know about the event (needed so it can drive its Save As
    // dialogues and the like)
    gtk_main_do_event(p_event);
    
    //fprintf(stderr, "gdk_event_fn\n");
    ((MCScreenDC*)dc)->EnqueueEvent(gdk_event_copy(p_event));
}

void gdk_event_fn_lost(void*)
{
    ;
}

// Functions for re-directing GTK IM context signals
static void on_commit(GtkIMContext *p_context, gchar *p_str, gpointer p_data)
{
    ((MCScreenDC*)p_data)->IME_OnCommit(p_context, p_str);
}
static gboolean on_delete_surrounding(GtkIMContext *p_context, gint p_offset, gint p_count, gpointer p_data)
{
    return ((MCScreenDC*)p_data)->IME_OnDeleteSurrounding(p_context, p_offset, p_count);
}
static void on_preedit_changed(GtkIMContext *p_context, gpointer p_data)
{
    ((MCScreenDC*)p_data)->IME_OnPreeditChanged(p_context);
}
static void on_preedit_end(GtkIMContext *p_context, gpointer p_data)
{
    ((MCScreenDC*)p_data)->IME_OnPreeditEnd(p_context);
}
static void on_preedit_start(GtkIMContext *p_context, gpointer p_data)
{
    ((MCScreenDC*)p_data)->IME_OnPreeditStart(p_context);
}
static void on_retrieve_surrounding(GtkIMContext *p_context, gpointer p_data)
{
    ((MCScreenDC*)p_data)->IME_OnRetrieveSurrounding(p_context);
}

void MCLinuxInitGDK(void)
{
#ifdef _LINUX_GTK3
    // The engine is an X11 application (on Wayland too, through Xwayland)
    gdk_set_allowed_backends("x11");
    
    // GDK 3 would take its events from the XInput extension, with smooth
    // scrolling and touch sequences that GDK 2 never sent. The core events are
    // the ones the engine's event loop has always had.
    gdk_disable_multidevice();
#endif
    
    gdk_init(0, NULL);
    
#ifdef _LINUX_GTK3
    // The engine scales its windows itself (MCLinuxReadDesktopScale), in the
    // screen's pixels: GDK must not scale them again
    x11::gdk_x11_display_set_window_scale(gdk_display_get_default(), 1);
#endif
}

static bool s_has_libgnome = false;

bool MCLinuxHasLibGnome(void)
{
	return s_has_libgnome;
}

#ifdef _LINUX_GTK3
// OXT-Beyond: The visual of the screen's root window, or nullptr. GTK 3 takes
// another one for windows where it finds one that suits OpenGL better, with a
// colormap of its own. The engine's windows have the root window's, as with
// GTK 2: an external that is given the windowID can put a window into one of
// them that takes its visual or its colormap from the window around it, and
// the server refuses that when the two have different visuals.
static GdkVisual *MCLinuxGetRootVisual(x11::Display *p_display, GdkScreen *p_screen)
{
    x11::XWindowAttributes t_attributes;
    if (x11::XGetWindowAttributes(p_display, x11::gdk_x11_drawable_get_xid(gdk_screen_get_root_window(p_screen)), &t_attributes) == 0)
        return nullptr;
    
    return x11::gdk_x11_screen_lookup_visual(p_screen, t_attributes.visual->visualid);
}
#endif

Boolean MCScreenDC::open()
{
	// We require GDK in order to do any windowing at all
    initialise_required_weak_link_X11();
    initialise_required_weak_link_gobject();
    initialise_required_weak_link_gdk();
    initialise_required_weak_link_gdk_pixbuf();
    initialise_required_weak_link_cairo();
    
    MCLinuxInitGDK();
    //gdk_threads_init();
    
    const char *t_display_name = X_get_screen_options() . display_name;
    if (t_display_name == NULL)
        t_display_name = gdk_get_display();
    
	if ((dpy = gdk_display_open(t_display_name)) == NULL)
	{
		MCDiagnosticsWriteEngineLine("Can't open display %s", t_display_name);
		MCresult -> sets("can't open the display");
		return False;
	}

#ifdef _LINUX_GTK3
    // As for the default display (MCLinuxInitGDK)
    x11::gdk_x11_display_set_window_scale(dpy, 1);
#endif

    // Build the class name
    MCAutoStringRef t_class_name;
    MCAutoStringRefAsUTF8String t_class_name_utf8;
    bool t_community;
    t_community = MClicenseparameters.license_class == kMCLicenseClassCommunity;
    
    /* UNCHECKED */ MCStringCreateMutable(0, &t_class_name);
    /* UNCHECKED */ MCStringAppendFormat(*t_class_name, "%s%s_%s", MCapplicationstring, t_community ? "community" : "", MC_BUILD_ENGINE_SHORT_VERSION);
    /* UNCHECKED */ MCStringFindAndReplaceChar(*t_class_name, '.', '_', kMCStringOptionCompareExact);
    /* UNCHECKED */ MCStringFindAndReplaceChar(*t_class_name, '-', '_', kMCStringOptionCompareExact);
    // OXT-Beyond: the IDE's class takes its launcher's suffix, as its
    // windows' does (MCLinuxAppendWindowClassSuffix in lnxmisc.cpp)
    if (MCModeGetEnvironmentType() == kMCModeEnvironmentTypeEditor)
    {
        extern bool MCLinuxAppendWindowClassSuffix(MCStringRef x_class);
        /* UNCHECKED */ MCLinuxAppendWindowClassSuffix(*t_class_name);
    }
    /* UNCHECKED */ t_class_name_utf8.Lock(*t_class_name);
    
    // Used to load the icon and other desktop properties
    gdk_set_program_class(*t_class_name_utf8);
    
    // The GLib event loop calls this function to respond to GDK events.
    // Unfortunately, when GTK gets initied, it will try to steal this from us.
    gdk_event_handler_set(&gdk_event_fn, gpointer(this), &gdk_event_fn_lost);
    
    x11::Display* XDisplay;
    XDisplay = x11::gdk_x11_display_get_xdisplay(dpy);
    
    GdkScreen *t_screen;
    t_screen = gdk_display_get_default_screen(dpy);
    
    // OXT-Beyond: [[ HiDPI ]] Read the desktop's scale before any window is
    // made (MCResInitPixelScaling, which runs after this, depends on it).
    MCLinuxReadDesktopScale(dpy);
    
    {
        MCAutoStringRef t_displayname;
        MCNewAutoNameRef t_displayname_asname;
        if (MCStringCreateWithSysString(gdk_display_get_name(dpy),
                                        &t_displayname) &&
            MCNameCreate(*t_displayname, &t_displayname_asname))
        {
            displayname.Reset(t_displayname_asname.Take());
        }
    }
	{
        MCAutoStringRef t_vendor_string, t_vendor;
        MCNewAutoNameRef t_vendorname;
        if (MCStringCreateWithSysString(x11::XServerVendor(XDisplay), &t_vendor) &&
            MCStringFormat(&t_vendor_string, "%@ %d", *t_vendor,
                           x11::XVendorRelease(XDisplay)) &&
            MCNameCreate(*t_vendor_string, &t_vendorname))
        {
            vendorname.Reset(t_vendorname.Take());
        }
	}
	
#ifdef SYNCMODE
    // TODO: equivalent in GDK?
	XSynchronize(dpy, True);
	XSync ( dpy, False ) ;
#ifdef STARTMSGS
	fprintf(stderr, "Xserver sync on\n");
#endif
#endif
		
    uint32_t t_visual_id = X_get_screen_options() . visual_id;
    if (t_visual_id != 0)
    {
        // An explicit visual ID was specified on the command line. Get it.
        vis = x11::gdk_x11_screen_lookup_visual(t_screen, t_visual_id);
        
        if (vis == NULL)
        {
            MCDiagnosticsWriteEngineLine("Bad visual id %x", t_visual_id);
            t_visual_id = 0;
        }
        else
        {
            // What type of visual are we dealing with?
            switch (gdk_visual_get_visual_type(vis))
            {
                case GDK_VISUAL_STATIC_GRAY:
                case GDK_VISUAL_STATIC_COLOR:
                {
#ifndef _LINUX_GTK3
                    cmap = gdk_colormap_new(vis, FALSE);
#endif
                    setupcolors();
                    break;
                }
                    
                case GDK_VISUAL_TRUE_COLOR:
                {
#ifndef _LINUX_GTK3
                    cmap = gdk_colormap_new(vis, FALSE);
#endif
                    
                    gint t_redshift, t_greenshift, t_blueshift;
                    gint t_redbits, t_greenbits, t_bluebits;
                    gdk_visual_get_red_pixel_details(vis, NULL, &t_redshift, &t_redbits);
                    gdk_visual_get_green_pixel_details(vis, NULL, &t_greenshift, &t_greenbits);
                    gdk_visual_get_blue_pixel_details(vis, NULL, &t_blueshift, &t_bluebits);
                    redshift = t_redshift;
                    greenshift = t_greenshift;
                    blueshift = t_blueshift;
                    redbits = t_redbits;
                    greenbits = t_greenbits;
                    bluebits = t_bluebits;
                    
                    break;
                }
                    
                case GDK_VISUAL_DIRECT_COLOR:
                {
#ifndef _LINUX_GTK3
                    GdkColor defs[256];
                    cmap = gdk_colormap_new(vis, TRUE);
#endif
                    guint32 t_redmask, t_greenmask, t_bluemask;
                    gint t_redshift, t_greenshift, t_blueshift;
                    gint t_redbits, t_greenbits, t_bluebits;
                    gdk_visual_get_red_pixel_details(vis, &t_redmask, &t_redshift, &t_redbits);
                    gdk_visual_get_green_pixel_details(vis, &t_greenmask, &t_greenshift, &t_greenbits);
                    gdk_visual_get_blue_pixel_details(vis, &t_bluemask, &t_blueshift, &t_bluebits);
                    redshift = t_redshift;
                    greenshift = t_greenshift;
                    blueshift = t_blueshift;
                    redbits = t_redbits;
                    greenbits = t_greenbits;
                    bluebits = t_bluebits;
                    
#ifdef _LINUX_GTK3
                    // GDK 3 gives the visual's windows a colormap of its own
                    break;
#else
                    uint4 r_scale = cmap_scale[redbits];
                    uint4 g_scale = cmap_scale[greenbits];
					uint4 b_scale = cmap_scale[bluebits];
					uint4 rmsk = (1 << redbits) - 1;
					uint4 gmsk = (1 << greenbits) - 1;
					uint4 bmsk = (1 << bluebits) - 1;
					for(int i = 0 ; i < gdk_visual_get_colormap_size(vis) ; i++)
					{
						defs[i].pixel = (i << redshift & t_redmask)
							| (i << greenshift & t_greenmask)
							| (i << blueshift & t_bluemask);
						defs[i].red   = (i & rmsk) * r_scale;
						defs[i].green = (i & gmsk) * g_scale;
						defs[i].blue  = (i & bmsk) * b_scale;
					}
                    gdk_colors_store(cmap, defs, gdk_visual_get_colormap_size(vis));
#endif
                }
                    
                case GDK_VISUAL_GRAYSCALE:
                {
                    // Create a grayscale colormap with a linear ramp
#ifndef _LINUX_GTK3
                    cmap = gdk_colormap_new(vis, TRUE);
#endif
                    setupcolors();
#ifndef _LINUX_GTK3
                    GdkColor *t_colors;
                    if (!MCMemoryNewArray(ncolors, t_colors))
                    {
                      return False;
                    }
                    
                    for (int i = 0 ; i < ncolors ; i++)
                    {
                        colors[i].red = colors[i].green = colors[i].blue = i * MAXUINT2 / ncolors;
                        t_colors[i].red = t_colors[i].green = t_colors[i].blue = i * MAXUINT2 / ncolors;
                        t_colors[i].pixel = i;
                    }
                    gdk_colors_store(cmap, t_colors, ncolors);
                    MCMemoryDelete(t_colors);
#endif
                    break;
                }
                    
                case GDK_VISUAL_PSEUDO_COLOR:
                {
                    // Each stack uses its own colormap
#ifndef _LINUX_GTK3
                    cmap = gdk_colormap_new(vis, FALSE);
#endif
                    setupcolors();
                    MCExecContext ctxt(nil, nil, nil);
                    MCLegacySetPrivateColors(ctxt, true);
                    break;
                }
            }
        }
    }

	if (t_visual_id == 0)
	{
        // If the screen is composited, we can expect alpha values to work
        if (gdk_screen_is_composited(t_screen))
        {
            // Get an RGBA visual to use
#ifdef STARTMSGS
			fprintf(stderr, "Composite window manager detected. Trying to use RGBA visual.\n");
#endif
            vis = gdk_screen_get_rgba_visual(t_screen);
#ifndef _LINUX_GTK3
            cmap = gdk_screen_get_rgba_colormap(t_screen);
#endif
        }
        
        // If getting the RGBA visual fails, or we are not composited, then
        // use the default visual.
        if (vis == nullptr)
        {
            // Get the default visual and colormap
#ifdef _LINUX_GTK3
            vis = MCLinuxGetRootVisual(XDisplay, t_screen);
            if (vis == nullptr)
                vis = gdk_screen_get_system_visual(t_screen);
#else
            vis = gdk_screen_get_system_visual(t_screen);
            cmap = gdk_screen_get_system_colormap(t_screen);
#endif
        }
        
#ifndef _LINUX_GTK3
        // If getting the system visual fails then use the rgb visual.
        // (GDK 3 always has a system visual, and no rgb one.)
        if (vis == nullptr)
        {
            vis = gdk_screen_get_rgb_visual(t_screen);
            cmap = gdk_screen_get_rgb_colormap(t_screen);
        }
#endif

		if (gdk_visual_get_visual_type(vis) == GDK_VISUAL_TRUE_COLOR)
		{
            gint t_redshift, t_greenshift, t_blueshift;
            gint t_redbits, t_greenbits, t_bluebits;
            gdk_visual_get_red_pixel_details(vis, NULL, &t_redshift, &t_redbits);
            gdk_visual_get_green_pixel_details(vis, NULL, &t_greenshift, &t_greenbits);
            gdk_visual_get_blue_pixel_details(vis, NULL, &t_blueshift, &t_bluebits);
            redshift = t_redshift;
            greenshift = t_greenshift;
            blueshift = t_blueshift;
            redbits = t_redbits;
            greenbits = t_greenbits;
            bluebits = t_bluebits;
		}
		else
		{
			setupcolors();
		}
	}
	
    // Temporarily create a window so we can get a GC for vis
    GdkWindowAttr gdkwa;
    gdkwa.event_mask = GDK_ALL_EVENTS_MASK & ~GDK_POINTER_MOTION_HINT_MASK;
    gdkwa.x = gdkwa.y = gdkwa.width = gdkwa.height = 8;
    gdkwa.visual = vis;
#ifndef _LINUX_GTK3
    gdkwa.colormap = cmap;
#endif
    gdkwa.wclass = GDK_INPUT_OUTPUT;
    gdkwa.window_type = GDK_WINDOW_TOPLEVEL;
    
    // Create the NULL window
    NULLWindow = gdk_window_new(gdk_screen_get_root_window(t_screen),
                                &gdkwa,
                                GDK_WA_X|GDK_WA_Y|GDK_WA_VISUAL);

	black_pixel.red = black_pixel.green = black_pixel.blue = 0;
	white_pixel.red = white_pixel.green = white_pixel.blue = MAXUINT2;

	MCdpy = dpy;

    /*GdkPixmap *cdata = gdk_pixmap_new(getroot(), 16, 16, 1);
    GdkPixmap *cmask = gdk_pixmap_new(getroot(), 16, 16, 1);
    gdk_gc_set_foreground(gc1, &t_color);
    gdk_draw_rectangle(cdata, gc1, TRUE, 0, 0, 16, 16);
    gdk_draw_rectangle(cmask, gc1, TRUE, 0, 0, 16, 16);
    t_color.pixel = 1;
    gdk_gc_set_foreground(gc1, &t_color);*/
    
    MCColor c;
    c.red = c.green = c.blue = 0x0;
    
    //g_object_unref(cdata);
    //g_object_unref(cmask);
    
	MCSystemColorSettings t_colors;
	t_colors = MCInterfaceSystemColorSettings();
	t_colors . accent_color = t_colors . hilite_color;
	t_colors . selection_handle_color = black_pixel;
	MCInterfaceChangeSystemColors(t_colors);
	gray_pixel.red = gray_pixel.green = gray_pixel.blue = 0x8080;

	background_pixel.red = background_pixel.green = background_pixel.blue = 0xdcdc;
	if (MCThemeGetCurrent() && MCThemeGetCurrent()->getthemeid() == LF_NATIVEGTK)
		MCThemeGetCurrent()->load();
	opened = True;
	int2 x, y;
	querymouse(x, y);

	MCInterfaceChangeWindowBoundingRect(MCRectangleMake(0, 0, getwidth(), getheight()));
	watchdisplays();
	
	m_has_native_theme = m_has_gtk = initialise_weak_link_gtk() != 0;
	
	if (m_has_native_theme)
	{
		m_has_native_color_dialogs = initialise_weak_link_gtk_color_dialog() != 0;
		m_has_native_file_dialogs = initialise_weak_link_gtk_file_dialog() != 0;
		m_has_native_print_dialogs = initialise_weak_link_gtk_print_dialog() != 0;
	}

    // If we have GTK, we can make use of the GTK IME support
    if (m_has_gtk)
    {
        m_im_context = gtk_im_multicontext_new();
        
        // Set up the signals for the IM context
        g_signal_connect(m_im_context, "commit", G_CALLBACK(&on_commit), this);
        g_signal_connect(m_im_context, "delete-surrounding", G_CALLBACK(&on_delete_surrounding), this);
        g_signal_connect(m_im_context, "preedit-changed", G_CALLBACK(&on_preedit_changed), this);
        g_signal_connect(m_im_context, "preedit-end", G_CALLBACK(&on_preedit_end), this);
        g_signal_connect(m_im_context, "preedit-start", G_CALLBACK(&on_preedit_start), this);
        g_signal_connect(m_im_context, "retrieve-surrounding", G_CALLBACK(&on_retrieve_surrounding), this);
    }
		
	if ( initialise_weak_link_gnome_vfs() != 0 )
	{
		s_has_libgnome = initialise_weak_link_libgnome() != 0;
		gnome_vfs_init();
	}
    
    // There are also some atoms that we need to set up
    MCdndselectionatom = gdk_atom_intern_static_string("XdndSelection");

	return True; 
}

// Defined in xans.cpp
extern void gtk_file_tidy_up ( void );

//XDND
extern void MCLinuxDragAndDropFinalize();

Boolean MCScreenDC::close(Boolean force)
{
	// TODO - We may need to do clipboard persistance here
	
	// OXT-Beyond: the stacks have just stopped being the backdrop's
	// (assignbackdrop). Mutter, GNOME's window manager, then looks for the
	// window that the group of each goes by, and crashed when the app had
	// taken that one away by the time it did. In a Wayland session all that
	// the user has open goes with it.
	if (backdrop != DNULL)
	{
		extern void MCLinuxWaitForWindowManager(GdkWindow *p_window);
		MCLinuxWaitForWindowManager(NULLWindow);
	}
	
	destroybackdrop();
    gdk_window_destroy(NULLWindow);
    
    gdk_display_flush(dpy);

	//XDND
	MCLinuxDragAndDropFinalize();
	
	m_selection_transfers.Clear();
	
    // OXT-Beyond: the events that nobody has taken, while there is a display. (An
    // event has a hold on its window. The last one of a window that a script had
    // deleted let go of it after this, and that crashed the app as it quit.)
    while (pendingevents != NULL)
        delete (MCEventnode *)pendingevents->remove(pendingevents);
	
    gdk_display_close(dpy);
	
	opened = False;
	
	gtk_file_tidy_up () ;

	return True;
}

MCNameRef MCScreenDC::getdisplayname()
{
	return *displayname;
}


uint2 MCScreenDC::getdepth(void)
{
	if (gdk_visual_get_depth(vis) < 24)
		return 32;
	
	return gdk_visual_get_depth(vis);
}

void MCScreenDC::grabpointer(Window w)
{
    gdk_pointer_grab(w, False,
                     GdkEventMask(GDK_POINTER_MOTION_MASK|GDK_BUTTON_PRESS_MASK|GDK_BUTTON_RELEASE_MASK),
                     NULL, NULL, MCInputGetEventTime());
}

void MCScreenDC::ungrabpointer()
{
	gdk_display_pointer_ungrab(dpy, MCInputGetEventTime());
}

// OXT-Beyond: [[ HiDPI ]] The screen's width in logical coords (as on Windows)
uint16_t MCScreenDC::platform_getwidth(void)
{
	MCGFloat t_scale;
	t_scale = MCLinuxGetLogicalToScreenScale();
	if (t_scale == 1.0)
		return device_getwidth();
	return (uint16_t)(device_getwidth() / t_scale);
}

uint16_t MCScreenDC::device_getwidth(void)
{
	return gdk_screen_get_width(getscreen());
}

// OXT-Beyond: [[ HiDPI ]] The screen's height in logical coords (as on Windows)
uint16_t MCScreenDC::platform_getheight(void)
{
	MCGFloat t_scale;
	t_scale = MCLinuxGetLogicalToScreenScale();
	if (t_scale == 1.0)
		return device_getheight();
	return (uint16_t)(device_getheight() / t_scale);
}

uint16_t MCScreenDC::device_getheight(void)
{
	return gdk_screen_get_height(getscreen());
}

uint2 MCScreenDC::getwidthmm()
{
	return gdk_screen_get_width_mm(getscreen());
}

uint2 MCScreenDC::getheightmm()
{
	return gdk_screen_get_height_mm(getscreen());
}

// MW-2005-09-24: We shouldn't be accessing the display structure like this
//   so use the XMaxRequestSize() call instead
uint2 MCScreenDC::getmaxpoints()
{
	return MCU_min(x11::XMaxRequestSize(x11::gdk_x11_display_get_xdisplay(dpy)) - REQUEST_SIZE, MAX_POINTS);
}

uint2 MCScreenDC::getvclass()
{
	switch (gdk_visual_get_visual_type(vis))
    {
        case GDK_VISUAL_STATIC_GRAY:
            return StaticGray;
            
        case GDK_VISUAL_GRAYSCALE:
            return GrayScale;
            
        case GDK_VISUAL_STATIC_COLOR:
            return StaticColor;
            
        case GDK_VISUAL_PSEUDO_COLOR:
            return PseudoColor;
            
        case GDK_VISUAL_TRUE_COLOR:
            return TrueColor;
            
        case GDK_VISUAL_DIRECT_COLOR:
            return DirectColor;
            
        default:
            MCAssert(false);
            return 0;
    }
}

// OXT-Beyond: the systemAppearance on Linux. "light", as it always was,
// unless a script has set the useDesktopAppearance to true: then the
// desktop's light or dark setting (lnx-appearance.h), which needs GTK
void MCScreenDC::getsystemappearance(MCSystemAppearance &r_appearance)
{
	if (MCInterfaceWindowSettings() . use_desktop_appearance && m_has_gtk && MCLinuxDesktopPrefersDark())
		r_appearance = kMCSystemAppearanceDark;
	else
		r_appearance = kMCSystemAppearanceLight;
}

void MCScreenDC::sync(Window w)
{
	gdk_display_sync(dpy);
}

void MCScreenDC::flush(Window w)
{
	gdk_display_flush(dpy);
}

void MCScreenDC::beep()
{
	gdk_beep();
}

void MCScreenDC::freepixmap(Pixmap &pixmap)
{
#ifdef _LINUX_GTK3
	if (pixmap != nullptr)
	{
		cairo_surface_destroy(pixmap);
		pixmap = nullptr;
	}
#else
	if (pixmap != DNULL)
	{
		g_object_unref(pixmap);
		pixmap = DNULL;
	}
#endif
}

Pixmap MCScreenDC::createpixmap(uint2 width, uint2 height,
                                uint2 depth, Boolean purge)
{
#ifdef _LINUX_GTK3
	// A pixmap of the depth of the engine's windows, which is what the depths
	// that are asked for come to below
	return gdk_window_create_similar_surface(NULLWindow,
	                                         gdk_visual_get_depth(vis) == 32 ? CAIRO_CONTENT_COLOR_ALPHA : CAIRO_CONTENT_COLOR,
	                                         width, height);
#else
	if (depth == 0 || depth == 32)
	{
		if (gdk_visual_get_depth(vis) == 24)
			depth = 24;
		else
			depth = 32;
	}
	
    GdkPixmap *pm = gdk_pixmap_new(getroot(), width, height, depth);
	assert ( pm != DNULL ) ;
	
	// (It has the root's colormap only where that has this depth. Without one nothing can be
	// drawn into it)
	if (depth == gdk_visual_get_depth(vis))
		gdk_drawable_set_colormap(pm, cmap);
	
	return pm;
#endif
}

MCBitmap *MCScreenDC::createimage(uint16_t depth, uint16_t width, uint16_t height, bool set, uint8_t value)
{
    // NOTE:
    //  The specified depth is completely ignored and a 32-bit RGBA image is
    //  always created. GdkPixbuf doesn't work well with 1-bit images.
    
    // Create a new bitmap
    GdkPixbuf *t_image;
    t_image = gdk_pixbuf_new(GDK_COLORSPACE_RGB, TRUE, 8, width, height);
    
    if (set && t_image != nil)
        memset(gdk_pixbuf_get_pixels(t_image), value, gdk_pixbuf_get_byte_length(t_image));
    
    return (MCBitmap*)t_image;
}

void MCScreenDC::destroyimage(MCBitmap *image)
{
    g_object_unref(image);
}

#ifndef _LINUX_GTK3
void MCScreenDC::putimage(Drawable d, MCBitmap *source, int2 sx, int2 sy,
                          int2 dx, int2 dy, uint2 w, uint2 h)
{
	if (d == nil)
		return;

    // If we use gdk_draw_pixbuf, the pixbuf gets blended with the existing
    // contents of the window - something that we definitely do not want. We
    // need to use Cairo directly to do the drawing to the window surface.
    cairo_t *t_cr = gdk_cairo_create(d);
    cairo_set_operator(t_cr, CAIRO_OPERATOR_SOURCE);
    cairo_rectangle(t_cr, dx, dy, w, h);
    cairo_clip(t_cr);
    gdk_cairo_set_source_pixbuf(t_cr, source, dx-sx, dy-sy);
    cairo_paint(t_cr);
    cairo_destroy(t_cr);
}

#endif

void MCScreenDC::getbeep(uint4 which, int4& r_value)
{
    // There doesn't seem to be a way to do this with GDK...
    x11::XKeyboardState values;
    x11::XGetKeyboardControl(x11::gdk_x11_display_get_xdisplay(dpy), &values);
	switch (which)
	{
	case P_BEEP_LOUDNESS:
		r_value = values.bell_percent;
		break;
	case P_BEEP_PITCH:
		r_value = values.bell_pitch;
		break;
	case P_BEEP_DURATION:
		r_value = values.bell_duration;
		break;
	}
}


void MCScreenDC::setbeep(uint4 which, int4 beep)
{
	// There doesn't seem to be a way to do this with GDK...
    x11::XKeyboardControl control;
	switch (which)
	{
	case P_BEEP_LOUDNESS:
		beep = MCU_min(beep, 100);
		control.bell_percent = beep;
        x11::XChangeKeyboardControl(x11::gdk_x11_display_get_xdisplay(dpy), KBBellPercent, &control);
		break;
	case P_BEEP_PITCH:
		control.bell_pitch = beep;
		x11::XChangeKeyboardControl(x11::gdk_x11_display_get_xdisplay(dpy), KBBellPitch, &control);
		break;
	case P_BEEP_DURATION:
		control.bell_duration = beep;
		x11::XChangeKeyboardControl(x11::gdk_x11_display_get_xdisplay(dpy), KBBellDuration, &control);

		break;
	}
}

MCNameRef MCScreenDC::getvendorname(void)
{
	return *vendorname;
}

uint2 MCScreenDC::getpad()
{
	// No longer seems to be necessary
    return 32;
}

Window MCScreenDC::getroot()
{
	return gdk_screen_get_root_window(gdk_display_get_default_screen(dpy));
}

Bool MCScreenDC::is_composite_wm ( int screen_id ) 
{
    return gdk_display_supports_composite(dpy);
}
