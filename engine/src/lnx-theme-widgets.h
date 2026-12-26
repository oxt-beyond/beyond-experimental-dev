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

#ifndef __LNX_THEME_WIDGETS_H__
#define __LNX_THEME_WIDGETS_H__

#include "lnxgtkthemedrawing.h"
#include "mctheme.h"

////////////////////////////////////////////////////////////////////////////////

// What GTK draws for a control, or for a part of one. (lnxgtkthemedrawing.h says what the
// flags of each type are)
struct MCThemeGtkWidget
{
	GtkThemeWidgetType type;
	GtkWidgetState state;
	gint flags;
};

MCThemeGtkWidget MCThemeGtkGetWidget(const MCWidgetInfo& p_info);

inline bool operator == (const MCThemeGtkWidget& p_left, const MCThemeGtkWidget& p_right)
{
	return p_left . type == p_right . type &&
		p_left . flags == p_right . flags &&
		p_left . state . active == p_right . state . active &&
		p_left . state . focused == p_right . state . focused &&
		p_left . state . inHover == p_right . state . inHover &&
		p_left . state . disabled == p_right . state . disabled &&
		p_left . state . isDefault == p_right . state . isDefault &&
		p_left . state . canDefault == p_right . state . canDefault &&
		p_left . state . curpos == p_right . state . curpos &&
		p_left . state . maxpos == p_right . state . maxpos;
}

////////////////////////////////////////////////////////////////////////////////

#endif
