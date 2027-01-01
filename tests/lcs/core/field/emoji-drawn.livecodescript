script "CoreFieldEmojiDrawn"
/*
Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT
ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

/*
Emoji on Linux are in their colours, as large as the text that they are in, and
where it has room for them (libgraphics/src/lnxtext.cpp). In LiveCode, and in
OXT-Beyond up to 0.2.10, they were grey and as large as their font has them,
which for the usual one is 136 pixels: over the text beside them, and cut off.
The room was right, and is as it was.

The tests have a font of their own, so that its pictures are the same everywhere
(tools/ci/tests/thirdparty/fonts/make_fonts.py). One is a red square with a blue
upper left quarter: as large as the text, with a fifth of it below the line that
letters stand on. The other is the same, but a tenth of that size larger on each
side. They are made for text of size 40. Letters are of another font.

Two more fonts have the same two as shapes: one with a color for each, and one with
what to paint each with, as Fedora has its emoji from Fedora 43 on. The engine drew
nothing of those, or gray shapes.
*/

constant kPictures = "Oxt Tiny Colour"
constant kLayers = "Oxt Tiny Layered"
constant kPaintings = "Oxt Tiny Painted"
constant kSquare = 57344
constant kLarge = 57345

local sFonts, sFamily

on TestSetup
   local tFolder
   TestSkipIfNot "platform", "Linux"
   -- (with -ui the engine has no fonts)
   TestSkipIfNot "ui"
   put TestGetEngineRepositoryPath() & "/tools/ci/tests/thirdparty/fonts/" into tFolder
   repeat for each item tName in "colour,layered,painted"
      put tFolder & "oxt-tiny-" & tName & ".ttf.fixture" & return after sFonts
   end repeat
   repeat for each line tFont in sFonts
      start using font file tFont
      if the result is not empty then throw "the font file" && tFont & ":" && the result
   end repeat
   put kPictures into sFamily
end TestSetup

on TestTeardown
   repeat for each line tFont in sFonts
      stop using font file tFont
   end repeat
end TestTeardown

private command _MakeField pText, pSize
   create stack "Emoji"
   set the defaultStack to "Emoji"
   set the rect of this stack to 0, 0, 600, 300
   create field "Text"
   set the rect of field "Text" to 10, 10, 590, 290
   set the threeD of field "Text" to false
   set the backgroundColor of field "Text" to "white"
   set the foregroundColor of field "Text" to "black"
   set the textFont of field "Text" to sFamily
   set the textSize of field "Text" to pSize
   set the text of field "Text" to pText
end _MakeField

-- The card as it looks: how wide it is, and four bytes for each pixel
private function _Picture pTimes
   local tPicture
   if pTimes is empty then put 1 into pTimes
   import snapshot from this card at size (600 * pTimes), (300 * pTimes)
   put the width of the last image into tPicture["width"]
   put the imageData of the last image into tPicture["pixels"]
   delete the last image
   return tPicture
end _Picture

private function _Pixel @pPicture, pX, pY
   local tFrom
   put (pY * pPicture["width"] + pX) * 4 + 2 into tFrom
   return byteToNum(byte tFrom of pPicture["pixels"]) & comma & \
         byteToNum(byte tFrom + 1 of pPicture["pixels"]) & comma & \
         byteToNum(byte tFrom + 2 of pPicture["pixels"])
end _Pixel

-- Where a picture has colours (and not white, black or grey) in a rect, and how
-- many of its pixels have
private function _Colored @pPicture, pRect
   local tRect, tCount, tColor
   put 0 into tCount
   repeat with tY = item 2 of pRect to item 4 of pRect - 1
      repeat with tX = item 1 of pRect to item 3 of pRect - 1
         put _Pixel(pPicture, tX, tY) into tColor
         if max(tColor) - min(tColor) < 32 then next repeat
         add 1 to tCount
         if tCount is 1 then
            put tX, tY, tX + 1, tY + 1 into tRect
         else
            put min(tX, item 1 of tRect) into item 1 of tRect
            put max(tX + 1, item 3 of tRect) into item 3 of tRect
            put tY + 1 into item 4 of tRect
         end if
      end repeat
   end repeat
   return tRect & return & tCount
end _Colored

-- Whether two rects are as good as the same: the edges of a picture that has not
-- the size it has in its font can be between two pixels
private function _Near pRect, pOther
   repeat with i = 1 to 4
      if not (abs(item i of pRect - item i of pOther) <= 1) then return false
   end repeat
   return true
end _Near

-- Where a square is, as its char says
private function _PlaceOf pChar, pSize
   local tLeft, tTop
   put the formattedLeft of char pChar of field "Text" into tLeft
   put the formattedBaseline of char pChar of field "Text" - round(pSize * 4 / 5) into tTop
   return tLeft, tTop, tLeft + pSize, tTop + pSize
end _PlaceOf

on TestAPictureAsTheFontHasIt
   local tPicture, tPlace, tFound
   _MakeField numToCodepoint(kSquare), 40
   put _Picture() into tPicture
   put _PlaceOf(1, 40) into tPlace
   put _Colored(tPicture, "0,0,600,300") into tFound
   TestAssertIs "it is where its char is", line 1 of tFound, tPlace
   TestAssertIs "all of it is there", line 2 of tFound, 1600
   TestAssertIs "the upper left quarter is blue", _Pixel(tPicture, item 1 of tPlace + 19, item 2 of tPlace + 19), "0,0,255"
   TestAssertIs "right of it is red", _Pixel(tPicture, item 1 of tPlace + 20, item 2 of tPlace + 19), "255,0,0"
   TestAssertIs "below it is red", _Pixel(tPicture, item 1 of tPlace + 19, item 2 of tPlace + 20), "255,0,0"
end TestAPictureAsTheFontHasIt

on TestAPictureIsAsLargeAsTheText
   local tPicture, tPlace, tFound
   repeat for each item tSize in "8,11,12,16,20,24,33,60,90,150"
      _MakeField numToCodepoint(kSquare), tSize
      put _Picture() into tPicture
      put _PlaceOf(1, tSize) into tPlace
      put _Colored(tPicture, "0,0,600,300") into tFound
      TestDiagnostic "size" && tSize & ": its place" && tPlace & ", found" && line 1 of tFound
      TestAssert "at size" && tSize && "it is where its char is", _Near(line 1 of tFound, tPlace)
      TestAssertIs "at size" && tSize && "its upper left quarter is blue", \
            _Pixel(tPicture, item 1 of tPlace + tSize div 4, item 2 of tPlace + tSize div 4), "0,0,255"
      TestAssertIs "at size" && tSize && "its lower right quarter is red", \
            _Pixel(tPicture, item 1 of tPlace + tSize * 3 div 4, item 2 of tPlace + tSize * 3 div 4), "255,0,0"
      delete stack "Emoji"
   end repeat
end TestAPictureIsAsLargeAsTheText

on TestTheOtherPictureIsAroundItsPlace
   local tPicture, tPlace
   -- (letters and pictures end where the text does, so it is between two others)
   _MakeField numToCodepoint(kSquare) & numToCodepoint(kLarge) & numToCodepoint(kSquare), 40
   put _Picture() into tPicture
   put _PlaceOf(2, 40) into tPlace
   TestAssertIs "it begins 4 pixels to the left", _Pixel(tPicture, item 1 of tPlace - 4, item 2 of tPlace), "0,0,255"
   TestAssertIs "to the left of that is the one before", _Pixel(tPicture, item 1 of tPlace - 5, item 2 of tPlace), "255,0,0"
   TestAssertIs "to its right is the one after", _Pixel(tPicture, item 3 of tPlace, item 2 of tPlace), "0,0,255"
end TestTheOtherPictureIsAroundItsPlace

on TestPicturesInALine
   local tPicture, tPlace, tFound, tText
   repeat for each item tSize in "12,20,40"
      put empty into tText
      repeat 9
         put numToCodepoint(kSquare) after tText
      end repeat
      _MakeField tText, tSize
      put _Picture() into tPicture
      repeat with i = 1 to 9
         put _PlaceOf(i, tSize) into tPlace
         TestAssertIs "at size" && tSize && "number" && i && "is blue on its left", \
               _Pixel(tPicture, item 1 of tPlace + tSize div 4, item 2 of tPlace + tSize div 4), "0,0,255"
         TestAssertIs "at size" && tSize && "number" && i && "is red on its right", \
               _Pixel(tPicture, item 1 of tPlace + tSize * 3 div 4, item 2 of tPlace + tSize div 4), "255,0,0"
      end repeat
      put _Colored(tPicture, "0,0,600,300") into tFound
      TestAssert "at size" && tSize && "nothing is beside them", item 3 of line 1 of tFound - item 3 of tPlace <= 1
      delete stack "Emoji"
   end repeat
end TestPicturesInALine

-- What a rect of the picture has in it
private function _Part @pPicture, pRect
   local tPart
   repeat with tY = item 2 of pRect to item 4 of pRect - 1
      put byte (tY * pPicture["width"] + item 1 of pRect) * 4 + 1 to (tY * pPicture["width"] + item 3 of pRect) * 4 of pPicture["pixels"] after tPart
   end repeat
   return tPart
end _Part

on TestLettersBesideIt
   local tWith, tWithout, tFirst, tLast, tAlone
   repeat for each item tSize in "12,18,30"
      _MakeField "HI" & numToCodepoint(kSquare) & "HI", tSize
      put _Picture() into tWith
      put _PlaceOf(3, tSize) into tFirst
      TestAssert "at size" && tSize && "a picture's room is as wide as it", \
            abs(the formattedLeft of char 4 of field "Text" - item 1 of tFirst - tSize) <= 1
      put the formattedLeft of char 4 of field "Text" into tLast
      put 18, 12, item 1 of tFirst, 90 into tAlone
      set the text of field "Text" to "HI"
      put _Picture() into tWithout
      TestAssertIs "at size" && tSize && "the letters before it are whole", _Part(tWith, tAlone), _Part(tWithout, tAlone)
      TestAssertIs "at size" && tSize && "the letters after it are whole", \
            _Part(tWith, (tLast, 12, tLast + item 1 of tFirst - 18, 90)), _Part(tWithout, tAlone)
      delete stack "Emoji"
   end repeat
end TestLettersBesideIt

on TestTheColorOfTheText
   local tBlack, tGreen, tPlace
   _MakeField "H" & numToCodepoint(kSquare), 40
   put _PlaceOf(2, 40) into tPlace
   put _Picture() into tBlack
   set the foregroundColor of field "Text" to "0,128,0"
   put _Picture() into tGreen
   TestAssertIs "a picture has its own", _Part(tGreen, tPlace), _Part(tBlack, tPlace)
   TestAssert "a letter has the text's", _Part(tGreen, (18, 12, item 1 of tPlace, 90)) is not _Part(tBlack, (18, 12, item 1 of tPlace, 90))
end TestTheColorOfTheText

on TestHalfTransparent
   local tPicture, tPlace, tColor, tCard
   _MakeField numToCodepoint(kSquare), 40
   set the blendLevel of field "Text" to 50
   put _Picture() into tPicture
   put _PlaceOf(1, 40) into tPlace
   put _Pixel(tPicture, item 1 of tPlace + 30, item 2 of tPlace + 30) into tColor
   -- (the card is as the desktop's theme has it, and not every one is nearly white)
   put _Pixel(tPicture, 595, 295) into tCard
   TestDiagnostic "red, half of it on" && tCard & ":" && tColor
   TestAssert "it has half its color", \
         _Near(tColor, ((255 + item 1 of tCard) / 2, item 2 of tCard / 2, item 3 of tCard / 2))
end TestHalfTransparent

-- As on a screen with twice as many pixels, or with a stack's scaleFactor of 2
on TestTwiceAsLarge
   local tPicture, tPlace, tFound
   _MakeField numToCodepoint(kSquare), 20
   put _PlaceOf(1, 20) into tPlace
   put _Picture(2) into tPicture
   put _Colored(tPicture, "0,0,300,200") into tFound
   TestAssert "it is where its char is", \
         _Near(line 1 of tFound, (2 * item 1 of tPlace, 2 * item 2 of tPlace, 2 * item 3 of tPlace, 2 * item 4 of tPlace))
   TestAssertIs "and as sharp as at that size", line 2 of tFound, 1600
end TestTwiceAsLarge

-- Of a picture that is far larger than the window only what shows is made. All of this one
-- has 256 megabytes
on TestThePartOfALargePicture
   local tPicture, tPlace, tX, tY, tBefore, tAfter
   put _MostMemory() into tBefore
   _MakeField numToCodepoint(kSquare), 8000
   set the dontWrap of field "Text" to true
   put _PlaceOf(1, 8000) into tPlace
   set the hScroll of field "Text" to item 1 of tPlace + 4000 - 300
   set the vScroll of field "Text" to item 2 of tPlace + 4000 - 150
   put _PlaceOf(1, 8000) into tPlace
   put item 1 of tPlace + 4000 into tX
   put item 2 of tPlace + 4000 into tY
   TestAssert "its middle shows:" && tX && tY, tX > 150 and tX < 450 and tY > 140 and tY < 160

   -- (Its font has it 40 pixels large, so its colors are 200 pixels apart)
   put _Picture() into tPicture
   put _MostMemory() into tAfter
   TestAssertIs "blue above to the left", _Pixel(tPicture, tX - 120, tY - 120), "0,0,255"
   TestAssertIs "red above to the right", _Pixel(tPicture, tX + 120, tY - 120), "255,0,0"
   TestAssertIs "red below to the left", _Pixel(tPicture, tX - 120, tY + 120), "255,0,0"
   TestAssertIs "red below to the right", _Pixel(tPicture, tX + 120, tY + 120), "255,0,0"
   TestAssert "no memory for what does not show:" && tBefore && tAfter, tAfter - tBefore < 100000
end TestThePartOfALargePicture

-- The most memory that the engine has had, in KB
private function _MostMemory
   return word 2 of shell("grep VmHWM /proc/" & the processId & "/status")
end _MostMemory

on TestTheLinesOfAFontOfPictures
   repeat for each item tSize in "10,20,40,80"
      _MakeField numToCodepoint(kSquare) & return & numToCodepoint(kSquare), tSize
      set the fixedLineHeight of field "Text" to false
      TestAssert "at size" && tSize && "a line is as high as the text", abs(the formattedHeight of line 1 of field "Text" - tSize) <= 1
      TestAssert "at size" && tSize && "a fifth of it is below its letters", \
            abs(the formattedBaseline of line 1 of field "Text" - the formattedTop of line 1 of field "Text" - tSize * 4 / 5) <= 1
      delete stack "Emoji"
   end repeat
end TestTheLinesOfAFontOfPictures

-- What the text beside a picture leaves for it is as it was
on TestWidths
   local tOne
   repeat for each item tSize in "10,16,40,100"
      _MakeField numToCodepoint(kSquare), tSize
      put the formattedWidth of field "Text" into tOne
      set the text of field "Text" to numToCodepoint(kSquare) & numToCodepoint(kSquare) & numToCodepoint(kSquare)
      TestAssertIs "at size" && tSize && "each is as wide as the text is high", the formattedWidth of field "Text" - tOne, 2 * tSize
      delete stack "Emoji"
   end repeat
end TestWidths

-- The fonts of shapes that can be drawn here. What the second one paints is drawn by
-- the cairo that this engine has loaded, from version 1.18 on. (The file of that one
-- is libcairo.so.2.11800.0.)
private function _Shapes
   if word 1 of shell("sed -n 's/.*\/libcairo\.so\.2\.\([0-9]*\)\.[0-9]*$/\1/p' /proc/" & the processId & "/maps") >= 11800 then
      return kLayers & comma & kPaintings
   end if
   TestSkip "what a font paints", "the cairo of this computer is older than 1.18"
   return kLayers
end _Shapes

on TestShapesAreWhereAPictureIs
   local tPicture, tText, tShapes, tColored
   put _Shapes() into tShapes
   put numToCodepoint(kSquare) & numToCodepoint(kLarge) & "HI" & numToCodepoint(kSquare) into tText
   repeat for each item tSize in "20,40,60,80"
      put kPictures into sFamily
      _MakeField tText, tSize
      put _Picture() into tPicture
      delete stack "Emoji"
      put _Colored(tPicture, "0,0,600,200") into tColored
      TestAssert "at size" && tSize && "the pictures have colors", line 2 of tColored > 0
      repeat for each item tFamily in tShapes
         put tFamily into sFamily
         _MakeField tText, tSize
         put _Picture() into tPicture
         delete stack "Emoji"
         TestAssertIs tFamily && "at size" && tSize && "has colors in the same places", \
               _Colored(tPicture, "0,0,600,200"), tColored
      end repeat
   end repeat
end TestShapesAreWhereAPictureIs

on TestShapesAreAsLargeAsTheText
   local tPicture, tPlace, tFound
   repeat for each item tFamily in _Shapes()
      put tFamily into sFamily
      repeat for each item tSize in "8,11,12,16,24,33,150"
         _MakeField numToCodepoint(kSquare), tSize
         put _Picture() into tPicture
         put _PlaceOf(1, tSize) into tPlace
         put _Colored(tPicture, "0,0,600,300") into tFound
         TestDiagnostic tFamily && "at size" && tSize & ": its place" && tPlace & ", found" && line 1 of tFound
         TestAssert tFamily && "at size" && tSize && "is where its char is", _Near(line 1 of tFound, tPlace)
         TestAssertIs tFamily && "at size" && tSize && "has a blue upper left quarter", \
               _Pixel(tPicture, item 1 of tPlace + tSize div 4, item 2 of tPlace + tSize div 4), "0,0,255"
         TestAssertIs tFamily && "at size" && tSize && "has a red lower right quarter", \
               _Pixel(tPicture, item 1 of tPlace + tSize * 3 div 4, item 2 of tPlace + tSize * 3 div 4), "255,0,0"
         delete stack "Emoji"
      end repeat
   end repeat
end TestShapesAreAsLargeAsTheText
