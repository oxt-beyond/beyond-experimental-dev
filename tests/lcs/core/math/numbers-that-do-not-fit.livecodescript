script "CoreMathNumbersThatDoNotFit"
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

/*
What a number gives where the engine keeps an integer that it does not fit
in: a place in a text, a count, the bytes of binaryEncode. The cast that
made it was left open by C++, and the processor's answer came of it. An
Intel processor gives the smallest integer, the others the nearest one, and
scripts got either, so both stay (OXTRealToInteger in
libfoundation/include/foundation.h). The results here are those of
0.2.10.
*/

private function _Intel
   return the processor begins with "x86"
end _Intel

private command _TestIt pWhat, pActual, pOnIntel, pOnOthers
   if _Intel() then
      TestAssertIs pWhat, pActual, pOnIntel
   else
      TestAssertIs pWhat, pActual, pOnOthers
   end if
end _TestIt

private function _Hex pBytes
   local tHex
   get binaryDecode("H*", pBytes, tHex)
   return tHex
end _Hex

on TestPlacesInAText
   local tText
   put "hello there" into tText
   _TestIt "chars up to a far one", char 1 to 3000000000 of tText, empty, tText
   _TestIt "words up to a far one", word 1 to 3000000000 of tText, empty, tText
   _TestIt "bytes up to a far one", byte 1 to 3000000000 of tText, empty, tText
   _TestIt "items up to one further still", item 1 to 1e300 of tText, empty, tText
   TestAssertIs "chars from a far one before the first", char -3000000000 to -1 of tText, tText
   TestAssertIs "chars from one further still", char -1e300 to 3 of tText, "hel"
   TestAssertIs "a far char", char 3000000000 of tText, empty

   delete char 2 to 3000000000 of tText
   _TestIt "chars deleted up to a far one", tText, "hello there", "h"
end TestPlacesInAText

on TestCounts
   local tCount
   put 0 into tCount
   repeat 3000000000 times
      add 1 to tCount
      if tCount is 5 then exit repeat
   end repeat
   _TestIt "a loop of more times than an integer has", tCount, 0, 5

   put 0 into tCount
   repeat -3000000000 times
      add 1 to tCount
      if tCount is 5 then exit repeat
   end repeat
   TestAssertIs "a loop of less than no times", tCount, 0

   put 0 into tCount
   repeat with i = 2147483646 to 2147483650
      add 1 to tCount
   end repeat
   TestAssertIs "a loop past the end of the integers", tCount, 5
end TestCounts

on TestBytesOfTooGreatNumbers
   -- (The last bits of what fits in 32 of them, or 64 for an integer without a sign)
   TestAssertIs "S, less than none", _Hex(binaryEncode("m", -1)), "ffff"
   TestAssertIs "S, one more than there are", _Hex(binaryEncode("m", 65537)), "0001"
   TestAssertIs "n, less than none", _Hex(binaryEncode("n", -1)), "ffff"
   TestAssertIs "n, one more than there are", _Hex(binaryEncode("n", 65537)), "0001"
   TestAssertIs "S in this machine's order", binaryEncode("S", -1), numToByte(255) & numToByte(255)
   TestAssertIs "C, less than none", _Hex(binaryEncode("C", -1)), "ff"
   TestAssertIs "C, more than there are", _Hex(binaryEncode("C", 300)), "2c"
   TestAssertIs "c, more than there are", _Hex(binaryEncode("c", 200)), "c8"

   _TestIt "N, more than there are", _Hex(binaryEncode("N", 3000000000)), "80000000", "7fffffff"
   _TestIt "M, less than none", _Hex(binaryEncode("M", -1)), "ffffffff", "00000000"
   _TestIt "M, more than there are", _Hex(binaryEncode("M", 4294967297)), "00000001", "ffffffff"
end TestBytesOfTooGreatNumbers

on TestLongHexNumbers
   -- (Only the last 8 digits count, as a number with a sign)
   TestAssertIs "hex, nine digits", "0x1FFFFFFFF" + 0, -1
   TestAssertIs "hex, eight digits, the first above 7", "0xFFFFFFFF" + 0, -1
   TestAssertIs "hex, fifteen digits", "0x123456789ABCDEF" + 0, -1985229329
   TestAssertIs "hex, eight digits", "0x7FFFFFFF" + 0, 2147483647
end TestLongHexNumbers

on TestPlacesInAFile
   local tFolder, tFile, tSaid
   put TestMakeFolder() into tFolder
   put tFolder & "/some" into tFile
   put "0123456789" into url ("binfile:" & tFile)
   open file tFile for binary update
   read from file tFile at 1e300 for 3
   put it into tSaid["read at a far place"]
   seek to 4 in file tFile
   read from file tFile for 2
   put it into tSaid["read after it"]
   close file tFile
   TestAssertIs "nothing at a place that no file has", tSaid["read at a far place"], empty
   TestAssertIs "a place that it has", tSaid["read after it"], "45"
   TestAssertIs "the file", url ("binfile:" & tFile), "0123456789"
   TestRemoveFolder tFolder
end TestPlacesInAFile
