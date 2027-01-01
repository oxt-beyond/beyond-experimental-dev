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
#include "objdefs.h"
#include "parsedef.h"


#include "dispatch.h"
#include "stack.h"
#include "stack-window.h"
#include "stack-host.h"
#include "stacklst.h"
#include "stacksecurity.h"
#include "cardlst.h"
#include "sellst.h"
#include "undolst.h"
#include "card.h"
#include "aclip.h"
#include "vclip.h"
#include "oxtcontrol.h"
#include "image.h"
#include "button.h"
#include "oxterror.h"
#include "handler.h"
#include "hndlrlst.h"
#include "player.h"
#include "param.h"
#include "debug.h"
#include "util.h"
#include "date.h"
#include "parentscript.h"
#include "group.h"
#include "securemode.h"
#include "osspec.h"
#include "region.h"
#include "redraw.h"
#include "uncaughterror.h"
#include "globals.h"
#include "currentstacks.h"
#include "lockmessages.h"
#include "oxttheme.h"
#include "inputstate.h"
#include "menustate.h"
#include "attachedmenu.h"
#include "templateobjects.h"
#include "messagepath.h"
#include "interface-settings.h"
#include "license.h"
#include "mode.h"
#include "tilecache.h"
#include "font.h"
#include "external.h"

#include "exec.h"

#ifdef _MOBILE
#include "mbldc.h"
#endif

#include "resolution.h"

// The least width and height that a new stack can be resized to
#define DEFAULT_MIN_STACK_SIZE 32

static int4 s_last_stack_time = 0;
static int4 s_last_stack_index = 0;

uint2 OXTStack::ibeam;

////////////////////////////////////////////////////////////////////////////////

// The rest of the engine, as stacks know it (stack-host.h)
static OXTStackHost *s_stack_host = nil;

void OXTStackSetHost(OXTStackHost *p_host)
{
	s_stack_host = p_host;
}

OXTStackHost *OXTStackGetHost(void)
{
	return s_stack_host;
}

////////////////////////////////////////////////////////////////////////////////

OXTStack::OXTStack()
    : m_window(OXTStackWindow::Create(*this)),
      savecard(),
      savecontrols(),
      wposition(WP_DEFAULT),
      walignment(OP_NONE),
      scrollmode()
{
	obj_id = START_ID;
	flags = F_VISIBLE | F_RESIZABLE | F_OPAQUE;
	// IM-2014-07-23: [[ Bug 12930 ]] No parent window to start with
	m_parent_stack = nil;
	
	cursor = None;
	substacks = NULL;
	cards = curcard = savecards = NULL;
	m_own_card = nil;
	controls = NULL;
	editing = NULL;
	aclips = NULL;
	vclips = NULL;
	backgroundid = 0;
	state = 0;
	iconid = 0;
	rect.x = rect.y = 0;
	rect.width = OXTminsize << 5;
	rect.height = OXTminsize << 5;
	title = OXTValueRetain(kOXTEmptyString);
	titlestring = OXTValueRetain(kOXTEmptyString);
	minwidth = DEFAULT_MIN_STACK_SIZE;
	minheight = DEFAULT_MIN_STACK_SIZE;
	maxwidth = MAXUINT2;
	maxheight = MAXUINT2;
	externalfiles = OXTValueRetain(kOXTEmptyString);
	idlefunc = NULL;
	windowshapeid = 0;

	nfuncs = 0;
	nmnemonics = 0;
	lasty = 0;
	mnemonics = NULL;
	nneeds = 0;
	needs = NULL;
	mode = WM_CLOSED;
	
	// MW-2014-01-30: [[ Bug 5331 ]] Make liveResizing on by default
	flags |= F_DECORATIONS;
	decorations = WD_MENU | WD_TITLE | WD_MINIMIZE | WD_MAXIMIZE | WD_CLOSE | WD_LIVERESIZING;
	
	nstackfiles = 0;
	stackfiles = NULL;
	linkatts = NULL;
	filename = OXTValueRetain(kOXTEmptyString);
    _menubar = OXTValueRetain(kOXTEmptyName);
	menuy = menuheight = 0;
	menuwindow = False;

	f_extended_state = 0;
	m_externals = NULL;

	// MW-2011-09-12: [[ MacScroll ]] There is no scroll to start with.
	m_scroll = 0;

	// MW-2011-09-13: [[ Effects ]] No snapshot to begin with.
	m_snapshot = nil;
	
	// MW-2011-11-24: [[ UpdateScreen ]] Start off with defer updates false.
	m_defer_updates = false;

	// MW-2012-10-10: [[ IdCache ]]
	m_id_cache = nil;

	// MW-2014-03-12: [[ Bug 11914 ]] Stacks are not engine menus by default.
	m_is_menu = false;
	
    // MW-2014-09-30: [[ ScriptOnlyStack ]] Stacks are not script-only by default.
    m_is_script_only = false;
    
    // BWM-2017-08-16: [[ Bug 17810 ]] Script-only-stack line endings default to LF.
    m_line_encoding_style = kOXTStringLineEndingStyleLF;

	// IM-2014-05-27: [[ Bug 12321 ]] No fonts to purge yet
	m_purge_fonts = false;
    
    // MERG-2015-10-11: [[ DocumentFilename ]] The filename the stack represnts
    m_document_filename = OXTValueRetain(kOXTEmptyString);

	// IM-2016-02-29: [[ Bug 16244 ]] by default, visibility is determined by global 'showInvisibles' property.
	m_hidden_object_visibility = kOXTStackObjectVisibilityDefault;
	
	m_view_need_redraw = false;
	m_view_need_resize = false;

	cursoroverride = false ;
	old_rect.x = old_rect.y = old_rect.width = old_rect.height = 0 ;

    m_attachments = nil;
    
	view_init();
    
    m_is_ide_stack = false;
    m_hypertalk_compatible = false;
}

OXTStack::OXTStack(const OXTStack &sref)
    : OXTObject(sref),
      m_window(OXTStackWindow::Create(*this)),
      savecard(),
      savecontrols(),
      wposition(WP_DEFAULT),
      walignment(OP_NONE),
      scrollmode(),
      old_rect(kOXTEmptyRectangle)
{
	obj_id = sref.obj_id;

	// MW-2007-07-05: [[ Bug 3491 ]] Creating unnamed stacks in quick succession gives them the same name
	if (isunnamed())
	{
		int4 t_time;
		t_time = (int4)OXTS_time();
		if (t_time == s_last_stack_time)
		{
			char t_name[U4L * 2 + 7];
			sprintf(t_name, "Stack %d.%d", t_time, s_last_stack_index);
			setname_cstring(t_name);
			s_last_stack_index += 1;
		}
		else
		{
			char t_name[U4L + 7];
			sprintf(t_name, "Stack %d", t_time);
			setname_cstring(t_name);
			s_last_stack_time = t_time;
			s_last_stack_index = 2;
		}
	}
	// IM-2014-07-23: [[ Bug 12930 ]] No parent window to start with
	m_parent_stack = nil;
	
	cursor = None;
	substacks = NULL;
	cards = curcard = savecards = NULL;
	m_own_card = nil;
	controls = NULL;
	editing = NULL;
	aclips = NULL;
	vclips = NULL;
	backgroundid = 0;
	iconid = 0;
	title = OXTValueRetain(sref.title);
	titlestring = OXTValueRetain(kOXTEmptyString);
	minwidth = sref.minwidth;
	minheight = sref.minheight;
	maxwidth = sref.maxwidth;
	maxheight = sref.maxheight;
	externalfiles = OXTValueRetain(sref.externalfiles);
	idlefunc = NULL;
	windowshapeid = sref.windowshapeid;

	m_window->SetBlendLevel(sref . blendlevel);

	menuwindow = sref . menuwindow;

	// MW-2011-09-12: [[ MacScroll ]] Make sure the rect refers to the unscrolled size.
	rect . height += sref . getscroll();
	
	// MW-2012-10-10: [[ IdCache ]]
	m_id_cache = nil;
    
	mnemonics = NULL;
	nfuncs = 0;
	nmnemonics = 0;
	lasty = sref.lasty;
	if (sref.controls != NULL)
	{
		OXTControl *optr = sref.controls;
		do
		{
			// MW-2011-08-08: We are cloning a stack so want to copy ids from
			//   the original objects, thus use 'doclone' if we are cloning
			//   a group.
			OXTControl *newcontrol;
			if (optr -> gettype() == CT_GROUP)
			{
				OXTGroup *t_group;
				t_group = (OXTGroup *)optr;
				newcontrol = t_group -> doclone(False, OP_NONE, true, false);
			}
			else
				newcontrol = optr -> clone(False, OP_NONE, false);

			newcontrol->setid(optr->getid());
			newcontrol->appendto(controls);
			newcontrol->setparent(this);
			optr = optr->next();
		}
		while (optr != sref.controls);
	}
	if (sref.cards != NULL)
	{
		OXTCard *cptr = sref.cards;
		do
		{
			OXTCard *newcard = cptr->clone(False, False);
			newcard->setid(cptr->getid());
			newcard->appendto(cards);
			newcard->setparent(this);
			// (A shared group that is ungrouped at the time is still on the other cards
			// that it was on, but among no stack's controls, so the copy has none)
			newcard->clean();
			newcard->clonedata(cptr);
			newcard->replacedata(NULL);
			cptr = cptr->next();
		}
		while (cptr != sref.cards);
		curcard = cards;
	}
	if (sref.aclips != NULL)
	{
		OXTAudioClip *aptr = sref.aclips;
		do
		{
			OXTAudioClip *newaclip = new (nothrow) OXTAudioClip(*aptr);
			newaclip->setid(aptr->getid());
			newaclip->appendto(aclips);
			newaclip->setparent(this);
			aptr = aptr->next();
		}
		while (aptr != sref.aclips);
	}
	if (sref.vclips != NULL)
	{
		OXTVideoClip *vptr = sref.vclips;
		do
		{
			OXTVideoClip *newvclip = new (nothrow) OXTVideoClip(*vptr);
			newvclip->setid(vptr->getid());
			newvclip->appendto(vclips);
			newvclip->setparent(this);
			vptr = vptr->next();
		}
		while (vptr != sref.vclips);
	}
	nneeds = 0;
	needs = NULL;
	mode = WM_CLOSED;
	decorations = sref.decorations;
	nstackfiles = sref.nstackfiles;
	if (nstackfiles != 0)
	{
		uint2 ts = nstackfiles;
		stackfiles = new (nothrow) OXTStackfile[ts];
		while (ts--)
		{
			stackfiles[ts].stackname = OXTValueRetain(sref.stackfiles[ts].stackname);
			stackfiles[ts].filename = OXTValueRetain(sref.stackfiles[ts].filename);
		}
	}
	else
		stackfiles = NULL;
	if (sref.linkatts != NULL)
	{
		linkatts = new (nothrow) Linkatts;
		memcpy(linkatts, sref.linkatts, sizeof(Linkatts));
        
		linkatts->colorname = linkatts->colorname == nil ? nil : (OXTStringRef)OXTValueRetain(sref.linkatts->colorname);
		linkatts->hilitecolorname = linkatts->hilitecolorname == nil ? nil : (OXTStringRef)OXTValueRetain(sref.linkatts->hilitecolorname);
		// OXT-Beyond: this one's own name. With a linkHiliteColor and no
		//   linkVisitedColor there is none here, and the engine ended.
		linkatts->visitedcolorname = linkatts->visitedcolorname == nil ? nil : (OXTStringRef)OXTValueRetain(sref.linkatts->visitedcolorname);
	}
	else
		linkatts = NULL;
	filename = OXTValueRetain(kOXTEmptyString);
    _menubar = OXTValueRetain(sref._menubar);
	menuy = menuheight = 0;

	f_extended_state = 0;

	m_externals = NULL;

	// MW-2011-09-12: [[ MacScroll ]] There is no scroll to start with.
	m_scroll = 0;
	
	// MW-2011-09-13: [[ Effects ]] No snapshot to begin with.
	m_snapshot = nil;
	
	// MW-2011-11-24: [[ UpdateScreen ]] Start off with defer updates false.
	m_defer_updates = false;
	
	// MW-2010-11-17: [[ Valgrind ]] Uninitialized value.
	cursoroverride = false;
	
	// MW-2014-03-12: [[ Bug 11914 ]] Stacks are not engine menus by default.
	m_is_menu = false;
	
    // MW-2014-09-30: [[ ScriptOnlyStack ]] Stacks copy the source script-onlyness.
    m_is_script_only = sref.m_is_script_only;
    // OXT-Beyond: and its line endings. They were never set here, and "create
    //   stack" makes a copy too, so a script-only stack made by a script was
    //   saved with whatever was in memory: often with CR or CRLF.
    m_line_encoding_style = sref.m_line_encoding_style;
    
	// IM-2014-05-27: [[ Bug 12321 ]] No fonts to purge yet
	m_purge_fonts = false;

	// IM-2016-02-29: [[ Bug 16244 ]] by default, visibility is determined by global 'showInvisibles' property.
	m_hidden_object_visibility = kOXTStackObjectVisibilityDefault;

	m_view_need_redraw = sref.m_view_need_redraw;
	m_view_need_resize = sref.m_view_need_resize;

    m_attachments = nil;
    
    // MERG-2015-10-12: [[ DocumentFilename ]] No document filename to begin with
    m_document_filename = OXTValueRetain(kOXTEmptyString);
    
	view_copy(sref);
    
    m_is_ide_stack = sref.m_is_ide_stack;
    m_hypertalk_compatible = sref.m_hypertalk_compatible;
}

OXTStack::~OXTStack()
{
	flags &= ~F_DESTROY_STACK;
	state |= CS_DELETE_STACK;
	while (opened)
		close();
	extraclose(false);

	if (substacks != NULL)
	{
		while (substacks != NULL)
		{
			OXTStack *sptr = substacks->remove
			                (substacks);
			delete sptr;
		}
		opened++;
		OXTObject::close();
	}
	
	if (m_parent_stack.IsBound())
		setparentstack(nil);

	delete[] mnemonics; /* Allocated with new[] */
	OXTValueRelease(title);
	OXTValueRelease(titlestring);

	// Clear and free the id cache before removing any controls
	freeobjectidcache();
	
	while (controls != NULL)
	{
		OXTControl *cptr = controls->remove
		                  (controls);
		delete cptr;
	}
	while (aclips != NULL)
	{
		OXTAudioClip *aptr = aclips->remove
		                    (aclips);
		delete aptr;
	}
	while (vclips != NULL)
	{
		OXTVideoClip *vptr = vclips->remove
		                    (vclips);
		delete vptr;
	}
	OXTRecentCardsForgetStack(this);
	while (cards != NULL)
	{
		OXTCard *cptr = cards->remove
		               (cards);
		delete cptr;
	}
	OXTValueRelease(externalfiles);

    OXTCurrentStacksForget(this);
    delete[] needs; /* Allocated with new[] */
	if (stackfiles != NULL)
	{
		while (nstackfiles--)
		{
			OXTValueRelease(stackfiles[nstackfiles].stackname);
			OXTValueRelease(stackfiles[nstackfiles].filename);
		}
		delete[] stackfiles; /* Allocated with new[] */
	}
	if (linkatts != NULL)
	{
		OXTValueRelease(linkatts->colorname);
		OXTValueRelease(linkatts->hilitecolorname);
		OXTValueRelease(linkatts->visitedcolorname);
		delete linkatts;
	}
	OXTValueRelease(filename);

	OXTValueRelease(_menubar);

	unloadexternals();

	OXTStackGetHost() -> ForgetEvents(this);
	
	// MW-2011-09-13: [[ Redraw ]] If there is snapshot, get rid of it.
	OXTGImageRelease(m_snapshot);
	m_snapshot = nil;
	
	view_destroy();

	m_window->DestroyShape();
	OXTDebugger::ForgetWindow(getwindowalways());
	m_window->Destroy();
}

Chunk_term OXTStack::gettype() const
{
	return CT_STACK;
}

const char *OXTStack::gettypestring()
{
	return OXTstackstring;
}

bool OXTStack::visit_self(OXTObjectVisitor* p_visitor)
{
	return p_visitor -> OnStack(this);
}

bool OXTStack::visit_children(OXTObjectVisitorOptions p_options, uint32_t p_part, OXTObjectVisitor* p_visitor)
{
	bool t_continue;
	t_continue = true;

	if (t_continue && cards != nil)
	{
		OXTCard *t_card;
		t_card = cards;
		do
		{
			if (OXTObjectVisitorIsHeirarchical(p_options))
				t_continue = t_card->visit(p_options, p_part, p_visitor);
			else
				t_continue = t_card->visit_self(p_visitor);
			t_card = t_card -> next();
		}
		while(t_continue && t_card != cards);
	}

	if (t_continue && controls != nil)
	{
		OXTControl *t_control;
		t_control = controls;
		do
		{
			if (!OXTObjectVisitorIsHeirarchical(p_options) || t_control->getparent() == this)
				t_continue = t_control -> visit(p_options, 0, p_visitor);
			t_control = t_control -> next();
		}
		while(t_continue && t_control != controls);
	}

	if (t_continue && OXTObjectVisitorIsHeirarchical(p_options) && substacks != nil)
	{
		OXTStack *t_stack = substacks;
		do
		{
			t_continue = t_stack->visit(p_options, 0, p_visitor);
			t_stack = t_stack->next();
		}
		while (t_continue && t_stack != substacks);
	}
	
	return true;
}

void OXTStack::open()
{
	openrect(rect, WM_LAST, NULL, WP_DEFAULT,OP_NONE);
}

void OXTStack::close()
{
	if (!opened)
		return;
	
	// MW-2014-02-25: [[ Platform ]] Make sure we lock the screen when closing
	//   so nothing is seen.
	OXTRedrawLockScreen();
				
	// MW-2014-03-12: [[ Bug 11914 ]] Only fiddle with scrolling and such
	//   if this is an engine menu.
	if (m_is_menu && menuheight && (rect.height != menuheight || menuy != 0))
	{
		if (menuy != 0)
			scrollmenu(-menuy, False);
		minheight = maxheight = rect.height = menuheight;
	}
	
	if (state & CS_IGNORE_CLOSE)
	{
		state &= ~(CS_IGNORE_CLOSE);

		return;
	}
	if (editing != NULL)
		stopedit();
	state |= CS_IGNORE_CLOSE;

	// A handler of these messages may delete the stack: then dodel() has done the
	// rest of the closing. (The destructor closes a stack that is deleted already)
	OXTObjectKeeper t_keeper(this);
	bool t_was_deleted;
	t_was_deleted = isdeleted();
	
	// MW-2008-10-31: [[ ParentScripts ]] Send closeControl messages as appropriate.
	curcard -> closecontrols();
	curcard->message(OXTM_close_card);
	curcard -> closebackgrounds(NULL);
	curcard->message(OXTM_close_stack);
	
	if (isdeleted() == t_was_deleted)
		finishclosing();
	
	OXTRedrawUnlockScreen();
}

void OXTStack::finishclosing(void)
{
	state &= ~CS_SUSPENDED;
	
	// (A handler of the messages about the focus, or about what is selected, may delete the
	// stack, too)
	bool t_was_deleted;
	t_was_deleted = isdeleted();
	getowncard()->close();
	if (isdeleted() != t_was_deleted)
		return;
	// One that starts or stops to edit a group opens the card that is shown then. That is
	// closed as well, without more messages
	if (curcard->getopened())
	{
		OXTMessagesLocked t_locked;
		curcard->close();
	}
	
	// MW-2011-09-12: [[ MacScroll ]] Clear the current scroll setting from the stack.
	clearscroll();
	
	if (OXTAudioClip::getplaying() != nil && OXTAudioClip::getmessagestack() == this)
		OXTAudioClip::setmessagestack(nil);
	changestate(false, CS_ICONIC);
	if (OXTInputGetMouseStack() == this)
	{
		OXTInputSetMouseStack(nil);
		int2 x, y;
		OXTscreen->querymouse(x, y);
		if (OXTU_point_in_rect(curcard->getrect(), x, y))
		{
			ibeam = 0;
		}
	}
	if (OXTInputGetClickStack() == this)
		OXTInputSetClickStack(nil);
	if (OXTFocusedStackGet() == this)
		OXTFocusedStackSet(nil);
	OXTOpenStacksRemove(this);
	if (haswindow())
	{
		m_window->Close();
		if (mode == WM_MODAL || mode == WM_SHEET)
			OXTscreen->closemodal();
		if (iconid != 0)
		{
			OXTImage *iptr = (OXTImage *)getobjid(CT_IMAGE, iconid);
			if (iptr != NULL)
				iptr->close();
		}

		OXTscreen->flush(m_window->GetHandle());

		if (flags & F_DESTROY_WINDOW && OXTdispatcher -> gethome() != this)
		{
			stop_externals();
			destroywindow();
			cursor = None;
			OXTValueAssign(titlestring, kOXTEmptyString);
			state &= ~CS_BEEN_MOVED;
		}
	}
	if (substacks == NULL)
		OXTObject::close();
	else if (opened != 0)
	{
		opened--;
		closemenu(False, True);
	}

	// MW-2011-09-13: [[ Effects ]] Free any snapshot that we have.
	OXTGImageRelease(m_snapshot);
	m_snapshot = nil;
	
	state &= ~(CS_IGNORE_CLOSE | CS_KFOCUSED);
}

void OXTStack::kfocus()
{
	if (!opened || state & CS_IGNORE_CLOSE)
		return;
	OXTOpenStacksTop(this);
	OXTFocusedStackSet(this);

	// MW-2007-09-11: [[ Bug 5139 ]] Don't add activity to recent cards if the stack is an
	//   IDE stack.
	if ((mode == WM_TOP_LEVEL || mode == WM_TOP_LEVEL_LOCKED) && editing == NULL && !m_is_ide_stack)
		OXTRecentCardsAdd(curcard);

	if (state & CS_SUSPENDED)
	{
		curcard->message(OXTM_resume_stack);
        
        // We have just invoked script, so it is entirely possible that focus is now
        // 'elsewhere' - if the focused stack is not us, then do nothing.
        if (OXTFocusedStackGet() != this)
            return;

		state &= ~CS_SUSPENDED;
	}
    
	if (!(state & CS_KFOCUSED))
	{
		state |= CS_KFOCUSED;
		if (gettool(this) == T_BROWSE)
			curcard->kfocus();
		updatemenubar();
		if (hasownhandler(HH_IDLE))
			OXTscreen->addtimer(this, OXTM_idle, OXTInterfaceRateSettings() . idle_rate);
		if (curcard->hasownhandler(HH_IDLE))
			OXTscreen->addtimer(curcard, OXTM_idle, OXTInterfaceRateSettings() . idle_rate);
	}
}

Boolean OXTStack::kfocusnext(Boolean top)
{
	if (!opened || flags & F_CANT_MODIFY || gettool(this) != T_BROWSE)
		return False;
	// (A handler of what this sends may delete the stack)
	OXTObjectKeeper t_keeper(this);
	Boolean done = curcard->kfocusnext(top);
	
	// MW-2014-03-12: [[ Bug 11914 ]] Only fiddle with scrolling and such
	//   if this is an engine menu.
	if (m_is_menu && menuheight && (rect.height != menuheight || menuy != 0))
		scrollintoview();
	return done;
}

Boolean OXTStack::kfocusprev(Boolean bottom)
{
	if (!opened || flags & F_CANT_MODIFY || gettool(this) != T_BROWSE)
		return False;
	// (A handler of what this sends may delete the stack)
	OXTObjectKeeper t_keeper(this);
	Boolean done = curcard->kfocusprev(bottom);
	
	// MW-2014-03-12: [[ Bug 11914 ]] Only fiddle with scrolling and such
	//   if this is an engine menu.
	if (m_is_menu && menuheight && (rect.height != menuheight || menuy != 0))
		scrollintoview();
	return done;
}


void OXTStack::kunfocus()
{
	if (!(state & CS_KFOCUSED))
		return;
	if (OXTFocusedStackGet() == this)
		OXTFocusedStackSet(nil);
	state &= ~CS_KFOCUSED;
	m_view_keeps_window = false;
	if (!opened)
		return;
	curcard->message(OXTM_suspend_stack);
    
    // We have just invoked script, so we might be the focused stack again. So
    // if focused stack is us, then do nothing.
    if (OXTFocusedStackGet() == this || isdeleted())
        return;
    
	state |= CS_SUSPENDED;
	curcard->kunfocus();
}

Boolean OXTStack::kdown(OXTStringRef p_string, KeySym key)
{
	// (A stack need not be open to have a menu, attachedmenu.h)
	if (!opened || state & CS_IGNORE_CLOSE)
		return (state & CS_MENU_ATTACHED) != 0 && s_attached_menu->KeyDown(this, p_string, key);
	// (A handler of what this sends may delete the card or the stack)
	OXTObjectKeeper t_keeper(this);
	t_keeper.keep(curcard);
	if (curcard->kdown(p_string, key))
		return True;
	if (isdeleted())
		return False;
	if (state & CS_MENU_ATTACHED)
		return s_attached_menu->KeyDown(this, p_string, key);
	OXTObject *optr;
	switch (key)
	{
	case XK_Delete:
		if (OXTInputGetModifiers() & MS_MOD1)
			return OXTUndoPerform();
		if (OXTInputGetModifiers() & MS_SHIFT)
        {
			if (OXTImage *t_image = OXTImage::getactive())
			{
				t_image->cutimage();
				return True;
			}
			else
				return OXTSelectedObjectsCutByKey();
        }

		if (OXTImage *t_image = OXTImage::getactive())
		{
			t_image->delimage();
			return True;
		}
		return OXTSelectedObjectsDeleteByKey();
	case XK_BackSpace:
		if (OXTInputGetModifiers() & MS_MOD1)
			return OXTUndoPerform();
		if (OXTImage *t_image = OXTImage::getactive())
		{
			t_image->delimage();
			return True;
		}
		return OXTSelectedObjectsDeleteByKey();
	case XK_osfUndo:
		return OXTUndoPerform();
	case XK_osfCut:
		if (OXTImage *t_image = OXTImage::getactive())
		{
			t_image->cutimage();
			return True;
		}
		else
			return OXTSelectedObjectsCutByKey();
	case XK_osfCopy:
		if (OXTImage *t_image = OXTImage::getactive())
		{
			t_image->copyimage();
			return True;
		}
		else
			return OXTSelectedObjectsCopyByKey();
	case XK_osfPaste:
		OXTDefaultStackSet(OXTTopStackGet());
		return OXTdispatcher -> dopaste(optr);
	case XK_Insert:
		if (OXTInputGetModifiers() & MS_SHIFT)
		{
			OXTDefaultStackSet(OXTTopStackGet());
			return OXTdispatcher -> dopaste(optr);
		}
		if (OXTInputGetModifiers() & MS_CONTROL)
			if (OXTImage *t_image = OXTImage::getactive())
			{
				t_image->copyimage();
				return True;
			}
		return OXTSelectedObjectsCopyByKey();
	case XK_Left:
		if (mode >= WM_PULLDOWN || !OXTInterfaceControlSettings() . navigation_arrows)
			return False;
		if (OXTInputGetModifiers() & MS_CONTROL)
			setcard(getstack()->getchild(CT_FIRST, kOXTEmptyString, CT_CARD), True, False);
		else
			setcard(getstack()->getchild(CT_PREV, kOXTEmptyString, CT_CARD), True, False);
		return True;
	case XK_Right:
		if (mode >= WM_PULLDOWN || !OXTInterfaceControlSettings() . navigation_arrows)
			return False;
		if (OXTInputGetModifiers() & MS_CONTROL)
			setcard(getstack()->getchild(CT_LAST, kOXTEmptyString, CT_CARD), True, False);
		else
			setcard(getstack()->getchild(CT_NEXT, kOXTEmptyString, CT_CARD), True, False);
		return True;
	case XK_Up:
		if (mode >= WM_PULLDOWN || !OXTInterfaceControlSettings() . navigation_arrows)
			return False;
		if (OXTInputGetModifiers() & MS_CONTROL)
			OXTRecentCardsGoToEnd(true);
		else
			OXTRecentCardsGo(-1);
		return True;
	case XK_Down:
		if (mode >= WM_PULLDOWN || !OXTInterfaceControlSettings() . navigation_arrows)
			return False;
		if (OXTInputGetModifiers() & MS_CONTROL)
			OXTRecentCardsGoToEnd(false);
		else
			OXTRecentCardsGo(1);
		return True;
	case XK_Return:
	case XK_KP_Enter:
		if (!(OXTInputGetModifiers() & (MS_MOD1 | MS_CONTROL)))
		{
			OXTButton *bptr = curcard->getdefbutton();

			if (bptr != NULL)
			{
				bptr->activate(False, 0);
				return True;
			}
		}
		break;
	default:
		break;
	}
	if (OXTThemeGetLook() != LF_MOTIF && OXTInputGetModifiers() & MS_CONTROL)
		switch (key)
		{
		case XK_C:
		case XK_c:
			if (OXTImage *t_image = OXTImage::getactive())
			{
				t_image->copyimage();
				return True;
			}
			return OXTSelectedObjectsCopyByKey();
		case XK_V:
		case XK_v:
			OXTDefaultStackSet(OXTTopStackGet());
			return OXTdispatcher -> dopaste(optr);
		case XK_X:

		case XK_x:

			if (OXTImage *t_image = OXTImage::getactive())
			{
				t_image->cutimage();
				return True;
			}
			return OXTSelectedObjectsCutByKey();
		case XK_Z:
		case XK_z:
			return OXTUndoPerform();
		}
	uint2 i;
	
	// Does this keypress correspond to a mnemonic letter?
	// The comparison should be case-insensitive for letters
	KeySym t_key;
	t_key = OXTKeySymToLower(key);
	for (i = 0 ; i < nmnemonics ; i++)
	{
		if (mnemonics[i].key == t_key
		        && mnemonics[i].button->isvisible()
		        && !mnemonics[i].button->isdisabled())
		{
			mnemonics[i].button->activate(True, key);
			return True;
		}
	}

	return False;
}

Boolean OXTStack::kup(OXTStringRef p_string, KeySym key)
{
	if (!opened || state & CS_IGNORE_CLOSE)
		return False;
	Boolean done = curcard->kup(p_string, key);
    
	// MW-2014-03-12: [[ Bug 11914 ]] Only fiddle with scrolling and such
	//   if this is an engine menu.
	if (m_is_menu && menuheight && (rect.height != menuheight || menuy != 0))
		scrollintoview();
	
	return done;
}

Boolean OXTStack::mfocus(int2 x, int2 y)
{
	if (state & CS_MENU_ATTACHED)
		return OXTObject::mfocus(x, y);
	if (!opened || state & CS_IGNORE_CLOSE)
		return False;
	//XCURSORS
	if ( !cursoroverride )
		setcursor(getcursor(), False);
	
	// MW-2014-03-12: [[ Bug 11914 ]] Only fiddle with scrolling and such
	//   if this is an engine menu.
	if (m_is_menu && menuheight && (rect.height != menuheight || menuy != 0))
	{
		OXTControl *cptr = curcard->getmfocused();
		if (x < rect.width || (cptr != NULL && !cptr->getstate(CS_SUBMENU)))
		{
			uint1 oldmode = scrollmode;
			if (menuy < 0 && y < MENU_ARROW_SIZE >> 1)
			{
				if (y < 0)
					scrollmode = SM_PAGEDEC;
				else
					scrollmode = SM_LINEDEC;
				if (oldmode == SM_CLEARED)
					timer(OXTM_internal, NULL);
				x = y = -MAXINT2;
			}
			else
				if (menuy + menuheight > rect.height
				        && y > rect.height - MENU_ARROW_SIZE)
				{
					if (y > rect.height)
						scrollmode = SM_PAGEINC;

					else
						scrollmode = SM_LINEINC;
					if (oldmode == SM_CLEARED)
						timer(OXTM_internal, NULL);
					x = y = -MAXINT2;
				}
				else
					if (scrollmode != SM_CLEARED)
					{
						OXTscreen->cancelmessageobject(curcard, OXTM_internal);
						scrollmode = SM_CLEARED;
					}
		}
	}
	return curcard->mfocus(x, y);
}

void OXTStack::mfocustake(OXTControl *target)
{
	if (!opened || state & CS_IGNORE_CLOSE)
		return;
	curcard->mfocustake(target);
}

void OXTStack::munfocus(void)
{
	if (OXTInputGetMouseStack() == this)
		OXTInputSetMouseStack(nil);
	if (curcard != 0)
	{
		if (gettool(this) != T_SELECT)
			curcard->munfocus();
		if (ibeam != 0 && !curcard->getgrab())
			ibeam = 0;
	}
}

void OXTStack::mdrag(void)
{
	if (!opened || state & CS_IGNORE_CLOSE)
		return;
	curcard -> mdrag();
}

Boolean OXTStack::mdown(uint2 which)
{
	if (state & CS_MENU_ATTACHED)
		return OXTObject::mdown(which);
	if (!opened || state & CS_IGNORE_CLOSE)
		return False;
	return curcard->mdown(which);
}

Boolean OXTStack::mup(uint2 which, bool p_release)
{
	if (state & CS_MENU_ATTACHED)
		return OXTObject::mup(which, p_release);
	if (!opened || state & CS_IGNORE_CLOSE)
		return False;
	Boolean handled = curcard->mup(which, p_release);
	// MW-2010-07-06: [[ Bug ]] We should probably only mfocus the card if this
	//   stack is still the mouse stack.
	if (opened && mode < WM_PULLDOWN && OXTInputGetMouseStack() == this)
		curcard->mfocus(OXTInputGetMouseX(), OXTInputGetMouseY());
	return handled;
}

Boolean OXTStack::doubledown(uint2 which)
{
	if (!opened || state & CS_IGNORE_CLOSE)
		return False;
	return curcard->doubledown(which);
}

Boolean OXTStack::doubleup(uint2 which)
{
	if (!opened || state & CS_IGNORE_CLOSE)
		return False;
	return curcard->doubleup(which);
}

void OXTStack::timer(OXTNameRef mptr, OXTParameter *params)
{
	if (OXTNameIsEqualToCaseless(mptr, OXTM_internal))
	{
		if (scrollmode == SM_PAGEDEC || scrollmode == SM_LINEDEC)
		{
			int2 newoffset = controls->getrect().height;
			if (-menuy < newoffset)
			{
				newoffset = -menuy;
				scrollmode = SM_CLEARED;
			}
			scrollmenu(newoffset, True);
		}
		else if (scrollmode == SM_PAGEINC || scrollmode == SM_LINEINC)
			{
				int2 newoffset = -controls->getrect().height;
				if (menuy + menuheight + newoffset < rect.height)
				{
					newoffset = rect.height - menuy - menuheight;
					scrollmode = SM_CLEARED;
				}
				scrollmenu(newoffset, True);
			}
		if (scrollmode == SM_PAGEINC || scrollmode == SM_PAGEDEC)
			OXTscreen->addtimer(this, OXTM_internal, OXTInterfaceRateSettings() . sync_rate);
		else
			if (scrollmode == SM_LINEINC || scrollmode == SM_LINEDEC)
				OXTscreen->addtimer(this, OXTM_internal, OXTInterfaceRateSettings() . repeat_rate);
	}
	else if (OXTNameIsEqualToCaseless(mptr, OXTM_idle))
		{
			if (opened && hasownhandler(HH_IDLE) && state & CS_KFOCUSED
			        && getstack()->gettool(this) == T_BROWSE)
			{
				external_idle();
				if (message(mptr, params, True, True) == ES_ERROR)
					senderror();
				else
					OXTscreen->addtimer(this, OXTM_idle, OXTInterfaceRateSettings() . idle_rate);
			}
		}
		else
			OXTObject::timer(mptr, params);
}

OXTRectangle OXTStack::getrectangle(bool p_effective) const
{
    if (!p_effective)
        return getrect();
    
    return getwindowrect();
}

void OXTStack::applyrect(const OXTRectangle &nrect)
{
	// IM-2013-09-30: [[ FullscreenMode ]] allow setrect on mobile,
	// which now has an effect on fullscreen scaled stacks

	// IM-2013-09-23: [[ FullscreenMode ]] Use view to determine adjusted stack size
	OXTRectangle t_new_rect;
	OXTRectangle t_view_rect;
	OXTGAffineTransform t_transform;
	// IM-2014-01-16: [[ StackScale ]] Get new rect size from view
	view_calculate_viewports(nrect, t_new_rect, t_view_rect, t_transform);
	
	if (rect.x != t_new_rect.x || rect.y != t_new_rect.y)
		state |= CS_BEEN_MOVED;

	OXTRectangle oldrect = rect;
	rect = t_new_rect;
	
	// IM-2013-09-30: [[ FullscreenMode ]] update old_rect when modifying the stack rect
	// OXT-Beyond: unless the stack fills the screen without a fullscreenMode.
	// It has the screen's rect then, whatever a script sets, and the rect that
	// it had before when it leaves full screen, as the dictionary says. It
	// stayed as large as the screen when a script had set its rect meanwhile
	if (!view_getfullscreen() || view_getfullscreenmode() != kOXTStackFullscreenResize)
		old_rect = rect;
	else
		m_view_rect_was_set = true;
	
	menuy = menuheight = 0;
	if (opened && haswindow())
	{
		// MW-2014-03-12: [[ Bug 11914 ]] Only fiddle with scrolling and such
		//   if this is an engine menu.
		if (m_is_menu && (mode == WM_PULLDOWN || mode == WM_OPTION))
		{
			rect.x = oldrect.x;
			rect.y = oldrect.y;
			menuheight = minheight = maxheight = rect.height;
		}

		// MW-2011-08-18: [[ Redraw ]] Update to use redraw.
		if (OXTRedrawIsScreenLocked())
		{
			state |= CS_NEED_RESIZE;
			OXTRedrawScheduleUpdateForStack(this);
		}
		else
			setgeom();
	}
	else
	{
		// IM-2014-01-16: [[ StackView ]] Ensure view is updated with new stack rect
		view_setstackviewport(nrect);
	}
	
	// MW-2012-10-23: [[ Bug 10461 ]] Make sure we do this *after* the stack has been resized
	//   otherwise we get cases where the card size isn't updated.
	// MW-2012-10-04: [[ Bug 10420 ]] If we have a card then make sure we sync the
	//   stack size to it.
	if (curcard != nil)
		resize(oldrect . width, oldrect . height);
}

bool OXTStack::isdeletable(bool p_check_flag)
{
    // MW-2012-10-26: [[ Bug 9918 ]] If 'cantDelete' is set, then don't delete the stack. Also
    //   make sure we throw an error.
    if (!parent || getscriptdepth() != 0 ||
        (p_check_flag && getflag(F_S_CANT_DELETE)) ||
        OXTdispatcher->gethome() == this || this -> isediting() ||
        OXTdispatcher->getmenu() == this || OXTMenusGetMenuObject() == this)
    {
        OXTAutoValueRef t_long_name;
        getnameproperty(P_LONG_NAME, 0, &t_long_name);
        OXTeerror->add(EE_OBJECT_CANTREMOVE, 0, 0, *t_long_name);
        return false;
    }
    
    if (cards != nil)
    {
        OXTCard *t_card;
        t_card = cards;
        do
        {
            // we should be able to remove a stack
            // that has cantDelete cards
            
            // ensure we don't iterate controls twice
            // by calling isdeletable on the card
            if (!t_card->OXTObject::isdeletable(false))
                return false;
            
            t_card = t_card -> next();
        }
        while(t_card != cards);
    }
    
    if (controls != nil)
    {
        OXTControl *t_control;
        t_control = controls;
        do
        {
            // we should be able to remove a stack
            // that has cantDelete groups
            if (!t_control->isdeletable(false))
                return false;
            
            t_control = t_control -> next();
        }
        while(t_control != controls);
    }
    
    if (substacks != nil)
    {
        OXTStack *t_stack = substacks;
        do
        {
            // we should be able to delete a mainstack from
            // memory that has cantDelete substacks
            if (!t_stack->isdeletable(false))
                return false;
            
            t_stack = t_stack->next();
        }
        while (t_stack != substacks);
    }

    return true;
}

Boolean OXTStack::dodel()
{
    // When a menu is open it gets all events, until it closes. It can't do that any more when
    // its button is in this stack, or when the stack is the menu, or one that an item of it has
    // opened. The menu of anything else stays open: this may be a stack that a timer deletes
    OXTObject *t_menu = OXTdispatcher->getmenu();
    if (t_menu == nil || t_menu->getstack() == this || t_menu->hasmenu(this) ||
        (opened && mode >= WM_PULLDOWN && mode <= WM_CASCADE))
    {
        OXTscreen->ungrabpointer();
        OXTdispatcher->removemenu();
    }
    
    setstate(True, CS_DELETE_STACK);
    
    // Then a handler of one of the messages that close() sends deletes the stack
    bool t_is_closing;
    t_is_closing = getstate(CS_IGNORE_CLOSE);
    
    if (opened)
    {
        // MW-2007-04-22: [[ Bug 4203 ]] Coerce the flags to include F_DESTROY_WINDOW to ensure we don't
        //   get system resource accumulation in a tight create/destroy loop.
        flags |= F_DESTROY_WINDOW;
        close();
    }
    
    OXTAttachedMenuIsDeleted(this);
    
    OXTObjectDeletion t_deletion(this);
    if (OXTObjectDeletion::sends(this, OXTM_delete_stack))
    {
        if (curcard != NULL)
            curcard->message(OXTM_delete_stack);
        else if (cards != NULL)
            cards->message(OXTM_delete_stack);
    }
    
    // A handler of these messages has deleted the stack already
    if (isdeleted())
        return False;
    
    // When the handler returns to close(), it can't do this any more. (One of the
    // messages about the focus that this sends may do the same once more)
    if (t_is_closing && opened)
    {
        finishclosing();
        if (isdeleted())
            return False;
    }
    
    // Nor can the card that setcard() is just leaving close itself, when this
    // happens in the last messages about its focus
    if (cards != NULL)
    {
        OXTMessagesLocked t_locked;
        OXTCard *t_card = cards;
        do
        {
            t_card -> close();
            t_card = t_card -> next();
        }
        while (t_card != cards);
    }
    
    notifyattachments(kOXTStackAttachmentEventDeleting);
    
    if (haswindow())
    {
        stop_externals();
        destroywindow();
    }
    
    removereferences();
        
    // OXTObject now does things on del(), so we must make sure we finish by
    // calling its implementation.
    return OXTObject::del(true);
}

Boolean OXTStack::del(bool p_check_flag)
{
    if (!isdeletable(p_check_flag))
	   return False;

    OXTObjectKeeper t_keeper(this);

    while (substacks)
    {
        /* When a substack is deleted it removes itself from its mainstack,
         * however it isn't actually destroyed - it must be explicitly
         * scheduled for deletion. */
        OXTStack *t_substack = substacks;
        if (t_substack -> del(false))
        {
            /* Schedule the substack for deletion */
            t_substack->scheduledelete();
        }
        else if (!t_substack->isdeleted())
            return False;
        
        if (isdeleted())
            return False;
    }
    
    return dodel();
}

void OXTStack::removereferences()
{
    if (controls != NULL)
    {
        OXTControl *t_control = controls;
        do
        {   t_control -> removereferences();
            t_control = t_control -> next();
        }
        while(t_control != controls);
    }
    
    if (aclips != NULL)
    {
        OXTAudioClip *t_aclip = aclips;
        do
        {   t_aclip -> removereferences();
            t_aclip = t_aclip -> next();
        }
        while(t_aclip != aclips);
    }
    
    if (vclips != NULL)
    {
        OXTVideoClip *t_vclip = vclips;
        do
        {   t_vclip -> removereferences();
            t_vclip = t_vclip -> next();
        }
        while(t_vclip != vclips);
    }
    
    if (cards != NULL)
    {
        OXTCard *t_card = cards;
        do
        {   t_card -> removereferences();
            t_card = t_card -> next();
        }
        while(t_card != cards);
    }
    
    if (OXTdispatcher->ismainstack(this))
    {
        OXTdispatcher->removestack(this);
    }
    else if (OXTdispatcher->is_transient_stack(this))
    {
        OXTdispatcher->remove_transient_stack(this);
    }
    else if (this == OXTTemplatesGetStack())
    {
        // (it is on none)
    }
    else if (parent->gettype() == CT_STACK)
    {
        remove(parent.GetAs<OXTStack>()->substacks);
        // MW-2012-09-07: [[ Bug 10372 ]] If the stack no longer has substacks then make sure we
        //   undo the extraopen.
        if (parent.GetAs<OXTStack>()->substacks == nil)
            parent.GetAs<OXTStack>()->extraclose(true);
    }
    else
    {
        // One of the above conditions should always be true
        OXTUnreachable();
    }
    
    OXTCurrentStacksForget(this);
    
    // MW-2008-10-28: [[ ParentScripts ]] If this stack has its 'has parentscripts'
    //   flag set, flush the parentscripts table.
    if (getextendedstate(ECS_HAS_PARENTSCRIPTS))
        OXTParentScript::FlushStack(this);
    
    if (needs != NULL)
    {
        while (nneeds--)
            needs[nneeds]->removelink(this);
        
        delete[] needs; // OXT-Beyond: (an array)
        needs = NULL;
    }

    OXTMessagePathStopUsing(this);
    
    OXTStackGetHost() -> ForgetEvents(this);
    
    OXTObject::removereferences();
}

void OXTStack::paste(void)
{
	if (OXTdispatcher -> findstackname(getname()) != NULL)
	{
		unsigned int t_index;
		t_index = 1;

		OXTStringRef t_old_name;
		t_old_name = !isunnamed() ? OXTNameGetString(getname()) : OXTSTR("Unnamed");

		OXTNameRef t_name;
		t_name = OXTValueRetain(kOXTEmptyName);
		
		for(;;)
		{
			OXTAutoStringRef t_new_name;
			if (t_index == 1)
				/* UNCHECKED */ OXTStringFormat(&t_new_name, "Copy of %@", t_old_name);
			else
				/* UNCHECKED */ OXTStringFormat(&t_new_name, "Copy (%d) of %@", t_index, t_old_name);
			
			OXTValueRelease(t_name);
			/* UNCHECKED */ OXTNameCreate(*t_new_name, t_name);
			
			if (OXTdispatcher -> findstackname(t_name) == NULL)
				break;
			t_index += 1;
		}
		
		setname(t_name);
		OXTValueRelease(t_name);
	}

	// MW-2007-12-11: [[ Bug 5441 ]] When we paste a stack, it should be parented to the home
	//   stack, just like when we create a whole new stack.
	parent = OXTdispatcher -> gethome();
	OXTdispatcher -> appendstack(this);

	positionrel(OXTDefaultStackGet()->rect, OP_CENTER, OP_MIDDLE);
	open();
}

OXTStackHandle OXTStack::getstack()
{
	return GetHandle();
}

/* OXT-Beyond: whether the dynamic card's path, once a message takes it,
 * passes through p_stack: the dynamic card's own stack, or a stack that
 * one passes its messages to (its mainstack, the home stack). */
static bool OXTStackIsOnDynamicPath(OXTStack *p_stack)
{
	OXTObject *t_object = OXTMessagePathGetDynamicCard() -> getparent();
	while (t_object != nil && t_object -> gettype() == CT_STACK)
	{
		if (t_object == p_stack)
			return true;
		t_object = t_object -> getparent();
	}
	return false;
}

Exec_stat OXTStack::handle(Handler_type htype, OXTNameRef message, OXTParameter *params, OXTObject *passing_object)
{
	if (!opened)
	{
		if (!haswindow() && !OXTNameIsEqualToCaseless(message, OXTM_start_up)
#ifdef _MACOSX
		        && !(state & CS_DELETE_STACK))
#else
				&& !OXTStringIsEmpty(externalfiles) && !(state & CS_DELETE_STACK))
#endif
		{
			// IM-2014-01-16: [[ StackScale ]] Ensure view has the current stack rect
			view_setstackviewport(rect);
			createwindow();
		}
	}

	// MW-2009-01-28: [[ Bug ]] Card and stack parentScripts don't work.
	// First attempt to handle the message with the script and parentScript of this
	// object.
	Exec_stat stat;
	stat = ES_NOT_HANDLED;
	bool t_dynamic_after, t_dynamic_card;
	t_dynamic_after = false;
	t_dynamic_card = false;
	OXTCardHandle t_static_card;
	if (!OXTMessagePathIsDynamic() || OXTMessagePathGetDynamicCard()->getparent() == this)
	{
		// OXT-Beyond: a message on its way up from a card of this stack, or
		//   sent to the stack itself, goes on to the card of this stack that
		//   a handler went to (below). The card it came up from, if it came
		//   from one, is the card the message has already been through.
		if (OXTMessagePathIsDynamic() && ishypertalkcompatible() &&
			(passing_object == this ||
			 (passing_object != nil && passing_object -> gettype() == CT_CARD)))
		{
			t_dynamic_card = true;
			if (passing_object != this)
				t_static_card = static_cast<OXTCard *>(passing_object);
		}
		stat = handleself(htype, message, params);
	}
	else if (passing_object != nil && ishypertalkcompatible() && !OXTStackIsOnDynamicPath(this))
	{
		// OXT-Beyond: in HyperCard the dynamic path came after the stack of
		//   the static path: a handler that had gone to a card of another
		//   stack still sent its messages through its own object, card,
		//   background and stack first, and then through the card it had
		//   gone to, that card's background and stack, and Home. So in a
		//   stack whose hyperTalkCompatible is true, the message is handled
		//   here first (the script, its behavior and the externals below),
		//   and goes on to the dynamic card after (below), where it would
		//   otherwise go on to the dynamic card instead of this stack.
		stat = handleself(htype, message, params);
		t_dynamic_after = true;
	}
	else if (passing_object != nil)
	{
		// MW-2011-06-20:  If dynamic path is enabled, and this stack is not the parent
		//   of the dynamic card then instead of passing through this stack, we pass
		//   through the dynamic card (which will then pass through this stack).
		OXTMessagePathEndDynamic();
		stat = OXTMessagePathGetDynamicCard()->handle(htype, message, params, this);
		return stat;
	}

	if (((passing_object != nil && stat == ES_PASS) || stat == ES_NOT_HANDLED) && m_externals != nil)
	{
        // TODO[19681]: This can be removed when all engine messages are sent with
        // target.
        bool t_target_was_valid = OXTMessagePathGetTarget().IsValid();
        
		Exec_stat oldstat = stat;
		stat = m_externals -> Handle(this, htype, message, params);
		if (oldstat == ES_PASS && stat == ES_NOT_HANDLED)
			stat = ES_PASS;
        if (stat == ES_PASS || stat == ES_NOT_HANDLED)
        {
            if (t_target_was_valid && !OXTMessagePathGetTarget().IsValid())
            {
                stat = ES_NORMAL;
            }
        }
	}

	// OXT-Beyond: then the dynamic path (see above), which goes on from the
	//   dynamic card's stack to Home. If a handler here deleted the dynamic
	//   card, the message goes on from this stack, with no dynamic path.
	if (t_dynamic_after && (stat == ES_PASS || stat == ES_NOT_HANDLED))
	{
		OXTMessagePathEndDynamic();
		if (OXTCard *t_dynamic = OXTMessagePathGetDynamicCard())
		{
			Exec_stat oldstat = stat;
			stat = t_dynamic->handle(htype, message, params, this);
			if (oldstat == ES_PASS && stat == ES_NOT_HANDLED)
				stat = ES_PASS;
			if (stat == ES_ERROR)
				OXTUncaughtErrorLeaves(this);
			return stat;
		}
	}

	// OXT-Beyond: HyperCard's dynamic path also took in a card of the
	//   handler's own stack that it had gone to: a message that reached the
	//   stack unhandled went on to the card the handler had gone to and
	//   those of that card's backgrounds it had not been through
	//   (OXTCard::handledynamic), and then to Home, no object getting it
	//   twice. So in a stack whose hyperTalkCompatible is true, it goes on so
	//   here, and the dynamic path is done. Otherwise, with a home stack (in
	//   the IDE), Home sends it on to the card gone to, which sends it
	//   through that card's backgrounds and this stack a second time, and
	//   without one (in a standalone), it never reaches that card at all.
	if (t_dynamic_card && (stat == ES_PASS || stat == ES_NOT_HANDLED))
	{
		OXTMessagePathEndDynamic();
		if (OXTCard *t_dynamic = OXTMessagePathGetDynamicCard())
		{
			Exec_stat oldstat = stat;
			stat = t_dynamic->handledynamic(htype, message, params,
			                                t_static_card.IsValid() ? t_static_card.Get() : nil);
			if (oldstat == ES_PASS && stat == ES_NOT_HANDLED)
				stat = ES_PASS;
		}
	}

	// MW-2011-06-30: Cleanup of message path - this clause handles the transition
	//   through the home stack to dispatcher.
	if (passing_object != nil && (stat == ES_PASS || stat == ES_NOT_HANDLED) && parent)
	{
		Exec_stat oldstat = stat;
		if (OXTModeHasHomeStack() || parent != OXTdispatcher -> gethome() || !OXTdispatcher->ismainstack(this))
		{
			// If the engine variant has a home stack (server / development) then we pass
			// to parent.
			// Otherwise we are one of the following:
			//   1) a substack of a stack which is not the home stack (parent != gethome()).
			//   2) the home stack (parent != gethome())
			//   3) a substack of the home stack (parent == gethome(), ismainstack() == false)
			// In all cases we want to pass to parent.
			stat = parent->handle(htype, message, params, this);
		}
		else if (parent->getparent() != NULL)
		{
			// It should be impossible for parent -> getparent() to be NULL. In any case, this
			// should always be OXTdispatcher so we want to do this.
			stat = parent->getparent()->handle(htype, message, params, this);
		}
		if (oldstat == ES_PASS && stat == ES_NOT_HANDLED)
			stat = ES_PASS;
	}

	if (stat == ES_ERROR)
		OXTUncaughtErrorLeaves(this);

	return stat;
}

void OXTStack::recompute()
{
	if (curcard != NULL)
		curcard->recompute();
}

void OXTStack::toolchanged(Tool p_new_tool)
{
    if (curcard != NULL)
        curcard->toolchanged(p_new_tool);
}

void OXTStack::OnViewTransformChanged()
{
	if (curcard != nil)
		curcard->OnViewTransformChanged();
}

void OXTStack::OnAttach()
{
	if (curcard != nil)
		curcard->OnAttach();
}

void OXTStack::OnDetach()
{
	if (curcard != nil)
		curcard->OnDetach();
}

///////////////////////////////////////////////////////////////////////////////

void OXTStack::loadexternals(void)
{
    notifyattachments(kOXTStackAttachmentEventRealizing);
    
	if (OXTStringIsEmpty(externalfiles) || m_externals != NULL || !OXTSecureModeCanAccessExternal())
		return;

	m_externals = new (nothrow) OXTExternalHandlerList;

	OXTAutoArrayRef t_array;
	/* UNCHECKED */ OXTStringSplit(externalfiles, OXTSTR("\n"), nil, kOXTStringOptionCompareExact, &t_array);
	uindex_t t_count;
	t_count = OXTArrayGetCount(*t_array);
	for (uindex_t i = 0; i < t_count; i++)
	{
		OXTValueRef t_val;
		/* UNCHECKED */ OXTArrayFetchValueAtIndex(*t_array, i + 1, t_val);
		m_externals->Load((OXTStringRef)t_val);
	}

	// If the handler list is empty, then delete the object - thus preventing
	// its use in OXTStack::handle.
	if (m_externals -> IsEmpty())
	{
		delete m_externals;
		m_externals = nil;
}
}

void OXTStack::unloadexternals(void)
{
    notifyattachments(kOXTStackAttachmentEventUnrealizing);
    
	if (m_externals == NULL)
		return;

	delete m_externals;
	m_externals = NULL;
}

// The stack begins to use a window that was made or taken for it, and is about to give it up
void OXTStack::start_externals(void)
{
	loadexternals();
	m_window->Attach();
}

void OXTStack::stop_externals(void)
{
	m_window->Detach();
	unloadexternals();
}

// MW-2011-09-20: [[ Collision ]] The stack's shape is its rect. At some point it
//   might be need to update this to include the windowmask...
bool OXTStack::lockshape(OXTObjectShape& r_shape)
{
	r_shape . type = kOXTObjectShapeRectangle;
	
	// Object shapes are in card-relative co-ords.
	r_shape . bounds = OXTRectangleMake(0, 0, rect . width, rect . height);
	
	// IM-2014-01-08: [[ StackScale ]] convert stack coords to card coords
	r_shape . bounds = OXTRectangleGetTransformedBounds(r_shape . bounds, OXTGAffineTransformInvert(gettransform()));
	
	r_shape . rectangle = r_shape . bounds;
	
	return true;
}

void OXTStack::unlockshape(OXTObjectShape& p_shape)
{
}

bool OXTStack::changeextendedstate(bool setting, uint32_t mask)
{
	if (setting && !(f_extended_state & mask))
	{
		f_extended_state |= mask;
		return true;
	}
	
	if (!setting && (f_extended_state & mask))
	{
		f_extended_state &= ~mask;
		return true;
	}

	return false;
}

OXTRectangle OXTStack::getwindowrect(void) const
{
	if (!haswindow())
		return rect;
		
	OXTRectangle t_rect;
	OXTGAffineTransform t_transform;
	t_rect = view_getwindowrect(t_transform);
	
	// IM-2014-01-23: [[ HiDPI ]] Use inverse view transform to get stack coords
	// IM-2014-07-14: [[ Bug 12765 ]] Don't use the stack transform as this should be in view coords.
	return OXTRectangleGetTransformedBounds(t_rect, OXTGAffineTransformInvert(t_transform));
}

//////////

void OXTStack::constrain(OXTPoint p_size, OXTPoint& r_new_size)
{
	r_new_size . x = OXTMax(minwidth, OXTMin(maxwidth, p_size . x));
	r_new_size . y = OXTMax(minheight, OXTMin(maxheight, p_size . y));
}

//////////

void OXTStack::openwindow(Boolean p_override)
{
	if (haswindow())
	{
		// IM-2014-09-23: [[ Bug 13349 ]] Sync geometry to window before opening.
		view_update_geometry();
		m_window->Open(p_override);
	}
}

//////////

// MW-2014-09-30: [[ ScriptOnlyStack ]] Sets the stack as script only with the given script.
void OXTStack::setasscriptonly(OXTStringRef p_script)
{
    OXTExecContext ctxt(nil,nil,nil);
    /* UNCHECKED */ SetScript(ctxt, p_script);
    
    m_is_script_only = true;
    
    // Make sure we have at least one card.
    if (cards == NULL)
    {
        curcard = cards = OXTTemplatesGetCard()->clone(False, False);
        cards->setparent(this);
    }
}

OXTPlatformControlType OXTStack::getcontroltype()
{
    OXTPlatformControlType t_type;
    t_type = OXTObject::getcontroltype();
    
    if (t_type != kOXTPlatformControlTypeGeneric)
        return t_type;
    else
        return kOXTPlatformControlTypeWindow;
}

OXTPlatformControlPart OXTStack::getcontrolsubpart()
{
    return kOXTPlatformControlPartNone;
}

//////////

void OXTStack::startparsingscript(OXTObject *p_object, OXTDataRef& r_data)
{
    unichar_t *t_unicode_string;
    uint32_t t_length;
    /* UNCHECKED */ OXTStringConvertToUnicode(p_object->_getscript(), t_unicode_string, t_length);
    /* UNCHECKED */ OXTDataCreateWithBytesAndRelease((byte_t *)t_unicode_string, (t_length + 1) * 2, r_data);
}

void OXTStack::stopparsingscript(OXTObject *p_object, OXTDataRef p_data)
{
    OXTValueRelease(p_data);
}

////////////////////////////////////////////////////////////////////////////////

// (stacksecurity.h)
bool OXTStackSecurityCreateStack(OXTStack *&r_stack)
{
	r_stack = new (nothrow) OXTStack();
	return r_stack != nil;
}

bool OXTStackSecurityCopyStack(const OXTStack *p_stack, OXTStack *&r_copy)
{
	r_copy = new (nothrow) OXTStack(*p_stack);
	return r_copy != nil;
}
