script "CoreDevelopmentWindowsApps"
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
Apps and installers for Windows, for processors of 32 and of 64 bits, which the engine of
the IDE makes of an engine and a stack (_make-apps.livecodescript), and their signatures.
The engines are the least that a program for Windows can be: none of this is started.
*/

-- A key that is for tests only, a certificate for it, one for another key, and a file of
-- certificates with none in it
constant kKey = "HvG1sAAAAAABAAAAAAAAAAAAAAA0AQAABwIAAACkAABSU0EyAAIAAAEAAQCbA8XHe5uOPXEKlnr6kO9imxR40LxJQS/t5BZcvLKZ9YzO7FxRbkGFm3J7WtoGY8E57syTqUYepcJynECZ+rnCo31u6fLhQfev1ztJzkA9Km+GZ82oza2eTmMivu/ql/Kp0dbxA5agWQIhOtXSozjkejKT1Fr9WDmsFiHBet18zUPEymNtF+pcaj4W1jej+Cxf6ti0MfyGwRfDzY/WjCpdwar9+OL1zaZleRY5DzKOqhqRoumpjCBZIgqlTM52mrwbg0xLywcKWAm5fpx3AauiuYDhBW4MZ/qJHKMrr9tRJJERrmdQwYLNIIi6fScS7AMmUmjHLgk/+Qhrwo3mMvHPvF813JJvGnRsES/C2gPOYHvHCZFFErgACDz73z0lhA0="
constant kCertificate = "MIIBrgYJKoZIhvcNAQcCoIIBnzCCAZsCAQExADALBgkqhkiG9w0BBwGgggGDMIIBfzCCASmgAwIBAgIUbNh9gg/pFbzxYc0jA9HNBUNkN2wwDQYJKoZIhvcNAQELBQAwEzERMA8GA1UEAwwIT1hUIHRlc3QwIBcNMjYxMjI3MjIzMzA5WhgPMjEyNjEyMDMyMjMzMDlaMBMxETAPBgNVBAMMCE9YVCB0ZXN0MFwwDQYJKoZIhvcNAQEBBQADSwAwSAJBAMK5+plAnHLCpR5GqZPM7jnBYwbaWntym4VBblFc7M6M9ZmyvFwW5O0vQUm80HgUm2LvkPp6lgpxPY6be8fFA5sCAwEAAaNTMFEwHQYDVR0OBBYEFEP3X7ONKV/QNoJkEJraknDuBiwmMB8GA1UdIwQYMBaAFEP3X7ONKV/QNoJkEJraknDuBiwmMA8GA1UdEwEB/wQFMAMBAf8wDQYJKoZIhvcNAQELBQADQQB5ZBPfoQ78bGYti+5iHVOPoG/pFZHojTMV/NQBUnIPdjbhNiquW9vg2tf+6wgVtKw7B7xqelODsa4cbaT9+BwUMQA="
constant kOtherCertificate = "MIICMQYJKoZIhvcNAQcCoIICIjCCAh4CAQExADALBgkqhkiG9w0BBwGgggIGMIICAjCCAWugAwIBAgIUQ8cbJvpPce4B4QAgceF/P1gB4g0wDQYJKoZIhvcNAQELBQAwEjEQMA4GA1UEAwwHQW5vdGhlcjAgFw0yNzAxMDEwMzA0MjZaGA8yMTI2MTIwODAzMDQyNlowEjEQMA4GA1UEAwwHQW5vdGhlcjCBnzANBgkqhkiG9w0BAQEFAAOBjQAwgYkCgYEAvhuyChbP49vLlYgtE9bzomm5p+x8sub5YdgOHAjRqg+cu4BcgIkWN1IzzaXWlOdy8gbFvlajebnMak2S96jqmqSehRS4kkk9rQ0/RViQEO6oYONXPPqXPjrr+N60rPEFS7SHTF4vcQ4NDTK1cBwkOHUlPZ8x3Ov6QyTNOdvKPG0CAwEAAaNTMFEwHQYDVR0OBBYEFPWRx3hOVvmruSCUpQstT0wnzHdJMB8GA1UdIwQYMBaAFPWRx3hOVvmruSCUpQstT0wnzHdJMA8GA1UdEwEB/wQFMAMBAf8wDQYJKoZIhvcNAQELBQADgYEAUyxWySlWjVvzI2nNxmkQFmbtPO5A5auJRMIn7wHrtyRQFuBWSWYuq8ldstUDFDakBKujZcbi0NW1yUeb0byA8Xup6dkPdToB0/9yA71LcZ21Cj+/vEVj4vCHuGZeB8NRUjzxtrUF8S4OF69eY8GzFFTBYD6dMyGlMpUvxTUDAaYxAA=="
constant kNoCertificate = "MCMGCSqGSIb3DQEHAqAWMBQCAQExADALBgkqhkiG9w0BBwExAA=="

local sFolder, sEngine, sToDo

on TestSetup
   TestSkipIfNot "platform", "Linux"
   TestSkipIfNot "environment", "command line"
   TestSkipIfNot "shell"
   put the address into sEngine
   set the itemDelimiter to ":"
   delete item 1 of sEngine
   set the itemDelimiter to slash
   put "LiveCode-Community" into item -1 of sEngine
   if there is no file sEngine then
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

private command WriteFile pName, pBytes
   put pBytes into url ("binfile:" & sFolder & slash & pName)
end WriteFile

private function FileOf pName
   return url ("binfile:" & sFolder & slash & pName)
end FileOf

private command ToDo pArray
   put pArray into sToDo[(the number of elements of sToDo) + 1]
end ToDo

-- Have the engine of the IDE do all that is to do. Returns what each thing said
private function AllDone
   local tFile
   WriteFile "todo", arrayEncode(sToDo)
   put the effective filename of me into tFile
   set the itemDelimiter to slash
   put "_make-apps.livecodescript" into item -1 of tFile
   get shell(Quoted(sEngine) && "-ui" && Quoted(tFile) && Quoted(sFolder) && "2>&1")
   put empty into sToDo
   if there is no file (sFolder & "/done") then
      throw "the engine of the IDE has not done it:" && it
   end if
   return arrayDecode(FileOf("done"))
end AllDone

private function Hex pBytes
   get binaryDecode("H*", pBytes, pBytes)
   return pBytes
end Hex

-- A number in so many bytes, the least of them first
private function LeastFirst pNumber, pHowMany
   local tBytes
   repeat pHowMany times
      put numToByte(pNumber mod 256) after tBytes
      put pNumber div 256 into pNumber
   end repeat
   return tBytes
end LeastFirst

private function Zeros pHowMany
   return LeastFirst(0, pHowMany)
end Zeros

private function Padded pBytes, pHowMany
   return pBytes & Zeros(pHowMany - the number of bytes of pBytes)
end Padded

-- The number in the pHowMany bytes after pAfter others
private function NumberAt @pBytes, pAfter, pHowMany
   local tNumber, tByte
   put 0 into tNumber
   repeat with tByte = pAfter + pHowMany down to pAfter + 1
      put tNumber * 256 + byteToNum(byte tByte of pBytes) into tNumber
   end repeat
   return tNumber
end NumberAt

-- Resources at an address, which are in folders in folders: for each kind its things by
-- number, and for each of those its languages. Two are here: "named", which is in a kind with
-- a name of three letters, and "what was there", of the kind 10
private function Resources pAddress
   return Zeros(12) & LeastFirst(1,2) & LeastFirst(1,2) & \
         LeastFirst(160 + 2^31,4) & LeastFirst(32 + 2^31,4) & LeastFirst(10,4) & LeastFirst(80 + 2^31,4) & \
         Zeros(14) & LeastFirst(1,2) & LeastFirst(1,4) & LeastFirst(56 + 2^31,4) & \
         Zeros(14) & LeastFirst(1,2) & LeastFirst(1033,4) & LeastFirst(128,4) & \
         Zeros(14) & LeastFirst(1,2) & LeastFirst(1,4) & LeastFirst(104 + 2^31,4) & \
         Zeros(14) & LeastFirst(1,2) & LeastFirst(1033,4) & LeastFirst(144,4) & \
         LeastFirst(pAddress + 168,4) & LeastFirst(5,4) & Zeros(8) & \
         LeastFirst(pAddress + 176,4) & LeastFirst(14,4) & Zeros(8) & \
         LeastFirst(3,2) & textEncode("ABC", "UTF-16LE") & \
         "named" & Zeros(3) & "what was there"
end Resources

-- A program of these parts, each of which is as large as a page of memory. pOptions changes
-- some of its beginning
private function Program pBits, pParts, pOptions
   local tHead, tList, tBody, tPart, tAt, tSizes, tResources
   if pParts is empty then
      put ".text,.project,.rsrc" into pParts
   end if
   if pOptions["magic"] is empty then
      put "MZ" into pOptions["magic"]
   end if
   if pOptions["mark"] is empty then
      put "PE" into pOptions["mark"]
   end if
   if pOptions["kind"] is empty then
      put item (pBits / 32) of "267,523" into pOptions["kind"]
   end if
   if pOptions["at"] is empty then
      put 64 into pOptions["at"]
   end if
   put 1024 into tAt
   repeat for each item tPart in pParts
      -- its name, its size and address in memory and in the file, and 64 for "has values"
      put Padded(tPart, 8) & LeastFirst(4096,4) & LeastFirst(tAt + 3072,4) & LeastFirst(4096,4) & LeastFirst(tAt,4) & \
            Zeros(12) & LeastFirst(64,4) after tList
      if tPart is ".rsrc" then
         put tAt + 3072 into tResources
         put Padded(Resources(tResources), 4096) after tBody
      else
         put Padded("the part" && tPart, 4096) after tBody
      end if
      add 4096 to tAt
   end repeat
   put Padded(pOptions["magic"], 60) & LeastFirst(pOptions["at"],4) into tHead
   put Padded(pOptions["mark"], 4) & LeastFirst(item (pBits / 32) of "332,34404",2) & LeastFirst(the number of items of pParts,2) & \
         Zeros(12) & LeastFirst(item (pBits / 32) of "224,240",2) & Zeros(2) after tHead
   -- where the resources are is the third of sixteen places
   put Padded(Padded(LeastFirst(pOptions["kind"],2), item (pBits / 32) of "112,128") & \
         LeastFirst(tResources,4) & LeastFirst(4096,4), item (pBits / 32) of "224,240") after tHead
   return Padded(tHead & tList, 1024) & tBody
end Program

-- The parts of a program in their order, as name,address,size,place
private function PartsOf @pProgram
   local tParts, tAt, tName
   put 64 + 24 + NumberAt(pProgram, 64 + 20, 2) into tAt
   repeat NumberAt(pProgram, 64 + 6, 2) times
      put byte tAt + 1 to tAt + 8 of pProgram into tName
      replace numToByte(0) with empty in tName
      put tName & comma & NumberAt(pProgram, tAt + 12, 4) & comma & NumberAt(pProgram, tAt + 16, 4) & comma & \
            NumberAt(pProgram, tAt + 20, 4) & return after tParts
      add 40 to tAt
   end repeat
   return line 1 to -1 of tParts
end PartsOf

-- The resources of a program, each by kind/number/language
private function ResourcesOf @pProgram
   local tPart, tResources
   put line lineOffset(".rsrc", PartsOf(pProgram)) of PartsOf(pProgram) into tPart
   AddResources byte (item 4 of tPart) + 1 to -1 of pProgram, item 2 of tPart, 0, empty, tResources
   return tResources
end ResourcesOf

private command AddResources pBytes, pAddress, pFolder, pPath, @xResources
   local tNumber, tID, tAt, tFrom
   repeat with tNumber = 1 to NumberAt(pBytes, pFolder + 12, 2) + NumberAt(pBytes, pFolder + 14, 2)
      put NumberAt(pBytes, pFolder + 8 + 8 * tNumber, 4) into tID
      if tID >= 2^31 then
         subtract 2^31 from tID
         put textDecode(byte tID + 3 to tID + 2 + 2 * NumberAt(pBytes, tID, 2) of pBytes, "UTF-16LE") into tID
      end if
      put NumberAt(pBytes, pFolder + 12 + 8 * tNumber, 4) into tAt
      if tAt >= 2^31 then
         AddResources pBytes, pAddress, tAt - 2^31, pPath & tID & slash, xResources
      else
         put NumberAt(pBytes, tAt, 4) - pAddress into tFrom
         put byte tFrom + 1 to tFrom + NumberAt(pBytes, tAt + 4, 4) of pBytes into xResources[pPath & tID]
      end if
   end repeat
end AddResources

-- An app of this name is to be made of that program
private command ToMake pName, pProgram, pMore
   local tApp, tKey
   WriteFile pName & ".engine", pProgram
   put "deploy windows" into tApp["what"]
   put sFolder & slash & pName & ".engine" into tApp["engine"]
   put sFolder & "/Little.livecodescript" into tApp["stackfile"]
   put sFolder & slash & pName into tApp["output"]
   repeat for each key tKey in pMore
      put pMore[tKey] into tApp[tKey]
   end repeat
   ToDo tApp
end ToMake

private command WriteStack
   WriteFile "Little.livecodescript", "script" && Quoted("Little") & return & "on startUp" & return & "quit" & return & "end startUp" & return
end WriteStack

on TestWindowsAppsByProcessor
   local tDone, tBits, tNumber, tMore, tApp, tResources, tParts
   WriteStack
   put "2.3.4.5" into tMore["version"]["FileVersion"]
   put "6.7" into tMore["version"]["ProductVersion"]
   put "What the app is" into tMore["version"]["FileDescription"]
   ToMake "32", Program(32), tMore
   ToMake "64", Program(64), tMore
   put AllDone() into tDone
   repeat for each item tBits in "32,64"
      add 1 to tNumber
      TestAssertIs "an app of" && tBits && "bits", tDone[tNumber], empty
      put FileOf(tBits) into tApp
      put PartsOf(tApp) into tParts
      TestAssertIs "the first of its parts is where it was", line 1 of tParts, ".text,4096,4096,1024"
      TestAssertIs "the stack is where it was", item 1 to 2 of line 2 of tParts, ".project,8192"
      TestAssert "and the engine's own is gone", FileOf(tBits & ".engine") contains "the part .project" and not (tApp contains "the part .project")
      TestAssertIs "what the program says of its resources", NumberAt(tApp, 64 + 24 + item tNumber of "112,128", 4), item 2 of line 3 of tParts
      put ResourcesOf(tApp) into tResources
      TestAssertIs "the resources that it had", tResources["ABC/1/1033"] & slash & tResources["10/1/1033"], "named/what was there"
      TestAssertIs "the version of the file", NumberAt(tResources["16/1/1033"], 48, 4) && NumberAt(tResources["16/1/1033"], 52, 4), 2 * 65536 + 3 && 4 * 65536 + 5
      TestAssert "what the app is", tResources["16/1/1033"] contains textEncode("What the app is", "UTF-16LE")
   end repeat
end TestWindowsAppsByProcessor

-- An installer has what it installs before its stack, whatever the order in its engine is
on TestWindowsInstallers
   local tDone, tMore, tCase, tNumber, tApp, tParts, tPart, tResources
   WriteStack
   WriteFile "payload", "a payload of this length"
   put sFolder & "/payload" into tMore["payload"]
   ToMake "before", Program(64, ".text,.payload,.project,.rsrc"), tMore
   ToMake "after", Program(32, ".text,.project,.payload,.rsrc"), tMore
   -- one with none has what its engine has
   ToMake "without", Program(64, ".text,.payload,.project,.rsrc")
   put AllDone() into tDone
   repeat for each item tCase in "before,after,without"
      add 1 to tNumber
      TestAssertIs "an installer, payload" && tCase, tDone[tNumber], empty
      put FileOf(tCase) into tApp
      put PartsOf(tApp) into tParts
      TestAssertIs "the first part", line 1 of tParts, ".text,4096,4096,1024"
      put line 2 of tParts into tPart
      TestAssertIs "then the payload", tPart, ".payload,8192,4096,5120"
      if tCase is "without" then
         TestAssertIs "which is the engine's", byte 5121 to 5137 of tApp, "the part .payload"
      else
         TestAssertIs "which is what it installs", byte 5125 to 5148 of tApp, "a payload of this length"
      end if
      TestAssertIs "then the stack", item 1 to 2 of line 3 of tParts, ".project,12288"
      put ResourcesOf(tApp) into tResources
      TestAssertIs "then the resources", item 1 of line 4 of tParts & slash & tResources["10/1/1033"], ".rsrc/what was there"
   end repeat
end TestWindowsInstallers

on TestWindowsAppsOfOtherFiles
   local tDone, tCase, tOptions, tNumber, tMore
   WriteStack
   repeat for each line tCase in "magic,ZM" & return & "mark,NE" & return & "kind,263" & return & "at,100000"
      put empty into tOptions
      put item 2 of tCase into tOptions[item 1 of tCase]
      ToMake tCase, Program(64, empty, tOptions)
   end repeat
   ToMake "one part", Program(64, ".rsrc")
   ToMake "no resources", Program(64, ".text,.project")
   ToMake "no place for a stack", Program(32, ".text,.rsrc")
   ToMake "no beginning", "MZ"
   ToMake "only the first mark", byte 1 to 70 of Program(32)
   ToMake "half of the head", byte 1 to 100 of Program(64)
   ToMake "half of the list", byte 1 to 340 of Program(64)
   ToMake "nothing", empty
   put AllDone() into tDone
   repeat with tNumber = 1 to the number of elements of tDone
      TestAssertIs "a file that is no engine, number" && tNumber, tDone[tNumber], "invalid windows standalone engine file"
   end repeat

   put sFolder & "/Little.livecodescript" into tMore["payload"]
   ToMake "app", Program(64), tMore
   put empty into tMore
   put sFolder & "/nothing" into tMore["docicon"]
   ToMake "app", Program(64), tMore
   put sFolder & "/Little.livecodescript" into tMore["docicon"]
   ToMake "app", Program(64), tMore
   put empty into tMore
   put sFolder & "/nothing/app" into tMore["output"]
   ToMake "app", Program(64), tMore
   put sFolder & "/nothing" into tMore["engine"]
   ToMake "app", Program(64), tMore
   put AllDone() into tDone
   TestAssertIs "an installer of an engine for apps", tDone[1], "invalid windows installer engine file"
   TestAssertIs "no icon for its documents", tDone[2], "could not load doc icon"
   TestAssertIs "a file that is no icon", tDone[3], "could not load doc icon"
   TestAssertIs "no place to go", tDone[4], "could not open output file"
   TestAssertIs "no engine", tDone[5], "could not open standalone engine file"
end TestWindowsAppsOfOtherFiles

-- A picture of an icon, as it is in the list of them: its width, height and number of colours, its bits and its size
private function IconOf pWidth, pBits, pBytes
   local tIcon
   put pWidth into tIcon["width"]
   put pBits into tIcon["bits"]
   put pBytes into tIcon["bytes"]
   return tIcon
end IconOf

private function InAList pIcon
   return LeastFirst(pIcon["width"],1) & LeastFirst(pIcon["width"],1) & LeastFirst(16,1) & Zeros(1) & LeastFirst(1,2) & \
         LeastFirst(pIcon["bits"],2) & LeastFirst(the number of bytes of pIcon["bytes"],4)
end InAList

-- A file of these icons
private function IconFile pIcons
   local tHead, tBytes, tNumber, tHowMany
   put the number of elements of pIcons into tHowMany
   put Zeros(2) & LeastFirst(1,2) & LeastFirst(tHowMany,2) into tHead
   repeat with tNumber = 1 to tHowMany
      put InAList(pIcons[tNumber]) & LeastFirst(6 + 16 * tHowMany + the number of bytes of tBytes, 4) after tHead
      put pIcons[tNumber]["bytes"] after tBytes
   end repeat
   return tHead & tBytes
end IconFile

-- The app gets its icon as number 111, the one of its documents as 112, and their pictures come after those of the engine
on TestWindowsAppsWithIcons
   local tDone, tBits, tNumber, tMore, tIcons, tResources, tApp
   WriteStack
   put IconOf(16, 4, "sixteen") into tIcons[1]
   put IconOf(32, 32, "the picture of thirty-two") into tIcons[2]
   WriteFile "app.ico", IconFile(tIcons)
   put empty into tIcons
   put IconOf(48, 8, "a document") into tIcons[1]
   WriteFile "doc.ico", IconFile(tIcons)
   WriteFile "app.manifest", "<assembly>what Windows is to know</assembly>"
   put sFolder & "/app.ico" into tMore["appicon"]
   put sFolder & "/doc.ico" into tMore["docicon"]
   put sFolder & "/app.manifest" into tMore["manifest"]
   ToMake "32", Program(32), tMore
   ToMake "64", Program(64), tMore
   -- an app that has icons gets others
   delete variable tMore["docicon"]
   delete variable tMore["manifest"]
   put sFolder & "/doc.ico" into tMore["appicon"]
   put sFolder & "/64" into tMore["engine"]
   ToMake "again", empty, tMore
   put AllDone() into tDone
   repeat for each item tBits in "32,64"
      add 1 to tNumber
      TestAssertIs "an app of" && tBits && "bits with icons", tDone[tNumber], empty
      put FileOf(tBits) into tApp
      put ResourcesOf(tApp) into tResources
      TestAssertIs "the icon of the app", Hex(tResources["14/111/1033"]), \
            Hex(Zeros(2) & LeastFirst(1,2) & LeastFirst(2,2) & InAList(IconOf(16, 4, "sixteen")) & LeastFirst(1,2) & \
            InAList(IconOf(32, 32, "the picture of thirty-two")) & LeastFirst(2,2))
      TestAssertIs "its pictures", tResources["3/1/1033"] & slash & tResources["3/2/1033"], "sixteen/the picture of thirty-two"
      TestAssertIs "the icon of its documents", Hex(tResources["14/112/1033"]), \
            Hex(Zeros(2) & LeastFirst(1,2) & LeastFirst(1,2) & InAList(IconOf(48, 8, "a document")) & LeastFirst(3,2))
      TestAssertIs "its picture", tResources["3/3/1033"], "a document"
      TestAssertIs "the manifest", tResources["24/1/1033"], "<assembly>what Windows is to know</assembly>"
      TestAssertIs "the resources that it had", tResources["ABC/1/1033"] & slash & tResources["10/1/1033"], "named/what was there"
   end repeat
   TestAssertIs "an app with another icon", tDone[3], empty
   put FileOf("again") into tApp
   put ResourcesOf(tApp) into tResources
   TestAssertIs "its icon", Hex(tResources["14/111/1033"]), \
         Hex(Zeros(2) & LeastFirst(1,2) & LeastFirst(1,2) & InAList(IconOf(48, 8, "a document")) & LeastFirst(4,2))
   TestAssertIs "its new picture", tResources["3/4/1033"], "a document"
   TestAssertIs "the icon of its documents stays", tResources["3/3/1033"] & slash & the number of bytes of tResources["14/112/1033"], "a document/20"
end TestWindowsAppsWithIcons

on TestWindowsAppsWithDamagedIcons
   local tDone, tMore, tIcons, tCase, tFile, tNumber
   WriteStack
   put IconOf(16, 4, "sixteen") into tIcons[1]
   put IconFile(tIcons) into tFile
   WriteFile "half a head", byte 1 to 4 of tFile
   WriteFile "half a list", byte 1 to 12 of tFile
   WriteFile "half a picture", byte 1 to -3 of tFile
   WriteFile "more than there are", byte 1 to 4 of tFile & LeastFirst(40000,2) & byte 7 to -1 of tFile
   repeat for each item tCase in "half a head,half a list,half a picture,more than there are,no file"
      put empty into tMore
      put sFolder & slash & tCase into tMore["appicon"]
      ToMake "app", Program(64), tMore
   end repeat
   put empty into tMore
   put sFolder & "/no file" into tMore["manifest"]
   ToMake "app", Program(64), tMore
   put AllDone() into tDone
   repeat for each item tCase in "half a head,half a list,half a picture,more than there are,no file"
      add 1 to tNumber
      TestAssertIs "an icon with" && tCase, tDone[tNumber], "could not load app icon"
   end repeat
   TestAssertIs "no manifest", tDone[6], "could not load manifest"
end TestWindowsAppsWithDamagedIcons

private command ToSign pInput, pOutput, pMore
   local tApp, tKey
   put "sign windows" into tApp["what"]
   put sFolder & slash & pInput into tApp["input"]
   put sFolder & slash & pOutput into tApp["output"]
   put sFolder & "/key" into tApp["privatekey"]
   put sFolder & "/certificate" into tApp["certificate"]
   repeat for each key tKey in pMore
      put pMore[tKey] into tApp[tKey]
   end repeat
   ToDo tApp
end ToSign

private command WriteKeys
   WriteFile "key", base64Decode(kKey)
   WriteFile "certificate", base64Decode(kCertificate)
   WriteFile "other", base64Decode(kOtherCertificate)
   WriteFile "none", base64Decode(kNoCertificate)
   WriteFile "32", Program(32)
   WriteFile "64", Program(64)
end WriteKeys

-- The signature of a program, which comes after all of it: it says how long it is, and what
-- it is in four more bytes. The program says where it is
private function SignatureOf pProgram, pBits
   local tAt
   put 64 + item (pBits / 32) of "152,168" into tAt
   return byte NumberAt(pProgram, tAt, 4) + 9 to NumberAt(pProgram, tAt, 4) + NumberAt(pProgram, tAt + 4, 4) of pProgram
end SignatureOf

-- Without the zeros that fill it up: it begins with how long the rest of it is
private function LessItsEnd pSignature
   return byte 1 to 4 + 256 * byteToNum(byte 3 of pSignature) + byteToNum(byte 4 of pSignature) of pSignature
end LessItsEnd

on TestWindowsAppsAreSigned
   local tDone, tMore, tBits, tSigned, tSignature, tNumber
   WriteKeys
   put "What is signed" into tMore["description"]
   put "https://example.org/app" into tMore["url"]
   ToSign "32", "32 signed", tMore
   ToSign "64", "64 signed", tMore
   -- and once more, in place of the signature that is there
   ToSign "32 signed", "32 signed again", tMore
   ToSign "64 signed", "64 signed again"
   put AllDone() into tDone
   repeat for each item tBits in "32,64"
      add 1 to tNumber
      TestAssertIs "a program of" && tBits && "bits is signed", tDone[tNumber], empty
      TestAssertIs "again", tDone[tNumber + 2], empty
      put FileOf(tBits & " signed") into tSigned
      TestAssert "what it does is what it was", byte 1025 to the number of bytes of FileOf(tBits) of tSigned is byte 1025 to -1 of FileOf(tBits)
      put SignatureOf(tSigned, tBits) into tSignature
      TestAssert "who has signed it", tSignature contains "OXT test"
      TestAssert "what is signed", tSignature contains textEncode("What is signed", "UTF-16BE")
      TestAssert "where more is said", tSignature contains "https://example.org/app"
      put FileOf(tBits & " signed again") into tSigned
      put SignatureOf(tSigned, tBits) into tSignature
      TestAssert "who has signed it again", tSignature contains "OXT test"
      TestAssertIs "what is signed again", tSignature contains textEncode("What is signed", "UTF-16BE"), tBits is 32
      TestAssert "in place of the first time", the number of bytes of tSigned <= the number of bytes of FileOf(tBits & " signed")
   end repeat
end TestWindowsAppsAreSigned

-- Another computer says when it was signed: the script is asked to send for that, as for any
-- address. (What it answers here is the signature of another program)
on TestWindowsSignatureWithATime
   local tDone, tMore, tSigned, tMark, tHex
   WriteKeys
   ToSign "32", "32 signed"
   put AllDone() into tDone
   TestAssertIs "a program is signed", tDone[1], empty
   WriteFile "answer", base64Encode(LessItsEnd(SignatureOf(FileOf("32 signed"), 32)))
   WriteFile "no answer", "nothing that has been signed"
   put "test:" & sFolder & "/answer" into tMore["timestamper"]
   ToSign "64", "64 with time", tMore
   put "test:" & sFolder & "/no answer" into tMore["timestamper"]
   ToSign "64", "64 without", tMore
   put "test:" & sFolder & "/nothing" into tMore["timestamper"]
   ToSign "64", "64 without", tMore
   put AllDone() into tDone
   TestAssertIs "with the time", tDone[1], empty
   put FileOf("64 with time") into tSigned
   -- the name of a signature of a signature, which is the number 1.2.840.113549.1.9.6
   put binaryEncode("H*", "06092a864886f70d010906") into tMark
   TestAssert "the other signature is in it", SignatureOf(tSigned, 64) contains tMark
   TestAssert "and not without", not (SignatureOf(FileOf("32 signed"), 32) contains tMark)
   put FileOf("asked") into tHex
   TestAssertIs "what the other computer is asked begins as one of these does", byte 1 of base64Decode(line 1 of tHex), numToByte(48)
   TestAssertIs "an answer that is none", tDone[2], "invalid timestamp returned"
   TestAssertIs "no answer", tDone[3], "unable to contact timestamping authority"
   TestAssertIs "how often it is asked", the number of lines of FileOf("asked"), 1 + 1 + 5
end TestWindowsSignatureWithATime

on TestWindowsAppsThatCannotBeSigned
   local tDone, tMore, tProgram
   WriteKeys
   put sFolder & "/other" into tMore["certificate"]
   ToSign "32", "signed", tMore
   put sFolder & "/none" into tMore["certificate"]
   ToSign "32", "signed", tMore
   ToSign "nothing", "signed"
   ToSign "32", "nothing/signed"
   -- a signature that is said to be where none is
   put Program(32) into tProgram
   put LeastFirst(2000,4) & LeastFirst(100,4) into byte 64 + 153 to 64 + 160 of tProgram
   WriteFile "wrong", tProgram
   ToSign "wrong", "signed"
   WriteFile "cut", byte 1 to 200 of Program(32)
   ToSign "cut", "signed"
   WriteFile "cut 2", byte 1 to 40 of Program(32)
   ToSign "cut 2", "signed"
   put AllDone() into tDone
   TestAssertIs "with a certificate for another key", tDone[1], "private key does not match certificate"
   TestAssertIs "with no certificate in the file", tDone[2], "certificate chain empty"
   TestAssertIs "no program", tDone[3], "could not open standalone engine file"
   TestAssertIs "no place to go", tDone[4], "could not open output file"
   TestAssert "a program with its signature in a wrong place", tDone[5] is not empty
   TestAssertIs "part of a program", tDone[6], "invalid windows standalone engine file"
   TestAssertIs "less of it", tDone[7], "invalid windows standalone engine file"
end TestWindowsAppsThatCannotBeSigned
