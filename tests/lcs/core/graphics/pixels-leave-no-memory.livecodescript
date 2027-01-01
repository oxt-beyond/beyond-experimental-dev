script "CoreGraphicsPixelsLeaveNoMemory"
/*
Copyright (C) 2027 OXT-Beyond contributors.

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

-- To read the pixels of an image, or to see whether it touches something, the engine makes a
-- bitmap of it. That goes when they are read.

-- (In KB. Each of these tests makes 30 MB of bitmaps at a time)
constant kLeftBehind = 5000

on TestTeardown
   if there is a stack "PixelsLeaveNoMemory" then delete stack "PixelsLeaveNoMemory"
end TestTeardown

-- The resident memory of this engine, in KB, as Linux tells it
private function _Resident
   local tStatus
   open file "/proc/self/status" for binary read
   if the result is not empty then return empty
   read from file "/proc/self/status" for 4000
   put it into tStatus
   close file "/proc/self/status"
   filter tStatus with "VmRSS:*"
   return word 2 of tStatus
end _Resident

private function _CanMeasure pWhat
   if the platform is "Linux" and _Resident() is not empty then return true
   TestSkip pWhat, "the memory in use is read from /proc"
   return false
end _CanMeasure

-- How much more memory is in use, in KB, after a handler did something that many times. (An
-- engine built with ASan holds on to the last 256 MB that it freed, so there it grows until then)
private function _LeftBehind pHandler, pTimes
   local tBefore, tLeft
   repeat 20 times
      put _Resident() into tBefore
      repeat pTimes times
         dispatch pHandler to me
      end repeat
      put _Resident() - tBefore into tLeft
      if tLeft < kLeftBehind then exit repeat
   end repeat
   TestDiagnostic pHandler & ":" && tLeft && "KB"
   return tLeft
end _LeftBehind

on ReadImageData
   get the imageData of image "picture" of stack "PixelsLeaveNoMemory"
end ReadImageData

on ReadAlphaData
   get the alphaData of image "picture" of stack "PixelsLeaveNoMemory"
end ReadAlphaData

on ReadMaskData
   get the maskData of image "picture" of stack "PixelsLeaveNoMemory"
end ReadMaskData

on ExportIt
   local tPNG
   export image "picture" of stack "PixelsLeaveNoMemory" to tPNG as PNG
end ExportIt

on CompareButtons
   if not intersect(button "one" of stack "PixelsLeaveNoMemory", \
         button "other" of stack "PixelsLeaveNoMemory", "opaque pixels") then throw "they do not touch"
end CompareButtons

on TestReadingADrawingLeavesNoMemoryBehind
   if not _CanMeasure("the pixels of a drawing leave no memory behind") then return empty

   -- a drawing of 500 by 500, 1 MB of pixels, as an image keeps it: "LCD" and a zero, its width
   -- and height, how many numbers and how many steps there are, which is none and one, and these
   local tHandler
   create invisible stack "PixelsLeaveNoMemory"
   set the defaultStack to "PixelsLeaveNoMemory"
   create image "picture"
   set the text of image "picture" to "LCD" & numToByte(0) & binaryEncode("ffII", 500, 500, 0, 1) & numToByte(0)
   TestAssertIs "its pixels", the number of bytes of the imageData of image "picture", 1000000
   repeat for each item tHandler in "ReadImageData,ReadAlphaData,ReadMaskData,ExportIt"
      TestAssert tHandler && "leaves no memory behind", _LeftBehind(tHandler, 30) < kLeftBehind
   end repeat
end TestReadingADrawingLeavesNoMemoryBehind

-- Two buttons that show only an icon are compared by the pixels of that. It can be one image
on TestButtonsWithOneIconLeaveNoMemoryBehind
   if not _CanMeasure("comparing two buttons with one icon leaves no memory behind") then return empty

   local tPixels, tAlpha, tName, tBefore
   create invisible stack "PixelsLeaveNoMemory"
   set the defaultStack to "PixelsLeaveNoMemory"
   -- (200 by 200, and its lower half is clear)
   repeat 200 * 200 times
      put numToByte(0) & numToByte(200) & numToByte(20) & numToByte(20) after tPixels
   end repeat
   repeat 200 * 100 times
      put numToByte(255) after tAlpha
   end repeat
   repeat 200 * 100 times
      put numToByte(0) after tAlpha
   end repeat
   create image "picture"
   set the rect of image "picture" to 0, 0, 200, 200
   set the imageData of image "picture" to tPixels
   set the alphaData of image "picture" to tAlpha
   repeat for each item tName in "one,other"
      create button tName
      set the rect of button tName to 0, 0, 120, 120
      set the style of button tName to "transparent"
      set the showName of button tName to false
      set the showBorder of button tName to false
      set the showIcon of button tName to true
      set the icon of button tName to the id of image "picture"
   end repeat
   TestAssert "two buttons with one icon", _LeftBehind("CompareButtons", 100) < kLeftBehind

   -- turned, so that the engine makes a bitmap of 274 by 274 pixels for each of them
   set the angle of image "picture" to 30
   put the imageData of image "picture" into tBefore
   TestAssert "when the icon is turned", _LeftBehind("CompareButtons", 100) < kLeftBehind
   TestAssert "the icon has the pixels that it had", the imageData of image "picture" is tBefore
end TestButtonsWithOneIconLeaveNoMemoryBehind
