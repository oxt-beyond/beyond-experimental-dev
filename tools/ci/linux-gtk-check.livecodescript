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

on startup
   insert the script of me into back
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

on report
   local tLine
   logLine "CONTROLS" && the number of controls of card 1 of stack "Themed"
   repeat for each line tLine in shell("env")
      logLine "ENV" && tLine
   end repeat
   logLine "READY"
   send "quitWhenAsked" to me in 100 milliseconds
end report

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
