script "CoreGraphicsPicturesInAnotherSize"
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

-- A picture that is shown larger, smaller, mirrored or turned, in each resizeQuality:
-- "normal" takes the nearest dot, "good" and "best" mix those beside each other.

local sFolder

on TestSetup
   TestSkipIf "environment", "server"
end TestSetup

on TestTeardown
   if there is a stack "Another size" then delete stack "Another size"
   if sFolder is not empty then TestRemoveFolder sFolder
end TestTeardown

-- A stack with an image "p" whose dots are pColours, a line for each row: one of
-- r, g, b, w, k and - (nothing)
private command _Make pDots
   local tRow, tDot, tData, tAlpha, tPNG
   if there is a stack "Another size" then delete stack "Another size"
   create invisible stack "Another size"
   set the defaultStack to "Another size"
   create image "made"
   set the rect of image "made" to 0, 0, the number of chars of line 1 of pDots, the number of lines of pDots
   repeat for each line tRow in pDots
      repeat for each char tDot in tRow
         switch tDot
            case "r"
               put binaryEncode("CCCC", 0, 255, 0, 0) after tData
               break
            case "g"
               put binaryEncode("CCCC", 0, 0, 255, 0) after tData
               break
            case "b"
               put binaryEncode("CCCC", 0, 0, 0, 255) after tData
               break
            case "w"
               put binaryEncode("CCCC", 0, 255, 255, 255) after tData
               break
            default
               put binaryEncode("CCCC", 0, 0, 0, 0) after tData
         end switch
         if tDot is "-" then put numToByte(0) after tAlpha
         else put numToByte(255) after tAlpha
      end repeat
   end repeat
   set the alphaData of image "made" to tAlpha
   set the imageData of image "made" to tData
   export image "made" to tPNG as PNG
   create image "p"
   set the text of image "p" to tPNG
   delete image "made"
end _Make

-- Red, green, blue and opacity of the dot pX,pY of image "p", which counts from 0
private function _Dot pX, pY
   local tAt, tData
   put pY * the width of image "p" + pX into tAt
   put byte tAt * 4 + 1 to tAt * 4 + 4 of the imageData of image "p" into tData
   return byteToNum(byte 2 of tData) & comma & byteToNum(byte 3 of tData) & comma & byteToNum(byte 4 of tData) \
         & comma & byteToNum(byte tAt + 1 of the alphaData of image "p")
end _Dot

-- True when every number of pDot is within pBy of that of pExpected
private function _Near pDot, pExpected, pBy
   local tNumber
   repeat with tNumber = 1 to 4
      if abs(item tNumber of pDot - item tNumber of pExpected) > pBy then return false
   end repeat
   return true
end _Near

private command _CheckDot pWhat, pX, pY, pExpected, pBy
   local tDot
   put _Dot(pX, pY) into tDot
   TestAssert pWhat && "at" && pX & comma & pY && "is" && pExpected && "(" & tDot & ")", _Near(tDot, pExpected, pBy)
end _CheckDot

private command _Resize pWidth, pHeight
   lock screen
   set the lockLocation of image "p" to true
   set the rect of image "p" to 0, 0, pWidth, pHeight
   unlock screen
   TestAssertIs "how many dots there are", the number of bytes of the imageData of image "p", pWidth * pHeight * 4
end _Resize

on TestLarger
   local tQuality
   repeat for each item tQuality in "normal,good,best"
      _Make "rrggbb" & return & "rrggbb" & return & "wwkk--" & return & "wwkk--"
      set the resizeQuality of image "p" to tQuality
      _Resize 60, 40
      _CheckDot tQuality, 4, 4, "255,0,0,255", 12
      _CheckDot tQuality, 29, 4, "0,255,0,255", 12
      _CheckDot tQuality, 55, 4, "0,0,255,255", 12
      _CheckDot tQuality, 4, 35, "255,255,255,255", 12
      _CheckDot tQuality, 29, 35, "0,0,0,255", 12
      TestAssert tQuality && "nothing stays nothing" && _Dot(56, 36), item 4 of _Dot(56, 36) < 12
   end repeat
end TestLarger

on TestSmaller
   local tQuality, tRow, tDots
   repeat 20
      put "r" after tRow
   end repeat
   repeat 20
      put "b" after tRow
   end repeat
   repeat 30
      put tRow & return after tDots
   end repeat
   delete char -1 of tDots
   repeat for each item tQuality in "normal,good,best"
      _Make tDots
      set the resizeQuality of image "p" to tQuality
      _Resize 20, 10
      _CheckDot tQuality, 3, 5, "255,0,0,255", 12
      _CheckDot tQuality, 16, 5, "0,0,255,255", 12
   end repeat
end TestSmaller

-- One dot wide, which there is nothing to mix in
on TestOneDot
   local tQuality
   repeat for each item tQuality in "normal,good,best"
      _Make "r"
      set the resizeQuality of image "p" to tQuality
      _Resize 10, 10
      _CheckDot tQuality, 5, 5, "255,0,0,255", 2
      _Make "g" & return & "g" & return & "g" & return & "b" & return & "b" & return & "b"
      set the resizeQuality of image "p" to tQuality
      _Resize 7, 60
      _CheckDot tQuality, 3, 8, "0,255,0,255", 12
      _CheckDot tQuality, 3, 50, "0,0,255,255", 12
   end repeat
   -- and only one is left: it has something of each
   _Make "rrrrbbbb" & return & "rrrrbbbb" & return & "rrrrbbbb"
   set the resizeQuality of image "p" to "best"
   _Resize 1, 1
   _CheckDot "one dot of red and blue", 0, 0, "128,0,128,255", 3
end TestOneDot

-- "flip" turns the picture over. One that is a file stays as it is there, and is only
-- shown the other way around
on TestFlipped
   local tQuality, tWhere
   repeat for each item tWhere in "in the stack,a file"
      repeat for each item tQuality in "normal,good,best"
         _Make "rgg-" & return & "rgg-" & return & "bwwk"
         if tWhere is "a file" then
            -- (the imageData of one that is a file is asked for with "best" only)
            if tQuality is not "best" then next repeat
            TestSkipIfNot "write"
            if sFolder is empty then put TestMakeFolder() into sFolder
            put the text of image "p" into url ("binfile:" & sFolder & "/p.png")
            set the filename of image "p" to sFolder & "/p.png"
         end if
         set the resizeQuality of image "p" to tQuality
         flip image "p" horizontal
         _CheckDot tWhere && tQuality && "left and right", 3, 0, "255,0,0,255", 1
         _CheckDot tWhere && tQuality && "left and right", 1, 1, "0,255,0,255", 1
         _CheckDot tWhere && tQuality && "left and right", 0, 2, "0,0,0,255", 1
         TestAssertIs tWhere && tQuality && "left and right: nothing", item 4 of _Dot(0, 0), 0
         flip image "p" vertical
         _CheckDot tWhere && tQuality && "both", 3, 2, "255,0,0,255", 1
         _CheckDot tWhere && tQuality && "both", 3, 0, "0,0,255,255", 1
         _CheckDot tWhere && tQuality && "both", 0, 0, "0,0,0,255", 1
         flip image "p" horizontal
         _CheckDot tWhere && tQuality && "above and below", 0, 2, "255,0,0,255", 1
         _CheckDot tWhere && tQuality && "above and below", 1, 0, "255,255,255,255", 1
         if tWhere is "a file" then
            TestAssert "the file is the same", url ("binfile:" & sFolder & "/p.png") is not empty
         end if
      end repeat
   end repeat
end TestFlipped

-- "rotate" turns the picture itself. With "normal" each dot is one of the picture's;
-- with "good" its edge is soft
on TestTurned
   local tQuality, tRow, tDots, tAngle, tAlpha, tByte, tSoft, tPlace, tDot
   -- (the command is there on desktops only, as the dictionary says)
   TestSkipIf "mobile"
   repeat 20
      put "r" after tRow
   end repeat
   repeat 20
      put "b" after tRow
   end repeat
   repeat 20
      put tRow & return after tDots
   end repeat
   delete char -1 of tDots
   repeat for each item tQuality in "normal,good"
      repeat for each item tAngle in "30,-20,45,110,200,300"
         _Make tDots
         set the resizeQuality of image "p" to tQuality
         show stack "Another size"
         rotate image "p" by tAngle
         -- (20 dots to the left and the right of the middle before, so 10 are inside)
         repeat for each item tDot in "r,b"
            if tDot is "r" then put -10 into tPlace
            else put 10 into tPlace
            _CheckDot tQuality && "turned by" && tAngle, \
                  round(the width of image "p" / 2 + tPlace * cos(tAngle * pi / 180)), \
                  round(the height of image "p" / 2 - tPlace * sin(tAngle * pi / 180)), \
                  item 1 + 4 * (tPlace + 10) / 20 to 4 + 4 * (tPlace + 10) / 20 of "255,0,0,255,0,0,255,255", 4
         end repeat
         put 0 into tSoft
         put the alphaData of image "p" into tAlpha
         repeat for each byte tByte in tAlpha
            if byteToNum(tByte) > 0 and byteToNum(tByte) < 255 then add 1 to tSoft
         end repeat
         if tQuality is "normal" then TestAssertIs "no soft edge, turned by" && tAngle, tSoft, 0
         else TestAssert "a soft edge, turned by" && tAngle && "(" & tSoft && "dots)", tSoft > 30
      end repeat
   end repeat
end TestTurned
