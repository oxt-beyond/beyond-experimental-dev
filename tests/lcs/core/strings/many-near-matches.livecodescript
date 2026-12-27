script "CoreStringsManyNearMatches"
/*
Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT
ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

/*
An item, line or paragraph is searched for in the whole text, and then looked
at for a delimiter on each side. Each place where there was none was one call
deeper in the engine, so a long text with some hundred thousand of them ended it.
*/

private function NearMatches pDelimiter
   local tText
   repeat 300000 times
      put "abc" & pDelimiter after tText
   end repeat
   return tText
end NearMatches

on TestIsAmongTheItems
   local tText
   put NearMatches(comma) into tText
   TestAssert "not among them", "b" is not among the items of tText
   TestAssert "not among them, the other way", not ("b" is among the items of tText)
   put "b" after tText
   TestAssert "the last one", "b" is among the items of tText
   TestAssert "what comes first", "abc" is among the items of tText
end TestIsAmongTheItems

on TestIsAmongTheLines
   local tText
   put NearMatches(return) into tText
   TestAssert "not among the lines", "b" is not among the lines of tText
   TestAssert "not among the paragraphs", "b" is not among the paragraphs of tText
   put "b" after tText
   TestAssert "the last line", "b" is among the lines of tText
   TestAssert "the last paragraph", "b" is among the paragraphs of tText
end TestIsAmongTheLines

on TestOffsets
   local tText
   put NearMatches(return) into tText
   set the wholeMatches to true
   TestAssert "no such line", lineOffset("b", tText) is 0
   TestAssert "no such paragraph", paragraphOffset("b", tText) is 0
   put "b" after tText
   TestAssert "the last line", lineOffset("b", tText) is 300001
   TestAssert "the last paragraph", paragraphOffset("b", tText) is 300001

   set the itemDelimiter to return
   TestAssert "the last item", itemOffset("b", tText) is 300001
end TestOffsets

on TestInUnicode
   -- (text with chars that are not in the native encoding is held in another way)
   local tText
   put NearMatches(comma) & numToCodepoint(0x3B1) into tText
   TestAssert "not among them", "b" is not among the items of tText
   TestAssert "the last one", numToCodepoint(0x3B1) is among the items of tText
end TestInUnicode
