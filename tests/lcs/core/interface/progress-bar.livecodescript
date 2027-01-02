script "CoreInterfaceProgressBar"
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

-- How much of a progress bar is shown as done, in the looks that the engine
-- draws itself. (Those of the systems are compared as pictures, by
-- tools/ci/theme_check.py.)

local sLook

-- The bars are 200 pixels long and 20 thick. What is done is red, in blocks
-- of up to 9 pixels with 2 between them
constant kLength = 200
constant kBlock = 11

on TestSetup
   put the lookAndFeel into sLook
end TestSetup

on TestTeardown
   set the lookAndFeel to sLook
end TestTeardown

private command _Create pName, pStands, pFrom, pTo
   create scrollbar pName
   set the style of scrollbar pName to "progress"
   if pStands then
      set the rect of scrollbar pName to 40, 40, 60, 40 + kLength
   else
      set the rect of scrollbar pName to 40, 10, 40 + kLength, 30
   end if
   set the hiliteColor of scrollbar pName to "255,0,0"
   set the startValue of scrollbar pName to pFrom
   set the endValue of scrollbar pName to pTo
end _Create

-- How far the red goes: from the left, or from the bottom of a bar that stands
private function _Done pName, pValue
   local tData, tWidth, tHeight, tAt, tPixel, tDone
   set the thumbPosition of scrollbar pName to pValue
   import snapshot from scrollbar pName
   put the width of the last image into tWidth
   put the height of the last image into tHeight
   put the imageData of the last image into tData
   delete the last image

   put 0 into tDone
   repeat with tAt = 0 to max(tWidth, tHeight) - 1
      if tWidth > tHeight then
         put (tHeight div 2) * tWidth + tAt into tPixel
      else
         put (tHeight - 1 - tAt) * tWidth + tWidth div 2 into tPixel
      end if
      if byteToNum(byte 4 * tPixel + 2 of tData) > 200 and byteToNum(byte 4 * tPixel + 3 of tData) < 50 then
         put tAt + 1 into tDone
      end if
   end repeat
   return tDone
end _Done

-- That a bar whose value is pValue has pPercent of its length done
private command _CheckDone pWhat, pName, pValue, pPercent
   local tDone
   put _Done(pName, pValue) into tDone
   TestDiagnostic pWhat & ":" && tDone && "of" && kLength && "pixels at" && pValue
   if pPercent is 0 then
      TestAssert pWhat && "at" && pValue && "has nothing done", tDone is 0
   else
      TestAssert pWhat && "at" && pValue && "has" && pPercent & "% done", \
            abs(tDone - kLength * pPercent / 100) <= kBlock
   end if
end _CheckDone

on TestFromZero
   -- One that lies, from 0
   local tLook
   repeat for each item tLook in "Windows 95,Motif"
      set the lookAndFeel to tLook
      _Create "bar", false, 0, 100
      _CheckDone tLook, "bar", 0, 0
      _CheckDone tLook, "bar", 25, 25
      _CheckDone tLook, "bar", 50, 50
      _CheckDone tLook, "bar", 100, 100
      delete scrollbar "bar"
   end repeat
end TestFromZero

on TestStanding
   -- One that stands was full as soon as anything was done
   local tLook, tValue
   repeat for each item tLook in "Windows 95,Motif,Macintosh"
      set the lookAndFeel to tLook
      _Create "bar", true, 0, 100
      _CheckDone tLook, "bar", 0, 0
      _CheckDone tLook, "bar", 25, 25
      _CheckDone tLook, "bar", 50, 50
      _CheckDone tLook, "bar", 100, 100
      delete scrollbar "bar"
   end repeat

   -- It has as many blocks as one that lies
   repeat for each item tLook in "Windows 95,Motif"
      set the lookAndFeel to tLook
      _Create "lies", false, 0, 100
      _Create "stands", true, 0, 100
      repeat for each item tValue in "1,10,33,50,90"
         TestAssert tLook & ": as much is done of one that stands at" && tValue, \
               _Done("stands", tValue) is _Done("lies", tValue)
      end repeat
      delete scrollbar "lies"
      delete scrollbar "stands"
   end repeat
end TestStanding

on TestNotFromZero
   -- What is done is counted from the startValue, not from 0: this one was half full
   -- at its start
   local tStands
   set the lookAndFeel to "Windows 95"
   repeat for each item tStands in "false,true"
      _Create "bar", tStands, 100, 300
      _CheckDone "stands:" && tStands, "bar", 100, 0
      _CheckDone "stands:" && tStands, "bar", 150, 25
      _CheckDone "stands:" && tStands, "bar", 300, 100
      delete scrollbar "bar"

      _Create "bar", tStands, -50, 50
      _CheckDone "stands:" && tStands, "bar", -50, 0
      _CheckDone "stands:" && tStands, "bar", -25, 25
      _CheckDone "stands:" && tStands, "bar", 50, 100
      delete scrollbar "bar"
   end repeat
end TestNotFromZero

on TestFromHighToLow
   -- Nothing of it was ever done
   set the lookAndFeel to "Windows 95"
   _Create "bar", false, 100, 0
   _CheckDone "down", "bar", 100, 0
   _CheckDone "down", "bar", 75, 25
   _CheckDone "down", "bar", 0, 100
   delete scrollbar "bar"
end TestFromHighToLow

on TestVeryLow
   -- One that lies, and has room for a row of pixels or two inside of its border. (In the
   -- Macintosh look the engine stood still for ever: it divided by zero)
   local tLook, tHeight, tPicture, tWrong
   create invisible stack "Low bars"
   set the defaultStack to "Low bars"
   repeat for each item tLook in "Windows 95,Motif,Macintosh"
      set the lookAndFeel to tLook
      _Create "bar", false, 0, 100
      set the thumbPosition of scrollbar "bar" to 50
      repeat with tHeight = 0 to 24
         set the height of scrollbar "bar" to tHeight
         -- (the card with it: a bar without a height is no picture)
         put empty into tPicture
         export snapshot from rect "0,0,300,80" of card 1 of stack "Low bars" to tPicture as PNG
         if tPicture is empty then put tLook && tHeight & return after tWrong
      end repeat
      delete scrollbar "bar"
   end repeat
   delete stack "Low bars"
   TestAssertIs "every height is drawn", tWrong, empty
end TestVeryLow

on TestOneValue
   -- From one value to the same one there is nothing to do
   set the lookAndFeel to "Windows 95"
   _Create "bar", false, 7, 7
   _CheckDone "one value", "bar", 7, 0
   delete scrollbar "bar"
end TestOneValue
