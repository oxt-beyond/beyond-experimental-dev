script "CoreInterfaceSnapshotLargerControls"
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

-- OXT-Beyond: a control in a snapshot that is larger than the control is the
-- same picture, only larger. With the theme of Windows a check box, a radio
-- button, the arrow of a menu or of a scrollbar and a slider's knob kept the
-- size that they have on the screen: they were a quarter of it in a snapshot
-- four times as large, and on a printed page, which the engine draws in the
-- same way (engine/src/w32theme.cpp, MCThemeDraw; that code came from
-- LiveCode). On a page they are measured by
-- tools/ci/print_appearance_check.py.
--
-- An engine that is run without visual styles draws its own look, for which
-- this holds as well. (On a phone it is always that one.)
--
-- (An engine that draws in the pixels of the screen, but has no window, doesn't
-- know how small they are. On a Windows screen of 125 percent or more, arrows
-- are too large in its snapshot of the usual size, so run this test with a
-- window there. standalone-community.exe doesn't draw in these pixels.)

constant kTimes = 4

private command _MakeStack
   create stack "LargerControls"
   set the defaultStack to "LargerControls"
   set the rect of stack "LargerControls" to 0,0,400,300
end _MakeStack

private command _MakeButton pName, pStyle, pRect
   create button pName
   set the style of button pName to pStyle
   set the rect of button pName to pRect
   set the showName of button pName to false
   if pStyle is not "menu" then
      -- no frame round the box, which would be measured too
      set the showBorder of button pName to false
      set the hiliteBorder of button pName to false
   end if
end _MakeButton

private command _MakeScrollbar pName, pStyle, pRect
   create scrollbar pName
   set the style of scrollbar pName to pStyle
   set the rect of scrollbar pName to pRect
   set the showValue of scrollbar pName to false
   set the thumbPosition of scrollbar pName to 30000
end _MakeScrollbar

-- The brightness (0 to 255) of a pixel of an imageData
private function _Bright @pData, pPixel
   return (299 * byteToNum(byte 4 * pPixel + 2 of pData) + 587 * byteToNum(byte 4 * pPixel + 3 of pData) + \
         114 * byteToNum(byte 4 * pPixel + 4 of pData)) / 1000
end _Bright

-- The size of what is drawn in the place pPlace of the card ("width,height"
-- in points, "0,0" when nothing is): the box round the pixels that are of
-- another brightness than most, in a snapshot pTimes as large as the place on
-- the screen, whose own pixels are smaller than a point on a scaled one
private function _Drawn pPlace, pTimes
   local tData, tWidth, tHeight, tX, tY, tBright, tCount, tMost, tGround, tBox
   multiply pTimes by the screenPixelScale
   put round((item 3 of pPlace - item 1 of pPlace) * pTimes) into tWidth
   put round((item 4 of pPlace - item 2 of pPlace) * pTimes) into tHeight
   import snapshot from rect pPlace of this card at size tWidth, tHeight
   put the imageData of the last image into tData
   delete the last image
   repeat with tX = 0 to tWidth * tHeight - 1
      add 1 to tCount[round(_Bright(tData, tX))]
   end repeat
   put 0 into tMost
   repeat for each key tBright in tCount
      if tCount[tBright] > tMost then
         put tCount[tBright] into tMost
         put tBright into tGround
      end if
   end repeat
   repeat with tY = 0 to tHeight - 1
      repeat with tX = 0 to tWidth - 1
         if abs(_Bright(tData, tY * tWidth + tX) - tGround) < 60 then next repeat
         if tBox is empty then
            put tX, tY, tX + 1, tY + 1 into tBox
         else
            put min(item 1 of tBox, tX), min(item 2 of tBox, tY), max(item 3 of tBox, tX + 1), tY + 1 into tBox
         end if
      end repeat
   end repeat
   if tBox is empty then return "0,0"
   return (item 3 of tBox - item 1 of tBox) / pTimes, (item 4 of tBox - item 2 of tBox) / pTimes
end _Drawn

private command _Check pWhat, pPlace, pCanBeHidden
   local tUsual, tLarge, tOk, i
   put _Drawn(pPlace, 1) into tUsual
   put _Drawn(pPlace, kTimes) into tLarge
   put tUsual is not "0,0" or pCanBeHidden is true into tOk
   repeat with i = 1 to 2
      -- (soft edges count or not, depending on the size: on a Mac the arrow of
      -- an option menu is 12 points wide in one and 15 in the other)
      if abs(item i of tLarge - item i of tUsual) > max(1.5, item i of tUsual / 3) then put false into tOk
   end repeat
   TestDiagnostic the lookAndFeel & ":" && pWhat && "is" && tUsual && "points, and" && tLarge && "in a snapshot" \
         && kTimes && "times as large"
   TestAssert pWhat && "is as large as it should be in a larger snapshot", tOk
end _Check

on TestSnapshotLargerControls
   TestSkipIf "platform", "iPhone,Android"

   _MakeStack

   _MakeButton "Check", "checkbox", "10,10,40,34"
   set the hilite of button "Check" to true
   _Check "a check box", "10,10,30,34"

   _MakeButton "Radio", "radioButton", "50,10,80,34"
   set the hilite of button "Radio" to true
   _Check "a radio button", "50,10,70,34"

   -- the arrows of menus, inside their frames (a Mac's blue button ends at 125,
   -- and its edge is soft in the larger snapshot)
   _MakeButton "Option", "menu", "10,50,130,74"
   set the menuMode of button "Option" to "option"
   _Check "the arrow of an option menu", "112,54,127,70"

   _MakeButton "Combo", "menu", "10,90,130,114"
   set the menuMode of button "Combo" to "comboBox"
   _Check "the arrow of a combo box", "112,96,124,108"

   -- (Windows 11 shows its arrows only under the mouse, and a Mac has none)
   _MakeScrollbar "Bar", "scrollbar", "10,130,210,146"
   _Check "a scrollbar's arrow", "12,132,24,144", true

   -- (two arrows and nothing else, because it is so short)
   _MakeScrollbar "Little", "scrollbar", "230,130,246,154"
   _Check "a little arrow", "233,133,243,140"

   _MakeScrollbar "Slider", "scale", "10,160,210,184"
   _Check "a slider's knob", "86,161,118,183"

   delete stack "LargerControls"
end TestSnapshotLargerControls
