script "CoreStringsUTF32"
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

-- textEncode and textDecode with UTF-32

private function _Hex pData
   local tHex
   get binaryDecode("H*", pData, tHex)
   return tHex
end _Hex

private function _Codepoints pText
   local tPoint, tPoints
   repeat for each codepoint tPoint in pText
      put codepointToNum(tPoint) & space after tPoints
   end repeat
   return word 1 to -1 of tPoints
end _Codepoints

on TestEncodeUTF32
   TestAssertIs "empty", the number of bytes of textEncode(empty, "UTF-32LE"), 0
   TestAssertIs "ASCII, little end first", _Hex(textEncode("ab", "UTF-32LE")), "6100000062000000"
   TestAssertIs "ASCII, big end first", _Hex(textEncode("ab", "UTF-32BE")), "0000006100000062"
   TestAssertIs "one accented letter", _Hex(textEncode(numToCodepoint(0xE9), "UTF-32LE")), "e9000000"
   TestAssertIs "Greek letter", _Hex(textEncode("a" & numToCodepoint(0x3C0), "UTF-32BE")), "00000061000003c0"
   TestAssertIs "emoji", _Hex(textEncode(numToCodepoint(0x1F600) & "a", "UTF-32BE")), "0001f60000000061"
end TestEncodeUTF32

-- Once something had looked for words in the empty text, making UTF-32 of it could
-- end the engine
on TestEncodeEmptyUTF32AfterLookingForWords
   local tWord
   repeat for each trueWord tWord in empty
      TestAssert "no word in empty", false
   end repeat
   repeat 200 times
      get textEncode(empty, "UTF-32")
   end repeat
   TestAssertIs "empty after looking for words", the number of bytes of it, 0
end TestEncodeEmptyUTF32AfterLookingForWords

on TestDecodeUTF32
   local tText
   TestAssertIs "empty", textDecode(empty, "UTF-32LE"), empty
   TestAssertIs "ASCII, little end first", textDecode(binaryEncode("H*", "6100000062000000"), "UTF-32LE"), "ab"
   TestAssertIs "ASCII, big end first", textDecode(binaryEncode("H*", "0000006100000062"), "UTF-32BE"), "ab"
   TestAssertIs "accented letter", _Codepoints(textDecode(binaryEncode("H*", "e9000000"), "UTF-32LE")), "233"
   TestAssertIs "emoji", _Codepoints(textDecode(binaryEncode("H*", "0001f60000000061"), "UTF-32BE")), "128512 97"
end TestDecodeUTF32

-- One to three bytes too many count as a character too. What they lack is zero;
-- it was whatever was behind them in memory.
on TestDecodeUTF32WithBytesMissing
   local tLength, tMade, tWrong
   repeat with tLength = 1 to 50
      -- (something else each time, for the memory behind it)
      put textEncode(random(1000000) & "xyz", "UTF-8") into tMade[tLength]
      if textDecode(binaryEncode("H*", "61"), "UTF-32LE") is not "a" or \
            textDecode(binaryEncode("H*", "6100000062"), "UTF-32LE") is not "ab" or \
            textDecode(binaryEncode("H*", "610000006200"), "UTF-32LE") is not "ab" or \
            textDecode(binaryEncode("H*", "61000000620000"), "UTF-32LE") is not "ab" then
         add 1 to tWrong
      end if
   end repeat
   TestAssertIs "how often it was something else", tWrong, empty
   TestAssertIs "two of four, big end first", _Codepoints(textDecode(binaryEncode("H*", "00000061" & "0001"), "UTF-32BE")), "97 65536"
end TestDecodeUTF32WithBytesMissing

on TestThereAndBackInUTF32
   local tText, tEncoding
   put "a" & numToCodepoint(0xE9) & numToCodepoint(0x3C0) & numToCodepoint(0x1F600) & numToChar(13) & numToChar(10) & "z" into tText
   repeat for each item tEncoding in "UTF-32,UTF-32LE,UTF-32BE,UTF-16,UTF-8"
      TestAssert tEncoding && "and back", textDecode(textEncode(tText, tEncoding), tEncoding) is tText
      TestAssert tEncoding && "and back, native", textDecode(textEncode("abc", tEncoding), tEncoding) is "abc"
   end repeat
end TestThereAndBackInUTF32
