script "CoreInterfaceRealMouseGroups"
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
A mouse that is clicked twice on the screen in a group, and groups that go while it is down in them.
*/

local sLibrary, sIdleRate, sInterval

on TestSetup
   local tProblem
   TestSkipIfNot "ui"
   TestSkipIfNot "platform", "Linux"
   put the idleRate into sIdleRate
   put the doubleClickInterval into sInterval
   put the effective filename of me into sLibrary
   set the itemDelimiter to slash
   put "_keys-and-mouse.livecodescript" into item -1 of sLibrary
   start using stack sLibrary
   put KeysAndMouseStart() into tProblem
   if tProblem is not empty then
      throw "there is no mouse:" && tProblem
   end if
   create stack "MouseInGroups"
   set the defaultStack to "MouseInGroups"
   set the rect of stack "MouseInGroups" to 100,100,700,600
   wait 50 milliseconds with messages
   KeysAndMouse "move 110 110; focus" && the windowId of stack "MouseInGroups"
   get WhatWasSaid()
end TestSetup

on TestTeardown
   if there is a stack sLibrary then
      KeysAndMouseStop
   end if
   choose browse tool
   set the selectGroupedControls to false
   set the idleRate to sIdleRate
   set the doubleClickInterval to sInterval
   if there is a stack "MouseInGroups" then
      delete stack "MouseInGroups"
   end if
   if there is a stack sLibrary then
      stop using stack sLibrary
      delete stack sLibrary
   end if
end TestTeardown

private command UseMouse pWhat
   KeysAndMouse pWhat
   TestAssertIs "done:" && pWhat, the result, empty
   set the defaultStack to "MouseInGroups"
end UseMouse

-- the mouse goes to a place of the card
private function Over pLoc
   return "move" && PlaceOnTheScreen(pLoc)
end Over

-- a group "box" in a group "outer", and in it a button, a field and a graphic
private command MakeGroups
   set the defaultStack to "MouseInGroups"
   create group "outer"
   create group "box" in group "outer"
   create button "push" in group "box"
   set the rect of button "push" to 40,40,140,70
   create field "text" in group "box"
   set the lockText of field "text" to true
   set the rect of field "text" to 40,80,140,110
   create graphic "shape" in group "box"
   set the filled of graphic "shape" to true
   set the rect of graphic "shape" to 40,120,140,150
   set the lockLocation of group "box" to true
   set the rect of group "box" to 30,30,240,240
   set the lockLocation of group "outer" to true
   set the rect of group "outer" to 20,20,260,260
   UseMouse Over("400,400") & "; wait 20"
   get WhatWasSaid()
end MakeGroups

on TestTwice
   local tButton, tName, tWhat
   MakeGroups
   set the script of this card to ScriptThatSays("mouseDown,mouseUp,mouseDoubleDown,mouseDoubleUp,mouseRelease,mouseEnter,mouseLeave")
   repeat for each item tButton in "1,2,3"
      repeat for each item tName in "button 1,field 1,graphic 1"
         do "get the loc of" && tName
         UseMouse Over(it) & "; down" && tButton & "; up" && tButton & "; down" && tButton & "; up" && tButton & "; wait 20;" && Over("400,400") & "; wait 20"
         do "put tButton && the short name of" && tName && "into tWhat"
         TestAssertIs "twice, button" && tButton && "on" && tName, WhatWasSaid(), \
               "mouseEnter" && word 2 of tWhat & ", mouseDown" && tWhat & ", mouseUp" && tWhat & \
               ", mouseDoubleDown" && tWhat & ", mouseDoubleUp" && tWhat & ", mouseLeave" && word 2 of tWhat
      end repeat
   end repeat
   -- (beside them, as on a card with no group)
   UseMouse Over("200,200") & "; down 1; up 1; down 1; up 1; wait 20"
   TestAssertIs "beside them", WhatWasSaid(), "mouseDown 1, mouseUp 1, mouseDoubleDown 1, mouseDoubleUp 1"
end TestTwice

-- a script that says which of these messages come, and at the first that is pWhen does something to an object
private function ScriptThatDoes pMessages, pWhen, pWhat
   local tScript
   put ScriptThatSays(pMessages) into tScript
   replace "pass" && pWhen & return with "if the uDone of this stack is empty then" & return & \
         "set the uDone of this stack to true" & return & pWhat & return & "end if" & return & "pass" && pWhen & return in tScript
   return tScript
end ScriptThatDoes

-- until the handler has done it
private command WaitForIt pNow
   local tUntil
   put the milliseconds + 3000 into tUntil
   repeat while pNow and the uDone of this stack is empty and the milliseconds < tUntil
      wait 5 milliseconds with messages
   end repeat
   set the defaultStack to "MouseInGroups"
end WaitForIt

-- a handler of the card takes away what the mouse is on, or a group that it is in. What comes after that is the card's
private command TestThatGoes pDoes
   local tWhen, tWhat, tMessages, tMessage, tGone, tExpected, tSaid
   put "mouseEnter,mouseWithin,mouseDown,mouseStillDown,mouseUp,mouseDoubleDown,mouseDoubleUp,mouseLeave" into tMessages
   set the idleRate to 10
   set the doubleClickInterval to 3000
   repeat for each item tWhen in tMessages
      put false into tGone
      put empty into tExpected
      repeat for each item tMessage in tMessages
         if tMessage is among the items of "mouseDown,mouseUp,mouseDoubleDown,mouseDoubleUp" then
            put ", " & tMessage && "1" after tExpected
            if not tGone then
               put " push" after tExpected
            end if
         end if
         if tMessage is tWhen then
            put true into tGone
         end if
      end repeat
      repeat for each item tWhat in "button 1,group 2,group 1"
         MakeGroups
         set the script of button 1 to "on mouseWithin" & return & "pass mouseWithin" & return & "end mouseWithin" & return & \
               "on mouseStillDown" & return & "pass mouseStillDown" & return & "end mouseStillDown"
         set the uDone of this stack to empty
         set the script of this card to ScriptThatDoes(tMessages, tWhen, pDoes && tWhat)
         UseMouse Over("90,55")
         WaitForIt tWhen is among the items of "mouseEnter,mouseWithin"
         -- (what the mouse is on now, the engine finds out when it moves again)
         UseMouse Over("91,55") & "; down 1"
         WaitForIt tWhen is among the items of "mouseDown,mouseStillDown"
         UseMouse "up 1; down 1; up 1; wait 20;" && Over("400,400") & "; wait 20"
         put WhatWasSaid() into tSaid
         TestAssertIs tWhen & ": it goes", the uDone of this stack && (word 1 of tSaid) && (word 2 of tSaid), "true mouseEnter push,"
         replace "mouseEnter push" with empty in tSaid
         repeat for each item tMessage in "mouseWithin push,mouseStillDown push,mouseStillDown,mouseLeave push,mouseLeave box"
            replace ", " & tMessage with empty in tSaid
         end repeat
         TestAssertIs tWhen & colon && pDoes && tWhat, tSaid, tExpected
         set the script of this card to empty
         repeat while there is a group 1
            delete group 1
         end repeat
      end repeat
   end repeat
end TestThatGoes

on TestWhatTheMouseIsOnIsDeleted
   TestThatGoes "delete"
end TestWhatTheMouseIsOnIsDeleted

on TestWhatTheMouseIsOnIsHidden
   TestThatGoes "hide"
end TestWhatTheMouseIsOnIsHidden

on TestTwiceWithThePointerTool
   local tGrouped, tButton, tName
   MakeGroups
   set the script of this card to ScriptThatSays("mouseDown,mouseUp,mouseDoubleDown,mouseDoubleUp")
   choose pointer tool
   repeat for each item tGrouped in "false,true"
      set the selectGroupedControls to tGrouped
      put "outer" into tName
      if tGrouped then
         put "push" into tName
      end if
      repeat for each item tButton in "1,3"
         UseMouse Over("90,55") & "; down" && tButton & "; up" && tButton & "; down" && tButton & "; up" && tButton & "; wait 20;" && Over("400,400") & "; wait 20"
         TestAssertIs "button" && tButton && "on" && tName, WhatWasSaid(), \
               replaceText("mouseDown #, mouseUp #, mouseDoubleDown #, mouseDoubleUp #", "#", tButton && tName)
         TestAssertIs "it is chosen", the short name of the selectedObject, tName
      end repeat
      select empty
   end repeat
end TestTwiceWithThePointerTool
