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

#ifndef __MC_DIAGNOSTICS__
#define __MC_DIAGNOSTICS__

////////////////////////////////////////////////////////////////////////////////

// What the engine itself has to say to whoever started it, where there are no
// windows to show it in, or none yet: why it cannot start, which script does
// not compile, which line of one failed (uncaughterror.h). It goes to the
// terminal (stderr), as the terminal writes its letters.
//
// A script learns nothing of it. What a script is told is an error, the result
// or a message.
//
// p_format is that of MCStringFormat: printf's, and %@ for a value.

// "<p_format>"
void MCDiagnosticsWriteLine(const char *p_format, ...);

// "<path of the engine>: <p_format>"
void MCDiagnosticsWriteEngineLine(const char *p_format, ...);

////////////////////////////////////////////////////////////////////////////////

#endif
