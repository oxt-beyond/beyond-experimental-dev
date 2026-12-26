script "CoreFiltersBinaryEncodings"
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

-- binaryEncode and binaryDecode with "u" and "U", which take the name of an
-- encoding, and with counts that are larger than what there is.

-- True when this platform has the encoding: each of ISO-8859-1, CP1252 and
-- MacRoman is the own encoding of some platforms, and the others lack it.
private function _Has pEncoding
   local tHas
   try
      put textEncode("abc", pEncoding) is not empty into tHas
   catch tError
      put false into tHas
   end try
   return tHas
end _Has

command _Encode pTemplate
   get binaryEncode(pTemplate, "abc")
end _Encode

-- (the engine ended here where the platform lacks the encoding)
on TestBinaryEncodeEncodings
   local tEncoding, tCode, tLacking
   repeat for each item tEncoding in "ISO-8859-1,CP1252,MacRoman"
      repeat for each item tCode in "u,U"
         if _Has(tEncoding) then
            TestAssertIs tCode && tEncoding, \
                  binaryEncode(tCode & "{" & tEncoding & "}*", "abc"), "abc"
            TestAssertIs tCode && tEncoding && "cut short", \
                  binaryEncode(tCode & "{" & tEncoding & "}2", "abc"), "ab"
            TestAssertIs tCode && tEncoding && "padded", \
                  byte 1 to 3 of binaryEncode(tCode & "{" & tEncoding & "}5", "abc"), "abc"
         else
            add 1 to tLacking
            TestAssertThrow tCode && tEncoding && "is not here", "_Encode", \
                  the long id of me, "EE_BINARYE_BADFORMAT", tCode & "{" & tEncoding & "}*"
            TestAssertThrow tCode && tEncoding && "is not here to cut short", "_Encode", \
                  the long id of me, "EE_BINARYE_BADFORMAT", tCode & "{" & tEncoding & "}2"
            TestAssertThrow tCode && tEncoding && "is not here to pad", "_Encode", \
                  the long id of me, "EE_BINARYE_BADFORMAT", tCode & "{" & tEncoding & "}5"
         end if
      end repeat
   end repeat
   TestAssertIs "two of the three are not here", tLacking, 4
end TestBinaryEncodeEncodings

on TestBinaryDecodeEncodings
   local tEncoding, tCode, tText, tNext
   repeat for each item tEncoding in "ISO-8859-1,CP1252,MacRoman"
      repeat for each item tCode in "u,U"
         put "before" into tText
         put empty into tNext
         get binaryDecode(tCode & "{" & tEncoding & "}3a1", "abcd", tText, tNext)
         if _Has(tEncoding) then
            TestAssertIs tCode && tEncoding, it & comma & tText, "2,abc"
         else
            -- (with "U" the engine ended)
            TestAssertIs tCode && tEncoding && "is not here", it & comma & tText, "1,before"
         end if
         TestAssertIs "and what follows is read", tNext, "d"
      end repeat
   end repeat
end TestBinaryDecodeEncodings

-- (what followed the data in memory came along, or the engine ended)
on TestBinaryDecodeMoreThanThereIs
   local tCode, tCount, tText, tNext
   repeat for each item tCode in "u,U"
      repeat for each item tCount in "4,9,1000,99999999"
         put empty into tText
         get binaryDecode(tCode & tCount, "abc", tText)
         TestAssertIs tCode & tCount && "of three bytes", it & comma & tText, "1,abc"
      end repeat
   end repeat

   put "before" into tText
   get binaryDecode("a4", "abc", tText)
   TestAssertIs "a4 of three bytes is not there at all", it & comma & tText, "0,before"
   get binaryDecode("u2u9", "abc", tText, tNext)
   TestAssertIs "after a part of the data", it & comma & tText & comma & tNext, "2,ab,c"
   get binaryDecode("U{UTF-16}99", textEncode("abc  ", "UTF-16"), tText)
   TestAssertIs "U drops the spaces at the end", it & comma & tText, "1,abc"
end TestBinaryDecodeMoreThanThereIs

-- An "x" passes over a byte and leaves its variable as it is. It needs none
-- when it comes last, but the engine wrote past the end of its list of results
-- at every "x" that was after the last variable.
on TestBinaryDecodePassesOverBytes
   local tCount, tTemplate, tText, tNext, tIndex
   put "before" into tNext
   get binaryDecode("a1x2a1", "abcdef", tText, tNext, tIndex)
   TestAssertIs "between letters", tText & comma & tNext & comma & tIndex, "a,before,d"

   repeat for each item tCount in "1,2,10,100,1000"
      put "a1" into tTemplate
      repeat tCount
         put "x" after tTemplate
      end repeat
      repeat with tIndex = 1 to 20
         put empty into tText
         get binaryDecode(tTemplate, "a" & format("%1000s", "b"), tText)
         if tText is not "a" then
            exit repeat
         end if
      end repeat
      TestAssertIs "a letter and" && tCount && "bytes passed over", tText, "a"
   end repeat
end TestBinaryDecodePassesOverBytes
