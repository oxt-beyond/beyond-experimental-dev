script "revStandaloneSettingsRows"
-- OXT-Beyond: the settings of Standalone Settings, without the window: which
-- there are, in what sections, what each is called and explained with, what
-- it is now, what it was to begin with, and what happens when it is changed.
--
-- The window (oxtStandaloneSettings, beside this file) shows them through
-- revSettingsKit, and calls the handlers that follow with "dispatch":
--
--    function saTake(pStack)          takes the stack pStack, by the short name
--                                     of a main stack, and returns whether that
--                                     wrote something into it (see saStart)
--    command saRead                   looks what its settings are now
--    function saSettings()            all of it, as skTake of the kit takes it;
--                                     other rows after some changes: saNews()
--    function saNews()                true once after a change that brings or
--                                     takes away rows
--    function saValue(pKey)           what a setting is now
--    function saSet(pKey, pValue)     changes it; returns nothing, or why not
--    function saDefault(pKey)         what it was to begin with
--    function saDo(pKey)              the button of a row; returns what it says
--    function saAdd(pKey, pFiles)     adds files to a list; returns what it says
--    command saPick pKey, pLines      other lines of a list are chosen
--
-- The settings are in the stack, in its custom property set
-- "cRevStandaloneSettings", where the standalone builder reads them, under
-- the names they have had since LiveCode: a script, and a release from before
-- this window, finds them all.
--
-- Looking at them changes nothing. What a stack has no value for is shown as
-- the builder takes it, and is kept in the stack with the first change.

-- What saSettings returns, and for each setting (["row"][key]) also
--    ["set"]      its name among the stack's settings
--    ["empty"]    what it is taken for when it has no value
local sSa
-- The section and the card that are described now
local sSaSection, sSaCard
-- Whether the rows are others than those that saSettings returned last
local sSaNews
-- The stack, by its name, and its settings: what it has, and that with what it
-- has no value for
local sSaStack, sSaHas, sSaNow
-- What a stack of a name begins with, by the name
local sSaFirst
-- The files of its stacks: ["full"], ["relative"] and ["missing"], each a list
-- of lines; and the numbers of the lines that are chosen
local sSaStacks, sSaPicked
-- The profiles of its objects, one a line, when they have been looked for; and
-- whether the ones to keep are being chosen, while none is
local sSaProfiles, sSaSomeProfiles
-- What can be included, in the order it is listed; and what the last search
-- found, in words
local sSaInclusions, sSaFound
-- Whether a Mac's Info.plist is to be a file of the user's own, while none is
-- chosen yet
local sSaOwnPlist

-- The engines there are to build with
constant kMacTargets = "MacOSX x86-64,MacOSX x64-ARM64,MacOSX x86-32,MacOSX,MacOSX PowerPC-32"
constant kWindowsTargets = "Windows x86-64,Windows"
constant kLinuxTargets = "Linux x64,Linux,Linux arm64,Linux ARMv6-HF"
constant kAndroidKinds = "arm64,armv7,x86_64,x86"
-- The settings of a Mac that is 32-bit: there is no such engine any more, and
-- the builder makes an application for 64-bit Intel Macs of each
constant kOldMacTargets = "MacOSX x86-32,MacOSX,MacOSX PowerPC-32"
-- What an Android application can ask for: the name that the builder writes
-- into it|what it is called here|what it is for
constant kPermissions = "INTERNET|Internet|Load from and send to the internet.;CAMERA|Camera|Take pictures and videos.;ACCESS_FINE_LOCATION|Exact location|Where the device is, by GPS.;ACCESS_COARSE_LOCATION|Approximate location|Where the device is, by the networks around it.;READ_CONTACTS|Read contacts|;WRITE_CONTACTS|Change contacts|;POST_NOTIFICATIONS|Notifications|Android 13 and newer ask the user when the first one is made.;VIBRATE|Vibration|;WAKE_LOCK|Keep the screen on|For scripts that turn the idle timer off.;ACCESS_LOCAL_NETWORK|Local network|Printers, boards and other devices nearby. Android 17 asks the user for it.;WRITE_EXTERNAL_STORAGE|External storage|Folders outside of the application, up to Android 12. Later ones do not need it.;AD|Advertising|For scripts that show ads."
-- What it can need of a device, in the same way
constant kCapabilities = "hardware.camera|Camera;hardware.camera.autofocus|Camera with autofocus;hardware.camera.flash|Camera flash;hardware.camera.front|Front camera;hardware.sensor.accelerometer|Accelerometer;hardware.telephony|Telephone;hardware.telephony.cdma|Telephone, CDMA;hardware.telephony.gsm|Telephone, GSM;hardware.faketouch|A touchscreen, or a mouse in its place;hardware.touchscreen|Touchscreen;hardware.touchscreen.multitouch|Two fingers;hardware.touchscreen.multitouch.distinct|Two fingers, told apart;hardware.touchscreen.multitouch.jazzhand|Five fingers or more"
-- What a name cannot have: it is a file's and a folder's name too
constant kNoName = "\ / : * ? < > |"

-- (older scripts call the handlers by names that begin with "rev")
alias "rev*" for "oxt*"

################################################################################
#
# The stack and its settings
#

function saTake pStack
   local tGaps
   if pStack is not sSaStack then
      put empty into sSaProfiles
      put false into sSaSomeProfiles
      put 1 into sSaPicked
      put false into sSaOwnPlist
      put empty into sSaFound
   end if
   put pStack into sSaStack
   put empty into sSa
   -- (an extension may have been installed meanwhile)
   put empty into sSaInclusions
   saRead
   put saStart(sSaStack, sSaHas) into tGaps
   if tGaps is not empty then
      -- the builder would take another value than the window shows
      saKeep tGaps
      return true
   end if
   return false
end saTake

function saStack
   return sSaStack
end saStack

command saRead
   local tWas
   put saShape() into tWas
   put the customProperties["cRevStandaloneSettings"] of stack sSaStack into sSaHas
   put saWhole(sSaHas) into sSaNow
   put empty into sSaStacks
   if saShape() is not tWas then
      put true into sSaNews
   end if
end saRead

-- The settings that decide which rows there are
private function saShape
   local tKey, tShape
   repeat for each item tKey in "inclusions,includeProfiles,setToProfile,Android,Emscripten"
      put sSaNow[tKey] & numToChar(1) after tShape
   end repeat
   put the keys of sSaNow["android,application permissions"] & numToChar(1) & \
         the keys of sSaNow["android,device capabilities"] after tShape
   repeat for each item tKey in kOldMacTargets
      put sSaNow[tKey] & numToChar(1) after tShape
   end repeat
   return tShape
end saShape

-- The settings pSettings with what they have no value for
private function saWhole pSettings
   local tGaps, tKey, tSettings
   put pSettings into tSettings
   put saStart(sSaStack, tSettings) into tGaps
   repeat for each key tKey in tGaps
      put tGaps[tKey] into tSettings[tKey]
   end repeat
   oxtSBDefaultStandaloneSettings sSaStack, tSettings
   -- (the standard icons are the builder's when there is none. Their path
   -- was kept, which is another on another computer: then the builder said
   -- that it did not find them)
   repeat for each item tKey in "iconFile,documentIconFile"
      if pSettings["Windows," & tKey] is empty then
         put empty into tSettings["Windows," & tKey]
      end if
   end repeat
   return tSettings
end saWhole

-- The settings a stack starts with when it has none, where the library's own
-- leave a gap. They have the name of the user's company in them, which
-- LiveCode asked for and OXT-Beyond does not have, so a Mac's identifier was
-- "com..mystack" (macOS wants a name between two dots) and both copyright
-- notices had two spaces after the year. The identifier has the words of
-- Android's. What a stack has already is kept, and the library's own
-- (oxtSBDefaultStandaloneSettings) are as they were. Returns the ones that
-- pSettings has no value for, by their names.
private function saStart pName, pSettings
   local tDefaults, tKey, tGap, tStart
   if the cUserOrganisation of stack "Home" is not empty then
      return empty
   end if
   put pSettings into tDefaults
   oxtSBDefaultStandaloneSettings pName, tDefaults
   if pSettings["OSX,identifier"] is empty and tDefaults["OSX,identifier"] begins with "com.." then
      put "com.yourcompany." & char 6 to -1 of tDefaults["OSX,identifier"] into tStart["OSX,identifier"]
   end if
   repeat for each item tKey in "OSX;copyright,Windows;LegalCopyright"
      replace ";" with comma in tKey
      if pSettings[tKey] is not empty then
         next repeat
      end if
      put offset("  ", tDefaults[tKey]) into tGap
      if tGap is 0 then
         next repeat
      end if
      put tDefaults[tKey] into tStart[tKey]
      delete char tGap of tStart[tKey]
   end repeat
   return tStart
end saStart

-- What a stack of the name pName begins with
private function saFirst pName
   local tFirst, tKey, tStart
   if sSaFirst[pName] is not an array then
      put saStart(pName, empty) into tStart
      repeat for each key tKey in tStart
         put tStart[tKey] into tFirst[tKey]
      end repeat
      oxtSBDefaultStandaloneSettings pName, tFirst
      put empty into tFirst["Windows,iconFile"]
      put empty into tFirst["Windows,documentIconFile"]
      put empty into sSaFirst
      put tFirst into sSaFirst[pName]
   end if
   return sSaFirst[pName]
end saFirst

-- Keeps the settings pChanges, by their names, in the stack, and takes those
-- out whose names are the lines of pGone. Another script may have changed some
-- since they were read: those it changed stay.
private command saKeep pChanges, pGone
   local tKey
   put the customProperties["cRevStandaloneSettings"] of stack sSaStack into sSaHas
   put saWhole(sSaHas) into sSaNow
   repeat for each key tKey in pChanges
      put pChanges[tKey] into sSaNow[tKey]
   end repeat
   repeat for each line tKey in pGone
      delete variable sSaNow[tKey]
   end repeat
   put sSaNow into sSaHas
   set the customProperties["cRevStandaloneSettings"] of stack sSaStack to sSaNow
   oxtIDESetEdited sSaStack
end saKeep

private command saKeepOne pSetting, pValue
   local tChanges
   put pValue into tChanges[pSetting]
   saKeep tChanges
end saKeepOne

-- Whether one of the settings pNames, an item each, is on
private function saAnyOn pNames
   local tName
   repeat for each item tName in pNames
      if sSaNow[tName] is true then
         return true
      end if
   end repeat
   return false
end saAnyOn

-- The path of a file as the stack keeps it: from the stack's folder when it is
-- in there, so that both can be moved together
private function saFromStack pPath
   local tFolder
   put saFolder() into tFolder
   if tFolder is not empty and pPath begins with tFolder then
      return char (the number of chars of tFolder + 1) to -1 of pPath
   end if
   return pPath
end saFromStack

-- The stack's folder, with its slash, and nothing when the stack has no file
function saFolder
   local tFile
   put the effective filename of stack sSaStack into tFile
   if tFile is empty then
      return empty
   end if
   set the itemDelimiter to slash
   return item 1 to -2 of tFile & slash
end saFolder

################################################################################
#
# What a setting is
#

function saValue pKey
   local tRow, tValue
   put sSa["row"][pKey] into tRow
   switch pKey
      case "mac_on"
         return saAnyOn(kMacTargets)
      case "win_on"
         return saAnyOn(kWindowsTargets)
      case "linux_on"
         return saAnyOn(kLinuxTargets)
      case "android_on"
         return saAndroidKinds() is not empty
      case "web_on"
         return saAnyOn("Emscripten")
      case "builds"
         return saBuildsFor()
      case "folderIs"
         return sSaNow["defaultBuildFolder"] is not empty
      case "profiles"
         return saProfileWay()
      case "stackFiles"
         return saStackLines()
      case "stacksRemove"
         return 1 is not among the items of sSaPicked
      case "files"
         return saFileLines()
      case "moveSubstacks"
      case "renameGeneric"
      case "substackFolder"
         return saOfPicked(tRow["set"], tRow["kind"])
      case "movesSubstacks"
         return saOfPicked("moveSubstacks", "switch")
      case "find"
         return empty
      case "found"
         return sSaFound
      case "target_MacOSX x86-64"
         return sSaNow["MacOSX x64-ARM64"] is not true and \
               (sSaNow["MacOSX x86-64"] is true or saAnyOn(kOldMacTargets))
      case "mac_ownPlist"
         return sSaNow["OSX,plist"] is not empty or sSaOwnPlist is true
      case "win_icon"
      case "win_docIcon"
         return saWindowsIcon(tRow["set"])
      case "win_fileVersion"
      case "win_productVersion"
         return saVersion(tRow["set"])
      case "android_label"
         if sSaNow["android,label"] is empty then
            return sSaNow["name"]
         end if
         break
      case "android_ownKey"
         return sSaNow["android,signing"] is not "Sign for development only" and sSaNow["android,signing"] is not "Do not sign"
      case "android_engine"
         return sSaNow["android,engine"] is "beyond"
      case "android_bought"
         return sSaNow["android,inAppPurchasing"] is true or sSaNow["android,application permissions"]["BILLING"] is true
      case "android_boughtGoogle"
         return saValue("android_bought") and saValue("android_store") is "Google"
      case "android_boughtSamsung"
         return saValue("android_bought") and saValue("android_store") is "Samsung"
      case "android_adaptiveOn"
         return sSaNow["android,adaptive icon"] is not empty
      case "android_backColor"
         return saAndroidColor(sSaNow["android,adaptive icon background"])
      case "web_color"
         return saWebColor(sSaNow["emscripten,backgroundColor"])
   end switch
   if pKey begins with "include_" then
      return saIsIncluded(tRow["inclusion"])
   end if
   if pKey begins with "own_" then
      return saOwnValue(tRow)
   end if
   if pKey begins with "arch_" then
      return tRow["arch"] is among the items of saAndroidKinds()
   end if
   if pKey begins with "perm_" then
      -- (the builder writes each that there is a key for, whatever it has)
      return tRow["name"] is among the keys of sSaNow["android,application permissions"]
   end if
   if pKey begins with "need_" then
      if tRow["name"] is not among the keys of sSaNow["android,device capabilities"] then
         return "none"
      end if
      return sSaNow["android,device capabilities"][tRow["name"]]
   end if
   if pKey begins with "destroy_" then
      return the cRevStandaloneSettings["destroyStack"] of tRow["object"] is true
   end if
   if pKey begins with "profile_" then
      return tRow["profile"] is among the lines of sSaNow["includeProfiles"]
   end if
   put sSaNow[tRow["set"]] into tValue
   if tRow["kind"] is "switch" then
      if tValue is empty and tRow["empty"] is true then
         return true
      end if
      return tValue is true
   end if
   if tValue is empty then
      return tRow["empty"]
   end if
   return tValue
end saValue

-- What it was to begin with
function saDefault pKey
   local tRow, tValue
   put sSa["row"][pKey] into tRow
   switch pKey
      case "name"
         return sSaStack
      case "profiles"
         return "none"
      case "win_icon"
      case "win_docIcon"
      case "android_backColor"
      case "web_color"
         return empty
      case "win_fileVersion"
      case "win_productVersion"
         return "1.0.0.0"
      case "android_label"
         return sSaNow["name"]
      case "android_bought"
      case "android_engine"
         return false
   end switch
   if pKey begins with "perm_" or pKey begins with "destroy_" or pKey begins with "arch_" or pKey begins with "include_" or \
         pKey begins with "profile_" then
      return false
   end if
   if pKey begins with "need_" then
      return "none"
   end if
   if pKey begins with "own_" then
      return tRow["first"]
   end if
   if tRow["set"] is empty then
      return empty
   end if
   put saFirst(sSaNow["name"]) into tValue
   put tValue[tRow["set"]] into tValue
   if tRow["kind"] is "switch" then
      if tValue is empty and tRow["empty"] is true then
         return true
      end if
      return tValue is true
   end if
   if tValue is empty then
      return tRow["empty"]
   end if
   return tValue
end saDefault

-- Which systems the stack is built for, in words
private function saBuildsFor
   local tAll, tPart, tList
   put saSystem("Windows", "Windows x86-64|64-bit;Windows|32-bit") & return & \
         saSystem("Mac", "MacOSX x86-64|Intel;MacOSX x64-ARM64|Apple silicon;MacOSX x86-32|Intel;MacOSX|Intel;MacOSX PowerPC-32|Intel") & return & \
         saSystem("Linux", "Linux x64|64-bit;Linux|32-bit;Linux arm64|64-bit ARM;Linux ARMv6-HF|32-bit ARM") & return & \
         saSystem("Android", "Android|") & return & saSystem("the web", "Emscripten|") into tAll
   repeat for each line tPart in tAll
      if tPart is not empty then
         put tPart & return after tList
      end if
   end repeat
   delete the last char of tList
   if tList is empty then
      return "Nothing yet. Choose a system at the left, and turn on what to build for."
   end if
   put saListed(tList) into tList
   put toUpper(char 1 of tList) into char 1 of tList
   return tList & "."
end saBuildsFor

private function saSystem pName, pTargets
   local tTarget, tKinds, tOn
   replace ";" with return in pTargets
   set the itemDelimiter to "|"
   put false into tOn
   repeat for each line tTarget in pTargets
      if sSaNow[item 1 of tTarget] is true then
         put true into tOn
         if item 2 of tTarget is not empty and item 2 of tTarget is not among the lines of tKinds then
            put item 2 of tTarget & return after tKinds
         end if
      end if
   end repeat
   if not tOn then
      return empty
   end if
   delete the last char of tKinds
   if tKinds is empty then
      return pName
   end if
   return pName && "(" & saListed(tKinds) & ")"
end saSystem

-- The lines of pLines as a sentence has them: a, b and c
private function saListed pLines
   local tCount
   put the number of lines of pLines into tCount
   if tCount < 2 then
      return pLines
   end if
   get line 1 to -2 of pLines
   replace return with ", " in it
   return it && "and" && line tCount of pLines
end saListed

################################################################################
#
# What happens when one is changed
#

function saSet pKey, pValue
   local tRow
   put sSa["row"][pKey] into tRow
   switch pKey
      case "name"
         return saSetName(pValue)
      case "folder"
         if pValue is not empty and there is no folder pValue then
            return "There is no such folder."
         end if
         saKeepOne "defaultBuildFolder", pValue
         return empty
      case "profiles"
         return saSetProfiles(pValue)
      case "moveSubstacks"
      case "renameGeneric"
         saSetPicked tRow["set"], pValue is true
         return empty
      case "substackFolder"
         if matchText(pValue, "[:/\\*?<>|]") then
            return "A folder's name cannot have any of these:" && kNoName
         end if
         saSetPicked tRow["set"], pValue
         return empty
      case "referencedFolder"
         if pValue is empty then
            put "Referenced Files" into pValue
         end if
         break
      case "copyReferenced"
         if pValue is true and sSaNow["ReferencedFilesDestination"] is empty then
            saKeepOne "ReferencedFilesDestination", "Referenced Files"
         end if
         break
      case "inclusionsWay"
         saKeepOne "inclusions", pValue
         put true into sSaNews
         return empty
      case "mac_ownPlist"
         put pValue is true into sSaOwnPlist
         if not sSaOwnPlist and sSaNow["OSX,plist"] is not empty then
            saKeepOne "OSX,plist", empty
         end if
         return empty
      case "mac_signature"
         if the number of chars of pValue is not 4 then
            return "A signature has four characters."
         end if
         break
      case "mac_identifier"
         if pValue is not empty and not matchText(pValue, "^[A-Za-z0-9-]+(\.[A-Za-z0-9-]+)+$") then
            return "That has letters, numbers and hyphens, with dots between them, as in com.yourcompany.yourapp."
         end if
         break
      case "mac_dialogIcon"
      case "mac_smallIcon"
      case "error_icon"
         if pValue is not empty and pValue is not an integer then
            return "That takes the ID of an image."
         end if
         break
      case "win_fileVersion"
      case "win_productVersion"
         return saSetVersion(tRow["set"], pValue)
      case "android_identifier"
         if pValue is not empty and not matchText(pValue, "(?i)^[a-z][a-z0-9_]*(\.[a-z][a-z0-9_]*)+$") then
            return "That has names with a dot between them, as in com.yourcompany.yourapp. Each begins with a letter, and has letters, numbers and _ only."
         end if
         break
      case "android_engine"
         if pValue is true then
            saKeepOne "android,engine", "beyond"
         else
            saKeepOne "android,engine", empty
         end if
         return empty
      case "android_bought"
         return saSetBought(pValue is true)
      case "android_documents"
         return saSetDocuments(pValue)
      case "android_backColor"
      case "web_color"
         return saSetColor(tRow["set"], pValue)
      case "web_title"
         put line 1 of pValue into pValue
         break
   end switch
   if pKey begins with "target_" then
      return saSetTarget(tRow["set"], pValue is true)
   end if
   if pKey begins with "include_" then
      saInclude tRow["inclusion"], pValue is true
      return empty
   end if
   if pKey begins with "own_" then
      return saSetOwn(tRow, pValue)
   end if
   if pKey begins with "arch_" then
      return saSetAndroidKind(tRow["arch"], pValue is true)
   end if
   if pKey begins with "perm_" then
      saSetNamed "android,application permissions", tRow["name"], pValue is true, true
      return empty
   end if
   if pKey begins with "need_" then
      saSetNamed "android,device capabilities", tRow["name"], pValue is not "none", pValue
      return empty
   end if
   if pKey begins with "destroy_" then
      saSetIn tRow["object"], "destroyStack", pValue is true
      return empty
   end if
   if pKey begins with "profile_" then
      return saKeepProfile(tRow["profile"], pValue is true)
   end if
   if tRow["set"] is empty then
      return empty
   end if
   if tRow["kind"] is "switch" then
      put pValue is true into pValue
   else if tRow["kind"] is "path" then
      put saFromStack(pValue) into pValue
   end if
   saKeepOne tRow["set"], pValue
   return empty
end saSet

-- The application's name. The other names, which begin with it, follow it as
-- long as nobody has written something else there.
private function saSetName pName
   local tOld, tNew, tKey, tChanges, tWas
   put word 1 to -1 of pName into pName
   if pName ends with ".exe" or pName ends with ".app" then
      delete char -4 to -1 of pName
   end if
   if pName is empty then
      return "An application needs a name."
   end if
   if oxtFolderNameIsIllegal(pName) then
      if the number of chars of pName > 246 then
         return "That is too long: a name has 246 letters at the most."
      end if
      return "A name cannot have any of these:" && kNoName && quote
   end if
   put sSaNow["name"] into tWas
   put saFirst(tWas) into tOld
   put saFirst(pName) into tNew
   repeat for each item tKey in "OSX;name,OSX;longVersion,OSX;info,OSX;identifier,Windows;ProductName,Windows;FileDescription"
      replace ";" with comma in tKey
      if sSaNow[tKey] is tOld[tKey] then
         put tNew[tKey] into tChanges[tKey]
      end if
   end repeat
   put pName into tChanges["name"]
   saKeep tChanges
   return empty
end saSetName

################################################################################
#
# Property profiles
#

-- What becomes of them: "none", "one" (every object is set to one of them),
-- "all" or "some"
private function saProfileWay
   if sSaNow["includeProfiles"] is "*" then
      return "all"
   end if
   if sSaNow["includeProfiles"] is not empty or sSaSomeProfiles is true then
      return "some"
   end if
   if sSaNow["setToProfile"] is not empty then
      return "one"
   end if
   return "none"
end saProfileWay

private function saSetProfiles pWay
   local tChanges, tProfiles
   put false into sSaSomeProfiles
   put empty into tChanges["includeProfiles"]
   put empty into tChanges["setToProfile"]
   switch pWay
      case "all"
         put "*" into tChanges["includeProfiles"]
         break
      case "one"
      case "some"
         put saProfiles() into tProfiles
         if tProfiles is empty then
            return "No object of this application has a profile."
         end if
         if pWay is "one" then
            put line 1 of tProfiles into tChanges["setToProfile"]
         else
            put true into sSaSomeProfiles
         end if
         break
   end switch
   saKeep tChanges
   put true into sSaNews
   return empty
end saSetProfiles

private function saKeepProfile pProfile, pOn
   local tKept
   put saWithout(sSaNow["includeProfiles"], pProfile) into tKept
   if pOn then
      put tKept & return & pProfile into tKept
      if char 1 of tKept is return then
         delete char 1 of tKept
      end if
   end if
   -- (while none is chosen, the choice is still to be made here)
   put true into sSaSomeProfiles
   saKeepOne "includeProfiles", tKept
   return empty
end saKeepProfile

-- The lines of pLines that are not pLine
private function saWithout pLines, pLine
   local tLine, tRest
   repeat for each line tLine in pLines
      if tLine is not pLine then
         put tLine & return after tRest
      end if
   end repeat
   delete the last char of tRest
   return tRest
end saWithout

-- The profiles that the objects of the application have. They are looked for
-- once, when they are needed: that reads every object of every stack file.
private function saProfiles
   if sSaProfiles is empty then
      put oxtGetPropertyProfilesList() into sSaProfiles
   end if
   return sSaProfiles
end saProfiles

-- (the classic window had this one. It asked a handler that there was not for
-- the stack files, and kept only the profiles of stacks: no profile of a card
-- or of a control was ever found)
function oxtGetPropertyProfilesList
   local tFiles, tFile, tStack, tStacks, tCard, tControl, tFound, tSeen, tLine, tList, tLocked
   oxtSBGetStackFilesList sSaStack, tFiles
   put the lockMessages into tLocked
   lock messages
   repeat for each line tFile in tFiles
      put the mainStack of stack tFile into tStacks
      put return & the substacks of stack tFile after tStacks
      repeat for each line tStack in tStacks
         if tStack is empty then
            next repeat
         end if
         put the long id of stack tStack of stack (line 1 of tStacks) into tStack
         put saProfilesOf(tStack) after tFound
         repeat with tCard = 1 to the number of cards of tStack
            put saProfilesOf(the long id of card tCard of tStack) after tFound
            repeat with tControl = 1 to the number of controls of card tCard of tStack
               put saProfilesOf(the long id of control tControl of card tCard of tStack) after tFound
            end repeat
         end repeat
      end repeat
   end repeat
   set the lockMessages to tLocked
   repeat for each line tLine in tFound
      if tLine is not empty and tSeen[tLine] is not true then
         put true into tSeen[tLine]
         put tLine & return after tList
      end if
   end repeat
   delete the last char of tList
   return tList
end oxtGetPropertyProfilesList

private function saProfilesOf pObject
   local tGeneral
   put the customProperties["cREVGeneral"] of pObject into tGeneral
   return tGeneral["profileList"] & return & tGeneral["masterName"] & return
end saProfilesOf

################################################################################
#
# The stack files
#

private command saLookForStacks
   if sSaStacks["full"] is empty then
      oxtSBRelativeStackFilesList sSaStack, sSaStacks, true
   end if
end saLookForStacks

private function saStackLines
   local tLine, tNumber, tFile, tLines
   saLookForStacks
   put 0 into tNumber
   repeat for each line tLine in sSaStacks["relative"]
      add 1 to tNumber
      put line tNumber of sSaStacks["full"] into tFile
      put tLine & tab after tLines
      if tNumber is 1 then
         put "The main stack" & tab & "soft" after tLines
      else if tFile is among the lines of sSaStacks["missing"] then
         put "Not found" & tab & "bad" after tLines
      end if
      put return after tLines
   end repeat
   delete the last char of tLines
   return tLines
end saStackLines

-- The files of the chosen lines that are there, one a line
private function saPickedFiles
   local tNumber, tFile, tFiles
   saLookForStacks
   repeat for each item tNumber in sSaPicked
      put line tNumber of sSaStacks["full"] into tFile
      if tFile is not empty and tFile is not among the lines of sSaStacks["missing"] then
         put tFile & return after tFiles
      end if
   end repeat
   delete the last char of tFiles
   return tFiles
end saPickedFiles

-- A setting of the chosen stack files, which each of them has in its own
-- settings. It is shown when all of them have the same.
private function saOfPicked pSetting, pKind
   local tFile, tValue, tShown, tFirst
   put true into tFirst
   repeat for each line tFile in saPickedFiles()
      put the cRevStandaloneSettings[pSetting] of stack tFile into tValue
      if pKind is "switch" then
         put tValue is true into tValue
      end if
      if tFirst then
         put tValue into tShown
         put false into tFirst
      else if tShown is not tValue then
         put empty into tShown
      end if
   end repeat
   if pKind is "switch" then
      return tShown is true
   end if
   return tShown
end saOfPicked

private command saSetPicked pSetting, pValue
   local tFile
   repeat for each line tFile in saPickedFiles()
      saSetIn the long id of stack tFile, pSetting, pValue
   end repeat
end saSetPicked

-- A setting of one stack of the application, in that stack. (They are in the
-- set where the main stack has all of its own.)
private command saSetIn pStack, pSetting, pValue
   set the cRevStandaloneSettings[pSetting] of pStack to pValue
   oxtIDESetEdited the short name of pStack
   if the short name of pStack is sSaStack then
      saRead
   end if
end saSetIn

command saPick pKey, pLines
   if pKey is "stackFiles" and pLines is not sSaPicked then
      put pLines into sSaPicked
      put true into sSaNews
   end if
end saPick

function saAdd pKey, pFiles
   if pKey is "stackFiles" then
      return saAddStacks(pFiles)
   end if
   return saAddFiles(pFiles)
end saAdd

-- Adds stack files to the application: before the others, as the classic
-- window did. Of a folder it takes the stacks that are in it.
private function saAddStacks pFiles
   local tFile, tFiles, tAdded, tThere, tNot, tLine, tInFolder
   saLookForStacks
   repeat for each line tFile in pFiles
      if there is a folder tFile then
         put 0 into tInFolder
         repeat for each line tLine in files(tFile)
            if char 1 of tLine is not "." and there is a stack (tFile & slash & tLine) then
               put tFile & slash & tLine & return after tFiles
               add 1 to tInFolder
            end if
         end repeat
         if tInFolder is 0 then
            put saFileName(tFile) & return after tNot
         end if
      else
         put tFile & return after tFiles
      end if
   end repeat
   repeat for each line tFile in tFiles
      if there is not a stack tFile then
         put saFileName(tFile) & return after tNot
         next repeat
      end if
      put the effective filename of stack tFile into tLine
      if tLine is among the lines of sSaStacks["full"] then
         put saFileName(tFile) & return after tThere
         next repeat
      end if
      set the stackFiles of stack sSaStack to \
            the short name of stack tFile & comma & saFromStack(tLine) & return & the stackFiles of stack sSaStack
      put saFileName(tFile) & return after tAdded
      put empty into sSaStacks
      saLookForStacks
   end repeat
   if tAdded is not empty then
      oxtIDESetEdited sSaStack
      put 1 into sSaPicked
      put true into sSaNews
   end if
   return saAddedWords(tThere, tNot, "no stack")
end saAddStacks

private function saFileName pFile
   set the itemDelimiter to slash
   return item -1 of pFile
end saFileName

-- What was not added, in words: what was there already, and what is no stack
private function saAddedWords pThere, pNot, pNotWhat
   local tWords
   if pThere is not empty then
      delete the last char of pThere
      if the number of lines of pThere is 1 then
         put pThere && "is in the list already." into tWords
      else
         put the number of lines of pThere && "of them are in the list already." into tWords
      end if
   end if
   if pNot is not empty then
      delete the last char of pNot
      if tWords is not empty then
         put space after tWords
      end if
      put saListed(pNot) && "is" && pNotWhat & "." after tWords
   end if
   return tWords
end saAddedWords

-- Takes the chosen stack files out of the application, and out of the stack
-- files of each of its stacks
private function saRemoveStacks
   local tNumber, tRemove, tChecked
   if 1 is among the items of sSaPicked or sSaPicked is empty then
      return "The main stack is the application itself: it stays."
   end if
   saLookForStacks
   repeat for each item tNumber in sSaPicked
      put line tNumber of sSaStacks["full"] & return after tRemove
   end repeat
   delete the last char of tRemove
   oxtRecursiveRemoveStackFiles sSaStack, tRemove, tChecked
   put 1 into sSaPicked
   put empty into sSaStacks
   put true into sSaNews
   return empty
end saRemoveStacks

-- Removes the stack files in pRemoveList (full paths, as the list of the stack
-- files has them) from the stackFiles of pStack and its substacks, and from
-- those of the stack files they name, recursively.
-- OXT-Beyond: a line whose stack could not be found was dropped too, so
-- removing one stack file silently removed every stack file whose file was
-- missing; such a line is now kept unless its path is in pRemoveList, which
-- is how the card removes it (issue #774). The substacks' lines were
-- compared with the main stack's, so every substack with stack files was
-- set again and marked edited; they are compared with their own.
on oxtRecursiveRemoveStackFiles pStack,pRemoveList, @xStackFileList
  local tNewStackFiles,tRef,tStack,tOldStackFiles
  put the stackFiles of stack pStack into tOldStackFiles
  repeat for each line tRef in tOldStackFiles
    if __KeepStackFileRef(pStack, tRef, pRemoveList, xStackFileList) then
      put tRef&cr after tNewStackFiles
    end if
  end repeat
  delete char -1 of tNewStackFiles
  if tNewStackFiles <> tOldStackFiles then
    set the stackFiles of stack pStack to tNewStackFiles
    oxtIDESetEdited the short name of stack pStack
  end if
  put "" into tNewStackFiles
  repeat for each line tStack in the substacks of stack pStack
    put the stackFiles of stack tStack of stack pStack into tOldStackFiles
    repeat for each line tRef in tOldStackFiles
      if __KeepStackFileRef(pStack, tRef, pRemoveList, xStackFileList) then
        put tRef&cr after tNewStackFiles
      end if
    end repeat
    delete char -1 of tNewStackFiles
    if tNewStackFiles <> tOldStackFiles then
      set the stackFiles of stack tStack of stack pStack to tNewStackFiles
      oxtIDESetEdited the mainstack of stack tStack
    end if
    put "" into tNewStackFiles
  end repeat
end oxtRecursiveRemoveStackFiles

-- True when the line tRef of the stackFiles of pStack (or of one of its
-- substacks) stays: its stack file is not in pRemoveList. A stack file that
-- stays and is there has its own stack files cleaned too, once.
private function __KeepStackFileRef pStack, pRef, pRemoveList, @xStackFileList
  local tFile
  -- OXT-Beyond: the line's own path first. The Stacks card lists a line as
  -- missing by its path, but a stack of the line's name that is open from
  -- another file was found by name here, and its file is not the one to
  -- remove: Remove then left the missing line in place.
  put oxtSBStackFilePath(the effective fileName of stack pStack, item 2 to -1 of pRef) into tFile
  if tFile is among the lines of pRemoveList then return false
  if there is a stack item 1 of pRef then
    put the effective fileName of stack item 1 of pRef into tFile
    if tFile is among the lines of pRemoveList then return false
    if tFile is not among the lines of xStackFileList then
      put tFile & cr after xStackFileList
      oxtRecursiveRemoveStackFiles tFile,pRemoveList,xStackFileList
    end if
    return true
  end if
  -- not found by its name: the path the Stacks card lists it by (all
  -- after the first comma: a file name may have commas, as the engine
  -- reads the stackFiles)
  put oxtSBStackFilePath(the effective fileName of stack pStack, item 2 to -1 of pRef) into tFile
  if tFile is among the lines of pRemoveList or item 2 to -1 of pRef is among the lines of pRemoveList then
    return false
  end if
  return true
end __KeepStackFileRef

################################################################################
#
# The other files
#

private function saFileLines
   local tLine, tPath, tLines, tNote
   repeat for each line tLine in sSaNow["files"]
      put saWholePath(tLine) into tPath
      put empty into tNote
      if tPath ends with "/*" then
         delete char -2 to -1 of tPath
         if there is a folder tPath then
            put "Folder" & tab & "soft" into tNote
         else
            put "Not found" & tab & "bad" into tNote
         end if
      else if there is a folder tPath then
         put "Folder" & tab & "soft" into tNote
      else if there is not a file tPath then
         put "Not found" & tab & "bad" into tNote
      end if
      put tLine & tab & tNote & return after tLines
   end repeat
   delete the last char of tLines
   return tLines
end saFileLines

private function saWholePath pPath
   if char 1 of pPath is among the items of "/,~" or char 2 of pPath is ":" then
      return pPath
   end if
   return saFolder() & pPath
end saWholePath

private function saAddFiles pFiles
   local tFile, tLine, tList, tThere, tNot
   put sSaNow["files"] into tList
   repeat for each line tFile in pFiles
      put saFromStack(tFile) into tLine
      if there is a folder tFile then
         put "/*" after tLine
      else if there is not a file tFile then
         put saFileName(tFile) & return after tNot
         next repeat
      end if
      if tLine is among the lines of tList then
         put saFileName(tFile) & return after tThere
         next repeat
      end if
      if tList is not empty then
         put return after tList
      end if
      put tLine after tList
   end repeat
   if tList is not sSaNow["files"] then
      saKeepOne "files", tList
   end if
   return saAddedWords(tThere, tNot, "not there")
end saAddFiles

function saRemoveFiles pLines
   local tList, tNumber
   put sSaNow["files"] into tList
   sort items of pLines numeric descending
   repeat for each item tNumber in pLines
      delete line tNumber of tList
   end repeat
   saKeepOne "files", tList
   return empty
end saRemoveFiles

-- The button of a row
function saDo pKey, pMore
   switch pKey
      case "stacksRemove"
         return saRemoveStacks()
      case "filesRemove"
         return saRemoveFiles(pMore)
      case "find"
         return saFind()
   end switch
   return empty
end saDo

################################################################################
#
# What is included
#

private command saLookForInclusions
   if sSaInclusions is empty then
      put oxtSBInclusionsByTitle(oxtSBAvailableInclusions()) into sSaInclusions
   end if
end saLookForInclusions

-- The setting that has an inclusion in one of its lines, and the line
private command saPlaceOf pInclusion, @rSetting, @rLine
   switch pInclusion["type"]
      case "widget"
      case "library"
         put "extensions" into rSetting
         put pInclusion["id"] into rLine
         break
      case "external"
         put "externals" into rSetting
         put pInclusion["id"] into rLine
         break
      case "database driver"
         put "databaseDrivers" into rSetting
         put pInclusion["id"] into rLine
         break
      default
         put "scriptLibraries" into rSetting
         put pInclusion["title"] into rLine
   end switch
end saPlaceOf

-- The settings that older releases had for it on Android, when one is on
private function saOldPlaces pInclusion
   local tKey, tKeys
   switch pInclusion["type"]
      case "external"
         put "android,include" && pInclusion["id"] into tKeys
         break
      case "inclusion"
         put oxtSBInclusionToMobileKey(pInclusion["title"], "external", "android") into tKeys
         break
      case "database driver"
         put oxtSBInclusionToMobileKey(pInclusion["title"], "database driver", "android") into tKeys
         break
      case "resource"
         if pInclusion["id"] is "pdfPrinter" then
            put oxtSBInclusionToMobileKey("pdfPrinter", "external", "android") into tKeys
         end if
         break
   end switch
   if tKeys is not empty and sSaNow[tKeys] is true then
      return tKeys
   end if
   return empty
end saOldPlaces

private function saIsIncluded pInclusion
   local tSetting, tLine
   if saOldPlaces(pInclusion) is not empty then
      return true
   end if
   if pInclusion["type"] is "resource" then
      return sSaNow[pInclusion["id"]] is true
   end if
   saPlaceOf pInclusion, tSetting, tLine
   if tLine is among the lines of sSaNow[tSetting] then
      return true
   end if
   -- (an external was a script library once)
   return pInclusion["type"] is "external" and pInclusion["title"] is among the lines of sSaNow["scriptLibraries"]
end saIsIncluded

-- Includes it, or leaves it out. Only its own line changes: what the stack
-- includes that is not installed here stays.
private command saInclude pInclusion, pOn
   local tSetting, tLine, tChanges, tOld, tLines
   if pOn is saIsIncluded(pInclusion) then
      exit saInclude
   end if
   put saOldPlaces(pInclusion) into tOld
   if tOld is not empty then
      put false into tChanges[tOld]
   end if
   if pInclusion["type"] is "resource" then
      -- (not empty: the library takes that for a stack that never chose)
      put pOn into tChanges[pInclusion["id"]]
   else
      saPlaceOf pInclusion, tSetting, tLine
      put saWithout(sSaNow[tSetting], tLine) into tLines
      if pOn then
         if tLines is not empty then
            put return after tLines
         end if
         put tLine after tLines
      end if
      put tLines into tChanges[tSetting]
      if not pOn and pInclusion["type"] is "external" and \
            pInclusion["title"] is among the lines of sSaNow["scriptLibraries"] then
         put saWithout(sSaNow["scriptLibraries"], pInclusion["title"]) into tChanges["scriptLibraries"]
      end if
   end if
   saKeep tChanges
end saInclude

-- What the builder would find now. While the user chooses, that is chosen;
-- otherwise it is only said, as every build looks again.
private function saFind
   local tSettings, tFound, tKey, tNames, tChanges, tWas, tError
   put sSaNow into tSettings
   put "search" into tSettings["inclusions"]
   try
      oxtSBSearchForInclusions sSaStack, tSettings
   catch tError
      oxtStandaloneProgressFinished
      return "That did not work:" && line 1 of tError
   end try
   oxtStandaloneProgressFinished
   if sSaNow["inclusions"] is "select" then
      repeat for each item tKey in "extensions,externals,databaseDrivers,scriptLibraries,cursors,answerDialog,askDialog,brushes,Magnify,pdfPrinter,revolutionPrintDialogs"
         if tSettings[tKey] is not sSaNow[tKey] then
            put tSettings[tKey] into tChanges[tKey]
         end if
      end repeat
      if tChanges is empty then
         return "Nothing else is used: the choice is as it was."
      end if
      saKeep tChanges
      return "Chosen: what your stacks use now."
   end if
   put sSaNow into tWas
   put tSettings into sSaNow
   saLookForInclusions
   repeat with tKey = 1 to the number of elements in sSaInclusions
      if saIsIncluded(sSaInclusions[tKey]) then
         put sSaInclusions[tKey]["title"] & return after tNames
      end if
   end repeat
   put tWas into sSaNow
   delete the last char of tNames
   if tNames is empty then
      put "Nothing." into sSaFound
   else
      put saListed(tNames) & "." into sSaFound
   end if
   return empty
end saFind

-- The systems it is for, when it is not for all of them
private function saInclusionFor pInclusion
   local tItem, tNames, tName, tCount
   put 0 into tCount
   repeat for each item tItem in "windows|Windows,macosx|Mac,linux|Linux,android|Android,emscripten|the web"
      set the itemDelimiter to "|"
      put item 1 of tItem into tName
      put item 2 of tItem into tItem
      set the itemDelimiter to comma
      if tName is among the items of pInclusion["platforms"] then
         add 1 to tCount
         put tItem & return after tNames
      end if
   end repeat
   if tCount is 0 or tCount is 5 then
      return empty
   end if
   delete the last char of tNames
   return "For" && saListed(tNames) & "."
end saInclusionFor

-- A setting that an extension brings: its value is in the stack's settings,
-- under the extension's name
private function saOwnValue pRow
   local tValue
   put sSaNow[pRow["extension"]][pRow["name"]] into tValue
   if pRow["kind"] is "switch" then
      if tValue is empty then
         return pRow["first"] is true
      end if
      return tValue is true
   end if
   if tValue is empty then
      return pRow["first"]
   end if
   return tValue
end saOwnValue

private function saSetOwn pRow, pValue
   local tOwn
   put sSaNow[pRow["extension"]] into tOwn
   put pValue into tOwn[pRow["name"]]
   saKeepOne pRow["extension"], tOwn
   return empty
end saSetOwn

################################################################################
#
# The systems
#

private function saSetTarget pTarget, pOn
   local tChanges, tTarget, tGone
   if pTarget begins with "MacOSX" then
      if pOn and pTarget is "MacOSX x64-ARM64" and the platform is not "macos" then
         return "Only a Mac can build for Apple silicon."
      end if
      -- one or the other: both would go into the same application
      put false into tChanges["MacOSX x86-64"]
      put false into tChanges["MacOSX x64-ARM64"]
      repeat for each item tTarget in kOldMacTargets
         put tTarget & return after tGone
      end repeat
      put true into sSaNews
   end if
   put pOn into tChanges[pTarget]
   saKeep tChanges, tGone
   return empty
end saSetTarget

-- Whether there is what it takes to build for a target here
private function saHasEngine pTarget
   local tHas, tError
   try
      put oxtEngineCheck(pTarget) is true into tHas
   catch tError
      put false into tHas
   end try
   return tHas
end saHasEngine

-- The path of an icon for Windows, or nothing when it is the standard one:
-- the classic window kept that by its path, which is another on each computer
private function saWindowsIcon pSetting
   if sSaNow[pSetting] ends with "/Sample Icons/genericapp.ico" or sSaNow[pSetting] ends with "/Sample Icons/genericdoc.ico" then
      return empty
   end if
   return sSaNow[pSetting]
end saWindowsIcon

-- A version of Windows has four numbers, and each is a setting
private function saVersion pSetting
   local i, tVersion
   repeat with i = 1 to 4
      put sSaNow[pSetting & i] & "." after tVersion
   end repeat
   delete the last char of tVersion
   return tVersion
end saVersion

private function saSetVersion pSetting, pVersion
   local i, tPart, tChanges
   set the itemDelimiter to "."
   if pVersion is empty or the number of items of pVersion > 4 then
      return "A version has up to four numbers with dots between them, as in 1.2.0.0."
   end if
   repeat with i = 1 to 4
      put item i of pVersion into tPart
      if i > the number of items of pVersion then
         put 0 into tPart
      end if
      if not matchText(tPart, "^[0-9]{1,5}$") or tPart > 65535 then
         return "A version has up to four numbers with dots between them, as in 1.2.0.0. Each is 65535 at the most."
      end if
      put tPart + 0 into tChanges[pSetting & i]
   end repeat
   saKeep tChanges
   return empty
end saSetVersion

-- The processors that an application for Android is built for, as items. With
-- Android on and none chosen the builder takes the one below.
private function saAndroidKinds
   local tKind, tKinds
   repeat for each item tKind in kAndroidKinds
      if sSaNow["Android," & tKind] is true then
         put tKind & comma after tKinds
      end if
   end repeat
   if tKinds is empty and sSaNow["Android"] is true then
      return "armv7"
   end if
   delete the last char of tKinds
   return tKinds
end saAndroidKinds

private function saSetAndroidKind pKind, pOn
   local tKinds, tKind, tChanges, tEngine, tError
   put saAndroidKinds() into tKinds
   if pOn and tKinds is empty then
      -- a stack that is set up for Android now is built with OXT-Beyond's own
      -- engine, when there is one (androidEngineOnFirstTarget in the builder)
      try
         dispatch function "androidEngineOnFirstTarget" to stack "revSaveAsAndroidStandalone" with sSaHas
         if it is "handled" then
            put the result into tEngine
            if tEngine is not empty then
               put tEngine into tChanges["android,engine"]
            end if
         end if
      catch tError
         -- (without the builder it keeps the one it has)
      end try
   end if
   repeat for each item tKind in kAndroidKinds
      put tKind is among the items of tKinds into tChanges["Android," & tKind]
   end repeat
   put pOn into tChanges["Android," & pKind]
   put false into tChanges["Android"]
   repeat for each item tKind in kAndroidKinds
      if tChanges["Android," & tKind] then
         put true into tChanges["Android"]
      end if
   end repeat
   saKeep tChanges
   put true into sSaNews
   return empty
end saSetAndroidKind

-- One name of an array of them: there, or not. The others stay as they are.
private command saSetNamed pSetting, pName, pThere, pValue
   local tNames
   put sSaNow[pSetting] into tNames
   if pThere then
      put pValue into tNames[pName]
   else
      delete variable tNames[pName]
   end if
   saKeepOne pSetting, tNames
end saSetNamed

private function saSetBought pOn
   local tNames, tChanges
   -- (it was a permission once)
   put sSaNow["android,application permissions"] into tNames
   if "BILLING" is among the keys of tNames then
      delete variable tNames["BILLING"]
      put tNames into tChanges["android,application permissions"]
   end if
   put pOn into tChanges["android,inAppPurchasing"]
   if pOn and sSaNow["android,billingProvider"] is not "Samsung" then
      put "Google" into tChanges["android,billingProvider"]
   end if
   saKeep tChanges
   return empty
end saSetBought

private function saSetDocuments pTypes
   local tType
   repeat for each item tType in pTypes
      put word 1 to -1 of tType into tType
      if tType is not empty and \
            not matchText(tType, "^([A-Za-z0-9][A-Za-z0-9.+_-]*|\*)/([A-Za-z0-9][A-Za-z0-9.+_-]*|\*)$") then
         return quote & tType & quote && "is not a kind of document. They are written like application/pdf or image/*."
      end if
   end repeat
   saKeepOne "android,documentTypes", pTypes
   return empty
end saSetDocuments

-- A colour as the builders take it, as the window shows it. (Android's can
-- have how solid it is before the others.)
private function saAndroidColor pColor
   if matchText(pColor, "^#[0-9A-Fa-f]{8}$") then
      delete char 2 to 3 of pColor
   end if
   return saWebColor(pColor)
end saAndroidColor

private function saWebColor pColor
   if matchText(pColor, "^#[0-9A-Fa-f]{6}$") then
      return baseConvert(char 2 to 3 of pColor, 16, 10) & comma & baseConvert(char 4 to 5 of pColor, 16, 10) & comma & \
            baseConvert(char 6 to 7 of pColor, 16, 10)
   end if
   return pColor
end saWebColor

private function saSetColor pSetting, pColor
   if pColor is not empty then
      if the number of items of pColor is 3 then
         put format("#%02X%02X%02X", item 1 of pColor, item 2 of pColor, item 3 of pColor) into pColor
      end if
      if not matchText(pColor, "^#[0-9A-Fa-f]{6}$") then
         return "That is not a color."
      end if
   end if
   saKeepOne pSetting, pColor
   return empty
end saSetColor

################################################################################
#
# What there is
#

function saSettings
   if sSa is empty or sSaNews is true then
      saDescribe
   end if
   return sSa
end saSettings

-- Whether there are other rows than at the last time
function saNews
   local tNews
   put sSaNews is true into tNews
   return tNews
end saNews

private command saSection pKey, pLabel, pIcon, pText, pMark
   if sSa["sections"] is not empty then
      put return after sSa["sections"]
   end if
   put pKey after sSa["sections"]
   put pLabel into sSa["section"][pKey]["label"]
   put pIcon into sSa["section"][pKey]["icon"]
   put pText into sSa["section"][pKey]["text"]
   put pMark into sSa["section"][pKey]["mark"]
   put pKey into sSaSection
end saSection

private command saCard pKey, pTitle, pText
   if sSa["section"][sSaSection]["cards"] is not empty then
      put return after sSa["section"][sSaSection]["cards"]
   end if
   put pKey after sSa["section"][sSaSection]["cards"]
   put pTitle into sSa["card"][pKey]["title"]
   put pText into sSa["card"][pKey]["text"]
   put pKey into sSaCard
end saCard

private command saRow pKey, pKind, pSet, pLabel, pHelp, pAlso
   if sSa["card"][sSaCard]["rows"] is not empty then
      put return after sSa["card"][sSaCard]["rows"]
   end if
   put pKey after sSa["card"][sSaCard]["rows"]
   put pKind into sSa["row"][pKey]["kind"]
   put pSet into sSa["row"][pKey]["set"]
   put pLabel into sSa["row"][pKey]["label"]
   put pHelp into sSa["row"][pKey]["help"]
   put pAlso && pSet into sSa["row"][pKey]["also"]
end saRow

-- More about the row pKey: its "needs", "hint", "empty" and so on
private command saMore pKey, pWhat, pValue
   put pValue into sSa["row"][pKey][pWhat]
end saMore

-- The items of a menu: "value|words;value|words"
private command saItems pKey, pItems
   replace ";" with return in pItems
   put pItems into sSa["row"][pKey]["items"]
end saItems

private function saDots pWords
   return pWords & numToCodepoint(8230)
end saDots

private command saDescribe
   put empty into sSa
   put false into sSaNews
   put sSaStack into sSa["title"]
   put "Standalone Settings" into sSa["text"]
   put "package" into sSa["icon"]
   put "Search all settings" into sSa["hint"]
   saGeneral
   saStacks
   saFiles
   saInclusions
   saMac
   saWindows
   saLinux
   saAndroid
   saWeb
   saErrors
   put "build" into sSa["foot"]
   put saDots("Build") into sSa["row"]["build"]["button"]
   put "hammer" into sSa["row"]["build"]["icon"]
   put "primary" into sSa["row"]["build"]["style"]
   put "Makes the application, for every system that is turned on" into sSa["row"]["build"]["help"]
end saDescribe

private command saGeneral
   local tProfile, tNumber, tItems
   saSection "general", "General", "settings", "What the application is called, and where it is built"

   saCard "general_app", "Application"
   saRow "name", "text", "name", "Name", \
         "What the finished application is called. Leave out .exe and .app: each system adds its own.", "standalone"
   saRow "builds", "words", empty, "Builds for", empty, "systems platforms targets"

   saCard "general_folder", "Build folder"
   saRow "folder", "path", "defaultBuildFolder", "Folder", \
         "Each system's application goes into a folder of its own in it.", "output destination default"
   saMore "folder", "ask", "folder"
   saMore "folder", "prompt", "Choose the folder to build in"
   saMore "folder", "hint", "Asked for at each build"
   saMore "folder", "none", "none"
   saRow "folderAlways", "switch", "automaticallyBuildInDefaultFolder", "Build there without asking", \
         "Otherwise every build asks for the folder, and begins at this one.", "automatically"
   saMore "folderAlways", "needs", "folderIs"

   saCard "general_profiles", "Property profiles"
   saRow "profiles", "menu", "includeProfiles", "Profiles", \
         "A profile is a second set of an object's properties, such as its words in another language.", "setToProfile"
   saItems "profiles", "none|Leave them out;one|Set every object to one;all|Keep them all;some|Keep some of them"
   switch saProfileWay()
      case "one"
         saRow "setProfile", "menu", "setToProfile", "The one", \
               "Every object looks as it does in this profile, and the others are left out.", "set objects to profile"
         put saProfiles() into tItems
         if sSaNow["setToProfile"] is not among the lines of tItems then
            put return & sSaNow["setToProfile"] after tItems
         end if
         repeat for each line tProfile in tItems
            if tProfile is not empty then
               put tProfile & "|" & tProfile & return after sSa["row"]["setProfile"]["items"]
            end if
         end repeat
         delete the last char of sSa["row"]["setProfile"]["items"]
         saMore "setProfile", "free", true
         break
      case "some"
         put 0 into tNumber
         put saProfiles() into tItems
         repeat for each line tProfile in sSaNow["includeProfiles"]
            if tProfile is not among the lines of tItems then
               put return & tProfile after tItems
            end if
         end repeat
         repeat for each line tProfile in tItems
            if tProfile is empty then
               next repeat
            end if
            add 1 to tNumber
            saRow "profile_" & tNumber, "switch", empty, tProfile, empty, "profile"
            saMore "profile_" & tNumber, "profile", tProfile
            saMore "profile_" & tNumber, "free", true
         end repeat
         break
   end switch
end saGeneral

private command saStacks
   local tFiles, tFile, tStack, tNumber, tNames, tWords
   saSection "stacks", "Stacks", "layers", "Other stacks that the application brings with it"

   saCard "stacks_files", "Stack files", \
         "Scripts find these stacks by their names, as they do here."
   saRow "stackFiles", "list", empty, "Stack files", empty, "stackFiles additional stacks"
   saMore "stackFiles", "note", 110
   saMore "stackFiles", "many", true
   saMore "stackFiles", "drop", true
   saMore "stackFiles", "free", true
   saMore "stackFiles", "least", 3
   saMore "stackFiles", "most", 8
   saMore "stackFiles", "buttons", "stacksAdd|" & saDots("Add Stack Files") & "|file-plus|" & return & \
         "stacksFolder|" & saDots("Add a Folder") & "|folder-plus|" & return & "stacksRemove|Remove|minus|chosen"
   saMore "stackFiles", "delete", "stacksRemove"
   if saAnyOn("Android,Emscripten") then
      saRow "stacksNot", "words", empty, "Android and the web", \
            "An application for these has the main stack and its substacks only. Add other stacks to it on the page Files.", empty
      saMore "stacksNot", "free", true
   end if

   put saPickedFiles() into tFiles
   if tFiles is empty then
      exit saStacks
   end if
   repeat for each line tFile in tFiles
      put the short name of stack tFile & return after tNames
   end repeat
   delete the last char of tNames
   if the number of lines of tNames > 3 then
      put the number of lines of tNames && "stacks" into tWords
   else
      put saListed(tNames) into tWords
   end if
   saCard "stacks_split", "Substacks of" && tWords, \
         "A stack in the application's own file cannot be saved while the application runs. One in a file of its own can."
   saRow "moveSubstacks", "switch", "moveSubstacks", "Give each substack a file of its own", \
         "The files are made in the application only. Your stacks stay as they are.", "move individual files"
   saRow "renameGeneric", "switch", "renameGeneric", "Number the files", \
         "So that nobody reads the substacks' names in the application's folder.", "rename generically"
   saMore "renameGeneric", "needs", "movesSubstacks"
   saRow "substackFolder", "text", "substackFolder", "Folder for the files", \
         "A folder of this name is made for them.", "create folder"
   saMore "substackFolder", "needs", "movesSubstacks"
   saMore "substackFolder", "hint", "None: beside the application"

   saCard "stacks_memory", "When a stack is closed", \
         "A stack that is on leaves memory, and is read from its file when it is opened again. Good for a large one that is seldom used."
   put 0 into tNumber
   repeat for each line tFile in tFiles
      put the mainStack of stack tFile into tNames
      if the substacks of stack tFile is not empty then
         put return & the substacks of stack tFile after tNames
      end if
      repeat for each line tStack in tNames
         add 1 to tNumber
         saRow "destroy_" & tNumber, "switch", empty, tStack, empty, "destroyStack memory"
         saMore "destroy_" & tNumber, "object", the long id of stack tStack of stack (line 1 of tNames)
      end repeat
   end repeat
end saStacks

private command saFiles
   saSection "files", "Files", "folder", "Files of other kinds that the application brings with it"

   saCard "files_list", "Files and folders", \
         "They are copied to the application's own folder, where specialFolderPath(" & quote & "resources" & quote & ") finds them."
   saRow "files", "list", "files", "Files and folders", empty, "copy files include resources"
   saMore "files", "note", 90
   saMore "files", "many", true
   saMore "files", "drop", true
   saMore "files", "free", true
   saMore "files", "least", 4
   saMore "files", "most", 9
   saMore "files", "hint", "None. Drop files or folders here, or add them below."
   saMore "files", "buttons", "filesAdd|" & saDots("Add Files") & "|file-plus|" & return & \
         "filesFolder|" & saDots("Add a Folder") & "|folder-plus|" & return & "filesRemove|Remove|minus|chosen"
   saMore "files", "delete", "filesRemove"

   saCard "files_media", "Pictures, sounds and movies"
   saRow "copyReferenced", "switch", "CopyReferencedFiles", "Copy the files that images and players show", \
         "They are found again in the application: their places are changed there, and not in your stack.", "referenced media"
   saRow "referencedFolder", "text", "ReferencedFilesDestination", "Folder for files from elsewhere", \
         "Those in your stack's folder keep their places.", "destination"
   saMore "referencedFolder", "needs", "copyReferenced"
   saMore "referencedFolder", "empty", "Referenced Files"
end saFiles

-- A switch for each inclusion of the kinds pTypes, an item each
private command saInclusionRows pTypes
   local i
   repeat with i = 1 to the number of elements in sSaInclusions
      if sSaInclusions[i]["type"] is among the items of pTypes then
         saRow "include_" & i, "switch", empty, sSaInclusions[i]["title"], saInclusionFor(sSaInclusions[i]), \
               "include inclusions" && sSaInclusions[i]["type"] && sSaInclusions[i]["id"]
         saMore "include_" & i, "inclusion", sSaInclusions[i]
         saMore "include_" & i, "free", true
      end if
   end repeat
end saInclusionRows

-- The settings that an extension brings with it. They are there while the
-- inclusions are searched for too.
private command saOwnRows
   local i, tId, tInfo, tGroup, tProp, tNumber, tKey, tKind, tOption, tItems, j, k
   put 0 into tNumber
   repeat with i = 1 to the number of elements in sSaInclusions
      if sSaInclusions[i]["type"] is not among the items of "widget,library" then
         next repeat
      end if
      put sSaInclusions[i]["id"] into tId
      if oxtIDEExtensionStandaloneSettingsInfo(tId) is empty then
         next repeat
      end if
      put oxtIDEStandaloneSettingsInfoOfExtension(tId) into tInfo
      saCard "inclusions_" & i, "Settings of" && sSaInclusions[i]["title"]
      repeat with j = 1 to the number of elements in tInfo
         put tInfo[j] into tGroup
         repeat with k = 1 to the number of elements in tGroup["proplist"]
            put tGroup["proplist"][k] into tProp
            add 1 to tNumber
            put "own_" & tNumber into tKey
            put empty into tItems
            switch tProp["editor"]
               case "com.livecode.pi.boolean"
                  put "switch" into tKind
                  break
               case "com.livecode.pi.enum"
                  put "menu" into tKind
                  repeat for each line tOption in tProp["options"]
                     put tOption & "|" & tOption & return after tItems
                  end repeat
                  delete the last char of tItems
                  break
               default
                  put "text" into tKind
            end switch
            saRow tKey, tKind, empty, tProp["label"], tProp["user_hint"], "extension" && tId && tProp["property_name"]
            saMore tKey, "items", tItems
            saMore tKey, "extension", tId
            saMore tKey, "name", tProp["property_name"]
            saMore tKey, "first", tProp["default"]
         end repeat
      end repeat
   end repeat
end saOwnRows

private command saInclusions
   saLookForInclusions
   saSection "inclusions", "Inclusions", "blocks", "Parts of OXT-Beyond that the application takes along"

   saCard "inclusions_way", "What to include"
   saRow "inclusionsWay", "menu", "inclusions", "Inclusions", \
         "A search reads your scripts at each build. It cannot see what a script only makes up while it runs: choose yourself then.", \
         "search select automatically libraries"
   saItems "inclusionsWay", "search|Found by a search;select|Chosen here"
   saMore "inclusionsWay", "empty", "search"
   if sSaNow["inclusions"] is "select" then
      saRow "find", "button", empty, "What your stacks use now", \
            "Turns on what a search finds, and the rest off.", "search detect"
      saMore "find", "button", "Choose It"
      saMore "find", "icon", "search"
   else
      saRow "find", "button", empty, "What a search finds now", "Nothing is changed.", "detect"
      saMore "find", "button", "Search"
      saMore "find", "icon", "search"
      if sSaFound is not empty then
         saRow "found", "words", empty, "Found", empty, empty
      end if
      saOwnRows
      exit saInclusions
   end if

   saOwnRows
   saCard "inclusions_parts", "Dialogs and libraries"
   saInclusionRows "resource,inclusion,script library"
   if saHasInclusions("database driver") then
      saCard "inclusions_databases", "Databases"
      saInclusionRows "database driver"
   end if
   if saHasInclusions("widget") then
      saCard "inclusions_widgets", "Widgets"
      saInclusionRows "widget"
   end if
   if saHasInclusions("library") then
      saCard "inclusions_libraries", "Extensions"
      saInclusionRows "library"
   end if
   if saHasInclusions("external") then
      saCard "inclusions_externals", "Externals"
      saInclusionRows "external"
   end if
end saInclusions

private function saHasInclusions pType
   local tInclusion
   repeat for each element tInclusion in sSaInclusions
      if tInclusion["type"] is pType then
         return true
      end if
   end repeat
   return false
end saHasInclusions

-- A switch for a system to build for
private command saTarget pTarget, pLabel, pHelp, pAlso
   local tKey
   put "target_" & pTarget into tKey
   if not saHasEngine(pTarget) then
      if pHelp is not empty then
         put space after pHelp
      end if
      put "What it takes to build for it is not installed." after pHelp
   end if
   saRow tKey, "switch", pTarget, pLabel, pHelp, "build for" && pAlso
   saMore tKey, "free", true
end saTarget

-- A row for a file
private command saFile pKey, pSet, pLabel, pHelp, pAlso, pPrompt, pTypes, pHint
   saRow pKey, "path", pSet, pLabel, pHelp, pAlso
   saMore pKey, "ask", "file"
   saMore pKey, "prompt", pPrompt
   replace ";" with return in pTypes
   saMore pKey, "types", pTypes
   saMore pKey, "folder", char 1 to -2 of saFolder()
   saMore pKey, "hint", pHint
   saMore pKey, "none", toLower(pHint)
end saFile

private command saMac
   local tWords
   saSection "mac", "Mac", "laptop", "The application for macOS", "mac_on"

   saCard "mac_targets", "Build for"
   if saAnyOn(kOldMacTargets) then
      saRow "mac_old", "words", empty, "This stack is set to 32-bit Macs", \
            "macOS has not run such applications since 2019. It is built for 64-bit Intel Macs.", "32-bit"
   end if
   saTarget "MacOSX x86-64", "Intel Macs", "Macs with Apple silicon run it too, through Rosetta.", "x86-64 64-bit"
   put "It does not run on Intel Macs." into tWords
   if the platform is not "macos" then
      put "Only a Mac can build it." && tWords into tWords
   else
      put "The Mac that builds it needs macOS 14 or newer." && tWords into tWords
   end if
   saTarget "MacOSX x64-ARM64", "Macs with Apple silicon", tWords, "arm64 m1 native"

   saCard "mac_icons", "Icons"
   saFile "mac_icon", "OSX,iconFile", "Application", empty, "icns", "Choose the application's icon", "Mac icons|icns|;All files|*|", "Standard icon"
   saFile "mac_docIcon", "OSX,documentIconFile", "Its documents", empty, "icns document", "Choose the icon for documents", "Mac icons|icns|;All files|*|", "Standard icon"
   saRow "mac_dialogIcon", "path", "OSX,appicon", "In answer and ask dialogs", \
         "The ID of an image in your stack, or of one of the IDE's.", "gRevAppIcon appicon"
   saMore "mac_dialogIcon", "ask", "own"
   saMore "mac_dialogIcon", "hint", "None"
   saMore "mac_dialogIcon", "none", "none"
   saRow "mac_smallIcon", "path", "OSX,smallappicon", "The small one in them", \
         "It is in the corner of the dialog's own picture.", "gRevSmallAppIcon smallappicon"
   saMore "mac_smallIcon", "ask", "own"
   saMore "mac_smallIcon", "hint", "None"
   saMore "mac_smallIcon", "none", "none"

   saCard "mac_about", "About the application", "macOS shows these, and keeps the application apart from others by its identifier."
   saRow "mac_ownPlist", "switch", empty, "Use an Info.plist file of my own", \
         "Otherwise it is written from what follows.", "plist"
   saMore "mac_ownPlist", "free", true
   saFile "mac_plist", "OSX,plist", "Info.plist file", empty, "plist", "Choose the Info.plist file", "Property lists|plist|;All files|*|", "None"
   saMore "mac_plist", "needs", "mac_ownPlist"
   saRow "mac_name", "text", "OSX,name", "Name", "In the menu bar.", "CFBundleName"
   saRow "mac_identifier", "text", "OSX,identifier", "Identifier", \
         "Begin it with a domain of yours, turned around: com.yourcompany.yourapp. Keep it for all versions.", "bundle CFBundleIdentifier"
   saRow "mac_version", "text", "OSX,shortVersion", "Version", empty, "short CFBundleShortVersionString"
   saRow "mac_longVersion", "text", "OSX,longVersion", "Name and version", empty, "long CFBundleLongVersionString"
   saRow "mac_info", "text", "OSX,info", "Words for Get Info", empty, "CFBundleGetInfoString"
   saRow "mac_copyright", "text", "OSX,copyright", "Copyright", empty, "NSHumanReadableCopyright"

   saCard "mac_documents", "Its documents", "Files of these kinds open in the application."
   saRow "mac_extensions", "text", "OSX,documentExtension", "Ends of their names", "With commas between them, and without dots.", "extension CFBundleTypeExtensions"
   saRow "mac_types", "text", "OSX,documentType", "Classic file types", "Four characters each, with commas between them. Only old files have one.", "CFBundleTypeOSTypes"
   saRow "mac_signature", "text", "OSX,signature", "Classic signature", "Four characters. ???? is for none.", "creator CFBundleSignature"
   repeat for each item tWords in "mac_name,mac_identifier,mac_version,mac_longVersion,mac_info,mac_copyright,mac_extensions,mac_types,mac_signature"
      saMore tWords, "needs", "not mac_ownPlist"
   end repeat
end saMac

private command saWindows
   saSection "windows", "Windows", "monitor", "The application for Windows", "win_on"

   saCard "win_targets", "Build for"
   saTarget "Windows x86-64", "64-bit Windows", empty, "x86-64"
   saTarget "Windows", "32-bit Windows", "It runs on 64-bit Windows too.", "x86"

   saCard "win_icons", "Icons"
   saFile "win_icon", "Windows,iconFile", "Application", empty, "ico", "Choose the application's icon", "Windows icons|ico|;All files|*|", "Standard icon"
   saFile "win_docIcon", "Windows,documentIconFile", "Its documents", empty, "ico document", "Choose the icon for documents", "Windows icons|ico|;All files|*|", "Standard icon"

   saCard "win_running", "When it runs"
   saRow "win_scaling", "switch", "Windows,usePixelScaling", "Sharp on screens with a scale", \
         "Windows are drawn larger on a screen that is set to 150%, say. Otherwise Windows stretches them, and they are blurred.", \
         "hidpi hi-dpi pixel scaling dpi"
   saMore "win_scaling", "empty", true
   saRow "win_rights", "menu", "Windows,uacExecutionLevel", "Rights", \
         "An installer needs those of an administrator. Most applications do not.", "uac execution level administrator manifest"
   saItems "win_rights", "default|As Windows decides;asInvoker|Those it is started with;highestAvailable|The most the user can have;requireAdministrator|An administrator's"
   saMore "win_rights", "empty", "default"

   saCard "win_about", "About the application", "Windows shows these in the file's properties."
   saRow "win_product", "text", "Windows,ProductName", "Product", empty, "name ProductName"
   saRow "win_description", "text", "Windows,FileDescription", "Description", "The Task Manager shows it.", "FileDescription"
   saRow "win_productVersion", "text", "Windows,productversion", "Version of the product", "Four numbers, as in 1.2.0.0.", "ProductVersion"
   saRow "win_fileVersion", "text", "Windows,fileversion", "Version of the file", empty, "FileVersion"
   saRow "win_company", "text", "Windows,companyname", "Company", empty, "CompanyName"
   saRow "win_copyright", "text", "Windows,LegalCopyright", "Copyright", empty, "LegalCopyright"

   saCard "win_more", "More about the file", "These can stay empty."
   saRow "win_trademarks", "text", "Windows,LegalTrademarks", "Trademarks", empty, "LegalTrademarks"
   saRow "win_comments", "text", "Windows,Comments", "Comments", empty, empty
   saRow "win_internal", "text", "Windows,InternalName", "Internal name", empty, "InternalName"
   saRow "win_original", "text", "Windows,OriginalFilename", "Original file name", empty, "OriginalFilename"
   saRow "win_private", "text", "Windows,PrivateBuild", "Private build", "How this copy differs, when it is not for everyone.", "PrivateBuild"
   saRow "win_special", "text", "Windows,SpecialBuild", "Special build", "How it differs from the usual one.", "SpecialBuild"
end saWindows

private command saLinux
   local tTarget, tLabels, tNumber
   saSection "linux", "Linux", "square-terminal", "The application for Linux", "linux_on"

   saCard "linux_targets", "Build for"
   put "64-bit Linux,32-bit Linux,64-bit ARM Linux,32-bit ARM Linux" into tLabels
   put 0 into tNumber
   repeat for each item tTarget in kLinuxTargets
      add 1 to tNumber
      if tNumber is 1 or sSaNow[tTarget] is true or saHasEngine(tTarget) then
         saTarget tTarget, item tNumber of tLabels, item tNumber of ",,A Raspberry Pi with a 64-bit system.,A Raspberry Pi with a 32-bit system.", empty
      end if
   end repeat

   saCard "linux_dialogs", "Dialogs of its own", \
         "The application shows them where a system has none. Most systems have them all."
   saRow "linux_files", "switch", "UNIX,fileSelector", "To choose files and folders", empty, "file selector include"
   saRow "linux_colors", "switch", "UNIX,colorChooser", "To choose a color", empty, "color chooser include"
   saRow "linux_printers", "switch", "UNIX,printerChooser", "To choose a printer", empty, "printer chooser include"
   saRow "linux_page", "switch", "UNIX,pageSetup", "To set up a page", empty, "page setup include"
end saLinux

-- Rows for the names of an array (permissions, and what a device needs): those
-- that are known, and those that a script has set
private command saNamedRows pKnown, pPrefix, pSetting, pKind, pAlso
   local tLine, tName, tNumber, tThere, tKnown, tKey
   replace ";" with return in pKnown
   put 0 into tNumber
   put the keys of sSaNow[pSetting] into tThere
   sort lines of tThere
   repeat for each line tLine in pKnown
      set the itemDelimiter to "|"
      put item 1 of tLine & return after tKnown
      set the itemDelimiter to comma
   end repeat
   repeat for each line tName in tThere
      if tName is not among the lines of tKnown and tName is not "BILLING" then
         put return & tName & "|" & tName & "|A script has set this one." after pKnown
      end if
   end repeat
   repeat for each line tLine in pKnown
      add 1 to tNumber
      put pPrefix & tNumber into tKey
      set the itemDelimiter to "|"
      put item 1 of tLine into tName
      saRow tKey, pKind, empty, item 2 of tLine, item 3 of tLine, pAlso && tName
      set the itemDelimiter to comma
      saMore tKey, "name", tName
      if pKind is "menu" then
         saItems tKey, "none|Not needed;false|Used if it is there;true|Needed"
      end if
   end repeat
end saNamedRows

private command saAndroid
   local tKind, tItems, tApi, tFirst, tNewest, tMap
   saSection "android", "Android", "smartphone", "The application for phones and tablets with Android", "android_on"

   saCard "android_targets", "Build for"
   repeat for each item tKind in kAndroidKinds
      switch tKind
         case "arm64"
            saRow "arch_arm64", "switch", empty, "64-bit ARM", "All newer phones and tablets. Google Play takes no application without it.", "arm64 build for"
            break
         case "armv7"
            saRow "arch_armv7", "switch", empty, "32-bit ARM", "Older ones.", "armv7 build for"
            break
         case "x86_64"
            saRow "arch_x86_64", "switch", empty, "64-bit Intel", "Emulators, and some Chromebooks.", "x86_64 build for"
            break
         case "x86"
            saRow "arch_x86", "switch", empty, "32-bit Intel", "Older emulators.", "x86 build for"
            break
      end switch
      saMore "arch_" & tKind, "arch", tKind
      saMore "arch_" & tKind, "free", true
   end repeat
   saRow "android_bundle", "switch", "android,app bundle", "Make an App Bundle too", \
         "Google Play takes new applications only as such a file (.aab).", "aab google play"
   saRow "android_engine", "switch", "android,engine", "OXT-Beyond's own engine", \
         "It is made with current tools. Otherwise the one of LiveCode 9.6.3 is used.", "beyond"

   saCard "android_app", "Application"
   saRow "android_label", "text", "android,label", "Name", "Below its icon.", "label"
   saRow "android_identifier", "text", "android,identifier", "Identifier", \
         "Begin it with a domain of yours, turned around. Google Play knows the application by it: keep it for all versions.", "package"
   saMore "android_identifier", "empty", "com.yourcompany.yourapp"
   saRow "android_version", "text", "android,version name", "Version", "What the user sees.", "version name"
   saMore "android_version", "empty", "1.0.0"
   saRow "android_code", "number", "android,version code", "Number of the version", \
         "Make it higher for each version that you give out.", "version code build"
   saMore "android_code", "min", 1
   saMore "android_code", "max", 2100000000
   saMore "android_code", "empty", 1
   saRow "android_place", "menu", "android,installLocation", "Installed on", empty, "install location external storage"
   saItems "android_place", "Internal Storage Only|The device;Allow External Storage|The device, or its memory card;Prefer External Storage|Its memory card, if there is one"
   saMore "android_place", "empty", "Internal Storage Only"

   saCard "android_signing", "Signing", "Android installs only what is signed."
   saRow "android_sign", "menu", "android,signing", "Sign it", empty, "signing key"
   saItems "android_sign", "Sign with my key|With my key;Sign for development only|To try it only;Do not sign|Not at all"
   saMore "android_sign", "empty", "Sign with my key"
   saFile "android_key", "android,key", "Key", "The same for all versions: keep a copy of it in a safe place.", "keystore", \
         "Choose the file with your key", "Keystores|keystore,jks,p12|;All files|*|", "None"
   saMore "android_key", "needs", "android_ownKey"

   saCard "android_icons", "Pictures"
   saFile "android_icon", "android,icon", "Icon", "A PNG file. Android before 8.0 shows it, and all others when there is none below.", "png", "Choose the icon", "PNG pictures|png|;All files|*|", "None"
   saFile "android_adaptive", "android,adaptive icon", "Icon in the phone's shape", \
         "A PNG file of 432 by 432 pixels. Keep what matters in the middle two thirds.", "adaptive foreground", "Choose the picture", "PNG pictures|png|", "None"
   saRow "android_backColor", "color", "android,adaptive icon background", "Color behind it", empty, "adaptive background"
   saItems "android_backColor", "|White"
   saMore "android_backColor", "needs", "android_adaptiveOn"
   saFile "android_themed", "android,themed icon", "Icon in the wallpaper's colors", \
         "A PNG file with a white shape on clear ground, for Android 13 and newer.", "themed monochrome", "Choose the picture", "PNG pictures|png|", "None"
   saMore "android_themed", "needs", "android_adaptiveOn"
   saFile "android_notice", "android,statusBarIcon", "Icon of a notification", empty, "status bar icon", "Choose the picture", "PNG pictures|png|;All files|*|", "None"
   saFile "android_splash", "android,splash", "Picture while it starts", empty, "splash screen", "Choose the picture", "PNG pictures|png|;All files|*|", "None"

   saCard "android_screen", "Screen"
   saRow "android_orientation", "menu", "android,initial orientation", "It begins", \
         "mobileSetAllowedOrientations says how it can be turned later.", "initial orientation"
   saItems "android_orientation", "Portrait|Upright;Landscape|On its side"
   saMore "android_orientation", "empty", "Portrait"
   saRow "android_bar", "switch", "android,status bar hidden", "Hide the status bar", empty, "visible"
   saRow "android_edge", "switch", "android,edge to edge", "From edge to edge", \
         "Under the status and navigation bars, on Android 11 and newer. Keep controls within the effective working screenRect.", "edge to edge"
   saRow "android_large", "switch", "android,fill large screens", "Fill tablets in every position", \
         "On Android 16 and newer. For a stack that is laid out for every size (resizeStack).", "fill large screens foldables"
   saRow "android_hardware", "switch", "android,hardware accelerated", "Hardware acceleration", \
         "The browser needs it to play videos. Other drawing is slower with it.", "accelerated"

   saCard "android_versions", "Versions of Android"
   saRow "android_least", "menu", "android,minimum version", "Runs on", empty, "minimum version sdk"
   put oxtIDEDeployAndroidGetAPIsList() into tItems
   dispatch function "deployGetVersionsMap" to stack "revDeployLibraryAndroid"
   put the result into tMap
   repeat for each item tApi in tItems
      put tApi & "|Android" && tMap[tApi] && "and newer" & return after sSa["row"]["android_least"]["items"]
   end repeat
   delete the last char of sSa["row"]["android_least"]["items"]
   saMore "android_least", "empty", item 1 of tItems
   saRow "android_target", "menu", "android,target sdk", "Made for", \
         "Android treats it as it did applications of that time. Google Play takes only those for a recent one.", "target sdk api"
   dispatch function "deployTargetSdkVersion" to stack "revDeployLibraryAndroid"
   put the result into tFirst
   dispatch function "deployNewestTargetSdkVersion" to stack "revDeployLibraryAndroid"
   put the result into tNewest
   put "|The newest that the engine can" into tItems
   if tFirst is an integer and tNewest is an integer then
      repeat with tApi = tFirst to tNewest
         put return & tApi & "|API" && tApi after tItems
      end repeat
   end if
   saMore "android_target", "items", tItems

   saCard "android_permissions", "Permissions", "What the application may do. Leave out what it does not use: users see the list."
   saNamedRows kPermissions, "perm_", "android,application permissions", "switch", "permission"
   saRow "android_http", "switch", "android,allow http", "Addresses without https", \
         "Android refuses http:// otherwise. It takes the Internet permission too.", "allow http cleartext"
   saRow "android_nfc", "switch", "android,nfc", "Read NFC tags", empty, "near field"

   saCard "android_opens", "What opens it"
   saRow "android_scheme", "text", "android,customUrlScheme", "Addresses that begin with", \
         "With myapp, a link to myapp://anything opens the application.", "custom url scheme"
   saMore "android_scheme", "hint", "None"
   saRow "android_documents", "text", "android,documentTypes", "Kinds of documents", \
         "As in application/pdf, image/* with commas between them. The address comes with urlWakeUp.", "documentTypes mime open"
   saMore "android_documents", "hint", "None"

   saCard "android_needs", "What the device needs", "Google Play shows the application only to devices that have what is needed."
   saNamedRows kCapabilities, "need_", "android,device capabilities", "menu", "device capabilities required"

   saCard "android_services", "Services"
   saRow "android_push", "text", "android,pushSenderID", "Push sender ID", "The number of the project at Google.", "push notifications"
   saMore "android_push", "hint", "None"
   saRow "android_bought", "switch", "android,inAppPurchasing", "Sell in the application", empty, "in app purchasing billing"
   saRow "android_store", "menu", "android,billingProvider", "Store", empty, "billing provider"
   saItems "android_store", "Google|Google Play;Samsung|Galaxy Store"
   saMore "android_store", "empty", "Google"
   saMore "android_store", "needs", "android_bought"
   saRow "android_storeKey", "text", "android,storeKey", "Public key", "For Google Play.", "store key"
   saMore "android_storeKey", "needs", "android_boughtGoogle"
   saRow "android_group", "text", "android,samsungItemGroupId", "Item group ID", "For the Galaxy Store.", "samsung"
   saMore "android_group", "needs", "android_boughtSamsung"
   saRow "android_mode", "menu", "android,samsungIapMode", "Purchases are", "For the Galaxy Store.", "samsung mode test"
   saItems "android_mode", "0|Real;1|Tests that succeed;-1|Tests that fail"
   saMore "android_mode", "empty", 0
   saMore "android_mode", "needs", "android_boughtSamsung"
end saAndroid

private command saWeb
   saSection "web", "Web", "globe", "The application as a page for browsers", "web_on"

   saCard "web_targets", "Build for"
   saTarget "Emscripten", "Web page", \
         "A folder for a web server. To try your stack in a browser, use Test in the Development menu.", "html5 emscripten"

   saCard "web_page", "The page"
   saRow "web_title", "text", "emscripten,title", "Title", "On the browser's tab.", empty
   saMore "web_title", "hint", "The stack's title"
   saMore "web_title", "none", "the stack's title"
   saFile "web_icon", "emscripten,icon", "Icon", "On the browser's tab.", "favicon", "Choose the page's icon", "Pictures|png,ico,svg,gif,jpg,jpeg,webp|;All files|*|", "None"
   saFile "web_splash", "emscripten,splash", "Picture while it loads", empty, "splash", "Choose the picture to show while the page loads", "Pictures|png,svg,gif,jpg,jpeg,webp|;All files|*|", "None"
   saRow "web_color", "color", "emscripten,backgroundColor", "Color around the stack", empty, "background"
   saItems "web_color", "|White"
   saRow "web_position", "menu", "emscripten,position", "The stack is", empty, "position center"
   saItems "web_position", "|In the middle, at the top;center|In the middle of the window;topLeft|At the top left"

   saCard "web_look", "The stack"
   saRow "web_appearance", "menu", "emscripten,appearance", "Appearance", empty, "light dark systemAppearance"
   saItems "web_appearance", "|Light;system|Light or dark, as the browser is"
   saRow "web_fields", "menu", "emscripten,fieldBackground", "Fields without a color", empty, "field background"
   saItems "web_fields", "|White;card|Gray, as the card"
   saRow "web_fonts", "menu", "emscripten,fonts", "Fonts", \
         "With the desktop's, lines break where they do on a computer. The page is 1.9 MB larger.", "droid arial times courier"
   saItems "web_fonts", "|One font for all;desktop|Like the desktop's"
end saWeb

private command saErrors
   local tKey
   saSection "errors", "Error Reports", "bug", "What the application shows when one of its scripts has an error", "error_on"

   saCard "errors_window", "Error window"
   saRow "error_on", "switch", "errorDialog", "Show a window with the error", \
         "Otherwise a script just stops, and nobody knows why. For computers, not for Android and the web.", "bug reports dialog"
   saRow "error_words", "text", "errorDialog,htmlText", "Words above it", "They can have styles, as the htmlText of a field has them.", "htmlText"
   saMore "error_words", "wide", true
   saRow "error_icon", "path", "errorDialog,icon", "Picture beside them", "The ID of an image in your stack.", "icon"
   saMore "error_icon", "ask", "own"
   saMore "error_icon", "hint", "None"
   saMore "error_icon", "none", "none"

   saCard "errors_user", "What the user can do"
   saRow "error_comments", "switch", "errorDialog,comments", "Write something about it", empty, "comments"
   saRow "error_save", "switch", "errorDialog,save", "Save the report in a file", empty, empty
   saRow "error_email", "text", "errorDialog,email", "Send it by email to", "Their mail program opens with the report in it.", "address mail"
   saMore "error_email", "hint", "No button for it"
   repeat for each item tKey in "error_words,error_icon,error_comments,error_save,error_email"
      saMore tKey, "needs", "error_on"
   end repeat
end saErrors
