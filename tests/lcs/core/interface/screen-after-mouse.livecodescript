script "CoreInterfaceScreenAfterMouse"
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
Whatever is done with a mouse and with keys, the screen shows what it shows when all of the window is drawn again: what
changes is drawn, and nothing is left behind. The mouse goes to places at random, which are the same ones each time.
*/

local sLibrary, sLook, sInterval, sBlink
-- The picture in the group: each of its dots has a color of its own
local sDots

on TestSetup
   local tProblem, tDot
   TestSkipIfNot "ui"
   TestSkipIfNot "platform", "Linux"
   put the lookAndFeel into sLook
   put the doubleClickInterval into sInterval
   put the blinkRate into sBlink
   put the effective filename of me into sLibrary
   set the itemDelimiter to slash
   put "_keys-and-mouse.livecodescript" into item -1 of sLibrary
   start using stack sLibrary
   put KeysAndMouseStart() into tProblem
   if tProblem is not empty then
      throw "there is no mouse:" && tProblem
   end if
   put empty into sDots
   repeat with tDot = 0 to 89999
      put numToByte(0) & numToByte(tDot mod 251) & numToByte(tDot div 300 mod 256) & numToByte(tDot mod 300 div 2) after sDots
   end repeat
   create stack "ScreenAfterMouse"
   set the defaultStack to "ScreenAfterMouse"
   set the rect of stack "ScreenAfterMouse" to 100,100,500,460
   set the blinkRate to 60000
   set the doubleClickInterval to 200
   wait 50 milliseconds with messages
   KeysAndMouse "move 110 110; focus" && the windowId of stack "ScreenAfterMouse"
end TestSetup

on TestTeardown
   if there is a stack sLibrary then
      KeysAndMouseStop
   end if
   set the lookAndFeel to sLook
   set the blinkRate to sBlink
   set the doubleClickInterval to sInterval
   if there is a stack "ScreenAfterMouse" then
      delete stack "ScreenAfterMouse"
   end if
   if there is a stack sLibrary then
      stop using stack sLibrary
      delete stack sLibrary
   end if
end TestTeardown

private command MakeControls
   local tText, i, tName
   set the defaultStack to "ScreenAfterMouse"
   focus on nothing
   repeat while there is a control 1
      delete control 1
   end repeat
   repeat with i = 1 to 20
      put "line" && i && "of a text with words" & return after tText
   end repeat
   create field "text"
   set the rect of field "text" to 10,10,190,110
   set the vScrollbar of field "text" to true
   put tText into field "text"
   create field "list"
   set the rect of field "list" to 200,10,390,110
   put tText into field "list"
   set the lockText of field "list" to true
   set the listBehavior of field "list" to true
   set the multipleHilites of field "list" to true
   set the nonContiguousHilites of field "list" to true
   set the hScrollbar of field "list" to true
   set the dontWrap of field "list" to true
   set the itemDelimiter to comma
   repeat for each item tName in "standard,rectangle,checkbox,radiobutton,roundrect,shadow"
      add 1 to i
      create button tName
      set the style of button tName to tName
      set the autoHilite of button tName to true
      set the traversalOn of button tName to true
      set the rect of button tName to 10 + 62 * (i - 21), 120, 66 + 62 * (i - 21), 145
   end repeat
   set the autoArm of button "roundrect" to true
   create button "tabs"
   set the style of button "tabs" to "menu"
   set the menuMode of button "tabs" to "tabbed"
   put "one" & return & "two" & return & "(three" & return & "four" into button "tabs"
   set the rect of button "tabs" to 10,155,190,200
   put 0 into i
   repeat for each item tName in "scrollbar,scale,progress"
      create scrollbar tName
      set the style of scrollbar tName to tName
      set the rect of scrollbar tName to 200,155 + 30 * i,390,175 + 30 * i
      set the thumbPosition of scrollbar tName to 20000
      add 1 to i
   end repeat
   create group "box"
   create image "inside" in group "box"
   set the rect of image "inside" to 0,0,300,300
   set the imageData of image "inside" to sDots
   set the topLeft of image "inside" to 10,210
   set the lockLoc of group "box" to true
   set the rect of group "box" to 10,210,190,350
   set the hScrollbar of group "box" to true
   set the vScrollbar of group "box" to true
end MakeControls

private function SomePlace
   local i, tNames, tRect
   repeat with i = 1 to the number of controls of stack "ScreenAfterMouse"
      if the long name of the owner of control i of stack "ScreenAfterMouse" begins with "card" then
         put the short id of control i of stack "ScreenAfterMouse" & comma after tNames
      end if
   end repeat
   put the rect of control id (any item of tNames) of stack "ScreenAfterMouse" into tRect
   return "move" && PlaceOnTheScreen(item 1 of tRect + random(item 3 of tRect - item 1 of tRect) - 1 & comma & \
         item 2 of tRect + random(item 4 of tRect - item 2 of tRect) - 1)
end SomePlace

private function SomeAction
   switch random(8)
      case 1
         return SomePlace()
      case 2
      case 3
         return SomePlace() & "; down; up"
      case 4
         return SomePlace() & "; down; up; down; up"
      case 5
         return SomePlace() & "; down;" && SomePlace() & "; wait 10; up"
      case 6
         return SomePlace() & "; press" && any item of "Shift_L,Control_L" & "; down; up; release Shift_L; release Control_L"
      case 7
         return SomePlace() & "; down" && any item of "4,5" & "; up 4; up 5"
      default
         return "key" && any item of "Tab,Down,Up,Right,a,space,Home,End,Next,Prior"
   end switch
end SomeAction

on TestTheScreenAfterMouseAndKeys
   local tLook, tSeed, tDone, tAction, tMissing
   repeat for each item tLook in "Motif,Macintosh,Windows 95," & sLook
      set the lookAndFeel to tLook
      repeat with tSeed = 1 to 3
         MakeControls
         if tLook is "Macintosh" then
            -- (slanted lines of which a part is drawn again can have a dot in another place than when all is drawn)
            delete button "tabs"
            delete scrollbar "scale"
         end if
         set the randomSeed to tSeed * 7919
         put empty into tDone
         put empty into tMissing
         repeat 20 times
            put SomeAction() into tAction
            put tAction & return after tDone
            KeysAndMouse tAction
            set the defaultStack to "ScreenAfterMouse"
            put WhatIsNotDrawn() into tMissing
            if tMissing is not empty then
               TestDiagnostic tLook && tSeed & ":" && tDone
               exit repeat
            end if
         end repeat
         TestAssertIs "the screen shows all, with the look" && tLook & ", round" && tSeed, tMissing, empty
      end repeat
   end repeat
end TestTheScreenAfterMouseAndKeys
