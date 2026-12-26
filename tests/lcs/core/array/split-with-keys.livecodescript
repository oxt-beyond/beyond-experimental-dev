script "CoreArraySplitWithKeys"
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

-- "split tText by return and colon & space": each line is a key and a value.
-- When the last line was empty, or shorter than the second delimiter by two
-- characters, no end was found for its key: the engine crashed, LiveCode 9.6.3
-- too.

-- The array as a text: its keys in order, each with its value
private function _Told pArray
   local tKey, tKeys, tTold
   put the keys of pArray into tKeys
   sort lines of tKeys
   if the number of elements of pArray is 0 then return "(none)"
   repeat for each key tKey in pArray
      put "[" & tKey & "]=[" & pArray[tKey] & "]" & return after tTold
   end repeat
   delete the last char of tTold
   sort lines of tTold
   replace return with "," in tTold
   return tTold
end _Told

-- pText split, with "/" for the return
private function _Split pText, pElement, pKey
   replace "/" with return in pText
   split pText by pElement and pKey
   return _Told(pText)
end _Split

on TestEmptyLine
   TestAssertIs "in the middle", _Split("a: 1//b: 2", return, ": "), "[]=[],[a]=[1],[b]=[2]"
   TestAssertIs "at the start", _Split("/a: 1", return, ": "), "[]=[],[a]=[1]"
   TestAssertIs "at the end", _Split("a: 1/", return, ": "), "[a]=[1]"
   TestAssertIs "two at the end", _Split("a: 1//", return, ": "), "[]=[],[a]=[1]"
   TestAssertIs "nothing else", _Split("///", return, ": "), "[]=[]"
   TestAssertIs "an empty text", _Split("", return, ": "), "(none)"
   TestAssertIs "with a longer delimiter", _Split("a :=: 1//b :=: 2", return, " :=: "), "[]=[],[a]=[1],[b]=[2]"
   TestAssertIs "with one of one character", _Split("a:1//b:2", return, ":"), "[]=[],[a]=[1],[b]=[2]"
end TestEmptyLine

on TestLineWithAPartOfTheDelimiter
   TestAssertIs "at its end", _Split("a:/b: 2", return, ": "), "[a:]=[],[b]=[2]"
   TestAssertIs "in the last line", _Split("a: 1/b:", return, ": "), "[a]=[1],[b:]=[]"
   TestAssertIs "is all there is", _Split(":/a: 1", return, ": "), "[:]=[],[a]=[1]"
   TestAssertIs "shorter than the delimiter", _Split("x/a :=: 1", return, " :=: "), "[a]=[1],[x]=[]"
end TestLineWithAPartOfTheDelimiter

on TestLineWithNoValueOrNoKey
   TestAssertIs "no value", _Split("a: /b: 2", return, ": "), "[a]=[],[b]=[2]"
   TestAssertIs "no value in the last line", _Split("a: 1/b: ", return, ": "), "[a]=[1],[b]=[]"
   TestAssertIs "no key", _Split(": 1/b: 2", return, ": "), "[]=[1],[b]=[2]"
   TestAssertIs "no delimiter", _Split("a/b: 2", return, ": "), "[a]=[],[b]=[2]"
   TestAssertIs "the delimiter again in the value", _Split("a: 1: 2/b: 3", return, ": "), "[a]=[1: 2],[b]=[3]"
   TestAssertIs "the same key twice, the last one counts", _Split("a: 1/a: 2", return, ": "), "[a]=[2]"
end TestLineWithNoValueOrNoKey

on TestOtherElementDelimiters
   TestAssertIs "of two characters", _Split("a: 1; ; b: 2; ", "; ", ": "), "[]=[],[a]=[1],[b]=[2]"
   TestAssertIs "a tab for the key", _Split("a" & tab & "1//b" & tab & "2", return, tab), "[]=[],[a]=[1],[b]=[2]"
   -- (the line ends before the second delimiter does)
   TestAssertIs "the second contains the first", _Split("a:/b: 2", return, ":" & return), "[a]=[:],[b: 2]=[]"
end TestOtherElementDelimiters

-- The same with a text that has a character which is not a native one, and with
-- one that had it
on TestTextWithASpecialCharacter
   local tPi, tText
   put numToCodepoint(0x3C0) into tPi
   TestAssertIs "empty line", _Split("a: " & tPi & "//b: 2", return, ": "), "[]=[],[a]=[" & tPi & "],[b]=[2]"
   TestAssertIs "a part of the delimiter", _Split(tPi & ":/b: 2", return, ": "), "[b]=[2],[" & tPi & ":]=[]"
   TestAssertIs "a special delimiter", _Split("a" & tPi & "1//b" & tPi & "2", return, tPi), "[]=[],[a]=[1],[b]=[2]"
   TestAssertIs "the second contains the first", _Split(tPi & ":/b: 2", return, ":" & return), "[b: 2]=[],[" & tPi & "]=[:]"
   TestAssertIs "two of them", _Split("a" & tPi & tPi & "1//b" & tPi, return, tPi & tPi), "[]=[],[a]=[1],[b" & tPi & "]=[]"

   put "a: 1//b: 2" & tPi into tText
   delete the last char of tText
   TestAssertIs "taken out again", _Split(tText, return, ": "), "[]=[],[a]=[1],[b]=[2]"
end TestTextWithASpecialCharacter

-- Many times, as the memory beside a text is not always the same
on TestManyEmptyLines
   local tText, tLine, tArray, tWrong
   repeat with tLine = 1 to 200
      put "key" & tLine & ": " & tLine & return & return after tText
   end repeat
   put 0 into tWrong
   repeat 50 times
      put tText into tArray
      split tArray by return and ": "
      if the number of elements of tArray is not 201 or tArray["key200"] is not 200 then add 1 to tWrong
   end repeat
   TestAssert "all keys and one empty one", tWrong is 0
end TestManyEmptyLines

-- In a text with a special character, each line looked for the second delimiter
-- in all of the text that was left, as long as it was far away or did not come
-- at all: 4,000 lines took half a minute, LiveCode 9.6.3 the same, and with ten
-- times as many lines everything takes a hundred times as long
on TestDelimiterThatIsFarAway
   local tWhere, tText, tPlain, tArray, tLine, tTime
   repeat for each item tWhere in "nowhere,in the last line,in each hundredth line"
      put empty into tText
      repeat with tLine = 1 to 40000
         put "line" && tLine after tText
         if tWhere is "in the last line" and tLine is 40000 then put tab & "value" && tLine after tText
         if tWhere is "in each hundredth line" and tLine mod 100 is 0 then put tab & "value" && tLine after tText
         put return after tText
      end repeat
      put tText into tPlain
      split tPlain by return and tab
      put tText & numToCodepoint(0x3C0) into tArray
      put the milliseconds into tTime
      split tArray by return and tab
      put the milliseconds - tTime into tTime
      TestAssert "it takes no minutes," && tWhere, tTime < 10000
      TestAssert "the special line is there," && tWhere, numToCodepoint(0x3C0) is among the keys of tArray
      delete variable tArray[numToCodepoint(0x3C0)]
      TestAssert "the other lines are those of a plain text," && tWhere, tArray is tPlain
   end repeat
end TestDelimiterThatIsFarAway
