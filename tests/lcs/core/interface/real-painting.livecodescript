script "CoreInterfaceRealPainting"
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
The tools that paint in pictures, with a mouse that is moved and clicked on the screen.
*/

local sLibrary

on TestSetup
   local tProblem
   TestSkipIfNot "ui"
   TestSkipIfNot "platform", "Linux"
   put the effective filename of me into sLibrary
   set the itemDelimiter to slash
   put "_keys-and-mouse.livecodescript" into item -1 of sLibrary
   start using stack sLibrary
   put KeysAndMouseStart() into tProblem
   if tProblem is not empty then
      throw "there is no mouse:" && tProblem
   end if
   create stack "RealPainting"
   set the defaultStack to "RealPainting"
   set the rect of stack "RealPainting" to 100,100,700,600
   wait 50 milliseconds with messages
   KeysAndMouse "move 110 110; focus" && the windowId of stack "RealPainting"
   get WhatWasSaid()
   -- (so that no click counts as the second half of the last one)
   set the doubleClickInterval to 40
   set the grid to false
   set the filled to false
   set the lineSize to 3
   set the penColor to "black"
   set the brushColor to "red"
end TestSetup

on TestTeardown
   if there is a stack sLibrary then
      KeysAndMouseStop
   end if
   choose browse tool
   set the doubleClickInterval to 500
   set the grid to true
   set the filled to false
   set the centered to false
   set the lineSize to 1
   set the penColor to "black"
   set the brushColor to "white"
   if there is a stack "RealPainting" then
      delete stack "RealPainting"
   end if
   if there is a stack sLibrary then
      stop using stack sLibrary
      delete stack sLibrary
   end if
end TestTeardown

private command UseMouse pWhat
   KeysAndMouse pWhat
   TestAssertIs "done:" && pWhat, the result, empty
   set the defaultStack to "RealPainting"
end UseMouse


-- the mouse goes to a place of the card
private function Over pLoc
   return "move" && PlaceOnTheScreen(pLoc)
end Over

-- where the pointer goes down, where it goes then, and where it is let go
private function Dragged pFrom, pBetween, pTo
   return Over(pFrom) & "; down 1;" && Over(pBetween) & ";" && Over(pTo) & "; wait 20; up 1; wait 20"
end Dragged

-- A picture of 80 by 80, at 100,100
private command MakePicture
   if there is an image "picture" then
      delete image "picture"
   end if
   create image "picture"
   set the rect of image "picture" to 100,100,180,180
end MakePicture

-- What is in the picture at every eighth dot, from the fourth on: nothing, or a red, a black or
-- another one. A line of it for each line of the picture
private function PaintedIn pImage
   local tX, tY, tPixel, tData, tMask, tWhat
   put the imageData of image pImage into tData
   put the maskData of image pImage into tMask
   repeat with tY = 4 to the height of image pImage - 4 step 8
      repeat with tX = 4 to the width of image pImage - 4 step 8
         put tY * the width of image pImage + tX into tPixel
         put ColourOf(byte tPixel * 4 + 1 to tPixel * 4 + 4 of tData, byte tPixel + 1 of tMask) after tWhat
      end repeat
      put slash after tWhat
   end repeat
   return char 1 to -2 of tWhat
end PaintedIn

private function ColourOf pPixel, pMask
   if byteToNum(pMask) is 0 then
      return "."
   end if
   if byteToNum(byte 2 of pPixel) < 50 and byteToNum(byte 3 of pPixel) < 50 and byteToNum(byte 4 of pPixel) < 50 then
      return "#"
   end if
   if byteToNum(byte 2 of pPixel) > 200 and byteToNum(byte 3 of pPixel) < 50 and byteToNum(byte 4 of pPixel) < 50 then
      return "r"
   end if
   return "o"
end ColourOf

-- With this tool, over these places of the picture: what is in it then
private function PaintedWith pTool, pPlaces, pBefore, pAfter
   local tPlace, tMoves
   do "choose" && pTool && "tool"
   repeat for each word tPlace in pPlaces
      put Over((item 1 of tPlace + 100) & comma & (item 2 of tPlace + 100)) & "; wait 5; " after tMoves
      if tPlace is word 1 of pPlaces then
         put pBefore & "down 1; " after tMoves
      end if
   end repeat
   UseMouse tMoves & "up 1; " & pAfter & "wait 20"
   choose browse tool
   return PaintedIn("picture")
end PaintedWith

on TestShapesArePainted
   local tTool
   set the defaultStack to "RealPainting"
   MakePicture
   TestAssertIs "pencil", PaintedWith("pencil", "12,12 68,12 68,60"), "........../.########./........#./........#./........#./........#./........#./........#./........../.........."
   MakePicture
   TestAssertIs "line", PaintedWith("line", "12,12 20,50 68,60"), "........../.#......../..#......./........../........../........../.......#../........#./........../.........."
   MakePicture
   TestAssertIs "rectangle", PaintedWith("rectangle", "12,12 20,50 68,60"), "........../.########./.#......#./.#......#./.#......#./.#......#./.#......#./.########./........../.........."
   MakePicture
   TestAssertIs "oval", PaintedWith("oval", "12,12 20,50 68,60"), "........../....##..../..#....#../.#......#./.#......#./.#......#./..#....#../....##..../........../.........."
   MakePicture
   TestAssertIs "round rect", PaintedWith("round rect", "12,12 20,50 68,60"), "........../..######../.#......#./.#......#./.#......#./.#......#./.#......#./..######../........../.........."
   MakePicture
   TestAssertIs "regular polygon", PaintedWith("regular polygon", "12,12 20,50 68,60"), "........../........../........../........../........../........../........#./.....####./........../.........."
   MakePicture
   TestAssertIs "curve", PaintedWith("curve", "12,12 20,50 68,60"), "........../.#......../.#......../........../........../........../...##...../........#./........../.........."
   set the filled to true
   MakePicture
   TestAssertIs "line that is filled", PaintedWith("line", "12,12 20,50 68,60"), "........../.#......../..#......./........../........../........../.......#../........#./........../.........."
   MakePicture
   TestAssertIs "rectangle that is filled", PaintedWith("rectangle", "12,12 20,50 68,60"), "........../.########./.#rrrrrr#./.#rrrrrr#./.#rrrrrr#./.#rrrrrr#./.#rrrrrr#./.########./........../.........."
   MakePicture
   TestAssertIs "oval that is filled", PaintedWith("oval", "12,12 20,50 68,60"), "........../....##..../..#rrrr#../.#rrrrrr#./.#rrrrrr#./.#rrrrrr#./..#rrrr#../....##..../........../.........."
   MakePicture
   TestAssertIs "round rect that is filled", PaintedWith("round rect", "12,12 20,50 68,60"), "........../..######../.#rrrrrr#./.#rrrrrr#./.#rrrrrr#./.#rrrrrr#./.#rrrrrr#./..######../........../.........."
   MakePicture
   TestAssertIs "regular polygon that is filled", PaintedWith("regular polygon", "12,12 20,50 68,60"), "rrrrrrrr../rrrrrrrr../rrrrrrrr../rrrrrrrr../rrrrrrrr../rrrrrrrr../rrrrrrrr#./rrrrr####./........../.........."
   MakePicture
   TestAssertIs "curve that is filled", PaintedWith("curve", "12,12 20,50 68,60"), "........../.#......../.##......./..rr....../..rrr...../..rrrr..../...##rr#../........#./........../.........."
   set the filled to false
   set the centered to true
   MakePicture
   TestAssertIs "line around its middle", PaintedWith("line", "40,40 50,50 60,68"), "........../..#......./........../........../....#...../.....#..../........../........../.......#../.........."
   MakePicture
   TestAssertIs "rectangle around its middle", PaintedWith("rectangle", "40,40 50,50 60,68"), "........../..######../..#....#../..#....#../..#....#../..#....#../..#....#../..#....#../..######../.........."
   MakePicture
   TestAssertIs "oval around its middle", PaintedWith("oval", "40,40 50,50 60,68"), "........../....##..../........../..#....#../..#....#../..#....#../..#....#../........../....##..../.........."
   MakePicture
   TestAssertIs "round rect around its middle", PaintedWith("round rect", "40,40 50,50 60,68"), "........../...####.../..#....#../..#....#../..#....#../..#....#../..#....#../..#....#../...####.../.........."
   MakePicture
   TestAssertIs "regular polygon around its middle", PaintedWith("regular polygon", "40,40 50,50 60,68"), "........../..#......./.......#../........../........../........../.#......../.##....#../.......#../.........."
end TestShapesArePainted

on TestShapesWithTheShiftKey
   local tTool
   set the defaultStack to "RealPainting"
   MakePicture
   TestAssertIs "line with the shift key", PaintedWith("line", "12,12 20,50 68,44", "press Shift_L; ", "release Shift_L; "), "........../.#......../........../......#.../........#./........../........../........../........../.........."
   MakePicture
   TestAssertIs "rectangle with the shift key", PaintedWith("rectangle", "12,12 20,50 68,44", "press Shift_L; ", "release Shift_L; "), "........../.#####..../.#...#..../.#...#..../.#...#..../.#####..../........../........../........../.........."
   MakePicture
   TestAssertIs "oval with the shift key", PaintedWith("oval", "12,12 20,50 68,44", "press Shift_L; ", "release Shift_L; "), "........../...#....../........../.#...#..../........../...#....../........../........../........../.........."
   MakePicture
   TestAssertIs "round rect with the shift key", PaintedWith("round rect", "12,12 20,50 68,44", "press Shift_L; ", "release Shift_L; "), "........../..###...../.#...#..../.#...#..../.#...#..../..###...../........../........../........../.........."
   MakePicture
   TestAssertIs "regular polygon with the shift key", PaintedWith("regular polygon", "12,12 20,50 68,44", "press Shift_L; ", "release Shift_L; "), "........../.......#../........../........#./........#./......#.../...#....../.#......../........../.........."
   -- (the line with the colour of the brush)
   MakePicture
   TestAssertIs "with the alt key", PaintedWith("rectangle", "12,12 20,50 68,44", "press Alt_L; ", "release Alt_L; "), "........../.rrrrrrrr./.r......r./.r......r./.r......r./.rrrrrrrr./........../........../........../.........."
end TestShapesWithTheShiftKey

on TestPolygons
   set the defaultStack to "RealPainting"
   MakePicture
   choose polygon tool
   UseMouse Over("112,112") & "; down 1; up 1; wait 60;" && Over("168,112") & "; wait 60; down 1; up 1; wait 60;" && Over("168,168") & "; wait 60; down 1; up 1; wait 60;" && \
         Over("112,112") & "; wait 60; down 1; up 1; wait 20"
   choose browse tool
   TestAssertIs "a polygon that comes back to its start", PaintedIn("picture"), "........../.########./..#.....#./...#....#./....#...#./.....#..#./......#.#./.......##./........#./.........."
   MakePicture
   choose polygon tool
   set the doubleClickInterval to 500
   UseMouse Over("112,112") & "; wait 520; down 1; up 1; wait 520;" && Over("168,112") & "; down 1; up 1; wait 520;" && Over("168,168") & "; down 1; up 1; down 1; up 1; wait 20"
   set the doubleClickInterval to 40
   choose browse tool
   TestAssertIs "a polygon that two clicks end", PaintedIn("picture"), "........../.########./........#./........#./........#./........#./........#./........#./........#./.........."
   MakePicture
   choose polygon tool
   UseMouse Over("112,112") & "; down 1; up 1; wait 60;" && Over("168,112") & "; wait 60; down 1; up 1; wait 60;" && Over("168,168") & "; wait 60; down 3; up 3; wait 20"
   choose browse tool
   TestAssertIs "a polygon that the other button ends", PaintedIn("picture"), "........../.########./........#./........#./........#./........#./........#./........#./........#./.........."
end TestPolygons

on TestBrushes
   local tBrush
   set the defaultStack to "RealPainting"
   create image "brush"
   set the rect of image "brush" to 300,300,308,308
   set the filename of image "brush" to empty
   choose rectangle tool
   set the filled to true
   UseMouse Dragged("300,300", "304,304", "308,308")
   choose browse tool
   put the id of image "brush" into tBrush
   set the brush to tBrush
   set the spray to tBrush
   set the eraser to tBrush
   MakePicture
   TestAssertIs "a brush", PaintedWith("brush", "12,12 20,50 68,60"), "........../.r......../.rr......./..r......./..r......./..r......./..rrr...../.....rrrr./........../.........."
   MakePicture
   TestAssertIs "a brush the other way", PaintedWith("brush", "68,60 20,50 12,12"), "........../.r......../.rr......./..r......./..r......./..r......./..rrr...../.....rrrr./........../.........."
   MakePicture
   TestAssertIs "a brush down and up", PaintedWith("brush", "12,68 20,12 68,68"), "........../..rr....../..rr....../..r.r...../..r.rr..../..r..rr.../..r...rr../..r....rr./.rr.....r./.........."
   MakePicture
   TestAssertIs "a spray can", PaintedWith("spray can", "12,12 20,50 68,60"), "........../.r......../........../........../........../........../..r......./........r./........../.........."
   -- what was painted is taken away again
   set the filled to true
   MakePicture
   get PaintedWith("rectangle", "1,1 30,30 79,79")
   TestAssertIs "a picture that is filled", it, "rrrrrrrrrr/rrrrrrrrrr/rrrrrrrrrr/rrrrrrrrrr/rrrrrrrrrr/rrrrrrrrrr/rrrrrrrrrr/rrrrrrrrrr/rrrrrrrrrr/rrrrrrrrrr"
   TestAssertIs "an eraser", PaintedWith("eraser", "12,12 20,50 68,60"), "rrrrrrrrrr/r.rrrrrrrr/r..rrrrrrr/rr.rrrrrrr/rr.rrrrrrr/rr.rrrrrrr/rr...rrrrr/rrrrr....r/rrrrrrrrrr/rrrrrrrrrr"
   MakePicture
   get PaintedWith("rectangle", "1,1 30,30 79,79")
   choose brush tool
   UseMouse Over("120,120") & "; down 3;" && Over("130,130") & ";" && Over("150,150") & "; wait 20; up 3; wait 20"
   choose browse tool
   TestAssertIs "the other button takes away", PaintedIn("picture"), "rrrrrrrrrr/rrrrrrrrrr/rr..rrrrrr/rrr..rrrrr/rrrr..rrrr/rrrrr..rrr/rrrrrr.rrr/rrrrrrrrrr/rrrrrrrrrr/rrrrrrrrrr"
end TestBrushes

on TestBucket
   set the defaultStack to "RealPainting"
   MakePicture
   get PaintedWith("curve", "4,4 76,4 76,44 44,44 44,20 28,20 28,60 60,60 60,76 4,76 4,4")
   TestAssertIs "a shape with corners", it, "##########/#........#/#..###...#/#..#.#...#/#..#.#...#/#..#.#####/#..#....../#..#####../#......#../########.."
   TestAssertIs "is filled", PaintedWith("bucket", "12,40"), "##########/#rrrrrrrr#/#rr###rrr#/#rr#.#rrr#/#rr#.#rrr#/#rr#.#####/#rr#....../#rr#####../#rrrrrr#../########.."
   TestAssertIs "what is round it is filled", PaintedWith("bucket", "70,70"), "##########/#rrrrrrrr#/#rr###rrr#/#rr#r#rrr#/#rr#r#rrr#/#rr#r#####/#rr#rrrrrr/#rr#####rr/#rrrrrr#rr/########rr"
   TestAssertIs "what it is painted with is changed", PaintedWith("bucket", "4,40"), "rrrrrrrrrr/rrrrrrrrrr/rrrrrrrrrr/rrrrrrrrrr/rrrrrrrrrr/rrrrrrrrrr/rrrrrrrrrr/rrrrrrrrrr/rrrrrrrrrr/rrrrrrrrrr"
end TestBucket

on TestPatterns
   local tData
   set the defaultStack to "RealPainting"
   create image "pattern"
   set the rect of image "pattern" to 300,300,308,308
   choose rectangle tool
   set the filled to true
   set the brushColor to "blue"
   UseMouse Dragged("300,300", "304,304", "308,308")
   choose browse tool
   set the penPattern to the id of image "pattern"
   set the brushPattern to the id of image "pattern"
   MakePicture
   TestAssertIs "the pattern", PaintedIn("pattern"), "o"
   TestAssertIs "filled and drawn with a pattern", PaintedWith("rectangle", "12,12 20,50 68,60"), "........../.oooooooo./.oooooooo./.oooooooo./.oooooooo./.oooooooo./.oooooooo./.oooooooo./........../.........."
   set the penPattern to empty
   set the brushPattern to empty
end TestPatterns

-- without a picture, they make one as large as the card
on TestPaintOnACard
   local tTool
   set the defaultStack to "RealPainting"
   repeat for each item tTool in "pencil,line,rectangle,oval,round rect,regular polygon,curve,bucket"
      do "choose" && tTool && "tool"
      UseMouse Dragged("52,60", "80,100", "172,140")
      choose browse tool
      TestAssertIs "what the" && tTool && "makes", the number of images && the rect of image 1, "1 0,0,600,500"
      TestAssert tTool && "paints in it", NumberPainted(the short id of image 1) > 50
      delete image 1
   end repeat
   choose eraser tool
   UseMouse Dragged("52,60", "80,100", "172,140")
   TestAssertIs "nothing is there to be erased", the number of images, 0
end TestPaintOnACard

private function NumberPainted pImage
   local tByte, tNumber, tMask
   put 0 into tNumber
   if pImage is a number then
      put the maskData of image id pImage into tMask
   else
      put the maskData of image pImage into tMask
   end if
   repeat for each byte tByte in tMask
      if byteToNum(tByte) > 0 then
         add 1 to tNumber
      end if
   end repeat
   return tNumber
end NumberPainted

on TestPartOfAPicture
   set the defaultStack to "RealPainting"
   MakePicture
   set the filled to true
   TestAssertIs "before", PaintedWith("rectangle", "12,12 20,20 28,28"), "........../.###....../.#r#....../.###....../........../........../........../........../........../.........."
   -- a part is chosen, and dragged away
   choose select tool
   UseMouse Dragged("106,106", "120,120", "134,134")
   wait 300 milliseconds with messages
   UseMouse Dragged("120,120", "140,130", "160,140")
   choose browse tool
   TestAssertIs "a part is moved", PaintedIn("picture"), "........../........../........../........../......#r#./......#r#./........../........../........../.........."
   -- and copied, with the control key
   choose select tool
   UseMouse Dragged("144,120", "160,140", "175,156")
   UseMouse Over("160,140") & "; press Control_L; down 1;" && Over("150,140") & ";" && Over("120,156") & "; wait 20; up 1; release Control_L; wait 20"
   choose browse tool
   TestAssertIs "a copy of the part", PaintedIn("picture"), "........../........../........../........../......#r#./......#r#./.#r#....../.#r#....../........../.........."
   choose select tool
   UseMouse Dragged("144,120", "160,140", "175,156")
   UseMouse "key Delete; wait 20"
   choose browse tool
   TestAssertIs "the part is deleted", PaintedIn("picture"), "........../........../........../........../........../........../.#r#....../.#r#....../........../.........."
   -- a square with the shift key, and round its middle
   choose select tool
   set the centered to true
   UseMouse Over("120,150") & "; down 1; press Shift_L;" && Over("126,160") & ";" && Over("130,170") & "; wait 20; up 1; release Shift_L; wait 20"
   set the centered to false
   UseMouse "key Delete; wait 20"
   choose browse tool
   TestAssertIs "a square part is deleted", PaintedIn("picture"), "........../........../........../........../........../........../........../........../........../.........."
end TestPartOfAPicture

on TestTextInAPicture
   set the defaultStack to "RealPainting"
   MakePicture
   choose text tool
   UseMouse Over("110,140") & "; down 1; up 1; key a; key b; wait 700; key BackSpace; key c; key Return; key d; wait 20"
   choose browse tool
   TestAssertIs "a text is no control of its own", the number of controls, 1
   TestAssertIs "and is not painted", NumberPainted("picture"), 0
end TestTextInAPicture

-- the smallest rectangle round all that is painted
private function PaintedRect pImage
   local tMask, tX, tY, tByte, tLeft, tTop, tRight, tBottom
   put the maskData of image pImage into tMask
   put the width of image pImage into tLeft
   put the height of image pImage into tTop
   repeat for each byte tByte in tMask
      if byteToNum(tByte) > 0 then
         put min(tLeft, tX) into tLeft
         put min(tTop, tY) into tTop
         put max(tRight, tX + 1) into tRight
         put max(tBottom, tY + 1) into tBottom
      end if
      add 1 to tX
      if tX = the width of image pImage then
         put 0 into tX
         add 1 to tY
      end if
   end repeat
   return tLeft & comma & tTop & comma & tRight & comma & tBottom
end PaintedRect

-- No command makes the control that shows a picture larger, and the engine asks for it in a stack
-- named Magnify. In a stack file it is as a scrollbar is that has nothing but its defaults, with
-- another number before it
private command MakeMagnifier pFile
   local tData, tId
   create stack "Magnify"
   set the defaultStack to "Magnify"
   create scrollbar "picture"
   set the rect of scrollbar "picture" to 0,0,256,256
   put the id of scrollbar "picture" into tId
   save stack "Magnify" as pFile
   delete stack "Magnify"
   put URL ("binfile:" & pFile) into tData
   put binaryEncode("C", 16) into byte byteOffset(binaryEncode("CN", 15, tId), tData) of tData
   put tData into URL ("binfile:" & pFile)
   get the name of stack pFile
   set the defaultStack to "RealPainting"
end MakeMagnifier

-- the mouse goes to the middle of this dot of what is shown
private function OverDot pLoc
   return "move" && (the left of stack "Magnify" + 8 * item 1 of pLoc + 4) && (the top of stack "Magnify" + 8 * item 2 of pLoc + 4)
end OverDot

on TestMagnifier
   local tFolder, tBefore
   set the defaultStack to "RealPainting"
   put TestMakeFolder() into tFolder
   MakeMagnifier tFolder & "/magnify.oxtstack"
   set the script of this card to ScriptThatSays("colorChanged")
   MakePicture
   set the lineSize to 1
   choose pencil tool
   set the magnify of image "picture" to true
   wait 100 milliseconds with messages
   TestAssert "it is shown larger", the magnify of image "picture"
   TestAssertIs "as a palette, with 32 by 32 dots of it", the mode of stack "Magnify" && the width of stack "Magnify" && the height of stack "Magnify", "4 256 256"
   -- 20 dots down, and no others
   UseMouse OverDot("5,5") & "; down 1;" && OverDot("5,10") & ";" && OverDot("5,24") & "; wait 20; up 1; wait 20"
   TestAssertIs "painted in the large one", NumberPainted("picture"), "20"
   -- the frame round the dots that are shown is dragged by its edge
   UseMouse Over("121,121") & "; down 1; wait 20"
   TestAssertIs "the screen shows it all after the press on that edge", WhatIsNotDrawn(), empty
   UseMouse Over("125,125") & "; wait 20;" && Over("112,112") & "; wait 20"
   TestAssertIs "and while it is dragged", WhatIsNotDrawn(), empty
   UseMouse "up 1; wait 50"
   TestAssertIs "and then", WhatIsNotDrawn(), empty
   put NumberPainted("picture") into tBefore
   TestAssertIs "nothing is painted by that", tBefore && PaintedRect("picture"), "20 29,29,30,49"
   UseMouse OverDot("5,5") & "; down 1;" && OverDot("9,5") & "; wait 20; up 1; wait 20"
   TestAssertIs "but the place is another one", NumberPainted("picture") - tBefore && PaintedRect("picture"), "5 20,20,30,49"
   -- other tools
   choose curve tool
   UseMouse OverDot("2,2") & "; down 1;" && OverDot("2,20") & "; wait 5;" && OverDot("10,20") & "; wait 20; up 1; wait 20"
   TestAssertIs "a curve in the large one", NumberPainted("picture") - tBefore && PaintedRect("picture"), "32 17,17,30,49"
   choose select tool
   UseMouse OverDot("1,1") & "; down 1;" && OverDot("10,10") & ";" && OverDot("12,25") & "; wait 20; up 1; wait 400"
   UseMouse OverDot("5,5") & "; down 1;" && OverDot("10,10") & ";" && OverDot("15,5") & "; wait 20; up 1; wait 20"
   choose browse tool
   TestAssertIs "a part is moved in the large one", NumberPainted("picture") - tBefore && PaintedRect("picture"), "31 27,17,36,49"
   choose dropper tool
   get WhatWasSaid()
   UseMouse OverDot("15,15") & "; down 1; up 1; wait 20"
   TestAssertIs "the dropper takes a colour from it", WhatWasSaid(), "colorChanged"
   -- a click with the control key ends it, and another one in the picture begins again
   choose pencil tool
   UseMouse OverDot("15,15") & "; press Control_L; down 1; up 1; release Control_L; wait 20"
   TestAssert "it is not shown larger any more", not the magnify of image "picture"
   UseMouse Over("140,140") & "; press Control_L; down 1; up 1; release Control_L; wait 20"
   TestAssert "it is again", the magnify of image "picture"
   UseMouse Over("140,140") & "; press Control_L; down 1; up 1; release Control_L; wait 20"
   TestAssert "and is not", not the magnify of image "picture"
   -- (a click where nothing is painted is none on the picture)
   set the filled to true
   get PaintedWith("rectangle", "1,1 30,30 79,79")
   set the magnify of image "picture" to true
   choose pointer tool
   UseMouse Over("140,140") & "; down 1; up 1; wait 20"
   TestAssert "a picture that is selected is not", not the magnify of image "picture"
   set the magnify of image "picture" to true
   close stack "Magnify"
   wait 20 milliseconds with messages
   TestAssert "a picture is not when that stack is closed", not the magnify of image "picture"
   choose browse tool
   delete stack "Magnify"
   TestRemoveFolder tFolder
end TestMagnifier

-- a picture whose handle is dragged up and to the left with the control key
private function CroppedBy pHandle
   MakePicture
   get PaintedWith("rectangle", "12,12 20,50 68,60")
   choose pointer tool
   select image "picture"
   UseMouse Over(pHandle) & "; press Control_L; down 1;" && Over((item 1 of pHandle + 8) & comma & (item 2 of pHandle + 8)) & ";" && \
         Over((item 1 of pHandle - 16) & comma & (item 2 of pHandle - 16)) & "; wait 20; up 1; release Control_L; wait 20"
   choose browse tool
   return the rect of image "picture" && PaintedIn("picture")
end CroppedBy

-- its place is another one then, and what is in it stays as large as it was
on TestPicturesAreCropped
   set the defaultStack to "RealPainting"
   TestAssertIs "cropped by the lower side", CroppedBy("140,180"), "100,100,180,164 ........../.########./.#......#./.#......#./.#......#./.#......#./.#......#./.########."
   TestAssertIs "cropped by the left side", CroppedBy("100,140"), "84,100,180,180 ............/...########./...#......#./...#......#./...#......#./...#......#./...#......#./...########./............/............"
   TestAssertIs "cropped by the lower right", CroppedBy("181,181"), "100,100,164,164 ......../.#######/.#....../.#....../.#....../.#....../.#....../.#######"
   TestAssertIs "cropped by the upper left", CroppedBy("99,99"), "84,84,180,180 ............/............/............/...########./...#......#./...#......#./...#......#./...#......#./...#......#./...########./............/............"
end TestPicturesAreCropped
