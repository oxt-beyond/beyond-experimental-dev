script "CoreFieldHtmlListTypes"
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

-- The stack with the field is the default stack for the rest of the test
private command MakePage
   create invisible stack "HtmlListTypes"
   set the defaultStack to "HtmlListTypes"
   create field "Page"
end MakePage

on TestTeardown
   if there is a stack "HtmlListTypes" then
      delete stack "HtmlListTypes"
   end if
end TestTeardown

-- The type of a list with letters or roman numbers says whether they are large ones
on TestHtmlTypesOfLists
   local tCase, tTypes, tText
   MakePage
   put "1=decimal,a=lower latin,A=upper latin,i=lower roman,I=upper roman,disc=disc,DISC=disc,Circle=circle,SQUARE=square" into tTypes
   repeat for each item tCase in tTypes
      set the itemDelimiter to "="
      set the htmlText of field "Page" to "<ol type=" & quote & item 1 of tCase & quote & "><li><p>x</p></li></ol>"
      TestAssertIs "type" && item 1 of tCase, the listStyle of line 1 of field "Page", item 2 of tCase
      put the htmlText of field "Page" into tText
      set the htmlText of field "Page" to tText
      TestAssertIs "type" && item 1 of tCase && "from its own htmlText", the listStyle of line 1 of field "Page", item 2 of tCase
      set the itemDelimiter to comma
   end repeat
   set the htmlText of field "Page" to "<ol type=" & quote & "none of them" & quote & "><li><p>x</p></li></ol>"
   TestAssertIs "a type that is none", the listStyle of line 1 of field "Page", "decimal"
end TestHtmlTypesOfLists

-- "&#" and a semicolon have no number between them, so they are text
on TestHtmlNumbersOfCharacters
   MakePage
   set the htmlText of field "Page" to "<p>a&#;b&#x;c</p>"
   TestAssertIs "without a number", the text of field "Page", "a&#;b&#x;c"
   set the htmlText of field "Page" to "<p>a&#65;b&#x42;c</p>"
   TestAssertIs "with one", the text of field "Page", "aAbBc"
   set the htmlText of field "Page" to "<p>a&#6z;b&;c</p>"
   TestAssertIs "with what is no number", the text of field "Page", "a&#6z;b&;c"
end TestHtmlNumbersOfCharacters

-- An attribute can be without a value, and then it says nothing
on TestHtmlAttributesWithoutAValue
   local tCase, tLines
   MakePage
   put "<ol start>;<ol type>;<ol start type>" into tLines
   set the itemDelimiter to ";"
   repeat for each item tCase in tLines
      set the htmlText of field "Page" to tCase & "<li><p>x</p></li></ol>"
      TestAssertIs tCase, the listStyle of line 1 of field "Page" & slash & the listIndex of line 1 of field "Page" & slash & \
            the text of field "Page", "decimal//x"
   end repeat
   repeat for each item tCase in "<ul type>;<ul start>"
      set the htmlText of field "Page" to tCase & "<li><p>x</p></li></ul>"
      TestAssertIs tCase, the listStyle of line 1 of field "Page" & slash & the text of field "Page", "disc/x"
   end repeat
   set the htmlText of field "Page" to "<ol start=" & quote & "3" & quote & " type><li value><p>x</p></li></ol>"
   TestAssertIs "<li value>", the listIndex of line 1 of field "Page" & slash & the text of field "Page", "3/x"
   -- (the letters of data are bytes until a page says what they are)
   set the htmlText of field "Page" to textEncode("<meta content><meta charset><p>x</p>", "ASCII")
   TestAssertIs "<meta>", the text of field "Page", "x"
end TestHtmlAttributesWithoutAValue

-- Data has no end but its length, also within a tag
on TestHtmlDataThatEndsWithinATag
   local tHtml, tLength
   MakePage
   put "<p>a<b>b</b>&amp;<a href='c' name=d e>f</a>" into tHtml
   repeat with tLength = 1 to the number of chars of tHtml
      set the htmlText of field "Page" to char 1 to tLength of tHtml
      get the htmlText of field "Page"
      set the htmlText of field "Page" to textEncode(char 1 to tLength of tHtml, "ASCII")
      if it is not the htmlText of field "Page" then
         TestAssertIs "the first" && tLength && "bytes", the htmlText of field "Page", it
      end if
   end repeat
   TestAssertIs "all of them", the text of field "Page", "ab&f"
end TestHtmlDataThatEndsWithinATag

-- A sign makes a size one that counts from the usual one, and none of those is a huge one
on TestHtmlSizesThatCountFromTheUsualOne
   local tCase
   MakePage
   repeat for each item tCase in "-1=12,-3=8,-4=14,-5=14,-100=14,+1=17,+3=25,9=9"
      set the itemDelimiter to "="
      set the htmlText of field "Page" to "<p><font size=" & quote & item 1 of tCase & quote & ">x</font></p>"
      TestAssertIs "size" && item 1 of tCase, the textSize of char 1 of field "Page", item 2 of tCase
      set the itemDelimiter to comma
   end repeat
end TestHtmlSizesThatCountFromTheUsualOne

-- Each line of a field with its listStyle, listDepth and listIndex
private function LinesOf pField
   local tLine, tLines
   repeat with tLine = 1 to the number of lines of field pField
      put line tLine of field pField & ":" & the listStyle of line tLine of field pField & ":" & \
            the listDepth of line tLine of field pField & ":" & the listIndex of line tLine of field pField & space after tLines
   end repeat
   return tLines
end LinesOf

-- A line of a list without a bullet goes on with the item before it. Where there is none it is one of
-- its own
on TestHtmlLinesWithoutABullet
   local tCase, tLine, tStyle, tText
   MakePage
   create field "Copy"
   repeat for each item tCase in "skip,skip skip,disc skip,skip disc skip,none skip,disc2 skip,disc disc3 skip2 skip disc,decimal decimal2 skip decimal,skip3"
      set the text of field "Page" to empty
      set the text of field "Page" to replaceText(tCase, space, return)
      repeat with tLine = 1 to the number of words of tCase
         put word tLine of tCase into tStyle
         if tStyle is "none" then next repeat
         if the last char of tStyle is a number then
            set the listStyle of line tLine of field "Page" to char 1 to -2 of tStyle
            set the listDepth of line tLine of field "Page" to the last char of tStyle
         else
            set the listStyle of line tLine of field "Page" to tStyle
         end if
      end repeat
      put the htmlText of field "Page" into tText
      set the htmlText of field "Copy" to tText
      TestAssertIs tCase, LinesOf("Copy"), LinesOf("Page")
      TestAssert "no (null):" && tCase, "(null)" is not in tText
   end repeat
   -- (where it goes on with an item nothing is new)
   set the htmlText of field "Page" to "<ul type='disc'><li><p>a</p><p>b</p></li></ul>"
   TestAssertIs "in the item before it", replaceText(the htmlText of field "Page", return, empty), \
         "<ul type=" & quote & "disc" & quote & "><li><p>a</p><p>b</p></li></ul>"
end TestHtmlLinesWithoutABullet

-- The number of an item is that of its first line, and the list goes on from it
on TestHtmlNumbersOfItems
   MakePage
   set the htmlText of field "Page" to "<ol start='5'><li value='3'><p>a</p><p>b</p></li><li>c</li></ol>"
   TestAssertIs "an item with a number", LinesOf("Page"), "a:decimal:1:3 b:skip:1: c:decimal:1: "
   set the htmlText of field "Page" to "<ol start='5'><li>a<br>b</li><li>c</li><li value='9'>d</li></ol>"
   TestAssertIs "a list with one", LinesOf("Page"), "a:decimal:1:5 b:skip:1: c:decimal:1: d:decimal:1:9 "
end TestHtmlNumbersOfItems
