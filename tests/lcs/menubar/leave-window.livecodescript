script "TestMenubarLeavingTheWindow"
/*
Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

-- Where the IDE's menu bar docks when "Show the menu bar in a window" is
-- turned off (oxtMenubarTopWithoutTitleBar in
-- ide/Toolset/palettes/menubar/revmenubar.livecodescript, called by
-- mbWindowDecorations). On Ubuntu the windowed bar's contents began 69
-- down (the panel's 32 and the title bar's 37), more than the 60 that
-- docks a bar, so it stayed there, and that became the Y adjustment of
-- every start after (forum, bwmilby, 0.2.9). The bar now docks from where
-- its window began.
--
-- The menu bar's script has syntax that compiles only in the IDE, so the
-- function is compiled on its own, from its file, as the script of a
-- button.

local sLibrary

on TestSetup
   local tText, tStart, tEnd, tEndText
   put textDecode(url ("binfile:" & TestGetIDERepositoryPath() & \
         "/Toolset/palettes/menubar/revmenubar.livecodescript"), "UTF-8") into tText
   -- (a checkout on Windows ends its lines with CR LF)
   replace numToChar(13) & numToChar(10) with return in tText
   put offset(return & "function oxtMenubarTopWithoutTitleBar", tText) into tStart
   put "end oxtMenubarTopWithoutTitleBar" into tEndText
   put offset(return & tEndText, tText, tStart) into tEnd
   if tStart is 0 or tEnd is 0 then
      throw "the function is not there"
   end if
   create stack "TestMenubarLeaveWindowStack"
   set the defaultStack to "TestMenubarLeaveWindowStack"
   create button "library"
   put the long id of button "library" into sLibrary
   set the script of sLibrary to char tStart + 1 to tStart + tEnd + length(tEndText) of tText
   TestAssert "the function compiles", the result is empty
end TestSetup

on TestTeardown
   if there is a stack "TestMenubarLeaveWindowStack" then delete stack "TestMenubarLeaveWindowStack"
end TestTeardown

private function __Top pTop, pFrameTop
   dispatch function "oxtMenubarTopWithoutTitleBar" to sLibrary with pTop, pFrameTop
   return the result
end __Top

on TestUbuntu
   TestAssert "the window began at the panel's bottom", __Top(69, 32) is 32
end TestUbuntu

on TestOtherTitleBars
   TestAssert "Windows' title bar", __Top(42, 11) is 11
   TestAssert "a Mac's title bar under its menu bar", __Top(52, 24) is 24
   TestAssert "a bar placed lower down", __Top(300, 272) is 272
end TestOtherTitleBars

on TestNoTitleBar
   TestAssert "a frame at the contents' top", __Top(69, 69) is 69
   TestAssert "a docked bar", __Top(0, 0) is 0
end TestNoTitleBar

on TestNotThisWindowsFrame
   TestAssert "a frame below the contents", __Top(69, 80) is 69
   TestAssert "a frame 100 or more above", __Top(200, 100) is 200
   TestAssert "no frame top", __Top(69, empty) is 69
   TestAssert "no top", __Top(empty, 32) is empty
   TestAssert "not a number", __Top(69, "x") is 69
end TestNotThisWindowsFrame
