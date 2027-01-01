script "CoreGraphicsImagesWithoutMemory"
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

-- Where there is no memory for what a script does with a picture, the script is told
-- (error 1), it has nothing, and the picture is as it was. With memory the same step
-- works again. Before, a flip, a turn and a crop ended the engine, an export said
-- nothing, and the others gave another reason.
-- (docs/development/memory-and-failures.md)
on TestImagesWithoutMemory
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
   put "_no-memory-images.livecodescript" into item -1 of tStack
   put the tempName into tLog
   get shell(format("ulimit -v 700000; OXT_NO_MEMORY_LOG=\"%s\" \"%s\" -ui \"%s\" 2>&1", \
         tLog, tEngine, tStack))
   put url ("file:" & tLog) into tText
   if tText is empty then
      TestSkip "images without memory", \
            "the engine does not start with 700 MB of address space"
      exit TestImagesWithoutMemory
   end if
   delete file tLog
   repeat for each item tStep in "pixels/alpha/picture/gif/png/jpeg/export/snapshot/setPixels/flip/rotate/crop/points/pattern/effect/polygon"
      filter lines of tText with (tStep & ":*") into tLine
      TestAssertIs tStep, tLine, tStep & ": 1 true true true true"
   end repeat
   TestAssertIs "the end", the last line of tText, "done"
end TestImagesWithoutMemory
