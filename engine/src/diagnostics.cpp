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

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "globals.h"
#include "diagnostics.h"

#include <stdarg.h>
#include <stdio.h>

////////////////////////////////////////////////////////////////////////////////

static void write_line(MCStringRef p_line)
{
	// (A locale can lack a letter: ISO-8859-1 has nothing for Japanese. Then UTF-8
	// is better than nothing at all)
	MCAutoStringRefAsSysString t_line;
	MCAutoStringRefAsUTF8String t_utf8_line;
	if (t_line.Lock(p_line))
		fprintf(stderr, "%s\n", *t_line);
	else if (t_utf8_line.Lock(p_line))
		fprintf(stderr, "%s\n", *t_utf8_line);
}

void MCDiagnosticsWriteLine(const char *p_format, ...)
{
	MCAutoStringRef t_line;
	va_list t_args;
	va_start(t_args, p_format);
	if (MCStringFormatV(&t_line, p_format, t_args))
		write_line(*t_line);
	va_end(t_args);
}

void MCDiagnosticsWriteEngineLine(const char *p_format, ...)
{
	MCAutoStringRef t_text, t_line;
	va_list t_args;
	va_start(t_args, p_format);
	if (MCStringFormatV(&t_text, p_format, t_args) &&
	    MCStringFormat(&t_line, "%@: %@", MCcmd, *t_text))
		write_line(*t_line);
	va_end(t_args);
}

////////////////////////////////////////////////////////////////////////////////
