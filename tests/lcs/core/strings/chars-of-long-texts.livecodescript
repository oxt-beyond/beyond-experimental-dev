script "CoreStringsCharsOfLongTexts"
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

-- To find a char of a text with a special character in it, the engine went past
-- all those before it, each time. In a long text, a loop over the chars took
-- minutes, or hours. (So it does in LiveCode 9.6.3.) Now a text remembers how many
-- of its chars have one place each, from its start on and from its end back, also
-- when it is changed. These tests go over long texts one char at a time.

constant kLines = 4000

private function _Text pKind, pLines
   local tText, tLine, tLetter
   switch pKind
      case "plain"
         put "e" into tLetter
         break
      case "Greek"
         put numToCodepoint(0x3B5) into tLetter
         break
      case "Chinese"
         put numToCodepoint(0x4E2D) into tLetter
         break
      case "Korean"
         put numToCodepoint(0xD55C) into tLetter
         break
   end switch
   repeat with tLine = 1 to pLines
      put "Lin" & tLetter && tLine && tLetter & "nd" & return after tText
   end repeat
   return tText
end _Text

on TestEachCharByItsNumber
   local tKind, tText, tNumber, tCount, tChar, tWrong, tTime
   repeat for each item tKind in "plain,Greek,Chinese,Korean"
      put _Text(tKind, kLines) into tText
      put the milliseconds into tTime
      put the number of chars of tText into tCount
      put 0 into tNumber
      put 0 into tWrong
      repeat for each char tChar in tText
         add 1 to tNumber
         if char tNumber of tText is not tChar then add 1 to tWrong
         if the number of chars of tText is not tCount then add 1 to tWrong
      end repeat
      put the milliseconds - tTime into tTime
      TestAssert "every char is there," && tKind, tNumber is tCount and tWrong is 0
      TestAssert "it takes no minutes," && tKind, tTime < 20000

      put _Text(tKind, kLines) into tText
      put the milliseconds into tTime
      put 0 into tNumber
      put 0 into tWrong
      repeat for each codepoint tChar in tText
         add 1 to tNumber
         if codepoint tNumber of tText is not tChar then add 1 to tWrong
         if the number of codepoints of tText is not tCount then add 1 to tWrong
      end repeat
      put the milliseconds - tTime into tTime
      TestAssert "every codepoint is there," && tKind, tNumber is tCount and tWrong is 0
      TestAssert "that takes no minutes," && tKind, tTime < 20000
   end repeat
end TestEachCharByItsNumber

-- The same behind an emoji and behind a letter with an accent of its own, which
-- are one char each and two units
on TestCharsBehindALongOne
   local tKind, tText, tLong, tCount, tWhere, tWith, tWrong, tNumber, tExpected
   repeat for each item tKind in "plain,Greek"
      put _Text(tKind, 200) into tText
      put the number of chars of tText into tCount
      repeat for each item tLong in "emoji,accent"
         if tLong is "emoji" then
            put numToCodepoint(0x1F600) into tLong
         else
            put "x" & numToCodepoint(0x301) into tLong
         end if
         repeat for each item tWhere in "0,1,1700," & tCount
            put tText into tWith
            if tWhere is 0 then
               put tLong before tWith
            else
               put tLong after char tWhere of tWith
            end if
            put 0 into tWrong
            if the number of chars of tWith is not tCount + 1 then add 1 to tWrong
            if the number of codeunits of tWith is not the number of codeunits of tText + 2 then add 1 to tWrong
            repeat with tNumber = 1 to tCount + 1
               if tNumber <= tWhere then
                  put char tNumber of tText into tExpected
               else if tNumber is tWhere + 1 then
                  put tLong into tExpected
               else
                  put char tNumber - 1 of tText into tExpected
               end if
               if char tNumber of tWith is not tExpected then add 1 to tWrong
            end repeat
            TestAssert merge("[[tKind]], [[the number of codepoints of tLong]] codepoints behind char [[tWhere]]"), tWrong is 0
         end repeat
      end repeat
   end repeat
end TestCharsBehindALongOne

-- Taken away one by one, from either end, until none is left
on TestTakeCharsAway
   local tKind, tText, tEnd, tCount, tTaken, tTime, tExpected, tChar
   repeat for each item tKind in "plain,Greek,Chinese"
      repeat for each item tEnd in "start,end"
         put _Text(tKind, 1000) into tText
         put empty into tExpected
         put the number of chars of tText into tCount
         if tEnd is "start" then
            put tText into tExpected
         else
            repeat with tChar = tCount down to 1
               put char tChar of tText after tExpected
            end repeat
         end if
         put empty into tTaken
         put the milliseconds into tTime
         repeat tCount times
            if tEnd is "start" then
               put char 1 of tText after tTaken
               delete char 1 of tText
            else
               put the last char of tText after tTaken
               delete the last char of tText
            end if
         end repeat
         put the milliseconds - tTime into tTime
         TestAssert merge("nothing is left, [[tKind]], from the [[tEnd]]"), tText is empty
         TestAssert merge("every char was there, [[tKind]], from the [[tEnd]]"), tTaken is tExpected
         TestAssert merge("it takes no minutes, [[tKind]], from the [[tEnd]]"), tTime < 20000
      end repeat
   end repeat
end TestTakeCharsAway

-- Put in one by one, and asked for each time. An accent that comes later belongs to
-- the letter before it.
on TestTextThatGrows
   local tText, tNumber, tWrong, tTime
   put the milliseconds into tTime
   put 0 into tWrong
   repeat with tNumber = 1 to 30000
      put numToCodepoint(0x3B1 + tNumber mod 20) after tText
      if the number of chars of tText is not tNumber then add 1 to tWrong
      if the last char of tText is not numToCodepoint(0x3B1 + tNumber mod 20) then add 1 to tWrong
   end repeat
   put the milliseconds - tTime into tTime
   TestAssert "each letter is one more char", tWrong is 0
   TestAssert "it takes no minutes", tTime < 20000

   put numToCodepoint(0x301) after tText
   TestAssert "an accent makes no char of its own", the number of chars of tText is 30000
   TestAssert "it belongs to the last one", the last char of tText is (numToCodepoint(0x3B1) & numToCodepoint(0x301))
   put numToCodepoint(0x301) after char 1 of tText
   TestAssert "and to the first one", char 1 of tText is (numToCodepoint(0x3B2) & numToCodepoint(0x301))
   TestAssert "the ones between are where they were", char 2 of tText is numToCodepoint(0x3B3) and char 29999 of tText is numToCodepoint(0x3C4)
   delete char 1 of tText
   delete the last char of tText
   TestAssert "both go with their letters", the number of codeunits of tText is 29998 and the number of chars of tText is 29998
end TestTextThatGrows

-- What a letter becomes in the other case may be two, or be special
on TestCharsInTheOtherCase
   local tText
   put numToCodepoint(0x3B1) & "xyz" & numToCodepoint(0xDF) into tText
   delete char 1 of tText
   TestAssert "four chars", the number of chars of tText is 4
   put toUpper(tText) into tText
   TestAssert "sharp s is two letters", tText is "XYZSS" and the number of chars of tText is 5 and char 5 of tText is "S"
   put numToCodepoint(0x3B1) & numToCodepoint(0xFF) into tText
   delete char 1 of tText
   TestAssert "one char", the number of chars of tText is 1
   put toUpper(tText) into tText
   TestAssert "it has no native character on Linux", codepointToNum(tText) is 0x178 and tText & "a" is numToCodepoint(0x178) & "a"
end TestCharsInTheOtherCase

-- A text of more than one codepoint is said to be among the codepoints of a text that
-- contains it, unless that has a special character. LiveCode 9.6.3 has it so. (Where
-- one had been there and was gone, and more was put to the text since, that counted as
-- having one.)
on TestMoreThanOneCodepointAmongThem
   local tWide, tMore, tGreek
   put numToCodepoint(0x3B1) & "abc" into tWide
   delete char 1 of tWide
   put numToCodepoint(0x3B1) & numToCodepoint(0x3B2) & numToCodepoint(0x3B3) into tGreek
   TestAssert "native characters", "bc" is among the codepoints of "abc" and codepointOffset("bc", "abc") is 2
   TestAssert "held as Unicode", "bc" is among the codepoints of tWide and codepointOffset("bc", tWide) is 2
   put tWide into tMore
   put "d" after tMore
   TestAssert "held as Unicode, a copy that was added to", "bc" is among the codepoints of tMore and codepointOffset("bc", tMore) is 2
   put tWide & "d" into tMore
   TestAssert "held as Unicode, put together", "bc" is among the codepoints of tMore and codepointOffset("bc", tMore) is 2
   TestAssert "Greek", char 2 to 3 of tGreek is not among the codepoints of tGreek and codepointOffset(char 2 to 3 of tGreek, tGreek) is 0
   get the number of chars of tGreek + the number of codepoints of tGreek
   TestAssert "Greek, when its chars were counted", char 2 to 3 of tGreek is not among the codepoints of tGreek and codepointOffset(char 2 to 3 of tGreek, tGreek) is 0
end TestMoreThanOneCodepointAmongThem
