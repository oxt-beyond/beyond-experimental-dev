script "CoreInterfaceRealMouseScrolling"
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
A mouse on the screen over the scroll bars that a field and a group have: a press beside the thumb scrolls by a page while
the button is still down, a thumb goes with the mouse until it is let go, and a double click is two pages.
*/

local sLibrary, sInterval

on TestSetup
   local tProblem, tText, i, tName
   TestSkipIfNot "ui"
   TestSkipIfNot "platform", "Linux"
   put the doubleClickInterval into sInterval
   put the effective filename of me into sLibrary
   set the itemDelimiter to slash
   put "_keys-and-mouse.livecodescript" into item -1 of sLibrary
   start using stack sLibrary
   put KeysAndMouseStart() into tProblem
   if tProblem is not empty then
      throw "there is no mouse:" && tProblem
   end if
   create stack "MouseThatScrolls"
   set the defaultStack to "MouseThatScrolls"
   set the rect of stack "MouseThatScrolls" to 100,100,400,620
   repeat with i = 1 to 60
      put "line" && i && "that is so long that it does not fit into the field, and so there is something to scroll" & return after tText
   end repeat
   create field "text"
   set the dontWrap of field "text" to true
   set the lockText of field "text" to true
   put tText into field "text"
   set the rect of field "text" to 20,20,220,220
   create group "box"
   create graphic "inside" in group "box"
   set the style of graphic "inside" to "rectangle"
   set the rect of graphic "inside" to 20,260,820,1060
   set the lockLoc of group "box" to true
   set the rect of group "box" to 20,260,220,460
   set the itemDelimiter to comma
   repeat for each item tName in "field text,group box"
      do "put the long id of" && word 1 of tName && quote & word 2 of tName & quote && "into tName"
      set the hScrollbar of tName to true
      set the vScrollbar of tName to true
      set the script of tName to ScriptThatSays("scrollbarDrag,mouseDown,mouseUp,mouseRelease,mouseDoubleDown,mouseDoubleUp")
   end repeat
   set the doubleClickInterval to 1
   wait 50 milliseconds with messages
   KeysAndMouse "move 110 110; focus" && the windowId of stack "MouseThatScrolls"
end TestSetup

on TestTeardown
   if there is a stack sLibrary then
      KeysAndMouseStop
   end if
   set the doubleClickInterval to sInterval
   if there is a stack "MouseThatScrolls" then
      delete stack "MouseThatScrolls"
   end if
   if there is a stack sLibrary then
      stop using stack sLibrary
      delete stack sLibrary
   end if
end TestTeardown

private command UseMouse pWhat
   KeysAndMouse pWhat
   TestAssertIs "done:" && pWhat, the result, empty
   set the defaultStack to "MouseThatScrolls"
end UseMouse

-- A place on one of the bars of the field or the group, so far from its left end or its top
private function OnBar pWhich, pBar, pFar
   local tTop
   put 20 into tTop
   if pWhich is "box" then
      put 260 into tTop
   end if
   if pBar is "hScroll" then
      return "move" && PlaceOnTheScreen(20 + pFar & comma & tTop + 192)
   end if
   return "move" && PlaceOnTheScreen("212," & tTop + pFar)
end OnBar

private function ScrollOf pWhich, pBar
   if pWhich is "text" then
      get the long id of field "text"
   else
      get the long id of group "box"
   end if
   if pBar is "hScroll" then
      return the hScroll of it
   end if
   return the vScroll of it
end ScrollOf

private command ScrollTo pWhich, pBar, pPlace
   if pWhich is "text" then
      get the long id of field "text"
   else
      get the long id of group "box"
   end if
   if pBar is "hScroll" then
      set the hScroll of it to pPlace
   else
      set the vScroll of it to pPlace
   end if
   get WhatWasSaid()
end ScrollTo

-- The other bar stays where it is, in all of this
private function TheOther pBar
   if pBar is "hScroll" then
      return "vScroll"
   end if
   return "hScroll"
end TheOther

on TestPages
   local tWhich, tBar, tPage
   set the defaultStack to "MouseThatScrolls"
   repeat for each item tWhich in "text,box"
      repeat for each item tBar in "hScroll,vScroll"
         UseMouse OnBar(tWhich, tBar, 150) & "; down"
         put ScrollOf(tWhich, tBar) into tPage
         TestAssert tWhich && tBar & ": a page on, while the button is down", tPage > 50
         TestAssertIs tWhich && tBar & ": and it is said", WhatWasSaid(), "scrollbarDrag" && tPage && tWhich
         UseMouse "up"
         TestAssertIs tWhich && tBar & ": let go", ScrollOf(tWhich, tBar) && "[" & WhatWasSaid() & "]", tPage && "[]"
         ScrollTo tWhich, tBar, 2 * tPage
         UseMouse OnBar(tWhich, tBar, 25) & "; down; up"
         TestAssertIs tWhich && tBar & ": a page back", ScrollOf(tWhich, tBar) && "[" & WhatWasSaid() & "]", \
               tPage && "[scrollbarDrag" && tPage && tWhich & "]"
         set the doubleClickInterval to 1000
         ScrollTo tWhich, tBar, 0
         -- (the first click is beside the place of the one before)
         UseMouse OnBar(tWhich, tBar, 160) & "; down; up; down; up"
         set the doubleClickInterval to 1
         TestAssertIs tWhich && tBar & ": a double click", ScrollOf(tWhich, tBar) && "[" & WhatWasSaid() & "]", \
               2 * tPage && "[scrollbarDrag" && tPage && tWhich & ", scrollbarDrag" && 2 * tPage && tWhich & "]"
         TestAssertIs tWhich && TheOther(tBar) & ": stays", ScrollOf(tWhich, TheOther(tBar)), 0
         ScrollTo tWhich, tBar, 0
      end repeat
   end repeat
end TestPages

on TestThumbs
   local tWhich, tBar, tFirst, tSecond
   set the defaultStack to "MouseThatScrolls"
   repeat for each item tWhich in "text,box"
      repeat for each item tBar in "hScroll,vScroll"
         UseMouse OnBar(tWhich, tBar, 20) & "; down;" && OnBar(tWhich, tBar, 60)
         put ScrollOf(tWhich, tBar) into tFirst
         TestAssert tWhich && tBar & ": the thumb goes with the mouse", tFirst > 50
         TestAssertIs tWhich && tBar & ": and it is said", the last word of WhatWasSaid() && ScrollOf(tWhich, TheOther(tBar)), tWhich && 0
         UseMouse OnBar(tWhich, tBar, 80)
         put ScrollOf(tWhich, tBar) into tSecond
         TestAssert tWhich && tBar & ": and further", tSecond > tFirst
         TestAssertIs tWhich && tBar & ": and it is said, too", WhatWasSaid(), "scrollbarDrag" && tSecond && tWhich
         UseMouse "up;" && OnBar(tWhich, tBar, 120)
         TestAssertIs tWhich && tBar & ": until it is let go", ScrollOf(tWhich, tBar) && "[" & WhatWasSaid() & "]", tSecond && "[]"
         ScrollTo tWhich, tBar, 0
      end repeat
   end repeat
end TestThumbs
