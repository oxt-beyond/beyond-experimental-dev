script "CoreStringsJoinedCharacters"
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

-- Characters that belong together: an emoji of several persons is one emoji for
-- each of them, with a joiner between two. An emoji takes two places in a text
-- (a surrogate pair), and when the joiner was behind it, only the first of the two
-- was taken for what had been found. The other stayed behind, as a character that
-- can't be shown.

private function _Man
   return numToCodepoint(0x1F468)
end _Man

private function _Joiner
   return numToCodepoint(0x200D)
end _Joiner

private function _Woman
   return numToCodepoint(0x1F469)
end _Woman

private function _Codepoints pText
   local tPoint, tPoints
   repeat for each codepoint tPoint in pText
      put baseConvert(codepointToNum(tPoint), 10, 16) & space after tPoints
   end repeat
   return word 1 to -1 of tPoints
end _Codepoints

on TestReplaceBeforeAJoiner
   local tText
   put _Man() & _Joiner() & _Woman() into tText
   replace _Man() with "x" in tText
   TestAssertIs "the man of a couple replaced", _Codepoints(tText), "78 200D 1F469"
   put _Man() & _Joiner() & _Woman() & _Man() into tText
   replace _Man() with empty in tText
   TestAssertIs "both men taken out", _Codepoints(tText), "200D 1F469"
end TestReplaceBeforeAJoiner

on TestSplitBeforeAJoiner
   local tText
   put "a" & _Man() & _Joiner() & "b" into tText
   split tText by _Man()
   TestAssertIs "the first element", _Codepoints(tText[1]), "61"
   TestAssertIs "the second element", _Codepoints(tText[2]), "200D 62"
   TestAssertIs "the number of elements", the number of elements of tText, 2
end TestSplitBeforeAJoiner

on TestItemsBeforeAJoiner
   local tText
   put "a" & _Man() & _Joiner() & _Woman() into tText
   set the itemDelimiter to _Man()
   TestAssertIs "item 1", _Codepoints(item 1 of tText), "61"
   TestAssertIs "item 2", _Codepoints(item 2 of tText), "200D 1F469"
   TestAssertIs "the number of items", the number of items of tText, 2
   delete item 1 of tText
   TestAssertIs "without item 1", _Codepoints(tText), "200D 1F469"
end TestItemsBeforeAJoiner

-- A letter with more than 256 marks wrote behind the end of the place where they
-- are put in order
on TestLetterWithManyMarks
   local tMarks, tText, tCount
   repeat for each item tCount in "255,256,257,300,1000"
      put empty into tMarks
      repeat tCount times
         put numToCodepoint(0x301) after tMarks
      end repeat
      put "xe" & tMarks & "z" into tText
      TestAssert "ends with" && tCount && "marks", tText ends with ("E" & tMarks & "Z")
      TestAssert "begins with" && tCount && "marks", tText begins with ("XE" & tMarks)
      TestAssert "contains" && tCount && "marks", tText contains ("E" & tMarks)
      TestAssert "is" && tCount && "marks", tText is ("XE" & tMarks & "Z")
      TestAssert "is not one mark more than" && tCount, tText is not ("XE" & tMarks & numToCodepoint(0x301) & "Z")
   end repeat
end TestLetterWithManyMarks

-- The first place where the text has the man is a part of the couple. "contains"
-- looked at no other one.
on TestContainsBehindAJoiner
   local tCouple, tMarked
   put _Man() & _Joiner() & _Woman() into tCouple
   TestAssert "the couple does not contain the man", not (tCouple contains _Man())
   TestAssert "the couple and a man do", (tCouple & "," & _Man()) contains _Man()
   TestAssert "is in", _Man() is in (tCouple & tCouple & _Man())
   TestAssert "two couples do not", _Man() is not in (tCouple & "," & tCouple)
   TestAssert "a man and the couple", (_Man() & "," & tCouple) contains _Man()

   -- (no such letter in Unicode, so these stay two characters when compared)
   put "q" & numToCodepoint(0x301) into tMarked
   TestAssert "a letter with an accent is not the letter", "q" is not in ("x" & tMarked & "x")
   TestAssert "the letter comes later", "q" is in ("x" & tMarked & "xq")
   TestAssert "the letter comes with another accent", "q" is not in ("x" & tMarked & "xq" & numToCodepoint(0x323))
   TestAssert "the accent alone is in neither", numToCodepoint(0x301) is not in ("x" & tMarked & "xq")
end TestContainsBehindAJoiner
