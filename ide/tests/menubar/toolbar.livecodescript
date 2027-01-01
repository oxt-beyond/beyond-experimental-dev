script "MenubarToolbar"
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

-- The toolbar stays as it is when the menu bar opens, whatever is changed in
-- Preferences. It got gaps where buttons are hidden, and the green button that
-- is beyond its end was in the window.

constant kBar = "revMenuBar"
constant kPrefs = "cToolbarText,cToolbarIcons,cToolBarFontSize,revMenubar_look,cMakeRevMenuBarDraggable"

constant kSettings = "revPreferencesSettings"

local sWas, sCantModify

on TestSetup
   local tPref
   repeat for each item tPref in kPrefs
      put oxtIDEGetPreference(tPref) into sWas[tPref]
   end repeat
   put the cantModify of stack kBar into sCantModify
   oxtIDESetPreference "cToolbarText", true
   oxtIDESetPreference "cToolbarIcons", true
   wait 200 milliseconds with messages
end TestSetup

on TestTeardown
   local tPref
   repeat for each item tPref in kPrefs
      oxtIDESetPreference tPref, sWas[tPref]
   end repeat
   wait 200 milliseconds with messages
   set the cantModify of stack kBar to sCantModify
end TestTeardown

-- What is wrong with the toolbar: empty when nothing is
private function __Wrong
   local i, tObject, tLefts, tLine, tRight, tWrong, tWidth
   put the width of stack kBar into tWidth
   repeat with i = 1 to the number of controls of group "toolbar" of stack kBar
      put the long id of control i of group "toolbar" of stack kBar into tObject
      if not the visible of tObject then next repeat
      if the left of tObject >= tWidth then next repeat
      put the left of tObject & tab & the right of tObject & tab & the short name of tObject & return after tLefts
   end repeat
   sort lines of tLefts numeric by word 1 of each
   set the itemDelimiter to tab
   put item 2 of line 1 of tLefts into tRight
   repeat for each line tLine in tLefts
      if item 1 of tLine - tRight > 30 then
         put "a gap of" && item 1 of tLine - tRight && "before" && item 3 of tLine & return after tWrong
      end if
      put max(tRight, item 2 of tLine) into tRight
   end repeat
   if tRight > tWidth then put "the last button is cut off" & return after tWrong
   if tWidth - tRight > 30 then put "the window goes on for" && tWidth - tRight & return after tWrong
   if the visible of group "upgrade" of stack kBar and the left of group "upgrade" of stack kBar < tWidth then
      put "the green button is in the window" & return after tWrong
   end if
   if item 3 of line -1 of tLefts is not "Sample Stacks" then put "the last one is" && item 3 of line -1 of tLefts & return after tWrong
   return tWrong
end __Wrong

private command __AssertRight pWhat
   local tWrong
   wait 200 milliseconds with messages
   put __Wrong() into tWrong
   TestAssert pWhat, tWrong is empty
   if tWrong is not empty then TestDiagnostic tWrong
end __AssertRight

on TestTheToolbarInPreferences
   __AssertRight "with both"
   oxtIDESetPreference "cToolbarText", false
   __AssertRight "without words"
   oxtIDESetPreference "cToolbarText", true
   __AssertRight "with words again"
   oxtIDESetPreference "cToolbarIcons", false
   __AssertRight "without icons"
   oxtIDESetPreference "cToolbarIcons", true
   __AssertRight "with icons again"
   oxtIDESetPreference "cToolBarFontSize", 12
   __AssertRight "with larger words"
end TestTheToolbarInPreferences

on TestTheToolbarInTheViewMenu
   dispatch "oxtMenubarViewMenuPick" to stack kBar with "Toolbar Text"
   __AssertRight "without words"
   dispatch "oxtMenubarViewMenuPick" to stack kBar with "Toolbar Text"
   __AssertRight "with words again"
   dispatch "oxtMenubarViewMenuPick" to stack kBar with "Refresh Toolbar"
   __AssertRight "refreshed"
end TestTheToolbarInTheViewMenu

on TestTheModernAndTheClassicLook
   oxtIDESetPreference "revMenubar_look", "modern"
   __AssertRight "modern"
   oxtIDESetPreference "revMenubar_look", "classic"
   __AssertRight "classic"
   oxtIDESetPreference "revMenubar_look", "modern"
   __AssertRight "modern again"
   dispatch "oxtMenubarViewMenuPick" to stack kBar with "Modern Toolbar"
   __AssertRight "classic in the View menu"
   dispatch "oxtMenubarViewMenuPick" to stack kBar with "Modern Toolbar"
   __AssertRight "modern in the View menu"
end TestTheModernAndTheClassicLook

-- The same with the switches that the Preferences window has for it
on TestThePreferencesWindowsSettings
   local tWhat
   __AssertRight "before"
   repeat for each item tWhat in "menubarLook=classic,menubarLook=modern,toolbarIcons=false,toolbarIcons=true,toolbarText=false,toolbarText=true,menubarDrag=true,menubarDrag=false,menubarLook=classic,toolbarText=false,menubarLook=modern,toolbarText=true"
      set the itemDelimiter to "="
      dispatch function "psSet" to stack kSettings with item 1 of tWhat, item 2 of tWhat
      TestAssert "set" && tWhat, the result is empty
      set the itemDelimiter to comma
      __AssertRight tWhat
   end repeat
end TestThePreferencesWindowsSettings
