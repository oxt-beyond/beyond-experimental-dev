script "TestTextsOfCards"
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

-- A field of a background that has a text of its own on each card, when the stack goes
-- from card to card. Both cards are open for a moment then, and a handler may go on to a
-- third one in it, or make or delete one.
--
-- The stack "Texts" has the cards "one" to "three", with "1" to "3" in the field "text" of
-- the background, and a field "other" on card "one".

global gDone

on TestTeardown
   lock messages
   if there is a stack "Texts" then delete stack "Texts"
   unlock messages
   delete global gDone
end TestTeardown

private command _MakeStack
   lock messages
   if there is a stack "Texts" then delete stack "Texts"
   create invisible stack "Texts"
   set the defaultStack to "Texts"
   set the name of this card to "one"
   create field "other"
   create group "ground"
   create field "text" in group "ground"
   set the sharedText of field "text" to false
   set the backgroundBehavior of group "ground" to true
   put 1 into field "text"
   create card "two"
   put 2 into field "text"
   create card "three"
   put 3 into field "text"
   go card "one"
   unlock messages
   put false into gDone
end _MakeStack

-- The text on each card, and what the field shows, which is where the typed "!" comes
private function _Texts
   local tOut, tCard
   select after text of field "text" of this card of stack "Texts"
   type "!"
   repeat with tCard = 1 to the number of cards of stack "Texts"
      put the short name of card tCard of stack "Texts" & ":" & field "text" of card tCard of stack "Texts" & \
            comma after tOut
   end repeat
   return the short name of this card of stack "Texts" && "of" && char 1 to -2 of tOut
end _Texts

-- pStatement is done while the stack goes from card "one" to card "two", by a handler that the
-- other field has for the time when it loses the focus. pTexts is what is there then, and
-- pLater what is there when the stack has gone to the first card and the last one
private command _Test pStatement, pTexts, pLater
   _MakeStack
   set the script of field "other" of card "one" of stack "Texts" to \
         "global gDone" & return & \
         "on exitField" & return & \
         "   if gDone then exit exitField" & return & \
         "   put true into gDone" & return & \
         "   " & replaceText(replaceText(pStatement, "'", quote), "; ", return) & return & \
         "end exitField"
   focus on field "other" of card "one" of stack "Texts"
   go card "two" of stack "Texts"
   TestAssert pStatement & ": the handler has run", gDone
   TestAssertIs pStatement & ": the texts", _Texts(), pTexts
   go first card of stack "Texts"
   go last card of stack "Texts"
   TestAssertIs pStatement & ": and later", _Texts(), pLater
end _Test

on TestAHandlerGoesOn
   _Test "go card 'three'", "three of one:1,two:2,three:3!", "three of one:1,two:2,three:3!!"
   _Test "go card 'one'", "one of one:1!,two:2,three:3", "three of one:1!,two:2,three:3!"
   _Test "go card 'two'", "two of one:1,two:2!,three:3", "three of one:1,two:2!,three:3!"
   _Test "go card 'three'; go card 'one'; go card 'three'", "three of one:1,two:2,three:3!", \
         "three of one:1,two:2,three:3!!"
end TestAHandlerGoesOn

on TestAHandlerMakesOrDeletesACard
   _Test "create card 'new'", "new of one:1,two:2,new:!,three:3", "three of one:1,two:2,new:!,three:3!"
   _Test "clone card 'one'", "one of one:1,two:2,one:1!,three:3", "three of one:1,two:2,one:1!,three:3!"
   _Test "clone card 'two'", "two of one:1,two:2,two:2!,three:3", "three of one:1,two:2,two:2!,three:3!"
   _Test "delete card 'two'", "three of one:1,three:3!", "three of one:1,three:3!!"
   _Test "delete card 'three'", "two of one:1,two:2!", "two of one:1,two:2!!"
end TestAHandlerMakesOrDeletesACard

on TestAHandlerChangesTheTexts
   _Test "put 'new' into field 'text' of card 'one'", "two of one:new,two:2!,three:3", "three of one:new,two:2!,three:3!"
   _Test "put 'new' into field 'text' of card 'two'", "two of one:1,two:new!,three:3", "three of one:1,two:new!,three:3!"
   _Test "put 'new' after field 'text' of card 'one'", "two of one:1new,two:2!,three:3", \
         "three of one:1new,two:2!,three:3!"
   _Test "set the sharedText of field 'text' of card 'two' to true", "two of one:2!,two:2!,three:2!", \
         "three of one:2!!,two:2!!,three:2!!"
   _Test "remove background 'ground' from card 'one'; place background 'ground' onto card 'one'", \
         "two of one:1,two:2!,three:3", "three of one:1,two:2!,three:3!"
end TestAHandlerChangesTheTexts

-- A card gets another id in the middle. (A text that stays open then keeps the font that it had)
on TestAHandlerChangesTheIdOfACard
   local tCard, tShown, tWidth
   repeat for each item tCard in "one,two,three"
      _Test "set the id of card '" & tCard & "' to the short id of stack 'Texts' + 10", "two of one:1,two:2!,three:3", \
            "three of one:1,two:2!,three:3!"
      set the textSize of field "text" of this card of stack "Texts" to 40
      repeat for each item tShown in "one,two,three"
         go card tShown of stack "Texts"
         put the formattedWidth of field "text" of this card of stack "Texts" into tWidth
         put field "text" of this card of stack "Texts" into field "text" of this card of stack "Texts"
         TestAssertIs "card" && tCard && "got another id: the text of card" && tShown && "is as large as a new one", \
               tWidth, the formattedWidth of field "text" of this card of stack "Texts"
      end repeat
   end repeat
end TestAHandlerChangesTheIdOfACard

-- A new card that a handler leaves at once: its text went into the field that the other card
-- shows, and what was typed there into the new card's
on TestANewCardIsLeftAtOnce
   _MakeStack
   set the script of stack "Texts" to "on openCard" & return & \
         "if the number of cards > 3 then go card" && quote & "one" & quote & return & "end openCard"
   lock messages
   go card "three" of stack "Texts"
   unlock messages
   clone card "three" of stack "Texts"
   TestAssertIs "the clone of a card is left", _Texts(), "one of one:1!,two:2,three:3,three:3"
   create card
   TestAssertIs "an empty card is left", line 1 of _Texts() contains "one of one:1!!,", true
end TestANewCardIsLeftAtOnce

-- Each time a card is left it makes a copy of itself. This ended the engine
on TestACardIsClonedWhenItIsLeft
   local tCount, tCard, tTexts, tWrong
   _MakeStack
   set the script of stack "Texts" to "on focusOut" & return & \
         "if the number of cards of stack" && quote & "Texts" & quote && "< 40 then clone card" && quote & "three" & \
         quote && "of stack" && quote & "Texts" & quote & return & "end focusOut"
   set the lockText of field "text" of card "three" of stack "Texts" to true
   set the traversalOn of field "text" of card "three" of stack "Texts" to true
   repeat with tCount = 1 to 20
      go card (1 + tCount mod 3) of stack "Texts"
      focus on field "text" of this card of stack "Texts"
   end repeat
   repeat with tCard = 1 to the number of cards of stack "Texts"
      put field "text" of card tCard of stack "Texts" into tTexts
      if tTexts is not (offset(the short name of card tCard of stack "Texts", "one,two,three") + 3) div 4 then
         put tCard && tTexts & return after tWrong
      end if
   end repeat
   TestAssertIs "each card has its text", tWrong, empty
end TestACardIsClonedWhenItIsLeft
