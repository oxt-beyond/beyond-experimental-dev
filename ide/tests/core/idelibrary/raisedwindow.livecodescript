script "IDECoreRaisedWindow"
/*
Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond, a fork of LiveCode Community.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */


-- OXT-Beyond: Xfce's window manager gives a window that the IDE raises the
-- keyboard too. There the IDE leaves a palette that shows where it is
-- (revIDERaisedWindowTakesKeyboard): the Tools palette and the Inspector took
-- the keyboard from each other for ever, and the IDE answered no click (0.2.9).
-- Which sessions are Xfce's, and that the answer can be corrected.
-- tests/lcs/menubar/raise-windows.livecodescript tests what the menu bar makes
-- of it, tools/ci/palette_keyboard_check.py the whole under Xfce's window
-- manager.

local sSession, sDesktop

on TestSetup
   put $DESKTOP_SESSION into sSession
   put $XDG_CURRENT_DESKTOP into sDesktop
end TestSetup

on TestTeardown
   put sSession into $DESKTOP_SESSION
   put sDesktop into $XDG_CURRENT_DESKTOP
   revIDESetRaisedWindowTakesKeyboard empty
end TestTeardown

on TestTheSessions
   TestAssert "Xfce", revIDEXfceSession("Linux", "XFCE", "xfce")
   TestAssert "Xubuntu", revIDEXfceSession("Linux", "XFCE", "xubuntu")
   TestAssert "Debian's Xfce, whose session has another name", \
         revIDEXfceSession("Linux", "XFCE", "lightdm-xsession")
   TestAssert "a distribution that names itself too", revIDEXfceSession("Linux", "zorin:XFCE", "zorin")
   TestAssert "only the session's name", revIDEXfceSession("Linux", empty, "xubuntu")
   TestAssert "only the session's name, Xfce's", revIDEXfceSession("Linux", empty, "xfce")
   TestAssert "not Ubuntu", not revIDEXfceSession("Linux", "ubuntu:GNOME", "ubuntu")
   TestAssert "not KDE", not revIDEXfceSession("Linux", "KDE", "plasma")
   TestAssert "not without a session", not revIDEXfceSession("Linux", empty, empty)
   TestAssert "not on Windows", not revIDEXfceSession("Win32", "XFCE", "xfce")
   TestAssert "not on macOS", not revIDEXfceSession("MacOS", "XFCE", "xfce")
end TestTheSessions

on TestTheAnswer
   put "XFCE" into $XDG_CURRENT_DESKTOP
   put "xfce" into $DESKTOP_SESSION
   revIDESetRaisedWindowTakesKeyboard empty
   TestAssert "in Xfce, on Linux", revIDERaisedWindowTakesKeyboard() is (the platform is "Linux")
   put "ubuntu:GNOME" into $XDG_CURRENT_DESKTOP
   put "ubuntu" into $DESKTOP_SESSION
   revIDESetRaisedWindowTakesKeyboard empty
   TestAssert "not in Ubuntu", revIDERaisedWindowTakesKeyboard() is false
   revIDESetRaisedWindowTakesKeyboard true
   TestAssert "until the menu bar has seen it", revIDERaisedWindowTakesKeyboard() is true
end TestTheAnswer
