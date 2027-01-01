script "CoreInterfaceRealMenus"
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
   set the rect of stack "RealMenus" to 100,100,700,600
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

on TestOptionMenus
   set the defaultStack to "RealMenus"
   MakeMenu "o", "option", "20,20,140,45", "one" & return & "two" & return & "three" & return & "four"
   set the menuHistory of button "o" to 1
   UseMouse Over("80,32") & "; down 1; wait 50;" && Over("80,60") & "; wait 300;" && Over("80,70") & "; wait 20; up 1; wait 50"
   TestAssertIs "dragged to one and let go", WhatWasSaid(), "mouseDown 1 o, menuPick two one o, mouseUp 1 o"
   TestAssertIs "it is the button's then", the label of button "o" && the menuHistory of button "o", "two 2"
   UseMouse Opened("80,32") & "wait 300;" && Over("80,90") & "; wait 20; down 1; up 1; wait 50"
   TestAssertIs "with two clicks", WhatWasSaid(), "mouseDown 1 o, menuPick three two o, mouseUp 1 o"
   UseMouse Opened("80,32") & "key Escape; wait 50"
   TestAssertIs "escape", WhatWasSaid(), "mouseDown 1 o"
   UseMouse Opened("80,32") & "wait 300;" && Over("300,300") & "; down 1; up 1; wait 50"
   TestAssertIs "beside it", WhatWasSaid(), "mouseDown 1 o, mouseRelease 1 o"
   UseMouse Opened("80,32") & "key Up; key Home; key End; key Down; key Left; key a; key Escape; wait 50"
   TestAssertIs "keys alone pick nothing", WhatWasSaid(), "mouseDown 1 o"
   UseMouse Over("80,32") & "; down 5; up 5; wait 20"
   TestAssertIs "nor does a wheel", WhatWasSaid(), empty
   TestAssertIs "it is the same for all that", the label of button "o" && the menuHistory of button "o", "three 3"
end TestOptionMenus

on TestPulldownMenus
   set the defaultStack to "RealMenus"
   MakeMenu "File", "pulldown", "20,20,80,45", "Recent" & return & tab & "a" & return & tab & "More" & return & tab & tab & "c" & return & \
         "New" & return & "Open/O" & return & "-" & return & "(Close" & return & "!cMarked" & return & "&Quit"
   MakeMenu "Edit", "pulldown", "80,20,140,45", "Undo" & return & "Cut" & return & "Copy"
   MakeMenu "View", "pulldown", "140,20,200,45", "Big" & return & "Small"
   group button "File" and button "Edit" and button "View"
   set the name of the last group to "bar"
   UseMouse Over("50,32") & "; down 1; wait 50;" && Over("110,32") & "; wait 50;" && Over("170,32") & "; wait 50;" && \
         Over("170,60") & "; wait 50; up 1; wait 50"
   TestAssertIs "from one to the next", WhatWasSaid(), \
         "mouseDown 1 File, mouseDown 1 Edit, mouseDown 1 View, menuPick Big View View, mouseUp 1 View"
   UseMouse Opened("50,32") & "key Left; wait 50; key Left; wait 50; key Right; wait 50; key Right; wait 50; key Left; wait 50; " & \
         "key Down; key Return; wait 50"
   TestAssertIs "with the arrows, and round", WhatWasSaid(), \
         "mouseDown 1 File, mouseDown 1 View, mouseDown 1 Edit, mouseDown 1 View, mouseDown 1 File, mouseDown 1 View, " & \
         "menuPick Small View, mouseUp 1 View"
   UseMouse Over("50,32") & "; down 1;" && Over("50,58") & "; wait 300;" && Over("100,58") & "; wait 300;" && Over("190,58") & "; wait 20;" && \
         Over("190,80") & "; wait 300;" && Over("265,80") & "; wait 50; up 1; wait 50"
   TestAssertIs "menus in menus", WhatWasSaid(), "mouseDown 1 File, menuPick Recent|More|c File"
   UseMouse Opened("50,32") & "wait 300;" && Over("50,32") & "; down 1; up 1; wait 50"
   TestAssertIs "a second click closes it", WhatWasSaid(), "mouseDown 1 File, mouseUp 1 File"
   UseMouse Opened("50,32") & "key q; wait 50"
   TestAssertIs "the letter of an item", WhatWasSaid(), "mouseDown 1 File, menuPick Quit File, mouseUp 1 File"
   UseMouse "press Control_L; key o; release Control_L; wait 50"
   TestAssertIs "its short cut, with the menu closed", WhatWasSaid(), "menuPick Open File"
   UseMouse Opened("50,32") & Over("300,300") & "; down 1; up 1; wait 50"
   TestAssertIs "beside it", WhatWasSaid(), "mouseDown 1 File, mouseRelease 1 File"
   UseMouse Opened("50,32") & "key Down; key Right; wait 50; key Down; key Right; wait 50; key Left; wait 50; key Left; wait 50; key Escape; wait 50"
   TestAssertIs "into the menus in it and out again", WhatWasSaid(), "mouseDown 1 File, mouseDown 1 Edit, mouseDown 1 View, mouseDown 1 Edit, mouseDown 1 File"
end TestPulldownMenus

-- keys that have a name, alone and with others
on TestKeysWithANameInAMenu
   set the defaultStack to "RealMenus"
   MakeMenu "Go", "pulldown", "20,20,80,45", "Again/F5" & return & "Back/Control Left" & return & "No key/F99" & return & "Last/Shift Control Delete"
   group button "Go"
   set the name of the last group to "bar"
   UseMouse Opened("50,32") & "wait 300;" && Over("60,58") & "; wait 20; down 1; up 1; wait 50"
   TestAssertIs "picked with the mouse", WhatWasSaid(), "mouseDown 1 Go, menuPick Again Go Go, mouseUp 1 Go"
   UseMouse "key F5; wait 50"
   TestAssertIs "with its key", WhatWasSaid(), "menuPick Again Go"
   UseMouse "press Control_L; key Left; release Control_L; wait 50"
   TestAssertIs "with two", WhatWasSaid(), "menuPick Back Go"
   UseMouse "key Left; wait 50"
   TestAssertIs "one of them is not enough", WhatWasSaid(), empty
end TestKeysWithANameInAMenu

on TestPopupMenus
   set the defaultStack to "RealMenus"
   MakeMenu "p", "popup", "20,20,80,45", "New" & return & "Open/O" & return & "-" & return & "Recent" & return & tab & "a" & return & tab & "b"
   set the menuMouseButton of button "p" to 3
   UseMouse Over("50,32") & "; down 3; wait 300;" && Over("60,40") & "; wait 20;" && Over("70,64") & "; wait 20; up 3; wait 50"
   TestAssertIs "with the button that is its own", WhatWasSaid(), "mouseDown 3 p, menuPick Open p p, mouseUp 3 p"
   set the menuMouseButton of button "p" to 1
   KeysAndMouseMeanwhile "wait 100;" && Over("220,212") & "; wait 300; down 1; up 1; wait 50"
   popup button "p" at 200,200
   UseMouse "wait 10"
   TestAssertIs "a script opens it", WhatWasSaid(), "menuPick New p p, mouseUp 1 p"
   KeysAndMouseMeanwhile "wait 100; key Escape; wait 50"
   popup button "p" at 200,200
   UseMouse "wait 10"
   TestAssertIs "and a key closes it", WhatWasSaid(), empty
   UseMouse Over("50,32") & "; down 2; up 2; wait 50"
   TestAssertIs "with the other buttons of the mouse it does not open", WhatWasSaid(), "mouseDown 2 p, mouseUp 2 p"
end TestPopupMenus

on TestComboBoxes
   set the defaultStack to "RealMenus"
   MakeMenu "c", "comboBox", "20,20,140,45", "one" & return & "two" & return & "three" & return & "four" & return & "five" & return & "six" & return & "seven"
   UseMouse Opened("130,32") & "wait 300;" && Over("60,70") & "; wait 20; down 1; up 1; wait 50"
   TestAssertIs "picked", WhatWasSaid() & ":" && the label of button "c", "mouseDown 1 c, menuPick two one c, mouseUp 1 c: two"
   set the doubleClickInterval to 500
   UseMouse Over("60,32") & "; down 1; up 1; down 1; up 1; key a; key b; wait 50"
   set the doubleClickInterval to 40
   TestAssertIs "typed over the word that two clicks select", WhatWasSaid() & ":" && the label of button "c", "mouseDown 1 c: ab"
   UseMouse Opened("130,32") & "wait 300;" && Over("60,80") & "; down 5; up 5; down 5; up 5; down 4; up 4;" && \
         Over("130,70") & "; down 1;" && Over("130,90") & "; wait 20; up 1; wait 50; key Escape; wait 50"
   TestAssertIs "a wheel and a bar in the list pick nothing", the label of button "c", "ab"
   get WhatWasSaid()
   UseMouse Over("60,32") & "; down 3; up 3; down 2; up 2; wait 50"
   TestAssertIs "other buttons", WhatWasSaid() & ":" && the label of button "c", "mouseDown 3 c, mouseUp 3 c, mouseDown 2 c, mouseUp 2 c: ab"
   UseMouse Over("60,32") & "; down 1;" && Over("20,32") & "; wait 20; up 1; key z; key Return; wait 50"
   TestAssertIs "typed over what was dragged over", the label of button "c", "z"
end TestComboBoxes

on TestTabs
   set the defaultStack to "RealMenus"
   MakeMenu "t", "tabbed", "20,20,340,145", "one" & return & "two" & return & "(three" & return & "four"
   UseMouse Over("45,32") & "; down 1; up 1; wait 20"
   TestAssertIs "the tab that is in front", WhatWasSaid(), "mouseDown 1 t, mouseUp 1 t"
   UseMouse Over("90,32") & "; down 1; up 1; wait 20"
   TestAssertIs "the next", WhatWasSaid() && the menuHistory of button "t", "mouseDown 1 t, menuPick two one t, mouseUp 1 t 2"
   UseMouse Over("135,32") & "; down 1; up 1; wait 20"
   TestAssertIs "one that is disabled", WhatWasSaid() && the menuHistory of button "t", "mouseDown 1 t, mouseUp 1 t 2"
   UseMouse Over("45,32") & "; down 2; up 2; down 3; up 3; wait 20"
   TestAssertIs "other buttons", WhatWasSaid() && the menuHistory of button "t", "mouseDown 2 t, mouseUp 2 t, mouseDown 3 t, mouseUp 3 t 2"
end TestTabs

-- in this look a tab is chosen when the mouse is let go over it
on TestTabsThatAreChosenWhenTheMouseIsLetGo
   local tLook
   set the defaultStack to "RealMenus"
   put the lookAndFeel into tLook
   set the lookAndFeel to "Macintosh"
   MakeMenu "t", "tabbed", "20,20,340,145", "one" & return & "two" & return & "(three" & return & "four"
   UseMouse Over("85,30") & "; down 1; wait 50"
   TestAssertIs "pressed", WhatWasSaid() && the menuHistory of button "t", "mouseDown 1 t 1"
   UseMouse "up 1; wait 50"
   TestAssertIs "and let go", WhatWasSaid() && the menuHistory of button "t", "menuPick two one t, mouseUp 1 t 2"
   UseMouse Over("40,30") & "; down 1; wait 50;" && Over("85,30") & "; wait 20; up 1; wait 50"
   TestAssertIs "let go over another", WhatWasSaid() && the menuHistory of button "t", "mouseDown 1 t, mouseUp 1 t 2"
   UseMouse Over("130,30") & "; down 1; up 1; wait 50"
   TestAssertIs "one that is disabled", WhatWasSaid() && the menuHistory of button "t", "mouseDown 1 t, mouseUp 1 t 2"
   set the lookAndFeel to tLook
end TestTabsThatAreChosenWhenTheMouseIsLetGo

on TestLongMenus
   local tText, i, tFirst
   set the defaultStack to "RealMenus"
   repeat with i = 1 to 120
      put "item" && i & return after tText
   end repeat
   MakeMenu "l", "pulldown", "20,20,140,45", char 1 to -2 of tText
   -- (it is longer than the screen)
   UseMouse Opened("80,32") & "move 180 300; down 1; up 1; wait 50"
   put word 6 of WhatWasSaid() into tFirst
   TestAssert "one of the first", tFirst is an integer and tFirst < 20
   UseMouse Opened("80,32") & "" & "move 180" && item 4 of the screenRect - 3 & "; wait 300; move 180 300; down 1; up 1; wait 50"
   TestAssert "and further down", word 6 of WhatWasSaid() > tFirst + 3
   set the menuMode of button "l" to "option"
   set the menuLines of button "l" to 5
   set the menuHistory of button "l" to 60
   get WhatWasSaid()
   UseMouse Opened("80,32") & "wait 300; key Down; key Next; key Prior;" && Over("80,60") & "; wait 20; down 5; up 5; wait 20; down 1; up 1; wait 50"
   TestAssert "a wheel over the list", abs(60 - the menuHistory of button "l") < 20 and the menuHistory of button "l" is not 60
   -- its bar: in the middle of the list the thumb is in the middle of the bar, whether that has arrows at its ends or not.
   -- (A page is five lines, so that no click on the track comes as far)
   set the menuHistory of button "l" to 60
   UseMouse Opened("80,32") & "wait 300;" && Over("132,87") & "; down 1;" && Over("132,117") & "; wait 20; up 1;" && \
         Over("80,60") & "; wait 20; down 1; up 1; wait 50"
   TestAssert "further with its bar", the menuHistory of button "l" > 80
end TestLongMenus

on TestStacksAsMenus
   local tName
   create stack "RealMenusPanel"
   set the defaultStack to "RealMenusPanel"
   set the rect of stack "RealMenusPanel" to 0,0,120,60
   repeat for each item tName in "First,Second"
      create button tName
      set the style of button tName to "menu"
      set the autoArm of button tName to true
      set the script of button tName to ScriptThatSays("mouseUp,mouseEnter,mouseLeave")
   end repeat
   set the rect of button "First" to 0,0,120,30
   set the rect of button "Second" to 0,30,120,60
   close stack "RealMenusPanel"
   set the defaultStack to "RealMenus"
   MakeMenu "m", "pulldown", "20,20,140,45", empty
   set the menuName of button "m" to "stack" && quote & "RealMenusPanel" & quote
   UseMouse Over("80,32") & "; down 1; wait 50;" && Over("80,60") & "; wait 20;" && Over("80,90") & "; wait 20; up 1; wait 50"
   TestAssertIs "with the mouse", WhatWasSaid(), \
         "mouseDown 1 m, mouseEnter First, mouseLeave First, mouseEnter Second, mouseUp 1 Second, menuPick Second m m, mouseUp 1 m"
   UseMouse Opened("80,32") & "key Down; key Return; wait 50"
   TestAssertIs "with keys", WhatWasSaid(), "mouseDown 1 m, mouseUp 1 Second, mouseRelease 1 m"
   delete stack "RealMenusPanel"
end TestStacksAsMenus
