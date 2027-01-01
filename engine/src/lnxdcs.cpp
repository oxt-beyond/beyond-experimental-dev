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
#include "scriptresult.h"
#include "inputstate.h"
#include "exec.h"
#include "interface-settings.h"

#include "oxttheme.h"
#include "osspec.h"

#include "lnx-appearance.h"
#include "lnx-inputwait.h"
#include "lnxdc.h"
#include "diagnostics.h"
#include "graphics_util.h"

#include "license.h"
#include "oxtbuild.h"
#include "mode.h"
#include "variable.h"

#include <fcntl.h>
#include <sys/shm.h>

#include <algorithm>
#include <memory>
#include <string>

#include <libgnomevfs/gnome-vfs.h>
#include <libgnomevfs/gnome-vfs-utils.h>

namespace x11
{
#include <X11/extensions/Xv.h>
#include <X11/extensions/Xvlib.h>
}

#include <gdk/gdkkeysyms.h>


#define REQUEST_SIZE 32   // size of request header for X calls
#define MAX_POINTS 8096U   // number of points in polygon
#define ICON_SIZE 48
#define XYCUTOFF 4        // plane based or packed pixel

////////////////////////////////////////////////////////////////////////////////

static GdkDisplay *s_display = nullptr;

GdkDisplay *OXTLinuxGetDisplay(void)
{
	return s_display;
}

GdkAtom OXTLinuxGetDragSelection(void)
{
	return gdk_atom_intern_static_string("XdndSelection");
}

////////////////////////////////////////////////////////////////////////////////

extern "C" int initialise_required_weak_link_X11();
extern "C" int initialise_required_weak_link_gobject();
extern "C" int initialise_required_weak_link_gdk();
extern "C" int initialise_required_weak_link_gdk_pixbuf();
extern "C" int initialise_required_weak_link_cairo();

extern "C" int initialise_weak_link_gio(void);
// (as GIO declares it: the GTK 2 engine is built without GIO's headers)
extern "C" gchar *g_content_type_guess(const gchar *p_name, const guchar *p_data, gsize p_data_size, gboolean *r_uncertain);
extern "C" int initialise_weak_link_gtk(void);
extern "C" int initialise_weak_link_gtk_color_dialog(void);
extern "C" int initialise_weak_link_gtk_file_dialog(void);
extern "C" int initialise_weak_link_gtk_print_dialog(void);
extern "C" int initialise_weak_link_gnome_vfs ( void ) ;
extern "C" int initialise_weak_link_libgnome ( void ) ;
extern "C" int initialise_weak_link_libgnome ( void ) ;
extern "C" int initialise_weak_link_libxv ( void ) ;

////////////////////////////////////////////////////////////////////////////////

#ifndef _LINUX_GTK3
static uint4 cmap_scale[17] =
    {
        65535, 65535, 21845, 9362,
        4369,  2114,  1040,  516,
        257,   128,    64,   32,
        16,     8,     4,    2,   1
    };
#endif

////////////////////////////////////////////////////////////////////////////////

GdkScreen* OXTScreenDC::getscreen()
{
	return gdk_visual_get_screen(vis);
}

#ifndef _LINUX_GTK3
GdkColormap* OXTScreenDC::getcmap()
{
	return cmap;
}
#endif

GdkVisual* OXTScreenDC::getvisual()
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
    ((OXTScreenDC*)dc)->EnqueueEvent(gdk_event_copy(p_event));
}

void gdk_event_fn_lost(void*)
{
    ;
}

// Functions for re-directing GTK IM context signals
static void on_commit(GtkIMContext *p_context, gchar *p_str, gpointer p_data)
{
    ((OXTScreenDC*)p_data)->IME_OnCommit(p_context, p_str);
}
static gboolean on_delete_surrounding(GtkIMContext *p_context, gint p_offset, gint p_count, gpointer p_data)
{
    return ((OXTScreenDC*)p_data)->IME_OnDeleteSurrounding(p_context, p_offset, p_count);
}
static void on_preedit_changed(GtkIMContext *p_context, gpointer p_data)
{
    ((OXTScreenDC*)p_data)->IME_OnPreeditChanged(p_context);
}
static void on_preedit_end(GtkIMContext *p_context, gpointer p_data)
{
    ((OXTScreenDC*)p_data)->IME_OnPreeditEnd(p_context);
}
static void on_preedit_start(GtkIMContext *p_context, gpointer p_data)
{
    ((OXTScreenDC*)p_data)->IME_OnPreeditStart(p_context);
}
static void on_retrieve_surrounding(GtkIMContext *p_context, gpointer p_data)
{
    ((OXTScreenDC*)p_data)->IME_OnRetrieveSurrounding(p_context);
}

// OXT-Beyond: A variable of the environment that GDK and GLib are not to see
// for as long as one of these is there. The programs that the engine starts do
// see it.
class OXTLinuxHideVariable
{
public:
	OXTLinuxHideVariable(const char *p_name)
		: m_name(p_name)
	{
		const char *t_value;
		t_value = getenv(m_name);
		m_value = t_value != NULL ? strdup(t_value) : NULL;
		if (m_value)
			unsetenv(m_name);
	}

	~OXTLinuxHideVariable(void)
	{
		if (m_value)
			setenv(m_name, *m_value, 1);
	}

private:
	const char *m_name;
	OXTAutoMallocPointer<char> m_value;
};

static bool OXTLinuxIsFolderInList(const std::string& p_list, const char *p_folder)
{
	for (size_t t_start = 0; t_start <= p_list.size(); )
	{
		size_t t_end = std::min(p_list.find(':', t_start), p_list.size());
		std::string t_entry = p_list.substr(t_start, t_end - t_start);
		// (with a slash at its end it is the same one)
		if (t_entry.substr(0, t_entry.find_last_not_of('/') + 1) == p_folder)
			return true;
		t_start = t_end + 1;
	}
	return false;
}

// OXT-Beyond: GTK finds its icons, the types of files and the settings of its
// dialogs in the folders that XDG_DATA_DIRS names. Without the variable GLib
// takes the system's two. A user who adds a folder to a variable that was not
// set has that one alone (":/opt/share"): with GTK 3 answer file ended the
// engine, and with GTK 2 its list had no icons. So GLib is shown the system's
// two as well, after the user's own, when it reads the variable: once for the
// folders, and once more for the types of files. The programs that the engine
// starts see it as it was.
static void OXTLinuxReadSharedFolders(void)
{
	const char *t_given;
	t_given = getenv("XDG_DATA_DIRS");
	if (t_given == NULL || *t_given == '\0')
		return;

	std::string t_list = t_given;
	for (const char *t_folder : { "/usr/local/share", "/usr/share" })
		if (!OXTLinuxIsFolderInList(t_list, t_folder))
			t_list = t_list + ":" + t_folder;
	if (t_list == t_given)
		return;

	OXTLinuxHideVariable t_hidden("XDG_DATA_DIRS");
	setenv("XDG_DATA_DIRS", t_list.c_str(), 1);
	g_get_system_data_dirs();
	if (initialise_weak_link_gio())
		g_free(g_content_type_guess("a.png", NULL, 0, NULL));
}

#ifdef _LINUX_GTK3
// What GDK 3 reads while it opens a display, and the engine has its own way with:
struct OXTLinuxHideFromGdk
{
	// [[ HiDPI ]] GDK makes the display's root window that many times smaller. It
	// keeps that size when the scale is set to 1 afterwards, and a picture of the
	// screen was black outside of it. The engine reads the scale itself
	// (OXTLinuxReadDesktopScale).
	OXTLinuxHideVariable scale;

	// The backends that GDK may take. It leaves out all but those that the engine
	// allows, which is X11's alone. So where a user has "wayland" there for the
	// other programs of the desktop, none was left and the engine did not start.
	// GDK 2 does not read this.
	OXTLinuxHideVariable backend;

	OXTLinuxHideFromGdk(void)
		: scale("GDK_SCALE"), backend("GDK_BACKEND")
	{
	}
};
#endif

GdkDisplay *OXTLinuxOpenDisplay(const char *p_name)
{
#ifdef _LINUX_GTK3
	OXTLinuxHideFromGdk t_hidden;
#endif

	GdkDisplay *t_display;
	t_display = gdk_display_open(p_name);

#ifdef _LINUX_GTK3
	// The engine scales its windows itself (OXTLinuxReadDesktopScale), in the
	// screen's pixels: GDK must not scale them again
	if (t_display != NULL)
		x11::gdk_x11_display_set_window_scale(t_display, 1);
#endif

	return t_display;
}

void OXTLinuxInitGDK(void)
{
	OXTLinuxReadSharedFolders();

#ifdef _LINUX_GTK3
	OXTLinuxHideFromGdk t_hidden;
    
    // The engine is an X11 application (on Wayland too, through Xwayland)
    gdk_set_allowed_backends("x11");
    
    // GDK 3 would take its events from the XInput extension, with smooth
    // scrolling and touch sequences that GDK 2 never sent. The core events are
    // the ones the engine's event loop has always had.
    gdk_disable_multidevice();
#endif
    
    gdk_init(0, NULL);
    
#ifdef _LINUX_GTK3
    // As in OXTLinuxOpenDisplay, for the display that GDK opens by itself
    x11::gdk_x11_display_set_window_scale(gdk_display_get_default(), 1);
#endif
}

static bool s_has_libgnome = false;

bool OXTLinuxHasLibGnome(void)
{
	return s_has_libgnome;
}

// OXT-Beyond: The visual of the screen's root window. GTK 3 takes another one
// for windows where it finds one that suits OpenGL better, with a colormap of
// its own. The engine's windows have the root window's, as with GTK 2: an
// external that is given the windowID can put a window into one of them that
// takes its visual or its colormap from the window around it, and the server
// refuses that when the two have different visuals.
GdkVisual *OXTLinuxGetScreenVisual(GdkDisplay *p_display)
{
    GdkScreen *t_screen = gdk_display_get_default_screen(p_display);
#ifdef _LINUX_GTK3
    x11::XWindowAttributes t_attributes;
    if (x11::XGetWindowAttributes(x11::gdk_x11_display_get_xdisplay(p_display), x11::gdk_x11_drawable_get_xid(gdk_screen_get_root_window(t_screen)), &t_attributes) != 0)
    {
        GdkVisual *t_visual = x11::gdk_x11_screen_lookup_visual(t_screen, t_attributes.visual->visualid);
        if (t_visual != nullptr)
            return t_visual;
    }
#endif
    return gdk_screen_get_system_visual(t_screen);
}

// OXT-Beyond: The visual with alpha that the windows have where something
// composites them: the display's first. GTK 3 takes another one here too, one
// that suits OpenGL, while metacity gives its frames the first one. Where a
// window and its frame have two visuals, the server keeps a picture of its own
// for the window. With metacity a window that was maximized then was black where
// it had grown, until something in it was drawn again.
static GdkVisual *OXTLinuxGetAlphaVisual(GdkDisplay *p_display)
{
    GdkScreen *t_screen = gdk_display_get_default_screen(p_display);
    GdkVisual *t_alpha = gdk_screen_get_rgba_visual(t_screen);
#ifdef _LINUX_GTK3
    x11::Display *t_xdisplay = x11::gdk_x11_display_get_xdisplay(p_display);
    x11::XVisualInfo t_info;
    if (t_alpha != nullptr && x11::XMatchVisualInfo(t_xdisplay, x11::XDefaultScreen(t_xdisplay), 32, TrueColor, &t_info) != 0)
    {
        // (with the colours where the engine's pictures have them)
        guint32 t_red, t_green, t_blue;
        gdk_visual_get_red_pixel_details(t_alpha, &t_red, NULL, NULL);
        gdk_visual_get_green_pixel_details(t_alpha, &t_green, NULL, NULL);
        gdk_visual_get_blue_pixel_details(t_alpha, &t_blue, NULL, NULL);
        GdkVisual *t_first = x11::gdk_x11_screen_lookup_visual(t_screen, t_info.visualid);
        if (t_first != nullptr && t_info.red_mask == t_red && t_info.green_mask == t_green && t_info.blue_mask == t_blue)
            return t_first;
    }
#endif
    return t_alpha;
}

Boolean OXTScreenDC::open()
{
	// We require GDK in order to do any windowing at all
    initialise_required_weak_link_X11();
    initialise_required_weak_link_gobject();
    initialise_required_weak_link_gdk();
    initialise_required_weak_link_gdk_pixbuf();
    initialise_required_weak_link_cairo();
    
    OXTLinuxInitGDK();
    //gdk_threads_init();
    
    const char *t_display_name = X_get_screen_options() . display_name;
    if (t_display_name == NULL)
        t_display_name = gdk_get_display();
    
	if ((dpy = OXTLinuxOpenDisplay(t_display_name)) == NULL)
	{
		OXTDiagnosticsWriteEngineLine("Can't open display %s", t_display_name);
		OXTScriptResultSet("can't open the display");
		return False;
	}

    // Build the class name
    OXTAutoStringRef t_class_name;
    OXTAutoStringRefAsUTF8String t_class_name_utf8;
    bool t_community;
    t_community = OXTlicenseparameters.license_class == kOXTLicenseClassCommunity;
    
    OXTMust(OXTStringCreateMutable(0, &t_class_name) &&
        OXTStringAppendFormat(*t_class_name, "%s%s_%s", OXTapplicationstring, t_community ? "community" : "", OXT_BUILD_ENGINE_SHORT_VERSION) &&
        OXTStringFindAndReplaceChar(*t_class_name, '.', '_', kOXTStringOptionCompareExact) &&
        OXTStringFindAndReplaceChar(*t_class_name, '-', '_', kOXTStringOptionCompareExact));
    // OXT-Beyond: the IDE's class takes its launcher's suffix, as its
    // windows' does (OXTLinuxAppendWindowClassSuffix in lnxmisc.cpp)
    if (OXTModeGetEnvironmentType() == kOXTModeEnvironmentTypeEditor)
    {
        extern bool OXTLinuxAppendWindowClassSuffix(OXTStringRef x_class);
        OXTMust(OXTLinuxAppendWindowClassSuffix(*t_class_name));
    }
    OXTMust(t_class_name_utf8.Lock(*t_class_name));
    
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
    // made (OXTResInitPixelScaling, which runs after this, depends on it).
    OXTLinuxReadDesktopScale(dpy);
    
    {
        OXTAutoStringRef t_displayname;
        OXTNewAutoNameRef t_displayname_asname;
        if (OXTStringCreateWithSysString(gdk_display_get_name(dpy),
                                        &t_displayname) &&
            OXTNameCreate(*t_displayname, &t_displayname_asname))
        {
            displayname.Reset(t_displayname_asname.Take());
        }
    }
	{
        OXTAutoStringRef t_vendor_string, t_vendor;
        OXTNewAutoNameRef t_vendorname;
        if (OXTStringCreateWithSysString(x11::XServerVendor(XDisplay), &t_vendor) &&
            OXTStringFormat(&t_vendor_string, "%@ %d", *t_vendor,
                           x11::XVendorRelease(XDisplay)) &&
            OXTNameCreate(*t_vendor_string, &t_vendorname))
        {
            vendorname.Reset(t_vendorname.Take());
        }
	}
	
    uint32_t t_visual_id = X_get_screen_options() . visual_id;
    if (t_visual_id != 0)
    {
        // An explicit visual ID was specified on the command line. Get it.
        vis = x11::gdk_x11_screen_lookup_visual(t_screen, t_visual_id);
        
        if (vis == NULL)
        {
            OXTDiagnosticsWriteEngineLine("Bad visual id %x", t_visual_id);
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
					// (a visual of 30 bits has more than 256)
					OXTAutoArray<GdkColor> defs;
					if (!defs . New(gdk_visual_get_colormap_size(vis)))
						return False;
					for(int i = 0 ; i < gdk_visual_get_colormap_size(vis) ; i++)
					{
						defs[i].pixel = (i << redshift & t_redmask)
							| (i << greenshift & t_greenmask)
							| (i << blueshift & t_bluemask);
						defs[i].red   = (i & rmsk) * r_scale;
						defs[i].green = (i & gmsk) * g_scale;
						defs[i].blue  = (i & bmsk) * b_scale;
					}
                    gdk_colors_store(cmap, defs . Ptr(), gdk_visual_get_colormap_size(vis));
#endif
                }
                [[fallthrough]];
                    
                case GDK_VISUAL_GRAYSCALE:
                {
                    // Create a grayscale colormap with a linear ramp
#ifndef _LINUX_GTK3
                    cmap = gdk_colormap_new(vis, TRUE);
#endif
#ifndef _LINUX_GTK3
                    int t_color_count;
                    t_color_count = OXTU_min(gdk_visual_get_colormap_size(vis), MAX_CELLS);
                    OXTAutoArray<GdkColor> t_colors;
                    if (!t_colors . New(t_color_count))
                    {
                      return False;
                    }
                    
                    for (int i = 0 ; i < t_color_count ; i++)
                    {
                        t_colors[i].red = t_colors[i].green = t_colors[i].blue = i * MAXUINT2 / t_color_count;
                        t_colors[i].pixel = i;
                    }
                    gdk_colors_store(cmap, t_colors . Ptr(), t_color_count);
#endif
                    break;
                }
                    
                case GDK_VISUAL_PSEUDO_COLOR:
                {
                    // Each stack uses its own colormap
#ifndef _LINUX_GTK3
                    cmap = gdk_colormap_new(vis, FALSE);
#endif
                    OXTInterfaceChangePrivateColors(true);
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
            vis = OXTLinuxGetAlphaVisual(dpy);
#ifndef _LINUX_GTK3
            cmap = gdk_screen_get_rgba_colormap(t_screen);
#endif
        }
        
        // If getting the RGBA visual fails, or we are not composited, then
        // use the default visual.
        if (vis == nullptr)
        {
            // Get the default visual and colormap
            vis = OXTLinuxGetScreenVisual(dpy);
#ifndef _LINUX_GTK3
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

	s_display = dpy;

    /*GdkPixmap *cdata = gdk_pixmap_new(getroot(), 16, 16, 1);
    GdkPixmap *cmask = gdk_pixmap_new(getroot(), 16, 16, 1);
    gdk_gc_set_foreground(gc1, &t_color);
    gdk_draw_rectangle(cdata, gc1, TRUE, 0, 0, 16, 16);
    gdk_draw_rectangle(cmask, gc1, TRUE, 0, 0, 16, 16);
    t_color.pixel = 1;
    gdk_gc_set_foreground(gc1, &t_color);*/
    
    OXTColor c;
    c.red = c.green = c.blue = 0x0;
    
    //g_object_unref(cdata);
    //g_object_unref(cmask);
    
	OXTSystemColorSettings t_colors;
	t_colors = OXTInterfaceSystemColorSettings();
	t_colors . accent_color = t_colors . hilite_color;
	t_colors . selection_handle_color = black_pixel;
	OXTInterfaceChangeSystemColors(t_colors);
	gray_pixel.red = gray_pixel.green = gray_pixel.blue = 0x8080;

	background_pixel.red = background_pixel.green = background_pixel.blue = 0xdcdc;
	if (OXTThemeGetCurrent() && OXTThemeGetCurrent()->getthemeid() == LF_NATIVEGTK)
		OXTThemeGetCurrent()->load();
	opened = True;
	int2 x, y;
	querymouse(x, y);

	OXTInterfaceChangeWindowBoundingRect(OXTRectangleMake(0, 0, getwidth(), getheight()));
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
    
	return True; 
}

// Defined in xans.cpp
extern void gtk_file_tidy_up ( void );

//XDND
Boolean OXTScreenDC::close(Boolean force)
{
	// TODO - We may need to do clipboard persistance here
	
	// OXT-Beyond: the stacks have just stopped being the backdrop's
	// (assignbackdrop). Mutter, GNOME's window manager, then looks for the
	// window that the group of each goes by, and crashed when the app had
	// taken that one away by the time it did. In a Wayland session all that
	// the user has open goes with it.
	if (backdrop != DNULL)
	{
		extern bool OXTLinuxWaitForWindowManager(GdkWindow *p_window);
		OXTLinuxWaitForWindowManager(NULLWindow);
	}
	
	destroybackdrop();
    gdk_window_destroy(NULLWindow);
    
    gdk_display_flush(dpy);

	//XDND
	OXTLinuxDragAndDropFinalize();
	
	m_selection_transfers.Clear();
	
    // OXT-Beyond: the events that nobody has taken, while there is a display. (An
    // event has a hold on its window. The last one of a window that a script had
    // deleted let go of it after this, and that crashed the app as it quit.)
    while (pendingevents != NULL)
        delete (OXTEventnode *)pendingevents->remove(pendingevents);
	
    {
        OXTLinuxInputMethodWait t_wait(m_im_is_of_x11);
        gdk_display_close(dpy);
    }
	
	opened = False;
	
	gtk_file_tidy_up () ;

	return True;
}

OXTNameRef OXTScreenDC::getdisplayname()
{
	return *displayname;
}


uint2 OXTScreenDC::getdepth(void)
{
	if (gdk_visual_get_depth(vis) < 24)
		return 32;
	
	return gdk_visual_get_depth(vis);
}

void OXTScreenDC::grabpointer(Window w)
{
    gdk_pointer_grab(w, False,
                     GdkEventMask(GDK_POINTER_MOTION_MASK|GDK_BUTTON_PRESS_MASK|GDK_BUTTON_RELEASE_MASK),
                     NULL, NULL, OXTInputGetEventTime());
}

void OXTScreenDC::ungrabpointer()
{
	gdk_display_pointer_ungrab(dpy, OXTInputGetEventTime());
}

// OXT-Beyond: [[ HiDPI ]] The screen's width in logical coords (as on Windows)
uint16_t OXTScreenDC::platform_getwidth(void)
{
	OXTGFloat t_scale;
	t_scale = OXTLinuxGetLogicalToScreenScale();
	if (t_scale == 1.0)
		return device_getwidth();
	return (uint16_t)(device_getwidth() / t_scale);
}

uint16_t OXTScreenDC::device_getwidth(void)
{
	return gdk_screen_get_width(getscreen());
}

// OXT-Beyond: [[ HiDPI ]] The screen's height in logical coords (as on Windows)
uint16_t OXTScreenDC::platform_getheight(void)
{
	OXTGFloat t_scale;
	t_scale = OXTLinuxGetLogicalToScreenScale();
	if (t_scale == 1.0)
		return device_getheight();
	return (uint16_t)(device_getheight() / t_scale);
}

uint16_t OXTScreenDC::device_getheight(void)
{
	return gdk_screen_get_height(getscreen());
}

uint2 OXTScreenDC::getwidthmm()
{
	return gdk_screen_get_width_mm(getscreen());
}

uint2 OXTScreenDC::getheightmm()
{
	return gdk_screen_get_height_mm(getscreen());
}

// MW-2005-09-24: We shouldn't be accessing the display structure like this
//   so use the XMaxRequestSize() call instead
uint2 OXTScreenDC::getmaxpoints()
{
	return OXTU_min(x11::XMaxRequestSize(x11::gdk_x11_display_get_xdisplay(dpy)) - REQUEST_SIZE, MAX_POINTS);
}

uint2 OXTScreenDC::getvclass()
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
            OXTAssert(false);
            return 0;
    }
}

// OXT-Beyond: the systemAppearance on Linux. "light", as it always was,
// unless a script has set the useDesktopAppearance to true: then the
// desktop's light or dark setting (lnx-appearance.h), which needs GTK
void OXTScreenDC::getsystemappearance(OXTSystemAppearance &r_appearance)
{
	if (OXTInterfaceWindowSettings() . use_desktop_appearance && m_has_gtk && OXTLinuxDesktopPrefersDark())
		r_appearance = kOXTSystemAppearanceDark;
	else
		r_appearance = kOXTSystemAppearanceLight;
}

void OXTScreenDC::sync(Window w)
{
	gdk_display_sync(dpy);
}

void OXTScreenDC::flush(Window w)
{
	gdk_display_flush(dpy);
}

void OXTScreenDC::beep()
{
	gdk_beep();
}

void OXTScreenDC::freepixmap(Pixmap &pixmap)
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

Pixmap OXTScreenDC::createpixmap(uint2 width, uint2 height,
                                uint2 depth, Boolean purge)
{
#ifdef _LINUX_GTK3
	// A pixmap of the depth of the engine's windows, which is what the depths
	// that are asked for come to below
	return gdk_window_create_similar_surface(NULLWindow,
	                                         gdk_visual_get_depth(vis) == 32 ? CAIRO_CONTENT_COLOR_ALPHA : CAIRO_CONTENT_COLOR,
	                                         width, height);
#else
	// (A window takes a pixmap only when it has the same depth. One of 32 bits was made for a
	// screen with 15, 16 or 30 too, which then had no pattern as its backdrop)
	if (depth == 0 || depth == 32)
		depth = gdk_visual_get_depth(vis);
	
    GdkPixmap *pm = gdk_pixmap_new(getroot(), width, height, depth);
	assert ( pm != DNULL ) ;
	
	// (It has the root's colormap only where that has this depth. Without one nothing can be
	// drawn into it)
	if (depth == gdk_visual_get_depth(vis))
		gdk_drawable_set_colormap(pm, cmap);
	
	return pm;
#endif
}

OXTBitmap *OXTScreenDC::createimage(uint16_t depth, int32_t width, int32_t height, bool set, uint8_t value)
{
    // NOTE:
    //  The specified depth is completely ignored and a 32-bit RGBA image is
    //  always created. GdkPixbuf doesn't work well with 1-bit images.
    
    // Create a new bitmap
    GdkPixbuf *t_image;
    t_image = gdk_pixbuf_new(GDK_COLORSPACE_RGB, TRUE, 8, width, height);
    
    if (set && t_image != nil)
        memset(gdk_pixbuf_get_pixels(t_image), value, gdk_pixbuf_get_byte_length(t_image));
    
    return (OXTBitmap*)t_image;
}

void OXTScreenDC::destroyimage(OXTBitmap *image)
{
    g_object_unref(image);
}

////////////////////////////////////////////////////////////////////////////////

// The pixel of a picture as cairo has it: its parts in another order, each multiplied with how
// opaque it is. (Rounded as GDK does it)
static inline uint32_t OXTLinuxGetCairoPixel(const guchar *p_pixel)
{
    const uint32_t t_alpha = p_pixel[3];
    auto t_multiplied = [t_alpha](uint32_t p_part)
    {
        const uint32_t t_product = p_part * t_alpha + 128;
        return (t_product + (t_product >> 8)) >> 8;
    };
    return t_alpha << 24 | t_multiplied(p_pixel[0]) << 16 | t_multiplied(p_pixel[1]) << 8 | t_multiplied(p_pixel[2]);
}

bool OXTLinuxDrawPicture(cairo_t *p_context, GdkPixbuf *p_picture, int32_t p_x, int32_t p_y, size_t p_most_pixels)
{
    const int t_width = gdk_pixbuf_get_width(p_picture);
    const int t_height = gdk_pixbuf_get_height(p_picture);

    // As many rows at once as p_most_pixels are, and fewer where there is no memory for those
    int t_rows = int(OXTClamp(p_most_pixels / t_width, size_t(1), size_t(t_height)));
    std::unique_ptr<uint32_t[]> t_pixels;
    for (;; t_rows /= 2)
    {
        t_pixels . reset(new (nothrow) uint32_t[size_t(t_width) * t_rows]);
        if (t_pixels != nullptr)
            break;
        if (t_rows == 1)
            return false;
    }

    const guchar *t_row = gdk_pixbuf_get_pixels(p_picture);
    const int t_stride = gdk_pixbuf_get_rowstride(p_picture);
    for (int t_top = 0; t_top < t_height; t_top += t_rows)
    {
        const int t_piece_height = OXTMin(t_rows, t_height - t_top);
        uint32_t *t_to = t_pixels . get();
        for (int y = 0; y < t_piece_height; y++, t_row += t_stride)
            for (int x = 0; x < t_width; x++)
                *t_to++ = OXTLinuxGetCairoPixel(t_row + size_t(x) * 4);

        cairo_surface_t *t_piece = cairo_image_surface_create_for_data((unsigned char *)t_pixels . get(), CAIRO_FORMAT_ARGB32,
                                                                       t_width, t_piece_height, t_width * 4);
        const bool t_is_made = cairo_surface_status(t_piece) == CAIRO_STATUS_SUCCESS;
        if (t_is_made)
        {
            const double t_y = p_y + double(t_top);
            cairo_set_source_surface(p_context, t_piece, p_x, t_y);
            cairo_rectangle(p_context, p_x, t_y, t_width, t_piece_height);
            cairo_fill(p_context);

            // (The next piece has its pixels in the same place)
            cairo_surface_finish(t_piece);
        }
        cairo_surface_destroy(t_piece);
        if (!t_is_made)
            return false;
    }
    return true;
}

////////////////////////////////////////////////////////////////////////////////

void OXTScreenDC::getbeep(uint4 which, int4& r_value)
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


void OXTScreenDC::setbeep(uint4 which, int4 beep)
{
	// There doesn't seem to be a way to do this with GDK...
    x11::XKeyboardControl control;
	switch (which)
	{
	case P_BEEP_LOUDNESS:
		beep = OXTU_min(beep, 100);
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

OXTNameRef OXTScreenDC::getvendorname(void)
{
	return *vendorname;
}

uint2 OXTScreenDC::getpad()
{
	// No longer seems to be necessary
    return 32;
}

Window OXTScreenDC::getroot()
{
	return gdk_screen_get_root_window(gdk_display_get_default_screen(dpy));
}

Bool OXTScreenDC::is_composite_wm ( int screen_id ) 
{
    return gdk_display_supports_composite(dpy);
}
