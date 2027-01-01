script "CoreExecutionDeletionInMessages"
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

-- A handler may delete the object that a message is about, or others, while the
-- engine is in the middle of opening, closing, making or deleting something. The
-- engine ended in most of these cases before.
--
-- The stack "test" has the cards "one" to "four", the background "shared" on the
-- first three, and on card "one" a group "own" and a button "b".

global gPassedTo

-- A setting that is not the stack's
local sSelectGrouped

on TestSetup
   put the selectGroupedControls into sSelectGrouped
end TestSetup

on TestTeardown
   set the selectGroupedControls to sSelectGrouped
   lock messages
   if there is a stack "back" then delete stack "back"
   if there is a stack "test" then delete stack "test"
   if there is a stack "other" then delete stack "other"
   unlock messages
end TestTeardown

private command _MakeStack
   local tName, tMessage, tScript
   lock messages
   if there is a stack "test" then delete stack "test"
   create invisible stack "test"
   set the defaultStack to "test"
   set the name of card 1 of stack "test" to "one"
   repeat for each item tName in "shared,own"
      create button ("in" && tName) in card "one" of stack "test"
      select empty
      group button ("in" && tName) of card "one" of stack "test"
      set the name of the long owner of button ("in" && tName) of card "one" of stack "test" to tName
      if tName is "shared" then
         set the backgroundBehavior of group "shared" of card "one" of stack "test" to true
         create card "two"
         create card "three"
         create card "four"
         remove group "shared" from card "four" of stack "test"
         go card "one" of stack "test"
      end if
   end repeat
   create button "b" in card "one" of stack "test"

   -- (The messages about a group are sent only if its own script has a handler)
   repeat for each item tMessage in "preOpenControl,openControl,closeControl"
      put "on" && tMessage & "|pass" && tMessage & "|end" && tMessage & "|" after tScript
   end repeat
   set the script of group "own" of card "one" of stack "test" to _Script(tScript)
   unlock messages
end _MakeStack

-- The cards with their groups, and the one that the stack is at
private function _State
   local tState, tCard, tGroup
   if there is not a stack "test" then return "no stack"
   repeat with tCard = 1 to the number of cards of stack "test"
      put _Name(the short name of card tCard of stack "test") after tState
      repeat with tGroup = 1 to the number of groups of card tCard of stack "test"
         put "+" & _Name(the short name of group tGroup of card tCard of stack "test") after tState
      end repeat
      put space after tState
   end repeat
   return tState & "at" && _Name(the short name of this card of stack "test")
end _State

-- What is new has no name
private function _Name pName
   if pName begins with "card id" or pName begins with "group id" then return "new"
   return pName
end _Name

-- Goes to each card, and closes and opens the stack. What is damaged shows here
private command _UseTheStack
   local tCard
   if there is not a stack "test" then exit _UseTheStack
   lock messages
   repeat with tCard = 1 to the number of cards of stack "test"
      go card tCard of stack "test"
   end repeat
   close stack "test"
   go invisible stack "test"
   unlock messages
end _UseTheStack

-- In a script here a bar ends a line, ' is a quotation mark, and WAIT is a line
-- that waits, or nothing: what is deleted leaves the memory then
private function _Script pText, pWaits
   replace "|" with return in pText
   replace "'" with quote in pText
   if pWaits then
      replace "WAIT" with "wait 0 with messages" in pText
   else
      replace "WAIT" with empty in pText
   end if
   return pText
end _Script

-- Makes the stack, gives pObject the script, does pAction, and says what is left.
-- pObject is "back" for a back script
private command _Check pDescription, pObject, pScript, pAction, pExpected
   local tWaits, tObject
   repeat for each item tWaits in "false,true"
      if tWaits then put " (with a wait)" after pDescription
      _MakeStack
      if pObject is "back" then
         lock messages
         if there is a stack "back" then delete stack "back"
         create invisible stack "back"
         unlock messages
         put "stack " & quote & "back" & quote into tObject
      else
         put _Script(pObject) into tObject
      end if
      do "set the script of" && tObject && "to _Script(pScript, tWaits)"
      if the result is not empty then throw "the script of" && pDescription & ":" && the result
      if pObject is "back" then insert the script of stack "back" into back
      set the defaultStack to "test"

      do _Script(pAction)
      TestAssertIs pDescription, _State(), pExpected
      if pObject is "back" then remove the script of stack "back" from back
      wait 0 with messages
      _UseTheStack
      TestAssertIs pDescription & ", used", word 1 to -3 of _State(), word 1 to -3 of pExpected
   end repeat
end _Check

-- A group that is on several cards goes from all of them, whichever card is its
-- first and whichever the stack is at
on TestDeleteAGroupOfSeveralCards
   _Check "of the card that it was made on", "stack 'test'", "", \
         "delete group 'shared' of card 'one' of stack 'test'", \
         "one+own two three four at one"
   _Check "of another card", "stack 'test'", "", \
         "delete group 'shared' of card 'three' of stack 'test'", \
         "one+own two three four at one"
   _Check "after it was placed on one more", "stack 'test'", "", \
         "place group 'shared' of stack 'test' onto card 'four' of stack 'test'|" & \
         "delete group 'shared' of card 'one' of stack 'test'", \
         "one+own two three four at one"
end TestDeleteAGroupOfSeveralCards

on TestACardDeletesItselfWhenItOpens
   local tMessage
   repeat for each item tMessage in "preOpenCard,openCard"
      _Check tMessage, "stack 'test'", \
            "on" && tMessage & "|if the short name of this card is 'two' then delete this card|WAIT|end" && tMessage, \
            "go card 'two' of stack 'test'", \
            "one+own+shared three+shared four at three"
   end repeat
end TestACardDeletesItselfWhenItOpens

-- A stack always has a card: an empty one takes the place of the last
on TestEachCardDeletesItselfWhenItOpens
   _Check "openCard", "stack 'test'", \
         "on openCard|if the number of cards of me > 1 then delete this card|WAIT|end openCard", \
         "go card 'two' of stack 'test'", "new at new"
end TestEachCardDeletesItselfWhenItOpens

on TestACardDeletesItselfWhenItCloses
   _Check "this card", "stack 'test'", \
         "on closeCard|if the short name of the target is 'one' then delete this card|WAIT|end closeCard", \
         "go card 'two' of stack 'test'", \
         "two+shared three+shared four at two"
   _Check "the target", "stack 'test'", \
         "on closeCard|if the short name of the target is 'one' then|lock messages|delete the target|unlock messages|end if|WAIT|end closeCard", \
         "go card 'two' of stack 'test'", \
         "two+shared three+shared four at two"
   _Check "in closeControl", "group 'shared' of card 'one' of stack 'test'", \
         "on closeControl|if the short name of this card is 'one' then delete card 'one' of stack 'test'|WAIT|end closeControl", \
         "go card 'four' of stack 'test'", \
         "two+shared three+shared four at two"
end TestACardDeletesItselfWhenItCloses

on TestDeleteTheNextCardWhenOneCloses
   _Check "closeCard", "stack 'test'", \
         "on closeCard|if there is a card 'two' then delete card 'two'|WAIT|end closeCard", \
         "go card 'two' of stack 'test'", \
         "one+own+shared three+shared four at one"
end TestDeleteTheNextCardWhenOneCloses

on TestDeleteAGroupWhenACardOpensOrCloses
   local tMessage
   repeat for each item tMessage in "closeCard,preOpenCard,openCard"
      _Check "the background, in" && tMessage, "stack 'test'", \
            "on" && tMessage & "|if there is a group 'shared' of card 'one' then delete group 'shared' of card 'one'|WAIT|end" && tMessage, \
            "go card 'two' of stack 'test'", \
            "one+own two three four at two"
   end repeat
   _Check "another group, in closeBackground", "stack 'test'", \
         "on closeBackground|if there is a group 'own' of card 'one' then delete group 'own' of card 'one'|WAIT|end closeBackground", \
         "go card 'four' of stack 'test'", \
         "one+shared two+shared three+shared four at four"
end TestDeleteAGroupWhenACardOpensOrCloses

-- After that the stack is closed, at the card that it was at if that is there
on TestDeleteCardsWhenTheStackCloses
   _Check "the card, in closeCard", "stack 'test'", \
         "on closeCard|if the short name of this card is 'one' then delete this card|WAIT|end closeCard", \
         "close stack 'test'", \
         "two+shared three+shared four at two"
   _Check "the card, in closeStack", "stack 'test'", \
         "on closeStack|if the short name of this card is 'one' then delete this card|WAIT|end closeStack", \
         "close stack 'test'", \
         "two+shared three+shared four at two"
   _Check "another card, in closeCard", "stack 'test'", \
         "on closeCard|if there is a card 'three' then delete card 'three'|WAIT|end closeCard", \
         "close stack 'test'", \
         "one+own+shared two+shared four at one"
   _Check "another card, in closeStack", "stack 'test'", \
         "on closeStack|if there is a card 'three' then delete card 'three'|WAIT|end closeStack", \
         "close stack 'test'", \
         "one+own+shared two+shared four at one"
   _Check "each card, in closeStack", "stack 'test'", \
         "on closeStack|repeat 6 times|delete card 1 of me|WAIT|end repeat|end closeStack", \
         "close stack 'test'", \
         "new at new"
end TestDeleteCardsWhenTheStackCloses

on TestDeleteTheCardWhenTheStackOpens
   local tMessage
   repeat for each item tMessage in "preOpenStack,openStack"
      _Check tMessage, "stack 'test'", \
            "on" && tMessage & "|if there is a card 'one' then delete card 'one'|WAIT|end" && tMessage, \
            "close stack 'test'|go stack 'test'", \
            "two+shared three+shared four at two"
   end repeat
end TestDeleteTheCardWhenTheStackOpens

-- What a delete... message is about, and more than that
-- What a handler deletes once more, while the engine is about to delete it, is gone
-- at once, and each message about it comes once. (They came again each time, to the
-- same handler: 300 times up to the recursionLimit, and in the web engine until the
-- page stopped.)
on TestDeleteTheSameAgain
   local tCard, tStack
   _CheckMessages "a button", "deleteButton", "button 'b' of card 'one' of stack 'test'", \
         "deleteButton b (gone) "
   _CheckMessages "a group, in its first message", "deleteGroup", "group 'own' of card 'one' of stack 'test'", \
         "deleteGroup own (deleteBackground own gone) "
   _CheckMessages "a group, in its second", "deleteBackground", "group 'own' of card 'one' of stack 'test'", \
         "deleteGroup own deleteBackground own (gone) "

   put "card 'one' of stack 'test'" into tCard
   _CheckMessages "a card, in closeControl", "closeControl", tCard, \
         "closeControl own (closeCard one deleteCard one gone) "
   _CheckMessages "a card, in closeCard", "closeCard", tCard, \
         "closeControl own closeCard one (deleteCard one gone) "
   _CheckMessages "a card, in deleteCard", "deleteCard", tCard, \
         "closeControl own closeCard one deleteCard one (gone) "

   put "stack 'test'" into tStack
   _CheckMessages "a stack, in closeControl", "closeControl", tStack, \
         "closeControl own (deleteStack one gone) "
   _CheckMessages "a stack, in closeCard", "closeCard", tStack, \
         "closeControl own closeCard one (deleteStack one gone) "
   _CheckMessages "a stack, in closeStack", "closeStack", tStack, \
         "closeControl own closeCard one closeStack one (deleteStack one gone) "
   _CheckMessages "a stack, in deleteStack", "deleteStack", tStack, \
         "closeControl own closeCard one closeStack one deleteStack one (gone) "
end TestDeleteTheSameAgain

-- Deletes pWhat, and deletes it once more in each pMessage about it. What comes in
-- between the two is in brackets
private command _CheckMessages pDescription, pMessage, pWhat, pExpected
   local tWaits, tMessage, tScript
   repeat for each item tWaits in "false,true"
      if tWaits then put " (with a wait)" after pDescription
      _MakeStack
      put "command Note pText|set the uNotes of stack 'back' to the uNotes of stack 'back' & pText|end Note|" into tScript
      repeat for each item tMessage in "closeControl,closeCard,closeStack,deleteButton,deleteGroup,deleteBackground,deleteCard,deleteStack"
         put "on" && tMessage & "|Note '" & tMessage && "' & the short name of the target & ' '|" after tScript
         if tMessage is pMessage then
            put "if there is a" && pWhat && "then|Note '('|delete" && pWhat & \
                  "|WAIT|if there is not a" && pWhat && "then Note 'gone'|Note ') '|end if|" after tScript
         end if
         put "pass" && tMessage & "|end" && tMessage & "|" after tScript
      end repeat
      lock messages
      if there is a stack "back" then delete stack "back"
      create invisible stack "back"
      unlock messages
      set the script of stack "back" to _Script(tScript, tWaits)
      if the result is not empty then throw "the script of" && pDescription & ":" && the result
      insert the script of stack "back" into back
      set the defaultStack to "test"

      do _Script("delete" && pWhat)
      remove the script of stack "back" from back
      TestAssertIs pDescription, the uNotes of stack "back", pExpected
      wait 0 with messages
      _UseTheStack
   end repeat
end _CheckMessages

on TestDeleteMoreInADeleteMessage
   _Check "the next card", "stack 'test'", \
         "on deleteCard|if there is a card 'two' then delete card 'two'|WAIT|end deleteCard", \
         "delete card 'one' of stack 'test'", \
         "three+shared four at three"
   _Check "the card of a group", "stack 'test'", \
         "on deleteGroup|if there is a card 'one' then delete card 'one'|WAIT|end deleteGroup", \
         "delete group 'own' of card 'one' of stack 'test'", \
         "two+shared three+shared four at two"
   _Check "the button itself", "stack 'test'", \
         "on deleteButton|if there is a button 'b' of card 'one' then delete button 'b' of card 'one'|WAIT|end deleteButton", \
         "delete button 'b' of card 'one' of stack 'test'", \
         "one+own+shared two+shared three+shared four at one"
   _Check "the group of a button", "stack 'test'", \
         "on deleteButton|if there is a group 'own' of card 'one' then delete group 'own' of card 'one'|WAIT|end deleteButton", \
         "delete button 'in own' of card 'one' of stack 'test'", \
         "one+shared two+shared three+shared four at one"
   _Check "a card of the stack", "back", \
         "on deleteStack|if there is a card 'one' of stack 'test' then delete card 'one' of stack 'test'|WAIT|end deleteStack", \
         "delete stack 'test'", "no stack"
end TestDeleteMoreInADeleteMessage

on TestDeleteWhatIsNew
   _Check "newCard", "stack 'test'", \
         "on newCard|delete this card|WAIT|end newCard", \
         "create card", \
         "one+own+shared two+shared three+shared four at two"
   _Check "openCard of a new card", "stack 'test'", \
         "on openCard|if the short name of this card begins with 'card id' then delete this card|WAIT|end openCard", \
         "create card", \
         "one+own+shared two+shared three+shared four at two"
   _Check "newCard of a copy", "stack 'test'", \
         "on newCard|delete this card|WAIT|end newCard", \
         "clone card 'one' of stack 'test'", \
         "one+own+shared two+shared three+shared four at two"
   _Check "newGroup", "stack 'test'", \
         "on newGroup|delete the target|WAIT|end newGroup", \
         "create group", \
         "one+own+shared two+shared three+shared four at one"
   _Check "newButton", "stack 'test'", \
         "on newButton|delete the target|WAIT|end newButton", \
         "create button 'new'", \
         "one+own+shared two+shared three+shared four at one"
   TestAssert "the button is gone", there is not a button "new" of card "one" of stack "test"
end TestDeleteWhatIsNew

on TestDeleteANewStack
   _Check "newStack", "back", \
         "on newStack|delete the target|WAIT|end newStack", \
         "create stack 'other'", \
         "one+own+shared two+shared three+shared four at one"
   TestAssert "made", there is not a stack "other"
   _Check "newStack of a script only stack", "back", \
         "on newStack|delete the target|WAIT|end newStack", \
         "create script only stack 'other'", \
         "one+own+shared two+shared three+shared four at one"
   TestAssert "made with a script only", there is not a stack "other"
   _Check "newStack of a copy", "back", \
         "on newStack|delete the target|WAIT|end newStack", \
         "clone stack 'test'", \
         "one+own+shared two+shared three+shared four at one"
   _Check "openStack", "back", \
         "on openStack|delete the owner of the target|WAIT|end openStack", \
         "create stack 'other'", \
         "one+own+shared two+shared three+shared four at one"
   TestAssert "opened", there is not a stack "other"
end TestDeleteANewStack

-- What is copied has these messages, too. A handler may delete the copy, what it is a
-- copy of, or the card that one of them is on. (While they were sent, the engine
-- had put the original onto the card of the copy: nothing could delete it then)
on TestDeleteWhatIsCopied
   constant kCopy = "copy button 'b' of card 'one' of stack 'test' to"
   _Check "newButton: the copy", "stack 'test'", \
         "on newButton|delete the target|WAIT|end newButton", \
         kCopy && "card 'two' of stack 'test'", \
         "one+own+shared two+shared three+shared four at one"
   TestAssert "the copy is gone", there is not a button "b" of card "two" of stack "test"
   TestAssert "the original is still there", there is a button "b" of card "one" of stack "test"

   _Check "newButton: the original", "stack 'test'", \
         "on newButton|delete button 'b' of card 'one'|WAIT|end newButton", \
         kCopy && "card 'two' of stack 'test'", \
         "one+own+shared two+shared three+shared four at one"
   TestAssert "the original is gone", there is not a button "b" of card "one" of stack "test"
   TestAssert "the copy is there", there is a button "b" of card "two" of stack "test"

   _Check "newButton: the original, when the copy goes into a group", "stack 'test'", \
         "on newButton|delete last button of card 'one'|WAIT|end newButton", \
         kCopy && "group 'own' of card 'one' of stack 'test'", \
         "one+own+shared two+shared three+shared four at one"
   TestAssertIs "one of the two is gone", the number of buttons of card "one" of stack "test", 3
   TestAssertIs "the copy is there", the short name of the owner of button "b" of card "one" of stack "test", "own"

   _Check "newButton: the card of the original", "stack 'test'", \
         "on newButton|delete card 'one'|WAIT|end newButton", \
         kCopy && "card 'two' of stack 'test'", \
         "two+shared three+shared four at two"
   TestAssert "the copy is on the other", there is a button "b" of card "two" of stack "test"

   _Check "newButton: the card of the copy", "stack 'test'", \
         "on newButton|delete card 'two'|WAIT|end newButton", \
         kCopy && "card 'two' of stack 'test'", \
         "one+own+shared three+shared four at one"

   -- (newBackground goes to the group, and then to the card that is open)
   _Check "newGroup, newBackground: the copy, and the card", "stack 'test'", \
         "on newGroup|delete the target|WAIT|end newGroup|on newBackground|delete the target|WAIT|end newBackground", \
         "copy group 'own' of card 'one' of stack 'test' to card 'two' of stack 'test'", \
         "two+shared three+shared four at two"
   _Check "newGroup, newBackground: a shared group", "stack 'test'", \
         "on newGroup|delete the target|WAIT|end newGroup|on newBackground|delete the target|WAIT|end newBackground", \
         "copy group 'shared' of card 'one' of stack 'test' to card 'four' of stack 'test'", \
         "two+shared three+shared four at two"
end TestDeleteWhatIsCopied

on TestWhereTheOriginalOfACopyIs
   _Check "newButton", "stack 'test'", \
         "on newButton|set the name of the target to the short name of the owner of button 'b' of card 'one' && 'and' && the short name of the owner of the target|end newButton", \
         "copy button 'b' of card 'one' of stack 'test' to card 'two' of stack 'test'", \
         "one+own+shared two+shared three+shared four at one"
   TestAssert "the original is on its own card, and the copy on the other", \
         there is a button "one and two" of card "two" of stack "test"
end TestWhereTheOriginalOfACopyIs

-- When one is gone before its turn, or what they were to go to, the others are not copied
on TestDeleteMoreOfWhatIsCopied
   local tCopy
   put "create button 'c' in card 'one'|put 'none' into tError|try|" & \
         "copy button 'b' of card 'one' and button 'c' of card 'one' to card 'two'|" & \
         "catch tError|end try|if tError is 'none' then throw 'no error'" into tCopy
   _Check "newButton: the one that is next", "stack 'test'", \
         "on newButton|if there is a button 'b' of card 'two' then delete button 'c' of card 'one'|WAIT|end newButton", \
         tCopy, "one+own+shared two+shared three+shared four at one"
   TestAssert "the first was copied", there is a button "b" of card "two" of stack "test"
   TestAssert "the second was not", there is not a button "c" of card "two" of stack "test"
   _Check "newButton: the card", "stack 'test'", \
         "on newButton|if there is a button 'b' of card 'two' then delete card 'two'|WAIT|end newButton", \
         tCopy, "one+own+shared three+shared four at one"
   TestAssertIs "none went to another card", the number of buttons of card "one" of stack "test", 4
end TestDeleteMoreOfWhatIsCopied

on TestDeleteWhatIsCloned
   _Check "newGroup: the card", "stack 'test'", \
         "on newGroup|delete the owner of the target|WAIT|end newGroup", \
         "clone group 'own' of card 'one' of stack 'test'", \
         "two+shared three+shared four at two"
   _Check "newGroup, newBackground: the clone, and the card", "stack 'test'", \
         "on newGroup|delete the target|WAIT|end newGroup|on newBackground|delete the target|WAIT|end newBackground", \
         "clone group 'own' of card 'one' of stack 'test'", \
         "two+shared three+shared four at two"
   _Check "newGroup, newBackground: a new one, and the card", "stack 'test'", \
         "on newGroup|delete the target|WAIT|end newGroup|on newBackground|delete the target|WAIT|end newBackground", \
         "create group", \
         "two+shared three+shared four at two"
end TestDeleteWhatIsCloned

-- (The clone had neither its kind nor its state when its message came. To ask it for them
-- was the end of the engine)
on TestDeleteAClonedWidget
   constant kWidget = "lock messages|create widget 'w' as 'com.livecode.widget.clock' in card 'one'|set the timeZone of widget 'w' to 7200|unlock messages|"
   TestSkipIfNot "lcb"
   TestLoadExtension "com.livecode.library.widgetutils"
   TestLoadExtension "com.livecode.widget.clock"
   _Check "newWidget: the clone", "stack 'test'", \
         "on newWidget|delete the target|WAIT|end newWidget", \
         kWidget & "clone widget 'w' of card 'one'", \
         "one+own+shared two+shared three+shared four at one"
   TestAssertIs "one is left", the number of widgets of card "one" of stack "test", 1
   _Check "newWidget: the card", "stack 'test'", \
         "on newWidget|delete the owner of the target|WAIT|end newWidget", \
         kWidget & "clone widget 'w' of card 'one'", \
         "two+shared three+shared four at two"
   _Check "newWidget: the original", "stack 'test'", \
         "on newWidget|delete widget 'w' of card 'one'|WAIT|end newWidget", \
         kWidget & "copy widget 'w' of card 'one' to card 'two'", \
         "one+own+shared two+shared three+shared four at one"
   TestAssert "the original is gone", there is not a widget "w" of card "one" of stack "test"
   TestAssertIs "the state of the copy", the timeZone of widget "w" of card "two" of stack "test", 7200

   repeat for each item tAction in "clone widget 'w' of card 'one',copy widget 'w' of card 'one' to card 'two'"
      _Check "newWidget:" && word 1 of tAction, "stack 'test'", \
            "on newWidget|set the name of the target to the kind of the target && the timeZone of the target|end newWidget", \
            kWidget & tAction, \
            "one+own+shared two+shared three+shared four at one"
      TestAssert "what is known of it in the handler", \
            there is a widget "com.livecode.widget.clock 7200" of card char 2 to -2 of last word of tAction of stack "test"
   end repeat
end TestDeleteAClonedWidget

on TestDeleteWhatIsPasted
   _MakeStack
   copy button "b" of card "one" of stack "test"
   if the clipboardData["objects"] is empty then
      throw "SKIP test needs a clipboard"
   end if
   _Check "newButton: the button", "stack 'test'", \
         "on newButton|delete the target|WAIT|end newButton", \
         "paste", \
         "one+own+shared two+shared three+shared four at one"
   _Check "newButton: the card", "stack 'test'", \
         "on newButton|delete the owner of the target|WAIT|end newButton", \
         "paste", \
         "two+shared three+shared four at two"
end TestDeleteWhatIsPasted

-- (The group goes into the new stack after the messages about that)
on TestDeleteTheGroupOfANewStack
   local tWhat, tCreate
   put "put 'none' into tError|try|" & \
         "create invisible stack 'other' with group 'own' of card 'one' of stack 'test'|" & \
         "catch tError|end try|if tError is 'none' then throw 'no error'|" & \
         "if there is a stack 'other' then throw 'there is a stack'" into tCreate
   _Check "newStack: the group", "back", \
         "on newStack|if there is a group 'own' of stack 'test' then delete group 'own' of stack 'test'|WAIT|end newStack", \
         tCreate, "one+shared two+shared three+shared four at one"
   _Check "newStack: its card", "back", \
         "on newStack|if there is a card 'one' of stack 'test' then delete card 'one' of stack 'test'|WAIT|end newStack", \
         tCreate, "two+shared three+shared four at two"
   _Check "newStack: its stack", "back", \
         "on newStack|if there is a stack 'test' then delete stack 'test'|WAIT|end newStack", \
         tCreate, "no stack"
end TestDeleteTheGroupOfANewStack

-- With two objects in one command, the first can take the other along
constant kNext = "if there is a button 'c' of card 'one' then delete button 'c' of card 'one'"
constant kCard = "if there is a card 'one' of stack 'test' then delete card 'one' of stack 'test'"

on TestDeleteTwoThings
   local tFirst, tDelete, tLeft
   repeat for each item tFirst in "button 'b',group 'own'"
      put "create button 'c' in card 'one'|put 'none' into tError|try|" & \
            "delete" && tFirst && "of card 'one' and button 'c' of card 'one'|" & \
            "catch tError|end try|if tError is 'none' then throw 'no error'" into tDelete
      put "two+shared three+shared four at" into tLeft
      if tFirst begins with "button" then
         put "one+own+shared" && tLeft into tLeft
      else
         put "one+shared" && tLeft into tLeft
      end if
      _Check "delete" && tFirst & ": and the next", "stack 'test'", \
            "on deleteButton|" & kNext & "|WAIT|end deleteButton|on deleteGroup|" & kNext & "|WAIT|end deleteGroup", \
            tDelete, tLeft && "one"
      TestAssert "delete" && tFirst & ": the next is gone", there is not a button "c" of card "one" of stack "test"
      _Check "delete" && tFirst & ": and the card", "back", \
            "on deleteButton|" & kCard & "|WAIT|end deleteButton|on deleteGroup|" & kCard & "|WAIT|end deleteGroup", \
            tDelete, "two+shared three+shared four at two"
   end repeat
   -- (With no handler, too)
   _Check "delete a card, and what is on it", "stack 'test'", "", \
         "try|delete card 'one' and button 'b' of card 'one'|catch tError|end try", \
         "two+shared three+shared four at two"
   _Check "delete a button twice", "stack 'test'", "", \
         "try|delete button 'b' of card 'one' and button 'b' of card 'one'|catch tError|end try", \
         "one+own+shared two+shared three+shared four at one"
end TestDeleteTwoThings

on TestCutTwoThings
   local tCut
   _MakeStack
   copy button "b" of card "one" of stack "test"
   if the clipboardData["objects"] is empty then
      throw "SKIP test needs a clipboard"
   end if
   put "create button 'c' in card 'one'|try|" & \
         "cut button 'b' of card 'one' and button 'c' of card 'one'|catch tError|end try" into tCut
   _Check "cut: and the next", "stack 'test'", \
         "on deleteButton|" & kNext & "|WAIT|end deleteButton", \
         tCut, "one+own+shared two+shared three+shared four at one"
   TestAssert "cut: the first is gone", there is not a button "b" of card "one" of stack "test"
   TestAssert "cut: the next is gone", there is not a button "c" of card "one" of stack "test"
   _Check "cut: and the card", "back", \
         "on deleteButton|" & kCard & "|WAIT|end deleteButton", \
         tCut, "two+shared three+shared four at two"
end TestCutTwoThings

-- What is selected is told that it is not any more while it is taken from its card, or
-- from its group. It can't be deleted once more then
on TestDeleteWhatWasSelected
   local tWhere
   repeat for each item tWhere in "card 'one',group 'own' of card 'one'"
      _Check "selected, on" && tWhere, "stack 'test'", \
            "on selectedObjectChanged|try|delete the target|catch tError|end try|WAIT|end selectedObjectChanged", \
            "lock messages|create button 's' in" && tWhere & "|choose pointer tool|select button 's' of card 'one'|" & \
            "unlock messages|delete button 's' of card 'one'|choose browse tool", \
            "one+own+shared two+shared three+shared four at one"
      TestAssert "it is gone from" && tWhere, there is not a button "s" of card "one" of stack "test"
   end repeat
end TestDeleteWhatWasSelected

-- The script of the stack itself can't delete it, but another one can
on TestDeleteTheStackWhenItCloses
   local tMessage, tAction
   repeat for each item tMessage in "closeControl,closeCard,closeBackground,closeStack"
      repeat for each item tAction in "close,delete"
         _Check tMessage && "when it is" && tAction & "d", "back", \
               "on" && tMessage & "|if there is a stack 'test' then delete stack 'test'|WAIT|end" && tMessage, \
               tAction && "stack 'test'", "no stack"
      end repeat
   end repeat
   -- (Its card loses the focus in between)
   _Check "closeStack and focusOut", "back", \
         "on closeStack|if there is a stack 'test' then delete stack 'test'|WAIT|end closeStack|" & \
         "on focusOut|if there is a stack 'test' then delete stack 'test'|WAIT|end focusOut", \
         "create button 'f' in card 'one'|focus on button 'f' of card 'one'|delete stack 'test'", "no stack"
end TestDeleteTheStackWhenItCloses

on TestDeleteTheStackWhenItOpens
   local tMessage
   repeat for each item tMessage in "preOpenStack,preOpenBackground,preOpenControl,preOpenCard,openStack,openBackground,openControl,openCard"
      _Check tMessage, "back", \
            "on" && tMessage & "|if there is a stack 'test' then delete stack 'test'|WAIT|end" && tMessage, \
            "close stack 'test'|go stack 'test'", "no stack"
   end repeat
end TestDeleteTheStackWhenItOpens

on TestDeleteTheStackWhenItGoesToACard
   local tMessage
   repeat for each item tMessage in "closeControl,closeCard,closeBackground,openCard"
      _Check tMessage, "back", \
            "on" && tMessage & "|if there is a stack 'test' then delete stack 'test'|WAIT|end" && tMessage, \
            "go card 'four' of stack 'test'", "no stack"
   end repeat

   -- (Only here the go is an error)
   _Check "preOpenCard", "back", \
         "on preOpenCard|if there is a stack 'test' then delete stack 'test'|WAIT|end preOpenCard", \
         "put true into tFailed|try|go card 'four' of stack 'test'|put false into tFailed|catch tError|end try|if not tFailed then throw 'no error'", \
         "no stack"
end TestDeleteTheStackWhenItGoesToACard

on TestDeleteStacksWhenOneTakesTheWindowOfTheOther
   local tMessage, tStack
   repeat for each item tMessage in "closeControl,closeCard,closeBackground,closeStack,openStack,openCard"
      repeat for each item tStack in "test,other"
         _Check tMessage && "deletes" && tStack, "back", \
               "on" && tMessage & "|if there is a stack '" & tStack & "' then delete stack '" & tStack & "'|WAIT|end" && tMessage, \
               "lock messages|create invisible stack 'other'|unlock messages|go stack 'other' in the window of stack 'test'", \
               item (offset(tStack, "other") + 1) of "no stack,one+own+shared two+shared three+shared four at one"
      end repeat
   end repeat
end TestDeleteStacksWhenOneTakesTheWindowOfTheOther

-- Two fields, of which the first has the focus
constant kFocus = "create field 'f'|create field 'g'|select text of field 'f' of card 'one'|"

on TestDeleteWhatHasTheFocus
   _Check "when it gets it", "stack 'test'", \
         "on openField|delete the target|WAIT|end openField", \
         kFocus & "select text of field 'g' of card 'one'", \
         "one+own+shared two+shared three+shared four at one"
   _Check "when it loses it", "stack 'test'", \
         "on exitField|delete the target|WAIT|end exitField", \
         kFocus & "select text of field 'g' of card 'one'", \
         "one+own+shared two+shared three+shared four at one"
   _Check "with the focus command", "stack 'test'", \
         "on focusOut|delete the target|WAIT|end focusOut", \
         "create field 'f'|create field 'g'|set the lockText of field 'f' to true|focus on field 'f'|focus on field 'g'|focus on nothing", \
         "one+own+shared two+shared three+shared four at one"
end TestDeleteWhatHasTheFocus

-- A field whose group leaves the card is closed, and nothing in it is laid out. The engine
-- went on to select in it, and ended (also 0.2.10)
on TestAGroupLeavesTheCardWhenItsFieldGetsTheFocus
   local tHow
   repeat for each item tHow in "select text,press the mouse"
      create stack "test"
      set the defaultStack to "test"
      create field "f"
      put "one two" into field "f"
      group field "f"
      set the name of group 1 to "g"
      set the script of group "g" to "on openField" & return & \
            "remove group" && quote & "g" & quote && "from this card" & return & "end openField"
      if tHow is "select text" then
         select text of field "f"
      else
         drag from the loc of field "f" to the loc of field "f"
      end if
      TestAssertIs tHow & ": the card is without the group", the number of controls, 0
      TestAssertIs "   and nothing is selected", the selectedChunk, empty

      place background "g" onto this card
      set the script of group "g" to empty
      select after text of field "f"
      type "x"
      TestAssertIs "   and when it is back the field takes the focus and keys", \
            the short name of the focusedObject && field "f", "f one twox"
      delete stack "test"
   end repeat
end TestAGroupLeavesTheCardWhenItsFieldGetsTheFocus

on TestDeleteMoreWhenTheFocusChanges
   local tAction, tState
   _Check "the next field", "stack 'test'", \
         "on exitField|if there is a field 'g' of card 'one' then delete field 'g' of card 'one'|WAIT|end exitField", \
         kFocus & "select text of field 'g' of card 'one'", \
         "one+own+shared two+shared three+shared four at one"
   repeat for each item tAction in "select text of field 'g' of card 'one',focus on field 'g' of card 'one',select empty,go card 'two' of stack 'test',close stack 'test'"
      _Check "the card, and then" && tAction, "stack 'test'", \
            "on exitField|if there is a card 'one' of stack 'test' then delete card 'one' of stack 'test'|WAIT|end exitField", \
            kFocus & tAction, \
            "two+shared three+shared four at two"
      _Check "the stack, and then" && tAction, "back", \
            "on exitField|if there is a stack 'test' then delete stack 'test'|WAIT|end exitField", \
            kFocus & tAction, \
            "no stack"
   end repeat
end TestDeleteMoreWhenTheFocusChanges

constant kSelect = "choose pointer tool|select button 'b' of card 'one' and group 'own' of card 'one'|"

-- The mouse goes onto the button, onto the group, and off them
constant kMouse = "show stack 'test'|MoveTo the loc of button 'b' of card 'one' of stack 'test'|if there is a group 'own' of card 'one' of stack 'test' then MoveTo the loc of group 'own' of card 'one' of stack 'test'|MoveTo '5,5'"

on MoveTo pPoint
   if there is not a stack "test" then exit MoveTo
   set the screenMouseLoc to globalLoc(pPoint)
   wait 30 milliseconds with messages
end MoveTo

on TestDeleteWhenTheMouseMoves
   local tMessage
   TestSkipIfNot "ui"
   -- (Setting the screenMouseLoc does nothing there. On a Mac it moves the mouse,
   -- but the engine is not told of each move)
   TestSkipIf "platform", "HTML5,Android,iPhone,MacOS"
   repeat for each item tMessage in "mouseEnter,mouseMove,mouseLeave"
      _Check "the button, in" && tMessage, "stack 'test'", \
            "on" && tMessage & "|if the short name of the target is 'b' then delete the target|WAIT|end" && tMessage, \
            kMouse, "one+own+shared two+shared three+shared four at one"
      _Check "the card, in" && tMessage, "back", \
            "on" && tMessage & "|if the short name of the target is 'b' and there is a card 'one' of stack 'test' then delete card 'one' of stack 'test'|WAIT|end" && tMessage, \
            kMouse, "two+shared three+shared four at two"
      _Check "the stack, in" && tMessage, "back", \
            "on" && tMessage & "|if the short name of the target is 'b' and there is a stack 'test' then delete stack 'test'|WAIT|end" && tMessage, \
            kMouse, "no stack"
   end repeat
end TestDeleteWhenTheMouseMoves

on TestDeleteTheSelection
   _Check "all of it", "stack 'test'", "", \
         kSelect & "delete|choose browse tool", \
         "one+shared two+shared three+shared four at one"
   _Check "and what is next in it", "stack 'test'", \
         "on deleteButton|if there is a group 'own' of card 'one' then delete group 'own' of card 'one'|WAIT|end deleteButton", \
         kSelect & "delete|choose browse tool", \
         "one+shared two+shared three+shared four at one"
   _Check "undo", "stack 'test'", "", \
         kSelect & "delete|undo|choose browse tool", \
         "one+own+shared two+shared three+shared four at one"
   _Check "undo and redo", "stack 'test'", "", \
         kSelect & "delete|undo|undo|choose browse tool", \
         "one+shared two+shared three+shared four at one"
end TestDeleteTheSelection

-- What a deleted control was on is needed for its return
on TestUndoWhenWhatItWasOnIsGone
   _Check "the stack", "stack 'test'", "", \
         kSelect & "delete|delete stack 'test'|undo|undo|choose browse tool", "no stack"
   _Check "the stack, in deleteGroup", "back", \
         "on deleteGroup|if there is a stack 'test' then delete stack 'test'|WAIT|end deleteGroup", \
         kSelect & "delete|undo|undo|choose browse tool", "no stack"
   _Check "the group", "stack 'test'", "", \
         "choose pointer tool|select button 'in own' of card 'one'|delete|delete group 'own' of card 'one'|undo|undo|choose browse tool", \
         "one+shared two+shared three+shared four at one"
   TestAssert "the button of the group is gone", there is not a button "in own" of card "one" of stack "test"
end TestUndoWhenWhatItWasOnIsGone

on TestDeleteWhenTheSelectionChanges
   local tDelete, tExpected
   repeat for each item tDelete in "card 'one' of stack 'test',stack 'test'"
      if tDelete begins with "card" then
         put "two+shared three+shared four at two" into tExpected
      else
         put "no stack" into tExpected
      end if
      _Check tDelete, "back", \
            "on selectedObjectChanged|if there is a" && tDelete && "then delete" && tDelete & "|WAIT|end selectedObjectChanged", \
            "choose pointer tool|select button 'b' of card 'one' of stack 'test'|choose browse tool", tExpected
      _Check tDelete && "after a delete", "back", \
            "on selectedObjectChanged|if there is a" && tDelete && "then delete" && tDelete & "|WAIT|end selectedObjectChanged", \
            "lock messages|" & kSelect & "unlock messages|delete|undo|choose browse tool", tExpected
   end repeat
end TestDeleteWhenTheSelectionChanges

-- The next object that a select names is deleted when the first is selected. (It is
-- not open then, which is an error, and the one after it is selected)
on TestDeleteTheNextToSelect
   local tName, tError, tObject, tSelected
   _MakeStack
   repeat for each item tName in "c,d"
      create button tName in card "one" of stack "test"
   end repeat
   set the script of button "b" of card "one" of stack "test" to _Script( \
         "on selectedObjectChanged|delete button 'c' of card 'one' of stack 'test'|" & \
         "get the milliseconds|end selectedObjectChanged")
   choose pointer tool
   try
      select button "b" of card "one" of stack "test" and button "c" of card "one" of stack "test" and button "d" of card "one" of stack "test"
   catch tError
   end try
   repeat for each line tObject in the selectedObjects
      put the short name of tObject & comma after tSelected
   end repeat
   choose browse tool
   TestAssert "select an object that is deleted", TestErrorMatches(tError, "EE_CHUNK_NOTOPEN")
   TestAssertIs "the others are selected", tSelected, "b,d,"
end TestDeleteTheNextToSelect

-- What is selected on a card that closes is deselected one after the other, from
-- the lowest layer up. Each has its message then, and a handler sees that the ones
-- after it are still selected
local sSelected

on AddWhatIsSelected
   local tObject
   repeat for each line tObject in the selectedObjects
      put the short name of tObject & "," after sSelected
   end repeat
   put the number of this card of stack "test" & space after sSelected
end AddWhatIsSelected

-- A getProp or setProp handler behind the object of the property, or in front of it,
-- can delete that object and pass the message on. There is no property to read or set
-- then.
on TestDeleteInAPropertyHandler
   local tObject, tKey, tPlace, tHandlers, tError, tValue, tDone, tGone
   repeat for each item tObject in "button 'b',button 'in own',group 'own',card 'three',stack 'other'"
      replace "'" with quote in tObject
      repeat for each item tKey in "uFoo,uFoo['key'],markdownText"
         replace "'" with quote in tKey
         repeat for each item tPlace in "back,front"
            put "getProp uFoo|delete the target|pass uFoo|end uFoo|" & \
                  "setProp uFoo pValue|delete the target|pass uFoo|end uFoo" into tHandlers
            if tKey is "markdownText" then replace "uFoo" with "markdownText" in tHandlers
            repeat for each item tDone in "get,set"
               TestTeardown
               _MakeStack
               lock messages
               create invisible stack "other"
               create invisible stack "back"
               set the defaultStack to "test"
               do "set the uFoo of" && tObject && "to 5"
               set the script of stack "back" to _Script(tHandlers)
               if tPlace is "back" then
                  insert the script of stack "back" into back
               else
                  insert the script of stack "back" into front
               end if
               unlock messages
               put empty into tError
               put "nothing" into tValue
               try
                  if tDone is "get" then
                     do "put the" && tKey && "of" && tObject && "into tValue"
                  else
                     do "set the" && tKey && "of" && tObject && "to 6"
                  end if
               catch tError
               end try
               do "put there is no" && tObject && "into tGone"
               if tDone is "set" and tValue is "nothing" then put empty into tValue
               TestAssertIs (tDone && "the" && tKey && "of" && tObject & ", deleted in" && tPlace), \
                     tError & tValue & comma & tGone, ",true"
            end repeat
         end repeat
      end repeat
   end repeat
end TestDeleteInAPropertyHandler

on TestTheSelectionOfACardThatCloses
   local tCloser, tWhat, tExpected
   repeat for each line tCloser in "go card 'two' of stack 'test'|2" & return & \
         "delete card 'one' of stack 'test'|2" & return & \
         "close stack 'test'|1"
      _MakeStack
      create button "c" in group "own" of card "one" of stack "test"
      create button "d" in card "one" of stack "test"
      set the selectGroupedControls to true
      choose pointer tool
      lock messages
      select button "b" of card "one" of stack "test" and button "c" of card "one" of stack "test" and button "d" of card "one" of stack "test"
      unlock messages
      set the script of stack "test" to _Script("on selectedObjectChanged|send 'AddWhatIsSelected' to" && the long id of me && "|end selectedObjectChanged")
      put empty into sSelected
      set the itemDelimiter to "|"
      put item 1 of tCloser into tWhat
      put replaceText("b,d,N d,N N ", "N", item 2 of tCloser) into tExpected
      set the itemDelimiter to comma
      replace "'" with quote in tWhat
      do tWhat
      choose browse tool
      TestAssertIs tWhat, sSelected, tExpected
   end repeat
end TestTheSelectionOfACardThatCloses

-- The controls of a group are selected one after the other
constant kUngroup = "create button 'in too' in group 'own' of card 'one'|ungroup group 'own' of card 'one'"

private command _CheckUngrouped pDescription, pObject, pScript, pExpected, pButtons
   _Check pDescription, pObject, "on selectedObjectChanged|" & pScript & "|WAIT|end selectedObjectChanged", kUngroup, pExpected
   if there is a stack "test" then
      TestAssertIs pDescription & ", buttons", _ButtonsOf(1), pButtons
   end if
end _CheckUngrouped

private function _ButtonsOf pCard
   local tButtons, tButton
   repeat with tButton = 1 to the number of buttons of card pCard of stack "test"
      put the short name of button tButton of card pCard of stack "test" & comma after tButtons
   end repeat
   return char 1 to -2 of tButtons
end _ButtonsOf

on TestUngroup
   _CheckUngrouped "nothing", "stack 'test'", "", \
         "one+shared two+shared three+shared four at one", "in shared,b,in own,in too"
   _CheckUngrouped "counts them", "stack 'test'", "get the number of controls of this card", \
         "one+shared two+shared three+shared four at one", "in shared,b,in own,in too"
   _CheckUngrouped "goes to another card", "stack 'test'", "go card 'two'", \
         "one+shared two+shared three+shared four at two", "in shared,b,in own,in too"
   _CheckUngrouped "closes the stack", "stack 'test'", "close this stack", \
         "one+shared two+shared three+shared four at one", "in shared,b,in own,in too"
   _CheckUngrouped "deletes the control", "stack 'test'", "delete the target", \
         "one+shared two+shared three+shared four at one", "in shared,b"
   _CheckUngrouped "deletes the next control", "stack 'test'", \
         "if there is a button 'in too' of group 'own' of card 'one' then delete button 'in too' of group 'own' of card 'one'", \
         "one+shared two+shared three+shared four at one", "in shared,b,in own,in too"
   _CheckUngrouped "deletes the card", "stack 'test'", \
         "if the short name of this card is 'one' then delete this card", \
         "two+shared three+shared four at two", "in shared,in too"
   _CheckUngrouped "deletes the stack", "back", \
         "if there is a stack 'test' then delete stack 'test'", "no stack"
end TestUngroup

-- The next group is the one that was ungrouped last
on TestGroupWhenTheStackOfTheLastGroupIsGone
   _MakeStack
   ungroup group "own" of card "one" of stack "test"
   delete stack "test"
   create invisible stack "other"
   create button "b" in card 1 of stack "other"
   select empty
   group button "b" of card 1 of stack "other"
   TestAssertIs "the owner of the button", word 1 of the owner of button "b" of card 1 of stack "other", "group"
end TestGroupWhenTheStackOfTheLastGroupIsGone

-- An ungrouped group is kept for the next one, and must not be deleted as well
on TestDeleteAGroupThatItsHandlerUngroups
   _Check "ungroups", "stack 'test'", \
         "on deleteGroup|if there is a group 'own' of card 'one' then ungroup group 'own' of card 'one'|WAIT|end deleteGroup", \
         "delete group 'own' of card 'one'|group button 'in own' of card 'one'", \
         "one+shared+new two+shared three+shared four at one"
end TestDeleteAGroupThatItsHandlerUngroups

-- It is still there by its id
on TestDeleteAnUngroupedGroup
   local tId
   _MakeStack
   put the short id of group "own" of card "one" of stack "test" into tId
   ungroup group "own" of card "one" of stack "test"
   delete group id tId of stack "test"
   TestAssert "it is gone", there is no group id tId of stack "test"
   select empty
   set the defaultStack to "test"
   group button "in own" of card "one"
   TestAssertIs "the group after it is a new one", _State(), "one+shared+new two+shared three+shared four at one"
end TestDeleteAnUngroupedGroup

on TestEditAGroup
   _Check "deletes the group", "stack 'test'", \
         "on selectedObjectChanged|if there is a group 'own' of card 'one' then delete group 'own' of card 'one'|WAIT|end selectedObjectChanged", \
         "lock messages|select button 'b' of card 'one'|unlock messages|start editing group 'own' of card 'one'", \
         "one+shared two+shared three+shared four at one"
   _Check "deletes the stack", "back", \
         "on selectedObjectChanged|if there is a stack 'test' then delete stack 'test'|WAIT|end selectedObjectChanged", \
         "lock messages|select button 'b' of card 'one'|unlock messages|start editing group 'own' of card 'one'", \
         "no stack"
   _Check "stops itself", "stack 'test'", \
         "on selectedObjectChanged|stop editing|WAIT|end selectedObjectChanged", \
         "lock messages|start editing group 'own' of card 'one'|select button 'in own' of this card|unlock messages|stop editing", \
         "one+own+shared two+shared three+shared four at one"
end TestEditAGroup

-- The card closes when the editing starts, and the one that stands for the group when
-- it stops. Both get focusOut then. (So does a card that is left, before it is, by a
-- handler of its focusOut, too)
constant kEdit = "start editing group 'own' of card 'one'|"

on TestEditAGroupWhenTheCardLosesTheFocus
   local tAction
   repeat for each item tAction in "stop editing,lock messages|start editing group 'own' of card 'one'|unlock messages|stop editing"
      if tAction is "stop editing" then put kEdit before tAction
      _Check "goes to another card:" && tAction, "stack 'test'", \
            "local sIsGoing|on focusOut|if sIsGoing then exit focusOut|put true into sIsGoing|go card 'two' of stack 'test'|WAIT|end focusOut", \
            tAction, \
            "one+own+shared two+shared three+shared four at two"
      _Check "deletes the group:" && tAction, "stack 'test'", \
            "on focusOut|if there is a group 'own' of card 'one' of stack 'test' then delete group 'own' of card 'one' of stack 'test'|WAIT|end focusOut", \
            tAction, \
            "one+shared two+shared three+shared four at one"
      _Check "closes the stack:" && tAction, "stack 'test'", \
            "on focusOut|close stack 'test'|WAIT|end focusOut", \
            tAction, \
            "one+own+shared two+shared three+shared four at one"
   end repeat

   -- (A stack and its cards can't be deleted while a group is edited)
   _Check "deletes the card", "stack 'test'", \
         "on focusOut|if there is a card 'one' of stack 'test' then delete card 'one' of stack 'test'|WAIT|end focusOut", \
         kEdit & "stop editing", \
         "two+shared three+shared four at two"
   _Check "deletes the stack", "back", \
         "on focusOut|if there is a stack 'test' then delete stack 'test'|WAIT|end focusOut", \
         kEdit & "stop editing", \
         "no stack"
end TestEditAGroupWhenTheCardLosesTheFocus

on TestDeleteAGroupThatIsEdited
   local tGroup, tTool, tDo
   repeat for each item tGroup in "group 'own' of card 'one',background 'own'"
      repeat for each item tTool in "browse,pointer"
         put "choose" && tTool && "tool|" & kEdit & "delete" && tGroup & "|" into tDo
         _Check "the" && word 1 of tGroup && "with the" && tTool && "tool", "stack 'test'", empty, \
               tDo & "choose browse tool", \
               "one+shared two+shared three+shared four at one"
         _Check "the" && word 1 of tGroup && "with the" && tTool && "tool, and then stop", "stack 'test'", empty, \
               tDo & "stop editing|choose browse tool", \
               "one+shared two+shared three+shared four at one"
      end repeat
   end repeat

   -- One that it has nothing to do with, one that it is in, and one that is in it
   _Check "another group", "stack 'test'", empty, \
         kEdit & "delete background 'shared'|stop editing", \
         "one+own two three four at one"
   put "select group 'own' of card 'one' and button 'b' of card 'one'|group|set the name of the long owner of group 'own' of card 'one' to 'outer'|" into tDo
   _Check "a group that the edited one is in", "stack 'test'", empty, \
         tDo & kEdit & "delete group 'outer' of card 'one'|stop editing", \
         "one+shared two+shared three+shared four at one"
   _Check "a group in the edited one", "stack 'test'", empty, \
         tDo & "start editing group 'outer' of card 'one'|delete group 'own' of this card|stop editing", \
         "one+outer+shared two+shared three+shared four at one"
end TestDeleteAGroupThatIsEdited

on TestCutTheSelection
   -- (With -ui there is no clipboard on Linux)
   if the platform is "Linux" then TestSkipIfNot "ui"
   _MakeStack
   copy button "b" of card "one" of stack "test"
   if the clipboardData["objects"] is empty then
      throw "SKIP test needs a clipboard"
   end if
   _Check "and what is next in it", "stack 'test'", \
         "on deleteButton|if there is a group 'own' of card 'one' then delete group 'own' of card 'one'|WAIT|end deleteButton", \
         kSelect & "cut|choose browse tool", \
         "one+shared two+shared three+shared four at one"
end TestCutTheSelection

-- The card is still open in the last messages about its focus, when the stack has left it
on TestEditAGroupOfACardThatIsLeft
   _Check "goes to another card", "stack 'test'", \
         "on focusOut|if the number of this card is 2 then start editing group 'own' of card 'one' of stack 'test'|WAIT|end focusOut", \
         "go card 'two'|stop editing", \
         "one+own+shared two+shared three+shared four at two"
   _Check "a group of several cards", "stack 'test'", \
         "on focusOut|if the number of this card is 2 then start editing group 'shared' of card 'one' of stack 'test'|WAIT|end focusOut", \
         "go card 'two'|stop editing", \
         "one+own+shared two+shared three+shared four at two"
end TestEditAGroupOfACardThatIsLeft

-- What is edited goes: the group itself, or its card
on TestEditAGroupThatGoes
   local tMessage, tGroup
   repeat for each item tMessage in "deleteGroup,deleteBackground"
      _Check tMessage, "stack 'test'", \
            "on" && tMessage & "|start editing group 'own' of card 'one' of stack 'test'|WAIT|end" && tMessage, \
            "delete group 'own' of card 'one'|stop editing", \
            "one+shared two+shared three+shared four at one"
   end repeat
   repeat for each item tMessage in "closeCard,deleteCard,preOpenCard,openCard"
      repeat for each item tGroup in "own,shared"
         _Check tMessage && tGroup, "stack 'test'", \
               "local sIsDone|on" && tMessage & "|if sIsDone then pass" && tMessage & "|put true into sIsDone|start editing group '" & tGroup & "' of card 'one' of stack 'test'|WAIT|end" && tMessage, \
               "delete card 'one'|stop editing", \
               "two+shared three+shared four at two"
      end repeat
   end repeat
end TestEditAGroupThatGoes

-- A handler of the last messages of the editing begins it again. What needs the cards of
-- the stack ends it once more
on TestEditAGroupAgainWhenTheEditingStops
   local tCase, tStatement
   set the itemDelimiter to ">"
   repeat for each line tCase in \
         "focusOut>delete group 'own' of card 'one'>one+shared two+shared three+shared four at one" & return & \
         "focusIn>delete group 'own' of card 'one'>one+shared two+shared three+shared four at one" & return & \
         "focusIn>create card 'new'>one+own+shared new+shared two+shared three+shared four at new" & return & \
         "focusIn>clone card 'two'>one+own+shared two+shared two+shared three+shared four at two" & return & \
         "focusIn>copy card 'two' to stack 'test'>one+own+shared two+shared two+shared three+shared four at two" & return & \
         "focusIn>copy card 'two'|paste>one+own+shared two+shared two+shared three+shared four at two" & return & \
         "focusIn>go card 'two'>one+own+shared two+shared three+shared four at two" & return & \
         "focusIn>sort cards by the number of this card is 1>two+shared three+shared four one+own+shared at two"
      put item 2 of tCase into tStatement
      -- (The engine keeps nothing on a clipboard on Android)
      if tStatement ends with "|paste" and the platform is "android" then
         next repeat
      end if
      _Check item 1 of tCase & ":" && tStatement, "stack 'test'", \
            "local sIsDone|on" && item 1 of tCase & "|if sIsDone then pass" && item 1 of tCase & "|put true into sIsDone|start editing group 'own' of card 'one' of stack 'test'|WAIT|end" && item 1 of tCase, \
            "lock messages|create field 'typed' in group 'own' of card 'one'|" & kEdit & "select text of field 'typed' of this card|unlock messages|" & tStatement & "|_CheckNotEdited", \
            item 3 of tCase
   end repeat
end TestEditAGroupAgainWhenTheEditingStops

on _CheckNotEdited
   TestAssert "the editing is over", not the editBackground of stack "test"
end _CheckNotEdited

-- The card that is there only while a group is edited goes when a handler still runs. A
-- copy of it is an empty card, as it always was
on TestCopyTheCardOfTheEditing
   local tStatement
   repeat for each item tStatement in "clone this card,copy this card to this stack,copy this card to stack 'test'"
      _Check tStatement, "stack 'test'", \
            "on focusIn|get 1|WAIT|end focusIn", \
            kEdit & tStatement & "|_CheckNotEdited", \
            "one+own+shared new two+shared three+shared four at new"
   end repeat
end TestCopyTheCardOfTheEditing

-- A group of several cards. (It is ungrouped on this card only)
on TestUngroupAGroupOfACardThatIsLeft
   _Check "on the card that is shown", "stack 'test'", \
         "on focusOut|if there is a group 'shared' of card 'two' of stack 'test' then ungroup group 'shared' of card 'two' of stack 'test'|WAIT|end focusOut", \
         "go card 'two'", \
         "one+own+shared two three+shared four at two"
end TestUngroupAGroupOfACardThatIsLeft

on TestDeleteTheStackWhenADeletedGroupIsDeselected
   local tGroup, tHow
   repeat for each item tGroup in "own,shared"
      _Check "group" && tGroup, "back", \
            "on selectedObjectChanged|if there is a stack 'test' then delete stack 'test'|WAIT|end selectedObjectChanged", \
            "lock messages|choose pointer tool|select group '" & tGroup & "' of card 'one' of stack 'test'|unlock messages|delete group '" & tGroup & "' of card 'one' of stack 'test'|choose browse tool", \
            "no stack"
      _Check "a button in group" && tGroup, "back", \
            "on selectedObjectChanged|if there is a stack 'test' then delete stack 'test'|WAIT|end selectedObjectChanged", \
            "lock messages|set the selectGroupedControls to true|choose pointer tool|select button 'in " & tGroup & "' of card 'one' of stack 'test'|unlock messages|delete group '" & tGroup & "' of card 'one' of stack 'test'|choose browse tool", \
            "no stack"
   end repeat
end TestDeleteTheStackWhenADeletedGroupIsDeselected

-- A handler of what a copy sends deletes what was copied, or where the copy goes to
on TestDeleteACopyOrItsCardOrStack
   local tWhat, tMessage, tDelete, tExpected
   repeat for each item tWhat in "button 'b',group 'own'"
      repeat for each item tMessage in "newButton,newGroup,newBackground"
         if word 1 of tWhat is "button" and tMessage is not "newButton" then next repeat
         if word 1 of tWhat is "group" and tMessage is "newButton" then next repeat
         repeat for each item tDelete in "one,two"
            put "one+own+shared three+shared four at one" into tExpected
            if tDelete is "one" then
               put "two+shared+own three+shared four at two" into tExpected
               if word 1 of tWhat is "button" then delete char 11 to 14 of tExpected
            end if
            _Check tWhat & "," && tMessage && "deletes card" && tDelete, "back", \
                  "on" && tMessage & "|if there is a card '" & tDelete & "' of stack 'test' then delete card '" & tDelete & "' of stack 'test'|WAIT|end" && tMessage, \
                  "copy" && tWhat && "of card 'one' of stack 'test' to card 'two' of stack 'test'", tExpected
         end repeat
         _Check tWhat & "," && tMessage && "deletes the stack", "back", \
               "on" && tMessage & "|if there is a stack 'test' then delete stack 'test'|WAIT|end" && tMessage, \
               "copy" && tWhat && "of card 'one' of stack 'test' to card 'two' of stack 'test'", "no stack"
      end repeat
   end repeat
end TestDeleteACopyOrItsCardOrStack

on TestDeleteTheCardOfAClonedGroup
   local tMessage
   repeat for each item tMessage in "newGroup,newBackground"
      _Check tMessage && "deletes the card", "back", \
            "on" && tMessage & "|if there is a card 'one' of stack 'test' then delete card 'one' of stack 'test'|WAIT|end" && tMessage, \
            "clone group 'own' of card 'one' of stack 'test'", \
            "two+shared three+shared four at two"
      -- (Then only the copy is there. The card hears of the new background too)
      _Check tMessage && "deletes the group", "back", \
            "on" && tMessage & "|if word 1 of the target is 'group' then delete group 'own' of card 'one' of stack 'test'|WAIT|end" && tMessage, \
            "clone group 'own' of card 'one' of stack 'test'", \
            "one+shared+own two+shared three+shared four at one"
   end repeat
end TestDeleteTheCardOfAClonedGroup

-- A message that the card does not handle goes on to its backgrounds, from the highest to the
-- lowest. The groups "low", "mid" and "high" each say that it came to them and pass it, and one
-- of them does something before that
private command _CheckBackgrounds pDescription, pGroup, pDoes, pTarget, pExpected, pLeft
   local tWaits, tName, tDoes
   repeat for each item tWaits in "false,true"
      if tWaits then put " (with a wait)" after pDescription
      _MakeStack
      lock messages
      repeat for each item tName in "low,mid,high"
         create group tName in card "one" of stack "test"
         create button ("in" && tName) in group tName of card "one" of stack "test"
         set the backgroundBehavior of group tName of card "one" of stack "test" to true
         put empty into tDoes
         if tName is pGroup then put pDoes & "|WAIT|" into tDoes
         set the script of group tName of card "one" of stack "test" to _Script("global gPassedTo|on whoIsThere|" & \
               "put '" & tName & ",' after gPassedTo|" & tDoes & "pass whoIsThere|end whoIsThere", tWaits)
      end repeat
      unlock messages
      set the script of stack "test" to _Script("global gPassedTo|on whoIsThere|put 'stack' after gPassedTo|end whoIsThere", false)
      set the defaultStack to "test"
      put empty into gPassedTo
      do "send" && quote & "whoIsThere" & quote && "to" && _Script(pTarget, false)
      TestAssertIs pDescription & ": it comes to", gPassedTo, pExpected
      TestAssertIs pDescription & ": what is left", word 1 of _State(), pLeft
      wait 0 with messages
      _UseTheStack
   end repeat
end _CheckBackgrounds

on TestABackgroundThatPassesAMessageGoes
   local tCard
   put "button 'b' of card 'one'" into tCard
   _CheckBackgrounds "nothing", "high", "get 1", tCard, \
         "high,mid,low,stack", "one+own+shared+low+mid+high"
   _CheckBackgrounds "takes itself off the card", "high", "remove group 'high' from card 'one'", tCard, \
         "high,mid,low,stack", "one+own+shared+low+mid"
   _CheckBackgrounds "takes itself off in the middle", "mid", "remove group 'mid' from card 'one'", tCard, \
         "high,mid,low,stack", "one+own+shared+low+high"
   _CheckBackgrounds "the lowest takes itself off", "low", "remove group 'low' from card 'one'", tCard, \
         "high,mid,low,stack", "one+own+shared+mid+high"
   _CheckBackgrounds "deletes the next one", "high", "delete group 'mid' of card 'one'", tCard, \
         "high,low,stack", "one+own+shared+low+high"
   _CheckBackgrounds "deletes the lowest one", "high", "delete group 'low' of card 'one'", tCard, \
         "high,mid,stack", "one+own+shared+mid+high"
   _CheckBackgrounds "deletes the one before it", "mid", "delete group 'high' of card 'one'", tCard, \
         "high,mid,low,stack", "one+own+shared+low+mid"
   _CheckBackgrounds "changes the order", "high", "relayer group 'mid' of card 'one' before group 'low' of card 'one'", tCard, \
         "high,low,mid,stack", "one+own+shared+mid+low+high"
   _CheckBackgrounds "comes to the top", "mid", "relayer group 'mid' of card 'one' to front of card 'one'", tCard, \
         "high,mid,low,stack", "one+own+shared+low+high+mid"
   _CheckBackgrounds "makes another one", "high", "create group 'new'|set the backgroundBehavior of group 'new' to true", tCard, \
         "high,mid,low,stack", "one+own+shared+low+mid+high+new"
   _CheckBackgrounds "deletes the card", "high", "delete card 'one'", tCard, \
         "high,", "two+shared"
   -- (A message from what is in a group goes to the group first, and then to where that is now)
   _CheckBackgrounds "it comes from a button in the next one", "high", "remove group 'high' from card 'one'", \
         "button 'in mid' of card 'one'", "mid,high,low,stack", "one+own+shared+low+mid"
   _CheckBackgrounds "takes itself off with that button", "mid", "remove group 'mid' from card 'one'", \
         "button 'in mid' of card 'one'", "mid,stack", "one+own+shared+low+high"
end TestABackgroundThatPassesAMessageGoes
