script "CoreInterfaceChangedIds"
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

-- An object that gets another id. It is found by that one from then on, a card
-- keeps what its fields and buttons hold for it alone, and the object is told
-- (idChanged).
--
-- "Changed ids" has three cards that share the group "Shared". Each card has its
-- own text in the field "Own" and its own hilite of the button "Check". The first
-- one also has the buttons "Under", "Middle" and "Above", which are its own.

constant kStack = "Changed ids"

global gChangedIdsLog

local sFile

on TestSetup
   local tCard, tButton
   put empty into gChangedIdsLog
   create invisible stack kStack
   set the defaultStack to kStack
   create group "Shared"
   create field "Own" in group "Shared"
   create button "Check" in group "Shared"
   set the style of button "Check" to "checkbox"
   set the sharedText of field "Own" to false
   set the sharedHilite of button "Check" to false
   set the backgroundBehavior of group "Shared" to true
   repeat for each item tButton in "Under,Middle,Above"
      create button tButton
   end repeat
   -- (a new card gets the group from the card that is shown)
   create card "Two"
   create card "Three"
   repeat with tCard = 1 to 3
      set the text of field "Own" of card tCard to "Text" && tCard
      set the hilite of button "Check" of card tCard to tCard is 2
   end repeat
   go card 1 of stack kStack
   set the script of stack kStack to \
         "global gChangedIdsLog" & return & \
         "on idChanged pOld, pNew" & return & \
         "put the short name of the target & comma & pOld & comma & pNew & comma & the short id of the target & comma & the paramCount & return after gChangedIdsLog" & return & \
         "end idChanged"
end TestSetup

on TestTeardown
   if there is a stack kStack then delete stack kStack
   if sFile is not empty and there is a file sFile then delete file sFile
   put empty into sFile
end TestTeardown

private function _Logged
   local tLog
   put gChangedIdsLog into tLog
   put empty into gChangedIdsLog
   if the last char of tLog is return then delete the last char of tLog
   return tLog
end _Logged

-- What the field and the button of the group hold for each card
private command _TestTheCardsHoldTheirOwn pWhen
   local tCard
   repeat with tCard = 1 to 3
      TestAssertIs pWhen & ": the text of card" && tCard, the text of field "Own" of card tCard of stack kStack, "Text" && tCard
      TestAssertIs pWhen & ": the hilite of card" && tCard, the hilite of button "Check" of card tCard of stack kStack, tCard is 2
   end repeat
end _TestTheCardsHoldTheirOwn

on TestACardKeepsWhatItsFieldsHold
   local tOld, tNew, tShown, tWhen
   set the defaultStack to kStack
   _TestTheCardsHoldTheirOwn "before"
   repeat for each item tShown in "1,2"
      -- the card that is shown, and one that is not
      go card tShown of stack kStack
      put the short id of card 2 of stack kStack into tOld
      put tOld + 5000 into tNew
      put "card" && tShown && "is shown" into tWhen
      set the id of card 2 of stack kStack to tNew
      TestAssertIs tWhen & ": card 2 has the new id", the short id of card 2 of stack kStack, tNew
      TestAssertIs tWhen & ": it is found by it", the short name of card id tNew of stack kStack, "Two"
      TestAssert tWhen & ": and not by the old one", there is not a card id tOld of stack kStack
      TestAssertIs tWhen & ": it is told", _Logged(), "Two" & comma & tOld & comma & tNew & comma & tNew & comma & 2
      _TestTheCardsHoldTheirOwn tWhen
      set the text of field "Own" of card 2 of stack kStack to "Another"
      TestAssertIs tWhen & ": the first card's text stays when that of card 2 changes", the text of field "Own" of card 1 of stack kStack, "Text 1"
      set the text of field "Own" of card 2 of stack kStack to "Text 2"
   end repeat

   put the tempName into sFile
   save stack kStack as sFile
   TestAssertIs "it is saved", the result, empty
   delete stack kStack
   TestAssertIs "the saved stack opens", the short name of stack sFile, kStack
   TestAssertIs "saved: card 2 has the new id", the short id of card 2 of stack kStack, tNew
   _TestTheCardsHoldTheirOwn "saved"
end TestACardKeepsWhatItsFieldsHold

-- Where its fields are scrolled to is the card's own, too
on TestACardKeepsWhereItsFieldIsScrolledTo
   local tLine, tLines, tCard, tShown
   set the defaultStack to kStack
   repeat with tLine = 1 to 60
      put "Line" && tLine & return after tLines
   end repeat
   set the rect of field "Own" to "10,10,200,110"
   set the vScrollbar of field "Own" to true
   repeat with tCard = 1 to 3
      go card tCard of stack kStack
      set the text of field "Own" to tLines
      set the vScroll of field "Own" to 20 * tCard
   end repeat
   repeat for each item tShown in "1,2"
      go card tShown of stack kStack
      set the id of card 2 of stack kStack to the short id of stack kStack + 10
      repeat with tCard = 1 to 3
         go card tCard of stack kStack
         TestAssertIs "card" && tShown && "is shown: the scroll on card" && tCard, the vScroll of field "Own", 20 * tCard
      end repeat
   end repeat
end TestACardKeepsWhereItsFieldIsScrolledTo

on TestAControlIsFoundByItsNewId
   local tButton, tOld, tNew, tLayers
   set the defaultStack to kStack
   repeat for each item tButton in "Under,Middle,Above,Check"
      put the short id of button tButton of card 1 into tOld
      put the short id of stack kStack + 10 into tNew
      put _Layers() into tLayers
      set the id of button tButton of card 1 to tNew
      TestAssertIs tButton & ": it is found by its new id", the short name of button id tNew of card 1, tButton
      TestAssert tButton & ": and not by the old one", there is not a button id tOld of card 1
      TestAssertIs tButton & ": it is told", _Logged(), tButton & comma & tOld & comma & tNew & comma & tNew & comma & 2
      TestAssertIs tButton & ": the layers stay", _Layers(), tLayers
      TestAssertIs tButton & ": the stack's id is as high", the short id of stack kStack, tNew
   end repeat
   -- the card holds its controls by their ids
   set the layer of button "Under" of card 1 to top
   TestAssertIs "a button with a new id goes to the top", the short name of the last control of card 1, "Under"
   delete button "Middle" of card 1
   TestAssert "one with a new id is deleted", there is not a button "Middle" of card 1
   TestAssertIs "the others stay", _Layers(), "Shared,Own,Check,Above,Under"
   TestAssertIs "and so do they on the other cards", the short name of button 1 of card 2, "Check"
end TestAControlIsFoundByItsNewId

private function _Layers
   local tControl, tNames
   repeat with tControl = 1 to the number of controls of card 1 of stack kStack
      put the short name of control tControl of card 1 of stack kStack & comma after tNames
   end repeat
   delete the last char of tNames
   return tNames
end _Layers

on _SetTheId pId
   set the id of card 1 of stack kStack to pId
end _SetTheId

on TestIdsThatAreRefused
   local tId, tKind, tError
   set the defaultStack to kStack
   put the short id of card 1 into tId
   TestAssertThrow "the id of another card is refused", "_SetTheId", the long id of me, \
         "EE_OBJECT_IDINUSE", the short id of card 2
   TestAssertThrow "and that of a control", "_SetTheId", the long id of me, \
         "EE_OBJECT_IDINUSE", the short id of button "Above" of card 1
   TestAssertThrow "and that of a group", "_SetTheId", the long id of me, \
         "EE_OBJECT_IDINUSE", the short id of group "Shared" of card 1
   TestAssertDoesNotThrow "a 0 is no error", "_SetTheId", the long id of me, 0
   TestAssertDoesNotThrow "nor is its own", "_SetTheId", the long id of me, tId
   TestAssertIs "the card keeps its id", the short id of card 1, tId
   TestAssertIs "and is told nothing", _Logged(), empty

   -- (a template has no id of its own)
   repeat for each item tKind in "templateButton,templateField,templateGroup"
      do "set the id of the" && tKind && "to 7777"
      TestAssert "the id of the" && tKind && "stays", value("the short id of the" && tKind) is not 7777
   end repeat
end TestIdsThatAreRefused

-- What is in a group is looked for only when a script has used its id before. (The
-- card has the same id as the button otherwise)
on TestTheIdOfAControlInAGroup
   local tId, tError
   set the defaultStack to kStack
   put the short id of button "Check" of card 1 into tId
   try
      set the id of card 1 to tId
   catch tError
   end try
   TestAssertBroken "the id of a control in a group is refused", TestErrorMatches(tError, "EE_OBJECT_IDINUSE"), \
         "a control in a group is not looked for"
   set the id of card 1 to tId + 5000
   get the short name of button id tId
   TestAssertThrow "it is when that id was used", "_SetTheId", the long id of me, "EE_OBJECT_IDINUSE", tId
end TestTheIdOfAControlInAGroup

-- Each card knows the group by its id
private command _TestTheGroupIsOnEachCard pWhen, pId
   local tCard
   repeat with tCard = 1 to 3
      TestAssertIs pWhen & ": the group of card" && tCard, the backgroundIds of card tCard of stack kStack, pId
   end repeat
   _TestTheCardsHoldTheirOwn pWhen
end _TestTheGroupIsOnEachCard

on TestTheIdOfAGroupOfSeveralCards
   local tShown, tOld, tNew, tWhen
   set the defaultStack to kStack
   repeat for each item tShown in "1,2,3"
      go card tShown of stack kStack
      put the short id of group "Shared" of card 2 into tOld
      put the short id of stack kStack + 10 into tNew
      put "card" && tShown && "is shown" into tWhen
      set the id of group "Shared" of card 2 to tNew
      _TestTheGroupIsOnEachCard tWhen, tNew
      TestAssertIs tWhen & ": it is found by its new id", the short name of group id tNew of stack kStack, "Shared"
      TestAssert tWhen & ": and not by the old one", there is not a group id tOld of stack kStack
      TestAssertIs tWhen & ": it is told once", _Logged(), "Shared" & comma & tOld & comma & tNew & comma & tNew & comma & 2
   end repeat

   put the tempName into sFile
   save stack kStack as sFile
   delete stack kStack
   TestAssertIs "the saved stack opens", the short name of stack sFile, kStack
   _TestTheGroupIsOnEachCard "saved", tNew
end TestTheIdOfAGroupOfSeveralCards

-- The other cards keep it, with nothing in it
on TestTheIdOfAnUngroupedGroup
   local tShown, tCard, tNew
   repeat for each item tShown in "1,2"
      set the defaultStack to kStack
      go card 1 of stack kStack
      ungroup group "Shared" of card 1
      go card tShown of stack kStack
      put the short id of stack kStack + 10 into tNew
      set the id of group "Shared" of card 2 to tNew
      repeat for each item tCard in "2,3"
         TestAssertIs "card" && tShown && "is shown: the group of card" && tCard, the backgroundIds of card tCard of stack kStack, tNew
         go card tCard of stack kStack
         TestAssertIs "card" && tShown && "is shown: card" && tCard && "opens with it", the number of controls of this card of stack kStack, 1
      end repeat
      TestTeardown
      TestSetup
   end repeat
end TestTheIdOfAnUngroupedGroup

-- An id has 32 bits. (The highest one of the card's id of a field's text said how that was kept: the fields of a card
-- with such an id were empty and stayed so, and the engine ended after the card had got a smaller id again)
on TestACardWithAVeryLargeId
   local tId, tOld, tSmall
   set the defaultStack to kStack
   put the short id of card 2 into tSmall
   add 10000 to tSmall
   repeat for each item tId in "2147483648,3000000000,2147483647,4000000000"
      go card 2
      set the id of card 2 to tId
      TestAssertIs "id" && tId & ": the card has it", the short id of card 2, tId
      _TestTheCardsHoldTheirOwn "id" && tId
      -- the fields and buttons of the other cards, and back
      go card 1
      wait 0 milliseconds with messages
      _TestTheCardsHoldTheirOwn "id" && tId && "from another card"
      go card 2
      wait 0 milliseconds with messages
      _TestTheCardsHoldTheirOwn "id" && tId && "there again"
      set the text of field "Own" of card 2 to "Another"
      go card 3
      TestAssertIs "id" && tId & ": a new text", the text of field "Own" of card 2, "Another"
      set the text of field "Own" of card 2 to "Text 2"
      -- a new card, whose id is larger still
      create card "Four"
      set the text of field "Own" to "Text 4"
      set the hilite of button "Check" to true
      go card 1
      TestAssertIs "id" && tId & ": a new card's text", the text of field "Own" of card "Four", "Text 4"
      TestAssertIs "id" && tId & ": and its hilite", the hilite of button "Check" of card "Four", true
      delete card "Four"
      -- in a file
      put the tempName into sFile
      save stack kStack as sFile
      TestAssertIs "id" && tId & ": it is saved", the result, empty
      delete stack kStack
      TestAssertIs "id" && tId & ": the saved stack opens", the short name of stack sFile, kStack
      set the defaultStack to kStack
      TestAssertIs "id" && tId & ": saved with it", the short id of card 2, tId
      _TestTheCardsHoldTheirOwn "id" && tId && "from a file"
      -- (looked at from the card itself, and saved once more without that)
      go card 2
      wait 0 milliseconds with messages
      _TestTheCardsHoldTheirOwn "id" && tId && "from a file, shown"
      save stack kStack
      delete stack kStack
      get the short name of stack sFile
      save stack kStack
      delete stack kStack
      TestAssertIs "id" && tId & ": saved again", the short name of stack sFile, kStack
      set the defaultStack to kStack
      _TestTheCardsHoldTheirOwn "id" && tId && "from a file saved again"
      set the id of card 2 to tSmall
      wait 0 milliseconds with messages
      _TestTheCardsHoldTheirOwn "id" && tId && "and a small one again"
      add 1 to tSmall
      -- (the stack is a new one now)
      set the filename of stack kStack to empty
      delete file sFile
      put empty into sFile
   end repeat
end TestACardWithAVeryLargeId

-- The styles, too, and in the older file formats
on TestStyledTextOfACardWithAVeryLargeId
   local tFormat, tText, tField
   set the defaultStack to kStack
   go card 2
   set the id of card 2 to 3000000000
   put "the htmlText of field" && quote & "Own" & quote && "of card 2 of stack" && quote & kStack & quote into tField
   set the htmlText of field "Own" of card 2 to "<p>one <b>two</b></p>" & return & "<p>three</p>"
   put value(tField) into tText
   TestAssert "it has styles", "<b>two</b>" is in tText
   repeat for each item tFormat in "2.7,5.5,7.0,8.1"
      put the tempName into sFile
      save stack kStack as sFile with format tFormat
      TestAssertIs "format" && tFormat & ": it is saved", the result, empty
      delete stack kStack
      TestAssertIs "format" && tFormat & ": it opens", the short name of stack sFile, kStack
      set the defaultStack to kStack
      TestAssertIs "format" && tFormat & ": the text", value(tField), tText
      TestAssertIs "format" && tFormat & ": of another card", the text of field "Own" of card 3, "Text 3"
      set the filename of stack kStack to empty
      delete file sFile
      put empty into sFile
   end repeat
end TestStyledTextOfACardWithAVeryLargeId

-- Two cards with ids that are the same but for the highest bit: each has its own text. In a file there is no
-- room for both, and the smaller one keeps its own
on TestTwoCardsThatDifferInTheHighestBit
   local tCard
   set the defaultStack to kStack
   go card 2
   set the id of card 3 to the short id of card 2 + 2147483648
   repeat for each item tCard in "1,2,3"
      go card tCard
      _TestTheCardsHoldTheirOwn "on card" && tCard
   end repeat
   put the tempName into sFile
   save stack kStack as sFile
   delete stack kStack
   TestAssertIs "it opens", the short name of stack sFile, kStack
   set the defaultStack to kStack
   TestAssertIs "the first card's text", the text of field "Own" of card 1, "Text 1"
   TestAssertIs "the second card's text", the text of field "Own" of card 2, "Text 2"
   TestAssert "the third card does not show that of the second", the text of field "Own" of card 3 is not "Text 2"
   set the filename of stack kStack to empty
end TestTwoCardsThatDifferInTheHighestBit

-- The fields and buttons keep what they held for a card that was deleted. A card that gets its id showed that in place of
-- its own (when it had not been shown since)
on TestTheIdOfACardThatWasDeleted
   local tOld, tCard
   set the defaultStack to kStack
   go card 3
   create card "Four"
   set the text of field "Own" to "Text 4"
   repeat for each item tCard in "4,1,3,2"
      go card tCard
      wait 0 milliseconds with messages
   end repeat
   put the short id of card 2 into tOld
   delete card 2
   TestAssertIs "before", the text of field "Own" of card "Four" && the hilite of button "Check" of card "Four", "Text 4 false"
   set the id of card "Four" to tOld
   TestAssertIs "with its id", the text of field "Own" of card "Four" && the hilite of button "Check" of card "Four", "Text 4 false"
   go card "Four"
   wait 0 milliseconds with messages
   TestAssertIs "shown", the text of field "Own" of card "Four" && the hilite of button "Check" of card "Four", "Text 4 false"
   TestAssertIs "the first card", the text of field "Own" of card 1 && the hilite of button "Check" of card 1, "Text 1 false"
   TestAssertIs "the third card", the text of field "Own" of card "Three" && the hilite of button "Check" of card "Three", "Text 3 false"
   -- (and a button that is hilited, where the one that is gone was not)
   set the hilite of button "Check" of card "Four" to true
   go card "Three"
   go card 1
   put the short id of card "Three" into tOld
   delete card "Three"
   set the id of card "Four" to tOld
   TestAssertIs "once more", the text of field "Own" of card "Four" && the hilite of button "Check" of card "Four", "Text 4 true"
end TestTheIdOfACardThatWasDeleted

-- (nor does a new card that was not shown yet)
on TestANewCardWithTheIdOfADeletedOne
   local tOld
   set the defaultStack to kStack
   go card 2
   put the short id of card 2 into tOld
   delete card 2
   close stack kStack
   set the defaultStack to kStack
   create card "New"
   set the id of card "New" to tOld
   TestAssertIs "it is empty", the text of field "Own" of card "New", empty
   TestAssertIs "and not hilited", the hilite of button "Check" of card "New", false
   TestAssertIs "the first card's text", the text of field "Own" of card 1, "Text 1"
   TestAssertIs "the third card's", the text of field "Own" of card "Three", "Text 3"
end TestANewCardWithTheIdOfADeletedOne

-- Which groups are on more than one card is found out by their ids when a stack opens. With ids that are further apart
-- than 2147483647 some were not found, and were taken for shared ones
on TestGroupsWithIdsThatAreFarApart
   local tGroup, tIds
   set the defaultStack to kStack
   go card 1
   put "262539000,4163015000,1185255000,2590814000,104196000" into tIds
   repeat with tGroup = 1 to 5
      create group "Group" && tGroup
      create button "In" && tGroup in group ("Group" && tGroup)
      set the id of group ("Group" && tGroup) to item tGroup of tIds
   end repeat
   put the tempName into sFile
   save stack kStack as sFile
   delete stack kStack
   TestAssertIs "it opens", the short name of stack sFile, kStack
   set the defaultStack to kStack
   repeat with tGroup = 1 to 5
      TestAssertIs "group" && tGroup, the short id of group ("Group" && tGroup) && the sharedBehavior of group ("Group" && tGroup), \
            item tGroup of tIds && false
   end repeat
   TestAssertIs "the one on three cards", the sharedBehavior of group "Shared", true
   set the filename of stack kStack to empty
end TestGroupsWithIdsThatAreFarApart
