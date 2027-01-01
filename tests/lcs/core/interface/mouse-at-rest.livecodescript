script "CoreInterfaceMouseAtRest"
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

-- A mouse that nobody moves: a window comes under it, or a script clicks somewhere else.
-- (menu-messages has menus that open under it)

constant kFirst = "Mouse at rest"
constant kSecond = "Mouse at rest two"
constant kFront = "Mouse at rest front"

global gMouseAtRest

local sMouse

on TestSetup
   TestSkipIfNot "ui"
   -- (Setting the screenMouseLoc does nothing there. On a Mac it moves the mouse,
   -- but the engine is not told of each move)
   TestSkipIf "platform", "HTML5,Android,iPhone,MacOS"
   put empty into gMouseAtRest
   put the screenMouseLoc into sMouse
   _MakeFront
end TestSetup

on TestTeardown
   local tName
   if there is a stack kFront then remove script of button "Front" of stack kFront from front
   lock messages
   repeat for each item tName in kFirst & comma & kSecond & comma & kFront
      if there is a stack tName then delete stack tName
   end repeat
   unlock messages
   if sMouse is not empty then set the screenMouseLoc to sMouse
end TestTeardown

-- Writes down which messages of the mouse the stacks get
private command _MakeFront
   local tScript, tMessage
   put "global gMouseAtRest" & return into tScript
   repeat for each item tMessage in "mouseEnter,mouseLeave,mouseMove,mouseDown,mouseUp,mouseRelease"
      put "on" && tMessage && "pFirst, pSecond" & return & \
            "put" && quote & tMessage & space & quote && "& the short name of the target & comma after gMouseAtRest" & return & \
            "pass" && tMessage & return & \
            "end" && tMessage & return after tScript
   end repeat
   lock messages
   create invisible stack kFront
   create button "Front" in card 1 of stack kFront
   set the script of button "Front" of card 1 of stack kFront to tScript
   if the result is not empty then throw the result
   insert script of button "Front" of card 1 of stack kFront into front
   unlock messages
end _MakeFront

private command _Make pStack, pButton, pRect
   lock messages
   if there is a stack pStack then delete stack pStack
   create invisible stack pStack
   set the rect of stack pStack to pRect
   set the name of card 1 of stack pStack to "Card"
   create button pButton in card 1 of stack pStack
   set the loc of button pButton of card 1 of stack pStack to 100,80
   unlock messages
end _Make

-- Until the mouse has been told of, or a second has passed
private command _WaitFor pMessage
   local tEnd
   put the milliseconds + 1000 into tEnd
   repeat until pMessage is among the items of gMouseAtRest or the milliseconds > tEnd
      wait 10 milliseconds with messages
   end repeat
end _WaitFor

on TestAWindowComesUnderTheMouse
   local tRound, tStack, tButton, tPlace
   _Make kFirst, "First", "200,200,400,360"
   set the defaultStack to kFirst
   set the screenMouseLoc to 5,5
   wait 50 milliseconds with messages
   show stack kFirst
   put globalLoc(the loc of button "First" of card 1 of stack kFirst) into tPlace
   set the screenMouseLoc to tPlace
   _WaitFor "mouseEnter First"
   TestAssert "the mouse moves onto a button: it knows", "mouseEnter First" is among the items of gMouseAtRest

   -- Each one comes where the last one was. (On Windows its button did not know, until the mouse moved
   -- by a pixel)
   repeat with tRound = 1 to 4
      if tRound mod 2 is 1 then put kSecond into tStack
      else put kFirst into tStack
      if tRound mod 2 is 1 then put "Second" into tButton
      else put "First" into tButton
      _Make tStack, tButton, "200,200,400,360"
      put empty into gMouseAtRest
      show stack tStack
      go stack tStack
      if tRound mod 2 is 1 then close stack kFirst
      else close stack kSecond
      _WaitFor "mouseEnter" && tButton
      TestAssert "round" && tRound & ": the button under the mouse knows", "mouseEnter" && tButton is among the items of gMouseAtRest
      TestAssertIs "round" && tRound & ": the mouse has not moved", the screenMouseLoc, tPlace
   end repeat
end TestAWindowComesUnderTheMouse

-- (Windows' engine looks every half a second whether the mouse is still in the stack that it was in. For
-- that the mouse of the script was that of the user, and left the stack in the middle of a click.)
on TestAClickInAnotherWindow
   local tClick, tLog
   _Make kFirst, "First", "200,200,400,360"
   _Make kSecond, "Second", "450,200,650,360"
   show stack kFirst
   show stack kSecond
   set the defaultStack to kFirst
   set the screenMouseLoc to globalLoc("30,140")
   wait 50 milliseconds with messages
   set the defaultStack to kSecond
   repeat with tClick = 1 to 8
      put empty into gMouseAtRest
      click at the loc of button "Second" of card 1 of stack kSecond
      put gMouseAtRest into tLog
      -- (the script's mouse is on the button, and nobody else has one)
      replace "mouseMove Second," with empty in tLog
      replace "mouseEnter Second," with empty in tLog
      TestAssertIs "click" && tClick, line 1 of _UpToTheRelease(tLog), "mouseDown Second,mouseUp Second,"
      wait (tClick * 9) milliseconds with messages
   end repeat
end TestAClickInAnotherWindow

-- What came until the button was up, and the message of that
private function _UpToTheRelease pLog
   local tAt
   put offset("mouseUp Second,", pLog) into tAt
   if tAt is 0 then return pLog
   return char 1 to tAt + 14 of pLog
end _UpToTheRelease
