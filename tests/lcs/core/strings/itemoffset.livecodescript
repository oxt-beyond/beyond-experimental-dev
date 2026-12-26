script "CoreStringItemOffset"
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

on TestItemOffsetWithEmptyItem
   set the wholeMatches to true
   set the itemDelimiter to "|"
   TestAssert "itemOffset with wholeMatches returns correct index when target preceded by non-empty item", \
              itemOffset("6", "|2|6") is 3
   TestAssert "itemOffset with wholeMatches returns correct index when target preceded by empty item", \
              itemOffset("6", "|6|") is 2
   TestAssert "itemOffset with wholeMatches returns correct index when target is first item", \
              itemOffset("6", "6|") is 1
end TestItemOffsetWithEmptyItem

-- With items to skip, the wholeMatches found no item at the first place after
-- them: itemOffset("C", "A,B,C,D,E", 2), an example in the dictionary, was 0
-- and is 1. (It was right only in a text with a character that is not one of
-- the platform's own.)

-- What it has to be: the first item after pSkip that is pFind (or has it in it,
-- without the wholeMatches), counted from there
private function _Expected pFind, pText, pSkip, pWhole
   local tItem, tNumber
   set the caseSensitive to true
   repeat for each item tItem in pText
      add 1 to tNumber
      if tNumber <= pSkip then next repeat
      if pWhole and tItem is pFind then return tNumber - pSkip
      if not pWhole and pFind is in tItem then return tNumber - pSkip
   end repeat
   return 0
end _Expected

on TestItemOffsetAfterItemsToSkip
   local tText, tFind, tSkip, tWhole, tLines, tKind, tWhat, tItems, tUnlike
   set the caseSensitive to true
   repeat for each item tKind in "plain,special character"
      repeat for each item tWhole in "true,false"
         set the wholeMatches to tWhole
         repeat for each line tText in "A,B,C,D,E" & return & "a,b,c,b,bb,b" & return & "x,,b,,,b," & return & "bb" & return & ",b"
            if tKind is "special character" then put "," & numToCodepoint(0x3C0) after tText
            put empty into tUnlike
            repeat for each item tFind in "A,C,b,bb,x,E,q"
               repeat with tSkip = 0 to 7
                  if itemOffset(tFind, tText, tSkip) is not _Expected(tFind, tText, tSkip, tWhole) then
                     put tFind && "after" && tSkip & ";" after tUnlike
                  end if
                  put tText into tLines
                  replace "," with return in tLines
                  if lineOffset(tFind, tLines, tSkip) is not _Expected(tFind, tText, tSkip, tWhole) then
                     put "line" && tFind && "after" && tSkip & ";" after tUnlike
                  end if
               end repeat
            end repeat
            put tText && "(" & tKind & ", wholeMatches" && tWhole & ")" into tWhat
            TestAssertIs tWhat, tUnlike, empty
         end repeat
      end repeat
   end repeat
   set the wholeMatches to true
   TestAssert "the dictionary's example", itemOffset("C", "A,B,C,D,E", 2) is 1
   TestAssert "with two characters between items", _TwoCharacters() is 1
end TestItemOffsetAfterItemsToSkip

private function _TwoCharacters
   set the wholeMatches to true
   set the itemDelimiter to "::"
   return itemOffset("c", "a::b::c::d", 2)
end _TwoCharacters
