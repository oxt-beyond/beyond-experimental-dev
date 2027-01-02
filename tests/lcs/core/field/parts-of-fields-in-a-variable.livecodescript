script "CoreFieldPartsOfFieldsInAVariable"
/*
Copyright (C) 2027 OpenXTalk contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

-- A part of a field that a variable names ("word 2 of field 1"), in a statement that
-- runs more than once, and a part that a field does not have yet

local sStack, sTimes

on TestTeardown
   if sStack is not empty and there is a stack sStack then delete stack sStack
   put empty into sStack
end TestTeardown

private command _Start
   create invisible stack "Parts"
   put it into sStack
   set the defaultStack to sStack
   create field "f"
   set the text of field "f" to "One two three" & return & "five,six" & return & "seven"
end _Start

private command _Bold pWhat
   set the textStyle of pWhat to "bold"
end _Bold

private command _BoldItsFirst pWhat
   set the textStyle of char 1 of pWhat to "bold"
end _BoldItsFirst

private command _Plain
   set the textStyle of char 1 to -1 of field "f" to "plain"
end _Plain

private function _Look
   local tLook
   put the htmlText of field "f" into tLook
   replace "</p>" & return with "/" in tLook
   replace "<p>" with empty in tLook
   replace "</p>" with empty in tLook
   return tLook
end _Look

-- Each time it is the part that the variable has this time, and nothing of those before
on TestEachTimeAnotherPart
   _Start
   _Bold "word 2 of field 1"
   TestAssertIs "a word", _Look(), "One <b>two</b> three/five,six/seven"
   _Plain
   _Bold "char 1 of field 1"
   TestAssertIs "then a char", _Look(), "<b>O</b>ne two three/five,six/seven"
   _Plain
   _Bold "line 2 of field 1"
   TestAssertIs "then a line", _Look(), "One two three/<b>five,six</b>/seven"
   _Plain
   _Bold "item 2 of line 2 of field 1"
   TestAssertIs "then an item of a line", _Look(), "One two three/five,<b>six</b>/seven"
   _Plain
   _Bold "word 2 of field 1"
   TestAssertIs "and the word again", _Look(), "One <b>two</b> three/five,six/seven"
end TestEachTimeAnotherPart

-- A part that the statement itself has is used each time
on TestAPartOfTheStatement
   _Start
   _BoldItsFirst "word 2 of field 1"
   TestAssertIs "of a word", _Look(), "One <b>t</b>wo three/five,six/seven"
   _Plain
   _BoldItsFirst "line 2 of field 1"
   TestAssertIs "of a line", _Look(), "One two three/<b>f</b>ive,six/seven"
   _Plain
   _BoldItsFirst "field 1"
   TestAssertIs "of the field", _Look(), "<b>O</b>ne two three/five,six/seven"
end TestAPartOfTheStatement

on TestThePropertyOfEachPart
   local tWhat, tStyles
   _Start
   set the textStyle of word 2 of field "f" to "bold"
   set the textStyle of line 3 of field "f" to "italic"
   repeat for each item tWhat in "word 2 of field 1,char 1 of field 1,line 3 of field 1,word 2 of field 1"
      put the textStyle of tWhat & comma after tStyles
   end repeat
   TestAssertIs "read", tStyles, "bold,,italic,bold,"
end TestThePropertyOfEachPart

-- The number in the text is made by a function that runs the same statement
function partsNextWord
   add 1 to sTimes
   if sTimes < 3 then _Bold "word partsNextWord() of line 1 of field 1"
   return sTimes
end partsNextWord

on TestAStatementInsideItself
   _Start
   put 0 into sTimes
   insert script of me into front
   try
      _Bold "word partsNextWord() of field 1"
   catch tError
   end try
   remove script of me from front
   TestAssertIs "it was called", sTimes > 0, true
   TestAssertIs "the word", _Look(), "One two <b>three</b>/five,six/seven"
end TestAStatementInsideItself

-- (The place of a text was let go of while its number was worked out)
function partsNextPlace
   local tWhere
   add 1 to sTimes
   put "word partsNextPlace() of group 1" into tWhere
   if sTimes < 3 then get _FirstCharOf(tWhere)
   return sTimes
end partsNextPlace

private function _FirstCharOf pWhere
   return char 1 of field "f" of pWhere
end _FirstCharOf

on TestAPlaceInsideItself
   local tFound
   _Start
   group field "f"
   put 0 into sTimes
   insert script of me into front
   try
      put _FirstCharOf("word partsNextPlace() of group 1") into tFound
   catch tError
   end try
   remove script of me from front
   TestAssertIs "it was called", sTimes, 3
   TestAssertIs "the char", tFound, "t"
end TestAPlaceInsideItself

private command _Menu
   _Start
   create button "m"
   set the style of button "m" to "menu"
   set the text of button "m" to "!none" & return & "!ntwo" & return & "!nthree"
end _Menu

private function _Items
   return the disabled of button "m" && replaceText(the text of button "m", return, "/")
end _Items

private command _Disable pWhat
   disable pWhat
end _Disable

private command _Enable pWhat
   enable pWhat
end _Enable

private command _Hilite pWhat
   hilite pWhat
end _Hilite

private command _Unhilite pWhat
   unhilite pWhat
end _Unhilite

-- An item of a menu is that item the first time, too, and a button after it is the button
on TestAnItemOfAMenu
   _Menu
   _Disable "line 2 of button 1"
   TestAssertIs "an item", _Items(), "false !none/(!ntwo/!nthree"
   _Disable "line 3 of button 1"
   TestAssertIs "another one", _Items(), "false !none/(!ntwo/(!nthree"
   _Disable "button 1"
   TestAssertIs "the button", _Items(), "true !none/(!ntwo/(!nthree"
   _Enable "button 1"
   TestAssertIs "and back", _Items(), "false !none/(!ntwo/(!nthree"
   _Enable "line 2 of button 1"
   TestAssertIs "an item back", _Items(), "false !none/!ntwo/(!nthree"
   _Hilite "line 1 of button 1"
   TestAssertIs "a check mark", _Items(), "false !cone/!ntwo/(!nthree"
   TestAssertIs "the button has none", the hilite of button "m", false
   _Hilite "button 1"
   TestAssertIs "the button has one", the hilite of button "m", true
   _Unhilite "line 1 of button 1"
   TestAssertIs "no check mark", _Items(), "false !none/!ntwo/(!nthree"
   TestAssertIs "the button still has one", the hilite of button "m", true
end TestAnItemOfAMenu

-- Only a button has parts that can be disabled. Of a field it is the whole, each time
on TestDisableAPartOfAField
   _Menu
   repeat 2 times
      enable field 1
      _Disable "word 2 of field 1"
      TestAssertIs "the field", the disabled of field 1, true
   end repeat
   _Disable "button 1"
   TestAssertIs "a button after it", _Items(), "true !none/!ntwo/!nthree"
   _EnsureError "button 99"
   _EnsureError "word 2 of field 99"
end TestDisableAPartOfAField

private command _EnsureError pWhat
   local tError
   try
      _Disable pWhat
   catch tError
   end try
   TestAssert pWhat && "is not there", tError is not empty
end _EnsureError

-- Objects that are copied together are whole ones, each time
on TestCopyWithAPartOfAField
   local tWhat, tError
   _Menu
   repeat for each item tWhat in "field 1,word 2 of field 1,word 2 of field 1,field 1"
      put empty into tError
      try
         copy button 1 and tWhat
      catch tError
      end try
      TestAssertIs tWhat, tError, empty
   end repeat
end TestCopyWithAPartOfAField

-- The commas that are missing come into the line that the item is in
on TestAnItemThatIsNotThere
   _Start
   set the textStyle of item 4 of line 2 of field "f" to "bold"
   TestAssertIs "of a line", the text of field "f", "One two three" & return & "five,six,," & return & "seven"
   set the textStyle of item 3 of line 1 of field "f" to "bold"
   TestAssertIs "of the first line", the text of field "f", \
         "One two three,," & return & "five,six,," & return & "seven"
   set the textStyle of item 2 of line 3 of field "f" to "bold"
   TestAssertIs "of the last line", the text of field "f", \
         "One two three,," & return & "five,six,," & return & "seven,"
   set the textStyle of line 5 of field "f" to "bold"
   TestAssertIs "a line", the number of lines of (the text of field "f" & "."), 5
end TestAnItemThatIsNotThere

on TestTheStylesOfTheLineAreKept
   _Start
   set the textStyle of word 1 of line 2 of field "f" to "italic"
   set the textStyle of word 1 of line 3 of field "f" to "italic"
   set the textStyle of item 4 of line 2 of field "f" to "bold"
   TestAssertIs "the words", _Look(), "One two three/<i>five,six,,</i>/<i>seven</i>"
end TestTheStylesOfTheLineAreKept
