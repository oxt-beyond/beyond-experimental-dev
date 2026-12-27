script "InspectorStackStyle"
/*
Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond, a fork of LiveCode Community.

LiveCode is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

LiveCode is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with LiveCode.  If not see <http://www.gnu.org/licenses/>.  */

-- OXT-Beyond: the Style menu of a stack in the Inspector has choices, and a
-- choice sets the stack's style. The menu was empty: its choices stood in
-- the wrong column of the stack's property definitions, where they were the
-- style that "Reset to default" sets (0.2.10 and LiveCode Community 9.6.3).

constant kStack = "TestInspectorStackStyle"
constant kStyles = "toplevel,modeless,palette"

on TestSetup
   create stack kStack
   set the rect of stack kStack to 60,60,360,260
   go stack kStack
end TestSetup

on TestTeardown
   __CloseInspectors
   choose browse tool
   if kStack is among the lines of the mainStacks then
      revIDESetUnedited kStack
      delete stack kStack
   end if
end TestTeardown

private command __CloseInspectors
   local tStack
   repeat for each line tStack in the openStacks
      if tStack begins with "revPropertyInspector" then
         set the cLocked of stack tStack to false
         close stack tStack
      end if
   end repeat
end __CloseInspectors

-- The Style row of the Inspector open on the stack, or empty
private function __StyleRow
   local tStack, i, tName
   __CloseInspectors
   choose pointer tool
   revIDESelectObjects the long id of stack kStack
   wait 200 milliseconds with messages
   revIDEInspectObjects the long id of stack kStack
   wait 500 milliseconds with messages
   repeat for each line tStack in the openStacks
      if tStack begins with "revPropertyInspector" then
         dispatch "inspectorSectionChanged" to stack tStack with "Basic"
         wait 500 milliseconds with messages
         repeat with i = 1 to the number of groups of stack tStack
            put empty into tName
            try
               put the editorProperty["property_name"] of group i of stack tStack into tName
            end try
            if tName is "style" then return the long id of group i of stack tStack
         end repeat
      end if
   end repeat
   return empty
end __StyleRow

-- pStyle chosen in the row's menu: a click on a line of an option menu
-- makes it the menu's label and sends menuPick
private command __Choose pRow, pStyle
   local tMenu
   put the long id of button "pulldown" of pRow into tMenu
   set the label of tMenu to pStyle
   dispatch "menuPick" to tMenu with pStyle
   wait 500 milliseconds with messages
end __Choose

on TestTheMenuHasItsChoices
   local tRow
   put __StyleRow() into tRow
   TestAssert "the Inspector shows a stack's style", tRow is not empty
   if tRow is empty then exit TestTheMenuHasItsChoices
   TestDiagnostic "the menu:" && replaceText(the text of button "pulldown" of tRow, return, ",")
   TestAssert "the menu offers toplevel, modeless and palette", \
         the text of button "pulldown" of tRow is replaceText(kStyles, comma, return)
   TestAssert "it shows the style that the stack has", the label of button "pulldown" of tRow is "toplevel"
end TestTheMenuHasItsChoices

-- Each choice sets the style, as a script does, and the row stays, so the
-- same menu brings it back. (With a screen the window of a stack that is
-- open turns at once; these tests have none, so its mode stays as it is)
on TestAChoiceSetsTheStyle
   local tRow, tStyle
   put __StyleRow() into tRow
   if tRow is empty then
      TestAssert "the Inspector shows a stack's style", false
      exit TestAChoiceSetsTheStyle
   end if
   repeat for each item tStyle in "palette,toplevel,modeless,toplevel"
      __Choose tRow, tStyle
      TestDiagnostic tStyle & ": the style" && the style of stack kStack & ", the menu shows" && \
            the label of button "pulldown" of tRow
      TestAssert "choosing" && tStyle && "sets the style", the style of stack kStack is tStyle
      TestAssert "and the menu shows" && tStyle, the label of button "pulldown" of tRow is tStyle
   end repeat
end TestAChoiceSetsTheStyle

-- "Reset to default" of the row's own menu (a right click on the row) makes
-- it a toplevel stack; the default was the list of all styles
on TestResetToDefault
   local tRow
   set the style of stack kStack to "palette"
   put __StyleRow() into tRow
   if tRow is empty then
      TestAssert "the Inspector shows a stack's style", false
      exit TestResetToDefault
   end if
   TestAssert "the menu shows the style of a palette", the label of button "pulldown" of tRow is "palette"
   TestDiagnostic "the default is" && quote & the editorDefault of tRow & quote
   TestAssert "a stack's default style is toplevel", the editorDefault of tRow is "toplevel"
   dispatch "menuPick" to tRow with "Reset to default"
   wait 500 milliseconds with messages
   TestDiagnostic "after a reset: the style" && the style of stack kStack
   TestAssert "Reset to default makes it toplevel", the style of stack kStack is "toplevel"
end TestResetToDefault
