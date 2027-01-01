script "ExternalsOldExternal"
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

-- What an external of the older kind, made with libexternal, gets from the engine and has it do:
-- variables, arrays, fields, pictures, values and messages. The external is _old-external.c,
-- which is compiled here, and _old-external.livecodescript has it ask.

local sFolder, sExternal

on TestSetup
   TestSkipIfNot "platform", "Linux"
   TestSkipIfNot "shell"
   if the environment is "server" then
      throw "SKIP test runs a stack with -ui, which the server engine does not"
   end if
   if shell("command -v cc") is empty then
      throw "SKIP test needs a C compiler"
   end if

   local tOutput, tRepository
   put TestGetEngineRepositoryPath() into tRepository
   put TestMakeFolder() into sFolder
   put sFolder & "/oldexternal.so" into sExternal
   put shell("cc -shared -fPIC -w -I" & _Quoted(tRepository & "/libexternal/include") && \
         "-o" && _Quoted(sExternal) && _Quoted(_Beside("_old-external.c")) && \
         _Quoted(tRepository & "/libexternal/src/external.c") && "2>&1") into tOutput
   if there is not a file sExternal then throw "the external does not compile:" && tOutput
end TestSetup

on TestTeardown
   if sFolder is not empty then TestRemoveFolder sFolder
end TestTeardown

private function _Quoted pText
   return quote & pText & quote
end _Quoted

private function _Beside pName
   local tPath
   put the effective filename of me into tPath
   set the itemDelimiter to slash
   put pName into item -1 of tPath
   return tPath
end _Beside

private command _AssertAnswers pKind, pExpected
   local tAnswers, tLine, tCount
   TestRunStack "-ui", _Beside("_old-external.livecodescript"), _Quoted(sExternal) && pKind
   put it into tAnswers
   TestAssertIs "the engine ends as it should", the result, empty
   repeat for each line tLine in pExpected
      add 1 to tCount
      TestAssertIs pKind && char 1 to offset(": ", tLine) - 1 of tLine, line tCount of tAnswers, tLine
   end repeat
   TestAssertIs pKind & ": no more than that", the number of lines of tAnswers, tCount
end _AssertAnswers

private function _Answers
   return url ("file:" & TestGetInputFile("old-external-answers.txt"))
end _Answers

on TestOldExternal
   _AssertAnswers "native", _Answers()
end TestOldExternal

-- A handler for UTF-8 gets the same. But a field's text is UTF-8 for the other kind, too: so that
-- one loses an accented letter
on TestOldExternalInUTF8
   local tExpected
   put _Answers() into tExpected
   replace "field: new caf" & return with "field: new caf<233>" & return in tExpected
   _AssertAnswers "UTF-8", tExpected
end TestOldExternalInUTF8

-- An external seldom looks at whether the engine did what it asked. So where there is no memory
-- for that, the script is told (error 1). With memory the same works again.
-- (docs/development/memory-and-failures.md)
on TestOldExternalWithoutMemory
   local tEngine, tLog, tText, tStep, tLine
   set the itemDelimiter to ":"
   -- The address is <host>:<engine path>
   put item 2 to -1 of the address into tEngine
   put the tempName into tLog
   get shell(format("ulimit -v 700000; OXT_NO_MEMORY_LOG=\"%s\" \"%s\" -ui \"%s\" \"%s\" 2>&1", \
         tLog, tEngine, _Beside("_no-memory-external.livecodescript"), sExternal))
   put url ("file:" & tLog) into tText
   if tText is empty then
      TestSkip "an older external without memory", \
            "the engine does not start with 700 MB of address space"
      exit TestOldExternalWithoutMemory
   end if
   delete file tLog
   repeat for each item tStep in "getGlobal:setGlobal:getVariable:getElement:getArray:value:toUTF8"
      filter lines of tText with (tStep & ":*") into tLine
      TestAssertIs tStep, tLine, tStep & ": told works"
   end repeat
   TestAssertIs "the end", the last line of tText, "done"
end TestOldExternalWithoutMemory
