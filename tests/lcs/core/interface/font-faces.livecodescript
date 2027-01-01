script "CoreInterfaceFontFaces"
/*
Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT
ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

/*
Font faces by name (neville, openxtalk.org p=27108; LiveCode bugs 21804
and 10650). fontNames("faces") lists every family and every face by a name
the textFont takes ("Arial Black", "Segoe UI Light", "DejaVu Sans Bold
Oblique"); fontStyles(name, size, "faces") lists a family's face names;
and a textFont of a face's name draws in that face. Before, on Windows the
fontNames held the families alone and a face's name drew in the default
font (DirectWrite knows no family "Arial Black"); on Linux a family and
face name such as "DejaVu Sans Bold" did too. The plain forms give what
they gave.
*/

constant kText = "The quick brown fox jumps over the lazy dog 0123456789"

on TestTearDown
   if there is a stack "FontFaces" then delete stack "FontFaces"
end TestTearDown

-- The width of kText in a font and style, as the field lays it out. The
-- stack is made here, not in a TestSetup: the defaultStack a TestSetup
-- sets does not last into the test.
private function __width pFont, pStyle
   if there is not a stack "FontFaces" then
      create stack "FontFaces"
      set the defaultStack to "FontFaces"
      create field "Probe"
      set the dontWrap of field "Probe" to true
      set the textSize of field "Probe" to 20
      set the text of field "Probe" to kText
   end if
   set the defaultStack to "FontFaces"
   set the textFont of field "Probe" to pFont
   set the textStyle of field "Probe" to pStyle
   return the formattedWidth of field "Probe"
end __width

private function __desktop
   return the platform is among the items of "MacOS,Win32,Linux" and the fontNames is not empty
end __desktop

on TestFontNamesFacesForm
   if not __desktop() then
      TestSkip "the faces form of fontNames", "no fonts listed on this platform"
      exit TestFontNamesFacesForm
   end if

   local tFaces, tPlain
   put fontNames("faces") into tFaces
   put the fontNames into tPlain
   TestAssert "the faces are listed", tFaces is not empty
   TestDiagnostic the number of lines of tPlain && "names," && the number of lines of tFaces && "with faces"

   -- no name twice, whatever its case; sorted after the special names
   local tSeen, tDuplicate, tSorted
   put empty into tDuplicate
   repeat for each line tName in tFaces
      if tSeen[tName] is true then put tName into tDuplicate
      put true into tSeen[tName]
   end repeat
   TestAssert "no face listed twice", tDuplicate is empty

   -- the special names lead, as in the plain list
   TestAssert "the special names first", line 1 to 7 of tFaces is line 1 to 7 of tPlain

   -- every family of the plain list is among the faces (ASCII names: on
   -- Linux the plain list's names are not decoded from UTF-8)
   if the platform is not "MacOS" then
      local tMissing
      put empty into tMissing
      repeat for each line tName in tPlain
         if tName is not among the lines of tFaces and textEncode(tName, "UTF-8") is textEncode(tName, "native") then
            put tName & return after tMissing
         end if
      end repeat
      TestAssert "every family is among the faces:" && tMissing, tMissing is empty
   end if

   -- the plain form is as it was
   TestAssert "fontNames() is the fontNames", fontNames() is tPlain
   TestAssert "a type that is not faces gives the plain list", fontNames("screen") is tPlain
end TestFontNamesFacesForm

on TestFontStylesFacesForm
   if not __desktop() then
      TestSkip "the faces form of fontStyles", "no fonts listed on this platform"
      exit TestFontStylesFacesForm
   end if

   -- a family with a Bold face
   local tFamily
   put __familyWithFace("Bold") into tFamily
   if tFamily is empty then
      TestSkip "the faces form of fontStyles", "no family here has a face named Bold"
      exit TestFontStylesFacesForm
   end if
   TestDiagnostic "family:" && tFamily & ", faces:" && fontStyles(tFamily, 0, "faces")
   TestAssert "a family's faces include Bold", "Bold" is among the lines of fontStyles(tFamily, 0, "faces")
   TestAssert "a face's name gives its family's faces", \
         fontStyles(tFamily && "Bold", 0, "faces") is fontStyles(tFamily, 0, "faces")
   TestAssert "the size does not matter", fontStyles(tFamily, 12, "faces") is fontStyles(tFamily, 0, "faces")
   TestAssert "an unknown font has no faces", fontStyles("No Such Font Anywhere 12345", 0, "faces") is empty

   -- the two-parameter form is as it was
   if the platform is "Win32" then
      TestAssert "Windows still gives its four styles", \
            fontStyles(tFamily, 0) is "plain" & return & "bold" & return & "italic" & return & "bold-italic"
   end if
   TestAssert "a third parameter that is not faces gives the old answer", \
         fontStyles(tFamily, 0, "styles") is fontStyles(tFamily, 0)
end TestFontStylesFacesForm

on TestTextFontOfAFaceDrawsTheFace
   if not __desktop() then
      TestSkip "a face's name draws the face", "no fonts listed on this platform"
      exit TestTextFontOfAFaceDrawsTheFace
   end if

   local tFamily
   put __familyWithFace("Bold") into tFamily
   if tFamily is empty then
      TestSkip "a face's name draws the face", "no family here has a face named Bold"
      exit TestTextFontOfAFaceDrawsTheFace
   end if

   local tPlain, tBold, tFace, tUnknown
   put __width(tFamily, "plain") into tPlain
   put __width(tFamily, "bold") into tBold
   put __width(tFamily && "Bold", "plain") into tFace
   put __width("No Such Font Anywhere 12345", "plain") into tUnknown
   TestDiagnostic tFamily & ": plain" && tPlain & ", bold" && tBold & ", '" & tFamily && "Bold'" && tFace & ", unknown" && tUnknown
   if tBold is tPlain then
      TestSkip "a face's name draws the face", tFamily && "measures the same bold and plain"
      exit TestTextFontOfAFaceDrawsTheFace
   end if
   TestAssert "'" & tFamily && "Bold' draws in the bold face", tFace is tBold
   TestAssert "a bold textStyle on the bold face is the bold face", __width(tFamily && "Bold", "bold") is tBold
   TestAssert "the family's name draws as before", __width(tFamily, "plain") is tPlain
end TestTextFontOfAFaceDrawsTheFace

on TestWindowsGdiFamilyNames
   TestSkipIfNot "platform", "Win32"
   if the fontNames is empty then
      TestSkip "Windows face names", "no fonts listed"
      exit TestWindowsGdiFamilyNames
   end if

   -- names GDI knows as families and DirectWrite as faces of a family
   local tUnknown, tTried
   put __width("No Such Font Anywhere 12345", "plain") into tUnknown
   put 0 into tTried
   repeat for each item tName in "Arial Black,Segoe UI Light,Segoe UI Semibold,Arial Narrow"
      if tName is not among the lines of fontNames("faces") then next repeat
      add 1 to tTried
      TestAssert "'" & tName & "' is not among the plain fontNames", tName is not among the lines of the fontNames
      TestAssert "'" & tName & "' draws in its own face", __width(tName, "plain") is not tUnknown
   end repeat
   if tTried is 0 then
      TestSkip "Windows face names", "none of Arial Black, Segoe UI Light, Segoe UI Semibold, Arial Narrow here"
   end if
end TestWindowsGdiFamilyNames

on TestLongFaceNamesDraw
   if not __desktop() then
      TestSkip "long face names", "no fonts listed on this platform"
      exit TestLongFaceNamesDraw
   end if

   -- a Windows LOGFONT holds 31 characters of a name: a longer face name
   -- (the IDE's "Source Code Pro ExtraLight Italic") is found by its GDI
   -- family, and one that is no face takes the default font; neither may
   -- leave the font without metrics
   local tCount, tBroken
   put 0 into tCount
   put empty into tBroken
   repeat for each line tName in fontNames("faces")
      if the length of tName < 32 then next repeat
      add 1 to tCount
      if tCount > 20 then exit repeat
      if __width(tName, "plain") is not an integer or __width(tName, "plain") <= 0 then
         put tName & return after tBroken
      end if
   end repeat
   put "No Such Font With A Name Much Longer Than Thirty One Characters" into tName
   if __width(tName, "plain") is not an integer or __width(tName, "plain") <= 0 then
      put tName & return after tBroken
   end if
   TestDiagnostic tCount && "long face names drawn"
   TestAssert "every long name measures text:" && tBroken, tBroken is empty
end TestLongFaceNamesDraw

on TestCondensedFacesDrawCondensed
   if not __desktop() then
      TestSkip "condensed faces", "no fonts listed on this platform"
      exit TestCondensedFacesDrawCondensed
   end if

   -- a condensed face draws narrower than its family's plain face. On
   -- Windows a LOGFONT holds no width: where a face's GDI family is its
   -- DirectWrite family the width is carried beside the font
   -- (OXTGFontSetPlatformFaceStretch), or the face drew at normal width
   local tCount, tWide, tFamily, tFaces
   put 0 into tCount
   put empty into tWide
   put fontNames("faces") into tFaces
   repeat for each line tName in tFaces
      if word -1 of tName is not "Condensed" or the number of words of tName < 2 then next repeat
      put word 1 to -2 of tName into tFamily
      if tFamily is not among the lines of tFaces then next repeat
      add 1 to tCount
      if tCount > 10 then exit repeat
      TestDiagnostic tName & ":" && __width(tName, "plain") & ";" && tFamily & ":" && __width(tFamily, "plain")
      if __width(tName, "plain") >= __width(tFamily, "plain") then
         put tName & return after tWide
      end if
   end repeat
   if tCount is 0 then
      TestSkip "condensed faces", "no face here is named as its family and Condensed"
      exit TestCondensedFacesDrawCondensed
   end if
   TestAssert "every condensed face draws narrower than its family:" && tWide, tWide is empty
end TestCondensedFacesDrawCondensed

-- A family among the plain fontNames, with a face of the name given, whose
-- family name and face name together are no family of their own
private function __familyWithFace pFace
   repeat for each item tFamily in "Arial,DejaVu Sans,Liberation Sans,Helvetica Neue,Segoe UI,Noto Sans,Verdana,Tahoma"
      if tFamily is not among the lines of the fontNames then next repeat
      -- (on a Mac the fontNames hold each face by its display name, so
      -- "Arial Bold" is listed there and is the face)
      if the platform is not "MacOS" and tFamily && pFace is among the lines of the fontNames then next repeat
      if pFace is among the lines of fontStyles(tFamily, 0, "faces") then return tFamily
   end repeat
   return empty
end __familyWithFace
