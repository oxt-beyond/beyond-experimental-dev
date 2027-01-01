script "_WindowsPrograms"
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


-- Run by windows-programs.livecodescript in the engine of the IDE: a program
-- for Windows that is the least of one, the headers and a table of resources.
-- "app" makes an app of it, for which the third argument is 32 or 64, for the
-- processor; "sign" signs it with a store of certificates. The second argument
-- is a folder for the files. What is found goes to the output, a line for each:
-- a name, a tab, and the value as a URL has it.

local sFolder
-- the parts of a table of resources while it is made, and where its next folder goes
local sFolders, sNames, sPlaces, sData, sNext

-- where the parts of the table are in the engine
constant kNames = 1024, kPlaces = 2048, kData = 3072
-- the last bit of a number, which says that it leads to a name or a folder
constant kLeads = 2147483648
-- the address of the table in the engine
constant kAddress = 12288

on startUp
   put $2 into sFolder
   try
      if $1 is "app" then
         MakeApp $3
      else
         SignWithAStore
      end if
   catch tError
      Say "error", tError
   end try
   quit
end startUp

private command MakeApp pBits
   local tParameters, tResources
   -- each is its kind, name and language, and what is in it
   put "TYPELIB,STANDALONE,1033,a library of types" & return & "TYPELIB,2,1033,another" \
         & return & "WAVE,A,0,one letter" & return & "WAVE,AN OPENING SOUND,0,a sound" \
         & return & "WAVE,THE SOUND OF THE END,0,and one more" & return & "10,NOTES,1033,a text" \
         & return & "10,7,1031,ein Text" & return & "10,7,1033,a text with a number" into tResources
   WriteFile "stack.livecodescript", "script" && quote & "TheStackOfTheApp" & quote
   WriteFile "engine.exe", EngineWith(tResources, pBits)
   put sFolder & "/engine.exe" into tParameters["engine"]
   put sFolder & "/stack.livecodescript" into tParameters["stackfile"]
   put sFolder & "/app.exe" into tParameters["output"]
   _internal deploy windows tParameters
   Say "result", the result
   Say "in the engine", ResourcesIn(ReadFile("engine.exe"))
   Say "in the app", ResourcesIn(ReadFile("app.exe"))
end MakeApp

private command SignWithAStore
   local tParameters
   WriteFile "app.exe", EngineWith("10,1,0,a text", 64)
   WriteFile "store.p12", "a certificate and its key"
   put sFolder & "/app.exe" into tParameters["input"]
   put sFolder & "/signed.exe" into tParameters["output"]
   put sFolder & "/store.p12" into tParameters["certstore"]
   _internal sign windows tParameters
   Say "result", the result
end SignWithAStore

private command Say pName, pValue
   write pName & tab & urlEncode(textEncode(pValue, "UTF-8")) & return to stdout
end Say

private command WriteFile pFile, pBytes
   put pBytes into url ("binfile:" & sFolder & "/" & pFile)
end WriteFile

private function ReadFile pFile
   return url ("binfile:" & sFolder & "/" & pFile)
end ReadFile

private function Zeros pHowMany
   local tBytes
   repeat pHowMany times
      put numToByte(0) after tBytes
   end repeat
   return tBytes
end Zeros

private function Padded pBytes, pHowMany
   return pBytes & Zeros(pHowMany - the number of bytes of pBytes)
end Padded

-- A number in so many bytes, the lowest first
private function NumberIn pNumber, pSize
   local tBytes
   repeat pSize times
      put numToByte(pNumber mod 256) after tBytes
      put pNumber div 256 into pNumber
   end repeat
   return tBytes
end NumberIn

private function NumberAt pBytes, pAt, pSize
   local tNumber
   put 0 into tNumber
   repeat with i = pSize down to 1
      put tNumber * 256 + byteToNum(byte pAt + i of pBytes) into tNumber
   end repeat
   return tNumber
end NumberAt

-- What is in the headers of a program: the number of its sections, where its
-- table of resources is in the file, and the address that this place has
private function ResourcesAt pProgram
   local tHead, tSection
   put NumberAt(pProgram, 60, 4) into tHead
   put tHead + 24 + NumberAt(pProgram, tHead + 20, 2) into tSection
   repeat NumberAt(pProgram, tHead + 6, 2) times
      if byte tSection + 1 to tSection + 5 of pProgram is ".rsrc" then
         return NumberAt(pProgram, tSection + 20, 4) & comma & NumberAt(pProgram, tSection + 12, 4)
      end if
      add 40 to tSection
   end repeat
   return empty
end ResourcesAt

----------------------------------------------------------------
-- An engine with these resources

private function EngineWith pResources, pBits
   local tProgram, tOptional, tTable
   -- the table of resources is the third that the header has the place of
   if pBits is 64 then
      put Padded(Padded(NumberIn(523, 2), 128) & NumberIn(kAddress, 4) & NumberIn(4096, 4), 240) into tOptional
   else
      put Padded(Padded(NumberIn(267, 2), 112) & NumberIn(kAddress, 4) & NumberIn(4096, 4), 224) into tOptional
   end if
   put Padded("MZ", 60) & NumberIn(64, 4) into tProgram
   put "PE" & Zeros(2) & NumberIn(34404, 2) & NumberIn(2, 2) & Zeros(12) \
         & NumberIn(the number of bytes of tOptional, 2) & NumberIn(0, 2) & tOptional after tProgram
   put Padded(".project", 8) & NumberIn(4096, 4) & NumberIn(8192, 4) & NumberIn(4096, 4) & NumberIn(4096, 4) \
         & Zeros(12) & NumberIn(64, 4) after tProgram
   put Padded(".rsrc", 8) & NumberIn(4096, 4) & NumberIn(kAddress, 4) & NumberIn(4096, 4) & NumberIn(8192, 4) \
         & Zeros(12) & NumberIn(64, 4) after tProgram

   put empty into sFolders
   put empty into sNames
   put empty into sPlaces
   put empty into sData
   put 0 into sNext
   get AddFolder(pResources)
   put empty into tTable
   repeat while sFolders[the number of bytes of tTable] is not empty
      put sFolders[the number of bytes of tTable] after tTable
   end repeat
   put Padded(Padded(Padded(tTable, kNames) & sNames, kPlaces) & sPlaces, kData) & sData into tTable
   return Padded(tProgram, 8192) & Padded(tTable, 4096)
end EngineWith

-- A folder of the table, with what is in it. It gives the folder's place
private function AddFolder pResources
   local tPlace, tEntry, tEntries, tInside, tLine, tNamed, tBytes
   put 0 into tNamed
   repeat for each line tLine in pResources
      put item 1 of tLine into tEntry
      if tEntry is not among the lines of tEntries then
         put tEntry & return after tEntries
         if tEntry is not a number then
            add 1 to tNamed
         end if
      end if
      put item 2 to -1 of tLine & return after tInside[tEntry]
   end repeat

   put sNext into tPlace
   add 16 + 8 * the number of lines of tEntries to sNext
   put Zeros(12) & NumberIn(tNamed, 2) & NumberIn(the number of lines of tEntries - tNamed, 2) into tBytes
   repeat for each line tEntry in tEntries
      if tEntry is a number then
         put NumberIn(tEntry, 4) after tBytes
      else
         put NumberIn(kLeads + kNames + the number of bytes of sNames, 4) after tBytes
         put NumberIn(the number of chars of tEntry, 2) & textEncode(tEntry, "UTF-16LE") after sNames
      end if
      if the number of items of line 1 of tInside[tEntry] is 1 then
         put NumberIn(kPlaces + the number of bytes of sPlaces, 4) after tBytes
         put word 1 to -1 of tInside[tEntry] into tLine
         put NumberIn(kAddress + kData + the number of bytes of sData, 4) \
               & NumberIn(the number of bytes of tLine, 4) & NumberIn(1252, 4) & NumberIn(0, 4) after sPlaces
         put tLine after sData
      else
         put NumberIn(kLeads + AddFolder(tInside[tEntry]), 4) after tBytes
      end if
   end repeat
   put tBytes into sFolders[tPlace]
   return tPlace
end AddFolder

----------------------------------------------------------------
-- The resources of a program, as they were for EngineWith

private function ResourcesIn pProgram
   local tPlaces, tLines
   put ResourcesAt(pProgram) into tPlaces
   put FolderAt(pProgram, item 1 of tPlaces, item 2 of tPlaces, 0, empty) into tLines
   return char 1 to -2 of tLines
end ResourcesIn

private function FolderAt pProgram, pTable, pAddress, pAt, pBefore
   local tEntry, tName, tLeads, tLines, tText
   put pTable + pAt + 16 into tEntry
   repeat NumberAt(pProgram, pTable + pAt + 12, 2) + NumberAt(pProgram, pTable + pAt + 14, 2) times
      put NumberAt(pProgram, tEntry, 4) into tName
      if tName >= kLeads then
         put pTable + tName - kLeads into tName
         put textDecode(byte tName + 3 to tName + 2 + 2 * NumberAt(pProgram, tName, 2) of pProgram, "UTF-16LE") into tName
      end if
      put NumberAt(pProgram, tEntry + 4, 4) into tLeads
      if tLeads >= kLeads then
         put FolderAt(pProgram, pTable, pAddress, tLeads - kLeads, pBefore & tName & comma) after tLines
      else
         put pTable + tLeads into tLeads
         put NumberAt(pProgram, tLeads, 4) - pAddress + pTable into tText
         put pBefore & tName & comma & byte tText + 1 to tText + NumberAt(pProgram, tLeads + 4, 4) of pProgram & return after tLines
      end if
      add 8 to tEntry
   end repeat
   return tLines
end FolderAt
