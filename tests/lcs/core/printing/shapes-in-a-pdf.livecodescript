script "CorePrintingShapesInAPDF"
/*
Copyright (C) 2027 OpenXTalk contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

-- What is drawn on a page that is printed to a PDF: the colour behind words, and where
-- the borders of shapes are

local sFolder

on TestSetup
   TestSkipIfNot "external", "revpdfprinter"
   TestSkipIfNot "write"
   put TestMakeFolder() into sFolder
end TestSetup

on TestTeardown
   if there is a stack "Drawings" then delete stack "Drawings"
   if sFolder is not empty then TestRemoveFolder sFolder
end TestTeardown

-- A white card of 200 by 100 with a red rectangle "g", without a border
private command _Make
   if there is a stack "Drawings" then delete stack "Drawings"
   create invisible stack "Drawings"
   set the defaultStack to "Drawings"
   set the rect of stack "Drawings" to 0, 0, 200, 100
   set the backgroundColor of stack "Drawings" to "255,255,255"
   set the foregroundColor of stack "Drawings" to "0,0,0"
   create graphic "g"
   set the style of graphic "g" to "rectangle"
   set the filled of graphic "g" to true
   set the lineSize of graphic "g" to 0
   set the backgroundColor of graphic "g" to "255,0,0"
   set the rect of graphic "g" to 10, 10, 60, 50
end _Make

private function _PDF
   local tFile
   put sFolder & "/drawings.pdf" into tFile
   -- (the paper of a printer, where there is one, can have another size)
   set the printPaperSize to 612, 792
   set the printMargins to 72, 72, 72, 72
   open printing to pdf tFile
   print card 1 of stack "Drawings"
   close printing
   return url ("binfile:" & tFile)
end _PDF

-- The streams of a PDF, unpacked, numbered from 1. (Each is packed as gzip does it, but
-- for the header and what comes after it: a checksum, which "decompress" does not look
-- at, and the length, for which more than there is does no harm.)
private function _Streams pPDF
   local tAt, tFound, tLength, tStreams, tCount
   put 0 into tAt
   repeat
      put byteOffset("/Filter /FlateDecode", pPDF, tAt) into tFound
      if tFound is 0 then exit repeat
      add tFound to tAt
      put byteOffset(">>" & lf & "stream" & lf, pPDF, tAt) into tFound
      if tFound is 0 then exit repeat
      add tFound + 9 to tAt
      put byteOffset(lf & "endstream", pPDF, tAt) into tLength
      if tLength is 0 then exit repeat
      add 1 to tCount
      put decompress(binaryEncode("H*", "1f8b0800000000000003") & byte tAt + 3 to tAt + tLength - 5 of pPDF \
            & binaryEncode("ii", 0, 1000000)) into tStreams[tCount]
      add tLength to tAt
   end repeat
   return tStreams
end _Streams

-- How the page is drawn, in one line, from after the card's white on
private function _Drawing pPDF
   local tStreams, tDrawing, tIndex, tCard, tFound
   if pPDF is empty then put _PDF() into pPDF
   put _Streams(pPDF) into tStreams
   -- (the others are pictures, letters and the objects' places)
   repeat for each key tIndex in tStreams
      if tStreams[tIndex] begins with "1 0 0 -1 0 792 cm" then put tStreams[tIndex] into tDrawing
   end repeat
   replace lf with space in tDrawing
   -- (on a phone a card is as large as the screen)
   put "72 72" && the width of card 1 of stack "Drawings" && the height of card 1 of stack "Drawings" && "re f" into tCard
   put offset(tCard, tDrawing) into tFound
   if tFound > 0 then delete char 1 to tFound + the length of tCard - 1 of tDrawing
   return word 1 to -1 of tDrawing
end _Drawing

-- How often each of pWords is in pDrawing: "m2 l1"
private function _Count pDrawing, pWords
   local tWord, tPart, tCount, tOut
   -- ("M" is something else than "m")
   set the caseSensitive to true
   repeat for each word tPart in pDrawing
      add 1 to tCount[tPart]
   end repeat
   repeat for each word tWord in pWords
      if tCount[tWord] > 0 then put tWord & tCount[tWord] & space after tOut
   end repeat
   return word 1 to -1 of tOut
end _Count

-- The colour behind some of a field's words, as that of a whole line
on TestColourBehindWords
   local tDrawing
   _Make
   delete graphic "g"
   create field "f"
   set the showBorder of field "f" to false
   set the opaque of field "f" to false
   set the rect of field "f" to 10, 10, 190, 40
   set the text of field "f" to "some words"
   set the backgroundColor of word 2 of field "f" to "0,255,0"
   put _Drawing() into tDrawing
   TestAssert "green behind a word:" && tDrawing, tDrawing contains "0 1 0 rg"
   TestAssert "it is behind the letters", offset("0 1 0 rg", tDrawing) < offset("BT", tDrawing, offset("0 1 0 rg", tDrawing)) + offset("0 1 0 rg", tDrawing)
   set the backgroundColor of word 2 of field "f" to empty
   TestAssert "none where there is none", not (_Drawing() contains "0 1 0 rg")
end TestColourBehindWords

-- A border is inside the shape, whatever its width is: the middle of its line is half of
-- the width from the edges, as on the screen
on TestPlaceOfABorder
   local tDrawing, tSize
   _Make
   set the filled of graphic "g" to false
   repeat for each item tSize in "1,2,3,4,7"
      set the lineSize of graphic "g" to tSize
      put _Drawing() into tDrawing
      TestAssert "a border of" && tSize & ":" && tDrawing, tDrawing contains \
            (82 + tSize / 2) && (82 + tSize / 2) && (50 - tSize) && (40 - tSize) && "re S"
   end repeat
   -- (and its inside goes to the middle of it)
   set the filled of graphic "g" to true
   set the lineSize of graphic "g" to 1
   put _Drawing() into tDrawing
   TestAssert "filled:" && tDrawing, tDrawing contains "82.5 82.5 49 39 re"
   set the lineSize of graphic "g" to 0
   put _Drawing() into tDrawing
   TestAssert "without a border:" && tDrawing, tDrawing contains "82 82 50 40 re f"
end TestPlaceOfABorder

-- A rectangle that is as thin as its border, or thinner, is a line, and not nothing. It is
-- where the screen has it: half of its width from the left and from the top, and as long as
-- what is left of the rectangle between its borders. Of an oval nothing is to be seen then,
-- on the screen neither
on TestThinShapes
   local tStyle, tCase, tDrawing, tExpected
   _Make
   set the filled of graphic "g" to false
   repeat for each item tStyle in "rectangle,roundRect,oval"
      set the style of graphic "g" to tStyle
      repeat for each line tCase in "50,1,1,l" & return & "1,50,1,d" & return & "50,2,2,l" & return & \
            "50,5,5,l" & return & "5,50,5,d" & return & "50,5,8,l" & return & "5,50,7,d" & return & \
            "5,5,5,n" & return & "7,8,9,n"
         set the lineSize of graphic "g" to item 3 of tCase
         set the rect of graphic "g" to 10, 10, 10 + item 1 of tCase, 10 + item 2 of tCase
         put _Drawing() into tDrawing
         if tStyle is "oval" or item 4 of tCase is "n" then
            TestAssertIs tStyle && tCase, _Count(tDrawing, "m l c re"), empty
         else
            put _Line(item 1 of tCase, item 2 of tCase, item 3 of tCase) into tExpected
            TestAssert tStyle && tCase & ":" && tDrawing && "not" && tExpected, tDrawing contains tExpected
         end if
      end repeat
      set the lineSize of graphic "g" to 1
   end repeat
end TestThinShapes

-- What a border is in the PDF when the rectangle has nothing inside of it
private function _Line pWidth, pHeight, pSize
   local tX, tY
   put 82 + pSize / 2 into tX
   put 82 + pSize / 2 into tY
   return tX && tY && "m" && tX + max(0, pWidth - pSize) && tY + max(0, pHeight - pSize) && "l"
end _Line

-- The corners of a round rectangle are as round as on the screen, also when the radius is an
-- odd number (they were half a dot smaller)
on TestRoundCorners
   local tDrawing, tRadius
   _Make
   set the style of graphic "g" to "roundRect"
   repeat for each item tRadius in "15,16,7,1"
      set the roundRadius of graphic "g" to tRadius
      put _Drawing() into tDrawing
      -- (from where the upper edge ends)
      TestAssert "a radius of" && tRadius & ":" && tDrawing, \
            tDrawing contains space & (132 - tRadius / 2) && "82 m" or tRadius is 1 and tDrawing contains "82 82 50 40 re f"
   end repeat
end TestRoundCorners
