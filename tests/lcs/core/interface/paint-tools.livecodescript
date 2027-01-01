script "CoreInterfacePaintTools"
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
The settings that belong to no object and that the paint tools draw with (the
lineSize, the filled, the polySides and the rest): what each begins as, what it
takes, what "reset paint" makes of it, and what the tools draw with it.

The tools draw into an image of 100 by 100 that is white, with red lines and
blue inside.
*/

constant kStack = "PaintToolsTest"
constant kNumbers = "lineSize,polySides,slices,startAngle,arcAngle,roundRadius,gridSize,dragSpeed"
constant kOthers = "filled,centered,roundEnds,grid,dashes,penColor,brushColor"

local sBefore

private function _Setting pName
   local tValue
   do "put the" && pName && "into tValue"
   return tValue
end _Setting

private function _Set pName, pValue
   local tError
   try
      do "set the" && pName && "to pValue"
   catch tError
   end try
   return tError
end _Set

on TestSetup
   local tName
   repeat for each item tName in kNumbers & comma & kOthers
      put _Setting(tName) into sBefore[tName]
   end repeat
end TestSetup

on TestTeardown
   local tName
   choose browse tool
   repeat for each item tName in kNumbers & comma & kOthers
      get _Set(tName, sBefore[tName])
   end repeat
   if there is a stack kStack then
      delete stack kStack
   end if
end TestTeardown

----------------------------------------------------------------
-- What each begins as, and what it takes

-- (in a standalone, the web's and Android's, the tests share one engine, and
-- another may have set it)
private command _TestBegins pName, pValue
   if not TestIsInStandalone() then
      TestAssertIs "the" && pName && "begins as" && quote & pValue & quote, _Setting(pName), pValue
   end if
end _TestBegins

private command _TestReadsBack pName, pValue, pRead
   local tError
   put _Set(pName, pValue) into tError
   TestAssertIs "the" && pName && "is set to" && quote & pValue & quote, tError, empty
   TestAssertIs "   and reads as" && quote & pRead & quote, _Setting(pName), pRead
end _TestReadsBack

private command _TestRefuses pName, pValue
   local tBefore, tError
   put _Setting(pName) into tBefore
   put _Set(pName, pValue) into tError
   TestAssert "the" && pName && "refuses" && quote & pValue & quote, tError is not empty
   TestAssertIs "   and stays as it was", _Setting(pName), tBefore
end _TestRefuses

on TestPaintTrueOrFalse
   local tName, tValue
   _TestBegins "filled", false
   _TestBegins "centered", false
   _TestBegins "roundEnds", false
   _TestBegins "grid", true
   repeat for each item tName in "filled,centered,roundEnds,grid"
      repeat for each item tValue in "true,false,true"
         _TestReadsBack tName, tValue, tValue
         _TestRefuses tName, "sometimes"
         _TestRefuses tName, empty
      end repeat
   end repeat
end TestPaintTrueOrFalse

-- A whole number up to 65535. pReads: pairs of what is set and what is read
private command _TestNumber pName, pBegins, pReads
   local tPair
   _TestBegins pName, pBegins
   repeat for each item tPair in pReads
      set the itemDelimiter to ":"
      _TestReadsBack pName, item 1 of tPair, item 2 of tPair
      set the itemDelimiter to comma
   end repeat
   _TestRefuses pName, 65536
   _TestRefuses pName, "nine"
end _TestNumber

on TestPaintNumbers
   _TestNumber "lineSize", 0, "3:3,2.6:3,65535:65535,-5:0,7:7,0:0,8:8,:0"
   _TestNumber "roundRadius", 15, "3:3,2.6:3,65535:65535,-5:0,7:7,0:0,8:8,:0"
   -- At least 1
   _TestNumber "gridSize", 4, "3:3,2.6:3,65535:65535,-5:1,7:7,0:1,8:8,:1"
   -- At least 2
   _TestNumber "slices", 16, "3:3,2.6:3,65535:65535,-5:2,7:7,0:2,1:2,2:2,8:8,:2"
   -- Degrees: a full circle is no start, but it is an arc
   _TestNumber "startAngle", 0, "3:3,2.6:3,359:359,360:0,361:1,725:5,-5:0,7:7,:0"
   _TestNumber "arcAngle", 360, "3:3,2.6:3,360:360,361:0,362:1,725:3,-5:0,7:7,:0"
end TestPaintNumbers

-- At least 3
on TestPaintPolySides
   _TestNumber "polySides", 4, "3:3,5:5,2.6:3,-5:3,7:7,0:3,2:3,1000:1000,:3"
end TestPaintPolySides

on TestPaintDashes
   _TestBegins "dashes", empty
   _TestReadsBack "dashes", "5", "5"
   _TestReadsBack "dashes", "5,3", "5,3"
   _TestReadsBack "dashes", "255,1,2,3,4,5", "255,1,2,3,4,5"
   _TestReadsBack "dashes", ",3", "0,3"
   -- Dashes of no length are none
   _TestReadsBack "dashes", "0,0", empty
   _TestReadsBack "dashes", "4,2", "4,2"
   _TestReadsBack "dashes", empty, empty
   _TestReadsBack "dashes", "4,2", "4,2"
   _TestRefuses "dashes", "256"
   _TestRefuses "dashes", "4,256"
   _TestRefuses "dashes", "4,two"
end TestPaintDashes

-- "reset paint" is not back to what they begin as: the grid is off, and its
-- size and the lineSize are others
on TestPaintReset
   local tName, tError
   set the filled to true
   set the centered to true
   set the roundEnds to true
   set the grid to true
   set the gridSize to 20
   set the lineSize to 21
   set the polySides to 22
   set the slices to 23
   set the startAngle to 24
   set the arcAngle to 25
   set the roundRadius to 26
   set the dashes to "27,28"
   set the penColor to "1,2,3"
   set the brushColor to "4,5,6"

   -- (it is an error where there are no pictures of brushes, which are the
   -- IDE's, and does the rest all the same)
   try
      reset paint
   catch tError
   end try

   TestAssertIs "the filled is false", the filled, false
   TestAssertIs "the centered is false", the centered, false
   TestAssertIs "the roundEnds is false", the roundEnds, false
   TestAssertIs "the grid is false", the grid, false
   TestAssertIs "the gridSize is 8", the gridSize, 8
   TestAssertIs "the lineSize is 1", the lineSize, 1
   TestAssertIs "the polySides is 4", the polySides, 4
   TestAssertIs "the slices is 16", the slices, 16

   -- These it leaves as they are
   TestAssertIs "the startAngle stays", the startAngle, 24
   TestAssertIs "the arcAngle stays", the arcAngle, 25
   TestAssertIs "the roundRadius stays", the roundRadius, 26
   TestAssertIs "the dashes stay", the dashes, "27,28"
end TestPaintReset

----------------------------------------------------------------
-- What the tools draw

private command _Prepare
   create stack kStack
   set the defaultStack to kStack
   set the rect of stack kStack to 50,50,170,170
   create image "Paper"
   set the rect of image "Paper" to 0,0,100,100

   set the penColor to "255,0,0"
   set the brushColor to "0,0,255"
   set the lineSize to 1
   set the filled to true
   set the centered to false
   set the roundEnds to false
   set the grid to false
   set the dashes to empty
   -- The mouse goes at once to where it is dragged
   set the dragSpeed to 0
end _Prepare

private command _Draw pTool, pFrom, pTo, pWithShift
   local tPaper
   repeat 100 * 100
      put numToByte(255) & numToByte(255) & numToByte(255) & numToByte(255) after tPaper
   end repeat
   set the imageData of image "Paper" to tPaper
   do "choose" && pTool && "tool"
   if pWithShift then
      drag from pFrom to pTo with shiftKey
   else
      drag from pFrom to pTo
   end if
   choose browse tool
end _Draw

-- The points of a row as letters: L for a line, F for what is filled, "." for
-- paper
private function _Row pY
   local tData, tAt, tX, tRow
   put the imageData of image "Paper" into tData
   repeat with tX = 0 to 99
      put (pY * 100 + tX) * 4 into tAt
      switch byteToNum(byte tAt + 2 of tData) & comma & byteToNum(byte tAt + 3 of tData) & comma & byteToNum(byte tAt + 4 of tData)
         case "255,255,255"
            put "." after tRow
            break
         case "255,0,0"
            put "L" after tRow
            break
         case "0,0,255"
            put "F" after tRow
            break
         default
            put "?" after tRow
      end switch
   end repeat
   return tRow
end _Row

-- The points at some places of a row. (Where a round line begins is up to the
-- last digit of a sine, so the tests of those look a few points off it)
private function _At pY, pPlaces
   local tRow, tX, tFound
   put _Row(pY) into tRow
   repeat for each item tX in pPlaces
      put char tX + 1 of tRow after tFound
   end repeat
   return tFound
end _At

private function _Run pChar, pCount
   local tRun
   repeat pCount
      put pChar after tRun
   end repeat
   return tRun
end _Run

on TestPaintDrawsLineSizeAndFilled
   _Prepare
   _Draw "rectangle", "20,20", "60,60"
   TestAssertIs "a line of 1, filled", _Row(40), _Run(".", 20) & "L" & _Run("F", 40) & "L" & _Run(".", 38)
   TestAssertIs "   and its top line", _Row(20), _Run(".", 20) & _Run("L", 42) & _Run(".", 38)

   set the filled to false
   _Draw "rectangle", "20,20", "60,60"
   TestAssertIs "a line of 1, not filled", _Row(40), _Run(".", 20) & "L" & _Run(".", 40) & "L" & _Run(".", 38)

   set the filled to true
   set the lineSize to 9
   _Draw "rectangle", "20,20", "60,60"
   TestAssertIs "a line of 9, filled", _Row(40), _Run(".", 16) & _Run("L", 9) & _Run("F", 32) & _Run("L", 9) & _Run(".", 34)

   -- No line at all
   set the lineSize to 0
   _Draw "rectangle", "20,20", "60,60"
   TestAssertIs "a line of 0, filled", _Row(40), _Run(".", 20) & _Run("F", 41) & _Run(".", 39)

   -- But the line and pencil tools draw one of 1
   _Draw "line", "20,40", "60,40"
   TestAssertIs "a line of 0 by the line tool", _At(40, "10,18,22,40,58,63,70"), "..LLL.."
end TestPaintDrawsLineSizeAndFilled

on TestPaintDrawsCentered
   _Prepare
   _Draw "rectangle", "50,50", "70,70"
   TestAssertIs "not centered: from where the mouse went down", _Row(60), _Run(".", 50) & "L" & _Run("F", 20) & "L" & _Run(".", 28)
   set the centered to true
   _Draw "rectangle", "50,50", "70,70"
   TestAssertIs "centered: as far the other way", _Row(60), _Run(".", 30) & "L" & _Run("F", 40) & "L" & _Run(".", 28)
end TestPaintDrawsCentered

on TestPaintDrawsOnTheGrid
   _Prepare
   set the gridSize to 10
   _Draw "rectangle", "23,23", "58,58"
   TestAssertIs "the grid is off", _Row(40), _Run(".", 23) & "L" & _Run("F", 35) & "L" & _Run(".", 40)
   set the grid to true
   _Draw "rectangle", "23,23", "58,58"
   TestAssertIs "a grid of 10", _Row(40), _Run(".", 20) & "L" & _Run("F", 40) & "L" & _Run(".", 38)
   set the gridSize to 25
   _Draw "rectangle", "23,23", "58,58"
   TestAssertIs "a grid of 25", _Row(40), _Run(".", 25) & "L" & _Run("F", 25) & "L" & _Run(".", 48)
end TestPaintDrawsOnTheGrid

-- From the middle, with a corner where the mouse is
on TestPaintDrawsPolySides
   _Prepare
   set the polySides to 3
   _Draw "regular polygon", "50,50", "80,50"
   TestAssertIs "three sides", _At(50, "15,25,32,38,50,75,85"), "...FFF."
   set the polySides to 4
   _Draw "regular polygon", "50,50", "80,50"
   TestAssertIs "four sides", _At(50, "15,25,32,38,50,75,85"), ".FFFFF."
   TestAssertIs "   and nearer to a corner", _At(25, "30,41,50,59,70"), "..F.."
   set the polySides to 8
   _Draw "regular polygon", "50,50", "80,50"
   TestAssertIs "eight sides", _At(50, "15,25,32,38,50,75,85"), ".FFFFF."
   TestAssertIs "   and nearer to a corner", _At(25, "30,41,50,59,70"), ".FFF."
end TestPaintDrawsPolySides

-- With the Shift key, a line goes only one of so many ways round
on TestPaintDrawsSlices
   _Prepare
   -- (22 degrees down, 41 points long)
   set the slices to 4
   _Draw "line", "20,20", "58,35", true
   TestAssertIs "four ways: to the right", _At(20, "15,22,40,57,70"), ".LLL."
   set the slices to 8
   _Draw "line", "20,20", "58,45", true
   TestAssertIs "eight ways: down to the right", _At(40, "20,34,40,46,60"), "..L.."
   set the slices to 4
   _Draw "line", "20,20", "58,45", true
   TestAssertIs "four ways, the same drag: to the right", _At(20, "15,22,40,57,70"), ".LLL."
   TestAssertIs "   and not down", _At(40, "20,34,40,46,60"), "....."
end TestPaintDrawsSlices

-- Counted from the right, and the other way round than a clock. (Near the
-- middle: less than a full circle is drawn half as large as it was dragged)
on TestPaintDrawsAngles
   _Prepare
   set the startAngle to 0
   set the arcAngle to 360
   _Draw "oval", "20,20", "80,80"
   TestAssertIs "all of an oval, above the middle", _At(44, "10,44,56,90"), ".FF."
   TestAssertIs "   and below it", _At(56, "10,44,56,90"), ".FF."
   set the arcAngle to 90
   _Draw "oval", "20,20", "80,80"
   TestAssertIs "an arc of 90 from 0, above the middle", _At(44, "10,44,56,90"), "..F."
   TestAssertIs "   and below it", _At(56, "10,44,56,90"), "...."
   set the startAngle to 90
   _Draw "oval", "20,20", "80,80"
   TestAssertIs "an arc of 90 from 90, above the middle", _At(44, "10,44,56,90"), ".F.."
   TestAssertIs "   and below it", _At(56, "10,44,56,90"), "...."
   set the arcAngle to 180
   _Draw "oval", "20,20", "80,80"
   TestAssertIs "an arc of 180 from 90, above the middle", _At(44, "10,44,56,90"), ".F.."
   TestAssertIs "   and below it", _At(56, "10,44,56,90"), ".F.."
end TestPaintDrawsAngles

on TestPaintDrawsRoundRadius
   _Prepare
   set the roundRadius to 0
   _Draw "round rect", "20,20", "80,80"
   TestAssertIs "a radius of 0: square corners", _At(22, "15,22,26,34,50,66,74,78,85"), ".FFFFFFF."
   set the roundRadius to 15
   _Draw "round rect", "20,20", "80,80"
   TestAssertIs "a radius of 15", _At(23, "15,22,34,50,66,78,85"), "..FFF.."
   set the roundRadius to 40
   _Draw "round rect", "20,20", "80,80"
   TestAssertIs "a radius of 40", _At(23, "15,22,34,50,66,78,85"), "...F..."
end TestPaintDrawsRoundRadius

on TestPaintDrawsRoundEnds
   _Prepare
   set the lineSize to 20
   _Draw "line", "30,50", "70,50"
   TestAssertIs "square ends, near the edge of the line", _At(42, "15,22,30,50,70,77,85"), ".LLLLL."
   set the roundEnds to true
   _Draw "line", "30,50", "70,50"
   TestAssertIs "round ends, near the edge of the line", _At(42, "15,21,30,50,70,79,85"), "..LLL.."
   TestAssertIs "   and in its middle", _At(50, "15,23,30,50,70,77,85"), ".LLLLL."
end TestPaintDrawsRoundEnds

on TestPaintDrawsDashes
   _Prepare
   set the dashes to "10,10"
   _Draw "line", "20,50", "90,50"
   TestAssertIs "dashes of 10,10", _At(50, "15,25,35,45,55,65,75,85,95"), ".L.L.L.L."
   set the dashes to "30,10"
   _Draw "line", "20,50", "90,50"
   TestAssertIs "dashes of 30,10", _At(50, "15,25,35,45,55,65,75,85,95"), ".LLL.LLL."
   set the dashes to empty
   _Draw "line", "20,50", "90,50"
   TestAssertIs "no dashes", _At(50, "15,25,35,45,55,65,75,85,95"), ".LLLLLLL."
end TestPaintDrawsDashes

----------------------------------------------------------------
-- The pencil

on TestPaintDrawsWithThePencil
   _Prepare
   _Draw "pencil", "50,50", "50,50"
   TestAssertIs "a click with the pencil paints a dot", _Row(50), _Run(".", 50) & "L" & _Run(".", 49)
   TestAssertIs "   and nothing above it", _Row(49), _Run(".", 100)
   TestAssertIs "   nor below", _Row(51), _Run(".", 100)

   _Draw "pencil", "20,30", "40,30"
   TestAssertIs "a line to the right has the dots it begins and ends with", _Row(30), _Run(".", 20) & _Run("L", 21) & _Run(".", 59)
   _Draw "pencil", "40,30", "20,30"
   TestAssertIs "   and so has one to the left", _Row(30), _Run(".", 20) & _Run("L", 21) & _Run(".", 59)
   TestAssertIs "   which is one dot high", _Row(29) & _Row(31), _Run(".", 200)

   _Draw "pencil", "60,20", "60,40"
   TestAssertIs "one down begins where it was clicked", _At(20, "59,60,61") & _At(19, "59,60,61"), ".L...."
   TestAssertIs "   and ends where the button was let go", _At(40, "59,60,61") & _At(41, "59,60,61"), ".L...."
end TestPaintDrawsWithThePencil

----------------------------------------------------------------
-- The bucket

-- pRows: a picture, a letter for each point: "." for white and "#" for black.
-- Returns it with an "F" for each point that the bucket fills, from the first
private function _Filled pRows
   local tData, tChar, tAt, tFilled
   repeat for each char tChar in replaceText(pRows, "\n", empty)
      if tChar is "." then
         put numToByte(255) & numToByte(255) & numToByte(255) & numToByte(255) after tData
      else
         put numToByte(255) & numToByte(0) & numToByte(0) & numToByte(0) after tData
      end if
   end repeat
   create image "Maze"
   set the rect of image "Maze" to 0,0,the length of line 1 of pRows,the number of lines of pRows
   set the imageData of image "Maze" to tData
   choose bucket tool
   drag from 0,0 to 0,0
   choose browse tool
   put the imageData of image "Maze" into tData
   delete image "Maze"

   put 2 into tAt
   repeat for each char tChar in pRows
      if tChar is return then
         put return after tFilled
         next repeat
      end if
      if byte tAt to tAt + 2 of tData is numToByte(0) & numToByte(0) & numToByte(255) then
         put "F" after tFilled
      else
         put tChar after tFilled
      end if
      add 4 to tAt
   end repeat
   return tFilled
end _Filled

on TestPaintFillsWithTheBucket
   _Prepare
   -- Round to the right, and back in to the middle. Two places are behind a
   -- wall, and touch the rest only at a corner
   TestAssertIs "the bucket fills all that hangs together", \
         _Filled(".......#." & return & \
         "######.#." & return & \
         ".....#.##" & return & \
         ".###.#..#" & return & \
         ".#...#.#." & return & \
         ".#####.##" & return & \
         "........#"), \
         "FFFFFFF#." & return & \
         "######F#." & return & \
         "FFFFF#F##" & return & \
         "F###F#FF#" & return & \
         "F#FFF#F#." & return & \
         "F#####F##" & return & \
         "FFFFFFFF#"
end TestPaintFillsWithTheBucket

-- A comb of 6000 teeth, which all wait to be filled at once when its back has
-- been. (There was room for 4096, and the engine went on past the last)
on TestPaintFillsManyPartsWithTheBucket
   local tWhite, tBlack, tBlue, tBack, tTeeth, tExpected
   _Prepare
   put numToByte(255) & numToByte(255) & numToByte(255) into tWhite
   put numToByte(0) & numToByte(0) & numToByte(0) into tBlack
   put numToByte(0) & numToByte(0) & numToByte(255) into tBlue
   repeat 6000
      put numToByte(255) & tWhite & numToByte(255) & tWhite after tBack
      put numToByte(255) & tWhite & numToByte(255) & tBlack after tTeeth
   end repeat
   create image "Comb"
   set the rect of image "Comb" to 0,0,12000,4
   set the imageData of image "Comb" to tBack & tTeeth & tTeeth & tTeeth
   -- (the first byte of each point is no color)
   put the imageData of image "Comb" into tExpected
   replace byte 1 of tExpected & tWhite with byte 1 of tExpected & tBlue in tExpected

   choose bucket tool
   drag from 20,0 to 20,0
   choose browse tool
   TestAssert "the bucket fills each of many parts", the imageData of image "Comb" is tExpected
end TestPaintFillsManyPartsWithTheBucket

----------------------------------------------------------------
-- The right button takes away what the left one paints

-- As _Row, for what is there and what is not: "#" and "."
private function _ThereAt pY, pPlaces
   local tData, tX, tFound
   put the alphaData of image "Paper" into tData
   repeat for each item tX in pPlaces
      switch byteToNum(byte pY * 100 + tX + 1 of tData)
         case 0
            put "." after tFound
            break
         case 255
            put "#" after tFound
            break
         default
            put "?" after tFound
      end switch
   end repeat
   return tFound
end _ThereAt

-- pPoints: the mouse goes down at the first and is let go at the second; or, for a
-- polygon, is clicked at each (not with "click", which ends a polygon)
private command _Erase pTool, pPoints
   local tPaper, tThere, tPoint
   repeat 100 * 100
      put numToByte(255) & numToByte(255) & numToByte(255) & numToByte(255) after tPaper
      put numToByte(255) after tThere
   end repeat
   set the imageData of image "Paper" to tPaper
   set the alphaData of image "Paper" to tThere
   do "choose" && pTool && "tool"
   if pTool is "polygon" then
      repeat for each word tPoint in pPoints
         drag button 3 from tPoint to tPoint
      end repeat
   else
      drag button 3 from word 1 of pPoints to word 2 of pPoints
   end if
   choose browse tool
end _Erase

on TestPaintErasesWithTheRightButton
   local tTool
   _Prepare
   set the startAngle to 0
   set the arcAngle to 360
   set the roundRadius to 15
   set the polySides to 4
   set the lineSize to 5

   _Erase "pencil", "20,40 60,40"
   TestAssertIs "the pencil, across its line", _ThereAt(40, "18,19,20,21,40,59,60,61,62"), "##.....##"
   TestAssertIs "   and above and below it", _ThereAt(39, "20,40,60") & _ThereAt(41, "20,40,60"), "######"
   _Erase "line", "20,40 60,40"
   TestAssertIs "the line tool, across its line", _ThereAt(40, "10,24,40,56,70"), "#...#"
   TestAssertIs "   and above and below it", _ThereAt(36, "24,40,56") & _ThereAt(44, "24,40,56"), "######"
   _Erase "curve", "20,40 60,40"
   TestAssertIs "the curve tool, across its line", _ThereAt(40, "10,24,40,56,70"), "#...#"

   -- What is filled goes too
   repeat for each item tTool in "rectangle,round rect,oval"
      _Erase tTool, "20,20 80,80"
      TestAssertIs "the" && tTool && "tool, across its middle", _ThereAt(50, "10,20,30,50,70,80,90"), "#.....#"
      TestAssertIs "   and above and below it", _ThereAt(10, "20,50,80") & _ThereAt(90, "20,50,80"), "######"
   end repeat
   _Erase "regular polygon", "50,50 80,50"
   TestAssertIs "the regular polygon tool, across its middle", _ThereAt(50, "10,25,38,50,62,75,90"), "#.....#"
   _Erase "polygon", "20,20 80,20 80,80 20,80 20,20"
   TestAssertIs "the polygon tool, across its middle", _ThereAt(50, "10,20,30,50,70,80,90"), "#.....#"

   -- but not when nothing is filled
   set the filled to false
   _Erase "rectangle", "20,20 80,80"
   TestAssertIs "the line of a rectangle alone", _ThereAt(50, "10,20,30,50,70,80,90"), "#.###.#"

   -- and the left button paints again
   _Draw "line", "20,40", "60,40"
   TestAssertIs "the left button then paints", _At(40, "10,24,40,56,70"), ".LLL."
end TestPaintErasesWithTheRightButton

-- A pattern has colors of its own, and none of them stays
on TestPaintErasesWithAPattern
   local tPattern, tError
   _Prepare
   create image "Pattern"
   set the rect of image "Pattern" to 110,0,118,8
   repeat 32
      put numToByte(255) & numToByte(0) & numToByte(255) & numToByte(0) & numToByte(255) & numToByte(255) & numToByte(255) & numToByte(255) after tPattern
   end repeat
   set the imageData of image "Pattern" to tPattern
   set the brushPattern to the id of image "Pattern"
   _Draw "rectangle", "20,20", "80,80"
   TestAssertIs "a pattern fills what is painted", _At(50, "10,20,80,81,90"), ".L?L."
   _Erase "rectangle", "20,20 80,80"
   TestAssertIs "   and is taken away whole", _ThereAt(50, "10,20,30,50,70,80,90"), "#.....#"
   set the brushColor to "0,0,255"
end TestPaintErasesWithAPattern
