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
in: a count, the bytes of binaryEncode or of a file. The
cast that made it was left open by C++, and the processor's answer came of
it. An Intel processor gives the smallest integer, the others the nearest
one, and scripts got either, so both stay (OXTRealToInteger in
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

-- (These do fit, since 2027: "the first 3000000000 chars" are all that there are on every
-- system. See tests/lcs/core/chunks/places-past-two-billion.livecodescript)
on TestPlacesInAText
   local tText
   put "hello there" into tText
   TestAssertIs "chars up to a far one", char 1 to 3000000000 of tText, tText
   TestAssertIs "words up to a far one", word 1 to 3000000000 of tText, tText
   TestAssertIs "bytes up to a far one", byte 1 to 3000000000 of tText, tText
   TestAssertIs "items up to one further still", item 1 to 1e300 of tText, tText
   TestAssertIs "chars from a far one before the first", char -3000000000 to -1 of tText, tText
   TestAssertIs "chars from one further still", char -1e300 to 3 of tText, "hel"
   TestAssertIs "a far char", char 3000000000 of tText, empty

   delete char 2 to 3000000000 of tText
   TestAssertIs "chars deleted up to a far one", tText, "h"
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

-- Which of the results in a line of the next two tests is this system's:
-- the first for an Intel processor, the third for an ARM one of a Mac or a
-- new phone, and the second for the others. (A small integer without a sign
-- is made of a larger one, which has a sign on all but these.)
private function _System
   if _Intel() then
      return 1
   else if the processor is "arm64" and the platform is not "Linux" then
      return 3
   else
      return 2
   end if
end _System

on TestBytesOfTooGreatNumbers
   local tLine, tResults
   put "c,200: c8,c8,c8" & return & \
         "C,300: 2c,2c,2c" & return & \
         "C,-1: ff,ff,ff" & return & \
         "C,3000000000: 00,ff,ff" & return & \
         "n,-1: ffff,ffff,ffff" & return & \
         "n,70000: 1170,1170,1170" & return & \
         "n,3000000000: 0000,ffff,ffff" & return & \
         "m,-1: ffff,0000,ffff" & return & \
         "m,70000: 1170,1170,1170" & return & \
         "m,3000000000: 0000,5e00,ffff" & return & \
         "N,3000000000: 80000000,7fffffff,7fffffff" & return & \
         "N,-3000000000: 80000000,80000000,80000000" & return & \
         "M,-1: ffffffff,00000000,00000000" & return & \
         "M,3000000000: b2d05e00,b2d05e00,b2d05e00" & return & \
         "M,10000000000: 540be400,ffffffff,ffffffff" & return & \
         "M,1e300: 00000000,ffffffff,ffffffff" into tResults
   set the caseSensitive to true
   repeat for each line tLine in tResults
      set the itemDelimiter to ":"
      TestAssertIs item 1 of tLine, _Hex(_Encoded(item 1 of tLine)), _ThisSystemsOne(word 2 of tLine)
   end repeat

   -- (These two are in the machine's own order)
   TestAssertIs "s", binaryEncode("s", 513), _InThisOrder(numToByte(2) & numToByte(1))
   TestAssertIs "S", binaryEncode("S", 513), _InThisOrder(numToByte(2) & numToByte(1))
   TestAssertIs "S,-1", _Hex(binaryEncode("S", -1)), _ThisSystemsOne("ffff,0000,ffff")
end TestBytesOfTooGreatNumbers

private function _Encoded pTypeAndNumber
   return binaryEncode(item 1 of pTypeAndNumber, item 2 of pTypeAndNumber)
end _Encoded

private function _ThisSystemsOne pResults
   return item _System() of pResults
end _ThisSystemsOne

-- (Every processor that the engine runs on has the last byte first)
private function _InThisOrder pBytes
   return byte 2 of pBytes & byte 1 of pBytes
end _InThisOrder

on TestTooGreatNumbersInAFile
   local tFolder, tFile, tLine, tResults, tType, tNumber, tShould
   put TestMakeFolder() into tFolder
   put tFolder & "/numbers" into tFile
   put "int1 200 c8,c8,c8" & return & \
         "int1 70000 70,70,70" & return & \
         "uint1 300 2c,2c,2c" & return & \
         "uint1 70000 70,70,70" & return & \
         "uint1 -1 ff,00,ff" & return & \
         "int2 40000 9c40,9c40,9c40" & return & \
         "int2 3000000000 0000,ffff,ffff" & return & \
         "uint2 70000 1170,1170,1170" & return & \
         "uint2 -1 ffff,0000,ffff" & return & \
         "uint2 3000000000 0000,5e00,ffff" & return & \
         "int4 3000000000 80000000,7fffffff,7fffffff" & return & \
         "uint4 -1 ffffffff,00000000,00000000" & return & \
         "uint4 10000000000 540be400,ffffffff,ffffffff" into tResults
   repeat for each line tLine in tResults
      put word 1 of tLine into tType
      put word 2 of tLine into tNumber
      put _ThisSystemsOne(word 3 of tLine) into tShould
      if the platform is "Linux" and the processor is "x86" then
         -- (32-bit Linux uses a part of the processor that knows integers of
         -- two bytes, too, and gives the smallest of them)
         if tType is "int2" then
            put "8000" into tShould
         else if tType is among the items of "int1,uint1" and tNumber is 70000 then
            put "00" into tShould
         end if
      end if

      open file tFile for binary write
      switch tType
         case "int1"
            write tNumber to file tFile as int1
            break
         case "uint1"
            write tNumber to file tFile as uint1
            break
         case "int2"
            write tNumber to file tFile as int2
            break
         case "uint2"
            write tNumber to file tFile as uint2
            break
         case "int4"
            write tNumber to file tFile as int4
            break
         case "uint4"
            write tNumber to file tFile as uint4
            break
      end switch
      close file tFile
      TestAssertIs tType & "," & tNumber, _Hex(url ("binfile:" & tFile)), tShould
   end repeat
   TestRemoveFolder tFolder
end TestTooGreatNumbersInAFile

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
