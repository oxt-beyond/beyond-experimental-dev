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

-- The text that the button had is told too, as after a click. (No line of a combo box is hilited at first, so the
-- first key comes to the first line)
on TestPickedWithTheReturnKey
   local tStyle, tPicked
   set the defaultStack to "RealMenus"
   repeat for each item tStyle in "option,comboBox"
      MakeMenu "o", tStyle, "20,20,140,45", "one" & return & "two" & return & "three" & return & "four"
      set the menuHistory of button "o" to 1
      get WhatWasSaid()
      UseMouse Opened("130,32") & "wait 300; key Down; key Down; key Down; key Return; wait 50"
      if tStyle is "option" then put "four 4" into tPicked
      else put "three 3" into tPicked
      TestAssertIs tStyle, WhatWasSaid(), "mouseDown 1 o, menuPick" && word 1 of tPicked && "one o, mouseUp 1 o"
      TestAssertIs "it is the button's then", the label of button "o" && the menuHistory of button "o", tPicked
      delete button "o"
   end repeat
end TestPickedWithTheReturnKey

-- A list that the mouse has opened has no keys at first. The first one goes on from the line that is hilited
on TestTheFirstKeyAfterAClick
   local tCase
   set the defaultStack to "RealMenus"
   repeat for each item tCase in "Up two,Down four"
      MakeMenu "o", "option", "20,20,140,45", "one" & return & "two" & return & "three" & return & "four"
      set the menuHistory of button "o" to 3
      get WhatWasSaid()
      UseMouse Opened("130,32") & "wait 300; key" && word 1 of tCase & "; key Return; wait 50"
      TestAssertIs word 1 of tCase, the label of button "o", word 2 of tCase
      delete button "o"
   end repeat
end TestTheFirstKeyAfterAClick

-- The keys open a menu wherever the mouse is. With it outside of the windows they did not
on TestOpenedWithTheMouseElsewhere
   local tWhere, tName
   set the defaultStack to "RealMenus"
   MakeMenu "o", "option", "20,120,140,145", "one" & return & "two" & return & "three"
   MakeMenu "File", "pulldown", "20,20,80,45", "New" & return & "Open"
   MakeMenu "Edit", "pulldown", "80,20,140,45", "Undo" & return & "Cut" & return & "Copy"
   repeat for each item tName in "o,File,Edit"
      set the traversalOn of button tName to true
   end repeat
   repeat for each item tWhere in "in the window,outside"
      if tWhere is "outside" then put "move 700 700; wait 50" into tName
      else put Over("350,280") & "; wait 50" into tName
      UseMouse tName

      set the menuHistory of button "o" to 1
      focus on button "o"
      get WhatWasSaid()
      UseMouse "key space; wait 80; key Down; key Return; wait 50"
      TestAssertIs tWhere & ", an option menu", WhatWasSaid(), "menuPick two one o, mouseUp 1 o"

      -- (the last item is picked, which is the one that the key goes up to from the first and from none)
      focus on button "File"
      UseMouse "key Down; wait 80; key Up; key Return; wait 50"
      TestAssertIs tWhere & ", a pulldown menu", WhatWasSaid(), "menuPick Open File, mouseUp 1 File"

      focus on button "File"
      UseMouse "key Down; wait 80; key Right; wait 80; key Up; key Return; wait 50"
      TestAssertIs tWhere & ", the menu beside it", WhatWasSaid(), "mouseDown 1 Edit, menuPick Copy Edit, mouseUp 1 Edit"
   end repeat
end TestOpenedWithTheMouseElsewhere

-- The press of a "drag" opens one only while the mouse is in a window: nothing would close it again
on TestADragOfAScriptWithTheMouseElsewhere
   local tWhere
   set the defaultStack to "RealMenus"
   MakeMenu "o", "option", "20,120,140,145", "one" & return & "two" & return & "three"
   repeat for each item tWhere in "outside,in the window"
      if tWhere is "outside" then UseMouse "move 700 700; wait 50"
      else UseMouse Over("350,280") & "; wait 50"
      drag from the loc of button "o" to 130,135
      if tWhere is "outside" then
         TestAssertIs tWhere, the menuObject, empty
      else
         TestAssertIs tWhere, the menuObject, the name of button "o"
         type numToChar(27)
      end if
   end repeat
   delete button "o"
end TestADragOfAScriptWithTheMouseElsewhere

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
