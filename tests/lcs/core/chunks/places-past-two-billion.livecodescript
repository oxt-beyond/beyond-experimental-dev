script "CoreChunksPlacesPastTwoBillion"
/*
Copyright (C) 2027 OXT-Beyond contributors.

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

/*
A place in a text that is further away than an integer of 32 bits counts. "char
1 to 2000000000 of tText" is all of a shorter text, and so is any larger number.
But from 2147483648 on it was nothing, "delete char 3 to 3000000000 of tText"
deleted nothing, and what was put into such a part was put before it. (On an
Intel processor: such a number counted from the end of the text.)
*/

local sLarge

on TestSetup
   -- (As numbers, and two of them as a script has them from a text)
   put "2147483647,2147483648,2147483649,3000000000,4294967295,4294967296,4294967297," & \
         "5000000000,1000000000000000,1e300" into sLarge
   create invisible stack "FarPlaces"
   set the defaultStack to "FarPlaces"
   create field "text"
end TestSetup

on TestTeardown
   delete stack "FarPlaces"
end TestTeardown

private function _Kinds
   return "char,codepoint,codeunit,byte,word,item,line,token,sentence,paragraph,trueWord"
end _Kinds

private function _Texts
   local tTexts
   put "ab,cd ef,gh" & return & "ij,kl mn,op" & return & "qr" into tTexts["plain"]
   put "a" & numToCodepoint(0x1F600) & ",c" & numToCodepoint(0x301) & " " & numToCodepoint(0x3B1) & \
         "f,gh" & return & "ij," & numToCodepoint(0x1F1E9) & numToCodepoint(0x1F1EA) & " mn" into tTexts["special"]
   put "one" into tTexts["short"]
   return tTexts
end _Texts

-- What a part is, with pNumber for its #
private function _Part pText, pPart, pNumber
   local tResult
   replace "#" with pNumber in pPart
   do "put" && pPart && "of pText into tResult"
   return tResult
end _Part

private function _Changed pText, pHow, pPart, pNumber
   replace "#" with pNumber in pPart
   if pHow is "delete" then
      do "delete" && pPart && "of pText"
   else
      do "put" && quote & "new" & quote && pHow && pPart && "of pText"
   end if
   return pText
end _Changed

-- The same as with a number that is just as far behind the text
on TestPartsThatAreRead
   local tTexts, tName, tKind, tPart, tNumber, tShould, tWrong
   put _Texts() into tTexts
   repeat for each key tName in tTexts
      repeat for each item tKind in _Kinds()
         put empty into tWrong
         repeat for each item tPart in "1 to #,2 to #,#,# to #,# to 2,-# to -2,-# to #,-2 to #,0 to #,-#,2 to -#,# to -1"
            put _Part(tTexts[tName], tKind && tPart, 1000) into tShould
            repeat for each item tNumber in sLarge
               if _Part(tTexts[tName], tKind && tPart, tNumber) is not tShould then
                  put tPart && "with" && tNumber & return after tWrong
               end if
            end repeat
         end repeat
         TestAssertIs "each" && tKind && "of the" && tName && "text", tWrong, empty
      end repeat
   end repeat
   TestAssertIs "and all of it is there", char 1 to 5000000000 of tTexts["plain"], tTexts["plain"]
end TestPartsThatAreRead

on TestPartsThatAreChanged
   local tTexts, tName, tKind, tPart, tHow, tNumber, tShould, tWrong
   put _Texts() into tTexts
   repeat for each key tName in tTexts
      repeat for each item tKind in "char,codepoint,codeunit,byte,word,item,line"
         put empty into tWrong
         repeat for each item tHow in "into,before,after,delete"
            repeat for each item tPart in "1 to #,2 to #,# to 2,-# to -2,-2 to #,0 to #,-#"
               put _Changed(tTexts[tName], tHow, tKind && tPart, 1000) into tShould
               repeat for each item tNumber in sLarge
                  if _Changed(tTexts[tName], tHow, tKind && tPart, tNumber) is not tShould then
                     put tHow && tPart && "with" && tNumber & return after tWrong
                  end if
               end repeat
            end repeat
         end repeat
         TestAssertIs "each" && tKind && "of the" && tName && "text", tWrong, empty
      end repeat
   end repeat
end TestPartsThatAreChanged

on TestPartsOfParts
   local tText, tArray, tNumber
   put "ab,cd ef,gh" & return & "ij,kl mn,op" into tText
   repeat for each item tNumber in sLarge
      TestAssertIs "of an item of a line, to" && tNumber, \
            char 2 to tNumber of word 1 to tNumber of item 2 to tNumber of line 2 of tText, "l mn,op"
   end repeat

   put tText into tArray["a"]["b"]
   delete item 2 to 3000000000 of line 1 of tArray["a"]["b"]
   TestAssertIs "deleted in an array", tArray["a"]["b"], "ab" & return & "ij,kl mn,op"
   put "x" into word 2 to 3000000000 of item 2 to 5000000000 of line 2 of tArray["a"]["b"]
   TestAssertIs "put into an array", tArray["a"]["b"], "ab" & return & "ij,kl x"
end TestPartsOfParts

on TestPartsOfAField
   set the defaultStack to "FarPlaces"
   set the text of field "text" to "ab,cd ef,gh" & return & "ij,kl mn,op"
   TestAssertIs "read", char 4 to 3000000000 of line 1 of field "text", "cd ef,gh"
   set the textStyle of char 4 to 3000000000 of field "text" to "bold"
   TestAssertIs "before what has a style", the effective textStyle of char 3 of field "text", "plain"
   TestAssertIs "the last that has it", the textStyle of the last char of field "text", "bold"
   put "x" into item 2 to 5000000000 of line 2 of field "text"
   TestAssertIs "put into", the text of field "text", "ab,cd ef,gh" & return & "ij,x"
   delete char 3 to 3000000000 of line 1 of field "text"
   TestAssertIs "deleted", the text of field "text", "ab" & return & "ij,x"
   select char 2 to 3000000000 of field "text"
   TestAssertIs "selected", the selectedChunk, "char 2 to 7 of field 1"
end TestPartsOfAField

-- As a number, as a text, and worked out
on TestHowTheNumberIsGiven
   local tText, tNumber
   put "ab,cd" into tText
   put 2999999999 + 1 into tNumber
   TestAssertIs "a sum", char 2 to tNumber of tText, "b,cd"
   put "3000000000" into tNumber
   TestAssertIs "a text", char 2 to tNumber of tText, "b,cd"
   TestAssertIs "a text that has been counted with", _Twice(tText, tNumber), "b,cdb,cd"
   TestAssertIs "one with a fraction", char 2 to 3000000000.75 of tText, "b,cd"
   TestAssertIs "infinity", char 2 to infinity of tText, "b,cd"
   TestAssertIs "that is less than nothing", char (- infinity) to 2 of tText, "ab"
end TestHowTheNumberIsGiven

private function _Twice pText, pNumber
   local tResult
   put char 2 to pNumber of pText into tResult
   if pNumber + 1 is not 3000000001 then return "another number"
   return tResult & char 2 to pNumber of pText
end _Twice

-- The delimiters before it have no room in a text, so nothing can be put there. It was put before
-- the text.
on TestAnItemThatHasNoPlace
   local tText, tNumber
   repeat for each item tNumber in "3000000000,4294967296,5000000000,1e300"
      put "ab,cd" into tText
      TestAssertThrow "item" && tNumber, "_PutItem", the long id of me, "EE_NO_MEMORY", tNumber
      TestAssertThrow "line" && tNumber, "_PutLine", the long id of me, "EE_NO_MEMORY", tNumber
   end repeat
end TestAnItemThatHasNoPlace

on _PutItem pNumber
   local tText
   put "ab,cd" into tText
   put "x" into item pNumber of tText
end _PutItem

on _PutLine pNumber
   local tText
   put "ab,cd" into tText
   put "x" after line pNumber of tText
end _PutLine
