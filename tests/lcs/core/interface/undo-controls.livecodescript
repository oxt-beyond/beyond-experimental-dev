script "CoreInterfaceUndoControls"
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

-- Controls that were deleted come back where they were: each in its layer
-- and its group, a field with its text, and all of them selected in the
-- order in which they had been. Several came back in turned order, a field
-- never, a control of a group could come back outside of it, and what was
-- deleted again had another order the next time. (0.2.9 for Linux)

private command _Make
   local tName
   create stack "Undo Controls"
   set the defaultStack to "Undo Controls"
   repeat for each item tName in "a,b,c,f,h,g1,g2"
      if tName is among the items of "f,h" then
         create field tName
         set the text of field tName to "text of" && tName & return & "and more"
         set the textStyle of word 2 of field tName to "bold"
      else
         create button tName
      end if
   end repeat
   group button "g1" and button "g2"
   set the name of the last group to "G"
   create button "z"
end _Make

-- Every control, with a star for each group it is in
private function _Controls
   local tControls, tOwner, i
   repeat with i = 1 to the number of controls
      put the short name of control i after tControls
      if the short name of the owner of control i is "G" then
         put "*" after tControls
      end if
      put space after tControls
   end repeat
   return word 1 to -1 of tControls
end _Controls

private function _Selected
   local tSelected, tObject
   repeat for each line tObject in the selectedObjects
      put the short name of tObject & space after tSelected
   end repeat
   return word 1 to -1 of tSelected
end _Selected

constant kAll = "a b c f h G g1* g2* z"

private command _Check pSelect, pWhat, pLeft
   local tOrder
   _Make
   TestAssertIs pWhat && "to begin with", _Controls(), kAll
   do "select" && pSelect
   put _Selected() into tOrder
   delete
   TestAssertIs "   deleted", _Controls(), pLeft
   undo
   TestAssertIs "   and back where they were", _Controls(), kAll
   TestAssertIs "   selected as they had been", _Selected(), tOrder
   undo
   TestAssertIs "   and deleted again", _Controls(), pLeft
   TestAssertIs "   with nothing selected", _Selected(), empty
   undo
   TestAssertIs "   and back once more", _Controls(), kAll
   TestAssertIs "   selected as they had been", _Selected(), tOrder
   delete stack "Undo Controls"
end _Check

on TestTeardown
   if there is a stack "Undo Controls" then
      delete stack "Undo Controls"
   end if
end TestTeardown

on TestUndoControlsDeleted
   _Check "button" && quote & "b" & quote, "one button", "a c f h G g1* g2* z"
   _Check "button" && quote & "a" & quote && "and button" && quote & "b" & quote, "two buttons side by side", "c f h G g1* g2* z"
   _Check "button" && quote & "c" & quote && "and button" && quote & "a" & quote, "two buttons, the upper one first", "b f h G g1* g2* z"
   _Check "button" && quote & "z" & quote && "and button" && quote & "a" & quote && "and button" && quote & "c" & quote, "three buttons", "b f h G g1* g2*"
end TestUndoControlsDeleted

on TestUndoControlsOfAGroupDeleted
   _Check "button" && quote & "g1" & quote, "the first button of a group", "a b c f h G g2* z"
   _Check "button" && quote & "g2" & quote, "the last button of a group", "a b c f h G g1* z"
   _Check "button" && quote & "g2" & quote && "and button" && quote & "b" & quote, "a button of a group and another", "a c f h G g1* z"
   _Check "group" && quote & "G" & quote, "a group", "a b c f h z"
   _Check "button" && quote & "b" & quote && "and group" && quote & "G" & quote && "and button" && quote & "a" & quote, "a group between two buttons", "c f h z"
end TestUndoControlsOfAGroupDeleted

on TestUndoFieldsDeleted
   local tText
   _Check "field" && quote & "f" & quote, "a field", "a b c h G g1* g2* z"
   _Check "field" && quote & "f" & quote && "and field" && quote & "h" & quote, "two fields", "a b c G g1* g2* z"
   _Check "field" && quote & "h" & quote && "and button" && quote & "a" & quote && "and field" && quote & "f" & quote, "two fields and a button", "b c G g1* g2* z"

   _Make
   put the htmlText of field "f" into tText
   select field "f"
   delete
   undo
   TestAssert "a field comes back with its text", the htmlText of field "f" is tText
   select char 1 to 4 of field "f"
   delete
   undo
   TestAssert "   which can be changed and undone as before", the htmlText of field "f" is tText
end TestUndoFieldsDeleted

-- The messages are those that come when the user does it
on TestUndoControlsDeletedMessages
   TestSkipIfNot "wait"
   _Make
   set the script of stack "Undo Controls" to \
         "on deleteButton" & return & "note" && quote & "deleteButton" & quote & return & "end deleteButton" & return & \
         "on deleteField" & return & "note" && quote & "deleteField" & quote & return & "end deleteField" & return & \
         "on textChanged" & return & "note" && quote & "textChanged" & quote & return & "end textChanged" & return & \
         "on note pWhat" & return & "set the uNotes of this stack to the uNotes of this stack & pWhat & the short name of the target & space" & return & "end note"
   select button "a" and field "f" and button "c"
   delete
   TestAssertIs "each control is told that it goes", the uNotes of this stack, "deleteButtona deleteFieldf deleteButtonc "
   set the uNotes of this stack to empty
   undo
   TestAssertIs "   nothing is sent as they come back", the uNotes of this stack, empty
   undo
   TestAssertIs "   and each is told as it goes again", the uNotes of this stack, "deleteButtona deleteFieldf deleteButtonc "
end TestUndoControlsDeletedMessages

-- A handler of such a message can do something that can be undone itself
on TestUndoControlsDeletedWhileOneIsUndone
   TestSkipIfNot "wait"
   _Make
   select button "a" and button "b"
   delete
   undo
   set the script of button "a" to "on deleteButton" & return & \
         "select button" && quote & "z" & quote & return & "delete" & return & "end deleteButton"
   undo
   TestAssertIs "what a handler deletes as deleting is done again comes back at once", _Controls(), "c f h G g1* g2* z"
   undo
   TestAssertIs "   and has no part in what is undone then", _Controls(), kAll
   undo
   TestAssertIs "   nor in what is done again", _Controls(), "c f h G g1* g2* z"

   -- (the card of all of them, with those that have not gone yet)
   delete stack "Undo Controls"
   _Make
   create card
   go card 1
   select button "a" and button "b" and field "f"
   delete
   undo
   set the script of stack "Undo Controls" to "on deleteButton" & return & "delete card 1" & return & "end deleteButton"
   undo
   TestAssertIs "the card can go as its controls are deleted again", the number of cards, 1
   undo
   TestAssertIs "   and they go with it", the number of controls, 0
end TestUndoControlsDeletedWhileOneIsUndone

-- A handler of the stack can delete the control whose message it answers, or the
-- group that it is in, and then do what makes an undo of that no use any more. The
-- control was freed at once then, with its message still on the way. (0.2.9 for
-- Linux)
on TestUndoControlsDeletedByTheirOwnMessage
   local tDelete
   TestSkipIfNot "wait"
   put "delete" & return & "choose browse tool" & return & \
         "set the uDone of this stack to true" & return into tDelete

   _Make
   set the script of stack "Undo Controls" to "on selectedObjectChanged" & return & \
         "if the selectedObject is empty then exit selectedObjectChanged" & return & \
         tDelete & "end selectedObjectChanged"
   choose pointer tool
   select button "b"
   TestAssertIs "one that is told that it is selected", _Controls(), "a c f h G g1* g2* z"
   TestAssert "   the handler goes on to its end", the uDone of stack "Undo Controls"
   undo
   TestAssertIs "   and it does not come back", _Controls(), "a c f h G g1* g2* z"
   delete stack "Undo Controls"

   _Make
   set the script of stack "Undo Controls" to "on mouseUp" & return & \
         "select group" && quote & "G" & quote & return & tDelete & "end mouseUp"
   choose pointer tool
   send "mouseUp" to button "g1"
   TestAssertIs "one in a group that is deleted", _Controls(), "a b c f h z"
   TestAssert "   the handler goes on to its end", the uDone of stack "Undo Controls"
   undo
   TestAssertIs "   and they do not come back", _Controls(), "a b c f h z"
end TestUndoControlsDeletedByTheirOwnMessage

-- The card or the stack that they were on may be gone
on TestUndoControlsDeletedFromWhatIsGone
   TestSkipIfNot "wait"
   _Make
   create card
   go card 1
   select button "a" and field "f"
   delete
   go card 2
   delete card 1
   undo
   TestAssertIs "nothing comes back when the card is gone", the number of controls, 0
   delete stack "Undo Controls"

   _Make
   select button "a" and field "f"
   delete
   delete stack "Undo Controls"
   undo
   TestAssert "   nor when the stack is", there is no stack "Undo Controls"

   _Make
   select button "g1"
   delete
   delete group "G"
   undo
   TestAssertIs "but it does on the card when only its group is gone", _Controls(), "a b c f h z g1"
   undo
   TestAssertIs "   and goes again", _Controls(), "a b c f h z"
end TestUndoControlsDeletedFromWhatIsGone

-- A group in a group, and what comes after each of them
on TestUndoControlsBesideGroupsDeleted
   local tName, tBefore
   create stack "Undo Controls"
   set the defaultStack to "Undo Controls"
   repeat for each item tName in "a,g1,g2,h1,h2,k,z"
      create button tName
   end repeat
   group button "h1" and button "h2"
   set the name of the last group to "H"
   group button "g1" and button "g2" and group "H" and button "k"
   set the name of group 1 to "G"
   set the layer of button "z" to top
   put _Owners() into tBefore
   TestAssertIs "a group is in a group", tBefore, "a:0 G:0 g1:G g2:G H:G h1:H h2:H k:G z:0"
   repeat for each item tName in "a,g1,g2,h1,h2,k,z"
      select button tName
      delete
      undo
      TestAssertIs "button" && tName && "comes back where it was", _Owners(), tBefore
   end repeat
   repeat for each item tName in "H,G"
      select group tName
      delete
      undo
      TestAssertIs "group" && tName && "comes back where it was", _Owners(), tBefore
   end repeat
end TestUndoControlsBesideGroupsDeleted

-- Every control and the group that it is in, or 0
private function _Owners
   local tOwners, i
   repeat with i = 1 to the number of controls
      put the short name of control i & ":" after tOwners
      if word 1 of the owner of control i is "group" then
         put the short name of the owner of control i & space after tOwners
      else
         put "0 " after tOwners
      end if
   end repeat
   return word 1 to -1 of tOwners
end _Owners
