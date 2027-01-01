script "revMenuBar"
-- Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
-- (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
-- Seth Morrow (2026), Terry Little (2023), Tom Perry (2023-2026) and
-- Emily-Elizabeth Howard (2026); its Git history and CHANGELOG.md say what
-- changed.

--openxtalk lite, openxtalk.org, open source gpl3 license

local sMenuTarget, tPaletteList  --script locals
-- OXT-Beyond: the toolbar's modern look (mbRefreshLook)
local sMbAppearanceMsg, sMbAppearanceTries
-- OXT-Beyond: what Help > Dictionary Online opens (mbOpenOnlineDict)
constant kOnlineDictionaryURL = "https://sethmorrowsoftware.github.io/OpenXTalk-Beyond/dictionary/"

-- (older scripts call the handlers by names that begin with "rev")
alias "rev*" for "oxt*"

on preOpenStack
   if the cREVLaunching of stack "Home" is true then set the blendlevel of this stack to 99  --tp 24-1
   set the cantModify of me to false
   global gREVDontLoadMenus
   if gREVDontLoadMenus then
      put false into gREVDontLoadMenus
      exit preOpenStack
   end if
   
   subscribeMessages
   setDefaultText
   setMenuProperties
   generateMenu
   oxtMenubarBuildMenus
   updateMenubarPreference
   layoutMenu
   
   -----palette positioning
   oxtIDEPositionPalette the short name of me
   set the decorations of stack "revMenubar" to empty
   if the cMakeRevMenuBarDraggable of stack "revPreferences" is true then send "mbMakeDragHandle" to this stack in 1 millisecond
   set the topleft of cd btn "Dictionary" of card 1 of wd "revMenuBar" to the left of cd btn "errors" of cd 1 of wd "revMenuBar" + 80, the top of cd btn "errors" of cd 1 of wd "revMenuBar"
   send "mbCheckUbuntuWindowBug" to this stack  --tp 23-2, window juggling, only affects ubuntu
   send "mbAdjustWindowSize" to this stack  --tp 23-2, truncate size of revmenubar
   if the platform contains "mac" then set the top of wd "revMenuBar" to "22"  --tp 23-11, mac fix for placement
   if the platform contains "linux" or the platform contains "win" then
      set the top of wd "revMenuBar" to "0"
      set the left of  wd "revMenuBar" to "0"
   end if
   if the cTweakMenuBarOffset of stack "revPreferences" is true then
      if isNumber(the cTweakMenuBarT of stack "revPreferences") then
         set the top of wd "revMenuBar" to the cTweakMenuBarT of stack "revPreferences" --tp 23-11, override if odd menubar behavior
         set the left of wd "revMenuBar" to the cTweakMenuBarL of stack "revPreferences"
      end if
   end if
   -- OXT-Beyond: in the web IDE the menu bar spans the top of the page
   if oxtEnvironmentIsWeb() then send "oxtWebIDEFitMenubar" to this stack in 2 ticks
   -----end palette positioning
   
   send "mbApplyGridSetting" to this stack in 1 millisecond  --tp 23-12, set grid
   if the cTidyUpStacks of stack "revPreferences" is true then send "mbTidyUpStacks" to stack "revMenubar" in 1 tick  --tp 23-12, close unnecessary stacks
   send "mbWindowDecorations" to this stack in 1 tick  --tp 24-1, check if standard window, dg disabled
   if the cDisableDataGrid of stack "revPreferences" is true then send "mbConditionalDataGrid" to stack "revMenubar" in 1 tick
   set the tStoredWidgetsSubmenu of this stack to ""  --tp 24-4, clear custom wd props
   set the tStoredControlSubmenu of this stack to ""
   if the platform contains "linux" then set the style of stack "revMenubar" to "modeless"  --tp 24-11, linux no toplevel
   menubarFollowAppearance
   set the cantModify of me to true
   unlock screen
end preOpenStack

-- OXT-Beyond: the toolbar's colour on macOS, when it opens and again when
-- the desktop switches between light and dark (before, only when it
-- opened, so a switch left it in the other appearance's colour)
on menubarFollowAppearance
   -- OXT-Beyond: the modern look has colours of its own, light or dark
   -- (mbRefreshLook, below layoutMenu). The web IDE's toolbar has its own
   -- pictures, which are drawn for the dark appearance (mbDrawImages);
   -- revWebIDELibrary colours the rest of it
   if oxtEnvironmentIsWeb() then
      mbDrawImages
      exit menubarFollowAppearance
   end if
   if oxtMenubarIsModern() then
      mbDrawImages
      mbApplyColors
      exit menubarFollowAppearance
   end if
   -- (OXT-Beyond: on macOS the engine draws a stack with no colour of its
   -- own in the Mac's window colour, light or dark, since seth's choice
   -- 1A of 2026-10-31; before, 61,61,61 in the dark, which this set to
   -- match. Empty follows the engine, as every other palette does)
   if the platform contains "mac" then  --tp 26-4, ensure toolbar follows systemappearance 
      set the backgroundColor of me to ""
   end if
end menubarFollowAppearance

on ideSystemAppearanceChanged
   local tCantModify
   put the cantModify of me into tCantModify
   set the cantModify of me to false
   menubarFollowAppearance
   set the cantModify of me to tCantModify
   if the platform is "MacOS" and oxtMenubarIsModern() then
      if sMbAppearanceMsg is not empty then cancel sMbAppearanceMsg
      put 10 into sMbAppearanceTries
      send "mbRecheckAppearance" to me in 300 milliseconds
      put the result into sMbAppearanceMsg
   end if
end ideSystemAppearanceChanged

-- OXT-Beyond Experimental: another colour was chosen for the IDE
on ideLookColorChanged
   mbRefreshLook
end ideLookColorChanged

on closeStackRequest
   oxtIDEQuit
end closeStackRequest

on subscribeMessages
   oxtIDESubscribe "ideSelectedObjectChanged"
   oxtIDESubscribe "idePreferenceChanged:cToolbarIcons"
   oxtIDESubscribe "idePreferenceChanged:cToolbarText"
   oxtIDESubscribe "ideToolChanged"
   
   oxtIDESubscribe "ideToggleChanged:suppressMessages"
   oxtIDESubscribe "ideToggleChanged:suppressErrors"
   oxtIDESubscribe "ideToggleChanged:selectGrouped"
   
   oxtIDESubscribe "idePluginsChanged"
   oxtIDESubscribe "ideWindowsChanged"
   
   oxtIDESubscribe "ideTutorialProgressChanged"
   oxtIDESubscribe "ideActiveStacksChanged"
   oxtIDESubscribe "ideSystemAppearanceChanged"
   -- OXT-Beyond: View > Modern Toolbar
   oxtIDESubscribe "idePreferenceChanged:revMenubar_look"
   -- OXT-Beyond Experimental: View > IDE Color
   oxtIDESubscribe "ideLookColorChanged"
end subscribeMessages

local sTextMenuDisabledText, sTextMenuText, sPluginMenuText  --script locals
on setDefaultText
   setupTextMenu
end setDefaultText

private on setupDevelopmentMenu
   local tPlugins, tPluginMenuText
   put the keys of oxtIDEPlugins() into tPlugins
   sort tPlugins 
   repeat for each line tPlugin in tPlugins
      if tPluginMenuText is empty then
         put tab & tPlugin into tPluginMenuText
      else
         put return & tab & tPlugin after tPluginMenuText
      end if
   end repeat
   put tPluginMenuText into sPluginMenuText
end setupDevelopmentMenu

on setupTextMenu
   local tFreqFonts
   local tText
   put toggleMenuItem("Plain/;", false) & return after tText
   put toggleMenuItem("&Bold/B", false) & return after tText
   put toggleMenuItem("&Italic/I", false) & return after tText
   put toggleMenuItem("&Underline/U", false) & return after tText
   put toggleMenuItem("Strikeout", false) & return after tText
   put toggleMenuItem("Box", false) & return after tText
   put toggleMenuItem("3D Box", false) & return after tText
   put "-" & return after tText
   put toggleMenuItem("Link", false) & return after tText
   put "-" & return after tText
   put toggleMenuItem("Subscript", false) & return after tText
   put toggleMenuItem("Superscript", false) & return after tText
   put "-" & return after tText
   put "Font" & return after tText
   
   local tFontNames
   put the fontNames into tFontNames
   replace "/" with "\" in tFontNames
   ----tl 26-2, filter tFontNames
   filter lines of tFontNames without "(*"
   if the platform contains "win" then
      filter lines of tFontNames without "microsoft*"
      filter lines of tFontNames without "*mingli*"
      filter lines of tFontNames without "ms*"
      filter lines of tFontNames without "noto*"; put cr& "Noto Sans" after tFontNames
      filter lines of tFontNames without "segoe*"; put cr& "Segoe UI" after tFontNames
      filter lines of tFontNames without "*simsun*"
      filter lines of tFontNames without "yu*"
   end if
   ----
   sort lines of tFontNames
   
   -------tp 24-7, frequent fonts p1, see stack "revideLibrary" for p2
   put the cFreqFonts of this stack into tFreqFonts
   filter lines of tFreqFonts without empty
   if tFreqFonts is "" then
      put "Use Owner's Font" & return & "Rebuild Font Menu" & return & "-" & return before tFontNames
   else
      put tFreqFonts & return & "-" & return & "Use Owner's Font" & return & "Rebuild Font Menu" & return & "Clear Recent Fonts List" & return & "-" & return before tFontNames
   end if
   -----end frequent fonts p1
   
   repeat for each line tFontName in tFontNames
      if tFontName is "-" then
         put tab & tFontName & return after tText
      else
         put "!u" & tab & tFontName & return after tText
      end if
   end repeat
   put "Size" & return after tText
   
   local tFontSizes  --tp 23-12, added smaller and bigger options
   put format("Use Owner's Size\n-\n8\n9\n10\n12\n14\n18\n24\n36\n48\n-\nSmaller&/-\nBigger&/=\n-\nOther...") into tFontSizes
   repeat for each line l in tFontSizes
      if l is "-" then put tab & l & cr after tText
      else put "!u" & tab & l & cr after tText
   end repeat
   put "Color" & cr after tText
   
   local tColors
   put format("Use Owner's Color\n-\nBlack\nWhite\nRed\nGreen\nBlue\nYellow\nYellow Hilite\n-\nPen Color") into tColors
   repeat for each line tColor in tColors
      if tColor is "-" then
         put tab & tColor & return after tText
      else
         put "!u" & tab & tColor & return after tText
      end if
   end repeat
   --tp 24-11, shortcuts on align left & right
   put  "-" & return & "&Align" & return & "!u"  & tab & "Left&/^@L" & return & "!u" & tab & "Center&/^@C" & return & "!u" & tab & "Right&/^@R" after tText
   
   put tText into sTextMenuText  --cache text menu text in non-disabled state
   local tDisabledText
   repeat for each line tLine in tText
      if the platform is "MacOS" and tab is in tLine then
         replace tab with empty in tLine
         put tab & "(" & tLine & return after tDisabledText
      else
         put "(" & tLine & return after tDisabledText
      end if
   end repeat
   delete last char of tDisabledText
   put tDisabledText into sTextMenuDisabledText  --cache text menu text in disabled state
end setupTextMenu

private function oxtMenubarEscapeStackNameForMenu pName  --ok 10-2, escape special chars in stack names
   replace "!" with "\!" in pName
   replace "&" with "\&" in pName
   if the platform is "MacOS" then
      replace "/" with "\/" in pName
      replace "(" with "\(" in pName
   else
      replace "/" with "//" in pName
   end if
   return pName
end oxtMenubarEscapeStackNameForMenu

local sWindowMenuWindows  --script local
private on setupWindowMenu  --list of open windows: script editors, dictionary, resource center, user stacks
   local tWindows
   put oxtIDEWindowList() into tWindows
   if tWindows is empty then
      put empty into sWindowMenuWindows
      exit setupWindowMenu
   end if
   local tMenu, tMenuLine, tStackName  --pm 16-5, show user stacks by name
   repeat for each line tStack in tWindows
      if there is not a stack tStack then next repeat
      put the short name of tStack into tStackName
      if oxtIDEStackIsIDEWindow(tStackName) then put the title of tStack into tStackName
      put "!n" & oxtMenubarEscapeStackNameForMenu(tStackName) & "/|" & tStack into tMenuLine
      if tMenu is empty then put tMenuLine into tMenu
      else put return & tMenuLine after tMenu
   end repeat
   put "!c" into char 1 to 2 of line 1 of tMenu  --checkmark to topmost stack
   put tMenu into sWindowMenuWindows
end setupWindowMenu

constant kClearRecentFiles = "ClearTheRecentFileList"
function oxtMenuBarRecentFiles  --menu for recent files
   local tRecentFiles, tMenu
   if the cRecentstacksAsGallery of stack "revPreferences" is false then
      put oxtIDERecentStacks() into tRecentFiles  --recent file data
      repeat with x = 1 to the number of elements of tRecentFiles
         if tMenu is empty then
            put tab & oxtMenubarEscapeStackNameForMenu(tRecentFiles[x]["label"]) & "/|" & tRecentFiles[x]["filename"] into tMenu
         else
            put return & tab & oxtMenubarEscapeStackNameForMenu(tRecentFiles[x]["label"]) & "/|" & tRecentFiles[x]["filename"] after tMenu
         end if
      end repeat
      if tMenu is not empty then
         put return & tab & "-" after tMenu
         put return & tab & "Clear Recent Files" & "/|" & kClearRecentFiles after tMenu
      end if
   else
      -- we don't use a list, we are using a gallery
      put "" into tMenu
   end if
   return tMenu
end oxtMenuBarRecentFiles

on moveStack
   if not (the pendingmessages contains "mbRecordOffsets") then send "mbRecordOffsets" to this card in 400 milliseconds
   if the platform contains "mac" then
      if not (the pendingmessages contains "mbCheckMacUp") then send "mbCheckMacUp" to me in 1 tick
   end if
   --pass moveStack  --leave commented out
end moveStack

on mbCheckMacUp
   if the mouse is up then
      if the platform contains "mac" then send "oxtMenubarBuildMenus" to this stack in 20 milliseconds  --tp 25-9, speed update
      unIconifyStack
      -- OXT-Beyond: no more "set the bottomLeft of this stack to tOldBL"
      -- (and the rect put before it). tOldBL is set nowhere, so it reads as
      -- the text "tOldBL" and the set could only stop on an error, as
      -- unIconifyStack did before it: the end of every drag of the menu bar
      -- stopped on one or the other, and neither moved it (forum, bwmilby,
      -- rc.6.3)
   else
      if not (the pendingmessages contains "mbCheckMacUp") then send "mbCheckMacUp" to this stack in 200 milliseconds
   end if
end mbCheckMacUp

on setMenuProperties
   local tTitle, tScreenRect
   set the height of me to "47"
   set the resizable of me to false
   -- OXT-Beyond: product name (mbIDEGetBuildVersion below adds the version)
   put "OXT-Beyond" into tTitle
   set the title of me to tTitle
   put oxtIDEStackScreenRect(the short name of this stack, true) into tScreenRect
   if the platform is not "MacOS" then
      if item 3 of the screenRect is "800" then
         set the topLeft of me to item 1 to 2 of tScreenRect
      else  --screen rect > 800 x 600
         if oxtIDEGetPreference("cREVMenuBarTopLeft") is empty then
            set the loc of me to item 1 of oxtIDEStackScreenLoc(the short name of this stack), 54
         else set the topLeft of me to oxtIDEGetPreference("cREVMenuBarTopLeft")
      end if
   end if
   if the platform is "MacOS" then
      set the decorations of me to empty
      set the topLeft of me to item 1 to 2 of tScreenRect
   else set the decorations of me to "default"
   mbIDEGetBuildVersion
end setMenuProperties

on ideSelectedObjectChanged
   if the platform contains "mac" then send "oxtMenubarBuildMenus" to this stack in 1 millisecond --tp 25-9, speed update
   updateButtonState
end ideSelectedObjectChanged

on ideActiveStacksChanged
   updateButtonState
end ideActiveStacksChanged

on ideTutorialProgressChanged
   highlightObject empty
   layoutMenu
   oxtMenubarBuildMenus
end ideTutorialProgressChanged

on idePreferenceChanged pPreference
   switch pPreference
      case "cToolBarFontSize"
      case "cToolbarText"
      case "cToolbarIcons"
         lock screen
         show me
         updateMenubarPreference
         layoutMenu
         ideSetWindowBoundingRect
         unlock screen
         break
      case "revMenubar_look"
         -- OXT-Beyond: the same images, buttons and places, drawn again
         mbRefreshLook
         break
   end switch
end idePreferenceChanged

on ideToggleChanged pToggle
   switch pToggle
      case "suppressMessages"
      case "suppressErrors"
      case "selectGrouped"
         updateButtonState
         break
      default
         break
   end switch
end ideToggleChanged

on idePluginsChanged
   setupDevelopmentMenu
end idePluginsChanged

on generateMenu
   generateMenubarUI
   generateMenuGroup
   generateContextMenu
end generateMenu

constant kTutorialActionSize = "10"
on generateMenubarUI
   local tTextSize
   if there is a group "icons" of me then delete group "icons" of me
   if there is a group "toolbar" of me then delete group "toolbar" of me
   reset the templatebutton
   create group "icons"
   create group "toolbar"
   lock messages
   put the cToolBarFontSize of stack "revPreferences" into tTextSize
   if it is empty then
      set the cToolBarFontSize of stack "revPreferences" to "10"
      put "10" into tTextSize
   end if
   --setup default button
   set the textSize of the templatebutton to tTextSize
   set the showname of the templatebutton to true
   set the style of the templatebutton to "transparent"
   set the threed of the templatebutton to false
   set the borderwidth of the templatebutton to "0"
   set the blendlevel of the templatebutton to "0"
   set the margins of the templatebutton to "4,0,4,1"
   set the traversalOn of the templatebutton to false
   set the autoHilite of the templatebutton to false
   
   --setup default image
   set the resizequality of the templateimage to "best"
   
   --setup default field
   set the traversalon of the templatefield to false
   set the threed of the templatefield to false
   set the showborder of the templatefield to false
   set the showfocusborder of the templatefield to false
   set the opaque of the templatefield to false
   set the height of the templatefield to "21"
   set the locktext of the templatefield to true
   
   local tDividerCount
   put "1" into tDividerCount
   repeat for each item tItem in oxtMenubarItems()
      if tItem is "Divide" then
         local tName
         put tItem & tDividerCount into tName
         create image tName in group "toolbar" of me
         set the id of it to oxtIDENewIconID()
         set the filename of image tName of group "toolbar" of me to oxtMenubarButtonNameToIconPath(tItem)
         add 1 to tDividerCount
      else
         create invisible image tItem in group "icons" of me
         set the id of it to oxtIDENewIconID()
         set the filename of image tItem of me to oxtMenubarButtonNameToIconPath(tItem)
         local tFilename
         repeat for each item tStyle in "hilited,disabled,depressed,hilited-depressed"
            put oxtMenubarButtonNameToIconPath(tItem, tStyle) into tFilename
            if there is a file tFilename then
               create invisible image (tItem & "-" & tStyle) in group "icons" of me
               set the id of it to oxtIDENewIconID()
               set the filename of image (tItem & "-" & tStyle) of me to tFilename
               if tStyle is "hilited" then
                  set the cHighlightedIcon of the templatebutton to the id of image (tItem & "-" & tStyle) of group "icons" of me
               else if tStyle is "depressed" then
                  set the cDepressedIcon of the templatebutton to the id of image (tItem & "-" & tStyle) of group "icons" of me
               else if tStyle is "hilited-depressed" then
                  set the cHighlightedDepressedIcon of the templatebutton to the id of image (tItem & "-" & tStyle) of group "icons" of me
               else if tStyle is "disabled" then
                  set the disabledIcon of the templatebutton to the id of image (tItem & "-" & tStyle) of group "icons" of me
               end if
            else
               if tStyle is "hilited" then
                  set the cHighlightedIcon of the templatebutton to the cIcon of the templatebutton
               else if tStyle is "disabled" then
                  set the disabledIcon of the templatebutton to the cIcon of the templatebutton
               else if tStyle is "depressed" then
                  set the cDepressedIcon of the templatebutton to the cIcon of the templatebutton
               else if tStyle is "hilited-depressed" then
                  set the cHighlightedDepressedIcon of the templatebutton to the cDepressedIcon of the templatebutton
               end if
            end if
         end repeat
         
         create button tItem in group "toolbar" of me
         set the cIcon of it to the id of image tItem of group "icons" of me
         set the icon of it to the cIcon of it
         set the label of it to oxtIDELocalizeMenuItem(tItem)
      end if
   end repeat
   
   set the hilitedIcon of the templatebutton to "0"
   set the disabledIcon of the templatebutton to "0"
   generateTutorialGroup
   generateUpgradeGroup
   generateToolsBtn
   reset the templategraphic
   reset the templatebutton
   reset the templateimage
   reset the templatefield
   unlock messages
end generateMenubarUI

private command generateTutorialGroup
   if there is a group "tutorial" of me then delete group "tutorial" of me
   create group "tutorial"
   set the margins of it to "0"
   create group "progress" in group "tutorial" of me
   set the margins of it to "0"
   set the opaque of the templateGraphic to true
   set the style of the templateGraphic to "rectangle"
   set the lineSize of the templateGraphic to "0"
   create graphic "Trough" in group "progress" of group "tutorial" of me
   create graphic "Bar" in group "progress" of group "tutorial" of me
   set the backcolor of it to "white"
   create field "Label" in group "tutorial" of me
   set the margins of it to "4"
   set the textSize of it to "10"
   set the traversalOn of it to false
   create group "actions" in group "tutorial" of me
   set the margins of it to "0"
   create widget "stop" as "com.livecode.widget.svgpath" in group "actions" of group "tutorial" of me
   set the width of it to kTutorialActionSize
   set the height of it to kTutorialActionSize
   set the iconPresetName of it to "stop"
   set the traversalOn of it to false
   create widget "skip" as "com.livecode.widget.svgpath" in group "actions" of group "tutorial" of me
   set the width of it to kTutorialActionSize
   set the height of it to kTutorialActionSize
   set the iconPresetName of it to "forward"
   set the traversalOn of it to false
   hide group "tutorial" of me
end generateTutorialGroup

private command generateUpgradeGroup
   if there is a group "upgrade" of me then delete group "upgrade" of me
   create group "upgrade"
   set the margins of it to "0"
   create graphic "bg" in group "upgrade" of me
   set the opaque of it to true
   set the style of it to "roundRect"
   set the lineSize of it to "0"
   -- OXT-Beyond: the green it has had, which was the colour of LiveCode's
   -- Community Plus edition
   set the backcolor of it to "49,163,102"
   set the roundRadius of it to "8"
   create field "Label" in group "upgrade" of me
   set the margins of it to "4"
   set the traversalOn of it to false
   set the text of it to "OpenXTalk"
   set the textStyle["bold"] of it to true
   set the textColor of it to "white"
   hide group "upgrade" of me
end generateUpgradeGroup

on generateMenuGroup
   lock messages
   if there is a group "revMenuBar" of me then delete group "revMenuBar" of me
   set the traversalOn of the templatebutton to false
   set the style of the templatebutton to "menu"
   set the menumode of the templatebutton to "pulldown"
   set the height of the templatebutton to "22"
   set the showborder of the templatebutton to false  --enable pulldown to receive keyboard shortcuts
   local tButtonScript, tGroupScript, tLeft
   put "on menuPick pWhich; oxtMenubarMenuPick pWhich; end menuPick" into tButtonScript
   set the script of the templatebutton to tButtonScript
   -- OXT-Beyond: a mouseDown sent to the group itself builds the menus
   -- at once, as LiveCode's built them for every mouseDown. The engine
   -- sends one to the group before a menu bar accelerator (Cmd or Ctrl and
   -- a letter) and before macOS shows a menu of the menu bar, and picks
   -- the item or shows the menu as soon as it returns: built a millisecond
   -- later, the items were still as the last build left them. Cmd+C with a
   -- button or text selected since then found Copy disabled and did
   -- nothing, and the build that followed enabled it for the second press
   -- (CamelCaps, openxtalk.org p=26676). A click on one of the group's
   -- buttons (its target is the button) builds a millisecond later, as
   -- since OpenXTalk Lite 1.10
   put "on mouseDown" & return &¬
   "if the long id of the target is the long id of me then" & return &¬
   "oxtMenubarBuildMenus true" & return &¬
   "else" & return &¬
   "send " & QUOTE & "oxtMenubarBuildMenus" & QUOTE & " to this stack in 1 millisecond" & return &¬
   "end if" & return &¬
   "set the cursor to busy" & return &¬
   "pass mousedown" & return &¬
   "end mouseDown" & return &¬
   "on mouseEnter" & return &¬
   "if not (the platform contains " & QUOTE & "mac" & QUOTE & ") then" & return &¬
   "send " & QUOTE & "oxtMenubarBuildMenus" & QUOTE & " to this stack in 1 millisecond" & return &¬
   "end if" & return &¬
   "end mouseEnter" into tGroupScript  --tp 24-6, modify tGroupScript
   --
   create invisible group "revMenuBar"
   set the script of it to tGroupScript
   set the topleft of group "revMenuBar" of me to "0,0"
   set the lockloc of group "revMenuBar" of me to true
   --
   put 1 into tLeft
   repeat for each item tItem in oxtMenubarMenus()
      create button tItem in group "revMenuBar" of me
      set the width of it to the formattedwidth of it
      set the left of it to tLeft
      set the top of it to "1"
      add the formattedwidth of it to tLeft
      if tItem is "Text" then set the mnemonic of it to "3"  --enable alt+letter to open menu on linux & windows
      else set the mnemonic of it to "1"
   end repeat
   --
   if the platform is not "macos" then show group "revMenuBar" of me
   set the menubar of me to "revMenuBar"
   try 
      get getNSAppsWindowsMenu()
   end try
   --
   reset the templatebutton
   set the style of the templatebutton to "rectangle"
   set the height of the templatebutton to "2"
   set the threed of the templatebutton to true
   set the showborder of the templatebutton to true
   set the borderwidth of the templatebutton to "2"
   set the showname of the templatebutton to false
   if the platform is "Linux" then create button "Divider" in group "revMenuBar"
   else create invisible button "Divider" in group "revMenuBar"
   reset the templatebutton
   unlock messages
end generateMenuGroup

on generateContextMenu
   if there is a button "context" of me then delete button "context" of me
   set the style of the templatebutton to "menu"
   set the menumode of the templatebutton to "popup"
   set the visible of the templatebutton to false
   create button "context"
end generateContextMenu

-- OXT-Beyond: the Tools button's own script. mbRestoreButton puts back
-- the icon setButtonDepressed swapped in, and setting a button's icon to
-- another image turns its showIcon on (MCButton::DoSetIcon in the engine),
-- so with the toolbar's icons hidden (View > Toolbar Icons off) a click on
-- Tools drew its 26-pixel picture over its 14-pixel-high label, until the
-- icons were shown and hidden again. Opening the palette from the Tools
-- menu touched no button, so it did not happen there (forum, bwmilby,
-- beyond-experimental #144, Linux and macOS). The showIcon is kept, as
-- setButtonDepressed and updateButtonHilite keep it.
function oxtMenubarToolsButtonScript
   return "on mouseEnter" & return &¬
         "if the pRestoreIcon of me is empty then set the pRestoreIcon of me to the cIcon of me" & return &¬
         "end mouseEnter" & return &¬
         "on mouseleave" & return &¬
         "send " & QUOTE & "mbRestoreButton" & QUOTE & " to me" & return &¬
         "end mouseleave" & return &¬
         "on mbRestoreButton" & return &¬
         "local tShowIcon" & return &¬
         "put the showIcon of me into tShowIcon" & return &¬
         "set the cIcon of me to the pRestoreIcon of me" & return &¬
         "set the cHighlightedIcon of me to the pRestoreIcon of me" & return &¬
         "set the icon of me to the pRestoreIcon of me" & return &¬
         "set the showIcon of me to tShowIcon" & return &¬
         "set the textStyle of me to " & QUOTE & "plain" & QUOTE & return &¬
         "end mbRestoreButton" & return &¬
         "on mouseup" & return &¬
         "send " & QUOTE & "mbRestoreButton" & QUOTE & " to me" & return &¬
         "set the hilite of me to false" & return &¬
         "oxtIDETogglePalette " & QUOTE & "tools" & QUOTE & return &¬
         "end mouseup"
end oxtMenubarToolsButtonScript

private command generateToolsBtn
   if there is a btn "Tools" of this stack then
      set the script of btn "Tools" of this stack to oxtMenubarToolsButtonScript()
   end if
end generateToolsBtn
--
constant kPadding = "10"
constant kDividerWidth = "2"
constant kDividerHeight = "41"
constant kMenuBarHeight = "26"
constant kMenuBarTop = "3"
constant kUpgradeButtonMarginVertical = "8"
constant kUpgradeButtonMarginHorizontal = "15"

on layoutMenu
   lock screen
   lock messages
   local tDividerCount, tLeft, tTop, tTopLeft, tLastDivide
   put 1 into tDividerCount
   put kPadding into tLeft
   if the platform is "macos" then put kMenuBarTop into tTop
   else put kMenuBarTop + kMenuBarHeight into tTop 
   put the topleft of me into tTopLeft 
   repeat for each item tItem in oxtMenubarItems()
      if tItem is "Divide" then
         local tName
         put tItem & tDividerCount into tName
         set the rect of image tName of group "toolbar" of me to 0, 0, kDividerWidth, kDividerHeight
         set the topleft of image tName of group "toolbar" of me to tLeft + kPadding / 2 - kDividerWidth / 2, tTop
         add 1 to tDividerCount
         add kPadding to tLeft
         put the long id of image tName into tLastDivide
      else
         local tWidth, tHeight
         set the textStyle["bold"] of button tItem of group "toolbar" of me to false
         put oxtMenubarButtonFormattedWidth(tItem) into tWidth
         set the width of button tItem of group "toolbar" of me to tWidth
         set the topleft of button tItem of group "toolbar" of me to tLeft,tTop
         add tWidth to tLeft
      end if
   end repeat
   --
   local tTutorial, tLabelWidth
   put oxtIDETutorialInProgress() into tTutorial
   if tTutorial is not empty then
      hide group "upgrade" of me
      add kPadding/2 to tLeft
      show group "tutorial" of me
      show tLastDivide
      set the text of field "label" of group "tutorial" of me to tTutorial["lesson"]
      set the width of field "label" of group "tutorial" of me to "1000"
      set the height of field "label" of group "tutorial" of me to the formattedHeight of field "label" of group "tutorial" of me
      put the formattedwidth of field "label" of group "tutorial" of me into tLabelWidth
      set the width of field "label" of group "tutorial" of me to tLabelWidth
      set the topleft of field "label" of group "tutorial" of me to 0,0
      
      set the backcolor of graphic "Trough" of group "progress" of me to "white"
      set the backcolor of graphic "Bar" of group "progress" of me to "black"
      set the rect of graphic "Trough" of group "progress" of me to 0, 0, tLabelWidth, kPadding / 2
      set the rect of graphic "Bar" of group "progress" of me to 0, 0, oxtIDETutorialDonePercentage() * tLabelWidth / 100, kPadding / 2
      set the rect of group "progress" of me to the formattedRect of group "progress" of me
      set the loc of group "progress" of me to the loc of field "label" of me
      set the top of group "progress" of me to the bottom of field "label" of group "tutorial" of me + kPadding / 5
      
      set the topleft of widget "skip" of group "actions" of group "tutorial" of me to 0,0
      set the topleft of widget "stop" of group "actions" of group "tutorial" of me to kTutorialActionSize + kPadding / 2, 0
      set the rect of group "actions" of group "tutorial" of me to the formattedRect of group "actions" of group "tutorial" of me
      set the loc of group "actions" of group "tutorial" of me to the loc of field "label" of me
      set the top of group "actions" of group "tutorial" of me to the bottom of group "progress" of me + kPadding / 2
      
      set the rect of group "tutorial" of me to the formattedRect of group "tutorial" of me
      set the loc of group "tutorial" of me to the loc of group "toolbar" of me
      set the left of group "tutorial" of me to tLeft
      add the width of group "tutorial" of me + kPadding to tLeft
   else if ideShouldShowUpgradeOptions() then
      hide group "tutorial" of me
      add kPadding/2 to tLeft
      show group "upgrade" of me
      show tLastDivide
      put the height of me into tHeight
      local tMenuBarHeight = "0"
      if the platform is not "MacOS" then
         subtract kMenuBarHeight from tHeight
         put kMenuBarHeight into tMenuBarHeight
      end if
      set the topLeft of group "upgrade" of me to tLeft, tMenuBarHeight + (tHeight - the height of group "upgrade" of me) / 2
      add the width of group "upgrade" of me + kPadding to tLeft
   else
      hide tLastDivide
      hide group "tutorial" of me
      hide group "upgrade" of me
   end if
   --
   set the width of me to tLeft
   set the height of group "revMenuBar" of me to kMenuBarHeight
   set the width of group "revMenuBar" of me to the width of me
   set the topleft of group "revMenuBar" of me to 0,0
   set the rect of button "Divider" of group "revMenuBar" of me to 0, kMenuBarHeight - kDividerWidth, tLeft + kPadding, kMenuBarHeight
   set the topleft of me to tTopLeft
   unlock messages
   updateButtonState
   -- OXT-Beyond: in the web IDE the menu bar spans the top of the page
   if oxtEnvironmentIsWeb() then oxtWebIDEFitMenubar
   unlock screen
end layoutMenu

function oxtMenubarItems
   return "Inspector,Code,Tools,Message Box,Divide,Group,Edit Group,Select Grouped,Divide,Messages,Errors,Divide,Sample Stacks,Tutorials,Resources,Dictionary,Divide,Test,Divide"
end oxtMenubarItems

on updateMenubarPreference
   lock screen
   lock messages
   local tShowIcons, tShowText, tTopLeft, tButtonRef
   put oxtIDEGetPreference("cToolbarIcons") is not false into tShowIcons
   put oxtIDEGetPreference("cToolbarText") is not false into tShowText
   set the textSize of this stack to oxtIDEGetPreference("cToolBarFontSize")
   put the topleft of me into tTopLeft
   repeat for each line tButton in the childControlNames of group "toolbar" of me
      if tButton is "Divide" then next repeat
      if there is not a button tButton of group "toolbar" of me then next repeat
      put the long id of button tButton of group "toolbar" into tButtonRef
      if tShowIcons and tShowText then set the height of tButtonRef to "43"
      else if tShowIcons then set the height of tButtonRef to "26"
      else if tShowText then
         set the height of tButtonRef to "14"
      end if
      if tShowIcons then set the showIcon of tButtonRef to true
      else
         set the showIcon of tButtonRef to false
      end if
      if tShowText then set the showName of tButtonRef to true
      else set the showName of tButtonRef to false
   end repeat
   --
   if the platform is "macos" then
      if tShowIcons is false and tShowText is false then
         set the height of me to "0"
         hide me
      else if tShowIcons is false then
         set the height of me to "19"
      else if tShowText is false then
         set the height of me to "32"
      else
         set the height of me to "47"
      end if
   else
      show group "toolbar" of me
      if tShowIcons is false and tShowText is false then
         hide group "toolbar" of me
         set the height of me to "23"
      else if tShowIcons is false then
         set the height of me to "44"
      else if tShowText is false then
         set the height of me to "59"
      else
         set the height of me to "75"
      end if
   end if
   --
   set the width of field "label" of group "upgrade" of me to "1000"
   set the height of field "label" of group "upgrade" of me to the formattedHeight of field "label" of group "upgrade" of me
   local tLabelWidth
   put the formattedwidth of field "label" of group "upgrade" of me into tLabelWidth
   set the width of field "label" of group "upgrade" of me to tLabelWidth
   set the loc of field "label" of group "upgrade" of me to 0,0
   --
   if tShowIcons is false then
      set the visible of graphic "bg" of group "upgrade" of me to false
      set the textColor of field "label" of group "upgrade" of me to "black"
   else
      set the visible of graphic "bg" of group "upgrade" of me to true
      set the textColor of field "label" of group "upgrade" of me to "white"
      local tHeight, tRect
      put the height of me - kPadding into tHeight
      if the platform is not "MacOS" then subtract kMenuBarHeight from tHeight 
      put the rect of field "label" of group "upgrade" of me into tRect
      put item 1 of tRect - kUpgradeButtonMarginHorizontal, - tHeight div 2, \
            item 3 of tRect + kUpgradeButtonMarginHorizontal, tHeight div 2 into tRect
      set the rect of graphic "bg" of group "upgrade" of me to tRect
   end if
   set the rect of group "upgrade" of me to the formattedRect of group "upgrade" of me
   set the topleft of me to tTopLeft
   unlock messages
   unlock screen
end updateMenubarPreference

################################################################################
-- OXT-Beyond: the toolbar's modern look (View > Modern Toolbar, the
-- preference revMenubar_look; only "classic" gives the classic look).
-- It draws the toolbar's pictures as Lucide icons in the Tools palette's
-- colours, light or dark as the desktop is, and gives the toolbar's
-- background and labels those colours (not the menus: mbApplyColors). Nothing else changes: the buttons, their names,
-- labels, sizes and places, the menus and their shortcuts, the images in
-- group "icons" and their names and IDs are those the classic look makes
-- (generateMenubarUI makes both), and an icon that cannot be drawn keeps
-- its picture. The classic look sets none of these colours, as before. The
-- web IDE keeps its own flat pictures (images-web) and colours.
--
-- mbIconPaths carries 16 Lucide icons (lucide-static 0.469.0), the inside
-- of each icon's <svg>, under Lucide's licence:
--
-- ISC License
--
-- Copyright (c) for portions of Lucide are held by Cole Bemis 2013-2022 as
-- part of Feather (MIT). All other copyright (c) for Lucide are held by
-- Lucide Contributors 2022.
--
-- Permission to use, copy, modify, and/or distribute this software for any
-- purpose with or without fee is hereby granted, provided that the above
-- copyright notice and this permission notice appear in all copies.
--
-- THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES
-- WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF
-- MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR
-- ANY SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
-- WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN
-- ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF
-- OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.

constant kMbIconBox = 28
local sMbDark

function oxtMenubarIsModern
   if oxtEnvironmentIsWeb() then return false
   return oxtIDEGetPreference("revMenubar_look") is not "classic"
end oxtMenubarIsModern

-- Dark or light as the Tools palette decides it: the systemAppearance, or
-- on Linux (where it is always light) how dark the theme's window is
private command mbReadAppearance
   local tSum, tOld
   if the platform is "Linux" then
      put the backgroundColor of me into tOld
      set the backgroundColor of me to empty
      put the effective backgroundColor of me into tSum
      set the backgroundColor of me to tOld
      -- a colour name ("white" with no display, as with -ui) stays light,
      -- as the other palettes' checks do
      put false into sMbDark
      if item 1 of tSum is a number and item 3 of tSum is a number then
         put item 1 of tSum + item 2 of tSum + item 3 of tSum < 234 into sMbDark
      end if
   else
      put the systemAppearance is "dark" into sMbDark
   end if
end mbReadAppearance

-- The Tools palette's colours (its tmColor), light or dark
private function mbColor pName
   if sMbDark then
      switch pName
         case "bg"
            return "15,23,42"
         case "ink"
            return "226,232,240"
         case "icon"
            return "203,213,225"
         case "line"
            return "51,65,85"
         case "press"
            return mbLook("softPress", "30,41,59")
         case "hilite"
            return mbLook("soft", "46,16,101")
         case "hilitePress"
            return mbLook("softPress", "59,25,128")
         case "hiliteLine"
            return mbLook("softInk", "167,139,250")
      end switch
   else
      switch pName
         case "bg"
            return "241,245,249"
         case "ink"
            return "15,23,42"
         case "icon"
            return "71,85,105"
         case "line"
            return "203,213,225"
         case "press"
            return mbLook("softPress", "226,232,240")
         case "hilite"
            return mbLook("soft", "237,233,254")
         case "hilitePress"
            return mbLook("softPress", "221,214,254")
         case "hiliteLine"
            return mbLook("softInk", "124,58,237")
      end switch
   end if
   return "15,23,42"
end mbColor

-- OXT-Beyond Experimental: the purple of what is on and the grey behind
-- what is pressed, or what they are with another colour chosen for the IDE
-- (oxtIDEColors)
private function mbLook pUse, pPurple
   local tColor
   try
      put oxtIDELookColor(pUse, sMbDark is true, pPurple) into tColor
   catch tColor
      put empty into tColor
   end try
   if tColor is not a color then return pPurple
   return tColor
end mbLook

private function mbHex pColor
   return "#" & format("%02x%02x%02x", item 1 of pColor, item 2 of pColor, item 3 of pColor)
end mbHex

-- pColor a third of the way to the window's colour (a disabled icon)
private function mbFaded pColor
   local tBg, tOut, tN
   put mbColor("bg") into tBg
   repeat with tN = 1 to 3
      put round(item tN of pColor * 0.35 + item tN of tBg * 0.65) into item tN of tOut
   end repeat
   return tOut
end mbFaded

-- The inside of a 24 by 24 Lucide <svg> for a toolbar button (lucide-static
-- 0.469.0, the icons the web IDE's images-web are made of; README.md there)
private function mbIconPaths pItem, pHilited
   switch pItem
      case "Inspector"
         -- sliders-horizontal
         return "<line x1='21' x2='14' y1='4' y2='4'/><line x1='10' x2='3' y1='4' y2='4'/>" & \
               "<line x1='21' x2='12' y1='12' y2='12'/><line x1='8' x2='3' y1='12' y2='12'/>" & \
               "<line x1='21' x2='16' y1='20' y2='20'/><line x1='12' x2='3' y1='20' y2='20'/>" & \
               "<line x1='14' x2='14' y1='2' y2='6'/><line x1='8' x2='8' y1='10' y2='14'/>" & \
               "<line x1='16' x2='16' y1='18' y2='22'/>"
      case "Code"
         -- code-xml
         return "<path d='m18 16 4-4-4-4'/><path d='m6 8-4 4 4 4'/><path d='m14.5 4-5 16'/>"
      case "Tools"
         -- pencil-ruler
         return "<path d='M13 7 8.7 2.7a2.41 2.41 0 0 0-3.4 0L2.7 5.3a2.41 2.41 0 0 0 0 3.4L7 13'/>" & \
               "<path d='m8 6 2-2'/><path d='m18 16 2-2'/>" & \
               "<path d='m17 11 4.3 4.3c.94.94.94 2.46 0 3.4l-2.6 2.6c-.94.94-2.46.94-3.4 0L11 17'/>" & \
               "<path d='M21.174 6.812a1 1 0 0 0-3.986-3.987L3.842 16.174a2 2 0 0 0-.5.83l-1.321 4.352a.5.5 0 0 0 " & \
               ".623.622l4.353-1.32a2 2 0 0 0 .83-.497z'/><path d='m15 5 4 4'/>"
      case "Message Box"
         -- square-terminal
         return "<path d='m7 11 2-2-2-2'/><path d='M11 13h4'/><rect width='18' height='18' x='3' y='3' rx='2' ry='2'/>"
      case "Group"
         if pHilited then
            -- ungroup (the button says Ungroup)
            return "<rect width='8' height='6' x='5' y='4' rx='1'/><rect width='8' height='6' x='11' y='14' rx='1'/>"
         end if
         -- group
         return "<path d='M3 7V5c0-1.1.9-2 2-2h2'/><path d='M17 3h2c1.1 0 2 .9 2 2v2'/>" & \
               "<path d='M21 17v2c0 1.1-.9 2-2 2h-2'/><path d='M7 21H5c-1.1 0-2-.9-2-2v-2'/>" & \
               "<rect width='7' height='5' x='7' y='7' rx='1'/><rect width='7' height='5' x='10' y='12' rx='1'/>"
      case "Edit Group"
         -- square-pen
         return "<path d='M12 3H5a2 2 0 0 0-2 2v14a2 2 0 0 0 2 2h14a2 2 0 0 0 2-2v-7'/>" & \
               "<path d='M18.375 2.625a1 1 0 0 1 3 3l-9.013 9.014a2 2 0 0 1-.853.505l-2.873.84a.5.5 0 0 1-.62-.62l" & \
               ".84-2.873a2 2 0 0 1 .506-.852z'/>"
      case "Select Grouped"
         -- square-mouse-pointer
         return "<path d='M12.034 12.681a.498.498 0 0 1 .647-.647l9 3.5a.5.5 0 0 1-.033.943l-3.444 1.068a1 1 0 0 0" & \
               "-.66.66l-1.067 3.443a.5.5 0 0 1-.943.033z'/><path d='M21 11V5a2 2 0 0 0-2-2H5a2 2 0 0 0-2 2v14a2 2 0 0 " & \
               "0 2 2h6'/>"
      case "Messages"
         if pHilited then
            -- message-square-off (messages are suppressed)
            return "<path d='M21 15V5a2 2 0 0 0-2-2H9'/><path d='m2 2 20 20'/>" & \
                  "<path d='M3.6 3.6c-.4.3-.6.8-.6 1.4v16l4-4h10'/>"
         end if
         -- message-square
         return "<path d='M21 15a2 2 0 0 1-2 2H7l-4 4V5a2 2 0 0 1 2-2h14a2 2 0 0 1 2 2z'/>"
      case "Errors"
         -- triangle-alert
         return "<path d='m21.73 18-8-14a2 2 0 0 0-3.48 0l-8 14A2 2 0 0 0 4 21h16a2 2 0 0 0 1.73-3'/>" & \
               "<path d='M12 9v4'/><path d='M12 17h.01'/>"
      case "Sample Stacks"
         -- layers
         return "<path d='M12.83 2.18a2 2 0 0 0-1.66 0L2.6 6.08a1 1 0 0 0 0 1.83l8.58 3.91a2 2 0 0 0 1.66 0l8.58" & \
               "-3.9a1 1 0 0 0 0-1.83z'/><path d='M2 12a1 1 0 0 0 .58.91l8.6 3.91a2 2 0 0 0 1.65 0l8.58-3.9A1 1 0 0 0 " & \
               "22 12'/><path d='M2 17a1 1 0 0 0 .58.91l8.6 3.91a2 2 0 0 0 1.65 0l8.58-3.9A1 1 0 0 0 22 17'/>"
      case "Tutorials"
         -- graduation-cap
         return "<path d='M21.42 10.922a1 1 0 0 0-.019-1.838L12.83 5.18a2 2 0 0 0-1.66 0L2.6 9.08a1 1 0 0 0 0 " & \
               "1.832l8.57 3.908a2 2 0 0 0 1.66 0z'/><path d='M22 10v6'/><path d='M6 12.5V16a6 3 0 0 0 12 0v-3.5'/>"
      case "Resources"
         -- lightbulb
         return "<path d='M15 14c.2-1 .7-1.7 1.5-2.5 1-.9 1.5-2.2 1.5-3.5A6 6 0 0 0 6 8c0 1 .2 2.2 1.5 3.5.7.7 " & \
               "1.3 1.5 1.5 2.5'/><path d='M9 18h6'/><path d='M10 22h4'/>"
      case "Dictionary"
         -- book-a
         return "<path d='M4 19.5v-15A2.5 2.5 0 0 1 6.5 2H19a1 1 0 0 1 1 1v18a1 1 0 0 1-1 1H6.5a1 1 0 0 1 0-5H20'/>" & \
               "<path d='m8 13 4-7 4 7'/><path d='M9.1 11h5.7'/>"
      case "Test"
         -- play
         return "<polygon points='6 3 20 12 6 21 6 3'/>"
   end switch
   return empty
end mbIconPaths

-- The whole <svg> of a button's picture in a state (oxtMenubarButtonNameToIconPath's
-- styles: empty, "hilited", "disabled", "depressed", "hilited-depressed"):
-- the icon 20 points square in the middle of the classic pictures' 28, on
-- a square with round corners when the button is pressed or on. Group's
-- "hilited" is Ungroup, an action, so it looks as a button that is not on.
-- Empty for an item it has no icon for, which keeps its picture.
private function mbIconSvg pItem, pStyle
   local tPaths, tHilited, tPressed, tInk, tBack
   put pStyle is "hilited" or pStyle is "hilited-depressed" into tHilited
   put pStyle is "depressed" or pStyle is "hilited-depressed" into tPressed
   put mbIconPaths(pItem, tHilited) into tPaths
   if tPaths is empty then return empty
   if pItem is "Group" then put false into tHilited
   if pStyle is "disabled" then
      put mbFaded(mbColor("icon")) into tInk
   else if tHilited then
      put mbColor("hiliteLine") into tInk
      put mbColor("hilite") into tBack
      if tPressed then
         put mbColor("hilitePress") into tBack
      end if
   else if tPressed then
      put mbColor("ink") into tInk
      put mbColor("press") into tBack
   else
      put mbColor("icon") into tInk
   end if
   -- (a view box 33.6 wide shows the 24 of the icon at 20 of the 28 points)
   if tBack is not empty then
      put "<rect x='-4.8' y='-4.8' width='33.6' height='33.6' rx='8.4' fill='" & mbHex(tBack) & "' stroke='none'/>" before tPaths
   end if
   return "<svg xmlns='http://www.w3.org/2000/svg' viewBox='-4.8 -4.8 33.6 33.6' fill='none' stroke='" & \
         mbHex(tInk) & "' stroke-width='2.2' stroke-linecap='round' stroke-linejoin='round'>" & tPaths & "</svg>"
end mbIconSvg

-- The line between groups of buttons: one point wide, in the middle of the
-- image's two, from 8 points below its top to 8 above its bottom
private function mbDividerSvg
   return "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 2 41'><line x1='1' x2='1' y1='8' y2='33' stroke='" & \
         mbHex(mbColor("line")) & "' stroke-width='1'/></svg>"
end mbDividerSvg

-- Draws an image of the toolbar in the modern look (pModern), or gives it
-- back its picture; pItem and pStyle as oxtMenubarButtonNameToIconPath
-- takes them ("Divide" for a divider). The image keeps its name, ID and
-- place; only what it shows changes
private command mbDrawImage pImage, pItem, pStyle, pModern
   local tSvg, tDrawing, tLoc
   if pModern then
      if pItem is "Divide" then put mbDividerSvg() into tSvg
      else put mbIconSvg(pItem, pStyle) into tSvg
      if tSvg is empty then exit mbDrawImage
      try
         put drawingSvgCompile(tSvg) into tDrawing
      catch tError
         -- (the picture stays)
         exit mbDrawImage
      end try
      put the loc of pImage into tLoc
      set the filename of pImage to empty
      set the text of pImage to tDrawing
      if pItem is "Divide" then
         set the rect of pImage to 0, 0, kDividerWidth, kDividerHeight
      else
         set the rect of pImage to 0, 0, kMbIconBox, kMbIconBox
      end if
      set the loc of pImage to tLoc
   else
      -- the picture, as generateMenubarUI gives it (its size the file's)
      if the filename of pImage is not empty then exit mbDrawImage
      put the loc of pImage into tLoc
      set the text of pImage to empty
      set the lockLoc of pImage to false
      set the filename of pImage to oxtMenubarButtonNameToIconPath(pItem, pStyle)
      if pItem is "Divide" then set the rect of pImage to 0, 0, kDividerWidth, kDividerHeight
      set the loc of pImage to tLoc
   end if
end mbDrawImage

-- Every image of the toolbar, as the look is now: the buttons' pictures in
-- group "icons" (named as the item, or the item, a hyphen and the state)
-- and the dividers in group "toolbar"
command mbDrawImages
   local tModern, tID, tName, tItem, tStyle, tOffset
   put oxtMenubarIsModern() into tModern
   if tModern then mbReadAppearance
   -- OXT-Beyond: the web IDE's pictures (images-web) are drawn in dark
   -- ink for its light header, which a dark browser makes dark too
   -- (revWebIDELibrary's styleMenubar): there the toolbar's pictures are
   -- the modern look's, in its dark colours, and in light the web's own
   -- again, as before
   if oxtEnvironmentIsWeb() then
      mbReadAppearance
      put sMbDark is true into tModern
   end if
   if there is a group "icons" of me then
      repeat for each line tID in the childControlIDs of group "icons" of me
         if word 1 of the name of control id tID of me is not "image" then next repeat
         put the short name of control id tID of me into tName
         put offset("-", tName) into tOffset
         if tOffset > 0 then
            put char 1 to tOffset - 1 of tName into tItem
            put char tOffset + 1 to -1 of tName into tStyle
         else
            put tName into tItem
            put empty into tStyle
         end if
         mbDrawImage the long id of control id tID of me, tItem, tStyle, tModern
      end repeat
   end if
   if there is a group "toolbar" of me then
      repeat for each line tID in the childControlIDs of group "toolbar" of me
         if word 1 of the name of control id tID of me is not "image" then next repeat
         if the short name of control id tID of me begins with "Divide" then
            mbDrawImage the long id of control id tID of me, "Divide", empty, tModern
         end if
      end repeat
   end if
end mbDrawImages

-- The toolbar's colours in the modern look: a graphic of the window's
-- colour behind the toolbar (below the menus' row on Windows and Linux),
-- the labels' colour and the line under the menus (Linux). Nothing the
-- menus' buttons inherit is coloured: on Linux a menu takes its
-- background, and the colour of its ticks and arrows, from the first
-- object above its button that has one (the tour's menu-marks), so the
-- menus and their row keep the theme's look. In the classic look none of
-- these are set, as the classic look always had them (on macOS, the
-- window's own colour, light or dark, as the engine draws it)
command mbApplyColors
   local tModern, tTop, tBack, tLocked, tCantModify
   put oxtMenubarIsModern() into tModern
   -- (the stack can be locked while it opens, by whatever ran before:
   -- a locked stack refuses create and delete)
   put the cantModify of me into tCantModify
   set the cantModify of me to false
   if tModern then
      if there is not a graphic "mbBackground" of card 1 of me then
         -- (the IDE can open this stack with its messages locked: they
         -- stay as they were)
         put the lockMessages into tLocked
         lock messages
         reset the templateGraphic
         try
            create graphic "mbBackground" in card 1 of me
            set the style of graphic "mbBackground" of card 1 of me to "rectangle"
            set the opaque of graphic "mbBackground" of card 1 of me to true
            set the lineSize of graphic "mbBackground" of card 1 of me to 0
            set the traversalOn of graphic "mbBackground" of card 1 of me to false
         catch tError
            -- (the window's own colour stays behind the toolbar)
         end try
         set the lockMessages to tLocked
      end if
   end if
   if tModern and there is a graphic "mbBackground" of card 1 of me then
      set the layer of graphic "mbBackground" of card 1 of me to 1
      put 0 into tTop
      if the platform is not "MacOS" then put kMenuBarHeight into tTop
      -- (wider and taller than the toolbar can grow)
      set the rect of graphic "mbBackground" of card 1 of me to 0, tTop, 4000, 400
      set the backgroundColor of graphic "mbBackground" of card 1 of me to mbColor("bg")
      set the backgroundColor of me to empty
   else
      if there is a graphic "mbBackground" of card 1 of me then
         delete graphic "mbBackground" of card 1 of me
      end if
      -- (empty: on macOS too the window's own colour, light or dark,
      -- as menubarFollowAppearance leaves it)
      set the backgroundColor of me to tBack
   end if
   if there is a group "toolbar" of me then
      if tModern then
         set the textColor of group "toolbar" of me to mbColor("ink")
      else
         set the textColor of group "toolbar" of me to empty
      end if
   end if
   mbApplyMenuHilite
   if there is a button "Divider" of group "revMenuBar" of me then
      if tModern then
         set the threeD of button "Divider" of group "revMenuBar" of me to false
         set the showBorder of button "Divider" of group "revMenuBar" of me to false
         set the borderWidth of button "Divider" of group "revMenuBar" of me to 0
         set the opaque of button "Divider" of group "revMenuBar" of me to true
         set the backgroundColor of button "Divider" of group "revMenuBar" of me to mbColor("line")
      else
         -- (as generateMenuGroup makes it)
         set the threeD of button "Divider" of group "revMenuBar" of me to true
         set the showBorder of button "Divider" of group "revMenuBar" of me to true
         set the borderWidth of button "Divider" of group "revMenuBar" of me to 2
         set the backgroundColor of button "Divider" of group "revMenuBar" of me to empty
      end if
   end if
   set the cantModify of me to tCantModify
end mbApplyColors

-- OXT-Beyond Experimental: the menu that is open, and the item chosen in
-- it, in the colour chosen for the IDE (oxtIDEColors), in either look of the
-- toolbar. By default it is the system's, as it was.
private command mbApplyMenuHilite
   local tError
   if there is not a group "revMenuBar" of me then exit mbApplyMenuHilite
   try
      oxtIDELookMenu the long id of group "revMenuBar" of me
      -- (and the line under the menus, which is lit while the window has
      -- the focus)
      set the focusColor of group "revMenuBar" of me to the hiliteColor of group "revMenuBar" of me
   catch tError
      -- (the system's colour)
   end try
end mbApplyMenuHilite

-- The look again: when the preference changes, and when the desktop
-- switches between light and dark
command mbRefreshLook
   local tCantModify
   put the cantModify of me into tCantModify
   set the cantModify of me to false
   lock screen
   lock messages
   mbDrawImages
   mbApplyColors
   unlock messages
   unlock screen
   set the cantModify of me to tCantModify
end mbRefreshLook

-- macOS can still answer the old systemAppearance when the switch is
-- announced (the Tools palette's tmRecheckAppearance): it looks again for
-- a few seconds, and draws the toolbar again once the appearance changed
on mbRecheckAppearance
   local tWasDark
   put empty into sMbAppearanceMsg
   if not oxtMenubarIsModern() then exit mbRecheckAppearance
   subtract 1 from sMbAppearanceTries
   put sMbDark into tWasDark
   mbReadAppearance
   if sMbDark is not tWasDark then
      mbRefreshLook
      exit mbRecheckAppearance
   end if
   if sMbAppearanceTries > 0 then
      send "mbRecheckAppearance" to me in 300 milliseconds
      put the result into sMbAppearanceMsg
   end if
end mbRecheckAppearance

on setButtonHilite pLongId, pValue
   if pValue then
      set the hilite of pLongID to true
      set the textStyle of pLongID to "bold"
   else
      set the hilite of pLongID to false
      set the textStyle of pLongID to "plain"
   end if
end setButtonHilite

private on disableToolbar
   repeat for each line tControl in the childControlIDs of group "toolbar" of me
      disable control id tControl of stack "revMenubar"
   end repeat
end disableToolbar

private on enableToolbar
   repeat for each line tControl in the childControlIDs of group "toolbar" of me
      enable control id tControl of stack "revMenubar"
   end repeat
end enableToolbar

on updateButtonHilite pTargetName, pValue
   lock screen
   lock messages
   local tTargetLongID, tShowIcon
   put the long id of button pTargetName of group "toolbar" of me into tTargetLongID
   put the showIcon of tTargetLongID into tShowIcon
   setButtonHilite tTargetLongID, pValue
   if pTargetname contains "Code" then
      set the label of btn "Code" of stack "revMenubar" to "Script"  --tp 24-7, change 'code' to 'script'
   else
      set the label of tTargetLongID to oxtMenubarButtonText(pTargetName, pValue)
   end if
   if pValue then set the icon of tTargetLongID to the cHighlightedIcon of tTargetLongID
   else set the icon of tTargetLongID to the cIcon of tTargetLongID
   set the showIcon of tTargetLongID to tShowIcon
   unlock messages
   unlock screen
end updateButtonHilite

private command setToolbarButtonState pName, pValue
   set the enabled of button pName of group "toolbar" of me to pValue
end setToolbarButtonState

local sToolbarHighlight  --script local
on updateButtonState
   if the pendingmessages contains "updateButtonState" then exit updateButtonState
   lock screen
   lock messages
   enableToolbar
   local tSelObj, tControlSelected, tUserStack, tGroupHilite, tEditGroupHilite
   put oxtIDESelectedObjects() into tSelObj
   --determine if selection is a control (oxtIDETypeOfObject: the type of
   --card button 1 of an imported HyperCard stack is button, not card):
   put tSelObj is not empty and oxtIDETypeOfObject(tSelObj) is not among the items of "card,stack" into tControlSelected
   --determine if user editable stack or not:
   put not oxtIDEStackIsIDEStack(the topstack) into tUserStack
   --determine if selection is single group:
   put word 1 of tSelObj is "group" and the number of lines in tSelobj is 1 into tGroupHilite
   updateButtonHilite "Group", tGroupHilite
   setToolbarButtonState "Group", tControlSelected  --disable group button if no controls selected
   --toggle 'edit group' if editBackground prop is enabled:
   put the editBg of the topStack and word 1 of tSelObj is not "group" into tEditGroupHilite
   updateButtonHilite "Edit Group", tEditGroupHilite
   --enable 'edit group' btn if a group is selected or being edited:
   setToolbarButtonState "Edit Group", tGroupHilite or the editBg of the topstack
   
   --dehilite clicked buttons:
   updateButtonHilite "Message Box", false
   updateButtonHilite "Inspector", false
   updateButtonHilite "Code", false
   updateButtonHilite "Test", false
   updateButtonHilite "Sample Stacks", false
   updateButtonHilite "Tutorials", false
   updateButtonHilite "Resources", false
   updateButtonHilite "Dictionary", false
   
   --toggle buttons hilited according to state of property
   global gRevSuppressErrors, gRevSuppressMessages
   updateButtonHilite "Errors", gRevSuppressErrors
   updateButtonHilite "Messages", gRevSuppressMessages
   updateButtonHilite "Select Grouped", the selectGroupedControls
   
   --deal with enabled/disabled of code and inspector
   global gRevDevelopment
   local tCanInspect
   put tControlSelected or tUserStack or gRevDevelopment into tCanInspect
   setToolbarButtonState "Code", tCanInspect
   setToolbarButtonState "Inspector", tCanInspect
   
   --deal with enabled/disabled of test
   setToolbarButtonState "Test", oxtIDEGetPreference("cDeployPlatforms") is not empty
   if oxtIDETutorialInProgress() is not empty then
      disableToolbar
      if sToolbarHighlight is not empty then
         enable button sToolbarHighlight of group "toolbar" of me
      end if
   end if
   
   --tp 24-11, check if tools btn needs updating
   if the cMakeRevMenuBarStandard of stack "revPreferences" is true then generateToolsBtn
   unlock messages
   unlock screen
end updateButtonState

--toggles for the 'Toolbar' text/icon style
on oxtTextbar
   oxtIDESetPreference "cToolbarText", true
   oxtIDESetPreference "cToolbarIcons", false
end oxtTextbar

on oxtIconsBar
   oxtIDESetPreference "cToolbarText", false
   oxtIDESetPreference "cToolbarIcons", true
end oxtIconsBar

on oxtFullBar
   oxtIDESetPreference "cToolbarText", true
   oxtIDESetPreference "cToolbarIcons", true
end oxtFullBar

--pull in graphics for toolbar buttons
function oxtMenubarButtonNameToIconPath pName, pStyle
   local tPath, tIcon
   -- OXT-Beyond: the web IDE's toolbar has its own flat icons, in every
   -- state (images-web; its README says how they are made)
   if oxtEnvironmentIsWeb() then
      put oxtIDEPaletteResourcePath("images-web/") into tPath
   else
      put oxtIDEPaletteResourcePath("images/") into tPath
   end if
   replace " " with "-" in pName
   put tPath & toLower(pName) into tIcon
   if pStyle is not empty then
      put "-" & pStyle after tIcon
   end if
   return tIcon & ".png"
end oxtMenubarButtonNameToIconPath

function oxtMenubarButtonText pName, pHilited
   if pHIlited is false then return pName
   switch pName
      case "Group"
         return "Ungroup"
      case "Edit Group"
         return "Stop Editing"
      default
         return pName
   end switch
end oxtMenubarButtonText

-- OXT-Beyond: each label is measured plain and bold. setButtonHilite
-- draws a lit button's label bold (a toggle that is on, such as Select
-- Grouped, and any button while it is pressed), and a width measured from
-- the plain label alone cut the bold one off where it was wider than the
-- 64 pixels every button has: "Select Grouped" on Linux, in DejaVu Sans.
-- The IDE tour's step menubar-modern measures every button's labels, bold.
function __buttonMaxFormattedWidth pName
   lock screen
   lock messages
   local tWidth, tOldLabel, tOldStyle
   put the label of button pName of group "toolbar" of me into tOldLabel
   put the textStyle of button pName of group "toolbar" of me into tOldStyle
   repeat for each item tHilite in "true,false"
      set the label of button pName of group "toolbar" of me to oxtMenubarButtonText(pName, tHilite)
      repeat for each item tStyle in "plain,bold"
         set the textStyle of button pName of group "toolbar" of me to tStyle
         put max(tWidth, the formattedwidth of button pName of group "toolbar" of me) into tWidth
      end repeat
   end repeat
   set the textStyle of button pName of group "toolbar" of me to tOldStyle
   set the label of button pName of group "toolbar" of me to tOldLabel
   unlock messages
   unlock screen
   return tWidth
end __buttonMaxFormattedWidth

constant kMinimumMenuButtonWidth = "64"
function oxtMenubarButtonFormattedWidth pName
   return max(__buttonMaxFormattedWidth(pName), kMinimumMenuButtonWidth)
end oxtMenubarButtonFormattedWidth

function oxtIDELocalizeMenuItem pItem
   return pItem
end oxtIDELocalizeMenuItem

private on setButtonDepressed pTarget
   lock screen
   lock messages
   local tHilite, tShowIcon
   put the hilite of pTarget into tHilite
   put the showIcon of pTarget into tShowIcon
   if tHilite then set the icon of pTarget to the cHighlightedDepressedIcon of pTarget
   else set the icon of pTarget to the cDepressedIcon of pTarget
   setButtonHilite pTarget, not the hilite of pTarget
   set the showIcon of pTarget to tShowIcon
   unlock messages
   unlock screen
end setButtonDepressed

private on setButtonReleased pTarget
   updateButtonState
end setButtonReleased

on mouseDown
   local tLastClicked
   if the short name of the owner of the target is "revMenuBar" then
      oxtMenubarBuildMenus
   else if the short name of the owner of the target is "toolbar" and the target begins with "button" then
      setButtonDepressed the long id of the target
      put the short name of the long id of the target into tLastClicked
      set the tLastButtonClicked of stack "revMenubar" to tLastClicked
   end if
end mouseDown

on mouseRelease
   if the short name of the owner of the target is "toolbar" and the target begins with "button" then
      setButtonReleased the long id of the target
   end if
end mouseRelease

--if mouseUp is in tutorial widget 'stop' then stop tutorial
--if mouseUp is in group 'openxtalk' then launch StartCenter
--if mouseUp is in toolBar button then execute toolBar script
on mouseUp
   lock screen
   if the target begins with "widget" then
      local tTarget
      put the short name of the target into tTarget
      if tTarget is "stop" then
         answer "Are you sure you want to exit this tutorial?" with "OK" or "Cancel" titled "Exit Tutorial"
         if it is "OK" then
            oxtIDEStopTutorial
         end if
      else if tTarget is "skip" then
         oxtIDETutorialSkipToNextSkipPoint
      end if
   else if the short name of the owner of the target is "upgrade" then
      local tStartCenterClassic
      put oxtIDEGetPreference("StartCenter") into tStartCenterClassic
      oxtIDESetPreference "StartCenter", true
      ideShowUpgradeOptions
      oxtIDESetPreference "StartCenter", tStartCenterClassic
   else if the short name of the owner of the target is "toolbar" and the target begins with "button" then
      oxtMenubarMenuButtonClicked the short name of the target
      setButtonReleased the long id of the target
   end if
   unlock screen
end mouseUp

--pm 25-1, mac menu button positions are estimates, determined with: put the left of stack "Message Box":
private function rectOfMacMenuItem pItem
   local tLeft, tRight
   switch pItem
      case "File"
         put "140" into tLeft
         put "162" into tRight
         break
      case "Edit"
         put "182" into tLeft
         put "202" into tRight
         break
      case "Tools"
         put "222" into tLeft
         put "260" into tRight
         break
      case "Object"
         put "280" into tLeft
         put "322" into tRight
         break
      case "Text"
         put "342" into tLeft
         put "370" into tRight
         break
      case "Development"
         put "390" into tLeft
         put "478" into tRight
         break
      case "View"
         put "498" into tLeft
         put "528" into tRight
         break
      case "Window"
         put "548" into tLeft
         put "600" into tRight
         break
      case "Help"
         put "620" into tLeft
         put "650" into tRight
         break
   end switch
   return tLeft, 0, tRight, 15
end rectOfMacMenuItem

--draws line around IDE menu names or toolBar buttons for the guided tutorial system
function absoluteRectOfObject pObject
   local tRect
   if there is a button pObject of group "revMenuBar" of me then
      if the platform is "macos" then
         return rectOfMacMenuItem(pObject)
      end if
      put the rect of button pObject into tRect
   else
      if there is a button pObject of group "toolbar" of me then
         put the rect of button pObject of group "toolbar" of me into tRect
      else if pObject is "tutorial" then
         put the rect of group "tutorial" of me into tRect
      end if
   end if
   put oxtIDERelativeRectToAbsolute(tRect, me) into tRect
   return tRect
end absoluteRectOfObject

local sMenuHighlight  --script local
on highlightObject pObject
   if pObject is empty or pObject is an array then
      put pObject into sMenuHighlight
      oxtMenubarBuildMenus
   else if there is a button pObject of me then
      put pObject into sToolbarHighlight  --existing script local
   else if pObject is "tutorial" then
      --highlight tutorial progress group
   end if
   updateButtonState
end highlightObject

--toolBar button actions and toggles
on oxtMenubarMenuButtonClicked pWhich
   switch pWhich
      case "Inspector"
         if (the selectedObject) is empty then oxtIDEActionInspectStack
         else oxtIDEActionInspectObjects
         break
      case "Code"
         if (the selectedObject) is empty then oxtIDEActionEditScriptOfStack
         else oxtIDEActionEditScriptOfObjects
         break
      case "Message Box"
         oxtIDETogglePalette "message box"
         break
      case "Group"
         if the number of lines in (the selObj) > 1 or word 1 of (the selObj) is not "group" then oxtIDEActionGroupObjects
         else oxtIDEActionUngroup
         break
      case "Edit Group"
         oxtIDEActionEditGroup
         break
      case "Select Grouped"
         oxtIDEToggle "Select Grouped Controls"
         break
      case "Messages"
         oxtIDEToggle "Suppress Messages"
         break
      case "Errors"
         oxtIDEToggle "Suppress Errors"
         break
      case "Sample Stacks"
         -- OXT-Beyond: Home's examples (it opened the lessons before Home)
         send "mbOpenDemos" to this stack
         break
      case "Tutorials"
         -- OXT-Beyond: Home's Academy (it asked for a stack in
         -- Resources/Examples before Home); with Home missing, as before
         if not oxtMenubarOpenHub("academy") then
            oxtIDELaunchResource pWhich
         end if
         break
      case "Resources"
         oxtIDEOpenPalette "Resource Center"
         break
      case "Dictionary"
         if the shiftkey is down then oxtIDEDocumentationLoad "API", "Script"  --tp 24-2, original dictionary
         else mbNewDictionaryDisplay
         break
      case "Test"
         oxtIDEDeployAction
         break
   end switch
end oxtMenubarMenuButtonClicked

-----main IDE menus list
function oxtMenubarMenus
   return "File,Edit,Tools,Object,Text,Development,View,Window,Help"
end oxtMenubarMenus

on highlightMenuItem pMenu, pSubMenus
   local tMenuText, tSubMenuNum, tLineNum, tTabNesting
   put the text of button pMenu of group "revMenuBar" of me into tMenuText
   replace "&" with empty in tMenuText 
   put "1" into tSubMenuNum
   repeat for each line tLine in tMenuText
      add 1 to tLineNum
      if tLine contains pSubMenus[tSubMenuNum] and (tTabNesting is empty or tLine contains tTabNesting) then
         enable line tLineNum of button pMenu of group "revMenuBar" of me
         put tab after tTabNesting
         add 1 to tSubMenuNum
      else disable line tLineNum of button pMenu of group "revMenuBar" of me
   end repeat
   put the text of button pMenu of group "revMenuBar" of me into tMenuText
end highlightMenuItem

-- OXT-Beyond: pNow true builds them though a build is waiting to be
-- sent (an accelerator or a macOS menu, which use them at once: the menu
-- bar group's mouseDown); the build that was waiting is still sent
command oxtMenubarBuildMenus pNow
   if pNow is not true and the pendingmessages contains "oxtMenubarBuildMenus" then exit oxtMenubarBuildMenus  --tp 24-11
   if the platform contains "linux" then set the acceleratedRendering of this stack to true  --tp 24-11
   local tContext
   put buildMenuContext() into tContext
   --put ArrayToJSON(tContext,true,true)  --for debugging
   lock screen
   lock messages
   lock menus
   repeat for each item tMenu in oxtMenubarMenus()
      set the text of button tMenu of group "revMenuBar" of this stack to oxtMenubarBuildMenu(tMenu, tContext)
      enable button tMenu of group "revMenuBar"
   end repeat
   unlock menus
   unlock messages
   unlock screen
end oxtMenubarBuildMenus

function oxtMenubarBuildMenu pMenu, pContext
   if pMenu is "File" then
      return oxtMenubarFileMenu(pContext)
      exit oxtMenubarBuildMenu
   end if
   if pMenu is "Edit" then
      return oxtMenubarEditMenu(pContext)
      exit oxtMenubarBuildMenu
   end if
   if pMenu is "Tools" then
      return oxtMenubarToolsMenu(pContext)
      exit oxtMenubarBuildMenu
   end if
   if pMenu is "Object" then
      return oxtMenubarObjectMenu(pContext)
      exit oxtMenubarBuildMenu
   end if
   if pMenu is "Text" then
      return oxtMenubarTextMenu(pContext)
      exit oxtMenubarBuildMenu
   end if
   if pMenu is "Development" then
      return oxtMenubarDevelopmentMenu(pContext)
      exit oxtMenubarBuildMenu
   end if
   if pMenu is "View" then
      return oxtMenubarViewMenu(pContext)
      exit oxtMenubarBuildMenu
   end if
   if pMenu is "Window" then
      return oxtMenubarWindowMenu(pContext)
      exit oxtMenubarBuildMenu
   end if
   if pMenu is "Help" then
      return oxtMenubarHelpMenu(pContext)
      exit oxtMenubarBuildMenu
   end if
end oxtMenubarBuildMenu

function buildMenuContext  --returns array to build menus
   local tContext, tEnableText, tTextMenuSelection, tObjectsSelected
   if (the selectedText) is empty then put false into tContext["textSelected"]
   else put true into tContext["textSelected"]
   put false into tEnableText 
   put empty into tTextMenuSelection
   if (the selectedObject) is not empty then
      put true into tEnableText
      put "objects" into tTextMenuSelection
      put true into tObjectsSelected
   else put false into tObjectsSelected
   if the selectedField is not empty then
      local tSelField, tTargetStack
      put the long id of the selectedField into tSelField 
      put oxtTargetStack(tSelField) into tTargetStack
      if oxtFilterStacksList(tTargetStack) is tTargetStack then
         put true into tEnableText
         put "text" into tTextMenuSelection
      else
         local tName
         put the short name of tSelField into tName
         if word 1 of tTargetStack is "revPropertyPalette" then
            switch tName
               case "label"
               case "htmlText"
               case "text"
                  put true into tEnableText
                  put "text" into tTextMenuSelection
                  break
            end switch
         else if tTargetStack is "revMenuManager" then
            if tName is "Menu Name" or tName is "Item Name" then
               put true into tEnableText
               put "text" into tTextMenuSelection
            end if
         end if
      end if
   end if
   
   local tSelectedObject, tEnableFlipandRotate, tAllGraphics, tAllImages
   put the selobj into tSelectedObject  --enable Flip/Rotate/Reshape
   put true into tEnableFlipandRotate  --init menu enablers to true
   put true into tAllGraphics 
   put true into tAllImages
   --scan selected objects to determine if all graphics or all images, or something else
   repeat for each line l in tSelectedObject
      switch word 1 of l
         case "graphic"
            if the style of l is among the items of "rectangle,roundrect,line,oval,regular,curve,polygon" then
               put false into tAllImages
            else put false into tEnableFlipandRotate
            break
         case "image"  --tp 24-6, removed scan for all images
            break
         default
            put false into tAllImages
            put false into tEnableFlipandRotate
            exit repeat
            break
      end switch
   end repeat
   
   -- OXT-Beyond: Copy Graphics as SVG Paths copies the graphics of the
   -- selection and leaves anything else out, so it is enabled when the
   -- selection holds a graphic, whatever else it holds (OpenXTalkPaul,
   -- openxtalk.org p=25841). The scan above stops at the first object
   -- that is neither a graphic nor an image, so this one looks at all
   local tAnyGraphic = false
   repeat for each line l in tSelectedObject
      if word 1 of l is "graphic" then
         put true into tAnyGraphic
         exit repeat
      end if
   end repeat
   put tAnyGraphic into tContext["anyGraphic"]
   -- OXT-Beyond: Object > Convert SVG Image to Graphics does what an SVG
   -- image's right-click menu does (Convert to Graphics), from the menu bar
   -- too (OpenXTalkPaul, openxtalk.org p=25900): enabled when the selection
   -- is one image made from an SVG
   put the number of lines of tSelectedObject is 1 and oxtIDEImageIsDrawing(line 1 of tSelectedObject) \
         into tContext["oneDrawing"]
   
   --build array used to build appropriate menus for the current selection(s)
   put tEnableFlipandRotate into tContext["enableFlipAndRotate"]
   put tSelectedObject into tContext["selectedObject"]
   put tAllGraphics into tContext["allGraphics"]
   put tAllImages into tContext["allImages"]
   put tEnableText into tContext["enableText"]
   put tTextMenuSelection into tContext["textMenuSelection"]
   put tObjectsSelected into tContext["objectsSelected"]
   return tContext
end buildMenuContext

################################################################################

private function mbIsThisAGif tSelectedObject
   local tDoCmd
   local tImgName
   put "set the tSelectedObject of stack " & QUOTE & "revMenubar" & QUOTE & " to the short name of " & tSelectedObject  into tDoCmd
   do tDoCmd  --tp 24-4, awkward code
   put the tSelectedObject of stack "revMenubar" into tImgName
   if tImgName contains ".gif" then return true
   else return false
end mbIsThisAGif

-- OXT-Beyond: three quarters of the main screen's width and height, as
-- "WxH", for File > New Stack's preset sizes
private function oxtMenubarThreeQuartersOfTheScreen
   local tRect
   put the screenRect into tRect
   return round((item 3 of tRect - item 1 of tRect) * 3 / 4) & "x" & \
         round((item 4 of tRect - item 2 of tRect) * 3 / 4)
end oxtMenubarThreeQuartersOfTheScreen

private function oxtMenubarFileMenu pContext, tFile
   local tIsUserTarget, tIsScriptOnly, tCanSaveStack
   put the mode of the topStack is 1 into tIsUserTarget
   put the scriptOnly of the topStack into tIsScriptOnly
   put false into tCanSaveStack
   if not oxtIDEStackIsIDEStack(the topStack) or the mode of the topStack is 1 then put true into tCanSaveStack
   put "&New Stack" & return after tFile
   put tab & "Default Size/cmd shift N" & return after tFile
   if the cShowPresetSizes of stack "revPreferences" is true then 
      put tab & "-" & return after tFile
      put tab & "HVGA (320x480)" & return after tFile
      put tab & "iPhone 5 viewport (320x568)" & return after tFile
      put tab & "iPhone 6 viewport (375x667)" & return after tFile
      put tab & "iPhone 6 Plus viewport (414x736)" & return after tFile
      put tab & "VGA (640x480)" & return after tFile
      put tab & "Letter paper-portrait (612x792)" & return after tFile
      put tab & "Legal paper-portrait (612x1008)" & return after tFile
      put tab & "WVGA (768x480)" & return after tFile
      put tab & "Letter paper-landscape (792x612)" & return after tFile
      -- OXT-Beyond: SVGA, and three quarters of the main screen's width
      -- and height (richmond62, openxtalk.org p=25902); the size is read
      -- from the label's "(WxH)" (oxtIDEActionNewMainstack)
      put tab & "SVGA (800x600)" & return after tFile
      put tab & "Legal paper-landscape (1008x612)" & return after tFile
      put tab & "WSVGA (1024x600)" & return after tFile
      put tab & "XGA Tablet Portrait (768x1024)" & return after tFile
      put tab & "XGA (1024x768)" & return after tFile
      put tab & "WXGA HDTV 16:9 (1280x720)" & return after tFile
      put tab & "SXGA 5:4 (1280x1024)" & return after tFile
      put tab & "WXGA HD 16:9 (1366x768)" & return after tFile
      put tab & "Three Quarters of the Screen (" & oxtMenubarThreeQuartersOfTheScreen() & ")" & return after tFile
   end if
   put tab & "-" & return after tFile
   put tab & "Script Only Stack" & return after tFile
   --
   if tIsUserTarget and not tIsScriptOnly then
      put "&New Substack of" && char 1 to 20 of the mainStack of the topStack & "/|New Substack" & return after tFile
   else put "(&New Substack" & return after tFile
   put "&Open Stack.../O" & return after tFile
   if the cRecentstacksAsGallery of stack "revPreferences" is false then
      if oxtMenuBarRecentFiles() is not empty then
         put "Open Recent File" & return after tFile
         put oxtMenuBarRecentFiles() & return after tFile
      else put "(Open Recent File" & return after tFile
   else
      -- we are using gallery mode
      put "Browse Recent Files..." & return after tFile
   end if
   put "Import Stack" & return after tFile
   put tab & "HyperCard Stack.../|hypercard" & return after tFile
   -- OXT-Beyond: whether the import rewrites HyperTalk that does not compile
   -- here (revHyperCardScriptLibrary); on unless turned off
   put tab & toggleMenuItem("Make HyperTalk Scripts Compile/|hypercardscripts", oxtIDEGetPreference("cHyperCardFixScripts") is not false) & return after tFile
   -- and whether it gives the stack HyperCard's look (oxtHyperCardClassicLook),
   -- and shows a summary of what came in and what is missing
   -- and whether it gets HyperCard's message order (hyperTalkCompatible)
   put tab & toggleMenuItem("HyperCard Message Order/|hypercardorder", oxtIDEGetPreference("cHyperCardMessageOrder") is not false) & return after tFile
   put tab & toggleMenuItem("Classic HyperCard Look/|hypercardlook", oxtIDEGetPreference("cHyperCardClassicLook") is not false) & return after tFile
   -- and whether it shows the Mac fonts in look-alikes (oxtHyperCardMacFonts)
   put tab & toggleMenuItem("Mac Font Look-alikes/|hypercardfonts", oxtIDEGetPreference("cHyperCardMacFonts") is not false) & return after tFile
   put tab & toggleMenuItem("Show Import Summary/|hypercardsummary", oxtIDEGetPreference("cHyperCardImportSummary") is not false) & return after tFile
   put enableMenuItem("&Close/W", the mode of the topStack <= 3 and the short name of the topstack is not "revMenubar") & return after tFile
   put enableMenuItem("Close and Remove From Memor&y", tCanSaveStack) & return after tFile
   put "-" & return after tFile
   --
   put enableMenuItem("Import As Control", tIsUserTarget) & return after tFile
   put tab & "Image File.../>|image" & return after tFile
   put tab & "Audio File.../|audio" & return after tFile
   put tab & "Video File.../|video" & return after tFile
   put tab & "Text File.../|text" & return after tFile
   put tab & "-" & return after tFile
   put tab & "Graph from CSV File.../|graph" & return after tFile
   put tab & "-" & return after tFile
   put tab & "Snapshot of Screen" & return after tFile
   put tab & enableMenuItem("Snapshot of Selected Object",  pContext["objectsSelected"]) & return after tFile
   put tab & "-" & return after tFile
   put tab & "All Images in Folder.../|image folder" & return after tFile
   put tab & "All Audio Files in Folder.../|audio folder" & return after tFile
   put tab & "All Video Files in Folder.../|video folder" & return after tFile
   put tab & "All Text Files in Folder.../|text folder" & return after tFile
   --
   put enableMenuItem("New Referenced Control", tIsUserTarget) & return after tFile
   put tab & "Image File.../|image" & return after tFile
   put tab & enableMenuItem("Video File.../|video", the platform is not "Linux") & return after tFile
   put tab & "-" & return after tFile
   put tab & "All Images in Folder.../|image folder" & return after tFile
   put tab & enableMenuItem("All Video Files in Folder.../|video folder", the platform is not "Linux") & return after tFile
   put "-" & return after tFile
   --
   put enableMenuItem("&Save/S", tCanSaveStack) & return after tFile
   put enableMenuItem("Save &As.../cmd shift S", tCanSaveStack) & return after tFile
   put enableMenuItem("Move S&ubstack to File...", tIsUserTarget and the short name of the topStack is not the mainStack of the topStack) & return after tFile
   put enableMenuItem("&Revert to Saved...", tIsUserTarget and the effective filename of the topStack is not empty) & return after tFile
   put "-" & return after tFile
   put enableMenuItem("Standalone Application Settings...", tIsUserTarget) & return after tFile
   put enableMenuItem("Save as Standalone Application...", tIsUserTarget) & return after tFile
   -- OXT-Beyond Experimental: Beyond Remote's window that puts the back
   -- end of an application on a web server (oxtMenubarDeployToServer);
   -- not in the web IDE (oxtWebIDEMenu)
   put "Deploy to Server (Experimental)..." & return after tFile
   -- OXT-Beyond: packs the stack for the OXT Community Stacks
   -- (oxtIDEActionShareStack); not in the web IDE (oxtWebIDEMenu)
   put enableMenuItem("Share Stack...", tIsUserTarget) & return after tFile
   -- OXT-Beyond: the gallery of stacks that people share
   -- (oxtIDEActionCommunityStacks); not in the web IDE (oxtWebIDEMenu)
   put "Community Stacks..." & return after tFile
   put "-" & return after tFile
   --
   put "P&age Setup..." & return after tFile
   put enableMenuItem("&Print Card.../P", tIsUserTarget) & return after tFile
   put enableMenuItem("Print Field...", oxtIDETypeOfObject(the selObj) is "field") & return after tFile
   put "-" & return after tFile
   if the platform is "Linux" then put "&Quit" & return after tFile
   else put "E&xit" & return after tFile
   return modifyMenu("File", tFile)
end oxtMenubarFileMenu

################################################################################

private function oxtMenubarEditMenu pContext
   local tEdit, tObjectsLabel, tSelectionLabel, tClipboardLabel
   if pContext["objectsSelected"] then
      if oxtIDETypeOfObject(the selObj) is "card" then put "Card" into tObjectsLabel
      else if word 1 of the selobj is not "stack" then put "Objects" into tObjectsLabel
      else put empty into tObjectsLabel
   end if
   --
   if the selectedImage is not empty then put "Image Selection" into tSelectionLabel
   else if pContext["textSelected"] then put "Text" into tSelectionLabel
   else if pContext["objectsSelected"] then put tObjectsLabel into tSelectionLabel
   else put empty into tSelectionLabel
   --
   switch the clipboard
      case "empty"
         put empty into tClipboardLabel
         break
      case "text"  --MW 12-9, treat 'files' as 'text' clipboard type
      case "files"
         if the selectedField is empty then put empty into tClipboardLabel
         else put "Text" into tClipboardLabel
         break
      case "objects"
         put "Objects" into tClipboardLabel
         break
      case "image"
         put "Image" into tClipboardLabel
         break
   end switch
   --
   put "&Undo/Z" & return after tEdit
   put "-" & return after tEdit
   put enableMenuItem("Cu&t" && tSelectionLabel & "/X|cut", tSelectionLabel is not empty) & return after tEdit
   put enableMenuItem("&Copy" && tSelectionLabel & "/C|copy", tSelectionLabel is not empty) & return after tEdit
   put enableMenuItem("&Paste"&& tClipboardLabel & "/V|paste", tClipboardLabel is not empty) & return after tEdit
   put enableMenuItem("Paste &Unformatted/Cmd Shift Opt V", tClipboardLabel is "Text") & return after tEdit
   put enableMenuItem("Clea&r" && tSelectionLabel, tSelectionLabel is not empty) & return after tEdit
   put "-" & return after tEdit
   put enableMenuItem("&Duplicate" && tObjectsLabel &"/D", tObjectsLabel is not empty) & return after tEdit
   put enableMenuItem("&Replicate...", tObjectsLabel is not empty) & return after tEdit
   put "-" & return after tEdit
   put "Select All/A" & return after tEdit
   put "Deselect All/cmd shift A" & return after tEdit
   put enableMenuItem("In&vert Selection", tObjectsLabel is "Objects") & return after tEdit
   put toggleMenuItem("Select Grouped Controls", the selectGroupedControls) & return after tEdit
   put toggleMenuItem("Intersected Selections", the selectionMode is "intersect") & return after tEdit
   put "-" & return after tEdit
   put "Find and Replace.../F" & return after tEdit
   put "-" & return after tEdit
   put "Pre&ferences" after tEdit
   return modifyMenu("Edit", tEdit)
end oxtMenubarEditMenu

################################################################################

private function oxtMenubarToolsMenu pContext
   local tTools
   put markMenuItem("&Browse Tool/9", the tool is "browse tool") & return after tTools
   put markMenuItem("&Pointer Tool/0", the tool is "pointer tool") & return after tTools
   put "-" & return after tTools
   put toggleMenuItem("&Tools Palette/T", oxtIDEPaletteIsVisible("tools")) & return after tTools
   -- OXT-Beyond: the modern Tools palette keeps its own sections
   if oxtIDEGetPreference("revTools_look") is not "classic" and there is a stack "revTools" then
      -- (dispatch function puts "handled" in it, and the sections in the result)
      dispatch function "tmShownSections" to stack "revTools"
      put toggleMenuItem("&Paint and Draw Tools", "paint" is among the items of the result) & return after tTools
   else
      put toggleMenuItem("&Paint and Draw Tools", "paint" is among the items of oxtIDEGetPreference("revTools_show")) & return after tTools
   end if
   -- OXT-Beyond: the Tools palette in the look of Learn (revtools.livecodescript)
   put toggleMenuItem("Modern Tools Palette", oxtIDEGetPreference("revTools_look") is not "classic") & return after tTools
   put "-" & return after tTools
   put toggleMenuItem("Project Browser/^@P", oxtIDEPaletteIsVisible("project browser")) & return after tTools -- tperry, 21-12-23 added shortcut for project browser
   -- OXT-Beyond: the Application Browser (the App Browser plugin) back in
   -- the Tools menu, where LiveCode's IDE had it before it became a plugin
   -- (richmond62, openxtalk.org p=26074); it stays in Development > Plugins
   -- (greyed when the plugin is not in the Plugins folder)
   put toggleMenuItem(enableMenuItem("Application Browser", "App Browser" is among the keys of oxtIDEPlugins()), \
         oxtMenubarAppBrowserIsOpen()) & return after tTools
   put toggleMenuItem("&Message Box/M", oxtIDEPaletteIsVisible("message box")) & return after tTools
   put toggleMenuItem("Extension Manager", oxtIDEPaletteIsVisible("extension manager")) & return after tTools
   put toggleMenuItem("Extension Builder", oxtIDEPaletteIsVisible("extension builder")) & return after tTools
   -- OXT-Beyond Experimental: the runtimes and extensions a Core download
   -- leaves out (oxtComponents), not in the web IDE (oxtWebIDEMenu)
   put "Components..." & return after tTools
   put "-" & return after tTools
   put toggleMenuItem(enableMenuItem("Menu Builder", the mode of the topStack is 1), oxtIDEPaletteIsVisible("menu builder")) & return after tTools
   return modifyMenu("Tools", tTools)
end oxtMenubarToolsMenu

################################################################################

private function oxtMenubarTextMenu pContext
   local tText,tFont,tSize,tAlign,tStyle,tColor
   if not pContext["enableText"] then
      put sTextMenuDisabledText into tText
   else
      put sTextMenuText into tText
      if pContext["textMenuSelection"] is "objects" then
         --selected object
         put "(!nSubscript" & return & "(!nSuperscript" into line 11 to 12 of tText
         try
            put the textFont of the selectedObject into tFont
            put the textSize of the selectedObject into tSize
            put the textStyle of the selectedObject into tStyle
            put the textColor of the selectedObject into tColor
            put the textAlign of the selectedObject into tAlign
            if the number of lines in (the selObj) > "1" then
               repeat for each line l in (the selObj)
                  if the textFont of l is not tFont then put "MULTIPLE" into tFont
                  if the textSize of l is not tSize then put "MULTIPLE" into tSize
                  if the textStyle of l is not tStyle then put "MULTIPLE" into tStyle
                  if the textColor of l is not tColor then put "MULTIPLE" into tColor
                  if the textAlign of l is not tAlign then put empty into tAlign
               end repeat
            end if
         end try
      else
         --selected text
         put item 1 of the textFont of the selectedChunk into tFont
         put the textSize of the selectedChunk into tSize
         put the textStyle of the selectedChunk into tStyle
         if tStyle is empty then put "plain" into tStyle
         put the textColor of the selectedChunk into tColor
         local tShift
         put the textShift of the selectedChunk into tShift
         -- OXT-Beyond: a selection with more than one shift ("mixed")
         -- ticks neither item; as text, "mixed" > "0" ticked Subscript
         if tShift is not a number then put "0" into tShift
         if tShift > "0" then put "!cSubscript" into line 11 of tText
         else put "!nSubscript" into line 11 of tText
         if tShift < "0" then put "!cSuperscript" into line 12 of tText
         else put "!nSuperscript" into line 12 of tText
      end if
      --font
      if tFont is empty then put "Use Owner's Font" into tFont
      local tLineNo
      put lineOffset(tFont,tText) into tLineNo
      if tLineNo is not "0" then put "c" into char 2 of line tLineNo of tText  --auto-unhilite occurs if "0"
      --size
      local tStartNum
      put lineOffset("Size"&cr,tText) into tStartNum
      if tSize is empty then put "Use Owner's Size" into tSize
      put lineOffset(tSize,tText,tStartNum)+tStartNum into tLineNo
      if tLineNo is not "0" and tSize is not "Multiple" then
         if tSize is not among the items of "Use Owner's Size,8,9,10,12,14,18,24,36,48" then put lineOffset("Other..."&cr,tText) into tLineNo
         put "c" into char 2 of line tLineNo of tText
      end if
      --style
      replace "threedbox" with "3D Box" in tStyle
      repeat for each item tItem in tStyle
         put lineOffset(tItem, tText) into tLineNo
         if tLineNo is not "0" then put "c" into char 2 of line tLineNo of tText
      end repeat
      --color
      if tColor is "0,0,0" then put "Black" into tColor
      if tColor is "255,255,255" then put "White" into tColor
      if tcolor is "255,0,0" then put "Red" into tColor
      if tColor is "0,255,0" then put "Green" into tColor
      if tColor is "0,0,255" then put "Blue" into tColor
      if tColor is "255,255,0" then put "Yellow" into tColor
      put lineOffset("Color"&cr,tText) into tStartNum
      if tColor is empty then put "Use Owner's Color" into tColor
      if tColor is the penColor then put "pen color" into tColor
      put lineOffset(tColor,tText,tStartNum)+tStartNum into tLineNo
      if tLineNo is not "0" and tLineNo is not tStartNum then put "c" into char 2 of line tLineNo of tText
      --align
      if tAlign is not empty then
         local tAlignSkip
         put lineOffset("&Align",tText) into tAlignSkip
         --items including right,left,center could be included in Font menu
         put lineOffset(tAlign,tText,tAlignSkip) + tAlignSkip into tAlignSkip
         put "c" into char 2 of line tAlignSkip of tText
      end if
   end if
   return modifyMenu("Text", tText)
end oxtMenubarTextMenu

################################################################################

private function oxtMenubarObjectMenu pContext
   local tIsObjectTarget, tIsUserTarget, tObject, tGroupLines
   put (the selObj) is not empty and word 1 of (the selObj) is not "stack" into tIsObjectTarget
   put not oxtIDEStackIsIDEStack(the topstack) into tIsUserTarget
   --initial section
   put enableMenuItem("&Object Inspector", tIsObjectTarget) & return after tObject
   put enableMenuItem("&Card Inspector/J", tIsUserTarget) & return after tObject
   put enableMenuItem("&Stack Inspector/K", tIsUserTarget) & return after tObject
   put "-" & return after tObject
   put enableMenuItem("Object Script/E", tIsObjectTarget) & return after tObject
   put enableMenuItem("Card Script/^@F", tIsUserTarget) & return after tObject
   put enableMenuItem("Stack Script/^@G", tIsUserTarget) & return after tObject
   put "-" & return after tObject
   --lines 9 to 11: Group, Edit Group, Remove Group
   set the itemdelimiter to ","  --tp 24-6, ensure default itemdel
   if the selectedImage is empty and pContext["objectsSelected"] then
      if word 1 of (the selObj) is "group" and the number of lines in (the selObj) is "1" then
         put "&Ungroup Selected/G" & return & "&Edit Group/R" & return & "Remove Group From Card" into tGroupLines
      else --if word 1 of (the selObj) is not among the items of "card,stack" then
         put "&Group Selected/G" & return & "(&Edit Group/R" & return & "(Remove Group From Card" into tGroupLines
         --tp 24-6, removed option to disable group objects
      end if
   else
      put "(&Group Selected/G" & return & "(&Edit Group/R" & return & "(Remove Group From Card" into tGroupLines
   end if
   -- 
   if the editBackground of the topStack and word 1 of (the selObj) is not "group" then put "&Stop Editing Group" into line 2 of tGroupLines
   put tGroupLines & return after tObject
   --line 12: Place Group, with the list of groups
   local tGroupNames
   put buildGroupSubmenu(the short name of the topStack) into tGroupNames
   if the mode of the topStack is not 1 or tGroupNames is empty then put "(Place Group On Card" & return after tObject
   else put "Place Group On Card" & return & tGroupNames & return after tObject
   put "-" & return after tObject
   -- unlock objects & remove effects
   if pContext["objectsSelected"] then
      put "Unlock and Remove Effects/shift CMD U" & return after tObject
   else
      put "(&Unlock and Remove Effects/shift CMD U" & return after tObject
   end if
   put "-" & return after tObject
   --New Card, Clone Card, and Delete Card
   put enableMenuItem("&New Card/N", tIsUserTarget) & return after tObject
   put enableMenuItem("Clone Card", tIsUserTarget) & return after tObject
   put enableMenuItem("Delete Card", tIsUserTarget) & return after tObject
   put "-" & return after tObject
   put enableMenuItem("New Control", the mode of the topStack is 1) & return after tObject
   --tp 24-4, don't recreate submenus on each menubar click
   local tControlSubmenuH, tRptCount, tMatchedLine
   put the tStoredControlSubmenu of this stack into tControlSubmenuH
   if tControlSubmenuH is "" then
      put oxtMenubarNewControlSubmenu() into tControlSubmenuH
      set the tStoredControlSubmenu of this stack to tControlSubmenuH  --custom prop
   end if
   --tp 24-4, ensure 'data grid' is conditional
   if tControlSubmenuH contains "classic.DataGrid" then
      if the cDisableDataGrid of stack "revPreferences" is true then  --filter out datagrid tool
         put the number of lines in tControlSubmenuH into tRptCount
         put "0" into tMatchedLine
         repeat tRptCount
            add 1 to tMatchedLine
            if line tMatchedLine of tControlSubmenuH contains "classic.DataGrid" then exit repeat
         end repeat
         delete line tMatchedLine of tControlSubmenuH
         replace (tab & "-" & return & tab & "-") with tab & "-" in tControlSubmenuH  --tp 24-4, remove double entries
      end if
   end if
   put tControlSubmenuH & return after tObject
   --
   put enableMenuItem("New Widget", the mode of the topStack is 1) & return after tObject
   --tp 24-4, don't recreate widget submenus on each menubar click
   local tWidgetsSubmenuH
   put the tStoredWidgetsSubmenu of this stack into tWidgetsSubmenuH
   if tWidgetsSubmenuH is "" then
      put oxtMenubarNewWidgetSubmenu() into tWidgetsSubmenuH
      set the tStoredWidgetsSubmenu of this stack to tWidgetsSubmenuH  --custom prop
   end if
   put tWidgetsSubmenuH & return after tObject
   --
   put "-" & return after tObject
   local tFlipText, tRotateText, tReshapeText, tCopySVGPathText
   if not pContext["enableFlipAndRotate"] or pContext["selectedObject"] is empty then
      put "(Flip" into tFlipText
      put "(Rotate" into tRotateText
      put "(Reshape Graphic" into tReshapeText
   else
      if pContext["allImages"] then
         put "Flip Image" into tFlipText
         put "Rotate Image" into tRotateText
         put "(Reshape Graphic" into tReshapeText
      else if pContext["allGraphics"] then
         put "Flip Graphic" into tFlipText
         put "Rotate Graphic" into tRotateText
         if "revReshapeLibrary" is in revInternal__ListLoadedLibraries() then
            put "!cReshape Graphic" into tReshapeText
         else
            put "Reshape Graphic" into tReshapeText
         end if
      else
         put "(Flip Selected" into tFlipText
         put "(Rotate Selected" into tRotateText
         put "(Reshape Graphic" into tReshapeText
      end if
   end if
   -- OXT-Beyond: enabled when the selection holds a graphic (buildMenuContext)
   if pContext["anyGraphic"] is true then
      put "Copy Graphics as SVG Paths" into tCopySVGPathText
   else
      put "(Copy Graphics as SVG Paths" into tCopySVGPathText
   end if
   --Flip with submenu, Rotate with submenu, Reshape graphic
   put tFlipText & return after tObject
   put buildFlipSubmenu() & return after tObject
   put tRotateText & return after tObject
   put buildRotateSubmenu() & return after tObject
   put tReshapeText & return after tObject
   put tCopySVGPathText & return after tObject  --tp 24-4, add copy as SVG Path
   -- OXT-Beyond: enabled when one SVG image is selected (buildMenuContext)
   put enableMenuItem("Convert SVG Image to Graphics", pContext["oneDrawing"] is true) & return after tObject
   put "-" & return after tObject
   --align selected controls, with submenu
   put enableMenuItem("Align Selected Controls", the number of lines in (the selObj) >= 2) & return after tObject
   put buildAlignSubmenu() & return after tObject
   put "-" & return after tObject
   --
   local tCanRelayer = true
   local tCanMoveBack = true
   local tCanMoveForward = true
   if pContext["objectsSelected"] then
      local tSelectedObjects, tOwner, tNumSelected
      put the selectedObjects into tSelectedObjects 
      put the long owner of (line 1 of tSelectedObjects) into tOwner
      put the number of lines of (tSelectedObjects) into tNumSelected
      if tNumSelected is the number of controls of tOwner then put false into tCanRelayer
      if tCanRelayer then
         local tID
         repeat for each line tID in tSelectedObjects
            if the long owner of tID is not tOwner then
               put false into tCanRelayer
               exit repeat
            end if
            if the layer of tID is the layer of tOwner + 1 then put false into tCanMoveBack
            if the layer of tID is the layer of tOwner + the number of controls of tOwner then put false into tCanMoveForward
         end repeat
      end if
   end if
   --Send to Back, Move Backward, Move Forward, Bring to Front
   put enableMenuItem("&Send to Back", pContext["objectsSelected"] and tCanRelayer and tCanMoveBack) & return after tObject
   put enableMenuItem("Move Backward/[", pContext["objectsSelected"] and tCanRelayer and tCanMoveBack) & return after tObject
   put enableMenuItem("Move For&ward/]", pContext["objectsSelected"] and tCanRelayer and tCanMoveForward) & return after tObject
   put enableMenuItem("Bring to &Front", pContext["objectsSelected"] and tCanRelayer and tCanMoveForward) & return after tObject
   return modifyMenu("Object", tObject)
end oxtMenubarObjectMenu

private function oxtMenubarNewControlSubmenu
   local tControlsA, tControlList, tLastType, tType, tControlMenu, tItem
   put oxtIDEAvailableControls() into tControlsA
   put the keys of tControlsA into tControlList
   sort lines of tControlList  --sort a-z
   sort lines of tControlList by tControlsA[each]["type"]  --sort by type
   put tControlsA[line 1 of tControlList]["type"] into tLastType
   repeat for each line tLine in tControlList
      put tControlsA[tLine]["type"] into tType
      if tType is not tLastType then
         put return & tab & "-" after tControlMenu
         put tType into tLastType
      end if
      put tab & tLine & "/|" & tControlsA[tLine]["kind"] into tItem
      if tControlMenu is empty then put tItem into tControlMenu
      else put return & tItem after tControlMenu
   end repeat
   filter lines of tControlMenu without "*Control Properties*"  --tp 24-4, filter tControlMenu, remove double entries
   replace (tab & "-" & return & tab & "-") with tab & "-" in tControlMenu
   return tControlMenu
end oxtMenubarNewControlSubmenu

private function oxtMenubarNewWidgetSubmenu
   local tWidgetsA, tWidgetList, tItem, tWidgetMenu
   put oxtIDEAvailableWidgets() into tWidgetsA
   put the keys of tWidgetsA into tWidgetList
   sort lines of tWidgetList  --sort a-z 
   repeat for each line tLine in tWidgetList
      put tab & tLine & "/|" & tWidgetsA[tLine]["kind"] into tItem
      if tWidgetMenu is empty then put tItem into tWidgetMenu
      else put return & tItem after tWidgetMenu
   end repeat
   return tWidgetMenu
end oxtMenubarNewWidgetSubmenu

private function buildFlipSubmenu
   return tab & "Horizontal" & return & tab & "Vertical"
end buildFlipSubmenu

private function buildRotateSubmenu
   return \
         tab & "By.../|By" & return & \
         tab & "90° Right/|270" & return & \
         tab & "90° Left/|90" & return & \
         tab & "180°/|180"
end buildRotateSubmenu

private function buildDistributeSubmenu
   return \
         tab & tab & "First to Last Selected" & return & \
         tab & tab & "Edge to Edge" & return & \
         tab & tab & "Across Card"
end buildDistributeSubmenu

private function buildAlignSubmenu
   local tAlign
   put tab & "Left" & return after tAlign
   put tab & "Right" & return after tAlign
   put tab & "Top" & return after tAlign
   put tab & "Bottom" & return after tAlign
   put tab & "-" & return after tAlign
   put tab & "Make Widths E&qual/|Width" & return after tAlign
   put tab & "Make &Heights Equal/|Height" & return after tAlign
   put tab & "-" & return after tAlign
   put tab & "Distribute Objects Horizontally..." & return after tAlign
   put buildDistributeSubmenu() & return after tAlign
   put tab & "Distribute Objects Vertically..." & return after tAlign
   put buildDistributeSubmenu() after tAlign
   return tAlign
end buildAlignSubmenu

private function buildGroupSubmenu pStack  --ok 09-11, this is much faster using the engine version
   local tStack, tUnplacedIds, tFinalGroups
   put the long id of stack pStack into tStack 
   put the revUnplacedGroupIds of tStack into tUnplacedIds 
   repeat for each line tGroup in tUnplacedIds
      put tab & the short name of control id tGroup of tStack & "/|" & tGroup & return after tFinalGroups
   end repeat
   delete last char of tFinalGroups
   sort lines of tFinalGroups  --sort a-z
   return tFinalGroups
end buildGroupSubmenu

################################################################################

private function oxtMenubarDevelopmentMenu pContext
   global gREVSuppressErrors, gREVSuppressMessages
   local tIsUserTarget, tDevelopment
   put not oxtIDEStackIsIDEStack(the topstack) into tIsUserTarget 
   put "Object Library" & return after tDevelopment
   put "Image Library" & return after tDevelopment
   put "Plugins" & return after tDevelopment
   if sPluginMenuText is not empty then put sPluginMenuText & return after tDevelopment
   -- OXT-Beyond: the xTalk Assistant plugin is an extension, not a stack of
   -- the Plugins folder, so it is not in the list above. Its entry is here
   -- whenever its extension is loaded; the assistant itself stays off until
   -- the user turns it on from this entry.
   if there is a stack "org.openxtalk.plugin.xtalkassistant" then
      put tab & "xTalk Assistant" & return after tDevelopment
   end if
   -- OXT-Beyond: the xTalk MCP Bridge, an extension too, the same way: it
   -- stays off until the user turns it on from this entry
   if there is a stack "org.openxtalk.plugin.mcpbridge" then
      put tab & "xTalk MCP Bridge" & return after tDevelopment
   end if
   -- OXT-Beyond: xTalk Chat, an extension too, the same way: its window
   -- opens from this entry, and it connects to nothing until the user
   -- presses Go online in it
   if there is a stack "org.openxtalk.plugin.xtalkchat" then
      put tab & "xTalk Chat" & return after tDevelopment
   end if
   put tab & "-" & return after tDevelopment
   put tab & "Plugin Settings" & return after tDevelopment
   put "-" & return after tDevelopment
   put oxtMenubarSimulatorSubmenu() after tDevelopment
   put "-" & return after tDevelopment
   if oxtEnvironmentEditionProperty("script_profiler") then
      local tProfiler
      put the long id of stack "com.livecode.library.scriptprofiler" into tProfiler
      if tProfiler is among the lines of the backScripts then
         put enableMenuItem("Start Profiling Scripts", tIsUserTarget) & return after tDevelopment
      else
         put enableMenuItem("Stop Profiling Scripts...", tIsUserTarget) & return after tDevelopment
      end if
      put "-" & return after tDevelopment
   end if
   put toggleMenuItem("Script Debug Mode", oxtDebuggerEnabled()) & return after tDevelopment
   put"Clear All Breakpoints" & return after tDevelopment
   put "Message Watcher" & return after tDevelopment
   put "-" & return after tDevelopment
   put toggleMenuItem("Suppress Errors", gREVSuppressErrors) & return after tDevelopment
   put toggleMenuItem("Suppress Messages", gREVSuppressMessages) & return after tDevelopment
   put "-" & return after tDevelopment
   put "Suspend Development Tools" & return after tDevelopment
   return modifyMenu("Development", tDevelopment)
end oxtMenubarDevelopmentMenu

private function oxtMenubarSimulatorSubmenu
   local tSimulators, tCurrentTarget, tMenu, tCanDeploy
   put oxtIDETestTargets() into tSimulators
   if tSimulators is not an array then
      return "(Test/|Simulate" & return & "(Test Target" & return & tab & "(No targets configured" & return
   end if
   put oxtIDETestTarget() into tCurrentTarget 
   put enableMenuItem("Test/|Simulate", tCurrentTarget is not empty) & return after tMenu
   put "Test Target/|Simulator Version" & return after tMenu
   repeat for each key tPlatform in tSimulators
      put oxtIDETestCanDeployToTarget(tPlatform) into tCanDeploy
      repeat for each line tTarget in tSimulators[tPlatform]
         put tab & enableMenuItem(toggleMenuItem(tTarget, tTarget is tCurrentTarget), tCanDeploy) & return after tMenu
      end repeat
      put tab & "-" & return after tMenu
   end repeat
   delete char -3 to -1 of tMenu
   return tMenu
end oxtMenubarSimulatorSubmenu

################################################################################

private function oxtMenubarViewMenu pContext
   global gREVPalettes, gREVShowStacks
   local tView
   put enableMenuItem("Go &First/1", the mode of the topStack is 1) & return after tView
   put enableMenuItem("Go Pre&v/2", the mode of the topStack is 1) & return after tView
   put enableMenuItem("Go Ne&xt/3", the mode of the topStack is 1) & return after tView
   put enableMenuItem("Go &Last/4", the mode of the topStack is 1) & return after tView
   put enableMenuItem("Go Recent/5", the mode of the topStack is 1) & return after tView
   put "-" & return after tView
   put enableMenuItem("Card Navigator/6", the mode of the topStack is 1) & return after tView
   put "-" & return after tView
   put toggleMenuItem("Toolbar Icons/^@I", the cToolbarIcons of stack "revPreferences") & return after tView  --tp 24-1, add shortcut
   put toggleMenuItem("Toolbar Text/^@T", the cToolbarText of stack "revPreferences") & return after tView  --tp 24-1, add shortcut
   -- OXT-Beyond: the toolbar in the look of the Tools palette (mbRefreshLook)
   if not oxtEnvironmentIsWeb() then put toggleMenuItem("Modern Toolbar", oxtMenubarIsModern()) & return after tView
   -- OXT-Beyond Experimental: the colour the IDE's windows are drawn in
   put oxtMenubarColorSubmenu() & return after tView
   put "-" & return after tView
   put toggleMenuItem("Palettes", gREVPalettes is empty) & return after tView
   put "-" & return after tView
   put toggleMenuItem("Rulers", the mode of stack "revRulersH" is not 0) & return after tView
   put toggleMenuItem("Grid", the grid) & return after tView
   put toggleMenuItem("Backdrop/^@B", the backdrop is not "none") & return after tView  --tp 24-1, add shortcut
   -- The preference, which oxtIDEToggleShowIDEStacksInLists toggles
   -- (HyperXTalk 084195cbe)
   put toggleMenuItem("Show IDE Stacks In Lists", oxtIDEGetPreference("cShowRevolutionStacks") is true) & return after tView
   put "-" & return after tView
   put toggleMenuItem("Show &Invisible Objects" , the showInvisibles) & return after tView
   mbApplyGridSetting  --tp 24-1, ensure grid setting is correct in menu, a custom prop
   return modifyMenu("View", tView)
end oxtMenubarViewMenu

-- OXT-Beyond Experimental: View > IDE Color: the colours the IDE can be
-- drawn in (oxtIDEColors), the one it has with a check mark, and a colour
-- of the user's own. The menu stays without it when that library is not
-- there.
private function oxtMenubarColorSubmenu
   local tMenu, tName, tChosen, tOwn, tError
   try
      put oxtIDELookAccent() into tChosen
      put "IDE Color" into tMenu
      repeat for each item tName in oxtIDELookAccents()
         put return & tab & toggleMenuItem(oxtIDELookAccentLabel(tName), tName is tChosen) after tMenu
      end repeat
      put return & tab & "-" after tMenu
      put oxtIDELookOwnColor() into tOwn
      if tOwn is not empty then
         put return & tab & toggleMenuItem(oxtIDELookAccentLabel("Own"), tChosen is "Own") after tMenu
      end if
      put return & tab & "Choose Your Own..." after tMenu
   catch tError
      return "(IDE Color"
   end try
   return tMenu
end oxtMenubarColorSubmenu

-- A pick of it, by the name that the menu shows
private command oxtMenubarColorPick pWhich
   local tName
   if pWhich is "Choose Your Own..." then
      oxtIDEChooseLookColor
      exit oxtMenubarColorPick
   end if
   repeat for each item tName in (oxtIDELookAccents() & ",Own")
      if oxtIDELookAccentLabel(tName) is pWhich then
         oxtIDESetLookAccent tName
         exit repeat
      end if
   end repeat
end oxtMenubarColorPick

################################################################################

private function oxtMenubarWindowMenu pContext
   local tWdListToShow
   oxtIDEUpdateWindowList
   setupWindowMenu
   local tWindow
   put sWindowMenuWindows into tWdListToShow  --tp 24-4, check visibility of following 3 stacks
   if oxtIDEPaletteIsVisible("Message Box") is true then put tWdListToShow & return & "!nMessage Box/|stack " & QUOTE & "Message Box" & QUOTE into tWdListToShow
   if oxtIDEPaletteIsVisible("Tools") is true then put tWdListToShow & return & "!nTools/|stack " & QUOTE & "revTools" & QUOTE into tWdListToShow
   if oxtIDEPaletteIsVisible("Project Browser") is true then put tWdListToShow & return & "!nProject Browser/|stack " & QUOTE & "revIDEProjectBrowser" & QUOTE into tWdListToShow
   -- OXT-Beyond: then the IDE's other windows that are open
   put tWdListToShow & return & oxtMenubarWindowMenuIDEWindows() into tWdListToShow
   filter lines of tWdListToShow without empty
   if tWdListToShow is empty then put "(No Windows Open" into tWindow
   else put tWdListToShow & return & "-" & return & "Send Window to Back/`" into tWindow
   return modifyMenu("Window", tWindow)
end oxtMenubarWindowMenu

-- OXT-Beyond: the IDE's palettes the Window menu does not list above: all
-- but the Menubar, the Tools palette, the Message Box and the Project
-- Browser (listed above), the Inspector (a hidden stack that keeps the
-- Property Inspectors, listed by what they inspect), the About window
-- (its name opens it: oxtIDEPaletteToStackName), and the Dictionary, the
-- Guide and the Resource Center (windows to oxtIDEStackIsIDEWindow, so
-- listed with the user's stacks)
constant kWindowMenuNotPalettes = "Menubar,Tools,Message Box,Project Browser,Inspector,About,Dictionary,Guide,Resource Center"
-- OXT-Beyond: the IDE's other windows, by their stacks' names: Home, Learn,
-- the xTalk Academy and its stage, the Release Notes, the About window,
-- Community Stacks, Share Stack, Components, the web IDE's Home and the
-- Card Navigator. OXT-Beyond Experimental: and the windows of Deploy to
-- Server (Experimental)... (the Deploy, Try Out and Users windows of the
-- Beyond Remote kit), which oxtStackNameIsIDEStack takes for the IDE's
constant kWindowMenuIDEWindows = "revHub,revLearn,revAcademy,revAcademyStage,revReleaseNotes,revAbout,revCommunityStacks,revShareStack,revComponents,revComponentsProgress,revWebHome,Card Navigator,BeyondRemoteDeploy,BeyondRemoteTryOut,BeyondRemoteUsers"

-- OXT-Beyond: the lines of the Window menu for the IDE's windows that are
-- open and shown and that the lines before them leave out. Those list the
-- user's stacks, the script editors, the Dictionary and the Resource Center
-- (oxtIDEStackIsWindow), then the Message Box, the Tools palette and the
-- Project Browser, and until 0.2.8-dp.2.1 that was all: a window such as
-- the Extension Manager or a Property Inspector, once behind another,
-- could not be brought back from the menu (OpenXTalkPaul, openxtalk.org
-- p=26643). These lines list:
--   - the palettes the IDE knows by name (oxtIDEAvailablePalettes, but
--     kWindowMenuNotPalettes), by those names, as the Tools menu does: the
--     Extension Manager, the Extension Builder, the Preferences, ...
--   - each Property Inspector, by what it inspects (its title)
--   - the IDE's other windows (kWindowMenuIDEWindows) and the App Browser,
--     by their titles
--   - any other stack of the IDE whose cOXTWindowMenu is true (a palette
--     made later, or a plugin whose name makes it one of the IDE's), by
--     its title
-- in the order of their labels. Each line is as the three lines before
-- are, "!n<label>/|stack "<name>"", so a pick goes to the window as theirs
-- do (oxtMenubarWindowMenuPick). A window the lines before list is not
-- listed again, nor one that is closed, hidden, or a dialog or a menu
-- (mode 5 and up)
private function oxtMenubarWindowMenuIDEWindows
   local tPalette, tStack, tLabelOf, tBrowser, tLabel, tMode, tLines
   repeat for each item tPalette in oxtIDEAvailablePalettes()
      if tPalette is among the items of kWindowMenuNotPalettes then next repeat
      put oxtIDEPaletteToStackName(tPalette) into tStack
      if tStack is not empty then put tPalette into tLabelOf[tStack]
   end repeat
   put oxtIDEAppBrowserStack() into tBrowser
   repeat for each line tStack in the openStacks
      if oxtIDEStackIsWindow(tStack) then next repeat
      put the mode of stack tStack into tMode
      if tMode < 1 or tMode > 4 or not the visible of stack tStack then next repeat
      if tStack is among the keys of tLabelOf then
         put tLabelOf[tStack] into tLabel
      else if tStack begins with "revPropertyInspector " then
         put "Inspector:" && oxtMenubarWindowMenuTitle(tStack) into tLabel
      else if tStack is among the items of kWindowMenuIDEWindows or tStack is tBrowser \
            or the cOXTWindowMenu of stack tStack is true then
         put oxtMenubarWindowMenuTitle(tStack) into tLabel
      else
         next repeat
      end if
      put "!n" & oxtMenubarEscapeStackNameForMenu(tLabel) & "/|stack " & quote & tStack & quote & return after tLines
   end repeat
   delete the last char of tLines
   sort lines of tLines
   return tLines
end oxtMenubarWindowMenuIDEWindows

-- OXT-Beyond: a window's title, or its name when it has none
private function oxtMenubarWindowMenuTitle pStack
   local tTitle
   put the title of stack pStack into tTitle
   if tTitle is empty then put the short name of stack pStack into tTitle
   return tTitle
end oxtMenubarWindowMenuTitle

################################################################################

private function oxtMenubarHelpMenu pContext
   local tHelp
   -- OXT-Beyond: Home, the IDE's welcome stack (the web IDE adds the same
   -- item in oxtWebIDEMenu)
   if not oxtEnvironmentIsWeb() then
      put "Welcome to OXT-Beyond" & return & "-" & return after tHelp
   end if
   put "Dictionary/|Dictionary" & return after tHelp  --main dictionary
   put "Dictionary Online" & return after tHelp  --online dictionary
   put "-" & return after tHelp
   put "User Guide PDF" & return after tHelp  --tl's version
   put "Data Grid Guide PDF" & return after tHelp  --tl's version
   put "-" & return after tHelp
   -- OXT-Beyond: the places of Home (palettes/home): the Academy, the
   -- how-to lessons (tl's), the guides (tp's 'allguides.oxtstack') and the
   -- examples. ("Lessons" and "Demos", their names before Home, still
   -- work when a script picks them: oxtMenubarHelpMenuPick.)
   put "xTalk Academy" & return after tHelp
   put "How-to" & return after tHelp
   put "Guides" & return after tHelp
   put "Examples" & return after tHelp
   put "Forums" & return after tHelp
   put "-" & return after tHelp
   put "Release Notes" & return  after tHelp
   put "Check for Updates" & return after tHelp  --tp 24-12, check for updates
   put "-" & return after tHelp
   put "About" after tHelp
   return modifyMenu("Help", tHelp)
end oxtMenubarHelpMenu

################################################################################

function oxtMenubarAdditionalContextMenu pIndent
   local tIndent, tText
   repeat pIndent
      put tab after tIndent
   end repeat 
   put return & tIndent & "-" after tText
   put return & tIndent & "Show In Project Browser" after tText  --tp 24-5, removed "Show Documentation" after tText
   return tText
end oxtMenubarAdditionalContextMenu

function oxtMenubarSendContextMenu pObject, pIndent
   local tIndent, tHandlerList, tText
   repeat pIndent
      put tab after tIndent
   end repeat
   put oxtListMenuHandlers(pObject, the cSort of stack "revPreferences", pIndent + 1) into tHandlerList
   put tIndent & enableMenuItem("Send Message", tHandlerList is not tIndent & tab) after tText
   if tHandlerList is not tIndent & tab then put return & tHandlerList after tText
   return tText
end oxtMenubarSendContextMenu

function oxtMenubarStackContextMenu pStack, pIndent
   global gRevLanguageNames
   local tIndent, tText
   repeat pIndent
      put tab after tIndent
   end repeat
   put tIndent & "Edit Script" & return after tText
   put tIndent & enableMenuItem("Edit Behavior Script", exists(the behavior of stack pStack)) & return after tText
   put tIndent & "Property Inspector" & return after tText
   put tIndent & "-" & return after tText
   put tIndent & "Stack Mode" & return after tText
   if gREVLanguageNames then
      put tIndent & tab & markMenuItem("topLevel", the mode of stack pStack < 3) & return after tText
      put tIndent & tab & markMenuItem("modeless", the mode of stack pStack is 3) & return after tText
      put tIndent & tab & markMenuItem("palette", the mode of stack pStack is 4) & return after tText
      put tIndent & tab & markMenuItem("modal", the mode of stack pStack is 5) & return after tText
   else
      put tIndent & tab & markMenuItem("TopLevel", the mode of stack pStack < 3) & return after tText
      put tIndent & tab & markMenuItem("Modeless", the mode of stack pStack is 3) & return after tText
      put tIndent & tab & markMenuItem("Palette", the mode of stack pStack is 4) & return after tText
      put tIndent & tab & markMenuItem("Modal", the mode of stack pStack is 5) & return after tText
   end if
   put tIndent & "-" & return after tText
   put tIndent & enableMenuItem("Paste Objects", the clipboard is "objects" and the mode of stack pStack is 1) & return after tText
   put tIndent & "-" & return after tText
   put tIndent & "New Card" & return after tText
   put tIndent & "Clone Card" & return after tText
   put tIndent & "Delete Card" & return after tText
   put tIndent & "-" & return after tText
   put tIndent & "New Substack" & return after tText
   put tIndent & enableMenuItem("Delete Substack", the mainstack of pStack is not the short name of pStack) & return after tText
   put tIndent & "-" & return after tText
   put tIndent & "Save" & return after tText
   put tIndent & "Close and Remove From Memory" & return after tText
   put tIndent & "-" & return after tText
   put tIndent & "Standalone Application Settings..." & return after tText
   put tIndent & "Save As Standalone Application..." & return after tText
   put tIndent & "-" & return after tText
   if there is a stack "com.livecode.library.scriptprofiler" then
      local tProfiler
      put the long id of stack "com.livecode.library.scriptprofiler" into tProfiler
      if tProfiler is among the lines of the backScripts then put tIndent & "Start Profiling Scripts" & return after tText
      else put tIndent & "Stop Profiling Scripts..." & return after tText
      put tIndent & "-" & return after tText
   end if
   put oxtMenubarSendContextMenu(pStack, pIndent) after tText
   put oxtMenubarAdditionalContextMenu(pIndent) after tText
   return tText
end oxtMenubarStackContextMenu

function oxtMenuBarCardContextMenu pCard, pIndent
   local tIndent
   repeat pIndent
      put tab after tIndent
   end repeat
   local tTargetStack, tText
   put oxtIDEStackOfObject(pCard) into tTargetStack
   put oxtMenuBarStandardContextMenu(pCard, pIndent) & return into tText
   put tIndent & "-" & return after tText
   put tIndent & enableMenuItem("Paste Objects", the clipboard is "objects" and the mode of stack tTargetStack is 1) & return after tText
   put tIndent & "-" & return after tText
   put tIndent & "New Card" & return after tText
   put tIndent & "Clone Card" & return after tText
   put tIndent & "Delete Card" & return after tText
   put tIndent & "-" & return after tText
   put oxtMenubarSendContextMenu(pCard, pIndent) after tText
   put oxtMenubarAdditionalContextMenu(pIndent) after tText
   return tText
end oxtMenuBarCardContextMenu

function oxtMenuBarObjectContextMenu pExtraText, pObject, pIndent, pSelectable
   local tIndent, tText
   repeat pIndent
      put tab after tIndent
   end repeat
   put oxtMenuBarStandardContextMenu(pObject, pIndent, pSelectable) & return into tText
   repeat for each line tLine in pExtraText
      put tIndent & tLine & return after tText
   end repeat
   put tIndent & "-" & return after tText
   put oxtMenubarSendContextMenu(pObject, pIndent) after tText
   put oxtMenubarAdditionalContextMenu(pIndent) after tText
   return tText
end oxtMenuBarObjectContextMenu

function oxtMenuBarStandardContextMenu pObject, pIndent, pSelectable
   local tIndent, tText
   repeat pIndent
      put tab after tIndent
   end repeat 
   put tIndent & "Edit Script" & return after tText
   put tIndent & enableMenuItem("Edit Behavior Script", exists(the behavior of pObject)) & return after tText
   put tIndent & "Property Inspector" & return after tText
   put tIndent & "-" & return after tText
   put tIndent & enableMenuItem("Cut", pSelectable) & return after tText
   put tIndent & enableMenuItem("Copy", pSelectable) after tText
   return tText
end oxtMenuBarStandardContextMenu

function oxtBuildContextSensitiveMenu pExtraText, pTarget, pType, pSelectable
   local tText, tTargetStack
   # The type of the target is the word after card or bkgnd in a stack whose
   # hcAddressing is true: card button id 3 of card id 1002 is a button's
   # (oxtIDETypeOfObject)
   if word 1 of pTarget is "stack" then
      put oxtMenubarStackContextMenu(pTarget, 0) into tText
      return tText
   end if
   put oxtIDEStackOfObject(pTarget) into tTargetStack
   if oxtIDETypeOfObject(pTarget) is "card" then
      put oxtMenuBarCardContextMenu(pTarget,0) into tText
      put return & "-" after tText
      put return & "Stack" after tText
      put return & oxtMenubarStackContextMenu(tTargetStack, 1) after tText
      return tText
   end if
   put oxtMenuBarObjectContextMenu(pExtraText, pTarget,0, pSelectable) into tText
   put return & "-" after tText
   put return & enableMenuItem("Clear", pSelectable) after tText
   put return & "-" after tText
   put return & "Card" after tText
   put return & oxtMenuBarCardContextMenu(the long id of this card of tTargetStack, 1) after tText
   put return & "-" after tText
   put return & "Stack" after tText
   put return & oxtMenubarStackContextMenu(tTargetStack, 1) after tText
   return tText
end oxtBuildContextSensitiveMenu

function oxtMenubarContextMenu pType, pTarget
   local tSelectable, tText
   put oxtIDEObjectsAreSelectable(sMenuTarget) into tSelectable 
   switch pType
      case "group"
         put enableMenuItem("Paste into Group", tSelectable and the clipboard is "objects") & return after tText
         put "-" & return after tText
         put enableMenuItem("Edit Group", tSelectable) & return after tText
         put enableMenuItem("Ungroup", tSelectable) & return after tText
         put "-" & return after tText
         put toggleMenuItem("Lock Location", the lockLoc of pTarget) & return after tText
         break
      case "image"
         put "-" & return after tText
         put "Launch Editor" & return after tText
         put toggleMenuItem("Magnify", the magnify of pTarget) & return after tText
         put "-" & return after tText
         put toggleMenuItem("Lock Location", the lockLoc of pTarget) & return after tText
         put enableMenuItem("Make Original Size", the formattedWidth of pTarget is not the width of pTarget \
               or the formattedHeight of pTarget is not the height of pTarget) & return after tText
         -- an image made from an SVG can become graphics (revidelibrary's
         -- oxtIDEConvertDrawingToGraphics); the item is only there for one
         if oxtIDEImageIsDrawing(pTarget) then
            put "-" & return after tText
            put enableMenuItem("Convert to Graphics", tSelectable) & return after tText
         end if
         break
      case "polygon"
         put "-" & return after tText
         put toggleMenuItem( "Reshape Polygon", the editMode of pTarget is "polygon") & return after tText
         break
      case "multiple"
         put "-" & return after tText
         put "Align" & return after tText
         put tab & "Left" & return after tText
         put tab & "Right" & return after tText
         put tab & "Top" & return after tText
         put tab & "Bottom" & return after tText
         put tab & "-" & return after tText
         put tab & "Make Widths Equal/|Width" & return after tText
         put tab & "Make Heights Equal/|Height" & return after tText
         put enableMenuItem("Group", tSelectable) & return after tText
         break
      case "field"
         put enableMenuItem("Paste Text", tSelectable and the clipboard is "text") & return after tText
         put "-" & return after tText
         put toggleMenuItem("Lock Text", the lockText of pTarget) & return after tText
         put toggleMenuItem("Can Receive Keyboard Focus", the traversalOn of pTarget) & return after tText
         break
      case "player"
         put "-" & return after tText
         put enableMenuItem("Play", word 1 of the tool is "browse") & return after tText
         put enableMenuItem("Stop", word 1 of the tool is "browse") & return after tText
         if the paused of pTarget then
            put enableMenuItem("Unpause", word 1 of the tool is "browse") & return after tText
         else put enableMenuItem("Pause", word 1 of the tool is "browse") & return after tText
         break
      case "menu"
         put enableMenuItem("TopLevel Panel Stack", the menuName of pTarget is not empty) & return after tText
         break
   end switch
   put oxtBuildContextSensitiveMenu(tText, pTarget, , tSelectable) into tText
   return modifyMenu(pType, tText)
end oxtMenubarContextMenu

on oxtMenubarSetContextMenu pType, pTarget
   set the text of button "context" of me to oxtMenubarContextMenu(pType, pTarget)
   set the script of button "context" of me to "on menuPick pWhich; oxtMenubarContextMenuPick pWhich; end menuPick"
end oxtMenubarSetContextMenu

on oxtMenubarPopupContextualMenu pTargets
   local tTarget, tTargetStack
   if pTargets is not empty then put the long id of (line 1 of pTargets) into tTarget
   else put the long id of the target into tTarget 
   put oxtTargetStack(tTarget) into tTargetStack
   put empty into sMenuTarget
   repeat for each line tLine in pTargets
      if sMenuTarget is empty then put tLine into sMenuTarget
      else put return & tLine after sMenuTarget
   end repeat
   if the number of lines in sMenuTarget > 1 then
      oxtMenubarSetContextMenu "multiple", tTarget
   else
      # (oxtIDETypeOfObject: in a stack whose hcAddressing is true, as an
      # imported HyperCard stack's is, a control's name begins with card or
      # bkgnd, card button "OK", and the type is the word after it)
      local tType
      put oxtIDETypeOfObject(the name of tTarget) into tType
      switch tType
         case "button"
            if the menuName of tTarget is not empty then oxtMenubarSetContextMenu "menu", tTarget
            else oxtMenubarSetContextMenu "button", tTarget
            break
         case "graphic"
            if the style of tTarget is "polygon" then oxtMenubarSetContextMenu "polygon", tTarget
            else oxtMenubarSetContextMenu "standard", tTarget
            break
         case "card"
         case "group"
         case "image"
         case "field"
         case "player"
         case "widget"
            oxtMenubarSetContextMenu tType, tTarget
            break
         default
            oxtMenubarSetContextMenu "standard", tTarget
            break
      end switch
   end if
   -- OXT-Beyond Experimental: lit in the IDE's colour (oxtIDEColors)
   oxtIDELookMenu the long id of button "context" of me
   popup button "context" of me
end oxtMenubarPopupContextualMenu

################################################################################

private function modifyMenu pMenuName, pMenu
   if the last char of pMenu is not return then put return after pMenu
   -- OXT-Beyond: the web IDE leaves out what a browser cannot do
   -- (revWebIDELibrary)
   if oxtEnvironmentIsWeb() then return oxtWebIDEMenu(pMenuName, pMenu)
   return pMenu
end modifyMenu

function enableMenuItem pItem, pEnabled
   if pEnabled then return pItem
   return "(" & pItem
end enableMenuItem

function toggleMenuItem pItem, pHilited
   if pHilited then return "!c" & pItem
   return "!n" & pItem
end toggleMenuItem

function markMenuItem pItem, pMarked
   if pMarked then return "!r" & pItem
   return "!u" & pItem
end markMenuItem

################################################################################

--ok 07-3, returns formatted list of handler names for context menu
function oxtListMenuHandlers pObject, pSort, pIndentationLevel
   local tRawHandlers, tIndent, tFormattedHandlers
   put the revAvailableHandlers of pObject into tRawHandlers
   if pIndentationLevel is an integer then
      repeat pIndentationLevel times
         put tab after tIndent
      end repeat
   end if 
   repeat for each line tHandler in tRawHandlers
      if char 1 of tHandler is "P" then next repeat
      else if char 1 of tHandler is among the items of "S,G,F" then next repeat
      else put tIndent & word 2 of tHandler & return after tFormattedHandlers  --ok 08-2, remove start & end line numbers
   end repeat
   if the behavior of pObject is not empty and there is a (the behavior of pObject) then
      local tBehaviorHandlers, tOverridden  --ok 09-4, include behavior handlers if applicable
      put the revAvailableHandlers of the behavior of pObject into tBehaviorHandlers
      repeat for each line tBehaviorHandler in tBehaviorHandlers  --ok 09-4, only non-private, command, & not overridden by obj
         if char 1 of tBehaviorHandler is "P" then next repeat
         else if char 1 of tBehaviorHandler is among the items of "S,G,F" then next repeat
         put false into tOverridden
         repeat for each line tFormattedHandler in tFormattedHandlers
            if word 1 of tFormattedHandler is word 2 of tBehaviorHandler then
               put true into tOverridden
               exit repeat
            end if
         end repeat
         if not tOverridden then put tIndent & word 2 of tBehaviorHandler & return after tFormattedHandlers
      end repeat
   end if
   delete the last char tFormattedHandlers
   if pSort then sort lines of tFormattedHandlers  --sort a-z
   if tFormattedHandlers is empty then put tIndent into tFormattedHandlers
   return tFormattedHandlers
end oxtListMenuHandlers

on unIconifyStack
   global gREVBackDropRestore, gREVRestore
   set cursor to watch
   lock messages
   set the iconic of stack "revMenubar" to false
   local tOpenStackslist, tNoLines, tLine
   put the cREVMaxList of stack "revmenuBar" into tOpenStackslist
   put the number of lines in tOpenStacksList into tNoLines
   repeat with i = tNoLines down to 1
      put line i of tOpenStacksList into tLine
      if tLine is "revMenuBar" then next repeat
      if oxtMetadataGet(the name of stack tLine, "general", "AlreadyHidden") then next repeat  --prevent hidden stack reappearing
      if there is a stack tLine and not the visible of stack tLine then show stack tLine
   end repeat
   set the cREVMaxList of stack "revMenuBar" to empty
   if gREVBackDropRestore is not empty then set the backDrop to gREVBackDropRestore
   unlock messages
   -- OXT-Beyond: only one that iconifyStack kept. mbCheckMacUp calls this
   -- after a drag too, when the menu bar may never have been minimized, and
   -- the windowBoundingRect cannot be set to empty (an error, every time)
   if gREVRestore["windowBoundingRect"] is not empty then
      set the windowBoundingRect to gREVRestore["windowBoundingRect"]
   end if
end unIconifyStack

on iconifyStack
   global gREVRestore, gREVBackDropRestore
   put the windowBoundingRect into gREVRestore["windowBoundingRect"]
   set the windowBoundingRect to 0,0,item 3 to 4 of the windowBoundingRect
   set cursor to watch
   lock messages
   local tOpenStackslist, tMaxlist
   -- OXT-Beyond: minimized on every platform, as LiveCode does. OpenXTalk
   -- Lite 1.15 set it to false on a Mac ("many mac issues if true"), so
   -- the menu bar sprang back at once while every other window and the
   -- backdrop stayed hidden, and no unIconifyStack ever came to bring them
   -- back (bwmilby, openxtalk.org p=27815; HyperXTalk and LiveCode 11
   -- minimize the whole IDE). On a Mac, minimizing the menu bar brings
   -- back one of the windows hidden here, at once or a moment later (the
   -- one that becomes the key window, or a palette: the tour's
   -- minimize-restore step on CI's Mac), so mbHideWhileIconic hides them
   -- again after it, and twice more soon after
   put the openStacks into tOpenStackslist
   repeat for each line l in tOpenStacksList
      if l is "revMenuBar" then next repeat
      oxtMetadataSet the name of stack l, "general", "AlreadyHidden", not the visible of stack l  --prevent hidden stack reappearing
      put l & cr after tMaxlist
      hide stack l
   end repeat
   set the iconic of stack "revMenubar" to true
   delete last char of tMaxList
   -- OXT-Beyond: the list unIconifyStack shows again. OpenXTalk Lite 1.15
   -- left this line out, so restoring the minimized menu bar showed none
   -- of the windows minimizing it had hidden (the Tools palette, the
   -- Inspector and the user's stacks stayed hidden: LittleNemo,
   -- openxtalk.org p=27793). unIconifyStack empties it once it has shown
   -- them, so a later call (mbCheckMacUp, after a drag) shows nothing
   set the cREVMaxList of stack "revMenuBar" to tMaxList
   if the backDrop is not "none" then put the backDrop into gREVBackDropRestore
   set the backDrop to "none"
   mbHideWhileIconic
   unlock messages
   if the platform is "MacOS" then
      send "mbHideWhileIconic" to me in 100 milliseconds
      send "mbHideWhileIconic" to me in 300 milliseconds
   end if
end iconifyStack

-- OXT-Beyond: while the menu bar is minimized, the windows iconifyStack hid
-- stay hidden (see iconifyStack); nothing once it is restored, which
-- empties the list
on mbHideWhileIconic
   if not the iconic of stack "revMenubar" then exit mbHideWhileIconic
   local tStack
   lock messages
   repeat for each line tStack in the cREVMaxList of stack "revMenuBar"
      if tStack is "revMenuBar" or there is not a stack tStack then next repeat
      if the visible of stack tStack then hide stack tStack
   end repeat
   unlock messages
end mbHideWhileIconic

################################################################################

on oxtMenubarMenuPick pWhich
   -- OXT-Beyond: a menu item chosen while the IDE is minimized brings the
   -- IDE back first, as the Mac's Hide does. On a Mac the menu bar stays at
   -- the top of the screen while the IDE is minimized, and its items (and
   -- their keyboard shortcuts) worked on windows that stayed hidden: a new
   -- or opened stack came up with no Tools palette or Inspector (bwmilby,
   -- openxtalk.org p=27851). Elsewhere the menus are in the minimized
   -- window, so this only comes when a script sends a menuPick
   if the iconic of stack "revMenuBar" then unIconifyStack
   switch the short name of the target
      case "File"
         oxtMenubarFileMenuPick pWhich
         break
      case "Edit"
         oxtMenubarEditMenuPick pWhich
         break
      case "Tools"
         oxtMenubarToolsMenuPick pWhich
         break
      case "Object"
         oxtMenubarObjectMenuPick pWhich
         break
      case "Text"
         oxtMenubarTextMenuPick pWhich
         break
      case "Development"
         oxtMenubarDevelopmentMenuPick pWhich
         break
      case "View"
         oxtMenubarViewMenuPick pWhich
         break
      case "Window"
         oxtMenubarWindowMenuPick pWhich
         break
      case "Help"
         oxtMenubarHelpMenuPick pWhich
         break
   end switch
end oxtMenubarMenuPick

on oxtMenubarContextMenuPick pWhich
   oxtMenubarContextMenuPickTarget pWhich, sMenuTarget
end oxtMenubarContextMenuPick

on oxtMenubarContextMenuPickTarget pWhich, pTarget
   local tTargetStack
   put oxtIDEStackOfObject(line 1 of pTarget) into tTargetStack
   set the itemdelimiter to "|"
   switch item 1 of pWhich
      ######## OBJECTS #########
      case "Edit Script"
         oxtIDEEditScriptOfObjects pTarget
         break
      case "Edit Behavior Script"
         oxtIDEEditScriptOfObjects the behavior of pTarget
         break
      case "Property Inspector"
         oxtIDEOpenInspectorForObjects pTarget
         break
      case "Cut"
         oxtIDECutObjects pTarget
         break
      case "Copy"
         oxtIDECopyObjects pTarget
         break
      case "Lock Location"
         oxtIDEToggleLockLocationOfObjects pTarget
         break
      case "Show Documentation"
         oxtIDEGoToObjectAPI pTarget
         break
      case "Show In Project Browser"
         oxtIDEShowInProjectBrowser pTarget
         break
         ######## GRAPHIC SPECIFIC #########
      case "Reshape Graphic"
      case "Reshape Polygon"
         if the editMode of pTarget is "polygon" then set the editMode of pTarget to "none" -- or empty?
         else set the editMode of pTarget to "polygon"
         break
      case "Copy as SVG Path"
         oxtOXTIDEGraphicPointsToSVGPath pTarget
         break
         ######## GROUP SPECIFIC #########
      case "Edit Group"
         oxtIDEEditGroup pTarget
         break
      case "Ungroup"
         oxtIDEUngroup pTarget
         break
      case "Paste into Group"
         oxtIDEPasteIntoGroup pTarget
         break
      case "Clear"
         oxtIDEActionClearObjects pTarget
         break
         ######## IMAGE SPECIFIC #########
      case "Paint Tools"
         oxtIDETogglePaintAndDrawTools
         break
      case "Launch Editor"
         oxtIDEEditImage pTarget
         break
      case "Magnify"
         oxtIDEToggleMagnifyOfImage pTarget
         break
      case "Make Original Size"
         oxtIDEMakeImageOriginalSize pTarget
         break
      case "Convert to Graphics"
         local tGraphics
         put oxtIDEConvertDrawingToGraphics(pTarget) into tGraphics
         if the result is not empty then
            answer error "Could not convert the image to graphics:" && the result
         else if tGraphics is not empty then
            select tGraphics
         end if
         break
         ######## FIELD SPECIFIC #########
      case "Paste Text"
         oxtIDEActionPasteTextIntoField pTarget
         break
      case "Lock Text"
         oxtIDEToggleLockTextOfField pTarget
         break
      case "Can Receive Keyboard Focus"
         oxtIDEToggleTraversalOnOfField pTarget
         break
         ######## PLAYER SPECIFIC #########
      case "Play"
         oxtIDEStartPlayingPlayer pTarget
         break
      case "Stop"
         oxtIDEStopPlayingPlayer pTarget
         break
      case "Pause"
         revIDETogglePauseOfPlayer
         break
         ######## MENU SPECIFIC #########
      case "TopLevel Panel Stack"
         toplevel the menuname of pTarget
         break
         ######## STACK SPECIFIC ########
      case "New Card"
         oxtIDEActionNewCard
         break
      case "Clone Card"
         oxtIDEDuplicateCard
         break
      case "Delete Card"
         if word 1 of pTarget is "stack" then oxtIDEActionDeleteCard
         else oxtIDEDeleteCard pTarget
         break
      case "Save"
         oxtIDESaveStack tTargetStack
         break
      case "Paste Objects"
         oxtIDEPasteOntoStack tTargetStack
         break
      case "Stack Mode"
         oxtIDESetModeOfStack tTargetStack, item 2 of pWhich
         break
      case "New Substack"
         oxtIDENewSubstackOfStack the short name of tTargetStack
         break
      case "Close And Remove From Memory"
         oxtIDECloseStack tTargetStack, true
         break
      case "Delete Substack"
         oxtIDEDeleteSubstack tTargetStack
         break
      case "Standalone Application Settings..."
         oxtIDEStandaloneSettingsForStack tTargetStack
         break
      case "Save As Standalone Application..."
         oxtIDESaveAsStandalone tTargetStack
         break
      case "Start Profiling Scripts"
         scriptprofilerStartProfiler the short name of tTargetStack
         break
      case "Stop Profiling Scripts..."
         scriptprofilerStopProfiler
         break
         ######## MULTI OBJECT SPECIFIC #########
      case "Align"
         oxtIDEAlignControls pTarget, item 2 of pWhich
         break
      case "Send Message"
         oxtIDESendMessageToObject item 2 of pWhich, pTarget
         break
      case "Group"
         oxtIDEGroupObjects pTarget
         if the result is empty and exists(it) then select it
         else beep
         break
         ######### SUBMENUS ########
      case "Card"
         oxtMenubarContextMenuPickTarget item 2 to 3 of pWhich, the long id of this card of tTargetStack
         break
      case "Stack"
         oxtMenubarContextMenuPickTarget item 2 to 3 of pWhich, tTargetStack
         break
      default
         break
   end switch
end oxtMenubarContextMenuPickTarget

######## FILE MENU ##########
on oxtMenubarFileMenuPick pWhich
   switch pWhich
      case "New Substack"
         oxtIDENewSubstack the long id of the topStack
         break
      case "Open Stack..."
         oxtIDEActionOpenStack
         send "generateThumbOfStack" to stack "revIDElibrary"
         break
      case "Close"
         oxtIDECloseStack the long id of the topStack, false
         break
      case "Close and Remove From Memory"
         oxtIDECloseStack the long id of the topStack, true
         break
      case "Save"
         oxtIDESaveStack the long id of the topStack
         break
      case "Save As..."
         oxtIDEActionSaveStackAs the long id of the topStack
         break
      -- OXT-Beyond: in the web IDE only (oxtWebIDEMenu)
      case "Download Stack"
         oxtWebIDEDownloadStack the long id of the topStack
         break
      case "Download Stack To..."
         oxtWebIDEDownloadStackTo the long id of the topStack
         break
      case "Save As Standalone Application..."
         oxtIDESaveAsStandalone the long id of the topStack
         break
      case "Standalone Application Settings..."
         oxtIDEStandaloneSettingsForStack the long id of the topStack
         break
      -- OXT-Beyond Experimental: Beyond Remote's Deploy to Server
      case "Deploy to Server (Experimental)..."
         oxtMenubarDeployToServer
         break
      -- OXT-Beyond: packs the stack for the OXT Community Stacks
      case "Share Stack..."
         oxtIDEActionShareStack the long id of the topStack
         break
      -- OXT-Beyond: the gallery of stacks that people share
      case "Community Stacks..."
         oxtIDEActionCommunityStacks
         break
      case "Move Substack to File..."
         oxtIDEMoveSubstackToFile the long id of the topStack
         break
      case "Revert To Saved..."
         oxtIDERevertToSavedStack the long id of the topStack
         break
      case "Page Setup..."
         oxtIDEPrintPageSetup
         break
      case "Print Card..."
         oxtIDEPrintCurrentCard
         break
      case "Print Field..."
         oxtIDEPrintField the long ID of the selectedobject
         break
      case "Quit"
      case "Exit"
         oxtIDEQuit
         break
      default
         set the itemDel to "|"
         local tType
         switch item 1 of pWhich
            case "New Stack"
               local tStackType
               put item 2 of pWhich into tStackType
               if tStackType is "Script Only Stack" then oxtIDEActionNewScriptOnlyStack
               else if tStackType is "Default Size" then
                  oxtIDEActionNewMainstack "Default Size"  --pm 21-9, need method to set default stack size in preferences
               else oxtIDEActionNewMainstack tStackType
               break
            case "Open Recent File"
               local tRecentStack
               put item 2 of pWhich into tRecentStack
               if tRecentStack is kClearRecentFiles then
                  oxtIDESetPreference "cRecentStackPaths", empty
                  ideMessageSend "ideRecentFilesChanged"
               else oxtIDEOpenStack tRecentStack
               break
            -- OXT-Beyond: in the web IDE only (oxtWebIDEMenu)
            case "Download File"
               oxtWebIDEDownloadFile item 2 of pWhich
               break
            case "Import Stack"
               if item 2 of pWhich is "hypercard" then oxtIDEActionImportHyperCardStack
               if item 2 of pWhich is "hypercardscripts" then
                  oxtIDESetPreference "cHyperCardFixScripts", (oxtIDEGetPreference("cHyperCardFixScripts") is false)
               end if
               if item 2 of pWhich is "hypercardorder" then
                  oxtIDESetPreference "cHyperCardMessageOrder", (oxtIDEGetPreference("cHyperCardMessageOrder") is false)
               end if
               if item 2 of pWhich is "hypercardlook" then
                  oxtIDESetPreference "cHyperCardClassicLook", (oxtIDEGetPreference("cHyperCardClassicLook") is false)
               end if
               if item 2 of pWhich is "hypercardfonts" then
                  oxtIDESetPreference "cHyperCardMacFonts", (oxtIDEGetPreference("cHyperCardMacFonts") is false)
               end if
               if item 2 of pWhich is "hypercardsummary" then
                  oxtIDESetPreference "cHyperCardImportSummary", (oxtIDEGetPreference("cHyperCardImportSummary") is false)
               end if
               break
            case "Browse Recent Files..."
               choose browse tool
               open stack "RecentStacksAsGallery" of stack "revPreferencesGUI"
               set the backgroundColor of btn "test" of cd 1 of stack "RecentStacksAsGallery" to "green"
               send "mouseDown" to button "test" of card 1 of stack "RecentStacksAsGallery"               
               break
            case "Import As Control"
               put item 2 of pWhich into tType
               switch tType
                  case "image"
                  case "audio"
                  case "video"
                  case "text"
                  case "graph"
                     oxtIDEActionImportControl tType
                     break
                  case "Snapshot of Screen"
                     oxtIDEImportSnapshot "screen"
                     break
                  case "Snapshot of Selected Object"
                     oxtIDEImportSnapshot "object", the selobj
                     break
                  case "image folder"
                  case "audio folder"
                  case "video folder"
                  case "text folder"
                     oxtIDEActionImportControlFromFolder word 1 of tType
                     break
               end switch
               break
            case "New Referenced Control"
               put item 2 of pWhich into tType
               switch tType
                  case "image"
                  case "video"
                     oxtIDEActionImportControl tType, true
                     break
                  case "image folder"
                  case "video folder"
                     oxtIDEActionImportControlFromFolder word 1 of tType, true
                     break
               end switch
         end switch
   end switch
end oxtMenubarFileMenuPick

-- OXT-Beyond Experimental: File > Deploy to Server (Experimental)...
-- opens Beyond Remote's Deploy window (tools/remote/ide/
-- remote-deploy.livecodescript), which writes the server half of an
-- application, its page and the web server's settings into a folder to
-- copy to a server. The package carries Beyond Remote's kit in
-- Toolset/remote-kit (tools/oxt/package.py, REMOTE_KIT), with the window
-- in its ide folder, and the window then fills in the kit it sits in; in
-- a checkout it is the window of tools/remote/ide, and the user chooses a
-- kit. Modeless, so that its buttons work whatever tool is chosen.
private command oxtMenubarDeployToServer
   local tFile, tError
   put oxtMenubarDeployToServerFile() into tFile
   if tFile is empty then
      answer error "Deploy to Server is missing from this copy of OXT-Beyond." with "OK"
      exit oxtMenubarDeployToServer
   end if
   try
      modeless stack tFile
   catch tError
      answer error "The Deploy to Server window could not open." with "OK"
   end try
end oxtMenubarDeployToServer

-- OXT-Beyond Experimental: the Deploy window's file: in the package's
-- kit, else in the checkout the IDE runs from (ide/Toolset is two
-- folders below the checkout's top), else empty
function oxtMenubarDeployToServerFile
   local tToolset, tFile
   put oxtIDESpecialFolderPath("Toolset") into tToolset
   replace "\" with "/" in tToolset
   put tToolset & "/remote-kit/ide/remote-deploy.livecodescript" into tFile
   if there is a file tFile then return tFile
   set the itemDelimiter to "/"
   if the number of items of tToolset > 2 then
      put item 1 to -3 of tToolset & "/tools/remote/ide/remote-deploy.livecodescript" into tFile
      if there is a file tFile then return tFile
   end if
   return empty
end oxtMenubarDeployToServerFile

on oxtMenubarEditMenuPick pWhich
   switch pWhich
      case "Undo"
         oxtIDEUndo
         break
      case "Cut Object(s)"
      case "Cut Objects"
      case "Cut Card"
      case "Cut"
      case "Cut Text"
      case "Cut Image Selection"
         oxtIDECut
         break
      case "Copy Objects"
      case "Copy Object(s)"
      case "Copy Card"
      case "Copy"
      case "Copy Text"
      case "Copy Image Selection"
         oxtIDECopy
         break
      case "Paste"
      case "Paste Object(s)"
      case "Paste Objects"
      case "Paste Text"
      case "Paste Image"
         oxtIDEPaste
         break
      case "Paste Unformatted"
         oxtIDEActionPasteUnformatted
         break
      case "Clear Objects"
      case "Clear Card"
      case "Clear"
      case "Clear Text"
      case "Clear Image Selection"
         oxtIDEActionClear
         break
      case "Deselect All"
         oxtIDEDeselectAll
         break
      case "Select All"
         oxtIDESelectAll
         break
      case "Invert Selection"
         oxtIDEInvertObjectSelection
         break
      case "Duplicate"
      case "Duplicate Objects"
         oxtIDEActionDuplicate
         break
      case "Replicate..."
         mbOpenReplicate
         break
      case "Duplicate Card"
         oxtIDEDuplicateCard
         break
      case "Select Grouped Controls"
      case "Intersected Selections"
         oxtIDEToggle pWhich
         break
      case "Preferences"
         oxtIDEOpenPalette "preferences"
         break
      case "Find and Replace..."
         oxtIDEOpenPalette "search"
         break
   end switch
end oxtMenubarEditMenuPick

on oxtMenubarToolsMenuPick pWhich
   switch pWhich
      case "Tools Palette"
         oxtIDETogglePalette "tools"
         break
      case "Browse Tool"
         oxtIDEChooseBrowseTool
         break
      case "Pointer Tool"
         oxtIDEChoosePointerTool
         break
      case "paint and draw tools"
         -- OXT-Beyond: the modern Tools palette keeps its own sections
         if oxtIDEGetPreference("revTools_look") is not "classic" and there is a stack "revTools" then
            dispatch "tmToggleSection" to stack "revTools" with "paint"
         else
            oxtIDETogglePaintAndDrawTools
         end if
         break
      case "Modern Tools Palette"
         -- the palette follows the preference (idePreferenceChanged); the
         -- modern look is the default, with the preference still empty
         if oxtIDEGetPreference("revTools_look") is not "classic" then
            oxtIDESetPreference "revTools_look", "classic"
         else
            oxtIDESetPreference "revTools_look", "modern"
         end if
         break
      case "Menu Builder"
      case "Message Box"
      case "Project Browser"
      case "Extension Manager"
      case "Extension Builder"
         oxtIDETogglePalette pWhich
         break
      case "Components..."
         -- OXT-Beyond Experimental: the window of the components a Core
         -- download leaves out
         try
            oxtComponentsShow "runtimes"
         end try
         break
      case "Application Browser"
         -- shown, it closes, as the other palettes of this menu do; else it
         -- opens as Development > Plugins opens it
         if oxtMenubarAppBrowserIsOpen() then
            -- (close stack sends no closeStackRequest, where the plugin
            -- keeps the stacks the user opened in its tree for next time
            -- (oxtAppBrowserFinalise), so it is run here, as its window's
            -- close box runs it)
            local tBrowser
            put oxtIDEAppBrowserStack() into tBrowser
            try
               dispatch "revAppBrowserFinalise" to stack tBrowser
            end try
            close stack tBrowser
         else if "App Browser" is among the keys of oxtIDEPlugins() then
            oxtIDEOpenPlugin "App Browser"
         end if
         break
   end switch
end oxtMenubarToolsMenuPick

-- OXT-Beyond: whether the Application Browser is open and shown, for the
-- check beside Tools > Application Browser
function oxtMenubarAppBrowserIsOpen
   local tBrowser
   put oxtIDEAppBrowserStack() into tBrowser
   if tBrowser is empty then return false
   return the visible of stack tBrowser and the mode of stack tBrowser is not 0
end oxtMenubarAppBrowserIsOpen

on oxtMenubarObjectMenuPick pWhich
   set the itemdelimiter to "|"
   switch item 1 of pWhich
      case "Copy Graphics as SVG Paths"
         oxtOXTIDEGraphicPointsToSVGPath the selobjs
         break
      case "Convert SVG Image to Graphics"
         -- as the image's right-click menu does (oxtMenubarContextMenuPick)
         local tDrawingImage, tConverted
         put line 1 of the selobj into tDrawingImage
         if not oxtIDEImageIsDrawing(tDrawingImage) then break
         put oxtIDEConvertDrawingToGraphics(tDrawingImage) into tConverted
         if the result is not empty then
            answer error "Could not convert the image to graphics:" && the result
         else if tConverted is not empty then
            select tConverted
         end if
         break
      case "Reshape Graphic"
         oxtIDEToggleReshapeGraphic
         break
      case "New Card"
         oxtIDEActionNewCard
         break
      case "Clone Card"
         oxtIDEDuplicateCard
         break
      case "Delete Card"
         oxtIDEActionDeleteCard
         break
      case "Object Inspector"
         oxtIDEActionInspectObjects
         break
      case "Card Inspector"
         oxtIDEActionInspectCard
         break
      case "Stack Inspector"
         oxtIDEActionInspectStack
         break
      case "Object Script"
         oxtIDEActionEditScriptOfObjects
         break
      case "Card Script"
         oxtIDEActionEditScriptOfCard
         break
      case "Stack Script"
         oxtIDEEditScriptOfObjects the long ID of the topstack
         break
      case "New Control"
      case "New Widget"
         oxtIDEActionCreateObject item 2 of pWhich
         break
      case "Place Group On Card"
         oxtIDEPlaceGroupOnCard item 2 of pWhich
         break
      case "Remove Group From Card"
         oxtIDEActionRemoveGroupFromCard
         break
      case "Send to Back"
         oxtIDEActionSendToBack
         break
      case "Move Backward"
         oxtIDEActionMoveBackward
         break
      case "Move Forward"
         oxtIDEActionMoveForward
         break
      case "Bring to Front"
         oxtIDEActionBringToFront
         break
      case "Group Selected"
         oxtIDEActionGroupObjects
         break
      case "Edit Group"
         oxtIDEActionEditGroup
         break
      case "Stop Editing Group"
         oxtIDEStopEditingGroup
         break
      case "Ungroup Selected"
         oxtIDEActionUngroup
         break
      case "Unlock and Remove Effects"
         oxtIDEActionUnlock
         break
      case "Flip Image"
         oxtIDEActionFlipImage item 2 of pWhich
         break
      case "Flip Graphic"
         oxtIDEActionFlipGraphic item 2 of pWhich
         break
      case "Rotate Image"
         if item 2 of pWhich is "By" then oxtIDEActionRotateImageBy
         else oxtIDEActionRotateImage item 2 of pWhich
         break
      case "Rotate Graphic"
         if item 2 of pWhich is "By" then oxtIDEActionRotateGraphicBy
         else oxtIDEActionRotateGraphic item 2 of pWhich
         break
      case "Align Selected Controls"
         if item 2 of pWhich begins with "Distribute Objects" then
            oxtIDEActionDistributeControls item 2 of pWhich is "Distribute Objects Horizontally...", item 3 of pWhich
         else oxtIDEActionAlign item 2 of pWhich
         break
   end switch
end oxtMenubarObjectMenuPick

on oxtMenubarTextMenuPick pWhich
   local tPickedItem, tPickedParams  --tPickedItem could have params
   set the itemdel to "|"
   if the number of items of pWhich > 1 then
      put toLower(item 2 to -1 of pWhich) into tPickedParams
      put toLower(item 1 of pWhich) into tPickedItem
   else put pWhich into tPickedItem
   if tPickedItem is "font" then  --tp 24-11, recent fonts list, pt2 in stack "revidelibrary" (oxtIDESetTextFont)
      if tPickedParams is "Rebuild Font Menu" then
         set cursor to busy
         setupTextMenu  --force updating font menu
         exit oxtMenubarTextMenuPick  --don't go further along message path
      end if
      if tPickedParams is "Clear Recent Fonts List" then
         set cursor to busy
         set the cFreqFonts of this stack to empty
         set the cRecentFontsList of stack "revPreferences" to empty  --clear it from prefs
         setupTextMenu  --force updating font menu
         exit oxtMenubarTextMenuPick  --don't go further along message path
      end if
   end if
   switch tPickedItem
      case "plain"
         oxtIDEStyleTextPlain
         break
      case "bold"
         oxtIDEStyleTextBold
         break
      case "italic"
         oxtIDEStyleTextItalic
         break
      case "underline"
         oxtIDEStyleTextUnderline
         break
      case "strikeout"
         oxtIDEStyleTextStrikeOut
         break
      case "box"
         oxtIDEStyleTextBox
         break
      case "link"
         oxtIDEStyleTextLink
         break
      case "3d box"
         oxtIDEStyleText3DBox
         break
      case "subscript"
         oxtIDEStyleTextSubscript
         break
      case "superscript"
         oxtIDEStyleTextSuperscript
         break
      case "font"
         oxtIDESetTextFont tPickedParams
         break
      case "size"
         oxtIDESetTextSize tPickedParams
         break
      case "color"
         oxtIDESetTextColor tPickedParams
         break
      case "align"
         oxtIDESetTextAlign tPickedParams
         break
   end switch
end oxtMenubarTextMenuPick

local lRestore  --script local
on oxtMenubarDevelopmentMenuPick pWhich
   local tWhich
   set the itemDelimiter to "|"
   put item 1 of pWhich into tWhich
   switch tWhich
      case "Message Watcher"
         oxtIDEOpenPalette "message watcher"
         break
      case "Clear All Breakpoints"
         oxtIDEActionClearAllBreakpoints
         break
      case "Script Debug Mode"
      case "Suppress Messages"
      case "Suppress Errors"
         oxtIDEToggle tWhich
         break
      case "Suspend Development Tools"
         oxtIDESuspendDevelopmentTools
         break
      case "Simulate"
         oxtIDEActionTest
         break
      case "Simulator Version"
         oxtIDESetTestTarget item 2 of pWhich
         break
      case "Object Library"
         go cd 1 of stack "revImageLibrary" as modeless
         lock messages
         set the menuHistory of btn "tabs" of stack "RevImageLibrary" to "1"
         unlock messages
         break
      case "Image Library"
         go cd 2 of stack "revImageLibrary" as modeless
         lock messages
         set the menuHistory of btn "tabs" of stack "RevImageLibrary" to "2"
         unlock messages
         break
      case "SVG Glyph Browser"
         open stack "revSVGGlyphsBrowser" as palette
         lock messages
         unlock messages
         break
      case "Color Swatches"
         open stack "revColorSwatches" as palette
         lock messages
         unlock messages
         break
      case "Plugins"
         local tPicked
         set the itemDel to "|"
         put item 2 of pWhich into tPicked
         switch tPicked
            case "Plugin Settings"
               oxtIDEOpenPalette "plugin preferences"
               break
            case "xTalk Assistant"
               -- OXT-Beyond: see oxtMenubarDevelopmentMenu
               if there is a stack "org.openxtalk.plugin.xtalkassistant" then
                  dispatch "xtalkAssistantMenuPick" to stack "org.openxtalk.plugin.xtalkassistant"
               end if
               break
            case "xTalk MCP Bridge"
               -- OXT-Beyond: see oxtMenubarDevelopmentMenu
               if there is a stack "org.openxtalk.plugin.mcpbridge" then
                  dispatch "mcpBridgeMenuPick" to stack "org.openxtalk.plugin.mcpbridge"
               end if
               break
            case "xTalk Chat"
               -- OXT-Beyond: see oxtMenubarDevelopmentMenu
               if there is a stack "org.openxtalk.plugin.xtalkchat" then
                  dispatch "xtalkChatMenuPick" to stack "org.openxtalk.plugin.xtalkchat"
               end if
               break
            default  --plugin selected
               oxtIDEOpenPlugin tPicked
               break
         end switch
         break
      case "Start Profiling Scripts"
         scriptprofilerStartProfiler the short name of the topStack
         break
      case "Stop Profiling Scripts..."
         scriptprofilerStopProfiler
         break
   end switch
end oxtMenubarDevelopmentMenuPick

on oxtMenubarViewMenuPick pWhich
   -- OXT-Beyond Experimental: a colour for the IDE
   if pWhich begins with "IDE Color|" then
      oxtMenubarColorPick char 11 to -1 of pWhich
      exit oxtMenubarViewMenuPick
   end if
   switch pWhich
      case "Show IDE Stacks In Lists"
      case "Show Invisible Objects"
      case "Rulers"
      case "Layout Guides"
      case "Backdrop"
      case "Grid"
         oxtIDEToggle pWhich
         break
      case "Go First"
         oxtIDEGoCard "first"
         break
      case "Go Prev"
         oxtIDEGoCard "prev"
         break
      case "Go Next"
         oxtIDEGoCard "next"
         break
      case "Go Last"
         oxtIDEGoCard "last"
         break
      case "Go Recent"
         oxtIDEGoCard "recent"
         break
      case "Card Navigator"
         dispatch "mbNavigatorPick" to this stack  --custom prop
         break
      case "Toolbar Text"
      case "Toolbar Icons"
         mbSetIconsAndText pWhich
         break
      case "Refresh Toolbar"
         layoutMenu
         break
      case "Modern Toolbar"
         -- the toolbar follows the preference (idePreferenceChanged); the
         -- modern look is the default, with the preference still empty
         if oxtMenubarIsModern() then
            oxtIDESetPreference "revMenubar_look", "classic"
         else
            oxtIDESetPreference "revMenubar_look", "modern"
         end if
         break
      case "Palettes"
         oxtIDETogglePaletteView
         break
      case "Appearance|Default"
         mbSetThemeDefault
         break
      case "Appearance|Dark mode"
         mbSetThemeDark
         break
      case "Appearance|Light mode"
         mbSetThemeLight
         break
      case "Appearance|Theme Preferences"
         mbOpenThemePrefs
         break
      case "Appearance|Ignore default IDE theme in this stack"
         mbIgnoreThemingInThisStack
         break
   end switch
end oxtMenubarViewMenuPick

command mbSetIconsAndText pWhich
   lock screen  --tp 24-11, hide toolbar redraw
   oxtIDEToggleToolbar pWhich
   mbAdjustWindowSize
   unlock screen
end mbSetIconsAndText

on oxtMenubarWindowMenuPick pWhich
   if pWhich is "Send Window To Back" then oxtIDESendCurrentWindowToBack
   else oxtIDESendWindowToFront pWhich
end oxtMenubarWindowMenuPick

on oxtMenubarHelpMenuPick pWhich
   set the itemDel to "|"
   local tPick
   put item 1 of pWhich into tPick
   switch tPick
      -- OXT-Beyond: Home, the IDE's welcome stack
      case "Welcome to OXT-Beyond"
         if oxtEnvironmentIsWeb() then
            oxtWebIDEShowHome
         else
            send "mbOpenHome" to this stack
         end if
         break
      case "Dictionary"
         if the shiftkey is down then oxtIDEDocumentationLoad "API", "Script"
         else if the shiftkey is up then send "mbNewDictionaryDisplay" to this stack 
         break
      case "Dictionary Online"
         send "mbOpenOnlineDict" to this stack
         break
      case "About"
         send "mbOpenAbout" to this stack
         break
      case "User Guide PDF"
         oxtIDELaunchResource "User Guide"
         break
      case "Examples"
      case "Demos"
         send "mbOpenDemos" to this stack
         break
      case "Forums"
         oxtIDELaunchResource tPick
         break
      case "Guides"
         send "mbOpenAllGuides" to this stack
         break
      case "Update"
         oxtIDECheckForUpdates
         break
      case "User Guide PDF"
         oxtIDELaunchResource "User Guide"
         break
      case "Data Grid Guide PDF"
         oxtIDELaunchResource "Data Grid Guide"
         break
      case "How-to"
      case "Lessons"
         send "mbOpenNewGuides" to this stack  --tp 23-1, changed to open lessons
         break
      case "xTalk Academy"
         send "mbOpenAcademy" to this stack
         break
      case "Release Notes"
         send "tOpenReleaseNotes" to card "Automatic Updates" of stack "revPreferencesGUI"
         break
      case "Check For Updates"
         mbCheckForUpdatesPreference
         break
   end switch
end oxtMenubarHelpMenuPick

on mbCheckForUpdatesPreference
   -- OXT-Beyond: check this project's GitHub Releases (oxtBeyondUpdater
   -- library) instead of opening OpenXTalk Lite's updater stack.
   oxtMenubarCallUpdater "oxtBeyondCheckForUpdates", true
end mbCheckForUpdatesPreference

-- OXT-Beyond: the automatic update check, sent by mbIDEGetBuildVersion once the
-- IDE has loaded. The library does nothing unless the preference is on.
on oxtMenubarAutoCheckForUpdates
   oxtMenubarCallUpdater "oxtBeyondAutoCheckForUpdates"
end oxtMenubarAutoCheckForUpdates

private command oxtMenubarCallUpdater pHandler, pParam
   try
      if pParam is empty then
         dispatch pHandler to stack "oxtBeyondUpdater"
      else
         dispatch pHandler to stack "oxtBeyondUpdater" with pParam
      end if
   catch tError
      if pParam is true then
         answer warning "The update check is not available (" & tError & ")."
      end if
   end try
end oxtMenubarCallUpdater

################################################################################
--tp 24-2, additions & fixes

on mbCheckUbuntuWindowBug
   exit mbCheckUbuntuWindowBug  --tp 24-1, 'window juggling' fix under Ubuntu now in frontscriptslibrary
end mbCheckUbuntuWindowBug

on mbNewDictionaryDisplay
   if the cDictionaryDisplayMethod of stack "revPreferences" is false then
      oxtIDEDocumentationLoad "API", "Script"  --old method using browser
   else  --new method to display dictionary
      local tnopeFolder, tQuickDict, tNewDict
      put specialFolderPath("engine") into tnopeFolder
      if the platform contains "mac" then  --mac path
         set the itemdelimiter to "/"
         delete last item of tnopeFolder
         put tnopeFolder & "/Tools" into tnopeFolder
      end if
      if the cQuickDictionary of stack "revPreferences" is true then  --quick dictionary instead
         put (tnopeFolder & "/Plugins/Quick Dictionary.livecode") into tQuickDict
         open stack (tQuickDict) as modeless
      else
         put (tnopeFolder & "/Documentation/html_viewer/resources/data/api/oxt_dictionary.oxtstack") into tNewDict
         mbFullyCloseStack "Quick Dictionary"  --close if open
         open stack (tNewDict) as modeless
      end if
   end if
end mbNewDictionaryDisplay

on mbFullyCloseStack pStackName, pDelay
   local tStackToClose
   put pStackName into tStackToClose  --pStackName is short form
   if there is a stack (tStackToClose) then
      set the destroystack of stack (tStackToClose) to true  --remove from memory
      close stack (tStackToClose)
      if isNumber(pDelay) then wait pDelay seconds
   end if
end mbFullyCloseStack

on mbMakeDragHandle  --tp 24-2, topleft draggable area of the revMenubar
   set the left of group "toolbar" of stack "revMenubar" to the left of stack "revMenubar" +12  --position 12 px left
   set the cantmodify of stack "revMenubar" to false
   if there is no graphic "draghandle" of card 1 of this stack then create graphic "draghandle" in card 1 of this stack 
   set the linesize of graphic "draghandle" to "0"
   set the width of graphic "draghandle" to "13"  --13 px wide
   set the opaque of graphic "draghandle" to true
   if the platform contains "mac" then
      set the height of graphic "draghandle" to "47"  --mac modify
      set the bottom of graphic "draghandle" of stack "revMenubar" to "47"
      set the left of graphic "draghandle" of stack "revMenubar" to "-1"
      set the top of graphic "draghandle" of stack "revMenubar" to "0"
   else
      set the height of graphic "draghandle" of stack "revMenubar" to the height of stack "revMenubar"
      set the topleft of graphic "draghandle" of stack "revMenubar" to 0, the bottom of group "revMenuBar" of stack "revMenubar" stack "revMenubar" -1
   end if	
   set the backgroundPattern of graphic "draghandle" of stack "revMenubar" to the id of image "dragbar" of cd "Appearance" of wd "revPreferencesGUI"
   set the blendlevel of graphic "draghandle" of stack "revMenubar" to "0"
   set the ink of graphic "draghandle" of stack "revMenubar" to "srcCopy"
   -------------------------------------------------------------------
   local tNewDragScript
   put "local sgDragging, sgLeftOffset, sgTopOffset" & return &¬
   "on mouseDown" & return &¬
   "	put item 1 of the mouseLoc into sgLeftOffset" & return &¬
   "	put item 2 of the mouseLoc into sgTopOffset" & return &¬
   "	put true into sgDragging" & return &¬
   "end mouseDown" & return &¬
   "on mouseMove" & return &¬
   "	lock screen" & return &¬
   "	if sgDragging is true then" & return &¬
   "		set the left of this stack to item 1 of globalloc(the mouseLoc) - sgLeftOffset -1" & return &¬
   "		set the top of this stack to item 2 of globalloc(the mouseLoc) - sgTopOffset" & return &¬
   "           send " & QUOTE & "mbShowOffsets" & QUOTE & " to me" & return &¬
   "	end if" & return &¬
   "   	if the mouse is up then" & return &¬
   "      send " & QUOTE & "mouseLeave" & QUOTE & " to me" & return &¬
   "      put false into sgDragging" & return &¬
   "   end if" & return &¬
   "	unlock screen" & return &¬
   "end mouseMove" & return &¬
   "on mouseRelease" & return &¬
   "   	put false into sgDragging" & return &¬
   "   send " & QUOTE & "mbShowOffsets" & QUOTE & " to stack " & QUOTE & "revMenuBar" & QUOTE & return &¬
   "end mouseRelease" & return &¬
   "on mouseLeave" & return &¬
   "   	put false into sgDragging" & return &¬
   "   send " & QUOTE & "mbShowOffsets" & QUOTE & " to stack " & QUOTE & "revMenuBar" & QUOTE & return &¬
   "   send " & QUOTE & "mbSetOffsets" & QUOTE & " to stack " & QUOTE & "revMenuBar" & QUOTE & return &¬
   "end mouseLeave"  into tNewDragScript
   set the script of graphic "draghandle" to tNewDragScript
   -------------------------------------------------------------------
   set the cantmodify of stack "revMenubar" to true
end mbMakeDragHandle

on mbAdjustWindowSize
   if the cMakeRevMenuBarDraggable of stack "revPreferences" is false then
      set the left of  group "toolbar" of wd "revMenubar" to "0"  --tp 23-11, move toolbar left if no drag handle
      if there is a graphic "draghandle" of card 1 of this stack then 
         hide graphic "draghandle" of cd 1 of this stack
      end if
   else
      if there is no graphic "draghandle" of card 1 of this stack then mbMakeDragHandle
      set the left of  group "toolbar" of wd "revMenubar" to "12"
      if there is a graphic "draghandle" of card 1 of this stack then show graphic "draghandle" of cd 1 of this stack
      if the platform contains "mac" then set the top of graphic "draghandle" of stack "revMenubar" to "0"
   end if
   --tp 23-12, hide unnecessary btns
   if there is a cd btn "Resources" of card 1 of wd "revMenuBar" then hide cd btn "Resources" of cd 1 of wd "revMenuBar"
   if there is a cd btn "Tutorials" of card 1 of wd "revMenuBar" then hide cd btn "Tutorials" of card 1 of wd "revMenuBar"
   if there is a cd btn "Test" of card 1 of wd "revMenuBar" then hide cd btn "Test" of card 1 of wd "revMenuBar"
   if there is a cd btn "Sample Stacks" of card 1 of wd "revMenuBar" then  --tp 23-12, change layout
      show cd btn "Sample Stacks" of card 1 of wd "revMenuBar"
      set the left of cd btn "Sample Stacks" of cd 1 of wd "revMenuBar" to the right of cd btn "Dictionary" of cd 1 of wd "revMenubar" +10
   end if
   local tRight  --tp 23-12, shorten size of revMenubar, make "Sample Stacks" last button
   put the right of cd btn "Sample Stacks" of cd 1 of wd "revMenuBar" +10 +(the left of wd "revMenuBar") into tRight 
   set the rect of wd "revMenuBar" to the left of wd "revMenubar",the top of wd "revMenuBar",tRight,the bottom of wd "revMenubar"
   -- OXT-Beyond: in the web IDE the menu bar spans the top of the page
   if oxtEnvironmentIsWeb() then oxtWebIDEFitMenubar
end mbAdjustWindowSize

on mbApplyGridSetting  --tp 23-12, if grid true then set gridSize
   local tGridSzTest
   if the cGrid of stack "revPreferences" is true then
      set the grid to true
      put the cGridSize of stack "revPreferences" into tGridSzTest
      if isNumber(tGridSzTest) then
         set the gridSize to tGridSzTest
      end if
   else set the grid to false
end mbApplyGridSetting

on mbTidyUpStacks  --close stacks no longer needed
   local tCloseTheseStacks, tOldDelim, tCloseCount, tStackToClose
   put "revExtensionBuilder,revExtensionBuilderBehavior,revGeneralPatterns" into tCloseTheseStacks
   put the itemDelimiter into tOldDelim
   set the itemDelimiter to ","
   put "0" into tCloseCount
   repeat the number of items in tCloseTheseStacks
      add 1 to tCloseCount
      put item tCloseCount of tCloseTheseStacks into tStackToClose
      if there is a stack (tStackToClose) then  --close
         set the destroystack of stack (tStackToClose) to true  --remove from memory
         close stack (tStackToClose)
      end if
   end repeat
   set the itemDelimiter to tOldDelim
end mbTidyUpStacks

on mbConditionalDataGrid  --close off datagrid stacks
   if the pendingMessages contains "mbConditionalDataGrid" then exit mbConditionalDataGrid
   local tCloseTheseStacks, tOldDelim, tCloseCount, tStackToClose
   put "revDataGridLibrary" & return &¬
   "revDataGridLibraryBehaviorsActionControlHolderBehavior"  & return &¬
   "revDataGridLibraryBehaviorsColumnGroupButtonBehavior"  & return &¬
   "revDataGridLibraryBehaviorsDataGridButtonBehavior"  & return &¬
   "revDataGridLibraryBehaviorsDefaultColumnButtonBehavior"  & return &¬
   "revDataGridLibraryBehaviorsDefaultHeaderButtonBehavior"  & return &¬
   "revDataGridLibraryBehaviorsDgListMessageCatcherButtonBehavior"  & return &¬
   "revDataGridLibraryBehaviorsDropIndicatorButtonBehavior"  & return &¬
   "revDataGridLibraryBehaviorsFieldEditorButtonBehavior"  & return &¬
   "revDataGridLibraryBehaviorsHeaderButtonBehavior"  & return &¬
   "revDataGridLibraryBehaviorsHeaderMaskButtonBehavior"  & return &¬
   "revDataGridLibraryBehaviorsHorizontalScrollbarButtonBehavior"  & return &¬
   "revDataGridLibraryBehaviorsRowChainedBehavior"  & return &¬
   "revDataGridLibraryBehaviorsSwipeControlHolderBehavior"  & return &¬
   "revDataGridLibraryBehaviorsTrackDragDropButtonBehavior"  & return &¬
   "revDataGridLibraryBehaviorsVerticalScrollbarButtonBehavior" into tCloseTheseStacks
   replace return with "," in tCloseTheseStacks
   put the itemDelimiter into tOldDelim
   set the itemDelimiter to ","
   repeat 2  --double tap
      put "0" into tCloseCount
      repeat the number of items in tCloseTheseStacks
         add 1 to tCloseCount
         put item tCloseCount of tCloseTheseStacks into tStackToClose
         if there is a stack (tStackToClose) then
            set the destroystack of stack (tStackToClose) to true  --remove from memory
            close stack (tStackToClose)
         end if
      end repeat
   end repeat
   set the itemDelimiter to tOldDelim
end mbConditionalDataGrid

on mbOpenNewGuides  --tp 24-12, open user submitted guides
   local tFilePath
   -- OXT-Beyond: the lessons open in Learn (see oxtMenubarOpenLearn)
   if oxtMenubarOpenLearn("lessons") then
      exit mbOpenNewGuides
   end if
   set the itemdelimiter to slash
   put item 1 to -3 of the filename of stack "revMenubar" & "/userguides/userguides.oxtstack" into tFilePath
   open stack tFilePath
end mbOpenNewGuides

on mbOpenAllGuides  --tp 24-12, open 'All Guides' stack
   local tFilePath
   -- OXT-Beyond: the guides open in Learn (see oxtMenubarOpenLearn)
   if oxtMenubarOpenLearn("guides") then
      exit mbOpenAllGuides
   end if
   set the itemdelimiter to slash
   put item 1 to -3 of the filename of stack "revMenubar" & "/userguides/allguides.oxtstack" into tFilePath
   open stack tFilePath
end mbOpenAllGuides

on mbOpenNavigator  --tp 24-12, open 'Navigator' stack
   local tFilePath
   set the itemdelimiter to slash
   put item 1 to -3 of the filename of stack "revMenubar" & slash & "navigatorIDE.oxtstack" into tFilePath
   if the optionkey is down then
      open stack tFilePath
      set the cantmodify of stack tFilePath to false
   else
      palette stack tFilePath
      set the cantmodify of stack tFilePath to true
   end if
   if not (the pendingmessages contains "hNavigatorUpdate") then send "hNavigatorUpdate" to stack tFilePath
end mbOpenNavigator

on mbNavigatorPick
   mbOpenNavigator
end mbNavigatorPick

-- OXT-Beyond: Help > Welcome to OXT-Beyond on the desktop opens Home, the
-- web IDE's welcome stack (palettes/web home), or brings it to the front;
-- the web IDE opens it through revWebIDELibrary. home.livecodescript sends
-- it at startup when the user switched Home's "Show Home at startup" on
on mbOpenHome
   local tPath
   -- (OXT-Beyond Home, the one window of Home, the Academy and Learn)
   if oxtMenubarOpenHub("home") then
      exit mbOpenHome
   end if
   if "revWebHome" is among the lines of the openStacks then
      go stack "revWebHome"
      exit mbOpenHome
   end if
   if there is a stack "revWebHome" then
      modeless stack "revWebHome"
      exit mbOpenHome
   end if
   put oxtIDESpecialFolderPath("Toolset") & "/palettes/web home/revwebhome.livecodescript" into tPath
   if there is a file tPath then
      modeless stack tPath
   end if
end mbOpenHome

on mbOpenAbout  --tp 24-1, open 'About' stack
   local tFilePath
   -- OXT-Beyond: the About window in the look of Home and Learn
   -- (palettes/about); with the Option (Alt) key down, or when it is
   -- missing or fails, the classic window opens as it always did
   if oxtMenubarOpenAbout() then
      exit mbOpenAbout
   end if
   set the itemdelimiter to slash
   put item 1 to -3 of the filename of stack "revMenubar" & slash & "about.oxtstack" into tFilePath
   set the itemdelimiter to ","
   open stack tFilePath
end mbOpenAbout

private function oxtMenubarOpenAbout
   local tPath, tError
   if the optionKey is down then
      return false
   end if
   set the itemDelimiter to slash
   put item 1 to -3 of the filename of stack "revMenubar" & "/about/revabout.livecodescript" into tPath
   set the itemDelimiter to comma
   if there is no file tPath then
      return false
   end if
   try
      dispatch "oxtAboutShow" to stack tPath
   catch tError
      return false
   end try
   return it is "handled"
end oxtMenubarOpenAbout

on mbOpenOnlineDict  --tp 24-1, open online dictionary in default browser
   -- oxtGoURL "https://openxtalk-org.github.io/OpenXTalk_Syntax_Dictionary/" -- relocated to not use github.io
   -- (.io domains are commonly blocked as nuisance domains by various ISPs)
   -- oxtGoURL "https://www.openxtalk.net/oxt/classic-dictionary/api.html"
   -- OXT-Beyond: this IDE's own Dictionary, xTalk Script and xTalk Builder,
   -- on the project's web pages beside the web IDE (tools/pages/
   -- build_dictionary.py makes it from each release's web IDE), instead of
   -- the classic one, which calls itself the LiveCode Dictionary
   -- (richmond62; seth's choice 12A of 2026-10-31)
   oxtGoURL kOnlineDictionaryURL
end mbOpenOnlineDict

on mbOpenUnlock  --tp 07-06-2026, 'Unlock and Remove FX'
   -- come back here
end mbOpenUnlock

on mbOpenDemos  --tp 26-1, open 'Demos' stack
   local tFilePath
   -- OXT-Beyond: the examples open in Home (see oxtMenubarOpenLearn).
   -- The classic 'Demos' stack is no longer installed: when it is there,
   -- Option (Alt) opens it as before.
   if oxtMenubarOpenLearn("examples") then
      exit mbOpenDemos
   end if
   set the itemdelimiter to slash
   put item 1 to -5 of the filename of stack "revMenubar" & slash & "Resources" & slash & "Examples" & slash & "demos.oxtstack" into tFilePath
   set the itemdelimiter to ","
   if there is no file tFilePath then
      get oxtMenubarOpenHub("examples")
      exit mbOpenDemos
   end if
   open stack tFilePath
end mbOpenDemos

-- OXT-Beyond: the xTalk Academy (palettes/academy), a course in coding for
-- beginners, taught in xTalk, with a playground that runs each example and
-- checks each challenge
on mbOpenAcademy
   local tPath
   if oxtMenubarOpenHub("academy") then
      exit mbOpenAcademy
   end if
   set the itemDelimiter to slash
   put item 1 to -3 of the filename of stack "revMenubar" & "/academy/revacademy.livecodescript" into tPath
   set the itemDelimiter to comma
   if there is no file tPath then
      exit mbOpenAcademy
   end if
   dispatch "oxtAcademyShow" to stack tPath
end mbOpenAcademy

-- OXT-Beyond: Learn (palettes/learn) shows the lessons, the guides and the
-- examples, in the look of the web tour, and reads the classic stacks
-- without changing them; it does so in Home (oxtMenubarOpenHub). It opens
-- at pSection ("lessons", "guides" or "examples") and returns true; with
-- the Option (Alt) key down, or when Learn is missing or fails, it
-- returns false and the classic stack opens as it always did.
private function oxtMenubarOpenLearn pSection
   local tPath, tError
   if the optionKey is down then
      return false
   end if
   if oxtMenubarOpenHub(pSection) then
      return true
   end if
   set the itemDelimiter to slash
   put item 1 to -3 of the filename of stack "revMenubar" & "/learn/revlearn.livecodescript" into tPath
   if there is no file tPath then
      return false
   end if
   try
      dispatch "oxtLearnShow" to stack tPath with pSection
   catch tError
      return false
   end try
   return it is "handled"
end oxtMenubarOpenLearn

-- OXT-Beyond Home (palettes/home/revhub.livecodescript): one window for
-- Home's welcome and tour, the xTalk Academy, the how-to lessons, the
-- guides and the examples. Opens it at pPlace (a place, or a name Help
-- used for one: oxtHubPlace) and pPage, and returns true; false when the
-- IDE has no Home, or it failed, and the caller opens what it did before.
function oxtMenubarOpenHub pPlace, pPage
   local tPath, tError
   set the itemDelimiter to slash
   put item 1 to -3 of the filename of stack "revMenubar" & "/home/revhub.livecodescript" into tPath
   set the itemDelimiter to comma
   if there is no file tPath then
      return false
   end if
   try
      dispatch "oxtHubShow" to stack tPath with pPlace, pPage
   catch tError
      return false
   end try
   return it is "handled"
end oxtMenubarOpenHub

on mbWindowDecorations  --tp 24-1, show revmenubar as standard window
   local tOldTop, tOldLeft, tCorrectMacOS
   -- OXT-Beyond: where the bar is now, for the Tools palette below it
   local tOldRect
   put the rect of this stack into tOldRect
   put the top of this stack into tOldTop
   put the left of this stack into tOldLeft
   lock screen
   lock messages
   if the cMakeRevMenuBarStandard of stack "revPreferences" is true then  --floating stack
      set the decorations of stack "revMenubar" to "title,menu,minimize,close"
      if the platform contains "win" then
         if tOldTop < "40" then put "42" into tOldTop
      end if
      if the platform contains "mac" then
         if tOldTop < "180" then 
            put osversion() into tCorrectMacOS
            replace "." with return in tCorrectMacOS
            if word 1 of line 1 of tCorrectMacOS < "11" then put "46" into tOldTop  --compensate for MacOS
            else put "52" into tOldTop  --compensate for MacOS Sonoma+
            -- OXT-Beyond: and with all of its title bar below the Mac's own
            -- menu bar, which is taller than 24 on a MacBook with a camera
            -- notch (#174), as a title bar can be taller than 28 (forum,
            -- bwmilby, rc.6.3: the top of the title bar sat under the menu
            -- bar). The menu bar's bottom is the top of the working
            -- screenRect, and the title bar is what the window's effective
            -- rect has above its rect; where they come to no more than the
            -- place above, it stays
            local tWorkingTop, tTitleBar
            put item 2 of line (the screen of this stack) of the working screenRects into tWorkingTop
            put (the top of this stack) - (item 2 of the effective rect of this stack) into tTitleBar
            if tWorkingTop is a number and tWorkingTop < 60 and tTitleBar is a number and tTitleBar >= 0 \
                  and tTitleBar < 60 and tWorkingTop + tTitleBar > tOldTop then
               put tWorkingTop + tTitleBar into tOldTop
            end if
         end if
      end if
   else  --docked stack
      -- OXT-Beyond: a bar that was in a window (Show the menu bar in a
      -- window, just turned off) is docked from where its window began,
      -- not from where its contents began below the title bar. On Ubuntu
      -- the windowed bar's top is the panel's height and the title bar's
      -- (32 and 37: 69), which is more than the 60 that docks it, so it
      -- stayed 69 down and mbRecordOffsets kept that as the Y adjustment,
      -- for every start after (forum, bwmilby, 0.2.9)
      if not (the decorations of stack "revMenubar" is "") then
         put oxtMenubarTopWithoutTitleBar(tOldTop, item 2 of the effective rect of this stack) into tOldTop
         set the decorations of stack "revMenubar" to ""
      end if
      if tOldTop < "60" then put "0" into tOldTop  -- dock to top of screen if within 60 px
      if tOldLeft < "60" then put "0" into tOldLeft  -- dock to left of screen if within 60 px
      --start allowances for macOS
      if the platform contains "mac" and tOldTop < "140" then
         put osversion() into tCorrectMacOS
         replace "." with return in tCorrectMacOS
         if word 1 of line 1 of tCorrectMacOS < "11" then put "22" into tOldTop  --compensate for MacOS
         else put "24" into tOldTop  --compensate for MacOS Sonoma+
         -- OXT-Beyond: dock below the Mac's own menu bar, which is taller
         -- than 24 on a MacBook with a camera notch (#174). The top of the
         -- working screenRect is its bottom; with the menu bar hidden it is
         -- 0, and the old place stays
         local tWorkingRect, tMacMenuBarBottom
         put line (the screen of this stack) of the working screenRects into tWorkingRect
         put item 2 of tWorkingRect into tMacMenuBarBottom
         if tMacMenuBarBottom is a number and tMacMenuBarBottom > tOldTop and tMacMenuBarBottom < 60 then
            put tMacMenuBarBottom into tOldTop
         end if
         -- OXT-Beyond: a Y set on the Compatibility card of the preferences
         -- (or by dragging the bar there) that is lower than the docked
         -- place is kept. This handler runs at every start and records the
         -- place it chose (mbRecordOffsets below), so it used to put the bar
         -- back at 24 and overwrite the setting with 24 (#174)
         local tSavedTop
         put the cTweakMenuBarT of stack "revPreferences" into tSavedTop
         if the cTweakMenuBarOffset of stack "revPreferences" is true and tSavedTop is an integer \
               and tSavedTop > tOldTop and tSavedTop < 60 then
            put tSavedTop into tOldTop
         end if
      end if
      --end allowances for macOS
   end if
   -- OXT-Beyond: on a Mac, the bar keeps clear of the Dock, as LiveCode's
   -- own menu bar does (it is placed at the top left of the working
   -- screenRect, setMenuProperties above). The places chosen above are
   -- from the left of the screen, so with the Dock on the left the bar
   -- sat under it, framed or not (forum, bwmilby, 0.2.8-experimental.2;
   -- dp.2 on an Intel Mac too). With the Dock at the bottom, or hidden,
   -- the working screenRect's left and right are the screen's and the
   -- bar stays where it was
   if the platform contains "mac" then
      put oxtMenubarClearOfDock(tOldLeft, the width of this stack, \
            line (the screen of this stack) of the working screenRects) into tOldLeft
   end if
   set the top of this stack to tOldTop
   set the left of this stack to tOldLeft
   try
      send "mbApplyCardScript" to this stack
      send "mbRecordOffsets" to card 1 of this stack in 1 milliseconds
   catch e
   end try
   unlock messages
   -- OXT-Beyond: the title bar the bar has now moves its contents down, over
   -- the Tools palette that stands below it, whose own title bar then hid
   -- the words Inspector and Script. And once more later: a window manager on
   -- Linux moves the bar below its title bar only then. (With messages: the
   -- palette lays itself out when its size changes)
   if the cMakeRevMenuBarStandard of stack "revPreferences" is true then
      oxtIDEKeepToolsBelowMenubar tOldRect
      send "mbKeepToolsBelow" && quote & tOldRect & quote to me in 500 milliseconds
   else
      oxtIDEGiveToolsTheirPlaceBack
   end if
   unlock screen
end mbWindowDecorations

-- OXT-Beyond: the Tools palette kept below the bar, whose rect was pOldRect
-- before mbWindowDecorations changed it
on mbKeepToolsBelow pOldRect
   if the cMakeRevMenuBarStandard of stack "revPreferences" is true then oxtIDEKeepToolsBelowMenubar pOldRect
end mbKeepToolsBelow

-- OXT-Beyond: the top of a menu bar whose window's title bar goes away.
-- pTop is the top of its contents and pFrameTop the top of its window,
-- title bar included (item 2 of its effective rect); the bar is docked from
-- pFrameTop. A pFrameTop that is not a number, below pTop, or 100 or more
-- above it (no title bar is that tall: it is not this window's frame)
-- leaves pTop as it was.
function oxtMenubarTopWithoutTitleBar pTop, pFrameTop
   if pTop is not an integer or pFrameTop is not an integer then return pTop
   if pFrameTop > pTop or pTop - pFrameTop >= 100 then return pTop
   return pFrameTop
end oxtMenubarTopWithoutTitleBar

-- OXT-Beyond: the left of a menu bar pLeft and pWidth wide, moved out
-- from under the Mac's Dock. pWorkingRect is the working screenRect of the
-- bar's screen, which leaves the Dock out on whichever side it is. A left
-- in the strip the Dock takes at the left goes to the right of it; a bar
-- whose right is in the strip at the right moves left until it clears it,
-- but never past the working left. Further off than a Dock could be (a
-- place the user chose on another screen, or off the screen), and when
-- pWorkingRect is not a rect, pLeft comes back as it was
constant kMenubarDockStripMax = 400
function oxtMenubarClearOfDock pLeft, pWidth, pWorkingRect
   local tWorkingLeft, tWorkingRight, tLeft
   if pLeft is not a number or pWidth is not a number then return pLeft
   if the number of items of pWorkingRect is not 4 then return pLeft
   put item 1 of pWorkingRect into tWorkingLeft
   put item 3 of pWorkingRect into tWorkingRight
   if tWorkingLeft is not a number or tWorkingRight is not a number \
         or tWorkingRight <= tWorkingLeft then return pLeft
   put pLeft into tLeft
   if tLeft < tWorkingLeft and tWorkingLeft - tLeft <= kMenubarDockStripMax then
      put tWorkingLeft into tLeft
   end if
   if tLeft + pWidth > tWorkingRight \
         and tLeft + pWidth - tWorkingRight <= kMenubarDockStripMax then
      put max(tWorkingLeft, tWorkingRight - pWidth) into tLeft
   end if
   return tLeft
end oxtMenubarClearOfDock

on mbOpenThemePrefs  --tp 24-1, appearance theme preferences from view menu
   open stack "revPreferencesGUI"
   go card "Extras" of stack "revPreferencesGUI"
   set the hilitedLine of fld "menu" of stack "revPreferencesGUI" to "4"
   send "tchkblendlvl" to graphic "redborder" of card "Extras" of stack "revPreferencesGUI"
end mbOpenThemePrefs

on mbOpenReplicate  ----tp 24-1, open replicate palette
   local tFilePath
   set the itemdelimiter to slash
   put item 1 to -3 of the filename of stack "revMenubar" & slash & "replicate.oxtstack" into tFilePath
   modal stack tFilePath
end mbOpenReplicate

on mbShowOffsets  --tp 24-1, visually update offsets
   if there is a stack "revPreferencesGUI" then
      set the hilite of btn "cMenuBarOffset" of cd "compatibility" of stack "revPreferencesGUI" to true
      put the top of this stack into fld "tweakR" of cd "compatibility" of stack "revPreferencesGUI"
      put the left of this stack into fld "tweakL" of cd "compatibility" of stack "revPreferencesGUI"
   end if
end mbShowOffsets

on mbSetOffsets  --tp 24-1, save offset just set
   set the cTweakMenuBarOffset of stack "revPreferences" to true
   set the cTweakMenuBarL of stack "revPreferences" to fld "tweakL" of cd "compatibility" of stack "revPreferencesGUI"
   set the cTweakMenuBarT of stack "revPreferences" to fld "tweakR" of cd "compatibility"of stack "revPreferencesGUI"
end mbSetOffsets

################################################################################
--tp 24-2, set themes

on mbSetThemeDefault  --set theme to default
   set the cUseThemeDefault of stack "revPreferences" to true
   set the cUseThemeDark of stack "revPreferences" to false
   set the cUseThemelight of stack "revPreferences" to false
   if there is a stack "revPreferencesGUI" then  --change button hilites if prefs window is loaded
      set the hilite of btn "themeDefault" of card "Extras" of stack "revPreferencesGUI" to true
      set the hilite of btn "themeDark" of card "Extras" of stack "revPreferencesGUI" to false
      set the hilite of btn "themeLight" of card "Extras" of stack "revPreferencesGUI" to false
   end if
   send "tApplyTheme_nullify" to stack "home"  --apply theme
end mbSetThemeDefault

on mbSetThemeDark  --set theme to dark
   set the cUseThemeDefault of stack "revPreferences" to false
   set the cUseThemeDark of stack "revPreferences" to true
   set the cUseThemelight of stack "revPreferences" to false
   if there is a stack "revPreferencesGUI" then  --change button hilites if prefs window is loaded
      set the hilite of btn "themeDefault" of card "Extras" of stack "revPreferencesGUI" to false
      set the hilite of btn "themeDark" of card "Extras" of stack "revPreferencesGUI" to true
      set the hilite of btn "themeLight" of card "Extras" of stack "revPreferencesGUI" to false
   end if
   send "IDEToDarkMode" to stack "home"  --apply theme
end mbSetThemeDark

on mbSetThemeLight  --set theme to light
   set the cUseThemeDefault of stack "revPreferences" to false
   set the cUseThemeDark of stack "revPreferences" to false
   set the cUseThemelight of stack "revPreferences" to true
   if there is a stack "revPreferencesGUI" then  --change button hilites if prefs window is loaded
      set the hilite of btn "themeDefault" of card "Extras" of stack "revPreferencesGUI" to false
      set the hilite of btn "themeDark" of card "Extras" of stack "revPreferencesGUI" to false
      set the hilite of btn "themeLight" of card "Extras" of stack "revPreferencesGUI" to true
   end if
   send "IDEToLightMode" to stack "home"  --apply theme
end mbSetThemeLight

on mbIDEGetBuildVersion  --tp 23-11, dynamically change title & build version
   local tFilePath, tVersionNumber, tForkName, tTitle, tBuildNumberfile, tBuildNumber
   set the itemDelimiter to "/"
   put item 1 to -3 of the filename of stack "home" & "/.version" into tFilePath
   put textDecode(url ("binfile:" & tFilePath), "utf-8") into tVersionNumber
   put line 1 of tVersionNumber into tVersionNumber
   -- OXT-Beyond: trim a trailing CR or spaces without cutting a pre-release
   -- suffix such as "-beta" (the old test removed any non-digit last char)
   replace numToCodepoint(13) with empty in tVersionNumber
   put word 1 of tVersionNumber into tVersionNumber
   put item 1 to -3 of the filename of stack "home" & "/about.dat" into tFilePath
   put textDecode(url ("binfile:" & tFilePath), "utf-8") into tForkName
   put line 1 of tForkName into tForkName
   -----compensate for junk data from textDecode
   replace "%" with return in tForkName
   put line 1 of tForkName into tForkName
   repeat 20
      if isNumber(char 1 of tVersionNumber) then exit repeat
      else delete char 1 of tVersionNumber
   end repeat
   put tForkName & " " & tVersionNumber into tTitle
   set the title of me to tTitle  --OXT-Beyond x.y.z (product name from line 1 of about.dat)
   -----automatic updates, build number, write build number to file in case user resets preferences
   put tTitle into fld "tPrefFootnote" of cd "Automatic Updates" of stack "revPreferencesGUI"  --display title in prefs
   put item 1 to -3 of the filename of stack "home" & "/.buildnumber" into tBuildNumberfile  --update build number from this file
   -- OXT-Beyond: read the file without opening it for writing ("open file"
   -- without a mode opens it for update), so .buildnumber can stay read-only
   -- in an install for all users. Only the first line, without a CR.
   put textDecode(url ("binfile:" & tBuildNumberfile), "utf-8") into tBuildNumber
   replace numToCodepoint(13) with empty in tBuildNumber
   put word 1 of line 1 of tBuildNumber into tBuildNumber
   -----sanity check in case of permissions
   if tBuildNumber is "" then put "202311240000" into tBuildNumber  --if couldn't read file, assume lowest build number
   set the cBuildNumber of stack "revPreferences" to tBuildNumber  --store build number in prefs
   put tBuildNumber into line 2 of fld "tPrefFootnote" of cd "Automatic Updates" of stack "revPreferencesGUI"  --display build number in prefs
   -- OXT-Beyond: the automatic update check now goes to the oxtBeyondUpdater
   -- library (off unless enabled in Preferences > Automatic Updates).
   if not (the pendingmessages contains "oxtMenubarAutoCheckForUpdates") then  --check for updates
      send "oxtMenubarAutoCheckForUpdates" to me in 10 seconds  --time to load everything else
   end if
end mbIDEGetBuildVersion

################################################################################
--tp 24-4, fix for linux and mac: hide tools and msg box if desktop/finder is clicked (frontscriptlibrary buntuBug)

on suspendstack
   if not (the pendingmessages contains "mbSwitchedAway") then send "mbSwitchedAway" to me in 1 millisecond
   pass suspendstack
end suspendstack

on resumestack
   -- OXT-Beyond: and that it is the menu bar that has got the keyboard
   if not (the pendingmessages contains "mbIDEWindows") then send "mbIDEWindows" && QUOTE & "show" & QUOTE & ",true" to me in 1 millisecond
   pass resumestack
end resumestack

on mbSwitchedAway
   local tAppleScript, tAdditList
   local tSwitchedTo
   if the cDesktopClickToHide of stack "revPreferences" is false then exit mbSwitchedAway
   set the tLastTop of stack "revTools" to the top of stack "revTools"  --tp 24-5, save tools wd vert pos
   put "" into tSwitchedTo
   if the platform contains "mac" then
      put "tell application " & QUOTE & "System Events" & QUOTE & return & ¬
      "set activeApp to name of first application process whose frontmost is true" & return & ¬
      "return activeApp" & return & ¬
      "end tell" into tAppleScript
      do tAppleScript as "AppleScript"
      put the result into tSwitchedTo
   else if the platform contains "linux" then
      local tShellCmd, tResult, tWindowID, tWindowList, tByWDOne, tByWDTwo, tExitWdCases
      put "xprop -root|grep '^_NET_ACTI'" into tShellCmd
      set the hideConsoleWindows to true
      put shell(tShellCmd) into tResult
      --
      replace "#" with return in tResult
      put line 2 of tResult into tResult
      replace " " with "" in tResult
      replace "," with return in tResult
      put word 1 of line 1 of tResult into tWindowID
      --
      put "xwininfo -id " & tWindowID into tShellCmd
      put shell(tShellCmd) into tResult
      filter lines of tResult without empty
      put line 1 of tResult into tResult
      replace tWindowID with return in tResult
      put line 2 of tResult into tSwitchedTo
      replace QUOTE with "" in tSwitchedTo
      put word 1 of tSwitchedTo into tSwitchedTo
      oxtIDEUpdateWindowList  --tp 24-11, add to wd hide show list, compentating for the linux engine
      put the cWindowList of stack "revmenubar" into tWindowList
      put "" into tByWDOne
      repeat for each line wdIter in tWindowList
         put word 1 of wdIter into line (the number of lines in tByWDOne +1) of tByWDOne
      end repeat 
      replace return with "," in tByWDOne
      put oxtLoadedStacks("all") into tAdditList  --tp 24-11, gather all names of active IDE windows
      put "" into tByWDTwo
      repeat for each line wdIter in tAdditList
         if there is a stack wdIter then put word 1 of the title of stack wdIter into line (the number of lines in tByWDTwo +1) of tByWDTwo
      end repeat 
      filter lines of tByWDTwo without empty
      replace return with "," in tByWDTwo
      put tByWDOne & "," & tByWDTwo into tExitWdCases  --tp 24-11, list of windows to ignore
      if not (tSwitchedTo is among the items of tExitWdCases) then 
         put "" into tPaletteList  --clear tpalettelist script local
         mbIDEWindows "hide"
      end if
   end if
   if tSwitchedTo contains "Finder" or tSwitchedTo contains "Desktop" then mbIDEWindows "hide"
end mbSwitchedAway

on mbSwitchedBack
   if the cDesktopClickToHide of stack "revPreferences" is false then exit mbSwitchedBack
   if the cSwitchedBack of stack "revMenuBar" is true then exit mbSwitchedBack
   mbIDEWindows "show"
end mbSwitchedBack

-- OXT-Beyond: the windows mbFixUpRestoreState shows, when it last did, and
-- how often in a row one of them got the keyboard just after that
constant kMbRestoredStacks = "revNewScriptEditor 1,revPropertyInspector 1,revTools"
local sMbRaisedAt, sMbRaisedInARow

-- pStack: the short name of the stack that has got the keyboard, or empty
on mbFixUpRestoreState pStack  --tp 24-11, ensure these stacks restore properly
   if the pendingmessages contains "mbFixUpRestoreState" then exit mbFixUpRestoreState
   -- OXT-Beyond: not while the menu bar is minimized. Every resumeStack
   -- (revFrontScriptLibrary) calls this, and a window manager that hands
   -- the focus to another of the IDE's windows once the menu bar is
   -- minimized (labwc, the Raspberry Pi's) sent one straight after
   -- iconifyStack had hidden them all: the Tools palette and the Inspector
   -- came back at once and stayed on screen (LittleNemo, openxtalk.org
   -- p=27793). unIconifyStack shows them when the menu bar is restored
   if the iconic of stack "revMenubar" then exit mbFixUpRestoreState
   -- (each used to send, a millisecond later, what a function that shows
   -- the stack returned: the function ran at once and returned empty, so
   -- the stacks were always shown here and now, and nothing was sent)
   mbNoticeRaiseCircle pStack
   local tStack
   repeat for each item tStack in kMbRestoredStacks
      if there is a stack tStack and oxtIDERaisedWindowTakesKeyboard() then
         if the visible of stack tStack then next repeat
      end if
      mbMakeStackVisible tStack
   end repeat
   put the milliseconds into sMbRaisedAt
end mbFixUpRestoreState

-- OXT-Beyond: on Linux, setting the visible of a stack that shows already
-- raises its window. That keeps the Tools palette, the Inspector and the
-- Script Editor above the stack that is clicked where the IDE's palettes
-- are modeless windows (Ubuntu). But Xfce's window manager gives a window
-- that is raised the keyboard too, unless it was the last one raised: the
-- stack that was clicked lost the keyboard to the Tools palette, and with
-- the Inspector or the Script Editor open as well each took it from the
-- other, each time with a resumeStack that raised both again. The IDE was
-- busy with that for ever and answered no click.
--
-- So in a session of Xfce a window that shows is left where it is
-- (oxtIDERaisedWindowTakesKeyboard). In case another window manager is like
-- Xfce's, or a session does not say that it is Xfce, this notices it: when
-- these windows alone get the keyboard eight times in a row, each time
-- within half a second of being raised here, no hand did that.
private command mbNoticeRaiseCircle pStack
   if sMbRaisedAt is empty or the milliseconds - sMbRaisedAt > 500 \
         or pStack is empty or pStack is not among the items of kMbRestoredStacks then
      put 0 into sMbRaisedInARow
      exit mbNoticeRaiseCircle
   end if
   add 1 to sMbRaisedInARow
   if sMbRaisedInARow is 8 then oxtIDESetRaisedWindowTakesKeyboard true
end mbNoticeRaiseCircle

command mbMakeStackVisible pStack
   if there is a stack pStack then set the visible of stack (pStack) to true
end mbMakeStackVisible

-----begin window focus and restore
-- OXT-Beyond: pMenubarHasKeyboard: true when this shows the windows because
-- the menu bar has got the keyboard
on mbIDEWindows pWhat, pMenubarHasKeyboard
   local tWDsToConsider, tConsidCount, tHideCount, tWdName, tDoThis
   lock screen
   lock messages
   set the itemdelimiter to ","
   --tp 24-11, comma list of ide windows if "auto hide/show ide windows" is ticked in preferences > compatibility
   put "revTools,message box,revPropertyInspector 1,revScriptEditor 1,revNewScriptEditor 1" into tWDsToConsider
   put "0" into tConsidCount
   if pWhat is "hide" then  --hide ide windows
      repeat the number of items in tWDsToConsider
         add 1 to tConsidCount
         if there is a stack (item tConsidCount of tWDsToConsider) then 
            if the effective visible of stack (item tConsidCount of tWDsToConsider) is true then
               if not(tPaletteList contains (item tConsidCount of tWDsToConsider)) then
                  put (item tConsidCount of tWDsToConsider) into line (the number of lines of tPaletteList +1) of tPaletteList
               end if
            end if
         end if
      end repeat
      replace "," with return in tPaletteList
      filter lines of tPaletteList without empty
      put "0" into tHideCount
      repeat the number of lines in tPaletteList
         add 1 to tHideCount
         put QUOTE & line tHideCount of tPaletteList & QUOTE into tWdName
         put "hide stack " & tWdName into tDoThis
         do tDoThis
      end repeat
      set the cSwitchedBack of stack "revMenuBar" to false
   else  --show ide windows
      local tShowCount, tTopStack
      set the cSwitchedBack of stack "revMenuBar" to true
      put "0" into tShowCount
      repeat the number of lines in tPaletteList
         add 1 to tShowCount
         put QUOTE & line tShowCount of tPaletteList & QUOTE into tWdName
         put "show stack " & tWdName into tDoThis
         if tWdName contains "tools" then  --tp 24-5, restore tools wd vert pos
            if isNumber(the tLastTop of  stack "revTools") then set the top of stack "revTools" to the tLastTop of  stack "revTools"
         end if
         do tDoThis
      end repeat
      -- OXT-Beyond: OpenXTalk Lite's updater stack is no longer used; only close
      -- it if something opened it, without loading it by name.
      if "updater" is among the lines of the openStacks then close stack "updater"  --hide updater, show topstack
      put the short name of the topStack into tTopStack
      -- OXT-Beyond: to bring it to the front. A stack that a script has
      -- hidden is the topStack too when no other one is open, and it came
      -- back each time the menu bar got the keyboard: it stays hidden.
      -- And one that would cover the menu bar stays behind it when it is the
      -- menu bar that the user has gone to: with a stack that is full screen
      -- the menu bar was in front for a moment and then behind it again,
      -- every time (forum, davidf, 0.2.10-experimental.4, p28090)
      if there is a stack tTopStack then
         if the visible of stack tTopStack \
               and not (pMenubarHasKeyboard is true and mbIsCoveredBy(tTopStack)) then
            show stack tTopStack
         end if
      end if
   end if
   unlock messages
   unlock screen
end mbIDEWindows

-- OXT-Beyond: is a part of the menu bar behind the stack pStack when that is
-- in front of it? One that is full screen covers the screen it is on (with a
-- fullscreenMode its rect is not the screen's). The title bar counts too
function mbIsCoveredBy pStack
   if pStack is "revMenubar" or the iconic of stack pStack then return false
   if the fullscreen of stack pStack then
      return the screen of stack pStack is the screen of stack "revMenubar"
   end if
   local tStack, tBar
   put the effective rect of stack pStack into tStack
   put the effective rect of stack "revMenubar" into tBar
   return item 1 of tStack < item 3 of tBar and item 1 of tBar < item 3 of tStack \
         and item 2 of tStack < item 4 of tBar and item 2 of tBar < item 4 of tStack
end mbIsCoveredBy
-----end window focus and restore

on mbIgnoreThemingInThisStack  --tp 24-6, set custom prop to ignore ide theme, so stack developer can specify stack appearance
   local tIgnoreThemeStackLong, tIgnoreThemeStackShort, tIsThisIDEStack, tProgDir
   put the long name of the topStack into tIgnoreThemeStackLong
   put the short name of the topStack into tIgnoreThemeStackShort
   put false into tIsThisIDEStack
   if tIgnoreThemeStackLong contains (slash & "rev") then put true into tIsThisIDEStack
   if tIgnoreThemeStackShort contains (slash & "rev") then put true into tIsThisIDEStack
   put specialFolderPath("Engine") into tProgDir
   if tIgnoreThemeStackLong contains (tProgDir) then put true into tIsThisIDEStack
   if tIsThisIDEStack is true then
      answer "Sorry, the current stack '" & tIgnoreThemeStackShort & "' is part of the IDE, it's theme cannot be ignored." with "OK" titled "IDE Stack"
      exit mbIgnoreThemingInThisStack
   else
      answer "The IDE will no longer theme the current stack '" & tIgnoreThemeStackShort & "'." & return & ¬
      "You will now be able to manually set the colors of this stack via inspector or script." && ¬
      "They will not be overridden by the IDE in future." with "Proceed" or "Cancel" titled "Ignore IDE Theme"
      if it is "Proceed" then  --ignore ide theme
         if there is a stack (tIgnoreThemeStackLong) then
            set the ignoreIDETheme of stack (tIgnoreThemeStackLong) to true
            if the ignoreIDETheme of stack (tIgnoreThemeStackLong) is true then  --validate custom prop set to true
               answer "Custom property 'ignoreIDETheme' of stack '" & tIgnoreThemeStackShort & "' has been set to 'true'." with "OK" titled "Ignore IDE Theme"
            end if
         end if
      end if
   end if
end mbIgnoreThemingInThisStack

on mbApplyCardScript
   --tp 24-11, set the script on the card because livecodescript files don't store card scripts of temp objects on save
   local tNewCardScript
   put "on movestack" & return &¬
   "   if not (the pendingmessages contains " & QUOTE & "mbRecordOffsets" & QUOTE & ") then send " & QUOTE & "mbRecordOffsets" & QUOTE & " to this card in 400 milliseconds" & return &¬
   "   pass movestack" & return &¬
   "end movestack" & return &¬
   "on mbRecordOffsets" & return &¬
   "   --this records the revmenubar stack offsets when it's being dragged" & return &¬
   "   if the pendingmessages contains " & QUOTE & "mbRecordOffsets" & QUOTE & " then exit mbRecordOffsets" & return &¬
   "   set the cTweakMenuBarOffset of stack " & QUOTE & "revPreferences" & QUOTE & " to true" & return &¬
   "   set the cTweakMenuBarL of stack " & QUOTE & "revPreferences" & QUOTE & " to the left of this stack" & return &¬
   "   set the cTweakMenuBarT of stack " & QUOTE & "revPreferences" & QUOTE & " to the top of this stack" & return &¬
   "if there is a stack " & QUOTE & "revPreferencesGUI" & QUOTE & " then" & return &¬
   "   if there is a btn "& QUOTE & "cMenuBarOffset" & QUOTE & " of card " & QUOTE & "Compatibility" & QUOTE &  " of stack " & QUOTE & "revPreferencesGUI" & QUOTE & " then" & return &¬
   "      set the hilite of btn " & QUOTE & "cMenuBarOffset" & QUOTE & " of card " & QUOTE & "Compatibility" & QUOTE & " of stack " & QUOTE & "revPreferencesGUI" & QUOTE & " to true" & return &¬
   "      put the left of this stack into fld " & QUOTE & "tweakL" & QUOTE & " of card " & QUOTE & "Compatibility" & QUOTE & " of stack " & QUOTE & "revPreferencesGUI" & QUOTE & return &¬
   "      put the top of this stack into fld "& QUOTE & "tweakR" & QUOTE & " of card " & QUOTE & "Compatibility" & QUOTE & " of stack " & QUOTE & "revPreferencesGUI" & QUOTE & return &¬
   "      end if" & return &¬
   "   end if" & return &¬
   "end mbRecordOffsets" into tNewCardScript
   set the script of card 1 of stack "revMenubar" to tNewCardScript
end mbApplyCardScript

on fixthemebtn pTarget
   local tMyCount, tMyRpt, tID, tBtn
   if there is a field "output" of stack "output" then put "" into field "output" of stack "output"
   put "0" into tMyCount
   put the number of buttons of pTarget into tMyRpt
   repeat tMyRpt
      add 1 to tMyCount
      put the id of button tMyCount of pTarget into tID
      put "button id " & tID && "of" && pTarget into tBtn
      if there is tBtn then
         if the style of tBtn is not "transparent" then put tBtn & return before field "output" of stack "output"
      end if
   end repeat
end fixthemebtn

on mouseenter
   send "oxtMenubarBuildMenus" to stack "revmenubar" in 2 milliseconds -- workaround for unresponsive menu redraw
end mouseenter

################################################################################
-- OXT-Beyond: the names these handlers had before December 2026. The
-- menu bar's own handlers are named mb... (forum, bwmilby, December 2026);
-- they had the single-letter prefixes of OpenXTalk Lite (t, h, f), which
-- read as the names of variables. A plugin or a stack of its own that
-- sends one of the old names to the menu bar still works: each only
-- calls the handler it became. Nothing in the IDE uses them; do not add
-- to them

on tApplyGridSetting
   mbApplyGridSetting
end tApplyGridSetting

on tApplyMBCardScript
   mbApplyCardScript
end tApplyMBCardScript

on tCheckBuntuWdBug
   mbCheckUbuntuWindowBug
end tCheckBuntuWdBug

on tCheckForUpdPre
   mbCheckForUpdatesPreference
end tCheckForUpdPre

on tFullyCloseStack pStackName, pDelay
   mbFullyCloseStack pStackName, pDelay
end tFullyCloseStack

on tIDEGetBuildVersion
   mbIDEGetBuildVersion
end tIDEGetBuildVersion

on tIgnoreThemingInThisStack
   mbIgnoreThemingInThisStack
end tIgnoreThemingInThisStack

function tMBSetIconsAndText pWhich
   mbSetIconsAndText pWhich
end tMBSetIconsAndText

on tMBSetThemeDark
   mbSetThemeDark
end tMBSetThemeDark

on tMBSetThemeDefault
   mbSetThemeDefault
end tMBSetThemeDefault

on tMBSetThemeLight
   mbSetThemeLight
end tMBSetThemeLight

on tMenuBar_AdjustWDSize
   mbAdjustWindowSize
end tMenuBar_AdjustWDSize

on tMenuBar_MakeDragHandle
   mbMakeDragHandle
end tMenuBar_MakeDragHandle

on tMenuBar_WDdecorations
   mbWindowDecorations
end tMenuBar_WDdecorations

on tNavigatorPick
   mbNavigatorPick
end tNavigatorPick

on tNewDictionaryDisplay
   mbNewDictionaryDisplay
end tNewDictionaryDisplay

on tOpenAbout
   mbOpenAbout
end tOpenAbout

on tOpenAcademy
   mbOpenAcademy
end tOpenAcademy

on tOpenAllGuides
   mbOpenAllGuides
end tOpenAllGuides

on tOpenDemos
   mbOpenDemos
end tOpenDemos

on tOpenHome
   mbOpenHome
end tOpenHome

on tOpenNavigator
   mbOpenNavigator
end tOpenNavigator

on tOpenNewGuides
   mbOpenNewGuides
end tOpenNewGuides

on tOpenOnlineDict
   mbOpenOnlineDict
end tOpenOnlineDict

on tOpenReplicate
   mbOpenReplicate
end tOpenReplicate

on tOpenThemePrefs
   mbOpenThemePrefs
end tOpenThemePrefs

on tOpenUnlock
   mbOpenUnlock
end tOpenUnlock

on tSetOffsets
   mbSetOffsets
end tSetOffsets

on tTidyUpStacks
   mbTidyUpStacks
end tTidyUpStacks

on tVisOffsets
   mbShowOffsets
end tVisOffsets

on hCheckMacUp
   mbCheckMacUp
end hCheckMacUp

on hConditionalDataGrid
   mbConditionalDataGrid
end hConditionalDataGrid

on hFixUpRestoreState
   mbFixUpRestoreState
end hFixUpRestoreState

on hSwitchedAway
   mbSwitchedAway
end hSwitchedAway

on hSwitchedBack
   mbSwitchedBack
end hSwitchedBack

on fIDEWindows pWhat
   mbIDEWindows pWhat
end fIDEWindows

function MBMakeStackVisibleDelayed pStack
   mbMakeStackVisible pStack
end MBMakeStackVisibleDelayed
