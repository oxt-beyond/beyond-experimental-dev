script "CoreMathNumberOfAText"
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
A text that is a number, such as "2.7" or "-5" from a field, keeps the number
that was found for it. Where an integer was made of it, for a place in a text or
for bitAnd, that integer was kept instead. So "2.7" was 3 in all calculations
after "char 2.7 of tText", and "-5" was 0 after "-5" bitAnd 255, also where
another variable had got the same text from the script.
*/

-- A text that nobody has used yet
private function _New pText
   return line 2 of ("x" & return & pText & return & "x")
end _New

-- What uses a number as an integer
private function _Uses
   return "char tNumber of tText" & return & \
         "char 1 to tNumber of tText" & return & \
         "item tNumber to -1 of tText" & return & \
         "byte tNumber of tText" & return & \
         "word tNumber of tText" & return & \
         "line tNumber of tText" & return & \
         "tNumber bitAnd 255" & return & \
         "255 bitAnd tNumber" & return & \
         "tNumber bitOr 1" & return & \
         "tNumber bitXor 1" & return & \
         "bitNot tNumber" & return & \
         "numToChar(tNumber)" & return & \
         "numToCodepoint(tNumber)" & return & \
         "numToByte(tNumber)" & return & \
         "numToNativeChar(tNumber)" & return & \
         "offset(" & quote & "c" & quote & ",tText,tNumber)" & return & \
         "itemOffset(" & quote & "c" & quote & ",tText,tNumber)" & return & \
         "param(tNumber)" & return & \
         "randomBytes(tNumber)" & return & \
         "round(tNumber)" & return & \
         "tNumber div 2"
end _Uses

private function _AfterUse pNumber, pUse
   local tNumber, tText, tResult
   put _New(pNumber) into tNumber
   put "abcdefghij" into tText
   try
      do "put" && pUse && "into tResult"
   catch tResult
      -- (not each of them can be used for everything)
   end try
   return tNumber * 2 && tNumber + 1 && (tNumber < 0) && (tNumber = pNumber) && max(tNumber, 0)
end _AfterUse

on TestTheNumberStaysWhatItIs
   local tNumber, tUse, tShould, tWrong
   repeat for each item tNumber in "2.7,-5,0.4,-2.5,7,0,3000000000,-3000000000,5000000000,0x10"
      put empty into tWrong
      put _AfterUse(tNumber, "empty") into tShould
      repeat for each line tUse in _Uses()
         -- (not 3 GB of them)
         if tUse begins with "randomBytes" and tNumber > 1000000 then next repeat
         if _AfterUse(tNumber, tUse) is not tShould then
            put tUse & ":" && _AfterUse(tNumber, tUse) & return after tWrong
         end if
      end repeat
      TestAssertIs "a text of" && tNumber && "after it was an integer", tWrong, empty
   end repeat
   TestAssertIs "what 2.7 is then", _AfterUse("2.7", "char tNumber of tText"), "5.4 3.7 false true 2.7"
   TestAssertIs "what -5 is then", _AfterUse("-5", "tNumber bitAnd 255"), "-10 -4 true true 0"
end TestTheNumberStaysWhatItIs

-- The texts in a script are shared by all that have the same one
on TestTheSameTextElsewhere
   local tOne, tOther, tArray, tKey
   put "-41" into tOne
   get tOne bitAnd 255
   put "-41" into tOther
   TestAssertIs "another variable", tOther + 1, -40
   put true into tArray["-41"]
   repeat for each key tKey in tArray
      TestAssertIs "a key", tKey + 1, -40
   end repeat

   put "41.7" into tOne
   get char tOne of "abc"
   put "41.7" into tOther
   TestAssertIs "one with a fraction", tOther + 1, 42.7
   TestAssert "compared", "41.7" < 42
end TestTheSameTextElsewhere

-- (An Intel processor makes the last bits of an integer without a sign out of a number below
-- 0, and the others make 0: see numbers-that-do-not-fit)
private function _OfBelowZero pOnIntel
   if the processor begins with "x86" then return pOnIntel
   return 0
end _OfBelowZero

-- What integer it is stays as it was: a text is rounded, or its fraction is cut off once its
-- number has been used for something else, which does not change that of one that was rounded.
on TestWhichIntegerItIs
   local tNumber, tResult, tText
   put "abcdef" into tText

   put _New("2.7") into tNumber
   TestAssertIs "at first", char tNumber of tText, "c"
   TestAssertIs "and again", char tNumber of tText, "c"
   get tNumber + 1
   TestAssertIs "and after a calculation", char tNumber of tText, "c"
   TestAssertIs "for bitAnd", tNumber bitAnd 255, 3

   put _New("2.7") into tNumber
   get tNumber + 1
   TestAssertIs "after a calculation", char tNumber of tText, "b"
   TestAssertIs "for bitAnd after a calculation", tNumber bitAnd 255, 2
   TestAssertIs "and then again", char tNumber of tText, "b"

   put _New("-5") into tNumber
   TestAssertIs "less than 0 for bitAnd", tNumber bitAnd 255, 0
   TestAssertIs "and again", tNumber bitAnd 255, 0
   get tNumber + 1
   TestAssertIs "and after a calculation", tNumber bitAnd 255, 0
   TestAssertIs "and as a place", char tNumber of tText, "b"

   put _New("-5") into tNumber
   get tNumber + 1
   TestAssertIs "less than 0 for bitAnd after a calculation", tNumber bitAnd 255, _OfBelowZero(251)

   put _New("-5") into tNumber
   get char tNumber of tText
   TestAssertIs "less than 0 for bitAnd after a place", tNumber bitAnd 255, _OfBelowZero(251)

   -- a number, and a number written in the script
   put 27 / 10 into tNumber
   TestAssertIs "a number is rounded", char tNumber of tText, "c"
   TestAssertIs "and so is it after a calculation", char (tNumber + 0) of tText, "c"
   TestAssertIs "and one that is written in the script", char 2.7 of tText, "c"
end TestWhichIntegerItIs

-- A text that is changed after its number was used has another one
on TestATextThatIsChanged
   local tNumber, tText
   put "abcdefghijklmnop" into tText
   put _New("2.7") into tNumber
   get char tNumber of tText
   put "5" after tNumber
   TestAssertIs "its number", tNumber + 0, 2.75
   put "1" before tNumber
   get tNumber + 1
   TestAssertIs "another one", tNumber + 0, 12.75
   TestAssertIs "which was used for something else first", char tNumber of tText, "l"
   delete the last char of tNumber
   TestAssertIs "and one that was not", char tNumber of tText, "m"
end TestATextThatIsChanged

private function _WithOctals pNumber, pUse
   local tNumber, tText, tResult
   set the convertOctals to true
   put pNumber into tNumber
   put "abcdefghijklmnop" into tText
   do "put" && pUse && "into tResult"
   return tResult
end _WithOctals

-- "010" is 8 in a handler that sets the convertOctals, and stays 10 in all others
on TestTheNumberOfOctals
   local tUse, tNumber, tText, tWrong
   TestAssertIs "a place", _WithOctals(_New("010"), "char tNumber of tText"), "h"
   TestAssertIs "bits", _WithOctals(_New("0755"), "tNumber bitAnd 65535"), 493
   TestAssertIs "a sum", _WithOctals(_New("010"), "tNumber + 1"), 9
   TestAssertIs "one that is the same", _WithOctals(_New("12"), "char tNumber of tText"), "l"

   repeat for each line tUse in _Uses()
      if tUse begins with "param" then next repeat
      put _New("012") into tNumber
      get _WithOctals(tNumber, tUse)
      if tNumber + 1 is not 13 then put tUse & ":" && tNumber + 1 & return after tWrong
   end repeat
   TestAssertIs "what 012 + 1 is elsewhere after it was used there", tWrong, empty

   put "abcdefghijklmnop" into tText
   put _New("010") into tNumber
   get _WithOctals(tNumber, "char tNumber of tText")
   TestAssertIs "a place elsewhere", char tNumber of tText, "j"
   put _New("012") into tNumber
   get _WithOctals(tNumber, "char tNumber of tText")
   TestAssertIs "and there again", _WithOctals(tNumber, "char tNumber of tText"), "j"
end TestTheNumberOfOctals
