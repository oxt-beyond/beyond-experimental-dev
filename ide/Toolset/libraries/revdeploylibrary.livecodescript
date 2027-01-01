script "revDeployLibrary"
-- Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
-- (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
-- Seth Morrow (2026); its Git history and CHANGELOG.md say what changed.

-- (older scripts call the handlers by names that begin with "rev")
alias "rev*" for "oxt*"

on extensionInitialize
   if the target is me then
      insert the script of me into back
   end if
end extensionInitialize

on extensionFinalize
   if the target is me then
      remove the script of me from back
   end if
end extensionFinalize

////////////////////////////////////////////////////////////////////////////////

-- A stack can be configured to be deployable to any number of different platforms.
-- This presents a usability problem when switching between stacks configured for
-- different platforms.
-- To resolve this, we keep track of the last selected target for each platform and the
-- order in which other platforms were last selected.
-- The 'Test Target' menu disables all targets for which the current stack is not
-- configured for.
-- The current 'Test Target' is determined to be the first platform in the platform choice
-- history for which the stack is configured. This is then used to pick the last chosen
-- target for this platform.

constant kSupportedPlatforms = "Android Desktop Emscripten"

-- The mapping from deploy target to platform
local sDeployTargetPlatforms

-- The currently chosen deploy target for each platform
local sDeployTargets
-- The ordered list of platforms, in order of last choice
local sDeployPlatforms

-- Used to stop DeployAction being executed inside itself
local sDeployActionInProgress

-- This method is invoked by the menu bar when the user elects to test the
-- current stack.
command oxtIDEDeployAction
   if sDeployActionInProgress then
      exit oxtIDEDeployAction
   end if
   
   -- Get the stack we are dealing with
   local tStack
   put the mainStack of the topStack into tStack
   
   -- Make sure we save the stack if it needs it
   set the defaultStack to tStack
   if not oxtSaveCheck(tStack) then
      exit oxtIDEDeployAction
   end if
   
   -- Get the target
   local tTarget
   put oxtIDEDeployGetTarget() into tTarget
   
   -- Get the target platform
   local tPlatform
   put sDeployTargetPlatforms[tTarget] into tPlatform
   
   put true into sDeployActionInProgress
   
   -- Invoke the action in the appropriate platform-specific library
   local tError
   if there is a stack ("revDeployLibrary" & tPlatform)  then
      dispatch "deployDo" to stack ("revDeployLibrary" & tPlatform)  with tStack, tTarget
      put the result into tError
   else
      put "Unknown deployment platform - " & tPlatform into tError
   end if
   
   -- Report an error if one occurred
   if tError is not empty then
      if oxtTestEnvironment() then
         return tError
      else
         answer error tError
      end if
   end if
   
   put false into sDeployActionInProgress
end oxtIDEDeployAction

-- This method is invoked (currently) by the standalone builder to deploy a mobile
-- platform (not currently used as more work is needed to extricate standalone
-- building from the standalone settings main stack).
command oxtIDEDeployBuild pPlatform, pTargetStack, pOutputFolder
   -- Make sure we are dealing with main stack
   put the mainStack of stack pTargetStack into pTargetStack
   
   -- Dispatch the action to the platform-specific library
   dispatch "deployBuild" to stack ("revDeployLibrary" & pPlatform) with pTargetStack, pOutputFolder
end oxtIDEDeployBuild

-- This method is invoked by the menu bar to construct the current list of targets.
-- It returns an array, one element per platform; each element consisting of the list
-- of possible targets.
function oxtIDEDeployListTargets
   local tTargets
   repeat for each word tPlatform in kSupportedPlatforms
      if there is not a stack ("revDeployLibrary" & tPlatform) then
         next repeat
      end if
      
      dispatch function "deployListTargets" to stack ("revDeployLibrary" & tPlatform) 
      if it is "handled" and the result is not empty then
         put the result into tTargets[tPlatform]
      end if
   end repeat
   return tTargets
end oxtIDEDeployListTargets

-- This method is invoked by the menu bar when the user selects a different deploy
-- target.
command oxtIDEDeploySetTarget pTarget
   local tPlatform
   put sDeployTargetPlatforms[pTarget] into tPlatform
   delete item itemOffset(tPlatform, sDeployPlatforms) of sDeployPlatforms
   put tPlatform, sDeployPlatforms into sDeployPlatforms
   put pTarget into sDeployTargets[tPlatform]
   set the cDeployPlatforms of stack "revPreferences" to sDeployPlatforms
   set the cDeployTargets of stack "revPreferences" to sDeployTargets
end oxtIDEDeploySetTarget

-- This method returns the current target of the 'Deploy' action.
function oxtIDEDeployGetTarget
   if the mode of the topStack is 1 then
      local tStack
      put the mainStack of the topStack into tStack
      repeat for each item tPlatform in sDeployPlatforms
         if the cRevStandaloneSettings[tPlatform] of stack tStack then
            return sDeployTargets[tPlatform]
         end if
         
         if there is a stack ("revDeployLibrary" & tPlatform) then
            dispatch function "deployListTargets" to stack ("revDeployLibrary" & tPlatform) 
            if it is "handled" and the result is not empty then
               
               local tTarget
               repeat for each line tTarget in the result
                  if the cRevStandaloneSettings[tTarget] of stack tStack then
                     return sDeployTargets[tPlatform]
                  end if
               end repeat
            end if
         end if
      end repeat
   end if
   
   return empty
end oxtIDEDeployGetTarget

-- This method returns true if deployment is possible with the given platform to the
-- current top stack
function oxtIDEDeployIsPossible pPlatform
   if the mode of the topStack is not 1 then
      return false
   end if
   
   local tStack
   put the mainStack of the topStack into tStack
   if the cRevStandaloneSettings[pPlatform] of stack tStack then
      return true
   end if
   
   if there is a stack ("revDeployLibrary" & pPlatform) then
      dispatch function "deployListTargets" to stack ("revDeployLibrary" & pPlatform) 
      if it is "handled" and the result is not empty then
         
         local tTarget
         repeat for each line tTarget in the result
            if the cRevStandaloneSettings[tTarget] of stack tStack then
               return true
            end if
         end repeat
      end if
   end if
   
   return false
end oxtIDEDeployIsPossible

-- This method is called on startup to initialize the deployment library. This includes
-- attempting to auto-configure any SDKs and such if necessary.
command oxtIDEDeployInitialize
   repeat for each word tPlatform in kSupportedPlatforms
      if there is not a stack ("revDeployLibrary" & tPlatform) then
         next repeat
      end if
      
      dispatch command "deployInitialize" to stack ("revDeployLibrary" & tPlatform) 
   end repeat
   
   local tDeployPlatforms, tDeployTargets
   put the cDeployPlatforms of stack "revPreferences" into tDeployPlatforms
   put the cDeployTargets of stack "revPreferences" into tDeployTargets
   if tDeployPlatforms is not empty then
      put tDeployPlatforms into sDeployPlatforms
      put tDeployTargets into sDeployTargets
   end if
end oxtIDEDeployInitialize

on oxtIDEDeployTargetsChanged
   put empty into sDeployTargetPlatforms
   repeat for each word tPlatform in kSupportedPlatforms
      if there is not a stack ("revDeployLibrary" & tPlatform) then
         next repeat
      end if
      
      dispatch function "deployListTargets" to stack ("revDeployLibrary" & tPlatform) 
      if it is "handled" and the result is not empty then
         repeat for each line tTarget in the result
            put tPlatform into sDeployTargetPlatforms[tTarget]
         end repeat
      end if
   end repeat
end oxtIDEDeployTargetsChanged

////////////////////////////////////////////////////////////////////////////////
//
//  Preferences require access to various specific aspects of deployment config, so these
//  calls provide this in a sane manner.
//

-- OXT-Beyond does not build for iOS, so the iOS deploy library
-- (revDeployLibraryiOS) is no longer part of the IDE. These wrappers stay,
-- because the Preferences' Mobile Support card and other stacks call
-- them, and answer as the library did on a computer with no usable Xcode:
-- no SDKs and no simulators, so the card's iOS group stays disabled.
-- oxtIDEDeployIOSSanitizeSystemVersion answers 0, below the 10.7 the card
-- asks for, so that it never reaches the library's other handlers.

function oxtIDEDeployIOSIsValidSDK pVersion, pPath
   return false
end oxtIDEDeployIOSIsValidSDK

function oxtIDEDeployIOSGetSimulatorVersions
   return empty
end oxtIDEDeployIOSGetSimulatorVersions

function oxtIDEDeployIOSGetSDKVersions
   return empty
end oxtIDEDeployIOSGetSDKVersions

// SN-2015-05-01: [[ Refactor iOS SDK Version ]] Wrappers added
function oxtIDEDeployIOSGetMinimumVersions
   return empty
end oxtIDEDeployIOSGetMinimumVersions

function oxtIDEDeployIOSGetIphoneOSes
   return empty
end oxtIDEDeployIOSGetIphoneOSes

command oxtIDEDeployIOSUpdateSimulators
end oxtIDEDeployIOSUpdateSimulators

command oxtIDEDeployIOSUpdateSDKs
end oxtIDEDeployIOSUpdateSDKs

function oxtIDEDeployIOSUsableSDKs
   return empty
end oxtIDEDeployIOSUsableSDKs

function oxtIDEDeployIOSGetDeviceSDK pVersion
   return empty
end oxtIDEDeployIOSGetDeviceSDK

function oxtIDEDeployIOSSanitizeSystemVersion
   return 0
end oxtIDEDeployIOSSanitizeSystemVersion

//SN-2015-04-30: [[ Bug 15300 ]]  Refactor functions used from revDeployLibraryIOS
function oxtIDEDeployIOSGetInvalidityMessage piOSXcodePairs
   return empty
end oxtIDEDeployIOSGetInvalidityMessage

function oxtIDEDeployIOSGetLatestSDKInstalled @rVersion
   put empty into rVersion
   return false
end oxtIDEDeployIOSGetLatestSDKInstalled

////////////////////////////////////////////////////////////////////////////////
//
//  Preferences require access to various specific aspects of deployment config, so these
//  calls provide this in a sane manner.
//

function oxtIDEDeployAndroidRequiredSDK
   dispatch function "deployRequiredSDK" to stack "revDeployLibraryAndroid"
   return the result
end oxtIDEDeployAndroidRequiredSDK

function oxtIDEDeployAndroidIsValidSDK pPath
   dispatch function "deployIsValidSDK" to stack "revDeployLibraryAndroid" with pPath
   return the result
end oxtIDEDeployAndroidIsValidSDK

function oxtIDEDeployAndroidIsValidJDK pPath
   dispatch function "deployIsValidJDK" to stack "revDeployLibraryAndroid" with pPath
   return the result
end oxtIDEDeployAndroidIsValidJDK

function oxtIDEDeployAndroidGetJDK
   dispatch function "deployGetJDK" to stack "revDeployLibraryAndroid"
   return the result
end oxtIDEDeployAndroidGetJDK

command oxtIDEDeployAndroidInitialize
   dispatch "deployInitialize" to stack "revDeployLibraryAndroid"
end oxtIDEDeployAndroidInitialize


// SN-2015-05-13: [[ AndroidVersions ]] Make the available Android minimum versions
//  something changeable from a script-only stack
function oxtIDEDeployAndroidGetVersionsList
   local tMap
   dispatch function "deployGetVersionsMap" to stack "revDeployLibraryAndroid"
   put the result into tMap
   combine tMap with return
   return tMap
end oxtIDEDeployAndroidGetVersionsList

function oxtIDEDeployAndroidApiFromVersion pVersion
   dispatch function "deployGetApiFromVersion" to stack "revDeployLibraryAndroid" with pVersion
   return the result
end oxtIDEDeployAndroidApiFromVersion

function oxtIDEDeployAndroidGetAPIsList
   local tMap,tAPIs
   dispatch function "deployGetVersionsMap" to stack "revDeployLibraryAndroid"
   put the result into tMap
   put the keys of tMap into tAPIs
   replace return with comma in tAPIs
   sort items of tAPIs numeric ascending
   return tAPIs
end oxtIDEDeployAndroidGetAPIsList

////////////////////////////////////////////////////////////////////////////////
