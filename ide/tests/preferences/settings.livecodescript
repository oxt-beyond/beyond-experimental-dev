script "PreferencesSettings"
/*
Copyright (C) 2027 OXT-Beyond contributors.

This file is part of OXT-Beyond, a fork of LiveCode Community.

LiveCode is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

LiveCode is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with LiveCode.  If not see <http://www.gnu.org/licenses/>.  */

-- OXT-Beyond: the settings of Preferences (revPreferencesSettings): that
-- each is described in full on every system, is changed and put back as its
-- row says, takes effect where it has one at once, and that none of the
-- preferences people could set before has gone.

constant kSettings = "revPreferencesSettings"
constant kPreferences = "revPreferences"
constant kCopy = "TestPreferencesSettings"

-- The preferences the classic window could set (LiveCode's and OpenXTalk
-- Lite's), by name. Its object sizes are in kClassicSizes.
constant kClassic = "cASKDestroy,cAskForNewStackRename,cBackDrop,cBackDropColor,cBrowseIconIsArrow,cCloseNoWarn,cCrashReportStyle,cCustomizationPath,cDesktopClickToHide,cDestroyStack,cDictionaryDisplayMethod,cDisableBrowserWidget,cDisableDataGrid,cDisablePlayerTool,cDontUseCaution,cEditorPath,cExternalScriptEditor,cExternalScriptEditorName,cGrid,cGridSize,cHttpProxy,cImageFileRelative,cInspectorBackgroundColor,cInspectorLabelBold,cInspectorLabelColor,cInspectorLabelSize,cLanguageNames,cLayoutGuides,cMacCustomStackIcon,cMakeRevMenuBarDraggable,cMakeRevMenuBarStandard,cMiddleBtnToggle,android.jdk,android.sdk,cMsgboxdontTouch,cNavigationArrows,cNewStackTextSize,cNumRecent,cPrePopulateScripts,cPreserveStackCreator,cPreserveStackVersion,cPromptToggleMsgSuppress,cQuickDictionary,CRaisePalettes,CRaiseWindows,cRecentSort,cRecentstacksAsGallery,cRenameWithDateStamp,cRenameWithRandChars,cREVAutoCreateProfiles,cREVExtension,cREVHelpHiliteColor,cRevPopups,cREVProfileReadOnly,cREVRulerMeasurement,cREVScriptShortcut,cREVTemplateMasterName,cREVToolTipDelay,cREVUIScriptShortcut,cScrnSharedMem,cSEHideErrors,cSEHideMessageBox,cSEHidePalettes,cSelectionHandleColor,cShowAudioclips,cShowPresetSizes,cShowRevolutionStacks,cShowVideoclips,cTidyUpStacks,cToolSelectorColor,cTweakMenuBarL,cTweakMenuBarT,cUseAutoUpdates,cUseDesktopAppearance,cUseSystemWindowColor,pb_cardSort,pb_controlSort,pb_indicator,pb_sections,pb_stackSort,pb_textSize,revPaletteFrameSize,cDialogTextSize,cIDELookAccent"
constant kClassicSizes = "cButtonWidth,cButtonHeight,cTabButtonWidth,cTabButtonHeight,cMenuWidth,cMenuHeight,cFieldWidth,cFieldHeight,cLabelFieldWidth,cLabelFieldHeight,cREVGraphicWidth,cREVGraphicHeight,cREVImageWidth,cREVImageHeight,cREVPlayerWidth,cREVPlayerHeight,cScrollbarWidth"
constant kClassicEditor = "editor,font;editor,fontsize;print,textsize;editor,autoformat;explicitVariables;preserveVariables;editor,commentchar;colorization,scheme;gutter,linenumbers;editor,sorthandlerlist;editor,backgroundcolor;editor,debugBackgroundcolor;editor,hscrollbar;usetabs;editor,useInteractiveFind;variables,showglobals;editor,tabdepth"
-- Every kind of row that the window can draw
constant kKinds = "switch,menu,number,size,text,path,color,button,words,own"

local sLoaded, sTools, sAsked, sFolder

on TestSetup
   put the mainStacks into sLoaded
   put the long id of stack (item 1 to -3 of the filename of this me & "/_toolwindows.livecodescript") into sTools
   insert the script of sTools into back
   keepPreferences
   put the tempName into sFolder
   create folder sFolder
   -- who is asked when it has a question
   create invisible stack "TestPreferencesAsked"
   put the long id of stack "TestPreferencesAsked" into sAsked
   set the script of sAsked to quotedScript("function oxtIDEKitDialog pSpec, @rChoice" & return & \
         "set the uAsked of stack 'TestPreferencesAsked' to pSpec['heading']" & return & \
         "put the uAnswer of stack 'TestPreferencesAsked' into rChoice" & return & "return true" & return & "end oxtIDEKitDialog")
   insert the script of sAsked into front
end TestSetup

on TestTeardown
   local tName
   remove the script of sAsked from front
   putPreferencesBack
   lock messages
   repeat for each item tName in "TestPreferencesAsked,TestPreferencesSettings,TestPreferencesListener,TestPreferencesEditor"
      if tName is among the lines of the mainStacks then
         delete stack tName
      end if
   end repeat
   if kSettings is not among the lines of sLoaded and kSettings is among the lines of the mainStacks then
      delete stack kSettings
   end if
   remove the script of sTools from back
   if "TestToolWindows" is not among the lines of sLoaded then
      delete stack "TestToolWindows"
   end if
   unlock messages
   revDeleteFolder sFolder
end TestTeardown

-- What the function pName of the settings answers
private function __Ask pName, p1, p2
   dispatch function pName to stack kSettings with p1, p2
   return the result
end __Ask

private function __All
   return __Ask("psSettings")
end __All

-- The keys of the rows of one kind, or of all
private function __Rows pKind
   local tAll, tKey, tKeys
   put __All() into tAll
   repeat for each key tKey in tAll["row"]
      if pKind is empty or tAll["row"][tKey]["kind"] is pKind then
         put tKey & return after tKeys
      end if
   end repeat
   sort lines of tKeys
   return line 1 to -1 of tKeys
end __Rows

-- The values of a menu's items
private function __Values pKey
   local tItem, tValues
   repeat for each line tItem in __Ask("psItemsOf", pKey)
      if tItem is "-" then
         next repeat
      end if
      if "|" is in tItem then
         put char 1 to offset("|", tItem) - 1 of tItem & return after tValues
      else
         put tItem & return after tValues
      end if
   end repeat
   delete the last char of tValues
   return tValues
end __Values

private function __Same pOne, pOther
   return ("x" & pOne) is ("x" & pOther)
end __Same

-- The description as another system has it: the script, with that system's
-- answer wherever it asks
private function __AllOn pPlatform
   local tScript
   get the number of cards of stack kSettings
   put the script of stack kSettings into tScript
   if pPlatform is "web" then
      replace "oxtEnvironmentIsWeb()" with "true" in tScript
   else
      replace "oxtEnvironmentIsWeb()" with "false" in tScript
      replace "the platform" with quote & pPlatform & quote in tScript
   end if
   if there is no stack kCopy then
      create invisible stack kCopy
   end if
   set the script of stack kCopy to empty
   set the script of stack kCopy to tScript
   dispatch function "psSettings" to stack kCopy
   return the result
end __AllOn

-- What is not in order with a description, one thing a line
private function __Wrong pAll
   local tSection, tCard, tKey, tRow, tSeen, tWrong, tCards, tItem, tValues, tFound
   oxtIDEUseKit the long id of stack "TestPreferencesAsked", "revToolKit"
   repeat for each item tKey in "title,icon,hint,sections"
      if pAll[tKey] is empty then
         put "no" && tKey & return after tWrong
      end if
   end repeat
   repeat for each line tSection in pAll["sections"]
      if pAll["section"][tSection]["label"] is empty or pAll["section"][tSection]["cards"] is empty then
         put "the section" && tSection && "has no name or no card" & return after tWrong
      end if
      dispatch function "tkIconPaths" to stack "TestPreferencesAsked" with pAll["section"][tSection]["icon"]
      if the result is empty then
         put "the section" && tSection && "has no icon" & return after tWrong
      end if
      repeat for each line tCard in pAll["section"][tSection]["cards"]
         add 1 to tCards
         if pAll["card"][tCard]["rows"] is empty then
            put "the card" && tCard && "is empty" & return after tWrong
         end if
         repeat for each line tKey in pAll["card"][tCard]["rows"]
            put pAll["row"][tKey] into tRow
            if tSeen[tKey] is true then
               put tKey && "is there twice" & return after tWrong
            end if
            put true into tSeen[tKey]
            if tRow["kind"] is not among the items of kKinds or tRow["kind"] is empty then
               put tKey && "is of no kind:" && tRow["kind"] & return after tWrong
            end if
            if tRow["label"] is empty then
               put tKey && "has no name" & return after tWrong
            end if
            if tRow["label"] ends with "." or tRow["label"] ends with ":" then
               put tKey && "has a name that ends with a mark:" && tRow["label"] & return after tWrong
            end if
            if tRow["help"] is not empty and the last char of tRow["help"] is not among the chars of ".?)" then
               put tKey && "has an explanation without an end:" && tRow["help"] & return after tWrong
            end if
            if tRow["pref"] is empty and tRow["kind"] is among the items of "switch,menu,number,size,text,path,color" then
               put tKey && "has no preference" & return after tWrong
            end if
            if tRow["kind"] is "size" and tRow["pref2"] is empty then
               put tKey && "has no second preference" & return after tWrong
            end if
            if tRow["kind"] is "switch" and tRow["default"] is not among the items of "true,false" then
               put tKey && "is not on or off at first:" && tRow["default"] & return after tWrong
            end if
            if tRow["kind"] is among the items of "number,size" and not (tRow["min"] < tRow["max"]) then
               put tKey && "has no range" & return after tWrong
            end if
            if tRow["needs"] is not empty and pAll["row"][word 1 of tRow["needs"]] is empty then
               put tKey && "needs what there is not:" && tRow["needs"] & return after tWrong
            end if
            if tRow["kind"] is "menu" then
               put empty into tValues
               put false into tFound
               repeat for each line tItem in tRow["items"]
                  if tItem is "-" then
                     next repeat
                  end if
                  if "|" is in tItem then
                     if char offset("|", tItem) + 1 to -1 of tItem is empty then
                        put tKey && "has an item without words" & return after tWrong
                     end if
                     put char 1 to offset("|", tItem) - 1 of tItem into tItem
                  end if
                  if __Same(tItem, tRow["default"]) then
                     put true into tFound
                  end if
               end repeat
               if not tFound then
                  put tKey && "begins with" && quote & tRow["default"] & quote & ", which its menu has not" & return after tWrong
               end if
            end if
         end repeat
      end repeat
   end repeat
   -- (the button below the sections)
   repeat for each line tKey in pAll["foot"]
      put true into tSeen[tKey]
   end repeat
   repeat for each key tKey in pAll["row"]
      if tSeen[tKey] is not true then
         put tKey && "is on no page" & return after tWrong
      end if
   end repeat
   if tCards < 15 then
      put "only" && tCards && "cards" & return after tWrong
   end if
   return line 1 to -1 of tWrong
end __Wrong

on TestEachIsDescribedOnEverySystem
   local tPlatform, tAll, tWrong
   put __Wrong(__All()) into tWrong
   if tWrong is not empty then TestDiagnostic tWrong
   TestAssert "here", tWrong is empty
   repeat for each item tPlatform in "MacOS,Win32,Linux,web"
      put __AllOn(tPlatform) into tAll
      put __Wrong(tAll) into tWrong
      TestDiagnostic tPlatform & ":" && the number of elements of tAll["row"] && "rows in" && the number of lines of tAll["sections"] && "sections"
      if tWrong is not empty then TestDiagnostic tWrong
      TestAssert "on" && tPlatform, tWrong is empty and the number of elements of tAll["row"] > 80
   end repeat
end TestEachIsDescribedOnEverySystem

on TestNothingOfTheClassicWindowIsLost
   local tPlatform, tAll, tKey, tHas, tName, tMissing, tNames
   repeat for each item tPlatform in "MacOS,Win32,Linux"
      put __AllOn(tPlatform) into tAll
      repeat for each key tKey in tAll["row"]
         put true into tHas[tAll["row"][tKey]["pref"]]
         put true into tHas[tAll["row"][tKey]["pref2"]]
      end repeat
   end repeat
   put kClassic & comma & kClassicSizes into tNames
   repeat for each item tName in tNames
      if tHas[tName] is not true then
         put tName & space after tMissing
      end if
   end repeat
   set the itemDelimiter to ";"
   repeat for each item tName in kClassicEditor
      if tHas["cScriptEditor," & tName] is not true then
         put "cScriptEditor," & tName & space after tMissing
      end if
   end repeat
   if tMissing is not empty then TestDiagnostic "missing:" && tMissing
   TestAssert "each of its preferences has a row", tMissing is empty
end TestNothingOfTheClassicWindowIsLost

-- Changes pKey to pValue and says what is wrong then, if anything
private function __Change pKey, pValue
   local tSaid
   put __Ask("psSet", pKey, pValue) into tSaid
   if tSaid is not empty then
      return pKey && "to" && quote & pValue & quote & ":" && tSaid
   end if
   if not __Same(__Ask("psValue", pKey), pValue) then
      return pKey && "is" && quote & __Ask("psValue", pKey) & quote && "after" && quote & pValue & quote
   end if
   return empty
end __Change

private command __NothingWrong pWhat, pWrong
   if pWrong is not empty then TestDiagnostic line 1 to 20 of pWrong
   TestAssert pWhat, pWrong is empty
end __NothingWrong

on TestEachSwitch
   local tKey, tWas, tWrong, tCount, tSaid
   repeat for each line tKey in __Rows("switch")
      -- (that one asks for Apple's tools)
      if tKey is "macIcon" then
         next repeat
      end if
      add 1 to tCount
      put __Ask("psValue", tKey) into tWas
      if tWas is not among the items of "true,false" then
         put tKey && "is" && quote & tWas & quote & return after tWrong
         next repeat
      end if
      repeat for each item tSaid in (not tWas) & comma & tWas
         get __Change(tKey, tSaid)
         if it is not empty and it is not "pbStacks to" && quote & "false" & quote & ":" && "It has to show something." then
            put it & return after tWrong
         end if
      end repeat
   end repeat
   TestDiagnostic tCount && "switches"
   __NothingWrong "each goes on and off, and says so", tWrong
   TestAssert "there are many", tCount > 50
end TestEachSwitch

on TestEachItemOfEachMenu
   local tKey, tWas, tValue, tValues, tWrong, tCount, tNumber
   repeat for each line tKey in __Rows("menu")
      put __Ask("psValue", tKey) into tWas
      put __Values(tKey) into tValues
      if tKey is "editorFont" and the number of lines of tValues > 6 then
         -- (a computer has hundreds)
         put line 1 to 3 of tValues & return & line -3 to -1 of tValues into tValues
      end if
      put 0 into tNumber
      repeat for each line tValue in tValues
         add 1 to tNumber
         add 1 to tCount
         get __Change(tKey, tValue)
         if it is not empty then
            put it & return after tWrong
         end if
      end repeat
      if tNumber < 2 and tKey is not "editorProgram" then
         put tKey && "has" && tNumber && "items" & return after tWrong
      end if
      get __Ask("psSet", tKey, tWas)
   end repeat
   TestDiagnostic tCount && "items"
   __NothingWrong "each can be chosen, and is what is shown then", tWrong
end TestEachItemOfEachMenu

on TestNumbersSizesAndColors
   local tAll, tKey, tRow, tWas, tWrong, tValue
   put __All() into tAll
   repeat for each line tKey in __Rows()
      put tAll["row"][tKey] into tRow
      if tRow["kind"] is not among the items of "number,size,color" then
         next repeat
      end if
      put __Ask("psValue", tKey) into tWas
      switch tRow["kind"]
         case "number"
            repeat for each item tValue in tRow["min"] & comma & tRow["max"]
               get __Change(tKey, tValue)
               if it is not empty then put it & return after tWrong
            end repeat
            break
         case "size"
            put tRow["min"] + 1 & comma & tRow["min"] + 2 into tValue
            get __Change(tKey, tValue)
            if it is not empty then put it & return after tWrong
            break
         case "color"
            get __Change(tKey, "12,34,56")
            if it is not empty then put it & return after tWrong
            break
      end switch
      get __Ask("psSet", tKey, tWas)
      if not __Same(__Ask("psValue", tKey), tWas) then
         put tKey && "was" && quote & tWas & quote && "and is" && quote & __Ask("psValue", tKey) & quote & return after tWrong
      end if
   end repeat
   __NothingWrong "each takes what its row lets through, and goes back", tWrong
end TestNumbersSizesAndColors

-- (the tests that follow are only about words that it gives: none of them
-- may change anything)
on TestWhatCannotBe
   local tLine, tKey, tValue, tWas
   repeat for each line tLine in "imageEditor|/no such/program" & return & "userFolder|/no such folder" & return & "httpProxy|proxy.example.org" & return & \
         "httpProxy|a b:80" & return & "profileName|My Profile" & return & "profileName|a-b" & return & "androidSdk|" & sFolder & return & "androidJdk|" & sFolder
      put char 1 to offset("|", tLine) - 1 of tLine into tKey
      put char offset("|", tLine) + 1 to -1 of tLine into tValue
      put __Ask("psValue", tKey) into tWas
      TestAssert tKey && "says what is wrong with" && quote & tValue & quote, __Ask("psSet", tKey, tValue) ends with "."  or __Ask("psSet", tKey, tValue) ends with "8080."
      TestAssert tKey && "is as it was", __Same(__Ask("psValue", tKey), tWas)
   end repeat
   TestAssert "a proxy that can be", __Ask("psSet", "httpProxy", "proxy.example.org:8080") is empty and the httpProxy is "proxy.example.org:8080"
   TestAssert "none", __Ask("psSet", "httpProxy", empty) is empty and the httpProxy is empty
   TestAssert "a folder that is there", __Ask("psSet", "userFolder", sFolder & slash) is empty and oxtIDEGetPreference("cCustomizationPath") is sFolder
   TestAssert "which is shown at once, though the IDE takes it when it starts again", __Ask("psValue", "userFolder") is sFolder and oxtEnvironmentCustomizationPath() is not sFolder
   TestAssert "it can be put back to the IDE's own", __Ask("psSet", "userFolder", __Ask("psDefault", "userFolder")) is empty and oxtIDEGetPreference("cCustomizationPath") is __Ask("psDefault", "userFolder")
   TestAssert "a name that can be", __Ask("psSet", "profileName", "My_Profile2") is empty and oxtIDEGetPreference("cREVTemplateMasterName") is "My_Profile2"
   TestAssert "none is the first one again", __Ask("psSet", "profileName", empty) is empty and oxtIDEGetPreference("cREVTemplateMasterName") is "Master"
   get __Ask("psSet", "pbFront", false)
   get __Ask("psSet", "pbBack", false)
   get __Ask("psSet", "pbUsed", false)
   get __Ask("psSet", "pbStacks", true)
   TestAssert "the Project Browser has to show something", __Ask("psSet", "pbStacks", false) is not empty and __Ask("psValue", "pbStacks")
end TestWhatCannotBe

-- What the engine or the rest of the IDE looks at is changed at once
on TestWhatTakesEffectAtOnce
   global gREVShowStacks, gREVLanguageNames, gREVPopups, gREVScriptShortcut, gREVUIScriptShortcut
   global gREVTemplateMasterName, gREVAutoCreateProfiles, gREVProfileReadOnly, gRevHelpHiliteColor
   local tOn
   repeat for each item tOn in "true,false"
      get __Ask("psSet", "navigationArrows", tOn)
      TestAssert "the arrow keys:" && tOn, the navigationArrows is tOn
      get __Ask("psSet", "raisePalettes", tOn)
      TestAssert "the palettes:" && tOn, the raisePalettes is tOn
      get __Ask("psSet", "raiseWindows", tOn)
      TestAssert "the windows:" && tOn, the raiseWindows is tOn
      get __Ask("psSet", "grid", tOn)
      TestAssert "the grid:" && tOn, the grid is tOn
      get __Ask("psSet", "contextMenus", tOn)
      TestAssert "context menus:" && tOn, gREVPopups is tOn
      get __Ask("psSet", "scriptShortcut", tOn)
      TestAssert "Control-Alt-click:" && tOn, gREVScriptShortcut is tOn
      get __Ask("psSet", "scriptShortcutUI", tOn)
      TestAssert "and in the IDE's windows:" && tOn, gREVUIScriptShortcut is tOn
      get __Ask("psSet", "showStacks", tOn)
      TestAssert "the IDE's own stacks:" && tOn, gREVShowStacks is tOn
      get __Ask("psSet", "languageNames", tOn)
      TestAssert "names in the Property Inspector:" && tOn, gREVLanguageNames is tOn and the cLanguageNames of card 1 of stack kPreferences is tOn
      get __Ask("psSet", "profileCreate", tOn)
      TestAssert "profiles are made:" && tOn, gREVAutoCreateProfiles is tOn
      get __Ask("psSet", "profileKeep", tOn)
      TestAssert "and keep changes:" && tOn, gREVProfileReadOnly is (not tOn) and oxtIDEGetPreference("cREVProfileReadOnly") is (not tOn)
   end repeat
   get __Ask("psSet", "toolTips", 1200)
   TestAssert "the wait before a tool tip", the toolTipDelay is 1200
   get __Ask("psSet", "gridSize", 7)
   TestAssert "the steps of the grid", the gridSize is 7
   get __Ask("psSet", "handleColor", "1,2,3")
   TestAssert "the handles", the selectionHandleColor is "1,2,3"
   get __Ask("psSet", "profileName", "Another")
   TestAssert "the first profile", gREVTemplateMasterName is "Another"
   get __Ask("psSet", "linkColor", "9, 8, 7")
   TestAssert "the links", gRevHelpHiliteColor is "9,8,7"
end TestWhatTakesEffectAtOnce

on TestTheBackdrop
   get __Ask("psSet", "backdrop", false)
   get __Ask("psSet", "backdropColor", "40,50,60")
   TestAssert "a color does not bring it", the backdrop is "none" and oxtIDEGetPreference("cBackDrop") is among the items of ",none"
   get __Ask("psSet", "backdrop", true)
   TestAssert "it has its color", the backdrop is "40,50,60"
   get __Ask("psSet", "backdropColor", "60,50,40")
   TestAssert "and the new one", the backdrop is "60,50,40"
   get __Ask("psSet", "backdrop", false)
   TestAssert "it goes", the backdrop is "none"
end TestTheBackdrop

on TestTheEditorsThemes
   local tTheme, tBack, tPref
   put "cScriptEditor,editor,backgroundcolor" into tPref
   repeat for each line tTheme in __Values("editorTheme")
      if tTheme is "Custom" then
         next repeat
      end if
      get __Ask("psSet", "editorTheme", tTheme)
      TestAssert tTheme && "is the one that is shown", __Ask("psValue", "editorTheme") is tTheme
      put oxtIDEGetPreference("cScriptEditor,editor,backgroundcolor") into tBack
      if tTheme is "Follow System Appearance" then
         TestAssert "the one that follows the system has no background of its own", the tPref of stack kPreferences is empty
      else
         TestAssert tTheme && "has its background", tBack is not empty and oxtIDEGetPreference("cScriptEditor,editor,debugBackgroundcolor") is tBack
      end if
      TestAssert tTheme && "begins with no other background", __Ask("psValue", "editorBack") is empty
      get __Ask("psSet", "editorBack", "1,2,3")
      TestAssert tTheme && "can have another", __Ask("psValue", "editorBack") is "1,2,3"
      get __Ask("psSet", "editorBack", empty)
      TestAssert tTheme && "and has its own again", __Same(oxtIDEGetPreference("cScriptEditor,editor,backgroundcolor"), tBack) and __Ask("psValue", "editorBack") is empty
   end repeat
end TestTheEditorsThemes

on TestTheMessageBoxsMode
   local tMode, tHas
   repeat for each item tMode in "system,toplevel,both,default"
      get __Ask("psSet", "messageBoxMode", tMode)
      put (the cMsgboxSysWin of stack kPreferences is true) & comma & (the cMsgboxTopLevel of stack kPreferences is true) & comma & (the cMsgboxdontTouch of stack kPreferences is true) into tHas
      switch tMode
         case "system"
            TestAssert tMode, tHas is "true,false,false"
            break
         case "toplevel"
            TestAssert tMode, tHas is "false,true,false"
            break
         case "both"
            TestAssert tMode, tHas is "true,true,false"
            break
         default
            TestAssert tMode, tHas is "false,false,true"
      end switch
      TestAssert tMode && "is shown", __Ask("psValue", "messageBoxMode") is tMode
   end repeat
end TestTheMessageBoxsMode

on TestAnotherProgram
   get __Ask("psSet", "editorProgram", "/opt/my editor/edit")
   TestAssert "a path with a space is quoted", the cExternalEditorCommand of stack kPreferences is among the items of "'/opt/my editor/edit',/opt/my editor/edit/"
   TestAssert "its name", the cExternalScriptEditorName of stack kPreferences is "edit"
   TestAssert "it is one of the menu's", __Ask("psValue", "editorProgram") is among the lines of __Values("editorProgram")
   get __Ask("psSet", "editorProgram", empty)
   TestAssert "none", the cExternalEditorCommand of stack kPreferences is empty and the cExternalScriptEditorName of stack kPreferences is empty
end TestAnotherProgram

on TestResetAll
   local tKey, tRow, tAll, tWrong, tBuild, tIs, tCount, tFirst
   put __All() into tAll
   -- (something that is not as at first, in each way a setting is kept)
   get __Ask("psSet", "showStacks", true)
   get __Ask("psSet", "toolTips", 1234)
   get __Ask("psSet", "sizeButton", "33,44")
   get __Ask("psSet", "editorTheme", "Dark Mode")
   get __Ask("psSet", "editorSize", 20)
   get __Ask("psSet", "languageNames", true)
   get __Ask("psSet", "pbFront", true)
   get __Ask("psSet", "messageBoxMode", "both")
   get __Ask("psSet", "ab_Stacks", line 2 of __Values("ab_Stacks"))
   get __Ask("psSet", "httpProxy", "a.b:1")
   put the cBuildNumber of stack kPreferences into tBuild
   dispatch "psReset" to stack kSettings
   repeat for each line tKey in __Rows()
      put tAll["row"][tKey] into tRow
      if tRow["pref"] is empty then
         next repeat
      end if
      -- (an IDE that runs from its sources wants variables declared)
      if tKey is "editorStrict" and not oxtEnvironmentIsInstalled() then
         next repeat
      end if
      add 1 to tCount
      put __Ask("psValue", tKey) into tIs
      put __Ask("psDefault", tKey) into tFirst
      if not __Same(tIs, tFirst) then
         put tKey && "is" && quote & tIs & quote & ", not" && quote & tFirst & quote & return after tWrong
      end if
   end repeat
   TestDiagnostic tCount && "settings"
   __NothingWrong "every setting is what it was at first", tWrong
   TestAssert "the engine's too", the httpProxy is empty and the toolTipDelay is 500
   TestAssert "the number of the build stays", the cBuildNumber of stack kPreferences is tBuild
end TestResetAll

on TestTheQuestionBeforeAReset
   get __Ask("psSet", "toolTips", 1234)
   set the uAnswer of sAsked to "Cancel"
   TestAssert "Cancel", __Ask("psDo", "resetAll") is empty and oxtIDEGetPreference("cREVToolTipDelay") is 1234
   TestAssert "it was asked", the uAsked of sAsked is "Reset all preferences?"
   set the uAnswer of sAsked to "Reset"
   TestAssert "Reset", __Ask("psDo", "resetAll") is "done" and oxtIDEGetPreference("cREVToolTipDelay") is 500
   oxtIDESetPreference "IDESingleLineMessageHistory", "put 1"
   set the uAnswer of sAsked to "Cancel"
   TestAssert "what was typed stays", __Ask("psDo", "clearHistory") is empty and the IDESingleLineMessageHistory of stack kPreferences is "put 1"
   set the uAnswer of sAsked to "Forget"
   TestAssert "until it is to be forgotten", __Ask("psDo", "clearHistory") is not empty and the IDESingleLineMessageHistory of stack kPreferences is empty
end TestTheQuestionBeforeAReset

on TestEverythingThatIsKept
   local tAll, tSome, tLong, tNumber
   oxtIDESetPreference "cTestPreferencesNumber", 41
   set the cTestPreferencesSet["a key"] of stack kPreferences to "a" & return & "b"
   repeat with tNumber = 1 to 100
      put "words" & tNumber & space after tLong
   end repeat
   oxtIDESetPreference "cTestPreferencesLong", tLong
   put __Ask("psAll") into tAll
   TestAssert "one a line, with its value", ("cTestPreferencesNumber" & tab & "41") is among the lines of tAll
   TestAssert "one of a set, in one line", ("cTestPreferencesSet[a key]" & tab & "a | b") is among the lines of tAll
   TestAssert "there are many", the number of lines of tAll > 20
   put __Ask("psAll", "testpreferences 41") into tSome
   TestAssert "those with every word", tSome is "cTestPreferencesNumber" & tab & "41"
   put __Ask("psAll", "testpreferenceslong") into tSome
   TestAssert "a long one is cut", the number of chars of tSome < 340 and the last char of tSome is numToCodepoint(8230)
   TestAssert "none", __Ask("psAll", "no such preference at all") is empty
end TestEverythingThatIsKept

-- Who has subscribed hears of a change, once
on TestOthersHearOfAChange
   create invisible stack "TestPreferencesListener"
   set the script of stack "TestPreferencesListener" to quotedScript("on idePreferenceChanged pName, pValue" & return & "set the uHeard of me to the uHeard of me & pValue & return" & return & "end idePreferenceChanged" & return & \
         "command listen" & return & "oxtIDESubscribe 'idePreferenceChanged:cREVToolTipDelay'" & return & "end listen" & return & \
         "command stopListening" & return & "oxtIDEUnsubscribe 'idePreferenceChanged:cREVToolTipDelay'" & return & "end stopListening")
   get __Ask("psSet", "toolTips", 700)
   dispatch "listen" to stack "TestPreferencesListener"
   get __Ask("psSet", "toolTips", 800)
   TestAssert "a change", the uHeard of stack "TestPreferencesListener" is 800 & return
   get __Ask("psSet", "toolTips", 800)
   TestAssert "not one that is none", the uHeard of stack "TestPreferencesListener" is 800 & return
   dispatch "psReset" to stack kSettings
   TestAssert "and of Reset All", the uHeard of stack "TestPreferencesListener" is 800 & return & 500 & return
   dispatch "stopListening" to stack "TestPreferencesListener"
end TestOthersHearOfAChange

-- The messages the window listens to are some that the IDE has
on TestWhatTheWindowListensTo
   local tMessage
   repeat for each line tMessage in __Ask("psWatched")
      oxtIDESubscribe tMessage
      TestAssert tMessage, the result is empty
      oxtIDEUnsubscribe tMessage
   end repeat
end TestWhatTheWindowListensTo

################################################################################
#
# The Script Editor's "own colors", which are in a file
#

-- The settings' script and the editor's, as another system runs them, with
-- folders of the test's own
private function __On pPlatform, pScript
   replace "the platform" with quote & pPlatform & quote in pScript
   replace "specialFolderPath(0x001a)" with quote & sFolder & "/Roaming" & quote in pScript
   replace "specialFolderPath(" & quote & "Preferences" & quote & ")" with quote & sFolder & "/Library-Preferences" & quote in pScript
   replace "specialFolderPath(" & quote & "Home" & quote & ")" with quote & sFolder & "/Home" & quote in pScript
   return pScript
end __On

-- Whether the line pNumber of two lists is the only one that differs
private function __OnlyLine pNumber, pOne, pOther
   if the number of lines of pOne is not the number of lines of pOther or line pNumber of pOne is line pNumber of pOther then
      return false
   end if
   put "-" into line pNumber of pOne
   put "-" into line pNumber of pOther
   -- (one of them may end with a return)
   return line 1 to -1 of pOne is line 1 to -1 of pOther
end __OnlyLine

-- pFile is where the editor of that system has always looked: releases from
-- before this window find the colours there too
private command __OwnColors pPlatform, pFile, pDark
   local tFile, tKept, tStart, tColors, tPrefs, tLine, tLeast, tBack
   repeat for each item tFile in "Roaming,Library-Preferences,Home"
      create folder sFolder & slash & tFile
   end repeat
   put sFolder & pFile into tFile
   if there is no stack kCopy then
      create invisible stack kCopy
   end if
   get the number of cards of stack kSettings
   set the script of stack kCopy to __On(pPlatform, the script of stack kSettings)
   if pDark then
      put "30,30,30" into tBack
   else
      put "255,255,255" into tBack
   end if
   oxtIDESetPreference "cScriptEditor,colorization,scheme", "default"
   oxtIDESetPreference "cScriptEditor,editor,backgroundcolor", tBack
   if there is a file tFile then
      delete file tFile
   end if
   dispatch function "psColors" to stack kCopy
   put the result into tColors
   put url ("file:" & tFile) into tStart
   TestAssert "the file is where the editor looks:" && pPlatform, there is a file tFile
   TestAssert "a line for each part, in the order of the list:" && pPlatform, the number of lines of tStart is the number of lines of tColors and the number of lines of tStart > 25
   put 21 into tLeast
   repeat for each line tLine in tStart
      put min(tLeast, contrastOf(the last word of tLine, tBack)) into tLeast
   end repeat
   TestDiagnostic pPlatform & ", on" && tBack & ": the least that can be read," && round(tLeast, 1)
   TestAssert "the colors to start from can be read, dark:" && pDark, tLeast >= 3
   set the itemDelimiter to "|"
   TestAssert "the colors are those of the file:" && pPlatform, item 2 of line 5 of tColors is the last word of line 5 of tStart and item 2 of line 1 of tColors is the last word of line 1 of tStart
   dispatch function "psSetColor" to stack kCopy with 5, "1, 2, 3"
   TestAssert "a color is taken:" && pPlatform, the result is empty
   put url ("file:" & tFile) into tKept
   TestAssert "and kept, in its line alone:" && pPlatform, the last word of line 5 of tKept is "1,2,3" and __OnlyLine(5, tKept, tStart)
   TestAssert "with the line's other words:" && pPlatform, word 1 to 3 of line 5 of tKept is word 1 to 3 of line 5 of tStart
   TestAssert "the theme is one's own then:" && pPlatform, oxtIDEGetPreference("cScriptEditor,colorization,scheme") is "Custom"
   -- what the editor of that system makes of it
   create invisible stack "TestPreferencesEditor"
   set the script of stack "TestPreferencesEditor" to __On(pPlatform, the script of stack "revSEUtilities")
   dispatch "seColorizationLoadScheme" to stack "TestPreferencesEditor" with "Custom", tPrefs
   TestAssert "the editor finds it:" && pPlatform, line 1 to -1 of tPrefs["colorization,config"] is line 1 to -1 of tKept
   lock messages
   delete stack "TestPreferencesEditor"
   unlock messages
   dispatch function "psSetColor" to stack kCopy with 5, "no such color"
   TestAssert "what is none is refused:" && pPlatform, the result is not empty and url ("file:" & tFile) is tKept
   dispatch function "psResetColors" to stack kCopy
   TestAssert "they can go back:" && pPlatform, line 1 to -1 of url ("file:" & tFile) is line 1 to -1 of tStart
end __OwnColors

on TestOwnColorsOnWindows
   __OwnColors "Win32", "/Roaming/xtalk/Preferences/customScriptColours.dat", true
end TestOwnColorsOnWindows

on TestOwnColorsOnMacOS
   __OwnColors "MacOS", "/Library-Preferences/xtalk/Preferences/customScriptColours.dat", false
end TestOwnColorsOnMacOS

-- (the file's name begins with "Preferences" there, and stays so: it is
-- where the colours are that people have)
on TestOwnColorsOnLinux
   __OwnColors "Linux", "/Home/.runrev/xtalk/PreferencescustomScriptColours.dat", false
   __OwnColors "Linux", "/Home/.runrev/xtalk/PreferencescustomScriptColours.dat", true
end TestOwnColorsOnLinux

-- A file of an earlier release, with a colour of one's own in it, is read
on TestColorsThatAreThereAlready
   local tLines, tFile, tColors
   create folder sFolder & "/Roaming"
   create folder sFolder & "/Roaming/xtalk"
   create folder sFolder & "/Roaming/xtalk/Preferences"
   put sFolder & "/Roaming/xtalk/Preferences/customScriptColours.dat" into tFile
   get the number of cards of stack kSettings
   create invisible stack kCopy
   set the script of stack kCopy to __On("Win32", the script of stack kSettings)
   dispatch function "psColors" to stack kCopy
   put url ("file:" & tFile) into tLines
   put "9,9,9" into the last word of line 3 of tLines
   put tLines & return into url ("file:" & tFile)
   dispatch function "psColors" to stack kCopy
   put the result into tColors
   set the itemDelimiter to "|"
   TestAssert "it is shown", item 2 of line 3 of tColors is "9,9,9"
   dispatch function "psSetColor" to stack kCopy with 1, "8,8,8"
   put url ("file:" & tFile) into tLines
   TestAssert "and stays when another is changed", the last word of line 3 of tLines is "9,9,9" and the last word of line 1 of tLines is "8,8,8"
end TestColorsThatAreThereAlready

on TestTheSampleHasEveryWordOfAScript
   local tSample, tWord
   put __Ask("psSample") into tSample
   repeat for each word tWord in "on local put into ask with if then exit end repeat --"
      TestAssert tWord, tWord is in tSample
   end repeat
   create button "sample" in card 1 of stack "TestPreferencesAsked"
   set the script of it to tSample
   TestAssert "it is a script", line 1 to -1 of the script of button "sample" of stack "TestPreferencesAsked" is line 1 to -1 of tSample
end TestTheSampleHasEveryWordOfAScript
