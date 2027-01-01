script "CoreInterfaceZzMouseProbe"
/*
Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

-- For one branch only: what Windows tells of a mouse that rests
global gProbe
local sStart

private command _Front
   local tScript, tMessage
   put "global gProbe" & return into tScript
   repeat for each item tMessage in "mouseEnter,mouseLeave,mouseMove,mouseDown,mouseUp,mouseRelease,openStack,closeStack,suspendStack,resumeStack"
      put "on" && tMessage && "pA, pB" & return & \
            "put the milliseconds &&" && quote & tMessage && quote & "& the short name of the target & space & pA & space & pB & " & quote & " at " & quote & " & the screenMouseLoc & return after gProbe" & return & \
            "pass" && tMessage & return & "end" && tMessage & return after tScript
   end repeat
   lock messages
   create invisible stack "probe front"
   create button "Front" in card 1 of stack "probe front"
   set the script of button "Front" of card 1 of stack "probe front" to tScript
   insert script of button "Front" of card 1 of stack "probe front" into front
   unlock messages
end _Front

on TestTeardown
   local tName
   if there is a stack "probe front" then remove script of button "Front" of card 1 of stack "probe front" from front
   lock messages
   repeat for each item tName in "probe front,test,A,B"
      if there is a stack tName then delete stack tName
   end repeat
   unlock messages
end TestTeardown

private command _Make pName, pRect
   lock messages
   if there is a stack pName then delete stack pName
   create invisible stack pName
   if pRect is not empty then set the rect of stack pName to pRect
   create button "b" in card 1 of stack pName
   unlock messages
end _Make

private command _Say pText
   put the milliseconds && pText & return after gProbe
end _Say

private command _Tell pTitle
   local tLine, tFirst
   put word 1 of line 1 of gProbe into tFirst
   TestDiagnostic "==" && pTitle
   repeat for each line tLine in gProbe
      TestDiagnostic (word 1 of tLine - tFirst) && word 2 to -1 of tLine
   end repeat
   put empty into gProbe
end _Tell

on TestAWindowComesUnderTheMouse
   local tRound
   TestSkipIfNot "ui"
   put empty into gProbe
   _Front
   set the screenMouseLoc to 5,5
   wait 100 milliseconds with messages
   repeat with tRound = 1 to 12
      _Make "test", empty
      _Say "round" && tRound && "made at" && the rect of stack "test" && "b" && the loc of button "b" of card 1 of stack "test"
      set the defaultStack to "test"
      show stack "test"
      _Say "shown at" && the rect of stack "test" && "mouse" && the screenMouseLoc && "b at" && globalLoc(the loc of button "b" of card 1 of stack "test")
      set the screenMouseLoc to globalLoc(the loc of button "b" of card 1 of stack "test")
      wait 30 milliseconds with messages
      _Say "waited 30, mouseLoc" && the mouseLoc && "mouseStack" && the mouseStack && "control" && the mouseControl
      wait 100 milliseconds with messages
      _Say "waited 100 more"
      lock messages
      delete stack "test"
      unlock messages
      if tRound mod 2 is 0 then wait 0 with messages
   end repeat
   _Tell "a window under the mouse"
   TestAssert "never", false
end TestAWindowComesUnderTheMouse

on TestClicksWhileTheMouseRestsInAnotherWindow
   local tRound, tUps, tLine
   TestSkipIfNot "ui"
   put empty into gProbe
   _Front
   _Make "A", "100,300,400,500"
   _Make "B", "500,300,800,500"
   show stack "A"
   show stack "B"
   set the defaultStack to "A"
   set the screenMouseLoc to 250,450
   wait 300 milliseconds with messages
   set the defaultStack to "B"
   repeat with tRound = 1 to 12
      _Say "click" && tRound
      click at the loc of button "b" of card 1 of stack "B"
      wait (tRound * 7) milliseconds with messages
   end repeat
   _Say "done"
   repeat for each line tLine in gProbe
      if word 2 of tLine is "mouseUp" then add 1 to tUps
   end repeat
   _Say "ups" && tUps
   _Tell "clicks in another window"
   TestAssert "never", false
end TestClicksWhileTheMouseRestsInAnotherWindow
