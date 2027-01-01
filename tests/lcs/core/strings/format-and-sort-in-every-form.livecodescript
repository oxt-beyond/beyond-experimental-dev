script "CoreStringsFormatAndSortInEveryForm"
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

-- Each escape and each kind of number that "format" knows, and "sort" by every kind of
-- key: in both directions, by the whole line and by a part of it, with lines that are no
-- number or no date, or have one at their start alone.

-- A text with "<10>" for a character that can't be seen
private function _Seen pText
   local tChar, tSeen
   repeat for each char tChar in pText
      if charToNum(tChar) < 32 or charToNum(tChar) > 126 then put "<" & charToNum(tChar) & ">" after tSeen
      else put tChar after tSeen
   end repeat
   return tSeen
end _Seen

on TestFormat
   local tCase, tForm
   set the itemDelimiter to "="
   repeat for each line tCase in _Formats()
      put item 1 of tCase into tForm
      TestAssertIs "format of" && quote & tForm & quote, _Seen(format(tForm, 65)), item 2 of tCase
   end repeat
end TestFormat

private function _Formats
   return "\b=<8>" & return & "\f=<12>" & return & "\r=<13>" & return & "\v=<11>" & return & "\a=<7>" & return \
         & "\t=<9>" & return & "\n=<10>" & return & "\?=?" & return & "\'='" & return & "\\=\" & return \
         & "\101=A" & return & "\7=<7>" & return & "\1234=S4" & return & "\x4A=J" & return & "\x4a=J" & return \
         & "%ld=65" & return & "%5ld=   65" & return & "%hd=65" & return & "%i=65" & return & "%u=65" & return \
         & "%-5d|=65   |" & return & "%+d=+65" & return & "%05d=00065" & return \
         & "%x=41" & return & "%X=41" & return & "%lx=41" & return & "%o=101" & return \
         & "%c=A" & return & "%5c|=    A|" & return & "%-5c|=A    |" & return \
         & "%s=65" & return & "%5s|=   65|" & return & "%-5s|=65   |" & return \
         & "%5.1f= 65.0" & return & "%e=6.500000e+01" & return & "%g=65" & return & "%%=%"
end _Formats

on TestSort
   local tCase, tLines, tSort
   repeat for each line tCase in _Sorts()
      set the itemDelimiter to ":"
      put item 1 of tCase into tSort
      put "10 b" & return & "  9 a" & return & "9 c" & return & "1/2/20 x" & return & "B 3" & return \
            & "a 20" & return & "-5z" & return & "5/6/2001" & return & "1e2" into tLines
      do "sort lines of tLines" && tSort
      replace return with "|" in tLines
      TestAssertIs "sort" && tSort, tLines, item 2 of tCase
   end repeat
end TestSort

-- (A line that is no number or no date is before the others, and those that are alike stay
-- in the order they had, in both directions)
private function _Sorts
   return "ascending:  9 a|-5z|1/2/20 x|10 b|1e2|5/6/2001|9 c|a 20|B 3" & return \
         & "descending:B 3|a 20|9 c|5/6/2001|1e2|10 b|1/2/20 x|-5z|  9 a" & return \
         & "numeric:B 3|a 20|-5z|1/2/20 x|5/6/2001|  9 a|9 c|10 b|1e2" & return \
         & "descending numeric:1e2|10 b|  9 a|9 c|5/6/2001|1/2/20 x|-5z|B 3|a 20" & return \
         & "dateTime:10 b|  9 a|9 c|1/2/20 x|B 3|a 20|-5z|1e2|5/6/2001" & return \
         & "descending dateTime:5/6/2001|1e2|10 b|  9 a|9 c|1/2/20 x|B 3|a 20|-5z" & return \
         & "binary:  9 a|-5z|1/2/20 x|10 b|1e2|5/6/2001|9 c|B 3|a 20" & return \
         & "descending binary:a 20|B 3|9 c|5/6/2001|1e2|10 b|1/2/20 x|-5z|  9 a" & return \
         & "numeric by word 2 of each:10 b|  9 a|9 c|1/2/20 x|-5z|5/6/2001|1e2|B 3|a 20" & return \
         & "by word 2 of each:-5z|5/6/2001|1e2|a 20|B 3|  9 a|10 b|9 c|1/2/20 x" & return \
         & "dateTime by each:10 b|  9 a|9 c|1/2/20 x|B 3|a 20|-5z|1e2|5/6/2001" & return \
         & "binary by word 1 of each:-5z|1/2/20 x|10 b|1e2|5/6/2001|  9 a|9 c|B 3|a 20" & return \
         & "descending binary by word 1 of each:a 20|B 3|  9 a|9 c|5/6/2001|1e2|10 b|1/2/20 x|-5z" & return \
         & "numeric by each:B 3|a 20|-5z|1/2/20 x|5/6/2001|  9 a|9 c|10 b|1e2"
end _Sorts
