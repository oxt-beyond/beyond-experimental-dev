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

// The GTK 3 build's side of lnxgtkthemedrawing.h: what lnxgtkthemedrawing.cpp
// does with GTK 2's gtk_paint_* functions, done with GTK 3's style contexts.
//
// A style context here is made from the CSS nodes GTK 3 gives its own widgets
// ("scrollbar.vertical", "contents", "trough", "slider"), so a theme draws the
// engine's controls as it draws GTK's. No widget is made for it.
//
// The sizes a script can find out (how wide a scrollbar's arrows are, where
// its thumb starts, how large a checkbox's box is) are not GTK 3's: they are
// the ones the same theme gave with GTK 2, so that a stack is laid out, and
// answers a click, as it was. Only the look comes from GTK 3.

#include "lnxprefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "globals.h"
#include "uidc.h"
#include "lnxgtkthemedrawing.h"

#include <gtk/gtk.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

// These are variadic, so the weak link gives pointers to them
typedef void (*gtk_style_context_getPTR)(GtkStyleContext *context, GtkStateFlags state, ...);
extern gtk_style_context_getPTR gtk_style_context_get_ptr;
typedef void (*gtk_widget_style_getPTR)(GtkWidget *widget, const gchar *first_property_name, ...);
extern gtk_widget_style_getPTR gtk_widget_style_get_ptr;

////////////////////////////////////////////////////////////////////////////////

// What is beside a node in the one that it is in, which themes ask for
enum MCGtk3Place
{
	// Not said: to GTK it is then not an only child, nor a first or a last one
	kPlaceUnknown,
	// A notebook's pages: Adwaita has "notebook > stack:not(:only-child)"
	kPlaceAfterHeader,
	// An option menu's button is all there is of it, and a combo box's has the
	// field before it. Breeze has "button.combo:not(:only-child)" for the
	// second, in a field's colours
	kPlaceAlone,
	kPlaceAfterEntry
};

// The CSS nodes that a style context is made from, outermost first
struct MCGtk3Node
{
	// The node's name, and its classes separated by spaces
	const char *name;
	const char *classes;
	MCGtk3Place place;
};

#define MAX_NODES 5

enum MCGtk3Style
{
	kStyleWindow,
	kStyleButton,
	kStyleDefaultButton,
	kStyleCheck,
	kStyleRadio,
	kStyleHScrollbar,
	kStyleHScrollbarTrough,
	kStyleHScrollbarSlider,
	kStyleVScrollbar,
	kStyleVScrollbarTrough,
	kStyleVScrollbarSlider,
	kStyleHScrollbarButtonUp,
	kStyleHScrollbarButtonDown,
	kStyleVScrollbarButtonUp,
	kStyleVScrollbarButtonDown,
	kStyleEntry,
	kStyleEntryFrame,
	kStyleComboButton,
	kStyleComboArrow,
	kStyleOptionButton,
	kStyleOptionArrow,
	kStyleTooltip,
	kStyleFrame,
	kStyleHProgressTrough,
	kStyleHProgressBar,
	kStyleVProgressTrough,
	kStyleVProgressBar,
	kStyleNotebook,
	kStyleNotebookPage,
	kStyleHeaderTop,
	kStyleHeaderBottom,
	kStyleHeaderLeft,
	kStyleHeaderRight,
	kStyleTabTop,
	kStyleTabBottom,
	kStyleTabLeft,
	kStyleTabRight,
	kStyleSpinButton,
	kStyleSpinButtonUp,
	kStyleSpinButtonDown,
	kStyleSpinArrowUp,
	kStyleSpinArrowDown,
	kStyleMenuItem,
	kStyleHScaleTrough,
	kStyleHScaleSlider,
	kStyleVScaleTrough,
	kStyleVScaleSlider,
	kStyleHandle,

	kStyleCount
};

static const MCGtk3Node s_nodes[kStyleCount][MAX_NODES] =
{
	/* kStyleWindow */ {{"window", "background"}},
	/* kStyleButton */ {{"window", "background"}, {"button", "text-button"}},
	/* kStyleDefaultButton */ {{"window", "background"}, {"button", "text-button default"}},
	/* kStyleCheck */ {{"window", "background"}, {"checkbutton", ""}, {"check", ""}},
	/* kStyleRadio */ {{"window", "background"}, {"radiobutton", ""}, {"radio", ""}},
	/* kStyleHScrollbar */ {{"window", "background"}, {"scrollbar", "horizontal bottom"}},
	/* kStyleHScrollbarTrough */ {{"window", "background"}, {"scrollbar", "horizontal bottom"}, {"contents", ""}, {"trough", ""}},
	/* kStyleHScrollbarSlider */ {{"window", "background"}, {"scrollbar", "horizontal bottom"}, {"contents", ""}, {"trough", ""}, {"slider", ""}},
	/* kStyleVScrollbar */ {{"window", "background"}, {"scrollbar", "vertical right"}},
	/* kStyleVScrollbarTrough */ {{"window", "background"}, {"scrollbar", "vertical right"}, {"contents", ""}, {"trough", ""}},
	/* kStyleVScrollbarSlider */ {{"window", "background"}, {"scrollbar", "vertical right"}, {"contents", ""}, {"trough", ""}, {"slider", ""}},
	/* kStyleHScrollbarButtonUp */ {{"window", "background"}, {"scrollbar", "horizontal bottom"}, {"contents", ""}, {"button", "up"}},
	/* kStyleHScrollbarButtonDown */ {{"window", "background"}, {"scrollbar", "horizontal bottom"}, {"contents", ""}, {"button", "down"}},
	/* kStyleVScrollbarButtonUp */ {{"window", "background"}, {"scrollbar", "vertical right"}, {"contents", ""}, {"button", "up"}},
	/* kStyleVScrollbarButtonDown */ {{"window", "background"}, {"scrollbar", "vertical right"}, {"contents", ""}, {"button", "down"}},
	/* kStyleEntry */ {{"window", "background"}, {"entry", ""}},
	/* kStyleEntryFrame */ {{"window", "background"}, {"entry", ""}},
	/* kStyleComboButton */ {{"window", "background"}, {"combobox", ""}, {"box", ""}, {"button", "combo", kPlaceAfterEntry}},
	/* kStyleComboArrow */ {{"window", "background"}, {"combobox", ""}, {"box", ""}, {"button", "combo", kPlaceAfterEntry}, {"arrow", ""}},
	/* kStyleOptionButton */ {{"window", "background"}, {"combobox", ""}, {"box", ""}, {"button", "combo", kPlaceAlone}},
	/* kStyleOptionArrow */ {{"window", "background"}, {"combobox", ""}, {"box", ""}, {"button", "combo", kPlaceAlone}, {"arrow", ""}},
	/* kStyleTooltip */ {{"tooltip", "background"}},
	/* kStyleFrame */ {{"window", "background"}, {"frame", ""}, {"border", ""}},
	/* kStyleHProgressTrough */ {{"window", "background"}, {"progressbar", "horizontal"}, {"trough", ""}},
	/* kStyleHProgressBar */ {{"window", "background"}, {"progressbar", "horizontal"}, {"trough", ""}, {"progress", "left"}},
	/* kStyleVProgressTrough */ {{"window", "background"}, {"progressbar", "vertical"}, {"trough", ""}},
	/* kStyleVProgressBar */ {{"window", "background"}, {"progressbar", "vertical"}, {"trough", ""}, {"progress", "bottom"}},
	/* kStyleNotebook */ {{"window", "background"}, {"notebook", "frame"}},
	/* kStyleNotebookPage */ {{"window", "background"}, {"notebook", "frame"}, {"stack", "", kPlaceAfterHeader}},
	/* kStyleHeaderTop */ {{"window", "background"}, {"notebook", "frame"}, {"header", "top"}},
	/* kStyleHeaderBottom */ {{"window", "background"}, {"notebook", "frame"}, {"header", "bottom"}},
	/* kStyleHeaderLeft */ {{"window", "background"}, {"notebook", "frame"}, {"header", "left"}},
	/* kStyleHeaderRight */ {{"window", "background"}, {"notebook", "frame"}, {"header", "right"}},
	/* kStyleTabTop */ {{"window", "background"}, {"notebook", "frame"}, {"header", "top"}, {"tabs", ""}, {"tab", ""}},
	/* kStyleTabBottom */ {{"window", "background"}, {"notebook", "frame"}, {"header", "bottom"}, {"tabs", ""}, {"tab", ""}},
	/* kStyleTabLeft */ {{"window", "background"}, {"notebook", "frame"}, {"header", "left"}, {"tabs", ""}, {"tab", ""}},
	/* kStyleTabRight */ {{"window", "background"}, {"notebook", "frame"}, {"header", "right"}, {"tabs", ""}, {"tab", ""}},
	/* kStyleSpinButton */ {{"window", "background"}, {"spinbutton", "vertical"}},
	/* kStyleSpinButtonUp */ {{"window", "background"}, {"spinbutton", "vertical"}, {"button", "up"}},
	/* kStyleSpinButtonDown */ {{"window", "background"}, {"spinbutton", "vertical"}, {"button", "down"}},
	/* kStyleSpinArrowUp */ {{"window", "background"}, {"spinbutton", "vertical"}, {"button", "up"}},
	/* kStyleSpinArrowDown */ {{"window", "background"}, {"spinbutton", "vertical"}, {"button", "down"}},
	/* kStyleMenuItem */ {{"window", "background popup"}, {"menu", ""}, {"menuitem", ""}},
	/* kStyleHScaleTrough */ {{"window", "background"}, {"scale", "horizontal"}, {"contents", ""}, {"trough", ""}},
	/* kStyleHScaleSlider */ {{"window", "background"}, {"scale", "horizontal"}, {"contents", ""}, {"trough", ""}, {"slider", ""}},
	/* kStyleVScaleTrough */ {{"window", "background"}, {"scale", "vertical"}, {"contents", ""}, {"trough", ""}},
	/* kStyleVScaleSlider */ {{"window", "background"}, {"scale", "vertical"}, {"contents", ""}, {"trough", ""}, {"slider", ""}},
	/* kStyleHandle */ {{"window", "background"}, {"paned", "horizontal"}, {"separator", ""}},
};

static GtkStyleContext *s_styles[kStyleCount];

static void append_node(GtkWidgetPath *x_path, const MCGtk3Node& p_node)
{
	gtk_widget_path_append_type(x_path, G_TYPE_NONE);
	gtk_widget_path_iter_set_object_name(x_path, -1, p_node.name);

	char *t_classes = strdup(p_node.classes);
	char *t_state = NULL;
	for (char *t_class = strtok_r(t_classes, " ", &t_state); t_class != NULL; t_class = strtok_r(NULL, " ", &t_state))
		gtk_widget_path_iter_add_class(x_path, -1, t_class);
	free(t_classes);
}

// (A context made so must not be given to gtk_style_context_save, which
// forgets the classes: the code below sets the state each time instead)
static GtkStyleContext *create_style(GtkStyleContext *p_parent, const MCGtk3Node& p_node)
{
	GtkWidgetPath *t_path;
	t_path = p_parent != NULL ? gtk_widget_path_copy(gtk_style_context_get_path(p_parent)) : gtk_widget_path_new();
	if (p_node.place == kPlaceUnknown)
		append_node(t_path, p_node);
	else
	{
		static const MCGtk3Node s_header = { "header", "top" }, s_entry = { "entry", "combo" };
		GtkWidgetPath *t_siblings = gtk_widget_path_new();
		if (p_node.place != kPlaceAlone)
			append_node(t_siblings, p_node.place == kPlaceAfterHeader ? s_header : s_entry);
		append_node(t_siblings, p_node);
		gtk_widget_path_append_with_siblings(t_path, t_siblings, p_node.place != kPlaceAlone ? 1 : 0);
		gtk_widget_path_unref(t_siblings);
	}

	GtkStyleContext *t_style;
	t_style = gtk_style_context_new();
	gtk_style_context_set_path(t_style, t_path);
	gtk_style_context_set_parent(t_style, p_parent);
	gtk_widget_path_unref(t_path);
	return t_style;
}

// Give a style context a rule that comes before the theme's
static void add_rule(GtkStyleContext *p_style, const char *p_css)
{
	GtkCssProvider *t_provider = gtk_css_provider_new();
	gtk_css_provider_load_from_data(t_provider, p_css, -1, NULL);
	gtk_style_context_add_provider(p_style, (GtkStyleProvider *)t_provider, GTK_STYLE_PROVIDER_PRIORITY_USER + 1);
	g_object_unref(t_provider);
}

static GtkStyleContext *get_style(MCGtk3Style p_style)
{
	if (s_styles[p_style] == NULL)
	{
		GtkStyleContext *t_style = NULL;
		for (int i = 0; i < MAX_NODES && s_nodes[p_style][i].name != NULL; i++)
		{
			GtkStyleContext *t_child = create_style(t_style, s_nodes[p_style][i]);
			// (the child has a reference of its own to its parent)
			if (t_style != NULL)
				g_object_unref(t_style);
			t_style = t_child;
		}
		// What is around a field's inside, which has a colour of its own.
		// It is not all in the theme's frame: Adwaita has the inner half of
		// the focus ring, and other themes the whole line, as a shadow of
		// the background
		if (p_style == kStyleEntryFrame)
			add_rule(t_style, "* { background-color: transparent; background-image: none; }");
		// GTK's own arrow, in the colour of the button's words
		else if (p_style == kStyleSpinArrowUp || p_style == kStyleSpinArrowDown)
			add_rule(t_style, "* { -gtk-icon-source: builtin; }");
		s_styles[p_style] = t_style;
	}
	return s_styles[p_style];
}

////////////////////////////////////////////////////////////////////////////////

// The sizes of the theme's parts with GTK 2 (see the top of this file). GTK 3
// themes either have arrows on their scrollbars, as GTK 2's own drawing does
// (its default theme, "Raleigh"), or have none, as Adwaita, in both GTKs.
struct MCGtk3Metrics
{
	gint slider_width, trough_border, stepper_size, min_slider_size;
	gint scale_slider_width, scale_min_slider_size;
	gint indicator_size, indicator_spacing;
	gint entry_border, spin_border;
	gint notebook_xborder, notebook_yborder;
	gint progress_border, frame_border;
};

static const MCGtk3Metrics s_metrics_with_steppers =
	{ 14, 1, 14, 21,  14, 31,  13, 2,  2, 2,  2, 2,  2, 2 };
static const MCGtk3Metrics s_metrics_without_steppers =
	{ 13, 0, 0, 48,  26, 26,  13, 3,  4, 4,  5, 2,  1, 1 };

static const MCGtk3Metrics *s_metrics = NULL;

static const MCGtk3Metrics& get_metrics(void)
{
	if (s_metrics == NULL)
	{
		gboolean t_backward = TRUE, t_forward = TRUE;
		GtkWidget *t_scrollbar;
		t_scrollbar = (GtkWidget *)g_object_ref_sink(gtk_scrollbar_new(GTK_ORIENTATION_VERTICAL, NULL));
		gtk_widget_style_get_ptr(t_scrollbar,
		                         "has-backward-stepper", &t_backward,
		                         "has-forward-stepper", &t_forward,
		                         NULL);
		gtk_widget_destroy(t_scrollbar);
		g_object_unref(t_scrollbar);
		s_metrics = t_backward || t_forward ? &s_metrics_with_steppers : &s_metrics_without_steppers;
	}
	return *s_metrics;
}

////////////////////////////////////////////////////////////////////////////////

static GtkStateFlags get_state_flags(const GtkWidgetState *p_state)
{
	int t_flags = GTK_STATE_FLAG_NORMAL;
	if (p_state == NULL)
		return GtkStateFlags(t_flags);
	if (p_state->disabled)
		return GTK_STATE_FLAG_INSENSITIVE;
	if (p_state->inHover)
		t_flags |= GTK_STATE_FLAG_PRELIGHT;
	if (p_state->active)
		t_flags |= GTK_STATE_FLAG_ACTIVE;
	if (p_state->focused)
		t_flags |= GTK_STATE_FLAG_FOCUSED;
	return GtkStateFlags(t_flags);
}

// A node to draw with, in a state. All of a disabled widget is disabled, but
// for the window that it is in, and a node can have its look from those around
// it: an arrow is in the colour of the button that it is on
static GtkStyleContext *get_style_in_state(MCGtk3Style p_style, int p_flags)
{
	GtkStyleContext *t_style = get_style(p_style);
	gtk_style_context_set_state(t_style, GtkStateFlags(p_flags));
	int t_around = p_style == kStyleComboArrow || p_style == kStyleOptionArrow ? p_flags : p_flags & GTK_STATE_FLAG_INSENSITIVE;
	GtkStyleContext *t_node = gtk_style_context_get_parent(t_style);
	while (t_node != NULL && gtk_style_context_get_parent(t_node) != NULL)
	{
		gtk_style_context_set_state(t_node, GtkStateFlags(t_around));
		t_around &= GTK_STATE_FLAG_INSENSITIVE;
		t_node = gtk_style_context_get_parent(t_node);
	}
	return t_style;
}

// Draw a node's background and frame, less its margin
static void paint_box(cairo_t *p_cr, MCGtk3Style p_style, int p_flags, const GdkRectangle& p_rect, bool p_with_margin = false)
{
	GtkStyleContext *t_style = get_style_in_state(p_style, p_flags);
	GdkRectangle t_rect = p_rect;
	if (p_with_margin)
	{
		GtkBorder t_margin;
		gtk_style_context_get_margin(t_style, GtkStateFlags(p_flags), &t_margin);
		t_rect.x += t_margin.left;
		t_rect.y += t_margin.top;
		t_rect.width -= t_margin.left + t_margin.right;
		t_rect.height -= t_margin.top + t_margin.bottom;
	}
	if (t_rect.width > 0 && t_rect.height > 0)
	{
		gtk_render_background(t_style, p_cr, t_rect.x, t_rect.y, t_rect.width, t_rect.height);
		gtk_render_frame(t_style, p_cr, t_rect.x, t_rect.y, t_rect.width, t_rect.height);
	}
}

static void paint_focus(cairo_t *p_cr, MCGtk3Style p_style, int p_flags, const GdkRectangle& p_rect)
{
	GtkStyleContext *t_style = get_style_in_state(p_style, p_flags);
	gtk_render_focus(t_style, p_cr, p_rect.x, p_rect.y, p_rect.width, p_rect.height);
}

// Draw an arrow in the middle of a rectangle
static void paint_arrow(cairo_t *p_cr, MCGtk3Style p_style, int p_flags, GtkArrowType p_type, const GdkRectangle& p_rect, int p_size)
{
	double t_angle;
	switch (p_type)
	{
		case GTK_ARROW_UP: t_angle = 0; break;
		case GTK_ARROW_RIGHT: t_angle = G_PI / 2; break;
		case GTK_ARROW_LEFT: t_angle = 3 * G_PI / 2; break;
		default: t_angle = G_PI; break;
	}
	if (p_size < 1)
		return;

	GtkStyleContext *t_style = get_style_in_state(p_style, p_flags);
	gtk_render_arrow(t_style, p_cr, t_angle,
	                 p_rect.x + (p_rect.width - p_size) / 2,
	                 p_rect.y + (p_rect.height - p_size) / 2, p_size);
}

// The pixel in the middle of what a node draws, on the window's background or
// on nothing
static uint32_t sample_box(MCGtk3Style p_style, GtkStateFlags p_flags, bool p_on_window)
{
	const int t_size = 32;
	GdkRectangle t_rect = { 0, 0, t_size, t_size };
	cairo_surface_t *t_surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, t_size, t_size);
	cairo_t *t_cr = cairo_create(t_surface);
	if (p_on_window)
	{
		cairo_set_source_rgba(t_cr, 1.0, 1.0, 1.0, 1.0);
		cairo_paint(t_cr);
		paint_box(t_cr, kStyleWindow, GTK_STATE_FLAG_NORMAL, t_rect);
	}
	if (!p_on_window || p_style != kStyleWindow)
		paint_box(t_cr, p_style, p_flags, t_rect);
	cairo_destroy(t_cr);
	cairo_surface_flush(t_surface);
	uint32_t t_pixel;
	memcpy(&t_pixel, cairo_image_surface_get_data(t_surface) + (t_size / 2) * cairo_image_surface_get_stride(t_surface) + (t_size / 2) * 4, 4);
	cairo_surface_destroy(t_surface);
	return t_pixel;
}

////////////////////////////////////////////////////////////////////////////////

static gint paint_button(cairo_t *p_cr, const GdkRectangle& p_rect, GtkWidgetState *p_state, MCGtk3Style p_style)
{
	int t_flags = get_state_flags(p_state);
	if (p_style == kStyleButton && p_state->isDefault)
		p_style = kStyleDefaultButton;
	GtkStyleContext *t_style = get_style(p_style);
	paint_box(p_cr, p_style, t_flags, p_rect);
	if (p_state->focused && !p_state->disabled)
	{
		GtkBorder t_border;
		gtk_style_context_get_border(t_style, GtkStateFlags(t_flags), &t_border);
		GdkRectangle t_rect = p_rect;
		t_rect.x += t_border.left;
		t_rect.y += t_border.top;
		t_rect.width -= t_border.left + t_border.right;
		t_rect.height -= t_border.top + t_border.bottom;
		if (t_rect.width > 0 && t_rect.height > 0)
			paint_focus(p_cr, p_style, t_flags, t_rect);
	}
	return MOZ_GTK_SUCCESS;
}

static gint paint_toggle(cairo_t *p_cr, const GdkRectangle& p_rect, GtkWidgetState *p_state, bool p_selected, bool p_radio)
{
	const MCGtk3Metrics& t_metrics = get_metrics();
	MCGtk3Style t_which = p_radio ? kStyleRadio : kStyleCheck;
	int t_flags = get_state_flags(p_state);
	if (p_selected)
		t_flags |= GTK_STATE_FLAG_CHECKED;

	// Where GTK 2's was drawn: at the left, in the middle of the height
	GdkRectangle t_box;
	t_box.x = p_rect.x + t_metrics.indicator_spacing;
	t_box.y = p_rect.y + (p_rect.height - t_metrics.indicator_size) / 2;
	t_box.width = t_box.height = t_metrics.indicator_size;

	// (Many themes, Arc and Materia among them, have a picture of all of it for
	// each state, and draw nothing else. So this is for one that is off, too.)
	paint_box(p_cr, t_which, t_flags, t_box);
	GtkStyleContext *t_style = get_style_in_state(t_which, t_flags);
	if (p_radio)
		gtk_render_option(t_style, p_cr, t_box.x, t_box.y, t_box.width, t_box.height);
	else
		gtk_render_check(t_style, p_cr, t_box.x, t_box.y, t_box.width, t_box.height);
	if (p_state->focused && !p_state->disabled)
	{
		GdkRectangle t_focus;
		t_focus.x = t_box.x - t_metrics.indicator_spacing;
		t_focus.y = t_box.y - t_metrics.indicator_spacing;
		t_focus.width = t_box.width + 2 * t_metrics.indicator_spacing;
		t_focus.height = t_box.height + 2 * t_metrics.indicator_spacing;
		paint_focus(p_cr, t_which, t_flags, t_focus);
	}
	return MOZ_GTK_SUCCESS;
}

static gint paint_scrollbar_button(cairo_t *p_cr, const GdkRectangle& p_rect, GtkWidgetState *p_state, GtkArrowType p_type)
{
	bool t_vertical = p_type == GTK_ARROW_UP || p_type == GTK_ARROW_DOWN;
	bool t_backward = p_type == GTK_ARROW_UP || p_type == GTK_ARROW_LEFT;
	MCGtk3Style t_which;
	if (t_vertical)
		t_which = t_backward ? kStyleVScrollbarButtonUp : kStyleVScrollbarButtonDown;
	else
		t_which = t_backward ? kStyleHScrollbarButtonUp : kStyleHScrollbarButtonDown;

	paint_box(p_cr, t_vertical ? kStyleVScrollbarTrough : kStyleHScrollbarTrough, GTK_STATE_FLAG_NORMAL, p_rect);
	int t_flags = get_state_flags(p_state);
	paint_box(p_cr, t_which, t_flags, p_rect);
	paint_arrow(p_cr, t_which, t_flags, p_type, p_rect, MIN(p_rect.width, p_rect.height) / 2 + 1);
	return MOZ_GTK_SUCCESS;
}

static gint paint_scrollbar_track(cairo_t *p_cr, const GdkRectangle& p_rect, GtkWidgetState *p_state, bool p_vertical)
{
	int t_flags = p_state->disabled ? GTK_STATE_FLAG_INSENSITIVE : GTK_STATE_FLAG_NORMAL;
	paint_box(p_cr, p_vertical ? kStyleVScrollbar : kStyleHScrollbar, t_flags, p_rect);
	paint_box(p_cr, p_vertical ? kStyleVScrollbarTrough : kStyleHScrollbarTrough, t_flags, p_rect);
	return MOZ_GTK_SUCCESS;
}

// How much of a scrollbar's thickness, on each side, is not for its thumb. A
// theme can have the thumb reach out over its track by more than there is (in
// Breeze it is as thick as the theme says, whatever the track is): then it was
// cut off on both sides
static gint get_thumb_outside(MCGtk3Style p_style, int p_flags, gint p_thickness, bool p_vertical)
{
	GtkStyleContext *t_style = get_style_in_state(p_style, p_flags);
	GtkBorder t_margin, t_border, t_padding;
	gint t_least = 0;
	gtk_style_context_get_margin(t_style, GtkStateFlags(p_flags), &t_margin);
	gtk_style_context_get_border(t_style, GtkStateFlags(p_flags), &t_border);
	gtk_style_context_get_padding(t_style, GtkStateFlags(p_flags), &t_padding);
	gtk_style_context_get_ptr(t_style, GtkStateFlags(p_flags), p_vertical ? "min-width" : "min-height", &t_least, NULL);
	gint t_margins = p_vertical ? t_margin.left + t_margin.right : t_margin.top + t_margin.bottom;
	gint t_borders = p_vertical ? t_border.left + t_border.right : t_border.top + t_border.bottom;
	gint t_paddings = p_vertical ? t_padding.left + t_padding.right : t_padding.top + t_padding.bottom;
	if (p_thickness - t_margins - t_borders <= p_thickness || t_least < 1)
		return 0;
	return (p_thickness - (t_least + t_paddings + t_borders + t_margins)) / 2;
}

static gint paint_scrollbar_thumb(cairo_t *p_cr, const GdkRectangle& p_rect, GtkWidgetState *p_state, bool p_vertical)
{
	GdkRectangle t_rect = p_rect;
	if (p_vertical)
		t_rect.y += 1, t_rect.height -= 2;
	else
		t_rect.x += 1, t_rect.width -= 2;
	MCGtk3Style t_which = p_vertical ? kStyleVScrollbarSlider : kStyleHScrollbarSlider;
	int t_flags = get_state_flags(p_state) & ~GTK_STATE_FLAG_FOCUSED;
	gint t_outside = get_thumb_outside(t_which, t_flags, p_vertical ? t_rect.width : t_rect.height, p_vertical);
	if (p_vertical)
		t_rect.x += t_outside, t_rect.width -= 2 * t_outside;
	else
		t_rect.y += t_outside, t_rect.height -= 2 * t_outside;
	// (with its margin, which some themes keep between it and the track)
	paint_box(p_cr, t_which, t_flags, t_rect, true);
	return MOZ_GTK_SUCCESS;
}

// Fill a rectangle with one of the theme's colours
static void fill_rect(cairo_t *p_cr, const GdkRectangle& p_rect, const MCGtk3Color& p_color)
{
	cairo_set_source_rgba(p_cr, p_color.red / 65535.0, p_color.green / 65535.0, p_color.blue / 65535.0, 1.0);
	cairo_rectangle(p_cr, p_rect.x, p_rect.y, p_rect.width, p_rect.height);
	cairo_fill(p_cr);
}

static gint paint_entry(cairo_t *p_cr, const GdkRectangle& p_rect, GtkWidgetState *p_state)
{
	MCGtk3Color t_color;
	moz_gtk3_get_color(MOZ_GTK3_COLOR_BASE, p_state->disabled ? GTK_STATE_INSENSITIVE : GTK_STATE_NORMAL, t_color);
	fill_rect(p_cr, p_rect, t_color);
	return MOZ_GTK_SUCCESS;
}

// What a field looks like in the theme: the lines around it, and the shape of
// what they are around
struct MCGtk3EntryShape
{
	bool known;
	// Whether anything is seen of the lines
	bool has_frame;
	// How far in the background starts on each side, and how round its corners
	// are there
	GtkBorder inset;
	gint radius;
	// Whether it goes on below the lines
	bool below_frame;
};

static MCGtk3EntryShape s_entry_shape;

enum MCGtk3StepperArrows { kStepperArrowsUnknown, kStepperArrowsNone, kStepperArrowsSeen };

static MCGtk3StepperArrows s_stepper_arrows = kStepperArrowsUnknown;

// How many pixels, from the side of a square in towards its middle, are less
// opaque than p_alpha (0 to 255), of the first p_count
static gint count_clear(const uint8_t *p_pixels, int p_stride, int p_size, int p_dx, int p_dy, int p_alpha, int p_count)
{
	int t_x = p_dx == 0 ? p_size / 2 : p_dx > 0 ? 0 : p_size - 1;
	int t_y = p_dy == 0 ? p_size / 2 : p_dy > 0 ? 0 : p_size - 1;
	gint t_clear = 0;
	while (t_clear < p_count)
	{
		uint32_t t_pixel;
		memcpy(&t_pixel, p_pixels + t_y * p_stride + t_x * 4, 4);
		if ((int)(t_pixel >> 24) >= p_alpha)
			break;
		t_clear++, t_x += p_dx, t_y += p_dy;
	}
	return t_clear;
}

static void measure_entry(bool p_frame, int p_alpha, int p_count, GtkBorder& r_clear)
{
	const int t_size = 32;
	cairo_surface_t *t_surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, t_size, t_size);
	cairo_t *t_cr = cairo_create(t_surface);
	GtkStyleContext *t_style = get_style_in_state(p_frame ? kStyleEntryFrame : kStyleEntry, GTK_STATE_FLAG_NORMAL);
	gtk_render_background(t_style, t_cr, 0, 0, t_size, t_size);
	if (p_frame)
		gtk_render_frame(t_style, t_cr, 0, 0, t_size, t_size);
	cairo_destroy(t_cr);
	cairo_surface_flush(t_surface);
	const uint8_t *t_pixels = cairo_image_surface_get_data(t_surface);
	int t_stride = cairo_image_surface_get_stride(t_surface);
	r_clear.left = count_clear(t_pixels, t_stride, t_size, 1, 0, p_alpha, p_count);
	r_clear.right = count_clear(t_pixels, t_stride, t_size, -1, 0, p_alpha, p_count);
	r_clear.top = count_clear(t_pixels, t_stride, t_size, 0, 1, p_alpha, p_count);
	r_clear.bottom = count_clear(t_pixels, t_stride, t_size, 0, -1, p_alpha, p_count);
	cairo_surface_destroy(t_surface);
}

// How thick the engine's frame of a field is (B_WIDTH in lnxgtktheme.cpp)
#define ENTRY_FRAME_WIDTH 3

static const MCGtk3EntryShape& get_entry_shape(void)
{
	MCGtk3EntryShape& t_shape = s_entry_shape;
	if (!t_shape.known)
	{
		GtkBorder t_clear, t_border;
		measure_entry(true, 0x40, ENTRY_FRAME_WIDTH, t_clear);
		t_shape.has_frame = MIN(MIN(t_clear.left, t_clear.right), MIN(t_clear.top, t_clear.bottom)) < ENTRY_FRAME_WIDTH;

		// (a theme may say that the background starts inside the lines, but
		// not whether it does)
		GtkStyleContext *t_style = get_style(kStyleEntry);
		gtk_style_context_get_border(t_style, GTK_STATE_FLAG_NORMAL, &t_border);
		measure_entry(false, 0x80, ENTRY_FRAME_WIDTH, t_shape.inset);
		if (MIN(MIN(t_shape.inset.left, t_shape.inset.right), MIN(t_shape.inset.top, t_shape.inset.bottom)) == ENTRY_FRAME_WIDTH)
			t_shape.inset = t_border;
		gint t_inset = MIN(MIN(t_shape.inset.left, t_shape.inset.right), MIN(t_shape.inset.top, t_shape.inset.bottom));
		t_shape.below_frame = t_inset == 0 && MIN(MIN(t_border.left, t_border.right), MIN(t_border.top, t_border.bottom)) > 0;

		gint t_radius = 0;
		gtk_style_context_get_ptr(t_style, GTK_STATE_FLAG_NORMAL, "border-radius", &t_radius, NULL);
		t_shape.radius = MAX(t_radius - t_inset, 0);
		t_shape.known = true;
	}
	return t_shape;
}

void moz_gtk3_get_entry_inside(GtkBorder *r_inset, gint *r_radius, gboolean *r_below_frame)
{
	const MCGtk3EntryShape& t_shape = get_entry_shape();
	*r_inset = t_shape.inset;
	*r_radius = t_shape.radius;
	*r_below_frame = t_shape.below_frame;
}

static gint paint_entry_frame(cairo_t *p_cr, const GdkRectangle& p_rect, GtkWidgetState *p_state)
{
	int t_flags = get_state_flags(p_state) & ~(GTK_STATE_FLAG_PRELIGHT | GTK_STATE_FLAG_ACTIVE);
	// (a theme with no lines around a field may have it stand out by its
	// background, so that is drawn there)
	GtkStyleContext *t_style = get_style_in_state(get_entry_shape().has_frame ? kStyleEntryFrame : kStyleEntry, t_flags);
	gtk_render_background(t_style, p_cr, p_rect.x, p_rect.y, p_rect.width, p_rect.height);
	gtk_render_frame(t_style, p_cr, p_rect.x, p_rect.y, p_rect.width, p_rect.height);
	return MOZ_GTK_SUCCESS;
}

static gint paint_dropdown(cairo_t *p_cr, const GdkRectangle& p_rect, GtkWidgetState *p_state)
{
	paint_button(p_cr, p_rect, p_state, kStyleComboButton);
	paint_arrow(p_cr, kStyleComboArrow, get_state_flags(p_state), GTK_ARROW_DOWN, p_rect,
	            MIN(16, MIN(p_rect.width, p_rect.height) * 2 / 3));
	return MOZ_GTK_SUCCESS;
}

// An option menu: a button with its arrow at the right
static gint paint_option_button(cairo_t *p_cr, const GdkRectangle& p_rect, GtkWidgetState *p_state)
{
	paint_button(p_cr, p_rect, p_state, kStyleOptionButton);
	GdkRectangle t_arrow = p_rect;
	int t_size = MIN(16, MIN(p_rect.width, p_rect.height) * 2 / 3);
	t_arrow.width = t_size;
	t_arrow.x = p_rect.x + p_rect.width - t_size - 5;
	paint_arrow(p_cr, kStyleOptionArrow, get_state_flags(p_state), GTK_ARROW_DOWN, t_arrow, t_size);
	return MOZ_GTK_SUCCESS;
}

static gint paint_frame(cairo_t *p_cr, const GdkRectangle& p_rect)
{
	paint_box(p_cr, kStyleWindow, GTK_STATE_FLAG_NORMAL, p_rect);
	paint_box(p_cr, kStyleFrame, GTK_STATE_FLAG_NORMAL, p_rect);
	return MOZ_GTK_SUCCESS;
}

static gint paint_listbox(cairo_t *p_cr, const GdkRectangle& p_rect)
{
	paint_frame(p_cr, p_rect);
	// White, whatever the theme, as with GTK 2
	const MCGtk3Color t_white = { 65535, 65535, 65535 };
	gint t_border = get_metrics().frame_border;
	GdkRectangle t_rect = { p_rect.x + t_border, p_rect.y + t_border, p_rect.width - 2 * t_border, p_rect.height - 2 * t_border };
	if (t_rect.width > 0 && t_rect.height > 0)
		fill_rect(p_cr, t_rect, t_white);
	return MOZ_GTK_SUCCESS;
}

static gint paint_tab(cairo_t *p_cr, const GdkRectangle& p_rect, gint p_flags)
{
	GdkRectangle t_rect = p_rect;
	// A tab overlaps the one before it by 2 pixels, as GTK 2's did
	if ((p_flags & MOZ_GTK_TAB_FIRST) == 0)
	{
		t_rect.x -= 2;
		t_rect.width += 2;
	}

	MCGtk3Style t_header, t_which;
	if (p_flags & MOZ_GTK_TAB_POS_BOTTOM)
		t_header = kStyleHeaderBottom, t_which = kStyleTabBottom;
	else if (p_flags & MOZ_GTK_TAB_POS_LEFT)
		t_header = kStyleHeaderLeft, t_which = kStyleTabLeft;
	else if (p_flags & MOZ_GTK_TAB_POS_RIGHT)
		t_header = kStyleHeaderRight, t_which = kStyleTabRight;
	else
		t_header = kStyleHeaderTop, t_which = kStyleTabTop;

	// GTK 3's tabs are on a strip that goes along the whole notebook, and
	// a theme may draw no edges of the tabs themselves. The engine has only
	// the tabs, so each has its piece of the strip, in the notebook's frame.
	paint_box(p_cr, t_header, GTK_STATE_FLAG_NORMAL, t_rect);
	GtkStyleContext *t_frame = get_style(kStyleNotebook);
	gtk_style_context_set_state(t_frame, GTK_STATE_FLAG_NORMAL);
	gtk_render_frame(t_frame, p_cr, t_rect.x, t_rect.y, t_rect.width, t_rect.height);
	paint_box(p_cr, t_which, (p_flags & MOZ_GTK_TAB_SELECTED) != 0 ? GTK_STATE_FLAG_CHECKED : GTK_STATE_FLAG_NORMAL, t_rect);
	return MOZ_GTK_SUCCESS;
}

static gint paint_tab_panel(cairo_t *p_cr, const GdkRectangle& p_rect, gint p_gap_start, gint p_gap_length)
{
	GtkStyleContext *t_style = get_style(kStyleNotebook);
	gtk_style_context_set_state(t_style, GTK_STATE_FLAG_NORMAL);
	paint_box(p_cr, kStyleWindow, GTK_STATE_FLAG_NORMAL, p_rect);
	gtk_render_background(t_style, p_cr, p_rect.x, p_rect.y, p_rect.width, p_rect.height);
	paint_box(p_cr, kStyleNotebookPage, GTK_STATE_FLAG_NORMAL, p_rect);

	// The frame, but for the gap that the selected tab is over
	GtkBorder t_border;
	gtk_style_context_get_border(t_style, GTK_STATE_FLAG_NORMAL, &t_border);
	cairo_save(p_cr);
	gint t_start = MAX(p_gap_start, 0);
	gint t_end = MIN(p_gap_start + p_gap_length, p_rect.width);
	if (t_end > t_start)
	{
		cairo_rectangle(p_cr, p_rect.x, p_rect.y, t_start, t_border.top);
		cairo_rectangle(p_cr, p_rect.x + t_end, p_rect.y, p_rect.width - t_end, t_border.top);
		cairo_rectangle(p_cr, p_rect.x, p_rect.y + t_border.top, p_rect.width, p_rect.height - t_border.top);
		cairo_clip(p_cr);
	}
	gtk_render_frame(t_style, p_cr, p_rect.x, p_rect.y, p_rect.width, p_rect.height);
	cairo_restore(p_cr);
	return MOZ_GTK_SUCCESS;
}

// Whether the arrow that the theme has on a scrollbar's button is seen on one of
// a pair of small arrows. A theme whose scrollbars have no such buttons may have
// a clear one (Breeze), or one that is hardly darker than the button (Greybird)
static bool has_stepper_arrows(void)
{
	if (s_stepper_arrows == kStepperArrowsUnknown)
	{
		const int t_size = 16;
		const GdkRectangle t_rect = { 0, 0, t_size, t_size };
		// The button without the arrow, and with it
		uint32_t t_pixels[2][t_size * t_size];
		for (int i = 0; i < 2; i++)
		{
			cairo_surface_t *t_surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, t_size, t_size);
			cairo_t *t_cr = cairo_create(t_surface);
			cairo_set_source_rgba(t_cr, 1.0, 1.0, 1.0, 1.0);
			cairo_paint(t_cr);
			paint_box(t_cr, kStyleWindow, GTK_STATE_FLAG_NORMAL, t_rect);
			paint_box(t_cr, kStyleSpinButton, GTK_STATE_FLAG_NORMAL, t_rect);
			paint_box(t_cr, kStyleSpinButtonUp, GTK_STATE_FLAG_NORMAL, t_rect);
			if (i == 1)
				paint_arrow(t_cr, kStyleVScrollbarButtonUp, GTK_STATE_FLAG_NORMAL, GTK_ARROW_UP, t_rect, t_size);
			cairo_destroy(t_cr);
			cairo_surface_flush(t_surface);
			for (int y = 0; y < t_size; y++)
				memcpy(t_pixels[i] + y * t_size, cairo_image_surface_get_data(t_surface) + y * cairo_image_surface_get_stride(t_surface), t_size * 4);
			cairo_surface_destroy(t_surface);
		}
		s_stepper_arrows = kStepperArrowsNone;
		for (int i = 0; i < t_size * t_size; i++)
			if (abs((int)((t_pixels[0][i] >> 8) & 0xff) - (int)((t_pixels[1][i] >> 8) & 0xff)) >= 0x30)
				s_stepper_arrows = kStepperArrowsSeen;
	}
	return s_stepper_arrows == kStepperArrowsSeen;
}

static gint paint_spin_button(cairo_t *p_cr, const GdkRectangle& p_rect, GtkWidgetState *p_state, gint p_flags)
{
	paint_box(p_cr, kStyleSpinButton, p_state->disabled ? GTK_STATE_FLAG_INSENSITIVE : GTK_STATE_FLAG_NORMAL, p_rect);
	for (int i = 0; i < 2; i++)
	{
		GtkArrowType t_type = i == 0 ? GTK_ARROW_UP : GTK_ARROW_DOWN;
		MCGtk3Style t_which = i == 0 ? kStyleSpinButtonUp : kStyleSpinButtonDown;
		int t_flags = GTK_STATE_FLAG_NORMAL;
		if (p_state->disabled || p_flags == (i == 0 ? GTK_POS_TOP : GTK_POS_BOTTOM))
			t_flags = get_state_flags(p_state);
		GdkRectangle t_rect = p_rect, t_button, t_arrow;
		spinbutton_get_rects(t_type, &t_rect, t_button, t_arrow);
		paint_box(p_cr, t_which, t_flags, t_button);
		// (a theme's arrow is an icon of its node's, whichever way it is asked
		// to point, so not the combo box's)
		int t_size = MIN(t_button.width, t_button.height);
		if (has_stepper_arrows())
			paint_arrow(p_cr, i == 0 ? kStyleVScrollbarButtonUp : kStyleVScrollbarButtonDown, t_flags, t_type, t_button, t_size);
		// (GTK's own fills all of its room)
		else
			paint_arrow(p_cr, i == 0 ? kStyleSpinArrowUp : kStyleSpinArrowDown, t_flags, t_type, t_button, t_size * 2 / 3);
	}
	return MOZ_GTK_SUCCESS;
}

// The menu item that the pointer is on. GTK 2's covered what was behind it, so
// it looked the same, and its words could be read, in a window of any colour.
// A theme's for GTK 3 can let that show (Yaru's is the text's colour at 15%),
// so such a one is drawn on the theme's own background
static gint paint_menu_item_highlight(cairo_t *p_cr, const GdkRectangle& p_rect)
{
	if ((sample_box(kStyleMenuItem, GTK_STATE_FLAG_PRELIGHT, false) >> 24) != 0xff)
		paint_box(p_cr, kStyleWindow, GTK_STATE_FLAG_NORMAL, p_rect);
	paint_box(p_cr, kStyleMenuItem, GTK_STATE_FLAG_PRELIGHT, p_rect);
	return MOZ_GTK_SUCCESS;
}

// The track of a slider: as thick as the theme has it, in the middle
static gint paint_scale_track(cairo_t *p_cr, const GdkRectangle& p_rect, bool p_vertical)
{
	MCGtk3Style t_which = p_vertical ? kStyleVScaleTrough : kStyleHScaleTrough;
	GtkStyleContext *t_style = get_style(t_which);
	gint t_thickness = 0;
	GtkBorder t_border;
	gtk_style_context_get_ptr(t_style, GTK_STATE_FLAG_NORMAL, p_vertical ? "min-width" : "min-height", &t_thickness, NULL);
	gtk_style_context_get_border(t_style, GTK_STATE_FLAG_NORMAL, &t_border);
	t_thickness += p_vertical ? t_border.left + t_border.right : t_border.top + t_border.bottom;
	if (t_thickness < 4)
		t_thickness = 4;

	GdkRectangle t_rect = p_rect;
	if (p_vertical && t_thickness < t_rect.width)
	{
		t_rect.x += (t_rect.width - t_thickness) / 2;
		t_rect.width = t_thickness;
	}
	else if (!p_vertical && t_thickness < t_rect.height)
	{
		t_rect.y += (t_rect.height - t_thickness) / 2;
		t_rect.height = t_thickness;
	}
	paint_box(p_cr, t_which, GTK_STATE_FLAG_NORMAL, t_rect);
	return MOZ_GTK_SUCCESS;
}

// The knob of a slider: as large as the theme has it, where there is room, in
// the middle. (GTK 2's was a scrollbar's thumb. GTK 3's themes leave that of a
// disabled scrollbar out, as there is nothing to scroll.)
static gint paint_scale_thumb(cairo_t *p_cr, const GdkRectangle& p_rect, GtkWidgetState *p_state, bool p_vertical)
{
	MCGtk3Style t_which = p_vertical ? kStyleVScaleSlider : kStyleHScaleSlider;
	int t_flags = get_state_flags(p_state) & ~GTK_STATE_FLAG_FOCUSED;
	GtkStyleContext *t_style = get_style_in_state(t_which, t_flags);
	gint t_width = 0, t_height = 0;
	GtkBorder t_border, t_padding;
	gtk_style_context_get_ptr(t_style, GtkStateFlags(t_flags), "min-width", &t_width, "min-height", &t_height, NULL);
	gtk_style_context_get_border(t_style, GtkStateFlags(t_flags), &t_border);
	gtk_style_context_get_padding(t_style, GtkStateFlags(t_flags), &t_padding);
	t_width += t_border.left + t_border.right + t_padding.left + t_padding.right;
	t_height += t_border.top + t_border.bottom + t_padding.top + t_padding.bottom;
	if (t_width < 8 || t_height < 8)
		t_width = t_height = 20;
	if (t_width > p_rect.width || t_height > p_rect.height)
	{
		double t_scale = MIN((double)p_rect.width / t_width, (double)p_rect.height / t_height);
		t_width = (gint)(t_width * t_scale);
		t_height = (gint)(t_height * t_scale);
	}

	GdkRectangle t_rect;
	t_rect.x = p_rect.x + (p_rect.width - t_width) / 2;
	t_rect.y = p_rect.y + (p_rect.height - t_height) / 2;
	t_rect.width = t_width;
	t_rect.height = t_height;
	paint_box(p_cr, t_which, t_flags, t_rect);
	return MOZ_GTK_SUCCESS;
}

static gint paint_progress_chunk(cairo_t *p_cr, const GdkRectangle& p_rect, bool p_vertical)
{
	paint_box(p_cr, p_vertical ? kStyleVProgressBar : kStyleHProgressBar, GTK_STATE_FLAG_NORMAL, p_rect);
	return MOZ_GTK_SUCCESS;
}

static gint paint_gripper(cairo_t *p_cr, const GdkRectangle& p_rect, GtkWidgetState *p_state)
{
	GtkStyleContext *t_style = get_style_in_state(kStyleHandle, get_state_flags(p_state));
	gtk_render_background(t_style, p_cr, p_rect.x, p_rect.y, p_rect.width, p_rect.height);
	gtk_render_handle(t_style, p_cr, p_rect.x, p_rect.y, p_rect.width, p_rect.height);
	return MOZ_GTK_SUCCESS;
}

gint moz_gtk_widget_paint(GtkThemeWidgetType p_widget, cairo_t *p_cr,
                          GdkRectangle *p_rect, GdkRectangle *p_cliprect,
                          GtkWidgetState *p_state, gint p_flags)
{
	cairo_save(p_cr);
	cairo_rectangle(p_cr, p_cliprect->x, p_cliprect->y, p_cliprect->width, p_cliprect->height);
	cairo_clip(p_cr);

	const GdkRectangle& t_rect = *p_rect;
	gint t_result = MOZ_GTK_SUCCESS;
	switch (p_widget)
	{
	case MOZ_GTK_BUTTON:
		t_result = paint_button(p_cr, t_rect, p_state, kStyleButton);
		break;
	case MOZ_GTK_CHECKBUTTON:
	case MOZ_GTK_RADIOBUTTON:
		t_result = paint_toggle(p_cr, t_rect, p_state, p_flags != 0, p_widget == MOZ_GTK_RADIOBUTTON);
		break;
	case MOZ_GTK_SCROLLBAR_BUTTON:
		t_result = paint_scrollbar_button(p_cr, t_rect, p_state, (GtkArrowType)p_flags);
		break;
	case MOZ_GTK_SCROLLBAR_TRACK_HORIZONTAL:
	case MOZ_GTK_SCROLLBAR_TRACK_VERTICAL:
		t_result = paint_scrollbar_track(p_cr, t_rect, p_state, p_widget == MOZ_GTK_SCROLLBAR_TRACK_VERTICAL);
		break;
	case MOZ_GTK_SCROLLBAR_THUMB_HORIZONTAL:
	case MOZ_GTK_SCROLLBAR_THUMB_VERTICAL:
		t_result = paint_scrollbar_thumb(p_cr, t_rect, p_state, p_widget == MOZ_GTK_SCROLLBAR_THUMB_VERTICAL);
		break;
	case MOZ_GTK_GRIPPER:
		t_result = paint_gripper(p_cr, t_rect, p_state);
		break;
	case MOZ_GTK_ENTRY:
		t_result = paint_entry(p_cr, t_rect, p_state);
		break;
	case MOZ_GTK_ENTRY_FRAME:
		t_result = paint_entry_frame(p_cr, t_rect, p_state);
		break;
	case MOZ_GTK_DROPDOWN_ARROW:
		t_result = paint_dropdown(p_cr, t_rect, p_state);
		break;
	case MOZ_GTK_TOOLTIP:
		paint_box(p_cr, kStyleTooltip, GTK_STATE_FLAG_NORMAL, t_rect);
		break;
	case MOZ_GTK_FRAME:
		t_result = paint_frame(p_cr, t_rect);
		break;
	case MOZ_GTK_PROGRESSBAR:
		// (which way it goes is not said: it is as long as it is)
		paint_box(p_cr, t_rect.height > t_rect.width ? kStyleVProgressTrough : kStyleHProgressTrough, GTK_STATE_FLAG_NORMAL, t_rect);
		break;
	case MOZ_GTK_PROGRESS_CHUNK:
		t_result = paint_progress_chunk(p_cr, t_rect, p_flags == GTK_PROGRESS_BOTTOM_TO_TOP || p_flags == GTK_PROGRESS_TOP_TO_BOTTOM);
		break;
	case MOZ_GTK_TAB:
		t_result = paint_tab(p_cr, t_rect, p_flags);
		break;
	case MOZ_GTK_TABPANELS:
		t_result = paint_tab_panel(p_cr, t_rect, p_state->curpos, p_state->maxpos);
		break;
	case MOZ_GTK_OPTIONBUTTON:
		t_result = paint_option_button(p_cr, t_rect, p_state);
		break;
	case MOZ_GTK_LISTBOX:
		t_result = paint_listbox(p_cr, t_rect);
		break;
	case MOZ_GTK_SPINBUTTON:
		t_result = paint_spin_button(p_cr, t_rect, p_state, p_flags);
		break;
	case MOZ_GTK_MENUITEMHIGHLIGHT:
		t_result = paint_menu_item_highlight(p_cr, t_rect);
		break;
	case MOZ_GTK_SCALE_TRACK_VERTICAL:
	case MOZ_GTK_SCALE_TRACK_HORIZONTAL:
		t_result = paint_scale_track(p_cr, t_rect, p_widget == MOZ_GTK_SCALE_TRACK_VERTICAL);
		break;
	case MOZ_GTK_SCALE_THUMB_VERTICAL:
	case MOZ_GTK_SCALE_THUMB_HORIZONTAL:
		t_result = paint_scale_thumb(p_cr, t_rect, p_state, p_widget == MOZ_GTK_SCALE_THUMB_VERTICAL);
		break;
	case MOZ_GTK_TOOLBAR:
	case MOZ_GTK_LABEL:
		paint_box(p_cr, kStyleWindow, GTK_STATE_FLAG_NORMAL, t_rect);
		break;
	default:
		t_result = MOZ_GTK_UNKNOWN_WIDGET;
		break;
	}

	cairo_restore(p_cr);
	return t_result;
}

////////////////////////////////////////////////////////////////////////////////

// GTK 2 had a colour of each kind for each state in a widget's style, and the
// engine gives them to scripts and draws with them. GTK 3's themes keep names
// for the same colours. A theme without them gives the colours it draws with.

static bool lookup_color(const char *p_name, GdkRGBA& r_color)
{
	return gtk_style_context_lookup_color(get_style(kStyleWindow), p_name, &r_color);
}

// The colour in the middle of what a node draws on the window's background
static void sample_background(MCGtk3Style p_style, GtkStateFlags p_flags, GdkRGBA& r_color)
{
	uint32_t t_pixel = sample_box(p_style, p_flags, true);
	r_color.red = ((t_pixel >> 16) & 0xff) / 255.0;
	r_color.green = ((t_pixel >> 8) & 0xff) / 255.0;
	r_color.blue = (t_pixel & 0xff) / 255.0;
	r_color.alpha = 1.0;
}

static void text_color(MCGtk3Style p_style, GtkStateFlags p_flags, GdkRGBA& r_color)
{
	GtkStyleContext *t_style = get_style(p_style);
	gtk_style_context_set_state(t_style, p_flags);
	gtk_style_context_get_color(t_style, p_flags, &r_color);
}

static void get_bg(GtkStateType p_state, GdkRGBA& r_color)
{
	if (p_state == GTK_STATE_SELECTED)
	{
		if (!lookup_color("theme_selected_bg_color", r_color))
			sample_background(kStyleMenuItem, GTK_STATE_FLAG_PRELIGHT, r_color);
	}
	else if (p_state != GTK_STATE_INSENSITIVE || !lookup_color("insensitive_bg_color", r_color))
	{
		if (!lookup_color("theme_bg_color", r_color))
			sample_background(kStyleWindow, GTK_STATE_FLAG_NORMAL, r_color);
	}
}

static void get_base(GtkStateType p_state, GdkRGBA& r_color)
{
	// (an active base is the selection without the focus: selected, too)
	if (p_state == GTK_STATE_SELECTED || p_state == GTK_STATE_ACTIVE)
		get_bg(GTK_STATE_SELECTED, r_color);
	else if (p_state != GTK_STATE_INSENSITIVE || !lookup_color("insensitive_base_color", r_color))
	{
		if (!lookup_color("theme_base_color", r_color))
			sample_background(kStyleEntry, p_state == GTK_STATE_INSENSITIVE ? GTK_STATE_FLAG_INSENSITIVE : GTK_STATE_FLAG_NORMAL, r_color);
	}
	// Breeze lays a third of its text's colour over the window's in a disabled
	// field, and writes on that in another colour. The engine's disabled text is
	// a grey that can't be read there, so such a field is as the window is
	else if (r_color.alpha < 1.0)
		get_bg(GTK_STATE_NORMAL, r_color);
}

static void get_text(GtkStateType p_state, GdkRGBA& r_color)
{
	if (p_state == GTK_STATE_SELECTED || p_state == GTK_STATE_ACTIVE)
	{
		if (!lookup_color("theme_selected_fg_color", r_color))
			text_color(kStyleMenuItem, GTK_STATE_FLAG_PRELIGHT, r_color);
	}
	else if (p_state == GTK_STATE_INSENSITIVE)
	{
		if (!lookup_color("insensitive_fg_color", r_color))
			text_color(kStyleEntry, GTK_STATE_FLAG_INSENSITIVE, r_color);
	}
	else if (!lookup_color("theme_text_color", r_color))
		text_color(kStyleEntry, GTK_STATE_FLAG_NORMAL, r_color);
}

// The item that the pointer is on has the theme's own colours for it, which
// need not be the ones of selected text (Yaru's are not): its words are read
// on what paint_menu_item_highlight draws
static bool is_menu_highlight(GtkStateType p_state)
{
	return p_state == GTK_STATE_SELECTED || p_state == GTK_STATE_PRELIGHT;
}

static void get_menu_bg(GtkStateType p_state, GdkRGBA& r_color)
{
	if (is_menu_highlight(p_state))
		sample_background(kStyleMenuItem, GTK_STATE_FLAG_PRELIGHT, r_color);
	else
		get_bg(p_state, r_color);
}

static void get_menu_text(GtkStateType p_state, GdkRGBA& r_color)
{
	if (is_menu_highlight(p_state) || p_state == GTK_STATE_ACTIVE)
		text_color(kStyleMenuItem, GTK_STATE_FLAG_PRELIGHT, r_color);
	else if (p_state == GTK_STATE_INSENSITIVE)
		get_text(p_state, r_color);
	else if (!lookup_color("theme_fg_color", r_color))
		text_color(kStyleMenuItem, GTK_STATE_FLAG_NORMAL, r_color);
}

// GTK 2's gtk_style_shade: the light and dark edges are the background with
// its lightness and saturation multiplied
static double hls_value(double p_m1, double p_m2, double p_hue)
{
	while (p_hue > 360)
		p_hue -= 360;
	while (p_hue < 0)
		p_hue += 360;
	if (p_hue < 60)
		return p_m1 + (p_m2 - p_m1) * p_hue / 60;
	if (p_hue < 180)
		return p_m2;
	if (p_hue < 240)
		return p_m1 + (p_m2 - p_m1) * (240 - p_hue) / 60;
	return p_m1;
}

static void shade(GdkRGBA& x_color, double p_factor)
{
	double t_max = MAX(x_color.red, MAX(x_color.green, x_color.blue));
	double t_min = MIN(x_color.red, MIN(x_color.green, x_color.blue));
	double t_lightness = (t_max + t_min) / 2, t_saturation = 0, t_hue = 0;
	double t_delta = t_max - t_min;
	if (t_delta > 0)
	{
		t_saturation = t_lightness <= 0.5 ? t_delta / (t_max + t_min) : t_delta / (2 - t_max - t_min);
		if (x_color.red == t_max)
			t_hue = (x_color.green - x_color.blue) / t_delta;
		else if (x_color.green == t_max)
			t_hue = 2 + (x_color.blue - x_color.red) / t_delta;
		else
			t_hue = 4 + (x_color.red - x_color.green) / t_delta;
		t_hue *= 60;
	}
	t_lightness = CLAMP(t_lightness * p_factor, 0.0, 1.0);
	t_saturation = CLAMP(t_saturation * p_factor, 0.0, 1.0);

	double t_m2 = t_lightness <= 0.5 ? t_lightness * (1 + t_saturation) : t_lightness + t_saturation - t_lightness * t_saturation;
	double t_m1 = 2 * t_lightness - t_m2;
	if (t_saturation == 0)
		x_color.red = x_color.green = x_color.blue = t_lightness;
	else
	{
		x_color.red = hls_value(t_m1, t_m2, t_hue + 120);
		x_color.green = hls_value(t_m1, t_m2, t_hue);
		x_color.blue = hls_value(t_m1, t_m2, t_hue - 120);
	}
}

static uint2 to_component(double p_value)
{
	return (uint2)(CLAMP(p_value, 0.0, 1.0) * 65535 + 0.5);
}

// GTK 2 had no colours with alpha: this is what one looks like on another
static void lay_on(GdkRGBA& x_color, const GdkRGBA& p_under)
{
	if (x_color.alpha >= 1.0)
		return;
	x_color.red = x_color.red * x_color.alpha + p_under.red * (1 - x_color.alpha);
	x_color.green = x_color.green * x_color.alpha + p_under.green * (1 - x_color.alpha);
	x_color.blue = x_color.blue * x_color.alpha + p_under.blue * (1 - x_color.alpha);
	x_color.alpha = 1.0;
}

// The background of a window, which the others are on
static GdkRGBA get_window_color(void)
{
	const GdkRGBA t_white = { 1, 1, 1, 1 };
	GdkRGBA t_color;
	get_bg(GTK_STATE_NORMAL, t_color);
	lay_on(t_color, t_white);
	return t_color;
}

static void work_out_color(MCGtk3ColorKind p_kind, GtkStateType p_state, MCGtk3Color& r_color)
{
	GdkRGBA t_color = { 0, 0, 0, 1 };
	switch (p_kind)
	{
	case MOZ_GTK3_COLOR_BG:
	case MOZ_GTK3_COLOR_LIGHT:
	case MOZ_GTK3_COLOR_DARK:
		get_bg(p_state, t_color);
		lay_on(t_color, get_window_color());
		if (p_kind == MOZ_GTK3_COLOR_LIGHT)
			shade(t_color, 1.3);
		else if (p_kind == MOZ_GTK3_COLOR_DARK)
			shade(t_color, 0.7);
		break;
	case MOZ_GTK3_COLOR_MENU_BG:
		get_menu_bg(p_state, t_color);
		lay_on(t_color, get_window_color());
		break;
	case MOZ_GTK3_COLOR_BASE:
		get_base(p_state, t_color);
		lay_on(t_color, get_window_color());
		break;
	case MOZ_GTK3_COLOR_TEXT:
	case MOZ_GTK3_COLOR_MENU_TEXT:
		if (p_kind == MOZ_GTK3_COLOR_MENU_TEXT)
			get_menu_text(p_state, t_color);
		else
			get_text(p_state, t_color);
		if (p_kind == MOZ_GTK3_COLOR_MENU_TEXT && is_menu_highlight(p_state))
		{
			// (this one has no alpha: it is taken from what is drawn)
			GdkRGBA t_under;
			get_menu_bg(p_state, t_under);
			lay_on(t_color, t_under);
		}
		else
			lay_on(t_color, get_window_color());
		break;
	}
	r_color.red = to_component(t_color.red);
	r_color.green = to_component(t_color.green);
	r_color.blue = to_component(t_color.blue);
}

// The colours and the font that the theme has given. The engine asks for them
// for each control that it draws and for each piece of text that it measures.
// With GTK 2 they lay ready in a widget's style; GTK 3 works them out each time,
// which took longer than all of the drawing. Only the desktop's settings change
// them (its theme, whether that is dark, its font), and the engine's program is
// told of each change of those: then they are asked for anew.
struct MCGtk3Looks
{
	bool has_color[MOZ_GTK3_COLOR_COUNT][GTK_STATE_INSENSITIVE + 1];
	MCGtk3Color colors[MOZ_GTK3_COLOR_COUNT][GTK_STATE_INSENSITIVE + 1];
	PangoFontDescription *font;
};

static MCGtk3Looks s_looks;

static void forget_looks(void)
{
	if (s_looks.font != NULL)
		pango_font_description_free(s_looks.font);
	memset(&s_looks, 0, sizeof(s_looks));
}

static void settings_changed(GObject *, GParamSpec *, gpointer)
{
	forget_looks();
}

// Whether they can be kept: when there will be word of a change
static bool can_keep_looks(void)
{
	static bool s_watching = false;
	if (!s_watching)
	{
		GtkSettings *t_settings = gtk_settings_get_default();
		if (t_settings != NULL)
			s_watching = g_signal_connect_data(t_settings, "notify", G_CALLBACK(settings_changed), NULL, NULL, (GConnectFlags)0) != 0;
	}
	return s_watching;
}

void moz_gtk3_get_color(MCGtk3ColorKind p_kind, GtkStateType p_state, MCGtk3Color& r_color)
{
	if (p_state > GTK_STATE_INSENSITIVE || !can_keep_looks())
	{
		work_out_color(p_kind, p_state, r_color);
		return;
	}
	if (!s_looks.has_color[p_kind][p_state])
	{
		work_out_color(p_kind, p_state, s_looks.colors[p_kind][p_state]);
		s_looks.has_color[p_kind][p_state] = true;
	}
	r_color = s_looks.colors[p_kind][p_state];
}

static PangoFontDescription *work_out_font(void)
{
	PangoFontDescription *t_font = NULL;
	gtk_style_context_get_ptr(get_style(kStyleWindow), GTK_STATE_FLAG_NORMAL, "font", &t_font, NULL);
	return t_font;
}

PangoFontDescription *moz_gtk3_copy_font(void)
{
	if (!can_keep_looks())
		return work_out_font();
	if (s_looks.font == NULL)
		s_looks.font = work_out_font();
	return pango_font_description_copy(s_looks.font);
}

void moz_gtk_get_widget_color(GtkStateType p_state, uint2 &red, uint2 &green, uint2 &blue)
{
	MCGtk3Color t_color;
	moz_gtk3_get_color(MOZ_GTK3_COLOR_BG, p_state, t_color);
	red = t_color.red;
	green = t_color.green;
	blue = t_color.blue;
}

////////////////////////////////////////////////////////////////////////////////

gint moz_gtk_checkbox_get_metrics(gint *r_size, gint *r_spacing)
{
	if (r_size)
		*r_size = get_metrics().indicator_size;
	if (r_spacing)
		*r_spacing = get_metrics().indicator_spacing;
	return MOZ_GTK_SUCCESS;
}

gint moz_gtk_radiobutton_get_metrics(gint *r_size, gint *r_spacing)
{
	return moz_gtk_checkbox_get_metrics(r_size, r_spacing);
}

gint moz_gtk_get_widget_border(GtkThemeWidgetType p_widget, gint *r_xthickness, gint *r_ythickness)
{
	const MCGtk3Metrics& t_metrics = get_metrics();
	gint t_x, t_y;
	switch (p_widget)
	{
	case MOZ_GTK_BUTTON:
	case MOZ_GTK_TOOLBAR:
	case MOZ_GTK_DROPDOWN_ARROW:
		t_x = t_y = 2;
		break;
	case MOZ_GTK_ENTRY:
		t_x = t_y = t_metrics.entry_border;
		break;
	case MOZ_GTK_TABPANELS:
		t_x = t_metrics.notebook_xborder;
		t_y = t_metrics.notebook_yborder;
		break;
	case MOZ_GTK_PROGRESSBAR:
		t_x = t_y = t_metrics.progress_border;
		break;
	case MOZ_GTK_FRAME:
		t_x = t_y = t_metrics.frame_border;
		break;
	case MOZ_GTK_CHECKBUTTON_CONTAINER:
	case MOZ_GTK_RADIOBUTTON_CONTAINER:
		t_x = t_y = 1;
		break;
	case MOZ_GTK_CHECKBUTTON:
	case MOZ_GTK_RADIOBUTTON:
	case MOZ_GTK_MENUITEMHIGHLIGHT:
	case MOZ_GTK_SCROLLBAR_BUTTON:
	case MOZ_GTK_SCROLLBAR_TRACK_HORIZONTAL:
	case MOZ_GTK_SCROLLBAR_TRACK_VERTICAL:
	case MOZ_GTK_SCROLLBAR_THUMB_HORIZONTAL:
	case MOZ_GTK_SCROLLBAR_THUMB_VERTICAL:
	case MOZ_GTK_GRIPPER:
	case MOZ_GTK_TOOLTIP:
	case MOZ_GTK_LABEL:
	case MOZ_GTK_PROGRESS_CHUNK:
	case MOZ_GTK_TAB:
		t_x = t_y = 0;
		break;
	default:
		return MOZ_GTK_UNKNOWN_WIDGET;
	}
	if (r_xthickness)
		*r_xthickness = t_x;
	if (r_ythickness)
		*r_ythickness = t_y;
	return MOZ_GTK_SUCCESS;
}

gint moz_gtk_get_dropdown_arrow_size(gint *r_width, gint *r_height)
{
	// The button's border and the arrow's 11 pixels, as GTK 2 worked it out
	if (r_width)
		*r_width = 2 * (1 + 2) + 11;
	if (r_height)
		*r_height = 2 * (1 + 2) + 11;
	return MOZ_GTK_SUCCESS;
}

gint moz_gtk_get_scrollbar_metrics(gint *r_slider_width, gint *r_trough_border,
                                   gint *r_stepper_size, gint *r_stepper_spacing,
                                   gint *r_min_slider_size, gint *, gint *)
{
	const MCGtk3Metrics& t_metrics = get_metrics();
	if (r_slider_width)
		*r_slider_width = t_metrics.slider_width;
	if (r_trough_border)
		*r_trough_border = t_metrics.trough_border;
	if (r_stepper_size)
		*r_stepper_size = t_metrics.stepper_size;
	if (r_stepper_spacing)
		*r_stepper_spacing = 0;
	if (r_min_slider_size)
		*r_min_slider_size = t_metrics.min_slider_size;
	return MOZ_GTK_SUCCESS;
}

gint moz_gtk_get_slider_metrics(gint *r_slider_width, gint *r_trough_border,
                                gint *r_stepper_size, gint *r_stepper_spacing,
                                gint *r_min_slider_size, gint *, gint *)
{
	const MCGtk3Metrics& t_metrics = get_metrics();
	moz_gtk_get_scrollbar_metrics(r_slider_width, r_trough_border, r_stepper_size, r_stepper_spacing, r_min_slider_size, NULL, NULL);
	if (r_slider_width)
		*r_slider_width = t_metrics.scale_slider_width;
	if (r_min_slider_size)
		*r_min_slider_size = t_metrics.scale_min_slider_size;
	return MOZ_GTK_SUCCESS;
}

// Where the arrows of a pair of small ones are: lnxgtkthemedrawing.cpp's sums
void spinbutton_get_rects(GtkArrowType p_type, GdkRectangle *p_rect,
                          GdkRectangle &r_button, GdkRectangle &r_arrow)
{
	r_button.x = p_rect->x;
	r_button.width = p_rect->width;
	if (p_type == GTK_ARROW_UP)
	{
		r_button.y = p_rect->y;
		r_button.height = p_rect->height / 2;
	}
	else
	{
		r_button.y = p_rect->y + p_rect->height / 2;
		r_button.height = (p_rect->height + 1) / 2;
	}
	r_arrow = r_button;
}

gint moz_gtk_shutdown(void)
{
	for (int i = 0; i < kStyleCount; i++)
		if (s_styles[i] != NULL)
		{
			g_object_unref(s_styles[i]);
			s_styles[i] = NULL;
		}
	s_metrics = NULL;
	s_entry_shape.known = false;
	s_stepper_arrows = kStepperArrowsUnknown;
	forget_looks();
	return MOZ_GTK_SUCCESS;
}
