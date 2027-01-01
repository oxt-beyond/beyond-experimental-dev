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

// A player that plays nothing (player-legacy.cpp has the rest of it): the one of
// the server, and of Android, where a movie plays in a native control of its own
// (mblandroidplayer.cpp)

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "util.h"
#include "player.h"

////////////////////////////////////////////////////////////////////////////////

bool OXTPlayer::getversion(OXTStringRef& r_string)
{
	r_string = OXTValueRetain(kOXTEmptyString);
	return true;
}

// No movie is ever loaded, so none of what follows a loaded one is asked for
bool OXTPlayer::system_prepare(void)
{
	return false;
}

bool OXTPlayer::system_isthere(void)
{
	return false;
}

bool OXTPlayer::system_loadsonopen(void)
{
	return getflag(F_ALWAYS_BUFFER) && !isbuffering();
}

bool OXTPlayer::system_playpause(Boolean on)
{
	return false;
}

void OXTPlayer::system_playstep(int p_direction)
{
}

bool OXTPlayer::system_playstop(void)
{
	return true;
}

void OXTPlayer::system_close(void)
{
}

OXTRectangle OXTPlayer::system_getpreferredrect(void)
{
	return OXTU_make_rect(0, 0, 0, 0);
}

uint2 OXTPlayer::system_getloudness(void)
{
	return loudness;
}

void OXTPlayer::system_setloudness(void)
{
}

OXTPlayerDuration OXTPlayer::getduration()
{
	return 0;
}

OXTPlayerDuration OXTPlayer::gettimescale()
{
	return 0;
}

OXTPlayerDuration OXTPlayer::getmoviecurtime()
{
	return 0;
}

OXTPlayerDuration OXTPlayer::getmovieloadedtime(void)
{
	return 0;
}

void OXTPlayer::setcurtime(OXTPlayerDuration newtime, bool notify)
{
	lasttime = newtime;
}

void OXTPlayer::setselection(bool notify)
{
}

void OXTPlayer::setlooping(Boolean loop)
{
}

void OXTPlayer::setplayrate()
{
	setstate(rate == 0, CS_PAUSED);
}

void OXTPlayer::setcallbacks(OXTStringRef p_callbacks)
{
	OXTValueAssign(userCallbackStr, p_callbacks);
}

Boolean OXTPlayer::ispaused()
{
	return True;
}

void OXTPlayer::showcontroller(Boolean show)
{
}

void OXTPlayer::washidden(void)
{
	playstop();
}

// The rect of such a player does not change
void OXTPlayer::applyrect(const OXTRectangle &nrect)
{
}

bool OXTPlayer::system_timer(OXTNameRef mptr, OXTParameter *params)
{
	return false;
}

void OXTPlayer::system_draw(OXTDC *dc)
{
}

bool OXTPlayer::system_holdsmouse(void)
{
	return false;
}

void OXTPlayer::system_mousemove(int2 x, int2 y)
{
}

bool OXTPlayer::system_mousedown(void)
{
	return false;
}

bool OXTPlayer::system_mouseup(void)
{
	return false;
}

////////////////////////////////////////////////////////////////////////////////
