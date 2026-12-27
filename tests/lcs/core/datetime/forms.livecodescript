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

private function _Converted pValue, pForms
   do "convert pValue to" && pForms
   if the result is not empty then return the result
   return pValue
end _Converted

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

on TestHalfOfASecondForm
   -- "long long date" is a long date and half of a second form, and with "date and time
   -- and date" the second form is one that there is none of. LiveCode 9.6.3 compiles them,
   -- and ended when it came to them
   constant kDate = "2026,3,5,14,7,9,5"
   set the twelveHourTime to true
   TestAssertIs "long long date", _Converted(kDate, "long long date"), "Thursday, March 5, 2026"
   TestAssertIs "short long date", _Converted(kDate, "short long date"), "3/5/26"
   TestAssertIs "abbreviated short time", _Converted(kDate, "abbreviated short time"), "2:07 PM"
   TestAssertIs "long short dateItems", _Converted(kDate, "long short dateItems"), kDate
   TestAssertIs "date and time and date", _Converted(kDate, "date and time and date"), "3/5/26"
   TestAssertIs "time and date and time", _Converted(kDate, "time and date and time"), "2:07 PM"
   TestAssertIs "english time and system date and english time", \
         _Converted(kDate, "english time and system date and english time"), "2:07 PM"

   -- Two whole forms are both there, whatever they are
   TestAssertIs "date and time", _Converted(kDate, "date and time"), "3/5/26 2:07 PM"
   TestAssertIs "long time and long time", _Converted(kDate, "long time and long time"), "2:07:09 PM 2:07:09 PM"
   TestAssertIs "time and date and long date", _Converted(kDate, "time and date and long date"), "2:07 PM Thursday, March 5, 2026"

   -- What is read with half of a second form is no date, as before
   local tValue
   put "3/5/26" into tValue
   convert tValue from long short date to dateItems
   TestAssertIs "from long short date", tValue && the result, "3/5/26 invalid date"
end TestHalfOfASecondForm

on TestSecondsBefore1970
   -- Everywhere but on Windows and macOS each of them came out one second late
   local tSeconds, tValue
   repeat for each item tSeconds in "0,-1,-2,-59,-60,-3600,-86399,-86400,-86401,-1000000000,-2208988800,-6000000000"
      put tSeconds into tValue
      convert tValue from seconds to dateItems
      convert tValue from dateItems to seconds
      TestAssertIs "there and back:" && tSeconds, tValue, tSeconds
   end repeat

   -- (in universal time, so that the answers hold in every time zone)
   put -1 into tValue
   convert tValue from seconds to internet date
   put "Wed, 31 Dec 1969 23:59:59 +0000" into tSeconds
   convert tSeconds from internet date to seconds
   TestAssertIs "the last second of 1969", tSeconds, -1
   convert tValue from internet date to seconds
   TestAssertIs "as an internet date", tValue, -1
end TestSecondsBefore1970

on TestWeekdaysBeforeTheYearOne
   -- The calendar comes again after 400 years, also in the year 0 and before it
   local tDay, tEarly, tLate
   repeat for each item tDay in "1:1,1:31,2:28,2:29,3:1,7:14,12:31"
      replace ":" with comma in tDay
      put _Converted("0000," & tDay & ",12,0,0,1", "long date") into tEarly
      put _Converted("0400," & tDay & ",12,0,0,1", "long date") into tLate
      TestAssertIs "the year 0," && tDay, word 1 to 3 of tEarly, word 1 to 3 of tLate
      put _Converted("-0400," & tDay & ",12,0,0,1", "long date") into tEarly
      TestAssertIs "the year -400," && tDay, word 1 to 3 of tEarly, word 1 to 3 of tLate
   end repeat
end TestWeekdaysBeforeTheYearOne

on TestAnHourThatComesTwice
   -- When the clocks go back, 1:30 comes twice. It is the first one, whatever was converted
   -- before: Linux took the one that fitted the date before. (Only there can a script give
   -- the engine another time zone.)
   TestSkipIfNot "platform", "Linux"
   local tZone, tDay, tOther, tValue, tAnswers
   put $TZ into tZone
   put "EST5EDT,M3.2.0,M11.1.0" into $TZ
   repeat for each item tDay in "7/1/2026,1/1/2026"
      repeat for each item tValue in "11/1/2026 12:59 AM,11/1/2026 1:30 AM,11/1/2026 2:00 AM,3/8/2026 1:59 AM,3/8/2026 2:30 AM,3/8/2026 3:00 AM"
         put tDay into tOther
         convert tOther to seconds
         convert tValue to seconds
         put tValue & comma after tAnswers
      end repeat
      put return after tAnswers
   end repeat
   if tZone is empty then
      delete variable $TZ
   else
      put tZone into $TZ
   end if
   get "1793509140,1793511000,1793516400,1772953140,1772955000,1772953200,"
   TestAssertIs "after a day in summer", line 1 of tAnswers, it
   TestAssertIs "after a day in winter", line 2 of tAnswers, it
end TestAnHourThatComesTwice
