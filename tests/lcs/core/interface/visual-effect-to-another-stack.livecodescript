script "CoreInterfaceVisualEffectToAnotherStack"
/*
Copyright (C) 2027 OXT-Beyond contributors.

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

-- A visual effect on the way to a card of another stack. A phone shows one stack at a
-- time, so the effect goes from what fills its screen to the other stack. It is shown
-- when it takes its time, and no more of the screen's locks are left than there were.

constant kFrom = "Effect from here"
constant kTo = "Effect to there"

-- How long the effect takes, in milliseconds (a dissolve takes twice as long)
constant kTime = 200

local sEffectRate

on TestSetup
   TestSkipIfNot "ui"
   TestSkipIf "environment", "server"
   put the effectRate into sEffectRate
   repeat for each item tName in kTo & comma & kFrom
      create stack tName
      set the rect of stack tName to "200,200,360,300"
      set the defaultStack to tName
      create card
      create card
      go card 1 of stack tName
   end repeat
   -- "normal" is the third part of the effectRate
   set the effectRate to 3 * kTime
   wait 50 milliseconds with messages
end TestSetup

on TestTeardown
   repeat while the lockScreen
      unlock screen
   end repeat
   if sEffectRate is not empty then set the effectRate to sEffectRate
   if there is a stack kFrom then delete stack kFrom
   if there is a stack kTo then delete stack kTo
end TestTeardown

private command _Check pWhat, pStart, pCard
   local tTook
   put the long milliseconds - pStart into tTook
   TestAssertIs pWhat & ": the card", the number of this card of stack kTo, pCard
   TestAssertIs pWhat & ": the screen is locked", the lockScreen, false
   -- (a frame is left out when the time is over, so an effect may end a little early)
   if tTook < 0.7 * kTime then TestDiagnostic "it took" && round(tTook) && "ms"
   TestAssert pWhat & ": the effect was shown", tTook >= 0.7 * kTime
end _Check

on TestToAnOpenStack
   local tStart
   put the long milliseconds into tStart
   visual effect wipe left
   go card 2 of stack kTo
   _Check "to an open stack", tStart, 2
   TestAssertIs "to an open stack: the default stack", the short name of this stack, kTo
end TestToAnOpenStack

on TestToTheStackInFront
   local tStart
   go stack kTo
   set the defaultStack to kFrom
   wait 50 milliseconds with messages
   put the long milliseconds into tStart
   visual effect wipe left
   go card 3 of stack kTo
   _Check "to the stack in front, which is not the default stack", tStart, 3
end TestToTheStackInFront

-- Waits until a card is the one that was gone to last, of which the one before is where "go back"
-- goes. (A phone tells a stack that it has come to the front once there is time for it, also when
-- another one has come to the front since, and its card is the newest then. So is that of the
-- other one when it is told, which took longer than 50 milliseconds on an emulator)
private command _WaitUntilNewest pCard
   repeat 100 times
      wait 50 milliseconds with messages
      if line 1 of the recentCards is pCard then exit repeat
   end repeat
end _WaitUntilNewest

on TestBackToAnOpenStack
   local tStart
   go card 2 of stack kTo
   -- (The card that a stack shows when the keyboard goes to its window is one to go back to as well.
   -- On Windows that is before "go" comes to the card.)
   set the lockRecent to true
   go stack kFrom
   wait 50 milliseconds with messages
   set the lockRecent to false
   go card 2 of stack kFrom
   _WaitUntilNewest the long id of card 2 of stack kFrom
   put the long milliseconds into tStart
   visual effect wipe left
   go back
   _Check "back to an open stack", tStart, 2
   TestAssertIs "back to an open stack: the default stack", the short name of this stack, kTo
end TestBackToAnOpenStack

-- While the screen is locked there is nothing to see of it, and one unlock is enough
on TestWhileTheScreenIsLocked
   lock screen
   visual effect wipe left
   go card 2 of stack kTo
   unlock screen
   TestAssertIs "while the screen is locked: the card", the number of this card of stack kTo, 2
   TestAssertIs "while the screen is locked: locked after the unlock", the lockScreen, false
end TestWhileTheScreenIsLocked

-- The stack goes on to another card while it opens
on TestToAStackThatOpensAtAnotherCard
   local tStart
   set the destroyStack of stack kTo to false
   close stack kTo
   set the script of stack kTo to "on preOpenStack" & return & "go card 3 of this stack" & return & "end preOpenStack"
   put the long milliseconds into tStart
   visual effect wipe left
   go stack kTo
   if the platform is among the items of "android,iphone" then
      _Check "a stack that opens at another card", tStart, 3
   else
      TestAssertIs "a stack that opens at another card: the card", the number of this card of stack kTo, 3
      TestAssertIs "a stack that opens at another card: the screen is locked", the lockScreen, false
   end if
end TestToAStackThatOpensAtAnotherCard
