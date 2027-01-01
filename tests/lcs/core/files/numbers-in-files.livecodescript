script "CoreFilesNumbersInFiles"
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

-- Numbers of every size, written to a file and read from it: "read from file ... for
-- 3 int2" gives the numbers with commas between them, and "write ... to file ... by
-- int2" writes one. binaryEncode makes what is read and what is compared.
--
-- int1 to int4, uInt1 and uInt2, real4 and real8 are read as this computer keeps them.
-- What is written as int2, int4 or int8 has its highest byte first, as in a stack's file.

local sFolder, sFile

on TestSetup
   TestSkipIfNot "write"
   put TestMakeFolder() into sFolder
   put sFolder & "/numbers.bin" into sFile
end TestSetup

on TestTeardown
   close file sFile
   TestRemoveFolder sFolder
end TestTeardown

-- pCount numbers of the kind pUnit from a file with the bytes pData
private function _Read pData, pCount, pUnit
   local tSaid
   put pData into url ("binfile:" & sFile)
   open file sFile for binary read
   do "read from file sFile for pCount" && pUnit
   put the result into tSaid
   if tSaid is not empty then put "(" & tSaid & ") " into tSaid
   put tSaid & it into tSaid
   close file sFile
   return tSaid
end _Read

on TestReadNumbers
   TestAssertIs "int1", _Read(binaryEncode("ccc", 65, 0, -128), 3, "int1"), "65,0,-128"
   TestAssertIs "int1s", _Read(binaryEncode("ccc", 65, 0, -128), 2, "int1s"), "65,0"
   TestAssertIs "uInt1", _Read(binaryEncode("CCC", 65, 0, 255), 3, "uInt1"), "65,0,255"
   TestAssertIs "int2", _Read(binaryEncode("sss", 1000, 0, -32768), 3, "int2"), "1000,0,-32768"
   TestAssertIs "uInt2", _Read(binaryEncode("SSS", 1000, 0, 65535), 3, "uInt2s"), "1000,0,65535"
   TestAssertIs "int4", _Read(binaryEncode("iii", 100000, 0, -2147483648), 3, "int4s"), "100000,0,-2147483648"
   TestAssertIs "uInt4", _Read(binaryEncode("III", 100000, 0, 2147483647), 3, "uInt4"), "100000,0,2147483647"
   TestAssertIs "real4", _Read(binaryEncode("fff", 1.5, 0, -0.25), 3, "real4"), "1.500000,0.000000,-0.250000"
   TestAssertIs "real8", _Read(binaryEncode("ddd", 1.5, 1000000000000, -0.125), 3, "real8s"), "1.500000,1000000000000.000000,-0.125000"
   TestAssertIs "one number", _Read(binaryEncode("i", 7), 1, "int4"), "7"
   -- the largest numbers, which are long as text
   TestAssertIs "the largest real4", char 1 to 6 of _Read(numToByte(255) & numToByte(255) & numToByte(127) & numToByte(127), 1, "real4"), "340282"
   TestAssertIs "how long the largest real8 is", the number of chars of _Read(binaryEncode("d", 1.0e308), 1, "real8"), 316
end TestReadNumbers

-- Where the file is over: what is there, with "eof" in the result
on TestReadMoreThanThereIs
   local tRead
   put _Read(binaryEncode("CC", 65, 66), 3, "uInt1") into tRead
   TestAssertIs "the result", word 1 of tRead, "(eof)"
   delete word 1 of tRead
   TestAssertIs "the numbers that were there", word 1 of item 1 to 2 of tRead, "65,66"
end TestReadMoreThanThereIs

-- In a file opened for text, only one whose encoding is the computer's own has numbers
on TestNumbersInATextFile
   put "AB" into url ("binfile:" & sFile)
   open file sFile for text read
   read from file sFile for 2 uInt1
   TestAssertIs "text of the computer's own encoding", it, "65,66"
   close file sFile
   open file sFile for "UTF-16" text read
   read from file sFile for 2 uInt1
   TestAssertIs "text in UTF-16: the result", the result, "error reading file"
   close file sFile
end TestNumbersInATextFile

-- The bytes that "write pNumber to file ... by pUnit" writes
private function _Written pNumber, pUnit
   local tByte, tBytes, e
   open file sFile for binary write
   try
      do "write pNumber to file sFile by" && pUnit
      if the result is not empty then put "(" & the result & ")" into tBytes
   catch e
      put "(" & item 1 of e & ")" into tBytes
   end try
   close file sFile
   repeat for each byte tByte in url ("binfile:" & sFile)
      put toLower(format("%02x", byteToNum(tByte))) after tBytes
   end repeat
   return tBytes
end _Written

private function _Hex pBytes
   local tHex
   get binaryDecode("H*", pBytes, tHex)
   return tHex
end _Hex

on TestWriteNumbers
   TestAssertIs "int1", _Written(65, "int1") & _Written(-2, "int1"), "41fe"
   TestAssertIs "uInt1", _Written(65, "uInt1") & _Written(254, "uInt1"), "41fe"
   TestAssertIs "int2", _Written(258, "int2") & _Written(-2, "int2"), "0102fffe"
   TestAssertIs "uInt2", _Written(258, "uInt2") & _Written(65534, "uInt2"), "0102fffe"
   TestAssertIs "int4", _Written(16909060, "int4") & _Written(-2, "int4"), "01020304fffffffe"
   TestAssertIs "uInt4", _Written(16909060, "uInt4") & _Written(4294967294, "uInt4"), "01020304fffffffe"
   TestAssertIs "int8", _Written(16909060, "int8") & _Written(-2, "int8"), "0000000001020304fffffffffffffffe"
   TestAssertIs "uInt8", _Written(16909060, "uInt8"), "0000000001020304"
   TestAssertIs "real4", _Written(-1.5, "real4"), _Hex(binaryEncode("f", -1.5))
   TestAssertIs "real8", _Written(-1.5, "real8"), _Hex(binaryEncode("d", -1.5))
   TestAssertIs "without a unit it is text", _Written(65, "char"), "3635"
   TestAssertIs "what is not a number", _Written("abc", "int2"), "(222)"
   TestAssertIs "nothing", _Written(empty, "int2"), empty
end TestWriteNumbers

-- What is written as a real number, or in one byte, can be read back
on TestWriteAndRead
   local tUnit, tNumber
   repeat for each item tUnit in "int1,uInt1,real4,real8"
      open file sFile for binary write
      repeat for each item tNumber in "1,100,7"
         do "write tNumber to file sFile by" && tUnit
      end repeat
      close file sFile
      open file sFile for binary read
      do "read from file sFile for 3" && tUnit
      TestAssertIs tUnit, item 1 of it + 0 & comma & item 2 of it + 0 & comma & item 3 of it + 0, "1,100,7"
      close file sFile
   end repeat
end TestWriteAndRead

-- A time to wait for, in every unit of time; the file has all of it, so nothing waits
on TestTimeToWaitFor
   local tUnit, tStart
   put "abcdef" & return & "ghi" into url ("binfile:" & sFile)
   put the milliseconds into tStart
   repeat for each item tUnit in "milliseconds,ticks,seconds"
      open file sFile for binary read
      do "read from file sFile for 2 uInt1 in 300" && tUnit
      TestAssertIs "numbers, in 300" && tUnit, it, "97,98"
      do "read from file sFile for 2 chars in 300" && tUnit
      TestAssertIs "bytes, in 300" && tUnit, it, "cd"
      do "read from file sFile until return in 300" && tUnit
      TestAssertIs "until return, in 300" && tUnit, it, "ef" & return
      close file sFile
      open file sFile for "UTF-8" text read
      do "read from file sFile for 2 chars in 300" && tUnit
      TestAssertIs "characters, in 300" && tUnit, it, "ab"
      do "read from file sFile until return in 300" && tUnit
      TestAssertIs "a line of text, in 300" && tUnit, it, "cdef" & return
      close file sFile
   end repeat
   -- (one that waited would take 5 seconds or more, or five of them 1.5)
   TestAssert "nothing waited", the milliseconds - tStart < 1400
end TestTimeToWaitFor
