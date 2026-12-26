script "_messages"
/*
Copyright (C) 2026 OpenXTalk-Beyond contributors

This file is part of OpenXTalk-Beyond, a fork of LiveCode Community.

LiveCode is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

LiveCode is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with LiveCode.  If not see <http://www.gnu.org/licenses/>.  */

-- The script of the stack that messages.livecodescript makes and runs in an
-- engine of its own. That test puts a handler for each message after it, which
-- calls Told and Fails.
--
-- The arguments of the engine are the message that fails and the object whose
-- handler does ("none none" for none), and then what to do between the start and
-- the end: each a statement, with _ for its spaces.

local sLast, sSteps

-- Writes a line for each message (its name, its target and what it brings), and
-- on it the objects that it comes to
command Told pMessage, pMe, pTarget, pWhat
   put _Known(pMe) into pMe
   put _Known(pTarget) into pTarget
   if pMe is pTarget or sLast is not pMessage && pTarget then
      write return & pMessage && pTarget to stdout
      if pWhat is not empty then
         if pWhat is the short id of group "bg" of card "one" of me then put "of bg" into pWhat
         write space & pWhat to stdout
      end if
      write ":" to stdout
   end if
   write space & pMe to stdout
   put pMessage && pTarget into sLast
end Told

-- The card that a step makes has no name
private function _Known pName
   if pName begins with "card id" then return "new"
   return pName
end _Known

function Fails pMessage, pMe
   if pMessage is "startUp" and pMe is the short name of me then
      _Begin
   end if
   if pMessage is not $2 or _Known(pMe) is not $3 then return false
   write " !" to stdout
   return true
end Fails

private command _Begin
   local tStep
   repeat with tStep = 4 to $#
      do "put $" & tStep & " & return after sSteps"
   end repeat
   send "NextStep" to me in 50 milliseconds
   send "GiveUp" to me in 5 seconds
end _Begin

private command _Step pWhat
   write return & "=" && pWhat && "(at" && _Known(the short name of this card of me) & ")" to stdout
end _Step

on NextStep
   local tStep
   put line 1 of sSteps into tStep
   delete line 1 of sSteps
   if tStep is empty then
      put "quit" into tStep
      send "GiveUp" to me in 200 milliseconds
   else
      send "NextStep" to me in 0 seconds
   end if
   replace "_" with space in tStep
   _Step tStep
   set the defaultStack to the short name of me
   do tStep
end NextStep

-- Only when something keeps it from quitting
on GiveUp
   _Step "still there"
   lock messages
   quit
end GiveUp
