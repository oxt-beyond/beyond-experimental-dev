script "CoreGraphicsChangedPictureFiles"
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

-- An image shows the picture that its file had when it was read, until its filename is set
-- again. These tests give the file a picture of another size, or of another number of frames,
-- while an image shows the first one. And what an image read of a file goes with the image.

-- GIFs, whose pixels are of four colours in turn: one of 5 by 4 pixels, one of 3 by 2, and
-- two of 5 by 4 with three frames and with five, each of 100 milliseconds
constant kLarge = "R0lGODlhBQAEAIEAAABVqv9Uqf5TqP1SpyH5BAAKAAAALAAAAAAFAAQAAAIMxKgQo0KMCjEqxKgUADs="
constant kSmall = "R0lGODlhAwACAIEAAABVqv9Uqf5TqP1SpyH5BAAKAAAALAAAAAADAAIAAAIExKgQKwA7"
constant kThreeFrames = "R0lGODlhBQAEAIEAAABVqv9Uqf5TqP1SpyH5BAQKAAAALAAAAAAFAAQAAAIMxKgQo0KMCjEqxKgUACH5BAQKAAAALAEAAQADAAIAAAIExKgQKwAh+QQECgAAACwAAAAAAgACAAACA8SoFAA7"
constant kFiveFrames = "R0lGODlhBQAEAIEAAABVqv9Uqf5TqP1SpyH5BAQKAAAALAAAAAAFAAQAAAIMxKgQo0KMCjEqxKgUACH5BAQKAAAALAAAAAABAAEAAAICRAEAIfkEBAoAAAAsAAAAAAEAAQAAAgJEAQAh+QQECgAAACwAAAAAAQABAAACAkQBACH5BAQKAAAALAAAAAABAAEAAAICRAEAOw=="

local sFolder, sLimit

private command _Start
   create invisible stack "Changed files"
   set the defaultStack to "Changed files"
   create image "shown"
end _Start

on TestTeardown
   if there is a stack "Changed files" then delete stack "Changed files"
   if sFolder is not empty then TestRemoveFolder sFolder
   if sLimit is not empty then set the imageCacheLimit to sLimit
end TestTeardown

private command _Write pPicture
   TestSkipIfNot "write"
   if sFolder is empty then put TestMakeFolder() into sFolder
   put base64Decode(pPicture) into url ("binfile:" & sFolder & "/picture.gif")
end _Write

private command _Show pPicture
   _Start
   _Write pPicture
   set the filename of image "shown" to sFolder & "/picture.gif"
end _Show

-- The pixels of the image: their colours and how clear they are
private function _Pixels
   return the imageData of image "shown" & the alphaData of image "shown"
end _Pixels

-- How long each frame is shown
private function _Durations
   local tDurations
   put the frameDurations of image "shown" into tDurations
   replace return with comma in tDurations
   return tDurations
end _Durations

private function _Size
   return the formattedWidth of image "shown" & "," & the formattedHeight of image "shown"
end _Size

on TestAFileThatGetsASmallerPicture
   local tPixels, tExported
   _Show kLarge
   put _Pixels() into tPixels
   TestAssertIs "the picture", the number of bytes of tPixels, 5 * 4 * 5
   _Write kSmall
   TestAssert "its pixels are those it had", _Pixels() is tPixels
   TestAssertIs "its size", _Size(), "5,4"
   export image "shown" to tExported as PNG
   set the filename of image "shown" to empty
   set the text of image "shown" to tExported
   TestAssert "and those are exported", _Pixels() is tPixels

   set the filename of image "shown" to sFolder & "/picture.gif"
   TestAssertIs "the other picture is shown when the filename is set again", _Size(), "3,2"
   TestAssertIs "all of it", the number of bytes of _Pixels(), 3 * 2 * 5
end TestAFileThatGetsASmallerPicture

on TestAFileThatGetsALargerPicture
   local tPixels
   _Show kSmall
   put _Pixels() into tPixels
   TestAssertIs "the picture", the number of bytes of tPixels, 3 * 2 * 5
   _Write kLarge
   TestAssert "its pixels are those it had", _Pixels() is tPixels
   set the imageData of image "shown" to byte 1 to 3 * 2 * 4 of tPixels
   TestAssertIs "a picture made from them has its size", _Size(), "3,2"
   TestAssert "and its pixels", _Pixels() is tPixels
end TestAFileThatGetsALargerPicture

on TestAFileThatGetsMoreFrames
   local tPixels
   _Show kLarge
   put _Pixels() into tPixels
   _Write kFiveFrames
   TestAssert "its pixels are those it had", _Pixels() is tPixels
   TestAssertIs "and so are its frames", the frameCount of image "shown", 0
   set the currentFrame of image "shown" to 5
   TestAssertIs "of which it has one", the currentFrame of image "shown", 1
   TestAssert "whose pixels these are", _Pixels() is tPixels
end TestAFileThatGetsMoreFrames

on TestAFileThatGetsFewerFrames
   local tPixels
   _Show kThreeFrames
   set the currentFrame of image "shown" to 3
   put _Pixels() into tPixels
   _Write kLarge
   TestAssert "its pixels are those it had", _Pixels() is tPixels
   TestAssertIs "and so are its frames", the frameCount of image "shown", 3
   TestAssertIs "and how long each is shown", _Durations(), "100,100,100"
end TestAFileThatGetsFewerFrames

-- The frames are read when they are drawn, or asked for. Until then the image knows only how
-- many there are.
on TestFramesThatAreReadLater
   local tOutcome, tPixels
   _Show kThreeFrames
   TestAssertIs "the frames there are", the frameCount of image "shown", 3
   set the currentFrame of image "shown" to 3
   _Write kLarge
   try
      put _Pixels() into tPixels
      put "pixels" into tOutcome
   catch tError
      put "no pixels" into tOutcome
   end try
   TestAssertIs "the frame that isn't in the file any more has", tOutcome, "no pixels"
   set the currentFrame of image "shown" to 1
   TestAssertIs "the frame that is", the number of bytes of _Pixels(), 5 * 4 * 5
end TestFramesThatAreReadLater

-- An image lets go of its pixels when there is no room for them beside those of another one,
-- and reads them again
on TestFramesThatAreReadAgain
   local tPixels, tUsage
   _Show kThreeFrames
   put _Pixels() into tPixels
   TestAssertIs "how long the frames are shown", _Durations(), "100,100,100"
   put the imageCacheUsage into tUsage
   create image "other"
   set the text of image "other" to base64Decode(kSmall)
   put the imageCacheLimit into sLimit
   set the imageCacheLimit to 0
   get the alphaData of image "other"
   set the imageCacheLimit to sLimit
   TestAssert "its pixels are gone", the imageCacheUsage < tUsage
   _Write kFiveFrames
   TestAssert "the first frame is the same in both", _Pixels() is tPixels
   TestAssertIs "how long the frames of now are shown", _Durations(), "100,100,100,100,100"
end TestFramesThatAreReadAgain

-- An image that is shown in another size, and in the best quality, has its pixels made from those
-- of its picture. With no room in memory each of them goes when the other ones come
on TestPixelsInAnotherSizeWithNoRoomInMemory
   local tPixels, tShown
   _Start
   put the imageCacheLimit into sLimit
   set the text of image "shown" to base64Decode(kLarge)
   set the resizeQuality of image "shown" to "best"
   set the width of image "shown" to 50
   set the height of image "shown" to 40
   put _Pixels() into tPixels
   TestAssertIs "the pixels in another size", the number of bytes of tPixels, 50 * 40 * 5

   set the imageCacheLimit to 0
   export snapshot from image "shown" to tShown as PNG
   TestAssert "are the same with no room for them, once it is drawn", _Pixels() is tPixels
   TestAssert "and again", _Pixels() is tPixels
   set the width of image "shown" to 25
   set the height of image "shown" to 20
   put the imageData of image "shown" into tPixels
   TestAssertIs "those in a third size", the number of bytes of tPixels, 25 * 20 * 4
   set the imageCacheLimit to sLimit
   TestAssert "are the same with room for them", the imageData of image "shown" is tPixels
end TestPixelsInAnotherSizeWithNoRoomInMemory

-- With the resizeQuality "best" a flipped picture is resampled for what reads its pixels. An
-- image whose file is not there can be flipped as well, and has none
on TestAFlippedImageWhoseFileIsNotThere
   TestSkipIf "mobile"
   local tQuality, tExported
   repeat for each item tQuality in "good,best"
      _Start
      set the filename of image "shown" to "no-such-folder/picture.png"
      TestAssert tQuality & ": the file is not there", the result is not empty
      set the resizeQuality of image "shown" to tQuality
      flip image "shown" vertical

      put "as it was" into tExported
      export image "shown" to tExported as PNG
      TestAssertIs tQuality & ": nothing is exported", tExported, "as it was"

      copy image "shown"
      create card
      paste
      TestAssertIs tQuality & ": a copy of the image", the filename of image 1 of this card && \
            the resizeQuality of image 1 of this card, "no-such-folder/picture.png" && tQuality
      delete stack "Changed files"
   end repeat
end TestAFlippedImageWhoseFileIsNotThere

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

-- To know how long each frame is shown, all of them are read: they must go with the image
on TestFrameDurationsLeaveNoMemoryBehind
   if the platform is not "Linux" or _Resident() is empty then
      TestSkip "how long frames are shown leaves no memory behind", "the memory in use is read from /proc"
      return empty
   end if

   -- a GIF of 400 by 300 pixels, and the same frame once more
   local tPixels, tGIF, tStart, tBefore, tLeft
   _Start
   repeat 400 * 300
      put numToByte(0) & numToByte(90) & numToByte(60) & numToByte(30) after tPixels
   end repeat
   set the rect of image "shown" to 0, 0, 400, 300
   set the imageData of image "shown" to tPixels
   export image "shown" to tGIF as GIF
   put 13 + 3 * 2 ^ ((byteToNum(byte 11 of tGIF) bitAnd 7) + 1) into tStart
   put byte 1 to -2 of tGIF & byte tStart + 1 to -1 of tGIF into tGIF

   -- (An engine built with ASan holds on to the last 256 MB that it freed, so what it has in
   -- use grows until then. Each image has 938 KB of pixels, so 30 of them would be 28 MB.)
   repeat 20 times
      put _Resident() into tBefore
      repeat 30 times
         create image "leaves"
         set the text of image "leaves" to tGIF
         if the number of lines of the frameDurations of image "leaves" is not 2 then throw "not two frames"
         delete image "leaves"
      end repeat
      put _Resident() - tBefore into tLeft
      if tLeft < 5000 then exit repeat
   end repeat
   TestDiagnostic tLeft && "KB"
   TestAssert "how long frames are shown leaves no memory behind", tLeft < 5000
end TestFrameDurationsLeaveNoMemoryBehind
