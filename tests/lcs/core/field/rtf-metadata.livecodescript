script "CoreFieldRtfMetadata"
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
The metadata of lines and of characters and the linkText in RTF. That of a line was not in the
rtfText, and the others were written as they are: a quote, a brace, a backslash or a letter that
the system has no byte for cut them off or went missing.
*/

-- The stack with the fields is the default stack for the rest of the test
private command MakeFields
   create invisible stack "RtfMetadata"
   set the defaultStack to "RtfMetadata"
   create field "From"
   create field "To"
end MakeFields

on TestTeardown
   if there is a stack "RtfMetadata" then
      delete stack "RtfMetadata"
   end if
end TestTeardown

private command ShowDocument pBody
   replace "`" with quote in pBody
   set the rtfText of field "To" to "{\rtf1\ansi" & return & pBody & "}"
end ShowDocument

-- The metadata of each line of the field
private function Notes pField
   local tLine, tNotes
   repeat with tLine = 1 to the number of lines of field pField
      put the metadata of line tLine of field pField & slash after tNotes
   end repeat
   return tNotes
end Notes

-- A text with all that RTF or a field's instruction takes for something else
private function AnyLetters
   return "a `b` {c} \d \\e \`f\" & tab & "g" & return & "h" & numToCodepoint(233) & numToCodepoint(960) & numToCodepoint(0xFB01) & \
         numToCodepoint(0x1F600) & numToCodepoint(133) & numToCodepoint(127) & numToCodepoint(8364) & " i ? "
end AnyLetters

-- The htmlText without the fonts: the rtfText has one for each character
private function Html pField
   return replaceText(the htmlText of field pField, "<font[^>]*>|</font>", empty)
end Html

on TestRtfMetadataOfLines
   local tText
   MakeFields
   set the text of field "From" to "one" & return & "two" & return & return & "four" & return & "five"
   set the metadata of line 1 of field "From" to "first"
   set the metadata of line 3 of field "From" to "nothing here"
   set the metadata of line 4 of field "From" to "fourth"
   set the textStyle of char 2 of line 4 of field "From" to "bold"
   set the listStyle of line 4 of field "From" to "decimal"
   set the metadata of char 3 to 4 of line 4 of field "From" to "ur"
   put the rtfText of field "From" into tText
   TestAssert "in a group that other programs pass over", "{\*\oxtlinemetadata first}" is in tText
   set the rtfText of field "To" to tText
   TestAssertIs "the text", the text of field "To", the text of field "From"
   TestAssertIs "each line's own", Notes("To"), "first//nothing here/fourth//"
   TestAssertIs "beside that of characters", the metadata of char 3 of line 4 of field "To", "ur"
   TestAssertIs "and the line's other settings", the listStyle of line 4 of field "To", "decimal"
   TestAssertIs "all that the htmlText says", Html("To"), Html("From")
end TestRtfMetadataOfLines

on TestRtfMetadataOfALastLineWithoutText
   MakeFields
   set the htmlText of field "From" to "<p>one</p><p metadata='end'></p>"
   set the rtfText of field "To" to the rtfText of field "From"
   TestAssertIs "two lines", Html("To"), Html("From")
   set the htmlText of field "From" to "<p metadata='all'></p>"
   set the rtfText of field "To" to the rtfText of field "From"
   TestAssertIs "one line", Html("To"), Html("From")
end TestRtfMetadataOfALastLineWithoutText

on TestRtfMetadataOfAnyLetters
   local tNote
   MakeFields
   put AnyLetters() into tNote
   replace "`" with quote in tNote
   set the text of field "From" to "one" & return & "two" & return & "three" & return & "four"
   set the metadata of line 1 of field "From" to tNote
   set the metadata of word 1 of line 2 of field "From" to tNote
   set the linkText of word 1 of line 3 of field "From" to tNote
   set the linkText of word 1 of line 4 of field "From" to tNote
   set the textStyle of word 1 of line 4 of field "From" to "link"
   set the rtfText of field "To" to the rtfText of field "From"
   TestAssertIs "the text", the text of field "To", the text of field "From"
   TestAssert "of a line", the metadata of line 1 of field "To" is tNote
   TestAssert "of characters", the metadata of char 2 of line 2 of field "To" is tNote
   TestAssert "a linkText", the linkText of char 2 of line 3 of field "To" is tNote
   TestAssert "a linkText that looks like one", the linkText of char 2 of line 4 of field "To" is tNote
   TestAssertIs "which still does", the textStyle of char 2 of line 4 of field "To", "link"
end TestRtfMetadataOfAnyLetters

-- Each word belongs to the line that it stands in
on TestRtfMetadataByHand
   MakeFields
   ShowDocument "{\*\oxtlinemetadata a\'e9\u960?\{}one\par two\par {\b {\*\oxtlinemetadata b}three}\par\pard four"
   TestAssertIs "the line's own", Notes("To"), "a" & numToCodepoint(233) & numToCodepoint(960) & "{//b//"
   ShowDocument "{\*\oxtlinemetadata a}{\*\oxtlinemetadata b}one\par {\*\oxtlinemetadata }two"
   TestAssertIs "the last one counts", Notes("To"), "b//"
   ShowDocument "{\*\oxtlinemetadata a}one\line two\par three"
   TestAssertIs "both lines of one paragraph", Notes("To"), "a/a//"
   ShowDocument "\pard {\field{\*\fldinst LCLINEMETADATA `about`}{\fldrslt one}}\par two"
   TestAssertIs "as a field, as the engine knew it before", Notes("To"), "about//"
end TestRtfMetadataByHand

-- Links as other programs write them, and as the engine wrote them before
on TestRtfLinksOfOtherPrograms
   MakeFields
   ShowDocument "{\field{\*\fldinst{HYPERLINK `C:\\\\My Files\\\\a.txt` \\o `a tip`}}{\fldrslt one}}"
   TestAssertIs "a backslash is written twice", the linkText of char 1 of field "To", "C:\My Files\a.txt"
   ShowDocument "{\field{\*\fldinst{HYPERLINK `C:\\My Files\\`}}{\fldrslt one}}"
   TestAssertIs "or once", the linkText of char 1 of field "To", "C:\My Files\"
   ShowDocument "{\field{\*\fldinst{HYPERLINK `http://example.com/\'fc\u1078?\uc2\u1078??`}}{\fldrslt one}}"
   TestAssert "letters by their numbers", the linkText of char 1 of field "To" is \
         "http://example.com/" & numToCodepoint(252) & numToCodepoint(1078) & numToCodepoint(1078)
   set the rtfText of field "To" to "{\rtf1\ansi\ansicpg1251{\field{\*\fldinst{HYPERLINK " & quote & "\'e9" & quote & "}}{\fldrslt one}}}"
   TestAssert "in the document's code page", the linkText of char 1 of field "To" is numToCodepoint(1081)
   set the rtfText of field "To" to "{\rtf1\ansi{\fonttbl{\f0\fcharset0 A;}{\f1\fcharset204 B;}}\f0{\field{\*\fldinst{\f1 HYPERLINK " & \
         quote & "\'e9" & quote & "}}{\fldrslt one}}}"
   TestAssert "in that of its font", the linkText of char 1 of field "To" is numToCodepoint(1081)
   ShowDocument "a{\field{\*\fldinst{HYPERLINK noQuotes}}{\fldrslt b}}{\field{\*\fldinst{HYPERLINK `open}}{\fldrslt c}}"
   TestAssertIs "without quotes", the linkText of char 1 to 3 of field "To", empty
   TestAssertIs "but with its text", the text of field "To", "abc"
end TestRtfLinksOfOtherPrograms
