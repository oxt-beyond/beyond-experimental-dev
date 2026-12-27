script "CoreInterfaceFontLists"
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
What a font is found by, and what a script is told of its sizes, the same with every
system's list of fonts (engine/src/flst.cpp).
*/

constant kText = "The quick brown fox jumps over the lazy dog 0123456789"

on TestTearDown
   if there is a stack "FontLists" then delete stack "FontLists"
end TestTearDown

private function __width pFont, pStyle
   if there is not a stack "FontLists" then
      create stack "FontLists"
      set the defaultStack to "FontLists"
      create field "Probe"
      set the dontWrap of field "Probe" to true
      set the textSize of field "Probe" to 20
      set the text of field "Probe" to kText
   end if
   set the defaultStack to "FontLists"
   set the textFont of field "Probe" to pFont
   set the textStyle of field "Probe" to pStyle
   return the formattedWidth of field "Probe"
end __width

-- A font whose text is as wide as that of no unknown one, or empty. It has no comma, and
-- names it in letters that a file of any system can have
private function __aFontOfItsOwn
   local tUnknown, tCount
   put __width("No Such Font Anywhere 12345", "plain") into tUnknown
   repeat for each line tName in line 8 to -1 of the fontNames
      if tName is empty or not matchText(tName, "^[A-Za-z][A-Za-z0-9 ]*$") then next repeat
      add 1 to tCount
      if tCount > 60 then exit repeat
      if abs(__width(tName, "plain") - tUnknown) > 20 then return tName
   end repeat
   return empty
end __aFontOfItsOwn

-- "Arial,Unicode": a stack from before 7.0 has the encoding of a text with its font
on TestAFontWithAnEncoding
   local tFont
   put __aFontOfItsOwn() into tFont
   if tFont is empty then
      TestSkip "a font with an encoding", "every font here is as wide as an unknown one"
      exit TestAFontWithAnEncoding
   end if

   TestDiagnostic "font:" && tFont
   TestAssertIs "with ,Unicode", __width(tFont & ",Unicode", "plain"), __width(tFont, "plain")
   TestAssertIs "with ,Japanese", __width(tFont & ",Japanese", "plain"), __width(tFont, "plain")
   TestAssertIs "in capitals", __width(toUpper(tFont), "plain"), __width(tFont, "plain")
   TestAssertIs "with ,Unicode, bold", __width(tFont & ",Unicode", "bold"), __width(tFont, "bold")
end TestAFontWithAnEncoding

on TestTheFontSizes
   if the fontNames is empty then
      TestSkip "the sizes of a font", "no fonts listed"
      exit TestTheFontSizes
   end if

   -- A font can have any size, which a 0 says, and on a Mac nothing. In a web page this was
   -- an error
   local tFont, tSizes
   put line 8 of the fontNames into tFont
   put fontSizes(tFont) into tSizes
   TestDiagnostic tFont & ":" && tSizes
   if the platform is "MacOS" then
      TestAssertIs "of a font", tSizes, empty
   else if the platform is "Linux" then
      -- (a font made of pictures has its sizes)
      TestAssert "of a font", line 1 of tSizes is an integer
   else
      TestAssertIs "of a font", tSizes, 0
   end if
end TestTheFontSizes
