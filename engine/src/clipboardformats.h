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

#ifndef MC_CLIPBOARD_FORMATS_H
#define MC_CLIPBOARD_FORMATS_H

#include "foundation.h"

struct MCImageBitmap;

// The forms in which files, web pages and pictures go from one program to
// another, which every platform has its own of. They are made and read here,
// with nothing of that platform, so that all of them are tested on each.
//
// What other programs give may be cut short or wrong: nothing is read beyond its
// end. These functions fail only for want of memory, unless they say more.

////////////////////////////////////////////////////////////////////////////////

// Files. A script has a path on each line; a line that is empty is no file.

// The URIs of files, each ended by a CRLF: Linux' "text/uri-list" (RFC 2483)
bool MCClipboardFilesToURIList(MCStringRef p_files, MCDataRef& r_data);
bool MCClipboardFilesFromURIList(MCDataRef p_data, MCStringRef& r_files);

// The same files as the file managers of Linux want them, to be copied:
// "x-special/gnome-copied-files"
bool MCClipboardURIListToCopiedFiles(MCDataRef p_data, MCDataRef& r_data);

// The URL of one file: the Mac's "public.file-url". What is no URL of a file is
// taken for its path.
bool MCClipboardFileToURL(MCStringRef p_file, MCDataRef& r_data);
bool MCClipboardFileFromURL(MCDataRef p_data, MCStringRef& r_file);

// Windows' CF_HDROP. Its paths have backslashes, and so has what is read from it.
bool MCClipboardFilesToDropFiles(MCStringRef p_files, MCDataRef& r_data);
bool MCClipboardFilesFromDropFiles(MCDataRef p_data, MCStringRef& r_files);

////////////////////////////////////////////////////////////////////////////////

// Web pages

// Windows' "HTML Format", which says where in it the page is, and where the part
// of it that was copied
bool MCClipboardHTMLToWindows(MCDataRef p_html, MCDataRef& r_data);
bool MCClipboardHTMLFromWindows(MCDataRef p_data, MCDataRef& r_html);

// HTML is UTF-8. Some programs give it as UTF-16, which this converts.
bool MCClipboardHTMLToUTF8(MCDataRef p_html, MCDataRef& r_html);

////////////////////////////////////////////////////////////////////////////////

// Pictures

// Windows' CF_DIB and CF_DIBV5 are what a BMP file has behind its file header.
// False for what is no BMP, or no bitmap.
bool MCClipboardBitmapFromBMP(MCDataRef p_bmp, MCDataRef& r_data);
bool MCClipboardBitmapToBMP(MCDataRef p_data, MCDataRef& r_bmp);

// A CF_DIBV5 of a picture's pixels
bool MCClipboardBitmapFromImage(const MCImageBitmap *p_image, MCDataRef& r_data);

////////////////////////////////////////////////////////////////////////////////

#endif
