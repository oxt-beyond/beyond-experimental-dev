script "CoreFieldFlaggedRangesOfChunks"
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

-- The flaggedRanges of characters or lines of a field, counted from the first
-- character of them, as in LiveCode 6. Since LiveCode 7 the engine counted some
-- of the positions from the start of the field and others from that of a line:
-- "1,3" for the first line flagged characters 2 and 3, for any other line it
-- flagged nothing, and for a line without text, or one that is not there, the
-- engine never ended.

private command _MakeField
   create stack "FlaggedRangesOfChunks"
   set the defaultStack to "FlaggedRangesOfChunks"
   create field "text"
   set the text of field "text" to "one two" & return & return & "three four" & return & "five"
end _MakeField

on TestTearDown
   if there is a stack "FlaggedRangesOfChunks" then
      delete stack "FlaggedRangesOfChunks"
   end if
end TestTearDown

-- The flaggedRanges of the whole field, in one line
private function _Flagged
   local tRanges
   put the flaggedRanges of field "text" into tRanges
   replace return with ";" in tRanges
   return tRanges
end _Flagged

on TestFlaggedRangesOfLines
   _MakeField
   set the flaggedRanges of line 1 of field "text" to "1,3" & return & "5,7"
   TestAssertIs "in the first line", _Flagged(), "1,3;5,7"
   set the flaggedRanges of line 3 of field "text" to "1,5"
   TestAssertIs "and in the third", _Flagged(), "1,3;5,7;10,14"
   TestAssertIs "read from the third", the flaggedRanges of line 3 of field "text", "1,5"
   set the flaggedRanges of line 3 of field "text" to "7,99"
   TestAssertIs "no further than the line goes", _Flagged(), "1,3;5,7;16,19"
   set the flaggedRanges of line 1 of field "text" to "5,7"
   TestAssertIs "the first line's again", _Flagged(), "5,7;16,19"
end TestFlaggedRangesOfLines

on TestFlaggedRangesOfCharacters
   _MakeField
   set the flagged of char 1 to -1 of field "text" to true
   TestAssertIs "all of them flagged", _Flagged(), "1,7;10,19;21,24"
   set the flaggedRanges of char 5 to 12 of field "text" to "1,2" & return & "8,8"
   TestAssertIs "in a part that goes over three lines", _Flagged(), "1,6;12,19;21,24"
   set the flaggedRanges of char 2 to 3 of field "text" to "2,2"
   TestAssertIs "in two characters", _Flagged(), "1,1;3,6;12,19;21,24"
end TestFlaggedRangesOfCharacters

on TestFlaggedRangesOfNothing
   _MakeField
   set the flagged of char 1 to 3 of field "text" to true
   set the flaggedRanges of line 2 of field "text" to "1,2"
   TestAssertIs "of a line without text", _Flagged(), "1,3"
   set the flaggedRanges of line 9 of field "text" to "1,2"
   TestAssertIs "of a line that is not there", _Flagged(), "1,3"
   set the flaggedRanges of char 99 of field "text" to "1,2"
   TestAssertIs "of a character that is not there", _Flagged(), "1,3"
   set the flaggedRanges of char 9 to 14 of field "text" to "2,4"
   TestAssertIs "of a part that begins with a line without text", _Flagged(), "1,3;10,12"
end TestFlaggedRangesOfNothing

on TestFlaggedRangesOfStyledCharacters
   _MakeField
   set the textStyle of char 2 to 4 of line 3 of field "text" to "bold"
   set the flaggedRanges of line 3 of field "text" to "1,2" & return & "4,6"
   TestAssertIs "across bold text and plain", _Flagged(), "10,11;13,15"
   TestAssertIs "which stays bold", the textStyle of char 2 to 4 of line 3 of field "text", "bold"
   TestAssertIs "and the text as it was", the text of field "text", \
         "one two" & return & return & "three four" & return & "five"
end TestFlaggedRangesOfStyledCharacters

on TestFlaggedRangesOfWideCharacters
   _MakeField
   -- (an e with an accent of its own is one character of two)
   set the text of field "text" to "cafe" & numToCodepoint(0x0301) && "ole" & return & \
         numToCodepoint(0x1F600) & "ab"
   set the flaggedRanges of line 1 of field "text" to "4,6"
   set the flaggedRanges of line 2 of field "text" to "1,2"
   TestAssertIs "counted in characters", _Flagged(), "4,6;10,11"
   TestAssertIs "in the second line", the flaggedRanges of line 2 of field "text", "1,2"
end TestFlaggedRangesOfWideCharacters
