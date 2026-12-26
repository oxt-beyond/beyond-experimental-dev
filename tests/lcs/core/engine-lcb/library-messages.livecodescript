script "CoreEngineLcbLibraryMessages"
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
A message may lead to a handler of an extension library although no script has called: the
engine sends it when its time has come ("send ... in 0 milliseconds"), or a handler sends it
that the engine itself has called. For the library the object that the message is for has
called, then. The engine crashed as soon as the handler had a parameter that is no text, got
too few or too many of them, asked for "the caller" or had an error. LiveCode 9.6.3 did too.
*/

on TestSetup
   TestSkipIfNot "lcb"
end TestSetup

private function _Beside pName
   local tPath
   put the effective filename of me into tPath
   set the itemDelimiter to slash
   put pName into item -1 of tPath
   return tPath
end _Beside

-- What _library-messages.livecodescript writes when the message comes as pHow says, on one line
private function _Run pHow, pMessage
   local tArguments, tOutput
   repeat for each line tArgument in \
         TestGetBuiltBytecodeFile("_library_messages") & return & \
         TestGetBuiltBytecodeFile("_widget_caller") & return & pHow & return & pMessage
      put quote & tArgument & quote & space after tArguments
   end repeat
   TestRunStack "-ui", _Beside("_library-messages.livecodescript"), tArguments
   put it into tOutput
   if the result is not empty then put "status" && the result & return before tOutput
   replace numToChar(13) with empty in tOutput
   -- (What the engine says of an error on stderr, for someone at a terminal)
   filter tOutput without "*: Script execution error at line *"
   put word 1 to -1 of tOutput into tOutput
   replace return with " / " in tOutput
   return tOutput
end _Run

private command _AssertGot pWhat, pMessage, pGot
   TestAssertIs pWhat & ", sent by the engine", _Run("sendLater", pMessage), pGot
   TestAssertIs pWhat & ", sent by a handler that the engine has called", _Run("sendNow", pMessage), pGot
end _AssertGot

-- The number of the error comes first, and then what the library has got
private command _AssertRanInto pWhat, pRan, pError, pGot
   TestDiagnostic pWhat & ":" && pRan
   TestAssert pWhat, word 1 of pRan is "error:" and TestErrorMatches(word 2 of pRan, pError)
   TestAssertIs pWhat & ": what the library got", word 3 to -1 of pRan, word 1 to -1 of ("/ got:" && pGot)
end _AssertRanInto

private command _AssertError pWhat, pMessage, pError, pGot
   _AssertRanInto pWhat & ", sent by the engine", _Run("sendLater", pMessage), pError, pGot
   _AssertRanInto pWhat & ", sent by a handler that the engine has called", _Run("sendNow", pMessage), \
         pError, pGot
end _AssertError

on TestMessageWithoutParameters
   _AssertGot "a message with no parameter", "TestLibraryMessageNothing", "got: nothing."
end TestMessageWithoutParameters

on TestMessageWithParameters
   _AssertGot "a text", "TestLibraryMessageText 5", "got: text 5."
   _AssertGot "a number", "TestLibraryMessageNumber 5", "got: number 6."
   _AssertGot "a boolean", "TestLibraryMessageBoolean true", "got: yes."
   _AssertGot "a parameter that gets a value", "TestLibraryMessageGives tVariable", "got: gives."
end TestMessageWithParameters

on TestMessageWithTheWrongParameters
   _AssertError "too few parameters", "TestLibraryMessageNumber", "EE_INVOKE_TOOFEWARGS"
   _AssertError "too many parameters", "TestLibraryMessageNothing 5", "EE_INVOKE_TOOMANYARGS"
   _AssertError "no number", "TestLibraryMessageNumber abc", "EE_INVOKE_TYPEERROR"
end TestMessageWithTheWrongParameters

on TestMessageToAHandlerWithAnError
   _AssertError "an error of the library's own", "TestLibraryMessageThrow", \
         "EE_EXTENSION_ERROR_DOMAIN", "throws."
end TestMessageToAHandlerWithAnError

on TestCallerOfAMessage
   _AssertGot "the caller", "TestLibraryMessageTellCaller told", "told: Addressee / got: tells."
end TestCallerOfAMessage

-- "the caller" is who has called by a command, a function or "dispatch". "send" does not
-- change that: for what it leads to, it is whoever has called the handler with the "send"
on TestSendDoesNotChangeTheCaller
   TestLoadAuxiliaryExtension "_library_messages"
   create stack "Library Messages"
   set the defaultStack to "Library Messages"
   repeat for each item tName in "Outer,Inner"
      create button tName
      set the behavior of it to the long id of me
   end repeat

   dispatch "CallInner" to button "Outer" with "by send"
   TestAssertIs "send", the uTold of stack "Library Messages", "Outer"
   dispatch "CallInner" to button "Outer" with "by dispatch"
   TestAssertIs "dispatch", the uTold of stack "Library Messages", "Inner"
   dispatch "CallInner" to button "Outer" with "by its name"
   TestAssertIs "a command", the uTold of stack "Library Messages", "Inner"
   dispatch "CallInner" to button "Outer" with "as a function"
   TestAssertIs "a function", the uTold of stack "Library Messages", "Inner"
end TestSendDoesNotChangeTheCaller

-- (These are the buttons', whose behavior this stack is)
on CallInner pHow
   dispatch "TellCaller" to button "Inner" of this stack with pHow
end CallInner

on TellCaller pHow
   switch pHow
      case "by send"
         send "TestLibraryMessageTellCaller NoteTarget" to me
         break
      case "by dispatch"
         dispatch "TestLibraryMessageTellCaller" to me with "NoteTarget"
         break
      case "by its name"
         TestLibraryMessageTellCaller "NoteTarget"
         break
      case "as a function"
         get TestLibraryMessageTellCaller("NoteTarget")
         break
   end switch
end TellCaller

on NoteTarget
   set the uTold of this stack to the short name of the target
end NoteTarget

-- Nobody has called a widget whose time has come, or whose property a script reads
on TestCallerInAWidget
   _AssertRanInto "in a property", _Run("askWidget", "callerTold"), "EE_EXTENSION_ERROR_DOMAIN"
   _AssertRanInto "in OnTimer", _Run("askWidget", "timerStarted"), "EE_EXTENSION_ERROR_DOMAIN"
end TestCallerInAWidget

-- An error that "try" has caught stopped another script: the one that had called the script
-- with the "try" by "dispatch"
on TestCaughtErrorStopsNoOtherScript
   TestLoadAuxiliaryExtension "_library_messages"
   local tSteps
   dispatch "CatchesAnError" to me
   put "after dispatch" into tSteps
   CatchesAnError
   put ", after a command" after tSteps
   get CatchingAnError()
   put ", after a function" after tSteps
   dispatch function "CatchingAnError" to me
   put ", after dispatch function" after tSteps
   TestAssertIs "the script that has called goes on", tSteps, \
         "after dispatch, after a command, after a function, after dispatch function"
end TestCaughtErrorStopsNoOtherScript

on CatchesAnError
   try
      send "TestLibraryMessageNumber abc" to me
   catch tError
      TestAssert "the error is caught", TestErrorMatches(tError, "EE_INVOKE_TYPEERROR")
   end try
end CatchesAnError

function CatchingAnError
   CatchesAnError
   return true
end CatchingAnError

-- And so did an error in a message that had come while a handler waited
on TestErrorOfAMessageStopsNoOtherScript
   TestLoadAuxiliaryExtension "_library_messages"
   dispatch "WaitsForAMessage" to me
   TestAssert "the script that has called goes on", true
end TestErrorOfAMessageStopsNoOtherScript

on WaitsForAMessage
   send "TestLibraryMessageNumber abc" to me in 0 milliseconds
   wait for messages
   TestAssertErrorDialog "the error is told", "EE_INVOKE_TYPEERROR"
end WaitsForAMessage
