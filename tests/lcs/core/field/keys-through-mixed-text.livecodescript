script "CoreFieldKeysThroughMixedText"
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

-- The keys that go to the right and to the left, by chars and by words, through a
-- field's text that has letters of both directions, as Hebrew beside English. When the
-- cursorMovement is visual each press takes the insertion point to what is seen beside
-- it. It did not get out of the Hebrew into the English behind it: the last piece of a
-- line was never looked for, so it went round inside the Hebrew for ever, and from the
-- edge of a line or of a cell back into it. Text of one direction had such faults as well,
-- where it has styles. (LiveCode 9.6.3 has all of these.) The keys to the ends of a
-- sentence are here too: they went to the ends of the paragraph.
--
-- In the texts below the capitals stand for letters of Hebrew, which go from right to
-- left, | for a tab, / for a line of its own (char 11) and ^ for a paragraph. The * is a
-- point under the letter before it and is one char with it. Each place is the number of
-- chars before it. "ab ABC cd" is seen as ab CBA cd.
--
-- The keys are those of Emacs: a script can type them, but not the arrows, and they are
-- the same moves of the engine. They are none on a Mac, which has such keys itself.

local sPlaces, sRate

on TestSetup
   TestSkipIf "platform", "MacOS"
   TestSkipIf "mobile"
   -- (with -ui the engine has no fonts)
   if the platform is "Linux" then TestSkipIfNot "ui"

   put the typingRate into sRate
   set the typingRate to 0
   set the emacsKeyBindings to true
   create stack "Keys"
   set the defaultStack to "Keys"
   set the rect of stack "Keys" to 60,80,660,380
   create field "Text"
   set the rect of field "Text" to 20,20,560,260
   set the textSize of field "Text" to 18
   set the tabStops of field "Text" to 120
end TestSetup

on TestTeardown
   set the emacsKeyBindings to false
   if sRate is not empty then set the typingRate to sRate
end TestTeardown

private function _Text pCase
   local tText, tChar
   repeat for each char tChar in pCase
      if charToNum(tChar) >= charToNum("A") and charToNum(tChar) <= charToNum("H") then
         put numToCodepoint(0x05D0 + charToNum(tChar) - charToNum("A")) after tText
      else
         put tChar after tText
      end if
   end repeat
   replace "*" with numToCodepoint(0x05B4) in tText
   replace "|" with tab in tText
   replace "/" with numToChar(11) in tText
   replace "^" with return in tText
   return tText
end _Text

private command _SetText pCase, pDirection, pMovement
   set the defaultStack to "Keys"
   set the textDirection of field "Text" to pDirection
   set the cursorMovement of field "Text" to pMovement
   set the text of field "Text" to _Text(pCase)
   focus on field "Text"
   select before field "Text"
end _SetText

private function _Place
   return word 4 of the selectedChunk, the selectedLoc
end _Place

-- Presses the key until the insertion point stays where it is, and returns the places
-- where it was. sPlaces gets these with what the selectedLoc was at each
private function _Press pKey, pByWords
   local tPlaces, tBefore, tAt
   put empty into sPlaces
   put _Place() into tBefore
   repeat 3 * (1 + the number of chars of field "Text") times
      if pByWords then
         type pKey with controlKey, optionKey
      else
         type pKey with controlKey
      end if
      put _Place() into tAt
      if tAt is tBefore then return word 1 to -1 of tPlaces
      put tAt into tBefore
      put item 1 of tAt & space after tPlaces
      put tAt & return after sPlaces
   end repeat
   return "it goes round:" && tPlaces
end _Press

-- No press leaves the insertion point where it was seen
private command _TestEachIsSeen pName
   local tBefore, tLine
   repeat for each line tLine in sPlaces
      if item 2 to 3 of tLine is tBefore then
         TestDiagnostic sPlaces
         TestAssert pName & ", each press is seen", false
         exit repeat
      end if
      put item 2 to 3 of tLine into tBefore
   end repeat
end _TestEachIsSeen

private command _TestCase pCase, pDirection, pRight, pLeft, pByWords
   local tName, tLast, tLine
   put quote & pCase & quote && pDirection into tName
   if pByWords then put " by words" after tName

   _SetText pCase, pDirection, "visual"
   get _Press("b", pByWords)
   TestAssertIs tName & ", to the right", _Press("f", pByWords), pRight
   _TestEachIsSeen tName & ", to the right"
   if "/" is not in pCase and "^" is not in pCase then
      put 0 into tLast
      repeat for each line tLine in sPlaces
         if item 2 of tLine <= tLast then
            TestDiagnostic sPlaces
            TestAssert tName & ", each press goes to the right", false
            exit repeat
         end if
         put item 2 of tLine into tLast
      end repeat
   end if
   TestAssertIs tName & ", to the left", _Press("b", pByWords), pLeft
   _TestEachIsSeen tName & ", to the left"
end _TestCase

on TestKeysInALineOfBothDirections
   _TestCase "abc", "auto", "1 2 3", "2 1 0"
   _TestCase "ABC", "auto", "2 1 0", "1 2 3"
   _TestCase "ab ABC cd", "auto", "1 2 3 5 4 3 7 8 9", "8 7 6 4 5 6 2 1 0"
   _TestCase "ABC ab DEF", "auto", "9 8 7 6 5 6 3 2 1 0", "1 2 3 4 5 4 7 8 9 10"
   _TestCase "ab ABC", "auto", "1 2 3 5 4 3", "4 5 6 2 1 0"
   _TestCase "ABC ab", "auto", "5 6 3 2 1 0", "1 2 3 4 5 4"
   _TestCase "ABC ab", "ltr", "2 1 0 4 5 6", "5 4 3 1 2 3"
   _TestCase "ab ABC cd", "rtl", "8 9 6 5 4 3 2 1 2", "1 0 3 4 5 6 7 8 7"
end TestKeysInALineOfBothDirections

-- Digits go from left to right among the letters that go the other way
on TestKeysThroughDigits
   _TestCase "ab ABC 12 DE cd", "auto", "1 2 3 11 10 9 8 9 6 5 4 3 13 14 15", \
         "14 13 12 4 5 6 7 8 7 10 11 12 2 1 0"
   _TestCase "ab ABC 12 cd", "auto", "1 2 3 8 9 6 5 4 3 10 11 12", \
         "11 10 9 4 5 6 7 8 7 2 1 0"
end TestKeysThroughDigits

-- A press goes over the tab between two cells, as it does in a text of one direction
on TestKeysThroughCells
   _TestCase "ab|cd|ef", "auto", "1 2 3 4 5 6 7 8", "7 6 5 4 3 2 1 0"
   _TestCase "ab|CD|ef", "auto", "1 2 5 4 3 6 7 8", "7 6 3 4 5 2 1 0"
   _TestCase "AB|cd|EF", "ltr", "1 0 3 4 5 8 7 6", "7 8 5 4 3 0 1 2"
   _TestCase "AB|cd|EF", "auto", "1 0 3 4 5 8 7 6", "7 8 5 4 3 0 1 2"
   _TestCase "ab|cd|ef", "rtl", "7 8 3 4 5 0 1 2", "1 0 5 4 3 8 7 6"
   _TestCase "AB|CD|EF", "rtl", "7 6 5 4 3 2 1 0", "1 2 3 4 5 6 7 8"
   _TestCase "AB||cd|", "ltr", "1 0 3 4 5 6 7", "6 5 4 3 0 1 2"
end TestKeysThroughCells

-- The end of a line is the start of the next: that is one place, and is seen in the next
on TestKeysFromLineToLine
   _TestCase "ab/cd", "auto", "1 2 3 4 5", "4 3 2 1 0"
   _TestCase "AB/CD", "auto", "4 3 2 1 0", "1 2 3 4 5"
   _TestCase "ab AB/cd", "auto", "1 2 3 4 3 6 7 8", "7 6 5 4 5 2 1 0"
   _TestCase "ab/AB cd", "ltr", "1 2 5 4 3 6 7 8", "7 6 5 4 5 2 1 0"
   _TestCase "AB ab/CD", "auto", "7 6 5 4 5 2 1 0", "1 2 3 4 3 6 7 8"
end TestKeysFromLineToLine

-- Between letters of Hebrew the line break, which has no width, is seen in the midst of its line, or at the start of
-- it. A press that went over nothing else did nothing that could be seen
on TestKeysAtALineBreakInHebrew
   _TestCase "ab AB/CD", "auto", "1 2 3 4 3 8 7 6", "7 8 3 4 5 2 1 0"
   _TestCase "ab AB12/CD", "auto", "1 2 3 6 7 4 3 10 9 8", "9 10 3 4 5 6 5 2 1 0"
   _TestCase "AB12/CD", "ltr", "3 4 1 0 7 6 5", "6 7 0 1 2 3 2"
   _TestCase "a^AB12/CD", "ltr", "1 6 5 6 3 2 9 8 7", "8 9 2 3 4 5 4 1 0"
   _TestCase "ab AB12/CD", "auto", "2 7 3 8", "10 5 5 0", true
end TestKeysAtALineBreakInHebrew

-- The same with the space that a line is broken at: it is seen in front of the number, where the line ends
on TestKeysAtABrokenLineThatEndsInANumber
   _SetText "AB12", "ltr", "visual"
   set the width of field "Text" to the formattedWidth of field "Text" + 12
   _SetText "a^AB12 CD", "ltr", "visual"
   TestAssertIs "each word has a line", the number of lines of the formattedText of field "Text", 3
   select after field "Text"
   get _Press("f")
   TestAssertIs "to the left", _Press("b"), "8 9 2 3 4 5 4 1 0"
   _TestEachIsSeen "to the left"
end TestKeysAtABrokenLineThatEndsInANumber

-- After a line break the insertion point is seen at the start of the line, also where the text goes the other way from
-- there. The keys went on from the far side of that text
on TestKeysFromTheStartOfALine
   local tCase
   repeat for each item tCase in "a/ABc ltr f 3,a/ABc ltr b 1,A/abC rtl b 3,A/abC rtl f 1"
      _SetText word 1 of tCase, word 2 of tCase, "visual"
      select after char 2 of field "Text"
      type word 3 of tCase with controlKey
      TestAssertIs tCase, item 1 of _Place(), word 4 of tCase
   end repeat
end TestKeysFromTheStartOfALine

-- Text of one direction has more than one piece as well when it has styles. The key to the
-- right went from the last but one of them to the next cell or line, and the key to the
-- left didn't get out of a cell with a tab behind it, or of the line behind a line break
on TestKeysThroughStyles
   local tCase, tForwards, tBack, i
   set the tabStops of field "Text" of stack "Keys" to 40
   repeat for each item tCase in "abcd/ef/,abcdefgh|ij|,abcdefghij|kl,abcd/"
      put empty into tForwards
      put empty into tBack
      repeat with i = 1 to the number of chars of tCase
         put i & space after tForwards
         put i - 1 & space before tBack
      end repeat
      _SetText tCase, "auto", "visual"
      set the textStyle of char 2 to 3 of field "Text" to "bold"
      TestAssertIs tCase & ", to the right", _Press("f"), word 1 to -1 of tForwards
      TestAssertIs tCase & ", to the left", _Press("b"), word 1 to -1 of tBack
   end repeat
end TestKeysThroughStyles

-- A letter and the point under it are one char, also when one of them has a style of its
-- own: they are two pieces then, with no place between them
on TestKeysThroughAPointWithAStyle
   local i
   repeat with i = 4 to 5
      _SetText "ab A*BC cd", "auto", "visual"
      set the textStyle of codepoint i of field "Text" to "bold"
      TestAssertIs "codepoint" && i && "is bold, to the right", _Press("f"), "1 2 3 5 4 3 7 8 9"
      TestAssertIs "codepoint" && i && "is bold, to the left", _Press("b"), "8 7 6 4 5 6 2 1 0"
   end repeat
end TestKeysThroughAPointWithAStyle

-- A space without a width is seen at one point with what stands before it. The key to the
-- left stayed behind one at the end of the text
on TestKeysFromBehindASpaceWithoutAWidth
   local tMovement
   repeat for each item tMovement in "visual,logical"
      _SetText "ab", "auto", tMovement
      set the text of field "Text" to "ab" & numToCodepoint(0x200B)
      select after field "Text"
      TestAssertIs tMovement & ", to the left", _Press("b"), "2 1 0"
   end repeat
end TestKeysFromBehindASpaceWithoutAWidth

-- Where a paragraph ends the next one in the direction of the text comes
on TestKeysFromParagraphToParagraph
   _TestCase "ab AB^cd", "auto", "1 2 3 4 3 6 7 8", "7 6 3 4 5 2 1 0"
   _TestCase "AB ab^CD", "auto", "7 6 3 4 5 2 1 0", "1 2 3 4 3 6 7 8"
end TestKeysFromParagraphToParagraph

on TestKeysByWords
   _TestCase "ab cd ef", "auto", "2 5 8", "6 3 0", true
   _TestCase "AB CD EF", "auto", "6 3 0", "2 5 8", true
   _TestCase "ab AB CD ef", "auto", "2 6 3 11", "9 5 8 0", true
   _TestCase "aa AA bb BB cc", "auto", "2 3 8 9 14", "12 11 6 5 0", true
   _TestCase "AB ab cd EF", "auto", "9 5 8 0", "2 6 3 11", true
   _TestCase "ab|CD|ef", "auto", "2 3 8", "6 5 0", true
end TestKeysByWords

-- A word of one letter is a word too, and so is what is left of one before its last letter and behind its first. The
-- keys went on over the word beside it, and the keys that delete took that too
on TestKeysByShortWords
   local tMovement
   repeat for each item tMovement in "visual,logical"
      _SetText "I am a b 2 cd", "auto", tMovement
      TestAssertIs tMovement & ", to the right", _Press("f", true), "1 4 6 8 10 13"
      TestAssertIs tMovement & ", to the left", _Press("b", true), "11 9 7 5 2 0"
   end repeat
   _TestCase "ab A B cd", "auto", "2 5 3 9", "7 4 6 0", true

   _SetText "ab cd ef", "auto", "logical"
   select after char 4 of field "Text"
   type "f" with controlKey, optionKey
   TestAssertIs "from before the last letter", _Place() contains "5,", true
   select after char 4 of field "Text"
   type "b" with controlKey, optionKey
   TestAssertIs "from behind the first letter", _Place() contains "3,", true
end TestKeysByShortWords

-- (the keys are the one that deletes backwards, and the one that deletes forwards)
on TestDeleteByShortWords
   local tCase
   repeat for each item tCase in "say a>say ,say a b>say a ,a>,say h>say "
      set the itemDelimiter to ">"
      _SetText item 1 of tCase, "auto", "logical"
      select after field "Text"
      type "h" with controlKey, optionKey
      TestAssertIs quote & item 1 of tCase & quote && "backwards", the text of field "Text", item 2 of tCase
      set the itemDelimiter to comma
   end repeat
   repeat for each item tCase in "a word> word,hi there>h there"
      set the itemDelimiter to ">"
      _SetText item 1 of tCase, "auto", "logical"
      if tCase begins with "hi" then select after char 1 of field "Text"
      type "d" with optionKey
      TestAssertIs quote & item 1 of tCase & quote && "forwards", the text of field "Text", item 2 of tCase
      set the itemDelimiter to comma
   end repeat
end TestDeleteByShortWords

-- A line that is broken between words: the space there is behind the end of the line
on TestKeysThroughBrokenLines
   local tWidth, tPlaces, tCase, i
   repeat for each item tCase in "AAA BBB CCC,aaa BBB CCC,AAA bbb ccc,aaa bbb ccc"
      _SetText tCase, "auto", "visual"
      set the dontWrap of field "Text" to true
      put 0 into tWidth
      repeat with i = 1 to 3
         _SetText word i of tCase, "auto", "visual"
         put max(tWidth, the formattedWidth of field "Text") into tWidth
      end repeat
      set the dontWrap of field "Text" to false
      set the width of field "Text" to tWidth + 4
      _SetText tCase, "auto", "visual"
      TestAssertIs tCase & ": each word has a line", the number of lines of the formattedText of field "Text", 3

      get _Press("b")
      put _Press("f") into tPlaces
      TestAssertIs tCase & ", to the right, a press for each char", the number of words of tPlaces, 11
      TestDiagnostic tPlaces
      put _Press("b") into tPlaces
      TestAssertIs tCase & ", and to the left", the number of words of tPlaces, 11
      TestDiagnostic tPlaces
   end repeat
end TestKeysThroughBrokenLines

-- At the edge of a line that is broken between words the style changes, which is no place more: the key goes on to the
-- paragraph above
on TestKeysFromABrokenLineWithAStyle
   local tPlaces
   _SetText "AAA", "ltr", "visual"
   set the width of field "Text" to the formattedWidth of field "Text" + 12
   _SetText "a^AAA BBB", "ltr", "visual"
   TestAssertIs "each word has a line", the number of lines of the formattedText of field "Text", 3
   set the textStyle of char 3 to 5 of field "Text" to "bold"
   select after field "Text"
   get _Press("f")
   put _Press("b") into tPlaces
   TestAssertIs "to the left, to the start", word -3 to -1 of tPlaces, "5 1 0"
   TestDiagnostic tPlaces
end TestKeysFromABrokenLineWithAStyle

-- In the order of the text, which is the cursorMovement of Windows
on TestKeysInTheOrderOfTheText
   local tCase, tForwards, tBack, i
   repeat for each item tCase in "ab ABC cd,ABC ab DEF,ab ABC 12 DE cd,AB|cd|EF"
      put empty into tForwards
      put empty into tBack
      repeat with i = 1 to the number of chars of tCase
         put i & space after tForwards
         put i - 1 & space before tBack
      end repeat
      _SetText tCase, "auto", "logical"
      TestAssertIs tCase & ", forwards", _Press("f"), word 1 to -1 of tForwards
      TestAssertIs tCase & ", back", _Press("b"), word 1 to -1 of tBack
   end repeat
end TestKeysInTheOrderOfTheText

-- What is typed comes to where the insertion point was taken
on TestTypingWhereTheKeysWent
   _SetText "ab ABC cd", "auto", "visual"
   repeat 6 times
      type "f" with controlKey
   end repeat
   type "x"
   TestAssertIs "at the start of the Hebrew, which is its right edge", the text of field "Text", _Text("ab xABC cd")

   _SetText "ab ABC cd", "auto", "visual"
   select after field "Text"
   repeat 6 times
      type "b" with controlKey
   end repeat
   type "x"
   TestAssertIs "at its end, which is its left edge", the text of field "Text", _Text("ab ABCx cd")
end TestTypingWhereTheKeysWent

private function _Sentence pKey
   type pKey with optionKey
   return word 4 of the selectedChunk
end _Sentence

on TestKeysToTheEndsOfSentences
   _SetText "One is. Two is? Three is" & "^" & "Four! Five...  Six", "auto", "visual"
   TestAssertIs "before the full stop", _Sentence("e"), 6
   TestAssertIs "and of the next sentence", _Sentence("e"), 14
   TestAssertIs "the last has none", _Sentence("e"), 24
   TestAssertIs "the next paragraph", _Sentence("e"), 29
   TestAssertIs "three of them", _Sentence("e"), 35
   TestAssertIs "the end", _Sentence("e"), 43
   TestAssertIs "the start of the sentence", _Sentence("a"), 40
   TestAssertIs "of the one before", _Sentence("a"), 31
   TestAssertIs "of the first of the paragraph", _Sentence("a"), 25
   TestAssertIs "of the paragraph before", _Sentence("a"), 16
   TestAssertIs "behind a full stop", _Sentence("a"), 8
   TestAssertIs "the start", _Sentence("a"), 0

   -- from the middle, and from before the last letter
   select after char 10 of field "Text"
   TestAssertIs "from the middle to the start", _Sentence("a"), 8
   select after char 10 of field "Text"
   TestAssertIs "from the middle to the end", _Sentence("e"), 14
   select after char 13 of field "Text"
   TestAssertIs "from before the last letter", _Sentence("e"), 14

   -- (a full stop in a number or in a name is none of a sentence)
   _SetText "Pi is 3.14 here. See example.com now.", "auto", "visual"
   TestAssertIs "over the one in a number", _Sentence("e"), 15
   TestAssertIs "over the one in a name", _Sentence("e"), 36
   TestAssertIs "back over the name", _Sentence("a"), 17
   TestAssertIs "back over the number", _Sentence("a"), 0
end TestKeysToTheEndsOfSentences

-- From a selection the key to the right goes to the end of it that is seen on the right. It went to the one that is
-- the last in the text, which is on the left in Hebrew
private command _TestLeaving pCase, pDirection, pMovement, pFrom, pTo, pRight, pLeft
   local tName
   put quote & pCase & quote && pDirection && pMovement && "char" && pFrom && "to" && pTo into tName
   _SetText pCase, pDirection, pMovement
   select char pFrom to pTo of field "Text"
   type "f" with controlKey
   TestAssertIs tName & ", to the right", _Place() contains (pRight & comma), true
   TestDiagnostic _Place()
   select char pFrom to pTo of field "Text"
   type "b" with controlKey
   TestAssertIs tName & ", to the left", _Place() contains (pLeft & comma), true
   TestDiagnostic _Place()
end _TestLeaving

on TestKeysOutOfASelection
   _TestLeaving "abcd", "auto", "visual", 2, 3, 3, 1
   _TestLeaving "ABCD", "auto", "visual", 2, 3, 1, 3
   _TestLeaving "ABCD", "auto", "logical", 2, 3, 3, 1
   _TestLeaving "ab ABCD cd", "auto", "visual", 5, 6, 4, 6
   _TestLeaving "ab ABC cd", "auto", "visual", 2, 5, 5, 1
   _TestLeaving "ab ABC cd", "auto", "visual", 4, 6, 6, 3
   _TestLeaving "ABC ab DEF", "auto", "visual", 3, 8, 2, 8
   _TestLeaving "AB^CD", "auto", "visual", 2, 4, 1, 4
   _TestLeaving "ab^cd", "auto", "visual", 2, 4, 4, 1
   _TestLeaving "ab|cd|ef", "rtl", "visual", 2, 4, 1, 4
end TestKeysOutOfASelection
