script "CoreFieldFormattedRect"
/*
Copyright (C) 2017 LiveCode Ltd.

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

on TestFormattedRectInLargeField
   create stack "Test"
   set the defaultStack to "Test"

   create field "TestField"
   set the rect of field "TestField" to 0,0,400,400
   set the fixedLineHeight of field "TestField" to true
   set the textHeight of field "TestField" to 10

   local tText
   repeat 10000 times
      put "foo" & return after tText
   end repeat
   set the text of field "TestField" to tText

   TestAssert "formattedRect of last line is correct", item 2 of the formattedRect of line 9999 of field "TestField" is 99984 and \
   														item 4 of the formattedRect of line 9999 of field "TestField" is 99994
end TestFormattedRectInLargeField

-- OXT-Beyond: a field in a shared group can have a text of its own on each
-- card. Only that of the open card is laid out in lines, and asking where a
-- chunk of another is crashed (in LiveCode 9.6.3 too). The answer is what a
-- field gives whose card is not open.
on TestTextOfACardThatIsNotShown
   local tProperty, tChunk, tNone, tValue
   create invisible stack "Test"
   set the defaultStack to "Test"
   create field "Shared"
   set the sharedText of field "Shared" to false
   group field "Shared"
   set the name of last group to "Background"
   set the backgroundBehavior of group "Background" to true
   set the text of field "Shared" of card 1 to "one two" & return & "three"
   create field "Only"
   set the text of field "Only" to "one two" & return & "three"
   create card
   set the text of field "Shared" of card 2 to "four five" & return & "six"

   repeat for each item tProperty in "formattedTop,formattedHeight,formattedRect,formattedBaseline"
      if tProperty is "formattedRect" then
         put "0,0,0,0" into tNone
      else
         put 0 into tNone
      end if
      repeat for each item tChunk in "char 1,char 3 to 9,line 2,line 1 to 2"
         do "put the" && tProperty && "of" && tChunk && "of field" && quote & "Only" & quote && "of card 1 into tValue"
         TestAssert tProperty && "of" && tChunk && "of a field that is not open", tValue is tNone
         do "put the" && tProperty && "of" && tChunk && "of field" && quote & "Shared" & quote && "of card 1 into tValue"
         TestAssert tProperty && "of" && tChunk && "of a text that is not shown", tValue is tNone
         do "put the" && tProperty && "of" && tChunk && "of field" && quote & "Shared" & quote && "of card 2 into tValue"
         TestAssert tProperty && "of" && tChunk && "of the text that is shown", tValue is not tNone
      end repeat
   end repeat
   go card 1 of stack "Test"
   TestAssert "the first text, once it is shown", the formattedTop of line 2 of field "Shared" of card 1 is not 0
   TestAssert "and the second then", the formattedTop of line 2 of field "Shared" of card 2 is 0
   delete stack "Test"
end TestTextOfACardThatIsNotShown
