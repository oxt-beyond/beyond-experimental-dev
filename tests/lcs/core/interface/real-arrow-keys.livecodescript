script "CoreInterfaceRealArrowKeys"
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
The arrow keys of a keyboard in a field. (What they do in many more texts is in
core/field/keys-through-mixed-text, with keys that a script can type)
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
   set the rect of stack "RealKeys" to 100,100,500,400
   create field "Text"
   set the rect of field "Text" to 20,20,380,80
   -- "ab ABC cd", with three letters of Hebrew as the capitals: seen as ab CBA cd
   set the text of field "Text" to "ab" && numToCodepoint(0x05D0) & numToCodepoint(0x05D1) & numToCodepoint(0x05D2) && "cd"
   wait 50 milliseconds with messages
   KeysAndMouse "move 110 110; focus" && the windowId of stack "RealKeys"
   TestAssertIs "the keys are for the stack", the result, empty
end TestSetup

on TestTeardown
   if there is a stack sLibrary then
      KeysAndMouseStop
   end if
   if there is a stack "RealKeys" then
      delete stack "RealKeys"
   end if
   if there is a stack sLibrary then
      stop using stack sLibrary
      delete stack sLibrary
   end if
end TestTeardown

-- The place after each of nine presses, as the number of chars before it
private function _Places pKeys
   local tPlaces
   repeat 9 times
      KeysAndMouse pKeys & "; wait 10"
      put word 4 of the selectedChunk & space after tPlaces
   end repeat
   return word 1 to -1 of tPlaces
end _Places

on TestArrowKeysThroughHebrew
   set the defaultStack to "RealKeys"
   focus on field "Text"
   select before field "Text"
   TestAssertIs "to the right", _Places("key Right"), "1 2 3 5 4 3 7 8 9"
   TestAssertIs "to the left", _Places("key Left"), "8 7 6 4 5 6 2 1 0"
end TestArrowKeysThroughHebrew

on TestArrowKeysSelectHebrew
   set the defaultStack to "RealKeys"
   focus on field "Text"
   select before field "Text"
   TestAssertIs "what is selected ends where the key went", _Places("press Shift_L; key Right; release Shift_L"), "1 2 3 5 4 3 7 8 9"
   TestAssertIs "all of it in the end", the selectedText, the text of field "Text"
end TestArrowKeysSelectHebrew
