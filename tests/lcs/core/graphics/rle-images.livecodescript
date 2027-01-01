script "CoreGraphicsRLEImages"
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

-- Images the engine keeps RLE-compressed (engine/src/irle.cpp): with the
-- paintCompression "rle", its default, an image of no partial
-- transparency is kept so when a script sets its pixels. In the Linux
-- build, valgrind's memcheck runs these again (tools/ci/memcheck_tests.py),
-- where a read past one of the compressor's buffers fails the test.

-- 4 bytes a pixel, as the imageData has it: 255, then red, green and blue
private function _Pixels pCount, pRed, pGreen, pBlue
   local tPixel, tPixels
   put numToByte(255) & numToByte(pRed) & numToByte(pGreen) & numToByte(pBlue) into tPixel
   repeat pCount times
      put tPixel after tPixels
   end repeat
   return tPixels
end _Pixels

on TestRLEImageEndingInALoneByteKeepsItsPixels
   -- A row of 24 red pixels and 8 blue: the compressor keeps a row of bits
   -- for each colour, and blue's ends in a byte that stands alone. The
   -- compressor compared that byte with the one after it, which for the
   -- last colour was past the end of its buffer (OXT-Beyond 0.2.8-dp.4:
   -- memcheck reports a read of 1 byte there); the buffers have a byte
   -- more for it now. The pixels were and are kept as set.
   local tCompression, tPixels
   put the paintCompression into tCompression
   set the paintCompression to "rle"
   create image "rle"
   set the width of image "rle" to 32
   set the height of image "rle" to 1
   put _Pixels(24, 255, 0, 0) & _Pixels(8, 0, 0, 255) into tPixels
   set the imageData of image "rle" to tPixels
   TestAssert "the pixels are kept as set", the imageData of image "rle" is tPixels
   delete image "rle"
   set the paintCompression to tCompression
end TestRLEImageEndingInALoneByteKeepsItsPixels

-- A PNG of 6 by 3 pixels with a palette of four colours: a clear one, one that is partly
-- clear, and two opaque ones. No pixel has the colour of the one before it.
constant kPartlyClear = "iVBORw0KGgoAAAANSUhEUgAAAAYAAAADAgMAAADNb5ZoAAAADFBMVEX/AAAAAP8A/wD///9bHO1dAAAAAnRSTlMAgJsrThgAAAAUSURBVHgBAQkA9v8AG2AAbNAAsSAKXwKJ0sMACQAAAABJRU5ErkJggg=="
constant kItsAlpha = "0,128,255,255,128,255,128,255,255,0,255,128,255,255,0,128,0,255"

private function _Alpha pImage
   local tByte, tAlpha
   repeat for each byte tByte in the alphaData of image pImage
      put byteToNum(tByte) & comma after tAlpha
   end repeat
   return char 1 to -2 of tAlpha
end _Alpha

-- The form "rle" can't hold pixels that are partly clear, so the image gets another one
on TestPartlyClearColoursOfAPaletteAreKept
   local tCompression, tPixels, tHow, tFolder
   put the paintCompression into tCompression
   create invisible stack "Partly clear"
   set the defaultStack to "Partly clear"
   repeat for each item tHow in "rle,none,png"
      set the paintCompression to tHow
      create image tHow
      set the text of image tHow to base64Decode(kPartlyClear)
      TestAssertIs "the alpha of the picture", _Alpha(tHow), kItsAlpha
      put the imageData of image tHow into tPixels
      set the imageData of image tHow to tPixels
      TestAssertIs tHow & ": the alpha is kept", _Alpha(tHow), kItsAlpha
      TestAssert tHow & ": and so are the pixels", the imageData of image tHow is tPixels
   end repeat
   set the paintCompression to tCompression

   put TestMakeFolder() into tFolder
   save stack "Partly clear" as tFolder & "/partly-clear.livecode"
   delete stack "Partly clear"
   set the defaultStack to tFolder & "/partly-clear.livecode"
   repeat for each item tHow in "rle,none,png"
      TestAssertIs tHow & ": the alpha is saved", _Alpha(tHow), kItsAlpha
   end repeat
   delete stack "Partly clear"
   TestRemoveFolder tFolder
end TestPartlyClearColoursOfAPaletteAreKept
