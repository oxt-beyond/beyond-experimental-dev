script "CoreFieldRtfText"
-- Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
-- (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
-- Seth Morrow (2026); its Git history and CHANGELOG.md say what changed.

/*
Copyright (C) 2015 LiveCode Ltd.

This file is part of LiveCode.

LiveCode is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

LiveCode is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with LiveCode.  If not see <http://www.gnu.org/licenses/>.  */

local sLinkStart, sLinkEnd
local sMetadataStart, sMetadataEnd
local sBGColourStart, sBGColourEnd

private command createField
   create field "input"
   
   // Sets the indexes
   put 0 into sLinkStart
   put 0 into sLinkEnd
   put 0 into sMetadataStart
   put 0 into sMetadataEnd
   put 0 into sBGColourStart
   put 0 into sBGColourEnd
   
   put "Some text in a field" into field "input"
end createField

private command setBackgroundColour pStart, pEnd
   put pStart into sBGColourStart
   put pEnd into sBGColourEnd
   set the backgroundcolor of char pStart to pEnd of field "input" to "255,0,0"
end setBackgroundColour

private function checkBGColour
   if sBGColourStart is 0 then
      return true
   else
      return (the backgroundcolor of char sBGColourStart to sBGColourEnd of field "input" is "255,0,0")
   end if
end checkBGColour

private command setMetadata pStart, pEnd
   put pStart into sMetadataStart
   put pEnd into sMetadataEnd
   set the metadata of char pStart to pEnd of field "input" to "foo"
end setMetadata

private function checkMetadata
   if sMetadataStart is 0 then
      return true
   else
      return (the metadata of char sMetadataStart to sMetadataEnd of field "input" is "foo")
   end if
end checkMetadata

private command setLink pStart, pEnd
   put pStart into sLinkStart
   put pEnd into sLinkEnd
   set the textStyle of char pStart to pEnd of field "input" to link
   set the linkText of char pStart to pEnd of field "input" to "www.livecode.com"
end setLink

private function checkLink
   if sLinkStart is 0 then
      return true
   else
      return (the textstyle of char sLinkStart to sLinkEnd of field "input" is link \
            and the linkText of char sLinkStart to sLinkEnd of field "input" is "www.livecode.com")
   end if
end checkLink

// Test the RTF export of the field.
// We set the rtftext of the field to its RTF text - all the styles should be kept
private command testRtfExport pMessage
   set the rtfText of field "input" to the rtfText of field "input"   
   testAssert "RTF export:" && pMessage, checkBGColour() and checkMetadata() and checkLink()
end testRtfExport


////////////////////////////////////////////////////////////////////////////////
// Tests
////////////////////////////////////////////////////////////////////////////////

-- OXT-Beyond: these run on the web too, whose engine reads the text of
-- RTF in its code page (LiveCode's bug 16545)
on TestSetup
end TestSetup

// Test backgroundColour on its own
on TestRtfExportWithBackgroundColour
   createField
   setBackgroundColour 6,12
   
   testRtfExport "backgroundColour"
end TestRtfExportWithBackgroundColour

// test Link on its own
on TestRtfExportWithLink
   createField
   
   setLink 6,12
   
   testRtfExport "link"
end TestRtfExportWithLink

// Test Metadata on its own
on TestRtfExportWithMetadata
   createField
   setMetadata 6,12
   
   testRtfExport "metadata"
end TestRtfExportWithMetadata

// test background with link - overlapping
on TestRtfExportWithBackgroundColourAndLink
   createField
   
   setBackgroundColour 6,12
   setLink 11,14
   
   testRtfExport "BackgroundColour and link - overlapping"
end TestRtfExportWithBackgroundColourAndLink

// test backgroundColour with link - overlapping
on TestRtfExportWithLinkAndBackgroundColour
   createField
   
   setLink 6,12
   setBackgroundColour 11,14
   
   testRtfExport "Link and backgroundColour - overlapping"
end TestRtfExportWithLinkAndBackgroundColour

// test backgroundColour with link - same chars
on TestRtfExportWithLinkPlusBackgroundColour
   createField
   
   setLink 6,12
   setBackgroundColour 6,12
   
   testRtfExport "Link and backgroundColour - same range"
end TestRtfExportWithLinkPlusBackgroundColour

// test background with link - same chars
on TestRtfExportWithLinkInBackgroundColour
   createField
   
   setBackgroundColour 6,14
   setLink 11,12
   
   testRtfExport "Link in backgroundColour"
end TestRtfExportWithLinkInBackgroundColour

// test background with link - same chars
on TestRtfExportWithBackgroundColourInLink
   createField
   
   setLink 6,14
   setBackgroundColour 11,12
   
   testRtfExport "BackgroundColour in link"
end TestRtfExportWithBackgroundColourInLink

////////////////////

// test metadata with link - overlapping
on TestRtfExportWithMetadataAndLink
   createField
   
   setMetadata 6,12
   setLink 11,14
   
   testRtfExport "Metadata and link - overlapping"
end TestRtfExportWithMetadataAndLink

// test Metadata with link - overlapping
on TestRtfExportWithLinkAndMetadata
   createField
   
   setLink 6,12
   setMetadata 11,14
   
   testRtfExport "Link and Metadata - overlapping"
end TestRtfExportWithLinkAndMetadata

// test Metadata with link - same chars
on TestRtfExportWithLinkPlusMetadata
   createField
   
   setLink 6,12
   setMetadata 6,12
   
   testRtfExport "Link and Metadata - same range"
end TestRtfExportWithLinkPlusMetadata

// test background with link - same chars
on TestRtfExportWithLinkInMetadata
   createField
   
   setMetadata 6,14
   setLink 11,12
   
   testRtfExport "Link in Metadata"
end TestRtfExportWithLinkInMetadata

// test background with link - same chars
on TestRtfExportWithMetadataInLink
   createField
   
   setLink 6,14
   setMetadata 11,12
   
   testRtfExport "Metadata in link"
end TestRtfExportWithMetadataInLink

///////////////////

// test background with Metadata - overlapping
on TestRtfExportWithBackgroundColourAndMetadata
   createField
   setBackgroundColour 6,12
   setMetadata 11,14
   
   testRtfExport "BackgroundColour and Metadata - overlapping"
end TestRtfExportWithBackgroundColourAndMetadata

// test backgroundColour with Metadata - overlapping
on TestRtfExportWithMetadataAndBackgroundColour
   createField
   
   setMetadata 6,12
   setBackgroundColour 11,14
   
   testRtfExport "Metadata and backgroundColour - overlapping"
end TestRtfExportWithMetadataAndBackgroundColour

// test backgroundColour with Metadata - same chars
on TestRtfExportWithMetadataPlusBackgroundColour
   createField
   
   setMetadata 6,12
   setBackgroundColour 6,12
   
   testRtfExport "Metadata and backgroundColour - same range"
end TestRtfExportWithMetadataPlusBackgroundColour

// test background with Metadata - same chars
on TestRtfExportWithMetadataInBackgroundColour
   createField
   
   setBackgroundColour 6,14
   setMetadata 11,12
   
   testRtfExport "Metadata in backgroundColour"
end TestRtfExportWithMetadataInBackgroundColour

// test background with Metadata - same chars
on TestRtfExportWithBackgroundColourInMetadata
   createField
   
   setMetadata 6,14
   setBackgroundColour 11,12
   
   testRtfExport "BackgroundColour in Metadata"
end TestRtfExportWithBackgroundColourInMetadata

///////////////////

on TestRtfExportWithBackgroundColourInLinkInMetadata
   createField
   
   setMetadata 1,-1
   setLink 6,14
   setBackgroundColour 11,12
   
   testRtfExport "BackgroundColour in Link in Metadata"
end TestRtfExportWithBackgroundColourInLinkInMetadata

on TestRtfExportWithBackgroundColourAndLinkAndMetadata
   createField
   
   setMetadata 1,12
   setLink 6,14
   setBackgroundColour 11,-1
   
   testRtfExport "Metadata and link and backgroundcolour - overlapping"
end TestRtfExportWithBackgroundColourAndLinkAndMetadata

on TestRtfExportWithBackgroundColourPlusLinkPlusMetadata
   createField
   
   setMetadata 6,-1
   setLink 6,-1
   setBackgroundColour 6,-1
   
   testRtfExport "BackgroundColour plus Link plus Metadata - same range"
end TestRtfExportWithBackgroundColourPlusLinkPlusMetadata

private function _TextOfRtf pRtf
   if there is not a field "input" then
      create field "input"
   end if
   set the rtfText of field "input" to pRtf
   return the text of field "input"
end _TextOfRtf

private function _Letters pNumbers
   local tLetters, tNumber
   repeat for each item tNumber in pNumbers
      put numToCodepoint(tNumber) after tLetters
   end repeat
   return tLetters
end _Letters

-- OXT-Beyond: the characters of what RTF calls complex scripts (Ethiopic, Hebrew,
-- Arabic, Thai, Hindi and others) have a font, a size, bold and italic of their own
-- in it: \af, \afs, \ab and \ai. The engine wrote only those of the other scripts, and
-- LibreOffice showed such text in its own font and size.
on TestRtfOfComplexScripts
   local tName, tLetters, tRtf, tFont, tSize, tComplexFont, tComplexSize
   create field "input"
   repeat for each item tName in "Ethiopic,Hebrew,Arabic,Thai,Hindi,Old South Arabian"
      switch tName
         case "Ethiopic"
            put _Letters("0x1200,0x1208,0x1210") into tLetters
            break
         case "Hebrew"
            put _Letters("0x5D0,0x5D1,0x5D2") into tLetters
            break
         case "Arabic"
            put _Letters("0x645,0x631,0x62D") into tLetters
            break
         case "Thai"
            put _Letters("0xE01,0xE02,0xE04") into tLetters
            break
         case "Hindi"
            put _Letters("0x915,0x916,0x917") into tLetters
            break
         case "Old South Arabian"
            put _Letters("0x10A60,0x10A61") into tLetters
            break
      end switch
      set the text of field "input" to "Go" && tLetters
      set the textSize of word 2 of field "input" to 36
      put the rtfText of field "input" into tRtf

      put empty into tComplexSize
      get matchText(tRtf, "\\fs([0-9]+) \\rtlch\\af([0-9]+)\\afs([0-9]+)\\ltrch \\u", tSize, tComplexFont, tComplexSize)
      TestAssert tName && "has its size", tComplexSize is a number and tComplexSize is tSize
      get matchText(tRtf, "\\pard \\f([0-9]+) ", tFont)
      TestAssert tName && "has its font", tFont is a number and tComplexFont is tFont

      set the rtfText of field "input" to tRtf
      TestAssertIs tName && "is read as it was written", the text of field "input", "Go" && tLetters
      TestAssertIs tName && "has the size that it had", the textSize of word 2 of field "input", 36
      -- (the first time, the table of colors grows)
      put the rtfText of field "input" into tRtf
      set the rtfText of field "input" to tRtf
      TestAssertIs tName && "is the same once more", the rtfText of field "input", tRtf
   end repeat
end TestRtfOfComplexScripts

on TestRtfOfComplexScriptsWithStyles
   local tRtf, tEthiopic
   put _Letters("0x1200,0x1208,0x1210") into tEthiopic
   create field "input"
   set the text of field "input" to tEthiopic && tEthiopic && tEthiopic && "Go" && tEthiopic
   set the textStyle of word 2 of field "input" to "bold"
   set the textStyle of word 3 of field "input" to "italic"
   put the rtfText of field "input" into tRtf
   TestAssert "bold", tRtf contains "\b \rtlch\ab\ltrch "
   TestAssert "italic after bold", matchText(tRtf, "\\rtlch\\ai\\ab0\\ltrch ") or matchText(tRtf, "\\rtlch\\ai\\ltrch ")
   TestAssert "plain again", tRtf contains "\rtlch\ai0\ltrch "
   set the rtfText of field "input" to tRtf
   TestAssertIs "bold is read", the textStyle of word 2 of field "input", "bold"
   TestAssertIs "italic is read", the textStyle of word 3 of field "input", "italic"

   -- in the group that a background colour makes, and after it
   set the text of field "input" to tEthiopic & tEthiopic & tEthiopic
   set the backgroundColor of char 4 to 6 of field "input" to "255,0,0"
   set the textSize of char 4 to 6 of field "input" to 36
   put the rtfText of field "input" into tRtf
   set the rtfText of field "input" to tRtf
   TestAssertIs "a colour behind the text", the backgroundColor of char 4 to 6 of field "input", "255,0,0"
   TestAssertIs "its size", the textSize of char 4 to 6 of field "input", 36
   TestAssert "the size of the text after it", the textSize of char 7 of field "input" is not 36
   put char offset("}", tRtf, offset("\chcbpat", tRtf)) + offset("\chcbpat", tRtf) to -1 of tRtf into tRtf
   TestAssert "the text after it needs no codes again", not (tRtf contains "\rtlch")
end TestRtfOfComplexScriptsWithStyles

-- What was written for all other text stays as it was
on TestRtfOfOtherScripts
   local tText
   create field "input"
   repeat for each item tText in "Go," & _Letters("0xE9,0x3B1,0x436") & "," & _Letters("0x4F60,0x597D") & "," & _Letters("0x10D0,0x1F600")
      set the text of field "input" to tText
      TestAssert "no codes of complex scripts:" && tText, not (the rtfText of field "input" contains "\rtlch")
   end repeat
end TestRtfOfOtherScripts

-- OXT-Beyond: "\bin" and the number of bytes of data after it. With 0, or
-- less, the engine never ended. With more than there are, a null character
-- came out for each one that was missing, and the engine ended when the
-- data stood where a program without Unicode would find its text.
on TestRtfDataOfAnyLength
   TestAssertIs "three bytes", _TextOfRtf("{\rtf1 a\bin3 xyzb}"), "axyzb"
   TestAssertIs "none", _TextOfRtf("{\rtf1 a\bin0 b}"), "ab"
   TestAssertIs "less than none", _TextOfRtf("{\rtf1 a\bin-5 b}"), "ab"
   TestAssertIs "more than there are", _TextOfRtf("{\rtf1 a\bin30 xyzb}"), "axyzb}"
   TestAssertIs "many more", _TextOfRtf("{\rtf1 a\bin99999999 xyzb}"), "axyzb}"
   TestAssertIs "in place of a letter", _TextOfRtf("{\rtf1\uc1 a\u8364\bin3 xyzb}"), \
         "a" & numToCodepoint(8364) & "b"
   TestAssertIs "in place of a letter, more than there are", \
         _TextOfRtf("{\rtf1\uc1 a\u8364\bin99999999 xyzb}"), "a" & numToCodepoint(8364)
   TestAssertIs "in place of a letter, less than none", \
         _TextOfRtf("{\rtf1\uc1 a\u8364\bin-3 xyzb}"), "a" & numToCodepoint(8364) & "xyzb"
end TestRtfDataOfAnyLength

-- OXT-Beyond: text in a font like Symbol or Wingdings is in no code page, and
-- the engine ended there on Linux: at the smiley that Word makes of :) too.
-- What the letters are is up to the platform (most have none for them).
on TestRtfInASymbolFont
   local tText, tFonts
   put "{\fonttbl{\f0\fcharset0 Arial;}{\f1\fcharset2 Symbol;}{\f2\fcharset2 Wingdings;}}" into tFonts
   put _TextOfRtf("{\rtf1\ansi" & tFonts & "\f0 abc\f1 def\f0 ghi}") into tText
   TestAssert "the text before it and after it", tText begins with "abc" and tText ends with "ghi"

   put _TextOfRtf("{\rtf1\ansi" & tFonts & "\f0 one {\f2 J} two}") into tText
   TestAssert "a smiley", tText begins with "one " and tText ends with " two"

   put _TextOfRtf("{\rtf1\ansi" & tFonts & \
         "{\*\pn\pnlvlblt\pnf1{\pntxtb\'B7}}{\pntext\f1\'B7\tab}\f0 one\par" & \
         "{\pntext\f1\'B7\tab}\f0 two\par}") into tText
   TestAssert "the lines of a list with bullets", \
         line 1 of tText ends with "one" and line 2 of tText ends with "two"
end TestRtfInASymbolFont

-- OXT-Beyond: RTF can name any code page, and the engine ended on Linux when
-- it did not know it. It reads the text as Windows' Latin 1 then. Other
-- platforms leave the text out.
on TestRtfInACodePageThatIsNotThere
   local tPage, tText
   repeat for each item tPage in "0,1,1200,20127,28591,65000,99999,-535"
      put _TextOfRtf("{\rtf1\ansi\ansicpg" & tPage && "abc}") into tText
      if the platform is among the items of "Linux,android" then
         TestAssertIs "code page" && tPage, tText, "abc"
      else
         TestAssert "code page" && tPage, tText is "abc" or tText is empty
      end if
   end repeat
end TestRtfInACodePageThatIsNotThere

on TestRtfInCodePages
   TestAssertIs "Windows' Latin 1", _TextOfRtf("{\rtf1\ansi\ansicpg1252 a\'e9b}"), \
         "a" & numToCodepoint(233) & "b"
   TestAssertIs "Windows' Vietnamese, whose last letter was left out on Linux", \
         _TextOfRtf("{\rtf1\ansi\ansicpg1258 abc}"), "abc"
   TestAssertIs "DOS with the letters of the United States", _TextOfRtf("{\rtf1\pc \'e9}"), numToCodepoint(0x0398)
   TestAssertIs "DOS with those of Western Europe, which a Mac read as the same", \
         _TextOfRtf("{\rtf1\pca \'e9}"), numToCodepoint(0x00DA)
   if the platform is among the items of "Linux,Win32,android" then
      TestAssertIs "Russian", _TextOfRtf("{\rtf1\ansi\ansicpg1251 \'e0\'e1}"), \
            numToCodepoint(0x0430) & numToCodepoint(0x0431)
      TestAssertIs "Japanese", _TextOfRtf("{\rtf1\ansi\ansicpg932 a\'83\'41b}"), \
            "a" & numToCodepoint(0x30A2) & "b"
      TestAssertIs "UTF-8, which ended the engine on Linux", \
            _TextOfRtf("{\rtf1\ansi\ansicpg65001 a\'c3\'a9b}"), "a" & numToCodepoint(233) & "b"
   end if
end TestRtfInCodePages

-- OXT-Beyond: a byte that its code page has no character for, and a character
-- that is cut off. The text ended there on Linux, and what was in memory came
-- after it. (Windows has characters for some of them; on a Mac the text ends
-- there.)
-- A long text after a short one, where the room that the short one took is not enough. On
-- Android, UTF-8 also came with signs that were not in the text
on TestRtfOfLongTexts
   local tPage, tPart, tLetters, tLong, tText
   put "1252,a\'e9b,233" & return & "1250,a\'b9b,261" & return & "850,a\'82b,233" into tPage
   if the platform is among the items of "Linux,Win32,android" then
      put return & "1251,a\'e0b,1072" & return & "932,a\'83\'41b,12450" & return & \
            "65001,a\'c3\'a9b,233" & return & "-535,a\'c3\'a9b,233" after tPage
   end if
   repeat for each line tPart in tPage
      put empty into tLong
      put empty into tText
      repeat 3000 times
         put item 2 of tPart after tLong
         put "a" & numToCodepoint(item 3 of tPart) & "b" after tText
      end repeat
      put _TextOfRtf("{\rtf1\ansi\ansicpg" & item 1 of tPart && "short {\b " & tLong & "} end}") into tLetters
      TestAssert "a long text in code page" && item 1 of tPart && "(" & the number of chars of tLetters & ")", \
            tLetters is "short " & tText & " end"
   end repeat
end TestRtfOfLongTexts

on TestRtfBytesThatAreNoCharacter
   local tNone
   put numToCodepoint(0xFFFD) into tNone
   if the platform is among the items of "Linux,HTML5" then
      TestAssertIs "a byte that is none", _TextOfRtf("{\rtf1\ansi\ansicpg1252 a\'81bc}"), "a" & tNone & "bc"
      TestAssertIs "half a character", _TextOfRtf("{\rtf1\ansi\ansicpg932 abc\'83}"), "abc" & tNone
      TestAssertIs "half a character alone", _TextOfRtf("{\rtf1\ansi\ansicpg932\'83}"), tNone
   else
      TestAssertIs "what comes before it", char 1 of _TextOfRtf("{\rtf1\ansi\ansicpg1252 a\'81bc}"), "a"
      if the platform is "android" then
         TestAssertIs "half a character", _TextOfRtf("{\rtf1\ansi\ansicpg932 abc\'83}"), "abc" & tNone
         TestAssertIs "half a character alone", _TextOfRtf("{\rtf1\ansi\ansicpg932\'83}"), tNone
      end if
   end if
end TestRtfBytesThatAreNoCharacter

-- OXT-Beyond: the label of a list's line that is skipped is in the field's own
-- style. Where no line had a list style of another kind, what happened to be in
-- memory was taken for its font, size and colors.
on TestRtfOfASkippedListLine
   local tRtf, tStyle, tExpected
   createField
   set the textSize of field "input" to 20
   set the listStyle of line 1 of field "input" to "skip"
   put the rtfText of field "input" into tRtf
   TestAssert "no background color, where none is set", not (tRtf contains "\cb" or tRtf contains "\chcbpat")
   TestAssert "the label has a style", matchText(tRtf, "\\listtext\\tab([^}]*)\}", tStyle)
   -- (RTF counts in half points. A Mac has 72 pixels to the inch and everything else 96)
   put "\f0 \fs" & 20 * 2 * 72 / _PixelsPerInch() & " \cf1 " into tExpected
   TestAssert "the style of the label is the field's:" && tStyle, tStyle contains tExpected
   set the rtfText of field "input" to tRtf
   TestAssertIs "the text comes back", the text of field "input", "Some text in a field"
end TestRtfOfASkippedListLine

private function _PixelsPerInch
   if the platform is "MacOS" then return 72
   return 96
end _PixelsPerInch
