script "CoreFieldRtfRoundTrips"
/*
Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

/*
What a field's rtfText says of its text, and what a field makes of an RTF text. Each test
here had another answer before: a raised letter came back lowered, a list was lost beside
one of another kind, and some words of RTF were not read as other programs write them.
*/

local sStyles

-- The stack with the fields is the default stack for the rest of the test
private command MakeFields
   create invisible stack "RtfRoundTrips"
   set the defaultStack to "RtfRoundTrips"
   create field "From"
   create field "To"
   put "none,disc,circle,square,decimal,lower latin,upper latin,lower roman,upper roman,skip" into sStyles
end MakeFields

on TestTeardown
   if there is a stack "RtfRoundTrips" then
      delete stack "RtfRoundTrips"
   end if
end TestTeardown

private command ShowDocument pBody
   set the rtfText of field "To" to "{\rtf1\ansi" & return & pBody & "}"
end ShowDocument

-- The textShift of each letter of the field
private function Shifts pField
   local tChar, tShifts
   repeat with tChar = 1 to the number of chars of field pField
      put the textShift of char tChar of field pField & slash after tShifts
   end repeat
   return tShifts
end Shifts

-- The style and the depth of the list of each line of the field
private function Lists pField
   local tLine, tLists
   repeat with tLine = 1 to the number of lines of field pField
      put the listStyle of line tLine of field pField & ":" & the listDepth of line tLine of field pField & slash after tLists
   end repeat
   return tLists
end Lists

-- pLists has a style and a depth for each line
private command GiveLists pLists
   local tItem, tLine, tText
   repeat with tLine = 1 to the number of items of pLists
      put "line" && tLine & return after tText
   end repeat
   set the text of field "From" to empty
   set the text of field "From" to char 1 to -2 of tText
   set the itemDelimiter to ":"
   repeat with tLine = 1 to the number of lines of tText
      set the itemDelimiter to comma
      put item tLine of pLists into tItem
      set the itemDelimiter to ":"
      if item 1 of tItem is not "none" then
         set the listStyle of line tLine of field "From" to item 1 of tItem
         set the listDepth of line tLine of field "From" to item 2 of tItem
      end if
   end repeat
end GiveLists

-- A negative textShift raises
on TestRtfRaisedAndLoweredText
   local tText
   MakeFields
   set the text of field "From" to "abcd"
   set the textShift of char 2 of field "From" to -4
   put the rtfText of field "From" into tText
   TestAssert "raised is \super", "a\super b\nosupersub c" is in tText
   set the rtfText of field "To" to tText
   TestAssertIs "raised again", Shifts("To"), "/-4///"

   set the textShift of char 3 of field "From" to 4
   put the rtfText of field "From" into tText
   TestAssert "lowered is \sub", "\super b\sub c\nosupersub d" is in tText
   set the rtfText of field "To" to tText
   TestAssertIs "raised and lowered again", Shifts("To"), "/-4/4//"

   ShowDocument "a\super b\nosupersub c\sub d\nosupersub e"
   TestAssertIs "\nosupersub ends both", Shifts("To"), "/-4//4//"
   ShowDocument "a\super b\super0 c\sub d\plain e"
   TestAssertIs "and the other ways to end them still do", Shifts("To"), "/-4//4//"
end TestRtfRaisedAndLoweredText

-- Lists that follow each other are each a list
on TestRtfListsOfSeveralKinds
   local tLists, tList, tNumber
   MakeFields
   put "disc:1,none:1,disc:1" into tLists[1]
   put "disc:1,decimal:1" into tLists[2]
   put "disc:1,decimal:1,circle:1" into tLists[3]
   put "decimal:1,none:1,decimal:1,none:1,upper roman:1" into tLists[4]
   put "disc:1,circle:2,disc:1,square:2,square:2" into tLists[5]
   put "circle:2,decimal:1" into tLists[6]
   put "disc:1,skip:1,decimal:1,skip:1" into tLists[7]
   put "lower latin:9,upper latin:9,decimal:1" into tLists[8]
   repeat with tNumber = 1 to the number of elements of tLists
      put tLists[tNumber] into tList
      GiveLists tList
      set the rtfText of field "To" to the rtfText of field "From"
      TestAssertIs tList, Lists("To"), Lists("From")
      TestAssert tList && "is what was given", Lists("From") contains item 1 of tList
   end repeat
end TestRtfListsOfSeveralKinds

-- Lists of any kind in any order
on TestRtfListsOfAnyKind
   local tCase, tList, tDifferent
   MakeFields
   set the randomSeed to 20270101
   repeat with tCase = 1 to 60
      put empty into tList
      repeat random(8) times
         put any item of sStyles & ":" & random(4) & comma after tList
      end repeat
      GiveLists char 1 to -2 of tList
      set the rtfText of field "To" to the rtfText of field "From"
      if Lists("To") is not Lists("From") then
         put tList & return after tDifferent
      end if
   end repeat
   TestAssertIs "lists that came back as others", tDifferent, empty
end TestRtfListsOfAnyKind

-- The table of the lists is for other programs: the text of a number has its place in it
on TestRtfNumbersOfLists
   local tText
   MakeFields
   GiveLists "decimal:1,lower latin:2"
   put the rtfText of field "From" into tText
   TestAssert "the text of the first level", "{\leveltext\'02\'00.;}{\levelnumbers\'01;}" is in tText
   TestAssert "and of the second", "{\leveltext\'02\'01.;}{\levelnumbers\'01;}" is in tText
end TestRtfNumbersOfLists

-- The space between a border and its text
on TestRtfSpaceInsideOfABorder
   local tText
   MakeFields
   set the text of field "From" to "one" & return & "two"
   set the borderWidth of line 1 of field "From" to 2
   set the padding of line 1 of field "From" to 5
   put the rtfText of field "From" into tText
   TestAssert "\brsp", "\brsp100" is in tText
   TestAssert "a border that is a line", "\box\brdrs\brdrw40" is in tText
   set the rtfText of field "To" to tText
   TestAssertIs "the padding again", the padding of line 1 of field "To", 5
   TestAssertIs "the border again", the borderWidth of line 1 of field "To", 2
   ShowDocument "\pard\box\brdrs\brdrw20\brsp60 a\par\pard b"
   TestAssertIs "as other programs write it", the padding of line 1 of field "To", 3
   TestAssertIs "for its paragraph only", the padding of line 2 of field "To", empty
   ShowDocument "\pard\box\brdrw20\brdsp60 a\par\pard b"
   TestAssertIs "as the engine wrote it before", the padding of line 1 of field "To", 3
end TestRtfSpaceInsideOfABorder

-- Word's lines are half a point thick unless they are asked to be thicker. That is less than a
-- pixel, so the paragraph has no border, and it has no space for one either
on TestRtfSpaceOfABorderThatIsNone
   MakeFields
   ShowDocument "\pard\brdrb\brdrs\brdrw10\brsp80 a\par\pard b"
   TestAssertIs "the border of a thin line", the borderWidth of line 1 of field "To", empty
   TestAssertIs "the padding of a thin line", the padding of line 1 of field "To", empty
   ShowDocument "\pard\brsp80 a\par\pard b"
   TestAssertIs "the padding without a line", the padding of line 1 of field "To", empty
   ShowDocument "\pard\brsp80\brdrs\brdrw20 a\par\pard b"
   TestAssertIs "the padding said before the line", the padding of line 1 of field "To", 4
   ShowDocument "{\pard\box\brdrs\brdrw20\brsp80 a\par}b\par c"
   TestAssertIs "the padding of a group", the padding of line 1 of field "To" & slash & the padding of line 2 of field "To", "4/"
   -- (The engine's own word for it has always counted by itself)
   ShowDocument "\pard\brdsp80 a\par\pard b"
   TestAssertIs "the padding as the engine wrote it before", the padding of line 1 of field "To", 4
end TestRtfSpaceOfABorderThatIsNone

-- A character by its number has others beside it, for programs that do not know it. They are
-- no text
on TestRtfLineAndParagraphSeparators
   MakeFields
   ShowDocument "a\u8232?b\u8233?c"
   TestAssertIs "one each", the text of field "To", "a" & return & "b" & return & "c"
   ShowDocument "\uc2 a\u8232?!b\u8233\'3f\'21c"
   TestAssertIs "two each", the text of field "To", "a" & return & "b" & return & "c"
   ShowDocument "\uc0 a\u8232 b\u8233 c"
   TestAssertIs "none", the text of field "To", "a" & return & "b" & return & "c"
end TestRtfLineAndParagraphSeparators

-- Lists as programs wrote them before Word 97: the first level is 1
on TestRtfListsFromBeforeWord97
   MakeFields
   ShowDocument "{\pntext x\tab}{\*\pn\pnlvl1\pndec{\pntxta.}}one\par {\pntext x\tab}{\*\pn\pnlvl2\pndec{\pntxta.}}two\par\pard three"
   TestAssertIs "by their levels", Lists("To"), "decimal:1/decimal:2/:/"
   ShowDocument "{\pntext x\tab}{\*\pn\pnlvlblt{\pntxtb\'b7}}one\par two\par\pard three"
   TestAssertIs "with bullets", Lists("To"), "disc:1/disc:1/:/"
end TestRtfListsFromBeforeWord97

-- RTF has half points. Where an inch has 96 pixels, a size of an odd number of them is between
-- two half points. It is written as the lower one, and read as a pixel less.
on TestRtfSizesOfText
   local tSize, tExpected, tDifferent
   MakeFields
   set the text of field "From" to "one"
   repeat with tSize = 8 to 99
      put tSize into tExpected
      if the platform is not "MacOS" then subtract tSize mod 2 from tExpected
      set the textSize of char 1 of field "From" to tSize
      set the rtfText of field "To" to the rtfText of field "From"
      if the effective textSize of char 1 of field "To" is not tExpected then
         put tSize & "=" & the effective textSize of char 1 of field "To" & space after tDifferent
      end if
   end repeat
   TestAssertIs "sizes that are others", tDifferent, empty
end TestRtfSizesOfText

-- A line of a list that has no number has a label without one, in the colours and the font of the text
on TestRtfLabelOfALineWithoutANumber
   local tText, tLabel
   MakeFields
   set the text of field "From" to "one" & return & "two"
   set the listStyle of line 1 of field "From" to "skip"
   put the rtfText of field "From" into tText
   put char offset("{\listtext", tText) to -1 of tText into tText
   put char 1 to offset("}", tText) of tText into tLabel
   delete char 1 to the number of chars of tLabel of tText
   repeat for each item tText in "\cb,\chcbpat,\b,\i"
      TestAssert "nothing that the text has not:" && tText, tText is not in tLabel
   end repeat
   set the rtfText of field "To" to the rtfText of field "From"
   TestAssertIs "the line again", the listStyle of line 1 of field "To", "skip"
end TestRtfLabelOfALineWithoutANumber

-- A link and a name that have the same text are two things, also side by side
on TestRtfALinkBesideAName
   MakeFields
   set the text of field "From" to "abcd"
   set the textStyle of char 2 of field "From" to "link"
   set the linkText of char 2 to 3 of field "From" to "there"
   set the textStyle of char 3 of field "From" to "bold"
   set the rtfText of field "To" to the rtfText of field "From"
   TestAssertIs "the link", the textStyle of char 2 of field "To" & slash & the linkText of char 2 of field "To", "link/there"
   TestAssertIs "the name", the textStyle of char 3 of field "To" & slash & the linkText of char 3 of field "To", "bold/there"
   TestAssertIs "the text", the text of field "To", "abcd"
end TestRtfALinkBesideAName
