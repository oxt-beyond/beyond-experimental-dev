script "CoreFieldSelectionScrolled"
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

-- The color of a selection in a field that does not wrap its lines and is scrolled to the right. Behind a line that is
-- shorter than the field it goes on to the right margin, as the selection goes on in the next line, and the color of a
-- hilited line to the right side of the list. It ended as far before that as the field was scrolled, or none of it was
-- seen (in LiveCode 9.6.3 too).

private function _LongLine
   local tLine
   repeat 20 times
      put "words that go on " after tLine
   end repeat
   return tLine
end _LongLine

private command _MakeField pText
   -- (with -ui the engine has no fonts on Linux, and on a Mac it draws letters of another width
   -- than it measures)
   if the platform is among the items of "Linux,MacOS" then TestSkipIfNot "ui"

   if there is a stack "Scrolled" then delete stack "Scrolled"
   create stack "Scrolled"
   set the defaultStack to "Scrolled"
   set the rect of stack "Scrolled" to 60,80,460,280
   create field "Text"
   set the rect of field "Text" to 20,20,320,140
   set the showBorder of field "Text" to false
   set the dontWrap of field "Text" to true
   set the backgroundColor of field "Text" to "white"
   set the foregroundColor of field "Text" to "white"
   set the hiliteColor of field "Text" to "blue"
   set the text of field "Text" to pText
end _MakeField

-- The first and the last blue pixel of a row through this line of the field
private function _Blue pLine
   local tData, tRow, tWidth, tX, tFirst, tLast
   put the width of field "Text" into tWidth
   import snapshot from field "Text"
   put the imageData of the last image into tData
   delete the last image
   put the formattedTop of line pLine of field "Text" + the formattedHeight of line pLine of field "Text" div 2 - the top of field "Text" into tRow
   put byte tRow * tWidth * 4 + 1 to (tRow + 1) * tWidth * 4 of tData into tData
   repeat with tX = 0 to tWidth - 1
      if byteToNum(byte 4 * tX + 2 of tData) < 50 and byteToNum(byte 4 * tX + 4 of tData) > 200 then
         if tFirst is empty then put tX into tFirst
         put tX into tLast
      end if
   end repeat
   return tFirst, tLast
end _Blue

on TestColorBehindAShortLine
   local tScroll, tSeen, tMargin
   _MakeField _LongLine() & return & "short" & return & return & _LongLine()
   select char 10 to -10 of field "Text"
   put the width of field "Text" - the rightMargin of field "Text" into tMargin
   repeat for each item tScroll in "0,100,400"
      set the hScroll of field "Text" to tScroll
      repeat with tLine = 2 to 3
         put _Blue(tLine) into tSeen
         TestDiagnostic "scrolled by" && tScroll & ", line" && tLine & ":" && tSeen && "with the margin at" && tMargin
         TestAssert "line" && tLine && "has its color up to the margin, scrolled by" && tScroll, \
               item 2 of tSeen is a number and abs(item 2 of tSeen - tMargin) <= 2
      end repeat
   end repeat
end TestColorBehindAShortLine

-- The hilited line of a list has its color from one side of the list to the other
on TestColorOfAHilitedLine
   local tScroll, tSeen
   _MakeField _LongLine() & return & "short" & return & _LongLine()
   set the listBehavior of field "Text" to true
   set the hilitedLines of field "Text" to 2
   repeat for each item tScroll in "0,100,400"
      set the hScroll of field "Text" to tScroll
      put _Blue(2) into tSeen
      TestDiagnostic "scrolled by" && tScroll & ":" && tSeen
      TestAssert "the color begins at the left side, scrolled by" && tScroll, item 1 of tSeen is a number and item 1 of tSeen <= 2
      TestAssert "it ends at the right side, scrolled by" && tScroll, item 2 of tSeen >= the width of field "Text" - 3
   end repeat
end TestColorOfAHilitedLine

-- What is not selected has no color: a selection ends where its last letter does
on TestEndOfTheSelection
   local tScroll, tLast, tChar, tRight
   _MakeField _LongLine() & return & _LongLine()
   put the number of chars of line 1 of field "Text" + 31 into tChar
   select char 10 to tChar of field "Text"
   repeat for each item tScroll in "0,60"
      set the hScroll of field "Text" to tScroll
      put item 2 of _Blue(2) into tLast
      put item 3 of the formattedRect of char tChar of field "Text" - the left of field "Text" into tRight
      TestDiagnostic "scrolled by" && tScroll & ": up to" && tLast && "and the letter to" && tRight
      TestAssert "it ends behind its last letter, scrolled by" && tScroll, tLast is a number and abs(tLast + 1 - tRight) <= 3
   end repeat
end TestEndOfTheSelection
