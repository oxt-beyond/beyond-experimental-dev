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
