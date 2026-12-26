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

/* A libgtk-x11-2.0.so.0 with what gtk2_external.c calls, to link that with where
 * GTK 2 is not installed. An engine that uses GTK 2 has the real one already, and
 * the external gets that. gtk_progress_get_type is the function by which GTK 3
 * knows GTK 2: it has none itself. */

unsigned long gtk_progress_get_type(void)
{
	return 0;
}

void *gtk_label_new(const char *p_text)
{
	return (void *)p_text;
}

const char *gtk_label_get_text(void *p_label)
{
	return p_label;
}
