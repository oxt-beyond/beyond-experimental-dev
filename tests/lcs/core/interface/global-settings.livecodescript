script "CoreInterfaceGlobalSettings"
/*
Copyright (C) 2026 OXT-Beyond contributors.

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
Settings of the whole engine that few scripts use: what they are at first, what they
can be set to, and what is refused.
*/

private command __AssertRefused pLine, pName, pWhat
   local tError
   try
      do pLine
   catch tError
   end try
   TestAssert pWhat, TestErrorMatches(tError, pName)
end __AssertRefused

on TestIcons
   TestSkipIfNot "desktop"
   TestAssertIs "the icon at first", the icon, 0
   -- (there is no image with this number, so nothing on the screen changes)
   set the icon to 31999
   TestAssertIs "the icon set", the icon, 31999
   __AssertRefused "set the icon to" && quote & "a" & quote, "EE_SET_BADSET", "the icon is a number"
   set the icon to 0
   TestAssertIs "the statusIcon at first", the statusIcon, 0
   set the statusIcon to 31999
   TestAssertIs "the statusIcon set", the statusIcon, 31999
   set the statusIcon to 0
   TestAssertIs "the statusIcon set back", the statusIcon, 0
end TestIcons

on TestStatusIconWithMenus
   -- (Windows alone has the icon. Each menu takes the place of the one before, whose
   -- texts went away with it or stayed for good)
   local tMenus, tMenu, tTip
   create invisible stack "StatusIconTest"
   set the defaultStack to "StatusIconTest"
   create image
   set the lockLoc of the last image to true
   set the rect of the last image to 0, 0, 16, 16
   set the statusIcon to the short id of the last image
   put "One" & return & "-" & return & "More|more" & return & tab & "Two|2" & return & tab & "(Three" into tMenus[1]
   put "Only one" into tMenus[2]
   put "((One)" & return & tab & "Deep" & return & tab & tab & "Deeper|deep" & return & "Last" into tMenus[3]
   put empty into tMenus[4]
   repeat for each element tMenu in tMenus
      set the statusIconMenu to tMenu
      TestAssertIs "the statusIconMenu", the statusIconMenu, tMenu
   end repeat
   repeat 300 times
      put "x" after tTip
   end repeat
   set the statusIconToolTip to tTip
   TestAssertIs "a tooltip longer than the system shows", the statusIconToolTip, tTip
   set the statusIconToolTip to empty
   set the statusIconMenu to empty
   set the statusIcon to 0
   delete stack "StatusIconTest"
   TestAssertIs "the statusIcon set back", the statusIcon, 0
end TestStatusIconWithMenus

on TestLockMoves
   TestAssertIs "at first", the lockMoves, false
   lock moves
   TestAssertIs "lock moves", the lockMoves, true
   unlock moves
   TestAssertIs "unlock moves", the lockMoves, false
   set the lockMoves to true
   TestAssertIs "set", the lockMoves, true
   set the lockMoves to false
   TestAssertIs "set back", the lockMoves, false
end TestLockMoves

on TestAMoveWaitsForTheLock
   create invisible stack "GlobalSettings"
   set the defaultStack to "GlobalSettings"
   create button "Moves"
   set the loc of button "Moves" to 50,50
   lock moves
   move button "Moves" to 90,70 in 10 milliseconds without waiting
   wait 100 milliseconds with messages
   TestAssertIs "locked", the loc of button "Moves", "50,50"
   unlock moves
   -- (a busy phone sleeps through a wait of this length at times, and the
   -- wait ends without a step of the move then)
   repeat 20 times
      wait 50 milliseconds with messages
      if the loc of button "Moves" is "90,70" then exit repeat
   end repeat
   TestAssertIs "unlocked", the loc of button "Moves", "90,70"
   delete stack "GlobalSettings"
end TestAMoveWaitsForTheLock

on TestProcessType
   TestSkipIfNot "desktop"
   TestAssert "one of two", the processType is among the items of "foreground,background"
   __AssertRefused "set the processType to" && quote & "sideways" & quote, "EE_PROPERTY_BADENUMVALUE", \
         "no other word"
   if the platform is "Linux" then
      set the processType to "background"
      TestAssertIs "Linux has no such thing", the result, "not supported"
      TestAssertIs "so it stays", the processType, "foreground"
   end if
end TestProcessType

on TestBeep
   TestSkipIfNot "desktop"
   local tValue
   repeat for each item tProperty in "beepLoudness,beepPitch,beepDuration"
      put value("the" && tProperty) into tValue
      TestAssert tProperty && "is a number", tValue is an integer
      do "set the" && tProperty && "to" && tValue
      TestAssertIs tProperty && "stays", value("the" && tProperty), tValue
   end repeat
end TestBeep

on TestBeepSound
   TestSkipIfNot "platform", "linux"
   TestAssertIs "at first", the beepSound, "system"
   set the beepSound to "system"
   TestAssertIs "set", the beepSound, "system"
   __AssertRefused "set the beepSound to" && quote & "ding" & quote, "EE_SET_BADSET", "there is no other"
   TestAssertIs "it stays", the beepSound, "system"
end TestBeepSound

on TestFillBackAndPenBack
   -- words that have stood for nothing since LiveCode 5
   TestAssertIs "fillBack", the fillBack, empty
   set the fillBack to "red"
   TestAssertIs "fillBack set", the fillBack, empty
   TestAssertIs "penBack", the penBack, empty
   set the penBack to "red"
   TestAssertIs "penBack set", the penBack, empty
end TestFillBackAndPenBack

on TestPixelScale
   TestAssert "a number", the pixelScale > 0
   __AssertRefused "set the pixelScale to 0", "EE_PROPERTY_BADPIXELSCALE", "never 0"
   if the platform is "Linux" then
      __AssertRefused "set the pixelScale to 2", "EE_PROPERTY_PIXELSCALENOTSUPPORTED", "not to be set on Linux"
   end if
end TestPixelScale

on TestKeysOfTheEventOutsideOne
   repeat for each item tKey in "eventCapsLockKey,eventControlKey,eventShiftKey,eventOptionKey," & \
         "eventCommandKey,eventAltKey"
      TestAssert tKey, value("the" && tKey) is among the items of "up,down"
   end repeat
end TestKeysOfTheEventOutsideOne
