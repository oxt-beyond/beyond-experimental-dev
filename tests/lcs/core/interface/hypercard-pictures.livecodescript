script "CoreInterfaceHyperCardPictures"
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


-- The pictures (PICT resources) of an imported HyperCard stack. Each test
-- writes its pictures order by order, puts them into the resource fork of a
-- small stack, imports it, and compares what was drawn with a drawing made of
-- letters: one letter for each pixel, one word for each row.

local sResources, sStack, sFolder

-- The bytes of a list of hexadecimal words, "0030 0001"
private function Hex pText
   local tData
   replace space with empty in pText
   replace return with empty in pText
   put binaryEncode("H*", pText) into tData
   return tData
end Hex

-- The bytes of a list of numbers, each in two bytes
private function Numbers pList
   local tData, tNumber
   repeat for each item tNumber in pList
      put (tNumber + 65536) mod 65536 into tNumber
      put numToByte(tNumber div 256) & numToByte(tNumber mod 256) after tData
   end repeat
   return tData
end Numbers

private function FourBytes pNumber
   return numToByte(pNumber div 16777216 mod 256) & numToByte(pNumber div 65536 mod 256) \
         & numToByte(pNumber div 256 mod 256) & numToByte(pNumber mod 256)
end FourBytes

-- An order of a version 2 picture: its number in hexadecimal, its numbers,
-- and bytes after them
private function Order pOrder, pNumbers, pBytes
   return Hex(pOrder) & Numbers(pNumbers) & pBytes
end Order

-- A whole version 2 picture of pWidth by pHeight pixels
private function Picture pWidth, pHeight, pOrders
   return Numbers("0,0,0," & pHeight & comma & pWidth) & Hex("0011 02FF") \
         & Hex("0C00 FFFF FFFF 0048 0000 0048 0000") & Numbers("0,0," & pHeight & comma & pWidth) & FourBytes(0) \
         & pOrders & Hex("00FF")
end Picture

-- A whole version 1 picture, whose orders are one byte each
private function OldPicture pWidth, pHeight, pOrders
   return Numbers("0,0,0," & pHeight & comma & pWidth) & Hex("1101") & pOrders & Hex("FF")
end OldPicture

-- The pen's colour and the background's: red and blue
private function RedOnBlue
   return Hex("001A FFFF 0000 0000 001B 0000 0000 FFFF")
end RedOnBlue

-- A polygon: its points, each down and then across
private function Polygon pPoints
   return Numbers(10 + 2 * the number of items of pPoints) & Numbers("0,0,0,0") & Numbers(pPoints)
end Polygon

-- A region: its bounds, and for each row where it changes the row, the
-- places where it starts and ends, and "end"
private function Region pBounds, pRows
   if pRows is empty then
      return Numbers(10) & Numbers(pBounds)
   end if
   replace "end" with "32767" in pRows
   put ",32767" after pRows
   return Numbers(10 + 2 * the number of items of pRows) & Numbers(pBounds) & Numbers(pRows)
end Region

-- The head of a pixel map: its bytes in a row, its bounds, how it is packed,
-- and its bits and parts for each pixel
private function PixelMap pRowBytes, pBounds, pPacking, pBits, pParts
   return Numbers(32768 + pRowBytes) & Numbers(pBounds) & Numbers("0," & pPacking) & FourBytes(0) \
         & Hex("0048 0000 0048 0000") & Numbers("0," & pBits & comma & pParts & comma & pBits div pParts) \
         & FourBytes(0) & FourBytes(0) & FourBytes(0)
end PixelMap

-- A table of white, red, green, blue, yellow and black, each with its number,
-- or with none of them numbered
private function ColourTable pInOrder
   local tColour, tTable, tNumber, tFlags
   put 0 into tNumber
   repeat for each item tColour in "FFFFFFFFFFFF,FFFF00000000,0000FFFF0000,00000000FFFF,FFFFFFFF0000,000000000000"
      if pInOrder then
         put Numbers(0) after tTable
      else
         put Numbers(tNumber) after tTable
      end if
      put Hex(tColour) after tTable
      add 1 to tNumber
   end repeat
   if pInOrder then
      put "8000" into tFlags
   else
      put "0000" into tFlags
   end if
   return FourBytes(0) & Hex(tFlags) & Numbers(tNumber - 1) & tTable
end ColourTable

-- Put a picture into the resource fork that ImportPictures makes
private command AddPicture pId, pPicture
   put pPicture into sResources[pId]
end AddPicture

-- Import a stack whose resource fork has the pictures added so far
private command ImportPictures pName
   local tId, tIds, tData, tReferences, tMap, tFork, tError
   put the keys of sResources into tIds
   sort lines of tIds numeric
   repeat for each line tId in tIds
      put Numbers(tId) & Numbers(-1) & numToByte(0) & byte 2 to 4 of FourBytes(the number of bytes of tData) & FourBytes(0) after tReferences
      put FourBytes(the number of bytes of sResources[tId]) & sResources[tId] after tData
   end repeat
   -- the map: where the header was, the list of types, the list of pictures
   put FourBytes(0) & FourBytes(0) & FourBytes(0) & FourBytes(0) & FourBytes(0) & Numbers("0,0") into tMap
   put Numbers("28," & 28 + 2 + 8 + the number of bytes of tReferences) after tMap
   put Numbers("0") & "PICT" & Numbers(the number of lines of tIds - 1) & Numbers("10") & tReferences after tMap
   put FourBytes(256) & FourBytes(256 + the number of bytes of tData) & FourBytes(the number of bytes of tData) & FourBytes(the number of bytes of tMap) into tFork
   repeat 60 times
      put FourBytes(0) after tFork
   end repeat
   put tData & tMap after tFork

   put the temporary folder & "/hc-pictures-" & pName & "-" & the milliseconds into sFolder
   create folder sFolder
   put "HC " & pName into sStack
   put url ("binfile:" & TestGetInputFile("hypercard/TestCardsBackgrounds.stack")) into url ("binfile:" & sFolder & slash & sStack)
   put tFork into url ("binfile:" & sFolder & slash & sStack & ".rsrc")
   lock messages
   try
      import stack from file (sFolder & slash & sStack)
   catch tError
   end try
   unlock messages
   TestAssertIs "the stack imports", tError is empty and there is a stack sStack, true
   delete variable sResources
end ImportPictures

private command CloseStack
   lock messages
   if there is a stack sStack then
      delete stack sStack
   end if
   unlock messages
   delete file (sFolder & slash & sStack)
   delete file (sFolder & slash & sStack & ".rsrc")
   delete folder sFolder
end CloseStack

-- The letter of a colour
private function LetterOf pColour
   switch pColour
      case "0,0,0"
         return "#"
      case "255,255,255"
         return "."
      case "255,0,0"
         return "R"
      case "0,255,0"
         return "G"
      case "0,0,255"
         return "B"
      case "255,255,0"
         return "Y"
      case "0,255,255"
         return "C"
      case "255,0,255"
         return "M"
      -- the colours of the first QuickDraw
      case "252,243,5"
         return "y"
      case "242,8,132"
         return "m"
      case "221,8,6"
         return "r"
      case "2,171,234"
         return "c"
      case "31,183,20"
         return "g"
      case "0,0,212"
         return "b"
      default
         return "(" & pColour & ")"
   end switch
end LetterOf

private function DrawingOf pId
   local tImage, tData, tX, tY, tAt, tRows, tWidth, tLetters, tColour
   if there is no image ("PICT" && pId) of bkgnd "HC Pictures" of stack sStack then
      return "no picture"
   end if
   put the long id of image ("PICT" && pId) of bkgnd "HC Pictures" of stack sStack into tImage
   put the imageData of tImage into tData
   put the width of tImage into tWidth
   put 1 into tAt
   repeat the height of tImage times
      repeat tWidth times
         put byteToNum(byte tAt + 1 of tData) & comma & byteToNum(byte tAt + 2 of tData) & comma & byteToNum(byte tAt + 3 of tData) into tColour
         if tLetters[tColour] is empty then
            put LetterOf(tColour) into tLetters[tColour]
         end if
         put tLetters[tColour] after tRows
         add 4 to tAt
      end repeat
      put space after tRows
   end repeat
   return word 1 to -1 of tRows
end DrawingOf

private command ExpectDrawing pDescription, pId, pRows
   TestAssertIs pDescription, DrawingOf(pId), pRows
end ExpectDrawing

on TestHyperCardPictureShapes
   -- a frame, a painted, an erased, an inverted and a filled one of each
   -- shape, each in its own 8 by 8 corner
   local tGround, tOrders
   -- a pen pattern of grey, a fill pattern of stripes
   put Order("000A", "", Hex("FF00 FF00 FF00 FF00")) into tGround

   put tGround & Order("0030", "0,0,7,7") & Order("0031", "0,8,7,15") & Order("0031", "0,16,8,24") & Order("0032", "1,17,7,23") \
         & Order("0033", "2,26,6,30") & Order("0034", "0,32,7,39") into tOrders
   AddPicture 400, Picture(40, 8, tOrders)

   put tGround & Order("000B", "4,4") & Order("0040", "0,0,7,7") & Order("0041", "0,8,7,15") & Order("0031", "0,16,8,24") & Order("0042", "1,17,7,23") \
         & Order("0043", "1,25,7,31") & Order("0044", "0,32,7,39") into tOrders
   AddPicture 401, Picture(40, 8, tOrders)

   put tGround & Order("0050", "0,0,7,7") & Order("0051", "0,8,7,15") & Order("0031", "0,16,8,24") & Order("0052", "1,17,7,23") \
         & Order("0053", "1,25,7,31") & Order("0054", "0,32,7,39") into tOrders
   AddPicture 402, Picture(40, 8, tOrders)

   -- arcs: from 0 degrees, the top, clockwise
   put tGround & Order("0060", "0,0,8,8,0,90") & Order("0061", "0,8,8,16,0,90") & Order("0031", "0,16,8,24") & Order("0062", "0,16,8,24,90,90") \
         & Order("0063", "0,24,8,32,180,180") & Order("0064", "0,32,8,40,0,-90") into tOrders
   AddPicture 403, Picture(40, 8, tOrders)

   ImportPictures "Shapes"
   ExpectDrawing "rectangles", 400, \
         "#######.#######.########........#######. " & \
         "#.....#.#######.#......#................ " & \
         "#.....#.#######.#......#..####..#######. " & \
         "#.....#.#######.#......#..####.......... " & \
         "#.....#.#######.#......#..####..#######. " & \
         "#.....#.#######.#......#..####.......... " & \
         "#######.#######.#......#........#######. " & \
         "................########................"
   ExpectDrawing "round rectangles", 401, \
         ".#####...#####..########.........#####.. " & \
         "#.....#.#######.##....##..####.......... " & \
         "#.....#.#######.#......#.######.#######. " & \
         "#.....#.#######.#......#.######......... " & \
         "#.....#.#######.#......#.######.#######. " & \
         "#.....#.#######.#......#.######......... " & \
         ".#####...#####..##....##..####...#####.. " & \
         "................########................"
   ExpectDrawing "ovals", 402, \
         "..###.....###...########..........###... " & \
         ".#...#...#####..##....##..####.......... " & \
         "#.....#.#######.#......#.######.#######. " & \
         "#.....#.#######.#......#.######......... " & \
         "#.....#.#######.#......#.######.#######. " & \
         ".#...#...#####..#......#.######......... " & \
         "..###.....###...##....##..####....###... " & \
         "................########................"
   ExpectDrawing "arcs", 403, \
         "....##......##..########..##......##.... " & \
         "......#.....###.########.###............ " & \
         ".......#....################....####.... " & \
         ".......#....################............ " & \
         "................####....####............ " & \
         "................####....####............ " & \
         "................####...#.###............ " & \
         "................####..##..##............"
   CloseStack
end TestHyperCardPictureShapes

on TestHyperCardPictureSameShapes
   -- "the same shape again" draws the last shape of its kind
   local tOrders, tShape
   repeat for each item tShape in "0031,0041,0051"
      put Order("000A", "", Hex("FF00 FF00 FF00 FF00")) & Order("000B", "4,4") into tOrders
      -- painted, then its right half erased through the clip, then framed
      put Order(tShape, "0,0,8,8") & Order("0001", "", Region("0,4,8,8")) after tOrders
      put Order("00" & char 3 of tShape & "A", "") & Order("0001", "", Region("0,0,8,8")) after tOrders
      put Order("00" & char 3 of tShape & "8", "") after tOrders
      AddPicture 410 + char 3 of tShape, Picture(8, 8, tOrders)
   end repeat
   -- an arc keeps its rectangle and is given new angles
   AddPicture 416, Picture(8, 8, Order("0061", "0,0,8,8,0,90") & Order("0069", "180,90"))
   AddPicture 417, Picture(8, 8, Order("0071", "", Polygon("0,0,8,0,8,8")) & Order("007B", ""))
   AddPicture 418, Picture(8, 8, Order("0081", "", Region("0,0,4,8")) & Order("008B", ""))
   ImportPictures "Same"
   ExpectDrawing "the same rectangle", 413, \
         "######## " & \
         "####...# " & \
         "####...# " & \
         "####...# " & \
         "####...# " & \
         "####...# " & \
         "####...# " & \
         "########"
   ExpectDrawing "the same round rectangle", 414, \
         ".######. " & \
         "####...# " & \
         "####...# " & \
         "####...# " & \
         "####...# " & \
         "####...# " & \
         "####...# " & \
         ".######."
   ExpectDrawing "the same oval", 415, \
         "..####.. " & \
         ".###..#. " & \
         "####...# " & \
         "####...# " & \
         "####...# " & \
         "####...# " & \
         ".###..#. " & \
         "..####.."
   ExpectDrawing "the same arc", 416, \
         "....##.. " & \
         "....###. " & \
         "....#### " & \
         "....#### " & \
         "####.... " & \
         "####.... " & \
         ".###.... " & \
         "..##...."
   ExpectDrawing "the same polygon, inverted", 417, \
         "........ " & \
         "........ " & \
         "........ " & \
         "........ " & \
         "........ " & \
         "........ " & \
         "........ " & \
         "........"
   ExpectDrawing "the same region, inverted", 418, \
         "........ " & \
         "........ " & \
         "........ " & \
         "........ " & \
         "........ " & \
         "........ " & \
         "........ " & \
         "........"
   CloseStack
end TestHyperCardPictureSameShapes

on TestHyperCardPicturePolygonsAndRegions
   local tTriangle, tRing, tOrders
   put Polygon("0,0,7,0,7,7,0,0") into tTriangle
   put Order("0070", "", tTriangle) into tOrders
   put Order("0071", "", Polygon("0,8,8,8,8,16")) after tOrders
   put Order("0031", "0,16,8,24") & Order("0072", "", Polygon("0,16,8,16,8,24")) after tOrders
   -- a star crosses itself: its middle is outside it
   put Order("0073", "", Polygon("0,24,8,32,0,32,8,24")) after tOrders
   -- a polygon of one point draws nothing
   put Order("0071", "", Polygon("4,36")) after tOrders
   AddPicture 420, Picture(40, 8, tOrders)

   -- a ring: a square with a hole
   put Region("0,0,8,8", "0,0,8,end,2,2,6,end,6,2,6,end,8,0,8,end") into tRing
   put Order("0081", "", tRing) into tOrders
   put Order("0080", "", Region("0,8,8,16", "0,8,16,end,3,12,16,end,8,8,12,end")) after tOrders
   put Order("0031", "0,16,8,24") & Order("0082", "", Region("2,18,6,22")) after tOrders
   put Order("0083", "", Region("0,24,8,32", "0,24,32,end,1,25,32,end,2,26,32,end,3,27,32,end,4,28,32,end")) after tOrders
   AddPicture 421, Picture(32, 8, tOrders)
   ImportPictures "Polygons"
   ExpectDrawing "polygons", 420, \
         "#.......#........########............... " & \
         "##......##........########.....#........ " & \
         "#.#.....###........########...##........ " & \
         "#..#....####........########.###........ " & \
         "#...#...#####........#######.###........ " & \
         "#....#..######........#####...##........ " & \
         "#.....#.#######........###.....#........ " & \
         "################........#..............."
   ExpectDrawing "regions", 421, \
         "#########......################# " & \
         "#########......##########....... " & \
         "##....###...######....###.###### " & \
         "##....###..#....##....###.#..... " & \
         "##....###..#....##....###.#.#### " & \
         "##....###..#....##....###.#.#### " & \
         "#########..#....#########.#.#### " & \
         "############....#########.#.####"
   CloseStack
end TestHyperCardPicturePolygonsAndRegions

on TestHyperCardPictureLines
   local tOrders
   put Order("0020", "0,0,0,7") & Order("0021", "7,7") into tOrders
   put Order("0022", "0,8", Hex("0707")) & Order("0023", "", Hex("00F9")) after tOrders
   put Order("0007", "2,3") & Order("0020", "0,16,5,16") & Order("0021", "5,21") after tOrders
   -- a pen of no width draws nothing
   put Order("0007", "0,0") & Order("0020", "0,22,7,22") & Order("0030", "0,0,8,8") & Order("0060", "0,0,8,8,0,360") after tOrders
   AddPicture 430, Picture(24, 8, tOrders)
   ImportPictures "Lines"
   ExpectDrawing "lines", 430, \
         "#########......####..... " & \
         ".......#.#.....####..... " & \
         ".......#..#....####..... " & \
         ".......#...#...####..... " & \
         ".......#....#..####..... " & \
         ".......#.....#.######### " & \
         ".......#......########## " & \
         ".......#.......#........"
   CloseStack
end TestHyperCardPictureLines

on TestHyperCardPicturePenModes
   -- a pen whose left half draws, over rows of black and rows of white, in
   -- each mode: copy, or, xor, clear, and the four of the opposite pattern
   local tOrders, tMode, tBase
   repeat for each item tBase in "0,8"
      put Order("0031", "0,0,2,64") & RedOnBlue() & Order("0009", "", Hex("F0F0 F0F0 F0F0 F0F0")) into tOrders
      repeat with tMode = 0 to 7
         put Order("0008", tBase + tMode) & Order("0031", "0," & tMode * 8 & ",4," & tMode * 8 + 8) after tOrders
      end repeat
      AddPicture 440 + tBase, Picture(64, 4, tOrders)
   end repeat
   -- erased in the background's colour, and filled with the fill's pattern
   put RedOnBlue() & Order("0002", "", Hex("0000 0000 0000 0000")) & Order("000A", "", Hex("CCCC CCCC 3333 3333")) into tOrders
   put Order("0032", "0,0,8,8") & Order("0034", "0,8,8,16") after tOrders
   AddPicture 450, Picture(16, 8, tOrders)
   -- erased with the background's pattern, which is white until it is set
   put RedOnBlue() & Order("0031", "0,0,8,16") & Order("0032", "0,0,8,4") & Order("0002", "", Hex("CCCC CCCC 3333 3333")) into tOrders
   put Order("0032", "0,8,4,16") & Order("0052", "4,8,8,16") after tOrders
   AddPicture 451, Picture(16, 8, tOrders)
   ImportPictures "Modes"
   ExpectDrawing "the source modes", 440, \
         "RRRRBBBBRRRR####....####BBBB####BBBBRRRR####RRRR####....####BBBB " & \
         "RRRRBBBBRRRR####....####BBBB####BBBBRRRR####RRRR####....####BBBB " & \
         "RRRRBBBBRRRR....####....BBBB....BBBBRRRR....RRRR....####....BBBB " & \
         "RRRRBBBBRRRR....####....BBBB....BBBBRRRR....RRRR....####....BBBB"
   ExpectDrawing "the pattern modes", 448, \
         "RRRRBBBBRRRR####....####BBBB####BBBBRRRR####RRRR####....####BBBB " & \
         "RRRRBBBBRRRR####....####BBBB####BBBBRRRR####RRRR####....####BBBB " & \
         "RRRRBBBBRRRR....####....BBBB....BBBBRRRR....RRRR....####....BBBB " & \
         "RRRRBBBBRRRR....####....BBBB....BBBBRRRR....RRRR....####....BBBB"
   ExpectDrawing "erased, and filled with a pattern", 450, \
         "BBBBBBBBRRBBRRBB " & \
         "BBBBBBBBRRBBRRBB " & \
         "BBBBBBBBRRBBRRBB " & \
         "BBBBBBBBRRBBRRBB " & \
         "BBBBBBBBBBRRBBRR " & \
         "BBBBBBBBBBRRBBRR " & \
         "BBBBBBBBBBRRBBRR " & \
         "BBBBBBBBBBRRBBRR"
   ExpectDrawing "erased with no pattern, and with one", 451, \
         "BBBBRRRRRRBBRRBB " & \
         "BBBBRRRRRRBBRRBB " & \
         "BBBBRRRRRRBBRRBB " & \
         "BBBBRRRRRRBBRRBB " & \
         "BBBBRRRRRBRRBBRR " & \
         "BBBBRRRRBBRRBBRR " & \
         "BBBBRRRRBBRRBBRR " & \
         "BBBBRRRRRBRRBBRR"
   CloseStack
end TestHyperCardPicturePenModes

on TestHyperCardPictureColours
   local tOrders, tColour, tLeft
   -- the eight colours of the first QuickDraw
   put 0 into tLeft
   repeat for each item tColour in "33,30,69,137,205,273,341,409"
      put Hex("000E") & FourBytes(tColour) & Order("0031", "0," & tLeft & ",1," & tLeft + 1) after tOrders
      put Hex("000F") & FourBytes(tColour) & Order("0032", "1," & tLeft & ",2," & tLeft + 1) after tOrders
      add 1 to tLeft
   end repeat
   AddPicture 460, Picture(8, 2, tOrders)
   ImportPictures "Colours"
   ExpectDrawing "the eight old colours", 460, "#.ymrcgb #.ymrcgb"
   CloseStack
end TestHyperCardPictureColours

on TestHyperCardPictureBitmaps
   local tOrders, tMode, tBits, tLeft
   -- a bitmap with one row of "on on off off", over black and over white, in
   -- each mode, 36 the transparent one and 64 the dithered copy
   put Hex("CCCC") into tBits
   put Order("0031", "0,0,1,40") into tOrders
   put 0 into tLeft
   repeat for each item tMode in "0,1,2,3,4,5,6,7,36,64"
      put Order("0090", "2,0,0,1,16,0,0,1,4,0," & tLeft & ",2," & tLeft + 4 & comma & tMode, tBits) after tOrders
      add 4 to tLeft
   end repeat
   AddPicture 470, Picture(40, 2, tOrders)
   -- in two colours: what is on has the pen's, and what is off the background's
   put Order("0031", "0,0,1,20") & RedOnBlue() into tOrders
   put 0 into tLeft
   repeat for each item tMode in "0,1,2,3,36"
      put Order("0090", "2,0,0,1,16,0,0,1,4,0," & tLeft & ",2," & tLeft + 4 & comma & tMode, tBits) after tOrders
      add 4 to tLeft
   end repeat
   AddPicture 473, Picture(20, 2, tOrders)
   -- and the other way round
   put Order("0031", "0,0,1,16") & RedOnBlue() into tOrders
   put 0 into tLeft
   repeat for each item tMode in "4,5,6,7"
      put Order("0090", "2,0,0,1,16,0,0,1,4,0," & tLeft & ",2," & tLeft + 4 & comma & tMode, tBits) after tOrders
      add 4 to tLeft
   end repeat
   AddPicture 474, Picture(16, 2, tOrders)
   -- in one colour, where what is on and what is off still differ
   put Order("0031", "0,0,1,16") & Hex("001A FFFF 0000 0000 001B FFFF 0000 0000") into tOrders
   put 0 into tLeft
   repeat for each item tMode in "1,3,5,7"
      put Order("0090", "2,0,0,1,16,0,0,1,4,0," & tLeft & ",2," & tLeft + 4 & comma & tMode, tBits) after tOrders
      add 4 to tLeft
   end repeat
   AddPicture 475, Picture(16, 2, tOrders)

   -- twice as large, a part only, and the source smaller than what is asked
   put Hex("8000 C000 E000 F000") into tBits
   put Order("0090", "2,0,0,4,16,0,0,4,4,0,0,8,8,0", tBits) into tOrders
   put Order("0090", "2,0,0,4,16,2,0,4,4,0,8,2,12,0", tBits) after tOrders
   put Order("0090", "2,0,0,4,16,-2,-2,6,6,0,16,8,24,0", tBits) after tOrders
   -- through a region
   put Order("0091", "2,0,0,4,16,0,0,4,4,0,24,8,32,0", Region("0,24,8,32", "0,24,28,end,4,24,32,end") & tBits) after tOrders
   -- nothing to draw on, and nothing to draw
   put Order("0090", "2,0,0,4,16,0,0,4,4,0,0,0,8,0", tBits) & Order("0090", "2,0,0,4,16,0,0,0,4,0,0,8,8,0", tBits) after tOrders
   AddPicture 471, Picture(32, 8, tOrders)

   -- packed: 64 pixels a row, runs and single bytes, and a byte of nothing
   put Order("0098", "8,0,0,2,64,0,0,2,64,0,0,2,64,0", Hex("07 FD FF 03 00 FF 00 0F") & Hex("07 80 01 AA 55 FB F0")) into tOrders
   AddPicture 472, Picture(64, 2, tOrders)
   ImportPictures "Bitmaps"
   ExpectDrawing "the modes of a bitmap", 470, \
         "##..####..##..##..########..##..######.. " & \
         "##..##..##........##..##..##....##..##.."
   ExpectDrawing "the modes of a bitmap in two colours", 473, "RRBBRR##..##BB##RR## RRBBRR..##..BB..RR.."
   ExpectDrawing "the opposite modes of a bitmap in two colours", 474, "BBRR##RR##..##BB BBRR..RR..##..BB"
   ExpectDrawing "the modes of a bitmap in one colour", 475, "RR##RR####RR##RR RR..RR....RR..RR"
   ExpectDrawing "parts of a bitmap", 471, \
         "##......###.............##...... " & \
         "##......####............##...... " & \
         "####..............#.....####.... " & \
         "####..............##....####.... " & \
         "######............###.......##.. " & \
         "######............####......##.. " & \
         "########....................#### " & \
         "########....................####"
   ExpectDrawing "a packed bitmap", 472, \
         "################################........########............#### " & \
         "#.#.#.#..#.#.#.#####....####....####....####....####....####...."
   CloseStack
end TestHyperCardPictureBitmaps

on TestHyperCardPicturePixelMaps
   local tRects, tOrders
   put Numbers("0,0,1,8,0,0,1,8,0") into tRects
   -- white, red, green, blue, and of 4 bits and more yellow and black
   put Hex("0090") & PixelMap(2, "0,0,1,8", 0, 2, 1) & ColourTable(false) & tRects & Hex("1B1B") into tOrders
   AddPicture 480, Picture(8, 1, tOrders)
   put Hex("0090") & PixelMap(4, "0,0,1,8", 0, 4, 1) & ColourTable(true) & tRects & Hex("0123 4510") into tOrders
   AddPicture 481, Picture(8, 1, tOrders)
   put Hex("0098") & PixelMap(8, "0,0,1,8", 0, 8, 1) & ColourTable(false) & tRects & Hex("07 05 0001 0203 0405 FF01") into tOrders
   AddPicture 482, Picture(8, 1, tOrders)
   put Hex("0090") & PixelMap(2, "0,0,1,8", 0, 1, 1) & ColourTable(false) & tRects & Hex("A500") into tOrders
   AddPicture 483, Picture(8, 1, tOrders)
   -- 16 bits: five each of red, green and blue; packed by twos, and not packed
   put Hex("009A 0000 00FF") & PixelMap(16, "0,0,1,8", 3, 16, 3) & tRects & Hex("0C FD 7C00 01 03E0 001F FF 7FFF") into tOrders
   AddPicture 484, Picture(8, 1, tOrders)
   put Hex("009A 0000 00FF") & PixelMap(16, "0,0,1,8", 1, 16, 3) & tRects & Hex("7C00 03E0 001F 7FE0 7C1F 03FF 0000 7FFF") into tOrders
   AddPicture 485, Picture(8, 1, tOrders)
   -- 32 bits: whole, without the spare byte, and each part in its own run
   put Numbers("0,0,1,4,0,0,1,4,0") into tRects
   put Hex("009A 0000 00FF") & PixelMap(16, "0,0,1,4", 1, 32, 3) & tRects & Hex("00FF0000 0000FF00 000000FF 00FFFF00") into tOrders
   AddPicture 486, Picture(4, 1, tOrders)
   put Hex("009A 0000 00FF") & PixelMap(16, "0,0,1,4", 2, 32, 3) & tRects & Hex("FF0000 00FF00 0000FF FF00FF") into tOrders
   AddPicture 487, Picture(4, 1, tOrders)
   put Hex("009A 0000 00FF") & PixelMap(16, "0,0,1,4", 4, 32, 3) & tRects & Hex("0F 03 FF0000FF 03 00FF00FF FF 00 01 FFFF") into tOrders
   AddPicture 488, Picture(4, 1, tOrders)
   put Hex("009A 0000 00FF") & PixelMap(16, "0,0,1,4", 4, 32, 4) & tRects & Hex("11 FD 80 03 FF0000FF 03 00FF00FF 03 0000FFFF") into tOrders
   AddPicture 489, Picture(4, 1, tOrders)
   -- through a region
   put Hex("009B 0000 00FF") & PixelMap(16, "0,0,1,4", 1, 32, 3) & tRects & Region("0,1,1,3") & Hex("00FF0000 0000FF00 000000FF 00FFFF00") into tOrders
   AddPicture 490, Picture(4, 1, tOrders)
   -- a row of more than 250 bytes has its length in two bytes
   put Hex("0098") & PixelMap(252, "0,0,1,252", 0, 8, 1) & ColourTable(false) & Numbers("0,0,1,252,0,0,1,8,0") & Numbers(4) & Hex("81 01 84 03") into tOrders
   AddPicture 491, Picture(8, 1, tOrders)
   ImportPictures "PixelMaps"
   ExpectDrawing "two bits", 480, ".RGB.RGB"
   ExpectDrawing "four bits", 481, ".RGBY#R."
   ExpectDrawing "eight bits, packed", 482, ".RGBY#.."
   ExpectDrawing "one bit with colours", 483, "R.R..R.R"
   ExpectDrawing "sixteen bits, packed", 484, "RRRRGB.."
   ExpectDrawing "sixteen bits, not packed", 485, "RGBYMC#."
   ExpectDrawing "pixels of 32 bits, not packed", 486, "RGBY"
   ExpectDrawing "pixels of 32 bits without the spare byte", 487, "RGBM"
   ExpectDrawing "pixels of 32 bits by parts", 488, "RGB."
   ExpectDrawing "pixels of 32 bits by parts, four of them", 489, "RGB."
   ExpectDrawing "pixels of 32 bits through a region", 490, ".GB."
   ExpectDrawing "a wide row", 491, "RRRRRBBB"
   CloseStack
end TestHyperCardPicturePixelMaps

on TestHyperCardPicturePatternsWithColours
   -- the black and white pattern of a coloured one is used
   local tOrders, tPattern
   put FourBytes(0) into tPattern
   put PixelMap(8, "0,0,2,8", 0, 8, 1) & ColourTable(false) & Hex("02 F900 02 F901") into tPattern
   put RedOnBlue() into tOrders
   put Order("0013", "1", Hex("F0F0 F0F0 F0F0 F0F0") & tPattern) & Order("0031", "0,0,2,8") after tOrders
   put Order("0012", "0", Hex("0000 0000 0000 0000")) & Order("0032", "0,8,2,16") after tOrders
   put Order("0014", "2", Hex("3333 3333 3333 3333 FFFF 0000 FFFF")) & Order("0034", "0,16,2,24") after tOrders
   AddPicture 500, Picture(24, 2, tOrders)
   -- a pattern too large to be one ends the picture
   AddPicture 501, Picture(8, 2, Order("0031", "0,0,2,4") & Order("0013", "1", Hex("F0F0 F0F0 F0F0 F0F0") & PixelMap(80, "0,0,2,80", 0, 8, 1) & ColourTable(false)) & Order("0031", "0,0,2,8"))
   ImportPictures "Patterns"
   ExpectDrawing "patterns with colours", 500, "RRRRBBBBBBBBBBBBBBRRBBRR RRRRBBBBBBBBBBBBBBRRBBRR"
   ExpectDrawing "a pattern too large", 501, "####.... ####...."
   TestAssertIs "what was not drawn is logged", "PICT id   500 " & quote & quote & ": not drawn: other operations" is in the hcImportStat, true
   CloseStack
end TestHyperCardPicturePatternsWithColours

on TestHyperCardPictureOrdersReadPast
   -- each order is followed by a dot, which is in its place only when the
   -- whole order was read past
   local tOrders, tOrder, tLeft, tSize
   put 0 into tLeft
   repeat for each item tOrder in "0000,001C,001E,0017,003D,004D,005D,007D,008D,00B0,8000," \
         & "0003 0001,0005 0001,000D 000C,0015 8000,0016 0000,0004 0100,0006 00000001,0010 0001000100020002," \
         & "001D FFFF0000FFFF,001F FFFF0000FFFF,0035 0000000000010001,0045 0000000000010001,0055 0000000000010001," \
         & "0065 000000000001000100000001,006D 00000001,0100 0000,0200 00000000,0011 02FF,00A0 0001," \
         & "0024 0002 AAAA,002F 0002 AAAA,0075 0002 AAAA,0085 0002 AAAA,0092 0002 AAAA,009C 0002 AAAA,00A2 0002 AAAA," \
         & "002C 0002 AAAA,002D 0002 AAAA,002E 0002 AAAA,00A1 0001 0002 AAAA,00D0 00000002 AAAA,8100 00000002 AAAA"
      put Hex(tOrder) after tOrders
      put Order("0031", "0," & tLeft & ",1," & tLeft + 1) after tOrders
      add 2 to tLeft
   end repeat
   put tLeft into tSize
   AddPicture 510, Picture(tSize, 1, tOrders)
   -- texts and a QuickTime image are not drawn, and that is logged
   put Hex("0028 0004 0004 03") & "abc" & Order("0031", "0,0,1,1") into tOrders
   put Hex("0029 04 02") & "ab" & Order("0031", "0,2,1,3") & Hex("002A 04 02") & "ab" & Order("0031", "0,4,1,5") after tOrders
   put Hex("002B 04 04 03") & "abc" & Order("0031", "0,6,1,7") after tOrders
   AddPicture 511, Picture(8, 1, tOrders)
   AddPicture 512, Picture(4, 1, Hex("8200 00000002 AAAA") & Order("0031", "0,0,1,1") & Hex("8201 00000002 AAAA") & Order("0031", "0,2,1,3"))
   ImportPictures "Orders"
   ExpectDrawing "orders read past", 510, "#.#.#.#.#.#.#.#.#.#.#.#.#.#.#.#.#.#.#.#.#.#.#.#.#.#.#.#.#.#.#.#.#.#.#.#.#.#.#.#.#.#.#."
   ExpectDrawing "texts read past", 511, "#.#.#.#."
   ExpectDrawing "QuickTime images read past", 512, "#.#."
   TestAssertIs "orders with nothing to draw are not logged", "PICT id   510" is in the hcImportStat, false
   TestAssertIs "the texts are logged", "PICT id   511 " & quote & quote & ": not drawn: text" is in the hcImportStat, true
   TestAssertIs "the QuickTime image is logged", "PICT id   512 " & quote & quote & ": not drawn: QuickTime image" is in the hcImportStat, true
   CloseStack
end TestHyperCardPictureOrdersReadPast

on TestHyperCardPicturePlaces
   local tOrders, tFrame
   -- the origin moved, and a frame that does not start at 0
   put Order("000C", "4,2") & Order("0031", "2,4,4,8") into tOrders
   AddPicture 520, Picture(8, 4, tOrders)
   put Numbers("0,10,20,14,28") & Hex("0011 02FF") & Order("0031", "10,20,12,24") & Hex("00FF") into tOrders
   AddPicture 521, tOrders
   -- a picture of 144 dots an inch: what it draws is twice its size
   put Numbers("0,0,0,4,8") & Hex("0011 02FF 0C00 FFFE 0000 0090 0000 0090 0000") & Numbers("0,0,8,16") & FourBytes(0) into tFrame
   AddPicture 522, tFrame & Order("0031", "0,0,4,8") & Order("0020", "6,0,6,14") & Hex("00FF")
   -- a clip keeps what is outside it as it was
   AddPicture 523, Picture(8, 4, Order("0001", "", Region("1,2,3,20")) & Order("0031", "0,0,4,8") & Order("0061", "0,0,4,8,0,360"))
   ImportPictures "Places"
   ExpectDrawing "a moved origin", 520, "####.... ####.... ........ ........"
   ExpectDrawing "a frame that starts elsewhere", 521, "####.... ####.... ........ ........"
   ExpectDrawing "twice as fine", 522, "####.... ####.... ........ ########"
   ExpectDrawing "through a clip", 523, "........ ..###### ..###### ........"
   CloseStack
end TestHyperCardPicturePlaces

on TestHyperCardPictureVersion1
   -- its orders are one byte each, and need not start at an even byte
   local tOrders
   put Hex("A00001") & Hex("31") & Numbers("0,0,2,2") & Hex("0402") & Hex("39") & Hex("20") & Numbers("3,0,3,7") after tOrders
   put Hex("1101") & Hex("90") & Numbers("2,0,0,1,16,0,0,1,4,0,4,1,8,0") & Hex("A000") & Hex("23 00 FD") after tOrders
   AddPicture 530, OldPicture(8, 4, tOrders)
   -- an order that version 1 does not have ends the picture
   AddPicture 531, OldPicture(8, 4, Hex("31") & Numbers("0,0,2,2") & Hex("17") & Hex("31") & Numbers("0,0,4,8"))
   ImportPictures "Version1"
   ExpectDrawing "a picture of version 1", 530, "##..#.## ##.....# .......# ########"
   ExpectDrawing "an order it does not have", 531, "##...... ##...... ........ ........"
   TestAssertIs "the order is logged", "PICT id   531 " & quote & quote & ": not drawn: other operations" is in the hcImportStat, true
   CloseStack
end TestHyperCardPictureVersion1

-- A pixel map 64 pixels wide whose row has two bytes, in hexadecimal
private function ShortRow pPacking, pBits
   local tOrder
   put Hex("0090") & PixelMap(2, "0,0,1,64", pPacking, pBits, 1) & ColourTable(false) into tOrder
   if pBits > 8 then
      put Hex("009A 0000 00FF") & PixelMap(2, "0,0,1,64", pPacking, pBits, 3) into tOrder
   end if
   get binaryDecode("H*", tOrder & Numbers("0,0,1,64,0,1,1,4,0") & Hex("0102 0304"), tOrder)
   return tOrder
end ShortRow

on TestHyperCardPictureDamaged
   -- what was drawn before the damage is kept
   local tDot, tId, tOrders, tPicture, tGood, tBad
   put Order("0031", "0,0,1,1") into tDot
   put 540 into tId
   repeat for each item tOrders in "0031 0000 0000,0081 7000 0000 0000 0001 0001,0071 0008,0071 7000 0000 0000 0001 0001," \
         & "0090 0002 0000 0000 0001 0010 0000 0000 0001 0004," \
         & "0090 0002 0000 0000 0000 0010 0000 0000 0001 0004 0000 0000 0001 0004 0000," \
         & "0090 0001 0000 0000 0001 0010 0000 0000 0001 0004 0000 0001 0001 0004 0000," \
         & "0098 0008 0000 0000 0001 0040 0000 0000 0001 0004 0000 0001 0001 0004 0000 7F," \
         & "009A 000000FF 8002 0000 0000 0001 0001 0000 0000 00000000 00480000 00480000 0000 0007 0001 0007 00000000 00000000 00000000," \
         & ShortRow(0, 8) & comma & ShortRow(1, 8) & comma & ShortRow(2, 8) & comma & ShortRow(2, 16) & comma & ShortRow(1, 32)
      AddPicture tId, Numbers("0,0,0,2,4") & Hex("0011 02FF") & tDot & Hex(tOrders)
      put tId & comma after tGood
      add 1 to tId
   end repeat
   -- no picture at all: no frame, a frame with nothing in it, one too wide,
   -- no version, and nothing drawn before the damage: a bitmap, and then each
   -- kind of shape and line, that the data ends in the middle of
   repeat for each item tPicture in "0000 0000,0000 0000 0000 0000 0004 0011 02FF 00FF,0000 0000 0000 0004 2001 0011 02FF 00FF," \
         & "0000 0000 0000 0004 0004 0012 02FF 00FF,0000 0000 0000 0004 0004 0011 02FF 0090 0002," \
         & "0000 0000 0000 0004 0004 0011 02FF 0031 0000 0000,0000 0000 0000 0004 0004 0011 02FF 0041 0000 0000 0002," \
         & "0000 0000 0000 0004 0004 0011 02FF 0051 0000,0000 0000 0000 0004 0004 0011 02FF 0061 0000 0000 0004 0004 0000," \
         & "0000 0000 0000 0004 0004 0011 02FF 0071 000E 0000 0000 0004 0004 0000,0000 0000 0000 0004 0004 0011 02FF 0081 000A 0000 0000," \
         & "0000 0000 0000 0004 0004 0011 02FF 0020 0000 0000,0000 0000 0000 0004 0004 0011 02FF 0021 0000," \
         & "0000 0000 0000 0004 0004 0011 02FF 0022 0000 0000 03,0000 0000 0000 0004 0004 0011 02FF 0023 03"
      AddPicture tId, Hex(tPicture)
      put tId & comma after tBad
      add 1 to tId
   end repeat
   ImportPictures "Damaged"
   repeat for each item tId in tGood
      ExpectDrawing "damaged picture" && tId, tId, "#... ...."
      TestAssertIs "picture" && tId && "is logged", "PICT id   " & tId & " " & quote & quote & ": not drawn: other operations" is in the hcImportStat, true
   end repeat
   repeat for each item tId in tBad
      ExpectDrawing "no picture" && tId, tId, "no picture"
      TestAssertIs "no picture" && tId && "is logged", "Not converting PICT id   " & tId is in the hcImportStat, true
   end repeat
   CloseStack
end TestHyperCardPictureDamaged
