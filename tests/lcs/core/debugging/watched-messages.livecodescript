script "CoreDebuggingWatchedMessages"
/*
Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond, a fork of LiveCode Community.

LiveCode is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

LiveCode is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with LiveCode.  If not see <http://www.gnu.org/licenses/>.  */

-- OXT-Beyond: while the messageMessages is true, the engine sends
-- messageHandled before each handler runs (the Message Watcher lists them).
-- What takes that message may use the function that is about to run, or one
-- that comes by the same call. The call then came back with its arguments
-- gone: the handler that was reported ran with empty ones, or, with one by
-- reference, stopped with an error.
--
-- messageHandled goes to the object whose handler runs, which is this stack
-- or a button on it, so this script takes it.

local sAsk, sReports, sInWatcher, sWatchersList

on TestSetup
   set the defaultStack to the short name of me
   put false into sAsk
   put false into sInWatcher
   put empty into sReports
end TestSetup

on TestTeardown
   set the messageMessages to false
   if there is a button "instance" of me then delete button "instance" of me
   if there is a button "behavior" of me then delete button "behavior" of me
end TestTeardown

----------------------------------------------------------------
-- What the test and the watcher both use

function __Echo pValue
   return pValue
end __Echo

function __EchoThrough pValue
   return __Echo(pValue)
end __EchoThrough

function __List pFirst, pSecond
   return the paramCount & "|" & param(1) & "|" & param(2) & "|" & param(3) & "|" & param(4)
end __List

function __ListThrough pFirst, pSecond, pThird
   return __List(pFirst, pSecond & "!", pThird + 1, "last")
end __ListThrough

command __PutAfter @xList, pItem
   put pItem & comma after xList
end __PutAfter

command __AddTo @xList, pItem
   __PutAfter xList, pItem
end __AddTo

command __Return pValue
   return pValue
end __Return

command __ReturnThrough pValue
   __Return pValue
   return the result
end __ReturnThrough

private function __BehaviorScript
   return "function behaviorEcho pValue" & return & \
         "return pValue" & return & \
         "end behaviorEcho" & return & \
         "function behaviorEchoThrough pValue" & return & \
         "return behaviorEcho(pValue)" & return & \
         "end behaviorEchoThrough"
end __BehaviorScript

----------------------------------------------------------------

on messageHandled pType, pName
   put pType && pName & return after sReports
   if not sAsk then exit messageHandled
   put true into sInWatcher

   get __EchoThrough("the watcher's")
   if it is not "the watcher's" then put "echo" && it & return after sReports
   get __ListThrough("w1", "w2", 3)
   if it is not "4|w1|w2!|4|last" then put "list" && it & return after sReports
   __AddTo sWatchersList, "the watcher's"
   __ReturnThrough "the watcher's"
   if there is a button "instance" of me then
      dispatch function "behaviorEchoThrough" to button "instance" of me with "the watcher's"
   end if

   put false into sInWatcher
end messageHandled

private command __Watch pAsk
   put empty into sReports
   put empty into sWatchersList
   put pAsk into sAsk
end __Watch

----------------------------------------------------------------

on TestAFunctionKeepsItsArgument
   local tPlain, tWatched, tAsked
   put __EchoThrough("mine") into tPlain
   TestAssert "not watched", tPlain is "mine"

   __Watch false
   set the messageMessages to true
   put __EchoThrough("mine") into tWatched
   set the messageMessages to false
   TestAssert "watched", tWatched is "mine"
   TestAssert "each handler is reported, in order", \
         sReports is "function __EchoThrough" & return & "function __Echo" & return

   __Watch true
   set the messageMessages to true
   put __EchoThrough("mine") into tAsked
   set the messageMessages to false
   TestAssert "watched by what uses the same function", tAsked is "mine"
   TestAssert "the reports are the same", \
         sReports is "function __EchoThrough" & return & "function __Echo" & return
end TestAFunctionKeepsItsArgument

on TestArgumentsOfEveryKind
   local tArray, tAsked, tEcho, tEmpty
   put "one" into tArray["a"]["b"]

   __Watch true
   set the messageMessages to true
   put __ListThrough(tArray["a"]["b"], "two", 2) into tAsked
   set the messageMessages to false
   TestAssert "values, containers and more than the handler names", tAsked is "4|one|two!|3|last"

   set the messageMessages to true
   put __EchoThrough(tArray) into tEcho
   set the messageMessages to false
   TestAssert "an array", tEcho is an array and tEcho["a"]["b"] is "one"
   TestAssert "which is not changed", tArray["a"]["b"] is "one"

   set the messageMessages to true
   put __EchoThrough(empty) into tEmpty
   put __EchoThrough() after tEmpty
   set the messageMessages to false
   TestAssert "an empty one, and none", tEmpty is empty
end TestArgumentsOfEveryKind

on TestAReferenceParameter
   local tList, tArray
   put "a," into tList
   put "b," into tArray["list"]

   __Watch true
   set the messageMessages to true
   __AddTo tList, "mine"
   __AddTo tArray["list"], "mine"
   set the messageMessages to false
   TestAssert "a variable by reference", tList is "a,mine,"
   TestAssert "an element by reference", tArray["list"] is "b,mine,"
   TestAssert "and the watcher's own", sWatchersList is not empty and \
         "mine" is not among the items of sWatchersList
end TestAReferenceParameter

on TestTheResult
   local tResult
   __Watch true
   set the messageMessages to true
   __ReturnThrough "mine"
   put the result into tResult
   set the messageMessages to false
   TestAssert "the result is the handler's", tResult is "mine"
end TestTheResult

on TestABehaviorKeepsItsArgument
   local tAsked
   create button "behavior"
   set the script of button "behavior" of me to __BehaviorScript()
   create button "instance"
   set the behavior of button "instance" of me to the long id of button "behavior" of me

   __Watch true
   set the messageMessages to true
   dispatch function "behaviorEchoThrough" to button "instance" of me with "mine"
   put the result into tAsked
   set the messageMessages to false
   TestAssert "a function of a behavior", tAsked is "mine"
end TestABehaviorKeepsItsArgument
