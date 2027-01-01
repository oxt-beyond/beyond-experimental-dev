script "CoreInterfaceObjectsIntoOtherStacks"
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
"copy" and "cut" of objects to a card, a group or a stack, and "save" in the
formats that a stack's file can have.
*/

local sFolder

on TestSetup
   put empty into sFolder
   create stack "IntoOther"
   create stack "IntoSource"
   set the defaultStack to "IntoSource"
   create button "A"
   create card
   create group "G"
   go to card 1
end TestSetup

on TestTearDown
   repeat for each item tName in "IntoSource,IntoOther"
      if there is a stack tName then
         delete stack tName
      end if
   end repeat
   if sFolder is not empty then
      TestRemoveFolder sFolder
   end if
end TestTearDown

on TestCopyIntoACardAGroupAndAStack
   local tNew
   set the defaultStack to "IntoSource"
   copy button "A" to card 2
   put it into tNew
   TestAssertIs "to a card", the number of buttons of card 2, 1
   TestAssertIs "it names the new one", the short name of tNew & "," & the number of the owner of tNew, "A,2"
   copy button "A" to group "G" of card 2
   put it into tNew
   TestAssertIs "to a group", the short name of the owner of tNew, "G"
   copy button "A" to stack "IntoOther"
   TestAssertIs "to a stack: on its card", the number of buttons of card 1 of stack "IntoOther", 1
   copy card 2 to stack "IntoOther"
   TestAssertIs "a card to a stack", the number of cards of stack "IntoOther", 2
   TestAssertIs "with what is on it", the number of buttons of card 2 of stack "IntoOther", 2
   TestAssertIs "the first one is still there", the number of buttons of card 1, 1
end TestCopyIntoACardAGroupAndAStack

-- The ids of the controls of a card, and whether each finds the control again
private function _Ids pStack, pCard
   local tIds, tControl, tId, tName
   repeat with tControl = 1 to the number of controls of card pCard of stack pStack
      put the short id of control tControl of card pCard of stack pStack into tId
      put the short name of control tControl of card pCard of stack pStack into tName
      if tId is 0 or tId is among the items of tIds then
         return tName && "has the id" && tId && "of another one"
      end if
      if the short name of control id tId of card pCard of stack pStack is not tName then
         return tName && "is not found by its id"
      end if
      put tId & comma after tIds
   end repeat
   return the number of items of tIds && "ids"
end _Ids

-- (What is in a group had the id 0 until its card was open: what was set for one of these went to
-- the first of them)
on TestCopyACardIntoAStackThatIsNotOpen
   local tFile, tLongId
   set the defaultStack to "IntoSource"
   create group "Inner" in group "G" of card 2
   create button "Deep" in group "Inner" of group "G" of card 2
   create button "Deeper" in group "Inner" of group "G" of card 2
   set the script of stack "IntoOther" to "on newCard" & return & \
         "set the uFound of me to the short id of button `Deep` of the target & comma & " & \
         "the short id of button `Deeper` of the target" & return & "end newCard"
   set the script of stack "IntoOther" to replaceText(the script of stack "IntoOther", "`", quote)
   put TestMakeFolder() into sFolder
   put sFolder & "/other.oxtstack" into tFile
   save stack "IntoOther" as tFile
   delete stack "IntoOther"
   TestAssertIs "the other stack is in its file alone", the number of cards of stack tFile, 1
   copy card 2 to stack "IntoOther"
   TestAssertIs "the controls of a copied card have ids", _Ids("IntoOther", 2), "4 ids"
   put the long id of button "Deeper" of card 2 of stack "IntoOther" into tLongId
   set the uMark of tLongId to "here"
   TestAssertIs "what is set for one of them is its own", the uMark of button "Deep" of card 2 of stack "IntoOther" & "," & \
         the uMark of button "Deeper" of card 2 of stack "IntoOther", ",here"
   TestAssertIs "they have them when newCard comes", the uFound of stack "IntoOther", \
         the short id of button "Deep" of card 2 of stack "IntoOther" & "," & \
         the short id of button "Deeper" of card 2 of stack "IntoOther"

   -- "clone" and "paste" go to the defaultStack
   set the defaultStack to "IntoOther"
   clone card 2 of stack "IntoSource"
   TestAssertIs "those of a cloned card have them too", _Ids("IntoOther", 3), "4 ids"
   copy card 2 of stack "IntoSource"
   paste
   TestAssertIs "and those of a pasted one", _Ids("IntoOther", 4), "4 ids"
   set the defaultStack to "IntoSource"
end TestCopyACardIntoAStackThatIsNotOpen

on TestCutIntoAStack
   -- (sounds and films go to the other stack. The engine does nothing with
   -- anything else, and the dictionary knows no "cut ... to")
   local tFile, tSound
   set the defaultStack to "IntoSource"
   put TestMakeFolder() into sFolder
   put sFolder & "/click.wav" into tFile
   put "RIFF" & binaryEncode("i", 44) & "WAVEfmt " & binaryEncode("issiiss", 16, 1, 1, 8000, 8000, 1, 8) & \
         "data" & binaryEncode("i", 8) into tSound
   repeat 8 times
      put numToByte(128) after tSound
   end repeat
   put tSound into url ("binfile:" & tFile)
   import audioClip from file tFile
   TestAssertIs "it is here", the number of audioClips of stack "IntoSource", 1
   cut audioClip 1 of stack "IntoSource" to stack "IntoOther"
   TestAssertIs "it is gone here", the number of audioClips of stack "IntoSource", 0
   TestAssertIs "it is there", the number of audioClips of stack "IntoOther", 1

   cut button "A" to stack "IntoOther"
   TestAssertIs "a button stays", the number of buttons of card 1 of stack "IntoSource" & "," & \
         the number of buttons of card 1 of stack "IntoOther", "1,0"
end TestCutIntoAStack

on TestCopyWhereItCannotGo
   local tError
   set the defaultStack to "IntoSource"
   try
      copy card 1 to card 2
   catch tError
   end try
   TestAssert "a card on a card", TestErrorMatches(tError, "EE_CLIPBOARD_BADDEST")
   put empty into tError
   try
      copy button "A" to button "A"
   catch tError
   end try
   TestAssert "a button on a button", TestErrorMatches(tError, "EE_CLIPBOARD_BADDEST")
end TestCopyWhereItCannotGo

private function __BeginningOfFile pFile
   return char 1 to 8 of url ("binfile:" & pFile)
end __BeginningOfFile

on TestSaveInAFormat
   local tFile
   put TestMakeFolder() into sFolder
   put sFolder & "/saved.oxtstack" into tFile
   save stack "IntoSource" as tFile with newest format
   TestAssert "the newest", __BeginningOfFile(tFile) begins with "REVO"
   repeat for each item tFormat in "7.0,5.5,2.7"
      save stack "IntoSource" as tFile with format tFormat
      TestAssertIs "format" && tFormat, __BeginningOfFile(tFile), "REVO" & replaceText(tFormat, "\.", empty) & "00"
   end repeat
end TestSaveInAFormat
