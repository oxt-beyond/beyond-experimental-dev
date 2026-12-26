script "CoreFieldFlaggedRanges"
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

-- The flaggedRanges of a field and of characters in it (the marks a spelling
-- checker puts under words).

private command __MakeField
   create stack "FlaggedRangesTest"
   set the defaultStack to "FlaggedRangesTest"
   create field "text"
   set the text of field "text" to "one two three" & return & "four"
end __MakeField

on TestTeardown
   if there is a stack "FlaggedRangesTest" then delete stack "FlaggedRangesTest"
end TestTeardown

on TestFlaggedRanges
   __MakeField
   TestAssertIs "none", the flaggedRanges of field "text", empty
   set the flaggedRanges of field "text" to "1,3" & return & "9,13"
   TestAssertIs "two", the flaggedRanges of field "text", "1,3" & return & "9,13"
   TestAssertIs "what is in the first", the flagged of char 1 to 3 of field "text", true
   TestAssertIs "what is between them", the flagged of char 5 to 7 of field "text", false
   set the flaggedRanges of field "text" to empty
   TestAssertIs "none again", the flaggedRanges of field "text", empty
end TestFlaggedRanges

-- (64-bit Windows versions crashed here, and so did LiveCode's: the first of
-- the ranges was read before it was known that there was one)
on TestNoFlaggedRangesForChars
   __MakeField
   set the flaggedRanges of char 1 to 3 of field "text" to empty
   TestAssertIs "of characters that had none", the flaggedRanges of field "text", empty
   set the flagged of char 1 to 3 of field "text" to true
   set the flagged of char 9 to 13 of field "text" to true
   set the flaggedRanges of char 1 to 3 of field "text" to empty
   TestAssertIs "of characters that had one", the flaggedRanges of field "text", "9,13"
   repeat 20 times
      get format("%d %s %5.2f", 123456, "abc", 3.14159)
      set the flaggedRanges of char 1 to 3 of field "text" to empty
   end repeat
   TestAssertIs "twenty times", the flaggedRanges of field "text", "9,13"
end TestNoFlaggedRangesForChars
