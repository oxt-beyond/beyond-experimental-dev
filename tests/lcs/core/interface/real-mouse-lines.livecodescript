script "CoreInterfaceRealMouseLines"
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
Three clicks with a mouse on the screen select a line of a field, and with the third one held, lines. What a click with the
shift key then adds to them or takes away.
*/

local sLibrary, sInterval

on TestSetup
   local tProblem, i, tText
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
   create stack "MouseOnLines"
   set the defaultStack to "MouseOnLines"
   set the rect of stack "MouseOnLines" to 100,100,500,400
   create field "text"
   set the rect of field "text" to 20,20,380,220
   repeat with i = 1 to 6
      put "nnnn nnnn" & return after tText
   end repeat
   put char 1 to -2 of tText into field "text"
   -- (time for three clicks, and none of the next ones is one more in the same place)
   set the doubleClickInterval to 500
   wait 50 milliseconds with messages
   KeysAndMouse "move 110 110; focus" && the windowId of stack "MouseOnLines"
end TestSetup

on TestTeardown
   if there is a stack sLibrary then
      KeysAndMouseStop
   end if
   set the doubleClickInterval to sInterval
   if there is a stack "MouseOnLines" then
      delete stack "MouseOnLines"
   end if
   if there is a stack sLibrary then
      stop using stack sLibrary
      delete stack sLibrary
   end if
end TestTeardown

private command UseMouse pWhat
   KeysAndMouse pWhat
   TestAssertIs "done:" && pWhat, the result, empty
   set the defaultStack to "MouseOnLines"
end UseMouse

-- The place before a character of a line: of ten there are so many before the line
private function Over pLine, pChar
   local tRect
   put the formattedRect of char ((pLine - 1) * 10 + pChar) of field "text" into tRect
   return "move" && PlaceOnTheScreen(item 1 of tRect + 1 & comma & (item 2 of tRect + item 4 of tRect) div 2)
end Over

-- How many characters are before the selection and up to its end
private function WhatIsSelected
   if the selectedChunk is empty then
      return "nothing"
   end if
   return word 2 of the selectedChunk - 1 & "-" & word 4 of the selectedChunk
end WhatIsSelected

-- (The line end goes with a line. The last one has none)
private function EndOf pLine
   return min(pLine * 10, 59)
end EndOf

on TestThreeClicks
   local tLine, tOther, tFrom, tTo
   set the defaultStack to "MouseOnLines"
   repeat with tLine = 3 to 4
      repeat with tOther = 1 to 6
         UseMouse Over(tLine, 2) & "; down; up; down; up; down; up"
         TestAssertIs "three clicks on line" && tLine, WhatIsSelected(), (tLine - 1) * 10 & "-" & EndOf(tLine)
         UseMouse "press Shift_L;" && Over(tOther, 6) & "; down; up; release Shift_L"
         put (tLine - 1) * 10 into tFrom
         put EndOf(tLine) into tTo
         -- (one in the line itself shortens it)
         if tOther >= tLine then
            put (tOther - 1) * 10 + 5 into tTo
         else
            put (tOther - 1) * 10 + 5 into tFrom
         end if
         TestAssertIs "and one with shift on line" && tOther, WhatIsSelected(), tFrom & "-" & tTo
         -- a place that is not in the last one of the lines is where the selection begins from now on
         if tOther > 1 then
            UseMouse "press Shift_L;" && Over(tOther - 1, 4) & "; down; up; release Shift_L"
            TestAssertIs "and one with shift on the line before that", WhatIsSelected(), (tOther - 2) * 10 + 3 & "-" & tTo
         end if
      end repeat
   end repeat
end TestThreeClicks

on TestLinesThatAreDraggedOver
   local tLine, tOther, tFrom
   set the defaultStack to "MouseOnLines"
   repeat with tLine = 3 to 4
      repeat with tOther = 1 to 6
         UseMouse Over(tLine, 2) & "; down; up; down; up; down;" && Over(tOther, 6) & "; wait 20; up"
         put (min(tLine, tOther) - 1) * 10 into tFrom
         TestAssertIs "dragged from line" && tLine && "to" && tOther, WhatIsSelected(), tFrom & "-" & EndOf(max(tLine, tOther))
         UseMouse "press Shift_L;" && Over(6, 4) & "; down; up; release Shift_L"
         TestAssertIs "and a click with shift on the last one", WhatIsSelected(), tFrom & "-53"
         UseMouse "press Shift_L;" && Over(3, 7) & "; down; up; release Shift_L"
         TestAssertIs "and on the third", WhatIsSelected(), "26-53"
      end repeat
   end repeat
end TestLinesThatAreDraggedOver
