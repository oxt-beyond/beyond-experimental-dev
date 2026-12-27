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

// The window of the backdrop on macOS, and how it stays behind all others of the program

#include <Cocoa/Cocoa.h>
#include <QuartzCore/QuartzCore.h>

#include "prefix.h"

#include "globdefs.h"

#include "platform.h"
#include "platform-internal.h"

#include "mac-internal.h"

////////////////////////////////////////////////////////////////////////////////

static MCPlatformWindowRef s_backdrop_window = nil;

void MCMacPlatformSyncBackdrop(void)
{
    if (s_backdrop_window == nil)
        return;
    
    NSWindow *t_backdrop;
    t_backdrop = ((MCMacPlatformWindow *)s_backdrop_window) -> GetHandle();

    // Use a CATransaction to batch all window-order changes into a single
    // composited frame with no animation.  NSDisableScreenUpdates /
    // NSEnableScreenUpdates were the historic approach but are deprecated
    // since macOS 14 and are now effectively no-ops, causing a visible
    // flash when the backdrop was ordered out and back in.
    [CATransaction begin];
    [CATransaction setDisableActions: YES];

    // Loop from front to back over our own windows and preserve their
    // relative order, then slot the backdrop in below all of them.
    // We no longer call orderOut: first — repositioning via
    // orderWindow:relativeTo: is sufficient and avoids the flicker caused
    // by the backdrop briefly disappearing from the screen.
    NSInteger t_window_above_id;
    t_window_above_id = -1;
    for(NSNumber *t_window_id in [NSWindow windowNumbersWithOptions: 0])
    {
        NSWindow *t_window;
        t_window = [NSApp windowWithWindowNumber: [t_window_id longValue]];

        // Skip windows belonging to other applications — [NSApp windowWithWindowNumber:]
        // returns nil for foreign windows.  Passing a foreign window ID to
        // orderWindow:relativeTo: activates that foreign app, which is what caused
        // other apps' windows to come to the foreground when Background mode was toggled.
        if (t_window == nil)
            continue;

        if (t_window == t_backdrop)
            continue;

        if (t_window_above_id != -1)
            [t_window orderWindow: NSWindowBelow relativeTo: t_window_above_id];

        t_window_above_id = [t_window_id longValue];
    }

    // Place the backdrop below the lowest own-app window, or send it to the
    // back entirely if no own windows are currently on screen.
    if (t_window_above_id != -1)
        [t_backdrop orderWindow: NSWindowBelow relativeTo: t_window_above_id];
    else
        [t_backdrop orderBack: nil];

    [CATransaction commit];
}

// Whether one of our windows at the backdrop's level is behind it: the
// backdrop belongs behind them all
static bool MCMacPlatformIsBackdropRaised(NSWindow *p_backdrop)
{
    bool t_seen;
    t_seen = false;
    for(NSNumber *t_window_id in [NSWindow windowNumbersWithOptions: 0])
    {
        NSWindow *t_window;
        t_window = [NSApp windowWithWindowNumber: [t_window_id longValue]];
        if (t_window == nil)
            continue;

        if (t_window == p_backdrop)
            t_seen = true;
        else if (t_seen && [t_window level] >= [p_backdrop level])
            return true;
    }
    return false;
}

// The window server raises a window that is clicked AFTER the click, and
// whatever the app did with it (seen on macOS 14, 15 and 26), even when the
// click only closed a menu, so the sync in acceptsFirstMouse: runs too early:
// a click on the backdrop brought it in front of all our windows but the
// floating ones, and they seemed gone (the forum's report on
// 0.2.7-rc.6.4 of an IDE that froze after a menu and a click on the
// backdrop). A window the backdrop covers changes its occlusion state, which
// calls this; a mouse up on the backdrop calls it too, shortly after
// (MCMacPlatformBackdropMouseReleased), for windows that were covered already.
void MCMacPlatformSyncBackdropIfRaised(void)
{
    if (s_backdrop_window == nil)
        return;

    NSWindow *t_backdrop;
    t_backdrop = ((MCMacPlatformWindow *)s_backdrop_window) -> GetHandle();
    if (MCMacPlatformIsBackdropRaised(t_backdrop))
        MCMacPlatformSyncBackdrop();
}

// Called on a mouse up in a window, before the engine handles it: when the
// window is the backdrop, look again once the window server has raised it
// (in the tests it had, at the latest, 5ms after the mouse up), for our
// windows that another app's covered already: they change no occlusion
// state when it does.
void MCMacPlatformBackdropMouseReleased(MCPlatformWindowRef p_window)
{
    if (p_window == nil || p_window != s_backdrop_window)
        return;

    for(NSNumber *t_delay in @[@0.0, @0.1, @0.3])
        [(MCApplicationDelegate *)[NSApp delegate] performSelector: @selector(syncBackdropIfRaised) withObject: nil afterDelay: [t_delay doubleValue]];
}

// With the backdrop showing, the app is one layer: activating it by a click
// on any of its windows (a stack, a palette, the IDE's menu bar stack) brings
// all of its windows and the backdrop in front of other apps' windows, as
// the Dock and Command-Tab do. macOS raises only the clicked window (the
// forum's report on 0.2.8-dp.4 and experimental.4, bwmilby, macOS on Apple
// silicon: the backdrop stayed behind other apps' windows until the Dock
// icon or Command-Tab, a click on a stack brought only it and the palettes,
// a click on a palette only the palettes). Called as the app becomes
// active. The backdrop is ordered front first, then our other windows
// from back to front, which keeps their order among themselves and puts the
// backdrop behind them all; the window the click raises stays in front.
// Only the engine's own windows are ordered (not sheets or other child
// windows, which move with their parents, nor AppKit's panels); only those
// on the screen are listed, so a hidden stack stays hidden. Without a
// backdrop, or with it hidden, nothing changes.
void MCMacPlatformRaiseWindowsWithBackdrop(void)
{
    if (s_backdrop_window == nil)
        return;

    NSWindow *t_backdrop;
    t_backdrop = ((MCMacPlatformWindow *)s_backdrop_window) -> GetHandle();
    if (t_backdrop == nil || ![t_backdrop isVisible])
        return;

    [CATransaction begin];
    [CATransaction setDisableActions: YES];

    [t_backdrop orderFront: nil];

    for(NSNumber *t_window_id in [[NSWindow windowNumbersWithOptions: 0] reverseObjectEnumerator])
    {
        NSWindow *t_window;
        t_window = [NSApp windowWithWindowNumber: [t_window_id longValue]];
        if (t_window == nil || t_window == t_backdrop)
            continue;

        if (![t_window isKindOfClass: [com_runrev_livecode_MCWindow class]] &&
            ![t_window isKindOfClass: [com_runrev_livecode_MCPanel class]])
            continue;

        if ([t_window parentWindow] != nil || [t_window isSheet] || [t_window isMiniaturized])
            continue;

        [t_window orderFront: nil];
    }

    [CATransaction commit];
}

void MCPlatformConfigureBackdrop(MCPlatformWindowRef p_backdrop_window)
{
	if (s_backdrop_window != nil)
	{
        // Restore key-eligibility on the outgoing backdrop window so it
        // behaves normally if it is ever repurposed.
        NSWindow *t_old = ((MCMacPlatformWindow *)s_backdrop_window) -> GetHandle();
        [t_old setCanBecomeKeyWindow: YES];

		MCPlatformReleaseWindow(s_backdrop_window);
		s_backdrop_window = nil;
	}

	s_backdrop_window = p_backdrop_window;

	if (s_backdrop_window != nil)
    {
		MCPlatformRetainWindow(s_backdrop_window);

        // The backdrop must never become the key window — if it does, menu
        // actions route through its responder chain and find no handler,
        // so menu items like "New Stack" silently do nothing.
        // This must be set before MCPlatformShowWindow is called so that
        // makeKeyAndOrderFront: brings the window to front without making it key.
        NSWindow *t_new = ((MCMacPlatformWindow *)s_backdrop_window) -> GetHandle();
        [t_new setCanBecomeKeyWindow: NO];
    }

	MCMacPlatformSyncBackdrop();
}
