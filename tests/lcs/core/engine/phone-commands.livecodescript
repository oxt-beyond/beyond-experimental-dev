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
