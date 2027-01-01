script "TestScriptEditorApplySaveAndClose"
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

-- The script editor's apply, save and close in one key press (micmac,
-- openxtalk.org p=27566): Command-Option-Return (Control-Alt-Return off a
-- Mac). These check the editor's own default shortcuts, as its shortcut
-- finder reads them: the new keys find the new action, and every key that
-- had a job keeps it (Enter and Command-Return apply and close, Command-S
-- applies and saves, and Option-Return alone finds no shortcut, so the
-- editor still puts a continuation character before the return). Then the
-- action itself, with stand-ins for what it calls: it saves and closes the
-- tab when the script compiles and the save goes through, and leaves the
-- tab open when the script has errors or the save fails or is cancelled.
--
-- The editor's behaviors have syntax that compiles only in the IDE, so the
-- handlers are compiled on their own, from their files, as the script of
-- a button, beside stand-ins.

local sFinder, sAction

on TestSetup
   TestSkipIfNot "desktop"
   create stack "TestApplySaveCloseStack"
   set the defaultStack to "TestApplySaveCloseStack"

   local tStack, tUtilities
   put __Read("revsestackbehavior") into tStack
   put __Read("revseutilities") into tUtilities

   -- The shortcut finder, over the editor's default preferences. (In the
   -- stand-ins below, ' stands for a quote.)
   local tStandIns
   put "local sPrefs" & return & \
         "command seColorizationLoadScheme pName, @xPrefs" & return & "end seColorizationLoadScheme" & return & \
         "function seGetPlatform" & return & "return the cPlatform of me" & return & "end seGetPlatform" & return & \
         "function seGetIcon pTag" & return & "return empty" & return & "end seGetIcon" & return & \
         "command loadDefaults" & return & "sePrefGetDefaults" & return & \
         "put the result into sPrefs" & return & "end loadDefaults" & return & \
         "function sePrefGet pKey" & return & "return sPrefs[pKey]" & return & "end sePrefGet" & return & \
         "function sePrefList pPattern" & return & "local tKeys" & return & \
         "repeat for each key tKey in sPrefs" & return & \
         "if tKey begins with char 1 to -2 of pPattern then put tKey & return after tKeys" & return & \
         "end repeat" & return & "return tKeys" & return & "end sePrefList" & return & \
         "function testFind pKey, pCommand, pOption, pShift" & return & \
         "return shortcutFindAction(pKey, pCommand, pOption, pShift, the long id of me)" & return & \
         "end testFind" & return into tStandIns
   create button "finder"
   put the long id of button "finder" into sFinder
   set the script of sFinder to tStandIns & \
         __Handler(tUtilities, "command", "sePrefGetDefaults") & return & \
         __Handler(tStack, "private function", "shortcutResolveKey") & return & \
         __Handler(tStack, "private function", "shortcutFindAction")
   TestAssert "the shortcut finder and the defaults compile", the result is empty

   -- The action, with stand-ins that record what it did
   put "local sLog" & return & \
         "command logIt pWhat" & return & "put pWhat & return after sLog" & return & "end logIt" & return & \
         "function getLog" & return & "return sLog" & return & "end getLog" & return & \
         "command clearLog" & return & "put empty into sLog" & return & "end clearLog" & return & \
         "command oxtSEGetCurrentObject" & return & "return the cObject of me" & return & "end oxtSEGetCurrentObject" & return & \
         "command compileScript pObject" & return & "logIt pObject" & return & "logIt 'compile'" & return & \
         "return the cErrors of me" & return & "end compileScript" & return & \
         "function oxtTargetStack pObject" & return & "return the cStack of me" & return & "end oxtTargetStack" & return & \
         "function oxtIDEStackIsEdited pStack" & return & "return the cEdited of me" & return & "end oxtIDEStackIsEdited" & return & \
         "command actionApplyAndSave" & return & "logIt 'save'" & return & \
         "set the cEdited of me to the cSaveFails of me" & return & "end actionApplyAndSave" & return & \
         "function seGetObjectState pObject" & return & "return the cState of me" & return & "end seGetObjectState" & return & \
         "command oxtSERemoveTargetObject pObject" & return & "logIt 'close ' & pObject" & return & \
         "end oxtSERemoveTargetObject" & return & \
         "command oxtSEGetTargetObjects" & return & "return 'another tab'" & return & "end oxtSEGetTargetObjects" & return & \
         "command seFinalize" & return & "logIt 'finalize'" & return & "end seFinalize" & return into tStandIns
   replace "'" with quote in tStandIns
   create button "action"
   put the long id of button "action" into sAction
   set the script of sAction to tStandIns & \
         __Handler(tStack, "command", "actionApplySaveAndClose") & return & \
         __Handler(tStack, "private command", "closeObjectTab")
   TestAssert "the action compiles", the result is empty
end TestSetup

on TestTeardown
   if there is a stack "TestApplySaveCloseStack" then
      delete stack "TestApplySaveCloseStack"
   end if
end TestTeardown

--------------------------------------------------------------------------------

on TestShortcutsOnEveryPlatform
   local tPlatform
   repeat for each item tPlatform in "MacOS,Win32,Linux"
      set the cPlatform of sFinder to tPlatform
      dispatch "loadDefaults" to sFinder
      TestAssert tPlatform & ": Command-Option-Return applies, saves and closes", \
            __Find("return", true, true, false) is "actionApplySaveAndClose"
      TestAssert tPlatform & ": Command-Return applies and closes, as before", \
            __Find("return", true, false, false) is "actionApplyAndClose"
      TestAssert tPlatform & ": Enter applies and closes, as before", \
            __Find("enter", false, false, false) is "actionApplyAndClose"
      TestAssert tPlatform & ": Command-S applies and saves, as before", \
            __Find("s", true, false, false) is "actionApplyAndSave"
      TestAssert tPlatform & ": Option-Return is no shortcut: the continuation character", \
            __Find("return", false, true, false) is empty
      TestAssert tPlatform & ": Return is no shortcut", \
            __Find("return", false, false, false) is empty
      TestAssert tPlatform & ": Command-Option-Enter is no shortcut", \
            __Find("enter", true, true, false) is empty
   end repeat
end TestShortcutsOnEveryPlatform

on TestAppliesSavesAndCloses
   __Prepare empty, "applied", "TestApplySaveCloseStack"
   set the filename of stack "TestApplySaveCloseStack" to the tempName
   dispatch "actionApplySaveAndClose" to sAction
   TestAssert "it compiles, saves, then closes the tab", \
         __Log() is ("obj" & return & "compile" & return & "save" & return & "close obj" & return)
end TestAppliesSavesAndCloses

on TestCompileErrorsLeaveItOpen
   __Prepare "1", "edited", "TestApplySaveCloseStack"
   dispatch "actionApplySaveAndClose" to sAction
   TestAssert "a script with errors is neither saved nor closed", \
         __Log() is ("obj" & return & "compile" & return)
end TestCompileErrorsLeaveItOpen

on TestNotAppliedLeavesItOpen
   __Prepare empty, "edited", "TestApplySaveCloseStack"
   set the filename of stack "TestApplySaveCloseStack" to the tempName
   dispatch "actionApplySaveAndClose" to sAction
   TestAssert "a script that is not applied after the save stays open", \
         "close" is not among the words of __Log()
end TestNotAppliedLeavesItOpen

on TestCancelledSaveAsLeavesItOpen
   __Prepare empty, "applied", "TestApplySaveCloseStack"
   set the filename of stack "TestApplySaveCloseStack" to empty
   dispatch "actionApplySaveAndClose" to sAction
   TestAssert "a stack still with no file stays open", \
         __Log() is ("obj" & return & "compile" & return & "save" & return)
end TestCancelledSaveAsLeavesItOpen

on TestFailedSaveLeavesItOpen
   __Prepare empty, "applied", "TestApplySaveCloseStack"
   set the filename of stack "TestApplySaveCloseStack" to the tempName
   set the cSaveFails of sAction to true
   dispatch "actionApplySaveAndClose" to sAction
   TestAssert "a save that failed or was cancelled leaves it open", \
         __Log() is ("obj" & return & "compile" & return & "save" & return)
end TestFailedSaveLeavesItOpen

on TestNoTabDoesNothing
   __Prepare empty, "applied", "TestApplySaveCloseStack"
   set the cObject of sAction to empty
   dispatch "actionApplySaveAndClose" to sAction
   TestAssert "no script open: nothing happens", __Log() is empty
end TestNoTabDoesNothing

--------------------------------------------------------------------------------

private function __Read pName
   local tText
   put textDecode(url ("binfile:" & TestGetIDERepositoryPath() & \
         "/Toolset/palettes/script editor/behaviors/" & pName & ".livecodescript"), "UTF-8") into tText
   -- (a checkout on Windows ends its lines with CR LF)
   replace numToChar(13) & numToChar(10) with return in tText
   return tText
end __Read

-- One handler of a file, private made public so the test can call it
private function __Handler pText, pKind, pName
   local tStart, tEnd
   put offset(return & pKind && pName, pText) into tStart
   if tStart is 0 then
      throw "the editor has no" && pKind && pName
   end if
   put offset(return & "end" && pName, pText, tStart) into tEnd
   if tEnd is 0 then
      throw "the editor's" && pName && "has no end"
   end if
   local tHandler
   put char tStart + 1 to tStart + tEnd + length("end" && pName) of pText into tHandler
   if word 1 of tHandler is "private" then
      delete word 1 of tHandler
   end if
   return tHandler
end __Handler

private function __Log
   dispatch function "getLog" to sAction
   return the result
end __Log

private function __Find pKey, pCommand, pOption, pShift
   dispatch function "testFind" to sFinder with pKey, pCommand, pOption, pShift
   return the result
end __Find

private command __Prepare pErrors, pState, pStack
   set the cObject of sAction to "obj"
   set the cErrors of sAction to pErrors
   set the cState of sAction to pState
   set the cStack of sAction to pStack
   -- applying the script edits the stack; a save that goes through ends it
   set the cEdited of sAction to true
   set the cSaveFails of sAction to false
   dispatch "clearLog" to sAction
end __Prepare
