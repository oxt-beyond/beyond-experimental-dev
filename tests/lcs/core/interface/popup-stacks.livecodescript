script "CoreInterfacePopupStacks"
/*
Copyright (C) 2027 OXT-Beyond contributors.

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

-- A stack that "popup stack", "pulldown stack" or "option stack" opens is the menu of the target,
-- and the target can be a stack: of a message that was sent to it, or that it gets from a timer.
-- (With a stack as the target the menu never closed by a click or a key, nothing in it could be
-- clicked, and as long as the program ran the clicks and keys of every other stack went to that
-- one, or to nobody when it was not open itself. menus-and-handlers.livecodescript has the menus
-- of buttons)
--
-- "Popup stacks" opens it. "Popup stacks menu" is the menu, with three buttons, and "Popup stacks
-- other" is another stack. Each notes what comes to it.

constant kStack = "Popup stacks"
constant kMenu = "Popup stacks menu"
constant kOther = "Popup stacks other"
constant kSub = "Popup stacks sub"
constant kModes = "popup,pulldown,option"

global gPopupStacksLog

on TestSetup
   TestSkipIfNot "ui"
   -- (There the mouse of these commands is not in the stack)
   TestSkipIf "platform", "HTML5"
   put empty into gPopupStacksLog
   _Make
end TestSetup

on TestTeardown
   local tName, tError
   lock messages
   repeat for each item tName in kSub & comma & kStack & comma & kMenu & comma & kOther
      if there is a stack tName then
         try
            delete stack tName
         catch tError
            -- (One whose menu is still open cannot be deleted)
            TestDiagnostic tName && "is still there"
         end try
      end if
   end repeat
   unlock messages
end TestTeardown

private command _Make
   local tItem, tName, tNotes
   lock messages
   put "on mouseDown" & return & \
         "put " & quote & "mouseDown " & quote & " & the short name of me & return after gPopupStacksLog" & return & \
         "end mouseDown" & return into tNotes
   repeat for each item tName in kStack & comma & kOther
      create stack tName
      set the defaultStack to tName
      set the name of card 1 of stack tName to word -1 of tName
      set the script of card 1 of stack tName to "global gPopupStacksLog" & return & tNotes
   end repeat
   set the rect of stack kStack to 20,300,320,500
   set the rect of stack kOther to 20,60,320,260
   set the script of stack kStack to "on openTheMenu pMode" & return & \
         "do pMode && " & quote & "stack" & quote & " && quote & " & quote & kMenu & quote & " & quote" & return & \
         "end openTheMenu"

   create stack kMenu
   set the defaultStack to kMenu
   set the rect of stack kMenu to 400,300,500,380
   repeat with tItem = 1 to 3
      put "item" & tItem into tName
      create button tName
      set the style of button tName to "opaque"
      set the autoArm of button tName to true
      set the rect of button tName to 0,(tItem - 1) * 20,100,tItem * 20
      set the script of button tName to "global gPopupStacksLog" & return & "on mouseUp" & return & \
            "put " & quote & "mouseUp " & quote & " & the short name of me & return after gPopupStacksLog" & return & \
            "end mouseUp"
   end repeat
   close stack kMenu
   unlock messages
end _Make

-- The menu opens, as that of the stack, or of its card: a message that is sent to it does that
private command _Open pMode, pOfTheCard
   local tStack, tTarget
   put "stack" && quote & kStack & quote into tStack
   if pOfTheCard is true then put "card" && quote & "stacks" & quote into tTarget
   else put tStack into tTarget
   put empty into gPopupStacksLog
   if pOfTheCard is true then send "openTheMenu" && quote & pMode & quote to card 1 of stack kStack
   else send "openTheMenu" && quote & pMode & quote to stack kStack
   TestAssert pMode & ": the menu opens", _IsOpen(kMenu)
   TestAssertIs pMode & ": as that of the" && word 1 of tTarget, the menuObject, tTarget
end _Open

private function _IsOpen pStack
   return pStack is among the lines of the openStacks
end _IsOpen

private command _TestItIsClosed pWhat
   TestAssert pWhat & ": the menu closes", not _IsOpen(kMenu)
   TestAssertIs pWhat & ": and is nobody's any more", the menuObject, empty
end _TestItIsClosed

-- A click in a stack
private command _Click pStack, pPlace
   set the defaultStack to pStack
   click at pPlace
end _Click

-- What has come to the stacks since the last time
private command _TestNoted pWhat, pExpected
   TestAssertIs pWhat, line 1 to -1 of gPopupStacksLog, pExpected
   put empty into gPopupStacksLog
end _TestNoted

on TestAClickElsewhere
   local tMode
   repeat for each item tMode in kModes
      _Open tMode
      _Click kStack, "280,180"
      _TestItIsClosed tMode & ", a click in the stack"
      _TestNoted tMode & ": that is all that the click does", empty
      _Click kStack, "280,180"
      _TestNoted tMode & ": the next one is for the stack", "mouseDown stacks"

      _Open tMode
      _Click kOther, "280,180"
      _TestItIsClosed tMode & ", a click in another stack"
      _TestNoted tMode & ": that is all that it does there", empty
      _Click kOther, "280,180"
      _TestNoted tMode & ": the next one is for the other stack", "mouseDown other"
   end repeat
end TestAClickElsewhere

on TestAClickInIt
   local tMode, tOfTheCard, tWhat
   repeat for each item tMode in kModes
      repeat for each item tOfTheCard in "false,true"
         put tMode & _OfA(tOfTheCard) into tWhat
         _Open tMode, tOfTheCard
         _Click kMenu, "50,30"
         _TestNoted tWhat & ": the item has the click", "mouseUp item2"
         _TestItIsClosed tWhat
      end repeat
   end repeat
end TestAClickInIt

private function _OfA pOfTheCard
   if pOfTheCard then return " of a card"
   return " of a stack"
end _OfA

on TestEscape
   local tMode
   repeat for each item tMode in kModes
      _Open tMode
      set the defaultStack to kStack
      type numToChar(27)
      _TestItIsClosed tMode & ", escape"
   end repeat
end TestEscape

-- The stack need not be open itself, as one with a library of handlers
on TestTheStackIsNotOpen
   local tMode
   lock messages
   close stack kStack
   unlock messages
   repeat for each item tMode in kModes
      _Open tMode
      _Click kMenu, "50,50"
      _TestNoted tMode & ": the item has the click", "mouseUp item3"
      _TestItIsClosed tMode & ", a click in it"

      _Open tMode
      _Click kOther, "280,180"
      _TestItIsClosed tMode & ", a click in another stack"
      _Click kOther, "280,180"
      _TestNoted tMode & ": the next one is for the other stack", "mouseDown other"

      _Open tMode
      set the defaultStack to kStack
      type numToChar(27)
      _TestItIsClosed tMode & ", escape"
   end repeat
end TestTheStackIsNotOpen

-- It closes with its stack, also with one that has substacks
on TestTheStackCloses
   _Open "popup"
   close stack kStack
   _TestItIsClosed "the stack closes"

   lock messages
   create stack kSub
   set the mainStack of stack kSub to kStack
   go stack kStack
   unlock messages
   _Open "popup"
   close stack kStack
   _TestItIsClosed "one with a substack closes"
end TestTheStackCloses

-- An object whose menu is open cannot be deleted, and it can when that has closed
on TestTheStackIsDeleted
   _Open "popup"
   TestAssertThrow "not while its menu is open", "_Delete", the long id of me, "EE_OBJECT_CANTREMOVE", kStack
   _Click kOther, "280,180"
   delete stack kStack
   TestAssert "but when that has closed", there is no stack kStack
end TestTheStackIsDeleted

on _Delete pStack
   delete stack pStack
end _Delete

-- A script closes the menu, and nobody has clicked since. (Nothing could open as a menu until
-- then, and the click did nothing but close the stack once more, where it was open as a palette
-- by then)
on TestAScriptHasClosedIt
   local tOfTheCard, tWhat
   repeat for each item tOfTheCard in "false,true"
      put "the menu" & _OfA(tOfTheCard) into tWhat
      _Open "popup", tOfTheCard
      close stack kMenu
      _Open "popup", tOfTheCard
      _Click kMenu, "50,30"
      _TestNoted tWhat & ", opened again: the item has the click", "mouseUp item2"
      _TestItIsClosed tWhat & ", opened again"

      _Open "popup", tOfTheCard
      close stack kMenu
      _Click kStack, "280,180"
      _TestNoted tWhat & ", closed: a click is for the stack that it is in", "mouseDown stacks"
      TestAssertIs tWhat & ", closed: it is nobody's any more", the menuObject, empty

      _Open "popup", tOfTheCard
      close stack kMenu
      palette stack kMenu
      _Click kStack, "280,180"
      _TestNoted tWhat & ", a palette by now: a click is for the stack that it is in", "mouseDown stacks"
      TestAssert tWhat & ", a palette by now: it stays open", _IsOpen(kMenu)
      TestAssertIs tWhat & ", a palette by now: it is nobody's menu", the menuObject, empty
      close stack kMenu

      _Open "popup", tOfTheCard
      close stack kMenu
      palette stack kMenu
      _Click kMenu, "50,30"
      _TestNoted tWhat & ", a palette by now: and a click in it is for the item", "mouseUp item2"
      TestAssert tWhat & ", a palette by now: it stays open after that", _IsOpen(kMenu)
      close stack kMenu
   end repeat
end TestAScriptHasClosedIt

-- "go" opens a card of a stack as the menu of the button whose handler does it. (A script's click
-- in it came to nothing, or to the card)
on TestGoAsAMenu
   local tMode
   _MakeTheButton
   repeat for each item tMode in kModes
      send "goAsAMenu" && quote & tMode & quote & comma & quote & kMenu & quote & ",1" to button "go" of card 1 of stack kStack
      TestAssert tMode & ": the menu opens", _IsOpen(kMenu)
      TestAssertIs tMode & ": as that of the button", the menuObject, "button" && quote & "go" & quote
      _Click kMenu, "50,30"
      _TestNoted tMode & ": the item has the click", "mouseUp item2"
      _TestItIsClosed tMode
   end repeat
end TestGoAsAMenu

-- The stack that the button itself is in has no button that it could be the menu of by then. (It
-- closed, with an error, when the card was another one)
on TestGoAsAMenuInTheSameStack
   local tCard
   _MakeTheButton
   lock messages
   set the defaultStack to kStack
   create card "second"
   unlock messages
   repeat with tCard = 1 to 2
      lock messages
      go card 1 of stack kStack
      unlock messages
      send "goAsAMenu" && quote & "popup" & quote & comma & quote & kStack & quote & comma & tCard to button "go" of card 1 of stack kStack
      TestAssert "card" && tCard & ": the stack is open", _IsOpen(kStack)
      TestAssertIs "card" && tCard & ": it is the card", the number of the current card of stack kStack, tCard
      TestAssertIs "card" && tCard & ": it is nobody's menu", the menuObject, empty
      _Click kOther, "280,180"
      _TestNoted "card" && tCard & ": a click in another stack is for that", "mouseDown other"
      TestAssert "card" && tCard & ": and the stack is open still", _IsOpen(kStack)
      lock messages
      close stack kStack
      unlock messages
   end repeat
end TestGoAsAMenuInTheSameStack

private command _MakeTheButton
   lock messages
   set the defaultStack to kStack
   create button "go"
   set the rect of button "go" to 10,10,90,40
   set the script of button "go" to "on goAsAMenu pMode, pStack, pCard" & return & \
         "do " & quote & "go card pCard of stack pStack as " & quote & " & pMode" & return & "end goAsAMenu"
   unlock messages
end _MakeTheButton
