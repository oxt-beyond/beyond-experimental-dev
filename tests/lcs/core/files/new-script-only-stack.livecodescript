script "CoreFilesNewScriptOnlyStack"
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

-- The line endings of a script-only stack that a script makes. They were never
-- set, so the file was written with line feeds, carriage returns or both,
-- after what was in memory where the stack was made. An engine of its own runs
-- this, as Linux and macOS can fill the memory that a program is given.

on TestNewScriptOnlyStackLineEndings
   TestSkipIfNot "shell"
   TestSkipIfNot "write"
   TestSkipIf "standalone"
   if the environment is "server" then
      TestSkip "line endings of a new script-only stack", "the server engine runs no stacks with -ui"
      exit TestNewScriptOnlyStackLineEndings
   end if

   local tStack, tFolder, tOldFill, tOldScribble, tResult, tName
   put the effective filename of me into tStack
   set the itemDelimiter to slash
   put "_new-script-only-stack.livecodescript" into item -1 of tStack
   set the itemDelimiter to comma
   put the temporary folder & slash & "new-script-only-" & the seconds & "-" & random(100000) into tFolder
   create folder tFolder

   put $MALLOC_PERTURB_ into tOldFill
   put $MallocPreScribble into tOldScribble
   -- (every byte is 170 then, on both)
   put 85 into $MALLOC_PERTURB_
   put 1 into $MallocPreScribble
   try
      TestRunStack "-ui", tStack, quote & tFolder & quote
      put the result into tResult
   catch tResult
   end try
   put tOldFill into $MALLOC_PERTURB_
   put tOldScribble into $MallocPreScribble
   TestDiagnostic "the engine said:" && tResult

   repeat for each item tName in "created,cloned,loaded"
      TestAssertIs "a stack that was" && tName, \
            __LineEndings(tFolder & slash & tName & ".livecodescript"), "line feeds"
   end repeat
   TestAssertIs "a clone of one with carriage returns", \
         __LineEndings(tFolder & slash & "returns.livecodescript"), "carriage returns"

   repeat for each item tName in "created,cloned,loaded,source,returns"
      delete file (tFolder & slash & tName & ".livecodescript")
   end repeat
   delete folder tFolder
end TestNewScriptOnlyStackLineEndings

private function __LineEndings pPath
   local tBytes
   if there is not a file pPath then
      return "no file"
   end if
   put URL ("binfile:" & pPath) into tBytes
   if numToByte(13) & numToByte(10) is in tBytes then
      return "both"
   else if numToByte(13) is in tBytes then
      return "carriage returns"
   else if numToByte(10) is in tBytes then
      return "line feeds"
   end if
   return "none"
end __LineEndings
