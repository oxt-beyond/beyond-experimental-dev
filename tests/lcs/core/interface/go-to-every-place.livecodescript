script "CoreInterfaceGoToEveryPlace"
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

-- The places that "go" can name: cards by number, name, id, place and mark, of a stack, a
-- substack or a background; a stack by its altID; the cards that were seen before; a
-- window; and what it answers when there is no such place. On a screen, each way in which
-- it opens a stack too.

local sSeen

on TestTeardown
   local tStack
   repeat for each item tStack in "Places Sub,Places,Places Other,help"
      if there is a stack tStack then delete stack tStack
   end repeat
end TestTeardown

-- A stack with the cards c1 to c4, of which c3 is marked, and a group "Bg" on c2 and c4
private command _Start
   local tCard
   lock messages
   set the lockRecent to true
   create invisible stack "Places"
   set the defaultStack to "Places"
   set the name of this card to "c1"
   repeat with tCard = 2 to 4
      create card "c" & tCard
   end repeat
   set the mark of card "c3" to true
   create button "b"
   group button "b"
   set the name of the last group to "Bg"
   set the backgroundBehavior of group "Bg" to true
   create invisible stack "Places Sub"
   set the mainStack of stack "Places Sub" to "Places"
   set the name of card 1 of stack "Places Sub" to "s1"
   set the defaultStack to "Places Sub"
   create card "s2"
   set the defaultStack to "Places"
   place group "Bg" onto card "c2"
   set the lockRecent to false
   go card 1
end _Start

-- Where pGo leads, from the first card of the stack: "stack/card", and the result or the
-- error's first number behind it if there is one
private function _Where pGo
   local tError, tResult, tPlace
   set the defaultStack to "Places"
   go card 1 of stack "Places"
   try
      do pGo
      put the result into tResult
   catch tError
   end try
   put the short name of this stack & "/" & the short name of this card into tPlace
   if tResult is not empty then put " (" & tResult & ")" after tPlace
   if tError is not empty then put " error" after tPlace
   set the visible of stack "Places Sub" to false
   return tPlace
end _Where

on TestCards
   local tCase
   _Start
   set the itemDelimiter to ":"
   repeat for each line tCase in _Cards()
      TestAssertIs item 1 of tCase, _Where(item 1 of tCase), item 2 of tCase
   end repeat
end TestCards

private function _Cards
   return "go card 2:Places/c2" & return & "go to card 2:Places/c2" & return & "go to the card 2:Places/c2" & return \
         & "go next:Places/c2" & return & "go next card:Places/c2" & return & "go prev:Places/c4" & return \
         & "go last:Places/c4" & return & "go first:Places/c1" & return & "go third card:Places/c3" & return \
         & "go middle card:Places/c3" & return & "go this card:Places/c1" & return & "go to this stack:Places/c1" & return \
         & "go next marked card:Places/c3" & return & "go last marked card:Places/c3" & return \
         & "go marked card 1:Places/c3" & return & "go first card of background 1:Places/c2" & return \
         & "go last card of background " & quote & "Bg" & quote & ":Places/c4" & return \
         & "go card id (the id of card 4):Places/c4" & return & "go " & quote & "card 2" & quote & ":Places/c2" & return \
         & "go " & quote & "card id 1003" & quote & ":Places/c2" & return \
         & "go to card 2 of card 3:Places/c3" & return \
         & "go to card 9:Places/c1 (No such a card)" & return & "go card " & quote & "none" & quote & ":Places/c1 (No such a card)" & return \
         & "go to card id 77:Places/c1 (No such a card)"
end _Cards

on TestStacks
   local tCase, tQuoted
   _Start
   set the altID of stack "Places Sub" to 4711
   set the altID of stack "Places" to 4712
   set the itemDelimiter to ":"
   repeat for each line tCase in _Stacks()
      put item 1 of tCase into tQuoted
      replace "'" with quote in tQuoted
      TestAssertIs item 1 of tCase, _Where(tQuoted), item 2 of tCase
   end repeat
   create invisible stack "help"
   set the name of card 1 of stack "help" to "h1"
   TestAssertIs "go help", _Where("go help"), "help/h1"
end TestStacks

private function _Stacks
   return "go stack 'Places Sub':Places Sub/s2" & return & "go 'Places Sub':Places Sub/s2" & return \
         & "go to the stack 'Places Sub':Places Sub/s2" & return \
         & "go to stack 'Places Sub' of stack 'Places':Places Sub/s2" & return \
         & "go to card 1 of stack 'Places Sub' of stack 'Places':Places Sub/s1" & return \
         & "go card 2 of stack id 4711:Places Sub/s2" & return \
         & "go stack id 4711 of stack 'Places':Places Sub/s2" & return \
         & "go card 2 of stack id 4712:Places/c2" & return \
         & "go to stack 'none' of stack 'Places':Places/c1 (No such card)" & return \
         & "go to stack id 77 of stack 'Places':Places/c1 (No such card)" & return \
         & "go to stack id 77:Places/c1 (No such card)" & return \
         & "go invisible stack 'Places Sub':Places Sub/s2"
end _Stacks

-- The cards that were seen before
on TestWhereItWas
   local tCase
   _Start
   set the itemDelimiter to ":"
   repeat for each line tCase in _Before()
      TestAssertIs item 1 of tCase, _WhereAfterThree(item 1 of tCase), item 2 of tCase
   end repeat
end TestWhereItWas

-- Each of them from the third of three cards
private function _WhereAfterThree pGo
   local tCard
   repeat with tCard = 1 to 3
      go card tCard of stack "Places"
   end repeat
   do pGo
   return the short name of this card
end _WhereAfterThree

private function _Before
   return "go back:c2" & return & "go back 2:c1" & return & "go back 2; go forth:c2" & return & "go back 2; go forth 2:c3" & return \
         & "go recent card:c2" & return & "go recent:c2"
end _Before

on TestTheFirstAndTheLast
   local tGo, tFirst
   -- (from a list of cards that nothing was added to in its middle)
   _Start
   go card 2
   go card 3
   go back 2
   TestAssertIs "two back", the short name of this card, "c1"
   go finish
   TestAssertIs "and to the last one that was seen", the short name of this card, "c3"
   -- (the first one of all: a card of the stack that began the test, or of
   -- this one where the engine has been to no card before)
   go card 2 of stack "Places"
   put the last line of the recentCards into tFirst
   repeat for each item tGo in "go start,go start card"
      go card 2 of stack "Places"
      do tGo
      TestAssertIs tGo, the long id of this card, tFirst
   end repeat
end TestTheFirstAndTheLast

-- What is no place at all
on TestNoPlace
   local tCase, tQuoted
   _Start
   repeat for each line tCase in _Wrong()
      put tCase into tQuoted
      replace "'" with quote in tQuoted
      TestAssertIs tCase, _Where(tQuoted), "Places/c1 error"
   end repeat
end TestNoPlace

private function _Wrong
   return "go" & return & "go of" & return & "go card 2 of" & return & "go marked" & return \
         & "go to field 2" & return & "go word 2" & return & "go to stack 'Places Sub' of card 3" & return \
         & "go card 3 as" & return & "go card 3 as cheese" & return & "go card 3 as 99" & return \
         & "go back in widget 'x'" & return & "go back in 5" & return \
         & "go card 2 in window 'nowhere'" & return & "go to first card of next stack" & return \
         & "go to card (1 / 0)" & return & "go to stack (1 / 0)" & return & "go to background (1 / 0)" & return \
         & "go to stack id (1 / 0)" & return & "go to stack (1 / 0) of stack 'Places'" & return \
         & "go to stack id (1 / 0) of stack 'Places'" & return & "go card 1 in window (1 / 0)" & return & "go back (1 / 0)"
end _Wrong

-- How a stack is shown by a word or a number for it, and that it is closed again. Some
-- wait until it is closed, so a message looks at it and closes it.
on TestAsWhat
   local tCase
   -- (a phone has one window for all of them)
   TestSkipIfNot "ui"
   TestSkipIfNot "desktop"
   _Start
   -- (a sheet belongs to a stack that is open)
   go visible stack "Places"
   unlock messages
   set the itemDelimiter to ":"
   repeat for each item tCase in "topLevel=1:modeless=3:palette=4:modal=5:sheet=6:2=2:3=3:4=4:5=5:6=6"
      set the itemDelimiter to "="
      create invisible stack "Places Other"
      put empty into sSeen
      send "_Look" to me in 50 milliseconds
      do "go stack" && quote & "Places Other" & quote && "as" && item 1 of tCase
      repeat 60
         if sSeen is not empty then exit repeat
         wait 50 milliseconds with messages
      end repeat
      TestAssertIs "as" && item 1 of tCase, sSeen, item 2 of tCase
      if there is a stack "Places Other" then delete stack "Places Other"
      set the itemDelimiter to ":"
   end repeat
end TestAsWhat

on _Look
   put the mode of stack "Places Other" into sSeen
   close stack "Places Other"
end _Look

-- In the window of another stack
on TestInTheWindow
   local tCase, tQuoted
   TestSkipIfNot "ui"
   TestSkipIfNot "desktop"
   _Start
   repeat for each line tCase in _Windows()
      set the defaultStack to "Places"
      go stack "Places"
      create invisible stack "Places Other"
      set the name of card 1 of stack "Places Other" to "o1"
      set the defaultStack to "Places"
      put tCase into tQuoted
      replace "'" with quote in tQuoted
      do tQuoted
      TestAssertIs tCase, the short name of this stack, "Places Other"
      if "new" is not in tCase then TestAssertIs tCase & ", whose own stack is closed", the mode of stack "Places", 0
      delete stack "Places Other"
   end repeat
end TestInTheWindow

private function _Windows
   return "go to stack 'Places Other' in a new window" & return & "go to stack 'Places Other' in a new window without dialog" & return \
         & "go to stack 'Places Other' in the stack of this stack" & return \
         & "go to stack 'Places Other' in stack 'Places'" & return & "go to stack 'Places Other' in window 'Places'" & return \
         & "go to stack 'Places Other' in window the windowId of stack 'Places'"
end _Windows
