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
#include "objdefs.h"
#include "parsedef.h"
#include "filedefs.h"
#include "oxtio.h"


#include "exec.h"
#include "nomemory.h"
#include "stack.h"
#include "stack-host.h"
#include "dispatch.h"
#include "card.h"
#include "objptr.h"
#include "oxtcontrol.h"
#include "image.h"
#include "field.h"
#include "button.h"
#include "group.h"
#include "graphic.h"
#include "player.h"
#include "eps.h"
#include "scrolbar.h"
#include "magnify.h"
#include "cpalette.h"
#include "stacklst.h"
#include "cardlst.h"
#include "sellst.h"
#include "visual.h"
#include "oxterror.h"
#include "util.h"
#include "date.h"
#include "mode.h"
#include "redraw.h"
#include "font.h"
#include "variable.h"

#include "globals.h"
#include "messagepath.h"
#include "scriptresult.h"
#include "currentstacks.h"
#include "lockmessages.h"
#include "inputstate.h"
#include "templateobjects.h"
#include "oxttheme.h"
#include "license.h"
#include "stacksecurity.h"
#include "exec.h"

#include "exec.h"
#include "graphics_util.h"

#include "interface-settings.h"

Exec_stat OXTStack::setcard(OXTCard *card, Boolean recent, Boolean dynamic)
{
	// (A handler of the caller's messages may have deleted the card)
	if (state & CS_IGNORE_CLOSE || card->isdeleted())
		return ES_NORMAL;
	Boolean wasfocused = False;
	Boolean abort = False;

	if (editing != NULL && card != curcard)
		leaveedit();
	if (!opened)
	{
		curcard = card;
		m_own_card = nil;
		return ES_NORMAL;
	}

	// MW-2011-09-13: [[ Effects ]] If the screen isn't locked and we want an effect then
	//   take a snapshot.
	if (!OXTRedrawIsScreenLocked() && OXTEffectsAreWaiting())
		snapshotwindow(curcard -> getrect());
	
	// MW-2011-09-14: [[ Redraw ]] We lock the screen between before closeCard and until
	//   after preOpenCard.
	OXTRedrawLockScreen();
    
	OXTCard *oldcard = curcard;
	bool oldlock = OXTMessagesAreLocked();

	// A handler of the messages below may delete the stack or one of the cards
	OXTObjectKeeper t_keeper(this);
	t_keeper.keep(oldcard);
	t_keeper.keep(card);
	if (card != oldcard)
	{
		OXTField::forgetfound();
		
		if (OXTInputGetMouseStack() == this)
			curcard->munfocus();
		if (state & CS_KFOCUSED)
		{
			wasfocused = True;
			curcard->kunfocus();
		}

		// An error in one of these keeps the stack at its card. But a card that is
		// being deleted goes (OXTCard::del): it stayed the current card of the stack
		// after it was gone, and that ended the engine.
		bool t_can_stay;
		t_can_stay = !oldcard->getstate(CS_NO_MESSAGES);

		// MW-2008-10-31: [[ ParentScripts ]] Send closeControl appropriately
		if ((OXTObjectDeletion::sends(oldcard, OXTM_close_control)
					&& curcard -> closecontrols() == ES_ERROR && t_can_stay)
				|| curcard != oldcard || !opened
				|| curcard->message(OXTM_close_card) == ES_ERROR
		        || curcard != oldcard || !opened
				|| (OXTObjectDeletion::sends(oldcard, OXTM_close_background)
					&& curcard -> closebackgrounds(card) == ES_ERROR && t_can_stay)
		        || curcard != oldcard || !opened
				|| card->isdeleted())
		{
			// MW-2011-09-14: [[ Redraw ]] Unlock the screen.
			OXTRedrawUnlockScreen();

			if (curcard != oldcard || !opened || card->isdeleted())
				return ES_NORMAL;
			else
				return ES_ERROR;
		}

		if (dynamic && flags & F_DYNAMIC_PATHS)
			OXTMessagePathSetDynamicCard(card);
		
		OXTscreen->cancelmessageobject(curcard, OXTM_idle);
		uint2 oldscroll = getscroll();
		// OXT-Beyond: (the open one, when the stack was only looking at oldcard.
		// It can be the very card that the stack goes to)
		OXTCard *t_open_card = getowncard();
		m_own_card = nil;
		curcard = card;

		// MW-2012-02-01: [[ Bug 9966 ]] Make sure we open the new card *then* close
		//   the old card. This prevents any shared groups being closed then opened
		//   again - in particular, players will keep playing.
		if (t_open_card != card)
			curcard->open();
		
        
		// Commit any in-progress paint edit before closing the old card.
		// Without this, the mutable image rep is never serialised: the painted
		// image object exists on the card but its bitmap data is lost when the
		// stack is saved and reloaded (or when the card is revisited).
		if (OXTImage *t_edited = OXTImage::getedited())
			t_edited->finishediting();

		// MW-2011-11-23: [[ Bug ]] Close the old card here to ensure no players
		//   linger longer than they should.
		if (t_open_card != card)
			t_open_card -> close();
		
		// (A handler of its last messages may have deleted the stack)
		if (isdeleted())
		{
			OXTRedrawUnlockScreen();
			return ES_NORMAL;
		}

		// MW-2011-09-12: [[ MacScroll ]] Use 'getnextscroll()' to see if anything needs
		//   changing on that score.
		if (oldscroll != getnextscroll(false))
		{
			setgeom();
			updatemenubar();
		}
		
		updatecardsize();

		// MW-2008-10-31: [[ ParentScripts ]] Send preOpenControl appropriately
        bool t_error;
        t_error = false;
        
        if (!t_error)
            t_error = curcard -> openbackgrounds(true, oldcard) == ES_ERROR || curcard != card || !opened;

        if (!t_error)
        {
#ifdef FEATURE_PLATFORM_PLAYER
            // PM-2014-10-13: [[ Bug 13569 ]] Detach all players before any messages are sent
            OXTPlayer::DetachPlayers(this);
#endif
                
            t_error = curcard->message(OXTM_preopen_card) == ES_ERROR || curcard != card || !opened;
        }
        
        if (!t_error)
        {
            t_error = curcard -> opencontrols(true) == ES_ERROR || curcard != card || !opened;
#ifdef FEATURE_PLATFORM_PLAYER
            // PM-2014-10-13: [[ Bug 13569 ]] after any messages are sent, attach all players previously detached
             OXTPlayer::AttachPlayers(this);
#endif
        }
        
        if (t_error)
		{
			// MW-2011-08-18: [[ Redraw ]] Use global screen lock
			OXTRedrawUnlockScreen();
			if (curcard != card)
				return ES_NORMAL;
			else
			{
				// MW-2011-08-17: [[ Redraw ]] Tell the stack to dirty all of itself.
				dirtyall();
				dirtywindowname();
				return ES_ERROR;
			}
		}
        
		OXTMessagesSetLocked(true);

		if (mode == WM_TOP_LEVEL || mode == WM_TOP_LEVEL_LOCKED)
		{
			dirtywindowname();

			// MW-2007-09-11: [[ Bug 5139 ]] Don't add activity to recent cards if the stack is an
			//   IDE stack.
			if (recent && !m_is_ide_stack)
				OXTRecentCardsAdd(curcard);
		}

		// MW-2011-08-17: [[ Redraw ]] Tell the stack to dirty all of itself.
        dirtyall();
	}
	
	// MW-2011-09-14: [[ Redraw ]] Unlock the screen so the effect stuff has a chance
	//   to run.
	OXTRedrawUnlockScreen();

	// MW-2011-08-18: [[ Redraw ]] Update to use redraw.
	if (OXTRedrawIsScreenLocked())
	{
		OXTEffectsForget();

		if (card != oldcard)
		{
			OXTMessagesSetLocked(oldlock);
 
			// MW-2008-10-31: [[ ParentScripts ]] Send openControl appropriately
			if (curcard -> openbackgrounds(false, oldcard) == ES_ERROR
			        || curcard != card
			        || curcard->message(OXTM_open_card) == ES_ERROR
					|| curcard != card
					|| curcard -> opencontrols(false) == ES_ERROR
					|| isdeleted())
			{

				if (curcard != card || isdeleted())
					return ES_NORMAL;
				else
					return ES_ERROR;
			}
 
            if (wasfocused)
				curcard->kfocus();
			if (OXTInputGetMouseStack() == this && !mfocus(OXTInputGetMouseX(), OXTInputGetMouseY()))
				curcard->message(OXTM_mouse_enter);
		}
		return ES_NORMAL;
	}
	else
		effectrect(curcard->getrect(), abort);

	OXTMessagesSetLocked(oldlock);
	if (oldcard != NULL && oldcard != curcard)
	{
		// MW-2008-10-31: [[ ParentScripts ]] Send openControl appropriately
		if (abort
				|| curcard -> openbackgrounds(false, oldcard) == ES_ERROR
		        || curcard != card || !opened
		        || curcard->message(OXTM_open_card) == ES_ERROR
		        || curcard != card || !opened
				|| curcard -> opencontrols(false) == ES_ERROR
				|| curcard != card || !opened)
		{
			if (curcard != card || !opened)
				return ES_NORMAL;
			else
				return ES_ERROR;
		}
   		
		if (wasfocused)
			kfocus();
		if (OXTInputGetMouseStack() == this && !mfocus(OXTInputGetMouseX(), OXTInputGetMouseY()))
			curcard->message(OXTM_mouse_enter);
	}
    
	return ES_NORMAL;
}


OXTStack *OXTStack::findstackfile(OXTNameRef p_name)
{
	OXTAutoStringRef t_fname;
	getstackfile(OXTNameGetString(p_name), &t_fname);
	if (!OXTStringIsEmpty(*t_fname))
	{
		OXTU_watchcursor(getstack(), False);
		OXTStack *tstk;
		if (OXTStackGetHost() -> LoadStack(*t_fname, tstk))
		{
			OXTStack *stackptr = tstk->findsubstackname(p_name);
			
			// MW-2007-12-17: [[ Bug 266 ]] The watch cursor must be reset before we
			//   return back to the caller.
			OXTU_unwatchcursor(getstack(), False);
			
			if (stackptr == NULL)
				return tstk;
			
			return stackptr;
		}
		
		// MW-2007-12-17: [[ Bug 266 ]] The watch cursor must be reset before we
		//   return back to the caller.
		OXTU_unwatchcursor(getstack(), False);
	}
	return NULL;
}

OXTStack *OXTStack::findstackname(OXTNameRef p_name)
{
	OXTStack *foundstk;
	if ((foundstk = findsubstackname(p_name)) != NULL)
		return foundstk;
	else
		return OXTdispatcher->findstackname(p_name);
}

OXTStack *OXTStack::findstackname_string(OXTStringRef p_string)
{
	OXTNewAutoNameRef t_name;
	if (!OXTNameCreate(p_string, &t_name))
	{
		OXTNoMemoryTellScript();
		return NULL;
	}
	return findstackname(*t_name);
}

OXTStack *OXTStack::findsubstackname(OXTNameRef p_name)
{
	if (findname(CT_STACK, p_name) != nil)
		return this;
    
	// OXT-Beyond: (the templateStack is no main stack, and in no other stack either)
	OXTStack *sptr = this;
	uint2 num = 0;
	if (parent && !OXTdispatcher->ismainstack(this) && !OXTU_stoui2(OXTNameGetString(p_name), num))
		sptr = parent->getstack();
	if (sptr->substacks != NULL)
	{
		OXTStack *tptr = sptr->substacks;
		if (OXTU_stoui2(OXTNameGetString(p_name), num))
		{
			while (--num)
			{
				tptr = (OXTStack *)tptr->next();
				if (tptr == sptr->substacks)
					return NULL;
			}
			return tptr;
		}
		else
			do
			{
				if (tptr->findname(CT_STACK, p_name) != NULL)
					return tptr;
				tptr = (OXTStack *)tptr->next();
			}
        while (tptr != sptr->substacks);
	}
	return NULL;
}

OXTStack *OXTStack::findstackid(uint4 fid)
{
	if (fid == 0)
		return NULL;
	OXTStack *foundstk;
	if ((foundstk = findsubstackid(fid)) != NULL)
		return foundstk;
	else
		return OXTdispatcher->findstackid(fid);
}

OXTStack *OXTStack::findsubstackid(uint4 fid)
{
	if (fid == 0)
		return NULL;
	if (altid == fid)
		return this;

	OXTStack *sptr = this;
	if (parent && !OXTdispatcher->ismainstack(this))
		sptr = parent->getstack();
	if (substacks != NULL)
	{
		OXTStack *tptr = sptr->substacks;
		do
		{
			if (tptr->altid == fid)
				return tptr;
			tptr = (OXTStack *)tptr->next();
		}
		while (tptr != sptr->substacks);
	}
	return NULL;
}

OXTObject *OXTStack::getobjname(Chunk_term type, OXTNameRef p_name)
{
	OXTObject *optr = NULL;
	uint4 iid;
	if (OXTU_stoui4(OXTNameGetString(p_name), iid))
	{
		optr = getobjid(type, iid);
		if (optr != NULL)
			return optr;
	}
	if (type == CT_AUDIO_CLIP || type == CT_VIDEO_CLIP)
	{
		if (getAVname(type, p_name, optr))
			return optr;
	}
	else
	{
		optr = getcontrolname(type, p_name);
	}
	if (optr != NULL)
		return optr;
	if ((optr = getsubstackobjname(type, p_name)) != NULL)
		return optr;
	else
		return OXTdispatcher->getobjname(type, p_name);
}

void OXTStack::enter()
{
	setcursor(getcursor(), False);
	curcard->message(OXTM_mouse_enter);
}

void OXTStack::flip(uint2 count)
{
	if (count)
	{
		OXTCard *cptr = curcard;
		uint4 oldstate = state;
		state &= ~CS_MARKED;
		while (count)
		{
			cptr = (OXTCard *)cptr->next();
			if (cptr->countme(0, (oldstate & CS_MARKED) != 0))
			{
				setcard(cptr, True, False);
				count--;
			}
			if (OXTscreen->abortkey())
			{
				OXTeerror->add(EE_REPEAT_ABORT, 0, 0);
				state = oldstate;
				return;
			}
		}
		state = oldstate;
	}
	// OXT-Beyond: a count of 0 shows no card. "show 0 cards" asks for it, and
	// so do "show -1 cards" (the number -1 is 0 cards), "show 65536 cards"
	// (count has 16 bits), an empty count and "show marked cards" with no
	// card marked. This called abort() for it, as a case that "shouldn't be
	// reached anymore" (MW-2011-08-17: [[ Redraw ]]), which ended the engine
	// (openxtalk.org p=25427)
}

// OXT-Beyond: "sort cards by", "mark cards where" and "find" look at one card
//   of a stack after the other as if the stack was at it: "this card" is that
//   card then, and "field 1" its field. What they look for can come from a
//   function of the script, and that can delete cards or make some, go to
//   another card, or close or delete the stack. So this goes through the cards
//   that there were at the beginning, leaves out those that are gone, and has
//   the stack at its own card again at the end.
class OXTStackCardsWalk
{
public:
	OXTStackCardsWalk(OXTStack *p_stack, OXTCard *p_first)
		: m_stack(p_stack), m_keeper(p_stack), m_own_card(p_stack -> curcard),
		  m_is_inner(p_stack -> m_own_card != nil), m_editing(p_stack -> editing),
		  m_count(0), m_next(0), m_is_ready(true), m_is_finished(false)
	{
		if (p_first == nil)
			return;
		uindex_t t_count = 0;
		OXTCard *t_card = p_first;
		do
		{
			t_count++;
			t_card = t_card -> next();
		}
		while (t_card != p_first);

		m_cards = new (nothrow) OXTCardHandle[t_count];
		if (*m_cards == nil)
		{
			m_is_ready = OXTErrorThrowOutOfMemory();
			return;
		}
		for (; m_count < t_count; m_count++)
		{
			m_cards[m_count] = t_card -> GetHandle();
			t_card = t_card -> next();
		}
	}

	~OXTStackCardsWalk(void)
	{
		Finish();
	}

	// False when there was no memory for the list of the cards: none is looked at then.
	bool IsReady(void) const
	{
		return m_is_ready;
	}

	// How many cards there were at the beginning.
	uindex_t GetCount(void) const
	{
		return m_count;
	}

	// Look at the next card. False when there is none, or no stack any more.
	bool Next(void)
	{
		while (!m_stack -> isdeleted() && m_next < m_count)
			if (m_cards[m_next++] . IsValid())
			{
				m_stack -> lookatcard(m_cards[m_next - 1] . Get());
				return true;
			}
		return false;
	}

	// The number of the card that is looked at, and the card with a number: nil
	// when it is gone.
	uindex_t GetNumber(void) const
	{
		return m_next - 1;
	}

	OXTCard *GetCard(uindex_t p_number) const
	{
		if (m_stack -> isdeleted() || !m_cards[p_number] . IsValid())
			return nil;
		return m_cards[p_number] . Get();
	}

	// Whether the stack has another card now than at the beginning.
	bool IsAway(void) const
	{
		return !m_own_card . IsValid() || m_stack -> curcard != m_own_card . Get();
	}

	// Have the stack at its own card again.
	void Finish(void);

private:
	OXTStackCardsWalk(const OXTStackCardsWalk&);
	OXTStackCardsWalk& operator = (const OXTStackCardsWalk&);

	OXTStack *m_stack;
	OXTObjectKeeper m_keeper;
	OXTCardHandle m_own_card;
	bool m_is_inner;
	OXTGroup *m_editing;
	OXTAutoPointer<OXTCardHandle[]> m_cards;
	uindex_t m_count;
	uindex_t m_next;
	bool m_is_ready;
	bool m_is_finished;
};

void OXTStackCardsWalk::Finish(void)
{
	if (m_is_finished)
		return;
	m_is_finished = true;

	// (A card that is gone, or was put away when a group began to be edited, is
	// not one to go back to)
	if (m_stack -> isdeleted())
		return;
	if (!m_own_card . IsValid() || m_stack -> editing != m_editing)
	{
		m_stack -> stoplooking();
		return;
	}

	// The function that began another walk is still looking at this card
	if (m_is_inner)
	{
		m_stack -> lookatcard(m_own_card . Get());
		return;
	}

	// When a function went to another card, the stack comes back without a message
	OXTCard *t_open_card = m_stack -> getowncard();
	m_stack -> curcard = m_own_card . Get();
	m_stack -> m_own_card = nil;
	if (!m_stack -> opened || t_open_card == m_stack -> curcard)
		return;
	m_stack -> curcard -> open();
	t_open_card -> close();
	if (m_stack -> isdeleted())
		return;
	m_stack -> updatecardsize();
	m_stack -> dirtyall();
	m_stack -> dirtywindowname();
}

bool OXTStack::sort(OXTExecContext &ctxt, Sort_type dir, Sort_type form,
                        OXTExpression *by, Boolean marked)
{
	if (by == NULL)
		return false;
	// OXT-Beyond: (the templateStack has no cards, and this never ended)
	if (cards == NULL)
		return false;
	leaveedit();

	// (There is one for each card at most)
	OXTStackCardsWalk t_walk(this, curcard);
	OXTAutoArrayZeroedNonPod<OXTSortnode> items;
	uint4 nitems = 0;
	if (!t_walk.IsReady() || !items.New(t_walk.GetCount()))
		return false;

	OXTDefaultStackBefore t_default_before;
	OXTDefaultStackSet(this);
    
    extern void OXTStringsSortAddItem(OXTExecContext &ctxt, OXTSortnode *items, uint4 &nitems, int form, OXTValueRef p_input, OXTExpression *by, OXTErrorKeyCapture *p_capture);
    extern void OXTStringsSort(OXTSortnode *p_items, uint4 nitems, Sort_type p_dir, Sort_type p_form, OXTStringOptions p_options);
    
	{
		OXTErrorsLocked t_locked;
		while (t_walk.Next())
		{
			// OXT-Beyond: (the number of the card, as it can be deleted meanwhile)
			items[nitems].data = (void *)(uintptr_t)t_walk.GetNumber();

            if (!marked || curcard->getmark())
            {
                OXTStringsSortAddItem(ctxt, items . Ptr(), nitems, form, nil, by, nil);

                // OXT-Beyond: an error for this card (it has no such field) is not one
                //   for the next. It stayed, so all cards after it counted as empty.
                OXTOrTellIfNoMemory(!ctxt . HasError());
                ctxt . IgnoreLastError();
            }
            else
            {
                if (form == ST_DATETIME || form == ST_NUMERIC)
                    OXTMust(OXTNumberCreateWithReal(-MAXREAL8, items[nitems].nvalue));
                else if (form == ST_BINARY)
                    items[nitems] . dvalue = OXTValueRetain(kOXTEmptyData);
                else
                    items[nitems] . svalue = OXTValueRetain(kOXTEmptyString);
                // AL-2014-05-20: [[ Bug 12457 ]] Increment items when 'default' item is added
                nitems++;
            }
		}
	}
	t_walk.Finish();
	leaveedit();
	
	// OXT-Beyond: (a function has deleted the stack, or the one from before)
	t_default_before.giveback();
	if (isdeleted())
		return false;
	
	if (nitems > 1)
		OXTStringsSort(items . Ptr(), nitems, dir, form, ctxt . GetStringComparisonType());
	OXTCard *newcards = NULL;
	uint4 i;
	for (i = 0 ; i < nitems ; i++)
	{
		OXTCard *cptr = t_walk.GetCard((uindex_t)(uintptr_t)items[i].data);
		if (cptr == nil)
			continue;
		cptr->remove(cards);
		cptr->appendto(newcards);
	}
	// OXT-Beyond: (those that a function has made meanwhile stay behind them)
	while (cards != NULL)
		cards->remove(cards)->appendto(newcards);
	cards = newcards;
	setcard(cards, True, False);
	dirtywindowname();
    
    // SN-2014-03-21: [[ Bug 11953 ]] sort card of stack crashes
    // This function must discard a bad target expression error, since a -MAXREAL8/empty string  is provided in that case
    ctxt . IgnoreLastError();
	return true;
}

bool OXTStack::breakstring(OXTStringRef source, OXTAutoStringRefArray& r_strings, Find_mode fmode)
{
	switch (fmode)
	{
	case FM_NORMAL:
	case FM_CHARACTERS:
	case FM_WORD:
        {
			// MW-2007-07-05: [[ Bug 110 ]] - Break string only breaks at spaces, rather than space charaters 
			uint4 l;
            l = 0;
            uint4 remaining_chars;
            remaining_chars = OXTStringGetLength(source);
			OXTU_skip_spaces(source, l);
            remaining_chars -= l;
            uindex_t t_word_start;
            t_word_start = l;
            
			while(remaining_chars > 0)
			{
				while(remaining_chars > 0 && !OXTUnicodeIsWhitespace(OXTStringGetCharAtIndex(source, l)))
                {
					l++;
                    remaining_chars--;
                }
                
                OXTAutoStringRef t_word;
                uindex_t t_word_length;
                t_word_length = l - t_word_start;
                if (!OXTStringCopySubstring(source, OXTRangeMake(t_word_start, t_word_length), &t_word) ||
                    !r_strings . Push(*t_word))
                    return false;
        
                uindex_t t_space_start, t_spaces_length;
                t_space_start = l;
				OXTU_skip_spaces(source, l);
                t_word_start = l;
                t_spaces_length = t_word_start - t_space_start;
                remaining_chars -= t_spaces_length;
			}
		}
		break;
	case FM_STRING:
	case FM_WHOLE:
	default:
		break;
    }

    return r_strings . Count() != 0 || r_strings . Push(source);
}

Boolean OXTStack::findone(OXTExecContext &ctxt, Find_mode fmode,
                         OXTAutoStringRefArray& strings,
                         OXTChunk *field, Boolean firstcard)
{
	Boolean firstword = True;
	uindex_t i = 0;
	if (field != NULL)
	{
		OXTObject *optr;
		uint4 parid;
		OXTErrorsLocked t_locked;
		// IM-2016-11-15: [[ Bug 14080 ]] Create new execcontext so errors in getobj don't affect subsequent evaluations
		OXTExecContext t_context(ctxt);
		if (OXTStackGetHost() -> GetObject(field, t_context, optr, parid) && !isdeleted())
		{
			// IM-2016-11-14: [[ Bug 18666 ]] If the resolved object is not on the current card then don't search it.
			if (parid != 0 && parid != curcard->getid())
				return False;
			
			if (optr->gettype() == CT_FIELD)
			{
				OXTField *searchfield = (OXTField *)optr;
				while (i < strings.Count())
					if (!searchfield->find(t_context, curcard->getid(), fmode, strings[i], firstword))
						return False;
					else
					{
						firstword = False;
						i++;
					}
				return True;
			}
		}
		return False;
	}
	else
	{
		while (i < strings.Count())
			if (!curcard->find(ctxt, fmode, strings[i], firstcard, firstword))
				return False;
			else
			{
				firstword = False;
				i++;
			}
		return True;
	}
}

void OXTStack::find(OXTExecContext &ctxt, Find_mode fmode,
                   OXTStringRef tofind, OXTChunk *field)
{
	OXTAutoStringRefArray strings;
	OXTFieldHandle oldfound(OXTField::getfound());
	Boolean firstcard = oldfound.IsValid();
	
	// A handler of the messages about the cards may delete the stack
	OXTObjectKeeper t_keeper(this);
	OXTStackCardsWalk t_walk(this, curcard);
	if (!breakstring(tofind, strings, fmode) || !t_walk.IsReady())
	{
		// (The statement takes an error of the context for "not found")
		OXTNoMemoryTellScript();
		return;
	}
	while (t_walk.Next())
	{
		if (findone(ctxt, fmode, strings, field, firstcard))
		{
			OXTField *newfound = OXTField::getfound();
			OXTCard *newcard = curcard;
			t_keeper.keep(newcard);
			if (t_walk.IsAway())
			{
				OXTFieldHandle t_found = OXTField::takefound();
				t_walk.Finish();
				setcard(newcard, True, False);
				
				// The handlers of the messages about the cards may have deleted the field, or
				// gone to another card: then it is not found any more
				newfound = t_found.IsValid() ? t_found.Get() : nil;
				if (newfound != nil && opened && !newfound->getopened())
				{
					newfound->clearfound();
					newfound = nil;
				}
				if (newfound != nil)
					OXTField::givebackfound(newfound);
			}
			// (A handler of scrollbarDrag may go to another card, and the stack stays there.
			// The card is not open when a function that "sort" or "mark" asks finds this.)
			t_walk.Finish();
			if (newfound != nil && newfound->getopened())
				newfound->centerfound();
			OXTScriptResultClear();
			return;
		}
		firstcard = False;
		OXTField::forgetfound();
		if (oldfound.IsValid())
			oldfound->clearfound();
		oldfound = nil;
	}
	t_walk.Finish();
	// MW-2011-08-17: [[ Redraw ]] Tell the stack to dirty all of itself.
	if (!isdeleted())
		dirtyall();
	// (Or there was no memory to look through a field)
	OXTOrTellIfNoMemory(false);
	OXTScriptResultSet(OXTnotfoundstring);
}

void OXTStack::markfind(OXTExecContext &ctxt, Find_mode fmode,
                       OXTStringRef tofind, OXTChunk *field, Boolean mark)
{
	OXTField::forgetfound();
	OXTAutoStringRefArray strings;
	OXTStackCardsWalk t_walk(this, curcard);
	if (!breakstring(tofind, strings, fmode) || !t_walk.IsReady())
	{
		OXTNoMemoryTellScript();
		return;
	}
	while (t_walk.Next())
		if (findone(ctxt, fmode, strings, field, False))
		{
			OXTField::forgetfound();
			curcard->setmark(mark);
		}
	t_walk.Finish();
	OXTField::forgetfound();
}

void OXTStack::mark(OXTExecContext& ctxt, OXTExpression *p_where, bool p_mark)
{
	if (p_where == nil)
	{
		OXTCard *cptr = cards;
		do
		{
			cptr->setmark(p_mark);
			cptr = (OXTCard *)cptr->next();
		}
		while (cptr != cards);
	}
	else
	{
		OXTStackCardsWalk t_walk(this, cards);
		if (!t_walk.IsReady())
		{
			OXTNoMemoryTellScript();
			return;
		}
		OXTErrorsLocked t_locked;
		while (t_walk.Next())
		{
            OXTAutoBooleanRef t_condition;
            if (ctxt . EvalExprAsBooleanRef(p_where, EE_MARK_BADSTRING, &t_condition))
			{
				OXTCard *t_card = t_walk.GetCard(t_walk.GetNumber());
                if (*t_condition == kOXTTrue && t_card != nil)
					t_card->setmark(p_mark);
			}
            else
            {
                // OXT-Beyond: an error for this card (it has no such field) is not
                //   one for the next. It stayed, so no card after it was marked.
                OXTOrTellIfNoMemory(false);
                ctxt . IgnoreLastError();
            }
		}
		t_walk.Finish();
	}
}

