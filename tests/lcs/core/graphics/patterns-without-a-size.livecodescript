script "CoreGraphicsPatternsWithoutASize"
/*
Copyright (C) 2027 OXT-Beyond contributors.

This file is part of OXT-Beyond, a fork of LiveCode Community.

LiveCode is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

LiveCode is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with LiveCode.  If not see <http://www.gnu.org/licenses/>.  */

-- A pattern that is a drawing with no width or no height, such as an SVG that does not say
-- how large it is. A control with such a pattern is black, as nothing can be painted there.

on TestTeardown
   if there is a stack "PatternsWithoutASize" then delete stack "PatternsWithoutASize"
end TestTeardown

-- A stack with a field, a graphic and a drawing of that size. (A drawing as an image keeps it:
-- "LCD" and a zero, its width and height, how many numbers and how many steps there are, which
-- is none and one, and these)
private command __MakeStack pWidth, pHeight
   create invisible stack "PatternsWithoutASize"
   set the defaultStack to "PatternsWithoutASize"
   create image "drawing"
   set the text of image "drawing" to "LCD" & numToByte(0) & binaryEncode("ffII", pWidth, pHeight, 0, 1) & numToByte(0)
   create field "text"
   set the rect of field "text" to 10, 10, 90, 60
   set the text of field "text" to "a line" & return & "another"
   create graphic "box"
   set the style of graphic "box" to "rectangle"
   set the filled of graphic "box" to true
   set the rect of graphic "box" to 10, 70, 90, 120
end __MakeStack

-- The colour of the pixel in the middle of a control, which is 80 by 50
private function __Middle pControl
   local tData, tHex
   export snapshot from pControl to tData as raw argb
   put byte 4 * (80 * 35 + 40) + 1 to 4 * (80 * 35 + 40) + 4 of tData into tData
   if binaryDecode("H8", tData, tHex) is 1 then return tHex
   return "no pixel"
end __Middle

on TestAFieldWithAPatternWithoutASize
   local tSize, tDrawing
   repeat for each item tSize in "0 0,0 8,8 0"
      __MakeStack word 1 of tSize, word 2 of tSize
      put the id of image "drawing" into tDrawing
      set the backgroundPattern of graphic "box" to tDrawing
      TestAssertIs "a graphic," && tSize, __Middle(the long id of graphic "box"), "ff000000"
      set the backgroundPattern of field "text" to tDrawing
      TestAssertIs "a field," && tSize, __Middle(the long id of field "text"), "ff000000"
      set the hilitePattern of field "text" to tDrawing
      set the hilitedLine of field "text" to 1
      TestAssertIs "a field with a line that is selected," && tSize, __Middle(the long id of field "text"), "ff000000"
      delete stack "PatternsWithoutASize"
   end repeat
end TestAFieldWithAPatternWithoutASize
