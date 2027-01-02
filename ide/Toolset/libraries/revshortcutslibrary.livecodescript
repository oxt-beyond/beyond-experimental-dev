script "revshortcutslibrary"
-- Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
-- (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
-- Tom Perry (2023-2024); its Git history and CHANGELOG.md say what changed.

on extensionInitialize
   // SN-2015-05-13: [[ Bug 15365 ]] Make sure that we don't catch
   //  extensionInitialize message if we are not the target
   if the target is not me then
      pass "extensionInitialize"
   end if
   insert the script of me into front
end extensionInitialize

on extensionFinalize
   remove the script of me from front
end extensionFinalize

on revNewTool
   -- OXT-Beyond: one that is sent to a plugin, or to another library, goes on
   -- to it. It ended here while the pointer tool was the one before. This
   -- library is sent its own.
   if the long id of the target is not the long id of me then
      pass revNewTool
   end if
   # AL-2015-03-26: [[ Bug 15045 ]] Deal with the newTool message correctly
   if the tool is "browse tool" then
      if the long id of me is in the frontScripts then
         remove script of me from front
         insert script of me into back
         go (the topStack) -- keyboard focus for shortcuts to the running stack
      end if
   else if the tool is "pointer tool" then
      if the long id of me is in the backScripts then
         remove script of me from back
         insert script of me into front
      end if
   end if
end revNewTool

# OK-2008-03-19 : gREVSuppressMessages was being used with no declaration in multiple places
global gREVSuppressMessages


on arrowKey pDirection, pTarget
   if pTarget is empty then
      put the long id of the target into pTarget
   end if
   
   // SN-2015-06-25: [[ Bug 15515 ]] <the target> is the name of the target
   if word 1 of pTarget is "button" and the arm of pTarget then pass arrowKey
   
   if the navigationArrows and (not oxtOKTarget() and (the optionKey is down or (the selectedField is empty and (the selObj) is empty) or (the selectedField is not empty and oxtTargetStack(the long id of the selectedField) is not the short name of the topStack))) then
      set the defaultStack to the topStack
      if pDirection is "left" then pass arrowKey to top
      if pDirection is "right" then pass arrowKey to top
      if not gREVSuppressMessages or (gREVSuppressMessages and oxtOKTarget()) then pass arrowKey
   end if
   
   if the selectedField is not empty and (not gREVSuppressMessages or (gREVSuppressMessages and oxtOKTarget())) then pass arrowKey
   
   local tStack
   put oxtTargetStack(line 1 of (the selObj)) into tStack
   
   if the mode of stack tStack is 1 \
         and (tStack is line 1 of the openStacks or tStack is the short name of the topStack) \
         and word 1 of (the selobj) is not "card" and word 1 of (the selobj) is not "stack" then
      
      lock screen
      
      if the commandKey is down and the optionKey is down and the number of lines in (the selObj) > 1 then
         --align
         if pDirection is "up" then put "top" into pDirection
         if pDirection is "down" then put "bottom" into pDirection
         local tPosition
         do "put the" && pDirection && "of the" && line 1 of (the selObj) && "into tPosition"
         repeat for each line l in (the selObj)
            do "set the" && pDirection && "of" && l && "to" && tPosition
         end repeat
      else
         # OK-2008-03-19 : Previously was using lDistance with no declaration
         # It apears that this is mean to be a script local so I changed it.
         local tDistance
         
         if the shiftkey is down then
            put 10 into tDistance 
         else
            put 1 into tDistance
         end if
         
         -- (the controls an installed example was built with stay where
         -- they are: a click on a lesson in the Edit tool selects its page,
         -- and each arrow key then moved the lesson's layout by a pixel)
         local tNudge
         put oxtShortcutsNudgeable(the selObj, tStack) into tNudge
         if tNudge is not empty then
            oxtIDENudgeControls tNudge, pDirection, tDistance
         end if
         
         oxtSendDimensionsUpdate
         unlock screen
         exit to top
      end if
   end if
   pass arrowKey
end arrowKey

-- The controls of pObjects (the selected ones, of the stack pStack) that
-- the arrow keys may nudge: all of them, but for an example of this
-- install's Resources/Examples (tools/examples builds them, and marks
-- each with the highest id it gave a control, cOXTBuiltTopId). There only
-- the controls made since are nudged, the reader's own; a copy of the
-- example saved elsewhere is the reader's, and all of it is nudged.
private function oxtShortcutsNudgeable pObjects, pStack
   local tTop, tFolder, tFile, tObj, tOut, tError
   try
      put the cOXTBuiltTopId of stack pStack into tTop
      if tTop is not an integer or tTop < 1 then
         return pObjects
      end if
      set the itemDelimiter to slash
      put item 1 to -2 of oxtEnvironmentToolsetPath() & "/Resources/Examples/" into tFolder
      set the itemDelimiter to comma
      put the effective filename of stack pStack into tFile
      if not (tFile begins with tFolder) then
         return pObjects
      end if
      repeat for each line tObj in pObjects
         if the id of tObj > tTop then
            put tObj & return after tOut
         end if
      end repeat
      delete the last char of tOut
      return tOut
   catch tError
      -- (whatever was not as expected: nudged, as always)
      return pObjects
   end try
end oxtShortcutsNudgeable

on commandKeyDown pWhich
   global gREVUIScriptShortcut, gREVScriptShortcut, gREVReverseGrouped, gREVScriptEdit, gREVShowStacks
   -- pass to object if rev stack focused
   -- pass to top -> menu bar if not
   -- don't send to menu bar to avoid duplicates if enabled
   --message box keyboard shortcuts
   if the short name of the focusedObject is "Message Field" \
         and oxtTargetStack(the focusedObject) is "Message Box" \
         and pWhich is among the items of "P,N,U" then
      pass commandKeyDown
   end if 
   
   --shortcuts in ask or answer
   if the mode of stack "ask dialog" is not 0 or the mode of stack "answer dialog" is not 0 then
      pass commandKeyDown
   end if
   
   -- OXT-Beyond: in the web IDE, the keys of the debugger while a script is
   -- paused (revDebuggerLibrary, which this script can be in front of).
   -- Before the keys below: Ctrl+; would take the selected objects' text
   -- style away.
   if oxtDebuggerKeyDone(pWhich) then
      exit commandKeyDown
   end if
   
   --keyboard shortcut in Script Editor
   if the short name of the focusedObject is "Script" \
         and char 1 to -2 of oxtTargetStack(the focusedObject) is "revPropertyPalette" \
         and pWhich is "F" then
      pass commandKeyDown
   end if
   
   if the optionKey is down and pWhich is "S" and the shiftKey is not down then
      --command-option-S saves all stacks
      local tOpenStacks
      put oxtFilterStacksList(the openStacks) into tOpenStacks
      repeat for each line tStack in tOpenStacks
         if the effective fileName of stack tStack is not empty
         then oxtSave tStack
         else oxtSaveAs tStack
      end repeat
      exit commandKeyDown
   end if
   
   if the shiftKey is not down then
      switch pWhich
         case "="
            if pWhich is "=" and the number of lines in (the selObj) > 1 then
               local tWidth
               put the width of the selObj into tWidth
               repeat for each line tObject in (the selObj)
                  set the width of tObject to tWidth
               end repeat
            end if
            break
         case ";"
            if the selectedObjects is not empty then
               repeat for each line l in (the selObj)
                  set the textStyle of l to empty
                  set the textSize of l to empty
                  set the textColor of l to empty
                  set the textFont of l to empty
               end repeat
            else
               set the textStyle of the selectedChunk to empty
               set the textSize of the selectedChunk to empty
               set the textColor of the selectedChunk to empty
               set the textFont of the selectedChunk to empty
            end if
            break
         case "7"
            if the mode of stack "revMessageWatcher" is not 0 then
               send "mouseUp" to btn "clear" of stack "revMessageWatcher"
            end if
            break
         default
            pass commandKeyDown
      end switch
   else
      switch pWhich
         case "?"
         case "/"
            if the optionKey is not down then
               oxtIDEHelpKeyPressed
            end if
            --      if the optionKey is down then revDocsToggle
            --      else
            --        revDocsToggle "show"
            --        send "menuPick" && quote & "Help Contents" & quote to btn "Help" of stack "revMenuBar"
            --      end if
            break
         case "="
         case "+"
            if the number of lines in (the selObj) > 1 then 
               put the height of the selObj into tWidth
               repeat for each line l in (the selObj)
                  set the height of l to tWidth
               end repeat
            end if
            break
         case "S"         
         case "C"
            // AL-2014-09-16: [[ Bug 13362 ]] Don't open script editor for IDE stacks unless gREVShowStacks is true
            local tTopStack
            put the topStack into tTopStack
            if oxtIDEStackIsIDEStack(tTopStack) and (not gREVShowStacks) then
               exit commandKeyDown
            end if
            
            -- tperry 13-1-24
            -- this was blocking the file save as shortcut, and was what I was looking for - for ages
            /*
            if pWhich is "S" then
               edit script of tTopStack
            else
               edit script of this card of tTopStack
            end if
            */
            
            if pWhich is "S" then
               if the shiftkey is down then
                  -- ctrl shift S pressed.  Should be save as shortcut
                  -- tperry, fixed 13-1-24
                  oxtIDEActionSaveStackAs the long id of the topStack 
               end if
            end if
            
            -- this sorts the shortcut for center text align
            -- tperry, fixed 13-1-24
            if pWhich is "C" then
               if the shiftkey is down then
                  oxtIDEActionAlign Center
               end if
               break
            end if
            
            # OK-2008-07-07: Bug 6710 - The exit to top is preventing the script editor from finishing its initialization,
            # I'm not 100% certain how safe this fix is but it seems to be working ok.
            --exit to top
            exit commandKeyDown
            break
      end switch
   end if
   
   if not gREVSuppressMessages or (gREVSuppressMessages and oxtOKTarget()) then pass commandKeyDown
end commandKeyDown

on returnKey
  # TH-2008-03-06 : Fix for bug 6014
  if not errorDisplayIsTopmost() then
    if the tool is "pointer tool" and (the selObj) is not empty \
        and (((the selectedLine) is empty and (the selectedText) is empty) \
        or the short name of the topStack is oxtTargetStack(line 1 of (the selObj)))
    then send "mouseDoubleUp" to the selObj
  end if
  
  if not gREVSuppressMessages or (gREVSuppressMessages and oxtOKTarget()) then 
    pass returnKey
  end if
end returnKey

# TH-2008-03-06 : This function returns true when revErrorDisplay is the topmost stack, it
# excludes stacks above it with higher modes ie. palettes, messagebox etc. This will
# determine whether or not the reverrordisplay stack is active/focused.
private function errorDisplayIsTopmost
  repeat for each line tStack in the openstacks
    if the mode of stack tStack > the mode of stack "revErrorDisplay" then
      next repeat
    end if
    if tStack is "revErrorDisplay" then
      return true
    else
      return false
    end if
  end repeat
end errorDisplayIsTopmost

on tabKey
   if the commandKey is down and the optionKey is down then
      --toggle tool
      if the tool is "pointer tool" then 
         oxtIDESetTool "browse"
      else 
         oxtIDESetTool "pointer"
      end if
      unlock cursor
      exit tabKey
   end if
   
   # OK-2008-05-05 : Ctrl+tab is the standard shortcut for switching between tabs
   # so if the script editor is focused then we hijack this shortcut for now.
   local tFocusObject
   if the focusedObject is not empty then
      put the long id of the focusedObject into tFocusObject
   end if
   
   local tStack
   
   if tFocusObject is not empty then
      put oxtTargetStack(the focusedObject) into tStack
      if the mainstack of stack tStack is the short name of oxtScriptEditorMain() then
         pass tabKey
      end if
   end if
   
   if the commandKey is down and the controlKey is down then
      --toggle palettes
      if there is a btn "toggle palettes" of stack "revMenuBar" then send "mouseUp" to btn "toggle palettes" of stack "revMenuBar" -- check exists first
   end if
   pass tabKey
end tabKey
