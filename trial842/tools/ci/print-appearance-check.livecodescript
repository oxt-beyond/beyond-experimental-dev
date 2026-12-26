script "OXTPrintAppearanceCheck"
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

-- The stack tools/ci/print_appearance_check.py prints twice, with the
-- system in the dark appearance and in the light one: a card with a control
-- of each kind that sets no colour of its own, and a field with a white
-- background of its own. It runs
--
--    <standalone engine> [-ui] tools/ci/print-appearance-check.livecodescript
--
-- (with -ui, so without a window, it prints with revpdfprinter alone).
--
-- Environment:
--    OXT_PRINT_LOG       the file to append lines to (below)
--    OXT_PRINT_LIBRARY   the PDF to print the card to with "open printing to
--                        pdf", which revpdfprinter writes
--    OXT_PRINT_SYSTEM    the PDF to print the card to with the system's own
--                        printing: Windows' "Microsoft Print to PDF", and on
--                        a Mac a print job that goes to a file
--    OXT_PRINT_BEFORE    the PNG files for snapshots of the card, as the
--    OXT_PRINT_AFTER     screen would show it, before and after it is printed
--    OXT_PRINT_SCREEN    and for two more on Windows: in the pixels of the
--    OXT_PRINT_LARGER    screen, whatever its scale is, and a fifth larger
--
-- The script logs
--
--    SCREEN <before or after> <the systemAppearance> <r,g,b> <r,g,b>
--                   before and after the card is printed: the effective
--                   backgroundColor of the card and the effective
--                   foregroundColor of a field. A page that left the light
--                   appearance behind it would show here, and in the
--                   snapshots
--    PRINTED <library or system> <the result of open printing>|<the result
--                   of close printing>
--    NOPRINTER <the printers there are>    when "Microsoft Print to PDF" is
--                   not one of them: nothing was printed with the system's
--    PART <left,top,right,bottom> <name>    where on the card something is
--                   drawn that Windows' theme has a picture of: a check box,
--                   the arrow of a menu. Its size on the page is measured
--                   against its size in the snapshot
--    SCALE <n>      on Windows, the screenPixelScale: 1.5 on a screen of 150
--                   percent, when the engine draws in its pixels
--    CHANGED <n>    how many times the stack was sent systemAppearanceChanged
--    DONE
--
-- and quits. The stack is never shown and nothing in it takes the keyboard
-- focus, so that a caret, a focus ring or a list's selection cannot make
-- two pages differ.

constant kStack = "PrintAppearance"
constant kPrinter = "Microsoft Print to PDF"

local sChanged

command logLine pText
   put pText & return after URL ("binfile:" & $OXT_PRINT_LOG)
end logLine

-- Called by the stack's systemAppearanceChanged handler, and by this
-- stack's own when it is the defaultStack
command printCheckChanged
   add 1 to sChanged
end printCheckChanged

on systemAppearanceChanged
   printCheckChanged
end systemAppearanceChanged

private function stackScript
   return "on systemAppearanceChanged" & return & \
         "   dispatch" && quote & "printCheckChanged" & quote && "to stack" && quote & "OXTPrintAppearanceCheck" & quote & return & \
         "end systemAppearanceChanged"
end stackScript

private command makeField pName, pRect, pText
   create field pName
   set the rect of field pName to pRect
   set the text of field pName to pText
end makeField

private command makeButton pName, pRect, pStyle
   create button pName
   if pStyle is not empty then
      set the style of button pName to pStyle
   end if
   set the rect of button pName to pRect
end makeButton

-- A check box or a radio button, chosen, without the frame that the hilite
-- puts round one made by a script
private command makeBox pName, pRect, pStyle
   makeButton pName, pRect, pStyle
   set the showBorder of button pName to false
   set the hiliteBorder of button pName to false
   set the hilite of button pName to true
end makeBox

private command makeMenu pName, pRect, pMode
   makeButton pName, pRect, "menu"
   set the menuMode of button pName to pMode
   set the text of button pName to "One" & return & "Two" & return & "Three"
end makeMenu

private command makeScrollbar pName, pRect, pStyle
   create scrollbar pName
   set the style of scrollbar pName to pStyle
   set the rect of scrollbar pName to pRect
   set the thumbPosition of scrollbar pName to 30000
end makeScrollbar

private command makeStack
   local tNumber
   create invisible stack kStack
   set the script of stack kStack to stackScript()
   set the rect of stack kStack to 60,80,460,520
   set the defaultStack to kStack

   -- Fields: words on the field's own ground, on the card's, in a list, on
   -- a colour of its own (whose words are the engine's to choose), and
   -- disabled; and the lines of a table
   makeField "Words", "20,20,190,46", "A field with words"
   makeField "Label", "20,52,190,74", "A label on the card"
   set the opaque of field "Label" to false
   set the showBorder of field "Label" to false
   makeField "List", "20,80,190,140", "One" & return & "Two" & return & "Three"
   set the listBehavior of field "List" to true
   set the hilitedLine of field "List" to 2
   makeField "White", "20,146,190,172", "White of its own"
   set the backgroundColor of field "White" to "255,255,255"
   makeField "Off", "20,178,190,204", "A field, disabled"
   disable field "Off"
   makeField "Table", "20,210,190,260", "One" & tab & "Two" & return & "Three" & tab & "Four"
   set the tabStops of field "Table" to 80
   set the hGrid of field "Table" to true
   set the vGrid of field "Table" to true

   -- Buttons and menus
   makeButton "Push", "210,20,380,44"
   makeButton "Dim", "210,50,380,74"
   disable button "Dim"
   makeButton "Down", "210,80,380,104"
   set the hilite of button "Down" to true
   makeBox "Check", "210,110,290,134", "checkbox"
   makeBox "Radio", "300,110,380,134", "radioButton"
   makeMenu "Option", "210,140,380,164", "option"
   makeMenu "Combo", "210,170,380,194", "comboBox"
   makeMenu "Pulldown", "210,200,380,224", "pulldown"
   makeButton "Square", "210,230,290,254", "rectangle"
   makeButton "Bare", "300,230,380,254", "transparent"

   -- Scrollbars, one so short that it has two arrows and nothing else, and a
   -- tab panel
   makeScrollbar "Bar", "20,270,190,286", "scrollbar"
   makeScrollbar "Slide", "20,292,190,316", "scale"
   makeScrollbar "Progress", "20,322,190,340", "progress"
   makeScrollbar "Stand", "366,264,382,340", "scrollbar"
   makeScrollbar "Little", "384,20,400,44", "scrollbar"
   makeMenu "Tabs", "20,350,380,426", "tabbed"

   -- A frame with a title, and shapes: a line's, an outline's and a
   -- filling's colours are the card's words' and ground
   create group "Frame"
   set the showBorder of group "Frame" to true
   set the showName of group "Frame" to true
   create field "Inside" in group "Frame"
   set the rect of field "Inside" to 220,290,280,312
   set the text of field "Inside" to "Inside"
   set the lockLocation of group "Frame" to true
   set the rect of group "Frame" to 210,264,290,340
   create graphic "Box"
   set the style of graphic "Box" to "rectangle"
   set the rect of graphic "Box" to 300,268,356,296
   create graphic "Disc"
   set the style of graphic "Disc" to "oval"
   set the opaque of graphic "Disc" to true
   set the rect of graphic "Disc" to 300,304,356,338

   repeat with tNumber = 1 to the number of controls of card 1 of stack kStack
      set the traversalOn of control tNumber of card 1 of stack kStack to false
   end repeat

   -- (made invisible, it stays hidden when it is opened, as it has to be
   -- for its card to be printed)
   go stack kStack
end makeStack

-- The places to measure, each without the frame of its control, the control's
-- name and what else there is, such as a slider's bar
private command logParts
   logLine "PART 210,111,227,133 a check box"
   logLine "PART 300,111,317,133 a radio button"
   logLine "PART 362,144,377,160 an option menu's arrow"
   logLine "PART 360,174,376,190 a combo box's arrow"
   logLine "PART 22,272,34,284 a scrollbar's left arrow"
   logLine "PART 368,266,380,278 a scrollbar's upper arrow"
   logLine "PART 387,23,397,30 a little arrow"
   logLine "PART 21,293,189,315 a slider's knob"
end logParts

-- A snapshot of the card, pTimes as large as the card
private command keepCard pTimes, pFile
   local tPicture
   export snapshot from rect "0,0,400,440" of card 1 of stack kStack at size round(400 * pTimes), round(440 * pTimes) \
         to tPicture as PNG
   put tPicture into URL ("binfile:" & pFile)
end keepCard

private command logScreen pWhen, pFile
   local tPicture
   export snapshot from card 1 of stack kStack to tPicture as PNG
   put tPicture into URL ("binfile:" & pFile)
   logLine "SCREEN" && pWhen && the systemAppearance \
         && the effective backgroundColor of card 1 of stack kStack \
         && the effective foregroundColor of field "Words" of stack kStack
end logScreen

private command printCard pWay
   local tOpened
   if pWay is "library" then
      open printing to pdf $OXT_PRINT_LIBRARY
   else
      if the platform is "Win32" then
         if kPrinter is not among the lines of the availablePrinters then
            logLine "NOPRINTER" && replaceText(the availablePrinters, return, ", ")
            exit printCard
         end if
         set the printerName to kPrinter
      end if
      set the printerOutput to "file:" & $OXT_PRINT_SYSTEM
      open printing
   end if
   put the result into tOpened
   print card 1 of stack kStack into 40,40,440,480
   close printing
   logLine "PRINTED" && pWay && tOpened & "|" & the result
end printCard

on startup
   logLine "INFO platform=" & the platform & " version=" & the version & " systemVersion=" & the systemVersion
   -- (a Mac's engine takes the system's appearance once startup is over)
   send "printCheck" to me in 1 second
end startup

on printCheck
   put 0 into sChanged
   try
      makeStack
      wait 500 milliseconds with messages
      logScreen "before", $OXT_PRINT_BEFORE
      logParts
      if the platform is "Win32" then
         logLine "SCALE" && the screenPixelScale
         keepCard the screenPixelScale, $OXT_PRINT_SCREEN
         keepCard 1.2 * the screenPixelScale, $OXT_PRINT_LARGER
      end if

      printCard "library"
      if the environment is not "command line" then
         printCard "system"
      end if

      wait 500 milliseconds with messages
      logScreen "after", $OXT_PRINT_AFTER
      logLine "CHANGED" && sChanged
   catch tError
      logLine "ERROR" && line 1 of tError
   end try
   logLine "DONE"
   quit
end printCheck
