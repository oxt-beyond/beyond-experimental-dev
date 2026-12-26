script "CoreFieldStyledText"
-- Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
-- (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
-- Seth Morrow (2026); its Git history and CHANGELOG.md say what changed.

/*
Copyright (C) 2016 LiveCode Ltd.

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

on TestParagraphTabStopsRoundtrip
   create stack "Test"
   set the defaultStack to "Test"

   create field "TestField"
   
   // set up styledText array with text and tabAlign
   local tStyledText
   put "left" & tab & "center" & tab & "right" into tStyledText[1]["runs"][1]["text"]
   put "100,200,300" into tStyledText[1]["style"]["tabStops"]
   
   set the styledText of field "TestField" to tStyledText
   TestAssert "styledText supports tabStops", the tabStops of line 1 of field "TestField" is "100,200,300"
   
   put the styledText of field "testField" into tStyledText
   TestAssert "styledText roundtrips tabStops", tStyledText[1]["style"]["tabStops"] is "100,200,300"

   // clear field styles
   set the text of field "testField" to "left" & tab & "center" & tab & "right"
   set the tabStops of field "testField" to "10,20,30"

   put the styledText of field "testField" into tStyledText
   TestAssert "styledText doesn't include inherited tabStops", "tabStops" is not among the keys of tStyledText[1]["style"]
   
   put the effective styledText of field "testField" into tStyledText
   TestAssert "effective styledText does include inherited tabStops", tStyledText[1]["style"]["tabStops"] is "10,20,30"
   
   delete stack "Test"
end TestParagraphTabStopsRoundtrip

on TestParagraphTabAlignRoundtrip
   create stack "Test"
   set the defaultStack to "Test"

   create field "TestField"
   
   // set up styledText array with text and tabAlign
   local tStyledText
   put "left" & tab & "center" & tab & "right" into tStyledText[1]["runs"][1]["text"]
   put "left,center,right" into tStyledText[1]["style"]["tabAlign"]
   

   set the styledText of field "TestField" to tStyledText
   TestAssert "styledText supports tabAlign", the tabAlign of line 1 of field "TestField" is "left,center,right"
   
   put the styledText of field "testField" into tStyledText
   TestAssert "styledText roundtrips tabAlign", tStyledText[1]["style"]["tabAlign"] is "left,center,right"

   // clear field styles
   set the text of field "testField" to "left" & tab & "center" & tab & "right"
   set the tabAlign of field "testField" to "right,center,left"

   put the styledText of field "testField" into tStyledText
   TestAssert "styledText doesn't include inherited tabAlign", "tabAlign" is not among the keys of tStyledText[1]["style"]
   
   put the effective styledText of field "testField" into tStyledText
   TestAssert "effective styledText does include inherited tabAlign", tStyledText[1]["style"]["tabAlign"] is "right,center,left"
   
   delete stack "Test"
end TestParagraphTabAlignRoundtrip

on TestStyledTextSplitRunRoundTrip
   local tFieldBefore, tFieldAfter
   create field
   put it into tFieldBefore
   create field
   put it into tFieldAfter
   
   local tBeforeText
   put "Line 1|Line 2" into tBeforeText
   set the text of tFieldBefore to tBeforeText
   
   local tStyledText
   put the styledText of tFieldBefore into tStyledText
   
   replace "|" with cr in tStyledText[1]["runs"][1]["text"]
   
   set the styledText of tFieldAfter to tStyledText
   replace "|" with cr in tBeforeText
   
   TestAssert "split styled text run doesn't lose data", \
      tBeforeText is the text of tFieldAfter
end TestStyledTextSplitRunRoundTrip

on TestParagraphHidden
   create stack "Test"
   set the defaultStack to "Test"
   
   create field "TestField"
   
   // set up styledText array with text and tabAlign
   local tStyledText
   put "test" into tStyledText[1]["runs"][1]["text"]
   put true into tStyledText[1]["style"]["hidden"]
   
   
   set the styledText of field "TestField" to tStyledText
   TestAssert "styledText supports hidden", the hidden of line 1 of field "TestField"
   
   put the styledText of field "testField" into tStyledText
   TestAssert "styledText roundtrips hidden", tStyledText[1]["style"]["hidden"]
   
   // clear field styles
   set the text of field "testField" to "test"
   set the hidden of field "testField" to true
   
   put the styledText of field "testField" into tStyledText
   TestAssert "styledText doesn't include inherited hidden", "hidden" is not among the keys of tStyledText[1]["style"]
   
   put the effective styledText of field "testField" into tStyledText
   TestAssert "effective styledText includes hidden key but not inherited value", "hidden" is among the keys of tStyledText[1]["style"] and not tStyledText[1]["style"]
   
   delete stack "Test"
end TestParagraphHidden

private function RandomColor
   local tColor
   repeat 3	
      put random(256) - 1 & comma after tColor
   end repeat
   delete the last char of tColor
   return tColor
end RandomColor

on TestStyledTextColorsRoundTrip
   repeat for each item tItem in "paragraph border,paragraph background,character foreground,character background"
      _TestStyledTextColorRoundTrip tItem
   end repeat
end TestStyledTextColorsRoundTrip

-- The style of a paragraph that was given pStyle, as text
private function _StyleSet pStyle
   local tArray, tKeys, tShown
   put pStyle into tArray[1]["style"]
   put "something" into tArray[1]["runs"][1]["text"]
   set the styledText of field "styled" to tArray
   put the styledText of field "styled" into tArray
   put the keys of tArray[1]["style"] into tKeys
   sort lines of tKeys
   repeat for each line tKey in tKeys
      put tKey & "=" & tArray[1]["style"][tKey] & ";" after tShown
   end repeat
   return tShown
end _StyleSet

-- A color, an alignment or a list style that is none is taken as an empty one
-- is: no color, left, and no list. The paragraph got what was in memory in its
-- place: a color or an alignment that nobody had asked for, by what had run
-- before and by the compiler that had built the engine, up to a list style that
-- there is not, which ended the 32-bit engine for Windows.
on TestStyleValuesThatAreNone
   local tStyle, tNone
   create field "styled"
   repeat for each item tKey in "backgroundColor,borderColor,textAlign,listStyle"
      if tKey is "textAlign" then
         put "textAlign=left;" into tNone
      else
         put empty into tNone
      end if
      repeat for each word tValue in "big 1,2 1,2,3,4 1e400"
         put empty into tStyle
         put tValue into tStyle[tKey]
         TestAssertIs tKey && quote & tValue & quote, _StyleSet(tStyle), tNone
         get format("%d %s %5.2f", 123456, "abc", 3.14159)
         TestAssertIs tKey && quote & tValue & quote & ", again", _StyleSet(tStyle), tNone
      end repeat
   end repeat

   -- The other styles are taken, whatever a color is
   put empty into tStyle
   put "no such" into tStyle["backgroundColor"]
   put "1,2,3" into tStyle["borderColor"]
   put "4" into tStyle["borderWidth"]
   put "10" into tStyle["leftIndent"]
   put "center" into tStyle["textAlign"]
   put "square" into tStyle["listStyle"]
   TestAssertIs "right ones after a wrong color", _StyleSet(tStyle), \
         "borderColor=1,2,3;borderWidth=4;leftIndent=10;listDepth=1;listStyle=square;textAlign=center;"

   -- The list style is not read after a wrong alignment, nor was it before
   put empty into tStyle
   put "middle" into tStyle["textAlign"]
   put "square" into tStyle["listStyle"]
   put "10" into tStyle["leftIndent"]
   TestAssertIs "a list style after a wrong alignment", _StyleSet(tStyle), "leftIndent=10;textAlign=left;"

   -- A wrong one after a right one of its kind is that one, as it was before
   put empty into tStyle
   put "1,2,3" into tStyle["backgroundColor"]
   put "no such" into tStyle["borderColor"]
   TestAssertIs "a wrong color after a right one", _StyleSet(tStyle), "backgroundColor=1,2,3;borderColor=1,2,3;"
   put empty into tStyle
   put "left" into tStyle["textAlign"]
   put "bullet" into tStyle["listStyle"]
   TestAssertIs "a wrong list style after a right alignment", _StyleSet(tStyle), "textAlign=left;"

   -- As before: all of them right, in any case, and none
   put empty into tStyle
   put "Right" into tStyle["textAlign"]
   put "Upper Roman" into tStyle["listStyle"]
   put "red" into tStyle["backgroundColor"]
   put "#0000FF" into tStyle["borderColor"]
   TestAssertIs "right ones", _StyleSet(tStyle), \
         "backgroundColor=255,0,0;borderColor=0,0,255;listDepth=1;listStyle=upper roman;textAlign=right;"
   put empty into tStyle
   put empty into tStyle["listStyle"]
   put empty into tStyle["backgroundColor"]
   put empty into tStyle["borderColor"]
   TestAssertIs "empty ones", _StyleSet(tStyle), empty
   put empty into tStyle
   put "1" into tStyle["backgroundColor"]
   TestAssertIs "a color by its number", _StyleSet(tStyle), "backgroundColor=255,255,255;"
   delete field "styled"
end TestStyleValuesThatAreNone

private command _TestStyledTextColorRoundTrip pWhich
   local tField, tColor, tExportColor, tImportColor, tStyled
   create field "styled"
   put it into tField
   put RandomColor() into tColor
   put "something" into field "styled"
   switch pWhich
      case "paragraph border"
         set the borderColor of line 1 of field "styled" to tColor
         break
      case "paragraph background"
         set the backColor of line 1 of field "styled" to tColor
         break
      case "character foreground"
         set the foreColor of char 1 of field "styled" to tColor
         break
      case "character background"
         set the backColor of char 1 of field "styled" to tColor
         break
   end switch
   put the styledText of field "styled" into tStyled
   put empty into field "styled"
   put "something" into field "styled"
   set the styledText of field "styled" to tStyled
   switch pWhich
      case "paragraph border"
         put tStyled[1]["style"]["borderColor"] into tExportColor
         put the borderColor of line 1 of field "styled" into tImportColor
         break
      case "paragraph background"
         put tStyled[1]["style"]["backgroundColor"] into tExportColor
         put the backColor of line 1 of field "styled" into tImportColor
         break
      case "character foreground"
         put tStyled[1]["runs"][1]["style"]["textColor"] into tExportColor
         put the foreColor of char 1 of field "styled" into tImportColor
         break
      case "character background"
         put tStyled[1]["runs"][1]["style"]["backgroundColor"] into tExportColor
         put the backColor of char 1 of field "styled" into tImportColor
         break
   end switch
   delete field "styled"
   
   TestAssert "styledText export" && pWhich && "color correctly", \
         tColor is tExportColor
   
   TestAssert "styledText" && pWhich && "colour round-trips correctly", \
         tImportColor is tColor
end _TestStyledTextColorRoundTrip
