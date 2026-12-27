script "OXTAppearanceCheck"
/*
Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

-- Run by tools/ci/appearance_check.py, which starts this standalone engine
-- on its own X server with GSettings' keyfile backend in a folder of its
-- own ($OXT_APPEARANCE_KEYFILE), the desktop set to dark there. Each step
-- writes one line to $OXT_APPEARANCE_LOG: the step, the systemAppearance
-- and how many systemAppearanceChanged messages have come so far. The
-- Python script decides what passes.
--
--   DEFAULT   the useDesktopAppearance as the engine starts, and the
--             systemAppearance: false and light
--   OPTIN     after setting it to true, on a dark desktop: dark, 1
--   SWITCH    after the desktop's color-scheme goes to "default": light, 2
--   BACK      and to "prefer-dark" again: dark, 3
--   OPTOUT    after setting it to false: light, 4
--   QUIET     the desktop switched while it is false: light, still 4
--
-- With $OXT_APPEARANCE_WORDS set it is started again, once with a dark GTK
-- theme and once with a light one, for the words of a stack made before
-- there was a dark appearance: one that gives its card and some controls a
-- light colour and leaves the colour of the words to the engine, which drew
-- them black. DEFAULT as above, then a line for each control of kOldControls:
--
--   WORDS     the control, its effective foregroundColor, and the colour
--             its words are drawn in (inkOf)

constant kOldStack = "OXTOldStack"
constant kOldControls = "White,Label,Check,Light,Night,Plain"

local sChanged

command logLine pText
   put pText & return after URL ("binfile:" & $OXT_APPEARANCE_LOG)
end logLine

-- Replaces the keyfile in one step, as a settings tool does, so that
-- GSettings sees one change, not an empty file first
command writeScheme pScheme
   local tFile, tTemp
   put $OXT_APPEARANCE_KEYFILE into tFile
   put tFile & ".new" into tTemp
   put "[org/gnome/desktop/interface]" & return & "color-scheme='" & pScheme & "'" & return into URL ("binfile:" & tTemp)
   rename file tTemp to tFile
   logLine "WROTE" && pScheme && the result
end writeScheme

-- Waits, handling messages, until more than pCount messages have come or
-- pMax milliseconds have passed
command waitForMessage pCount, pMax
   local tEnd
   put the milliseconds + pMax into tEnd
   repeat while sChanged <= pCount and the milliseconds < tEnd
      wait 50 milliseconds with messages
   end repeat
end waitForMessage

command step pName
   logLine pName && the systemAppearance && sChanged
end step

on openStack
   -- (the old stack's openStack comes here too)
   if the short name of the target is kOldStack then exit openStack
   if $OXT_APPEARANCE_WORDS is empty then
      send "runCheck" to me in 200 milliseconds
   else
      send "runWords" to me in 200 milliseconds
   end if
end openStack

on runCheck
   put 0 into sChanged
   logLine "INFO platform=" & the platform & " version=" & the version & " processor=" & the processor
   try
      logLine "DEFAULT" && the useDesktopAppearance && the systemAppearance && sChanged

      set the useDesktopAppearance to true
      waitForMessage 0, 3000
      step "OPTIN"

      writeScheme "default"
      waitForMessage 1, 8000
      step "SWITCH"

      writeScheme "prefer-dark"
      waitForMessage 2, 8000
      step "BACK"

      set the useDesktopAppearance to false
      waitForMessage 3, 3000
      step "OPTOUT"

      writeScheme "default"
      waitForMessage 4, 4000
      step "QUIET"
   catch tError
      logLine "ERROR" && tError
   end try
   logLine "QUIT" && the milliseconds
   quit
end runCheck

on systemAppearanceChanged
   add 1 to sChanged
   logLine "MESSAGE" && the systemAppearance && sChanged
end systemAppearanceChanged

private command makeOldStack
   create stack kOldStack
   set the defaultStack to kOldStack
   set the rect of stack kOldStack to 20,20,500,200
   set the backgroundColor of card 1 of stack kOldStack to "236,240,245"

   -- on a light colour: a field's own, the card's for a field and a check
   -- box with none, a button's own
   create field "White"
   set the rect of field "White" to 20,20,230,50
   set the backgroundColor of field "White" to "255,255,255"
   set the text of field "White" to "Ab Cd"
   create field "Label"
   set the rect of field "Label" to 250,20,460,50
   set the opaque of field "Label" to false
   set the showBorder of field "Label" to false
   set the text of field "Label" to "Ab Cd"
   create button "Check"
   set the style of button "Check" to "checkbox"
   set the rect of button "Check" to 20,70,230,95
   set the label of button "Check" to "Ab Cd"
   create button "Light"
   set the style of button "Light" to "rectangle"
   set the rect of button "Light" to 250,70,460,95
   set the backgroundColor of button "Light" to "255,240,180"
   set the label of button "Light" to "Ab Cd"

   -- and not: a field with a dark colour of its own, and a button that the
   -- theme draws
   create field "Night"
   set the rect of field "Night" to 20,120,230,150
   set the backgroundColor of field "Night" to "40,48,64"
   set the text of field "Night" to "Ab Cd"
   create button "Plain"
   set the style of button "Plain" to "standard"
   set the rect of button "Plain" to 250,120,460,150
   set the label of button "Plain" to "Ab Cd"
end makeOldStack

-- The colour of the words in the control's picture: of all the colours in
-- it, the one furthest from the one there is most of. Its border is left
-- out, and a check box's box
private function inkOf pName
   local tRect, tData, tKey, tCount, tFace, tMost, tInk, tFurthest, tDistance
   put the rect of control pName of card 1 of stack kOldStack into tRect
   add 4 to item 1 of tRect
   add 4 to item 2 of tRect
   subtract 4 from item 3 of tRect
   subtract 4 from item 4 of tRect
   if the style of control pName of card 1 of stack kOldStack is "checkbox" then add 20 to item 1 of tRect

   set the defaultStack to kOldStack
   import snapshot from rect tRect of card 1 of stack kOldStack
   put the imageData of the last image of card 1 of stack kOldStack into tData
   delete the last image of card 1 of stack kOldStack
   repeat for each byte tByte in tData
      put byteToNum(tByte) & comma after tKey
      if the number of items of tKey is 4 then
         add 1 to tCount[item 2 to 4 of tKey]
         put empty into tKey
      end if
   end repeat

   repeat for each key tKey in tCount
      if tMost is empty or tCount[tKey] > tMost then
         put tCount[tKey] into tMost
         put tKey into tFace
      end if
   end repeat
   repeat for each key tKey in tCount
      put abs(item 1 of tKey - item 1 of tFace) + abs(item 2 of tKey - item 2 of tFace) \
            + abs(item 3 of tKey - item 3 of tFace) into tDistance
      if tFurthest is empty or tDistance > tFurthest then
         put tDistance into tFurthest
         put tKey into tInk
      end if
   end repeat
   return tInk
end inkOf

on runWords
   put 0 into sChanged
   logLine "INFO platform=" & the platform & " version=" & the version & " processor=" & the processor
   try
      makeOldStack
      logLine "DEFAULT" && the useDesktopAppearance && the systemAppearance && sChanged
      repeat for each item tName in kOldControls
         logLine "WORDS" && tName && the effective foregroundColor of control tName of card 1 of stack kOldStack && inkOf(tName)
      end repeat
   catch tError
      logLine "ERROR" && tError
   end try
   logLine "QUIT" && the milliseconds
   quit
end runWords
