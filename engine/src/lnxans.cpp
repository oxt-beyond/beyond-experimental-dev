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
#include "oxterror.h"
#include "ans.h"
#include "stack.h"
#include "stacklst.h"
#include "dispatch.h"
#include "globals.h"
#include "currentstacks.h"
#include "util.h"
#include "printer.h"
#include "osspec.h"

#include "lnxdc.h"
#include "lnx-inputwait.h"
#include "lnxpsprinter.h"
#include "lnxans.h"
#include "nomemory.h"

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

struct OXTLinuxPageSetup
{
	int32_t paper_width;
	int32_t paper_height;
	int32_t left_margin, top_margin, right_margin, bottom_margin;
	uint32_t orientation;
};

////////////////////////////////////////////////////////////////////////////////

struct OXTLinuxPrintSetup
{
};

////////////////////////////////////////////////////////////////////////////////

typedef GtkWidget* (*gtk_file_chooser_dialog_newPTR )  (const gchar *title,  GtkWindow *parent, GtkFileChooserAction action, const gchar *first_button_text, GtkResponseType first_button_response, ...) ; //, const gchar *second_button_text, GtkResponseType second_button_response, void *EOF );
extern gtk_file_chooser_dialog_newPTR gtk_file_chooser_dialog_new_ptr;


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
	OXTAutoCustomPointer<char, OXTCStringFree> t_path;
	if (!OXTCStringFormat(&t_path, "%s/bus", t_folder))
		return false;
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
		
        gdk_event_handler_set(&gdk_event_fn, OXTscreen, &gdk_event_fn_lost);
		gdk_error_trap_push(); 		// Disable all x-error trapping ...
		
		
		// These are free'd in gtk_file_tidy_up that is called from OXTscreen::close()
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

// A copy of the text up to the first p_end, or of all of it if it has none, for the caller to
// free. Nil without memory for it
static char *copy_text_up_to(const char *p_text, char p_end)
{
	const char *t_end;
	t_end = strchr(p_text, p_end);
	return t_end != NULL ? strndup(p_text, t_end - p_text) : strdup(p_text);
}

// Return the name of the filter
static char * get_filter_name (const char * p_type )
{
	return copy_text_up_to(p_type, '|');
}

// Return ALL the masks from the filter
static char * get_filter_masks (const char * p_type )
{
	// Find first delimiter
	const char *t_ptr;
	t_ptr = strchr(p_type, '|');
	if (t_ptr == NULL)
		return (NULL);	// Something went wrong!

	return copy_text_up_to(t_ptr + 1, '|');
}

	
	
// Count how many masks we have in the filter
static uint4 get_filter_count ( char * p_masks ) 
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
static char * get_next_mask ( const char *p_masks ) 
{
	return copy_text_up_to(p_masks, ',');
}	



// Get mask number <p_mask_id> from the comma delimited list of masks.
static char * get_filter_mask ( uint4 p_mask_id, char * p_masks ) 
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
	extern bool OXTLinuxDialogKeepKeyboard(GdkWindow *p_dialog);
	OXTLinuxDialogKeepKeyboard(p_event->window);
	return FALSE;
}

// Make the GTK dialog passed in (p_widget) transient for the toplevel or
// default stack -- i.e. it will float above it.
void make_front_widget ( GtkWidget *p_widget)
{
	Window t_window = OXTDefaultStackGet() -> getwindow();
	if (t_window == DNULL && OXTTopStackGet() != nil)
		t_window = OXTTopStackGet() -> getwindow();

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
			extern bool OXTLinuxDialogWouldDragOwner(GdkWindow *p_owner);
			if (OXTLinuxDialogWouldDragOwner(t_window))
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
// (OXTLinuxInitGDK): its dialogs are as large as other programs' because the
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

struct OXTLinuxFileDialogSize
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
static OXTLinuxFileDialogSize s_file_dialog_kept;
static int s_file_dialog_scale = 1;
static bool s_file_dialog_opening = false;

static OXTLinuxFileDialogSize file_dialog_get_size(void)
{
	OXTLinuxFileDialogSize t_size;
	g_settings_get_ptr(s_file_dialog_settings, "window-size", "(ii)", &t_size . width, &t_size . height);
	g_settings_get_ptr(s_file_dialog_settings, "window-position", "(ii)", &t_size . x, &t_size . y);
	g_settings_get_ptr(s_file_dialog_settings, "sidebar-width", "i", &t_size . places);
	return t_size;
}

static void file_dialog_set_size(const OXTLinuxFileDialogSize& p_size)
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
	OXTLinuxGetDesktopOwnScale(((OXTScreenDC *)OXTscreen) -> getDisplay(), t_window_scale, t_font_scale);
	if (t_font_scale == 1)
		return;
	
	s_file_dialog_settings = file_dialog_open_settings();
	if (s_file_dialog_settings == nil)
		return;
	
	s_file_dialog_scale = t_window_scale;
	s_file_dialog_kept = file_dialog_get_size();
	
	OXTLinuxFileDialogSize t_size;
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
	
	OXTLinuxFileDialogSize t_size;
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

GtkWidget * create_open_dialog (OXTStringRef p_title , GtkFileChooserAction action)
{
	
	gtk_init();
	
	GtkWidget *dialog;

    OXTAutoStringRefAsSysString t_title;
    // (GTK takes a dialog without a title)
    dialog = gtk_file_chooser_dialog_new_ptr(t_title.Lock(p_title) ? *t_title : NULL, NULL, action,
											 GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL,
											 (action == GTK_FILE_CHOOSER_ACTION_SAVE) ? GTK_STOCK_SAVE : GTK_STOCK_OPEN, GTK_RESPONSE_ACCEPT,
											 NULL);
	make_front_widget( dialog ) ;
	return ( dialog ) ;
}





// (The fields of GTK's dialogs have the input method that the engine has)
static bool input_method_is_of_x11(void)
{
	return ((OXTScreenDC *)OXTscreen) -> IME_IsOfX11();
}

static gboolean gtk_idle_callback (gpointer data)
{
	OXTscreen -> expose();
	// (the dialog's loop runs in place of the engine's own)
	OXTS_answerendsignal();
	OXTLinuxInputMethodWait::GoesOn();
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
 

#ifndef _LINUX_GTK3
// (a GtkCallback)
static void find_field_with_text(GtkWidget *p_widget, gpointer x_field)
{
	GtkWidget *&x_found = *static_cast<GtkWidget **>(x_field);
	if (x_found != NULL)
		return;
	if (GTK_IS_ENTRY(p_widget) && *gtk_entry_get_text(GTK_ENTRY(p_widget)) != '\0')
		x_found = p_widget;
	else if (GTK_IS_CONTAINER(p_widget))
		gtk_container_forall(GTK_CONTAINER(p_widget), find_field_with_text, x_field);
}

// The path that was typed into a dialog that gives none, nil where there is none. While GTK 2 shows the
// files used last, as in the first dialog of a program, what is typed goes to its field for names, which is
// hidden then. Return and "Open" look whether there is such a file and close the dialog, and then GTK
// forgets it
static OXTStringRef copy_typed_filename(GtkWidget *p_dialog)
{
	GtkWidget *t_field = NULL;
	find_field_with_text(p_dialog, &t_field);
	if (t_field == NULL)
		return nil;

	// (GTK closes the dialog for no other ones: nothing says which folder they are in)
	const char *t_text = gtk_entry_get_text(GTK_ENTRY(t_field));
	if (*t_text != '/' && *t_text != '~')
		return nil;

	// (It adds a "/" to the name of a folder as it is typed, and gives none at the end)
	size_t t_length = strlen(t_text);
	while (t_length > 1 && t_text[t_length - 1] == '/')
		t_length--;

	OXTAutoStringRef t_typed, t_path;
	if (!OXTOrTellScript(OXTStringCreateWithBytes((const byte_t *)t_text, t_length, kOXTStringEncodingUTF8, false, &t_typed)))
		return nil;
	if (*t_text == '/')
		return t_typed.Take();
	return OXTS_resolvepath(*t_typed, &t_path) ? t_path.Take() : nil;
}
#endif

void run_dialog(GtkWidget *dialog, OXTStringRef &r_value)
{
	OXTLinuxInputMethodWait t_wait(input_method_is_of_x11(), OXTLinuxInputMethodWait::kDialog);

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
        OXTAutoStringRef t_filename;
		if ( gtk_file_chooser_get_select_multiple ( GTK_FILE_CHOOSER ( dialog ) ) )
		{
            OXTAutoListRef t_filenames;
            bool t_success;
            t_success = OXTListCreateMutable('\n', &t_filenames);

            GSList * t_filename_list ;
			
			t_filename_list = gtk_file_chooser_get_filenames ( GTK_FILE_CHOOSER ( dialog )) ;
			// The list and every name in it are ours to free once copied.
			GSList *t_iter = t_filename_list;
			while ( t_iter != NULL )
            {
                // (As in the files: a name that is no text in the encoding of the system)
                OXTAutoStringRef t_item;
                t_success = t_success &&
                    OXTStringCreateWithSysStringLossy((char*)t_iter -> data, &t_item) &&
                    OXTListAppend(*t_filenames, *t_item);

				g_free(t_iter -> data);
				t_iter = t_iter -> next ;
			}
			bool t_has_files = t_filename_list != NULL;
			g_slist_free(t_filename_list);

			if (t_has_files)
				OXTOrTellScript(t_success && OXTListCopyAsString(*t_filenames, &t_filename));
		}
		else
        {
            gchar *t_cstr_filename;
            t_cstr_filename = gtk_file_chooser_get_filename (GTK_FILE_CHOOSER (dialog));
			if (t_cstr_filename != NULL)
				OXTOrTellScript(OXTStringCreateWithSysStringLossy((char*)t_cstr_filename, &t_filename));
            g_free(t_cstr_filename);
		}

#ifndef _LINUX_GTK3
		if (*t_filename == nil)
			t_filename.Give(copy_typed_filename(dialog));
#endif

		// OXT-Beyond: (with no name it is the same as Cancel. It was an empty one, and no "Cancel")
        if (*t_filename != nil)
            r_value = OXTValueRetain(*t_filename);
	}
}



void close_dialog ( GtkWidget *dialog ) 
{
	OXTLinuxInputMethodWait t_wait(input_method_is_of_x11());

	gtk_widget_destroy(dialog);
#ifdef _LINUX_GTK3
	file_dialog_size_closed();
#endif

	while (gtk_events_pending())
		gtk_main_iteration();
	
}


void add_dialog_filters(GtkWidget *dialog, OXTStringRef *p_types, uint4 p_type_count)
{
	GtkFileFilter *filter ;
	
    if (p_type_count >= 1 )
	{
		for (uint4 a=0; a < p_type_count; a++)
		{
            // OXT-Beyond: a type with a character that the system's encoding
            // does not have is left out of the list. The engine ended.
            OXTAutoStringRefAsSysString t_type_str;
            if (!t_type_str.Lock(p_types[a]))
                continue;

			OXTAutoMallocPointer<char> t_filter_name;
			t_filter_name = get_filter_name(*t_type_str);
			if (!t_filter_name)
				continue;

			OXTAutoMallocPointer<char> t_filter_masks;
			t_filter_masks = get_filter_masks(*t_type_str);
			if (!t_filter_masks)
				continue;

			filter = gtk_file_filter_new();
			gtk_file_filter_set_name(filter, *t_filter_name);
			
			if (strcasecmp (*t_filter_name, "All files") != 0)
			{
				for ( uint4 m = 0 ; m < get_filter_count(*t_filter_masks); m++)
				{
					OXTAutoMallocPointer<char> t_filter_mask;
					t_filter_mask = get_filter_mask(m, *t_filter_masks);
					
					OXTAutoCustomPointer<char, OXTCStringFree> t_pattern;
					if (!t_filter_mask || !OXTCStringFormat(&t_pattern, "*.%s", *t_filter_mask))
						continue;

					gtk_file_filter_add_pattern(filter, *t_pattern);
				}
			}
			else
				gtk_file_filter_add_pattern ( filter, "*" );

			gtk_file_chooser_add_filter ( GTK_FILE_CHOOSER ( dialog ) , filter ) ;
		}
	}
		
}



extern bool OXTStringsSplit(OXTStringRef p_string, codepoint_t p_separator, OXTStringRef*&r_strings, uindex_t& r_count);

// Add the filters of an 'answer file' or 'ask file' "with filter" clause.
// The filter has the form the Windows dialog takes: either a single pattern
// ("*.txt"), or descriptions and patterns separated by commas or line feeds
// ("Text files,*.txt,JPEG images,*.jpg;*.jpeg"), several patterns for one
// description being separated by semicolons.
static void add_dialog_filter_string(GtkWidget *dialog, OXTStringRef p_filter)
{
    if (p_filter == nil || OXTStringIsEmpty(p_filter))
        return;

    OXTAutoStringRef t_filter;
    if (!OXTStringMutableCopy(p_filter, &t_filter) ||
        !OXTStringFindAndReplaceChar(*t_filter, '\n', ',', kOXTStringOptionCompareExact))
        return;

    OXTAutoStringRefArray t_parts;
    if (!OXTStringsSplit(*t_filter, ',', t_parts.PtrRef(), t_parts.CountRef()))
        return;

    uindex_t t_count = t_parts.Count();
    for (uindex_t i = 0; i < t_count; i += 2)
    {
        // A single item is both the description and the pattern
        OXTStringRef t_patterns;
        if (t_count == 1)
            t_patterns = t_parts[0];
        else if (i + 1 < t_count)
            t_patterns = t_parts[i + 1];
        else
            break;

        OXTStringRef t_name = t_parts[i];
        if (OXTStringIsEmpty(t_name))
            t_name = t_patterns;

        OXTAutoStringRefAsSysString t_name_sys, t_patterns_sys;
        if (OXTStringIsEmpty(t_patterns) ||
            !t_name_sys.Lock(t_name) || !t_patterns_sys.Lock(t_patterns))
            continue;

        OXTAutoMallocPointer<char> t_list;
        t_list = strdup(*t_patterns_sys);
        if (!t_list)
            continue;

        GtkFileFilter *t_gtk_filter = gtk_file_filter_new();
        gtk_file_filter_set_name(t_gtk_filter, *t_name_sys);

        char *t_state = nil;
        for (char *t_pattern = strtok_r(*t_list, ";", &t_state); t_pattern != nil;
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




bool file_has_path(OXTStringRef p_file)
{
    return ((OXTStringGetNativeCharAtIndex(p_file, 0) == '/' ) ||
            (OXTStringGetNativeCharAtIndex(p_file, 0) == '~' ) ||
            (OXTStringGetNativeCharAtIndex(p_file, 0) == '.' ) );
}



void set_initial_file ( GtkWidget *dialog, OXTStringRef p_initial, char * p_last_path)
{
	if ( p_initial != NULL )
    {
        OXTAutoStringRef t_resolved;
        bool t_success;
        if (file_has_path(p_initial))
            t_success = OXTS_resolvepath(p_initial, &t_resolved);
		else
        {
            OXTAutoStringRef t_current_dir;
            OXTAutoStringRef t_folder;
            OXTS_getcurdir(&t_current_dir);
            t_success = t_current_dir.IsSet() &&
                OXTStringFormat(&t_folder, "%@/%@", *t_current_dir, p_initial) &&
                OXTS_resolvepath(*t_folder, &t_resolved);
        }
			
        // (Without the path, or with one that the encoding of the system does not have, the
        // dialog starts where GTK has it start)
        OXTAutoStringRefAsSysString t_resolved_sys;
        if (!t_success || !t_resolved_sys.Lock(*t_resolved))
            return;

        if (OXTS_exists(*t_resolved, True)) // file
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
//           OXTA_* functions start here
//
// ---===================================================---

extern bool OXTStringsSplit(OXTStringRef p_string, codepoint_t p_separator, OXTStringRef*&r_strings, uindex_t& r_count);


static int do_answer_file(OXTStringRef p_title, OXTStringRef p_prompt, OXTStringRef *p_types, uint4 p_type_count, OXTStringRef p_filter, OXTStringRef p_initial, unsigned int p_options, OXTStringRef &r_value, OXTStringRef &r_result);

int OXTA_file(OXTStringRef p_title, OXTStringRef p_prompt, OXTStringRef p_filter, OXTStringRef p_initial, unsigned int p_options, OXTStringRef &r_value, OXTStringRef &r_result)
{	
    return do_answer_file(p_title, p_prompt, NULL, 0, p_filter, p_initial, p_options, r_value, r_result);
}




int OXTA_file_with_types(OXTStringRef p_title, OXTStringRef p_prompt, OXTStringRef *p_types, uint4 p_type_count, OXTStringRef p_initial, unsigned int p_options, OXTStringRef &r_value, OXTStringRef &r_result)
{
    return do_answer_file(p_title, p_prompt, p_types, p_type_count, nil, p_initial, p_options, r_value, r_result);
}

static int do_answer_file(OXTStringRef p_title, OXTStringRef p_prompt, OXTStringRef *p_types, uint4 p_type_count, OXTStringRef p_filter, OXTStringRef p_initial, unsigned int p_options, OXTStringRef &r_value, OXTStringRef &r_result)
{
	//////////

	GtkWidget *dialog ;
	
	
    // Create the file dialog with the correct prompt
    dialog = create_open_dialog ( p_title == NULL || OXTStringIsEmpty(p_title) ? p_prompt : p_title, GTK_FILE_CHOOSER_ACTION_OPEN );
	
	// If we have any filters, add them.
	if ( p_type_count > 0 ) 
        add_dialog_filters ( dialog, p_types , p_type_count );
    else
        add_dialog_filter_string(dialog, p_filter);

	
	if ( p_options & OXTA_OPTION_PLURAL ) 
		gtk_file_chooser_set_select_multiple ( GTK_FILE_CHOOSER ( dialog ) ,true );
	
    // If we have an initial file/folder then set it.
    set_initial_file ( dialog, p_initial, G_last_opened_path ) ;

	// Run the dialog ... this will be replaced with our own loop which will call the REV event handler too.

    run_dialog(dialog, r_value);

    if (r_value == nil)
        OXTMust(OXTStringCreateWithCString(OXTcancelstring, r_result));
    else if ((p_options & OXTA_OPTION_RETURN_FILTER) != 0)
        OXTOrTellScript(OXTStringCreateWithSysString(get_current_filter_name(dialog), r_result));

	
	if (G_last_opened_path != nil)
		g_free(G_last_opened_path);
	G_last_opened_path = gtk_file_chooser_get_current_folder ( GTK_FILE_CHOOSER ( dialog ) ) ;
	
	// All done, close the dialog.
	close_dialog ( dialog ) ;
        return(1);
}




static int do_ask_file(OXTStringRef p_title, OXTStringRef p_prompt, OXTStringRef *p_types, uint4 p_type_count, OXTStringRef p_filter, OXTStringRef p_initial, unsigned int p_options, OXTStringRef &r_value, OXTStringRef &r_result);

int OXTA_ask_file(OXTStringRef p_title, OXTStringRef p_prompt, OXTStringRef p_filter, OXTStringRef p_initial, unsigned int p_options, OXTStringRef &r_value, OXTStringRef &r_result)
{
    return do_ask_file(p_title, p_prompt, NULL, 0, p_filter, p_initial, p_options, r_value, r_result);
}


int OXTA_ask_file_with_types(OXTStringRef p_title, OXTStringRef p_prompt, OXTStringRef *p_types, uint4 p_type_count, OXTStringRef p_initial, unsigned int p_options, OXTStringRef &r_value, OXTStringRef &r_result)
{
    return do_ask_file(p_title, p_prompt, p_types, p_type_count, nil, p_initial, p_options, r_value, r_result);
}

static int do_ask_file(OXTStringRef p_title, OXTStringRef p_prompt, OXTStringRef *p_types, uint4 p_type_count, OXTStringRef p_filter, OXTStringRef p_initial, unsigned int p_options, OXTStringRef &r_value, OXTStringRef &r_result)
{
	GtkWidget *dialog ;
	
    dialog = create_open_dialog(p_title == NULL ? p_prompt : p_title, GTK_FILE_CHOOSER_ACTION_SAVE );

	if ( p_type_count > 0 ) 
		add_dialog_filters ( dialog, p_types , p_type_count );
	else
		add_dialog_filter_string(dialog, p_filter);

	// If we are given an initial
    if (p_initial != nil)
	{
		if (OXTS_exists(p_initial, True))
        {
            OXTAutoStringRef t_resolved;
            OXTAutoStringRefAsSysString t_resolved_sys;
            if (OXTS_resolvepath(p_initial, &t_resolved) &&
                t_resolved_sys.Lock(*t_resolved))
                gtk_file_chooser_set_filename(GTK_FILE_CHOOSER(dialog), *t_resolved_sys);
		}
		else
		{
            OXTAutoStringRef t_folder;
            OXTAutoStringRef t_name;
            uindex_t t_last_slash;
            bool t_folder_exists, t_has_name;

            if (!OXTStringLastIndexOfChar(p_initial, '/', UINDEX_MAX, kOXTStringOptionCompareExact, t_last_slash))
            {
                t_has_name = OXTStringCopy(p_initial, &t_name);
                t_folder_exists = false;
            }
            else
            {
                OXTAutoStringRef t_tmp_folder;
                t_has_name = OXTStringCopySubstring(p_initial, OXTRangeMakeMinMax(t_last_slash + 1, OXTStringGetLength(p_initial)), &t_name);
                t_folder_exists = OXTStringCopySubstring(p_initial, OXTRangeMake(0, t_last_slash), &t_tmp_folder) &&
                    (OXTS_exists(*t_tmp_folder, False) ? OXTS_resolvepath(*t_tmp_folder, &t_folder) : OXTStringCopy(*t_tmp_folder, &t_folder));
            }

            OXTAutoStringRefAsSysString t_folder_sys, t_name_sys;

            // (As in set_initial_file: what there is no memory for, and what the encoding of the
            // system does not have, is left out)
            if (t_folder_exists)
            {
                if (t_folder_sys.Lock(*t_folder))
                    gtk_file_chooser_set_current_folder(GTK_FILE_CHOOSER(dialog), *t_folder_sys);
            }
            else
                gtk_file_chooser_set_current_folder(GTK_FILE_CHOOSER(dialog), G_last_saved_path);

            if (t_has_name && t_name_sys.Lock(*t_name))
                gtk_file_chooser_set_current_name(GTK_FILE_CHOOSER(dialog), *t_name_sys);
		}
	}
	else
	{
		gtk_file_chooser_set_current_folder(GTK_FILE_CHOOSER(dialog), G_last_saved_path);
	}
	
    run_dialog(dialog, r_value) ;

    OXTOrTellScript(OXTStringCreateWithSysString(get_current_filter_name(dialog), r_result));

	if (G_last_saved_path != NULL)
		g_free(G_last_saved_path);
	G_last_saved_path = gtk_file_chooser_get_current_folder ( GTK_FILE_CHOOSER ( dialog ) ) ;

	close_dialog ( dialog ) ;
        
        return(1);
	
}




int OXTA_folder(OXTStringRef p_title, OXTStringRef p_prompt, OXTStringRef p_initial, unsigned int p_options, OXTStringRef &r_value, OXTStringRef &r_result)
{
	//////////

	GtkWidget *dialog ;
	
	
    dialog = create_open_dialog(p_title == nil || OXTStringGetLength(p_title) == 0  ? p_prompt : p_title, GTK_FILE_CHOOSER_ACTION_SELECT_FOLDER );

    // (As in set_initial_file)
    OXTAutoStringRef t_resolved;
    OXTAutoStringRefAsSysString t_resolved_sys;
    if (p_initial != NULL && OXTS_resolvepath(p_initial, &t_resolved) && t_resolved_sys.Lock(*t_resolved))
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


bool OXTA_color(OXTStringRef p_title, OXTColor p_initial_color, bool p_as_sheet, bool& r_chosen, OXTColor& r_chosen_color)
{
	GtkWidget * dialog ;
	GtkColorSelection *colorsel;
    GdkColor gdk_color;
	
	gtk_init();
	
    gdk_color . red = p_initial_color . red;
    gdk_color . green = p_initial_color . green;
    gdk_color . blue = p_initial_color . blue;
		
    OXTAutoStringRefAsSysString t_title;
    dialog = gtk_color_selection_dialog_new  (t_title.Lock(p_title) ? *t_title : "");
	make_front_widget ( dialog ) ;
#ifdef _LINUX_GTK3
	colorsel = GTK_COLOR_SELECTION ( gtk_color_selection_dialog_get_color_selection ( GTK_COLOR_SELECTION_DIALOG (dialog) ) );
#else
	colorsel = GTK_COLOR_SELECTION ( GTK_COLOR_SELECTION_DIALOG (dialog)->colorsel );
#endif

	gtk_color_selection_set_current_color  ( colorsel, &gdk_color ) ;

	OXTLinuxInputMethodWait t_wait(input_method_is_of_x11(), OXTLinuxInputMethodWait::kDialog);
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
void OXTA_setcolordialogcolors(OXTColor* p_colors, uindex_t p_count)
{

}

void OXTA_getcolordialogcolors(OXTColor*& r_colors, uindex_t& r_count)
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

// (The name of a printer, or the path of a file, or none)
static void set_to_utf8_string(OXTAutoStringRef& x_string, const char *p_text)
{
	x_string . Reset();
	if (p_text != NULL)
		OXTMust(OXTStringCreateWithBytes((const byte_t *)p_text, strlen(p_text), kOXTStringEncodingUTF8, false, &x_string));
}

// What the dialog offers besides the properties of a script. GTK calls an option
// for lp (the tray, the quality, two pages on one side) "cups-" and its name.
// (Both-sided printing is the printDuplex's.)
static void add_print_option(const gchar *p_key, const gchar *p_value, gpointer p_options)
{
	if (strcmp(p_key, GTK_PRINT_SETTINGS_REVERSE) == 0 && strcmp(p_value, "true") == 0)
		OXTOrTellScript(OXTLinuxPrintAppendOption((OXTStringRef)p_options, "OutputOrder", "Reverse"));
	else if (strncmp(p_key, "cups-", 5) == 0 && *p_value != '\0' && strcmp(p_value, "gtk-ignore-value") != 0 &&
		strcmp(p_key, "cups-Duplex") != 0 && strcmp(p_key, "cups-sides") != 0)
		OXTOrTellScript(OXTLinuxPrintAppendOption((OXTStringRef)p_options, p_key + 5, p_value));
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

OXTPrinterDialogResult OXTA_gtk_printer_setup ( PSPrinterSettings &p_settings )
{
	GtkPrintUnixDialog * dialog ;
	gint ret_code ;
	OXTPrinterDialogResult result  = PRINTER_DIALOG_RESULT_CANCEL ;

	gtk_init();
	
	dialog = (GtkPrintUnixDialog *)gtk_print_unix_dialog_new  ( "Printer setup", NULL );
	make_front_widget ( (GtkWidget *)dialog ) ;
	
	gtk_print_unix_dialog_set_manual_capabilities ( GTK_PRINT_UNIX_DIALOG(dialog), GTK_PRINT_CAPABILITY_GENERATE_PDF);

    GtkPrintSettings *t_settings;
    t_settings = gtk_print_settings_new();
	OXTAutoStringRefAsUTF8String t_printer_name;
	if (p_settings . printername . IsSet() && !OXTStringIsEmpty(*p_settings . printername) && t_printer_name . Lock(*p_settings . printername))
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
		OXTAutoArray<GtkPageRange> t_ranges;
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
    
	OXTLinuxInputMethodWait t_wait(input_method_is_of_x11(), OXTLinuxInputMethodWait::kDialog);
	guint t_idle_id;
	t_idle_id = g_timeout_add(100, gtk_idle_callback, NULL);
	ret_code = gtk_dialog_run(GTK_DIALOG (dialog)) ;
	remove_idle_callback(t_idle_id);

	GtkPrinter*     t_printer ;
	t_printer = ret_code == GTK_RESPONSE_OK ? gtk_print_unix_dialog_get_selected_printer  ( GTK_PRINT_UNIX_DIALOG ( dialog ) ) : NULL ;
	if ( t_printer != NULL ) 
	{
		result = PRINTER_DIALOG_RESULT_OKAY ;
		
		set_to_utf8_string(p_settings . printername, gtk_printer_get_name ( t_printer ));

        GtkPrintSettings* t_printer_settings ;
		t_printer_settings = gtk_print_unix_dialog_get_settings  ( GTK_PRINT_UNIX_DIALOG ( dialog )) ;
        
		// Only "Print to File" has the address of a file among its settings. (It
		// was known by that name, which it has in English only.)
		const gchar *t_uri;
		t_uri = gtk_print_settings_get ( t_printer_settings, GTK_PRINT_SETTINGS_OUTPUT_URI);
		gchar *t_path;
		t_path = t_uri != NULL ? g_filename_from_uri(t_uri, NULL, NULL) : NULL;
		set_to_utf8_string(p_settings . outputfilename, t_path);
		p_settings . printertype = t_path != NULL ? PRINTER_OUTPUT_FILE : PRINTER_OUTPUT_DEVICE ;
		g_free(t_path);

		// (The dialog doesn't offer copies for a file, nor to collate one copy, and
		// then says 1 and false)
		if (p_settings . printertype == PRINTER_OUTPUT_DEVICE)
		{
			p_settings . copies = OXTMax(gtk_print_settings_get_n_copies  ( t_printer_settings ), 1) ;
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
				OXTOrTellScript(OXTU_disjointrangeinclude(p_settings . page_ranges, p_settings . page_range_count, t_ranges[i] . start + 1, t_ranges[i] . end >= 0 ? t_ranges[i] . end + 1 : 65535));
			g_free(t_ranges);
		}

		p_settings . options . Reset();
		OXTMust(OXTStringCreateMutable(0, &p_settings . options));
		gtk_print_settings_foreach(t_printer_settings, add_print_option, *p_settings . options);
        
        g_object_unref(t_printer_settings);
	}
	
	gtk_widget_destroy((GtkWidget *)dialog);

	while (gtk_events_pending())
		gtk_main_iteration();
	
	return (result);
}

OXTPrinterDialogResult OXTA_gtk_page_setup (PSPrinterSettings &p_settings)
{
	GtkWidget * dialog ;
	
	gint ret_code ;
	OXTPrinterDialogResult result  = PRINTER_DIALOG_RESULT_CANCEL ;
	
	
	gtk_init();
	
	dialog = gtk_page_setup_unix_dialog_new  ( "Page setup dialog", NULL );
	make_front_widget ( dialog ) ;

	// A script that has set no paper has US Letter. The dialog then starts with the
	// paper of the user's country, as it always did
	GtkPageSetup *t_setup;
	t_setup = create_page_setup(p_settings, p_settings . paper_size_width != PRINTER_DEFAULT_PAGE_WIDTH || p_settings . paper_size_height != PRINTER_DEFAULT_PAGE_HEIGHT);
	gtk_page_setup_unix_dialog_set_page_setup(GTK_PAGE_SETUP_UNIX_DIALOG(dialog), t_setup);
	g_object_unref(t_setup);

	OXTLinuxInputMethodWait t_wait(input_method_is_of_x11(), OXTLinuxInputMethodWait::kDialog);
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

////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
