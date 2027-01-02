script "CoreEngineExtensionsCanvasDrawing"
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
What the canvas library, com.livecode.canvas, draws. _canvas_drawing.lcb draws what a list of
steps says on a canvas of its own, without a window, and these tests look at its pixels: eight
hexadecimal digits for each, the alpha and then the red, the green and the blue.
*/

constant kRed = "ffff0000"
constant kGreen = "ff00ff00"
constant kBlue = "ff0000ff"
constant kWhite = "ffffffff"
constant kBlack = "ff000000"
constant kNone = "00000000"

local sPixels, sWidth, sHeight

on TestSetup
   TestSkipIfNot "lcb"
   TestLoadAuxiliaryExtension "_canvas_drawing", TestGetInputFilesFolder()
end TestSetup

-- The parameters as a list for the module, in which a number is a number and not its text
private function ListOf
   local tList, tIndex
   repeat with tIndex = 1 to the paramCount
      put ValueOf(param(tIndex)) into tList[tIndex]
   end repeat
   return tList
end ListOf

private function ValueOf pValue
   if pValue is an array or pValue is empty then
      return pValue
   end if
   if pValue is a number then
      return pValue + 0
   end if
   if pValue is a boolean then
      return not not pValue
   end if
   return pValue
end ValueOf

private function PixelsOf
   local tPixels, tIndex
   repeat with tIndex = 1 to the paramCount
      put binaryEncode("H8", param(tIndex)) after tPixels
   end repeat
   return tPixels
end PixelsOf

-- Draw the steps on a canvas of 20 by 10
private command Draw
   local tSteps, tIndex
   repeat with tIndex = 1 to the paramCount
      put param(tIndex) into tSteps[tIndex]
   end repeat
   put 20 into sWidth
   put 10 into sHeight
   put CanvasDrawing(ListOf(sWidth, sHeight), tSteps) into sPixels
end Draw

-- The pixel in a column and a row, both from 0
private function PixelAt pX, pY
   local tHex, tAt
   put (pY * sWidth + pX) * 4 into tAt
   get binaryDecode("H8", byte tAt + 1 to tAt + 4 of sPixels, tHex)
   return tHex
end PixelAt

private command CheckPixel pWhat, pX, pY, pExpected
   TestAssertIs pWhat, PixelAt(pX, pY), pExpected
end CheckPixel

-- A pixel whose parts are as near as a mixed color can be: how that is rounded depends on the
-- processor
private command CheckNear pWhat, pX, pY, pExpected
   local tPixel, tNear, tPart
   put PixelAt(pX, pY) into tPixel
   put true into tNear
   repeat with tPart = 0 to 3
      if abs(PartOf(tPixel, tPart) - PartOf(pExpected, tPart)) > 8 then
         put false into tNear
      end if
   end repeat
   TestAssert pWhat, tNear
   if not tNear then
      TestDiagnostic "expected near:" && pExpected
      TestDiagnostic "          got:" && tPixel
   end if
end CheckNear

private function PartOf pPixel, pPart
   return baseConvert(char pPart * 2 + 1 to pPart * 2 + 2 of pPixel, 16, 10)
end PartOf

-- The left, top, right and bottom of what is drawn
private function DrawnRect
   local tX, tY, tLeft, tTop, tRight, tBottom, tNoRow
   repeat sWidth * 4 times
      put numToByte(0) after tNoRow
   end repeat
   put sWidth into tLeft
   put sHeight into tTop
   put 0 into tRight
   put 0 into tBottom
   repeat with tY = 0 to sHeight - 1
      if byte tY * sWidth * 4 + 1 to (tY + 1) * sWidth * 4 of sPixels is tNoRow then
         next repeat
      end if
      repeat with tX = 0 to sWidth - 1
         if PixelAt(tX, tY) is not kNone then
            put min(tLeft, tX) into tLeft
            put min(tTop, tY) into tTop
            put max(tRight, tX + 1) into tRight
            put max(tBottom, tY + 1) into tBottom
         end if
      end repeat
   end repeat
   return tLeft, tTop, tRight, tBottom
end DrawnRect

private function ColorStep pRed, pGreen, pBlue, pAlpha
   if pAlpha is empty then
      put 1 into pAlpha
   end if
   return ListOf("color", ListOf(pRed, pGreen, pBlue, pAlpha))
end ColorStep

private function FillStep pLeft, pTop, pRight, pBottom
   return ListOf("fill", ListOf(pLeft, pTop, pRight, pBottom))
end FillStep

on TestCanvasFill
   Draw ColorStep(1,0,0), FillStep(5,2,15,8)
   CheckPixel "a rectangle is filled", 10, 5, kRed
   CheckPixel "and nothing beside it", 2, 5, kNone
   TestAssertIs "the rectangle has its edges", DrawnRect(), "5,2,15,8"
   Draw ColorStep(1,0,0,0.5), FillStep(0,0,20,10)
   CheckPixel "a color that lets half through", 10, 5, "7f7f0000"
   Draw ColorStep(1,0,0), ListOf("fill path", "M0,0 L20,0 L0,10 Z")
   CheckPixel "a path is filled", 3, 3, kRed
   CheckPixel "and not what is outside it", 17, 8, kNone
   Draw ColorStep(0,0,1), ListOf("add path", "M0,0 L10,0 L10,10 L0,10 Z"), ListOf("fill added")
   CheckPixel "a path that is added is filled", 5, 5, kBlue
   CheckPixel "and not the rest", 15, 5, kNone
end TestCanvasFill

on TestCanvasFillRule
   local tStar
   -- a square in a square, both the same way round
   put "M0,0 L20,0 L20,10 L0,10 Z M5,3 L15,3 L15,7 L5,7 Z" into tStar
   Draw ColorStep(1,0,0), ListOf("fill path", tStar)
   CheckPixel "the inside is filled by the rule non-zero", 10, 5, kRed
   Draw ColorStep(1,0,0), ListOf("fill rule", "even odd"), ListOf("fill path", tStar)
   CheckPixel "the inside is not filled by the rule even odd", 10, 5, kNone
   CheckPixel "and the outside is", 2, 5, kRed
end TestCanvasFillRule

on TestCanvasDrawnPath
   Draw ColorStep(1,0,0), ListOf("move", ListOf(0,0)), ListOf("line", ListOf(20,0)), ListOf("line", ListOf(0,10)), ListOf("close"), ListOf("fill added")
   CheckPixel "lines make a shape", 3, 3, kRed
   CheckPixel "with an outside", 17, 8, kNone
   Draw ColorStep(1,0,0), ListOf("move", ListOf(0,0)), ListOf("curve", ListOf(10,20), ListOf(20,0)), ListOf("fill added")
   CheckPixel "a curve through a point makes a shape", 10, 5, kRed
   CheckPixel "with an outside", 2, 8, kNone
   Draw ColorStep(1,0,0), ListOf("move", ListOf(0,0)), ListOf("cubic", ListOf(0,13), ListOf(20,13), ListOf(20,0)), ListOf("fill added")
   CheckPixel "a curve through two points makes a shape", 10, 5, kRed
   CheckPixel "with an outside", 0, 9, kNone
end TestCanvasDrawnPath

on TestCanvasStroke
   Draw ColorStep(1,0,0), ListOf("stroke width", 4), ListOf("stroke path", "M0,5 L20,5")
   CheckPixel "a line is drawn", 10, 5, kRed
   TestAssertIs "a line has its width", DrawnRect(), "0,3,20,7"
   Draw ColorStep(1,0,0), ListOf("stroke width", 4), ListOf("add path", "M0,5 L20,5"), ListOf("stroke added")
   TestAssertIs "a path that is added is drawn", DrawnRect(), "0,3,20,7"
   Draw ColorStep(1,0,0), ListOf("stroke width", 4), ListOf("cap style", "butt"), ListOf("stroke path", "M6,5 L14,5")
   TestAssertIs "a line ends at its end", DrawnRect(), "6,3,14,7"
   Draw ColorStep(1,0,0), ListOf("stroke width", 4), ListOf("cap style", "square"), ListOf("stroke path", "M6,5 L14,5")
   TestAssertIs "a line with a square cap goes on by half its width", DrawnRect(), "4,3,16,7"
   Draw ColorStep(1,0,0), ListOf("stroke width", 4), ListOf("dashes", ListOf(5,5)), ListOf("stroke path", "M0,5 L20,5")
   CheckPixel "a dash is drawn", 2, 5, kRed
   CheckPixel "and not the space after it", 7, 5, kNone
   CheckPixel "and the next dash", 12, 5, kRed
   Draw ColorStep(1,0,0), ListOf("stroke width", 4), ListOf("dashes", ListOf(5,5)), ListOf("dash phase", 5), ListOf("stroke path", "M0,5 L20,5")
   CheckPixel "the phase moves the dashes", 2, 5, kNone
   CheckPixel "all of them", 7, 5, kRed
   Draw ColorStep(1,0,0), ListOf("stroke width", 4), ListOf("join style", "miter"), ListOf("miter limit", 10), ListOf("stroke path", "M4,10 L4,4 L20,4")
   CheckPixel "a corner that is pointed", 2, 2, kRed
   Draw ColorStep(1,0,0), ListOf("stroke width", 4), ListOf("join style", "bevel"), ListOf("antialias", false), ListOf("stroke path", "M4,10 L4,4 L20,4")
   CheckPixel "a corner that is cut off", 2, 2, kNone
end TestCanvasStroke

on TestCanvasClip
   Draw ColorStep(1,0,0), ListOf("clip", ListOf(5,2,15,8)), FillStep(0,0,20,10)
   TestAssertIs "nothing is drawn outside the clip", DrawnRect(), "5,2,15,8"
   Draw ColorStep(1,0,0), ListOf("antialias", false), ListOf("clip path", "M0,0 L20,0 L0,10 Z"), FillStep(0,0,20,10)
   CheckPixel "what is inside the path is drawn", 3, 3, kRed
   CheckPixel "and not what is outside", 17, 8, kNone
   Draw ColorStep(1,0,0), ListOf("save"), ListOf("clip", ListOf(5,2,15,8)), ListOf("restore"), FillStep(0,0,20,10)
   TestAssertIs "the clip ends with the state", DrawnRect(), "0,0,20,10"
   TestAssertIs "the clip of a canvas is all of it", ItemsOf(CanvasState(ListOf(), "clipping bounds")), "0,0,30,20"
   TestAssertIs "the clip of a canvas can be asked", ItemsOf(CanvasState(ListOf(ListOf("clip", ListOf(5,2,15,8))), "clipping bounds")), "5,2,15,8"
end TestCanvasClip

private function ItemsOf pList
   local tItems, tIndex
   if pList is not an array then
      return pList
   end if
   repeat with tIndex = 1 to the number of elements of pList
      if tIndex > 1 then
         put comma after tItems
      end if
      put ItemsOf(pList[tIndex]) after tItems
   end repeat
   return tItems
end ItemsOf

on TestCanvasTransformed
   Draw ListOf("translate", ListOf(5,2)), ColorStep(1,0,0), FillStep(0,0,5,5)
   TestAssertIs "a canvas that is moved", DrawnRect(), "5,2,10,7"
   Draw ListOf("scale", ListOf(2,3)), ColorStep(1,0,0), FillStep(1,1,3,2)
   TestAssertIs "a canvas that is scaled", DrawnRect(), "2,3,6,6"
   Draw ListOf("translate", ListOf(10,0)), ListOf("rotate", 90), ColorStep(1,0,0), FillStep(1,2,4,7)
   TestAssertIs "a canvas that is turned", DrawnRect(), "3,1,8,4"
   Draw ListOf("transform", ListOf(0,1,1,0,0,0)), ColorStep(1,0,0), FillStep(1,2,4,7)
   TestAssertIs "a canvas whose x and y change places", DrawnRect(), "2,1,7,4"
end TestCanvasTransformed

on TestCanvasPatterns
   local tPixels, tIdentity
   put PixelsOf(kRed, kGreen, kBlue, kWhite) into tPixels
   put ListOf(1,0,0,1,0,0) into tIdentity
   Draw ListOf("quality", "none"), ListOf("pattern", ListOf(2,2), tPixels, tIdentity), FillStep(0,0,20,10)
   CheckPixel "a pattern begins with its image", 0, 0, kRed
   CheckPixel "and its second pixel", 1, 0, kGreen
   CheckPixel "and its second row", 0, 1, kBlue
   CheckPixel "and repeats", 18, 8, kRed
   CheckPixel "to the end", 19, 9, kWhite
   Draw ListOf("quality", "none"), ListOf("pattern", ListOf(2,2), tPixels, ListOf(1,0,0,1,1,1)), FillStep(0,0,20,10)
   CheckPixel "a pattern that is moved", 1, 1, kRed
   Draw ListOf("pattern", ListOf(2,2), tPixels, ListOf(2,0,0,2,0,0)), ListOf("quality", "none"), FillStep(0,0,20,10)
   CheckPixel "a pattern that is scaled has larger pixels", 1, 1, kRed
   CheckPixel "and the next ones after them", 2, 1, kGreen
   Draw ListOf("quality", "none"), ListOf("pattern", ListOf(2,2), tPixels, tIdentity), ListOf("translate", ListOf(1,0)), FillStep(0,0,10,10)
   CheckPixel "a pattern moves with the canvas", 1, 0, kRed
end TestCanvasPatterns

on TestCanvasImages
   local tPixels
   put PixelsOf(kRed, kGreen, kBlue, kWhite) into tPixels
   Draw ListOf("quality", "none"), ListOf("draw", ListOf(2,2), tPixels, ListOf(0,0,20,10))
   CheckPixel "an image is drawn into a rectangle", 2, 2, kRed
   CheckPixel "its second pixel", 17, 2, kGreen
   CheckPixel "its second row", 2, 7, kBlue
   CheckPixel "its last pixel", 17, 7, kWhite
   Draw ListOf("quality", "none"), ListOf("draw part", ListOf(2,2), tPixels, ListOf(0,0,20,10), ListOf(1,0,2,1))
   CheckPixel "a part of an image is drawn into a rectangle", 2, 2, kGreen
   CheckPixel "and nothing else of it", 17, 7, kGreen
   Draw ListOf("quality", "low"), ListOf("draw", ListOf(2,2), tPixels, ListOf(0,0,20,10))
   CheckPixel "an image that is made larger has its first pixel in a corner", 0, 0, kRed
   CheckPixel "and its last in the other", 19, 9, kWhite
   Draw ListOf("quality", "high"), ListOf("draw", ListOf(2,2), tPixels, ListOf(0,0,20,10))
   CheckPixel "the same with the best quality", 0, 0, kRed
   Draw ListOf("opacity", 0), ListOf("draw", ListOf(2,2), tPixels, ListOf(0,0,20,10))
   CheckPixel "nothing is seen of an image without opacity", 2, 2, kNone
end TestCanvasImages

-- From red to blue: how far a color is on the way
private function ColorOnTheWay pShare
   put max(0, min(1, pShare)) into pShare
   return "ff" & format("%02x", round(255 * (1 - pShare))) & "00" & format("%02x", round(255 * pShare))
end ColorOnTheWay

private function RedToBlue
   return ListOf(ListOf(1,0,0), ListOf(0,0,1))
end RedToBlue

on TestCanvasLinearGradient
   Draw ListOf("gradient", "linear", ListOf(0,0), ListOf(20,0), ListOf(0,20), RedToBlue()), FillStep(0,0,20,10)
   CheckNear "a linear gradient begins with its first color", 0, 5, ColorOnTheWay(0.025)
   CheckNear "it has both halfway", 10, 5, ColorOnTheWay(0.525)
   CheckNear "it ends with its last color", 19, 5, ColorOnTheWay(0.975)
   Draw ListOf("gradient", "linear", ListOf(5,0), ListOf(15,0), ListOf(5,10), RedToBlue()), FillStep(0,0,20,10)
   CheckPixel "before it is its first color", 0, 5, kRed
   CheckPixel "after it is its last color", 19, 5, kBlue
   Draw ListOf("gradient", "linear", ListOf(0,0), ListOf(20,0), ListOf(0,20), RedToBlue(), 2, false, false), FillStep(0,0,20,10)
   CheckNear "a gradient that repeats ends halfway", 9, 5, ColorOnTheWay(0.95)
   CheckNear "and begins again", 10, 5, ColorOnTheWay(0.05)
   Draw ListOf("gradient", "linear", ListOf(0,0), ListOf(20,0), ListOf(0,20), RedToBlue(), 2, false, true), FillStep(0,0,20,10)
   CheckNear "a gradient that is mirrored turns back", 10, 5, ColorOnTheWay(0.95)
   CheckNear "to its beginning", 19, 5, ColorOnTheWay(0.05)
   Draw ListOf("gradient", "linear", ListOf(5,0), ListOf(10,0), ListOf(5,5), RedToBlue(), 1, true, false), FillStep(0,0,20,10)
   CheckNear "a gradient that wraps goes on before its start", 0, 5, ColorOnTheWay(0.1)
   CheckNear "and after its end", 10, 5, ColorOnTheWay(0.1)
end TestCanvasLinearGradient

-- How far along a gradient of a type a place is, from its start and in parts of its length
private function ShareOfWay pType, pX, pY
   local tAngle
   put atan2(pY, pX) / (2 * pi) into tAngle
   if tAngle < 0 then
      add 1 to tAngle
   end if
   switch pType
      case "radial"
         return sqrt(pX * pX + pY * pY)
      case "conical"
         return tAngle
      case "diamond"
         return max(abs(pX), abs(pY))
      case "xy"
         return abs(pX * pY)
      case "sqrtxy"
         return sqrt(abs(pX * pY))
      case "spiral"
         -- as far as the distance says, less what the angle does
         put sqrt(pX * pX + pY * pY) - tAngle into tAngle
         if tAngle < 0 then
            add 1 to tAngle
         end if
         return tAngle
   end switch
end ShareOfWay

-- Each type around a start in the middle, over half the width of the canvas
on TestCanvasRoundGradients
   local tType, tPlace, tShare, tX, tY
   repeat for each item tType in "radial,conical,diamond,spiral,xy,sqrtxy"
      Draw ListOf("gradient", tType, ListOf(10,5), ListOf(20,5), ListOf(10,15), RedToBlue()), FillStep(0,0,20,10)
      repeat for each word tPlace in "0,5 4,5 15,5 19,5 10,0 10,9 3,2"
         put item 1 of tPlace into tX
         put item 2 of tPlace into tY
         put ShareOfWay(tType, (tX + 0.5 - 10) / 10, (tY + 0.5 - 5) / 10) into tShare
         CheckNear "a" && tType && "gradient at" && tPlace, tX, tY, ColorOnTheWay(tShare)
      end repeat
      Draw ListOf("gradient", tType, ListOf(10,5), ListOf(20,5), ListOf(10,15), RedToBlue(), 3, true, true), FillStep(0,0,20,10)
      repeat for each word tPlace in "0,5 4,5 15,5 10,9 3,2"
         put item 1 of tPlace into tX
         put item 2 of tPlace into tY
         put 3 * ShareOfWay(tType, (tX + 0.5 - 10) / 10, (tY + 0.5 - 5) / 10) into tShare
         if trunc(tShare) mod 2 is 1 then
            put 1 - (tShare - trunc(tShare)) into tShare
         else
            subtract trunc(tShare) from tShare
         end if
         CheckNear "a" && tType && "gradient three times, to and fro, at" && tPlace, tX, tY, ColorOnTheWay(tShare)
      end repeat
   end repeat
end TestCanvasRoundGradients

on TestCanvasState
   TestAssertIs "the opacity", CanvasState(ListOf(ListOf("opacity", 0.25)), "opacity"), 0.25
   TestAssertIs "the antialias", CanvasState(ListOf(ListOf("antialias", false)), "antialias"), false
   TestAssertIs "the stippled", CanvasState(ListOf(ListOf("stippled", true)), "stippled"), true
   TestAssertIs "the stroke width", CanvasState(ListOf(ListOf("stroke width", 2.5)), "stroke width"), 2.5
   TestAssertIs "the miter limit", CanvasState(ListOf(ListOf("miter limit", 4)), "miter limit"), 4
   TestAssertIs "the dashes", ItemsOf(CanvasState(ListOf(ListOf("dashes", ListOf(1,2,3))), "dashes")), "1,2,3"
   TestAssertIs "the dash phase", CanvasState(ListOf(ListOf("dash phase", 3)), "dash phase"), 3
   TestAssertIs "the font", ItemsOf(CanvasState(ListOf(ListOf("font", "Courier", 20)), "font")), "Courier,20"
   TestAssertIs "the paint", ItemsOf(CanvasState(ListOf(ColorStep(0,1,0)), "color")), "0,1,0"
   TestAssertIs "the size", ItemsOf(CanvasState(ListOf(), "size")), "30,20"
   local tQuality, tMode
   repeat for each item tQuality in "none,low,medium,high"
      TestAssertIs "the image resize quality" && tQuality, CanvasState(ListOf(ListOf("quality", tQuality)), "quality"), tQuality
   end repeat
   repeat for each item tMode in "clear,copy,source over,source in,source out,source atop,destination over,destination in,destination out,destination atop,xor,plus darker,plus lighter,multiply,screen,overlay,darken,lighten,color dodge,color burn,soft light,hard light,difference,exclusion,hue,saturation,color,luminosity"
      TestAssertIs "the blend mode" && tMode, CanvasState(ListOf(ListOf("blend mode", tMode)), "blend mode"), tMode
   end repeat
   -- a state that is restored gives back what was set before it
   TestAssertIs "the opacity of a state that is restored", \
         CanvasState(ListOf(ListOf("opacity", 0.5), ListOf("save"), ListOf("opacity", 0.25), ListOf("restore")), "opacity"), 0.5
   local tDeep, tIndex
   put ListOf("opacity", 0.75) into tDeep[1]
   repeat with tIndex = 2 to 20
      put ListOf("save") into tDeep[tIndex]
   end repeat
   TestAssertIs "twenty states, one in another", CanvasState(tDeep, "opacity"), 0.75
end TestCanvasState

-- A red square is drawn over half a blue one: the color where only the blue one is, that where
-- both are, and that where only the red one is
on TestCanvasBlendModes
   local tLine, tMode
   repeat for each line tLine in "clear,00000000,00000000,00000000" & return & \
         "copy,ff0000ff,ffff0000,ffff0000" & return & "source over,ff0000ff,ffff0000,ffff0000" & return & \
         "source in,00000000,ffff0000,00000000" & return & "source out,00000000,00000000,ffff0000" & return & \
         "source atop,ff0000ff,ffff0000,00000000" & return & "destination over,ff0000ff,ff0000ff,ffff0000" & return & \
         "destination in,00000000,ff0000ff,00000000" & return & "destination out,ff0000ff,00000000,00000000" & return & \
         "destination atop,00000000,ff0000ff,ffff0000" & return & "xor,ff0000ff,00000000,ffff0000" & return & \
         "plus lighter,ff0000ff,ffff00ff,ffff0000" & return & "multiply,ff0000ff,ff000000,ffff0000" & return & \
         "screen,ff0000ff,ffff00ff,ffff0000" & return & "overlay,ff0000ff,ff0000ff,ffff0000" & return & \
         "darken,ff0000ff,ff000000,ffff0000" & return & "lighten,ff0000ff,ffff00ff,ffff0000" & return & \
         "color dodge,ff0000ff,ff0000ff,ffff0000" & return & "color burn,ff0000ff,ff0000ff,ffff0000" & return & \
         "soft light,ff0000ff,ff0000ff,ffff0000" & return & "hard light,ff0000ff,ffff0000,ffff0000" & return & \
         "difference,ff0000ff,ffff00ff,ffff0000" & return & "exclusion,ff0000ff,ffff00ff,ffff0000" & return & \
         "hue,ff0000ff,ff5d0000,ffff0000" & return & "saturation,ff0000ff,ff0000ff,ffff0000" & return & \
         "color,ff0000ff,ff5d0000,ffff0000" & return & "luminosity,ff0000ff,ff3737ff,ffff0000"
      put item 1 of tLine into tMode
      Draw ColorStep(0,0,1), FillStep(0,0,10,10), ListOf("blend mode", tMode), ColorStep(1,0,0), FillStep(5,0,15,10)
      CheckNear tMode & ", where nothing is drawn", 2, 5, item 2 of tLine
      CheckNear tMode & ", where red is drawn on blue", 7, 5, item 3 of tLine
      CheckNear tMode & ", where red is drawn on nothing", 12, 5, item 4 of tLine
      CheckPixel tMode & ", where nothing is", 17, 5, kNone
   end repeat
   -- Burn keeps what is full below it, and dodge fills what is full above it
   Draw ColorStep(0.75,0.75,0.75), FillStep(0,0,10,10), ListOf("blend mode", "color burn"), ColorStep(0.5,0.5,0.5), FillStep(5,0,15,10)
   CheckNear "color burn, where a grey is drawn on a lighter one", 7, 5, "ff808080"
   Draw ColorStep(1,1,0), FillStep(0,0,10,10), ListOf("blend mode", "color burn"), ColorStep(1,0,0), FillStep(5,0,15,10)
   CheckNear "color burn, where red is drawn on yellow", 7, 5, "ffffff00"
   Draw ColorStep(1,1,1), FillStep(0,0,10,10), ListOf("blend mode", "color burn"), ColorStep(0.25,0,1), FillStep(5,0,15,10)
   CheckNear "color burn, where a color is drawn on white", 7, 5, "ffffffff"
   Draw ColorStep(0.5,0.25,0), FillStep(0,0,10,10), ListOf("blend mode", "color dodge"), ColorStep(1,0,1), FillStep(5,0,15,10)
   CheckNear "color dodge, where magenta is drawn on brown", 7, 5, "ffff4000"
end TestCanvasBlendModes

on TestCanvasLayer
   -- two squares that cover each other in part, in a layer that lets half through
   Draw ListOf("opacity", 0.5), ListOf("begin layer"), ListOf("opacity", 1), ColorStep(1,0,0), FillStep(0,0,10,10), FillStep(5,0,15,10), ListOf("end layer")
   CheckNear "a layer lets through what its canvas did when it began", 2, 5, "7f7f0000"
   CheckNear "and no less where two things are in it", 7, 5, "7f7f0000"
   CheckPixel "and nothing where nothing is", 17, 5, kNone
end TestCanvasLayer

private function BlueEffect pType, pDistance
   local tProperties
   put ListOf(0,0,1) into tProperties["color"]
   if pType is not "color overlay" then
      put 2 + 0 into tProperties["size"]
   end if
   if pDistance is not empty then
      put pDistance + 0 into tProperties["distance"]
      -- to the right
      put 0 + 0 into tProperties["angle"]
   end if
   return tProperties
end BlueEffect

-- That a pixel has blue and nothing else, and how much at the least
private command CheckBlue pWhat, pX, pY, pLeast
   local tPixel
   put PixelAt(pX, pY) into tPixel
   TestAssert pWhat, PartOf(tPixel, 1) is 0 and PartOf(tPixel, 2) is 0 and PartOf(tPixel, 3) >= pLeast
   if PartOf(tPixel, 1) is not 0 or PartOf(tPixel, 2) is not 0 or PartOf(tPixel, 3) < pLeast then
      TestDiagnostic "got:" && tPixel
   end if
end CheckBlue

-- A red rectangle from 5,2 to 15,8 in a layer with a blue effect
on TestCanvasEffects
   Draw ListOf("begin effect", "color overlay", BlueEffect("color overlay")), ColorStep(1,0,0), FillStep(5,2,15,8), ListOf("end layer")
   CheckPixel "a color overlay colors what is in the layer", 10, 5, kBlue
   TestAssertIs "and nothing else", DrawnRect(), "5,2,15,8"

   Draw ListOf("begin effect", "outer shadow", BlueEffect("outer shadow", 3)), ColorStep(1,0,0), FillStep(5,2,15,8), ListOf("end layer")
   CheckPixel "what has an outer shadow is drawn", 10, 5, kRed
   CheckBlue "with a shadow beside it", 16, 5, 128
   CheckPixel "and none on the other side", 2, 5, kNone

   Draw ListOf("begin effect", "inner shadow", BlueEffect("inner shadow", 3)), ColorStep(1,0,0), FillStep(5,2,15,8), ListOf("end layer")
   CheckNear "what has an inner shadow is drawn", 11, 5, kRed
   CheckPixel "with a shadow at its edge", 5, 5, kBlue
   CheckNear "and none at the other", 14, 5, kRed
   TestAssertIs "and none outside", DrawnRect(), "5,2,15,8"

   Draw ListOf("begin effect", "outer glow", BlueEffect("outer glow")), ColorStep(1,0,0), FillStep(5,2,15,8), ListOf("end layer")
   CheckPixel "what has an outer glow is drawn", 10, 5, kRed
   CheckBlue "and glows to the left", 4, 5, 64
   CheckBlue "and to the right", 15, 5, 64

   Draw ListOf("begin effect", "inner glow", BlueEffect("inner glow")), ColorStep(1,0,0), FillStep(5,2,15,8), ListOf("end layer")
   CheckNear "what has an inner glow is drawn", 10, 5, kRed
   TestAssert "and glows at its edge", PartOf(PixelAt(5,5), 3) > 64
   TestAssertIs "and not outside", DrawnRect(), "5,2,15,8"
end TestCanvasEffects

-- The colors of a row of pixels
private function RowOf pY, pBackwards
   local tX, tRow
   repeat with tX = 0 to sWidth - 1
      if pBackwards then
         put PixelAt(tX, pY) & space before tRow
      else
         put PixelAt(tX, pY) & space after tRow
      end if
   end repeat
   return tRow
end RowOf

-- Each pixel as near as CheckNear has it
private command CheckRow pWhat, pRow, pExpected
   local tX, tPart, tNear
   put true into tNear
   repeat with tX = 1 to the number of words of pExpected
      repeat with tPart = 0 to 3
         if abs(PartOf(word tX of pRow, tPart) - PartOf(word tX of pExpected, tPart)) > 8 then
            put false into tNear
         end if
      end repeat
   end repeat
   TestAssert pWhat, tNear
   if not tNear then
      TestDiagnostic "expected near:" && pExpected
      TestDiagnostic "          got:" && pRow
   end if
end CheckRow

-- On a canvas that is mirrored, or turned halfway round, an effect is the other way round too,
-- and as large. There was none: its size was below 0
on TestCanvasEffectsMirrored
   local tType, tEffect, tRow
   repeat for each item tType in "color overlay,outer shadow,inner shadow,outer glow,inner glow"
      if tType contains "shadow" then
         put BlueEffect(tType, 3) into tEffect
      else
         put BlueEffect(tType) into tEffect
      end if
      Draw ListOf("translate", ListOf(10,5)), ListOf("begin effect", tType, tEffect), ColorStep(1,0,0), FillStep(-3,-3,3,3), ListOf("end layer")
      put RowOf(5, true) into tRow
      Draw ListOf("translate", ListOf(10,5)), ListOf("scale", ListOf(-1,1)), ListOf("begin effect", tType, tEffect), ColorStep(1,0,0), FillStep(-3,-3,3,3), ListOf("end layer")
      CheckRow tType && "on a mirrored canvas", RowOf(5), tRow
      Draw ListOf("translate", ListOf(10,5)), ListOf("rotate", 180), ListOf("begin effect", tType, tEffect), ColorStep(1,0,0), FillStep(-3,-3,3,3), ListOf("end layer")
      CheckRow tType && "on a canvas turned halfway round", RowOf(5), tRow
   end repeat
   -- a shadow to the right goes down when the canvas is turned a quarter of the way round
   Draw ListOf("translate", ListOf(10,5)), ListOf("rotate", 90), ListOf("begin effect", "outer shadow", BlueEffect("outer shadow", 3)), ColorStep(1,0,0), FillStep(-3,-3,3,3), ListOf("end layer")
   CheckBlue "a shadow on a canvas turned a quarter round", 10, 8, 128
   CheckPixel "and none at its other side", 10, 1, kNone
   -- and turned an eighth of the way round, a glow is as large as it is on one that is not
   Draw ListOf("translate", ListOf(10,5)), ListOf("rotate", 45), ListOf("begin effect", "outer glow", BlueEffect("outer glow")), ColorStep(1,0,0), FillStep(-2,-2,2,2), ListOf("end layer")
   CheckBlue "a glow on a canvas turned an eighth round", 13, 5, 16
end TestCanvasEffectsMirrored

-- The same with what casts the effect left out
on TestCanvasEffectsOnly
   Draw ListOf("begin effect only", "outer shadow", BlueEffect("outer shadow", 3)), ColorStep(1,0,0), FillStep(5,2,15,8), ListOf("end layer")
   CheckPixel "only the shadow is drawn", 10, 5, kNone
   CheckBlue "beside what casts it", 16, 5, 128
   Draw ListOf("begin effect only", "inner shadow", BlueEffect("inner shadow", 3)), ColorStep(1,0,0), FillStep(5,2,15,8), ListOf("end layer")
   CheckPixel "only the inner shadow is drawn", 5, 5, kBlue
   CheckNear "and next to nothing in the middle", 11, 5, kNone
   Draw ListOf("begin effect only", "outer glow", BlueEffect("outer glow")), ColorStep(1,0,0), FillStep(5,2,15,8), ListOf("end layer")
   CheckBlue "only the glow is drawn", 10, 5, 192
   CheckBlue "and goes on outside", 4, 5, 64
   Draw ListOf("begin effect only", "inner glow", BlueEffect("inner glow")), ColorStep(1,0,0), FillStep(5,2,15,8), ListOf("end layer")
   CheckNear "only the inner glow is drawn", 10, 5, kNone
   CheckBlue "at the edge", 5, 5, 64
   Draw ListOf("begin effect only", "color overlay", BlueEffect("color overlay")), ColorStep(1,0,0), FillStep(5,2,15,8), ListOf("end layer")
   CheckPixel "only the color overlay is drawn", 10, 5, kBlue
end TestCanvasEffectsOnly

on TestCanvasTextBounds
   -- (with -ui the engine has no fonts)
   TestSkipIfNot "ui"
   local tBounds, tLayout, tImage, tBeyond
   put CanvasTextBounds("Words", "Helvetica", 20) into tBounds
   put ItemsOf(tBounds[1]) into tLayout
   TestAssert "a text starts at 0 and goes up from its line", \
         item 1 of tLayout is 0 and item 2 of tLayout < -10 and item 3 of tLayout > 20 and item 4 of tLayout > 0
   TestAssertIs "a text has the same bounds on a canvas that has its font", ItemsOf(tBounds[2]), tLayout
   put ItemsOf(tBounds[3]) into tImage
   TestDiagnostic "the bounds are" && tLayout & ", what is drawn is" && tImage
   -- (Windows gives the places of whole pixels, which can begin or end a part of one beyond)
   if the platform is "Win32" then put 1 into tBeyond
   else put 0 into tBeyond
   TestAssert "what is drawn of a text is inside its bounds:" && tImage && "in" && tLayout, \
         item 2 of tImage >= item 2 of tLayout - tBeyond and item 4 of tImage <= item 4 of tLayout + tBeyond and item 3 of tImage > 20
   TestAssertIs "what is drawn is the same on a canvas that has the font", ItemsOf(tBounds[4]), tImage
   TestAssertIs "a text that is measured has its bounds", ItemsOf(tBounds[5]), tLayout
end TestCanvasTextBounds

-- A letter in each of the nine places of a rectangle of 100 by 80: its middle is in that third
-- of the width and in that third of the height
on TestCanvasTextPlaces
   TestSkipIfNot "ui"
   local tLine, tRect, tColumn, tRow
   repeat for each line tLine in "top left,0,0" & return & "top,1,0" & return & "top right,2,0" & return & \
         "left,0,1" & return & "center,1,1" & return & "right,2,1" & return & \
         "bottom left,0,2" & return & "bottom,1,2" & return & "bottom right,2,2"
      DrawLarge ColorStep(0,0,0), ListOf("font", "Helvetica", 20), ListOf("text at", "I", item 1 of tLine, ListOf(0,0,100,80))
      put DrawnRect() into tRect
      put trunc((item 1 of tRect + item 3 of tRect) / 2 / 33.4) into tColumn
      put trunc((item 2 of tRect + item 4 of tRect) / 2 / 26.7) into tRow
      TestAssertIs "a letter at" && item 1 of tLine, tColumn & comma & tRow, item 2 to 3 of tLine
   end repeat
   DrawLarge ColorStep(0,0,0), ListOf("font", "Helvetica", 20), ListOf("text", "I", ListOf(40,50))
   put DrawnRect() into tRect
   TestAssert "a letter at a point stands on it", \
         item 1 of tRect >= 40 and item 3 of tRect < 50 and item 2 of tRect > 25 and item 4 of tRect is among the items of "49,50,51"
end TestCanvasTextPlaces

-- A text on a mirrored canvas is the other way round. It was not drawn
on TestCanvasTextMirrored
   TestSkipIfNot "ui"
   local tAcross, tDown, tRect, tPlain, tExpected
   repeat for each item tDown in "1,-1"
      repeat for each item tAcross in "1,-1"
         DrawLarge ListOf("translate", ListOf(50,40)), ListOf("scale", ListOf(tAcross,tDown)), ColorStep(0,0,0), ListOf("font", "Helvetica", 30), ListOf("text", "L", ListOf(0,0))
         put DrawnRect() into tRect
         if tAcross is 1 and tDown is 1 then
            put tRect into tPlain
            TestAssert "a letter is drawn", item 1 of tPlain >= 50 and item 2 of tPlain < 30
            next repeat
         end if
         put MirroredRect(tPlain, tAcross, tDown) into tExpected
         TestAssert "a letter" && tAcross & comma & tDown, IsNear(tRect, tExpected)
         TestDiagnostic tRect && "and not mirrored" && tPlain
      end repeat
   end repeat
end TestCanvasTextMirrored

-- A text on a canvas that is scaled is as large as one in a larger font, also when the canvas
-- is turned or mirrored too, or only made wider. On Linux it was scaled twice then
on TestCanvasTextScaledAndTurned
   TestSkipIfNot "ui"
   local tPlain, tRect
   DrawLarge ListOf("translate", ListOf(50,40)), ColorStep(0,0,0), ListOf("font", "Helvetica", 24), ListOf("text", "LLL", ListOf(0,0))
   put DrawnRect() into tPlain
   TestAssert "three letters are drawn", item 3 of tPlain - item 1 of tPlain > 24

   DrawLarge ListOf("translate", ListOf(50,40)), ListOf("scale", ListOf(2,2)), ColorStep(0,0,0), ListOf("font", "Helvetica", 12), ListOf("text", "LLL", ListOf(0,0))
   put DrawnRect() into tRect
   TestAssert "twice as large:" && tRect && "and" && tPlain, IsNear(tRect, tPlain)

   DrawLarge ListOf("translate", ListOf(50,40)), ListOf("scale", ListOf(-2,2)), ColorStep(0,0,0), ListOf("font", "Helvetica", 12), ListOf("text", "LLL", ListOf(0,0))
   put DrawnRect() into tRect
   TestAssert "twice as large and mirrored:" && tRect, IsNear(tRect, MirroredRect(tPlain, -1, 1))

   DrawLarge ListOf("translate", ListOf(50,40)), ListOf("scale", ListOf(2,2)), ListOf("rotate", 90), ColorStep(0,0,0), ListOf("font", "Helvetica", 12), ListOf("text", "LLL", ListOf(0,0))
   put DrawnRect() into tRect
   TestAssert "twice as large and turned:" && tRect, IsNear(tRect, \
         90 - item 4 of tPlain & comma & item 1 of tPlain - 10 & comma & 90 - item 2 of tPlain & comma & item 3 of tPlain - 10)

   -- (the letters of a small font are not as far apart as half of a large one's)
   DrawLarge ListOf("translate", ListOf(50,40)), ColorStep(0,0,0), ListOf("font", "Helvetica", 12), ListOf("text", "LLL", ListOf(0,0))
   put DrawnRect() into tPlain
   DrawLarge ListOf("translate", ListOf(50,40)), ListOf("scale", ListOf(2,1)), ColorStep(0,0,0), ListOf("font", "Helvetica", 12), ListOf("text", "LLL", ListOf(0,0))
   put DrawnRect() into tRect
   TestAssert "twice as wide:" && tRect && "and" && tPlain, IsNear(tRect, \
         2 * item 1 of tPlain - 50 & comma & item 2 of tPlain & comma & 2 * item 3 of tPlain - 50 & comma & item 4 of tPlain)
end TestCanvasTextScaledAndTurned

-- A letter that no font has (this one is not in Unicode) is drawn as a box. On Linux it ended
-- the engine where the canvas was turned by half, or mirrored
on TestCanvasLettersThatNoFontHas
   TestSkipIfNot "ui"
   local tPlain, tPlace, tText
   put numToCodepoint(0x50378) & "L" into tText
   DrawLarge ListOf("translate", ListOf(50,40)), ColorStep(0,0,0), ListOf("font", "Helvetica", 24), ListOf("text", tText, ListOf(0,0))
   put NumberOfDots() into tPlain
   TestAssert "the letters are drawn", tPlain > 0

   repeat for each item tPlace in "1 -1 0,-1 1 0,-1 -1 0,1 1 90,1 1 180,1 1 270,1 -1 90"
      DrawLarge ListOf("translate", ListOf(50,40)), ListOf("scale", ListOf(word 1 of tPlace, word 2 of tPlace)), ListOf("rotate", word 3 of tPlace), \
            ColorStep(0,0,0), ListOf("font", "Helvetica", 24), ListOf("text", tText, ListOf(0,0))
      if the platform is "Linux" then
         TestAssert "as many dots with" && tPlace & ":" && NumberOfDots() && "and" && tPlain, abs(NumberOfDots() - tPlain) <= tPlain / 10
      else
         TestAssert "the letters are drawn with" && tPlace, NumberOfDots() > 0
      end if
   end repeat
end TestCanvasLettersThatNoFontHas

-- And letters that are far too large or too small, or too far away. Pango, which draws text on
-- Linux, wrote outside of a box that is a pixel high, had no memory for one that is very large,
-- and counted the pixels to a letter in a number that was too small for them
on TestCanvasLettersOfEverySize
   TestSkipIfNot "ui"
   TestSkipIfNot "platform", "Linux"
   local tText, tSize, tMatrix
   put numToCodepoint(0x50378) & "L" & numToCodepoint(0x50378) into tText
   repeat for each item tSize in "0,0.001,0.5,1,1.5,2,3,5000,60000"
      DrawLarge ListOf("translate", ListOf(50,40)), ColorStep(0,0,0), ListOf("font", "Helvetica", tSize), ListOf("text", tText, ListOf(0,0))
      TestAssert "letters of" && tSize, the number of bytes of sPixels is 100 * 80 * 4
   end repeat
   repeat for each line tMatrix in "0.04,0,0,0.04,50,40" & return & "0.001,0,0,1,50,40" & return & "1,0,0,0.001,50,40" & return & "90000,0,0,90000,50,40" & return & \
         "1,0,0,90000,50,40" & return & "90000,0,0,1,50,40" & return & "1,0,-2147483648,1,50,40" & return & "1,-2147483648,0,1,50,40" & return & \
         "1,2,2,4,50,40" & return & "1,0,0,1,-4294967296,40" & return & "1e20,0,0,1e20,50,40"
      DrawLarge ListOf("transform", ListOf(item 1 of tMatrix, item 2 of tMatrix, item 3 of tMatrix, item 4 of tMatrix, item 5 of tMatrix, item 6 of tMatrix)), \
            ColorStep(0,0,0), ListOf("font", "Helvetica", 24), ListOf("text", tText, ListOf(0,0))
      TestAssert "letters with the transform" && tMatrix, the number of bytes of sPixels is 100 * 80 * 4
   end repeat
end TestCanvasLettersOfEverySize

-- Letters of a huge size take no more memory than what shows of them. Each had a picture of all
-- of it, which was kept, so that a few words used up the memory of the machine
on TestCanvasLettersOfHugeSize
   TestSkipIfNot "ui"
   TestSkipIfNot "platform", "Linux"
   local tSize, tSteps, tTurn, tFew, tDots, tBefore, tAfter
   -- what Pango draws and what the engine draws are as many dots: the edges of an O that is
   -- just small enough for the one, and just too large for it
   repeat for each item tTurn in "1 1 0,-1 1 0,1 -1 0,1 1 30"
      put empty into tDots
      repeat for each item tSize in "2048,2049"
         DrawLarge ListOf("translate", ListOf(50,40)), ListOf("scale", ListOf(word 1 of tTurn, word 2 of tTurn)), ListOf("rotate", word 3 of tTurn), \
               ColorStep(0,0,0), ListOf("font", "Helvetica", tSize), ListOf("text", "O", ListOf(-120,750))
         put NumberOfDots() & comma after tDots
      end repeat
      TestAssert "some dots with" && tTurn & ":" && tDots, item 1 of tDots > 400 and item 1 of tDots < 7600
      TestAssert "as many dots with" && tTurn & ":" && tDots, abs(item 1 of tDots - item 2 of tDots) <= 80
   end repeat

   -- each of these has some 30 million pixels
   put MostMemory() into tBefore
   DrawLarge ListOf("translate", ListOf(50,40)), ColorStep(0,0,0), ListOf("font", "Helvetica", 8000), ListOf("text", "ABCDEFGHKM", ListOf(0,0))
   put MostMemory() into tAfter
   TestAssert "no memory for what does not show:" && tBefore && tAfter, tAfter - tBefore < 100000
end TestCanvasLettersOfHugeSize

-- And letters that are pictures, as emoji are: the edges of a very wide one are where no integer
-- reaches
on TestCanvasPicturesOfHugeSize
   TestSkipIfNot "ui"
   TestSkipIfNot "platform", "Linux"
   local tFile, tScale
   put TestGetEngineRepositoryPath() & "/tools/ci/tests/thirdparty/fonts/oxt-tiny-colour.ttf.fixture" into tFile
   start using font file tFile
   repeat for each item tScale in "1,1000,1e6"
      -- (a square that is red where the line begins that letters stand on)
      DrawLarge ListOf("transform", ListOf(tScale, 0, 0, 1, 50, 40)), ColorStep(0,0,0), ListOf("font", "Oxt Tiny Colour", 24), ListOf("text", numToCodepoint(57344), ListOf(0,0))
      TestAssertIs "a picture" && tScale && "times as wide is where it begins", PixelAt(52, 41), kRed
      TestAssertIs "and not before that", PixelAt(48, 41), kNone
   end repeat
   repeat for each item tScale in "1000,1e6,1e9,1e12,1e20"
      DrawLarge ListOf("transform", ListOf(tScale, 0, 0, 1, 50, 40)), ColorStep(0,0,0), ListOf("font", "Oxt Tiny Colour", 24), ListOf("text", numToCodepoint(57344), ListOf(0,0))
      TestAssertIs "a picture" && tScale && "times as wide", the number of bytes of sPixels, 100 * 80 * 4
      DrawLarge ListOf("transform", ListOf(tScale, 0, 0, tScale, 50, 40)), ColorStep(0,0,0), ListOf("font", "Oxt Tiny Colour", 24), ListOf("text", numToCodepoint(57344), ListOf(0,0))
      TestAssertIs "a picture" && tScale && "times as large", the number of bytes of sPixels, 100 * 80 * 4
   end repeat
   stop using font file tFile
end TestCanvasPicturesOfHugeSize

-- And long lines of them, and lines that begin far away: the numbers for where a letter is, and
-- where a gradient begins, have room for that
on TestCanvasLongLinesOfHugeLetters
   TestSkipIfNot "ui"
   TestSkipIfNot "platform", "Linux"
   local tCount, tText
   repeat for each item tCount in "80,130,190"
      put empty into tText
      repeat tCount times
         put "L" after tText
      end repeat
      DrawLarge ListOf("translate", ListOf(50,40)), ColorStep(0,0,0), ListOf("font", "Helvetica", 60000), ListOf("text", tText, ListOf(0,0))
      TestAssertIs "a line of" && tCount && "letters", the number of bytes of sPixels, 100 * 80 * 4
   end repeat
   DrawLarge ListOf("clip", ListOf(10,0,90,80)), ListOf("transform", ListOf(1e8, 0, 0, 1, -3e9, 40)), ListOf("gradient", "linear", ListOf(0,0), ListOf(20,0), ListOf(0,20), RedToBlue()), \
         ListOf("font", "Helvetica", 24), ListOf("text", "LLLL", ListOf(0,0))
   TestAssertIs "a line that begins far away", the number of bytes of sPixels, 100 * 80 * 4
end TestCanvasLongLinesOfHugeLetters

-- The most memory that the engine has had, in KB
private function MostMemory
   return word 2 of shell("grep VmHWM /proc/" & the processId & "/status")
end MostMemory

-- How many pixels are not clear
private function NumberOfDots
   local tDot, tCount
   put 0 into tCount
   repeat with tDot = 0 to sWidth * sHeight - 1
      if byteToNum(byte tDot * 4 + 1 of sPixels) > 127 then
         add 1 to tCount
      end if
   end repeat
   return tCount
end NumberOfDots

-- Where a rectangle is when 50,40 stays in its place
private function MirroredRect pRect, pAcross, pDown
   if pAcross is -1 then
      put 100 - item 3 of pRect & comma & item 2 of pRect & comma & 100 - item 1 of pRect & comma & item 4 of pRect into pRect
   end if
   if pDown is -1 then
      put item 1 of pRect & comma & 80 - item 4 of pRect & comma & item 3 of pRect & comma & 80 - item 2 of pRect into pRect
   end if
   return pRect
end MirroredRect

-- Within two pixels: a letter's edge is not always rounded to the same side
private function IsNear pRect, pOther
   local tItem
   repeat with tItem = 1 to 4
      if abs(item tItem of pRect - item tItem of pOther) > 2 then
         return false
      end if
   end repeat
   return true
end IsNear

-- Draw the steps on a canvas of 100 by 80
private command DrawLarge
   local tSteps, tIndex
   repeat with tIndex = 1 to the paramCount
      put param(tIndex) into tSteps[tIndex]
   end repeat
   put 100 into sWidth
   put 80 into sHeight
   put CanvasDrawing(ListOf(sWidth, sHeight), tSteps) into sPixels
end DrawLarge

on TestCanvasOutsideWidget
   local tError
   try
      CanvasWithoutWidget
   catch tError
   end try
   TestAssert "there is no canvas but while a widget is drawn", tError contains "no current canvas"
end TestCanvasOutsideWidget
