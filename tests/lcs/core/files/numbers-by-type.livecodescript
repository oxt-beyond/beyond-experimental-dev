script "CoreFilesNumbersByType"
/*
Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

-- Numbers that are written to and read from a file as so many bytes each, and the codeunits
-- of a text

local sFile

on TestSetup
   TestSkipIfNot "write"
   put TestMakeFolder() & "/numbers.bin" into sFile
end TestSetup

on TestTeardown
   close file sFile
   set the itemDelimiter to slash
   if sFile is not empty then
      TestRemoveFolder item 1 to -2 of sFile
   end if
end TestTeardown

private function Written pNumbers, pType
   local tHex
   open file sFile for binary write
   do "write pNumbers to file sFile by" && pType
   close file sFile
   get binaryDecode("H*", url ("binfile:" & sFile), tHex)
   return tHex
end Written

-- (A list of more than one was an error, and nothing was written.)
on TestWriteAList
   TestAssertIs "one", Written("258", "int2"), "0102"
   TestAssertIs "three", Written("1,2,-3", "int2"), "00010002fffd"
   TestAssertIs "with one byte each", Written("1,255,3", "uInt1"), "01ff03"
   TestAssertIs "with four", Written("1,-1,70000", "int4"), "00000001ffffffff00011170"
   TestAssertIs "with eight", Written("1,-1", "int8"), "0000000000000001ffffffffffffffff"
   TestAssertIs "with a comma behind the last", Written("7,8,", "int1"), "0708"
   TestAssertIs "none", Written(empty, "int2"), empty
   TestAssertThrow "what is no number", "WriteNoNumber", the long id of me, "EE_FUNCTION_NAN"
   TestAssertThrow "what is no number, behind one that is", "WriteNoNumberLast", the long id of me, "EE_FUNCTION_NAN"
end TestWriteAList

on WriteNoNumber
   get Written("one", "int2")
end WriteNoNumber

on WriteNoNumberLast
   get Written("1,two", "int2")
end WriteNoNumberLast

-- (Above 2147483647 they came out below zero.)
on TestReadLargeNumbers
   put binaryEncode("IIII", 0, 2147483647, 2147483648, 4294967295) into url ("binfile:" & sFile)
   open file sFile for binary read
   read from file sFile for 4 uInt4
   TestAssertIs "without a sign", it, "0,2147483647,2147483648,4294967295"
   read from file sFile at 1 for 4 int4
   TestAssertIs "with one", it, "0,2147483647,-2147483648,-1"
end TestReadLargeNumbers

on TestReadCodeunits
   local tEncoding, tText, tSmile
   put numToCodepoint(128512) into tSmile
   put "ab" & numToCodepoint(233) & tSmile & "z" into tText
   repeat for each item tEncoding in "UTF-8,UTF-16,UTF-32"
      put textEncode(tText, tEncoding) into url ("binfile:" & sFile)
      do "open file sFile for" && quote & tEncoding & quote && "text read"
      read from file sFile for 3 codeunits
      TestAssertIs tEncoding & ": three", it, "ab" & numToCodepoint(233)
      read from file sFile for 2 codeunits
      TestAssertIs tEncoding & ": the two of an emoji", it, tSmile
      read from file sFile for 9 codeunits
      TestAssertIs tEncoding & ": what is left", it, "z"
      close file sFile
   end repeat
end TestReadCodeunits
