script "CoreInterfaceTabbedButton"
/*
Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond, a fork of LiveCode Community.

LiveCode is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

LiveCode is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with LiveCode.  If not see <http://www.gnu.org/licenses/>.  */

-- How a tabbed button is drawn in the looks that the engine draws itself. (Those
-- of the systems are compared as pictures, by tools/ci/theme_check.py.)

local sLook

on TestSetup
   put the lookAndFeel into sLook
end TestSetup

on TestTeardown
   set the lookAndFeel to sLook
end TestTeardown

-- The rows of a picture of the button "tabs" that are black from side to side (but for a
-- corner: a line leaves it out where it turns)
private function _BlackRows
   local tData, tAlpha, tWidth, tHeight, tX, tY, tPixel, tBlack, tRows
   import snapshot from button "tabs"
   put the width of the last image into tWidth
   put the height of the last image into tHeight
   put the imageData of the last image into tData
   put the alphaData of the last image into tAlpha
   delete the last image

   repeat with tY = 0 to tHeight - 1
      put true into tBlack
      repeat with tX = 1 to tWidth - 1
         -- (where nothing is drawn, the picture is clear)
         put tY * tWidth + tX into tPixel
         if byteToNum(byte tPixel + 1 of tAlpha) < 255 or byteToNum(byte 4 * tPixel + 2 of tData) + \
               byteToNum(byte 4 * tPixel + 3 of tData) + byteToNum(byte 4 * tPixel + 4 of tData) > 0 then
            put false into tBlack
            exit repeat
         end if
      end repeat
      if tBlack then
         put tY & comma after tRows
      end if
   end repeat
   return tRows
end _BlackRows

on TestBoxInTheMacintoshLook
   local tRows
   set the lookAndFeel to "Macintosh"
   create button "tabs"
   set the style of button "tabs" to "menu"
   set the menuMode of button "tabs" to "tabbed"
   set the rect of button "tabs" to 40, 40, 160, 120

   -- The box is open where the chosen tab is: only its lower side is whole
   set the text of button "tabs" to "One" & return & "Two"
   set the menuHistory of button "tabs" to 1
   put _BlackRows() into tRows
   -- (without a screen the line above it, which is a shade of grey, is black, too)
   TestAssert "the lower side of the box:" && tRows, item 1 of tRows >= 78 and item -1 of tRows is 79

   -- Without tabs there is no gap. (The upper side was drawn to wherever what was in memory
   -- pointed to)
   set the text of button "tabs" to empty
   put _BlackRows() into tRows
   TestAssert "both sides of one without tabs:" && tRows, item 1 of tRows < 40 and item 2 of tRows >= 78 and item -1 of tRows is 79

   delete button "tabs"
end TestBoxInTheMacintoshLook
