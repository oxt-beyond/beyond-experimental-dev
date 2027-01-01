script "CorePrintingDrawingsInAPDF"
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

-- What a card looks like in a PDF: each style of graphic with its border and its inside,
-- dashes, arrows and markers, every kind of gradient, the inks, and pictures of each
-- format, turned and enlarged.
--
-- A page is drawn by lines of numbers and words, which are looked at here: "82 82 50 40
-- re f" fills a rectangle of 50 by 40. The card's corner is at 72,72 (the printMargins),
-- and the y of a page counts from above, as the first line of each page turns it over.
-- m goes to a point, l draws a line to it and c a curve; S draws the border and f the
-- inside. What a PDF has no words for, such as some inks, is a picture in it ("Do").

local sFolder

-- <svg width='40' height='20'><rect x='0' y='0' width='20' height='20' fill='red'/>
-- <rect x='20' y='0' width='10' height='10' fill='currentColor'/></svg>, as the library of
-- drawings compiles it
constant kDrawing = "TENEAAAAIEIAAKBBEQAAAAAAgEAAAIA/AACAPwAAgD8AAIA/AAAAAAAAAAAAAIA/AAAAAAAAAAAAAAAAAACgQQAAoEEAAKBBAAAAAAAAIEEAACBBFAAAAAUABAAMCAIGAwcCAQkACw0CBQ0A"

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
   set the printMargins to 72, 72, 72, 72
   open printing to pdf tFile
   print card 1 of stack "Drawings"
   close printing
   return url ("binfile:" & tFile)
end _PDF

-- The streams of a PDF, unpacked, numbered from 1. (Each is packed as gzip does it, but
-- for the header and what comes after it: a checksum, which "decompress" does not look
-- at, and the length, for which more than there is does no harm.) With pOnly those alone
-- that say so of themselves.
private function _Streams pPDF, pOnly
   local tAt, tFound, tLength, tStreams, tCount, tKept
   put 0 into tAt
   repeat
      put byteOffset("/Filter /FlateDecode", pPDF, tAt) into tFound
      if tFound is 0 then exit repeat
      add tFound to tAt
      put byteOffset(">>" & lf & "stream" & lf, pPDF, tAt) into tFound
      if tFound is 0 then exit repeat
      put pOnly is empty or byte tAt to tAt + tFound of pPDF contains pOnly into tKept
      add tFound + 9 to tAt
      put byteOffset(lf & "endstream", pPDF, tAt) into tLength
      if tLength is 0 then exit repeat
      if tKept then
         add 1 to tCount
         put decompress(binaryEncode("H*", "1f8b0800000000000003") & byte tAt + 3 to tAt + tLength - 5 of pPDF \
               & binaryEncode("ii", 0, 1000000)) into tStreams[tCount]
      end if
      add tLength to tAt
   end repeat
   return tStreams
end _Streams

-- How the page is drawn, in one line, from after the card's white on
private function _Drawing pPDF
   local tStreams, tDrawing, tIndex, tFrom, tTo
   if pPDF is empty then put _PDF() into pPDF
   put _Streams(pPDF) into tStreams
   -- (the others are pictures, letters and the objects' places)
   repeat for each key tIndex in tStreams
      if tStreams[tIndex] begins with "1 0 0 -1 0 792 cm" then put tStreams[tIndex] into tDrawing
   end repeat
   replace lf with space in tDrawing
   -- (of 200 by 100, or as large as the screen on a phone)
   if matchChunk(tDrawing, "(72 72 [0-9.]+ [0-9.]+ re f)", tFrom, tTo) then delete char 1 to tTo of tDrawing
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

-- Each style: the border alone, and with the inside
on TestStyles
   local tStyle, tFilled, tDrawing, tExpected, tWords, tCounts
   put "m1 l2 S1" into tExpected["line false"]
   put "m1 l2 S1" into tExpected["line true"]
   put "re1 S1" into tExpected["rectangle false"]
   -- (the inside and the border, one after the other or both in one)
   put "re2 f1 S1,re1 B1" into tExpected["rectangle true"]
   put "c4 h1 S1" into tExpected["oval false"]
   put "l1 c8 h2 f1 S1" into tExpected["oval true"]
   put "m1 l2 S1" into tExpected["curve false"]
   put "l4 h1 f1 S1" into tExpected["curve true"]
   put "l3 h1 S1" into tExpected["regular false"]
   put "l3 h1 B1" into tExpected["regular true"]
   put "m1 l2 S1" into tExpected["polygon false"]
   put "l2 h1 B1" into tExpected["polygon true"]
   put "l3 c4 h1 S1" into tExpected["roundrect false"]
   put "l6 c8 h2 f1 S1,l3 c4 h1 B1" into tExpected["roundrect true"]
   repeat for each item tStyle in "line,rectangle,oval,curve,regular,polygon,roundrect"
      repeat for each item tFilled in "false,true"
         _Make
         set the style of graphic "g" to tStyle
         set the lineSize of graphic "g" to 1
         set the filled of graphic "g" to tFilled
         if tStyle is among the items of "line,curve,polygon" then
            set the points of graphic "g" to "10,10" & return & "60,50" & return & "60,10"
         end if
         put _Drawing() into tDrawing
         -- (a closed shape goes back to its first point too, which is another "m", and
         -- only a rectangle is drawn by "re", which limits what is drawn elsewhere)
         put "l c h f S B" into tWords
         if "m1" is in tExpected[tStyle && tFilled] then put "m l c h f S B" into tWords
         if tStyle is "rectangle" then put "re l c h f S B" into tWords
         put _Count(tDrawing, tWords) into tCounts
         if tCounts is among the items of tExpected[tStyle && tFilled] then put tCounts into tExpected[tStyle && tFilled]
         TestAssertIs tStyle && tFilled, tCounts, tExpected[tStyle && tFilled]
      end repeat
   end repeat
end TestStyles

-- A part of an oval: two curves, and with the inside lines to its middle
on TestArcs
   local tDrawing
   _Make
   set the style of graphic "g" to "oval"
   set the startAngle of graphic "g" to 0
   set the arcAngle of graphic "g" to 180
   put _Drawing() into tDrawing
   TestAssertIs "the inside alone", _Count(tDrawing, "l c h f S"), "l1 c2 h1 f1"
   set the lineSize of graphic "g" to 1
   set the filled of graphic "g" to false
   put _Drawing() into tDrawing
   TestAssertIs "the border alone", _Count(tDrawing, "m l c h f S"), "m1 c2 S1"
   set the startAngle of graphic "g" to 30
   set the arcAngle of graphic "g" to 200
   TestAssertIs "a part that is in three quarters", _Count(_Drawing(), "m l c h f S"), "m1 c3 S1"
   set the arcAngle of graphic "g" to 0
   TestAssertIs "nothing of it", _Count(_Drawing(), "l c f"), empty
end TestArcs

on TestLines
   local tDrawing, tStyle
   _Make
   set the style of graphic "g" to "line"
   set the lineSize of graphic "g" to 3
   set the points of graphic "g" to "10,10" & return & "60,50"
   set the dashes of graphic "g" to "5,3"
   put _Drawing() into tDrawing
   TestAssert "dashes:" && tDrawing, tDrawing contains "[ 5 3] 0 d"
   TestAssert "how thick it is", tDrawing contains " 3 w "
   set the dashes of graphic "g" to empty
   TestAssert "no dashes", _Drawing() contains "[] 0.0 d"
   set the startArrow of graphic "g" to true
   set the endArrow of graphic "g" to true
   put _Drawing() into tDrawing
   TestAssertIs "an arrow at each end", _Count(tDrawing, "S f"), "S1 f2"
   -- two dots high, and two wide, which a border of one dot fills
   repeat for each item tStyle in "rectangle,oval"
      _Make
      set the style of graphic "g" to tStyle
      set the filled of graphic "g" to false
      set the lineSize of graphic "g" to 1
      set the rect of graphic "g" to 10, 10, 60, 12
      TestAssertIs tStyle && "two dots high", _Count(_Drawing(), "S"), "S1"
      set the rect of graphic "g" to 10, 10, 12, 60
      TestAssertIs tStyle && "two dots wide", _Count(_Drawing(), "S"), "S1"
   end repeat
end TestLines

-- A line of one point is a dot, as large as the line is wide
on TestDots
   local tDrawing
   _Make
   set the style of graphic "g" to "curve"
   set the filled of graphic "g" to false
   set the foregroundColor of graphic "g" to "0,0,255"
   set the lineSize of graphic "g" to 3
   set the points of graphic "g" to "10,10" & return & "60,50" & return & return & "20,40"
   put _Drawing() into tDrawing
   TestAssertIs "the line and the dot", _Count(tDrawing, "m l S re f"), "m1 l1 S1 re1 f1"
   TestAssert "where the dot is", tDrawing contains "91 111 3 3 re f"
   set the lineSize of graphic "g" to 4
   put _Drawing() into tDrawing
   TestAssert "a dot of an even size:" && tDrawing, tDrawing contains "4 4 re f"
end TestDots

on TestMarkers
   local tDrawing
   _Make
   set the style of graphic "g" to "polygon"
   set the lineSize of graphic "g" to 1
   set the filled of graphic "g" to false
   set the points of graphic "g" to "10,10" & return & "60,50" & return & "60,10"
   set the markerPoints of graphic "g" to "0,0" & return & "5,5" & return & "0,5"
   set the markerDrawn of graphic "g" to true
   put _Drawing() into tDrawing
   TestAssertIs "a marker at each point", _Count(tDrawing, "S"), "S4"
   set the markerDrawn of graphic "g" to false
   TestAssertIs "no markers", _Count(_Drawing(), "S"), "S1"
end TestMarkers

-- The dots of the last picture of a PDF, with three bytes for each dot
private function _Dots pPDF
   local tStreams
   put _Streams(pPDF, "/DeviceRGB") into tStreams
   return tStreams[the number of elements of tStreams]
end _Dots

-- Which of red, green and blue the picture of a PDF has somewhere, almost pure
private function _Colours pPDF
   local tIndex, tData, tDot, tFound, tOut
   -- (the picture is of 50 by 40, four times as fine)
   put _Dots(pPDF) into tData
   repeat with tDot = 0 to 31999 step 7
      get byte tDot * 3 + 1 to tDot * 3 + 3 of tData
      if byteToNum(byte 1 of it) > 230 then put true into tFound["red"]
      if byteToNum(byte 2 of it) > 230 then put true into tFound["green"]
      if byteToNum(byte 3 of it) > 230 then put true into tFound["blue"]
   end repeat
   repeat for each item tIndex in "red,green,blue"
      if tFound[tIndex] then put comma & tIndex after tOut
   end repeat
   return char 2 to -1 of tOut
end _Colours

-- The linear and the radial one are a PDF's own ("sh"); the others are a picture
on TestGradients
   local tKind, tPDF
   repeat for each item tKind in "linear,radial,conical,diamond,spiral,xy,sqrtxy"
      _Make
      set the fillGradient["type"] of graphic "g" to tKind
      set the fillGradient["ramp"] of graphic "g" to "0.0,255,0,0" & return & "0.5,0,255,0" & return & "1.0,0,0,255"
      put _PDF() into tPDF
      if tKind is among the items of "linear,radial" then
         TestAssert tKind && "is a shading", tPDF contains "/ShadingType" && item offset(tKind, "linearradial") div 6 + 1 of "2,3"
         TestAssertIs tKind && "is no picture", tPDF contains "/Subtype /Image", false
      else
         TestAssert tKind && "is a picture", tPDF contains "/Subtype /Image"
         TestAssertIs tKind && "has the ramp's colours in it", _Colours(tPDF), "red,green,blue"
      end if

      -- and as the colour of a border
      set the fillGradient["type"] of graphic "g" to "none"
      set the filled of graphic "g" to false
      set the lineSize of graphic "g" to 6
      set the strokeGradient["type"] of graphic "g" to tKind
      set the strokeGradient["ramp"] of graphic "g" to "0.0,255,0,0" & return & "1.0,0,0,255"
      set the strokeGradient["mirror"] of graphic "g" to true
      set the strokeGradient["repeat"] of graphic "g" to 2
      put _PDF() into tPDF
      if tKind is among the items of "linear,radial" then
         TestAssert tKind && "is the colour of a border", tPDF contains "/PatternType 2"
      else TestAssert tKind && "is a picture of a border", tPDF contains "/Subtype /Image"
   end repeat
end TestGradients

-- Most of the blend inks are a PDF's own too
on TestInks
   local tInk, tName, tPDF
   repeat for each item tInk in "Multiply,Screen,Overlay,Darken,Lighten,Dodge:ColorDodge,Burn:ColorBurn,HardLight,SoftLight,Difference,Exclusion"
      _Make
      set the itemDelimiter to ":"
      put item -1 of tInk into tName
      put item 1 of tInk into tInk
      set the itemDelimiter to comma
      set the ink of graphic "g" to "blend" & tInk
      put _PDF() into tPDF
      TestAssert "blend" & tInk && "is the PDF's" && tName, tPDF contains "/BM /" & tName
   end repeat
   repeat for each item tInk in "blendDstOver,blendSrcAtop,blendXor,blendPlus,blendSrc,blendSrcIn,blendClear,srcAnd,srcXor,notSrcCopy,addPin"
      _Make
      set the ink of graphic "g" to tInk
      TestAssert tInk && "is a picture", _PDF() contains "/Subtype /Image"
   end repeat
   _Make
   set the ink of graphic "g" to "blendDst"
   TestAssertIs "blendDst leaves what is there", _Count(_Drawing(), "re f Do"), empty
   set the ink of graphic "g" to "blendSrcOver"
   TestAssertIs "blendSrcOver is drawn", _Drawing(), "1 0 0 rg 82 82 50 40 re f Q"
   set the blendLevel of graphic "g" to 50
   put _PDF() into tPDF
   TestAssert "half to be seen", tPDF contains "/ca 0.50" or tPDF contains "/ca 0.49"
end TestInks

on TestEffects
   local tEffect
   repeat for each item tEffect in "dropShadow,innerShadow,outerGlow,innerGlow,colorOverlay"
      _Make
      do "set the" && tEffect & "[" & quote & "color" & quote & "] of graphic 1 to" && quote & "0,0,255" & quote
      TestAssert "a graphic with" && tEffect && "is a picture", _PDF() contains "/Subtype /Image"
   end repeat
end TestEffects

-- Pictures of each format, in their own size, turned, enlarged and with an ink
on TestPictures
   local tFormat, tData, tPicture, tDrawing, tPDF
   repeat 400
      put binaryEncode("CCCC", 0, 255, 0, 0) after tData
   end repeat
   repeat for each item tFormat in "JPEG,GIF,PNG,BMP"
      _Make
      delete graphic "g"
      create image "i"
      set the rect of image "i" to 10, 10, 30, 30
      set the imageData of image "i" to tData
      do "export image" && quote & "i" & quote && "to tPicture as" && tFormat
      set the text of image "i" to tPicture
      put _PDF() into tPDF
      TestAssertIs tFormat && "is in the PDF once", _CountOf("/Subtype /Image", tPDF), 1
      put _Drawing() into tDrawing
      TestAssert tFormat && "where it is", tDrawing contains "20 0 0 -20 82 102 cm"
      set the angle of image "i" to 90
      TestAssert tFormat && "turned", _Drawing() contains "0 -20 -20 0 102 102 cm" or _Drawing() contains "-20 -20 "
      set the angle of image "i" to 0
      set the lockLocation of image "i" to true
      set the rect of image "i" to 10, 10, 90, 60
      TestAssert tFormat && "enlarged", _Drawing() contains "80 0 0 -50 82 132 cm"
      set the ink of image "i" to "blendMultiply"
      put _PDF() into tPDF
      TestAssert tFormat && "with an ink", tPDF contains "/BM /Multiply"
   end repeat
end TestPictures

private function _CountOf pText, pIn
   local tAt, tCount
   put 0 into tCount
   put 0 into tAt
   repeat
      get byteOffset(pText, pIn, tAt)
      if it is 0 then return tCount
      add it to tAt
      add 1 to tCount
   end repeat
end _CountOf

-- Lines under and through text, boxes and colours behind it, and the grid of a field
on TestText
   local tDrawing, tStyle, tPlain
   _Make
   delete graphic "g"
   create field "f"
   set the showBorder of field "f" to false
   set the opaque of field "f" to false
   set the rect of field "f" to 10, 10, 190, 40
   set the text of field "f" to "word"
   put _Count(_Drawing(), "BT re l f S") into tPlain
   TestAssertIs "plain text", tPlain, "BT1"
   repeat for each item tStyle in "underline,strikeOut"
      set the textStyle of char 1 to -1 of field "f" to tStyle
      TestAssertIs tStyle && "is a thin rectangle", _Count(_Drawing(), "BT re f"), "BT1 re1 f1"
   end repeat
   set the textStyle of char 1 to -1 of field "f" to "box"
   put _Drawing() into tDrawing
   TestAssert "a box has lines" && _Count(tDrawing, "BT re l f S"), _Count(tDrawing, "BT re l f S") is not "BT1"
   set the textStyle of char 1 to -1 of field "f" to "threeDBox"
   put _Drawing() into tDrawing
   TestAssert "a threeDBox has lines" && _Count(tDrawing, "BT re l f S"), _Count(tDrawing, "BT re l f S") is not "BT1"
   set the textStyle of char 1 to -1 of field "f" to "plain"
   set the backgroundColor of line 1 of field "f" to "0,255,0"
   TestAssert "the colour behind a line", _Drawing() contains "0 1 0 rg"
   set the backgroundColor of line 1 of field "f" to empty
   set the text of field "f" to "a" & tab & "b" & return & "c" & tab & "d"
   set the tabStops of field "f" to 40
   put _Drawing() into tDrawing
   set the vGrid of field "f" to true
   set the hGrid of field "f" to true
   TestAssert "a grid has lines", the number of words of _Drawing() > the number of words of tDrawing + 10
end TestText

private function _If pIs, pThen, pElse
   if pIs then return pThen
   return pElse
end _If

-- The inside of a polygon that crosses itself, by each rule, without and with a border
on TestFillRules
   local tRule
   repeat for each item tRule in "none,evenodd,nonzero"
      _Make
      set the style of graphic "g" to "polygon"
      set the antialiased of graphic "g" to true
      set the fillRule of graphic "g" to tRule
      set the points of graphic "g" to "10,50" & return & "35,10" & return & "60,50" & return & "10,20" & return & "60,20"
      TestAssertIs tRule, _Count(_Drawing(), "l h f f* B B*"), "l4 h1" && _If(tRule is "evenodd", "f*1", "f1")
      set the lineSize of graphic "g" to 1
      TestAssertIs tRule && "with a border", _Count(_Drawing(), "l h f f* B B*"), "l4 h1" && _If(tRule is "evenodd", "B*1", "B1")
   end repeat
end TestFillRules

-- A drawing, whose "currentColor" is the background colour of its image, is a picture
on TestADrawing
   local tPDF
   _Make
   delete graphic "g"
   create image "i"
   set the text of image "i" to base64Decode(kDrawing)
   set the backgroundColor of image "i" to "0,0,255"
   set the topLeft of image "i" to 10, 10
   put _PDF() into tPDF
   TestAssert "where it is", _Drawing(tPDF) contains "40 0 0 -20 82 102 cm"
   TestAssertIs "both colours are in it", _Colours(tPDF), "red,blue"
end TestADrawing

-- What is under a graphic whose ink a PDF does not have is drawn once more, into the picture
-- of both, and has to look there as it does on the screen. (This ink shows what is under it.)
private command _Object pKind
   _Make
   switch word 1 of pKind
      case "line"
      case "polygon"
      case "curve"
      case "oval"
      case "roundrect"
      case "rectangle"
      case "regular"
         set the style of graphic "g" to word 1 of pKind
         set the rect of graphic "g" to 14, 14, 56, 46
         if word 1 of pKind is among the items of "line,polygon,curve" then
            set the points of graphic "g" to "14,14" & return & "56,46" & return & "56,14"
         end if
         set the foregroundColor of graphic "g" to "0,0,255"
         set the lineSize of graphic "g" to item itemOffset(word 2 of pKind, "inside,border,both,dashes,arc,path") of "0,4,4,4,4,0"
         set the filled of graphic "g" to word 2 of pKind is among the items of "inside,both,path"
         if word 2 of pKind is "dashes" then set the dashes of graphic "g" to "6,4"
         if word 2 of pKind is "arc" then set the arcAngle of graphic "g" to 200
         if word 2 of pKind is "path" then
            set the antialiased of graphic "g" to true
            set the fillRule of graphic "g" to "evenodd"
         end if
         break
      case "field"
         delete graphic "g"
         create field "f"
         set the rect of field "f" to 10, 10, 60, 50
         set the showBorder of field "f" to false
         set the backgroundColor of field "f" to "255,255,0"
         set the textSize of field "f" to 24
         if word 2 of pKind is "latin" then set the text of field "f" to "MM"
         else set the text of field "f" to numToCodepoint(0x416) & numToCodepoint(0x416)
         break
      case "image"
         delete graphic "g"
         create image "i"
         set the text of image "i" to base64Decode(kDrawing)
         set the backgroundColor of image "i" to "0,0,255"
         set the topLeft of image "i" to 14, 14
         break
      case "gradient"
         set the fillGradient["type"] of graphic "g" to word 2 of pKind
         set the fillGradient["ramp"] of graphic "g" to "0.0,255,0,0" & return & "1.0,0,0,255"
         break
      case "group"
         group graphic "g"
         set the blendLevel of group 1 to 50
         break
   end switch
   create graphic "over"
   set the style of graphic "over" to "rectangle"
   set the filled of graphic "over" to true
   set the lineSize of graphic "over" to 0
   set the backgroundColor of graphic "over" to "0,200,200"
   set the rect of graphic "over" to 10, 10, 60, 50
   set the ink of graphic "over" to "blendDstOver"
end _Object

-- The mean red, green and blue of each quarter of a picture, with pBytes for each dot, the
-- last three of which are its colour. (Looked at in 100 by 80 places.)
private function _Means pDots, pWidth, pHeight, pBytes
   local tX, tY, tPart, tDot, tSum, tMeans
   repeat with tY = 0 to 79
      repeat with tX = 0 to 99
         put trunc((tY + 0.5) / 80 * pHeight) * pWidth + trunc((tX + 0.5) / 100 * pWidth) into tDot
         repeat with tPart = 1 to 3
            add byteToNum(byte (tDot + 1) * pBytes - 3 + tPart of pDots) to tSum[(tY div 40 * 2 + tX div 50) * 3 + tPart]
         end repeat
      end repeat
   end repeat
   repeat with tPart = 1 to 12
      put tSum[tPart] / 2000 into item tPart of tMeans
   end repeat
   return tMeans
end _Means

-- The largest difference between the printed and the shown quarters of pKind
private function _Difference pKind
   local tPicture, tPrinted, tShown, tPart, tWorst
   _Object pKind
   -- (the picture has 300 dots for an inch, where the card has 72)
   put _Means(_Dots(_PDF()), 209, 167, 3) into tPrinted
   export snapshot from rect "10,10,60,50" of card 1 of stack "Drawings" at size 200, 160 to tPicture as PNG
   create image "Work"
   set the text of image "Work" to tPicture
   put _Means(the imageData of image "Work", 200, 160, 4) into tShown
   put 0 into tWorst
   repeat with tPart = 1 to 12
      put max(tWorst, abs(item tPart of tPrinted - item tPart of tShown)) into tWorst
   end repeat
   return tWorst
end _Difference

on TestUnderAPicture
   local tKind, tDifference
   repeat for each item tKind in "rectangle inside,rectangle border,rectangle both,rectangle dashes,oval inside,oval border,oval arc,roundrect inside,roundrect border,line border,line dashes,polygon inside,polygon border,polygon path,curve both,regular both,field latin,field cyrillic,image,gradient linear,gradient diamond,group"
      put _Difference(tKind) into tDifference
      TestAssert tKind && "is as on the screen:" && tDifference, tDifference < 15
   end repeat
end TestUnderAPicture
