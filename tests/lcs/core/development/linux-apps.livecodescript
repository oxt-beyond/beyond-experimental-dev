script "CoreDevelopmentLinuxApps"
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

/*
Apps and installers for Linux, which the engine of the IDE makes of an engine and a stack
(_make-apps.livecodescript), and what they do when they are started: an app has its stacks,
externals and settings in itself, and an installer has a file with what it installs.
*/

local sFolder, sEngines, sToDo

on TestSetup
   local tEngine
   TestSkipIfNot "platform", "Linux"
   TestSkipIfNot "environment", "command line"
   TestSkipIfNot "shell"
   put the address into tEngine
   set the itemDelimiter to ":"
   delete item 1 of tEngine
   set the itemDelimiter to slash
   put item 1 to -2 of tEngine into sEngines["folder"]
   put tEngine into sEngines["app"]
   put sEngines["folder"] & "/installer" into sEngines["installer"]
   put sEngines["folder"] & "/LiveCode-Community" into sEngines["ide"]
   if there is no file (sEngines["ide"]) then
      throw "SKIP there is no engine of the IDE here"
   end if
   put TestMakeFolder() into sFolder
   put empty into sToDo
end TestSetup

on TestTeardown
   if sFolder is not empty then
      TestRemoveFolder sFolder
   end if
   put empty into sFolder
end TestTeardown

private function Quoted pText
   return quote & pText & quote
end Quoted

private command ToDo pArray
   put pArray into sToDo[(the number of elements of sToDo) + 1]
end ToDo

-- Have the engine of the IDE do all that is to do. Returns what each thing said
private function AllDone
   local tFile
   put arrayEncode(sToDo) into url ("binfile:" & sFolder & "/todo")
   put the effective filename of me into tFile
   set the itemDelimiter to slash
   put "_make-apps.livecodescript" into item -1 of tFile
   get shell(Quoted(sEngines["ide"]) && "-ui" && Quoted(tFile) && Quoted(sFolder) && "2>&1")
   put empty into sToDo
   if there is no file (sFolder & "/done") then
      throw "the engine of the IDE has not done it:" && it
   end if
   return arrayDecode(url ("binfile:" & sFolder & "/done"))
end AllDone

-- What an app in the folder writes, and the number that it ends with
private function Ran pName, pArguments
   get shell("cd" && Quoted(sFolder) && "&& timeout 30" && Quoted("./" & pName) && "-ui" && pArguments && "2>&1")
   return it & the result
end Ran

private function NewApp pName, pStack
   local tApp
   put "deploy linux" into tApp["what"]
   put sEngines["app"] into tApp["engine"]
   put sFolder & slash & pStack into tApp["stackfile"]
   put sFolder & slash & pName into tApp["output"]
   return tApp
end NewApp

private command WriteScript pName, pScript
   put "script" && Quoted(pName) & return & pScript into url ("file:" & sFolder & slash & pName & ".livecodescript")
end WriteScript

-- A stack in the format of stack files
private command WriteStack pName, pScript
   create invisible stack pName
   set the script of stack pName to pScript
   set the cValue of stack pName to "a value of" && pName
   save stack pName as (sFolder & slash & pName & ".oxtstack")
   delete stack pName
end WriteStack

constant kSays = "private command Say pWhat|write pWhat & return to stdout|end Say|"

private function AsScript pText
   replace "|" with return in pText
   replace "~" with quote in pText
   return pText
end AsScript

on TestLinuxAppOfAStackFile
   local tApp, tDone
   WriteStack "MainOfAnApp", AsScript(kSays & \
         "on startUp|" & \
         "global gFromTheStart|" & \
         "Say ~name=~ & the short name of this stack|" & \
         "Say ~value=~ & the cValue of this stack|" & \
         "Say ~start=~ & gFromTheStart|" & \
         "Say ~other=~ & the cValue of stack ~OtherOfAnApp~|" & \
         "dispatch function ~WordOfAnApp~ to stack ~ScriptOfAnApp~|Say ~script=~ & the result|" & \
         "Say ~arguments=~ & $1 && $2|" & \
         "Say ~external=~ & the number of lines of revXMLTrees()|" & \
         "Say ~extensions=~ & the loadedExtensions|" & \
         "Say ~environment=~ & the environment|" & \
         "save this stack|" & \
         "Say ~saved=~ & the result|" & \
         "quit 3|" & \
         "end startUp|")
   WriteStack "OtherOfAnApp", empty
   WriteScript "ScriptOfAnApp", AsScript("function WordOfAnApp|return ~an answer~|end WordOfAnApp|")
   put NewApp("app", "MainOfAnApp.oxtstack") into tApp
   put sFolder & "/OtherOfAnApp.oxtstack" & return & sFolder & "/ScriptOfAnApp.livecodescript" into tApp["auxiliary_stackfiles"]
   put "revxml.so" into tApp["externals"]
   put url ("binfile:" & sEngines["folder"] & "/revxml.so") into url ("binfile:" & sFolder & "/revxml.so")
   put sEngines["folder"] & "/packaged_extensions/com.livecode.library.json/module.lcm" into tApp["modules"]
   put "global gFromTheStart; put ~before the stack~ into gFromTheStart" into tApp["startup_script"]
   replace "~" with quote in tApp["startup_script"]
   replace "; " with return in tApp["startup_script"]
   put "name:/a/path" into tApp["library"]
   put "A Font=Another Font" into tApp["fontmappings"]
   put "one:two" into tApp["redirects"]
   ToDo tApp
   put AllDone() into tDone
   TestAssertIs "an app is made", tDone[1], empty
   TestAssertIs "and does what its stack says", Ran("app", "one two"), \
         "name=MainOfAnApp" & return & "value=a value of MainOfAnApp" & return & "start=before the stack" & return & \
         "other=a value of OtherOfAnApp" & return & "script=an answer" & return & "arguments=one two" & return & \
         "external=0" & return & "extensions=com.livecode.library.json" & return & \
         "environment=command line" & return & "saved=can't save into standalone" & return & "3"
end TestLinuxAppOfAStackFile

-- An app finds the stacks beside it, and those in the folder that it was started in, when that is
-- no longer the current one, whatever letters the folders' names have. (In one with such letters
-- as these, which are in no native text here, it found none)
on TestLinuxAppWithStacksBesideIt
   local tDone, tBeside, tStart
   put sFolder & slash & numToCodepoint(0x141) & "odka " & numToCodepoint(0x65E5) into tBeside
   put sFolder & slash & numToCodepoint(0x1F389) into tStart
   create folder tBeside
   create folder tStart
   WriteScript "MainOfAnApp", AsScript(kSays & "on startUp|set the defaultFolder to ~/~|" & \
         "go invisible stack ~Beside.livecodescript~|Say the short name of stack ~Beside~|" & \
         "go invisible stack ~Start.livecodescript~|Say the short name of stack ~Start~|quit|end startUp|")
   put "script" && Quoted("Beside") & return into url ("file:" & tBeside & "/Beside.livecodescript")
   put "script" && Quoted("Start") & return into url ("file:" & tStart & "/Start.livecodescript")
   ToDo NewApp("app", "MainOfAnApp.livecodescript")
   put AllDone() into tDone
   TestAssertIs "the app is made", tDone[1], empty
   rename (sFolder & "/app") to (tBeside & "/app")
   get shell("cd" && Quoted(tStart) && "&& timeout 30" && Quoted(tBeside & "/app") && "-ui 2>&1")
   TestAssertIs "it finds both", it, "Beside" & return & "Start" & return
end TestLinuxAppWithStacksBesideIt

-- A number of pHowMany bytes in a file, the first of which is the least
private function NumberAt @pBytes, pAt, pHowMany
   local tNumber, tByte
   put 0 into tNumber
   repeat with tByte = pAt + pHowMany - 1 down to pAt
      put tNumber * 256 + byteToNum(byte tByte of pBytes) into tNumber
   end repeat
   return tNumber
end NumberAt

-- How many bytes of a program come before its section ".project", or another one. (Its file
-- begins with what it is, for 32 or 64 bits, and where the list of its sections is)
private function ProjectAt @pBytes, pSection
   local tSections, tHowMany, tSize, tNames, tAt, tName, tPlace
   if pSection is empty then
      put ".project" into pSection
   end if
   put pSection & numToByte(0) into pSection
   if byteToNum(byte 5 of pBytes) is 2 then
      put NumberAt(pBytes, 41, 8) + 1 into tSections
      put NumberAt(pBytes, 59, 2) into tSize
      put NumberAt(pBytes, 61, 2) into tHowMany
      put NumberAt(pBytes, 63, 2) into tNames
      put "24,8" into tPlace
   else
      put NumberAt(pBytes, 33, 4) + 1 into tSections
      put NumberAt(pBytes, 47, 2) into tSize
      put NumberAt(pBytes, 49, 2) into tHowMany
      put NumberAt(pBytes, 51, 2) into tNames
      put "16,4" into tPlace
   end if
   put NumberAt(pBytes, tSections + tNames * tSize + item 1 of tPlace, item 2 of tPlace) into tNames
   repeat with tAt = tSections to tSections + (tHowMany - 1) * tSize step tSize
      put tNames + NumberAt(pBytes, tAt, 4) into tName
      if byte tName + 1 to tName + the number of bytes of pSection of pBytes is pSection then
         return NumberAt(pBytes, tAt + item 1 of tPlace, item 2 of tPlace)
      end if
   end repeat
   throw "the app has no place for a stack"
end ProjectAt

-- An app says why it cannot start
on TestLinuxAppThatCannotStart
   local tApp, tDone, tBytes, tChanged, tAt
   WriteScript "MainOfAnApp", AsScript(kSays & "on startUp|Say ~started~|quit|end startUp|")
   put NewApp("app", "MainOfAnApp.livecodescript") into tApp
   ToDo tApp
   put NewApp("without", "MainOfAnApp.livecodescript") into tApp
   put "nothing.so" into tApp["externals"]
   ToDo tApp
   put NewApp("module", "MainOfAnApp.livecodescript") into tApp
   put sFolder & "/MainOfAnApp.livecodescript" into tApp["modules"]
   ToDo tApp
   put AllDone() into tDone
   TestAssertIs "an app of a script is made", tDone[1], empty
   TestAssertIs "and starts", Ran("app"), "started" & return
   TestAssertIs "an app that needs an external is made", tDone[2], empty
   TestAssertIs "but does not start without it", Ran("without"), "Startup error - failed to load external: nothing.so" & return & "255"
   TestAssertIs "an app with a module that is none is made", tDone[3], empty
   TestAssert "but does not start", Ran("module") begins with "Startup error - "

   -- a byte of what was put into it is another one
   put url ("binfile:" & sFolder & "/app") into tBytes
   repeat for each item tAt in "20,60,90"
      put ProjectAt(tBytes) + tAt into tAt
      put tBytes into tChanged
      put numToByte((byteToNum(byte tAt of tBytes) + 1) mod 256) into byte tAt of tChanged
      put tChanged into url ("binfile:" & sFolder & "/app")
      TestAssert "an app that has changed does not start", Ran("app") begins with "Startup error - "
   end repeat
   -- and an engine alone has nothing to start
   TestAssertIs "an engine has nothing to start", shell("timeout 20" && Quoted(sEngines["app"]) && "-ui 2>&1"), \
         "Startup error - no stackfile to run" & return
end TestLinuxAppThatCannotStart

-- The least first
private function LeastFirst pNumber, pHowMany
   local tBytes
   repeat pHowMany times
      put numToByte(pNumber mod 256) after tBytes
      put pNumber div 256 into pNumber
   end repeat
   return tBytes
end LeastFirst

-- An archive in the format of zip: pFiles has the bytes of each file by its name.
-- The files whose names end in "stored" are as they are, the others compressed
private function Archive pFiles
   local tName, tPacked, tChecksum, tMethod, tHead, tFiles, tList, tCount
   repeat for each line tName in the keys of pFiles
      -- (compress gives what gzip does: ten bytes, what we need, the checksum and the size)
      put compress(pFiles[tName]) into tPacked
      put byte -8 to -5 of tPacked into tChecksum
      if tName ends with "stored" then
         put pFiles[tName] into tPacked
         put 0 into tMethod
      else
         put byte 11 to -9 of tPacked into tPacked
         put 8 into tMethod
      end if
      put LeastFirst(20,2) & LeastFirst(0,2) & LeastFirst(tMethod,2) & LeastFirst(0,4) & tChecksum & \
            LeastFirst(the number of bytes of tPacked, 4) & LeastFirst(the number of bytes of pFiles[tName], 4) & \
            LeastFirst(the number of bytes of tName, 2) & LeastFirst(0,2) into tHead
      put "PK" & numToByte(1) & numToByte(2) & LeastFirst(20,2) & tHead & LeastFirst(0,2) & LeastFirst(0,2) & LeastFirst(0,2) & LeastFirst(0,4) & \
            LeastFirst(the number of bytes of tFiles, 4) & tName after tList
      put "PK" & numToByte(3) & numToByte(4) & tHead & tName & tPacked after tFiles
      add 1 to tCount
   end repeat
   return tFiles & tList & "PK" & numToByte(5) & numToByte(6) & LeastFirst(0,4) & LeastFirst(tCount,2) & LeastFirst(tCount,2) & \
         LeastFirst(the number of bytes of tList, 4) & LeastFirst(the number of bytes of tFiles, 4) & LeastFirst(0,2)
end Archive

-- What an installer's stack finds in its archive. (Between the names of the list the engine
-- puts a character that is no return, so the stack does not rely on it)
on TestLinuxInstaller
   local tInstaller, tDone, tFiles, tOld, tNew, tLine
   if there is no file (sEngines["installer"]) then
      throw "SKIP there is no engine of an installer here"
   end if
   -- a file, and another one as what differs between the two
   repeat with tLine = 1 to 400
      put "line" && tLine && md5Digest(tLine) & return after tOld
   end repeat
   put tOld into tNew
   put "another line" into line 100 of tNew
   put return & "a line between" after line 200 of tNew
   delete line 300 to 310 of tNew
   put tOld into url ("binfile:" & sFolder & "/old")
   put tNew into url ("binfile:" & sFolder & "/new")
   put "patch" into tInstaller["what"]
   put sFolder & "/old" into tInstaller["old"]
   put sFolder & "/new" into tInstaller["new"]
   put sFolder & "/patch" into tInstaller["patch"]
   ToDo tInstaller
   put AllDone() into tDone
   TestAssertIs "what differs between two files is found", tDone[1], empty
   TestAssert "and is little when it is packed", the number of bytes of compress(url ("binfile:" & sFolder & "/patch")) < the number of bytes of tNew / 10

   put tOld into tFiles["a folder/old"]
   put url ("binfile:" & sFolder & "/patch") into tFiles["patch"]
   put "as it is" into tFiles["a file that is stored"]
   put "packed" & return & "packed" into tFiles["short"]
   put Archive(tFiles) into url ("binfile:" & sFolder & "/archive")
   WriteScript "MainOfAnInstaller", AsScript(kSays & "local sProgress|" & \
         "on startUp|" & \
         "local tItems, tFolder|" & \
         "put $1 into tFolder|" & \
         "_internal payload list|Say ~list before=~ & the result|" & \
         "_internal payload describe ~short~|Say ~describe before=~ & the result|" & \
         "_internal payload extract ~short~|Say ~extract before=~ & the result|" & \
         "_internal payload patch ~patch~ to ~a folder/old~ into tFolder & ~/patched~|Say ~patch before=~ & the result|" & \
         "_internal payload close|" & \
         "_internal payload open|Say ~open=~ & the result|" & \
         "_internal payload open|Say ~open again=~ & the result|" & \
         "_internal payload list|put it into tItems|replace numToChar(4) with return in tItems|sort lines of tItems|replace return with ~;~ in tItems|Say ~list=~ & tItems|" & \
         "_internal payload describe ~a file that is stored~|Say ~describe=~ & it|" & \
         "_internal payload describe ~nothing~|Say ~describe nothing=~ & the result|" & \
         "_internal payload extract ~short~|Say ~extract=~ & the number of lines of it && line 1 of it & the result|" & \
         "_internal payload extract ~a file that is stored~|Say ~extract stored=~ & it & the result|" & \
         "_internal payload extract ~nothing~|Say ~extract nothing=~ & the result|" & \
         "put empty into sProgress|" & \
         "_internal payload extract ~a folder/old~ to tFolder & ~/extracted~|Say ~extract to a file=~ & the result|" & \
         "Say ~progress=~ & sProgress|" & \
         "_internal payload extract ~short~ to tFolder & ~/no such folder/extracted~|Say ~extract to nowhere=~ & the result|" & \
         "_internal payload patch ~patch~ to ~a folder/old~ into tFolder & ~/patched~|Say ~patch=~ & the result|" & \
         "_internal payload patch ~short~ to ~a folder/old~ into tFolder & ~/not patched~|Say ~patch of another file=~ & the result|" & \
         "_internal payload close|" & \
         "_internal payload list|Say ~list after=~ & the result|" & \
         "_internal canDeleteFile tFolder & ~/old~|Say ~can delete=~ & the result|" & \
         "_internal canDeleteKey ~a key~|Say ~can delete a key=~ & the result|" & \
         "_internal listTasksWithModule ~a module~|Say ~tasks=~ & the result|" & \
         "_internal bounce|_internal bounceCancel|_internal showBalloon ~a title~ ~a message~|" & \
         "save this stack|Say ~saved=~ & the result|" & \
         "quit|" & \
         "end startUp||" & \
         "on payloadProgress pItem, pDone, pAll|" & \
         "put pItem && (pDone is pAll) into sProgress|" & \
         "end payloadProgress|")
   put NewApp("installer", "MainOfAnInstaller.livecodescript") into tInstaller
   put sEngines["installer"] into tInstaller["engine"]
   put sFolder & "/archive" into tInstaller["payload"]
   ToDo tInstaller
   put AllDone() into tDone
   TestAssertIs "an installer is made", tDone[1], empty
   TestAssertIs "and does what its stack says", Ran("installer", Quoted(sFolder)), \
         "list before=payload not open" & return & "describe before=payload not open" & return & \
         "extract before=payload not open" & return & "patch before=payload not open" & return & \
         "open=" & return & "open again=" & return & "list=a file that is stored;a folder/old;patch;short" & return & \
         "describe=,2521703603,8,,8," & return & "describe nothing=describe failed" & return & \
         "extract=2 packed" & return & "extract stored=as it is" & return & "extract nothing=extract failed" & return & \
         "extract to a file=" & return & "progress=a folder/old true" & return & "extract to nowhere=could not open file" & return & \
         "patch=" & return & "patch of another file=patch failed" & return & "list after=payload not open" & return & \
         "can delete=true" & return & "can delete a key=false" & return & "tasks=" & return & "saved=can't save into installer" & return
   TestAssert "a file of the archive is as it was", url ("binfile:" & sFolder & "/extracted") is tOld
   TestAssert "a file from what differs is the new one", url ("binfile:" & sFolder & "/patched") is tNew
end TestLinuxInstaller

-- The least that a program can be: a head, one part of it that is loaded, and the sections
-- .another (or .payload), .project, .after and the one with these names. pOptions changes
-- some of it
private function Program pBits, pOptions
   local tLong, tHead, tPart, tSections, tAt, tNames, tOffset, tKey, tDefault, tTable
   put "type,2,machine," & item (pBits / 32) of "3,62" & ",magic,ELF,order,1,part size," & item (pBits / 32) of "32,56" & \
         ",section size," & item (pBits / 32) of "40,64" & ",names,4,names size,40,address,4096,part address,4096,part type,1," & \
         "after address,0,project,.project,payload,.another,part 2 type,4" into tDefault
   repeat while tDefault is not empty
      if pOptions[item 1 of tDefault] is empty then
         put item 2 of tDefault into pOptions[item 1 of tDefault]
      end if
      delete item 1 to 2 of tDefault
   end repeat
   put pBits / 8 into tLong
   put item (pBits / 32) of "52,64" + 2 * item (pBits / 32) of "32,56" into tOffset
   -- what the sections have: 16 bytes each, and the names
   put numToByte(0) & pOptions["payload"] & numToByte(0) & pOptions["project"] & numToByte(0) & ".after" & numToByte(0) & ".names" & numToByte(0) into tNames
   put tOffset + 48 + 48 into tTable
   put numToByte(127) & pOptions["magic"] & numToByte(pBits / 32) & numToByte(pOptions["order"]) & numToByte(1) & LeastFirst(0,9) & \
         LeastFirst(pOptions["type"],2) & LeastFirst(pOptions["machine"],2) & LeastFirst(1,4) & LeastFirst(0,tLong) & \
         LeastFirst(item (pBits / 32) of "52,64",tLong) & LeastFirst(tTable,tLong) & LeastFirst(0,4) & LeastFirst(item (pBits / 32) of "52,64",2) & \
         LeastFirst(pOptions["part size"],2) & LeastFirst(2,2) & LeastFirst(pOptions["section size"],2) & LeastFirst(5,2) & LeastFirst(pOptions["names"],2) into tHead
   -- the part with the payload and the stack, and one that follows them and is not loaded
   if pBits is 64 then
      put LeastFirst(pOptions["part type"],4) & LeastFirst(6,4) & LeastFirst(tOffset,8) & LeastFirst(pOptions["part address"],8) & LeastFirst(pOptions["part address"],8) & \
            LeastFirst(32,8) & LeastFirst(32,8) & LeastFirst(16,8) & \
            LeastFirst(pOptions["part 2 type"],4) & LeastFirst(4,4) & LeastFirst(tOffset + 32,8) & LeastFirst(0,8) & LeastFirst(0,8) & \
            LeastFirst(16,8) & LeastFirst(16,8) & LeastFirst(1,8) into tPart
   else
      put LeastFirst(pOptions["part type"],4) & LeastFirst(tOffset,4) & LeastFirst(pOptions["part address"],4) & LeastFirst(pOptions["part address"],4) & \
            LeastFirst(32,4) & LeastFirst(32,4) & LeastFirst(6,4) & LeastFirst(16,4) & \
            LeastFirst(pOptions["part 2 type"],4) & LeastFirst(tOffset + 32,4) & LeastFirst(0,4) & LeastFirst(0,4) & \
            LeastFirst(16,4) & LeastFirst(16,4) & LeastFirst(4,4) & LeastFirst(1,4) into tPart
   end if
   put Section(tLong, 0, 0, 0, 0, 0) & \
         Section(tLong, 1, 1, pOptions["address"], tOffset, 16) & \
         Section(tLong, 10, 1, pOptions["address"] + 16, tOffset + 16, 16) & \
         Section(tLong, 19, 1, pOptions["after address"], tOffset + 32, 16) & \
         Section(tLong, 26, 3, 0, tOffset + 48, pOptions["names size"]) into tSections
   return tHead & tPart & LeastFirst(0,16) & LeastFirst(0,16) & "what comes after" & \
         tNames & LeastFirst(0, 48 - the number of bytes of tNames) & tSections
end Program

private function Section pLong, pName, pType, pAddress, pOffset, pSize
   return LeastFirst(pName,4) & LeastFirst(pType,4) & LeastFirst(0,pLong) & LeastFirst(pAddress,pLong) & LeastFirst(pOffset,pLong) & \
         LeastFirst(pSize,pLong) & LeastFirst(0,4) & LeastFirst(0,4) & LeastFirst(1,pLong) & LeastFirst(0,pLong)
end Section

private command ToMake pName, pSystem, pProgram, pWithPayload
   local tApp
   put pProgram into url ("binfile:" & sFolder & slash & pName & ".engine")
   put NewApp(pName, "Little.livecodescript") into tApp
   put "deploy" && pSystem into tApp["what"]
   put sFolder & slash & pName & ".engine" into tApp["engine"]
   if pWithPayload is true then
      put sFolder & "/payload" into tApp["payload"]
   end if
   ToDo tApp
end ToMake

-- Programs for processors of 32 and of 64 bits: what comes after the stack moves, and the
-- program says where it is now
on TestLinuxAppsByProcessor
   local tDone, tBits, tApp, tBefore, tAfter, tOptions
   WriteScript "Little", AsScript("on startUp|quit|end startUp|")
   put "a payload of this length" into url ("binfile:" & sFolder & "/payload")
   ToMake "32", "linux", Program(32)
   ToMake "64", "linux", Program(64)
   put ".payload" into tOptions["payload"]
   ToMake "32 payload", "linux", Program(32, tOptions), true
   ToMake "64 payload", "linux", Program(64, tOptions), true
   put AllDone() into tDone
   repeat for each item tApp in "32,64,32 payload,64 payload"
      add 1 to tBits
      TestAssertIs "an app for" && tApp, tDone[tBits], empty
      put url ("binfile:" & sFolder & slash & tApp & ".engine") into tBefore
      put url ("binfile:" & sFolder & slash & tApp) into tAfter
      TestAssert "is larger than its engine", the number of bytes of tAfter > the number of bytes of tBefore
      TestAssert "its stack is where the program says", ProjectAt(tAfter) >= ProjectAt(tBefore)
      TestAssertIs "what comes after the stack", byte ProjectAt(tAfter, ".after") + 1 to ProjectAt(tAfter, ".after") + 16 of tAfter, "what comes after"
      if tApp contains "payload" then
         -- (after the length of it)
         TestAssertIs "the payload", byte ProjectAt(tAfter, ".payload") + 5 to ProjectAt(tAfter, ".payload") + 28 of tAfter, "a payload of this length"
         TestAssert "is before the stack", ProjectAt(tAfter) >= ProjectAt(tAfter, ".payload") + 28
      end if
   end repeat
end TestLinuxAppsByProcessor

on TestAndroidAppsByProcessor
   local tDone, tMachine, tOptions, tNumber
   WriteScript "Little", AsScript("on startUp|quit|end startUp|")
   put 3 into tOptions["type"]
   -- ARM, ARM64, x86 and x86_64
   repeat for each line tMachine in "32,40" & return & "64,183" & return & "32,3" & return & "64,62" & return & "32,2"
      put item 2 of tMachine into tOptions["machine"]
      ToMake tMachine, "android", Program(item 1 of tMachine, tOptions)
   end repeat
   put AllDone() into tDone
   repeat with tNumber = 1 to 4
      TestAssertIs "an app for Android" && tNumber, tDone[tNumber], empty
   end repeat
   TestAssertIs "an app for a processor that no Android has", tDone[5], "invalid linux standalone engine file"
end TestAndroidAppsByProcessor

-- What is no engine of an app
on TestLinuxAppsOfOtherFiles
   local tDone, tCase, tOptions, tNumber, tBits, tApp, tCases
   WriteScript "Little", AsScript("on startUp|quit|end startUp|")
   put "magic,ELK" & return & "order,2" & return & "type,3" & return & "section size,41" & return & "part size,31" & return & \
         "project,.projekt" & return & "after address,8192" & return & "part address,65536" & return & "names size,1" & return & \
         "part 2 type,1" into tCases
   repeat for each item tBits in "32,64"
      repeat for each line tCase in tCases
         put empty into tOptions
         put item 2 of tCase into tOptions[item 1 of tCase]
         ToMake tBits && tCase, "linux", Program(tBits, tOptions)
      end repeat
      -- not all of it
      ToMake tBits && "short", "linux", byte 1 to 30 of Program(tBits)
      ToMake tBits && "without parts", "linux", byte 1 to 80 of Program(tBits)
      ToMake tBits && "without sections", "linux", byte 1 to -60 of Program(tBits)
   end repeat
   ToMake "no file", "linux", empty
   put AllDone() into tDone
   repeat with tNumber = 1 to the number of elements of tDone
      TestAssertIs "a file that is no engine, number" && tNumber, tDone[tNumber], "invalid linux standalone engine file"
   end repeat

   -- no engine, no stack, nowhere to put the app
   put NewApp("app", "Little.livecodescript") into tApp
   put sFolder & "/nothing" into tApp["engine"]
   ToDo tApp
   put NewApp("app", "nothing") into tApp
   ToDo tApp
   put NewApp("app", "Little.livecodescript") into tApp
   put sFolder & "/nothing" into tApp["auxiliary_stackfiles"]
   ToDo tApp
   put NewApp("no such folder/app", "Little.livecodescript") into tApp
   ToDo tApp
   put NewApp("app", "Little.livecodescript") into tApp
   put sEngines["installer"] into tApp["engine"]
   put sFolder & "/nothing" into tApp["payload"]
   ToDo tApp
   put AllDone() into tDone
   TestAssertIs "an app without an engine", tDone[1], "could not open standalone engine file"
   TestAssertIs "an app without a stack", tDone[2], "could not open stackfile"
   TestAssertIs "an app without one of its stacks", tDone[3], "could not open auxiliary stackfile"
   TestAssertIs "an app with no place to go", tDone[4], "could not open output file"
   TestAssertIs "an installer without what it installs", tDone[5], "could not open payload file"
end TestLinuxAppsOfOtherFiles
