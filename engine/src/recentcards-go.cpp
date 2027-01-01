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
   Seth Morrow (2026) and Emily-Elizabeth Howard (2026); its Git history and
   CHANGELOG.md say what changed. */

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "parsedef.h"
#include "objdefs.h"

#include "card.h"
#include "cardlst.h"
#include "currentstacks.h"
#include "globals.h"
#include "stack.h"

#ifdef _MOBILE
#include "redraw.h"

#include "mbldc.h"
#endif

////////////////////////////////////////////////////////////////////////////////

// Going to a card that was visited (cardlst.h): cardlst.cpp knows which one that is.

static void gotocurrent(void)
{
	OXTStack *sptr = OXTRecentCardsGetCurrent()->getstack();
#ifdef _MOBILE
	OXTEffectsToAnotherStack t_effects;
	if (!OXTRedrawIsScreenLocked())
		t_effects.begin(sptr);
#endif
	if (sptr != OXTDefaultStackGet() && OXTDefaultStackGet()->hcstack())
		OXTDefaultStackGet()->close();
	sptr->setcard(OXTRecentCardsGetCurrent(), False, False);
	sptr->openrect(sptr->getrect(), WM_LAST, NULL, WP_DEFAULT, OP_NONE);
#ifdef _MOBILE
	t_effects.finish(false);
#endif
	// (A handler of its messages may have deleted it)
	if (!sptr->isdeleted())
		OXTDefaultStackSet(sptr);
}

void OXTRecentCardsGo(int2 p_offset)
{
	if (OXTRecentCardsMove(p_offset))
		gotocurrent();
}

void OXTRecentCardsGoToEnd(bool p_start)
{
	if (OXTRecentCardsMoveToEnd(p_start))
		gotocurrent();
}

////////////////////////////////////////////////////////////////////////////////
