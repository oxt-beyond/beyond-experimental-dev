script "CoreEngineShell"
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
shell() gives the whole output of its command while other children of
the engine end around it. On Linux the engine's SIGCHLD handler checks
the engine's processes (waitpid), which can change errno; a signal that
came between shell()'s read() and its errno check could make a "try
again" look like a failure and end the read early, and the server's
wait for more output looked at errno after a poll that had succeeded
and could spin there at 100% CPU (HyperXTalk's fix, by Stam
Kapetanakis). The results are the ones shell() always gave: the output
in full, and an empty result for a command that succeeds.
*/

on TestShellGivesWholeOutputWhileChildrenEnd
   TestSkipIf "platform", "Win32"
   TestSkipIfNot "shell"

   local tCommand, tOut, tWhole
   -- Background children end while the command is still writing, so
   -- SIGCHLD comes in the middle of the read.
   put "for i in 1 2 3 4 5; do (sleep 0.0$i; exit 0) & done; " & \
         "printf a; sleep 0.03; printf b; sleep 0.03; printf c; wait" into tCommand
   put 0 into tWhole
   repeat with i = 1 to 20
      put shell(tCommand) into tOut
      if tOut is "abc" then add 1 to tWhole
   end repeat
   TestAssert "shell() gave the whole output 20 times out of 20 (" & tWhole & ")", tWhole is 20
end TestShellGivesWholeOutputWhileChildrenEnd

on TestShellOutputOfACommandThatFails
   TestSkipIf "platform", "Win32"
   TestSkipIfNot "shell"

   get shell("printf out; exit 3")
   TestAssert "the output of a command that fails", it is "out"
   get shell("printf out")
   TestAssert "the result is empty for a command that succeeds", the result is empty
end TestShellOutputOfACommandThatFails

-- What shell() leaves in the result: the command's exit code, one byte of
-- it, and nothing for 0
on TestShellResult
   TestSkipIf "platform", "Win32"
   TestSkipIfNot "shell"

   local tOut, tResult
   put shell("printf out; exit 3") into tOut
   put the result into tResult
   TestAssertIs "the exit code", tResult, "3"
   TestAssertIs "beside the output", tOut, "out"
   get shell("exit 300")
   TestAssertIs "the exit code is one byte", the result, "44"
   put shell("no-such-command-here") into tOut
   put the result into tResult
   TestAssertIs "a command that is not there", tResult, "127"
   TestAssert "the shell says so in the output", tOut contains "no-such-command-here"
   get shell("kill -9 $$")
   TestAssertIs "a shell ended by a signal has no exit code", the result, ""
end TestShellResult

on TestShellOutputBytes
   TestSkipIf "platform", "Win32"
   TestSkipIfNot "shell"

   TestAssertIs "standard error is in the output", shell("echo problem 1>&2"), "problem" & LF
   TestAssertIs "line endings are kept", shell("printf 'a\r\nb\rc\n'"), \
         "a" & numToChar(13) & LF & "b" & numToChar(13) & "c" & LF
   get shell("printf 'a\000b'")
   TestAssert "a null byte is kept", it is ("a" & numToByte(0) & "b") and the number of chars in it is 3
   TestAssertIs "a command of several lines", shell("printf a" & LF & "printf b"), "ab"
   TestAssertIs "a command that reads finds the end of its input", shell("cat"), ""
   get shell("head -c 3000000 /dev/zero | tr '\0' x")
   TestAssertIs "three million characters", the number of chars in it, "3000000"
end TestShellOutputBytes

-- shell() returns when the output is closed by everything that has it, and
-- gives the command up to a second more to end after that
on TestShellWaits
   TestSkipIf "platform", "Win32"
   TestSkipIfNot "shell"

   local tStart, tTook, tResult
   put the milliseconds into tStart
   get shell("sleep 0.7 & printf a")
   put the milliseconds - tStart into tTook
   TestAssert "a background command that holds the output is waited for (" & tTook & ")", \
         tTook >= 650

   put the milliseconds into tStart
   get shell("sleep 5 >/dev/null 2>&1 & printf a")
   put the milliseconds - tStart into tTook
   TestAssert "one that does not is not (" & tTook & ")", it is "a" and tTook < 3000
end TestShellWaits

-- An engine with more than 1,023 files open ended in the wait for the command: that
-- had room for so many only.
on TestShellWithManyFilesOpen
   local tChild, tEngine, tFolder, tOptions, tOutput
   TestSkipIfNot "platform", "MacOS,Linux"
   TestSkipIfNot "shell"
   TestSkipIf "standalone"
   put the effective filename of me into tChild
   set the itemDelimiter to slash
   put "_shell-with-many-files.livecodescript" into item -1 of tChild
   set the itemDelimiter to ":"
   -- (the address is <host>:<engine path>)
   put item 2 to -1 of the address into tEngine
   if the environment contains "command line" then put "-ui" into tOptions
   put the tempName into tFolder
   create folder tFolder
   put shell(format("ulimit -n 2048; OXT_MANY_FILES='%s' exec \"%s\" %s \"%s\" 2>&1", \
         tFolder, tEngine, tOptions, tChild)) into tOutput
   get shell("rm -rf '" & tFolder & "'")
   TestAssertIs "what it says", tOutput, "1100 files are open" & LF & "[the output]" & LF
end TestShellWithManyFilesOpen

on TestShellCommandThatRunsOn
   -- One that the engine ends has no code of its own: -1, always. (Now and then
   -- its result was empty.) The server engine waits for 20 milliseconds only: see
   -- tools/ci/tests/test_server_shell_exit.py
   TestSkipIf "platform", "Win32"
   TestSkipIf "environment", "server"
   TestSkipIfNot "shell"

   local tStart, tTook, tResult
   get shell("exec >/dev/null 2>&1; sleep 0.4; exit 5")
   TestAssertIs "a command that ends soon after its output gives its code", the result, "5"
   put the milliseconds into tStart
   get shell("exec >/dev/null 2>&1; sleep 6; exit 5")
   put the result into tResult
   put the milliseconds - tStart into tTook
   TestAssertIs "one that runs on is ended", tResult, "-1"
   TestAssert "after about a second (" & tTook & ")", tTook < 4000
end TestShellCommandThatRunsOn

on TestShellCommandProperty
   TestSkipIf "platform", "Win32"
   TestSkipIfNot "shell"

   local tShell
   put the shellCommand into tShell
   TestAssertIs "the shellCommand is /bin/sh", tShell, "/bin/sh"
   set the shellCommand to "/no/such/shell"
   get shell("echo a")
   put the result into tShell
   TestAssertIs "a shell that is not there gives no output", it, ""
   TestAssertIs "and the code 255", tShell, "255"
   set the shellCommand to "/bin/sh"
end TestShellCommandProperty

-- A command longer than a pipe holds (65536 bytes on Linux)
on TestShellLongCommand
   TestSkipIf "platform", "Win32"
   TestSkipIfNot "shell"

   local tCommand
   put ": 0123456789abcdef0123456789abcdef0123456789abcdef0123456" & LF into tCommand
   repeat 12 times
      put tCommand after tCommand
   end repeat
   put "printf done" after tCommand
   TestAssert "the command is long", the number of chars in tCommand > 200000
   TestAssertIs "it runs to its end", shell(tCommand), "done"
end TestShellLongCommand

-- What it writes meanwhile is more than a pipe holds, too: a command that has to
-- wait for room there reads no more of itself
on TestShellLongCommandThatWrites
   TestSkipIf "platform", "Win32"
   TestSkipIfNot "shell"

   local tLine, tCommand, tOutput, tGot, tResult
   put "0123456789abcdef0123456789abcdef0123456789abcdef0123456" & LF into tLine
   put "echo" && tLine into tCommand
   put tLine into tOutput
   repeat 12 times
      put tCommand after tCommand
      put tOutput after tOutput
   end repeat
   TestAssert "the output is long", the number of chars in tOutput > 200000
   put shell(tCommand & "exit 3") into tGot
   put the result into tResult
   TestAssert "all of it is there", tGot is tOutput
   TestAssertIs "with the exit code", tResult, "3"
end TestShellLongCommandThatWrites

-- cmd.exe, without a console window of its own on the screen
private function _ShellInWindows pCommand, @rResult
   local tShown, tOutput
   put the hideConsoleWindows into tShown
   set the hideConsoleWindows to true
   put shell(pCommand) into tOutput
   put the result into rResult
   set the hideConsoleWindows to tShown
   return tOutput
end _ShellInWindows

on TestShellInWindows
   TestSkipIfNot "platform", "Win32"

   local tOut, tResult
   put _ShellInWindows("echo out& exit 3", tResult) into tOut
   TestAssertIs "the output, its line ending as one linefeed", tOut, "out" & LF
   TestAssertIs "the exit code", tResult, "3"
   put _ShellInWindows("echo problem 1>&2", tResult) into tOut
   TestAssertIs "standard error is in the output", word 1 of tOut, "problem"
   TestAssertIs "no exit code for one that succeeds", tResult, ""
   put _ShellInWindows("no-such-command-here", tResult) into tOut
   TestAssert "the shell says a command is not there", tOut contains "no-such-command-here"
   TestAssertIs "with its exit code", tResult, "1"
   put _ShellInWindows("findstr x", tResult) into tOut
   TestAssertIs "a command that reads finds the end of its input", tOut, ""
   TestAssertIs "and says that nothing was found", tResult, "1"
end TestShellInWindows

-- More than a pipe holds
on TestShellLongOutputInWindows
   TestSkipIfNot "platform", "Win32"

   local tOut, tResult
   put _ShellInWindows("(for /L %i in (1,1,9000) do @echo line %i)& exit 5", tResult) into tOut
   TestAssertIs "all of it is there", the number of lines of tOut, 9000
   TestAssertIs "its first line", word 2 of line 1 of tOut, 1
   TestAssertIs "its last line", word 2 of line 9000 of tOut, 9000
   TestAssertIs "its length", the number of chars in tOut, 88893
   TestAssertIs "with the exit code", tResult, "5"
end TestShellLongOutputInWindows

-- On Windows shell() returns when the command has ended, also when a program
-- that it leaves behind has the output still
on TestShellWaitsInWindows
   TestSkipIfNot "platform", "Win32"

   local tOut, tResult, tStart, tTook
   put the milliseconds into tStart
   put _ShellInWindows("start /B ping -n 6 127.0.0.1 >&2 & echo started& exit 4", tResult) into tOut
   put the milliseconds - tStart into tTook
   TestAssert "the output of the command is there", tOut contains "started"
   TestAssertIs "with its exit code", tResult, "4"
   TestAssert "the program that runs on is not waited for (" & tTook & ")", tTook < 4000
end TestShellWaitsInWindows

on TestShellCommandPropertyInWindows
   TestSkipIfNot "platform", "Win32"

   local tShell, tError, tResult
   put the shellCommand into tShell
   TestAssert "the shellCommand is cmd.exe (" & tShell & ")", tShell ends with "cmd.exe"
   set the shellCommand to "no-such-shell-here.exe"
   try
      get _ShellInWindows("echo a", tResult)
   catch tError
   end try
   set the shellCommand to tShell
   TestAssert "a shell that is not there is an error", item 1 of line 1 of tError is 539
end TestShellCommandPropertyInWindows
