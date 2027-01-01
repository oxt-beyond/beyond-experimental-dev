script "CoreFilesStackObjects"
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

-- Every property of every kind of object comes back from a stack file, in each
-- format that the engine writes, or is on the list of what that format does not
-- keep, which says what comes back in its place. The stack and the list are those
-- of lcs-input-files/stack-with-everything.livecodescript. (stack-formats has
-- the custom properties and the compact text of old files.)

local sFiles

on TestSetup
   start using stack TestGetInputFile("stack-with-everything.livecodescript")
end TestSetup

on TestTearDown
   local tFile
   if there is a stack "Everything" then
      delete stack "Everything"
   end if
   repeat for each element tFile in sFiles
      if there is a file tFile then
         delete file tFile
      end if
   end repeat
   put empty into sFiles
   stop using stack "StackWithEverything"
end TestTearDown

-- A file to save a stack in, deleted after the test
private function _TempFile
   local tFile
   put the tempName into tFile
   put tFile into sFiles[the number of elements of sFiles + 1]
   return tFile
end _TempFile

-- What the stack in the file pFile has. With another file, pSaveAs, the stack is
-- saved there again in the format of pFormat. Nothing when it cannot be read.
private function _Read pFile, pSaveAs, pFormat
   local tName, tHas, tError
   lock messages
   try
      put the short name of stack pFile into tName
      put WhatAStackHas(tName) into tHas
      if pSaveAs is not empty then
         save stack tName as pSaveAs with format pFormat
      end if
      delete stack tName
   catch tError
      TestDiagnostic "reading it:" && line 1 of tError
   end try
   unlock messages
   return tHas
end _Read

private function _Bytes pFile
   return URL ("binfile:" & pFile)
end _Bytes

private command _Diagnose pLines
   local tLine
   repeat for each line tLine in line 1 to 40 of pLines
      TestDiagnostic tLine
   end repeat
end _Diagnose

-- Says pWhat of a list of differences, which has to be empty
private command _NoneOf pWhat, pLines
   _Diagnose pLines
   TestAssert pWhat, pLines is empty
end _NoneOf

private command _TestFormat pFormat
   local tMade, tRead, tAgain, tFirst, tSecond, tThird
   local tNotKept, tNothing, tKind, tProperty, tBack, tKept
   get MakeStackWithEverything("Everything", TestGetInputFilesFolder())
   put WhatAStackHas("Everything") into tMade
   put _TempFile() into tFirst
   save stack "Everything" as tFirst with format pFormat
   TestAssertIs "a stack with everything is saved in the format of" && pFormat, the result, empty
   _NoneOf "it is as it was before", WhatDiffers("8.1", tMade, WhatAStackHas("Everything"), tNothing)
   delete stack "Everything"

   put _TempFile() into tSecond
   put _Read(tFirst, tSecond, pFormat) into tRead
   put WhatAFileDoesNotKeep(pFormat) into tNotKept
   _NoneOf "it comes back from the file, but for what the format does not keep", \
         WhatDiffers(pFormat, tMade, tRead, tNotKept)
   repeat for each key tKind in tNotKept
      repeat for each key tProperty in tNotKept[tKind]
         repeat for each key tBack in tNotKept[tKind][tProperty]
            if tNotKept[tKind][tProperty][tBack] then
               put "no" && tKind && "came back with the" && tProperty && tBack & return after tKept
            end if
         end repeat
      end repeat
   end repeat
   _NoneOf "all that is said not to be kept is not", tKept

   -- What came from a file is saved as it was read, and then to the same bytes.
   put _TempFile() into tThird
   put _Read(tSecond, tThird, pFormat) into tAgain
   TestAssert "saved again, it can be read", tAgain is an array
   _NoneOf "and comes back the same", WhatDiffers("8.1", tRead, tAgain, tNothing)
   TestAssert "saved a third time, the file is the same", _Bytes(tThird) is _Bytes(tSecond)
end _TestFormat

on TestEverythingIsThere
   -- (An image and the one with everything have a file that isn't there. So have
   -- two players, but not every platform says so.)
   local tMissing, tLine
   put MakeStackWithEverything("Everything", TestGetInputFilesFolder()) into tMissing
   filter lines of tMissing without "filename=no such film.mp4 of player: could not create movie reference"
   put "filename=no such picture.png of image: could not open image" into tLine
   TestAssertIs "all that the stack is to have is there", \
         word 1 to -1 of tMissing, tLine & return & tLine
end TestEverythingIsThere

-- The metadata of a run or a paragraph, which the format of 5.5 was the first
-- to have. There it has its length in two bytes, which count its end as well, so
-- it is at most 65,534 characters long. What comes after it is read as it was,
-- however often the stack is saved.
on TestMetadata
   TestSkipIfNot "write"
   local tFormat, tLong, tText, tFile, tTime, tExpected, tLength
   repeat 7000
      put "0123456789" after tLong
   end repeat
   put "one two three" & return & "four caf" & numToCodepoint(233) & return & "five" into tText
   repeat for each item tFormat in "5.5,7.0,8.0,8.1"
      create invisible stack "Everything"
      set the defaultStack to "Everything"
      create field "it"
      set the text of field "it" to tText
      set the metadata of word 1 of line 1 of field "it" to "short"
      set the metadata of word 2 of line 1 of field "it" to tLong
      set the textStyle of word 3 of line 1 of field "it" to "bold"
      set the metadata of line 2 of field "it" to tLong
      set the metadata of word 1 of line 3 of field "it" to "caf" & numToCodepoint(233)
      create button "after it"
      set the label of button "after it" to "a label"
      put tLong into tExpected
      if tFormat is 5.5 then
         put char 1 to 65534 of tLong into tExpected
      end if
      repeat with tTime = 1 to 3
         put _TempFile() into tFile
         save stack "Everything" as tFile with format tFormat
         TestAssertIs "it is saved as" && tFormat & ", time" && tTime, the result, empty
         delete stack "Everything"
         TestAssert "it is a stack", there is a stack tFile
         set the defaultStack to the short name of stack tFile
         TestAssertIs "its text", the text of field "it", tText
         TestAssertIs "a short one", the metadata of word 1 of line 1 of field "it", "short"
         TestAssertIs "with a character of the older kind", the metadata of word 1 of line 3 of field "it", "caf" & numToCodepoint(233)
         put the number of chars of the metadata of word 2 of line 1 of field "it" into tLength
         TestAssertIs "the length of a long one", tLength, the number of chars of tExpected
         TestAssert "and what it is", the metadata of word 2 of line 1 of field "it" is tExpected
         TestAssert "that of a line", the metadata of line 2 of field "it" is tExpected
         TestAssertIs "what comes after it in the line", the textStyle of word 3 of line 1 of field "it", "bold"
         TestAssertIs "and after the field", the label of button "after it", "a label"
      end repeat
      delete stack "Everything"
   end repeat
end TestMetadata

-- All that is empty shares one text in memory. Once something has looked at it as
-- Unicode, which sorting lines "international" does when one of them is empty, it
-- stays so until the engine quits. A graphic without a label was then saved in the
-- formats before 7.0 as one with a label that is not native: with a font, and with
-- what the format of 2.4 has no place for.
on TestGraphicWithoutALabel
   TestSkipIfNot "write"
   local tLines, tBefore, tAfter
   create invisible stack "Everything"
   set the defaultStack to "Everything"
   create graphic "without a label"
   set the margins of graphic "without a label" to 9
   put _TempFile() into tBefore
   save stack "Everything" as tBefore with format "2.4"
   put "a line" & return & return & "another" into tLines
   sort lines of tLines international
   put _TempFile() into tAfter
   save stack "Everything" as tAfter with format "2.4"
   TestAssert "after such a sort it is saved as before", _Bytes(tAfter) is _Bytes(tBefore)
   delete stack "Everything"
   set the defaultStack to the short name of stack tAfter
   TestAssertIs "what the format has no place for is not in the file", \
         the margins of graphic "without a label", 4
end TestGraphicWithoutALabel

private function _OldControls pIds
   local tId, tThey
   repeat for each item tId in pIds
      put the name of control id tId & space after tThey
   end repeat
   repeat for each item tId in pIds
      put the rect of control id tId & space after tThey
   end repeat
   return tThey
end _OldControls

-- No command makes the control that shows a picture larger or the one that has the
-- colors to choose from, but stacks of earlier versions can have them. In the file
-- each is as a scrollbar is that has nothing but its defaults, with another number
-- before it.
on TestControlsOfEarlierVersions
   TestSkipIfNot "write"
   local tFormat, tWhere, tFile, tBytes, tIds, tWas
   repeat for each item tFormat in "2.7,5.5,7.0,8.1"
      repeat for each item tWhere in "card,group"
         create invisible stack "Everything"
         set the defaultStack to "Everything"
         create scrollbar "larger"
         create scrollbar "colors"
         put the id of scrollbar "larger" & comma & the id of scrollbar "colors" into tIds
         if tWhere is "group" then
            group scrollbar "larger" and scrollbar "colors"
         end if
         put _TempFile() into tFile
         save stack "Everything" as tFile with format tFormat
         delete stack "Everything"
         put URL ("binfile:" & tFile) into tBytes
         put numToByte(16) into byte byteOffset(binaryEncode("CN", 15, item 1 of tIds), tBytes) of tBytes
         put numToByte(17) into byte byteOffset(binaryEncode("CN", 15, item 2 of tIds), tBytes) of tBytes
         put tBytes into URL ("binfile:" & tFile)

         set the defaultStack to the short name of stack tFile
         put _OldControls(tIds) into tWas
         TestAssertIs "both are there, in a" && tWhere && "from" && tFormat, word 1 to 4 of tWas, \
               "control" && quote & "larger" & quote && "colorPalette" && quote & "colors" & quote
         TestAssertIs "and are no scrollbars", the number of scrollbars of this card, 0
         put _TempFile() into tFile
         save stack "Everything" as tFile with format tFormat
         delete stack "Everything"
         set the defaultStack to the short name of stack tFile
         TestAssertIs "both are there again, where they were", _OldControls(tIds), tWas
         delete stack "Everything"
      end repeat
   end repeat
end TestControlsOfEarlierVersions

-- A scrollbar with a numberFormat or a startValue of its own and no endValue
-- goes to 0 when it comes back from its file, and what it moves by has no size.
-- Stacks have scripts that set only its endValue when they open, and its thumb
-- can be moved then because it has none.
on TestScrollbarsWithoutAnEndValue
   TestSkipIfNot "write"
   local tProperty, tFormat, tFile
   repeat for each item tFormat in "5.5,8.1"
      repeat for each item tProperty in "numberFormat,startValue"
         create invisible stack "Everything"
         set the defaultStack to "Everything"
         create scrollbar "it"
         if tProperty is "numberFormat" then
            set the numberFormat of scrollbar "it" to "0.0"
         else
            set the startValue of scrollbar "it" to 1
         end if
         put _TempFile() into tFile
         save stack "Everything" as tFile with format tFormat
         delete stack "Everything"
         set the defaultStack to the short name of stack tFile
         set the endValue of scrollbar "it" to 100
         set the thumbPosition of scrollbar "it" to 50
         TestAssertIs "where the thumb is, with a" && tProperty && "from" && tFormat, the thumbPosition of scrollbar "it", 50
         delete stack "Everything"
      end repeat
   end repeat
end TestScrollbarsWithoutAnEndValue

-- Where the thumbs of this card's scrollbars are, how large they are and what
-- they move by, a line for each
private function _Scrollbars
   local tNumber, tScrollbars
   repeat with tNumber = 1 to the number of scrollbars of this card
      put the short name of scrollbar tNumber & ": at" && the thumbPosition of scrollbar tNumber & \
            ", size" && the thumbSize of scrollbar tNumber & ", lineInc" && the lineInc of scrollbar tNumber & \
            ", pageInc" && the pageInc of scrollbar tNumber & return after tScrollbars
   end repeat
   return tScrollbars
end _Scrollbars

-- A stack file has these numbers as whole parts of the scrollbar's range, 65,535
-- of them, so they are cut off a little when they are first saved. From then on
-- they stay, however often the stack is opened and saved. (Many of them became one
-- part less each time: a slider from 0 to 30,000 that was at 15,000 was at 14,998
-- after four saves. Which ones do depends on the range and on how the processor
-- calculates, so there are several ranges here.)
on TestScrollbarsAfterManySaves
   TestSkipIfNot "write"
   local tFormat, tRange, tPart, tName, tStart, tWidth, tFile, tTimes, tOnce, tBytes, tNow, tLine, tLess
   repeat for each item tFormat in "5.5,8.1"
      create invisible stack "Everything"
      set the defaultStack to "Everything"
      repeat for each item tRange in "0 3,0 100,0 300,0 360,0 1000,0 30000,1 7,-5 200,0.1 0.7,100 300,300 100,1700000000 1700003600"
         put word 1 of tRange into tStart
         put word 2 of tRange - tStart into tWidth
         repeat for each item tPart in "0.11,0.5,0.77"
            put tRange & "," && tPart into tName
            create scrollbar tName
            set the numberFormat of scrollbar tName to "0.######"
            set the startValue of scrollbar tName to tStart
            set the endValue of scrollbar tName to word 2 of tRange
            set the thumbSize of scrollbar tName to tWidth * tPart / 5
            set the lineInc of scrollbar tName to tWidth * tPart / 50
            set the pageInc of scrollbar tName to tWidth * tPart / 7
            set the thumbPosition of scrollbar tName to tStart + tWidth * tPart
         end repeat
      end repeat
      put _TempFile() into tFile
      save stack "Everything" as tFile with format tFormat
      repeat with tTimes = 1 to 5
         delete stack "Everything"
         set the defaultStack to the short name of stack tFile
         put _Scrollbars() into tNow
         put _TempFile() into tFile
         save stack "Everything" as tFile with format tFormat
         if tTimes is 1 then
            put tNow into tOnce
            put _Bytes(tFile) into tBytes
         end if
      end repeat
      delete stack "Everything"
      put empty into tLess
      repeat with tLine = 1 to the number of lines of tOnce
         if line tLine of tNow is not line tLine of tOnce then
            put line tLine of tOnce && "is now" && line tLine of tNow & return after tLess
         end if
      end repeat
      _NoneOf "scrollbars are as they were after five more saves in the format of" && tFormat, tLess
      TestAssert "and so is the file", _Bytes(tFile) is tBytes
   end repeat
end TestScrollbarsAfterManySaves

-- A scrollbar that is at its end is there when its stack is opened again, as is one
-- whose number is a whole part of its range in any other way. (Some of them were a
-- part before it, such as a progress bar at 13 of 13.)
on TestScrollbarsAtTheirEnd
   TestSkipIfNot "write"
   local tEnd, tFile, tBefore
   create invisible stack "Everything"
   set the defaultStack to "Everything"
   repeat with tEnd = 1 to 250
      create scrollbar tEnd
      set the style of scrollbar ("" & tEnd) to "progress"
      set the numberFormat of scrollbar ("" & tEnd) to "0.######"
      set the endValue of scrollbar ("" & tEnd) to tEnd
      set the thumbPosition of scrollbar ("" & tEnd) to tEnd
   end repeat
   put _TempFile() into tFile
   save stack "Everything" as tFile
   delete stack "Everything"
   set the defaultStack to the short name of stack tFile
   repeat with tEnd = 1 to 250
      if the thumbPosition of scrollbar ("" & tEnd) is not tEnd then
         put the thumbPosition of scrollbar ("" & tEnd) && "of" && tEnd & return after tBefore
      end if
   end repeat
   _NoneOf "every scrollbar that was at its end is there again", tBefore
end TestScrollbarsAtTheirEnd

-- A group with only a horizontal scrollbar knows its width as soon as its stack is
-- read, as one with a vertical scrollbar does, not first when its card is opened.
-- (It was 20 until then, the default, and when a script set the rect of the group,
-- the scrollbar became as high.)
on TestScrollbarWidthOfAGroup
   TestSkipIfNot "write"
   local tBar, tFile
   create invisible stack "Everything"
   set the defaultStack to "Everything"
   repeat for each item tBar in "hScrollbar,vScrollbar"
      create group tBar
      set the rect of group tBar to 20,20,220,120
      do "set the" && tBar && "of group tBar to true"
      set the scrollbarWidth of group tBar to 12
   end repeat
   put _TempFile() into tFile
   save stack "Everything" as tFile
   delete stack "Everything"
   set the defaultStack to the short name of stack tFile
   repeat for each item tBar in "hScrollbar,vScrollbar"
      TestAssertIs "the scrollbarWidth of a group with a" && tBar && "that was only read", \
            the scrollbarWidth of group tBar, 12
      set the rect of group tBar to 20,20,320,220
   end repeat
   put _TempFile() into tFile
   save stack "Everything" as tFile
   delete stack "Everything"
   set the defaultStack to the short name of stack tFile
   repeat for each item tBar in "hScrollbar,vScrollbar"
      TestAssertIs "and when it was saved again with another rect", the scrollbarWidth of group tBar, 12
   end repeat
end TestScrollbarWidthOfAGroup

on TestFormat2_4
   _TestFormat "2.4"
end TestFormat2_4

on TestFormat2_7
   _TestFormat "2.7"
end TestFormat2_7

on TestFormat5_5
   _TestFormat "5.5"
end TestFormat5_5

on TestFormat7_0
   _TestFormat "7.0"
end TestFormat7_0

on TestFormat8_0
   _TestFormat "8.0"
end TestFormat8_0

on TestFormat8_1
   _TestFormat "8.1"
end TestFormat8_1
