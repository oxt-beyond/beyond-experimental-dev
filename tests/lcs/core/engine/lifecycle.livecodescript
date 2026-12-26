script "CoreEngineLifecycle"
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
How an engine starts and ends: the messages that a stack gets, in order, what
is done with what it leaves open, and the engine's exit status. Each test
starts engines of its own, all but one with -ui, on _lifecycle.livecodescript,
which writes the messages that it gets and what comes of them, and which
quits, or fails, where the test says.

What is held here is what the engine did when the tests were written, odd
parts too: stacks and the scripts that start engines may rely on them. Where
an order looks arbitrary (a stack that is closed gets no shutDownRequest, a
stack that quits gets closeCard after shutDown), it is, and stays.

A crash and a signal are in crashexit.livecodescript and sigterm
.livecodescript, and an engine that cannot start is in diagnostics
.livecodescript.
*/

-- What a stack gets as it opens, as the engine is asked to quit, and as its
-- stacks close after that. "/" and a name is the end of that handler
constant kOpening = "startUp /startUp preOpenStack /preOpenStack preOpenCard /preOpenCard openStack /openStack openCard /openCard"
constant kQuitting = "shutDownRequest shutDown /shutDown"
constant kClosing = "closeCard /closeCard closeStack /closeStack"

on TestSetup
   TestSkipIfNot "shell"
   if the environment is "server" then
      throw "SKIP test runs a stack with -ui, which the server engine does not"
   end if
   set the hideConsoleWindows to true
end TestSetup

-- The path of the file pName beside this one
private function _Beside pName
   local tPath
   put the effective filename of me into tPath
   set the itemDelimiter to slash
   put pName into item -1 of tPath
   return tPath
end _Beside

-- Runs this engine with pArguments. Returns an array: its exit "status", what
-- it wrote to stdout ("output") and to stderr ("errors")
private function _RunEngine pArguments
   local tEngine, tErrorFile, tRan
   set the itemDelimiter to ":"
   -- The address is <host>:<engine path>
   put item 2 to -1 of the address into tEngine
   put the tempName into tErrorFile
   put shell(quote & tEngine & quote && pArguments && "2>" & quote & tErrorFile & quote) \
         into tRan["output"]
   put the result into tRan["status"]
   if tRan["status"] is empty then put 0 into tRan["status"]
   put url ("file:" & tErrorFile) into tRan["errors"]
   delete file tErrorFile
   TestDiagnostic pArguments & ": status" && tRan["status"] & ", output:" && tRan["output"] & \
         ", errors:" && tRan["errors"]
   return tRan
end _RunEngine

-- Runs _lifecycle.livecodescript in an engine of its own, to do pScenario
-- with pArgument. Returns what _RunEngine does, and the "messages" that the
-- stack got, on one line
private function _Run pScenario, pArgument
   local tRan
   put _RunEngine("-ui" && quote & _Beside("_lifecycle.livecodescript") & quote && \
         quote & pScenario & quote && quote & pArgument & quote) into tRan
   put word 1 to -1 of tRan["output"] into tRan["messages"]
   replace numToChar(13) with empty in tRan["messages"]
   replace return with space in tRan["messages"]
   return tRan
end _Run

-- The number of the line of _lifecycle.livecodescript's script that fails in
-- pScenario (the script begins after the file's first line)
private function _FailingLine pScenario
   local tNumber, tLine, tFound
   repeat for each line tLine in line 2 to -1 of \
         url ("file:" & _Beside("_lifecycle.livecodescript"))
      add 1 to tNumber
      if tLine contains "_once(" & quote & pScenario & quote then put true into tFound
      if tFound is true and tLine contains "get 1 / 0" then return tNumber
   end repeat
   throw "no line of _lifecycle.livecodescript fails in" && pScenario
end _FailingLine

-- The engine says on stderr which line of the child's script failed
private command _AssertReported pWhat, pRan, pScenario
   TestAssert pWhat & ": the line that failed is on stderr", pRan["errors"] contains \
         "Script execution error at line" && _FailingLine(pScenario) & ", column "
end _AssertReported

on TestStartAndQuit
   local tRan
   put _Run("nothing else") into tRan
   -- _never's time had come before the quit; and nothing after it runs
   TestAssertIs "open, and quit from a later message", tRan["messages"], \
         kOpening && "_later" && kQuitting && kClosing
   TestAssertIs "the status is quit's", tRan["status"], 3
   TestAssertIs "nothing on stderr", tRan["errors"], empty
end TestStartAndQuit

-- What a stack that quits while it opens gets as it closes: nothing. On a Mac it
-- gets what every stack does: the engine goes through its main loop once there,
-- also when it is to quit already, and messages are sent again after that
private function _ClosingUnopened
   if the platform is "MacOS" then return space & kClosing
   return empty
end _ClosingUnopened

on TestQuitWhileOpening
   local tRan
   put _Run("quit in startUp") into tRan
   TestAssertIs "quit in startUp: nothing opens", tRan["messages"], "startUp" && kQuitting
   TestAssertIs "quit in startUp: the status", tRan["status"], 7

   put _Run("quit in preOpenStack") into tRan
   TestAssertIs "quit in preOpenStack: nothing opens", tRan["messages"], \
         "startUp /startUp preOpenStack" && kQuitting & _ClosingUnopened()
   TestAssertIs "quit in preOpenStack: the status", tRan["status"], 6

   put _Run("quit in openStack") into tRan
   TestAssertIs "quit in openStack: no openCard", tRan["messages"], \
         "startUp /startUp preOpenStack /preOpenStack preOpenCard /preOpenCard openStack" && kQuitting & \
         _ClosingUnopened()
   TestAssertIs "quit in openStack: the status", tRan["status"], 7

   put _Run("quit in openCard") into tRan
   TestAssertIs "quit in openCard", tRan["messages"], \
         word 1 to -2 of kOpening && kQuitting & _ClosingUnopened()
   TestAssertIs "quit in openCard: the status", tRan["status"], 7
end TestQuitWhileOpening

-- Events of windows wait that a script has deleted already. On Linux, each has a hold
-- on its window, and an engine for GTK 2 crashed when the last one let go of it: the
-- display was closed by then
on TestQuitWithEventsWaiting
   local tRan
   TestSkipIfNot "platform", "Linux"
   TestSkipIfNot "ui"
   put _RunEngine(quote & _Beside("_lifecycle.livecodescript") & quote && \
         quote & "quit with events waiting" & quote) into tRan
   TestAssertIs "the status is quit's", tRan["status"], 7
end TestQuitWithEventsWaiting

-- The items of a menu go as the engine ends, and take their shortcuts off its list of
-- them. That was gone already, and the memory of it was used
on TestQuitWithAMenu
   local tRan
   put _Run("quit with a menu") into tRan
   TestAssertIs "the status is quit's", tRan["status"], 7
end TestQuitWithAMenu

-- Leaves the stack open, but none of the messages of opening it are sent
on TestExitToTopInStartUp
   local tRan
   put _Run("exit to top in startUp") into tRan
   TestAssertIs "exit to top in startUp", tRan["messages"], \
         "startUp _later" && kQuitting && kClosing
   TestAssertIs "exit to top in startUp: the status", tRan["status"], 3
end TestExitToTopInStartUp

on TestCloseTheOnlyStack
   local tRan
   -- Nobody is asked: no closeStackRequest, and no shutDownRequest
   put _Run("close") into tRan
   TestAssertIs "with nothing left open the engine ends", tRan["messages"], \
         kOpening && "_close" && kClosing && "/_close shutDown /shutDown"
   TestAssertIs "with nothing left open: the status", tRan["status"], 0

   put _Run("close with a message pending") into tRan
   TestAssertIs "it waits for a message that is still to come", tRan["messages"], \
         kOpening && "_close" && kClosing && "/_close _afterwards /_afterwards shutDown /shutDown"
   TestAssertIs "after a message that was still to come: the status", tRan["status"], 0
end TestCloseTheOnlyStack

on TestShutDownRequestRefused
   local tRan
   put _Run("refuse") into tRan
   TestAssertIs "a shutDownRequest that is not passed: the engine goes on", tRan["messages"], \
         kOpening && "_later shutDownRequest refused went on" && kQuitting && kClosing
   TestAssertIs "the status is that of the quit that was let through", tRan["status"], 3
end TestShutDownRequestRefused

on TestQuitWhileEnding
   local tRan
   -- closeStack comes after shutDown, and quit then asks again
   put _Run("quit in closeStack") into tRan
   TestAssertIs "quit in closeStack", tRan["messages"], \
         kOpening && "_later" && kQuitting && "closeCard /closeCard closeStack" && kQuitting
   TestAssertIs "quit in closeStack: its status is the engine's", tRan["status"], 9

   put _Run("quit in shutDown") into tRan
   TestAssertIs "quit in shutDown", tRan["messages"], \
         kOpening && "_later shutDownRequest shutDown" && kQuitting && kClosing
   TestAssertIs "quit in shutDown: the status is the first quit's", tRan["status"], 3
end TestQuitWhileEnding

on TestQuitInTry
   local tRan
   put _Run("quit in try") into tRan
   TestAssertIs "quit in try: finally still runs, and nothing after it", tRan["messages"], \
         kOpening && "_later" && kQuitting && "finally" && kClosing
   TestAssertIs "quit in try: the status", tRan["status"], 4
end TestQuitInTry

on TestErrorWhileOpening
   local tRan, tMessages
   -- An engine with no window would run the rest of its scripts half started
   put _Run("error in startUp") into tRan
   put "startUp" into tMessages
   -- (Once through the main loop: with no stack open it sends shutDown)
   if the platform is "MacOS" then put " shutDown /shutDown" after tMessages
   TestAssertIs "error in startUp: the engine ends, and opens nothing", \
         tRan["messages"], tMessages
   TestAssertIs "error in startUp: the status", tRan["status"], 1
   _AssertReported "error in startUp", tRan, "error in startUp"

   put _Run("quit after an error in startUp") into tRan
   TestAssertIs "an error that is caught is none", tRan["messages"], "startUp" && kQuitting
   TestAssertIs "an error that is caught: the status is quit's", tRan["status"], 5
   TestAssertIs "an error that is caught: nothing on stderr", tRan["errors"], empty

   put _Run("error in openStack") into tRan
   TestAssertIs "error in openStack: no openCard, and the engine goes on", tRan["messages"], \
         "startUp /startUp preOpenStack /preOpenStack preOpenCard /preOpenCard openStack" && \
         "_later" && kQuitting && kClosing
   TestAssertIs "error in openStack: the status is quit's", tRan["status"], 3
   _AssertReported "error in openStack", tRan, "error in openStack"
end TestErrorWhileOpening

on TestErrorWhileEnding
   local tRan
   put _Run("error in shutDownRequest") into tRan
   TestAssertIs "error in shutDownRequest: the engine goes on", tRan["messages"], \
         kOpening && "_later shutDownRequest went on" && kQuitting && kClosing
   TestAssertIs "error in shutDownRequest: the status", tRan["status"], 3
   _AssertReported "error in shutDownRequest", tRan, "error in shutDownRequest"

   put _Run("error in shutDown") into tRan
   TestAssertIs "error in shutDown: the engine ends all the same", tRan["messages"], \
         kOpening && "_later shutDownRequest shutDown" && kClosing
   TestAssertIs "error in shutDown: the status", tRan["status"], 3
   _AssertReported "error in shutDown", tRan, "error in shutDown"

   put _Run("error in closeCard") into tRan
   TestAssertIs "error in closeCard: closeStack is still sent", tRan["messages"], \
         kOpening && "_later" && kQuitting && "closeCard closeStack /closeStack"
   TestAssertIs "error in closeCard: the status", tRan["status"], 3
   _AssertReported "error in closeCard", tRan, "error in closeCard"
end TestErrorWhileEnding

on TestSeveralStacks
   local tRan
   -- Only the default stack is asked and told; then the last opened closes
   -- first
   put _Run("other stacks") into tRan
   TestAssertIs "the order in which stacks close", tRan["messages"], \
         kOpening && "_later" && kQuitting && kClosing && \
         "two closeCard two closeStack one closeCard one closeStack"

   put _Run("the default stack") into tRan
   -- (The development engine's first stack is its home stack, which gets what
   -- another passes on)
   replace "one shutDownRequest shutDownRequest" with "one shutDownRequest" in tRan["messages"]
   TestAssertIs "it is the default stack that is asked, and told", tRan["messages"], \
         kOpening && "_later one shutDownRequest one shutDown" && kClosing && \
         "one closeCard one closeStack"
end TestSeveralStacks

on TestFilesLeftOpen
   local tFiles, tName, tRan
   put the tempName into tFiles
   put _Run("files left open", tFiles) into tRan
   TestAssertIs "files left open: the status", tRan["status"], 3
   TestAssertIs "a file left open for write has what was written", \
         url ("file:" & tFiles & "-write"), "written" & return
   TestAssertIs "a file left open for append has what was written", \
         url ("file:" & tFiles & "-append"), "before" & return & "written" & return
   TestAssertIs "a file left open for update has what was written", \
         url ("file:" & tFiles & "-update"), "before" & return & "written" & return
   repeat for each item tName in "-write,-append,-update"
      if there is a file (tFiles & tName) then delete file (tFiles & tName)
   end repeat
end TestFilesLeftOpen

on TestWidgetLeftOpen
   TestSkipIfNot "lcb"
   local tModule, tRan
   -- The child writes the file beside the module that it is given
   put the tempName into tModule
   put url ("binfile:" & TestGetBuiltBytecodeFile("_lifecycle")) into url ("binfile:" & tModule)
   put _Run("widget", tModule) into tRan
   delete file tModule
   -- Its module is there until the last widget of it has closed
   TestAssertIs "a widget closes after its stack, and can still run script", tRan["messages"], \
         kOpening && "_later widget OnOpen" && kQuitting && kClosing && "widget OnClose"
   TestAssert "and is destroyed as the engine ends", there is a file (tModule & "-destroyed")
   if there is a file (tModule & "-destroyed") then delete file (tModule & "-destroyed")
   TestAssertIs "a widget left open: the status", tRan["status"], 3
end TestWidgetLeftOpen
