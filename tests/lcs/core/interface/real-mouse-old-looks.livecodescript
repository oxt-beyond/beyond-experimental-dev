script "CoreInterfaceRealMouseOldLooks"
/*
Copyright (C) 2027 OXT-Beyond contributors.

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
A mouse on the screen over tabs, check boxes and radio buttons in the looks that an app can choose: with that of a Mac
a tab is picked when the mouse is let go, and with the others when it is pressed; and with that of Motif a check box
changes when it is pressed, and with the others when the mouse is let go.
*/

local sLibrary, sLook, sInterval

on TestSetup
   local tProblem
   TestSkipIfNot "ui"
   TestSkipIfNot "platform", "Linux"
   put the lookAndFeel into sLook
   put the doubleClickInterval into sInterval
   put the effective filename of me into sLibrary
   set the itemDelimiter to slash
   put "_keys-and-mouse.livecodescript" into item -1 of sLibrary
   start using stack sLibrary
   put KeysAndMouseStart() into tProblem
   if tProblem is not empty then
      throw "there is no mouse:" && tProblem
   end if
   create stack "MouseInOldLooks"
   set the defaultStack to "MouseInOldLooks"
   set the rect of stack "MouseInOldLooks" to 100,100,600,500
   -- (A click is not the second one of a double click)
   set the doubleClickInterval to 1
   wait 50 milliseconds with messages
   KeysAndMouse "move 110 110; focus" && the windowId of stack "MouseInOldLooks"
end TestSetup

on TestTeardown
   if there is a stack sLibrary then
      KeysAndMouseStop
   end if
   set the lookAndFeel to sLook
   set the doubleClickInterval to sInterval
   if there is a stack "MouseInOldLooks" then
      delete stack "MouseInOldLooks"
   end if
   if there is a stack sLibrary then
      stop using stack sLibrary
      delete stack sLibrary
   end if
end TestTeardown

-- What is said while the mouse does this: "over X,Y", "down" and "up", with a semicolon between them
private function SaidBy pWhat
   local tStep, tDo
   set the defaultStack to "MouseInOldLooks"
   set the itemDelimiter to ";"
   repeat for each item tStep in pWhat
      if word 1 of tStep is "over" then
         put "move" && PlaceOnTheScreen(word 2 of tStep) into tStep
      end if
      put tStep & ";" after tDo
   end repeat
   get WhatWasSaid()
   KeysAndMouse char 1 to -2 of tDo
   TestAssertIs "done:" && pWhat, the result, empty
   set the defaultStack to "MouseInOldLooks"
   return WhatWasSaid()
end SaidBy

on TestTabs
   local tLook, tX, tSaid, tSecond, tPicks
   set the defaultStack to "MouseInOldLooks"
   create button "Tabs"
   set the style of button "Tabs" to "menu"
   set the menuMode of button "Tabs" to "tabbed"
   set the rect of button "Tabs" to 20,20,420,120
   put "One" & return & "Two" & return & "(Three" & return & "Four" into button "Tabs"
   set the script of button "Tabs" to ScriptThatSays("mouseDown,mouseUp,mouseRelease,menuPick")
   repeat for each item tLook in "Motif,Macintosh,Windows 95"
      set the lookAndFeel to tLook
      set the menuHistory of button "Tabs" to 1
      wait 20 milliseconds with messages
      -- (How wide a tab is depends on the font: the second one is the first place that gives it)
      put empty into tSecond
      put empty into tPicks
      repeat with tX = 30 to 410 step 10
         put SaidBy("over" && tX & ",30;down;up") into tSaid
         if tSaid is not "mouseDown 1 Tabs, mouseUp 1 Tabs" then
            put tSaid & return after tPicks
            if tSecond is empty then
               put tX into tSecond
            end if
         end if
         if the menuHistory of button "Tabs" is 4 then
            exit repeat
         end if
      end repeat
      TestAssertIs tLook & ": all tabs", tPicks, "mouseDown 1 Tabs, menuPick Two One Tabs, mouseUp 1 Tabs" & return & \
            "mouseDown 1 Tabs, menuPick Four Two Tabs, mouseUp 1 Tabs" & return
      TestAssertIs tLook & ": after the last one there is no other", SaidBy("over 410,30;down;up") && the menuHistory of button "Tabs", \
            "mouseDown 1 Tabs, mouseUp 1 Tabs 4"
      add 5 to tSecond
      set the menuHistory of button "Tabs" to 1
      put SaidBy("over" && tSecond & ",30;down;over 30,30;up") into tSaid
      if tLook is "Macintosh" then
         TestAssertIs tLook & ": let go over another tab", tSaid && the menuHistory of button "Tabs", "mouseDown 1 Tabs, mouseUp 1 Tabs 1"
      else
         TestAssertIs tLook & ": let go over another tab", tSaid && the menuHistory of button "Tabs", \
               "mouseDown 1 Tabs, menuPick Two One Tabs, mouseUp 1 Tabs 2"
      end if
      set the menuHistory of button "Tabs" to 1
      put SaidBy("over" && tSecond & ",30;down;over 30,300;up") into tSaid
      if tLook is "Macintosh" then
         TestAssertIs tLook & ": let go outside", tSaid && the menuHistory of button "Tabs", "mouseDown 1 Tabs, mouseRelease 1 Tabs 1"
      else
         TestAssertIs tLook & ": let go outside", tSaid && the menuHistory of button "Tabs", \
               "mouseDown 1 Tabs, menuPick Two One Tabs, mouseRelease 1 Tabs 2"
      end if
   end repeat
end TestTabs

-- A tab that is disabled is as wide as it would be without the ( that says so, which is not shown: the one after it begins
-- in the same place
on TestWidthOfATabThatIsDisabled
   local tThird, tX, tStep, tPlace
   set the defaultStack to "MouseInOldLooks"
   set the lookAndFeel to "Windows 95"
   create button "Tabs"
   set the style of button "Tabs" to "menu"
   set the menuMode of button "Tabs" to "tabbed"
   set the rect of button "Tabs" to 20,20,420,120
   repeat for each item tThird in "(Three,Three"
      put "One" & return & "Two" & return & tThird & return & "Fourth" into button "Tabs"
      put 60 into tX
      -- (on with long steps until it is picked, and then back with short ones until it is not)
      repeat for each item tStep in "20,-1"
         repeat while tX < 410
            set the menuHistory of button "Tabs" to 1
            get SaidBy("over" && tX & ",30;down;up")
            if (the menuHistory of button "Tabs" is 4) is (tStep > 0) then
               exit repeat
            end if
            add tStep to tX
         end repeat
      end repeat
      put tX into tPlace[tThird]
   end repeat
   TestAssert "it begins somewhere", tPlace["Three"] > 60 and tPlace["Three"] < 400
   TestAssertIs "after one that is disabled", tPlace["(Three"], tPlace["Three"]
end TestWidthOfATabThatIsDisabled

-- What the first button of a family says, and then the hilites of both, as 1 and 0
private function SaidByTheFirst pWhat
   local tSaid
   put SaidBy(pWhat) into tSaid
   replace " 1 one" with empty in tSaid
   replace "mouse" with empty in tSaid
   return tSaid && word 1 of (the hilite of button "one") & word 1 of (the hilite of button "two")
end SaidByTheFirst

-- Two of a family, of which the second one has the hilite. The mouse is pressed on the first one and let go; pressed there
-- and let go outside; and pressed, moved out, back again and let go. A button with autoArm forgets the mouse when it leaves,
-- and hears of no release then. With the look of Motif those of a family change without autoHilite, too
on TestCheckBoxesAndRadioButtons
   local tExpected, tLook, tLine, tCase, tName, tSaid, tStep
   set the defaultStack to "MouseInOldLooks"
   repeat for each item tName in "one,two"
      create button tName
      set the script of button tName to ScriptThatSays("mouseDown,mouseUp,mouseRelease")
   end repeat
   set the rect of button "one" to 20,150,150,175
   set the rect of button "two" to 170,150,300,175
   -- (the style, autoArm, autoHilite)
   put "checkbox,true,true:Down 01,Up 10,Down 10, 10,Down 10,Up 00" & return & \
         "checkbox,true,false:Down 01,Up 01,Down 01, 01,Down 01,Up 01" & return & \
         "checkbox,false,true:Down 01,Up 10,Down 10,Release 10,Down 10,Up 00" & return & \
         "checkbox,false,false:Down 01,Up 01,Down 01,Release 01,Down 01,Up 01" & return & \
         "radiobutton,true,true:Down 01,Up 10,Down 10, 10,Down 10,Up 10" & return & \
         "radiobutton,true,false:Down 01,Up 01,Down 01, 01,Down 01,Up 01" & return & \
         "radiobutton,false,true:Down 01,Up 10,Down 10,Release 10,Down 10,Up 10" & return & \
         "radiobutton,false,false:Down 01,Up 01,Down 01,Release 01,Down 01,Up 01" into tExpected["Macintosh"]
   put tExpected["Macintosh"] into tExpected["Windows 95"]
   put "checkbox,true,true:Down 01,Up 10,Down 10, 10,Down 10,Up 00" & return & \
         "checkbox,true,false:Down 01,Up 01,Down 01, 01,Down 01,Up 01" & return & \
         "checkbox,false,true:Down 11,Up 10,Down 10,Release 10,Down 00,Up 00" & return & \
         "checkbox,false,false:Down 11,Up 10,Down 00,Release 00,Down 10,Up 10" & return & \
         "radiobutton,true,true:Down 01,Up 10,Down 10, 10,Down 10,Up 10" & return & \
         "radiobutton,true,false:Down 01,Up 01,Down 01, 01,Down 01,Up 01" & return & \
         "radiobutton,false,true:Down 11,Up 10,Down 10,Release 10,Down 10,Up 10" & return & \
         "radiobutton,false,false:Down 11,Up 10,Down 10,Release 10,Down 10,Up 10" into tExpected["Motif"]
   repeat for each key tLook in tExpected
      set the lookAndFeel to tLook
      repeat for each line tLine in tExpected[tLook]
         get SaidBy("over 60,300")
         set the itemDelimiter to ":"
         put item 1 of tLine into tCase
         set the itemDelimiter to comma
         repeat for each item tName in "one,two"
            set the style of button tName to item 1 of tCase
            set the autoArm of button tName to item 2 of tCase
            set the autoHilite of button tName to item 3 of tCase
            set the family of button tName to 0
            set the hilite of button tName to (tName is "two")
            set the family of button tName to 1
         end repeat
         put empty into tSaid
         repeat for each line tStep in "over 60,160;down" & return & "up" & return & "down;over 60,300" & return & "up" & return & \
               "over 60,160;down;over 60,300;over 60,160" & return & "up"
            put SaidByTheFirst(tStep) & comma after tSaid
         end repeat
         replace "true" with "1" in tSaid
         replace "false" with "0" in tSaid
         delete the last char of tSaid
         TestAssertIs tLook & ":" && tCase, tSaid, char offset(":", tLine) + 1 to -1 of tLine
      end repeat
   end repeat
end TestCheckBoxesAndRadioButtons
