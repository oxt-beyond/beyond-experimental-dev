script "CoreInterfaceVisualEffectKinds"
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

-- Every visual effect, in every direction, speed and picture that it can end with:
-- it is shown (it takes its time), and when it is over the window shows the card
-- that the script went to. Card 1 is red and card 2 is blue. What is on the screen
-- is looked at on Linux only, where a script may take a picture of it.
--
-- (visual-effects has what waits for which effect, and a Mac looks at the pictures
-- in the middle of an effect: tools/ci/visual_effect_check.py)

constant kStack = "Visual effect kinds"
constant kRect = "200,200,360,300"

-- The effects, and the ways each can go
constant kKinds = "barn door:open,close;checkerboard:;dissolve:;iris:open,close;push:up,down,left,right;reveal:up,down,left,right;scroll:up,down,left,right;shrink:to top,to center,to bottom;stretch:from top,from center,from bottom;venetian blinds:;wipe:up,down,left,right;zoom:open,close,in,out"

-- How long an effect without a speed takes here, in milliseconds
constant kTime = 60

local sEffectRate

on TestSetup
   TestSkipIfNot "ui"
   TestSkipIf "environment", "server"
   put the effectRate into sEffectRate
   create stack kStack
   set the rect of stack kStack to kRect
   set the backgroundColor of stack kStack to "255,0,0"
   set the defaultStack to kStack
   create card
   set the backgroundColor of card 2 to "0,0,255"
   create button "Shown" in card 2
   set the rect of button "Shown" of card 2 to 20,20,100,60
   go stack kStack
   go card 1
   -- "normal" is the third part of the effectRate
   set the effectRate to 3 * kTime
   wait 50 milliseconds with messages
end TestSetup

on TestTeardown
   repeat while the lockScreen
      unlock screen
   end repeat
   if sEffectRate is not empty then set the effectRate to sEffectRate
   if there is a stack kStack then delete stack kStack
end TestTeardown

-- Goes to the other card with the effects pEffects (one in each line); what is wrong,
-- or empty
private function _Show pEffects
   local tCard, tEffect, tStart, tTook, tWrong, tLeast
   -- (the setup's own goes with it, and a phone shows no effect for another stack)
   set the defaultStack to kStack
   if the number of this card of stack kStack is 1 then put 2 into tCard
   else put 1 into tCard
   put 0 into tLeast
   repeat for each line tEffect in pEffects
      do "visual effect" && tEffect
      add _Time(tEffect) to tLeast
   end repeat
   put the long milliseconds into tStart
   go card tCard of stack kStack
   put the long milliseconds - tStart into tTook
   replace return with " + " in pEffects
   if the number of this card of stack kStack is not tCard then
      put pEffects & ": not the card" && tCard & return after tWrong
   end if
   -- (a frame is left out when the time is over, so an effect may end a little early)
   if tTook < 0.7 * tLeast then
      put pEffects & ": took" && round(tTook) && "ms, not" && round(tLeast) & return after tWrong
   end if
   if the platform is "Linux" and not _Shows(tCard) then
      put pEffects & ": the window shows something else" & return after tWrong
   end if
   return tWrong
end _Show

-- How long an effect takes: "very slow" three times as long as "normal", "very fast" a part of it
private function _Time pEffect
   if pEffect begins with "plain" or the last word of pEffect is "very" then return 0
   if "very" is among the words of pEffect then
      if "slow" is among the words of pEffect then return kTime * 3
      return kTime * 0.6
   end if
   if "slow" is among the words of pEffect then return kTime * 1.5
   if "fast" is among the words of pEffect then return kTime * 0.75
   return kTime
end _Time

-- Whether the window shows card pCard: its colour near the corners and in the middle
private function _Shows pCard
   local tPicture, tPoint, tPlace, tColor, tRect
   put the globalLoc of "0,0" into tRect
   put item 1 of tRect & comma & item 2 of tRect & comma & item 1 of tRect + 160 & comma & item 2 of tRect + 100 into tRect
   lock messages
   import snapshot from rect tRect
   put the imageData of the last image into tPicture
   delete the last image
   unlock messages
   choose browse tool
   repeat for each item tPoint in "3:3,156:3,3:96,156:96,130:80"
      set the itemDelimiter to ":"
      put (item 2 of tPoint * 160 + item 1 of tPoint) * 4 into tPlace
      put byteToNum(byte tPlace + 2 of tPicture) & "," & byteToNum(byte tPlace + 3 of tPicture) & "," & byteToNum(byte tPlace + 4 of tPicture) into tColor
      set the itemDelimiter to comma
      if pCard is 1 and tColor is not "255,0,0" then return false
      if pCard is 2 and tColor is not "0,0,255" then return false
   end repeat
   return true
end _Shows

private command _ShowKinds pKinds
   local tKind, tLines, tName, tWay, tWays, tWrong, tCount
   put kKinds into tLines
   replace ";" with return in tLines
   put 0 into tCount
   repeat for each line tKind in tLines
      set the itemDelimiter to ":"
      put item 1 of tKind into tName
      put item 2 of tKind into tWays
      set the itemDelimiter to ","
      if tName is not among the items of pKinds then next repeat
      add 1 to tCount
      if tWays is empty then put "fast" into tWays
      repeat for each item tWay in tWays
         put _Show(tName && tWay) after tWrong
      end repeat
   end repeat
   TestAssertIs pKinds & ": the kinds", tCount, the number of items of pKinds
   TestAssertIs pKinds & ": what is wrong", tWrong, empty
end _ShowKinds

on TestEffectsThatOpen
   _ShowKinds "barn door,iris,zoom,shrink,stretch"
end TestEffectsThatOpen

on TestEffectsThatMove
   _ShowKinds "push,reveal,scroll,wipe"
end TestEffectsThatMove

on TestEffectsInPlace
   _ShowKinds "checkerboard,dissolve,venetian blinds"
end TestEffectsInPlace

on TestSpeeds
   local tSpeed, tWrong
   repeat for each item tSpeed in "very slow,slow,normal,fast,very fast"
      put _Show("wipe left" && tSpeed) after tWrong
      put _Show("dissolve" && tSpeed) after tWrong
      put _Show("plain" && tSpeed) after tWrong
   end repeat
   TestAssertIs "every speed", tWrong, empty
end TestSpeeds

-- "very" without "fast" or "slow" after it is no speed: such an effect takes no time.
-- (With an Intel processor the engine stood still for ever: it divided by zero)
on TestVeryWithoutASpeed
   TestAssertIs "what is wrong", _Show("wipe left very") & _Show("dissolve very") & _Show("plain very"), empty
   go card 2 of stack kStack
   hide button "Shown" of card 2 with visual effect dissolve very
   TestAssert "a button is hidden with it", not the visible of button "Shown" of card 2
end TestVeryWithoutASpeed

-- "to black" and the others show that in place of the card: without a second effect
-- the card is there at once then
on TestPicturesToEndWith
   local tPicture, tWrong
   repeat for each item tPicture in "black,white,gray,inverse,card"
      put _Show("iris close to" && tPicture) after tWrong
      put _Show("wipe down to" && tPicture & return & "wipe up to card") after tWrong
   end repeat
   TestAssertIs "every picture", tWrong, empty
end TestPicturesToEndWith

on TestMoreThanOneEffect
   TestAssertIs "three effects", _Show("push left fast to black" & return & "barn door open fast to white" & return & "zoom in fast"), empty
end TestMoreThanOneEffect

-- A button that is shown and hidden with an effect; only its part of the window changes
on TestEffectOfAnObject
   local tKind, tStart, tSeen
   go card 2 of stack kStack
   repeat for each item tKind in "dissolve,wipe left,iris open,zoom out,barn door close"
      put the long milliseconds into tStart
      do "hide button" && quote & "Shown" & quote && "of card 2 with visual effect" && tKind
      put (the visible of button "Shown" of card 2) && (the long milliseconds - tStart > 0.7 * kTime) & comma after tSeen
      put the long milliseconds into tStart
      do "show button" && quote & "Shown" & quote && "of card 2 with visual effect" && tKind
      put (the visible of button "Shown" of card 2) && (the long milliseconds - tStart > 0.7 * kTime) & comma after tSeen
   end repeat
   TestAssertIs "hidden and shown, each with its time", tSeen, "false true,true true,false true,true true,false true,true true,false true,true true,false true,true true,"
end TestEffectOfAnObject

-- A sound that is not there, one of a file and one of the stack. (An effect with a
-- sound takes the time of the syncRate. Whether anything is heard depends on the
-- machine.)
on TestEffectWithASound
   local tRate, tShown, tFile, tSound
   put the syncRate into tRate
   set the syncRate to 10
   put TestGetInputFile("testBlankAudio.wav") into tFile
   set the defaultStack to kStack
   import audioClip from file tFile
   set the name of audioClip 1 of stack kStack to "Blank"
   repeat for each item tSound in "no such sound," & tFile & ",Blank"
      put _Show("wipe right with sound" && quote & tSound & quote) into tShown
      TestAssertIs "with the sound" && tSound, tShown, empty
   end repeat
   play stop
   set the syncRate to tRate
   TestAssertIs "the stack has no more sounds than before", the number of audioClips of stack kStack, 1
end TestEffectWithASound

-- A window that has the shape of a picture, of which all is there or a part is seen
-- through (the picture of the card that the effect begins with is made in this shape)
on TestEffectInAShape
   local tPart, tAlpha, tShown
   repeat for each item tPart in "255,128"
      put empty into tAlpha
      repeat 160 * 100
         put numToByte(tPart) after tAlpha
      end repeat
      lock messages
      create invisible image "shape" in card 1 of stack kStack
      set the rect of image "shape" of card 1 of stack kStack to 0,0,160,100
      set the alphaData of image "shape" of card 1 of stack kStack to tAlpha
      set the windowShape of stack kStack to the id of image "shape" of card 1 of stack kStack
      unlock messages
      wait 50 milliseconds with messages
      put empty into tShown
      repeat 2
         set the defaultStack to kStack
         visual effect dissolve
         go card (3 - the number of this card) of stack kStack
         put the number of this card of stack kStack & comma after tShown
      end repeat
      TestAssertIs "there and back, with the shape" && tPart, tShown, "2,1,"
      set the windowShape of stack kStack to 0
      delete image "shape" of card 1 of stack kStack
   end repeat
end TestEffectInAShape

-- An effect with a name of its own (on a Mac such a name may be one of the system's
-- effects)
on TestEffectThatNobodyKnows
   local tStart
   TestSkipIf "platform", "MacOS"
   visual effect "no such effect"
   go card 2 of stack kStack
   TestAssertIs "the card is there", the number of this card of stack kStack, 2
   visual effect "no such effect" with width 5 and height 7
   go card 1 of stack kStack
   TestAssertIs "with settings of its own", the number of this card of stack kStack, 1
end TestEffectThatNobodyKnows
