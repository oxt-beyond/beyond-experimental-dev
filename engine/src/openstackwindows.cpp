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
   Seth Morrow (2026); its Git history and CHANGELOG.md say what changed. */

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "currentstacks.h"
#include "dispatch.h"
#include "globals.h"
#include "interface-settings.h"
#include "stack.h"
#include "stack-window.h"
#include "stacklst.h"
#include "uidc.h"

////////////////////////////////////////////////////////////////////////////////

// What the windows of the open stacks do for each other: the palettes stay in front of the others,
// come and go with the application, and a modal dialog keeps those behind it from being used

int OXTOpenStacksGetWindowMode(OXTStack *p_stack)
{
	OXTStack *t_parent;
	t_parent = OXTdispatcher -> findstackd(p_stack -> getparentwindow());
	if (t_parent != NULL && t_parent -> getmode() == WM_MODAL)
		return WM_MODAL;
	return p_stack -> getmode();
}

void OXTOpenStacksRaisePalettes(OXTStack *p_stack)
{
	if (!OXTInterfaceWindowSettings() . raise_palettes ||
	    (p_stack != nil && p_stack -> getrealmode() >= WM_PALETTE))
		return;

#if defined(LINUX)
	size_t t_count = OXTOpenStacksGetCount();

	// MW-2004-11-24: If sptr == NULL, then find the top non-palette and use that
	// (The one in front, or else the one that is the furthest to the back. There is none when
	// only palettes are open)
	OXTStack *t_owner = p_stack;
	for (size_t i = 0; t_owner == nil && i < t_count; i++)
	{
		OXTStack *t_stack = OXTOpenStacksGet((uindex_t)(i == 0 ? 0 : t_count - i));
		if (t_stack -> getrealmode() < WM_PALETTE)
			t_owner = t_stack;
	}

	// MW-2004-11-16: Make sure all palettes are TrasientFor the new topstack
	// MW-2004-11-24: Added explicit Raise to force WM to act
	// OXT-Beyond: not under labwc for a stack that has not the keyboard:
	// there the palettes stay with the one that has (lnxmisc.cpp)
	extern bool OXTLinuxPaletteIsKeptFrom(OXTStack *p_palette, OXTStack *p_stack);
	extern void OXTLinuxWindowSetTransientFor(Window, Window);
	// (From the back, and not the one that is in front already)
	size_t t_first = t_count > 1 ? 1 : 0;
	if (t_owner != nil && t_owner -> getwindow() != nil)
		for (size_t i = t_count; i > t_first; i--)
		{
			OXTStack *t_stack = OXTOpenStacksGet((uindex_t)(i - 1));
			if (t_stack -> getrealmode() == WM_PALETTE && t_stack -> isvisible() &&
			    t_stack -> getwindow() != nil && !OXTLinuxPaletteIsKeptFrom(t_stack, t_owner))
			{
				OXTLinuxWindowSetTransientFor(t_stack -> getwindow(), t_owner -> getwindow());
				t_stack -> getstackwindow() . Raise();
			}
		}
#endif

	// They are in front in the list then
	OXTOpenStacksMovePalettesToFront();
}

void OXTOpenStacksSetActive(bool p_active)
{
	OXTOpenStacksMarkActive(p_active);

#if defined(_WINDOWS_DESKTOP) || defined(_LINUX_DESKTOP)
	// only hide palettes if a non-palette is open
	bool t_only_palettes = true;
	for (uindex_t i = 0; i < OXTOpenStacksGetCount(); i++)
		if (OXTOpenStacksGet(i) -> getrealmode() < WM_PALETTE)
			t_only_palettes = false;
	if (t_only_palettes)
		return;

	// When closing or opening a window, Win32 delivers messages that can
	// change stack list
	for (const OXTStackHandle& t_stack : OXTOpenStacksGetAll())
		if (t_stack . IsValid() && OXTOpenStacksHas(t_stack) &&
		    t_stack -> getrealmode() == WM_PALETTE && t_stack -> getflag(F_VISIBLE))
			OXTOpenStacksShowPalette(t_stack, p_active);
#endif
}

// This method iterates through all the stacks from top to bottom, and enables
// or disables them depending on type and what windows are above.
void OXTOpenStacksEnableForModal(Window p_window, bool p_closing)
{
	OXTStack *t_target_stack;
	t_target_stack = OXTdispatcher -> findstackd(p_window);

	for (uindex_t i = 0; i < OXTOpenStacksGetCount(); i++)
	{
		OXTStack *t_stack;
		t_stack = OXTOpenStacksGet(i);
		if (!t_stack -> isvisible() || t_stack -> getw() == NULL)
			continue;

		// We have a window whose enable state we need to compute
		bool t_is_enabled;
		t_is_enabled = true;

		// A window should be disabled if:
		//   1) it is an ancestor of a sheet
		//   2) it is lower in the stack than a modal dialog
		//
		for (uindex_t j = i; j > 0 && t_is_enabled; j--)
		{
			OXTStack *t_other_stack;
			t_other_stack = OXTOpenStacksGet(j - 1);

			// If we are called as 'p_window' is being closed it shouldn't be factored
			// into any enable calculations.
			if (t_other_stack == t_target_stack && p_closing)
				continue;
			if (t_other_stack -> getw() == NULL || !t_other_stack -> isvisible())
				continue;

			// Compute the effective mode of the stack above <t_stack> we are
			// considering - this is to handle the case of SHEETs having a
			// MODAL in their ancestry.
			int t_mode;
			t_mode = OXTOpenStacksGetWindowMode(t_other_stack);

			// MODAL windows disable all windows underneath them
			if (t_mode == WM_MODAL)
				t_is_enabled = false;

			// SHEET windows disable only ancestor windows
			if (t_mode == WM_SHEET)
				for (OXTStack *t_parent = OXTdispatcher -> findstackd(t_other_stack -> getparentwindow());
				     t_parent != NULL && t_is_enabled;
				     t_parent = OXTdispatcher -> findstackd(t_parent -> getparentwindow()))
					if (t_parent == t_stack)
						t_is_enabled = false;
		}

		t_stack -> setextendedstate(!t_is_enabled, ECS_DISABLED_FOR_MODAL);
		t_stack -> enablewindow(t_is_enabled);
	}
}

////////////////////////////////////////////////////////////////////////////////
