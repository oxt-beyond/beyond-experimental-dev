script "CoreGraphicsLabelDirection"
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

/*
A label that has letters from left to right and letters from right to left,
or a number, shows each of them the way it is read: a field draws every such
piece on its own, and the label of a button or of a graphic is drawn whole.
On Windows such a label had the pieces of the other direction back to front,
up to OXT-Beyond 0.2.10 (MCGContextDrawPlatformText,
libgraphics/src/directwrite-skia.cpp): 123 beside a Hebrew word was 321, and a
Hebrew word in an English label was turned round. In a browser it was the same
(MCObject::drawdirectionaltext, engine/src/object.cpp).

The tests compare pictures: a label must look more like a field with the same
text than like a field where that piece is turned round, or stands where it
should not.
*/

private function _Letters
   -- Hebrew's first letters: alef, bet, gimel
   local tLetters, tNumber
   repeat for each item tNumber in "1488,1489,1490"
      put numToCodepoint(tNumber) after tLetters
   end repeat
   return tLetters
end _Letters

private function _Reversed pText
   local tReversed, tLetter
   repeat for each codepoint tLetter in pText
      put tLetter before tReversed
   end repeat
   return tReversed
end _Reversed

private command _Make
   open this stack
   create graphic "Label"
   set the style of graphic "Label" to "rectangle"
   set the filled of graphic "Label" to false
   set the lineSize of graphic "Label" to 0
   set the showName of graphic "Label" to true
   create button "Label"
   set the style of button "Label" to "transparent"
   set the showBorder of button "Label" to false
   create field "Label"
   set the showBorder of field "Label" to false
   set the opaque of field "Label" to false
   create image "Picture"
   set the visible of image "Picture" to false
   local tKind
   repeat for each item tKind in "graphic,button,field"
      do "set the rect of" && tKind && quote & "Label" & quote && "to 10, 10, 390, 70"
      do "set the textSize of" && tKind && quote & "Label" & quote && "to 24"
      do "set the foregroundColor of" && tKind && quote & "Label" & quote && "to black"
   end repeat
end _Make

-- How many dark pixels each column of a control's picture has, from the first
-- column that has one to the last
private function _Columns pKind, pText
   local tData, tPixels, tAlpha, tWidth, tHeight, tX, tY, tCount, tColumns, tOffset
   switch pKind
      case "graphic"
         set the label of graphic "Label" to pText
         export snapshot from graphic "Label" to tData as PNG
         break
      case "button"
         set the label of button "Label" to pText
         export snapshot from button "Label" to tData as PNG
         break
      case "field"
         put pText into field "Label"
         export snapshot from field "Label" to tData as PNG
         break
   end switch
   set the text of image "Picture" to tData
   put the formattedWidth of image "Picture" into tWidth
   put the formattedHeight of image "Picture" into tHeight
   set the width of image "Picture" to tWidth
   set the height of image "Picture" to tHeight
   put the imageData of image "Picture" into tPixels
   put the alphaData of image "Picture" into tAlpha
   repeat with tX = 0 to tWidth - 1
      put 0 into tCount
      repeat with tY = 0 to tHeight - 1
         put tY * tWidth + tX + 1 into tOffset
         if byteToNum(byte tOffset of tAlpha) > 100 and byteToNum(byte tOffset * 4 - 1 of tPixels) < 128 then add 1 to tCount
      end repeat
      if tCount > 0 or tColumns is not empty then put tCount & comma after tColumns
   end repeat
   repeat while tColumns ends with ",0,"
      delete char -2 to -1 of tColumns
   end repeat
   return tColumns
end _Columns

-- How much two such rows differ, at the place where they fit best
private function _Unlike pOne, pOther
   local tShift, tSum, tLeast, tItem, tAt, tTheirs
   put 1000000 into tLeast
   split pOther by comma
   repeat with tShift = -3 to 3
      put 0 into tSum
      put tShift into tAt
      repeat for each item tItem in pOne
         add 1 to tAt
         put pOther[tAt] into tTheirs
         add abs(tItem - (0 + tTheirs)) to tSum
      end repeat
      put min(tLeast, tSum) into tLeast
   end repeat
   return tLeast
end _Unlike

private command _Check pWhat, pText, pTurned
   local tKind, tLabel, tRight, tWrong
   put _Columns("field", pText) into tRight
   put _Columns("field", pTurned) into tWrong
   if tRight is tWrong then
      TestSkip pWhat, "no font here has letters to tell them by"
      exit _Check
   end if
   repeat for each item tKind in "graphic,button"
      put _Columns(tKind, pText) into tLabel
      TestDiagnostic pWhat && "in a" && tKind & ":" && _Unlike(tLabel, tRight) && "from the field's," && _Unlike(tLabel, tWrong) && "from it turned round"
      TestAssert pWhat && "in the label of a" && tKind, _Unlike(tLabel, tRight) < _Unlike(tLabel, tWrong)
   end repeat
end _Check

on TestLabelInOneDirection
   _Make
   _Check "English letters", "Save 123", "Save 321"
   _Check "Hebrew letters", _Letters(), _Reversed(_Letters())
end TestLabelInOneDirection

on TestNumberInALabelFromRightToLeft
   _Make
   _Check "a number after a Hebrew word", _Letters() && "123", _Letters() && "321"
   _Check "a number before a Hebrew word", "174" && _Letters(), "471" && _Letters()
   _Check "a number between Hebrew words", _Letters() && "123" && _Letters(), _Letters() && "321" && _Letters()
end TestNumberInALabelFromRightToLeft

on TestWordOfTheOtherDirectionInALabel
   _Make
   _Check "a Hebrew word in an English label", "Save" && _Letters() && "now", "Save" && _Reversed(_Letters()) && "now"
   _Check "an English word in a Hebrew label", _Letters() && "Lines" && _Letters(), _Letters() && "seniL" && _Letters()
end TestWordOfTheOtherDirectionInALabel

-- The pieces themselves can be right and stand in each other's places: the number that a
-- Hebrew label starts with at its left end, or in an English label the Hebrew words before
-- and after a number. On Android they did, up to OXT-Beyond 0.2.10
on TestPlacesOfTheWordsInALabel
   local tWord
   put numToCodepoint(1488) & numToCodepoint(1493) into tWord
   _Make
   _Check "a number that a Hebrew label starts with", "1748" && _Letters(), _Letters() && "1748"
   _Check "a number between Hebrew words of an English label", "Save" && _Letters() && "123" && tWord && "now", "Save" && tWord && "123" && _Letters() && "now"
end TestPlacesOfTheWordsInALabel

-- How many columns the label of a button takes, from the first with a dark pixel to
-- the last
private function _Width pText
   return the number of items of _Columns("button", pText)
end _Width

-- Not that this is how it should be: it was so in LiveCode 9 as well, and there
-- are stacks with such labels. (Two letters beside each other can be moved a little
-- nearer than with a tab between them, but a tab has room for more than two letters)
on TestTabInALabelOnWindows
   TestSkipIfNot "platform", "Win32"
   _Make
   set the textAlign of button "Label" to "left"
   TestAssert "a tab in an English label takes no room", abs(_Width("HI" & tab & "HI") - _Width("HIHI")) <= 2
   TestAssert "a tab in a Hebrew label takes no room", abs(_Width(_Letters() & tab & _Letters()) - _Width(_Letters() & _Letters())) <= 2
end TestTabInALabelOnWindows
