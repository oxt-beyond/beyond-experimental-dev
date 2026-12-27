script "CoreFieldFormattedText"
/*
Copyright (C) 2026 OXT-Beyond contributors.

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

-- The formattedText and the formattedStyledText of a part of a field, for
-- every part there is. A part that begins where a line's text ends (its first
-- character is the return) made the engine look for the line that goes on
-- behind it, round and round (LiveCode's too).

private command __MakeField
   create stack "FormattedText"
   set the defaultStack to "FormattedText"
   create field "Text"
   set the rect of field "Text" to 0, 0, 300, 200
   set the text of field "Text" to "one two" & return & "a b" & return & return & "end" & tab & "x"
end __MakeField

on TestTeardown
   if there is a stack "FormattedText" then
      delete stack "FormattedText"
   end if
end TestTeardown

-- Each part of the field
private command __EachPart pWhat
   local tText, tLength, i, j, tPart, tGot, tWrong, tCount
   put the text of field "Text" into tText
   put the length of tText into tLength
   repeat with i = 1 to tLength + 1
      repeat with j = i - 1 to tLength
         put char i to j of tText into tPart
         if j < i then
            put empty into tPart
         end if
         put __TextOf(i, j) into tGot
         add 1 to tCount
         if tGot is not tPart then
            put i && "to" && j & ": [" & tGot & "]" & return after tWrong
         end if
      end repeat
   end repeat
   TestDiagnostic line 1 to 5 of tWrong
   TestAssert "each part has its text," && pWhat, tWrong is empty
   TestAssert "of the" && tCount && "parts," && pWhat, tCount is (tLength + 1) * (tLength + 2) / 2
end __EachPart

-- The formattedText has a return more where a line is broken, which is behind
-- a space or a tab. It is left out here. (No line of the field ends in one.)
private function __TextOf pFrom, pTo
   local tGot
   put the formattedText of char pFrom to pTo of field "Text" into tGot
   if the dontWrap of field "Text" then
      return tGot
   end if
   replace space & return with space in tGot
   replace tab & return with tab in tGot
   return tGot
end __TextOf

on TestFormattedTextOfEachPart
   __MakeField
   set the dontWrap of field "Text" to true
   __EachPart "in lines that are not broken"
end TestFormattedTextOfEachPart

on TestFormattedTextOfEachPartOfBrokenLines
   __MakeField
   set the dontWrap of field "Text" to false
   set the width of field "Text" to the formattedWidth of word 1 of field "Text" + 20
   TestAssert "a line is broken", the number of lines of the formattedText of field "Text" > 4
   __EachPart "in lines that are broken"
end TestFormattedTextOfEachPartOfBrokenLines

on TestFormattedTextFromTheEndOfALine
   __MakeField
   TestAssert "the return and two characters", \
         the formattedText of char 8 to 10 of field "Text" is return & "a "
   TestAssert "the return", the formattedText of char 8 of field "Text" is return
   TestAssert "a chunk that is not there", the formattedText of word 40 of field "Text" is empty
   select char 8 to 10 of field "Text"
   TestAssert "the selection", the formattedText of the selection is return & "a "
end TestFormattedTextFromTheEndOfALine

-- A part of an item of a list has the item's mark, as in the htmlText. So
-- has the empty part behind its last character.
on TestFormattedTextAtTheEndOfAList
   local tMark
   __MakeField
   set the listStyle of line 4 of field "Text" to "disc"
   put the formattedText of char 15 to 16 of field "Text" into tMark
   TestAssert "a part of the item", char -3 to -1 of tMark is tab & "nd"
   delete char -2 to -1 of tMark
   TestAssert "it has a mark", the number of chars of tMark is 2
   TestAssert "behind its last character", the formattedText of char 19 of field "Text" is tMark
   TestAssert "a chunk that is not there", the formattedText of word 40 of field "Text" is tMark
end TestFormattedTextAtTheEndOfAList

on TestFormattedStyledTextFromTheEndOfALine
   local tStyled
   __MakeField
   put the formattedStyledText of char 8 to 10 of field "Text" into tStyled
   TestAssert "two paragraphs", the number of elements of tStyled is 2
   TestAssert "nothing of the first", tStyled[1]["runs"][1]["text"] is empty
   TestAssert "two characters of the second", tStyled[2]["runs"][1]["text"] is "a "
end TestFormattedStyledTextFromTheEndOfALine
