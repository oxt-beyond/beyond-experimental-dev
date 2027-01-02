script "ProjectBrowserClosed"
-- Copyright (C) 2027 OXT-Beyond contributors.
--
-- This file is part of OXT-Beyond.
--
-- OXT-Beyond is free software; you can redistribute it and/or modify it under
-- the terms of the GNU General Public License v3 as published by the Free
-- Software Foundation.
--
-- OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
-- WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
-- FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
-- details.
--
-- You should have received a copy of the GNU General Public License
-- along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.

-- A Project Browser that was open once keeps listening when it is closed. It
-- built its whole list anew for each object that got another name: a script
-- that named five hundred kept the IDE busy for more than a minute.

constant kStack = "OXT PB Closed"

local sSort

on TestSetup
   put oxtIDEGetPreference("pb_controlSort") into sSort
   oxtIDESetPBSortPreferences "pb_controlSort", "name", "ascending"
   create stack kStack
end TestSetup

on TestTeardown
   local tBrowser
   put oxtIDEPaletteToStackName("project browser") into tBrowser
   if tBrowser is not empty and there is a stack tBrowser then close stack tBrowser
   if there is a stack kStack then delete stack kStack
   oxtIDESetPreference "pb_controlSort", sSort
end TestTeardown

-- How many messages about names wait to be told
private function __NamesWaiting
   local tLine, tCount
   put 0 into tCount
   repeat for each line tLine in the pendingMessages
      if item 3 of tLine begins with "ideMessageSend" then add 1 to tCount
   end repeat
   return tCount
end __NamesWaiting

private function __IsListed pName
   local tBrowser, tRow, tUntil
   put oxtIDEPaletteToStackName("project browser") into tBrowser
   oxtIDEOpenPalette "project browser"
   wait 500 milliseconds with messages
   oxtIDEShowInProjectBrowser the long id of button pName of stack kStack
   put the milliseconds + 20000 into tUntil
   repeat until the milliseconds > tUntil
      wait 200 milliseconds with messages
      dispatch function "getVisibleRow" to card "list" of stack tBrowser with (the long id of button pName of stack kStack)
      put the result into tRow
      if tRow is a number and tRow > 0 then return true
   end repeat
   return false
end __IsListed

on TestNamesWhileClosed
   local i, tBrowser, tStart
   set the defaultStack to kStack
   lock messages
   repeat with i = 1 to 150
      create button ("old" && i)
   end repeat
   unlock messages
   TestAssert "the open one lists a button", __IsListed("old 7")
   put oxtIDEPaletteToStackName("project browser") into tBrowser
   close stack tBrowser
   wait 200 milliseconds with messages
   set the defaultStack to kStack
   put the milliseconds into tStart
   repeat with i = 1 to 150
      set the name of button ("old" && i) of stack kStack to "new" && i
   end repeat
   repeat until __NamesWaiting() is 0 or the milliseconds - tStart > 60000
      wait 50 milliseconds with messages
   end repeat
   put the milliseconds - tStart into tStart
   TestDiagnostic "150 names with the Project Browser closed:" && tStart && "ms"
   TestAssert "a closed one takes no time over names", tStart < 6000
   TestAssert "and lists the new names when it opens", __IsListed("new 7")
end TestNamesWhileClosed
