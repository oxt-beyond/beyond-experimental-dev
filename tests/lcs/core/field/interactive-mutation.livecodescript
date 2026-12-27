script "CoreFieldInteractiveMutation"
/*
Copyright (C) 2016 LiveCode Ltd.

This file is part of LiveCode.

LiveCode is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

LiveCode is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with LiveCode.  If not see <http://www.gnu.org/licenses/>.  */

on TestReturnBeforeVTab
   TestSkipIfNot "wait"
   
    create stack "TestStack"
    set the defaultStack to "TestStack"
    create field "Test"
    set the text of field "Test" to "First" & numToChar(11) & "Second"
    select after char 5 of field "Test"
    type return
    TestAssert "insert return before vtab", the text of field "Test" is ("First" & return & numToChar(11) & "Second")
end TestReturnBeforeVTab

-- OXT-Beyond: the lines of a paragraph know the pieces of text they begin and
--   end with, and a piece goes when all its text is replaced. In a field with
--   the focus the line was then asked where it begins before it was laid out
--   again, and read a piece that was gone. That gives no wrong answer here: an
--   engine with a memory checker (asan.yml) stops at it. The Script Editor
--   does the same with each key that is typed.
on TestReplaceStyledTextWithFocus
   local tWidth, tDontWrap, tWhat, tFirst, tName, tText, tHtml

   create stack "TestStack"
   set the defaultStack to "TestStack"
   create field "Test"
   set the traversalOn of field "Test" to true
   go stack "TestStack"

   repeat for each item tDontWrap in "true,false"
      set the dontWrap of field "Test" to tDontWrap
      repeat for each item tWidth in "300,60"
         set the width of field "Test" to tWidth
         repeat for each item tWhat in "word 1,word 2,word -1,line 1,line 2,char 1 to 6"
            put tWhat && "with dontWrap" && tDontWrap && "and width" && tWidth into tName

            put "one two three four" & return & "five" into field "Test"
            set the textStyle of word 1 of field "Test" to "bold"
            set the textStyle of word 4 of field "Test" to "italic"
            set the textStyle of word 5 of field "Test" to "underline"
            select after word 1 of field "Test"

            put field "Test" into tText
            do "put" && quote & "x" & quote && "into" && tWhat && "of field" && quote & "Test" & quote
            do "put" && quote & "x" & quote && "into" && tWhat && "of tText"
            TestAssert "text after replacing" && tName, field "Test" is tText

            -- Once more, in what has just been put
            put the htmlText of field "Test" into tHtml
            put "char 1" into tFirst
            if word 1 of tWhat is not "char" then
               put " of" && tWhat after tFirst
            end if
            do "put" && quote & "yz" & quote && "into" && tFirst && "of field" && quote & "Test" & quote
            do "put" && quote & "yz" & quote && "into" && tFirst && "of tText"
            TestAssert "text after replacing once more" && tName, field "Test" is tText
            TestAssert "styles after replacing once more" && tName, \
                  the htmlText of field "Test" is replaceText(tHtml, "x", "yz")
         end repeat
      end repeat
   end repeat

   delete stack "TestStack"
end TestReplaceStyledTextWithFocus
