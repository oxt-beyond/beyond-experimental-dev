script "CoreFieldStyledTextBlocks"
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

-- An array for the styledText with paragraphs or runs that have no text: a
-- script builds one from what it has, and one that it has nothing for gets
-- no "text". The engine ended at the first such block that also had neither a
-- style nor metadata.

private command _MakeField
   create stack "StyledTextBlocks"
   set the defaultStack to "StyledTextBlocks"
   create field "styled"
   set the text of field "styled" to "one" & return & "two"
end _MakeField

on TestTearDown
   if there is a stack "StyledTextBlocks" then
      delete stack "StyledTextBlocks"
   end if
end TestTearDown

on TestStyledTextParagraphsWithoutText
   local tArray
   _MakeField
   put "a note" into tArray[1]["comment"]
   set the styledText of field "styled" to tArray
   TestAssertIs "one paragraph without text", the text of field "styled", empty

   put "first" into tArray[2]["text"]
   put "a note" into tArray[3]["comment"]
   put "second" into tArray[4]["runs"][1]["text"]
   set the styledText of field "styled" to tArray
   TestAssertIs "they are passed over", the text of field "styled", "first" & return & "second"

   set the text of field "styled" to "one" & return & "two"
   delete variable tArray
   put "a note" into tArray[1]["comment"]
   set the styledText of line 1 of field "styled" to tArray
   TestAssertIs "as the styledText of a line", the text of field "styled", return & "two"
end TestStyledTextParagraphsWithoutText

on TestStyledTextRunsWithoutText
   local tArray
   _MakeField
   put "a note" into tArray[1]["runs"][1]["comment"]
   set the styledText of field "styled" to tArray
   TestAssertIs "one run without text", the text of field "styled", empty

   put "first" into tArray[1]["runs"][2]["text"]
   put "bold" into tArray[1]["runs"][2]["style"]["textStyle"]
   put "a note" into tArray[1]["runs"][3]["comment"]
   put "second" into tArray[1]["runs"][4]["text"]
   set the styledText of field "styled" to tArray
   TestAssertIs "they are passed over", the text of field "styled", "firstsecond"
   TestAssertIs "and the runs around them keep their style", \
         the effective textStyle of char 1 to 5 of field "styled", "bold"
   TestAssertIs "each its own", the effective textStyle of char 6 to 11 of field "styled", "plain"
end TestStyledTextRunsWithoutText

-- (these had an answer before too)
on TestStyledTextStylesWithoutText
   local tArray
   _MakeField
   put "bold" into tArray[1]["style"]["textStyle"]
   put "first" into tArray[2]["runs"][1]["text"]
   put "bold" into tArray[2]["runs"][2]["style"]["textStyle"]
   set the styledText of field "styled" to tArray
   TestAssertIs "a paragraph with only a style is an empty line", \
         the text of field "styled", return & "first"

   delete variable tArray
   put "center" into tArray[1]["style"]["textAlign"]
   put empty into tArray[1]["runs"]
   put "first" into tArray[2]["text"]
   set the styledText of field "styled" to tArray
   TestAssertIs "so is one with no runs", the text of field "styled", return & "first"
   put the styledText of field "styled" into tArray
   TestAssertIs "and it keeps its style", tArray[1]["style"]["textAlign"], "center"
end TestStyledTextStylesWithoutText

-- A list of paragraphs can have lists of paragraphs in it, and a list of runs lists of runs
on TestStyledTextListsInLists
   local tArray, tRuns, tList, tDepth
   _MakeField
   put "a" into tArray[1]["text"]
   put "b" into tArray[2][1]["text"]
   put "c" into tArray[2][2][1]["text"]
   put "d" into tArray[2][2][2]["runs"][1]["text"]
   put "e" into tArray[2][3]["text"]
   put "f" into tArray[3]["text"]
   put "1" into tRuns[1]["text"]
   put "2" into tRuns[2][1]["text"]
   put "3" into tRuns[2][2][1]["text"]
   put "4" into tRuns[2][3]["text"]
   put "no list" into tRuns[3]
   put "5" into tRuns[4]["text"]
   put tRuns into tArray[4]["runs"]
   put "g" into tArray[5]["text"]
   set the styledText of field "styled" to tArray
   TestAssertIs "each in its place", the text of field "styled", \
         "abc" & return & "def" & return & "12345" & return & "g"

   repeat for each item tDepth in "10,100000"
      put empty into tArray
      put "bottom" into tArray["text"]
      put tArray into tRuns
      repeat tDepth times
         put empty into tList
         put tArray into tList[1]
         put tList into tArray
      end repeat
      set the styledText of field "styled" to tArray
      TestAssertIs "with" && tDepth && "lists in each other", the text of field "styled", "bottom"

      put empty into tList
      put "above" into tList[1]["text"]
      put tArray into tList[2]["runs"]
      set the styledText of field "styled" to tList
      TestAssertIs "with" && tDepth && "lists of runs in each other", the text of field "styled", \
            "above" & return & "bottom"
   end repeat
end TestStyledTextListsInLists
