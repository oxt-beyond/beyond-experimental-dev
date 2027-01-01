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

#ifndef __OXT_OBJECT_HOST__
#define __OXT_OBJECT_HOST__

class OXTNativeLayer;

// What the base of all objects asks of the rest of the engine, for which knowing the classes of the
// objects is not enough. The engine's own is in object-host.cpp, and a test can have another.
class OXTObjectHost
{
public:
	// The object that a text names as a script does: "button 1 of card 2" (the behavior of an
	// object is set to such a text). False if it is not the name of an object, or if there is
	// none like that. r_object is as it was then, or an object that was found on the way
	virtual bool FindObject(OXTExecContext& ctxt, OXTStringRef p_text, OXTObject*& r_object) = 0;

	// The stack with that name, which a stack asks for: its own substacks come first. One that is
	// not open is loaded from its file, if there is one with such a name
	virtual OXTStack *FindStack(OXTStack *p_from, OXTNameRef p_name) = 0;

	// The same for an image, in any of the stacks that are open
	virtual OXTObject *FindImage(OXTStack *p_from, OXTNameRef p_name) = 0;

	// A new object of the kind that has this mark in a stack file (OT_BUTTON). Nil if there is
	// no such kind
	virtual OXTObject *CreateObject(uint1 p_type) = 0;

	// What an image shows now, as a pattern to fill others with
	virtual bool CreatePattern(OXTImage *p_image, OXTPatternRef& r_pattern) = 0;

	// Where the system plays, on the Mac and Windows, a player does what it was told to in a turn
	// of the system's loop of events. This waits for the next event, for so many seconds at most.
	// With 0 it only takes the turn: players that were told to show where they are now
	// (OXTPlayer::SyncPlayers) have done so after it
	virtual void WaitForPlayers(double p_seconds) = 0;

	// The layer that keeps a view of the system's own (a browser, a field to type in) where the
	// object is. Nil if there cannot be one
	virtual OXTNativeLayer *CreateNativeLayer(OXTObject *p_object, void *p_view) = 0;

	// The stack shows its menu bar, or no longer does: which it is depends on the tool, too
	virtual void UpdateMenubar(OXTStack *p_stack) = 0;

	// A card of the stack gets another id. What its fields and buttons show on that card is kept
	// with the id, and goes along
	virtual void CardGetsId(OXTStack *p_stack, uint4 p_from, uint4 p_to) = 0;

protected:
	// (nobody deletes one)
	~OXTObjectHost(void) = default;
};

void OXTObjectSetHost(OXTObjectHost *p_host);
OXTObjectHost *OXTObjectGetHost(void);

// The engine puts its own there. X_clear_globals calls this
void OXTEngineConnectObjects(void);

#endif
