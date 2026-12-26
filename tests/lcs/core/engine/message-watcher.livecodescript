script "CoreEngineMessageWatcher"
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

/*
The messageMessages: as long as it is true, the engine says of each handler that
it is about to run (messageHandled), and of each message that has found none
(messageNotHandled). The IDE's Message Watcher shows them.
*/

local sSeen

on messageHandled pType, pName
   -- (TestLibrary's handlers are of no interest)
   if pName begins with "watched" then
      put "handled" && pType && pName && "of the" && word 1 of the target & return after sSeen
   end if
end messageHandled

on messageNotHandled pType, pName
   if pName begins with "watched" then
      put "not handled" && pType && pName && "of the" && word 1 of the target & return after sSeen
   end if
end messageNotHandled

private command _AssertSeen pDescription, pExpected
   local tSeen
   put sSeen into tSeen
   put empty into sSeen
   if char -1 of tSeen is return then delete char -1 of tSeen
   replace comma with return in pExpected
   TestAssertIs pDescription, tSeen, pExpected
end _AssertSeen

on watchedCommand
   get watchedFunction()
end watchedCommand

function watchedFunction
   return 1
end watchedFunction

before watchedMessage
end watchedMessage

on watchedMessage
end watchedMessage

after watchedMessage
end watchedMessage

getProp watchedProperty
   return 1
end watchedProperty

setProp watchedProperty pValue
end watchedProperty

private command watchedPrivate
end watchedPrivate

on TestMessageMessages
   put empty into sSeen
   watchedCommand
   _AssertSeen "nothing is told at first", empty

   set the messageMessages to true
   watchedCommand
   _AssertSeen "a command that calls a function", \
         "handled message watchedCommand of the stack,handled function watchedFunction of the stack"
   -- (A before and an after handler of the same script are not told)
   send "watchedMessage" to me
   _AssertSeen "a message", "handled message watchedMessage of the stack"
   get the watchedProperty of me
   set the watchedProperty of me to 2
   _AssertSeen "properties", \
         "handled getprop watchedProperty of the stack,handled setprop watchedProperty of the stack"
   watchedPrivate
   _AssertSeen "a private handler", "handled message watchedPrivate of the stack"
   dispatch "watchedNowhere" to me
   _AssertSeen "a message that finds no handler", "not handled message watchedNowhere of the stack"
   dispatch function "watchedNowhere" to me
   _AssertSeen "a function that finds none", "not handled function watchedNowhere of the stack"
   set the messageMessages to false
   watchedCommand
   _AssertSeen "nothing more", empty
end TestMessageMessages

-- A handler of a behavior is told as one of the object that has the behavior
on TestBehavior
   local tBehavior, tField
   create invisible stack "Watched"
   create button "behavior" in card 1 of stack "Watched"
   put the long id of it into tBehavior
   create field "f" in card 1 of stack "Watched"
   put the long id of it into tField
   set the script of tBehavior to \
         "on watchedInABehavior" & return & "pass watchedInABehavior" & return & "end watchedInABehavior"
   set the behavior of tField to tBehavior
   -- (What is not one of the test's own objects sends its messages elsewhere)
   insert the script of me into front

   put empty into sSeen
   set the messageMessages to true
   dispatch "watchedInABehavior" to tField
   set the messageMessages to false
   remove the script of me from front
   delete stack "Watched"
   _AssertSeen "a handler of a behavior, which passes the message on to no other", \
         "handled message watchedInABehavior of the field," & \
         "not handled message watchedInABehavior of the field"
end TestBehavior
