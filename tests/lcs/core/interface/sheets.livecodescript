script "CoreInterfaceSheets"
/*
Copyright (C) 2027 OXT-Beyond contributors.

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

/*
While a sheet is open, the stack that it is in cannot be used, nor the one that
this one is in, and so on. A script can open a sheet in itself, and a stack keeps
the one that it was in when it is opened in another way, so two could be in each
other. The engine went round from one to the other then and came to no end: it
stood still, in LiveCode too.

Each stack here notes how it was opened and closes itself when it is a sheet, as no
sheet waits for anybody here.
*/

constant kNames = "Sheets Behind,Sheets A,Sheets B,Sheets C"

on TestSetup
   local tName
   -- without windows no stack keeps another from being used
   TestSkipIfNot "ui"
   repeat for each item tName in kNames
      create stack tName
      close stack tName
      set the destroyStack of stack tName to false
      set the script of stack tName to "on openCard" & return & \
            "set the cModes of me to word 1 to -1 of (the cModes of me && the mode of me)" & return & \
            "if the mode of me is 5 or the mode of me is 6 then" & return & \
            "if the cThen of me is not empty then do the cThen of me" & return & \
            "send " & quote & "shut" & quote & " to me in 10 milliseconds" & return & \
            "end if" & return & "end openCard" & return & \
            "on shut" & return & "close me" & return & "end shut"
      if the result is not empty then
         throw "the script of a stack:" && the result
      end if
   end repeat
   topLevel stack "Sheets Behind"
end TestSetup

on TestTeardown
   local tName
   repeat for each item tName in kNames
      if there is a stack tName then
         delete stack tName
      end if
   end repeat
end TestTeardown

-- The modes that a stack was opened in since this was asked last
private function _Modes pName
   local tModes
   put the cModes of stack pName into tModes
   set the cModes of stack pName to empty
   return tModes
end _Modes

-- What a sheet is here: a sheet, or on a Mac the modal dialog that it is for a stack
-- without a window to belong to
private function _IsSheet pMode
   return pMode is 6 or (pMode is 5 and the platform is "MacOS")
end _IsSheet

private function _IsOpen pName
   return pName is among the lines of the openStacks
end _IsOpen

on TestASheetInAStackThatIsInAnother
   topLevel stack "Sheets A"
   set the cThen of stack "Sheets B" to "sheet stack " & quote & "Sheets C" & quote & " in stack " & quote & "Sheets B" & quote
   sheet stack "Sheets B" in stack "Sheets A"
   TestAssert "the first was a sheet", _IsSheet(_Modes("Sheets B"))
   TestAssert "the second too", _IsSheet(_Modes("Sheets C"))
   TestAssert "both are closed", not _IsOpen("Sheets B") and not _IsOpen("Sheets C")
   TestAssert "the one that they were in is open", _IsOpen("Sheets A")
end TestASheetInAStackThatIsInAnother

on TestASheetInItself
   topLevel stack "Sheets A"
   TestAssertIs "it is a stack as any other", _Modes("Sheets A"), 1
   set the defaultStack to "Sheets A"
   sheet stack "Sheets A" in stack "Sheets A"
   TestAssert "it was a sheet", _IsSheet(_Modes("Sheets A"))
   TestAssert "and is closed", not _IsOpen("Sheets A")
   topLevel stack "Sheets A"
   TestAssertIs "it can be opened again", _Modes("Sheets A"), 1
end TestASheetInItself

on TestTwoThatWereSheetsOfEachOther
   topLevel stack "Sheets B"
   sheet stack "Sheets A" in stack "Sheets B"
   TestAssert "the first was a sheet in the second", _IsSheet(_Modes("Sheets A"))
   topLevel stack "Sheets A"
   close stack "Sheets B"
   put _Modes("Sheets A") && _Modes("Sheets B") into it
   sheet stack "Sheets B" in stack "Sheets A"
   TestAssert "the second was a sheet in the first", _IsSheet(_Modes("Sheets B"))
   TestAssert "and is closed", not _IsOpen("Sheets B")
   TestAssert "the first is open", _IsOpen("Sheets A")
end TestTwoThatWereSheetsOfEachOther

-- The stack that a sheet is in becomes a sheet in this one
on TestTheStackOfASheetBecomesASheetInIt
   topLevel stack "Sheets B"
   put _Modes("Sheets B") into it
   set the cThen of stack "Sheets A" to "sheet stack " & quote & "Sheets B" & quote & " in stack " & quote & "Sheets A" & quote
   sheet stack "Sheets A" in stack "Sheets B"
   TestAssert "the first was a sheet", _IsSheet(_Modes("Sheets A"))
   TestAssert "the second too", _IsSheet(_Modes("Sheets B"))
   TestAssert "both are closed", not _IsOpen("Sheets A") and not _IsOpen("Sheets B")
end TestTheStackOfASheetBecomesASheetInIt
