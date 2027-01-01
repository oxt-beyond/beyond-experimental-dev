script "CoreDevelopmentMacApps"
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


-- Apps for the Mac, which the engine of the IDE makes of an engine and a
-- stack on every system. Each test runs a part of _mac-apps.livecodescript in
-- that engine, which is next to that of the apps where the tests run in the
-- folder of a build, and compares what it says. The commands of a program are
-- written as their numbers; "+" is how far something has moved.

local sFound

private command RunPart pPart
   local tEngine, tStack, tOutput, tLine, tFolder
   TestSkipIfNot "platform", "Linux"
   TestSkipIfNot "environment", "command line"
   TestSkipIfNot "shell"
   put the address into tEngine
   set the itemDelimiter to ":"
   delete item 1 of tEngine
   set the itemDelimiter to slash
   put "LiveCode-Community" into item -1 of tEngine
   if there is no file tEngine then
      throw "SKIP there is no engine of the IDE here"
   end if
   put the effective filename of me into tStack
   put "_mac-apps.livecodescript" into item -1 of tStack
   put TestMakeFolder() into tFolder
   get shell(format("\"%s\" -ui \"%s\" %s \"%s\" 2>/dev/null", tEngine, tStack, pPart, tFolder))
   put it into tOutput
   TestRemoveFolder tFolder
   put empty into sFound
   set the itemDelimiter to tab
   repeat for each line tLine in tOutput
      put textDecode(urlDecode(item 2 of tLine), "UTF-8") into sFound[item 1 of tLine]
   end repeat
   TestAssertIs "the part" && pPart && "has no error", sFound["error"], empty
end RunPart

private command ExpectFound pName, pExpected
   TestAssertIs pName, sFound[pName], pExpected
end ExpectFound

-- what follows the stack moves, and what points to it
on TestMacAppOneProcessor
   RunPart "OneProcessor"
   ExpectFound "intel32", empty
   ExpectFound "intel32 moved", "12" & return & "1 __PROJECT,8192,+12288,8192,+12288,7,7,1,0,8192,+12288,8192,0,0,0,0,0,0" & return \
         & "1 __LINKEDIT,+12288,64,+12288,64,7,7,0,0" & return & "2,+12288,1,+12288,8" & return \
         & "11,0,1,1,1,2,1,+12288,1,+12288,1,+12288,1,+12288,1,+12288,1,+12288,1" & return & "22,+12288,1" \
         & return & "27 0123456789abcdef" & return & "5,1,1,7" & return & "29,+12288,4" & return \
         & "34,+12288,4,+12288,4,+12288,4,+12288,4,+12288,4" & return & "38,+12288,4" & return & "41,+12288,4" \
         & return & "36,657664,657920"
   ExpectFound "intel32 stack", "true"
   ExpectFound "intel32 before it", "the payload"
   ExpectFound "intel32 after it", "what follows"
   ExpectFound "intel64", empty
   ExpectFound "intel64 moved", "12" & return \
         & "25 __PROJECT,8192,0,+12288,0,8192,0,+12288,0,7,7,1,0,8192,0,+12288,0,8192,0,0,0,0,0,0,0" & return \
         & "25 __LINKEDIT,+12288,0,64,0,+12288,0,64,0,7,7,0,0" & return & "2,+12288,1,+12288,8" & return \
         & "11,0,1,1,1,2,1,+12288,1,+12288,1,+12288,1,+12288,1,+12288,1,+12288,1" & return & "22,+12288,1" \
         & return & "27 0123456789abcdef" & return & "5,1,1,7" & return & "29,+12288,4" & return \
         & "34,+12288,4,+12288,4,+12288,4,+12288,4,+12288,4" & return & "38,+12288,4" & return & "41,+12288,4" \
         & return & "36,657664,657920"
   ExpectFound "intel64 stack", "true"
   ExpectFound "intel64 before it", "the payload"
   ExpectFound "intel64 after it", "what follows"
   ExpectFound "arm64", empty
   ExpectFound "arm64 moved", "12" & return \
         & "25 __PROJECT,8192,0,+12288,0,8192,0,+12288,0,7,7,1,0,8192,0,+12288,0,8192,0,0,0,0,0,0,0" & return \
         & "25 __LINKEDIT,+12288,0,64,0,+12288,0,64,0,7,7,0,0" & return & "2,+12288,1,+12288,8" & return \
         & "11,0,1,1,1,2,1,+12288,1,+12288,1,+12288,1,+12288,1,+12288,1,+12288,1" & return & "22,+12288,1" \
         & return & "27 0123456789abcdef" & return & "5,1,1,7" & return & "29,+12288,4" & return \
         & "34,+12288,4,+12288,4,+12288,4,+12288,4,+12288,4" & return & "38,+12288,4" & return & "41,+12288,4" \
         & return & "36,657664,657920"
   ExpectFound "arm64 stack", "true"
   ExpectFound "arm64 before it", "the payload"
   ExpectFound "arm64 after it", "what follows"
end TestMacAppOneProcessor

-- an app with other data before its stack
on TestMacAppWithOtherData
   RunPart "WithOtherData"
   ExpectFound "deployed", empty
   ExpectFound "its size and the data", "19 some other data"
   ExpectFound "deployed without", empty
   ExpectFound "the stack", "true"
   ExpectFound "after the stack", "what follows"
   -- the other data and the stack have another size each, and the stack another place
   ExpectFound "moved", "12" & return \
         & "25 __PAYLOAD,4096,0,+12288,0,4096,0,+12288,0,7,7,1,0,4096,0,+12288,0,4096,0,0,0,0,0,0,0" & return \
         & "25 __PROJECT,+12288,0,+12288,0,+12288,0,+12288,0,7,7,1,0,+12288,0,+12288,0,+12288,0,0,0,0,0,0,0" & return \
         & "25 __LINKEDIT,+24576,0,64,0,+24576,0,64,0,7,7,0,0"
   ExpectFound "intel32 deployed", empty
   ExpectFound "intel32 moved", "12" & return \
         & "1 __PAYLOAD,4096,+12288,4096,+12288,7,7,1,0,4096,+12288,4096,0,0,0,0,0,0" & return \
         & "1 __PROJECT,+12288,+12288,+12288,+12288,7,7,1,0,+12288,+12288,+12288,0,0,0,0,0,0" & return \
         & "1 __LINKEDIT,+24576,64,+24576,64,7,7,0,0"
end TestMacAppWithOtherData

-- the oldest system that an app is for, and its number
on TestMacAppVersionAndNumber
   RunPart "VersionAndNumber"
   ExpectFound "one version", empty
   ExpectFound "its number", "36,721409,657920"
   ExpectFound "has its own identity", "true"
   ExpectFound "by processor", empty
   ExpectFound "its number by processor", "36,659200,657920"
   ExpectFound "of another processor", empty
   ExpectFound "its number as it was", "36,657664,657920"
   ExpectFound "no identity", "invalid uuid"
end TestMacAppVersionAndNumber

-- an engine for more than one processor
on TestMacAppMoreProcessors
   RunPart "MoreProcessors"
   ExpectFound "all", empty
   ExpectFound "its programs", "7,4096,24640" & return & "16777223,32768,24640" & return & "16777228,61440,24640"
   ExpectFound "program 7", "true"
   ExpectFound "program 16777223", "true"
   ExpectFound "program 16777228", "true"
   ExpectFound "two of them", empty
   ExpectFound "the two programs", "16777223,4096,24640" & return & "16777228,32768,24640"
   ExpectFound "one of them", empty
   ExpectFound "the one program", "7,4096,24640"
   ExpectFound "no such processor", "an error"
end TestMacAppMoreProcessors

-- the first Macs that had both: an engine for each in a file of its own
on TestMacAppPowerPCAndIntel
   RunPart "PowerPCAndIntel"
   ExpectFound "powerpc", empty
   ExpectFound "powerpc moved", "12" & return & "1 __PROJECT,8192,+12288,8192,+12288,7,7,1,0,8192,+12288,8192,0,0,0,0,0,0" & return \
         & "1 __LINKEDIT,+12288,64,+12288,64,7,7,0,0" & return & "2,+12288,1,+12288,8" & return \
         & "11,0,1,1,1,2,1,+12288,1,+12288,1,+12288,1,+12288,1,+12288,1,+12288,1" & return & "22,+12288,1" \
         & return & "27 0123456789abcdef" & return & "5,1,1,7"
   ExpectFound "powerpc after it", "what follows"
   ExpectFound "both", empty
   ExpectFound "the programs", "18,4096,24640" & return & "7,32768,24640"
   ExpectFound "the first has moved as before", "12" & return & "1 __PROJECT,8192,+12288,8192,+12288,7,7,1,0,8192,+12288,8192,0,0,0,0,0,0" & return \
         & "1 __LINKEDIT,+12288,64,+12288,64,7,7,0,0" & return & "2,+12288,1,+12288,8" & return \
         & "11,0,1,1,1,2,1,+12288,1,+12288,1,+12288,1,+12288,1,+12288,1,+12288,1" & return & "22,+12288,1" \
         & return & "27 0123456789abcdef" & return & "5,1,1,7"
   ExpectFound "the second", "12" & return & "1 __PROJECT,8192,+12288,8192,+12288,7,7,1,0,8192,+12288,8192,0,0,0,0,0,0" & return \
         & "1 __LINKEDIT,+12288,64,+12288,64,7,7,0,0" & return & "2,+12288,1,+12288,8" & return \
         & "11,0,1,1,1,2,1,+12288,1,+12288,1,+12288,1,+12288,1,+12288,1,+12288,1" & return & "22,+12288,1" \
         & return & "27 0123456789abcdef" & return & "5,1,1,7" & return & "29,+12288,4" & return \
         & "34,+12288,4,+12288,4,+12288,4,+12288,4,+12288,4" & return & "38,+12288,4" & return & "41,+12288,4" \
         & return & "36,657664,657920"
   ExpectFound "intel", empty
   ExpectFound "intel moved", "true"
end TestMacAppPowerPCAndIntel

-- what is no engine for an app
on TestMacAppNoEngines
   RunPart "NoEngines"
   ExpectFound "nothing in it", "invalid mac/ios standalone engine file"
   ExpectFound "no program", "invalid mac/ios standalone engine file"
   ExpectFound "a library", "invalid mac/ios standalone engine file"
   ExpectFound "no commands", "invalid mac/ios standalone engine file"
   ExpectFound "half a command", "invalid mac/ios standalone engine file"
   ExpectFound "for a phone", "invalid mac/ios standalone engine file"
   ExpectFound "with no window", "invalid mac/ios standalone engine file"
   ExpectFound "no place for a stack", "invalid mac/ios standalone engine file"
   ExpectFound "nothing after it", "invalid mac/ios standalone engine file"
   ExpectFound "more after it", "invalid mac/ios standalone engine file"
   ExpectFound "a command nobody knows", "invalid mac/ios standalone engine file"
   ExpectFound "no place for other data", "true"
   ExpectFound "no other data", "could not open payload file"
   ExpectFound "no stack", "could not open stackfile"
   ExpectFound "no such engine", "could not open standalone engine file"
   ExpectFound "nowhere to write", "could not open output file"
end TestMacAppNoEngines

-- what is made for phones and for the web
on TestMacAppOtherSystems
   RunPart "OtherSystems"
   ExpectFound "ios", "ios deployment not supported on this platform"
   ExpectFound "ios in an app", "ios deployment not supported on this platform"
   ExpectFound "web", empty
   ExpectFound "its size", "true"
   ExpectFound "nowhere to write for the web", "could not open output file"
end TestMacAppOtherSystems

-- a part that is read from a program
on TestMacAppParts
   RunPart "Parts"
   ExpectFound "of the first of two", "the project"
   ExpectFound "of one of 32 bits", "the project"
   ExpectFound "of one that has none", empty
   ExpectFound "of no file", empty
end TestMacAppParts
