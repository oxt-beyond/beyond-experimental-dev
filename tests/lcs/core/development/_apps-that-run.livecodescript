script "_AppsThatRun"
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


-- Run by apps-that-run.livecodescript in the engine of the IDE, which makes an
-- app for Linux of this same stack and another engine. The arguments are what
-- to make, the engine for it, a folder for the files, and this stack. The test
-- then runs the app, without arguments, and it says what it has in it.

on startUp
   local tParameters
   try
      if $1 is empty then
         SayWhatIsInside
      else
         put $2 into tParameters["engine"]
         put $4 into tParameters["stackfile"]
         put $3 & "/app" into tParameters["output"]
         switch $1
            case "installer"
               put $3 & "/files.zip" into tParameters["payload"]
               put ArchiveOf("one.txt" & return & "a folder/two.txt" & return & "three") into url ("binfile:" & tParameters["payload"])
               break
            case "module"
               put $3 & "/module.lcm" into tParameters["modules"]
               put "no.such.module" into url ("binfile:" & tParameters["modules"])
               break
            case "long module"
               put $3 & "/module.lcm" into tParameters["modules"]
               repeat 100 times
                  put "no.such.module" after url ("binfile:" & tParameters["modules"])
               end repeat
               break
         end switch
         -- (the engine of an app does not have these words)
         do "_internal deploy linux tParameters"
         Say "made", the result
         switch $1
            case "no stack"
               PutIn tParameters["output"], empty
               break
            case "script first"
               PutIn tParameters["output"], SectionOf(10, "write 1 to stdout" & numToByte(0))
               break
            case "less than it says"
               PutIn tParameters["output"], byte 1 to -5 of SectionOf(12, "one:two" & numToByte(0))
               break
            case "a second that is none"
               PutIn tParameters["output"], SectionOf(4, "script" && quote & "One" & quote) & SectionOf(7, "this is no stack")
               break
            case "a second script that is none"
               PutIn tParameters["output"], SectionOf(4, "script" && quote & "One" & quote) & SectionOf(8, "this is no stack")
               break
         end switch
      end if
   catch tError
      Say "error", tError
   end try
   quit
end startUp

private command SayWhatIsInside
   Say "runs", "true"
   -- (these are words of the engine of installers alone)
   do "_internal payload open"
   Say "opened", the result
   do "_internal payload list"
   Say "files", it
end SayWhatIsInside

private command Say pName, pValue
   write pName & tab & urlEncode(textEncode(pValue, "UTF-8")) & return to stdout
end Say

-- What an app has in it is a list of sections. Each says what kind it is and how
-- long, and ends at a multiple of 4
private function SectionOf pKind, pBytes
   local tLength
   put the number of bytes of pBytes into tLength
   return numToByte(pKind) & numToByte(tLength div 65536) & numToByte(tLength div 256 mod 256) & numToByte(tLength mod 256) \
         & pBytes & NumberIn(0, (4 - tLength mod 4) mod 4)
end SectionOf

-- Puts these sections where an app has its stack and the rest. (The first, of
-- kind 1, has 8 bytes, and the last, of kind 0, has none.)
private command PutIn pApp, pSections
   local tApp, tParts, tSections, tSection, tNames, tCount, tHeader, tSize, tPlace, tWord
   put SectionOf(1, NumberIn(0, 8)) & pSections & SectionOf(0, empty) into tParts
   -- (packed as what can't be made shorter is)
   put numToByte(1) & NumberIn(the number of bytes of tParts, 2) & NumberIn(65535 - the number of bytes of tParts, 2) before tParts
   put NumberIn(0, 4 + (4 - the number of bytes of tParts mod 4) mod 4) after tParts
   put NumberIn(the number of bytes of tParts + 4, 4) before tParts

   put url ("binfile:" & pApp) into tApp
   -- (an app for 32 bits has shorter numbers, so that they are elsewhere)
   if byte 5 of tApp is numToByte(1) then
      put 33 into tHeader
      put 49 into tCount
      put 40 into tSize
      put 16 into tPlace
      put 4 into tWord
   else
      put 41 into tHeader
      put 61 into tCount
      put 64 into tSize
      put 24 into tPlace
      put 8 into tWord
   end if
   put NumberAt(tApp, tHeader, tWord) + 1 into tSections
   put NumberAt(tApp, tSections + tSize * NumberAt(tApp, tCount + 2, 2) + tPlace, tWord) + 1 into tNames
   put NumberAt(tApp, tCount, 2) into tCount
   repeat with tSection = tSections to tSections + tSize * (tCount - 1) step tSize
      get tNames + NumberAt(tApp, tSection, 4)
      if byte it to it + 8 of tApp is ".project" & numToByte(0) then
         get NumberAt(tApp, tSection + tPlace, tWord)
         put tParts into byte it + 1 to it + the number of bytes of tParts of tApp
         put tApp into url ("binfile:" & pApp)
         Say "changed", the result
         exit repeat
      end if
   end repeat
end PutIn

-- The number of so many bytes at a place, the lowest first
private function NumberAt pBytes, pAt, pSize
   local tNumber, tAt
   repeat with tAt = pAt + pSize - 1 down to pAt
      put 256 * tNumber + byteToNum(byte tAt of pBytes) into tNumber
   end repeat
   return tNumber
end NumberAt

-- A number in so many bytes, the lowest first
private function NumberIn pNumber, pSize
   local tBytes
   repeat pSize times
      put numToByte(pNumber mod 256) after tBytes
      put pNumber div 256 into pNumber
   end repeat
   return tBytes
end NumberIn

-- An archive of these files, each with nothing in it
private function ArchiveOf pNames
   local tName, tSame, tFiles, tList
   repeat for each line tName in pNames
      -- what the two places that tell of a file have in common
      put NumberIn(20, 2) & NumberIn(0, 20) & NumberIn(the number of chars of tName, 2) & NumberIn(0, 2) into tSame
      put "PK" & NumberIn(513, 2) & NumberIn(20, 2) & tSame & NumberIn(0, 10) \
            & NumberIn(the number of bytes of tFiles, 4) & tName after tList
      put "PK" & NumberIn(1027, 2) & tSame & tName after tFiles
   end repeat
   return tFiles & tList & "PK" & NumberIn(1541, 2) & NumberIn(0, 4) & NumberIn(the number of lines of pNames, 2) \
         & NumberIn(the number of lines of pNames, 2) & NumberIn(the number of bytes of tList, 4) \
         & NumberIn(the number of bytes of tFiles, 4) & NumberIn(0, 2)
end ArchiveOf
