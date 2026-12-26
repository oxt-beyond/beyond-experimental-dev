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
the width of a text that has none (a zero width space, a vowel above a
Thai letter) for an empty place of it: a text that was measured later could
put its own width there, and from then on the first was as wide as that
(MCGCacheTableLookup, libgraphics/src/cachetable.cpp; inherited from
LiveCode). A line with such a mark in it then broke, or ended, at the wrong
place, in some runs of a program and not in others.
*/

private function measuredWidth pText, pSize
   set the textSize of field "Measured" of stack "TestMeasuredWidths" to pSize
   set the text of field "Measured" of stack "TestMeasuredWidths" to pText
   return the formattedWidth of field "Measured" of stack "TestMeasuredWidths"
end measuredWidth

on TestWidthOfTextThatHasNone
   -- (with -ui the engine has no fonts on Linux)
   if the platform is "Linux" then TestSkipIfNot "ui"

   local tText, tSize, tWidths, tChanged, tFirst
   create invisible stack "TestMeasuredWidths"
   set the defaultStack to "TestMeasuredWidths"
   create field "Measured"
   set the dontWrap of field "Measured" to true

   -- a zero width space, and the vowel above, between Thai letters or not
   repeat for each item tText in "0x200B,0x0E35"
      repeat with tSize = 8 to 57
         put measuredWidth(numToCodepoint(tText), tSize) into tWidths[tText, tSize]
      end repeat
   end repeat
   TestAssert "a zero width space has no width", tWidths["0x200B", 20] is measuredWidth(empty, 20)

   -- many others, each measured for the first time
   repeat with tSize = 1 to 8000
      get measuredWidth("n" & tSize, 12)
   end repeat

   put 0 into tChanged
   repeat for each item tText in "0x200B,0x0E35"
      repeat with tSize = 8 to 57
         get measuredWidth(numToCodepoint(tText), tSize)
         if it is not tWidths[tText, tSize] then
            add 1 to tChanged
            if tFirst is empty then
               put tText && "at" && tSize && "points was" && tWidths[tText, tSize] && "and is" && it into tFirst
            end if
         end if
      end repeat
   end repeat
   TestDiagnostic "texts with another width than before:" && tChanged && tFirst
   TestAssert "the widths are as they were after 8000 others were measured", tChanged is 0

   delete stack "TestMeasuredWidths"
end TestWidthOfTextThatHasNone
