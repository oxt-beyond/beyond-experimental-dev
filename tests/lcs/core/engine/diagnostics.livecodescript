script "CoreEngineDiagnostics"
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
What an engine without windows says on the terminal (stderr): why it cannot
start, which script does not compile, and which line of which script failed.
Whoever runs a stack with -ui, by hand, in cron or on a build machine, has
nothing else to go by, so each test looks at everything that is there, and
not only for a word in it.

Each test starts engines of its own, with -ui first: without it, Windows'
says in a dialog why it cannot start, and waits.
*/

on TestSetup
   TestSkipIfNot "shell"
   if the environment is "server" then
      throw "SKIP test runs a stack with -ui, which the server engine does not"
   end if
   set the hideConsoleWindows to true
end TestSetup

private function _Engine
   -- The address is <host>:<engine path>
   local tAddress
   put the address into tAddress
   return char (offset(":", tAddress) + 1) to -1 of tAddress
end _Engine

-- Runs pEngine, this engine if there is none, with -ui and pArguments, after
-- pBefore (what sets something for it in a shell). Returns an array: its exit
-- "status", what it wrote to stdout ("output"), and what it wrote to stderr:
-- the "bytes", and what was "said" with them, without the engine's path in
-- front of a line, which is "<engine>" instead
private function _Run pArguments, pBefore, pEngine
   local tFile, tRan
   if pEngine is empty then put _Engine() into pEngine
   -- The engine writes in the encoding of the terminal. (A console of Windows
   -- has a code page for that, an old one if nobody says which)
   if the platform is "Win32" and pBefore is empty then put "chcp 65001 >nul &" into pBefore
   put the tempName into tFile
   put shell(pBefore && quote & pEngine & quote && "-ui" && pArguments && \
         "2>" & quote & tFile & quote) into tRan["output"]
   put the result into tRan["status"]
   if tRan["status"] is empty then put 0 into tRan["status"]
   put url ("binfile:" & tFile) into tRan["bytes"]
   delete file tFile
   put textDecode(tRan["bytes"], "UTF-8") into tRan["said"]
   TestDiagnostic pArguments & ": status" && tRan["status"] & ", output:" && \
         tRan["output"] & ", said:" && tRan["said"]
   replace pEngine & ": " with "<engine>: " in tRan["said"]
   replace numToChar(13) with empty in tRan["said"]
   replace numToChar(13) with empty in tRan["output"]
   return tRan
end _Run

-- Runs a stack named pName with the script pScript, in which ' is a quote
private function _RunScript pName, pScript, pBefore
   local tFile, tRan
   put _StackFile(pName, pScript) into tFile
   put _Run(quote & tFile & quote, pBefore) into tRan
   delete file tFile
   return tRan
end _RunScript

private function _StackFile pName, pScript
   local tFile
   put the tempName & ".livecodescript" into tFile
   replace "'" with quote in pScript
   put "script" && quote & pName & quote & return & pScript into url ("file:" & tFile)
   return tFile
end _StackFile

private function _Lines
   local tLines, tIndex
   repeat with tIndex = 1 to the paramCount
      put param(tIndex) & return after tLines
   end repeat
   return tLines
end _Lines

-- What an engine says that cannot start because of pReason
private function _CannotStart pReason
   if the platform is "Win32" then return "ERROR: Initialization Error: " & pReason & return
   return "Startup error - " & pReason & return
end _CannotStart

on TestBadOption
   local tRan, tOption
   repeat for each item tOption in "-d,-display"
      put _Run(tOption) into tRan
      TestAssertIs tOption && "with no name", tRan["said"], "<engine>: bad display name" & return
      TestAssert tOption && "with no name: the status", tRan["status"] is not 0
   end repeat
   repeat for each item tOption in "-v,-visualid"
      put _Run(tOption && "none") into tRan
      TestAssertIs tOption && "with no number", tRan["said"], "<engine>: bad visual id" & return
      TestAssert tOption && "with no number: the status", tRan["status"] is not 0
   end repeat
   repeat for each item tOption in "-g,-geometry"
      put _Run(tOption) into tRan
      TestAssertIs tOption && "with none", tRan["said"], "<engine>: bad geometry" & return
      TestAssert tOption && "with none: the status", tRan["status"] is not 0
   end repeat
end TestBadOption

on TestFileThatIsNoStack
   local tRan, tFile
   put the tempName into tFile

   put _Run(quote & tFile & quote) into tRan
   TestAssertIs "no such file", tRan["said"], _CannotStart("failed to read stackfile")
   TestAssert "no such file: the status", tRan["status"] is not 0

   put "just some words" & return into url ("file:" & tFile)
   put _Run(quote & tFile & quote) into tRan
   TestAssertIs "not a stack, and not a script", tRan["said"], \
         "<engine>: Script has no handlers" & return & _CannotStart("failed to read stackfile")
   TestAssert "not a stack, and not a script: the status", tRan["status"] is not 0

   put _Lines("on startUp", "put 1 into", "end startUp") into url ("file:" & tFile)
   put _Run(quote & tFile & quote) into tRan
   TestAssertIs "a script with no name that does not compile", tRan["said"], \
         "<engine>: Script parsing error at line 2, column 5" & return & \
         _CannotStart("failed to read stackfile")
   TestAssert "a script with no name that does not compile: the status", tRan["status"] is not 0

   put _Lines("on startUp", "quit", "end startUp") into url ("file:" & tFile)
   put _Run(quote & tFile & quote) into tRan
   TestAssertIs "a script with no name", tRan["said"], _CannotStart("file is not a stack " & \
         "(a script-only stack's first line is script " & quote & "name" & quote & ")")
   TestAssert "a script with no name: the status", tRan["status"] is not 0
   delete file tFile
end TestFileThatIsNoStack

-- A script is compiled when the first message comes to its object. If it does
-- not compile, scriptParsingError tells of that; and if nobody handles that,
-- nothing did, and the engine went on without the script

-- Saves a stack with a button "broken", whose script does not compile
private function _FileWithBrokenButton
   local tFile
   put the tempName into tFile
   create invisible stack "Holder"
   set the defaultStack to "Holder"
   create button "broken"
   set the script of button "broken" to _Lines("on doIt", "put 1 into", "end doIt")
   save stack "Holder" as tFile
   delete stack "Holder"
   return tFile
end _FileWithBrokenButton

on TestScriptThatDoesNotCompile
   local tRan, tFile, tScript, tSaid
   put _FileWithBrokenButton() into tFile
   put _Lines("on openCard", \
         "insert the script of me into back", \
         "go invisible stack '" & tFile & "'", \
         "try", \
         "send 'doIt' to button 'broken' of stack 'Holder'", \
         "send 'doIt' to button 'broken' of stack 'Holder'", \
         "end try", \
         "quit 3", \
         "end openCard") into tScript
   put "<engine>: Script parsing error at line 2, column 5 in button " & \
         quote & "broken" & quote & return into tSaid

   put _RunScript("Main", tScript) into tRan
   TestAssertIs "a script that does not compile: once", tRan["said"], tSaid
   TestAssertIs "a script that does not compile: the engine goes on", tRan["status"], 3

   put _RunScript("Main", tScript & _Lines("on scriptParsingError", \
         "write the short name of the target to stdout", \
         "end scriptParsingError")) into tRan
   TestAssertIs "a library that handles it: is told", tRan["output"], "broken"
   TestAssertIs "a library that handles it: nobody else is", tRan["said"], empty

   put _RunScript("Main", tScript & _Lines("on scriptParsingError", \
         "pass scriptParsingError", \
         "end scriptParsingError")) into tRan
   TestAssertIs "a library that passes it on", tRan["said"], tSaid

   -- (The error of the handler is one in a try)
   put _RunScript("Main", tScript & _Lines("on scriptParsingError", \
         "get 1 / 0", \
         "end scriptParsingError")) into tRan
   TestAssertIs "a library that fails to tell of it", tRan["said"], tSaid

   -- (A deleted object is gone for good when the engine waits)
   put _RunScript("Main", tScript & _Lines("on scriptParsingError", \
         "delete the target", \
         "wait 50 milliseconds with messages", \
         "pass scriptParsingError", \
         "end scriptParsingError")) into tRan
   TestAssertIs "a library that deletes the object", tRan["said"], tSaid
   TestAssertIs "a library that deletes the object: the engine goes on", tRan["status"], 3
   delete file tFile
end TestScriptThatDoesNotCompile

on TestStackThatDoesNotCompile
   local tRan, tFile
   put _StackFile("Broken", _Lines("on openStack", "end openStack", empty, \
         "on other", "put 1 into", "end other")) into tFile
   put _RunScript("Main", _Lines("on openCard", \
         "go stack '" & tFile & "'", \
         "write the openStacks to stdout", \
         "quit 4", \
         "end openCard")) into tRan
   delete file tFile
   TestAssertIs "a stack whose script does not compile", tRan["said"], \
         "<engine>: Script parsing error at line 5, column 5 in stack " & \
         quote & "Broken" & quote & return
   TestAssert "a stack whose script does not compile opens", \
         "Broken" is among the lines of tRan["output"]
   TestAssertIs "a stack whose script does not compile: the engine goes on", tRan["status"], 4
end TestStackThatDoesNotCompile

-- The script that sets it gets that as the result, and is told nothing more
on TestSetScriptThatDoesNotCompile
   local tRan
   put _RunScript("Main", _Lines("on openCard", \
         "create button 'broken'", \
         "set the script of button 'broken' to 'on doIt' & return & 'put 1 into' & return & 'end doIt'", \
         "put the result is not empty into tToldOf", \
         "write tToldOf to stdout", \
         "try", \
         "send 'doIt' to button 'broken'", \
         "end try", \
         "quit 3", \
         "end openCard")) into tRan
   TestAssertIs "a script that is set: the result", tRan["output"], true
   TestAssertIs "a script that is set: nothing is said", tRan["said"], empty
end TestSetScriptThatDoesNotCompile

-- The line is one of the script that failed, whoever got the message
on TestWhichScriptFailed
   local tRan
   put _RunScript("Main", _Lines("on openCard", \
         "send 'quit 5' to me in 0 seconds", \
         "get 1 / 0", \
         "end openCard", \
         "on errorDialog", \
         "end errorDialog")) into tRan
   TestAssertIs "the stack's, of its card's message", tRan["said"], \
         "<engine>: Script execution error at line 3, column 1 in stack " & \
         quote & "Main" & quote & return
   TestAssertIs "the stack's, of its card's message: the status", tRan["status"], 5

   put _RunScript("Main", _Lines("on openCard", \
         "send 'quit' to me in 0 seconds", \
         "create button 'library'", \
         "set the script of button 'library' to return & 'on fails' & return & 'get 1 / 0' & return & 'end fails'", \
         "insert the script of button 'library' into back", \
         "fails", \
         "end openCard", \
         "on errorDialog", \
         "end errorDialog")) into tRan
   TestAssertIs "a library's", tRan["said"], \
         "<engine>: Script execution error at line 3, column 1 in button " & \
         quote & "library" & quote & return

   put _RunScript("Main", _Lines("on openCard", \
         "send 'quit' to me in 0 seconds", \
         "create button 'behavior'", \
         "set the script of button 'behavior' to 'on newButton' & return & return & 'get 1 / 0' & return & 'end newButton'", \
         "set the behavior of the templateButton to the long id of button 'behavior'", \
         "create button 'user'", \
         "end openCard", \
         "on errorDialog", \
         "end errorDialog")) into tRan
   TestAssertIs "a behavior's", tRan["said"], \
         "<engine>: Script execution error at line 3, column 1 in button " & \
         quote & "behavior" & quote & return
end TestWhichScriptFailed

-- "at line 0, column 0", and nothing of what was thrown
on TestThrow
   local tRan, tEnd
   put _Lines("end openCard", "on errorDialog", "end errorDialog") into tEnd

   put _RunScript("Main", _Lines("on openCard", \
         "send 'quit' to me in 0 seconds", \
         "throw 'no such customer'") & tEnd) into tRan
   TestAssertIs "what a script throws", tRan["said"], \
         "<engine>: Script execution error at line 3, column 1 in stack " & \
         quote & "Main" & quote & ": no such customer" & return

   put _RunScript("Main", _Lines("on openCard", \
         "send 'quit' to me in 0 seconds", \
         "fails", \
         "end openCard", \
         "on fails", \
         "throw 'one' & return & 'two'", \
         "end fails", \
         "on openCard") & tEnd) into tRan
   TestAssertIs "in a handler that is called, with two lines", tRan["said"], \
         "<engine>: Script execution error at line 6, column 1 in stack " & \
         quote & "Main" & quote & ": one" & return & "two" & return

   put _RunScript("Main", _Lines("on openCard", \
         "send 'quit' to me in 0 seconds", \
         "throw empty") & tEnd) into tRan
   TestAssertIs "nothing", tRan["said"], \
         "<engine>: Script execution error at line 3, column 1 in stack " & \
         quote & "Main" & quote & return

   put _RunScript("Main", _Lines("on openCard", \
         "send 'quit' to me in 0 seconds", \
         "try", \
         "throw 'first'", \
         "catch tError", \
         "throw tError & ' again'", \
         "end try") & tEnd) into tRan
   TestAssertIs "again, from a catch", tRan["said"], \
         "<engine>: Script execution error at line 6, column 1 in stack " & \
         quote & "Main" & quote & ": first again" & return

   put _RunScript("Main", _Lines("on openCard", \
         "try", \
         "throw 'caught'", \
         "end try", \
         "quit 6") & tEnd) into tRan
   TestAssertIs "what is caught is not said", tRan["said"], empty
   TestAssertIs "what is caught: the status", tRan["status"], 6
end TestThrow

-- (A letter that is not in ASCII was one byte, which a terminal shows as none,
-- or a question mark)
on TestOtherLetters
   local tRan, tScript, tName
   put _Lines("on openCard", \
         "send 'quit' to me in 0 seconds", \
         "set the name of this stack to 'Gr' & numToCodepoint(246) & 'n'", \
         "get 1 / 0", \
         "end openCard", \
         "on errorDialog", \
         "end errorDialog") into tScript
   put "Gr" & numToCodepoint(246) & "n" into tName
   if the platform is not "Linux" then
      put _RunScript("Main", tScript) into tRan
      TestAssertIs "a stack's name", tRan["said"], \
            "<engine>: Script execution error at line 4, column 1 in stack " & \
            quote & tName & quote & return
      if the platform is "Win32" then
         -- What a console has in America; this letter has the same place in
         -- Western Europe's
         put _RunScript("Main", tScript, "chcp 437 >nul &") into tRan
         TestAssert "a stack's name in a console with an old code page", \
               tRan["bytes"] contains quote & "Gr" & numToByte(148) & "n" & quote
      end if
      exit TestOtherLetters
   end if

   -- "C" is what a program has that cron or a container starts
   local tLocale
   repeat for each item tLocale in "C.UTF-8,C"
      put _RunScript("Main", tScript, "LC_ALL=" & tLocale) into tRan
      TestAssertIs "a stack's name with LC_ALL=" & tLocale, tRan["said"], \
            "<engine>: Script execution error at line 4, column 1 in stack " & \
            quote & tName & quote & return
   end repeat
end TestOtherLetters

-- A system without GTK, say. The engine ended without a word if it had nothing
-- to show a dialog with, and it looked for one program only
on TestLibraryThatIsMissing
   TestSkipIfNot "platform", "linux"
   local tFolder, tStack, tShown
   put the tempName into tFolder
   create folder tFolder
   -- (An empty file in its place, as nothing on a system can be taken away)
   put empty into url ("file:" & tFolder & "/libX11.so.6")
   put _StackFile("Main", _Lines("on startUp", "quit 7", "end startUp")) into tStack
   -- What shows the dialog here: a stand-in, which writes down what it is given
   create folder (tFolder & "/bin")
   put _Lines("#!/bin/sh", "for tArgument; do echo '$tArgument'; done > '" & tFolder & "/shown.part'", \
         "/bin/mv '" & tFolder & "/shown.part' '" & tFolder & "/shown'") into tShown
   replace "'" with quote in tShown
   put tShown into url ("file:" & tFolder & "/bin/xmessage")
   get shell("chmod +x" && quote & tFolder & "/bin/xmessage" & quote)

   -- (Without -ui, or it needs none of the libraries)
   get shell("PATH=" & quote & tFolder & "/bin" & quote && "DISPLAY= LD_LIBRARY_PATH=" & \
         quote & tFolder & quote && quote & _Engine() & quote && quote & tStack & quote && \
         "2>" & quote & tFolder & "/said" & quote)
   TestAssertIs "a library that is missing: the status", the result, 255
   TestAssertIs "a library that is missing: on the terminal", \
         url ("file:" & tFolder & "/said"), \
         "Fatal: failed to load library 'X11' (tried libX11.so.6)" & return
   -- The engine does not wait for the dialog
   repeat 100 times
      if there is a file (tFolder & "/shown") then exit repeat
      wait 50 milliseconds
   end repeat
   TestAssertIs "a library that is missing: in a dialog", \
         line -1 of url ("file:" & tFolder & "/shown"), \
         "Failed to load library 'X11' (tried libX11.so.6)"
   delete file tStack
   get shell("rm -r" && quote & tFolder & quote)
end TestLibraryThatIsMissing
