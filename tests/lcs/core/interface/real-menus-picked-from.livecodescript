script "CoreInterfaceMenusPickedFrom"
/*
Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

/*
The menus of buttons, opened and picked from with a mouse and a keyboard of the screen.
*/

local sLibrary

on TestSetup
   local tProblem
   TestSkipIfNot "ui"
   TestSkipIfNot "platform", "Linux"
   put the effective filename of me into sLibrary
   set the itemDelimiter to slash
   put "_keys-and-mouse.livecodescript" into item -1 of sLibrary
   start using stack sLibrary
   put KeysAndMouseStart() into tProblem
   if tProblem is not empty then
      throw "there is no mouse:" && tProblem
   end if
   create stack "RealMenus"
   set the defaultStack to "RealMenus"
   set the rect of stack "RealMenus" to 100,100,500,400
   wait 50 milliseconds with messages
   KeysAndMouse "move 110 110; focus" && the windowId of stack "RealMenus"
   get WhatWasSaid()
   -- (so that no click counts as the second half of the last one)
   set the doubleClickInterval to 40
end TestSetup

on TestTeardown
   if there is a stack sLibrary then
      KeysAndMouseStop
   end if
   choose browse tool
   set the doubleClickInterval to 500
   if there is a stack "RealMenus" then
      delete stack "RealMenus"
   end if
   if there is a stack sLibrary then
      stop using stack sLibrary
      delete stack sLibrary
   end if
end TestTeardown

-- (each step is given the time in which the menu follows: a click that is over sooner than a
-- quarter of a second leaves it open)
private command UseMouse pWhat
   KeysAndMouse pWhat
   TestAssertIs "done:" && pWhat, the result, empty
   set the defaultStack to "RealMenus"
end UseMouse


-- the mouse goes to a place of the card
private function Over pLoc
   return "move" && PlaceOnTheScreen(pLoc)
end Over

-- a click there, with a menu as the answer to it
private function Opened pLoc
   return Over("300,300") & ";" && Over(pLoc) & "; down 1; up 1; wait 50; "
end Opened

private command MakeMenu pName, pStyle, pRect, pText
   create button pName
   set the style of button pName to "menu"
   set the menuMode of button pName to pStyle
   set the rect of button pName to pRect
   set the text of button pName to pText
   set the script of button pName to ScriptThatSays("menuPick,mouseDown,mouseUp,mouseRelease")
   get WhatWasSaid()
end MakeMenu

-- (the first of the keys only takes the list, whose line is hilited then)
on TestPickedWithTheReturnKey
   local tStyle
   set the defaultStack to "RealMenus"
   repeat for each item tStyle in "option,comboBox"
      MakeMenu "o", tStyle, "20,20,140,45", "one" & return & "two" & return & "three" & return & "four"
      set the menuHistory of button "o" to 1
      get WhatWasSaid()
      UseMouse Opened("130,32") & "wait 300; key Down; key Down; key Down; key Return; wait 50"
      TestAssertIs tStyle, WhatWasSaid(), "mouseDown 1 o, menuPick three o, mouseUp 1 o"
      TestAssertIs "it is the button's then", the label of button "o" && the menuHistory of button "o", "three 3"
      delete button "o"
   end repeat
end TestPickedWithTheReturnKey

on TestClickAfterAnotherMenu
   set the defaultStack to "RealMenus"
   MakeMenu "File", "pulldown", "20,20,80,45", "New" & return & "Open"
   MakeMenu "Edit", "pulldown", "80,20,140,45", "Undo" & return & "Cut" & return & "Copy"
   -- open with a click, then from the one to the other, and pick
   UseMouse Opened("50,32") & "wait 300;" && Over("110,32") & "; wait 50;" && Over("110,60") & "; wait 20; down 1; up 1; wait 50"
   TestAssertIs "picked from the second", WhatWasSaid(), "mouseDown 1 File, mouseDown 1 Edit, menuPick Undo Edit Edit, mouseUp 1 Edit"
   UseMouse Opened("50,32") & "wait 300;" && Over("50,60") & "; wait 20; down 1; up 1; wait 50"
   TestAssertIs "the first stays open when it is clicked again", WhatWasSaid(), "mouseDown 1 File, menuPick New File File, mouseUp 1 File"
end TestClickAfterAnotherMenu
