script "WhatBuildingAStandaloneReads"
/*
Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond, a fork of LiveCode Community.

LiveCode is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

LiveCode is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with LiveCode.  If not see <http://www.gnu.org/licenses/>.  */

-- OXT-Beyond: "_internal deploy" attaches a stack to an engine that was made
-- for it, "_internal extract" reads a part of a Mac app, and "_internal diet"
-- takes out of one what it can do without. The engines here
-- are the least of one that these take: the headers, and some bytes for what
-- the engine would do.

local sFolder

on TestSetup
   put the tempname into sFolder
   create folder sFolder
end TestSetup

on TestTeardown
   local tFile
   repeat for each line tFile in files(sFolder)
      delete file sFolder & "/" & tFile
   end repeat
   delete folder sFolder
end TestTeardown

private command _Write pFile, pBytes
   put pBytes into url ("binfile:" & sFolder & "/" & pFile)
end _Write

private function _Read pFile
   return url ("binfile:" & sFolder & "/" & pFile)
end _Read

private function _Bytes pByte, pHowMany
   local tBytes
   repeat pHowMany times
      put numToByte(pByte) after tBytes
   end repeat
   return tBytes
end _Bytes

-- A number in so many bytes, the least of them first
private function _Number pNumber, pInBytes
   local tBytes
   repeat pInBytes times
      put numToByte(pNumber mod 256) after tBytes
      put pNumber div 256 into pNumber
   end repeat
   return tBytes
end _Number

private function _NumberAt pBytes, pAt, pInBytes
   local tNumber, i
   put 0 into tNumber
   repeat with i = pInBytes down to 1
      put tNumber * 256 + byteToNum(byte pAt + i of pBytes) into tNumber
   end repeat
   return tNumber
end _NumberAt

private function _Padded pBytes, pHowMany
   return pBytes & _Bytes(0, pHowMany - the number of bytes of pBytes)
end _Padded

-- How often this engine has a file open. Only Linux tells; that the file can
-- be deleted is asked everywhere, and Windows says no while it is open
private function _TimesOpen pFile
   if the platform is not "Linux" then
      return 0
   end if
   get shell("ls -l /proc/" & the processID & "/fd")
   filter lines of it with "*" & sFolder & "/" & pFile
   return the number of lines of it
end _TimesOpen

private command _TestIsClosed pFile
   TestAssertIs pFile && "is closed", _TimesOpen(pFile), 0
   delete file sFolder & "/" & pFile
   TestAssertIs "   and can be deleted", the result, empty
end _TestIsClosed

private function _Deploy pPlatform, pParameters
   local tKey
   repeat for each item tKey in "engine,stackfile,appicon,docicon,manifest,output"
      if pParameters[tKey] is not empty then
         put sFolder & "/" before pParameters[tKey]
      end if
   end repeat
   if pPlatform is "windows" then
      _internal deploy windows pParameters
   else if pPlatform is "macosx" then
      _internal deploy macosx pParameters
   else
      _internal deploy linux pParameters
   end if
   return the result
end _Deploy

----------------------------------------------------------------
-- An app for Windows

private function _Section pName, pAddress, pSize, pAt
   return _Padded(pName, 8) & _Number(pSize, 4) & _Number(pAddress, 4) & _Number(pSize, 4) & _Number(pAt, 4) \
         & _Bytes(0, 12) & _Number(64, 4)
end _Section

-- A folder of resources with one thing in it: where it is, or where the
-- folder is that is meant
private function _ResourceFolder pID, pAt, pIsFolder
   if pIsFolder then
      add 2 ^ 31 to pAt
   end if
   return _Bytes(0, 14) & _Number(1, 2) & _Number(pID, 4) & _Number(pAt, 4)
end _ResourceFolder

-- One resource, "what was there": of kind 10, number 1, in English
private function _Resources pAddress
   return _ResourceFolder(10, 24, true) & _ResourceFolder(1, 48, true) & _ResourceFolder(1033, 72, false) \
         & _Number(pAddress + 88, 4) & _Number(14, 4) & _Bytes(0, 8) & "what was there"
end _Resources

private function _WindowsEngine
   return _WindowsEngineOf(_Resources(12288))
end _WindowsEngine

private function _WindowsEngineOf pResources
   local tEngine
   put "MZ" & _Bytes(0, 58) & _Number(64, 4) into tEngine
   put "PE" & _Bytes(0, 2) & _Number(34404, 2) & _Number(3, 2) & _Bytes(0, 12) & _Number(240, 2) & _Bytes(0, 2) after tEngine
   put _Padded(_Padded(_Number(523, 2), 128) & _Number(12288, 4) & _Number(4096, 4), 240) after tEngine
   put _Section(".text", 4096, 512, 512) & _Section(".project", 8192, 4096, 1024) & _Section(".rsrc", 12288, 4096, 5120) after tEngine
   put _Padded(tEngine, 512) & _Bytes(84, 512) & _Bytes(80, 4096) & _Padded(pResources, 4096) into tEngine
   return tEngine
end _WindowsEngineOf

-- An icon in sizes that have as many bytes as said: 1, 2, 3 ... of them
private function _Icon pSizes
   local tIcon, tImages, tSize, tByte
   put _Number(0, 2) & _Number(1, 2) & _Number(the number of items of pSizes, 2) into tIcon
   repeat for each item tSize in pSizes
      add 1 to tByte
      put _Number(tByte, 1) & _Number(tByte, 1) & _Bytes(0, 2) & _Number(1, 2) & _Number(32, 2) & _Number(tSize, 4) \
            & _Number(6 + 16 * (the number of items of pSizes) + the number of bytes of tImages, 4) after tIcon
      put _Bytes(tByte, tSize) after tImages
   end repeat
   return tIcon & tImages
end _Icon

-- The resources of an app, each by kind/number/language
private function _ResourcesOf pApp
   local tAddress, tAt, tResources
   put _NumberAt(pApp, 64 + 24 + 128, 4) into tAddress
   put _NumberAt(pApp, 64 + 24 + 240 + 80 + 20, 4) into tAt
   _AddResources byte tAt + 1 to -1 of pApp, tAddress, 0, empty, tResources
   return tResources
end _ResourcesOf

private command _AddResources pBytes, pAddress, pFolder, pPath, @xResources
   local tCount, i, tID, tAt, tFrom
   put _NumberAt(pBytes, pFolder + 12, 2) + _NumberAt(pBytes, pFolder + 14, 2) into tCount
   repeat with i = 0 to tCount - 1
      put _NumberAt(pBytes, pFolder + 16 + 8 * i, 4) into tID
      put _NumberAt(pBytes, pFolder + 20 + 8 * i, 3) into tAt
      if _NumberAt(pBytes, pFolder + 23 + 8 * i, 1) is 128 then
         _AddResources pBytes, pAddress, tAt, pPath & tID & "/", xResources
      else
         put _NumberAt(pBytes, tAt, 4) - pAddress into tFrom
         put byte tFrom + 1 to tFrom + _NumberAt(pBytes, tAt + 4, 4) of pBytes into xResources[pPath & tID]
      end if
   end repeat
end _AddResources

on TestAnAppForWindowsGetsItsResources
   local tParameters, tApp, tResources
   _Write "engine.exe", _WindowsEngine()
   _Write "app.ico", _Icon("40,1000")
   _Write "document.ico", _Icon("77")
   _Write "app.manifest", "<assembly/>"
   put "engine.exe" into tParameters["engine"]
   put "app.exe" into tParameters["output"]
   put "app.ico" into tParameters["appicon"]
   put "document.ico" into tParameters["docicon"]
   put "app.manifest" into tParameters["manifest"]
   put "2.3.4.5" into tParameters["version"]["FileVersion"]
   put "What the app is" into tParameters["version"]["FileDescription"]
   TestAssertIs "the app is made", _Deploy("windows", tParameters), empty

   put _Read("app.exe") into tApp
   TestAssert "with the engine's code", byte 513 to 5120 of tApp is byte 513 to 5120 of _WindowsEngine()
   put _ResourcesOf(tApp) into tResources
   TestAssertIs "what the engine had", tResources["10/1/1033"], "what was there"
   TestAssert "the app's icon", tResources["3/1/1033"] is _Bytes(1, 40) and tResources["3/2/1033"] is _Bytes(2, 1000)
   TestAssert "the documents'", tResources["3/3/1033"] is _Bytes(1, 77)
   TestAssert "   which sizes each has", _NumberAt(tResources["14/111/1033"], 4, 2) is 2 and _NumberAt(tResources["14/112/1033"], 4, 2) is 1
   TestAssertIs "the manifest", tResources["24/1/1033"], "<assembly/>"
   TestAssertIs "the version", _NumberAt(tResources["16/1/1033"], 48, 4) && _NumberAt(tResources["16/1/1033"], 52, 4), 131075 && 262149
   TestAssert "   and what is said about the app", tResources["16/1/1033"] contains textEncode("What the app is", "UTF-16LE")
end TestAnAppForWindowsGetsItsResources

on TestAnIconForAnEngineThatHasNone
   local tParameters, tResources
   _Write "engine.exe", _WindowsEngine()
   _Write "app.ico", _Icon("40,1000")
   put "engine.exe" into tParameters["engine"]
   put "app.exe" into tParameters["output"]
   put "app.ico" into tParameters["appicon"]
   TestAssertIs "the app is made", _Deploy("windows", tParameters), empty
   put _ResourcesOf(_Read("app.exe")) into tResources
   TestAssertIs "what the engine had", tResources["10/1/1033"], "what was there"
   TestAssert "the icon", tResources["3/1/1033"] is _Bytes(1, 40) and tResources["3/2/1033"] is _Bytes(2, 1000)
   TestAssert "   which sizes it has", _NumberAt(tResources["14/111/1033"], 4, 2) is 2
end TestAnIconForAnEngineThatHasNone

on TestAnIconThatIsCutShortIsAnError
   local tParameters, tIcon
   put _Icon("40,1000") into tIcon
   _Write "engine.exe", _WindowsEngine()
   _Write "short.ico", byte 1 to 500 of tIcon
   _Write "huge.ico", byte 1 to 30 of tIcon & _Number(4294967280, 4) & byte 35 to -1 of tIcon
   put "engine.exe" into tParameters["engine"]
   put "app.exe" into tParameters["output"]
   put "short.ico" into tParameters["appicon"]
   TestAssertIs "one that ends early", _Deploy("windows", tParameters), "could not load app icon"
   put "huge.ico" into tParameters["appicon"]
   TestAssertIs "one that says it is of 4 GB", _Deploy("windows", tParameters), "could not load app icon"
end TestAnIconThatIsCutShortIsAnError

-- What is not there is named: an app that was half made is not taken for one
on TestWhatIsNotThereIsAnError
   local tParameters, tPart, tLess
   _Write "engine.exe", _WindowsEngine()
   _Write "app.ico", _Icon("40")
   _Write "app.manifest", "<assembly/>"
   _Write "stack.livecodescript", "script `TheStackOfTheApp`"
   put "engine.exe" into tParameters["engine"]
   put "stack.livecodescript" into tParameters["stackfile"]
   put "app.ico" into tParameters["appicon"]
   put "app.manifest" into tParameters["manifest"]
   put "app.exe" into tParameters["output"]
   TestAssertIs "the app is made", _Deploy("windows", tParameters), empty
   repeat for each line tPart in "engine,could not open standalone engine file" & return & "stackfile,could not open stackfile" \
         & return & "appicon,could not load app icon" & return & "manifest,could not load manifest"
      put tParameters into tLess
      put "none" into tLess[item 1 of tPart]
      TestAssertIs "no" && item 1 of tPart, _Deploy("windows", tLess), item 2 of tPart
   end repeat
end TestWhatIsNotThereIsAnError

-- A version is four numbers, and what is said about the app is a text: what is
-- neither is left out
on TestAVersionThatIsNone
   local tParameters, tVersion
   _Write "engine.exe", _WindowsEngine()
   put "engine.exe" into tParameters["engine"]
   put "app.exe" into tParameters["output"]
   -- (an icon alone: the stack stays the engine's)
   _Write "app.ico", _Icon("40")
   put "app.ico" into tParameters["appicon"]
   put "one" into tParameters["version"]["FileVersion"]
   put "x" into tParameters["version"]["ProductVersion"]["y"]
   put "x" into tParameters["version"]["CompanyName"]["y"]
   put "The app" into tParameters["version"]["ProductName"]
   TestAssertIs "the app is made", _Deploy("windows", tParameters), empty
   put _ResourcesOf(_Read("app.exe")) into tVersion
   put tVersion["16/1/1033"] into tVersion
   TestAssertIs "the version", _NumberAt(tVersion, 48, 8) && _NumberAt(tVersion, 56, 8), "0 0"
   TestAssert "what is said about the app", tVersion contains textEncode("The app", "UTF-16LE")
end TestAVersionThatIsNone

-- A folder of resources that is in itself has no end
on TestAnEngineForWindowsThatIsDamaged
   local tParameters, i, tDeep
   _Write "stack.livecodescript", "script `TheStackOfTheApp`"
   put "engine.exe" into tParameters["engine"]
   put "stack.livecodescript" into tParameters["stackfile"]
   put "app.exe" into tParameters["output"]
   _Write "engine.exe", _WindowsEngineOf(_ResourceFolder(10, 0, true))
   TestAssertIs "a folder that is in itself", _Deploy("windows", tParameters), "invalid windows standalone engine file"
   _Write "engine.exe", _WindowsEngineOf(_ResourceFolder(10, 24, true) & _ResourceFolder(1, 0, true))
   TestAssertIs "two that are each in the other", _Deploy("windows", tParameters), "invalid windows standalone engine file"
   _Write "engine.exe", _WindowsEngineOf(byte 1 to 14 of _ResourceFolder(10, 24, false) & _Number(65535, 2))
   TestAssertIs "one that has more in it than the file", _Deploy("windows", tParameters), "invalid windows standalone engine file"
   -- (not that there are any)
   repeat with i = 1 to 10
      put _ResourceFolder(i, 24 * i, true) after tDeep
   end repeat
   _Write "engine.exe", _WindowsEngineOf(tDeep & _ResourceFolder(1033, 264, false) & _Number(12288 + 280, 4) & _Number(14, 4) & _Bytes(0, 8) & "what was there")
   TestAssertIs "eleven, one in the other", _Deploy("windows", tParameters), empty
   get _ResourcesOf(_Read("app.exe"))
   TestAssertIs "   are as they were", it["1/2/3/4/5/6/7/8/9/10/1033"], "what was there"
end TestAnEngineForWindowsThatIsDamaged

----------------------------------------------------------------
-- An app for the Mac

private function _Segment pName, pSectionName, pAt, pSize
   local tSection, tHasSection
   put 0 into tHasSection
   if pSectionName is not empty then
      put _Padded(pSectionName, 16) & _Padded(pName, 16) & _Number(pAt, 8) & _Number(pSize, 8) & _Number(pAt, 4) & _Bytes(0, 28) into tSection
      put 1 into tHasSection
   end if
   return _Command(25, _Padded(pName, 16) & _Number(pAt, 8) & _Number(pSize, 8) & _Number(pAt, 8) & _Number(pSize, 8) \
         & _Bytes(0, 8) & _Number(tHasSection, 4) & _Bytes(0, 4) & tSection)
end _Segment

private function _Command pKind, pBytes
   return _Number(pKind, 4) & _Number(the number of bytes of pBytes + 8, 4) & pBytes
end _Command

-- For a 64-bit Intel Mac: that it uses Cocoa, where the stack goes, what
-- follows it, and a number for the app
private function _MacEngine
   return _MacEngineOf(_Cocoa(24), _Segment("__PROJECT", "__project", 4096, 4096))
end _MacEngine

private function _Cocoa pWhereTheNameIs
   return _Command(12, _Number(pWhereTheNameIs, 4) & _Bytes(0, 12) & _Padded("/System/Library/Frameworks/Cocoa.framework/Versions/A/Cocoa", 64))
end _Cocoa

private function _MacEngineOf pCocoa, pProject
   local tCommands
   put pCocoa & pProject & _Segment("__LINKEDIT", empty, 8192, 16) & _Command(27, _Bytes(7, 16)) into tCommands
   return _Padded(_Number(4277009103, 4) & _Number(16777223, 4) & _Number(3, 4) & _Number(2, 4) & _Number(4, 4) \
         & _Number(the number of bytes of tCommands, 4) & _Bytes(0, 8) & tCommands, 4096) \
         & _Padded("the project" & numToByte(255), 4096) & "what follows it."
end _MacEngineOf

private function _Project pFile
   _internal extract "__PROJECT" "__project" from (sFolder & "/" & pFile)
   return it
end _Project

on TestAnAppForTheMacGetsAStack
   local tParameters, tApp, tProject
   _Write "engine", _MacEngine()
   _Write "stack.livecodescript", "script `TheStackOfTheApp`"
   put "engine" into tParameters["engine"]
   put "stack.livecodescript" into tParameters["stackfile"]
   put "app" into tParameters["output"]
   put "61626364-6566-6768-696a-6b6c6d6e6f70" into tParameters["uuid"]
   TestAssertIs "the app is made", _Deploy("macosx", tParameters), empty

   put _Read("app") into tApp
   put _Project("app") into tProject
   TestAssert "with a stack", the number of bytes of tProject > 0 and tProject is not _Project("engine")
   TestAssert "   where the engine's was", byte 4097 to 4096 + the number of bytes of tProject of tApp is tProject
   TestAssertIs "what follows it", byte 4097 + the number of bytes of tProject to -1 of tApp, "what follows it."
   TestAssert "a number of its own", byte 1 to 4096 of tApp contains "abcdefghijklmnop"
end TestAnAppForTheMacGetsAStack

-- What an engine says of itself is true of its file, or it is none
on TestAnEngineForTheMacThatIsDamaged
   local tParameters, tProject, tSections, tApp, tPart
   _Write "stack.livecodescript", "script `TheStackOfTheApp`"
   put "engine" into tParameters["engine"]
   put "stack.livecodescript" into tParameters["stackfile"]
   put "app" into tParameters["output"]
   put _Segment("__PROJECT", "__project", 4096, 4096) into tProject
   repeat for each item tSections in "0,2,1000,4294967295"
      _Write "engine", _MacEngineOf(_Cocoa(24), byte 1 to 64 of tProject & _Number(tSections, 4) & byte 69 to -1 of tProject)
      TestAssertIs "the stack's part has one section, and says it has" && tSections, _Deploy("macosx", tParameters), "invalid mac/ios standalone engine file"
   end repeat
   TestAssertIs "   and nothing is read from it", _Project("engine"), empty
   _Write "engine", _MacEngineOf(_Cocoa(24), _Command(25, _Padded("__PROJECT", 16)))
   TestAssertIs "a part that ends after its name", _Deploy("macosx", tParameters), "invalid mac/ios standalone engine file"
   _Write "engine", _MacEngineOf(_Cocoa(24), _Number(25, 4) & _Number(0, 4))
   TestAssertIs "a part of no length", _Deploy("macosx", tParameters), "invalid mac/ios standalone engine file"
   _Write "engine", _MacEngineOf(_Cocoa(4000000), tProject)
   TestAssertIs "a library whose name is somewhere else", _Deploy("macosx", tParameters), "invalid mac/ios standalone engine file"
   put _MacEngine() into tApp
   put _Number(4294967295, 4) into byte 17 to 20 of tApp
   _Write "engine", tApp
   TestAssertIs "more parts than the file has room for", _Deploy("macosx", tParameters), "invalid mac/ios standalone engine file"

   -- a file that can be for more than one system says first what is where (here a number's largest byte comes first)
   put _Number(3199925962, 4) & _Bytes(0, 3) & numToByte(1) & numToByte(1) & _Bytes(0, 2) & numToByte(7) & _Bytes(0, 3) & numToByte(3) \
         & _Bytes(0, 2) & numToByte(16) & numToByte(0) & _Bytes(0, 2) & numToByte(32) & numToByte(16) & _Bytes(0, 3) into tPart
   _Write "engine", _Padded(tPart & numToByte(12), 4096) & _MacEngine()
   TestAssertIs "one that starts at a multiple of 4096", _Deploy("macosx", tParameters), empty
   _Write "engine", _Padded(tPart & numToByte(200), 4096) & _MacEngine()
   TestAssertIs "   and of 2 to the 200th", _Deploy("macosx", tParameters), "invalid mac/ios standalone engine file"
end TestAnEngineForTheMacThatIsDamaged

-- 20480 bytes that nothing makes shorter
private function _NoisyBytes pWhich
   local tBytes, i
   repeat with i = 1 to 1280
      put md5Digest(pWhich & comma & i) after tBytes
   end repeat
   return tBytes
end _NoisyBytes

-- The other stacks of an app and its modules are lists, one in each line
on TestTheOtherPartsOfAnAppAreLists
   local tParameters, tPart, tSize, tMore
   _Write "engine", _MacEngine()
   _Write "stack.livecodescript", "script `TheStackOfTheApp`"
   _Write "one", _NoisyBytes(1)
   _Write "two", _NoisyBytes(2)
   put "engine" into tParameters["engine"]
   put "stack.livecodescript" into tParameters["stackfile"]
   put "app" into tParameters["output"]
   TestAssertIs "the app is made", _Deploy("macosx", tParameters), empty
   put the number of bytes of _Project("app") into tSize
   repeat for each line tPart in "modules,could not open module file" & return & "auxiliary_stackfiles,could not open auxiliary stackfile"
      put tParameters into tMore
      put sFolder & "/one" & return & sFolder & "/two" into tMore[item 1 of tPart]
      TestAssertIs "two of the" && item 1 of tPart, _Deploy("macosx", tMore), empty
      TestAssert "   are both in the app", the number of bytes of _Project("app") - tSize > 20480
      put sFolder & "/none" into line 2 of tMore[item 1 of tPart]
      TestAssertIs "   of which the second is not there", _Deploy("macosx", tMore), item 2 of tPart
   end repeat
end TestTheOtherPartsOfAnAppAreLists

----------------------------------------------------------------
-- What an app for the Mac can do without

private function _Numbers pNumbers
   local tNumber, tBytes
   repeat for each item tNumber in pNumbers
      put _Number(tNumber, 4) after tBytes
   end repeat
   return tBytes
end _Numbers

private function _Segment32 pName, pAt, pSize
   return _Command(1, _Padded(pName, 16) & _Numbers(pAt & comma & pSize & comma & pAt & comma & pSize & ",0,0,0,0"))
end _Segment32

-- A program for a 32-bit Intel Mac, with a table of symbols: one for a
-- debugger, one of its own, one that is the system's. They start at byte 4096,
-- what each is called at 4140. In the last two commands: where the three kinds
-- start, and which symbols the two places mean that are looked up
private function _ProgramWithSymbols pKind, pNumbers, pSymbols, pMeant, pNames
   local tCommands
   put _Segment32("__TEXT", 0, 4096) & _Segment32("__LINKEDIT", 4096, 60) & _Command(2, _Numbers(pSymbols)) \
         & _Command(11, _Numbers(pNumbers)) into tCommands
   return _Padded(_Numbers("4277009102," & pKind & ",3,2,4," & the number of bytes of tCommands & ",0") & tCommands, 4096) \
         & _Number(1, 4) & numToByte(36) & numToByte(1) & _Bytes(0, 2) & _Number(4096, 4) \
         & _Number(item 1 of pNames, 4) & numToByte(14) & numToByte(1) & _Bytes(0, 2) & _Number(4096, 4) \
         & _Number(item 2 of pNames, 4) & numToByte(1) & _Bytes(0, 7) \
         & _Numbers(pMeant) & numToByte(0) & "dbg" & numToByte(0) & "_own" & numToByte(0) & "_puts" & numToByte(0)
end _ProgramWithSymbols

private function _GoodProgram pKind
   return _ProgramWithSymbols(pKind, "0,2,2,0,2,1,0,0,0,0,0,0,4132,2,0,0,0,0", "4096,3,4140,16", "1,2", "5,10")
end _GoodProgram

-- What of both is left, or what the matter is
private function _WithoutSymbols pProgram
   local tParameters
   _Write "program", pProgram
   put sFolder & "/program" into tParameters["input"]
   put sFolder & "/thin" into tParameters["output"]
   put true into tParameters["keep_x86"]
   _Write "thin", empty
   _internal diet macosx tParameters
   if the result is not empty then
      return the result
   end if
   return _Read("thin")
end _WithoutSymbols

on TestWhatAMacAppCanDoWithout
   local tThin, tBoth, tProgram
   put _GoodProgram(7) into tProgram
   put _WithoutSymbols(tProgram) into tThin
   TestAssertIs "the program is there", byte 1 to 28 of tThin, byte 1 to 28 of tProgram
   TestAssert "what is looked up by its name too", tThin contains numToByte(0) & "_puts" & numToByte(0)

   -- two in one file: a page for what is where, and a page or more for each
   put _Number(3199925962, 4) & _Bytes(0, 3) & numToByte(2) into tBoth
   put _Bytes(0, 3) & numToByte(7) & _Bytes(0, 3) & numToByte(3) & numToByte(0) & numToByte(0) & numToByte(16) & numToByte(0) \
         & _Bytes(0, 2) & numToByte(16) & numToByte(60) & _Bytes(0, 3) & numToByte(12) after tBoth
   put _Bytes(0, 3) & numToByte(12) & _Bytes(0, 3) & numToByte(3) & numToByte(0) & numToByte(0) & numToByte(48) & numToByte(0) \
         & _Bytes(0, 2) & numToByte(16) & numToByte(60) & _Bytes(0, 3) & numToByte(12) after tBoth
   put _Padded(tBoth, 4096) & _Padded(tProgram, 8192) & _GoodProgram(12) into tBoth
   put _WithoutSymbols(tBoth) into tBoth
   TestAssertIs "one of two", byte 4097 to 4124 of tBoth, byte 1 to 28 of tProgram
   TestAssert "the other", tBoth contains byte 1 to 28 of _GoodProgram(12)
end TestWhatAMacAppCanDoWithout

-- A program whose table of symbols is not there, or is not what it says, stays as it is
on TestAMacAppWhoseSymbolsAreNotWhatTheySay
   local tProgram
   put "0,2,2,0,2,1,0,0,0,0,0,0,4132,2,0,0,0,0" into tProgram
   TestAssertIs "none at all", _WithoutSymbols(_MacEngineOf32Bits()), "could not remove architectures"
   TestAssertIs "a place that means one that is not there", \
         _WithoutSymbols(_ProgramWithSymbols(7, tProgram, "4096,3,4140,16", "1,4000000", "5,10")), "could not remove architectures"
   TestAssertIs "a name outside what they are called", \
         _WithoutSymbols(_ProgramWithSymbols(7, tProgram, "4096,3,4140,16", "1,2", "5,4000000")), "could not remove architectures"
   put 4000000 into item 3 of tProgram
   TestAssertIs "a kind that starts after the last", \
         _WithoutSymbols(_ProgramWithSymbols(7, tProgram, "4096,3,4140,16", "1,2", "5,10")), "could not remove architectures"
end TestAMacAppWhoseSymbolsAreNotWhatTheySay

private function _MacEngineOf32Bits
   local tCommands
   put _Segment32("__TEXT", 0, 4096) & _Segment32("__LINKEDIT", 4096, 16) into tCommands
   return _Padded(_Numbers("4277009102,7,3,2,2," & the number of bytes of tCommands & ",0") & tCommands, 4112)
end _MacEngineOf32Bits

-- What has no parts is no error, and the next thing that is built has none
on TestWhatHasNoPartsIsNoErrorOfTheNextApp
   local tParameters
   _Write "none", "this is no app, and has no parts"
   TestAssertIs "no part of it", _Project("none"), empty
   _Write "engine.exe", _WindowsEngine()
   _Write "app.ico", _Icon("40")
   put "engine.exe" into tParameters["engine"]
   put "app.exe" into tParameters["output"]
   put "app.ico" into tParameters["appicon"]
   TestAssertIs "the next app is made", _Deploy("windows", tParameters), empty
end TestWhatHasNoPartsIsNoErrorOfTheNextApp

----------------------------------------------------------------
-- An app for Linux

-- The head, one segment of 4096 bytes for the stack at byte 4096, and then
-- what the sections are called and where each is
private function _LinuxEngine pWhereTheNamesAre
   local tEngine, tNames
   put numToByte(0) & ".project" & numToByte(0) & ".shstrtab" & numToByte(0) into tNames
   put numToByte(127) & "ELF" & numToByte(2) & numToByte(1) & numToByte(1) & _Bytes(0, 9) & _Number(2, 2) & _Number(62, 2) \
         & _Number(1, 4) & _Number(0, 8) & _Number(64, 8) & _Number(8224, 8) & _Number(0, 4) & _Number(64, 2) & _Number(56, 2) \
         & _Number(1, 2) & _Number(64, 2) & _Number(3, 2) & _Number(pWhereTheNamesAre, 2) into tEngine
   put _Number(1, 4) & _Number(6, 4) & _Number(4096, 8) & _Number(4096, 8) & _Number(4096, 8) & _Number(4096, 8) \
         & _Number(4096, 8) & _Number(4096, 8) after tEngine
   put _Padded(tEngine, 4096) & _Padded("the project", 4096) & _Padded(tNames, 32) into tEngine
   return tEngine & _Bytes(0, 64) & _LinuxSection(1, 1, 4096, 4096, 4096) & _LinuxSection(10, 3, 0, 8192, 20)
end _LinuxEngine

private function _LinuxSection pName, pKind, pAddress, pAt, pSize
   return _Number(pName, 4) & _Number(pKind, 4) & _Number(0, 8) & _Number(pAddress, 8) & _Number(pAt, 8) & _Number(pSize, 8) \
         & _Number(0, 8) & _Number(1, 8) & _Number(0, 8)
end _LinuxSection

on TestAnAppForLinuxGetsAStack
   local tParameters, tApp, tSections, tAt, tSize
   _Write "engine", _LinuxEngine(2)
   _Write "stack.livecodescript", "script `TheStackOfTheApp`"
   put "engine" into tParameters["engine"]
   put "stack.livecodescript" into tParameters["stackfile"]
   put "app" into tParameters["output"]
   TestAssertIs "the app is made", _Deploy("linux", tParameters), empty

   put _Read("app") into tApp
   put _NumberAt(tApp, 40, 8) into tSections
   put _NumberAt(tApp, tSections + 64 + 24, 8) into tAt
   put _NumberAt(tApp, tSections + 64 + 32, 8) into tSize
   TestAssertIs "the stack is where the engine's was", tAt, 4096
   TestAssert "   and is another", tSize > 0 and byte tAt + 1 to tAt + 11 of tApp is not "the project"
   TestAssertIs "the segment is as long", _NumberAt(tApp, 64 + 32, 8), tSize
   put _NumberAt(tApp, tSections + 128 + 24, 8) into tAt
   TestAssertIs "what follows it", byte tAt + 2 to tAt + 9 of tApp, ".project"
end TestAnAppForLinuxGetsAStack

on TestALinuxEngineWhoseNamesAreInNoSection
   local tParameters
   _Write "engine", _LinuxEngine(3)
   put "engine" into tParameters["engine"]
   put "app" into tParameters["output"]
   TestAssertIs "the names are in a section after the last", _Deploy("linux", tParameters), "invalid linux standalone engine file"
   _TestIsClosed "engine"
end TestALinuxEngineWhoseNamesAreInNoSection

----------------------------------------------------------------
-- When there is no memory for it

-- There is memory for small things only, and of most apps here one part is
-- large: a stack that is a text, a picture of an icon, the list of an icon's
-- pictures or that of an engine's sections
on TestABuildWithoutMemoryHasThatReason
   TestSkipIfNot "platform", "Linux"
   local tLarge, tEngine, tSizes, tTool, tHelper, tLog
   put format("%2097152s", empty) into tLarge
   _Write "small", "script `TheStackOfTheApp`"
   _Write "large", "script `TheStackOfTheApp`" & return & "--" & tLarge
   _Write "engine.exe", _WindowsEngine()
   _Write "small.ico", _Icon("40,1000")
   _Write "large.ico", _Number(0, 2) & _Number(1, 2) & _Number(1, 2) & _Bytes(0, 4) & _Number(1, 2) & _Number(32, 2) \
         & _Number(2097152, 4) & _Number(22, 4) & tLarge
   put _Bytes(0, 4) & _Number(1, 2) & _Number(32, 2) & _Number(4, 4) & _Number(6, 4) into tSizes
   repeat 16 times
      put tSizes after tSizes
   end repeat
   _Write "sizes.ico", _Number(0, 2) & _Number(1, 2) & _Number(65535, 2) & tSizes
   put _LinuxEngine(2) into tEngine
   _Write "engine", tEngine
   replace space with numToByte(0) in tLarge
   put _Number(3 + 32768, 2) into byte 61 to 62 of tEngine
   _Write "sections", tEngine & tLarge

   set the itemDelimiter to ":"
   put item 2 to -1 of the address into tTool
   set the itemDelimiter to slash
   put the effective filename of me into tHelper
   put "_building-without-memory.livecodescript" into item -1 of tHelper
   get shell(format("ulimit -v 900000; OXT_NO_MEMORY_FOLDER=\"%s\" \"%s\" -ui \"%s\" 2>&1", sFolder, tTool, tHelper))
   if there is not a file (sFolder & "/log") then
      TestSkip "building without memory", "the engine does not start with 900 MB of address space"
      exit TestABuildWithoutMemoryHasThatReason
   end if
   put _Read("log") into tLog
   TestAssertIs "a small app for Windows", line 1 of tLog, "without: , with: "
   TestAssertIs "   a large stack", line 2 of tLog, "without: out of memory, with: "
   TestAssertIs "   a large icon", line 3 of tLog, "without: out of memory, with: "
   TestAssertIs "   an icon of many pictures", line 4 of tLog, "without: out of memory, with: "
   TestAssertIs "a small app for Linux", line 5 of tLog, "without: , with: "
   TestAssertIs "   a large stack", line 6 of tLog, "without: out of memory, with: "
   TestAssertIs "   an engine of many sections", line 7 of tLog, "without: out of memory, with: "
   TestAssertIs "the end", line 8 of tLog, "done"
end TestABuildWithoutMemoryHasThatReason

----------------------------------------------------------------
-- What is open when all is done

on TestTheFilesOfAnAppForWindowsAreClosed
   local tParameters
   _Write "engine.exe", _WindowsEngine()
   _Write "app.ico", _Icon("40")
   _Write "document.ico", _Icon("77")
   _Write "app.manifest", "<assembly/>"
   put "engine.exe" into tParameters["engine"]
   put "app.exe" into tParameters["output"]
   put "app.ico" into tParameters["appicon"]
   put "document.ico" into tParameters["docicon"]
   put "app.manifest" into tParameters["manifest"]
   TestAssertIs "the app is made", _Deploy("windows", tParameters), empty
   _TestIsClosed "engine.exe"
   _TestIsClosed "app.ico"
   _TestIsClosed "document.ico"
   _TestIsClosed "app.manifest"
   _TestIsClosed "app.exe"
end TestTheFilesOfAnAppForWindowsAreClosed

-- What is looked at first is whether the engine is one of 32 bits or of 64
on TestTheEngineOfAnAppForLinuxIsClosed
   local tParameters, tClass
   repeat with tClass = 1 to 2
      put "engine" & tClass into tParameters["engine"]
      put "app" into tParameters["output"]
      _Write tParameters["engine"], numToByte(127) & "ELF" & numToByte(tClass) & _Bytes(0, 11)
      TestAssertIs "an engine that is a header and no more, of class" && tClass, _Deploy("linux", tParameters), "invalid linux standalone engine file"
      _TestIsClosed tParameters["engine"]
   end repeat
end TestTheEngineOfAnAppForLinuxIsClosed

on TestWhatAPartIsReadFromIsClosed
   _Write "app", _MacEngine()
   TestAssertIs "a part of an app", byte 1 to 13 of _Project("app"), "the project" & numToByte(255) & numToByte(0)
   _TestIsClosed "app"

   _Write "app", "this is no app, and has no parts"
   TestAssertIs "what is no app has none", _Project("app"), empty
   _TestIsClosed "app"
end TestWhatAPartIsReadFromIsClosed
