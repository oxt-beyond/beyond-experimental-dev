script "CoreInterfaceSharedGroups"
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

// A group that several cards share is one object, and each of the cards names it. These
// tests take such groups apart, put them into others and delete them, on a card that is
// open and on one that is not, and see that no card goes on to show what is gone. Many of
// them ended the engine, or damaged its lists so that it ended later.

local sRelayerGroupedControls

on TestSetup
	-- (In a web page all the tests run in one engine, and it is what another one set it to)
	put the relayerGroupedControls into sRelayerGroupedControls
	set the relayerGroupedControls to false
end TestSetup

private command _Start
	create stack "Shared"
	set the defaultStack to "Shared"
	go stack "Shared"
	repeat 2 times
		create card
	end repeat
	go card 1 of stack "Shared"
	_UseUpUngrouped
end _Start

// The group command uses the groups first that were ungrouped before, also in another test: in a
// web page all of them run in one engine. A group that it makes is like the templateGroup
private command _UseUpUngrouped
	local tIsNew
	set the uIsNew of the templateGroup to true
	repeat until tIsNew is true
		create button "x"
		group button "x"
		put the uIsNew of the owner of button "x" into tIsNew
		delete the owner of button "x"
	end repeat
	reset the templateGroup
end _UseUpUngrouped

on TestTeardown
	set the relayerGroupedControls to sRelayerGroupedControls
	if there is a stack "Shared" then
		delete stack "Shared"
	end if
end TestTeardown

// The names of the controls of a card, by layer, those of a group in brackets
private function _Names pCard
	local tNames, tControl, tCount, tDepth, tOwner
	put the number of controls of card pCard into tCount
	repeat with tControl = 1 to tCount
		put the short name of control tControl of card pCard & space after tNames
	end repeat
	return word 1 to -1 of tNames
end _Names

private command _SharedGroup pName, pCards
	local tCard
	create group pName in card (item 1 of pCards)
	create button (pName & "1") in group pName of card (item 1 of pCards)
	repeat for each item tCard in item 2 to -1 of pCards
		place group pName of card (item 1 of pCards) onto card tCard
	end repeat
	// (A card that was open once goes on to name a group that is taken apart. One that
	// was not forgets it)
	repeat for each item tCard in pCards
		go card tCard
	end repeat
	go card (item 1 of pCards)
end _SharedGroup

// An ungrouped group waits for the next one that is made, and the other cards that it was
// on go on to name it
on TestUngroupedGroupIsDeletedFromAnotherCard
	_Start
	_SharedGroup "bg", "1,2"
	ungroup group "bg"
	TestAssert "what was in it is on the card", _Names(1) is "bg1"
	TestAssert "the other card has it, with nothing in it", _Names(2) is "bg"
	delete group "bg" of card 2
	TestAssert "it can be deleted from there", _Names(2) is empty
	create button "x"
	group button "bg1" and button "x"
	TestAssert "the next group is a new one", the short name of group 1 is not "bg"
	TestAssert "and has the two in it", the number of controls of group 1 is 2
	TestAssert "and is on this card alone", _Names(2) is empty
	go card 2
	go card 1
	TestAssert "also after going there and back", the number of controls of group 1 is 2
end TestUngroupedGroupIsDeletedFromAnotherCard

on TestUngroupedGroupComesBackToAnotherCard
	_Start
	_SharedGroup "bg", "1,2"
	ungroup group "bg"
	go card 2
	create button "x"
	create button "y"
	group button "x" and button "y"
	TestAssert "the group comes back on the card that still had it", the short name of group 1 is "bg"
	TestAssert "and is on it once", the number of groups of card 2 is 1
	TestAssert "with what it has now", _Names(2) is "bg x y"
	delete group "bg"
	TestAssert "and goes from it", _Names(2) is empty
	go card 1
	go card 2
	TestAssert "for good", _Names(2) is empty
end TestUngroupedGroupComesBackToAnotherCard

on TestUngroupedGroupGetsAnotherControl
	local tFile
	_Start
	_SharedGroup "bg", "1,2"
	ungroup group "bg"
	create button "late" in group "bg" of card 2
	TestAssert "it has it", _Names(2) is "bg late"
	create button "x"
	group button "bg1" and button "x"
	TestAssert "the next group is another", the number of controls of group 1 of card 1 is 2
	TestAssert "and leaves it that", _Names(2) is "bg late"
	put the tempName into tFile
	save stack "Shared" as tFile
	delete stack "Shared"
	go stack tFile
	TestAssert "it is saved with the stack", _Names(2) is "bg late"
	delete stack "Shared"
	delete file tFile
end TestUngroupedGroupGetsAnotherControl

on TestUngroupedGroupGoesToAnotherStack
	_Start
	_SharedGroup "bg", "1,2,3"
	ungroup group "bg"
	create stack "Shared 2"
	set the defaultStack to "Shared 2"
	create button "x"
	create button "y"
	group button "x" and button "y"
	TestAssert "it can be the next group of another stack", the number of controls of group 1 is 2
	set the defaultStack to "Shared"
	TestAssert "the cards that it was on do not have it any more", _Names(2) & _Names(3) is empty
	go card 2
	TestAssert "nor when they open", _Names(2) is empty
	delete stack "Shared 2"
	go card 3
	TestAssert "nor when that stack is gone", _Names(3) is empty
end TestUngroupedGroupGoesToAnotherStack

on TestUngroupedGroupIsNotInACopyOfTheStack
	_Start
	_SharedGroup "bg", "1,2,3"
	ungroup group "bg"
	clone stack "Shared"
	set the defaultStack to "Copy of Shared"
	TestAssertIs "what was in it is on the card", _Names(1), "bg1"
	TestAssertIs "the other cards do not have it", _Names(2) & _Names(3), empty
	go card 2 of stack "Copy of Shared"
	TestAssertIs "nor when they open", _Names(2), empty
	set the defaultStack to "Shared"
	delete stack "Copy of Shared"
	TestAssertIs "the cards of the stack itself still have it", _Names(2) && _Names(3), "bg bg"
end TestUngroupedGroupIsNotInACopyOfTheStack

// Made the group of one card, it is given to another one all the same
on TestUngroupedGroupIsMadeNotShared
	_Start
	_SharedGroup "bg", "1,2"
	ungroup group "bg"
	set the sharedBehavior of group "bg" of card 2 to false
	go card 3
	create button "a"
	group button "a"
	TestAssert "it is on both cards", _Names(2) is "bg a" and _Names(3) is "bg a"
	TestAssert "so it is a shared one again", the sharedBehavior of group "bg" of card 3
end TestUngroupedGroupIsMadeNotShared

on TestUngroupTwice
	_Start
	_SharedGroup "bg", "1,2,3"
	_SharedGroup "top", "1,2"
	ungroup group "bg"
	ungroup group "top"
	go card 2
	ungroup group "bg"
	ungroup group "top"
	TestAssert "a group that is ungrouped on a second card leaves it", _Names(2) is empty
	TestAssert "and stays on the third", _Names(3) is "bg"
	create button "x"
	create button "y"
	group button "x"
	group button "y"
	TestAssertIs "both can be used again", _Names(2), "bg y top x"
end TestUngroupTwice

on TestCardIsDeletedAfterItsGroupWasRemoved
	local tError
	_Start
	create group "g" in card 2
	remove group "g" of card 2 from card 2
	delete card 2
	try
		delete stack "Shared"
	catch tError
	end try
	TestAssert "the stack can be deleted", tError is empty
	TestAssert "and is", there is no stack "Shared"
end TestCardIsDeletedAfterItsGroupWasRemoved

on TestGroupOfAControlThatIsNamedTwice
	_Start
	repeat for each item tName in "a,b,c,d,e,f"
		create button tName
	end repeat
	group button "a" and button "b" and button "a"
	TestAssert "it has each of them", the number of controls of group 1 is 2
	TestAssert "and nothing is lost", the number of buttons of this card is 6
	select button "c" and button "d" and button "c"
	group
	TestAssert "so with what is selected", the number of buttons of group 2 is 2
	TestAssert "and nothing is lost of it", the number of buttons of this card is 6
	select button "e" and button "e"
	delete button "e"
	delete
	TestAssert "one that is selected twice can be deleted twice", the number of buttons of this card is 5
end TestGroupOfAControlThatIsNamedTwice

// relayer can put a shared group into another group. The other cards still have it
on TestSharedGroupInAGroup
	_Start
	_SharedGroup "bg", "1,2"
	create group "box"
	create button "in" in group "box"
	relayer group "bg" to front of group "box"
	TestAssert "it is in the group", _Names(1) is "box in bg bg1"
	TestAssert "and on the other card", _Names(2) is "bg bg1"
	go card 2
	TestAssert "also when that is open", _Names(2) is "bg bg1"
	go card 1
	TestAssert "and it is still in the group", the short name of the owner of group "bg" is "box"
	go card 2
	delete group "box" of card 1
	TestAssert "it goes with the group", _Names(1) is empty
	TestAssert "from the open card, too", _Names(2) is empty
	create button "x"
	TestAssert "which is as good as before", _Names(2) is "x"
end TestSharedGroupInAGroup

on TestSharedGroupInAGroupOfACardThatGoes
	_Start
	_SharedGroup "bg", "1,2"
	create group "box"
	create button "in" in group "box"
	relayer group "bg" to back of group "box"
	go card 2
	delete card 1
	TestAssert "it goes with the card", _Names(1) is empty
	create button "x"
	create button "y"
	set the layer of button "y" to 1
	TestAssert "and the open card is as good as before", _Names(1) is "y x"
end TestSharedGroupInAGroupOfACardThatGoes

// An ungrouped group that a card still has can be the next one that is made in another
// group of the same card. The card has it twice then
on TestCardOfAGroupAndOfOneThatIsInItGoes
	_Start
	create group "box"
	create group "inner" in group "box"
	create button "in" in group "inner"
	_SharedGroup "bg", "1,2"
	go card 2
	ungroup group "bg"
	go card 1
	start editing group "inner"
	group button "in"
	stop editing
	TestAssert "the card has both", _Names(1) is "box inner bg in bg in"
	go card 2
	delete card 1
	TestAssert "they go with the card", _Names(1) is "bg1"
	create button "x"
	TestAssert "and the open card is as good as before", _Names(1) is "bg1 x"
end TestCardOfAGroupAndOfOneThatIsInItGoes

on TestSharedGroupComesOutOfAGroup
	_Start
	_SharedGroup "bg", "1,2"
	create group "box"
	create button "in" in group "box"
	relayer group "bg" to back of group "box"
	go card 2
	create button "x"
	set the layer of group "bg" to 3
	TestAssert "it can go to another layer of the other card", _Names(2) is "x bg bg1"
	TestAssert "and is not in the group any more", _Names(1) is "box in"
	go card 1
	TestAssert "also when that is open", _Names(1) is "box in"
	go card 2
	ungroup group "bg"
	TestAssert "and it can be ungrouped", _Names(2) is "x bg1"
end TestSharedGroupComesOutOfAGroup

on TestSharedGroupIsUngroupedWhileInAGroup
	_Start
	_SharedGroup "bg", "1,2"
	create group "box"
	relayer group "bg" to front of group "box"
	create button "in" in group "box"
	go card 2
	ungroup group "bg"
	TestAssert "what was in it is on the card", _Names(2) is "bg1"
	TestAssert "and nothing of it is in the group", _Names(1) is "box in"
	go card 1
	TestAssert "nor when that is open", _Names(1) is "box in"
end TestSharedGroupIsUngroupedWhileInAGroup

on TestGroupsThatWouldHoldEachOther
	local tError
	_Start
	_SharedGroup "one", "1,2"
	_SharedGroup "two", "1,2"
	relayer group "one" to front of group "two"
	go card 2
	get the number of controls of group "one"
	try
		relayer group "two" to front of group "one"
	catch tError
	end try
	TestAssert "a group is not put into one that it holds", TestErrorMatches(tError, "EE_RELAYER_ILLEGALMOVE")
	TestAssert "though the card shows both", _Names(2) contains "two21" is false and _Names(2) contains "two"
	delete group "two"
	TestAssert "both go when the outer one does", _Names(1) & _Names(2) is empty
end TestGroupsThatWouldHoldEachOther

on TestSharedBehaviorOfAGroupInAGroup
	local tError
	_Start
	_SharedGroup "bg", "1,2"
	create group "box"
	relayer group "bg" to front of group "box"
	try
		set the sharedBehavior of group "bg" to true
	catch tError
	end try
	TestAssert "it cannot be shared by a script", TestErrorMatches(tError, "EE_GROUP_CANNOTBEBGORSHARED")
	put empty into tError
	try
		set the sharedBehavior of group "bg" of card 2 to false
	catch tError
	end try
	TestAssert "nor be the group of one card, for it is in two places", \
			TestErrorMatches(tError, "EE_GROUP_CANNOTBENONSHARED")
	go card 2
	delete group "box" of card 1
	TestAssert "it goes with the group", _Names(2) is empty
end TestSharedBehaviorOfAGroupInAGroup

// A card that is not open can have a group that the open card has as well
on TestControlGoesIntoASharedGroupOfAnotherCard
	local tBefore, tAfter
	_Start
	_SharedGroup "bg", "1,2"
	create graphic "r" in card 2
	set the style of graphic "r" of card 2 to "rectangle"
	set the filled of graphic "r" of card 2 to true
	set the backgroundColor of graphic "r" of card 2 to "red"
	set the rect of graphic "r" of card 2 to 10,10,60,60
	export snapshot from this card to tBefore as PNG
	relayer graphic "r" of card 2 to front of group "bg" of card 2
	TestAssert "it is on both cards", _Names(1) is "bg bg1 r" and _Names(2) is "bg bg1 r"
	export snapshot from this card to tAfter as PNG
	TestAssert "and the open one shows it", tAfter is not tBefore
	hide graphic "r"
	export snapshot from this card to tAfter as PNG
	TestAssert "until it is hidden", tAfter is tBefore
	show graphic "r"
	relayer graphic "r" of card 2 before group "bg" of card 2
	TestAssert "it can go out again", _Names(1) is "bg bg1" and _Names(2) is "r bg bg1"
	export snapshot from this card to tAfter as PNG
	TestAssert "and the open card does not show it any more", tAfter is tBefore
end TestControlGoesIntoASharedGroupOfAnotherCard

// While a group is edited, the stack shows a card with what is in the group, which has the
// number and the id of the card that was open
on TestOtherCardsWhileAGroupIsEdited
	local tError
	_Start
	create button "a"
	create button "b"
	create group "g"
	create button "g1" in group "g"
	create button "g2" in group "g"
	create button "c" in card 2
	go card 1
	start editing group "g"
	TestAssert "the card has what is in the group", the number of controls of this card is 2
	TestAssert "and card 1 what is on it", the short name of button 1 of card 1 is "a"
	relayer button "a" of card 1 after button "b" of card 1
	TestAssert "a control of that card can change its layer", the short name of button 1 of card 1 is "b"
	relayer button "g1" after button "g2"
	TestAssert "and so can one of the group", the short name of button 1 of this card is "g2"
	try
		relayer button "g1" after button "a" of card 1
	catch tError
	end try
	TestAssert "but one does not go to the other's card", TestErrorMatches(tError, "EE_RELAYER_CARDNOTSAME")
	create button "d" in card 2
	create button "e" in card 3
	TestAssert "other cards can get controls", _Names(2) is "c d" and _Names(3) is "e"
	stop editing
	TestAssert "the card is back", _Names(1) is "b a g g2 g1"
	TestAssert "and the others are what they were", _Names(2) is "c d" and _Names(3) is "e"
end TestOtherCardsWhileAGroupIsEdited

on TestGroupIsRemovedWhileAGroupIsEdited
	local tId
	_Start
	_SharedGroup "bg", "2,3"
	go card 1
	create group "g"
	create button "g1" in group "g"
	create group "g2" in group "g"
	create button "g3" in group "g2"
	start editing group "g"
	place group "bg" of card 2 onto this card
	put the short id of group "g2" into tId
	remove group "g2" from this card
	stop editing
	TestAssert "the group has what was on its card", _Names(1) is "g g1"
	TestAssert "the other cards have theirs", _Names(2) is "bg bg1" and _Names(3) is "bg bg1"
	place group id tId of stack "Shared" onto card 1
	TestAssert "and the one that was removed is one of the stack's", _Names(1) is "g g1 g2 g3"
end TestGroupIsRemovedWhileAGroupIsEdited

// The other cards do not lose a shared group that is in another one, or that is in none
on TestGroupWithNothingInItIsEdited
	local tError
	_Start
	_SharedGroup "bg", "1,2"
	_SharedGroup "plain", "1,2"
	create group "inner" in group "bg"
	create group "box"
	relayer group "bg" to back of group "box"
	start editing group "inner"
	TestAssert "the other card has what it had", _Names(2) is "bg bg1 inner plain plain1"
	create button "new"
	stop editing
	TestAssert "and what the group has now", _Names(2) is "bg bg1 inner new plain plain1"
	go card 2
	TestAssert "also when it is open", _Names(2) is "bg bg1 inner new plain plain1"
	go card 1
	delete card 2
	TestAssert "it is still in the group", _Names(1) is "plain plain1 box bg bg1 inner new"
	delete card 1
	set the defaultStack to the short name of me
	try
		delete stack "Shared"
	catch tError
	end try
	TestAssert "and the stack can be deleted", tError is empty and there is no stack "Shared"
end TestGroupWithNothingInItIsEdited

// A card that is pasted comes after the one that the stack is at. While a group is edited, the
// current one is there for the editing only, and the engine hung when a card came after that
on TestCardIsPastedWhileAGroupIsEdited
	-- (The engine keeps nothing on a clipboard on Android)
	TestSkipIf "platform", "android"
	_Start
	_SharedGroup "bg", "1,2"
	create button "a" in card 2
	lock the clipboard
	copy card 2 of stack "Shared"
	start editing group "bg"
	paste
	unlock the clipboard
	TestAssert "the stack has it", the number of cards is 4
	TestAssert "after the card that was shown", the number of this card is 2
	TestAssert "with what is on it", _Names(2) is "bg bg1 a"
	TestAssert "the others are what they were", _Names(1) is "bg bg1" and _Names(3) is "bg bg1 a" and _Names(4) is empty
	go card 1
	TestAssert "and the stack goes to them", the number of this card is 1
end TestCardIsPastedWhileAGroupIsEdited

on TestEditedGroupDoesNotGoIntoItself
	local tError, tInner
	_Start
	create group "g"
	create button "g1" in group "g"
	create group "h"
	create button "h1" in group "h"
	set the relayerGroupedControls to true
	relayer group "g" to back of group "h"
	start editing group "g"
	repeat for each item tInner in "g,h"
		put empty into tError
		try
			set the layer of group tInner of card 1 to 2
		catch tError
		end try
		TestAssert "group" && tInner && "stays where it is", TestErrorMatches(tError, "EE_OBJECT_BADRELAYER")
	end repeat
	stop editing
	TestAssert "and so does what is in them", _Names(1) is "h g g1 h1"
end TestEditedGroupDoesNotGoIntoItself

private command _RelayerFails pWhat, pWhere
	local tError
	try
		do "relayer" && pWhat && pWhere
	catch tError
	end try
	TestAssert pWhat && "has no place" && pWhere, TestErrorMatches(tError, "EE_RELAYER_CARDNOTSAME")
end _RelayerFails

// The stack is at another card than the group, which was looked for on the stack's card.
// Behind it there was no place then, and the engine ended
on TestRelayerBesideAGroupOfAnotherCard
	_Start
	_SharedGroup "bg", "1"
	create button "a"
	create button "b" in card 3
	go card 3
	relayer button "b" after background "bg"
	TestAssertIs "it comes to the card of the group, after it", _Names(1), "bg bg1 b a"
	TestAssertIs "and from its own", _Names(3), empty
	create button "c"
	relayer button "c" before background "bg"
	TestAssertIs "also before it", _Names(1), "c bg bg1 b a"
	relayer background "bg" after background "bg"
	TestAssertIs "the group itself stays where it is", _Names(1), "c bg bg1 b a"
	go card 1
	TestAssertIs "the card is what it was when it is open", _Names(1), "c bg bg1 b a"
end TestRelayerBesideAGroupOfAnotherCard

// A background can be on no card: then it is with the stack alone
private command _BackgroundOnNoCard
	go card 2
	create group "gone"
	create button "gone1" in group "gone"
	set the backgroundBehavior of group "gone" to true
	remove group "gone" from card 2
end _BackgroundOnNoCard

on TestRelayerWithABackgroundOnNoCard
	local tCard, tWhere
	_Start
	create group "bg"
	create button "bg1" in group "bg"
	create button "a"
	repeat for each item tCard in "1,3"
		_BackgroundOnNoCard
		go card tCard
		// (The button was gone from its card)
		repeat for each item tWhere in "before,after"
			_RelayerFails "button" && quote & "a" & quote && "of card 1", tWhere && "background" && quote & "gone" & quote
			_RelayerFails "background" && quote & "gone" & quote, tWhere && "background" && quote & "gone" & quote
		end repeat
		TestAssertIs "the card is what it was, at card" && tCard, _Names(1), "bg bg1 a"

		relayer background "gone" after background "bg"
		TestAssertIs "it can come to a card, at card" && tCard, _Names(1), "bg bg1 gone gone1 a"
		delete group "gone" of card 1
		TestAssertIs "and be deleted there, at card" && tCard, _Names(1), "bg bg1 a"

		_BackgroundOnNoCard
		go card tCard
		relayer background "gone" to front of background "bg"
		TestAssertIs "or into a group, at card" && tCard, _Names(1), "bg bg1 gone gone1 a"
		TestAssertIs "which has it then, at card" && tCard, the short name of the owner of button "gone1" of card 1, "gone"
		delete background "gone"
		TestAssertIs "until it is deleted, at card" && tCard, _Names(1), "bg bg1 a"
	end repeat
end TestRelayerWithABackgroundOnNoCard

// Another card goes on to name a group that is ungrouped, and is saved like that. When the
// stack comes from its file there is no such group
on TestCardThatNamesAGroupThatIsNotInTheFile
	local tFile
	_Start
	_SharedGroup "bg", "1,2"
	create button "a" in card 2
	set the rect of button "a" of card 2 to 10,20,110,45
	ungroup group "bg"
	put the tempName into tFile
	save stack "Shared" as tFile
	delete stack "Shared"
	go stack tFile
	set the defaultStack to "Shared"
	TestAssertIs "its size is that of what it has", the formattedRect of card 2, "10,20,110,45"
	delete stack "Shared"
	go stack tFile
	set the defaultStack to "Shared"
	copy card 2
	paste
	TestAssertIs "a copy of it has what it has", _Names(2), "a"
	TestAssertIs "and it is a card of the stack", the number of cards of stack "Shared", 4
	delete stack "Shared"
	go stack tFile
	set the defaultStack to "Shared"
	cut card 2
	TestAssertIs "it can be cut", the number of cards of stack "Shared", 2
	go last card
	paste
	TestAssertIs "and come back", _Names(3), "a"
	delete stack "Shared"
	delete file tFile
end TestCardThatNamesAGroupThatIsNotInTheFile

// Which card handles a message that a button of the background and the background do not
private function _WhoHandles
	set the uWho of stack "Shared" to "nobody"
	send "mouseUp" to button "bg1"
	return the uWho of stack "Shared"
end _WhoHandles

// What the card that is open doesn't handle went to the other card until the stack changed cards
on TestTheOpenCardKeepsABackgroundThatIsPlacedOnAnother
	local tCard
	_Start
	_SharedGroup "bg", "1"
	repeat with tCard = 1 to 3
		set the script of card tCard to "on mouseUp" & return & "set the uWho of this stack to" && tCard & return & "end mouseUp"
		set the backgroundColor of card tCard to item tCard of "red,green,blue"
	end repeat
	TestAssertIs "a message of a button of the background", _WhoHandles(), 1
	place background "bg" onto card 2
	TestAssertIs "the background is on the other card", _Names(2), _Names(1)
	TestAssertIs "its owner is the card that is open", the number of the owner of background "bg", 1
	TestAssertIs "what it does not handle goes there", _WhoHandles(), 1
	TestAssertIs "and it has its colors", the effective backgroundColor of group "bg", "red"
	place background "bg" onto card 3
	TestAssertIs "with a third card, too", _WhoHandles(), 1
	go card 3
	TestAssertIs "the third card gets it when it is open", _WhoHandles(), 3
	go card 2
	TestAssertIs "and the second one, too", _WhoHandles(), 2
	TestAssertIs "with its colors", the effective backgroundColor of group "bg", "green"
	remove background "bg" from card 3
	TestAssertIs "also when the third one no longer has it", _WhoHandles(), 2
	place background "bg" onto card 3
	delete card 2
	go card 2
	TestAssertIs "and when the second one is gone", _WhoHandles(), 3
end TestTheOpenCardKeepsABackgroundThatIsPlacedOnAnother
