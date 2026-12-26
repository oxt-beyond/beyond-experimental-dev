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
The system's forms of dates and times: "the system date", "convert ... to short
system time", the system monthNames. They follow the settings of whoever uses the
computer, so what every platform is asked here is what holds with any setting. On
Linux the language is a variable of the environment, and an engine that is started
with another one says what it writes then (_system-formats.livecodescript).
*/

constant kDate = "2026,3,5,14,7,9,5"

private function _Converted pValue, pFrom, pTo
   do "convert pValue from" && pFrom && "to" && pTo
   return pValue
end _Converted

-- A date that was written in one of the system's forms can be read again
on TestDatesCanBeReadAgain
   local tForm
   repeat for each item tForm in "short system date,abbreviated system date,long system date"
      get _Converted(kDate, "dateItems", tForm)
      TestDiagnostic tForm & ":" && it
      TestAssertIs tForm, item 1 to 3 of _Converted(it, tForm, "dateItems"), "2026,3,5"
   end repeat
end TestDatesCanBeReadAgain

-- On Linux the 12-hour times had no AM or PM, or were empty
on TestTimesCanBeReadAgain
   local tForm, tTwelve
   repeat for each item tTwelve in "true,false"
      set the twelveHourTime to tTwelve
      get _Converted(kDate, "dateItems", "short system time")
      TestDiagnostic "short system time, twelveHourTime" && tTwelve & ":" && it
      TestAssertIs "short, twelveHourTime" && tTwelve, \
            item 4 to 5 of _Converted(it, "short system time", "dateItems"), "14,7"
      get _Converted(kDate, "dateItems", "long system time")
      TestAssertIs "long, twelveHourTime" && tTwelve, \
            item 4 to 6 of _Converted(it, "long system time", "dateItems"), "14,7,9"
   end repeat
end TestTimesCanBeReadAgain

-- With the useSystemDate they are the forms that need no "system"
on TestUseSystemDate
   local tForm
   repeat for each item tForm in "short date,abbreviated date,long date,short time,abbreviated time,long time"
      set the useSystemDate to false
      get _Converted(kDate, "dateItems", word 1 of tForm && "system" && word 2 of tForm)
      set the useSystemDate to true
      TestAssertIs tForm, _InSystemForm(tForm), it
      set the useSystemDate to false
      TestAssertIs "the english" && tForm, _Converted(kDate, "dateItems", word 1 of tForm && "english" && word 2 of tForm), \
            _Converted(kDate, "dateItems", tForm)
   end repeat
end TestUseSystemDate

-- (the useSystemDate is of the handler that sets it)
private function _InSystemForm pForm
   local tValue
   put kDate into tValue
   set the useSystemDate to true
   do "convert tValue from dateItems to" && pForm
   return tValue
end _InSystemForm

on TestTheSystemDate
   local tBefore, tAfter
   -- (once more if it is midnight just now)
   repeat 2 times
      put the date into tBefore
      get the short system date
      put the date into tAfter
      if tBefore is tAfter then exit repeat
   end repeat
   TestAssertIs "the system date is today", _Converted(it, "short system date", "short date"), \
         _Converted(tBefore, "short date", "short date")
   TestAssertIs "the system date is the short one", the system date, the short system date
   TestAssert "the system time is a time", the system time is not empty
end TestTheSystemDate

on TestNames
   TestAssertIs "months", the number of lines of the system monthNames, 12
   TestAssertIs "short names of months", the number of lines of the abbreviated system monthNames, 12
   TestAssertIs "days", the number of lines of the system weekdayNames, 7
   TestAssertIs "short names of days", the number of lines of the abbreviated system weekdayNames, 7
   TestAssertIs "months as numbers", the short system monthNames, \
         "1" & LF & "2" & LF & "3" & LF & "4" & LF & "5" & LF & "6" & LF & \
         "7" & LF & "8" & LF & "9" & LF & "10" & LF & "11" & LF & "12"
   TestAssertIs "days as numbers", the short system weekdayNames, \
         "1" & LF & "2" & LF & "3" & LF & "4" & LF & "5" & LF & "6" & LF & "7"
   TestAssert "none is empty", empty is not among the lines of the system monthNames and \
         empty is not among the lines of the system weekdayNames
end TestNames

-- The first of the weekdayNames is Sunday's in every language, and the names are
-- those in the long date
on TestNamesInTheLongDate
   local tDay, tMonth
   get the long system dateFormat
   TestDiagnostic "the long system dateFormat:" && it
   if it contains "%A" then
      repeat with tDay = 1 to 7
         -- 1 March 2026 is a Sunday
         TestAssert "day" && tDay, _Converted("2026,3," & tDay & ",12,0,0,1", "dateItems", "long system date") contains \
               line tDay of the system weekdayNames
      end repeat
   else
      TestSkip "names of days", "the user's long date has none"
   end if
   if it contains "%B" then
      repeat with tMonth = 1 to 12
         TestAssert "month" && tMonth, _Converted("2026," & tMonth & ",2,12,0,0,1", "dateItems", "long system date") contains \
               line tMonth of the system monthNames
      end repeat
   else
      TestSkip "names of months", "the user's long date has none"
   end if
end TestNamesInTheLongDate

////////////////////////////////////////////////////////////////////////////////

-- What an engine says that was started with a language: _system-formats.livecodescript.
-- Every Linux has the language "C". For another one this computer needs what its
-- package manager calls "locales": the result is "skip" where it has it not
private function _InLanguage pLanguage
   local tFolder, tStack, tOptions, tEngine, tAnswers, tLine, tCommand
   TestSkipIfNot "platform", "Linux"
   put the effective filename of me into tStack
   set the itemDelimiter to slash
   put "_system-formats.livecodescript" into item -1 of tStack
   if the environment contains "command line" then put "-ui" into tOptions
   set the itemDelimiter to ":"
   -- (the address is <host>:<engine path>)
   put item 2 to -1 of the address into tEngine
   if pLanguage is not "C" then
      put TestMakeFolder() into tFolder
      get shell(format("localedef -i %s -f UTF-8 '%s/%s.UTF-8' 2>&1", pLanguage, tFolder, pLanguage))
      if there is no file (tFolder & slash & pLanguage & ".UTF-8/LC_TIME") then
         TestDiagnostic it
         TestRemoveFolder tFolder
         throw "SKIP this computer cannot make the language" && pLanguage
      end if
      put format("LOCPATH='%s' LC_ALL=%s.UTF-8", tFolder, pLanguage) into tCommand
   else
      put "LC_ALL=C" into tCommand
   end if
   get shell(tCommand && format("exec \"%s\" %s \"%s\"", tEngine, tOptions, tStack))
   if tFolder is not empty then TestRemoveFolder tFolder
   repeat for each line tLine in textDecode(it, "UTF-8")
      TestDiagnostic tLine
      put char (offset(": ", tLine) + 2) to -1 of tLine into tAnswers[char 1 to (offset(": ", tLine) - 1) of tLine]
   end repeat
   return tAnswers
end _InLanguage

on TestEnglish
   local tSays
   put _InLanguage("C") into tSays
   TestAssertIs "times have AM and PM", tSays["times"], \
         "02:07 PM|09:05 AM|12:30 AM|12:00 PM|" & \
         "02:07 PM|09:05 AM|12:30 AM|12:00 PM|" & \
         "02:07:09 PM|09:05:00 AM|12:30:01 AM|12:00:59 PM"
   TestAssertIs "times of 24 hours", tSays["24-hour times"], "14:07|00:30|14:07:09|00:30:01"
   TestAssertIs "dates", tSays["dates"], "03/05/26|Thu, Mar 5, 2026|Thursday, March 5, 2026"
   TestAssertIs "formats", tSays["formats"], "%m/%d/%y|%a, %b %#d, %#Y|%A, %B %#d, %#Y"
   TestAssertIs "read back", tSays["read back"], "14,7,0|14,7,9|2026,3,5|2026,3,5"
   TestAssertIs "read without its form", tSays["read without its form"], "14,7,9|2026,3,5,14,7,0,5"
end TestEnglish

-- German has no AM and PM, so that its times have 24 hours with any twelveHourTime
on TestGerman
   local tSays
   put _InLanguage("de_DE") into tSays
   TestAssertIs "times", tSays["times"], \
         "14:07|09:05|00:30|12:00|14:07|09:05|00:30|12:00|14:07:09|09:05:00|00:30:01|12:00:59"
   TestAssertIs "times of 24 hours", tSays["24-hour times"], "14:07|00:30|14:07:09|00:30:01"
   TestAssertIs "dates", tSays["dates"], \
         "05.03.2026|Do, M" & numToCodepoint(0xE4) & "r 5, 2026|Donnerstag, M" & numToCodepoint(0xE4) & "rz 5, 2026"
   TestAssertIs "months", item 1 to 3 of _Items(tSays["months"]), "Januar,Februar,M" & numToCodepoint(0xE4) & "rz"
   TestAssertIs "days", _Items(tSays["days"]), "Sonntag,Montag,Dienstag,Mittwoch,Donnerstag,Freitag,Samstag"
   TestAssertIs "short names of days", _Items(tSays["abbreviated days"]), "So,Mo,Di,Mi,Do,Fr,Sa"
   TestAssertIs "read back", tSays["read back"], "14,7,0|14,7,9|2026,3,5|2026,3,5"
   TestAssertIs "read without its form", tSays["read without its form"], "14,7,9|2026,3,5,14,7,0,5"
end TestGerman

private function _Items pText
   replace "|" with comma in pText
   return pText
end _Items

-- Its own words for AM and PM, before the hour, and units in place of the colons
on TestJapanese
   local tSays, tAM, tPM, tHour, tMinute, tSecond
   put _InLanguage("ja_JP") into tSays
   put numToCodepoint(0x5348) & numToCodepoint(0x524D) into tAM
   put numToCodepoint(0x5348) & numToCodepoint(0x5F8C) into tPM
   put numToCodepoint(0x6642) into tHour
   put numToCodepoint(0x5206) into tMinute
   put numToCodepoint(0x79D2) into tSecond
   set the itemDelimiter to "|"
   TestAssertIs "short", item 1 to 2 of tSays["times"], \
         tPM & "02" & tHour & "07" & tMinute & "|" & tAM & "09" & tHour & "05" & tMinute
   TestAssertIs "long", item 9 of tSays["times"], tPM & "02" & tHour & "07" & tMinute & "09" & tSecond
   TestAssertIs "read back", tSays["read back"], "14,7,0|14,7,9|2026,3,5|2026,3,5"
   TestAssertIs "read without its form", tSays["read without its form"], "14,7,9|2026,3,5,14,7,0,5"
end TestJapanese

-- Formats with parts that the engine has other names for: a day and a month without
-- a zero before them, and the time zone, which is left out
on TestCzech
   local tSays
   put _InLanguage("cs_CZ") into tSays
   set the itemDelimiter to "|"
   TestAssertIs "a day and a month without a zero", item 1 of tSays["dates"], "5.3.2026"
   TestAssertIs "the format", item 1 of tSays["formats"], "%#d.%#m.%Y"
   TestAssertIs "read back", tSays["read back"], "14,7,0|14,7,9|2026,3,5|2026,3,5"
   TestAssertIs "read without its form", tSays["read without its form"], "14,7,9|2026,3,5,14,7,0,5"
end TestCzech

-- Its words for AM and PM come after the time, whose digits alone are an English one
on TestHindi
   local tSays, tPM
   put _InLanguage("hi_IN") into tSays
   put numToCodepoint(0x905) & numToCodepoint(0x92A) & numToCodepoint(0x930) & numToCodepoint(0x93E) & \
         numToCodepoint(0x939) & numToCodepoint(0x94D) & numToCodepoint(0x928) into tPM
   set the itemDelimiter to "|"
   TestAssertIs "a day and a month without a zero", item 1 of tSays["dates"], "5/3/26"
   TestAssertIs "short", item 1 of tSays["times"], "02:07" && tPM
   TestAssertIs "long, without the time zone", item 9 of tSays["times"], "02:07:09" && tPM
   TestAssertIs "read back", tSays["read back"], "14,7,0|14,7,9|2026,3,5|2026,3,5"
   TestAssertIs "read without its form", tSays["read without its form"], "14,7,9|2026,3,5,14,7,0,5"
end TestHindi
