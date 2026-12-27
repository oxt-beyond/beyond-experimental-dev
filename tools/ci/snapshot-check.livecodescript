script "OXTSnapshotCheck"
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

-- The part of tools/ci/snapshot_check.py that runs in the engine: it paints the stacks so
-- that every place in them can be told from the pixels around it, takes pictures of the
-- screen, and says what is in each. window-check.livecodescript makes the stacks and notes
-- the messages, and is a library beside this one.

-- As many of the pixels in a row are what tells a place from all others. (Not one less: ten
-- in a row can be of one colour, as those of a title bar are, and no more than ten)
constant kEnough = 11
-- Whose pixel it is, by its blue (a Mac's screen alters a colour a little)
constant kOwners = "Main,Other,Desktop"
constant kBlues = "255,160,96"

-- Black and white one after the other, in an order in which no ten are the same as ten
-- others (a linear feedback shift register's): across it is the red of a pixel, and down it
-- is the green
local sBits
-- How many pixels of the screen each place has in each direction
local sTimes

on snapshotCheckStart
   put "0110100111" into sBits
   repeat 1000 times
      put (char -3 of sBits + char -10 of sBits) mod 2 after sBits
   end repeat
end snapshotCheckStart

-- The stack shows an image of that, each pixel of it so many times as wide and as high.
-- (Then a picture of half the size shows places that are half as far apart.)
on snapshotCheckPaint pName, pTimes
   local tPixels
   put pTimes into sTimes
   put painted(pName, the width of stack pName, the height of stack pName, pTimes) into tPixels
   lock screen
   set the defaultStack to pName
   create image "paint"
   set the rect of image "paint" to 0, 0, the width of stack pName, the height of stack pName
   set the imageData of image "paint" to tPixels
   set the defaultStack to "Exchange"
   unlock screen
   -- (what came of the stack as it opened is the matter of window_check.py)
   windowCheckSettle
   get windowCheckGot()
end snapshotCheckPaint

-- (Black is where there is no more of it: only the screen is so wide and high)
private function painted pName, pWidth, pHeight, pTimes
   local tBlue, tBit, tBlack, tWhite, tNothing, tPixels
   put numToByte(item itemOffset(pName, kOwners) of kBlues) into tBlue
   repeat for each char tBit in char 1 to (pWidth div pTimes) of sBits
      repeat pTimes times
         put numToByte(0) & numToByte(255 * tBit) & numToByte(0) & tBlue after tBlack
         put numToByte(0) & numToByte(255 * tBit) & numToByte(255) & tBlue after tWhite
      end repeat
   end repeat
   repeat pWidth - the number of bytes in tBlack div 4 times
      put numToByte(0) & numToByte(0) & numToByte(0) & numToByte(0) after tNothing
   end repeat
   put tNothing after tBlack
   put tNothing after tWhite
   repeat for each char tBit in char 1 to (pHeight div pTimes) of sBits
      repeat pTimes times
         if tBit is 1 then
            put tWhite after tPixels
         else
            put tBlack after tPixels
         end if
      end repeat
   end repeat
   put empty into tNothing
   repeat pWidth times
      put numToByte(0) & numToByte(0) & numToByte(0) & numToByte(0) after tNothing
   end repeat
   repeat pHeight - the number of bytes in tPixels div (pWidth * 4) times
      put tNothing after tPixels
   end repeat
   return tPixels
end painted

-- A picture of the screen for the desktop to give (desktop_stand_in.py), which is not what
-- the windows show. The desktop can have more pixels than the screen that programs with X11
-- know: so many times as many across, and down
on snapshotCheckDesktop pFile, pTimes
   local tWidth, tHeight
   put item 3 of the screenRect * pTimes into tWidth
   put item 4 of the screenRect * pTimes into tHeight
   lock screen
   set the defaultStack to "Exchange"
   create image
   set the rect of the last image to 0, 0, tWidth, tHeight
   set the imageData of the last image to painted("Desktop", tWidth, tHeight, pTimes)
   export the last image to file pFile as PNG
   delete the last image
   unlock screen
end snapshotCheckDesktop

-- Which stack has this window, as the desktop hears of it ("x11:" and the number, in hex)
function snapshotCheckStackOf pWindow
   local tStack
   repeat for each line tStack in the openStacks
      if the windowId of stack tStack is baseConvert(item 2 of replaceText(pWindow, ":", comma), 16, 10) then
         return tStack
      end if
   end repeat
   return pWindow
end snapshotCheckStackOf

-- Takes a picture, and says what is in it
on snapshotCheckTake pWhat
   local tCount, tError
   set the defaultStack to "Exchange"
   put the number of images of card 1 of stack "Exchange" into tCount
   try
      do "import snapshot" && pWhat
      if the result is not empty then windowCheckSay "the result:" && the result
      if the number of images of card 1 of stack "Exchange" is tCount then
         windowCheckSay "no picture"
      else
         sayPicture
      end if
   catch tError
      windowCheckSay "an error:" && item 1 of line 1 of tError
   end try
end snapshotCheckTake

on snapshotCheckExport pWhat
   local tData, tError
   set the defaultStack to "Exchange"
   try
      do "export snapshot" && pWhat && "to tData as PNG"
      if the result is not empty then windowCheckSay "the result:" && the result
      if tData is empty then
         windowCheckSay "no picture"
      else
         create image
         set the text of the last image to tData
         sayPicture
      end if
   catch tError
      windowCheckSay "an error:" && item 1 of line 1 of tError
   end try
end snapshotCheckExport

-- What the result is after each of these pictures, when no message changes it: that of the
-- command before them, unless there is something to say about the picture
on snapshotCheckResults pPictures
   local tPicture, tLines, tResults
   put "snapshotCheckCommand" into tLines
   repeat for each line tPicture in pPictures
      put return & "import snapshot" && tPicture & return & "put quote & the result & quote & return after tResults" & \
            return & "delete the last image" after tLines
   end repeat
   set the defaultStack to "Exchange"
   lock messages
   do tLines
   unlock messages
   repeat for each line tPicture in tResults
      windowCheckSay "the result:" && tPicture
   end repeat
end snapshotCheckResults

on snapshotCheckCommand
   return "of a command"
end snapshotCheckCommand

private command sayPicture
   local tData, tWidth, tHeight, tRow, tColumn, tAcross, tDown, tAt, tOut
   put the width of the last image into tWidth
   put the height of the last image into tHeight
   put the imageData of the last image into tData
   delete the last image
   -- The row and the column in the middle
   put tHeight div 2 into tRow
   put tWidth div 2 into tColumn
   repeat with tAt = 0 to tWidth - 1
      put pixelAt(tData, (tRow * tWidth + tAt) * 4, 2) & return after tAcross
   end repeat
   repeat with tAt = 0 to tHeight - 1
      put pixelAt(tData, (tAt * tWidth + tColumn) * 4, 3) & return after tDown
   end repeat
   put placesAlong(tAcross) into tAcross
   put placesAlong(tDown) into tDown
   put "a picture of" && tWidth & "x" & tHeight & ", across" && tAcross & "; down" && tDown into tOut
   -- (when all of it is one part of one stack, every pixel is looked at)
   if comma is not in tAcross & tDown and word 1 of tAcross is among the items of kOwners and \
         word 1 of tDown is word 1 of tAcross then
      put othersIn(tData, tWidth, word 1 of tAcross, word 2 of tAcross, word 2 of tDown) into tAt
      if tAt > 0 then put "; and" && tAt && "pixels are not what is there" after tOut
   end if
   windowCheckSay tOut
end sayPicture

-- How many pixels are not those that this stack has from that column and row on
private function othersIn pData, pWidth, pName, pColumn, pRow
   local tOwner, tLine, tLength, tRow, tBit, tAt, tRight, tCount, tOthers, tPointer
   set the caseSensitive to true
   put pointerOver(pName) into tPointer
   put char itemOffset(pName, kOwners) of "MOD" into tOwner
   put pWidth * 4 into tLength
   put 0 into tOthers
   repeat with tRow = 0 to the number of bytes in pData div tLength - 1
      put char pRow + 1 + tRow of sBits into tBit
      put byte tRow * tLength + 1 to (tRow + 1) * tLength of pData into tLine
      -- (all rows of one colour are the same)
      if tLine is tRight[tBit] then next repeat
      put 0 into tCount
      repeat with tAt = 0 to pWidth - 1
         if pixelAt(tLine, tAt * 4, 2) is not char pColumn + 1 + tAt of sBits & tOwner or \
               pixelAt(tLine, tAt * 4, 3) is not tBit & tOwner then
            if (pColumn + tAt, pRow + tRow) is within tPointer then next repeat
            add 1 to tCount
         end if
      end repeat
      if tCount is 0 then put tLine into tRight[tBit]
      add tCount to tOthers
   end repeat
   return tOthers
end othersIn

-- The places of a stack that the mouse pointer can cover in a picture. A Mac without a screen
-- of its own, as GitHub's are, paints it there at times, just after the user has drawn an area
private function pointerOver pName
   local tX, tY
   if the platform is not "MacOS" then return "0,0,0,0"
   put (item 1 of the screenMouseLoc - the left of stack pName) div sTimes into tX
   put (item 2 of the screenMouseLoc - the top of stack pName) div sTimes into tY
   return tX - 4, tY - 4, tX + 20, tY + 26
end pointerOver

-- What tells the place of this pixel in one direction, and whose it is
private function pixelAt pData, pAt, pColor
   local tValue, tBlue
   put byteToNum(byte pAt + pColor of pData) into tValue
   put byteToNum(byte pAt + 4 of pData) into tBlue
   return char (tValue div 128 + 1) of "01" & char (tBlue div 64 + 1) of "-DOM"
end pixelAt

-- Which parts of which stacks are one after the other there
private function placesAlong pPixels
   local tBits, tOwners, tLine, tAt, tFirst, tCount, tOwner, tOther, tOut
   repeat for each line tLine in pPixels
      put char 1 of tLine after tBits
      put char 2 of tLine after tOwners
   end repeat
   put 0 into tOther
   put 1 into tAt
   repeat while tAt <= the number of chars in tBits
      put char tAt of tOwners into tOwner
      put 0 into tFirst
      if tOwner is not "-" and tAt + kEnough - 1 <= the number of chars in tBits then
         put offset(char tAt to tAt + kEnough - 1 of tBits, sBits) into tFirst
      end if
      put 0 into tCount
      if tFirst > 0 then
         repeat while tAt + tCount <= the number of chars in tBits and \
               char tAt + tCount of tBits is char tFirst + tCount of sBits and \
               char tAt + tCount of tOwners is tOwner
            add 1 to tCount
         end repeat
      end if
      if tCount >= kEnough then
         if tOther > 0 then put ", then" && tOther && "of something else" after tOut
         put 0 into tOther
         put ", then" && item offset(tOwner, "MOD") of kOwners && tFirst - 1 && "to" && tFirst + tCount - 2 after tOut
         add tCount to tAt
      else
         add 1 to tOther
         add 1 to tAt
      end if
   end repeat
   if tOther > 0 then put ", then" && tOther && "of something else" after tOut
   return char 8 to -1 of tOut
end placesAlong
