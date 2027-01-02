script "CoreStringsBinaryFormats"
/*
Copyright (C) 2027 OXT-Beyond contributors.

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
What binaryEncode and binaryDecode make of each letter of a format, with and without a count,
and of values that are too long, too short or wrong. _binary-formats.txt has the cases.
*/

private function _Cases pKind
   local tFile, tText, tLine, tKind, tCases
   set the itemDelimiter to "/"
   put the filename of me into tFile
   put "_binary-formats.txt" into item -1 of tFile
   put textDecode(url ("binfile:" & tFile), "UTF-8") into tText
   -- (git can have given the file the line ends of Windows)
   replace crlf with return in tText
   repeat for each line tLine in tText
      if tLine begins with "# encode:" then put "encode" into tKind
      if tLine begins with "# decode:" then put "decode" into tKind
      if tLine is empty or tLine begins with "#" or tKind is not pKind then next repeat
      -- (the engine knows this encoding where it is the system's own: on Linux, Android and the web,
      -- and it does not know Windows' there)
      if (tLine contains "{ISO-8859-1}" or tLine contains "{CP1252}") and the platform is among the items of "MacOS/Win32" then next repeat
      if tLine contains "85899345" and not (the processor begins with "x86") then next repeat
      -- (a Mac writes what is not a number without its sign)
      if the platform is "MacOS" then replace "= 1|-nan|" with "= 1|nan|" in tLine
      put tLine & return after tCases
   end repeat
   return tCases
end _Cases

private function _Hex pData
   local tHex
   get binaryDecode("H*", pData, tHex)
   return tHex
end _Hex

-- One assertion for all of them, as there are hundreds, and a diagnostic line for each that differs
private command _Check pName, pCount, pWrong
   TestAssert pName && "(" & pCount && "cases)", pCount > 300 and pWrong is empty
   if pWrong is not empty then TestDiagnostic pWrong
end _Check

on TestBinaryEncode
   local tLine, tAt, tCase, tExpected, tGot, tError, tCount, tWrong
   repeat for each line tLine in _Cases("encode")
      put offset(" = ", tLine) into tAt
      put char 1 to tAt - 1 of tLine into tCase
      put char tAt + 3 to -1 of tLine into tExpected
      replace "^" with quote in tCase
      try
         do "put binaryEncode(" & tCase & ") into tGot"
         put _Hex(tGot) into tGot
      catch tError
         put "error" && item 1 of line 1 of tError into tGot
      end try
      add 1 to tCount
      if tGot is not tExpected or the length of tGot is not the length of tExpected then
         put tCase & ": expected" && tExpected & ", got" && tGot & return after tWrong
      end if
   end repeat
   _Check "binaryEncode", tCount, tWrong
end TestBinaryEncode

on TestBinaryDecode
   local tLine, tAt, tCase, tExpected, tGot, tError, tCount, tWrong, tData, tFormat, tValues, tI
   set the caseSensitive to true
   repeat for each line tLine in _Cases("decode")
      put offset(" = ", tLine) into tAt
      put char 1 to tAt - 1 of tLine into tCase
      put char tAt + 3 to -1 of tLine into tExpected
      put binaryEncode("H*", word 1 of tCase) into tData
      put word 2 to -1 of tCase into tFormat
      replace "^" with empty in tFormat
      repeat with tI = 1 to 4
         put "-" into tValues[tI]
      end repeat
      try
         put binaryDecode(tFormat, tData, tValues[1], tValues[2], tValues[3], tValues[4]) into tGot
      catch tError
         put "error" && item 1 of line 1 of tError into tGot
      end try
      repeat with tI = 1 to 4
         put "|" & tValues[tI] after tGot
      end repeat
      replace numToCodepoint(0) with "\0" in tGot
      add 1 to tCount
      if tGot is not tExpected or the length of tGot is not the length of tExpected then
         put tCase & ": expected" && tExpected & ", got" && tGot & return after tWrong
      end if
   end repeat
   _Check "binaryDecode", tCount, tWrong
end TestBinaryDecode
