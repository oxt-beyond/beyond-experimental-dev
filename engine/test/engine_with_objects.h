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

#ifndef ENGINE_WITH_OBJECTS_H
#define ENGINE_WITH_OBJECTS_H

// (After gtest.h and prefix.h, as every file of the engine's)

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "card.h"
#include "cardlst.h"
#include "dispatch.h"
#include "globals.h"
#include "oxterror.h"
#include "osspec.h"
#include "stack.h"
#include "system.h"
#include "templateobjects.h"
#include "uidc.h"
#include "undolst.h"

// For tests that make stacks, cards and controls: the parts of a running engine that an
// object asks for when it is made and when it goes. There is no screen, and no script runs.
class EngineWithObjects : public ::testing::Test
{
protected:
	void SetUp() override
	{
		ASSERT_TRUE(OXTInitialize());
		// (Those of messages, which another test has taken away again)
		X_initialize_names();
		if (OXTsystem == nil)
			OXTS_preinit();
		X_clear_globals();
		OXTUndoInitialize();
		OXTeerror = new OXTError;
		OXTperror = new OXTError;
		OXTScreenReplace(new OXTUIDC);
		OXTDeletedObjectsSetup();
		OXTDispatcherOpen();
		OXTTemplatesOpen();
	}

	void TearDown() override
	{
		// (a message starts the engine's timer, whose signal ends a program that
		// does not wait for it)
		OXTS_alarm(0.0);
		OXTTemplatesClose();
		delete OXTdispatcher;
		OXTDispatcherInitialize();
		OXTDeletedObjectsTeardown();
		OXTRecentCardsFinalize();
		delete OXTscreen;
		OXTScreenReplace(nil);
		delete OXTperror;
		OXTperror = nil;
		delete OXTeerror;
		OXTeerror = nil;
		OXTUndoFinalize();
		OXTU_finalize_names();
		OXTFinalize();
	}

	static OXTStack *make_stack(void)
	{
		return new OXTStack;
	}

	// With a name of one letter
	static OXTCard *make_card(OXTStack *p_stack, const char *p_name)
	{
		OXTCard *t_card = new OXTCard;
		t_card -> setparent(p_stack);
		OXTNewAutoNameRef t_name;
		OXTMust(OXTNameCreateWithNativeChars((const char_t *)p_name, 1, &t_name));
		t_card -> setname(*t_name);
		return t_card;
	}

	// As the delete command does
	static void remove(OXTObject *p_object)
	{
		p_object -> removereferences();
		p_object -> scheduledelete(false);
	}
};

#endif
