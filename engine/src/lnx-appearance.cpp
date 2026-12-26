/* Copyright (C) 2026 OXT-Beyond contributors.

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

#include "lnxprefix.h"

#include "globdefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "filedefs.h"
#include "mcstring.h"
#include "globals.h"
#include "interface-settings.h"
#include "stack.h"
#include "uidc.h"

#include "lnx-appearance.h"

#include <gtk/gtk.h>
#include <strings.h>

////////////////////////////////////////////////////////////////////////////////

// g_object_get is variadic, so the weak link gives a pointer to it rather than a function of
// its name (as lnxcursor.cpp uses it)
typedef void (*g_object_getPTR) (void *widget, const gchar *first_property_name, ...);
extern g_object_getPTR g_object_get_ptr;

// The name of GTK's theme. It is NULL without one, and the caller's to free
static gchar *copy_theme_name(void)
{
	GtkSettings *t_settings = gtk_settings_get_default();
	if (t_settings == NULL)
		return NULL;
	gchar *t_name = NULL;
	g_object_get_ptr(t_settings, "gtk-theme-name", &t_name, NULL);
	return t_name;
}

// The name of the theme that was last seen
static gchar *s_theme_name = NULL;

// Whether the theme's name differs from the one last seen (and remember the new one)
static bool theme_name_changed(void)
{
	gchar *t_name = copy_theme_name();
	// (strcmp, as g_strcmp0 is not among the weakly linked GLib calls)
	bool t_changed;
	if (t_name == NULL || s_theme_name == NULL)
		t_changed = (t_name != s_theme_name);
	else
		t_changed = (strcmp(t_name, s_theme_name) != 0);
	g_free(s_theme_name);
	s_theme_name = t_name;
	return t_changed;
}

bool MCLinuxThemeNameSaysDark(const char *p_name)
{
	if (p_name == NULL)
		return false;
	for (const char *t_char = p_name; *t_char != '\0'; t_char++)
		if (strncasecmp(t_char, "dark", 4) == 0)
			return true;
	return false;
}

////////////////////////////////////////////////////////////////////////////////

// GNOME 42 and later, and the desktops built on its settings, switch with the color-scheme of
// org.gnome.desktop.interface, which a theme of GTK 2 never sees. GIO is weakly linked, and the
// schema is looked up first, as g_settings_new aborts on one that is not installed.

extern "C" int initialise_weak_link_gio(void);

// The GLib headers the engine builds with (thirdparty/headers/linux) are
// older than GSettings, so the few GIO calls used here are declared as GIO
// declares them (linux.stubs binds them); with a GIO header already in,
// its own declarations stand.
#ifndef __G_SETTINGS_H__
extern "C"
{
	typedef struct _GSettings GSettings;
	typedef struct _GSettingsSchema GSettingsSchema;
	typedef struct _GSettingsSchemaSource GSettingsSchemaSource;
	GSettingsSchemaSource *g_settings_schema_source_get_default(void);
	GSettingsSchema *g_settings_schema_source_lookup(GSettingsSchemaSource *source, const gchar *schema_id, gboolean recursive);
	gboolean g_settings_schema_has_key(GSettingsSchema *schema, const gchar *name);
	void g_settings_schema_unref(GSettingsSchema *schema);
	GSettings *g_settings_new(const gchar *schema_id);
	gchar *g_settings_get_string(GSettings *settings, const gchar *key);
}
#endif

static bool s_desktop_settings_tried = false;
static GSettings *s_desktop_settings = NULL;
// Whether the desktop was dark when last looked at (-1: not yet)
static int s_desktop_dark = -1;

static void desktop_color_scheme_changed(GSettings *p_settings, gchar *p_key, gpointer p_data);

static GSettings *desktop_interface_settings(void)
{
	if (s_desktop_settings_tried)
		return s_desktop_settings;
	s_desktop_settings_tried = true;
	if (initialise_weak_link_gio() == 0)
		return NULL;
	GSettingsSchemaSource *t_source = g_settings_schema_source_get_default();
	if (t_source == NULL)
		return NULL;
	GSettingsSchema *t_schema = g_settings_schema_source_lookup(t_source, "org.gnome.desktop.interface", TRUE);
	if (t_schema == NULL)
		return NULL;
	bool t_has_key = g_settings_schema_has_key(t_schema, "color-scheme");
	g_settings_schema_unref(t_schema);
	if (!t_has_key)
		return NULL;
	s_desktop_settings = g_settings_new("org.gnome.desktop.interface");
	if (s_desktop_settings != NULL)
		g_signal_connect_data(s_desktop_settings, "changed::color-scheme", G_CALLBACK(desktop_color_scheme_changed), NULL, NULL, (GConnectFlags)0);
	return s_desktop_settings;
}

// Elsewhere, and with "default", a theme whose name says so is a dark desktop
static bool theme_says_dark(void)
{
	gchar *t_name = copy_theme_name();
	bool t_dark = MCLinuxThemeNameSaysDark(t_name);
	g_free(t_name);
	return t_dark;
}

bool MCLinuxDesktopPrefersDark(void)
{
	int t_dark = -1;
	GSettings *t_settings = desktop_interface_settings();
	if (t_settings != NULL)
	{
		gchar *t_scheme = g_settings_get_string(t_settings, "color-scheme");
		if (t_scheme != NULL)
		{
			if (strcmp(t_scheme, "prefer-dark") == 0)
				t_dark = 1;
			else if (strcmp(t_scheme, "prefer-light") == 0)
				t_dark = 0;
			g_free(t_scheme);
		}
	}
	if (t_dark < 0)
		t_dark = theme_says_dark() ? 1 : 0;
	s_desktop_dark = t_dark;
	return t_dark == 1;
}

////////////////////////////////////////////////////////////////////////////////

// systemAppearanceChanged to the defaultStack's card, once: a switch that
// changes both the color-scheme and the theme comes in twice
static void send_system_appearance_changed(void)
{
	if (!MCdefaultstackptr . IsValid())
		return;
	MCObject *t_card = MCdefaultstackptr -> getcurcard();
	MCscreen -> cancelmessageobject(t_card, MCM_system_appearance_changed);
	MCscreen -> delaymessage(t_card, MCM_system_appearance_changed);
}

static void desktop_color_scheme_changed(GSettings *p_settings, gchar *p_key, gpointer p_data)
{
	int t_was = s_desktop_dark;
	bool t_dark = MCLinuxDesktopPrefersDark();
	if (MCInterfaceWindowSettings() . use_desktop_appearance && t_was != (t_dark ? 1 : 0))
		send_system_appearance_changed();
}

void MCLinuxAppearanceStart(void)
{
	theme_name_changed();
}

void MCLinuxAppearanceThemeHasChanged(void)
{
	if (theme_name_changed())
		send_system_appearance_changed();
	// (The name may be the setting, so it is looked at again)
	if (s_desktop_dark >= 0)
		MCLinuxDesktopPrefersDark();
}
