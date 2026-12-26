script "CoreArraySplit"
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

on TestSplit
   local tResult, tExpected, tRArrow, tLArrow
   put numToCodePoint(0x2192) into tRArrow
   put numToCodePoint(0x2190) into tLArrow

   -- Split by single char
   put "a,b" into tResult
   put empty into tExpected
   put "a" into tExpected[1]
   put "b" into tExpected[2]
   split tResult by ","
   TestAssert "split (native, native)", tResult is tExpected

   put "a," & tRArrow into tResult
   put empty into tExpected
   put "a" into tExpected[1]
   put tRArrow into tExpected[2]
   split tResult by ","
   TestAssert "split (unicode, native)", tResult is tExpected

   put "a" & tRArrow & "b" into tResult
   put empty into tExpected
   put "a" into tExpected[1]
   put "b" into tExpected[2]
   split tResult by tRArrow
   TestAssert "split (unicode, unicode)", tResult is tExpected

   ----------

   put "a:,b" into tResult
   split tResult by ":,"
   TestAssert "split multi (native, native)", tResult is tExpected

   put "a" & tRArrow & tLArrow & "b" into tResult
   split tResult by (tRArrow & tLArrow)
   TestAssert "split multi (unicode, unicode)", tResult is tExpected

   ----------

   put "a:b,c:d" into tResult
   put empty into tExpected
   put "b" into tExpected["a"]
   put "d" into tExpected["c"]
   split tResult by "," and ":"
   TestAssert "split key (native, native)", (tResult is tExpected)

   put "a:b" & tRArrow & "c:d" into tResult
   split tResult by tRArrow and ":"
   TestAssert "split key (unicode, unicode, native)", (tResult is tExpected)

   put "a" & tRArrow & "b,c" & tRArrow & "d" into tResult
   split tResult by "," and tRArrow
   TestAssert "split key (unicode, native, unicode)", (tResult is tExpected)

   ----------

   put "a,b" into tResult
   put empty into tExpected
   put empty into tExpected["a"]
   put empty into tExpected["b"]
   split tResult by "," and ":"
   TestAssert "split key missing (native, native, native)", tResult is tExpected

   put tRArrow & comma & tLArrow into tResult
   put empty into tExpected
   put empty into tExpected[tRArrow]
   put empty into tExpected[tLArrow]
   split tResult by "," and ":"
   TestAssert "split key missing (unicode, native, native)", tResult is tExpected
end TestSplit



on TestSplitByEmpty
   local tResult, tExpected, tRArrow
   put numToCodePoint(0x2192) into tRArrow

   put "a,b" into tResult
   put empty into tExpected
   put tResult into tExpected[1]
   split tResult by empty
   TestAssert "split (native, empty)", tResult is tExpected

   put "a" & tRArrow & "b" into tResult
   put empty into tExpected
   put tResult into tExpected[1]
   split tResult by empty
   TestAssert "split (unicode, empty)", tResult is tExpected

   ----------

   put "a:b,c:d" into tResult
   put empty into tExpected
   put "b,c:d" into tExpected["a"]
   split tResult by empty and ":"
   TestAssert "split key (native, empty, native)", tResult is tExpected

   put "a:b,c:" & tRArrow into tResult
   put empty into tExpected
   put char 3 to -1 of tResult into tExpected["a"]
   split tResult by empty and ":"
   TestAssert "split key (unicode, empty, native)", tResult is tExpected

   ----------

   put "a:b,c:d" into tResult
   put empty into tExpected
   put empty into tExpected["a:b"]
   put empty into tExpected["c:d"]
   split tResult by "," and empty
   TestAssert "split key (native, native, empty)", tResult is tExpected

   put tRArrow & ":b,c:" & tRArrow into tResult
   put empty into tExpected
   put empty into tExpected[tRArrow & ":b"]
   put empty into tExpected["c:" & tRArrow]
   split tResult by "," and empty
   TestAssert "split key (unicode, native, empty)", tResult is tExpected

   ----------

   put "a:b,c:d" into tResult
   put empty into tExpected
   put empty into tExpected[tResult]
   split tResult by empty and empty
   TestAssert "split key (native, empty, empty)", tResult is tExpected

   put "a:b,c:" & tRArrow into tResult
   put empty into tExpected
   put empty into tExpected[tResult]
   split tResult by empty and empty
   TestAssert "split key (unicode, empty, empty)", tResult is tExpected

end TestSplitByEmpty



on TestSplitByColumn
   local tResult, tExpected

   put "a,b:c,d" into tResult
   put empty into tExpected
   put "a:c" into tExpected[1]
   put "b:d" into tExpected[2]
   set the columnDel to ","
   set the rowDel to ":"
   split tResult by column

   TestAssert "split column (native, native, native)", tResult is tExpected

   ----------

   put "a,b:c,d" into tResult
   put empty into tExpected
   put "a,b:c,d" into tExpected[1]
   set the columnDel to empty
   set the rowDel to ":"
   split tResult by column
   TestAssert "split column (native, empty, native)", tResult is tExpected

   put "a,b:c,d" into tResult
   put empty into tExpected
   put "a" into tExpected[1]
   put "b:c" into tExpected[2]
   put "d" into tExpected[3]
   set the columnDel to ","
   set the rowDel to empty
   split tResult by column
   TestAssert "split column (native, native, empty)", tResult is tExpected
end TestSplitByColumn



on TestSplitByRow
   local tResult, tExpected

   put "a,b:c,d" into tResult
   put empty into tExpected
   put "a,b" into tExpected[1]
   put "c,d" into tExpected[2]
   set the columnDel to ","
   set the rowDel to ":"
   split tResult by row
   TestAssert "split row (native, native, native)", tResult is tExpected

   -- The column delimiter isn't actually used when splitting by row.
   put "a,b:c,d" into tResult
   set the columnDel to empty
   set the rowDel to ":"
   split tResult by row
   TestAssert "split row (native, empty, native)", tResult is tExpected

   ----------

   put "a,b:c,d" into tResult
   put empty into tExpected
   put "a,b:c,d" into tExpected[1]
   set the columnDel to ","
   set the rowDel to empty
   split tResult by row
   TestAssert "split row (native, native, empty)", tResult is tExpected
end TestSplitByRow



on TestSplitAsSet
   local tResult, tExpected, tError

   put "a:b" into tResult
   put empty into tExpected
   put true into tExpected["a"]
   put true into tExpected["b"]
   split tResult with ":" as set
   TestAssert "split set (native, native)", tResult is tExpected

   ----------

   put "a:b" into tResult
   put empty into tExpected
   put true into tExpected["a:b"]
   split tResult with empty as set
   TestAssert "split set (native, empty)", tResult is tExpected
end TestSplitAsSet

on TestBug22586
	local tVar
	put "foo" into tVar
	split tVar by return and ":   "
	TestAssert "native split by unfound multi-char delimiter does not crash", true

	put "foo" & numToCodePoint(0x2192) into tVar
	split tVar by return and ":   "
	TestAssert "unicode split by unfound multi-char delimiter does not crash", true
end TestBug22586

on TestBug22962
	local tVar
	put "foo" into tVar
	split tVar by return and ": "
	TestAssert "native split by unfound multi-char delimiter", the keys of tVar is "foo"

	put "foo" & numToCodePoint(0x2192) into tVar
	split tVar by return and ": "
	TestAssert "unicode split by unfound multi-char delimiter", the keys of tVar is "foo" & numToCodePoint(0x2192)
end TestBug22962

-- OXT-Beyond: each row read the text up to the next column delimiter, however far away
-- that was, and all of what was left if there was none: with ten times as many rows it
-- took a hundred times as long, in LiveCode 9.6.3 too
on TestSplitByColumnWhereFewRowsHaveATab
   local tKind, tWhere, tText, tRow, tTime, tColumns, tFirst, tSecond
   repeat for each item tKind in "plain,Greek"
      repeat for each item tWhere in "nowhere,in the last row,in each thousandth row"
         put empty into tText
         put empty into tSecond
         repeat with tRow = 1 to 100000
            put "row" && tRow after tText
            if tKind is "Greek" and tRow is 7 then
               put numToCodepoint(0x3B1) after tText
            end if
            if (tWhere is "in the last row" and tRow is 100000) or (tWhere is "in each thousandth row" and tRow mod 1000 is 0) then
               put tab & "value" && tRow after tText
               put "value" && tRow after tSecond
            end if
            put return after tText
            put return after tSecond
         end repeat
         delete the last char of tText
         delete the last char of tSecond
         put tText into tColumns
         put the milliseconds into tTime
         split tColumns by column
         put the milliseconds - tTime into tTime
         TestAssert merge("it takes no minutes, [[tKind]], [[tWhere]]"), tTime < 10000

         put tText into tFirst
         set the itemDelimiter to tab
         TestAssert merge("line 1000 of the first column, [[tKind]], [[tWhere]]"), line 1000 of tColumns[1] is item 1 of line 1000 of tText
         TestAssert merge("the last line of it, [[tKind]], [[tWhere]]"), the last line of tColumns[1] is item 1 of the last line of tText
         TestAssert merge("as many lines, [[tKind]], [[tWhere]]"), the number of lines of tColumns[1] is 100000
         if tWhere is "nowhere" then
            TestAssert merge("one column, [[tKind]]"), the number of elements of tColumns is 1 and tColumns[1] is tText
         else
            TestAssert merge("two columns, [[tKind]], [[tWhere]]"), the number of elements of tColumns is 2 and tColumns[2] is tSecond
         end if
         set the itemDelimiter to comma
      end repeat
   end repeat
end TestSplitByColumnWhereFewRowsHaveATab

-- OXT-Beyond: delimiters of several characters that begin in one another
on TestSplitByColumnWithDelimitersThatOverlap
   local tColumns
   set the rowDelimiter to ";;"
   set the columnDelimiter to ";"
   put "a;b;;c;;;d;;" into tColumns
   split tColumns by column
   TestAssert "a row delimiter that begins with the column's", tColumns[1] is "a;;c;;" and tColumns[2] is "b;;;;d"
   set the rowDelimiter to ";,"
   set the columnDelimiter to ",a"
   put "1,a2;,a3,a4;,5" into tColumns
   split tColumns by column
   TestAssert "a column delimiter that begins in the row's", tColumns[1] is "1;,a3;,5" and tColumns[2] is "2;,4;,"
end TestSplitByColumnWithDelimitersThatOverlap
