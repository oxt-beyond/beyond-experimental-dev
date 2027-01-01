script "CoreFieldHtmlText"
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

private function q pString
   replace "'" with quote in pString
   return pString
end q

on TestSuperscriptInField
   create stack "Test"
   set the defaultStack to "Test"

   create field "TestField"
   
   // The text contains a superscript e.g. The room is 10 m^2
   set the htmlText of field "TestField" to format("<p>The room is 10 m<sup shift=\"-4\">2</sup></p>")
   TestAssert "Setting the htmlText respects superscripts", the htmlText of field "TestField" is format("<p>The room is 10 m<sup shift=\"-4\">2</sup></p>")
   
   delete stack "Test"
end TestSuperscriptInField

on TestSurrogateRoundtrip
   create stack "Test"
   set the defaultStack to "Test"

   create field "TestField"

   set the htmlText of field "TestField" to "<p>&#78730;</p>"
   TestAssert "htmlText roundtrips surrogates", the htmlText of field "TestField" is "<p>&#78730;</p>"

   set the htmlText of field "TestField" to "<p metadata='&#78730;'></p>"
   TestAssert "htmlText roundtrips surrogates in paragraph metadata", the htmlText of field "TestField" is q("<p metadata='&#78730;'></p>")

   set the htmlText of field "TestField" to "<p><span metadata='&#78730;'>a</span></p>"
   TestAssert "htmlText roundtrips surrogates in span metadata", the htmlText of field "TestField" is q("<p><span metadata='&#78730;'>a</span></p>")

   set the htmlText of field "TestField" to "<p><img src='1000' char='&#78730;'></p>"
   TestAssert "htmlText roundtrips surrogates in imageSource char", the htmlText of field "TestField" is q("<p><img src='1000' char='&#78730;'></p>")

   delete stack "Test"
end TestSurrogateRoundtrip

on TestParagraphTabAlignRoundtrip
   create stack "Test"
   set the defaultStack to "Test"

   create field "TestField"
   
   set the htmlText of field "TestField" to q("<p tabalign='left,center,right'>left&#9;center&#9;right</p>")
   TestAssert "htmlText supports tabAlign", the tabAlign of line 1 of field "TestField" is "left,center,right"
   TestAssert "htmlText roundtrips tabAlign", the htmlText of field "TestField" is q("<p tabalign='left,center,right'>left&#9;center&#9;right</p>")

   set the text of field "TestField" to "left" & tab & "center" & tab & "right"
   set the tabAlign of field "TestField" to "right,center,left"
   TestAssert "htmlText doesn't include inherited tabAlign", the htmltext of field "TestField" is q("<p>left&#9;center&#9;right</p>")
   TestAssert "effective htmlText does include inherited tabAlign", the effective htmltext of field "TestField" contains q("tabalign='right,center,left'")

   delete stack "Test"
end TestParagraphTabAlignRoundtrip


// Regression test for bug 20633 - note the bug here was that a NUL block is
// created which causes the 'char' reference to be wrong.
on TestAnnotationsAndVTab
   create stack "Test"
   set the defaultStack to "Test"

   create field "TestField"

   set the htmlText of field "TestField" to format("<p><a href=\"#Anchor1\">Anchor1&#11;</a><a href=\"#Anchor2\">Anchor2&#11;</a></p>")
   TestAssert "linkText on VTab does not elide with next linkText", the linkText of char 9 of field "TestField" is "#Anchor2"

   set the htmlText of field "TestField" to format("<p><span metadata=\"#Anchor1\">Anchor1&#11;</span><span metadata=\"#Anchor2\">Anchor2&#11;</span></p>")
   TestAssert "metadata on VTab does not elide with next metadata", the metadata of char 9 of field "TestField" is "#Anchor2"
end TestAnnotationsAndVTab

// A character outside of the first 65536 is one number, wherever its style begins. (It was written
// as its two halves, which are no characters, unless the style began at the paragraph's start.)
on TestEmojiInAStyledRun
   local tFace
   put numToCodepoint(128512) into tFace

   create stack "Test"
   set the defaultStack to "Test"
   create field "TestField"

   repeat for each item tCase in "1 to 1,2 to 2,1 to 2,2 to 3,3 to 3,3 to 5,4 to 5"
      local tFirst, tLast, tPlain, tHtml
      put word 1 of tCase into tFirst
      put word 3 of tCase into tLast
      put "a" & tFace & "b" & tFace & "c" into tPlain
      set the text of field "TestField" to tPlain
      set the textStyle of char 1 to -1 of field "TestField" to empty
      set the textStyle of char tFirst to tLast of field "TestField" to "bold"

      put "<b>" before char tFirst of tPlain
      put "</b>" after char tLast + 3 of tPlain
      replace tFace with "&#128512;" in tPlain
      put "<p>" & tPlain & "</p>" into tPlain

      put the htmlText of field "TestField" into tHtml
      TestAssertIs "chars" && tCase && "are bold", tHtml, tPlain

      set the htmlText of field "TestField" to tHtml
      TestAssertIs "chars" && tCase && "are read back", the text of field "TestField", \
            "a" & tFace & "b" & tFace & "c"
      TestAssertIs "chars" && tCase && "are bold again", the htmlText of field "TestField", tPlain
   end repeat

   delete stack "Test"
end TestEmojiInAStyledRun

// The numbers of two halves were in the htmlText of older engines: they are still read as one character
on TestEmojiInTwoHalves
   create stack "Test"
   set the defaultStack to "Test"
   create field "TestField"

   set the htmlText of field "TestField" to "<p>a<b>b&#55357;&#56832;</b>c</p>"
   TestAssertIs "the text", the text of field "TestField", "ab" & numToCodepoint(128512) & "c"
   TestAssertIs "the htmlText", the htmlText of field "TestField", "<p>a<b>b&#128512;</b>c</p>"

   delete stack "Test"
end TestEmojiInTwoHalves

-- OXT-Beyond: an attribute that is there without a value ended the engine where
-- a list's start and type, or a page's charset, were looked at. It is as if it
-- were not there.
on TestAttributesWithoutAValue
   local tLine, tWith
   create stack "Test"
   set the defaultStack to "Test"
   create field "TestField"

   set the itemDelimiter to "|"
   repeat for each line tLine in "<ol start><li>a</li></ol>|<ol><li>a</li></ol>" & return & \
         "<ol type><li>a</li></ol>|<ol><li>a</li></ol>" & return & \
         "<ul type><li>a</li></ul>|<ul><li>a</li></ul>" & return & \
         "<ol><li value>a</li></ol>|<ol><li>a</li></ol>" & return & \
         "<meta charset><p>&eacute;</p>|<p>&eacute;</p>" & return & \
         "<meta http-equiv content><p>&eacute;</p>|<p>&eacute;</p>" & return & \
         "<p><font face size color bgcolor>a</font></p>|<p>a</p>" & return & \
         "<p align metadata bgcolor>a</p>|<p>a</p>" & return & \
         "<p><span metadata>a</span></p>|<p>a</p>"
      set the htmlText of field "TestField" to item 1 of tLine
      put the htmlText of field "TestField" into tWith
      TestAssert item 1 of tLine && "is read", the number of chars of field "TestField" is 1
      set the htmlText of field "TestField" to item 2 of tLine
      TestAssertIs item 1 of tLine, tWith, the htmlText of field "TestField"
   end repeat

   delete stack "Test"
end TestAttributesWithoutAValue
