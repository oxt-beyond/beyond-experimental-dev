script "TestMenubarDock"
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

-- Where the IDE's menu bar goes on a Mac with the Dock beside it
-- (oxtMenubarClearOfDock in
-- ide/Toolset/palettes/menubar/revmenubar.livecodescript, called by
-- mbWindowDecorations). The docked bar was put at the left of the
-- screen, so with the Dock on the left it sat under the Dock, where
-- LiveCode's own bar keeps clear of it (forum, bwmilby,
-- 0.2.8-experimental.2). These check that a bar in the Dock's strip comes
-- out of it on the left and on the right, and that every place that was
-- not under the Dock stays as it was.
--
-- The menu bar's script has syntax that compiles only in the IDE, so the
-- handler and its constant are compiled on their own, from its file, as
-- the script of a button.

local sLibrary

on TestSetup
   local tText, tStart, tEnd, tEndText
   put textDecode(url ("binfile:" & TestGetIDERepositoryPath() & \
         "/Toolset/palettes/menubar/revmenubar.livecodescript"), "UTF-8") into tText
   -- (a checkout on Windows ends its lines with CR LF)
   replace numToChar(13) & numToChar(10) with return in tText
   put offset(return & "constant kMenubarDockStripMax", tText) into tStart
   put "end oxtMenubarClearOfDock" into tEndText
   put offset(return & tEndText, tText, tStart) into tEnd
   if tStart is 0 or tEnd is 0 then
      throw "the Dock handler is not there"
   end if
   create stack "TestMenubarDockStack"
   set the defaultStack to "TestMenubarDockStack"
   create button "library"
   put the long id of button "library" into sLibrary
   set the script of sLibrary to char tStart + 1 to tStart + tEnd + length(tEndText) of tText
   TestAssert "the handler compiles", the result is empty
end TestSetup

on TestTeardown
   if there is a stack "TestMenubarDockStack" then delete stack "TestMenubarDockStack"
end TestTeardown

private function __Clear pLeft, pWidth, pWorkingRect
   dispatch function "oxtMenubarClearOfDock" to sLibrary with pLeft, pWidth, pWorkingRect
   return the result
end __Clear

--------------------------------------------------------------------------------

on TestDockOnTheLeft
   -- A 1512 x 982 screen, the menu bar 24 high, a Dock 70 wide on the left
   local tWorking
   put "70,24,1512,982" into tWorking
   TestAssert "a bar docked at the left edge goes to the right of the Dock", \
         __Clear(0, 900, tWorking) is 70
   TestAssert "one partly under the Dock as well", __Clear(40, 900, tWorking) is 70
   TestAssert "one already clear of it stays", __Clear(70, 900, tWorking) is 70
   TestAssert "and one further right", __Clear(300, 900, tWorking) is 300
end TestDockOnTheLeft

on TestDockOnTheRight
   local tWorking
   put "0,24,1442,982" into tWorking
   TestAssert "a bar at the left stays", __Clear(0, 900, tWorking) is 0
   TestAssert "a bar whose right is under the Dock moves left until it clears", \
         __Clear(600, 900, tWorking) is 542
   TestAssert "a bar wider than the working area stays at its left", \
         __Clear(100, 2000, tWorking) is 100
end TestDockOnTheRight

on TestDockAtTheBottomOrHidden
   -- The working screenRect's left and right are the screen's: as before
   TestAssert "the Dock at the bottom", __Clear(0, 900, "0,24,1512,912") is 0
   TestAssert "the Dock hidden", __Clear(0, 900, "0,24,1512,982") is 0
   TestAssert "a place a user chose", __Clear(250, 900, "0,24,1512,912") is 250
end TestDockAtTheBottomOrHidden

on TestOtherScreens
   -- A screen left of the main one has negative coordinates
   TestAssert "a Dock on the left of a screen to the left", \
         __Clear(-1920, 900, "-1850,0,0,1080") is -1850
   TestAssert "a place further off than a Dock could be stays", \
         __Clear(-1920, 900, "0,24,1512,982") is -1920
end TestOtherScreens

on TestNoWorkingRect
   TestAssert "no working screenRect", __Clear(0, 900, empty) is 0
   TestAssert "not a rect", __Clear(0, 900, "70,24") is 0
   TestAssert "an empty rect", __Clear(0, 900, "0,0,0,0") is 0
   TestAssert "no left", __Clear(empty, 900, "70,24,1512,982") is empty
end TestNoWorkingRect
