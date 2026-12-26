script "CoreInterfaceToolPolygons"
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

/*
Polygons and curves made with the tools, point by point: a graphic of the
template's style with the graphic tool, and lines in an image with the paint
tools. They need room for as many points as the pointer goes to, also in a page
and in an engine without windows.
*/

constant kStack = "ToolPolygonsTest"

local sPolySides, sLineSize, sGrid, sDragSpeed, sPenColor

on TestSetup
   put the polySides into sPolySides
   put the lineSize into sLineSize
   put the grid into sGrid
   put the dragSpeed into sDragSpeed
   put the penColor into sPenColor
end TestSetup

on TestTeardown
   choose browse tool
   reset the templateGraphic
   set the polySides to sPolySides
   set the lineSize to sLineSize
   set the grid to sGrid
   set the dragSpeed to sDragSpeed
   set the penColor to sPenColor
   if there is a stack kStack then
      delete stack kStack
   end if
end TestTeardown

-- An image of 100 by 100 in the corner of a card, and the pointer goes where it
-- is told to at once
private command _Prepare
   create stack kStack
   set the rect of stack kStack to 100, 100, 500, 400
   set the defaultStack to kStack
   go stack kStack
   set the grid to false
   set the dragSpeed to 0
   create image "Canvas"
   set the rect of image "Canvas" to 0, 0, 100, 100
   set the penColor to "red"
   set the lineSize to 1
end _Prepare

-- Presses the button at each corner in turn, and goes on to the next with the
-- button down: of a polygon, each press is a corner. It ends where it began
private command _GoRound pCorners
   local tFrom, tTo
   repeat for each line tTo in pCorners & return & line 1 of pCorners
      if tFrom is not empty then
         drag from tFrom to tTo
      end if
      put tTo into tFrom
   end repeat
   drag from tFrom to tFrom
end _GoRound

-- How much is drawn in the image within two points of a place: 0 is nothing
private function _InkNear pX, pY
   local tData, tX, tY, tCount, tPixel
   put the imageData of image "Canvas" into tData
   put 0 into tCount
   repeat with tY = pY - 2 to pY + 2
      repeat with tX = pX - 2 to pX + 2
         put byte (tY * 100 + tX) * 4 + 1 to (tY * 100 + tX) * 4 + 4 of tData into tPixel
         if byteToNum(byte 2 of tPixel) > 0 and byteToNum(byte 3 of tPixel) is 0 then
            add 1 to tCount
         end if
      end repeat
   end repeat
   return tCount
end _InkNear

on TestToolPolygonSides
   local tSides
   repeat for each item tSides in "3,4,5,8,1000,4"
      set the polySides to tSides
      TestAssertIs "the polySides is what it was set to:" && tSides, the polySides, tSides
   end repeat
end TestToolPolygonSides

on TestToolPolygonGraphic
   _Prepare
   set the style of the templateGraphic to "polygon"
   choose graphic tool
   _GoRound "120,20" & return & "180,20" & return & "150,80"
   choose browse tool
   TestAssertIs "one graphic is made", the number of graphics, 1
   TestAssertIs "   with a point for each corner, and the first again", the points of graphic 1, \
         "120,20" & return & "180,20" & return & "150,80" & return & "120,20"
end TestToolPolygonGraphic

on TestToolPolygonGraphicOfManyCorners
   local tCorners, tCorner
   _Prepare
   repeat with tCorner = 0 to 59
      put round(250 + 90 * cos(tCorner * pi / 30)), round(150 + 90 * sin(tCorner * pi / 30)) & return after tCorners
   end repeat
   delete the last char of tCorners
   set the style of the templateGraphic to "polygon"
   choose graphic tool
   _GoRound tCorners
   choose browse tool
   TestAssertIs "one graphic is made", the number of graphics, 1
   TestAssertIs "   with all of its 60 corners", the points of graphic 1, tCorners & return & line 1 of tCorners
end TestToolPolygonGraphicOfManyCorners

on TestToolCurveGraphic
   local tPoints, tSpeed
   -- The pointer goes there in steps, for as long as the way takes at this
   -- speed. A busy computer makes fewer of them in that time, and gets more of
   -- it then
   repeat for each item tSpeed in "200,40,10"
      if there is a stack kStack then
         delete stack kStack
      end if
      _Prepare
      set the style of the templateGraphic to "curve"
      choose graphic tool
      set the dragSpeed to tSpeed
      drag from 120, 20 to 180, 80
      choose browse tool
      put the points of graphic 1 into tPoints
      if the number of lines of tPoints > 5 then
         exit repeat
      end if
   end repeat
   TestAssertIs "one graphic is made", the number of graphics, 1
   TestAssertIs "   that begins where the button went down", line 1 of tPoints, "120,20"
   TestAssert "   has the points that the pointer came by", the number of lines of tPoints > 5
   TestAssertIs "   and ends where it went up", the last line of tPoints, "180,80"
end TestToolCurveGraphic

on TestToolPaintsPolygon
   _Prepare
   choose polygon tool
   _GoRound "20,20" & return & "80,20" & return & "50,80"
   choose browse tool
   TestAssert "the first side", _InkNear(50, 20) > 0
   TestAssert "the second side", _InkNear(65, 50) > 0
   TestAssert "the third side", _InkNear(35, 50) > 0
   TestAssertIs "nothing where there is no side", _InkNear(20, 60), 0
end TestToolPaintsPolygon

on TestToolPaintsCurve
   _Prepare
   choose curve tool
   drag from 20, 20 to 80, 80
   choose browse tool
   TestAssert "the line begins where the button went down", _InkNear(24, 24) > 0
   TestAssert "   goes through the middle", _InkNear(50, 50) > 0
   TestAssert "   and ends where it went up", _InkNear(76, 76) > 0
   TestAssertIs "nothing where the pointer was not", _InkNear(20, 70), 0
end TestToolPaintsCurve
