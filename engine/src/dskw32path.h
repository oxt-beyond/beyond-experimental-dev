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

#ifndef __DSKW32PATH_H__
#define __DSKW32PATH_H__

////////////////////////////////////////////////////////////////////////////////

// The paths of Windows. A script has a path with /, the engine's system
// functions take one with \, which is here called a native path.

// A native path as a script has it, and the other way round. A native path as
// long as Windows takes, or longer, gets the long form (\\?\).
bool OXTWindowsPathToNative(OXTStringRef p_path, OXTStringRef& r_native);
bool OXTWindowsPathFromNative(OXTStringRef p_native, OXTStringRef& r_path);

// The whole path of a native path: one that is relative is in the current
// folder, and one that starts with a single \ is on its drive. (. and .. stay.)
bool OXTWindowsPathResolve(OXTStringRef p_path, OXTStringRef& r_resolved_path);

// The long form, for a path of at least p_limit characters, and the path of
// a long form
bool OXTWindowsPathToLongForm(OXTStringRef p_path, OXTStringRef& r_long_form, uindex_t p_limit = MAX_PATH - 1);
bool OXTWindowsPathFromLongForm(OXTStringRef p_long_form, OXTStringRef& r_path);

// The path to open for "COM1:". Any other path is as it was.
bool OXTWindowsPathToDevice(OXTStringRef p_path, OXTStringRef& r_device_path);

// Whether the path is of a port or a device of DOS, such as "COM1:" or "NUL:"
bool OXTWindowsPathIsSerialPort(OXTStringRef p_path);

////////////////////////////////////////////////////////////////////////////////

// The current folder, as a native path
bool OXTS_getcurdir_native(OXTStringRef& r_path);

// Whether there is a file, or a folder, with the native path
bool OXTS_native_path_exists(OXTStringRef p_path, bool p_is_file);
bool OXTS_path_exists(OXTStringRef p_path, bool p_is_file);

////////////////////////////////////////////////////////////////////////////////

#endif
