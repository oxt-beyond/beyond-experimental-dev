script "CoreInterfaceWindowOfAnotherStack"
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

-- "go stack ... in window of stack ...": the other stack closes, and the one
-- that goes there has its window. On a phone, where one stack at a time is on
-- the screen, the other one stayed in the list of those below it. When the one
-- that took its window closed, the closed one came to the front, not the stack
-- below, and one that was deleted by then ended the app (as in 9.6.3).

constant kBelow = "WindowOfAnotherBelow"
constant kFirst = "WindowOfAnotherFirst"
constant kSecond = "WindowOfAnotherSecond"
constant kRect = "200,150,500,350"

on TestSetup
   TestSkipIfNot "ui"
   TestSkipIf "environment", "server"
end TestSetup

on TestTearDown
   local tName
   repeat for each item tName in kSecond, kFirst, kBelow
      if there is a stack tName then
         delete stack tName
      end if
   end repeat
end TestTearDown

-- What a system may take to do what it is asked for. (On Android a "wait" sees
-- to one or two of the events that are due, and each of these stacks has several)
private command _Settle
   repeat 30 times
      wait 10 milliseconds with messages
   end repeat
end _Settle

-- Until a stack is at the front: a system that is busy can take longer for it
private command _WaitForFront pName
   local tEnd
   put the milliseconds + 5000 into tEnd
   repeat until line 1 of the openStacks is pName or the milliseconds > tEnd
      wait 20 milliseconds with messages
   end repeat
end _WaitForFront

-- On a phone the mouse is always in the stack at the front, and it enters that one with
-- the last of what its opening has put into the queue: then all that was there before is
-- done as well. (The tests before may have left more than _Settle sees to: the mouse
-- entered kFirst later than that, once, on a slow emulator.) Elsewhere it is anywhere
private command _WaitForMouse pName
   local tEnd
   _Settle
   if the environment is not "mobile" then
      exit _WaitForMouse
   end if
   -- (Twice: when the mouse was in this stack before, the first look finds it there while
   -- what "go" has put into the queue is still to come, on a slow emulator)
   repeat 2 times
      put the milliseconds + 5000 into tEnd
      repeat until the mouseStack is pName or the milliseconds > tEnd
         wait 10 milliseconds with messages
      end repeat
      _Settle
   end repeat
end _WaitForMouse

private command _Open
   local tName
   repeat for each item tName in kBelow, kFirst, kSecond
      create stack tName
      set the rect of stack tName to kRect
      go stack tName
   end repeat
   _Settle
end _Open

private function _IsOpen pName
   return pName is among the lines of the openStacks
end _IsOpen

on TestTheStackBelowComesBack
   local tScript
   _Open
   put "on mouseEnter" & return into tScript
   put "set the cMouseCame of this stack to true" & return after tScript
   put "end mouseEnter" after tScript
   set the script of card 1 of stack kFirst to tScript
   go stack kSecond in window of stack kFirst
   _WaitForMouse kSecond
   TestAssertIs "the stack that took the window is open, the other is not", \
         _IsOpen(kSecond) & comma & _IsOpen(kFirst) & comma & _IsOpen(kBelow), "true,false,true"

   set the cMouseCame of stack kFirst to false
   close stack kSecond
   _WaitForMouse kBelow
   TestAssertIs "the stack below is the only one left", \
         _IsOpen(kSecond) & comma & _IsOpen(kFirst) & comma & _IsOpen(kBelow), "false,false,true"
   TestAssert "the closed stack does not have the mouse", the mouseStack is not kFirst
   TestAssertIs "and no mouse enters it", the cMouseCame of stack kFirst, false
end TestTheStackBelowComesBack

-- (each delete leaves a stack that is gone in the list, or none)
on TestStacksThatTookAWindowAreDeleted
   local tStacks
   repeat for each line tStacks in kFirst & comma & kSecond & return & kSecond & comma & kFirst
      _Open
      go stack kSecond in window of stack kFirst
      go stack kFirst in window of stack kSecond
      delete stack (item 1 of tStacks)
      _Settle
      delete stack (item 2 of tStacks)
      _Settle
      go stack kBelow
      _Settle
      _WaitForFront kBelow
      TestAssertIs "the stack below is open", _IsOpen(kBelow), true
      TestAssertIs "and at the front", line 1 of the openStacks, kBelow
      delete stack kBelow
   end repeat
end TestStacksThatTookAWindowAreDeleted
