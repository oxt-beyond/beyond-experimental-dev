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
#include "oxtio.h"


#include "dispatch.h"
#include "stack.h"
#include "card.h"
#include "group.h"
#include "objptr.h"
#include "button.h"
#include "image.h"
#include "cdata.h"
#include "sellst.h"
#include "undolst.h"
#include "hndlrlst.h"
#include "handler.h"
#include "scriptpt.h"
#include "oxterror.h"
#include "scriptcontexts.h"
#include "param.h"
#include "font.h"
#include "util.h"
#include "nomemory.h"
#include "debug.h"
#include "aclip.h"
#include "attachedmenu.h"
#include "object-host.h"
#include "vclip.h"
#include "field.h"
#include "chunk.h"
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

#include "scriptflow.h"
#include "globals.h"
#include "scriptresult.h"
#include "currentstacks.h"
#include "lockmessages.h"
#include "inputstate.h"
#include "menukeys.h"
#include "menustate.h"
#include "toolstate.h"
#include "dragdrop.h"
#include "messagepath.h"
#include "callstack.h"
#include "cardlst.h"
#include "interface-settings.h"
#include "oxttheme.h"

#include "license.h"
#include "context.h"
#include "mode.h"
#include "stacksecurity.h"

#include "paragraf.h"
#include "OXTBlock.h"

#include "exec.h"
#include "uncaughterror.h"
#include "graphicscontext.h"

#include "resolution.h"
#include "scrollmessages.h"

#include <math.h>

////////////////////////////////////////////////////////////////////////////////

uint1 OXTObject::dashlist[2] = {4, 4};
uint1 OXTObject::dotlist[2] = {1, 1};
int1 OXTObject::dashoffset;
OXTRectangle OXTObject::selrect;
static OXTObjectHost *s_object_host = nil;

void OXTObjectSetHost(OXTObjectHost *p_host)
{
	s_object_host = p_host;
}

OXTObjectHost *OXTObjectGetHost(void)
{
	return s_object_host;
}

int2 OXTObject::startx;
int2 OXTObject::starty;
uint1 OXTObject::menudepth;

OXTAttachedMenu *OXTObject::s_attached_menu;

OXTColor OXTObject::maccolors[MAC_NCOLORS] = {
            { 0x7070, 0x7070, 0x7070 },
            { 0xCCCC, 0xCCCC, 0xFFFF },
            { 0x9999, 0x9999, 0xFFFF },
            { 0x6666, 0x6666, 0xCCCC },
            { 0x3333, 0x3333, 0x9999 },
            { 0x0000, 0x0000, 0x5555 },
            { 0xE8E8, 0xE8E8, 0xE8E8 }
        };

OXTObject::OXTObject()
    : _name(kOXTEmptyName), m_script(this)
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
	state = CS_CLEAR;
	borderwidth = DEFAULT_BORDER;
	shadowoffset = DEFAULT_SHADOW;
	props = NULL;
	tooltip = OXTValueRetain(kOXTEmptyString);
	altid = 0;
	ink = GXcopy;
	extraflags = 0;

	blendlevel = 100;

	// MW-2004-11-26: Initialise rect (VG)
	rect . x = rect . y = rect . width = rect . height = 0;

	// Generate a weak proxy object
	m_weak_proxy = new OXTObjectProxyBase(this);

	// MW-2012-02-14: [[ Fonts ]] Initialize the font to nil.
	m_font = nil;

	// MW-2012-02-16: [[ LogFonts ]] Initialize the font flags to 0.
	m_font_flags = 0;

	// MW-2012-02-16: [[ LogFonts ]] Initialize the font's attrs to nil.
	m_font_attrs = nil;

	// MM-2012-09-05: [[ Property Listener ]]
	m_listening = false;
	m_properties_changed = kOXTPropertyChangedMessageTypeNone;
	
	// MW-2012-10-10: [[ IdCache ]]
	m_in_id_cache = false;
    
    // Objects inherit the theme by default
    m_theme = kOXTInterfaceThemeEmpty;
    m_menu_uses_hilite_color = false;
    m_theme_type = kOXTPlatformControlTypeGeneric;
    
	// IM-2016-01-21: Initialize native layer to nil
	m_native_layer = nil;

    // Attach ourselves to an object pool.
    OXTDeletedObjectsOnObjectCreated(this);
}

OXTObject::OXTObject(const OXTObject &oref)
    : OXTDLlist(oref),
      _name(oref._name),
      m_script(this)
{
	if (!oref.parent)
		parent = OXTDefaultStackGet();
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
		colors = new (nothrow) OXTColor[ncolors];
		colornames = new (nothrow) OXTStringRef[ncolors];
		uint2 i;
		for (i = 0 ; i < ncolors ; i++)
		{
			colors[i] = oref.colors[i];
			if (oref . colornames[i] != nil)
				colornames[i] = OXTValueRetain(oref.colornames[i]);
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
		OXTMust(OXTMemoryNewArray(npatterns, patterns));
		uint2 i;
		for (i = 0 ; i < npatterns ; i++)
			patterns[i].id = oref.patterns[i].id;
	}
	else
	{
		patterns = NULL;
	}
	opened = 0;
	state = oref.state & ~CS_SELECTED;
	borderwidth = oref.borderwidth;
	shadowoffset = oref.shadowoffset;
	OXTOrTellScript(oref . clonepropsets(props));
	tooltip = OXTValueRetain(oref.tooltip);
	altid = oref.altid;
	ink = oref.ink;
	extraflags = oref.extraflags;

	blendlevel = oref . blendlevel;

	m_script . CopyFrom(oref . m_script);

	// Generate a weak proxy object
	m_weak_proxy = new OXTObjectProxyBase(this);

	// MW-2012-02-14: [[ FontRefs ]] As objects start off closed, the font is not
	//   copied and starts nil.
	m_font = nil;

	// MW-2012-02-16: [[ LogFonts ]] Copy the other object's font flags.
	m_font_flags = oref . m_font_flags;

	// MW-2012-02-16: [[ LogFonts ]] Copy the other object's font attrs.
	copyfontattrs(oref);
	
	// MM-2012-09-05: [[ Property Listener ]]
	m_listening = false;
	m_properties_changed = kOXTPropertyChangedMessageTypeNone;
	
	// MW-2012-10-10: [[ IdCache ]]
	m_in_id_cache = false;
    
    // Duplicate the theming state
    m_theme = oref.m_theme;
    m_menu_uses_hilite_color = oref.m_menu_uses_hilite_color;
    m_theme_type = oref.m_theme_type;
    
	// IM-2016-01-21: Initialize native layer to nil
	m_native_layer = nil;
	
    // Attach ourselves to an object pool.
    OXTDeletedObjectsOnObjectCreated(this);
}

bool OXTObject::hasroomforcopy(void)
{
	size_t t_largest = 0;
	size_t t_size = getsizeofcopy(t_largest);
	return OXTMemoryHasRoomFor(t_size, t_largest);
}

OXTObject::~OXTObject()
{
    OXTAssert(!m_in_id_cache);
    
    while (opened)
		close();

	// MW-2012-02-16: [[ LogFonts ]] Delete the font attrs (if any).
	clearfontattrs();

	m_script . SetBehavior(nil);

	if (OXTErrorsGetObject() == this)
		OXTErrorsSetObject(nil);
	if (state & CS_SELECTED)
		OXTSelectedObjectsRemove(this);
	IO_freeobject(this);
	OXTUndoForgetObject(this);
	m_script . DeleteAllHandlers();
	delete[] colors; /* Allocated with new[] */
	if (colornames != nil)
	{
		while (ncolors--)
			if (colornames[ncolors] != nil)
				OXTValueRelease(colornames[ncolors]);
		delete[] colornames; /* Allocated with new[] */
	}

	OXTMemoryDeleteArray(patterns);
	deletepropsets(props);
	OXTValueRelease(tooltip);
    
    // If this object is a parent-script make sure we flush it from the table.
	if (m_script . IsBehavior())
		OXTParentScript::FlushObject(this);
	
	delete m_native_layer;
    
    // This object is going away; invalidate the proxy
    if (m_weak_proxy)
    {
        m_weak_proxy->Clear();
	m_weak_proxy = nil;
    }
    
    // Detach ourselves from the object pool.
    OXTDeletedObjectsOnObjectDestroyed(this);
}

Chunk_term OXTObject::gettype() const
{
	return CT_UNDEFINED;
}

const char *OXTObject::gettypestring()
{
	return OXTcontrolstring;
}

void OXTObject::open()
{
	if (opened++ != 0)
		return;

	if (obj_id == 0 && parent)
		obj_id = getstack()->newid();

	// MW-2012-02-14: [[ FontRefs ]] Map the object's font.
	mapfont();

	for (uint32_t i = 0 ; i < npatterns ; i++)
		patterns[i].pattern = OXTPatternAllocate(patterns[i].id, this);
	
	OnOpen();
}

void OXTObject::close()
{
	if (opened == 0 || --opened != 0)
		return;

	OnClose();
	
	if (state & CS_MENU_ATTACHED)
		closemenu(False, True);

	for (uint32_t i = 0 ; i < npatterns ; i++)
		OXTPatternFree(patterns[i].pattern);

	// MW-2012-02-14: [[ FontRefs ]] Unmap the object's font.
	unmapfont();

	if (state & CS_SELECTED)
		OXTSelectedObjectsRemoveClosed(this);

    // MM-2012-05-32: [[ Bug ]] Make sure the closed object is not the drag target or source.  
    //      Causes crash on drag drop if target object no longer exists.
	OXTDragDropForgetObject(this, false);
	
	m_script . DeleteHandlersAfterClose();
}

void OXTObject::kfocus()
{}

Boolean OXTObject::kfocusnext(Boolean top)
{
	if (!(flags & F_TRAVERSAL_ON) || state & CS_KFOCUSED
	        || !(flags & F_VISIBLE || showinvisible()) || flags & F_DISABLED)
		return False;
	return True;
}

Boolean OXTObject::kfocusprev(Boolean bottom)
{
	if (!(flags & F_TRAVERSAL_ON) || state & CS_KFOCUSED
	        || !(flags & F_VISIBLE || showinvisible()) || flags & F_DISABLED)
		return False;
	return True;
}

void OXTObject::kunfocus()
{}

Boolean OXTObject::kdown(OXTStringRef p_string, KeySym key)
{
	OXTAutoStringRef t_string;
	OXTMust(OXTStringFormat(&t_string, "%d", key));
	if (message_with_valueref_args(OXTM_raw_key_down, *t_string) == ES_NORMAL)
		return True;
	if (key >= XK_F1 && key <= XK_F35)
	{
		OXTAutoStringRef t_cstring;
		OXTMust(OXTStringFormat(&t_cstring, "%d", key - XK_F1 + 1));
		if (message_with_valueref_args(OXTM_function_key, *t_cstring) == ES_NORMAL)
			return True;
		if (key == XK_F1 && message_with_valueref_args(OXTM_help, p_string) == ES_NORMAL)
			return True;
		//return False;
	}
	switch (key)
	{
	//case XK_F1:
	case XK_osfHelp:
		if (message(OXTM_help) == ES_NORMAL)
			return True;
		break;
	case XK_Tab:
		if (message(OXTM_tab_key) == ES_NORMAL)
			return True;
		if (OXTInputGetModifiers() & MS_SHIFT)
			getcard()->kfocusprev(False);
		else
			getcard()->kfocusnext(False);
		break;
	case XK_Return:
		if (message(OXTM_return_key) == ES_NORMAL)
			return True;
		break;
	case XK_KP_Enter:
		if (message(OXTM_enter_key) == ES_NORMAL)
			return True;
		break;
	case XK_Escape:
		if (message(OXTM_escape_key) == ES_NORMAL)
			return True;
		break;
	case XK_Delete:
		if (OXTInputGetModifiers() & MS_SHIFT)
		{
			if (message(OXTM_cut_key) == ES_NORMAL)
				return True;
		}
		else
			if (message(OXTM_delete_key) == ES_NORMAL)
				return True;
		break;
	case XK_BackSpace:
		if (OXTInputGetModifiers() & MS_MOD1)
		{
			if (message(OXTM_undo_key) == ES_NORMAL)
				return True;
		}
		else
			if (message(OXTM_backspace_key) == ES_NORMAL)
				return True;
		break;
	case XK_osfUndo:
		if (message(OXTM_undo_key) == ES_NORMAL)
			return True;
		break;
	case XK_osfCut:
		if (message(OXTM_cut_key) == ES_NORMAL)
			return True;
		break;
	case XK_osfCopy:
		if (message(OXTM_copy_key) == ES_NORMAL)
			return True;
		break;
	case XK_osfPaste:
		if (message(OXTM_paste_key) == ES_NORMAL)
			return True;
		break;
	case XK_Insert:
		if (OXTInputGetModifiers() & MS_CONTROL)
		{
			if (message(OXTM_copy_key) == ES_NORMAL)
				return True;
		}
		else
			if (OXTInputGetModifiers() & MS_SHIFT)
			{
				if (message(OXTM_paste_key) == ES_NORMAL)
					return True;
			}
		break;
	case XK_Left:
		if (message_with_valueref_args(OXTM_arrow_key, OXTSTR("left")) == ES_NORMAL)
			return True;
		break;
	case XK_Right:
		if (message_with_valueref_args(OXTM_arrow_key, OXTSTR("right")) == ES_NORMAL)
			return True;
		break;
	case XK_Up:
		if (message_with_valueref_args(OXTM_arrow_key, OXTSTR("up")) == ES_NORMAL)
			return True;
		break;
	case XK_Down:
		if (message_with_valueref_args(OXTM_arrow_key, OXTSTR("down")) == ES_NORMAL)
			return True;
        break;
    default:
		OXTAutoStringRef t_key_string;
			
		// Special keys as their number converted to a string, the rest by value
        // SN-2014-12-08: [[ Bug 12681 ]] Avoid to print the keycode in case we have a
        // numeric keypad keycode.
        // SN-2015-05-05: [[ Bug 15305 ]] Ensure that the keys are not printing
        //  their numeric value, if not wanted.
        if (key > 0xFF && (key & XK_Class_mask) == XK_Class_compat && (key < XK_KP_Space || key > XK_KP_Equal))
            OXTMust(OXTStringFormat(&t_key_string, "%ld", key));
        else if (OXTInputGetModifiers() & MS_CONTROL)
            OXTMust(OXTStringFormat(&t_key_string, "%c", (char)key));
		else
			t_key_string = p_string;
			
		if (OXTInputGetModifiers() & MS_CONTROL)
        {
			if (message_with_valueref_args(OXTM_command_key_down, *t_key_string) == ES_NORMAL)
				return True;
		}
		else if (OXTInputGetModifiers() & MS_MOD1)
        {
				if (message_with_valueref_args(OXTM_option_key_down, *t_key_string) == ES_NORMAL)
				return True;
        }
#ifdef _MACOSX
		else if (OXTInputGetModifiers() & MS_MAC_CONTROL)
        {
			if (message_with_valueref_args(OXTM_control_key_down, *t_key_string) == ES_NORMAL)
				return True;
        }
#endif
		else
        {
			if (!OXTStringIsEmpty(p_string) && message_with_valueref_args(OXTM_key_down, p_string) == ES_NORMAL)
				return True;
        }
		break;
	}

	if ((key > 0xFF || (OXTInputGetModifiers() & (MS_CONTROL | MS_MAC_CONTROL | MS_ALT))) && OXTMenuKeysDo(key))
		return true;

	if (!OXTInterfaceControlSettings() . emacs_key_bindings && OXTInputGetModifiers() & MS_CONTROL)
	{
		switch (key)
		{
		case XK_C:
		case XK_c:
			if (message(OXTM_copy_key) == ES_NORMAL)
				return True;
			break;
		case XK_V:
		case XK_v:
			if (message(OXTM_paste_key) == ES_NORMAL)
				return True;
			break;
		case XK_X:
		case XK_x:
			if (message(OXTM_cut_key) == ES_NORMAL)
				return True;
			break;
		case XK_Z:
		case XK_z:
			if (message(OXTM_undo_key) == ES_NORMAL)
				return True;
			break;
		}
	}
	if (state & CS_MENU_ATTACHED)
		return s_attached_menu -> KeyDown(this, p_string, key);
	return False;
}

Boolean OXTObject::kup(OXTStringRef p_string, KeySym key)
{
	OXTAutoStringRef t_string;
	OXTMust(OXTStringFormat(&t_string, "%d", key));
	if (message_with_valueref_args(OXTM_raw_key_up, *t_string) == ES_NORMAL)
		return True;

	// MW-2005-08-31: We need an unsigned comparison here - otherwise accented characters
	//   don't trigger a keyup!
	// OK-2010-04-01: [[Bug 6215]] - Need to also check for arrow keys here using the KeySym
	//   as they don't have an ascii code.
	// TODO: filter out the C1 control codes too
	// SN-2014-09-10: [[ Bug 13348 ]] We need to take in consideration what is in the string, not the
	// key typed
	unichar_t t_char;
	t_char = OXTStringGetCharAtIndex(p_string, 0);
	if (t_char >= 32 && t_char != 127 && key != XK_Left && key != XK_Right && key != XK_Up && key != XK_Down)
		if (message_with_valueref_args(OXTM_key_up, p_string) == ES_NORMAL)
			return True;
	return False;
}

Boolean OXTObject::mfocus(int2 x, int2 y)
{
	if (state & CS_MENU_ATTACHED)
		return s_attached_menu -> MouseMove(this, x, y);
	return False;
}

void OXTObject::mdrag(void)
{
	message(OXTM_drag_start);
	OXTDragDropSetCandidate(this);
}

void OXTObject::mfocustake(OXTControl *target)
{
	parent->mfocustake(target);
}

void OXTObject::munfocus()
{}

Boolean OXTObject::mdown(uint2 which)
{
	if (state & CS_MENU_ATTACHED)
		return s_attached_menu -> MouseDown(this, which);
	return False;
}

Boolean OXTObject::mup(uint2 which, bool p_release)
{
	if (state & CS_MENU_ATTACHED)
		return s_attached_menu -> MouseUp(this, which, p_release);
	return False;
}

Boolean OXTObject::doubledown(uint2 which)
{
	return False;
}

Boolean OXTObject::doubleup(uint2 which)
{
	return False;
}

void OXTObject::timer(OXTNameRef mptr, OXTParameter *params)
{
	// Without a user interface message() writes an error of a message that the
	// engine sent (openCard, say) to the terminal, and it stayed. (A script that
	// waits has no error of its own.)
	OXTUncaughtErrorForget();

	if (OXTNameIsEqualToCaseless(mptr, OXTM_idle))
	{
		if (opened && hasownhandler(HH_IDLE)
		        && getstack()->gettool(this) == T_BROWSE)
		{
			if (message(mptr, params, True, True) == ES_ERROR)
				senderror();
			else
				OXTscreen->addtimer(this, OXTM_idle, OXTInterfaceRateSettings() . idle_rate);
		}
	}
	else
	{
		OXTHandler handler(HT_MESSAGE);
		handler.clearpass(); // detect passed messages
		Exec_stat stat = message(mptr, params, True, True);
		if (stat == ES_NOT_HANDLED && !handler.getpass())
        {
            OXTAutoStringRef t_mptr_string;
			if (params != nil)
            {
                OXTExecContext ctxt(this, nil, nil);
                OXTAutoValueRef t_value_valueref;
                OXTAutoStringRef t_value;
                if (!params->eval_argument(ctxt, &t_value_valueref) ||
                    !ctxt . ConvertToString(*t_value_valueref, &t_value) ||
                    !OXTStringFormat(&t_mptr_string, "%@ %@", mptr, *t_value))
                    return;
			}
			else
				t_mptr_string = OXTNameGetString(mptr);

			OXTHandler *t_handler;
			t_handler = findhandler(HT_MESSAGE, mptr);
			if (t_handler == NULL || !t_handler -> isprivate())
                domess(*t_mptr_string);

		}
		if (stat == ES_ERROR)
			OXTUncaughtErrorOfPendingMessage(this, mptr);
	}
}

uint2 OXTObject::gettransient() const
{
	return 0;
}

void OXTObject::applyrect(const OXTRectangle &nrect)
{
	rect = nrect;
}

void OXTObject::select()
{
	state |= CS_SELECTED;
}

void OXTObject::deselect()
{
	state &= ~CS_SELECTED;
}

bool OXTObject::isdeletable(bool p_check_flag)
{
    if (!parent || getscriptdepth() != 0 || OXTdispatcher -> getmenu() == this || OXTMenusGetMenuObject() == this)
    {
        OXTAutoValueRef t_long_name;
        getnameproperty(P_LONG_NAME, 0, &t_long_name);
        OXTeerror->add(EE_OBJECT_CANTREMOVE, 0, 0, *t_long_name);
        return false;
    }
    return true;
}

Boolean OXTObject::del(bool p_check_flag)
{
	return True;
}

void OXTObject::paste(void)
{
	OXTLog("Object: tried to paste %@", getname());
	OXTUnreachable();
}

void OXTObject::undo(Ustruct *us)
{
	OXTLog("Object:: tried to paste %@", getname());
	OXTUnreachable();
}

void OXTObject::freeundo(Ustruct *us)
{}

OXTStackHandle OXTObject::getstack()
{
	if (!parent)
		return OXTStackHandle(OXTDefaultStackGet());
	return parent->getstack();
}

// OXT-Beyond: what an error is told on its way out of a handler: the object
// the handler belongs to, or its file. These are not part of exechandler and
// execparenthandler, because those are on the stack once for each level of a
// script that calls itself, with all their variables, and an execution
// context is large (OXT_NOT_DURING_CALLS).
static OXT_NOT_DURING_CALLS void OXTObjectAddOwnerToError(OXTObject *p_object, OXTObject *p_owner)
{
    OXTExecContext ctxt(p_object, nil, nil);
    OXTAutoStringRef t_id;
    p_owner -> getstringprop(ctxt, 0, P_LONG_ID, False, &t_id);
    OXTeerror->add(EE_OBJECT_NAME, 0, 0, *t_id);
    OXTeerror->adderrorowner(p_owner->GetHandle());
}

static OXT_NOT_DURING_CALLS void OXTObjectAddFileToError(OXTHandler *p_handler)
{
    OXTAutoStringRef t_error;
    OXTMust(OXTStringFormat(&t_error, "%u", p_handler -> getfileindex()));
    OXTeerror -> add(EE_SCRIPT_FILEINDEX, 0, 0, *t_error);
}

// OXT-Beyond: tells what watches the messages (messageHandled, sent while the
//   messageMessages is true) of a handler that is about to run. A call keeps
//   its arguments in its own parameters until the handler takes them. What
//   watches can come by the same call, in a function that it uses as well, and
//   that call leaves the parameters empty: the handler then ran without its
//   arguments. So each argument is put aside until what watches is done.
//   (Not part of its callers, which are on the stack once for every handler
//   that runs.)
static ATTRIBUTE_NOINLINE void OXTObjectReportHandler(OXTObject *p_object, OXTHandler *p_handler, OXTParameter *p_params)
{
	if (p_params == nil)
	{
		p_object -> sendmessage(p_handler -> gettype(), p_handler -> getname(), True);
		return;
	}
	
	OXTContainer *t_container = nil;
	OXTExecValue t_value;
	t_value . type = kOXTExecValueTypeNone;
	t_value . valueref_value = nil;
	
	p_params -> swap_argument(t_container, t_value);
	OXTObjectReportHandler(p_object, p_handler, p_params -> getnext());
	p_params -> swap_argument(t_container, t_value);
	OXTExecTypeRelease(t_value);
}

// OXT-Beyond: (not a part of handleself either: that one is on the stack while
// a behavior's handler runs too)
OXT_NOT_DURING_CALLS Exec_stat OXTObject::exechandler(OXTHandler *hptr, OXTParameter *params)
{
	Exec_stat stat;
	if (OXTHandlersAreTooDeep((char *)&stat))
	{
		OXTeerror->add(EE_RECURSION_LIMIT, 0, 0);
		OXTErrorsSetObject(GetHandle());
		return ES_ERROR;
	}

	if (OXTMessageWatcher::IsTold())
		OXTObjectReportHandler(this, hptr, params);
	
	lockforexecution();
    OXTExecContext ctxt(this, m_script . GetHandlers(), hptr);
	if (OXTDebugger::HasTraceStack())
		stat = OXTDebugger::Run(hptr, ctxt, params);
	else
		stat = hptr->exec(ctxt, params);
	if (stat == ES_ERROR)
	{
		// MW-2011-06-23: [[ SERVER ]] If the handler has a file index, it
		//   isn't attached to an object. So record the error slightly
		//   differently.
		if (hptr -> getfileindex() == 0)
			OXTObjectAddOwnerToError(this, this);
		else
			OXTObjectAddFileToError(hptr);
	}
	unlockforexecution();

	return stat;
}

Exec_stat OXTObject::execparenthandler(OXTHandler *hptr, OXTParameter *params, OXTParentScriptUse *parentscript, OXTObject *p_parentscript_object)
{
	Exec_stat stat;
	if (OXTHandlersAreTooDeep((char *)&stat))
	{
		OXTeerror->add(EE_RECURSION_LIMIT, 0, 0);
		OXTErrorsSetObject(GetHandle());
		return ES_ERROR;
	}

	if (OXTMessageWatcher::IsTold())
		OXTObjectReportHandler(this, hptr, params);

	p_parentscript_object->lockforexecution();

    OXTExecContext ctxt(this, p_parentscript_object -> gethandlers(), hptr);
	ctxt.SetParentScript(parentscript, p_parentscript_object);
	if (OXTDebugger::HasTraceStack())
		stat = OXTDebugger::Run(hptr, ctxt, params);
	else
		stat = hptr->exec(ctxt, params);
	if (stat == ES_ERROR)
		OXTObjectAddOwnerToError(this, p_parentscript_object);
	p_parentscript_object->unlockforexecution();

	return stat;
}

// MW-2012-08-08: [[ BeforeAfter ]] This handler looks for the given handler type
//   in a parentScript, if any, and executes it if found. [ Inherited parentscripts
//   should be ignored for now as the semantics for those is not clear ].
Exec_stat OXTObject::handleparent(Handler_type p_handler_type, OXTNameRef p_message, OXTParameter *p_parameters)
{	
	Exec_stat t_stat;
	t_stat = ES_NOT_HANDLED;

	// Start with the first parentScript (Use), and loop until the chain is
	// exhausted. (Note that this is the chain of parentScript USES - it lies
	// parallel the chain of parentScript properties). If the parent object
	// hasn't been resolved, we are done.
	//
	// OXT-Beyond: The handlers may change the chain. The message goes on its
	//   way as it was
	for(OXTParentScriptPath t_path(m_script . GetBehavior()); t_path . GetObject() != NULL; t_path . Next())
	{
		// Fetch the object containing the script of this parentScript
		OXTObject *t_parent_object;
		t_parent_object = t_path . GetObject();

		// Make sure the parent object's script is compiled.
		t_parent_object -> parsescript(True);

		// If it has handlers, we have something to search, otherwise
		// continue to the next parentScript.
		if (t_parent_object -> gethandlers() != NULL)
		{
			// Search for the handler in the parent object's handler list.
			OXTHandler *t_parent_handler;
			if (t_parent_object -> gethandlers() -> findhandler(p_handler_type, p_message, t_parent_handler) == ES_NORMAL)
			{
				// If the handler is not private then execute it.
				if (!t_parent_handler -> isprivate())
				{
					// Execute the handler we have found in parent context
					t_stat = execparenthandler(t_parent_handler, p_parameters, t_path . GetUse(), t_parent_object);

					// If the execution didn't fall through due to passing.
					if (t_stat != ES_PASS && t_stat != ES_NOT_HANDLED)
						return t_stat;
				}
			}
		}
	}

	return t_stat;
}

// MW-2009-01-29: [[ Bug ]] Cards and stack parentScripts don't work.
// This method first looks for a handler for the given message in its own script,
// and executes it. If one is not found, or the message is passed, it moves onto
// the parentScript of the object.
Exec_stat OXTObject::handleself(Handler_type p_handler_type, OXTNameRef p_message, OXTParameter* p_parameters)
{	
	Exec_stat t_stat;
	t_stat = ES_NOT_HANDLED;

    // TODO[19681]: This can be removed when all engine messages are sent with
    // target.
    bool t_target_was_valid = OXTMessagePathGetTarget().IsValid();
    
	OXTObjectExecutionLock self_lock(this);

	// Make sure this object has its script compiled.
	parsescript(True);

	// MW-2012-08-08: [[ BeforeAfter ]] If we have a parentScript then see if there
	//   is a before handler to execute.
	if (p_handler_type == HT_MESSAGE && m_script . GetBehavior() != nil)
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
	if (m_script . GetHandlers() != NULL)
	{
		// Search for the handler in this object's handler list.
		OXTHandler *t_handler;
		if (m_script . GetHandlers() -> findhandler(p_handler_type, p_message, t_handler) == ES_NORMAL)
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
	if (m_script . GetBehavior() != nil && (t_main_stat == ES_PASS || t_main_stat == ES_NOT_HANDLED))
	{
		t_main_stat = handleparent(p_handler_type, p_message, p_parameters);
		if (t_main_stat == ES_ERROR)
			return t_main_stat;
	}
	
	// MW-2012-08-08: [[ BeforeAfter ]] If we have a parentScript then see if there
	//   is an after handler to execute.
	if (p_handler_type == HT_MESSAGE && m_script . GetBehavior() != nil)
	{
		// Try to invoke after handler.
		t_stat = handleparent(HT_AFTER, p_message, p_parameters);
		
		// If we encountered an exit all or error, we are done.
		if (t_stat == ES_ERROR || t_stat == ES_EXIT_ALL)
			return t_stat;
	}
    
    if (t_stat == ES_PASS || t_stat == ES_NOT_HANDLED)
    {
        if (t_target_was_valid && !OXTMessagePathGetTarget().IsValid())
        {
            t_main_stat = ES_NORMAL;
        }
    }

	// Return the result of executing the main handler in the object
	return t_main_stat;
}

Exec_stat OXTObject::handle(Handler_type htype, OXTNameRef mess, OXTParameter *params, OXTObject *pass_from)
{
	// OXT-Beyond: in HyperCard a background part's message went to the card
	//   before the background. So in a stack whose hyperTalkCompatible is
	//   true, a message passed up from one of a background group's controls
	//   goes on to the card, still naming that control as where it came
	//   from: the card then takes it to every background, this one
	//   included, and to the stack (OXTCard::handle). A message sent to the
	//   group itself, or brought to it by the card, is handled here as
	//   always.
	if (pass_from != nil && pass_from != this && gettype() == CT_GROUP &&
		parent && parent -> gettype() == CT_CARD &&
		static_cast<OXTGroup *>(this) -> isbackground() &&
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

	if (stat == ES_ERROR)
		OXTUncaughtErrorLeaves(this);

	return stat;
}

void OXTObject::closemenu(Boolean kfocus, Boolean disarm)
{
	if (state & CS_MENU_ATTACHED)
		s_attached_menu -> Close(this, kfocus, disarm);
}

void OXTObject::recompute()
{
}

void OXTObject::toolchanged(Tool p_new_tool)
{
	if (getNativeLayer() != nil)
		getNativeLayer()->OnToolChanged(p_new_tool);
}

void OXTObject::layerchanged()
{
	if (getNativeLayer() != nil)
		getNativeLayer()->OnLayerChanged();
}

void OXTObject::visibilitychanged(bool p_visible)
{
	if (getNativeLayer() != nil)
		getNativeLayer()->OnVisibilityChanged(p_visible);
}

void OXTObject::geometrychanged(const OXTRectangle &p_rect)
{
	if (getNativeLayer() != nil)
		getNativeLayer()->OnGeometryChanged(GetNativeViewRect(p_rect));
}

void OXTObject::viewportgeometrychanged(const OXTRectangle &p_rect)
{
	if (getNativeLayer() != nil)
		getNativeLayer()->OnViewportGeometryChanged(p_rect);
}

void OXTObject::OnViewTransformChanged()
{
	if (getNativeLayer() != nil)
		getNativeLayer()->OnViewTransformChanged();
}

void OXTObject::OnOpen()
{
	if (getNativeLayer() != nil)
		getNativeLayer()->OnAttach();
}

void OXTObject::OnClose()
{
	if (getNativeLayer() != nil)
		getNativeLayer()->OnDetach();
}

void OXTObject::OnAttach()
{
	if (getNativeLayer() != nil)
		getNativeLayer()->OnAttach();
}

void OXTObject::OnDetach()
{
	if (getNativeLayer() != nil)
		getNativeLayer()->OnDetach();
}

OXTRectangle OXTObject::getrectangle(bool p_effective) const
{
    if (!p_effective)
        return getrect();
    
    OXTRectangle t_rect = getrect();
    OXTU_reduce_rect(t_rect, gettransient());
    return t_rect;
}

bool OXTObject::changeflag(bool setting, uint32_t mask)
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

bool OXTObject::changestate(bool setting, uint32_t mask)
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

void OXTObject::setflag(uint4 on, uint4 flag)
{
	if (on)
		flags |= flag;
	else
		flags &= ~flag;
}

void OXTObject::setextraflag(uint4 on, uint4 flag)
{
	if (on)
		extraflags |= flag;
	else
		extraflags &= ~flag;
}

void OXTObject::setstate(Boolean on, uint4 newstate)
{
	if (on)
		state |= newstate;
	else
		state &= ~newstate;
}



Exec_stat OXTObject::setsprop(Properties which, OXTStringRef s)
{
    OXTExecContext ctxt(this, nil, nil);
    setstringprop(ctxt, 0, which, False, s);
    
    return ctxt . HasError() ? ES_ERROR : ES_NORMAL;
}

void OXTObject::help()
{
	message(OXTM_help);
	OXTToolsGoBack();
	getstack()->resetcursor(True);
}

Boolean OXTObject::resizeparent()
{
	if (parent && parent->gettype() == CT_GROUP)
	{
		OXTGroup *gptr = parent.GetAs<OXTGroup>();
        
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
static double OXTObjectColorLuminance(const OXTColor &p_color)
{
	double t_rgb[3] = { p_color.red / 65535.0, p_color.green / 65535.0, p_color.blue / 65535.0 };
	for (int i = 0; i < 3; i++)
		t_rgb[i] = t_rgb[i] <= 0.03928 ? t_rgb[i] / 12.92 : pow((t_rgb[i] + 0.055) / 1.055, 2.4);
	return 0.2126 * t_rgb[0] + 0.7152 * t_rgb[1] + 0.0722 * t_rgb[2];
}

double OXTObjectColorContrast(const OXTColor &p_a, const OXTColor &p_b)
{
	double t_a = OXTObjectColorLuminance(p_a);
	double t_b = OXTObjectColorLuminance(p_b);
	return (OXTMax(t_a, t_b) + 0.05) / (OXTMin(t_a, t_b) + 0.05);
}

/* OXT-Beyond: the list that an option menu (Windows, Linux and the web) or
 * a combo box shows is a list field of its own, in a stack whose parent is
 * the button (OXTButton::findmenu, OXTStack::createmenu). The field fills its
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
bool OXTObject::getmenulistcolors(OXTContextType dc_type, OXTColor &r_back, OXTColor &r_fore)
{
	if (gettype() != CT_FIELD || !getstate(CS_MENUFIELD) || (flags & F_DISABLED) || !(flags & F_OPAQUE))
		return false;
	if (OXTThemeGetLook() == LF_MOTIF || IsMacLF())
		return false;

	uint2 i;
	if (getcindex(DI_BACK, i) || getpindex(DI_BACK, i) || getcindex(DI_FORE, i) || getpindex(DI_FORE, i))
		return false;
	if (!parent.IsValid() || !getstack().IsValid())
		return false;

	// The words, as they inherit their colour
	OXTColor t_fore;
	OXTPatternRef t_pattern = nil;
	int2 t_x, t_y;
	if (!parent -> getforecolor(DI_FORE, False, True, t_fore, t_pattern, t_x, t_y, dc_type, this) || t_pattern != nil)
		return false;

	// The list, as getforecolor fills it: the theme's, else white
	OXTColor t_back;
	OXTPlatformControlType t_type;
	OXTPlatformControlPart t_part;
	OXTPlatformControlState t_state;
	OXTPlatformThemeProperty t_prop;
	OXTPlatformThemePropertyType t_prop_type;
	if (!getthemeselectorsforprop(P_BACK_COLOR, t_type, t_part, t_state, t_prop, t_prop_type) ||
	    !OXTPlatformGetControlThemePropColor(t_type, t_part, t_state, t_prop, t_back))
		t_back = OXTscreen -> getwhite();

	if (OXTObjectColorContrast(t_fore, t_back) >= 1.5)
		return false;

	// The button's background colour, its own or the first above it; none
	// when the first is a pattern
	for (OXTObject *t_object = getstack() -> getparent(); t_object != nil && t_object != OXTdispatcher; t_object = t_object -> getparent())
	{
		if (t_object -> getpindex(DI_BACK, i))
			break;
		if (t_object -> getcindex(DI_BACK, i))
		{
			OXTColor t_color;
			OXTPatternRef t_none = nil;
			if (t_object -> getforecolor(DI_BACK, False, False, t_color, t_none, t_x, t_y, dc_type, t_object) &&
			    t_none == nil && OXTObjectColorContrast(t_fore, t_color) >= 4.5)
			{
				r_back = t_color;
				r_fore = t_fore;
				return true;
			}
			break;
		}
	}

	// The theme's words on the list, else black or white
	OXTColor t_words;
	if (!getthemeselectorsforprop(P_FORE_COLOR, t_type, t_part, t_state, t_prop, t_prop_type) ||
	    !OXTPlatformGetControlThemePropColor(t_type, t_part, t_state, t_prop, t_words) ||
	    OXTObjectColorContrast(t_words, t_back) < 4.5)
	{
		OXTColor t_black = OXTscreen -> getblack();
		OXTColor t_white = OXTscreen -> getwhite();
		t_words = OXTObjectColorContrast(t_black, t_back) >= OXTObjectColorContrast(t_white, t_back) ? t_black : t_white;
	}
	r_back = t_back;
	r_fore = t_words;
	return true;
}

/* OXT-Beyond: whether black words read better on a colour than white ones
 * (the WCAG's contrast, OXTObjectColorContrast): its luminance is above
 * 0.179, about the grey 118,118,118 */
static bool OXTObjectColorIsLight(const OXTColor &p_color)
{
	return OXTObjectColorLuminance(p_color) > 0.179129;
}

/* OXT-Beyond: the object, this one or the first above it, whose colour or
 * pattern for p_di this one takes (getforecolor); nil when none has one, and
 * the appearance gives it. r_from_owner: whether that is a stack that owns
 * this object's own one, whose window is then drawn in another's colour. */
OXTObject *OXTObject::getcolorsource(uint2 p_di, bool &r_from_owner)
{
	r_from_owner = false;
	bool t_owner = false;
	for (OXTObject *t_object = this; t_object != nil && t_object != OXTdispatcher; t_object = t_object -> getparent())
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
enum OXTObjectUnderlay
{
	// Nothing that changes what is behind them: no more than words and thin
	// lines, as a label, a frame or a group with no fill draws, or something
	// that is under no more than half of them
	kOXTObjectUnderlayNone,
	// One colour
	kOXTObjectUnderlayColor,
	// Anything else: a picture, a gradient, a pattern, a shape's edge, or
	// what the theme draws
	kOXTObjectUnderlayOther,
};

/* OXT-Beyond: what this group (OXTGroup::draw) or card
 * (OXTCard::drawbackground) fills its inside with. The frame that the theme
 * draws for a group has no fill. r_from_owner is as getbehindcolor's. */
static OXTObjectUnderlay OXTObjectGetInside(OXTObject *p_object, OXTContextType p_type, OXTColor &r_color, bool *r_from_owner)
{
	uint2 i;
	Boolean t_hilite = False;
	if (p_object -> gettype() == CT_GROUP)
	{
		if (OXTThemeGetCurrent() != NULL && p_object -> getstack() -> hasmenubar() &&
		    p_object -> hasname(p_object -> getstack() -> getmenubar()))
			return kOXTObjectUnderlayOther;
		uint4 t_flags = p_object -> getflags();
		if (!(t_flags & F_OPAQUE))
			return kOXTObjectUnderlayNone;
		if (OXTThemeGetCurrent() != NULL && p_object -> getborderwidth() == DEFAULT_BORDER &&
		    !p_object -> getcindex(DI_BACK, i) && !p_object -> getpindex(DI_BACK, i) &&
		    (t_flags & F_SHOW_BORDER) && (t_flags & F_3D) &&
		    OXTThemeGetCurrent() -> iswidgetsupported(WTHEME_TYPE_GROUP_FRAME))
			return kOXTObjectUnderlayNone;
	}
	else
	{
		Window_mode t_mode = p_object -> getstack() -> getmode();
		t_hilite = OXTThemeGetLook() == LF_WIN95 && (t_mode == WM_COMBO || t_mode == WM_OPTION);
	}

	OXTPatternRef t_pattern = nil;
	int2 t_x, t_y;
	if (r_from_owner != nil)
		p_object -> getcolorsource(DI_BACK, *r_from_owner);
	if (!p_object -> getforecolor(DI_BACK, False, t_hilite, r_color, t_pattern, t_x, t_y, p_type, p_object) || t_pattern != nil)
		return kOXTObjectUnderlayOther;
	return kOXTObjectUnderlayColor;
}

static OXTObjectUnderlay OXTObjectGetUnderlays(OXTObject *p_parent, OXTObject *p_above, const OXTRectangle &p_rect, uint4 p_area, OXTContextType p_type, OXTColor &r_color, bool *r_from_owner);

/* OXT-Beyond: what this control puts under p_rect, the part that shows of
 * one that is drawn after it, on a Mac. It has to be under at least p_area
 * of that: an icon or a panel that only reaches under the edge of a label
 * is not what its words are on. */
static OXTObjectUnderlay OXTObjectGetUnderlay(OXTControl *p_control, const OXTRectangle &p_rect, uint4 p_area, OXTContextType p_type, OXTColor &r_color, bool *r_from_owner)
{
	OXTRectangle t_part = OXTU_intersect_rect(p_control -> getrect(), p_rect);
	if ((uint4)t_part . width * t_part . height < p_area ||
	    !p_control -> isvisible(false) || p_control -> getopacity() == 0)
		return kOXTObjectUnderlayNone;

	OXTObjectUnderlay t_underlay = kOXTObjectUnderlayOther;
	uint4 t_flags = p_control -> getflags();
	switch (p_control -> gettype())
	{
	case CT_FIELD:
		if (!(t_flags & F_OPAQUE))
			t_underlay = kOXTObjectUnderlayNone;
		else if (p_control -> getwordsbackcolor(p_type, r_color, r_from_owner))
			t_underlay = kOXTObjectUnderlayColor;
		break;
	case CT_BUTTON:
		if (getstyleint(t_flags) == F_MENU)
		{
			// A Mac fills no menu (OXTButton::draw). A pulldown without a
			// border is its name only, and a tab panel's pane lets through
			// what is behind it (OXTMacThemeDrawTabPane)
			uint2 t_mode = static_cast<OXTButton *>(p_control) -> getmenumode();
			if (t_mode == WM_TOP_LEVEL || (t_mode == WM_PULLDOWN && !(t_flags & F_SHOW_BORDER)))
				t_underlay = kOXTObjectUnderlayNone;
		}
		else if (!(t_flags & F_OPAQUE))
		{
			if (!(t_flags & F_SHOW_ICON))
				t_underlay = kOXTObjectUnderlayNone;
		}
		else if (getstyleint(t_flags) != F_OVAL_BUTTON && p_control -> getwordsbackcolor(p_type, r_color, r_from_owner))
			t_underlay = kOXTObjectUnderlayColor;
		break;
	case CT_GRAPHIC:
		{
			bool t_filled;
			OXTPatternRef t_pattern = nil;
			int2 t_x, t_y;
			if (!static_cast<OXTGraphic *>(p_control) -> getfillon(t_part, t_filled))
				break;
			if (!t_filled)
				t_underlay = kOXTObjectUnderlayNone;
			else if (p_control -> getforecolor(DI_BACK, False, False, r_color, t_pattern, t_x, t_y, p_type, p_control) && t_pattern == nil)
			{
				t_underlay = kOXTObjectUnderlayColor;
				if (r_from_owner != nil)
					p_control -> getcolorsource(DI_BACK, *r_from_owner);
			}
		}
		break;
	case CT_GROUP:
		t_underlay = OXTObjectGetUnderlays(p_control, nil, t_part, p_area, p_type, r_color, r_from_owner);
		if (t_underlay == kOXTObjectUnderlayNone)
			t_underlay = OXTObjectGetInside(p_control, p_type, r_color, r_from_owner);
		break;
	default:
		break;
	}

	// It is that colour only where it lets nothing through
	if (t_underlay == kOXTObjectUnderlayColor &&
	    (p_control -> getopacity() != 255 ||
	     (p_control -> getink() != GXcopy && p_control -> getink() != GXblendSrcOver) ||
	     p_control -> getbitmapeffects() != nil))
		return kOXTObjectUnderlayOther;
	return t_underlay;
}

/* OXT-Beyond: what the controls of this group or card that are drawn before
 * p_above, or all of them when it is nil, put under p_rect: the last one
 * drawn that puts anything under p_area of it. */
static OXTObjectUnderlay OXTObjectGetUnderlays(OXTObject *p_parent, OXTObject *p_above, const OXTRectangle &p_rect, uint4 p_area, OXTContextType p_type, OXTColor &r_color, bool *r_from_owner)
{
	OXTObjectUnderlay t_underlay = kOXTObjectUnderlayNone;
	if (p_parent -> gettype() == CT_GROUP)
	{
		OXTControl *t_first = static_cast<OXTGroup *>(p_parent) -> getcontrols();
		if (t_first == nil || p_above == t_first)
			return kOXTObjectUnderlayNone;
		// (the one before the first is the last)
		OXTControl *t_control = p_above != nil ? static_cast<OXTControl *>(p_above) : t_first;
		do
		{
			t_control = t_control -> prev();
			t_underlay = OXTObjectGetUnderlay(t_control, p_rect, p_area, p_type, r_color, r_from_owner);
		}
		while (t_underlay == kOXTObjectUnderlayNone && t_control != t_first);
	}
	else
	{
		OXTObjptr *t_first = static_cast<OXTCard *>(p_parent) -> getobjptrs();
		if (t_first == nil)
			return kOXTObjectUnderlayNone;
		OXTObjptr *t_ptr = t_first;
		// (by its id: a card can have thousands, and this is asked of each
		// as it is drawn)
		while (t_ptr -> getid() != p_above -> getid())
		{
			t_ptr = t_ptr -> next();
			if (t_ptr == t_first)
				return kOXTObjectUnderlayOther;
		}
		while (t_underlay == kOXTObjectUnderlayNone && t_ptr != nil && t_ptr != t_first)
		{
			t_ptr = t_ptr -> prev();
			OXTControl *t_control = t_ptr -> getref();
			if (t_control != nil)
				t_underlay = OXTObjectGetUnderlay(t_control, p_rect, p_area, p_type, r_color, r_from_owner);
		}
	}
	return t_underlay;
}

/* OXT-Beyond: the colour behind this control: the inside of the first group
 * above it that fills its own, else its card's (OXTObjectGetInside). False
 * when that cannot be told: a pattern, a menu bar, and anything that is not
 * on a card. Another control under this one is not seen, unless p_others
 * asks for it, which only a Mac does (OXTObjectGetUnderlay): then a panel
 * under more than half of this one, a graphic or a field, say, gives its
 * colour, and it is false for a picture there. r_from_owner, if given:
 * whether the colour is one the window takes from the stack that owns its
 * own (getcolorsource). */
bool OXTObject::getbehindcolor(OXTContextType p_type, OXTColor &r_back, bool *r_from_owner, bool p_others)
{
	OXTRectangle t_rect = rect;
	OXTObject *t_object = this;
	for (OXTObject *t_parent = parent; t_parent != nil; t_parent = t_parent -> getparent())
	{
		if (t_parent -> gettype() != CT_GROUP && t_parent -> gettype() != CT_CARD)
			return false;

		OXTObjectUnderlay t_underlay = kOXTObjectUnderlayNone;
		if (p_others)
		{
			// (a group shows only what is inside it)
			if (t_parent -> gettype() == CT_GROUP)
				t_rect = OXTU_intersect_rect(t_rect, t_parent -> getrect());
			t_underlay = OXTObjectGetUnderlays(t_parent, t_object, t_rect, (uint4)t_rect . width * t_rect . height / 2 + 1, p_type, r_back, r_from_owner);
		}
		if (t_underlay == kOXTObjectUnderlayNone)
			t_underlay = OXTObjectGetInside(t_parent, p_type, r_back, r_from_owner);
		if (t_underlay != kOXTObjectUnderlayNone)
			return t_underlay == kOXTObjectUnderlayColor;

		t_object = t_parent;
	}
	return false;
}

/* OXT-Beyond: the colour that the words of this field or button are drawn
 * on, as the engine fills what is under them: its own inside when it fills
 * that (as OXTField::drawrect and OXTButton::draw do, with the colour they
 * ask for), else what is behind it (getbehindcolor). False when that cannot
 * be told: there, a pattern, the face the theme draws for a push button
 * with no colour of its own (the web's aside: getwebthemeface), and a
 * button's fill reversed to its hilite colour. A Mac fills no menu, so one
 * whose face it does not draw either (getmacface) is on what is behind it.
 * r_from_owner and p_others are as getbehindcolor's. */
bool OXTObject::getwordsbackcolor(OXTContextType p_type, OXTColor &r_back, bool *r_from_owner, bool p_others)
{
	OXTPatternRef t_pattern = nil;
	int2 t_x, t_y;
	uint2 i;

	if (r_from_owner != nil)
		*r_from_owner = false;

	bool t_fills = (flags & F_OPAQUE) != 0;
#if defined(_MACOSX) && !defined(_SERVER)
	// (as OXTButton::draw skips the fill of one)
	if (gettype() == CT_BUTTON && getstyleint(flags) == F_MENU && OXTThemeGetCurrent() != NULL)
		t_fills = false;
#endif
	if (t_fills)
	{
		if (gettype() == CT_FIELD)
		{
			Boolean t_hilite = (flags & F_SHOW_BORDER) && (!(flags & F_F_AUTO_ARM) || OXTThemeGetLook() == LF_WIN95);
			// (with its border it is the theme's field colour, whatever
			// is above it)
			if (r_from_owner != nil && !t_hilite)
				getcolorsource(DI_BACK, *r_from_owner);
			return getforecolor(DI_BACK, False, t_hilite, r_back, t_pattern, t_x, t_y, p_type, this) && t_pattern == nil;
		}
		if (gettype() == CT_BUTTON)
		{
			// As OXTButton::draw fills it (buttondraw.cpp, t_fill_rev and
			// t_fill_hilite there). A push button with no colour of its
			// own is the theme's face. A fill reversed to the hilite colour
			// (a button hilited or armed, a check box with an icon) keeps
			// the words it has: in Windows' dark mode the theme's hilite is
			// its accent, which is light by OXTObjectColorIsLight, and a
			// stack with no colours at all must not change. A check box or
			// a radio button without an icon is not reversed when hilited,
			// so it keeps its words checked or not
			if (standardbtn() && !getcindex(DI_BACK, i) && !getpindex(DI_BACK, i))
				return false;
			uint2 t_style = getstyleint(flags);
			bool t_indicator = t_style == F_CHECK || t_style == F_RADIO;
			bool t_loff = (flags & F_3D) && OXTThemeGetLook() == LF_WIN95 && (state & CS_HILITED) &&
			              (t_style == F_STANDARD || (t_indicator && (flags & F_SHOW_ICON)));
			bool t_white = OXTThemeGetLook() != LF_MOTIF && (flags & F_AUTO_ARM) && (state & CS_ARMED) && !(flags & F_SHOW_BORDER);
			bool t_fill_rev = ((((state & CS_HILITED) && (flags & F_HILITE_FILL)) ||
			                    ((state & CS_ARMED) && (flags & F_ARM_FILL)) ||
			                    ((state & CS_ARMED) && !(flags & F_SHOW_BORDER) && OXTThemeGetLook() != LF_MOTIF)) &&
			                   !t_loff && ((flags & F_SHOW_ICON) || !t_indicator)) ||
			                  (t_white && (state & CS_KFOCUSED) && !(state & CS_SUBMENU));
			if (t_fill_rev)
				return false;
			bool t_fill_hilite = t_white || ((state & CS_ARMED) && !(flags & F_SHOW_BORDER));
			if (!t_fill_hilite && static_cast<OXTButton *>(this) -> getwebthemeface(p_type, r_back))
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
bool OXTObject::getreadablewords(uint2 p_di, OXTContextType p_type, const OXTColor *p_theme_words, OXTColor &r_words)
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
	else if (gettype() != CT_BUTTON || static_cast<OXTButton *>(this) -> getmenucontrol() != MENUCONTROL_NONE)
		return false;

	bool t_words_from_owner, t_fill_from_owner;
	OXTObject *t_source = getcolorsource(DI_FORE, t_words_from_owner);
	getstack() -> getcolorsource(DI_BACK, t_fill_from_owner);
	bool t_disabled = (flags & F_DISABLED) != 0;
	if (t_disabled)
		t_words_from_owner = false;
	if (!t_words_from_owner && !t_fill_from_owner && !(t_disabled && gettype() == CT_BUTTON))
		return false;

	OXTColor t_words;
	if (p_theme_words != nil)
		t_words = *p_theme_words;
	else
	{
		uint2 i;
		if (t_source == nil || !t_source -> getcindex(DI_FORE, i))
			return false;
		t_words = t_source -> getcolors()[i];
	}

	OXTColor t_back;
	bool t_back_from_owner = false;
	if (gettype() == CT_BUTTON && static_cast<OXTButton *>(this) -> getmacface(p_type, t_back, t_back_from_owner))
	{
		if (!t_words_from_owner && !t_back_from_owner && !t_disabled)
			return false;
	}
	else
	{
		// (a paragraph's or a text run's own colour, as in getlegacywords)
		const OXTColor *t_words_back = nil;
		if (gettype() == CT_FIELD)
			t_words_back = static_cast<OXTField *>(this) -> getwordsback();
		if (t_words_back != nil)
			t_back = *t_words_back;
		else if (!getwordsbackcolor(p_type, t_back, &t_back_from_owner, true))
			return false;

		if (t_words_from_owner == t_back_from_owner)
			return false;
	}

	bool t_light = OXTObjectColorIsLight(t_back);
	if (OXTObjectColorContrast(t_words, t_back) >= (t_disabled ? 2.0 : p_theme_words != nil ? 3.0 : 1.5))
	{
		extern bool OXTPlatformGetSystemAppearanceIsDark(void);
		if (p_theme_words != nil || gettype() != CT_BUTTON || t_back_from_owner ||
		    t_light || OXTObjectColorIsLight(t_words) ||
		    p_type == CONTEXT_TYPE_PRINTER || !OXTPlatformGetSystemAppearanceIsDark())
			return false;
	}
	r_words = t_light ? OXTscreen -> getblack() : OXTscreen -> getwhite();

	if (t_disabled)
	{
		r_words . red = (r_words . red + t_back . red) / 2;
		r_words . green = (r_words . green + t_back . green) / 2;
		r_words . blue = (r_words . blue + t_back . blue) / 2;
	}
	if (t_selected)
	{
		OXTColor t_selection;
		OXTPatternRef t_pattern = nil;
		int2 t_x, t_y;
		if (!getforecolor(DI_PSEUDO_TEXT_BACKGROUND_SEL, False, True, t_selection, t_pattern, t_x, t_y, p_type, this) || t_pattern != nil)
			return false;
		return OXTObjectColorContrast(r_words, t_selection) > OXTObjectColorContrast(t_words, t_selection);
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
 * OXTObjectColorIsLight). What they are drawn on is a paragraph's or a text
 * run's own backgroundColor while those words are drawn or read
 * (OXTField::getwordsback: a field with a white background of its own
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
 * On a Mac what a name is on is known (OXTButton::getmacface): in the dark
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
 * drawn in (for a chunk of a field's text, OXTBlock::GetEffectiveForeColor). */
void OXTObject::getlegacywords(uint2 p_di, OXTContextType p_type, OXTColor &x_words)
{
	if (p_di != DI_FORE && p_di != DI_PSEUDO_TEXT_COLOR && p_di != DI_PSEUDO_BUTTON_TEXT)
		return;

	// (in either appearance, in a window that takes the colour under them
	// from the stack that owns its own, on a Mac)
	OXTColor t_readable_words;
	if (getreadablewords(p_di, p_type, &x_words, t_readable_words))
	{
		x_words = t_readable_words;
		return;
	}

	OXTButton *t_button = nil;
	bool t_menu = false;
	if (gettype() == CT_FIELD)
	{
		if (getstate(CS_MENUFIELD) || !parent.IsValid() || parent -> gettype() == CT_BUTTON)
			return;
	}
	else if (gettype() == CT_BUTTON)
	{
		t_button = static_cast<OXTButton *>(this);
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
	if (!OXTObjectColorIsLight(x_words))
		return;

	// What the words are on: a paragraph's or a text run's own colour while
	// those words are drawn or read (OXTField::getwordsback), or the face that
	// a Mac draws under a button's name (getmacface), else what the control,
	// the group under it or its card fills (getwordsbackcolor)
	OXTColor t_back;
	bool t_face_from_owner;
	const OXTColor *t_words_back = nil;
	if (gettype() == CT_FIELD)
		t_words_back = static_cast<OXTField *>(this) -> getwordsback();
	if (t_words_back != nil)
		t_back = *t_words_back;
	else if (t_button != nil &&
	         (t_button -> getmacface(p_type, t_back, t_face_from_owner) ||
	          (t_menu && t_button -> getmenumode() == WM_PULLDOWN && getwordsbackcolor(p_type, t_back, nil, true))))
	{
		// (the name of a disabled one is grey, and a combo box's is in its
		// field)
		if ((flags & F_DISABLED) || (t_menu && t_button -> getmenumode() == WM_COMBO) ||
		    OXTObjectColorContrast(x_words, t_back) >= 3.0)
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
		for (OXTObject *t_object = this; t_object != nil && t_object != OXTdispatcher; t_object = t_object -> getparent())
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
	if (!OXTObjectColorIsLight(t_back))
		return;

	OXTSystemAppearance t_appearance;
	OXTscreen -> getsystemappearance(t_appearance);
#if defined(TARGET_PLATFORM_LINUX)
	// On Linux the words are the GTK theme's, and a dark theme's are light
	// whether or not a script has the systemAppearance follow the desktop
	// (the useDesktopAppearance, false by default): there a theme whose
	// windows are dark is a dark appearance too. Up to 0.2.10 the words of
	// an old stack stayed white on its light colours on such a desktop
	OXTColor t_window;
	if (OXTPlatformGetControlThemePropColor(kOXTPlatformControlTypeWindow, kOXTPlatformControlPartNone, kOXTPlatformControlStateNormal, kOXTPlatformThemePropertyBackgroundColor, t_window) &&
	    !OXTObjectColorIsLight(t_window))
		t_appearance = kOXTSystemAppearanceDark;
#elif defined(_MACOSX) && !defined(_SERVER)
	// On a Mac the words are the system's colours, in an engine without a
	// screen (-ui) too: white in the dark appearance, while the
	// systemAppearance of such an engine is always light
	// (OXTUIDC::getsystemappearance). Up to 0.2.10 an old stack's words
	// stayed white on its light colours there (bwmilby,
	// beyond-experimental#175)
	extern bool OXTPlatformGetSystemAppearanceIsDark(void);
	if (OXTPlatformGetSystemAppearanceIsDark())
		t_appearance = kOXTSystemAppearanceDark;
#endif
	if (t_appearance != kOXTSystemAppearanceDark)
		return;

	x_words = OXTscreen -> getblack();
}

// OXT-Beyond: getforecolor() is below, after its parts.

// The kind of colour that an object is given (by its foregroundColor and so on) for what is
// drawn: a field and a button have kinds of their own for their text
static uint2 getforecolor_kind(uint2 p_di)
{
    switch (p_di)
    {
        case DI_PSEUDO_TEXT_COLOR:
        case DI_PSEUDO_TEXT_COLOR_SEL_FORE:
        case DI_PSEUDO_BUTTON_TEXT:
            return DI_FORE;
            
        case DI_PSEUDO_TEXT_BACKGROUND:
        case DI_PSEUDO_TEXT_COLOR_SEL_BACK:
        case DI_PSEUDO_BUTTON_TEXT_SEL:
            return DI_BACK;
            
        case DI_PSEUDO_TEXT_BACKGROUND_SEL:
            return DI_HILITE;
        
        default:
            return p_di;
    }
}

// The property of the theme that says it. x_selected becomes true for what is only drawn of
// something selected
static Properties getforecolor_property(uint2 p_di, bool &x_selected)
{
    switch (p_di)
    {
        case DI_TOP:
            return P_TOP_COLOR;
            
        case DI_BOTTOM:
            return P_BOTTOM_COLOR;
            
        case DI_PSEUDO_TEXT_COLOR_SEL_FORE:
        case DI_PSEUDO_TEXT_COLOR_SEL_BACK:
        case DI_PSEUDO_BUTTON_TEXT_SEL:
            x_selected = true;
            return P_FORE_COLOR;
            
        case DI_FORE:
        case DI_PSEUDO_TEXT_COLOR:
        case DI_PSEUDO_BUTTON_TEXT:
            return P_FORE_COLOR;
            
        case DI_BACK:
        case DI_PSEUDO_TEXT_BACKGROUND:
            return P_BACK_COLOR;
            
        case DI_HILITE:
        case DI_PSEUDO_TEXT_BACKGROUND_SEL:
            return P_HILITE_COLOR;
            
        case DI_FOCUS:
            return P_FOCUS_COLOR;
            
        case DI_BORDER:
            return P_BORDER_COLOR;
            
        case DI_SHADOW:
            return P_SHADOW_COLOR;

        default:
            OXTUnreachableReturn(P_UNDEFINED);
    }
}

// Whether what has no colour of its own takes the engine's dark ones: on a Mac, in the dark
// appearance, but not on paper
static bool getforecolor_dark(OXTContextType p_type)
{
#if defined(_MACOSX) && !defined(_SERVER)
    extern bool OXTPlatformGetSystemAppearanceIsDark(void);
    return p_type != CONTEXT_TYPE_PRINTER && OXTPlatformGetSystemAppearanceIsDark();
#else
    return false;
#endif
}

// What they fill with, other than a button
static void getforecolor_darkfill(OXTColor &r_color)
{
    r_color . red = 0x3d3d;
    r_color . green = 0x3d3d;
    r_color . blue = 0x3d3d;
}

// The theme's colour of a control's inside, whatever colour its owners have, so that controls
// always have the appropriate one (particularly fields)
void OXTObject::getinsidecolor(OXTContextType p_type, bool p_selected, OXTColor &r_color)
{
    OXTPlatformControlType t_control_type;
    OXTPlatformControlPart t_control_part;
    OXTPlatformControlState t_control_state;
    OXTPlatformThemeProperty t_theme_prop;
    OXTPlatformThemePropertyType t_theme_prop_type;
    if (getthemeselectorsforprop(P_BACK_COLOR, t_control_type, t_control_part, t_control_state, t_theme_prop, t_theme_prop_type))
    {
        if (p_selected)
            t_control_state |= kOXTPlatformControlStateSelected;
        
        if (OXTPlatformGetControlThemePropColor(t_control_type, t_control_part, t_control_state, t_theme_prop, r_color))
            return;
    }

    // No themed colour available: white, or for the list of a combo box (tperry, 7-12-2025)
    // the dark ones of a Mac
    if (getforecolor_dark(p_type))
        getforecolor_darkfill(r_color);
    else
        r_color = OXTscreen->getwhite();
}

// Whether the engine has a dark colour of its own for this, which is taken before the theme's
// while getforecolor_dark() (tperry, 11-10-2025)
bool OXTObject::hasdarkcolor(Properties p_which)
{
    if (p_which != P_BACK_COLOR && p_which != P_FORE_COLOR)
        return false;

    switch (gettype())
    {
        case CT_BUTTON:
            // (a menu is drawn by the theme)
            return getstyleint(flags) != F_MENU;

        case CT_STACK:
        case CT_CARD:
            // OXT-Beyond: drawn in the Mac's own window and text colours, as
            // the appearance shows them now, the ones the effective
            // backgroundColor and foregroundColor read; before, a fixed
            // 61,61,61 and white that a script could not read (bwmilby,
            // openxtalk.org p=25665, p=25668). The legacy theme has no window
            // colour, so it keeps 61,61,61 (getenginecolor)
            return false;

        case CT_FIELD:
            // OXT-Beyond: nor what fills a field. With its border a field takes the
            // theme's field colour (getinsidecolor); without one (or disabled, or an autoArm
            // one) it inherits its colour, and where nothing above it has one either
            // it takes the theme's too, in LiveCode Community and here in the light
            // appearance. In the dark it was filled with a fixed 61,61,61, so a
            // field changed colour as its showBorder was turned off (neville,
            // openxtalk.org p=27935). The list a combo box shows is drawn as a menu
            // and keeps 61,61,61 (OXTStack::createmenu)
            return p_which != P_BACK_COLOR || getstate(CS_MENUFIELD);

        default:
            return true;
    }
}

// The theme's colour, for an object where neither it nor an owner has one. False if the theme
// has none either
bool OXTObject::getthemecolor(Properties p_which, uint2 p_di, Boolean p_reversed, OXTContextType p_type, bool p_selected, OXTColor &r_color)
{
    if (getforecolor_dark(p_type) && hasdarkcolor(p_which))
        return false;

    OXTPlatformControlType t_control_type;
    OXTPlatformControlPart t_control_part;
    OXTPlatformControlState t_control_state;
    OXTPlatformThemeProperty t_theme_prop;
    OXTPlatformThemePropertyType t_theme_prop_type;
    if (!getthemeselectorsforprop(p_which, t_control_type, t_control_part, t_control_state, t_theme_prop, t_theme_prop_type))
        return false;

    if (p_selected)
        t_control_state |= kOXTPlatformControlStateSelected;
#if defined(_MACOSX) && !defined(_SERVER)
    // OXT-Beyond: a stack or card printed takes the light appearance's
    // colours, as the dark ones leave the printer out. So do the
    // words of the chosen tab, as the tab is light on paper
    if (p_type == CONTEXT_TYPE_PRINTER &&
        (gettype() == CT_STACK || gettype() == CT_CARD ||
         (p_di == DI_PSEUDO_BUTTON_TEXT_SEL && gettype() == CT_BUTTON && static_cast<OXTButton *>(this)->getmenumode() == WM_TOP_LEVEL)))
        t_control_state |= kOXTPlatformControlStateLightAppearance;
#endif

    if (!OXTPlatformGetControlThemePropColor(t_control_type, t_control_part, t_control_state, t_theme_prop, r_color))
        return false;

    // OXT-Beyond: the words of an old stack's field or button, on a
    // light colour in the dark appearance (getlegacywords)
    if (p_which == P_FORE_COLOR && !p_selected && !p_reversed)
        getlegacywords(p_di, p_type, r_color);
    return true;
}

// The engine's own colour, for an object where the theme has none either. False if it is a
// pattern, which a Mac has for a window
Boolean OXTObject::getenginecolor(uint2 p_di, Boolean p_reversed, OXTContextType p_type, OXTColor &r_color, OXTPatternRef &r_pattern, int2 &x, int2 &y)
{
	switch (p_di)
	{
	case DI_TOP:
		p_reversed = !p_reversed;
		[[fallthrough]];
	case DI_BOTTOM:
	case DI_FORE:
		if (p_reversed || getforecolor_dark(p_type))
			r_color = OXTscreen->getwhite();
		else
			r_color = OXTscreen->getblack();
		break;
	case DI_BACK:
#if defined(_MACOSX) && !defined(_SERVER)
		if (getforecolor_dark(p_type))
		{
			// (a menu does not come here: it takes the theme's colours)
			if (gettype() == CT_BUTTON)
			{
				// Standard/rectangle/check/radio buttons use a dark gray background,
				// rgb(86, 84, 93)
				r_color.red = 0x5656;
				r_color.green = 0x5454;
				r_color.blue = 0x5D5D;
			}
			else
				getforecolor_darkfill(r_color);
			break;
		}

		// Light mode: buttons get white background, others use default
		if (gettype() == CT_BUTTON)
		{
			r_color = OXTscreen->getwhite();
			break;
		}

		if (IsMacLFAM() && p_type != CONTEXT_TYPE_PRINTER)
		{
			extern bool OXTMacThemeGetBackgroundPattern(Window_mode p_mode, bool p_active, OXTPatternRef &r_pattern);
			x = 0;
			y = 0;
			
			if (OXTMacThemeGetBackgroundPattern(getstack() -> getmode(), True, r_pattern))
				return False;
		}
#endif
		r_color = OXTscreen->getbg();
		break;
	case DI_HILITE:
		r_color = gettype() == CT_BUTTON ? OXTInterfaceSystemColorSettings() . accent_color : OXTInterfaceSystemColorSettings() . hilite_color;
		break;
	case DI_FOCUS:
		{
			OXTColor *syscolors = OXTscreen->getaccentcolors();
			if (syscolors != NULL)
				r_color = syscolors[3];
			else
				r_color = OXTInterfaceSystemColorSettings() . accent_color;
		}
		break;
	default:
		r_color = OXTscreen->getblack();
		break;
	}
	return True;
}

Boolean OXTObject::getforecolor(uint2 p_di, Boolean rev, Boolean hilite,
                               OXTColor &c, OXTPatternRef &r_pattern,
                               int2 &x, int2 &y, OXTContextType dc_type,
                               OXTObject *o, bool selected, bool past_patterns)
{
    // OXT-Beyond: an option menu's or a combo box's list whose words could
    // not be read on it (getmenulistcolors). The fill and the words only:
    // a selected line's colours are the theme's, as before
    if ((p_di == DI_BACK || p_di == DI_FORE || p_di == DI_PSEUDO_TEXT_COLOR) &&
        gettype() == CT_FIELD && getstate(CS_MENUFIELD))
    {
        OXTColor t_back, t_fore;
        if (getmenulistcolors(dc_type, t_back, t_fore))
        {
            c = p_di == DI_BACK ? t_back : t_fore;
            return True;
        }
    }

    uint2 di = getforecolor_kind(p_di);
    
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
            c = OXTscreen->getgray();
            // OXT-Beyond: or, on a Mac, one that can be told from a colour
            // which the window takes from the stack that owns its own
            OXTColor t_gray;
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
        if (OXTThemeGetLook() != LF_MOTIF && hilite && flags & F_OPAQUE
                && !(flags & F_DISABLED))
        {
            if (p_di == DI_BACK)
                o->getinsidecolor(dc_type, selected, c);
            else
            {
                // OXT-Beyond: a pattern of the stack, card or group is not
                // drawn here, and sets no colour (what was in c before was
                // taken): the colour is the one that there is without it
                parent->getforecolor(p_di, rev, hilite, c, r_pattern, x, y, dc_type, o, selected, true);
            }
            return True;
        }
#if defined(_MACOSX) /* OXT-TOM: macOS */
        //-- tperry 11th October 2025
        // Don't recurse to parent if parent is OXTdispatcher (stacks need to use default colors)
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
        // button, and still takes the appearance's (OXTStack::createmenu)
        if (parent && parent != OXTdispatcher && (gettype() != CT_STACK || parent -> gettype() == CT_STACK))
#else /* OXT-TOM: Windows */
        if (parent && parent != OXTdispatcher)
#endif /* OXT-TOM */
            return parent->getforecolor(p_di, rev, hilite, c, r_pattern, x, y, dc_type, o, selected, past_patterns);
    }

    Properties t_which = getforecolor_property(p_di, selected);
    if (o->getthemecolor(t_which, p_di, rev, dc_type, selected, c))
        return True;
    if (!o->getenginecolor(di, rev, dc_type, c, r_pattern, x, y))
        return False;

	// OXT-Beyond: as the theme's, where no theme gave the words their colour (the
	// Mac's dark appearance gives white here)
	if (di == DI_FORE && !rev && !selected)
		o -> getlegacywords(p_di, dc_type, c);
	return True;
}

void OXTObject::setforeground(OXTDC *dc, uint2 di, Boolean rev, Boolean hilite, bool selected)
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

	OXTColor color;
	OXTPatternRef t_pattern = nil;
	int2 x, y;
	if (getforecolor(idi, rev, hilite, color, t_pattern, x, y, dc -> gettype(), this, selected))
	{
		OXTColor fcolor;
		if (dc->getdepth() == 1 && di != DI_BACK
		        && getforecolor((state & CS_HILITED && flags & F_OPAQUE)
		                        ? DI_HILITE : DI_BACK, False, False, fcolor,
		                        t_pattern, x, y, dc -> gettype(), this)
		        && OXTColorGetPixel(color) == OXTColorGetPixel(fcolor))
			OXTColorSetPixel(color, ~OXTColorGetPixel(color));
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
		OXTObject *t_parent;
		t_parent = this;
		while(t_parent -> gettype() >= CT_GROUP)
		{
			// We use the layermode hint rather than the effective setting, as this
			// gives greater consistency of output.
			if (((OXTControl *)t_parent) -> layer_getmodehint() != kOXTLayerModeHintStatic)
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

uint2 OXTObject::createcindex(uint2 di)
{
	OXTColor *oldcolors = colors;
	OXTStringRef *oldnames = colornames;
	ncolors++;
	colors = new (nothrow) OXTColor[ncolors];
	colornames = new (nothrow) OXTStringRef[ncolors];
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

void OXTObject::destroycindex(uint2 di, uint2 i)
{
	if (colornames[i] != nil)
	{
		OXTValueRelease(colornames[i]);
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

Boolean OXTObject::getpindex(uint2 di, uint2 &i)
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

uint2 OXTObject::createpindex(uint2 di)
{
	OXTPatternInfo *oldpatterns = patterns;
	npatterns++;
	OXTMust(OXTMemoryNewArray(npatterns, patterns));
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
	OXTMemoryDeleteArray(oldpatterns);
	return ri;
}

void OXTObject::destroypindex(uint2 di, uint2 i)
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
uint32_t OXTObject::getcoloraspixel(uint2 di)
{
	uint2 t_index;
	if (!getcindex(di, t_index))
	{
		if (parent && parent != OXTdispatcher)
			return parent -> getcoloraspixel(di);
		switch(di)
		{
		case DI_BACK:
			return OXTColorGetPixel(OXTscreen -> background_pixel);
		case DI_HILITE:
			return OXTColorGetPixel(OXTInterfaceSystemColorSettings() . hilite_color);
		case DI_FOCUS:
			return OXTColorGetPixel(OXTInterfaceSystemColorSettings() . accent_color);
		case DI_TOP:
		case DI_BOTTOM:
		case DI_FORE:
		default:
			break;
		}
		return 0;
	}

	return OXTColorGetPixel(colors[t_index]);
}


void OXTObject::drawshadow(OXTDC *dc, const OXTRectangle &drect, int2 soffset)
{
	setforeground(dc, DI_SHADOW, False);
	OXTRectangle trect;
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
		trect.height = drect.height + soffset * 2;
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

// OXT-Beyond: a place that a point has no room for is outside of every window, and the
// point is as far out as one can be. Such a place came back in from the other side: a
// control that ends more than 32,767 pixels down had no edges at its left and its right.
static inline OXTPoint make_3d_point(int32_t x, int32_t y)
{
	return OXTPointMake(OXTClamp(x, INT16_MIN, INT16_MAX), OXTClamp(y, INT16_MIN, INT16_MAX));
}

static inline void gen_3d_top_points(OXTPoint p_points[6], int32_t p_left, int32_t p_top, int32_t p_right, int32_t p_bottom, int32_t p_width)
{
	p_points[0] = make_3d_point(p_left, p_top);
	p_points[1] = make_3d_point(p_right, p_top);
	p_points[2] = make_3d_point(p_right, p_top + p_width);
	p_points[3] = make_3d_point(p_left + p_width, p_top + p_width);
	p_points[4] = make_3d_point(p_left + p_width, p_bottom);
	p_points[5] = make_3d_point(p_left, p_bottom);
}

static inline void gen_3d_bottom_points(OXTPoint p_points[6], int32_t p_left, int32_t p_top, int32_t p_right, int32_t p_bottom, int32_t p_width)
{
	p_points[0] = make_3d_point(p_right, p_bottom);
	p_points[1] = make_3d_point(p_left, p_bottom);
	p_points[2] = make_3d_point(p_left + p_width, p_bottom - p_width);
	p_points[3] = make_3d_point(p_right - p_width, p_bottom - p_width);
	p_points[4] = make_3d_point(p_right - p_width, p_top + p_width);
	p_points[5] = make_3d_point(p_right, p_top);
}

// What is inside of the borders of a very small control, or beside a label or a scrollbar
// that is wider than its control, can be less than nothing. A rect has a size of up to 65,535
// for it, which no border has, and its edges are drawn to the left or up from it.
static inline int32_t get_3d_size(uint2 p_size)
{
	return p_size < 0xC000 ? p_size : int32_t(p_size) - 0x10000;
}

void OXTObject::draw3d(OXTDC *dc, const OXTRectangle &drect,
                      Etch style, uint2 bwidth)
{
	draw3d(dc, OXTRectangle32Make(drect.x, drect.y, get_3d_size(drect.width), get_3d_size(drect.height)), style, bwidth);
}

// IM-2013-09-06: [[ RefactorGraphics ]] Render all emulated theme 3D borders as polygons
// (The right edge can be to the left of the left one: see OXTField::draw3dhilite and get_3d_size)
void OXTObject::draw3d(OXTDC *dc, const OXTRectangle32 &drect,
                      Etch style, uint2 bwidth)
{
	// MW-2013-10-29: [[ Bug 11324 ]] If the border width is zero, then don't render.
	if (bwidth == 0 || drect.height == 0 || drect.height == 1)
		return;
	
	if (drect.height > 0)
		bwidth = OXTU_min(bwidth, drect.height >> 1);
	OXTLineSegment tb[DEFAULT_BORDER * 2];
	OXTLineSegment bb[DEFAULT_BORDER * 2];
	OXTLineSegment *t = tb;
	OXTLineSegment *b = bb;
	if (bwidth > DEFAULT_BORDER)
	{
		t = new (nothrow) OXTLineSegment[bwidth * 2];
		b = new (nothrow) OXTLineSegment[bwidth * 2];
	}
	int32_t lx = drect.x;
	int32_t rx = drect.x + drect.width;
	int32_t ty = drect.y;
	int32_t by = drect.y + drect.height;
	
	Boolean reversed = style == ETCH_SUNKEN || style == ETCH_SUNKEN_BUTTON;
	switch (OXTThemeGetLook())
	{
	case LF_AM:
	case LF_MAC:
	case LF_WIN95:
		if (bwidth == DEFAULT_BORDER)
		{
			OXTPoint t_points[6];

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
			if ((OXTThemeGetLook() != LF_MAC && OXTThemeGetLook() != LF_AM) || style != ETCH_SUNKEN)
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
		[[fallthrough]];
	case LF_MOTIF:
		// IM-2013-09-03: [[ RefactorGraphics ]] render Motif 3D border using polygons instead of line segments
		OXTPoint t_points[6];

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

void OXTObject::drawborder(OXTDC *dc, const OXTRectangle &drect, uint2 bwidth)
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

void OXTObject::positionrel(const OXTRectangle &drect,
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

void OXTObject::drawmarquee(OXTContext *p_context, const OXTRectangle& p_rect)
{
    p_context -> setforeground(OXTscreen -> getblack());
    p_context -> setlineatts(0, LineOnOffDash, CapButt, JoinRound);
    p_context -> setdashes(0, dashlist, 2);
    p_context -> drawrect(p_rect);
    
    p_context -> setforeground(OXTscreen -> getwhite());
    p_context -> setdashes(dashlist[0], dashlist, 2);
    p_context -> drawrect(p_rect);
    
    // Reset line atts
    p_context -> setlineatts(0, LineSolid, CapButt, JoinBevel);
}

// SN-2014-04-03 [[ Bug 12075 ]] Tooltips need to be able to resolve the text direction of their label
void OXTObject::drawdirectionaltext(OXTDC *dc, int2 sx, int2 sy, OXTStringRef p_string, OXTFontRef font)
{
    
#if defined(TARGET_SUBPLATFORM_ANDROID)
    // AL-2014-06-24: [[ Bug 12343 ]] Restore splitting of object text into differing directional sections
    //  when drawing on android; HarfBuzz needs all the directions resolved to display in the correct order.
    // OXT-Beyond: OXTFontDrawTextSubstring and OXTTextLayout do so for every text now. Here each section starts at
    //  a whole pixel, which is where the labels on Android have had them. The sections are in the order in which a
    //  field has them: a number that a Hebrew label starts with was at its left end, and in an English label the
    //  Hebrew words around a number had changed places.
    OXTAutoArray<OXTBidiRun> t_runs;
    OXTOrTellScript(OXTBidiGetVisualRuns(p_string, OXTBidiFirstStrongIsolate(p_string, 0), t_runs . PtrRef(), t_runs . SizeRef()));
    
    for (uindex_t i = 0; i < t_runs . Size(); i++)
    {
        // RTL when the level is odd
        dc -> drawtext_substring(sx, sy, p_string, t_runs[i] . range, font, false, kOXTDrawTextNoBreak, (t_runs[i] . level & 1) ? kOXTDrawTextDirectionRTL : kOXTDrawTextDirectionLTR);
        sx += OXTFontMeasureTextSubstring(font, p_string, t_runs[i] . range, getstack() -> getdevicetransform());
    }
#else
    bool t_is_rtl;
    t_is_rtl = !OXTStringResolvesLeftToRight(p_string);
    dc -> drawtext(sx, sy, p_string, font, false, kOXTDrawTextNoBreak, t_is_rtl ? kOXTDrawTextDirectionRTL : kOXTDrawTextDirectionLTR);
#endif
}

// MERG 2013-9-13: [[ EditScriptChunk ]] Added at expression that's passed through as a second parameter to editScript
void OXTObject::editscript(OXTStringRef p_at)
{
    OXTAutoValueRef t_name;
	names(P_LONG_ID, &t_name);
    if (p_at != nil)
        getcard()->message_with_valueref_args(OXTM_edit_script, *t_name, p_at);
    else
        getcard()->message_with_valueref_args(OXTM_edit_script, *t_name);
}

bool OXTObject::hasmenu(OXTStack *p_stack)
{
	return (state & CS_MENU_ATTACHED) != 0 && s_attached_menu -> IsStack(p_stack);
}

void OXTObject::alloccolors()
{
	OXTColor *syscolors = OXTscreen->getaccentcolors();
	if (syscolors != NULL)
	{
		maccolors[MAC_THUMB_TOP] = syscolors[1];
		maccolors[MAC_THUMB_BACK] = syscolors[2];
		maccolors[MAC_THUMB_BOTTOM] = syscolors[3];
		maccolors[MAC_THUMB_GRIP] = syscolors[4];
		maccolors[MAC_THUMB_HILITE] = syscolors[6];
	}
}

OXTImageBitmap *OXTObject::snapshot(const OXTRectangle *p_clip, const OXTPoint *p_size, OXTGFloat p_scale_factor, bool p_with_effects, bool *r_failed)
{
	if (r_failed != nullptr)
		*r_failed = false;

	Chunk_term t_type;
	t_type = gettype();

	if (t_type == CT_STACK)
		return NULL;

	OXTBitmapEffectsRef t_effects;
	t_effects = nil;
	if (t_type != CT_CARD && p_with_effects)
		t_effects = static_cast<OXTControl *>(this) -> getbitmapeffects();

	OXTRectangle t_effective_rect;
	if (t_type == CT_CARD)
		t_effective_rect = getrect();
	else
	{
		t_effective_rect = OXTU_reduce_rect(static_cast<OXTControl *>(this) -> getrect(), -static_cast<OXTControl *>(this) -> gettransient());
		if (t_effects != nil)
			OXTBitmapEffectsComputeBounds(t_effects, t_effective_rect, t_effective_rect);
	}
	
	OXTRectangle r;
	if (p_clip != nil)
		r = OXTU_intersect_rect(t_effective_rect, *p_clip);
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
	OXTImageBitmap *t_bitmap = nil;
	if (!OXTImageBitmapCreate(OXTRealToInteger<uindex_t>(ceil(t_context_width * p_scale_factor)), OXTRealToInteger<uindex_t>(ceil(t_context_height * p_scale_factor)), t_bitmap))
	{
		if (r_failed != nullptr)
			*r_failed = true;
		return NULL;
	}
	OXTImageBitmapClear(t_bitmap);

	OXTGContextRef t_gcontext = nil;
	if (!OXTGContextCreateWithPixels(t_bitmap->width, t_bitmap->height, t_bitmap->stride, t_bitmap->data, true, t_gcontext))
	{
		OXTImageFreeBitmap(t_bitmap);
		if (r_failed != nullptr)
			*r_failed = true;
		return NULL;
	}

	// IM-2013-07-24: [[ ResIndependence ]] take snapshot at specified scale, rather than device scale
	OXTGContextScaleCTM(t_gcontext, p_scale_factor, p_scale_factor);
	
	OXTGAffineTransform t_transform = OXTGAffineTransformMakeTranslation(-r.x, -r.y);
	if (p_size != nil)
		t_transform = OXTGAffineTransformPreScale(t_transform, p_size->x / (float)r.width, p_size->y / (float)r.height);

	OXTGContextConcatCTM(t_gcontext, t_transform);
	
	// MW-2014-01-07: [[ bug 11632 ]] Use the offscreen variant of the context so its
	//   type field is appropriate for use by the player.
	OXTContext *t_context = new (nothrow) OXTOffscreenGraphicsContext(t_gcontext);
	if (t_context == nil)
	{
		OXTGContextRelease(t_gcontext);
		OXTImageFreeBitmap(t_bitmap);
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
	OXTObject *t_opened_control = nil;
	if (opened == 0)
    {
        if (!parent)
        {
            setparent(OXTDefaultStackGet() -> getcard());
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
			t_opened_control -> OXTObject::open();
		}
	}

	if (t_type == CT_CARD)
		drawsnapshot(t_context, r);
	else
	{
		t_context -> setopacity(blendlevel * 255 / 100);
		t_context -> setfunction(GXblendSrcOver);

        // PM-2014-11-11: [[ Bug 13970 ]] Make sure each player is buffered correctly for export snapshot
        OXTPlayer::SyncPlayers(getstack(), t_context);
        OXTObjectGetHost() -> WaitForPlayers(0.0);
		if (t_effects != nil)
			t_context -> begin_with_effects(t_effects, static_cast<OXTControl *>(this) -> getrect());
		drawsnapshot(t_context, r);
		if (t_effects != nil)
			t_context -> end();
	}
	
	// MW-2013-03-25: [[ Bug ]] Make sure use appropriate methods to open/close the objects.
	if (t_opened_control != nil)
	{
        // (the owners opened above are closed below, a template's card among them)
		OXTObject *t_owner;
		t_owner = getparent();
        // SN-2014-01-30: [[ Bug 11721 ]] Remove the temporary added parent for the parentless object (template)
        if (t_parent_added)
            setparent(nil);
		OXTObject *t_closing_control;
		t_closing_control = this;
		t_closing_control -> close();
		while(t_closing_control != t_opened_control)
		{
			t_closing_control = t_owner;
			t_owner = t_closing_control -> getparent();
			t_closing_control -> OXTObject::close();
		}
	}
	delete t_context;
	OXTGContextRelease(t_gcontext);
	
	// (A picture that has less than there is to see is none)
	if (OXTNoMemoryIsWhy())
	{
		OXTImageFreeBitmap(t_bitmap);
		if (r_failed != nullptr)
			*r_failed = true;
		return NULL;
	}
	return t_bitmap;
}

// OXT-Beyond: An object's flags say which of the eight colors and the eight
// patterns it has, and its file how many of them follow. In a damaged file these
// can be fewer than the flags say, and one that was not there was then taken from
// past the end of the others, or from none (signal 11, getting the object's
// focusPattern). The object does not have it: its flag goes. P_FIRST is the flag
// of the first color or pattern.
static uint2 OXTObjectFlagsOfWhatIsThere(uint2 p_flags, uint2 p_first, uint2 p_count)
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

void OXTObject::dropmissingcolors(void)
{
	dflags = OXTObjectFlagsOfWhatIsThere(dflags, DF_FORE_COLOR, ncolors);
	dflags = OXTObjectFlagsOfWhatIsThere(dflags, DF_FORE_PATTERN, npatterns);
}

// MW-2009-02-02: [[ Improved image search ]]
// This method implements the new image search order for objects, taking into account
// the behavior hierarchy. We first search the behavior chain's for successive ancestors
// of the object, up to and including its stack. If this fails, fall back to the original
// search.
OXTImage *OXTObject::resolveimage(OXTStringRef p_name, uint4 p_image_id)
{
	// If the name string ptr is nil, then this is an id search.
	bool t_is_id;
	t_is_id = false;
	if (p_name == nil)
		t_is_id = true;

	OXTControl *t_control;
	t_control = NULL;
	
	// Start with the behavior chain of the object itself.
	OXTObject *t_target;
	t_target = this;

	// OK-2009-03-13: [[Bug 7742]] - Crash when copying text containing an imageSource character to another application
	while (t_target != NULL)
	{
		// Loop up the behavior chain of the current target.
		OXTParentScript *t_behavior;
		t_behavior = t_target -> getparentscript();
		while(t_behavior != NULL)
		{
			// Fetch the behavior's resolved object - if there is none then
			// we are done.
			OXTObject *t_behavior_object;
			t_behavior_object = t_behavior -> GetObject();
			if (t_behavior_object == NULL)
				break;
			
			// Fetch the behavior object's owning stack.
			OXTStack *t_behavior_stack;
			t_behavior_stack = t_behavior_object -> getstack();
			
			// Search for the image id on the behavior's stack, breaking if
			// we are successful.
			if (t_is_id)
				t_control = t_behavior_stack -> getcontrolid(CT_IMAGE, p_image_id, true);
			else
			{
				OXTNewAutoNameRef t_name;
				if (!OXTNameCreate(p_name, &t_name))
				{
					OXTNoMemoryTellScript();
					return nil;
				}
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
			t_control = static_cast<OXTControl *>(getstack() -> getobjid(CT_IMAGE, p_image_id));
		else
		{
			OXTNewAutoNameRef t_name;
			if (!OXTNameCreate(p_name, &t_name))
			{
				OXTNoMemoryTellScript();
				return nil;
			}
			t_control = static_cast<OXTControl *>(OXTObjectGetHost() -> FindImage(getstack(), *t_name));
		}
	}
	
	return static_cast<OXTImage *>(t_control);
}

OXTImage *OXTObject::resolveimageid(uint32_t p_id)
{
	return resolveimage(nil, p_id);
}

OXTImage *OXTObject::resolveimagename(OXTStringRef p_name)
{
	return resolveimage(p_name, 0);
}

///////////////////////////////////////////////////////////////////////////////

// IM-2013-10-17: [[ FullscreenMode ]] Removed struct fields not related to image masks
struct object_mask_info
{
	// IM-2013-10-17: [[ FullscreenMode ]] The mask image bitmap
	OXTImageBitmap *image;

	// MM-2012-10-03: [[ ResIndependence ]] The scale of the mask.
	OXTGFloat scale;

	// IM-2013-10-17: [[ FullscreenMode ]] top-left corner of the mask image in stack coords
	OXTPoint origin;
	
	// This is freed after processing.
	OXTImageBitmap *temp_bitmap;
};

// This method computes as small an non-transparent rect as it can for the
// given shape.
static OXTRectangle compute_objectshape_rect(OXTObjectShape& p_shape)
{
	if (p_shape . type == kOXTObjectShapeEmpty)
		return OXTU_make_rect(0, 0, 0, 0);
	
	if (p_shape . type == kOXTObjectShapeRectangle)
		return OXTU_intersect_rect(p_shape . bounds, p_shape . rectangle);
	
	if (p_shape . type == kOXTObjectShapeMask)
	{
		// IM-2013-10-17: [[ ResIndependence ]] Apply image scale factor when computing rect
		OXTGFloat t_scale;
		t_scale = p_shape . mask . scale == 0.0 ? 1.0 : p_shape . mask . scale;
		
		OXTRectangle t_mask_rect;
		t_mask_rect = OXTRectangleMake(p_shape . mask . origin . x, p_shape . mask . origin . y, OXTRealToInteger<uint16_t>(ceilf(p_shape . mask . bits -> width / t_scale)), OXTRealToInteger<uint16_t>(ceilf(p_shape . mask . bits -> height) / t_scale));
		
		return OXTU_intersect_rect(p_shape . bounds, t_mask_rect);
	}

	// Must be complex.
	return p_shape . bounds;
}

// This method computes the mask details for a given shape, rasterizing the object
// if necessary in the process. False if there is not enough memory for that.
static bool compute_objectshape_mask(OXTObject *p_object, const OXTObjectShape& p_shape, const OXTRectangle& p_rect, uint32_t p_threshold, object_mask_info& r_mask)
{
	// Make sure everything is 0.
	memset(&r_mask, 0, sizeof(r_mask));
	
	// IM-2013-10-17: [[ FullscreenMode ]] Only compute the mask for images & complex shapes
	OXTAssert(p_shape . type != kOXTObjectShapeRectangle);
	
	if (p_shape . type == kOXTObjectShapeMask)
	{
		// IM-2013-10-17: [[ FullscreenMode ]] Simplified mask info
		r_mask . scale = p_shape . mask . scale == 0.0 ? 1.0 : p_shape . mask . scale;
		r_mask . image = p_shape . mask . bits;
		r_mask . origin = p_shape . mask . origin;
		
		return true;
	}
	
	// We should only ever get here if the object is a control!
	assert(p_object -> gettype() >= CT_GROUP);
	
	// Otherwise we are in the complex case and must rasterize and extract a
	// temporary mask.
	
	// IM-2013-10-17: [[ FullscreenMode ]] Make sure our rect is clipped to the object rect
	// OXT-Beyond: but the mask has all of p_rect, which is what the caller goes
	// through. The object can be smaller now than when that was worked out: a group
	// that is not open finds out how big it is when it is opened, with all that is in
	// it, and that is done here to draw it. (What is behind the mask was read then.)
	OXTRectangle t_rect;
	t_rect = OXTU_intersect_rect(p_rect, p_object->getrect());
	
	OXTImageBitmap *t_snapshot = nil;
	if (!OXTImageBitmapCreate(p_rect.width, p_rect.height, t_snapshot))
	{
		OXTNoMemoryTellScript();
		return false;
	}
	OXTImageBitmapClear(t_snapshot);

	OXTGContextRef t_context = nil;
	if (!OXTGContextCreateWithPixels(t_snapshot->width, t_snapshot->height, t_snapshot->stride, t_snapshot->data, true, t_context))
	{
		OXTNoMemoryTellScript();
		OXTImageFreeBitmap(t_snapshot);
		return false;
	}
	OXTGContextTranslateCTM(t_context, -(OXTGFloat)p_rect.x, -(OXTGFloat)p_rect.y);
	OXTGContextClipToRect(t_context, OXTRectangleToOXTGRectangle(t_rect));

	OXTContext *t_gfxcontext = nil;
	t_gfxcontext = new (nothrow) OXTGraphicsContext(t_context);
	OXTMust(t_gfxcontext != nil);
	
	// OXT-Beyond: a template, such as the templateGroup, is on no card, and what is
	// drawn asks its owner for what it has not got itself. (The engine crashed.)
	// Until it is drawn it is on the card of the defaultStack, where one that is
	// made from it would be.
	bool t_needs_owner;
	t_needs_owner = p_object -> getparent() == nil;
	if (t_needs_owner)
		p_object -> setparent(OXTDefaultStackGet() -> getcurcard());

	// Make sure the object is opened.
	bool t_needs_open;
	t_needs_open = p_object -> getopened() == 0;
	if (t_needs_open)
		p_object -> open();
	
	// Render the object into the context (isolated).
	((OXTControl *)p_object) -> draw(t_gfxcontext, t_rect, true, false);
	
	// Close the object if we opened it.
	if (t_needs_open)
		p_object -> close();
	
	if (t_needs_owner)
		p_object -> setparent(nil);

	delete t_gfxcontext;
	OXTGContextRelease(t_context);

	// (Without all of what there is to see, this can be wrong about what touches what)
	OXTOrTellIfNoMemory(false);

	// IM-2013-08-15: [[ ResIndependence ]] Use bitmap as soft mask instead of extracting sharp mask
	r_mask . temp_bitmap = t_snapshot;
	
	// Now set up the mask structure.
	// IM-2013-10-17: [[ FullscreenMode ]] Simplified mask info
	/* OVERHAUL - REVISIT: we should render at the device scale */
	r_mask . scale = 1.0;
	// IM-2013-11-22: [[ Bug 11494 ]] Set the object mask to our new snapshot image
	r_mask . image = r_mask . temp_bitmap;
	r_mask . origin = OXTPointMake(p_rect.x, p_rect.y);

	return true;
}

// Returns true if any pixels within the given area have opacity at or above
// the threshold level, as the mask against mask test does.
static bool mask_intersects_with_rect(const OXTRectangle &p_rect, const object_mask_info &p_mask, uint8_t p_threshold)
{
	OXTRectangle t_scaled_rect;
	t_scaled_rect = OXTGRectangleGetIntegerBounds(OXTGRectangleScale(OXTRectangleToOXTGRectangle(p_rect), p_mask.scale));

	OXTRectangle t_scaled_mask_rect;
	t_scaled_mask_rect = OXTRectangleMake(OXTRealToInteger<int16_t>(floorf(p_mask.origin.x * p_mask.scale)), OXTRealToInteger<int16_t>(floorf(p_mask.origin.y * p_mask.scale)), p_mask.image->width, p_mask.image->height);
	
	OXTRectangle t_rect;
	t_rect = OXTU_intersect_rect(t_scaled_rect, t_scaled_mask_rect);
	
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
			if (OXTGPixelGetNativeAlpha(*t_src_row++) >= p_threshold)
				return true;
		
		t_src_ptr += p_mask.image->stride;
	}
	
	return false;
}

// Fill the 1bpp scanline buffer, using the nearest pixel to the scaled positions
static void mask_fill_scanline(const object_mask_info &p_mask, uint8_t p_threshold, uint32_t p_y, OXTGFloat p_start_x, OXTGFloat p_step, uint32_t p_width, uint8_t *p_scanline)
{
	const uint32_t *t_line;
	t_line = p_mask.image->data + OXTMin(p_y, p_mask.image->height - 1) * (p_mask.image->stride / sizeof(uint32_t));
	
	uint32_t t_first;
	t_first = OXTRealToInteger<uint32_t>(floorf(p_start_x));
	
	p_start_x -= t_first;
	
	memset(p_scanline, 0, (p_width + 7) / 8);
	for(uint32_t i = 0; i < p_width; i++)
	{
		// OXT-Beyond: (never one that the mask has not got: the positions are added
		// up, and so are the errors of rounding them)
		uint32_t t_x;
		t_x = OXTMin(t_first + OXTRealToInteger<uint32_t>(floorf(p_start_x)), p_mask.image->width - 1);
		
		if (OXTGPixelGetNativeAlpha(t_line[t_x]) >= p_threshold)
			p_scanline[i / 8] |= 0x80 >> (i % 8);
		
		p_start_x += p_step;
	}
}

// Returns true if there is a pixel in the given area (in root coords) in which the
// opacity of both masks is at or above the threshold level. The other two rects are
// what that area is in the coords of each mask.
static bool mask_intersects_with_mask(const OXTRectangle& p_rect, const object_mask_info& p_this_mask, const OXTRectangle& p_this_rect, const object_mask_info& p_other_mask, const OXTRectangle& p_other_rect, uint8_t p_threshold)
{
	// (Less than a pixel of a stack that is drawn larger)
	if (OXTU_empty_rect(p_rect) || OXTU_empty_rect(p_this_rect) || OXTU_empty_rect(p_other_rect))
		return false;
	
	// We check for intersection by processing a scanline at a time.
	uint32_t t_scanline_width;
	t_scanline_width = (p_rect . width + 7) / 8;
	
	// We accumulate the normalized mask a scanline at a time.
	OXTAutoArray<uint8_t> t_this_scanline, t_other_scanline;
	if (!t_this_scanline . New(t_scanline_width) || !t_other_scanline . New(t_scanline_width))
		return false;
	
	// IM-2013-10-17: [[ FullscreenMode ]] Precompute initial pixel coords & row/column increments
	OXTGFloat t_this_x, t_this_y, t_this_x_inc, t_this_y_inc;
	t_this_x = p_this_mask.scale * (p_this_rect.x - p_this_mask.origin.x);
	t_this_y = p_this_mask.scale * (p_this_rect.y - p_this_mask.origin.y);
	t_this_x_inc = p_this_mask.scale * ((OXTGFloat)p_this_rect.width / (OXTGFloat)p_rect.width);
	t_this_y_inc = p_this_mask.scale * ((OXTGFloat)p_this_rect.height / (OXTGFloat)p_rect.height);
	
	// IM-2013-10-17: [[ FullscreenMode ]] Precompute initial pixel coords & row/column increments
	OXTGFloat t_other_x, t_other_y, t_other_x_inc, t_other_y_inc;
	t_other_x = p_other_mask.scale * (p_other_rect.x - p_other_mask.origin.x);
	t_other_y = p_other_mask.scale * (p_other_rect.y - p_other_mask.origin.y);
	t_other_x_inc = p_other_mask.scale * ((OXTGFloat)p_other_rect.width / (OXTGFloat)p_rect.width);
	t_other_y_inc = p_other_mask.scale * ((OXTGFloat)p_other_rect.height / (OXTGFloat)p_rect.height);
	
	// Now check for overlap!
	for(uint32_t y = 0; y < p_rect . height; y++)
	{
		// Fill the scanline for this.
		mask_fill_scanline(p_this_mask, p_threshold, OXTRealToInteger<uint32_t>(floorf(t_this_y)), t_this_x, t_this_x_inc, p_rect.width, t_this_scanline . Ptr());
		t_this_y += t_this_y_inc;
		
		// Fill the scanline for other.
		mask_fill_scanline(p_other_mask, p_threshold, OXTRealToInteger<uint32_t>(floorf(t_other_y)), t_other_x, t_other_x_inc, p_rect.width, t_other_scanline . Ptr());
		t_other_y += t_other_y_inc;
		
		// Check to see if they intersect.
		for(uint32_t x = 0; x < t_scanline_width; x++)
			if ((t_this_scanline[x] & t_other_scanline[x]) != 0)
				return true;
	}
	
	return false;
}

bool OXTObject::intersects(OXTObject *p_other, uint32_t p_threshold)
{
	// If the threshold is > 255 then the masks are empty, so no intersection.
	if (p_threshold > 255)
		return false;

	// Fetch the stacks we need.
	OXTStack *t_this_stack, *t_other_stack;
	t_this_stack = getstack();
	t_other_stack = p_other -> getstack();

	// If the bounds of the object's don't intersect, then we are done.
	if (OXTU_empty_rect(OXTU_intersect_rect(t_this_stack -> recttoroot(getrect()), t_other_stack -> recttoroot(p_other -> getrect()))))
		return false;
	
	// If the threshold is 0 then we are doing bounds checking, in which
	// case we intersect, and so are done.
	if (p_threshold == 0)
		return true;
	
	// Next compute the shape of the object. This will give us a rect, mask or
	// complex shape.
	OXTObjectShape t_this_shape, t_other_shape;
	// (An image whose picture can't be had has no shape, and is nowhere.)
	if (!lockshape(t_this_shape))
	{
		OXTOrTellIfNoMemory(false);
		return false;
	}
	if (!p_other -> lockshape(t_other_shape))
	{
		OXTOrTellIfNoMemory(false);
		unlockshape(t_this_shape);
		return false;
	}
	
	// Compute the intersection in screen co-ords.
	// IM-2013-10-17: [[ FullscreenMode ]] Perform transformations & comparisons using OXTGRectangles
	OXTRectangle t_this_objectshape_rect;
	t_this_objectshape_rect = compute_objectshape_rect(t_this_shape);
	
	OXTRectangle t_other_objectshape_rect;
	t_other_objectshape_rect = compute_objectshape_rect(t_other_shape);
	
	OXTGRectangle t_this_root_rect;
	OXTGRectangle t_other_root_rect;
	
	t_this_root_rect = OXTGRectangleApplyAffineTransform(OXTRectangleToOXTGRectangle(t_this_objectshape_rect), t_this_stack->getroottransform());
	t_other_root_rect = OXTGRectangleApplyAffineTransform(OXTRectangleToOXTGRectangle(t_other_objectshape_rect), t_other_stack->getroottransform());

	OXTGRectangle t_root_rect;
	t_root_rect = OXTGRectangleIntersection(t_this_root_rect, t_other_root_rect);
	
	bool t_intersects;
	if (OXTGRectangleIsEmpty(t_root_rect))
	{
		// If the actual intersection is empty, we don't intersect.
		t_intersects = false;
	}
	else if (t_this_shape . type == kOXTObjectShapeRectangle && t_other_shape . type == kOXTObjectShapeRectangle)
	{
		// If both shapes are rects, then we are done (they must intersect).
		t_intersects = true;
	}
	else if (t_this_shape . type == kOXTObjectShapeRectangle && t_other_shape . type != kOXTObjectShapeRectangle)
	{
		// IM-2013-10-17: Add special case handling for image / rect intersection
		OXTGRectangle t_other_rect;
		t_other_rect = OXTGRectangleApplyAffineTransform(t_root_rect, OXTGAffineTransformInvert(t_other_stack->getroottransform()));
		
		OXTRectangle t_int_rect;
		t_int_rect = OXTGRectangleGetIntegerInterior(t_other_rect);
		
		object_mask_info t_other_mask;
		t_intersects = compute_objectshape_mask(p_other, t_other_shape, t_int_rect, p_threshold, t_other_mask) &&
				mask_intersects_with_rect(t_int_rect, t_other_mask, p_threshold);
		
		// Free the temporary masks that were generated (if any).
		OXTImageFreeBitmap(t_other_mask . temp_bitmap);
	}
	else if (t_this_shape . type != kOXTObjectShapeRectangle && t_other_shape . type == kOXTObjectShapeRectangle)
	{
		// IM-2013-10-17: Add special case handling for image / rect intersection
		OXTGRectangle t_this_rect;
		t_this_rect = OXTGRectangleApplyAffineTransform(t_root_rect, OXTGAffineTransformInvert(t_this_stack->getroottransform()));
		
		OXTRectangle t_int_rect;
		t_int_rect = OXTGRectangleGetIntegerInterior(t_this_rect);
		
		// The mask is this object's, so a complex shape (a graphic, say) is
		// drawn from this object, not from the rectangle it is tested against.
		object_mask_info t_this_mask;
		t_intersects = compute_objectshape_mask(this, t_this_shape, t_int_rect, p_threshold, t_this_mask) &&
				mask_intersects_with_rect(t_int_rect, t_this_mask, p_threshold);
		
		// Free the temporary masks that were generated (if any).
		OXTImageFreeBitmap(t_this_mask . temp_bitmap);
	}
	else
	{
		// IM-2013-10-17: [[ FullscreenMode ]] Perform transformations & comparisons using OXTGRectangles
		// Now compute the rects of interest in both the objects.
		
		// IM-2013-10-24: [[ FullscreenMode ]] Use integer rects to avoid mask buffer
		// underruns caused by floating-point rounding errors.
		OXTRectangle t_other_rect;
		t_other_rect = OXTGRectangleGetIntegerInterior(OXTGRectangleApplyAffineTransform(t_root_rect, OXTGAffineTransformInvert(t_other_stack->getroottransform())));
		
		OXTRectangle t_this_rect;
		t_this_rect = OXTGRectangleGetIntegerInterior(OXTGRectangleApplyAffineTransform(t_root_rect, OXTGAffineTransformInvert(t_this_stack->getroottransform())));
		
		// Now resolve the masks - this may result in a temporary image being
		// generated in <mask>.temp_bits - this is freed at the end.
		object_mask_info t_this_mask, t_other_mask;
		bool t_has_this, t_has_other;
		t_has_this = compute_objectshape_mask(this, t_this_shape, t_this_rect, p_threshold, t_this_mask);
		t_has_other = compute_objectshape_mask(p_other, t_other_shape, t_other_rect, p_threshold, t_other_mask);
		
		// IM-2013-10-17: [[ FullscreenMode ]] Use integer bounds when testing pixels
		t_intersects = t_has_this && t_has_other &&
				mask_intersects_with_mask(OXTGRectangleGetIntegerInterior(t_root_rect), t_this_mask, t_this_rect, t_other_mask, t_other_rect, p_threshold);
		
		// Free the temporary masks that were generated (if any).
		OXTImageFreeBitmap(t_this_mask . temp_bitmap);
		OXTImageFreeBitmap(t_other_mask . temp_bitmap);
	}
	
	p_other -> unlockshape(t_other_shape);
	unlockshape(t_this_shape);
	
	return t_intersects;
}

bool OXTObject::lockshape(OXTObjectShape& r_shape)
{
	// By default we assume an object is complex - requiring rendering to
	// determine its shape.
	r_shape . type = kOXTObjectShapeComplex;
	r_shape . bounds = getrect();
	return true;
}

void OXTObject::unlockshape(OXTObjectShape& p_shape)
{
}

///////////////////////////////////////////////////////////////////////////////

// MW-2012-06-08: [[ Relayer ]] No-op - only implemented for containers.
void OXTObject::relayercontrol(OXTControl *source, OXTControl *target)
{
}

void OXTObject::relayercontrol_remove(OXTControl *p_control)
{
}

void OXTObject::relayercontrol_insert(OXTControl *p_control, OXTControl *p_target)
{
}

bool OXTObject::setlayer(OXTCard *p_card, uint2 p_layer)
{
	return false;
}

void OXTObject::takecontrol(OXTControl *p_control)
{
	OXTUnreachable();
}

bool OXTObject::dropcontrol(OXTControl *p_control)
{
	OXTUnreachableReturn(false);
}

void OXTObject::idchanges(uint4 p_new_id)
{
}

void OXTObject::drawsnapshot(OXTDC *dc, const OXTRectangle& p_rect)
{
}

////////////////////////////////////////////////////////////////////////////////

// Gets the current native layer (if any) associated with this object
bool OXTObject::GetNativeView(void *&r_view)
{
	if (m_native_layer == nil)
		return false;
	
	return m_native_layer->GetNativeView(r_view);
}

bool OXTObject::SetNativeView(void *p_view)
{
	bool t_success;
	t_success = true;
	
	OXTNativeLayer *t_layer;
	t_layer = nil;
	
	if (t_success && p_view != nil)
	{
		t_layer = OXTObjectGetHost() -> CreateNativeLayer(this, p_view);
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
			
			OXTRectangle t_viewport;
			if (getparent() != nil && getparent()->gettype() == CT_GROUP)
				t_viewport = ((OXTGroup*)getparent())->getviewportgeometry();
			else
			{
				// IM-2016-02-17: [[ Bug 16944 ]] If layer is not in a group, then viewport
				//    should be unbounded.
				t_viewport = OXTRectangleMake(INT16_MIN, INT16_MIN, UINT16_MAX, UINT16_MAX);
			}
				
			m_native_layer->OnGeometryChanged(GetNativeViewRect(getrect()));
			m_native_layer->OnViewportGeometryChanged(t_viewport);
			m_native_layer->OnToolChanged(getstack()->gettool(this));
			m_native_layer->OnVisibilityChanged(isvisible());
		}
	}
	
	return t_success;
}

OXTRectangle OXTObject::GetNativeViewRect(const OXTRectangle &p_object_rect)
{
	return p_object_rect;
}

////////////////////////////////////////////////////////////////////////////////

void OXTObject::scheduledelete(bool p_is_child)
{
    if (!p_is_child)
        OXTDeletedObjectsOnObjectDeleted(this);
}

// AL-2015-06-30: [[ Bug 15556 ]] Refactored function to sync mouse focus
void OXTObject::sync_mfocus(bool p_visiblility_changed, bool p_resize_parent)
{
    bool needmfocus;
    needmfocus = false;
    
    if (opened && getstack() == OXTInputGetMouseStack())
    {
        if (!(flags & F_VISIBLE))
        {
            OXTObject *mfocused = OXTInputGetMouseStack()->getcard()->getmfocused();
            // MW-2012-02-22: [[ Bug 10018 ]] If the target is a group then check
            //   to see if it is the ancestor of the mfocused control; otherwise
            //   just compare directly.
            if (isancestorof(mfocused))
                needmfocus = true;
        }
        else if (OXTU_point_in_rect(rect, OXTInputGetMouseX(), OXTInputGetMouseY()))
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
        OXTInputGetMouseStack()->getcard()->mfocus(OXTInputGetMouseX(), OXTInputGetMouseY());
}

bool OXTObject::isancestorof(OXTObject *p_object)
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

void OXTObject::signallisteners(Properties which)
{
    if (m_listening && which != P_CUSTOM_PROPERTY_SET)
    {
        m_properties_changed |= kOXTPropertyChangedMessageTypePropertyChanged;
        s_any_properties_changed = true;
    }
}

void OXTObject::signallistenerswithmessage(uint8_t p_message)
{
    if (m_listening)
    {
        m_properties_changed |= p_message;
        s_any_properties_changed = true;
    }
}

bool OXTObject::takeanypropertieschanged(void)
{
    bool t_changed = s_any_properties_changed;
    s_any_properties_changed = false;
    return t_changed;
}

///////////////////////////////////////////////////////////////////////////////

bool OXTObject::visit_self(OXTObjectVisitor *p_visitor)
{
	return p_visitor -> OnObject(this);
}

bool OXTObject::visit(OXTObjectVisitorOptions p_options, uint32_t p_part, OXTObjectVisitor *p_visitor)
{
	bool t_continue;
	t_continue = true;
	
	if (OXTObjectVisitorIsDepthLast(p_options))
		t_continue = visit_self(p_visitor);
	
	if (t_continue && OXTObjectVisitorIsRecursive(p_options))
		t_continue = visit_children(p_options, p_part, p_visitor);
	
	if (t_continue && OXTObjectVisitorIsDepthFirst(p_options))
		t_continue = visit_self(p_visitor);
	
	return t_continue;
}

bool OXTObject::visit_children(OXTObjectVisitorOptions p_options, uint32_t p_part, OXTObjectVisitor *p_visitor)
{
	return true;
}

///////////////////////////////////////////////////////////////////////////////

