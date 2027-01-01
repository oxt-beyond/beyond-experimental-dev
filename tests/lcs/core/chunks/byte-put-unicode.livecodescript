script "CoreChunksBytePutUnicode"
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

/*
Putting text into a byte of Unicode text. The bytes of text are its
native encoding, one byte to a char (a char the native encoding does not
have is one "?"), so byte N stands for char N, as reading it already
does. The new text used to go in at code unit N instead: after an emoji
(two code units) or a letter with a separate accent, it went in the wrong
place, and it could split an emoji in half (neville, openxtalk.org
p=27559). Native text, and binary data, are as they were.
*/

private function _Smile
   return numToCodepoint(0x1F600)
end _Smile

on TestPutIntoByteAfterAnEmoji
   local tText
   put _Smile() & "bc" into tText
   TestAssert "byte 2 of an emoji and bc is b, read", byte 2 of tText is "b"

   put "Q" into byte 2 of tText
   TestAssert "put into byte 2 replaces b", tText is (_Smile() & "Qc")

   put _Smile() & "bc" into tText
   put "QQ" into byte 2 to 3 of tText
   TestAssert "put into bytes 2 to 3 replaces bc", tText is (_Smile() & "QQ")

   put _Smile() & "bc" into tText
   put "Q" after byte 1 of tText
   TestAssert "put after byte 1 goes after the emoji", tText is (_Smile() & "Qbc")

   put _Smile() & "bc" into tText
   put "Q" before byte 3 of tText
   TestAssert "put before byte 3 goes before c", tText is (_Smile() & "bQc")

   put _Smile() & "bc" into tText
   put "Q" into byte 1 of tText
   TestAssert "put into byte 1 replaces the whole emoji", tText is "Qbc"
   TestAssert "and leaves no half of it", the number of codeunits of tText is 3
end TestPutIntoByteAfterAnEmoji

on TestPutIntoByteAfterAnAccent
   local tText
   put "e" & numToCodepoint(0x301) & "bc" into tText
   put "Q" into byte 2 of tText
   TestAssert "a letter and its accent are one byte", \
         tText is ("e" & numToCodepoint(0x301) & "Qc")
end TestPutIntoByteAfterAnAccent

on TestPutIntoByteKeepsTheRest
   local tText
   put _Smile() & "b" & _Smile() into tText
   put "Q" into byte 2 of tText
   TestAssert "the emoji on both sides stay", tText is (_Smile() & "Q" & _Smile())
   TestAssert "five code units", the number of codeunits of tText is 5
end TestPutIntoByteKeepsTheRest

on TestPutIntoByteOfNativeTextAsBefore
   local tText
   put "abc" into tText
   put "Q" into byte 2 of tText
   TestAssert "native text", tText is "aQc"

   put "caf" & numToCodepoint(0xE9) & "s" into tText
   put "Q" into byte 5 of tText
   TestAssert "native text with an accented letter", tText is ("caf" & numToCodepoint(0xE9) & "Q")

   local tData
   put numToByte(1) & numToByte(2) & numToByte(3) into tData
   put numToByte(9) into byte 2 of tData
   TestAssert "binary data", byteToNum(byte 2 of tData) is 9 and the number of bytes of tData is 3
end TestPutIntoByteOfNativeTextAsBefore

on TestDeleteByteOfUnicodeText
   local tText
   put _Smile() & "bc" into tText
   delete byte 2 of tText
   TestAssert "delete byte 2 deletes b", tText is (_Smile() & "c")

   put _Smile() & "bc" into tText
   delete byte 1 of tText
   TestAssert "delete byte 1 deletes the whole emoji", tText is "bc"
end TestDeleteByteOfUnicodeText

on TestPutBinaryDataIntoByteOfUnicodeText
   local tText
   put _Smile() & "bc" into tText
   put numToByte(81) into byte 2 of tText
   TestAssert "the emoji stays", char 1 of tText is _Smile()
   TestAssert "the byte goes in for b", byteToNum(byte 2 of tText) is 81 \
         and char 3 of tText is "c"
end TestPutBinaryDataIntoByteOfUnicodeText

local sKeyCalls

private function _Key
   add 1 to sKeyCalls
   return "k"
end _Key

on TestPutIntoByteAsksForTheKeyOnce
   -- The key of the element was asked for twice: once for the text, and once more
   -- for where the new one goes (same-place.livecodescript).
   local tA
   put "abc" into tA["k"]
   put 0 into sKeyCalls
   put "Q" into byte 2 of tA[_Key()]
   TestAssert "native: put into byte 2", tA["k"] is "aQc"
   TestAssert "native: the key once", sKeyCalls is 1

   put _Smile() & "bc" into tA["k"]
   put 0 into sKeyCalls
   put "Q" into byte 2 of tA[_Key()]
   TestAssert "unicode: put into byte 2", tA["k"] is (_Smile() & "Qc")
   TestAssert "unicode: the key once", sKeyCalls is 1
end TestPutIntoByteAsksForTheKeyOnce
