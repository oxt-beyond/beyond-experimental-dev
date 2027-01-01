script "CoreFieldRtfDocuments"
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
Text in RTF as other programs write it: word processors, browsers and the clipboard. What the
words of RTF mean is in its specification (Microsoft, version 1.9.1), and so are the forms of
lists from before Word 97 and from after it. Each test gives a field such a text and asks the
field what it got.
*/

on TestTeardown
   if there is a stack "RtfDocuments" then
      delete stack "RtfDocuments"
   end if
end TestTeardown

-- The stack with the field is the default stack for the rest of the test
private command MakePage
   create stack "RtfDocuments"
   set the defaultStack to "RtfDocuments"
   create field "Page"
end MakePage

-- The field gets a document in RTF: its head, and its text
private command ShowDocument pText, pHead
   -- (a space ends a word of RTF, and after a brace it is a letter)
   if pHead ends with "}" then
      set the rtfText of field "Page" to "{\rtf1" & pHead & pText & "}"
   else
      set the rtfText of field "Page" to "{\rtf1" & pHead & " " & pText & "}"
   end if
end ShowDocument

-- What the field says of each of its lines
private function OfLines pProperty
   local tResult, tLine
   repeat with tLine = 1 to the number of lines of field "Page"
      put the pProperty of line tLine of field "Page" & slash after tResult
   end repeat
   return char 1 to -2 of tResult
end OfLines

-- The characters of the field's text by their numbers in Unicode, those of ASCII as they are
private function TextWithNumbers
   local tResult, tChar
   repeat for each codepoint tChar in the text of field "Page"
      if codepointToNum(tChar) < 128 then
         put tChar after tResult
      else
         put "<" & codepointToNum(tChar) & ">" after tResult
      end if
   end repeat
   return tResult
end TextWithNumbers

on TestRtfCharacters
   MakePage
   ShowDocument "a\{b\}c\\d", "\ansi"
   TestAssertIs "braces and a backslash", the text of field "Page", "a{b}c\d"
   ShowDocument "\bullet \lquote a\rquote \ldblquote b\rdblquote ", "\ansi"
   TestAssertIs "a bullet and quotation marks by their names", TextWithNumbers(), "<8226><8216>a<8217><8220>b<8221>"
   ShowDocument "a\tab b\line c\par d", "\ansi"
   TestAssertIs "a tab, a line end and a paragraph end", the text of field "Page", "a" & tab & "b" & return & "c" & return & "d"
   ShowDocument "a\par\par b", "\ansi"
   TestAssertIs "an empty paragraph", the text of field "Page", "a" & return & return & "b"
   ShowDocument "one\" & return & "two", "\ansi"
   TestAssertIs "a backslash before a line end is a paragraph end", the text of field "Page", "one" & return & "two"
   ShowDocument "one" & return & "two", "\ansi"
   TestAssertIs "a line end of the file is nothing", the text of field "Page", "onetwo"
   ShowDocument "a\u8232 b\u8233 c", "\ansi\uc0"
   TestAssertIs "the line separator and the paragraph separator", the text of field "Page", "a" & return & "b" & return & "c"
   ShowDocument "a\cell b\cell\row c\cell\tab d\cell\u937?\row e", "\ansi\uc1"
   TestAssertIs "the cells of a table", TextWithNumbers(), "a" & tab & "b" & return & "c" & tab & tab & "d" & tab & "<937>" & return & "e"
   ShowDocument "a{\*\unheardof b{\b c}}d{\pict\wmetafile8 0102}e{\info{\author f}}g{\header h}i", "\ansi"
   TestAssertIs "what is not part of the text", the text of field "Page", "adegi"
   ShowDocument "a\bin3 {{}b", "\ansi"
   TestAssertIs "bytes that are no RTF", char 1 of the text of field "Page", "a"
end TestRtfCharacters

on TestRtfEncodings
   MakePage
   -- (the letter with the number 233 of each of them)
   local tCase
   repeat for each item tCase in "\ansi=233,\mac=200,\pc=920,\pca=218,\ansi\ansicpg1252=233,\ansi\ansicpg1251=1081,\ansi\ansicpg1253=953,\ansi\ansicpg437=920"
      set the itemDelimiter to "="
      ShowDocument "\'e9", item 1 of tCase
      if item 1 of tCase is "\pca" and the platform is "MacOS" then
         TestAssertBroken "a letter of pca", TextWithNumbers() is "<218>", "a Mac takes the code page 850 for 437"
      else
         TestAssertIs "a letter of" && char 2 to -1 of item 1 of tCase, TextWithNumbers(), "<" & item 2 of tCase & ">"
      end if
      set the itemDelimiter to comma
   end repeat
   -- A font has an encoding too
   repeat for each item tCase in "0=233,77=200,161=953,162=233,163=233,177=1497,178=233,186=233,204=1081,222=3657,238=233,254=920"
      set the itemDelimiter to "="
      ShowDocument "\f1\'e9", "\ansi\deff0{\fonttbl{\f0\fnil\fcharset0 First;}{\f1\fnil\fcharset" & item 1 of tCase && "Second;}}"
      TestAssertIs "a letter of a font with the character set" && item 1 of tCase, TextWithNumbers(), "<" & item 2 of tCase & ">"
      set the itemDelimiter to comma
   end repeat
   -- Thai: its first letter and its last, and the signs that Windows has with them
   ShowDocument "\f1\'a1\'fb\'80\'85\'93\'97", "\ansi\deff0{\fonttbl{\f0\fnil\fcharset0 First;}{\f1\fnil\fcharset222 Second;}}"
   TestAssertIs "letters of Thai", TextWithNumbers(), "<3585><3675><8364><8230><8220><8212>"
   -- Two bytes that are one letter. (The second is a number in a circle, one of
   -- the letters that Windows added to those of Japan's standard)
   repeat for each item tCase in "128=82A0=12354,128=8740=9312,129=B0A1=44032,134=B0A1=21834,136=A440=19968"
      set the itemDelimiter to "="
      ShowDocument "\f1\'" & char 1 to 2 of item 2 of tCase & "\'" & char 3 to 4 of item 2 of tCase, \
            "\ansi\deff0{\fonttbl{\f0\fnil\fcharset0 First;}{\f1\fnil\fcharset" & item 1 of tCase && "Second;}}"
      TestAssertIs "a letter of two bytes, character set" && item 1 of tCase, TextWithNumbers(), "<" & item 3 of tCase & ">"
      set the itemDelimiter to comma
   end repeat
   -- What stands for a letter of Unicode in a program that does not know it
   ShowDocument "\u937?a\uc2\u937??b\uc0\u937c", "\ansi\uc1"
   TestAssertIs "letters of Unicode", TextWithNumbers(), "<937>a<937>b<937>c"
   ShowDocument "\u-10179?\u-8704?", "\ansi\uc1"
   TestAssertIs "a letter of two halves, with their numbers below 0", TextWithNumbers(), "<128512>"
end TestRtfEncodings

on TestRtfStyles
   MakePage
   local tCase, tStyle
   repeat for each item tCase in "b=bold,i=italic,ul=underline,strike=strikeout"
      set the itemDelimiter to "="
      ShowDocument "a\" & item 1 of tCase && "b\" & item 1 of tCase & "0 c", "\ansi"
      TestAssertIs item 2 of tCase && "begins", the textStyle of char 2 of field "Page", item 2 of tCase
      put the textStyle of char 3 of field "Page" into tStyle
      TestAssert item 2 of tCase && "ends", tStyle is empty or tStyle is "plain"
      set the itemDelimiter to comma
   end repeat
   ShowDocument "\b\i a\plain b", "\ansi"
   TestAssertIs "two styles at once", the textStyle of char 1 of field "Page", "bold,italic"
   put the textStyle of char 2 of field "Page" into tStyle
   TestAssert "no style any more", tStyle is empty or tStyle is "plain"
   ShowDocument "\ul a\ulnone b", "\ansi"
   TestAssertIs "underlined", the textStyle of char 1 of field "Page", "underline"
   TestAssert "not underlined any more", the textStyle of char 2 of field "Page" is not "underline"
   ShowDocument "{\b a}b", "\ansi"
   TestAssertIs "a style in braces", the textStyle of char 1 of field "Page", "bold"
   TestAssert "it ends with them", the textStyle of char 2 of field "Page" is not "bold"
   ShowDocument "a{\super b}c{\sub d}e{\up6 f}{\dn6 g}", "\ansi"
   TestAssert "above the line", the textShift of char 2 of field "Page" < 0
   TestAssert "below the line", the textShift of char 4 of field "Page" > 0
   TestAssert "raised", the textShift of char 6 of field "Page" < 0
   TestAssert "lowered", the textShift of char 7 of field "Page" > 0
   TestAssert "on the line", the textShift of char 3 of field "Page" is empty or the textShift of char 3 of field "Page" is 0
end TestRtfStyles

on TestRtfFontsAndColors
   MakePage
   ShowDocument "\f0\fs24 a\f1\fs48 b", "\ansi\deff0{\fonttbl{\f0\fswiss\fcharset0 Arial;}{\f1{\*\panose 02}\froman Courier New;}}"
   TestAssertIs "the font of the first", the textFont of char 1 of field "Page", "Arial"
   TestAssertIs "the font of the second", the textFont of char 2 of field "Page", "Courier New"
   TestAssertIs "one size is twice the other", the textSize of char 2 of field "Page", 2 * the textSize of char 1 of field "Page"

   ShowDocument "\cf1 a\cf2\highlight3 b\cf0\highlight0 c\cf1\cb2 d\chcbpat3 e", \
         "\ansi{\colortbl;\red255\green0\blue0;\red0\green128\blue0;\red0\green0\blue255;}"
   TestAssertIs "the first colour", the foregroundColor of char 1 of field "Page", "255,0,0"
   TestAssertIs "the second", the foregroundColor of char 2 of field "Page", "0,128,0"
   TestAssertIs "the third is behind it", the backgroundColor of char 2 of field "Page", "0,0,255"
   TestAssertIs "no colour of its own", the foregroundColor of char 3 of field "Page", empty
   TestAssertIs "nor behind it", the backgroundColor of char 3 of field "Page", empty
   TestAssertIs "a colour behind it, by its second name", the backgroundColor of char 4 of field "Page", "0,128,0"
   TestAssertIs "and by its third", the backgroundColor of char 5 of field "Page", "0,0,255"
end TestRtfFontsAndColors

on TestRtfParagraphs
   MakePage
   local tHead
   put "\ansi{\colortbl;\red255\green0\blue255;\red0\green128\blue0;}" into tHead
   ShowDocument "\pard\qc a\par\pard\qr b\par\pard\ql c\par\pard\qc d\par\pard e", tHead
   TestAssertIs "how lines are aligned", OfLines("textAlign"), "center/right//center/"
   ShowDocument "\pard\li400\ri200 a\par\pard\fi300 b\par\pard c", tHead
   TestAssertIs "space on the left, in twentieths of a point", OfLines("leftIndent"), "20//"
   TestAssertIs "and on the right", OfLines("rightIndent"), "10//"
   TestAssertIs "before the first line", OfLines("firstIndent"), "/15/"
   ShowDocument "\pard\sb200\sa100 a\par\pard b", tHead
   TestAssertIs "space above", OfLines("spaceAbove"), "10/"
   TestAssertIs "and below", OfLines("spaceBelow"), "5/"
   ShowDocument "\pard\cbpat1\brdrw40\brdrcf2 a\par\pard b", tHead
   TestAssertIs "a colour behind a paragraph", OfLines("backgroundColor"), "255,0,255/"
   TestAssertIs "a line around it", OfLines("borderWidth"), "2/"
   TestAssertIs "of this colour", OfLines("borderColor"), "0,128,0/"
   set the text of field "Page" to "one" & return & "two"
   set the borderWidth of line 1 of field "Page" to 2
   set the padding of line 1 of field "Page" to 3
   set the rtfText of field "Page" to the rtfText of field "Page"
   TestAssertIs "space in it, as a field writes it", OfLines("padding"), "3/"
end TestRtfParagraphs

on TestRtfLinksAndMetadata
   MakePage
   ShowDocument "a{\field{\*\fldinst{HYPERLINK " & quote & "https://openxtalk.org" & quote & "}}{\fldrslt{b}}}c", "\ansi"
   TestAssertIs "a link's text", the text of field "Page", "abc"
   TestAssertIs "where it goes", the linkText of char 2 of field "Page", "https://openxtalk.org"
   TestAssertIs "it is a link", the textStyle of char 2 of field "Page", "link"
   TestAssertIs "what is beside it is none", the linkText of char 1 of field "Page", empty

   local tField
   -- What a field writes of its own properties into RTF
   set the text of field "Page" to "one two three" & return & "four"
   set the linkText of word 1 of field "Page" to "the anchor"
   set the metadata of word 2 of field "Page" to "about two"
   put the rtfText of field "Page" into tField
   set the text of field "Page" to empty
   set the rtfText of field "Page" to tField
   TestAssertIs "the text again", the text of field "Page", "one two three" & return & "four"
   TestAssertIs "an anchor again", the linkText of word 1 of field "Page", "the anchor"
   TestAssertIs "metadata again", the metadata of word 2 of field "Page", "about two"
   ShowDocument "{\field{\*\fldinst{LCLINEMETADATA " & quote & "about the line" & quote & "}}{\fldrslt{a}}}b", "\ansi"
   TestAssertIs "what a line is about", the metadata of line 1 of field "Page", "about the line"

   ShowDocument "a{\field{\*\fldinst{PAGE}}{\fldrslt{7}}}c{\field{\*\fldinst{HYPERLINK noQuotes}}{\fldrslt{d}}}{\field{\*\fldinst{HYPERLINK " & quote & "open}}{\fldrslt{e}}}", "\ansi"
   TestAssertIs "fields that are no links", the text of field "Page", "a7cde"
   TestAssertIs "have none", the linkText of char 2 of field "Page" & the linkText of char 4 of field "Page", empty
end TestRtfLinksAndMetadata

-- Lists as Word 6 wrote them, and programs still do beside the others
on TestRtfOldLists
   MakePage
   local tCase
   repeat for each item tCase in "\pnlvlblt=disc,\pnlvlbody=decimal,\pnlvl1\pndec=decimal,\pnlvl1\pnlcltr=lower latin,\pnlvl1\pnlcrm=lower roman,\pnlvl1\pnucltr=upper latin,\pnlvl1\pnucrm=upper roman"
      set the itemDelimiter to "="
      ShowDocument "{\pntext x\tab}{\*\pn" & item 1 of tCase & "{\pntxta.}}one\par two\par\pard three", "\ansi"
      TestAssertIs "the text of a list with" && item 2 of tCase, the text of field "Page", "one" & return & "two" & return & "three"
      TestAssertIs "a list with" && item 2 of tCase, OfLines("listStyle"), item 2 of tCase & slash & item 2 of tCase & slash
      set the itemDelimiter to comma
   end repeat
   repeat for each item tCase in "\'b7=disc,\u8226?=disc,\u9702?=circle,\u9642?=square,\'95=disc"
      set the itemDelimiter to "="
      ShowDocument "{\*\pn\pnlvlblt{\pntxtb" && item 1 of tCase & "}}one\par\pard two", "\ansi\uc1"
      TestAssertIs "the bullet" && char 2 to -1 of item 1 of tCase, OfLines("listStyle"), item 2 of tCase & slash
      set the itemDelimiter to comma
   end repeat
end TestRtfOldLists

-- Lists as Word 97 and everything after it write them: what they look like is in a table
on TestRtfLists
   MakePage
   local tHead, tFormats, tLevel, tIndex
   put "\ansi\uc1{\*\listtable" into tHead
   put "0,1,2,3,4,22,23" into tFormats
   repeat with tIndex = 1 to the number of items of tFormats
      put "{\list\listtemplateid" & tIndex & "{\listlevel\levelnfc" & item tIndex of tFormats & "{\leveltext\'02\'00.;}}" & \
            "{\listlevel\levelnfc4{\leveltext\'02\'01.;}}\listid" & 100 + tIndex & "}" after tHead
   end repeat
   -- (one with bullets: their letters say which)
   put "{\list{\listlevel\levelnfc23{\leveltext\'01\u8226?;}}{\listlevel\levelnfc23{\leveltext\'01\u9702?;}}{\listlevel\levelnfc23{\leveltext\'01\u9642?;}}\listid200}}" after tHead
   put "{\*\listoverridetable" after tHead
   repeat with tIndex = 1 to the number of items of tFormats
      put "{\listoverride\listid" & 100 + tIndex & "\listoverridecount0\ls" & tIndex & "}" after tHead
   end repeat
   put "{\listoverride\listid200\listoverridecount0\ls20}}" after tHead

   local tStyles
   put "decimal,upper roman,lower roman,upper latin,lower latin,decimal" into tStyles
   repeat with tIndex = 1 to the number of items of tStyles
      ShowDocument "\pard{\listtext 1.\tab}\ls" & tIndex & "\ilvl0 one\par{\listtext a.\tab}\ls" & tIndex & "\ilvl1 two\par\pard three", tHead
      TestAssertIs "the text of list" && tIndex, the text of field "Page", "one" & return & "two" & return & "three"
      TestAssertIs "the style of list" && tIndex, OfLines("listStyle"), item tIndex of tStyles & "/lower latin/"
      TestAssertIs "its levels", OfLines("listDepth"), "1/2/"
   end repeat
   ShowDocument "\pard{\listtext\'b7\tab}\ls20\ilvl0 one\par{\listtext\u9702?\tab}\ls20\ilvl1 two\par{\listtext x\tab}\ls20\ilvl2 three\par\pard four", tHead
   TestAssertIs "the text of a list with bullets", the text of field "Page", "one" & return & "two" & return & "three" & return & "four"
   TestAssertIs "its bullets", OfLines("listStyle"), "disc/circle/square/"
   ShowDocument "\pard\ls77 one\par\pard two", tHead
   TestAssertIs "a list that is in no table", the text of field "Page", "one" & return & "two"
end TestRtfLists

-- What is broken is read as far as it goes, and no further
on TestRtfDamaged
   MakePage
   local tCase, tText
   repeat for each item tCase in "a\,a\',a\'4,a\'zz,a}}}b,a{{{,a\bin99999999 b,a\u,a\bin0 b,a\bin-5 b,a\thiswordislongerthananyotherthatrtfeverhad b,a\b123456789012345678901234567890 c"
      set the text of field "Page" to "before"
      try
         ShowDocument tCase, "\ansi"
         put the text of field "Page" into tText
         TestAssert "the field has a text after" && char 2 to -1 of tCase, tText is empty or char 1 of tText is among the chars of "ab"
      catch tText
         TestDiagnostic "error for" && tCase & ":" && line 1 of tText
      end try
   end repeat
   set the rtfText of field "Page" to "no rtf at all"
   TestAssertIs "text that is no RTF", the text of field "Page", "no rtf at all"
end TestRtfDamaged
