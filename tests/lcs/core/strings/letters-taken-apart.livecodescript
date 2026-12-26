script "CoreStringsLettersTakenApart"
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

-- Some characters are two for Unicode, or three: the Hebrew shin with its dot is a
-- shin and a dot, and there are such letters in Hindi and Tibetan, and such notes.
-- They are taken apart when texts are compared, so that it makes no difference which
-- of the two a text has. What is found is the whole character all the same: a script
-- never gets, or leaves behind, a part of one.

private function _Letters
   local tLetters

   -- Hebrew: shin with its dot
   put numToCodepoint(0xFB2A) into tLetters[1]["whole"]
   put numToCodepoint(0x5E9) into tLetters[1]["letter"]
   put numToCodepoint(0x5C1) into tLetters[1]["mark"]

   -- Hindi: qa
   put numToCodepoint(0x958) into tLetters[2]["whole"]
   put numToCodepoint(0x915) into tLetters[2]["letter"]
   put numToCodepoint(0x93C) into tLetters[2]["mark"]

   -- Music: a half note, which takes two places in a text (a surrogate pair)
   put numToCodepoint(0x1D15E) into tLetters[3]["whole"]
   put numToCodepoint(0x1D157) into tLetters[3]["letter"]
   put numToCodepoint(0x1D165) into tLetters[3]["mark"]

   return tLetters
end _Letters

private function _Codepoints pText
   local tPoint, tPoints
   repeat for each codepoint tPoint in pText
      put baseConvert(codepointToNum(tPoint), 10, 16) & space after tPoints
   end repeat
   return word 1 to -1 of tPoints
end _Codepoints

-- What is looked for, in each form that finds the letter
private function _Forms pLetter
   local tForms
   put pLetter["whole"] into tForms["the character"]
   put pLetter["letter"] & pLetter["mark"] into tForms["the letter and its mark"]
   put pLetter["letter"] into tForms["the letter"]
   return tForms
end _Forms

private function _Text pLetter
   return "x" & pLetter["whole"] & "y" & pLetter["whole"] & pLetter["whole"] & "z" & pLetter["whole"]
end _Text

private function _Replaced pText, pFind, pWith
   replace pFind with pWith in pText
   return _Codepoints(pText)
end _Replaced

on TestReplace
   local tLetter, tForms, tForm, tText
   repeat for each element tLetter in _Letters()
      put _Text(tLetter) into tText
      put _Forms(tLetter) into tForms
      repeat for each key tForm in tForms
         TestAssertIs tForm && _Codepoints(tLetter["whole"]), _Replaced(tText, tForms[tForm], "-"), _Codepoints("x-y--z-")
      end repeat
      TestAssertIs "with the character before it", _Replaced(tText, "y" & tLetter["letter"], "-"), _Codepoints("x" & tLetter["whole"] & "-" & tLetter["whole"] & "z" & tLetter["whole"])
      TestAssertIs "the mark is no character of its own", _Replaced(tText, tLetter["mark"], "-"), _Codepoints(tText)
      TestAssertIs "nor with the next character", _Replaced(tText, tLetter["mark"] & "z", "-"), _Codepoints(tText)
   end repeat
end TestReplace

on TestOffset
   local tLetter, tForms, tForm, tText
   repeat for each element tLetter in _Letters()
      put _Text(tLetter) into tText
      put _Forms(tLetter) into tForms
      repeat for each key tForm in tForms
         TestAssertIs "first" && tForm && _Codepoints(tLetter["whole"]), offset(tForms[tForm], tText), 2
         TestAssertIs "behind two characters", offset(tForms[tForm], tText, 2), 2
         TestAssertIs "behind three", offset(tForms[tForm], tText, 3), 1
         TestAssert "is in", tForms[tForm] is in tText
      end repeat
      TestAssertIs "with the character before it", offset("y" & tLetter["letter"], tText), 3
      TestAssertIs "the mark with the next character", offset(tLetter["mark"] & "z", tText), 0
   end repeat
end TestOffset

-- The place of a mark is that of its letter. It was that of the next character.
on TestOffsetOfAMark
   local tLetters, tIndex, tLetter, tText
   put _Letters() into tLetters
   repeat with tIndex = 1 to 2
      put tLetters[tIndex] into tLetter
      put _Text(tLetter) into tText
      TestAssertIs "the mark of" && _Codepoints(tLetter["whole"]), offset(tLetter["mark"], tText), 2
      TestAssertIs "behind two characters", offset(tLetter["mark"], tText, 2), 2
      TestAssertIs "behind three", offset(tLetter["mark"], tText, 3), 1
   end repeat
end TestOffsetOfAMark

on TestItems
   local tLetter, tForms, tForm, tText
   repeat for each element tLetter in _Letters()
      put _Text(tLetter) into tText
      put _Forms(tLetter) into tForms
      repeat for each key tForm in tForms
         set the itemDelimiter to tForms[tForm]
         TestAssertIs "the number of items, by" && tForm && _Codepoints(tLetter["whole"]), the number of items of tText, 4
         TestAssertIs "item 1", _Codepoints(item 1 of tText), _Codepoints("x")
         TestAssertIs "item 2", _Codepoints(item 2 of tText), _Codepoints("y")
         TestAssertIs "item 3", _Codepoints(item 3 of tText), empty
         TestAssertIs "the last item", _Codepoints(item -1 of tText), _Codepoints("z")
      end repeat
      set the itemDelimiter to tLetter["mark"]
      TestAssertIs "the number of items, by the mark", the number of items of tText, 1
      set the itemDelimiter to "y" & tLetter["letter"]
      TestAssertIs "item 2, by two characters", _Codepoints(item 2 of tText), _Codepoints(tLetter["whole"] & "z" & tLetter["whole"])
   end repeat
end TestItems

on TestSplit
   local tLetter, tForms, tForm, tArray
   repeat for each element tLetter in _Letters()
      put _Forms(tLetter) into tForms
      repeat for each key tForm in tForms
         put _Text(tLetter) into tArray
         split tArray by tForms[tForm]
         TestAssertIs "the number of elements, by" && tForm && _Codepoints(tLetter["whole"]), the number of elements of tArray, 4
         TestAssertIs "element 1", _Codepoints(tArray[1]), _Codepoints("x")
         TestAssertIs "element 2", _Codepoints(tArray[2]), _Codepoints("y")
         TestAssertIs "element 4", _Codepoints(tArray[4]), _Codepoints("z")
      end repeat
      put _Text(tLetter) into tArray
      split tArray by tLetter["mark"]
      TestAssertIs "the number of elements, by the mark", the number of elements of tArray, 1
   end repeat
end TestSplit

on TestFilter
   local tLetter, tForms, tForm, tText
   repeat for each element tLetter in _Letters()
      put _Forms(tLetter) into tForms
      put tLetter["mark"] into tForms["the mark"]
      repeat for each key tForm in tForms
         put _Text(tLetter) & return & "xyz" into tText
         filter lines of tText with "*" & tForms[tForm] & "*"
         TestAssertIs "with" && tForm && _Codepoints(tLetter["whole"]), _Codepoints(tText), _Codepoints(_Text(tLetter))
      end repeat
      put _Text(tLetter) & return & "xyz" into tText
      filter lines of tText with "*" & tLetter["mark"] & "z*"
      TestAssertIs "with the mark and the next character", _Codepoints(tText), _Codepoints(_Text(tLetter))
      filter lines of tText with "*y" & tLetter["mark"] & "*"
      TestAssertIs "with a mark that belongs to another letter", tText, empty
   end repeat
end TestFilter

on TestCompare
   local tLetter, tText, tTwo, tArray
   repeat for each element tLetter in _Letters()
      put _Text(tLetter) into tText
      put "x" & tLetter["letter"] & tLetter["mark"] into tTwo
      TestAssert "the letter and its mark are" && _Codepoints(tLetter["whole"]), tTwo is ("x" & tLetter["whole"])
      TestAssert "begins with it", tText begins with tTwo
      TestAssert "ends with it", tText ends with (tLetter["letter"] & tLetter["mark"])
      TestAssert "is not the letter alone", ("x" & tLetter["letter"]) is not ("x" & tLetter["whole"])
      TestAssert "does not end with the letter alone", not (tText ends with tLetter["letter"])

      put "found" into tArray[tTwo]
      TestAssertIs "a key with it", tArray["x" & tLetter["whole"]], "found"
      TestAssertIs "a key without its mark", tArray["x" & tLetter["letter"]], empty

      set the formSensitive to true
      TestAssert "is not, with the formSensitive", tTwo is not ("x" & tLetter["whole"])
      TestAssertIs "offset, with the formSensitive", offset(tLetter["letter"], tText), 0
      TestAssertIs "offset of the character, with the formSensitive", offset(tLetter["whole"], tText), 2
      set the formSensitive to false
   end repeat
end TestCompare

-- A letter with its mark was found where the text has the letter without it, so
-- "replace" changed letters that nobody had asked for
on TestTheLetterWithoutItsMark
   local tLetter, tForms, tForm, tText, tArray
   repeat for each element tLetter in _Letters()
      put _Forms(tLetter) into tForms
      delete variable tForms["the letter"]
      put "x" & tLetter["letter"] & "y" & tLetter["letter"] into tText
      repeat for each key tForm in tForms
         TestAssertIs "offset of" && tForm && _Codepoints(tLetter["whole"]), offset(tForms[tForm], tText), 0
         TestAssert "is not in", tForms[tForm] is not in tText
         TestAssert "does not begin with", not (char 2 to -1 of tText begins with tForms[tForm])
         TestAssert "does not end with", not (tText ends with tForms[tForm])
         TestAssertIs "replace", _Replaced(tText, tForms[tForm], "-"), _Codepoints(tText)
         set the itemDelimiter to tForms[tForm]
         TestAssertIs "items", the number of items of tText, 1
         put tText into tArray
         split tArray by tForms[tForm]
         TestAssertIs "split", the number of elements of tArray, 1
      end repeat
   end repeat
end TestTheLetterWithoutItsMark

-- Two accents in one character. As many of them as are before the "*" and behind it
-- are in the text, and more.
on TestFilterWithManyMarks
   local tMarks, tText, tPattern, tCount
   repeat for each item tCount in "9,10,11,40"
      put empty into tText
      put empty into tMarks
      repeat tCount times
         put numToCodepoint(0x344) after tText
      end repeat
      repeat 4 times
         put numToCodepoint(0x344) after tMarks
      end repeat
      put tMarks & "*" & tMarks into tPattern
      put tText into tMarks
      filter lines of tText with tPattern
      TestAssertIs "with" && tCount && "of them", _Codepoints(tText), _Codepoints(tMarks)
      filter lines of tText with tPattern & "?*a"
      TestAssertIs "with" && tCount && "of them, and an a", tText, empty
   end repeat
end TestFilterWithManyMarks
