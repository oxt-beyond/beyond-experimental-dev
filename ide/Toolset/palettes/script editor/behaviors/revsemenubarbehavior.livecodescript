script "revSEMenubarBehavior"
-- Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
-- (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
-- Seth Morrow (2026), Tom Perry (2024-2026), Emily-Elizabeth Howard (2026)
-- and Stam Kapetanakis (2026); its Git history and CHANGELOG.md say what
-- changed.

# Description
#   Sent by the parent when the menubar group may need to resize itself
command resize
   lock screen
   local tTopLeft
   put the topLeft of button "File" of me into tTopLeft
   repeat for each item tButton in "File,Edit,Debug,Handler,Window,Help"
      set the width of button tButton of me to the formattedWidth of button tButton of me
      set the topLeft of button tButton of me to tTopLeft
      put the topRight of button tButton of me into tTopLeft
   end repeat
   unlock screen
end resize

# Description
#  Sent by the parent when the menubar group may need to update itself
command update
   # The menubar is affected by keyboard shortcuts. If the preferences change,
   # this message should be sent as the menubar needs to update its keyboard shortcut
   # handling.
   try
      buildMenus
   catch tError
      --log tError
   end try
end update

local sKeyboardShortcut

 # OK-2009-01-17 : Bug 7597 - Ensure that mouseDown gets passed if it was a keyboard shortcut
on mouseDown pButtonNumber
   if pButtonNumber is empty then
      put true into sKeyboardShortcut
      pass mouseDown
   else
      put false into sKeyboardShortcut
      update
   end if
end mouseDown

# Returns
#   An array that contains the context that the menubar should be built with,
#   this contains information about the state of everything that might affect
#   the menubar, e.g. what text is selected, what the current keyboard shortcuts
#   are etc.
private function buildMenusGetContext
  local tContext
  
  # Is there any text selected?
  local tTextSelected
  put false into tTextSelected
  get the selectedChunk
  
  # OK-2009-01-17 : Bug 7597 - Text is considered selected if there is any selectedChunk, it doesn't depend on which control may contain it.
  # OXT-Beyond: one selected char (char 5 to 5) is a selection too: Cut and
  # Copy were greyed out for it
  put chunkHasSelectedText(it) into tTextSelected
  put tTextSelected into tContext["textSelected"]
  
  # Is there any pastable data on the clipboard?
  local tClipboardText
  put false into tClipboardText
  if the clipboardData["text"] is not empty or the clipboardData["htmltext"] is not empty then
    put true into tClipboardText
  end if
  put tClipboardText into tContext["clipboardText"]
   
  # What mode is the script editor in?
  local tMode
  oxtSEGetMode
  put the result into tMode
  put tMode into tContext["mode"]
   
  return tContext
end buildMenusGetContext

-- OXT-Beyond: whether a selectedChunk ("char 5 to 9 of field 1") covers
-- at least one char. A caret is "char 5 to 4", and with nothing selected
-- the selectedChunk is empty: neither is a selection.
private function chunkHasSelectedText pChunk
  if word 2 of pChunk is not an integer or word 4 of pChunk is not an integer then
    return false
  end if
  return word 2 of pChunk <= word 4 of pChunk
end chunkHasSelectedText

private command buildMenus
   local tContext
   put buildMenusGetContext() into tContext
   
   lock menus
   buildFileMenu tContext
   buildEditMenu tContext
   buildDebugMenu tContext
   buildWindowMenu tContext
   buildHelpMenu tContext
   buildHandlerMenu tContext
   unlock menus
end buildMenus

private command buildFileMenu pContext
   local tFile
   put "Apply/^Return|Compile" & return & \
   "-" & return & \
   "Save/S" & return & \
   "Close/W" & return & \
   "Print/P"  & return & \
   "-"  & return & \
   "Quit" & return into tFile
   
   set the text of button "File" of me to modifyMenu("File", tFile)
end buildFileMenu

-- OXT-Beyond: the sizes the Edit > Text Size menu lists (each is a case
-- of handleEditMenuPick too)
constant kTextSizes = "9,10,11,12,13,14,16,18,20,24,28,36"

private command buildEditMenu pContext
   local tEdit
   if seUndoAvailable() then
      put "Undo/Z" & return into tEdit
   else
      put "(Undo/Z" & return into tEdit
   end if
   
   if seRedoAvailable() then
      put "Redo/^@Z" & return after tEdit
   else
      put "(Redo/^@Z" & return after tEdit
   end if
   
   if pContext["textSelected"] then
      put "Cut/X" & return & \
            "Copy/C" & return after tEdit
   else
      put "(Cut/X" & return & \
            "(Copy/C" & return after tEdit
   end if
   
   put "Paste/V" & return & \
         "Select All/A" & return & \
         "Revert" & return & \
         "-" & return & \
         "Comment/-" & return & \
         "Uncomment/_" & return & \
         "-" & return & \
         "Quick Find/F" & return & \
         "Find and Replace.../^@F" & return & \
         "Find Selection/^#F" & return & \
         "Go.../L" & return after tEdit
   
   if oxtEnvironmentEditionProperty("autocomplete_pro") then
      put "Autocomplete Snippets..." & return after tEdit
   end if   
   
   -- OXT-Beyond: the size of the script's text, for every open editor
   -- (OpenXTalkPaul, openxtalk.org p=26645). The size in use is ticked;
   -- "Other..." asks for one that is not listed.
   local tTextSize, tSize
   put sePrefGet("editor,fontsize") into tTextSize
   put "Text Size" & return after tEdit
   repeat for each item tSize in kTextSizes
      put toggleMenuItem(tab & tSize, tSize is tTextSize) & return after tEdit
   end repeat
   put toggleMenuItem(tab & "Other...", tTextSize is not among the items of kTextSizes) & return after tEdit
   
   put "Options" & return after tEdit
   put toggleMenuItem(tab & "Variable Checking", sePrefGet("explicitVariables")) & return after tEdit
   put toggleMenuItem(tab & "Live Errors", sePrefGet("editor,liveerrors")) & return after tEdit
   put toggleMenuItem(tab & "Bracket Completion", sePrefGet("editor,bracketcompletion")) & return after tEdit
   put toggleMenuItem(tab & "Bracket Highlighting", sePrefGet("editor,brackethighlighting")) & return after tEdit
   put toggleMenuItem(tab & "Control Structure Completion", sePrefGet("editor,autocomplete")) & return after tEdit
   
   /*
   if oxtEnvironmentEditionProperty("autocomplete") then
      put toggleMenuItem(tab & "Autocomplete", sePrefGet("editor,providercompletion")) & return after tEdit
   end if
   */
   -- OXT-Beyond: the list of completions from HyperXTalk, off until this
   -- is ticked (the item ticked "editor,providercompletion" before, which
   -- had no list to show; the list asks for both, and ticking this item
   -- sets both: see handleEditMenuPick)
   put toggleMenuItem(tab & "Autocomplete", sePrefGet("editor,showautocomplete") is true) & return after tEdit
   -- OXT-Beyond: whether an abbreviation finds a long name ("poc" finds
   -- preOpenCard), from HyperXTalk #607; on unless it is unticked, and
   -- greyed out while the list is off. (The tab, which puts the item in
   -- the Options submenu, comes before the "(" that greys it out.)
   put tab & enableMenuItem(toggleMenuItem("Match Abbreviations", sePrefGet("editor,autocompletehumps") is not false), \
         sePrefGet("editor,showautocomplete") is true) & return after tEdit
   put toggleMenuItem(tab & "Autoformat", sePrefGet("editor,autoformat")) & return after tEdit
   
   put "-" & return & \
         "Preferences" after tEdit
   
   set the text of button "Edit" of me to modifyMenu("Edit", tEdit)
end buildEditMenu

private command buildDebugMenu pContext
   # Some of the debugger shortcuts are currently platform specific, for now
   # we just deal with that here.
   local tStepIntoShortcut, tStepOverShortcut, tStepOutShortcut, tStopShortcut, tRunShortcut, tBreakpointShortcut
   if seGetPlatform() is "Macos" then
      put "/I" into tStepIntoShortcut
      put "/O" into tStepOverShortcut
      put "/T" into tStepOutShortcut
      put "/Y" into tStopShortcut
      put "/^@>" into tRunShortcut
      put "/\" into tBreakpointShortcut
   else
      put "/F11" into tStepIntoShortcut
      put "/F10" into tStepOverShortcut
      -- OXT-Beyond: written as "/@F11" it showed F11, which is Step Into's:
      -- a menu keeps the Shift of the letters and of some keys, such as F5,
      -- and leaves it out with F11. So the key is in the item's words, and
      -- what is after the bar is what menuPick gets, as before.
      put " (Shift+F11)/|Step Out" into tStepOutShortcut
      put "/@F5" into tStopShortcut
      put "/F5" into tRunShortcut
      put "/F9" into tBreakpointShortcut
      -- OXT-Beyond: in a browser the keys without the function keys, which
      -- a Chromebook has not, in the item's words (as Step Out's above),
      -- written as the tool tips of the buttons write them. The script
      -- editor's preferences have them (sePrefGetDefaults). In a menu's
      -- text two backslashes are one.
      if seGetPlatform() is "HTML5" then
         put " (Ctrl+;)/F11|Step Into" into tStepIntoShortcut
         put " (Ctrl+')/F10|Step Over" into tStepOverShortcut
         put " (Ctrl+Shift+:)/|Step Out" into tStepOutShortcut
         put " (Ctrl+Y)/|Stop" into tStopShortcut
         put " (Ctrl+Shift+>)/F5|Run" into tRunShortcut
         put " (Ctrl+\\)/F9|Toggle Breakpoint" into tBreakpointShortcut
      end if
   end if
   
   local tDebug
   if pContext["mode"] is "debug" then
      put "Show next" & return & \
             "-"  & return & \
             "Step Into" & tStepIntoShortcut & return & \
             "Step Over" & tStepOverShortcut & return & \
             "Step Out" & tStepOutShortcut & return & \
             "Stop" & tStopShortcut & return & \
             "Run" & tRunShortcut & return & \
             "-" & return & \
             "Toggle Breakpoint" & tBreakpointShortcut & return & \
             "Clear all breakpoints" & return & \
             "-" & return & \
             "Variables" & return & \
             "Breakpoints" & return & \
             "Entry Point..." & return & \
             "-" & return into tDebug
   else
      put "(Show next" & return & \
             "-"  & return & \
             "(Step into" & tStepIntoShortcut & return & \
             "(Step over" & tStepOverShortcut & return & \
             "(Step out" & tStepOutShortcut & return & \
             "(Stop" & tStopShortcut & return & \
             "(Run" & tRunShortcut & return & \
             "-" & return & \
             "Toggle Breakpoint" & tBreakpointShortcut & return & \
             "Clear all Breakpoints" & return & \
             "Add Variable Watch" & return & \
             "-" & return & \
             "Variables" & return & \
             "Breakpoints" & return & \
             "Entry Point..." & return & \
             "-" & return into tDebug
   end if
   
   if oxtDebuggerEnabled() then
      put "!cScript Debug Mode" after tDebug
   else
      put "!nScript Debug Mode" after tDebug
   end if
   
   set the text of button "Debug" of me to modifyMenu("Debug", tDebug)
end buildDebugMenu

# OK-2010-02-19: Bug 8157 - Escape special characters from stack names in menus, more may 
# need to be added here.
private function oxtMenubarEscapeStackNameForMenu pName
   replace "!" with "\!" in pName
   if the platform is "MacOS" then 
      replace "/" with "\/" in pName
      replace "(" with "\(" in pName
   else
      replace "/" with "//" in pName
   end if
   return pName
end oxtMenubarEscapeStackNameForMenu

private command buildWindowMenu pContext
   #   Set sWindowMenuText to a list of open Windows in suitable format for putting into a menu button.
   #   This will be any script editors or the dictionary or resource center if they are open, and any user stacks.
   oxtIDEUpdateWindowList
   
   local tWindows
   put oxtIDEWindowList() into tWindows
   
   // PM-2016-05-14: [[ Bug 18166 ]] Show users stacks by name
   local tMenu, tMenuLine, tStackName
   repeat for each line tStack in tWindows
      put the short name of tStack into tStackName
      // in case we have an instance of of the script editor, the Dictionary or the Resource Center, show their title
      if oxtIDEStackNameIsIDEStack(tStackName) then
         put the title of tStack into tStackName
      end if
      
      put "!n" & oxtMenubarEscapeStackNameForMenu(tStackName) & "/|" & tStack into tMenuLine
      if tMenu is empty then
         put tMenuLine into tMenu
      else
         put return & tMenuLine after tMenu
      end if
   end repeat
   
   local tWindow
   if tMenu is empty then
      -- OXT-Beyond: into the menu that is shown. OpenXTalk Lite (April
      -- 2024) shows tWindow, which this branch left empty, so the Window menu
      -- had no items at all
      put "(No Windows Open" into tWindow
   else
      # Put a checkmark against the 'topmost' stack
      put "!c" into char 1 to 2 of line 1 of tMenu
      --put return & "-" & return & "Send Window to Back/`" after tMenu
      
      local tWdListToShow
      -- added a few checks to return the visibility of the following 3 stacks in the window menu (tperry 26-4-24)
      put tMenu into tWdListToShow
      if oxtIDEPaletteIsVisible("Message Box") is true then put tWdListToShow & return & "!nMessage Box/|stack " & QUOTE & "Message Box" & QUOTE into tWdListToShow
      if oxtIDEPaletteIsVisible("Project Browser") is true then put tWdListToShow & return & "!nProject Browser/|stack " & QUOTE & "revIDEProjectBrowser" & QUOTE into tWdListToShow
      if oxtIDEPaletteIsVisible("Tools") is true then put tWdListToShow & return & "!nTools/|stack " & QUOTE & "revTools" & QUOTE into tWdListToShow
      filter lines of tWdListToShow without empty
      if tWdListToShow is empty then
         put "(No Windows Open" into tWindow
      else
         put tWdListToShow & return & "-" & return & "Send Window to Back/`" into tWindow
         put tWindow & return & "Raise Next Window in List/Opt TAB" into tWindow
      end if
      --
   end if
   
   set the text of button "Window" of me to modifyMenu("Window", tWindow)
end buildWindowMenu

private command buildHelpMenu pContext
   local tText
   -- tperry 5-1-24 (modify the old help menu to just what works)
   /*
   put "Documentation Pane" & return & \
          "-" & return & \
          "Dictionary"  & return & \
          "Resource Center" & return & \
          "-" & return & \
          "Start Center" & return & \
          "User Guide" & return & \
          "About LiveCode" into tText
   */
   put "User Guide" & return into tText
   set the text of button "Help" of me to modifyMenu("Help", tText)
end buildHelpMenu

private command buildHandlerMenu pContext
   local tHandlers
   oxtSEGetHandlerList
   put the result into tHandlers
   
   local tFormattedHandlers
   repeat for each line tHandler in tHandlers
      put tab & word 2 of tHandler & return after tFormattedHandlers
   end repeat
   delete the last char of tFormattedHandlers
   
   local tDefaultHandlers
   put oxtSEDefaultHandlers() into tDefaultHandlers
   
   local tFormattedDefaultHandlers
   repeat for each line tHandler in tDefaultHandlers
      put tab & tHandler & return after tFormattedDefaultHandlers
   end repeat
   delete the last char of tFormattedDefaultHandlers
   
   local tShowDefaultHandlers
   dispatch function "sePrefGet" to me with "editor,showDefaultHandlers"
   put the result into tShowDefaultHandlers
   
   local tMenu
   if tHandlers is not empty then
      put enableMenuItem("Go to handler...", true) into tMenu
      put return & tFormattedHandlers after tMenu
   else
      put enableMenuItem("Go to handler...", false) into tMenu
   end if
   if tDefaultHandlers is not empty then
      put return & enableMenuItem("Add default handler...", true) after tMenu
      put return & tFormattedDefaultHandlers after tMenu
   else
      put return & enableMenuItem("Add default handler...", false) after tMenu
   end if
   put return & toggleMenuItem("Show default handlers", tShowDefaultHandlers) after tMenu
   
   set the cHandlers of me to tHandlers
   
   set the text of button "Handler" of me to modifyMenu("Handler", tMenu)
end buildHandlerMenu

on menuPick pItemName
   if sKeyboardShortcut then
      pass menuPick
   end if
   
   switch the short name of the target
      case "File"
         handleFileMenuPick pItemName
      break
      case "Edit"
         handleEditMenuPick pItemName
      break
      case "Debug"
         handleDebugMenuPick pItemName
      break
      case "Window"
         handleWindowMenuPick pItemName
      break
      case "Help"
         handleHelpMenuPick pItemName
      break
      case "Handler"
         handleHandlerMenuPick pItemName
      break
   end switch
end menuPick

private command handleHandlerMenuPick pItemName
   if dispatchMenuPick("Handler", pItemName) then
      exit handleHandlerMenuPick
   end if
   
   set the itemdelimiter to "|"
   switch item 1 of pItemName
      case "Go to handler..."
         local tPick, tHandlerInfo
         put item 2 of pItemName into tPick
         if not matchText(the cHandlers of me, "(.* " & tPick & " .*)", \
               tHandlerInfo) then
            exit handleHandlerMenuPick
         end if

         dispatch "handlerPicked" to group "Left Handler List" \
               with tHandlerInfo
         break
      case "Add default handler..."
         dispatch "handlerPicked" to group "Left Handler List" \
               with item 2 of pItemName
         break
      case "Show default handlers"
         local tShowDefaultHandlers
         dispatch function "sePrefGet" to me with "editor,showDefaultHandlers"
         put the result into tShowDefaultHandlers
         dispatch "sePrefSet" to me with "editor,showDefaultHandlers", not tShowDefaultHandlers
         break
   end switch
   
   seUpdateLeftBar
   seUpdateToolbar
end handleHandlerMenuPick

private command handleFileMenuPick pItemName
   if dispatchMenuPick("File", pItemName) then
      exit handleFileMenuPick
   end if
   
   switch pItemName
      case "Compile"
         actionCompile
      break
      case "Save"
         actionSave
      break
      case "Print"
         actionPrint
      break
      case "Close"
         actionClose
      break
      case "Quit"
         actionQuit
      break
   end switch
end handleFileMenuPick

private command handleEditMenuPick pItemName
   if dispatchMenuPick("Edit", pItemName) then
      exit handleEditMenuPick
   end if
   
   switch pItemName
      case "Undo"
         actionUndo
         break
      case "Redo"
         actionRedo
         break
      case "Cut"
         actionCut
         break
      case "Copy"
         actionCopy
         break
      case "Paste"
         actionPaste
         break
      case "Select all"
         actionSelectAll
         break
      case "Comment"
         actionComment
         break
      case "Uncomment"
         actionUncomment
         break
      case "Quick Find"
         actionInteractiveFind
         break
      case "Find and replace..."
         actionFindDialog
         break
      case "Find Selection"
         actionFindSelection
         break
      case "Go..."
         actionGoDialog
         break
      case "Revert"
         actionRevert
         break
      case "Text Size|Other..."
         -- OXT-Beyond: see buildEditMenu
         ask "Size of the text in the Script Editor:" with sePrefGet("editor,fontsize")
         if it is empty or the result is "Cancel" then break
         put it into pItemName
         set the itemDelimiter to "|"
         -- (falls into the sizes below)
      case "Text Size|9"
      case "Text Size|10"
      case "Text Size|11"
      case "Text Size|12"
      case "Text Size|13"
      case "Text Size|14"
      case "Text Size|16"
      case "Text Size|18"
      case "Text Size|20"
      case "Text Size|24"
      case "Text Size|28"
      case "Text Size|36"
         set the itemDelimiter to "|"
         oxtIDESetScriptEditorTextSize the last item of pItemName
         if the result is not empty then
            answer error "That size cannot be used:" && the result & "."
         end if
         break
      case "Options|Variable Checking"
         sePrefSet "explicitVariables", (not sePrefGet("explicitVariables"))
         break
      case "Options|Live Errors"
         sePrefSet "editor,liveerrors", (not sePrefGet("editor,liveerrors"))
         break
      case "Options|Bracket Completion"
         sePrefSet "editor,bracketcompletion", (not sePrefGet("editor,bracketcompletion"))
         break
      case "Options|Bracket Highlighting"
         sePrefSet "editor,brackethighlighting", (not sePrefGet("editor,brackethighlighting"))
         break
      case "Options|Control Structure Completion"
         sePrefSet "editor,autocomplete", (not sePrefGet("editor,autocomplete"))
         break
      case "Options|Autocomplete"
         -- OXT-Beyond: the list of completions (see buildEditMenu). Ticking
         -- it ticks the old item's preference too, which a user may have
         -- unticked when it showed nothing, so that the list shows
         if sePrefGet("editor,showautocomplete") is true then
            sePrefSet "editor,showautocomplete", false
         else
            sePrefSet "editor,showautocomplete", true
            sePrefSet "editor,providercompletion", true
         end if
         break
      case "Options|Match Abbreviations"
         -- OXT-Beyond: see buildEditMenu
         sePrefSet "editor,autocompletehumps", (sePrefGet("editor,autocompletehumps") is false)
         break
      case "Options|Autoformat"
         sePrefSet "editor,autoformat", (not sePrefGet("editor,autoformat"))
         break
      case "Preferences"
         actionShowPreferences
         break
      case "Autocomplete Snippets..."
         actionAutocompleteSnippetManager
         break
   end switch
end handleEditMenuPick

private command handleDebugMenuPick pItemName
   if dispatchMenuPick("Debug", pItemName) then
      exit handleDebugMenuPick
   end if
   
   switch pItemName
      case "Show next"
         actionDebugShowNext
         break
      case "Step into"
         actionDebugStepInto
         break
      case "Step over"
         actionDebugStepOver
         break
      case "Step out"
         actionDebugStepOut
         break
      case "Stop"
         actionDebugStop
         break
      case "Run"
         actionDebugRun
         break
      case "Clear all Breakpoints"
         answer warning "Really clear all breakpoints from all open stacks?  This operation cannot be undone." with "Don't Clear" or "Clear"
         if it is "Clear" then 
            oxtDebuggerClearAllBreakpoints
            oxtSEUpdate false
         end if
         break
      case "Variables"
         sePaneShow "Variables"
         break
      case "Breakpoints"
         sePaneShow "Breakpoints"
         break
      case "Entry Point..."
         actionEditDebugEntry
         break
      case "Script Debug Mode"
         if oxtDebuggerEnabled() then
            oxtDebuggerDisable
         else
            oxtDebuggerEnable
         end if
         break
      case "Toggle Breakpoint"
         actionToggleBreakpoint
         break
      case "Add Variable Watch"
         seNewBreakpointDialog "watch"
         oxtSEUpdate
         break
   end switch
end handleDebugMenuPick

private command handleWindowMenuPick pItemName
   if dispatchMenuPick("Window", pItemName) then
      exit handleWindowMenuPick
   end if
   
   if pItemName is "Send Window to back" then
      actionSendWindowToBack
      exit handleWindowMenuPick
   end if
   
   if pItemName contains "Raise Next" then
      go stack the topstack
      exit handleWindowMenuPick
   end if
   
   if exists(pItemName) then
      lock screen
      go pItemName
      show pItemName
      unlock screen
   end if
end handleWindowMenuPick
     
private command handleHelpMenuPick pItemName
   if dispatchMenuPick("Help", pItemName) then
      exit handleHelpMenuPick
   end if
   
   switch pItemName
      case "Documentation Pane"
         sePaneShow "Documentation"
         break
      case "Dictionary"
      case "Resource Center"
      case "Start Center"
         oxtIDEOpenPalette pItemName
         break
      case "User Guide"
         oxtIDELaunchResource pItemName
         break
      case "About LiveCode"
         oxtIDEOpenPalette "About"
         break
   end switch
end handleHelpMenuPick

#########

private function toggleMenuItem pItem, pHilited
   if pHilited then
      return "!c" & pItem
   end if
   return "!n" & pItem
end toggleMenuItem

private function enableMenuItem pItem, pEnabled
   if pEnabled then
      return pItem
   end if
   return "(" & pItem
end enableMenuItem

private function modifyMenu pMenuName, pMenu
   if the last char of pMenu is not return then
      put return after pMenu
   end if
   
   local tModifiedMenu
   dispatch "revHookBuildScriptEditorMenu" to me with pMenuName, pMenu, tModifiedMenu
   if it is not "handled" then
      put pMenu into tModifiedMenu
   end if
   return tModifiedMenu
end modifyMenu

private function dispatchMenuPick pMenuName, pWhich
   dispatch "revHookScriptEditorMenuPick" to me with pMenuName, pWhich
   return it is "handled"
end dispatchMenuPick
