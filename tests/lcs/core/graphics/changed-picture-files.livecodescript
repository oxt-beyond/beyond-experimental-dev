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
-- while an image shows the first one.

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
