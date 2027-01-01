script "revPreferencesSettings"
-- OXT-Beyond: the settings of Preferences, without the window: which there
-- are, in what sections, what each is called and explained with, what it is
-- now, what it was to begin with, and what happens when it is changed.
--
-- The window (revPreferencesGUI, beside this file) shows them through
-- revSettingsKit, and calls the handlers that follow with "dispatch":
--
--    function psSettings()            all of it, as skTake of the kit takes it
--    function psValue(pKey)           what a setting is now
--    function psSet(pKey, pValue)     changes it; returns nothing, or why not
--    function psDefault(pKey)         what it was to begin with
--    function psDo(pKey)              the button of a row, or of the window;
--                                     returns words for the row, if any
--    function psWatched()             the messages that say that one of them
--                                     was changed elsewhere in the IDE
--
--    function psItemsOf(pKey)         a menu's items now, after one was added
--    function psAll(pWords)           every preference, as text
--    function psColors(), psSetColor(pNumber, pColor), psResetColors(),
--    function psSample()              the Script Editor's "own colors"
--    command psReset                  Reset All, without the question
--
-- A setting is a preference of the stack "revPreferences", where the whole
-- IDE has them, under the names they have had since LiveCode and OpenXTalk
-- Lite: nothing is kept in another place or under another name, and a
-- release from before this window finds them all.

-- What psSettings returns, and for each setting (["row"][key]) also
--    ["pref"]     the preference's name
--    ["pref2"]    the second one's, of a size
--    ["default"]  what it shows when nobody has chosen anything
--    ["not"]      true when the preference is the opposite of what is shown
local sPs
-- The section and the card that are described now
local sPsSection, sPsCard

-- The colours that the menus of the card's tools name
constant kToolColors = "black|Black;gray40|Dark gray;gray50|Gray;red|Red;255,140,0|Orange;150,80,0|Brown;yellow|Yellow;0,128,0|Green;25,156,168|Teal;blue|Blue;purple|Purple"

################################################################################
#
# What the window calls
#

function psSettings
   if sPs is empty then
      psDescribe
   end if
   return sPs
end psSettings

-- What is on this platform: "mac", "windows", "linux" or "web"
private function psOn pPlatform
   if oxtEnvironmentIsWeb() then
      return pPlatform is "web"
   end if
   switch the platform
      case "MacOS"
         return pPlatform is "mac"
      case "Win32"
         return pPlatform is "windows"
      case "Linux"
         return pPlatform is "linux"
   end switch
   return false
end psOn

-- The messages that say that the View menu, the Tools palette and so on have
-- changed a setting that is also here
function psWatched
   local tName, tAll
   repeat for each item tName in "cShowRevolutionStacks,cIDELookAccent,cToolbarText,cToolbarIcons,revMenubar_look,revTools_look,cGrid,cBackDrop,cLayoutGuides,cDisablePlayerTool,pb_openAtStartup,pb_indicator,pb_sections,pb_stackSort,pb_cardSort,pb_controlSort,pb_textSize,cHomeAtStartup,cWebHomeAtStartup,revPaletteFrameSize,cHyperCardFixScripts,cHyperCardMessageOrder,cHyperCardClassicLook,cHyperCardMacFonts,cHyperCardImportSummary,cDialogTextSize,cNumRecent,cEditorPath,cTweakMenuBarL,cTweakMenuBarT,tAutoUpdatesLastChecked"
      put "idePreferenceChanged:" & tName & return after tAll
   end repeat
   put "idePreferenceChanged:cScriptEditor,editor,fontSize" & return & "ideLookColorChanged" after tAll
   return tAll
end psWatched

################################################################################
#
# What a setting is
#

-- What a setting is now, as its row shows it
function psValue pKey
   local tRow, tPref, tValue, tSet
   if sPs is empty then
      psDescribe
   end if
   put sPs["row"][pKey] into tRow
   put tRow["pref"] into tPref
   if tPref begins with "cScriptEditor," then
      return psEditorValue(pKey)
   end if
   switch pKey
      case "languageNames"
         -- (of the card, not of the stack)
         return the cLanguageNames of card 1 of stack "revPreferences" is true
      case "httpProxy"
         return the httpProxy
      case "userFolder"
         -- (the one that is kept: the IDE takes it when it starts again)
         put oxtIDEGetPreference(tPref) into tValue
         if tValue is empty then
            return oxtInternal__DefaultCustomizationPath()
         end if
         return tValue
      case "accent"
         return oxtIDELookAccent()
      case "dialogText"
         return oxtIDEDialogTextSize()
      case "newStackText"
         return oxtIDENewStackTextSize()
      case "menubarLook"
      case "toolsLook"
         if oxtIDEGetPreference(tPref) is "classic" then
            return "classic"
         end if
         return "modern"
      case "backdrop"
         return the backdrop is not "none"
      case "raisePalettes"
         return the raisePalettes
      case "raiseWindows"
         return the raiseWindows
      case "pbStacks"
      case "pbFront"
      case "pbBack"
      case "pbUsed"
         put oxtIDEGetPreference("pb_sections") into tValue
         if tValue is empty then
            return tRow["default"]
         end if
         return psListName(pKey) is among the items of tValue
      case "androidSdk"
         return the cMobileSupport["android.sdk"] of stack "revPreferences"
      case "androidJdk"
         return psJdk()
      case "messageBoxMode"
         return psMessageBoxMode()
      case "editorProgram"
         return the cExternalEditorCommand of stack "revPreferences"
      case "updatesLast"
         return psLastLook()
      case "updatesVersion"
         return psVersion()
      case "settingsFile"
         return psFile()
   end switch
   if pKey begins with "ab_" then
      -- (they are in three sets of their own)
      put char 1 to offset("[", tPref) - 1 of tPref into tSet
      put char offset("[", tPref) + 1 to -2 of tPref into tPref
      put the customProperties[tSet] of stack "revPreferences" into tValue
      if tValue[tPref] is empty then
         return tRow["default"]
      end if
      return tValue[tPref]
   end if
   if tPref is empty then
      return empty
   end if
   put oxtIDEGetPreference(tPref) into tValue
   switch tRow["kind"]
      case "switch"
         if tValue is not among the items of "true,false" then
            return tRow["default"]
         end if
         if tRow["not"] is true then
            return tValue is not true
         end if
         return tValue is true
      case "number"
         if tValue is not an integer then
            return tRow["default"]
         end if
         break
      case "size"
         if tValue is not an integer then
            put item 1 of tRow["default"] into tValue
         end if
         put comma after tValue
         if oxtIDEGetPreference(tRow["pref2"]) is an integer then
            put oxtIDEGetPreference(tRow["pref2"]) after tValue
         else
            put item 2 of tRow["default"] after tValue
         end if
         break
      default
         if tValue is empty then
            return tRow["default"]
         end if
   end switch
   return tValue
end psValue

function psItemsOf pKey
   return sPs["row"][pKey]["items"]
end psItemsOf

-- What a setting was to begin with. Empty for a row that is not one.
function psDefault pKey
   if sPs is empty then
      psDescribe
   end if
   switch pKey
      case "userFolder"
         return oxtInternal__DefaultCustomizationPath()
      case "androidJdk"
         if the cMobileSupport["android.jdk"] of stack "revPreferences" is empty then
            -- (the one that was found)
            return psJdk()
         end if
         break
   end switch
   return sPs["row"][pKey]["default"]
end psDefault

-- Whether the Script Editor's preference has been chosen, and what it is
-- when it has not. (oxtIDEGetPreference would say which font the editor
-- takes then.)
private function psEditorValue pKey
   local tPref, tValue, tName
   put sPs["row"][pKey]["pref"] into tPref
   put the tPref of stack "revPreferences" into tValue
   switch pKey
      case "editorTheme"
         return psTheme()
      case "editorFont"
         if tValue is empty then
            return "Default"
         end if
         return tValue
      case "editorBack"
      case "editorDebugBack"
         if tValue is among the items of ",default" or tValue is psThemeBack(psTheme()) then
            return empty
         end if
         return tValue
   end switch
   if tValue is empty then
      -- (when the IDE has started once it is never empty)
      if pKey is "editorSize" then
         return sPs["row"][pKey]["default"]
      end if
      put char 15 to -1 of tPref into tName
      dispatch "oxtSEGetDefaultPreference" to stack "revSEUtilities" with tName
      put the result into tValue
   end if
   if tValue is empty then
      return sPs["row"][pKey]["default"]
   end if
   return tValue
end psEditorValue

-- A preference as it is kept: empty when nobody has chosen it
private function psKept pPref
   return the pPref of stack "revPreferences"
end psKept

-- The theme in front. The editor follows the system while it has no
-- background of its own, whatever the scheme's name is (sePrefInit).
private function psTheme
   local tScheme, tBack
   put psKept("cScriptEditor,colorization,scheme") into tScheme
   put psKept("cScriptEditor,editor,backgroundcolor") into tBack
   if tScheme is "Custom" then
      return "Custom"
   end if
   if tBack is among the items of ",default" then
      return "Follow System Appearance"
   end if
   if tScheme is empty then
      return "Default"
   end if
   return tScheme
end psTheme

-- The background that goes with a theme: none for the one that follows the
-- system. Your own colors have that of white or near black they are for.
private function psThemeBack pTheme
   switch pTheme
      case "Default"
         return "255,255,255"
      case "Dark Mode"
         return "51,51,51"
      case "Revolution classic"
         return "230,230,230"
      case "vibrant"
         return "0,0,0"
      case "oxt lite light"
         return "242,242,242"
      case "oxt lite dark"
         return "40,40,40"
   end switch
   return empty
end psThemeBack

-- The name the Project Browser has for a list that the row pKey shows
private function psListName pKey
   switch pKey
      case "pbFront"
         return "Front scripts"
      case "pbBack"
         return "Back scripts"
      case "pbUsed"
         return "Stacks in use"
   end switch
   return "Stacks"
end psListName

-- A new stack's sizes are in the File menu, but not in a browser
private function psPresetSizesAtFirst
   return not psOn("web")
end psPresetSizesAtFirst

-- Whether this Linux has what the Player tool plays movies with
private function psPlayerCanPlay
   local tCan
   try
      dispatch function "oxtInternal__LinuxPlayerCanPlay" to stack "home"
      put the result into tCan
   catch tCan
      put true into tCan
   end try
   return tCan is not false
end psPlayerCanPlay

-- The JDK in use, as its folder. On a Mac the library says which folder in
-- the bundle it is.
private function psJdk
   local tPath
   put oxtIDEDeployAndroidGetJDK() into tPath
   if the platform is "MacOS" and tPath is not empty then
      set the itemDelimiter to slash
      if the last item of tPath is empty then
         delete the last item of tPath
      end if
      if item -2 to -1 of tPath is "Contents/Home" then
         delete item -2 to -1 of tPath
      end if
   end if
   return tPath
end psJdk

private function psMessageBoxMode
   local tSystem, tTop
   if the cMsgboxdontTouch of stack "revPreferences" is true then
      return "default"
   end if
   put the cMsgboxSysWin of stack "revPreferences" is true into tSystem
   put the cMsgboxTopLevel of stack "revPreferences" is true into tTop
   if tSystem and tTop then
      return "both"
   end if
   if tSystem then
      return "system"
   end if
   if tTop then
      return "toplevel"
   end if
   return "default"
end psMessageBoxMode

private function psLastLook
   local tWhen
   put the tAutoUpdatesLastChecked of stack "revPreferences" into tWhen
   if tWhen is not a number then
      return "Never"
   end if
   convert tWhen to short date and short time
   return tWhen
end psLastLook

private function psVersion
   local tName, tBuild
   put the title of stack "revMenubar" into tName
   if tName is empty then
      put "OXT-Beyond" into tName
   end if
   put the cBuildNumber of stack "revPreferences" into tBuild
   if tBuild is not empty then
      put ", build" && tBuild after tName
   end if
   return tName
end psVersion

private function psFile
   if psOn("web") then
      return "In this browser, for this page."
   end if
   return the effective filename of stack "revPreferences"
end psFile

-- Every preference there is, also those the IDE keeps for itself, one a
-- line: its name, a tab and its value. With pWords only the lines that have
-- all of them.
function psAll pWords
   local tAll, tSet, tSets, tKey, tKeys, tLine, tLines, tWord, tHas
   put the customPropertySets of stack "revPreferences" into tSets
   put the customProperties of stack "revPreferences" into tAll
   put the keys of tAll into tKeys
   repeat for each line tKey in tKeys
      put tKey & tab & psShown(tAll[tKey]) & return after tLines
   end repeat
   repeat for each line tSet in tSets
      put the customProperties[tSet] of stack "revPreferences" into tAll
      put the keys of tAll into tKeys
      repeat for each line tKey in tKeys
         put tSet & "[" & tKey & "]" & tab & psShown(tAll[tKey]) & return after tLines
      end repeat
   end repeat
   sort lines of tLines
   if pWords is empty then
      return line 1 to -1 of tLines
   end if
   put empty into tKeys
   repeat for each line tLine in tLines
      put true into tHas
      repeat for each word tWord in pWords
         if tWord is not in tLine then
            put false into tHas
            exit repeat
         end if
      end repeat
      if tHas and tLine is not empty then
         put tLine & return after tKeys
      end if
   end repeat
   return line 1 to -1 of tKeys
end psAll

-- A value in one line that is not too long
private function psShown pValue
   if pValue is an array then
      return "(a list of" && the number of elements of pValue & ")"
   end if
   if null is in pValue then
      return "(data," && the number of bytes of pValue && "bytes)"
   end if
   replace return with " | " in pValue
   replace tab with space in pValue
   if the number of chars of pValue > 300 then
      put char 1 to 300 of pValue & numToCodepoint(8230) into pValue
   end if
   return pValue
end psShown

################################################################################
#
# Changing one
#

-- Changes a setting, and returns nothing, or why it was not changed: words
-- for the row it is in
function psSet pKey, pValue
   local tRow, tPref, tWrong, tSections, tSet, tAll, tName
   global gREVShowStacks
   if sPs is empty then
      psDescribe
   end if
   put sPs["row"][pKey] into tRow
   put tRow["pref"] into tPref
   put psWhyNot(pKey, pValue) into tWrong
   if tWrong is not empty then
      return tWrong
   end if
   if tPref begins with "cScriptEditor," then
      psSetEditor pKey, pValue
      return empty
   end if
   switch pKey
      case "showStacks"
         -- (the lists that hear of it look at the global)
         put pValue is true into gREVShowStacks
         psKeep pKey, pValue
         break
      case "languageNames"
         set the cLanguageNames of card 1 of stack "revPreferences" to pValue is true
         oxtInternal__SavePreferences
         break
      case "userFolder"
      case "androidSdk"
      case "androidJdk"
         if the number of chars of pValue > 1 and pValue ends with slash then
            delete the last char of pValue
         end if
         if pKey is "userFolder" then
            psKeep pKey, pValue
         else
            set the cMobileSupport[tPref] of stack "revPreferences" to pValue
            oxtInternal__SavePreferences
         end if
         break
      case "accent"
         oxtIDESetLookAccent pValue
         return the result
      case "dialogText"
         oxtIDESetDialogTextSize pValue
         return the result
      case "newStackText"
         if pValue is tRow["default"] then
            put empty into pValue
         end if
         psKeep pKey, pValue
         break
      case "layoutGuides"
         if psValue(pKey) is not (pValue is true) then
            oxtIDEToggle "Layout Guides"
         end if
         return empty
      case "backdrop"
         if psValue(pKey) is not (pValue is true) then
            oxtIDEToggle "Backdrop"
         end if
         return empty
      case "profileName"
         if pValue is empty then
            put tRow["default"] into pValue
         end if
         psKeep pKey, pValue
         break
      case "pbStacks"
      case "pbFront"
      case "pbBack"
      case "pbUsed"
         repeat for each item tName in "pbStacks,pbFront,pbBack,pbUsed"
            if (tName is pKey and pValue is true) or (tName is not pKey and psValue(tName) is true) then
               if tSections is not empty then
                  put comma after tSections
               end if
               put psListName(tName) after tSections
            end if
         end repeat
         if tSections is empty then
            return "It has to show something."
         end if
         oxtIDESetPreference "pb_sections", tSections
         break
      case "messageBoxMode"
         set the cMsgboxdontTouch of stack "revPreferences" to pValue is "default"
         set the cMsgboxSysWin of stack "revPreferences" to pValue is among the items of "system,both"
         set the cMsgboxTopLevel of stack "revPreferences" to pValue is among the items of "toplevel,both"
         oxtInternal__SavePreferences
         break
      case "editorProgram"
         if pValue is not empty and not (pValue begins with "'") then
            put psProgramCommand(pValue) into pValue
         end if
         set the cExternalEditorCommand of stack "revPreferences" to pValue
         oxtIDESetPreference "cExternalScriptEditorName", psProgramName(pValue)
         put psProgramItems() into sPs["row"][pKey]["items"]
         break
      default
         if pKey begins with "ab_" then
            put char 1 to offset("[", tPref) - 1 of tPref into tSet
            put char offset("[", tPref) + 1 to -2 of tPref into tPref
            put the customProperties[tSet] of stack "revPreferences" into tAll
            put pValue into tAll[tPref]
            set the customProperties[tSet] of stack "revPreferences" to tAll
            oxtInternal__SavePreferences
            return empty
         end if
         psKeep pKey, pValue
   end switch
   psApply pKey
   return empty
end psSet

-- Writes a setting's preference. Whoever subscribed to it hears of it.
private command psKeep pKey, pValue
   local tRow
   put sPs["row"][pKey] into tRow
   switch tRow["kind"]
      case "size"
         oxtIDESetPreference tRow["pref"], item 1 of pValue
         oxtIDESetPreference tRow["pref2"], item 2 of pValue
         if pKey is "menubarAt" then
            -- (only then are the two looked at)
            oxtIDESetPreference "cTweakMenuBarOffset", true
         end if
         break
      case "switch"
         put pValue is true into pValue
         if tRow["not"] is true then
            put not pValue into pValue
         end if
      default
         oxtIDESetPreference tRow["pref"], pValue
   end switch
end psKeep

-- Why a value cannot be taken, and nothing when it can
private function psWhyNot pKey, pValue
   local tChar, tFound
   switch pKey
      case "imageEditor"
         if pValue is not empty and there is no file pValue and there is no folder pValue then
            return "There is no such program."
         end if
         break
      case "userFolder"
         -- (the IDE makes its own when it starts)
         if pValue is not empty and there is no folder pValue and pValue is not psDefault(pKey) then
            return "There is no such folder."
         end if
         break
      case "httpProxy"
         if pValue is not empty and (":" is not in pValue or the number of words of pValue > 1) then
            return "Write it as host:port, such as proxy.example.org:8080."
         end if
         break
      case "profileName"
         repeat for each char tChar in pValue
            if tChar is not in "abcdefghijklmnopqrstuvwxyz0123456789_" then
               return "It can have only letters, digits and underscores."
            end if
         end repeat
         break
      case "macIcon"
         if pValue is true then
            put shell("xcode-select -p >/dev/null 2>&1 && echo installed") into tFound
            if "installed" is not in tFound then
               return "That takes Apple's developer tools. This installs them, in the Terminal: xcode-select --install"
            end if
         end if
         break
      case "androidSdk"
         if pValue is not empty and not oxtIDEDeployAndroidIsValidSDK(pValue) then
            return "That folder is not an Android SDK that can be used. It has to have" && oxtIDEDeployAndroidRequiredSDK() & "."
         end if
         break
      case "androidJdk"
         if pValue is not empty and not oxtIDEDeployAndroidIsValidJDK(pValue) then
            return "That folder is not a JDK that can be used. Android's tools need JDK 17."
         end if
         break
   end switch
   return empty
end psWhyNot

-- Puts a setting into effect where keeping it is not enough
private command psApply pKey
   local tPref, tValue, tStack
   global gREVShowStacks, gREVLanguageNames, gREVPopups, gREVScriptShortcut, gREVUIScriptShortcut
   global gREVTemplateMasterName, gREVAutoCreateProfiles, gREVProfileReadOnly, gRevHelpHiliteColor
   put sPs["row"][pKey]["pref"] into tPref
   switch pKey
      case "showStacks"
         put oxtIDEGetPreference(tPref) is true into gREVShowStacks
         lock screen
         psTell "revSearch", "oxtFeedBack"
         oxtUpdateAB
         repeat for each line tStack in oxtPalettesList()
            send "revUpdatePalette" to this card of stack tStack
         end repeat
         unlock screen
         break
      case "languageNames"
         put psValue(pKey) into gREVLanguageNames
         try
            send "selectedObjectChanged" to stack "revBackScriptLibrary"
         catch tValue
         end try
         ideCorePropertyInspectorRefreshPropertyLabels
         break
      case "navigationArrows"
         set the navigationArrows to psValue(pKey)
         break
      case "scriptShortcut"
         put psValue(pKey) into gREVScriptShortcut
         break
      case "scriptShortcutUI"
         put psValue(pKey) into gREVUIScriptShortcut
         break
      case "contextMenus"
         put psValue(pKey) into gREVPopups
         break
      case "tidyUp"
         if psValue(pKey) is true and "revMenubar" is among the lines of the openStacks then
            send "mbTidyUpStacks" to stack "revMenubar" in 3 ticks
         end if
         break
      case "httpProxy"
         set the httpProxy to oxtIDEGetPreference(tPref)
         break
      case "toolTips"
         set the toolTipDelay to psValue(pKey)
         break
      case "desktopLook"
      case "macWindow"
         try
            do "set the" && char 2 to -1 of tPref && "to" && psValue(pKey)
         catch tValue
            -- (an engine without the property)
         end try
         break
      case "menubarWindow"
         psTell "revMenubar", "mbWindowDecorations"
         break
      case "menubarDrag"
         psTell "revMenubar", "mbAdjustWindowSize"
         break
      case "browseCursor"
         send "oxtUpdBrowseCursors" to stack "home"
         break
      case "handleColor"
         set the selectionHandleColor to psValue(pKey)
         break
      case "grid"
         set the grid to psValue(pKey)
         break
      case "gridSize"
         set the gridSize to psValue(pKey)
         break
      case "rulers"
         if "revRulersH" is among the lines of the openStacks then
            oxtCalculateRulers
         end if
         break
      case "backdrop"
      case "backdropColor"
         if oxtIDEGetPreference("cBackDrop") is among the items of ",none" then
            set the backdrop to "none"
         else
            set the backdrop to psValue("backdropColor")
            oxtIDESetPreference "cBackDrop", psValue("backdropColor")
         end if
         break
      case "inspectorLabel"
      case "inspectorBold"
      case "inspectorSize"
      case "inspectorBack"
         repeat for each line tStack in the openStacks
            if tStack begins with "revPropertyInspector " then
               psTell tStack, "updateInspector"
            end if
         end repeat
         break
      case "linkColor"
         put psValue(pKey) into gRevHelpHiliteColor
         replace space with empty in gRevHelpHiliteColor
         break
      case "profileName"
         put psValue(pKey) into gREVTemplateMasterName
         break
      case "profileCreate"
         put psValue(pKey) into gREVAutoCreateProfiles
         break
      case "profileKeep"
         put not psValue(pKey) into gREVProfileReadOnly
         break
      case "androidSdk"
      case "androidJdk"
         oxtIDEDeployAndroidInitialize
         break
      case "raisePalettes"
         set the raisePalettes to oxtIDEGetPreference(tPref) is not false
         break
      case "raiseWindows"
         set the raiseWindows to oxtIDEGetPreference(tPref) is true
         break
      case "menubarAt"
         if "revMenubar" is among the lines of the openStacks then
            set the topLeft of stack "revMenubar" to psValue(pKey)
         end if
         break
      case "sharedMemory"
         send "oxtToggleScreenSharedMemory" to stack "home"
         break
      case "messageBoxMode"
         if there is a stack "message box" then
            send "tWDTroubleshooting" to stack "message box"
         end if
         break
   end switch
end psApply

-- Sends a message to a window of the IDE when it is open
private command psTell pStack, pMessage
   local tError
   if pStack is among the lines of the openStacks then
      try
         send pMessage to stack pStack
      catch tError
         -- (what another window does wrong is not this one's)
      end try
   end if
end psTell

-- The Script Editor's own, which every open one reads again
private command psSetEditor pKey, pValue
   local tPref
   put sPs["row"][pKey]["pref"] into tPref
   switch pKey
      case "editorTheme"
         psSetTheme pValue
         break
      case "editorFont"
         if pValue is "Default" then
            put empty into pValue
         end if
         oxtIDESetPreference tPref, pValue
         break
      case "editorBack"
      case "editorDebugBack"
         if pValue is empty then
            put psThemeBack(psTheme()) into pValue
         end if
         oxtIDESetPreference tPref, pValue
         break
      default
         oxtIDESetPreference tPref, pValue
   end switch
   psUpdateEditors
end psSetEditor

private command psSetTheme pTheme
   local tBack, tPref
   -- (a second scheme for dark, which early versions had, would overrule it)
   oxtIDESetPreference "cScriptEditor,colorization,schemedark", empty
   if pTheme is "Custom" then
      get psColorLines()
      oxtIDESetPreference "cScriptEditor,colorization,scheme", "Custom"
      -- while the background follows the system, only its light one is
      -- drawn in these colours: it gets the one it has now
      put "255,255,255" into tBack
      if oxtIDEAppearanceIsDark() then
         put "30,30,30" into tBack
      end if
      repeat for each item tPref in "backgroundcolor,debugBackgroundcolor"
         put "cScriptEditor,editor," & tPref into tPref
         if the tPref of stack "revPreferences" is among the items of ",default" then
            oxtIDESetPreference tPref, tBack
         end if
      end repeat
      exit psSetTheme
   end if
   if pTheme is "Follow System Appearance" then
      oxtIDESetPreference "cScriptEditor,colorization,scheme", "default"
   else
      oxtIDESetPreference "cScriptEditor,colorization,scheme", pTheme
   end if
   put psThemeBack(pTheme) into tBack
   oxtIDESetPreference "cScriptEditor,editor,backgroundcolor", tBack
   oxtIDESetPreference "cScriptEditor,editor,debugBackgroundcolor", tBack
end psSetTheme

private command psUpdateEditors
   local tEditor
   lock screen
   repeat for each line tEditor in oxtListScriptEditors()
      send "oxtSEUpdate" to tEditor
   end repeat
   unlock screen
end psUpdateEditors

################################################################################
#
# The Script Editor's "own colors"
#

-- They are in a file of their own, one line for each part of a script:
-- "group commands bold 2,140,255". The editor reads it, and so do releases
-- from before this window, so its lines stay as they are.

-- The parts, one a line: what the file calls it, and what is said here
constant kColorParts = "commands|Commands;properties|Properties;functions|Functions;error|Errors;singlecomment|Comments in a line;multicomment|Comments of several lines;identifier|Names and variables;literal|Words in quotes;number|Numbers;keyword|Other keywords;operator|Signs;continuation|Lines that go on;command|command;private|private;on|on;end|end;if|if;then|then;else|else;function|function;setprop|setprop;getprop|getprop;repeat|repeat;switch|switch;try|try;catch|catch;case|case;default|default;finally|finally;next|next;exit|exit"
-- The colours they have at first on a dark background. On a light one they
-- are those of the editor's own light theme.
constant kColorsOnDark = "group commands bold 2,140,255;group properties none 46,114,255;group functions none 255,255,0;class error none 255,255,255;class singlecomment bold 248,0,255;class multicomment italic 248,0,255;class identifier none 175,175,175;class literal none 255,255,0;class number none 191,187,217;class keyword none 144,255,159;class operator none 240,0,255;class continuation none 255,83,206;keyword command bold 175,175,175;keyword private bold 175,175,175;keyword on bold 2,140,255;keyword end bold 2,140,255;keyword if bold 2,140,255;keyword then bold 2,140,255;keyword else bold 0,255,0;keyword function bold 255,255,155;keyword setprop bold 255,255,168;keyword getprop bold 255,255,188;keyword repeat bold 2,140,255;keyword switch bold 255,145,2;keyword try bold 255,0,255;keyword catch bold 2,140,255;keyword case bold 255,145,2;keyword default bold 67,255,23;keyword finally bold 54,255,3;keyword next bold 0,255,0;keyword exit bold 0,255,5"

-- The parts of a script that can have a colour, one a line: words|colour
function psColors
   local tLines, tLine, tPart, tParts, tAll
   put psColorLines() into tLines
   put kColorParts into tParts
   replace ";" with return in tParts
   repeat for each line tPart in tParts
      put psColorLine(tLines, char 1 to offset("|", tPart) - 1 of tPart) into tLine
      put char offset("|", tPart) + 1 to -1 of tPart & "|" & the last word of line tLine of tLines & return after tAll
   end repeat
   delete the last char of tAll
   return tAll
end psColors

-- Gives the part with the number pNumber of psColors a colour, and has the
-- editor use these colours. Returns nothing, or why not.
function psSetColor pNumber, pColor
   local tLines, tLine, tParts, tPart
   put psColorLines() into tLines
   put kColorParts into tParts
   replace ";" with return in tParts
   put line pNumber of tParts into tPart
   put char 1 to offset("|", tPart) - 1 of tPart into tPart
   put psColorLine(tLines, tPart) into tLine
   if tLine is 0 or pColor is not a color then
      return "That is not a color."
   end if
   replace space with empty in pColor
   put pColor into the last word of line tLine of tLines
   return psKeepColors(tLines)
end psSetColor

-- All of them as they were to begin with
function psResetColors
   return psKeepColors(psFirstColors())
end psResetColors

private function psKeepColors pLines
   put pLines into url ("file:" & psColorsFile())
   if the result is not empty then
      return "The file of the colors could not be written:" && the result
   end if
   psSetTheme "Custom"
   psUpdateEditors
   return empty
end psKeepColors

-- The number of the line for a part
private function psColorLine pLines, pPart
   local tLine, tNumber
   put 0 into tNumber
   repeat for each line tLine in pLines
      add 1 to tNumber
      if word 2 of tLine is pPart then
         return tNumber
      end if
   end repeat
   return 0
end psColorLine

-- The lines of the file, which is made when there is none yet
private function psColorLines
   local tPath, tLines
   put psColorsFile() into tPath
   put url ("file:" & tPath) into tLines
   filter tLines without empty
   if the number of lines of tLines < 3 then
      put psFirstColors() into tLines
      put tLines into url ("file:" & tPath)
   end if
   return tLines
end psColorLines

private function psFirstColors
   local tLines, tFirst
   put kColorsOnDark into tLines
   replace ";" with return in tLines
   dispatch function "oxtSECustomSchemeStart" to stack "revSEUtilities" with tLines
   put the result into tFirst
   if tFirst is empty then
      return tLines
   end if
   return tFirst
end psFirstColors

-- Where the Script Editor looks for it (seColorizationLoadScheme): on Linux
-- with no slash before the name
private function psColorsFile
   local tFolder
   switch the platform
      case "MacOS"
         put specialFolderPath("Preferences") & "/xtalk/Preferences/" into tFolder
         break
      case "Win32"
         put specialFolderPath(0x001a) & "/xtalk/Preferences/" into tFolder
         break
      default
         put specialFolderPath("home") & "/.runrev/xtalk/Preferences" into tFolder
   end switch
   oxtEnsurePath tFolder
   return tFolder & "customScriptColours.dat"
end psColorsFile

-- A script with every part in it, to look at the colours with
function psSample
   local tText
   put "-- This is what a script looks like now" & return & \
         "on mouseUp pButton" & return & \
         "   local tName, tCount" & return & \
         "   put the short name of me into tName -- this button" & return & \
         "   ask `How many lines?` with 3" & return & \
         "   if it is not a number then" & return & \
         "      exit mouseUp" & return & \
         "   end if" & return & \
         "   put min(it, 100) into tCount" & return & \
         "   repeat with i = 1 to tCount" & return & \
         "      put tName && i & return after field `List`" & return & \
         "   end repeat" & return & \
         "end mouseUp" into tText
   replace "`" with quote in tText
   return tText
end psSample

################################################################################
#
# Another program for scripts
#

-- The editors that this computer has, as lines of command|name
private function psPrograms
   local tName, tFound, tFolder, tNames
   if psOn("linux") then
      put "bluefish,bvi,code,codium,cream,dav-text,dte,e3,ed,eftp,emacs,emacs-gtk,featherpad,fte,geany,gedit,ghostwriter,gnome-text-editor,gobby,gprompter,jed,joe,jove,juffed,jupp,kakoune,kate,kephra,kwrite,l3afpad,leafpad,le,levee,micro,mousepad,nano,nano-tiny,ne,nedit,notepadqq,nvi,omegat,pluma,pulsar,retext,subl,tea,the,tilde,vile,vis,xed,yudit,zed,zim" into tNames
      repeat for each item tName in tNames
         if there is a file ("/usr/bin/" & tName) then
            put "/usr/bin/" & tName & "|" & tName & return after tFound
         end if
      end repeat
   else if psOn("mac") then
      repeat for each item tName in "BBEdit,CotEditor,Sublime Text,Visual Studio Code,VSCodium,Pulsar,Nova,TextMate,Zed,MacVim,CodeEdit,TextEdit"
         repeat for each line tFolder in "/Applications/" & return & specialFolderPath("home") & "/Applications/" & return & "/System/Applications/"
            if there is a folder (tFolder & tName & ".app") then
               put tFolder & tName & ".app/|" & tName & return after tFound
               exit repeat
            end if
         end repeat
      end repeat
   end if
   return tFound
end psPrograms

-- The items of its menu: none chosen yet, the editors found, and the one
-- that was chosen when it is not among them
private function psProgramItems
   local tItems, tNow, tName
   put psPrograms() into tItems
   put the cExternalEditorCommand of stack "revPreferences" into tNow
   put the cExternalScriptEditorName of stack "revPreferences" into tName
   if tNow is not empty and (tNow & "|") is not in tItems then
      if tName is empty then
         put psProgramName(tNow) into tName
      end if
      put tNow & "|" & tName & return after tItems
   end if
   if tNow is empty then
      put "|None chosen" & return before tItems
   end if
   delete the last char of tItems
   return tItems
end psProgramItems

-- The command for a program: what the file dialog gives, or the command
private function psProgramCommand pPath
   if pPath ends with slash then
      delete the last char of pPath
   end if
   if psOn("mac") then
      return pPath & slash
   end if
   if space is in pPath then
      return "'" & pPath & "'"
   end if
   return pPath
end psProgramCommand

private function psProgramName pCommand
   replace "'" with empty in pCommand
   if pCommand ends with slash then
      delete the last char of pCommand
   end if
   set the itemDelimiter to slash
   put the last item of pCommand into pCommand
   if pCommand ends with ".app" then
      delete char -4 to -1 of pCommand
   end if
   return pCommand
end psProgramName

################################################################################
#
# The buttons
#

-- What the button of a row does, or the one below the sections. Returns
-- words that the row says then, if any.
function psDo pKey
   local tPath, tYes
   switch pKey
      case "clearHistory"
         if not psAsk("Forget what was typed in the Message Box?", "It cannot be brought back.", "Forget", "message-square-text") then
            return empty
         end if
         psForgetMessages
         return "Nothing is left of it."
      case "updatesNow"
         oxtBeyondCheckForUpdates true
         break
      case "updatesNotes"
         oxtIDEShowReleaseNotes
         break
      case "settingsFolder"
         put the effective filename of stack "revPreferences" into tPath
         show tPath in finder
         if the result is not empty then
            return the result
         end if
         break
      case "resetAll"
         if psAsk("Reset all preferences?", \
               "Every setting goes back to what it was in a new IDE. It also forgets the recent stacks and the places of its windows. This cannot be undone.", \
               "Reset", "undo-2") then
            psReset
            return "done"
         end if
   end switch
   return empty
end psDo

-- Asks, in the look of the IDE where that can be
private function psAsk pQuestion, pText, pButton, pIcon
   local tSpec, tChoice
   put "Preferences" into tSpec["title"]
   put pQuestion into tSpec["heading"]
   put pText into tSpec["text"]
   put "Cancel" & return & pButton into tSpec["buttons"]
   put "Cancel" into tSpec["cancel"]
   put pIcon into tSpec["icon"]
   put "warn" into tSpec["tone"]
   if oxtIDEKitDialog(tSpec, tChoice) then
      return tChoice is pButton
   end if
   answer question pQuestion & return & return & pText with "Cancel" or pButton titled "Preferences"
   return it is pButton
end psAsk

command psForgetMessages
   local tName
   repeat for each item tName in "cRevSingleLineHistory,cRevMultipleLineHistory,IDESingleLineMessageHistory,IDEMultipleLinesMessageHistory"
      oxtIDESetPreference tName, empty
   end repeat
end psForgetMessages

-- Every setting as it was to begin with, and what else the IDE keeps.
-- Nobody is asked (psDo does).
command psReset
   local tKeys, tKey, tPref, tWas, tNow, tBuild, tValue
   global gREVLastPaletteTopLeft
   if sPs is empty then
      psDescribe
   end if
   put the keys of sPs["row"] into tKeys
   sort lines of tKeys
   repeat for each line tKey in tKeys
      put sPs["row"][tKey]["pref"] into tPref
      if tPref is not empty then
         put oxtIDEGetPreference(tPref) into tWas[tKey]
      end if
   end repeat
   put the cBuildNumber of stack "revPreferences" into tBuild
   if psValue("layoutGuides") is true then
      oxtIDEToggle "Layout Guides"
   end if
   lock screen
   dispatch "oxtInternal__ResetPreferences" to stack "home"
   set the cLanguageNames of card 1 of stack "revPreferences" to false
   set the cBuildNumber of stack "revPreferences" to tBuild
   -- (the ones the start of the IDE fills in when they are empty)
   repeat for each line tKey in tKeys
      put sPs["row"][tKey]["pref"] into tPref
      if sPs["row"][tKey]["kind"] is not "switch" or tPref is among the items of ",pb_sections" or tPref begins with "cScriptEditor," then
         next repeat
      end if
      if the tPref of stack "revPreferences" is empty then
         put sPs["row"][tKey]["default"] is true into tValue
         if sPs["row"][tKey]["not"] is true then
            put not tValue into tValue
         end if
         set the tPref of stack "revPreferences" to tValue
      end if
   end repeat
   oxtIDESetPreference "cScriptEditor,editor,fontsize", psDefault("editorSize")
   oxtIDESetPreference "revTools_show", "paintcontrols,graphictoolscontrols,classic,graphictools,runedit,graphic,paint"
   oxtIDESetPreference "revTools_columns", 2
   oxtIDESetPreference "cStartPageShow", false
   oxtIDEUpdatePBPreferences
   -- everyone who has one of them hears that it has changed
   repeat for each line tKey in tKeys
      put sPs["row"][tKey]["pref"] into tPref
      if tPref is empty then
         next repeat
      end if
      put oxtIDEGetPreference(tPref) into tNow
      if tNow is not tWas[tKey] then
         ideMessageSend "idePreferenceChanged:" & tPref, tNow
      end if
      psApply tKey
   end repeat
   set the httpProxy to empty
   put empty into gREVLastPaletteTopLeft
   psTell "revVariableWatcher", "revUpdatePalette"
   if there is a stack "revTools" then
      set the topLeft of stack "revTools" to 13,125
   end if
   oxtVerboseDebug false
   send "oxtSEReloadPreferences" to oxtScriptEditorMain()
   psUpdateEditors
   unlock screen
   oxtInternal__SavePreferences
end psReset

################################################################################
#
# Describing them
#

private command psSection pKey, pLabel, pIcon, pText
   put pKey into sPsSection
   if sPs["sections"] is not empty then
      put return after sPs["sections"]
   end if
   put pKey after sPs["sections"]
   put pLabel into sPs["section"][pKey]["label"]
   put pIcon into sPs["section"][pKey]["icon"]
   put pText into sPs["section"][pKey]["text"]
end psSection

private command psCard pKey, pTitle, pText
   put pKey into sPsCard
   if sPs["section"][sPsSection]["cards"] is not empty then
      put return after sPs["section"][sPsSection]["cards"]
   end if
   put pKey after sPs["section"][sPsSection]["cards"]
   put pTitle into sPs["card"][pKey]["title"]
   put pText into sPs["card"][pKey]["text"]
end psCard

-- A row of the card that is described now. pAlso is other words the search
-- finds it by, most of them from the classic window.
private command psRow pKey, pKind, pPref, pDefault, pLabel, pHelp, pAlso
   if sPs["card"][sPsCard]["rows"] is not empty then
      put return after sPs["card"][sPsCard]["rows"]
   end if
   put pKey after sPs["card"][sPsCard]["rows"]
   put pKind into sPs["row"][pKey]["kind"]
   put pPref into sPs["row"][pKey]["pref"]
   put pDefault into sPs["row"][pKey]["default"]
   put pLabel into sPs["row"][pKey]["label"]
   put pHelp into sPs["row"][pKey]["help"]
   put pAlso && pPref into sPs["row"][pKey]["also"]
end psRow

-- More about the row pKey: its "needs", "unit", "min" and so on
private command psMore pKey, pWhat, pValue
   put pValue into sPs["row"][pKey][pWhat]
end psMore

private command psRange pKey, pLeast, pMost, pUnit
   put pLeast into sPs["row"][pKey]["min"]
   put pMost into sPs["row"][pKey]["max"]
   put pUnit into sPs["row"][pKey]["unit"]
end psRange

-- The items of a menu: "value|words;value|words"
private command psItems pKey, pItems
   replace ";" with return in pItems
   put pItems into sPs["row"][pKey]["items"]
end psItems

private command psDescribe
   put empty into sPs
   put "Preferences" into sPs["title"]
   put "How the IDE works for you" into sPs["text"]
   put "settings" into sPs["icon"]
   put "Search all settings" into sPs["hint"]
   psGeneral
   psFiles
   psAppearance
   psEditor
   psNewObjects
   psProfiles
   psBrowsers
   psDictionary
   psMobile
   psCompatibility
   psUpdates
   psTrouble
   put "resetAll" into sPs["foot"]
   put "Reset All" & numToCodepoint(8230) into sPs["row"]["resetAll"]["button"]
   put "rotate-ccw" into sPs["row"]["resetAll"]["icon"]
   put "Every setting as it was in a new IDE" into sPs["row"]["resetAll"]["help"]
end psDescribe

private command psGeneral
   local tKeys, tMenuKeys
   if the platform is "MacOS" then
      put "Command-Option" into tKeys
      put "Command and Shift" into tMenuKeys
   else
      put "Control-Alt" into tKeys
      put "Control and Shift" into tMenuKeys
   end if
   psSection "general", "General", "settings", "Lists of stacks, keys and mouse, and the programs the IDE works with"

   psCard "general_lists", "Stacks and messages"
   psRow "showStacks", "switch", "cShowRevolutionStacks", false, "Show the IDE's own stacks in lists", \
         "The Project Browser, Find and Replace and the Message Watcher then list the stacks the IDE is made of too.", \
         "UI elements appear in lists of stacks revolution"
   psRow "languageNames", "menu", "cLanguageNames", false, "Names in the Property Inspector", \
         "A description of each property, or its name as a script has it.", "property labels language names descriptions"
   psItems "languageNames", "false|Descriptions;true|Names of properties"
   psRow "askSuppress", "switch", "cPromptToggleMsgSuppress", true, "Ask before suppressing messages", \
         "Development > Suppress Messages stops what makes the IDE itself work, so it asks first.", "prompt confirmation"

   psCard "general_keys", "Keys and mouse"
   psRow "navigationArrows", "switch", "cNavigationArrows", false, "Arrow keys go from card to card", \
         "The left and right arrows go to the previous and the next card of the stack in front.", "navigate navigationArrows"
   psRow "scriptShortcut", "switch", "cREVScriptShortcut", true, tKeys & "-click opens a script", \
         "Hold the keys and click an object to edit its script.", "edit shortcut Command Option Control Alt"
   psRow "scriptShortcutUI", "switch", "cREVUIScriptShortcut", false, "The same in the IDE's own windows", \
         "For looking at how the IDE is made.", "edit script shortcut UI windows"
   psMore "scriptShortcutUI", "needs", "scriptShortcut"
   psRow "contextMenus", "switch", "cRevPopups", false, "Context menus in the IDE's own windows", \
         "Hold" && tMenuKeys && "and right-click for the menu that your own objects have.", "contextual popup right click"
   psRow "middleButton", "switch", "cMiddleBtnToggle", true, "The middle mouse button changes tools", \
         "A click of the wheel goes from the Browse tool to the Pointer tool, and back.", "toggle mouse wheel"

   psCard "general_start", "When the IDE starts"
   if psOn("web") then
      psRow "homeAtStart", "switch", "cWebHomeAtStartup", true, "Open Home", "The window with your projects and the lessons.", "startup start center"
   else
      psRow "homeAtStart", "switch", "cHomeAtStartup", false, "Open Home", "The window with your projects and the lessons.", "startup start center"
   end if
   psRow "browserAtStart", "switch", "pb_openAtStartup", false, "Open the Project Browser", empty, "startup"
   psRow "tidyUp", "switch", "cTidyUpStacks", true, "Close what only the start needed", \
         "Stacks of the IDE that are not used any more when it is ready are taken out of memory.", "tidy up stacks no longer in use startup"

   if not psOn("web") then
      psCard "general_programs", "Other programs"
      psRow "imageEditor", "path", "cEditorPath", empty, "Image editor", \
            "The program that Launch Editor in the Property Inspector opens an image in.", "external application"
      psMore "imageEditor", "ask", "file"
      psMore "imageEditor", "prompt", "Choose an image editor"
      psMore "imageEditor", "hint", "None chosen"
      psMore "imageEditor", "none", "none"
      psRow "httpProxy", "text", "cHttpProxy", empty, "HTTP proxy", \
            "Where requests to the web go through. Leave it empty to send them directly.", "network internet"
      psMore "httpProxy", "hint", "host:port"
   end if
   if psOn("windows") then
      psRow "crashReport", "menu", "cCrashReportStyle", "Small", "Report after a crash", \
            "What is written down when the IDE stops by itself, for someone who looks for the fault.", "crash reporting minidump"
      psItems "crashReport", "None|None;Small|Small;Medium|Medium"
   end if

   psCard "general_messagebox", "Message Box"
   psRow "clearHistory", "button", empty, empty, "What was typed in the Message Box", \
         "It comes back with the arrow keys, also in the IDE's next session.", "history clear messages"
   psMore "clearHistory", "button", "Clear" & numToCodepoint(8230)
   psMore "clearHistory", "icon", "eraser"
end psGeneral

private command psFiles
   psSection "files", "Files & Memory", "hard-drive", "Making, opening, saving and closing stacks"

   psCard "files_new", "New stacks"
   psRow "presetSizes", "switch", "cShowPresetSizes", psPresetSizesAtFirst(), "Offer sizes for a new stack", \
         "File > New Stack has a list of screen sizes.", "preset new stack sizes"
   psRow "destroyStack", "switch", "cDestroyStack", false, "New stacks leave memory when they are closed", \
         "Their destroyStack is on: a stack that is closed is read from its file the next time.", "destroyStack remove"
   psRow "askName", "switch", "cAskForNewStackRename", false, "Ask for a new stack's name", empty, "prompt rename"
   psRow "nameDate", "switch", "cRenameWithDateStamp", false, "Put the date into the name it proposes", empty, "date stamp rename"
   psMore "nameDate", "needs", "askName"
   psRow "nameRandom", "switch", "cRenameWithRandChars", false, "Put random letters into the name it proposes", empty, "random chars rename"
   psMore "nameRandom", "needs", "askName"

   psCard "files_open", "Opening"
   psRow "caution", "switch", "cDontUseCaution", true, "Warn before a stack opens", \
         "Its scripts run at once. The warning lets you look into the file first.", "caution security safety prompt"
   psMore "caution", "not", true
   psRow "numRecent", "number", "cNumRecent", 30, "Recent stacks to remember", empty, "recent files store"
   psRange "numRecent", 0, 500
   psRow "recentSort", "menu", "cRecentSort", "modification date", "Order of recent stacks", empty, "recent files sort alphabetically last opened"
   psItems "recentSort", "modification date|Last opened first;alphabetically|By name"
   psRow "recentGallery", "switch", "cRecentstacksAsGallery", false, "Recent stacks as pictures", \
         "File > Open Recent Stack has Browse Recent Files, a window with a picture of each.", "gallery thumbnail view"

   psCard "files_save", "Saving"
   psRow "extension", "switch", "cREVExtension", true, "Add .oxtstack to a file's name", empty, "extension saving"
   psRow "keepVersion", "switch", "cPreserveStackVersion", false, "Keep an old stack's format", \
         "A stack saved for an older version is saved for that version again.", "preserve stack file version legacy"
   if psOn("mac") then
      psRow "keepCreator", "switch", "cPreserveStackCreator", false, "Keep a stack's creator type", empty, "preserve stack creator"
      psRow "macIcon", "switch", "cMacCustomStackIcon", false, "Save a stack's icon with its file", \
            "Takes Apple's developer tools (xcode-select --install).", "custom icons developer tools"
   end if
   psRow "absoluteImages", "switch", "cImageFileRelative", false, "Full paths for image files", \
         "For images that stay in files of their own. Off, the path begins at the stack's folder, and the two can be moved together.", \
         "absolute file paths relative reference"
   psMore "absoluteImages", "not", true

   psCard "files_close", "Closing"
   psRow "askDestroy", "menu", "cASKDestroy", "don't remove", "When the last window of a file closes", \
         "For stacks whose destroyStack is off.", "destroyStack false close the file remove memory"
   psItems "askDestroy", "don't remove|Keep it in memory;remove|Remove it from memory;ask|Ask"
   psRow "closeNoWarn", "switch", "cCloseNoWarn", false, "Close and Remove from Memory without asking", empty, "warning remove stacks"

   if not psOn("web") then
      psCard "files_folder", "Your additions"
      psRow "userFolder", "path", "cCustomizationPath", empty, "Folder for your additions", \
            "Your extensions, plugins, externals and resources.", "user customization path"
      psMore "userFolder", "ask", "folder"
      psMore "userFolder", "prompt", "Choose the folder for your additions (extensions, externals, plugins and more)"
      psMore "userFolder", "restart", true
   end if
end psFiles

private command psAppearance
   local tColors
   put kToolColors into tColors
   psSection "appearance", "Appearance", "palette", "Colors, the menu bar and the palettes, and the tools on a card"

   psCard "appearance_look", "The IDE"
   if there is a stack "oxtIDEColorChooser" then
      psRow "accent", "own", "cIDELookAccent", "Default", "Color of the IDE", empty, "colour accent theme purple home learn"
   else
      psRow "accent", "menu", "cIDELookAccent", "Default", "Color of the IDE", \
            "Of Home, Learn and the other windows in this look.", "colour accent theme purple home learn"
      psItems "accent", psWordsItems(oxtIDELookAccents())
   end if
   if psOn("linux") then
      psRow "desktopLook", "switch", "cUseDesktopAppearance", false, "Light or dark as the desktop is", \
            "The IDE goes dark when the desktop is set to dark, and light again with it.", "follow GNOME color scheme system appearance"
   end if
   if psOn("mac") then
      psRow "macWindow", "switch", "cUseSystemWindowColor", false, "Stacks in the Mac's window color", \
            "Stacks with no background color of their own are light gray instead of white.", "system window colour"
   end if
   psRow "dialogText", "menu", "cDialogTextSize", "Default", "Text size of dialogs", "Of answer and ask.", "answer ask font"
   psItems "dialogText", psWordsItems(oxtIDEDialogTextSizes())
   psRow "toolTips", "number", "cREVToolTipDelay", 500, "Wait before a tool tip", empty, "tooltip delay"
   psRange "toolTips", 0, 60000, "ms"
   psRow "headerIcons", "menu", "revPaletteFrameSize", "small", "Icons at the top of palettes", empty, "header icons palettes size"
   psItems "headerIcons", "small|Small;medium|Medium;large|Large;largest|Largest"

   psCard "appearance_menubar", "Menu bar and Tools palette"
   psRow "menubarLook", "menu", "revMenubar_look", "modern", "Look of the toolbar", empty, "modern classic menu bar"
   psItems "menubarLook", "modern|Modern;classic|Classic"
   psRow "toolbarIcons", "switch", "cToolbarIcons", true, "Icons in the toolbar", empty, "menu bar"
   psRow "toolbarText", "switch", "cToolbarText", true, "Words in the toolbar", empty, "menu bar text"
   if not psOn("web") and not psOn("mac") then
      psRow "menubarWindow", "switch", "cMakeRevMenuBarStandard", false, "The menu bar in a window", \
            "With the title bar that other windows have.", "standard window decorations"
      psRow "menubarDrag", "switch", "cMakeRevMenuBarDraggable", false, "Drag the menu bar from its left edge", empty, "draggable move"
   else if psOn("mac") then
      psRow "menubarWindow", "switch", "cMakeRevMenuBarStandard", false, "The toolbar in a window", \
            "With the title bar that other windows have.", "standard window decorations menu bar"
      psRow "menubarDrag", "switch", "cMakeRevMenuBarDraggable", false, "Drag the toolbar from its left edge", empty, "draggable move menu bar"
   end if
   psRow "toolsLook", "menu", "revTools_look", "modern", "Look of the Tools palette", empty, "modern classic"
   psItems "toolsLook", "modern|Modern;classic|Classic"
   psRow "browseCursor", "menu", "cBrowseIconIsArrow", false, "Picture of the Browse tool", empty, "hand arrow cursor icon"
   psItems "browseCursor", "false|Hand;true|Arrow"
   psRow "toolColor", "color", "cToolSelectorColor", "255,140,0", "The chosen tool", empty, "tool buttons selector color"
   psItems "toolColor", tColors

   psCard "appearance_card", "On a card you edit"
   psRow "handleColor", "color", "cSelectionHandleColor", "Red", "Handles of the selected object", empty, "selection handles selectionHandleColor"
   psItems "handleColor", tColors
   psRow "grid", "switch", "cGrid", true, "Grid", "Objects move and change their size in steps.", "enabled snap"
   psRow "gridSize", "number", "cGridSize", 2, "Steps of the grid", empty, "spacing pixels gridSize"
   psRange "gridSize", 1, 999, "px"
   psRow "rulers", "menu", "cREVRulerMeasurement", "Pixels", "Units of the rulers", empty, "measurement centimeters inches pixels"
   psItems "rulers", "Pixels|Pixels;Centimeters|Centimeters;Inches|Inches"
   psRow "layoutGuides", "switch", "cLayoutGuides", false, "Layout guides", \
         "Lines that show where an object is level with others while you drag it.", "View startup"
   psRow "backdrop", "switch", "cBackDrop", false, "Backdrop behind your stacks", "Covers the rest of the screen.", "View"
   psRow "backdropColor", "color", "cBackDropColor", "Gray40", "Color of the backdrop", empty, "backdrop"
   psItems "backdropColor", "white|White;gray88|Light gray;gray50|Gray;gray40|Dark gray;black|Black;0,64,128|Blue;0,96,64|Green"

   psCard "appearance_inspector", "Property Inspector"
   psRow "inspectorLabel", "color", "cInspectorLabelColor", empty, "Color of the names", empty, "label sections text inspector"
   psItems "inspectorLabel", "|Default;" & tColors
   psRow "inspectorBold", "switch", "cInspectorLabelBold", false, "Names in bold", empty, "label inspector"
   psRow "inspectorSize", "menu", "cInspectorLabelSize", empty, "Size of the names", empty, "label text size inspector"
   psItems "inspectorSize", "|Default;9|9;10|10;11|11;12|12;13|13;14|14;15|15;16|16"
   psRow "inspectorBack", "color", "cInspectorBackgroundColor", empty, "Background", empty, "color inspector window"
   psItems "inspectorBack", "|Default;white|White;gray88|Light gray;gray50|Gray;gray40|Dark gray;black|Black"

   psCard "appearance_words", "Links"
   psRow "linkColor", "color", "cREVHelpHiliteColor", "255,212,0", "Color of links in the guides", \
         "While the pointer is on them, in the guides and the classic Dictionary.", "documentation hypertext help hilite"
   psItems "linkColor", tColors
end psAppearance

private command psEditor
   local tBack
   put "255,255,255|White;255,247,215|Custard yellow;225,202,202|Peach;225,250,205|Mint;198,198,198|Mushroom;42,42,55|Battleship;31,31,40|Cobalt;0,0,0|Black" into tBack
   psSection "editor", "Script Editor", "square-code", "Its text and colors, and what it does while you type"

   psCard "editor_sample", empty
   psRow "editorSample", "own", empty, empty, "Sample", empty, "preview"

   psCard "editor_text", "Text"
   psRow "editorFont", "menu", "cScriptEditor,editor,font", "Default", "Font", empty, "typeface"
   psItems "editorFont", psFontItems()
   psRow "editorSize", "menu", "cScriptEditor,editor,fontsize", 16, "Size", empty, "font size"
   psItems "editorSize", psWordsItems("8,9,10,11,12,13,14,15,16,17,18,20,22,24,28,32")
   psRow "editorPrint", "menu", "cScriptEditor,print,textsize", 7, "Size on paper", empty, "print font size"
   psItems "editorPrint", psWordsItems("5,6,7,8,9,10,11,12,14,16,18,20")

   psCard "editor_colors", "Colors"
   psRow "editorTheme", "menu", "cScriptEditor,colorization,scheme", "Follow System Appearance", "Theme", \
         "The colors of a script's words, and the background that goes with them.", "colorization scheme dark light"
   psItems "editorTheme", "Follow System Appearance|As the system: light or dark;Default|Light;Dark Mode|Dark;Revolution classic|Revolution classic;vibrant|Vibrant;oxt lite light|OXT Lite light;oxt lite dark|OXT Lite dark;Custom|Your own colors"
   psRow "editorBack", "color", "cScriptEditor,editor,backgroundcolor", empty, "Background", empty, "script editor background colour"
   psItems "editorBack", "|The theme's;" & tBack
   psRow "editorDebugBack", "color", "cScriptEditor,editor,debugBackgroundcolor", empty, "Background while debugging", empty, "debug background colour"
   psItems "editorDebugBack", "|The theme's;" & tBack
   psRow "editorColors", "own", empty, empty, "Your own colors", \
         "For the theme of that name. Click a word, then choose its color.", "custom script colours commands properties functions comments"

   psCard "editor_typing", "While you type"
   psRow "editorFormat", "switch", "cScriptEditor,editor,autoformat", true, "Indent lines by itself", empty, "auto format"
   psRow "editorIndent", "menu", "cScriptEditor,editor,tabdepth", 3, "Spaces for each step", empty, "indentation tab depth"
   psItems "editorIndent", psWordsItems("2,3,4,5,6,8")
   psRow "editorComment", "menu", "cScriptEditor,editor,commentchar", "--", "Sign for a comment", \
         "What the command Comment puts before a line.", "comment character scripts"
   psItems "editorComment", "--|--;#|#;//|//"
   psRow "editorFind", "switch", "cScriptEditor,editor,useInteractiveFind", false, "Find while you type", \
         "The editor's Find goes to the first place as you type the word.", "interactive find search"
   psRow "editorNumbers", "switch", "cScriptEditor,gutter,linenumbers", true, "Line numbers", empty, "gutter"
   psRow "editorScroll", "switch", "cScriptEditor,editor,hscrollbar", true, "Scrollbar for long lines", empty, "horizontal scroll"

   psCard "editor_compile", "When a script is compiled"
   psRow "editorStrict", "switch", "cScriptEditor,explicitVariables", false, "Every variable has to be declared", \
         "A script with a variable that no local or global names is not taken, which finds words that were typed wrong. Older scripts may not be taken either.", \
         "strict compilation mode explicitVariables checking"
   psRow "editorKeep", "switch", "cScriptEditor,preserveVariables", true, "Script locals keep what is in them", \
         "When a script is changed and compiled again.", "variable preservation preserveVariables"

   psCard "editor_windows", "The window"
   psRow "editorTabs", "menu", "cScriptEditor,usetabs", true, "A script opens in", empty, "use tabs new window"
   psItems "editorTabs", "true|A new tab;false|A new window"
   psRow "editorOrder", "menu", "cScriptEditor,editor,sorthandlerlist", "alphabetical", "Order of the handlers", empty, "handler list sort"
   psItems "editorOrder", "alphabetical|By name;Order-of-appearance|As in the script;By type|By type"
   psRow "editorGlobals", "switch", "cScriptEditor,variables,showglobals", false, "All globals while debugging", \
         "The list of variables then has every global there is.", "show globals variable watcher"
   psRow "editorHidePalettes", "switch", "cSEHidePalettes", false, "Hide the palettes", "While a script is edited.", "when editing scripts"
   psRow "editorHideMessage", "switch", "cSEHideMessageBox", false, "Hide the Message Box", "While a script is edited.", "when editing scripts"
   psRow "editorHideErrors", "switch", "cSEHideErrors", false, "Hide the errors", "While a script is edited.", "when editing scripts"

   -- (on Windows no other program has been found yet: there the card is for
   -- turning it off, where preferences that came from elsewhere have it on)
   if psOn("linux") or psOn("mac") or (psOn("windows") and psKept("cExternalScriptEditor") is true) then
      psCard "editor_other", "Another program"
      psRow "editorExternal", "switch", "cExternalScriptEditor", false, "Edit scripts in another program", \
            "A script opens there, and comes back when it is saved.", "external script editor"
      psRow "editorProgram", "menu", "cExternalScriptEditorName", empty, "Program", empty, "external script editor choose"
      psMore "editorProgram", "items", psProgramItems()
      psMore "editorProgram", "ask", "file"
      psMore "editorProgram", "prompt", "Choose the program to edit scripts with"
      psMore "editorProgram", "needs", "editorExternal"
   end if
end psEditor

private command psNewObjects
   psSection "objects", "New Objects", "scaling", "What the Object menu and the Tools palette make"

   psCard "objects_sizes", "Width and height", "In pixels"
   psSize "sizeButton", "cButtonWidth", "cButtonHeight", "82,23", "Button"
   psSize "sizeTab", "cTabButtonWidth", "cTabButtonHeight", "250,160", "Tab panel"
   psSize "sizeMenu", "cMenuWidth", "cMenuHeight", "102,22", "Menu button"
   psSize "sizeField", "cFieldWidth", "cFieldHeight", "250,56", "Field"
   psSize "sizeLabel", "cLabelFieldWidth", "cLabelFieldHeight", "100,21", "Label field"
   psSize "sizeGraphic", "cREVGraphicWidth", "cREVGraphicHeight", "120,120", "Graphic"
   psSize "sizeImage", "cREVImageWidth", "cREVImageHeight", "120,120", "Image"
   psSize "sizePlayer", "cREVPlayerWidth", "cREVPlayerHeight", "155,118", "Player"
   if the platform is "MacOS" then
      psSize "sizeScrollbar", "cScrollbarWidth", "cMacOSScrollbarHeight", "200,16", "Scrollbar"
      psRow "sizeProgress", "number", "cMacOSProgressScrollbarHeight", 14, "Height of a progress bar", empty, "scrollbar"
      psRange "sizeProgress", 1, 9999, "px"
   else
      psSize "sizeScrollbar", "cScrollbarWidth", "cScrollbarHeight", "200,16", "Scrollbar"
   end if

   psCard "objects_text", "Text and scripts"
   psRow "newStackText", "number", "cNewStackTextSize", 16, "Text size of a new stack", "Its objects have it too.", "font size"
   psRange "newStackText", 6, 144, "pt"
   psRow "prePopulate", "switch", "cPrePopulateScripts", false, "Begin with a script", \
         "An object made with the Tools palette has the first lines of its usual handler, such as on mouseUp.", \
         "add scripts to new objects tools palette"
end psNewObjects

private command psSize pKey, pPref, pPref2, pDefault, pLabel
   psRow pKey, "size", pPref, pDefault, pLabel, empty, "object sizes default width height" && pPref2
   put pPref2 into sPs["row"][pKey]["pref2"]
   psRange pKey, 1, 9999
end psSize

private command psProfiles
   psSection "profiles", "Property Profiles", "layers", "Several sets of properties for one object"
   psCard "profiles_all", empty
   psRow "profileName", "text", "cREVTemplateMasterName", "Master", "Name of the first profile", \
         "Letters, digits and underscores.", "master default profile name"
   psRow "profileCreate", "switch", "cREVAutoCreateProfiles", false, "Make a profile when its name is used", \
         "An object that is set to a profile it does not have gets one. A name that was typed wrong does this too.", "create profiles automatically"
   psRow "profileKeep", "switch", "cREVProfileReadOnly", true, "Save changes when the profile changes", \
         "Turn it off only while you look around: what you change in an object is then lost when it goes to another profile.", \
         "don't save settings switching read only"
   psMore "profileKeep", "not", true
end psProfiles

private command psBrowsers
   local tKind, tWhich, tItems, tPref, tLabel
   psSection "browsers", "Browsers", "list-tree", "The Project Browser and the App Browser"

   psCard "browsers_show", "Project Browser"
   psRow "pbIndicator", "menu", "pb_indicator", "icon", "An object's type", empty, "object type icon text"
   psItems "pbIndicator", "icon|As an icon;text|In words"
   psRow "pbTextSize", "menu", "pb_textSize", "default", "Text size", empty, "font"
   psItems "pbTextSize", "default|Default;8|8;10|10;12|12;14|14;18|18;24|24"
   psRow "pbStacks", "switch", "pb_sections", true, "Show stacks", empty, "sections"
   psRow "pbFront", "switch", "pb_sections", false, "Show front scripts", empty, "sections"
   psRow "pbBack", "switch", "pb_sections", false, "Show back scripts", empty, "sections"
   psRow "pbUsed", "switch", "pb_sections", false, "Show stacks in use", "Those that start using made a library.", "sections"
   psRow "pbStackSort", "menu", "pb_stackSort", "Name - Ascending", "Order of stacks", empty, "sort"
   psItems "pbStackSort", "Name - Ascending|By name;Name - Descending|By name, backwards"
   psRow "pbCardSort", "menu", "pb_cardSort", "Layer - Ascending", "Order of cards", empty, "sort"
   psItems "pbCardSort", "Layer - Ascending|As in the stack;Layer - Descending|As in the stack, backwards;Name - Ascending|By name;Name - Descending|By name, backwards"
   psRow "pbControlSort", "menu", "pb_controlSort", "Layer - Ascending", "Order of controls", empty, "sort"
   psItems "pbControlSort", "Layer - Ascending|By layer;Layer - Descending|By layer, backwards;Name - Ascending|By name;Name - Descending|By name, backwards"

   psCard "browsers_app", "App Browser", "The plugin of that name."
   psRow "abAudio", "switch", "cShowAudioclips", true, "Show audio clips", empty, "application browser"
   psRow "abVideo", "switch", "cShowVideoclips", true, "Show video clips", empty, "application browser"

   repeat for each item tWhich in "cABDoubleClick,cABCommandDoubleClick,cABOptionDoubleClick"
      switch tWhich
         case "cABDoubleClick"
            put "Double click in the App Browser" into tLabel
            break
         case "cABCommandDoubleClick"
            put "With Control held" into tLabel
            if the platform is "MacOS" then
               put "With Command held" into tLabel
            end if
            break
         default
            put "With Alt held" into tLabel
            if the platform is "MacOS" then
               put "With Option held" into tLabel
            end if
      end switch
      psCard "browsers_" & tWhich, tLabel
      repeat for each item tKind in "Stacks,Cards,Controls,AudioClips,VideoClips"
         put "ab_" & char 4 to -12 of tWhich & tKind into tPref
         put "Edit Script|Edits its script;Property Inspector|Opens the Property Inspector" into tItems
         switch tKind
            case "Stacks"
               put ";Toplevel|Opens it to edit" after tItems
               put "A stack" into tLabel
               break
            case "Cards"
               put ";Go|Goes to it" after tItems
               put "A card" into tLabel
               break
            case "Controls"
               put "A control" into tLabel
               break
            case "AudioClips"
               put ";Play|Plays it" after tItems
               put "An audio clip" into tLabel
               break
            default
               put ";Play|Plays it" after tItems
               put "A video clip" into tLabel
         end switch
         psRow tPref, "menu", tWhich & "[" & tKind & "]", psClickAtFirst(tWhich, tKind), tLabel, empty, "mouse action command option"
         psItems tPref, tItems
      end repeat
   end repeat
end psBrowsers

-- What the App Browser does with a double click when nobody has chosen (as
-- oxtInternal__ResetPreferences has it, for a new IDE)
private function psClickAtFirst pWhich, pKind
   if pWhich is "cABOptionDoubleClick" then
      return "Property Inspector"
   end if
   if pWhich is "cABCommandDoubleClick" then
      return "Edit Script"
   end if
   switch pKind
      case "Stacks"
         return "Toplevel"
      case "Cards"
         return "Go"
      case "Controls"
         return "Property Inspector"
   end switch
   return "Play"
end psClickAtFirst

private command psDictionary
   psSection "dictionary", "Dictionary", "book-open-text", "What Help > Dictionary opens"
   psCard "dictionary_all", empty
   psRow "dictionaryStack", "switch", "cDictionaryDisplayMethod", false, "The text dictionary", \
         "Opens in a stack, without a browser. What is in it is not made again each time the IDE starts, so that is quicker.", \
         "use dictionary stack instead of browser instance"
   psRow "dictionaryQuick", "switch", "cQuickDictionary", false, "The Quick Dictionary first", \
         "The small one, to look up one word.", "use quick dictionary as default"
   psMore "dictionaryQuick", "needs", "dictionaryStack"
end psDictionary

private command psMobile
   psSection "mobile", "Mobile Support", "smartphone", "What the IDE needs to build apps for phones and tablets"
   if psOn("web") then
      psCard "mobile_web", empty
      psRow "mobileWeb", "words", empty, empty, "Apps for phones", "They are built with the IDE on a computer.", "android ios"
      exit psMobile
   end if
   psCard "mobile_android", "Android"
   psRow "androidSdk", "path", "android.sdk", empty, "Android SDK", \
         "The folder Android Studio or its command line tools keep it in.", "development SDK root location"
   psMore "androidSdk", "ask", "folder"
   psMore "androidSdk", "prompt", "Choose the folder of your Android SDK"
   psMore "androidSdk", "hint", "None chosen"
   psRow "androidJdk", "path", "android.jdk", empty, "Java (JDK 17)", \
         "Found by itself where it is usually installed.", "jdk java path location"
   psMore "androidJdk", "ask", "folder"
   psMore "androidJdk", "prompt", "Choose the folder of your JDK"
   psMore "androidJdk", "hint", "None found"
   psMore "androidJdk", "none", "the one that is found by itself"
   psCard "mobile_ios", "iOS"
   psRow "iosNone", "words", empty, empty, "Apps for iPhone and iPad", \
         "OXT-Beyond does not build them. A stack that is set up for iOS builds for its other platforms.", "iOS SDK Xcode simulators"
end psMobile

private command psCompatibility
   psSection "compatibility", "Compatibility", "history", "For computers and stacks that need the IDE to be different"

   psCard "compatibility_tools", "Leave out"
   psRow "noBrowser", "switch", "cDisableBrowserWidget", false, "The Browser widget", empty, "disable"
   psMore "noBrowser", "restart", true
   psRow "noDataGrid", "switch", "cDisableDataGrid", false, "The Data Grid", "The IDE answers a little faster without it.", "disable data grids responsiveness"
   psMore "noDataGrid", "restart", true
   psRow "noPlayer", "switch", "cDisablePlayerTool", false, "The Player tool", "For computers that cannot play movies.", "disable video object"
   if psOn("linux") then
      psMore "noPlayer", "help", "For computers that cannot play movies. On Linux the Player needs GStreamer, or mplayer."
      psMore "noPlayer", "default", not psPlayerCanPlay()
   end if

   if not psOn("web") then
      psCard "compatibility_windows", "Windows of the IDE"
      if not psOn("windows") then
         psRow "desktopHide", "switch", "cDesktopClickToHide", false, "Hide the IDE behind another program", \
               "Its windows hide when you go to another program, and come back with it.", "desktop click automatically hide and show"
      end if
      psRow "raisePalettes", "switch", "CRaisePalettes", true, "Palettes come to the front together", \
            "Turn it off when palettes cover each other in the wrong order.", "palette window fix raisePalettes layer"
      psRow "raiseWindows", "switch", "CRaiseWindows", false, "All windows come to the front together", empty, "raise window fix raiseWindows layer"
      -- (cTweakMenuBarOffset says whether the two are used. The menu bar
      -- turns it on by itself at every start, so it has no switch here.)
      psRow "menubarAt", "size", "cTweakMenuBarL", "0,0", "Place of the menu bar", \
            "From the left and the top of the screen, in pixels. For a screen on which it opens where it cannot be reached.", \
            "offscreen offset reposition x y adjustment cTweakMenuBarT cTweakMenuBarOffset"
      psMore "menubarAt", "pref2", "cTweakMenuBarT"
      psRange "menubarAt", -20000, 20000
      psMore "menubarAt", "free", psOn("mac")
      psMore "menubarAt", "sign", ","
   end if
   if psOn("linux") then
      psRow "sharedMemory", "switch", "cScrnSharedMem", true, "Draw through shared memory", "Faster. Turn it off when windows are drawn wrong.", \
            "ScreenSharedMemory buffer performance"
   end if

   psCard "compatibility_hypercard", "Importing HyperCard stacks"
   psRow "hcScripts", "switch", "cHyperCardFixScripts", true, "Change scripts so that they compile", empty, "HyperTalk make compile"
   psRow "hcOrder", "switch", "cHyperCardMessageOrder", true, "Messages in HyperCard's order", "To the card before the background.", "message path"
   psRow "hcLook", "switch", "cHyperCardClassicLook", true, "HyperCard's look", "Buttons and fields drawn as they were.", "classic"
   psRow "hcFonts", "switch", "cHyperCardMacFonts", true, "Fonts like the Mac's", "For Chicago, Geneva, Monaco and others that this computer does not have.", "look-alikes"
   psRow "hcSummary", "switch", "cHyperCardImportSummary", true, "Say what was imported", empty, "show import summary"
end psCompatibility

private command psUpdates
   psSection "updates", "Updates", "rotate-cw", "New releases of OXT-Beyond"
   psCard "updates_check", empty
   psRow "updatesAuto", "switch", "cUseAutoUpdates", false, "Look for new releases by itself", \
         "The IDE asks the page with its releases, and says so when there is a newer one. It sends nothing else.", "automatically check automatic"
   psRow "updatesInterval", "menu", "cUseAutoUpdatesInterval", "Daily", "How often", empty, "interval automatic"
   psItems "updatesInterval", "Daily|Once a day;Weekly|Once a week;Monthly|Once a month"
   psMore "updatesInterval", "needs", "updatesAuto"
   psRow "updatesNow", "button", empty, empty, "Look now", empty, "check now last checked"
   psMore "updatesNow", "button", "Check Now"
   psMore "updatesNow", "icon", "rotate-cw"
   psRow "updatesLast", "words", empty, empty, "The last time it looked", empty, "last checked"
   psMore "updatesLast", "beside", true
   psCard "updates_this", "This copy"
   psRow "updatesVersion", "words", empty, empty, "Version", empty, "build number"
   psMore "updatesVersion", "beside", true
   psRow "updatesNotes", "button", empty, empty, "What is new in it", empty, "release notes changelog"
   psMore "updatesNotes", "button", "Release Notes"
   psMore "updatesNotes", "icon", "newspaper"
end psUpdates

private command psTrouble
   psSection "trouble", "Troubleshooting", "wrench", "When something is not as it should be"
   if not psOn("web") then
      psCard "trouble_messagebox", "Message Box", "When it hides behind other windows, or does not take what you type."
      psRow "messageBoxMode", "menu", "cMsgboxdontTouch", "default", "How it opens", empty, "systemWindow topLevel default method"
      psItems "messageBoxMode", "default|As usual;system|In front of all programs;toplevel|As a window of its own;both|As a window in front of all programs"
   end if
   psCard "trouble_file", "Where settings are kept"
   psRow "settingsFile", "words", empty, empty, "File", empty, "preferences are saved in path location"
   if not psOn("web") then
      psRow "settingsFolder", "button", empty, empty, "Its folder", empty, "preferences are saved in open show"
      psMore "settingsFolder", "button", "Open Folder"
      psMore "settingsFolder", "icon", "folder-open"
   end if
   psCard "trouble_values", "Everything that is kept", "Also what the IDE keeps for itself, such as the places of its windows."
   psRow "values", "own", empty, empty, "Names and values", empty, "debug properties custom search string"
end psTrouble

-- "a,b" as the items of a menu whose words are the values themselves
private function psWordsItems pWords
   local tItem, tItems
   repeat for each item tItem in pWords
      if tItems is not empty then
         put ";" after tItems
      end if
      put tItem & "|" & tItem after tItems
   end repeat
   return tItems
end psWordsItems

private function psFontItems
   local tFonts, tFont, tItems
   put the fontNames into tFonts
   sort lines of tFonts
   put "Default|Default" into tItems
   repeat for each line tFont in tFonts
      if tFont is not empty then
         put ";" & tFont & "|" & tFont after tItems
      end if
   end repeat
   return tItems
end psFontItems
