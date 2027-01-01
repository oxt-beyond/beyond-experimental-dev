script "CoreGraphicsFlippedPictures"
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

-- Pictures that are flipped. One whose dots the image has itself is turned over there. One
-- that is a file stays as it is in the file, and is only shown the other way round: it was on
-- the screen, but its imageData and alphaData, and what "export image" writes of it, were
-- empty. With the resizeQuality "best" they were not, but a picture that is shown in another
-- size was not flipped at all.
-- And pictures two dots wide or high, which "best" gave other colors than they have

local sFile

on TestSetup
   TestSkipIf "environment", "server"
end TestSetup

on TestTeardown
   if there is a stack "FlippedPictures" then
      delete stack "FlippedPictures"
   end if
   if sFile is not empty and there is a file sFile then
      delete file sFile
   end if
   put empty into sFile
end TestTeardown

-- An image of pDots: a line for each row, and a letter for each dot, red, green, blue, white,
-- black or - for nothing. pFile: whether the picture is a file
private command MakePicture pDots, pFile
   local tRow, tDot, tData, tAlpha, tPNG
   if there is a stack "FlippedPictures" then
      delete stack "FlippedPictures"
   end if
   create invisible stack "FlippedPictures"
   set the defaultStack to "FlippedPictures"
   create image "picture"
   set the rect of image "picture" to 0, 0, the number of chars of line 1 of pDots, the number of lines of pDots
   repeat for each line tRow in pDots
      repeat for each char tDot in tRow
         put binaryEncode("CCCC", 0, PartOf(tDot, "rw"), PartOf(tDot, "gw"), PartOf(tDot, "bw")) after tData
         put numToByte(PartOf(tDot, "rgbwk")) after tAlpha
      end repeat
   end repeat
   set the alphaData of image "picture" to tAlpha
   set the imageData of image "picture" to tData
   export image "picture" to tPNG as PNG
   delete image "picture"
   create image "picture"
   if pFile then
      put the tempName & ".png" into sFile
      put tPNG into url ("binfile:" & sFile)
      set the filename of image "picture" to sFile
   else
      set the text of image "picture" to tPNG
   end if
end MakePicture

private function PartOf pDot, pDots
   if pDot is in pDots then
      return 255
   end if
   return 0
end PartOf

-- The dots of an image as MakePicture takes them, or ? for another color. "good" and "best" mix
-- the colors where two meet, so a color is one when it is nearly that
private function DotsOf pImage
   local tData, tAlpha, tAt, tDots, tX, tY, tColor, tPart
   put the imageData of image pImage into tData
   put the alphaData of image pImage into tAlpha
   repeat with tY = 1 to the height of image pImage
      if tY > 1 then
         put return after tDots
      end if
      repeat with tX = 1 to the width of image pImage
         add 1 to tAt
         if byteToNum(byte tAt of tAlpha) < 100 then
            put "-" after tDots
            next repeat
         end if
         put empty into tColor
         repeat with tPart = 2 to 4
            get byteToNum(byte (tAt - 1) * 4 + tPart of tData)
            if it > 155 then
               put 1 after tColor
            else if it < 100 then
               put 0 after tColor
            else
               put "?" after tColor
            end if
         end repeat
         switch tColor
            case "100"
               put "r" after tDots
               break
            case "010"
               put "g" after tDots
               break
            case "001"
               put "b" after tDots
               break
            case "111"
               put "w" after tDots
               break
            case "000"
               put "k" after tDots
               break
            default
               put "?" after tDots
         end switch
      end repeat
   end repeat
   return tDots
end DotsOf

-- What is drawn of the image, or written of it
private function DotsDrawn
   local tPNG
   export snapshot from image "picture" to tPNG as PNG
   return DotsIn(tPNG)
end DotsDrawn

private function DotsWritten
   local tPNG
   export image "picture" to tPNG as PNG
   return DotsIn(tPNG)
end DotsWritten

private function DotsIn pPNG
   local tDots
   create image "another"
   set the text of image "another" to pPNG
   put DotsOf("another") into tDots
   delete image "another"
   return tDots
end DotsIn

private command CheckPicture pWhat, pDots
   TestAssertIs pWhat, DotsOf("picture"), pDots
   TestAssertIs pWhat & ", as it is drawn", DotsDrawn(), pDots
   TestAssertIs pWhat & ", as it is written", DotsWritten(), pDots
end CheckPicture

-- A picture of four by three that is another one whichever way it is turned over
private command CheckFlips pWhat, pFile, pQuality
   MakePicture "rgg-" & return & "rgg-" & return & "bwwk", pFile
   set the resizeQuality of image "picture" to pQuality
   flip image "picture" horizontal
   CheckPicture pWhat && "left and right", "-ggr" & return & "-ggr" & return & "kwwb"
   flip image "picture" vertical
   CheckPicture pWhat && "both", "kwwb" & return & "-ggr" & return & "-ggr"
   flip image "picture" horizontal
   CheckPicture pWhat && "above and below", "bwwk" & return & "rgg-" & return & "rgg-"
   flip image "picture" vertical
   CheckPicture pWhat && "back again", "rgg-" & return & "rgg-" & return & "bwwk"
end CheckFlips

on TestPictureIsFlipped
   local tQuality
   CheckFlips "a picture", false, "normal"
   TestSkipIfNot "write"
   repeat for each item tQuality in "normal,good,best"
      CheckFlips "a file," && tQuality & ",", true, tQuality
   end repeat
end TestPictureIsFlipped

-- The same picture, larger: a corner has the color that it has in the picture. (Further in,
-- "good" and "best" mix the colors)
private function CornersOf pDots
   return char 1 of line 1 of pDots & char -1 of line 1 of pDots & char 1 of line -1 of pDots & char -1 of line -1 of pDots
end CornersOf

private command CheckCorners pWhat, pCorners
   TestAssertIs pWhat, CornersOf(DotsOf("picture")), pCorners
   TestAssertIs pWhat & ", as it is drawn", CornersOf(DotsDrawn()), pCorners
   TestAssertIs pWhat & ", as it is written", CornersOf(DotsWritten()), pCorners
end CheckCorners

on TestPictureInAnotherSizeIsFlipped
   TestSkipIfNot "write"
   local tDots, tQuality, tSize
   repeat 4 times
      put "rrrrgggg" & return after tDots
   end repeat
   repeat 4 times
      put "bbbbwwww" & return after tDots
   end repeat
   delete char -1 of tDots
   repeat for each item tQuality in "normal,good,best"
      repeat for each item tSize in "12x9,8x20,5x4"
         MakePicture tDots, true
         set the resizeQuality of image "picture" to tQuality
         set the lockLocation of image "picture" to true
         set the itemDelimiter to "x"
         set the rect of image "picture" to 0, 0, item 1 of tSize, item 2 of tSize
         set the itemDelimiter to comma
         CheckCorners tQuality && tSize, "rgbw"
         flip image "picture" horizontal
         CheckCorners tQuality && tSize & ", left and right", "grwb"
         flip image "picture" vertical
         CheckCorners tQuality && tSize & ", both", "wbgr"
         flip image "picture" horizontal
         CheckCorners tQuality && tSize & ", above and below", "bwrg"
      end repeat
   end repeat
end TestPictureInAnotherSizeIsFlipped

-- Red, green, blue and opacity of a dot, counted from 1
private function ColorOf pX, pY
   local tAt, tData
   put (pY - 1) * the width of image "picture" + pX into tAt
   put byte tAt * 4 - 3 to tAt * 4 of the imageData of image "picture" into tData
   return byteToNum(byte 2 of tData) & comma & byteToNum(byte 3 of tData) & comma & byteToNum(byte 4 of tData) & comma & \
         byteToNum(byte tAt of the alphaData of image "picture")
end ColorOf

-- With two dots, "best" goes from the one to the other in even steps. Half of a whole color was
-- added to each, and what was past 255 ran into the next color
on TestTwoDotsInBestQuality
   MakePicture "rg" & return & "bw", false
   set the resizeQuality of image "picture" to "best"
   set the lockLocation of image "picture" to true
   set the rect of image "picture" to 0,0,21,21
   TestAssertIs "above on the left", ColorOf(1, 1), "255,0,0,255"
   TestAssertIs "above on the right", ColorOf(21, 1), "0,255,0,255"
   TestAssertIs "below on the left", ColorOf(1, 21), "0,0,255,255"
   TestAssertIs "below on the right", ColorOf(21, 21), "255,255,255,255"
   TestAssertIs "above in the middle", ColorOf(11, 1), "128,128,0,255"
   TestAssertIs "a quarter of the way", ColorOf(6, 1), "191,64,0,255"
   MakePicture "r-", false
   set the resizeQuality of image "picture" to "best"
   set the lockLocation of image "picture" to true
   set the rect of image "picture" to 0,0,11,1
   TestAssertIs "from red", item 4 of ColorOf(1, 1), 255
   TestAssertIs "half through", item 4 of ColorOf(6, 1), 128
   TestAssertIs "to nothing", item 4 of ColorOf(11, 1), 0
end TestTwoDotsInBestQuality
