script "revStandaloneSettingsRows"
-- OXT-Beyond: the settings of Standalone Settings, without the window: which
-- there are, in what sections, what each is called and explained with, what
-- it is now, what it was to begin with, and what happens when it is changed.
--
-- The window (revStandaloneSettings, beside this file) shows them through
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

-- The engines there are to build with
constant kMacTargets = "MacOSX x86-64,MacOSX x64-ARM64,MacOSX x86-32,MacOSX,MacOSX PowerPC-32"
constant kWindowsTargets = "Windows x86-64,Windows"
constant kLinuxTargets = "Linux x64,Linux,Linux arm64,Linux ARMv6-HF"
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
   end if
   put pStack into sSaStack
   put empty into sSa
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
   put the customProperties["cRevStandaloneSettings"] of stack sSaStack into sSaHas
   put saWhole(sSaHas) into sSaNow
   put empty into sSaStacks
end saRead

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
         return saAnyOn("Android")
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
   end switch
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
   end switch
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
   end switch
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
   end switch
   return empty
end saDo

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
