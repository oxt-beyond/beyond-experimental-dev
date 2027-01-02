script "CoreInterfaceRealKeys"
/*
Copyright (C) 2026 OXT-Beyond contributors.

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

/*
Keys that are pressed on a keyboard of the screen, and what they do in a stack: the messages
that they send, and what becomes of them when no handler takes those.
*/

local sLibrary

on TestSetup
   local tProblem
   TestSkipIfNot "ui"
   TestSkipIfNot "platform", "Linux"
   put the effective filename of me into sLibrary
   set the itemDelimiter to slash
   put "_keys-and-mouse.livecodescript" into item -1 of sLibrary
   start using stack sLibrary
   put KeysAndMouseStart() into tProblem
   if tProblem is not empty then
      throw "there is no keyboard:" && tProblem
   end if
   create stack "RealKeys"
   set the defaultStack to "RealKeys"
   set the rect of stack "RealKeys" to 100,100,700,600
   wait 50 milliseconds with messages
   KeysAndMouse "move 110 110; focus" && the windowId of stack "RealKeys"
   get WhatWasSaid()
end TestSetup

on TestTeardown
   if there is a stack sLibrary then
      KeysAndMouseStop
   end if
   choose browse tool
   if there is a stack "RealKeys" then
      delete stack "RealKeys"
   end if
   if there is a stack sLibrary then
      stop using stack sLibrary
      delete stack sLibrary
   end if
end TestTeardown

private command PressKeys pWhat
   KeysAndMouse pWhat
   TestAssertIs "the keys" && pWhat, the result, empty
   set the defaultStack to "RealKeys"
end PressKeys

on TestKeysAreMessages
   set the defaultStack to "RealKeys"
   set the script of stack "RealKeys" to ScriptThatSays("arrowKey,functionKey,escapeKey,returnKey,enterKey,tabKey,backspaceKey,deleteKey," & \
         "cutKey,copyKey,pasteKey,undoKey,helpKey,keyDown,keyUp,commandKeyDown,optionKeyDown,controlKeyDown")
   PressKeys "key Left; key Right; key Up; key Down"
   TestAssertIs "arrows", WhatWasSaid(), "arrowKey left, arrowKey right, arrowKey up, arrowKey down"
   PressKeys "key F5; key F6; key F12"
   TestAssertIs "function keys", WhatWasSaid(), "functionKey 5, functionKey 6, functionKey 12"
   PressKeys "key Escape; key Return; key KP_Enter; key Tab; key BackSpace; key Delete"
   TestAssertIs "keys with a message of their own", WhatWasSaid(), \
         "escapeKey, returnKey, enterKey, tabKey, backspaceKey, deleteKey"
   PressKeys "key a; key B; key space"
   TestAssertIs "characters", WhatWasSaid(), "keyDown a, keyUp a, keyDown B, keyUp B, keyDown, keyUp"
   PressKeys "press Control_L; key x; key c; key v; key z; key q; release Control_L"
   TestAssertIs "with the control key", WhatWasSaid(), \
         "commandKeyDown 65507, commandKeyDown x, cutKey, keyUp x, commandKeyDown c, copyKey, keyUp c, commandKeyDown v, pasteKey, keyUp v, " & \
         "commandKeyDown z, undoKey, keyUp z, commandKeyDown q, keyUp q"
   PressKeys "press Shift_L; key Insert; key Delete; release Shift_L; press Control_L; key Insert; release Control_L"
   TestAssertIs "the older keys of the clipboard", WhatWasSaid(), "pasteKey, cutKey, commandKeyDown 65507, copyKey"
   PressKeys "press Alt_L; key y; release Alt_L"
   TestAssertIs "with the option key", WhatWasSaid(), "optionKeyDown 65513, optionKeyDown y, keyUp y"
end TestKeysAreMessages

on TestKeysThatAreDown
   set the defaultStack to "RealKeys"
   PressKeys "press Shift_L; press a"
   TestAssertIs "shift", the shiftKey && the controlKey && the optionKey, "down up up"
   TestAssertIs "both keys", the keysDown contains 65 and the keysDown contains 65505, true
   PressKeys "release a; release Shift_L; press Control_L; press Alt_L"
   TestAssertIs "the two others", the shiftKey && the controlKey && the optionKey, "up down down"
   PressKeys "release Control_L; release Alt_L"
   TestAssertIs "none", the shiftKey && the controlKey && the optionKey & the keysDown, "up up up"
end TestKeysThatAreDown

on TestArrowsGoToOtherCards
   set the defaultStack to "RealKeys"
   lock messages
   repeat 3 times
      create card
   end repeat
   go to card 1
   unlock messages
   set the navigationArrows to true
   PressKeys "key Right"
   TestAssertIs "the next card", the number of this card, 2
   PressKeys "key Left"
   TestAssertIs "the card before it", the number of this card, 1
   PressKeys "press Control_L; key Right; release Control_L"
   TestAssertIs "the last one", the number of this card, 4
   PressKeys "press Control_L; key Left; release Control_L"
   TestAssertIs "the first one", the number of this card, 1
   go to card 3
   go to card 2
   PressKeys "key Up"
   TestAssertIs "the card that was there before", the number of this card, 3
   PressKeys "key Down"
   TestAssertIs "forth again", the number of this card, 2
   PressKeys "key Up; press Control_L; key Down; release Control_L"
   TestAssertIs "to the newest", the number of this card, 2
   set the navigationArrows to false
   go to card 1
   PressKeys "key Right"
   TestAssertIs "not when that is not wanted", the number of this card, 1
   set the navigationArrows to true
end TestArrowsGoToOtherCards

on TestKeysGoFromControlToControl
   local tName
   set the defaultStack to "RealKeys"
   create button "push"
   set the script of button "push" to ScriptThatSays("mouseUp,focusIn,focusOut")
   set the traversalOn of button "push" to true
   set the default of button "push" to true
   create field "one"
   set the script of field "one" to ScriptThatSays("openField,closeField,exitField,enterInField,returnInField")
   set the top of field "one" to 200
   create group "choices"
   set the radioBehavior of group "choices" to true
   repeat for each item tName in "first,second,third"
      create button tName in group "choices"
      set the style of button tName to "radioButton"
      set the traversalOn of button tName to true
      set the top of button tName to 30 * the number of button tName
   end repeat
   set the hilitedButton of group "choices" to 1
   set the traversalOn of group "choices" to true
   set the tabGroupBehavior of group "choices" to true

   PressKeys "key Return"
   TestAssertIs "return presses the button that it is for", WhatWasSaid(), "mouseUp 1 push"
   focus on button "push"
   get WhatWasSaid()
   PressKeys "key Tab"
   TestAssertIs "the tab key goes on", WhatWasSaid(), "focusOut push, openField one"
   PressKeys "key a; key Tab"
   TestAssertIs "and a field that was changed is closed", WhatWasSaid(), "closeField one"
   TestAssertIs "the next is in the group", the short name of the focusedObject, "first"
   PressKeys "key Down"
   TestAssertIs "arrows go from button to button there", the short name of the focusedObject, "second"
   PressKeys "key Right; key Down"
   TestAssertIs "around", the short name of the focusedObject, "first"
   PressKeys "key Up; key space"
   TestAssertIs "and the space bar presses one", the hilitedButtonName of group "choices", the short name of the focusedObject
   -- (an arrow key has been in the group, and it is left all the same)
   PressKeys "press Shift_L; key Tab; release Shift_L"
   TestAssertIs "and back out of it", the short name of the focusedObject, "one"
   PressKeys "key Tab; key Down; key Tab"
   TestAssertIs "on into it, down and out of it", the short name of the focusedObject, "push"
   PressKeys "press Shift_L; key Tab; release Shift_L"
   TestAssertIs "back into it", the short name of the focusedObject, "third"
   PressKeys "key Left"
   TestAssertIs "and to the left", the short name of the focusedObject, "second"
   PressKeys "press Shift_L; key Tab; release Shift_L"
   TestAssertIs "and out of it", the short name of the focusedObject, "one"
end TestKeysGoFromControlToControl

on TestKeysInAField
   local tText
   set the defaultStack to "RealKeys"
   create field "text"
   set the rect of field "text" to 20,20,380,120
   set the textHeight of field "text" to 20
   set the fixedLineHeight of field "text" to true
   set the vScrollbar of field "text" to true
   set the hScrollbar of field "text" to true
   set the dontWrap of field "text" to true
   repeat with tText = 1 to 40
      put "aaaa bbbb cccc dddd" into line tText of field "text"
   end repeat
   select after char 7 of field "text"
   PressKeys "key Right; key Right"
   TestAssertIs "two to the right", word 4 of the selectedChunk, 9
   PressKeys "key Left"
   TestAssertIs "one to the left", word 4 of the selectedChunk, 8
   PressKeys "key Down; key Down; key Up"
   TestAssertIs "down and up", word 4 of the selectedChunk, 28
   PressKeys "key End"
   TestAssertIs "the end of the line", word 4 of the selectedChunk, 39
   PressKeys "key Home"
   TestAssertIs "its start", word 4 of the selectedChunk, 20
   PressKeys "press Control_L; key End; release Control_L"
   TestAssertIs "the end of all", word 4 of the selectedChunk, the number of chars of field "text"
   PressKeys "press Control_L; key Home; release Control_L"
   TestAssertIs "the start", word 4 of the selectedChunk, 0
   PressKeys "key Next"
   TestAssert "a page down", word 2 of the selectedLine > 2
   PressKeys "key Prior"
   TestAssertIs "and up", word 2 of the selectedLine, 1
   PressKeys "press Shift_L; key Right; key Right; key Down; release Shift_L"
   TestAssertIs "what is selected", the selectedChunk, "char 1 to 22 of field 1"
   PressKeys "press Shift_L; press Control_L; key Right; release Control_L; key Left; release Shift_L"
   TestAssertIs "and a word more", the selectedChunk, "char 1 to 23 of field 1"
   PressKeys "key Left; key Delete"
   TestAssertIs "one is deleted", line 1 of field "text", "aaa bbbb cccc dddd"
   PressKeys "press Control_L; key Delete; release Control_L"
   TestAssertIs "and a word", line 1 of field "text", " bbbb cccc dddd"
   PressKeys "press Alt_L; key BackSpace; release Alt_L"
   TestAssertIs "which is there again", line 1 of field "text", "aaa bbbb cccc dddd"
   select char 1 to 3 of field "text"
   PressKeys "press Control_L; key x; key v; key v; release Control_L"
   TestAssertIs "cut and pasted twice", line 1 of field "text", "aaaaaa bbbb cccc dddd"
   select char 7 to 11 of field "text"
   PressKeys "press Control_L; key Insert; release Control_L; key Right; press Shift_L; key Insert; release Shift_L"
   TestAssertIs "copied and pasted", line 1 of field "text", "aaaaaa bbbb bbbb cccc dddd"

   -- a wheel and the scroll keys
   select empty
   set the scroll of field "text" to 0
   PressKeys "move" && PlaceOnTheScreen("200,70") & "; down 5; up 5"
   TestAssert "the wheel", the scroll of field "text" > 0
   PressKeys "down 4; up 4; down 4; up 4"
   TestAssertIs "and back", the scroll of field "text", 0
   set the width of field "text" to 60
   PressKeys "move" && PlaceOnTheScreen("200,70") & "; down 7; up 7"
   TestAssert "to the side", the hScroll of field "text" > 0
   PressKeys "down 6; up 6; down 6; up 6"
   TestAssertIs "and back again", the hScroll of field "text", 0
end TestKeysInAField

on TestKeysOfObjectsThatAreSelected
   set the defaultStack to "RealKeys"
   create button "one"
   set the loc of button "one" to 100,100
   create button "two"
   set the loc of button "two" to 200,100
   choose pointer tool
   select button "one"
   PressKeys "press Control_L; key Insert; release Control_L; key Delete"
   TestAssertIs "it is gone", the number of buttons, 1
   TestAssert "and there again", not (there is a button "one")
   PressKeys "press Alt_L; key BackSpace; release Alt_L"
   TestAssertIs "when that is taken back", there is a button "one", true
   select button "two"
   PressKeys "press Shift_L; key Delete; release Shift_L"
   TestAssertIs "cut", there is a button "two", false
   PressKeys "press Shift_L; key Insert; release Shift_L"
   TestAssertIs "pasted", there is a button "two", true
   select button "two"
   PressKeys "key BackSpace"
   TestAssertIs "deleted with the other key", there is a button "two", false
end TestKeysOfObjectsThatAreSelected
