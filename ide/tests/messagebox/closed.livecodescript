script "MessageBoxClosed"
/*
Copyright (C) 2027 OXT-Beyond contributors.

This file is part of OXT-Beyond, a fork of LiveCode Community.

LiveCode is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

LiveCode is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with LiveCode.  If not see <http://www.gnu.org/licenses/>.  */

-- OXT-Beyond: a Message Box that is closed does nothing when another stack
-- comes to the front or an object is selected, which made each of these 20
-- milliseconds and more slower, and every new name of an object too. It
-- shows the stack in front again as it opens.

constant kOne = "TestInFrontOne"
constant kTwo = "TestInFrontTwo"

local sBox

on TestSetup
   local tName
   oxtIDEOpenPalette "message box"
   put oxtIDEPaletteToStackName("message box") into sBox
   dispatch "showCard" to stack sBox with "Single Line"
   repeat for each item tName in kOne & comma & kTwo
      create stack tName
   end repeat
end TestSetup

on TestTeardown
   local tName
   if the mode of stack sBox is not 0 then
      close stack sBox
   end if
   repeat for each item tName in kOne & comma & kTwo
      if there is a stack tName then
         delete stack tName
      end if
   end repeat
end TestTeardown

private function __Shown
   return the label of button "Open Stacks" of group "Stacks" of card "Single Line" of stack sBox
end __Shown

private command __InFront pName
   go stack pName
   select empty
   oxtSetActiveStacks
end __InFront

on TestTheStackInFront
   local tWas
   __InFront kOne
   TestDiagnostic "open:" && __Shown()
   TestAssert "an open one shows the stack in front", __Shown() is kOne
   __InFront kTwo
   TestAssert "and follows it", __Shown() is kTwo
   close stack sBox
   put __Shown() into tWas
   __InFront kOne
   TestAssert "a closed one does nothing", __Shown() is tWas and the mode of stack sBox is 0
   oxtIDEOpenPalette "message box"
   TestDiagnostic "opened again:" && __Shown()
   TestAssert "opened again, it shows the stack in front", __Shown() is kOne
end TestTheStackInFront

-- (half a second for a hundred is ten times what it takes, and a quarter of
-- what it took)
on TestManyNames
   local i, tStart
   close stack sBox
   set the defaultStack to kOne
   lock screen
   repeat with i = 1 to 100
      create button ("old" && i)
   end repeat
   unlock screen
   put the milliseconds into tStart
   repeat with i = 1 to 100
      dispatch "ideActiveStacksChanged" to stack sBox
   end repeat
   put the milliseconds - tStart into tStart
   TestDiagnostic "a hundred times told, closed:" && tStart && "ms"
   TestAssert "telling a closed one takes no time", tStart < 500
end TestManyNames
