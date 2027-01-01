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

local sLibrary, sHasArrows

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

-- A press on each part of a scrollbar with these handlers. Once the buttons are up it has done what it does: it does
-- not scroll on, and the thumb stays where it is when the mouse moves
local sPlain

private command PressABar pName, pPress, pHandlers
   local tPart, tPos, tRight
   repeat for each item tPart in "the arrow before 25,the arrow behind 315,the track 200,the thumb 125"
      set the defaultStack to "RealMouse"
      create scrollbar "bar"
      set the rect of scrollbar "bar" to 20,20,320,40
      set the endValue of scrollbar "bar" to 1000
      set the thumbSize of scrollbar "bar" to 100
      set the lineInc of scrollbar "bar" to 1
      set the pageInc of scrollbar "bar" to 100
      set the thumbPos of scrollbar "bar" to 300
      set the script of scrollbar "bar" to pHandlers
      UseMouse Over(word -1 of tPart & ",30") & ";" && pPress & "; wait 20"
      choose browse tool
      show scrollbar "bar"
      put the thumbPos of scrollbar "bar" into tPos
      switch pName
         case "no handler"
            -- (a bar without arrows, as GTK 3 has them, has its track there)
            put item itemOffset(word -2 of tPart, "before,behind,track,thumb") of "299 201,301 399,399,300" into tRight
            TestAssertIs pName & "," && word 1 to -2 of tPart & ":" && tPos && "of" && tRight, tPos is among the words of tRight, true
            put tPos into sPlain[tPart]
            break
         case "a handler that waits"
            TestAssertIs pName & "," && word 1 to -2 of tPart, tPos, sPlain[tPart]
            break
      end switch
      UseMouse "wait 400;" && Over("230,200") & "; wait 20;" && Over("280,30") & "; wait 20"
      TestAssertIs pName & "," && word 1 to -2 of tPart & ", and it is over", the thumbPos of scrollbar "bar", tPos
      delete scrollbar "bar"
   end repeat
end PressABar

on TestThePressIsOver
   PressABar "no handler", "down 1; wait 30; up 1; wait 200", empty
   PressABar "a handler that waits", "down 1; wait 30; up 1; wait 200", \
         "on mouseDown" & return & "wait 150 milliseconds with messages" & return & "end mouseDown"
   PressABar "a handler that hides it", "down 1; wait 30; up 1", \
         "on mouseDown" & return & "hide me" & return & "end mouseDown"
   PressABar "a handler that takes the pointer tool", "down 1; wait 30; up 1", \
         "on mouseDown" & return & "choose pointer tool" & return & "end mouseDown"
   PressABar "another button meanwhile", "down 1; wait 30; down 3; up 3; wait 30; up 1", empty
end TestThePressIsOver

on TestDeletedByTheSecondButton
   set the defaultStack to "RealMouse"
   create scrollbar "across"
   set the rect of scrollbar "across" to 20,20,320,40
   set the script of this card to "on mouseDown" & return & "if there is a scrollbar 1 then delete scrollbar 1" & \
         return & "pass mouseDown" & return & "end mouseDown"
   UseMouse Over("150,30") & "; down 2; wait 20; up 2; wait 20"
   TestAssert "it is gone", there is no scrollbar "across"
   set the script of this card to empty
end TestDeletedByTheSecondButton
