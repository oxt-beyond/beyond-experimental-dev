script "FuzzImportLoader"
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

-- One case of tools/ci/fuzz_import.py: an engine with no UI opens a file
-- as a person's would, and reads what it made.
--
--   standalone-community -ui fuzz_import_loader.livecodescript KIND PATH
--
-- KIND "stack" or "fork": PATH is imported as a HyperCard stack (with its
-- resource fork beside it, for "fork"), then every card's controls are
-- counted, every picture's pixels read, and the first cards' fields read
-- as HTML, which is what draws them. KIND "oxtstack": PATH, a stack file
-- of the engine's own, is opened as a script opens one (its messages
-- locked: none of its scripts runs), then read in the same way, with its
-- own and its first cards' custom properties; a copy of it is shown, saved
-- in one of four formats and read again. KIND "image": PATH is put
-- into an image, and its size, pixels, text and mask are read. What it does is
-- written to stdout; an error is one more line (a damaged file may be
-- refused). Only a crash or a hang is a finding, so it ends with quit 0
-- either way.

on startup
   local tArgs, tCount, tKind, tPath, tOut
   put the commandArguments into tArgs
   put the number of elements of tArgs into tCount
   put tArgs[tCount - 1] into tKind
   put tArgs[tCount] into tPath
   lock messages
   try
      if tKind is "image" then
         put _Picture(tPath) into tOut
      else if tKind is "oxtstack" then
         put _OxtStack(tPath) into tOut
      else
         put _Stack(tPath) into tOut
      end if
   catch tError
      put "error" && line 1 of tError after tOut
   end try
   write tOut & return to stdout
   quit 0
end startup

private function _Stack pPath
   local tBefore, tNew, tOut, tStack
   put the mainStacks into tBefore
   import stack from file pPath
   put "result" && the result & return after tOut
   repeat for each line tStack in the mainStacks
      if tStack is among the lines of tBefore or tStack is "FuzzImportLoader" then
         next repeat
      end if
      put tStack into tNew
   end repeat
   if tNew is empty then
      return tOut & "no stack"
   end if
   return tOut & _Read(tNew)
end _Stack

private function _OxtStack pPath
   local tStack, tOut, tCard, tSet
   put the short name of stack pPath into tStack
   put _Read(tStack) into tOut
   repeat for each line tSet in (return & the customPropertySets of stack tStack)
      get the customProperties[tSet] of stack tStack
   end repeat
   repeat with tCard = 1 to min(the number of cards of stack tStack, 20)
      repeat for each line tSet in (return & the customPropertySets of card tCard of stack tStack)
         get the customProperties[tSet] of card tCard of stack tStack
      end repeat
   end repeat
   put ", properties read" after tOut

   -- a copy is opened with its card's controls, as a window's are. What the
   -- damage made can also be found when it is written: the format is one of
   -- the four that differ, by the file's length, so that a case is the same
   -- each time
   local tCopy, tFile, tFormat
   put item (1 + the number of bytes of url ("binfile:" & pPath) mod 4) of "8.1,7.0,5.5,2.7" into tFormat
   put pPath & ".saved" into tFile
   try
      -- a dialog's copy would wait until someone closes it
      if the style of stack tStack is not "topLevel" then
         set the style of stack tStack to "topLevel"
      end if
      clone stack tStack
      put it into tCopy
      put return & _Read(the short name of tCopy) after tOut
      save tCopy as tFile with format tFormat
      put ", saved in the format" && tFormat && the result after tOut
      delete tCopy
      put return & _Read(the short name of stack tFile) after tOut
   catch tError
      put return & "error" && line 1 of tError after tOut
   end try
   if there is a file tFile then
      delete file tFile
   end if
   return tOut
end _OxtStack

-- Every card's controls counted, every picture's pixels and the first
-- cards' fields as HTML read
private function _Read pStack
   local tOut, tCards, tCard, tImage, tField
   put the number of cards of stack pStack into tCards
   put "stack" && pStack & ", cards" && tCards & return after tOut
   repeat with tCard = 1 to tCards
      put the number of controls of card tCard of stack pStack & comma after tOut
   end repeat
   put return after tOut
   repeat with tImage = 1 to the number of images of stack pStack
      get the imageData of image tImage of stack pStack
   end repeat
   repeat with tCard = 1 to min(tCards, 20)
      repeat with tField = 1 to the number of fields of card tCard of stack pStack
         get the htmlText of field tField of card tCard of stack pStack
      end repeat
   end repeat
   return tOut & "read"
end _Read

private function _Picture pPath
   local tOut
   create stack "FuzzPicture"
   set the defaultStack to "FuzzPicture"
   create image "Picture"
   put url ("binfile:" & pPath) into image "Picture"
   put "result" && the result & return after tOut
   put "size" && the width of image "Picture" & comma & the height of image "Picture" & return after tOut
   get the imageData of image "Picture"
   put "pixels" && the number of bytes of it & return after tOut
   get the text of image "Picture"
   put "text" && the number of bytes of it & return after tOut
   get the maskData of image "Picture"
   return tOut & "read"
end _Picture
