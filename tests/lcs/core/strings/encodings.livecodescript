script "CoreStringsEncodings"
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

-- The bytes that a text is in each Unicode encoding, from textEncode and in a
-- file that was opened for that encoding, and the text that comes back from
-- them. On Windows the bytes of UTF-16BE were all zeros, in LiveCode 9 too.

-- The encodings, each with the bytes of _Text() in it
constant kEncodings = "UTF-8:61 CE A9 F0 9F 98 80,UTF-16LE:61 00 A9 03 3D D8 00 DE,UTF-16BE:00 61 03 A9 D8 3D DE 00,UTF-32LE:61 00 00 00 A9 03 00 00 00 F6 01 00,UTF-32BE:00 00 00 61 00 00 03 A9 00 01 F6 00"

-- An "a", an omega and a smiling face, which UTF-16 has as two numbers
private function _Text
   return "a" & numToCodepoint(0x3A9) & numToCodepoint(0x1F600)
end _Text

private function _InHex pData
   local tHex
   repeat for each byte tByte in pData
      put format("%02X ", byteToNum(tByte)) after tHex
   end repeat
   return word 1 to -1 of tHex
end _InHex

on TestTextEncodeInEveryEncoding
   local tEncoding, tData
   set the itemDelimiter to ":"
   repeat for each line tEncoding in replaceText(kEncodings, comma, return)
      put textEncode(_Text(), item 1 of tEncoding) into tData
      TestAssertIs "textEncode," && item 1 of tEncoding, _InHex(tData), item 2 of tEncoding
      TestAssertIs "textDecode," && item 1 of tEncoding, textDecode(tData, item 1 of tEncoding), _Text()
   end repeat
   -- These have the bytes in the order of the computer: the low one first, on
   -- every one that the engine runs on
   TestAssert "UTF-16 is UTF-16LE", textEncode(_Text(), "UTF-16") is textEncode(_Text(), "UTF-16LE")
   TestAssert "UTF-32 is UTF-32LE", textEncode(_Text(), "UTF-32") is textEncode(_Text(), "UTF-32LE")
   TestAssertIs "native text in UTF-16BE", _InHex(textEncode("ab", "UTF-16BE")), "00 61 00 62"
   TestAssertIs "nothing in UTF-16BE", _InHex(textEncode(empty, "UTF-16BE")), empty
end TestTextEncodeInEveryEncoding

on TestWriteAndReadAFileInEveryEncoding
   TestSkipIfNot "write"

   local tEncoding, tName, tFolder, tFile, tHex, tText
   put TestMakeFolder() into tFolder
   set the itemDelimiter to ":"
   repeat for each line tEncoding in replaceText(kEncodings, comma, return)
      put item 1 of tEncoding into tName
      put tFolder & slash & tName & ".txt" into tFile
      open file tFile for tName text write
      write _Text() to file tFile
      close file tFile
      put _InHex(url ("binfile:" & tFile)) into tHex
      open file tFile for tName text read
      read from file tFile until eof
      put it into tText
      close file tFile
      TestAssertIs "write to a file for" && tName, tHex, item 2 of tEncoding
      TestAssertIs "read from a file for" && tName, tText, _Text()
   end repeat
   TestRemoveFolder tFolder
end TestWriteAndReadAFileInEveryEncoding
