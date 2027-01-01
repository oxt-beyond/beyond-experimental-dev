script "CoreFieldRtfTexts"
/*
Copyright (C) 2027 OXT-Beyond contributors.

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
What a field makes of each word of RTF that it knows, with a number and without, and in an order
that no program writes. _rtf-texts.txt has the texts.
*/

on TestSetup
   create invisible stack "RtfTexts"
   set the defaultStack to "RtfTexts"
   create field "Text"
end TestSetup

on TestTeardown
   delete stack "RtfTexts"
end TestTeardown

-- One assertion for all of them, and a diagnostic line for each that differs
on TestRtfTexts
   local tFile, tHead, tLine, tAt, tText, tExpected, tCount, tWrong
   set the defaultStack to "RtfTexts"
   set the itemDelimiter to "/"
   put the filename of me into tFile
   put "_rtf-texts.txt" into item -1 of tFile
   put "{\rtf1\ansi{\fonttbl{\f0\fcharset0 Arial;}{\f1\fcharset0 Courier;}{\f2\fcharset161 Verdana;}{\f3\fcharset77 Georgia;}" & \
         "{\f4\fcharset204 Times New Roman;}{\f6\fcharset254 Courier New;}}{\colortbl;\red255\green0\blue0;\red0\green128\blue255;}" into tHead
   repeat for each line tLine in url ("file:" & tFile)
      if tLine begins with "# Other code pages" and the platform is "android" then exit repeat
      if tLine is empty or tLine begins with "#" then next repeat
      put offset(" = ", tLine) into tAt
      put char 1 to tAt - 1 of tLine into tText
      put char tAt + 3 to -1 of tLine into tExpected
      -- on a Mac a point is a pixel; elsewhere 3 points are 4 pixels
      if the platform is "MacOS" then
         replace "size=" & quote & "16" with "size=" & quote & "12" in tExpected
         replace "size=" & quote & "24" with "size=" & quote & "18" in tExpected
      end if
      -- a return after a \ is a new line
      if tText is "one\~two" then put "one\" & return & "two" into tText
      set the text of field "Text" to empty
      set the rtfText of field "Text" to tHead & tText & "}"
      get the htmlText of field "Text"
      replace return with "|" in it
      add 1 to tCount
      if it is not tExpected then put tText & ": expected" && tExpected & ", got" && it & return after tWrong
   end repeat
   TestAssert "RTF (" & tCount && "texts)", tCount > 80 and tWrong is empty
   if tWrong is not empty then TestDiagnostic tWrong
end TestRtfTexts

on TestRtfOfSkippedListItems
   local tRtf, tLabel, tStyle, tBold
   set the defaultStack to "RtfTexts"
   repeat for each item tStyle in "plain,bold"
      set the text of field "Text" to "one" & return & "two"
      set the textStyle of field "Text" to tStyle
      if tStyle is "bold" then put "\\b " into tBold
      set the listStyle of line 1 to 2 of field "Text" to "skip"
      put the rtfText of field "Text" into tRtf
      put char offset("{\listtext", tRtf) to -1 of tRtf into tLabel
      put char 1 to offset("}", tLabel) of tLabel into tLabel
      TestAssert tStyle & ": the label of a skipped item has the field's own look:" && tLabel, \
            matchText(tLabel, "^\{\\listtext\\tab" & tBold & "\\f0 \\fs[0-9]{2} \\cf1 \\tab\}$")
   end repeat
   set the textStyle of field "Text" to empty
end TestRtfOfSkippedListItems
