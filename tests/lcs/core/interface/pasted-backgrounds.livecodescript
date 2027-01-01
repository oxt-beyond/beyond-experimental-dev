script "CoreInterfacePastedBackgrounds"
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

/*
A background that is copied and pasted ("copy background 1") keeps the ids of its controls, in
the stack that it comes to as well. Something else there can have one of these ids already.
*/

local sFile

on TestSetup
   lock messages
   create invisible stack "PasteFrom"
   set the defaultStack to "PasteFrom"
   create group "Shared"
   set the backgroundBehavior of group "Shared" to true
   create button "In 1" in group "Shared"
   create button "In 2" in group "Shared"
   create button "In 3" in group "Shared"
   create invisible stack "PasteInto"
   set the defaultStack to "PasteInto"
   unlock messages
end TestSetup

on TestTeardown
   lock messages
   set the defaultStack to the short name of me
   if there is a stack "PasteFrom" then delete stack "PasteFrom"
   if there is a stack "PasteInto" then delete stack "PasteInto"
   if sFile is not empty and there is a file sFile then delete file sFile
   put empty into sFile
   unlock messages
end TestTeardown

private function _Controls pCard
   local tNames, tControl
   repeat with tControl = 1 to the number of controls of card pCard of stack "PasteInto"
      put the short name of control tControl of card pCard of stack "PasteInto" & comma after tNames
   end repeat
   delete the last char of tNames
   return tNames
end _Controls

private function _Ids
   local tIds, tControl
   repeat with tControl = 1 to the number of controls of card 1 of stack "PasteInto"
      put the short id of control tControl of card 1 of stack "PasteInto" & comma after tIds
   end repeat
   delete the last char of tIds
   return tIds
end _Ids

private command _PasteTheBackground
   set the defaultStack to "PasteFrom"
   copy background "Shared"
   set the defaultStack to "PasteInto"
   paste
end _PasteTheBackground

-- (The next new objects got the ids of these controls: what was set for a new button was set for
-- one in the group, and on the card the one in the group took the place of the new one)
on TestWhatIsMadeAfterIt
   local tNumber, tIds, tId, tSeen
   _PasteTheBackground
   TestAssertIs "it is there", _Controls(1), "Shared,In 1,In 2,In 3"
   repeat with tNumber = 1 to 4
      create button ("New" && tNumber)
      set the uName of it to "New" && tNumber
   end repeat
   repeat with tNumber = 1 to 4
      TestAssertIs "what was set for the new button" && tNumber, the uName of button ("New" && tNumber) of card 1, "New" && tNumber
   end repeat
   repeat with tNumber = 1 to 3
      TestAssertIs "and not for control" && tNumber && "of the group", the uName of button ("In" && tNumber) of card 1, empty
   end repeat
   put _Ids() into tIds
   repeat for each item tId in tIds
      TestAssert "nothing else has the id" && tId, tSeen[tId] is empty
      put true into tSeen[tId]
   end repeat

   create card "Two"
   go card 1
   TestAssertIs "the card shows all when the stack comes back to it", _Controls(1), "Shared,In 1,In 2,In 3,New 1,New 2,New 3,New 4"
   delete group "Shared"
   TestAssertIs "the new ones are there without it", _Controls(1), "New 1,New 2,New 3,New 4"
end TestWhatIsMadeAfterIt

-- In the file of a stack is the last id that it gave, before all that is in it
private command _ChangeTheLastId pFile, pFrom, pTo
   local tData, tPlace
   put url ("binfile:" & pFile) into tData
   put byteOffset(binaryEncode("N", pFrom), tData) into tPlace
   TestAssert "the file has the last id", tPlace > 0
   put binaryEncode("N", pTo) into byte tPlace to tPlace + 3 of tData
   put tData into url ("binfile:" & pFile)
end _ChangeTheLastId

-- (A stack with such a background that was saved before has ids that are higher than the last one
-- that its file names)
on TestAStackThatWasSavedBefore
   local tHigh, tLow
   set the defaultStack to "PasteInto"
   create button "High"
   put the short id of it into tHigh
   create button "Low"
   put the short id of it into tLow
   put the tempName into sFile
   save stack "PasteInto" as sFile
   TestAssertIs "it is saved", the result, empty
   _ChangeTheLastId sFile, the id of stack "PasteInto", tHigh - 1
   delete stack "PasteInto"

   go invisible stack sFile
   set the defaultStack to "PasteInto"
   TestAssertIs "both are there", _Controls(1), "High,Low"
   create button "New"
   TestAssert "the next one has an id of its own", the short id of it > tHigh and the short id of it > tLow
   set the uName of it to "New"
   TestAssertIs "what was set for it", the uName of button "New" of card 1, "New"
   TestAssertIs "and not for the other", the uName of button "High" of card 1, empty
end TestAStackThatWasSavedBefore

-- (Such a stack can have a new button with the id of one in the group. On the card the one in the
-- group took its place)
on TestThePlacesOnACard
   local tData, tId, tNewId
   _PasteTheBackground
   create button "New"
   put the short id of it into tNewId
   put the short id of button "In 2" of group "Shared" into tId
   put the tempName into sFile
   save stack "PasteInto" as sFile
   TestAssertIs "it is saved", the result, empty
   delete stack "PasteInto"
   put url ("binfile:" & sFile) into tData
   replace binaryEncode("N", tNewId) with binaryEncode("N", tId) in tData
   put tData into url ("binfile:" & sFile)

   go invisible stack sFile
   set the defaultStack to "PasteInto"
   TestAssertIs "the card shows all", _Controls(1), "Shared,In 1,In 2,In 3,New"
   TestAssertIs "both have that id", the short id of button "New" of card 1 & comma & the short id of button "In 2" of card 1, tId & comma & tId
   create card "Two"
   go card 1
   TestAssertIs "and when the stack comes back to it", _Controls(1), "Shared,In 1,In 2,In 3,New"
   start editing group "Shared"
   stop editing
   TestAssertIs "and when the group was edited", _Controls(1), "Shared,In 1,In 2,In 3,New"
   delete group "Shared"
   TestAssertIs "the button is there without the group", _Controls(1), "New"
end TestThePlacesOnACard

-- (What was changed in the one was changed in the other, and when the editing ended both had the
-- same controls. The engine ended when the stack was deleted)
on TestItIsEdited
   local tGroup
   set the defaultStack to "PasteFrom"
   copy background "Shared"
   paste
   put the short id of it into tGroup
   set the name of group id tGroup to "Pasted"
   -- (the controls that the editing finds by their ids are found faster the next time)
   start editing group "Shared"
   stop editing
   start editing group "Pasted"
   TestAssertIs "the editing shows the one that is edited", the label of button 1 of this card, empty
   set the label of button 1 of this card to "changed"
   create button "More"
   stop editing
   TestAssertIs "the one that was edited", the label of button "In 1" of group "Pasted", "changed"
   TestAssertIs "the other one", the label of button "In 1" of group "Shared", empty
   TestAssertIs "what is in the one that was edited", the number of buttons of group "Pasted", 4
   TestAssertIs "what is in the other one", the number of buttons of group "Shared", 3
   delete group "Pasted"
   TestAssertIs "the other one has what it had", the number of buttons of group "Shared", 3
   delete stack "PasteFrom"
   TestAssert "the stack is deleted", there is no stack "PasteFrom"
end TestItIsEdited
