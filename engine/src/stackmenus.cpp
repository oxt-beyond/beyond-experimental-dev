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

#include "button.h"
#include "card.h"
#include "exec.h"
#include "field.h"
#include "globals.h"
#include "inputstate.h"
#include "oxttheme.h"
#include "stack.h"
#include "templateobjects.h"
#include "util.h"

////////////////////////////////////////////////////////////////////////////////

// A stack that is the menu of a button: one that the engine makes from the lines of the button, or
// one of its own that a script names (the menuName). The keys that choose from it.

void OXTStack::createmenu(OXTControl *nc, uint2 width, uint2 height)
{
	// MW-2014-03-12: [[ Bug 11914 ]] Mark the stack as an engine menu.
	m_is_menu = true;

	allowmessages(False);
	flags &= ~F_RESIZABLE;
	rect.width = minwidth = maxwidth = width;
	rect.height = minheight = maxheight = height;
	controls = nc;
	curcard = cards = OXTTemplatesGetCard()->clone(False, False);
	curcard->allowmessages(False);
	curcard->setsprop(P_SHOW_BORDER, OXTSTR(OXTtruestring));
	setsprop(P_COLORS, kOXTEmptyString);
	if (nc->gettype() == CT_FIELD && IsMacLFAM())
	{
		curcard->setsprop(P_BORDER_WIDTH, OXTSTR("0"));
		uint2 i;
		OXTObject *tparent = getparent();
		if  (!tparent->getcindex(DI_BACK, i) && !tparent->getpindex(DI_BACK,i))
		{
			// tperry 7-12-2025 -- Use dark background for menu windows in dark mode
			// This fixes ComboBox popup menu white background in dark mode
#ifdef _MAC_DESKTOP
			extern bool OXTPlatformGetSystemAppearanceIsDark(void);
			if (OXTPlatformGetSystemAppearanceIsDark())
				setsprop(P_BACK_COLOR,  OXTSTR("61,61,61"));  // Dark gray for dark mode
			else
#endif
				setsprop(P_BACK_COLOR,  OXTSTR("255,255,255"));  // White for light mode
		}
	}
	else
		if ((nc->gettype() == CT_FIELD && OXTThemeGetLook() != LF_MOTIF)
		        || IsMacLF() || (OXTThemeGetCurrent() && OXTThemeGetCurrent()->getthemeid() == LF_NATIVEWIN))
		{
			curcard->setsprop(P_BORDER_WIDTH, OXTSTR("1"));
			if (IsMacLF() || nc->gettype() == CT_FIELD || (OXTThemeGetCurrent() && OXTThemeGetCurrent()->getthemeid() == LF_NATIVEWIN))
				curcard->setsprop(P_3D, OXTSTR(OXTfalsestring));
		}
	
	if ( nc->gettype() != CT_FIELD && (OXTThemeGetCurrent() && OXTThemeGetCurrent()->getthemeid() == LF_NATIVEWIN))
	{
		uint2 i;
		OXTObject *tparent = getparent();

		if  (!tparent->getcindex(DI_BACK, i) && !tparent->getpindex(DI_BACK,i))
        {
            OXTAutoStringRef colorbuf;
            OXTThemeGetCurrent()->getmenucolor(WCOLOR_BACK, &colorbuf);
			setsprop(P_BACK_COLOR, *colorbuf);
        }
		if  (!tparent->getcindex(DI_BORDER, i) && !tparent->getpindex(DI_BORDER,i))
        {
            OXTAutoStringRef colorbuf;
            OXTThemeGetCurrent()->getmenucolor(WCOLOR_BORDER, &colorbuf);
			setsprop(P_BORDER_COLOR, *colorbuf);
        }
		if  (!tparent->getcindex(DI_FORE, i) && !tparent->getpindex(DI_FORE,i))
        {
            OXTAutoStringRef colorbuf;
            OXTThemeGetCurrent()->getmenucolor(WCOLOR_TEXT, &colorbuf);
			setsprop(P_FORE_COLOR, *colorbuf);
        }
		if  (!tparent->getcindex( DI_HILITE, i) && !tparent->getpindex( DI_HILITE,i))
        {
            OXTAutoStringRef colorbuf;
            OXTThemeGetCurrent()->getmenucolor(WCOLOR_HILIGHT, &colorbuf);
			setsprop(P_HILITE_COLOR, *colorbuf);
        }
	}

	cards->setparent(this);
	updatecardsize();
	
	OXTControl *cptr = nc;
	do
	{
		cptr->setid(newid());
		cptr->allowmessages(False);
		cards->newcontrol(cptr, False);
		cptr = (OXTControl *)cptr->next();
	}
	while (cptr != nc);
}

void OXTStack::menuset(uint2 button, uint2 defy)
{
	OXTButton *bptr = (OXTButton *)curcard->getnumberedchild(button, CT_BUTTON, CT_UNDEFINED);
	if (bptr == NULL)
	{
		lasty = defy;
		return;
	}
	OXTRectangle trect = bptr->getrect();
	lasty = trect.y + (trect.height >> 1);
}

void OXTStack::menumup(uint2 which, OXTStringRef &r_string, uint2 &selline)
{
	// The original behaviour of this function interprets an empty string and
	// the null string as different things: the empty string means that the
	// function succeeded but there is no text while the null string indicates
	// that no menu handled the key event.
	r_string = nil;
	// IM-2014-08-06: [[ Bug 13059 ]] menumup() can be called on pop-up menu stacks
	// configured through menuname so remove check for m_is_menu
	{
        OXTControl *focused = curcard->getmfocused();
        if (focused == NULL)
            focused = curcard->getkfocused();
        OXTButton *bptr = (OXTButton *)focused;
        if (focused != NULL && (focused->gettype() == CT_FIELD
                                || (focused->gettype() == CT_BUTTON
                                    && bptr->getmenumode() != WM_CASCADE)))
        {
            bool t_has_tags = focused->gettype() == CT_BUTTON && bptr->getmenuhastags();
            
            OXTExecContext ctxt(this, nil, nil);
            OXTAutoStringRef t_label;
            OXTStringRef t_name = nil;
            if (focused -> gettype() == CT_FIELD)
			/* UNCHECKED */ static_cast<OXTField *>(focused) -> selectedtext(&t_label);
            else
                focused->getstringprop(ctxt, 0, P_LABEL, true, &t_label);
            t_name = OXTNameGetString(focused->getname());
            if (!OXTStringIsEmpty(t_name) && t_has_tags)
                r_string = OXTValueRetain(t_name);
            else
                r_string = OXTValueRetain(*t_label);
            
            /*		{
             // If the name exists, use it in preference to the label
             if (t_has_tags && !OXTStringIsEqualTo(*t_label, t_name, kOXTStringOptionCompareExact))
             r_string = OXTValueRetain(t_name);
             else
             r_string = OXTValueRetain(*t_label);
             }*/
            
            if (focused->gettype() == CT_FIELD)
            {
                OXTField *f = (OXTField *)focused;
                selline = f->hilitedline();
			}
			else
				curcard->count(CT_LAYER, CT_UNDEFINED, focused, selline, True);
		}
	}
	curcard->mup(which, false);
}

void OXTStack::menukdown(OXTStringRef p_string, KeySym key, OXTStringRef &r_string, uint2 &selline)
{
	r_string = nil;
	// MW-2014-03-12: [[ Bug 11914 ]] Only do internal menu actions if this is an
	//   engine menu.
	if (m_is_menu)
	{
        OXTControl *kfocused = curcard->getkfocused();
        if (kfocused != NULL)
        {
            // OK-2010-03-08: [[Bug 8650]] - Check its actually a button before casting,
            // with combo boxes on OS X this will be a field.
            if (kfocused->gettype() == CT_FIELD)
            {
                // OXT-Beyond: the lines of an option menu or a combo box are a list, which has the line that
                //   is picked. The label of the list was taken, which is empty, and its layer as the number
                //   of the line: the Return key picked nothing (inherited from LiveCode).
                OXTField *t_list = static_cast<OXTField *>(kfocused);
                if (t_list->selectedtext(r_string))
                    selline = t_list->hilitedline();
            }
            else if (kfocused ->gettype() == CT_BUTTON && ((OXTButton*)kfocused)->getmenuhastags())
            {
                r_string = OXTValueRetain(OXTNameGetString(kfocused->getname()));
            }
            else
            {
                OXTAutoStringRef t_string;
                OXTExecContext ctxt(this, nil, nil);
                kfocused->getstringprop(ctxt, 0, P_LABEL, True, &t_string);
                r_string = OXTValueRetain(*t_string);
                
			}
			if (kfocused->gettype() != CT_FIELD)
				curcard->count(CT_LAYER, CT_UNDEFINED, kfocused, selline, True);
        }
        
        curcard->kdown(p_string, key);
        curcard->kunfocus();
    }
	else
		curcard -> kdown(p_string, key);
}

void OXTStack::findaccel(uint2 key, OXTStringRef &r_pick, bool &r_disabled)
{
	if (controls != NULL)
	{
		OXTButton *bptr = (OXTButton *)controls;
		bool t_menuhastags = bptr->getmenuhastags();
		do
		{
			if (bptr->getaccelkey() == key && bptr->getaccelmods() == OXTInputGetModifiers())
			{
				if (t_menuhastags)
					r_pick = OXTValueRetain(OXTNameGetString(bptr->getname()));
				else 
					r_pick = OXTValueRetain(bptr->getlabeltext());
				r_disabled = bptr->isdisabled() == True;
				return;
			}
			if (bptr->getmenumode() == WM_CASCADE && bptr->getmenu() != NULL)
			{
				OXTStringRef t_accel = nil;
				bptr->getmenu()->findaccel(key, t_accel, r_disabled);
				if (!OXTStringIsEmpty(t_accel))
				{
					OXTAutoStringRef t_label;
					/* UNCHECKED */ OXTStringCreateMutable(0, &t_label);
					if (t_menuhastags)
						/* UNCHECKED */ OXTStringAppend(*t_label, OXTNameGetString(bptr->getname()));
					else
						/* UNCHECKED */ OXTStringAppend(*t_label, bptr->getlabeltext());
					
					/* UNCHECKED */ OXTStringAppendFormat(*t_label, "|%@", t_accel);

                    // SN-2014-09-11: [[ Bug 13405 ]] The string we just built should be returned.
                    // Changed to a stringCopy, to avoid returning a mutable string.
					OXTStringCopy(*t_label, r_pick);
					return;
				}
			}
			bptr = (OXTButton *)bptr->next();

		}
		while (bptr != controls);
	}
	r_pick = OXTValueRetain(kOXTEmptyString);
}

////////////////////////////////////////////////////////////////////////////////

// The keys of the menus in a stack, and the buttons that show it as their menu

void OXTStack::addmnemonic(OXTButton *button, KeySym p_key)
{
	OXTU_realloc((char **)&mnemonics, nmnemonics,
	            nmnemonics + 1, sizeof(Mnemonic));
	mnemonics[nmnemonics].button = button;
	
	// Ensure that letter mnemonics are added case-insensitively
	// (the shift state is handled by the button)
	KeySym t_key;
	t_key = OXTKeySymToLower(p_key);
	mnemonics[nmnemonics].key = t_key;
	nmnemonics++;
}

void OXTStack::deletemnemonic(OXTButton *button)
{
	uint2 i;
	for (i = 0 ; i < nmnemonics ; i++)
		if (mnemonics[i].button == button)
		{
			while (++i < nmnemonics)
				mnemonics[i - 1] = mnemonics[i];
			nmnemonics--;
			break;
		}
}

OXTButton *OXTStack::findmnemonic(KeySym p_key)
{
	uint2 i;
	KeySym t_key;
	t_key = OXTKeySymToLower(p_key);
	for (i = 0 ; i < nmnemonics ; i++)
		if (mnemonics[i].key == t_key)
			return mnemonics[i].button;
	return NULL;
}

void OXTStack::installaccels(OXTStack *stack)
{
	curcard->installaccels(stack);

}

void OXTStack::removeaccels(OXTStack *stack)
{
	curcard->removeaccels(stack);
}

void OXTStack::addneed(OXTButton *bptr)
{
	OXTU_realloc((char **)&needs, nneeds, nneeds + 1, sizeof(OXTButton *));
	needs[nneeds++] = bptr;
}

void OXTStack::removeneed(OXTButton *bptr)
{
	uint2 i;
	for (i = 0 ; i < nneeds ; i++)
		if (needs[i] == bptr)
		{
			while (++i < nneeds)
				needs[i - 1] = needs[i];
			nneeds--;
			break;
		}
}

////////////////////////////////////////////////////////////////////////////////
