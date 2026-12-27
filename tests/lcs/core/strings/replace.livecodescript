script "CoreStringReplace"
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

on TestReplace
   local tNeedle, tNewNeedle, tHaystack
   put "é" into tNeedle
   put "e" into tNewNeedle
   put "héllo" into tHaystack
   replace tNeedle with tNewNeedle in tHaystack
   TestAssert "replace composed with base in composed", tHaystack is "hello"
   
   put normalizeText("é", "NFD") into tNeedle
   put "e" into tNewNeedle
   put "héllo" into tHaystack
   replace tNeedle with tNewNeedle in tHaystack
   TestAssert "replace decomposed with base in composed", tHaystack is "hello"
   
   put "é" into tNeedle
   put "e" into tNewNeedle
   put normalizeText("héllo", "NFD") into tHaystack
   replace tNeedle with tNewNeedle in tHaystack
   TestAssert "replace composed with base in decomposed", tHaystack is "hello"
   
   put normalizeText("é", "NFD") into tNeedle
   put "e" into tNewNeedle
   put normalizeText("héllo", "NFD") into tHaystack
   replace tNeedle with tNewNeedle in tHaystack
   TestAssert "replace decomposed with base in decomposed", tHaystack is "hello"
end TestReplace

on TestReplace_Bug22536
   try
      local tPattern
      put "и" into tPattern
      put tPattern after tPattern
      get the number of chars in tPattern
      get textDecode("foobardsdadadasdasd", "native")
      if true then
         replace tPattern with empty in it
      end if
   catch tError
   end try
   TestAssert "replace never-native unciode in native string", tError is empty
end TestReplace_Bug22536

-- To replace a character that a text cannot have in the way in which it is held
-- changes nothing, and is no error, whatever has looked at that character.
on TestReplaceWhatATextCannotHave
   local tText, tPattern, tLook, tCase, tForm, tError

   repeat for each item tCase in "false,true"
      repeat for each item tForm in "false,true"
         repeat for each item tLook in "nothing,a char,the chars,a codepoint"
            put numToCodepoint(20013) into tPattern
            switch tLook
               case "a char"
                  get char 1 of tPattern
                  break
               case "the chars"
                  get the number of chars of tPattern
                  break
               case "a codepoint"
                  get codepoint 1 of tPattern
                  break
            end switch
            put "an answer" into tText
            put empty into tError
            set the caseSensitive to tCase
            set the formSensitive to tForm
            try
               replace tPattern with "#" in tText
            catch tError
            end try
            TestAssert "after a look at" && tLook & ", caseSensitive" && tCase & \
                  ", formSensitive" && tForm, tText is "an answer" and tError is empty
         end repeat
      end repeat
   end repeat
end TestReplaceWhatATextCannotHave
