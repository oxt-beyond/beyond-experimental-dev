script "CoreEngineDynamicPath"
/*
Copyright (C) 2026 OXT-Beyond contributors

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

-- The dynamic path: a handler in a stack whose dynamicPaths is true goes to
-- another card, and what it calls or dispatches from then on goes to that
-- card, its groups and its stack too. (hypertalk-compatible.livecodescript has
-- the tests of the way that HyperCard did it.)

local sHome, sAway

-- Two stacks, "home" and "away". Each script says who it is for a
-- "dpCall" and passes it. Button "go" of the first one goes to the second one
-- and then does pWhat. Button "on way" does pOnWay for a "dpCall" first
private command _MakeStacks pWhat, pOnWay
   local tSay, tStack
   put "DynamicPathHome" into sHome
   put "DynamicPathAway" into sAway
   _DeleteStacks
   repeat for each item tStack in sHome & comma & sAway
      create invisible stack tStack
      set the dynamicPaths of stack tStack to true
   end repeat
   set the defaultStack to sHome
   create button "go"
   create button "on way"

   put "on dpCall" & return & "global gDPLog" & return & "put 'NAME ' after gDPLog" & return \
         & "pass dpCall" & return & "end dpCall" into tSay
   replace "'" with quote in tSay
   set the script of stack sHome to _Named(tSay, "home")
   set the script of card 1 of stack sHome to _Named(tSay, "homecard")
   set the script of stack sAway to _Named(tSay, "away")
   set the script of card 1 of stack sAway to _Named(tSay, "awaycard")
   replace "pass dpCall" with pOnWay & return & "pass dpCall" in tSay
   replace "'" with quote in tSay
   set the script of button "on way" of stack sHome to _Named(tSay, "button")

   put "on dpGo" & return & "global gDPLog" & return & "go stack 'AWAY'" & return \
         & "if the short name of this stack is not 'AWAY' then put 'nowhere ' after gDPLog" & return \
         & pWhat & return & "end dpGo" into tSay
   replace "'AWAY'" with quote & sAway & quote in tSay
   replace "'" with quote in tSay
   set the script of button "go" of stack sHome to tSay
end _MakeStacks

private function _Named pScript, pName
   replace "NAME" with pName in pScript
   return pScript
end _Named

private command _DeleteStacks
   local tStack
   repeat for each item tStack in sHome & comma & sAway
      if there is a stack tStack then delete stack tStack
   end repeat
end _DeleteStacks

-- Who got the message, in this order
private function _WhoGotIt
   global gDPLog
   local tError
   put empty into gDPLog
   try
      send "dpGo" to button "go" of stack sHome
   catch tError
      put "error " after gDPLog
   end try
   return word 1 to -1 of gDPLog
end _WhoGotIt

on TestDispatchTakesTheDynamicPath
   _MakeStacks "dispatch 'dpCall' to button 'on way' of stack 'DynamicPathHome'"
   TestAssertIs "what is dispatched goes to the card that the handler went to, in place of the stack it was sent in", \
         _WhoGotIt(), "button homecard awaycard away"
   _DeleteStacks
end TestDispatchTakesTheDynamicPath

on TestCallTakesTheDynamicPath
   -- (that nobody keeps it is an error for the one who calls)
   _MakeStacks "try" & return & "dpCall" & return & "catch tError" & return & "end try"
   TestAssertIs "what is called does so as well", _WhoGotIt(), "homecard awaycard away"
   _DeleteStacks
end TestCallTakesTheDynamicPath

on TestSendDoesNotTakeTheDynamicPath
   _MakeStacks "send 'dpCall' to button 'on way' of stack 'DynamicPathHome'"
   TestAssertIs "what is sent keeps to its own stack", _WhoGotIt(), "button homecard home"
   _DeleteStacks
end TestSendDoesNotTakeTheDynamicPath

on TestNoDynamicPathWithoutTheProperty
   _MakeStacks "dispatch 'dpCall' to button 'on way' of stack 'DynamicPathHome'"
   set the dynamicPaths of stack sHome to false
   set the dynamicPaths of stack sAway to false
   TestAssertIs "without the dynamicPaths, it keeps to its own stack", _WhoGotIt(), "button homecard home"
   _DeleteStacks
end TestNoDynamicPathWithoutTheProperty

-- (What is on its way keeps its own path while another message comes in between)
on TestAMessageInBetween
   _MakeStacks "dispatch 'dpCall' to button 'on way' of stack 'DynamicPathHome'", \
         "send 'dpCall' to card 1 of stack 'DynamicPathHome'"
   TestAssertIs "a message that is sent on the way changes nothing for the one that is on its way", \
         _WhoGotIt(), "button homecard home homecard awaycard away"
   _DeleteStacks
end TestAMessageInBetween

-- A handler on the way deletes the card that was gone to. This ended the engine
on TestTheCardIsDeletedOnTheWay
   _MakeStacks "dispatch 'dpCall' to button 'on way' of stack 'DynamicPathHome'", \
         "delete stack 'DynamicPathAway'"
   TestAssertIs "the message goes on in its own stack then", _WhoGotIt(), "button homecard home"
   TestAssert "the stack is gone", there is no stack sAway
   _DeleteStacks
end TestTheCardIsDeletedOnTheWay

on TestTheCardIsDeletedOnTheWayInHyperTalk
   _MakeStacks "dispatch 'dpCall' to button 'on way' of stack 'DynamicPathHome'", \
         "delete stack 'DynamicPathAway'"
   set the hyperTalkCompatible of stack sHome to true
   TestAssertIs "and with the hyperTalkCompatible", _WhoGotIt(), "button homecard home"
   _DeleteStacks
end TestTheCardIsDeletedOnTheWayInHyperTalk

-- While a handler waits, others run, and the card that it went to is put aside
-- for them. It may be gone when the handler goes on
on TestTheCardIsDeletedInAWait
   _MakeStacks "send 'dpDeleteAway' to stack 'DynamicPathHome' in 0 milliseconds" & return & \
         "wait 50 milliseconds with messages" & return & \
         "dispatch 'dpCall' to button 'on way' of stack 'DynamicPathHome'"
   local tScript
   put the script of stack sHome & return & "on dpDeleteAway" & return & \
         "delete stack" && quote & sAway & quote & return & "end dpDeleteAway" into tScript
   set the script of stack sHome to tScript
   TestAssertIs "a card that another message has deleted is nobody's path", _WhoGotIt(), "button homecard home"
   TestAssert "the stack is gone", there is no stack sAway
   _DeleteStacks
end TestTheCardIsDeletedInAWait

on TestTheCardIsStillThereAfterAWait
   _MakeStacks "wait 20 milliseconds with messages" & return & \
         "dispatch 'dpCall' to button 'on way' of stack 'DynamicPathHome'"
   TestAssertIs "a wait changes nothing for a card that is there", _WhoGotIt(), "button homecard awaycard away"
   _DeleteStacks
end TestTheCardIsStillThereAfterAWait
