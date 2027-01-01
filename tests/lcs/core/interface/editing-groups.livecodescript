script "CoreInterfaceEditingGroups"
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
While a group is edited ("start editing group 1"), its stack shows a card that is there only for
that, and the stack's own cards wait until it ends. These tests do something to the own cards in
the meantime.
*/

on TestSetup
   lock messages
   create invisible stack "EditGroups"
   set the defaultStack to "EditGroups"
   set the name of this card to "One"
   create group "Group"
   create button "Inside" in group "Group"
   create button "Outside"
   create card "Two"
   create card "Three"
   create invisible stack "EditOther"
   set the name of card 1 of stack "EditOther" to "Other"
   create button "Guest" in card 1 of stack "EditOther"
   create group "Guests" in card 1 of stack "EditOther"
   set the defaultStack to "EditGroups"
   go card "One"
   unlock messages
end TestSetup

on TestTeardown
   lock messages
   set the defaultStack to the short name of me
   if there is a stack "EditOther" then delete stack "EditOther"
   if there is a stack "EditGroups" then delete stack "EditGroups"
   unlock messages
end TestTeardown

private function _Cards
   local tNames, tCard
   repeat with tCard = 1 to the number of cards of stack "EditGroups"
      put the short name of card tCard of stack "EditGroups" & comma after tNames
   end repeat
   delete the last char of tNames
   return tNames
end _Cards

private function _Controls pCard
   local tNames, tControl
   repeat with tControl = 1 to the number of controls of card pCard of stack "EditGroups"
      put the short name of control tControl of card pCard of stack "EditGroups" & comma after tNames
   end repeat
   delete the last char of tNames
   return tNames
end _Controls

-- (The clone came among the card that is there for the editing, and both were gone when that ended:
-- the next that asked for a card of the stack ended the engine)
on TestACardOfAnotherStackIsCloned
   set the defaultStack to "EditGroups"
   start editing group "Group" of card "One"
   clone card 1 of stack "EditOther"
   TestAssertIs "it comes after the card that the stack was at", _Cards(), "One,Other,Two,Three"
   TestAssertIs "the stack is at it", the short name of this card, "Other"
   TestAssertIs "its controls are on it", _Controls("Other"), "Guest,Guests"
   TestAssertIs "what was edited has what it had", _Controls("One"), "Group,Inside,Outside"
   TestAssertIs "and the other stack too", the number of controls of card 1 of stack "EditOther", 2
end TestACardOfAnotherStackIsCloned

on TestACardOfTheStackIsCloned
   set the defaultStack to "EditGroups"
   start editing group "Group" of card "One"
   clone card "Three"
   TestAssertIs "it comes after the card that the stack was at", _Cards(), "One,Three,Two,Three"
   TestAssertIs "what was edited has what it had", _Controls("One"), "Group,Inside,Outside"
end TestACardOfTheStackIsCloned

-- (The card was gone when the editing ended)
on TestACardGetsAnotherNumber
   set the defaultStack to "EditGroups"
   start editing group "Group" of card "One"
   set the layer of card "Three" to 1
   stop editing
   TestAssertIs "the last is the first", _Cards(), "Three,One,Two"

   start editing group "Group" of card "One"
   set the number of card "Three" to 99
   stop editing
   TestAssertIs "the first is the last", _Cards(), "One,Two,Three"

   start editing group "Group" of card "One"
   set the layer of card "One" to 2
   set the layer of this card to 3
   stop editing
   TestAssertIs "the one that the group is on has another place, and the one for the editing has none", _Cards(), "Two,One,Three"
   TestAssertIs "what was edited has what it had", _Controls("One"), "Group,Inside,Outside"
end TestACardGetsAnotherNumber

-- (The engine looked for ever for a card that was not there)
on TestTheCurrentCard
   set the defaultStack to "EditGroups"
   start editing group "Group" of card "One"
   set the currentCard of stack "EditGroups" to "Nowhere"
   set the currentCard of stack "EditGroups" to 99
   stop editing
   TestAssertIs "a card that is not there", the currentCard of stack "EditGroups", "One"

   start editing group "Group" of card "One"
   set the currentCard of stack "EditGroups" to "Three"
   TestAssertIs "one that is", the currentCard of stack "EditGroups", "Three"
   TestAssertIs "all are there", _Cards(), "One,Two,Three"
end TestTheCurrentCard

-- (The group was put into itself, and the engine ended as soon as the editing did)
on _RelayerTheGroup
   set the defaultStack to "EditGroups"
   relayer this background after button "Inside"
end _RelayerTheGroup

on _RelayerTheGroupThatItIsIn
   set the defaultStack to "EditGroups"
   relayer background "Around" to front of this card
end _RelayerTheGroupThatItIsIn

on _GroupTheEditedGroup
   set the defaultStack to "EditGroups"
   group group "Group" of card "One" and button "Outside" of card "One"
end _GroupTheEditedGroup

on TestTheGroupIsNotGroupedInItself
   set the defaultStack to "EditGroups"
   start editing group "Group" of card "One"
   TestAssertThrow "the group that is edited can't be grouped among what is in it", "_GroupTheEditedGroup", the long id of me, "EE_GROUP_NOTGROUPABLE"
   set the defaultStack to "EditGroups"
   TestAssertIs "nothing is grouped", the number of controls of this card, 1
   stop editing
   TestAssertIs "and all is where it was", _Controls("One"), "Group,Inside,Outside"
end TestTheGroupIsNotGroupedInItself

on TestTheGroupIsNotMovedIntoItself
   set the defaultStack to "EditGroups"
   -- (the stack is at another card: on its own the two would not be on the same card)
   go card "Three"
   start editing group "Group" of card "One"
   TestAssertThrow "the group after what is in it", "_RelayerTheGroup", the long id of me, "EE_RELAYER_ILLEGALMOVE"
   set the defaultStack to "EditGroups"
   stop editing
   TestAssertIs "what was edited has what it had", _Controls("One"), "Group,Inside,Outside"

   go card "One"
   create group "Around"
   relayer group "Group" to front of group "Around"
   TestAssertIs "a group in a group", _Controls("One"), "Outside,Around,Group,Inside"
   go card "Three"
   start editing group "Group" of card "One"
   TestAssertThrow "the group around it", "_RelayerTheGroupThatItIsIn", the long id of me, "EE_RELAYER_ILLEGALMOVE"
   set the defaultStack to "EditGroups"
   stop editing
   TestAssertIs "both have what they had", _Controls("One"), "Outside,Around,Group,Inside"

   -- what is in it still moves
   start editing group "Group" of card "One"
   create button "Second"
   relayer button "Second" before button "Inside"
   stop editing
   TestAssertIs "what is in it has another place", _Controls("One"), "Outside,Around,Group,Second,Inside"
end TestTheGroupIsNotMovedIntoItself

private command _MakeBackground
   create group "Back" in card "Two" of stack "EditGroups"
   create button "InBack" in group "Back" of card "Two" of stack "EditGroups"
   set the backgroundBehavior of group "Back" of card "Two" of stack "EditGroups" to true
end _MakeBackground

-- (A background that was on no other card had the card that is there for the editing for its owner,
-- also when that was gone: the next that asked for the owner had an error, and it could not be
-- deleted)
on TestABackgroundIsPlacedWithWhatIsEdited
   set the defaultStack to "EditGroups"
   _MakeBackground
   start editing group "Group" of card "One"
   place background "Back" onto this card
   TestAssertIs "it is there with what is edited", the number of controls of this card, 3
   stop editing
   TestAssertIs "but not in the group", _Controls("One"), "Group,Inside,Outside"
   TestAssertIs "and it is where it was", _Controls("Two"), "Back,InBack"

   remove background "Back" from card "Two"
   start editing group "Group" of card "One"
   place background "Back" onto this card
   stop editing
   TestAssertIs "one that was on no card is on none", _Controls("One") & "/" & _Controls("Two"), "Group,Inside,Outside/"
   TestAssertIs "it is the stack's", the short name of the owner of background "Back", "EditGroups"
   delete background "Back"
   TestAssert "and it can be deleted", there is not a background "Back"
end TestABackgroundIsPlacedWithWhatIsEdited

on TestThePlacedBackgroundIsUngrouped
   set the defaultStack to "EditGroups"
   _MakeBackground
   remove background "Back" from card "Two"
   start editing group "Group" of card "One"
   place background "Back" onto this card
   ungroup background "Back"
   stop editing
   TestAssertIs "what was in it is in the group that was edited", _Controls("One"), "Group,Inside,InBack,Outside"
   TestAssertIs "and is its", the short name of the owner of button "InBack" of card "One", "Group"
end TestThePlacedBackgroundIsUngrouped

-- (It was among what is in it, and the engine ended when it was ungrouped there)
on TestTheGroupIsPlacedIntoItself
   set the defaultStack to "EditGroups"
   go card "Three"
   start editing group "Group" of card "One"
   place this background onto this card
   TestAssertIs "it is not among what is in it", the number of controls of this card, 1
   ungroup group "Group" of card "One"
   stop editing
   TestAssertIs "what was edited has what it had", _Controls("One"), "Group,Inside,Outside"
   go card "One"
   TestAssertIs "also when its card is open", _Controls("One"), "Group,Inside,Outside"
end TestTheGroupIsPlacedIntoItself

-- (The button stayed on the card and was in the new group, too, and then the new group was empty)
on TestAControlOfTheCardIsGrouped
   set the defaultStack to "EditGroups"
   start editing group "Group" of card "One"
   group button "Outside" of card "One"
   set the name of it to "New"
   TestAssertIs "the group is there with what is edited", the number of controls of this card, 3
   TestAssertIs "with the button", the short name of the owner of button "Outside" of this card, "New"
   TestAssert "around it", the loc of button "Outside" of this card is within the rect of group "New" of this card
   stop editing
   TestAssertIs "it is in the group that was edited", _Controls("One"), "Group,Inside,New,Outside"
   TestAssertIs "the group is its", the short name of the owner of group "New" of card "One", "Group"
   TestAssertIs "and the button is the new one's", the short name of the owner of button "Outside" of card "One", "New"

   start editing group "Group" of card "One"
   group button "Inside" of this card and group "New" of this card
   set the name of it to "Newer"
   stop editing
   TestAssertIs "what is in the group is grouped there, as before", _Controls("One"), "Group,Newer,Inside,New,Outside"
   start editing group "Group" of card "One"
   ungroup group "Newer" of this card
   ungroup group "New" of this card
   stop editing
   TestAssertIs "and ungrouped", _Controls("One"), "Group,Inside,Outside"
   TestAssertIs "with its owner", the short name of the owner of button "Outside" of card "One", "Group"
end TestAControlOfTheCardIsGrouped
