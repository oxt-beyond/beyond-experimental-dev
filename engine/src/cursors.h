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

#ifndef __OXT_CURSORS__
#define __OXT_CURSORS__

// The cursors that the engine has, and which of them the pointer shows over its stacks
// (cursors.cpp). A stack asks here for the cursor to show (OXTStack::setcursor), and the
// screen makes the cursors (createcursor of OXTUIDC), and its window shows them (OXTStackWindow::SetCursor).
//
// All of it is on the thread that scripts run on. The cursors go before the screen does.

////////////////////////////////////////////////////////////////////////////////

void OXTCursorsInitialize(void);
void OXTCursorsFinalize(void);

////////////////////////////////////////////////////////////////////////////////

// What a cursor can be that is made from an image (OXTImage::createcursor). Each screen
// says it as it makes the standard cursors (resetcursors).
struct OXTCursorSupport
{
	// The longest side, in pixels
	int32_t largest = 32;
	bool alpha = false;
	bool color = false;
	// Of a cursor without color: whether it is black and white, or has any two colors
	bool black_and_white = true;
};

const OXTCursorSupport& OXTCursorsGetSupport(void);
void OXTCursorsSetSupport(const OXTCursorSupport& p_support);

////////////////////////////////////////////////////////////////////////////////

// The standard cursors: the arrow, the watch, those of the tools and so on (PI_NONE and
// what follows it, up to PI_NCURSORS). One that is replaced is freed.
OXTCursorRef OXTCursorsGetStandard(uindex_t p_index);
void OXTCursorsSetStandard(uindex_t p_index, OXTCursorRef p_cursor);
bool OXTCursorsIsStandard(OXTCursorRef p_cursor);

////////////////////////////////////////////////////////////////////////////////

// The cursor that is shown where a stack would show p_cursor: the watch when the engine
// is busy, else the cursor that a script has set, else p_cursor
OXTCursorRef OXTCursorsChoose(OXTCursorRef p_cursor);

// The cursor property, with the number that the script gave. It lasts until no script
// runs any more, or as long as the cursor is locked. The number is 0 when there is none
// (and for the cursor of that number).
void OXTCursorsSetForScript(OXTCursorRef p_cursor, uint32_t p_id);
bool OXTCursorsGetForScript(uint32_t& r_id);

// The defaultCursor property: what the browse tool shows. With the number 0 that is the
// hand
void OXTCursorsSetDefault(OXTCursorRef p_cursor, uint32_t p_id);
OXTCursorRef OXTCursorsGetDefault(void);
uint32_t OXTCursorsGetDefaultId(void);

// The lockCursor property. A cursor that is locked stays as it is: the engine shows no
// watch, and what a script has set stays when no script runs any more
void OXTCursorsSetLocked(bool p_locked);
bool OXTCursorsAreLocked(void);

// Whether the watch is shown (OXTU_watchcursor)
void OXTCursorsSetWatch(bool p_watch);
bool OXTCursorsIsWatch(void);

// No script runs any more: the watch goes, and what a script has set unless that is
// locked. Says whether there was one of them
bool OXTCursorsEndScript(void);

////////////////////////////////////////////////////////////////////////////////

// p_cursor, or every standard cursor, is about to be freed, so no script's cursor and no
// default cursor is that one any more
void OXTCursorsForget(OXTCursorRef p_cursor);
void OXTCursorsForgetStandard(void);

////////////////////////////////////////////////////////////////////////////////

#endif
