script "CoreFieldLongTexts"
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

-- Fields whose text is higher or wider than 65,536 pixels. An object of a card is never
-- that large, but the text that a field scrolls through can be. Some places in it were
-- kept in numbers of 16 bits all the same: in a text of 5,000 lines, a key could take the
-- insertion point to a line thousands of lines away, and a paragraph of its own was blank
-- below 32,767 pixels. (LiveCode 9.6.3 has all of these.)

constant kLines = 2500
constant kLineHeight = 40

local sRate

on TestSetup
   -- (with -ui the engine has no fonts)
   if the platform is "Linux" then TestSkipIfNot "ui"
   put the typingRate into sRate
   create stack "LongTexts"
   set the defaultStack to "LongTexts"
   set the rect of stack "LongTexts" to 60,80,560,480
   create field "Text"
   set the rect of field "Text" to 20,20,420,320
   set the margins of field "Text" to 8
   set the borderWidth of field "Text" to 2
   set the textSize of field "Text" to 18
   set the textHeight of field "Text" to kLineHeight
   set the fixedLineHeight of field "Text" to true
   set the opaque of field "Text" to true
   set the backgroundColor of field "Text" to "white"
   set the foregroundColor of field "Text" to "black"
end TestSetup

on TestTeardown
   set the emacsKeyBindings to false
   if sRate is not empty then set the typingRate to sRate
   if there is a stack "LongTexts" then
      delete stack "LongTexts"
   end if
end TestTeardown

private function _Lines pCount, pBetween
   local tText, tLine
   repeat with tLine = 1 to pCount
      put "line" && tLine & pBetween after tText
   end repeat
   delete the last char of tText
   return tText
end _Lines

-- Where the insertion point is: the line and how many chars of it are before it
private function _Caret
   local tBefore
   put char 1 to (word 2 of the selectedChunk) - 1 of field "Text" into tBefore
   if tBefore is empty then return "1,0"
   if the last char of tBefore is return then return the number of lines of tBefore + 1, 0
   return the number of lines of tBefore, the number of chars of the last line of tBefore
end _Caret

private command _Type pKey, pWithOption
   if pWithOption then
      type pKey with controlKey, optionKey
   else
      type pKey with controlKey
   end if
end _Type

private function _Picture pObject
   local tPicture
   export snapshot from pObject to tPicture as png
   return md5Digest(tPicture)
end _Picture

-- The keys are those of Emacs: a script can type them, but not the arrows, and they are
-- the same moves of the engine. They are none on a Mac, which has such keys itself.
on TestKeysInATextOfManyLines
   TestSkipIf "platform", "MacOS"
   TestSkipIf "mobile"
   set the defaultStack to "LongTexts"
   set the typingRate to 0
   set the emacsKeyBindings to true
   set the text of field "Text" to _Lines(kLines, return)
   TestAssertIs "the text is as high as its lines", the formattedHeight of field "Text" - kLines * kLineHeight < 20, true
   focus on field "Text"

   select before field "Text"
   _Type "]", true
   TestAssertIs "the key for the end of the text", _Caret(), kLines & comma & the number of chars of line kLines of field "Text"
   _Type "[", true
   TestAssertIs "the key for its start", _Caret(), "1,0"

   -- (the text is scrolled, and the insertion point is where it was)
   select after char 5 of line 3 of field "Text"
   set the vScroll of field "Text" to 70000
   _Type "f"
   TestAssertIs "a char to the right, from far below it", _Caret(), "3,6"
   set the vScroll of field "Text" to 70000
   _Type "n"
   TestAssertIs "a line down, from far below it", _Caret(), "4,6"
   set the vScroll of field "Text" to 70000
   _Type "v"
   get item 1 of _Caret()
   TestAssert "a page down, from far below it", it > 4 and it < 20

   select after char 5 of line 2400 of field "Text"
   set the vScroll of field "Text" to 0
   _Type "p"
   TestAssertIs "a line up, from far above it", _Caret(), "2399,5"
   set the vScroll of field "Text" to 0
   _Type "a"
   TestAssertIs "to the start of the line, from far above it", _Caret(), "2399,0"
   set the vScroll of field "Text" to 0
   type "v" with optionKey
   get item 1 of _Caret()
   TestAssert "a page up, from far above it", it < 2399 and it > 2380
end TestKeysInATextOfManyLines

-- The insertion point is behind what was pasted
on TestPastedTextOfManyLines
   -- (The engine keeps nothing on a clipboard on Android)
   TestSkipIf "platform", "android"
   set the defaultStack to "LongTexts"
   lock the clipboard
   set the clipboardData["text"] to _Lines(kLines, return)
   set the text of field "Text" to "before" & return & "behind"
   focus on field "Text"
   select after line 1 of field "Text"
   paste
   unlock the clipboard
   TestAssertIs "the lines are there", the number of lines of field "Text", kLines + 1
   TestAssertIs "the insertion point", _Caret(), kLines & comma & the number of chars of line kLines of field "Text"
end TestPastedTextOfManyLines

-- One paragraph, with line breaks (char 11) in it
on TestAParagraphThatIsVeryHigh
   local tText, tWhole, tBelow, tLast, tPlace
   set the defaultStack to "LongTexts"
   put _Lines(kLines, numToChar(11)) into tText
   set the text of field "Text" to tText
   put the formattedHeight of field "Text" into tWhole
   TestAssert "it is as high as its lines:" && tWhole, tWhole >= kLines * kLineHeight and tWhole < kLines * kLineHeight + 20

   set the vScroll of field "Text" to 200000
   TestAssert "it is scrolled to its end:" && the vScroll of field "Text", \
         abs(the vScroll of field "Text" - (tWhole - the height of field "Text")) < 10
   put the formattedRect of the last char of field "Text" into tLast
   TestAssert "its last char is in the field:" && tLast, item 2 of tLast > 20 and item 4 of tLast <= 320
   put _Picture(the long id of field "Text") into tBelow

   -- The same lines at the end of a text that is not high
   set the itemDelimiter to numToChar(11)
   set the text of field "Text" to item -20 to -1 of tText
   set the itemDelimiter to comma
   set the vScroll of field "Text" to 200000
   TestAssertIs "the same place at the end of a text that is not high", the formattedRect of the last char of field "Text", tLast
   TestAssert "the same lines are drawn", _Picture(the long id of field "Text") is tBelow

   -- (an engine without windows has nothing to click on)
   if not (the environment ends with "command line") then
      set the text of field "Text" to tText
      set the vScroll of field "Text" to 200000
      put the formattedRect of the last char of field "Text" into tPlace
      focus on field "Text"
      click at item 3 of tPlace + 10, (item 2 of tPlace + item 4 of tPlace) div 2
      TestAssertIs "a click behind the last char", word 4 of the selectedChunk, the number of chars of tText
   end if
end TestAParagraphThatIsVeryHigh

-- One line, with a cell in every hundred pixels
on TestALineThatIsVeryWide
   local tText, tCell, tWhole, tEmpty, tPlace
   set the defaultStack to "LongTexts"
   set the dontWrap of field "Text" to true
   set the tabStops of field "Text" to 100
   put _Picture(the long id of field "Text") into tEmpty
   repeat with tCell = 1 to 1200
      put "<" & tCell & ">" & tab after tText
   end repeat
   put "end" after tText
   set the text of field "Text" to tText
   put the formattedWidth of field "Text" into tWhole
   TestAssert "it is as wide as its cells:" && tWhole, tWhole > 120000 and tWhole < 120100

   set the hScroll of field "Text" to 200000
   TestAssert "it is scrolled to its end:" && the hScroll of field "Text", \
         abs(the hScroll of field "Text" - (tWhole - the width of field "Text")) < 10
   put the formattedRect of the last char of field "Text" into tPlace
   TestAssert "its last char is in the field:" && tPlace, item 1 of tPlace > 20 and item 3 of tPlace <= 420
   TestAssert "its end is drawn", _Picture(the long id of field "Text") is not tEmpty
   if not (the environment ends with "command line") then
      focus on field "Text"
      click at item 3 of tPlace + 4, (item 2 of tPlace + item 4 of tPlace) div 2
      TestAssertIs "a click behind its last char", word 4 of the selectedChunk, the number of chars of tText
      select before field "Text"
      set the hScroll of field "Text" to 99000
      click at the left of field "Text" + 110, (item 2 of tPlace + item 4 of tPlace) div 2
      get the number of items of char 1 to (word 4 of the selectedChunk) of replaceText(tText, tab, comma)
      TestAssert "a click in the middle of it: cell" && it, it >= 990 and it <= 993
   end if
end TestALineThatIsVeryWide

-- The color of the picture of the field at the top of a char, above its letter
private function _ColorAbove pChar
   local tRect, tPicture, tOffset
   put the formattedRect of char pChar of field "Text" into tRect
   export snapshot from field "Text" to tPicture as png
   if there is no image "Picture" then create invisible image "Picture"
   set the text of image "Picture" to tPicture
   put (item 2 of tRect + 3 - the top of field "Text") * the width of image "Picture" into tOffset
   add (item 1 of tRect + item 3 of tRect) div 2 - the left of field "Text" to tOffset
   get byte 4 * tOffset + 2 to 4 * tOffset + 4 of the imageData of image "Picture"
   return byteToNum(byte 1 of it), byteToNum(byte 2 of it), byteToNum(byte 3 of it)
end _ColorAbove

-- The last line of a selection begins left of the field, as it is wider than the field and
-- at its right side. All of the line looked selected, and not only its part up to the end
-- of the selection, but for a Mac with Apple silicon: a width below 0 was taken for one of
-- about 65,500.
on TestSelectionEndsInALineThatBeginsLeftOfTheField
   local tLast
   set the defaultStack to "LongTexts"
   set the dontWrap of field "Text" to true
   set the textAlign of field "Text" to "right"
   set the text of field "Text" to "the first line" & return & _Lines(20, "; ")
   set the hiliteColor of field "Text" to "red"
   put the number of chars of field "Text" into tLast
   focus on field "Text"
   select char 5 to tLast - 15 of field "Text"
   if _ColorAbove(tLast - 20) is not "255,0,0" then
      TestSkip "a selection that ends in a wide line", "the selection is not drawn"
      exit TestSelectionEndsInALineThatBeginsLeftOfTheField
   end if
   TestAssertIs "the first line is selected up to its end", _ColorAbove(12), "255,0,0"
   TestAssertIs "the wide line is not, behind the end of the selection", _ColorAbove(tLast - 10), "255,255,255"
   select char 5 to tLast of field "Text"
   TestAssertIs "and it is when the selection goes on up to its end", _ColorAbove(tLast - 10), "255,0,0"
end TestSelectionEndsInALineThatBeginsLeftOfTheField

-- Which columns of a row of the field's picture look another way with threeDHilite: the
-- first, the last and how many
private function _ColumnsWith3DEdges pRow
   local tWith, tPicture, tData, tColumn, tFirst, tLast, tCount
   if there is no image "Picture" then create invisible image "Picture"
   repeat for each item tWith in "true,false"
      set the threeDHilite of field "Text" to tWith
      export snapshot from field "Text" to tPicture as png
      set the text of image "Picture" to tPicture
      put the imageData of image "Picture" into tData[tWith]
   end repeat
   put 0 into tCount
   repeat with tColumn = 0 to (the width of image "Picture") - 1
      get (pRow * the width of image "Picture" + tColumn) * 4
      if byte it + 1 to it + 4 of tData[true] is byte it + 1 to it + 4 of tData[false] then next repeat
      if tCount is 0 then put tColumn into tFirst
      put tColumn into tLast
      add 1 to tCount
   end repeat
   return tFirst, tLast, tCount
end _ColumnsWith3DEdges

-- What is selected beside the text of a line has edges with threeDHilite. A line has none
-- when it begins left of the field and the selection ends there.
on TestTheEdgesOfASelectionInAWideLine
   local tRow, tFirst
   set the defaultStack to "LongTexts"
   set the dontWrap of field "Text" to true
   set the borderWidth of field "Text" to 5
   set the text of field "Text" to "the first line" & return & _Lines(20, "; ") & return & "the last line"
   put item 2 of the formattedRect of char 16 of field "Text" - the top of field "Text" + kLineHeight div 2 into tRow
   focus on field "Text"
   select char 5 to 18 of field "Text"
   put item 1 of _ColumnsWith3DEdges(tRow) into tFirst
   TestAssert "a line that begins in the field: an edge at its left", tFirst is not empty and tFirst < 20
   set the textAlign of field "Text" to "right"
   select char 5 to 18 of field "Text"
   TestAssertIs "one that begins left of the field: no edges", _ColumnsWith3DEdges(tRow), ",,0"
end TestTheEdgesOfASelectionInAWideLine

-- An empty line whose indent is below 0 is no line of about 65,500 pixels
on TestAnEmptyLineWithAnIndentBelowZero
   set the defaultStack to "LongTexts"
   set the dontWrap of field "Text" to true
   set the text of field "Text" to "one" & return & return & "three"
   set the firstIndent of line 2 of field "Text" to -40
   TestAssert "the text is as wide as its words:" && the formattedWidth of field "Text", the formattedWidth of field "Text" < 200
   set the hScroll of field "Text" to 1000
   TestAssertIs "there is nothing to scroll to", the hScroll of field "Text", 0
end TestAnEmptyLineWithAnIndentBelowZero

-- The letters of the largest size need more room below the line than the lines have. Only
-- the first line of a paragraph was drawn then.
on TestLinesLowerThanTheirLetters
   local tFirst
   set the defaultStack to "LongTexts"
   set the textSize of field "Text" to 12
   set the textHeight of field "Text" to 8
   set the text of field "Text" to "a" & numToChar(11) & numToChar(11) & numToChar(11) & space
   set the textSize of char 1 of field "Text" to 60
   put _Picture(the long id of field "Text") into tFirst
   put "fourth" into char 5 of field "Text"
   TestAssert "the fourth line of the paragraph is drawn", _Picture(the long id of field "Text") is not tFirst
   get the formattedBaseline of char 5 of field "Text"
   TestAssert "its baseline:" && it, it > 20 and it < 80
end TestLinesLowerThanTheirLetters
