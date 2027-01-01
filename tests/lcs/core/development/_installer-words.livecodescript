script "_InstallerWords"
/*
Copyright (C) 2027 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */


-- Run by installer-words.livecodescript in the engine of the IDE, which makes
-- an installer for Linux of this same stack, the engine of installers and an
-- archive of files. The arguments are that engine, a folder for the files and
-- this stack. The test then runs the installer with the folder alone, and it
-- says what each word of its engine does with the archive.

local sProgress
local sFiles, sList, sCount

on startUp
   local tParameters, tError
   try
      if $2 is empty then
         SayWhatTheWordsDo $1
      else
         put $1 into tParameters["engine"]
         put $3 into tParameters["stackfile"]
         put $2 & "/app" into tParameters["output"]
         put $2 & "/files.zip" into tParameters["payload"]
         put TheArchive() into url ("binfile:" & tParameters["payload"])
         -- (the engine of an installer does not have these words)
         do "_internal deploy linux tParameters"
         Say "made", the result
      end if
   catch tError
      Say "error", tError
   end try
   quit
end startUp

private command SayWhatTheWordsDo pFolder
   local tName, tWords
   Say "list, not open", AnswerTo("payload list")
   Say "open", AnswerTo("payload open")
   Say "open again", AnswerTo("payload open")
   Say "list", AnswerTo("payload list")

   repeat for each item tName in "stored.txt,packed.txt,empty.txt,PACKED.TXT,nothing"
      Say "describe" && tName, AnswerTo(format("payload describe \"%s\"", tName))
   end repeat

   repeat for each item tName in "stored.txt,packed.txt,empty.txt,damaged.txt,damaged too.txt,nothing"
      put empty into sProgress
      Say "extract" && tName, AnswerTo(format("payload extract \"%s\"", tName))
      Say "progress" && tName, sProgress
      put empty into sProgress
      Say "to a file" && tName, AnswerTo(format("payload extract \"%s\" to \"%s/%s\"", tName, pFolder, tName)) \
            & return & url ("binfile:" & pFolder & slash & tName)
      Say "progress of the file" && tName, sProgress
   end repeat
   Say "to a file in no folder", AnswerTo(format("payload extract \"stored.txt\" to \"%s/no/stored.txt\"", pFolder))

   Say "patch", AnswerTo(format("payload patch \"change\" to \"old.txt\" into \"%s/new.txt\"", pFolder)) \
         & return & url ("binfile:" & pFolder & "/new.txt")
   Say "patch with what is none", AnswerTo(format("payload patch \"old.txt\" to \"change\" into \"%s/new 2.txt\"", pFolder)) \
         & return & url ("binfile:" & pFolder & "/new 2.txt")
   Say "patch with nothing", AnswerTo(format("payload patch \"nothing\" to \"old.txt\" into \"%s/new 3.txt\"", pFolder)) \
         & return & there is a file (pFolder & "/new 3.txt")
   Say "patch nothing", AnswerTo(format("payload patch \"change\" to \"nothing\" into \"%s/new 4.txt\"", pFolder)) \
         & return & there is a file (pFolder & "/new 4.txt")
   Say "patch in no folder", AnswerTo(format("payload patch \"change\" to \"old.txt\" into \"%s/no/new.txt\"", pFolder))

   Say "file to delete", AnswerTo(format("canDeleteFile \"%s/new.txt\"", pFolder))
   Say "file in no folder to delete", AnswerTo(format("canDeleteFile \"%s/no/new.txt\"", pFolder))
   Say "key to delete", AnswerTo(format("canDeleteKey \"%s\"", "HKEY_CURRENT_USER\Software"))
   Say "programs with a library", AnswerTo(format("listTasksWithModule \"%s\"", "no such library.so"))

   Say "close", AnswerTo("payload close")
   Say "close again", AnswerTo("payload close")
   repeat for each line tWords in format("list\ndescribe \"old.txt\"\nextract \"old.txt\"\npatch \"change\" to \"old.txt\" into \"%s/new 5.txt\"", pFolder)
      Say word 1 of tWords & ", closed", AnswerTo("payload" && tWords)
   end repeat
   Say "done", "true"
end SayWhatTheWordsDo

-- The engine that makes the installer reads this script too, and does not have
-- these words
private function AnswerTo pWords
   put "as before" into it
   do "_internal" && pWords
   return the result & return & it
end AnswerTo

on payloadProgress pName, pDone, pSize
   put pName && pDone && pSize & return after sProgress
end payloadProgress

private command Say pName, pValue
   write pName & tab & urlEncode(textEncode(pValue, "UTF-8")) & return to stdout
end Say

-- The archive. Of each file it has the checksum and the size, so that it is
-- seen when one is damaged
private function TheArchive
   local tText, tNumber
   -- (longer than what comes out of it at once)
   repeat with tNumber = 1 to 30000
      put tNumber & comma after tText
   end repeat
   AddFile "stored.txt", "it is as it is", "stored", "whole"
   AddFile "packed.txt", tText, "packed", "whole"
   AddFile "empty.txt", empty, "stored", "whole"
   AddFile "damaged.txt", "it was not this", "stored", "damaged"
   AddFile "damaged too.txt", "nor was it this", "packed", "damaged"
   AddFile "old.txt", "abcdefgh", "stored", "whole"
   -- 4 bytes that are 1 more than those of the old file, 2 of its own, and then 3
   -- bytes from the old file's 6th on. First come the lengths
   AddFile "change", BigNumbers("24,7,2,9,4,2,1,3,0,0") & numToByte(1) & numToByte(1) & numToByte(1) & numToByte(1) \
         & NumberIn(0, 3) & "xy", "packed", "whole"
   return sFiles & sList & "PK" & NumberIn(1541, 2) & NumberIn(0, 4) & NumberIn(sCount, 2) & NumberIn(sCount, 2) \
         & NumberIn(the number of bytes of sList, 4) & NumberIn(the number of bytes of sFiles, 4) & NumberIn(0, 2)
end TheArchive

private command AddFile pName, pBytes, pHow, pState
   local tPacked, tChecksum, tKind, tSame
   -- (that has 10 bytes before what is packed, and the checksum and the size after it)
   put compress(pBytes) into tPacked
   put byte -8 to -5 of tPacked into tChecksum
   if pState is "damaged" then put NumberIn(1, 4) into tChecksum
   if pHow is "packed" then
      put 8 into tKind
      put byte 11 to -9 of tPacked into tPacked
   else
      put 0 into tKind
      put pBytes into tPacked
   end if
   -- what the two places that tell of a file have in common
   put NumberIn(20, 2) & NumberIn(0, 2) & NumberIn(tKind, 2) & NumberIn(0, 4) & tChecksum \
         & NumberIn(the number of bytes of tPacked, 4) & NumberIn(the number of bytes of pBytes, 4) \
         & NumberIn(the number of bytes of pName, 2) & NumberIn(0, 2) into tSame
   put "PK" & NumberIn(513, 2) & NumberIn(20, 2) & tSame & NumberIn(0, 10) \
         & NumberIn(the number of bytes of sFiles, 4) & pName after sList
   put "PK" & NumberIn(1027, 2) & tSame & pName & tPacked after sFiles
   add 1 to sCount
end AddFile

-- A number in so many bytes, the lowest first
private function NumberIn pNumber, pSize
   local tBytes
   repeat pSize times
      put numToByte(pNumber mod 256) after tBytes
      put pNumber div 256 into pNumber
   end repeat
   return tBytes
end NumberIn

-- Each number in 4 bytes, the lowest last
private function BigNumbers pNumbers
   local tNumber, tBytes
   repeat for each item tNumber in pNumbers
      put binaryEncode("N", tNumber) after tBytes
   end repeat
   return tBytes
end BigNumbers
