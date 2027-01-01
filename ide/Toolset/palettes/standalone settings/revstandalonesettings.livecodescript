script "revStandaloneSettings"
-- OXT-Beyond: Standalone Settings, in the look of Home and Learn.
--
-- The window is revSettingsKit's: the sections at the left with a search over
-- all of them, and at the right a page with a row for each setting. What the
-- settings are and do is the stack revStandaloneSettingsRows, beside this
-- file. Here is what the two do not have: for which stack the window opens,
-- what asks for files, and what the standalone builder asks of this stack
-- while it works: its progress, and its question about an inclusion.
--
-- This is a new window for the one LiveCode had
-- (a stack file of its own format). It keeps what one knew of it: the stack's
-- name, oxtStandaloneSettings, the property cRevTargetStack, navigateToCard
-- with the names of the old cards, and every setting under its name.

-- The size the window opens at the first time, and its smallest
constant kWidth = 920
constant kHeight = 680
constant kMinWidth = 780
constant kMinHeight = 480
-- The cards of the classic window, and where that is now
constant kOldNames = "General,general;Stacks,stacks;Copy Files,files;Inclusions,inclusions;OS X,mac;Windows,windows;Unix,linux;Linux,linux;Android,android;Emscripten,web;Bug Reports,errors"

-- True while a setting is changed from here
local sSetting

-- (older scripts call the handlers by names that begin with "rev")
alias "rev*" for "oxt*"

################################################################################
#
# The stack it is for
#

-- Opens the window for the stack pStack, or for the one in front: for its main
-- stack, which has the settings. A stack without a file is saved first, as the
-- builder builds from files.
on oxtStandaloneSettings pStack
   if pStack is empty then
      put the topStack into pStack
   end if
   if pStack is empty then
      exit oxtStandaloneSettings
   end if
   put the mainStack of stack pStack into pStack
   set the defaultStack to pStack
   if the filename of stack pStack is empty then
      oxtSaveAs pStack
      if the filename of stack pStack is empty then
         exit oxtStandaloneSettings
      end if
   end if
   if the mode of me is not 0 then
      -- (what is typed is still the other stack's; and the kit draws in the
      -- defaultStack)
      set the defaultStack to the short name of me
      skKeep
      swTake pStack
      skTakeAgain swAsk("saSettings")
      skRefresh
      swNameIt
      toplevel me
      modeless me
      set the defaultStack to pStack
   else
      swTake pStack
      modeless me
   end if
end oxtStandaloneSettings

private command swTake pStack
   set the cRevTargetStack of me to pStack
   get swAsk("saTake", pStack)
end swTake

function getTargetStackName
   return the cRevTargetStack of me
end getTargetStackName

private command swNameIt
   set the label of me to "Standalone Settings:" && getTargetStackName()
end swNameIt

-- What revStandaloneSettingsRows answers
private function swAsk pFunction, p1, p2
   local tAnswer
   dispatch function pFunction to stack "revStandaloneSettingsRows" with p1, p2
   put the result into tAnswer
   return tAnswer
end swAsk

-- Whether its stack is still there
private function swIsThere
   return getTargetStackName() is not empty and getTargetStackName() is among the lines of the mainStacks
end swIsThere

################################################################################
#
# Opening and closing
#

on preOpenStack
   oxtIDEUseKit the long id of me, "revSettingsKit"
   if not swIsThere() and the topStack is not empty then
      -- (somebody opened the window itself)
      swTake the mainStack of the topStack
   end if
   swNameIt
   skTake swAsk("saSettings"), oxtIDEGetPreference("cStandaloneSettingsSection")
   tkOpen oxtIDEGetPaletteRectPreference(the short name of me), kWidth, kHeight, kMinWidth, max(kMinHeight, skLeastHeight())
   skRefresh
end preOpenStack

on openStack
   tkOpened
   lkEnter "side"
   oxtIDESubscribe "ideNameChanged"
   oxtIDESubscribe "ideStackDeleted"
   select after text of field "sk_search" of me
end openStack

on closeStack
   if swIsThere() then
      skKeep
   end if
   oxtIDEUnsubscribe "ideNameChanged"
   oxtIDEUnsubscribe "ideStackDeleted"
   oxtIDESetPreference "cStandaloneSettingsSection", skSection()
   swKeepRect
   tkClosed
end closeStack

on resizeStack
   swKeepRect
   pass resizeStack
end resizeStack

on moveStack
   swKeepRect
   pass moveStack
end moveStack

private command swKeepRect
   if the mode of me is not 0 then
      oxtIDESetPaletteRectPreference the short name of me
   end if
end swKeepRect

-- The window comes to the front: a script, or the builder, may have changed
-- something meanwhile
on resumeStack
   if the mode of me is not 0 then
      swLook
   end if
   pass resumeStack
end resumeStack

private command swLook
   if not swIsThere() then
      close me
      exit swLook
   end if
   dispatch "saRead" to stack "revStandaloneSettingsRows"
   skRefresh
end swLook

-- Its stack has another name now
on ideNameChanged pOld, pNew, pObject
   local tStack
   if the mode of me is not 0 and word 1 of pObject is "stack" and pOld is getTargetStackName() and not swIsThere() then
      set the defaultStack to the short name of me
      put the short name of pObject into tStack
      if tStack is among the lines of the mainStacks then
         swTake tStack
         skTakeAgain swAsk("saSettings")
         skRefresh
         swNameIt
      end if
   end if
   pass ideNameChanged
end ideNameChanged

on ideStackDeleted
   if the mode of me is not 0 and not swIsThere() then
      close me
   end if
   pass ideStackDeleted
end ideStackDeleted

-- Goes to a page, by its key or by the name of the classic window's card
command navigateToCard pCard
   local tLine, tNames, tSaved
   put the defaultStack into tSaved
   set the defaultStack to the short name of me
   put kOldNames into tNames
   replace ";" with return in tNames
   repeat for each line tLine in tNames
      if pCard is item 1 of tLine or pCard is item 2 of tLine then
         skGo item 2 of tLine
         exit repeat
      end if
   end repeat
   set the defaultStack to tSaved
end navigateToCard

################################################################################
#
# What the kit asks
#

function skGet pKey
   return swAsk("saValue", pKey)
end skGet

function skDefault pKey
   return swAsk("saDefault", pKey)
end skDefault

function skSet pKey, pValue
   local tWrong, tError
   if not swIsThere() then
      return "The stack is not open any more."
   end if
   try
      put swAsk("saSet", pKey, pValue) into tWrong
   catch tError
      -- (the window goes on, and says what went wrong)
      put "That did not work:" && line 1 of tError into tWrong
   end try
   swNews
   return tWrong
end skSet

-- Other rows, when a change brought some or took some away
private command swNews
   if swAsk("saNews") is true then
      skTakeAgain swAsk("saSettings")
   end if
end swNews

command skDo pKey
   local tSays
   skKeep
   if not swIsThere() then
      close me
      exit skDo
   end if
   switch pKey
      case "build"
         oxtIDESaveAsStandalone the long id of stack getTargetStackName()
         if the mode of me is not 0 then
            swLook
         end if
         exit skDo
      case "stacksAdd"
         swAdd "stackFiles", oxtAnswerFiles("stack", "Which stacks does the application bring with it?")
         exit skDo
      case "stacksFolder"
         answer folder "From which folder does it take the stacks?"
         swAdd "stackFiles", it
         exit skDo
      case "filesAdd"
         answer files "Which files does the application bring with it?"
         swAdd "files", it
         exit skDo
      case "filesFolder"
         answer folder "Which folder does the application bring with it?"
         swAdd "files", it
         exit skDo
      case "filesRemove"
         put swAsk("saDo", pKey, skChosen("files")) into tSays
         skSay "files", tSays
         break
      case "stacksRemove"
         put swAsk("saDo", pKey) into tSays
         skSay "stackFiles", tSays
         break
      case "mac_dialogIcon"
      case "mac_smallIcon"
      case "error_icon"
         swAskIcon pKey
         break
      default
         put swAsk("saDo", pKey) into tSays
         skSay pKey, tSays
   end switch
   swNews
   skRefresh
end skDo

-- Asks for an image of the stack, or of the IDE, by its picture
private command swAskIcon pKey
   set the cCurrentIcon of stack "revIconChooser" to skGet(pKey)
   set the cReturnValue of stack "revIconChooser" to empty
   sheet "revIconChooser" in me
   if the cReturnValue of stack "revIconChooser" is not empty then
      skSay pKey, skSet(pKey, the cReturnValue of stack "revIconChooser")
   end if
end swAskIcon

-- Adds files to one of the lists, and says which were not added, and why
private command swAdd pKey, pFiles
   local tSays
   if pFiles is empty then
      exit swAdd
   end if
   put swAsk("saAdd", pKey, pFiles) into tSays
   swNews
   skRefresh
   skSay pKey, tSays
end swAdd

on skDropped pKey, pFiles
   swAdd pKey, pFiles
end skDropped

on skPicked pKey, pLines
   if pKey is "stackFiles" then
      dispatch "saPick" to stack "revStandaloneSettingsRows" with pKey, pLines
      swNews
      skRefresh
   end if
end skPicked

on skRebuilt
   skRefresh
end skRebuilt

################################################################################
#
# What the standalone builder asks of this stack
#

-- What the builder is doing now. The same words are drawn again, and the
-- events that wait are handled, every kProgressRedrawMs at the most: the
-- builder sends them for every object and every file, and on a Mac each time
-- is slow (openxtalk.org, Richmond, 2026-11-29).
constant kProgressRedrawMs = 100
local sProgressShown, sProgressShownAt

on oxtUpdateStandaloneProgress pMessage
   local tSaved
   if pMessage is sProgressShown and the milliseconds - sProgressShownAt < kProgressRedrawMs and \
         there is a stack "revStandaloneProgress" and the mode of stack "revStandaloneProgress" is not 0 then
      exit oxtUpdateStandaloneProgress
   end if
   put pMessage into sProgressShown
   put the defaultStack into tSaved
   dispatch "oxtShowProgress" to stack "revStandaloneProgress" with pMessage
   wait 0 ticks with messages -- allow for progress update
   put the milliseconds into sProgressShownAt
   -- (the window that opens becomes it, and the builder goes on with its own)
   if there is a stack tSaved then
      set the defaultStack to tSaved
   end if
end oxtUpdateStandaloneProgress

-- Whether to take an inclusion along that the system has already
command oxtConfirmInclusion pName, @rInclude, @rSilenceWarning
   set the cInclusion of stack "revStandaloneInclusionWarning" to pName
   set the cInclude of stack "revStandaloneInclusionWarning" to false
   set the cSilenceWarning of stack "revStandaloneInclusionWarning" to false
   modal stack "revStandaloneInclusionWarning"
   put the cInclude of stack "revStandaloneInclusionWarning" into rInclude
   put the cSilenceWarning of stack "revStandaloneInclusionWarning" into rSilenceWarning
end oxtConfirmInclusion
