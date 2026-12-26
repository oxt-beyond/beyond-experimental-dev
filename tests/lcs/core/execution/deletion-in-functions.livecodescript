script "CoreExecutionDeletionInFunctions"
/*
Copyright (C) 2026 OpenXTalk-Beyond contributors

This file is part of OpenXTalk-Beyond, a fork of LiveCode Community.

LiveCode is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

LiveCode is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with LiveCode.  If not see <http://www.gnu.org/licenses/>.  */

-- A function can give a command one of its values, and delete the object that
-- the command has found already: "move button 1 to nextPlace()". The command has
-- nothing to work with then, and stops with the error that it has for an object
-- that is not there. The engine ended in most of these cases before, as
-- LiveCode's does.
--
-- The stack "test" has the cards "one" and "two", the background "shared" on
-- both, on card "one" the buttons "b" and "c", the field "f", the image "i" and
-- the group "g", and on card "two" the button "b2" and the group "g2". The stack
-- "other" has the substack "sub". The function gone() gives what it is given.

local sDeletes

function gone pValue
   local tDeletes
   put sDeletes into tDeletes
   put empty into sDeletes
   if tDeletes is not empty then do "delete" && tDeletes
   return pValue
end gone

on TestTeardown
   put empty into sDeletes
   lock messages
   if there is a stack "other" then delete stack "other"
   if there is a stack "test" then delete stack "test"
   unlock messages
   if there is a file _File() then delete file _File()
end TestTeardown

private command _MakeStacks
   constant kPicture = "iVBORw0KGgoAAAANSUhEUgAAAAQAAAAECAIAAAAmkwkpAAAAEElEQVR4nGP4z8AARwzEcQCukw/x0F8jngAAAABJRU5ErkJggg=="
   local tName
   TestTeardown
   lock messages
   create invisible stack "test"
   set the defaultStack to "test"
   set the name of card 1 of stack "test" to "one"
   create button "in shared"
   select empty
   group button "in shared" of card 1 of stack "test"
   set the name of the long owner of button "in shared" of card 1 of stack "test" to "shared"
   set the backgroundBehavior of group "shared" of card 1 of stack "test" to true
   create card "two"
   create button "b2" in card "two" of stack "test"
   create group "g2" in card "two" of stack "test"
   go card "one" of stack "test"
   create button "b"
   create button "c"
   create field "f"
   set the text of field "f" to "some words" & return & "more"
   create image "i"
   set the text of image "i" to base64Decode(kPicture)
   create group "g"
   create button "in g" in group "g" of card "one" of stack "test"
   set the script of stack "test" to "on said" & return & "end said"
   create invisible stack "other"
   create invisible stack "sub" with stack "other"
   set the defaultStack to "test"
   unlock messages
end _MakeStacks

-- "What gone() deletes", a tab and what is done
on _DoOne pWhat
   set the itemDelimiter to tab
   _MakeStacks
   put item 1 of pWhat into sDeletes
   do item 2 of pWhat
end _DoOne

private command _Check pErrors, pDeletes, pCommand
   replace "'" with quote in pDeletes
   replace "'" with quote in pCommand
   TestAssertDoesNotThrow ("nothing deleted:" && pCommand), "_DoOne", the long id of me, \
         tab & pCommand
   _CheckError pErrors, pDeletes, pCommand
end _Check

private command _CheckError pErrors, pDeletes, pCommand
   replace "'" with quote in pDeletes
   replace "'" with quote in pCommand
   TestAssertThrow (pDeletes && "deleted:" && pCommand), "_DoOne", the long id of me, \
         pErrors, pDeletes & tab & pCommand
end _CheckError

on TestCommands
   _Check "EE_CLONE_NOTARGET", "button 'b'", "clone button 'b' as gone('copy')"
   _Check "EE_CLONE_NOTARGET", "stack 'other'", "clone stack 'other' as gone('test copy'); delete it"
   _Check "EE_PLACE_NOBACKGROUND", "group 'g'", "place group 'g' onto card gone(2)"
   _Check "EE_REMOVE_NOOBJECT", "group 'shared'", "remove group 'shared' from card gone(2)"
   _Check "EE_ROTATE_NOTIMAGE", "image 'i'", "rotate image 'i' by gone(90)"
   _Check "EE_CROP_NOTIMAGE", "image 'i'", "crop image 'i' to gone('0,0,1,1')"
   _Check "EE_RELAYER_NOSOURCE", "button 'b'", "relayer button 'b' before layer gone(1)"
   _Check "EE_RELAYER_NOSOURCE", "button 'b'", "relayer button 'b' before button gone('c')"
   _Check "EE_DISPATCH_BADTARGET", "button 'b'", "dispatch 'said' to button 'b' with gone(1)"
   _Check "EE_DISPATCH_BADTARGET", "group 'g'", "dispatch 'said' to button 'in g' with 1, gone(2)"
   _Check "EE_DISPATCH_BADTARGET", "stack 'other'", "dispatch function 'said' to stack 'other' with gone(1)"
   _Check "EE_MOVE_BADOBJECT", "button 'b'", "move button 'b' to gone('20,20') in 1 millisecond"
   _Check "EE_MOVE_BADOBJECT", "button 'b'", "move button 'b' to '20,20' in gone(1) milliseconds"
   _Check "EE_MOVE_BADOBJECT", "button 'b'", "move button 'b' from gone('1,1') to '20,20' in 1 millisecond"
   _Check "EE_SHOW_NOOBJ", "button 'b'", "show button 'b' at gone('20,20')"
   _Check "EE_SHOW_NOOBJ", "button 'b'", "show button 'b' with visual effect gone('dissolve')"
   _Check "EE_HIDE_NOOBJ", "group 'g'", "hide group 'g' with visual effect gone('dissolve')"
   _Check "EE_EXPORT_NOSELECTED", "card 'two'", \
         "local x; export snapshot from rect gone('0,0,5,5') of card 'two' to x as PNG"
   _Check "EE_EXPORT_NOSELECTED", "button 'b'", \
         "local x; export snapshot from button 'b' at size gone('5,5') to x as PNG"
   _Check "EE_EXPORT_NOSELECTED", "image 'i'", \
         "local x; export image 'i' to x as GIF with gone(16) color optimized palette"
   _Check "EE_SAVE_NOTARGET", "stack 'other'", "save stack 'other' as gone(_File()); delete file _File()"
   _CheckError "EE_PRINT_NOTARGET", "card 'two'", "print card 'two' from gone('0,0') to '5,5'"
   _CheckError "EE_EDIT_BADTARGET", "button 'b'", "edit the script of button 'b' at gone('1')"
   _CheckError "EE_SUBWINDOW_BADEXP", "button 'b'", "popup button 'b' at gone('20,20')"
   _CheckError "EE_SUBWINDOW_BADEXP", "stack 'other'", "sheet stack 'other' in stack gone('test')"
   _CheckError "EE_CREATE_BADBGORCARD", "group 'g'", \
         "put empty into url ('binfile:' & _File()); import paint from file _File() with mask gone('') into group 'g'"
end TestCommands

function _File
   return the temporary folder & "/oxt-deletion-in-functions-" & the processId
end _File

-- What gets a message whose parameters come from a function
on TestSend
   _Check "EE_SEND_BADTARGET", "button 'b'", "send 'said gone(1)' to button 'b'"
   _Check "EE_SEND_BADTARGET", "card 'two'", "send 'said gone(1), 2' to card 'two'"
   _Check "EE_SEND_BADTARGET", "button 'b'", "call 'said gone(1)' of button 'b'"
   _Check "EE_SEND_BADTARGET", "button 'b'", "send 'said gone(1)' to button 'b' in 1 millisecond"
   _Check "EE_SEND_BADTARGET", "button 'b'", "send 'said' to button 'b' in gone(1) milliseconds"
end TestSend

-- Several objects at a time: finding one deletes another
on TestSeveral
   _Check "EE_CLIPBOARD_BADOBJ", "button 'b'", "copy button 'b' and button gone('c') to card 'two'"
   _Check "EE_CLIPBOARD_BADOBJ", "button 'b'", "copy button 'b' to card gone(2)"
   _Check "EE_CLIPBOARD_BADOBJ", "button 'b'", "cut button 'b' and field 'f' to group gone('g')"
   _CheckError "EE_CLIPBOARD_BADOBJ", "button 'b'", "copy button 'b' and button gone('c')"
   _Check "EE_SELECT_BADTARGET", "button 'b'", "select button 'b' and button gone('c')"
   _Check "EE_CHUNK_CANTFINDOBJECT", "button 'b'", "group button 'b' and button gone('c')"
   _Check "EE_CHUNK_CANTFINDOBJECT", "button 'b'", "delete button 'b' and button gone('c')"
   _Check "EE_CHUNK_CANTFINDOBJECT", "group 'g'", "delete button 'in g' and button gone('c')"
   _Check "EE_CHUNK_CANTFINDOBJECT", "field 'f'", "delete word gone(1) of field 'f'"
   _Check "EE_CHUNK_CANTFINDOBJECT", "field 'f'", \
         "delete word 1 of field 'f' and char gone(1) of button 'b'"
end TestSeveral

on TestFunctions
   _Check "EE_INTERSECT_NOOBJECT", "button 'b'", "get intersect(button 'b', button gone('c'))"
   _Check "EE_INTERSECT_NOOBJECT", "button 'b'", "get intersect(button 'b', button 'c', gone('bounds'))"
   _Check "EE_INTERSECT_NOOBJECT", "button 'c'", "get intersect(button 'b', button 'c', gone('bounds'))"
   _Check "EE_WITHIN_NOCONTROL", "button 'b'", "get within(button 'b', gone('20,20'))"
   _Check "EE_MEASURE_TEXT_NOOBJECT", "button 'b'", "get measureText(gone('abc'), button 'b')"
   _Check "EE_MEASURE_TEXT_NOOBJECT", "button 'b'", "get measureText('abc', button 'b', gone('size'))"
end TestFunctions

-- "button nextName() of card 2" when the function deletes card 2
on TestReferences
   _Check "EE_CHUNK_NOTARGET", "card 'two'", "get the name of button gone('b2') of card 'two'"
   _Check "EE_CHUNK_NOTARGET", "card 'two'", "get the name of button gone(1) of card 'two'"
   _Check "EE_CHUNK_NOTARGET", "card 'two'", "get the name of group gone('g2') of card 'two'"
   _Check "EE_CHUNK_NOTARGET", "card 'one'", "get the name of button gone('b')"
   _Check "EE_CHUNK_NOTARGET", "group 'g'", "get the name of button gone('in g') of group 'g'"
   _Check "EE_CHUNK_NOCARD", "group 'shared'", "get the name of card gone(1) of background 'shared'"
   _Check "EE_CHUNK_NOTARGET", "stack 'other'", "get the name of card gone(1) of stack 'other'"
   _Check "EE_CHUNK_NOTARGET", "stack 'other'", "get the name of stack gone('sub') of stack 'other'"
   _Check "EE_CHUNK_NOTARGET", "stack 'test'", "get the name of background gone('shared') of stack 'test'"
   _CheckError "EE_CHUNK_NOTARGET", "stack 'other'", "get the name of audioClip gone('a') of stack 'other'"
   _CheckError "EE_CHUNK_NOTARGET", "stack 'other'", "get the name of videoClip id gone(1) of stack 'other'"

   _Check "EE_CHUNK_CANTFINDOBJECT", "field 'f'", "get the textStyle of word gone(1) of field 'f'"
   _Check "EE_CHUNK_CANTFINDOBJECT", "field 'f'", "set the textStyle of word gone(1) of field 'f' to 'bold'"
   _Check "EE_CHUNK_CANTFINDOBJECT", "field 'f'", "put 'a' into word gone(1) of field 'f'"
   _Check "EE_CHUNK_CANTFINDOBJECT", "button 'b'", "put 'a' after char gone(1) of button 'b'"
   _Check "EE_CHUNK_CANTFINDOBJECT", "field 'f'", "select word gone(1) of field 'f'"
   _Check "EE_CHUNK_CANTFINDOBJECT", "field 'f'", "get the markdownText of line gone(1) of field 'f'"
   _Check "EE_CHUNK_CANTFINDOBJECT", "field 'f'", "get the formattedBaseline of line gone(1) of field 'f'"
end TestReferences

-- What does without the deleted object, as before
on TestWhatNeedsNoMore
   _MakeStacks
   put "stack" && quote & "test" & quote into sDeletes
   TestAssert "a stack is found when the default stack is deleted", \
         the short name of stack gone("other") is "other"

   _MakeStacks
   put "stack" && quote & "test" & quote into sDeletes
   set the altId of stack "other" to 100
   TestAssert "and by its id", \
         the short name of stack id gone(100) is "other"

   _MakeStacks
   put "field" && quote & "f" & quote into sDeletes
   get word gone(2) of field "f"
   TestAssert "a word of a deleted field", it is "words" and there is no field "f"

   _MakeStacks
   put "card" && quote & "two" & quote into sDeletes
   TestAssert "there is no button on a deleted card", \
         there is not a button gone("b2") of card "two" of stack "test"

   _MakeStacks
   put "button" && quote & "b" & quote into sDeletes
   put gone("a") into word 1 of field "f"
   TestAssert "another object is deleted", \
         field "f" is ("a words" & return & "more") and there is no button "b"
end TestWhatNeedsNoMore

on TestGo
   _MakeStacks
   put "stack" && quote & "other" & quote into sDeletes
   go card gone(1) of stack "other"
   TestAssert "go to a card of a deleted stack", the result is "no such card"

   _MakeStacks
   put "stack" && quote & "other" & quote into sDeletes
   go invisible stack gone("sub") of stack "other"
   TestAssert "go to a substack of a deleted stack", the result is "no such card"

   _MakeStacks
   put "card" && quote & "two" & quote into sDeletes
   go card "two" of stack "test" in window gone("other")
   TestAssert "go to a deleted card", the result is "no such card" and \
         the short name of this card of stack "test" is "one"

   _MakeStacks
   put "group" && quote & "shared" & quote into sDeletes
   go card gone(2) of background "shared"
   TestAssert "go to a card of a deleted background", there is no group "shared"

   _MakeStacks
   go card gone("two") of stack "test"
   TestAssert "go when nothing is deleted", the result is empty and \
         the short name of this card of stack "test" is "two"
end TestGo

-- "sort lines of field 1 by nextKey(each)" when the function deletes the field
on TestSortAField
   local tKind
   repeat for each item tKind in "field,lines of field,items of field"
      _Check "EE_SORT_CANTSORT", "field 'f'", "sort" && tKind && "'f' by gone(each)"
   end repeat
   _Check "EE_SORT_CANTSORT", "group 'g'", \
         "create field 'h' in group 'g'; put '2,1' into field 'h'; sort items of field 'h' numeric by gone(each)"
   _Check "EE_SORT_CANTSORT", "stack 'other'", \
         "create field 'h' in card 1 of stack 'other'; put 'b' & return & 'a' into field 'h' of stack 'other';" && \
         "sort lines of field 'h' of stack 'other' by gone(each)"
end TestSortAField

local sLines

-- What a line is sorted by: itself. When it is "2" the text is changed.
function _Key pLine
   if pLine is 2 then do sLines
   return pLine
end _Key

private command _SortLines pWhat, pText, pExpected
   _MakeStacks
   put replaceText(pText, " ", return) into field "f"
   replace "'" with quote in pWhat
   put pWhat into sLines
   sort lines of field "f" numeric by _Key(each)
   TestAssertIs ("sort" && quote & pText & quote && "when the function does:" && pWhat), \
         replaceText(field "f", return, " "), pExpected
end _SortLines

-- A function that says what to sort by can change the field's lines, too. Those
-- that it takes away are gone, and those that it makes are not lost.
on TestSortAFieldThatChanges
   _SortLines "get 1", "3 2 1", "1 2 3"
   _SortLines "put 7 into line 1 of field 'f'", "3 2 1", "1 2 7"
   _SortLines "put return & 0 after field 'f'", "3 2 1", "1 2 3 0"
   _SortLines "delete line 1 of field 'f'", "3 2 1", "1 2"
   _SortLines "delete line 2 of field 'f'", "3 2 1", "1 3"
   _SortLines "delete line 3 of field 'f'", "3 2 1", "2 3"
   _SortLines "put empty into field 'f'", "3 2 1", ""
   _SortLines "put '9 8' into field 'f'", "3 2 1", "9 8"
   _SortLines "sort lines of field 'f' descending", "3 1 2", "1 2 3"

   local tText
   _MakeStacks
   put "3" & return & "2" & return & "1" into field "f"
   put "put 0 & return before field" && quote & "f" & quote into sLines
   sort lines of field "f" numeric by _Key(each)
   put field "f" into tText
   sort lines of tText numeric
   TestAssertIs "a line that is put before the others", replaceText(tText, return, " "), "0 1 2 3"
end TestSortAFieldThatChanges
