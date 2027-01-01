script "CoreInterfaceRealMouseMagnify"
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

/*
A mouse that paints in Magnify, which shows an image with each pixel eight times as large, and
one that paints in the image itself. While a polygon is drawn it holds the pointer for a window,
and that has to be the one that the mouse is over.
*/

constant kStack = "RealMouseMagnify"

local sLibrary, sBefore

on TestSetup
   local tProblem, tFile, tName
   TestSkipIfNot "ui"
   TestSkipIfNot "platform", "Linux"
   put TestGetIDERepositoryPath() & "/Toolset/palettes/revicons.rev" into tFile
   if there is not a file tFile then
      throw "SKIP the IDE's Magnify stack is not here"
   end if
   repeat for each item tName in "penColor,brushColor,lineSize,filled,grid"
      do "put the" && tName && "into sBefore[tName]"
   end repeat
   put the effective filename of me into sLibrary
   set the itemDelimiter to slash
   put "_keys-and-mouse.livecodescript" into item -1 of sLibrary
   start using stack sLibrary
   put KeysAndMouseStart() into tProblem
   if tProblem is not empty then
      throw "there is no mouse:" && tProblem
   end if

   create stack kStack
   set the defaultStack to kStack
   set the rect of stack kStack to 100,100,300,260
   -- white, 100 by 60, of which Magnify shows 34 to 66 across and 14 to 46 down
   create image "Paper"
   set the rect of image "Paper" to 10,10,110,70
   set the penColor to "255,0,0"
   set the brushColor to "0,0,255"
   set the lineSize to 1
   set the filled to true
   set the grid to false
   get the short name of stack tFile
   wait 50 milliseconds with messages
end TestSetup

on TestTeardown
   local tStack, tName
   if there is a stack sLibrary then
      KeysAndMouseStop
   end if
   choose browse tool
   repeat for each key tName in sBefore
      do "set the" && tName && "to sBefore[tName]"
   end repeat
   put empty into sBefore
   repeat for each item tStack in kStack & ",revIcons"
      if there is a stack tStack then
         delete stack tStack
      end if
   end repeat
   if there is a stack sLibrary then
      stop using stack sLibrary
      delete stack sLibrary
   end if
end TestTeardown

private command UseMouse pWhat
   KeysAndMouse pWhat
   TestAssertIs "done:" && pWhat, the result, empty
end UseMouse

-- The mouse goes to these places of the image, one after the other, in the window of the image
-- or in Magnify, and is clicked at each
private command ClickAt pPlaces, pInMagnify
   local tPlace, tWhat
   repeat for each word tPlace in pPlaces
      if pInMagnify then
         set the defaultStack to "Magnify"
         put ((item 1 of tPlace) - 34) * 8 + 4, ((item 2 of tPlace) - 14) * 8 + 4 into tPlace
      else
         set the defaultStack to kStack
         put (item 1 of tPlace) + 10, (item 2 of tPlace) + 10 into tPlace
      end if
      -- (two clicks that follow fast are a double click, which ends a polygon)
      put "move" && PlaceOnTheScreen(tPlace) & "; down 1; up 1; wait" && the doubleClickInterval + 50 & "; " after tWhat
   end repeat
   UseMouse tWhat
   set the defaultStack to kStack
end ClickAt

private command NewPaper
   local tPaper
   repeat 100 * 60
      put numToByte(255) & numToByte(255) & numToByte(255) & numToByte(255) after tPaper
   end repeat
   set the imageData of image "Paper" of stack kStack to tPaper
end NewPaper

-- What is painted in some rows, from 34 to 66 across: L for a line, F for what is filled
private function Painted pRows
   local tData, tRow, tX, tAt, tFound
   put the imageData of image "Paper" of stack kStack into tData
   repeat for each item tRow in pRows
      repeat with tX = 34 to 65
         put (tRow * 100 + tX) * 4 into tAt
         switch byteToNum(byte tAt + 2 of tData) & comma & byteToNum(byte tAt + 3 of tData) & comma & byteToNum(byte tAt + 4 of tData)
            case "255,255,255"
               put "." after tFound
               break
            case "255,0,0"
               put "L" after tFound
               break
            case "0,0,255"
               put "F" after tFound
               break
            default
               put "?" after tFound
         end switch
      end repeat
      put space after tFound
   end repeat
   return word 1 to -1 of tFound
end Painted

on TestPolygonInMagnify
   local tInTheImage
   NewPaper
   choose polygon tool
   ClickAt "40,20 60,20 60,40 40,40 40,20", false
   put Painted("19,20,21,30,39,40,41") into tInTheImage
   TestAssertIs "a polygon is painted in the image from corner to corner", tInTheImage, \
         "................................ " & \
         "......LLLLLLLLLLLLLLLLLLLLL..... " & \
         "......LFFFFFFFFFFFFFFFFFFFL..... " & \
         "......LFFFFFFFFFFFFFFFFFFFL..... " & \
         "......LFFFFFFFFFFFFFFFFFFFL..... " & \
         "......LLLLLLLLLLLLLLLLLLLLL..... " & \
         "................................"

   NewPaper
   set the magnify of image "Paper" of stack kStack to true
   set the topLeft of stack "Magnify" to 400,100
   wait 50 milliseconds with messages
   ClickAt "40,20 60,20 60,40 40,40 40,20", true
   TestAssertIs "and the same one is painted in Magnify", Painted("19,20,21,30,39,40,41"), tInTheImage

   -- The pointer is let go: a click in the image is one again
   choose browse tool
   set the script of image "Paper" of stack kStack to "on mouseUp" & return & "set the uClicked of me to the mouseLoc" & return & "end mouseUp"
   ClickAt "40,20", false
   TestAssertIs "   after which the mouse is where it is", the uClicked of image "Paper" of stack kStack, "50,30"
end TestPolygonInMagnify
