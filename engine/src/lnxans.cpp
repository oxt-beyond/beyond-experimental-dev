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
   Seth Morrow (2026) and docmeth02 (2026); its Git history and CHANGELOG.md
   say what changed. */

#include "lnxprefix.h"

#include "globdefs.h"
#include "parsedef.h"
#include "filedefs.h"
#include "objdefs.h"

#include "exec.h"
#include "mcerror.h"
#include "ans.h"
#include "stack.h"
#include "stacklst.h"
#include "dispatch.h"
#include "globals.h"
#include "util.h"
#include "printer.h"
#include "osspec.h"
#include "mode.h"

#include "lnxdc.h"
#include "lnxpsprinter.h"
#include "lnxans.h"

#include <locale.h>
#include <sys/stat.h>

#include <gtk/gtk.h>
#include <gdk/gdk.h>
#include <gdk/gdkx.h>
#ifdef _LINUX_GTK3
#include <gtk/gtkunixprint.h>
#else
#include <gtk/gtkpagesetupunixdialog.h>
#include <gtk/gtkprintunixdialog.h>
#endif

////////////////////////////////////////////////////////////////////////////////

struct MCLinuxPageSetup
{
	int32_t paper_width;
	int32_t paper_height;
	int32_t left_margin, top_margin, right_margin, bottom_margin;
	uint32_t orientation;
};

bool MCLinuxPageSetupEncode(const MCLinuxPageSetup& setup, MCDataRef& r_data);
bool MCLinuxPageSetupDecode(MCDataRef p_data, MCLinuxPageSetup& setup);

////////////////////////////////////////////////////////////////////////////////

struct MCLinuxPrintSetup
{
};

bool MCLinuxPrintSetupEncode(const MCLinuxPrintSetup& setup, MCDataRef& r_data);
bool MCLinuxPrintSetupDecode(MCDataRef p_data, MCLinuxPrintSetup& setup);

////////////////////////////////////////////////////////////////////////////////

typedef GtkWidget* (*gtk_file_chooser_dialog_newPTR )  (const gchar *title,  GtkWindow *parent, GtkFileChooserAction action, const gchar *first_button_text, GtkResponseType first_button_response, ...) ; //, const gchar *second_button_text, GtkResponseType second_button_response, void *EOF );
extern gtk_file_chooser_dialog_newPTR gtk_file_chooser_dialog_new_ptr;

extern void MCRemoteFileDialog(MCStringRef p_title, MCStringRef p_prompt, MCStringRef *p_types, uint32_t p_type_count, MCStringRef p_initial_folder, MCStringRef p_initial_file, bool p_save, bool p_files, MCStringRef &r_value);
extern void MCRemoteFolderDialog(MCStringRef p_title, MCStringRef p_prompt, MCStringRef p_initial, MCStringRef &r_value);
extern void MCRemoteColorDialog(MCStringRef p_title, uint32_t p_r, uint32_t p_g, uint32_t p_b, bool& r_chosen, MCColor& r_chosen_color);
extern void MCRemotePrintSetupDialog(MCDataRef p_config_data, MCDataRef &r_reply_data, uint32_t &r_result);
extern void MCRemotePageSetupDialog(MCDataRef p_config_data, MCDataRef &r_reply_data, uint32_t &r_result);

bool G_init = false ;

char * G_last_opened_path ;
char * G_last_saved_path ;


void gtk_file_tidy_up ( void ) 
{
	g_free ( G_last_opened_path );
	g_free ( G_last_saved_path ) ;
}

extern void gdk_event_fn(GdkEvent*, gpointer);
extern void gdk_event_fn_lost(void*);

#ifdef _LINUX_GTK3
// Whether there is a D-Bus session bus, looked for where D-Bus does before it
// starts one
static bool session_bus_exists(void)
{
	const char *t_address = getenv("DBUS_SESSION_BUS_ADDRESS");
	if (t_address != NULL)
		return *t_address != '\0';
	
	const char *t_folder = getenv("XDG_RUNTIME_DIR");
	if (t_folder == NULL)
		return false;
	MCAutoCustomPointer<char, MCCStringFree> t_path;
	/* UNCHECKED */ MCCStringFormat(&t_path, "%s/bus", t_folder);
	struct stat t_info;
	return stat(*t_path, &t_info) == 0 && S_ISSOCK(t_info.st_mode);
}
#endif

// Initilize the GTK library, if we have not already done so.
void gtk_init(void)
{
	
	if ( G_init == false ) 
	{
		G_init = True ;
		
#ifdef _LINUX_GTK3
		// GTK 3 connects to the desktop's accessibility service here, by way
		// of the session bus. That is wanted for its dialogs, but where there
		// is no session bus it would start one, which the engine never did:
		// what looks for a bus next then finds it (Chromium found a keyring
		// that way, whose window for a new password held up the browser's
		// pages). NO_AT_BRIDGE is read here only, and programs the engine
		// starts do not get to see it.
		bool t_no_bridge = getenv("NO_AT_BRIDGE") == NULL && !session_bus_exists();
		if (t_no_bridge)
			setenv("NO_AT_BRIDGE", "1", 1);
#endif
		
		// If we're not careful, GTK will steal GDK events from us
        gtk_init(NULL, NULL);
		
#ifdef _LINUX_GTK3
		if (t_no_bridge)
			unsetenv("NO_AT_BRIDGE");
#endif
		
        gdk_event_handler_set(&gdk_event_fn, MCscreen, &gdk_event_fn_lost);
		gdk_error_trap_push(); 		// Disable all x-error trapping ...
		
		
		// These are free'd in gtk_file_tidy_up that is called from MCscreen::close()
		G_last_opened_path =(char*)g_malloc(1);
		G_last_saved_path = (char*)g_malloc(1);
		
		memset ( G_last_opened_path, 0, sizeof(char) ) ;
		memset ( G_last_saved_path, 0, sizeof(char) ) ;
		
		// TS 2007-31-10 Bug  5408 
		// We need to reset the locale to the C portable one here, as GTK
		// breaks numbers for French systems.
		setlocale(LC_ALL, "C");
		
		// gtk_init() set the whole locale to the user's. Keep "C" for
		// everything the engine relies on, but give the messages back, so
		// that GTK's dialogs (which look up their text with gettext when
		// they are built) are in the user's language. LC_MESSAGES only
		// affects gettext and the text of strerror().
		setlocale(LC_MESSAGES, "");
	}
}	


// ---===================================================---
//
//           Mask manipulation routines
//
// ---===================================================---

//NOTE: These routines may need to be converted to take care of UniCode later on.

// Return the name of the filter
char * get_filter_name (const char * p_type )
{
	uint4 a;
    const char * t_ptr ;

	// MW-2010-10-14: Make sure we have enough room to do this.
	char *ret;
	ret = strdup(p_type);
	memset(ret, 0, strlen(p_type));

	t_ptr = p_type ;
	a = 0 ;
	do
	{
		if ( *t_ptr == '|' )
			break; // We have got to the end....
		
		ret[a] = *t_ptr ;
		t_ptr++; a++;
	}
	while (*t_ptr != '\0' );

	return ret;

}

// Return ALL the masks from the filter
char * get_filter_masks (const char * p_type )
{
    const char *t_ptr ;
	uint4 a ;

	a = 0 ;
	t_ptr = p_type ;
	
	// Find first delimiter
	while ( *t_ptr != '|' && *t_ptr != '\0' )
		t_ptr ++ ;
	
	if ( *t_ptr == '\0')
		return (NULL);	// Something went wrong!
	t_ptr++; // Move over the breaking char
	
    // MW-2010-10-14: Make sure we have enough room to do this.
    char *ret;
    ret = strdup(p_type);
    memset(ret, 0, strlen(p_type));
    
	while ( *t_ptr != '|' && *t_ptr != '\0' )
		ret[a++] = *t_ptr++;
	
	return ret;
}

	
	
// Count how many masks we have in the filter
uint4 get_filter_count ( char * p_masks ) 
{
	uint4 t_count ;
	char *t_ptr ;
	
	t_count = 0 ;
	t_ptr = p_masks ;
	while (*t_ptr != '\0' )
	{
		if ( *t_ptr == ',' ) t_count++;
		t_ptr++;
	}
	return(t_count+1);  // We add 1 as the last (or only) filter has no comma assosiated with it ...
}



// Return the next mask from the comma delimited list of filters.
char * get_next_mask ( char *p_masks ) 
{
	uint4 a ;
	char *t_ptr ;

	// MW-2010-10-14: Make sure we have enough room to do this.
	char *ret;
	ret = strdup(p_masks);
	memset(ret, 0, strlen(p_masks));

	a = 0 ;
	t_ptr = p_masks ;
	while ( *t_ptr != '\0' && *t_ptr != ',' )
		ret[a++] = *t_ptr++;
	return ret;
}	



// Get mask number <p_mask_id> from the comma delimited list of masks.
char * get_filter_mask ( uint4 p_mask_id, char * p_masks ) 
{
	uint4 t_count ;
	char *t_ptr ;

	t_count = 0 ;
	t_ptr = p_masks ;
	
	
	// if we want mask number 0 (the first mask) we will just return the "next" mask
	if ( p_mask_id == 0 )
		return (get_next_mask (p_masks));
	
	
	// loop through the masks until we reach the end OR we have counted enought mask delimiters
	while (*t_ptr != '\0' && t_count < p_mask_id )
		if ( *t_ptr++ == ',' ) t_count++;
	
	// now we are pointing at the start of the correct mask, so we return the "next" one.
	return (get_next_mask ( t_ptr ));
	
}






// ---===================================================---
//
//           Base DIALOG routines
//
// ---===================================================---


// OXT-Beyond: the dialog has lost the keyboard (lnxmisc.cpp)
static gboolean dialog_focus_out_callback(GtkWidget *p_widget, GdkEventFocus *p_event, gpointer p_data)
{
	extern bool MCLinuxDialogKeepKeyboard(GdkWindow *p_dialog);
	MCLinuxDialogKeepKeyboard(p_event->window);
	return FALSE;
}

// Make the GTK dialog passed in (p_widget) transient for the toplevel or
// default stack -- i.e. it will float above it.
void make_front_widget ( GtkWidget *p_widget)
{
	Window t_window = MCdefaultstackptr -> getwindow();
	if (t_window == DNULL && MCtopstackptr)
		t_window = MCtopstackptr -> getwindow();

	gtk_widget_realize( GTK_WIDGET( p_widget )) ;
	
	if ( t_window != NULL)
	{
		GdkWindow * gdk_window = NULL ;
		gdk_window = gtk_widget_get_window ( GTK_WIDGET ( p_widget ) ) ;
		if ( gdk_window != NULL )
		{
            gdk_window_set_transient_for(gdk_window, t_window);

			// OXT-Beyond: where GNOME would move the IDE's docked menu bar along
			// with the dialog, the window manager is not told that the dialog is
			// modal (lnxmisc.cpp). gtk_dialog_run makes it modal and tells it,
			// but only when it is not modal yet, so it is made so here and the
			// mark is taken away again.
			extern bool MCLinuxDialogWouldDragOwner(GdkWindow *p_owner);
			if (MCLinuxDialogWouldDragOwner(t_window))
			{
				gtk_window_set_modal(GTK_WINDOW(p_widget), TRUE);
				gdk_window_set_modal_hint(gdk_window, FALSE);
				g_signal_connect(p_widget, "focus-out-event", G_CALLBACK(&dialog_focus_out_callback), NULL);

				// GNOME puts a dialog with the mark in the middle of its
				// owner's width, and one without it in the corner of the
				// screen, on the menus: it goes to the middle of the screen
				gtk_window_set_position(GTK_WINDOW(p_widget), GTK_WIN_POS_CENTER);
			}
		}
		else 
			gtk_window_set_keep_above ( GTK_WINDOW ( p_widget ) , True ) ;
	}
}
	


#ifdef _LINUX_GTK3
// OXT-Beyond: [[ HiDPI ]] The size of GTK's Open and Save dialogs on a desktop
// that scales. For GTK the engine is a program that does not scale its windows
// (MCLinuxInitGDK): its dialogs are as large as other programs' because the
// desktop's fonts are larger. Their own size is not right by itself:
//
//  - The first time, GTK works it out from the font's size times the screen's
//    resolution. At 200% both are twice as large, so the dialog had four times
//    its width and height at 100%, and was larger than the screen.
//  - GTK keeps the size, and the width of the list of places, for the next
//    dialog of any GTK 3 program, in points of the desktop. The engine's were
//    pixels: another program's dialog was too large after one of the engine's,
//    and the engine's too small after one of another program.
//
// So GTK gets the size in pixels while it opens the dialog, and what it keeps
// when the dialog is closed is turned into points. On a desktop that does not
// scale nothing of this is done.

// (Variadic functions, so the weak link gives pointers to them)
typedef void (*g_settings_getPTR)(GSettings *settings, const gchar *key, const gchar *format, ...);
typedef gboolean (*g_settings_setPTR)(GSettings *settings, const gchar *key, const gchar *format, ...);
typedef void (*g_object_getPTR)(void *widget, const gchar *first_property_name, ...);
extern g_settings_getPTR g_settings_get_ptr;
extern g_settings_setPTR g_settings_set_ptr;
extern g_object_getPTR g_object_get_ptr;
extern "C" int initialise_weak_link_gio(void);

struct MCLinuxFileDialogSize
{
	int width, height, x, y, places;

	// GTK works the size out itself until it has kept one, with its place
	bool IsKept(void) const
	{
		return width > 0 && height > 0 && x >= 0 && y >= 0;
	}
};

// The settings of GTK's dialogs, nil when there is nothing to be done; what
// they had before the dialog; and how many pixels a point of the desktop has.
static GSettings *s_file_dialog_settings = nil;
static MCLinuxFileDialogSize s_file_dialog_kept;
static int s_file_dialog_scale = 1;
static bool s_file_dialog_opening = false;

static MCLinuxFileDialogSize file_dialog_get_size(void)
{
	MCLinuxFileDialogSize t_size;
	g_settings_get_ptr(s_file_dialog_settings, "window-size", "(ii)", &t_size . width, &t_size . height);
	g_settings_get_ptr(s_file_dialog_settings, "window-position", "(ii)", &t_size . x, &t_size . y);
	g_settings_get_ptr(s_file_dialog_settings, "sidebar-width", "i", &t_size . places);
	return t_size;
}

static void file_dialog_set_size(const MCLinuxFileDialogSize& p_size)
{
	g_settings_set_ptr(s_file_dialog_settings, "window-size", "(ii)", p_size . width, p_size . height);
	g_settings_set_ptr(s_file_dialog_settings, "window-position", "(ii)", p_size . x, p_size . y);
	g_settings_set_ptr(s_file_dialog_settings, "sidebar-width", "i", p_size . places);
}

// (g_settings_new ends the program if the schema is not installed)
static GSettings *file_dialog_open_settings(void)
{
	static const char *s_schema_name = "org.gtk.Settings.FileChooser";
	if (initialise_weak_link_gio() == 0)
		return nil;
	GSettingsSchemaSource *t_source;
	t_source = g_settings_schema_source_get_default();
	if (t_source == nil)
		return nil;
	GSettingsSchema *t_schema;
	t_schema = g_settings_schema_source_lookup(t_source, s_schema_name, TRUE);
	if (t_schema == nil)
		return nil;
	bool t_has_keys;
	t_has_keys = g_settings_schema_has_key(t_schema, "window-size") &&
					g_settings_schema_has_key(t_schema, "window-position") &&
					g_settings_schema_has_key(t_schema, "sidebar-width");
	g_settings_schema_unref(t_schema);
	return t_has_keys ? g_settings_new(s_schema_name) : nil;
}

// The size that GTK works out on a desktop at 100%, in pixels of one at
// p_scale: 60 by 45 characters of the font's size, which it takes times the
// resolution twice (find_good_size_from_style in gtkfilechooserwidget.c)
static void file_dialog_work_out_size(int p_scale, int& r_width, int& r_height)
{
	gchar *t_font = nil;
	gint t_dpi = -1;
	g_object_get_ptr(gtk_settings_get_default(), "gtk-font-name", &t_font, "gtk-xft-dpi", &t_dpi, NULL);

	double t_points = 10;
	if (t_font != nil)
	{
		PangoFontDescription *t_description;
		t_description = pango_font_description_from_string(t_font);
		if (!pango_font_description_get_size_is_absolute(t_description) && pango_font_description_get_size(t_description) > 0)
			t_points = pango_font_description_get_size(t_description) / (double)PANGO_SCALE;
		pango_font_description_free(t_description);
		g_free(t_font);
	}

	double t_resolution;
	t_resolution = (t_dpi > 0 ? t_dpi / 1024.0 : 96.0 * p_scale) / p_scale / 72.0;
	
	double t_character;
	t_character = t_points * t_resolution * t_resolution + 0.5;
	r_width = (int)(t_character * 60) * p_scale;
	r_height = (int)(t_character * 45) * p_scale;
}

// Before the dialog is shown
static void file_dialog_size_open(void)
{
	int t_window_scale, t_font_scale;
	MCLinuxGetDesktopOwnScale(((MCScreenDC *)MCscreen) -> getDisplay(), t_window_scale, t_font_scale);
	if (t_font_scale == 1)
		return;
	
	s_file_dialog_settings = file_dialog_open_settings();
	if (s_file_dialog_settings == nil)
		return;
	
	s_file_dialog_scale = t_window_scale;
	s_file_dialog_kept = file_dialog_get_size();
	
	MCLinuxFileDialogSize t_size;
	t_size = s_file_dialog_kept;
	t_size . places *= t_window_scale;
	if (t_size . IsKept())
	{
		t_size . width *= t_window_scale;
		t_size . height *= t_window_scale;
	}
	else
	{
		file_dialog_work_out_size(t_font_scale, t_size . width, t_size . height);
		t_size . x = t_size . y = 0;
	}
	
	file_dialog_set_size(t_size);
	s_file_dialog_opening = true;
}

// GTK has read the size, and the dialog is on the screen: put back what was
// kept, so that the pixels do not stay there if the engine ends before the
// dialog does
static void file_dialog_size_opened(void)
{
	if (!s_file_dialog_opening)
		return;
	
	s_file_dialog_opening = false;
	file_dialog_set_size(s_file_dialog_kept);
}

// GTK has closed the dialog, and kept its size
static void file_dialog_size_closed(void)
{
	if (s_file_dialog_settings == nil)
		return;
	
	file_dialog_size_opened();
	
	MCLinuxFileDialogSize t_size;
	t_size = file_dialog_get_size();
	if (t_size . width != s_file_dialog_kept . width || t_size . height != s_file_dialog_kept . height)
	{
		t_size . width = (t_size . width + s_file_dialog_scale / 2) / s_file_dialog_scale;
		t_size . height = (t_size . height + s_file_dialog_scale / 2) / s_file_dialog_scale;
	}
	if (t_size . places != s_file_dialog_kept . places)
		t_size . places = (t_size . places + s_file_dialog_scale / 2) / s_file_dialog_scale;
	file_dialog_set_size(t_size);
	
	g_object_unref(s_file_dialog_settings);
	s_file_dialog_settings = nil;
}
#endif

GtkWidget * create_open_dialog (MCStringRef p_title , GtkFileChooserAction action)
{
	
	gtk_init();
	
	GtkWidget *dialog;

    MCAutoStringRefAsSysString t_title;
    t_title.Lock(p_title);
    dialog = gtk_file_chooser_dialog_new_ptr(*t_title, NULL, action,
											 GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL,
											 (action == GTK_FILE_CHOOSER_ACTION_SAVE) ? GTK_STOCK_SAVE : GTK_STOCK_OPEN, GTK_RESPONSE_ACCEPT,
											 NULL);
	make_front_widget( dialog ) ;
	return ( dialog ) ;
}





static gboolean gtk_idle_callback (gpointer data)
{
	MCscreen -> expose();
	// (the dialog's loop runs in place of the engine's own)
	MCS_answerendsignal();
#ifdef _LINUX_GTK3
	file_dialog_size_opened();
#endif
	return (true); 
}

// gtk_idle_callback returns true, so its timer stays installed until it is
// removed: without this, every dialog left another 100 ms timer behind that
// kept calling expose() for the rest of the session. (g_source_remove is not
// in linux.stubs; finding and destroying the source does the same through
// functions that are.)
static void remove_idle_callback(guint p_id)
{
	GSource *t_source;
	t_source = g_main_context_find_source_by_id(NULL, p_id);
	if (t_source != NULL)
		g_source_destroy(t_source);
}
 

void run_dialog(GtkWidget *dialog, MCStringRef &r_value)
{
	// TODO : This needs to be changed to a proper callback function : gdk_event_handler_set()
	guint t_idle_id;
	t_idle_id = g_timeout_add(100, gtk_idle_callback, NULL);

#ifdef _LINUX_GTK3
	file_dialog_size_open();
#endif

	gint t_response;
	t_response = gtk_dialog_run(GTK_DIALOG (dialog));
	remove_idle_callback(t_idle_id);

	if (t_response == GTK_RESPONSE_ACCEPT)
    {
        MCAutoStringRef t_filename;
		if ( gtk_file_chooser_get_select_multiple ( GTK_FILE_CHOOSER ( dialog ) ) )
		{
            MCAutoListRef t_filenames;
             /* UNCHECKED */ MCListCreateMutable('\n', &t_filenames);

            GSList * t_filename_list ;
			
			t_filename_list = gtk_file_chooser_get_filenames ( GTK_FILE_CHOOSER ( dialog )) ;
			// The list and every name in it are ours to free once copied.
			GSList *t_iter = t_filename_list;
			while ( t_iter != NULL )
            {
                MCAutoStringRef t_item;
                /* UNCHECKED */ MCStringCreateWithSysString((char*)t_iter -> data, &t_item);
                /* UNCHECKED */ MCListAppend(*t_filenames, *t_item);

				g_free(t_iter -> data);
				t_iter = t_iter -> next ;
			}
			g_slist_free(t_filename_list);

            /* UNCHECKED */ MCListCopyAsString(*t_filenames, &t_filename);
		}
		else
        {
            gchar *t_cstr_filename;
            t_cstr_filename = gtk_file_chooser_get_filename (GTK_FILE_CHOOSER (dialog));
            /* UNCHECKED */ MCStringCreateWithSysString((char*)t_cstr_filename, &t_filename);
            g_free(t_cstr_filename);
		}

        if (*t_filename != nil)
            r_value = MCValueRetain(*t_filename);
	}
}



void close_dialog ( GtkWidget *dialog ) 
{
	
	gtk_widget_destroy(dialog);
#ifdef _LINUX_GTK3
	file_dialog_size_closed();
#endif

	while (gtk_events_pending())
		gtk_main_iteration();
	
}


void add_dialog_filters(GtkWidget *dialog, MCStringRef *p_types, uint4 p_type_count)
{
	GtkFileFilter *filter ;
	
    if (p_type_count >= 1 )
	{
		for (uint4 a=0; a < p_type_count; a++)
		{
            MCAutoStringRefAsSysString t_type_str;
            t_type_str.Lock(p_types[a]);

			char *t_filter_name;
            t_filter_name = get_filter_name(*t_type_str);
			if (t_filter_name == nil)
				continue;

			char * t_filter_masks;
            t_filter_masks = get_filter_masks(*t_type_str);
            if (t_filter_masks == nil)
			{
				free (t_filter_name);
                continue;
			}

			filter = gtk_file_filter_new();
			gtk_file_filter_set_name(filter, t_filter_name);
			
			if (strcasecmp (t_filter_name, "All files") != 0)
			{
				for ( uint4 m = 0 ; m < get_filter_count(t_filter_masks); m++)
				{
					char *t_filter_mask;
					t_filter_mask = get_filter_mask(m, t_filter_masks);
					
					char *filter_mask;
					filter_mask = nil;
					MCCStringFormat(filter_mask, "*.%s", t_filter_mask);

					gtk_file_filter_add_pattern(filter, filter_mask);

					MCCStringFree(filter_mask);
					delete t_filter_mask;
				}
			}
			else
				gtk_file_filter_add_pattern ( filter, "*" );

			gtk_file_chooser_add_filter ( GTK_FILE_CHOOSER ( dialog ) , filter ) ;

			free (t_filter_name);
			free (t_filter_masks);
		}
	}
		
}



extern bool MCStringsSplit(MCStringRef p_string, codepoint_t p_separator, MCStringRef*&r_strings, uindex_t& r_count);

// Add the filters of an 'answer file' or 'ask file' "with filter" clause.
// The filter has the form the Windows dialog takes: either a single pattern
// ("*.txt"), or descriptions and patterns separated by commas or line feeds
// ("Text files,*.txt,JPEG images,*.jpg;*.jpeg"), several patterns for one
// description being separated by semicolons.
static void add_dialog_filter_string(GtkWidget *dialog, MCStringRef p_filter)
{
    if (p_filter == nil || MCStringIsEmpty(p_filter))
        return;

    MCAutoStringRef t_filter;
    if (!MCStringMutableCopy(p_filter, &t_filter) ||
        !MCStringFindAndReplaceChar(*t_filter, '\n', ',', kMCStringOptionCompareExact))
        return;

    MCAutoStringRefArray t_parts;
    if (!MCStringsSplit(*t_filter, ',', t_parts.PtrRef(), t_parts.CountRef()))
        return;

    uindex_t t_count = t_parts.Count();
    for (uindex_t i = 0; i < t_count; i += 2)
    {
        // A single item is both the description and the pattern
        MCStringRef t_patterns;
        if (t_count == 1)
            t_patterns = t_parts[0];
        else if (i + 1 < t_count)
            t_patterns = t_parts[i + 1];
        else
            break;

        MCStringRef t_name = t_parts[i];
        if (MCStringIsEmpty(t_name))
            t_name = t_patterns;

        MCAutoStringRefAsSysString t_name_sys, t_patterns_sys;
        if (MCStringIsEmpty(t_patterns) ||
            !t_name_sys.Lock(t_name) || !t_patterns_sys.Lock(t_patterns))
            continue;

        char *t_list = strdup(*t_patterns_sys);
        if (t_list == nil)
            continue;

        GtkFileFilter *t_gtk_filter = gtk_file_filter_new();
        gtk_file_filter_set_name(t_gtk_filter, *t_name_sys);

        char *t_state = nil;
        for (char *t_pattern = strtok_r(t_list, ";", &t_state); t_pattern != nil;
             t_pattern = strtok_r(nil, ";", &t_state))
        {
            while (*t_pattern == ' ')
                t_pattern++;
            size_t t_length = strlen(t_pattern);
            while (t_length > 0 && t_pattern[t_length - 1] == ' ')
                t_pattern[--t_length] = '\0';
            if (t_length == 0)
                continue;

            // On Windows "*.*" means every file; in GTK it needs a dot
            if (strcmp(t_pattern, "*.*") == 0)
            {
                gtk_file_filter_add_pattern(t_gtk_filter, "*");
                continue;
            }

            gtk_file_filter_add_pattern(t_gtk_filter, t_pattern);

            // GTK matches patterns case-sensitively, and Windows does not, so
            // "*.jpg" should find "PHOTO.JPG" too. (In ASCII only: glib's
            // case functions aren't among the engine's weakly-linked symbols.)
            bool t_changed = false;
            for (size_t t_char = 0; t_char < t_length; t_char++)
            {
                if (t_pattern[t_char] >= 'a' && t_pattern[t_char] <= 'z')
                {
                    t_pattern[t_char] = t_pattern[t_char] - 'a' + 'A';
                    t_changed = true;
                }
            }
            if (t_changed)
                gtk_file_filter_add_pattern(t_gtk_filter, t_pattern);
        }
        free(t_list);

        gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(dialog), t_gtk_filter);
    }
}



const char * get_current_filter_name ( GtkWidget * dialog ) 
{
	GtkFileFilter *filter ;
	filter = gtk_file_chooser_get_filter (GTK_FILE_CHOOSER ( dialog ) );
	if ( filter != NULL )
		return ( gtk_file_filter_get_name ( filter ) );
	else
		return "\0" ;
}


// ---===================================================---
//
//           File/Path processing routines
//
// ---===================================================---




bool file_has_path(MCStringRef p_file)
{
    return ((MCStringGetNativeCharAtIndex(p_file, 0) == '/' ) ||
            (MCStringGetNativeCharAtIndex(p_file, 0) == '~' ) ||
            (MCStringGetNativeCharAtIndex(p_file, 0) == '.' ) );
}



void set_initial_file ( GtkWidget *dialog, MCStringRef p_initial, char * p_last_path)
{
    MCAutoStringRef t_resolved;

	if ( p_initial != NULL )
    {
        if (file_has_path(p_initial))
            MCS_resolvepath(p_initial, &t_resolved);
		else
        {
            MCAutoStringRef t_current_dir;
            MCAutoStringRef t_folder;
            /* UNCHECKED */ MCS_getcurdir(&t_current_dir);
            /* UNCHECKED */ MCStringFormat(&t_folder, "%@/%@", *t_current_dir, p_initial);
            /* UNCHECKED */ MCS_resolvepath(*t_folder, &t_resolved);
        }
			
        MCAutoStringRefAsSysString t_resolved_sys;
        t_resolved_sys.Lock(*t_resolved);
        if (MCS_exists(*t_resolved, True)) // file
            gtk_file_chooser_set_filename ( GTK_FILE_CHOOSER ( dialog ), *t_resolved_sys);
        else // folder
            gtk_file_chooser_set_current_folder(GTK_FILE_CHOOSER(dialog), *t_resolved_sys);

	}
	else
		if ( p_last_path != nil )
          gtk_file_chooser_set_current_folder  ( GTK_FILE_CHOOSER ( dialog ) , p_last_path);
}








// ---===================================================---
//
//           MCA_* functions start here
//
// ---===================================================---

extern bool MCStringsSplit(MCStringRef p_string, codepoint_t p_separator, MCStringRef*&r_strings, uindex_t& r_count);


static bool types_to_remote_types(MCStringRef *p_types, uint4 p_type_count, MCStringRef *&r_rtypes, uint32_t &r_count)
{
    MCAutoStringRefArray t_rtypes;
    if (!t_rtypes.New(p_type_count * 2))
        return false;

    index_t t_count;
    t_count = 0;

	for(uint32_t i = 0; i < p_type_count; i++)
    {
        MCAutoStringRefArray t_parts;
        if (MCStringsSplit(p_types[i], '|', t_parts.PtrRef(), t_parts.CountRef()))
        {
            if (t_parts.Count() > 0)
            {
                t_rtypes[t_count++] = MCValueRetain(t_parts[0]);
                if (t_parts.Count() > 1)
                    t_rtypes[t_count++] = MCValueRetain(t_parts[1]);
            }
        }
	}

    t_rtypes.Shrink(t_count);
    t_rtypes.Take(r_rtypes, r_count);

	return true;
}

static int do_answer_file(MCStringRef p_title, MCStringRef p_prompt, MCStringRef *p_types, uint4 p_type_count, MCStringRef p_filter, MCStringRef p_initial, unsigned int p_options, MCStringRef &r_value, MCStringRef &r_result);

int MCA_file(MCStringRef p_title, MCStringRef p_prompt, MCStringRef p_filter, MCStringRef p_initial, unsigned int p_options, MCStringRef &r_value, MCStringRef &r_result)
{	
    return do_answer_file(p_title, p_prompt, NULL, 0, p_filter, p_initial, p_options, r_value, r_result);
}




int MCA_file_with_types(MCStringRef p_title, MCStringRef p_prompt, MCStringRef *p_types, uint4 p_type_count, MCStringRef p_initial, unsigned int p_options, MCStringRef &r_value, MCStringRef &r_result)
{
    return do_answer_file(p_title, p_prompt, p_types, p_type_count, nil, p_initial, p_options, r_value, r_result);
}

static int do_answer_file(MCStringRef p_title, MCStringRef p_prompt, MCStringRef *p_types, uint4 p_type_count, MCStringRef p_filter, MCStringRef p_initial, unsigned int p_options, MCStringRef &r_value, MCStringRef &r_result)
{
	if (!MCModeMakeLocalWindows())
	{
		bool t_plural = (p_options & MCA_OPTION_PLURAL) != 0;

        MCAutoStringRef t_resolved_path;
        /* UNCHECKED */ MCS_resolvepath(p_initial, &t_resolved_path);

        MCStringRef *t_rtypes;
        uindex_t t_count;
        if (types_to_remote_types(p_types, p_type_count, t_rtypes, t_count))
		{
            MCRemoteFileDialog(p_title, p_prompt, t_rtypes, t_count, NULL, *t_resolved_path, false, t_plural, r_result);
            for (uint32_t i = 0; i < t_count; ++i)
                MCValueRelease(t_rtypes[i]);

            MCMemoryDeleteArray(t_rtypes);
        }
		return 1;
	}

	//////////

	GtkWidget *dialog ;
	
	
    // Create the file dialog with the correct prompt
    dialog = create_open_dialog ( p_title == NULL || MCStringIsEmpty(p_title) ? p_prompt : p_title, GTK_FILE_CHOOSER_ACTION_OPEN );
	
	// If we have any filters, add them.
	if ( p_type_count > 0 ) 
        add_dialog_filters ( dialog, p_types , p_type_count );
    else
        add_dialog_filter_string(dialog, p_filter);

	
	if ( p_options & MCA_OPTION_PLURAL ) 
		gtk_file_chooser_set_select_multiple ( GTK_FILE_CHOOSER ( dialog ) ,true );
	
    // If we have an initial file/folder then set it.
    set_initial_file ( dialog, p_initial, G_last_opened_path ) ;

	// Run the dialog ... this will be replaced with our own loop which will call the REV event handler too.

    run_dialog(dialog, r_value);

    if (r_value == nil)
        /* UNCHECKED */ MCStringCreateWithCString(MCcancelstring, r_result);
    else if ((p_options & MCA_OPTION_RETURN_FILTER) != 0)
        /* UNCHECKED */ MCStringCreateWithSysString(get_current_filter_name(dialog), r_result);

	
	if (G_last_opened_path != nil)
		g_free(G_last_opened_path);
	G_last_opened_path = gtk_file_chooser_get_current_folder ( GTK_FILE_CHOOSER ( dialog ) ) ;
	
	// All done, close the dialog.
	close_dialog ( dialog ) ;
        return(1);
}




static int do_ask_file(MCStringRef p_title, MCStringRef p_prompt, MCStringRef *p_types, uint4 p_type_count, MCStringRef p_filter, MCStringRef p_initial, unsigned int p_options, MCStringRef &r_value, MCStringRef &r_result);

int MCA_ask_file(MCStringRef p_title, MCStringRef p_prompt, MCStringRef p_filter, MCStringRef p_initial, unsigned int p_options, MCStringRef &r_value, MCStringRef &r_result)
{
    return do_ask_file(p_title, p_prompt, NULL, 0, p_filter, p_initial, p_options, r_value, r_result);
}


int MCA_ask_file_with_types(MCStringRef p_title, MCStringRef p_prompt, MCStringRef *p_types, uint4 p_type_count, MCStringRef p_initial, unsigned int p_options, MCStringRef &r_value, MCStringRef &r_result)
{
    return do_ask_file(p_title, p_prompt, p_types, p_type_count, nil, p_initial, p_options, r_value, r_result);
}

static int do_ask_file(MCStringRef p_title, MCStringRef p_prompt, MCStringRef *p_types, uint4 p_type_count, MCStringRef p_filter, MCStringRef p_initial, unsigned int p_options, MCStringRef &r_value, MCStringRef &r_result)
{
    if (!MCModeMakeLocalWindows())
    {
        bool t_plural = (p_options & MCA_OPTION_PLURAL) != 0;
        MCAutoStringRef t_resolved_path;
        /* UNCHECKED */ MCS_resolvepath(p_initial, &t_resolved_path);
        MCStringRef *t_rtypes;
        uindex_t t_count;

        if (types_to_remote_types(p_types, p_type_count, t_rtypes, t_count))
		{
            MCRemoteFileDialog(p_title, p_prompt, t_rtypes, t_count, NULL, *t_resolved_path, true, t_plural, r_result);
            for (uint32_t i = 0; i < t_count; ++i)
                MCValueRelease(t_rtypes[i]);

            MCMemoryDeleteArray(t_rtypes);
        }
		return 1;
	}

	GtkWidget *dialog ;
	
    dialog = create_open_dialog(p_title == NULL ? p_prompt : p_title, GTK_FILE_CHOOSER_ACTION_SAVE );

	if ( p_type_count > 0 ) 
		add_dialog_filters ( dialog, p_types , p_type_count );
	else
		add_dialog_filter_string(dialog, p_filter);

	// If we are given an initial
    if (p_initial != nil)
	{
		if (MCS_exists(p_initial, True))
        {
            MCAutoStringRef t_resolved;
            /* UNCHECKED */ MCS_resolvepath(p_initial, &t_resolved);
            MCAutoStringRefAsSysString t_resolved_sys;
            t_resolved_sys.Lock(*t_resolved);
            gtk_file_chooser_set_filename(GTK_FILE_CHOOSER(dialog), *t_resolved_sys);
		}
		else
		{
            MCAutoStringRef t_folder;
            MCAutoStringRef t_name;
            uindex_t t_last_slash;
            bool t_folder_exists;

            if (!MCStringLastIndexOfChar(p_initial, '/', UINDEX_MAX, kMCStringOptionCompareExact, t_last_slash))
            {
                /* UNCHECKED */ MCStringCopy(p_initial, &t_name);
                t_folder_exists = false;
            }
            else
            {
                MCAutoStringRef t_tmp_folder;
                MCStringCopySubstring(p_initial, MCRangeMakeMinMax(t_last_slash + 1, MCStringGetLength(p_initial)), &t_name);
                MCStringCopySubstring(p_initial, MCRangeMake(0, t_last_slash), &t_tmp_folder);

                if (MCS_exists(*t_tmp_folder, False))
                    /* UNCHECKED */ MCS_resolvepath(*t_tmp_folder, &t_folder);
                else
                    /* UNCHECKED */ MCStringCopy(*t_tmp_folder, &t_folder);

                t_folder_exists = true;
            }

            MCAutoStringRefAsSysString t_folder_sys, t_name_sys;

            if (t_folder_exists)
            {
                /* UNCHECKED */ t_folder_sys.Lock(*t_folder);
                gtk_file_chooser_set_current_folder(GTK_FILE_CHOOSER(dialog), *t_folder_sys);
            }
            else
                gtk_file_chooser_set_current_folder(GTK_FILE_CHOOSER(dialog), G_last_saved_path);

            /* UNCHECKED */ t_name_sys.Lock(*t_name);
            gtk_file_chooser_set_current_name(GTK_FILE_CHOOSER(dialog), *t_name_sys);
		}
	}
	else
	{
		gtk_file_chooser_set_current_folder(GTK_FILE_CHOOSER(dialog), G_last_saved_path);
	}
	
    run_dialog(dialog, r_value) ;

    MCStringCreateWithSysString(get_current_filter_name(dialog), r_result);

	if (G_last_saved_path != NULL)
		g_free(G_last_saved_path);
	G_last_saved_path = gtk_file_chooser_get_current_folder ( GTK_FILE_CHOOSER ( dialog ) ) ;

	close_dialog ( dialog ) ;
        
        return(1);
	
}




int MCA_folder(MCStringRef p_title, MCStringRef p_prompt, MCStringRef p_initial, unsigned int p_options, MCStringRef &r_value, MCStringRef &r_result)
{
    MCAutoStringRef t_resolved;
    if (p_initial != nil)
        /* UNCHECKED */ MCS_resolvepath(p_initial, &t_resolved);
    else
        MCS_getcurdir(&t_resolved);

    if (!MCModeMakeLocalWindows())
    {
        MCRemoteFolderDialog(p_title, p_prompt, *t_resolved, r_value);
		return 0;
	}
	
	//////////

	GtkWidget *dialog ;
	
	
    dialog = create_open_dialog(p_title == nil || MCStringGetLength(p_title) == 0  ? p_prompt : p_title, GTK_FILE_CHOOSER_ACTION_SELECT_FOLDER );

    MCAutoStringRefAsSysString t_resolved_sys;
    /* UNCHECKED */ t_resolved_sys.Lock(*t_resolved);
    if (p_initial != NULL)
        gtk_file_chooser_set_current_folder(GTK_FILE_CHOOSER(dialog), *t_resolved_sys);

	
    run_dialog(dialog, r_value);
    close_dialog(dialog);
        
        return (1);
	
}





// ---===================================================---
//
//           Colour routines
//
// ---===================================================---


bool MCA_color(MCStringRef p_title, MCColor p_initial_color, bool p_as_sheet, bool& r_chosen, MCColor& r_chosen_color)
{
	GtkWidget * dialog ;
	GtkColorSelection *colorsel;
    GdkColor gdk_color;
	
	gtk_init();
	
    gdk_color . red = p_initial_color . red;
    gdk_color . green = p_initial_color . green;
    gdk_color . blue = p_initial_color . blue;
		
    MCAutoStringRefAsSysString t_title;
    /* UNCHECKED */ t_title.Lock(p_title);
    dialog = gtk_color_selection_dialog_new  (*t_title);
	make_front_widget ( dialog ) ;
#ifdef _LINUX_GTK3
	colorsel = GTK_COLOR_SELECTION ( gtk_color_selection_dialog_get_color_selection ( GTK_COLOR_SELECTION_DIALOG (dialog) ) );
#else
	colorsel = GTK_COLOR_SELECTION ( GTK_COLOR_SELECTION_DIALOG (dialog)->colorsel );
#endif

	gtk_color_selection_set_current_color  ( colorsel, &gdk_color ) ;

	guint t_idle_id;
	t_idle_id = g_timeout_add(100, gtk_idle_callback, NULL);

	gint t_response;
	t_response = gtk_dialog_run(GTK_DIALOG (dialog));
	remove_idle_callback(t_idle_id);

	if (t_response == GTK_RESPONSE_OK)
	{
        gtk_color_selection_get_current_color(colorsel, &gdk_color);

		r_chosen_color . red = gdk_color . red;
		r_chosen_color . blue = gdk_color . blue;
		r_chosen_color . green = gdk_color . green;
		r_chosen = true;
	}
	else
	{
		r_chosen = false;
	}
	
	
	gtk_widget_destroy(dialog);

	while (gtk_events_pending())
		gtk_main_iteration();
	
	return true;
}

// MERG-2013-08-18: Stubs for colorDialogColors.
void MCA_setcolordialogcolors(MCColor* p_colors, uindex_t p_count)
{

}

void MCA_getcolordialogcolors(MCColor*& r_colors, uindex_t& r_count)
{
	r_count = 0;
}

// ---===================================================---
//
//           Printer dialog routines
//
// ---===================================================---

// OXT-Beyond: both dialogs start with what the script has set, and give the
// script what the user has chosen. (They started with GTK's defaults. Of the
// printer's, only the printer and the file were read, and the paper went back to
// the default one.)

// (of GTK 2.12: the headers in thirdparty/ are GTK 2.10's)
extern "C" GList *gtk_paper_size_get_paper_sizes(gboolean include_custom);

static MCStringRef copy_utf8_string(const char *p_text)
{
	MCStringRef t_string;
	if (p_text == NULL ||
		!MCStringCreateWithBytes((const byte_t *)p_text, strlen(p_text), kMCStringEncodingUTF8, false, t_string))
		return nil;
	return t_string;
}

// What the dialog offers besides the properties of a script. GTK calls an option
// for lp (the tray, the quality, two pages on one side) "cups-" and its name.
// (Both-sided printing is the printDuplex's.)
static void add_print_option(const gchar *p_key, const gchar *p_value, gpointer p_options)
{
	if (strcmp(p_key, GTK_PRINT_SETTINGS_REVERSE) == 0 && strcmp(p_value, "true") == 0)
		MCLinuxPrintAppendOption((MCStringRef)p_options, "OutputOrder", "Reverse");
	else if (strncmp(p_key, "cups-", 5) == 0 && *p_value != '\0' && strcmp(p_value, "gtk-ignore-value") != 0 &&
		strcmp(p_key, "cups-Duplex") != 0 && strcmp(p_key, "cups-sides") != 0)
		MCLinuxPrintAppendOption((MCStringRef)p_options, p_key + 5, p_value);
}

// The paper of that size in points: one with a name, such as A4, if there is one
static GtkPaperSize *copy_paper_size(uint4 p_width, uint4 p_height)
{
	GtkPaperSize *t_paper = NULL;
	GList *t_known_papers = gtk_paper_size_get_paper_sizes(FALSE);
	for (GList *t_item = t_known_papers; t_item != NULL; t_item = t_item -> next)
	{
		GtkPaperSize *t_known = (GtkPaperSize *)t_item -> data;
		if (t_paper == NULL &&
			fabs(gtk_paper_size_get_width(t_known, GTK_UNIT_POINTS) - p_width) < 1.0 &&
			fabs(gtk_paper_size_get_height(t_known, GTK_UNIT_POINTS) - p_height) < 1.0)
			t_paper = t_known;
		else
			gtk_paper_size_free(t_known);
	}
	g_list_free(t_known_papers);

	if (t_paper == NULL)
		t_paper = gtk_paper_size_new_custom("custom", "Custom", p_width, p_height, GTK_UNIT_POINTS);
	return t_paper;
}

// The paper and its orientation as the dialogs take them
static GtkPageSetup *create_page_setup(const PSPrinterSettings &p_settings, bool p_with_paper)
{
	GtkPageSetup *t_setup;
	t_setup = gtk_page_setup_new();
	if (p_with_paper)
	{
		GtkPaperSize *t_paper;
		t_paper = copy_paper_size(p_settings . paper_size_width, p_settings . paper_size_height);
		gtk_page_setup_set_paper_size_and_default_margins(t_setup, t_paper);
		gtk_paper_size_free(t_paper);
	}
	gtk_page_setup_set_orientation(t_setup,
            p_settings . orientation == PRINTER_ORIENTATION_PORTRAIT ? GTK_PAGE_ORIENTATION_PORTRAIT :
            p_settings . orientation == PRINTER_ORIENTATION_LANDSCAPE ? GTK_PAGE_ORIENTATION_LANDSCAPE :
            p_settings . orientation == PRINTER_ORIENTATION_REVERSE_PORTRAIT ? GTK_PAGE_ORIENTATION_REVERSE_PORTRAIT :
            /*p_settings . orientation == PRINTER_ORIENTATION_REVERSE_LANDSCAPE ?*/ GTK_PAGE_ORIENTATION_REVERSE_LANDSCAPE);
	return t_setup;
}

MCPrinterDialogResult MCA_gtk_printer_setup ( PSPrinterSettings &p_settings )
{
	GtkPrintUnixDialog * dialog ;
	gint ret_code ;
	MCPrinterDialogResult result  = PRINTER_DIALOG_RESULT_CANCEL ;

	gtk_init();
	
	dialog = (GtkPrintUnixDialog *)gtk_print_unix_dialog_new  ( "Printer setup", NULL );
	make_front_widget ( (GtkWidget *)dialog ) ;
	
	gtk_print_unix_dialog_set_manual_capabilities ( GTK_PRINT_UNIX_DIALOG(dialog), GTK_PRINT_CAPABILITY_GENERATE_PDF);

    GtkPrintSettings *t_settings;
    t_settings = gtk_print_settings_new();
	MCAutoStringRefAsUTF8String t_printer_name;
	if (p_settings . printername != nil && !MCStringIsEmpty(p_settings . printername) && t_printer_name . Lock(p_settings . printername))
		gtk_print_settings_set_printer(t_settings, *t_printer_name);
    gtk_print_settings_set_n_copies(t_settings, p_settings . copies);
	// (Neither says whether the script has set it, so without them it is the
	// printer's or GTK's own default that shows)
	if (p_settings . collate)
		gtk_print_settings_set_collate(t_settings, TRUE);
	if (p_settings . duplex_mode != PRINTER_DUPLEX_MODE_SIMPLEX)
		gtk_print_settings_set_duplex(t_settings,
            p_settings . duplex_mode == PRINTER_DUPLEX_MODE_LONG_EDGE ? GTK_PRINT_DUPLEX_HORIZONTAL : GTK_PRINT_DUPLEX_VERTICAL);
	if (p_settings . page_range_count > 0)
	{
		// (GTK's first page is 0)
		MCAutoArray<GtkPageRange> t_ranges;
		if (t_ranges . New(p_settings . page_range_count))
		{
			for (int4 i = 0; i < p_settings . page_range_count; i++)
			{
				t_ranges[i] . start = p_settings . page_ranges[i] . from - 1;
				t_ranges[i] . end = p_settings . page_ranges[i] . to - 1;
			}
			gtk_print_settings_set_print_pages(t_settings, GTK_PRINT_PAGES_RANGES);
			gtk_print_settings_set_page_ranges(t_settings, t_ranges . Ptr(), t_ranges . Size());
		}
	}
    gtk_print_unix_dialog_set_settings(dialog, t_settings);
    g_object_unref(t_settings);

	// (Only shown: the page setup dialog is where it is chosen)
	GtkPageSetup *t_setup;
	t_setup = create_page_setup(p_settings, true);
	gtk_print_unix_dialog_set_page_setup(dialog, t_setup);
	g_object_unref(t_setup);
    
	guint t_idle_id;
	t_idle_id = g_timeout_add(100, gtk_idle_callback, NULL);
	ret_code = gtk_dialog_run(GTK_DIALOG (dialog)) ;
	remove_idle_callback(t_idle_id);

	GtkPrinter*     t_printer ;
	t_printer = ret_code == GTK_RESPONSE_OK ? gtk_print_unix_dialog_get_selected_printer  ( GTK_PRINT_UNIX_DIALOG ( dialog ) ) : NULL ;
	if ( t_printer != NULL ) 
	{
		result = PRINTER_DIALOG_RESULT_OKAY ;
		
		MCValueRelease(p_settings . printername);
		p_settings . printername = copy_utf8_string(gtk_printer_get_name ( t_printer ));

        GtkPrintSettings* t_printer_settings ;
		t_printer_settings = gtk_print_unix_dialog_get_settings  ( GTK_PRINT_UNIX_DIALOG ( dialog )) ;
        
		// Only "Print to File" has the address of a file among its settings. (It
		// was known by that name, which it has in English only.)
		const gchar *t_uri;
		t_uri = gtk_print_settings_get ( t_printer_settings, GTK_PRINT_SETTINGS_OUTPUT_URI);
		gchar *t_path;
		t_path = t_uri != NULL ? g_filename_from_uri(t_uri, NULL, NULL) : NULL;
		MCValueRelease(p_settings . outputfilename);
		p_settings . outputfilename = copy_utf8_string(t_path);
		p_settings . printertype = t_path != NULL ? PRINTER_OUTPUT_FILE : PRINTER_OUTPUT_DEVICE ;
		g_free(t_path);

		// (The dialog doesn't offer copies for a file, nor to collate one copy, and
		// then says 1 and false)
		if (p_settings . printertype == PRINTER_OUTPUT_DEVICE)
		{
			p_settings . copies = MCMax(gtk_print_settings_get_n_copies  ( t_printer_settings ), 1) ;
			if (p_settings . copies > 1)
				p_settings . collate = gtk_print_settings_get_collate ( t_printer_settings ) ;
		}
		if (gtk_print_settings_get(t_printer_settings, GTK_PRINT_SETTINGS_DUPLEX) != NULL)
			switch ( gtk_print_settings_get_duplex  ( t_printer_settings ) )
			{
				case GTK_PRINT_DUPLEX_SIMPLEX:
					p_settings . duplex_mode = PRINTER_DUPLEX_MODE_SIMPLEX ;
				break ;
				
				case GTK_PRINT_DUPLEX_HORIZONTAL:
					p_settings . duplex_mode = PRINTER_DUPLEX_MODE_LONG_EDGE ;
				break ;
				
				case GTK_PRINT_DUPLEX_VERTICAL:
					p_settings . duplex_mode = PRINTER_DUPLEX_MODE_SHORT_EDGE ;
				break ;
			}

		free(p_settings . page_ranges);
		p_settings . page_ranges = NULL;
		p_settings . page_range_count = PRINTER_PAGE_RANGE_ALL;
		if (gtk_print_settings_get_print_pages(t_printer_settings) == GTK_PRINT_PAGES_RANGES)
		{
			gint t_count = 0;
			GtkPageRange *t_ranges;
			t_ranges = gtk_print_settings_get_page_ranges(t_printer_settings, &t_count);
			for (gint i = 0; i < t_count; i++)
				// ("5-" has no last page)
				MCU_disjointrangeinclude(p_settings . page_ranges, p_settings . page_range_count, t_ranges[i] . start + 1, t_ranges[i] . end >= 0 ? t_ranges[i] . end + 1 : 65535);
			g_free(t_ranges);
		}

		MCValueRelease(p_settings . options);
		p_settings . options = nil;
		if (MCStringCreateMutable(0, p_settings . options))
			gtk_print_settings_foreach(t_printer_settings, add_print_option, p_settings . options);
        
        g_object_unref(t_printer_settings);
	}
	
	gtk_widget_destroy((GtkWidget *)dialog);

	while (gtk_events_pending())
		gtk_main_iteration();
	
	return (result);
}

MCPrinterDialogResult MCA_gtk_page_setup (PSPrinterSettings &p_settings)
{
	GtkWidget * dialog ;
	
	gint ret_code ;
	MCPrinterDialogResult result  = PRINTER_DIALOG_RESULT_CANCEL ;
	
	
	gtk_init();
	
	dialog = gtk_page_setup_unix_dialog_new  ( "Page setup dialog", NULL );
	make_front_widget ( dialog ) ;

	// A script that has set no paper has US Letter. The dialog then starts with the
	// paper of the user's country, as it always did
	GtkPageSetup *t_setup;
	t_setup = create_page_setup(p_settings, p_settings . paper_size_width != PRINTER_DEFAULT_PAGE_WIDTH || p_settings . paper_size_height != PRINTER_DEFAULT_PAGE_HEIGHT);
	gtk_page_setup_unix_dialog_set_page_setup(GTK_PAGE_SETUP_UNIX_DIALOG(dialog), t_setup);
	g_object_unref(t_setup);

	guint t_idle_id;
	t_idle_id = g_timeout_add(100, gtk_idle_callback, NULL);
	
	ret_code = gtk_dialog_run(GTK_DIALOG (dialog)) ;
	remove_idle_callback(t_idle_id);
	
	if ( ret_code == GTK_RESPONSE_OK ) 
	{
	
		result = PRINTER_DIALOG_RESULT_OKAY ;
		
		GtkPageSetup* t_page_setup ;
		t_page_setup = gtk_page_setup_unix_dialog_get_page_setup  ( GTK_PAGE_SETUP_UNIX_DIALOG ( dialog ) ) ;
		
			
		// (A4 is 595.28 by 841.89 points, and was 595 by 841)
		GtkPaperSize *t_page_paper = gtk_page_setup_get_paper_size(t_page_setup);
		p_settings . paper_size_width = (uint4)(gtk_paper_size_get_width(t_page_paper, GTK_UNIT_POINTS) + 0.5) ;
		p_settings . paper_size_height = (uint4)(gtk_paper_size_get_height(t_page_paper, GTK_UNIT_POINTS) + 0.5) ;
		
		GtkPageOrientation tGtkOr = gtk_page_setup_get_orientation  ( t_page_setup ) ;
		switch(tGtkOr)
		{
			case GTK_PAGE_ORIENTATION_PORTRAIT:
				p_settings . orientation = PRINTER_ORIENTATION_PORTRAIT ;
			break ;
				
			case GTK_PAGE_ORIENTATION_LANDSCAPE:
				p_settings . orientation = PRINTER_ORIENTATION_LANDSCAPE ;
			break ;
				
			case GTK_PAGE_ORIENTATION_REVERSE_PORTRAIT:
				p_settings . orientation = PRINTER_ORIENTATION_REVERSE_PORTRAIT ;
			break ;
				
			case GTK_PAGE_ORIENTATION_REVERSE_LANDSCAPE:
				p_settings . orientation = PRINTER_ORIENTATION_REVERSE_LANDSCAPE ;
			break ;
		}
		
		
	}
	
	gtk_widget_destroy(dialog);

	while (gtk_events_pending())
		gtk_main_iteration();
	
	return (result );
}

////////////////////////////////////////////////////////////////////////////////

bool MCLinuxPageSetupEncode(const MCLinuxPageSetup& setup, MCDataRef &r_data)
{
	return false;
}

bool MCLinuxPageSetupDecode(MCDataRef p_data, MCLinuxPageSetup& setup)
{
	return false;
}

////////////////////////////////////////////////////////////////////////////////

bool MCLinuxPrintSetupEncode(const MCLinuxPrintSetup& setup, MCDataRef &r_data)
{
	return false;
}

bool MCLinuxPrintSetupDecode(MCDataRef p_data, MCLinuxPrintSetup& setup)
{
	return false;
}

////////////////////////////////////////////////////////////////////////////////
