script "CoreEngineObjectsWithoutMemory"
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

-- Where there is no memory for an object with many parts, as a card with a thousand buttons or a
-- menu with thousands of lines, there is none of it, and the script is told. With memory the same
-- step works as before. A copy of such a card, or its menu, ended the engine.
-- (docs/development/memory-and-failures.md)
on TestObjectsWithoutMemory
   TestSkipIfNot "platform", "Linux"
   TestSkipIfNot "shell"
   if the environment is "server" then
      throw "SKIP test runs a stack with -ui, which the server engine does not"
   end if
   local tEngine, tStack, tLog, tText, tStep, tLine
   set the itemDelimiter to ":"
   -- The address is <host>:<engine path>
   put item 2 to -1 of the address into tEngine
   set the itemDelimiter to slash
   put the effective filename of me into tStack
   put "_no-memory-objects.livecodescript" into item -1 of tStack
   put the tempName into tLog
   get shell(format("ulimit -v 700000; OXT_NO_MEMORY_LOG=\"%s\" \"%s\" -ui \"%s\" 2>&1", \
         tLog, tEngine, tStack))
   put url ("file:" & tLog) into tText
   if tText is empty then
      TestSkip "objects without memory", \
            "the engine does not start with 700 MB of address space"
      exit TestObjectsWithoutMemory
   end if
   delete file tLog
   set the itemDelimiter to comma
   repeat for each word tStep in "opened fromData saved clonedStack clonedCard clonedField grouped substacks menu listed imported"
      filter lines of tText with (tStep & ":*") into tLine
      TestAssertIs tStep, word 1 to 3 of tLine, tStep & ": true true"
      -- (How much memory there is at once, and which of its steps comes to the end of it,
      -- is not always the same)
      TestAssert tStep && "is told", word 4 to -1 of tLine is among the items of ",error 1"
   end repeat
   TestAssertIs "the end", the last line of tText, "done"
end TestObjectsWithoutMemory
