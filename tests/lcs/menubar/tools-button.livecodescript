script "TestMenubarToolsButton"
/*
Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

-- The Tools button of the IDE's menu bar
-- (oxtMenubarToolsButtonScript in
-- ide/Toolset/palettes/menubar/revmenubar.livecodescript). With the
-- toolbar's icons hidden, a click on Tools drew its picture over its
-- label (forum, bwmilby, beyond-experimental #144): the button's script
-- put its icon back after a press, and setting a button's icon to another
-- image turns its showIcon on. These check that the script keeps the
-- showIcon as it was, off and on, and that the engine still turns it on,
-- which is why the script has to keep it.
--
-- The menu bar's script has syntax that compiles only in the IDE, so the
-- function is compiled on its own, from its file, as the script of a
-- button, and the script it returns is given to another button.

local sLibrary, sButton, sIcon, sPressed

on TestSetup
   local tText, tStart, tEnd, tEndText
   put textDecode(url ("binfile:" & TestGetIDERepositoryPath() & \
         "/Toolset/palettes/menubar/revmenubar.livecodescript"), "UTF-8") into tText
   -- (a checkout on Windows ends its lines with CR LF)
   replace numToChar(13) & numToChar(10) with return in tText
   put offset(return & "function oxtMenubarToolsButtonScript", tText) into tStart
   put "end oxtMenubarToolsButtonScript" into tEndText
   put offset(return & tEndText, tText, tStart) into tEnd
   if tStart is 0 or tEnd is 0 then
      throw "the Tools button's script is not there"
   end if
   create stack "TestMenubarToolsStack"
   set the defaultStack to "TestMenubarToolsStack"
   create button "library"
   put the long id of button "library" into sLibrary
   set the script of sLibrary to char tStart + 1 to tStart + tEnd + length(tEndText) of tText
   TestAssert "the function compiles", the result is empty

   create image "icon"
   put the id of it into sIcon
   create image "pressed"
   put the id of it into sPressed
   create button "Tools"
   put the long id of it into sButton
   dispatch function "oxtMenubarToolsButtonScript" to sLibrary
   set the script of sButton to the result
   TestAssert "the Tools button's script compiles", the result is empty
end TestSetup

on TestTeardown
   if there is a stack "TestMenubarToolsStack" then delete stack "TestMenubarToolsStack"
end TestTeardown

-- A press as the menu bar makes it: setButtonDepressed swaps the pressed
-- picture in and keeps the showIcon; the button's own script then puts
-- its picture back
private command __PressAndRelease pShowIcon
   set the cIcon of sButton to sIcon
   set the cDepressedIcon of sButton to sPressed
   set the icon of sButton to sIcon
   set the showIcon of sButton to pShowIcon
   send "mouseEnter" to sButton
   set the icon of sButton to the cDepressedIcon of sButton
   set the showIcon of sButton to pShowIcon
   send "mbRestoreButton" to sButton
end __PressAndRelease

--------------------------------------------------------------------------------

on TestSettingAnIconShowsIt
   set the icon of sButton to sIcon
   set the showIcon of sButton to false
   set the icon of sButton to sPressed
   TestAssert "the engine turns the showIcon on when the icon changes", \
         the showIcon of sButton
end TestSettingAnIconShowsIt

on TestIconsHiddenStayHidden
   __PressAndRelease false
   TestAssert "the picture is put back", the icon of sButton is sIcon
   TestAssert "the icons hidden stay hidden after a click", \
         not the showIcon of sButton
   TestAssert "the label is plain", the textStyle of sButton is "plain"
end TestIconsHiddenStayHidden

on TestIconsShownStayShown
   __PressAndRelease true
   TestAssert "the picture is put back", the icon of sButton is sIcon
   TestAssert "the icons shown stay shown after a click", the showIcon of sButton
end TestIconsShownStayShown
