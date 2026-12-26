script "CoreExecutionAfterAnError"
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

-- The name of an object has parts: "card theCard() of stack "NoSuch"". When one
-- part is wrong the engine asks for the next one all the same, and gives the error
-- after that. But when the next one comes from a function without parameters, the
-- end of that function takes the error away. So the statement goes on with the card
-- of that name in the stack that is open: "delete" deletes it, "set" changes it, and
-- no error says so. It is the same with the keys of "sort", and with the number of
-- a line in an object that has no text.
--
-- This is a fault, in LiveCode 9.6.3 too. It stays, because a script can work today
-- thanks to it, and would stop with an error without it. These tests hold what the
-- statements do, so that nobody changes it unawares.

local sAsked

function afterErrorCard
   add 1 to sAsked
   return "second"
end afterErrorCard

function afterErrorGroup
   add 1 to sAsked
   return "both"
end afterErrorGroup

function afterErrorField
   add 1 to sAsked
   return "one"
end afterErrorField

function afterErrorName pName
   add 1 to sAsked
   return pName
end afterErrorName

function afterErrorNumber
   add 1 to sAsked
   return 1
end afterErrorNumber

private command _MakeStack
   if there is a stack "AfterAnError" then
      delete stack "AfterAnError"
   end if
   create invisible stack "AfterAnError"
   set the defaultStack to "AfterAnError"
   set the name of this card to "first"
   create card "second"
   go invisible card "first" of stack "AfterAnError"
   set the defaultStack to "AfterAnError"
   create field "one"
   put "text of one" into field "one"
   create group "both"
   create field "two" in group "both"
   put "text of two" into field "two"
   set the defaultStack to "AfterAnError"
   put 0 into sAsked
end _MakeStack

-- What the stack holds
private function _State
   local tState, tCard, tField
   repeat with tCard = 1 to the number of cards of stack "AfterAnError"
      put return & the short name of card tCard of stack "AfterAnError" & "," & \
            the number of groups of card tCard of stack "AfterAnError" after tState
      repeat with tField = 1 to the number of fields of card tCard of stack "AfterAnError"
         put "," & the short name of field tField of card tCard of stack "AfterAnError" & ":" & \
               the visible of field tField of card tCard of stack "AfterAnError" & ":" & \
               field tField of card tCard of stack "AfterAnError" after tState
      end repeat
   end repeat
   return the short name of this card of stack "AfterAnError" & tState
end _State

-- What a statement gives: the number of its first error, the value of "it", and
-- what the stack holds then
private function _Try pStatement
   local tError, tGot
   _MakeStack
   put "put `nothing` into it" & return & pStatement & return & "put it into tGot" into pStatement
   replace "`" with quote in pStatement
   try
      do pStatement
   catch tError
   end try
   return "error" && item 1 of line 1 of tError & return & "it:" && tGot & return & _State()
end _Try

-- The statements that go on with the object of that name in what is open
private function _GoingOn
   return "set the name of card CARD of stack `NoSuch` to `other`" & return & \
         "set the cNote of card CARD of stack `NoSuch` to `other`" & return & \
         "set the visible of field FIELD of group `NoSuch` to false" & return & \
         "put `other` into field FIELD of group `NoSuch`" & return & \
         "delete card CARD of stack `NoSuch`" & return & \
         "delete group GROUP of stack `NoSuch`" & return & \
         "delete field FIELD of group `NoSuch`" & return & \
         "hide field FIELD of group `NoSuch`" & return & \
         "replace `text` with `other` in field FIELD of group `NoSuch`" & return & \
         "sort lines of field FIELD of group `NoSuch`" & return & \
         "get the short name of card CARD of stack `NoSuch`" & return & \
         "get the number of fields of card CARD of stack `NoSuch`" & return & \
         "get field FIELD of group `NoSuch`" & return & \
         "get line 1 of field FIELD of group `NoSuch`" & return & \
         "get the short name of the owner of card CARD of stack `NoSuch`" & return & \
         "get there is a card CARD of stack `NoSuch`" & return & \
         "get there is not a field FIELD of group `NoSuch`" & return & \
         "get exists(card CARD of stack `NoSuch`)"
end _GoingOn

-- The statements that give the error with any name: what is on a card that is not
-- there, and what "send" and "do" are meant for
private function _Stopping
   return "set the visible of field FIELD of card `NoSuch` to false" & return & \
         "put `other` after word 1 of field FIELD of card `NoSuch`" & return & \
         "delete group GROUP of card `NoSuch`" & return & \
         "create field `three` in group GROUP of card `NoSuch`" & return & \
         "hide group GROUP of card `NoSuch`" & return & \
         "move group GROUP of card `NoSuch` to 5,5 in 0 milliseconds" & return & \
         "get the short name of group GROUP of card `NoSuch`" & return & \
         "get field FIELD of card `NoSuch`" & return & \
         "get there is a group GROUP of card `NoSuch`" & return & \
         "send `afterErrorNothing` to card CARD of stack `NoSuch`" & return & \
         "dispatch `afterErrorNothing` to group GROUP of card `NoSuch`" & return & \
         "do `get 1` in card CARD of stack `NoSuch`"
end _Stopping

private function _WithNames pStatement, pCard, pGroup, pField
   set the caseSensitive to true
   replace "CARD" with pCard in pStatement
   replace "GROUP" with pGroup in pStatement
   replace "FIELD" with pField in pStatement
   return pStatement
end _WithNames

private function _WithoutTheMistake pStatement
   replace " of stack `NoSuch`" with empty in pStatement
   replace " of group `NoSuch`" with empty in pStatement
   replace " of card `NoSuch`" with empty in pStatement
   return pStatement
end _WithoutTheMistake

on TestNamesFromFunctions
   local tStatement, tExpected, tGot, tWrong
   repeat for each line tLine in _GoingOn()
      put _WithNames(tLine, "afterErrorCard()", "afterErrorGroup()", "afterErrorField()") into tStatement
      put _Try(_WithoutTheMistake(tStatement)) into tExpected
      put _Try(tStatement) into tGot
      if tGot is not tExpected then
         TestDiagnostic tStatement & ": expected" && line 1 to 2 of tExpected & ", got" && line 1 to 2 of tGot
         put tStatement & return after tWrong
      end if
   end repeat
   TestAssert "after a mistake, a name from a function is looked for in what is open", tWrong is empty

   put empty into tWrong
   repeat for each line tLine in _Stopping()
      put _Try(_WithNames(tLine, "`second`", "`both`", "`one`")) into tExpected
      put _WithNames(tLine, "afterErrorCard()", "afterErrorGroup()", "afterErrorField()") into tStatement
      put _Try(tStatement) into tGot
      if tGot is not tExpected then
         TestDiagnostic tStatement & ": expected" && line 1 to 2 of tExpected & ", got" && line 1 to 2 of tGot
         put tStatement & return after tWrong
      end if
   end repeat
   TestAssert "with these statements it gives the error", tWrong is empty
   delete stack "AfterAnError"
end TestNamesFromFunctions

-- A name that is a text, or that comes from a function with a parameter, leaves the
-- error as it is
on TestOtherNames
   local tStatement, tText, tWithParameter, tWrong
   repeat for each line tLine in _GoingOn() & return & _Stopping()
      if tLine contains "there is" or tLine contains "exists" then
         next repeat
      end if
      put _Try(_WithNames(tLine, "`second`", "`both`", "`one`")) into tText
      put _WithNames(tLine, "afterErrorName(`second`)", "afterErrorName(`both`)", "afterErrorName(`one`)") into tStatement
      put _Try(tStatement) into tWithParameter
      if tText begins with ("error" && return) or tWithParameter is not tText or sAsked is not 0 then
         TestDiagnostic tStatement & ":" && line 1 to 2 of tText & "," && line 1 to 2 of tWithParameter && sAsked
         put tStatement & return after tWrong
      end if
   end repeat
   delete stack "AfterAnError"
   TestAssert "after a mistake, any other name leaves the error", tWrong is empty
end TestOtherNames

-- With no mistake before it, the function is asked, once
on TestNamesWithoutAMistake
   local tNames
   _MakeStack
   put the short name of card afterErrorCard() of stack "AfterAnError" into tNames
   put "," & the short name of group afterErrorGroup() of card "first" of stack "AfterAnError" after tNames
   put "," & field afterErrorField() of card "first" of stack "AfterAnError" after tNames
   TestAssert "functions give the names of objects", tNames is "second,both,text of one"
   TestAssert "each of them has run once", sAsked is 3
   delete stack "AfterAnError"
end TestNamesWithoutAMistake

-- A property that a getProp handler gives leaves the error too
getProp cAfterErrorCard
   return "second"
end cAfterErrorCard

on TestNameFromAProperty
   local tError
   _MakeStack
   try
      set the name of card (the cAfterErrorCard of me) of stack "NoSuch" to "other"
   catch tError
   end try
   TestAssert "a getProp handler does not take the error away", tError is not empty
   TestAssert "the card has its name", there is a card "second" of stack "AfterAnError"
   delete stack "AfterAnError"
end TestNameFromAProperty

-- The key of one line ends with an error, and the key of the next one takes it away
function afterErrorKey
   add 1 to sAsked
   if sAsked is 2 then
      throw "from the key"
   end if
   return sAsked
end afterErrorKey

on TestKeysOfSort
   local tText, tError
   put "c" & return & "b" & return & "a" & return & "d" into tText
   put 0 into sAsked
   try
      sort lines of tText descending numeric by afterErrorKey()
   catch tError
   end try
   TestAssert "an error in one key is lost", tError is empty
   TestAssert "and the lines are sorted by the other ones", tText is "d" & return & "a" & return & "c" & return & "b"
end TestKeysOfSort

-- Objects without a text, and a url whose getURL handler ends with an error
on getURL pURL
   if pURL begins with "aftererror:" then
      throw "from getURL"
   end if
   pass getURL
end getURL

on putURL pData, pURL
   if pURL begins with "aftererror:" then
      put pData into sAsked
      exit putURL
   end if
   pass putURL
end putURL

on TestNumbersOfLines
   local tError
   _MakeStack
   create graphic "drawing"
   try
      delete line 1 of graphic "drawing"
   catch tError
   end try
   TestAssert "delete line 1 of an object without text is an error", tError is not empty
   put empty into tError
   try
      delete line afterErrorNumber() of graphic "drawing"
   catch tError
   end try
   TestAssert "with a function for the number it does nothing", tError is empty
   delete stack "AfterAnError"
   
   put empty into tError
   try
      put "new" into line 1 of url "aftererror:one"
   catch tError
   end try
   TestAssert "line 1 of a url gives the error of getURL", tError is "from getURL"
   put empty into tError
   try
      put "new" into line afterErrorNumber() of url "aftererror:one"
   catch tError
   end try
   TestAssert "with a function for the number there is none", tError is empty
   -- (What another url gave last can be behind it)
   TestAssert "and the url gets a text with that line", line 1 of sAsked is "new"
end TestNumbersOfLines
