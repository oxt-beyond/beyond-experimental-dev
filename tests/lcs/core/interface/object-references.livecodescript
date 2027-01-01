script "CoreInterfaceObjectReferences"
/*
Copyright (C) 2027 OXT-Beyond contributors.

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
Which object a reference finds, by name, number, id and order, in each kind of place that it
can be looked for in, and the error when there is none. Each line of a table below is a
reference and, after a colon, what it finds: the object's long name without the stack, or
the numbers of the errors. {Top} is the id of the object that is named "Top".

There is no such background: 87; card: 88; control: 89; stack: 91; or nothing at all: 92. The
expression that says which one is wrong, of a background: 62; card: 63; control: 69; stack: 72.
*/

local sAsked

constant kLabels = "One,Two,Three,Outer,Inner,Deep,Words,Top,Text,Shared,S1,Line"

on TestSetup
   lock messages
   create invisible stack "References"
   set the defaultStack to "References"
   set the name of this card to "One"
   create group "Shared"
   set the backgroundBehavior of group "Shared" to true
   create button "S1" in group "Shared"
   create group "Outer"
   create group "Inner" in group "Outer"
   create button "Deep" in group "Inner" of group "Outer"
   create field "Words" in group "Inner" of group "Outer"
   put "one two three" & return & "four five" into field "Words"
   create button "Top"
   create field "Text"
   create graphic "Line"
   create card "Two"
   mark this card
   create button "Top"
   create card "Three"
   remove group "Shared" from this card
   create button "Alone"
   create invisible stack "RefSub"
   set the mainStack of stack "RefSub" to "References"
   set the name of card 1 of stack "RefSub" to "SubCard"
   create button "SubButton" in card 1 of stack "RefSub"
   set the defaultStack to "References"
   go card "One"
   unlock messages
end TestSetup

on TestTeardown
   lock messages
   if there is a stack "RefSub" then delete stack "RefSub"
   if there is a stack "References" then delete stack "References"
   unlock messages
end TestTeardown

private function _Found pReference
   local tError, tName, tLine, tCodes
   set the defaultStack to "References"
   try
      put value("the long name of" && pReference) into tName
   catch tError
      repeat for each line tLine in tError
         -- (from here on it is what the name, value and put say after every error)
         if item 1 of tLine is among the items of "77,456,618" then exit repeat
         put space & item 1 of tLine after tCodes
      end repeat
      if tCodes is empty then return "does not compile"
      return "error" & tCodes
   end try
   replace " of stack" && quote & "References" & quote with empty in tName
   replace quote with "'" in tName
   return tName
end _Found

private command _AssertFinds pTable
   local tIds, tLabel, tLine, tReference, tExpected
   set the defaultStack to "References"
   repeat for each item tLabel in kLabels
      if tLabel is among the items of "One,Two,Three" then
         put the short id of card tLabel into tIds[tLabel]
      else
         put the short id of control tLabel of card "One" into tIds[tLabel]
      end if
   end repeat
   set the itemDelimiter to ":"
   repeat for each line tLine in pTable
      if tLine is empty then next repeat
      put word 1 to -1 of item 1 of tLine into tReference
      put word 1 to -1 of item 2 of tLine into tExpected
      replace "'" with quote in tReference
      repeat for each key tLabel in tIds
         replace "{" & tLabel & "}" with tIds[tLabel] in tReference
      end repeat
      TestAssertIs word 1 to -1 of item 1 of tLine, _Found(tReference), tExpected
   end repeat
end _AssertFinds

-- A button of a shared group has a hilite of its own on each card, which says what card a
-- reference goes to
on TestTheCardOfASharedControl
   local tReference, tGot
   set the defaultStack to "References"
   set the sharedHilite of button "S1" of card 1 to false
   set the hilite of button "S1" of card 2 to true
   repeat for each item tReference in "button 'S1' of card 1," & \
         "button 'S1' of card 2," & \
         "button 1 of card 2," & \
         "background button 1 of card 2," & \
         "button 1 of group 'Shared' of card 2," & \
         "button 'S1' of group 1 of card 'Two'," & \
         "button id (the short id of button 'S1') of group 1 of card 2," & \
         "button id (the short id of button 'S1') of card 2," & \
         "control 1 of control 1 of card 2," & \
         "button 1 of group 1 of card 1 of background 1," & \
         "button 1 of group 1 of card 2 of background 1," & \
         "button 1 of the owner of button 'Top' of card 2," & \
         "button 1 of background 1," & \
         "button 1"
      replace "'" with quote in tReference
      if tGot is not empty then put comma after tGot
      put value("the hilite of" && tReference) after tGot
   end repeat
   TestAssertIs "each of them is of the card that it says", tGot, "false,true,true,true,true,true,true,true,true,false,true,true,false,false"
end TestTheCardOfASharedControl

-- Says that it was asked, and gives back what it was asked for
function Asked pWhat
   put pWhat & space after sAsked
   return pWhat
end Asked

on TestStacks
   _AssertFinds "stack 'References': stack 'References'" & return & \
         "stack 'RefSub': stack 'RefSub'" & return & \
         "stack 'RefSub' of stack 'References': stack 'RefSub'" & return & \
         "this stack: stack 'References'" & return & \
         "stack 'Nowhere': error 91" & return & \
         "stack 'Nowhere' of stack 'References': error 91" & return & \
         "stack 'RefSub' of stack 'Nowhere': error 91 72" & return & \
         "stack id 999999: error 91" & return & \
         "stack id 999999 of stack 'References': error 91" & return & \
         "stack id 'x': error 72" & return & \
         "stack (1/0): error 153 239 72" & return & \
         "stack (1/0) of stack 'References': error 153 239 72" & return & \
         "stack 'RefSub' of stack (1/0): error 153 239 72" & return & \
         "stack 'RefSub' of this stack: stack 'RefSub'" & return & \
         "stack id 'x' of stack 'References': error 72" & return & \
         "this stack of stack 'RefSub': stack 'RefSub'" & return & \
         "first stack: error 72" & return & \
         "any stack: error 72" & return & \
         "first stack of stack 'References': error 72" & return & \
         "stack 'References' of first stack: error 72" & return & \
         "the topStack of stack 'References': does not compile" & return & \
         "stack 'References' of card 1: does not compile"
end TestStacks

on TestCards
   _AssertFinds "card 1: card 'One'" & return & \
         "card 'Two': card 'Two'" & return & \
         "card id {Three}: card 'Three'" & return & \
         "this card: card 'One'" & return & \
         "next card: card 'Two'" & return & \
         "prev card: card 'Three'" & return & \
         "first card: card 'One'" & return & \
         "last card: card 'Three'" & return & \
         "middle card: card 'Two'" & return & \
         "second card: card 'Two'" & return & \
         "recent card: card 'SubCard' of stack 'RefSub'" & return & \
         "card 4: error 88" & return & \
         "card 0: error 88" & return & \
         "card -1: error 88" & return & \
         "card 'Nowhere': error 88" & return & \
         "card id 999999: error 88" & return & \
         "card id 'x': error 63" & return & \
         "card (1/0): error 153 239 63" & return & \
         "fourth card: error 88" & return & \
         "marked card 1: card 'Two'" & return & \
         "marked card 'Two': card 'Two'" & return & \
         "marked card 'One': error 88" & return & \
         "marked card id {Two}: card 'Two'" & return & \
         "marked card id {One}: card 'One'" & return & \
         "first marked card: card 'Two'" & return & \
         "card 1 of stack 'RefSub': card 'SubCard' of stack 'RefSub'" & return & \
         "card 'SubCard' of stack 'RefSub' of stack 'References': card 'SubCard' of stack 'RefSub'" & return & \
         "card 1 of stack 'Nowhere': error 91 63" & return & \
         "card 2 of background 'Shared': card 'Two'" & return & \
         "card 'Three' of background 'Shared': card 'Three'" & return & \
         "card id {Two} of background 1: card 'Two'" & return & \
         "last card of background id {Shared}: card 'Two'" & return & \
         "card 1 of background 'Nowhere': card 'One'" & return & \
         "card 1 of background id 999999: card 'One'" & return & \
         "card 1 of background 7: card 'One'" & return & \
         "card 1 of background (1/0): error 153 239 62" & return & \
         "card 1 of background id 'x': error 62" & return & \
         "marked card 1 of background 'Shared': card 'Two'" & return & \
         "card 1 of background 1 of stack 'RefSub': card 'SubCard' of stack 'RefSub'" & return & \
         "card 1 of this background: card 'One'" & return & \
         "card 2 of first background: card 'Two'"
end TestCards

on TestBackgroundsAndGroups
   _AssertFinds "background 1: group 'Shared' of card 'One'" & return & \
         "background 'Shared': group 'Shared' of card 'One'" & return & \
         "background id {Shared}: group 'Shared' of card 'One'" & return & \
         "this background: group 'Shared' of card 'One'" & return & \
         "background 9: error 87" & return & \
         "background 'Nowhere': error 87" & return & \
         "background id 999999: error 87" & return & \
         "background id 'x': error 62" & return & \
         "background (1/0): error 153 239 62" & return & \
         "background 'Shared' of card 2: does not compile" & return & \
         "group 'Shared': group 'Shared' of card 'One'" & return & \
         "group 'Shared' of card 2: group 'Shared' of card 'One'" & return & \
         "group 'Shared' of card 3: error 87" & return & \
         "group 1 of card 1: group 'Shared' of card 'One'" & return & \
         "last group of card 1: group 'Inner' of group 'Outer' of card 'One'" & return & \
         "group id {Inner}: group 'Inner' of group 'Outer' of card 'One'" & return & \
         "group id {Inner} of card 2: error 87" & return & \
         "group id 999999: error 87" & return & \
         "group id 'x': error 62" & return & \
         "group (1/0): error 153 239 62" & return & \
         "group 99: error 87" & return & \
         "group 'Inner': group 'Inner' of group 'Outer' of card 'One'" & return & \
         "group 'Inner' of group 'Outer': group 'Inner' of group 'Outer' of card 'One'" & return & \
         "group 1 of group 'Outer' of card 1: group 'Inner' of group 'Outer' of card 'One'" & return & \
         "first group of group 'Outer': group 'Inner' of group 'Outer' of card 'One'" & return & \
         "group id {Inner} of group id {Outer}: group 'Inner' of group 'Outer' of card 'One'" & return & \
         "group 'Outer' of group 'Inner': error 87" & return & \
         "group 'Nowhere' of group 'Outer': error 87" & return & \
         "group 9 of group 'Outer': error 87" & return & \
         "group id 999999 of group 'Outer': error 87" & return & \
         "group 1 of background 1: error 87" & return & \
         "group 'Outer' of background 'Shared' of card 1: does not compile" & return & \
         "card group 1 of card 1: error 94 63" & return & \
         "background group 1 of card 1: error 94 62" & return & \
         "card group 'Shared' of card 1: error 94 63" & return & \
         "background group 'Outer' of card 1: error 94 62" & return & \
         "background group id {Shared} of card 1: error 94 62"
end TestBackgroundsAndGroups

on TestControls
   _AssertFinds "button 'Top': button 'Top' of card 'One'" & return & \
         "button 1: button 'S1' of group 'Shared' of card 'One'" & return & \
         "first button: button 'S1' of group 'Shared' of card 'One'" & return & \
         "last button: button 'Top' of card 'One'" & return & \
         "button id {Top}: button 'Top' of card 'One'" & return & \
         "button id {Top} of card 2: error 89" & return & \
         "button id {Top} of this card: button 'Top' of card 'One'" & return & \
         "button id {Top} of stack 'RefSub': error 89" & return & \
         "control id {Top} of stack 'References': button 'Top' of card 'One'" & return & \
         "button 99: error 89" & return & \
         "button 'Nowhere': error 89" & return & \
         "button id 999999: error 89" & return & \
         "button id 'x': error 69" & return & \
         "button (1/0): error 153 239 69" & return & \
         "button 'Top' of card 'Two': button 'Top' of card 'Two'" & return & \
         "button 'Top' of card 'Nowhere': error 88 69" & return & \
         "button 'Deep': button 'Deep' of group 'Inner' of group 'Outer' of card 'One'" & return & \
         "button 'Deep' of card 1: button 'Deep' of group 'Inner' of group 'Outer' of card 'One'" & return & \
         "button 'Deep' of group 'Inner': button 'Deep' of group 'Inner' of group 'Outer' of card 'One'" & return & \
         "button 'Deep' of group 'Inner' of group 'Outer' of card 'One' of stack 'References': button 'Deep' of group 'Inner' of group 'Outer' of card 'One'" & return & \
         "button 1 of group 'Outer': button 'Deep' of group 'Inner' of group 'Outer' of card 'One'" & return & \
         "last control of group 'Outer': error 89" & return & \
         "button id {Deep} of group 'Outer': button 'Deep' of group 'Inner' of group 'Outer' of card 'One'" & return & \
         "button id {Deep} of group 'Shared': error 89" & return & \
         "button id 999999 of group 'Outer': error 89" & return & \
         "button 'Top' of group 'Outer': error 89" & return & \
         "button 9 of group 'Outer': error 89" & return & \
         "button 1 of background 'Shared' of card 2: does not compile" & return & \
         "button 1 of background 1: button 'S1' of group 'Shared' of card 'One'" & return & \
         "button 'S1' of background 'Shared': button 'S1' of group 'Shared' of card 'One'" & return & \
         "button id {S1} of background 'Shared': button 'S1' of group 'Shared' of card 'One'" & return & \
         "card button 1: button 'Deep' of group 'Inner' of group 'Outer' of card 'One'" & return & \
         "background button 1: button 'S1' of group 'Shared' of card 'One'" & return & \
         "card button 'S1': error 89" & return & \
         "background button 'Top': error 89" & return & \
         "background button id {S1}: button 'S1' of group 'Shared' of card 'One'" & return & \
         "control 1: group 'Shared' of card 'One'" & return & \
         "graphic 'Line': graphic 'Line' of card 'One'" & return & \
         "image 1: error 89" & return & \
         "scrollbar 1: error 89" & return & \
         "player 1: error 89" & return & \
         "field 'Words': field 'Words' of group 'Inner' of group 'Outer' of card 'One'" & return & \
         "button 'Words': error 89" & return & \
         "part 'Words': field 'Words' of group 'Inner' of group 'Outer' of card 'One'" & return & \
         "button 1 of stack 'RefSub': button 'SubButton' of card 'SubCard' of stack 'RefSub'" & return & \
         "button 'SubButton' of card 1 of stack 'RefSub': button 'SubButton' of card 'SubCard' of stack 'RefSub'" & return & \
         "button 1 of button 'Top': does not compile" & return & \
         "control 'Deep' of control 'Outer': button 'Deep' of group 'Inner' of group 'Outer' of card 'One'" & return & \
         "control id {Deep} of control id {Outer}: button 'Deep' of group 'Inner' of group 'Outer' of card 'One'" & return & \
         "control 1 of control 'Outer': group 'Inner' of group 'Outer' of card 'One'" & return & \
         "button (1/0) of control 'Outer': error 153 239 69" & return & \
         "button id 'x' of control 'Outer': error 69" & return & \
         "control 1 of control 'Top': error 94" & return & \
         "control 'Deep' of control 'Top': error 94" & return & \
         "control id {Deep} of control 'Top': error 94" & return & \
         "control id {Deep} of control 'Text': error 94" & return & \
         "button 1 of field 'Text': does not compile" & return & \
         "button 'x' of field 'Text': does not compile" & return & \
         "button id 1 of field 'Text': does not compile" & return & \
         "word 2 of field 'Text': error 348" & return & \
         "menu 1: error 87 69" & return & \
         "menuItem 1 of menu 1: error 87 69" & return & \
         "audioClip 1: error 89" & return & \
         "audioClip id 999999: error 89" & return & \
         "audioClip 'Nowhere': error 89" & return & \
         "first audioClip: error 89" & return & \
         "audioClip id 'x': error 69" & return & \
         "audioClip (1/0): error 153 239 69" & return & \
         "videoClip 1: error 89" & return & \
         "videoClip id 999999: error 89" & return & \
         "videoClip 'Nowhere' of stack 'RefSub': error 89" & return & \
         "last videoClip: error 89"
end TestControls

on TestObjectsInATextOrAVariable
   _AssertFinds "('button ' & quote & 'Top' & quote): button 'Top' of card 'One'" & return & \
         "('card 2'): card 'Two'" & return & \
         "('card id {Three}'): card 'Three'" & return & \
         "button 1 of ('card 2'): does not compile" & return & \
         "button 'Deep' of ('group 1 of card 1'): does not compile" & return & \
         "card 2 of ('stack ' & quote & 'References' & quote): does not compile" & return & \
         "the owner of ('button id {Deep}'): group 'Inner' of group 'Outer' of card 'One'" & return & \
         "('the owner of button id {Deep}'): group 'Inner' of group 'Outer' of card 'One'" & return & \
         "('a b'): error 69" & return & \
         "(''): error 69" & return & \
         "(1/0): error 153 239 69" & return & \
         "('button 99'): error 89 69" & return & \
         "('button 1 of'): error 69" & return & \
         "('card 1 card 2'): error 69" & return & \
         "('word 2 of field 1'): error 348" & return & \
         "('(' & quote & 'card 1' & quote & ')'): error 69" & return & \
         "button 1 of ('button 99'): does not compile" & return & \
         "button 1 of ('button 1'): does not compile" & return & \
         "card 1 of ('button 1'): does not compile" & return & \
         "stack 'RefSub' of ('button 1'): does not compile" & return & \
         "('this stack'): stack 'References'"
end TestObjectsInATextOrAVariable

-- A stack can be looked for in the data of a stack file, which comes after "url". (The address of
-- one is no such data.) Only a stack that is named there is found. Every other object of a "url",
-- as in "card 1 of url tData", ended the engine
on TestAStackInTheDataOfAFile
   local tFile, tData, tLine, tReference, tError, tThere, tWhat
   put the temporary folder & "/references-" & the milliseconds & ".oxtstack" into tFile
   lock messages
   create invisible stack "RefFile"
   set the defaultStack to "RefFile"
   create card "Second"
   create field "Here"
   put "words" into field "Here"
   save stack "RefFile" as tFile
   delete stack "RefFile"
   unlock messages
   set the defaultStack to "References"
   put url ("binfile:" & tFile) into tData
   repeat for each line tLine in "stack 'RefFile' of url tData: RefFile, true" & return & \
         "card 2 of stack 'RefFile' of url tData: Second, true" & return & \
         "field 1 of card 2 of stack 'RefFile' of url tData: Here, true" & return & \
         "card 3 of stack 'RefFile' of url tData: error 88, false" & return & \
         "stack 'Other' of url tData: error 91, false" & return & \
         "stack id 0 of url tData: error 91, false" & return & \
         "this stack of url tData: error 91, false" & return & \
         "first stack of url tData: error 91, false" & return & \
         "card 1 of url tData: error 91, false" & return & \
         "card 1 of this stack of url tData: error 91, false" & return & \
         "background 1 of url tData: error 91, false" & return & \
         "button 1 of url tData: error 91, false" & return & \
         "button 1 of card 1 of url tData: error 91, false" & return & \
         "stack 'RefFile' of url ('binfile:' & tFile): error 91, false" & return & \
         "card 1 of stack 'RefFile' of url ('binfile:' & tFile): error 91, false" & return & \
         "card 1 of url ('binfile:' & tFile): error 91, false" & return & \
         "card 1 of url (1/0): error 91, false"
      put char 1 to offset(": ", tLine) - 1 of tLine into tReference
      replace "'" with quote in tReference
      put empty into tWhat
      put empty into tThere
      try
         do "put the short name of" && tReference && "into tWhat"
      catch tError
         put "error" && item 1 of line 1 of tError into tWhat
      end try
      try
         do "put there is a" && tReference && "into tThere"
      catch tError
         put "error" && item 1 of line 1 of tError into tThere
      end try
      TestAssertIs tReference & ", and whether it is there", tWhat & "," && tThere, char offset(": ", tLine) + 2 to -1 of tLine
   end repeat
   delete file tFile
end TestAStackInTheDataOfAFile

on TestObjectsWithAWordOfTheirOwn
   _AssertFinds "the templateButton: the templateButton" & return & \
         "the templateGroup: the templateGroup" & return & \
         "templateField: the templateField" & return & \
         "the templateStack:" & return & \
         "button 1 of the templateGroup: error 89" & return & \
         "the owner of card 1: stack 'References'" & return & \
         "the owner of button 'Deep': group 'Inner' of group 'Outer' of card 'One'" & return & \
         "the owner of the owner of button 'Deep': group 'Outer' of card 'One'" & return & \
         "the owner of the owner of the owner of the owner of button 'Deep': stack 'References'" & return & \
         "the owner of button 99: error 89 69" & return & \
         "the owner of stack 'RefSub': stack 'References'" & return & \
         "the owner of stack 'References': error 92" & return & \
         "button 1 of the owner of button 'Top' of card 2: button 'S1' of group 'Shared' of card 'One'" & return & \
         "the owner of button 'S1' of card 2: group 'Shared' of card 'One'" & return & \
         "the owner of background 'Shared': card 'One'" & return & \
         "the menuObject: error 92 92" & return & \
         "the errorObject: does not compile" & return & \
         "the selectedObject: error 92 92" & return & \
         "the clickStack: error 92 92" & return & \
         "the clickField: error 92 92" & return & \
         "the clickLine: error 92 92" & return & \
         "the clickText: error 92 92" & return & \
         "the clickChunk: error 92 92" & return & \
         "the clickCharChunk: error 92 92" & return & \
         "the selectedField: error 92 92" & return & \
         "the selectedLine: error 92 92" & return & \
         "the selectedText: error 92 92" & return & \
         "the selectedChunk: error 92 92" & return & \
         "the selectedImage: error 92 92" & return & \
         "the foundField: error 92 92" & return & \
         "the foundLine: error 92 92" & return & \
         "the foundText: error 92 92" & return & \
         "the foundChunk: error 92 92" & return & \
         "the focusedObject: card 'One'" & return & \
         "the dragSource: error 92 92" & return & \
         "the dragDestination: error 92 92" & return & \
         "the dropChunk: error 92 92" & return & \
         "card 1 of the clickField: error 92 92"
end TestObjectsWithAWordOfTheirOwn

on TestObjectsUnderTheMouse
   -- (on a phone the mouse is where it was touched last, which can be in the tests' own window)
   if the mouseStack is not empty then
      TestSkip "what is under the mouse", "the mouse is in a window"
      exit TestObjectsUnderTheMouse
   end if
   _AssertFinds "the mouseStack: error 92 92" & return & \
         "the mouseControl: error 92 92" & return & \
         "the mouseLine: error 92 92" & return & \
         "the mouseText: error 92 92" & return & \
         "the mouseChunk: error 92 92" & return & \
         "the mouseCharChunk: error 92 92"
end TestObjectsUnderTheMouse

-- The places are worked out from the outside in, and what is around an error is not
private command _AssertAsks pReference, pAsked, pFound
   local tReference, tFound
   put empty into sAsked
   put pReference into tReference
   replace "'" with quote in tReference
   put _Found(tReference) into tFound
   TestAssertIs pReference, tFound, pFound
   TestAssertIs "the order of" && pReference, sAsked, pAsked
end _AssertAsks

on TestTheOrderInAReference
   _AssertAsks "button Asked('Deep') of group Asked('Inner') of group Asked('Outer') of card Asked('One') of stack Asked('References')", "References One Outer Inner Deep ", "button 'Deep' of group 'Inner' of group 'Outer' of card 'One'"
   _AssertAsks "button Asked(1) of card Asked('SubCard') of stack Asked('RefSub') of stack Asked('References')", "References RefSub SubCard 1 ", "button 'SubButton' of card 'SubCard' of stack 'RefSub'"
   _AssertAsks "card Asked('Two') of background Asked('Shared') of stack Asked('References')", "References Shared Two ", "card 'Two'"
   _AssertAsks "button Asked('Deep') of control Asked('Inner') of control Asked('Outer')", "Outer Inner Deep ", "button 'Deep' of group 'Inner' of group 'Outer' of card 'One'"
   _AssertAsks "button id Asked(999999) of group id Asked(999998) of card id Asked(999997) of stack Asked('References')", "References 999997 ", "error 88 380 220 62"
   _AssertAsks "button Asked('a') of card Asked('b') of stack Asked('c')", "c ", "error 91 380 220 63"
   _AssertAsks "button Asked('a') of group Asked('b') of card 1", "b ", "error 87 380 220 69"
   _AssertAsks "button Asked('a') of control Asked('b') of card 1", "b ", "error 89 380 220 69"
   _AssertAsks "stack Asked('a') of stack Asked('b')", "b ", "error 91 380 220 72"
   _AssertAsks "button Asked('a') of card Asked(1) of background Asked('c')", "c 1 a ", "error 89"
   _AssertAsks "button Asked('a') of card Asked('Two') of background id Asked('b')", "b ", "error 62"
   _AssertAsks "field Asked('Words') of background Asked('Outer') of stack Asked('References')", "References Outer Words ", "field 'Words' of group 'Inner' of group 'Outer' of card 'One'"
end TestTheOrderInAReference
