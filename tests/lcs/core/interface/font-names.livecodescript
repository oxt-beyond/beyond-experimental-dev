script "CoreInterfaceFontNames"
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
A font is there by its name, whatever letters that has, and however its file
has it (engine/src/lnxflst.cpp, engine/src/freetype-font.cpp,
engine/src/customfont.cpp).

- On Linux the fontNames had nothing that one could read for a font with a name
  in another alphabet, and nor was the font found by what they had.
- An Android app and a web page did not use a font whose file has no name as a
  Mac had it before OS X, which many of these years have not. And plain text in
  a family had the first font of it, which in an app is often the bold one.

The fonts are those of tests/lcs-input-files/fonts, in which a character is two
ems wide, and three in the bold one. An Android app has them as its own, as
the standalone builder puts every font of its files there; elsewhere a script
loads them.
*/

local sLoaded

on TestTearDown
   if there is a stack "FontNames" then delete stack "FontNames"
   repeat for each line tFile in sLoaded
      stop using font file tFile
   end repeat
   put empty into sLoaded
end TestTearDown

-- False if there is no such font here, which the test says
private function __hasFonts pWhat, pFiles
   if the platform is "android" then return true

   local tPath, tError
   if the platform is "iphone" or the environment is "server" then
      TestSkip pWhat, "no font is loaded from a file here"
      return false
   end if
   -- (with -ui the engine loads no fonts on Linux, and lists none on Windows)
   if the platform is among the items of "Linux,Win32" then TestSkipIfNot "ui"
   if the fontNames is empty then
      TestSkip pWhat, "no fonts here"
      return false
   end if
   repeat for each item tFile in pFiles
      put TestGetEngineRepositoryPath() & "/tests/lcs-input-files/fonts/" & tFile into tPath
      start using font file tPath
      put the result into tError
      TestAssert tFile && "loads:" && tError, tError is empty
      put tPath & return after sLoaded
   end repeat
   return true
end __hasFonts

-- How many ems wide a character is that is drawn in the font
private function __ems pFont, pStyle
   if there is not a stack "FontNames" then
      create stack "FontNames"
      set the defaultStack to "FontNames"
      create field "Probe"
      set the dontWrap of field "Probe" to true
      set the textSize of field "Probe" to 20
   end if
   set the defaultStack to "FontNames"
   set the textFont of field "Probe" to pFont
   set the textStyle of field "Probe" to pStyle

   local tWidth
   set the text of field "Probe" to "abcdefghijklmnopqrst"
   put the formattedWidth of field "Probe" into tWidth
   set the text of field "Probe" to "abcdefghij"
   return round((tWidth - the formattedWidth of field "Probe") / (10 * 20), 1)
end __ems

-- A desktop lists the families, and an app and a web page the fonts
private function __isListed pFamily, pStyle
   return pFamily is among the lines of the fontNames or \
         pFamily && pStyle is among the lines of the fontNames
end __isListed

private command __testFont pWhat, pFamily
   TestDiagnostic pWhat & ":" && pFamily & ", not one that there is:" && __ems("No Such Font 12345", "plain") && "ems"
   TestAssert pWhat && "is among the fontNames", __isListed(pFamily, "Regular")
   TestAssertIs pWhat && "draws", __ems(pFamily, "plain"), 2
   TestAssertIs pWhat && "draws by its full name", __ems(pFamily && "Regular", "plain"), 2
   TestAssert pWhat && "has styles", fontStyles(pFamily, 0) is not empty
   if the platform is not "MacOS" and the platform is not "android" then
      TestAssertIs pWhat && "can have any size", fontSizes(pFamily), 0
   end if
end __testFont

on TestAFontWithNamesForWindowsOnly
   if not __hasFonts("a font with names for Windows only", "windows-names.ttf") then
      exit TestAFontWithNamesForWindowsOnly
   end if
   __testFont "the font", "OXT Test Sans"
end TestAFontWithNamesForWindowsOnly

on TestAFontWithANameInAnotherAlphabet
   if not __hasFonts("a font with a name in another alphabet", "other-alphabet.ttf") then
      exit TestAFontWithANameInAnotherAlphabet
   end if

   local tName
   repeat for each item tCode in "26360,20307,12486,12473,12488"
      put numToCodepoint(tCode) after tName
   end repeat
   __testFont "the font", tName
end TestAFontWithANameInAnotherAlphabet

-- (On Windows the font of a PDF was looked for by its name in the system's old
-- alphabet, and the text was in another one)
on TestAPDFHasTheFontWithANameInAnotherAlphabet
   if the platform is not among the items of "Linux,Win32" then
      TestSkip "the font of a PDF", "the system makes the PDF here"
      exit TestAPDFHasTheFontWithANameInAnotherAlphabet
   end if
   if not __hasFonts("a font with a name in another alphabet", "other-alphabet.ttf") then
      exit TestAPDFHasTheFontWithANameInAnotherAlphabet
   end if

   local tName, tPath, tData, tAt, tWidths
   repeat for each item tCode in "26360,20307,12486,12473,12488"
      put numToCodepoint(tCode) after tName
   end repeat
   -- (this makes the stack, and a field with the font)
   get __ems(tName, "plain")

   put the tempName into tPath
   open printing to pdf tPath
   print this card
   close printing
   put url ("binfile:" & tPath) into tData
   delete file tPath

   -- A PDF says how wide the characters of its fonts are, in thousandths of an em
   repeat forever
      put byteOffset("/Widths [", tData) into tAt
      if tAt is 0 then exit repeat
      delete byte 1 to tAt + 8 of tData
      put byte 1 to (byteOffset("]", tData) - 1) of tData & return after tWidths
   end repeat
   TestDiagnostic "the widths of the PDF's characters:" && tWidths
   TestAssert "the text of the PDF is in the font", 2000 is among the words of tWidths
end TestAPDFHasTheFontWithANameInAnotherAlphabet

on TestPlainTextHasThePlainFontOfAFamily
   if not __hasFonts("the plain font of a family", "bold.ttf,plain.ttf") then
      exit TestPlainTextHasThePlainFontOfAFamily
   end if

   TestAssertIs "plain text", __ems("OXT Test Family", "plain"), 2
   TestAssertIs "bold text", __ems("OXT Test Family", "bold"), 3
   TestAssertIs "plain text in the bold font", __ems("OXT Test Family Bold", "plain"), 3
   TestAssertIs "plain text in the plain font", __ems("OXT Test Family Regular", "plain"), 2
end TestPlainTextHasThePlainFontOfAFamily
