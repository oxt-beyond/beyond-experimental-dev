script "CoreExecutionErrors"
/*
Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT
ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

/*
What a script gets from an error: the text that catch puts into its variable,
the errorDialog message for an error that nothing caught, and what comes of a
script that does not compile.

The text has a line for each step of the way out of the error, the innermost
first: the number of the error, the line and the column of the script (1 for a
command that begins its line), and now and then a word about it. The numbers
never change: scripts and the IDE look them up (the scriptExecutionErrors, the
scriptParsingErrors). Here they are

   153  operator /: divide by zero
   223  put or get: error in expression      (a statement that took a value)
   241  handler: error in statement          (the handler's name)
   353  object name                          (the object that has the handler)
   573  the call of a command of the same script
   219, 395  the call of a function
   529, 675  send, dispatch

The objects are buttons of a stack that each test makes, so that the lines and
columns are those of the few lines that the test gives them.
*/

-- What comes of "get 1 / 0" in line 2 of the message x of button "a"
constant kDivision = "153,2,1; 223,2,1; 241,2,1,x; in button a"

local sSeen

on TestSetup
   create invisible stack "Errors"
   set the defaultStack to "Errors"
   set the script of stack "Errors" to \
         "on errorDialog pWhat, pParsing" & return & \
         "   dispatch" && quote & "Seen" & quote && "to" && the long id of me && \
         "with" && quote & "errorDialog" & quote & ", the long id of the target, pWhat, pParsing" & return & \
         "end errorDialog" & return & \
         "on scriptParsingError pWhat" & return & \
         "   dispatch" && quote & "Seen" & quote && "to" && the long id of me && \
         "with" && quote & "scriptParsingError" & quote & ", the long id of the target, pWhat" & return & \
         "end scriptParsingError"
end TestSetup

on TestTeardown
   if there is a stack "Errors" then delete stack "Errors"
end TestTeardown

-- A line for each message, "errorDialog button "x": <the error>", with what
-- the second parameter has after a bar
on Seen pMessage, pTarget, pWhat, pParsing
   local tLine
   put pMessage && _Name(pTarget) & ":" && _Tidy(pWhat) into tLine
   if pParsing is not empty then put " |" && _Tidy(pParsing) after tLine
   if sSeen is not empty then put return after sSeen
   put tLine after sSeen
end Seen

private function _Name pObject
   return word 1 of the name of pObject && the short name of pObject
end _Name

-- The lines of an error in one line, and names in place of the long ids
private function _Tidy pError
   local tLine, tTidy
   repeat for each line tLine in pError
      if item 1 to 3 of tLine is among the lines of ("353,0,0" & return & "1,0,0") then
         put "in" && _Name(item 4 to -1 of tLine) into tLine
      end if
      if tTidy is not empty then put "; " after tTidy
      put tLine after tTidy
   end repeat
   return tTidy
end _Tidy

-- A button with a script. A bar ends a line of pScript, ' is a quotation mark
-- and ME is this script's object. The result is what is wrong with the script.
private command _Button pName, pScript
   set the caseSensitive to true
   replace "|" with return in pScript
   replace "'" with quote in pScript
   replace "ME" with the long id of me in pScript
   if there is no button pName of card 1 of stack "Errors" then
      create button pName in card 1 of stack "Errors"
   end if
   set the script of button pName of card 1 of stack "Errors" to pScript
   return the result
end _Button

-- What catch gets of a message sent to a button. The last line is that of the
-- send, which is a line of this script.
private function _Caught pMessage, pName
   local tError
   try
      send pMessage to button pName of card 1 of stack "Errors"
   catch tError
      if item 1 of the last line of tError is 529 and \
            item 4 of the last line of tError is word 1 of pMessage then
         delete the last line of tError
      end if
      return _Tidy(tError)
   end try
   return "nothing"
end _Caught

-- What the stack has seen of a message that nothing catches
private function _Uncaught pMessage, pName
   put empty into sSeen
   send pMessage to button pName of card 1 of stack "Errors" in 0 seconds
   _LetThemCome
   return sSeen
end _Uncaught

private command _LetThemCome
   wait 0 seconds with messages
   repeat 100 times
      if the number of lines of the pendingMessages is 0 then exit repeat
      if "errorDialog" is not in the pendingMessages then exit repeat
      wait 1 millisecond with messages
   end repeat
end _LetThemCome

on TestTheWayOutOfAHandler
   _Button "a", "on x|   y|end x|command y|   if true then|      get 1 / 0|   end if|end y"
   TestAssertIs "a command of the same script", _Caught("x", "a"), \
         "153,6,1; 223,6,1; 253,6,1; 241,5,1,y; in button a; 573,2,1,y; 241,2,1,x; in button a"
   _Button "a", "on x|   put 2 + f(3) into tSum|end x|function f pNumber|   return pNumber / 0|end f"
   TestAssertIs "a function of the same script", _Caught("x", "a"), \
         "153,5,1; 511,5,1; 241,5,1,f; in button a;" && \
         "219,2,12,f; 395,2,12; 465,2,12; 241,2,1,x; in button a"

   _Button "a", "on x|   get 1 / 0|end x"
   TestAssertIs "a message", _Caught("x", "a"), kDivision
   _Button "b", "on x|   send 'x' to button 'a'|end x"
   TestAssertIs "of one that another object sent", _Caught("x", "b"), \
         kDivision & "; 529,2,1,x; 241,2,1,x; in button b"
   _Button "b", "on x|   dispatch 'x' to button 'a'|end x"
   TestAssertIs "with dispatch", _Caught("x", "b"), kDivision & "; 675,2,1,x; 241,2,1,x; in button b"
   _Button "b", "on x|   call 'x' of button 'a'|end x"
   TestAssertIs "with call", _Caught("x", "b"), kDivision & "; 529,2,1,x; 241,2,1,x; in button b"
end TestTheWayOutOfAHandler

on TestTheWayOutOfAPropertyHandler
   _Button "a", "getProp cValue|   return 1 / 0|end cValue|" & \
         "setProp cValue pValue|   get pValue / 0|end cValue"
   _Button "b", "on x|   get the cValue of button 'a'|end x|" & \
         "on y|   set the cValue of button 'a' to 5|end y"
   TestAssertIs "getProp", _Caught("x", "b"), \
         "153,2,1; 511,2,1; 241,2,1,cValue; in button a; 456,2,8; 223,2,8; 241,2,1,x; in button b"
   TestAssertIs "setProp", _Caught("y", "b"), \
         "153,5,1; 223,5,1; 241,5,1,cValue; in button a; 449,5,4; 535,5,1; 241,5,1,y; in button b"
end TestTheWayOutOfAPropertyHandler

on TestTheWayOutOfABehavior
   _Button "behavior", "on x|   get 1 / 0|end x"
   _Button "child", empty
   set the behavior of button "child" of stack "Errors" to the long id of button "behavior" of stack "Errors"
   TestAssertIs "the behavior is named", _Caught("x", "child"), \
         "153,2,1; 223,2,1; 241,2,1,x; in button behavior"
   TestAssertIs "the object that has it is the target", _Uncaught("x", "child"), \
         "errorDialog button child: 153,2,1; 223,2,1; 241,2,1,x; in button behavior"
end TestTheWayOutOfABehavior

on TestTheWordAboutAnError
   local tError
   _Button "a", "on x pName|   put 1 into field pName|end x|" & \
         "on y|   noSuchCommand|end y|on z|   get noSuchFunction(1)|end z"
   TestAssertIs "a command that there is not", _Caught("y", "a"), \
         "573,5,1,noSuchCommand; 241,5,1,y; in button a"
   TestAssertIs "a function that there is not", _Caught("z", "a"), \
         "219,8,8,noSuchFunction; 223,8,8; 241,8,1,z; in button a"

   -- Only the first line of it, so that each step is one line
   try
      do "put (" & return & "put 1"
   catch tError
   end try
   TestAssertIs "of a text with lines, one step", the number of lines of tError, 1
   TestAssertIs "and the first line", item 4 to -1 of tError, "put ("
end TestTheWordAboutAnError

on TestALongWayOut
   -- 1,025 lines at most
   local tError, tLimit
   -- (an engine built with ASan needs more than twice as much of the stack for
   -- a call, and would reach its limit before the 400th)
   put the recursionLimit into tLimit
   set the recursionLimit to 2000000
   _Button "a", "on x pTimes|   if pTimes is 0 then get 1 / 0|   x pTimes - 1|end x"
   try
      send "x 400" to button "a" of stack "Errors"
   catch tError
   end try
   TestAssertIs "the number of lines", the number of lines of tError, 1025
   TestAssertIs "it begins as ever", _Tidy(line 1 to 5 of tError), \
         "153,2,19; 223,2,19; 253,2,19; 241,2,1,x; in button a"
   try
      send "x 100" to button "a" of stack "Errors"
   catch tError
   end try
   set the recursionLimit to tLimit
   TestAssertIs "the number of lines of a shorter one", the number of lines of tError, 306
end TestALongWayOut

on TestThrow
   local tError, tThrown, tArray
   put 1 into tArray["a"]
   repeat for each item tThrown in "a word,5,153 1 1,"
      try
         throw tThrown
      catch tError
         TestAssertIs "what is thrown:" && tThrown, tError, tThrown
      end try
   end repeat
   try
      throw "one" & return & "two" & numToCodepoint(0x4E2D)
   catch tError
      TestAssertIs "lines, and letters of any language", tError, "one" & return & "two" & numToCodepoint(0x4E2D)
   end try
   try
      throw tArray
   catch tError
      TestAssertIs "an array is empty", tError, empty
      TestAssert "and is no array", tError is not an array
   end try

   -- The way out of it is not told
   _Button "a", "on x|   get f()|end x|function f|   throw 'mine'|end f"
   TestAssertIs "from a function, of a command, of a send", _Caught("x", "a"), "mine"
   _Button "a", "on x|   try|      get 1 / 0|   catch tError|      throw tError|   end try|end x"
   TestAssertIs "an error that is thrown again", _Caught("x", "a"), "153,3,1; 223,3,1"
end TestThrow

on TestDoAndValue
   local tError
   try
      do "get 1 / 0"
   catch tError
   end try
   TestAssertIs "do, an error while it runs", _CodesOf(tError), "153,223,162"
   try
      do "put ("
   catch tError
   end try
   TestAssertIs "do, a text that does not compile", _CodesOf(tError), "161"
   try
      get value("1 / 0")
   catch tError
   end try
   TestAssertIs "value, an error while it runs", _CodesOf(tError), "153,831,618,223"
   try
      get value("1 +")
   catch tError
   end try
   TestAssertIs "value, a text that does not compile", _CodesOf(tError), "618,223"

   -- When nothing catches it, what is wrong with the text comes with it
   _Button "a", "on x|   do 'put ('|end x"
   TestAssertIs "do, uncaught", _Uncaught("x", "a"), \
         "errorDialog button a: 161,2,1,put (; 241,2,1,x; in button a | 114,1,1; 301,1,1; in button a"
   _Button "a", "on x|   get value('1 +')|end x"
   TestAssertIs "value, uncaught", _Uncaught("x", "a"), \
         "errorDialog button a: 618,2,1,1 +; 223,2,1; 241,2,1,x; in button a | 114,0,1; in button a"
end TestDoAndValue

-- The numbers alone
private function _CodesOf pError
   local tLine, tCodes
   repeat for each line tLine in pError
      put item 1 of tLine & comma after tCodes
   end repeat
   delete the last char of tCodes
   return tCodes
end _CodesOf

on TestACaughtErrorIsGone
   -- Nothing of it is in the next
   local tError
   try
      get 1 / 0
   catch tError
   end try
   try
      put 1 into field "none"
   catch tError
   end try
   TestAssertIs "caught after it", _CodesOf(tError), "89,77"

   _Button "a", "on x|   try|      put 1 into field 'none'|   catch tError|   end try|   get 1 / 0|end x"
   TestAssertIs "not caught after it", _Uncaught("x", "a"), \
         "errorDialog button a: 153,6,1; 223,6,1; 241,6,1,x; in button a"
end TestACaughtErrorIsGone

on TestErrorDialog
   _Button "a", "on x|   get 1 / 0|end x"
   TestAssertIs "the object of the script gets it", _Uncaught("x", "a"), "errorDialog button a:" && kDivision

   -- It is a message of its own, which comes after those that wait already
   _Button "b", "on x|   send 'note' to me in 0 seconds|   get 1 / 0|end x|" & \
         "on note|   dispatch 'Seen' to ME with 'note', the long id of me|end note"
   TestAssertIs "after the messages that were sent before", _Uncaught("x", "b"), \
         "note button b: " & return & "errorDialog button b: 153,3,1; 223,3,1; 241,3,1,x; in button b"

   -- An object can have one of its own
   _Button "a", "on x|   get 1 / 0|end x|on errorDialog pWhat|" & \
         "   dispatch 'Seen' to ME with 'own', the long id of the target, line 1 of pWhat|end errorDialog"
   TestAssertIs "a handler of its own", _Uncaught("x", "a"), "own button a: 153,2,1"
end TestErrorDialog

on TestErrorDialogOfSeveral
   _Button "a", "on x|   get 1 / 0|end x"
   _Button "b", "on x|   throw 'mine'|end x"
   put empty into sSeen
   send "x" to button "a" of stack "Errors" in 0 seconds
   send "x" to button "b" of stack "Errors" in 0 seconds
   send "x" to button "a" of stack "Errors" in 0 seconds
   _LetThemCome
   TestAssertIs "each has its own", sSeen, "errorDialog button a:" && kDivision & return & \
         "errorDialog button b: mine" & return & "errorDialog button a:" && kDivision
end TestErrorDialogOfSeveral

on TestAnErrorInErrorDialog
   -- It is not told again, or this would never end
   _Button "a", "on x|   get 1 / 0|end x|on errorDialog|   put 1 into field 'none'|end errorDialog"
   TestAssertIs "an error in errorDialog", _Uncaught("x", "a"), empty

   _Button "a", "on x|   get 1 / 0|end x"
   TestAssertIs "and the next error is told", _Uncaught("x", "a"), "errorDialog button a:" && kDivision
end TestAnErrorInErrorDialog

-- Without a user interface the engine writes such an error to the terminal. It
-- stayed all the same, and was the beginning of the next one.
on TestAnErrorInAMessageOfTheEngine
   local tError
   _Button "a", "on x|   throw 'mine'|end x"
   set the script of stack "Errors" to the script of stack "Errors" & return & \
         "on openCard" & return & "   get 1 / 0" & return & "end openCard"
   set the defaultStack to "Errors"
   create card
   _LetThemCome
   try
      put 1 into field "none"
   catch tError
   end try
   TestAssertIs "an error that is caught after it", _CodesOf(tError), "89,77"

   create card
   _LetThemCome
   TestAssertIs "one that is told after it", _Uncaught("x", "a"), "errorDialog button a: mine"
end TestAnErrorInAMessageOfTheEngine

-- The runner has a try around each test, so the engine tells nothing of the
-- messages that it sends there. In an engine of its own it does.
on TestErrorsWithNoTryAround
   local tStack, tOptions, tLine, tTold, tWanted
   TestSkipIf "environment", "server"
   put the effective filename of me into tStack
   set the itemDelimiter to slash
   put "_errors.livecodescript" into item -1 of tStack
   if the environment contains "command line" then put "-ui" into tOptions
   TestRunStack tOptions, tStack
   TestDiagnostic it
   repeat for each line tLine in it
      if tLine begins with "> " then put char 3 to -1 of tLine & return after tTold
   end repeat

   put "caught: 89,77" & return into tWanted
   if tOptions is empty then
      -- (with windows the error in openCard is told, once for each of two cards)
      put "errorDialog: 153,223,241,353" & return & "errorDialog: 153,223,241,353" & return after tWanted
   end if
   put "errorDialog: mine" & return & "idle: " & return & \
         "errorDialog: 89,77,241,353" & return & "end: " & return after tWanted
   TestAssertIs "what the scripts got", tTold, tWanted
end TestErrorsWithNoTryAround

on TestThrowThatNothingCatches
   _Button "a", "on x pWhat|   throw pWhat|end x|on y|   throw empty|end y"
   TestAssertIs "a text", _Uncaught("x" && quote & "mine" & quote, "a"), "errorDialog button a: mine"
   TestAssertIs "empty", _Uncaught("y", "a"), "errorDialog button a: "
end TestThrowThatNothingCatches

on TestWhatIsNoError
   local tEnd
   repeat for each item tEnd in "exit x,exit to top,pass x,return 5,return 5 for error"
      _Button "a", "on x|" & tEnd & "|end x"
      TestAssertIs tEnd, _Uncaught("x", "a"), empty
   end repeat
end TestWhatIsNoError

on TestATryAndTheMessagesOfAWait
   -- What fails in a message that comes while a try waits is not the try's
   local tError
   _Button "a", "on x|   get 1 / 0|end x"
   put empty into sSeen
   send "x" to button "a" of stack "Errors" in 0 seconds
   try
      wait 20 milliseconds with messages
      put "nothing" into tError
   catch tError
   end try
   _LetThemCome
   TestAssertIs "caught", tError, "nothing"
   TestAssertIs "told", sSeen, "errorDialog button a:" && kDivision
end TestATryAndTheMessagesOfAWait

on TestLockErrorDialogs
   -- (the test runner has locked them)
   unlock error dialogs
   TestAssertIs "at first", the lockErrorDialogs, false
   lock error dialogs
   TestAssertIs "lock error dialogs", the lockErrorDialogs, true
   unlock error dialogs
   TestAssertIs "unlock error dialogs", the lockErrorDialogs, false
   set the lockErrorDialogs to true
   TestAssertIs "the property", the lockErrorDialogs, true

   -- A message that comes while this waits starts afresh
   _Button "a", "on x|   get 1 / 0|end x"
   TestAssertIs "a message of its own is not in the lock", _Uncaught("x", "a"), \
         "errorDialog button a:" && kDivision
   TestAssertIs "which is on again after the wait", the lockErrorDialogs, true
end TestLockErrorDialogs

on TestAScriptThatDoesNotCompile
   local tScript, tError
   put "on x" & return & "   put (" & return & "end x" into tScript
   _Button "a", tScript
   put the result into tError
   TestAssertIs "what is wrong with it", _Tidy(tError), "114,2,4; 301,2,4; 166,2,4; 165,2,4"
   TestAssertIs "it is there all the same", the script of button "a" of stack "Errors", tScript & return
   TestAssertIs "and does nothing", _Caught("x", "a"), "573,2,1,x; 241,2,1,message"
   dispatch "x" to button "a" of stack "Errors"
   TestAssertIs "nor for dispatch", it, "unhandled"
   TestAssertIs "nor later", _Uncaught("x", "a"), empty
   _Button "a", "on x|   throw 1|end x"
   TestAssertIs "until it compiles", the result & _Caught("x", "a"), "1"

   _Button "a", "on x|end y"
   TestAssertIs "an end of another name", _Tidy(the result), "167,2,1,y; 165,2,1,y"
   _Button "a", "on x|   repeat 3|end x"
   TestAssertIs "a repeat with no end", _Tidy(the result), "339,3,1; 166,3,1; 165,3,1"
   _Button "a", "a line of its own"
   TestAssertIs "a line in no handler", _Tidy(the result), empty
end TestAScriptThatDoesNotCompile

-- A stack in a file, with buttons whose scripts do not compile
private command _StackWithABadScript pFile
   local tMessages
   put the lockMessages into tMessages
   lock messages
   create invisible stack "Bad"
   create button "bad" in card 1 of stack "Bad"
   set the script of button "bad" of stack "Bad" to "on x" & return & "   put (" & return & "end x"
   create button "as bad" in card 1 of stack "Bad"
   set the script of button "as bad" of stack "Bad" to the script of button "bad" of stack "Bad"
   save stack "Bad" as pFile
   delete stack "Bad"
   set the lockMessages to tMessages
   set the defaultStack to "Errors"
end _StackWithABadScript

on TestScriptParsingError
   TestSkipIfNot "write"
   local tFile
   put the tempName into tFile
   _StackWithABadScript tFile
   put empty into sSeen
   go invisible stack tFile
   set the script of stack "Bad" to the script of stack "Errors"
   put empty into sSeen
   dispatch "x" to button "bad" of stack "Bad"
   TestAssertIs "when it is first used", sSeen, \
         "scriptParsingError button bad: 114,2,4; 301,2,4; 166,2,4; 165,2,4; in button bad"
   put empty into sSeen
   dispatch "x" to button "bad" of stack "Bad"
   TestAssertIs "and only then", sSeen, empty
   delete stack "Bad"
   delete file tFile
end TestScriptParsingError

on TestAnErrorAfterAScriptThatDoesNotCompile
   -- What is wrong with one script is not told of another, nor with an error of
   -- another object
   TestSkipIfNot "write"
   local tFile
   put the tempName into tFile
   _StackWithABadScript tFile
   go invisible stack tFile
   get the revAvailableHandlers of button "bad" of stack "Bad"
   TestAssertIs "a script that does not compile has no handlers", it, empty
   _Button "a", "on x|   get 1 / 0|end x"
   TestAssertIs "nothing is wrong with the next script", _Tidy(the result), empty
   get the revAvailableHandlers of button "as bad" of stack "Bad"
   TestAssertIs "the error of another object", _Uncaught("x", "a"), "errorDialog button a:" && kDivision
   delete stack "Bad"
   delete file tFile
end TestAnErrorAfterAScriptThatDoesNotCompile
