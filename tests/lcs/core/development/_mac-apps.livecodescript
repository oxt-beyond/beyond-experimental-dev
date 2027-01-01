script "MacApps"
/*
Copyright (C) 2026 OXT-Beyond contributors.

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


-- Run by mac-apps.livecodescript in the engine of the IDE: apps for the Mac
-- made of engines that are the least of one, the headers and a few bytes for
-- what they would do. The first argument says which of the parts here, the
-- second is a folder for the files. What a part finds goes to the output, a
-- line for each: a name, a tab, and the value as a URL has it.

local sFolder, sBigEndian, sMagic

constant kPowerPC = 18, kIntel32 = 7, kIntel64 = 16777223, kArm = 12, kArm64 = 16777228

on startUp
   local tError
   put $2 into sFolder
   put false into sBigEndian
   try
      dispatch $1 to me
      if it is not "handled" then
         Say "error", "there is no part" && $1
      end if
   catch tError
      Say "error", tError
   end try
   quit
end startUp

private command Say pName, pValue
   write pName & tab & urlEncode(textEncode(pValue, "UTF-8")) & return to stdout
end Say

private command WriteFile pFile, pBytes
   put pBytes into url ("binfile:" & sFolder & "/" & pFile)
end WriteFile

private function ReadFile pFile
   return url ("binfile:" & sFolder & "/" & pFile)
end ReadFile

----------------------------------------------------------------
-- The bytes of a program for the Mac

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

-- Numbers of four bytes each, in the order of the processor
private function Numbers pNumbers
   local tNumber, tBytes, tFour
   repeat for each item tNumber in pNumbers
      put empty into tFour
      repeat 4 times
         if sBigEndian then
            put numToByte(tNumber mod 256) before tFour
         else
            put numToByte(tNumber mod 256) after tFour
         end if
         put tNumber div 256 into tNumber
      end repeat
      put tFour after tBytes
   end repeat
   return tBytes
end Numbers

private function NumberAt pBytes, pAt
   local tNumber, i
   put 0 into tNumber
   repeat with i = 1 to 4
      if sBigEndian then
         put tNumber * 256 + byteToNum(byte pAt + i of pBytes) into tNumber
      else
         put tNumber * 256 + byteToNum(byte pAt + 5 - i of pBytes) into tNumber
      end if
   end repeat
   return tNumber
end NumberAt

private function LoadCommand pKind, pBytes
   return Numbers(pKind & comma & the number of bytes of pBytes + 8) & pBytes
end LoadCommand

-- A segment, which has one section or none. Here its address is its place in
-- the file
private function SegmentOf pIs64, pName, pSectionName, pAt, pSize
   local tSection, tCount
   put 0 into tCount
   if pSectionName is not empty then
      put 1 into tCount
      if pIs64 then
         put Padded(pSectionName, 16) & Padded(pName, 16) & Numbers(pAt & ",0," & pSize & ",0," & pAt & ",0,0,0,0,0,0,0") into tSection
      else
         put Padded(pSectionName, 16) & Padded(pName, 16) & Numbers(pAt & comma & pSize & comma & pAt & ",0,0,0,0,0,0") into tSection
      end if
   end if
   if pIs64 then
      return LoadCommand(25, Padded(pName, 16) & Numbers(pAt & ",0," & pSize & ",0," & pAt & ",0," & pSize & ",0,7,7," & tCount & ",0") & tSection)
   end if
   return LoadCommand(1, Padded(pName, 16) & Numbers(pAt & comma & pSize & comma & pAt & comma & pSize & ",7,7," & tCount & ",0") & tSection)
end SegmentOf

private function Dylib pPath
   return LoadCommand(12, Numbers("24,0,0,0") & Padded(pPath, 64))
end Dylib

private function CocoaDylib
   return Dylib("/System/Library/Frameworks/Cocoa.framework/Versions/A/Cocoa")
end CocoaDylib

-- The head of a program, of pSize bytes
private function Head pProcessor, pCommands, pSize, pKind
   local tHead, tCount, tAt, tKind
   put 0 into tCount
   put 0 into tAt
   repeat while tAt < the number of bytes of pCommands
      add 1 to tCount
      add NumberAt(pCommands, tAt + 4) to tAt
   end repeat
   put 2 into tKind
   if pKind is not empty then
      put pKind into tKind
   end if
   if pProcessor is kIntel64 or pProcessor is kArm64 then
      put Numbers(4277009103) into tHead
   else
      put Numbers(4277009102) into tHead
   end if
   put Numbers(pProcessor & ",0," & tKind & comma & tCount & comma & the number of bytes of pCommands & ",0") after tHead
   if pProcessor is kIntel64 or pProcessor is kArm64 then
      put Numbers(0) after tHead
   end if
   return Padded(tHead & pCommands, pSize)
end Head

-- A program with a place for a stack, which pMore may have another before,
-- and after it what the system looks up, which moves when the stack has
-- another size
private function EngineFor pProcessor, pBefore, pAfter
   local tIs64, tCommands
   put pProcessor is kIntel64 or pProcessor is kArm64 into tIs64
   put pBefore & SegmentOf(tIs64, "__PROJECT", "__project", 8192, 4096) \
         & SegmentOf(tIs64, "__LINKEDIT", empty, 12288, 64) & pAfter into tCommands
   return Head(pProcessor, tCommands, 4096) & Padded("the payload", 4096) & Padded("the project", 4096) & Padded("what follows", 64)
end EngineFor

private function Payload pProcessor
   return SegmentOf(pProcessor is kIntel64 or pProcessor is kArm64, "__PAYLOAD", "__payload", 4096, 4096)
end Payload

-- What the system looks up: each kind, and its places in the file. The
-- programs for the PowerPC are from before there was the second half
private function LookedUp
   local tCommands
   put LoadCommand(2, Numbers("12288,1,12300,8")) \
         & LoadCommand(11, Numbers("0,1,1,1,2,1,12304,1,12308,1,12312,1,12316,1,12320,1,12324,1")) \
         & LoadCommand(22, Numbers("12328,1")) \
         & LoadCommand(27, "0123456789abcdef") \
         & LoadCommand(5, Numbers("1,1,7")) into tCommands
   if not sBigEndian then
      put LoadCommand(29, Numbers("12332,4")) \
            & LoadCommand(34, Numbers("12336,4,12340,4,12344,4,12348,4,12352,4")) \
            & LoadCommand(38, Numbers("12356,4")) \
            & LoadCommand(41, Numbers("12360,4")) \
            & LoadCommand(36, Numbers("657664,657920")) after tCommands
   end if
   return tCommands
end LookedUp

-- What a program has, a line for each command: its number, and its numbers
-- or its name. Where it starts is pAt
private function CommandsOf pProgram, pAt
   local tCount, tLines, tKind, tSize, tHead, tNumbers, i, tText
   put NumberAt(pProgram, pAt + 16) into tCount
   put 28 into tHead
   if NumberAt(pProgram, pAt) is 4277009103 then
      put 32 into tHead
   end if
   add tHead to pAt
   repeat tCount times
      put NumberAt(pProgram, pAt) into tKind
      put NumberAt(pProgram, pAt + 4) into tSize
      put empty into tNumbers
      if tKind is among the items of "1,25" then
         put byte pAt + 9 to pAt + 24 of pProgram into tText
         replace numToByte(0) with empty in tText
         put space & tText after tNumbers
         repeat with i = 24 to tSize - 4 step 4
            -- (the names of a section are no numbers)
            if not (i >= 72 and i < 104 and tKind is 25) and not (i >= 56 and i < 88 and tKind is 1) then
               put comma & NumberAt(pProgram, pAt + i) after tNumbers
            end if
         end repeat
      else if tKind is 27 then
         put space & byte pAt + 9 to pAt + 24 of pProgram after tNumbers
      else if tKind is not 12 then
         repeat with i = 8 to tSize - 4 step 4
            put comma & NumberAt(pProgram, pAt + i) after tNumbers
         end repeat
      end if
      put tKind & tNumbers & return after tLines
      add tSize to pAt
   end repeat
   return char 1 to -2 of tLines
end CommandsOf

-- The commands of pAfter, with the numbers that pBefore has too as they are
-- and the others as what was added
private function Changes pBefore, pAfter
   local tLine, tItem, tLines, tText, tOld
   put pAfter into tLines
   repeat with tLine = 1 to the number of lines of tLines
      repeat with tItem = 2 to the number of items of line tLine of tLines
         put item tItem of line tLine of pBefore into tOld
         put item tItem of line tLine of tLines into tText
         if tText is not tOld then
            put "+" & tText - tOld into item tItem of line tLine of tLines
         end if
      end repeat
   end repeat
   return tLines
end Changes

private function Deployed pSystem, pParameters
   local tKey
   repeat for each item tKey in "engine,engine_ppc,engine_x86,stackfile,payload,output"
      if pParameters[tKey] is not empty then
         put sFolder & "/" before pParameters[tKey]
      end if
   end repeat
   switch pSystem
      case "mac"
         _internal deploy macosx pParameters
         break
      case "ios"
         _internal deploy ios pParameters
         break
      case "ios in an app"
         _internal deploy iosembedded pParameters
         break
      case "android"
         _internal deploy android pParameters
         break
      case "android in an app"
         _internal deploy androidembedded pParameters
         break
      case "web"
         _internal deploy emscripten pParameters
         break
   end switch
   return the result
end Deployed

private function ProjectOf pFile
   _internal extract "__PROJECT" "__project" from (sFolder & "/" & pFile)
   return it
end ProjectOf

private command WriteStack
   WriteFile "stack.livecodescript", "script" && quote & "TheStackOfTheApp" & quote & return & "-- with some text of its own"
   WriteFile "payload.bin", "some other data"
end WriteStack

----------------------------------------------------------------
-- The parts

-- An engine for one processor: what follows the stack has moved
command OneProcessor
   local tParameters, tApp, tName, tProcessor, tEngine
   WriteStack
   put "stack.livecodescript" into tParameters["stackfile"]
   put "engine" into tParameters["engine"]
   put "app" into tParameters["output"]
   repeat for each item tName in "intel32,intel64,arm64"
      switch tName
         case "intel32"
            put kIntel32 into tProcessor
            break
         case "intel64"
            put kIntel64 into tProcessor
            break
         default
            put kArm64 into tProcessor
      end switch
      put EngineFor(tProcessor, CocoaDylib(), LookedUp()) into tEngine
      WriteFile "engine", tEngine
      Say tName, Deployed("mac", tParameters)
      put ReadFile("app") into tApp
      Say tName && "moved", Changes(CommandsOf(tEngine, 0), CommandsOf(tApp, 0))
      Say tName && "stack", byte 8193 to 24576 of tApp is ProjectOf("app") and byte 8193 to 12288 of tApp is not byte 8193 to 12288 of tEngine
      Say tName && "before it", byte 4097 to 4107 of tApp
      Say tName && "after it", byte 24577 to 24588 of tApp
   end repeat
end OneProcessor

-- Other data before the stack
command WithOtherData
   local tParameters, tApp
   WriteStack
   put "stack.livecodescript" into tParameters["stackfile"]
   put "engine" into tParameters["engine"]
   put "app" into tParameters["output"]
   put "payload.bin" into tParameters["payload"]
   WriteFile "engine", EngineFor(kIntel64, CocoaDylib() & Payload(kIntel64), LookedUp())
   Say "deployed", Deployed("mac", tParameters)
   put ReadFile("app") into tApp
   Say "its size and the data", NumberAt(tApp, 4096) && byte 4101 to 4115 of tApp
   Say "moved", line 1 to 4 of Changes(CommandsOf(ReadFile("engine"), 0), CommandsOf(tApp, 0))
   WriteFile "engine", EngineFor(kIntel32, CocoaDylib() & Payload(kIntel32), LookedUp())
   Say "intel32 deployed", Deployed("mac", tParameters)
   Say "intel32 moved", line 1 to 4 of Changes(CommandsOf(ReadFile("engine"), 0), CommandsOf(ReadFile("app"), 0))
   -- the stack is that of an app without other data
   delete variable tParameters["payload"]
   WriteFile "engine", EngineFor(kIntel64, CocoaDylib(), LookedUp())
   Say "deployed without", Deployed("mac", tParameters)
   Say "the stack", byte 20485 to 20500 of tApp is byte 8197 to 8212 of ReadFile("app") and the number of bytes of tApp > 36864
   Say "after the stack", byte 36865 to 36876 of tApp
end WithOtherData

-- The oldest system that the app is for, and its number
command VersionAndNumber
   local tParameters, tApp, tVersions, tEngine
   WriteStack
   put "stack.livecodescript" into tParameters["stackfile"]
   put "engine" into tParameters["engine"]
   put "app" into tParameters["output"]
   put "00112233-4455-6677-8899-aabbccddeeff" into tParameters["uuid"]
   put "11.2.1" into tParameters["min_os_version"]
   WriteFile "engine", EngineFor(kIntel64, CocoaDylib(), LookedUp())
   Say "one version", Deployed("mac", tParameters)
   put ReadFile("app") into tApp
   -- 11.2.1 is 0B 02 01
   Say "its number", line -1 of CommandsOf(tApp, 0)
   Say "has its own identity", tApp contains (binaryEncode("H*", "00112233445566778899aabbccddeeff"))
   put "10.15" into tVersions["x86-64"]
   put "12" into tVersions["arm64"]
   put tVersions into tParameters["min_os_version"]
   Say "by processor", Deployed("mac", tParameters)
   Say "its number by processor", line -1 of CommandsOf(ReadFile("app"), 0)
   delete variable tVersions["x86-64"]
   put tVersions into tParameters["min_os_version"]
   Say "of another processor", Deployed("mac", tParameters)
   Say "its number as it was", line -1 of CommandsOf(ReadFile("app"), 0)
   put "not a number" into tParameters["uuid"]
   Say "no identity", Deployed("mac", tParameters)
end VersionAndNumber

-- The list of the programs in a file for more than one processor, which is
-- always written with the greatest part of a number first
private function FatHead pPrograms
   local tHead, tLine, tCount, tWas
   put sBigEndian into tWas
   put true into sBigEndian
   repeat for each line tLine in pPrograms
      put Numbers(tLine & ",12") after tHead
      add 1 to tCount
   end repeat
   put Numbers(3405691582 & comma & tCount) before tHead
   put tWas into sBigEndian
   return Padded(tHead, 4096)
end FatHead

private function ProgramsOf pFile
   local tHead, tCount, tWas, tLines, i
   put sBigEndian into tWas
   put true into sBigEndian
   put byte 1 to 4096 of ReadFile(pFile) into tHead
   put NumberAt(tHead, 4) into tCount
   repeat with i = 0 to tCount - 1
      put NumberAt(tHead, 8 + i * 20) & comma & NumberAt(tHead, 16 + i * 20) & comma & NumberAt(tHead, 20 + i * 20) & return after tLines
   end repeat
   put tWas into sBigEndian
   return char 1 to -2 of tLines
end ProgramsOf

command MoreProcessors
   local tParameters, tApp, tEngine, tLine, tProgram
   WriteStack
   put "stack.livecodescript" into tParameters["stackfile"]
   put "engine" into tParameters["engine"]
   put "app" into tParameters["output"]
   put FatHead(kIntel32 & ",3,4096,12352" & return & kIntel64 & ",3,20480,12352" & return & kArm64 & ",0,36864,12352") into tEngine
   put Padded(EngineFor(kIntel32, CocoaDylib(), empty), 16384) after tEngine
   put Padded(EngineFor(kIntel64, CocoaDylib(), empty), 16384) after tEngine
   put EngineFor(kArm64, CocoaDylib(), empty) after tEngine
   WriteFile "engine", tEngine
   Say "all", Deployed("mac", tParameters)
   Say "its programs", ProgramsOf("app")
   put ReadFile("app") into tApp
   repeat for each line tLine in ProgramsOf("app")
      put item 2 of tLine into tProgram
      Say "program" && item 1 of tLine, NumberAt(tApp, tProgram + 4) is item 1 of tLine \
            and byte tProgram + 8193 to tProgram + 8212 of tApp is byte 1 to 20 of ProjectOf("app") \
            and byte tProgram + 24577 to tProgram + 24588 of tApp is "what follows"
   end repeat
   put "x86-64,arm64" into tParameters["architectures"]
   Say "two of them", Deployed("mac", tParameters)
   Say "the two programs", ProgramsOf("app")
   put "i386,armv6,armv7,armv7s,ppc,ppc64" into tParameters["architectures"]
   Say "one of them", Deployed("mac", tParameters)
   Say "the one program", ProgramsOf("app")
   put "no such processor" into tParameters["architectures"]
   try
      get Deployed("mac", tParameters)
      Say "no such processor", "no error"
   catch tApp
      Say "no such processor", "an error"
   end try
end MoreProcessors

-- The first Macs that had both: an engine for each in a file of its own
command PowerPCAndIntel
   local tParameters, tApp, tPowerPC, tIntel, tChanges
   WriteStack
   put EngineFor(kIntel32, CocoaDylib(), LookedUp()) into tIntel
   WriteFile "intel", tIntel
   put true into sBigEndian
   put EngineFor(kPowerPC, CocoaDylib(), LookedUp()) into tPowerPC
   WriteFile "powerpc", tPowerPC
   put "stack.livecodescript" into tParameters["stackfile"]
   put "app" into tParameters["output"]
   put "powerpc" into tParameters["engine_ppc"]
   Say "powerpc", Deployed("mac", tParameters)
   put ReadFile("app") into tApp
   Say "powerpc moved", Changes(CommandsOf(tPowerPC, 0), CommandsOf(tApp, 0))
   Say "powerpc after it", byte 24577 to 24588 of tApp
   put "intel" into tParameters["engine_x86"]
   Say "both", Deployed("mac", tParameters)
   Say "the programs", ProgramsOf("app")
   put ReadFile("app") into tApp
   Say "the first has moved as before", Changes(CommandsOf(tPowerPC, 0), CommandsOf(tApp, 4096))
   put false into sBigEndian
   put Changes(CommandsOf(tIntel, 0), CommandsOf(tApp, item 2 of line 2 of ProgramsOf("app"))) into tChanges
   Say "the second", tChanges
   delete variable tParameters["engine_ppc"]
   Say "intel", Deployed("mac", tParameters)
   Say "intel moved", Changes(CommandsOf(tIntel, 0), CommandsOf(ReadFile("app"), 0)) is tChanges
end PowerPCAndIntel

private command SayError pName, pEngine, pParameters
   WriteFile "engine", pEngine
   Say pName, Deployed("mac", pParameters)
end SayError

command NoEngines
   local tParameters, tCommands, tMore
   WriteStack
   put "stack.livecodescript" into tParameters["stackfile"]
   put "engine" into tParameters["engine"]
   put "app" into tParameters["output"]
   SayError "nothing in it", empty, tParameters
   SayError "no program", Zeros(64), tParameters
   SayError "a library", Head(kIntel64, CocoaDylib(), 4096, 6), tParameters
   SayError "no commands", byte 1 to 40 of EngineFor(kIntel64, CocoaDylib(), empty), tParameters
   SayError "half a command", byte 1 to 60 of EngineFor(kIntel64, CocoaDylib(), empty), tParameters
   SayError "for a phone", EngineFor(kArm, CocoaDylib(), empty), tParameters
   SayError "with no window", EngineFor(kIntel64, Dylib("/usr/lib/libSystem.dylib"), empty), tParameters
   SayError "no place for a stack", Head(kIntel64, CocoaDylib() & SegmentOf(true, "__LINKEDIT", empty, 4096, 64), 8192), tParameters
   SayError "nothing after it", Head(kIntel64, CocoaDylib() & SegmentOf(true, "__PROJECT", "__project", 4096, 4096), 8192), tParameters
   SayError "more after it", EngineFor(kIntel64, CocoaDylib(), SegmentOf(true, "__MORE", empty, 12352, 64)), tParameters
   SayError "a command nobody knows", EngineFor(kIntel64, CocoaDylib(), LoadCommand(99, Numbers("1"))), tParameters
   put "payload.bin" into tParameters["payload"]
   WriteFile "engine", EngineFor(kIntel64, CocoaDylib(), empty)
   Say "no place for other data", Deployed("mac", tParameters) is not empty
   put "none.bin" into tParameters["payload"]
   SayError "no other data", EngineFor(kIntel64, CocoaDylib() & Payload(kIntel64), empty), tParameters
   delete variable tParameters["payload"]
   put "none.livecodescript" into tParameters["stackfile"]
   SayError "no stack", EngineFor(kIntel64, CocoaDylib(), empty), tParameters
   put "stack.livecodescript" into tParameters["stackfile"]
   put "none" into tParameters["engine_x86"]
   SayError "no such engine", EngineFor(kIntel64, CocoaDylib(), empty), tParameters
   delete variable tParameters["engine_x86"]
   put "none/app" into tParameters["output"]
   SayError "nowhere to write", EngineFor(kIntel64, CocoaDylib(), empty), tParameters
end NoEngines

command OtherSystems
   local tParameters, tError, tSystem
   WriteStack
   put "stack.livecodescript" into tParameters["stackfile"]
   put "engine" into tParameters["engine"]
   put "app" into tParameters["output"]
   WriteFile "engine", EngineFor(kIntel64, CocoaDylib(), empty)
   repeat for each item tSystem in "ios,ios in an app,web"
      Say tSystem, Deployed(tSystem, tParameters)
   end repeat
   -- an app for the web is its stack, and how long that is
   Say "its size", NumberAt(ReadFile("app"), 0) is the number of bytes of ReadFile("app")
   put "none/app" into tParameters["output"]
   Say "nowhere to write for the web", Deployed("web", tParameters)
end OtherSystems

command Parts
   local tParameters, tEngine
   put FatHead(kIntel32 & ",3,4096,12352" & return & kIntel64 & ",3,20480,12352") into tEngine
   put Padded(EngineFor(kIntel32, CocoaDylib(), empty), 16384) after tEngine
   put EngineFor(kIntel64, CocoaDylib(), empty) after tEngine
   WriteFile "engine", tEngine
   Say "of the first of two", byte 1 to 11 of ProjectOf("engine")
   WriteFile "engine", EngineFor(kIntel32, CocoaDylib(), empty)
   Say "of one of 32 bits", byte 1 to 11 of ProjectOf("engine")
   WriteFile "engine", Head(kIntel64, CocoaDylib(), 4096)
   Say "of one that has none", ProjectOf("engine")
   Say "of no file", ProjectOf("none")
end Parts
