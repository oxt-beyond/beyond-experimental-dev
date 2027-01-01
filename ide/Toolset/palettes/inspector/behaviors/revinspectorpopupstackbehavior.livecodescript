script "revInspectorPopupStackBehavior"
-- Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
-- (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
-- Seth Morrow (2026), Tom Perry (2025-2026) and Stam Kapetanakis (2026);
-- its Git history and CHANGELOG.md say what changed.

local sTarget

on setAsBehavior pTarget
   dispatch "setAsBehavior" to oxtIDEInspectorBehavior() with the long id of this me
   set the behavior of pTarget to the long id of this me
end setAsBehavior

on preOpenStack
   local tMargin
   put the paletteMargin of me into tMargin
   lock messages
   set the style of the templatebutton to "standard"
   set the width of the templatebutton to "82"
   set the height of the templatebutton to "22"
   set the traversalon of the templatebutton to true
   set the default of the templatebutton to true
   create button "OK"
   
   // In LC 9.0 DP-7 you can resize the inspector window, by putting all the contents in a group "inspector" 
   // and adding a vScrollbar to the group
   // but 'modeless stack X' breaks the vScrollbar of groups, so ensure the popup stack has the correct 
   // height before going 'modeless'
   set the height of me to the formattedHeight of group "inspector" of me + 2 * tMargin
   set the topright of button "OK" to the width of me -  tMargin, the height of me 
   set the resizable of me to false
   set the height of me to the height of me + the height of button "OK" of me + tMargin
   -- OXT-Beyond: the maxHeight the inspector gave the rows
   -- (inspectorLayoutGroups) is below the height with the OK button, and
   -- the Linux engine of 0.2.8 and before fought the window manager over
   -- the difference while the popup was open, a core of CPU busy
   -- (LittleNemo, 0.2.8 on Ubuntu 24.04, the Effects tab). The popup's
   -- limits now hold its own size.
   if the maxHeight of me < the height of me then
      set the maxHeight of me to the height of me
   end if

   reset the templatebutton
   
   -- this is a bit of a cheat, but stops input
   -- set the decorations of me to none -- not needed now
   set the style of me to "modeless" -- was modal, tperry 25-11-2025
   if the name of this stack contains "Gradient" then
      send "delayshowMe" to this stack in 1 milliseconds
   end if
   --
   
   
   unlock messages
end preOpenStack

on openStack
   lock screen
   lock messages
   ensureOnScreen
   show me
   unlock messages
   unlock screen
end openStack

on delayshowMe
   show this stack
   go this stack
   -- OXT-Beyond: placed as ensureOnScreen places it (this set its left
   -- to the right of the topstack, which by now is this stack: it moved
   -- across by its own width, and onto the object being edited)
   ensureOnScreen
end delayshowMe

on ensureOnScreen
   if there is a stack "revPropertyInspector 1" then
      -- OXT-Beyond: beside the inspector, where it covers neither the
      -- inspector nor, when there is room, the object being edited
      -- (richmond62 on rc.6.3: the Stroke gradient dialog opened on top of
      -- the graphic); only where nothing fits, over the inspector as before
      if placeBesideInspector() then exit ensureOnScreen
      -- appear like a modal dialog if the inspector is open -- tperry 10-01-2025
      set the loc of me to the loc of stack "revPropertyInspector 1"
   else
      if (the right of oxtIDEStackOfObject(sTarget) + 5 + the width of me) < item 3 of the screenrect then
         set the left of me to the right of oxtIDEStackOfObject(sTarget) + 5
      else
         set the right of me to the left of oxtIDEStackOfObject(sTarget) - 5
      end if
   end if
end ensureOnScreen

-- Beside the inspector, never over it (a popup behind the inspector was
-- lost there, which revInspectorBehavior's gluetoLeft was made for): to
-- its right, else its left, at its top (moved to stay on the screen), else
-- below it or above it, at its left; a place is taken only when the
-- window fits on the screen there and does not cover the object the
-- inspector shows. If every place that fits covers it, to the inspector's
-- left as before, else its right. The screen is the one the inspector is
-- on. True when one was taken.
-- OXT-Beyond: the places are measured with the windows' frames (their
-- title bars and borders), taken from the inspector's, as the popup's own
-- is not drawn yet. Measured without them, "below" put the popup's title
-- bar under the inspector's bottom edge (seen on Linux, 0.2.8). Where no
-- place fits with the frames (a small screen: a Mac's 1024 by 768), the
-- places are measured without them as before, so that the popup is still
-- placed beside the inspector rather than over it; each pass ("avoid",
-- then "any") is tried with the frames first.
private function placeBesideInspector
   local tPass
   repeat for each item tPass in "avoid,any"
      if placeBesideInspectorIn(tPass, true) then return true
      if placeBesideInspectorIn(tPass, false) then return true
   end repeat
   return false
end placeBesideInspector

-- One pass of placeBesideInspector: pPass "avoid" (the places that do not
-- cover the object) or "any"; pWithFrames whether the windows' frames are
-- measured. True when a place was taken.
private function placeBesideInspectorIn pPass, pWithFrames
   local tInspector, tScreen, tAvoid, tW, tH, tTop, tLeft, tRect, tPlace, tPlaces
   local tFrame, tContent, tFL, tFT, tFR, tFB
   put the rect of stack "revPropertyInspector 1" into tContent
   put the effective rect of stack "revPropertyInspector 1" into tFrame
   if pWithFrames and the number of items of tFrame is 4 then
      put max(0, item 1 of tContent - item 1 of tFrame) into tFL
      put max(0, item 2 of tContent - item 2 of tFrame) into tFT
      put max(0, item 3 of tFrame - item 3 of tContent) into tFR
      put max(0, item 4 of tFrame - item 4 of tContent) into tFB
      put tFrame into tInspector
   else
      put 0 into tFL
      put 0 into tFT
      put 0 into tFR
      put 0 into tFB
      put tContent into tInspector
   end if
   put line (the screen of stack "revPropertyInspector 1") of the working screenRects into tScreen
   if the number of items of tScreen is not 4 then put the working screenRect into tScreen
   put objectScreenRect() into tAvoid
   put the width of me + tFL + tFR into tW
   put the height of me + tFT + tFB into tH
   put max(item 2 of tScreen, min(item 2 of tInspector, item 4 of tScreen - tH)) into tTop
   put max(item 1 of tScreen, min(item 1 of tInspector, item 3 of tScreen - tW)) into tLeft
   if pPass is "avoid" then
      put "right,left,below,above" into tPlaces
   else
      put "left,right" into tPlaces
   end if
   repeat for each item tPlace in tPlaces
      switch tPlace
         case "right"
            put item 3 of tInspector + 5, tTop, item 3 of tInspector + 5 + tW, tTop + tH into tRect
            break
         case "left"
            put item 1 of tInspector - 5 - tW, tTop, item 1 of tInspector - 5, tTop + tH into tRect
            break
         case "below"
            put tLeft, item 4 of tInspector + 5, tLeft + tW, item 4 of tInspector + 5 + tH into tRect
            break
         case "above"
            put tLeft, item 2 of tInspector - 5 - tH, tLeft + tW, item 2 of tInspector - 5 into tRect
            break
      end switch
      if item 1 of tRect < item 1 of tScreen or item 3 of tRect > item 3 of tScreen or \
            item 2 of tRect < item 2 of tScreen or item 4 of tRect > item 4 of tScreen then
         next repeat
      end if
      if pPass is "avoid" and tAvoid is not empty and rectsOverlap(tRect, tAvoid) then next repeat
      set the rect of me to item 1 of tRect + tFL, item 2 of tRect + tFT, \
            item 3 of tRect - tFR, item 4 of tRect - tFB
      return true
   end repeat
   return false
end placeBesideInspectorIn

-- Where on the screen the selected object is, or empty; kept from the
-- first time, as the selection can be gone by the time the gradient
-- popup is shown (its window took the focus)
local sObjectScreenRect
private function objectScreenRect
   local tObject, tStack, tRect
   put line 1 of oxtIDESelectedObjects() into tObject
   if tObject is empty or not exists(tObject) then return sObjectScreenRect
   put oxtIDEStackOfObject(tObject) into tStack
   if tStack is empty or not exists(tStack) then return sObjectScreenRect
   if word 1 of tObject is "stack" then
      put the rect of tStack into sObjectScreenRect
   else
      put the rect of tObject into tRect
      put item 1 of tRect + the left of tStack, item 2 of tRect + the top of tStack, \
            item 3 of tRect + the left of tStack, item 4 of tRect + the top of tStack into sObjectScreenRect
   end if
   return sObjectScreenRect
end objectScreenRect

private function rectsOverlap pA, pB
   return item 1 of pA < item 3 of pB and item 1 of pB < item 3 of pA and \
         item 2 of pA < item 4 of pB and item 2 of pB < item 4 of pA
end rectsOverlap

on closeStack
   set the destroystack of me to true
   dismissPopup
end closeStack

on editorValueChanged pProperty, pValue, pLockUpdates
   -- OXT-Beyond, from HyperXTalk (Stam Kapetanakis): nothing to tell an
   -- editor that has gone
   if not targetExists() then
      exit editorValueChanged
   end if
   try
      dispatch "valueChanged" to sTarget with pProperty, pValue
   catch tError
      dismissPopup
   end try
end editorValueChanged

on mouseUp
   if the long id of the target is the long id of button "OK" of me then
      dismissPopup
      set the destroystack of me to true
      close this stack
   end if
end mouseUp

-- OXT-Beyond, from HyperXTalk (Stam Kapetanakis): the editor this popup
-- reports to can have been deleted with the inspector's rows (another
-- object selected); OK and closing the popup then raised "Chunk: can't
-- find background" from sending to it
private function targetExists
   return sTarget is not empty and exists(sTarget)
end targetExists

-- Tells the editor the popup is done with, if the editor is still there
private command dismissPopup
   if targetExists() then
      send "popupDismissed" to sTarget in 0 millisecs
   end if
end dismissPopup

setProp editorTarget pTarget
   put pTarget into sTarget
end editorTarget

-- OXT-Beyond: the editor this popup reports to, so that the inspector it
-- is in can close its own popups when it closes
getProp editorTarget
   return sTarget
end editorTarget
