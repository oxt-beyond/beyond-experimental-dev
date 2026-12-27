script "CoreEngineCommandArgs"
-- Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
-- (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
-- Seth Morrow (2026); its Git history and CHANGELOG.md say what changed.

/*
Copyright (C) 2017 LiveCode Ltd.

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

on TestCommandName
    -- Bug 20478: run a subprocess in which we get the commandName and
    -- then quit, to test that it no longer crashes
   local tStackToRun, tOptions
   put the effective filename of me into tStackToRun
   set the itemdelimiter to slash
   if the environment is "server" then
      put "_commandname.lc" into item -1 of tStackToRun
   else
      put "_commandname.livecodescript" into item -1 of tStackToRun
      if the environment contains "command line" then
         put "-ui" into tOptions
      end if
   end if
   TestRunStack tOptions, tStackToRun
   TestAssert "command name does not crash on quit", the result is empty
end TestCommandName

on TestCommandLineOptions
   -- The engine takes these options for itself, wherever they are, and says
   -- nothing of them. They chose how an engine before LiveCode 7 drew on X11,
   -- and change nothing since; a command line may have them still
   TestSkipIfNot "shell"
   TestSkipIf "standalone"
   if the environment is "server" then
      TestSkip "the options of an engine that runs stacks", "the server engine has others"
      exit TestCommandLineOptions
   end if

   local tStack, tOptions
   put the effective filename of me into tStack
   set the itemDelimiter to slash
   put "_commandoptions.livecodescript" into item -1 of tStack
   if the environment contains "command line" then
      put "-ui" into tOptions
   end if

   TestRunStack tOptions, tStack, "one two"
   TestAssertIs "the $ variables without an option", line 1 of it, \
         "_commandoptions.livecodescript/one/two"

   TestRunStack tOptions && "-s -sharedoff +s", tStack, "+sharedon one -x two -xftoff"
   TestDiagnostic it
   TestAssertIs "the $ variables have none of the options", line 1 of it, \
         "_commandoptions.livecodescript/one/two"
   TestAssert "the commandArguments have them all", line 2 of it ends with \
         "-s/-sharedoff/+s/_commandoptions.livecodescript/+sharedon/one/-x/two/-xftoff/"
end TestCommandLineOptions

-- OXT-Beyond: the name of a file on Linux can have bytes that are no text. One
-- of those among the arguments ended the engine before any script ran.
on TestArgumentsThatAreNotText
   local tStack, tEngine, tOptions, tLocale, tExpected
   TestSkipIfNot "platform", "Linux"
   TestSkipIfNot "shell"
   TestSkipIf "standalone"
   if the environment is "server" then
      TestSkip "arguments that are not text", "the stack is not run by a server engine"
      exit TestArgumentsThatAreNotText
   end if

   put the effective filename of me into tStack
   set the itemDelimiter to slash
   put "_odd-arguments.livecodescript" into item -1 of tStack
   -- (the address is <host>:<engine path>)
   set the itemDelimiter to ":"
   put item 2 to -1 of the address into tEngine
   if the environment contains "command line" then put "-ui" into tOptions

   put "111 110 101" & return & "99 97 102 233" & return & \
         "98 97 100 65533 65533" & return & "65533 120" & return into tExpected
   repeat for each item tLocale in "C:C.UTF-8"
      get shell(format("LC_ALL=%s OXT_ODD_VALUE=$(printf '\\303') exec \"%s\" %s \"%s\"", \
            tLocale, tEngine, tOptions, tStack) && \
            "one $(printf 'caf\303\251') $(printf 'bad\377\376') $(printf '\303x')")
      TestAssertIs "with the locale" && tLocale, it, tExpected
   end repeat
end TestArgumentsThatAreNotText

command _TestCommandArgumentsZeroIndexError
	return commandArguments(0)
end _TestCommandArgumentsZeroIndexError

command _TestCommandArgumentsNegativeIndexError
	return commandArguments(-1)
end _TestCommandArgumentsNegativeIndexError

on TestCommandArguments
	TestAssertThrow "command arguments invalid index (0) throws", \
		_TestCommandArgumentsZeroIndexError, the long id of me, \
		EE_COMMANDARGUMENTS_BADPARAM
		
	TestAssertThrow "command arguments invalid index (-1) throws", \
		_TestCommandArgumentsNegativeIndexError, the long id of me, \
		EE_COMMANDARGUMENTS_BADPARAM		
end TestCommandArguments
