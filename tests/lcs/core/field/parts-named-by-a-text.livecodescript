script "CoreFieldPartsNamedByAText"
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

-- Parts of a field that are not named in the script itself: by a text ("word 2 of field 1"
-- in a variable), and by the functions that say what is selected, was found, was clicked
-- or is under the mouse, whose text can be changed as a variable can.

on TestTeardown
   if there is a stack "Parts" then delete stack "Parts"
end TestTeardown

private command _Start pText
   create invisible stack "Parts"
   set the defaultStack to "Parts"
   set the rect of stack "Parts" to 100, 100, 500, 400
   create field "f"
   set the rect of field "f" to 10, 10, 300, 200
   set the textSize of field "f" to 20
   set the lockText of field "f" to true
   set the text of field "f" to pText
end _Start

-- The field's text with its bold words, and "/" for the end of a line
private function _Look
   local tLook
   put the htmlText of field "f" of stack "Parts" into tLook
   replace "</p>" & return with "/" in tLook
   replace "<p>" with empty in tLook
   replace "</p>" with empty in tLook
   return tLook
end _Look

-- Every kind of part, in a variable and in the script
on TestEachKindOfPart
   local tCase, tPart, tExpected
   _Start "One two. Three, four." & return & "Five,six" & return & "Seven"
   repeat for each line tCase in _Parts()
      -- (the items of the field are what a comma ends)
      set the itemDelimiter to ":"
      put item 1 of tCase && "of field 1" into tPart
      put item 2 of tCase into tExpected
      set the itemDelimiter to comma
      set the textStyle of char 1 to -1 of field 1 to "plain"
      do "put" && quote & tPart & quote && "into tPart" & return & "set the textStyle of tPart to bold"
      TestAssertIs tPart && "in a variable", _Look(), tExpected
      set the textStyle of char 1 to -1 of field 1 to "plain"
      do "set the textStyle of" && tPart && "to bold"
      TestAssertIs tPart, _Look(), tExpected
      do "get the textStyle of" && tPart
      TestAssertIs "and what it is", it, "bold"
   end repeat
   TestAssertIs "the text", the text of field 1, "One two. Three, four." & return & "Five,six" & return & "Seven"
end TestEachKindOfPart

private function _Parts
   return "byte 2:O<b>n</b>e two. Three, four./Five,six/Seven" & return \
         & "byte 3 to 4 of sentence 2:One two. Th<b>re</b>e, four./Five,six/Seven" & return \
         & "codeunit 2 to 3:O<b>ne</b> two. Three, four./Five,six/Seven" & return \
         & "codepoint 2 of line 2:One two. Three, four./F<b>i</b>ve,six/Seven" & return \
         & "char 2 of word 2 of line 1:One t<b>w</b>o. Three, four./Five,six/Seven" & return \
         & "char 1 of item 2:One two. Three,<b> </b>four./Five,six/Seven" & return \
         & "token 2:One <b>two.</b> Three, four./Five,six/Seven" & return \
         & "trueWord 3:One two. <b>Three</b>, four./Five,six/Seven" & return \
         & "word 2:One <b>two.</b> Three, four./Five,six/Seven" & return \
         & "item 2 of line 2:One two. Three, four./Five,<b>six</b>/Seven" & return \
         & "word 1 of item 1 of line 2:One two. Three, four./<b>Five</b>,six/Seven" & return \
         & "sentence 2:One two. <b>Three, four.</b>/Five,six/Seven" & return \
         & "paragraph 2:One two. Three, four./<b>Five,six</b>/Seven" & return \
         & "line 2:One two. Three, four./<b>Five,six</b>/Seven"
end _Parts

-- What is no part of an object
on TestNoPart
   local tPart, tWhat, tError
   _Start "One two"
   repeat for each item tWhat in "word 2,char 1 of nothing,word 2 of field 9,,cheese"
      put tWhat into tPart
      put empty into tError
      try
         set the textStyle of tPart to "bold"
      catch tError
      end try
      TestAssertIs "an error for" && quote & tWhat & quote, tError is empty, false
   end repeat
   TestAssertIs "nothing of the field is bold", _Look(), "One two"
end TestNoPart

-- Parts of the name of an owner
on TestPartsOfAnOwner
   _Start
   create button "b"
   group button "b"
   set the name of the last group to "Two words"
   TestAssertIs "a char of it", char 1 to 5 of the owner of button "b", "group"
   TestAssertIs "a word of it", word 2 of the owner of button "b", quote & "Two words" & quote
   TestAssertIs "that of a card is its stack", word 2 of the owner of card 1, quote & "Parts" & quote
end TestPartsOfAnOwner

-- The functions whose value is a text, each from the second word of the field
on TestTheirText
   local tFunction, tCase, tDo
   TestSkipIfNot "ui"
   repeat for each item tFunction in "selectedText,foundText,clickText,mouseText"
      if tFunction is "mouseText" and the platform is among the items of "MacOS,HTML5,Android,iPhone" then next repeat
      set the itemDelimiter to ":"
      repeat for each line tCase in _TextCases()
         _PointAt tFunction
         put item 1 of tCase into tDo
         replace "#" with "the" && tFunction in tDo
         do tDo
         TestAssertIs tDo, _Look(), item 2 of tCase & "/40 50 60"
      end repeat
      set the itemDelimiter to comma
   end repeat
end TestTheirText

private function _TextCases
   return "add 5 to #:10 25 30" & return & "subtract 5 from word 1 of #:10 15 30" & return \
         & "multiply char 1 of # by 3:10 60 30" & return & "put 7 into #:10 7 30" & return & "put 8 after #:10 208 30" & return \
         & "put 9 before #:10 920 30" & return & "replace 2 with 44 in #:10 440 30" & return & "delete #:10  30" & return \
         & "set the textStyle of # to bold:10 <b>20</b> 30"
end _TextCases

-- And those whose value says where it is, which name that place
on TestTheirPlaces
   local tFunction, tCase, tDo, tError, tChar
   TestSkipIfNot "ui"
   repeat for each item tFunction in "selectedChunk,foundChunk,clickChunk,clickCharChunk,mouseChunk,mouseCharChunk"
      if tFunction begins with "mouse" and the platform is among the items of "MacOS,HTML5,Android,iPhone" then next repeat
      -- (of the two digits only the first is clicked, or under the mouse)
      put empty into tChar
      if tFunction contains "char" then put 0 into tChar
      _PointAt tFunction
      TestAssertIs "the" && tFunction, value(the value of ("the" && tFunction)), char 1 to (2 - the number of chars of tChar) of 20
      do "put 7 into the" && tFunction
      TestAssertIs "put into the" && tFunction, _Look(), "10 7" & tChar && "30/40 50 60"
      _PointAt tFunction
      do "delete the" && tFunction
      TestAssertIs "delete the" && tFunction, _Look(), "10 " & tChar && "30/40 50 60"
      _PointAt tFunction
      -- (what it says is no number)
      put empty into tError
      try
         do "subtract 5 from word 1 of the" && tFunction
      catch tError
      end try
      TestAssertIs "subtract from the" && tFunction && "is an error", tError is empty, false
      TestAssertIs "and changes nothing", _Look(), "10 20 30/40 50 60"
   end repeat
   repeat for each item tFunction in "selectedLine,foundLine,clickLine,mouseLine"
      if tFunction begins with "mouse" and the platform is among the items of "MacOS,HTML5,Android,iPhone" then next repeat
      _PointAt tFunction
      TestAssertIs "the" && tFunction, value(the value of ("the" && tFunction)), "10 20 30"
      do "set the textStyle of the" && tFunction && "to bold"
      TestAssertIs "set the textStyle of the" && tFunction, _Look(), "<b>10 20 30</b>/40 50 60"
      _PointAt tFunction
      do "delete the" && tFunction
      TestAssertIs "delete the" && tFunction, _Look(), "40 50 60"
      _PointAt tFunction
      put empty into tError
      try
         do "subtract 5 from word 1 of the" && tFunction
      catch tError
      end try
      TestAssertIs "subtract from the" && tFunction && "is an error", tError is empty, false
   end repeat
end TestTheirPlaces

-- A field with two lines of numbers, whose second word is what pFunction is about
private command _PointAt pFunction
   local tPlace
   if there is not a stack "Parts" then
      _Start
      show stack "Parts"
      wait 200 milliseconds with messages
   end if
   set the textStyle of char 1 to -1 of field "f" to "plain"
   set the text of field "f" to "10 20 30" & return & "40 50 60"
   put the formattedRect of word 2 of field "f" into tPlace
   put item 1 of tPlace + 3 & comma & item 2 of tPlace + 8 into tPlace
   if pFunction begins with "selected" then select word 2 of field "f"
   else if pFunction begins with "found" then find "20" in field "f"
   else if pFunction begins with "click" then click at tPlace
   else
      -- (from elsewhere, as a window that has just opened may not have seen it there)
      repeat 40
         set the screenMouseLoc to globalLoc("390,290")
         wait 20 milliseconds with messages
         set the screenMouseLoc to globalLoc(tPlace)
         wait 30 milliseconds with messages
         if the mouseText is not empty then exit repeat
      end repeat
   end if
end _PointAt
