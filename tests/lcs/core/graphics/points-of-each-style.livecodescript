script "CoreGraphicsPointsOfEachStyle"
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

-- The effective points of a graphic that has none of its own: the corners of a rectangle,
-- and as many points as are needed along the round ones. The relative ones are the same
-- shape, seen from the graphic's own corner.

on TestTeardown
   if there is a stack "Points" then delete stack "Points"
end TestTeardown

private command _Start pStyle
   if there is not a stack "Points" then
      create invisible stack "Points"
      set the defaultStack to "Points"
      create graphic "g"
   end if
   set the style of graphic "g" to pStyle
   set the lineSize of graphic "g" to 1
   if pStyle is among the items of "polygon,line,curve" then
      set the points of graphic "g" to "20,30" & return & "60,70" & return & "60,30"
   else set the rect of graphic "g" to 20, 30, 61, 71
end _Start

-- The smallest rect around points
private function _Around pPoints
   local tPoint, tLeft, tTop, tRight, tBottom
   put item 1 of pPoints into tLeft
   put tLeft into tRight
   put item 2 of line 1 of pPoints into tTop
   put tTop into tBottom
   repeat for each line tPoint in pPoints
      put min(tLeft, item 1 of tPoint) into tLeft
      put max(tRight, item 1 of tPoint) into tRight
      put min(tTop, item 2 of tPoint) into tTop
      put max(tBottom, item 2 of tPoint) into tBottom
   end repeat
   return tLeft, tTop, tRight, tBottom
end _Around

-- From point to point, the same for two lists that are one shape
private function _Steps pPoints
   local tIndex, tSteps
   repeat with tIndex = 2 to the number of lines of pPoints
      put (item 1 of line tIndex of pPoints - item 1 of line tIndex - 1 of pPoints) & comma \
            & (item 2 of line tIndex of pPoints - item 2 of line tIndex - 1 of pPoints) & return after tSteps
   end repeat
   return tSteps
end _Steps

on TestARectangle
   _Start "rectangle"
   TestAssertIs "it has none of its own", the points of graphic "g", empty
   TestAssertIs "its corners", the effective points of graphic "g", "20,30" & return & "61,30" & return & "61,71" & return & "20,71"
   TestAssertIs "from its own corner", _Steps(the effective relativePoints of graphic "g"), _Steps(the effective points of graphic "g")
end TestARectangle

on TestRoundStyles
   local tStyle, tPoints
   repeat for each item tStyle in "oval,roundRect,regular"
      _Start tStyle
      TestAssertIs tStyle && "has none of its own", the points of graphic "g", empty
      put the effective points of graphic "g" into tPoints
      -- (within a dot, as the border is drawn around them)
      get _Around(tPoints)
      TestAssert tStyle && "goes around its rect:" && it, abs(item 1 of it - 20) <= 1 and abs(item 2 of it - 30) <= 1 and \
            abs(item 3 of it - 60) <= 1 and abs(item 4 of it - 70) <= 1
      TestAssertIs tStyle && "from its own corner", _Steps(the effective relativePoints of graphic "g"), _Steps(tPoints)
      get _Around(the effective relativePoints of graphic "g")
      TestAssert tStyle && "begins there:" && it, abs(item 1 of it) <= 1 and abs(item 2 of it) <= 1
   end repeat
   TestAssertIs "a regular one of four", the number of lines of tPoints, 5
   _Start "oval"
   set the startAngle of graphic "g" to 0
   set the arcAngle of graphic "g" to 90
   get _Around(the effective points of graphic "g")
   TestAssert "a quarter of an oval is above and on the right:" && it, item 1 of it >= 39 and item 4 of it <= 51
   _Start "roundRect"
   set the roundRadius of graphic "g" to 0
   TestAssert "one that is not round at all has few points", the number of lines of the effective points of graphic "g" < 10
end TestRoundStyles

on TestStylesWithPoints
   local tStyle, tPoints
   put "20,30" & return & "60,70" & return & "60,30" into tPoints
   repeat for each item tStyle in "polygon,line,curve"
      _Start tStyle
      TestAssertIs tStyle, the effective points of graphic "g", tPoints
      TestAssertIs tStyle && "from its own corner", the effective relativePoints of graphic "g", "0,0" & return & "40,40" & return & "40,0"
   end repeat
end TestStylesWithPoints
