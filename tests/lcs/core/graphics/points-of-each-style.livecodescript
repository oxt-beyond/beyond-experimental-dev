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

----------------------------------------------------------------
-- Drawing them

private function _Picture
   local tPicture
   export snapshot from rect "0,0,100,100" of this card to tPicture as raw
   return tPicture
end _Picture

-- A graphic has no points when it gets a style that is drawn from its points. The
-- engine ended when it drew one with a fillRule.
on TestStylesWithoutPointsAreDrawn
   local tStyle, tRule, tSmooth, tNothing
   create invisible stack "Points"
   set the defaultStack to "Points"
   put _Picture() into tNothing
   repeat for each item tStyle in "polygon,curve,line"
      repeat for each item tRule in "none,nonZero,evenOdd"
         repeat for each item tSmooth in "true,false"
            create graphic "g"
            set the rect of graphic "g" to 20, 30, 61, 71
            set the filled of graphic "g" to true
            set the antialiased of graphic "g" to tSmooth
            set the fillRule of graphic "g" to tRule
            set the style of graphic "g" to tStyle
            TestAssertIs tStyle && "with the fillRule" && tRule & ", antialiased" && tSmooth & ": no points", the points of graphic "g", empty
            TestAssert "   and nothing to be seen", _Picture() is tNothing
            delete graphic "g"
         end repeat
      end repeat
   end repeat
end TestStylesWithoutPointsAreDrawn

-- The most points that a graphic can have. Filling one of them never ended
-- without a fillRule, or when it was not antialiased.
on TestAPolygonWithAllThePointsItCanHave
   local tPoints, tRule, tSmooth, tSquare
   _Start "rectangle"
   set the rect of graphic "g" to 20, 20, 80, 80
   set the filled of graphic "g" to true
   set the backgroundColor of graphic "g" to "red"
   set the lineSize of graphic "g" to 0
   export snapshot from rect "30,30,70,70" of this card to tSquare as raw
   put "20,20" & return & "80,20" & return & "80,80" & return into tPoints
   repeat 65530 times
      put "20,80" & return after tPoints
   end repeat
   put "20,20" after tPoints
   set the style of graphic "g" to "polygon"
   set the points of graphic "g" to tPoints
   set the lineSize of graphic "g" to 0
   set the filled of graphic "g" to true
   repeat for each item tRule in "none,nonZero"
      repeat for each item tSmooth in "true,false"
         set the antialiased of graphic "g" to tSmooth
         set the fillRule of graphic "g" to tRule
         get empty
         export snapshot from rect "30,30,70,70" of this card to it as raw
         TestAssert "it is filled with the fillRule" && tRule & ", antialiased" && tSmooth, it is tSquare
      end repeat
   end repeat
   TestAssertIs "   and has all of its points", the number of lines of the points of graphic "g", 65534
   set the points of graphic "g" to tPoints & return & "20,20"
   TestAssertIs "   and one more", the number of lines of the points of graphic "g", 65535
   set the fillRule of graphic "g" to "none"
   export snapshot from rect "30,30,70,70" of this card to it as raw
   TestAssert "   which is the most, and drawn too", it is tSquare
end TestAPolygonWithAllThePointsItCanHave
