script "CoreFieldMeasuredWidths"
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
A text's width stays what it is, whatever else is measured after it. The
engine keeps the widths of the texts it has measured in a table, and took
the width of a text that has none (a zero width space, an accent that is a
character of its own, a vowel above a Thai letter) for an empty place of it:
a text that was measured later could put its own width there, and from then
on the first was as wide as that (MCGCacheTableLookup,
libgraphics/src/cachetable.cpp; inherited from LiveCode). A line with such a
character in it, in a style of its own or in Thai, then broke, or ended, at
the wrong place, in some runs of a program and not in others.
*/

private function measuredWidth pText, pSize
   set the textSize of field "Measured" of stack "TestMeasuredWidths" to pSize
   set the text of field "Measured" of stack "TestMeasuredWidths" to pText
   return the formattedWidth of field "Measured" of stack "TestMeasuredWidths"
end measuredWidth

-- The lines that a text breaks into which has the character in bold after each
-- word, as text from a web page may have it
private function brokenLines pCharacter, pSize
   local tWord, tText
   repeat for each word tWord in "Text that somebody copied from a page and pasted into a field"
      put tWord & "<b>&#" & baseConvert(pCharacter, 16, 10) & ";</b> " after tText
   end repeat
   set the textSize of field "Broken" of stack "TestMeasuredWidths" to pSize
   set the htmlText of field "Broken" of stack "TestMeasuredWidths" to "<p>" & tText & "</p>"
   return the formattedText of field "Broken" of stack "TestMeasuredWidths"
end brokenLines

on TestWidthOfTextThatHasNone
   -- (with -ui the engine has no fonts on Linux)
   if the platform is "Linux" then TestSkipIfNot "ui"

   -- a zero width space, a joiner, a soft hyphen, an accent, a Hebrew and an
   -- Arabic vowel, and the Thai vowel above
   constant kCharacters = "200B,200D,00AD,0301,05B0,064E,0E35"

   local tCharacter, tSize, tWidths, tLines, tChanged, tFirst
   create invisible stack "TestMeasuredWidths"
   set the defaultStack to "TestMeasuredWidths"
   create field "Measured"
   set the dontWrap of field "Measured" to true
   create field "Broken"
   set the width of field "Broken" to 300

   repeat for each item tCharacter in kCharacters
      repeat with tSize = 8 to 57
         put measuredWidth(numToCodepoint("0x" & tCharacter), tSize) into tWidths[tCharacter, tSize]
         put brokenLines(tCharacter, tSize) into tLines[tCharacter, tSize]
      end repeat
   end repeat
   TestAssert "a zero width space has no width", tWidths["200B", 20] is measuredWidth(empty, 20)

   -- many others, each measured for the first time
   repeat with tSize = 1 to 8000
      get measuredWidth("n" & tSize, 12)
   end repeat

   put 0 into tChanged["widths"]
   put 0 into tChanged["lines"]
   repeat for each item tCharacter in kCharacters
      repeat with tSize = 8 to 57
         get measuredWidth(numToCodepoint("0x" & tCharacter), tSize)
         if it is not tWidths[tCharacter, tSize] then
            add 1 to tChanged["widths"]
            if tFirst is empty then
               put tCharacter && "at" && tSize && "points was" && tWidths[tCharacter, tSize] && "and is" && it into tFirst
            end if
         end if
         if brokenLines(tCharacter, tSize) is not tLines[tCharacter, tSize] then
            add 1 to tChanged["lines"]
         end if
      end repeat
   end repeat
   TestDiagnostic "texts with another width than before:" && tChanged["widths"] && tFirst
   TestDiagnostic "texts that break at other places than before:" && tChanged["lines"]
   TestAssert "the widths are as they were after 8000 others were measured", tChanged["widths"] is 0
   TestAssert "the lines break where they did after 8000 others were measured", tChanged["lines"] is 0

   delete stack "TestMeasuredWidths"
end TestWidthOfTextThatHasNone
