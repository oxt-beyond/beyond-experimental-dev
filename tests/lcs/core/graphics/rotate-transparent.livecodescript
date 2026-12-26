script "CoreGraphicsRotateTransparent"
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

-- Rotating an image in which every pixel is transparent, as an image that
-- was just made is. The engine looked for the edges of what can be seen in it,
-- did not find any, and read past the end of the image when the number of its
-- rows or columns was odd.

-- rotate is a command of the desktop's engines: in an app for a phone or a
-- tablet it does nothing, in LiveCode's engine as in this one
on TestSetup
   TestSkipIf "platform", "iPhone,Android"
end TestSetup

private command _MakeImage pWidth, pHeight
   create stack "RotateTransparent"
   set the defaultStack to "RotateTransparent"
   create image "picture"
   set the rect of image "picture" to 0, 0, pWidth, pHeight
end _MakeImage

on TestTearDown
   if there is a stack "RotateTransparent" then
      delete stack "RotateTransparent"
   end if
end TestTearDown

private command _TestRotate pWidth, pHeight, pAngle
   _MakeImage pWidth, pHeight
   rotate image "picture" by pAngle
   TestAssertIs "an image of" && pWidth && "by" && pHeight && "turned by" && pAngle, \
         the rect of image "picture", "0,0," & pWidth & comma & pHeight
   delete stack "RotateTransparent"
end _TestRotate

on TestRotateATransparentImage
   local tAngle
   repeat for each item tAngle in "45,90,180,-90"
      _TestRotate 40, 40, tAngle
      _TestRotate 41, 41, tAngle
      _TestRotate 40, 41, tAngle
      _TestRotate 41, 40, tAngle
   end repeat
end TestRotateATransparentImage

on TestRotateATransparentImageOfOnePixel
   local tAngle
   repeat for each item tAngle in "45,90,180"
      _TestRotate 1, 1, tAngle
      _TestRotate 1, 2, tAngle
      _TestRotate 2, 1, tAngle
      _TestRotate 3, 1, tAngle
      _TestRotate 1, 3, tAngle
   end repeat
end TestRotateATransparentImageOfOnePixel

private function _Pixels pAlphas
   local tAlpha, tData
   repeat for each item tAlpha in pAlphas
      put numToByte(tAlpha) after tData
   end repeat
   return tData
end _Pixels

-- The same with pixels of its own, one row or one column of them
on TestRotateATransparentRowOrColumn
   local tSize, tAlphas, tAngle
   repeat 40 times
      put numToByte(0) after tAlphas
   end repeat
   repeat for each item tSize in "40x1,1x40"
      replace "x" with comma in tSize
      repeat for each item tAngle in "45,90,180"
         _MakeImage item 1 of tSize, item 2 of tSize
         set the alphaData of image "picture" to tAlphas
         rotate image "picture" by tAngle
         TestAssertIs "transparent pixels," && tSize & ", turned by" && tAngle, \
               the width of image "picture" & comma & the height of image "picture", tSize
         delete stack "RotateTransparent"
      end repeat
   end repeat
end TestRotateATransparentRowOrColumn

-- The edges of what can be seen, wherever it is
on TestRotateAnImageWithOneVisiblePixel
   local tPixel, tAlphas, tIndex
   repeat for each item tPixel in "1,5,8,11,15"
      _MakeImage 5, 3
      put empty into tAlphas
      repeat with tIndex = 1 to 15
         if tIndex is tPixel then
            put 255 into item tIndex of tAlphas
         else
            put 0 into item tIndex of tAlphas
         end if
      end repeat
      set the alphaData of image "picture" to _Pixels(tAlphas)
      rotate image "picture" by 180
      TestAssertIs "pixel" && tPixel && "alone can be seen", \
            the width of image "picture" & comma & the height of image "picture", "1,1"
      TestAssertIs "and is still opaque", byteToNum(byte 1 of the alphaData of image "picture"), 255
      delete stack "RotateTransparent"
   end repeat
end TestRotateAnImageWithOneVisiblePixel
