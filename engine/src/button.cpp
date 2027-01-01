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
   Seth Morrow (2026), Mark Wieder (2026), Emily-Elizabeth Howard (2026) and
   Tom Perry (2026); its Git history and CHANGELOG.md say what changed. */

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "oxtio.h"


#include "sellst.h"
#include "util.h"
#include "font.h"
#include "date.h"
#include "dispatch.h"
#include "dragdrop.h"
#include "stack.h"
#include "card.h"
#include "card-host.h"
#include "control-host.h"
#include "group.h"
#include "cdata.h"
#include "image.h"
#include "button.h"
#include "field.h"
#include "stacklst.h"
#include "undolst.h"
#include "controldrag.h"
#include "oxterror.h"
#include "param.h"
#include "parentscript.h"
#include "globals.h"
#include "inputstate.h"
#include "menukeys.h"
#include "menustate.h"
#include "templateobjects.h"
#include "interface-settings.h"
#include "oxttheme.h"
#include "osspec.h"
#include "redraw.h"
#include "menuparse.h"
#include "object-host.h"
#include "objptr.h"

#include "exec.h"
#include "nomemory.h"


uint2 OXTButton::mnemonicoffset = 1;
OXTRectangle OXTButton::optionrect = {0, 0, 12, 8};
uint4 OXTButton::clicktime;
uint32_t OXTButton::scriptclick;
uint2 OXTButton::menubuttonheight = 4;
Boolean OXTButton::starthilite;
uint2 OXTButton::starttab;
OXTImage *OXTButton::macrb = NULL;
OXTImage *OXTButton::macrbtrack = NULL;
OXTImage *OXTButton::macrbhilite = NULL;
OXTImage *OXTButton::macrbhilitetrack = NULL;
uint2 OXTButton::focusedtab = MAXUINT2;

const Keynames OXTButton::button_keys[] =
    {
        {XK_F1, "f1"},
        {XK_F2, "f2"},
        {XK_F3, "f3"},
        {XK_F4, "f4"},
        {XK_F5, "f5"},
        {XK_F6, "f6"},
        {XK_F7, "f7"},
        {XK_F8, "f8"},
        {XK_F9, "f9"},
        {XK_F10, "f10"},
        {XK_F11, "f11"},
        {XK_L1, "l1"},
        {XK_F12, "f12"},
        {XK_L2, "l2"},
        {XK_F13, "f13"},
        {XK_L3, "l3"},
        {XK_F14, "f14"},
        {XK_L4, "l4"},
        {XK_F15, "f15"},
        {XK_L5, "l5"},
        {XK_F16, "f16"},
        {XK_L6, "l6"},
        {XK_F17, "f17"},
        {XK_L7, "l7"},
        {XK_F18, "f18"},
        {XK_L8, "l8"},
        {XK_F19, "f19"},
        {XK_L9, "l9"},
        {XK_F20, "f20"},
        {XK_L10, "l10"},
        {XK_F21, "f21"},
        {XK_R1, "r1"},
        {XK_F22, "f22"},
        {XK_R2, "r2"},
        {XK_F23, "f23"},
        {XK_R3, "r3"},
        {XK_F24, "f24"},
        {XK_R4, "r4"},
        {XK_F25, "f25"},
        {XK_R5, "r5"},
        {XK_F26, "f26"},
        {XK_R6, "r6"},
        {XK_F27, "f27"},
        {XK_R7, "r7"},
        {XK_F28, "f28"},
        {XK_R8, "r8"},
        {XK_F29, "f29"},
        {XK_R9, "r9"},
        {XK_F30, "f30"},
        {XK_R10, "r10"},
        {XK_F31, "f31"},
        {XK_R11, "r11"},
        {XK_F32, "f32"},
        {XK_R12, "r12"},
        {XK_R13, "r13"},
        {XK_F33, "f33"},
        {XK_F34, "f34"},
        {XK_R14, "r14"},
        {XK_F35, "f35"},
        {XK_R15, "r15"},
        {XK_BackSpace, "backspace"},
        {XK_Tab, "tab"},
        {XK_Linefeed, "linefeed"},
        {XK_Clear, "clear"},
        {XK_Return, "return"},
        {XK_Pause, "pause"},
        {XK_Scroll_Lock, "scroll_lock"},
        {XK_Sys_Req, "sys_req"},
        {XK_Escape, "escape"},
        {XK_Delete, "delete"},
        {XK_Home, "home"},
        {XK_Left, "left"},
        {XK_Up, "up"},
        {XK_Right, "right"},
        {XK_Down, "down"},
        {XK_End, "end"},
        {XK_Prior, "page_up"},
		{XK_Prior, "pgup"},
        {XK_Next, "page_down"},
		{XK_Next, "pgdown"},
        {XK_Begin, "begin"},
        {XK_Select, "select"},
        {XK_Print, "print"},
        {XK_Execute, "execute"},
        {XK_Insert, "insert"},
        {XK_Undo, "undo"},
        {XK_Redo, "redo"},
        {XK_Menu, "menu"},
        {XK_Find, "find"},
        {XK_Cancel, "cancel"},
        {XK_Break, "break"},
        {XK_Mode_switch, "mode_switch"},
        {XK_script_switch, "script_switch"},
        {XK_Num_Lock, "num_lock"},
        {XK_osfHelp, "help"},
        {XK_KP_Space, "kp_space"},
        {XK_KP_Tab, "kp_tab"},
        {XK_KP_Enter, "kp_enter"},
		{XK_KP_Enter, "enter"},
        {XK_KP_F1, "kp_f1"},
        {XK_KP_F2, "kp_f2"},
        {XK_KP_F3, "kp_f3"},
        {XK_KP_F4, "kp_f4"},
        {XK_KP_Begin, "kp_begin"},
        {XK_KP_Home, "kp_home"},
        {XK_KP_Left, "kp_left"},
        {XK_KP_Up, "kp_up"},
        {XK_KP_Right, "kp_right"},
        {XK_KP_Down, "kp_down"},
        {XK_KP_End, "kp_end"},
        {XK_KP_Insert, "kp_insert"},
        {XK_KP_Delete, "kp_delete"},
        {XK_KP_Prior, "kp_page_up"},
        {XK_KP_Next, "kp_page_down"},
        {XK_KP_Equal, "kp_equal"},
        {XK_KP_Multiply, "kp_multiply"},
        {XK_KP_Add, "kp_add"},
        {XK_KP_Separator, "kp_separator"},
        {XK_KP_Subtract, "kp_subtract"},
        {XK_KP_Decimal, "kp_decimal"},
        {XK_KP_Divide, "kp_divide"},
        {XK_KP_0, "kp_0"},
        {XK_KP_1, "kp_1"},
        {XK_KP_2, "kp_2"},
        {XK_KP_3, "kp_3"},
        {XK_KP_4, "kp_4"},
        {XK_KP_5, "kp_5"},
        {XK_KP_6, "kp_6"},
        {XK_KP_7, "kp_7"},
        {XK_KP_8, "kp_8"},
        {XK_KP_9, "kp_9"},
		{XK_space, "space"},
        {0, ""},
    };
	
typedef struct
{
	uint1 modifier;
	uint1 token_length;
	const char *token;
} ModKeyToken;

////////////////////////////////////////////////////////////////////////////////

// The menu of a button closes before the message about it is sent: what was picked, that nothing
// was, or the mouseDown of the menu button beside it. In that message scripts still ask for the
// button (the menuObject). While one of these is there closemenu() leaves it the menu object, and
// the end of the last one forgets it, where the menu is closed by then.
class OXTButton::MenuObjectKeeper
{
public:
	MenuObjectKeeper(OXTButton *p_button)
		: m_button(p_button->GetHandle())
	{
		p_button->menuobjectkeepers++;
	}
	
	~MenuObjectKeeper(void)
	{
		// A script can have deleted it
		if (!m_button.IsValid())
			return;
		
		m_button->menuobjectkeepers--;
		if (m_button->menuobjectkeepers == 0 && !m_button->getstate(CS_SUBMENU | CS_MENU_ATTACHED))
			OXTMenusForgetMenuObject(m_button);
	}
	
private:
	OXTButtonHandle m_button;
};

OXTButton::OXTButton()
{
	flags |= F_STANDARD | F_TRAVERSAL_ON | F_HILITE_BORDER | F_HILITE_FILL
	         | F_SHOW_NAME | F_ALIGN_CENTER | F_AUTO_HILITE
	         | F_ARM_BORDER | F_SHARED_HILITE;
	bdata = NULL;
	icons = NULL;
	label = kOXTEmptyString;
	labelwidth = 0;
	menubutton = Button1;
	menumode = WM_CLOSED;
	menuname = kOXTEmptyName;
	menustring = kOXTEmptyString;
	menuhistory = 1;
	menucontrol = MENUCONTROL_NONE;
	menuobjectkeepers = 0;
	menulines = DEFAULT_MENU_LINES;
	menuhasitemtags = false;
	m_system_menu = NULL;
	entry = NULL;
	tabs = kOXTEmptyArray;
	acceltext = kOXTEmptyString;
	accelkey = accelmods = 0;
	mnemonic = 0;
	family = 0;
	ishovering = False;
    
    // MW-2014-06-19: [[ IconGravity ]] By default buttons use legacy behavior.
    m_icon_gravity = kOXTGravityNone;
	
	m_menu_handler = nil;
}

OXTButton::OXTButton(const OXTButton &bref) : OXTControl(bref)
{
	if (bref.icons != NULL)
	{
		icons = new (nothrow) iconlist;
		memcpy(icons, bref.icons, sizeof(iconlist));
		icons->curicon = NULL;
	}
	else
		icons = NULL;
	bdata = NULL;
	label = *bref.label;
	labelwidth = bref.labelwidth;
	menuhistory = bref.menuhistory;
	menulines = bref.menulines;
	menubutton = bref.menubutton;
	menumode = bref.menumode;
	menuname = *bref.menuname;
	menucontrol = bref.menucontrol;
	menuobjectkeepers = 0;
	menuhasitemtags = bref.menuhasitemtags;
	menustring = *bref.menustring;
	m_system_menu = NULL;
	entry = NULL;
	tabs = kOXTEmptyArray;
	acceltext = *bref.acceltext;
	accelkey = bref.accelkey;
	accelmods = bref.accelmods;
	mnemonic = bref.mnemonic;
	ishovering = False;

	if (bref.bdata != NULL)
	{
		OXTCdata *bptr = bref.bdata;
		do
		{
			OXTCdata *newbdata = new (nothrow) OXTCdata(*bptr);
			newbdata->appendto(bdata);
			bptr = (OXTCdata *)bptr->next();
		}
		while (bptr != bref.bdata);
	}
	family = bref.family;
    
    // MW-2014-06-19: [[ IconGravity ]] Copy the other buttons gravity
    m_icon_gravity = bref.m_icon_gravity;

	m_menu_handler = nil;
}

OXTButton::~OXTButton()
{
	// OK-2009-04-30: [[Bug 7517]] - Ensure the button is actually closed before deletion, otherwise dangling references may still exist,
	// particuarly if the button had icons.
	while (opened)
		close();

	delete icons;
	freemenu(True);
	while (bdata != NULL)
	{
		OXTCdata *bptr = (OXTCdata *)bdata->remove
		                (bdata);
		delete bptr;
	}
}

void OXTButton::removelink(OXTObject *optr)
{
	if (menu.IsBound() && optr == menu)
    {
        OXTMenusForgetMenuObject(this);
        
        menuname . Reset(kOXTEmptyName);
        menu = nil;
    }
}

bool OXTButton::imagechanged(OXTImage *p_image, bool p_deleting)
{
	if (icons != nil && p_image == icons->curicon)
	{
		if (p_deleting)
			icons->curicon = nil;
		layer_redrawall();

		return true;
	}

	return false;
}

Chunk_term OXTButton::gettype() const
{
	return CT_BUTTON;
}

const char *OXTButton::gettypestring()
{
	return OXTbuttonstring;
}

bool OXTButton::visit_self(OXTObjectVisitor* p_visitor)
{
	return p_visitor -> OnButton(this);
}

void OXTButton::open()
{
    OXTControl::open();

	// MW-2011-02-08: [[ Bug 9382 ]] Make sure we reset icons when opening and the state
	//   has changed (i.e. background transition has occurred).
	uint32_t t_old_state;
	t_old_state = state;
	switch(gethilite(0).value)
	{
	case kOXTTristateTrue:
		state |= CS_HILITED;
		state &= ~CS_MIXED;
		break;
	case kOXTTristateFalse:
		state &= ~(CS_HILITED | CS_MIXED);
		break;
	case kOXTTristateMixed:
		state &= ~CS_HILITED;
		state |= CS_MIXED;
		break;
	}
	if (opened == 1 || state != t_old_state)
		reseticon();
	
	if (opened == 1)
	{
		if (getflag(F_DEFAULT))
		{
			getcard() -> setdefbutton(this);
			state |= CS_SHOW_DEFAULT;
		}
		setupmnemonic();
		if (getstyleint(flags) == F_MENU)
		{
			// MW-2011-02-08:[[ Bug 9384 ]] Make sure we don't 'findmenu' for things that don't have them.
			//   i.e. popup/option/cascade types.
			switch (menumode)
			{
			case WM_TOP_LEVEL:
				splittabs();
				break;
			case WM_COMBO:
				createentry();
				break;
			case WM_POPUP:
			case WM_OPTION:
			case WM_CASCADE:
				break;
			default:
				findmenu(true);
				if (!OXTNameIsEmpty(*menuname) && menu.IsValid())
					menu->installaccels(getstack());
				break;
			}
		}
		if (accelkey != 0)
			OXTMenuKeysAdd(this, getstack(), accelkey, accelmods);
	}
}

void OXTButton::close()
{
	OXTControl::close();
	if (opened == 0)
	{
		if (icons != NULL && icons->curicon != NULL)
		{
			icons->curicon->closeshown(false);
			icons->curicon = NULL;
		}
		
		// Always make sure we unlink ourselves from the default button
		// points on card - just in case one isn't updated somewhere else.
		state &= ~CS_SHOW_DEFAULT;
		getcard()->freedefbutton(this);
		
		clearmnemonic();
		tabs . Reset(kOXTEmptyArray);

		// AL-2013-01-13 [[ Bug 11363 ]] Close menu on button close. 
		if (state & CS_SUBMENU)
			closemenu(True, True);

		freemenu(False);
		if (entry != NULL)
		{
			OXTUndoForget();
			deleteentry();
		}
		if (accelkey != 0)
			OXTMenuKeysRemove(this, getstack());

		ishovering = False;
	}
}

void OXTButton::kfocus()
{
	if ((!IsMacLF() || state & CS_SHOW_DEFAULT
	        || flags & F_AUTO_ARM || entry != NULL)
	        && flags & F_TRAVERSAL_ON && !(state & CS_KFOCUSED))
	{
		// (A handler of its field's messages may delete the button)
		OXTObjectKeeper t_keeper(this);

		// Get the current transient rect
		uint2 t_old_trans;
		t_old_trans = gettransient();

		state |= CS_KFOCUSED | CS_ARMED;

		reseticon();

		bool t_need_redraw;
		t_need_redraw = false;
		if (entry != NULL)
		{
			OXTKeptControl(entry)->kfocus();
			t_need_redraw = true;
		}
		else if (getstyleint(flags) == F_STANDARD && flags & F_SHOW_BORDER)
		{
			if (!getstate(CS_SHOW_DEFAULT) && getcard()->getodefbutton() != NULL)
				state |= CS_SHOW_DEFAULT;
			getcard()->setdefbutton(this);
			t_need_redraw = true;
		}
		else if (getstyleint(flags) != F_MENU || menumode != WM_TOP_LEVEL)
			t_need_redraw = true;

		// MW-2011-08-18: [[ Layers ]] Invalidate the whole object, noting
		//   possible change in transient.
		if (t_need_redraw)
			layer_transientchangedandredrawall(t_old_trans);

		message(OXTM_focus_in);
	}
}

Boolean OXTButton::kfocusnext(Boolean top)
{
	if (((IsMacLF() && !(state & CS_SHOW_DEFAULT))
		 && !(flags & F_AUTO_ARM) && entry == NULL)
	        || !(flags & F_VISIBLE || showinvisible())
	        || !(flags & F_TRAVERSAL_ON) || state & CS_KFOCUSED || flags & F_DISABLED)
		return False;
	return True;
}

Boolean OXTButton::kfocusprev(Boolean bottom)
{
	if (((IsMacLF() && !(state & CS_SHOW_DEFAULT))
		 && !(flags & F_AUTO_ARM) && entry == NULL)
	        || !(flags & F_VISIBLE || showinvisible())
	        || !(flags & F_TRAVERSAL_ON) || state & CS_KFOCUSED || flags & F_DISABLED)
		return False;
	return True;
}

void OXTButton::kunfocus()
{
	if (state & CS_SUBMENU && menumode == WM_CASCADE)
		closemenu(True, True);
	if (state & CS_KFOCUSED)
	{
		// (A handler of its field's messages may delete the button)
		OXTObjectKeeper t_keeper(this);

		uint2 t_old_trans;
		t_old_trans = gettransient();

		if (flags & F_AUTO_ARM && state & CS_ARMED && !(state & CS_SUBMENU))
			state &= ~CS_MFOCUSED;
		
		state &= ~(CS_KFOCUSED | CS_ARMED);
		
		reseticon();
		
		bool t_need_redraw;
		t_need_redraw = false;
		if (entry != NULL)
		{
			// (Or the field may go, or be another one then)
			OXTField *t_entry = entry;
			t_keeper.keep(t_entry);
			t_entry->kfocus();
			if (entry == t_entry)
				t_entry->kunfocus();
			if (entry == t_entry)
				t_entry->unselect(True, True);
			t_need_redraw = true;
		}

		if (getstyleint(flags) != F_MENU || menumode != WM_TOP_LEVEL)
		{
			if (getstate(CS_SHOW_DEFAULT) && !getflag(F_DEFAULT))
				state &= ~CS_SHOW_DEFAULT;
			t_need_redraw = true;
		}

		// MW-2011-08-18: [[ Layers ]] Invalidate the whole object, noting
		//   possible change in transient.
		if (t_need_redraw)
			layer_transientchangedandredrawall(t_old_trans);

		message(OXTM_focus_out);
	}
}

Boolean OXTButton::kdown(OXTStringRef p_string, KeySym key)
{
	codepoint_t t_char;
	t_char = key & XK_Codepoint_mask;
	if (state & CS_SUBMENU)
	{
		MenuObjectKeeper t_keeper(this);
		
		if (OXTObject::kdown(p_string, key))
			return True;

		// A handler of the key may have closed the menu, with the card or the stack. The key was
		// for that menu then, and is nobody else's. (Escape has the rest of it to forget)
		if (!showsmenu() && key != XK_Escape)
			return True;

		OXTButton *bptr;
		OXTAutoStringRef t_pick, t_orig;
		// (What a click on a line tells too: the text that it had)
		t_orig = getlabeltext();
		switch (key)
		{
		case XK_Escape:
			closemenu(True, True);
			// OXT-Beyond: with no menu open there is no menuButton, as after a
			//   click beside the menu. A button that is it cannot be deleted.
			if (menudepth == 0)
				OXTMenusSetMenuObject(nil);
			return True;
		case XK_Tab:
		case XK_Left:
		case XK_Right:
			if (menu->kdown(p_string, key) || !showsmenu())
				return True;
			if (menumode == WM_CASCADE)
			{
				closemenu(True, key != XK_Left);
				return key == XK_Left;
			}
			if (menumode != WM_PULLDOWN)
				return False;
			uint2 tnum, newnum;
			getcard()->count(CT_MENU, CT_UNDEFINED, NULL, tnum, True);
			getcard()->count(CT_MENU, CT_UNDEFINED, this, newnum, True);
			for (uint2 t_others = tnum; t_others > 1; t_others--)
			{
				if (key == XK_Left)
					if (newnum == 1)
						newnum = tnum;
					else
						newnum--;
				else
					if (newnum == tnum)
						newnum = 1;
					else
						newnum++;
				bptr = (OXTButton *)getcard()->getnumberedchild(newnum, CT_MENU, CT_UNDEFINED);
				if (bptr == NULL || bptr == this)
					break;
				if (bptr->menubutton == menubutton
				        && bptr->isvisible() && !bptr->isdisabled())
				{
					// A script can bring the menu up to date in this message. It can also delete one
					// of the two buttons, or have done so when the menu closed: then no other menu
					// opens.
					OXTButtonHandle t_this = GetHandle();
					OXTButtonHandle t_next = bptr->GetHandle();
					closemenu(True, True);
					if (!t_this.IsValid() || !t_next.IsValid())
						return True;
					
					bptr->message_with_args(OXTM_mouse_down, menubutton);
					if (!t_this.IsValid() || !t_next.IsValid())
						return True;
					
					if (bptr->findmenu())
					{
						// From here on the menu object is the button whose menu opens
						OXTMenusForgetMenuObject(this);
						bptr->openmenu(True);
						return True;
					}
					
					// It has none, so the next one is tried. Its script can have made or deleted
					// menu buttons.
					getcard()->count(CT_MENU, CT_UNDEFINED, NULL, tnum, True);
					getcard()->count(CT_MENU, CT_UNDEFINED, bptr, newnum, True);
				}
			}
			break;
		case XK_Down:
		case XK_Up:
		{
			if (menu->kdown(p_string, key) || !showsmenu())
				return True;
			// OXT-Beyond: the list of an option menu that the mouse opened has no keys yet, and the first
			//   one only gave it these. Where a line of it is hilited, the key goes on from that one.
			OXTAutoArray<uint32_t> t_lines;
			if (menumode == WM_OPTION && OXTNameIsEmpty(*menuname)
			        && menu->getcontrols() != NULL && menu->getcontrols()->gettype() == CT_FIELD)
				static_cast<OXTField *>(menu->getcontrols())->hilitedlines(t_lines);
			Boolean t_takes_keys = key == XK_Down ? menu->kfocusnext(False) : menu->kfocusprev(False);
			if (t_takes_keys && t_lines.Size() != 0 && showsmenu())
				menu->kdown(p_string, key);
			return t_takes_keys;
		}
		case XK_WheelDown:
		case XK_WheelUp:
		case XK_WheelLeft:
		case XK_WheelRight:
			// (A stack that is the menu may have no controls)
			if (menu->getcontrols() != NULL && menu->getcontrols()->gettype() == CT_FIELD)
				if (OXTKeptControl(menu->getcontrols())->kdown(p_string, key))
					return True;
			break;
		case XK_space:
		case XK_Return:
		case XK_KP_Enter:
			closemenu(False, True);

			// (A stack that is the menu may be gone once it is closed)
			if (menu.IsValid())
				menu->menukdown(p_string, key, &t_pick, menuhistory);

			// This check must be for null (not empty) because an empty pick
			// indicates that the function succeeded while a null pick means
			// that no menu responded to the event.
			if (*t_pick != nil)
			{
				if (menumode == WM_OPTION || menumode == WM_COMBO)
				{
					label . Reset(*t_pick);
                    // SN-2014-08-05: [[ Bug 13100 ]] An empty label is not an issue,
                    //  we need to rely on the F_LABEL flag
                    flags |= F_LABEL;
					if (entry != NULL)
						entry->settext(0, *t_pick, False);
					Exec_stat es = handlemenupick(*t_pick, *t_orig);
					if (es == ES_NOT_HANDLED || es == ES_PASS)
						message_with_args(OXTM_mouse_up, menubutton);
					// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
					layer_redrawall();
				}
				else
				{
					if (!(state & CS_IGNORE_MENU))
						docascade(*t_pick, nil);
				}
			}
			else
				message_with_args(OXTM_mouse_release, menubutton);
			state &= ~CS_IGNORE_MENU;
			return True;
		default:	
			OXTButton *mbptr = menu->findmnemonic(t_char);
			if (mbptr != NULL)
			{
				// (The item is gone with the menu, where a script closes that for good)
				OXTObjectKeeper t_item(mbptr);
				closemenu(False, True);
				if (!OXTNameIsEmpty(*menuname))
				{
					if (!mbptr->isdeleted())
						mbptr->activate(False, t_char);
				}
				else
				{
					OXTAutoStringRef t_label;
					if (mbptr->getmenuhastags())
						t_label = OXTNameGetString(mbptr->getname());
					else
						t_label = mbptr->getlabeltext();
	
					if (menu.IsValid())
						menu->menukdown(p_string, key, &t_pick, menuhistory);
					Exec_stat es = handlemenupick(*t_label, nil);
					if (es == ES_NOT_HANDLED || es == ES_PASS)
						message_with_args(OXTM_mouse_up, menubutton);
				}
				return True;
			}
			else
			{
				if (OXTInputGetModifiers() & MS_MOD1)
				{
					mbptr = OXTMenuLettersFind(t_char);
					if (mbptr != NULL && mbptr->isvisible() && !mbptr->isdisabled())
					{
						// (As for the arrow keys)
						OXTButtonHandle t_next = mbptr->GetHandle();
						closemenu(True, True);
						if (t_next.IsValid())
							mbptr->message_with_args(OXTM_mouse_down, menubutton);
						if (t_next.IsValid() && mbptr->findmenu())
						{
							OXTMenusForgetMenuObject(this);
							mbptr->openmenu(True);
							return True;
						}
					}
				}
			}
		}
		return True;
	}
	else
	{
		if (entry != NULL)
			return OXTKeptControl(entry)->kdown(p_string, key);

		// (A handler of the key may delete the button. The key is nobody else's then)
		if (OXTObject::kdown(p_string, key) || isdeleted())
			return True;
		if ((((key == XK_Right || key == XK_space
		        || key == XK_Return || key == XK_KP_Enter)
		        && (menumode == WM_CASCADE || menumode == WM_OPTION))
			 || (key == XK_Down && menumode != WM_CASCADE))
		        && state & CS_KFOCUSED && findmenu())
		{
			openmenu(True);
			return True;
		}
		if ((key == XK_space || ((state & CS_SHOW_DEFAULT || state & CS_ARMED)
								 && (key == XK_Return || key == XK_KP_Enter)))
		        && !(OXTInputGetModifiers() & MS_MOD1))
		{
			activate(False, t_char);
			return True;
		}
	}
	return False;
}

Boolean OXTButton::kup(OXTStringRef p_string, KeySym key)
{
	if (entry != NULL)
		return OXTKeptControl(entry)->kup(p_string, key);
	if (OXTObject::kup(p_string, key))
		return True;
	if (showsmenu())
		return menu->kup(p_string, key);
	return False;
}

Boolean OXTButton::mfocus(int2 x, int2 y)
{
	// SMR 594 do menu stuff before visibility check

	if (state & CS_MENU_ATTACHED)
		return OXTObject::mfocus(x, y);
	if (state & CS_SUBMENU)
	{
		mx = x;
		my = y;
		int2 tx = x;
		int2 ty = y;
		OXTStack *sptr = menumode == WM_CASCADE ? getstack() : OXTInputGetMouseStack();
		
		//TS-2007-13-11 - [[Bug 5507]] - on linux it is possible to have sptr == NULL which causes a crash.
		// This is only when you drag a menu really quickly so that the mouse is in no stack.
		if ( sptr == NULL)
			return False;

        if (!(menu.IsValid()))
            return False;
        
		sptr->translatecoords(menu, tx, ty);
		OXTRectangle trect = sptr->getrect();
		Boolean handled = menu->mfocus(tx, ty);

		// The objects of a stack that is the menu get messages about the mouse. A handler of these
		// may have closed the menu.
		if (!showsmenu())
			return False;

		tx = x + trect.x;
		ty = y + trect.y;
		if (!handled)
		{
			OXTCard *cptr = getcard();
			switch (menumode)
			{
			case WM_PULLDOWN:
				uint2 i;
				if (OXTU_point_in_rect(menu->getrect(), tx, ty)
				        || !OXTU_point_in_rect(cptr->getrect(), x, y)
				        || OXTU_point_in_rect(rect, x, y))
					return True;
				for (cptr->count(CT_MENU, CT_UNDEFINED, NULL, i, True) ; i ; i--)
				{
					OXTButton *bptr = (OXTButton *)cptr->getnumberedchild(i, CT_MENU, CT_UNDEFINED);
					if (bptr == NULL || bptr == this)
						continue;
					
					// OK-2010-02-24: [[Bug 8628]] - Added clause to prevent this menu switching happening when bptr is a 
					// normal mac pulldown menu. 
					if (bptr->menubutton == menubutton
					        && bptr->parent == parent
					        && bptr->isvisible() && !bptr->isdisabled()
					        && OXTU_point_in_rect(bptr->getrect(), x, y))
					{
						// That the mouse is in it is sent to it. A handler of that, or of what the two
						// menus send, may close them, or delete the button.
						OXTObjectKeeper t_keeper(bptr);
						bool t_other_opens = bptr->mfocus(x, y) && bptr->findmenu()
							&& !(IsMacLFAM() && (bptr -> getflag(F_SHOW_BORDER)) != 0);
						if (!showsmenu())
							return False;
						if (!t_other_opens)
							continue;

						// OXT-Beyond: it isn't the click that closes this menu any more that ends next. When it
						//   stayed marked so, the next click on this button closed the menu at once, where it
						//   has to stay open (inherited from LiveCode).
						state &= ~(CS_MFOCUSED | CS_SUBMENU | CS_ARMED | CS_MOUSE_UP_MENU);
						ishovering = False;
						reseticon();
						// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
						layer_redrawall();
						OXTStackHandle t_closing = menu;
						t_closing->setstate(True, CS_KFOCUSED); // override state
						t_closing->kunfocus();
						if (t_closing.IsValid())
							t_closing->close();
						menudepth--;
						if (!bptr->isdeleted())
						{
							OXTdispatcher->addmenu(bptr);
							// MW-2014-06-10: [[ Bug 12590 ]] Make sure we lock screen around the menu update message.
							OXTRedrawLockScreen();
							bptr->state |= CS_MFOCUSED;
							bptr->message_with_args(OXTM_mouse_down, menubutton);
							OXTRedrawUnlockScreen();
							bptr->findmenu();
						}
                        if (menudepth == 0)
                        {
                            OXTMenusSetMenuObject(nil);
                        }
						bptr->openmenu(False);

						// Where it does not open, as its card is not open any more, the mouse is not kept
						// for a menu either
						if (!bptr->showsmenu() && OXTdispatcher->getmenu() == bptr)
						{
							OXTscreen->ungrabpointer();
							OXTdispatcher->removemenu();
							bptr->state &= ~CS_MFOCUSED;
						}
						return True;
					}
				}
				break;
			case WM_CASCADE:
				// MW-2010-10-06: [[ Bug 9035 ]] We count the pointer as being inside the cascade button
				// if its vertical position is when inside a menuwindow.
				if (sptr -> menuwindow && y >= rect . y && y < rect . y + rect . height)
					return True;
				if (OXTU_point_in_rect(rect, x, y))
					return True;
				if (flags & F_AUTO_ARM && OXTU_point_in_rect(trect, tx, ty))
				{
					closemenu(False, True);
					if (isdeleted())
						return False;
					state &= ~(CS_MFOCUSED | CS_ARMED);
					reseticon();
					getcard()->ungrab();
					return False;
				}
				break;
			case WM_OPTION:
				// OK-2007-08-07 : Bug 5287, a button with a menu name (stack panel) set will not have 
				// an associated field to contain items, so should break here to avoid crash.
				if ((OXTThemeGetLook() != LF_WIN95) || !OXTNameIsEmpty(*menuname))
					break;
				[[fallthrough]];
			case WM_COMBO:
				// MW-2014-03-11: [[ Bug 11893 ]] Make sure we don't do anything to a stack panel.
				if (state & CS_MFOCUSED && OXTNameIsEmpty(*menuname))
				{
					uint2 fheight;
					fheight = gettextheight();
					OXTField *fptr = (OXTField *)menu->getcontrols();
					fptr->vscroll(my < rect.y + rect.height ? -fheight : fheight, True);
					fptr->resetscrollbars(True);
				}
				break;
			default:
				break;
			}
		}
		message_with_args(OXTM_mouse_move, x, y);
		/* This would prevent buttons that are under the menu of this one
		from taking the focus away, but unfortunately this messes up
		grab at the card level if (menumode == WM_CASCADE) return
		handled; */
		return True;
	}
	if (!(flags & F_VISIBLE || showinvisible())
		|| (flags & F_DISABLED && getstack()->gettool(this) == T_BROWSE))
		return False;
	Tool tool = getstack()->gettool(this);

	if (tool == T_BROWSE || tool == T_HELP)
	{
		mx = x;
		my = y;
		if (entry != NULL && OXTKeptControl(entry)->mfocus(x, y))
			return True;
		if (getstyleint(flags) == F_MENU && menumode == WM_TOP_LEVEL
		        && IsMacLF() && state & CS_MFOCUSED)
		{
			// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
			layer_redrawall();
		}
		else
		{
			if (flags & F_AUTO_ARM)
			{
				if (OXTU_point_in_rect(rect, x, y)
				        && OXTU_point_in_rect(getcard()->getrect(), x, y))
				{
					if (!(state & CS_ARMED))
					{
						if (menumode == WM_CASCADE && findmenu())
						{
							getcard()->grab();
							mdown(menubutton);
							if (isdeleted())
								return True;
						}
						state |= CS_MFOCUSED | CS_ARMED;
						getcard()->kfocusset(this);
					}
					message_with_args(OXTM_mouse_move, x, y);
					return True;
				}
				else
				{
					if (state & CS_ARMED)
					{
						uint2 t_old_trans;
						t_old_trans = gettransient();
						state &= ~(CS_MFOCUSED | CS_ARMED | CS_KFOCUSED);
						ishovering = False;
						reseticon();
						getcard()->kfocusset(NULL);
						// MW-2011-08-18: [[ Layers ]] Invalidate the whole object, noting
						//   possible change in transient.
						layer_transientchangedandredrawall(t_old_trans);
					}
					return False;
				}
			}
			// OXT-Beyond: (a press in the text of a combo box is the text's, and
			// the button doesn't follow the mouse for it)
			if (OXTInputGetButtons() & Button1 && flags & F_AUTO_HILITE
			        && (menumode != WM_TOP_LEVEL || getstyleint(flags) != F_MENU)
			        && state & CS_MFOCUSED && !(state & (CS_SELECTED | CS_FIELD_GRAB)))
			{
				if (OXTThemeGetLook() == LF_MOTIF || flags & F_SHOW_ICON ||
					(getstyleint(flags) != F_RADIO &&
					 getstyleint(flags) != F_CHECK))
				{
					// The hilite as a bool: Boolean is bool since 2017, so
					// starthilite is 0 or 1 where (state & CS_HILITED) is 0 or
					// 64, and comparing those toggled the hilite of a pressed
					// button at every move inside it, and never cleared it
					// outside.
					bool t_hilited = (state & CS_HILITED) != 0;
					if (OXTU_point_in_rect(rect, x, y))
					{
						if (t_hilited != starthilite
						        && (starthilite || getstyleint(flags) != F_RADIO))
						{
							state ^= CS_HILITED;
							reseticon();
							// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
							layer_redrawall();
						}
					}
					else if (t_hilited == starthilite
						        && (starthilite || getstyleint(flags) != F_RADIO))
					{
						state ^= CS_HILITED;
						reseticon();
						// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
						layer_redrawall();
					}
					sethilite(0, (state & CS_HILITED) != 0);
				}
				else if (OXTU_point_in_rect(rect, x, y) != starthilite)
				{
					starthilite = !starthilite;
					// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
					layer_redrawall();
				}
			}
			else if (!OXTDragDropIsTarget() &&
				     ((getflag(F_HAS_ICONS) && icons -> iconids[CI_HOVER] != 0) ||
							 (OXTThemeGetCurrent() != NULL && (!ishovering || menumode == WM_TOP_LEVEL) && OXTThemeGetCurrent()->getthemepropbool(WTHEME_PROP_SUPPORTHOVERING)))
			         && OXTU_point_in_rect(rect, x, y))
			{
				ishovering = True;
				reseticon();
				if (menumode == WM_TOP_LEVEL && ishovering && OXTThemeGetCurrent()->iswidgetsupported(WTHEME_TYPE_TAB))
				{
					int2 curx = rect.x + OXTThemeGetCurrent()->getmetric(WTHEME_METRIC_TABSTARTOFFSET);
					uint2 nfocusedtab = getmousetab(curx);
					if (nfocusedtab != focusedtab)
					{
						focusedtab = nfocusedtab;
						// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
						layer_redrawall();
					}
				}
				else
				{
					// MW-2011-08-30: [[ Layers ]] Potentially invalidate the whole object
					//   if flags and settings mean it is warranted.
					mayberedrawall();
				}
			}
		}
	}
	return OXTControl::mfocus(x, y);
}

void OXTButton::munfocus()
{
	if (entry != NULL)
		OXTKeptControl(entry)->munfocus();
	if (flags & F_AUTO_ARM)
	{
		state &= ~CS_ARMED;
		ishovering = False;
		reseticon();
		// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
		layer_redrawall();
	}
	else if (ishovering &&
					 ((getflag(F_HAS_ICONS) && icons->iconids[CI_HOVER] != 0) ||
					  (OXTThemeGetCurrent() != NULL && OXTThemeGetCurrent()->getthemepropbool(WTHEME_PROP_SUPPORTHOVERING))))
	{
		ishovering = False;
		reseticon();
		focusedtab = MAXUINT2;

		// MW-2011-08-30: [[ Layers ]] Potentially invalidate the whole object
		//   if flags and settings mean it is warranted.
		mayberedrawall();
	}
	if (state & CS_MFOCUSED)
	{
		state &= ~CS_MFOCUSED;
		if (flags & F_AUTO_HILITE)
		{
			state &= ~CS_HILITED;
			// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
			layer_redrawall();
		}
		if (sethilite(0, (state & CS_HILITED) != 0))
		{
			// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
			layer_redrawall();
		}
		starthilite = 0;
		state |= CS_MFOCUSED;  // restore state so OXTControl:: can clear it
	}
	OXTControl::munfocus();
}

bool OXTButton::tabselectonmouseup()
{
	return IsMacEmulatedLF() ||
		(OXTThemeGetCurrent() && OXTThemeGetCurrent()->iswidgetsupported(WTHEME_TYPE_TAB) && OXTThemeGetCurrent()->getthemepropbool(WTHEME_PROP_TABSELECTONMOUSEUP));
}

Boolean OXTButton::mdown(uint2 which)
{
	if (state & CS_MENU_ATTACHED)
		return OXTObject::mdown(which);
	if (state & CS_MFOCUSED)
	{
		reseticon();

		// MW-2011-08-30: [[ Layers ]] Potentially invalidate the whole object
		//   if flags and settings mean it is warranted.
		mayberedrawall();
		if (flags & F_AUTO_ARM)
			message_with_args(OXTM_mouse_down, which);
		return False;
	}
	state |= CS_MFOCUSED;
	if (state & CS_SUBMENU && (menubutton == 0 || (uint1)which == menubutton))
	{
        if (!(menu.IsValid()))
            return False;
        
        // SN-2014-08-26: [[ Bug 13201 ]] mx/my are now related to the button's rectangle,
        //  not the stack's rectangle anymore.
        // SN-2014-10-17: [[ Bug 13675 ]] mx/my refer to the button's rectangle on Mac only
        int2 t_right_limit, t_left_limit;
#ifdef _MACOSX
        t_left_limit = rect.width - OXTscrollbarwidth;
        t_right_limit = rect.width;
#else
        // OXT-Beyond: where the menu grabs no pointer (the web, whose
        // grabpointer() does nothing), the mouse is over the menu's own
        // window, so mx is in the menu's coordinates, as on Mac (its left
        // is the button's left). Compared with the button's rectangle, a
        // click on the menu's scroll bar missed it and picked an item.
        if (OXTInputGetMouseStack() != nil && menu.IsBoundTo(OXTInputGetMouseStack()))
        {
            t_left_limit = rect.width - OXTscrollbarwidth;
            t_right_limit = rect.width;
        }
        else
        {
            t_left_limit = rect.x + rect.width - OXTscrollbarwidth;
            t_right_limit = rect.x + rect.width;
        }
#endif
        if (state & CS_SCROLLBAR && mx > t_left_limit
                && mx < t_right_limit)
		{
			menu->mdown(which);
			state |= CS_FIELD_GRAB;
			return True;
		}
		else
		{
			menu->kunfocus();
			if (!showsmenu())
				return True;
			return mfocus(mx, my);
		}
	}
	if ((!OXTNameIsEmpty(*menuname) || menu.IsValid() || getstyleint(flags) == F_MENU)
	        && (menubutton == 0 || (uint1)which == menubutton)
	        && (entry == NULL || !OXTU_point_in_rect(entry->getrect(), mx, my))
	        && (getstack()->gettool(this) == T_BROWSE
	            || getstack()->gettool(this) == T_HELP))
	{
		message_with_args(OXTM_mouse_down, which);
		if (menumode == WM_TOP_LEVEL)
		{
			if (!OXTStringIsEmpty(*menustring))
			{
				int2 curx = rect.x + 2;
				starttab = getmousetab(curx);
				if (tabselectonmouseup())
				{
					// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
					layer_redrawall();
				}
				else
				{
					uindex_t t_ntabs;
					t_ntabs = OXTArrayGetCount(*tabs);
					OXTStringRef t_tab = gettab(starttab + 1);
					if (starttab < t_ntabs && starttab + 1 != menuhistory
					        && OXTStringGetCharAtIndex(t_tab, 0) != '(')
					{
						// (There is none if no tab was chosen before)
						OXTStringRef t_oldhist = gettab(menuhistory);
						setmenuhistoryprop(starttab + 1);
						// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
						layer_redrawall();
						handlemenupick(t_tab, t_oldhist);
					}
				}
			}
		}
		else
		{
			if (findmenu())
			{
				// (None opens at the press of a script's "drag" while the mouse is in none of the
				// windows: nothing would close it again, and its button and stack could not be deleted)
				if (OXTInputGetMouseStack() != nil)
					openmenu(True);
				clicktime = OXTInputGetEventTime();
				scriptclick = OXTInputGetScriptClick();
			}
		}
		return True;
	}
	if (which == Button1)
	{
		switch (getstack()->gettool(this))
		{
		case T_BROWSE:
			if (entry != NULL && OXTU_point_in_rect(entry->getrect(), mx, my))
			{
				state |= CS_FIELD_GRAB;
				OXTKeptControl(entry)->mdown(which);
				if (isdeleted())
					return True;
			}
			else
			{
				if (flags & F_AUTO_HILITE || family != 0)
				{
					if (OXTThemeGetLook() == LF_MOTIF || flags & F_SHOW_ICON ||
						(getstyleint(flags) != F_RADIO &&
						 getstyleint(flags) != F_CHECK))
					{
						if (getstyleint(flags) != F_RADIO || !(state & CS_HILITED))
						{
							state ^= CS_HILITED;
							starthilite = (Boolean)(state & CS_HILITED);
							sethilite(0, (state & CS_HILITED) != 0);
						}
						else
							starthilite = 0;
						reseticon();

						// MW-2011-08-30: [[ Layers ]] Potentially invalidate the whole object
						//   if flags and settings mean it is warranted.
						mayberedrawall();
					}
					else
					{
						starthilite = 1;
						reseticon();
						// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
						layer_redrawall();
					}
				}
			}
			if ((!IsMacLF() || entry != NULL)
			        && flags & F_TRAVERSAL_ON && !(state & CS_KFOCUSED))
				OXTControlGetHost()->SetKeyFocus(getstack(), this);
			message_with_valueref_args(OXTM_mouse_down, OXTSTR("1"));
			break;
		case T_POINTER:
		case T_BUTTON:
			start(True);
			break;
		case T_HELP:
			break;
		default:
			return False;
		}
	}
	else
	{
		message_with_args(OXTM_mouse_down, which);
	}
	return True;
}

// Whether the button comes up so soon after the menu has opened that it was a click on it, and the
// menu stays open.
//
// OXT-Beyond: one that a script makes is always that quick, and the next one is another. By the
//   time of the last events, which have nothing to do with it, the menu closed again at once on
//   Windows, and a click on one of its items chose nothing where no event had come meanwhile
//   (inherited from LiveCode).
bool OXTButton::isquickclick(void)
{
	uint32_t t_scriptclick = OXTInputGetScriptClick();
	if (scriptclick != 0 || t_scriptclick != 0)
		return scriptclick == t_scriptclick;
	return OXTInputGetEventTime() - clicktime < OPTION_TIME;
}

// 2019-11-08 MDW [[ bugfix_195 ]] added t_orig to handle original menu selection
Boolean OXTButton::mup(uint2 which, bool p_release)
{
	if (state & CS_MENU_ATTACHED)
		return OXTObject::mup(which, p_release);
	OXTAutoStringRef t_pick, t_orig;
    t_orig = getlabeltext();    // store original selection
	if (state & CS_SUBMENU
	        && (which == 0 || menubutton == 0 || (uint1)which == menubutton))
	{
		MenuObjectKeeper t_keeper(this);
		
		// (A handler of what this sends may close the menu, or delete the button)
		OXTControlDragLetGo(which, p_release);
		if (isdeleted() || !(state & CS_SUBMENU))
			return True;

		// MW-2012-09-04: [[ Bug 10363 ]] Make sure we munfocus from all parent
		//   groups if we munfocus ourselves. We need this because menus cause
		//   mouse events to be funneled in a different way.
		OXTObject *t_parent;
		t_parent = getparent();
		while(t_parent -> gettype() == CT_GROUP)
		{
			((OXTGroup *)t_parent) -> clearmfocus();
			t_parent = t_parent -> getparent();
		}

		state &= ~CS_MFOCUSED;
		
        if (!(menu.IsValid()))
            return False;
        
        if (state & CS_FIELD_GRAB)
		{
			state &= ~CS_FIELD_GRAB;
			if (state & CS_SUBMENU)
				menu->mup(which, p_release);
			else if (entry != NULL)
				OXTKeptControl(entry)->mup(which, p_release);
			return True;
		}
		if (menudepth > mymenudepth)
		{
            // Forward the click to the nested menu
            menu->mup(which, p_release);

			// (A handler of it may have closed the menu)
			if (menudepth > mymenudepth || !showsmenu())
				return True;
		}
		else
			if ((menumode == WM_OPTION || menumode == WM_COMBO) && isquickclick())
				return True;
			else
                // SN-2014-10-02: [[ Bug 13539 ]] Only consider the mouse location if we are
                //   sure that the coordinates are related to the stack, not the pulldown menu
				if (menumode == WM_PULLDOWN && OXTInputGetMouseStack() == getstack() && OXTU_point_in_rect(rect, mx, my))
				{
					if (state & CS_MOUSE_UP_MENU)
					{
						closemenu(True, True);
						state |= CS_VISITED;
						message_with_args(OXTM_mouse_up, which);
						// OXT-Beyond: as for Escape (kdown())
						if (menudepth == 0)
							OXTMenusSetMenuObject(nil);
					}
					else
					{
						menu->kfocusnext(True);
						state |= CS_MOUSE_UP_MENU;
					}
					return True;
				}
				else
					if (menumode == WM_POPUP
					        && OXTU_abs(OXTInputGetMouseX() - startx) < OXTInterfacePointerSettings() . double_delta
					        && OXTU_abs(OXTInputGetMouseY() - starty) < OXTInterfacePointerSettings() . double_delta)
						return True;

		// MW-2005-03-07: With this ordering, the menumup goes into an infinite
		//   loop, so lets try it the other way round.
		// MW-2008-03-27; [[ Bug 6225 ]] Make sure we send a mouseUp in this case
		//   by setting the menupoppedup global.
		OXTMenusSetInMouseUp(true);
		menu->menumup(which, &t_pick, menuhistory);
		OXTMenusSetInMouseUp(false);
		if (isdeleted())
			return True;
		if (state & CS_IGNORE_MENU)
            closemenu(True, True);
        else
		{
			// An empty string means something handled the menumup while the
			// null string means nothing responded to it.
			if (*t_pick != nil)
			{
                // Something was selected so close the sub-menu
                closemenu(True, True);
                
                if (menumode == WM_OPTION || menumode == WM_COMBO)
				{
					label . Reset(*t_pick);
                    // SN-2014-08-05: [[ Bug 13100 ]] An empty label is not an issue,
                    //  we need to rely on the F_LABEL flag
                    flags |= F_LABEL;
					if (entry != NULL)
						entry->settext(0, *t_pick, False);
				}
				docascade(*t_pick, *t_orig); // report both original and new selections
			}
			else
            {
                // If the mouse release was handled, close the submenu. This
                // takes care of backwards compatibility. Otherwise, ignore the
                // mouse-up event.
                //
                // We also need to close the menu if the button release happened
                // outside of the menu tree.
                bool t_outside = true;
                // (The menu can be a stack that its own mouseUp has deleted)
                OXTObject* t_menu = menu.IsValid() ? menu.Get() : nil;

                // The point the button went up at, in the coordinates of
                // the menus' rects (the screen's)
                int2 t_up_x = mx;
                int2 t_up_y = my;
#ifdef __EMSCRIPTEN__
                // OXT-Beyond: in the web engine the menu grabs no pointer,
                // so the mouse is over the window it is in, and mx and my
                // are in a menu's own coordinates (mdown()): compared with
                // the screen's rects, a tap on an item near the top of a
                // menu was outside every menu and closed them all (an item
                // with a submenu could not be tapped open). The mouse's
                // place on the screen is where its window is plus where it
                // is in it.
                if (OXTInputGetMouseStack() != nil)
                {
                    OXTRectangle t_mouse_rect = OXTInputGetMouseStack()->getrect();
                    t_up_x = OXTInputGetMouseX() + t_mouse_rect.x;
                    t_up_y = OXTInputGetMouseY() + t_mouse_rect.y;
                }
#endif
                while (t_outside && t_menu != NULL)
                {
                    // Check whether the click was inside the menu (the rect
                    // that we need to check is the rect of the stack containing
                    // the menu).
                    OXTRectangle t_rect = t_menu->getstack()->getrect();
                    t_outside = !OXTU_point_in_rect(t_rect, t_up_x, t_up_y);
                    
                    // Move to the parent menu, if it exists
                    if (t_menu->getstack()->getparent()    // Stack's parent
                        && t_menu->getstack()->getparent()->gettype() == CT_BUTTON
						&& t_menu->getstack()->getparent()->getstack()->getparent()
						&& t_menu->getstack()->getparent()->getstack()->getparent()->gettype() == CT_BUTTON)
                    {
                        // This is a submenu
                        t_menu = t_menu->getstack()->getparent();
                    }
                    else
                    {
                        // We walked up to the top of the submenu tree
                        t_menu = NULL;
                    }
                }
                Exec_stat es = message_with_args(OXTM_mouse_release, which);
                if (t_outside || (es != ES_NOT_HANDLED && es != ES_PASS))
                    closemenu(True, True);
            }
		}
		state &= ~CS_IGNORE_MENU;
		if (isdeleted())
			return True;
		// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
		layer_redrawall();
		if (!opened)
			freemenu(True);
		return True;
	}
	// MW-2008-01-08: [[ Bug 5721 ]] Make sure if we mouse up and are not focused, no
	//   message is sent - I'm hoping that this only happens when a drag-drop operation
	//   finishes however it might not so watch out for more bugs...
	// MW-2008-03-19: [[ Bug 6164 ]] Make sure that it this mup was a result of closing a
	//   popup, we send a mouseUp message.
	if (!OXTMenusAreInMouseUp() && !(state & CS_MFOCUSED))
	{
		// MW-2008-02-26: [[ Bug 5901 ]] If we auto-hilite then reset the hilite failure
		//   to do this causes hilite to stick when popup is called from within a mouseDown
		//   handler on OS X. 
		if (flags & F_AUTO_HILITE)
			sethilite(0, False);
		reseticon();
		// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
		layer_redrawall();
		return False;
	}
	if (!(state & (CS_MFOCUSED | CS_ARMED)))
	{
		// MW-2008-02-26: [[ Bug 5901 ]] If we auto-hilite then reset the hilite failure
		//   to do this causes hilite to stick when popup is called from within a mouseDown
		//   handler on OS X.
		if (flags & F_AUTO_HILITE)
			sethilite(0, False);
		reseticon();
		// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
		layer_redrawall();
		message_with_args(OXTM_mouse_up, which);
		return False;
	}
	if (OXTInputGetButtons() == 0 || which == 0) // synthetic mup from popup
	{
		state &= ~CS_MFOCUSED;
		// IM-2008-07-02 [[ Bug 5901 ]] OXTPopup calls mup(0) on the target object, use this to
		// check if this is how mup() has been called and toggle the hilite
		if (which == 0 && (flags & F_AUTO_HILITE))
			state ^= CS_HILITED;
		reseticon();

		// MW-2011-08-30: [[ Layers ]] Potentially invalidate the whole object
		//   if flags and settings mean it is warranted.
		mayberedrawall();
	}
	if (state & CS_GRAB)
	{
		if (flags & F_AUTO_HILITE)
		{
			if (starthilite)
				state &= ~CS_HILITED;
			else
				state |= CS_HILITED;
		}
		ungrab(which);
		return True;
	}
	if (which == Button1)
	{
		switch (getstack()->gettool(this))
		{
		case T_BROWSE:
			if (state & CS_FIELD_GRAB)
			{
				state &= ~CS_FIELD_GRAB;
				if (entry != NULL)
					OXTKeptControl(entry)->mup(which, p_release);
			}
			else
			{
				if (getstyleint(flags) == F_MENU && menumode == WM_TOP_LEVEL
				        && tabselectonmouseup())
				{
					uindex_t t_ntabs;
					t_ntabs = OXTArrayGetCount(*tabs);
					OXTStringRef t_tab = gettab(starttab + 1);
					int2 curx = rect.x + 2;
					if (getmousetab(curx) == starttab && starttab < t_ntabs
					        && starttab + 1 != menuhistory
					        && OXTStringGetCharAtIndex(t_tab, 0) != '(')
					{
						OXTStringRef t_oldhist = gettab(menuhistory);
						setmenuhistoryprop(starttab + 1);
						// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
						layer_redrawall();
						handlemenupick(t_tab, t_oldhist);
					}
				}
				else
				{
					if (OXTThemeGetLook() != LF_MOTIF && flags & F_AUTO_HILITE
					        && !(flags & F_SHOW_ICON) && !(flags & F_AUTO_ARM)
					        && (getstyleint(flags) == F_RADIO
					            || getstyleint(flags) == F_CHECK))
					{
						if (OXTU_point_in_rect(rect, mx, my))
						{
							if (getstyleint(flags) == F_CHECK)
								state ^= CS_HILITED;
							else
							{
#ifdef _MACOSX
								// tperry 7-12-2025 -- Fix radio button autohilite toggle
								// Radio buttons should toggle their hilite state, not just set it ON
								// If in a family, the radio() call below will handle group behavior
								state ^= CS_HILITED;
#else
								state |= CS_HILITED;
#endif
							}
						}
						// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
						layer_redrawall();
					}
					else
						if ((state & CS_HILITED && (flags & F_AUTO_HILITE || family != 0)) ||
							(state & CS_ARMED && flags & F_AUTO_ARM))
						{
							if (getstyleint(flags) == F_CHECK)
							{
								if (flags & F_AUTO_ARM && state & CS_ARMED
								        && flags & F_AUTO_HILITE)
									state ^= CS_HILITED;
							}
							else
								if (getstyleint(flags) == F_RADIO)
								{
									if (flags & F_AUTO_ARM && flags & F_AUTO_HILITE)
									{
										if (state & CS_ARMED)
											state |= CS_HILITED;
										else
											state &= ~CS_HILITED;
									}
								}
								else
									state &= ~CS_HILITED;
							state &= ~CS_ARMED;
							reseticon();

							// MW-2011-08-30: [[ Layers ]] Potentially invalidate the whole object
							//   if flags and settings mean it is warranted.
							mayberedrawall();
						}
					sethilite(0, (state & CS_HILITED) != 0);
					if (state & CS_HILITED)
						radio();
				}
				if (!p_release && OXTU_point_in_rect(rect, mx, my))
				{
					state |= CS_VISITED;
					message_with_valueref_args(OXTM_mouse_up, OXTSTR("1"));
				}
				else
					message_with_valueref_args(OXTM_mouse_release, OXTSTR("1"));
			}
			break;
		case T_BUTTON:
		case T_POINTER:
			end(true, p_release);
			break;
		case T_HELP:
			help();
			break;

		default:
			return False;
		}
	}
	else
	{
		if (!p_release && OXTU_point_in_rect(rect, mx, my))
		{
			state |= CS_VISITED;
			message_with_args(OXTM_mouse_up, which);
		}
		else
			message_with_args(OXTM_mouse_release, which);
	}
	if (state & CS_ARMED)
	{
		state &= ~CS_ARMED;
		reseticon();
		// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
		layer_redrawall();
	}
    
    // FG-2014-09-16: [[ Bugfix 13278 ]] Clear the mouse focus if this is not
    // an auto-arming button (e.g. a button within a menu).
    if (!(flags & F_AUTO_ARM))
        state &= ~CS_MFOCUSED;
    
	return True;
}

Boolean OXTButton::doubledown(uint2 which)
{
	int2 tx = mx;
	int2 ty = my;
	OXTStack *sptr = OXTInputGetMouseStack();
	if (menu.IsValid() && sptr != nil)
	{
		OXTRectangle trect = sptr->getrect();
		tx = mx + trect.x;
		ty = my + trect.y;
	}

	// MW-2007-08-13: [[ Bug 3192 ]] Multiple clicks on a popup menus scrollbar closes it
	//   This seems to have been caused by messages not being passed to the control.
	if (getstack()->gettool(this) == T_BROWSE)
	{
		if (entry != NULL && OXTU_point_in_rect(entry->getrect(), mx, my))
		{
			state |= CS_FIELD_GRAB;
			return OXTKeptControl(entry)->doubledown(which);
		}
		else if (state & CS_SUBMENU && menu.IsValid() && OXTU_point_in_rect(menu->getrect(), tx, ty))
		{
			state |= CS_FIELD_GRAB;
			return menu->doubledown(which);
		}
	}

	return OXTControl::doubledown(which);
}

Boolean OXTButton::doubleup(uint2 which)
{
	// MW-2007-08-13: [[ Bug 3192 ]] Multiple clicks on a popup menus scrollbar closes it
	//   This seems to have been caused by messages not being passed to the control.
	if (getstack()->gettool(this) == T_BROWSE && state & CS_FIELD_GRAB)
	{
		state &= ~CS_FIELD_GRAB;
		if (entry != NULL)
			return OXTKeptControl(entry)->doubleup(which);
		else if (state & CS_SUBMENU && menu.IsValid())
			return menu -> doubleup(which);
	}
	return OXTControl::doubleup(which);
}

#ifdef _MAC_DESKTOP
void OXTButton::timer(OXTNameRef mptr, OXTParameter *params)
{
	if (OXTNameIsEqualToCaseless(mptr, OXTM_internal))
		tick(mptr, THROB_RATE, (state & CS_SHOW_DEFAULT) != 0 && (flags & F_DISABLED) == 0);
	else
		OXTControl::timer(mptr, params);
}
#endif

uint2 OXTButton::gettransient() const
{
	uint2 b = 0;
	if (state & CS_SHOW_DEFAULT)
		b += OXTThemeGetLook() == LF_WIN95 ? WIN95_DEFAULT_WIDTH : MOTIF_DEFAULT_WIDTH;
	if (needfocus())
		b += OXTfocuswidth;
	if (IsMacLFAM()
	        && getstyleint(flags) == F_MENU && menumode == WM_TOP_LEVEL)
		b += AQUA_FUDGE;
	return b;
}


void OXTButton::applyrect(const OXTRectangle &nrect)
{	
	rect = nrect;
	OXTRectangle trect;
	if (entry != NULL)
	{
		if (OXTThemeGetCurrent() && OXTThemeGetCurrent()->iswidgetsupported(WTHEME_TYPE_COMBO))
		{
			//get rect of comboentry field in combobox
			OXTWidgetInfo winfo;
			winfo.type = WTHEME_TYPE_COMBO;
			getwidgetthemeinfo(winfo);
			OXTRectangle comboentryrect;
			winfo.part = WTHEME_PART_COMBOTEXT;
			OXTThemeGetCurrent()->getwidgetrect(winfo, WTHEME_METRIC_PARTSIZE,rect,comboentryrect);
			//now get contents rect for comboentry rect (to display MC borderless field in)
			winfo.type = WTHEME_TYPE_COMBOTEXT;
			OXTThemeGetCurrent()->getwidgetrect(winfo, WTHEME_METRIC_CONTENTSIZE,comboentryrect,trect);

			// PM-2015-10-12: [[ Bug 16193 ]] Make sure the label stays always within the combobox when resizing
			trect.y = nrect.y + nrect.height / 2 - trect.height / 2;
		}
		else
		{
			trect = OXTU_reduce_rect(nrect, borderwidth);
			trect.width -= trect.height;

			if (IsMacEmulatedLF())
				trect.width -= 5;
		}
		entry->setrect(trect);
	}

	// MW-2010-06-07: [[ Bug 8746 ]] Make sure we rebuild the menu after freeing it,
	//   thus ensuring accelerators are not lost.
	if (menu.IsValid())
	{
		freemenu(False);
		findmenu(true);
	}
}

void OXTButton::closemenu(Boolean kfocus, Boolean disarm)
{	
	if (state & CS_MENU_ATTACHED)
		OXTObject::closemenu(kfocus, True);
	else
	{
		if (!(state & CS_SUBMENU))
			return;
		if (!opened)
			findmenu(true);
		if (menumode != WM_CASCADE || !(flags & F_AUTO_ARM))
		{
			OXTscreen->ungrabpointer();
			OXTdispatcher->removemenu();
		}
		if (disarm)
		{
			state &= ~CS_ARMED;
			ishovering = False;
			reseticon();
		}
		// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
		layer_redrawall();
        if (menu.IsValid())
        {
            // A stack that is the menu gets messages when it closes. A handler of these may close
            // the card or the stack of the button, which closes the menu.
            if (kfocus && !(state & CS_MFOCUSED))
            {
                menu->setstate(True, CS_KFOCUSED); // override state
                menu->kunfocus();
            }
        
            OXTButton *focused = NULL;
            if (menu.IsValid())
                focused = (OXTButton *)menu->getcurcard()->getmfocused();
            if (focused != NULL && focused->gettype() == CT_BUTTON
                    && focused->getmenumode() == WM_CASCADE)
                OXTKeptControl(focused)->closemenu(kfocus, disarm);

            if (menu.IsValid())
                menu->close();

            // (Then all that follows is done)
            if (!(state & CS_SUBMENU))
                return;
        }
		state &= ~(CS_SUBMENU | CS_MOUSE_UP_MENU);
		menudepth--;
		
		if (menuobjectkeepers == 0)
			OXTMenusForgetMenuObject(this);
	}
}

OXTControl *OXTButton::clone(Boolean attach, Object_pos p, bool invisible)
{
	OXTButton *newbutton = new (nothrow) OXTButton(*this);
	if (attach)
		newbutton->attach(p, invisible);
	return newbutton;
}

size_t OXTButton::getsizeofcopy(size_t& x_largest)
{
	size_t t_size = OXTControl::getsizeofcopy(x_largest);
	if (bdata != NULL)
	{
		// (For each card whether it is hilited)
		OXTCdata *t_data = bdata;
		do
		{
			t_size += 64;
			t_data = t_data->next();
		}
		while (t_data != bdata);
	}
	return t_size;
}


OXTControl *OXTButton::findnum(Chunk_term type, uint2 &num)
{
	if ((type == CT_BUTTON || type == CT_LAYER
	        || (type == CT_MENU && getstyleint(flags) == F_MENU
	            && menumode == WM_PULLDOWN)) && num-- == 0)
		return this;
	else
		return NULL;
}

OXTControl *OXTButton::findname(Chunk_term type, OXTNameRef p_name)
{
    if ((type == gettype() || type == CT_LAYER
            || (type == CT_MENU && getstyleint(flags) == F_MENU
                && menumode == WM_PULLDOWN))
            && OXTU_matchname(p_name, gettype(), getname()))
        return this;
	else
		return NULL;
}

Boolean OXTButton::count(Chunk_term type, OXTObject *stop, uint2 &num)
{
	if (type == CT_BUTTON || type == CT_LAYER
	        || (type == CT_MENU && getstyleint(flags) == F_MENU
	            && menumode == WM_PULLDOWN))
		num++;
	if (stop == this)
		return True;
	return False;
}

Boolean OXTButton::maskrect(const OXTRectangle &srect)
{
	if (!(flags & F_VISIBLE || showinvisible()))
		return False;
	OXTRectangle trect = rect;
	if (getstyleint(flags) == F_MENU && menumode == WM_TOP_LEVEL)
	{
		if (getstack()->gettool(this) != T_POINTER)
			trect.height = OXTRealToInteger<uint2>(8 + OXTFontGetAscent(m_font));
	}
	OXTRectangle drect = OXTU_intersect_rect(srect, trect);
	return drect.width != 0 && drect.height != 0;
}

void OXTButton::installaccels(OXTStack *stack)
{
	if (accelkey != 0)
		OXTMenuKeysAdd(this, stack, accelkey, accelmods);
}

void OXTButton::removeaccels(OXTStack *stack)
{
	if (accelkey != 0)
		OXTMenuKeysRemove(this, stack);
}

OXTCdata *OXTButton::getdata(uint4 cardid, Boolean clone)
{
	if (bdata != NULL)
	{
		if (flags & F_SHARED_HILITE)
			cardid = 0;
		OXTCdata *bptr = bdata;
		do
		{
			if (bptr->getid() == cardid)
			{
				if (clone || cardid == 0)
					return new OXTCdata(*bptr);
				else
					return (OXTCdata *)bptr->remove(bdata);
			}
			bptr = (OXTCdata *)bptr->next();
		}
		while (bptr != bdata);
	}
	return new OXTCdata(cardid);
}

void OXTButton::replacedata(OXTCdata *&data, uint4 newid)
{
	if (data == NULL)
		return;
	if (flags & F_SHARED_HILITE)
		newid = 0;
	OXTCdata *foundptr = getbptr(newid);
	foundptr->remove
	(bdata);
	delete foundptr;
	OXTCdata *bptr = (OXTCdata *)data->remove(data);
	bptr->setid(newid);
	bptr->appendto(bdata);
	if (opened)
	{
		switch(gethilite(newid).value)
		{
		case kOXTTristateTrue:
			state |= CS_HILITED;
			state &= ~CS_MIXED;
			break;
		case kOXTTristateFalse:
			state &= ~(CS_HILITED | CS_MIXED);
			break;
		case kOXTTristateMixed:
			state &= ~CS_HILITED;
			state |= CS_MIXED;
			break;
		}
		// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
		layer_redrawall();
	}
}

void OXTButton::compactdata()
{
	if (bdata != NULL)
	{
		OXTStack *sptr = getstack();
		OXTCdata *bptr = bdata;
		Boolean check;
		OXTObject *tparent = this;
		while (tparent->getparent()->gettype() == CT_GROUP)
			tparent = tparent->getparent();
		uint4 tid = tparent->getid();
		do
		{
			check = False;
			OXTCdata *nbptr = (OXTCdata *)bptr->next();
			uint4 cid = bptr->getid();
			if (cid != 0 && (flags & F_SHARED_HILITE || !sptr->checkid(cid, tid)))
			{
				bptr->remove
				(bdata);
				delete bptr;
				if (bdata == NULL)
					break;
				check = True;
			}
			bptr = nbptr;
		}
		while (check || bptr != bdata);
	}
}

void OXTButton::resetfontindex(OXTStack *oldstack)
{
	if (bdata != NULL)
	{
		OXTCdata *bptr = bdata;
		OXTCdata *tptr = (OXTCdata *)bptr->remove
		                (bptr);
		if (!(flags & F_SHARED_TEXT))
			tptr->setid(getcard()->getid());
		bdata = tptr;
		while (bptr != NULL)
		{
			tptr = (OXTCdata *)bptr->remove(bptr);
			delete tptr;
		}
	}
	OXTControl::resetfontindex(oldstack);
}

void OXTButton::activate(Boolean notify, KeySym p_key)
{
	if (flags & F_DISABLED)
		return;
	if (findmenu(true))
	{
		bool t_disabled;
        t_disabled = false;
		OXTAutoStringRef t_pick;
		
		if (menu.IsValid())
			menu->findaccel(p_key, &t_pick, t_disabled);
		if (OXTStringIsEmpty(*t_pick))
		{
			if (OXTInputGetModifiers() & MS_MOD1)
			{
				message_with_args(OXTM_mouse_down, menubutton);
				if (findmenu())
					openmenu(True);
			}
		}
		else
		{
			if (!t_disabled)
				handlemenupick(*t_pick, nil);
		}
	}
	else
	{
		if (flags & F_AUTO_HILITE)
		{
			if (getstyleint(flags) == F_RADIO)
			{
				sethilite(0, True);
				// MH-2007-03-20: [[ Bug 2581 ]] If a radio button is hilited using the keyboard, others in the group are not unhilited (when radioBehavior is set).
				if (parent->gettype() == CT_GROUP)
				{
					OXTGroup *gptr = parent.GetAs<OXTGroup>();
					gptr->radio(0, this);
				}
				reseticon();
				radio();
			}
			else if (getstyleint(flags) != F_RADIO || !(state & CS_HILITED))
			{
				state ^= CS_HILITED;
				uint2 oldstate = OXTInputGetButtons();
				OXTInputSetButtons(Button1);
				reseticon();
				// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
				layer_redrawall();
				OXTInputSetButtons(oldstate);
				if (getstyleint(flags) != F_CHECK)
				{
					state ^= CS_HILITED;
					// MW-2011-08-18: [[ Redraw ]] Force a screen update to
					//   ensure the hilite is shown.
					OXTRedrawUpdateScreen();
					OXTscreen->wait(HILITE_INTERVAL, False, False);
				}
				else
					sethilite(0, (state & CS_HILITED) != 0);
			}
			state |= CS_VISITED;
			reseticon();
			// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
			layer_redrawall();
		}
		message_with_valueref_args(OXTM_mouse_up, OXTSTR("1"));
		OXTdispatcher->closemenus();
	}
}

void OXTButton::setupmnemonic()
{
	if (opened && mnemonic != 0)
	{
		OXTStringRef t_label = getlabeltext();
		if (!isdisabled() && !OXTStringIsEmpty(t_label) && mnemonic <= OXTStringGetLength(t_label))
		{
			codepoint_t t_codepoint = OXTStringGetCodepointAtIndex(t_label, mnemonic - 1);
			getstack()->addmnemonic(this, t_codepoint);
			if (!OXTStringIsEmpty(*menustring) || !OXTNameIsEmpty(*menuname))
				OXTMenuLettersAdd(this, t_codepoint);
		}
	}
}

void OXTButton::clearmnemonic()
{
	if (mnemonic != 0)
	{
		getstack()->deletemnemonic(this);
		OXTMenuLettersRemove(this);
	}
}

OXTCdata *OXTButton::getbptr(uint4 cardid)
{
	OXTCdata *foundptr = NULL;
	if (bdata != NULL)
	{
		OXTCdata *tptr = bdata;
		do
		{
			if (tptr->getid() == cardid)
			{
				foundptr = tptr;
				break;
			}
			tptr = (OXTCdata *)tptr->next();
		}
		while (tptr != bdata);
	}
	if (foundptr == NULL)
	{
		foundptr = new (nothrow) OXTCdata(cardid);
		foundptr->appendto(bdata);
	}
	return foundptr;
}

uint2 OXTButton::getfamily()
{
	return family;
}

OXTTristate OXTButton::gethilite(uint4 parid)
{
	if (flags & F_SHARED_HILITE)
		parid = 0;
	else
		if (parid == 0)
			parid = getcard()->getid();
	OXTCdata *foundptr = getbptr(parid);
	foundptr->totop(bdata);
	return foundptr->getset();
}

void OXTButton::setdefault(Boolean def)
{
	Boolean cs = (state & CS_SHOW_DEFAULT) != 0;
	if (def != cs)
	{
		uint2 t_old_trans;
		t_old_trans = gettransient();
		if (def)
			state |= CS_SHOW_DEFAULT;
		else
			state &= ~CS_SHOW_DEFAULT;
		// MW-2011-08-18: [[ Layers ]] Invalidate the whole object, noting
		//   possible change in transient.
		layer_transientchangedandredrawall(t_old_trans);
	}
}

Boolean OXTButton::sethilite(uint4 parid, OXTTristate hilite)
{
	Boolean set
		= True;
	if (flags & F_SHARED_HILITE)
		parid = 0;
	else
		if (parid == 0)
			parid = getcard()->getid();
		else
			set
				= parid == getcard()->getid();
	OXTCdata *foundptr = getbptr(parid);
	
	bool t_hilite_changed;
	t_hilite_changed = hilite != OXTTristate(foundptr -> getset());
	
	foundptr->setset(!hilite.isFalse());
	uint4 oldstate = state;
	if (opened && set)
			switch (hilite.value)
			{
			case kOXTTristateTrue:
				state |= CS_HILITED;
				state &= ~CS_MIXED;
				break;
			case kOXTTristateFalse:
				state &= ~(CS_HILITED | CS_MIXED);
				break;
			case kOXTTristateMixed:
				state &= ~CS_HILITED;
				state |= CS_MIXED;
			}
	
	if (t_hilite_changed)
		signallisteners(P_HILITE);
	
	return state != oldstate;
}

void OXTButton::resethilite(uint4 parid, OXTTristate hilite)
{
	if (sethilite(parid, hilite))
	{
		reseticon();
		// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
		layer_redrawall();
	}
}

void OXTButton::getentrytext()
{
    // MW-2012-02-21: [[ FieldExport ]] Use the new plain text export method.
    OXTAutoStringRef t_label;
    if (entry -> exportasplaintext((uinteger_t)0, 0, INT32_MAX, &t_label))
        label . Reset(*t_label);
    
    // SN-2014-08-05: [[ Bug 13100 ]] An empty label is not an issue,
    //  we need to rely on the F_LABEL flag
    flags |= F_LABEL;
}

void OXTButton::createentry()
{
	// MW-2012-02-16: [[ FontRefs ]] Only create the entry if the control is
	//   open. This is because 'setupentry' requires a fontref to complete.
	if (opened != 0)
	{
		entry = (OXTField *)OXTTemplatesGetField()->clone(False, OP_NONE, false);
		// MW-2005-08-16: [[Bug 2820]] If we can't be selected, let us make sure our field can't either!
		entry->setextraflag(getextraflag(EF_CANT_SELECT), EF_CANT_SELECT);
		entry->setupentry(this, *label);
		entry->open();
		setrect(rect);
	}
}

// A handler of a message that the field has sent may be what makes it go (it deletes the
// button, leaves the card or sets the style). So the field stays in memory while one of its
// functions runs, as an object that a script deletes does.
void OXTButton::deleteentry()
{
	getentrytext();
	entry->close();
	OXTUndoForgetObject(entry);
	entry->removereferences();
	entry->scheduledelete();
	entry = NULL;
}

//major menustring
//void OXTButton::getmenuptrs(const char *&sptr, const char *&eptr)
OXTRange OXTButton::getmenurange()
{
	uindex_t sptr;
	uindex_t i = 0;
	OXTRange t_search;
	uindex_t t_length;
	t_length = OXTStringGetLength(*menustring);
	t_search = OXTRangeMake(0, t_length);
	if (OXTStringIsEmpty(*menustring))
		return OXTRangeMake(0, 0);

	do
	{
		// Finds the first newline character in the string.
		// If there is no newline character, then if this is the last item in the string, the returned range is the
		// remainder of the string. Otherwise, there are no more items in the string and an empty range is returned.
		//
		// If a newline was found and this is not the last item in the history, move past the newline and continue.
		// Otherwise, terminate and return.
			
		sptr = t_search.offset;
		OXTRange t_temp;
		if (!OXTStringFind(*menustring, t_search, OXTSTR("\n"), kOXTStringOptionCompareExact, &t_temp))
		{
			if (++i == menuhistory)
				return OXTRangeMakeMinMax(sptr, t_length);
			else
				return OXTRangeMake(0, 0);
			break;
		}
			
		t_search.offset = t_temp.offset;
		if (++i < menuhistory)
			t_search.offset++;
		t_search.length = t_length - t_search.offset;
	}
	while (i < menuhistory);
		
	return OXTRangeMakeMinMax(sptr, t_search.offset);
}

// OXT-Beyond: menuflags are the flags of the (sub)menu made here, and
// parentmenuflags those of the menu its cascade item is in: they differ only
// for a submenu with marks under a menu with none (ButtonMenuCallback::
// closelevel)
void OXTButton::makemenu(sublist *bstack, int2 &stackdepth, uint2 menuflags, uint2 parentmenuflags, OXTFontRef fontref)
{
	Boolean isxp = OXTThemeGetCurrent() && OXTThemeGetCurrent()->getthemeid() == LF_NATIVEWIN;
	uint2 pwidth = 0;
	if (stackdepth > 0)
	{
		OXTStringRef t_lastname = OXTNameGetString(bstack[stackdepth].parent->getname());
        // MM-2014-04-16: [[ Bug 11964 ]] Pass through the transform of the stack to make sure the measurment is correct for scaled text.
        pwidth = OXTFontMeasureText(fontref, t_lastname, getstack() -> getdevicetransform()) + 16;
	}
	sublist *m = &bstack[stackdepth--];

	m -> maxwidth += m -> maxaccelwidth + 12;

	uint2 ty;
	uint2 menuwidth, menuheight;
	if (isxp && OXTOSVersionGetCurrent() >= OXTOSVersionMake(6,0,0))
	{
		ty = 3;
		m -> maxwidth += 22 + 4 + 2 + 4 + 17; // Icon - pad - Gutter - pad - ... - Submenu

		OXTButton *bptr;
		bptr = m -> buttons;
		do
		{
			if (bptr -> menucontrol == MENUCONTROL_SEPARATOR)
			{
				bptr -> rect . x = 3 + 22 + 4 + 2;
				bptr -> rect . width = m -> maxwidth - (22 + 4 + 2);
				bptr -> rect . height = 6;
				bptr -> rect . y = ty + 1;
				ty += 1 + 6 + 3;
			}
			else
			{
				bptr -> rect . x = 3;
				bptr -> rect . width = m -> maxwidth;
				bptr -> rect . height += 2;
				bptr -> rect . y = ty;
				ty += bptr -> rect . height;

				bptr -> leftmargin = 22 + 4 + 2 + 4;
				bptr -> topmargin += 2;
				bptr -> bottommargin += 2;
				bptr -> rightmargin = 17;
			}
			bptr = (OXTButton *)bptr->next();
		}
		while (bptr != m->buttons);
		menuwidth = m -> maxwidth + 3 + 3;
		menuheight = ty + 3;
	}
	else
	{
		uint1 leftmmargin,rightmmargin,topmmargin,bottommmargin;
		uint1 leftmitemmargin,rightmitemmargin;
		uint1  dividerpadding;
		uint4  menuitempadding = 0;
		uint1 dividersize;
		if (isxp)
		{
			dividersize = 1;
			dividerpadding = 4;
			leftmitemmargin = rightmitemmargin = 17;
			leftmmargin = rightmmargin = topmmargin = bottommmargin = 3;
		}
		else
		{
			dividersize = 2;
			dividerpadding = 2;
			leftmmargin = rightmmargin = topmmargin = bottommmargin = IsMacEmulatedLF() ? 1 : 2;
			leftmitemmargin = (uint1)leftmargin;
			rightmitemmargin = (uint1)rightmargin;
		}
		m->maxwidth += leftmitemmargin + rightmitemmargin;
		if ((getstyleint(menuflags) == F_CHECK || getstyleint(menuflags) == F_RADIO) && !isxp)
			m->maxwidth += CHECK_SIZE + leftmargin;

		if (IsMacEmulatedLF() && menumode == WM_OPTION
				&& m->maxwidth < rect.width - rect.height - 12)
			m->maxwidth = rect.width - rect.height - 12;
		ty = topmmargin;
		OXTButton *bptr = m->buttons;
		do
		{
			Boolean isdivider = bptr->rect.height == dividersize;
			//xp has extra padding between dividers
			uint2 pad = isdivider ? dividerpadding: menuitempadding;
			//xp has a left margin for buttons
			if (isxp)
			{
				if ((getstyleint(menuflags) == F_CHECK || getstyleint(menuflags) == F_RADIO) && bptr->menumode != WM_CASCADE)
					bptr->leftmargin = OXTU_max(leftmitemmargin - CHECK_SIZE - leftmargin + 2,0);
				else
					bptr->leftmargin = leftmitemmargin;
			}
			//dividers in xp width of menu
			bptr->rect.x = leftmmargin;
			bptr->rect.width = m->maxwidth;
			bptr->rect.y = ty + pad;
			ty += bptr->rect.height + (pad << 1);
			bptr = (OXTButton *)bptr->next();
		}
		while (bptr != m->buttons);
		menuwidth = m->maxwidth + leftmmargin + rightmmargin;
		menuheight = ty + bottommmargin;
	}

	OXTStack *newmenu = static_cast<OXTStack *>(OXTObjectGetHost()->CreateObject(OT_STACK));
	OXTMust(newmenu != nil);

	newmenu->setparent(m->parent);
	newmenu->createmenu(m->buttons, menuwidth, menuheight);
	newmenu->menuwindow = True;
	OXTdispatcher->appendpanel(newmenu);
	if (m->parent == this)
    {
		menu = newmenu->GetHandle();
        newmenu -> addneed(this);
    }
	else
	{
		m->parent->menu = newmenu->GetHandle();
        newmenu -> addneed(m->parent);
        
		m->parent->menumode = WM_CASCADE;
		if (getstyleint(parentmenuflags) == F_CHECK || getstyleint(parentmenuflags) == F_RADIO)
			m->parent->leftmargin += CHECK_SIZE + leftmargin;
		m->parent->flags = (m->parent->flags & ~F_STYLE) | F_MENU;
	}
	if (stackdepth >= 0 && pwidth > bstack[stackdepth].maxwidth)
		bstack[stackdepth].maxwidth = pwidth;
}

void setmenutagflag(OXTButton *p_button, bool p_hastags)
{
	OXTStack *t_menu = p_button->getmenu();
	if (t_menu != NULL)
	{
		OXTControl *controls = t_menu->getcontrols();
		if (controls != NULL)
		{
			OXTButton *bptr = (OXTButton *)controls;
			do
			{
				bptr->setmenuhasitemtags(p_hastags);
				if (bptr->getmenumode() == WM_CASCADE && bptr->getmenu() != NULL)
				{
					setmenutagflag(bptr, p_hastags);
				}
				bptr = (OXTButton *)bptr->next();

			}
			while (bptr != controls);
		}
	}
}

class ButtonMenuCallback : public IParseMenuCallback
{
	OXTButton *parent;
	uint4 menuflags;
	sublist bstack[MAX_SUBMENU_DEPTH];
	int2 stackdepth;

	OXTFontRef fontref;
	uint2 fheight;

public:
	ButtonMenuCallback(OXTButton *p_parent, uint4 p_menuflags)
	{
		parent = p_parent;
		menuflags = p_menuflags;

		// MW-2012-02-16: [[ FontRefs ]] Menus are built from controls that may be closed.
		//   Therefore, we create a new fontref from the parent's styling here.
		OXTNameRef fname;
		uint2 fsize, fstyle;
		parent -> getfontattsnew(fname, fsize, fstyle);
		OXTMust(OXTFontCreate(fname, OXTFontStyleFromTextStyle(fstyle), fsize, fontref));

		fheight = parent -> gettextheight();

		bstack[0].parent = parent;
		bstack[0].buttons = NULL;
		bstack[0].f = 1;
		bstack[0].maxwidth = 0;
		bstack[0].maxaccelwidth = 0;
		bstack[0].marked = false;
		stackdepth = 0;
	}

	~ButtonMenuCallback()
	{
		OXTFontRelease(fontref);
	}

	ButtonMenuCallback(const ButtonMenuCallback&) = delete;
	ButtonMenuCallback& operator = (const ButtonMenuCallback&) = delete;

	// OXT-Beyond: makes the (sub)menu at the top of bstack. A menu's items
	// are check items, drawn with room for a tick, when a line of its top
	// level begins with a mark (findmenu: menuflags), and then so are every
	// submenu's, as before. Until 0.2.7 the marks of a submenu under a top
	// level with none were parsed (an item of !c was hilited) but never
	// drawn, wherever the engine draws its menus (Linux, the web, Windows'
	// classic look): File > Import Stack's HyperCard options in the IDE
	// looked unticked whatever they were set to (seth, the web IDE on
	// Windows 11). Such a submenu's own items are check items now, a radio
	// item staying one, and only its own: its parent level, the menu's top
	// level among them, is laid out and drawn as before, and so is every
	// menu with no mark at all, and every menu whose top level has one.
	void closelevel()
	{
		uint2 t_parentflags = menuflags;
		uint2 t_levelflags = menuflags;
		if (stackdepth > 0 && bstack[stackdepth].marked && getstyleint(menuflags) != F_CHECK && getstyleint(menuflags) != F_RADIO)
		{
			t_levelflags = (menuflags & ~F_STYLE) | F_CHECK;
			OXTButton *t_item = bstack[stackdepth].buttons;
			if (t_item != NULL)
			{
				do
				{
					// An item that opens a deeper submenu (made already,
					// which gave it the menu style that draws its arrow)
					// keeps its style, and its words move over to the
					// check column, as makemenu moves a cascade item's
					// in a menu whose top level has a mark
					if (t_item->menucontrol == MENUCONTROL_ITEM && t_item->menumode == WM_CASCADE)
						t_item->leftmargin += CHECK_SIZE + parent->leftmargin;
					else if (t_item->menucontrol == MENUCONTROL_ITEM && getstyleint(t_item->flags) != F_RADIO)
						t_item->flags = (t_item->flags & ~F_STYLE) | F_CHECK;
					t_item = (OXTButton *)t_item->next();
				}
				while (t_item != bstack[stackdepth].buttons);
			}
		}
		parent->makemenu(bstack, stackdepth, t_levelflags, t_parentflags, fontref);
	}

	virtual bool ProcessItem(OXTMenuItem *p_menuitem)
	{
		int2 newdepth = p_menuitem->depth;
		if (newdepth > 0 && newdepth > stackdepth
		        && stackdepth < MAX_SUBMENU_DEPTH - 1
		        && bstack[stackdepth].buttons != NULL)
		{
			bstack[++stackdepth].maxwidth = 0;
			bstack[stackdepth].maxaccelwidth = 0;
			bstack[stackdepth].parent = bstack[stackdepth - 1].buttons->prev();
			bstack[stackdepth].buttons = NULL;
			bstack[stackdepth].f = 1;
			bstack[stackdepth].marked = false;
		}
		while (newdepth < stackdepth)
			closelevel();
		OXTButton *newbutton = new (nothrow) OXTButton;
		newbutton->appendto(bstack[stackdepth].buttons);
		// (An item without memory for its name has none)
		OXTNewAutoNameRef t_name;
		if (OXTNameCreate(!OXTStringIsEmpty(p_menuitem->tag) ? p_menuitem->tag : p_menuitem->label, &t_name))
			newbutton->setname(*t_name);
		else
			OXTNoMemoryTellScript();

#ifndef TARGET_PLATFORM_MACOS_X
		OXTAutoStringRef t_label;
		if (OXTStringMutableCopy(p_menuitem->label, &t_label)
		        && OXTStringFindAndReplaceChar(*t_label, '\t', ' ', kOXTStringOptionCompareExact)
		        && t_label . MakeImmutable())
			OXTValueAssign(p_menuitem->label, *t_label);
		else
			OXTNoMemoryTellScript();
#endif

		newbutton->menubutton = parent->menubutton;
		newbutton->menucontrol = MENUCONTROL_ITEM;
        newbutton->m_theme_type = kOXTPlatformControlTypeMenu;
		if (OXTStringGetNativeCharAtIndex(OXTNameGetString(newbutton->getname()), 0) == '-')
		{
			newbutton->rect.height = 2;
			newbutton->flags = DIVIDER_FLAGS;
			newbutton->menucontrol = MENUCONTROL_SEPARATOR;
            newbutton->m_theme_type = kOXTPlatformControlTypeMenu;
			if (OXTThemeGetCurrent() && OXTThemeGetCurrent()->getthemeid() == LF_NATIVEWIN)
			{
				newbutton->rect.height = 1;
				newbutton->flags &= ~F_3D;
			}
			bstack[stackdepth].f++;
		}
		else
		{
			newbutton->flags = menuflags;
			newbutton->rect.height = fheight + parent->menubuttonheight;

			if (p_menuitem->is_disabled)
			{
				newbutton->flags |= F_DISABLED;
			}
			
			if (p_menuitem->is_hilited)
				newbutton->sethilite(0, True);

			if (p_menuitem->has_mark)
				bstack[stackdepth].marked = true;
				
			if (p_menuitem->is_radio)
			{
				newbutton->family = bstack[stackdepth].f;
				newbutton->flags &= ~F_STYLE;
				newbutton->flags |= F_RADIO;
			}
				
			if (parent->menumode != WM_OPTION)
			{
				newbutton->mnemonic = p_menuitem->mnemonic;
			}
			if (parent->menumode == WM_PULLDOWN)
			{
				if (p_menuitem->accelerator != 0)
				{
					uint1 t_mods = p_menuitem->modifiers;
					KeySym t_key = p_menuitem->accelerator;
					OXTStringRef t_keyname = p_menuitem->accelerator_name;

					if ((t_mods & (MS_MAC_CONTROL | MS_CONTROL | MS_ALT)) || t_keyname)
					{
						KeySym t_accelkey = OXTKeySymToLower(t_key);
						OXTMenuKeysAdd(parent, parent->getstack(), t_accelkey, t_mods);
						newbutton->accelkey = t_accelkey;
						newbutton->accelmods = t_mods;

						// ******
						// The following text requires localization
						// ******
						OXTAutoStringRef t_acceltext;
						OXTMust(OXTStringCreateMutable(0, &t_acceltext));
						if (t_mods & MS_MAC_CONTROL)
							OXTMust(OXTStringAppendFormat(*t_acceltext, "Ctrl+"));
						if (MS_MAC_CONTROL != MS_CONTROL && t_mods & MS_CONTROL)
							OXTMust(OXTStringAppendFormat(*t_acceltext, "Cmd+"));
						if (t_mods & MS_ALT)
							OXTMust(OXTStringAppendFormat(*t_acceltext, "Alt+"));
						if (t_mods & MS_SHIFT)
							OXTMust(OXTStringAppendFormat(*t_acceltext, "Shift+"));
						bool t_has_key;
						if (t_keyname != NULL && !OXTStringIsEmpty(t_keyname))
							t_has_key = OXTStringAppend(*t_acceltext, t_keyname);
						else
                        {
							codepoint_t t_codepoint;
                            OXTAutoStringRef t_key_text;
                            
                            if (t_key < 0x7f)
                                t_codepoint = t_key;
                            else if ((t_key & XK_Class_mask) == XK_Class_codepoint)
                                t_codepoint = t_key & XK_Codepoint_mask;
                            else
                                t_codepoint = 0;    // Shouldn't happen!
                            
                            t_has_key = OXTStringCreateWithBytes((const byte_t*)&t_codepoint, 4, kOXTStringEncodingUTF32, false, &t_key_text)
                                        && OXTStringAppend(*t_acceltext, *t_key_text);
                        }

						if (t_has_key && t_acceltext . MakeImmutable())
							newbutton->acceltext . Reset(*t_acceltext);
						else
							OXTNoMemoryTellScript();
					}
				}
			}
            // MM-2014-04-16: [[ Bug 11964 ]] Pass through the transform of the stack to make sure the measurment is correct for scaled text.
            int32_t width = OXTFontMeasureText(fontref, p_menuitem->label, parent -> getstack() -> getdevicetransform());
			if (!OXTStringIsEmpty(*newbutton->acceltext))
                bstack[stackdepth].maxaccelwidth = OXTU_max(bstack[stackdepth].maxaccelwidth, OXTFontMeasureText(fontref, *newbutton->acceltext, parent -> getstack() -> getdevicetransform()));

			if (width > bstack[stackdepth].maxwidth)
				bstack[stackdepth].maxwidth = width;
			newbutton->label . Reset(p_menuitem->label);
			newbutton -> flags |= F_LABEL;
		}
		return false;
	}

	virtual bool End(bool p_has_tags)
	{
		parent->menuhasitemtags = p_has_tags;
		
		// (Without memory for the lines of its text there are no items, and there is no menu)
		if (bstack[0].buttons == NULL)
			return false;
		
		while (stackdepth >= 0)
			closelevel();
		setmenutagflag(parent, true);
		return false;
	}
};

Boolean OXTButton::findmenu(bool p_just_for_accel)
{
	// A script can delete the button in the message that comes before its menu opens. A menu that
	// is made for it then is taken down too late: when the engine quits, after the list of menus.
	if (isdeleted())
		return False;
	
	if (!OXTNameIsEmpty(*menuname))
	{
		if (!(menu.IsValid()))
		{
			OXTStack * t_stack;
			{
				OXTErrorsLocked t_locked;
				t_stack = OXTObjectGetHost()->FindStack(getstack(), *menuname);
			}
            if (t_stack != nil)
            {
			    menu = t_stack->GetHandle();
				t_stack->addneed(this);
            }
		}
	}
	else if (!OXTStringIsEmpty(*menustring) && getstyleint(flags) == F_MENU)
	{
		if (menumode == WM_TOP_LEVEL)
		{
			splittabs();
		}
		else if (!(menu.IsValid()))
		{
			uint2 fheight;
			fheight = gettextheight();
			if (menumode == WM_COMBO || (menumode == WM_OPTION && OXTThemeGetLook() == LF_WIN95))
			{
				uindex_t nlines = 1;
				//major menustring
				nlines = OXTStringCountChar(*menustring, OXTRangeMake(0, OXTStringGetLength(*menustring)), '\n', kOXTStringOptionCompareExact) + 1;

				OXTField *fptr = new (nothrow) OXTField;
				uint2 height;
				if (nlines > menulines)
				{
					height = menulines * fheight;
					fptr->setupmenu(*menustring, fheight, True);
					state |= CS_SCROLLBAR;
				}
				else
				{
					height = nlines * fheight;
					fptr->setupmenu(*menustring, fheight, False);
				}
				OXTRectangle trect;
				OXTU_set_rect(trect, 0, 0, rect.width, height + 4);
				trect = OXTU_reduce_rect(trect, OXTThemeGetLook() == LF_MOTIF ? DEFAULT_BORDER : 1);
				fptr->setrect(trect);
                OXTStack * t_menu = static_cast<OXTStack *>(OXTObjectGetHost()->CreateObject(OT_STACK));
                OXTMust(t_menu != nil);
                
				t_menu->setparent(this);
				t_menu->createmenu(fptr, rect.width, height + 4);
				OXTdispatcher->appendpanel(t_menu);
                menu = t_menu->GetHandle();
                t_menu -> addneed(this);
			}
			else
			{
				if (IsMacLFAM() &&
				         (menumode == WM_OPTION || menumode == WM_POPUP ||
				            (menumode == WM_PULLDOWN && flags & F_SHOW_BORDER)))
				{
#ifdef _MAC_DESKTOP
					return OXTCardGetHost()->FindSystemMenu(this, p_just_for_accel);
#else
					return True;
#endif
				}
				else
				{
					splittabs();
					uindex_t t_ntabs;
					t_ntabs = OXTArrayGetCount(*tabs);
					uint4 menuflags = MENU_ITEM_FLAGS;
					if (flags & F_DISABLED)
						menuflags |= F_DISABLED;
					for (uindex_t i = 0 ; i < t_ntabs ; i++)
					{
						OXTStringRef t_tab = gettab(i + 1);
						if (OXTStringGetCharAtIndex(t_tab, 0) == '!' ||
							(OXTStringGetCharAtIndex(t_tab, 0) == '(' &&
							 OXTStringGetCharAtIndex(t_tab, 1) == '!'))
						{
							menuflags &= ~F_STYLE;
							menuflags |= F_CHECK;
							break;
						}
					}

					ButtonMenuCallback t_callback(this, menuflags);
					OXTParseMenuString(*menustring, &t_callback, menumode);
				}
			}
			tabs . Reset(kOXTEmptyArray);
		}
	}
	return menu.IsValid();
}

void OXTButton::setmenuhandler(OXTButtonMenuHandler *p_handler)
{
	m_menu_handler = p_handler;
}

Exec_stat OXTButton::handlemenupick(OXTValueRef p_pick, OXTValueRef p_old_pick)
{
	if (m_menu_handler != nil)
	{
		if (m_menu_handler->OnMenuPick(this, p_pick, p_old_pick))
			return ES_NORMAL;
	}
	
	if (p_old_pick == nil)
		return message_with_valueref_args(OXTM_menu_pick, p_pick);
	else
		return message_with_valueref_args(OXTM_menu_pick, p_pick, p_old_pick);
}

bool OXTSystemPick(OXTStringRef p_options, bool p_use_checkmark, uint32_t p_initial_index, uint32_t& r_chosen_index, OXTRectangle p_button_rect);

void OXTButton::openmenu(Boolean grab)
{
	// OXT-Beyond: a popup menu opens where the mouse is, and the others at the button. With the mouse
	//   outside the windows no key opened these (inherited from LiveCode).
	OXTStack *t_stack = menumode == WM_POPUP ? OXTInputGetMouseStack() : getstack();
	if (!opened || t_stack == nil)
		return;
#ifdef _MOBILE
	if (menumode == WM_OPTION)
	{
		// result of picker action
		long t_result;
		// item selection
		uint32_t t_selected, t_chosen_option;

		// the selected item
		// get a pointer to this 
		OXTButton *pptr;
		pptr = this;
		
		// get the label and menu item strings
		OXTStringRef t_menustring;
		t_menustring = pptr->getmenustring();
		
		// process data using the pick wheel
		t_selected = menuhistory;
		t_result = OXTSystemPick(t_menustring, false, t_selected, t_chosen_option, rect);
		
		// populate the label with the value returned from the pick wheel if the user changed the selection
		if (t_result && t_chosen_option > 0)
		{
			setmenuhistoryprop(t_chosen_option);
			
			bool t_success = true;
			
			OXTAutoProperListRef t_options;
			
			if (t_success)
				t_success = OXTStringSplitByDelimiter(t_menustring, kOXTLineEndString, kOXTStringOptionCompareExact, &t_options);
			
			OXTStringRef t_label = static_cast<OXTStringRef>(OXTProperListFetchElementAtIndex(*t_options, t_chosen_option - 1));
			
			label . Reset(t_label);
			
			flags |= F_LABEL;
			handlemenupick(t_label, nil);
		}
		return;
	}
#endif
	if (flags & F_TRAVERSAL_ON && !(state & CS_KFOCUSED)
	        && t_stack->getmode() < WM_PULLDOWN)
	{
		OXTControlGetHost()->SetKeyFocus(t_stack, this);

		// (A handler of what that sends may have closed or deleted the button.
		// When the stack has been closed and opened again, the mouse is in none,
		// and a popup menu opens where that is)
		if (!opened || (!(menu.IsValid()) && !findmenu())
		        || (menumode == WM_POPUP && OXTInputGetMouseStack() == nil))
			return;
	}
	if (IsMacLFAM() &&
		OXTNameIsEmpty(*menuname) &&
		(menumode == WM_OPTION || menumode == WM_POPUP || (menumode == WM_PULLDOWN && flags & F_SHOW_BORDER)))
	{
#ifdef _MAC_DESKTOP
		OXTCardGetHost()->OpenSystemMenu(this);
#endif
	}
	else
	{
		state |= CS_SUBMENU | CS_ARMED;
		reseticon();
		// OXT-Beyond: with no other menu open, this is the menuButton. One that
		//   a key had closed, or a second click on its button, was it still, so
		//   a stack menu that two buttons show could be told the wrong one.
		if (OXTMenusGetMenuObject() == nil || menudepth == 0)
			OXTMenusSetMenuObject(this);
		mymenudepth = ++menudepth;
		OXTStack *sptr = menumode == WM_POPUP ? OXTInputGetMouseStack() : getstack();

		if (grab && (menumode != WM_CASCADE || !(flags & F_AUTO_ARM)))
		{
			OXTscreen->grabpointer(sptr->getw());
			if (OXTInterfaceWindowSettings() . raise_menus)
			{
				sptr->raise();
				OXTOpenStacksTop(sptr);
			}

			OXTdispatcher->addmenu(this);
		}
		OXTRectangle rel = OXTU_recttoroot(sptr, rect);
		if (OXTThemeGetLook() != LF_WIN95 && menumode == WM_OPTION)
		{
			if (OXTThemeGetLook() == LF_MOTIF)
			{
				if (rect.width > optionrect.width << 1)
					rel.width -= optionrect.width << 1;
			}
			else
			{
				if (rel.width > rel.height)
					rel.width -= rel.height;
				rel.x += 2;
			}
			rel.x += labelwidth;
			rel.width -= labelwidth;
			menu->menuset(menuhistory, rect.height >> 1);
		}

		// A stack that is the menu gets the messages of a stack that opens, and then those about the
		// mouse. A handler of these may close the menu, or delete the stack that the mouse is in.
		OXTStackHandle t_over = sptr->GetHandle();
		OXTCardGetHost()->OpenMenu(menu, rel, (Window_mode)menumode);
		if (!showsmenu())
			return;

		// MW-2014-03-11: [[ Bug 11893 ]] Make sure we don't do anything to a stack panel.
		if (menumode == WM_OPTION && OXTNameIsEmpty(*menuname))
		{
			OXTField *t_field = NULL;
			OXTObjptr *t_obj = menu->getcurcard()->getrefs();
			OXTObjptr *t_iter = t_obj;
			do
			{
				if (t_iter->getref()->gettype() == CT_FIELD)
				{
					t_field = (OXTField*)t_iter->getref();
					break;
				}
				t_iter = t_iter->next();
			} while (t_iter != t_obj);
			if (t_field != NULL)
			{
				uint32_t t_menuhistory = menuhistory;
				t_field->sethilitedlines(&t_menuhistory, 1);
				// MW-2011-08-18: [[ Layers ]] Invalidate the field object.
				t_field->layer_redrawall();
			}
		}
		int2 tx = mx;
		int2 ty = my;
		if (t_over.IsValid())
		{
			sptr->translatecoords(menu, tx, ty);
			menu->mfocus(tx, ty);
			if (!showsmenu())
				return;
		}
		menu->resetcursor(True);
		if (!(state & CS_MFOCUSED))
			menu->kfocusnext(True);
		if (!showsmenu())
			return;
		// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
		layer_redrawall();
		startx = OXTInputGetMouseX();
		starty = OXTInputGetMouseY();
	}
}

void OXTButton::freemenu(Boolean force)
{
#ifdef _MAC_DESKTOP
	OXTCardGetHost()->FreeSystemMenu(this);
#endif
	if (menu.IsValid() && !(state & CS_SUBMENU))
	{
		if (!OXTNameIsEmpty(*menuname))
		{
			menu->removeaccels(getstack());
			menu->removeneed(this);
			menu = nil;
		}
		else
		{
			if (!OXTStringIsEmpty(*menustring) || force)
            {
                closemenu(False, True);
                
                /* In this case the button owns the menu so after removing
                 * any references to it that might exist in the environment
                 * it must be explicitly deleted. */
				OXTdispatcher->removepanel(menu);
				OXTMenuKeysRemoveAll(this);
				menu->removeneed(this);
                
                /* Schedule deletion of the menu stack. */
                menu->scheduledelete();
                
				menu = nil;
			}
		}
	}
}

// 2019-11-08 [[ bugfix_195 ]] added second argument to handle original menu selection
void OXTButton::docascade(OXTStringRef p_pick, OXTStringRef p_orig)
{
	// (It may be deleted by what was sent when its menu closed)
	if (isdeleted())
		return;

	OXTAutoStringRef t_pick;
	OXTButton *pptr = this;
	if (OXTNameIsEmpty(*menuname) && OXTStringIsEmpty(*menustring))
	{
		//get tag info
		bool t_has_tags = getmenuhastags();

		bool t_is_done = true;
		pptr = this;
		while(pptr->menumode == WM_CASCADE && pptr->parent->getparent()->getparent()->gettype() == CT_BUTTON)
		{
			OXTStringRef t_label = nil;
			if (t_has_tags && !OXTNameIsEmpty(pptr->getname()))
				t_label = OXTNameGetString(pptr->getname());
			else
				t_label = pptr->getlabeltext();
			
            if (t_is_done && *t_pick == nil)
                t_is_done = OXTStringMutableCopy(p_pick, &t_pick);
            
            t_is_done = t_is_done && OXTStringPrependNativeChar(*t_pick, '|')
                            && OXTStringPrepend(*t_pick, t_label);

			pptr = (OXTButton *)pptr->parent->getparent()->getparent();
			pptr->state |= CS_IGNORE_MENU;
		}
		
		// Without memory for the names of all the menus down to the item, no script gets a pick: one
		// with some of them missing is of another item
		if (!t_is_done)
		{
			OXTNoMemoryTellScript();
			return;
		}
		
		// (The menu of this button itself: it was a stack, and has been
		// deleted since it was open)
		if (pptr == this)
			t_pick = p_pick;
	}
	else
	{
			t_pick = p_pick;
	}	
	
	if (pptr != this)
	{
		// IM-2015-10-06: [[ Bug 15502 ]] Call the handler of the *parent*
		//    menu button, rather than of this one.
		if (pptr->m_menu_handler == nil || !pptr->m_menu_handler->OnMenuPick(pptr, *t_pick, nil))
		{
			OXTParameter *param = new (nothrow) OXTParameter;
			param->setvalueref_argument(*t_pick);
			OXTscreen->addmessage(pptr, OXTM_menu_pick, OXTscreen->clocktime(), param);
		}
	}
	else
	{
		Exec_stat es = pptr->handlemenupick(*t_pick, p_orig); // affects combo, option, pulldown
		if (es == ES_NOT_HANDLED || es == ES_PASS)
			pptr->message_with_args(OXTM_mouse_up, menubutton);
	}
}

void OXTButton::setupmenu()
{
	flags = MENU_FLAGS;
}

bool OXTButton::menuisopen()
{
#ifdef _MAC_DESKTOP
	return m_system_menu != nil;
#else
	return menu.IsValid() && menu->getopened();
#endif
}

bool OXTButton::showsmenu(void) const
{
	return !isdeleted() && (state & CS_SUBMENU) != 0 && menu.IsValid();
}

bool OXTButton::selectedchunk(OXTStringRef& r_string)
{
    OXTExecContext ctxt(nil, nil, nil);
	uinteger_t t_number;
	GetNumber(ctxt, 0, t_number);
	
	OXTRange t_range;
	t_range = getmenurange();
	return OXTStringFormat(r_string, "char %d to %d of button %d", t_range.offset, t_range.offset + t_range.length, t_number);
}

bool OXTButton::selectedline(OXTStringRef& r_string)
{
    OXTExecContext ctxt(nil, nil, nil);
	uinteger_t t_number;
	GetNumber(ctxt, 0, t_number);
	
	return OXTStringFormat(r_string, "line %d of button %d", menuhistory, t_number);
}

bool OXTButton::selectedtext(OXTStringRef& r_string)
{
	if (entry != NULL)
	{
		r_string = OXTValueRetain(getlabeltext());
		return true;
	}
	else
	{
		OXTRange t_range;
		t_range = getmenurange();
		return OXTStringCopySubstring(*menustring, t_range, r_string);
	}
}

OXTStringRef OXTButton::getlabeltext()
{
	if (entry != nil)
		getentrytext();
    // SN-2014-08-05: [[ Bug 13100 ]] An empty label is not an issue,
    //  we need to rely on the F_LABEL flag
	if (flags & F_LABEL)
		return *label;
	else
		return OXTNameGetString(getname());
}

bool OXTButton::resetlabel()
{
	bool changed = false;
	if (menumode == WM_OPTION || menumode == WM_COMBO)
	{
		if (OXTStringIsEmpty(*menustring))
		{
			if (entry != NULL)
				entry->settext(0, kOXTEmptyString, False);

			if (!OXTStringIsEmpty(*label))
			{
				label . Reset(kOXTEmptyString);
				changed = true;
			}
            
            // SN-2014-08-05: [[ Bug 13100 ]] An empty label is not an issue,
            //  we need to rely on the F_LABEL flag
            flags &= ~F_LABEL;
		}
		else
		{
			OXTRange t_range;
			t_range = getmenurange();
			OXTAutoStringRef t_label;
			if (t_range.length == 0)
			{
				setmenuhistoryprop(1);
				t_label = kOXTEmptyString;
			}
			else if (!OXTStringCopySubstring(*menustring, t_range, &t_label))
			{
				// (The label stays as it is)
				OXTNoMemoryTellScript();
				return false;
			}
            
            // AL-2014-08-04: [[ Bug 13089 ]] Set entry text to new label
			if (entry != NULL)
				entry->settext(0, *t_label, False);
            
            // SN-2014-08-05: [[ Bug 13100 ]] An empty label is not an issue,
            //  we need to rely on the F_LABEL flag
            flags |= F_LABEL;

			if (!OXTStringIsEqualTo(*label, *t_label, kOXTStringOptionCompareExact))
			{
				label . Reset(*t_label);
				changed = true;
			}
		}
	}
	else
		if (menumode == WM_TOP_LEVEL)
		{
			splittabs();
		}
	return changed;
}

void OXTButton::reseticon()
{
	if (!opened || icons == NULL)
		return;
	
	Bool t_is_hovering;
	t_is_hovering = ishovering && OXTU_point_in_rect(rect, mx, my);
		
	uint2 i = CI_DEFAULT;
	if (flags & F_DISABLED)
		i = CI_DISABLED;
	else if (state & CS_ARMED)
	{
		if (OXTInputGetButtons())
			i = CI_HILITED;
		else if (t_is_hovering && icons -> iconids[CI_HOVER] != 0)
			i = CI_HOVER;
		else
			i = CI_ARMED;
	}
	else if (state & CS_HILITED)
		i = CI_HILITED;
	else if (t_is_hovering && icons -> iconids[CI_HOVER] != 0)
		i = CI_HOVER;
	else if (state & CS_VISITED)
		i = CI_VISITED;
	if (icons->iconids[i] == 0)
		i = CI_DEFAULT;
	if (icons->curicon == NULL || icons->curicon->getid() != icons->iconids[i])
	{
		if (icons->curicon != NULL)
		{
			icons->curicon->closeshown(false);
			icons->curicon = NULL;
		}
		// MW-2009-02-02: [[ Improved image search ]]
		// Search for the appropriate image object using the standard method - note here
		// the image is searched for relative to the Button itself.
		if (icons->iconids[i])
			icons->curicon = resolveimageid(icons -> iconids[i]);
		if (icons->curicon != NULL)
		{
			icons->curicon->open();
			icons->curicon->addneed(this);
		}
	}
}

void OXTButton::radio()
{
	if (family == 0)
		return;
	uint2 i;
	OXTCard *cptr = getcard();
	Chunk_term ptype = parent->gettype() == CT_GROUP ? CT_BACKGROUND : CT_CARD;
	for (cptr->count(CT_BUTTON, ptype, NULL, i, True) ; i ; i--)
	{
		OXTButton *bptr = (OXTButton *)cptr->getnumberedchild(i, CT_BUTTON, ptype);
		if (bptr == this)
			continue;
		if (bptr->parent == parent && bptr->family == family)
			bptr->resethilite(cptr->getid(), False);
	}
}

class OXTMenuPickBuilder: public IParseMenuCallback
{
public:
	OXTMenuPickBuilder(uint32_t index)
	{
		m_target_index = index;
		m_current_index = 0;
		m_done = false;
		m_is_whole = true;
	}
	
	bool Start(void)
	{
		return false;
	}
	
	bool ProcessItem(OXTMenuItem *p_menu_item)
	{
		if (m_done)
			return true;
		
		OXTStringRef t_tag = nil;
		
        // SN-2014-07-29: [[ Bug 12998 ]] has_tag member put back
        //  as it was in 6.x
		if (!OXTStringIsEmpty(p_menu_item->tag))
        {
            p_menu_item -> has_tag = true;
            t_tag = p_menu_item->tag;
        }
		else
        {
            p_menu_item -> has_tag = false;
            t_tag = p_menu_item->label;
        }
		
		// The names of the menus that the item is in stay. What is at its place and below goes.
		// (An item can be more than one menu deeper than the one before. There are no names
		// between the two then.)
		uindex_t t_depth = p_menu_item -> depth;
		for(uindex_t i = t_depth; i < m_tags . Count(); i++)
		{
			OXTValueRelease(m_tags[i]);
			m_tags[i] = nil;
		}
		
		m_is_whole = m_is_whole && m_tags . Resize(t_depth + 1);
		if (m_is_whole)
			m_tags[t_depth] = OXTValueRetain(t_tag);
		
		m_current_index += 1;
		
		if (m_current_index == m_target_index)
		{
			m_done = true;
			return true;
		}
		
		return false;
	}
	
	bool End(bool)
	{
		return false;
	}
	
	// The names of the menus and of the item, with "|" between them. False if there is no memory for it
	bool GetPickString(OXTStringRef &r_string)
	{
		if (!m_is_whole || m_tags . Count() == 0)
			return false;

		OXTAutoStringRef t_string;
		OXTMust(OXTStringCreateMutable(0, &t_string));
		for(uindex_t i = 0; i < m_tags . Count(); i++)
		{
			if (i != 0 && !OXTStringAppendNativeChar(*t_string, '|'))
				return false;
			// (A menu without a name has this one in a pick since LiveCode 7)
			if (!OXTStringAppend(*t_string, m_tags[i] != nil ? m_tags[i] : OXTSTR("(null)")))
				return false;
		}
		if (!t_string . MakeImmutable())
			return false;
		r_string = t_string . Take();
		return true;
	}
	
	uint32_t GetPickIndex(void)
	{
		return m_current_index;
	}
	
private:
	bool m_done;
	uint32_t m_current_index;
	uint32_t m_target_index;
	OXTAutoStringRefArray m_tags;
	// Whether there was memory for all of them
	bool m_is_whole;
};

void OXTButton::setmenuhistoryprop(int2 newline)
{
	if (menuhistory == newline)
		return;
	
	menuhistory = newline;
	
	signallisteners(P_MENU_HISTORY);
}

void OXTButton::setmenuhistory(int2 newline)
{
	// I.M. [[bz 9603]] if there is no menu, then return
	if (OXTStringIsEmpty(*menustring))
		return;
	if (menumode == WM_CASCADE || menumode == WM_POPUP || menumode == WM_PULLDOWN)
	{
		OXTMenuPickBuilder t_builder(newline);
		OXTParseMenuString(*menustring, &t_builder, menumode);
		
		// (Without memory for the names of the menus, what was chosen before stays)
		OXTAutoStringRef t_which;
		if (!t_builder.GetPickString(&t_which))
		{
			OXTNoMemoryTellScript();
			return;
		}
		
		setmenuhistoryprop(t_builder . GetPickIndex());
		handlemenupick(*t_which, nil);
		
		resetlabel();
	}
	else
	{
		if (!(getstyleint(flags) == F_MENU && menumode == WM_TOP_LEVEL) || !opened)
		{
			if (!splittabs())
				return;
		}
		uindex_t t_ntabs;
		t_ntabs = OXTArrayGetCount(*tabs);
		uint2 oldline = menuhistory;
		OXTAutoStringRef t_old_label;
		t_old_label = *label;
		setmenuhistoryprop(OXTU_max(OXTU_min(newline, (int2)t_ntabs), 1));
		
        // SN-2014-09-03: [[ Bug 13328 ]] menupick should no be sent if there is a
        // menuname: the oldline belongs to the panel stack, and certainly doesn't match
        // the menustring of this button. At least, it would set a bad label, at worst,
        // it gives garbage (and crashes in 7.0)
        if (OXTNameIsEmpty(*menuname) && menuhistory != oldline && !(state & CS_MFOCUSED) && t_ntabs > 0)
		{
			// (There is no old line if none was chosen before, or if the text has fewer now)
			handlemenupick(gettab(menuhistory), gettab(oldline));
		}

		resetlabel();
		if (!(getstyleint(flags) == F_MENU && menumode == WM_TOP_LEVEL) || !opened)
		{
			tabs . Reset(kOXTEmptyArray);
		}
		// OXT-Beyond: the label can be another one than that of the line which was
		//   chosen before, when a script had set it. The button went on showing it.
		if (menuhistory != oldline || !OXTStringIsEqualTo(*label, *t_old_label, kOXTStringOptionCompareExact))
		{
			// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
			layer_redrawall();
		}
	}
}

bool OXTButton::splittabs(void)
{
	OXTAutoArrayRef t_tabs;
	if (!OXTStringSplit(*menustring, kOXTLineEndString, nil, kOXTStringOptionCompareExact, &t_tabs))
	{
		tabs . Reset(kOXTEmptyArray);
		OXTNoMemoryTellScript();
		return false;
	}
	tabs . Reset(*t_tabs);
	return true;
}

OXTStringRef OXTButton::gettab(uindex_t p_number) const
{
	OXTValueRef t_tab = nil;
	if (!OXTArrayFetchValueAtIndex(*tabs, p_number, t_tab))
		return nil;
	return (OXTStringRef)t_tab;
}

uint2 OXTButton::getmousetab(int2 &curx)
{
	uint2 i = 0;
#ifdef _MAC_DESKTOP
	if (IsMacLFAM())
	{
		int4 totalwidth = 0;
		for (i = 0 ; i < OXTArrayGetCount(*tabs) ; i++)
		{
			OXTStringRef t_tab = gettab(i + 1);
			
			OXTRange t_range;
			t_range = OXTRangeMake(0, OXTStringGetLength(t_tab));
			if (OXTStringGetCharAtIndex(t_tab, t_range.offset) == '(')
			{
				t_range.offset++;
				t_range.length--;
			}
            // MM-2014-04-16: [[ Bug 11964 ]] Pass through the transform of the stack to make sure the measurment is correct for scaled text.
            totalwidth += OXTFontMeasureTextSubstring(m_font, t_tab, t_range, getstack() -> getdevicetransform()) + 23;
		}
		if (totalwidth < rect.width)
			curx += (rect.width - totalwidth) >> 1;
		if (mx < curx)
			return MAXUINT2;
	}
#endif
	OXTRectangle tsrect;
	OXTU_set_rect(tsrect, mx, my, 1, 1);
	if (!maskrect(tsrect))
		return MAXUINT2;
	int2 tx = curx;
	uint2 theight = OXTRealToInteger<uint2>(OXTFontGetAscent(m_font) + 10);
	int2 taboverlap,tabrightmargin,tableftmargin;
	taboverlap = tabrightmargin = tableftmargin = 0;
	//catch the values here
	if (OXTThemeGetCurrent())
	{
		taboverlap = OXTThemeGetCurrent()->getmetric(WTHEME_METRIC_TABOVERLAP);
		tabrightmargin = OXTThemeGetCurrent()->getmetric(WTHEME_METRIC_TABRIGHTMARGIN);
		tableftmargin = OXTThemeGetCurrent()->getmetric(WTHEME_METRIC_TABLEFTMARGIN);
	}
	uindex_t t_ntabs;
	t_ntabs = OXTArrayGetCount(*tabs);
	for (i = 0 ; i < t_ntabs ; i++)
	{
		OXTStringRef t_tab = gettab(i + 1);
        
        // AL-2014-09-24: [[ Bug 13528 ]] Measure disabled tab text correctly
        OXTRange t_range;
        t_range = OXTRangeMake(0, OXTStringGetLength(t_tab));
        if (OXTStringGetCharAtIndex(t_tab, t_range.offset) == '(')
        {
            t_range.offset++;
            t_range.length--;
        }
        
        // MM-2014-04-16: [[ Bug 11964 ]] Pass through the transform of the stack to make sure the measurment is correct for scaled text.
		if (OXTThemeGetCurrent())
            tx += OXTFontMeasureTextSubstring(m_font, t_tab, t_range, getstack() -> getdevicetransform()) + tabrightmargin + tableftmargin - taboverlap;
		else
		{
			if (IsMacLF())
                tx += OXTFontMeasureTextSubstring(m_font, t_tab, t_range, getstack() -> getdevicetransform()) + theight * 2 / 3 + 7;
			else
                tx += OXTFontMeasureTextSubstring(m_font, t_tab, t_range, getstack() -> getdevicetransform()) + 12;

		}
		if (mx < tx)
			break;
	}
	return i;
}

// MW-2007-07-05: [[ Bug 2328 ]] - Formatted width of tab buttons incorrect.
int4 OXTButton::formattedtabwidth(void)
{
	uint2 theight = OXTRealToInteger<uint2>(OXTFontGetAscent(m_font) + 10);

	int2 taboverlap,tabrightmargin,tableftmargin;
	taboverlap = tabrightmargin = tableftmargin = 0;
	if (OXTThemeGetCurrent())
	{
		taboverlap = OXTThemeGetCurrent()->getmetric(WTHEME_METRIC_TABOVERLAP);
		tabrightmargin = OXTThemeGetCurrent()->getmetric(WTHEME_METRIC_TABRIGHTMARGIN);
		tableftmargin = OXTThemeGetCurrent()->getmetric(WTHEME_METRIC_TABLEFTMARGIN);
	}

    int4 tx;
	tx = 0;
	uindex_t t_ntabs;
	t_ntabs = OXTArrayGetCount(*tabs);
	for (uint4 i = 0 ; i < t_ntabs ; i++)
    {
		OXTStringRef t_tab = gettab(i + 1);
        // MM-2014-04-16: [[ Bug 11964 ]] Pass through the transform of the stack to make sure the measurment is correct for scaled text.
		if (OXTThemeGetCurrent())
            tx += OXTFontMeasureText(m_font, t_tab, getstack() -> getdevicetransform()) + tabrightmargin + tableftmargin - taboverlap;
		else
		{
			if (IsMacLF())
                tx += OXTFontMeasureText(m_font, t_tab, getstack() -> getdevicetransform()) + theight * 2 / 3 + 7;
			else
                tx += OXTFontMeasureText(m_font, t_tab, getstack() -> getdevicetransform()) + 12;
		}
	}
	if (t_ntabs > 0)
		tx += taboverlap + tabrightmargin;
	return tx;
}

#include "icondata.cpp"

static void openicon(OXTImage *&icon, uint1 *data, uint4 size)
{
	// MW-2012-02-17: [[ FontRefs ]] Make sure we set a parent on the icon, and also
	//   make it invisible. If we don't do this we get issues with parent references
	//   and fontrefs.
	icon = new (nothrow) OXTImage;
	icon->setparent(OXTdispatcher);
	icon->setflag(False, F_VISIBLE);
	icon->setflag(True, F_I_ALWAYS_BUFFER);
	icon->set_gif(data, size);
	icon->open();
}

void OXTButton::allocicons()
{
	openicon(macrb, macrbdata, sizeof(macrbdata));
	openicon(macrbtrack, macrbtrackdata, sizeof(macrbtrackdata));
	openicon(macrbhilite, macrbhilitedata, sizeof(macrbhilitedata));
	openicon(macrbhilitetrack, macrbhilitetrackdata,
	         sizeof(macrbhilitetrackdata));
}

OXTStack * OXTButton::getmenu()
{
    return menu;
}

////////////////////////////////////////////////////////////////////////////////

OXTPlatformControlType OXTButton::getcontroltype()
{
    OXTPlatformControlType t_type;
    t_type = OXTObject::getcontroltype();
    
    if (t_type != kOXTPlatformControlTypeGeneric)
        return t_type;
    else
        t_type = kOXTPlatformControlTypeButton;
    
    if (getstyleint(flags) == F_CHECK)
        t_type = kOXTPlatformControlTypeCheckbox;
    else if (getstyleint(flags) == F_RADIO)
        t_type = kOXTPlatformControlTypeRadioButton;
    else if (getstyleint(flags) == F_MENU || menucontrol != MENUCONTROL_NONE)
    {
        t_type = kOXTPlatformControlTypeMenu;
        switch (menumode)
        {
            case WM_POPUP:
                t_type = kOXTPlatformControlTypePopupMenu;
                break;
                
            case WM_OPTION:
                t_type = kOXTPlatformControlTypeOptionMenu;
                break;
                
            case WM_COMBO:
                t_type = kOXTPlatformControlTypeComboBox;
                break;
                
            case WM_PULLDOWN:
                t_type = kOXTPlatformControlTypePulldownMenu;
                break;
                
            case WM_TOP_LEVEL:
                t_type = kOXTPlatformControlTypeTabPane;
                break;
                
            default:
                break;
        }
    }
    else if (menucontrol != MENUCONTROL_NONE)
    {
        t_type = kOXTPlatformControlTypeMenuItem;
    }
    
    return t_type;
}

OXTPlatformControlPart OXTButton::getcontrolsubpart()
{
    return kOXTPlatformControlPartNone;
}

OXTPlatformControlState OXTButton::getcontrolstate()
{
    int t_state;
    t_state = OXTControl::getcontrolstate();
    
    if (flags & F_DEFAULT)
        t_state |= kOXTPlatformControlStateDefault;
    
    if (t_state & kOXTPlatformControlStateMouseFocus
        && OXTInputGetButtons() & 1)
        t_state |= kOXTPlatformControlStatePressed;
    
    return OXTPlatformControlState(t_state);
}

bool OXTButton::hasmenu(OXTStack *p_stack)
{
	return menu.IsBoundTo(p_stack) || OXTObject::hasmenu(p_stack);
}

// A button is unadorned if it is not a combo-box, is showing an icon, has no border,
// no name, no shadow, no hilite border, no arm border and no focus border.
bool OXTButton::layer_computeunadorned(void)
{
	return getmenumode() != WM_COMBO && getflag(F_SHOW_ICON) &&
		!getflag(F_SHOW_BORDER | F_SHOW_NAME | F_SHADOW | F_HILITE_BORDER | F_ARM_BORDER) &&
		(extraflags & EF_NO_FOCUS_BORDER) != 0;
}
