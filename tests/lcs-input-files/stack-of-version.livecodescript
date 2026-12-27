script "StackOfVersion"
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

-- Makes stack files of MetaCard's first versions, 1.0, 1.3, 1.4, 2.0 and 2.3,
-- which the engine reads, though no engine of today writes them: byte by byte,
-- with everything that changed from one version to the next. And one of 2.4, the
-- oldest that is still written, which has to be read as they are. The stack is a
-- Mac's: its characters, but those of ASCII, are of the Mac's own set.
-- (tests/lcs/core/files/stack-first-formats opens them.)

-- The stack in the format pVersion
function AStackOfVersion pVersion
   local tBytes, tText, tColors, tId
   put "#!/bin/sh" & numToByte(10) & "# MetaCard" && pVersion && "stack" & numToByte(10) into tBytes
   repeat while the number of bytes of tBytes < 255
      put numToByte(0) after tBytes
   end repeat
   -- (a Mac's characters, and no home stack)
   put numToByte(1) & numToByte(2) & _Text() after tBytes

   -- The stack, with a title and decorations, which the first version has flags
   -- for and no more
   put numToByte(3) & _Object(pVersion, 1000, "First", "30,40,333,222", \
         "visible,showBorder,threeD,decorations,resizable,title,formatForPrinting", "Courier,14,85", \
         "on aMessage" & return & "end aMessage -- caf" & numToByte(142)) after tBytes
   put _Four("0,1009") after tBytes
   if pVersion > 1 then
      put _Text("a title of the caf" & numToByte(142)) & _Two(1 + 4 + 16) after tBytes
   end if
   -- (its smallest and largest size, and no externals)
   put _Two("100,90,1280,1024") & _Text() & _FontTable(pVersion) after tBytes
   -- (what showed the border of a stack up to 2.0 says since then that it has
   -- colors for links: as they are, hilited and visited, and an underline)
   if pVersion > 2 then
      put _Two("65535,0,0") & _Text("red") & _Two("0,65535,0") & _Text() & _Two("0,0,65535") & _Text("blue") & numToByte(1) after tBytes
   end if

   -- Its controls
   put _Button(pVersion, 1010, "icons", "opaque", "1005,1003") after tBytes
   put _Button(pVersion, 1011, "no icons", "opaque") after tBytes
   put _Button(pVersion, 1012, "default", "opaque,default") after tBytes
   put _Button(pVersion, 1013, "in turn", "opaque,traversalOn") after tBytes
   put _Button(pVersion, 1014, "a menu", "autoArm", empty, "a panel,6") after tBytes
   put _Button(pVersion, 1015, "a cascade", "autoArm", empty, "a panel,9") after tBytes
   put _Button(pVersion, 1016, "arms", "autoArm") after tBytes

   put numToByte(12) & _Text("one two caf" & numToByte(142)) into tText
   put _Block(pVersion, "0,4", "Times,20,87") & _Block(pVersion, "4,4", "Courier,11,341", "65535,0,0", "0,65535,0") after tText
   put _Block(pVersion, "8,4", empty, empty, "0,0,65535") after tText
   put numToByte(12) & _Text("two") & _Block(pVersion, "0,3") after tText
   put _Field(pVersion, 1020, "text", "traversalOn", tText) after tBytes
   put _Field(pVersion, 1021, "list", "list", numToByte(12) & _Text("a line") & _Block(pVersion, "0,6")) after tBytes
   put _Field(pVersion, 1022, "lines between", "vertical grid", numToByte(12) & _Text() & _Block(pVersion, "0,0")) after tBytes

   put _Graphic(pVersion, 1030, "dashed", empty, "6,2") after tBytes
   put _Graphic(pVersion, 1031, "whole") after tBytes

   -- A scrollbar that can be typed at and one that shows its value: where it is,
   -- its thumb, a line and a page, of 65535; its first and last value, and how
   -- its value is shown
   put numToByte(15) & _Object(pVersion, 1040, "in turn", "10,20,100,30", "visible,traversalOn") after tBytes
   put numToByte(15) & _Object(pVersion, 1041, "shows its value", "10,20,100,30", \
         "visible,horizontal,scrollbar's showValue,scrollbar's values") after tBytes
   put _Two("100,8192,512,4096") after tBytes

   -- A picture of one pixel, as a GIF, with the 16 colors of a screen of then
   repeat 16
      put "65535,65535,65535" & return after tColors
   end repeat
   put numToByte(14) & _Object(pVersion, 1050, "picture", "10,20,1,1", "visible,GIF", empty, empty, tColors) after tBytes
   get base64Decode("R0lGODlhAQABAIAAAP8AAP///ywAAAAAAQABAAACAkQBADs=")
   put _Four(the number of bytes of it) & it & _Four(0) & _Two("0,0") after tBytes

   -- PostScript, with nothing before it, its scale (one, in 65536ths), angle and
   -- extents; after 1.3 the page that shows and where each one starts
   put numToByte(19) & _Object(pVersion, 1060, "postscript", "10,20,50,60", "visible") after tBytes
   put _Four(13) & "%!PS" & return & "showpage" & _Text() & _Four(65536) & _Two("0,0,0,612,792") after tBytes
   if pVersion > 1.3 then
      put _Two("1,2") & _Four("0,5") after tBytes
   end if

   -- A magnifier and a palette of colors
   put numToByte(16) & _Object(pVersion, 1070, "magnifier", "10,20,50,60", "visible") after tBytes
   put numToByte(17) & _Object(pVersion, 1071, "colors", "10,20,50,60", "visible") after tBytes

   -- A group that is as large as its button, which had no border in the first
   -- version, and one that is larger. Each ends with 6.
   put numToByte(5) & _Object(pVersion, 1080, "as its button", "10,20,100,30", "visible,showBorder,opaque") after tBytes
   put _Button(pVersion, 1090, "within", "opaque") & numToByte(6) after tBytes
   put numToByte(5) & _Object(pVersion, 1081, "larger", "6,16,108,38", "visible,showBorder,opaque,bounding rect") after tBytes
   put _Two("0,0,200,200") & _Button(pVersion, 1091, "within the larger", "opaque") & numToByte(6) after tBytes

   -- The card, and what it shows
   put numToByte(4) & _Object(pVersion, 1001, "a card", "0,0,333,222", "visible") after tBytes
   repeat for each item tId in "1010,1011,1012,1013,1014,1015,1016,1020,1021,1022,1030,1031,1040,1041,1050,1060,1070,1071,1080,1081"
      put numToByte(7) & _Four(tId) after tBytes
   end repeat
   return tBytes & numToByte(0)
end AStackOfVersion

-- The flags that an object has in its file, by name (engine/src/objdefs.h has
-- them all): the numbers of their bits
private function _Flags pNames
   local tName, tBit, tFlags
   put 0 into tFlags
   repeat for each item tName in pNames
      switch tName
         case "vertical grid"
         case "horizontal"
            put 0 into tBit
            break
         case "polygon"
            put 1 into tBit
            break
         case "font"
            put 3 into tBit
            break
         case "script"
            put 4 into tBit
            break
         case "showBorder"
            put 5 into tBit
            break
         case "opaque"
            put 6 into tBit
            break
         case "threeD"
            put 8 into tBit
            break
         case "visible"
            put 11 into tBit
            break
         case "traversalOn"
            put 13 into tBit
            break
         case "autoArm"
         case "text color"
         case "scrollbar's values"
            put 14 into tBit
            break
         case "autoHilite"
            put 15 into tBit
            break
         case "text background"
         case "scrollbar's showValue"
         case "GIF"
            put 17 into tBit
            break
         case "showName"
         case "text color's name"
            put 18 into tBit
            break
         case "default"
            put 19 into tBit
            break
         case "dashes"
            put 20 into tBit
            break
         case "decorations"
         case "list"
         case "end arrow"
            put 21 into tBit
            break
         case "usual margins"
            put 22 into tBit
            break
         case "resizable"
            put 24 into tBit
            break
         case "title"
         case "icons"
         case "bounding rect"
            put 25 into tBit
            break
         case "formatForPrinting"
            put 27 into tBit
            break
         case "hiliteFill"
            put 30 into tBit
            break
         case "hiliteBorder"
            put 31 into tBit
            break
      end switch
      add 2 ^ tBit to tFlags
   end repeat
   return tFlags
end _Flags

-- The bytes of numbers and texts as a stack file has them: each item of
-- pNumbers in two bytes or in four, the highest first, and a text with its
-- length, which counts the nul after it
private function _Two pNumbers
   local tNumber, tBytes
   repeat for each item tNumber in pNumbers
      put binaryEncode("m", tNumber) after tBytes
   end repeat
   return tBytes
end _Two

private function _Four pNumbers
   local tNumber, tBytes
   repeat for each item tNumber in pNumbers
      put binaryEncode("M", tNumber) after tBytes
   end repeat
   return tBytes
end _Four

private function _Text pText
   if pText is empty then
      return _Two(0)
   end if
   return _Two(the number of bytes of pText + 1) & pText & numToByte(0)
end _Text

-- The fonts of the stack: name, size and style (85 is plain, 87 bold and 256
-- more italic). After 1.3 they are in a table, and what has one has its number.
private function _FontList
   return "Courier,14,85" & return & "Times,20,87" & return & "Courier,11,341"
end _FontList

private function _FontTable pVersion
   local tFont, tBytes
   if pVersion <= 1.3 then
      return empty
   end if
   put _Two(the number of lines of _FontList()) into tBytes
   repeat for each line tFont in _FontList()
      put _Two(item 2 to 3 of tFont) & _Text(item 1 of tFont) after tBytes
   end repeat
   return tBytes
end _FontTable

private function _Font pVersion, pFont, pHeight
   if pVersion > 1.3 then
      return _Two(lineOffset(pFont, _FontList()) - 1) & pHeight
   end if
   return _Text(item 1 of pFont) & pHeight & _Two(item 2 to 3 of pFont)
end _Font

-- What each object starts with: its id, name, flags, font, script and rect
-- (left, top, width and height); with the colors pColors, in lines, but no
-- patterns of its own
private function _Object pVersion, pId, pName, pRect, pFlags, pFont, pScript, pColors
   local tBytes, tColor
   if pFont is not empty then
      put ",font" after pFlags
   end if
   if pScript is not empty then
      put ",script" after pFlags
   end if
   put _Four(pId) & _Text(pName) & _Four(_Flags(pFlags)) into tBytes
   if pFont is not empty then
      put _Font(pVersion, pFont, _Two(23)) after tBytes
   end if
   if pScript is not empty then
      put _Text(pScript) after tBytes
   end if
   put _Two(0) & _Two(the number of lines of pColors) after tBytes
   repeat for each line tColor in pColors
      put _Two(tColor) & _Text() after tBytes
   end repeat
   return tBytes & _Two(0) & _Two(pRect)
end _Object

-- A button, whose usual flags are given: pIcons is its icon and its hiliteIcon,
-- pMenu the name of the stack that is its menu and the number of its menuMode
private function _Button pVersion, pId, pName, pFlags, pIcons, pMenu
   local tBytes
   put "visible,showBorder,threeD,autoHilite,showName,usual margins,hiliteFill,hiliteBorder," before pFlags
   if pIcons is not empty then
      put ",icons" after pFlags
   end if
   put numToByte(8) & _Object(pVersion, pId, pName, "10,20,100,30", pFlags, "Times,20,87") into tBytes
   if pVersion < 2.4 then
      -- (the usual icon is always there)
      if pIcons is empty then
         put _Four(0) after tBytes
      else
         put _Four(pIcons) after tBytes
      end if
   else if pIcons is not empty then
      -- (armed, disabled, hilited, the usual one and visited)
      put _Four("0,0" & comma & item 2 of pIcons & comma & item 1 of pIcons & ",0") after tBytes
   end if
   -- (its menu, the mouse button for it and its mode; no text and no key for it
   -- in a menu, and no underlined letter)
   put _Text(item 1 of pMenu) & numToByte(1) & numToByte(item 2 of pMenu + 0) & _Text() & _Two(0) after tBytes
   return tBytes & numToByte(0) & numToByte(0)
end _Button

-- A part of a line of text: its first character, from 0, and its length; with
-- a font, a color and one behind it when they are given
private function _Block pVersion, pRange, pFont, pColor, pBackColor
   local tFlags, tBytes
   if pFont is not empty then
      put "font" into tFlags
      put _Font(pVersion, pFont) into tBytes
   end if
   if pColor is not empty then
      put ",text color,text color's name" after tFlags
      put _Two(pColor) & _Text("a name") after tBytes
   end if
   if pBackColor is not empty then
      put ",text background" after tFlags
      put _Two(pBackColor) after tBytes
      -- (before 2.0 its name was always there)
      if pVersion < 2 then
         put _Text("another") after tBytes
      end if
   end if
   return numToByte(13) & _Four(_Flags(tFlags)) & tBytes & _Two(pRange)
end _Block

-- A field, with its margins, an indent of 0 and the text pText: lines (12, the
-- text and its parts, _Block), after the id of the card
private function _Field pVersion, pId, pName, pFlags, pText
   return numToByte(10) & _Object(pVersion, pId, pName, "10,20,100,80", "visible,showBorder,opaque," & pFlags) \
         & _Two("8,8,8,8,0") & numToByte(11) & _Four(1001) & pText
end _Field

-- A line of five points; with pDashes when it has some
private function _Graphic pVersion, pId, pName, pFlags, pDashes
   local tBytes, tDash
   put "visible,polygon,end arrow," before pFlags
   if pDashes is not empty then
      put ",dashes" after pFlags
   end if
   put numToByte(18) & _Object(pVersion, pId, pName, "10,20,100,80", pFlags) into tBytes
   -- (the angle, the line's width, the marker's and its number of points, and the
   -- size of the arrow)
   put _Two("0,3,2,0,5") after tBytes
   put _Two("5,12,22,100,30,90,90,20,80,12,22") after tBytes
   -- (before 1.4 the number of dashes was always there)
   if pDashes is not empty then
      put _Two(the number of items of pDashes) after tBytes
      repeat for each item tDash in pDashes
         put numToByte(tDash) after tBytes
      end repeat
   else if pVersion < 1.4 then
      put _Two(0) after tBytes
   end if
   return tBytes
end _Graphic
