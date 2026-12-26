script "CoreEngineMessages"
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

-- What an engine tells the scripts of a stack, and in which order: when it
-- starts, when the stack goes to another card, when a card is made or deleted,
-- and when the engine quits. And what is left of all that when a script fails on
-- the way.
--
-- An engine of its own runs a stack that is made here: card "one" with a
-- background "bg", and card "two" without. Each object has a handler for each
-- message, which writes its name, fails if it is the one that is to, and passes
-- it. What the stack does between the start and the end is in
-- _messages.livecodescript.

constant kMessages = "startUp,preOpenStack,openStack,preOpenBackground,openBackground,preOpenCard,openCard,preOpenControl,openControl,closeControl,closeCard,closeBackground,closeStack,newCard,deleteCard,shutDownRequest,shutDown"

-- What comes when the stack opens at card "one", and when it closes there
constant kStart = "startUp one, preOpenStack one, preOpenBackground one of bg, preOpenControl bg, preOpenCard one, openStack one, openBackground one of bg, openControl bg, openCard one"
constant kQuit = "shutDownRequest one, shutDown one, closeCard one, closeControl bg, closeBackground one of bg, closeStack one"

local sFile

on TestSetup
   TestSkipIf "environment", "server"
   TestSkipIfNot "shell"
   _MakeStack
end TestSetup

on TestTeardown
   if there is a stack "Messages" then delete stack "Messages"
   if there is a file sFile then delete file sFile
end TestTeardown

private function _ScriptOfTheStack
   local tFile, tScript
   put the effective filename of me into tFile
   set the itemDelimiter to slash
   put "_messages.livecodescript" into item -1 of tFile
   put url ("file:" & tFile) into tScript
   if tScript is empty then throw "reading" && tFile & ":" && the result
   delete line 1 of tScript
   return tScript & return & _Handlers()
end _ScriptOfTheStack

private function _Handlers
   local tMessage, tScript
   repeat for each item tMessage in kMessages
      put "on MESSAGE pWhat" & return & \
            "Told 'MESSAGE', the short name of me, the short name of the target, pWhat" & return & \
            "if Fails('MESSAGE', the short name of me) then get 1 / 0" & return & \
            "pass MESSAGE" & return & \
            "end MESSAGE" & return after tScript
      replace "MESSAGE" with tMessage in tScript
   end repeat
   replace "'" with quote in tScript
   return tScript
end _Handlers

private command _MakeStack
   lock messages
   create invisible stack "Messages"
   set the defaultStack to "Messages"
   set the name of card 1 of stack "Messages" to "one"
   create button "in bg" in card "one" of stack "Messages"
   select empty
   group button "in bg" of card "one" of stack "Messages"
   set the name of the long owner of button "in bg" of card "one" of stack "Messages" to "bg"
   set the backgroundBehavior of group "bg" of card "one" of stack "Messages" to true
   create card "two" in stack "Messages"
   remove group "bg" from card "two" of stack "Messages"
   go card "one" of stack "Messages"

   set the script of card "one" of stack "Messages" to _Handlers()
   set the script of card "two" of stack "Messages" to _Handlers()
   set the script of group "bg" of card "one" of stack "Messages" to _Handlers()
   set the script of stack "Messages" to _ScriptOfTheStack()
   if the result is not empty then throw "the stack's script:" && the result

   put the tempName & ".livecode" into sFile
   save stack "Messages" as sFile
   if the result is not empty then throw "saving the stack:" && the result
   delete stack "Messages"
   unlock messages
end _MakeStack

private function _Options
   if the environment contains "command line" then return "-ui"
   return empty
end _Options

-- Runs the stack, with an error in one message of one object ("none none" for
-- none). Returns a line for each step, and in it an item for each message.
private function _Run pFails, pSteps
   local tOutput, tLine, tStep, tArguments, tFailed
   put pFails into tArguments
   repeat for each item tStep in pSteps
      replace space with "_" in tStep
      put space & tStep after tArguments
   end repeat
   TestRunStack _Options(), sFile, tArguments
   if the result is not empty then put return & "= status" && line 1 of the result after it
   TestDiagnostic it

   -- (Not what the engine itself writes of the error. That stands on a line of its
   -- own, or on Windows after the "!" of the script that failed)
   put "start" into tOutput
   repeat for each line tLine in it
      put offset(" !", tLine) into tFailed
      if tFailed > 0 then delete char tFailed + 2 to -1 of tLine
      if tLine begins with "= " then
         put return & char 3 to -1 of tLine after tOutput
      else if word 1 of tLine is among the items of kMessages then
         put comma & tLine after tOutput
      end if
   end repeat
   return tOutput
end _Run

-- Each message without its way, but with "!" when a script failed
private function _WithoutWays pOutput
   local tLine, tItem, tShort
   repeat for each line tLine in pOutput
      put item 1 of tLine & ":" after tShort
      repeat for each item tItem in item 2 to -1 of tLine
         put space & char 1 to (offset(":", tItem) - 1) of tItem after tShort
         if tItem ends with "!" then put "!" after tShort
         put comma after tShort
      end repeat
      if char -1 of tShort is comma then delete char -1 of tShort
      put return after tShort
   end repeat
   delete char -1 of tShort
   return tShort
end _WithoutWays

-- The messages up to the one that fails
private function _UpTo pMessage, pMessages
   local tItem, tUpTo
   repeat for each item tItem in pMessages
      put tItem & comma after tUpTo
      if word 1 to 2 of tItem is pMessage then return char 1 to -2 of tUpTo & "!"
   end repeat
   return "no such message"
end _UpTo

private command _AssertRun pDescription, pFails, pSteps, pExpected
   TestAssertIs pDescription, _WithoutWays(_Run(pFails, pSteps)), pExpected
end _AssertRun

on TestTheOrder
   _AssertRun "without an error", "none none", "go card two,go card one,create card,delete this card", \
         "start:" && kStart & return & \
         "go card two (at one): closeCard one, closeControl bg, closeBackground one of bg, preOpenCard two, openCard two" & return & \
         "go card one (at two): closeCard two, preOpenBackground one of bg, preOpenControl bg, preOpenCard one, openBackground one of bg, openControl bg, openCard one" & return & \
         "create card (at one): closeCard one, preOpenCard new, openCard new, newCard new" & return & \
         "delete this card (at new): closeCard new, deleteCard new, closeControl bg, preOpenCard two, openCard two" & return & \
         "quit (at two): shutDownRequest two, shutDown two, closeCard two, closeStack two"
end TestTheOrder

-- From the object that it is sent to, a message goes to what that is on, as long
-- as the scripts pass it
on TestTheWays
   local tOutput
   put _Run("none none", "go card two,go card one,create card") into tOutput

   TestAssertIs "card one's", item 6 of line 1 of tOutput, "preOpenCard one: one bg Messages"
   TestAssertIs "of the background", item 5 of line 1 of tOutput, "preOpenControl bg: bg one Messages"
   TestAssertIs "about the background", item 4 of line 1 of tOutput, "preOpenBackground one of bg: one bg Messages"
   TestAssertIs "the stack's", item 3 of line 1 of tOutput, "preOpenStack one: one bg Messages"
   TestAssertIs "startUp", item 2 of line 1 of tOutput, "startUp one: one bg Messages"
   TestAssertIs "of a card without the background", item -1 of line 2 of tOutput, "openCard two: two Messages"
   TestAssertIs "of a new card with it", item -1 of line 4 of tOutput, "newCard new: bg Messages"
   TestAssertIs "shutDown", item 3 of line 5 of tOutput, "shutDown new: bg Messages"
end TestTheWays

-- An error ends the way of its message, too
on TestErrorEndsTheWay
   local tOutput
   put _Run("openCard bg", "") into tOutput
   TestAssertIs "of openCard", item -1 of line 1 of tOutput, "openCard one: one bg !"
end TestErrorEndsTheWay

-- Without windows nobody is there to see what is wrong, and the engine quits
on TestErrorInStartUp
   TestSkipIfNot "environment", "command line,server command line,development command line,helper command line"
   TestAssertIs "startUp", _Run("startUp one", "go card two"), "start" & return & "status 1"
end TestErrorInStartUp

-- The stack is open all the same, but what is left of the messages about that
-- does not come
on TestErrorsWhileOpening
   local tMessage
   repeat for each item tMessage in "preOpenStack one,preOpenBackground one,preOpenControl bg,preOpenCard one,openStack one,openBackground one,openControl bg,openCard one"
      _AssertRun tMessage, tMessage, "", \
            "start:" && _UpTo(tMessage, kStart) & return & \
            "quit (at one):" && kQuit
   end repeat
end TestErrorsWhileOpening

-- The stack stays at its card. (So the same script fails again when it quits)
on TestErrorsWhenLeavingACard
   _AssertRun "closeCard", "closeCard one", "go card two", \
         "start:" && kStart & return & \
         "go card two (at one): closeCard one!" & return & \
         "quit (at one): shutDownRequest one, shutDown one, closeCard one!, closeControl bg, closeBackground one of bg, closeStack one"
   _AssertRun "closeControl", "closeControl bg", "go card two", \
         "start:" && kStart & return & \
         "go card two (at one): closeCard one, closeControl bg!" & return & \
         "quit (at one): shutDownRequest one, shutDown one, closeCard one, closeControl bg!, closeStack one"
   _AssertRun "closeBackground", "closeBackground one", "go card two", \
         "start:" && kStart & return & \
         "go card two (at one): closeCard one, closeControl bg, closeBackground one of bg!" & return & \
         "quit (at one): shutDownRequest one, shutDown one, closeCard one, closeControl bg, closeBackground one of bg!, closeStack one"
end TestErrorsWhenLeavingACard

-- It is at the other card all the same
on TestErrorsWhenComingToACard
   _AssertRun "preOpenCard", "preOpenCard two", "go card two", \
         "start:" && kStart & return & \
         "go card two (at one): closeCard one, closeControl bg, closeBackground one of bg, preOpenCard two!" & return & \
         "quit (at two): shutDownRequest two, shutDown two, closeCard two, closeStack two"
   _AssertRun "openCard", "openCard two", "go card two", \
         "start:" && kStart & return & \
         "go card two (at one): closeCard one, closeControl bg, closeBackground one of bg, preOpenCard two, openCard two!" & return & \
         "quit (at two): shutDownRequest two, shutDown two, closeCard two, closeStack two"
end TestErrorsWhenComingToACard

-- The card is made in any case, but the stack may not come to it
on TestErrorsWhenMakingACard
   _AssertRun "closeCard", "closeCard one", "create card", \
         "start:" && kStart & return & \
         "create card (at one): closeCard one!, newCard new" & return & \
         "quit (at one): shutDownRequest one, shutDown one, closeCard one!, closeControl bg, closeBackground one of bg, closeStack one"
   _AssertRun "newCard", "newCard bg", "create card", \
         "start:" && kStart & return & \
         "create card (at one): closeCard one, preOpenCard new, openCard new, newCard new!" & return & \
         "quit (at new): shutDownRequest new, shutDown new, closeCard new, closeControl bg, closeBackground new of bg, closeStack new"
end TestErrorsWhenMakingACard

-- An error does not keep a card that is deleted, nor the stack at that card
on TestErrorsWhenDeletingACard
   _AssertRun "closeCard", "closeCard two", "go card two,delete this card", \
         "start:" && kStart & return & \
         "go card two (at one): closeCard one, closeControl bg, closeBackground one of bg, preOpenCard two, openCard two" & return & \
         "delete this card (at two): closeCard two!, deleteCard two, preOpenBackground one of bg, preOpenControl bg, preOpenCard one, openBackground one of bg, openControl bg, openCard one" & return & \
         "quit (at one):" && kQuit
   _AssertRun "deleteCard", "deleteCard two", "go card two,delete this card", \
         "start:" && kStart & return & \
         "go card two (at one): closeCard one, closeControl bg, closeBackground one of bg, preOpenCard two, openCard two" & return & \
         "delete this card (at two): closeCard two, deleteCard two!, preOpenBackground one of bg, preOpenControl bg, preOpenCard one, openBackground one of bg, openControl bg, openCard one" & return & \
         "quit (at one):" && kQuit
   _AssertRun "closeControl", "closeControl bg", "delete this card", \
         "start:" && kStart & return & \
         "delete this card (at one): closeCard one, deleteCard one, closeControl bg!, preOpenCard two, openCard two" & return & \
         "quit (at two): shutDownRequest two, shutDown two, closeCard two, closeStack two"
end TestErrorsWhenDeletingACard

-- An error in shutDownRequest keeps the engine from quitting, as a handler that
-- does not pass it does. One in the others does not. (It gives up after that:
-- "lock messages" holds back only the first two of what comes when it quits)
on TestErrorsWhenQuitting
   local tMessage, tQuit, tItem
   _AssertRun "shutDownRequest", "shutDownRequest one", "", \
         "start:" && kStart & return & \
         "quit (at one): shutDownRequest one!" & return & \
         "still there (at one): closeCard one, closeControl bg, closeBackground one of bg, closeStack one"

   repeat for each item tMessage in "shutDown one,closeCard one,closeStack one"
      put kQuit into tQuit
      replace tMessage with tMessage & "!" in tQuit
      _AssertRun tMessage, tMessage, "", "start:" && kStart & return & "quit (at one):" && tQuit
   end repeat
   _AssertRun "closeControl", "closeControl bg", "", \
         "start:" && kStart & return & \
         "quit (at one): shutDownRequest one, shutDown one, closeCard one, closeControl bg!, closeStack one"
   _AssertRun "closeBackground", "closeBackground one", "", \
         "start:" && kStart & return & \
         "quit (at one): shutDownRequest one, shutDown one, closeCard one, closeControl bg, closeBackground one of bg!, closeStack one"
end TestErrorsWhenQuitting
