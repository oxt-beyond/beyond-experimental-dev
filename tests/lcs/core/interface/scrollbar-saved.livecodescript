script "CoreInterfaceScrollbarSaved"
/*
Copyright (C) 2027 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

-- A scrollbar has the same range, and is at the same place of it, when its stack is saved and opened again

local sFile

on TestTeardown
   if there is a stack "ScrollbarSaved" then
      delete stack "ScrollbarSaved"
   end if
   if sFile is not empty and there is a file sFile then
      delete file sFile
   end if
end TestTeardown

private function ValuesOf
   local tProperty, tValues
   repeat for each item tProperty in "startValue,endValue,thumbPosition,thumbSize,lineIncrement,pageIncrement"
      put the tProperty of scrollbar "one" of stack "ScrollbarSaved" into tValues[tProperty]
   end repeat
   return tValues
end ValuesOf

-- pSettings: "property=value;property=value". pRange: how far it is from the start to the end
private command SaveAndOpen pSettings, pRange
   local tSetting, tProperty, tBefore, tAfter
   create invisible stack "ScrollbarSaved"
   set the defaultStack to "ScrollbarSaved"
   create scrollbar "one"
   set the itemDelimiter to ";"
   repeat for each item tSetting in pSettings
      do "set the" && char 1 to offset("=", tSetting) - 1 of tSetting && "of scrollbar 1 to" && char offset("=", tSetting) + 1 to -1 of tSetting
   end repeat
   put ValuesOf() into tBefore
   put the tempName into sFile
   save stack "ScrollbarSaved" as sFile
   delete stack "ScrollbarSaved"
   go invisible stack sFile
   put ValuesOf() into tAfter
   TestAssertIs pSettings && "the start", tAfter["startValue"], tBefore["startValue"]
   TestAssertIs pSettings && "the end", tAfter["endValue"], tBefore["endValue"]
   -- (a file has them as whole parts of the range, which is 65535 parts wide. The position is given as a whole number)
   TestAssert pSettings && "thumbPosition" && tBefore["thumbPosition"] && "is" && tAfter["thumbPosition"], \
         abs(tAfter["thumbPosition"] - tBefore["thumbPosition"]) <= pRange / 65535 + 0.5
   set the itemDelimiter to comma
   repeat for each item tProperty in "thumbSize,lineIncrement,pageIncrement"
      TestAssert pSettings && tProperty && tBefore[tProperty] && "is" && tAfter[tProperty], \
            abs(tAfter[tProperty] - tBefore[tProperty]) <= pRange / 65535
   end repeat
   set the thumbPosition of scrollbar "one" of stack "ScrollbarSaved" to 60
   TestAssertIs pSettings && "can be at 60", the thumbPosition of scrollbar "one" of stack "ScrollbarSaved", 60
   delete stack "ScrollbarSaved"
   delete file sFile
end SaveAndOpen

-- (The end is 65535 then. It was 0 once the stack was opened again, so the thumb could not leave the start)
on TestAScrollbarWithOnlyAStartIsSaved
   SaveAndOpen "startValue=1", 65534
   SaveAndOpen "startValue=-50;thumbPosition=-50", 65585
   SaveAndOpen "startValue=1;endValue=65535;thumbPosition=65535", 65534
end TestAScrollbarWithOnlyAStartIsSaved

on TestAScrollbarWithARangeIsSaved
   SaveAndOpen "thumbSize=10000", 65535
   SaveAndOpen "endValue=100;thumbSize=0", 100
   SaveAndOpen "startValue=0;endValue=100;thumbSize=0;thumbPosition=100", 100
   SaveAndOpen "startValue=100;endValue=0;thumbSize=0;thumbPosition=0", 100
end TestAScrollbarWithARangeIsSaved
