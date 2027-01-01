script "CoreGraphicsImageCache"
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
The pictures that the engine keeps ready for drawing: how much memory they
may take, how much they take, and "prepare image", which makes them ready.
*/

local sLimit, sFolder

on TestSetup
   put the imageCacheLimit into sLimit
   put empty into sFolder
end TestSetup

on TestTearDown
   set the imageCacheLimit to sLimit
   if there is a stack "ImageCacheTest" then
      delete stack "ImageCacheTest"
   end if
   if sFolder is not empty then
      TestRemoveFolder sFolder
   end if
end TestTearDown

private function __PathOfAPicture
   -- (made here: 40 by 30 pixels)
   local tPath, tPixels
   put TestMakeFolder() into sFolder
   put sFolder & "/picture.png" into tPath
   repeat 1200 times
      put numToByte(0) & numToByte(200) & numToByte(20) & numToByte(20) after tPixels
   end repeat
   create stack "ImageCacheMaker"
   set the defaultStack to "ImageCacheMaker"
   create image "made"
   set the rect of image "made" to 0,0,40,30
   set the imageData of image "made" to tPixels
   export image "made" to file tPath as PNG
   delete stack "ImageCacheMaker"
   return tPath
end __PathOfAPicture

on TestImageCacheLimit
   TestAssert "there is a limit", the imageCacheLimit is an integer and the imageCacheLimit > 0
   set the imageCacheLimit to 5000000
   TestAssertIs "set", the imageCacheLimit, 5000000
   set the imageCacheLimit to 0
   TestAssertIs "nothing is kept", the imageCacheLimit, 0
   set the imageCacheLimit to -1
   TestAssertIs "a number below zero is zero", the imageCacheLimit, 0
end TestImageCacheLimit

on TestPrepareImage
   local tPath, tBefore, tResult
   put __PathOfAPicture() into tPath
   -- (a stack that is on the screen has the pixels already)
   create invisible stack "ImageCacheTest"
   set the defaultStack to "ImageCacheTest"
   create image "shown"
   set the filename of image "shown" to tPath
   TestAssertIs "size", the formattedWidth of image "shown" & "," & the formattedHeight of image "shown", "40,30"

   set the imageCacheLimit to 50000000
   put the imageCacheUsage into tBefore
   prepare image "shown"
   put the result into tResult
   TestAssertIs "prepare image says nothing", tResult, empty
   TestAssert "its pixels are kept", the imageCacheUsage - tBefore >= 40 * 30 * 4
   put the imageCacheUsage into tBefore
   prepare image "shown"
   TestAssertIs "once", the imageCacheUsage, tBefore

   -- (a file that nothing shows is read, and left again)
   prepare image file tPath
   TestAssertIs "the file of it", the imageCacheUsage, tBefore

   -- an image that has no picture
   create image "none"
   prepare image "none"
   TestAssertIs "an image without a picture", the imageCacheUsage, tBefore
end TestPrepareImage

on TestPrepareAnImageThatIsNotThere
   local tError
   create stack "ImageCacheTest"
   set the defaultStack to "ImageCacheTest"
   try
      prepare image "nobody"
   catch tError
   end try
   TestAssert "an error", TestErrorMatches(tError, "EE_CHUNK_NOOBJECT")
   put empty into tError
   try
      prepare image file "/nobody/has/this.png"
   catch tError
   end try
   TestAssertIs "a file that is not there is none", tError, empty
end TestPrepareAnImageThatIsNotThere

-- An image in this card with that data for its text, which is drawn once
private command _ShowAnImage pName, pData
   local tDrawn
   create image pName
   set the text of image pName to pData
   export snapshot from image pName to tDrawn as PNG
end _ShowAnImage

-- There is no room for a picture that is larger than the limit. It stays in memory while an image
-- shows it, as it would be read each time that the image is drawn, and goes when that is closed
on TestPicturesThatAreLargerThanTheLimit
   local tData, tBefore, tPixels, tName
   put url ("binfile:" & __PathOfAPicture()) into tData
   put 40 * 30 * 4 into tPixels

   create invisible stack "ImageCacheTest"
   set the defaultStack to "ImageCacheTest"
   set the imageCacheLimit to tPixels div 2
   put the imageCacheUsage into tBefore
   repeat for each item tName in "one,two,three"
      _ShowAnImage tName, tData
   end repeat
   TestAssert "those that are shown are in memory", the imageCacheUsage - tBefore >= 3 * tPixels

   -- (the images of the first card are closed)
   create card
   _ShowAnImage "four", tData
   TestAssert "the one that is shown is in memory", the imageCacheUsage - tBefore >= tPixels
   TestAssert "the others are not", the imageCacheUsage - tBefore < 2 * tPixels

   _ShowAnImage "five", tData
   TestAssert "two are shown", the imageCacheUsage - tBefore >= 2 * tPixels
   create card
   _ShowAnImage "six", tData
   TestAssert "and the same once more", the imageCacheUsage - tBefore < 2 * tPixels
end TestPicturesThatAreLargerThanTheLimit
