script "CoreFilesFilesWithoutMemory"
/*
Copyright (C) 2027 OXT-Beyond contributors.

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

-- Where there is no memory for a long text that comes from a file, a program or a
-- connection, or goes there, or for the names of many files, the script is told and has
-- nothing, and with memory the same step works as before. Some gave a part of it or said
-- nothing, or ended the engine.
-- (docs/development/memory-and-failures.md)
on TestFilesWithoutMemory
   TestSkipIfNot "platform", "Linux"
   TestSkipIfNot "shell"
   if the environment is "server" then
      throw "SKIP test runs a stack with -ui, which the server engine does not"
   end if
   local tEngine, tStack, tLog, tText, tStep, tLine, tTold
   set the itemDelimiter to ":"
   -- The address is <host>:<engine path>
   put item 2 to -1 of the address into tEngine
   set the itemDelimiter to slash
   put the effective filename of me into tStack
   put "_no-memory-files.livecodescript" into item -1 of tStack
   put the tempName into tLog
   get shell(format("ulimit -v 700000; OXT_NO_MEMORY_LOG=\"%s\" \"%s\" -ui \"%s\" 2>&1", \
         tLog, tEngine, tStack))
   put url ("file:" & tLog) into tText
   if tText is empty then
      TestSkip "files without memory", \
            "the engine does not start with 700 MB of address space"
      exit TestFilesWithoutMemory
   end if
   delete file tLog
   -- Told in the result, where the statement says there how it went, or with error 1. (Which
   -- of the two, and in which words, depends on where the memory ends)
   set the itemDelimiter to comma
   repeat for each word tStep in "socket read binary condition text numbers url binfile copied written put process names detailed"
      filter lines of tText with (tStep & ":*") into tLine
      TestAssertIs tStep, word 1 to 4 of tLine, tStep & ": true true true"
      put word 5 to -1 of tLine into tTold
      filter items of tTold without "error 1"
      filter items of tTold without "error reading file"
      filter items of tTold without "error writing file"
      filter items of tTold without "error normalizing line endings"
      filter items of tTold without "Out of memory"
      if tStep is "socket" then
         -- (Both ends of it are this stack, and either can be the one that has no memory. Now
         -- and then both have enough at once.)
         filter items of tTold without "socket is not open"
         filter items of tTold without "can't resolve hostname"
         TestAssertIs tStep && "is told", tTold, empty
      else
         TestAssert tStep && "is told", word 5 to -1 of tLine is not empty and tTold is empty
      end if
   end repeat
   TestAssertIs "the end", the last line of tText, "done"
end TestFilesWithoutMemory
