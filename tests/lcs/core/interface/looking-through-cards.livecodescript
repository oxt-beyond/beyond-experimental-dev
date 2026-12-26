script "CoreInterfaceLookingThroughCards"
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

-- "sort cards by", "mark cards where", "mark cards by finding" and "find" look at
-- one card of a stack after the other, as if the stack was at it. What they look
-- for can come from a function, and that can do anything: delete the card that is
-- looked at, or the one that the stack is at, or the stack, make a card, or go to
-- another one. The engine ended then or went on for ever, or the stack lost
-- cards, as it does in LiveCode. Now every card that is still there gets its turn,
-- the stack keeps all of its cards, and is at its own card again at the end.
--
-- The stack "test" has the cards "a" to "e". Each has a field "f" of its own with
-- the text "some a" (or "some b" ...), and all have the field "in shared" with
-- text of its own on each card. The function does() gives what it is given, and
-- does sDo when it is asked at the card sWhen.

local sWhen, sDo, sMessages, sTurns

function does pValue
   local tDo
   put the short name of this card & space after sTurns
   if the short name of this card is sWhen then
      put sDo into tDo
      put empty into sWhen
      do tDo
   end if
   return pValue
end does

on TestTeardown
   put empty into sWhen
   put empty into sTurns
   lock messages
   if there is a stack "test" then
      set the defaultStack to "test"
      stop editing group
      delete stack "test"
   end if
   if there is a stack "other" then delete stack "other"
   unlock messages
end TestTeardown

on said pMessage
   put pMessage & space after sMessages
end said

private command _MakeStack pCard
   local tName
   TestTeardown
   lock messages
   create invisible stack "test"
   set the defaultStack to "test"
   set the name of card 1 of stack "test" to "a"
   create field "in shared"
   select empty
   group field "in shared" of card 1 of stack "test"
   set the name of the long owner of field "in shared" of card 1 of stack "test" to "shared"
   set the backgroundBehavior of group "shared" of card 1 of stack "test" to true
   set the sharedText of field "in shared" of card 1 of stack "test" to false
   repeat for each item tName in "b,c,d,e"
      create card tName
   end repeat
   repeat for each item tName in "a,b,c,d,e"
      go card tName of stack "test"
      set the text of field "in shared" of card tName of stack "test" to "shared" && tName
      create field "f" in card tName of stack "test"
      set the text of field "f" of card tName of stack "test" to "some" && tName
   end repeat
   go card pCard of stack "test"
   unlock messages
   put empty into sTurns
end _MakeStack

-- The names of the cards, and which one the stack is at
private function _Cards
   local tCards
   repeat with i = 1 to the number of cards of stack "test"
      put the short name of card i of stack "test" after tCards
   end repeat
   return tCards && the short name of this card of stack "test"
end _Cards

-- The cards that are open: only the text of an open card has a place in the window
private function _Open
   local tOpen
   repeat with i = 1 to the number of cards of stack "test"
      if there is a field "f" of card i of stack "test" \
            and the formattedRect of char 1 of field "f" of card i of stack "test" is not "0,0,0,0" then \
            put the short name of card i of stack "test" after tOpen
   end repeat
   return tOpen
end _Open

private function _Marked
   local tMarked
   repeat with i = 1 to the number of cards of stack "test"
      if the mark of card i of stack "test" then put the short name of card i of stack "test" after tMarked
   end repeat
   return tMarked
end _Marked

private function _Without pCards, pCard
   replace pCard with empty in pCards
   return pCards
end _Without

on _Do pCommand
   set the defaultStack to "test"
   do pCommand
end _Do

private command _Try pCommand
   replace "'" with quote in pCommand
   TestAssertDoesNotThrow pCommand, "_Do", the long id of me, pCommand
end _Try

-- Each card is deleted at the turn of each card, and the stack is at each of them
on TestDeleteACard
   local tAt, tDeleted, tBad, tCards, tExpected
   repeat for each char tAt in "ac"
      repeat for each char tWhen in "abcde"
         repeat for each char tDeleted in "abcde"
            put _Without("abcde", tDeleted) into tCards

            _MakeStack tAt
            put tWhen into sWhen
            put "delete card" && quote & tDeleted & quote && "of stack" && quote & "test" & quote into sDo
            sort cards of stack "test" descending by does(the short name of this card)
            put _Without("edcba", tDeleted) && char 1 of _Without("edcba", tDeleted) into tExpected
            if _Cards() is not tExpected or _Open() is not char 1 of tExpected then \
                  put "sort:" && tAt && tWhen && tDeleted && _Cards() && _Open() & return after tBad

            _MakeStack tAt
            put tWhen into sWhen
            mark cards where does(true)
            if _Marked() is not tCards then put "mark:" && tAt && tWhen && tDeleted && _Marked() & return after tBad
            if tDeleted is not tAt and _Cards() is not tCards && tAt then \
                  put "mark:" && tAt && tWhen && tDeleted && _Cards() & return after tBad
            if _Open() is not the short name of this card of stack "test" then \
                  put "mark:" && tAt && tWhen && tDeleted && "open:" && _Open() & return after tBad

            _MakeStack tAt
            put tWhen into sWhen
            find "nothing" in field does("f")
            if the result is not "not found" or char 1 to 4 of _Cards() is not tCards then \
                  put "find:" && tAt && tWhen && tDeleted && _Cards() & return after tBad
            if tDeleted is not tAt and _Cards() is not tCards && tAt then \
                  put "find:" && tAt && tWhen && tDeleted && _Cards() & return after tBad
            if _Open() is not the short name of this card of stack "test" then \
                  put "find:" && tAt && tWhen && tDeleted && "open:" && _Open() & return after tBad

            _MakeStack tAt
            put tWhen into sWhen
            mark cards by finding "some" in field does("f")
            if _Marked() is not _Without(tCards, tWhen) and _Marked() is not tCards then \
                  put "mark by finding:" && tAt && tWhen && tDeleted && _Marked() & return after tBad
            if _Open() is not the short name of this card of stack "test" then \
                  put "mark by finding:" && tAt && tWhen && tDeleted && "open:" && _Open() & return after tBad
         end repeat
      end repeat
   end repeat
   TestAssertIs "each card is deleted at the turn of each card", tBad, empty
end TestDeleteACard

on TestGoToAnotherCard
   -- One that the function goes to is not looked at twice, none is left out, and
   -- the stack is at its own card again. (sort goes to the first card.)
   _MakeStack "c"
   put "b" into sWhen
   put "go card 5 of stack" && quote & "test" & quote into sDo
   sort cards of stack "test" descending by does(the short name of this card)
   TestAssertIs "no card is lost when a sort goes to another card", _Cards(), "edcba e"
   TestAssertIs "each had its turn", sTurns, "c d e a b "
   TestAssertIs "and only the first one is open", _Open(), "e"

   _MakeStack "c"
   put "b" into sWhen
   mark cards where does(the number of this card) < 4
   TestAssertIs "the cards that are marked when the function goes to another one", _Marked(), "abc"
   TestAssertIs "each had its turn", sTurns, "a b c d e "
   TestAssertIs "and the stack is at its own card", _Cards(), "abcde c"
   TestAssertIs "which is the only open one", _Open(), "c"

   _MakeStack "c"
   put "c" into sWhen
   find "nothing" in field does("f")
   TestAssertIs "nothing is found", the result, "not found"
   TestAssertIs "each card was looked at", sTurns, "c d e a b "
   TestAssertIs "and the stack is at its own card", _Cards(), "abcde c"
   TestAssertIs "which is the only open one", _Open(), "c"

   _MakeStack "c"
   put "a" into sWhen
   find "some a" in field does("f")
   TestAssertIs "the field is looked for on the card that the function goes to", \
         the result && the foundText, "not found "

   _MakeStack "c"
   put "a" into sWhen
   find "some e" in field does("f")
   TestAssertIs "what is found", the result & the foundText, "some"
   TestAssertIs "the stack is where it is found", _Cards(), "abcde e"
   TestAssertIs "that card is the only open one", _Open(), "e"

   -- and back again
   _MakeStack "c"
   put "b" into sWhen
   put "go card 5 of stack" && quote & "test" & quote & return & \
         "go card" && quote & "b" & quote && "of stack" && quote & "test" & quote into sDo
   mark cards where does(true)
   TestAssertIs "all are marked when the function comes back", _Marked(), "abcde"
   TestAssertIs "each had its turn", sTurns, "a b c d e "
   TestAssertIs "the stack is at its own card", _Cards(), "abcde c"
   TestAssertIs "which is the only open one", _Open(), "c"

   -- to the card that the stack is at
   _MakeStack "c"
   put "a" into sWhen
   put "go card" && quote & "c" & quote && "of stack" && quote & "test" & quote into sDo
   mark cards where does(true)
   TestAssertIs "all are marked when the function goes to the open card", _Marked(), "abcde"
   TestAssertIs "that is still the one", _Cards(), "abcde c"
   TestAssertIs "and the only open one", _Open(), "c"
end TestGoToAnotherCard

on TestMessagesOfTheCards
   -- The messages are the ones that came before
   local tScript
   repeat for each word tMessage in "openCard closeCard preOpenCard"
      put "on" && tMessage & return & "send" && quote & "said" && tMessage & "-" & quote && \
            "& the short name of the target to" && the long id of me & return & "end" && \
            tMessage & return after tScript
   end repeat
   _MakeStack "a"
   set the script of stack "test" to tScript
   put empty into sMessages
   mark cards where does(true)
   TestAssertIs "there are none when nothing is changed", sMessages, empty

   put "c" into sWhen
   put "go card 5 of stack" && quote & "test" & quote into sDo
   mark cards where does(true)
   TestAssertIs "when the function goes to another card", sMessages, \
         "closeCard-c preOpenCard-e openCard-e "

   put empty into sMessages
   put "b" into sWhen
   put "go this card of stack" && quote & "test" & quote into sDo
   mark cards where does(true)
   TestAssertIs "going to the card that is looked at does nothing", sMessages, empty
   TestAssertIs "the stack is at its own card", _Cards(), "abcde a"
end TestMessagesOfTheCards

on TestMakeACard
   _MakeStack "a"
   put "b" into sWhen
   put "create card" && quote & "x" & quote & "" into sDo
   sort cards of stack "test" descending by does(the short name of this card)
   TestAssertIs "a card that is made during a sort is behind the others", _Cards(), "edcbax e"
   TestAssertIs "only the first one is open", _Open(), "e"

   _MakeStack "a"
   put "b" into sWhen
   mark cards where does(true)
   TestAssertIs "it does not get a turn of its own", _Marked() && sTurns, "abcde a b c d e "
   TestAssertIs "the stack is at its own card", the short name of this card of stack "test", "a"

   -- one for each
   local tCount
   _MakeStack "a"
   mark cards where _More()
   TestAssertIs "a card is made for each", the number of cards of stack "test", 10
end TestMakeACard

function _More
   create card
   return the number of cards of stack "test" < 40
end _More

on TestTheStackGoes
   _MakeStack "a"
   create invisible stack "other"
   put "c" into sWhen
   put "delete stack" && quote & "test" & quote into sDo
   TestAssertThrow "a sort ends when its stack is deleted", "_Do", the long id of me, \
         "EE_SORT_CANTSORT", "sort cards of stack" && quote & "test" & quote && "by does(1)"
   TestAssertIs "the stack is gone", there is a stack "test", false

   _MakeStack "a"
   put "c" into sWhen
   _Try "mark cards where does(true)"
   TestAssertIs "mark ends when its stack is deleted", there is a stack "test", false

   _MakeStack "a"
   put "c" into sWhen
   find "some c" in field does("f")
   TestAssertIs "find finds nothing when its stack is deleted", the result, "not found"

   _MakeStack "a"
   put "c" into sWhen
   _Try "mark cards by finding 'some' in field does('f')"
   TestAssertIs "mark by finding ends when its stack is deleted", there is a stack "test", false

   -- the stack that was the default one before the sort
   _MakeStack "a"
   create invisible stack "other"
   set the defaultStack to "other"
   put "c" into sWhen
   put "delete stack" && quote & "other" & quote into sDo
   sort cards of stack "test" descending by does(the short name of this card)
   TestAssertIs "the stack is sorted when the default stack is deleted", _Cards(), "edcba e"
   TestAssert "there is a default stack", there is a stack (the short name of this stack)

   -- a stack that is closed, and one that is opened
   _MakeStack "c"
   put "b" into sWhen
   put "close stack" && quote & "test" & quote into sDo
   mark cards where does(true)
   TestAssertIs "all are marked when the stack is closed", _Marked() && _Cards(), "abcde abcde c"
   TestAssertIs "none is open then", _Open(), empty
   put "b" into sWhen
   put "go invisible stack" && quote & "test" & quote into sDo
   set the defaultStack to "test"
   unmark all cards
   mark cards where does(true)
   TestAssertIs "all are marked when the stack is opened", _Marked() && _Cards(), "abcde abcde c"
   TestAssertIs "its own card is open then", _Open(), "c"
end TestTheStackGoes

on TestEditAGroup
   _MakeStack "b"
   put "c" into sWhen
   put "start editing group" && quote & "shared" & quote && "of card 1 of stack" && \
         quote & "test" & quote into sDo
   sort cards of stack "test" descending by does(the short name of this card)
   TestAssertIs "the cards are sorted when a group begins to be edited", _Cards(), "edcba e"

   _MakeStack "b"
   put "c" into sWhen
   mark cards where does(true)
   set the defaultStack to "test"
   stop editing group
   TestAssertIs "they are marked when a group begins to be edited", _Marked(), "abcde"
   TestAssertIs "and the stack has them all again", char 1 to 5 of _Cards(), "abcde"
   TestAssertIs "with one of them open", the number of chars of _Open(), 1
end TestEditAGroup

on TestOneInTheOther
   _MakeStack "b"
   put "c" into sWhen
   put "sort cards of stack" && quote & "test" & quote && "by the number of this card" into sDo
   sort cards of stack "test" descending by does(the short name of this card)
   TestAssertIs "a sort in a sort", _Cards(), "edcba e"
   TestAssertIs "one card is open", _Open(), "e"

   _MakeStack "b"
   put "c" into sWhen
   put "unmark cards where the number of this card is 4" into sDo
   mark cards where does(true)
   TestAssertIs "a card gets its mark after the inner one", _Marked(), "abcde"
   TestAssertIs "the stack is at its own card", _Cards(), "abcde b"
   TestAssertIs "which is open", _Open(), "b"

   _MakeStack "b"
   put "e" into sWhen
   mark cards where does(true)
   TestAssertIs "and has none when it had its turn before", _Marked(), "abce"

   _MakeStack "b"
   put "c" into sWhen
   put "find" && quote & "some d" & quote && "in field" && quote & "f" & quote into sDo
   mark cards where does(true)
   TestAssertIs "all are marked when the function finds something", _Marked(), "abcde"
   TestAssertIs "each had its turn", sTurns, "a b c d e "
   TestAssertIs "the stack is at its own card", _Cards(), "abcde b"
   TestAssertIs "which is open", _Open(), "b"
end TestOneInTheOther
