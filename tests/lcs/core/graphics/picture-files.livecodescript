script "CoreGraphicsPictureFiles"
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

-- Pictures as files: a JPEG that says how the camera was held, a picture with a mask in
-- a file of its own, every order of the bytes of "export ... as raw", BMPs with a table
-- of colours, and pictures that were drawn before their pixels are asked for.
--
-- Most of them are this one: red, green, blue and white in its four corners.

constant kWidth = 32, kHeight = 16

local sFolder

private command _Start
   create invisible stack "Picture files"
   set the defaultStack to "Picture files"
   create image "p"
   set the rect of image "p" to 0, 0, kWidth, kHeight
   set the imageData of image "p" to _Corners()
end _Start

on TestTeardown
   if there is a stack "Picture files" then delete stack "Picture files"
   if sFolder is not empty then TestRemoveFolder sFolder
end TestTeardown

private function _File pName
   TestSkipIfNot "write"
   if sFolder is empty then put TestMakeFolder() into sFolder
   return sFolder & "/" & pName
end _File

private function _Pixels pCount, pRed, pGreen, pBlue
   local tPixels
   repeat pCount times
      put binaryEncode("CCCC", 0, pRed, pGreen, pBlue) after tPixels
   end repeat
   return tPixels
end _Pixels

-- The imageData of the picture
private function _Corners
   local tTop, tBottom, tData
   put _Pixels(kWidth / 2, 255, 0, 0) & _Pixels(kWidth / 2, 0, 255, 0) into tTop
   put _Pixels(kWidth / 2, 0, 0, 255) & _Pixels(kWidth / 2, 255, 255, 255) into tBottom
   repeat kHeight / 2 times
      put tTop after tData
   end repeat
   repeat kHeight / 2 times
      put tBottom after tData
   end repeat
   return tData
end _Corners

-- What a pixel looks like: red, green, blue, white, black, or its numbers
private function _Name pRed, pGreen, pBlue
   local tPart, tName
   repeat for each item tPart in pRed & comma & pGreen & comma & pBlue
      if tPart > 215 then put "1" after tName
      else if tPart < 40 then put "0" after tName
      else put "?" after tName
   end repeat
   switch tName
      case "100"
         return "red"
      case "010"
         return "green"
      case "001"
         return "blue"
      case "111"
         return "white"
      case "000"
         return "black"
   end switch
   return pRed & "-" & pGreen & "-" & pBlue
end _Name

-- The size of image pName, and its corners: above left and right, below left and right
private function _Looks pName
   local tData, tWidth, tHeight, tPlace, tAt, tLooks
   put the formattedWidth of image pName into tWidth
   put the formattedHeight of image pName into tHeight
   put the imageData of image pName into tData
   if the number of bytes of tData is not tWidth * tHeight * 4 then return tWidth & "x" & tHeight && the number of bytes of tData
   put tWidth & "x" & tHeight into tLooks
   repeat for each item tPlace in "0," & tWidth - 1 & comma & (tHeight - 1) * tWidth & comma & tHeight * tWidth - 1
      put tPlace * 4 into tAt
      put space & _Name(byteToNum(byte tAt + 2 of tData), byteToNum(byte tAt + 3 of tData), byteToNum(byte tAt + 4 of tData)) after tLooks
   end repeat
   return tLooks
end _Looks

-- Exif data with the orientation pHow, and another entry before it. pOrder is "II" (the
-- lowest byte first) or "MM"
private function _Exif pOrder, pHow
   if pOrder is "II" then
      return "Exif" & null & null & "II" & _Number(42, "low") & _Number(8, "low") & _Number(0, "low") & _Number(2, "low") \
            & _Number(271, "low") & _Number(3, "low") & _Number(1, "low") & _Number(0, "low") & _Number(7, "low") & _Number(0, "low") \
            & _Number(274, "low") & _Number(3, "low") & _Number(1, "low") & _Number(0, "low") & _Number(pHow, "low") & _Number(0, "low") \
            & _Number(0, "low") & _Number(0, "low")
   end if
   return "Exif" & null & null & "MM" & _Number(42) & _Number(0) & _Number(8) & _Number(2) \
         & _Number(271) & _Number(3) & _Number(0) & _Number(1) & _Number(7) & _Number(0) \
         & _Number(274) & _Number(3) & _Number(0) & _Number(1) & _Number(pHow) & _Number(0) \
         & _Number(0) & _Number(0)
end _Exif

-- A number as two bytes
private function _Number pNumber, pOrder
   if pOrder is "low" then return numToByte(pNumber mod 256) & numToByte(pNumber div 256)
   return numToByte(pNumber div 256) & numToByte(pNumber mod 256)
end _Number

-- pJPEG with a part of its own at the start
private function _WithExif pJPEG, pExif
   put numToByte(255) & numToByte(225) & _Number(the number of bytes of pExif + 2) & pExif after byte 2 of pJPEG
   return pJPEG
end _WithExif

private function _JPEG
   local tJPEG, tQuality
   put the JPEGQuality into tQuality
   set the JPEGQuality to 100
   export image "p" to tJPEG as JPEG
   set the JPEGQuality to tQuality
   return tJPEG
end _JPEG

-- A photo is stored as the camera saw it, and says how it has to be turned
on TestHowTheCameraWasHeld
   local tJPEG, tOrder, tHow, tLooks, tExpected
   _Start
   put _JPEG() into tJPEG
   put "32x16 red green blue white" into tExpected[1]
   put "32x16 green red white blue" into tExpected[2]
   put "32x16 white blue green red" into tExpected[3]
   put "32x16 blue white red green" into tExpected[4]
   put "16x32 red blue green white" into tExpected[5]
   put "16x32 blue red white green" into tExpected[6]
   put "16x32 white green blue red" into tExpected[7]
   put "16x32 green white red blue" into tExpected[8]
   put tExpected[1] into tExpected[0]
   put tExpected[1] into tExpected[9]
   create image "photo"
   set the text of image "photo" to tJPEG
   TestAssertIs "without a word about it", _Looks("photo"), tExpected[1]
   repeat for each item tOrder in "II,MM"
      repeat with tHow = 0 to 9
         set the text of image "photo" to _WithExif(tJPEG, _Exif(tOrder, tHow))
         TestAssertIs tOrder && tHow, _Looks("photo"), tExpected[tHow]
      end repeat
   end repeat
end TestHowTheCameraWasHeld

-- Exif data that says nothing, or something that is not Exif
on TestExifWithoutAnOrientation
   local tJPEG, tExif, tCase, tBroken
   _Start
   put _JPEG() into tJPEG
   put _Exif("II", 6) into tExif
   create image "photo"
   repeat for each item tCase in "another word,another order,another number,no entries,cut off,short"
      put tExif into tBroken
      switch tCase
         case "another word"
            put "Exit" into byte 1 to 4 of tBroken
            break
         case "another order"
            put "IM" into byte 7 to 8 of tBroken
            break
         case "another number"
            put _Number(43, "low") into byte 9 to 10 of tBroken
            break
         case "no entries"
            put _Number(0, "low") into byte 15 to 16 of tBroken
            break
         case "cut off"
            delete byte 30 to -1 of tBroken
            break
         case "short"
            delete byte 10 to -1 of tBroken
            break
      end switch
      set the text of image "photo" to _WithExif(tJPEG, tBroken)
      TestAssertIs tCase, _Looks("photo"), "32x16 red green blue white"
   end repeat
end TestExifWithoutAnOrientation

-- From a file, and where the picture is the import command's or a file of the image
on TestPhotoFromAFile
   local tFile
   _Start
   put _File("photo.jpg") into tFile
   put _WithExif(_JPEG(), _Exif("MM", 6)) into url ("binfile:" & tFile)
   create image "photo"
   set the filename of image "photo" to tFile
   TestAssertIs "the filename", _Looks("photo"), "16x32 blue red white green"
   import paint from file tFile
   TestAssertIs "the import command", _Looks("photo.jpg"), "16x32 blue red white green"
end TestPhotoFromAFile

-- A mask in a file of its own: where it is white, the picture is seen. It is a PBM, PGM
-- or PPM, and only a picture that is one of them too takes it
on TestImportWithAMask
   local tFile, tMask, tKind, tRow
   _Start
   put _File("picture.ppm") into tFile
   put _File("picture.pbm") into tMask
   export image "p" to file tFile as paint
   repeat for each item tKind in "P1,P4,P5,P6"
      switch tKind
         case "P1"
            -- (numbers as text; 0 is white)
            put "P1" & lf & kWidth && kHeight & lf into url ("binfile:" & tMask)
            repeat kHeight / 2 times
               put _Many("0 ", 16) & _Many("1 ", 16) & lf after url ("binfile:" & tMask)
            end repeat
            repeat kHeight / 2 times
               put _Many("1 ", 16) & _Many("0 ", 16) & lf after url ("binfile:" & tMask)
            end repeat
            break
         case "P4"
            put "P4" & lf & kWidth && kHeight & lf & _Many(binaryEncode("H*", "0000ffff"), 8) & \
                  _Many(binaryEncode("H*", "ffff0000"), 8) into url ("binfile:" & tMask)
            break
         case "P5"
            put _Many(numToByte(255), 16) & _Many(numToByte(0), 16) into tRow
            put "P5" & lf & kWidth && kHeight & lf & "255" & lf & _Many(tRow, 8) & \
                  _Many(byte 17 to 32 of tRow & byte 1 to 16 of tRow, 8) into url ("binfile:" & tMask)
            break
         case "P6"
            put _Many(numToByte(255), 48) & _Many(numToByte(0), 48) into tRow
            put "P6" & lf & kWidth && kHeight & lf & "255" & lf & _Many(tRow, 8) & \
                  _Many(byte 49 to 96 of tRow & byte 1 to 48 of tRow, 8) into url ("binfile:" & tMask)
            break
      end switch
      import paint from file tFile with mask tMask
      TestAssertIs "with a mask of" && tKind & ": the result", the result, empty
      TestAssertIs "with a mask of" && tKind, _Opaque(the number of images), "1 0 0 1"
      delete image (the number of images)
   end repeat
   set the itemDelimiter to "/"
   put "picture.png" into item -1 of tFile
   export image "p" to file tFile as PNG
   import paint from file tFile with mask tMask
   TestAssertIs "a PNG with a mask", _Opaque(the number of images), "1 1 1 1"
end TestImportWithAMask

private function _Many pText, pCount
   local tText
   repeat pCount times
      put pText after tText
   end repeat
   return tText
end _Many

-- Which corners are to be seen
private function _Opaque pNumber
   local tAlpha, tPlace, tOut
   put the alphaData of image pNumber into tAlpha
   if the number of bytes of tAlpha is not kWidth * kHeight then return the number of bytes of tAlpha && "bytes"
   repeat for each item tPlace in "1," & kWidth & comma & (kHeight - 1) * kWidth + 1 & comma & kHeight * kWidth
      if byteToNum(byte tPlace of tAlpha) is 255 then put "1 " after tOut
      else if byteToNum(byte tPlace of tAlpha) is 0 then put "0 " after tOut
      else put "? " after tOut
   end repeat
   return word 1 to -1 of tOut
end _Opaque

-- A mask of another size is no mask for it, so there is no image
on TestImportWithAMaskOfAnotherSize
   local tFile, tMask, tError
   _Start
   put _File("picture.ppm") into tFile
   put _File("picture.pbm") into tMask
   export image "p" to file tFile as paint
   put "P4" & lf & "8 8" & lf & _Many(numToByte(0), 8) into url ("binfile:" & tMask)
   try
      import paint from file tFile with mask tMask
   catch tError
   end try
   TestAssert "the script is told", tError is not empty
   TestAssertIs "how many images there are", the number of images, 1
end TestImportWithAMaskOfAnotherSize

-- "export ... with mask" writes the picture, and a PBM with a dot for what is to be seen
on TestExportWithAMask
   local tFile, tMask, tAlpha
   _Start
   put _File("out.png") into tFile
   put _File("out.pbm") into tMask
   put _Many(_Many(numToByte(255), 16) & _Many(numToByte(0), 16), 8) & _Many(numToByte(0), 16 * 16) into tAlpha
   put numToByte(255) & numToByte(255) into byte -2 to -1 of tAlpha
   set the alphaData of image "p" to tAlpha
   export image "p" to file tFile with mask tMask as PNG
   TestAssertIs "the result", the result, empty
   TestAssertIs "the picture is there", byte 2 to 4 of url ("binfile:" & tFile), "PNG"
   TestAssertIs "the mask", _Hex(url ("binfile:" & tMask)), _Hex("P4" & lf & "32 16" & lf) & _Many("ffff0000", 8) & _Many("00000000", 7) & "00000003"
   export snapshot from image "p" to file tFile with mask tMask as JPEG
   TestAssertIs "a snapshot: the result", the result, empty
   TestAssertIs "and its mask", byte 1 to 9 of url ("binfile:" & tMask), "P4" & lf & "32 16" & lf
end TestExportWithAMask

private function _Hex pBytes
   local tHex
   get binaryDecode("H*", pBytes, tHex)
   return tHex
end _Hex

-- "as raw": the order of the bytes of each pixel
on TestExportAsRaw
   local tRaw, tAlpha
   _Start
   set the rect of image "p" to 0, 0, 2, 1
   set the imageData of image "p" to binaryEncode("CCCCCCCC", 0, 1, 2, 3, 0, 250, 251, 252)
   put numToByte(255) & numToByte(254) into tAlpha
   set the alphaData of image "p" to tAlpha
   export image "p" to tRaw as raw argb
   TestAssertIs "argb", _Hex(tRaw), "ff010203fefafbfc"
   export image "p" to tRaw as raw rgba
   TestAssertIs "rgba", _Hex(tRaw), "010203fffafbfcfe"
   export image "p" to tRaw as raw bgra
   TestAssertIs "bgra", _Hex(tRaw), "030201fffcfbfafe"
   export image "p" to tRaw as raw abgr
   TestAssertIs "abgr", _Hex(tRaw), "ff030201fefcfbfa"
   export image "p" to tRaw as raw
   TestAssertIs "nothing said", _Hex(tRaw), "ff010203fefafbfc"
end TestExportAsRaw

-- A BMP of few colours has a table of them, and only as many bits a pixel as it needs
on TestExportAsBMP
   local tBMP, tColours, tBits, tData, tColour
   _Start
   repeat for each item tColours in "1,2,4,16,17,256,300"
      set the rect of image "p" to 0, 0, 20, 15
      put empty into tData
      repeat with tColour = 0 to 299
         put _Pixels(1, (tColour mod tColours) mod 256, (tColour mod tColours) div 256, 7) after tData
      end repeat
      set the imageData of image "p" to tData
      put the imageData of image "p" into tData
      export image "p" to tBMP as BMP
      switch
         case tColours <= 2
            put 1 into tBits
            break
         case tColours <= 16
            put 4 into tBits
            break
         case tColours <= 256
            put 8 into tBits
            break
         default
            put 24 into tBits
      end switch
      TestAssertIs "with" && tColours && "colours: it is a BMP", byte 1 to 2 of tBMP, "BM"
      TestAssertIs "with" && tColours && "colours: bits a pixel", byteToNum(byte 29 of tBMP), tBits
      create image "back"
      set the text of image "back" to tBMP
      TestAssertIs "with" && tColours && "colours: the same picture comes back", md5Digest(the imageData of image "back") is md5Digest(tData), true
      delete image "back"
   end repeat
end TestExportAsBMP

-- The pixels of a picture that was drawn before. What can be seen through is kept in
-- another way for drawing, and is changed back
on TestPixelsAfterDrawing
   local tPNG, tAlpha, tSnapshot, tData
   _Start
   put _Many(numToByte(255), 256) & _Many(numToByte(128), 255) & numToByte(0) into tAlpha
   set the alphaData of image "p" to tAlpha
   export image "p" to tPNG as PNG
   create image "drawn"
   set the text of image "drawn" to tPNG
   export snapshot from image "drawn" to tSnapshot as PNG
   TestAssert "it is drawn", tSnapshot is not empty
   put the imageData of image "drawn" into tData
   TestAssertIs "what is opaque", _Hex(byte 2 to 4 of tData), "ff0000"
   TestAssertIs "what is half to be seen", _Hex(byte 256 * 4 + 2 to 256 * 4 + 4 of tData), "0000ff"
   TestAssertIs "how opaque each pixel is", md5Digest(the alphaData of image "drawn") is md5Digest(tAlpha), true
end TestPixelsAfterDrawing

-- A photo of print colours (cyan, magenta, yellow, black), of 16 by 16 dots: red and
-- green, blue and black. Adobe's programs write these the other way around, and say so
-- in a part "Adobe". The second one has no such part
on TestPrintColours
   local tJPEG
   _Start
   create image "print"
   put "/9j/7gAOQWRvYmUAZAAAAAAA/9sAQwACAQEBAQECAQEBAgICAgIEAwICAgIFBAQDBAYFBgYGBQYGBgcJCAYHCQcGBg" \
         & "gLCAkKCgoKCgYICwwLCgwJCgoK/8AAFAgAEAAQBEMRAE0RAFkRAEsRAP/EABYAAQEBAAAAAAAAAAAAAAAAAAoACf/E" \
         & "ABQQAQAAAAAAAAAAAAAAAAAAAAD/2gAOBEMATQBZAEsAAD8A38H/AB/2/gAZ/iSADP8AEf4f4gA3/9k=" into tJPEG
   set the text of image "print" to base64Decode(tJPEG)
   TestAssertIs "Adobe's", _Looks("print"), "16x16 red green blue black"
   put "/9j/2wBDAAIBAQEBAQIBAQECAgICAgQDAgICAgUEBAMEBgUGBgYFBgYGBwkIBgcJBwYGCAsICQoKCgoKBggLDAsKDA" \
         & "kKCgr/wAAUCAAQABAEQxEATREAWREASxEA/8QAFgABAQEAAAAAAAAAAAAAAAAACgAJ/8QAFBABAAAAAAAAAAAAAAAA" \
         & "AAAAAP/aAA4EQwBNAFkASwAAPwA/7fxv4P8An+ABpI/wANABgBo/x//Z" into tJPEG
   set the text of image "print" to base64Decode(tJPEG)
   TestAssertIs "without the part", _Looks("print"), "16x16 red green blue black"
end TestPrintColours

-- How many dots a JPEG has to an inch, which it can say for a centimetre too
on TestDotsPerInch
   local tJPEG, tData
   _Start
   put 300 into tData["density"]
   export image "p" with metadata tData to tJPEG as JPEG
   create image "photo"
   set the text of image "photo" to tJPEG
   put the metadata of image "photo" into tData
   TestAssertIs "written and read", tData["density"], 300
   TestAssertIs "dots per inch", byteToNum(byte 14 of tJPEG) & comma & byteToNum(byte 15 of tJPEG) * 256 + byteToNum(byte 16 of tJPEG), "1,300"
   put numToByte(2) into byte 14 of tJPEG
   put _Number(118) & _Number(118) into byte 15 to 18 of tJPEG
   set the text of image "photo" to tJPEG
   put the metadata of image "photo" into tData
   TestAssertIs "dots per centimetre", tData["density"], 300
end TestDotsPerInch

-- What a JPEG has that the engine does not know is passed over, also when it is long
on TestPartsOfAJPEGThatNobodyKnows
   local tJPEG, tOwn, tLength
   _Start
   put _JPEG() into tJPEG
   create image "photo"
   repeat for each item tLength in "1,100,5000,60000"
      put tJPEG into tOwn
      put numToByte(255) & numToByte(229) & _Number(tLength + 2) & _Many("x", tLength) after byte 2 of tOwn
      set the text of image "photo" to tOwn
      TestAssertIs "its own" && tLength && "bytes", _Looks("photo"), "32x16 red green blue white"
   end repeat
end TestPartsOfAJPEGThatNobodyKnows
