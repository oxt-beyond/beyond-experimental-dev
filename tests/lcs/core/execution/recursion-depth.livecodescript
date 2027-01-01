script "CoreExecutionRecursionDepth"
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
The engine stops handlers that call each other without end when its own
stack holds more than the recursionLimit, 400000 bytes unless a script sets
it. How many calls that is depends on how much of the stack the engine's
functions take for one, so it changes with the engine's source and with the
compiler that made it: Visual Studio 2022's stopped scripts up to a quarter
sooner than Visual Studio 2017's, until the functions that a call goes
through were made to take less (OXT_NOT_DURING_CALLS in engine/src/exec.h).

A script that calls itself, to go through folders in folders for example,
must not stop sooner than it did. These tests run the 40 cases of
_recursion-depth.livecodescript in an engine of their own and hold how deep
each goes to what it was before.

If a change makes one fail, find which function of the engine takes more of
the stack than it did (a variable that is large, or a function that the
compiler now makes part of the one that runs the script) and move what the
call does not need while it runs into a function of its own. Two causes are
Visual C++'s, as C++17: a structure that a call is given by value, beside an
argument that takes a call of its own to work out (work that one out first,
as OXTChunk::getsetcustomprop does), and a small function that it leaves out of
its caller (OXT_PART_OF_CALLS in engine/src/exec.h). An engine made to be
debugged (BUILDTYPE=Debug) takes more for every function, and fails the first
test.
*/

-- The case, and how deep it went at the recursionLimit an engine starts
-- with: in LiveCode 9.6.3 for Windows, 64-bit and 32-bit, and in OXT-Beyond
-- 0.2.9 for Linux, 64-bit and 32-bit
private function depthsBefore
   local tDepths
   put "command,426,921,458,538" & return after tDepths
   put "function,353,759,380,467" & return after tDepths
   put "private function,433,921,467,604" & return after tDepths
   put "in blocks,199,444,236,230" & return after tDepths
   put "in an expression,213,415,240,266" & return after tDepths
   put "ref parameters,426,921,458,538" & return after tDepths
   put "array elements,426,921,458,538" & return after tDepths
   put "send,379,801,379,466" & return after tDepths
   put "dispatch,411,903,433,526" & return after tDepths
   put "dispatch function,411,903,433,526" & return after tDepths
   put "call,379,801,379,466" & return after tDepths
   put "library,425,920,456,537" & return after tDepths
   put "getProp,300,654,271,399" & return after tDepths
   put "setProp,290,602,271,380" & return after tDepths
   put "do,278,582,265,354" & return after tDepths
   put "value,250,553,278,349" & return after tDepths
   put "merge,217,483,233,302" & return after tDepths
   put "custom sort,238,510,260,318" & return after tDepths
   put "filter where,164,352,176,207" & return after tDepths
   put "behavior,397,856,411,494" & return after tDepths
   put "try and catch,358,802,380,435" & return after tDepths
   put "chunks,287,626,330,406" & return after tDepths
   put "each,301,650,325,370" & return after tDepths
   put "with,309,650,343,370" & return after tDepths
   put "folder walk,201,448,236,264" & return after tDepths
   put "if,305,701,364,406" & return after tDepths
   put "repeat while,294,696,353,381" & return after tDepths
   put "number of,233,505,269,339" & return after tDepths
   put "chunk number,250,538,298,370" & return after tDepths
   put "chunk of a property,171,374,192,266" & return after tDepths
   put "into a chunk,247,556,291,339" & return after tDepths
   put "into a field,215,495,266,335" & return after tDepths
   put "into an element,211,498,252,318" & return after tDepths
   put "getProp array,300,654,271,399" & return after tDepths
   put "setProp array,290,602,271,386" & return after tDepths
   put "getProp markdownText,300,654,261,402" & return after tDepths
   put "setProp markdownText,290,602,262,371" & return after tDepths
   put "menuPick,192,369,182,242" & return after tDepths
   put "scrollbarDrag,202,383,187,244" & return after tDepths
   put "go card,283,595,312,353" & return after tDepths
   return tDepths
end depthsBefore

on TestRecursionDepth
   local tEngine, tPart, tNow, tRow, tCase, tLeast, tShown
   if $ASAN_OPTIONS is not empty then
      throw "SKIP an engine built with AddressSanitizer takes more of the stack for every function"
   end if

   -- The column of depthsBefore: 64-bit or 32-bit, or its own
   put 2 into tEngine
   if the processor is among the items of "x86,arm" then
      put 3 into tEngine
   end if
   put 1 into tPart
   if the platform is "linux" and the processor is "x86_64" then
      put 4 into tEngine
   else if the platform is "linux" and the processor is "x86" then
      put 5 into tEngine
   else if the platform is not "win32" then
      -- What an engine for this one gave was not measured: it is held to
      -- three quarters of what LiveCode's gave on Windows
      put 0.75 into tPart
   end if

   put depthsNow() into tNow
   repeat for each line tRow in depthsBefore()
      put item 1 of tRow into tCase
      put trunc(tPart * item tEngine of tRow) into tLeast
      TestAssert tCase & ": calls go" && tLeast && "deep or deeper", \
            tNow[tCase]["depth"] is a number and tNow[tCase]["depth"] >= tLeast
      put comma && tCase && tNow[tCase]["depth"] && "(" & tLeast & ")" after tShown
   end repeat
   TestDiagnostic "deep (at least), on" && the platform && the processor & ":" && \
         char 3 to -1 of tShown
end TestRecursionDepth

on TestRecursionLimit
   local tNow, tCase, tDepth
   put depthsNow() into tNow
   TestAssert "the recursionLimit is 400000 unless a script sets it", \
         tNow["recursionLimit"]["depth"] is 400000

   -- (merge gives the text without the value where an expression fails, sort
   -- and filter have an error of their own there, and setting the menuHistory
   -- or going to a card has none when menuPick or openCard stops)
   repeat for each item tCase in "command,function,private function,in blocks,in an expression,ref parameters,array elements,send,dispatch,dispatch function,call,library,getProp,setProp,do,value,behavior,chunks,each,with,folder walk,if,repeat while,number of,chunk number,chunk of a property,into a chunk,into a field,into an element,getProp array,setProp array,getProp markdownText,setProp markdownText,scrollbarDrag"
      TestAssert tCase & ": calls without end stop with the recursionLimit's error", \
            tNow[tCase]["error"] is 2
   end repeat

   put tNow["command"]["depth"] into tDepth
   TestAssert "half the recursionLimit is about half as deep", \
         abs(tNow["command, half"]["depth"] / tDepth - 0.5) < 0.05
   TestAssert "twice the recursionLimit is about twice as deep", \
         abs(tNow["command, twice"]["depth"] / tDepth - 2) < 0.1
   TestAssert "the recursionLimit put back is as deep as it was", \
         abs(tNow["command, again"]["depth"] - tDepth) <= 1
end TestRecursionLimit

-- The same cases in the engine that runs the tests. This is how the web
-- engine, which cannot start another, runs them. A browser has a stack of its
-- own, and most of the cases fill that before the engine's comes to the
-- recursionLimit. A page whose stack is full loses the engine, so handlers
-- are stopped before that, with the same error (engine/src/em-callstack.cpp).
-- How deep they go then depends on the browser: in Chrome, more than twice as
-- deep as this asks.
on TestRecursionInThisEngine
   local tRow, tCase, tNow, tLimit, tDepth
   if $ASAN_OPTIONS is not empty then
      throw "SKIP an engine built with AddressSanitizer takes more of the stack for every function"
   end if

   useCases
   set the itemDelimiter to comma
   repeat for each line tRow in depthsBefore()
      put item 1 of tRow into tCase
      put depthOf(tCase) into tNow
      if tCase is among the items of "merge,custom sort,filter where,menuPick,go card" then
         TestAssert tCase & ": calls without end come back in this engine", \
               word 1 of tNow > 0
      else
         TestAssertIs tCase & ": calls without end stop with the recursionLimit's error in this engine", \
               word -1 of tNow, 2
      end if
      TestAssert tCase & ": calls go 75 deep or deeper in this engine", word 1 of tNow >= 75
      put comma && tCase && word 1 of tNow after tDepth
   end repeat
   TestDiagnostic "deep in this engine, on" && the platform & ":" && char 3 to -1 of tDepth

   put the recursionLimit into tLimit
   put word 1 of depthOf("command") into tDepth
   set the recursionLimit to tLimit div 4
   put depthOf("command") into tNow
   set the recursionLimit to tLimit
   TestAssert "a lower recursionLimit stops them sooner in this engine", \
         word 1 of tNow < tDepth and word -1 of tNow is 2
   doNotUseCases
end TestRecursionInThisEngine

-- A recursionLimit that is as large as the stack, or larger, is none: what stops the
-- handlers then is that the stack is nearly full. (On Windows the recursionLimit is never
-- more than the stack less 64 KB.)
on TestRecursionToTheEndOfTheStack
   local tRow, tCase, tNow, tLimit, tDepths, tShown
   useCases
   put the recursionLimit into tLimit
   set the itemDelimiter to comma
   repeat for each line tRow in depthsBefore()
      put item 1 of tRow into tCase
      -- (the time for this one grows with the square of the depth)
      if tCase is "array elements" then
         next repeat
      end if
      set the recursionLimit to 4294967295
      put depthOf(tCase) into tNow
      set the recursionLimit to tLimit
      if tCase is among the items of "merge,custom sort,filter where,menuPick,go card" then
         TestAssert tCase & ": calls without end come back before the stack is full", word 1 of tNow > 0
      else
         TestAssertIs tCase & ": calls without end stop with the recursionLimit's error before the stack is full", \
               word -1 of tNow, 2
      end if
      put word 1 of tNow into tDepths[tCase]
      put comma && tCase && word 1 of tNow after tShown
   end repeat
   TestDiagnostic "deep in all of the stack, on" && the platform & ":" && char 3 to -1 of tShown

   -- (In a page the browser's stack is full at less than the recursionLimit.)
   put depthOf("command") into tNow
   if the platform is not "HTML5" then
      TestAssert "they can go deeper than the recursionLimit that an engine starts with", \
            tDepths["command"] > word 1 of tNow
   end if
   TestAssertIs "and the recursionLimit holds again", word -1 of tNow, 2
   doNotUseCases
end TestRecursionToTheEndOfTheStack

local sWaitDepth

-- The web engine gives the browser its turn when a handler waits: the engine's
-- functions are off the browser's stack then, and can take more of it when
-- they are back
on TestRecursionWithWaits
   local tError
   put "none" into tError
   put 0 into sWaitDepth
   try
      waitsNowAndThen
   catch tError
   end try
   TestAssertIs "handlers that wait and call each other without end stop with the recursionLimit's error", \
         item 1 of line 1 of tError, 2
   TestDiagnostic "deep with waits:" && sWaitDepth
end TestRecursionWithWaits

command waitsNowAndThen
   add 1 to sWaitDepth
   if sWaitDepth mod 50 is 0 then
      wait 1 millisecond with messages
   end if
   waitsNowAndThen
end waitsNowAndThen

private command useCases
   start using stack casesFile()
   prepareCases
end useCases

private command doNotUseCases
   removeCases
   stop using stack casesFile()
end doNotUseCases

private function casesFile
   local tStack
   put the effective filename of me into tStack
   set the itemDelimiter to slash
   put "_recursion-depth.livecodescript" into item -1 of tStack
   return tStack
end casesFile

-- What the cases give in an engine of their own: for each, how deep it
-- went ("depth") and the number of the error that stopped it ("error")
private function depthsNow
   local tOptions, tLine, tDepths
   if the environment is "server" then
      throw "SKIP the server engine runs no stack of its own as a test"
   end if
   if the environment contains "command line" then
      put "-ui" into tOptions
   end if
   TestRunStack tOptions, casesFile(), empty
   if the result is not empty then
      throw "the engine of the cases failed:" && the result
   end if
   set the itemDelimiter to tab
   repeat for each line tLine in it
      put item 2 of tLine into tDepths[item 1 of tLine]["depth"]
      -- (a Windows shell ends its lines with CR LF)
      put word 1 of item 3 of tLine into tDepths[item 1 of tLine]["error"]
   end repeat
   return tDepths
end depthsNow
