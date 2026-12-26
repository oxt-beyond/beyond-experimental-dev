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

/* An old external that makes a label with GTK 2, and the same for an extension
 * (tests/lcs/ext/gtk2-external.livecodescript). GTK's functions are declared here,
 * as the machine that builds this has no GTK 2, or not its headers:
 * gtk2_stand_in.c. */

#include <string.h>
#include <revolution/external.h>

extern void *gtk_label_new(const char *p_text);
extern const char *gtk_label_get_text(void *p_label);

/* (who calls this frees the text) */
__attribute__((visibility("default"))) char *oxt_gtk2_label(const char *p_text)
{
	return strdup(gtk_label_get_text(gtk_label_new(p_text)));
}

static void label(char *p_arguments[], int p_count, char **r_result, Bool *r_pass, Bool *r_error)
{
	*r_result = oxt_gtk2_label(p_count > 0 ? p_arguments[0] : "");
	*r_pass = False;
	*r_error = False;
}

EXTERNAL_BEGIN_DECLARATIONS("gtk2external")
	EXTERNAL_DECLARE_FUNCTION("oxtGtk2Label", label)
EXTERNAL_END_DECLARATIONS
