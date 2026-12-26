script "CoreEngineDebuggerMessages"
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
What the engine tells a debugger: at a breakpoint, from statement to statement,
as a watched variable changes, and when a script fails, which it does as soon as
there is a breakpoint anywhere. The IDE has one from the start ("Script Debug
Mode"), so there an error comes to a script as traceError, and errorDialog is
what is left of it.

_debugger-messages.livecodescript is a debugger of the simplest kind, and the
script that it is for. It runs in an engine of its own, because the test runner
has a try around each test, and in a try the engine tells a debugger nothing.
The numbers here are lines and columns of that script:

    2  on fails                              27  on steps
    3     get divided(1)                     28     local tValue
    4     write "fails goes on" ...          29     put 1 into tValue
    5  end fails                             30     put more(tValue) into tValue
    6  function divided pNumber              31     write "steps goes on" ...
    7     return pNumber / (sNumber + 0)     32  end steps
    8  end divided                           33  function more pNumber
   16  on failsInCatch                       34     return pNumber + 1
   17     try                                35  end more
   18        get divided(1)                  36  function counted
   19     catch tError                       37     write "counted" ...
   20        get 2 / (sNumber + 0)           38     return 0
   21     end try                            39  end counted
   22  end failsInCatch                      40  function leaves
   23  on failsHere                          41     exit to top
   24     get 2 / (sNumber + 0)              42  end leaves
   25     write "failsHere goes on" ...      43  on body
   26  end failsHere                         44     (what a test gives it)

and after that the handler "addsToGlobal", which adds 1 to the global gValue.
*/

-- The handlers' bodies for one run, and what is expected of each
local sBodies, sExpected

on TestSetup
   TestSkipIfNot "shell"
   if the environment is "server" then
      throw "SKIP test runs a stack with -ui, which the server engine does not"
   end if
   set the hideConsoleWindows to true
end TestSetup

-- What the debugger writes when it does pWords, a line for each message
private function _Debug pWords, pBodies
   local tEngine, tStack, tOutput
   put the effective filename of me into tStack
   set the itemDelimiter to slash
   put "_debugger-messages.livecodescript" into item -1 of tStack
   set the itemDelimiter to ":"
   -- The address is <host>:<engine path>
   put item 2 to -1 of the address into tEngine
   put shell(format("\"%s\" -ui \"%s\" \"%s\" \"%s\"", tEngine, tStack, pWords, pBodies)) into tOutput
   replace numToChar(13) with empty in tOutput
   TestDiagnostic pWords & return & tOutput
   -- (Not what the engine itself writes of an error, nor what comes when it ends)
   filter tOutput without "*: Script execution error*"
   if lineOffset("= the end", tOutput) is 0 then return tOutput
   return line 1 to lineOffset("= the end", tOutput) - 1 of tOutput
end _Debug

-- pExpected has a bar where a line ends
private command _AssertDebug pDescription, pWords, pExpected
   replace "|" with return in pExpected
   TestAssertIs pDescription, _Debug(pWords), pExpected
end _AssertDebug

on TestBreakpoint
   _AssertDebug "a breakpoint, before its line runs", "break 30 steps", \
         "traceBreak steps 30 1 info|steps goes on|traceDone"
   _AssertDebug "in a function: who has called it", "break 34 contexts steps", \
         "traceBreak more 34 1 info|contexts: a,steps,30 a,more,34|steps goes on|traceDone"
   _AssertDebug "the script stands still until the debugger lets it go", "break 30 wait steps", \
         "traceBreak steps 30 1 info|after a while|steps goes on|traceDone"
   _AssertDebug "or ends it", "break 30 abort steps", "traceBreak steps 30 1 info|traceDone"
   _AssertDebug "in the script of a behavior", "break 34 behavior steps", \
         "traceBreak more 34 1 info|steps goes on|traceDone"
end TestBreakpoint

on TestStep
   -- (Column 0 is where a handler begins or ends)
   _AssertDebug "each statement, before it runs", "step steps", \
         "trace steps 27 0|trace steps 28 1|trace steps 29 1|trace steps 30 1|" & \
         "trace more 33 0|trace more 34 1|trace more 35 0|" & \
         "trace steps 31 1|steps goes on|trace steps 32 0|traceDone"
   _AssertDebug "of one handler (the traceUntil)", "step over steps", \
         "trace steps 27 0|trace steps 28 1|trace steps 29 1|trace steps 30 1|" & \
         "trace steps 31 1|steps goes on|trace steps 32 0|traceDone"
   _AssertDebug "of a behavior", "step behavior steps", \
         "trace steps 27 0|trace steps 28 1|trace steps 29 1|trace steps 30 1|" & \
         "trace more 33 0|trace more 34 1|trace more 35 0|" & \
         "trace steps 31 1|steps goes on|trace steps 32 0|traceDone"
end TestStep

on TestStepOverWhatOpens
   -- What a stack does when a statement opens it is not gone through step by
   -- step, and the debugger is still there at the next statement
   put empty into sBodies
   put empty into sExpected
   local tDone
   -- (Told once by the script, which waits there, and once more when nothing
   -- runs. This debugger has its handlers in the stack that it steps through)
   put "|traceDone|trace traceDone 10 0|trace traceDone 11 1|traceDone" into tDone
   _Body "go invisible stack 'Opened'|close stack 'Opened'", \
         "trace body 43 0|trace body 44 1|Opened opened|trace body 45 1|trace body 46 0" & tDone
   _Body "palette 'Opened'|close stack 'Opened'", \
         "trace body 43 0|trace body 44 1|Opened opened|trace body 45 1|trace body 46 0" & tDone
   _Body "modal 'Opened'|get 1", \
         "trace body 43 0|trace body 44 1|Opened opened|trace body 45 1|trace body 46 0" & tDone
   _Body "push card 1 of stack 'Opened'|pop card|close stack 'Opened'", \
         "trace body 43 0|trace body 44 1|trace body 45 1|Opened opened|trace body 46 1|" & \
         "trace body 47 0" & tDone
   _Body "set the systemFileSelector to false|answer file 'Which?'|get 1", \
         "trace body 43 0|trace body 44 1|trace body 45 1|File Selector opened|" & \
         "trace body 46 1|trace body 47 0" & tDone
   _AssertBodies "step leaves opens body"
end TestStepOverWhatOpens

on TestWatchedVariable
   _AssertDebug "each value that it is given", "watch steps", \
         "updateVariable 29 tValue 1|updateVariable 30 tValue 2|steps goes on|traceDone"

   -- <object>,<handler>,<name>,<condition>
   local tBody
   put "local tValue|put 1 into tValue|put 5 into tValue|repeat with tValue = 1 to 2|end repeat" into tBody
   -- (A loop begins one step before its first value)
   _AssertWatched "a loop's variable too", "a,body,tValue,", tBody, \
         "updateVariable 45 tValue 1|updateVariable 46 tValue 5|updateVariable 47 tValue 0|" & \
         "updateVariable 47 tValue 1|updateVariable 47 tValue 2|traceDone"
   _AssertWatched "as soon as its condition is true", "a,body,tValue,tValue>3", tBody, \
         "updateVariable 46 tValue 5|traceDone"
   _AssertWatched "the first that there is for it counts", \
         "a,body,tValue,tValue>3|a,body,tValue,", tBody, "updateVariable 46 tValue 5|traceDone"
   _AssertWatched "not one of another handler", "a,steps,tValue,", tBody, empty
end TestWatchedVariable

-- pWords is what else the debugger is or does
private command _AssertWatched pDescription, pWatched, pBody, pExpected, pWords
   replace "|" with return in pExpected
   TestAssertIs pDescription, _Debug(pWords && "watched" && pWatched && "body", pBody), pExpected
end _AssertWatched

on TestWatchedInEachStatement
   -- Whatever gives it a value. (Nothing is to be seen of an array here)
   local tBody, tExpected, tLine, tChange
   put "local tValue" into tBody
   put 44 into tLine
   repeat for each line tChange in _Changes()
      add 1 to tLine
      set the itemDelimiter to "/"
      put "|" & item 1 of tChange after tBody
      put word 1 to -1 of ("updateVariable" && tLine && "tValue" && item 2 of tChange) & "|" after tExpected
   end repeat
   _AssertWatched "each value that it is given", "a,body,tValue,", tBody, tExpected & "traceDone"
end TestWatchedInEachStatement

-- A statement, and what the variable is after it
private function _Changes
   return "put 1 into tValue/1" & return & \
         "add 2 to tValue/3" & return & \
         "multiply tValue by 3/9" & return & \
         "subtract 1 from tValue/8" & return & \
         "divide tValue by 2/4" & return & \
         "put 1 before tValue/14" & return & \
         "put 2 after tValue/142" & return & \
         "replace 4 with 7 in tValue/172" & return & \
         "put 'z' into char 2 of tValue/1z2" & return & \
         "put 'b,a' into tValue/b,a" & return & \
         "sort items of tValue/a,b" & return & \
         "delete item 1 of tValue/b" & return & \
         "put 'a:1' into tValue/a:1" & return & \
         "split tValue by comma and ':'/" & return & \
         "put 2 into tValue['b']/" & return & \
         "combine tValue by comma and ':'/a:1,b:2" & return & \
         "filter items of tValue without 'a*'/b:2"
end _Changes

on TestWatchedGlobal
   -- With no object and no handler it is a global variable, whichever script
   -- gives it a value. (The engine never told of one)
   local tBody
   put "global gValue|put 1 into gValue|put 5 into gValue|addsToGlobal" into tBody
   _AssertWatched "each value that it is given", ",,gValue,", tBody, \
         "updateVariable 45 gValue 1|updateVariable 46 gValue 5|updateVariable 51 gValue 6|traceDone"
   _AssertWatched "as soon as its condition is true", ",,gValue,gValue>3", tBody, \
         "updateVariable 46 gValue 5|updateVariable 51 gValue 6|traceDone"
   _AssertWatched "not a local one of that name", ",,tValue,", "local tValue|put 1 into tValue", empty
   _AssertWatched "in the scripts of one object", "a,,gValue,", tBody, \
         "updateVariable 45 gValue 1|updateVariable 46 gValue 5|updateVariable 51 gValue 6|traceDone"
   _AssertWatched "in one handler", "a,body,gValue,", tBody, \
         "updateVariable 45 gValue 1|updateVariable 46 gValue 5|traceDone"
end TestWatchedGlobal

on TestWatchedInAWholeScript
   -- With an object and no handler it is any variable of that name in there.
   -- (The engine never told of one)
   local tBody
   put "put 3 into sNumber|local tValue|put 4 into tValue|steps" into tBody
   _AssertWatched "a script's own variable", "a,,sNumber,", tBody, \
         "updateVariable 44 sNumber 3|steps goes on|traceDone"
   _AssertWatched "those of its handlers", "a,,tValue,", tBody, \
         "updateVariable 46 tValue 4|updateVariable 29 tValue 1|updateVariable 30 tValue 2|" & \
         "steps goes on|traceDone"
end TestWatchedInAWholeScript

on TestWatchedInABehavior
   -- The script is the behavior's, and the object that has the behavior runs it
   local tBody
   put "local tValue|put 1 into tValue|put 3 into sNumber" into tBody
   _AssertWatched "in the object that has it", "a,body,tValue,", tBody, \
         "updateVariable 45 tValue 1|traceDone", "behavior"
   -- (The engine never told of these, and the IDE sets them)
   _AssertWatched "in the behavior", "b,body,tValue,", tBody, \
         "updateVariable 45 tValue 1|traceDone", "behavior"
   _AssertWatched "in its whole script", "b,,sNumber,", tBody, \
         "updateVariable 46 sNumber 3|traceDone", "behavior"
end TestWatchedInABehavior

on TestWatchedVariableThatIsNewInABehavior
   -- It had no name there, and the engine crashed when it was set
   local tBody
   put "local tValue|put 1 into tValue|put 3 into sNumber" into tBody
   _AssertWatched "in the behavior", "b,,sNumber,", tBody, \
         "updateVariable 46 sNumber 3|traceDone", "behavior applied"
   _AssertWatched "in the object that has it", "a,body,sNumber,", tBody, \
         "updateVariable 46 sNumber 3|traceDone", "behavior applied"
   _AssertWatched "while another one is watched", "a,body,tValue,", tBody, \
         "updateVariable 45 tValue 1|traceDone", "behavior applied"
   _AssertWatched "in an object's own script", "a,,sNumber,", tBody, \
         "updateVariable 46 sNumber 3|traceDone", "applied"
end TestWatchedVariableThatIsNewInABehavior

on TestWatchedInWhatIsDeleted
   -- It is over with the object. (It was one of any object then)
   local tBody
   put "lock messages|create button 'c'|unlock messages|local tValue|" & \
         "set the watchedVariables to the long id of button 'c' & ',body,tValue,'|" & \
         "put 1 into tValue|delete button 'c'|put 2 into tValue|" & \
         "write the watchedVariables & return to stdout" into tBody
   _AssertWatched "a handler of an object that is gone", ",,gNone,", tBody, ",body,tValue,"
end TestWatchedInWhatIsDeleted

on TestWatchedWithAWrongCondition
   -- What is wrong with a condition is the debugger's business: the script goes
   -- on. (It failed)
   local tBody
   put "local tValue|put 1 into tValue|get counted()" into tBody
   _AssertWatched "one that fails", "a,body,tValue,tValue+x>3", tBody, "counted"
   _AssertWatched "one that is none", "a,body,tValue,tValue>", tBody, "counted"
   _AssertWatched "one that is not true or false", "a,body,tValue,tValue", tBody, "counted"
   _AssertWatched "one that calls a handler that fails", "a,body,tValue,divided(tValue)>1", tBody, "counted"
   -- (With a breakpoint somewhere the debugger hears of what fails)
   _AssertWatched "the same with a breakpoint", "a,body,tValue,divided(tValue)>1", tBody, "counted", "on"
end TestWatchedWithAWrongCondition

on TestAConditionLeavesTheResult
   _AssertWatched "of the script", "a,body,tValue,more(tValue)>5", \
         "local tValue|get more(7)|put 1 into tValue|get the result|write it & return to stdout", "8"
end TestAConditionLeavesTheResult

on TestQuit
   -- The script that stands still ends with the engine
   _AssertDebug "at a breakpoint", "break 30 quit steps", "traceBreak steps 30 1 info|traceDone|"
   _AssertDebug "after a while", "break 30 wait quit steps", \
         "traceBreak steps 30 1 info|after a while|traceDone|"
   _AssertDebug "at an error", "on quit fails", "traceError divided 7 1: 153 511 241 353|traceDone|"
end TestQuit

on TestError
   _AssertDebug "with no debugger the object is told", "none fails", \
         "errorDialog: 153 511 241 353 219 223 241 353"
   -- A debugger is told where it fails, and so it is at each step of the way
   -- out. The error's text comes with the first alone
   _AssertDebug "with one it is asked first", "on fails", \
         "traceError divided 7 1: 153 511 241 353|traceError fails 3 1:|traceDone|errorDialog:"
   _AssertDebug "who has called whom", "on contexts fails", \
         "traceError divided 7 1: 153 511 241 353|contexts: a,fails,3 a,divided,7|" & \
         "traceError fails 3 1:|contexts: a,fails,3|traceDone|errorDialog:"
   _AssertDebug "it can take its time", "on wait failsHere", \
         "traceError failsHere 24 1: 153 223 241 353|after a while|traceDone|errorDialog:"
   _AssertDebug "or end the script, and then there is no errorDialog", "on abort fails", \
         "traceError divided 7 1: 153 511 241 353|traceDone"
end TestError

on TestDebugDo
   -- (At an error, the first of them did nothing)
   _AssertDebug "at a breakpoint", "break 31 read tValue steps", \
         "traceBreak steps 31 1 info|tValue is 2|steps goes on|traceDone"
   _AssertDebug "at an error", "on read pNumber abort fails", \
         "traceError divided 7 1: 153 511 241 353|pNumber is 1|traceDone"
   _AssertDebug "to give a variable another value", "on repairStep failsHere", \
         "traceError failsHere 24 1: 153 223 241 353|trace failsHere 25 1|failsHere goes on|traceDone"
end TestDebugDo

on TestErrorInTry
   _AssertDebug "an error that a try catches is nobody's business", "on catches", "caught"
   _AssertDebug "one in the catch part is", "on failsInCatch", \
         "traceError failsInCatch 20 1: 153 223 603 353|traceError failsInCatch 17 1:|" & \
         "traceDone|errorDialog:"
end TestErrorInTry

-- Another body for the handler "body", and what comes of it: a bar ends a line
private command _Body pBody, pExpected
   if sBodies is not empty then put ";" after sBodies
   put pBody after sBodies
   put pExpected & return after sExpected
end _Body

private command _AssertBodies pWords
   local tOutput, tNumber, tExpected, tSeen
   put _Debug(pWords, sBodies) into tOutput
   replace return with "|" in tOutput
   replace "= " with return in tOutput
   repeat for each line tExpected in sExpected
      add 1 to tNumber
      if tExpected is not empty then put "|" before tExpected
      -- (The first line is what comes before the first body: nothing)
      put line tNumber + 1 of tOutput into tSeen
      if char -1 of tSeen is "|" then delete char -1 of tSeen
      set the itemDelimiter to "|"
      TestAssertIs pWords & ":" && item tNumber of _Items(sBodies), tSeen, tNumber & tExpected
   end repeat
end _AssertBodies

private function _Items pBodies
   replace "|" with " / " in pBodies
   replace ";" with "|" in pBodies
   return pBodies
end _Items

-- What fails, and where. An error in something that a statement has in it is
-- told there and, with no numbers, once more as an error of the statement
private command _Failing pDebugger, pBody, pError, pIsWithin
   local tExpected
   put "counted|traceError body" && pError into tExpected
   if pDebugger is "abort on" then
      put "|traceDone" after tExpected
   else
      if pIsWithin then put "|traceError body 44 1:" after tExpected
      if pDebugger is "on" then put "|traceDone" after tExpected
      put "|errorDialog:" after tExpected
   end if
   _Body pBody, tExpected
end _Failing

on TestNothingRunsAgain
   -- What has failed is over. It ran once more, with every handler that it
   -- calls, and so did the statement that had called that one: whether the
   -- debugger let the script go on, ended it or passed traceError on
   local tDebugger
   repeat for each item tDebugger in "on,abort on,pass on"
      put empty into sBodies
      put empty into sExpected
      _Failing tDebugger, "get 1 / counted()", "44 1: 153 223 241 353", false
      _Failing tDebugger, "return 1 / counted()", "44 1: 153 511 241 353", false
      _Failing tDebugger, "if true then|get 1 / counted()|end if", "45 1: 153 223 253 353", true
      _Failing tDebugger, "if 1 / counted() then|end if", "44 1: 153 252 252 353", true
      _Failing tDebugger, "repeat 1 / counted() times|end repeat", "44 1: 153 489 353", true
      _Failing tDebugger, "repeat while 1 / counted() is 1|end repeat", "44 1: 153 198 491 491 353", true
      _Failing tDebugger, "repeat until 1 / counted() is 1|end repeat", "44 1: 153 198 491 491 353", true
      _Failing tDebugger, "repeat with t = 1 / counted() to 2|end repeat", "44 1: 153 494 353", true
      _Failing tDebugger, "repeat with t = 1 to 1 / counted()|end repeat", "44 1: 153 494 353", true
      _Failing tDebugger, "repeat with t = 1 to 2 step 1 / counted()|end repeat", "44 1: 153 495 353", true
      _Failing tDebugger, "repeat for each item t in 1 / counted()|end repeat", "44 1: 153 489 353", true
      _Failing tDebugger, "switch 1 / counted()|case 1|end switch", "44 1: 153 585 353", true
      _Failing tDebugger, "switch 1|case 1 / counted()|end switch", "44 1: 153 586 353", true
      _Failing tDebugger, "failsHere 1 / counted()", "44 1: 153 380 572 353", true
      _Failing tDebugger, "try|throw 1|catch t|get 1 / counted()|end try", "47 1: 153 223 603 353", true
      _Failing tDebugger, "try|finally|get 1 / counted()|end try", "46 1: 153 223 603 353", true
      _AssertBodies tDebugger && "body"
   end repeat
end TestNothingRunsAgain

on TestExitToTop
   -- A script that a function has ended does not fail: the debugger was told
   -- that it did, as the function gives no number
   local tDebugger
   repeat for each item tDebugger in "none,on,abort on,pass on"
      put empty into sBodies
      put empty into sExpected
      _Body "get 1 / leaves()|get counted()", empty
      _Body "if 1 / leaves() then|get counted()|end if|get counted()", empty
      _Body "repeat leaves() times|get counted()|end repeat|get counted()", empty
      _Body "try|get 1 / leaves()|get counted()|catch t|get counted()|end try", empty
      _AssertBodies tDebugger && "body"
   end repeat
end TestExitToTop

on TestPutRight
   -- A debugger that steps on from an error has what failed run again, in case
   -- it has put it right. (It lets the script go on at the next statement here)
   put empty into sBodies
   put empty into sExpected
   _Body "put 0 into sNumber|get 1 / sNumber|get counted()", \
         "traceError body 45 1: 153 223 241 353|trace body 46 1|counted|traceDone"
   _Body "put 0 into sNumber|return 1 / sNumber", \
         "traceError body 45 1: 153 511 241 353|trace body 46 0|traceDone"
   _Body "put 0 into sNumber|if true then|return 1 / sNumber|end if|get counted()", \
         "traceError body 46 1: 153 511 253 353|trace body 49 0|traceDone"
   _Body "put 0 into sNumber|if 1 / sNumber is 1 then|get counted()|end if", \
         "traceError body 45 1: 153 198 252 252 353|trace body 46 1|counted|traceDone"
   _Body "put 0 into sNumber|repeat 1 / sNumber times|get counted()|end repeat", \
         "traceError body 45 1: 153 489 353|trace body 46 1|counted|traceDone"
   _Body "put 0 into sNumber|try|throw 1|catch t|get 1 / sNumber|finally|get counted()|end try|get counted()", \
         "traceError body 48 1: 153 223 603 353|trace body 50 1|counted|counted|traceDone"
   _AssertBodies "repairStep on body"
end TestPutRight

on TestWhatAScriptWentToIsGone
   -- While the debugger has a script, the engine puts the card aside that the
   -- script went to. That card may be gone when the script goes on. (It was
   -- taken up again all the same: a use of memory that was no longer the
   -- card's, which not every engine ends at)
   local tBody, tExpected
   put "create invisible stack 'Elsewhere'|" & \
         "set the dynamicPaths of stack 'Elsewhere' to true|" & \
         "go invisible stack 'Elsewhere'|" & \
         "get counted()|" & \
         "dispatch 'nowhere'|" & \
         "write 'it goes on|' to stdout" into tBody
   put "traceBreak body 47 1 info|counted|it goes on|traceDone" into tExpected
   replace "|" with return in tExpected
   TestAssertIs "a script goes on when the stack that it went to is gone", \
         _Debug("break 47 gone body", tBody), tExpected
end TestWhatAScriptWentToIsGone
