script "CoreInterfaceSelectedObjects"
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

-- What is selected, with the pointer tool or by a script: which objects, in
-- which order, and which of them get selectedObjectChanged. And what happens
-- when a handler of that message deletes the objects, their card or their
-- stack: several of these ended the engine. (0.2.9 for Linux)

-- The names of the objects that got the message
local sTold

-- What a handler of the message does the first time
local sWhat

-- What a handler of the message has seen
local sSeen

-- Settings that are not the stack's
local sSettings

on Told pName
   put pName & space after sTold
   if sWhat is not empty then
      local tWhat
      put sWhat into tWhat
      put empty into sWhat
      set the defaultStack to "Selected Objects"
      do tWhat
   end if
end Told

-- A handler that says who got the message
private function _Handler pMessage
   return "on" && pMessage & return & \
         "send" && quote & "Told" && quote && "& quote & the short name of the target & quote to" && the long id of me & return & \
         "end" && pMessage
end _Handler

private command _Make
   local tName, tLeft
   _Unmake
   create stack "Selected Objects"
   set the defaultStack to "Selected Objects"
   set the rect of stack "Selected Objects" to 100,100,500,400
   put 10 into tLeft
   repeat for each item tName in "a,b,c"
      create button tName
      set the rect of button tName to tLeft,10,tLeft + 50,40
      add 60 to tLeft
   end repeat
   create field "f"
   set the text of field "f" to "some words"
   set the rect of field "f" to 10,100,110,140
   create button "g1"
   set the rect of button "g1" to 200,100,240,120
   create button "g2"
   set the rect of button "g2" to 200,130,240,150
   group button "g1" and button "g2"
   set the name of the last group to "G"
   create card
   create button "d"
   set the rect of button "d" to 10,10,60,40
   go card 1
   set the name of card 1 to "one"
   set the name of card 2 to "two"
   set the script of stack "Selected Objects" to \
         _Handler("selectedObjectChanged")
   choose pointer tool
   select empty
   set the dragSpeed to 0
   set the grid to false
   set the selectionMode to "surround"
   set the selectGroupedControls to false
   put empty into sTold
   put empty into sWhat
end _Make

private command _Unmake
   put empty into sWhat
   if there is a stack "Selected Objects" then
      delete stack "Selected Objects"
   end if
end _Unmake

private function _Selected
   local tSelected, tObject
   repeat for each line tObject in the selectedObjects
      put the short name of tObject & space after tSelected
   end repeat
   return word 1 to -1 of tSelected
end _Selected

-- Those of the selected objects and those that were told since the last time
private command _Check pDescription, pSelected, pTold
   TestAssertIs pDescription, _Selected(), pSelected
   TestAssertIs "   and they are told", word 1 to -1 of sTold, pTold
   put empty into sTold
end _Check

on TestSetup
   choose browse tool
   put the grid & comma & the gridSize & comma & the selectionMode & comma & the dragSpeed & \
         comma & the selectGroupedControls into sSettings
end TestSetup

on TestTeardown
   _Unmake
   if there is a stack "Selected Objects 2" then
      delete stack "Selected Objects 2"
   end if
   choose browse tool
   set the grid to item 1 of sSettings
   set the gridSize to item 2 of sSettings
   set the selectionMode to item 3 of sSettings
   set the dragSpeed to item 4 of sSettings
   set the selectGroupedControls to item 5 of sSettings
end TestTeardown

------------------------------------------------------------------------------

on TestSelectObjects
   _Make
   select button "a" and button "c" and button "b"
   _Check "three buttons", "a c b", "a c b"
   select button "c"
   _Check "one of them", "c", "c"
   select button "a" and button "a"
   _Check "one twice", "a a", "a a"
   select empty
   _Check "none", empty, "a"
   select empty
   _Check "none again", empty, empty
   select button "a" and button "b"
   put empty into sTold
   select empty
   _Check "none after two", empty, "b"
end TestSelectObjects

on TestSelectCardOrStack
   _Make
   select button "a" and button "b"
   put empty into sTold
   select this card
   _Check "the card", "one", "one"
   select button "a"
   _Check "a button after the card", "a", "a"
   select this stack
   _Check "the stack", "Selected Objects", "Selected Objects"
   select this card and button "b"
   _Check "the card and a button", "b", "one b"
   select button "b" and this card
   _Check "a button and the card", "b one", "b one"
end TestSelectCardOrStack

on TestSelectInTwoStacks
   _Make
   create stack "Selected Objects 2"
   set the defaultStack to "Selected Objects 2"
   create button "other"
   select button "a" of stack "Selected Objects" and button "b" of stack "Selected Objects"
   _Check "two buttons", "a b", "a b"
   select button "a" of stack "Selected Objects" and button "other" of stack "Selected Objects 2"
   _Check "one, and one of another stack", "other", "a"
   delete stack "Selected Objects 2"
end TestSelectInTwoStacks

on TestSetTheSelected
   _Make
   TestAssert "a button is not selected", the selected of button "a" is false
   set the selected of button "a" to true
   _Check "it is set", "a", "a"
   TestAssert "   and is true", the selected of button "a"
   set the selected of button "a" to true
   _Check "it is set again", "a", empty
   set the selected of button "b" to true
   set the selected of button "c" to true
   _Check "of two more", "a b c", "b c"
   set the selected of button "b" to false
   _Check "of the second to false", "a c", "b"
   TestAssert "   and is false", the selected of button "b" is false
   set the selected of button "b" to false
   _Check "of the second to false again", "a c", empty
end TestSetTheSelected

-- What a handler of the message sees
on TestSelectedWhileTold
   _Make
   put "Seen" into sWhat
   select button "a"
   TestAssertIs "when it is selected", sSeen, "true a"
   put "Seen" into sWhat
   set the selected of button "a" to false
   TestAssertIs "when it is not any more, it still says so", sSeen, "true"
   TestAssert "   but not after that", the selected of button "a" is false
end TestSelectedWhileTold

command Seen
   put word 1 to -1 of (the selected of button "a" && _Selected()) into sSeen
end Seen

------------------------------------------------------------------------------

private command _Click pWhere, pShift
   if pShift then
      drag from pWhere to pWhere with shiftKey
   else
      drag from pWhere to pWhere
   end if
end _Click

on TestSelectByPointer
   _Make
   _Click "20,20"
   _Check "a click", "a", "a"
   _Click "20,20"
   _Check "a click on it again", "a", empty
   _Click "80,20", true
   _Check "a click on another with the shift key", "a b", "b"
   _Click "140,20", true
   _Check "   and one more", "a b c", "c"
   _Click "80,20"
   _Check "a click on one of them, which comes first", "b a c", empty
   _Click "20,20", true
   _Check "a click on one of them with the shift key", "b c", "a"
   _Click "300,200"
   _Check "a click on the card", empty, "c"
   _Click "210,110"
   _Check "a click on a button of a group", "G", "G"
   _Click "20,20"
   _Check "a click on a button after it", "a", "a"
end TestSelectByPointer

on TestSelectByFrame
   _Make
   set the script of card "one" of stack "Selected Objects" to \
         _Handler("objectSelectionStarted") & return & _Handler("objectSelectionEnded")
   drag from 190,60 to 3,3
   _Check "a frame around three", "a b c", "a one b c one"
   drag from 125,60 to 65,3
   _Check "one around one of them", "b", "c b one one"
   drag from 65,60 to 3,3 with shiftKey
   _Check "one around another with the shift key", "b a", "a one one"
   drag from 100,60 to 65,3
   _Check "one around a part of one", empty, "a"
   set the selectionMode to "intersect"
   drag from 100,60 to 65,3
   _Check "   which is enough when the selectionMode is intersect", "b", "b one one"
   drag from 190,90 to 250,160
   _Check "one around a group", "G", "b G one one"
end TestSelectByFrame

------------------------------------------------------------------------------

private function _Places
   local tPlaces, tName
   repeat for each item tName in "a,b,c"
      put the topLeft of button tName & space after tPlaces
   end repeat
   return word 1 to -1 of tPlaces
end _Places

on TestMoveWhatIsSelected
   _Make
   select button "a" and button "c"
   put empty into sTold
   drag from 20,20 to 40,35
   _Check "the pointer drags one of them", "a c", empty
   TestAssertIs "   and both move", _Places(), "30,25 70,10 150,25"
   undo
   TestAssertIs "   and back", _Places(), "10,10 70,10 130,10"
   undo
   TestAssertIs "   and again", _Places(), "30,25 70,10 150,25"
   undo

   drag from 80,20 to 90,20
   _Check "one that was not selected", "b", "b"
   TestAssertIs "   moves alone", _Places(), "10,10 80,10 130,10"

   set the grid to true
   set the gridSize to 8
   select button "c" and button "a"
   drag from 20,20 to 31,20
   TestAssertIs "with a grid, the one under the pointer snaps to it, and the other keeps its distance", \
         _Places(), "24,8 80,10 144,8"
   set the grid to false

   set the lockLocation of button "a" to true
   drag from 40,20 to 60,20
   TestAssertIs "one with a lockLocation stays", _Places(), "24,8 80,10 164,8"
end TestMoveWhatIsSelected

-- With this key the pointer drags copies
private function _CopyKey
   if the platform is "MacOS" then
      return "optionKey"
   else
      return "controlKey"
   end if
end _CopyKey

on TestMoveCopiesOfWhatIsSelected
   _Make
   select button "c" and button "a"
   put empty into sTold
   do "drag from 20,20 to 20,60 with" && _CopyKey()
   TestAssertIs "there are two more buttons", the number of buttons of card "one", 7
   _Check "they are selected, in the order of their layers", "a c", "a"
   TestAssertIs "   and moved", the topLeft of button 6 && the topLeft of button 7, "10,50 130,50"
   TestAssertIs "   and the others are where they were", _Places(), "10,10 70,10 130,10"
   TestAssert "   and are not selected", the selected of button "a" is false and the selected of button "c" is false
end TestMoveCopiesOfWhatIsSelected

------------------------------------------------------------------------------

on TestGroupWhatIsSelected
   _Make
   select button "c" and button "a"
   put empty into sTold
   group
   TestAssertIs "it is the group", word 1 of it, "group"
   TestAssert "   which is selected", the selectedObjects is it
   TestAssertIs "   with its buttons in the order of their layers", the short name of button 1 of it & the short name of button 2 of it, "ac"
   put empty into sTold
   ungroup
   _Check "without the group", "a c", word 1 to 3 of sTold && "a c"
end TestGroupWhatIsSelected

on TestDeleteWhatIsSelected
   _Make
   select button "c" and button "a"
   put empty into sTold
   delete
   _Check "nothing is selected after a delete, and the stack is told", empty, "Selected Objects"
   TestAssert "   and they are gone", there is not a button "a" and there is not a button "c" and there is a button "b"
end TestDeleteWhatIsSelected

on TestDeleteOneOfThem
   _Make
   select button "c" and button "a"
   put empty into sTold
   delete button "c"
   _Check "the other is still selected", "a", "c"
end TestDeleteOneOfThem

on TestCutAndPaste
   -- (The engine keeps nothing on a clipboard on Android)
   TestSkipIf "platform", "android"
   _Make
   lock the clipboard
   select button "c" and button "a"
   put empty into sTold
   cut
   _Check "nothing is selected after a cut, and the stack is told", empty, "Selected Objects"
   TestAssert "   and they are gone", there is not a button "a" and there is not a button "c" and there is a button "b"
   paste
   _Check "what is pasted is selected", "c a", "c a"
   TestAssertIs "   and it is the last one", the short name of it, "a"
   copy
   select empty
   put empty into sTold
   go card "two"
   paste
   _Check "also what is copied, on another card", "c a", "c a"
   TestAssertIs "   where it is", the number of buttons of card "two", 3
   unlock the clipboard
end TestCutAndPaste

------------------------------------------------------------------------------

on TestSelectedObjectsAreLeft
   _Make
   select button "c" and button "a"
   put empty into sTold
   go card "two"
   _Check "another card", empty, "a c"
   go card "one"
   select button "c" and button "a"
   put empty into sTold
   close stack "Selected Objects"
   _Check "the stack is closed", empty, "a c"
end TestSelectedObjectsAreLeft

on TestSelectedObjectsAndTools
   _Make
   select button "c" and button "a"
   put empty into sTold
   choose browse tool
   _Check "another tool", empty, "a"
end TestSelectedObjectsAndTools

on TestSelectedObjectsAndEditing
   _Make
   select button "c" and button "a"
   put empty into sTold
   start editing group "G"
   _Check "a group is edited", empty, "a"
   select button "g1"
   put empty into sTold
   stop editing
   _Check "   and not any more", "G", "g1 G"
end TestSelectedObjectsAndEditing

------------------------------------------------------------------------------

-- What a handler of the message does the first time that it comes. In a script here
-- ' is a quotation mark, and a bar ends a line
constant kDeleteAll = "delete button 'c' of card 'one'|delete button 'b' of card 'one'|delete button 'a' of card 'one'"
constant kSelectAll = "select button 'a' and button 'b' and button 'c'"
constant kClose = "close stack 'Selected Objects'"

private function _Script pText
   replace "|" with return in pText
   replace "'" with quote in pText
   return pText
end _Script

private function _Handled
   return "delete button 'a' of card 'one'" & return & \
         "delete button 'b' of card 'one'" & return & \
         kDeleteAll & return & \
         "delete card 'one'" & return & \
         "delete stack 'Selected Objects'" & return & \
         "delete" & return & \
         "go card 'two'" & return & \
         "create card" & return & \
         kClose & return & \
         kSelectAll & return & \
         "select empty" & return & \
         "group button 'a' and button 'b'" & return & \
         "start editing group 'G'" & return & \
         "start editing group 'G'|stop editing" & return & \
         "set the editBackground to true" & return & \
         "choose browse tool" & return & \
         "undo"
end _Handled

-- Makes the stack, does pFirst without messages, and then pAct. With pWaits what the
-- handler deletes leaves the memory at once
private command _Do pFirst, pAct, pHandled, pWaits
   local tError
   _Make
   set the dragSpeed to 4000
   lock messages
   do _Script(pFirst)
   unlock messages
   put empty into sTold
   put _Script(pHandled) into sWhat
   if pWaits then
      put return & "wait 0 with messages" after sWhat
   end if
   try
      do _Script(pAct)
   catch tError
      put "error" && item 1 of tError & space after sTold
   end try
   put empty into sWhat
end _Do

-- The stack is as good as new: it closes, opens and goes to each card, and what is
-- selected then is what is said to be
private command _CheckTheStack pDescription
   local tCard, tSelected, tButton
   if there is a stack "Selected Objects" then
      set the defaultStack to "Selected Objects"
      lock messages
      stop editing
      close stack "Selected Objects"
      go stack "Selected Objects"
      repeat with tCard = 1 to the number of cards of stack "Selected Objects"
         go card tCard of stack "Selected Objects"
      end repeat
      choose pointer tool
      create button "last"
      select button "last"
      repeat with tButton = 1 to the number of buttons
         if the selected of button tButton then
            put the short name of button tButton & space after tSelected
         end if
      end repeat
      delete stack "Selected Objects"
      unlock messages
      TestAssertIs pDescription, word 1 to -1 of tSelected, "last"
   else
      TestAssert pDescription, true
   end if
end _CheckTheStack

private command _CheckHandlers pDescription, pFirst, pAct
   local tHandled, tWaits
   TestSkipIfNot "wait"
   repeat for each line tHandled in _Handled()
      repeat for each item tWaits in "false,true"
         _Do pFirst, pAct, tHandled, tWaits
         _CheckTheStack pDescription & ":" && tHandled
      end repeat
   end repeat
end _CheckHandlers

on TestHandlersWhenSeveralAreSelected
   _Do "select empty", kSelectAll, "delete button 'b' of card 'one'"
   _Check "one that a handler deletes before its turn is an error, and the others are selected", "a c", "a c error 93"
   _CheckHandlers "several are selected", "select empty", kSelectAll
end TestHandlersWhenSeveralAreSelected

-- (The frame has all three of them at one moment, however many steps the drag takes: it is
-- past the left of the first one before it comes to the top of them.)
on TestHandlersWhenAFrameIsDragged
   local tDrag
   put "drag from 190,60 to 3,9" into tDrag
   _Do "select empty", tDrag, "delete button 'b' of card 'one'"
   _Check "a handler deletes one of those in the frame", "a c", "a c"
   _Do "select empty", tDrag, "delete button 'a' of card 'one'"
   _Check "a handler deletes the first of those in the frame, which is told once more", "b c", "a a b c"
   _CheckHandlers "a frame is dragged", "select empty", tDrag
end TestHandlersWhenAFrameIsDragged

on TestHandlersWhenCopiesAreDragged
   local tDrag
   put "drag from 20,20 to 20,60 with" && _CopyKey() into tDrag
   _Do "select button 'a' and button 'c'", tDrag, "delete button 6 of card 'one'"
   _Check "a handler deletes the copy under the pointer, and the other one is selected", "c", "a a"
   TestAssertIs "   and none of them is dragged", _Places() && the topLeft of button 6, "10,10 70,10 130,10 130,10"
   _Do "select button 'a' and button 'c'", tDrag, "delete button 'a' of card 'one'"
   _Check "a handler deletes the one that was copied", "a c", "a"
   TestAssertIs "   and the copies are dragged", the topLeft of button 5 && the topLeft of button 6, "10,50 130,50"
   _CheckHandlers "copies are dragged", "select button 'a' and button 'c'", tDrag
end TestHandlersWhenCopiesAreDragged

on TestHandlersWhenTheyArePasted
   _CheckHandlers "they are pasted", "lock the clipboard|select button 'a' and button 'c'|copy|select empty", "paste"
   unlock the clipboard
end TestHandlersWhenTheyArePasted

-- After a paste the variable it has the long id of the last object that is there. (It had
-- the one of an object that a handler had deleted.)
on TestAHandlerDeletesWhatIsPasted
   local tIt
   -- (The engine keeps nothing on a clipboard on Android)
   TestSkipIf "platform", "android"
   _Make
   lock the clipboard
   copy button "a"
   set the script of card "one" to "on newButton" & return & "delete the target" & return & "end newButton"
   put "before" into it
   paste
   put it into tIt
   TestAssertIs "a handler deletes it", tIt && the number of buttons of card "one", "before 5"
   select button "c" and button "a"
   copy
   put "before" into it
   paste
   put it into tIt
   TestAssertIs "a handler deletes both", tIt && the number of buttons of card "one", "before 5"
   set the script of card "one" to "on newButton" & return & "if the short name of the target is" && quote & "a" & quote && "then" & return & \
         "delete the target" & return & "wait 0 with messages" & return & "end if" & return & "end newButton"
   paste
   put it into tIt
   TestAssertIs "a handler deletes the last one", tIt && the number of buttons of card "one", the long id of button 6 && 6
   TestAssertIs "   and the other one is there", the short name of tIt, "c"
   set the script of card "one" to empty
   paste
   put it into tIt
   TestAssertIs "no handler deletes one", tIt && the number of buttons of card "one", the long id of button 8 && 8
   TestAssertIs "   and it is the last one", the short name of tIt, "a"
   unlock the clipboard
end TestAHandlerDeletesWhatIsPasted

on TestHandlersWhenTheyAreCutOrDeleted
   _CheckHandlers "they are cut", "lock the clipboard|select button 'a' and button 'c'", "cut"
   unlock the clipboard
   _CheckHandlers "they are deleted", "select button 'a' and button 'c'", "delete"
end TestHandlersWhenTheyAreCutOrDeleted

on TestHandlersWhenTheStackCloses
   _CheckHandlers "the stack closes", kSelectAll, kClose
end TestHandlersWhenTheStackCloses

on TestHandlersWhenAGroupIsEdited
   _CheckHandlers "the editing starts", kSelectAll, "start editing group 'G'"
   _CheckHandlers "the editing stops", "start editing group 'G'|select button 'g1' and button 'g2'", "stop editing"
end TestHandlersWhenAGroupIsEdited

on TestHandlersWhenTheyAreGrouped
   _CheckHandlers "they are grouped", "select button 'a' and button 'c'", "group"
   _CheckHandlers "a group is ungrouped", "select group 'G'", "ungroup"
   -- (The message about its first control comes while the group has the other one still)
   _CheckHandlers "a group that is not selected is ungrouped", "select empty", "ungroup group 'G'"
end TestHandlersWhenTheyAreGrouped

-- It loses the focus when it is selected
on TestHandlersWhenWhatHasTheFocusIsSelected
   local tHandled, tWaits
   repeat for each line tHandled in _Handled()
      repeat for each item tWaits in "false,true"
         _Do "set the traversalOn of button 'a' to true|choose browse tool|focus on button 'a'|" & \
               "set the script of stack 'Selected Objects' to replaceText(the script of stack 'Selected Objects', 'selectedObjectChanged', 'focusOut')", \
               "select button 'a' and button 'b'", tHandled, tWaits
         _CheckTheStack "what has the focus is selected:" && tHandled
      end repeat
   end repeat
end TestHandlersWhenWhatHasTheFocusIsSelected

-- A handler can select again what is not selected any more
on TestSelectAgainWhileTold
   _Do kSelectAll, "set the selected of button 'a' to false", "select button 'a'"
   _Check "it is selected", "a", "a a"
   TestAssert "   and says so", the selected of button "a"
end TestSelectAgainWhileTold
