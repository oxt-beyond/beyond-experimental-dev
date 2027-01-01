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
   Seth Morrow (2026), Emily-Elizabeth Howard (2026) and Tom Perry (2026);
   its Git history and CHANGELOG.md say what changed. */

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "card.h"
#include "card-host.h"
#include "cardlst.h"
#include "globals.h"
#include "group.h"
#include "lockmessages.h"
#include "oxtcontrol.h"
#include "objptr.h"
#include "stack.h"
#include "templateobjects.h"

////////////////////////////////////////////////////////////////////////////////

// What is in a stack: its cards, a new one, one that goes, and their order

void OXTStack::renumber(OXTCard *card, uint4 newnumber)
{
	// OXT-Beyond: while a group is edited the cards are the saved ones. The card came among
	// what is there for the editing, and was gone when that ended.
	if (iscardofediting(card))
		return;
	OXTCard*& t_cards = editing != NULL ? savecards : cards;
	card->remove(t_cards);
	if (t_cards == NULL || newnumber-- <= 1)
		card->insertto(t_cards);
	else
	{
		OXTCard *cptr = t_cards;
		while (--newnumber)
		{
			cptr = cptr->next();
			if (cptr->next() == t_cards)
				break;
		}
		cptr->append(card);
	}
	dirtywindowname();
}

void OXTStack::appendcard(OXTCard *cptr)
{
	cptr->setparent(this);
	if (cards == NULL)
		curcard = cards = cptr;
	else
	{
		curcard->append(cptr);
		OXTCardGetHost()->GoTo(this, cptr);
	}
	// What is in the groups of a card gets its id when the card opens, which it does not in a
	// stack that is not open
	if (!cptr->isdeleted())
		cptr->ensureids();
	cptr->message(OXTM_new_card);
}

void OXTStack::lookatcard(OXTCard *p_card)
{
	if (m_own_card == nil)
		m_own_card = curcard;
	curcard = p_card;
	if (curcard == m_own_card)
		m_own_card = nil;
}

void OXTStack::stoplooking(void)
{
	curcard = getowncard();
	m_own_card = nil;
}

void OXTStack::removecard(OXTCard *cptr)
{
	// OXT-Beyond: (the card that the stack is at, while it looks at another one)
	if (m_own_card == cptr)
		stoplooking();

	// A handler of closeCard or deleteCard may have started to edit a group. While it is
	// edited the cards are the saved ones
	OXTObjectKeeper t_keeper(this);
	stopeditof(cptr);
	if (cptr->isdeleted())
		return;
	if (state & CS_IGNORE_CLOSE)
	{
		// The stack is closing, and of its cards only the current one is open
		if (curcard == cptr)
			curcard = cptr->next();
		cptr->close();
		cptr->remove(editing != NULL ? savecards : cards);
		if (cards == NULL)
		{
			cards = curcard = OXTTemplatesGetCard()->clone(False, False);
			cards->setparent(this);
		}
	}
	else
	{
		if (curcard == cptr)
			OXTCardGetHost()->GoTo(this, cptr->next());
		// If there is no other, an empty one takes its place. When a handler
		// deletes that one, too, the next comes without a message.
		for (int i = 0; i < 2; i++)
		{
			// (One of preOpenCard may have gone back to it, or edit a group)
			stopeditof(cptr);
			if (curcard != cptr)
				break;
			OXTCard *newcard = OXTTemplatesGetCard()->clone(False, False);
			newcard->setparent(this);
			newcard->appendto(cards);
			if (i == 0)
				OXTCardGetHost()->GoTo(this, newcard);
			else
			{
				OXTMessagesLocked t_locked;
				OXTCardGetHost()->GoTo(this, newcard);
			}
		}
		// (A handler may have deleted this one before)
		if (cptr->isdeleted())
			return;
		cptr->remove(editing != NULL ? savecards : cards);
		dirtywindowname();
	}
	OXTRecentCardsForgetCard(cptr);
}

void OXTStack::updatecardsize()
{
	OXTRectangle t_cardrect;
	t_cardrect = getcardrect();
	
	// MW-2011-08-19: [[ Layers ]] Notify of change in size of canvas.
	//   This call also calls OXTCard::resize to update the rect.
	curcard -> layer_setviewport(0, 0, t_cardrect.width, t_cardrect.height);
}

////////////////////////////////////////////////////////////////////////////////

// Its controls: a new one, one that goes, and which groups have one or are on its cards

void OXTStack::appendcontrol(OXTControl *optr)
{
	optr->appendto(controls);
}

// While a group is edited, the stack shows its controls, and the cards and what is on
// them wait in the saved lists

void OXTStack::removecontrol(OXTControl *optr)
{
	if (optr->gettype() == CT_GROUP)
	{
		// (A group that was ungrouped is not one of its controls any more; another
		// card that it was on may still name it)
		OXTGroup *t_group = static_cast<OXTGroup *>(optr);
		if (t_group->takefromungrouped())
			return;
		OXTGroup *t_owner = t_group->isshared() ? getgroupwith(t_group) : nullptr;
		if (t_owner != nullptr)
		{
			t_owner->removecontrol(t_group, True);
			return;
		}
	}

	if (editing != NULL && optr == savecontrols)
		optr->remove(savecontrols);
	else
		optr->remove(controls);
}

// (A background that is on no card is with the stack alone)
void OXTStack::relayercontrol_remove(OXTControl *p_control)
{
	removecontrol(p_control);
}

// (It goes to the card that is open)
void OXTStack::takecontrol(OXTControl *p_control)
{
	OXTCard *t_card = p_control->getcard();
	p_control->getstack()->appendcontrol(p_control);
	t_card->newcontrol(p_control, True);
}

bool OXTStack::dropcontrol(OXTControl *p_control)
{
	p_control->removereferences();
	removecontrol(p_control);
	return true;
}

static OXTGroup *findgroupwith(OXTControl *p_control, OXTControl *p_list)
{
	if (p_list == NULL)
		return nullptr;
	OXTControl *t_control = p_list;
	do
	{
		if (t_control->gettype() == CT_GROUP)
		{
			OXTGroup *t_group = static_cast<OXTGroup *>(t_control);
			OXTControl *t_in = t_group->getfirstcontrol();
			if (t_in != NULL)
				do
				{
					if (t_in == p_control)
						return t_group;
					t_in = t_in->next();
				}
				while (t_in != t_group->getfirstcontrol());
			t_group = findgroupwith(p_control, t_group->getfirstcontrol());
			if (t_group != nullptr)
				return t_group;
		}
		t_control = t_control->next();
	}
	while (t_control != p_list);
	return nullptr;
}

OXTGroup *OXTStack::getgroupwith(OXTControl *p_control)
{
	OXTGroup *t_group = findgroupwith(p_control, controls);
	if (t_group == nullptr && editing != NULL)
		t_group = findgroupwith(p_control, savecontrols);
	return t_group;
}

bool OXTStack::isingroup(OXTObject *p_object, OXTObject *p_group)
{
	OXTObject *t_object = p_object;
	bool t_was_edited = false;
	while (t_object != nullptr)
	{
		// (While a group is edited, what is in it is on a card of its own)
		if (!t_was_edited && iscardofediting(t_object))
		{
			t_was_edited = true;
			t_object = editing;
		}
		if (t_object->gettype() < CT_GROUP)
			return false;
		if (t_object == p_group)
			return true;
		OXTGroup *t_owner = nullptr;
		if (t_object->gettype() == CT_GROUP && static_cast<OXTGroup *>(t_object)->isshared())
			t_owner = getgroupwith(static_cast<OXTGroup *>(t_object));
		t_object = t_owner != nullptr ? t_owner : t_object->getparent();
	}
	return false;
}

static bool isoncardsof(OXTCard *p_cards, OXTGroup *p_group)
{
	if (p_cards == NULL)
		return false;
	OXTCard *cptr = p_cards;
	do
	{
		if (cptr->checkid(p_group->getid()))
			return true;
		cptr = cptr->next();
	}
	while (cptr != p_cards);
	return false;
}

bool OXTStack::isoncards(OXTGroup *p_group)
{
	return isoncardsof(cards, p_group) || (editing != NULL && isoncardsof(savecards, p_group));
}

static void removefromcardsof(OXTCard *p_cards, OXTGroup *p_group, OXTCard *p_except)
{
	if (p_cards == NULL)
		return;
	OXTCard *cptr = p_cards;
	do
	{
		if (cptr == p_except)
			;
		else if (cptr->getopened() && cptr->checkid(p_group->getid()))
		{
			// (It closes there. That takes the stack for its parent, and it may be in a group)
			OXTObject *t_parent = p_group->getparent();
			cptr->removecontrol(p_group, False, True);
			if (t_parent != nil && t_parent != cptr)
				p_group->setparent(t_parent);
		}
		else
			cptr->removeid(p_group->getid());
		// (The cards are a ring)
		cptr = cptr->next();
		OXTAssert(cptr != nil);
	}
	while (cptr != p_cards);
}

void OXTStack::removefromcards(OXTGroup *p_group, OXTCard *p_except)
{
	removefromcardsof(cards, p_group, p_except);
	if (editing != NULL)
		removefromcardsof(savecards, p_group, p_except);
}

// (Not while a group is edited)
void OXTStack::resetidoncards(uint4 p_old_id, uint4 p_new_id)
{
	if (cards == NULL)
		return;
	OXTCard *t_card = cards;
	do
	{
		t_card->resetid(p_old_id, p_new_id);
		t_card = t_card->next();
	}
	while (t_card != cards);
}

void OXTStack::removecontentsfromcards(OXTGroup *p_group, OXTCard *p_other)
{
	OXTControl *t_controls = p_group->getfirstcontrol();
	if (t_controls == NULL)
		return;
	OXTControl *t_control = t_controls;
	do
	{
		if (t_control->gettype() == CT_GROUP)
		{
			OXTGroup *t_group = static_cast<OXTGroup *>(t_control);
			if (t_group->isshared())
			{
				removefromcards(t_group);
				if (p_other != nullptr)
					p_other->removeid(t_group->getid());
			}
			removecontentsfromcards(t_group, p_other);
		}
		t_control = t_control->next();
	}
	while (t_control != t_controls);
}

////////////////////////////////////////////////////////////////////////////////

// The editing of a group ends, because something that it needs goes

void OXTStack::leaveedit()
{
	OXTCardGetHost()->StopEditing(this);
	if (editing != NULL)
	{
		OXTMessagesLocked t_locked;
		OXTCardGetHost()->StopEditing(this);
	}
}

bool OXTStack::iscardofediting(OXTObject *p_card)
{
	return editing != NULL && p_card == curcard;
}

// Whether the editing of a group needs an object to go on, and to end
static bool isineditof(OXTGroup *p_edited, OXTCard *p_shown_after, OXTObject *p_object)
{
	if (p_object == p_shown_after)
		return true;
	OXTObject *t_group = p_edited;
	while (t_group != p_object && t_group->getparent() != nullptr && t_group->getparent()->gettype() == CT_GROUP)
		t_group = t_group->getparent();
	if (t_group == p_object)
		return true;
	// (A group that the cards share stays when one of them goes)
	return p_object->gettype() == CT_CARD && !static_cast<OXTGroup *>(t_group)->isshared()
			&& static_cast<OXTCard *>(p_object)->checkid(t_group->getid());
}

void OXTStack::stopeditof(OXTObject *p_object)
{
	if (editing == NULL || !isineditof(editing, savecard, p_object))
		return;
	OXTCardGetHost()->StopEditing(this);

	// (A handler of what that sends may have started it again)
	if (editing != NULL && !p_object->isdeleted() && isineditof(editing, savecard, p_object))
	{
		OXTMessagesLocked t_locked;
		OXTCardGetHost()->StopEditing(this);
	}
}

////////////////////////////////////////////////////////////////////////////////
