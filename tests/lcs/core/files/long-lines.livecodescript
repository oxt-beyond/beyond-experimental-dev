script "CoreFilesLongLines"
/*
Copyright (C) 2027 OXT-Beyond contributors.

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

-- A field's line that is longer than the two bytes can say that a stack file
-- had for its length, and for each run of its text, before the 8.1 format. Its
-- text was lost without a word, and before 7.0 what comes after it in the file
-- was lost too.

local sFiles

on TestTearDown
   local tFile
   repeat for each element tFile in sFiles
      if there is a file tFile then
         delete file tFile
      end if
   end repeat
   put empty into sFiles
end TestTearDown

-- A text of a length, in words, none of which comes twice
private function _Words pLength
   local tText, i
   repeat with i = 1 to pLength div 10 + 1
      put format("w%07d, ", i) after tText
   end repeat
   return char 1 to pLength of tText
end _Words

-- The same, with a letter in it that is native nowhere
private function _NotNative pLength
   local tText
   put _Words(pLength) into tText
   put numToCodepoint(1078) into char 5 of tText
   return tText
end _NotNative

-- A stack with the text as the second of three lines of a field, and a button
-- and a card behind it
private command _MakeStack pText
   local tDefault
   put the defaultStack into tDefault
   lock messages
   create invisible stack "LongLines"
   set the defaultStack to "LongLines"
   create field "Long"
   -- (a wide one: what takes long is to break the line into many)
   set the width of field "Long" to 3000
   set the text of field "Long" to "before" & return & pText & return & "after"
   create button "Behind"
   create card "Two"
   create field "On two"
   set the text of field "On two" to "on two"
   go first card of stack "LongLines"
   set the defaultStack to tDefault
   unlock messages
end _MakeStack

-- Save the stack in a format, close it, open the file and say what is in it:
-- the styledText and the three lines of the field, and what is behind it
private function _SavedAndOpened pFormat
   local tFile, tIs, tName, tDefault
   put the tempName into tFile
   put tFile into sFiles[the number of elements of sFiles + 1]
   if pFormat is "newest" then
      save stack "LongLines" as tFile with newest format
   else
      save stack "LongLines" as tFile with format pFormat
   end if
   put the result into tIs["save"]
   delete stack "LongLines"

   put the defaultStack into tDefault
   lock messages
   try
      put the short name of stack tFile into tName
   catch tError
      put empty into tName
   end try
   if tName is not empty then
      set the defaultStack to tName
      if there is a field "Long" of card 1 then
         put the number of lines of field "Long" of card 1 into tIs["lines"]
         put line 2 of field "Long" of card 1 into tIs["text"]
         put line 1 of field "Long" of card 1 && "and" && line 3 of field "Long" of card 1 into tIs["around"]
         put the styledText of field "Long" of card 1 into tIs["styled"]
      end if
      put there is a button "Behind" of card 1 into tIs["button"]
      if there is a field "On two" of card "Two" then
         put the text of field "On two" of card "Two" into tIs["two"]
      end if
      set the defaultStack to tDefault
      delete stack tName
   end if
   unlock messages
   return tIs
end _SavedAndOpened

-- What is behind the line has to be there, whatever became of the line
private command _TestTheRest pWhat, pIs
   TestDiagnostic pWhat & ":" && pIs["lines"] && "lines, a line of" && the length of pIs["text"]
   TestAssert pWhat & ": saved", pIs["save"] is empty
   TestAssertIs pWhat & ": the lines of the field", pIs["lines"], 3
   TestAssertIs pWhat & ": the lines around it", pIs["around"], "before and after"
   TestAssert pWhat & ": the button behind the field", pIs["button"] is true
   TestAssertIs pWhat & ": the next card", pIs["two"], "on two"
end _TestTheRest

-- How a text differs from the one that it should be
private function _HowItIs pText, pWanted
   if pText is pWanted then return "the same"
   if pText is empty then return "nothing"
   if pWanted begins with pText then return "its first" && the length of pText && "characters"
   return "another text of" && the length of pText && "characters"
end _HowItIs

on TestALongLineIsWholeInTheNewestFormat
   -- A stack is saved in the 7.0 format when nothing in it needs a later one,
   -- and that was asked of the pieces that the field had broken the line into
   -- to show it. Each of them fit, but the whole line, which is what is
   -- written, was a little longer than the format can say.
   TestSkipIfNot "write"

   local tLength, tText, tIs
   repeat for each item tLength in "32767,32768,32775,32900,40000,65536,70000"
      put _Words(tLength) into tText
      _MakeStack tText
      -- (to have it laid out)
      get the formattedHeight of field "Long" of card 1 of stack "LongLines"
      put _SavedAndOpened("newest") into tIs
      _TestTheRest "a line of" && tLength, tIs
      TestAssertIs "a line of" && tLength & ": the line", _HowItIs(tIs["text"], tText), "the same"
   end repeat
end TestALongLineIsWholeInTheNewestFormat

on TestTheFormatThatALongLineNeeds
   -- The property goes by the same as the save does
   local tLength, tNeeds
   repeat for each item tLength in "100,32767,32768,32775,40000"
      _MakeStack _Words(tLength)
      get the formattedHeight of field "Long" of card 1 of stack "LongLines"
      if tLength > 32767 then
         put "8.1" into tNeeds
      else
         put "7.0" into tNeeds
      end if
      TestAssertIs "the minStackFileVersion with a line of" && tLength, the minStackFileVersion of stack "LongLines", tNeeds
      lock messages
      delete stack "LongLines"
      unlock messages
   end repeat
end TestTheFormatThatALongLineNeeds

on TestALongLineIsWholeInTheSevenFormats
   -- What was left was its length modulo 32,768
   TestSkipIfNot "write"

   local tFormat, tLength, tText, tIs, tKind
   repeat for each item tFormat in "7.0,8.0"
      repeat for each item tLength in "32768,40000,70000"
         repeat for each item tKind in "native,not native"
            if tKind is "native" then
               put _Words(tLength) into tText
            else
               put _NotNative(tLength) into tText
            end if
            _MakeStack tText
            put _SavedAndOpened(tFormat) into tIs
            _TestTheRest "format" && tFormat & "," && tLength && tKind, tIs
            TestAssertIs "format" && tFormat & "," && tLength && tKind & ": the line", _HowItIs(tIs["text"], tText), "the same"
         end repeat
      end repeat
   end repeat
end TestALongLineIsWholeInTheSevenFormats

on TestTheStylesOfALongLineComeBack
   -- A run of text with a style of its own is written in pieces when it is too
   -- long for the format, and is one run again when it was read
   TestSkipIfNot "write"

   local tFormat, tText, tBefore, tIs, tRun, tPlace
   -- (one that two bytes cannot say, and a pair of surrogates where it is cut)
   put _Words(99) & numToCodepoint(128512) & _Words(100000) into tText
   repeat for each item tFormat in "7.0,8.0,newest"
      _MakeStack tText
      lock messages
      set the textColor of char 100 to 90000 of line 2 of field "Long" of card 1 of stack "LongLines" to "200,0,0"
      set the textStyle of char 90001 to 90010 of line 2 of field "Long" of card 1 of stack "LongLines" to "bold"
      put the styledText of field "Long" of card 1 of stack "LongLines" into tBefore
      unlock messages
      put _SavedAndOpened(tFormat) into tIs
      _TestTheRest "format" && tFormat, tIs
      TestAssertIs "format" && tFormat & ": the line", _HowItIs(tIs["text"], tText), "the same"
      TestAssertIs "format" && tFormat & ": the runs of the line", the number of elements of tIs["styled"][2]["runs"], \
            the number of elements of tBefore[2]["runs"]
      TestAssert "format" && tFormat & ": the styles", tIs["styled"] is tBefore
   end repeat
end TestTheStylesOfALongLineComeBack

on TestALineThatAnOldFormatHasNoRoomFor
   -- Before 7.0 a line has 65,534 bytes, and a character takes one, or two when
   -- the line has one that is not native. The length of a longer line was
   -- written in a way that nothing reads, and the card could not be read from
   -- there on, or not at all. The line is cut to what there is room for.
   TestSkipIfNot "write"

   local tFormat, tLength, tText, tIs, tKind, tRoom, tWhat
   repeat for each item tFormat in "2.4,2.7,5.5"
      repeat for each item tKind in "native,not native"
         repeat for each item tLength in "32767,32768,65534,65536,140000"
            if tKind is "native" then
               put _Words(tLength) into tText
               put 65534 into tRoom
            else
               put _NotNative(tLength) into tText
               put 32767 into tRoom
            end if
            _MakeStack tText
            put _SavedAndOpened(tFormat) into tIs
            put "format" && tFormat & "," && tLength && tKind into tWhat
            _TestTheRest tWhat, tIs
            TestAssertIs tWhat & ": the line", _HowItIs(tIs["text"], char 1 to tRoom of tText), "the same"
         end repeat
      end repeat
   end repeat
end TestALineThatAnOldFormatHasNoRoomFor

on TestStylesAreCutWithTheLine
   -- The runs of a line that is cut end where it does, and a character of two
   -- halves is not cut between them
   TestSkipIfNot "write"

   local tFormat, tText, tIs, tRuns
   put _Words(32766) & numToCodepoint(128512) & _Words(10000) into tText
   repeat for each item tFormat in "2.7,5.5"
      _MakeStack tText
      lock messages
      set the textColor of char 101 to 32000 of line 2 of field "Long" of card 1 of stack "LongLines" to "200,0,0"
      set the textStyle of char 32001 to 33000 of line 2 of field "Long" of card 1 of stack "LongLines" to "bold"
      set the textStyle of char 34001 to 35000 of line 2 of field "Long" of card 1 of stack "LongLines" to "italic"
      unlock messages
      put _SavedAndOpened(tFormat) into tIs
      _TestTheRest "format" && tFormat, tIs
      TestAssertIs "format" && tFormat & ": the line", _HowItIs(tIs["text"], char 1 to 32766 of tText), "the same"
      put tIs["styled"][2]["runs"] into tRuns
      TestAssertIs "format" && tFormat & ": its runs", the number of elements of tRuns, 3
      TestAssertIs "format" && tFormat & ": the first", the length of tRuns[1]["text"], 100
      TestAssertIs "format" && tFormat & ": the second", the length of tRuns[2]["text"] && tRuns[2]["style"]["textColor"], "31900 200,0,0"
      TestAssertIs "format" && tFormat & ": the last", the length of tRuns[3]["text"] && tRuns[3]["style"]["textStyle"], "766 bold"
   end repeat
end TestStylesAreCutWithTheLine
