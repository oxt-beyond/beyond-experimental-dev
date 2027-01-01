script "CoreGraphicsStretchedLetters"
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

-- Letters in a snapshot whose width and height are changed by different factors. On Linux
-- they were drawn several times too large, one over the other, so they were black bars

on TestTeardown
   if there is a stack "Letters" then delete stack "Letters"
end TestTeardown

-- How much of a picture of the letters is black, in percent
private function _Black pWidth, pHeight
   local tPicture, tData, tDot, tCount
   export snapshot from rect "10,10,110,50" of card 1 of stack "Letters" at size pWidth, pHeight to tPicture as PNG
   create image "Work"
   set the text of image "Work" to tPicture
   put the imageData of image "Work" into tData
   delete image "Work"
   repeat with tDot = 0 to pWidth * pHeight - 1
      if byteToNum(byte tDot * 4 + 2 of tData) < 128 then add 1 to tCount
   end repeat
   return tCount / (pWidth * pHeight) * 100
end _Black

on TestLettersInAStretchedSnapshot
   local tPlain, tSize, tBlack
   create stack "Letters"
   set the defaultStack to "Letters"
   set the rect of stack "Letters" to 100, 100, 300, 200
   set the backgroundColor of stack "Letters" to "255,255,255"
   set the foregroundColor of stack "Letters" to "0,0,0"
   create field "f"
   set the rect of field "f" to 10, 10, 110, 50
   set the showBorder of field "f" to false
   set the opaque of field "f" to false
   set the textSize of field "f" to 24
   set the text of field "f" to "MKWR"
   put _Black(400, 160) into tPlain
   -- they cover as much of the picture in every size
   repeat for each item tSize in "200 80,402 160,400 162,200 160,400 80"
      put _Black(word 1 of tSize, word 2 of tSize) into tBlack
      TestAssert "letters at" && tSize & ":" && tBlack && "instead of" && tPlain, abs(tBlack - tPlain) < tPlain / 5
   end repeat
end TestLettersInAStretchedSnapshot
