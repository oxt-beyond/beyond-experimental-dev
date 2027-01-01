script "CoreInterfaceVisualEffects"
/*
Copyright (C) 2026 OXT-Beyond Contributors.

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

/*
A visual effect waits until the screen changes: "visual effect dissolve", then
"go next card". What a script sees of it is how long the change takes, so each
test here counts the effects that were shown by the time they took. The pictures
that an effect shows are looked at on a Mac (tools/ci/visual_effect_check.py).
*/

constant kStack = "VisualEffectsTest"
constant kOther = "VisualEffectsTestOther"

-- How long an effect takes, in milliseconds: "very fast" is a fifth of the
-- effectRate. A computer needs some time more for each, and three of them are
-- still counted as three as long as that is less than a third of this. (It was
-- 400: on an Android emulator two effects then took as long as three, three
-- times one after the other)
constant kEffect = 1000

local sEffectRate

-- How long each step took, in milliseconds, for a test that fails
local sTook

on TestSetup
   put the effectRate into sEffectRate
   set the effectRate to 5 * kEffect
end TestSetup

on TestTeardown
   local tStack
   repeat while the lockScreen
      unlock screen
   end repeat
   set the effectRate to sEffectRate
   repeat for each item tStack in kStack, kOther
      if there is a stack tStack then
         delete stack tStack
      end if
   end repeat
end TestTeardown

private command _Prepare
   local tStack
   TestSkipIfNot "ui"
   TestSkipIf "environment", "server"
   repeat for each item tStack in kStack, kOther
      if there is a stack tStack then
         delete stack tStack
      end if
   end repeat
   create stack kStack
   set the rect of stack kStack to 200,200,400,350
   set the defaultStack to kStack
   create card
   go stack kStack
   go card 1
   wait 0 milliseconds with messages
end _Prepare

-- How many effects were shown since pStart
private function _Since pStart
   local tTook
   put the long milliseconds - pStart into tTook
   put round(tTook) & space after sTook
   return trunc(tTook / kEffect)
end _Since

-- pHandler returns how many effects each of its steps showed. A computer that
-- is busy with something else can take longer over a step, but not three times
-- one after the other.
private command _TestShown pDescription, pHandler, pExpected
   local tShown
   put empty into sTook
   repeat 3 times
      _Prepare
      -- (what is dispatched has another defaultStack)
      do pHandler
      put the result into tShown
      if tShown is pExpected then
         exit repeat
      end if
      TestDiagnostic "the steps took (ms):" && sTook
      put empty into sTook
   end repeat
   TestAssertIs pDescription, tShown, pExpected
end _TestShown

-- How many effects each "go" shows: to card 2, and back to card 1
private function _Going
   local tStart, tShown
   put the long milliseconds into tStart
   go card 2 of stack kStack
   put _Since(tStart) & comma into tShown
   put the long milliseconds into tStart
   go card 1 of stack kStack
   return tShown & _Since(tStart)
end _Going

on _NoEffect
   return _Going()
end _NoEffect

on _OneEffect
   visual effect wipe left very fast
   return _Going()
end _OneEffect

on _ThreeEffects
   visual effect wipe left very fast
   visual effect push up very fast to black
   visual effect scroll right very fast
   return _Going()
end _ThreeEffects

on TestVisualEffectWaitsForTheNextCard
   _TestShown "no effect", "_NoEffect", "0,0"
   _TestShown "one effect, for one change of the card", "_OneEffect", "1,0"
   _TestShown "three effects, all for one change of the card", "_ThreeEffects", "3,0"
end TestVisualEffectWaitsForTheNextCard

on _GoWithTheScreenLocked
   local tStart
   lock screen
   visual effect wipe left very fast
   put the long milliseconds into tStart
   go card 2
   unlock screen
   return _Since(tStart) & comma & _Going()
end _GoWithTheScreenLocked

on TestVisualEffectIsForgottenWithTheScreenLocked
   _TestShown "a change of the card that nobody sees takes the effect with it", "_GoWithTheScreenLocked", "0,0,0"
end TestVisualEffectIsForgottenWithTheScreenLocked

on _UnlockWithEffect
   local tStart
   lock screen for visual effect
   go card 2
   go card 1
   put the long milliseconds into tStart
   unlock screen with visual effect wipe left very fast
   return _Since(tStart) & comma & _Going()
end _UnlockWithEffect

on _UnlockAfterEffect
   local tStart
   lock screen for visual effect in rect 10,10,60,60
   visual effect wipe left very fast
   visual effect wipe right very fast
   put the long milliseconds into tStart
   unlock screen
   return _Since(tStart) & comma & _Going()
end _UnlockAfterEffect

on _UnlockTwice
   local tStart, tShown
   lock screen for visual effect
   lock screen
   put the long milliseconds into tStart
   unlock screen with visual effect wipe left very fast
   put _Since(tStart) & comma into tShown
   put the long milliseconds into tStart
   unlock screen
   return tShown & _Since(tStart) & comma & _Going()
end _UnlockTwice

on TestVisualEffectWhenTheScreenIsUnlocked
   _TestShown "unlock screen with an effect", "_UnlockWithEffect", "1,0,0"
   _TestShown "unlock screen with the effects that wait", "_UnlockAfterEffect", "2,0,0"
   _TestShown "an effect waits for the last unlock screen", "_UnlockTwice", "0,1,0,0"
end TestVisualEffectWhenTheScreenIsUnlocked

on _GoToAnotherStack
   local tStart, tShown
   create stack kOther
   set the rect of stack kOther to 200,200,400,350
   visual effect wipe left very fast
   put the long milliseconds into tStart
   go stack kOther in window of stack kStack
   put _Since(tStart) & comma into tShown
   put the long milliseconds into tStart
   go stack kStack in window of stack kOther
   return tShown & _Since(tStart)
end _GoToAnotherStack

on TestVisualEffectForAnotherStackInTheWindow
   _TestShown "another stack in the same window", "_GoToAnotherStack", "1,0"
end TestVisualEffectForAnotherStackInTheWindow

on _GoInAClosedStack
   local tStart, tShown
   close stack kStack
   visual effect wipe left very fast
   put the long milliseconds into tStart
   go card 2 of stack kStack
   put _Since(tStart) & comma into tShown
   return tShown & _Going()
end _GoInAClosedStack

on TestVisualEffectOfAStackThatOpens
   if the platform is among the items of "android,iphone" then
      -- (there the effect begins with the stack that fills the screen)
      _TestShown "a stack that opens on a phone shows the effect", "_GoInAClosedStack", "1,0,0"
   else
      _TestShown "a stack that opens shows no effect, its next change of the card does", "_GoInAClosedStack", "0,1,0"
   end if
end TestVisualEffectOfAStackThatOpens
