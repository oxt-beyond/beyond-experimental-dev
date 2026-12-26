script "CoreStringsEmptyTextIsNotChanged"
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

-- There is one empty text for all variables that are empty. "repeat for each
-- trueWord", "repeat for each sentence", normalizeText and "sort international" look
-- at a text as Unicode, and when that was empty, the one for all was held as Unicode
-- from then on. Bytes that a script put behind an empty variable were a text then, and
-- no longer bytes.

on TestBytesBehindAnEmptyVariable
   local tKind, tPart, tEmpty, tLines, tBytes, tUnset, tArray
   repeat for each item tKind in "nothing,trueWord,sentence,normalizeText,sort"
      put empty into tEmpty
      switch tKind
         case "trueWord"
            repeat for each trueWord tPart in tEmpty
               TestAssert "no trueWord in an empty text", false
            end repeat
            break
         case "sentence"
            repeat for each sentence tPart in tEmpty
               TestAssert "no sentence in an empty text", false
            end repeat
            break
         case "normalizeText"
            TestAssert "an empty text stays empty", normalizeText(tEmpty, "NFD") is empty
            break
         case "sort"
            put "b" & return & return & "a" into tLines
            sort lines of tLines international
            TestAssert "sorted with an empty line", tLines is return & "a" & return & "b"
            break
      end switch

      put empty into tBytes
      put numToByte(200) after tBytes
      TestAssert "bytes after" && tKind, tBytes is strictly a binary string
      put numToByte(10) after tBytes
      TestAssert "and more of them", tBytes is strictly a binary string
      TestAssertIs "the number of bytes", the number of bytes of tBytes, 2

      delete variable tUnset
      put numToByte(200) before tUnset
      TestAssert "bytes in a new variable after" && tKind, tUnset is strictly a binary string

      put empty into tArray["bytes"]
      put numToByte(200) after tArray["bytes"]
      TestAssert "bytes in an element after" && tKind, tArray["bytes"] is strictly a binary string
   end repeat
end TestBytesBehindAnEmptyVariable
