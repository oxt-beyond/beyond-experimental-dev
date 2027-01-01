script "CoreEnginePhoneCommands"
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

-- The commands of phones, without a parameter that they need, and with a text in the
-- place of a number. The engine went on with what it did not have, and the app ended
-- (LiveCode Community 9.6.3 does the same).
--
-- And what the engine's Java tells it: the size of the screen, a notification, a page's
-- answer. CI runs these tests a second time with the app in Arabic (android_tests.py
-- run --language), whose digits Java writes there unless it is told otherwise.

local sPageLoaded

on TestSetup
   TestSkipIfNot "platform", "android"
end TestSetup

on TestAllowedOrientationsWithoutAParameter
   local tBefore, tWithout, tEmpty, tAfter
   put mobileAllowedOrientations() into tBefore
   mobileSetAllowedOrientations
   put mobileAllowedOrientations() into tWithout
   mobileSetAllowedOrientations empty
   put mobileAllowedOrientations() into tEmpty
   mobileSetAllowedOrientations tBefore
   put mobileAllowedOrientations() into tAfter
   TestAssert "without a parameter as with an empty one", tWithout is tEmpty
   TestAssert "those from before are allowed again", tAfter is tBefore
end TestAllowedOrientationsWithoutAParameter

on TestATimeoutThatIsNoNumber
   local tResult
   iphoneSetHeadingCalibrationTimeout "soon"
   put the result into tResult
   TestAssert "the script goes on", tResult is empty
end TestATimeoutThatIsNoNumber

on TestALimitThatIsNoNumber
   local tBefore, tAfter
   put mobileGetLocationHistoryLimit() into tBefore
   mobileSetLocationHistoryLimit "many"
   put mobileGetLocationHistoryLimit() into tAfter
   mobileSetLocationHistoryLimit tBefore
   TestAssert "it is none", tAfter is 0
end TestALimitThatIsNoNumber

on TestAContactThatIsNotThere
   local tResult
   mobileAddContact
   put the result into tResult
   TestAssert "no contact is added", tResult is empty
end TestAContactThatIsNotThere

-- These read a value that was never set, or a text that is not there
on TestFunctionsWithoutTheirParameter
   local tName, tValue, tSaid
   repeat for each item tName in "mobilePurchaseState,mobilePurchaseError,mobilePurchaseGet,mobilePurchaseCreate," & \
         "mobileStoreProductProperty,mobileGetEventData,mobileGetContactData,mobileGetNotificationDetails," & \
         "mobileBuildInfo,mobileControlGet,mobileControlCreate,mobileSoundOnChannel,mobileNextSoundOnChannel," & \
         "mobileSoundChannelStatus,mobileSoundChannelVolume,iphoneFileDataProtection"
      put empty into tValue
      try
         do "put" && tName & "() into tValue"
      catch tError
         put "an error" into tValue
      end try
      if tValue is not empty then put tName && "says" && tValue & return after tSaid
   end repeat
   if tSaid is not empty then TestDiagnostic tSaid
   TestAssert "they have nothing to say", tSaid is empty
end TestFunctionsWithoutTheirParameter

on TestPermissionsWithoutAName
   local tThere, tGiven
   put androidPermissionExists() into tThere
   put androidHasPermission() into tGiven
   TestAssert "there is none", tThere is false
   TestAssert "none is given", tGiven is not true
end TestPermissionsWithoutAName

on TestCommandsOfControlsWithoutTheirParameters
   mobileControlSet
   mobileControlSet "no such control"
   mobileControlDo
   mobileControlDelete
   TestAssert "no control is made", mobileControls() is empty
end TestCommandsOfControlsWithoutTheirParameters

on TestANotificationWithoutADate
   local tBefore, tAfter
   put mobileGetRegisteredNotifications() into tBefore
   mobileCreateLocalNotification "a text"
   put mobileGetRegisteredNotifications() into tAfter
   TestAssert "no notification is made", tAfter is tBefore
end TestANotificationWithoutADate

-- This phone has no such protection, and the file stays as it is
on TestTheProtectionOfAFile
   local tResult
   iphoneSetFileDataProtection specialFolderPath("documents") & "/no such file", "complete"
   put the result into tResult
   TestAssert "the script goes on", tResult is empty
end TestTheProtectionOfAFile

-- Each of these two ended the app
on TestPropertiesOfNativeControls
   local tScrolls, tSize
   mobileControlCreate "input", "an input"
   put mobileControlGet("an input", "scrollingEnabled") into tScrolls
   mobileControlDelete "an input"
   mobileControlCreate "player", "a player"
   put mobileControlGet("a player", "naturalSize") into tSize
   mobileControlDelete "a player"
   TestAssert "whether an input scrolls", tScrolls is among the items of "true,false"
   TestAssert "the size of a video that is not there", tSize is "0,0"
end TestPropertiesOfNativeControls

-- Three letters that no native text has: one of Polish, one of Japanese, and an emoji
private function everyAlphabet
   return numToCodepoint(0x141) & numToCodepoint(0x65E5) & numToCodepoint(0x1F389)
end everyAlphabet

-- On a phone in Arabic, Persian or Bengali these were all 0
on TestTheSizeOfTheScreen
   local tScreen, tWorking, tEffective
   put the screenRect into tScreen
   put the working screenRect into tWorking
   put the effective working screenRect into tEffective
   TestDiagnostic tScreen & "; working" && tWorking & "; effective" && tEffective
   TestAssert "the screen has a size", item 3 of tScreen > item 1 of tScreen and item 4 of tScreen > item 2 of tScreen
   TestAssert "what is left of it for a stack has one", \
         item 3 of tWorking > item 1 of tWorking and item 4 of tWorking > item 2 of tWorking
   TestAssert "and what the keyboard leaves", \
         item 3 of tEffective > item 1 of tEffective and item 4 of tEffective > item 2 of tEffective
end TestTheSizeOfTheScreen

-- Its texts came back with a ? for each such letter, and on a phone in Arabic it was not
-- found again, and not taken away
on TestANotificationComesBackAsItWasMade
   local tText, tId, tDetails, tAfter, tSays, tError
   put everyAlphabet() into tText
   mobileCreateLocalNotification "a" & tText, "b" & tText, "c" & tText, the seconds + 3600, false, 0
   put the result into tId
   TestDiagnostic "its number:" && tId
   TestAssert "it has a number", tId is an integer and tId > 0
   try
      put mobileGetNotificationDetails(tId) into tDetails
   catch tError
      TestDiagnostic tError
   end try
   TestAssert "its text", tDetails["body"] is "a" & tText
   TestAssert "its title", tDetails["title"] is "b" & tText
   TestAssert "what it brings", tDetails["payload"] is "c" & tText
   mobileCancelLocalNotification tId
   try
      put mobileGetNotificationDetails(tId) into tAfter
   catch tError
      put "it is gone" into tSays
   end try
   TestAssert "none once it is taken away", tSays is "it is gone" or tAfter["body"] is empty
end TestANotificationComesBackAsItWasMade

on TestAVideoWithANameInEveryAlphabet
   local tFile, tBack, tUrl, tUrlBack
   put specialFolderPath("documents") & "/" & everyAlphabet() & ".mp4" into tFile
   put "http://localhost/" & everyAlphabet() & ".mp4" into tUrl
   mobileControlCreate "player", "a player"
   mobileControlSet "a player", "filename", tFile
   put mobileControlGet("a player", "filename") into tBack
   mobileControlSet "a player", "filename", tUrl
   put mobileControlGet("a player", "filename") into tUrlBack
   mobileControlDelete "a player"
   TestAssert "a file", tBack is tFile
   TestAssert "an address", tUrlBack is tUrl
end TestAVideoWithANameInEveryAlphabet

on browserFinishedLoading
   put true into sPageLoaded
end browserFinishedLoading

-- A browser control with a page in it
private command makeAPage
   local tUntil
   put false into sPageLoaded
   mobileControlCreate "browser", "a browser"
   mobileControlDo "a browser", "load", "http://localhost/", "<html><body>a page</body></html>"
   put the milliseconds + 20000 into tUntil
   repeat until sPageLoaded or the milliseconds > tUntil
      wait 100 milliseconds with messages
   end repeat
   TestAssert "the page is there", sPageLoaded
end makeAPage

-- The answer is known by a number in the script that the page gets. On a phone in Arabic
-- it was not that number, and the result was "error", after half a minute
on TestAPageAnswersAScript
   local tSum, tText
   makeAPage
   mobileControlDo "a browser", "execute", "1 + 1"
   put the result into tSum
   mobileControlDo "a browser", "execute", "document.body.textContent + '" & everyAlphabet() & "'"
   put the result into tText
   mobileControlDelete "a browser"
   TestAssert "a number", tSum is 2
   TestAssert "a text", tText is "a page" & everyAlphabet()
end TestAPageAnswersAScript

-- Each tab of the script was a return for the page: this script was an error
on TestATabInThePagesScript
   local tText
   makeAPage
   mobileControlDo "a browser", "execute", "'a" & tab & "b' // a" & tab & "note"
   put the result into tText
   mobileControlDelete "a browser"
   TestAssert "it is a tab", tText is "a" & tab & "b"
end TestATabInThePagesScript
