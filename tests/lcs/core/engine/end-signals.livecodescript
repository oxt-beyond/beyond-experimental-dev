script "CoreEngineEndSignals"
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
The signals that tell an engine on Linux to end: TERM (kill, a desktop that
logs out, timeout) and, with -ui, INT (Control-C), HUP (a terminal that closes)
and QUIT. The engine did what they ask for, a script and exit(), in the signal's
handler, which is in the middle of whatever it was doing. That was often a call
that held the memory's lock: the script waited for it, and only a KILL ended the
engine. One in ten of the TERMs that came while a script worked did that.

An engine with windows is for tools/ci/term_check.py, and macOS for
sigterm.livecodescript.
*/

private command _RequireLinux
   TestSkipIfNot "platform", "Linux"
   TestSkipIfNot "shell"
end _RequireLinux

private command _RequireServerEngine
   local tServer
   set the itemDelimiter to ":"
   put item 2 to -1 of the address into tServer
   set the itemDelimiter to slash
   put "server-community" into item -1 of tServer
   if there is not a file tServer then
      throw "SKIP there is no server engine beside this one"
   end if
end _RequireServerEngine

private function _Quoted pText
   return quote & pText & quote
end _Quoted

-- Runs end-signals.sh with an engine that works on _endsignals.livecodescript,
-- a server engine if pServer is true, and returns what it writes. The engine's
-- own lines are in the element "log", and what it wrote to stdout and stderr in
-- the element "output" (of the first of them, when there are more).
private function _Signalled pWhat, pTimes, pSignal, pMode, pServer
   local tEngine, tFolder, tLog, tCommand, tResult
   set the itemDelimiter to ":"
   -- The address is <host>:<engine path>
   put item 2 to -1 of the address into tEngine
   set the itemDelimiter to slash
   put item 1 to -2 of the effective filename of me into tFolder
   put the tempName into tLog

   put "OXT_END_SIGNALS_MODE=" & pMode into tCommand
   put " OXT_END_SIGNALS_STACK=" & _Quoted(tFolder & "/_endsignals.livecodescript") after tCommand
   put " sh" && _Quoted(TestGetInputFile("end-signals/end-signals.sh")) after tCommand
   put space & pWhat && _Quoted(tLog) && pTimes && pSignal after tCommand
   if pServer then
      put "server-community" into item -1 of tEngine
      put space & _Quoted(tEngine) && _Quoted(tFolder & "/_endsignals.lc") after tCommand
   else
      put space & _Quoted(tEngine) && "-ui" && _Quoted(tFolder & "/_endsignals.livecodescript") after tCommand
   end if
   put shell(tCommand) into tResult["said"]
   if the last char of tResult["said"] is return then
      delete the last char of tResult["said"]
   end if

   if pWhat is "end" then
      put ".1" after tLog
   end if
   put url ("file:" & tLog) into tResult["log"]
   put url ("file:" & tLog & ".out") into tResult["output"]
   get shell("rm -f" && _Quoted(tLog) && _Quoted(tLog & ".out"))
   if pWhat is "end" then
      delete the last char of tLog
      repeat with i = 2 to pTimes
         get shell("rm -f" && _Quoted(tLog & i) && _Quoted(tLog & i & ".out"))
      end repeat
   end if
   TestDiagnostic pWhat && pSignal && pMode & ":" && replaceText(tResult["said"], return, ", ")
   return tResult
end _Signalled

-- (the end of a line is what the engine says as it ends)
private function _Count pPart, pText
   return the number of lines of pText - the number of lines of _Without(pPart, pText)
end _Count

private function _Without pPart, pText
   filter pText without "*" & pPart
   return pText
end _Without

private command _TestAskedManyTimes pServer
   local tResult
   put _Signalled("ask", 100, empty, "work", pServer) into tResult
   TestAssertIs "the engine answers each of a hundred TERMs", \
         line 1 of tResult["said"], "answered 100"
   TestAssertIs "and ends when no script takes the TERM", \
         line 2 to -1 of tResult["said"], "status 255"
   TestAssertIs "it says why, once", _Count("exiting on signal 15", tResult["output"]), 1
   -- (two TERMs at once are one request to it: the script is not stopped in the
   -- middle of its answer)
   TestAssertIs "its last answer is complete", \
         the last line of tResult["log"], "ANSWERED 101"
   TestAssertIs "the script that goes on after an answer finds the result as it was", \
         _Count("LOST the result", tResult["log"]), 0
end _TestAskedManyTimes

-- An engine without windows answers the second one after the first. When it came
-- just as the engine took the first, it ended the engine in the middle of the
-- answer: one pair in a hundred or two did that.
private command _TestAskedTwiceAtOnce pServer
   local tResult
   put _Signalled("ask-twice", 300, empty, "work", pServer) into tResult
   TestAssertIs "the engine refuses three hundred times two TERMs together", \
         line 1 of tResult["said"], "answered 300"
   TestAssertIs "and ends when no script takes the TERM", \
         line 2 to -1 of tResult["said"], "status 255"
   TestAssert "each answer is complete", \
         word 2 of the last line of tResult["log"] is (the number of lines of tResult["log"] - 1) / 2 \
         and the last line of tResult["log"] begins with "ANSWERED"
end _TestAskedTwiceAtOnce

on TestTermWhileAScriptWorks
   _RequireLinux
   if the environment is "server" then
      throw "SKIP test runs a stack with -ui, which the server engine does not"
   end if
   _TestAskedManyTimes false
end TestTermWhileAScriptWorks

on TestTermWhileAServerScriptWorks
   _RequireLinux
   _RequireServerEngine
   _TestAskedManyTimes true
end TestTermWhileAServerScriptWorks

on TestTwoTermsAtOnce
   _RequireLinux
   if the environment is "server" then
      throw "SKIP test runs a stack with -ui, which the server engine does not"
   end if
   _TestAskedTwiceAtOnce false
end TestTwoTermsAtOnce

on TestTwoTermsAtOnceForAServer
   _RequireLinux
   _RequireServerEngine
   _TestAskedTwiceAtOnce true
end TestTwoTermsAtOnceForAServer

-- One statement of many seconds: after a few of them the engine is asked in the
-- middle of it
on TestTermInALongStatement
   _RequireLinux
   if the environment is "server" then
      throw "SKIP test runs a stack with -ui, which the server engine does not"
   end if
   local tResult
   put _Signalled("end", 12, "TERM", "long") into tResult
   TestAssertIs "twelve engines in a long statement end on a TERM", \
         _Count("status 255", tResult["said"]), 12
   TestAssertIs "the script is asked, and the statement does not end first", \
         tResult["log"], format("READY\nASKED 1\nANSWERED 1\n")
   TestAssertIs "none is left behind", _Count("hung", tResult["said"]), 0
end TestTermInALongStatement

on TestInterruptWhileAScriptWorks
   _RequireLinux
   if the environment is "server" then
      throw "SKIP test runs a stack with -ui, which the server engine does not"
   end if
   local tResult, tSignal
   repeat for each item tSignal in "INT,HUP,QUIT"
      put _Signalled("end", 10, tSignal, "work") into tResult
      TestAssertIs "ten engines end on a signal" && tSignal, \
            _Count("status 1", tResult["said"]), 10
      TestAssertIs tSignal && "asks no script", tResult["log"], format("READY\n")
   end repeat
end TestInterruptWhileAScriptWorks
