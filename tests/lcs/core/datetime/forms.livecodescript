script "CoreDatetimeSystemFormats"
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
How dates and times are read and written: texts, and what the engine makes of them, in
lcs-input-files/dates-read.txt and lcs-input-files/dates-written.txt. They have what
LiveCode 9.6.3 made of them. (The dates are of the years 1972 to 2036, and at hours at
which no clock is changed: with those every engine gives the same in every time zone.)
*/

private function _Lines pFile
   local tText, tLine, tLines
   put URL ("file:" & TestGetEngineRepositoryPath() & "/tests/lcs-input-files/" & pFile) into tText
   repeat for each line tLine in tText
      if char 1 of tLine is not "#" then put tLine & return after tLines
   end repeat
   return tLines
end _Lines

private function _Today
   local tToday
   put the date into tToday
   convert tToday to dateItems
   return item 1 to 3 of tToday
end _Today

-- What each form reads, as the file has it: "1 3: 2020,10,30,0,0,0,6"
private function _WhatIsRead pText, pToday
   local tForm, tNumber, tValue, tForms, tList
   repeat for each item tForm in "any,short date,abbreviated date,long date,short time,long time," & \
         "dateItems,internet date,short date and long time,long time and long date"
      add 1 to tNumber
      put pText into tValue
      if tForm is "any" then
         convert tValue to dateItems
      else
         do "convert tValue from" && tForm && "to dateItems"
      end if
      if the result is not empty then
         if tValue is not pText then put "changed" after tList
         next repeat
      end if
      if item 1 to 3 of tValue is pToday then
         put "today," & item 4 to 6 of tValue into tValue
      else if item 1 of tValue is item 1 of pToday and item 1 of pToday is not in pText then
         put "year," & item 2 to 6 of tValue into tValue
      end if
      if tForms[tValue] is empty then
         put tValue & return after tList
      end if
      put space & tNumber after tForms[tValue]
   end repeat

   local tLine, tRead
   repeat for each line tLine in tList
      put tab & char 2 to -1 of tForms[tLine] & ":" && tLine after tRead
   end repeat
   return tRead
end _WhatIsRead

on TestReading
   local tLines, tLine, tToday, tRead, tWrong, tCount
   put _Lines("dates-read.txt") into tLines
   repeat for each line tLine in tLines
      add 1 to tCount
      put char 1 to (offset(tab, tLine & tab) - 1) of tLine into tRead
      repeat
         put _Today() into tToday
         get tRead & _WhatIsRead(tRead, tToday)
         -- (not over midnight)
         if _Today() is tToday then exit repeat
      end repeat
      if it is not tLine then put it & return after tWrong
   end repeat
   TestAssert "there are texts to read", tCount > 250
   TestAssertIs "texts that are read in another way than before", tWrong, empty
end TestReading

on TestReadingIsADate
   -- "is a date" is what convert can read without a form
   local tLines, tLine, tRead, tWrong
   put _Lines("dates-read.txt") into tLines
   set the itemDelimiter to tab
   repeat for each line tLine in tLines
      -- the first form is "1:", or "1" and others
      put char 1 to 2 of item 2 of tLine is among the items of ("1:" & tab & "1 ") into tRead
      if (item 1 of tLine is a date) is not tRead or (item 1 of tLine is not a date) is tRead then
         put item 1 of tLine & return after tWrong
      end if
   end repeat
   TestAssertIs "texts that are a date, or none, as they were not before", tWrong, empty
end TestReadingIsADate

on TestWriting
   local tLines, tLine, tDate, tForm, tValue, tWritten, tWrong, tCount
   set the twelveHourTime to true
   put _Lines("dates-written.txt") into tLines
   repeat for each line tLine in tLines
      add 1 to tCount
      put char 1 to (offset(tab, tLine) - 1) of tLine into tDate
      put tDate into tWritten
      repeat for each item tForm in "dateItems,short date,abbreviated date,long date,short time,long time," & \
            "internet date,short date and long time,abbreviated time and long date"
         put tDate into tValue
         do "convert tValue from dateItems to" && tForm
         if tForm is "internet date" then put word 1 to -2 of tValue into tValue
         put tab & tValue after tWritten
      end repeat
      set the twelveHourTime to false
      repeat for each item tForm in "short time,long time"
         put tDate into tValue
         do "convert tValue from dateItems to" && tForm
         put tab & tValue after tWritten
      end repeat
      set the twelveHourTime to true
      if tWritten is not tLine then put tWritten & return after tWrong
   end repeat
   TestAssert "there are dates to write", tCount > 50
   TestAssertIs "dates that are written in another way than before", tWrong, empty
end TestWriting
