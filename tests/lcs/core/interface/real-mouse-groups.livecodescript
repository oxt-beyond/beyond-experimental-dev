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
A mouse that is clicked twice on the screen in a group.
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
