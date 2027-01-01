script "CoreInterfaceMovingPictures"
/*
Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

/*
Pictures of several frames that run in a window, pictures that are turned over, and drawings.
*/

-- three frames of 8 by 8, each for a tenth of a second: red, green and blue
constant kThreeFrames = "R0lGODlhCAAIAIEAAP8AAAAAAAAAAAAAACH/C05FVFNDQVBFMi4wAwEAAAAh+QQACgAAACwAAAAACAAIAAAIDwABCBxIsKDBgwgTKkwYEAAh+QQBCgABACwAAAAACAAIAIEA/wAAAAAAAAAAAAAIDwABCBxIsKDBgwgTKkwYEAAh+QQBCgABACwAAAAACAAIAIEAAP8AAAAAAAAAAAAIDwABCBxIsKDBgwgTKkwYEAA7"

-- <svg width='40' height='20'><rect x='0' y='0' width='20' height='20' fill='red'/>
-- <rect x='20' y='0' width='10' height='10' fill='currentColor'/></svg>, as the library of drawings
-- packs it
constant kDrawing = "TENEAAAAIEIAAKBBEQAAAAAAgEAAAIA/AACAPwAAgD8AAIA/AAAAAAAAAAAAAIA/AAAAAAAAAAAAAAAAAACgQQAAoEEAAKBBAAAAAAAAIEEAACBBFAAAAAUABAAMCAIGAwcCAQkACw0CBQ0A"

on TestSetup
   TestSkipIfNot "ui"
   -- (a picture stands still while nobody can see it)
   TestSkipIf "mobile"
   create stack "MovingPictures"
   set the defaultStack to "MovingPictures"
   set the rect of stack "MovingPictures" to 100,100,300,250
end TestSetup

on TestTeardown
   if there is a stack "MovingPictures" then
      delete stack "MovingPictures"
   end if
end TestTeardown

-- the frames that the picture shows one after the other until it stands still
private function FramesShown
   local tFrames, tLast, tSince
   put the milliseconds into tSince
   repeat until the milliseconds - tSince > 400
      if the currentFrame of image "moves" is not tLast then
         put the currentFrame of image "moves" into tLast
         put tLast & space after tFrames
         put the milliseconds into tSince
      end if
      if the number of words of tFrames > 12 then
         exit repeat
      end if
      wait 2 milliseconds with messages
   end repeat
   return word 1 to -1 of tFrames
end FramesShown

private command MakeMoves
   if there is an image "moves" then
      delete image "moves"
   end if
   create image "moves"
   set the repeatCount of image "moves" to 0
   set the text of image "moves" to base64Decode(kThreeFrames)
   set the topLeft of image "moves" to 20,20
   set the frameDurations of image "moves" to 30 & return & 30 & return & 30
end MakeMoves

on TestPicturesRun
   set the defaultStack to "MovingPictures"
   MakeMoves
   TestAssertIs "a picture of three frames", the frameCount of image "moves", 3
   TestAssertIs "that stands still", FramesShown(), "1"
   set the repeatCount of image "moves" to 1
   TestAssertIs "once", FramesShown(), "2 3"
   MakeMoves
   set the repeatCount of image "moves" to 2
   TestAssertIs "twice", FramesShown(), "2 3 1 2 3"
   MakeMoves
   set the palindromeFrames of image "moves" to true
   set the repeatCount of image "moves" to 3
   TestAssertIs "to and fro", FramesShown(), "2 3 2 1 2 3"
   MakeMoves
   set the repeatCount of image "moves" to -1
   TestAssertIs "for ever", FramesShown(), "2 3 1 2 3 1 2 3 1 2 3 1 2"
end TestPicturesRun

on TestHowFastPicturesRun
   local tFrom, tFast, tSlow
   set the defaultStack to "MovingPictures"
   MakeMoves
   set the frameDurations of image "moves" to 200 & return & 200 & return & 200
   set the playRate of image "moves" to 10
   put the milliseconds into tFrom
   set the repeatCount of image "moves" to 1
   wait until the currentFrame of image "moves" is 3 or the milliseconds - tFrom > 3000 with messages
   put the milliseconds - tFrom into tFast
   MakeMoves
   set the frameDurations of image "moves" to 200 & return & 200 & return & 200
   set the playRate of image "moves" to 1
   put the milliseconds into tFrom
   set the repeatCount of image "moves" to 1
   wait until the currentFrame of image "moves" is 3 or the milliseconds - tFrom > 3000 with messages
   put the milliseconds - tFrom into tSlow
   TestAssert "a picture with ten times the rate is the faster one:" && tFast && tSlow, tFast < tSlow and tSlow >= 180
end TestHowFastPicturesRun

-- red, green, blue or black dots, a line of them for each line of the picture
private function DotsOf pImage
   local tData, tMask, tPixel, tDots, i
   put the imageData of image pImage into tData
   put the maskData of image pImage into tMask
   repeat with i = 0 to (the number of bytes of tData) div 4 - 1
      put byte i * 4 + 2 to i * 4 + 4 of tData into tPixel
      switch
         case byteToNum(byte i + 1 of tMask) is 0
            put "." after tDots
            break
         case byteToNum(byte 1 of tPixel) > 200 and byteToNum(byte 2 of tPixel) < 50
            put "r" after tDots
            break
         case byteToNum(byte 2 of tPixel) > 200 and byteToNum(byte 1 of tPixel) < 50
            put "g" after tDots
            break
         case byteToNum(byte 3 of tPixel) > 200
            put "b" after tDots
            break
         default
            put "." after tDots
      end switch
      if (i + 1) mod the width of image pImage is 0 then
         put slash after tDots
      end if
   end repeat
   return char 1 to -2 of tDots
end DotsOf

on TestPicturesAreTurnedOver
   local tData, tDot, tColour
   set the defaultStack to "MovingPictures"
   create image "dots"
   set the rect of image "dots" to 20,20,23,22
   repeat for each char tDot in "rgb..r"
      put numToByte(0) after tData
      repeat for each char tColour in "rgb"
         if tDot is tColour then
            put numToByte(255) after tData
         else
            put numToByte(0) after tData
         end if
      end repeat
   end repeat
   set the imageData of image "dots" to tData
   -- (from data that is packed, so that the picture can stay as it is)
   export image "dots" to tData as png
   create image "picture"
   set the text of image "picture" to tData
   set the topLeft of image "picture" to 20,20
   TestAssertIs "a picture", DotsOf("picture"), "rgb/..r"
   flip image "picture" horizontal
   wait 20 milliseconds with messages
   TestAssertIs "from left to right", DotsOf("picture"), "bgr/r.."
   flip image "picture" vertical
   wait 20 milliseconds with messages
   TestAssertIs "and upside down", DotsOf("picture"), "r../bgr"
   set the resizeQuality of image "picture" to "best"
   set the lockLocation of image "picture" to true
   wait 20 milliseconds with messages
   TestAssertIs "of the best quality", DotsOf("picture"), "r../bgr"
   flip image "picture" horizontal
   flip image "picture" vertical
   TestAssertIs "and back", DotsOf("picture"), "rgb/..r"
end TestPicturesAreTurnedOver

on TestDrawings
   local tDots, tData
   set the defaultStack to "MovingPictures"
   create image "drawing"
   set the foregroundColor of image "drawing" to "0,0,255"
   set the text of image "drawing" to base64Decode(kDrawing)
   set the topLeft of image "drawing" to 20,20
   TestAssertIs "a drawing is as large as it says", the rect of image "drawing" && the paintCompression of image "drawing", "20,20,60,40 pict"
   TestAssertIs "its size", the size of image "drawing", 108
   TestAssert "its text is what it was given", base64Encode(the text of image "drawing") is base64Encode(base64Decode(kDrawing))
   -- each line of 40 dots in short
   put DotsOf("drawing") into tDots
   TestAssertIs "its upper half", InShort(item 1 of replaceText(tDots, slash, comma)), "r20 b10 .10"
   TestAssertIs "its lower half", InShort(item 20 of replaceText(tDots, slash, comma)), "r20 .20"
   flip image "drawing" horizontal
   wait 20 milliseconds with messages
   put DotsOf("drawing") into tDots
   TestAssertIs "turned over from left to right", InShort(item 1 of replaceText(tDots, slash, comma)), ".10 b10 r20"
   export image "drawing" to tData as png
   create image "copy"
   set the text of image "copy" to tData
   put DotsOf("copy") into tDots
   TestAssertIs "as a picture of dots", InShort(item 1 of replaceText(tDots, slash, comma)), ".10 b10 r20"
   flip image "drawing" horizontal
   -- another size
   set the lockLocation of image "drawing" to true
   set the rect of image "drawing" to 20,20,28,24
   wait 20 milliseconds with messages
   import snapshot from image "drawing"
   set the name of it to "shown"
   TestAssertIs "smaller", DotsOf("shown"), "rrrrbb../rrrrbb../rrrr..../rrrr...."
end TestDrawings

private function InShort pDots
   local tDot, tLast, tNumber, tShort
   repeat for each char tDot in pDots & space
      if tDot is not tLast then
         if tNumber > 0 then
            put tLast & tNumber & space after tShort
         end if
         put 0 into tNumber
         put tDot into tLast
      end if
      add 1 to tNumber
   end repeat
   return word 1 to -1 of tShort
end InShort
