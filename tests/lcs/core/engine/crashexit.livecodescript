script "CoreEngineCrashExit"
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
How a Linux engine with no UI ends on a signal (handle_signal, dsklnx.cpp).
A crash (SIGSEGV, SIGBUS, SIGILL, or SIGABRT, which abort() raises) used to
end it with exit(), which runs the C++ destructors and the atexit
handlers. After a crash in malloc or free they wait forever for the heap's
lock the crash left held, so the engine hung instead of ending: every
heap-corruption crash found by fuzzing HyperCard import did, and the test
runner then waited out its time limit. A crash now ends it with _exit(),
which runs none of them. A request to end (SIGINT, SIGTERM) ends it as it
always has.

What a person or a script can see is the same either way: the message, the
exit status, and the output the engine had buffered, which is still
written. TestCrashEndsAsBefore holds that; it passes with an engine from
before the change too. TestCrashRunsNoExitHandlers holds which exit
handlers run, with lcs-input-files/crash-exit/exit_handler_marker.c built
here with the C compiler and preloaded: it writes a line when they run.

_crashexit.livecodescript runs in an engine of its own, with -ui, and has
the shell send that engine the signal.

A crash that comes after the engine has quit (while it ends) kills nothing:
TestCrashAfterQuitKillsNothing. The engine kills the processes a script
opened as it quits (KillAll), which left its count of them at 65535, not 0.
0.2.8-rc.1's crash handler then walked 65535 entries that were not there
and sent SIGKILL to every number it read as a process id: 2,524 of them in
one traced crash of a standalone with a browser, which took down the
machine it ran on (and three CI runners before it). _crashafterquit
.livecodescript opens a process and quits, and
lcs-input-files/crash-exit/kill_recorder.c, preloaded, crashes the engine
as it ends, writes every kill() the engine asks for and sends none but
those for the engine's own children.

What crashed that standalone was a SIGTERM that came while it was already
ending (the check ends it with one): TestTermWhileQuittingEndsQuietly.
*/

private command _RequireLinuxEngine
   TestSkipIfNot "platform", "Linux"
   TestSkipIfNot "shell"
   if the environment is "server" then
      throw "SKIP test runs a stack with -ui, which the server engine does not"
   end if
   if shell("command -v timeout") is empty then
      throw "SKIP test needs timeout (coreutils) to stop an engine that hangs"
   end if
end _RequireLinuxEngine

-- Runs _crashexit.livecodescript in an engine of its own, with -ui, which
-- has the shell send it pSignal (SEGV, ABRT, INT, TERM or FPE), or divides by
-- zero (DIVIDE), with pPreload, if any, preloaded. Returns the engine's exit status on line 1 and then
-- what it wrote to stdout and stderr. An engine that has not ended after
-- a minute is stopped: its status is then timeout's, 124 (or 137).
private function _RunSignal pSignal, pPreload
   local tEnginePath, tStack, tCommand, tOutput, tStatus
   set the itemDelimiter to ":"
   -- The address is <host>:<engine path>
   put item 2 to -1 of the address into tEnginePath
   put the effective filename of me into tStack
   set the itemDelimiter to slash
   put "_crashexit.livecodescript" into item -1 of tStack

   put "timeout -k 5 60" into tCommand
   if pPreload is not empty then
      put " env LD_PRELOAD=" & quote & pPreload & quote after tCommand
   end if
   put format(" \"%s\" -ui \"%s\" %s", tEnginePath, tStack, pSignal) after tCommand
   put shell(tCommand) into tOutput
   put the result into tStatus
   if tStatus is empty then
      put 0 into tStatus
   end if
   TestDiagnostic "SIG" & pSignal & ": status" && tStatus & "," && \
         "output:" && tOutput
   return tStatus & return & tOutput
end _RunSignal

-- Builds exit_handler_marker.c into a library in the temporary folder:
-- its path, or empty when there is no C compiler to build it with.
private function _BuildMarker
   local tSource, tLibrary, tOutput
   put TestGetInputFile("crash-exit/exit_handler_marker.c") into tSource
   put specialFolderPath("temporary") & "/oxt-exit-handler-marker-" & \
         the processID & ".so" into tLibrary
   if shell("command -v cc") is empty then
      return empty
   end if
   put shell(format("cc -shared -fPIC -o \"%s\" \"%s\"", tLibrary, tSource)) into tOutput
   if the result is not empty or there is not a file tLibrary then
      TestDiagnostic "cc could not build the marker:" && tOutput
      return empty
   end if
   return tLibrary
end _BuildMarker

on TestCrashEndsAsBefore
   _RequireLinuxEngine

   local tResult
   put _RunSignal("SEGV") into tResult
   TestAssert "SIGSEGV: the engine ends with status 255", line 1 of tResult is 255
   TestAssert "SIGSEGV: it says why on stderr", \
         tResult contains "exiting on signal 11"
   TestAssert "SIGSEGV: the output it had buffered is written", \
         tResult contains "written before the signal"
   TestAssert "SIGSEGV: nothing runs after the signal", \
         "went on after the signal" is not in tResult

   put _RunSignal("ABRT") into tResult
   TestAssert "SIGABRT: the engine ends with status 1", line 1 of tResult is 1
   TestAssert "SIGABRT: it says so on stderr", tResult contains "Got SIGIOT"
   TestAssert "SIGABRT: the output it had buffered is written", \
         tResult contains "written before the signal"
   TestAssert "SIGABRT: nothing runs after the signal", \
         "went on after the signal" is not in tResult
end TestCrashEndsAsBefore

on TestCrashRunsNoExitHandlers
   _RequireLinuxEngine

   local tMarker
   put _BuildMarker() into tMarker
   if tMarker is empty then
      TestSkip "the exit handlers after a crash", \
            "there is no C compiler (cc) to build the marker with"
      exit TestCrashRunsNoExitHandlers
   end if

   local tResult
   -- A crash: the exit handlers do not run
   put _RunSignal("SEGV", tMarker) into tResult
   TestAssert "SIGSEGV: the engine ends with status 255", line 1 of tResult is 255
   TestAssert "SIGSEGV: no exit handler runs", \
         "exit handlers ran" is not in tResult
   TestAssert "SIGSEGV: the output it had buffered is still written", \
         tResult contains "written before the signal"

   put _RunSignal("ABRT", tMarker) into tResult
   TestAssert "SIGABRT: the engine ends with status 1", line 1 of tResult is 1
   TestAssert "SIGABRT: no exit handler runs", \
         "exit handlers ran" is not in tResult
   TestAssert "SIGABRT: the output it had buffered is still written", \
         tResult contains "written before the signal"

   -- A request to end: they run, as they always have
   put _RunSignal("INT", tMarker) into tResult
   TestAssert "SIGINT: the engine ends with status 1", line 1 of tResult is 1
   TestAssert "SIGINT: the exit handlers run", tResult contains "exit handlers ran"

   put _RunSignal("TERM", tMarker) into tResult
   TestAssert "SIGTERM: the engine ends with status 255", line 1 of tResult is 255
   TestAssert "SIGTERM: it says why on stderr", \
         tResult contains "exiting on signal 15"
   TestAssert "SIGTERM: the exit handlers run", tResult contains "exit handlers ran"

   delete file tMarker
end TestCrashRunsNoExitHandlers

-- Builds division_by_zero.c into a library in the temporary folder: its path,
-- or empty when there is no C compiler to build it with.
private function _BuildDivision
   local tSource, tLibrary, tOutput
   put TestGetInputFile("crash-exit/division_by_zero.c") into tSource
   put specialFolderPath("temporary") & "/oxt-division-by-zero-" & \
         the processID & ".so" into tLibrary
   if shell("command -v cc") is empty then
      return empty
   end if
   put shell(format("cc -shared -fPIC -o \"%s\" \"%s\" -ldl", tLibrary, tSource)) into tOutput
   if the result is not empty or there is not a file tLibrary then
      TestDiagnostic "cc could not build division_by_zero.c:" && tOutput
      return empty
   end if
   return tLibrary
end _BuildDivision

-- An integer that is divided by zero in the engine's own code is a crash like the
-- others. An Intel processor sends a SIGFPE for it, and its handler went back to the
-- division, which sent the next one: the engine stood still for ever.
on TestDivisionByZeroIsACrash
   _RequireLinuxEngine

   local tDivision, tResult
   put _BuildDivision() into tDivision
   if tDivision is empty then
      TestSkip "a division by zero", \
            "there is no C compiler (cc) to build division_by_zero.c with"
      exit TestDivisionByZeroIsACrash
   end if
   put _RunSignal("DIVIDE", tDivision) into tResult
   delete file tDivision
   if tResult contains "went on after the signal" and the processor is not among the items of "x86,x86_64" then
      TestSkip "a division by zero", "this processor gives a number for it"
      exit TestDivisionByZeroIsACrash
   end if
   TestAssert "the engine ends with status 255", line 1 of tResult is 255
   TestAssert "it says why on stderr", tResult contains "exiting on signal 8"
   TestAssert "the output it had buffered is written", \
         tResult contains "written before the signal"
   TestAssert "nothing runs after the division", \
         "went on after the signal" is not in tResult
end TestDivisionByZeroIsACrash

-- A SIGFPE that a program sends is no fault, and the engine goes on
on TestFPEThatIsSentMeansNothing
   _RequireLinuxEngine
   local tResult
   put _RunSignal("FPE") into tResult
   TestAssertIs "the engine ends as the script says", line 1 of tResult, 0
   TestAssert "it goes on", tResult contains "went on after the signal"
   TestAssert "it says nothing of a signal", "on signal" is not in tResult
end TestFPEThatIsSentMeansNothing

-- Builds kill_recorder.c into a library in the temporary folder: its path,
-- or empty when there is no C compiler to build it with.
private function _BuildKillRecorder
   local tSource, tLibrary, tOutput
   put TestGetInputFile("crash-exit/kill_recorder.c") into tSource
   put specialFolderPath("temporary") & "/oxt-kill-recorder-" & \
         the processID & ".so" into tLibrary
   if shell("command -v cc") is empty then
      return empty
   end if
   put shell(format("cc -shared -fPIC -o \"%s\" \"%s\" -ldl", tLibrary, tSource)) into tOutput
   if the result is not empty or there is not a file tLibrary then
      TestDiagnostic "cc could not build the kill recorder:" && tOutput
      return empty
   end if
   return tLibrary
end _BuildKillRecorder

-- Runs _crashafterquit.livecodescript in an engine of its own, with -ui
-- and the kill recorder pRecorder preloaded in pMode ("term" for a SIGTERM
-- as the engine ends, empty for a crash there). Returns an array: the
-- engine's exit "status", its "output", the "child" the script opened,
-- how many "kills" the engine asked for and the "others" among them that
-- were not for that child.
private function _RunAfterQuit pRecorder, pMode
   local tEnginePath, tStack, tOutput, tResult, tLine
   set the itemDelimiter to ":"
   put item 2 to -1 of the address into tEnginePath
   put the effective filename of me into tStack
   set the itemDelimiter to slash
   put "_crashafterquit.livecodescript" into item -1 of tStack
   put shell(format("timeout -k 5 60 env OXT_KILL_RECORDER=%s LD_PRELOAD=\"%s\" \"%s\" -ui \"%s\"", \
         pMode, pRecorder, tEnginePath, tStack)) into tOutput
   put the result into tResult["status"]
   if tResult["status"] is empty then
      put 0 into tResult["status"]
   end if
   TestDiagnostic "after quit (" & pMode & "): status" && tResult["status"] & "," && \
         "output:" && tOutput
   put tOutput into tResult["output"]
   put 0 into tResult["kills"]
   repeat for each line tLine in tOutput
      if word 1 of tLine is "CHILD" then
         put word 2 of tLine into tResult["child"]
      end if
   end repeat
   repeat for each line tLine in tOutput
      if word 1 of tLine is "KILL" then
         add 1 to tResult["kills"]
         if word 2 of tLine is not tResult["child"] then
            put word 2 of tLine & space after tResult["others"]
         end if
      end if
   end repeat
   return tResult
end _RunAfterQuit

on TestCrashAfterQuitKillsNothing
   _RequireLinuxEngine

   local tRecorder
   put _BuildKillRecorder() into tRecorder
   if tRecorder is empty then
      TestSkip "a crash after the engine has quit", \
            "there is no C compiler (cc) to build the kill recorder with"
      exit TestCrashAfterQuitKillsNothing
   end if

   local tResult
   put _RunAfterQuit(tRecorder, empty) into tResult
   delete file tRecorder

   TestAssert "the script's process was opened", \
         tResult["child"] is an integer and tResult["child"] > 0
   TestAssert "the engine crashed after it had quit", tResult["output"] contains "CRASH NOW"
   TestAssert "the crash is reported as any other", \
         tResult["output"] contains "exiting on signal 11"
   -- The engine's own path is released by then: the handler must say so,
   -- not read the freed string (which crashed it again about one time in
   -- three, status 139 and no line at all) or print "(null)"
   TestAssert "and names an engine that has closed", \
         tResult["output"] contains "(engine closed) exiting on signal 11"
   TestAssert "the engine ends with a crash's status, 255", tResult["status"] is 255
   TestAssert "nothing but the script's process was sent a signal (" & tResult["others"] & ")", \
         tResult["others"] is empty
   TestAssert "and that process once, as the engine quit", tResult["kills"] is 1
end TestCrashAfterQuitKillsNothing

-- A SIGTERM that comes while the engine is already ending changes nothing:
-- the engine ends as the script's quit said. Its handler used to send
-- shutDownRequest to the default stack then, which was gone, and crashed.
on TestTermWhileQuittingEndsQuietly
   _RequireLinuxEngine

   local tRecorder
   put _BuildKillRecorder() into tRecorder
   if tRecorder is empty then
      TestSkip "a SIGTERM while the engine quits", \
            "there is no C compiler (cc) to build the kill recorder with"
      exit TestTermWhileQuittingEndsQuietly
   end if

   local tResult
   put _RunAfterQuit(tRecorder, "term") into tResult
   delete file tRecorder

   TestAssert "the script's process was opened", \
         tResult["child"] is an integer and tResult["child"] > 0
   TestAssert "the SIGTERM came after the engine had quit", \
         tResult["output"] contains "TERM NOW"
   TestAssert "the engine ends with the status the script quit with, 0", \
         tResult["status"] is 0
   TestAssert "it did not crash", "exiting on signal" is not in tResult["output"]
   TestAssert "nothing but the script's process was sent a signal (" & tResult["others"] & ")", \
         tResult["others"] is empty
   TestAssert "and that process once, as the engine quit", tResult["kills"] is 1
end TestTermWhileQuittingEndsQuietly

-- Builds signal_at_start.c into a library in the temporary folder: its path,
-- or empty when there is no C compiler to build it with.
private function _BuildSignalAtStart
   local tSource, tLibrary, tOutput
   put TestGetInputFile("crash-exit/signal_at_start.c") into tSource
   put specialFolderPath("temporary") & "/oxt-signal-at-start-" & \
         the processID & ".so" into tLibrary
   if shell("command -v cc") is empty then
      return empty
   end if
   put shell(format("cc -shared -fPIC -o \"%s\" \"%s\" -ldl", tLibrary, tSource)) into tOutput
   if the result is not empty or there is not a file tLibrary then
      TestDiagnostic "cc could not build signal_at_start.c:" && tOutput
      return empty
   end if
   return tLibrary
end _BuildSignalAtStart

-- A server engine that crashes while it starts ends and says why. Its handler
-- did nothing for a SIGBUS, so the instruction that crashed ran again, for ever.
-- The numbers are Linux's: SIGILL, SIGABRT, SIGBUS and SIGSEGV. "8/0" has it divide
-- by zero instead, where the processor sends the signal, and a SIGFPE (8) that is sent
-- means nothing.
on TestCrashOfAServerThatStarts
   _RequireLinuxEngine
   local tServer, tPage, tLibrary, tNumber, tOutput
   set the itemDelimiter to ":"
   put item 2 to -1 of the address into tServer
   set the itemDelimiter to slash
   put "server-community" into item -1 of tServer
   if there is not a file tServer then
      throw "SKIP there is no server engine beside this one"
   end if
   put _BuildSignalAtStart() into tLibrary
   if tLibrary is empty then
      TestSkip "a server engine that crashes while it starts", \
            "there is no C compiler (cc) to build signal_at_start.c with"
      exit TestCrashOfAServerThatStarts
   end if
   put the effective filename of me into tPage
   put "_crashexit.lc" into item -1 of tPage
   set the itemDelimiter to comma
   repeat for each item tNumber in "4,6,7,11"
      put shell(format("OXT_START_SIGNAL=%s LD_PRELOAD=\"%s\" timeout -k 5 60 \"%s\" \"%s\" 2>&1", \
            tNumber, tLibrary, tServer, tPage)) into tOutput
      TestAssertIs "signal" && tNumber & ": the engine ends with status 255", the result, 255
      TestAssert "signal" && tNumber & ": it says why", \
            tOutput contains ("exited due to fatal signal" && tNumber)
      TestAssert "signal" && tNumber & ": no page is run", "the page ran" is not in tOutput
   end repeat
   if the processor is among the items of "x86,x86_64" then
      put shell(format("OXT_START_SIGNAL=8/0 LD_PRELOAD=\"%s\" timeout -k 5 60 \"%s\" \"%s\" 2>&1", \
            tLibrary, tServer, tPage)) into tOutput
      TestAssertIs "a division by zero: the engine ends with status 255", the result, 255
      TestAssert "a division by zero: it says why", tOutput contains "exited due to fatal signal 8"
   end if
   put shell(format("OXT_START_SIGNAL=8 LD_PRELOAD=\"%s\" \"%s\" \"%s\" 2>&1", tLibrary, tServer, tPage)) into tOutput
   TestAssertIs "signal 8 that is sent", word 1 to -1 of tOutput, "the page ran"
   -- (without a signal the page is run, with the library too)
   put shell(format("LD_PRELOAD=\"%s\" \"%s\" \"%s\" 2>&1", tLibrary, tServer, tPage)) into tOutput
   TestAssertIs "no signal", word 1 to -1 of tOutput, "the page ran"
   delete file tLibrary
end TestCrashOfAServerThatStarts
