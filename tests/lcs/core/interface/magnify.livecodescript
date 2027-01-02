script "CoreInterfaceMagnify"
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
The magnify of an image: a stack called Magnify shows a part of it with each
pixel eight times as large, to paint in. The IDE has that stack, in
Toolset/palettes/revicons.rev. What shows the pixels there is a control that no
script can make.
*/

constant kStack = "MagnifyTest"

local sBefore, sCorner

on TestTeardown
   local tStack, tName
   choose browse tool
   repeat for each key tName in sBefore
      do "set the" && tName && "to sBefore[tName]"
   end repeat
   put empty into sBefore
   repeat for each item tStack in kStack & ",revIcons"
      if there is a stack tStack then
         delete stack tStack
      end if
   end repeat
end TestTeardown

-- An image of 100 by 60: red to the left of x = 50, blue from there
private command _MakeImage pName
   create image pName in card 1 of stack kStack
   set the rect of image pName of card 1 of stack kStack to 10, 10, 110, 70
   _MakeDataAgain pName
end _MakeImage

private command _MakeDataAgain pName
   local tRow, tData
   repeat 50 times
      put numToByte(0) & numToByte(255) & numToByte(0) & numToByte(0) after tRow
   end repeat
   repeat 50 times
      put numToByte(0) & numToByte(0) & numToByte(0) & numToByte(255) after tRow
   end repeat
   repeat 60 times
      put tRow after tData
   end repeat
   set the imageData of image pName of card 1 of stack kStack to tData
end _MakeDataAgain

-- With the IDE's stack in memory
private command _Prepare
   local tFile
   put TestGetIDERepositoryPath() & "/Toolset/palettes/revicons.rev" into tFile
   if there is not a file tFile then
      throw "SKIP the IDE's Magnify stack is not here"
   end if
   create stack kStack
   _MakeImage "one"
   _MakeImage "two"
   get the short name of stack tFile
end _Prepare

private function _Magnify pName
   return the magnify of image pName of card 1 of stack kStack
end _Magnify

private function _IsOpen
   return "Magnify" is among the lines of the openStacks
end _IsOpen

on TestMagnifyShowsAPart
   _Prepare
   set the defaultStack to kStack
   TestAssert "an image is not magnified at first", not _Magnify("one")
   TestAssert "   and Magnify is not open", not _IsOpen()

   set the magnify of image "one" of card 1 of stack kStack to true
   TestAssert "a script can have it magnified", _Magnify("one")
   TestAssert "   which opens Magnify", _IsOpen()
   -- (On a phone every stack is as large as the screen)
   if the platform is not among the items of "android,iphone" then
      TestAssertIs "   that shows 32 of its pixels across", the width of stack "Magnify", 32 * 8
      TestAssertIs "   and 32 down", the height of stack "Magnify", 32 * 8
   end if
   TestAssertIs "   and can be as wide as shows all", the maxWidth of stack "Magnify", 100 * 8
   TestAssertIs "   and as high", the maxHeight of stack "Magnify", 60 * 8
end TestMagnifyShowsAPart

on TestMagnifyOfOneImageAtATime
   _Prepare
   set the magnify of image "one" of card 1 of stack kStack to true
   set the magnify of image "two" of card 1 of stack kStack to true
   TestAssert "another image can be magnified", _Magnify("two")
   TestAssert "   and then the first is not", not _Magnify("one")
   TestAssert "   and Magnify stays open", _IsOpen()

   set the magnify of image "two" of card 1 of stack kStack to false
   TestAssert "a script can have it no more", not _Magnify("two")
   TestAssert "   which closes Magnify", not _IsOpen()
end TestMagnifyOfOneImageAtATime

on TestMagnifyEndsWithItsStack
   _Prepare
   set the magnify of image "one" of card 1 of stack kStack to true
   close stack "Magnify"
   TestAssert "an image is not magnified once Magnify is closed", not _Magnify("one")

   set the magnify of image "one" of card 1 of stack kStack to true
   TestAssert "   but can be again", _Magnify("one") and _IsOpen()
   delete image "one" of card 1 of stack kStack
   set the magnify of image "two" of card 1 of stack kStack to true
   TestAssert "   and so can another when it is deleted", _Magnify("two") and _IsOpen()
end TestMagnifyEndsWithItsStack

-- As in an app, which has no such stack
on TestMagnifyWithoutItsStack
   create stack kStack
   _MakeImage "one"
   set the magnify of image "one" of card 1 of stack kStack to true
   TestAssert "an image can be magnified without a stack to show it", _Magnify("one")
   TestAssert "   and no stack opens", not _IsOpen()

   -- Each of these draws the image anew, which stopped the engine
   select image "one" of card 1 of stack kStack
   TestAssert "   and the image can be selected", the selected of image "one" of card 1 of stack kStack
   select empty
   TestAssert "   and no more", not the selected of image "one" of card 1 of stack kStack

   set the magnify of image "one" of card 1 of stack kStack to false
   TestAssert "   and it is not magnified once a script says so", not _Magnify("one")
end TestMagnifyWithoutItsStack

private function _ColorAt pPixels, pX, pY
   local tPixel, tColor
   put byte (pY * 256 + pX) * 4 + 2 to (pY * 256 + pX) * 4 + 4 of pPixels into tPixel
   put byteToNum(byte 1 of tPixel), byteToNum(byte 2 of tPixel), byteToNum(byte 3 of tPixel) into tColor
   return tColor
end _ColorAt

on TestMagnifyShowsThePixels
   local tPixels, tX
   -- (On a phone Magnify is as large as the screen, and shows more of the image)
   TestSkipIf "mobile"
   _Prepare
   set the magnify of image "one" of card 1 of stack kStack to true
   -- The middle of the image: 34 to 66 across, so what is blue begins 16
   -- pixels from the left
   export snapshot from card 1 of stack "Magnify" to tPixels as raw argb
   TestAssertIs "Magnify is as large as it shows", the number of bytes in tPixels, 256 * 256 * 4
   repeat for each item tX in "4,64,127"
      TestAssertIs "red is red in Magnify at" && tX, _ColorAt(tPixels, tX, 100), "255,0,0"
   end repeat
   repeat for each item tX in "128,200,252"
      TestAssertIs "blue is blue in Magnify at" && tX, _ColorAt(tPixels, tX, 100), "0,0,255"
   end repeat
end TestMagnifyShowsThePixels

-- A script can make Magnify larger than the part of the image that it shows. Nothing is drawn
-- below the part then, as beside it: stray colours could be there
on TestMagnifyLargerThanThePart
   local tPixels, tBeside, tBelow, tX, tY, tOther
   -- (On a phone Magnify is as large as the screen)
   TestSkipIf "mobile"
   _Prepare
   set the magnify of image "one" of card 1 of stack kStack to true
   set the width of stack "Magnify" to 480
   set the height of stack "Magnify" to 480
   set the rect of magnifier 1 of card 1 of stack "Magnify" to 0, 0, 480, 480
   export snapshot from card 1 of stack "Magnify" to tPixels as raw argb
   TestAssertIs "Magnify can be larger", the number of bytes in tPixels, 480 * 480 * 4
   put byte (100 * 480 + 64) * 4 + 1 to (100 * 480 + 64) * 4 + 4 of tPixels into tX
   TestAssertIs "   and shows the part as before", byteToNum(byte 2 of tX), 255
   put byte (100 * 480 + 400) * 4 + 1 to (100 * 480 + 400) * 4 + 4 of tPixels into tBeside
   put 0 into tOther
   repeat with tY = 260 to 476 step 8
      repeat with tX = 4 to 476 step 8
         put byte (tY * 480 + tX) * 4 + 1 to (tY * 480 + tX) * 4 + 4 of tPixels into tBelow
         if tBelow is not tBeside then
            add 1 to tOther
         end if
      end repeat
   end repeat
   TestAssertIs "   and nothing below it, as there is nothing beside it", tOther, 0
end TestMagnifyLargerThanThePart

-- The rows of pPixels from pFirst on, which are as wide as Magnify, are all of
-- one color
private function _AreAlike pPixels, pFirst
   local tRows, tSame
   put byte pFirst * 256 * 4 + 1 to -1 of pPixels into tRows
   put byte 1 to 4 of tRows into tSame
   repeat while the number of bytes in tSame < the number of bytes in tRows
      put tSame after tSame
   end repeat
   return tRows is byte 1 to (the number of bytes in tRows) of tSame
end _AreAlike

-- When Magnify is larger than what it magnifies, there is nothing in the rest of
-- it. (It was full of dots)
on TestMagnifyLargerThanWhatItShows
   local tPixels
   TestSkipIf "mobile"
   _Prepare
   set the magnify of image "one" of card 1 of stack kStack to true
   set the height of stack "Magnify" to 400
   TestAssertIs "the magnifier is as large as its stack", the height of magnifier 1 of card 1 of stack "Magnify", 400
   export snapshot from card 1 of stack "Magnify" to tPixels as raw argb
   TestAssertIs "   and so is the picture of it", the number of bytes in tPixels, 256 * 400 * 4
   TestAssertIs "the last of the 32 rows is magnified", _ColorAt(tPixels, 200, 255), "0,0,255"
   TestAssert "   and there is nothing below it", _AreAlike(tPixels, 256)
   set the magnify of image "one" of card 1 of stack kStack to false

   -- An image without a size
   set the defaultStack to kStack
   put the dragSpeed into sBefore["dragSpeed"]
   set the dragSpeed to 0
   choose image tool
   drag from 200,200 to 150,150
   choose browse tool
   TestAssertIs "an image without a size", the width of image 3 && the height of image 3, "0 0"
   set the magnify of image 3 to true
   set the width of stack "Magnify" to 256
   set the height of stack "Magnify" to 100
   export snapshot from card 1 of stack "Magnify" to tPixels as raw argb
   TestAssert "   shows nothing at all in Magnify", _AreAlike(tPixels, 0)
end TestMagnifyLargerThanWhatItShows

-- What is drawn in Magnify is drawn in the image, a point for each eight there
on TestMagnifyPaints
   local tFile
   _Prepare
   put the penColor into sBefore["penColor"]
   put the dragSpeed into sBefore["dragSpeed"]
   put the grid into sBefore["grid"]
   set the penColor to "0,255,0"
   set the dragSpeed to 0
   set the grid to false
   set the magnify of image "one" of card 1 of stack kStack to true
   set the defaultStack to "Magnify"
   choose pencil tool
   drag from 44,44 to 124,44
   TestAssertIs "a line is drawn in the image from where the mouse went down", _GreenIn("one"), \
         "39,19 40,19 41,19 42,19 43,19 44,19 45,19 46,19 47,19 48,19 49,19"
   drag from 44,84 to 124,84
   TestAssertIs "   and another", the number of words of _GreenIn("one"), 22
   choose browse tool

   -- One that has a filename can't be drawn in
   put the tempName into tFile
   export image "two" of card 1 of stack kStack to file tFile as PNG
   set the filename of image "two" of card 1 of stack kStack to tFile
   set the magnify of image "two" of card 1 of stack kStack to true
   choose pencil tool
   drag from 44,44 to 124,44
   choose browse tool
   TestAssertIs "but not in one that has a filename", _GreenIn("two"), empty
   TestAssertIs "   which it keeps", the filename of image "two" of card 1 of stack kStack, tFile
   delete file tFile
end TestMagnifyPaints

-- The place of an image that Magnify has in its corner: 34,14, as it shows 32 by 32 from
-- its middle, or another on a phone, where it is as large as the screen once it has been
-- open. (A dot that is painted there says it)
private command _FindCornerOfMagnify
   repeat 2 times
      set the magnify of image "one" of card 1 of stack kStack to false
      set the magnify of image "one" of card 1 of stack kStack to true
   end repeat
   set the defaultStack to "Magnify"
   choose pencil tool
   drag from 4,4 to 4,4
   set the magnify of image "one" of card 1 of stack kStack to false
   put _GreenIn("one") into sCorner
   TestAssertIs "a dot is painted in Magnify", the number of words of sCorner, 1
end _FindCornerOfMagnify

-- A place of an image as one in Magnify. (In the middle of the eight by eight that are one
-- there)
private function _InMagnify pPoint
   return (item 1 of pPoint - item 1 of sCorner) * 8 + 4, (item 2 of pPoint - item 2 of sCorner) * 8 + 4
end _InMagnify

-- (The image is at 10,10 of its card)
private function _OnTheCard pPoint
   return item 1 of pPoint + 10, item 2 of pPoint + 10
end _OnTheCard

-- Each of the others that draws paints in Magnify what it paints in the image itself
on TestMagnifyPaintsWithEachTool
   local tName, tTool, tPoint, tThere, tBefore
   _Prepare
   repeat for each item tName in "penColor,brushColor,lineSize,filled,dragSpeed,grid,polySides,startAngle,arcAngle,roundRadius"
      do "put the" && tName && "into sBefore[tName]"
   end repeat
   set the penColor to "0,255,0"
   set the brushColor to "0,255,0"
   set the lineSize to 1
   set the filled to true
   set the dragSpeed to 0
   set the grid to false
   set the polySides to 4
   set the startAngle to 0
   set the arcAngle to 360
   set the roundRadius to 4
   _FindCornerOfMagnify
   repeat for each item tTool in "line,rectangle,oval,round rect,regular polygon,curve,polygon"
      _MakeDataAgain "one"
      _MakeDataAgain "two"
      do "choose" && tTool && "tool"
      set the defaultStack to kStack
      if tTool is "polygon" then
         -- (one click with the mouse at each, the last where it began. "click" ends a polygon)
         repeat for each word tPoint in "39,19 59,19 59,39 39,19"
            drag from _OnTheCard(tPoint) to _OnTheCard(tPoint)
         end repeat
      else
         drag from _OnTheCard("39,19") to _OnTheCard("59,39")
      end if
      put _GreenIn("two") into tThere

      set the magnify of image "one" of card 1 of stack kStack to true
      set the defaultStack to "Magnify"
      if tTool is "polygon" then
         repeat for each word tPoint in "39,19 59,19 59,39 39,19"
            drag from _InMagnify(tPoint) to _InMagnify(tPoint)
         end repeat
      else
         drag from _InMagnify("39,19") to _InMagnify("59,39")
      end if
      set the magnify of image "one" of card 1 of stack kStack to false
      TestAssert "the" && tTool && "tool paints in an image", the number of words of tThere >= 20
      TestAssertIs "   and the same in Magnify", _GreenIn("one"), tThere
   end repeat
   choose browse tool
end TestMagnifyPaintsWithEachTool

-- The places in an image that are green
private function _GreenIn pName
   local tData, tPlaces, tAt
   put the imageData of image pName of card 1 of stack kStack into tData
   repeat with tAt = 0 to 100 * 60 - 1
      if byteToNum(byte tAt * 4 + 2 of tData) is 0 and byteToNum(byte tAt * 4 + 3 of tData) is 255 then
         put tAt mod 100 & comma & tAt div 100 & space after tPlaces
      end if
   end repeat
   delete the last char of tPlaces
   return tPlaces
end _GreenIn
