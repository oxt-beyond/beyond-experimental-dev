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

#include "platform.h"

#include "globdefs.h"
#include "filedefs.h"
#include "osspec.h"
#include "typedefs.h"
#include "parsedef.h"
#include "objdefs.h"


#include "exec.h"
#include "scriptpt.h"
#include "oxterror.h"
#include "globals.h"
#include "currentstacks.h"
#include "inputstate.h"
#include "menukeys.h"
#include "menustate.h"
#include "util.h"
#include "button.h"
#include "menuparse.h"
#include "group.h"
#include "stack.h"
#include "card.h"
#include "graphics_util.h"
#include "redraw.h"
#include "nomemory.h"

#include "platform.h"

#include "desktop-dc.h"

////////////////////////////////////////////////////////////////////////////////

static struct { const char *tag; OXTPlatformMenuItemAction action; } s_known_menu_item_tags[] =
{
	{ "About", kOXTPlatformMenuItemActionAbout },
	{ "Preferences", kOXTPlatformMenuItemActionPreferences },
	{ "Quit", kOXTPlatformMenuItemActionQuit },
    
	{ "Undo", kOXTPlatformMenuItemActionUndo },
	{ "Redo", kOXTPlatformMenuItemActionRedo },
	{ "Cut", kOXTPlatformMenuItemActionCut },
	{ "Copy", kOXTPlatformMenuItemActionCopy },
	{ "Paste", kOXTPlatformMenuItemActionPaste },
	{ "Select All", kOXTPlatformMenuItemActionSelectAll },
	{ "Clear", kOXTPlatformMenuItemActionClear },
};

static struct { KeySym keysym; OXTPlatformAccelerator accelerator; } s_known_accelerators[] =
{
	{ XK_Tab, kOXTPlatformAcceleratorTabKey },
	{ XK_BackSpace, kOXTPlatformAcceleratorBackspaceKey },
	{ XK_Return, kOXTPlatformAcceleratorReturnKey },
	{ XK_KP_Enter, kOXTPlatformAcceleratorEnterKey },
	{ XK_Up, kOXTPlatformAcceleratorUpArrowKey },
	{ XK_Down, kOXTPlatformAcceleratorDownArrowKey },
	{ XK_Left, kOXTPlatformAcceleratorLeftArrowKey },
	{ XK_Right, kOXTPlatformAcceleratorRightArrowKey },
	{ XK_F1, kOXTPlatformAcceleratorF1Key },
	{ XK_F2, kOXTPlatformAcceleratorF2Key },
	{ XK_F3, kOXTPlatformAcceleratorF3Key },
	{ XK_F4, kOXTPlatformAcceleratorF4Key },
	{ XK_F5, kOXTPlatformAcceleratorF5Key },
	{ XK_F6, kOXTPlatformAcceleratorF6Key },
	{ XK_F7, kOXTPlatformAcceleratorF7Key },
	{ XK_F8, kOXTPlatformAcceleratorF8Key },
	{ XK_F9, kOXTPlatformAcceleratorF9Key },
	{ XK_F10, kOXTPlatformAcceleratorF10Key },
	{ XK_F11, kOXTPlatformAcceleratorF11Key },
	{ XK_F12, kOXTPlatformAcceleratorF12Key },
	{ XK_F13, kOXTPlatformAcceleratorF13Key },
	{ XK_F14, kOXTPlatformAcceleratorF14Key },
	{ XK_F15, kOXTPlatformAcceleratorF15Key },
	{ XK_F16, kOXTPlatformAcceleratorF16Key },
	{ XK_F17, kOXTPlatformAcceleratorF17Key },
	{ XK_F18, kOXTPlatformAcceleratorF18Key },
	{ XK_F19, kOXTPlatformAcceleratorF19Key },
	{ XK_F20, kOXTPlatformAcceleratorF20Key },
	{ XK_F21, kOXTPlatformAcceleratorF21Key },
	{ XK_F22, kOXTPlatformAcceleratorF22Key },
	{ XK_F23, kOXTPlatformAcceleratorF23Key },
	{ XK_F24, kOXTPlatformAcceleratorF24Key },
	{ XK_F25, kOXTPlatformAcceleratorF25Key },
	{ XK_F26, kOXTPlatformAcceleratorF26Key },
	{ XK_F27, kOXTPlatformAcceleratorF27Key },
	{ XK_F28, kOXTPlatformAcceleratorF28Key },
	{ XK_F29, kOXTPlatformAcceleratorF29Key },
	{ XK_F30, kOXTPlatformAcceleratorF30Key },
	{ XK_F31, kOXTPlatformAcceleratorF31Key },
	{ XK_F32, kOXTPlatformAcceleratorF32Key },
	{ XK_F33, kOXTPlatformAcceleratorF33Key },
	{ XK_F34, kOXTPlatformAcceleratorF34Key },
	{ XK_F35, kOXTPlatformAcceleratorF35Key },
	{ XK_Insert, kOXTPlatformAcceleratorInsertKey },
	{ XK_Home, kOXTPlatformAcceleratorHomeKey },
	{ XK_Begin, kOXTPlatformAcceleratorBeginKey },
	{ XK_End, kOXTPlatformAcceleratorEndKey },
	{ XK_Prior, kOXTPlatformAcceleratorPageUpKey },
	{ XK_Next, kOXTPlatformAcceleratorPageDownKey },
	{ XK_Scroll_Lock, kOXTPlatformAcceleratorScrollLockKey },
	{ XK_Pause, kOXTPlatformAcceleratorPauseKey },
	{ XK_Sys_Req, kOXTPlatformAcceleratorSysReqKey },
	{ XK_Break, kOXTPlatformAcceleratorBreakKey },
};

static bool map_keysym_to_accelerator(KeySym p_keysym, OXTPlatformAccelerator& r_accelerator)
{
	for(uindex_t i = 0; i < sizeof(s_known_accelerators) / sizeof(s_known_accelerators[0]); i++)
		if (s_known_accelerators[i] . keysym == p_keysym)
		{
			r_accelerator = s_known_accelerators[i] . accelerator;
			return true;
		}
	
	// COCOA-TODO: Will require some restructuring in the engine menu code to support unicode
	//   chars. For now, just map ASCII appropriately. Note that we lowercase the ascii char
	//   this is because if you want a shift modifier you must specify explicitly.
	if (p_keysym >= 32 && p_keysym < 127)
	{
		r_accelerator = OXTS_tolower(p_keysym);
		return true;
	}
	
	return false;
}

class OXTMenuBuilderCallback: public IParseMenuCallback
{
	OXTPlatformMenuRef m_root_menu;
	OXTStringRef m_menu_title;
	
	OXTPlatformMenuRef *m_menus;
	uindex_t m_menu_depth;

	OXTButton *m_button;
	
public:
	OXTMenuBuilderCallback(OXTButton *p_button, OXTStringRef p_menu_title, OXTPlatformMenuRef p_root_menu)
	{
		m_menu_title = OXTValueRetain(p_menu_title);
		m_root_menu = p_root_menu;
		m_menus = nil;
		m_menu_depth = 0;
		m_button = p_button;
	}
	
	~OXTMenuBuilderCallback(void)
	{
		assert(m_menu_depth == 0);
		OXTMemoryDeleteArray(m_menus);
        OXTValueRelease(m_menu_title);
	}
	
	OXTPlatformMenuRef TopMenu(void)
	{
		return m_menus[m_menu_depth - 1];
	}
	
	// This method takes ownership of the menu. False if there is no memory for one more.
	bool PushMenu(OXTPlatformMenuRef p_menu)
	{
		if (!OXTMemoryResizeArray(m_menu_depth + 1, m_menus, m_menu_depth))
		{
			OXTPlatformReleaseMenu(p_menu);
			return false;
		}
		m_menus[m_menu_depth - 1] = p_menu;
		return true;
	}
	
	bool PushNewMenu(void)
	{
		OXTPlatformMenuRef t_menu;
		OXTPlatformCreateMenu(t_menu);
		
		// If we have a menu already, then we have some work to do.
		if (m_menu_depth > 0)
		{
			OXTPlatformMenuRef t_top_menu;
			t_top_menu = TopMenu();
			
			// Fetch the number of items.
			uindex_t t_item_count;
			OXTPlatformCountMenuItems(t_top_menu, t_item_count);
			
			// If the top-most menu has no items, add an empty one.
			if (t_item_count == 0)
			{
				OXTPlatformAddMenuItem(t_top_menu, UINDEX_MAX);
				t_item_count += 1;
			}
			
			// Set the last item's submenu.
			OXTPlatformSetMenuItemProperty(t_top_menu, t_item_count - 1, kOXTPlatformMenuItemPropertySubmenu, kOXTPlatformPropertyTypeMenuRef, &t_menu);
		}
		
		// Push the menu on the stack.
		return PushMenu(t_menu);
	}
	
	void PopMenu(void)
	{
		OXTPlatformReleaseMenu(m_menus[m_menu_depth - 1]);
		m_menu_depth -= 1;
	}
	
	virtual bool Start(void)
	{
		OXTPlatformRetainMenu(m_root_menu);
		return OXTOrTellScript(PushMenu(m_root_menu));
	}
	
	OXTPlatformMenuItemAction ComputeAction(OXTStringRef p_item_title, OXTStringRef p_item_tag)
	{
		// First check to see if the item tag is known.
		for(uindex_t i = 0; i < sizeof(s_known_menu_item_tags) / sizeof(s_known_menu_item_tags[0]); i++)
			if (OXTStringIsEqualToCString(p_item_tag, s_known_menu_item_tags[i] . tag, kOXTStringOptionCompareCaseless))
				return s_known_menu_item_tags[i] . action;
		
		if (m_menu_title != nil)
		{
			// If the menu title is "Edit" and the item title begins with "Preferences"
			// then tag with the preferences action.
			if (OXTStringIsEqualTo(m_menu_title, OXTSTR("Edit"), kOXTStringOptionCompareCaseless) &&
				OXTStringBeginsWith(p_item_title, OXTSTR("Preferences"), kOXTStringOptionCompareCaseless))
				return kOXTPlatformMenuItemActionPreferences;
	
			// If the menu title is "Help" and the item title begins with "About"
			// then tag with the about action.
			if (OXTStringIsEqualTo(m_menu_title, OXTSTR("Help"), kOXTStringOptionCompareCaseless) &&
				OXTStringBeginsWith(p_item_title, OXTSTR("About"), kOXTStringOptionCompareCaseless))
				return kOXTPlatformMenuItemActionAbout;
            
            // MW-2014-04-22: [[ Bug 12252 ]] Special-case 'File > Exit' item - mark it as a quit.
            // If the menu title is "File" and the item title is "Exit"
            // then tag with the quit action.
            if (OXTStringIsEqualTo(m_menu_title, OXTSTR("File"), kOXTStringOptionCompareCaseless) &&
                OXTStringIsEqualTo(p_item_title, OXTSTR("Exit"), kOXTStringOptionCompareCaseless))
                return kOXTPlatformMenuItemActionQuit;
		}
		
		// There is no known action tied to the given tag.
		return kOXTPlatformMenuItemActionNone;
	}
	
	virtual bool ProcessItem(OXTMenuItem *p_menuitem)
	{
		// (Start could not begin the menu)
		if (m_menu_depth == 0)
			return false;
		
		// Make sure the depth of menus we are at is the same as the menuitem.
		while((uindex_t)p_menuitem -> depth > m_menu_depth - 1)
			if (!OXTOrTellScript(PushNewMenu()))
				return false;
		while((uindex_t)p_menuitem -> depth < m_menu_depth - 1)
			PopMenu();
		
        // SN-2014-08-05: [[ Bug 13103 ]] The item label must be "-" to be a menu separator,
        //  not only start with '-'
		if (OXTStringIsEqualToCString(p_menuitem -> label, "-", kOXTStringOptionCompareExact))
			OXTPlatformAddMenuSeparatorItem(TopMenu(), UINDEX_MAX);
		else
		{
			uindex_t t_item_index;
			OXTPlatformCountMenuItems(TopMenu(), t_item_index);
			OXTPlatformAddMenuItem(TopMenu(), UINDEX_MAX);
			
			OXTPlatformAccelerator t_item_accelerator;
			if (p_menuitem -> accelerator &&
				map_keysym_to_accelerator(p_menuitem -> accelerator, t_item_accelerator))
			{
				if ((p_menuitem -> modifiers & MS_SHIFT) != 0)
					t_item_accelerator |= kOXTPlatformAcceleratorWithShift;
				if ((p_menuitem -> modifiers & MS_CONTROL) != 0)
					t_item_accelerator |= kOXTPlatformAcceleratorWithControl;
				if ((p_menuitem -> modifiers & MS_ALT) != 0)
					t_item_accelerator |= kOXTPlatformAcceleratorWithAlt;
				if ((p_menuitem -> modifiers & MS_MOD2) != 0)
					t_item_accelerator |= kOXTPlatformAcceleratorWithMeta;
				
				uint2 t_key;
				if (isascii(p_menuitem -> accelerator))
					t_key = OXTS_tolower(p_menuitem -> accelerator);
				else
					t_key = p_menuitem -> accelerator;
				OXTMenuKeysAdd(m_button, m_button -> getstack(), t_key, p_menuitem -> modifiers);
			}
			else
				t_item_accelerator = kOXTPlatformAcceleratorNone;
			
			bool t_item_enabled;
			t_item_enabled = !p_menuitem -> is_disabled;
			
			OXTPlatformMenuItemHighlight t_item_highlight;
			if (p_menuitem -> is_hilited)
			{
				if (p_menuitem -> is_radio)
					t_item_highlight = kOXTPlatformMenuItemHighlightDiamond;
				else
					t_item_highlight = kOXTPlatformMenuItemHighlightTick;
			}
			else
			{
				t_item_highlight = kOXTPlatformMenuItemHighlightNone;
			}
			
			OXTPlatformMenuItemAction t_action;
			t_action = ComputeAction(p_menuitem -> label, p_menuitem -> tag);
            
            // MW-2014-04-22: [[ Bug 12252 ]] If the menuitem didn't have a direct tag, map
            //   special-cased actions to appropriate tag.
            OXTStringRef t_tag;
            // SN-2014-07-29: [[ Bug 12998 ]] We want to check if the has_tag member, not if the menu item
            //  contains a tag (which is always true)
            t_tag = p_menuitem -> tag;
            if (!p_menuitem -> has_tag)
            {
                if (t_action == kOXTPlatformMenuItemActionAbout)
                    t_tag = OXTSTR("About");
                else if (t_action == kOXTPlatformMenuItemActionQuit)
                    t_tag = OXTSTR("Quit");
                else if (t_action == kOXTPlatformMenuItemActionPreferences)
                    t_tag = OXTSTR("Preferences");
            }
			
			OXTPlatformSetMenuItemProperty(TopMenu(), t_item_index, kOXTPlatformMenuItemPropertyTitle, kOXTPlatformPropertyTypeOXTString, &(p_menuitem -> label));
			OXTPlatformSetMenuItemProperty(TopMenu(), t_item_index, kOXTPlatformMenuItemPropertyTag, kOXTPlatformPropertyTypeOXTString, &t_tag);
			OXTPlatformSetMenuItemProperty(TopMenu(), t_item_index, kOXTPlatformMenuItemPropertyAction, kOXTPlatformPropertyTypeMenuItemAction, &t_action);
			OXTPlatformSetMenuItemProperty(TopMenu(), t_item_index, kOXTPlatformMenuItemPropertyAccelerator, kOXTPlatformPropertyTypeAccelerator, &t_item_accelerator);
			OXTPlatformSetMenuItemProperty(TopMenu(), t_item_index, kOXTPlatformMenuItemPropertyEnabled, kOXTPlatformPropertyTypeBool, &t_item_enabled);
			OXTPlatformSetMenuItemProperty(TopMenu(), t_item_index, kOXTPlatformMenuItemPropertyHighlight, kOXTPlatformPropertyTypeMenuItemHighlight, &t_item_highlight);
		}
		
		return true;
	}
	
	virtual bool End(bool p_has_tags)
	{
		while(m_menu_depth > 0)
			PopMenu();
		
		return true;
	}
};

////////////////////////////////////////////////////////////////////////////////

static OXTStringRef s_popup_menupick = nil;
static int2 s_popup_menuitem = 0;

void OXTButton::macopenmenu(void)
{
	if (m_system_menu == nil)
		return;
	
	OXTRectangle trect;
	
	int4 tmenux,tmenuy;
	tmenux = tmenuy = 0;
	switch (menumode)
	{
		case WM_COMBO:
		case WM_OPTION:
			trect = OXTU_recttoroot(getstack(), rect);
			tmenux = trect.x;
			tmenuy = trect.y;
			break;
		case WM_PULLDOWN:
			trect = OXTU_recttoroot(getstack(), rect);
			tmenux = trect.x;
			tmenuy = trect.y+trect.height + 1;
			break;
		case WM_CASCADE:
			trect = OXTU_recttoroot(getstack(), rect);
			tmenux = trect.x + trect.width + 1;
			tmenuy = trect.y;
			break;
		case WM_POPUP:
		default:
			trect.x = OXTInputGetMouseX() + 1;
			trect.y = OXTInputGetMouseY() + 1;
			trect = OXTU_recttoroot(OXTInputGetMouseStack(), trect);
			tmenux = trect.x;
			tmenuy = trect.y;
			break;
	}

	switch (menumode)
	{
		case WM_COMBO:
		case WM_OPTION:
            // MW-2014-07-29: [[ Bug 12990 ]] If menuhistory is not set, then make sure we don't highlight
            //   an item (Platform layer indices start at 0, so map no item to UINDEX_MAX).
			// (A key opens it as well, with the mouse in none of the windows)
			if (OXTPlatformPopUpMenu(m_system_menu, getstack() -> getwindow(), OXTPointMake(tmenux, tmenuy), menuhistory == 0 ? UINDEX_MAX : menuhistory - 1))
			{
				setmenuhistoryprop(s_popup_menuitem + 1);
				
				OXTAutoStringRef t_label;
				OXTPlatformGetMenuItemProperty(m_system_menu, s_popup_menuitem, kOXTPlatformMenuItemPropertyTitle, kOXTPlatformPropertyTypeOXTString, &(&t_label));
                
                label . Reset(*t_label);
				flags |= F_LABEL;
				
                // SN-2014-08-25: [[ Bug 13240 ]] We need to keep the actual popup_menustring,
                //  in case some menus are nested
                OXTStringRef t_menupick;
                if (s_popup_menupick != NULL)
                {
                    t_menupick = s_popup_menupick;
                    s_popup_menupick = nil;
                }
                else
                {
                    // SN-2015-10-05: [[ Bug 16069 ]] s_popup_menupick remains
                    //  NULL if a menu is closed by clicking outside of it
                    t_menupick = OXTValueRetain(kOXTEmptyString);
                }
                
				Exec_stat es = handlemenupick(t_menupick, nil);
                
				OXTValueRelease(t_menupick);
				
				if (es == ES_NOT_HANDLED || es == ES_PASS)
					message_with_args(OXTM_mouse_up, menubutton);
			}
			else
				message_with_args(OXTM_mouse_release, menubutton);
			state &= ~(CS_MFOCUSED | CS_ARMED | CS_HILITED);
			layer_redrawall();
			break;
		case WM_PULLDOWN:
		case WM_CASCADE:
		case WM_POPUP:
            // MW-2014-07-29: [[ Bug 12990 ]] Popups always popup without an item selected.
			if (OXTPlatformPopUpMenu(m_system_menu, (menumode == WM_POPUP ? OXTInputGetMouseStack() : getstack()) -> getwindow(), OXTPointMake(tmenux, tmenuy), UINDEX_MAX))
			{
				setmenuhistoryprop(s_popup_menuitem + 1);

                // SN-2014-08-25: [[ Bug 13240 ]] We need to keep the actual popup_menustring,
                //  in case some menus are nested
                OXTStringRef t_menupick;
                if (s_popup_menupick != NULL)
                {
                    t_menupick = s_popup_menupick;
                    s_popup_menupick = nil;
                }
                else
                {
                    // SN-2015-10-05: [[ Bug 16069 ]] s_popup_menupick remains
                    //  NULL if a menu is closed by clicking outside of it
                    t_menupick = OXTValueRetain(kOXTEmptyString);
                }
                
				Exec_stat es = handlemenupick(t_menupick, nil);
                
				OXTValueRelease(t_menupick);
				
				if (es == ES_NOT_HANDLED || es == ES_PASS)
					message_with_args(OXTM_mouse_up, menubutton);
			}
			state &= ~(CS_MFOCUSED | CS_ARMED | CS_HILITED);
			break;
		default:
			break;
	}
	
	if (m_system_menu != nil)
	{
		OXTPlatformReleaseMenu(m_system_menu);
		m_system_menu = nil;
	}
}

void OXTButton::macfreemenu(void)
{
	if (m_system_menu != nil)
	{
		OXTPlatformReleaseMenu(m_system_menu);
		m_system_menu = nil;
	}
}

Bool OXTButton::macfindmenu(bool p_just_for_accel)
{
	if (m_system_menu != nil || p_just_for_accel)
		return True;
	
	OXTStringRef t_menu_title;
	t_menu_title = getlabeltext();
	
	// Get the menu string.
	OXTStringRef t_menu_string;
	t_menu_string = getmenustring();
	
	OXTPlatformCreateMenu(m_system_menu);
	OXTPlatformSetMenuTitle(m_system_menu, t_menu_title);
	
	// Now build the menu from the spec string.
	OXTMenuBuilderCallback t_callback(this, t_menu_title, m_system_menu);
	OXTParseMenuString(t_menu_string, &t_callback, menumode);
	
	return True;
}

////////////////////////////////////////////////////////////////////////////////

// This structure holds info about each currently set main menu.
struct OXTMainMenuInfo
{
	OXTPlatformMenuRef menu;
	OXTObjectHandle target;
};

static OXTPlatformMenuRef s_menubar = nil;
static OXTButtonHandle *s_menubar_targets = nil;
static uindex_t s_menubar_target_count = 0;
static uindex_t s_menubar_lock_count = 0;

static void populate_menubar_menu_from_button(OXTPlatformMenuRef p_menubar, uindex_t p_menubar_index, OXTPlatformMenuRef p_menu, OXTButton *p_menu_button)
{
	OXTStringRef t_menu_title;
	t_menu_title = p_menu_button -> getlabeltext();
	
	// Get the menu string.
	OXTStringRef t_menu_string;
	t_menu_string = p_menu_button -> getmenustring();
	
	// Get the enabled state.
	bool t_menu_enabled;
	t_menu_enabled = !p_menu_button -> isdisabled();
	
	// Create the menu.
	OXTPlatformSetMenuTitle(p_menu, t_menu_title);
	
	OXTPlatformSetMenuItemProperty(p_menubar, p_menubar_index, kOXTPlatformMenuItemPropertyTitle, kOXTPlatformPropertyTypeOXTString, &t_menu_title);
	OXTPlatformSetMenuItemProperty(p_menubar, p_menubar_index, kOXTPlatformMenuItemPropertyEnabled, kOXTPlatformPropertyTypeBool, &t_menu_enabled);
	
	// Now build the menu from the spec string.
	OXTMenuBuilderCallback t_callback(p_menu_button, t_menu_title, p_menu);
	OXTParseMenuString(t_menu_string, &t_callback, WM_PULLDOWN);
}

void OXTScreenDC::updatemenubar(Boolean force)
{
	// Original logic taken from previous port - only update the menubar if
	// appropriate.
	
	// If we are inside menuUpdate, we take a different approach.
	if (s_menubar_lock_count > 0)
		return;
	
	OXTGroup *newMenuGroup; //pointer to the menu group
	static OXTGroup *curMenuGroup = NULL; //current menu bar handle
	//get current menu group
	newMenuGroup = OXTMenusTakeMenubarToShow();
	
	//if doesn't need update and not force update then exit
	if (newMenuGroup == NULL || (newMenuGroup == curMenuGroup && !force && !curMenuGroup->getstate(CS_NEED_UPDATE)))
		return;

	// Count the number of menus.
	uint2 t_menu_count;
	t_menu_count = 0;
	newMenuGroup -> count(CT_MENU, NULL, t_menu_count);
	
	// The index of the menu in the menubar.
	uindex_t t_menu_index;
	t_menu_index = 0;
	
	// We construct the new menubar as we go along.
	OXTButtonHandle *t_new_menubar_targets;
	uindex_t t_new_menubar_target_count;
	t_new_menubar_targets = nil;
	t_new_menubar_target_count = 0;
	
	// (There are as many targets as menus, or fewer. Without memory for them the menubar
	// stays as it is.)
	if (t_menu_count != 0 &&
		!OXTOrTellScript(OXTMemoryResizeArrayInit(t_menu_count, t_new_menubar_targets, t_new_menubar_target_count)))
		return;
	
	// The new menubar menu.
	OXTPlatformMenuRef t_new_menubar;
	OXTPlatformCreateMenu(t_new_menubar);
	
	// Loop through and create the menuitems for the main menu. We defer creation
	// of the menu itself until it's actually needed.
	for(uindex_t t_menu_button_index = 0; t_menu_button_index < t_menu_count; t_menu_button_index++)
	{
		// Fetch the button representing the menu.
		OXTButton *t_menu_button;
		uint2 t_menu_button_index_i;
		t_menu_button_index_i = (uint2)t_menu_button_index;
		t_menu_button = (OXTButton *)newMenuGroup -> findnum(CT_MENU, t_menu_button_index_i);
		if (t_menu_button == NULL)
			break;
        
		// Remove any menu shortcuts for the current button.
		OXTMenuKeysRemove(t_menu_button, t_menu_button -> getstack());
		
		// Get the menu title.
        OXTStringRef t_menu_title;
		t_menu_title = t_menu_button -> getlabeltext();
		
		// If the menu button is not visible, or has not title then continue.
		if (OXTStringIsEmpty(t_menu_title) ||
			!t_menu_button -> getflag(F_VISIBLE))
			continue;
		
		// Create the menu.
		OXTPlatformMenuRef t_menu;
		OXTPlatformCreateMenu(t_menu);
		
		// Add a new item to the menubar and configure.
		OXTPlatformAddMenuItem(t_new_menubar, UINDEX_MAX);
		OXTPlatformSetMenuItemProperty(t_new_menubar, t_menu_index, kOXTPlatformMenuItemPropertySubmenu, kOXTPlatformPropertyTypeMenuRef, &t_menu);

		// Populate it.
		populate_menubar_menu_from_button(t_new_menubar, t_menu_index, t_menu, t_menu_button);
		
		// Setting the submenu of the menu bar will have inc'd the refcount so
		// we can release.
		OXTPlatformReleaseMenu(t_menu);
		
		// The button is the target of the menu.
		t_new_menubar_targets[t_menu_index] = t_menu_button->GetHandle();
		
		// Increment the index into the menubar.
		t_menu_index++;
	}
	
	// Free the existing menubar and release the targets.
	if (s_menubar != nil)
	{
		OXTPlatformReleaseMenu(s_menubar);
		OXTMemoryDeleteArray(s_menubar_targets, s_menubar_target_count);
	}
	
	// Update to the new menubar and targets.
	s_menubar = t_new_menubar;
	s_menubar_targets = t_new_menubar_targets;
	s_menubar_target_count = t_new_menubar_target_count;	
	
	// Set the menubar.
	OXTPlatformSetMenubar(s_menubar);
}

////////////////////////////////////////////////////////////////////////////////

void OXTScreenDC::hidemenu()
{
	OXTPlatformHideMenubar();
	menubarhidden = true ;
	
	// IM-2014-01-24: [[ HiDPI ]] Use refactored method to update display info
	cleardisplayinfocache();
}

void OXTScreenDC::showmenu()
{
	OXTPlatformShowMenubar();
	menubarhidden = false ;
	
	// IM-2014-01-24: [[ HiDPI ]] Use refactored method to update display info
	cleardisplayinfocache();
}

////////////////////////////////////////////////////////////////////////////////

struct MenuItemDescriptor
{
	MenuItemDescriptor *next;
	uint4 depth;
	uint4 id;
	bool disabled;
	bool checked;
	const char *name;
	uint4 name_length;
	const char *tag;
	uint4 tag_length;
	MenuItemDescriptor *submenu;
};

static void flatten_menu(MenuItemDescriptor *p_menu)
{
	MenuItemDescriptor *t_item;
	t_item = p_menu;
	while(t_item != NULL)
	{
		if (t_item -> next != NULL && t_item -> next -> depth > t_item -> depth)
		{
			MenuItemDescriptor *t_first_subitem, *t_last_subitem;
			
			t_first_subitem = t_item -> next;
			for(t_last_subitem = t_first_subitem; t_last_subitem -> next != NULL && t_last_subitem -> next -> depth >= t_first_subitem -> depth; t_last_subitem = t_last_subitem -> next)
				;
			
			t_item -> submenu = t_first_subitem;
			t_item -> next = t_last_subitem -> next;
			
			t_last_subitem -> next = NULL;
			
			flatten_menu(t_item -> submenu);
		}
		
		t_item = t_item -> next;
	}
}

static OXTPlatformMenuRef create_menu(OXTPlatformMenuRef p_menu, MenuItemDescriptor *p_items)
{
	OXTPlatformMenuRef t_menu;
	if (p_menu == nil)
		OXTPlatformCreateMenu(t_menu);
	else
		t_menu = p_menu;
		
	uindex_t t_index;
	t_index = 0;
	for(MenuItemDescriptor *t_item = p_items; t_item != nil; t_item = t_item -> next)
	{
		if (t_item -> name_length == 1 && t_item -> name[0] == '-')
			OXTPlatformAddMenuSeparatorItem(t_menu, t_index);
		else
		{
			OXTPlatformAddMenuItem(t_menu, t_index);
			
			// (Without memory for a text it is empty)
			OXTAutoStringRef t_title_auto, t_tag_auto;
			if (!OXTOrTellScript(OXTStringCreateWithBytes((byte_t*)t_item -> name, t_item -> name_length, kOXTStringEncodingUTF8, false, &t_title_auto)))
				t_title_auto = kOXTEmptyString;
			if (t_item -> tag_length == 0)
				t_tag_auto = *t_title_auto;
			else if (!OXTOrTellScript(OXTStringCreateWithBytes((byte_t*)t_item -> tag, t_item -> tag_length, kOXTStringEncodingUTF8, false, &t_tag_auto)))
				t_tag_auto = kOXTEmptyString;
			
			OXTStringRef t_title, t_tag;
			t_title = *t_title_auto;
			t_tag = *t_tag_auto;
			
			bool t_enabled;
			t_enabled = !t_item -> disabled;
			
			OXTPlatformSetMenuItemProperty(t_menu, t_index, kOXTPlatformMenuItemPropertyTitle, kOXTPlatformPropertyTypeOXTString, &t_title);
			OXTPlatformSetMenuItemProperty(t_menu, t_index, kOXTPlatformMenuItemPropertyTag, kOXTPlatformPropertyTypeOXTString, &t_tag);
			OXTPlatformSetMenuItemProperty(t_menu, t_index, kOXTPlatformMenuItemPropertyEnabled, kOXTPlatformPropertyTypeBool, &t_enabled);
			
			if (t_item -> submenu != nil)
			{
				OXTPlatformMenuRef t_submenu;
				t_submenu = create_menu(nil, t_item -> submenu);
				OXTPlatformSetMenuItemProperty(t_menu, t_index, kOXTPlatformMenuItemPropertySubmenu, kOXTPlatformPropertyTypeMenuRef, &t_submenu);
				OXTPlatformReleaseMenu(t_submenu);
			}
		}
		
		t_index++;
	}
    
    return t_menu;
}

static void free_menu(MenuItemDescriptor *p_items)
{
	while(p_items != nil)
	{
		if (p_items -> submenu != nil)
			free_menu(p_items -> submenu);
		
		MenuItemDescriptor *t_next;
		t_next = p_items -> next;
		delete p_items;
		
		p_items = t_next;
	}
}

void OXTScreenDC::seticonmenu(OXTStringRef p_menu)
{
	MenuItemDescriptor *t_items, *t_current_item;
	uint4 t_id;
	
	// (Without memory for the text of it the menu stays as it is)
	const char *t_menu;
    OXTAutoStringRefAsUTF8String temp;
    if (!OXTOrTellScript(temp . Lock(p_menu)))
        return;
	t_menu = *temp;
    
	t_items = NULL;
	t_current_item = NULL;
	t_id = 65536;
	
	while(*t_menu != '\0')
	{
		const char *t_item_start, *t_item_end, *t_item_middle;
		t_item_start = t_menu;
		t_item_end = strchr(t_item_start, '\n');
		if (t_item_end == NULL)
			t_item_end = strchr(t_item_start, '\0');
		
		t_item_middle = strchr(t_item_start, '|');
		if (t_item_middle > t_item_end)
			t_item_middle = NULL;
		
		for(; *t_item_start == '\t'; ++t_item_start)
			;
		
		MenuItemDescriptor *t_item;
		t_item = new (nothrow) MenuItemDescriptor;
		if (!OXTOrTellScript(t_item != NULL))
			break;

		if (t_current_item == NULL)
			t_items = t_item, t_current_item = t_items;
		else
			t_current_item -> next = t_item, t_current_item = t_item;
		
		t_item -> next = NULL;
		
		if (*t_item_start == '(')
			t_item_start++, t_menu++, t_item -> disabled = true;
		else
			t_item -> disabled = false;

		t_item -> name = t_item_start;
		if (t_item_middle == NULL)
		{
			t_item -> name_length = t_item_end - t_item_start;
			t_item -> tag = NULL;
			t_item -> tag_length = 0;
		}
		else
		{
			t_item -> name_length = t_item_middle - t_item_start;
			t_item -> tag = t_item_middle + 1;
			t_item -> tag_length = t_item_end - t_item_middle - 1;
		}
		
		t_item -> depth = t_item_start - t_menu;
		t_item -> submenu = NULL;
		t_item -> id = t_id++;
		
		if (*t_item_end == '\0')
			t_menu = t_item_end;
		else
			t_menu = t_item_end + 1;
	}

	if (t_items != NULL)
		flatten_menu(t_items);
	
	OXTPlatformRemoveAllMenuItems(icon_menu);
		
	create_menu(icon_menu, t_items);
	
	free_menu(t_items);
}

bool OXTScreenDC::isiconmenu(OXTPlatformMenuRef menu)
{
	return menu == icon_menu;
}

////////////////////////////////////////////////////////////////////////////////

void OXTPlatformHandleMenuUpdate(OXTPlatformMenuRef p_menu)
{
	// If the menu is the icon menu, send an 'iconMenuOpening' message.
	if (((OXTScreenDC *)OXTscreen) -> isiconmenu(p_menu))
	{
		if (OXTDefaultStackGet() != nil)
			OXTDefaultStackGet() -> getcard() -> message(OXTM_icon_menu_opening);
		return;
	}
	
	// IM-2014-07-23: [[ Bug 12897 ]] If there is no menubar then we don't need to go any further
	if (s_menubar == nil)
		return;
	
	// We get MenuUpdate callbacks for all menus before they open, however at
	// the moment we are only interested in ones directly in the menubar. So
	// fetch the menu's parent and see what it is.
	OXTPlatformMenuRef t_parent_menu;
	uindex_t t_parent_menu_index;
	OXTPlatformGetMenuParent(p_menu, t_parent_menu, t_parent_menu_index);
	
    // SN-2014-11-10: [[ Bug 13836 ]] We can also be the menubar's LiveCode item - in which case an
    //  update is allowed as well
    bool t_update_menubar;
    t_update_menubar = p_menu == s_menubar;
    
    // If the parent menu is not the menubar, we aren't interested.
    if (t_parent_menu != s_menubar && !t_update_menubar)
        return;
	
	// If the button it is 'attached' to still exists, dispatch the menu update
	// message (currently mouseDown("")). We do this whilst the menubar is locked
	// from updates as we mustn't fiddle about with it too much in this case!
	if (t_update_menubar || s_menubar_targets[t_parent_menu_index].IsValid())
	{
        // MW-2014-06-10: [[ Bug 12590 ]] Make sure we lock screen around the menu update message.
        OXTRedrawLockScreen();
        s_menubar_lock_count += 1;
        // SN-2014-11-06: [[ Bug 13836 ]] the menubar (or the default one) should get mouseDown, not the target (it gets menuPick)
        OXTGroup *t_menubar_group;
        t_menubar_group = OXTMenusGetMenubarInUse();
        if (t_menubar_group != nil)
            t_menubar_group -> message_with_valueref_args(OXTM_mouse_down, OXTSTR("1"));
		s_menubar_lock_count -= 1;
        OXTRedrawUnlockScreen();
	}
	
    // We only send one message - to the group - to rebuild the menus. Therefore,
    // after this is done we must rebuild all menubar menus at once.
	if (!t_update_menubar)
    {
        uindex_t t_count;
        OXTPlatformCountMenuItems(s_menubar, t_count);
        for(uindex_t i = 0; i < t_count; i++)
        {
            OXTPlatformMenuRef t_menu;
            OXTPlatformGetMenuItemProperty(s_menubar, i, kOXTPlatformMenuItemPropertySubmenu, kOXTPlatformPropertyTypeMenuRef, &t_menu);
            
            // Always remove all items - we can't delete the menu if the button has
            // been deleted as it might be referenced by Cocoa still.
            OXTPlatformRemoveAllMenuItems(t_menu);
            
            // Only rebuild the menu if the button still exists.
            if (s_menubar_targets[i].IsValid())
            {
                OXTButton *t_button = s_menubar_targets[i];
                OXTMenuKeysRemove(t_button, t_button -> getstack());
                populate_menubar_menu_from_button(s_menubar, i, t_menu, t_button);
            }
        }
    }
}

void OXTPlatformHandleMenuSelect(OXTPlatformMenuRef p_menu, uindex_t p_item_index)
{
	// We will get MenuSelect callbacks for all menus. We must build the pick
	// string for all menus in the chain not including the top-level menu. Then
	// we can use the top-level menu to determine where to send the pick.
	
	// Use a temporary ep to accumulate the result.
    OXTAutoStringRef t_result;
	bool t_success;
	t_success = OXTStringCreateMutable(0, &t_result);
	
	// Keep track of the current (menu / item) pair we are working on.
	OXTPlatformMenuRef t_current_menu, t_last_menu;
	uindex_t t_current_menu_index, t_last_menu_index;
	t_current_menu = t_last_menu = p_menu;
	t_current_menu_index = t_last_menu_index = p_item_index;
	while(t_current_menu != nil)
	{
		// If the current menu is the menubar, then we are done.
		if (t_current_menu == s_menubar)
			break;
		
		// Fetch the tag of menu item.
		OXTAutoStringRef t_item_tag;
		OXTPlatformGetMenuItemProperty(t_current_menu, t_current_menu_index, kOXTPlatformMenuItemPropertyTag, kOXTPlatformPropertyTypeOXTString, &(&t_item_tag));
		
		// If the ep is not empty, then prepend "|"
		if (t_success && !OXTStringIsEmpty(*t_result))
			t_success = OXTStringPrependNativeChar(*t_result, '|');
		
		// Now insert the tag.
		if (t_success)
			t_success = OXTStringPrepend(*t_result, *t_item_tag);
		
		// Store the last menu index.
		t_last_menu = t_current_menu;
		t_last_menu_index = t_current_menu_index;
		
		// Fetch the parent menu and loop
		OXTPlatformGetMenuParent(t_current_menu, t_current_menu, t_current_menu_index);
	}
	
	// (Without memory for the whole text of the pick there is no message. A menu that pops up
	// ends then as if nothing was picked.)
	if (!OXTOrTellScript(t_success))
	{
		s_popup_menuitem = t_last_menu_index;
		return;
	}
	
	// If the current menu is non-nil, we are dispatching to a main-menu; otherwise it
	// will be the current popup menu or icon menu.
	if (t_current_menu != nil)
	{
		if (s_menubar_targets[t_current_menu_index].IsValid())
		{
			s_menubar_targets[t_current_menu_index]->setmenuhistoryprop(t_last_menu_index + 1);
            s_menubar_targets[t_current_menu_index]->handlemenupick(*t_result, nil);
		}
	}
	else
	{
		if (((OXTScreenDC *)OXTscreen) -> isiconmenu(t_last_menu))
		{
			if (OXTDefaultStackGet() != nil)
				OXTDefaultStackGet() -> getcard() -> message_with_valueref_args(OXTM_icon_menu_pick, *t_result);
		}
		else
		{
			s_popup_menuitem = t_last_menu_index;
			OXTValueAssign(s_popup_menupick, *t_result);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////
