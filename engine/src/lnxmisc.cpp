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

#include "lnxprefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "globals.h"
#include "startup.h"
#include "inputstate.h"
#include "interface-settings.h"
#include "stacklst.h"
#include "dispatch.h"
#include "stack.h"
#include "text.h"
#include "osspec.h"

#include "lnxdc.h"
#include "lnxgtkthemedrawing.h"
#include "lnxtheme.h"

#include <stdlib.h>
#include <string.h>
#include <unistd.h>

////////////////////////////////////////////////////////////////////////////////
//
//  REFACTORED FROM STACKLST.CPP
//

void MCStacklist::hidepalettes(Boolean hide)
{
	active = !hide;
	if (stacks == NULL)
		return;
	MCStacknode *tptr = stacks;

	// only hide palettes if a non-palette is open
	Boolean dohide = False;
	do
	{
		MCStack *sptr = tptr->getstack();
		if (sptr->getrealmode() < WM_PALETTE)
		{
			dohide = True;
			break;
		}
		tptr = tptr->next();
	}
	while (tptr != stacks);
	if (!dohide)
		return;

	restart = False;
	tptr = stacks;
	do
	{
		MCStack *sptr = tptr->getstack();
		if (sptr->getrealmode() == WM_PALETTE && sptr->getflag(F_VISIBLE))
			if (MCInterfaceWindowSettings() . hide_palettes)
			{
				if (hide)
					MCscreen->closewindow(sptr->getw());
				else
					sptr -> openwindow(False);
			}

		tptr = tptr->next();
	}
	while (tptr != stacks);
}

// OXT-Beyond: the IDE's window class ("livecodecommunity_9_7_1_BeyondEngine")
// is made from the engine's version, so two IDEs built from one engine
// version, OXT-Beyond and OXT-Beyond Experimental, had the same class, and
// a desktop that groups windows by class (GNOME's dock: forum, bwmilby,
// 0.2.9 beside experimental.6) took the windows of one for the other's and
// lit the wrong icon. A launcher can set OXT_WM_CLASS_SUFFIX to tell its
// IDE's windows apart (Experimental's sets "_Experimental", and its desktop
// file's StartupWMClass ends the same way). The suffix is appended to the
// class of the IDE's windows only, and only when it is 1 to 32 letters,
// digits and underscores; otherwise, and when it is not set, the class is
// as before.
bool MCLinuxAppendWindowClassSuffix(MCStringRef x_class)
{
    const char *t_suffix = getenv("OXT_WM_CLASS_SUFFIX");
    if (t_suffix == nullptr)
        return true;
    size_t t_length = strlen(t_suffix);
    if (t_length == 0 || t_length > 32)
        return true;
    for (size_t i = 0; i < t_length; i++)
    {
        char t_char = t_suffix[i];
        if (!((t_char >= 'a' && t_char <= 'z') || (t_char >= 'A' && t_char <= 'Z') ||
              (t_char >= '0' && t_char <= '9') || t_char == '_'))
            return true;
    }
    return MCStringAppendFormat(x_class, "%s", t_suffix);
}

// Why the engine cannot use a library that it has just loaded for a stack or an
// extension, or nullptr (MCU_library_load in util.cpp). GTK 2 and GTK 3 have
// types of the same names, and a program has one of each name: the first widget
// that a library makes with GTK 2 beside this engine's GTK 3 waits for its type
// for ever, and the engine with it. So the engine that uses GTK 3 takes no
// library that needs GTK 2, itself or for another one. (An engine without
// windows has not started its GTK. GTK 3 knows GTK 2 by the same function.)
MCStringRef MCLinuxLibraryUnfit(MCSLibraryRef p_library)
{
#ifdef _LINUX_GTK3
	if (MCStartupHasUI() && MCSLibraryLookupSymbol(p_library, MCSTR("gtk_progress_get_type")) != nullptr)
		return MCSTR("it uses GTK 2, which cannot be in one program with this engine's GTK 3");
#endif
	return nullptr;
}

void MCLinuxWindowSetTransientFor(GdkWindow* p_window, GdkWindow* p_transient_for)
{
	gdk_window_set_transient_for(p_window, p_transient_for);
}

// The X atom of that name
static x11::Atom MCLinuxAtom(const char *p_name)
{
	return x11::gdk_x11_atom_to_xatom_for_display(MCdpy, gdk_atom_intern(p_name, FALSE));
}

// OXT-Beyond: the name the window manager gives itself, empty while none has
// answered. Asked until one has: some Wayland desktops start their X11 side
// with the first program that needs it, so the first stacks can open before it
// has said who it is. One of another kind cannot take its place while the
// display is open.
static const char *MCLinuxWindowManagerName(void)
{
	static char s_name[257] = "";
	if (s_name[0] != '\0')
		return s_name;

	x11::Display *t_display = x11::gdk_x11_display_get_xdisplay(MCdpy);
	x11::Window t_wm_window = 0;

	// The window manager's own window can go away while it is asked
	gdk_error_trap_push();
	for (int t_step = 0; t_step < 2; t_step++)
	{
		x11::Window t_window;
		x11::Atom t_property, t_type, t_actual_type;
		if (t_step == 0)
		{
			t_window = x11::gdk_x11_drawable_get_xid(((MCScreenDC*)MCscreen)->getroot());
			t_property = MCLinuxAtom("_NET_SUPPORTING_WM_CHECK");
			t_type = MCLinuxAtom("WINDOW");
		}
		else
		{
			if (t_wm_window == 0)
				break;
			t_window = t_wm_window;
			t_property = MCLinuxAtom("_NET_WM_NAME");
			t_type = MCLinuxAtom("UTF8_STRING");
		}

		int t_format = 0;
		unsigned long t_count = 0, t_after = 0;
		unsigned char *t_data = nil;
		if (x11::XGetWindowProperty(t_display, t_window, t_property, 0, 64, False, t_type,
		                            &t_actual_type, &t_format, &t_count, &t_after, &t_data) == 0 &&
			t_data != nil && t_actual_type == t_type)
		{
			if (t_step == 0 && t_format == 32 && t_count == 1)
				t_wm_window = *(x11::Window *)t_data;
			else if (t_step == 1 && t_format == 8)
				strncpy(s_name, (const char *)t_data, sizeof(s_name) - 1);
		}
		if (t_data != nil)
			x11::XFree(t_data);
	}
	gdk_flush();
	gdk_error_trap_pop();

	return s_name;
}

// Is this hint among those that the window manager says it knows?
static bool MCLinuxWindowManagerKnows(x11::Atom p_hint)
{
	x11::Atom t_atom_type = MCLinuxAtom("ATOM"), t_actual_type;
	int t_format = 0;
	unsigned long t_count = 0, t_after = 0;
	unsigned char *t_data = nil;
	bool t_knows = false;
	if (x11::XGetWindowProperty(x11::gdk_x11_display_get_xdisplay(MCdpy),
	                            x11::gdk_x11_drawable_get_xid(((MCScreenDC*)MCscreen)->getroot()),
	                            MCLinuxAtom("_NET_SUPPORTED"), 0, 4096, False, t_atom_type,
	                            &t_actual_type, &t_format, &t_count, &t_after, &t_data) == 0 &&
		t_data != nil && t_actual_type == t_atom_type && t_format == 32)
		for (unsigned long i = 0; i < t_count && !t_knows; i++)
			t_knows = ((x11::Atom *)t_data)[i] == p_hint;
	if (t_data != nil)
		x11::XFree(t_data);
	return t_knows;
}

// OXT-Beyond: wait until the window manager has seen to all that it was told
// before, but no longer than a quarter of a second. It is asked how wide the
// frame around p_window would be, a window of the engine's own that is never
// shown, and it answers that when its turn comes. (Nothing else tells an app how
// far the window manager is. One that does not know the question is not waited
// for.)
void MCLinuxWaitForWindowManager(GdkWindow *p_window)
{
	x11::Atom t_question = MCLinuxAtom("_NET_REQUEST_FRAME_EXTENTS");
	if (!MCLinuxWindowManagerKnows(t_question))
		return;

	x11::Display *t_display = x11::gdk_x11_display_get_xdisplay(MCdpy);
	x11::Window t_window = x11::gdk_x11_drawable_get_xid(p_window);
	x11::XEvent t_event;
	memset(&t_event, 0, sizeof(t_event));
	t_event.xclient.type = ClientMessage;
	t_event.xclient.window = t_window;
	t_event.xclient.message_type = t_question;
	t_event.xclient.format = 32;
	x11::XSendEvent(t_display, x11::gdk_x11_drawable_get_xid(((MCScreenDC*)MCscreen)->getroot()),
	                False, SubstructureRedirectMask | SubstructureNotifyMask, &t_event);

	for (int t_tries = 0; t_tries < 250; t_tries++)
	{
		x11::Atom t_type = None;
		int t_format = 0;
		unsigned long t_count = 0, t_after = 0;
		unsigned char *t_data = nil;
		x11::XGetWindowProperty(t_display, t_window, MCLinuxAtom("_NET_FRAME_EXTENTS"), 0, 4, False,
		                        AnyPropertyType, &t_type, &t_format, &t_count, &t_after, &t_data);
		if (t_data != nil)
			x11::XFree(t_data);
		if (t_type != None)
			return;
		usleep(1000);
	}
}

// OXT-Beyond: is the window manager one of the Wayland desktops made with
// wlroots (labwc, the Raspberry Pi OS desktop, among them)? Every one gives
// its X11 side this name.
static bool MCLinuxWindowManagerIsWlroots(void)
{
	return strcmp(MCLinuxWindowManagerName(), "wlroots wm") == 0;
}

// OXT-Beyond: would dragging a modal dialog of the window p_owner take that
// window along, when it should stay where it is?
//
// GNOME attaches a dialog that is marked as modal to the window it belongs to,
// and the two then move as one (its attach-modal-dialogs setting, which is on
// in GNOME's own session and in Ubuntu's). While none of the user's stacks is on
// the screen, the IDE's dialogs belong to its menu bar, which is docked to the
// top of the screen and has no title bar: dragging the dialog of File > Open
// pulled the menu bar out of its place, and it stayed there after the dialog
// was closed (Experimental's issue 144). A dialog that this answers true for
// goes without the mark. It still belongs to the menu bar, which keeps it in
// front, and nothing else can be clicked meanwhile: that is the engine's work,
// and GTK's. What GNOME did for the mark is done by MCLinuxDialogKeepKeyboard.
//
// Only for the IDE's own stacks, and of those only one with no title bar: a
// dialog moves every other window along as before, as GNOME does for all
// programs. The window managers of Cinnamon, Budgie and elementary OS are made
// from GNOME's, and each has "Mutter" in its name. Others are left as they were.
bool MCLinuxDialogWouldDragOwner(GdkWindow *p_owner)
{
	MCStack *t_owner = p_owner == nil ? nil : MCdispatcher->findstackd(p_owner);
	if (t_owner == nil || !t_owner->isidestack() ||
		!t_owner->getflag(F_DECORATIONS) || (t_owner->getdecorations() & WD_TITLE) != 0)
		return false;

	const char *t_name = MCLinuxWindowManagerName();
	return strcmp(t_name, "GNOME Shell") == 0 || strstr(t_name, "Mutter") != nil;
}

// The window p_window says it belongs to (its WM_TRANSIENT_FOR), 0 for none
static x11::Window MCLinuxWindowGetTransientFor(GdkWindow *p_window)
{
	x11::Window t_owner = 0;
	x11::Atom t_actual_type;
	int t_format = 0;
	unsigned long t_count = 0, t_after = 0;
	unsigned char *t_data = nil;
	if (x11::XGetWindowProperty(x11::gdk_x11_display_get_xdisplay(MCdpy),
	                            x11::gdk_x11_drawable_get_xid(p_window),
	                            MCLinuxAtom("WM_TRANSIENT_FOR"), 0, 1, False, MCLinuxAtom("WINDOW"),
	                            &t_actual_type, &t_format, &t_count, &t_after, &t_data) == 0 &&
		t_data != nil && t_format == 32 && t_count == 1)
		t_owner = *(x11::Window *)t_data;
	if (t_data != nil)
		x11::XFree(t_data);
	return t_owner;
}

// OXT-Beyond: keep the palettes above the stack in use under labwc.
//
// A window manager keeps a utility window (a palette) above the other windows
// of its application. labwc does not: there a window is only kept above the
// one it is transient for, so the Property Inspector went behind the stack
// that was clicked, and the menus it opened, which no window manager places,
// were in front of everything (LittleNemo, forum p27887). So under labwc each
// palette is made transient for the stack in use. As MCStacklist::restack
// does, this leaves the palettes alone where the raisePalettes is false.
//
// Other window managers are left as they were, and so is the backdrop, which
// every window is transient for while it is shown.
static bool MCLinuxPalettesNeedOwner(MCStack *p_owner)
{
	if (p_owner == nil || !MCStartupHasUI() || !MCInterfaceWindowSettings() . raise_palettes || MCstacks == nil ||
		!p_owner->getopened() || p_owner->getwindow() == nil)
		return false;

	Window_mode t_mode = p_owner->getmode();
	if (t_mode < WM_TOP_LEVEL || t_mode > WM_MODELESS)
		return false;

	return !((MCScreenDC*)MCscreen)->isbackdropshown() && MCLinuxWindowManagerIsWlroots();
}

// labwc minimizes a stack's palettes with it, and brings them back with it: a
// minimized palette stays with its stack, as long as that is open
static bool MCLinuxPaletteIsAwayWithOwner(MCStack *p_palette)
{
	if (p_palette->getmode() != WM_ICONIC)
		return false;
	x11::Window t_owner = MCLinuxWindowGetTransientFor(p_palette->getwindow());
	GdkWindow *t_window = t_owner == 0 ? nil : x11::gdk_x11_window_lookup_for_display(MCdpy, t_owner);
	return t_window != nil && MCdispatcher->findstackd(t_window) != NULL;
}

// MCStacklist::restack makes the palettes a stack's when that stack's window
// has been changed. Under labwc that must not take them from the stack in use:
// the IDE changes its menu bar's window just after a stack is clicked.
bool MCLinuxPaletteIsKeptFrom(MCStack *p_palette, MCStack *p_stack)
{
	return MCLinuxPalettesNeedOwner(p_stack) &&
		(MCfocusedstackptr != p_stack || MCLinuxPaletteIsAwayWithOwner(p_palette));
}

// Make the palette p_palette the stack p_owner's: called as a palette opens,
// when it is not among the open stacks yet. One that has an owner keeps it (its
// window is only being changed)
void MCLinuxSetPaletteOwner(MCStack *p_palette, MCStack *p_owner)
{
	if (p_palette->getwindow() != nil && MCLinuxPalettesNeedOwner(p_owner) &&
		MCLinuxWindowGetTransientFor(p_palette->getwindow()) == 0)
		MCLinuxWindowSetTransientFor(p_palette->getwindow(), p_owner->getwindow());
}

// The X window that has the keyboard, 0 or 1 for none
static x11::Window MCLinuxGetFocusWindow(void)
{
	x11::Window t_focus = 0;
	int t_revert;
	x11::XGetInputFocus(x11::gdk_x11_display_get_xdisplay(MCdpy), &t_focus, &t_revert);
	return t_focus;
}

// Ask the window manager to raise a window and give it the keyboard, because of
// what the user did at p_time (0 when the engine was not told of that).
// gdk_window_focus does too, but for 15 seconds GDK goes by what it found when
// it first looked for a window manager, which may have been none yet (see
// MCLinuxWindowManagerName).
static void MCLinuxActivateWindow(x11::Window p_window, uint32_t p_time)
{
	x11::Display *t_display = x11::gdk_x11_display_get_xdisplay(MCdpy);
	x11::XEvent t_event;
	memset(&t_event, 0, sizeof(t_event));
	t_event.xclient.type = ClientMessage;
	t_event.xclient.window = p_window;
	t_event.xclient.message_type = MCLinuxAtom("_NET_ACTIVE_WINDOW");
	t_event.xclient.format = 32;
	t_event.xclient.data.l[0] = 1; // asked for by an application
	t_event.xclient.data.l[1] = p_time;
	x11::XSendEvent(t_display, x11::gdk_x11_drawable_get_xid(((MCScreenDC*)MCscreen)->getroot()),
	                False, SubstructureRedirectMask | SubstructureNotifyMask, &t_event);
}

// OXT-Beyond: the dialog p_dialog has lost the keyboard. If it is one that goes
// without the modal mark (MCLinuxDialogWouldDragOwner) and the keyboard went to
// the window it belongs to, because that was clicked, ask for it back, and
// answer true: GNOME keeps the keyboard in a dialog with the mark, so what was
// typed after such a click went into the dialog.
bool MCLinuxDialogKeepKeyboard(GdkWindow *p_dialog)
{
	// One that was closed has lost it for good
	if (!gdk_window_is_visible(p_dialog))
		return false;

	MCStack *t_stack = MCdispatcher->findstackd(p_dialog);
	if (t_stack != nil && t_stack->getmode() != WM_MODAL && t_stack->getmode() != WM_SHEET)
		return false;

	x11::Window t_owner = MCLinuxWindowGetTransientFor(p_dialog);
	if (t_owner == 0 ||
		!MCLinuxDialogWouldDragOwner(x11::gdk_x11_window_lookup_for_display(MCdpy, t_owner)))
		return false;

	// The keyboard is in the window itself, or in the small window that GDK has
	// in each of its windows to take it
	x11::Window t_focus = MCLinuxGetFocusWindow();
	if (t_focus > 1 && t_focus != t_owner)
	{
		x11::Window t_root, t_parent = 0;
		x11::Window *t_children = nil;
		unsigned int t_count = 0;
		// It can go away while it is asked
		gdk_error_trap_push();
		if (x11::XQueryTree(x11::gdk_x11_display_get_xdisplay(MCdpy), t_focus,
		                    &t_root, &t_parent, &t_children, &t_count))
			t_focus = t_parent;
		if (t_children != nil)
			x11::XFree(t_children);
		gdk_flush();
		gdk_error_trap_pop();
	}
	if (t_focus != t_owner)
		return false;

	MCLinuxActivateWindow(x11::gdk_x11_drawable_get_xid(p_dialog), 0);
	return true;
}

// What MCLinuxSetPalettesOwner asked for last: the keyboard to go to the
// palette s_raise_palette and back to the stack s_raise_owner
static x11::Window s_raise_palette = 0;
static x11::Window s_raise_owner = 0;
static real8 s_raise_until = 0.0;
static bool s_raise_owner_kept = false;
static bool s_raise_palette_kept = false;

// How often in a row the palettes have been asked for, for one stack
static x11::Window s_raise_last_owner = 0;
static real8 s_raise_first_time = 0.0;
static uint32_t s_raise_count = 0;

// Is this focus event only the keyboard's way to a palette and back, which
// MCLinuxSetPalettesOwner asked for? Scripts must not see that (suspendStack
// and resumeStack, a field closed and opened). An event is only passed over
// when the keyboard is no longer where the event says, so what the engine
// takes to have the keyboard is always right in the end.
bool MCLinuxFocusEventIsForRaise(GdkWindow *p_window, bool p_in)
{
	if (s_raise_owner == 0)
		return false;
	if (MCS_time() > s_raise_until)
	{
		s_raise_owner = 0;
		return false;
	}

	x11::Window t_window = x11::gdk_x11_drawable_get_xid(p_window);
	if (t_window == s_raise_owner)
	{
		if (!p_in)
			return s_raise_owner_kept = MCLinuxGetFocusWindow() == s_raise_owner;
		if (s_raise_palette_kept || s_raise_owner_kept)
			s_raise_owner = 0;
		// not when another stack has had the keyboard in between
		return s_raise_owner_kept && MCdispatcher->findstackd(p_window) == MCfocusedstackptr;
	}
	if (t_window == s_raise_palette)
	{
		if (p_in)
			return s_raise_palette_kept = MCLinuxGetFocusWindow() != s_raise_palette;
		return s_raise_palette_kept;
	}
	return false;
}

// The stack p_owner has been given the keyboard: make every palette its own.
//
// labwc has put the stack in front already, without the palettes that were
// not its own yet, so those are raised too. labwc only raises a window it
// gives the keyboard to, with all that belongs to the same stack, and most
// versions do nothing for one that is in front already: so the frontmost of
// the palettes behind the stack is asked for, and then the stack again. When
// the keyboard comes back this looks again, and asks at most three times in a
// second.
// Nothing is done when the keyboard has gone elsewhere in the meantime, since
// that would take it back.
//
// (The palettes cannot be given to a stack sooner, as the pointer goes into
// it: with a palette of its own in front, labwc takes the stack to be in
// front too, and a click on it does not raise it above the other stacks.)
void MCLinuxSetPalettesOwner(MCStack *p_owner)
{
	if (!MCLinuxPalettesNeedOwner(p_owner))
		return;

	MCStacknode *t_top = MCstacks->topnode();
	if (t_top == nil)
		return;

	// The keyboard can be elsewhere by the time the engine hears of it: labwc
	// 0.9.3 passes by the IDE's menu bar on the way to the stack clicked
	x11::Window t_owner = x11::gdk_x11_drawable_get_xid(p_owner->getwindow());
	if (MCLinuxGetFocusWindow() != t_owner)
		return;

	// The windows from the back to the front, as the window manager has them
	x11::Atom t_actual_type;
	int t_format = 0;
	unsigned long t_count = 0, t_after = 0;
	unsigned char *t_data = nil;
	x11::Window *t_order = nil;
	if (x11::XGetWindowProperty(x11::gdk_x11_display_get_xdisplay(MCdpy),
	                            x11::gdk_x11_drawable_get_xid(((MCScreenDC*)MCscreen)->getroot()),
	                            MCLinuxAtom("_NET_CLIENT_LIST_STACKING"), 0, 4096, False, MCLinuxAtom("WINDOW"),
	                            &t_actual_type, &t_format, &t_count, &t_after, &t_data) == 0 &&
		t_data != nil && t_format == 32)
		t_order = (x11::Window *)t_data;
	else
		t_count = 0;

	bool t_changed = false;
	x11::Window t_front = 0, t_behind = 0;
	unsigned long t_owner_place = t_count, t_behind_place = 0;
	for (unsigned long i = 0; i < t_count; i++)
		if (t_order[i] == t_owner)
			t_owner_place = i;
	MCStacknode *t_node = t_top;
	do
	{
		MCStack *t_palette = t_node->getstack();
		if (t_palette->getrealmode() == WM_PALETTE && t_palette->getopened() &&
			t_palette->getwindow() != nil)
		{
			bool t_shown = t_palette->isvisible() && t_palette->getmode() == WM_PALETTE;
			if (t_shown)
			{
				x11::Window t_window = x11::gdk_x11_drawable_get_xid(t_palette->getwindow());
				if (t_front == 0)
					t_front = t_window;
				// The frontmost one behind the stack: asking for another
				// would change the order of the palettes
				for (unsigned long i = t_behind_place; i < t_owner_place && t_owner_place < t_count; i++)
					if (t_order[i] == t_window)
					{
						t_behind = t_window;
						t_behind_place = i;
					}
			}
			if (MCLinuxWindowGetTransientFor(t_palette->getwindow()) != t_owner &&
				!MCLinuxPaletteIsAwayWithOwner(t_palette))
			{
				MCLinuxWindowSetTransientFor(t_palette->getwindow(), p_owner->getwindow());
				if (t_shown)
					t_changed = true;
			}
		}
		t_node = t_node->next();
	}
	while (t_node != t_top);

	if (t_data != nil)
		x11::XFree(t_data);

	if (!t_changed && t_behind == 0)
		return;

	real8 t_now = MCS_time();
	if (t_owner != s_raise_last_owner || t_now > s_raise_first_time + 1.0)
	{
		s_raise_last_owner = t_owner;
		s_raise_first_time = t_now;
		s_raise_count = 0;
	}
	if (++s_raise_count > 3)
		return;

	s_raise_palette = t_behind != 0 ? t_behind : t_front;
	s_raise_owner = t_owner;
	s_raise_until = MCS_time() + 1.0;
	s_raise_owner_kept = s_raise_palette_kept = false;
	MCLinuxActivateWindow(s_raise_palette, MCInputGetEventTime());
	MCLinuxActivateWindow(s_raise_owner, MCInputGetEventTime());
}

////////////////////////////////////////////////////////////////////////////////
//
//  REFACTORED FROM TEXT.CPP
//
//
//#include <iconv.h>
//
//struct ConverterRecord
//{
//	ConverterRecord *next;
//	const char *encoding;
//	iconv_t converter;
//};
//
//static iconv_t fetch_converter(const char *p_encoding)
//{
//	static ConverterRecord *s_records = NULL;
//
//	ConverterRecord *t_previous, *t_current;
//	for(t_previous = NULL, t_current = s_records; t_current != NULL; t_previous = t_current, t_current = t_current -> next)
//		if (t_current -> encoding == p_encoding)
//			break;
//
//	if (t_current == NULL)
//	{
//		iconv_t t_converter;
//		t_converter = iconv_open("UTF-16", p_encoding);
//
//		ConverterRecord *t_record;
//		t_record = new (nothrow) ConverterRecord;
//		t_record -> next = s_records;
//		t_record -> encoding = p_encoding;
//		t_record -> converter = t_converter;
//		s_records = t_record;
//
//		return t_record -> converter;
//	}
//
//	if (t_previous != NULL)
//	{
//		t_previous -> next = t_current -> next;
//		t_current -> next = s_records;
//		s_records = t_current;
//	}
//
//	return s_records -> converter;
//}
//
//bool MCSTextConvertToUnicode(MCTextEncoding p_input_encoding, const void *p_input, uint4 p_input_length, void *p_output, uint4 p_output_length, uint4& r_used)
//{
//	if (p_input_length == 0)
//	{
//		r_used = 0;
//		return true;
//	}
//
//	if (p_output_length == 0)
//	{
//		r_used = p_input_length * 4;
//		return false;
//	}
//
//	const char *t_encoding;
//	t_encoding = NULL;
//
//	if (p_input_encoding >= kMCTextEncodingWindowsNative)
//	{
//		struct { uint4 codepage; const char *encoding; } s_codepage_map[] =
//		{
//			{437, "CP437" },
//			{850, "CP850" },
//			{932, "CP932" },
//			{949, "CP949" },
//			{1361, "CP1361" },
//			{936, "CP936" },
//			{950, "CP950" },
//			{1253, "WINDOWS-1253" },
//			{1254, "WINDOWS-1254" },
//			{1258, "WINDOWS-1258" },
//			{1255, "WINDOWS-1255" },
//			{1256, "WINDOWS-1256" },
//			{1257, "WINDOWS-1257" },
//			{1251, "WINDOWS-1251" },
//			{874, "CP874" },
//			{1250, "WINDOWS-1250" },
//			{1252, "WINDOWS-1252" },
//			{10000, "MACINTOSH" }
//		};
//
//		for(uint4 i = 0; i < sizeof(s_codepage_map) / sizeof(s_codepage_map[0]); ++i)
//			if (s_codepage_map[i] . codepage == p_input_encoding - kMCTextEncodingWindowsNative)
//			{
//				t_encoding = s_codepage_map[i] . encoding;
//				break;
//			}
//
//	}
//	else if (p_input_encoding >= kMCTextEncodingMacNative)
//		t_encoding = "MACINTOSH";
//
//	iconv_t t_converter;
//	t_converter = fetch_converter(t_encoding);
//
//	if (t_converter == NULL)
//	{
//		r_used = 0;
//		return true;
//	}
//
//	char *t_in_bytes;
//	char *t_out_bytes;
//	size_t t_in_bytes_left;
//	size_t t_out_bytes_left;
//
//	t_in_bytes = (char *)p_input;
//	t_in_bytes_left = p_input_length;
//	t_out_bytes = (char *)p_output;
//	t_out_bytes_left = p_output_length;
//
//	iconv(t_converter, NULL, NULL, &t_out_bytes, &t_out_bytes_left);
//
//	if (iconv(t_converter, &t_in_bytes, &t_in_bytes_left, &t_out_bytes, &t_out_bytes_left) == (size_t)-1)
//	{
//		r_used = 4 * p_input_length;
//		return false;
//	}
//
//	r_used = p_output_length - t_out_bytes_left;
//
//	return true;
//}

////////////////////////////////////////////////////////////////////////////////
//
//  REFACTORED FROM GLOBALS.CPP
//

MCUIDC *MCCreateScreenDC(void)
{
	return new MCScreenDC;
}
