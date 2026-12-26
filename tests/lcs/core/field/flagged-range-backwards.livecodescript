script "CoreFieldFlaggedRangeBackwards"
/*
Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond, a fork of LiveCode Community.

LiveCode is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

LiveCode is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with LiveCode.  If not see <http://www.gnu.org/licenses/>.  */

-- The flaggedRanges of a field are the marks that a spelling checker puts under
-- words. A range that ends before it starts has no characters, so it marks none.
-- One that ends two characters or more before it starts crashed the engine.

private command __MakeField
   create stack "FlaggedRangesTest"
   set the defaultStack to "FlaggedRangesTest"
   create field "text"
   set the text of field "text" to "one two three" & return & "four"
end __MakeField

on TestTeardown
   if there is a stack "FlaggedRangesTest" then delete stack "FlaggedRangesTest"
end TestTeardown

on TestARangeThatEndsBeforeItStarts
   local tRange
   __MakeField
   repeat for each item tRange in "5 2,6 4,2 -1,8 7,18 1"
      replace space with comma in tRange
      set the flaggedRanges of field "text" to tRange
      TestAssert "from" && tRange, the flaggedRanges of field "text" is empty
      set the flaggedRanges of field "text" to tRange & return & "9,13" & return & tRange
      TestAssert "from" && tRange && "beside another", the flaggedRanges of field "text" is "9,13"
   end repeat
end TestARangeThatEndsBeforeItStarts

on TestTheOtherRangesAreAsBefore
   __MakeField
   set the flaggedRanges of field "text" to "1,3" & return & "9,13"
   TestAssert "two words", the flaggedRanges of field "text" is "1,3" & return & "9,13"
   TestAssert "what is in the first", the flagged of char 1 to 3 of field "text" is true
   TestAssert "what is between them", the flagged of char 5 to 7 of field "text" is false
   set the flaggedRanges of field "text" to "4,4"
   TestAssert "one character", the flaggedRanges of field "text" is "4,4"
   set the flaggedRanges of field "text" to empty
   TestAssert "none", the flaggedRanges of field "text" is empty
end TestTheOtherRangesAreAsBefore
