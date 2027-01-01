script "CoreEngineEnvironment"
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
The variables of the environment, which a script writes with a "$": what it
reads, and what a program that the engine starts gets of them.
*/

on TestSetup
   TestSkipIfNot "shell"
   set the hideConsoleWindows to true
end TestSetup

-- What a program sees: "[...]", or "not set". (On Windows "set" writes each one
-- whose name begins with pName, and "echo %...%" has nothing for an empty one.)
private function _InAProgram pName
   local tLine
   if the platform is "Win32" then
      repeat for each line tLine in shell("set" && pName)
         if tLine begins with pName & "=" then
            return "[" & char length(pName) + 2 to -1 of tLine & "]"
         end if
      end repeat
      return "not set"
   end if
   return shell(format("if [ \"${%s+x}\" ]; then printf '[%%s]' \"$%s\"; else printf 'not set'; fi", \
         pName, pName))
end _InAProgram

on TestReadAVariable
   TestAssert "the PATH is there", $PATH is not empty
   TestAssertIs "in any case", $path, $PATH
   TestAssertIs "one that is not there is empty", $OXT_TEST_NEVER_SET, empty
   TestAssertIs "and does not come to be", _InAProgram("OXT_TEST_NEVER_SET"), "not set"
   if the platform is not "Win32" then
      TestAssertIs "a program has the same PATH", _InAProgram("PATH"), "[" & $PATH & "]"
   end if
end TestReadAVariable

on TestSetAVariable
   put "one" into $OXT_TEST_SET
   TestAssertIs "put", $OXT_TEST_SET, "one"
   TestAssertIs "a program gets it", _InAProgram("OXT_TEST_SET"), "[one]"
   put " two" after $OXT_TEST_SET
   TestAssertIs "put after", _InAProgram("OXT_TEST_SET"), "[one two]"
   put "x" into word 1 of $OXT_TEST_SET
   TestAssertIs "put into a chunk", _InAProgram("OXT_TEST_SET"), "[x two]"
   replace "x" with "y" in $OXT_TEST_SET
   TestAssertIs "replace", $OXT_TEST_SET, "y two"
   put 5 into $OXT_TEST_SET
   add 1 to $OXT_TEST_SET
   TestAssertIs "add", _InAProgram("OXT_TEST_SET"), "[6]"
   do "put" && quote & "done" & quote && "into $OXT_TEST_DO"
   TestAssertIs "do", _InAProgram("OXT_TEST_DO"), "[done]"
   TestAssertIs "value()", value("$OXT_TEST_DO"), "done"
end TestSetAVariable

on TestSetToNothing
   put "one" into $OXT_TEST_EMPTY
   put empty into $OXT_TEST_EMPTY
   TestAssertIs "it is empty", $OXT_TEST_EMPTY, empty
   TestAssertIs "but there", _InAProgram("OXT_TEST_EMPTY"), "[]"
end TestSetToNothing

-- On Windows this ended the engine
on TestDeleteAVariable
   put "one" into $OXT_TEST_DELETED
   TestAssertIs "a program gets it", _InAProgram("OXT_TEST_DELETED"), "[one]"
   delete variable $OXT_TEST_DELETED
   TestAssertIs "it is empty then", $OXT_TEST_DELETED, empty
   TestAssertIs "and a program does not get it", _InAProgram("OXT_TEST_DELETED"), "not set"
   put "two" into $OXT_TEST_DELETED
   TestAssertIs "it can be set again", _InAProgram("OXT_TEST_DELETED"), "[two]"
end TestDeleteAVariable

-- A program gets the text of a number, with the numberFormat
on TestSetToANumber
   put 1 / 3 into $OXT_TEST_NUMBER
   TestAssertIs "a third", _InAProgram("OXT_TEST_NUMBER"), "[0.333333]"
   set the numberFormat to "0.00"
   put 1 / 3 into $OXT_TEST_NUMBER
   TestAssertIs "with another numberFormat", _InAProgram("OXT_TEST_NUMBER"), "[0.33]"
end TestSetToANumber

-- Names have capitals for a program on macOS and Linux, and for a script never
on TestTheCaseOfNames
   put "small" into $oxt_test_case
   TestAssertIs "a script", $OXT_TEST_CASE, "small"
   TestAssertIs "a program", _InAProgram("oxt_test_case"), "[small]"
   if the platform is "Win32" then
      TestAssertIs "with capitals", _InAProgram("OXT_TEST_CASE"), "[small]"
   else
      TestAssertIs "with capitals", _InAProgram("OXT_TEST_CASE"), "not set"
      -- It is still the variable that had the name first
      put "large" into $OXT_TEST_CASE
      TestAssertIs "set with capitals", _InAProgram("oxt_test_case") && _InAProgram("OXT_TEST_CASE"), \
            "[large] not set"
   end if
end TestTheCaseOfNames

on TestSetToAnArray
   put "one" into $OXT_TEST_ARRAY["a"]
   TestAssert "a script has the array", $OXT_TEST_ARRAY is an array
   TestAssertIs "with what is in it", $OXT_TEST_ARRAY["a"], "one"
   TestAssertIs "a program has nothing", _InAProgram("OXT_TEST_ARRAY"), "[]"
end TestSetToAnArray

on TestSeveralLines
   put "a=b" & LF & "c" into $OXT_TEST_LINES
   TestAssertIs "a script", $OXT_TEST_LINES, "a=b" & LF & "c"
   if the platform is "Win32" then
      TestAssertIs "a program", char 1 to 4 of _InAProgram("OXT_TEST_LINES"), "[a=b"
   else
      TestAssertIs "a program", _InAProgram("OXT_TEST_LINES"), "[a=b" & LF & "c]"
   end if
end TestSeveralLines

on TestVariablesAreGlobals
   global $OXT_TEST_GLOBAL
   put "one" into $OXT_TEST_GLOBAL
   TestAssert "the globals have it", "$OXT_TEST_GLOBAL" is among the items of the globals
   TestAssert "and those that the engine was started with", "$PATH" is among the items of the globals
   TestAssertIs "another handler gets it without a declaration", _OfAnotherHandler(), "one"
end TestVariablesAreGlobals

private function _OfAnotherHandler
   return $OXT_TEST_GLOBAL
end _OfAnotherHandler

-- An engine that this one starts has them, any sign too
on TestInherited
   local tStack, tOptions, tText, tLine
   TestSkipIf "environment", "server"
   put "caf" & numToCodepoint(0xE9) & "-" & numToCodepoint(0x20AC) & "-" & numToCodepoint(0x1F600) into tText
   put tText into $OXT_TEST_INHERITED
   put empty into $OXT_TEST_INHERITED_EMPTY
   put "a=b" into $OXT_TEST_INHERITED_EQUALS
   put the effective filename of me into tStack
   set the itemDelimiter to slash
   put "_environment.livecodescript" into item -1 of tStack
   if the environment contains "command line" then put "-ui" into tOptions
   TestRunStack tOptions, tStack
   get textDecode(it, "UTF-8")
   TestDiagnostic it
   TestAssertIs "one of any sign", line 1 of it, tText
   TestAssertIs "an empty one", line 2 of it, "[], true"
   TestAssertIs "one with an =", line 3 of it, "a=b"
   TestAssertIs "one that is not there", line 4 of it, "[], false"
end TestInherited

-- One whose name a script could not write is no global (a program can be given any)
on TestNamesThatAreNone
   local tStack, tOptions, tEngine
   TestSkipIf "environment", "server"
   TestSkipIfNot "platform", "MacOS,Linux"
   put the effective filename of me into tStack
   set the itemDelimiter to slash
   put "_environment.livecodescript" into item -1 of tStack
   if the environment contains "command line" then put "-ui" into tOptions
   set the itemDelimiter to ":"
   put item 2 to -1 of the address into tEngine
   get shell(format("env OXT_TEST_NAME=1 OXT-TEST-NAME=1 1OXT=1 \"%s\" %s \"%s\"", tEngine, tOptions, tStack))
   TestDiagnostic it
   TestAssertIs "those that are names, and those that are none", line 5 of it, "true,false,false"
end TestNamesThatAreNone
