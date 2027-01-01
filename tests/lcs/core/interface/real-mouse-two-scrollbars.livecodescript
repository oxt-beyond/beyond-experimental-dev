script "CoreInterfaceRealMouseTwoScrollbars"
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
A mouse that is moved and clicked on the screen, and what it does to the objects of a stack.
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
   create stack "RealMouse"
   set the defaultStack to "RealMouse"
   set the rect of stack "RealMouse" to 100,100,700,600
   wait 50 milliseconds with messages
   KeysAndMouse "move 110 110; focus" && the windowId of stack "RealMouse"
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
   if there is a stack "RealMouse" then
      delete stack "RealMouse"
   end if
   if there is a stack sLibrary then
      stop using stack sLibrary
      delete stack sLibrary
   end if
end TestTeardown

private command UseMouse pWhat
   KeysAndMouse pWhat
   TestAssertIs "done:" && pWhat, the result, empty
   set the defaultStack to "RealMouse"
end UseMouse


-- the mouse goes to a place of the card
private function Over pLoc
   return "move" && PlaceOnTheScreen(pLoc)
end Over

on TestTwoScrollbars
   set the defaultStack to "RealMouse"
   create scrollbar "across"
   set the rect of scrollbar "across" to 20,20,320,40
   create scrollbar "down"
   set the rect of scrollbar "down" to 20,60,40,360
   set the thumbPos of scrollbar "down" to 30000
   -- a click pages the one, and nothing is held
   UseMouse Over("30,300") & "; down 1; up 1; wait 20"
   set the thumbPos of scrollbar "down" to 30000
   -- an arrow of the other, held
   UseMouse Over("315,30") & "; down 1; wait 700; up 1; wait 20"
   TestAssert "the one with the mouse moves", the thumbPos of scrollbar "across" > 0
   TestAssertIs "the other stays", the thumbPos of scrollbar "down", 30000
end TestTwoScrollbars

-- The thumb goes with the mouse wherever that is, and what is let go outside of the scrollbar is
-- still its thumb: that says mouseUp, with the second button as with the first
on TestThumbLetGoOutside
   local tButton
   set the defaultStack to "RealMouse"
   create scrollbar "across"
   set the rect of scrollbar "across" to 20,20,320,40
   set the script of scrollbar "across" to ScriptThatSays("mouseDown,mouseUp,mouseRelease")
   repeat for each item tButton in "1,2"
      set the thumbPos of scrollbar "across" to 0
      get WhatWasSaid()
      UseMouse Over("45,30") & "; down" && tButton & "; " & Over("150,200") & "; wait 20; up" && tButton & "; wait 20"
      TestAssertIs "button" && tButton, WhatWasSaid(), "mouseDown" && tButton && "across, mouseUp" && tButton && "across"
      TestAssert "the thumb went along", the thumbPos of scrollbar "across" > 0
   end repeat
end TestThumbLetGoOutside
