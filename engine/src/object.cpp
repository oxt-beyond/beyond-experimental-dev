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
#include "mcio.h"


#include "dispatch.h"
#include "stack.h"
#include "card.h"
#include "group.h"
#include "objptr.h"
#include "button.h"
#include "image.h"
#include "cdata.h"
#include "stacklst.h"
#include "sellst.h"
#include "undolst.h"
#include "hndlrlst.h"
#include "handler.h"
#include "scriptpt.h"
#include "mcerror.h"
#include "param.h"
#include "font.h"
#include "util.h"
#include "debug.h"
#include "aclip.h"
#include "vclip.h"
#include "field.h"
#include "chunk.h"
#include "objectstream.h"
#include "parentscript.h"
#include "bitmapeffect.h"
#include "osspec.h"
#include "player.h"
#include "scrolbar.h"
#include "styledtext.h"
#include "flst.h"
#include "widget.h"
#include "eps.h"
#include "graphic.h"

#include "globals.h"
#include "inputstate.h"
#include "menustate.h"
#include "toolstate.h"
#include "dragdrop.h"
#include "messagepath.h"
#include "callstack.h"
#include "cardlst.h"
#include "interface-settings.h"
#include "mctheme.h"

#include "license.h"
#include "context.h"
#include "mode.h"
#include "stacksecurity.h"
#include "stackfileformat.h"

#include "paragraf.h"
#include "MCBlock.h"

#include "exec.h"
#include "uncaughterror.h"
#include "graphicscontext.h"

#include "resolution.h"

// PM-2014-11-11: [[ Bug 13970 ]] Added for the players' syncbuffering call
#ifdef FEATURE_PLATFORM_PLAYER
#include "platform.h"
#endif

#include <math.h>

////////////////////////////////////////////////////////////////////////////////

uint1 MCObject::dashlist[2] = {4, 4};
uint1 MCObject::dotlist[2] = {1, 1};
int1 MCObject::dashoffset;
MCRectangle MCObject::selrect;
int2 MCObject::startx;
int2 MCObject::starty;
uint1 MCObject::menudepth;
MCStack *MCObject::attachedmenu;
uint2 MCObject::s_last_font_index = 0;

bool MCObject::s_loaded_parent_script_reference = false;

// OXT-Beyond: an object's handler list that a script replaced while it ran
//   (MCObject::retirehandlers)
struct MCRetiredHandlers
{
	MCObject *object;
	MCHandlerlist *handlers;
	MCRetiredHandlers *next;
};

MCRetiredHandlers *MCObject::s_retired_handlers = nullptr;

MCColor MCObject::maccolors[MAC_NCOLORS] = {
            { 0x7070, 0x7070, 0x7070 },
            { 0xCCCC, 0xCCCC, 0xFFFF },
            { 0x9999, 0x9999, 0xFFFF },
            { 0x6666, 0x6666, 0xCCCC },
            { 0x3333, 0x3333, 0x9999 },
            { 0x0000, 0x0000, 0x5555 },
            { 0xE8E8, 0xE8E8, 0xE8E8 }
        };

MCObject::MCObject()
    : _name(kMCEmptyName)
{
	parent = nil;
	obj_id = 0;
	flags = F_VISIBLE | F_SHOW_BORDER | F_3D | F_OPAQUE;
	fontheight = 0;
	dflags = 0;
	ncolors = 0;

	colors = NULL;
	colornames = nil;
	npatterns = 0;
	patterns = NULL;
	opened = 0;
	_script = MCValueRetain(kMCEmptyString);
	hlist = NULL;
	scriptdepth = 0;
	state = CS_CLEAR;
	borderwidth = DEFAULT_BORDER;
	shadowoffset = DEFAULT_SHADOW;
	props = NULL;
	tooltip = MCValueRetain(kMCEmptyString);
	altid = 0;
	ink = GXcopy;
	extraflags = 0;
	hashandlers = 0;

	blendlevel = 100;

	// MW-2004-11-26: Initialise rect (VG)
	rect . x = rect . y = rect . width = rect . height = 0;

	// MW-2008-10-25: Initialize the parent script link to NULL
	parent_script = NULL;

	// Generate a weak proxy object
	m_weak_proxy = new MCObjectProxyBase(this);

	// MW-2012-02-14: [[ Fonts ]] Initialize the font to nil.
	m_font = nil;

	// MW-2012-02-16: [[ LogFonts ]] Initialize the font flags to 0.
	m_font_flags = 0;

	// MW-2012-02-16: [[ LogFonts ]] Initialize the font's attrs to nil.
	m_font_attrs = nil;

	// MM-2012-09-05: [[ Property Listener ]]
	m_listening = false;
	m_properties_changed = kMCPropertyChangedMessageTypeNone;
	
	// MW-2012-10-10: [[ IdCache ]]
	m_in_id_cache = false;
    
	// IM-2013-04-16: Initialize to false;
	m_script_encrypted = false;
    
    // Object's do not begin in the parentScript table.
    m_is_parent_script = false;
    
    // Objects inherit the theme by default
    m_theme = kMCInterfaceThemeEmpty;
    m_theme_type = kMCPlatformControlTypeGeneric;
    
	// IM-2016-01-21: Initialize native layer to nil
	m_native_layer = nil;

    // Attach ourselves to an object pool.
    MCDeletedObjectsOnObjectCreated(this);
}

MCObject::MCObject(const MCObject &oref)
    : MCDLlist(oref),
      _name(oref._name)
{
	if (!oref.parent)
		parent = MCdefaultstackptr;
	else
		parent = oref.parent;
	
	obj_id = 0;
	rect = oref.rect;
	flags = oref.flags;
	fontheight = oref.fontheight;
	dflags = oref.dflags;
	ncolors = oref.ncolors;
	if (ncolors > 0)
	{
		colors = new (nothrow) MCColor[ncolors];
		colornames = new (nothrow) MCStringRef[ncolors];
		uint2 i;
		for (i = 0 ; i < ncolors ; i++)
		{
			colors[i] = oref.colors[i];
			if (oref . colornames[i] != nil)
				colornames[i] = MCValueRetain(oref.colornames[i]);
			else
				colornames[i] = nil;
		}
	}
	else
	{
		colors = NULL;
		colornames = nil;
	}
	npatterns = oref.npatterns;
	if (npatterns > 0)
	{
		/* UNCHECKED */ MCMemoryNewArray(npatterns, patterns);
		uint2 i;
		for (i = 0 ; i < npatterns ; i++)
			patterns[i].id = oref.patterns[i].id;
	}
	else
	{
		patterns = NULL;
	}
	opened = 0;
	_script = MCValueRetain(oref._script);
	m_script_encrypted = oref.m_script_encrypted;
	hlist = NULL;
	scriptdepth = 0;
	state = oref.state & ~CS_SELECTED;
	borderwidth = oref.borderwidth;
	shadowoffset = oref.shadowoffset;
	/* UNCHECKED */ oref . clonepropsets(props);
	tooltip = MCValueRetain(oref.tooltip);
	altid = oref.altid;
	ink = oref.ink;
	extraflags = oref.extraflags;
	hashandlers = 0;

	blendlevel = oref . blendlevel;

	// MW-2008-10-25: Initialize the parent script link to a clone of the source
	//   object (if any).
	if (oref . parent_script != NULL)
		parent_script = oref . parent_script -> Clone(this);
	else
		parent_script = NULL;

	// Generate a weak proxy object
	m_weak_proxy = new MCObjectProxyBase(this);

	// MW-2012-02-14: [[ FontRefs ]] As objects start off closed, the font is not
	//   copied and starts nil.
	m_font = nil;

	// MW-2012-02-16: [[ LogFonts ]] Copy the other object's font flags.
	m_font_flags = oref . m_font_flags;

	// MW-2012-02-16: [[ LogFonts ]] Copy the other object's font attrs.
	copyfontattrs(oref);
	
	// MM-2012-09-05: [[ Property Listener ]]
	m_listening = false;
	m_properties_changed = kMCPropertyChangedMessageTypeNone;
	
	// MW-2012-10-10: [[ IdCache ]]
	m_in_id_cache = false;
    
    // Cloned objects have a different identifier so are not in the parentScript
    // table at the start.
    m_is_parent_script = false;
    
    // Duplicate the theming state
    m_theme = oref.m_theme;
    m_theme_type = oref.m_theme_type;
    
	// IM-2016-01-21: Initialize native layer to nil
	m_native_layer = nil;
	
    // Attach ourselves to an object pool.
    MCDeletedObjectsOnObjectCreated(this);
}

MCObject::~MCObject()
{
    MCAssert(!m_in_id_cache);
    
    while (opened)
		close();

	// MW-2012-02-16: [[ LogFonts ]] Delete the font attrs (if any).
	clearfontattrs();

	// MW-2008-10-25: Release the parent script use
	if (parent_script != NULL)
		parent_script -> Release();

	if (!MCerrorptr.IsValid() || MCerrorptr == this)
		MCerrorptr = nil;
	if (state & CS_SELECTED)
		MCselected->remove(this);
	IO_freeobject(this);
	MCundos->freeobject(this);
	delete hlist;
	// OXT-Beyond: and any of its handler lists kept while they ran
	//   (retirehandlers), which no longer do
	if (s_retired_handlers != nullptr)
		freeretiredhandlers();
	delete[] colors; /* Allocated with new[] */
	if (colornames != nil)
	{
		while (ncolors--)
			if (colornames[ncolors] != nil)
				MCValueRelease(colornames[ncolors]);
		delete[] colornames; /* Allocated with new[] */
	}

	MCValueRelease(_script);
	MCMemoryDeleteArray(patterns);
	deletepropsets();
	MCValueRelease(tooltip);
    
    // If this object is a parent-script make sure we flush it from the table.
	if (m_is_parent_script)
		MCParentScript::FlushObject(this);
	
	delete m_native_layer;
    
    // This object is going away; invalidate the proxy
    if (m_weak_proxy)
    {
        m_weak_proxy->Clear();
	m_weak_proxy = nil;
    }
    
    // Detach ourselves from the object pool.
    MCDeletedObjectsOnObjectDestroyed(this);
}

Chunk_term MCObject::gettype() const
{
	return CT_UNDEFINED;
}

const char *MCObject::gettypestring()
{
	return MCcontrolstring;
}

// Object names are always compared effectively.
bool MCObject::hasname(MCNameRef p_other_name)
{
	return MCNameIsEqualToCaseless(getname(), p_other_name);
}

void MCObject::setname(MCNameRef p_new_name)
{
	_name.Reset(p_new_name);
}

void MCObject::setname_cstring(const char *p_new_name)
{
	MCNewAutoNameRef t_name;
	/* UNCHECKED */ MCNameCreateWithNativeChars((const char_t*)p_new_name, strlen(p_new_name), &t_name);
	setname(*t_name);
}

void MCObject::setscript(MCStringRef p_script)
{
	MCValueAssign(_script, p_script);
}

void MCObject::open()
{
	if (opened++ != 0)
		return;

	if (obj_id == 0 && parent)
		obj_id = getstack()->newid();

	// MW-2012-02-14: [[ FontRefs ]] Map the object's font.
	mapfont();

	for (uint32_t i = 0 ; i < npatterns ; i++)
		patterns[i].pattern = MCPatternAllocate(patterns[i].id, this);
	
	OnOpen();
}

void MCObject::close()
{
	if (opened == 0 || --opened != 0)
		return;

	OnClose();
	
	if (state & CS_MENU_ATTACHED)
		closemenu(False, True);

	for (uint32_t i = 0 ; i < npatterns ; i++)
		MCPatternFree(patterns[i].pattern);

	// MW-2012-02-14: [[ FontRefs ]] Unmap the object's font.
	unmapfont();

	if (state & CS_SELECTED)
		MCselected->removeclosed(this);

    // MM-2012-05-32: [[ Bug ]] Make sure the closed object is not the drag target or source.  
    //      Causes crash on drag drop if target object no longer exists.
	MCDragDropForgetObject(this, false);
	
	if (scriptdepth == 0 && hlist != NULL && !hlist->hasvars())
	{
		delete hlist;
		hlist = NULL;
	}
}

void MCObject::kfocus()
{}

Boolean MCObject::kfocusnext(Boolean top)
{
	if (!(flags & F_TRAVERSAL_ON) || state & CS_KFOCUSED
	        || !(flags & F_VISIBLE || showinvisible()) || flags & F_DISABLED)
		return False;
	return True;
}

Boolean MCObject::kfocusprev(Boolean bottom)
{
	if (!(flags & F_TRAVERSAL_ON) || state & CS_KFOCUSED
	        || !(flags & F_VISIBLE || showinvisible()) || flags & F_DISABLED)
		return False;
	return True;
}

void MCObject::kunfocus()
{}

Boolean MCObject::kdown(MCStringRef p_string, KeySym key)
{
	MCAutoStringRef t_string;
	/* UNCHECKED */ MCStringFormat(&t_string, "%d", key);
	if (message_with_valueref_args(MCM_raw_key_down, *t_string) == ES_NORMAL)
		return True;
	if (key >= XK_F1 && key <= XK_F35)
	{
		MCAutoStringRef t_cstring;
		/* UNCHECKED */ MCStringFormat(&t_cstring, "%d", key - XK_F1 + 1);
		if (message_with_valueref_args(MCM_function_key, *t_cstring) == ES_NORMAL)
			return True;
		if (key == XK_F1 && message_with_valueref_args(MCM_help, p_string) == ES_NORMAL)
			return True;
		//return False;
	}
	switch (key)
	{
	//case XK_F1:
	case XK_osfHelp:
		if (message(MCM_help) == ES_NORMAL)
			return True;
		break;
	case XK_Tab:
		if (message(MCM_tab_key) == ES_NORMAL)
			return True;
		if (MCInputGetModifiers() & MS_SHIFT)
			getcard()->kfocusprev(False);
		else
			getcard()->kfocusnext(False);
		break;
	case XK_Return:
		if (message(MCM_return_key) == ES_NORMAL)
			return True;
		break;
	case XK_KP_Enter:
		if (message(MCM_enter_key) == ES_NORMAL)
			return True;
		break;
	case XK_Escape:
		if (message(MCM_escape_key) == ES_NORMAL)
			return True;
		break;
	case XK_Delete:
		if (MCInputGetModifiers() & MS_SHIFT)
		{
			if (message(MCM_cut_key) == ES_NORMAL)
				return True;
		}
		else
			if (message(MCM_delete_key) == ES_NORMAL)
				return True;
		break;
	case XK_BackSpace:
		if (MCInputGetModifiers() & MS_MOD1)
		{
			if (message(MCM_undo_key) == ES_NORMAL)
				return True;
		}
		else
			if (message(MCM_backspace_key) == ES_NORMAL)
				return True;
		break;
	case XK_osfUndo:
		if (message(MCM_undo_key) == ES_NORMAL)
			return True;
		break;
	case XK_osfCut:
		if (message(MCM_cut_key) == ES_NORMAL)
			return True;
		break;
	case XK_osfCopy:
		if (message(MCM_copy_key) == ES_NORMAL)
			return True;
		break;
	case XK_osfPaste:
		if (message(MCM_paste_key) == ES_NORMAL)
			return True;
		break;
	case XK_Insert:
		if (MCInputGetModifiers() & MS_CONTROL)
		{
			if (message(MCM_copy_key) == ES_NORMAL)
				return True;
		}
		else
			if (MCInputGetModifiers() & MS_SHIFT)
			{
				if (message(MCM_paste_key) == ES_NORMAL)
					return True;
			}
		break;
	case XK_Left:
		if (message_with_valueref_args(MCM_arrow_key, MCSTR("left")) == ES_NORMAL)
			return True;
		break;
	case XK_Right:
		if (message_with_valueref_args(MCM_arrow_key, MCSTR("right")) == ES_NORMAL)
			return True;
		break;
	case XK_Up:
		if (message_with_valueref_args(MCM_arrow_key, MCSTR("up")) == ES_NORMAL)
			return True;
		break;
	case XK_Down:
		if (message_with_valueref_args(MCM_arrow_key, MCSTR("down")) == ES_NORMAL)
			return True;
        break;
    default:
		MCAutoStringRef t_key_string;
			
		// Special keys as their number converted to a string, the rest by value
        // SN-2014-12-08: [[ Bug 12681 ]] Avoid to print the keycode in case we have a
        // numeric keypad keycode.
        // SN-2015-05-05: [[ Bug 15305 ]] Ensure that the keys are not printing
        //  their numeric value, if not wanted.
        if (key > 0xFF && (key & XK_Class_mask) == XK_Class_compat && (key < XK_KP_Space || key > XK_KP_Equal))
            /* UNCHECKED */ MCStringFormat(&t_key_string, "%ld", key);
        else if (MCInputGetModifiers() & MS_CONTROL)
            /* UNCHECKED */ MCStringFormat(&t_key_string, "%c", (char)key);
		else
			t_key_string = p_string;
			
		if (MCInputGetModifiers() & MS_CONTROL)
        {
			if (message_with_valueref_args(MCM_command_key_down, *t_key_string) == ES_NORMAL)
				return True;
		}
		else if (MCInputGetModifiers() & MS_MOD1)
        {
				if (message_with_valueref_args(MCM_option_key_down, *t_key_string) == ES_NORMAL)
				return True;
        }
#ifdef _MACOSX
		else if (MCInputGetModifiers() & MS_MAC_CONTROL)
        {
			if (message_with_valueref_args(MCM_control_key_down, *t_key_string) == ES_NORMAL)
				return True;
        }
#endif
		else
        {
			if (!MCStringIsEmpty(p_string) && message_with_valueref_args(MCM_key_down, p_string) == ES_NORMAL)
				return True;
        }
		break;
	}

	if ((key > 0xFF || (MCInputGetModifiers() & (MS_CONTROL | MS_MAC_CONTROL | MS_ALT))) && MCstacks->doaccelerator(key))
		return true;

	if (!MCInterfaceControlSettings() . emacs_key_bindings && MCInputGetModifiers() & MS_CONTROL)
	{
		switch (key)
		{
		case XK_C:
		case XK_c:
			if (message(MCM_copy_key) == ES_NORMAL)
				return True;
			break;
		case XK_V:
		case XK_v:
			if (message(MCM_paste_key) == ES_NORMAL)
				return True;
			break;
		case XK_X:
		case XK_x:
			if (message(MCM_cut_key) == ES_NORMAL)
				return True;
			break;
		case XK_Z:
		case XK_z:
			if (message(MCM_undo_key) == ES_NORMAL)
				return True;
			break;
		}
	}
	if (state & CS_MENU_ATTACHED && attachedmenu != NULL)
	{
		MCStack *oldmenu = attachedmenu;
		MCAutoStringRef t_pick;
		uint2 mh;
		switch (key)
		{
		case XK_Escape:
			closemenu(True, True);
			return True;
		case XK_space:
		case XK_Return:
		case XK_KP_Enter:
			closemenu(False, True);
			oldmenu->menukdown(p_string, key, &t_pick, mh);
			message_with_args(MCM_mouse_up, Button1);
			return True;
		default:
			MCButton *mbptr = attachedmenu->findmnemonic(key);
			if (mbptr != NULL)
			{
				closemenu(False, True);
				oldmenu->menukdown(p_string, key, &t_pick, mh);
				mbptr->activate(False, key);
				message_with_args(MCM_mouse_up, Button1);
				return True;
			}
		}
	}
	return False;
}

Boolean MCObject::kup(MCStringRef p_string, KeySym key)
{
	MCAutoStringRef t_string;
	/* UNCHECKED */ MCStringFormat(&t_string, "%d", key);
	if (message_with_valueref_args(MCM_raw_key_up, *t_string) == ES_NORMAL)
		return True;

	// MW-2005-08-31: We need an unsigned comparison here - otherwise accented characters
	//   don't trigger a keyup!
	// OK-2010-04-01: [[Bug 6215]] - Need to also check for arrow keys here using the KeySym
	//   as they don't have an ascii code.
	// TODO: filter out the C1 control codes too
	// SN-2014-09-10: [[ Bug 13348 ]] We need to take in consideration what is in the string, not the
	// key typed
	unichar_t t_char;
	t_char = MCStringGetCharAtIndex(p_string, 0);
	if (t_char >= 32 && t_char != 127 && key != XK_Left && key != XK_Right && key != XK_Up && key != XK_Down)
		if (message_with_valueref_args(MCM_key_up, p_string) == ES_NORMAL)
			return True;
	return False;
}

Boolean MCObject::mfocus(int2 x, int2 y)
{
	if (state & CS_MENU_ATTACHED && attachedmenu != NULL)
	{
		int2 tx = x;
		int2 ty = y;
		getstack()->translatecoords(attachedmenu, tx, ty);
		attachedmenu->mfocus(tx, ty);
		return True;
	}
	else
		return False;
}

void MCObject::mdrag(void)
{
	message(MCM_drag_start);
	MCDragDropSetCandidate(this);
}

void MCObject::mfocustake(MCControl *target)
{
	parent->mfocustake(target);
}

void MCObject::munfocus()
{}

Boolean MCObject::mdown(uint2 which)
{
	if (state & CS_MENU_ATTACHED)
	{
		int2 tx = MCInputGetMouseX();
		int2 ty = MCInputGetMouseY();
		getstack()->translatecoords(attachedmenu, tx, ty);
		if (!MCU_point_in_rect(attachedmenu->getcard()->getrect(),
		                       tx - 1, ty - 1))
		{
			MCButton *focused = (MCButton *)attachedmenu->getcurcard()->getmfocused();

			while (focused != NULL && focused->gettype() == CT_BUTTON
			        && focused->getmenumode() == WM_CASCADE)
			{
				tx = MCInputGetMouseX();
				ty = MCInputGetMouseY();
				getstack()->translatecoords(focused->getmenu(), tx, ty);
				if (MCU_point_in_rect(focused->getmenu()->getcurcard()->getrect(),
				                      tx - 1, ty - 1))
				{
					state |= CS_MFOCUSED;
					return True;
				}
				focused = (MCButton *)focused->getmenu()->getcurcard()->getmfocused();
			}
			closemenu(False, True);
			state &= ~CS_MFOCUSED;
			return False;
		}
		else
		{
			state |= CS_MFOCUSED;
			attachedmenu->mdown(which);
			return True;
		}
	}
	else
		return False;
}

extern bool MCmenupoppedup;
Boolean MCObject::mup(uint2 which, bool p_release)
{
	if (state & CS_MENU_ATTACHED)
	{
		if (MCU_abs(MCInputGetMouseX() - startx) < MCInterfacePointerSettings() . double_delta
		        && MCU_abs(MCInputGetMouseY() - starty) < MCInterfacePointerSettings() . double_delta)
			return True;
		state &= ~CS_MFOCUSED;
		MCButton *focused = (MCButton *)attachedmenu->getcurcard()->getmfocused();
		if (focused != NULL && focused->gettype() == CT_BUTTON
		        && focused->getmenumode() == WM_CASCADE)
		{
			focused->mup(which, p_release); // send mup directly to cascade button
			closemenu(True, True);
		}
		else
		{
			MCStack *oldmenu = attachedmenu;
			MCAutoStringRef t_pick;
			uint2 menuhistory;
			MCmenupoppedup = true;
			oldmenu->menumup(which, &t_pick, menuhistory);
			MCmenupoppedup = false;
			closemenu(True, True);
		}
		return True;
	}
	else
		return False;
}

Boolean MCObject::doubledown(uint2 which)
{
	return False;
}

Boolean MCObject::doubleup(uint2 which)
{
	return False;
}

void MCObject::timer(MCNameRef mptr, MCParameter *params)
{
	// Without a user interface message() writes an error of a message that the
	// engine sent (openCard, say) to the terminal, and it stayed. (A script that
	// waits has no error of its own.)
	MCUncaughtErrorForget();

	if (MCNameIsEqualToCaseless(mptr, MCM_idle))
	{
		if (opened && hashandlers & HH_IDLE
		        && getstack()->gettool(this) == T_BROWSE)
		{
			if (message(mptr, params, True, True) == ES_ERROR)
				senderror();
			else
				MCscreen->addtimer(this, MCM_idle, MCInterfaceRateSettings() . idle_rate);
		}
	}
	else
	{
		MCHandler handler(HT_MESSAGE);
		handler.clearpass(); // detect passed messages
		Exec_stat stat = message(mptr, params, True, True);
		if (stat == ES_NOT_HANDLED && !handler.getpass())
        {
            MCAutoStringRef t_mptr_string;
			if (params != nil)
            {
                MCExecContext ctxt(this, nil, nil);
                MCAutoValueRef t_value_valueref;
				/* UNCHECKED */ params->eval_argument(ctxt, &t_value_valueref);
                MCAutoStringRef t_value;
                /* UNCHECKED */ ctxt . ConvertToString(*t_value_valueref, &t_value);
                MCStringFormat(&t_mptr_string, "%@ %@", mptr, *t_value);
			}
			else
				t_mptr_string = MCNameGetString(mptr);

			MCHandler *t_handler;
			t_handler = findhandler(HT_MESSAGE, mptr);
			if (t_handler == NULL || !t_handler -> isprivate())
                domess(*t_mptr_string);

		}
		if (stat == ES_ERROR)
			MCUncaughtErrorOfPendingMessage(this, mptr);
	}
}

uint2 MCObject::gettransient() const
{
	return 0;
}

void MCObject::setrect(const MCRectangle &p_rect)
{
	applyrect(p_rect);
	
	geometrychanged(getrect());
}

void MCObject::applyrect(const MCRectangle &nrect)
{
	rect = nrect;
}

void MCObject::select()
{
	state |= CS_SELECTED;
}

void MCObject::deselect()
{
	state &= ~CS_SELECTED;
}

void MCObject::removereferences()
{
    if (m_in_id_cache)
        getstack()->uncacheobjectbyid(this);
    
    MCscreen->cancelmessageobject(this, NULL);
    MCMessagePathForgetObject(this);
    
    // MW-2009-11-03: Clear all current breakpoints for this object
    MCB_clearbreaks(this);
    
    // If the object is marked as being used as a parentScript, flush the parentScript
    // table so we don't get any dangling pointers.
    if (m_is_parent_script)
    {
        MCParentScript::FlushObject(this);
        m_is_parent_script = false;
    }
    
    // This object is in the process of being deleted; invalidate any weak refs
    // and prevent any new ones from being created.
    m_weak_proxy->Clear();
    m_weak_proxy = nil;
}

bool MCObject::isdeletable(bool p_check_flag)
{
    if (!parent || scriptdepth != 0 || MCdispatcher -> getmenu() == this || MCMenusGetMenuObject() == this)
    {
        MCAutoValueRef t_long_name;
        getnameproperty(P_LONG_NAME, 0, &t_long_name);
        MCeerror->add(EE_OBJECT_CANTREMOVE, 0, 0, *t_long_name);
        return false;
    }
    return true;
}

Boolean MCObject::del(bool p_check_flag)
{
	return True;
}

void MCObject::paste(void)
{
	MCLog("Object: tried to paste %@", getname());
	MCUnreachable();
}

void MCObject::undo(Ustruct *us)
{
	MCLog("Object:: tried to paste %@", getname());
	MCUnreachable();
}

void MCObject::freeundo(Ustruct *us)
{}

MCStackHandle MCObject::getstack()
{
	if (!parent)
		return MCStackHandle(MCdefaultstackptr);
	return parent->getstack();
}

// OXT-Beyond: the handler list of this object's script goes from the
//   object to the list of those kept while they run, which
//   unlockforexecution empties of the object's once none of its handlers
//   runs: the handlers that run go on in it, while a new script is compiled
//   into a new one
bool MCObject::retirehandlers(void)
{
	if (hlist == nullptr)
		return true;
	MCRetiredHandlers *t_retired = new (nothrow) MCRetiredHandlers;
	if (t_retired == nullptr)
		return false;
	t_retired -> object = this;
	t_retired -> handlers = hlist;
	t_retired -> next = s_retired_handlers;
	s_retired_handlers = t_retired;
	hlist = nullptr;
	return true;
}

void MCObject::freeretiredhandlers(void)
{
	MCRetiredHandlers **t_link = &s_retired_handlers;
	while (*t_link != nullptr)
	{
		MCRetiredHandlers *t_retired = *t_link;
		if (t_retired -> object == this)
		{
			*t_link = t_retired -> next;
			delete t_retired -> handlers;
			delete t_retired;
		}
		else
			t_link = &t_retired -> next;
	}
}

// OXT-Beyond: what an error is told on its way out of a handler: the object
// the handler belongs to, or its file. These are not part of exechandler and
// execparenthandler, because those are on the stack once for each level of a
// script that calls itself, with all their variables, and an execution
// context is large (MC_NOT_DURING_CALLS).
static MC_NOT_DURING_CALLS void MCObjectAddOwnerToError(MCObject *p_object, MCObject *p_owner)
{
    MCExecContext ctxt(p_object, nil, nil);
    MCAutoStringRef t_id;
    p_owner -> getstringprop(ctxt, 0, P_LONG_ID, False, &t_id);
    MCeerror->add(EE_OBJECT_NAME, 0, 0, *t_id);
    MCeerror->adderrorowner(p_owner);
}

static MC_NOT_DURING_CALLS void MCObjectAddFileToError(MCHandler *p_handler)
{
    MCAutoStringRef t_error;
    MCStringFormat(&t_error, "%u", p_handler -> getfileindex());
    MCeerror -> add(EE_SCRIPT_FILEINDEX, 0, 0, *t_error);
}

// OXT-Beyond: tells what watches the messages (messageHandled, sent while the
//   messageMessages is true) of a handler that is about to run. A call keeps
//   its arguments in its own parameters until the handler takes them. What
//   watches can come by the same call, in a function that it uses as well, and
//   that call leaves the parameters empty: the handler then ran without its
//   arguments. So each argument is put aside until what watches is done.
//   (Not part of its callers, which are on the stack once for every handler
//   that runs.)
static ATTRIBUTE_NOINLINE void MCObjectReportHandler(MCObject *p_object, MCHandler *p_handler, MCParameter *p_params)
{
	if (p_params == nil)
	{
		p_object -> sendmessage(p_handler -> gettype(), p_handler -> getname(), True);
		return;
	}
	
	MCContainer *t_container = nil;
	MCExecValue t_value;
	t_value . type = kMCExecValueTypeNone;
	t_value . valueref_value = nil;
	
	p_params -> swap_argument(t_container, t_value);
	MCObjectReportHandler(p_object, p_handler, p_params -> getnext());
	p_params -> swap_argument(t_container, t_value);
	MCExecTypeRelease(t_value);
}

Exec_stat MCObject::exechandler(MCHandler *hptr, MCParameter *params)
{
	Exec_stat stat;
	if (MCHandlersAreTooDeep((char *)&stat))
	{
		MCeerror->add(EE_RECURSION_LIMIT, 0, 0);
		MCerrorptr = this;
		return ES_ERROR;
	}

	if (MCmessagemessages)
		MCObjectReportHandler(this, hptr, params);
	
	lockforexecution();
    MCExecContext ctxt(this, hlist, hptr);
	if (MCtracestackptr && MCtracereturn)
	{
		Boolean oldtrace = MCtrace;
		if (MCtracestackptr == getstack())
			MCtrace = True;
		stat = hptr->exec(ctxt, params);
		if (MCtrace && !oldtrace)
		{
			MCB_done(ctxt);
			MCtrace = False;
		}
	}
	else
		stat = hptr->exec(ctxt, params);
	if (stat == ES_ERROR)
	{
		// MW-2011-06-23: [[ SERVER ]] If the handler has a file index, it
		//   isn't attached to an object. So record the error slightly
		//   differently.
		if (hptr -> getfileindex() == 0)
			MCObjectAddOwnerToError(this, this);
		else
			MCObjectAddFileToError(hptr);
	}
	unlockforexecution();

	return stat;
}

Exec_stat MCObject::execparenthandler(MCHandler *hptr, MCParameter *params, MCParentScriptUse *parentscript)
{
	Exec_stat stat;
	if (MCHandlersAreTooDeep((char *)&stat))
	{
		MCeerror->add(EE_RECURSION_LIMIT, 0, 0);
		MCerrorptr = this;
		return ES_ERROR;
	}

	if (MCmessagemessages)
		MCObjectReportHandler(this, hptr, params);

	MCObject *t_parentscript_object = parentscript->GetParent()->GetObject();
	t_parentscript_object->lockforexecution();

    MCExecContext ctxt(this, t_parentscript_object -> hlist, hptr);
	ctxt.SetParentScript(parentscript);
	if (MCtracestackptr && MCtracereturn)
	{
		Boolean oldtrace = MCtrace;
		if (MCtracestackptr == getstack())
			MCtrace = True;
		stat = hptr->exec(ctxt, params);
		if (MCtrace && !oldtrace)
		{
			MCB_done(ctxt);
			MCtrace = False;
		}
	}
	else
		stat = hptr->exec(ctxt, params);
	if (stat == ES_ERROR)
		MCObjectAddOwnerToError(this, parentscript -> GetParent() -> GetObject());
	t_parentscript_object->unlockforexecution();

	return stat;
}

// MW-2012-08-08: [[ BeforeAfter ]] This handler looks for the given handler type
//   in a parentScript, if any, and executes it if found. [ Inherited parentscripts
//   should be ignored for now as the semantics for those is not clear ].
Exec_stat MCObject::handleparent(Handler_type p_handler_type, MCNameRef p_message, MCParameter *p_parameters)
{	
	Exec_stat t_stat;
	t_stat = ES_NOT_HANDLED;

	// Fetch the first parentScript (Use).
	MCParentScriptUse *t_parentscript;
	t_parentscript = parent_script;

	// Loop until the chain is exhausted. (Note that this is the chain of
	// parentScript USES - it lies parallel the chain of parentScript
	// properties).
	while(t_parentscript != NULL)
	{
		// Fetch the object containing the script of this parentScript
		MCObject *t_parent_object;
		t_parent_object = t_parentscript -> GetParent() -> GetObject();

		// If the parent object hasn't been resolved, we are done.
		if (t_parent_object == NULL)
			break;

		// Make sure the parent object's script is compiled.
		t_parent_object -> parsescript(True);

		// If it has handlers, we have something to search, otherwise
		// continue to the next parentScript.
		if (t_parent_object -> hlist != NULL)
		{
			// Search for the handler in the parent object's handler list.
			MCHandler *t_parent_handler;
			if (t_parent_object -> hlist -> findhandler(p_handler_type, p_message, t_parent_handler) == ES_NORMAL)
			{
				// If the handler is not private then execute it.
				if (!t_parent_handler -> isprivate())
				{
					// Execute the handler we have found in parent context
					t_stat = execparenthandler(t_parent_handler, p_parameters, t_parentscript);

					// If the execution didn't fall through due to passing.
					if (t_stat != ES_PASS && t_stat != ES_NOT_HANDLED)
						return t_stat;
				}
			}
		}

		// MW-2013-05-30: [[ InheritedPscripts] Move to the next parentScript in
		//   the chain (making sure we use the parallel 'use' chain for this
		//   instance).
		t_parentscript = t_parentscript -> GetSuper();
	}

	return t_stat;
}

// MW-2009-01-29: [[ Bug ]] Cards and stack parentScripts don't work.
// This method first looks for a handler for the given message in its own script,
// and executes it. If one is not found, or the message is passed, it moves onto
// the parentScript of the object.
Exec_stat MCObject::handleself(Handler_type p_handler_type, MCNameRef p_message, MCParameter* p_parameters)
{	
	Exec_stat t_stat;
	t_stat = ES_NOT_HANDLED;

    // TODO[19681]: This can be removed when all engine messages are sent with
    // target.
    bool t_target_was_valid = MCtargetptr.IsValid();
    
	MCObjectExecutionLock self_lock(this);

	// Make sure this object has its script compiled.
	parsescript(True);

	// MW-2012-08-08: [[ BeforeAfter ]] If we have a parentScript then see if there
	//   is a before handler to execute.
	if (p_handler_type == HT_MESSAGE && parent_script != nil)
	{
		// Try to invoke a before handler.
		t_stat = handleparent(HT_BEFORE, p_message, p_parameters);
		
		// If we encountered an exit all or error, we are done.
		if (t_stat == ES_ERROR || t_stat == ES_EXIT_ALL)
			return t_stat;
	}

	// If this object has handlers, then look for the required handler there
	// first.
	Exec_stat t_main_stat;
	t_main_stat = ES_NOT_HANDLED;
	if (hlist != NULL)
	{
		// Search for the handler in this object's handler list.
		MCHandler *t_handler;
		if (hlist -> findhandler(p_handler_type, p_message, t_handler) == ES_NORMAL)
		{
			// If the handler is not private, then execute it
			if (!t_handler -> isprivate())
			{
				// Execute the handler we have found.
				t_main_stat = exechandler(t_handler, p_parameters);

				// If there was an error we are done.
				if (t_main_stat == ES_ERROR)
					return t_main_stat;
			}
		}
	}
	
	// If the object has a parent script and the object's handler passed (or wasn't
	// handled) then try the parenscript.
	if (parent_script != nil && (t_main_stat == ES_PASS || t_main_stat == ES_NOT_HANDLED))
	{
		t_main_stat = handleparent(p_handler_type, p_message, p_parameters);
		if (t_main_stat == ES_ERROR)
			return t_main_stat;
	}
	
	// MW-2012-08-08: [[ BeforeAfter ]] If we have a parentScript then see if there
	//   is an after handler to execute.
	if (p_handler_type == HT_MESSAGE && parent_script != nil)
	{
		// Try to invoke after handler.
		t_stat = handleparent(HT_AFTER, p_message, p_parameters);
		
		// If we encountered an exit all or error, we are done.
		if (t_stat == ES_ERROR || t_stat == ES_EXIT_ALL)
			return t_stat;
	}
    
    if (t_stat == ES_PASS || t_stat == ES_NOT_HANDLED)
    {
        if (t_target_was_valid && !MCtargetptr.IsValid())
        {
            t_main_stat = ES_NORMAL;
        }
    }

	// Return the result of executing the main handler in the object
	return t_main_stat;
}

Exec_stat MCObject::handle(Handler_type htype, MCNameRef mess, MCParameter *params, MCObject *pass_from)
{
	// OXT-Beyond: in HyperCard a background part's message went to the card
	//   before the background. So in a stack whose hyperTalkCompatible is
	//   true, a message passed up from one of a background group's controls
	//   goes on to the card, still naming that control as where it came
	//   from: the card then takes it to every background, this one
	//   included, and to the stack (MCCard::handle). A message sent to the
	//   group itself, or brought to it by the card, is handled here as
	//   always.
	if (pass_from != nil && pass_from != this && gettype() == CT_GROUP &&
		parent && parent -> gettype() == CT_CARD &&
		static_cast<MCGroup *>(this) -> isbackground() &&
		getstack() -> ishypertalkcompatible())
		return parent -> handle(htype, mess, params, pass_from);

	// MW-2009-01-28: [[ Bug ]] Card and stack parentScripts don't work.
	// First attempt to handle the message with the script and parentScript of this
	// object.
	Exec_stat stat;
	stat = handleself(htype, mess, params);

	if (pass_from != nil && parent)
	{
		if (stat == ES_PASS || stat == ES_NOT_HANDLED)
		{
			Exec_stat oldstat = stat;
			stat = parent->handle(htype, mess, params, this);
			if (oldstat == ES_PASS && stat == ES_NOT_HANDLED)
				stat = ES_PASS;
		}
	}

	if (stat == ES_ERROR && !MCerrorptr)
		MCerrorptr = this;

	return stat;
}

void MCObject::closemenu(Boolean kfocus, Boolean disarm)
{
	if (state & CS_MENU_ATTACHED)
	{
		MCscreen->ungrabpointer();
		state &= ~CS_MENU_ATTACHED;
		MCdispatcher->removemenu();
		// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
		if (gettype() >= CT_GROUP)
			static_cast<MCControl *>(this) -> layer_redrawall();
		if (kfocus && !(state & CS_MFOCUSED))
		{
			attachedmenu->setstate(True, CS_KFOCUSED); // override state
			attachedmenu->kunfocus();
		}
		MCButton *focused = (MCButton *)attachedmenu->getcurcard()->getmfocused();
		if (focused != NULL && focused->gettype() == CT_BUTTON
		        && focused->getmenumode() == WM_CASCADE)
			focused->closemenu(kfocus, disarm);
		attachedmenu->close();
		attachedmenu = NULL;
		menudepth--;
		MCMenusForgetMenuObject(this);
	}
}

void MCObject::recompute()
{
}

void MCObject::toolchanged(Tool p_new_tool)
{
	if (getNativeLayer() != nil)
		getNativeLayer()->OnToolChanged(p_new_tool);
}

void MCObject::layerchanged()
{
	if (getNativeLayer() != nil)
		getNativeLayer()->OnLayerChanged();
}

void MCObject::visibilitychanged(bool p_visible)
{
	if (getNativeLayer() != nil)
		getNativeLayer()->OnVisibilityChanged(p_visible);
}

void MCObject::geometrychanged(const MCRectangle &p_rect)
{
	if (getNativeLayer() != nil)
		getNativeLayer()->OnGeometryChanged(GetNativeViewRect(p_rect));
}

void MCObject::viewportgeometrychanged(const MCRectangle &p_rect)
{
	if (getNativeLayer() != nil)
		getNativeLayer()->OnViewportGeometryChanged(p_rect);
}

void MCObject::OnViewTransformChanged()
{
	if (getNativeLayer() != nil)
		getNativeLayer()->OnViewTransformChanged();
}

void MCObject::OnOpen()
{
	if (getNativeLayer() != nil)
		getNativeLayer()->OnAttach();
}

void MCObject::OnClose()
{
	if (getNativeLayer() != nil)
		getNativeLayer()->OnDetach();
}

void MCObject::OnAttach()
{
	if (getNativeLayer() != nil)
		getNativeLayer()->OnAttach();
}

void MCObject::OnDetach()
{
	if (getNativeLayer() != nil)
		getNativeLayer()->OnDetach();
}

const MCRectangle& MCObject::getrect(void) const
{
	return rect;
}

MCRectangle MCObject::getrectangle(bool p_effective) const
{
    if (!p_effective)
        return getrect();
    
    MCRectangle t_rect = getrect();
    MCU_reduce_rect(t_rect, gettransient());
    return t_rect;
}

bool MCObject::changeflag(bool setting, uint32_t mask)
{
	if (setting && !(flags & mask))
	{
		flags |= mask;
		return true;
	}
	
	if (!setting && (flags & mask))
	{
		flags &= ~mask;
		return true;
	}

	return false;
}

bool MCObject::changeextraflag(bool setting, uint32_t mask)
{
	if (setting && !(extraflags & mask))
	{
		extraflags |= mask;
		return true;
	}
	
	if (!setting && (extraflags & mask))
	{
		extraflags &= ~mask;
		return true;
	}

	return false;
}

bool MCObject::changestate(bool setting, uint32_t mask)
{
	if (setting && !(state & mask))
	{
		state |= mask;
		return true;
	}
	
	if (!setting && (state & mask))
	{
		state &= ~mask;
		return true;
	}

	return false;
}

void MCObject::setflag(uint4 on, uint4 flag)
{
	if (on)
		flags |= flag;
	else
		flags &= ~flag;
}

void MCObject::setextraflag(uint4 on, uint4 flag)
{
	if (on)
		extraflags |= flag;
	else
		extraflags &= ~flag;
}

void MCObject::setstate(Boolean on, uint4 newstate)
{
	if (on)
		state |= newstate;
	else
		state &= ~newstate;
}



Exec_stat MCObject::setsprop(Properties which, MCStringRef s)
{
    MCExecContext ctxt(this, nil, nil);
    setstringprop(ctxt, 0, which, False, s);
    
    return ctxt . HasError() ? ES_ERROR : ES_NORMAL;
}

void MCObject::help()
{
	message(MCM_help);
	MCToolsGoBack();
	getstack()->resetcursor(True);
}

MCCard *MCObject::getcard(uint4 cid)
{
	if (cid == 0)
		return getstack()->getchild(CT_THIS, kMCEmptyString, CT_CARD);
	return getstack()->getcardid(cid);
}

Window MCObject::getw()
{
	return getstack()->getwindow();
}

MCParentScript *MCObject::getparentscript(void) const
{
	return parent_script != NULL ? parent_script -> GetParent() : NULL;
}

bool MCObject::isvisible(bool p_effective)
{
	if (!getflag(F_VISIBLE))
		return false;
	
	if (p_effective && parent && parent->gettype() == CT_GROUP)
		return parent->isvisible(true);
	
	return true;
}

bool MCObject::showinvisible()
{
	MCStackHandle t_stack = getstack();
	
	if (!t_stack)
		return false;
	
	return t_stack->geteffectiveshowinvisibleobjects();
}

Boolean MCObject::resizeparent()
{
	if (parent && parent->gettype() == CT_GROUP)
	{
		MCGroup *gptr = parent.GetAs<MCGroup>();
        
		// MERG-2013-06-02: [[ GrpLckUpdates ]] Only recalculate the group if not locked.
        if (!gptr -> islocked())
		{
            // MM-2012-09-05: [[ Property Listener ]] Moving/resizing an object within a group will potentially effect the location/rect properties of the group.
            if (gptr->computeminrect((state & (CS_MOVE | CS_SIZE)) != 0))
            {
                if (state & CS_MOVE)
                    gptr -> signallisteners(P_LOCATION);
                else
                    gptr -> signallisteners(P_RECTANGLE);
                return True;
            }
			else 
                return False;
        }
	}
	return False;
}

/* OXT-Beyond: the WCAG's contrast of two colours, 1 to 21 */
static double MCObjectColorLuminance(const MCColor &p_color)
{
	double t_rgb[3] = { p_color.red / 65535.0, p_color.green / 65535.0, p_color.blue / 65535.0 };
	for (int i = 0; i < 3; i++)
		t_rgb[i] = t_rgb[i] <= 0.03928 ? t_rgb[i] / 12.92 : pow((t_rgb[i] + 0.055) / 1.055, 2.4);
	return 0.2126 * t_rgb[0] + 0.7152 * t_rgb[1] + 0.0722 * t_rgb[2];
}

double MCObjectColorContrast(const MCColor &p_a, const MCColor &p_b)
{
	double t_a = MCObjectColorLuminance(p_a);
	double t_b = MCObjectColorLuminance(p_b);
	return (MCMax(t_a, t_b) + 0.05) / (MCMin(t_a, t_b) + 0.05);
}

/* OXT-Beyond: the list that an option menu (Windows, Linux and the web) or
 * a combo box shows is a list field of its own, in a stack whose parent is
 * the button (MCButton::findmenu, MCStack::createmenu). The field fills its
 * background with the theme's list colour, which ignores the colours above
 * it (getforecolor), and draws its words in the colour it inherits from the
 * button. So a button with light words of its own showed light words on the
 * white list (SVG Lab's dark look on the web, seth's report of rc.6.12), and
 * one with black words showed them on the dark list of Windows' dark mode,
 * and of a web page that follows a dark browser.
 *
 * Only where those two colours cannot be read against each other (a
 * contrast under 1.5: light grey on white is 1.1) the list is drawn
 * otherwise: in the background colour the button has, its own or the first
 * above it, if the words read on it as the WCAG asks of words (4.5); else
 * in the theme's words, or black or white, whichever reads on the list. Every list that could be
 * read is drawn as before, as is a list with a colour or a pattern of its
 * own, a disabled one, and the Mac's and Motif's. True with both colours
 * when the list is drawn otherwise */
bool MCObject::getmenulistcolors(MCContextType dc_type, MCColor &r_back, MCColor &r_fore)
{
	if (gettype() != CT_FIELD || !getstate(CS_MENUFIELD) || (flags & F_DISABLED) || !(flags & F_OPAQUE))
		return false;
	if (MCThemeGetLook() == LF_MOTIF || IsMacLF())
		return false;

	uint2 i;
	if (getcindex(DI_BACK, i) || getpindex(DI_BACK, i) || getcindex(DI_FORE, i) || getpindex(DI_FORE, i))
		return false;
	if (!parent.IsValid() || !getstack().IsValid())
		return false;

	// The words, as they inherit their colour
	MCColor t_fore;
	MCPatternRef t_pattern = nil;
	int2 t_x, t_y;
	if (!parent -> getforecolor(DI_FORE, False, True, t_fore, t_pattern, t_x, t_y, dc_type, this) || t_pattern != nil)
		return false;

	// The list, as getforecolor fills it: the theme's, else white
	MCColor t_back;
	MCPlatformControlType t_type;
	MCPlatformControlPart t_part;
	MCPlatformControlState t_state;
	MCPlatformThemeProperty t_prop;
	MCPlatformThemePropertyType t_prop_type;
	if (!getthemeselectorsforprop(P_BACK_COLOR, t_type, t_part, t_state, t_prop, t_prop_type) ||
	    !MCPlatformGetControlThemePropColor(t_type, t_part, t_state, t_prop, t_back))
		t_back = MCscreen -> getwhite();

	if (MCObjectColorContrast(t_fore, t_back) >= 1.5)
		return false;

	// The button's background colour, its own or the first above it; none
	// when the first is a pattern
	for (MCObject *t_object = getstack() -> getparent(); t_object != nil && t_object != MCdispatcher; t_object = t_object -> getparent())
	{
		if (t_object -> getpindex(DI_BACK, i))
			break;
		if (t_object -> getcindex(DI_BACK, i))
		{
			MCColor t_color;
			MCPatternRef t_none = nil;
			if (t_object -> getforecolor(DI_BACK, False, False, t_color, t_none, t_x, t_y, dc_type, t_object) &&
			    t_none == nil && MCObjectColorContrast(t_fore, t_color) >= 4.5)
			{
				r_back = t_color;
				r_fore = t_fore;
				return true;
			}
			break;
		}
	}

	// The theme's words on the list, else black or white
	MCColor t_words;
	if (!getthemeselectorsforprop(P_FORE_COLOR, t_type, t_part, t_state, t_prop, t_prop_type) ||
	    !MCPlatformGetControlThemePropColor(t_type, t_part, t_state, t_prop, t_words) ||
	    MCObjectColorContrast(t_words, t_back) < 4.5)
	{
		MCColor t_black = MCscreen -> getblack();
		MCColor t_white = MCscreen -> getwhite();
		t_words = MCObjectColorContrast(t_black, t_back) >= MCObjectColorContrast(t_white, t_back) ? t_black : t_white;
	}
	r_back = t_back;
	r_fore = t_words;
	return true;
}

/* OXT-Beyond: whether black words read better on a colour than white ones
 * (the WCAG's contrast, MCObjectColorContrast): its luminance is above
 * 0.179, about the grey 118,118,118 */
static bool MCObjectColorIsLight(const MCColor &p_color)
{
	return MCObjectColorLuminance(p_color) > 0.179129;
}

/* OXT-Beyond: the object, this one or the first above it, whose colour or
 * pattern for p_di this one takes (getforecolor); nil when none has one, and
 * the appearance gives it. r_from_owner: whether that is a stack that owns
 * this object's own one, whose window is then drawn in another's colour. */
MCObject *MCObject::getcolorsource(uint2 p_di, bool &r_from_owner)
{
	r_from_owner = false;
	bool t_owner = false;
	for (MCObject *t_object = this; t_object != nil && t_object != MCdispatcher; t_object = t_object -> getparent())
	{
		uint2 i;
		if (t_object -> getcindex(p_di, i) || t_object -> getpindex(p_di, i))
		{
			r_from_owner = t_owner;
			return t_object;
		}
		if (t_object -> gettype() == CT_STACK)
			t_owner = true;
	}
	return nil;
}

/* OXT-Beyond: what an object puts under the ones that are drawn after it
 * (getbehindcolor) */
enum MCObjectUnderlay
{
	// Nothing that changes what is behind them: no more than words and thin
	// lines, as a label, a frame or a group with no fill draws, or something
	// that is under no more than half of them
	kMCObjectUnderlayNone,
	// One colour
	kMCObjectUnderlayColor,
	// Anything else: a picture, a gradient, a pattern, a shape's edge, or
	// what the theme draws
	kMCObjectUnderlayOther,
};

/* OXT-Beyond: what this group (MCGroup::draw) or card
 * (MCCard::drawbackground) fills its inside with. The frame that the theme
 * draws for a group has no fill. r_from_owner is as getbehindcolor's. */
static MCObjectUnderlay MCObjectGetInside(MCObject *p_object, MCContextType p_type, MCColor &r_color, bool *r_from_owner)
{
	uint2 i;
	Boolean t_hilite = False;
	if (p_object -> gettype() == CT_GROUP)
	{
		if (MCThemeGetCurrent() != NULL && p_object -> getstack() -> hasmenubar() &&
		    p_object -> hasname(p_object -> getstack() -> getmenubar()))
			return kMCObjectUnderlayOther;
		uint4 t_flags = p_object -> getflags();
		if (!(t_flags & F_OPAQUE))
			return kMCObjectUnderlayNone;
		if (MCThemeGetCurrent() != NULL && p_object -> getborderwidth() == DEFAULT_BORDER &&
		    !p_object -> getcindex(DI_BACK, i) && !p_object -> getpindex(DI_BACK, i) &&
		    (t_flags & F_SHOW_BORDER) && (t_flags & F_3D) &&
		    MCThemeGetCurrent() -> iswidgetsupported(WTHEME_TYPE_GROUP_FRAME))
			return kMCObjectUnderlayNone;
	}
	else
	{
		Window_mode t_mode = p_object -> getstack() -> getmode();
		t_hilite = MCThemeGetLook() == LF_WIN95 && (t_mode == WM_COMBO || t_mode == WM_OPTION);
	}

	MCPatternRef t_pattern = nil;
	int2 t_x, t_y;
	if (r_from_owner != nil)
		p_object -> getcolorsource(DI_BACK, *r_from_owner);
	if (!p_object -> getforecolor(DI_BACK, False, t_hilite, r_color, t_pattern, t_x, t_y, p_type, p_object) || t_pattern != nil)
		return kMCObjectUnderlayOther;
	return kMCObjectUnderlayColor;
}

static MCObjectUnderlay MCObjectGetUnderlays(MCObject *p_parent, MCObject *p_above, const MCRectangle &p_rect, uint4 p_area, MCContextType p_type, MCColor &r_color, bool *r_from_owner);

/* OXT-Beyond: what this control puts under p_rect, the part that shows of
 * one that is drawn after it, on a Mac. It has to be under at least p_area
 * of that: an icon or a panel that only reaches under the edge of a label
 * is not what its words are on. */
static MCObjectUnderlay MCObjectGetUnderlay(MCControl *p_control, const MCRectangle &p_rect, uint4 p_area, MCContextType p_type, MCColor &r_color, bool *r_from_owner)
{
	MCRectangle t_part = MCU_intersect_rect(p_control -> getrect(), p_rect);
	if ((uint4)t_part . width * t_part . height < p_area ||
	    !p_control -> isvisible(false) || p_control -> getopacity() == 0)
		return kMCObjectUnderlayNone;

	MCObjectUnderlay t_underlay = kMCObjectUnderlayOther;
	uint4 t_flags = p_control -> getflags();
	switch (p_control -> gettype())
	{
	case CT_FIELD:
		if (!(t_flags & F_OPAQUE))
			t_underlay = kMCObjectUnderlayNone;
		else if (p_control -> getwordsbackcolor(p_type, r_color, r_from_owner))
			t_underlay = kMCObjectUnderlayColor;
		break;
	case CT_BUTTON:
		if (getstyleint(t_flags) == F_MENU)
		{
			// A Mac fills no menu (MCButton::draw). A pulldown without a
			// border is its name only, and a tab panel's pane lets through
			// what is behind it (MCMacThemeDrawTabPane)
			uint2 t_mode = static_cast<MCButton *>(p_control) -> getmenumode();
			if (t_mode == WM_TOP_LEVEL || (t_mode == WM_PULLDOWN && !(t_flags & F_SHOW_BORDER)))
				t_underlay = kMCObjectUnderlayNone;
		}
		else if (!(t_flags & F_OPAQUE))
		{
			if (!(t_flags & F_SHOW_ICON))
				t_underlay = kMCObjectUnderlayNone;
		}
		else if (getstyleint(t_flags) != F_OVAL_BUTTON && p_control -> getwordsbackcolor(p_type, r_color, r_from_owner))
			t_underlay = kMCObjectUnderlayColor;
		break;
	case CT_GRAPHIC:
		{
			bool t_filled;
			MCPatternRef t_pattern = nil;
			int2 t_x, t_y;
			if (!static_cast<MCGraphic *>(p_control) -> getfillon(t_part, t_filled))
				break;
			if (!t_filled)
				t_underlay = kMCObjectUnderlayNone;
			else if (p_control -> getforecolor(DI_BACK, False, False, r_color, t_pattern, t_x, t_y, p_type, p_control) && t_pattern == nil)
			{
				t_underlay = kMCObjectUnderlayColor;
				if (r_from_owner != nil)
					p_control -> getcolorsource(DI_BACK, *r_from_owner);
			}
		}
		break;
	case CT_GROUP:
		t_underlay = MCObjectGetUnderlays(p_control, nil, t_part, p_area, p_type, r_color, r_from_owner);
		if (t_underlay == kMCObjectUnderlayNone)
			t_underlay = MCObjectGetInside(p_control, p_type, r_color, r_from_owner);
		break;
	default:
		break;
	}

	// It is that colour only where it lets nothing through
	if (t_underlay == kMCObjectUnderlayColor &&
	    (p_control -> getopacity() != 255 ||
	     (p_control -> getink() != GXcopy && p_control -> getink() != GXblendSrcOver) ||
	     p_control -> getbitmapeffects() != nil))
		return kMCObjectUnderlayOther;
	return t_underlay;
}

/* OXT-Beyond: what the controls of this group or card that are drawn before
 * p_above, or all of them when it is nil, put under p_rect: the last one
 * drawn that puts anything under p_area of it. */
static MCObjectUnderlay MCObjectGetUnderlays(MCObject *p_parent, MCObject *p_above, const MCRectangle &p_rect, uint4 p_area, MCContextType p_type, MCColor &r_color, bool *r_from_owner)
{
	MCObjectUnderlay t_underlay = kMCObjectUnderlayNone;
	if (p_parent -> gettype() == CT_GROUP)
	{
		MCControl *t_first = static_cast<MCGroup *>(p_parent) -> getcontrols();
		if (t_first == nil || p_above == t_first)
			return kMCObjectUnderlayNone;
		// (the one before the first is the last)
		MCControl *t_control = p_above != nil ? static_cast<MCControl *>(p_above) : t_first;
		do
		{
			t_control = t_control -> prev();
			t_underlay = MCObjectGetUnderlay(t_control, p_rect, p_area, p_type, r_color, r_from_owner);
		}
		while (t_underlay == kMCObjectUnderlayNone && t_control != t_first);
	}
	else
	{
		MCObjptr *t_first = static_cast<MCCard *>(p_parent) -> getobjptrs();
		MCObjptr *t_ptr = t_first;
		// (by its id: a card can have thousands, and this is asked of each
		// as it is drawn)
		while (t_ptr != nil && t_ptr -> getid() != p_above -> getid())
		{
			t_ptr = t_ptr -> next();
			if (t_ptr == t_first)
				return kMCObjectUnderlayOther;
		}
		while (t_underlay == kMCObjectUnderlayNone && t_ptr != t_first)
		{
			t_ptr = t_ptr -> prev();
			MCControl *t_control = t_ptr -> getref();
			if (t_control != nil)
				t_underlay = MCObjectGetUnderlay(t_control, p_rect, p_area, p_type, r_color, r_from_owner);
		}
	}
	return t_underlay;
}

/* OXT-Beyond: the colour behind this control: the inside of the first group
 * above it that fills its own, else its card's (MCObjectGetInside). False
 * when that cannot be told: a pattern, a menu bar, and anything that is not
 * on a card. Another control under this one is not seen, unless p_others
 * asks for it, which only a Mac does (MCObjectGetUnderlay): then a panel
 * under more than half of this one, a graphic or a field, say, gives its
 * colour, and it is false for a picture there. r_from_owner, if given:
 * whether the colour is one the window takes from the stack that owns its
 * own (getcolorsource). */
bool MCObject::getbehindcolor(MCContextType p_type, MCColor &r_back, bool *r_from_owner, bool p_others)
{
	MCRectangle t_rect = rect;
	MCObject *t_object = this;
	for (MCObject *t_parent = parent; t_parent != nil; t_parent = t_parent -> getparent())
	{
		if (t_parent -> gettype() != CT_GROUP && t_parent -> gettype() != CT_CARD)
			return false;

		MCObjectUnderlay t_underlay = kMCObjectUnderlayNone;
		if (p_others)
		{
			// (a group shows only what is inside it)
			if (t_parent -> gettype() == CT_GROUP)
				t_rect = MCU_intersect_rect(t_rect, t_parent -> getrect());
			t_underlay = MCObjectGetUnderlays(t_parent, t_object, t_rect, (uint4)t_rect . width * t_rect . height / 2 + 1, p_type, r_back, r_from_owner);
		}
		if (t_underlay == kMCObjectUnderlayNone)
			t_underlay = MCObjectGetInside(t_parent, p_type, r_back, r_from_owner);
		if (t_underlay != kMCObjectUnderlayNone)
			return t_underlay == kMCObjectUnderlayColor;

		t_object = t_parent;
	}
	return false;
}

/* OXT-Beyond: the colour that the words of this field or button are drawn
 * on, as the engine fills what is under them: its own inside when it fills
 * that (as MCField::drawrect and MCButton::draw do, with the colour they
 * ask for), else what is behind it (getbehindcolor). False when that cannot
 * be told: there, a pattern, the face the theme draws for a push button
 * with no colour of its own (the web's aside: getwebthemeface), and a
 * button's fill reversed to its hilite colour. A Mac fills no menu, so one
 * whose face it does not draw either (getmacface) is on what is behind it.
 * r_from_owner and p_others are as getbehindcolor's. */
bool MCObject::getwordsbackcolor(MCContextType p_type, MCColor &r_back, bool *r_from_owner, bool p_others)
{
	MCPatternRef t_pattern = nil;
	int2 t_x, t_y;
	uint2 i;

	if (r_from_owner != nil)
		*r_from_owner = false;

	bool t_fills = (flags & F_OPAQUE) != 0;
#if defined(_MACOSX) && !defined(_SERVER)
	// (as MCButton::draw skips the fill of one)
	if (gettype() == CT_BUTTON && getstyleint(flags) == F_MENU && MCThemeGetCurrent() != NULL)
		t_fills = false;
#endif
	if (t_fills)
	{
		if (gettype() == CT_FIELD)
		{
			Boolean t_hilite = (flags & F_SHOW_BORDER) && (!(flags & F_F_AUTO_ARM) || MCThemeGetLook() == LF_WIN95);
			// (with its border it is the theme's field colour, whatever
			// is above it)
			if (r_from_owner != nil && !t_hilite)
				getcolorsource(DI_BACK, *r_from_owner);
			return getforecolor(DI_BACK, False, t_hilite, r_back, t_pattern, t_x, t_y, p_type, this) && t_pattern == nil;
		}
		if (gettype() == CT_BUTTON)
		{
			// As MCButton::draw fills it (buttondraw.cpp, t_fill_rev and
			// t_fill_hilite there). A push button with no colour of its
			// own is the theme's face. A fill reversed to the hilite colour
			// (a button hilited or armed, a check box with an icon) keeps
			// the words it has: in Windows' dark mode the theme's hilite is
			// its accent, which is light by MCObjectColorIsLight, and a
			// stack with no colours at all must not change. A check box or
			// a radio button without an icon is not reversed when hilited,
			// so it keeps its words checked or not
			if (standardbtn() && !getcindex(DI_BACK, i) && !getpindex(DI_BACK, i))
				return false;
			uint2 t_style = getstyleint(flags);
			bool t_indicator = t_style == F_CHECK || t_style == F_RADIO;
			bool t_loff = (flags & F_3D) && MCThemeGetLook() == LF_WIN95 && (state & CS_HILITED) &&
			              (t_style == F_STANDARD || (t_indicator && (flags & F_SHOW_ICON)));
			bool t_white = MCThemeGetLook() != LF_MOTIF && (flags & F_AUTO_ARM) && (state & CS_ARMED) && !(flags & F_SHOW_BORDER);
			bool t_fill_rev = ((((state & CS_HILITED) && (flags & F_HILITE_FILL)) ||
			                    ((state & CS_ARMED) && (flags & F_ARM_FILL)) ||
			                    ((state & CS_ARMED) && !(flags & F_SHOW_BORDER) && MCThemeGetLook() != LF_MOTIF)) &&
			                   !t_loff && ((flags & F_SHOW_ICON) || !t_indicator)) ||
			                  (t_white && (state & CS_KFOCUSED) && !(state & CS_SUBMENU));
			if (t_fill_rev)
				return false;
			bool t_fill_hilite = t_white || ((state & CS_ARMED) && !(flags & F_SHOW_BORDER));
			if (!t_fill_hilite && static_cast<MCButton *>(this) -> getwebthemeface(p_type, r_back))
				return true;
			if (r_from_owner != nil && !t_fill_hilite)
				getcolorsource(DI_BACK, *r_from_owner);
			return getforecolor(DI_BACK, False, t_fill_hilite, r_back, t_pattern, t_x, t_y, p_type, this) && t_pattern == nil;
		}
		return false;
	}

	return getbehindcolor(p_type, r_back, r_from_owner, p_others);
}

/* OXT-Beyond: on a Mac, black or white for the words of this field or button
 * where they could not be read because its window takes a colour from the
 * stack that owns its own (getforecolor):
 *
 * - on a face that the Mac draws itself (getmacface), which nobody chose:
 *   with white words on blue in a program, the Cancel button of its answer
 *   dialog would be white on white.
 * - where the window takes only one of the two, the words' colour or the one
 *   under them, and the other is the appearance's or its own: black words on
 *   the near black of a program whose words each have a colour, white words
 *   on the white of one whose cards do. A window that takes both looks as the
 *   stack they come from.
 *
 * So they can still be read where a Mac did not give the window that colour
 * before (up to 0.2.10). Every other window, a program's own main stack
 * first, is drawn as it always was, but for the grey name of a disabled
 * button (below) and for white names in the dark appearance (getlegacywords),
 * and so is a control with a colour of its own.
 *
 * The words' colour is the one they inherit, which gives way where it cannot
 * be read at all (a contrast under 1.5, as in getmenulistcolors); or with
 * p_theme_words the appearance's, under the 3 that the WCAG asks of large
 * words. In the dark appearance a button's dark words give way on any dark
 * colour that is not the owner's too: they were chosen for a light window,
 * and up to 0.2.10 that button had the appearance's white ones. Selected
 * words in a field (p_di is DI_PSEUDO_TEXT_COLOR_SEL_FORE), which on a Mac
 * keep the colour they have, are drawn as the others are where those give
 * way, if that reads better on the selection's colour. And a disabled one's
 * words, which are grey whatever colour it has or inherits (that grey, or
 * the theme's, is p_theme_words), give way to a grey between black or white
 * and the owner's colour where they can hardly be told from it (under 2: the
 * dark appearance's own are 2.1 on its opaque buttons). On a face that the
 * Mac draws they do in every window: in the light appearance that is a half
 * of a stack's dark colour, where the grey was 1.0 on 14,17,32.
 *
 * Words on a picture, or on anything else whose colour cannot be told
 * (getbehindcolor), are left as they are, and so are a menu's items and
 * lists, which are drawn as menus. False wherever nothing changes, and off
 * the Mac: Windows and Linux draw all of these as LiveCode Community did. */
bool MCObject::getreadablewords(uint2 p_di, MCContextType p_type, const MCColor *p_theme_words, MCColor &r_words)
{
#if defined(_MACOSX) && !defined(_SERVER)
	bool t_selected = p_di == DI_PSEUDO_TEXT_COLOR_SEL_FORE;
	if (p_di != DI_FORE && p_di != DI_PSEUDO_TEXT_COLOR && p_di != DI_PSEUDO_BUTTON_TEXT && !t_selected)
		return false;
	if (gettype() == CT_FIELD)
	{
		// (the field of a combo box is one like any other here: its inside
		// is the theme's field colour)
		if (getstate(CS_MENUFIELD) || !parent.IsValid())
			return false;
	}
	else if (gettype() != CT_BUTTON || static_cast<MCButton *>(this) -> getmenucontrol() != MENUCONTROL_NONE)
		return false;

	bool t_words_from_owner, t_fill_from_owner;
	MCObject *t_source = getcolorsource(DI_FORE, t_words_from_owner);
	getstack() -> getcolorsource(DI_BACK, t_fill_from_owner);
	bool t_disabled = (flags & F_DISABLED) != 0;
	if (t_disabled)
		t_words_from_owner = false;
	if (!t_words_from_owner && !t_fill_from_owner && !(t_disabled && gettype() == CT_BUTTON))
		return false;

	MCColor t_words;
	if (p_theme_words != nil)
		t_words = *p_theme_words;
	else
	{
		uint2 i;
		if (t_source == nil || !t_source -> getcindex(DI_FORE, i))
			return false;
		t_words = t_source -> getcolors()[i];
	}

	MCColor t_back;
	bool t_back_from_owner = false;
	if (gettype() == CT_BUTTON && static_cast<MCButton *>(this) -> getmacface(p_type, t_back, t_back_from_owner))
	{
		if (!t_words_from_owner && !t_back_from_owner && !t_disabled)
			return false;
	}
	else
	{
		// (a paragraph's or a text run's own colour, as in getlegacywords)
		const MCColor *t_words_back = nil;
		if (gettype() == CT_FIELD)
			t_words_back = static_cast<MCField *>(this) -> getwordsback();
		if (t_words_back != nil)
			t_back = *t_words_back;
		else if (!getwordsbackcolor(p_type, t_back, &t_back_from_owner, true))
			return false;

		if (t_words_from_owner == t_back_from_owner)
			return false;
	}

	bool t_light = MCObjectColorIsLight(t_back);
	if (MCObjectColorContrast(t_words, t_back) >= (t_disabled ? 2.0 : p_theme_words != nil ? 3.0 : 1.5))
	{
		extern bool MCPlatformGetSystemAppearanceIsDark(void);
		if (p_theme_words != nil || gettype() != CT_BUTTON || t_back_from_owner ||
		    t_light || MCObjectColorIsLight(t_words) ||
		    p_type == CONTEXT_TYPE_PRINTER || !MCPlatformGetSystemAppearanceIsDark())
			return false;
	}
	r_words = t_light ? MCscreen -> getblack() : MCscreen -> getwhite();

	if (t_disabled)
	{
		r_words . red = (r_words . red + t_back . red) / 2;
		r_words . green = (r_words . green + t_back . green) / 2;
		r_words . blue = (r_words . blue + t_back . blue) / 2;
	}
	if (t_selected)
	{
		MCColor t_selection;
		MCPatternRef t_pattern = nil;
		int2 t_x, t_y;
		if (!getforecolor(DI_PSEUDO_TEXT_BACKGROUND_SEL, False, True, t_selection, t_pattern, t_x, t_y, p_type, this) || t_pattern != nil)
			return false;
		return MCObjectColorContrast(r_words, t_selection) > MCObjectColorContrast(t_words, t_selection);
	}
	return true;
#else
	return false;
#endif
}

/* OXT-Beyond: in the dark appearance (Windows' "app mode", the Mac's, a
 * dark GTK theme on Linux, a dark browser on the web), the words of a
 * control with no colour of their own are the appearance's: white. A stack
 * made before there was one sets the backgroundColor of a field, a button,
 * a group or a card to a light colour and leaves its words to the engine,
 * which drew them black in LiveCode
 * Community: in the dark appearance they were white on that colour, and
 * could not be read (a field with a white background of its own showed
 * white words on white: seth's Windows PC in dark mode, 2026-11-21, the
 * xTalk Suite's xlsxt and pdfxt demos, whose UI kit gave its fields a
 * white background and no text colour; measured there with 0.2.8-dp.1, and
 * the effective foregroundColor of such a field was 255,255,255).
 *
 * So the words of a field or a button that take the theme's colour
 * (nothing from the control up to its stack has a foregroundColor or a
 * foregroundPattern) are drawn black, as LiveCode Community drew them,
 * when in the dark appearance that colour is light and the colour they are
 * drawn on is light too (light: black reads on it better than white,
 * MCObjectColorIsLight). What they are drawn on is a paragraph's or a text
 * run's own backgroundColor while those words are drawn or read
 * (MCField::getwordsback: a field with a white background of its own
 * keeps white words on a dark line or run of its text), else what the
 * control, the group under it or its card fills (getwordsbackcolor).
 *
 * x_words is the colour the theme gave; it is left as it is everywhere
 * else: in the light appearance, on a dark colour (one of the stack's own,
 * or the appearance's), on a colour that cannot be told, for words with a
 * colour of their own or one inherited, for selected or disabled words
 * (their colours are found before the theme's), and for a menu (an option
 * menu, a pulldown, a combo box, a tab panel, a menu's item and the list a
 * menu shows: getmenulistcolors), which the theme draws in colours of its
 * own.
 *
 * On a Mac what a name is on is known (MCButton::getmacface): in the dark
 * appearance the face of a push button, an option menu or a pulldown is a
 * little white over what is behind it, so on a light colour it is lighter
 * still, and up to 0.2.10 the name was white on that. A pulldown with no
 * face, as one with no border, has its name on what is behind it. There the
 * name is black where white is hard to read: under the 3 that the WCAG asks
 * of large words, which for a face is from about the colour of a stack on
 * that its labels are black too. What is behind is the panel that the
 * button is on, if it is on one, and a name stays white where that is a
 * picture (getbehindcolor).
 *
 * A control with no background colour or pattern from itself up to
 * its stack, and none under its words, keeps them before any theme is
 * asked, so a stack that sets no colour at all is drawn in the dark
 * appearance's colours, as before, whatever the theme's own backgrounds
 * are. (A window that takes that background from the stack that owns its
 * own keeps its words readable on a Mac in more places, and in the light
 * appearance too: getreadablewords.) Called by getforecolor where the theme
 * or the engine gives a control's words their colour, and by GetColor for
 * the effective foregroundColor, which then reads the colour the words are
 * drawn in (for a chunk of a field's text, MCBlock::GetEffectiveForeColor). */
void MCObject::getlegacywords(uint2 p_di, MCContextType p_type, MCColor &x_words)
{
	if (p_di != DI_FORE && p_di != DI_PSEUDO_TEXT_COLOR && p_di != DI_PSEUDO_BUTTON_TEXT)
		return;

	// (in either appearance, in a window that takes the colour under them
	// from the stack that owns its own, on a Mac)
	MCColor t_readable_words;
	if (getreadablewords(p_di, p_type, &x_words, t_readable_words))
	{
		x_words = t_readable_words;
		return;
	}

	MCButton *t_button = nil;
	bool t_menu = false;
	if (gettype() == CT_FIELD)
	{
		if (getstate(CS_MENUFIELD) || !parent.IsValid() || parent -> gettype() == CT_BUTTON)
			return;
	}
	else if (gettype() == CT_BUTTON)
	{
		t_button = static_cast<MCButton *>(this);
		if (t_button -> getmenucontrol() != MENUCONTROL_NONE)
			return;
		// (what a menu's name is on is known on a Mac only)
		t_menu = getstyleint(flags) == F_MENU;
		if (t_menu && !IsMacLFAM())
			return;
	}
	else
		return;

	// Dark words: the light appearance's, or a theme's that reads on a
	// light colour already
	if (!MCObjectColorIsLight(x_words))
		return;

	// What the words are on: a paragraph's or a text run's own colour while
	// those words are drawn or read (MCField::getwordsback), or the face that
	// a Mac draws under a button's name (getmacface), else what the control,
	// the group under it or its card fills (getwordsbackcolor)
	MCColor t_back;
	bool t_face_from_owner;
	const MCColor *t_words_back = nil;
	if (gettype() == CT_FIELD)
		t_words_back = static_cast<MCField *>(this) -> getwordsback();
	if (t_words_back != nil)
		t_back = *t_words_back;
	else if (t_button != nil &&
	         (t_button -> getmacface(p_type, t_back, t_face_from_owner) ||
	          (t_menu && t_button -> getmenumode() == WM_PULLDOWN && getwordsbackcolor(p_type, t_back, nil, true))))
	{
		// (the name of a disabled one is grey, and a combo box's is in its
		// field)
		if ((flags & F_DISABLED) || (t_menu && t_button -> getmenumode() == WM_COMBO) ||
		    MCObjectColorContrast(x_words, t_back) >= 3.0)
			return;
	}
	else if (t_menu)
		return;
	else
	{
		// A stack that sets no background colour or pattern from the
		// control up keeps the appearance's colours, whatever its theme's
		// backgrounds are, and no theme is asked for them (the chain
		// getforecolor inherits along, or more of it)
		bool t_own_back = false;
		for (MCObject *t_object = this; t_object != nil && t_object != MCdispatcher; t_object = t_object -> getparent())
		{
			uint2 t_index;
			if (t_object -> getcindex(DI_BACK, t_index) || t_object -> getpindex(DI_BACK, t_index))
			{
				t_own_back = true;
				break;
			}
		}
		if (!t_own_back)
			return;

		// (in a window that takes that colour from the stack that owns its
		// own, on a Mac, a panel that is under the words is what they are on:
		// up to 0.2.10 they were white there, which reads on a dark one)
		bool t_others = false;
#if defined(_MACOSX) && !defined(_SERVER)
		getstack() -> getcolorsource(DI_BACK, t_others);
#endif
		if (!getwordsbackcolor(p_type, t_back, nil, t_others))
			return;
	}
	if (!MCObjectColorIsLight(t_back))
		return;

	MCSystemAppearance t_appearance;
	MCscreen -> getsystemappearance(t_appearance);
#if defined(TARGET_PLATFORM_LINUX)
	// On Linux the words are the GTK theme's, and a dark theme's are light
	// whether or not a script has the systemAppearance follow the desktop
	// (the useDesktopAppearance, false by default): there a theme whose
	// windows are dark is a dark appearance too. Up to 0.2.10 the words of
	// an old stack stayed white on its light colours on such a desktop
	MCColor t_window;
	if (MCPlatformGetControlThemePropColor(kMCPlatformControlTypeWindow, kMCPlatformControlPartNone, kMCPlatformControlStateNormal, kMCPlatformThemePropertyBackgroundColor, t_window) &&
	    !MCObjectColorIsLight(t_window))
		t_appearance = kMCSystemAppearanceDark;
#endif
	if (t_appearance != kMCSystemAppearanceDark)
		return;

	x_words = MCscreen -> getblack();
}

Boolean MCObject::getforecolor(uint2 p_di, Boolean rev, Boolean hilite,
                               MCColor &c, MCPatternRef &r_pattern,
                               int2 &x, int2 &y, MCContextType dc_type,
                               MCObject *o, bool selected, bool past_patterns)
{
    // OXT-Beyond: an option menu's or a combo box's list whose words could
    // not be read on it (getmenulistcolors). The fill and the words only:
    // a selected line's colours are the theme's, as before
    if ((p_di == DI_BACK || p_di == DI_FORE || p_di == DI_PSEUDO_TEXT_COLOR) &&
        gettype() == CT_FIELD && getstate(CS_MENUFIELD))
    {
        MCColor t_back, t_fore;
        if (getmenulistcolors(dc_type, t_back, t_fore))
        {
            c = p_di == DI_BACK ? t_back : t_fore;
            return True;
        }
    }

    uint2 di;
    switch (p_di)
    {
        case DI_PSEUDO_TEXT_COLOR:
        case DI_PSEUDO_TEXT_COLOR_SEL_FORE:
        case DI_PSEUDO_BUTTON_TEXT:
            di = DI_FORE;
            break;
            
        case DI_PSEUDO_TEXT_BACKGROUND:
        case DI_PSEUDO_TEXT_COLOR_SEL_BACK:
        case DI_PSEUDO_BUTTON_TEXT_SEL:
            di = DI_BACK;
            break;
            
        case DI_PSEUDO_TEXT_BACKGROUND_SEL:
            di = DI_HILITE;
            break;
        
        default:
            di = p_di;
            break;
    }
    
    uint2 i;
    Boolean hasindex = getcindex(di, i);
    // MM-2013-08-28: [[ RefactorGraphics ]] We now pack alpha values into pixels meaning checking against MAXUNIT4 means white will always be ignored. Not sure why this check was here previously.
    if (hasindex) // && colors[i].pixel != MAXUINT4)
    {
        c = colors[i];
        return True;
    }
    else if (!past_patterns && getpindex(di, i))
    {
        r_pattern = patterns[i].pattern;

        if (gettype() == CT_STACK)
            x = y = 0;
        else
        {
            x = rect.x;
            y = rect.y;
        }
        return False;
    }
    else
    {
        if (di == DI_FORE && flags & F_DISABLED)
        {
            c = MCscreen->getgray();
            // OXT-Beyond: or, on a Mac, one that can be told from a colour
            // which the window takes from the stack that owns its own
            MCColor t_gray;
            if (o == this && !selected && getreadablewords(p_di, dc_type, &c, t_gray))
                c = t_gray;
            return True;
        }
        // OXT-Beyond: on a Mac, black or white in place of an inherited
        // colour that cannot be read, in a window that takes a colour from
        // the stack that owns its own (getreadablewords)
        if (o == this && (!selected || p_di == DI_PSEUDO_TEXT_COLOR_SEL_FORE) &&
            getreadablewords(p_di, dc_type, nil, c))
            return True;
        if (MCThemeGetLook() != LF_MOTIF && hilite && flags & F_OPAQUE
                && !(flags & F_DISABLED))
        {
            if (p_di == DI_BACK)
            {
                // Use the themed colours and ignore inheritance. We do
                // this so that controls always have the appropriate
                // background colour (particularly fields).
                MCPlatformControlType t_control_type;
                MCPlatformControlPart t_control_part;
                MCPlatformControlState t_control_state;
                MCPlatformThemeProperty t_theme_prop;
                MCPlatformThemePropertyType t_theme_prop_type;
                if (o->getthemeselectorsforprop(P_BACK_COLOR, t_control_type, t_control_part, t_control_state, t_theme_prop, t_theme_prop_type))
                {
                    if (selected)
                        t_control_state |= kMCPlatformControlStateSelected;
                    
                    if (MCPlatformGetControlThemePropColor(t_control_type, t_control_part, t_control_state, t_theme_prop, c))
                        return True;
                }
#if defined(_MACOSX) /* OXT-TOM: macOS */
                
                // tperry 7-12-2025 -- Check dark mode before falling back to white
                // This fixes ComboBox menu background in dark mode
#ifndef _SERVER
                bool t_use_dark_mode_here = false;
                extern bool MCPlatformGetSystemAppearanceIsDark(void);
                if (dc_type != CONTEXT_TYPE_PRINTER)
                    t_use_dark_mode_here = MCPlatformGetSystemAppearanceIsDark();
                
                if (t_use_dark_mode_here)
                {
                    // Use dark background for menu windows in dark mode
                    c.red = 0x3d3d;
                    c.green = 0x3d3d;
                    c.blue = 0x3d3d;
                }
                else
#endif
                {
                    // No themed colour available; fall back to white
                    c = MCscreen->getwhite();
                }
#else /* OXT-TOM: Windows */
                
                // No themed colour available; fall back to white
                c = MCscreen->getwhite();
#endif /* OXT-TOM */
            }
            else
            {
                // OXT-Beyond: a pattern of the stack, card or group is not
                // drawn here, and sets no colour (what was in c before was
                // taken): the colour is the one that there is without it
                parent->getforecolor(p_di, rev, hilite, c, r_pattern, x, y, dc_type, o, selected, true);
            }
            return True;
#if defined(_MACOSX) /* OXT-TOM: macOS */
        }
        //-- tperry 11th October 2025
        // Don't recurse to parent if parent is MCdispatcher (stacks need to use default colors)
        // OXT-Beyond: and a stack with none of its own is drawn in the
        // colours of the stack that owns it, as in LiveCode Community and
        // here on Windows and Linux: a substack in its main stack's, any
        // other main stack in the first one's (in a standalone the
        // program's own, which an answer dialog takes them from). OpenXTalk
        // Lite's dark mode code stopped at every stack, but only here: a
        // field's words and its selected lines' colour come through the
        // branch above, which did not, so on a Mac an answer dialog of a
        // program with white words on blue had white words on white. The
        // stack a menu or a combo box shows its list in is owned by its
        // button, and still takes the appearance's (MCStack::createmenu)
        if (parent && parent != MCdispatcher && (gettype() != CT_STACK || parent -> gettype() == CT_STACK))
#else /* OXT-TOM: Windows */
        }
        if (parent && parent != MCdispatcher)
#endif /* OXT-TOM */
            return parent->getforecolor(p_di, rev, hilite, c, r_pattern, x, y, dc_type, o, selected, past_patterns);
    }
#if defined(_MACOSX) /* OXT-TOM: macOS */

	//-- tperry 11th October 2025
	// Apply dark mode colors for unset properties (desktop only)
	// Check this BEFORE theme colors so dark mode overrides theme defaults
#ifndef _SERVER
	bool t_use_dark_mode = false;
	extern bool MCPlatformGetSystemAppearanceIsDark(void);
	if (dc_type != CONTEXT_TYPE_PRINTER)
		t_use_dark_mode = MCPlatformGetSystemAppearanceIsDark();
#endif

#else /* OXT-TOM: Windows */

#endif /* OXT-TOM */
#if defined(_MACOSX) /* OXT-TOM: macOS */
    // Try to get the colour from the system theme rather than these hard-coded values
    // (but only if not in dark mode for background/foreground colors)
#else /* OXT-TOM: Windows */
    // Try to get the colour from the system theme rather than these hard-coded values
#endif /* OXT-TOM */
    MCPlatformControlType t_control_type;
    MCPlatformControlPart t_control_part;
    MCPlatformControlState t_control_state;
    MCPlatformThemeProperty t_theme_prop;
    MCPlatformThemePropertyType t_theme_prop_type;
    Properties which;
    switch (p_di)
    {
        case DI_TOP:
            which = P_TOP_COLOR;
            break;
            
        case DI_BOTTOM:
            which = P_BOTTOM_COLOR;
            break;
            
        case DI_PSEUDO_TEXT_COLOR_SEL_FORE:
        case DI_PSEUDO_TEXT_COLOR_SEL_BACK:
        case DI_PSEUDO_BUTTON_TEXT_SEL:
            selected = true;
            /* FALLTHROUGH */
            
        case DI_FORE:
        case DI_PSEUDO_TEXT_COLOR:
        case DI_PSEUDO_BUTTON_TEXT:
            which = P_FORE_COLOR;
            break;
            
        case DI_BACK:
        case DI_PSEUDO_TEXT_BACKGROUND:
            which = P_BACK_COLOR;
            break;
            
        case DI_HILITE:
        case DI_PSEUDO_TEXT_BACKGROUND_SEL:
            which = P_HILITE_COLOR;
            break;
            
        case DI_FOCUS:
            which = P_FOCUS_COLOR;
            break;
            
        case DI_BORDER:
            which = P_BORDER_COLOR;
            break;
            
        case DI_SHADOW:
            which = P_SHADOW_COLOR;
            break;
        default:
            MCUnreachableReturn(False);
#if defined(_MACOSX) /* OXT-TOM: macOS */
    }
    
#ifndef _SERVER
    // Skip theme colors for BACK/FORE in dark mode - use our dark mode colors instead
    // EXCEPT for menu buttons which should always use native theme rendering
    bool t_skip_theme = t_use_dark_mode && (which == P_BACK_COLOR || which == P_FORE_COLOR);
    if (t_skip_theme && o->gettype() == CT_BUTTON)
    {
        MCButton *t_button = (MCButton *)o;
        uint4 t_flags = t_button->getflags();
        uint2 t_style = getstyleint(t_flags);
        // Menu buttons should NOT skip theme - they need native rendering
        if (t_style == F_MENU)
            t_skip_theme = false;
    }
    // OXT-Beyond: nor a stack or card: drawn in the Mac's own window and
    // text colours, as the appearance shows them now, the ones the
    // effective backgroundColor and foregroundColor read (seth's choice 1A
    // of 2026-10-31); before, a fixed 61,61,61 and white that a script
    // could not read (bwmilby, openxtalk.org p=25665, p=25668). The
    // legacy theme has no window colour, so it keeps 61,61,61 (below)
    if (t_skip_theme && (o->gettype() == CT_STACK || o->gettype() == CT_CARD))
        t_skip_theme = false;
    // OXT-Beyond: nor what fills a field. With its border a field takes the
    // theme's field colour (above); without one (or disabled, or an autoArm
    // one) it inherits its colour, and where nothing above it has one either
    // it takes the theme's too, in LiveCode Community and here in the light
    // appearance. In the dark it was filled with a fixed 61,61,61, so a
    // field changed colour as its showBorder was turned off (neville,
    // openxtalk.org p=27935). The list a combo box shows is drawn as a menu
    // and keeps 61,61,61 (MCStack::createmenu)
    if (t_skip_theme && which == P_BACK_COLOR && o->gettype() == CT_FIELD && !o->getstate(CS_MENUFIELD))
        t_skip_theme = false;
    if (!t_skip_theme &&
#else
    if (
#endif
        o->getthemeselectorsforprop(which, t_control_type, t_control_part, t_control_state, t_theme_prop, t_theme_prop_type))
#else /* OXT-TOM: Windows */
    }
    if (o->getthemeselectorsforprop(which, t_control_type, t_control_part, t_control_state, t_theme_prop, t_theme_prop_type))
#endif /* OXT-TOM */
    {
        if (selected)
            t_control_state |= kMCPlatformControlStateSelected;
#if defined(_MACOSX) && !defined(_SERVER)
        // OXT-Beyond: a stack or card printed takes the light appearance's
        // colours, as the dark ones above leave the printer out. So do the
        // words of the chosen tab, as the tab is light on paper
        if (dc_type == CONTEXT_TYPE_PRINTER &&
            (o->gettype() == CT_STACK || o->gettype() == CT_CARD ||
             (p_di == DI_PSEUDO_BUTTON_TEXT_SEL && o->gettype() == CT_BUTTON && static_cast<MCButton *>(o)->getmenumode() == WM_TOP_LEVEL)))
            t_control_state |= kMCPlatformControlStateLightAppearance;
#endif

        if (MCPlatformGetControlThemePropColor(t_control_type, t_control_part, t_control_state, t_theme_prop, c))
        {
            // OXT-Beyond: the words of an old stack's field or button, on a
            // light colour in the dark appearance (getlegacywords)
            if (which == P_FORE_COLOR && !selected && !rev)
                o -> getlegacywords(p_di, dc_type, c);
            return True;
        }
#if defined(_MACOSX) /* OXT-TOM: macOS */
    }

#else /* OXT-TOM: Windows */
    }
    
#endif /* OXT-TOM */
	switch (di)
	{

	case DI_TOP:
		rev = !rev;
	case DI_BOTTOM:
	case DI_FORE:
		if (rev)
			c = MCscreen->getwhite();
#if defined(_MACOSX) /* OXT-TOM: macOS */
		else
		{
#ifndef _SERVER
			// Dark mode: use white foreground for unset foreColor
			if (t_use_dark_mode)
				c = MCscreen->getwhite();
			else
#endif
				c = MCscreen->getblack();
		}
#else /* OXT-TOM: Windows */
		else
			c = MCscreen->getblack();
#endif /* OXT-TOM */
		break;
#if defined(_MACOSX) /* OXT-TOM: macOS */
	case DI_BACK:
#ifndef _SERVER
		// Dark mode: use appropriate background for unset backColor
		if (t_use_dark_mode)
		{
			// Buttons get a dark background (rgb 86,84,93) in dark mode
			// Note: Menu buttons won't reach here - they use theme colors (handled above)
			if (o->gettype() == CT_BUTTON)
			{
				// Standard/rectangle/check/radio buttons use dark gray background
				// rgb(86, 84, 93) = 0x56, 0x54, 0x5D
				// Convert to 16-bit: multiply by 257 (0x101)
				c.red = 0x5656;
				c.green = 0x5454;
				c.blue = 0x5D5D;
			}
			else
			{
				// Stacks and other objects use darker gray
				c.red = 0x3d3d;
				c.green = 0x3d3d;
				c.blue = 0x3d3d;
			}
		}
		else
#endif
		{
#ifndef _SERVER
			// Light mode: buttons get white background, others use default
			if (o->gettype() == CT_BUTTON)
			{
				c = MCscreen->getwhite();
			}
			else
			{
#endif
#else /* OXT-TOM: Windows */
	case DI_BACK:
#endif /* OXT-TOM */
#if defined(_MACOSX) /* OXT-TOM: macOS */
#ifdef _MAC_DESKTOP
				if (IsMacLFAM() && dc_type != CONTEXT_TYPE_PRINTER)
				{
					extern bool MCMacThemeGetBackgroundPattern(Window_mode p_mode, bool p_active, MCPatternRef &r_pattern);
					x = 0;
					y = 0;
					
					if (MCMacThemeGetBackgroundPattern(o -> getstack() -> getmode(), True, r_pattern))
						return False;
				}
#endif
				c = MCscreen->getbg();
#ifndef _SERVER
			}
#endif
		}
#else /* OXT-TOM: Windows */
#ifdef _MAC_DESKTOP
		if (IsMacLFAM() && dc_type != CONTEXT_TYPE_PRINTER)
		{
			extern bool MCMacThemeGetBackgroundPattern(Window_mode p_mode, bool p_active, MCPatternRef &r_pattern);
			x = 0;
			y = 0;
			
			if (MCMacThemeGetBackgroundPattern(o -> getstack() -> getmode(), True, r_pattern))
				return False;
		}
#endif
		c = MCscreen->getbg();
#endif /* OXT-TOM */
		break;
	case DI_HILITE:
		c = o->gettype() == CT_BUTTON ? MCInterfaceSystemColorSettings() . accent_color : MCInterfaceSystemColorSettings() . hilite_color;
		break;
	case DI_FOCUS:
		{
			MCColor *syscolors = MCscreen->getaccentcolors();
			if (syscolors != NULL)
				c = syscolors[3];
			else
				c = MCInterfaceSystemColorSettings() . accent_color;
		}
		break;
	default:
		c = MCscreen->getblack();
		break;
	}
	// OXT-Beyond: as above, where no theme gave the words their colour (the
	// Mac's dark appearance gives white here)
	if (di == DI_FORE && !rev && !selected)
		o -> getlegacywords(p_di, dc_type, c);
	return True;
}

void MCObject::setforeground(MCDC *dc, uint2 di, Boolean rev, Boolean hilite, bool selected)
{
	uint2 idi = di;
	if (rev)
	{
		switch (idi)
		{
		case DI_TOP:
			idi = DI_BOTTOM;
			break;
		case DI_BOTTOM:
			idi = DI_TOP;
			break;
		case DI_BACK:
        case DI_PSEUDO_BUTTON_TEXT_SEL:
			idi = DI_HILITE;
			break;
		default:
			break;
		}
		rev = False;
	}

	MCColor color;
	MCPatternRef t_pattern = nil;
	int2 x, y;
	if (getforecolor(idi, rev, hilite, color, t_pattern, x, y, dc -> gettype(), this, selected))
	{
		MCColor fcolor;
		if (dc->getdepth() == 1 && di != DI_BACK
		        && getforecolor((state & CS_HILITED && flags & F_OPAQUE)
		                        ? DI_HILITE : DI_BACK, False, False, fcolor,
		                        t_pattern, x, y, dc -> gettype(), this)
		        && MCColorGetPixel(color) == MCColorGetPixel(fcolor))
			MCColorSetPixel(color, ~MCColorGetPixel(color));
		dc->setforeground(color);
		dc->setfillstyle(FillSolid, nil, 0, 0);
	}
	else if (t_pattern == nil)
		dc->setfillstyle(FillStippled, nil, 0, 0);
	else
	{
		// MW-2011-09-22: [[ Layers ]] Check to see if the object is on a dynamic
		//   layer. If it is we use the object's origin; rather than the inherited
		//   one.
		MCObject *t_parent;
		t_parent = this;
		while(t_parent -> gettype() >= CT_GROUP)
		{
			// We use the layermode hint rather than the effective setting, as this
			// gives greater consistency of output.
			if (((MCControl *)t_parent) -> layer_getmodehint() != kMCLayerModeHintStatic)
			{
				x = rect . x;
				y = rect . y;
				break;
			}

			t_parent = t_parent -> getparent();
		}

		dc->setfillstyle(FillTiled, t_pattern, x, y);
	}
}

Boolean MCObject::setpattern(uint2 newpixmap, MCStringRef data)
{
	uint2 i;
	bool t_isopened;
	t_isopened = (opened != 0) || (gettype() == CT_STACK && static_cast<MCStack*>(this)->getextendedstate(ECS_ISEXTRAOPENED));
	if (MCStringIsEmpty(data))
	{
		if (getpindex(newpixmap, i))
		{
			if (t_isopened)
				MCPatternFree(patterns[i].pattern);
			destroypindex(newpixmap, i);
		}
	}
	else
	{
		uint4 newid;
		if (!MCU_stoui4(data, newid))
		{
			MCeerror->add
			(EE_OBJECT_PIXMAPNAN, 0, 0, data);
			return False;
		}
		if (!getpindex(newpixmap, i))
			i = createpindex(newpixmap);
		else
			if (t_isopened)
				MCPatternFree(patterns[i].pattern);
		if (newid < PI_PATTERNS)
			newid += PI_PATTERNS;
		patterns[i].id = newid;
		if (t_isopened)
			patterns[i].pattern = MCPatternAllocate(patterns[i].id, this);
		if (getcindex(newpixmap, i))
			destroycindex(newpixmap, i);
		}
	return True;
}

Boolean MCObject::setpatterns(MCStringRef data)
{
	uint2 p;
	uindex_t t_start_pos, t_end_pos;
    t_start_pos = 0;
    t_end_pos = t_start_pos;
	for (p = P_FORE_PATTERN ; p <= P_FOCUS_PATTERN ; p++)
	{
		MCAutoStringRef t_substring;
        if (!MCStringFirstIndexOfChar(data, '\n', t_start_pos, kMCCompareExact, t_end_pos))
            MCStringCopySubstring(data, MCRangeMakeMinMax(t_start_pos, MCStringGetLength(data)), &t_substring);
        else
        {
            MCStringCopySubstring(data, MCRangeMakeMinMax(t_start_pos, t_end_pos), &t_substring);
            t_start_pos = t_end_pos + 1;
        }
            
        if (!setpattern(p - P_FORE_PATTERN, *t_substring))
		{
			return False;
		}
	}
	return True;
}

Boolean MCObject::getcindex(uint2 di, uint2 &i)
{
	i = 0;
	uint2 j = DF_FORE_COLOR;
	while (di--)
	{
		if (dflags & j)
			i++;
		j <<= 1;
	}
	if (dflags & j)
		return True;
	else
		return False;
}

uint2 MCObject::createcindex(uint2 di)
{
	MCColor *oldcolors = colors;
	MCStringRef *oldnames = colornames;
	ncolors++;
	colors = new (nothrow) MCColor[ncolors];
	colornames = new (nothrow) MCStringRef[ncolors];
	uint2 ri = 0;
	uint2 i = 0;
	uint2 c = 0;
	uint2 oc = 0;
	uint2 m = DF_FORE_COLOR;
	while (c < ncolors)
	{
		if (i == di)
		{
			dflags |= m;
			colornames[c] = nil;
			ri = c++;
		}
		else
			if (dflags & m)
			{
				colors[c] = oldcolors[oc];
				colornames[c++] = oldnames[oc++];
			}
		i++;
		m <<= 1;
	}
	if (oldcolors != NULL)
	{
		delete[] oldcolors; /* Allocated with new[] */
		delete[] oldnames; /* Allocated with new[] */
	}
	return ri;
}

void MCObject::destroycindex(uint2 di, uint2 i)
{
	if (colornames[i] != nil)
	{
		MCValueRelease(colornames[i]);
		colornames[i] = nil;
	}
	
	ncolors--;
	while (i < ncolors)
	{
		colors[i] = colors[i + 1];
		colornames[i] = colornames[i + 1];
		i++;
	}
	uint2 m = DF_FORE_COLOR;
	for (i = 0 ; i < di ; i++)
		m <<= 1;
	dflags &= ~m;
}

Boolean MCObject::getpindex(uint2 di, uint2 &i)
{
	i = 0;
	uint2 j = DF_FORE_PATTERN;
	while (di--)
	{
		if (dflags & j)
			i++;
		j <<= 1;
	}
	if (dflags & j)
		return True;
	else
		return False;
}

uint2 MCObject::createpindex(uint2 di)
{
	MCPatternInfo *oldpatterns = patterns;
	npatterns++;
	/* UNCHECKED */ MCMemoryNewArray(npatterns, patterns);
	uint2 ri = 0;
	uint2 i = 0;
	uint2 p = 0;
	uint2 op = 0;
	uint2 m = DF_FORE_PATTERN;
	while (p < npatterns)
	{
		if (i == di)
		{
			dflags |= m;
			ri = p++;
		}
		else
			if (dflags & m)
				patterns[p++] = oldpatterns[op++];
		i++;
		m <<= 1;
	}
	MCMemoryDeleteArray(oldpatterns);
	return ri;
}

void MCObject::destroypindex(uint2 di, uint2 i)
{
	npatterns--;
	while (i < npatterns)
	{
		patterns[i] = patterns[i + 1];
		i++;
	}
	uint2 m = DF_FORE_PATTERN;
	for (i = 0 ; i < di ; i++)
		m <<= 1;
	dflags &= ~m;
}

// MW-2012-02-21: [[ FieldExport ]] Compute the (effective) color for the given
//   index.
uint32_t MCObject::getcoloraspixel(uint2 di)
{
	uint2 t_index;
	if (!getcindex(di, t_index))
	{
		if (parent && parent != MCdispatcher)
			return parent -> getcoloraspixel(di);
		switch(di)
		{
		case DI_BACK:
			return MCColorGetPixel(MCscreen -> background_pixel);
		case DI_HILITE:
			return MCColorGetPixel(MCInterfaceSystemColorSettings() . hilite_color);
		case DI_FOCUS:
			return MCColorGetPixel(MCInterfaceSystemColorSettings() . accent_color);
		case DI_TOP:
		case DI_BOTTOM:
		case DI_FORE:
		default:
			break;
		}
		return 0;
	}

	return MCColorGetPixel(colors[t_index]);
}

// MW-2012-02-14: [[ FontRefs ]] New method for getting the font props from the
//   object without creating a fontstruct.
uint32_t MCObject::getfontattsnew(MCNameRef& fname, uint2 &size, uint2 &style)
{
    // Flags for which font properties have been set explicitly at some level
    uint32_t t_explicit_flags;
    t_explicit_flags = 0;
    
    // MW-2012-02-19: [[ SplitTextAttrs ]] If we don't have all the attrs at this
	//   level, we must fetch the parent attrs first.
	if ((m_font_flags & FF_HAS_ALL_FATTR) != FF_HAS_ALL_FATTR)
	{
		if (this != MCdispatcher)
		{
			if (parent)
				t_explicit_flags = parent -> getfontattsnew(fname, size, style);
            else if (MCdefaultstackptr)
                t_explicit_flags = MCdefaultstackptr -> getfontattsnew(fname, size, style);
		}

        MCFontRef t_default_font;
        Boolean t_printer;
        MCNameRef t_fname;
        uint2 t_size, t_style;
        
        MCFontStruct* t_font_struct = nil;
        
        if (MCPlatformGetControlThemePropFont(getcontroltype(), getcontrolsubpart(), getcontrolstate(), kMCPlatformThemePropertyTextFont, t_default_font))
            t_font_struct = MCFontGetFontStruct(t_default_font);

        if (t_font_struct != nil)
        {
            MCdispatcher->getfontlist()->getfontstructinfo(t_fname, t_size, t_style, t_printer, t_font_struct);
        }
        else
        {
            t_fname = MCNAME(DEFAULT_TEXT_FONT);
            t_size = DEFAULT_TEXT_SIZE;
            t_style = 0;
            t_printer = false;
        }
        
        if ((t_explicit_flags & FF_HAS_TEXTFONT) == 0)
            fname = t_fname;
        
        if ((t_explicit_flags & FF_HAS_TEXTSIZE) == 0)
            size = t_size;
        
        if ((t_explicit_flags & FF_HAS_TEXTSTYLE) == 0)
            style = t_style;
        
        // This should never happen as the dispatcher always has font props set.
        //MCUnreachable();
	}

    // These flags have been set explicitly
    t_explicit_flags |= m_font_flags & FF_HAS_ALL_FATTR;
    
	// If we have a textfont, replace that value.
	if ((m_font_flags & FF_HAS_TEXTFONT) != 0)
		fname = m_font_attrs -> name;

	// If we have a textsize, replace that value.
	if ((m_font_flags & FF_HAS_TEXTSIZE) != 0)
		size = m_font_attrs -> size;

	// If we have a textstyle, replace that value.
	if ((m_font_flags & FF_HAS_TEXTSTYLE) != 0)
		style = m_font_attrs -> style;
    
    return t_explicit_flags;
}


MCNameRef MCObject::gettextfont(void)
{
	MCNameRef fname;
	uint2 fsize, fstyle;
	getfontattsnew(fname, fsize, fstyle);
	return fname;
}

uint2 MCObject::gettextsize(void)
{
	MCNameRef fname;
	uint2 fsize, fstyle;
	getfontattsnew(fname, fsize, fstyle);
	return fsize;
}

uint2 MCObject::gettextstyle(void)
{
	MCNameRef fname;
	uint2 fsize, fstyle;
	getfontattsnew(fname, fsize, fstyle);
	return fstyle;
}

uint2 MCObject::gettextheight(void)
{
	if (fontheight == 0)
		return heightfromsize(gettextsize());
	return fontheight;
}

void MCObject::allowmessages(Boolean allow)
{
	if (allow)
		state &= ~CS_NO_MESSAGES;
	else
		state |= CS_NO_MESSAGES;
}

bool MCObject::hashandler(uint32_t p_flag)
{
	// MW-2013-08-06: [[ Bug 11084 ]] Restructured to loop through object and
	//   its behavior chain.
	MCObject *t_object;
	t_object = this;
	while(t_object != nil)
	{
		// Make sure the script is parsed.
		t_object -> parsescript(True);
	
		// If the current object has the relevant handler we are done.
		if ((t_object -> hashandlers & p_flag) != 0)
			return true;
		
		// If the object has a parent script, skip to its parent script (if any).
		if (t_object -> parent_script != nil)
			t_object = t_object -> parent_script -> GetParent() -> GetObject();
		else
			t_object = nil;
	}

	return false;
}

Exec_stat MCObject::conditionalmessage(uint32_t p_flag, MCNameRef p_message)
{
	return hashandler(p_flag) ? message(p_message) : ES_NORMAL;
}

Exec_stat MCObject::dispatch(Handler_type p_type, MCNameRef p_message, MCParameter *p_params, bool p_change_default)
{
	// Fetch current default stack and target settings
	MCStackHandle t_old_defaultstack = MCdefaultstackptr;
    MCObjectPartHandle t_old_target = MCtargetptr;
	
	// Cache the current 'this stack' (used to see if we should switch back
	// the default stack).
	MCStack *t_this_stack;
	t_this_stack = getstack();
	
	// Retarget this stack and the target to be relative to the target object
	// OXT-Beyond: unless the caller keeps the default stack, as a command's
	//   message keeps it: a doMenu of a HyperCard stack, whose handlers act on
	//   the stack its script went to ("go home", then "doMenu "Paste Button"")
	if (p_change_default)
		MCdefaultstackptr = t_this_stack;
    MCtargetptr = MCObjectPartHandle(this);


	// Dispatch the message
	Exec_stat t_stat;
	t_stat = MCMessagePathHandleInFront(p_type, p_message, p_params);
	Boolean olddynamic = MCdynamicpath;
	MCdynamicpath = MCdynamiccard.IsValid();
	if (t_stat == ES_PASS || t_stat == ES_NOT_HANDLED)
    {
        /* If the target object was deleted in the frontscript, prevent
         * normal message dispatch as if the frontscript did not pass the
         * message. */
        MCAssert(!MCtargetptr || MCtargetptr.IsBoundTo(this));
        if (MCtargetptr)
        {
            // MAY-DELETE: Handle the message - this (MCtargetptr) might be unbound
            // after this call if it is deleted.
            t_stat = handle(p_type, p_message, p_params, this);
        }
        else
        {
            t_stat = ES_NORMAL;
        }
    }

	// Reset the default stack pointer and target - note that we use 'send'esque
	// semantics here. i.e. If the default stack has been changed, the change sticks.
	// OXT-Beyond: (one that was kept was not changed here, so a handler's
	//   change of it sticks whatever it is)
    if (p_change_default && MCdefaultstackptr == t_this_stack
                && t_old_defaultstack.IsValid())
        MCdefaultstackptr = t_old_defaultstack;
	
	// Reset target pointer
    swap(MCtargetptr, t_old_target);
	MCdynamicpath = olddynamic;
	
	return t_stat;
}

Exec_stat MCObject::message(MCNameRef mess, MCParameter *paramptr, Boolean changedefault, Boolean send, Boolean p_is_debug_message)
{
	// The one before may have deleted the object
	if (isdeleted())
		return ES_NOT_HANDLED;

	MCStackHandle t_stack = getstack();
	if (MClockmessages || MCexitall || state & CS_NO_MESSAGES || !parent || (flags & F_DISABLED && t_stack->gettool(this) == T_BROWSE && !send && !p_is_debug_message))
			return ES_NOT_HANDLED;

	MCscreen->flush(t_stack->getw());
	
	// Object's cannot be deleted whilst they are executing script. However,
	// this method will run script when script in the object is *not* running
	// i.e. during front scripts and passed handlers after the object handler.
	// Due to this, we need to make sure that the object will not be destroyed
	// whilst this method is running, but it should still be possible to use
	// the delete command to delete the target whilst the script which is not
	// in the object runs. To do this we ask the deleted objects system to
	// suspend destruction of the object during this method.
	void *t_deletion_cookie;
	MCDeletedObjectsOnObjectSuspendDeletion(this, t_deletion_cookie);
	MCOwnersKeeper t_owners_keeper(this);
	
	MCStackHandle t_old_defaultstack = MCdefaultstackptr;
    MCObjectPartHandle oldtargetptr = MCtargetptr;
	if (changedefault)
	{
		MCdefaultstackptr = t_stack;
        MCtargetptr = MCObjectPartHandle(this);
	}
	Boolean olddynamic = MCdynamicpath;
	MCdynamicpath = False;
	Exec_stat stat = ES_NOT_HANDLED;
	if (MCscreen->abortkey())
	{
		MCerrorptr = this;
		stat = ES_ERROR;
	}
	else
	{
        /* Take a handle to self.  This will be used to check if the
         * frontscripts deleted the object. */
        MCObjectHandle t_self_handle(this);

		MCS_alarm(CHECK_INTERVAL);
		MCdebugcontext = MAXUINT2;
		stat = MCMessagePathHandleInFront(HT_MESSAGE, mess, paramptr);
		
		if (t_stack.IsValid())
		{
			Window mywindow = t_stack->getw();
			if ((stat == ES_NOT_HANDLED || stat == ES_PASS)
					&& (MCtracewindow == NULL
						|| memcmp(&mywindow, &MCtracewindow, sizeof(Window))))
			{
                /* If the object was deleted in the frontscript,
                 * prevent normal message dispatch as if the
                 * frontscript did not pass the message. */
                if (t_self_handle)
                {
                    // MAY-DELETE: Handle the message - this might be unbound after
                    // this call if it is deleted.
                    Exec_stat oldstat = stat;
                    stat = handle(HT_MESSAGE, mess, paramptr, this);
                    if (oldstat == ES_PASS && stat == ES_NOT_HANDLED)
                        stat = ES_PASS;
                }
                else
                {
                    stat = ES_NORMAL;
                }
			}
		}
	}
	if ((!send || !changedefault || MCdefaultstackptr == t_stack)
                && t_old_defaultstack.IsValid())
		MCdefaultstackptr = t_old_defaultstack;

    swap(MCtargetptr, oldtargetptr);
	MCdynamicpath = olddynamic;
	
	MCDeletedObjectsOnObjectResumeDeletion(this, t_deletion_cookie);
	
	if (stat == ES_ERROR && !MCerrorlock && !MCtrylock)
	{
		MCUncaughtErrorOfMessage(this, send);
		return ES_ERROR;
	}
	if (!send)
		MCresult->clear(False);
	return stat;
}

Exec_stat MCObject::message_with_valueref_args(MCNameRef mess, MCValueRef v1)
{
	MCParameter p1;
	p1.setvalueref_argument(v1);
	return message(mess, &p1);
}

Exec_stat MCObject::message_with_valueref_args(MCNameRef mess, MCValueRef v1, MCValueRef v2)
{
	MCParameter p1, p2;
	p1.setvalueref_argument(v1);
	p1.setnext(&p2);
	p2.setvalueref_argument(v2);
	return message(mess, &p1);
}

Exec_stat MCObject::message_with_valueref_args(MCNameRef mess, MCValueRef v1, MCValueRef v2, MCValueRef v3)
{
	MCParameter p1, p2, p3;
	p1.setvalueref_argument(v1);
	p1.setnext(&p2);
	p2.setvalueref_argument(v2);
	p2.setnext(&p3);
	p3.setvalueref_argument(v3);
	return message(mess, &p1);
}

Exec_stat MCObject::message_with_valueref_args(MCNameRef mess, MCValueRef v1, MCValueRef v2, MCValueRef v3, MCValueRef v4)
{
	MCParameter p1, p2, p3, p4;
	p1.setvalueref_argument(v1);
	p1.setnext(&p2);
	p2.setvalueref_argument(v2);
	p2.setnext(&p3);
	p3.setvalueref_argument(v3);
	p3.setnext(&p4);
	p4.setvalueref_argument(v4);
	return message(mess, &p1);
}
Exec_stat MCObject::message_with_args(MCNameRef mess, int4 v1)
{
	MCParameter p1;
	p1.setn_argument((real8)v1);
	return message(mess, &p1);
}

Exec_stat MCObject::message_with_args(MCNameRef mess, int4 v1, int4 v2)
{
	MCParameter p1, p2;
	p1.setn_argument((real8)v1);
	p1.setnext(&p2);
	p2.setn_argument((real8)v2);
	return message(mess, &p1);
}

Exec_stat MCObject::message_with_args(MCNameRef mess, int4 v1, int4 v2, int4 v3)
{
	MCParameter p1, p2, p3;
	p1.setn_argument((real8)v1);
	p1.setnext(&p2);
	p2.setn_argument((real8)v2);
	p2.setnext(&p3);
	p3.setn_argument((real8)v3);
	return message(mess, &p1);
}

Exec_stat MCObject::message_with_args(MCNameRef mess, int4 v1, int4 v2, int4 v3, int4 v4)
{
	MCParameter p1, p2, p3, p4;
	p1.setn_argument((real8)v1);
	p1.setnext(&p2);
	p2.setn_argument((real8)v2);
	p2.setnext(&p3);
	p3.setn_argument((real8)v3);
	p3.setnext(&p4);
	p4.setn_argument((real8)v4);
	return message(mess, &p1);
}

void MCObject::senderror()
{
	MCUncaughtErrorSendDialog(this);
}

void MCObject::sendmessage(Handler_type htype, MCNameRef m, Boolean h)
{
	static const char *htypes[] =	{
		"undefined",
		"message",
		"function",
		"getprop",
		"setprop",
		"before",
		"after",
		"private"
	};
	enum { max_htype = (sizeof(htypes)/sizeof(htypes[0])) - 1 };
    
	MCAssert(htype <= Handler_type(max_htype));
	MCStaticAssert(Handler_type(max_htype) == HT_MAX);
    MCmessagemessages = False;

    MCExecContext ctxt(this, nil, nil);
    MCExecValue t_value;
	MCresult->eval_ctxt(ctxt, t_value);

	if (h)
		message_with_valueref_args(MCM_message_handled, MCSTR(htypes[htype]), m);
	else
		message_with_valueref_args(MCM_message_not_handled, MCSTR(htypes[htype]), m);

	MCresult->give_value(ctxt, t_value);

	MCmessagemessages = True;
}

bool MCObject::getnameproperty(Properties which, uint32_t p_part_id, MCValueRef& r_name_val)
{
    MCStringRef &r_name = (MCStringRef&)r_name_val;
    
    const char *itypestring = gettypestring();
    MCAutoPointer<char[]> tmptypestring;
    if (parent && gettype() >= CT_BUTTON && getstack()->hcaddress())
    {
        tmptypestring.Reset(new (nothrow) char[strlen(itypestring) + 7]);
        if (!tmptypestring)
            return false;
        if (parent->gettype() == CT_GROUP)
            sprintf(*tmptypestring, "%s %s", "bkgnd", itypestring);
        else
            sprintf(*tmptypestring, "%s %s", "card", itypestring);
        itypestring = *tmptypestring;
    }
    switch (which)
    {
        case P_ID:
        case P_SHORT_ID:
            return MCStringFormat(r_name, "%u", obj_id);
        case P_ABBREV_ID:
            return MCStringFormat(r_name, "%s id %d", itypestring, obj_id);
            
        // The stack object has its own version of long * which we check for here. We
        // could make 'names()' virtual and do this that way, but since there shouldn't
        // really be an exception to how id is formatted (and there won't be for any
        // future object types) we handle it here.
        case P_LONG_NAME_NO_FILENAME:
        case P_LONG_NAME:
        case P_LONG_ID:
            if (gettype() == CT_STACK)
            {
                MCStack *t_this;
                t_this = static_cast<MCStack *>(this);
                
                MCStringRef t_filename;
                t_filename = t_this -> getfilename();
                
                /* If the property type is 'NO_FILENAME' then we resolve the name
                 * of the mainstack, and not its filename. */
                if (MCStringIsEmpty(t_filename) ||
                    which == P_LONG_NAME_NO_FILENAME)
                {
                    if (MCdispatcher->ismainstack(t_this))
                    {
                        if (!isunnamed())
                            return MCStringFormat(r_name, "stack \"%@\"", getname());
                        r_name = MCValueRetain(kMCEmptyString);
                        return true;
                    }
                    if (isunnamed())
                    {
                        r_name = MCValueRetain(kMCEmptyString);
                        return true;
                    }
                    which = P_LONG_NAME;
                }
                else
                    return MCStringFormat(r_name, "stack \"%@\"", t_filename);
            }
            
            // MW-2013-01-15: [[ Bug 2629 ]] If this control is unnamed, use the abbrev id form
            //   but *only* for this control (continue with names the rest of the way).
            Properties t_which_requested;
            t_which_requested = which;
            if ((which == P_LONG_NAME || which == P_LONG_NAME_NO_FILENAME) && isunnamed())
                which = P_LONG_ID;
            if (parent)
            {
                MCObject *t_parent_object;
//                if (parent -> gettype() == CT_CARD)
//                    t_parent_object = getcard(p_part_id);
//                else
                    t_parent_object = parent;
                
                MCAutoValueRef t_parent;
                if (!t_parent_object -> getnameproperty(t_which_requested, p_part_id, &t_parent))
                    return false;
                if (gettype() == CT_GROUP && t_parent_object->gettype() == CT_STACK)
                    itypestring = "bkgnd";
                if (which == P_LONG_ID)
                    return MCStringFormat(r_name, "%s id %d of %@", itypestring, obj_id, *t_parent);
                return MCStringFormat(r_name, "%s \"%@\" of %@", itypestring, getname(), *t_parent);
            }
            return MCStringFormat(r_name, "the template%c%s", MCS_toupper(itypestring[0]), itypestring + 1);
            
        case P_NAME:
        case P_ABBREV_NAME:
            if (isunnamed())
                return names(P_ABBREV_ID, r_name_val);
            return MCStringFormat(r_name, "%s \"%@\"", itypestring, getname());
        case P_SHORT_NAME:
            if (isunnamed())
                return names(P_ABBREV_ID, r_name_val);
            r_name = MCValueRetain(MCNameGetString(getname()));
            return true;
        default:
            break;
    }
    
    // Shouldn't actually get here, so just return false.
    return false;
}

bool MCObject::names(Properties which, MCValueRef& r_name_val)
{
    return getnameproperty(which, 0, r_name_val);
}

// MW-2012-10-17: [[ Bug 10476 ]] Returns true if message should be fired.
static bool should_send_message(MCHandlerlist *p_hlist, MCNameRef p_message)
{
	MCHandler *hptr;

	if (p_hlist -> findhandler(HT_MESSAGE, p_message, hptr) == ES_NORMAL && !hptr -> isprivate())
		return true;
		
	if (p_hlist -> findhandler(HT_BEFORE, p_message, hptr) == ES_NORMAL)
		return true;
		
	if (p_hlist -> findhandler(HT_AFTER, p_message, hptr) == ES_NORMAL)
		return true;
		
	return false;
}

// report - send scriptParsingError on parse failure
// force - reparse the script into the existing hlist object
//   (or create one if there isn't one there already). What is wrong with it
//   stays in MCperror, unless it was reported.
Boolean MCObject::parsescript(Boolean report, Boolean force)
{
	if (!force && hashandlers & HH_DEAD_SCRIPT)
		return False;
	if (MCStringIsEmpty(_script) || !parent)
		hashandlers = 0;
	else
		if (force || hlist == NULL)
		{
			MCscreen->cancelmessageobject(this, MCM_idle);
			hashandlers = 0;
			if (hlist == NULL)
				hlist = new (nothrow) MCHandlerlist;
            
            Parse_stat t_stat;
            if (_getscript() != nullptr)
            {
                MCDataRef t_utf8_script;
                getstack()->startparsingscript(this, t_utf8_script);
                
                t_stat = hlist->parse(this, t_utf8_script);
            
                getstack()->stopparsingscript(this, t_utf8_script);
            }
            else
            {
                t_stat = hlist->parse(this, kMCEmptyString);
            }
            
			if (t_stat != PS_NORMAL)
			{
				hashandlers |= HH_DEAD_SCRIPT;
				if (report && parent)
                {
                    MCExecContext ctxt(this, nil, nil);
                    MCAutoStringRef t_id;
					getstringprop(ctxt, 0, P_LONG_ID, False, &t_id);
                    MCperror->add(PE_OBJECT_NAME, 0, 0, *t_id);
					MCAutoStringRef t_string;
					/* UNCHECKED */ MCperror->copyasstringref(&t_string);
					uint2 t_line, t_column;
					MCperror->geterrorloc(t_line, t_column);
					Exec_stat t_told = message_with_valueref_args(MCM_script_error, *t_string);
					if (t_told == ES_NOT_HANDLED || t_told == ES_PASS || t_told == ES_ERROR)
						MCUncaughtErrorOfScript(this, t_line, t_column);
					MCperror->clear();
				}
				else if (!force)
				{
					// Nobody asks what is wrong with it, and it is no part of the
					// next error, which another object can have
					MCperror->clear();
				}
				delete hlist;
				hlist = NULL;
				return False;
			}
			else
			{
				if (should_send_message(hlist, MCM_idle))
				{
					hashandlers |= HH_IDLE;
					if (opened)
						MCscreen->addtimer(this, MCM_idle, MCInterfaceRateSettings() . idle_rate);
				}
				if (should_send_message(hlist, MCM_mouse_within))
					hashandlers |= HH_MOUSE_WITHIN;
				if (should_send_message(hlist, MCM_mouse_still_down))
					hashandlers |= HH_MOUSE_STILL_DOWN;
				if (should_send_message(hlist, MCM_preopen_control))
					hashandlers |= HH_PREOPEN_CONTROL;
				if (should_send_message(hlist, MCM_open_control))
					hashandlers |= HH_OPEN_CONTROL;
				if (should_send_message(hlist, MCM_close_control))
					hashandlers |= HH_CLOSE_CONTROL;
				if (should_send_message(hlist, MCM_resize_control))
					hashandlers |= HH_RESIZE_CONTROL;
			}
		}
	return True;
}

bool MCObject::handlesmessage(MCNameRef p_message)
{
	MCObject *t_object;
	t_object = this;
	while(t_object != nil)
	{
		// Make sure the handler list has been constructed from the parsed script
		if (t_object->hlist == nil)
			t_object->parsescript(False, False);
		if (t_object -> hlist != nil && should_send_message(t_object -> hlist, p_message))
            return true;
		
		// If the object has a parent script, skip to its parent script (if any).
		if (t_object -> parent_script != nil)
			t_object = t_object -> parent_script -> GetParent() -> GetObject();
		else
			t_object = nil;
	}
    
	return false;
}

Bool MCObject::hashandler(Handler_type p_type, MCNameRef p_message)
{
	return findhandler(p_type, p_message) != NULL;
}

MCHandler *MCObject::findhandler(Handler_type p_type, MCNameRef p_message)
{
	if (hlist != NULL || (parsescript(False, False) && hlist != NULL))
	{
		MCHandler *t_handler;
		if (hlist -> findhandler(p_type, p_message, t_handler) == ES_NORMAL)
			return t_handler;
	}

	return NULL;
}

void MCObject::drawshadow(MCDC *dc, const MCRectangle &drect, int2 soffset)
{
	setforeground(dc, DI_SHADOW, False);
	MCRectangle trect;
	if (soffset < 0)
	{
		trect.x = drect.x;
		trect.y = drect.y;
		trect.width = drect.width + soffset;
		trect.height = -soffset;
	}
	else
	{
		trect.x = drect.x + soffset;
		trect.y = drect.y + drect.height - soffset;
		trect.width = drect.width - soffset;
		trect.height = soffset;
	}

	dc->fillrect(trect);
	if (soffset < 0)
	{
		trect.y = drect.y - soffset;
		trect.width = -soffset;
		trect.height = drect.height + (soffset << 1);
	}
	else
	{
		trect.x = drect.x + drect.width - soffset;
		trect.y = drect.y + soffset;
		trect.width = soffset;
		trect.height = drect.height - soffset;
	}
	dc->fillrect(trect);
}

static inline void gen_3d_top_points(MCPoint p_points[6], int32_t p_left, int32_t p_top, int32_t p_right, int32_t p_bottom, uint32_t p_width)
{
	p_points[0].x = p_left;
	p_points[0].y = p_top;
	p_points[1].x = p_right;
	p_points[1].y = p_top;
	p_points[2].x = p_right;
	p_points[2].y = p_top + p_width;
	p_points[3].x = p_left + p_width;
	p_points[3].y = p_top + p_width;
	p_points[4].x = p_left + p_width;
	p_points[4].y = p_bottom;
	p_points[5].x = p_left;
	p_points[5].y = p_bottom;
}

static inline void gen_3d_bottom_points(MCPoint p_points[6], int32_t p_left, int32_t p_top, int32_t p_right, int32_t p_bottom, uint32_t p_width)
{
	p_points[0].x = p_right;
	p_points[0].y = p_bottom;
	p_points[1].x = p_left;
	p_points[1].y = p_bottom;
	p_points[2].x = p_left + p_width;
	p_points[2].y = p_bottom - p_width;
	p_points[3].x = p_right - p_width;
	p_points[3].y = p_bottom - p_width;
	p_points[4].x = p_right - p_width;
	p_points[4].y = p_top + p_width;
	p_points[5].x = p_right;
	p_points[5].y = p_top;
}

// IM-2013-09-06: [[ RefactorGraphics ]] Render all emulated theme 3D borders as polygons
void MCObject::draw3d(MCDC *dc, const MCRectangle &drect,
                      Etch style, uint2 bwidth)
{
	// MW-2013-10-29: [[ Bug 11324 ]] If the border width is zero, then don't render.
	if (bwidth == 0)
		return;
	
	bwidth = MCU_min(bwidth, drect.height >> 1);
	if (bwidth == 0)
		return;
	MCLineSegment tb[DEFAULT_BORDER * 2];
	MCLineSegment bb[DEFAULT_BORDER * 2];
	MCLineSegment *t = tb;
	MCLineSegment *b = bb;
	if (bwidth > DEFAULT_BORDER)
	{
		t = new (nothrow) MCLineSegment[bwidth * 2];
		b = new (nothrow) MCLineSegment[bwidth * 2];
	}
	int2 lx = drect.x;
	int2 rx = drect.x + drect.width;
	int2 ty = drect.y;
	int2 by = drect.y + drect.height;
	
	Boolean reversed = style == ETCH_SUNKEN || style == ETCH_SUNKEN_BUTTON;
	switch (MCThemeGetLook())
	{
	case LF_AM:
	case LF_MAC:
	case LF_WIN95:
		if (bwidth == DEFAULT_BORDER)
		{
			MCPoint t_points[6];

			// MM-2013-11-26: [[ Bug 11523 ]] Tweak the positioning of top points.
			gen_3d_top_points(t_points, lx + 1, ty + 1, rx, by, 1);
			if (style == ETCH_RAISED_SMALL || style == ETCH_SUNKEN_BUTTON)
				if (reversed)
					dc->setforeground(dc->getblack());
				else
					if (flags & F_OPAQUE)
						dc->setforeground(dc->getgray());
					else
						setforeground(dc, DI_BACK, False);
			else
				setforeground(dc, DI_TOP, reversed);
			dc->fillpolygon(t_points, 6);

			gen_3d_top_points(t_points, lx + 2, ty + 2, rx - 1, by - 1, 1);
			if (style == ETCH_RAISED_SMALL || style == ETCH_SUNKEN_BUTTON)
				setforeground(dc, DI_TOP, reversed);
			else
				if (reversed)
					dc->setforeground(dc->getblack());
				else
					setforeground(dc, DI_BACK, False);
			dc->fillpolygon(t_points, 6);

			gen_3d_bottom_points(t_points, lx + 1, ty + 1, rx - 1, by - 1, 1);
			if ((MCThemeGetLook() != LF_MAC && MCThemeGetLook() != LF_AM) || style != ETCH_SUNKEN)
			{
				if (reversed)
				{
					if (gettype() == CT_FIELD)
						parent->setforeground(dc, DI_BACK, False);
					else
						setforeground(dc, DI_BACK, False);
				}
				else
					setforeground(dc, DI_BOTTOM, False);
			}
			dc->fillpolygon(t_points, 6);

			gen_3d_bottom_points(t_points, lx, ty, rx, by, 1);
			if (reversed)
				setforeground(dc, DI_TOP, False);
			else
				dc->setforeground(dc->getblack());
			dc->fillpolygon(t_points, 6);
			break;
		}
	case LF_MOTIF:
		// IM-2013-09-03: [[ RefactorGraphics ]] render Motif 3D border using polygons instead of line segments
		MCPoint t_points[6];

		gen_3d_top_points(t_points, lx, ty, rx, by, bwidth);
		setforeground(dc, DI_TOP, reversed);
		dc->fillpolygon(t_points, 6);

		gen_3d_bottom_points(t_points, lx, ty, rx, by, bwidth);
		setforeground(dc, DI_BOTTOM, reversed);
		dc->fillpolygon(t_points, 6);
		break;
	}
	if (t != tb)
	{
		delete[] t;
		delete[] b;
	}
}

void MCObject::drawborder(MCDC *dc, const MCRectangle &drect, uint2 bwidth)
{
	// MW-2013-10-29: [[ Bug 11324 ]] If the border width is zero, then don't render.
	if (bwidth == 0)
		return;
	
	// MM-2013-09-30: [[ Bug 11241 ]] Make sure we set the foreground color of the dc before drawing.
	setforeground(dc, DI_BORDER, False);
	
	// IM-2013-09-06: [[ RefactorGraphics ]] rewrite to use drawrect with inside line width
	uint2 t_linesize, t_linestyle, t_capstyle, t_joinstyle;
	real8 t_miter_limit;

	dc->getlineatts(t_linesize, t_linestyle, t_capstyle, t_joinstyle);
	dc->getmiterlimit(t_miter_limit);

	dc->setlineatts(bwidth, t_linestyle, t_capstyle, JoinMiter);
	dc->setmiterlimit(2.0);

	dc->drawrect(drect, true);

	dc->setlineatts(t_linesize, t_linestyle, t_capstyle, t_joinstyle);
	dc->setmiterlimit(t_miter_limit);
}

void MCObject::positionrel(const MCRectangle &drect,
                           Object_pos xpos, Object_pos ypos)
{
	int2 x, y;
	uint2 width, height;

	x = drect.x;
	y = drect.y;
	width = drect.width;
	height = drect.height;

	switch (xpos)
	{
	case OP_NONE:
		break;
	case OP_LEFT:
		rect.x = x - rect.width;
		break;
	case OP_ALIGN_LEFT:
		rect.x = x;
		break;
	case OP_CENTER:
		rect.x = x - ((rect.width - width) >> 1);
		break;
	case OP_ALIGN_RIGHT:
		rect.x = x + width - rect.width;
		break;
	case OP_RIGHT:
		rect.x = x + width;
		break;
	default:
		break;
	}
	switch (ypos)
	{
	case OP_NONE:
		break;
	case OP_TOP:
		rect.y = y - rect.height;
		break;
	case OP_ALIGN_TOP:
		rect.y = y;
		break;
	case OP_MIDDLE:
		rect.y = y - ((rect.height - height) >> 1);
		break;
	case OP_ALIGN_BOTTOM:
		rect.y = y + height - rect.height;
		break;
	case OP_BOTTOM:
		rect.y = y + height;
		break;
	default:
		break;
	}
}

void MCObject::drawmarquee(MCContext *p_context, const MCRectangle& p_rect)
{
    p_context -> setforeground(MCscreen -> getblack());
    p_context -> setlineatts(0, LineOnOffDash, CapButt, JoinRound);
    p_context -> setdashes(0, dashlist, 2);
    p_context -> drawrect(p_rect);
    
    p_context -> setforeground(MCscreen -> getwhite());
    p_context -> setdashes(dashlist[0], dashlist, 2);
    p_context -> drawrect(p_rect);
    
    // Reset line atts
    p_context -> setlineatts(0, LineSolid, CapButt, JoinBevel);
}

// SN-2014-04-03 [[ Bug 12075 ]] Tooltips need to be able to resolve the text direction of their label
void MCObject::drawdirectionaltext(MCDC *dc, int2 sx, int2 sy, MCStringRef p_string, MCFontRef font)
{
    
#if defined(TARGET_SUBPLATFORM_ANDROID)
    // AL-2014-06-24: [[ Bug 12343 ]] Restore splitting of object text into differing directional sections
    //  when drawing on android; HarfBuzz needs all the directions resolved to display in the correct order.
    // OXT-Beyond: MCFontDrawTextSubstring and MCTextLayout do so for every text now. Here each section starts at
    //  a whole pixel, which is where the labels on Android have had them. The sections are in the order in which a
    //  field has them: a number that a Hebrew label starts with was at its left end, and in an English label the
    //  Hebrew words around a number had changed places.
    MCAutoArray<MCBidiRun> t_runs;
    /* UNCHECKED */ MCBidiGetVisualRuns(p_string, MCBidiFirstStrongIsolate(p_string, 0), t_runs . PtrRef(), t_runs . SizeRef());
    
    for (uindex_t i = 0; i < t_runs . Size(); i++)
    {
        // RTL when the level is odd
        dc -> drawtext_substring(sx, sy, p_string, t_runs[i] . range, font, false, kMCDrawTextNoBreak, (t_runs[i] . level & 1) ? kMCDrawTextDirectionRTL : kMCDrawTextDirectionLTR);
        sx += MCFontMeasureTextSubstring(font, p_string, t_runs[i] . range, getstack() -> getdevicetransform());
    }
#else
    bool t_is_rtl;
    t_is_rtl = !MCStringResolvesLeftToRight(p_string);
    dc -> drawtext(sx, sy, p_string, font, false, kMCDrawTextNoBreak, t_is_rtl ? kMCDrawTextDirectionRTL : kMCDrawTextDirectionLTR);
#endif
}

Exec_stat MCObject::domess(MCStringRef sptr, MCParameter* p_args, bool p_ignore_errors, MCStringRef *r_parse_errors)
{
	// What runs may delete the object
	MCObjectKeeper t_keeper(this, MCObjectKeeper::kIsFreed);

	MCAutoStringRef t_temp_script;
	/* UNCHECKED */ MCStringFormat(&t_temp_script, "on message\n%@\nend message\n", sptr);
	
	MCHandlerlist *handlist = new (nothrow) MCHandlerlist;
	// SMR 1947, suppress parsing errors, unless the caller wants them; then
	// they are collected on their own and the parse error list is restored.
	MCAutoStringRef t_old_parse_errors;
	if (r_parse_errors != nil)
	{
		/* UNCHECKED */ MCperror->copyasstringref(&t_old_parse_errors);
		MCperror->clear();
	}
	else
		MCerrorlock++;
	Parse_stat t_parse_stat = handlist->parse(this, *t_temp_script);
	if (r_parse_errors != nil)
	{
		if (t_parse_stat != PS_NORMAL)
			/* UNCHECKED */ MCperror->copyasstringref(*r_parse_errors);
		MCperror->copystringref(*t_old_parse_errors, False);
	}
	else
		MCerrorlock--;
	if (t_parse_stat != PS_NORMAL)
	{
		delete handlist;
		return ES_ERROR;
	}
    MCObjectPartHandle oldtargetptr(this);
    swap(oldtargetptr, MCtargetptr);
	MCHandler *hptr;
    handlist->findhandler(HT_MESSAGE, MCM_message, hptr);

    MCExecContext ctxt(this, handlist, hptr);
	Boolean oldlock = MClockerrors;
	MClockerrors = True;

	Exec_stat stat = hptr->exec(ctxt, p_args);

	MClockerrors = oldlock;
	delete handlist;
    swap(MCtargetptr, oldtargetptr);
	if (stat == ES_NORMAL)
		return ES_NORMAL;
    else
    {
        if (p_ignore_errors)
            MCeerror->clear(); // clear out bogus error messages
        return ES_ERROR;
    }
}

void MCObject::eval(MCExecContext &ctxt, MCStringRef p_script, MCValueRef &r_value)
{
	MCAutoStringRef t_temp_script;
	/* UNCHECKED */ MCStringFormat(&t_temp_script, "on eval\nreturn %@\nend eval\n", p_script);
	
	MCHandlerlist *handlist = new (nothrow) MCHandlerlist;
	if (handlist->parse(this, *t_temp_script) != PS_NORMAL)
	{
		r_value = MCSTR("Error parsing expression\n");
		delete handlist;
		ctxt.Throw();
		return;
	}
    MCObjectPartHandle oldtargetptr(this);
    swap(MCtargetptr, oldtargetptr);
	MCHandler *hptr;
	MCHandler *oldhandler = ctxt.GetHandler();
	MCHandlerlist *oldhlist = ctxt.GetHandlerList();
	handlist->findhandler(HT_MESSAGE, MCM_eval, hptr);
	ctxt.SetHandlerList(handlist);
	ctxt.SetHandler(hptr);
	Boolean oldlock = MClockerrors;
	MClockerrors = True;
	
    MCObjectExecutionLock t_self_lock(this);
	if (hptr->exec(ctxt, NULL) != ES_NORMAL)
	{
		r_value = MCSTR("Error parsing expression\n");
		ctxt.Throw();
	}
	else
	{
		MCresult->copyasvalueref(r_value);
	}
	MClockerrors = oldlock;
    swap(MCtargetptr, oldtargetptr);
	ctxt.SetHandlerList(oldhlist);
	ctxt.SetHandler(oldhandler);
	delete handlist;
}

// MERG 2013-9-13: [[ EditScriptChunk ]] Added at expression that's passed through as a second parameter to editScript
void MCObject::editscript(MCStringRef p_at)
{
    MCAutoValueRef t_name;
	names(P_LONG_ID, &t_name);
    if (p_at != nil)
        getcard()->message_with_valueref_args(MCM_edit_script, *t_name, p_at);
    else
        getcard()->message_with_valueref_args(MCM_edit_script, *t_name);
}

Boolean MCObject::attachmenu(MCStack *sptr)
{
	if (attachedmenu != NULL)
		return False;
	attachedmenu = sptr;
	MCscreen->grabpointer(getw());
	MCdispatcher->addmenu(this);
	state |= CS_MENU_ATTACHED;
	menudepth++;
	MCMenusSetMenuObject(this);
	startx = MCInputGetMouseX();
	starty = MCInputGetMouseY();
	return True;
}

void MCObject::alloccolors()
{
	MCColor *syscolors = MCscreen->getaccentcolors();
	if (syscolors != NULL)
	{
		maccolors[MAC_THUMB_TOP] = syscolors[1];
		maccolors[MAC_THUMB_BACK] = syscolors[2];
		maccolors[MAC_THUMB_BOTTOM] = syscolors[3];
		maccolors[MAC_THUMB_GRIP] = syscolors[4];
		maccolors[MAC_THUMB_HILITE] = syscolors[6];
	}
}

MCImageBitmap *MCObject::snapshot(const MCRectangle *p_clip, const MCPoint *p_size, MCGFloat p_scale_factor, bool p_with_effects, bool *r_failed)
{
	if (r_failed != nullptr)
		*r_failed = false;

	Chunk_term t_type;
	t_type = gettype();

	if (t_type == CT_STACK)
		return NULL;

	MCBitmapEffectsRef t_effects;
	t_effects = nil;
	if (t_type != CT_CARD && p_with_effects)
		t_effects = static_cast<MCControl *>(this) -> getbitmapeffects();

	MCRectangle t_effective_rect;
	if (t_type == CT_CARD)
		t_effective_rect = getrect();
	else
	{
		t_effective_rect = MCU_reduce_rect(static_cast<MCControl *>(this) -> getrect(), -static_cast<MCControl *>(this) -> gettransient());
		if (t_effects != nil)
			MCBitmapEffectsComputeBounds(t_effects, t_effective_rect, t_effective_rect);
	}
	
	MCRectangle r;
	if (p_clip != nil)
		r = MCU_intersect_rect(t_effective_rect, *p_clip);
	else
		r = t_effective_rect;

	// MW-2006-02-27: If the resulting image would be of zero width or height we shouldn't do anything
	if (r . width == 0 || r . height == 0)
		return NULL;

	uint32_t t_context_width = r.width;
	uint32_t t_context_height = r.height;
	if (p_size != nil)
	{
		t_context_width = p_size->x;
		t_context_height = p_size->y;
	}

	// A bitmap too big to make (more than 4 GiB, or more than there is
	// memory for) used to be used regardless, and the engine crashed
	// drawing into it; now the snapshot fails and the caller throws.
	MCImageBitmap *t_bitmap = nil;
	if (!MCImageBitmapCreate(ceil(t_context_width * p_scale_factor), ceil(t_context_height * p_scale_factor), t_bitmap))
	{
		if (r_failed != nullptr)
			*r_failed = true;
		return NULL;
	}
	MCImageBitmapClear(t_bitmap);

	MCGContextRef t_gcontext = nil;
	if (!MCGContextCreateWithPixels(t_bitmap->width, t_bitmap->height, t_bitmap->stride, t_bitmap->data, true, t_gcontext))
	{
		MCImageFreeBitmap(t_bitmap);
		if (r_failed != nullptr)
			*r_failed = true;
		return NULL;
	}

	// IM-2013-07-24: [[ ResIndependence ]] take snapshot at specified scale, rather than device scale
	MCGContextScaleCTM(t_gcontext, p_scale_factor, p_scale_factor);
	
	MCGAffineTransform t_transform = MCGAffineTransformMakeTranslation(-r.x, -r.y);
	if (p_size != nil)
		t_transform = MCGAffineTransformPreScale(t_transform, p_size->x / (float)r.width, p_size->y / (float)r.height);

	MCGContextConcatCTM(t_gcontext, t_transform);
	
	// MW-2014-01-07: [[ bug 11632 ]] Use the offscreen variant of the context so its
	//   type field is appropriate for use by the player.
	MCContext *t_context = new (nothrow) MCOffscreenGraphicsContext(t_gcontext);
	if (t_context == nil)
	{
		MCGContextRelease(t_gcontext);
		MCImageFreeBitmap(t_bitmap);
		if (r_failed != nullptr)
			*r_failed = true;
		return NULL;
	}
	t_context -> setclip(r);

	// MW-2011-01-29: [[ Bug 9355 ]] Make sure we only open a control if it needs it!
	// IM-2013-03-19: [[ BZ 10753 ]] Any parents of this object must also be opened to
	// safely & correctly snapshot objects with inherited patterns
	// MW-2013-03-25: [[ Bug ]] Make sure use appropriate methods to open/close the objects.
    // SN-2014-01-30: [[ Bug 11721 ]] Make sure the parentless templates are handled properly
    // as they need a temporary parent
    bool t_parent_added = false;
	MCObject *t_opened_control = nil;
	if (opened == 0)
    {
        if (!parent)
        {
            setparent(MCdefaultstackptr -> getcard());
            t_parent_added = true;
        }
        
		t_opened_control = this;
    }
    
	if (t_opened_control != nil)
	{
		t_opened_control -> open();
		while (t_opened_control->getparent() != nil && t_opened_control->getparent()->opened == 0)
		{
			t_opened_control = t_opened_control->getparent();
			t_opened_control -> MCObject::open();
		}
	}

	if (t_type == CT_CARD)
		((MCCard *)this) -> draw(t_context, r, true);
	else
	{
		t_context -> setopacity(blendlevel * 255 / 100);
		t_context -> setfunction(GXblendSrcOver);

        // PM-2014-11-11: [[ Bug 13970 ]] Make sure each player is buffered correctly for export snapshot
        MCPlayer::SyncPlayers(getstack(), t_context);
        
#ifdef FEATURE_PLATFORM_PLAYER
        MCPlatformWaitForEvent(0.0, true);
#endif
		if (t_effects != nil)
			t_context -> begin_with_effects(t_effects, static_cast<MCControl *>(this) -> getrect());
		// MW-2011-09-06: [[ Redraw ]] Render the control isolated, but not as a sprite.
		((MCControl *)this) -> draw(t_context, r, true, false);
		if (t_effects != nil)
			t_context -> end();
	}
	
	// MW-2013-03-25: [[ Bug ]] Make sure use appropriate methods to open/close the objects.
	if (t_opened_control != nil)
	{
        // SN-2014-01-30: [[ Bug 11721 ]] Remove the temporary added parent for the parentless object (template)
        if (t_parent_added)
            setparent(nil);
		MCObject *t_closing_control;
		t_closing_control = this;
		t_closing_control -> close();
		while(t_closing_control != t_opened_control)
		{
			t_closing_control = t_closing_control -> getparent();
			t_closing_control -> MCObject::close();
		}
	}
	delete t_context;
	MCGContextRelease(t_gcontext);
	return t_bitmap;
}

bool MCObject::isselectable(bool p_only_object) const
{
	if (p_only_object)
		return getextraflag(EF_CANT_SELECT) == False;

	const MCObject *t_object;
	t_object = this;
	do
	{
		if (t_object -> getextraflag(EF_CANT_SELECT))
			return false;
		t_object = t_object -> getparent();
	}
	while(t_object != NULL && t_object -> gettype() >= CT_BACKGROUND);

	return true;
}

///////////////////////////////////////////////////////////////////////////////
//
//  SAVING AND LOADING
//

// OXT-Beyond: An object's flags say which of the eight colors and the eight
// patterns it has, and its file how many of them follow. In a damaged file these
// can be fewer than the flags say, and one that was not there was then taken from
// past the end of the others, or from none (signal 11, getting the object's
// focusPattern). The object does not have it: its flag goes. P_FIRST is the flag
// of the first color or pattern.
static uint2 MCObjectFlagsOfWhatIsThere(uint2 p_flags, uint2 p_first, uint2 p_count)
{
	uint2 t_flag = p_first;
	for (uindex_t i = 0; i < 8; i++)
	{
		if ((p_flags & t_flag) != 0)
		{
			if (p_count > 0)
				p_count--;
			else
				p_flags &= ~t_flag;
		}
		t_flag <<= 1;
	}
	return p_flags;
}

void MCObject::dropmissingcolors(void)
{
	dflags = MCObjectFlagsOfWhatIsThere(dflags, DF_FORE_COLOR, ncolors);
	dflags = MCObjectFlagsOfWhatIsThere(dflags, DF_FORE_PATTERN, npatterns);
}

IO_stat MCObject::load(IO_handle stream, uint32_t version)
{
	IO_stat stat;
	uint2 i;

	if ((stat = IO_read_uint4(&obj_id, stream)) != IO_NORMAL)
		return checkloadstat(stat);
	
	// MW-2013-11-19: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
	MCNewAutoNameRef t_name;
	if ((stat = IO_read_nameref_new(&t_name, stream, version >= kMCStackFileFormatVersion_7_0)) != IO_NORMAL)
		return checkloadstat(stat);
	setname(*t_name);

	if ((stat = IO_read_uint4(&flags, stream)) != IO_NORMAL)
		return checkloadstat(stat);

	// MW-2012-02-19: [[ SplitTextAttrs ]] If we have a font flag, then it means
	//   we must start off the font flags with all attrs set - this might be
	//   overridden in extended data though.
	if (getflag(F_FONT))
		m_font_flags |= FF_HAS_ALL_FATTR;

	// MW-2012-02-17: [[ IntrinsicUnicode ]] If we have a font, then the unicode-tag
	//  flag comes from there. Otherwise we take the parent's object (if any).
	// MW-2012-02-19: [[ SplitTextAttrs ]] If there is a font flag, then we must
	//   read in the font record. We record the font index at the moment and
	//   process everything at the end.
	bool t_has_font_index;
	uint2 t_font_index;
	t_has_font_index = false;
	if (flags & F_FONT)
	{
		if (version > kMCStackFileFormatVersion_1_3)
		{
			if ((stat = IO_read_uint2(&t_font_index, stream)) != IO_NORMAL)
				return checkloadstat(stat);
			if ((stat = IO_read_uint2(&fontheight, stream)) != IO_NORMAL)
				return checkloadstat(stat);

			// MW-2012-02-19: [[ SplitTextAttrs ]] We have a font index for processing
			//   later on.
			t_has_font_index = true;
		}
		else
		{
			// OXT-Beyond: (IO_read_cstring_legacy's string is from malloc. It was
			//   freed with delete, and not at all when what follows could not be read)
			MCAutoCustomPointer<char, MCMemoryDeallocate> fontname;
			uint2 fontsize, fontstyle;
			// MW-2013-11-19: [[ UnicodeFileFormat ]] This codepath is only hit on sfv <= 1300,
			//   so will never be unicode.
			if ((stat = IO_read_cstring_legacy(&fontname, stream, 2)) != IO_NORMAL)
				return checkloadstat(stat);
			if ((stat = IO_read_uint2(&fontheight, stream)) != IO_NORMAL)
				return checkloadstat(stat);
			if ((stat = IO_read_uint2(&fontsize, stream)) != IO_NORMAL)
				return checkloadstat(stat);
			if ((stat = IO_read_uint2(&fontstyle, stream)) != IO_NORMAL)
				return checkloadstat(stat);
            MCAutoStringRef t_fontname;
            /* UNCHECKED */ MCStringCreateWithCString(*fontname, &t_fontname);
			setfontattrs(*t_fontname, fontsize, fontstyle);
		}
	}
	else if (parent && (parent -> m_font_flags & FF_HAS_UNICODE_TAG) != 0)
		m_font_flags |= FF_HAS_UNICODE_TAG;
	
	// MW-2013-11-19: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
	if (flags & F_SCRIPT)
	{
		if ((stat = IO_read_stringref_new(_script, stream, version >= kMCStackFileFormatVersion_7_0)) != IO_NORMAL)
			return checkloadstat(stat);
        
        // SN-2014-11-07: [[ Bug 13957 ]] It's possible to get a NULL script but having the
        //  F_SCRIPT flag. Unset the flag in case it's needed
        if (_script == NULL)
            flags &= ~F_SCRIPT;
		getstack() -> securescript(this);
	}

	if ((stat = IO_read_uint2(&dflags, stream)) != IO_NORMAL)
		return checkloadstat(stat);
	if ((stat = IO_read_uint2(&ncolors, stream)) != IO_NORMAL)
		return checkloadstat(stat);
	if (ncolors > 0)
	{
		colors = new (nothrow) MCColor[ncolors];
		colornames = new (nothrow) MCStringRef[ncolors];
		for (i = 0 ; i < ncolors ; i++)
		{
			if ((stat = IO_read_mccolor(colors[i], stream)) != IO_NORMAL)
				break;
			// MW-2013-11-19: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
			if ((stat = IO_read_stringref_new(colornames[i], stream, version >= kMCStackFileFormatVersion_7_0)) != IO_NORMAL)
				break;
			if (MCStringIsEmpty(colornames[i]))
			{
				MCValueRelease(colornames[i]);
				colornames[i] = nil;
			}
		}
		if (stat != IO_NORMAL)
		{
			while (i < ncolors)
				colornames[i++] = nil;
			return checkloadstat(stat);
		}
	}
	if ((stat = IO_read_uint2(&npatterns, stream)) != IO_NORMAL)
		return checkloadstat(stat);
	uint2 addflags = npatterns & 0xFFF0;
	npatterns &= 0x0F;
	if (npatterns > 0)
	{
		/* UNCHECKED */ MCMemoryNewArray(npatterns, patterns);
		for (i = 0 ; i < npatterns ; i++)
			if ((stat = IO_read_uint4(&patterns[i].id, stream)) != IO_NORMAL)
				return checkloadstat(stat);
	}
	dropmissingcolors();
	if ((stat = IO_read_int2(&rect.x, stream)) != IO_NORMAL)
		return checkloadstat(stat);
	if ((stat = IO_read_int2(&rect.y, stream)) != IO_NORMAL)
		return checkloadstat(stat);
	if ((stat = IO_read_uint2(&rect.width, stream)) != IO_NORMAL)
		return checkloadstat(stat);
	if ((stat = IO_read_uint2(&rect.height, stream)) != IO_NORMAL)
		return checkloadstat(stat);
	// MW-2013-12-05: [[ UnicodeFileFormat ]] If sfv < 7000, then we have just the unnamed
	//   propset here.
	if (version < kMCStackFileFormatVersion_7_0 && addflags & AF_CUSTOM_PROPS)
		if ((stat = loadunnamedpropset_legacy(stream)) != IO_NORMAL)
			return checkloadstat(stat);
	if (addflags & AF_BORDER_WIDTH)
		if ((stat = IO_read_uint1(&borderwidth, stream)) != IO_NORMAL)
			return checkloadstat(stat);
	if (addflags & AF_SHADOW_OFFSET)
		if ((stat = IO_read_int1(&shadowoffset, stream)) != IO_NORMAL)
			return checkloadstat(stat);
	if (addflags & AF_TOOL_TIP)
	{
		// MW-2012-03-09: [[ StackFile5500 ]] If the version is 5.5 and above, then
		//   the tooltip will be encoded in UTF-8 so we must convert if file format
		//   is older.
		// MW-2012-03-13: [[ UnicodeToolTip ]] If the file format is older than 5.5
		//   then convert native to utf-8.
		if (version < kMCStackFileFormatVersion_5_5)
		{
			// MW-2013-11-19: [[ UnicodeFileFormat ]] This code path is only hit if sfv < 5500
			//   so leave as legacy.
			// Read the tooltip, as encoded in its native format
			if ((stat = IO_read_stringref_legacy(tooltip, stream, false)) != IO_NORMAL)
				return checkloadstat(stat);
		}
		else if (version < kMCStackFileFormatVersion_7_0)
		{
			// MW-2013-11-19: [[ UnicodeFileFormat ]] Special-case 5.5 format, read in as UTF-8
			//   formatted.
			// The tooltip should be written out encoded in UTF-8 (not UTF-16)
			if ((stat = IO_read_stringref_legacy_utf8(tooltip, stream)) != IO_NORMAL)
				return checkloadstat(stat);
		}
		else
		{
			// MW-2013-11-19: [[ UnicodeFileFormat ]] sfv >= 7000 so unicode.
			if ((stat = IO_read_stringref_new(tooltip, stream, true)) != IO_NORMAL)
				return checkloadstat(stat);
		}
	}
	if (addflags & AF_ALT_ID)
		if ((stat = IO_read_uint2(&altid, stream)) != IO_NORMAL)
			return checkloadstat(stat);
	if (addflags & AF_INK)
		if ((stat = IO_read_uint1(&ink, stream)) != IO_NORMAL)
			return checkloadstat(stat);
	if (addflags & AF_CANT_SELECT)
		extraflags |= EF_CANT_SELECT;
	if (addflags & AF_NO_FOCUS_BORDER)
		extraflags |= EF_NO_FOCUS_BORDER;
	if (addflags & AF_EXTENDED)
	{
		uint4 t_length;
		stat = IO_read_uint4(&t_length, stream);
		if (stat == IO_NORMAL)
		{
			// The jiggery pokery with length here is to do with oddities surround MCX
			// encryption. We decode with an extra byte at the end, but it won't have
			// been encoded.
			// The upshot is that the inputstream is told about the full length, but
			// we pass t_length - 1 to extendedload (after adjusting for script). We
			// then verify we've read a nice NUL byte at the end.
			MCObjectInputStream *t_stream = nil;
            // SN-2014-03-27 [[ Bug 11993 ]] 7.0 file format doesn't put the nil byte needed for decryption
            // We need to provide the information to the ObjectInputStream
			/* UNCHECKED */ MCStackSecurityCreateObjectInputStream(stream, t_length, version >= kMCStackFileFormatVersion_7_0, t_stream);
			if (version < kMCStackFileFormatVersion_7_0)
			{
				t_length -= 1;
				
				MCAutoStringRef t_script_string;
				stat = checkloadstat(t_stream -> ReadTranslatedStringRef(&t_script_string));
				if (stat == IO_NORMAL)
				{
					// Adjust the remaining length based on the length of the string read
					if (MCStringIsEmpty(*t_script_string))
						t_length -= 1;
					else
						t_length -= MCStringGetLength(*t_script_string) + 1;

					setscript(*t_script_string);
					
					if (!MCStringIsEmpty(*t_script_string))
						getstack() -> securescript(this);
				}
			}

			if (stat == IO_NORMAL && t_length > 0)
				stat = extendedload(*t_stream, version, t_length);

			// Read the implicit nul byte
			if (version < kMCStackFileFormatVersion_7_0 && stat == IO_NORMAL)
			{
				uint1 t_byte;
				stat = checkloadstat(t_stream -> ReadU8(t_byte));
				if (stat == IO_NORMAL && t_byte != 0)
					stat = checkloadstat(IO_ERROR);
			}

			// Make sure we flush the rest of the (unknown) stream
			if (stat == IO_NORMAL)
				stat = checkloadstat(t_stream -> Flush());
			
			delete t_stream;
		}
		
		if (stat != IO_NORMAL)
			return checkloadstat(stat);
	}
	else if (addflags & AF_LONG_SCRIPT)
	{
		MCAutoStringRef t_script_string;
		// MW-2013-11-19: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
		if ((stat = IO_read_stringref_new(&t_script_string, stream, version >= kMCStackFileFormatVersion_7_0, 4)) != IO_NORMAL)
			return checkloadstat(stat);
		
		setscript(*t_script_string);
		
		getstack() -> securescript(this);
	}

	if (addflags & AF_BLEND_LEVEL)
		if ((stat = IO_read_uint1(&blendlevel, stream)) != IO_NORMAL)
			return checkloadstat(stat);

	// MW-2013-03-28: The restrictions byte is no longer relevant due to new
	//   licensing.
	if (version >= kMCStackFileFormatVersion_2_7)
	{
		uint1 t_restrictions;
		if ((stat = IO_read_uint1(&t_restrictions, stream)) != IO_NORMAL)
			return checkloadstat(stat);
	}

	// MW-2012-02-19: [[ SplitTextAttrs ]] Now that we've read the extended props
	//   it is safe to process the font index.
	if (t_has_font_index)
	{
		// MW-2012-02-17: [[ LogFonts ]] If the object is not a stack then
		//   we can load the font attrs now (since we have a font-table).
		//   Otherwise we store the index, and the stack save method will
		//   resolve after the font table is loaded. (Note we leave F_FONT set
		//   in the stack case, so it knows to resolve later!).
		if (gettype() != CT_STACK)
		{
			flags &= ~F_FONT;
			loadfontattrs(t_font_index);
		}
		else
			s_last_font_index = t_font_index;
	}
	else
		flags &= ~F_FONT;

	return IO_NORMAL;
}

IO_stat MCObject::save(IO_handle stream, uint4 p_part, bool p_force_ext, uint32_t p_version)
{
	IO_stat stat;
	uint2 i;
	bool t_extended;
	t_extended = p_version >= kMCStackFileFormatVersion_2_7 && p_force_ext;

	// Check whether there are any custom properties with array values and if so, force extension
	if (p_version < kMCStackFileFormatVersion_7_0 && hasarraypropsets_legacy())
		t_extended = true;

	// MW-2008-10-28: [[ ParentScripts ]] Make sure we mark this as extended if there
	//   is a non-NULL parent_script
	if (parent_script != NULL)
		t_extended = true;

	// MW-2009-08-24: [[ Bitmap Effects ]] If we are a control and we have bitmap effects
	//   then we are extended.
	// MW-2011-11-24: [[ LayerMode Save ]] If we are a control and have non-static layermode
	//   then we are extended.
	if (gettype() >= CT_GROUP)
		if (static_cast<MCControl *>(this) -> getbitmapeffects() != NULL ||
			static_cast<MCControl *>(this) -> layer_getmodehint() != kMCLayerModeHintStatic)
			t_extended = true;

	// MW-2012-02-19: [[ SplitTextAttrs ]] If we need font flags, we need to be extended.
	if (needtosavefontflags(p_version))
		t_extended = true;

	// MW-2012-02-19: [[ SplitTextAttrs ]] Work out whether we need a font record.
	bool t_need_font;
	t_need_font = needtosavefontrecord(p_version);

	uint4 t_written_id;
	if (p_part != 0)
		t_written_id = 0;
	else
		t_written_id = obj_id;

	// If p_part != 0 it means we are saving a card or one specific control on a card.
	// In this case, we write the object id as 0, since it will be re-assigned when
	// reconstructed.
	//
	if ((stat = IO_write_uint4(t_written_id, stream)) != IO_NORMAL)
		return stat;
	
	// MW-2013-11-19: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
	if ((stat = IO_write_nameref_new(getname(), stream, p_version >= kMCStackFileFormatVersion_7_0)) != IO_NORMAL)
		return stat;

	if (!MCStringIsEmpty(_script))
		flags |= F_SCRIPT;
	
	uint32_t t_old_flags;
	t_old_flags = flags;

	// MW-2012-02-19: [[ SplitTextAttrs ]] If we need a font record, then set the flag.
	if (t_need_font)
		flags |= F_FONT;

	uint2 addflags = npatterns;
	if (t_extended)
		addflags |= AF_EXTENDED;
	
	// MW-2013-12-05: [[ UnicodeFileFormat ]] If sfv < 7000 then we need to encode for
	//   long scripts, and put extended data after it.
	if (p_version < kMCStackFileFormatVersion_7_0)
	{
		if ((flags & F_SCRIPT && MCStringGetLength(_script) >= MAXUINT2) || t_extended)
		{
			addflags |= AF_LONG_SCRIPT;
			flags &= ~F_SCRIPT;
		}
	}
	
	stat = IO_write_uint4(flags, stream);
	
	if (p_version < kMCStackFileFormatVersion_7_0)
	{
		if (addflags & AF_LONG_SCRIPT && !MCStringIsEmpty(_script))
			flags |= F_SCRIPT;
	}
	
	flags = t_old_flags;

	if (stat != IO_NORMAL)
		return stat;

	// MW-2012-02-19: [[ SplitTextAttrs ]] Serialize a font record if we need to.
	if (t_need_font)
	{
		// MW-2012-02-17: [[ LogFonts ]] Delegate to 'savefontattrs()' to compute which
		//   fontindex the object should use.
		if ((stat = IO_write_uint2(savefontattrs(p_version), stream)) != IO_NORMAL)
			return stat;
		if ((stat = IO_write_uint2(fontheight, stream)) != IO_NORMAL)
			return stat;
	}
	
	// MW-2013-11-19: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
	if (flags & F_SCRIPT && !(addflags & AF_LONG_SCRIPT))
	{
        getstack() -> unsecurescript(this);
        stat = IO_write_stringref_new(_script, stream, p_version >= kMCStackFileFormatVersion_7_0);
		getstack() -> securescript(this);
		if (stat != IO_NORMAL)
			return stat;
	}
	
	if ((stat = IO_write_uint2(dflags, stream)) != IO_NORMAL)
		return stat;
	if ((stat = IO_write_uint2(ncolors, stream)) != IO_NORMAL)
		return stat;
	for (i = 0 ; i < ncolors ; i++)
	{
		if ((stat = IO_write_mccolor(colors[i], stream)) != IO_NORMAL)
			return stat;
		// MW-2013-11-19: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
		if ((stat = IO_write_stringref_new(colornames[i] != nil ? colornames[i] : kMCEmptyString, stream, p_version >= kMCStackFileFormatVersion_7_0)) != IO_NORMAL)
			return stat;
	}
	if (props != NULL)
		addflags |= AF_CUSTOM_PROPS;
	if (borderwidth != DEFAULT_BORDER)
		addflags |= AF_BORDER_WIDTH;
	if (shadowoffset != DEFAULT_SHADOW)
		addflags |= AF_SHADOW_OFFSET;
	if (!MCStringIsEmpty(tooltip))
		addflags |= AF_TOOL_TIP;
	if (altid != 0)
		addflags |= AF_ALT_ID;
	if (ink != GXcopy)
		addflags |= AF_INK;

//---- New in 2.7
	if (p_version >= kMCStackFileFormatVersion_2_7)
	{
		if (blendlevel != 100)
			addflags |= AF_BLEND_LEVEL;
	}
//----

	if (extraflags & EF_CANT_SELECT)
		addflags |= AF_CANT_SELECT;
	if (extraflags & EF_LINK_COLORS)
		addflags |= AF_LINK_COLORS;
	if (extraflags & EF_NO_FOCUS_BORDER)
		addflags |= AF_NO_FOCUS_BORDER;

	if ((stat = IO_write_uint2(addflags, stream)) != IO_NORMAL)
		return stat;
	for (i = 0 ; i < npatterns ; i++)
		if ((stat = IO_write_uint4(patterns[i].id, stream)) != IO_NORMAL)
			return stat;
	// MW-2012-02-22; [[ NoScrollSave ]] Adjust the rect by the current group offset.
	if ((stat = IO_write_int2(rect.x + MCGroupSaveOffset::Get() . x, stream)) != IO_NORMAL)
		return stat;
	if ((stat = IO_write_int2(rect.y + MCGroupSaveOffset::Get() . y, stream)) != IO_NORMAL)
		return stat;
	if ((stat = IO_write_uint2(rect.width, stream)) != IO_NORMAL)
		return stat;
	if ((stat = IO_write_uint2(rect.height, stream)) != IO_NORMAL)
		return stat;
	if (p_version < kMCStackFileFormatVersion_7_0 && addflags & AF_CUSTOM_PROPS)
		if ((stat = saveunnamedpropset_legacy(stream)) != IO_NORMAL)
			return stat;
	if (addflags & AF_BORDER_WIDTH)
		if ((stat = IO_write_uint1(borderwidth, stream)) != IO_NORMAL)
			return stat;
	if (addflags & AF_SHADOW_OFFSET)
		if ((stat = IO_write_int1(shadowoffset, stream)) != IO_NORMAL)
			return stat;
	if (addflags & AF_TOOL_TIP)
	{
		// MW-2012-03-09: [[ StackFile5500 ]] If the version is 5.5 and above, then
		//   the tooltip will be encoded in UTF-8 so we must convert for earlier
		//   versions.
		// MW-2012-03-13: [[ UnicodeToolTip ]] If the file format is older than 5.5
		//   then convert utf-8 to native before saving.
		if (p_version < kMCStackFileFormatVersion_5_5)
		{
			// MW-2013-11-19: [[ UnicodeFileFormat ]] sfv < 5500, so native output.
            // Tooltip is encoded in the native format
            if ((stat = IO_write_stringref_legacy(tooltip, stream, false)) != IO_NORMAL)
				return stat;
		}
		else if (p_version < kMCStackFileFormatVersion_7_0)
		{
			// MW-2013-11-19: [[ UnicodeFileFormat ]] Special-case 5.5 format - uses UTF-8.
			// Tooltip is encoded as UTF-8
			if ((stat = IO_write_stringref_legacy_utf8(tooltip, stream)) != IO_NORMAL)
				return stat;
		}
		else
		{
			// MW-2013-11-19: [[ UnicodeFileFormat ]] sfv >= 7000, so use unicode.
			if ((stat = IO_write_stringref_new(tooltip, stream, true)) != IO_NORMAL)
				return stat;
		}
	}
	if (addflags & AF_ALT_ID)
		if ((stat = IO_write_uint2(altid, stream)) != IO_NORMAL)
			return stat;

//---- New in 2.7
	uint1 t_converted_ink;
	if (p_version >= kMCStackFileFormatVersion_2_7)
		t_converted_ink = ink;
	else
		t_converted_ink = ink >= 0x19 ? GXcopy : ink;
//----

	if (addflags & AF_INK)
		if ((stat = IO_write_uint1(t_converted_ink, stream)) != IO_NORMAL)
			return stat;

	// MW-2013-12-05: [[ UnicodeFileFormat ]] If sfv < 7000 then here we write
	//   longscript or script+extended. Otherwise we just write out the extended area.
	if (p_version < kMCStackFileFormatVersion_7_0)
	{
		if (t_extended)
		{
			uint4 t_length_offset;

			t_length_offset = MCS_tell(stream);

			stat = IO_write_uint4(t_length_offset, stream);

			if (stat == IO_NORMAL)
			{
				MCObjectOutputStream *t_stream = nil;
				/* UNCHECKED */ MCStackSecurityCreateObjectOutputStream(stream, t_stream);
				getstack() -> unsecurescript(this);
				stat = t_stream -> WriteStringRefNew(_script, false);
				getstack() -> securescript(this);
				if (stat == IO_NORMAL)
					stat = extendedsave(*t_stream, p_part, p_version);
				if (stat == IO_NORMAL)
					stat = t_stream -> Flush(true);
				
				delete t_stream;
			}
			if (stat == IO_NORMAL)
				stat = IO_write_uint1(0, stream);
			if (stat == IO_NORMAL)
			{
				uint4 t_cur_offset;
				
				t_cur_offset = MCS_tell(stream);

				uint4 t_length;
				t_length = MCSwapInt32HostToNetwork(t_cur_offset - t_length_offset - 4);

				stat = MCS_writeat(&t_length, sizeof(uint4), t_length_offset, stream);
			}
			if (stat != IO_NORMAL)
				return stat;
		}
		else if (addflags & AF_LONG_SCRIPT)
		{
			// MW-2013-11-19: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
			getstack() -> unsecurescript(this);
			stat = IO_write_stringref_new(_script, stream, p_version >= kMCStackFileFormatVersion_7_0, 4);
			getstack() -> securescript(this);
			if (stat != IO_NORMAL)
				return stat;
		}
	}
	else
    {
		if (t_extended)
		{
			uint4 t_length_offset;
			t_length_offset = MCS_tell(stream);
			stat = IO_write_uint4(t_length_offset, stream);
			if (stat == IO_NORMAL)
			{
				MCObjectOutputStream *t_stream = nil;
				/* UNCHECKED */ MCStackSecurityCreateObjectOutputStream(stream, t_stream);
				if (stat == IO_NORMAL)
					stat = extendedsave(*t_stream, p_part, p_version);
				if (stat == IO_NORMAL)
					stat = t_stream -> Flush(true);
				delete t_stream;
			}
			if (stat == IO_NORMAL)
			{
				uint4 t_cur_offset;
				
				t_cur_offset = MCS_tell(stream);
				
				uint4 t_length;
				t_length = MCSwapInt32HostToNetwork(t_cur_offset - t_length_offset - 4);
				
				stat = MCS_writeat(&t_length, sizeof(uint4), t_length_offset, stream);
			}
			if (stat != IO_NORMAL)
				return stat;
        }
	}

//---- New in 2.7
	if (p_version >= kMCStackFileFormatVersion_2_7)
	{
		if (addflags & AF_BLEND_LEVEL)
			if ((stat = IO_write_uint1(blendlevel, stream)) != IO_NORMAL)
				return stat;

		// Write out the restrictions byte as if it were (old-style) Enterprise.
		// This ensures the stackfile can still be opened in older versions.
		uint1 t_restrictions;
		t_restrictions = 6;
		t_restrictions |= (~t_restrictions) << 4;

		// Mix the restrictions byte into the form expected by older engines (otherwise
		// they will fail to load).
		uint4 x;
		x = t_restrictions | (t_restrictions << 8);
		x |= x << 16;
		x ^= (t_written_id | ((65535 - t_written_id) << 16)) ^ flags;
		t_restrictions = ((x >> 24) & 0x88) | (x & 0x60) | ((x & 0x1100) >> 8) | ((x & 0x060000) >> 16);
	
		if ((stat = IO_write_uint1(t_restrictions, stream)) != IO_NORMAL)
			return stat;
	}
//----

	return IO_NORMAL;
}

IO_stat MCObject::defaultextendedload(MCObjectInputStream& p_stream, uint32_t p_version, uint4 p_remaining)
{
	IO_stat t_stat;
	t_stat = IO_NORMAL;

	if (p_remaining > 0)
	{
		uint4 t_flags, t_length, t_header_size;
		t_stat = checkloadstat(p_stream . ReadTag(t_flags, t_length, t_header_size));
		if (t_stat == IO_NORMAL)
			t_stat = checkloadstat(p_stream . Mark());
		if (t_stat == IO_NORMAL)
			t_stat = checkloadstat(p_stream . Skip(t_length));
		if (t_stat == IO_NORMAL)
			p_remaining -= t_length + t_header_size;
	}

	if (t_stat == IO_NORMAL)
		t_stat = MCObject::extendedload(p_stream, p_version, p_remaining);

	return t_stat;
}

IO_stat MCObject::defaultextendedsave(MCObjectOutputStream& p_stream, uint4 p_part, uint32_t p_version)
{
	IO_stat t_stat;
	t_stat = checkloadstat(p_stream . WriteTag(0, 0));
	if (t_stat == IO_NORMAL)
		t_stat = MCObject::extendedsave(p_stream, p_part, p_version);

	return t_stat;
}

IO_stat MCObject::extendedsave(MCObjectOutputStream& p_stream, uint4 p_part, uint32_t p_version)
{
	// First calculate the size of the array custom property data
	uint32_t t_prop_size;
	t_prop_size = 0;
	
	if (p_version < kMCStackFileFormatVersion_7_0)
		t_prop_size += measurearraypropsets_legacy();

	// Calculate the tag to write out
	uint32_t t_flags;
	t_flags = 0;

	uint32_t t_size;
	t_size = 0;

	if (t_prop_size != 0)
	{
		t_flags |= OBJECT_EXTRA_ARRAYPROPS;

		// We append an additional '0' to the end of the list of props for termination.
		t_size += t_prop_size + 4;
	}

	if (parent_script != NULL)
	{
		t_flags |= OBJECT_EXTRA_PARENTSCRIPT;
		
		// Parent scripts are written out as:
		//   uint8 count
		//   uint8 index
		//   if (index & (1 << 7))
		//     uint32 id
		//     cstring stack
		//     cstring mainstack
        
        // in 5.5 format, the length of the string + 1 (for nul char) is written out,
        // whereas in 7.0 we write out the 32-bit length and then the string.
        
        // AL-2014-07-31: [[ Bug 13043 ]] It is possible for utf8 string length to be different
        // here from the char count of the string.
        // SN-2014-10-27: [[ Bug 13554 ]] String length calculation refactored
        t_size += 1 + 1 + 4
                + p_stream . MeasureStringRefNew(MCNameGetString(parent_script -> GetParent() -> GetObjectStack()), p_version >= kMCStackFileFormatVersion_7_0)
                + p_stream . MeasureStringRefNew(kMCEmptyString, p_version >= kMCStackFileFormatVersion_7_0);
	}

	// MW-2009-09-24: Slight oversight on my part means that there is no record
	//   in place for 'control' only fields. There have never been any of these
	//   before until the addition of bitmap effects. Therefore we write them out
	//   in the object record.
	MCBitmapEffects *t_bitmap_effects;
	t_bitmap_effects = gettype() >= CT_GROUP ? static_cast<MCControl *>(this) -> getbitmapeffects() : NULL;
	if (t_bitmap_effects != NULL)
	{
		t_flags |= OBJECT_EXTRA_BITMAPEFFECTS;
		t_size += MCBitmapEffectsWeigh(t_bitmap_effects);
	}

	// MW-2011-11-24: [[ LayerMode Save ]] If we are a control, and have a layerMode that
	//   is not static, we need an extra byte.
	if (gettype() >= CT_GROUP && static_cast<MCControl *>(this) -> layer_getmodehint() != kMCLayerModeHintStatic)
	{
		t_flags |= OBJECT_EXTRA_LAYERMODE;
		t_size += 1;
	}

	// MW-2012-02-19: [[ SplitTextAttrs ]] If we need to save the font flags, then make
	//   sure we include it in the tag flags.
	if (needtosavefontflags(p_version))
	{
		t_flags |= OBJECT_EXTRA_FONTFLAGS;
		t_size += 1;
	}
    
    // Do we need to saving theming information?
    MCAutoStringRef t_theme_string;
    MCAutoStringRef t_theme_type_string;
    if (m_theme != kMCInterfaceThemeEmpty || m_theme_type != kMCPlatformControlTypeGeneric)
    {
        t_flags |= OBJECT_EXTRA_THEME_INFO;
        
        // Calculate the size of the serialised data
        MCExecContext ctxt;
        MCExecValue t_value;
        
        MCExecFormatEnum(ctxt, kMCInterfaceThemeTypeInfo, m_theme, t_value);
        if (t_value.type != kMCExecValueTypeStringRef)
            return IO_ERROR;
        t_size += p_stream.MeasureStringRefNew(t_value.stringref_value, p_version >= kMCStackFileFormatVersion_7_0);
        t_theme_string.Give(t_value.stringref_value);
        
        MCExecFormatEnum(ctxt, kMCInterfaceThemeControlTypeTypeInfo, m_theme_type, t_value);
        if (t_value.type != kMCExecValueTypeStringRef)
            return IO_ERROR;
        t_size += p_stream.MeasureStringRefNew(t_value.stringref_value, p_version >= kMCStackFileFormatVersion_7_0);
        t_theme_type_string.Give(t_value.stringref_value);
    }

	// If the tag is of zero length, write nothing.
	if (t_size == 0)
		return IO_NORMAL;

	// Otherwise write out stuff
	IO_stat t_stat;
	t_stat = p_stream . WriteTag(t_flags, t_size);
	
	if (t_stat == IO_NORMAL && (t_flags & OBJECT_EXTRA_ARRAYPROPS) != 0)
		t_stat = savearraypropsets_legacy(p_stream);
	
	if (t_stat == IO_NORMAL && (t_flags & OBJECT_EXTRA_PARENTSCRIPT) != 0)
	{
		t_stat = p_stream . WriteU8(1);
		if (t_stat == IO_NORMAL)
			t_stat = p_stream . WriteU8(128 + 0);
		if (t_stat == IO_NORMAL)
			t_stat = p_stream . WriteU32(parent_script -> GetParent() -> GetObjectId());
		// MW-2013-12-05: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
		if (t_stat == IO_NORMAL)
			t_stat = p_stream . WriteNameRefNew(parent_script -> GetParent() -> GetObjectStack(), p_version >= kMCStackFileFormatVersion_7_0);
		// MW-2013-12-05: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
		if (t_stat == IO_NORMAL)
			t_stat = p_stream . WriteStringRefNew(kMCEmptyString, p_version >= kMCStackFileFormatVersion_7_0); // was mainstack reference
	}

	if (t_stat == IO_NORMAL && (t_flags & OBJECT_EXTRA_BITMAPEFFECTS) != 0)
		t_stat = MCBitmapEffectsPickle(t_bitmap_effects, p_stream);

	// MW-2011-11-24: [[ LayerMode Save ]] If we are a control, with non-static layerMode then
	//   write out the mode as a byte.
	if (t_stat == IO_NORMAL && (t_flags & OBJECT_EXTRA_LAYERMODE) != 0)
		t_stat = p_stream . WriteU8(static_cast<MCControl *>(this) -> layer_getmodehint());

	// MW-2012-02-19: [[ SplitTextAttrs ]] If we have partial font settings, or are unicode with
	//   no font settings we need to write out font flags.
	if (t_stat == IO_NORMAL && (t_flags & OBJECT_EXTRA_FONTFLAGS) != 0)
	{
		// Write out the three persistent font flags.
		t_stat = p_stream . WriteU8(m_font_flags & (FF_HAS_ALL_FATTR));
	}
    
    if (t_stat == IO_NORMAL && (t_flags & OBJECT_EXTRA_THEME_INFO))
    {
        // Write out the theme name and theming type
        t_stat = p_stream.WriteStringRefNew(*t_theme_string, p_version >= kMCStackFileFormatVersion_7_0);
        if (t_stat == IO_NORMAL)
            t_stat = p_stream.WriteStringRefNew(*t_theme_type_string, p_version >= kMCStackFileFormatVersion_7_0);
    }

	return IO_NORMAL;
}

IO_stat MCObject::extendedload(MCObjectInputStream& p_stream, uint32_t version, uint4 p_length)
{
	if (p_length == 0)
		return IO_NORMAL;

	IO_stat t_stat;

	uint32_t t_flags, t_length, t_header_length;
	t_stat = p_stream . ReadTag(t_flags, t_length, t_header_length);

	if (t_stat == IO_NORMAL)
		t_stat = p_stream . Mark();

	if (t_stat == IO_NORMAL && (t_flags & OBJECT_EXTRA_ARRAYPROPS) != 0)
		t_stat = loadarraypropsets_legacy(p_stream);

	if (t_stat == IO_NORMAL && (t_flags & OBJECT_EXTRA_PARENTSCRIPT) != 0)
	{
		uint8_t t_count;
		t_stat = p_stream . ReadU8(t_count);

		uint8_t t_index;
		if (t_stat == IO_NORMAL)
			t_stat = p_stream . ReadU8(t_index);

		uint32_t t_id;
		if (t_stat == IO_NORMAL)
			t_stat = p_stream . ReadU32(t_id);
		
		// MW-2013-12-05: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
		MCNameRef t_stack;
		t_stack = NULL;
		if (t_stat == IO_NORMAL)
			t_stat = p_stream . ReadNameRefNew(t_stack, version >= kMCStackFileFormatVersion_7_0);
		
		// MW-2013-12-05: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
		// This is no longer used, but might remain in older stackfiles.
		MCAutoStringRef t_mainstack;
		if (t_stat == IO_NORMAL)
			t_stat = p_stream . ReadStringRefNew(&t_mainstack, version >= kMCStackFileFormatVersion_7_0);

		if (t_stat == IO_NORMAL)
		{
            if (!setparentscript_onload(t_id, t_stack))
            {
                t_stat = IO_ERROR;
            }
        }

		MCValueRelease(t_stack);
	}
	
	// OXT-Beyond: Only a control has bitmap effects and a layerMode, and the
	//   engine writes them only for one (extendedsave). A damaged stack file
	//   can give them to a stack or a card, which this then wrote into as if
	//   it were a control: into a stack's list of substacks, which it then
	//   deleted through. Read them, as before, and keep them only for a
	//   control.
	if (t_stat == IO_NORMAL && (t_flags & OBJECT_EXTRA_BITMAPEFFECTS) != 0)
	{
		MCBitmapEffectsRef t_effects;
		t_effects = NULL;
		t_stat = MCBitmapEffectsUnpickle(t_effects, p_stream);
		if (t_stat == IO_NORMAL && gettype() >= CT_GROUP)
			static_cast<MCControl *>(this) -> setbitmapeffects(t_effects);
		else
			MCBitmapEffectsClear(t_effects);
	}
	
	// MW-2011-11-24: [[ LayerMode Save ]] If a layerMode byte is present then read it
	//   in.
	if (t_stat == IO_NORMAL && (t_flags & OBJECT_EXTRA_LAYERMODE) != 0)
	{
		uint8_t t_mode_hint;
		t_stat = p_stream . ReadU8(t_mode_hint);
		if (t_stat == IO_NORMAL && gettype() >= CT_GROUP)
			static_cast<MCControl *>(this) -> layer_setmodehint((MCLayerModeHint)t_mode_hint);
	}

	// MW-2012-02-19: [[ SplitTextAttrs ]] If a font-flag byte is present then
	//   load and apply to m_font_flags. Notice that we clear the existing flags
	//   as they may have been set as a result of detection of a F_FONT flag, but
	//   the presence of this record supercedes that.
	if (t_stat == IO_NORMAL && (t_flags & OBJECT_EXTRA_FONTFLAGS) != 0)
	{
		uint8_t t_font_flags;
		t_stat = p_stream . ReadU8(t_font_flags);
		if (t_stat == IO_NORMAL)
			m_font_flags = (t_font_flags & ~FF_HAS_ALL_FATTR) | (t_font_flags & FF_HAS_ALL_FATTR);
	}

    if (t_stat == IO_NORMAL && (t_flags & OBJECT_EXTRA_THEME_INFO) != 0)
    {
        MCAutoStringRef t_theme_string;
        MCAutoStringRef t_theme_type_string;
        t_stat = p_stream.ReadStringRefNew(&t_theme_string, version >= kMCStackFileFormatVersion_7_0);
        if (t_stat == IO_NORMAL)
            t_stat = p_stream.ReadStringRefNew(&t_theme_type_string, version >= kMCStackFileFormatVersion_7_0);
        
        if (t_stat == IO_NORMAL)
        {
            // Parse the theme name and theme type
            MCExecContext ctxt;
            MCExecValue t_value;
            intenum_t t_result;
            t_value.type = kMCExecValueTypeStringRef;
            
            t_value.stringref_value = MCValueRetain(*t_theme_string);
            MCExecParseEnum(ctxt, kMCInterfaceThemeTypeInfo, t_value, t_result);
            if (ctxt.HasError())
            {
                t_result = kMCInterfaceThemeEmpty;
                ctxt.IgnoreLastError();
            }
            m_theme = MCInterfaceTheme(t_result);
            
            t_value.stringref_value = MCValueRetain(*t_theme_type_string);
            MCExecParseEnum(ctxt, kMCInterfaceThemeControlTypeTypeInfo, t_value, t_result);
            if (ctxt.HasError())
            {
                t_result = kMCPlatformControlTypeGeneric;
                ctxt.IgnoreLastError();
            }
            m_theme_type = MCPlatformControlType(t_result);
        }
    }
    
	if (t_stat == IO_NORMAL)
		t_stat = p_stream . Skip(t_length);

	return t_stat;
}

bool MCObject::setparentscript_onload(uint32_t p_id, MCNameRef p_stack)
{
    parent_script = MCParentScript::Acquire(this, p_id, p_stack);
    if (parent_script == NULL)
    {
        return false;
    }
    
    s_loaded_parent_script_reference = true;
    
    return true;
}

// MW-2008-10-28: [[ ParentScripts ]] This method attempts to resolve the
//   parentscript reference for this object (if any).
// MW-2013-05-30: [[ InheritedPscripts ]] This method returns false if there
//   was not enough memory to complete the resolution.
bool MCObject::resolveparentscript(void)
{
	// If there is no parent script, just return.
	if (parent_script == NULL)
		return true;

	// Get the underlying parent script object.
	MCParentScript *t_script;
	t_script = parent_script -> GetParent();

	// If the parent script is blocked, just return
	if (t_script -> IsBlocked())
		return true;

	// We have a parent script, so use MCdispatcher to try and find the
	// stack.
	MCStack *t_stack;
	t_stack = getstack() -> findstackname(t_script -> GetObjectStack());

	// Next search for the control we need.
	MCObject *t_object;
	t_object = NULL;
	if (t_stack != NULL)
    {
        if (t_script -> GetObjectId() != 0)
            t_object = t_stack -> getcontrolid(CT_BUTTON, t_script -> GetObjectId(), true);
        else
            t_object = t_stack;
    }

	// If we found a control, resolve the parent script. Otherwise block it.
	if (t_object != NULL &&
        t_object != this)
	{
		t_script -> Resolve(t_object);

		// MW-2015-05-30: [[ InheritedPscripts ]] Next we must ensure the
		//   existence of the inheritence hierarchy, so resolve the parentScript's
		//   parentScript.
		if (!t_object -> resolveparentscript())
			return false;

		// MW-2015-05-30: [[ InheritedPscripts ]] And then make sure it creates its
		//   super-use chain.
		if (!parent_script -> Inherit())
			return false;
	}
	else
		t_script -> Block();

	return true;
}

// MW-2009-02-02: [[ Improved image search ]]
// This method implements the new image search order for objects, taking into account
// the behavior hierarchy. We first search the behavior chain's for successive ancestors
// of the object, up to and including its stack. If this fails, fall back to the original
// search.
MCImage *MCObject::resolveimage(MCStringRef p_name, uint4 p_image_id)
{
	// If the name string ptr is nil, then this is an id search.
	bool t_is_id;
	t_is_id = false;
	if (p_name == nil)
		t_is_id = true;

	MCControl *t_control;
	t_control = NULL;
	
	// Start with the behavior chain of the object itself.
	MCObject *t_target;
	t_target = this;

	// OK-2009-03-13: [[Bug 7742]] - Crash when copying text containing an imageSource character to another application
	while (t_target != NULL)
	{
		// Loop up the behavior chain of the current target.
		MCParentScript *t_behavior;
		t_behavior = t_target -> getparentscript();
		while(t_behavior != NULL)
		{
			// Fetch the behavior's resolved object - if there is none then
			// we are done.
			MCObject *t_behavior_object;
			t_behavior_object = t_behavior -> GetObject();
			if (t_behavior_object == NULL)
				break;
			
			// Fetch the behavior object's owning stack.
			MCStack *t_behavior_stack;
			t_behavior_stack = t_behavior_object -> getstack();
			
			// Search for the image id on the behavior's stack, breaking if
			// we are successful.
			if (t_is_id)
				t_control = t_behavior_stack -> getcontrolid(CT_IMAGE, p_image_id, true);
			else
			{
				MCNewAutoNameRef t_name;
				/* UNCHECKED */ MCNameCreate(p_name, &t_name);
				t_control = t_behavior_stack -> getcontrolname(CT_IMAGE, *t_name);
			}
			if (t_control != NULL)
				break;

			// MW-2013-05-30: [[ InheritedPscripts ]] Step to the next behavior
			//   in the chain.
			t_behavior = t_behavior_object -> getparentscript();
		}
		
		// If we found the control, break.
		if (t_control != NULL)
			break;
		
		// If the current target is a stack, we are done.
		if (t_target -> gettype() == CT_STACK)
			break;
		
		// Otherwise, iterate up the owner chain
		t_target = t_target -> parent;
	}
	
	// If we didn't find the control, then fallback to the old resolution
	// mechanism.
	if (t_control == NULL)
	{
		if (t_is_id)
			t_control = static_cast<MCControl *>(getstack() -> getobjid(CT_IMAGE, p_image_id));
		else
		{
			MCNewAutoNameRef t_name;
			/* UNCHECKED */ MCNameCreate(p_name, &t_name);
			t_control = static_cast<MCControl *>(getstack() -> getobjname(CT_IMAGE, *t_name));
		}
	}
	
	return static_cast<MCImage *>(t_control);
}

MCImage *MCObject::resolveimageid(uint32_t p_id)
{
	return resolveimage(nil, p_id);
}

MCImage *MCObject::resolveimagename(MCStringRef p_name)
{
	return resolveimage(p_name, 0);
}

///////////////////////////////////////////////////////////////////////////////

// IM-2013-10-17: [[ FullscreenMode ]] Removed struct fields not related to image masks
struct object_mask_info
{
	// IM-2013-10-17: [[ FullscreenMode ]] The mask image bitmap
	MCImageBitmap *image;

	// MM-2012-10-03: [[ ResIndependence ]] The scale of the mask.
	MCGFloat scale;

	// IM-2013-10-17: [[ FullscreenMode ]] top-left corner of the mask image in stack coords
	MCPoint origin;
	
	// This is freed after processing.
	MCImageBitmap *temp_bitmap;
};

// This method computes as small an non-transparent rect as it can for the
// given shape.
static MCRectangle compute_objectshape_rect(MCObjectShape& p_shape)
{
	if (p_shape . type == kMCObjectShapeEmpty)
		return MCU_make_rect(0, 0, 0, 0);
	
	if (p_shape . type == kMCObjectShapeRectangle)
		return MCU_intersect_rect(p_shape . bounds, p_shape . rectangle);
	
	if (p_shape . type == kMCObjectShapeMask)
	{
		MCImageBitmap *t_mask;
		t_mask = p_shape . mask . bits;
		
		// IM-2013-10-17: [[ ResIndependence ]] Apply image scale factor when computing rect
		MCGFloat t_scale;
		t_scale = p_shape . mask . scale == 0.0 ? 1.0 : p_shape . mask . scale;
		
		MCRectangle t_mask_rect;
		t_mask_rect = MCRectangleMake(p_shape . mask . origin . x, p_shape . mask . origin . y, ceilf(p_shape . mask . bits -> width / t_scale), ceilf(p_shape . mask . bits -> height) / t_scale);
		
		return MCU_intersect_rect(p_shape . bounds, t_mask_rect);
	}

	// Must be complex.
	return p_shape . bounds;
}

// This method computes the mask details for a given shape, rasterizing the object
// if necessary in the process.
static void compute_objectshape_mask(MCObject *p_object, const MCObjectShape& p_shape, const MCRectangle& p_rect, uint32_t p_threshold, object_mask_info& r_mask)
{
	// Make sure everything is 0.
	memset(&r_mask, 0, sizeof(r_mask));
	
	// IM-2013-10-17: [[ FullscreenMode ]] Only compute the mask for images & complex shapes
	MCAssert(p_shape . type != kMCObjectShapeRectangle);
	
	if (p_shape . type == kMCObjectShapeMask)
	{
		// IM-2013-10-17: [[ FullscreenMode ]] Simplified mask info
		r_mask . scale = p_shape . mask . scale == 0.0 ? 1.0 : p_shape . mask . scale;
		r_mask . image = p_shape . mask . bits;
		r_mask . origin = p_shape . mask . origin;
		
		return;
	}
	
	// We should only ever get here if the object is a control!
	assert(p_object -> gettype() >= CT_GROUP);
	
	// Otherwise we are in the complex case and must rasterize and extract a
	// temporary mask.
	
	// IM-2013-10-17: [[ FullscreenMode ]] Make sure our rect is clipped to the object rect
	MCRectangle t_rect;
	t_rect = MCU_intersect_rect(p_rect, p_object->getrect());
	
	MCImageBitmap *t_snapshot = nil;
	/* UNCHECKED */ MCImageBitmapCreate(t_rect.width, t_rect.height, t_snapshot);
	MCImageBitmapClear(t_snapshot);

	MCGContextRef t_context = nil;
	/* UNCHECKED */ MCGContextCreateWithPixels(t_snapshot->width, t_snapshot->height, t_snapshot->stride, t_snapshot->data, true, t_context);
	MCGContextTranslateCTM(t_context, -(MCGFloat)t_rect.x, -(MCGFloat)t_rect.y);
	MCGContextClipToRect(t_context, MCRectangleToMCGRectangle(t_rect));

	MCContext *t_gfxcontext = nil;
	/* UNCHECKED */ t_gfxcontext = new (nothrow) MCGraphicsContext(t_context);
	
	// Make sure the object is opened.
	bool t_needs_open;
	t_needs_open = p_object -> getopened() == 0;
	if (t_needs_open)
		p_object -> open();
	
	// Render the object into the context (isolated).
	((MCControl *)p_object) -> draw(t_gfxcontext, t_rect, true, false);
	
	// Close the object if we opened it.
	if (t_needs_open)
		p_object -> close();
	
	delete t_gfxcontext;
	MCGContextRelease(t_context);

	// IM-2013-08-15: [[ ResIndependence ]] Use bitmap as soft mask instead of extracting sharp mask
	r_mask . temp_bitmap = t_snapshot;
	
	// Now set up the mask structure.
	// IM-2013-10-17: [[ FullscreenMode ]] Simplified mask info
	/* OVERHAUL - REVISIT: we should render at the device scale */
	r_mask . scale = 1.0;
	// IM-2013-11-22: [[ Bug 11494 ]] Set the object mask to our new snapshot image
	r_mask . image = r_mask . temp_bitmap;
	r_mask . origin = MCPointMake(t_rect.x, t_rect.y);

	return;
}

// Returns true if any pixels within the given area have opacity at or above
// the threshold level, as the mask against mask test does.
static bool mask_intersects_with_rect(const MCRectangle &p_rect, const object_mask_info &p_mask, uint8_t p_threshold)
{
	MCRectangle t_scaled_rect;
	t_scaled_rect = MCGRectangleGetIntegerBounds(MCGRectangleScale(MCRectangleToMCGRectangle(p_rect), p_mask.scale));

	MCRectangle t_scaled_mask_rect;
	t_scaled_mask_rect = MCRectangleMake(floorf(p_mask.origin.x * p_mask.scale), floorf(p_mask.origin.y * p_mask.scale), p_mask.image->width, p_mask.image->height);
	
	MCRectangle t_rect;
	t_rect = MCU_intersect_rect(t_scaled_rect, t_scaled_mask_rect);
	
	if (t_rect.width == 0 || t_rect.height == 0)
		return false;
	
	// check for opacity in the mask over the given rect
	uint8_t *t_src_ptr;
	t_src_ptr = (uint8_t*)p_mask.image->data;
	t_src_ptr += (t_rect.y - t_scaled_mask_rect.y) * p_mask.image->stride + (t_rect.x - t_scaled_mask_rect.x) * sizeof(uint32_t);
	
	for (uint32_t y = 0; y < t_rect.height; y++)
	{
		uint32_t *t_src_row;
		t_src_row = (uint32_t*)t_src_ptr;
		
		for (uint32_t x = 0; x < t_rect.width; x++)
			if (MCGPixelGetNativeAlpha(*t_src_row++) >= p_threshold)
				return true;
		
		t_src_ptr += p_mask.image->stride;
	}
	
	return false;
}

// Fill the 1bpp scanline buffer, using the nearest pixel to the scaled positions
static void mask_fill_scanline(const object_mask_info &p_mask, uint8_t p_threshold, uint32_t p_y, MCGFloat p_start_x, MCGFloat p_step, uint32_t p_width, uint8_t *p_scanline)
{
	uint32_t *t_src_ptr;
	t_src_ptr = p_mask.image->data;
	
	t_src_ptr += p_y * (p_mask.image->stride / sizeof(uint32_t));
	
	uint32_t t_x;
	t_x = floorf(p_start_x);

	p_start_x -= t_x;
	
	t_src_ptr += t_x;
	
	uint32_t i;
	for(i = 0; i < (p_width & ~7); i += 8)
	{
		uint8_t t_mask;
		t_mask = 0;
		
		if (MCGPixelGetNativeAlpha(t_src_ptr[(uint32_t)floorf(p_start_x)]) >= p_threshold) t_mask |= 1 << 7;
		p_start_x += p_step;
		if (MCGPixelGetNativeAlpha(t_src_ptr[(uint32_t)floorf(p_start_x)]) >= p_threshold) t_mask |= 1 << 6;
		p_start_x += p_step;
		if (MCGPixelGetNativeAlpha(t_src_ptr[(uint32_t)floorf(p_start_x)]) >= p_threshold) t_mask |= 1 << 5;
		p_start_x += p_step;
		if (MCGPixelGetNativeAlpha(t_src_ptr[(uint32_t)floorf(p_start_x)]) >= p_threshold) t_mask |= 1 << 4;
		p_start_x += p_step;
		if (MCGPixelGetNativeAlpha(t_src_ptr[(uint32_t)floorf(p_start_x)]) >= p_threshold) t_mask |= 1 << 3;
		p_start_x += p_step;
		if (MCGPixelGetNativeAlpha(t_src_ptr[(uint32_t)floorf(p_start_x)]) >= p_threshold) t_mask |= 1 << 2;
		p_start_x += p_step;
		if (MCGPixelGetNativeAlpha(t_src_ptr[(uint32_t)floorf(p_start_x)]) >= p_threshold) t_mask |= 1 << 1;
		p_start_x += p_step;
		if (MCGPixelGetNativeAlpha(t_src_ptr[(uint32_t)floorf(p_start_x)]) >= p_threshold) t_mask |= 1 << 0;
		p_start_x += p_step;

		p_scanline[i / 8] = t_mask;
	}
	
	uint32_t t_mask;
	t_mask = 0;
	switch(p_width % 8)
	{
		case 7:
			if (MCGPixelGetNativeAlpha(t_src_ptr[(uint32_t)floorf(p_start_x)]) >= p_threshold) t_mask |= 1 << 1;
			p_start_x += p_step;
		case 6:
			if (MCGPixelGetNativeAlpha(t_src_ptr[(uint32_t)floorf(p_start_x)]) >= p_threshold) t_mask |= 1 << 2;
			p_start_x += p_step;
		case 5:
			if (MCGPixelGetNativeAlpha(t_src_ptr[(uint32_t)floorf(p_start_x)]) >= p_threshold) t_mask |= 1 << 3;
			p_start_x += p_step;
		case 4:
			if (MCGPixelGetNativeAlpha(t_src_ptr[(uint32_t)floorf(p_start_x)]) >= p_threshold) t_mask |= 1 << 4;
			p_start_x += p_step;
		case 3:
			if (MCGPixelGetNativeAlpha(t_src_ptr[(uint32_t)floorf(p_start_x)]) >= p_threshold) t_mask |= 1 << 5;
			p_start_x += p_step;
		case 2:
			if (MCGPixelGetNativeAlpha(t_src_ptr[(uint32_t)floorf(p_start_x)]) >= p_threshold) t_mask |= 1 << 6;
			p_start_x += p_step;
		case 1:
			if (MCGPixelGetNativeAlpha(t_src_ptr[(uint32_t)floorf(p_start_x)]) >= p_threshold) t_mask |= 1 << 7;
			p_start_x += p_step;

			p_scanline[i / 8] = t_mask;
			break;
			
		default:
			break;
	}
}

bool MCObject::intersects(MCObject *p_other, uint32_t p_threshold)
{
	// If the threshold is > 255 then the masks are empty, so no intersection.
	if (p_threshold > 255)
		return false;

	// Fetch the stacks we need.
	MCStack *t_this_stack, *t_other_stack;
	t_this_stack = getstack();
	t_other_stack = p_other -> getstack();

	// If the bounds of the object's don't intersect, then we are done.
	if (MCU_empty_rect(MCU_intersect_rect(t_this_stack -> recttoroot(getrect()), t_other_stack -> recttoroot(p_other -> getrect()))))
		return false;
	
	// If the threshold is 0 then we are doing bounds checking, in which
	// case we intersect, and so are done.
	if (p_threshold == 0)
		return true;
	
	// Next compute the shape of the object. This will give us a rect, mask or
	// complex shape.
	MCObjectShape t_this_shape, t_other_shape;
	/* UNCHECKED */ lockshape(t_this_shape);
	/* UNCHECKED */ p_other -> lockshape(t_other_shape);
	
	// Compute the intersection in screen co-ords.
	// IM-2013-10-17: [[ FullscreenMode ]] Perform transformations & comparisons using MCGRectangles
	MCRectangle t_this_objectshape_rect;
	t_this_objectshape_rect = compute_objectshape_rect(t_this_shape);
	
	MCRectangle t_other_objectshape_rect;
	t_other_objectshape_rect = compute_objectshape_rect(t_other_shape);
	
	MCGRectangle t_this_root_rect;
	MCGRectangle t_other_root_rect;
	
	t_this_root_rect = MCGRectangleApplyAffineTransform(MCRectangleToMCGRectangle(t_this_objectshape_rect), t_this_stack->getroottransform());
	t_other_root_rect = MCGRectangleApplyAffineTransform(MCRectangleToMCGRectangle(t_other_objectshape_rect), t_other_stack->getroottransform());

	MCGRectangle t_root_rect;
	t_root_rect = MCGRectangleIntersection(t_this_root_rect, t_other_root_rect);
	
	bool t_intersects;
	if (MCGRectangleIsEmpty(t_root_rect))
	{
		// If the actual intersection is empty, we don't intersect.
		t_intersects = false;
	}
	else if (t_this_shape . type == kMCObjectShapeRectangle && t_other_shape . type == kMCObjectShapeRectangle)
	{
		// If both shapes are rects, then we are done (they must intersect).
		t_intersects = true;
	}
	else if (t_this_shape . type == kMCObjectShapeRectangle && t_other_shape . type != kMCObjectShapeRectangle)
	{
		// IM-2013-10-17: Add special case handling for image / rect intersection
		MCGRectangle t_other_rect;
		t_other_rect = MCGRectangleApplyAffineTransform(t_root_rect, MCGAffineTransformInvert(t_other_stack->getroottransform()));
		
		MCRectangle t_int_rect;
		t_int_rect = MCGRectangleGetIntegerInterior(t_other_rect);
		
		object_mask_info t_other_mask;
		compute_objectshape_mask(p_other, t_other_shape, t_int_rect, p_threshold, t_other_mask);
		
		t_intersects = mask_intersects_with_rect(t_int_rect, t_other_mask, p_threshold);
		
		// Free the temporary masks that were generated (if any).
		MCImageFreeBitmap(t_other_mask . temp_bitmap);
	}
	else if (t_this_shape . type != kMCObjectShapeRectangle && t_other_shape . type == kMCObjectShapeRectangle)
	{
		// IM-2013-10-17: Add special case handling for image / rect intersection
		MCGRectangle t_this_rect;
		t_this_rect = MCGRectangleApplyAffineTransform(t_root_rect, MCGAffineTransformInvert(t_this_stack->getroottransform()));
		
		MCRectangle t_int_rect;
		t_int_rect = MCGRectangleGetIntegerInterior(t_this_rect);
		
		// The mask is this object's, so a complex shape (a graphic, say) is
		// drawn from this object, not from the rectangle it is tested against.
		object_mask_info t_this_mask;
		compute_objectshape_mask(this, t_this_shape, t_int_rect, p_threshold, t_this_mask);
		
		t_intersects = mask_intersects_with_rect(t_int_rect, t_this_mask, p_threshold);
		
		// Free the temporary masks that were generated (if any).
		MCImageFreeBitmap(t_this_mask . temp_bitmap);
	}
	else
	{
		// IM-2013-10-17: [[ FullscreenMode ]] Perform transformations & comparisons using MCGRectangles
		// Now compute the rects of interest in both the objects.
		
		// IM-2013-10-24: [[ FullscreenMode ]] Use integer rects to avoid mask buffer
		// underruns caused by floating-point rounding errors.
		MCRectangle t_other_rect;
		t_other_rect = MCGRectangleGetIntegerInterior(MCGRectangleApplyAffineTransform(t_root_rect, MCGAffineTransformInvert(t_other_stack->getroottransform())));
		
		MCRectangle t_this_rect;
		t_this_rect = MCGRectangleGetIntegerInterior(MCGRectangleApplyAffineTransform(t_root_rect, MCGAffineTransformInvert(t_this_stack->getroottransform())));
		
		// Now resolve the masks - this may result in a temporary image being
		// generated in <mask>.temp_bits - this is freed at the end.
		object_mask_info t_this_mask, t_other_mask;
		compute_objectshape_mask(this, t_this_shape, t_this_rect, p_threshold, t_this_mask);
		compute_objectshape_mask(p_other, t_other_shape, t_other_rect, p_threshold, t_other_mask);
		
		// IM-2013-10-17: [[ FullscreenMode ]] Use integer bounds when testing pixels
		MCRectangle t_int_rect;
		t_int_rect = MCGRectangleGetIntegerInterior(t_root_rect);
		
		// Now check for intersection by processing a scanline at a time.
		int32_t t_scanline_width;
		t_scanline_width = (t_int_rect . width + 7) / 8;
		
		// We accumulate the normalized mask a scanline at a time.
		uint8_t *t_this_scanline, *t_other_scanline;
		if (!MCMemoryNewArray(t_scanline_width, t_this_scanline) ||
		    !MCMemoryNewArray(t_scanline_width, t_other_scanline))
    {
      return False;
    }
				
		// IM-2013-10-17: [[ FullscreenMode ]] Precompute initial pixel coords & row/column increments
		MCGFloat t_this_x, t_this_y, t_this_x_inc, t_this_y_inc;
		t_this_x = t_this_mask.scale * (t_this_rect.x - t_this_mask.origin.x);
		t_this_y = t_this_mask.scale * (t_this_rect.y - t_this_mask.origin.y);
		t_this_x_inc = t_this_mask.scale * ((MCGFloat)t_this_rect.width / (MCGFloat)t_int_rect.width);
		t_this_y_inc = t_this_mask.scale * ((MCGFloat)t_this_rect.height / (MCGFloat)t_int_rect.height);
		
		// IM-2013-10-17: [[ FullscreenMode ]] Precompute initial pixel coords & row/column increments
		MCGFloat t_other_x, t_other_y, t_other_x_inc, t_other_y_inc;
		t_other_x = t_other_mask.scale * (t_other_rect.x - t_other_mask.origin.x);
		t_other_y = t_other_mask.scale * (t_other_rect.y - t_other_mask.origin.y);
		t_other_x_inc = t_other_mask.scale * ((MCGFloat)t_other_rect.width / (MCGFloat)t_int_rect.width);
		t_other_y_inc = t_other_mask.scale * ((MCGFloat)t_other_rect.height / (MCGFloat)t_int_rect.height);
		
		// Now check for overlap!
		t_intersects = false;
		// IM-2013-05-10: optimize - exit from outer loop if intersect found
		for(int32_t y = 0; !t_intersects && y < t_int_rect . height; y++)
		{
			// Fill the scanline for this.
			mask_fill_scanline(t_this_mask, p_threshold, (uint32_t)floorf(t_this_y), t_this_x, t_this_x_inc, t_int_rect.width, t_this_scanline);
			t_this_y += t_this_y_inc;
			
			// Fill the scanline for other.
			mask_fill_scanline(t_other_mask, p_threshold, (uint32_t)floorf(t_other_y), t_other_x, t_other_x_inc, t_int_rect.width, t_other_scanline);
			t_other_y += t_other_y_inc;
			
			// Check to see if they intersect.
			for(int32_t x = 0; !t_intersects && x < t_scanline_width; x++)
				t_intersects = (t_this_scanline[x] & t_other_scanline[x]) != 0;
		}
		
		// Scanlines aren't needed anymore.
		MCMemoryDeleteArray(t_this_scanline);
		MCMemoryDeleteArray(t_other_scanline);
		
		// Free the temporary masks that were generated (if any).
		MCImageFreeBitmap(t_this_mask . temp_bitmap);
		MCImageFreeBitmap(t_other_mask . temp_bitmap);
	}
	
	p_other -> unlockshape(t_other_shape);
	unlockshape(t_this_shape);
	
	return t_intersects;
}

bool MCObject::lockshape(MCObjectShape& r_shape)
{
	// By default we assume an object is complex - requiring rendering to
	// determine its shape.
	r_shape . type = kMCObjectShapeComplex;
	r_shape . bounds = getrect();
	return true;
}

void MCObject::unlockshape(MCObjectShape& p_shape)
{
}

// MW-2012-02-14: [[ FontRefs ]] New method which maps the object's concrete font
//   on open.
bool MCObject::mapfont(bool recursive)
{
    // This may be called even when the font has already been mapped
    if (m_font != nil)
    {
        if (!inheritfont())
            return true;
        if (!parent)
            return false;
        return parent->mapfont(true);
    }
    
    // MW-2012-02-24: [[ FontRefs ]] Fix a problem with images used as icons.
	//   Images don't use the fontref, so don't do anything if we are an image.

	if (gettype() == CT_IMAGE)
		return false;
	
    // This is only set if an explicitly-set font was found at some point
    bool t_explicit_font;
    t_explicit_font = false;
    
	// MW-2012-03-02: [[ Bug 10044 ]] If the parent isn't open, then we won't have a
	//   font. This causes problems for some things (like import snapshot) so in this
	//   case we ask the parent to map it's font.
	// MW-2012-03-12: [[ Bug 10078 ]] Only map the parent if the font is nil otherwise
	//   stacks with substacks have their fonts unmapped incorrectly.
	bool t_mapped_parent;
	t_mapped_parent = false;
	if (parent && parent -> m_font == nil)
	{
		t_mapped_parent = true;
	}
    if (parent)
        t_explicit_font = parent -> mapfont(true);
	
	// MW-2013-12-19: [[ Bug 11606 ]] Make sure we check for a stack using ideal layout
	//   as this requires new font computation.
	// If we have a font setting, then we create a new font. Otherwise we just
	// copy the parent's font.
	if (!inheritfont() || (gettype() == CT_STACK && static_cast<MCStack *>(this) -> getuseideallayout()))
	{
        t_explicit_font = true;
        
        // MW-2012-02-19: [[ SplitTextAttrs ]] Compute the attrs to write out. If we don't
		//   have all of the attrs, fetch the inherited ones.
		MCNameRef t_textfont;
		uint2 t_textstyle, t_textsize;
		getfontattsnew(t_textfont, t_textsize, t_textstyle);

		// Map the font style from a text style.
		MCFontStyle t_font_style;
		t_font_style = MCFontStyleFromTextStyle(t_textstyle);

		// If the parent has printer metrics, make sure we do too.
		// MW-2012-08-30: [[ Bug 10295 ]] If this is a stack and it has formatForPrinting
		//   set, make sure we create a printer font.
		// MW-2013-12-04: [[ Bug 11513 ]] Make sure we check for ideal layout, rather than
		//   just for formatForPrinting.
		if ((parent && parent -> m_font != nil && MCFontHasPrinterMetrics(parent -> m_font)) ||
		    (gettype() == CT_STACK && ((MCStack *)this) -> getuseideallayout()))
			t_font_style |= kMCFontStylePrinterMetrics;

        // If the font is explicitly requesting the default font for this
        // control type, use the themed font
        if (MCNameIsEqualToCaseless(t_textfont, MCN_font_default))
        {
            // Don't inherit the parent's themed font
            if (recursive)
                return false;
            
            // Get the appropriate themed font
            MCPlatformGetControlThemePropFont(getcontroltype(), getcontrolsubpart(), getcontrolstate(), kMCPlatformThemePropertyTextFont, m_font);
        }
        else
        {
            // Explicit non-default font
            /* UNCHECKED */ MCFontCreate(t_textfont, t_font_style, t_textsize, m_font);
        }
	}
	else if (parent && t_explicit_font)
	{
		if (parent -> m_font == nil)
		{
			MCLog("[ %p ] parent font == nil (%d)", this, gettype());
		}
		else
			m_font = MCFontRetain(parent -> m_font);
	}
    else if (recursive)
    {
        // No font style font - it will be resolved after unwinding
        return false;
    }
    else
    {
        // No font style was found. Use the themed font
        MCPlatformGetControlThemePropFont(getcontroltype(), getcontrolsubpart(), getcontrolstate(), kMCPlatformThemePropertyTextFont, m_font);
    }
	
	// MW-2012-03-02: [[ Bug 10044 ]] If we had to temporarily map the parent's font
	//   then unmap it here.
	// MW-2012-03-12: [[ Bug 10078 ]] Only unmap the parent if we mapped it in the
	//   first place.
	if (t_mapped_parent)
		parent -> unmapfont();
    
    return t_explicit_font;
}

// MW-2012-02-14: [[ FontRefs ]] New method which unmaps the object's concrete font
//   on close.
void MCObject::unmapfont(void)
{
	MCFontRelease(m_font);
	m_font = nil;
}

// MW-2012-02-14: [[ FontRefs ]] New method which updates the object's concrete font
//   when a text property, or inherited text property changes.
bool MCObject::recomputefonts(MCFontRef p_parent_font, bool p_force)
{
	// MW-2012-02-19: [[ SplitTextAttrs ]] If the object has no font attrs, then just
	//   inherit.
	if (p_parent_font != nil && inheritfont())
	{
		if (p_parent_font == m_font)
			return p_force;

		MCFontRelease(m_font);
		m_font = MCFontRetain(p_parent_font);

		return true;
	}

	MCFontRef t_current_font;
    t_current_font = m_font ? MCFontRetain(m_font) : nil;
	
	unmapfont();
	mapfont();
	
	bool t_changed;
	t_changed = t_current_font != m_font;

	MCFontRelease(t_current_font);

	return t_changed || p_force;
}

void MCObject::copyfont(MCFontRef& r_font)
{
    bool t_need_unmap;
    t_need_unmap = false;
    if (m_font == nil)
    {
        mapfont();
        t_need_unmap = true;
    }
    
    if (m_font != nil)
        r_font = MCFontRetain(m_font);
    else
        r_font = nil;
    
    if (t_need_unmap)
        unmapfont();
}

///////////////////////////////////////////////////////////////////////////////

// MW-2012-02-17: [[ LogFonts ]] Copy the font attrs from the other object - this
//   assumes m_font_attrs hasn't been initialized. Note that this is callled 
//   from object-copy constructor, and the font flags for this are already the
//   same as other.
void MCObject::copyfontattrs(const MCObject& p_other)
{
	// If there are no font attrs, then do nothing.
	if (!hasfontattrs())
	{
		m_font_attrs = nil;
		return;
	}

	/* UNCHECKED */ MCMemoryNew(m_font_attrs);
	if ((m_font_flags & FF_HAS_TEXTFONT) != 0)
        m_font_attrs -> name = MCValueRetain(p_other . m_font_attrs -> name);
	if ((m_font_flags & FF_HAS_TEXTSIZE) != 0)
		m_font_attrs -> size = p_other . m_font_attrs -> size;
	if ((m_font_flags & FF_HAS_TEXTSTYLE) != 0)
		m_font_attrs -> style = p_other . m_font_attrs -> style;
}

// MW-2012-02-17: [[ LogFonts ]] Set all font attrs to empty.
void MCObject::clearfontattrs(void)
{
	if (m_font_attrs == nil)
		return;

	MCValueRelease(m_font_attrs -> name);
	MCMemoryDelete(m_font_attrs); /* Allocated with MCMemoryNew() */
	m_font_attrs = nil;

	// MW-2012-02-19: [[ SplitTextAttrs ]] Unset all the individual fontattr flags.
	m_font_flags &= ~FF_HAS_ALL_FATTR;
}

// MW-2012-02-17: [[ LogFonts ]] Set the object's font attrs to the ones specified
//   by the given index.
void MCObject::loadfontattrs(uint2 p_index)
{
	// Lookup the font attrs details in the logical font table.
	MCNameRef t_textfont;
	uint2 t_textsize, t_textstyle;
	bool t_unicode;
	MCLogicalFontTableLookup(p_index, t_textfont, t_textstyle, t_textsize, t_unicode);

	// If the font had a unicode tag, then mark the object as having one.
	if (t_unicode)
		m_font_flags |= FF_HAS_UNICODE_TAG;

	// If any of the attrs are not in the font flags, we clear them (size / style == 0
	// font = nil).
	if ((m_font_flags & FF_HAS_TEXTFONT) == 0)
		t_textfont = nil;
	if ((m_font_flags & FF_HAS_TEXTSTYLE) == 0)
		t_textstyle = 0;
	if ((m_font_flags & FF_HAS_TEXTSIZE) == 0)
		t_textsize = 0;

	// Configure the attrs.
	setfontattrs(FF_HAS_ALL_FATTR, t_textfont, t_textsize, t_textstyle);
}

// MW-2012-02-17: [[ LogFonts ]] Compute the index to be saved into the stackfile
//   based on the object's font attrs.
uint2 MCObject::savefontattrs(uint32_t p_version)
{
	// Fetch the object's font attrs. This ensures appropriate inherited values are
	// used when an object has unicode and so a font needs to be synthesized.
	MCNameRef t_textfont;
	uint2 t_textsize, t_textstyle;
	getfontattsnew(t_textfont, t_textsize, t_textstyle);

	// Now lookup the index for the given font attrs in the logical font table.
	return MCLogicalFontTableMap(t_textfont, t_textstyle, t_textsize, savesasunicode(p_version));
}

// MW-2012-02-17: [[ LogFonts ]] Set the logical font attrs to the given values. Note
//   that we ignore the object's settings of the font flags here since they might not
//   reflect reality (i.e. on load).
void MCObject::setfontattrs(uint32_t p_which, MCNameRef p_textfont, uint2 p_textsize, uint2 p_textstyle)
{
	if (p_which == 0)
	{
		if (m_font_attrs != nil)
			MCValueRelease(m_font_attrs -> name);
		delete m_font_attrs;
		m_font_attrs = nil;
		m_font_flags &= ~FF_HAS_ALL_FATTR;
		return;
	}

	if (m_font_attrs == nil)
		/* UNCHECKED */ MCMemoryNew(m_font_attrs);

	if ((p_which & FF_HAS_TEXTFONT) != 0)
	{
		MCValueRelease(m_font_attrs -> name);
		if (p_textfont != nil && !MCNameIsEmpty(p_textfont))
		{
            m_font_attrs -> name = MCValueRetain(p_textfont);
			m_font_flags |= FF_HAS_TEXTFONT;
		}
		else
		{
			m_font_attrs -> name = nil;
			m_font_flags &= ~FF_HAS_TEXTFONT;
		}
	}

	if ((p_which & FF_HAS_TEXTSIZE) != 0)
	{
		if (p_textsize != 0)
		{
			m_font_attrs -> size = p_textsize;
			m_font_flags |= FF_HAS_TEXTSIZE;
		}
		else
		{
			m_font_attrs -> size = 0;
			m_font_flags &= ~FF_HAS_TEXTSIZE;
		}
	}

	if ((p_which & FF_HAS_TEXTSTYLE) != 0)
	{
		if (p_textstyle != 0)
		{
			m_font_attrs -> style = p_textstyle;
			m_font_flags |= FF_HAS_TEXTSTYLE;
		}
		else
		{
			m_font_attrs -> style = 0;
			m_font_flags &= ~FF_HAS_TEXTSTYLE;
		}
	}
}

// MW-2012-02-17: [[ LogFonts ]] Set the logical font attrs to the given values
//   using a c-string for the name.
void MCObject::setfontattrs(MCStringRef p_textfont, uint2 p_textsize, uint2 p_textstyle)
{
	MCNewAutoNameRef t_textfont_name;
    /* UNCHECKED */ MCNameCreate(p_textfont, &t_textfont_name);
	setfontattrs(FF_HAS_ALL_FATTR, *t_textfont_name, p_textsize, p_textstyle);
}

// MW-2012-02-19: [[ SplitTextAttrs ]] This method returns true if any of the font
//   attrs are set.
bool MCObject::hasfontattrs(void) const
{
	return (m_font_flags & FF_HAS_ALL_FATTR) != 0;
}

// MW-2012-02-19: [[ SplitTextAttrs ]] This method returns true if the fontflags
//   extended record is needed. We only need this if we are going to generate a
//   font record to serialize, and the object has partial (or no) font attrs set.
bool MCObject::needtosavefontflags(uint32_t p_version)
{
	return needtosavefontrecord(p_version) && (m_font_flags & FF_HAS_ALL_FATTR) != FF_HAS_ALL_FATTR;
}

bool MCObject::inheritfont() const
{
    return !hasfontattrs()
        && (gettheme() == kMCInterfaceThemeLegacy)  /* Fonts depend on control type in non-legacy themes */
        && (m_theme == kMCInterfaceThemeEmpty)      /* Can only inherit if theme is inherited too */
        /*&& (m_theme_type == kMCPlatformControlTypeGeneric)*/;
}

// MW-2012-02-19: [[ SplitTextAttrs ]] This method returns true if a font record
//   is needed when saving. This occurs if any of the font attr are set, the
//   object is marked as unicode or the object has a fontheight.
// MW-2012-03-13: [[ Bug 10083 ]] Also need to save record if parent unicodeness
//   is different from ours.
bool MCObject::needtosavefontrecord(uint32_t p_version)
{
	bool t_unicode;
	t_unicode = savesasunicode(p_version);
	return hasfontattrs() || t_unicode || fontheight != 0 || (parent && parent -> savesasunicode(p_version) != t_unicode);
}

// MW-2012-06-08: [[ Relayer ]] No-op - only implemented for containers.
void MCObject::relayercontrol(MCControl *source, MCControl *target)
{
}

void MCObject::relayercontrol_remove(MCControl *p_control)
{
}

void MCObject::relayercontrol_insert(MCControl *p_control, MCControl *p_target)
{
}

////////////////////////////////////////////////////////////////////////////////

// Gets the current native layer (if any) associated with this object
MCNativeLayer* MCObject::getNativeLayer() const
{
	return m_native_layer;
}

bool MCObject::GetNativeView(void *&r_view)
{
	if (m_native_layer == nil)
		return false;
	
	return m_native_layer->GetNativeView(r_view);
}

bool MCObject::SetNativeView(void *p_view)
{
	bool t_success;
	t_success = true;
	
	MCNativeLayer *t_layer;
	t_layer = nil;
	
	if (t_success && p_view != nil)
	{
		t_layer = MCNativeLayer::CreateNativeLayer(this, p_view);
		t_success = t_layer != nil;
	}
	
	if (t_success)
	{
		if (m_native_layer != nil)
			delete m_native_layer;
		
		m_native_layer = t_layer;
		if (m_native_layer != nil)
		{
			if (opened)
				m_native_layer->OnAttach();
			
			MCRectangle t_viewport;
			if (getparent() != nil && getparent()->gettype() == CT_GROUP)
				t_viewport = ((MCGroup*)getparent())->getviewportgeometry();
			else
			{
				// IM-2016-02-17: [[ Bug 16944 ]] If layer is not in a group, then viewport
				//    should be unbounded.
				t_viewport = MCRectangleMake(INT16_MIN, INT16_MIN, UINT16_MAX, UINT16_MAX);
			}
				
			m_native_layer->OnGeometryChanged(GetNativeViewRect(getrect()));
			m_native_layer->OnViewportGeometryChanged(t_viewport);
			m_native_layer->OnToolChanged(getstack()->gettool(this));
			m_native_layer->OnVisibilityChanged(isvisible());
		}
	}
	
	return t_success;
}

MCRectangle MCObject::GetNativeViewRect(const MCRectangle &p_object_rect)
{
	return p_object_rect;
}

////////////////////////////////////////////////////////////////////////////////

void MCObject::scheduledelete(bool p_is_child)
{
    if (!p_is_child)
        MCDeletedObjectsOnObjectDeleted(this);
}

MCRectangle MCObject::measuretext(MCStringRef p_text, bool p_is_unicode)
{
    bool t_mapped_font;
    t_mapped_font = false;
    if (!opened && m_font == nil)
    {
        mapfont();
        t_mapped_font = true;
    }
    
    MCRectangle t_bounds;
    t_bounds . x = 0;
	// MW-2013-08-23: [[ MeasureText ]] Shortcut if no text - useful for just
	//   getting the font ascent/descent (as used in MCGroup methods).
    // MM-2014-04-16: [[ Bug 11964 ]] Pass through the transform of the stack to make sure the measurment is correct for scaled text.
	if (MCStringGetLength(p_text) != 0)
        t_bounds . width = MCFontMeasureText(m_font, p_text, getstack() -> getdevicetransform());
	else
		t_bounds . width = 0;
    t_bounds . y = -MCFontGetAscent(m_font);
    t_bounds . height = MCFontGetDescent(m_font) + MCFontGetAscent(m_font);
    
    if (t_mapped_font)
        unmapfont();
    
    return t_bounds;
}

struct MCRequiredStackFileVersionVisitor : public MCObjectVisitor
{
	uint32_t required_version;
	
	bool OnStack(MCStack *p_stack)
	{
		MCStack *t_substacks = p_stack->getsubstacks();
		
		if (t_substacks != nil)
		{
			/* Check minimum version required for substacks */
			MCStack *t_stack = t_substacks;
			do
			{
				if (!t_stack->visit(kMCObjectVisitorRecursive, 0, this))
					return false;
				t_stack = t_stack->next();
			}
			while (t_stack != t_substacks);
		}

		return OnObject(p_stack);
	}
	
	bool OnObject(MCObject *p_object)
	{
		required_version = MCMax(required_version, p_object->getminimumstackfileversion());
		
		// keep looking if current required version is less than the maximum
		return required_version < kMCStackFileFormatCurrentVersion;
	}
	
	// make sure blocks and paragraphs are checked
	bool OnParagraph(MCParagraph *p_paragraph)
	{
		required_version = MCMax(required_version, p_paragraph->getminimumstackfileversion());
		
		// keep looking if current required version is less than the maximum
		return required_version < kMCStackFileFormatCurrentVersion;
	}
	
	bool OnBlock(MCBlock *p_block)
	{
		required_version = MCMax(required_version, p_block->getminimumstackfileversion());
		
		// keep looking if current required version is less than the maximum
		return required_version < kMCStackFileFormatCurrentVersion;
	}
};

uint32_t MCObject::geteffectiveminimumstackfileversion(void)
{
	MCRequiredStackFileVersionVisitor t_visitor;
	t_visitor.required_version = kMCStackFileFormatMinimumExportVersion;
	visit(kMCObjectVisitorRecursive, 0, &t_visitor);
	return t_visitor.required_version;
}

uint32_t MCObject::getminimumstackfileversion(void)
{
	// Default minimum stack file version
	return kMCStackFileFormatMinimumExportVersion;
}

// AL-2015-06-30: [[ Bug 15556 ]] Refactored function to sync mouse focus
void MCObject::sync_mfocus(bool p_visiblility_changed, bool p_resize_parent)
{
    bool needmfocus;
    needmfocus = false;
    
    if (opened && getstack() == MCInputGetMouseStack())
    {
        if (!(flags & F_VISIBLE))
        {
            MCObject *mfocused = MCInputGetMouseStack()->getcard()->getmfocused();
            // MW-2012-02-22: [[ Bug 10018 ]] If the target is a group then check
            //   to see if it is the ancestor of the mfocused control; otherwise
            //   just compare directly.
            if (isancestorof(mfocused))
                needmfocus = true;
        }
        else if (MCU_point_in_rect(rect, MCInputGetMouseX(), MCInputGetMouseY()))
            needmfocus = true;
    }
	
	if (p_visiblility_changed)
	{
		if (state & CS_KFOCUSED)
			getcard(0)->kunfocus();
		
		// MW-2008-08-04: [[ Bug 7094 ]] If we change the visibility of the control
		//   while its grabbed, we should ungrab it - otherwise it sticks to the
		//   cursor.
		if (gettype() >= CT_GROUP && getstate(CS_GRAB))
			state &= ~CS_GRAB;
	}
	
	if (p_resize_parent)
		resizeparent();
    
    if (needmfocus)
        MCInputGetMouseStack()->getcard()->mfocus(MCInputGetMouseX(), MCInputGetMouseY());
}

bool MCObject::isancestorof(MCObject *p_object)
{
    if (p_object == nil)
        return false;
    
    if (this == p_object)
        return true;
    
    if (gettype() != CT_GROUP)
        return false;
    
    return isancestorof(p_object -> getparent());
}

///////////////////////////////////////////////////////////////////////////////

// MM-2012-09-05: [[ Property Listener ]] True if any listened objects have had any of thier props changed since last message loop.
//  Saves time parsing through the list of object listeners if no properties have changed.
// (Only the development engine listens to objects, and it starts once in a process.)
static bool s_any_properties_changed = false;

void MCObject::signallisteners(Properties which)
{
    if (m_listening && which != P_CUSTOM_PROPERTY_SET)
    {
        m_properties_changed |= kMCPropertyChangedMessageTypePropertyChanged;
        s_any_properties_changed = true;
    }
}

void MCObject::signallistenerswithmessage(uint8_t p_message)
{
    if (m_listening)
    {
        m_properties_changed |= p_message;
        s_any_properties_changed = true;
    }
}

bool MCObject::takeanypropertieschanged(void)
{
    bool t_changed = s_any_properties_changed;
    s_any_properties_changed = false;
    return t_changed;
}

///////////////////////////////////////////////////////////////////////////////

bool MCObject::visit_self(MCObjectVisitor *p_visitor)
{
	return p_visitor -> OnObject(this);
}

bool MCObject::visit(MCObjectVisitorOptions p_options, uint32_t p_part, MCObjectVisitor *p_visitor)
{
	bool t_continue;
	t_continue = true;
	
	if (MCObjectVisitorIsDepthLast(p_options))
		t_continue = visit_self(p_visitor);
	
	if (t_continue && MCObjectVisitorIsRecursive(p_options))
		t_continue = visit_children(p_options, p_part, p_visitor);
	
	if (t_continue && MCObjectVisitorIsDepthFirst(p_options))
		t_continue = visit_self(p_visitor);
	
	return t_continue;
}

bool MCObject::visit_children(MCObjectVisitorOptions p_options, uint32_t p_part, MCObjectVisitor *p_visitor)
{
	return true;
}

///////////////////////////////////////////////////////////////////////////////

MCObjectVisitor::~MCObjectVisitor(void)
{
}

bool MCObjectVisitor::OnObject(MCObject *p_object)
{
	return true;
}

bool MCObjectVisitor::OnControl(MCControl *p_control)
{
	return OnObject(p_control);
}

bool MCObjectVisitor::OnStack(MCStack *p_stack)
{
	return OnObject(p_stack);
}

bool MCObjectVisitor::OnAudioClip(MCAudioClip *p_audio_clip)
{
	return OnObject(p_audio_clip);
}

bool MCObjectVisitor::OnVideoClip(MCVideoClip *p_video_clip)
{
	return OnObject(p_video_clip);
}

bool MCObjectVisitor::OnCard(MCCard *p_card)
{
	return OnObject(p_card);
}

bool MCObjectVisitor::OnGroup(MCGroup *p_group)
{
	return OnControl(p_group);
}

bool MCObjectVisitor::OnField(MCField *p_field)
{
	return OnControl(p_field);
}

bool MCObjectVisitor::OnButton(MCButton *p_button)
{
	return OnControl(p_button);
}

bool MCObjectVisitor::OnImage(MCImage *p_image)
{
	return OnControl(p_image);
}

bool MCObjectVisitor::OnScrollbar(MCScrollbar *p_scrollbar)
{
	return OnControl(p_scrollbar);
}

bool MCObjectVisitor::OnPlayer(MCPlayer *p_player)
{
	return OnControl(p_player);
}

bool MCObjectVisitor::OnEps(MCEPS *p_eps)
{
    return OnControl(p_eps);
}

bool MCObjectVisitor::OnGraphic(MCGraphic *p_graphic)
{
    return OnControl(p_graphic);
}

bool MCObjectVisitor::OnStyledText(MCStyledText *p_styled_text)
{
	return OnObject(p_styled_text);
}

bool MCObjectVisitor::OnWidget(MCWidget *p_widget)
{
	return OnControl(p_widget);
}

bool MCObjectVisitor::OnParagraph(MCParagraph *p_paragraph)
{
	return true;
}

bool MCObjectVisitor::OnBlock(MCBlock *p_block)
{
	return true;
}

///////////////////////////////////////////////////////////////////////////////

MCObjectProxyBase::MCObjectProxyBase(MCObject *p_object) :
  m_object(p_object),
  m_refcount(1)		// The pointed-to object holds a reference
{
}

MCObjectProxyBase::~MCObjectProxyBase()
{
    // Shouldn't get deleted if there are references outstanding!
    MCAssert(m_refcount == 0);
}

MCObject* MCObjectProxyBase::Get()
{
    MCAssert(m_object != nil);
    return m_object;
}

void MCObjectProxyBase::Clear()
{
    if (m_object)
    {
	// The object is being deleted so it can no longer be reached
	m_object = nil;
	
	// Release the reference the object holds to this proxy
	Release();
    }
}

void MCObjectProxyBase::Retain()
{
    m_refcount += 1;
}

void MCObjectProxyBase::Release()
{
    // Sanity check to prevent over-releases (which implies a bug in the Handle
    // RAII class) as there shouldn't be another way to get a reference.
    MCAssert(m_refcount > 0);
    
    if (--m_refcount <= 0)
    {
        delete this;
    }
}

bool MCObjectProxyBase::ObjectExists() const
{
    return m_object != NULL;
}


///////////////////////////////////////////////////////////////////////////////

// The engine has a tendency to store pointers to objects on the stack and other
// 'temporary' places as script executes. This means that it is unsafe to delete
// an object unless we are sure that there is no pointer to it on the stack.
//
// The culprit for the stack pointers is the event handling code. Thus, whether
// or not we can safely delete an object depends which event it was created in
// response to. More specifically, if an object was created as a result of a wait
// which is older than the current wait, then its deletion must be deferred because
// it might be the target or events being handled in the current wait.

struct MCDeletedObjectPool
{
    uindex_t references;
    MCDeletedObjectPool *parent;
    MCObject *to_delete;
    bool defunct : 1;
};

static MCDeletedObjectPool *MCsparedeletedobjectpool = nil;
static MCDeletedObjectPool *MCdeletedobjectpool = nil;
static MCDeletedObjectPool *MCrootdeletedobjectpool = nil;
static uint32_t MCdeletedobjectpoolfreezedepth = 0;

static void MCDeletedObjectsDrainPool(bool p_force);

static bool MCDeletedObjectPoolCreate(MCDeletedObjectPool*& r_pool)
{
    MCDeletedObjectPool *t_pool;
    if (MCsparedeletedobjectpool != nil)
    {
        t_pool = MCsparedeletedobjectpool;
        MCsparedeletedobjectpool = nil;
        
        t_pool -> references = 0;
        t_pool -> parent = nil;
        t_pool -> to_delete = nil;
        t_pool -> defunct = false;
    }
    else if (!MCMemoryNew(t_pool))
        return false;
    
    r_pool = t_pool;
    
    return true;
}

static void MCDeletedObjectPoolDestroy(MCDeletedObjectPool *p_pool)
{
    p_pool -> parent -> references -= 1;

    if (MCsparedeletedobjectpool == nil)
    {
        MCsparedeletedobjectpool = p_pool;
        return;
    }
    
    MCMemoryDelete(p_pool);
}

static MCDeletedObjectPool* MCDeletedObjectPoolCleanup(MCDeletedObjectPool *p_pool)
{
	while (p_pool != nil && p_pool->defunct && p_pool->references == 0)
	{
		MCDeletedObjectPool *t_this_pool = p_pool;
		p_pool = p_pool->parent;
		MCDeletedObjectPoolDestroy(t_this_pool);
	}
	
	return p_pool;
}

/* Release the given pool. If the pool becomes unreferenced as a result,
 * it and any defunct unreferenced ancestors are destroyed. */
static void MCDeletedObjectPoolRelease(MCDeletedObjectPool *p_pool)
{
	if (p_pool == nil)
		return;
	
	p_pool->references -= 1;
	
	MCDeletedObjectPoolCleanup(p_pool);
}

/* Mark the given pool as defunct, destroying it (and any defunct, unreferenced
 * ancestors) if it is unreferenced. */
static void MCDeletedObjectPoolMakeDefunct(MCDeletedObjectPool* p_pool)
{
	if (p_pool == nil)
		return;
	
	p_pool->defunct = true;
	
	MCDeletedObjectPoolCleanup(p_pool);
}

/* Release the given object pool, and return the nearest non-defunct ancestor.
 * Any intermediate, unreferenced, defunct pools are destroyed. */
static MCDeletedObjectPool* MCDeletedObjectPoolUnwind(MCDeletedObjectPool *p_pool)
{
	if (p_pool == nil)
		return nil;
	
	p_pool->references -= 1;
	
	p_pool = MCDeletedObjectPoolCleanup(p_pool);
	
	while (p_pool != nil && p_pool->defunct)
		p_pool = p_pool->parent;
	
	return p_pool;
}

void MCDeletedObjectsSetup(void)
{
    // Setup occurs before the outer wait loop so if we get here we should not
    // have a deletedobjectpool.
    MCAssert(MCdeletedobjectpool == nil);
	
	// First create the root object pool - this is only drained right at the end
	// and will only ever temporarily contain objects which have deletion suspended
	// whilst they are executing.
    if (!MCMemoryNew(MCrootdeletedobjectpool))
        return;
	
	// Now create the root object pool which is drained during the top-level
	// event loop.
	if (!MCMemoryNew(MCdeletedobjectpool))
		return;
	
	// Set the references to 2 - this is the reference from the active deleted object
	// pool list, and the reference from the MCrootdeletedobjectpool var. This stops
	// the root pool getting flushed.
	MCrootdeletedobjectpool -> references = 2;
	MCdeletedobjectpool -> parent = MCrootdeletedobjectpool;
}

void MCDeletedObjectsTeardown(void)
{
	// Teardown should always happen (at some point) after Setup so we
	// should always have a pool to deal with.
	MCAssert(MCdeletedobjectpool != nil);
	
	// Teardown occurs in X_close and can occur whilst inside a nested wait.
	// In particular, on Mac the NSApp willTerminate method will never return
	// meaning there are inbalanced waits on the stack. Therefore, we must
	// 'LeaveWait' until the MCdeletedobjetpool is the root pool.
	while(MCdeletedobjectpool -> parent != nil)
		MCDeletedObjectsLeaveWait(true);
	
    // Ensure all objects in the pool are deleted.
    MCDeletedObjectsDrainPool(true);
    
    MCMemoryDelete(MCrootdeletedobjectpool);
    MCrootdeletedobjectpool = nil;
    
    if (MCsparedeletedobjectpool != nil)
    {
        MCMemoryDelete(MCsparedeletedobjectpool);
        MCsparedeletedobjectpool = nil;
    }
}

void MCDeletedObjectsFreezePool(void)
{
    MCdeletedobjectpoolfreezedepth += 1;
}

void MCDeletedObjectsThawPool(void)
{    
    MCdeletedobjectpoolfreezedepth -= 1;
}

void MCDeletedObjectsEnterWait(bool p_dispatching)
{
    // If the current pool is frozen, do nothing
    if (MCdeletedobjectpoolfreezedepth > 0)
        return;
    
    // If this isn't a dispatching wait, then no objects can be created.
    if (!p_dispatching)
        return;
    
    // First drain any objects in the current pool.
    MCDeletedObjectsDoDrain();
    
    // Fetch the spare object pool if there is one, otherwise allocate a new
    // one.
    MCDeletedObjectPool *t_pool;
    if (!MCDeletedObjectPoolCreate(t_pool))
        return;
    t_pool -> parent = MCdeletedobjectpool;
    t_pool -> references = 0;
    t_pool -> to_delete = nil;
    t_pool -> defunct = false;
    
    // Reference the parent pool.
    t_pool -> parent -> references += 1;
    
    // Reference the new pool.
    MCdeletedobjectpool = t_pool;
}

void MCDeletedObjectsLeaveWait(bool p_dispatching)
{
    // If the current pool is frozen, do nothing
    if (MCdeletedobjectpoolfreezedepth > 0)
        return;
    
    // If this isn't a dispatching wait, then no objects can be created.
    if (!p_dispatching)
        return;
    
    // Drain any objects in the pool.
    MCDeletedObjectsDoDrain();
    
    // Make the parent pool the current one.
    MCDeletedObjectPool *t_pool;
    t_pool = MCdeletedobjectpool;
    MCdeletedobjectpool = MCdeletedobjectpool -> parent;
    
    // OXT-Beyond: objects still in use stay to be deleted; they go to the
    // pool that is current now, because a defunct pool is destroyed
    // without its objects.
    while (t_pool -> to_delete != nil)
    {
        MCObject *t_object;
        t_object = t_pool -> to_delete -> remove(t_pool -> to_delete);
        t_object -> appendto(MCdeletedobjectpool -> to_delete);
    }
    
    // The previous pool is now defunct.
    MCDeletedObjectPoolMakeDefunct(t_pool);
    
    // Now drain any objects which have accumulated in this pool.
    MCDeletedObjectsDoDrain();
}

// OXT-Beyond: true if an object of the list (a group's controls, or a
// stack's cards, controls or substacks), or one that it would destroy with
// it, is in use (see MCDeletedObjectIsInUse).
static bool MCDeletedObjectIsInUse(MCObject *p_object);
template<typename T>
static bool MCDeletedObjectListIsInUse(T *p_list)
{
    if (p_list == nil)
        return false;
    T *t_object = p_list;
    do
    {
        if (MCDeletedObjectIsInUse(t_object))
            return true;
        t_object = t_object -> next();
    }
    while (t_object != p_list);
    return false;
}

// OXT-Beyond: true if the object, or one that its destructor destroys with
// it, is handling a message: MCObject::message suspends the deletion of its
// object until the message is done. The object itself is safe already
// (suspending moves it to its pool's parent, which is not drained until
// the wait that holds the message ends), but a group's destructor deletes
// its controls, and a stack's its cards, controls and substacks, whatever
// they are doing. So a control whose message went on to a script that
// deleted its group, made in the same wait, was freed under that message
// and used after the free when it returned (mwieder,
// openxtalk.org: rc.6.10 crashed on the Mac when a breakpoint was turned
// off in the Script Editor's Breakpoints pane, whose click rebuilds the
// pane; at a breakpoint the debugger freezes the pool, so the pane's
// controls are all in the current one).
static bool MCDeletedObjectIsInUse(MCObject *p_object)
{
    if (p_object -> getdeletionissuspended())
        return true;

    switch (p_object -> gettype())
    {
        case CT_GROUP:
            return MCDeletedObjectListIsInUse(static_cast<MCGroup *>(p_object) -> getfirstcontrol());

        case CT_STACK:
        {
            MCStack *t_stack = static_cast<MCStack *>(p_object);
            return MCDeletedObjectListIsInUse(t_stack -> getcards()) ||
                   MCDeletedObjectListIsInUse(t_stack -> getcontrols()) ||
                   MCDeletedObjectListIsInUse(t_stack -> getsubstacks());
        }

        default:
            return false;
    }
}

// OXT-Beyond: an object that would be destroyed now, if it were not in use or
// kept. For scripts it is gone, so what they can still see of it must go: go
// back and pop card would count the cards of such a stack.
static void MCDeletedObjectIsKept(MCObject *p_object)
{
    if (p_object -> gettype() == CT_STACK)
        MCRecentCardsForgetStack(static_cast<MCStack *>(p_object));
}

// Delete the objects in the current pool. An object in use (see above)
// stays in the pool, to be deleted by a drain after its message is done
// (MCDeletedObjectsOnObjectResumeDeletion schedules one), unless p_force:
// the engine is shutting down, and deletes everything, as it always did.
static void MCDeletedObjectsDrainPool(bool p_force)
{
    if (MCdeletedobjectpool -> to_delete == nil)
        return;
    
    // Actually delete all objects from the pool.
    MCObject *t_in_use = nil;
    while(MCdeletedobjectpool -> to_delete != nil)
    {
        MCObject *t_object;
        t_object = MCdeletedobjectpool -> to_delete -> remove(MCdeletedobjectpool -> to_delete);
        if (!p_force && MCDeletedObjectIsInUse(t_object))
        {
            MCDeletedObjectIsKept(t_object);
            t_object -> appendto(t_in_use);
        }
        else
            delete t_object;
    }
    MCdeletedobjectpool -> to_delete = t_in_use;
}

void MCDeletedObjectsDoDrain(void)
{
    MCDeletedObjectsDrainPool(false);
}

void MCDeletedObjectsOnObjectCreated(MCObject *p_object)
{
    MCdeletedobjectpool -> references += 1;
    p_object -> setdeletedobjectpool(MCdeletedobjectpool);
	p_object -> setdeletionissuspended(false);
}

void MCDeletedObjectsOnObjectDeleted(MCObject *p_object)
{
    MCDeletedObjectPool *t_pool;
    t_pool = p_object -> getdeletedobjectpool();
    if (t_pool == nil)
        return;
    
    // Unreference the pool.
    p_object -> setdeletedobjectpool(nil);
    t_pool = MCDeletedObjectPoolUnwind(t_pool);
    
    // We now have a pool in which to place the object.
    p_object -> appendto(t_pool -> to_delete);
    
    // If the pool is the current one, then schedule a drain.
    if (t_pool == MCdeletedobjectpool)
        MCActionsSchedule(kMCActionsDrainDeletedObjects);
    
    // OXT-Beyond: but for what keeps it (MCObjectKeeper), this one would be in
    // the current pool
    else if (p_object -> getdeletionissuspended() && t_pool == MCdeletedobjectpool -> parent)
        MCDeletedObjectIsKept(p_object);
}

void MCDeletedObjectsOnObjectDestroyed(MCObject *p_object)
{
    MCDeletedObjectPool *t_pool;
    t_pool = p_object -> getdeletedobjectpool();
    if (t_pool == nil)
        return;
    
    MCDeletedObjectPoolRelease(t_pool);
}

void MCDeletedObjectsOnObjectSuspendDeletion(MCObject *p_object, void*& r_deletion_cookie)
{
	if (p_object -> getdeletionissuspended())
	{
		r_deletion_cookie = nil;
		return;
	}
	
	MCDeletedObjectPool *t_pool;
	t_pool = p_object -> getdeletedobjectpool();
	
	MCAssert(t_pool != nil && t_pool -> parent != nil);
	
	// Reference parent pool to prevent deletion.
	t_pool->parent->references += 1;
	
	r_deletion_cookie = t_pool;
	p_object -> setdeletedobjectpool(t_pool -> parent);
	p_object -> setdeletionissuspended(true);
}

void MCDeletedObjectsOnObjectResumeDeletion(MCObject *p_object, void *p_deletion_cookie, bool p_free_now)
{
	if (p_deletion_cookie == nil)
		return;
	
	MCDeletedObjectPool *t_pool = (MCDeletedObjectPool*)p_deletion_cookie;
	MCDeletedObjectPool *t_current_pool = p_object->getdeletedobjectpool();
	
	if (t_current_pool != nil)
	{
		// Restore the link to the saved deleted object pool, removing any reference
		//    to the pool currently set on the object.
		MCDeletedObjectPoolRelease(t_current_pool);

		p_object -> setdeletedobjectpool(t_pool);
	}
	else
	{
		// OXT-Beyond: this is where it was put (MCDeletedObjectsOnObjectDeleted)
		MCDeletedObjectPool *t_put_into = t_pool->parent;
		while (t_put_into->defunct)
			t_put_into = t_put_into->parent;

		// If the current pool is nil then the object must have been deleted, so
		//    remove the reference to the saved deleted object pool.
		t_pool = MCDeletedObjectPoolUnwind(t_pool);

		if (p_free_now && t_pool != t_put_into)
		{
			p_object->remove(t_put_into->to_delete);
			p_object->appendto(t_pool->to_delete);
		}
	}
	
	p_object -> setdeletionissuspended(false);
	
	// OXT-Beyond: a deleted object may have been left in the pool while this
	// one was handling its message (MCDeletedObjectIsInUse); delete it now.
	if (MCdeletedobjectpool -> to_delete != nil)
		MCActionsSchedule(kMCActionsDrainDeletedObjects);
}

MCObjectDeletion *MCObjectDeletion::s_innermost = nullptr;

MCObjectDeletion::MCObjectDeletion(MCObject *p_object)
	: m_object(p_object), m_count(0), m_outer(s_innermost)
{
	s_innermost = this;
}

MCObjectDeletion::~MCObjectDeletion(void)
{
	s_innermost = m_outer;
}

bool MCObjectDeletion::hassent(MCNameRef p_message) const
{
	for (uindex_t i = 0; i < m_count; i++)
		if (m_sent[i] == p_message)
			return true;
	return false;
}

bool MCObjectDeletion::sends(MCObject *p_object, MCNameRef p_message)
{
	MCObjectDeletion *t_deletion = s_innermost;
	while (t_deletion != nullptr && t_deletion->m_object != p_object)
		t_deletion = t_deletion->m_outer;
	if (t_deletion == nullptr)
		return true;

	for (const MCObjectDeletion *t_outer = t_deletion->m_outer; t_outer != nullptr; t_outer = t_outer->m_outer)
		if (t_outer->m_object == p_object && t_outer->hassent(p_message))
			return false;

	if (!t_deletion->hassent(p_message))
	{
		MCAssert(t_deletion->m_count < kMaxMessages);
		t_deletion->m_sent[t_deletion->m_count++] = p_message;
	}
	return true;
}

void MCObjectDeletion::message(MCNameRef p_message)
{
	if (sends(m_object, p_message))
		m_object->message(p_message);
}

void MCObjectKeeper::keep(MCObject *p_object, Deleted p_deleted)
{
	if (p_object == nullptr || p_object->isdeleted())
		return;

	void *t_cookie;
	MCDeletedObjectsOnObjectSuspendDeletion(p_object, t_cookie);
	if (t_cookie == nullptr)
		return;

	Kept *t_kept = new (nothrow) Kept;
	if (t_kept == nullptr)
	{
		MCDeletedObjectsOnObjectResumeDeletion(p_object, t_cookie);
		return;
	}
	t_kept->object = p_object;
	t_kept->cookie = t_cookie;
	t_kept->deleted = p_deleted;
	t_kept->next = m_kept;
	m_kept = t_kept;
}

MCObjectKeeper::~MCObjectKeeper(void)
{
	while (m_kept != nullptr)
	{
		Kept *t_kept = m_kept;
		m_kept = t_kept->next;
		MCDeletedObjectsOnObjectResumeDeletion(t_kept->object, t_kept->cookie, t_kept->deleted == kIsFreed);
		delete t_kept;
	}
}

MCOwnersKeeper::MCOwnersKeeper(MCObject *p_object)
	: MCObjectKeeper(nullptr)
{
	MCObject *t_object = p_object;
	while (t_object->gettype() != CT_STACK
	        && (t_object = t_object->getparent()) != nullptr)
		keep(t_object);
}

///////////////////////////////////////////////////////////////////////////////

MCObjectPartHandle::MCObjectPartHandle(MCObject* p_object, uint32_t p_part_id)
    : MCObjectHandle(p_object), m_part_id(p_part_id)
{
}

MCObjectPartHandle::MCObjectPartHandle(const MCObjectPtr& p_ptr)
    : MCObjectHandle(p_ptr.object), m_part_id(p_ptr.part_id)
{
}

MCObjectPartHandle&
MCObjectPartHandle::operator=(decltype(nullptr))
{
    MCObjectHandle::operator=(nullptr);
    m_part_id = 0;
    return *this;
}

MCObjectPartHandle&
MCObjectPartHandle::operator=(const MCObjectPtr& p_ptr)
{
    MCObjectHandle::operator=(p_ptr.object);
    m_part_id = p_ptr.part_id;
    return *this;
}

MCObjectPtr
MCObjectPartHandle::getObjectPtr() const
{
    if (IsValid())
        return MCObjectPtr(Get(), getPart());
    else
        return MCObjectPtr(nullptr, 0);
}

void swap(MCObjectPartHandle &x_left, MCObjectPartHandle &x_right)
{
    using std::swap;
    swap(x_left.m_part_id, x_right.m_part_id);
    swap(static_cast<MCObjectHandle&>(x_left),
         static_cast<MCObjectHandle&>(x_right));
}

///////////////////////////////////////////////////////////////////////////////
