script "CoreInterfaceStackLists"
/*
Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

-- What a stack keeps of texts and lists: its stackFiles, its externals, its
-- title, its documentFilename and its menubar. They are its own: a clone and a
-- stack that is read from a file have them as well, and keep them when the
-- other one is gone or gets others.

constant kStack = "StackLists"
constant kCopy = "StackListsCopy"

local sFile

on TestTeardown
   local tName
   repeat for each item tName in kStack & comma & kCopy
      if there is a stack tName then delete stack tName
   end repeat
   if sFile is not empty then
      if there is a file sFile then delete file sFile
      put empty into sFile
   end if
end TestTeardown

private command _MakeStack
   create invisible stack kStack
   set the defaultStack to kStack
end _MakeStack

private function _Some pCount
   local tList
   repeat with i = 1 to pCount
      put "Part" && i & comma & "parts/part" & i & ".livecode" & return after tList
   end repeat
   delete the last char of tList
   return tList
end _Some

on TestStackFiles
   local tList
   _MakeStack
   TestAssertIs "none at the start", the stackFiles of stack kStack, empty

   put _Some(3) into tList
   set the stackFiles of stack kStack to tList
   TestAssertIs "three", the stackFiles of stack kStack, tList
   set the stackFiles of stack kStack to _Some(1)
   TestAssertIs "one in their place", the stackFiles of stack kStack, _Some(1)
   set the stackFiles of stack kStack to empty
   TestAssertIs "none again", the stackFiles of stack kStack, empty

   -- (a line without a comma, or with nothing after it, is no stack's file)
   set the stackFiles of stack kStack to "a,b" & return & return & "c" & return & ",d" & return & "e," & return & "f,g,h"
   TestAssertIs "lines that are not whole", the stackFiles of stack kStack, "a,b" & return & ",d" & return & "f,g,h"
   set the stackFiles of stack kStack to "c" & return & return
   TestAssertIs "nothing but such lines", the stackFiles of stack kStack, empty

   set the stackFiles of stack kStack to numToCodepoint(0x4E00) & "," & numToCodepoint(0x4E01) & ".livecode"
   TestAssertIs "other letters", the stackFiles of stack kStack, numToCodepoint(0x4E00) & "," & numToCodepoint(0x4E01) & ".livecode"
end TestStackFiles

-- (The number of them was kept in two bytes)
on TestStackFilesMoreThan65535
   local tList
   _MakeStack
   put _Some(66000) into tList
   set the stackFiles of stack kStack to tList
   TestAssert "all of them are there", the stackFiles of stack kStack is tList
end TestStackFilesMoreThan65535

on TestListsOfAClone
   local tDocument
   _MakeStack
   set the stackFiles of stack kStack to _Some(2)
   set the externals of stack kStack to "one" & return & "two"
   set the title of stack kStack to "A title"
   -- (on Windows it gets the letter of the drive)
   set the documentFilename of stack kStack to "/a/document.txt"
   put the documentFilename of stack kStack into tDocument
   TestAssert "the documentFilename", tDocument ends with "/a/document.txt"
   create group "Bar"
   set the menubar of stack kStack to "Bar"

   clone stack kStack
   set the name of it to kCopy
   TestAssertIs "stackFiles", the stackFiles of stack kCopy, _Some(2)
   TestAssertIs "externals", the externals of stack kCopy, "one" & return & "two"
   TestAssertIs "title", the title of stack kCopy, "A title"
   TestAssertIs "menubar", the menubar of stack kCopy, "Bar"

   set the stackFiles of stack kCopy to "x,y"
   set the externals of stack kCopy to empty
   set the title of stack kCopy to "Another"
   set the menubar of stack kCopy to empty
   TestAssertIs "the stackFiles of the first", the stackFiles of stack kStack, _Some(2)
   TestAssertIs "the externals of the first", the externals of stack kStack, "one" & return & "two"
   TestAssertIs "the title of the first", the title of stack kStack, "A title"
   TestAssertIs "the documentFilename of the first", the documentFilename of stack kStack, tDocument
   TestAssertIs "the menubar of the first", the menubar of stack kStack, "Bar"

   delete stack kStack
   TestAssertIs "the stackFiles when the first is gone", the stackFiles of stack kCopy, "x,y"
   TestAssertIs "the title when the first is gone", the title of stack kCopy, "Another"
end TestListsOfAClone

on TestListsInAFile
   local tVersion, tFiles, tTitle
   repeat for each item tVersion in "5.5,7.0,8.1"
      _MakeStack
      put _Some(3) into tFiles
      put "A title" into tTitle
      if tVersion is not "5.5" then put space & numToCodepoint(0x4E00) after tTitle
      set the stackFiles of stack kStack to tFiles
      set the externals of stack kStack to "one" & return & "two"
      set the title of stack kStack to tTitle
      set the linkColor of stack kStack to "1,2,3"
      set the linkHiliteColor of stack kStack to "red"
      create group "Bar"
      set the menubar of stack kStack to "Bar"

      put the tempName into sFile
      save stack kStack as sFile with format tVersion
      TestAssertIs "saved" && tVersion, the result, empty
      delete stack kStack

      go invisible stack sFile
      TestAssertIs "stackFiles" && tVersion, the stackFiles of stack kStack, tFiles
      TestAssertIs "externals" && tVersion, the externals of stack kStack, "one" & return & "two"
      TestAssertIs "title" && tVersion, the title of stack kStack, tTitle
      TestAssertIs "linkColor" && tVersion, the linkColor of stack kStack, "1,2,3"
      TestAssertIs "linkHiliteColor" && tVersion, the linkHiliteColor of stack kStack, "red"
      TestAssertIs "menubar" && tVersion, the menubar of stack kStack, "Bar"
      delete stack kStack
      delete file sFile
      put empty into sFile
   end repeat
end TestListsInAFile
