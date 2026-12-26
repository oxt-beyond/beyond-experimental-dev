script "CoreRecentStacks"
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

-- OXT-Beyond: the window of recent stacks (File > Browse Recent Files...)
-- draws itself with no recent stack too. The field that its pictures stand
-- in is made together with the first picture, and the script went on to size
-- it all the same: an error that nobody saw, with a group left on the card.

local sWindow, sRecent, sTool

on TestSetup
   put revIDEGetPreference("cRecentStackPaths") into sRecent
   put the tool into sTool
   -- the window is a substack of the preferences' stack file
   get the short name of stack "revPreferencesGUI"
   put the long id of card 1 of stack "RecentStacksAsGallery" into sWindow
end TestSetup

on TestTeardown
   send "closeCard" to sWindow
   lock messages
   close stack "RecentStacksAsGallery"
   unlock messages
   revIDESetPreference "cRecentStackPaths", sRecent
   choose sTool
end TestTeardown

-- Draws the window for the recent stacks pPaths; the script error, or empty
private function __Draw pPaths
   local tError
   revIDESetPreference "cRecentStackPaths", pPaths
   lock messages
   open stack "RecentStacksAsGallery"
   unlock messages
   set the icon of button "Refresh" of sWindow to 0
   try
      send "openCard" to sWindow
   catch tError
      return tError
   end try
   return empty
end __Draw

private command __IsDrawn pWhat, pError
   TestAssert "no script error:" && pWhat, pError is empty
   if pError is not empty then TestDiagnostic line 1 to 3 of pError
   TestAssert "the refresh button has its picture:" && pWhat, the icon of button "Refresh" of sWindow is not 0
   TestAssert "nothing is left of the drawing:" && pWhat, there is not a group "mainGroup" of sWindow
end __IsDrawn

on TestNoRecentStack
   __IsDrawn "no recent stack", __Draw(empty)
   TestAssert "there is no picture", there is not a field "scroller" of sWindow
end TestNoRecentStack

on TestARecentStack
   __IsDrawn "one recent stack", __Draw("/no such folder/Once.oxtstack")
   TestAssert "there is one picture", the number of chars of field "scroller" of sWindow is 1
   TestAssert "its field has room for two rows", the height of field "scroller" of sWindow is 480
end TestARecentStack
