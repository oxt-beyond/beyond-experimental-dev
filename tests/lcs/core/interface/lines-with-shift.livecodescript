script "CoreInterfaceLinesWithShift"
/*
Copyright (C) 2027 OXT-Beyond contributors.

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

-- Lines that are drawn with the shift key, and how much room the corners and the ends of thick ones take

on TestTeardown
   choose browse tool
   reset the templateGraphic
   if there is a stack "LinesWithShift" then
      delete stack "LinesWithShift"
   end if
end TestTeardown

-- With the shift key a line goes in the nearest of 16 directions (the slices), as far as the mouse is from its start
on TestShiftKeepsToTheDirections
   local tCase, tTo
   create stack "LinesWithShift"
   set the defaultStack to "LinesWithShift"
   set the rect of stack "LinesWithShift" to 100,100,500,400
   -- to where the mouse goes, and where the line ends (none that is a whole number of pixels
   -- away at a slant: 32-bit engines cut off what is a hair less than the next one)
   repeat for each item tCase in "150.60/152.52,150.90/151.93,110.200/113.199,200.52/200.52,20.24/22.22,49.150/52.152"
      replace "." with comma in tCase
      set the itemDelimiter to slash
      put item 1 of tCase into tTo
      set the itemDelimiter to comma
      set the style of the templateGraphic to "line"
      choose graphic tool
      drag from 50,50 to tTo with shiftKey
      TestAssertIs "a line to" && tTo, the points of the last graphic, "52,52" & return & char offset(slash, tCase) + 1 to -1 of tCase
      delete the last graphic
   end repeat
   -- (the grid moves the start to 52,52; without the shift key the end is moved alone)
   set the style of the templateGraphic to "line"
   choose graphic tool
   drag from 50,50 to 150,60
   TestAssertIs "without the shift key", the points of the last graphic, "52,52" & return & "152,60"
end TestShiftKeepsToTheDirections

on TestRoomOfJoinsAndEnds
   local tCase, tJoin, tLimit
   create invisible stack "LinesWithShift"
   set the defaultStack to "LinesWithShift"
   create graphic "g"
   set the style of graphic "g" to "polygon"
   set the lineSize of graphic "g" to 8
   -- the join, how far its point may go, and how much room there is on each side of the points
   repeat for each item tCase in "bevel 1 5,bevel 20 5,round 20 5,miter 1 5,miter 4 17,miter 20 81"
      put word 1 of tCase into tJoin
      put word 2 of tCase into tLimit
      set the joinStyle of graphic "g" to tJoin
      set the miterLimit of graphic "g" to tLimit
      set the points of graphic "g" to "100,100" & return & "200,110" & return & "100,120"
      TestAssertIs "a join of style" && tJoin && "with a limit of" && tLimit, the rect of graphic "g", \
            (100 - word 3 of tCase, 100 - word 3 of tCase, 200 + word 3 of tCase, 120 + word 3 of tCase)
   end repeat
   set the style of graphic "g" to "line"
   repeat for each item tCase in "butt 5,round 5,square 7"
      set the capStyle of graphic "g" to word 1 of tCase
      set the points of graphic "g" to "100,100" & return & "200,110"
      TestAssertIs "an end of style" && word 1 of tCase, the rect of graphic "g", \
            (100 - word 2 of tCase, 100 - word 2 of tCase, 200 + word 2 of tCase, 110 + word 2 of tCase)
   end repeat
end TestRoomOfJoinsAndEnds
