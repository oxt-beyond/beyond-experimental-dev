script "CoreFieldTabLists"
/*
Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

-- The tab stops and tab alignments of a field and of its lines, through
-- every way the engine makes or frees their lists: each property set
-- twice and read, a copy of the field, the htmlText and the styledText
-- that set them, and a save and a load. The engine made these lists with
-- one function and freed them with another (delete for what malloc made,
-- free for what new[] made). That was harmless with the allocators the
-- engine runs on, so these results are the ones an older engine gives,
-- but an engine built with AddressSanitizer ended on each of them
-- (.github/workflows/asan.yml runs these tests on one every night).

local sFiles

on TestSetup
   create stack "TabLists"
   set the defaultStack to "TabLists"
end TestSetup

on TestTearDown
   local tFile
   if there is a stack "TabLists" then
      delete stack "TabLists"
   end if
   repeat for each element tFile in sFiles
      if there is a file tFile then
         delete file tFile
      end if
   end repeat
   put empty into sFiles
end TestTearDown

private function _Field pName
   set the defaultStack to "TabLists"
   create field pName
   return the long id of it
end _Field

on TestAFieldsTabStopsAreSetAgainAndCopied
   local tField, tCopy
   put _Field("Tabbed") into tField
   set the tabStops of tField to "10,20"
   set the tabStops of tField to "30,60,90"
   set the tabAlign of tField to "left,center,right"
   set the tabAlign of tField to "right,left"
   TestAssert "the tab stops set last", the tabStops of tField is "30,60,90"
   TestAssert "the tab alignments set last", the tabAlign of tField is "right,left"

   clone tField
   put it into tCopy
   TestAssert "a copy has the tab stops", the tabStops of tCopy is "30,60,90"
   TestAssert "a copy has the tab alignments", the tabAlign of tCopy is "right,left"
   delete tCopy

   set the tabStops of tField to empty
   TestAssert "the tab stops can be emptied", the tabStops of tField is empty
   TestAssert "the original keeps its alignments", the tabAlign of tField is "right,left"
end TestAFieldsTabStopsAreSetAgainAndCopied

on TestALinesTabStopsAreSetAgainAndCopied
   local tField, tCopy
   put _Field("Lines") into tField
   set the tabStops of tField to "30,60,90"
   set the text of tField to "a" & tab & "b" & return & "c" & tab & "d"
   set the tabStops of line 1 of tField to "15,30"
   set the tabStops of line 1 of tField to "25,50,75"
   set the tabAlign of line 1 of tField to "center"
   set the tabAlign of line 1 of tField to "right,center"
   TestAssert "the line's tab stops set last", the tabStops of line 1 of tField is "25,50,75"
   TestAssert "the line's tab widths", the tabWidths of line 1 of tField is "25,25,25"
   TestAssert "the line's tab alignments set last", the tabAlign of line 1 of tField is "right,center"
   TestAssert "a line without its own has none", the tabStops of line 2 of tField is empty
   TestAssert "a line without its own has the field's in effect", \
         the effective tabStops of line 2 of tField is "30,60,90"

   clone tField
   put it into tCopy
   TestAssert "a copy's line has the tab stops", the tabStops of line 1 of tCopy is "25,50,75"
   TestAssert "a copy's line has the tab alignments", the tabAlign of line 1 of tCopy is "right,center"
   TestAssert "a copy's other line has none", the tabStops of line 2 of tCopy is empty
   delete tCopy

   set the tabStops of line 1 of tField to empty
   TestAssert "the line's tab stops can be emptied", the tabStops of line 1 of tField is empty
   TestAssert "the emptied line has the field's in effect", \
         the effective tabStops of line 1 of tField is "30,60,90"
end TestALinesTabStopsAreSetAgainAndCopied

on TestTheHtmlTextAndStyledTextSetALinesTabStops
   local tField, tOther, tStyled
   put _Field("Html") into tField
   set the htmlText of tField to "<p tabstops=" & quote & "10,20" & quote && \
         "tabalign=" & quote & "center" & quote & ">a" & tab & "b</p><p>c</p>"
   TestAssert "the htmlText's tab stops", the tabStops of line 1 of tField is "10,20"
   TestAssert "the htmlText's tab alignments", the tabAlign of line 1 of tField is "center"
   TestAssert "the htmlText gives them back", the htmlText of tField contains \
         "<p tabstops=" & quote & "10,20" & quote && "tabalign=" & quote & "center" & quote & ">"

   -- the second tabstops of a tag replaces the first
   set the htmlText of tField to "<p tabstops=" & quote & "10" & quote && \
         "tabstops=" & quote & "40,80" & quote & ">x</p>"
   TestAssert "the tag's last tab stops", the tabStops of line 1 of tField is "40,80"

   -- tab stops that are not numbers are left out, as before
   set the htmlText of tField to "<p tabstops=" & quote & "10,x" & quote & ">y</p>"
   TestAssert "tab stops that are not numbers", the tabStops of line 1 of tField is empty

   set the htmlText of tField to "<p tabstops=" & quote & "40,80" & quote & ">x</p>"
   put the styledText of tField into tStyled
   TestAssert "the styledText has them", tStyled[1]["style"]["tabStops"] is "40,80"
   put _Field("Styled") into tOther
   set the styledText of tOther to tStyled
   TestAssert "the styledText sets them", the tabStops of line 1 of tOther is "40,80"
end TestTheHtmlTextAndStyledTextSetALinesTabStops

private function _Tabs pField
   return the tabStops of pField & "/" & the tabAlign of pField & "/" & \
         the tabStops of line 1 of pField & "/" & the tabAlign of line 1 of pField & "/" & \
         the tabStops of line 2 of pField
end _Tabs

on TestTabStopsComeBackFromTheFile
   TestSkipIfNot "write"

   local tField, tBefore, tFormat, tFile, tAfter
   put _Field("Saved") into tField
   set the tabStops of tField to "30,60,90"
   set the tabAlign of tField to "right,left"
   set the text of tField to "a" & tab & "b" & return & "c" & tab & "d"
   set the tabStops of line 1 of tField to "25,50,75"
   set the tabAlign of line 1 of tField to "right,center"
   put _Tabs(tField) into tBefore

   -- a line's tab stops are kept from the 5.5 format on
   repeat for each item tFormat in "5.5,7.0,8.1,newest"
      put the tempName into tFile
      put tFile into sFiles[tFormat]
      if tFormat is "newest" then
         save stack "TabLists" as tFile with newest format
      else
         save stack "TabLists" as tFile with format tFormat
      end if
      TestAssert "format" && tFormat & ": saved", the result is empty
   end repeat
   delete stack "TabLists"

   repeat for each item tFormat in "5.5,7.0,8.1,newest"
      put _Tabs(the long id of field "Saved" of stack sFiles[tFormat]) into tAfter
      TestAssert "format" && tFormat & ": the tab stops come back", tAfter is tBefore
      delete stack "TabLists"
   end repeat
end TestTabStopsComeBackFromTheFile

-- Where the letters of a line begin: its columns
private function _Columns pField
   local tPlaces, tChar
   repeat with tChar = 1 to 5 step 2
      put item 1 of the formattedRect of char tChar of pField & comma after tPlaces
   end repeat
   return char 1 to -2 of tPlaces
end _Columns

-- Html can give a line a list of tab stops with none in it. Its columns were drawn over
-- each other then, and grid lines read what was beside the list.
on TestALinesEmptyListOfTabStopsIsNone
   local tField, tGrid, tColumns, tText
   put _Field("Empty") into tField
   set the width of tField to 300
   set the tabStops of tField to "50,120"
   put "a&#9;b&#9;c</p>" into tText
   repeat for each item tGrid in ", vgrid"
      set the htmlText of tField to "<p" & tGrid & ">" & tText
      put _Columns(tField) into tColumns
      TestAssert "the field's tab stops are used" & tGrid, item 2 of tColumns - item 1 of tColumns is 50 \
            and item 3 of tColumns - item 1 of tColumns is 120

      set the htmlText of tField to "<p tabstops=" & quote & quote & tGrid & ">" & tText
      TestAssert "an empty list has the same columns" & tGrid, _Columns(tField) is tColumns
      TestAssert "the line has no tab stops of its own" & tGrid, the tabStops of line 1 of tField is empty
      TestAssert "nor tab widths" & tGrid, the tabWidths of line 1 of tField is empty
      TestAssert "the field's are in effect" & tGrid, the effective tabStops of line 1 of tField is "50,120"
      TestAssert "the field's widths are" & tGrid, the effective tabWidths of line 1 of tField is "50,70"

      set the htmlText of tField to "<p tabstops" & tGrid & ">" & tText
      TestAssert "one without a value has them too" & tGrid, _Columns(tField) is tColumns
   end repeat
end TestALinesEmptyListOfTabStopsIsNone

-- Which columns of a field's picture have a dark pixel in one of its rows, from the field's left side
private function _DarkColumns pField, pRow
   local tData, tPixels, tWidth, tX, tColumns
   export snapshot from pField to tData as PNG
   set the text of image "Picture" to tData
   put the formattedWidth of image "Picture" into tWidth
   set the width of image "Picture" to tWidth
   set the height of image "Picture" to the formattedHeight of image "Picture"
   put the imageData of image "Picture" into tPixels
   repeat with tX = 0 to tWidth - 1
      if byteToNum(byte (pRow * tWidth + tX) * 4 + 3 of tPixels) < 128 then put tX & comma after tColumns
   end repeat
   return char 1 to -2 of tColumns
end _DarkColumns

-- The lines of a grid go on behind the last tab stop, as far apart as the last two. With only
-- one tab stop at 0, which hides the column, that was no distance, and drawing never ended.
on TestGridLinesEndWhereNoneFollow
   local tField, tPlace, tCase, tStops, tColumns, tFirst, tColumn, tPlaces
   put _Field("Grid") into tField
   open stack "TabLists"
   create image "Picture"
   hide image "Picture"
   set the rect of tField to 10, 10, 210, 90
   set the showBorder of tField to false
   set the margins of tField to 11
   set the opaque of tField to true
   set the backgroundColor of tField to "white"
   set the borderColor of tField to "black"
   -- (no insertion point, which would be one more dark column)
   set the traversalOn of tField to false
   set the text of tField to space & return & space
   -- the field's own tab stops are drawn below its text, and a line's own beside the line
   repeat for each item tPlace in "field,line"
      repeat for each line tCase in "60:70,130,190" & return & "50,110:60,120,180" & return & \
            "50,50:60" & return & "0,90:10,100,190" & return & "0,0:10" & return & "0:10"
         set the itemDelimiter to ":"
         put item 1 of tCase into tStops
         put item 2 of tCase into tPlaces
         set the itemDelimiter to comma
         if tPlace is "field" then
            set the vGrid of tField to true
            set the tabStops of tField to tStops
            put _DarkColumns(tField, 70) into tColumns
         else
            set the vGrid of tField to false
            set the tabStops of tField to empty
            set the vGrid of line 1 of tField to true
            set the tabStops of line 1 of tField to tStops
            put _DarkColumns(tField, 16) into tColumns
         end if
         TestAssert tPlace && tStops & ": lines at" && tPlaces && "(" & tColumns & ")", tColumns is tPlaces
      end repeat
   end repeat
end TestGridLinesEndWhereNoneFollow
