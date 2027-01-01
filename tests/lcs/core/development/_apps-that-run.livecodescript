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
