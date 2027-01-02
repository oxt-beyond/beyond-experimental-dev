script "CoreDatabaseDatabaseWithoutMemory"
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

-- Where there is no memory for what a script gets from a database or gives it, the script is
-- told, either with an error or with the text that a failed query gives ("revdberr," and the
-- reason), and the database is as it was. With memory the same step works again. Before, a long
-- value ended the engine.
-- (docs/development/memory-and-failures.md)
on TestDatabaseWithoutMemory
   TestSkipIfNot "platform", "Linux"
   TestSkipIfNot "shell"
   TestSkipIfNot "database", "sqlite"
   if the environment is "server" then
      throw "SKIP test runs a stack with -ui, which the server engine does not"
   end if
   local tEngine, tStack, tLog, tText, tStep, tLine
   set the itemDelimiter to ":"
   -- The address is <host>:<engine path>
   put item 2 to -1 of the address into tEngine
   set the itemDelimiter to slash
   put the effective filename of me into tStack
   put "_no-memory-database.livecodescript" into item -1 of tStack
   put the tempName into tLog
   get shell(format("ulimit -v 700000; OXT_NO_MEMORY_LIBRARIES=\"%s\" OXT_NO_MEMORY_LOG=\"%s\" \"%s\" -ui \"%s\" 2>&1", \
         TestGetBinariesPath(), tLog, tEngine, tStack))
   put url ("file:" & tLog) into tText
   if tText is empty then
      TestSkip "databases without memory", \
            "the engine does not start with 700 MB of address space"
      exit TestDatabaseWithoutMemory
   end if
   delete file tLog
   repeat for each item tStep in "value/variable/text/insert/insertBinary/statement/query"
      filter lines of tText with (tStep & ":*") into tLine
      TestAssertIs tStep, tLine, tStep & ": told same works"
   end repeat
   TestAssertIs "the end", the last line of tText, "done"
end TestDatabaseWithoutMemory
