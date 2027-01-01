script "CoreFilesMacResources"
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

-- What scripts get from the file types, resource forks and resources of the
-- old Mac OS, which macOS still keeps: the fileType, resfile: URLs,
-- getResource, getResources, setResource, copyResource and deleteResource;
-- and what they say on other systems. These tests write down what the
-- engine does, odd answers too, so that a change to its file code that
-- would alter one shows up here.

local sFolder

on TestSetup
   TestSkipIfNot "write"
   put TestMakeFolder() into sFolder
end TestSetup

on TestTeardown
   TestRemoveFolder sFolder
end TestTeardown

-- What is in a URL, or the result when it is not empty: "(why)"
private function __Get pURL
   local tData, tResult
   put url pURL into tData
   put the result into tResult
   if tResult is not empty then
      return "(" & tResult & ")" & tData
   end if
   return tData
end __Get

-- The result of putting pData into a URL
private function __Put pData, pURL
   put pData into url pURL
   return the result
end __Put

private function __Shell pCommand
   return shell("cd '" & sFolder & "' && " & pCommand)
end __Shell

private function __File pName
   put "data" into url ("binfile:" & sFolder & slash & pName)
   return sFolder & slash & pName
end __File

-- Gives a file a resource fork with no resources in it
private command __MakeFork pFile
   local tHeader, tFork
   put binaryEncode("NNNN", 256, 256, 0, 30) into tHeader
   put tHeader into tFork
   repeat 60
      put binaryEncode("N", 0) after tFork
   end repeat
   put tHeader & binaryEncode("Nnnnnn", 0, 0, 0, 28, 30, 65535) after tFork
   put tFork into url ("resfile:" & pFile)
end __MakeFork

-- The result of each function, or what it gives when that is empty
private function __SetResource pFile, pType, pID, pName, pFlags, pValue
   local tValue, tResult
   put setResource(pFile, pType, pID, pName, pFlags, pValue) into tValue
   put the result into tResult
   if tResult is not empty then return "(" & tResult & ")" & tValue
   return tValue
end __SetResource

private function __GetResource pFile, pType, pName
   local tValue, tResult
   put getResource(pFile, pType, pName) into tValue
   put the result into tResult
   if tResult is not empty then return "(" & tResult & ")" & tValue
   return tValue
end __GetResource

private function __GetResources pFile, pType
   local tValue, tResult
   if pType is empty then
      put getResources(pFile) into tValue
   else
      put getResources(pFile, pType) into tValue
   end if
   put the result into tResult
   if tResult is not empty then return "(" & tResult & ")" & tValue
   return tValue
end __GetResources

private function __CopyResource pFrom, pTo, pType, pName, pNewID
   local tValue, tResult
   if pNewID is empty then
      put copyResource(pFrom, pTo, pType, pName) into tValue
   else
      put copyResource(pFrom, pTo, pType, pName, pNewID) into tValue
   end if
   put the result into tResult
   if tResult is not empty then return "(" & tResult & ")" & tValue
   return tValue
end __CopyResource

private function __DeleteResource pFile, pType, pName
   local tValue, tResult
   put deleteResource(pFile, pType, pName) into tValue
   put the result into tResult
   if tResult is not empty then return "(" & tResult & ")" & tValue
   return tValue
end __DeleteResource

--------------------------------------------------------------------------------

on TestResourcesOnOtherSystems
   local tFile
   TestSkipIfNot "platform", "Win32,Linux"
   put __File("file") into tFile
   TestAssertIs "setResource", __SetResource(tFile, "TEXT", 128, "name", "", "text"), "(not supported)"
   TestAssertIs "getResource", __GetResource(tFile, "TEXT", 128), "(not supported)"
   TestAssertIs "getResources", __GetResources(tFile), "(not supported)"
   TestAssertIs "copyResource", __CopyResource(tFile, tFile & "2", "TEXT", 128), "(not supported)"
   TestAssertIs "deleteResource", __DeleteResource(tFile, "TEXT", 128), "(not supported)"
   TestAssertIs "url resfile: read", __Get("resfile:" & tFile), "(not supported)"
   TestAssertIs "url resfile: written", __Put("x", "resfile:" & tFile), "not supported"
   TestAssertIs "the file is as it was", __Get("binfile:" & tFile), "data"
end TestResourcesOnOtherSystems

--------------------------------------------------------------------------------
-- The fileType: the creator and the type a new file gets

on TestFileType
   TestSkipIfNot "platform", "MacOS"
   TestAssertIs "the fileType is that of a text file", the fileType, "ttxtTEXT"
   put "x" into url ("binfile:" & sFolder & "/one")
   TestAssertIs "url binfile:", item 11 of files(sFolder, "detailed"), "ttxtTEXT"
   delete file (sFolder & "/one")
   set the fileType to "OXTbDATA"
   put "x" into url ("binfile:" & sFolder & "/two")
   TestAssertIs "url binfile:, the fileType set", item 11 of files(sFolder, "detailed"), "OXTbDATA"
   -- (on the disk the type comes first, and the creator after it)
   TestAssertIs "as the system has it", word 1 to 8 of __Shell("xattr -px com.apple.FinderInfo two"), "44 41 54 41 4F 58 54 62"
   set the fileType to "OTHRTYPE"
   put "y" into url ("binfile:" & sFolder & "/two")
   TestAssertIs "written again", item 11 of files(sFolder, "detailed"), "OXTbDATA"
   delete file (sFolder & "/two")
   open file (sFolder & "/three") for write
   close file (sFolder & "/three")
   TestAssertIs "open file", item 11 of files(sFolder, "detailed"), "OTHRTYPE"
   delete file (sFolder & "/three")
   get __Shell("touch four")
   TestAssertIs "a file that has none", item 11 of files(sFolder, "detailed"), empty
   delete file (sFolder & "/four")
   -- (what was in memory after a short one was taken with it)
   set the fileType to empty
   put "x" into url ("binfile:" & sFolder & "/five")
   TestAssertIs "the fileType empty", item 11 of files(sFolder, "detailed"), empty
   delete file (sFolder & "/five")
   set the fileType to "OXTb"
   put "x" into url ("binfile:" & sFolder & "/six")
   TestAssertIs "the fileType with no type", item 11 of files(sFolder, "detailed"), "OXTb"
end TestFileType

on TestStackFileType
   TestSkipIfNot "platform", "MacOS"
   TestAssertIs "the stackFileType", the stackFileType, "RevoRSTK"
   create invisible stack "MacResourcesStack"
   save stack "MacResourcesStack" as (sFolder & "/one.livecode")
   TestAssertIs "a stack has the stackFileType", item 11 of files(sFolder, "detailed"), "RevoRSTK"
   TestAssertIs "and no resource fork", item 3 of files(sFolder, "detailed"), 0
end TestStackFileType

--------------------------------------------------------------------------------
-- The resource fork

on TestResfileURLs
   local tFile
   TestSkipIfNot "platform", "MacOS"
   put __File("file") into tFile
   TestAssertIs "a file with none", __Get("resfile:" & tFile), "(can't open resource fork)"
   TestAssertIs "written", __Put("a resource fork", "resfile:" & tFile), empty
   TestAssertIs "read", __Get("resfile:" & tFile), "a resource fork"
   TestAssertIs "the data fork is as it was", __Get("binfile:" & tFile), "data"
   TestAssertIs "the system has it", __Shell("cat file/..namedfork/rsrc"), "a resource fork"
   TestAssertIs "its size in the detailed files", item 3 of files(sFolder, "detailed"), 15
   TestAssertIs "the size of the data fork", item 2 of files(sFolder, "detailed"), 4
   TestAssertIs "written shorter", __Put("fork", "resfile:" & tFile), empty
   TestAssertIs "is shorter", __Get("resfile:" & tFile), "fork"
   TestAssertIs "a file that is not there, read", __Get("resfile:" & tFile & "2"), "(can't open file)"
   TestAssertIs "a file that is not there, written", __Put("x", "resfile:" & tFile & "2"), "can't open file"
   TestAssertIs "is not made", files(sFolder), "file"
end TestResfileURLs

-- setResource and getResource take a type backwards on a Mac of today, whose
-- processors have the bytes of a number the other way round than the old
-- ones: "TEXT" is TXET in the file. The other functions take it as it is
on TestSetResource
   local tFile, tList
   TestSkipIfNot "platform", "MacOS"
   put __File("file") into tFile
   __MakeFork tFile
   TestAssertIs "none yet", __GetResources(tFile), empty
   TestAssertIs "setResource", __SetResource(tFile, "TEXT", 128, "first", "", "one"), empty
   TestAssertIs "setResource, another number", __SetResource(tFile, "TEXT", 129, "second", "", "two two"), empty
   TestAssertIs "setResource, with flags", __SetResource(tFile, "STR ", 200, "third", "PL", "three"), empty
   put "TXET,128,first,7," & return & return & "TXET,129,second,11," & return & return & " RTS,200,third,4,LP" & return into tList
   TestAssertIs "getResources", __GetResources(tFile), tList
   TestAssertIs "getResource, by number", __GetResource(tFile, "TEXT", 128), "one"
   TestAssertIs "getResource, by name", __GetResource(tFile, "TEXT", "second"), "two two"
   TestAssertIs "getResource, one made with the flag P has nothing in it", __GetResource(tFile, "STR ", 200), "(can't get resouce length.)"
   TestAssertIs "getResource, not there", __GetResource(tFile, "TEXT", 999), "(can't find specified resource)"
   TestAssertIs "setResource, there is one", __SetResource(tFile, "TEXT", 128, "new name", "", "changed"), empty
   TestAssertIs "is changed", __GetResource(tFile, "TEXT", 128), "changed"
   put "TXET,129,second,11," & return & return & "TXET,128,new name,11," & return & return & " RTS,200,third,4,LP" & return into tList
   TestAssertIs "getResources again", __GetResources(tFile), tList
   TestAssertIs "the data fork is as it was", __Get("binfile:" & tFile), "data"
end TestSetResource

on TestResourceTypes
   local tFile
   TestSkipIfNot "platform", "MacOS"
   put __File("file") into tFile
   __MakeFork tFile
   TestAssertIs "setResource of TEXT", __SetResource(tFile, "TEXT", 128, "first", "", "one"), empty
   TestAssertIs "setResource of TXET", __SetResource(tFile, "TXET", 129, "second", "", "two"), empty
   TestAssertIs "getResources of TEXT", __GetResources(tFile, "TEXT"), "TEXT,129,second,7," & return
   TestAssertIs "getResources of TXET", __GetResources(tFile, "TXET"), "TXET,128,first,7," & return
   -- (one of a file that an old Mac made, whose type is the right way round)
   TestAssertIs "getResource of TEXT", __GetResource(tFile, "TEXT", 129), "two"
   TestAssertIs "getResource of TEXT, by name", __GetResource(tFile, "TEXT", "second"), "two"
   TestAssertIs "getResource of TXET", __GetResource(tFile, "TXET", 129), "two"
   TestAssertIs "the same number both ways round: setResource", __SetResource(tFile, "TEXT", 129, "third", "", "three"), empty
   TestAssertIs "getResource is of the one setResource made", __GetResource(tFile, "TEXT", 129), "three"
   TestAssertIs "which goes", __DeleteResource(tFile, "TXET", 129), empty
   TestAssertIs "deleteResource of what setResource made", __DeleteResource(tFile, "TEXT", 128), "(can't find the resource specified)"
   TestAssertIs "deleteResource of TEXT", __DeleteResource(tFile, "TEXT", 129), empty
   TestAssertIs "deleteResource again", __DeleteResource(tFile, "TEXT", 129), "(can't find the resource specified)"
   TestAssertIs "deleteResource, by name", __DeleteResource(tFile, "TXET", "first"), empty
   TestAssertIs "none is left", __GetResources(tFile), empty
end TestResourceTypes

-- (What was in memory after a short one was taken with it, so that a resource was not
-- found again)
on TestResourceTypesThatAreTooShort
   local tFile
   TestSkipIfNot "platform", "MacOS"
   put __File("file") into tFile
   __MakeFork tFile
   repeat for each item tType in "A,AB,ABC"
      TestAssertIs "setResource of '" & tType & "'", __SetResource(tFile, tType, 128, "first", "", "one" && tType), empty
   end repeat
   repeat for each item tType in "A,AB,ABC"
      TestAssertIs "getResource of '" & tType & "'", __GetResource(tFile, tType, 128), "one" && tType
   end repeat
end TestResourceTypesThatAreTooShort

-- (For a file with no resource fork these made a file beside it, whose name
-- was the file's whole path with : for /, and what setResource set went into
-- that one)
on TestGetResourcesOfAFileWithoutAFork
   local tFile
   TestSkipIfNot "platform", "MacOS"
   put __File("file") into tFile
   TestAssertIs "getResources", __GetResources(tFile), empty
   TestAssertIs "getResource", __GetResource(tFile, "TEXT", 1), "(can't find specified resource)"
   TestAssertIs "makes no file", files(sFolder), "file"
   TestAssertIs "nor a resource fork", item 3 of files(sFolder, "detailed"), 0
end TestGetResourcesOfAFileWithoutAFork

on TestSetResourceOfAFileWithoutAFork
   local tFile
   TestSkipIfNot "platform", "MacOS"
   put __File("file") into tFile
   TestAssertIs "the result", __SetResource(tFile, "TEXT", 128, "name", "", "value"), empty
   TestAssertIs "makes no file", files(sFolder), "file"
   TestAssert "the file has a resource fork", item 3 of files(sFolder, "detailed") > 0
   TestAssertIs "with the resource", __GetResource(tFile, "TEXT", 128), "value"
   TestAssertIs "again", __SetResource(tFile, "TEXT", 128, "name", "", "changed"), empty
   TestAssertIs "is changed", __GetResource(tFile, "TEXT", 128), "changed"
   TestAssertIs "the data fork is as it was", __Get("binfile:" & tFile), "data"
end TestSetResourceOfAFileWithoutAFork

on TestResourcesOfAFileThatIsNotThere
   local tFile
   TestSkipIfNot "platform", "MacOS"
   put sFolder & "/nofile" into tFile
   TestAssertIs "getResources", __GetResources(tFile), "(can't open file)"
   TestAssertIs "setResource", __SetResource(tFile, "TEXT", 1, "n", "", "v"), "(can't open file)"
   TestAssertIs "copyResource", __CopyResource(tFile, __File("file"), "TEXT", 1), "(can't open file)"
   TestAssertIs "is not made", files(sFolder), "file"
end TestResourcesOfAFileThatIsNotThere

on __SetWithoutANumber pFile
   get setResource(pFile, "TEXT", "", "name", "", "value")
end __SetWithoutANumber

on __SetWithoutAName pFile
   get setResource(pFile, "TEXT", 128, "", "", "value")
end __SetWithoutAName

on TestSetResourceNeedsANumberAndAName
   local tFile
   TestSkipIfNot "platform", "MacOS"
   put __File("file") into tFile
   __MakeFork tFile
   TestAssertThrow "no number", "__SetWithoutANumber", the long id of me, "EE_RESOURCES_BADPARAM", tFile
   TestAssertThrow "no name", "__SetWithoutAName", the long id of me, "EE_RESOURCES_BADPARAM", tFile
   TestAssertIs "none is made", __GetResources(tFile), empty
end TestSetResourceNeedsANumberAndAName

on TestCopyResource
   local tFrom, tTo
   TestSkipIfNot "platform", "MacOS"
   put __File("from") into tFrom
   put __File("to") into tTo
   __MakeFork tFrom
   __MakeFork tTo
   -- (TEXT in the file: see TestSetResource)
   TestAssertIs "the first is made", __SetResource(tFrom, "TXET", 128, "first", "", "one"), empty
   TestAssertIs "the second is made", __SetResource(tFrom, "TXET", 129, "second", "", "two"), empty
   TestAssertIs "by number", __CopyResource(tFrom, tTo, "TEXT", 128), empty
   TestAssertIs "by name, to a new number", __CopyResource(tFrom, tTo, "TEXT", "second", 300), empty
   TestAssertIs "not there", __CopyResource(tFrom, tTo, "TEXT", 999), "(can't find the resource specified)"
   TestAssertIs "the copies", __GetResources(tTo), "TEXT,128,first,7," & return & return & "TEXT,300,second,7," & return
   TestAssertIs "what is in the first", __GetResource(tTo, "TXET", 128), "one"
   TestAssertIs "what is in the second", __GetResource(tTo, "TXET", 300), "two"
   TestAssertIs "the first file has them still", __GetResources(tFrom), "TEXT,128,first,7," & return & return & "TEXT,129,second,7," & return
   put __File("all") into tTo
   __MakeFork tTo
   TestAssertIs "all of them", __CopyResource(tFrom, tTo, "", ""), empty
   TestAssertIs "all are there", __GetResources(tTo), __GetResources(tFrom)
   TestAssertIs "what is in one of them", __GetResource(tTo, "TEXT", "second"), "two"
   -- (It got whatever number was in memory)
   put __File("named") into tTo
   __MakeFork tTo
   TestAssertIs "by name, with no new number", __CopyResource(tFrom, tTo, "TEXT", "second"), empty
   TestAssertIs "has the number that it had", __GetResources(tTo), "TEXT,129,second,7," & return
end TestCopyResource

-- A name has 255 characters at the most in such a file. (copyResource and deleteResource
-- ended the engine with a longer one)
on TestResourceNamesThatAreTooLong
   local tFile, tName, tSaid
   TestSkipIfNot "platform", "MacOS"
   put __File("file") into tFile
   __MakeFork tFile
   TestAssertIs "one is made", __SetResource(tFile, "TXET", 128, "first", "", "one"), empty
   repeat 256 times
      put "n" after tName
   end repeat
   repeat for each item tWhat in "getResource,copyResource,deleteResource"
      put false into tSaid
      try
         switch tWhat
            case "getResource"
               get getResource(tFile, "TEXT", tName)
               break
            case "copyResource"
               get copyResource(tFile, __File("to"), "TEXT", tName)
               break
            case "deleteResource"
               get deleteResource(tFile, "TEXT", tName)
               break
         end switch
      catch tError
         put true into tSaid
      end try
      TestAssert tWhat && "says so", tSaid
   end repeat
   TestAssertIs "the one is there still", __GetResources(tFile), "TEXT,128,first,7," & return
end TestResourceNamesThatAreTooLong

-- What a stack's file has in its resource fork is kept when it is saved
on TestSaveKeepsTheResourceFork
   local tPath, tFork
   TestSkipIfNot "platform", "MacOS"
   put sFolder & "/one.livecode" into tPath
   create invisible stack "MacResourcesStack"
   save stack "MacResourcesStack" as tPath
   __MakeFork tPath
   TestAssertIs "a resource is added", __SetResource(tPath, "TEXT", 128, "kept", "", "kept"), empty
   put __Get("resfile:" & tPath) into tFork
   save stack "MacResourcesStack"
   TestAssertIs "saved", the result, empty
   TestAssertIs "the fork is as it was", __Get("resfile:" & tPath), tFork
   TestAssertIs "the resource is in it", __GetResource(tPath, "TEXT", 128), "kept"
end TestSaveKeepsTheResourceFork
