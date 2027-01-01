script "oxt_linux_gtk_check"
-- Copyright (C) 2026 OXT-Beyond contributors.
--
-- This file is part of OXT-Beyond.
--
-- OXT-Beyond is free software; you can redistribute it and/or modify it under
-- the terms of the GNU General Public License v3 as published by the Free
-- Software Foundation.
--
-- OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
-- WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
-- FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
-- details.
--
-- You should have received a copy of the GNU General Public License
-- along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.

-- The stack of tools/ci/linux_gtk_check.py: a window with a control of each
-- kind that the desktop's theme draws, so that the engine has set up all it
-- uses of GTK. It writes to $OXT_GTK_CHECK_LOG, a line each:
--
--   CONTROLS count   the controls in the window, which has been drawn
--   ENV name=value   what a program that the engine starts is given
--   READY            it is done
--
-- then waits until there is a file $OXT_GTK_CHECK_LOG.quit, and quits.
--
-- With $OXT_GTK_CHECK_PICTURE, the path of a file, it makes a picture there of
-- another card, whose colour is no theme's, and writes
--
--   RECT name left,top,right,bottom   where a control is in it
--   INSIDE name red,green,blue        the colour of a field on a card that has
--                                     the theme's own
--   READY                             the picture is made
--
-- With $OXT_GTK_CHECK_FOLLOW it shows a window of its own and writes
--
--   TIMES plain theme   microseconds for four properties of a control that
--                       no theme has a say in, and for the theme's font and
--                       colours
--   READY
--   BAR width                    of the scrollbar that a new field gets
--   LOOKS font|size|colour|...   the theme's (both now and each time they change)

-- With $OXT_GTK_CHECK_DIALOGS, a list of "file", "folder", "color", "save", "path",
-- "paths", "place", "files" and "one", it opens these dialogs of the desktop's one after
-- another, and writes
--
--   READY               before the first
--   SAVE path           what came of the one to save a file
--   PATH it|the result  what came of one for a file, for files or for a folder that
--                       is given none to begin with ("path", "paths" and "place")
--   CHOSEN name         each file that came of "files" and "one", which are for the
--                       files in $OXT_GTK_CHECK_FILES and for one of them
--   RESULT text         and the result of these
--   CLOSED name         for each of them, once it was closed
--
-- and quits.
--
-- With $OXT_GTK_CHECK_RESIZE it shows a window for a user to resize, after it
-- has hidden it and made some other changes to it, and writes
--
--   WINDOW id            its window
--   READY                it is there
--   SIZE width,height    each time it has another size

constant kCardColour = "62,171,91"

local sLooks

on startup
   insert the script of me into back
   if $OXT_GTK_CHECK_FOLLOW is not empty then
      makeFollowed
      exit startup
   end if
   if $OXT_GTK_CHECK_DIALOGS is not empty then
      create stack "Dialogs"
      set the rect of stack "Dialogs" to 60, 60, 360, 260
      go stack "Dialogs"
      logLine "READY"
      send "openDialogs" to me in 300 milliseconds
      exit startup
   end if
   if $OXT_GTK_CHECK_RESIZE is not empty then
      makeResized
      exit startup
   end if
   if $OXT_GTK_CHECK_PICTURE is not empty then
      makeLook
      send "takePicture" to me in 500 milliseconds
      exit startup
   end if

   create stack "Themed"
   set the rect of stack "Themed" to 60, 60, 560, 420
   set the defaultStack to "Themed"

   aButton "standard", "", "20,20,140,45"
   aButton "checkbox", "", "20,60,140,80"
   aButton "radiobutton", "", "20,90,140,110"
   aButton "menu", "option", "20,120,140,145"
   aButton "menu", "comboBox", "20,155,140,180"
   aButton "menu", "tabbed", "20,190,240,340"

   create field "Scrolling"
   set the vScrollbar of field "Scrolling" to true
   set the text of field "Scrolling" to "Some" & return & "text"
   set the rect of field "Scrolling" to 160, 20, 300, 110

   aScrollbar "scrollbar", "320,20,336,180"
   aScrollbar "scale", "350,20,480,45"
   aScrollbar "progress", "350,60,480,80"

   go stack "Themed"
   send "report" to me in 1 second
end startup

private command aButton pStyle, pMenuMode, pRect
   local tName
   put pStyle && pMenuMode into tName
   create button tName
   set the style of button tName to pStyle
   if pMenuMode is not empty then
      set the menuMode of button tName to pMenuMode
      set the text of button tName to "One" & return & "Two"
   end if
   set the rect of button tName to pRect
end aButton

private command aScrollbar pStyle, pRect
   create scrollbar pStyle
   set the style of scrollbar pStyle to pStyle
   set the rect of scrollbar pStyle to pRect
end aScrollbar

private command makeLook
   local tName, tEnabled
   create stack "Look"
   set the rect of stack "Look" to 60, 60, 420, 300
   set the defaultStack to "Look"
   set the backgroundColor of card 1 of stack "Look" to kCardColour

   repeat for each item tName in "Field,Coloured,List,Clear"
      create field tName
   end repeat
   set the rect of field "Field" to 20, 20, 120, 60
   set the rect of field "Coloured" to 130, 20, 230, 60
   set the backgroundColor of field "Coloured" to "255,230,120"
   set the rect of field "List" to 240, 20, 340, 100
   set the listBehavior of field "List" to true
   set the vScrollbar of field "List" to true
   set the rect of field "Clear" to 20, 70, 120, 100
   set the opaque of field "Clear" to false

   repeat for each item tEnabled in "true,false"
      aSlider "Slider" && tEnabled, tEnabled
      aSlider "Upright" && tEnabled, tEnabled
      aMenu "option", "Menu" && tEnabled, tEnabled
   end repeat
   -- (as low as the Tools palette makes one, and as the Property Inspector has them)
   aSlider "Low", true
   aSlider "Lower", true
   aSlider "Narrow", true
   aMenu "comboBox", "Combo", true
   -- (both are off)
   aBox "checkbox", "Box"
   aBox "radiobutton", "Dot"
   aBar "Arrows"
   aBar "Bar"
   aBar "Bar off"
   set the rect of scrollbar "Slider true" to 20, 110, 180, 136
   set the rect of scrollbar "Slider false" to 20, 140, 180, 166
   set the rect of scrollbar "Upright true" to 200, 110, 226, 210
   set the rect of scrollbar "Upright false" to 230, 110, 256, 210
   set the rect of scrollbar "Low" to 190, 214, 350, 234
   set the rect of scrollbar "Lower" to 20, 214, 180, 230
   set the rect of scrollbar "Narrow" to 280, 140, 296, 208
   set the rect of button "Menu true" to 20, 180, 100, 204
   set the rect of button "Menu false" to 110, 180, 190, 204
   set the rect of button "Combo" to 270, 110, 350, 134
   set the rect of button "Box" to 304, 140, 328, 160
   set the rect of button "Dot" to 304, 162, 328, 182
   -- (one that is hardly longer than it is thick is a pair of small arrows)
   set the rect of scrollbar "Arrows" to 304, 186, 324, 210
   set the rect of scrollbar "Bar" to 332, 140, 348, 208
   set the rect of scrollbar "Bar off" to 260, 140, 276, 208
   disable scrollbar "Bar off"

   go stack "Look"
   focus on nothing
end makeLook

private command aSlider pName, pEnabled
   create scrollbar pName
   set the style of scrollbar pName to "scale"
   set the showValue of scrollbar pName to false
   set the endValue of scrollbar pName to 100
   set the thumbPosition of scrollbar pName to 60
   set the enabled of scrollbar pName to pEnabled
end aSlider

private command aMenu pMenuMode, pName, pEnabled
   create button pName
   set the style of button pName to "menu"
   set the menuMode of button pName to pMenuMode
   set the showName of button pName to false
   set the enabled of button pName to pEnabled
end aMenu

private command aBox pStyle, pName
   create button pName
   set the style of button pName to pStyle
   set the showName of button pName to false
end aBox

private command aBar pName
   create scrollbar pName
   set the style of scrollbar pName to "scrollbar"
   set the thumbSize of scrollbar pName to 32768
end aBar

private command makeFollowed
   local tPlain, tTheme, tTime
   create stack "Followed"
   set the rect of stack "Followed" to 60, 60, 360, 200
   set the defaultStack to "Followed"
   create button "Theme"
   go stack "Followed"

   -- (the least of a few: another program may be at work)
   repeat 4 times
      put the long milliseconds into tTime
      repeat 250 times
         get looksOfAnyTheme()
      end repeat
      put minOf(tPlain, the long milliseconds - tTime) into tPlain
      put the long milliseconds into tTime
      repeat 250 times
         get looksOfTheTheme()
      end repeat
      put minOf(tTheme, the long milliseconds - tTime) into tTheme
   end repeat
   logLine "TIMES" && round(tPlain * 4) && round(tTheme * 4)
   logLine "READY"
   send "followLooks" to me in 50 milliseconds
end makeFollowed

private function minOf pLeast, pTime
   if pLeast is empty then
      return pTime
   end if
   return min(pLeast, pTime)
end minOf

private function looksOfAnyTheme
   return the short name of button "Theme" & "|" & the style of button "Theme" \
         & "|" & the rect of button "Theme" & "|" & the visible of button "Theme"
end looksOfAnyTheme

private function looksOfTheTheme
   return the effective textFont of button "Theme" & "|" & the effective textSize of button "Theme" \
         & "|" & the effective backgroundColor of button "Theme" & "|" & the effective foregroundColor of button "Theme"
end looksOfTheTheme

private function widthOfTheBar
   local tWidth
   create field "New"
   set the vScrollbar of field "New" to true
   put the scrollbarWidth of field "New" into tWidth
   delete field "New"
   return tWidth
end widthOfTheBar

on followLooks
   local tLooks
   set the defaultStack to "Followed"
   put looksOfTheTheme() into tLooks
   if tLooks is not sLooks then
      logLine "BAR" && widthOfTheBar()
      logLine "LOOKS" && tLooks
      put tLooks into sLooks
   end if
   if there is a file ($OXT_GTK_CHECK_LOG & ".quit") then
      quit 0
   end if
   send "followLooks" to me in 50 milliseconds
end followLooks

-- (On a card with a colour of its own, a disabled field has that one)
private command logFields
   local tFrom
   create stack "Plain"
   set the rect of stack "Plain" to 60, 340, 260, 400
   set the defaultStack to "Plain"
   create field "Enabled"
   set the rect of field "Enabled" to 10, 10, 90, 50
   create field "Disabled"
   set the rect of field "Disabled" to 110, 10, 190, 50
   set the enabled of field "Disabled" to false
   import snapshot from rect "0,0,200,60" of this card
   repeat for each item tName in "Enabled,Disabled"
      put (30 * 200 + item 1 of the loc of field tName) * 4 into tFrom
      logLine "INSIDE" && tName && byteToNum(byte tFrom + 2 of the imageData of image 1) & comma & \
            byteToNum(byte tFrom + 3 of the imageData of image 1) & comma & byteToNum(byte tFrom + 4 of the imageData of image 1)
   end repeat
end logFields

on takePicture
   local i, tCard
   put the long id of card 1 of stack "Look" into tCard
   export snapshot from rect "0,0,360,240" of tCard to file $OXT_GTK_CHECK_PICTURE as PNG
   repeat with i = 1 to the number of controls of tCard
      logLine "RECT" && quote & the short name of control i of tCard & quote && the rect of control i of tCard
   end repeat
   logFields
   logLine "READY"
   send "quitWhenAsked" to me in 100 milliseconds
end takePicture

private command makeResized
   create stack "Resized"
   set the rect of stack "Resized" to 100, 100, 500, 400
   set the defaultStack to "Resized"
   go stack "Resized"
   wait 200 milliseconds with messages
   -- (what may have GDK set the window up once more)
   hide stack "Resized"
   set the decorations of stack "Resized" to "title,minimize"
   show stack "Resized"
   set the decorations of stack "Resized" to "default"
   wait 300 milliseconds with messages
   logLine "WINDOW" && the windowId of stack "Resized"
   logLine "READY"
   send "quitWhenAsked" to me in 100 milliseconds
end makeResized

on resizeStack pWidth, pHeight
   if $OXT_GTK_CHECK_RESIZE is not empty then
      logLine "SIZE" && pWidth & comma & pHeight
   end if
   pass resizeStack
end resizeStack

on report
   local tLine
   logLine "CONTROLS" && the number of controls of card 1 of stack "Themed"
   logLine "WINDOW" && the windowId of stack "Themed"
   repeat for each line tLine in shell("env")
      logLine "ENV" && tLine
   end repeat
   logLine "READY"
   send "quitWhenAsked" to me in 100 milliseconds
end report

on openDialogs
   local tName
   repeat for each item tName in $OXT_GTK_CHECK_DIALOGS
      switch tName
         case "file"
            answer file "Choose" with $OXT_GTK_CHECK_LOG
            break
         case "folder"
            answer folder "Choose" with "/tmp"
            break
         case "color"
            answer color with "0,0,255"
            break
         case "save"
            ask file "Save" with "/tmp/start"
            logLine "SAVE" && it
            break
         case "path"
            answer file "Choose"
            logLine "PATH" && it & "|" & the result
            break
         case "paths"
            answer files "Choose"
            logLine "PATH" && it & "|" & the result
            break
         case "place"
            answer folder "Choose"
            logLine "PATH" && it & "|" & the result
            break
         case "files"
            -- (a type can come from a list that has an empty one)
            answer files "Choose" with $OXT_GTK_CHECK_FILES & "/all/" with type "All files|*|" or type "" or type "Text|txt|" or type "No more"
            logChosen it, the result
            break
         case "one"
            answer file "Choose" with $OXT_GTK_CHECK_FILES & "/one/"
            logChosen it, the result
            break
      end switch
      -- (what was to be drawn in it comes now)
      wait 200 milliseconds with messages
      logLine "CLOSED" && tName
   end repeat
   quit 0
end openDialogs

private command logChosen pFiles, pResult
   local tFile
   set the itemDelimiter to slash
   repeat for each line tFile in pFiles
      logLine "CHOSEN" && item -1 of tFile
   end repeat
   logLine "RESULT" && pResult
end logChosen

on quitWhenAsked
   if there is a file ($OXT_GTK_CHECK_LOG & ".quit") then
      quit 0
   else
      send "quitWhenAsked" to me in 100 milliseconds
   end if
end quitWhenAsked

on logLine pLine
   open file $OXT_GTK_CHECK_LOG for "UTF-8" append
   write pLine & linefeed to file $OXT_GTK_CHECK_LOG
   close file $OXT_GTK_CHECK_LOG
end logLine
