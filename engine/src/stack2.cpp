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
   Seth Morrow (2026), Tom Perry (2026) and Emily-Elizabeth Howard (2026);
   its Git history and CHANGELOG.md say what changed. */

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "oxtio.h"


#include "stack.h"
#include "nomemory.h"
#include "stack-window.h"
#ifdef _MOBILE
#include "mblstack.h"
#endif
#include "dispatch.h"
#include "aclip.h"
#include "vclip.h"
#include "card.h"
#include "card-host.h"
#include "objptr.h"
#include "oxtcontrol.h"
#include "image.h"
#include "player.h"
#include "field.h"
#include "button.h"
#include "group.h"
#include "stacklst.h"
#include "closedstacks.h"
#include "cardlst.h"
#include "sellst.h"
#include "hndlrlst.h"
#include "oxterror.h"
#include "util.h"
#include "saveprops.h"
#include "printer.h"
#include "license.h"
#include "globals.h"
#include "messagepath.h"
#include "debug.h"
#include "scriptresult.h"
#include "currentstacks.h"
#include "lockmessages.h"
#include "inputstate.h"
#include "menustate.h"
#include "toolstate.h"
#include "templateobjects.h"
#include "cursors.h"
#include "engine-settings.h"
#include "diagnostics.h"
#include "exec.h"
#include "nomemory.h"
#include "interface-settings.h"
#include "oxttheme.h"
#include "redraw.h"
#include "region.h"
#include "tilecache.h"
#include "stacksecurity.h"
#include "variable.h"

#include "context.h"
#include "graphicscontext.h"
#include "resolution.h"

#include "stacktile.h"

void OXTStack::external_idle()
{
	if (idlefunc != NULL)
		(*idlefunc)();
}

void OXTStack::setidlefunc(void (*newfunc)())
{
	idlefunc = newfunc;
	m_script . SetIsKnownToHear(HH_IDLE);
	OXTscreen->addtimer(this, OXTM_idle, OXTInterfaceRateSettings() . idle_rate);
}

// MW-2014-10-24: [[ Bug 13796 ]] Separate script setting from commandline from other cases.
Boolean OXTStack::setscript_from_commandline(OXTStringRef newscript)
{
	setscript(newscript);
	m_script . Recompile();
	if (gethandlers() == NULL)
	{
		uint2 line, pos;
		OXTperror->geterrorloc(line, pos);
		OXTDiagnosticsWriteEngineLine("Script parsing error at line %d, column %d", line, pos);
		return False;
	}
	if (!gethandlers()->hashandlers())
	{
		OXTDiagnosticsWriteEngineLine("Script has no handlers");
		return False;
	}
	return True;
}

void OXTStack::checkdestroy()
{
	// A handler of the messages of its closing may have done it
	if (isdeleted())
		return;

	if (OXTdispatcher->ismainstack(this))
	{
		if (opened == 0 && OXTdispatcher->gethome() != this)
			if (flags & F_DESTROY_STACK)
			{
				if (substacks != NULL)
				{
					OXTStack *sptr = substacks;
					do
					{
						if (sptr->opened)
							return;
						sptr = sptr->next();
					}
					while (sptr != substacks);
				}
                OXTClosedStacksAdd(this);
			}
	}
	// (The templateStack is on nothing)
	else if (parent && !OXTdispatcher -> is_transient_stack(this))
	{
		OXTStack *sptr = parent.GetAs<OXTStack>();
		sptr->checkdestroy();
	}
}

void OXTStack::resize(uint2 oldw, uint2 oldh)
{
	uint2 newy = getscroll();
	
	// IM-2014-01-07: [[ StackScale ]] compare old & new card rects and notify if changed
	OXTRectangle t_new_cardrect;
	t_new_cardrect = getcardrect();
	
	OXTRectangle t_old_cardrect;
	t_old_cardrect = curcard->getrect();
	
	// MW-2011-08-18: [[ Redraw ]] Use global screen lock, rather than stack.
	OXTRedrawLockScreen();
	if (t_old_cardrect.width != t_new_cardrect.width || t_old_cardrect.height != t_new_cardrect.height)
	{
		updatecardsize();

		// MM-2012-09-05: [[ Property Listener ]] Make sure resizing a stack sends the propertyChanged message to any listeners.
		//    This effects both the current card and the stack.
		curcard -> signallisteners(P_RECTANGLE);
		signallisteners(P_RECTANGLE);	
		
		curcard->message_with_args(OXTM_resize_stack, rect.width, rect.height + newy, oldw, oldh);
	}
	OXTRedrawUnlockScreen();
}

static bool _OXTStackConfigureCallback(OXTStack *p_stack, void *p_context)
{
	p_stack->configure(True);
	
	return true;
}

// MW-2007-07-03: [[ Bug 2332 ]] - It makes more sense for resize to be issue before move.
//   Not doing so results in the stack's rect property being incorrect size-wise during execution
//   of moveStack.
void OXTStack::configure(Boolean user)
{
	// MW-2011-08-18: [[ Redraw ]] Update to use redraw.
	if (OXTRedrawIsScreenLocked() || state & CS_NO_CONFIG || !haswindow() || !opened)
		return;
#ifdef TARGET_PLATFORM_LINUX
 	if (!getflag(F_VISIBLE))
		return;
#endif
	Boolean beenchanged = False;
	OXTRectangle trect;
	// IM-2014-01-16: [[ StackScale ]] Get stack viewport from the view
	trect = view_getstackviewport();
	
	if (trect.width != 0 && trect.height != 0
	        && (trect.width != rect.width || trect.height != rect.height))
	{
		uint2 oldw = rect.width;
		uint2 oldh = rect.height;
		rect.width = trect.width;
		rect.height = trect.height;
		if (opened)
		{
			beenchanged = True;
			resize(oldw, oldh + getscroll());
		}
	}
	if ((trect.x != -1 || trect.y != -1)
	        && (trect.x != rect.x || trect.y != rect.y))
	{
		rect.x = trect.x;
		rect.y = trect.y;
		beenchanged = True;
		if (user)
		{ // else WM did it
			state |= CS_BEEN_MOVED;
			// MM-2012-09-05: [[ Property Listener ]] Make sure a stack move sends the propertyChanged message to any listeners.
			signallisteners(P_RECTANGLE);
			curcard->message_with_args(OXTM_move_stack, rect.x, rect.y);
		}
	}
	if (beenchanged)
		foreachchildstack(_OXTStackConfigureCallback, nil);
}

void OXTStack::iconify()
{
	if (changestate(true, CS_ICONIC))
    {
        OXTCardGetHost() -> ClearToolTip();
		OXTOpenStacksTop(nil);
		curcard->message(OXTM_iconify_stack);
	}
}

void OXTStack::uniconify()
{
	if (changestate(false, CS_ICONIC))
	{
		OXTOpenStacksTop(this);
		curcard->message(OXTM_uniconify_stack);
		// MW-2011-08-17: [[ Redraw ]] Tell the stack to dirty all of itself.
		dirtyall();
		resetcursor(True);
		dirtywindowname();
	}
}

void OXTStack::setcursor(OXTCursorRef newcursor, Boolean force)
{
	if (!haswindow())
		return;
	
	newcursor = OXTCursorsChoose(newcursor);
	if (force || cursor != newcursor)
	{
		cursor = newcursor;
		m_window->SetCursor(cursor);
	}
}

OXTCursorRef OXTStack::getcursor()
{
	Tool t;
	if (controls != NULL && controls->gettype() == CT_MAGNIFY)
		t = OXTToolsGetCurrent();
	else
		t = gettool(this);
	uint2 cindex;
	switch (t)
	{
	case T_POINTER:
		cindex = PI_ARROW;
		break;
	case T_HELP:
		cindex = PI_HELP;
		break;
	case T_BRUSH:
		cindex = PI_BRUSH;
		break;
	case T_ERASER:
		cindex = PI_ERASER;
		break;
	case T_SPRAY:
		cindex = PI_SPRAY;
		break;
	case T_BUCKET:
		cindex = PI_BUCKET;
		break;
	case T_PENCIL:
		cindex = PI_PENCIL;
		break;
	case T_DROPPER:
		cindex = PI_DROPPER;
		break;
	case T_BUTTON:
	case T_SCROLLBAR:
	case T_FIELD:
	case T_IMAGE:
	case T_PLAYER:
	case T_CURVE:
	case T_LASSO:
	case T_LINE:
	case T_OVAL:
	case T_POLYGON:
	case T_RECTANGLE:
	case T_REGULAR_POLYGON:
	case T_ROUND_RECT:
	case T_SELECT:
	case T_TEXT:
	case T_GRAPHIC:
		cindex = PI_PLUS;
		break;
	default:
		if (ibeam)
			cindex = PI_IBEAM;
		else
			return OXTCursorsGetDefault();
		break;
	}
	return OXTCursorsGetStandard(cindex);
}

void OXTStack::resetcursor(Boolean force)
{
	setcursor(getcursor(), force);
}

void OXTStack::clearcursor(void)
{
	if (OXTCursorsIsStandard(cursor))
		cursor = nil;
}

void OXTStack::setibeam()
{
	if (opened)
	{
		ibeam++;
		resetcursor(True);
	}
}

void OXTStack::clearibeam()
{
	if (opened)
	{
		// TS 2007-22-10 : This check was put in to stop the IBEAM swapping when you have dragged and dropped
		// 					between fields. ibeam is an UNSIGNED int, so it will underflow and become confused.
		if ( ibeam > 0 ) 
			ibeam--;
		resetcursor(True);
	}
}

// MW-2012-09-07: [[ Bug 10372 ]] If 'force' is set then ignores current settings of substacks.
void OXTStack::extraopen(bool p_force)
{
	if (substacks != NULL || p_force)
	{
		setextendedstate(true, ECS_ISEXTRAOPENED);
		OXTObject::open();
		opened--;
	}
}


// MW-2012-09-07: [[ Bug 10372 ]] If 'force' is set then ignores current settings of substacks.
void OXTStack::extraclose(bool p_force)
{
	if (substacks != NULL || p_force)
	{
		setextendedstate(false, ECS_ISEXTRAOPENED);
		opened++;
		OXTObject::close();
		}
	}

void OXTStack::setparentstack(OXTStack *p_parent)
{
	// A stack is not in itself, nor in one that is in it. (A script can open a sheet in
	// itself. And a stack keeps its parent when it is opened in another way, so two could
	// be each other's. What goes from a stack to its parent, and on to that one's, did
	// not come to an end then, in LiveCode too: the engine stood still when a sheet
	// opened.)
	if (p_parent == this)
		p_parent = nil;
	for (OXTStack *t_stack = p_parent; t_stack != nil; t_stack = t_stack->getparentstack())
		if (t_stack->getparentstack() == this)
			t_stack->m_parent_stack = nil;

	OXTStack *t_parent = getparentstack();
	
	if (t_parent == p_parent)
		return;
	
	if (p_parent != nil)
		m_parent_stack = p_parent->GetHandle();
    else
        m_parent_stack = nil;
}

static bool _OXTStackTakeWindowCallback(OXTStack *p_stack, void *p_context)
{
	p_stack->setparentstack((OXTStack*)p_context);
	
	return true;
}

Boolean OXTStack::takewindow(OXTStack *sptr)
{
	// IM-2016-08-16: [[ Bug 18153 ]] send OnDetach to closing stack
	sptr->OnDetach();
	
	// MW-2008-10-31: [[ ParentScripts ]] Send closeControl messages appropriately
	if (sptr -> curcard -> closecontrols() == ES_ERROR ||
		sptr->curcard->message(OXTM_close_card) == ES_ERROR ||
		//sptr->curcard->groupmessage(OXTM_close_background, NULL) == ES_ERROR
		sptr -> curcard -> closebackgrounds(NULL) == ES_ERROR ||
		sptr->curcard->message(OXTM_close_stack) == ES_ERROR)
		return False;
	// A handler of these has deleted this one
	if (isdeleted())
		return False;
	if (haswindow())
	{
		stop_externals();
		destroywindow();
		cursor = None;
		titlestring . Reset(kOXTEmptyString);
	}
	sptr -> titlestring . Reset(kOXTEmptyString);
	iconid = sptr->iconid;
	sptr->stop_externals();
	m_window->Take(*sptr->m_window);
	
	// IM-2014-07-23: [[ Bug 12930 ]] Update the child stacks of sptr to be child stacks of this.
	OXTdispatcher->foreachchildstack(sptr, _OXTStackTakeWindowCallback, this);
	
	state = sptr->state;
	state &= ~(CS_IGNORE_CLOSE | CS_NO_FOCUS | CS_DELETE_STACK);

	// MW-2012-04-20: [[ Bug 10185 ]] Make sure we take the visibility flag of the
	//   target stack (else if we go in window with an invisible stack redraw issue
	//   happens).
	flags &= ~(F_TAKE_FLAGS | F_VISIBLE);
	flags |= sptr->flags & (F_TAKE_FLAGS | F_VISIBLE);
	decorations = sptr->decorations;
    rect = sptr->rect;
    
    // sptr has not been closed so may still have a scroll while this stack has been closed
    // so has had clearscroll called on it so scroll will be 0. applyscroll is called later.
    rect.height += getnextscroll(true);
    m_scroll = 0;
    
	minwidth = sptr->minwidth;
	minheight = sptr->minheight;
	maxwidth = sptr->maxwidth;
	maxheight = sptr->maxheight;
	mode = sptr->mode;
	
	// MW-2005-07-18: If we have taken the other stack's window we must set its
	//   mode to WM_CLOSED, lest we try to do other things with it later...
	sptr -> mode = WM_CLOSED;

	// MW-2011-01-10: [[ Effects ]] Take the snapshot.
	takewindowsnapshot(sptr);
	
    // MW-2014-03-14: [[ Bug 11915 ]] Make sure we copy the view (fullscreenmode related)
    //   props to this stack.
    // (What the view has of its own goes first: its tile cache and update region stayed in
    // memory, where nothing knew of them any more)
    view_destroy();
    view_copy(*sptr);
    
	if (OXTInputGetMouseStack() == sptr)
		OXTInputSetMouseStack(this);
	start_externals();
    
#ifdef _MOBILE
    // MW-2014-03-14: [[ Bug 11813 ]] Make sure we tell OXTScreenDC that the top window
    //   has changed, and mark our stack as its own window.
	// IM-2014-09-23: [[ Bug 13349 ]] Call openwindow() to perform any shared window initialisation.
	openwindow(False);

	// The other stack has no window any more, so nothing says later that its
	// window closes. It must leave the list of windows here: it stayed, and
	// came to the front, closed or deleted, when this one's window closed.
	static_cast<OXTMobileStackWindow&>(*sptr->m_window).LeaveScreen();
#endif
    
	// IM-2016-08-16: [[ Bug 18153 ]] send OnAttach to this stack
	OnAttach();

	return True;
}

bool OXTStack::createwindow()
{
	if (haswindow())
		return true;
	
	realize();
	if (!haswindow())
		return false;
	
	OnAttach();
	
	return true;
}

void OXTStack::destroywindow()
{
	if (!haswindow())
		return;
	
	OnDetach();
	
	OXTDebugger::ForgetWindow(getwindowalways());
	m_window->Destroy();
}

void OXTStack::realize(void)
{
	m_window->Make();
	start_externals();
}

void OXTStack::kfocusset(OXTControl *target)
{
	if (!opened)
		return;

	// A handler of the messages about the focus may delete the target or the stack
	OXTObjectKeeper t_keeper(this);
	t_keeper.keep(target);
	OXTField *t_active = OXTField::getactive();
	if (t_active != nil && target != NULL && t_active != target)
	{
		t_active->unselect(False, True);
		
		// (It is not the active one any more unless it has the focus)
		t_active = OXTField::getactive();
		if (t_active != nil)
        {
			if (t_active->getstack() == this)
				curcard->kunfocus();
			else
            {
				if (t_active->getstack()->state & CS_KFOCUSED)
					t_active->getstack()->kunfocus();
				else
					t_active->unselect(True, True);
            }

        }
		if (isdeleted())
			return;
	}
	if (OXTField::getactive() != nil && target != NULL)
	{
		curcard->kfocus();
		return;
	}
	if (opened && flags & F_VISIBLE
	        && !(state & (CS_NO_FOCUS | CS_KFOCUSED | CS_LOCK_SCREEN
	                      | CS_ICONIC | CS_IGNORE_CLOSE)))
	{
		m_window->TakeKeyboard();
		OXTscreen->waitfocus();
	}

	if (target != NULL)
		curcard->kfocusset(target);	
}

OXTStack *OXTStack::clone()
{
	leaveedit();
	OXTStack *newsptr = nil;
	OXTMust(OXTStackSecurityCopyStack(this, newsptr));
	OXTdispatcher->appendstack(newsptr);
	newsptr->parent = OXTdispatcher->gethome();
	if (this != OXTTemplatesGetStack() || (rect.x == 0 && rect.y == 0))
	{
		newsptr->positionrel(OXTDefaultStackGet()->rect, OP_CENTER, OP_MIDDLE);
		newsptr->rect.x += OXTcloneoffset;
		newsptr->rect.y += OXTcloneoffset;
	}
	newsptr->message(OXTM_new_stack);
	return newsptr;
}

size_t OXTStack::getsizeofcopy(size_t& x_largest)
{
	// (A stack has a window and a view beside itself)
	size_t t_size = OXTObject::getsizeofcopy(x_largest) + 8192;
	if (controls != NULL)
	{
		OXTControl *t_control = controls;
		do
		{
			t_size += t_control->getsizeofcopy(x_largest);
			t_control = t_control->next();
		}
		while (t_control != controls);
	}
	if (cards != NULL)
	{
		// (The data of one card is there twice while that card is made)
		size_t t_most_data = 0;
		OXTCard *t_card = cards;
		do
		{
			size_t t_places = 0;
			t_most_data = OXTMax(t_most_data, t_card->getsizeofdata(t_places, x_largest));
			t_size += 2048 + t_places * (sizeof(OXTObjptr) + 16);
			t_card = t_card->next();
		}
		while (t_card != cards);
		t_size += t_most_data;
	}
	if (aclips != NULL)
	{
		OXTAudioClip *t_clip = aclips;
		do
		{
			t_size += t_clip->getsizeofcopy(x_largest);
			t_clip = t_clip->next();
		}
		while (t_clip != aclips);
	}
	if (vclips != NULL)
	{
		OXTVideoClip *t_clip = vclips;
		do
		{
			t_size += t_clip->getsizeofcopy(x_largest);
			t_clip = t_clip->next();
		}
		while (t_clip != vclips);
	}
	return t_size;
}

void OXTStack::compact()
{
	if (editing != NULL)
		stopedit();
	if (controls != NULL)
	{
		OXTControl *cptr = controls;
		do
		{
			cptr->compactdata();
			cptr = cptr->next();
		}
		while (cptr != controls);
	}
	if (substacks != NULL)
	{
		OXTStack *sptr = substacks;
		do
		{
			sptr->compact();
			sptr = sptr->next();
		}
		while (sptr != substacks);
	}
}

OXTStack *OXTStack::findname(Chunk_term type, OXTNameRef p_name)
{ // should do case-sensitive match on filename on UNIX...
	if (type == CT_STACK)
	{
		if (OXTU_matchname(p_name, CT_STACK, getname()))
			return this;
		
		if (!OXTStringIsEmpty(*filename))
		{
			OXTNewAutoNameRef t_filename_name;
			OXTMust(OXTNameCreate(*filename, &t_filename_name));
			if (OXTU_matchname(p_name, CT_STACK, *t_filename_name))
				return this;
		}
	}

	return NULL;
}

void OXTStack::setmark()
{
	state |= CS_MARKED;
}

void OXTStack::clearmark()
{
	state &= ~CS_MARKED;
}

// Whether a control is one of a list of a stack or a group
static bool isinlist(OXTControl *p_control, OXTControl *p_list)
{
	if (p_list == NULL)
		return false;
	OXTControl *t_control = p_list;
	do
	{
		if (t_control == p_control)
			return true;
		t_control = t_control->next();
	}
	while (t_control != p_list);
	return false;
}

void OXTStack::ungroup(OXTGroup *source)
{
	// A handler of the messages about the selection may go to another card, or
	// delete the controls, the group, the card or the stack
	OXTObjectKeeper t_keeper(this);
	t_keeper.keep(source);

	OXTSelectedObjectsClear(true);
	if (isdeleted() || source->isdeleted())
		return;

	// (This saves the layer of the group, for when it gets controls again)
	source->getcontrols();
	if (!curcard->removecontrol(source, False, True))
		return;
	// (A card that the stack is just leaving has it open still, as in startedit())
	while (source->getopened())
		source->close();
	// (A shared group that relayer has put into a group of another card comes out of it)
	if (source->isshared() && getgroupwith(source) != nullptr)
	{
		removecontrol(source);
		appendcontrol(source);
	}
	// (What is in a background that was placed beside the controls of a group that is
	// edited becomes part of that group)
	else if (editing != NULL && isinlist(source, savecontrols))
	{
		static_cast<OXTControl *>(source)->remove(savecontrols);
		appendcontrol(source);
	}

	// The controls that wait for their turn stay with the group. A handler cannot edit
	// it any more (startedit()): it is on no card, and is no group when this is done
	OXTGroup *t_outer = ungrouping;
	ungrouping = source;
	OXTCardHandle t_card = curcard->GetHandle();
	OXTControl *tptr;
	while (!source->isdeleted() && (tptr = source->takefirstcontrol()) != NULL)
	{
		// MW-2013-06-21: [[ Bug 10976 ]] Make sure we uncache the object from the id
		//   cache, otherwise its id will get bumped if it has been accessed via
		//   id before (due to the subsequent check!).
		uncacheobjectbyid(tptr);
		if (getcontrolid(tptr->gettype(), tptr->getid()))
		{
			fprintf(stderr, "ERROR: found duplicate id %d\n", tptr->getid());
			tptr->setid(newid());
		}

		// Among the controls of the stack it comes to the place of the group, and it
		// does so first: there its card, and a handler, look for it
		OXTControl *t_place = source;
		tptr->appendto(t_place);

		if (!t_card)
			t_card = curcard->GetHandle();
		t_card->newcontrol(tptr, False);
		OXTSelectedObjectsAdd(tptr);
		if (isdeleted())
			return;
	}
	ungrouping = t_outer;

	if (!source->isdeleted())
	{
		removecontrol(source);
		source->keepasungrouped();
		source->setparent(this);
	}

	// MW-2011-08-17: [[ Redraw ]] Tell the stack to dirty all of itself.
	dirtyall();
}

#define ECS "This is not the card script, and all changes to this script\n\
will be discarded when you stop editing this background."

void OXTStack::startedit(OXTGroup *group)
{
	if (!opened || group == ungrouping)
		return;

	// A handler of these messages may delete the group or the stack, close the
	// stack, or start to edit a group itself
	OXTObjectKeeper t_keeper(this);
	t_keeper.keep(group);
	stoplooking();
	if (editing != NULL)
		stopedit();
	else
	{
		OXTSelectedObjectsClear(true);
		kunfocus();
	}
	if (isdeleted() || group->isdeleted() || !opened || editing != NULL)
		return;

	// A card that closes while no window has the focus gets focusOut. A handler of
	// that may do any of these things as well, or go to another card, which is then
	// the one to close.
	OXTCard *t_card;
	do
	{
		t_card = curcard;
		t_card->close();
		if (isdeleted() || !opened || editing != NULL)
			return;
		if (group->isdeleted())
		{
			if (curcard == t_card)
				curcard->open();
			return;
		}
	}
	while (curcard != t_card);

	OXTscreen->cancelmessageobject(curcard, NULL);
	// (When the stack is just leaving the card of the group, that is still open: this
	// happens in the last messages about its focus. The controls would stay open after it)
	while (group->getopened())
		group->close();
	group->rejoinstack();
	editing = group;

	// Save the current list of object references and cards
	savecontrols = controls;
	savecard = curcard;
	savecards = cards;

    // MM-2013-02-21: [[ Bug 10620 ]] Uncache the card (of the group) we are editing.
    //   If we don't, any controls pasted whil in edit group mode will be pasted onto
    //   the old card rather than the newly created card we are editing.
	uncacheobjectbyid(savecard);
	
	// Get the object references from the group
	controls = editing->getcontrols();

	// Temporarily clear the group's object list
	editing->setcontrols(NULL);

	// Create a temporary card
	cards = curcard = new (nothrow) OXTCard;

	// Link the card to the parent, give it the same id as the current card and give it a temporary script
	curcard->setparent(this);
	curcard->setid(savecard->getid());
	curcard->setsprop(P_SCRIPT, OXTSTR(ECS));

	// Now add references for each control in the group being edited to the card
	if (controls != NULL)
	{
		OXTControl *cptr = controls;
		do
		{
			curcard->newcontrol(cptr, False);
			cptr = cptr->next();
		}
		while (cptr != controls);
	}

	curcard->open();
	updatecardsize();
	// MW-2011-08-17: [[ Redraw ]] Tell the stack to dirty all of itself.
	dirtyall();
	dirtywindowname();
}

void OXTStack::stopedit()
{
	if (editing == NULL)
		return;

	// A handler of a message that these send may stop the editing itself, as
	// deleting the stack or going to another card does
	OXTObjectKeeper t_keeper(this);
	stoplooking();
	OXTSelectedObjectsClear(true);
	if (editing == NULL)
		return;
	OXTCard *t_card = curcard;
	t_card->close();
	if (editing == NULL)
		return;
	if (curcard != t_card)
	{
		// (A handler has stopped it and begun to edit again. That ends, too, without
		// messages)
		OXTMessagesLocked t_locked;
		curcard->close();
	}

	// The group takes back what is on its card, in the order that it has there. What
	// is not on it any more, as a group that was removed from the card, stays with the
	// stack, as it does when it is removed from any other card.
	OXTControl *t_controls = NULL;
	OXTObjptr *t_refs = curcard->getobjptrs();
	if (t_refs != NULL)
	{
		OXTObjptr *t_ref = t_refs;
		do
		{
			OXTControl *t_control = t_ref->getref();
			// (A shared group can be on it, and in a group or with the other cards)
			if (isinlist(t_control, controls))
			{
				t_control->remove(controls);
				t_control->appendto(t_controls);
			}
			else if (t_control != NULL && t_control->getparent() == curcard)
				t_control->setparent(this);
			t_ref = t_ref->next();
		}
		while (t_ref != t_refs);
	}
	OXTControl *t_others = controls;
	controls = t_controls;
	
	// MW-2007-05-07: [[ Bug 4866 ]] It seems computeminrect can cause the parents of controls to be reset
	//   Swapping these two calls around fixes this crash - although I'm not 100% happy with this.
	//
	editing->computeminrect(False);
	editing->setcontrols(controls);
	controls = savecontrols;
	while (t_others != NULL)
	{
		OXTControl *t_control = t_others->remove(t_others);
		t_control->setparent(this);
		t_control->appendto(controls);
	}
	cards = savecards;
	OXTObject *oldcard = curcard;
	curcard = savecard;
	OXTGroupHandle t_edited = editing->GetHandle();
	editing = NULL;
	
    // MM-2013-02-21: [[ Bug 10620 ]] Remove the card created for the edit from the cache.
	uncacheobjectbyid(oldcard);
	
	// (A stack that closed meanwhile keeps its card closed)
	if (opened)
		curcard->open();
	updatecardsize();
	// MW-2011-08-17: [[ Redraw ]] Tell the stack to dirty all of itself.
	dirtyall();
    oldcard->removereferences();
	oldcard->scheduledelete();
	kfocus();
	dirtywindowname();
	// (A handler of the messages about the focus may delete the group, or leave its card)
	if (t_edited.IsValid() && t_edited->getopened() && gettool(this) == T_POINTER)
		OXTSelectedObjectsAdd(t_edited);
}

void OXTStack::updatemenubar()
{
	// tperry 19-09-2025 [menubar fix on MacOS]
	// Guard against recursive menu updates that can occur on macOS 14 Sonoma, and above
	// when NSWindow becomeKeyWindow triggers focus events during menu reconstruction
	static bool s_updating_menubar = false;
	if (s_updating_menubar)
		return;
	
	if (opened && state & CS_KFOCUSED && !OXTMenusAreLocked())
	{
		s_updating_menubar = true;
		
		if (!hasmenubar() || (state & CS_EDIT_MENUS
			&& mode < WM_PULLDOWN && mode != WM_PALETTE)
			|| (gettool(this) != T_BROWSE && OXTMenusGetDefaultMenubar() != nil))
		{
			OXTMenusSetMenubar(nil);
		}
		
		else
		{
			OXTMenusSetMenubar(OXTObjectCast<OXTGroup>(getobjname(CT_GROUP, (getmenubar()))));
		}
		OXTscreen->updatemenubar(False);
		s_updating_menubar = false;
	}
}

// MW-2011-09-12: [[ MacScroll ]] Compute the scroll as it should be now taking
//   into account the menubar and such.
int32_t OXTStack::getnextscroll(bool p_ignore_opened)
{
#ifdef _MAC_DESKTOP
	OXTControl *mbptr;
	if (!(state & CS_EDIT_MENUS) && hasmenubar()
	        && (mbptr = curcard->getchild(CT_EXPRESSION, OXTNameGetString(getmenubar()), CT_GROUP, CT_UNDEFINED)) != NULL
	        && (p_ignore_opened || mbptr->getopened()) && mbptr->isvisible())
	{
		OXTRectangle r = mbptr->getrect();
		return (r.y + r.height);
	}
#endif
	return 0;
}

// MW-2011-09-12: [[ MacScroll ]] This is called to apply the Mac menu scroll. It
//   causes the stack to be shrunk and the content to be shifted up.
void OXTStack::applyscroll(void)
{
	int32_t t_new_scroll;
	t_new_scroll = getnextscroll(false);
	
	// If the scroll isn't changing, do nothing.
	if (t_new_scroll == m_scroll)
		return;
	
    // dirty the current view
	dirtyall();
    
    // Otherwise, set the scroll back to the unmolested version.
	rect . height += m_scroll;
	
	// Update the scroll value.
	m_scroll = t_new_scroll;
	
	// Update the rect...
	rect . height -= t_new_scroll;
	
	// Make sure window contents reflects the new scroll.
	syncscroll();
	
	// IM-2013-10-11: [[ FullscreenMode ]] Trigger redraw of stack after scroll changes
	dirtyall();
}

// MW-2011-09-12: [[ MacScroll ]] This is called to clear any currently applied
//   Mac menu scroll.
void OXTStack::clearscroll(void)
{
	if (m_scroll == 0)
		return;
	
	// Set the rect back.
	rect . height += m_scroll;

	// Reset the scroll.
	m_scroll = 0;
	
	// Make sure window contents reflects the new scroll.
	syncscroll();
}

void OXTStack::syncscroll(void)
{
    // AL-2014-07-22: [[ Bug 12764 ]] Update the stack viewport after applying menu scroll
    view_setstackviewport(rect);
	// COCOA-TODO: Make sure contained views also scroll (?)

	// IM-2017-05-04: [[ Bug 19327 ]] Notify layers of transform change after scroll sync
	OnViewTransformChanged();
}

void OXTStack::scrollintoview()
{
	OXTControl *cptr = curcard->getkfocused();
	if (cptr != NULL)
	{
		OXTRectangle r = cptr->getrect();
		if (menuy + menuheight > rect.height
		        && r.y + r.height > rect.height - MENU_ARROW_SIZE)
			scrollmenu(OXTU_max(rect.height - menuy - menuheight,
			                   rect.height - MENU_ARROW_SIZE - r.y - r.height), True);
		if (menuy < 0 && r.y < MENU_ARROW_SIZE)
			scrollmenu(OXTU_min(-menuy, MENU_ARROW_SIZE - r.y), True);
	}
}

void OXTStack::scrollmenu(int2 offset, Boolean draw)
{
	OXTRectangle crect;
	OXTControl *cptr = controls;
	do
	{
		crect = cptr->getrect();
		crect.y += offset;
		cptr->setrect(crect);
		cptr = cptr->next();
	}
	while (cptr != controls);
	menuy += offset;

	// MW-2011-08-17: [[ Redraw ]] Tell the stack to dirty all of itself.
	if (draw)
		dirtyall();
}

// OXT-Beyond: whether a menu is dark where clipmenu draws an arrow on it. The
// arrows were black on every menu, and on a dark one they could hardly be
// seen; there they are white now, as a submenu's arrow and the marks of the
// items are (buttondraw.cpp). p_themed says that the theme has drawn what is
// behind the arrow, which only Windows' does, in the colours of the
// appearance (OXTNativeTheme::drawmenubackground). Elsewhere it is the menu's
// own background colour (a pattern counts as light, as before)
static bool OXTStackMenuIsDark(OXTStack *p_menu, OXTContext *p_context, bool p_themed)
{
	if (p_themed)
	{
		OXTSystemAppearance t_appearance;
		OXTscreen -> getsystemappearance(t_appearance);
		return t_appearance == kOXTSystemAppearanceDark;
	}

	OXTColor t_color;
	OXTPatternRef t_pattern = nil;
	int2 t_x, t_y;
	if (!p_menu -> getforecolor(DI_BACK, False, False, t_color, t_pattern, t_x, t_y, p_context -> gettype(), p_menu) || t_pattern != nil)
		return false;

	// Rec. 601 luma, out of 65535
	uint32_t t_luma;
	t_luma = (299 * uint32_t(t_color . red) + 587 * uint32_t(t_color . green) + 114 * uint32_t(t_color . blue)) / 1000;
	return t_luma < 32768;
}

void OXTStack::clipmenu(OXTContext *context, OXTRectangle &crect)
{
	if (!IsNativeWin() && context != NULL)
		{
			draw3d(context, curcard->getrect(), ETCH_RAISED, borderwidth);
			crect = OXTU_clip_rect(crect, DEFAULT_BORDER, DEFAULT_BORDER,
								  rect.width - DEFAULT_BORDER,
								  rect.height - DEFAULT_BORDER);
		}

	OXTPoint p[3];
	if (menuy < 0 && crect.y < MENU_ARROW_SIZE)
	{
		if (crect.height < MENU_ARROW_SIZE - crect.y)
			crect.height = 0;
		else
		{
			crect.height -= MENU_ARROW_SIZE - crect.y;
			crect.y = MENU_ARROW_SIZE;
			if (context != NULL)
			{
				// Blank out the entry bit
				OXTRectangle dirty;
					OXTU_set_rect(dirty, 0, 0, rect.width, MENU_ARROW_SIZE);
				// OXT-Beyond: when the theme has not drawn it, as below. This
				// was the other way round: with a theme that leaves menus to
				// the engine, as Linux's does, nothing was drawn here, and
				// the arrow was black on a black bar
				bool t_themed;
				t_themed = OXTThemeGetCurrent() != nil &&
					OXTThemeGetCurrent() -> drawmenubackground(context, dirty, curcard -> getrect(), false);
				if (!t_themed)
				{
					// TS-2008-01-21 : [[Bug 5566 - Handler menu not standard and blocking other menus ]]

					//if ( OXTThemeGetLook() == LF_WIN95 && OXTThemeGetCurrent() != NULL )
					if ( IsNativeWin() )
						OXTU_set_rect(dirty, DEFAULT_BORDER - 1, DEFAULT_BORDER - 1,
									 rect.width - DEFAULT_BORDER,
									 MENU_ARROW_SIZE - DEFAULT_BORDER); 
					else
						OXTU_set_rect(dirty, DEFAULT_BORDER , DEFAULT_BORDER ,
									 rect.width - ( DEFAULT_BORDER<<1),
									 MENU_ARROW_SIZE - DEFAULT_BORDER); 

		
					setforeground(context, DI_BACK, False, False);
					context->fillrect(dirty);
				}
				
				// Draw the arrow
				context->setforeground(OXTStackMenuIsDark(this, context, t_themed) ? OXTscreen->getwhite() : OXTscreen->getblack());
				context->setfillstyle(FillSolid, nil, 0, 0);
				p[0].x = rect.width >> 1;
				p[1].x = p[0].x + 5;
				p[2].x = p[0].x - 5;
				p[0].y = 4;
				p[1].y = p[2].y = 9;

				context->fillpolygon(p, 3);
			}
		}
	}
	if (menuy + menuheight > rect.height
	        && crect.y + crect.height > rect.height - MENU_ARROW_SIZE)
	{
		if (rect.height - MENU_ARROW_SIZE < crect.y)
			crect.height = 0;
		else
		{
			crect.height = rect.height - MENU_ARROW_SIZE - crect.y;
			if (context != NULL)
			{
				OXTRectangle dirty;
					OXTU_set_rect(dirty, 0, rect.height - MENU_ARROW_SIZE, rect.width, MENU_ARROW_SIZE);
				bool t_themed;
				t_themed = OXTThemeGetCurrent() != nil &&
					OXTThemeGetCurrent() -> drawmenubackground(context, dirty, curcard -> getrect(), false);
				if (!t_themed)
				{
					// TS-2008-01-21 : [[Bug 5566 - Handler menu not standard and blocking other menus ]]
					if (IsNativeWin() )
						OXTU_set_rect(dirty, DEFAULT_BORDER-1, (rect.height - MENU_ARROW_SIZE) + 1,
									 rect.width - DEFAULT_BORDER ,
									 ( MENU_ARROW_SIZE - DEFAULT_BORDER));
					else
						OXTU_set_rect(dirty, DEFAULT_BORDER, rect.height - MENU_ARROW_SIZE,
									 rect.width - ( DEFAULT_BORDER << 1),
									 ( MENU_ARROW_SIZE - DEFAULT_BORDER));

					setforeground(context, DI_BACK, False, False);
					context->fillrect(dirty);
				}
				
				context->setforeground(OXTStackMenuIsDark(this, context, t_themed) ? OXTscreen->getwhite() : OXTscreen->getblack());
				context->setfillstyle(FillSolid, nil, 0, 0);
				p[0].x = rect.width >> 1;
				p[1].x = p[0].x + 5;
				p[2].x = p[0].x - 5;
				p[0].y = rect.height - 4;
				p[1].y = p[2].y = rect.height - 9;
				context->fillpolygon(p, 3);
			}
		}
	}
}

OXTObject *OXTStack::getAV(Chunk_term etype, OXTStringRef s, Chunk_term otype)
{
	uint2 num = 0;

	switch (etype)
	{
	case CT_FIRST:
	case CT_SECOND:
	case CT_THIRD:
	case CT_FOURTH:
	case CT_FIFTH:
	case CT_SIXTH:
	case CT_SEVENTH:
	case CT_EIGHTH:
	case CT_NINTH:
	case CT_TENTH:
		num = etype - CT_FIRST;
		break;
	case CT_LAST:
	case CT_MIDDLE:
	case CT_ANY:
		count(otype, CT_UNDEFINED, NULL, num);
		switch (etype)
		{
		case CT_LAST:
			num--;
			break;
		case CT_MIDDLE:
			num >>= 1;
			break;
		case CT_ANY:
			num = OXTU_any(num);
			break;
		default:
			break;
		}
		break;
	case CT_ID:
		uint4 inid;
		if (OXTU_stoui4(s, inid))
			return getAVid(otype, inid);
		return NULL;
	case CT_EXPRESSION:
		if (!OXTU_stoui2(s, num))
		{
			OXTNewAutoNameRef t_name;
			if (!OXTNameCreate(s, &t_name))
			{
				OXTNoMemoryTellScript();
				return NULL;
			}
			OXTObject* t_object;
			if (getAVname(otype, *t_name, t_object))
				return t_object;
			else
				return NULL;
		}
		if (num < 1)
			return NULL;
		num--;
		break;
	default:
		return NULL;
	}
	OXTObject *objs;
	if (otype == CT_AUDIO_CLIP)
		objs = aclips;
	else
		objs = vclips;

	if (objs == NULL)
		return NULL;
	OXTObject *tobj = objs;
	while (num--)
	{
		tobj = tobj->next();
		if (tobj == objs)
			return NULL;
	}
	return tobj;
}

OXTCard *OXTStack::getchildbyid(uinteger_t p_id)
{
    if (cards == NULL)
	{
		curcard = cards = OXTTemplatesGetCard()->clone(False, False);
		cards->setparent(this);
	}
    
    // OK-2007-04-09 : Allow cards to be found by ID when in edit group mode.
    OXTCard *cptr;
    if (editing != nil && savecards != nil)
        cptr = savecards;
    else
        cptr = cards;
    
    OXTCard *found = nil;

    // OK-2008-06-27: <Bug where looking up a card by id when in edit group mode could cause an infinite loop>
    OXTCard *t_cards = cptr;
    
    // OK-2007-04-09 : Allow cards to be found by ID when in edit group mode.
    if (editing == nil)
        found = curcard -> findid(CT_CARD, p_id, True);
    
    if (found == nil)
    {
        do
        {
            found = cptr->findid(CT_CARD, p_id, True);
            if (found != nil
                && found->countme(backgroundid, (state & CS_MARKED) != 0))
                break;
            cptr = cptr->next();
        }
        while (cptr != t_cards);
    }
    
    return found;
}

OXTCard *OXTStack::getchildbyname(OXTNameRef p_name)
{
    if (cards == NULL)
	{
		curcard = cards = OXTTemplatesGetCard()->clone(False, False);
		cards->setparent(this);
	}
    
    OXTCard *cptr, *cptr_sentinal;
    if (editing != NULL && savecards != NULL)
    {
        cptr_sentinal = cptr = savecards;
    }
    else
    {
        cptr_sentinal = cptr = cards;
    }
    
    uint2 t_num = 0;
    if (OXTU_stoui2(OXTNameGetString(p_name), t_num))
    {
        if (t_num < 1)
            return nil;
        t_num--;
        
        do
        {
            if (cptr->countme(backgroundid, (state & CS_MARKED) != 0) && t_num-- == 0)
                return cptr;
            cptr = cptr->next();
        }
        while (cptr != cptr_sentinal);
        return nil;
    }
    OXTCard *found = nil;
    do
    {
        found = cptr->findname(CT_CARD, p_name);
        if (found != nil && found->countme(backgroundid, (state & CS_MARKED) != 0))
            break;
        
        cptr = cptr->next();
    }
    while (cptr != cptr_sentinal);
    
    return found;
}

OXTGroup *OXTStack::getbackground(Chunk_term etype, OXTStringRef p_string,
                                Chunk_term otype)
{
	if (otype != CT_GROUP)
		return NULL;

	OXTControl *cptr;
	if (editing != NULL)
		cptr = savecontrols;
	else
		cptr = controls;
	OXTControl *startcptr = cptr;
	if (cptr == NULL)
		return NULL;

	uint2 num = 0;
	switch (etype)
	{
	case CT_ID:
		uint4 inid;
		if (OXTU_stoui4(p_string, inid))
			do
			{
				OXTControl *found = cptr->findid(otype, inid, True);
				if (found != NULL)
					return (OXTGroup *)found;
				cptr = cptr->next();
			}
			while (cptr != startcptr);
		return NULL;
	case CT_EXPRESSION:
		if (OXTU_stoui2(p_string, num))
		{
			if (num < 1)
				return NULL;
			num--;
			break;
		}
		else
		{
			OXTNewAutoNameRef t_name;
			if (!OXTNameCreate(p_string, &t_name))
			{
				OXTNoMemoryTellScript();
				return NULL;
			}
			do
			{
				OXTControl *found = cptr->findname(otype, *t_name);
				if (found != NULL)
					return (OXTGroup *)found;
				cptr = cptr->next();
			}
			while (cptr != startcptr);

			return NULL;
		}
	default:
		return getbackgroundbyordinal(etype);
	}
	do
	{
		OXTControl *foundobj = cptr->findnum(otype, num);
		if (foundobj != NULL)
			return (OXTGroup *)foundobj;
		cptr = cptr->next();
	}
	while (cptr != startcptr);
	return NULL;
}

OXTGroup *OXTStack::getbackgroundbyordinal(Chunk_term p_ordinal)
{
	if (p_ordinal == CT_THIS && editing != NULL)
		return editing;

	if (p_ordinal == CT_THIS || p_ordinal == CT_NEXT || p_ordinal == CT_PREV)
	{
		// OXT-Beyond: a stack with no card (the templateStack) has no background
		//   on it, so no next or previous one either, and nor has a card with
		//   none (this went on from no card or no group, and the engine crashed)
		if (curcard == nil)
			return NULL;
		OXTGroup *gptr = (OXTGroup *)curcard->getchild(CT_FIRST, kOXTEmptyString, CT_GROUP, CT_BACKGROUND);
		if (gptr == NULL || p_ordinal == CT_THIS)
			return gptr;
		do
			gptr = p_ordinal == CT_NEXT ? gptr->next() : gptr->prev();
		while (gptr->gettype() != CT_GROUP);
		return gptr;
	}

	OXTControl *startcptr = editing != NULL ? savecontrols : controls;
	if (startcptr == NULL)
		return NULL;

	// OXT-Beyond: any other is the background with that number, as "the number
	//   of backgrounds" counts them. It was worked out, and then not looked for,
	//   so there was no first, second, last, middle or any background.
	uint2 num = 0;
	OXTControl *cptr = startcptr;
	do
	{
		if (cptr->gettype() == CT_GROUP)
			num++;
		cptr = cptr->next();
	}
	while (cptr != startcptr);
	if (num == 0)
		return NULL;

	switch (p_ordinal)
	{
	case CT_LAST:
		num--;
		break;
	case CT_MIDDLE:
		num >>= 1;
		break;
	case CT_ANY:
		num = OXTU_any(num);
		break;
	default:
		if (p_ordinal < CT_FIRST || p_ordinal > CT_TENTH)
			return NULL;
		num = p_ordinal - CT_FIRST;
		break;
	}

	do
	{
		OXTControl *foundobj = cptr->findnum(CT_GROUP, num);
		if (foundobj != NULL)
			return (OXTGroup *)foundobj;
		cptr = cptr->next();
	}
	while (cptr != startcptr);
	return NULL;
}

OXTGroup *OXTStack::getbackgroundbyid(uinteger_t p_id)
{
	OXTControl *cptr;
	if (editing != NULL)
		cptr = savecontrols;
	else
		cptr = controls;
	OXTControl *startcptr = cptr;
	if (cptr == NULL)
		return NULL;
    do
    {
        OXTControl *found = cptr->findid(CT_GROUP, p_id, True);
        if (found != NULL)
            return (OXTGroup *)found;
        cptr = cptr->next();
    }
    while (cptr != startcptr);
    return NULL;
}

OXTGroup *OXTStack::getbackgroundbyname(OXTNameRef p_name)
{
	OXTControl *cptr;
	if (editing != nil)
		cptr = savecontrols;
	else
		cptr = controls;
	OXTControl *startcptr = cptr;
	if (cptr == nil)
		return nil;
    
    uint2 t_num = 0;
    if (OXTU_stoui2(OXTNameGetString(p_name), t_num))
    {
        if (t_num < 1)
            return nil;
        t_num--;
        
        do
        {
            OXTControl *foundobj = cptr->findnum(CT_GROUP, t_num);
            if (foundobj != nil)
                return (OXTGroup *)foundobj;
            cptr = cptr->next();
        }
        while (cptr != startcptr);
        return nil;
    }
    
    do
    {
        OXTControl *found = cptr->findname(CT_GROUP, p_name);
        if (found != nil)
            return (OXTGroup *)found;
        cptr = cptr->next();
    }
    while (cptr != startcptr);
    return nil;
}

void OXTStack::setwindowname()
{
	if (!opened || isunnamed() || !haswindow())
		return;

	OXTStringRef tptr;
	if (OXTStringIsEmpty(*title))
		tptr = OXTNameGetString(getname());
	else
		tptr = *title;

	bool t_is_made = true;
	OXTAutoStringRef newname;
	if (editing != NULL)
	{
		OXTAutoValueRef bgname;
		t_is_made = editing->names(P_SHORT_NAME, &bgname) &&
			OXTStringFormat(&newname, "%@ (%s \"%@\")", tptr, OXTbackgroundstring, *bgname);
	}
	else
	{
		if (OXTStringIsEmpty(*title) && mode == WM_TOP_LEVEL && OXTdispatcher->cut(True))
		{
			if ((cards->next()) == cards)
				t_is_made = OXTStringFormat(&newname, "%@ *", tptr);
			else
			{
				uint2 num;
				count(CT_CARD, CT_UNDEFINED, curcard, num);
				t_is_made = OXTStringFormat(&newname, "%@ (%d) *", tptr, num);
			}
		}
		else
			if (OXTStringIsEmpty(*title) && mode == WM_TOP_LEVEL_LOCKED
			        && cards->next() != cards)
			{
				uint2 num;
				count(CT_CARD, CT_UNDEFINED, curcard, num);
				t_is_made = OXTStringFormat(&newname, "%@ (%d)", tptr, num);
			}
			else
				newname = tptr;
	}
	// (The window keeps the title that it has. This is tried again the next time it is drawn.)
	if (!t_is_made)
		return;
	
	if (!OXTStringIsEqualTo(*newname, *titlestring, kOXTStringOptionCompareExact))
	{
		titlestring . Reset(*newname);
		m_window->SetTitle(*titlestring);
	}
	
	state &= ~CS_TITLE_CHANGED;
}

void OXTStack::reopenwindow()
{
	// PM-2016-02-09: [[ Bug 16889 ]] Exit if window is NULL
	if (!haswindow())
		return;

	stop_externals();

	// MW-2006-05-23: Only close and open the window if it is visible
	if (getflag(F_VISIBLE))
		m_window->Close();

	destroywindow();
	titlestring . Reset(kOXTEmptyString);
	if (getstyleint(flags) != 0)
		mode = (Window_mode)(getstyleint(flags) + WM_TOP_LEVEL_LOCKED);

	// IM-2014-05-27: [[ Bug 12321 ]] Updating the view transform here after changing the fullscreen
	// allows the stack rect to be correctly restored in sync with the window reopening
	view_update_transform();

	// IM-2014-05-27: [[ Bug 12321 ]] Move font purging here to avoid second redraw after fullscreen change
	if (m_purge_fonts)
	{
		purgefonts();
		m_purge_fonts = false;
	}

	// MW-2011-08-18: [[ Redraw ]] Use global screen lock
	OXTRedrawLockScreen();
	createwindow();
	m_window->UpdateStyle();
	
	// IM-2014-01-16: [[ StackScale ]] Call configure to update the stack rect after fullscreen change
	configure(True);
	
	OXTRedrawUnlockScreen();

	dirtywindowname();

	if (getflag(F_VISIBLE))
		openwindow(mode >= WM_PULLDOWN);
}

// What the stack's window is made with has changed: it gets another one, now
// or, when the stack is closed, as it opens. A closed stack keeps its window,
// and that one had what it was made with when the stack opened again
void OXTStack::remakewindow()
{
	if (opened)
		reopenwindow();
	else if (haswindow())
	{
		stop_externals();
		destroywindow();
		titlestring . Reset(kOXTEmptyString);
	}
}

// Brings what comes up at p_place (a menu, a popup, a tooltip) to the screen of that place,
// where the most of it would be on another
static void bring_to_display_of(const OXTRectangle& p_place, OXTRectangle& x_rect)
{
	OXTDisplay t_display, t_other;
	if (!OXTscreen -> getnearestdisplay(p_place, t_display) ||
		!OXTscreen -> getnearestdisplay(x_rect, t_other) || t_other . index == t_display . index)
		return;

	const OXTRectangle& t_room = t_display . workarea;
	x_rect . x = OXTU_max(t_room . x, OXTU_min(x_rect . x, t_room . x + t_room . width - x_rect . width));
	x_rect . y = OXTU_max(t_room . y, OXTU_min(x_rect . y, t_room . y + t_room . height - x_rect . height));
}

// The mode that it opens in, where p_mode is asked for
Window_mode OXTStack::getmodetoopen(Window_mode p_mode)
{
	if (p_mode == WM_LAST)
    {
		if (opened)
			p_mode = mode;
		else
        {
			if (getstyleint(flags) == 0)
				p_mode = WM_TOP_LEVEL;
			else
				p_mode = (Window_mode)(getstyleint(flags) + WM_TOP_LEVEL_LOCKED);
        }
    }
	if (p_mode == WM_TOP_LEVEL
	        && (flags & F_CANT_MODIFY || m_is_ide_stack || !OXTdispatcher->cut(True)))
		return WM_TOP_LEVEL_LOCKED;
	return p_mode;
}

// It is open already, as what is asked for: it comes to the front
void OXTStack::bringtofront(void)
{
	bool t_topped;
	t_topped = false;

	// MW-2011-08-18: [[ Redraw ]] Update to use redraw.
	if (state & CS_ICONIC)
	{
		m_window->Uniconify();
		state &= ~CS_ICONIC;
	}
	else if (!(state & CS_LOCK_SCREEN) && !OXTRedrawIsScreenLocked())
	{
		// MW-2008-03-27: [[ Bug 3880 ]] Make sure we move the window to the top of the stack
		//   list to before raising windows.
		t_topped = true;
		OXTOpenStacksTop(this);
		m_window->Raise();
		if (mode < WM_PULLDOWN && mode != WM_PALETTE)
			kfocusset(NULL);
	}
	else
	{
		state |= CS_NEED_RESIZE;
		OXTRedrawScheduleUpdateForStack(this);
	}
	if (!t_topped)
		OXTOpenStacksTop(this);
	if (flags & F_DYNAMIC_PATHS)
		OXTMessagePathSetDynamicCard(curcard);
}

#ifdef _MAC_DESKTOP
// MW-2008-02-28: [[ Bug 4614 ]] Ensure that sheeting inside a not yet visible window causes
//   it to be displayed as modal.
// MW-2008-03-03: [[ Bug 5985 ]] Crash when using 'sheet' command. It seems that 'go' is not
//   doing appropriate parent window computations, so we repeat them here for OS X.
// MW-2008-03-18: [[ Bug 6134 ]] Move this to here otherwise we get distinct oddness when
//   switching cards in sheet stacks.
static bool OXTStackCanOpenAsSheet(OXTStack *&x_parent)
{
	if (x_parent == NULL)
	{
		if (OXTDefaultStackGet() -> getwindow() != NULL)
			x_parent = OXTDefaultStackGet();
		else if (OXTTopStackGet() != NULL && OXTTopStackGet() -> getwindow() != NULL)
			x_parent = OXTTopStackGet();
	}

	extern bool OXTPlatformIsWindowVisible(OXTPlatformWindowRef window);
	return x_parent != NULL && x_parent -> getwindow() != NULL && OXTPlatformIsWindowVisible(x_parent -> getwindow());
}
#endif

// It is open in that mode from now on, with a window of its own
void OXTStack::openas(Window_mode p_mode, OXTStack *&x_parent, Window_position p_position, Object_pos p_alignment)
{
	// (A stack that opens in another way gets another window)
	if (p_mode != mode || x_parent != NULL)
		m_view_keeps_window = false;

	if ((p_mode != mode || x_parent != NULL) && haswindow())
	{
		stop_externals();
		destroywindow();
		titlestring . Reset(kOXTEmptyString);
	}
	mode = p_mode;
	wposition = p_position;
	walignment = p_alignment;
	// IM-2014-07-23: [[ Bug 12930 ]] We can now get & set the parent stack directly
	if (x_parent == NULL)
		x_parent = getparentstack();
	else
		setparentstack(x_parent);
	
	// IM-2014-01-16: [[ StackScale ]] Ensure view has the current stack rect
	// If we have a window then set the viewport after opening to cover lockscreen
    bool t_had_window = haswindow();
	if (!t_had_window)
    {
        view_setstackviewport(rect);
		createwindow();
    }

	if (substacks != NULL)
		opened++;
	else
	{
		OXTObject::open();
	}
    
    if (t_had_window)
    {
        view_setstackviewport(rect);
    }
}

// A drawer, where the system has none of its own, stands at a side of the window that it is for
void OXTStack::placedrawer(const OXTRectangle& rel, OXTStack *parentptr)
{
	if (kOXTThemeIsAqua || !parentptr)
		return;

	Object_pos wpx = OP_CENTER;
	Object_pos wpy = OP_MIDDLE;
	OXTRectangle trect = rel;
	switch (wposition)
	{
	case WP_PARENTRIGHT:
		rect.height = OXTU_min(parentptr->getrect().height,rect.height);
		wpx = OP_RIGHT;
		trect.width += 18;
		break;
	case WP_PARENTTOP:
		rect.width = OXTU_min(parentptr->getrect().width,rect.width);
		wpy = OP_TOP;
		trect.y -= 25;
		break;
	case WP_PARENTBOTTOM:
		rect.width = OXTU_min(parentptr->getrect().width,rect.width);
		wpy = OP_BOTTOM;
		trect.height += 25;
		break;
	case WP_PARENTLEFT:
	default:
		rect.height = OXTU_min(parentptr->getrect().height, rect.height);
		trect.x -= 18;
		wpx = OP_LEFT;
		break;
	}
	positionrel(trect, wpx , wpy);
}

// Below what it is for, or above it when there is no room below
void OXTStack::placemenu(const OXTRectangle& rel, const OXTRectangle& p_place)
{
	// MW-2010-09-28: [[ Bug 8585 ]] Make sure we use the 'workarea' of the display. This ensures
	//   tooltips place nice with the taskbar and other furniture.
	// OXT-Beyond: an engine without windows (-ui, the server) has no screen
	//   to keep a menu on, and it ended here and below. There is room then.
	OXTDisplay t_display;
	OXTRectangle t_workarea;
	t_workarea = OXTscreen -> getnearestdisplay(p_place, t_display) ? t_display . workarea : OXTRectangleMake(0, 0, INT16_MAX, INT16_MAX);
	if (rel.y + rel.height + rect.height > t_workarea . y + t_workarea . height - MENU_SPACE
	        && rel.y - rect.height > t_workarea . y + MENU_SPACE)
		positionrel(rel, OP_ALIGN_LEFT, OP_TOP);
	else
		positionrel(rel, OP_ALIGN_LEFT, OP_BOTTOM);
}

// At the mouse, or where the script wants it. r_place is the point
void OXTStack::placepopup(const OXTRectangle& rel, Window_position wpos, OXTRectangle& r_place)
{
    if (wpos == WP_ASRECT)
    {
        rect = rel;
        OXTU_set_rect(r_place, rel.x, rel.y, 1, 1);
    }
    else
    {
        OXTRectangle trect;
        if (OXTInputGetMouseStack() == nil)
            OXTscreen->querymouse(trect.x, trect.y);
        else
        {
            //WEBREV
            // IM-2013-10-09: [[ FullscreenMode ]] Reimplement using OXTStack::stacktogloballoc
            OXTPoint t_globalloc;
            t_globalloc = OXTInputGetMouseStack()->stacktogloballoc(OXTPointMake(OXTInputGetMouseX(), OXTInputGetMouseY()));

            trect.x = t_globalloc.x;
            trect.y = t_globalloc.y;
        }
        trect.width = trect.height = 1;
        positionrel(trect, OP_ALIGN_LEFT, OP_ALIGN_TOP);
        r_place = trect;
    }
}

// Where it opens for what is at rel. x_place is where a menu, a popup or a tooltip is asked for
void OXTStack::placeforopening(const OXTRectangle& rel, OXTStack *parentptr, Window_position wpos, OXTRectangle& x_place)
{
	OXTRectangle trect;
	switch (mode)
	{
	case WM_TOP_LEVEL:
	case WM_TOP_LEVEL_LOCKED:
		OXTDefaultStackSetForLater(this);
	case WM_MODELESS:
	case WM_PALETTE:
		break;
	case WM_MODAL:
	case WM_SHEET:
		positionrel(rel, OP_CENTER, OP_MIDDLE);
		break;
	case WM_DRAWER:
		placedrawer(rel, parentptr);
		break;
	case WM_OPTION:
		if (OXTThemeGetLook() != LF_WIN95)
		{
			trect = rel;
			trect.y -= lasty - (trect.height >> 1);
			positionrel(trect, OP_CENTER, OP_ALIGN_TOP);
			break;
		}
		[[fallthrough]];

	case WM_COMBO:
	case WM_PULLDOWN:
	case WM_TOOLTIP:
		placemenu(rel, x_place);
		break;
	case WM_POPUP:
		placepopup(rel, wpos, x_place);
		break;
	case WM_CASCADE:
		trect = rel;
		trect.x -= DEFAULT_BORDER << 1;
		trect.y -= DEFAULT_BORDER << 1;
		positionrel(trect, OP_RIGHT, OP_ALIGN_TOP);
		break;
	case WM_LICENSE:
		positionrel(rel, OP_CENTER, OP_MIDDLE);
		break;
	default:
		break;
	}
}

// Keeps a menu on its screen: one that is too long begins at the top of it, or ends at its bottom,
// and is then drawn back to the side of what it is for. rel is that, p_placed where the menu was
// put, and p_rect where it was to go before the screen moved it
void OXTStack::keepmenuonscreen(const OXTRectangle& rel, const OXTRectangle& p_place, const OXTRectangle& p_placed, const OXTRectangle& p_rect)
{
	// MW-2014-03-12: [[ Bug 11914 ]] Only fiddle with scrolling and such
	//   if this is an engine menu.
	if (m_is_menu && menuheight == 0)
		menuheight = p_rect.height ;

	// TS-2008-01-21 : [[Bug 5566 - Handler menu not standard and blocking other menus ]]
	// Find the middle of the menu (in absolute screen co-ords)
	bool t_fullscreen_menu ;
	t_fullscreen_menu = false ;

	// (A handler of the messages above may have taken it to another screen)
	OXTRectangle t_nearest = p_place;
	if (!OXTU_equal_rect(rect, p_placed))
		OXTU_set_rect(t_nearest, rect . x + rect . width / 2, rect . y + rect . height / 2, 1, 1);

	OXTDisplay t_display;
	OXTRectangle t_workarea;
	t_workarea = OXTscreen -> getnearestdisplay(t_nearest, t_display) ? t_display . workarea : OXTRectangleMake(0, 0, INT16_MAX, INT16_MAX);
	
	// Make sure that we are not starting our menu off the top of the screen.
	if (rect . y < t_workarea . y + MENU_SPACE)
		rect . y = t_workarea . y + MENU_SPACE;

	// Make sure that the length of the menu does not make it drop of the bottom of the screen.
	if (rect . y + rect . height > t_workarea . y + t_workarea . height - MENU_SPACE)
	{
		t_fullscreen_menu = true ;
		if (rect . height > t_workarea . height - ( 2 * MENU_SPACE) )
		{
			rect . y = t_workarea . y + MENU_SPACE ;
			rect . height = ( t_workarea . height - ( 2 * MENU_SPACE) ) ;
		}
		else
		{
			rect . y = t_workarea . y + t_workarea . height - MENU_SPACE - rect . height ;
		}
	}
	
	// MW-2014-03-12: [[ Bug 11914 ]] Constrain the popup menu appropriately horizontally.
	if (rect . x < t_workarea . x + MENU_SPACE)
		rect . x = t_workarea . x + MENU_SPACE;
	if (rect . x + rect . width > t_workarea . x + t_workarea . width - MENU_SPACE)
		rect . x = t_workarea . x + t_workarea . width - rect . width - MENU_SPACE;

	// Get the middle point (Y) of the work area.
	int t_screen_mid_y ;
	t_screen_mid_y = ( t_workarea . height / 2 ) + t_workarea . y ;

	bool t_menu_downwards = ( rel.y < t_screen_mid_y ) ;

	// TS-2008-01-21 : [[Bug 5566 - Handler menu not standard and blocking other menus ]]
	// If the rel.y (i.e. the "originator" object is less than the center of the screen then we are above
	// the mid-point, so we will drop downwards, Else we will pop upwards.

	if ( t_fullscreen_menu && mode != WM_POPUP)
	{
		// Our "bound" contol is above the workarea mid point so we will be dropping down
		if ( t_menu_downwards )
		{
			int t_adjust_y ;
			t_adjust_y = ( rel.y + rel.height ) - rect.y;
			rect.y += t_adjust_y ;//- MENU_SPACE;
			rect.height -= t_adjust_y ;//+ ( 2*MENU_SPACE);
		}

		// Our "bound" control is below the workarea mid point so we will be pop-ing our menu upwards.
		else
		{
			int t_adjust_y ;
			t_adjust_y = ((rect.y + rect.height) - rel.y) ;
			rect.y -= t_adjust_y ;
			if ( rect.y < t_workarea.y + MENU_SPACE ) 
			{
				rect.y = t_workarea . y + MENU_SPACE ;
				rect.height = rel.y ;
			}
		}
	}

	if (m_is_menu)
		minheight = maxheight = rect.height;

	if (mode == WM_CASCADE && rect.x != p_rect.x)
		placecascadeonleft(rel, t_workarea);

	// TS-2008-01-21 : [[Bug 5566 - Handler menu not standard and blocking other menus ]]
	// Just do a little more adjusting for Full Screen Menus that are cascaded.
	// We need to pull the Y co-ord up again to be level (a little above in fact) of
	// the control we are bound to.
	if (( mode == WM_CASCADE ) && t_fullscreen_menu )
    {
		if ( t_menu_downwards )
			rect.y = ( rel.y - 2) ;
		else
		{
			// MW-2008-03-27: [[ Bug 6219 ]] Previously this was rect.height += ..., but I
			//   think this is a typo - we are just moving the menu, so we should just
			//   adjust the y-coord.
			rect.y += rel.height + 2 ;
		}
    }
}

// The screen has no room for it on the right of its menu
void OXTStack::placecascadeonleft(const OXTRectangle& rel, const OXTRectangle& p_workarea)
{
	// OXT-Beyond: where the screen kept it, overlapping its parent
	int2 t_kept_x = rect.x;
	OXTRectangle trect = rel;
	trect.x += DEFAULT_BORDER << 1;
	trect.y -= DEFAULT_BORDER << 1;
	const int2 oldy = rect.y;
	positionrel(trect, OP_LEFT, OP_ALIGN_TOP);
	rect.y = oldy;

	// OXT-Beyond: a cascade with no room on the right of its menu
	// opens on the left of it, but on a narrow screen (a phone's
	// browser, in portrait) there is no room there either, and it
	// opened off the left edge, out of reach. It stays where the
	// screen kept it instead, over its menu's right side. Where it
	// fits on the left, it opens there as before.
	if (rect.x < p_workarea.x + MENU_SPACE)
		rect.x = t_kept_x;
}

// Tells its card, and what is on it, that they open (p_before), or that they are open. False when
// that gives an error, or takes the stack to another card: the rest is not told then
bool OXTStack::sendopenmessages(OXTCard *p_card, bool p_before)
{
	// MW-2008-10-31: [[ ParentScripts ]] Send preOpenControl appropriately
	return curcard->message(p_before ? OXTM_preopen_stack : OXTM_open_stack) != ES_ERROR
	       && curcard == p_card
	       && curcard -> openbackgrounds(p_before, NULL) != ES_ERROR
	       && curcard == p_card
	       && curcard->message(p_before ? OXTM_preopen_card : OXTM_open_card) != ES_ERROR
	       && curcard == p_card
	       && curcard -> opencontrols(p_before) != ES_ERROR
	       && curcard == p_card;
}

// A dialog: the script that opened it goes on once it is closed
Exec_stat OXTStack::waitwhilemodal(void)
{
	Exec_stat t_stat = ES_NORMAL;
	while (opened &&
           (mode == WM_MODAL || mode == WM_SHEET) &&
           !OXTEngineIsQuitting() &&
           !OXTEngineAreScriptsAborted())
	{
		OXTU_resetprops(True);
		// MW-2011-09-08: [[ Redraw ]] Make sure we flush any updates.
		OXTRedrawUpdateScreen();
		OXTscreen->siguser();
		if (OXTscreen->wait(REFRESH_INTERVAL, True, True))
        {
            OXTeerror->add(EE_WAIT_ABORT, 0, 0);
            t_stat = ES_ERROR;
            break;
        }
	}
	if (OXTEngineIsQuitting())
		OXTEngineEndAbort();

    // If there was no error, make sure the mode is reset to closed so
    // it can be reopened. Otherwise, do the equivalent of 'close this
    // stack'.
    if (t_stat != ES_ERROR)
    {
        mode = WM_CLOSED;
    }
    else
    {
        close();
        checkdestroy();
	}
	return t_stat;
}

Exec_stat OXTStack::openrect(const OXTRectangle &rel, Window_mode wm, OXTStack *parentptr, Window_position wpos,  Object_pos walign)
{
	if (state & (CS_IGNORE_CLOSE | CS_NO_FOCUS | CS_DELETE_STACK))
		return ES_NORMAL;
    
	// A handler of the messages below may delete the stack: it closes that way,
	// and there is nothing to open any more. That is no error
	OXTObjectKeeper t_keeper(this);

    OXTClosedStacksRemove(this);
	wm = getmodetoopen(wm);

	bool oldlock = OXTMessagesAreLocked();
	bool reopening = false;
	
	// MW-2005-07-18: If this stack has substacks that have been opened, then it is marked as open even though
	//   it might not be.
	if (opened)
	{
		if (wm == mode && parentptr == NULL)
		{
			bringtofront();
			return ES_NORMAL;
		}
		else
		{
			reopening = true;
			OXTMessagesSetLocked(true);
			close();
		}
	}
	
#ifdef _MAC_DESKTOP
	if (wm == WM_SHEET && !OXTStackCanOpenAsSheet(parentptr))
		wm = WM_MODAL;
#endif

	openas(wm, parentptr, wpos, walign);

	// Where a menu, a popup or a tooltip is asked for
	OXTRectangle t_place;
	OXTU_set_rect(t_place, rel . x + rel . width / 2, rel . y + rel . height / 2, 1, 1);
	placeforopening(rel, parentptr, wpos, t_place);

	if (cards == NULL)
	{
		cards = OXTTemplatesGetCard()->clone(False, False);
		cards->setparent(this);
	}
	
	if (curcard == NULL)
		curcard = cards;
	
	// MW-2011-08-18: [[ Redraw ]] Update to use redraw.
	OXTRedrawLockScreen();
	m_window->UpdateStyle();
	OXTOpenStacksAdd(this);
	
	curcard->open();
	m_own_card = nil;
	
	// MW-2011-09-12: [[ MacScroll / Bug 5268 ]] Make sure the scroll of the stack
	//   reflects what it should be taking into account menu settings.
	applyscroll();
	updatecardsize();
	
	OXTCard *startcard = curcard;

	// IM-2014-09-23: [[ Bug 13349 ]] Store the lockscreen state to restore once the rest of the state is saved.
	uint16_t t_lock_screen;
	OXTRedrawSaveLockScreen(t_lock_screen);
	
	// MW-2011-08-18: [[ Redraw ]] Make sure we don't save our lock.
	OXTRedrawUnlockScreen();
	OXTSaveprops sp;
	OXTU_saveprops(sp);
	
	OXTRedrawRestoreLockScreen(t_lock_screen);

	if (mode >= WM_MODELESS)
	{
		// IM-2014-09-23: [[ Bug 13349 ]] Restore lockscreen with other props.
		OXTU_resetprops(True);
		OXTRedrawRestoreLockScreen(t_lock_screen);
	}
	const OXTRectangle t_asked = rect;
	
	// "bind" the stack's rect... Or in other words, make sure its within the 
	// screens (well viewports) working area.
	if (!(flags & F_FORMAT_FOR_PRINTING) && !(state & CS_BEEN_MOVED))
	{
		if ((mode >= WM_PULLDOWN && mode <= WM_COMBO) || mode == WM_TOOLTIP)
			bring_to_display_of(t_place, rect);
		OXTscreen->boundrect(rect, (!(flags & F_DECORATIONS) || decorations & WD_TITLE), mode, getflag(F_RESIZABLE));
	}
	const OXTRectangle t_as_placed = rect;
	
	state |= CS_NO_FOCUS;
	if (flags & F_DYNAMIC_PATHS)
		OXTMessagePathSetDynamicCard(curcard);
    
#ifdef FEATURE_PLATFORM_PLAYER
    // PM-2014-10-13: [[ Bug 13569 ]] Detach all players before any messages are sent
    OXTPlayer::DetachPlayers(curcard -> getstack());
#endif
		
	if (!sendopenmessages(startcard, true) && curcard == startcard)
	{
		if (isdeleted())
		{
			OXTRedrawUnlockScreen();
			return ES_ERROR;
		}

		// MW-2011-08-17: [[ Redraw ]] Now using global screen lock and tell the stack to dirty all of itself.
		setgeom();
		state &= ~(CS_LOCK_SCREEN | CS_KFOCUSED | CS_NO_FOCUS);
		dirtyall();
		OXTRedrawUnlockScreen();
		openwindow(mode >= WM_PULLDOWN);
		return ES_ERROR;
	}

	// What was changed above for the scripts and the stack's messages, as it was
	auto t_restore = [&](bool p_with_props)
	{
		if (p_with_props)
		{
			// IM-2014-09-23: [[ Bug 13349 ]] Restore lockscreen with other props.
			OXTU_restoreprops(sp);
			OXTRedrawRestoreLockScreen(t_lock_screen);
			OXTRedrawUnlockScreen();
		}
		if (reopening)
			OXTMessagesSetLocked(oldlock);
	};

	if (isdeleted())
	{
		OXTRedrawUnlockScreen();
		t_restore(mode >= WM_MODELESS);
		return ES_NORMAL;
	}

#ifdef FEATURE_PLATFORM_PLAYER
    // PM-2014-10-13: [[ Bug 13569 ]] after any messages are sent, attach all players previously detached
    OXTPlayer::AttachPlayers(curcard -> getstack());
#endif
	if (mode == WM_PULLDOWN || mode == WM_POPUP || mode == WM_CASCADE || (mode == WM_OPTION && OXTThemeGetLook() != LF_WIN95))
		keepmenuonscreen(rel, t_place, t_as_placed, t_asked);

	setgeom();
	
	// MW-2011-08-18: [[ Redraw ]] Use global screen lock
	OXTRedrawUnlockScreen();
	
	if (curcard == startcard)
	{
		
		// MW-2007-09-11: [[ Bug 5139 ]] Don't add activity to recent cards if the stack is an
		//   IDE stack.
		if ((mode == WM_TOP_LEVEL || mode == WM_TOP_LEVEL_LOCKED) && !m_is_ide_stack)
			OXTRecentCardsAdd(curcard);

		// MW-2011-08-17: [[ Redraw ]] Tell the stack to dirty all of itself.
		dirtyall();
		dirtywindowname();
	}
	if (iconid != 0)
	{
		OXTImage *iptr = (OXTImage *)getobjid(CT_IMAGE, iconid);
		if (iptr != NULL)
			iptr->open();
	}

	// MW-2011-01-12: [[ Bug 9282 ]] Set to true if the props need restoring.
	bool t_restore_props;
	
    Exec_stat t_stat = ES_NORMAL;
	if (opened && flags & F_VISIBLE)
	{
		// MW-2011-08-19: [[ Redraw ]] Set the update region to everything.
		dirtyall();

		openwindow(mode >= WM_PULLDOWN);
		if (state & CS_BEEN_MOVED)
			setgeom();
		if (mode <= WM_SHEET)
		{
			// MW-2009-09-09: If this is a plugin window, then we need to send a resizeStack
			//   as we have no control over the size of the window...
			view_configure(haswindow() ? False : True);
		}

		if (!sendopenmessages(startcard, false) && curcard == startcard)
		{
			state &= ~CS_NO_FOCUS;
			return ES_ERROR;
		}

		if (isdeleted())
		{
			t_restore(mode >= WM_MODELESS);
			return ES_NORMAL;
		}

		state &= ~CS_NO_FOCUS;
		int2 x, y;
		OXTscreen->querymouse(x, y);
		if (OXTU_point_in_rect(curcard->getrect(), x, y))
			resetcursor(True);

		if (mode == WM_MODAL || mode == WM_SHEET)
		{
			t_stat = waitwhilemodal();
			t_restore_props = true;
		}
		else
			t_restore_props = mode >= WM_MODELESS;
	}
	else
	{
		bool t_sent = sendopenmessages(startcard, false);
		state &= ~CS_NO_FOCUS;
		if (!t_sent && curcard == startcard)
			return ES_ERROR;

		t_restore_props = mode >= WM_MODELESS;
	}
	t_restore(t_restore_props);
	return t_stat;
}


bool OXTStack::getstackfiles(OXTStringRef& r_stackfiles)
{
	bool t_success;
	t_success = true;
	
	OXTAutoListRef t_file_list;
	
	if (t_success)
		t_success = OXTListCreateMutable('\n', &t_file_list);
	
	for (uindex_t i = 0; i < nstackfiles; i++)
	{
		OXTAutoStringRef t_filename;
		
		if (t_success)
			t_success = OXTStringFormat(&t_filename, "%@,%@", *stackfiles[i].stackname, *stackfiles[i].filename);
		
		if (t_success)
			t_success = OXTListAppend(*t_file_list, *t_filename);
	}
	
	if (t_success)
		t_success = OXTListCopyAsString(*t_file_list, r_stackfiles);
	
	return t_success;
}

bool OXTStack::setstackfiles(OXTStringRef p_text)
{
	uindex_t t_length;
	t_length = OXTStringGetLength(p_text);

	// Each has a line of its own
	uindex_t t_line_count;
	t_line_count = OXTStringCountChar(p_text, OXTRangeMake(0, t_length), '\n', kOXTStringOptionCompareExact) + 1;
	OXTAutoPointer<OXTStackfile[]> t_files = new (nothrow) OXTStackfile[t_line_count];
	if (*t_files == nil)
		return OXTErrorThrowOutOfMemory();

	uindex_t t_count = 0;
	uindex_t t_old_offset = 0;
	while (t_old_offset <= t_length)
	{
		uindex_t t_new_offset;
		if (!OXTStringFirstIndexOfChar(p_text, '\n', t_old_offset, kOXTStringOptionCompareExact, t_new_offset))
			t_new_offset = t_length;

		if (t_new_offset > t_old_offset)
		{
			OXTAutoStringRef t_line, t_stack_name, t_file_name;
			if (!OXTStringCopySubstring(p_text, OXTRangeMakeMinMax(t_old_offset, t_new_offset), &t_line) ||
			    !OXTStringDivideAtChar(*t_line, ',', kOXTStringOptionCompareExact, &t_stack_name, &t_file_name))
				return false;

			if (!OXTStringIsEmpty(*t_file_name))
			{
				t_files[t_count].stackname = *t_stack_name;
				t_files[t_count].filename = *t_file_name;
				t_count++;
			}
		}
		t_old_offset = t_new_offset + 1;
	}

	stackfiles . Reset(t_count != 0 ? t_files . Release() : nil);
	nstackfiles = t_count;
	if (t_count != 0)
		flags |= F_STACK_FILES;
	else
		flags &= ~F_STACK_FILES;

	return true;
}

void OXTStack::getstackfile(OXTStringRef p_name, OXTStringRef &r_name)
{
	for (uindex_t i = 0 ; i < nstackfiles ; i++)
		if (OXTStringIsEqualTo(*stackfiles[i].stackname, p_name, kOXTStringOptionCompareCaseless))
		{
			OXTStringRef t_file = *stackfiles[i].filename;
			if (OXTStringIsEmpty(*filename) || OXTStringGetCharAtIndex(t_file, 0) == '/' || OXTStringGetCharAtIndex(t_file, 1) == ':')
			{
				r_name = OXTValueRetain(t_file);
				return;
			}

			uindex_t t_index;
			if (!OXTStringLastIndexOfChar(*filename, PATH_SEPARATOR, -1, kOXTStringOptionCompareExact, t_index))
			{
				r_name = OXTValueRetain(*filename);
				return;
			}

			OXTAutoStringRef t_folder;
			if (OXTStringCopySubstring(*filename, OXTRangeMake(0, t_index + 1), &t_folder) &&
			    OXTStringFormat(r_name, "%@%@", *t_folder, t_file))
				return;

			OXTNoMemoryTellScript();
			break;
		}
	r_name = OXTValueRetain(kOXTEmptyString);
}

void OXTStack::setfilename(OXTStringRef f)
{
	OXTAutoStringRef out_filename_string;
	if (!OXTU_fix_path(f, &out_filename_string))
	{
		OXTNoMemoryTellScript();
		return;
	}
	filename . Reset(*out_filename_string);
}

void OXTStack::loadwindowshape()
{
	// MW-2009-07-22: We only set the windowShape *if* the window 'needstoopen'.
	if (windowshapeid)
	{
		m_window->DestroyShape(); //just in case
		
#if defined(_DESKTOP)
		OXTImage *t_image;
		// MW-2009-02-02: [[ Improved image search ]] Search for the appropriate image object using the standard method.
		t_image = resolveimageid(windowshapeid);
		if (t_image != NULL)
		{
			OXTWindowShape *t_new_mask;
			t_image->setflag(True, F_I_ALWAYS_BUFFER);
			t_image->open();

			// IM-2014-10-22: [[ Bug 13746 ]] Scale window shape to both stack scale and backing buffer scale
			OXTGFloat t_scale;
			t_scale = view_getbackingscale();
			t_scale *= view_get_content_scale();
			
			uint32_t t_width, t_height;
			t_width = t_image->getrect().width;
			t_height = t_image->getrect().height;
			
			t_new_mask = t_image -> makewindowshape(OXTGIntegerSizeMake(t_width * t_scale, t_height * t_scale));
			t_image->close();
			if (t_new_mask != NULL)
			{
				m_window->SetShape(t_new_mask);
				// MW-2011-08-17: [[ Redraw ]] Tell the stack to dirty all of itself.
				dirtyall();
			}
		}
#endif

	}
}

////////////////////////////////////////////////////////////////////////////////

// OpenGL stuff must be done on the system thread, so the iOS version of this handler
// does it on a block.
void OXTStack::updatetilecache(void)
{
	// IM-2013-10-03: [[ FullsceenMode ]] Move implementation to stackview
	view_updatetilecache();
}

// MW-2013-06-26: [[ Bug 10990 ]] For non-iOS, we can run the OXTTileCacheDeactivate
//   method on the main thread.
void OXTStack::deactivatetilecache(void)
{
	// IM-2013-10-03: [[ FullsceenMode ]] Move implementation to stackview
	view_deactivatetilecache();
}

bool OXTStack::snapshottilecache(OXTRectangle p_area, OXTGImageRef& r_pixmap)
{
	// IM-2013-10-03: [[ FullsceenMode ]] Move implementation to stackview
	return view_snapshottilecache(p_area, r_pixmap);
}


void OXTStack::applyupdates(void)
{
	// MW-2011-09-13: [[ Effects ]] Ditch any snapshot.
	m_snapshot = nil;
	
	// Ensure the title is up to date.
	if (getstate(CS_TITLE_CHANGED))
		setwindowname();

	view_apply_updates();

	// (A phone's window has no opacity of its own: its SetOpacity does nothing)
	// MW-2011-11-03: [[ Bug 9852 ]] If the previous blendlevel value is not the current
	//   one perform an update.
	if (haswindow() && m_window->GetBlendLevel() != blendlevel)
	{
		m_window->SetBlendLevel(blendlevel);
		m_window->SetOpacity(getopacity());
	}
}

void OXTStack::render(OXTGContextRef p_context, const OXTRectangle &p_rect)
{
	// IM-2014-01-07: [[ StackScale ]] Apply stack transform to context
	OXTGAffineTransform t_transform;
	t_transform = gettransform();
	
	OXTGContextConcatCTM(p_context, t_transform);

	// IM-2014-01-07: [[ StackScale ]] Use inverse stack transform to get redraw rect in card coords
	OXTRectangle t_rect;
	t_rect = OXTRectangleGetTransformedBounds(p_rect, OXTGAffineTransformInvert(t_transform));
	
	OXTGraphicsContext t_old_context(p_context);
	render(&t_old_context, t_rect);
}

////////////////////////////////////////////////////////////////////////////////

// MM-2014-07-31: [[ ThreadedRendering ]] OXTStackTile wraps a OXTStackSurface and allows for the locking and rendring of the given region.
//  This way we can easily split the stack surface into multiple regions and render each on a separate thread.
class OXTGContextStackTile: public OXTStackTile
{
public:
    OXTGContextStackTile(OXTStack *p_stack, OXTStackSurface *p_surface, const OXTGIntegerRectangle &p_region)
    {
        m_stack = p_stack;
        m_surface = p_surface;
        m_region = p_region;
        m_context = NULL;
    }
    
    ~OXTGContextStackTile()
    {
    }
    
    bool Lock(void)
    {
        return m_surface -> LockGraphics(m_region, m_context, m_raster);
    }
    
	void Unlock(void)
    {
        m_surface -> UnlockGraphics(m_region, m_context, m_raster);
    }
    
    void Render(void)
    {
#ifndef _MAC_DESKTOP
        // IM-2014-01-24: [[ HiDPI ]] Use view backing scale to transform surface -> logical coords
        OXTGFloat t_backing_scale;
        t_backing_scale = m_stack -> view_getbackingscale();
        
        // p_region is in surface coordinates, translate to user-space coords & ensure any fractional pixels are accounted for
        OXTRectangle t_rect;
        t_rect = OXTRectangleGetScaledBounds(OXTRectangleFromOXTGIntegerRectangle(m_region), 1 / t_backing_scale);
        
        // scale user -> surface space
        OXTGContextScaleCTM(m_context, t_backing_scale, t_backing_scale);
        
        m_stack -> view_render(m_context, t_rect);
#else
        m_stack -> view_render(m_context, OXTRectangleFromOXTGIntegerRectangle(m_region));
#endif
    }
    
private:
    OXTStack             *m_stack;
    OXTStackSurface      *m_surface;
    OXTGIntegerRectangle m_region;
    OXTGContextRef       m_context;
    OXTGRaster           m_raster;
};

void OXTStack::view_surface_redrawwindow(OXTStackSurface *p_surface, OXTGRegionRef p_region)
{
	OXTTileCacheRef t_tilecache;
	t_tilecache = view_gettilecache();
	
    // SN-2014-08-25: [[ Bug 13187 ]] The players' syncbuffering relocated
    OXTPlayer::SyncPlayers(this, nil);

	// OXT-Beyond: A tilecache that is clean has no tiles yet. The system can ask for the
	// window's picture before the next frame makes them, and while the screen is locked
	// there is no next frame: the window was black then.
	if (t_tilecache == nil || !OXTTileCacheIsValid(t_tilecache) || OXTTileCacheIsClean(t_tilecache))
	{
        OXTGIntegerRectangle t_bounds;
        t_bounds = OXTGRegionGetBounds(p_region);
    
        OXTGContextStackTile t_tile(this, p_surface, t_bounds);
        if (t_tile . Lock())
        {
            t_tile . Render();
            t_tile . Unlock();
        }
	}
	else
		// We have a valid tilecache, so get it to composite.
		OXTTileCacheComposite(t_tilecache, p_surface, p_region);
}

////////////////////////////////////////////////////////////////////////////////


void OXTStack::takewindowsnapshot(OXTStack *p_other_stack)
{
	m_snapshot = p_other_stack -> m_snapshot . Release();
}

void OXTStack::snapshotwindow(const OXTRectangle& p_area)
{
	// Dispose of any existing snapshot.
	m_snapshot = nil;

	// If the window isn't open, or is invisible do nothing.
	if (opened == 0 || !haswindow() || !isvisible())
		return;
	
	// MW-2011-10-18: [[ Bug 9822 ]] Make sure we restrict the snapshot to the visible
	//   region of the card (taking into account menuscroll).
	OXTRectangle t_effect_area;
	t_effect_area = curcard -> getrect();
	t_effect_area . y = getscroll();
	t_effect_area . height -= t_effect_area . y;
	t_effect_area = OXTU_intersect_rect(t_effect_area, p_area);
	
	if (view_getacceleratedrendering() && view_need_redraw())
	{
		updatetilecache();
	}
	
	if (!snapshottilecache(t_effect_area, &m_snapshot))
	{	
		// IM-2013-07-18: [[ ResIndependence ]] take stack snapshot at device resolution
		// IM-2013-08-21: [[ ResIndependence ]] Align snapshots to device pixel boundaries
		// IM-2013-09-30: [[ FullscreenMode ]] Use stack transform to get device coords
		OXTGAffineTransform t_transform = getdevicetransform();
		
		// MW-2013-10-29: [[ Bug 11330 ]] Make sure the effect area is cropped to the visible
		//   area.
		t_effect_area = OXTRectangleGetTransformedBounds(t_effect_area, getviewtransform());
		t_effect_area = OXTU_intersect_rect(t_effect_area, OXTU_make_rect(0, 0, view_getrect() . width, view_getrect() . height));
		
		OXTRectangle t_surface_rect, t_user_rect;
		t_surface_rect = OXTRectangleGetScaledBounds(t_effect_area, view_getbackingscale());
		t_user_rect = OXTRectangleGetTransformedBounds(t_surface_rect, OXTGAffineTransformInvert(t_transform));
		
		// Render the current content.
		OXTAutoCustomPointer<__OXTGContext, OXTGContextRelease> t_context;
		if (OXTGContextCreate(t_surface_rect.width, t_surface_rect.height, false, &t_context))
		{
			OXTGContextTranslateCTM(*t_context, -t_surface_rect.x, -t_surface_rect.y);
			
			// IM-2013-09-30: [[ FullscreenMode ]] Apply stack transform to snapshot context
			OXTGContextConcatCTM(*t_context, t_transform);
			
			OXTGraphicsContext t_gfxcontext(*t_context);
			t_gfxcontext . setclip(t_user_rect);
			render(&t_gfxcontext, t_user_rect);
			
			OXTWindowShape *t_shape;
			t_shape = m_window->GetShape();
			if (t_shape != nil && !t_shape -> is_sharp)
			{
				t_gfxcontext . setclip(t_user_rect);
				t_gfxcontext . applywindowshape(t_shape, t_user_rect . width, t_user_rect . height);
			}
		}

		// (Without one the change is there at once, with no effect. An area that is empty has none.)
		if ((*t_context == nil || !OXTGContextCopyImage(*t_context, &m_snapshot)) && OXTNoMemoryIsWhy())
			OXTNoMemoryTellScript();
	}
	
	m_window->PrepareForEffect(p_area);
}

void OXTStack::render(OXTContext *p_context, const OXTRectangle& p_dirty)
{
	p_context -> setfunction(GXcopy);
	p_context -> setopacity(255);

    OXTRectangle t_clipped_visible = p_dirty;
	
	// MW-2014-03-12: [[ Bug 11914 ]] Only fiddle with scrolling and such
	//   if this is an engine menu.
    if (m_is_menu && (menuheight > rect . height || menuy != 0))
        clipmenu(p_context, t_clipped_visible);
    
    curcard -> draw(p_context, t_clipped_visible, false);
}

////////////////////////////////////////////////////////////////////////////////

void OXTStack::updatewindow(OXTRegionRef p_region)
{
	view_updatestack(p_region);
}

////////////////////////////////////////////////////////////////////////////////

// IM-2013-10-08: [[ FullscreenMode ]] Ensure rect of resizable stacks is within max width & height
// (Not within the smallest ones: a script may make a stack smaller than a person can)
OXTRectangle OXTStack::constrainstackrect(const OXTRectangle &p_rect) const
{
	if (!getflag(F_RESIZABLE))
		return p_rect;
		
	uint32_t t_width, t_height;
	t_width = OXTMin(p_rect.width, maxwidth);
	t_height = OXTMin(p_rect.height, maxheight);
	
	return OXTRectangleMake(p_rect.x, p_rect.y, t_width, t_height);
}

////////////////////////////////////////////////////////////////////////////////
