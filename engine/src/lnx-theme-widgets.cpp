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

#include "lnx-theme-widgets.h"

#include <gtk/gtk.h>

////////////////////////////////////////////////////////////////////////////////

// (GTK keeps the focus and a default button apart from the rest, so each has its own place)
static GtkWidgetState MCThemeGtkGetState(const MCWidgetInfo& p_info)
{
	GtkWidgetState t_state;
	t_state . active = (p_info . state & WTHEME_STATE_PRESSED) != 0;
	t_state . focused = (p_info . state & WTHEME_STATE_HASFOCUS) != 0;
	t_state . inHover = (p_info . state & WTHEME_STATE_HOVER) != 0;
	t_state . disabled = (p_info . state & WTHEME_STATE_DISABLED) != 0;
	t_state . isDefault = (p_info . state & WTHEME_STATE_HASDEFAULT) != 0;
	t_state . canDefault = p_info . type == WTHEME_TYPE_PUSHBUTTON && t_state . isDefault;
	t_state . curpos = 0;
	t_state . maxpos = 0;
	return t_state;
}

// A tab's flags are where it stands, and whether it is the chosen one
static gint MCThemeGtkGetTabFlags(const MCWidgetInfo& p_info)
{
	gint t_flags;
	if ((p_info . attributes & WTHEME_ATT_TABPOSBOTTOM) != 0)
		t_flags = MOZ_GTK_TAB_POS_BOTTOM;
	else if ((p_info . attributes & WTHEME_ATT_TABPOSLEFT) != 0)
		t_flags = MOZ_GTK_TAB_POS_LEFT;
	else if ((p_info . attributes & WTHEME_ATT_TABPOSRIGHT) != 0)
		t_flags = MOZ_GTK_TAB_POS_RIGHT;
	else
		t_flags = MOZ_GTK_TAB_POS_TOP;

	if ((p_info . attributes & WTHEME_ATT_TABFIRSTSELECTED) != 0)
		t_flags |= MOZ_GTK_TAB_FIRST;
	if ((p_info . attributes & WTHEME_ATT_TABLEFTEDGE) != 0)
		t_flags |= MOZ_GTK_TAB_BEFORE_SELECTED;
	if ((p_info . state & WTHEME_STATE_HILITED) != 0)
		t_flags |= MOZ_GTK_TAB_SELECTED;
	return t_flags;
}

MCThemeGtkWidget MCThemeGtkGetWidget(const MCWidgetInfo& p_info)
{
	MCThemeGtkWidget t_widget;
	t_widget . type = MOZ_GTK_LABEL;
	t_widget . state = MCThemeGtkGetState(p_info);
	t_widget . flags = 0;

	switch (p_info . type)
	{
	case WTHEME_TYPE_PUSHBUTTON:
		t_widget . type = MOZ_GTK_BUTTON;
		break;
	case WTHEME_TYPE_OPTIONBUTTON:
		t_widget . type = MOZ_GTK_OPTIONBUTTON;
		break;
	case WTHEME_TYPE_CHECKBOX:
		t_widget . type = MOZ_GTK_CHECKBUTTON;
		t_widget . flags = (p_info . state & WTHEME_STATE_HILITED) != 0;
		break;
	case WTHEME_TYPE_RADIOBUTTON:
		t_widget . type = MOZ_GTK_RADIOBUTTON;
		t_widget . flags = (p_info . state & WTHEME_STATE_HILITED) != 0;
		break;
	case WTHEME_TYPE_COMBOBUTTON:
		t_widget . type = MOZ_GTK_DROPDOWN_ARROW;
		break;
	// (What is inside of it is asked for, and it is drawn as a field)
	case WTHEME_TYPE_COMBOTEXT:
		t_widget . type = MOZ_GTK_ENTRY;
		break;
	case WTHEME_TYPE_TEXTFIELD_FRAME:
		t_widget . type = MOZ_GTK_ENTRY_FRAME;
		break;
	case WTHEME_TYPE_MENUITEMHIGHLIGHT:
		t_widget . type = MOZ_GTK_MENUITEMHIGHLIGHT;
		break;

	case WTHEME_TYPE_TABPANE:
		// The gap in its edge, below the chosen tab
		t_widget . type = MOZ_GTK_TABPANELS;
		if (p_info . datatype == WTHEME_DATA_TABPANE)
		{
			const MCWidgetTabPaneInfo& t_pane = *(const MCWidgetTabPaneInfo *)p_info . data;
			t_widget . state . curpos = t_pane . gap_start - 1;
			t_widget . state . maxpos = t_pane . gap_length + 2;
		}
		break;
	case WTHEME_TYPE_TAB:
		// (The chosen one does not look pressed)
		t_widget . type = MOZ_GTK_TAB;
		t_widget . flags = MCThemeGtkGetTabFlags(p_info);
		if ((p_info . state & WTHEME_STATE_HILITED) != 0)
			t_widget . state . active = 0;
		break;

	case WTHEME_TYPE_SCROLLBAR_TRACK_VERTICAL:
		t_widget . type = MOZ_GTK_SCROLLBAR_TRACK_VERTICAL;
		break;
	case WTHEME_TYPE_SCROLLBAR_TRACK_HORIZONTAL:
		t_widget . type = MOZ_GTK_SCROLLBAR_TRACK_HORIZONTAL;
		break;
	case WTHEME_TYPE_SCROLLBAR_THUMB_VERTICAL:
		t_widget . type = MOZ_GTK_SCROLLBAR_THUMB_VERTICAL;
		break;
	case WTHEME_TYPE_SCROLLBAR_THUMB_HORIZONTAL:
		t_widget . type = MOZ_GTK_SCROLLBAR_THUMB_HORIZONTAL;
		break;
	case WTHEME_TYPE_SCROLLBAR_BUTTON_UP:
		t_widget . type = MOZ_GTK_SCROLLBAR_BUTTON;
		t_widget . flags = GTK_ARROW_UP;
		break;
	case WTHEME_TYPE_SCROLLBAR_BUTTON_DOWN:
		t_widget . type = MOZ_GTK_SCROLLBAR_BUTTON;
		t_widget . flags = GTK_ARROW_DOWN;
		break;
	case WTHEME_TYPE_SCROLLBAR_BUTTON_LEFT:
		t_widget . type = MOZ_GTK_SCROLLBAR_BUTTON;
		t_widget . flags = GTK_ARROW_LEFT;
		break;
	case WTHEME_TYPE_SCROLLBAR_BUTTON_RIGHT:
		t_widget . type = MOZ_GTK_SCROLLBAR_BUTTON;
		t_widget . flags = GTK_ARROW_RIGHT;
		break;

	case WTHEME_TYPE_SMALLSCROLLBAR:
		// The arrow that the mouse is on, or holds
		t_widget . type = MOZ_GTK_SPINBUTTON;
		if (p_info . part == WTHEME_PART_ARROW_DEC)
			t_widget . flags = GTK_POS_TOP;
		else if (p_info . part == WTHEME_PART_ARROW_INC)
			t_widget . flags = GTK_POS_BOTTOM;
		break;

	case WTHEME_TYPE_SLIDER_TRACK_VERTICAL:
		t_widget . type = MOZ_GTK_SCALE_TRACK_VERTICAL;
		break;
	case WTHEME_TYPE_SLIDER_TRACK_HORIZONTAL:
		t_widget . type = MOZ_GTK_SCALE_TRACK_HORIZONTAL;
		break;
	case WTHEME_TYPE_SLIDER_THUMB_VERTICAL:
		t_widget . type = MOZ_GTK_SCALE_THUMB_VERTICAL;
		break;
	case WTHEME_TYPE_SLIDER_THUMB_HORIZONTAL:
		t_widget . type = MOZ_GTK_SCALE_THUMB_HORIZONTAL;
		break;

	case WTHEME_TYPE_PROGRESSBAR_HORIZONTAL:
	case WTHEME_TYPE_PROGRESSBAR_VERTICAL:
		t_widget . type = MOZ_GTK_PROGRESSBAR;
		break;
	case WTHEME_TYPE_PROGRESSBAR_CHUNK:
		t_widget . type = MOZ_GTK_PROGRESS_CHUNK;
		t_widget . flags = GTK_PROGRESS_LEFT_TO_RIGHT;
		break;
	case WTHEME_TYPE_PROGRESSBAR_CHUNK_VERTICAL:
		t_widget . type = MOZ_GTK_PROGRESS_CHUNK;
		t_widget . flags = GTK_PROGRESS_BOTTOM_TO_TOP;
		break;

	default:
		break;
	}
	return t_widget;
}
