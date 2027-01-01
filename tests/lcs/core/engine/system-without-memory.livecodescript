script "CoreEngineSystemWithoutMemory"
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

-- Where there is no memory for something large that comes from the system or goes to it
-- (the names of a folder's files, what is on the clipboard, a command line, a variable
-- of the environment), the script is told (error 1) and has nothing, and with memory
-- the same step works as before. A long list of files was empty, a text from the
-- clipboard lost its styles, and a program was not started, all without a word.
-- (docs/development/memory-and-failures.md)
on TestSystemWithoutMemory
   TestSkipIfNot "platform", "Linux"
   TestSkipIfNot "shell"
   if the environment is "server" then
      throw "SKIP test runs a stack with -ui, which the server engine does not"
   end if
   local tEngine, tStack, tLog, tFolder, tText, tStep, tLine
   set the itemDelimiter to ":"
   -- The address is <host>:<engine path>
   put item 2 to -1 of the address into tEngine
   set the itemDelimiter to slash
   put the effective filename of me into tStack
   put "_no-memory-system.livecodescript" into item -1 of tStack
   put the tempName into tLog
   put the tempName into tFolder
   create folder tFolder
   -- (names of about 200 chars, 3,000 for files and as many for folders)
   put "a name that takes as much room as it can, " into tText
   repeat 3 times
      put tText after tText
   end repeat
   get shell(format("cd \"%s\" && seq -f \"%s%%.0f\" 3000 | tr '\\n' '\\0' | xargs -0 touch", \
         tFolder, char 1 to 190 of tText))
   get shell(format("cd \"%s\" && seq -f \"folder %s%%.0f\" 3000 | tr '\\n' '\\0' | xargs -0 mkdir", \
         tFolder, char 1 to 190 of tText))
   get shell(format("ulimit -v 700000; OXT_NO_MEMORY_LOG=\"%s\" OXT_NO_MEMORY_FOLDER=\"%s\" \"%s\" -ui \"%s\" 2>&1", \
         tLog, tFolder, tEngine, tStack))
   put url ("file:" & tLog) into tText
   get shell(format("rm -r \"%s\"", tFolder))
   if tText is empty then
      TestSkip "the system without memory", \
            "the engine does not start with 700 MB of address space"
      exit TestSystemWithoutMemory
   end if
   delete file tLog
   repeat for each word tStep in "files folders clipboardFiles clipboardRtf clipboardPage clipboardWords environment program"
      filter lines of tText with (tStep & ":*") into tLine
      TestAssertIs tStep, tLine, tStep & ": 1 true true"
   end repeat
   TestAssertIs "the end", the last line of tText, "done"
end TestSystemWithoutMemory
