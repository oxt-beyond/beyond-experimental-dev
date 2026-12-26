script "CoreEngineDebugger"
/*
Copyright (C) 2016 LiveCode Ltd.

This file is part of LiveCode.

LiveCode is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

LiveCode is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with LiveCode.  If not see <http://www.gnu.org/licenses/>.  */

on TestWatchedVariables
   TestAssert "watchedVariables initially empty", the watchedVariables is empty
   
   local tWatches
   put ",,someVar,someVar is true" into tWatches
   set the watchedVariables to tWatches
   TestAssert "watchedVariables global round trips", the watchedVariables is tWatches
   
   set the watchedVariables to empty
   TestAssert "watchedVariables clears", the watchedVariables is empty
   
   put the long id of me,",someVar,someVar is true" into tWatches
   set the watchedVariables to tWatches
   TestAssert "watchedVariables script local round trips", the watchedVariables is tWatches
   
   put the long id of me,"someHandler,someVar,someVar is true" into tWatches
   set the watchedVariables to tWatches
   TestAssert "watchedVariables handler local round trips", the watchedVariables is tWatches
end TestWatchedVariables

on TestProperties
   -- What they are as long as no debugger has set them
   TestAssertIs "the traceAbort at first", the traceAbort, false
   TestAssertIs "the traceReturn at first", the traceReturn, true
   TestAssertIs "the traceDelay at first", the traceDelay, 500
   TestAssertIs "the traceUntil at first", the traceUntil, 65535
   TestAssertIs "the traceStack at first", the traceStack, empty
   TestAssertIs "the messageMessages at first", the messageMessages, false
   TestAssertIs "the logMessage at first", the logMessage, "log"
   TestAssertIs "the breakpoints at first", the breakpoints, empty
   TestAssertIs "the debugContext at first", the debugContext, empty

   set the traceAbort to true
   TestAssertIs "the traceAbort", the traceAbort, true
   set the traceAbort to false
   set the traceReturn to false
   TestAssertIs "the traceReturn", the traceReturn, false
   set the traceReturn to true
   set the traceDelay to 250
   TestAssertIs "the traceDelay", the traceDelay, 250
   set the traceUntil to 3
   TestAssertIs "the traceUntil", the traceUntil, 3
   set the traceUntil to 65535
   set the logMessage to "note"
   TestAssertIs "the logMessage", the logMessage, "note"
end TestProperties

on _SetTheTraceStack pName
   set the traceStack to pName
end _SetTheTraceStack

on TestTraceStack
   create invisible stack "Traced"
   set the traceStack to "Traced"
   TestAssertIs "the traceStack is a stack's name", the traceStack, "stack " & quote & "Traced" & quote

   local tError
   try
      _SetTheTraceStack "there is none"
   catch tError
   end try
   TestAssert "no other stack will do", tError is not empty
   TestAssertIs "and it stays what it was", the traceStack, "stack " & quote & "Traced" & quote

   delete stack "Traced"
   TestAssertIs "a stack that is gone is not traced", the traceStack, empty
   set the traceStack to empty
end TestTraceStack

on TestBreakpoints
   local tButton, tCard
   create invisible stack "Broken"
   create button "b" in card 1 of stack "Broken"
   put the long id of it into tButton
   put the long id of card 1 of stack "Broken" into tCard

   set the breakpoints to tButton & ",3" & return & tCard & ",12,some words, and more"
   TestAssertIs "the breakpoints, and what is written behind them", the breakpoints, \
         tButton & ",3" & return & tCard & ",12,some words, and more"

   -- What is no object, or has no line, is left out
   set the breakpoints to "nonsense,3" & return & ",3" & return & "3" & return & tButton & return & \
         tButton & ",0" & return & tButton & ",x" & return & tCard & ",4"
   TestAssertIs "only what can be a breakpoint is one", the breakpoints, tCard & ",4"

   set the breakpoints to tButton & ",3" & return & tCard & ",4"
   delete button "b" of card 1 of stack "Broken"
   TestAssertIs "an object that is gone has none", the breakpoints, tCard & ",4"

   set the breakpoints to empty
   TestAssertIs "none", the breakpoints, empty
   delete stack "Broken"
end TestBreakpoints
