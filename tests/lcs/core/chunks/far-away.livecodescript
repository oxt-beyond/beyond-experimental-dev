script "CoreChunksFarAway"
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

-- Something put into a line, an item or a paragraph that a text does not have
-- yet: the delimiters that are missing are added first. They were added one by
-- one, each with a copy of the text, so with a line far away that took very
-- long: "put 1 into line 1000000 of tText" about ten seconds, in LiveCode 9.6.3
-- too, and four times as long for one twice as far away.

-- The same in a simple way: pText with as many delimiters after it as line (or
-- item) pNumber needs, and pWhat after them
private function _Expected pText, pDelimiter, pNumber, pWhat
   local tCount
   set the lineDelimiter to pDelimiter
   -- (with an "x", as an empty line at the end is not counted)
   put the number of lines of (pText & "x") into tCount
   repeat until tCount >= pNumber
      put pDelimiter after pText
      add 1 to tCount
   end repeat
   return pText & pWhat
end _Expected

private function _Lines pText, pNumber, pWay
   switch pWay
      case "into"
         put "new" into line pNumber of pText
         break
      case "before"
         put "new" before line pNumber of pText
         break
      case "after"
         put "new" after line pNumber of pText
         break
      case "char"
         put "new" into char 1 of line pNumber of pText
         break
   end switch
   return pText
end _Lines

private function _Items pText, pNumber, pWay, pDelimiter
   set the itemDelimiter to pDelimiter
   switch pWay
      case "into"
         put "new" into item pNumber of pText
         break
      case "before"
         put "new" before item pNumber of pText
         break
      case "after"
         put "new" after item pNumber of pText
         break
      case "char"
         put "new" into char 1 of item pNumber of pText
         break
   end switch
   return pText
end _Items

on TestLineThatIsNotThereYet
   local tText, tKind, tWay, tNumber
   repeat for each item tKind in "empty,plain,special,ends with a return"
      switch tKind
         case "empty"
            put empty into tText
            break
         case "plain"
            put "one" & return & "two" into tText
            break
         case "special"
            put "one" & return & numToCodepoint(0x3C0) into tText
            break
         case "ends with a return"
            put "one" & return into tText
            break
      end switch
      repeat for each item tWay in "into,before,after,char"
         repeat for each item tNumber in "3,4,20"
            TestAssertIs "put" && tWay && "line" && tNumber & ", a text that is" && tKind, \
                  _Lines(tText, tNumber, tWay), _Expected(tText, return, tNumber, "new")
         end repeat
      end repeat
   end repeat
end TestLineThatIsNotThereYet

on TestItemThatIsNotThereYet
   local tText, tDelimiter, tDelimiters, tWay, tNumber
   put "," into tDelimiters[1]
   put "::" into tDelimiters[2]
   put numToCodepoint(0x2192) into tDelimiters[3]
   put numToCodepoint(0x1F600) & "-" into tDelimiters[4]
   repeat for each element tDelimiter in tDelimiters
      put "one" & tDelimiter & "two" into tText
      repeat for each item tWay in "into,before,after,char"
         repeat for each item tNumber in "3,4,20"
            TestAssertIs "put" && tWay && "item" && tNumber & ", the itemDelimiter is" && tDelimiter, \
                  _Items(tText, tNumber, tWay, tDelimiter), _Expected(tText, tDelimiter, tNumber, "new")
         end repeat
      end repeat
   end repeat
end TestItemThatIsNotThereYet

on TestItemOfALineThatIsNotThereYet
   local tText
   put "a,b" & return & "c" into tText
   put "new" into item 3 of line 4 of tText
   TestAssertIs "item 3 of line 4", tText, "a,b" & return & "c" & return & return & ",,new"
   put "a" into tText
   add 5 to item 3 of tText
   TestAssertIs "a number added", tText, "a,,5"
end TestItemOfALineThatIsNotThereYet

-- Bytes behind a text make bytes of it when all its characters are the platform's own.
-- The delimiters that go in change nothing about that, also when the text that they
-- come from had another character in it before.
on TestBytesBehindAnItemThatWasNotThere
   local tDelimiter, tText
   put comma & numToCodepoint(0x2192) into tDelimiter
   delete the last char of tDelimiter
   set the itemDelimiter to tDelimiter
   put "one" into tText
   put 1 into item 4 of tText
   TestAssertIs "the items", tText, "one,,,1"
   put numToByte(200) after tText
   TestAssert "bytes behind them", tText is strictly a binary string
end TestBytesBehindAnItemThatWasNotThere

on TestLineThatIsFarAway
   local tText, tStart, tTime
   put "ab" into tText
   put the long milliseconds into tStart
   put 1 into line 1000000 of tText
   put the long milliseconds - tStart into tTime
   TestDiagnostic "line 1000000:" && round(tTime) && "ms"
   TestAssert "it is there", the length of tText is 2 + 999999 + 1 and the last char of tText is 1
   TestAssert "in less than three seconds", tTime < 3000
end TestLineThatIsFarAway
