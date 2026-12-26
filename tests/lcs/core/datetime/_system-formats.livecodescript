script "SystemFormats"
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

-- Says how the language that it was started with writes dates and times, for
-- system-formats.livecodescript
on startup
   _Say "times", _Forms("short system time,abbreviated system time,long system time", \
         "2026,3,5,14,7,9,5/2026,3,5,9,5,0,5/2026,3,5,0,30,1,5/2026,3,5,12,0,59,5")
   set the twelveHourTime to false
   _Say "24-hour times", _Forms("short system time,long system time", "2026,3,5,14,7,9,5/2026,3,5,0,30,1,5")
   set the twelveHourTime to true
   _Say "dates", _Forms("short system date,abbreviated system date,long system date", "2026,3,5,0,0,0,5")
   _Say "formats", the short system dateFormat & "|" & the abbreviated system dateFormat & "|" & \
         the long system dateFormat
   _Say "months", the system monthNames
   _Say "abbreviated months", the abbreviated system monthNames
   _Say "days", the system weekdayNames
   _Say "abbreviated days", the abbreviated system weekdayNames
   _Say "read back", _ReadBack()
   _Say "read without its form", _ReadWithoutItsForm()
   quit 0
end startup

private command _Say pName, pValue
   replace return with "|" in pValue
   write textEncode(pName & ":" && pValue & return, "UTF-8") to stdout
end _Say

private function _Forms pForms, pDates
   local tDate, tForm, tValue, tAll
   repeat for each item tForm in pForms
      set the itemDelimiter to slash
      repeat for each item tDate in pDates
         put tDate into tValue
         do "convert tValue from dateItems to" && tForm
         put tValue & "|" after tAll
      end repeat
      set the itemDelimiter to comma
   end repeat
   delete the last char of tAll
   return tAll
end _Forms

-- What the system's forms of an afternoon are when they are read again
private function _ReadBack
   local tForm, tValue, tAll
   repeat for each item tForm in "short system time,long system time,short system date,long system date"
      put "2026,3,5,14,7,9,5" into tValue
      do "convert tValue from dateItems to" && tForm
      do "convert tValue from" && tForm && "to dateItems"
      if tForm contains "time" then
         put item 4 to 6 of tValue & "|" after tAll
      else
         put item 1 to 3 of tValue & "|" after tAll
      end if
   end repeat
   delete the last char of tAll
   return tAll
end _ReadBack

-- And when the engine has to find out what form they have
private function _ReadWithoutItsForm
   local tTime, tBoth
   put "2026,3,5,14,7,9,5" into tTime
   put tTime into tBoth
   convert tTime from dateItems to long system time
   convert tBoth from dateItems to short system date and short system time
   set the useSystemDate to true
   convert tTime to dateItems
   convert tBoth to dateItems
   return item 4 to 6 of tTime & "|" & tBoth
end _ReadWithoutItsForm
