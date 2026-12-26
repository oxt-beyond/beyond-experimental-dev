script "CoreMultimediaQuickTime"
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

-- Only a 32-bit Mac engine had QuickTime. Old scripts still ask for it, and
-- these are the answers the engines give them.

-- 0.0 on a Mac and on Windows, 2.0 on Linux, as LiveCode's engines said, and
-- empty where there is none to ask
private function NoQuickTimeVersion
   if the environment is "server" then return empty
   switch the platform
      case "MacOS"
      case "Win32"
         return "0.0"
      case "Linux"
         return "2.0"
   end switch
   return empty
end NoQuickTimeVersion

on TestQuickTimeIsNotThere
   TestAssert "the qtVersion says there is none", the qtVersion is NoQuickTimeVersion()
   TestAssert "the qtEffects is empty", the qtEffects is empty
   TestAssert "qtEffects() is empty", qtEffects() is empty
end TestQuickTimeIsNotThere

on TestQuickTimeGlobalProperties
   local tDontUse, tDontUseEffects
   put the dontUseQT into tDontUse
   put the dontUseQTEffects into tDontUseEffects
   TestAssert "dontUseQT begins as true", tDontUse is true
   TestAssert "dontUseQTEffects begins as true", tDontUseEffects is true
   
   set the dontUseQT to false
   TestAssert "dontUseQT can be set", the dontUseQT is false
   TestAssert "dontUseQTEffects does not follow it", the dontUseQTEffects is true
   set the dontUseQTEffects to false
   TestAssert "dontUseQTEffects can be set", the dontUseQTEffects is false
   TestAssert "the qtVersion stays as it is", the qtVersion is NoQuickTimeVersion()
   TestAssert "the qtEffects stays empty", the qtEffects is empty
   
   set the dontUseQT to tDontUse
   set the dontUseQTEffects to tDontUseEffects
end TestQuickTimeGlobalProperties

on TestQuickTimePlayer
   local tDontUse
   put the dontUseQT into tDontUse
   create stack "QuickTimePlayerTest"
   set the defaultStack to "QuickTimePlayerTest"
   set the dontUseQT to false
   create player "Test"
   set the dontUseQT to tDontUse
   TestAssert "a player is made with dontUseQT false", there is a player "Test"
   set the looping of player "Test" to true
   TestAssert "its properties can be set", the looping of player "Test" is true
   TestAssert "it has no tracks", the tracks of player "Test" is empty
   delete stack "QuickTimePlayerTest"
end TestQuickTimePlayer

-- The view of a QuickTime VR movie: a player without one says zeroes, on every
-- platform. On Linux it said what happened to be in memory.
on TestQuickTimeConstraints
   create stack "QuickTimePlayerTest"
   set the defaultStack to "QuickTimePlayerTest"
   create player "Test"
   repeat for each item tTime in "once,again"
      TestAssertIs "the constraints of a player without a movie," && tTime, \
            the constraints of player "Test", \
            "0.000000,0.000000" & return & "0.000000,0.000000" & return & "0.000000,0.000000"
      get format("%d %s %5.2f", 123456, "abc", 3.14159)
   end repeat
   delete stack "QuickTimePlayerTest"
end TestQuickTimeConstraints

on TestQuickTimeRecording
   if the platform is not among the items of "MacOS,Win32,Linux" then
      TestSkip "recording without QuickTime", "phones and the web record in their own way"
      exit TestQuickTimeRecording
   end if
   
   local tExpected
   if the platform is "MacOS" and the environment is not "server" then
      put "could not initialize quicktime" into tExpected
   else
      put "not supported" into tExpected
   end if
   
   record sound file (the temporary folder & "/oxt-no-quicktime.aiff")
   TestAssert "record sound says why it does nothing", the result is tExpected
   stop recording
   TestAssert "it makes no file", there is not a file (the temporary folder & "/oxt-no-quicktime.aiff")
   TestAssert "the recordFormats is empty", the recordFormats is empty
   TestAssert "the recordCompressionTypes is empty", the recordCompressionTypes is empty
   TestAssert "the recordLoudness is 0", the recordLoudness is 0
end TestQuickTimeRecording
