script "CoreGraphicsDamagedImages"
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

-- Damaged pictures (lcs-input-files/damaged-images, made by
-- make-damaged.py there, whose README says what each did before): the
-- damage the file import fuzzer found (tools/ci/fuzz_import.py), mostly
-- pictures cut short, and what the readers of the same formats were then
-- found to do with headers that do not fit their pixels. Most of them
-- crashed or hung OXT-Beyond 0.2.8-dp.4 (the later ones 0.2.9), so such a
-- test failed by the engine ending or by the test runner's time limit,
-- before any assertion. The assertions hold what the engine gives now,
-- which for every file that did not crash is what it gave before, bar
-- pixels that were read from outside the file (black now). In the Linux
-- build, valgrind's memcheck runs some again (tools/ci/memcheck_tests.py),
-- where a read or write past a reader's buffer fails the test even when
-- nothing crashes.

local sFiles, sCompression

on TestSetup
   put the paintCompression into sCompression
end TestSetup

on TestTearDown
   local tFile
   set the paintCompression to sCompression
   if there is a stack "DamagedImages" then
      delete stack "DamagedImages"
   end if
   repeat for each line tFile in sFiles
      if there is a file tFile then
         delete file tFile
      end if
   end repeat
   put empty into sFiles
end TestTearDown

-- What an image makes of one of the files: "not taken" when the image keeps
-- no data (as for any data the engine cannot read); "refused" and the size
-- when it keeps the data but its pixels cannot be had (as for any JPEG the
-- engine cannot decode: the imageData throws); else the size and the
-- colours of the pixels numbered in pPixels, or of the first four
private function _Outcome pFile, pPixels
   local tName, tData, tOut, tPixel
   put "damaged-" & pFile into tName
   create image tName
   set the text of image tName to url ("binfile:" & TestGetInputFile("damaged-images/" & pFile))
   if the text of image tName is empty then
      delete image tName
      return "not taken"
   end if
   put the width of image tName & "x" & the height of image tName into tOut
   try
      put the imageData of image tName into tData
   catch tError
      delete image tName
      return "refused" && tOut
   end try
   delete image tName
   if pPixels is empty then
      repeat with tPixel = 1 to min(4, the number of bytes of tData div 4)
         put tPixel & comma after pPixels
      end repeat
   end if
   repeat for each item tPixel in pPixels
      put space & byteToNum(byte (tPixel * 4 - 2) of tData) & "," & byteToNum(byte (tPixel * 4 - 1) of tData) \
            & "," & byteToNum(byte (tPixel * 4) of tData) after tOut
   end repeat
   return tOut
end _Outcome

-- What an image makes of a picture that has no pixels: its size, then how
-- many bytes there are of its data and of its pixels
private function _WithNoPixels pFile
   local tOut
   create image "empty"
   set the text of image "empty" to url ("binfile:" & TestGetInputFile("damaged-images/" & pFile))
   put the width of image "empty" & "x" & the height of image "empty" into tOut
   put space & the number of bytes of the text of image "empty" after tOut
   put space & the number of bytes of the imageData of image "empty" after tOut
   delete image "empty"
   return tOut
end _WithNoPixels

on TestJPEGEndingInATableIsRefused
   -- it crashed: the reader read on past the end of its buffer
   local tOutcome
   put _Outcome("ends-in-a-table.jpg") into tOutcome
   TestDiagnostic tOutcome
   TestAssert "a JPEG that ends in its header is refused", word 1 of tOutcome is "refused"
end TestJPEGEndingInATableIsRefused

on TestJPEGEndingInItsProfileIsRefused
   -- it hung, for the same reason
   local tOutcome
   put _Outcome("ends-in-its-profile.jpg") into tOutcome
   TestDiagnostic tOutcome
   TestAssert "a JPEG that ends in its colour profile is refused", word 1 of tOutcome is "refused"
end TestJPEGEndingInItsProfileIsRefused

on TestJPEGEndingInItsPixelsIsRefusedAsBefore
   local tOutcome
   put _Outcome("ends-in-its-pixels.jpg") into tOutcome
   TestDiagnostic tOutcome
   TestAssert "a JPEG cut in its pixels: its size is read and its pixels are not, as before", \
         tOutcome is "refused 64x16"
end TestJPEGEndingInItsPixelsIsRefusedAsBefore

on TestLongJPEGEndingInItsPixelsIsRefused
   -- the reader decoded its buffer again and read past its end
   local tOutcome
   put _Outcome("long-ends-in-its-pixels.jpg") into tOutcome
   TestDiagnostic tOutcome
   TestAssert "a long JPEG cut in its pixels is refused as a short one is", tOutcome is "refused 160x160"
end TestLongJPEGEndingInItsPixelsIsRefused

on TestBMPWithTooManyColoursIsNotTaken
   -- it hung: finding the depth for 4294902015 colours never ended
   local tOutcome
   put _Outcome("too-many-colours.bmp") into tOutcome
   TestDiagnostic tOutcome
   TestAssert "a BMP that says it has more than 65536 colours is not taken", tOutcome is "not taken"
end TestBMPWithTooManyColoursIsNotTaken

on TestBMPWithMoreColoursThanItsPixelsUseStillLoads
   -- 300 colours, more than 8 bits a pixel can use, read as before
   local tOutcome
   put _Outcome("300-colours.bmp") into tOutcome
   TestDiagnostic tOutcome
   TestAssert "a BMP with 300 colours loads, with its first four", \
         tOutcome is "2x2 200,10,20 30,180,40 50,60,170 250,250,5"
end TestBMPWithMoreColoursThanItsPixelsUseStillLoads

on TestXBMEndingEarlyIsNotTaken
   -- it crashed: at the end of the file the line reader wrote its end
   -- 4 GiB past its buffer
   local tOutcome
   put _Outcome("ends-early.xbm") into tOutcome
   TestDiagnostic tOutcome
   TestAssert "an XBM that ends before its pixels is not taken", tOutcome is "not taken"
end TestXBMEndingEarlyIsNotTaken

on TestXPMEndingEarlyIsNotTaken
   -- it crashed, for the same reason
   local tOutcome
   put _Outcome("ends-early.xpm") into tOutcome
   TestDiagnostic tOutcome
   TestAssert "an XPM that ends before its colours is not taken", tOutcome is "not taken"
end TestXPMEndingEarlyIsNotTaken

on TestPGMWithHighestValue0IsBlack
   -- it hung on an Intel processor: each value is divided by the highest
   -- one, which the header says is 0, and the signal that raises there was
   -- answered by dividing again. An ARM one makes that division 0, so the
   -- picture loaded there, all black, as it does on both now
   local tOutcome
   put _Outcome("highest-value-0.pgm") into tOutcome
   TestDiagnostic tOutcome
   TestAssert "a PGM of text whose highest value is 0 loads black", \
         tOutcome is "2x2 0,0,0 0,0,0 0,0,0 0,0,0"
end TestPGMWithHighestValue0IsBlack

on TestPPMWithHighestValue0IsBlack
   -- the same, with values over 0 (a PPM of bytes is not refused for
   -- values over its highest one, as a PGM or PPM of text is)
   local tOutcome
   put _Outcome("highest-value-0.ppm") into tOutcome
   TestDiagnostic tOutcome
   TestAssert "a PPM of bytes whose highest value is 0 loads black", tOutcome is "2x1 0,0,0 0,0,0"
end TestPPMWithHighestValue0IsBlack

on TestVeryWidePPMIsNotTaken
   -- it crashed: the size of a row of 4,294,967,328 bits wrapped round to 4
   -- bytes, and the 268 million values of the row were read and written in
   -- a buffer of that size
   local tOutcome
   put _Outcome("very-wide.ppm") into tOutcome
   TestDiagnostic tOutcome
   TestAssert "a PPM 89 million pixels wide that ends early is not taken", tOutcome is "not taken"
end TestVeryWidePPMIsNotTaken

on TestRLEBMPWithoutColourTableHasNoColours
   -- it crashed: its colours were looked up in a table that was not there
   local tOutcome
   put _Outcome("rle-without-colours.bmp") into tOutcome
   TestDiagnostic tOutcome
   TestAssert "an RLE BMP with no colour table loads with no colours", \
         tOutcome is "2x2 0,0,0 0,0,0 0,0,0 0,0,0"
end TestRLEBMPWithoutColourTableHasNoColours

on TestBMPPixelsPastItsColoursAreNone
   -- two colours, and pixels of 5 and 200: they were read from past the
   -- end of a table of two (what lay there was 0 in the runs tried, which
   -- is what they are now)
   local tOutcome
   put _Outcome("pixels-past-its-colours.bmp") into tOutcome
   TestDiagnostic tOutcome
   TestAssert "pixels that name no colour of a BMP are 0", tOutcome is "2x2 255,0,0 0,0,255 0,0,0 0,0,0"
end TestBMPPixelsPastItsColoursAreNone

on TestBMPWithNoBitsForAColourHasNoneOfIt
   -- (Two pixels of 32 bits, whose masks leave blue no bits. It counted the
   -- zeros before the first bit of the mask, and then moved 32 bits by 32.)
   local tBMP, tPixels
   put "BM" & binaryEncode("I4", 74, 0, 66, 40) into tBMP
   put binaryEncode("I2S2I6", 2, 1, 1, 32, 3, 8, 2835, 2835, 0, 0) after tBMP
   put binaryEncode("I3", 16711680, 65280, 0) after tBMP
   put binaryEncode("C8", 99, 50, 255, 0, 99, 200, 1, 0) after tBMP
   create image "no-blue"
   set the text of image "no-blue" to tBMP
   put the imageData of image "no-blue" into tPixels
   TestAssert "its size", the width of image "no-blue" is 2 and the height of image "no-blue" is 1
   delete image "no-blue"
   TestAssertIs "the colours that have bits", tPixels, binaryEncode("C8", 255, 255, 50, 0, 255, 1, 200, 0)
end TestBMPWithNoBitsForAColourHasNoneOfIt

on TestVeryWideBMPLoads
   -- it crashed: the engine keeps such a picture RLE-compressed (the
   -- paintCompression, "rle" unless a script sets it), and the compressor
   -- took each colour's rows of 65,540 bytes for rows of 4, copying them
   -- past the end of its buffer. Its width is what a width over 65,535 has
   -- always been in an image, the remainder of it over 65,536 (the
   -- engine's rectangles are 16 bits), and its few coloured pixels are
   -- lost in that
   local tCompression, tOutcome
   put the paintCompression into tCompression
   set the paintCompression to "rle"
   put _Outcome("very-wide.bmp") into tOutcome
   set the paintCompression to tCompression
   TestDiagnostic tOutcome
   TestAssert "a BMP 524,292 pixels wide loads", tOutcome is "4x2 0,0,0 0,0,0 0,0,0 0,0,0"
end TestVeryWideBMPLoads

on TestVeryTallBMPIsNotTaken
   -- it crashed: the compressor keeps a picture of 8 colours or fewer as a
   -- plane of bits for each colour (and one for transparency), and this
   -- one's 9 planes, 1 pixel wide and 120 million high, are more than 4 GB
   -- between them. The size of the planes wrapped round to 25 MB, which the
   -- planes were then written far past. Planes of more than 4 GB are refused
   -- now, as a bitmap of more than 4 GB always was, and the image does not
   -- take the picture, as with any data the engine cannot keep
   local tCompression, tOutcome
   put the paintCompression into tCompression
   set the paintCompression to "rle"
   put _Outcome("very-tall.bmp") into tOutcome
   set the paintCompression to tCompression
   TestDiagnostic tOutcome
   TestAssert "a BMP 120 million pixels high is not taken", tOutcome is "not taken"
end TestVeryTallBMPIsNotTaken

on TestGIFWithItsLastBlockTooLongIsRefused
   -- it hung: at the end of the file the GIF reader was told it had read
   -- what it asked for, so it read the same 16 bytes of nothing for ever
   local tOutcome
   put _Outcome("last-block-too-long.gif") into tOutcome
   TestDiagnostic tOutcome
   TestAssert "a GIF whose last block runs past its end is refused", word 1 of tOutcome is "refused"
end TestGIFWithItsLastBlockTooLongIsRefused

on TestGIFEndingInAnExtensionIsRefused
   -- it crashed or hung: what the reader's buffers held before was taken
   -- for the extension
   local tOutcome
   put _Outcome("ends-in-an-extension.gif") into tOutcome
   TestDiagnostic tOutcome
   TestAssert "a GIF that ends at an extension is refused", word 1 of tOutcome is "refused"
end TestGIFEndingInAnExtensionIsRefused

on TestGIFEndingAfterItsPixelsIsRefusedAsBefore
   local tOutcome
   put _Outcome("ends-after-its-pixels.gif") into tOutcome
   TestDiagnostic tOutcome
   TestAssert "a GIF cut after its pixels is refused, as before", word 1 of tOutcome is "refused"
end TestGIFEndingAfterItsPixelsIsRefusedAsBefore

on TestBMPWithAVeryLongRowIsNotTaken
   -- it crashed, as the PPM above did: the size of its row of 4,294,967,328
   -- bits wrapped round to 4 bytes, and the row's pixels were read from past
   -- the end of a buffer of that size
   local tOutcome
   put _Outcome("row-too-long.bmp") into tOutcome
   TestDiagnostic tOutcome
   TestAssert "a BMP 134 million pixels wide, of 32 bits each, is not taken", tOutcome is "not taken"
end TestBMPWithAVeryLongRowIsNotTaken

on TestBitFieldBMPWithAVeryLongRowIsNotTaken
   -- the same, in the reader of BMPs whose header says which bits are which
   -- colour's
   local tOutcome
   put _Outcome("bit-field-row-too-long.bmp") into tOutcome
   TestDiagnostic tOutcome
   TestAssert "a BMP of bit fields that is as wide is not taken", tOutcome is "not taken"
end TestBitFieldBMPWithAVeryLongRowIsNotTaken

on TestBMPOf12BitsAPixelIsBlackPastItsRow
   -- a pixel of any depth but 8 bits or fewer, 16 or 24 is read as 32 bits, so
   -- the 8 bytes of this row are two pixels. The other two were read from
   -- past the end of its buffer, and a wider picture crashed
   local tOutcome
   put _Outcome("12-bits-a-pixel.bmp") into tOutcome
   TestDiagnostic tOutcome
   TestAssert "the pixels of a BMP that its rows do not hold are black", \
         tOutcome is "4x1 200,10,20 30,180,40 0,0,0 0,0,0"
end TestBMPOf12BitsAPixelIsBlackPastItsRow

on TestBMPOf15BitFieldsIsNotTaken
   -- it crashed: a pixel was read a byte at a time until exactly 15 bits of
   -- it were read, which never came
   local tOutcome
   put _Outcome("15-bit-fields.bmp") into tOutcome
   TestDiagnostic tOutcome
   TestAssert "a BMP of bit fields of 15 bits a pixel is not taken", tOutcome is "not taken"
end TestBMPOf15BitFieldsIsNotTaken

on TestBMPWithNoWidthIsAnImageWithNoWidth
   -- it hung, for minutes: 2,147,483,647 rows were read, of no pixels each.
   -- (The image's height is the remainder of that over 65,536, as a width
   -- over 65,535 is above)
   local tOutcome
   put _WithNoPixels("no-width.bmp") into tOutcome
   TestDiagnostic tOutcome
   TestAssert "a BMP with no width and 2 thousand million rows ends at once", tOutcome is "0x65535 0 0"
end TestBMPWithNoWidthIsAnImageWithNoWidth

-- An image takes a BMP, an XPM or an XWD with no width or no height, and has
-- its size, as it always did. Asked for its data, the engine crashed, or
-- gave what lay in memory: the image had no colours, which is how a picture
-- with a colour for each pixel is kept, and those were not there

on TestBMPWithNoRowsHasNoData
   local tOutcome
   put _WithNoPixels("no-rows.bmp") into tOutcome
   TestDiagnostic tOutcome
   TestAssert "a BMP with no rows: its size as before, and no data", tOutcome is "5x0 0 0"
end TestBMPWithNoRowsHasNoData

on TestXPMWithNoWidthHasNoData
   local tOutcome
   put _WithNoPixels("no-width.xpm") into tOutcome
   TestDiagnostic tOutcome
   TestAssert "an XPM with no width: its size as before, and no data", tOutcome is "0x5 0 0"
end TestXPMWithNoWidthHasNoData

on TestXWDWithNoRowsHasNoData
   local tOutcome
   put _WithNoPixels("no-rows.xwd") into tOutcome
   TestDiagnostic tOutcome
   TestAssert "an XWD with no rows: its size as before, and no data", tOutcome is "5x0 0 0"
end TestXWDWithNoRowsHasNoData

on TestDataIsSetInAPictureWithNoRows
   -- each of these waited for ever: the bytes for a row were worked out from none
   local tFile, tProperty
   repeat for each item tFile in "no-rows.bmp,no-rows.xwd,no-width.xpm"
      repeat for each item tProperty in "imageData,alphaData,maskData"
         create image "empty"
         set the text of image "empty" to url ("binfile:" & TestGetInputFile("damaged-images/" & tFile))
         do "set the" && tProperty && "of image" && quote & "empty" & quote && "to" && \
               quote & "abcdefghijklmnopqrstuvwxyz" & quote
         TestAssertIs tFile & ":" && tProperty, the number of bytes of the imageData of image "empty", 0
         delete image "empty"
      end repeat
   end repeat
end TestDataIsSetInAPictureWithNoRows

-- Imports pFile's picture into the stack that is in front
on _Import pFile
   import paint from file TestGetInputFile("damaged-images/" & pFile)
end _Import

on TestPictureTallerThanAnImageCanBeIsNotTaken
   -- with no width there are no pixels, and a header can say that there are
   -- more rows than the 2,147,483,647 that an image can have
   local tFile, tOutcome, tPixels
   put _Outcome("too-tall.bmp") into tOutcome
   TestDiagnostic tOutcome
   TestAssert "a BMP of 2,147,483,648 rows is not taken", tOutcome is "not taken"
   put _Outcome("too-tall.xwd") into tOutcome
   TestDiagnostic tOutcome
   TestAssert "an XWD of 4,294,967,295 rows is not taken", tOutcome is "not taken"

   create invisible stack "DamagedImages"
   set the defaultStack to "DamagedImages"
   repeat for each item tFile in "too-tall.bmp,too-tall.xwd"
      create image tFile
      set the filename of image tFile to TestGetInputFile("damaged-images/" & tFile)
      put "none" into tPixels
      try
         put the number of bytes of the imageData of image tFile into tPixels
      catch tError
      end try
      TestAssertIs "the pixels of an image that shows the file" && tFile, tPixels, "none"
      export snapshot from image tFile to tPixels as PNG
      TestAssertIs "what is seen of it", the result, empty
      TestAssertThrow "importing" && tFile, "_Import", the long id of me, "EE_IMPORT_CANTREAD", tFile
   end repeat
end TestPictureTallerThanAnImageCanBeIsNotTaken

-- A stack with a button and an image, which has pFile's picture, or a red
-- pixel's when it does not take that one, saved with the paintCompression
-- pCompression and opened from its file again: the images and buttons it
-- has, and the size of the image's picture
private function _Reopened pFile, pCompression
   local tPath, tOut
   put the tempName into tPath
   put tPath & return after sFiles
   lock messages
   create invisible stack "DamagedImages"
   create button "beside" in card 1 of stack "DamagedImages"
   create image "picture" in card 1 of stack "DamagedImages"
   set the paintCompression to pCompression
   set the text of image "picture" of card 1 of stack "DamagedImages" to \
         "P3" & lf & "1 1" & lf & "255" & lf & "255 0 0" & lf
   set the text of image "picture" of card 1 of stack "DamagedImages" to \
         url ("binfile:" & TestGetInputFile("damaged-images/" & pFile))
   save stack "DamagedImages" as tPath
   if the result is not empty then
      return "not saved:" && the result
   end if
   delete stack "DamagedImages"
   try
      put the number of images of card 1 of stack tPath && the number of buttons of card 1 of stack tPath into tOut
      put space & the formattedWidth of image 1 of card 1 of stack tPath & "x" & \
            the formattedHeight of image 1 of card 1 of stack tPath after tOut
      delete stack "DamagedImages"
   catch tError
      return "not opened:" && line 1 of tError
   end try
   return tOut
end _Reopened

on TestStackWithAPictureWithNoPixelsOpensAgain
   -- a stack saved with such an image could not be opened again: its file
   -- said that data followed, and none did
   TestSkipIfNot "write"
   local tFile, tOutcome
   repeat for each item tFile in "no-rows.bmp 5x0,no-width.xpm 0x5,no-rows.xwd 5x0"
      put _Reopened(word 1 of tFile, "rle") into tOutcome
      TestDiagnostic word 1 of tFile & ":" && tOutcome
      TestAssert "a stack with" && word 1 of tFile && "opens again, with all it had", \
            tOutcome is "1 1" && word 2 of tFile
   end repeat
end TestStackWithAPictureWithNoPixelsOpensAgain

on TestPictureThatPNGOrJPEGCannotHoldIsNotTaken
   -- with the paintCompression "png" or "jpeg", the engine keeps a picture as
   -- one. A PNG cannot have no rows, nor a JPEG be over 65,500 pixels wide;
   -- the encoder's refusal was taken for a picture with no data, which
   -- blanked the image, and spoiled the stack it was saved in, as above. The
   -- image keeps the picture it had now, as with any data it cannot take
   TestSkipIfNot "write"
   local tOutcome
   put _Reopened("no-rows.bmp", "png") into tOutcome
   TestDiagnostic tOutcome
   TestAssert "a picture with no rows is not taken as a PNG", tOutcome is "1 1 1x1"
   put _Reopened("very-wide.bmp", "jpeg") into tOutcome
   TestDiagnostic tOutcome
   TestAssert "a picture 524,292 pixels wide is not taken as a JPEG", tOutcome is "1 1 1x1"
end TestPictureThatPNGOrJPEGCannotHoldIsNotTaken

on TestFlippedPictureThatJPEGCannotHoldIsSaved
   -- the same happened to a picture that the image had already, when a
   -- script flipped or rotated it, or a person painted on it, while the
   -- paintCompression was one that has no room for it: the stack it was then
   -- saved in could not be opened again. It is kept as "rle" keeps it now
   TestSkipIfNot "write"
   local tPath, tPixels, tPicture, tOutcome, i
   put "P5" & lf & "65520 1" & lf & "255" & lf into tPicture
   repeat with i = 1 to 65520
      put numToByte(i mod 256) after tPicture
   end repeat
   put the tempName into tPath
   put tPath & return after sFiles
   lock messages
   create invisible stack "DamagedImages"
   create image "picture" in card 1 of stack "DamagedImages"
   set the paintCompression to "rle"
   set the text of image "picture" of card 1 of stack "DamagedImages" to tPicture
   set the paintCompression to "jpeg"
   flip image "picture" of card 1 of stack "DamagedImages" horizontal
   put the imageData of image "picture" of card 1 of stack "DamagedImages" into tPixels
   -- the last two pixels are grey 239 and 240
   TestAssert "a picture 65,520 pixels wide is flipped", \
         byteToNum(byte 2 of tPixels) is 240 and byteToNum(byte 6 of tPixels) is 239
   save stack "DamagedImages" as tPath
   TestAssert "and the stack is saved", the result is empty
   delete stack "DamagedImages"
   try
      put the imageData of image 1 of card 1 of stack tPath into tOutcome
      delete stack "DamagedImages"
   catch tOutcome
      put "not opened:" && line 1 of tOutcome into tOutcome
      TestDiagnostic tOutcome
   end try
   TestAssert "with the picture as it was", tOutcome is tPixels
end TestFlippedPictureThatJPEGCannotHoldIsSaved

on TestXBMWithALineOf128CharactersLoads
   -- a whole picture, which loaded and still does. The reader takes 127
   -- characters of a line at a time, and after a number at their end (this
   -- line's last, 0x34) it went on to read past the end of its buffer
   local tOutcome
   put _Outcome("line-of-128.xbm", "1,2,161,162,163,164,165,166,167,168") into tOutcome
   TestDiagnostic tOutcome
   TestAssert "an XBM with a line of 128 characters loads as before", tOutcome is \
         "168x2 0,0,0 255,255,255 0,0,0 0,0,0 255,255,255 0,0,0 255,255,255 255,255,255 0,0,0 0,0,0"
end TestXBMWithALineOf128CharactersLoads

on TestXBMWithXPMDefinesLoads
   -- the first XPM format starts as an XBM does, and has three defines of its
   -- own, which mean nothing in an XBM. The reader told the compiler that
   -- they cannot be there, so what it did then was up to the compiler
   local tOutcome
   put _Outcome("xpm-1-defines.xbm") into tOutcome
   TestDiagnostic tOutcome
   TestAssert "an XBM with an XPM's defines loads as before", \
         tOutcome is "8x1 255,255,255 0,0,0 255,255,255 0,0,0"
end TestXBMWithXPMDefinesLoads

on TestXPMWith65536CharactersAPixelIsNotTaken
   -- it crashed: a row of 65,536 such pixels is 4,294,967,296 characters,
   -- which wrapped round to none, so a line of two was enough for it, and
   -- the pixels were read from far past its end
   local tOutcome
   put _Outcome("65536-characters-a-pixel.xpm") into tOutcome
   TestDiagnostic tOutcome
   TestAssert "an XPM whose line is shorter than its row is not taken", tOutcome is "not taken"
end TestXPMWith65536CharactersAPixelIsNotTaken

on TestXPMWith2000000000ColoursIsNotTaken
   -- the system ended the engine: it set 16 GB aside for the colours, and
   -- cleared them, before it read the first
   local tOutcome
   put _Outcome("2000000000-colours.xpm") into tOutcome
   TestDiagnostic tOutcome
   TestAssert "an XPM without the colours that its header says is not taken", tOutcome is "not taken"
end TestXPMWith2000000000ColoursIsNotTaken

on TestXWDWith65537RowsLoads
   -- it hung: the rows were counted in 16 bits, which never come to 65,537.
   -- (The image's height is the remainder of that over 65,536)
   local tOutcome
   put _Outcome("65537-rows.xwd") into tOutcome
   TestDiagnostic tOutcome
   TestAssert "an XWD with 65,537 rows loads", word 1 of tOutcome is "8x1"
end TestXWDWith65537RowsLoads

on TestXWD65537WideLoads
   -- it crashed: so were the pixels of a row, which were written without end
   local tOutcome
   put _Outcome("65537-wide.xwd") into tOutcome
   TestDiagnostic tOutcome
   TestAssert "an XWD 65,537 pixels wide loads", word 1 of tOutcome is "1x1"
end TestXWD65537WideLoads

on TestXWDWithLinesOf2GBIsNotTaken
   -- it crashed: the size of its two lines wrapped round to nothing, and
   -- they were read from past the end of a buffer of that size
   local tOutcome
   put _Outcome("lines-of-2-gigabytes.xwd") into tOutcome
   TestDiagnostic tOutcome
   TestAssert "an XWD of more than 4 GB is not taken", tOutcome is "not taken"
end TestXWDWithLinesOf2GBIsNotTaken

on TestXWDPixelsThatItDoesNotHoldAreBlack
   -- each was read from past the end of what the file gives: the pixels of a
   -- line longer than its header says, the last ones of 24 bits (which the
   -- reader takes for 32, so their colours are not the picture's), and the
   -- colours of pixels that name none
   local tOutcome
   put _Outcome("short-line.xwd") into tOutcome
   TestDiagnostic tOutcome
   TestAssert "the pixels past an XWD's data are black", tOutcome is "4x1 255,0,0 0,255,0 0,0,0 0,0,0"
   put _Outcome("24-bits-a-pixel.xwd", "4") into tOutcome
   TestDiagnostic tOutcome
   TestAssert "so are those of 24 bits", tOutcome is "4x1 0,0,0"
   put _Outcome("pixels-past-its-colours.xwd") into tOutcome
   TestDiagnostic tOutcome
   TestAssert "pixels that name no colour of an XWD are black", tOutcome is "4x1 255,0,0 0,0,0 0,0,0 0,0,0"
end TestXWDPixelsThatItDoesNotHoldAreBlack

on TestXWDNameWithNoEndIsThatName
   -- an image that a script imports has the name that the XWD gives. This
   -- one has no zero after it, and what lay past it in memory was read too
   local tOutcome
   put _Outcome("name-with-no-end.xwd") into tOutcome
   TestDiagnostic tOutcome
   TestAssert "an XWD whose name has no end loads", tOutcome is "4x1 255,0,0 0,255,0 0,0,255 255,255,0"
   import paint from file TestGetInputFile("damaged-images/name-with-no-end.xwd")
   put the short name of the last image into tOutcome
   delete the last image
   TestDiagnostic tOutcome
   TestAssert "and its image has that name", tOutcome is "Terminal"
end TestXWDNameWithNoEndIsThatName

-- What 60 pictures may leave behind, in KB
constant kLeftBehind = 5000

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

-- What reading pData 60 times leaves behind, in KB, once the engine has what
-- it keeps: memory lost is lost each time. An engine built with ASan holds on
-- to the last 256 MB that it freed, so what it has in use grows until then.
private function _LeftBehind pData, @rOutcome
   local tBefore, tPixels, tLeft
   repeat 20 times
      put _Resident() into tBefore
      repeat 60 times
         create image "leaves"
         set the text of image "leaves" to pData
         try
            put the imageData of image "leaves" into tPixels
            put "read" into rOutcome
         catch tError
            put "refused" into rOutcome
         end try
         put empty into tPixels
         delete image "leaves"
      end repeat
      put _Resident() - tBefore into tLeft
      if tLeft < kLeftBehind then exit repeat
   end repeat
   return tLeft
end _LeftBehind

-- A picture cut short in its pixels is refused when most of them have been read:
-- the memory they went into must be given back
on TestPictureCutShortLeavesNoMemoryBehind
   if the platform is not "Linux" or _Resident() is empty then
      TestSkip "a picture cut short leaves no memory behind", "the memory in use is read from /proc"
      return empty
   end if

   local tPixels, tPNG, tJPEG, tOutcome, tLeft
   repeat with tPixel = 1 to 300 * 300
      put numToByte(0) & numToByte(tPixel * 7 mod 251) & numToByte(tPixel mod 256) & numToByte(tPixel * 13 mod 241) after tPixels
   end repeat
   create image "source"
   set the rect of image "source" to 0,0,300,300
   set the imageData of image "source" to tPixels
   export image "source" to tPNG as PNG
   export image "source" to tJPEG as JPEG
   delete image "source"

   -- (each has 350 KB of pixels, so 60 of them would be 21 MB)
   put _LeftBehind(tPNG, tOutcome) into tLeft
   TestAssertIs "the whole PNG", tOutcome, "read"
   put _LeftBehind(byte 1 to -1000 of tPNG, tOutcome) into tLeft
   TestAssertIs "the PNG cut short", tOutcome, "refused"
   TestDiagnostic "PNG:" && tLeft && "KB"
   TestAssert "the PNG cut short leaves no memory behind", tLeft < kLeftBehind
   put _LeftBehind(byte 1 to -1000 of tJPEG, tOutcome) into tLeft
   TestAssertIs "the JPEG cut short", tOutcome, "refused"
   TestDiagnostic "JPEG:" && tLeft && "KB"
   TestAssert "the JPEG cut short leaves no memory behind", tLeft < kLeftBehind
end TestPictureCutShortLeavesNoMemoryBehind
