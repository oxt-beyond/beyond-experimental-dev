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
   Seth Morrow (2026); its Git history and CHANGELOG.md say what changed. */

#include "revpdfprinter.h"

#include <pango/pango.h>
#include <pango/pangoxft.h>
#include <cairo-ft.h>
#include <stdio.h>

static void destroy_pango_fc_font_ref(void *p_data)
{
	PangoFcFont *t_font;
	t_font = (PangoFcFont *)p_data;

	pango_fc_font_unlock_face(t_font);
	g_object_unref(t_font);
}

bool MCPDFPrintingDevice::create_cairo_font_from_custom_printer_font(const MCCustomPrinterFont &p_cp_font, cairo_font_face_t* &r_cairo_font)
{
	// Our font handle is a PangoFcFont which we retain a reference to so it can
	// be freed when cairo is finished with the FT_Face.
	PangoFcFont *t_pango_font;
	t_pango_font = (PangoFcFont *)p_cp_font . handle;
	g_object_ref(t_pango_font);

	// Now lock the FT face that Cairo really wants
	FT_Face t_face;
	t_face = pango_fc_font_lock_face(t_pango_font);

	// We can now create the cairo_font
	cairo_font_face_t *t_font;
	t_font = cairo_ft_font_face_create_for_ft_face(t_face, 0);

	m_status = cairo_font_face_status(t_font);

	// Finally, have the cairo_font keep the PangoFcFont, which will be cleaned up by our destroy
	// func. All the sizes of a font have one FT_Face, and an FT_Face one cairo_font, so a
	// cairo_font can have several PangoFcFonts, and keeps each (its address is its key).
	// OXT-Beyond: it kept only the first. Once Pango had freed another, the next font could be
	// at its address, where DrawText took it for the one it knew: text in the wrong font, with
	// other characters than its own.
	const cairo_user_data_key_t *t_key;
	t_key = (const cairo_user_data_key_t *)t_pango_font;

	bool t_kept = false;
	if (m_status == CAIRO_STATUS_SUCCESS && cairo_font_face_get_user_data(t_font, t_key) == nil)
	{
		m_status = cairo_font_face_set_user_data(t_font, t_key, t_pango_font, destroy_pango_fc_font_ref);
		t_kept = m_status == CAIRO_STATUS_SUCCESS;
	}

	if (!t_kept)
		destroy_pango_fc_font_ref(t_pango_font);

	// Check that everything succeeded.
	if (m_status != CAIRO_STATUS_SUCCESS)
	{
		cairo_font_face_destroy(t_font);
		return false;
	}

	r_cairo_font = t_font;
	return true;
}

void MCPDFPrinterDeleteFile(const char *p_utf8_path)
{
	remove(p_utf8_path);
}
