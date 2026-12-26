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

#include <cairo-win32.h>

#include <windows.h>

bool MCPDFPrintingDevice::create_cairo_font_from_custom_printer_font(const MCCustomPrinterFont &p_cp_font, cairo_font_face_t* &r_cairo_font)
{
	bool t_success = true;

	cairo_font_face_t *t_font;
	t_font = cairo_win32_font_face_create_for_hfont((HFONT)(p_cp_font.handle));
	t_success = (m_status = cairo_font_face_status(t_font)) == CAIRO_STATUS_SUCCESS;
	if (t_success)
		r_cairo_font = t_font;
	return t_success;
}

// Windows takes no UTF-8 paths. (cairo converts the one that it is given itself.)
void MCPDFPrinterDeleteFile(const char *p_utf8_path)
{
	int t_length;
	t_length = MultiByteToWideChar(CP_UTF8, 0, p_utf8_path, -1, NULL, 0);
	if (t_length == 0)
		return;

	WCHAR *t_path;
	if (!MCMemoryNewArray(t_length, t_path))
		return;

	if (MultiByteToWideChar(CP_UTF8, 0, p_utf8_path, -1, t_path, t_length) != 0)
		DeleteFileW(t_path);

	MCMemoryDeleteArray(t_path);
}
