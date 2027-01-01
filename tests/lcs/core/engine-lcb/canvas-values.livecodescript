script "CoreEngineExtensionsCanvasValues"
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
The values of the canvas library, com.livecode.canvas: rectangles, points, colors,
transforms, paints, gradients, images, paths, effects and fonts. A widget makes them before it
draws with them. Each of these tests makes one with _canvas_values.lcb and asks it what it is:
the answers are those of the geometry, not of an engine.
*/

on TestSetup
   TestSkipIfNot "lcb"
   TestLoadAuxiliaryExtension "_canvas_values", TestGetInputFilesFolder()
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

-- A list from the module as items, the numbers to a thousandth
private function Shown pValue
   local tShown, tIndex
   if pValue is an array then
      repeat with tIndex = 1 to the number of elements of pValue
         put Shown(pValue[tIndex]) & comma after tShown
      end repeat
      delete the last char of tShown
      return tShown
   end if
   if pValue is a number then
      put round(pValue, 3) into pValue
      if pValue is 0 then
         return 0
      end if
      return pValue
   end if
   return pValue
end Shown

private command CheckShown pWhat, pValue, pExpected
   TestAssertIs pWhat, Shown(pValue), pExpected
end CheckShown

-- The instructions of a path, the numbers to a thousandth
private function ShownPath pPath
   local tShown, tPiece
   repeat for each char tPiece in "MLQCZ"
      replace tPiece with space & tPiece & space in pPath
   end repeat
   replace "-" with " -" in pPath
   repeat for each word tPiece in pPath
      put Shown(tPiece) & space after tShown
   end repeat
   return word 1 to -1 of tShown
end ShownPath

private command CheckPath pWhat, pPath, pExpected
   TestAssertIs pWhat, ShownPath(pPath), pExpected
end CheckPath

-- That a call is refused, with an error that says pError
private command CheckRefused pWhat, pError, pHandler, p1, p2, p3
   local tError, tResult
   try
      switch the paramCount
         case 4
            dispatch function pHandler with p1
            break
         case 5
            dispatch function pHandler with p1, p2
            break
         default
            dispatch function pHandler with p1, p2, p3
      end switch
   catch tError
   end try
   TestAssert pWhat, tError contains pError
   if not (tError contains pError) then
      TestDiagnostic "got:" && quote & line 1 to 4 of tError & quote && the result
   end if
end CheckRefused

on TestCanvasRectangle
   CheckShown "a rectangle has its edges and its size", CanvasRectangle(ListOf(10,20,40,80)), "10,20,40,80,30,60"
   CheckShown "the left of a rectangle moves all of it", \
         CanvasRectangleWith(ListOf(10,20,40,80), "left", 15), "15,20,45,80,30,60"
   CheckShown "the top of a rectangle moves all of it", \
         CanvasRectangleWith(ListOf(10,20,40,80), "top", 15), "10,15,40,75,30,60"
   CheckShown "the right of a rectangle moves all of it", \
         CanvasRectangleWith(ListOf(10,20,40,80), "right", 50), "20,20,50,80,30,60"
   CheckShown "the bottom of a rectangle moves all of it", \
         CanvasRectangleWith(ListOf(10,20,40,80), "bottom", 30), "10,-30,40,30,30,60"
   CheckShown "the width of a rectangle moves its right", \
         CanvasRectangleWith(ListOf(10,20,40,80), "width", 5), "10,20,15,80,5,60"
   CheckShown "the height of a rectangle moves its bottom", \
         CanvasRectangleWith(ListOf(10,20,40,80), "height", 5), "10,20,40,25,30,5"
   CheckRefused "three numbers make no rectangle", "must be a list of 4 numbers", "CanvasRectangle", ListOf(10,20,40)
end TestCanvasRectangle

on TestCanvasPoint
   CheckShown "a point has its x and its y", CanvasPoint(ListOf(3,-4.5)), "3,-4.5"
   CheckShown "the x and the y of a point can be set", CanvasPointWith(ListOf(3,4), 7, 8), "7,8"
   CheckRefused "one number makes no point", "must be a list of 2 numbers", "CanvasPoint", ListOf(10)
end TestCanvasPoint

on TestCanvasColor
   CheckShown "a color of three numbers covers all", CanvasColor(ListOf(1,0.5,0)), "1,0.5,0,1"
   CheckShown "a fourth number is the alpha of a color", CanvasColor(ListOf(1,0.5,0,0.25)), "1,0.5,0,0.25"
   CheckShown "each part of a color can be set", \
         CanvasColorWith(ListOf(1,1,1), 0.125, 0.25, 0.5, 0.75), "0.125,0.25,0.5,0.75"
   CheckRefused "two numbers make no color", "must be a list of 3 or 4 numbers", "CanvasColor", ListOf(1,0)
end TestCanvasColor

on TestCanvasEqual
   local tOne, tOther
   put ListOf(1,2,3,4) into tOne
   put ListOf(1,2,3,5) into tOther
   TestAssert "two rectangles with the same edges are equal", CanvasValuesEqual("rectangle", tOne, tOne)
   TestAssert "two rectangles with other edges are not", not CanvasValuesEqual("rectangle", tOne, tOther)
   TestAssert "two points at the same place are equal", CanvasValuesEqual("point", ListOf(1,2), ListOf(1,2))
   TestAssert "two points at other places are not", not CanvasValuesEqual("point", ListOf(1,2), ListOf(2,1))
   TestAssert "a color without an alpha equals the same one with an alpha of 1", \
         CanvasValuesEqual("color", ListOf(1,0,0), ListOf(1,0,0,1))
   TestAssert "two colors are not equal when one lets more through", \
         not CanvasValuesEqual("color", ListOf(1,0,0), ListOf(1,0,0,0.5))
   TestAssert "two transforms with the same matrix are equal", \
         CanvasValuesEqual("transform", ListOf(1,0,0,1,5,6), ListOf(1,0,0,1,5,6))
   TestAssert "two transforms with other matrices are not", \
         not CanvasValuesEqual("transform", ListOf(1,0,0,1,5,6), ListOf(1,0,0,1,6,5))
   TestAssert "two solid paints of the same color are equal", \
         CanvasValuesEqual("solid paint", ListOf(0,1,0), ListOf(0,1,0))
   TestAssert "two solid paints of other colors are not", \
         not CanvasValuesEqual("solid paint", ListOf(0,1,0), ListOf(0,0,1))
end TestCanvasEqual

-- What an error calls a value
on TestCanvasDescribed
   CheckRefused "no size is a rectangle", "<rectangle (1, 2) - (3, 4)>", "CanvasRefuseAsSize", "rectangle"
   CheckRefused "no size is a point", "(1, 2)", "CanvasRefuseAsSize", "point"
   CheckRefused "no size is a color", "<color: 1, 0, 1, 0.5>", "CanvasRefuseAsSize", "color"
   CheckRefused "no size is a color that covers all", "<color: 1, 0, 1>", "CanvasRefuseAsSize", "opaque color"
   -- (these had no description, and the engine ended while it wrote the error)
   CheckRefused "no size is a transform", "<transform: 1, 2, 3, 4, 5, 6>", "CanvasRefuseAsSize", "transform"
   CheckRefused "no size is a paint", "<solid paint>", "CanvasRefuseAsSize", "solid paint"
   CheckRefused "no size is a pattern", "<pattern>", "CanvasRefuseAsSize", "pattern"
   CheckRefused "no size is a gradient", "<gradient>", "CanvasRefuseAsSize", "gradient"
   CheckRefused "no size is a stop of a gradient", "<gradient stop>", "CanvasRefuseAsSize", "gradient stop"
   CheckRefused "no size is a path", "<path>", "CanvasRefuseAsSize", "path"
   CheckRefused "no size is an effect", "<effect>", "CanvasRefuseAsSize", "effect"
   CheckRefused "no size is a font", "<font>", "CanvasRefuseAsSize", "font"
end TestCanvasDescribed

on TestCanvasTransform
   CheckShown "the identity", CanvasTransformMatrix("identity", 0), "1,0,0,1,0,0"
   CheckShown "a scale of two numbers", CanvasTransformMatrix("scale", ListOf(2,3)), "2,0,0,3,0,0"
   CheckShown "a scale of one number is for both", CanvasTransformMatrix("scale", ListOf(2)), "2,0,0,2,0,0"
   CheckShown "a skew", CanvasTransformMatrix("skew", ListOf(0.5,0.25)), "1,0.25,0.5,1,0,0"
   CheckShown "a rotation by a quarter", CanvasTransformMatrix("rotation", 90), "0,1,-1,0,0,0"
   CheckShown "a translation", CanvasTransformMatrix("translation", ListOf(7,-8)), "1,0,0,1,7,-8"
   CheckShown "a matrix", CanvasTransformMatrix("matrix", ListOf(1,2,3,4,5,6)), "1,2,3,4,5,6"

   CheckRefused "three numbers make no scale", "must be a list of 1 or 2 numbers", "CanvasTransformMatrix", "scale", ListOf(1,2,3)
   CheckRefused "one number makes no skew", "must be a list of 2 numbers", "CanvasTransformMatrix", "skew", ListOf(1)
   CheckRefused "one number makes no translation", "must be a list of 2 numbers", "CanvasTransformMatrix", "translation", ListOf(1)
   CheckRefused "five numbers make no matrix", "must be a list of 6 numbers", "CanvasTransformMatrix", "matrix", ListOf(1,2,3,4,5)
end TestCanvasTransform

on TestCanvasTransformParts
   CheckShown "the identity has a scale of 1 and nothing else", \
         CanvasTransformParts(ListOf(1,0,0,1,0,0)), "1,1,0,0,0,0,0"
   CheckShown "the parts of a scale and a translation", \
         CanvasTransformParts(ListOf(2,0,0,3,7,8)), "2,3,0,0,0,7,8"
   CheckShown "the parts of a rotation by 30 degrees", \
         CanvasTransformParts(ListOf(cos(pi/6),sin(pi/6),-sin(pi/6),cos(pi/6),0,0)), "1,1,0,0,30,0,0"
   CheckRefused "a matrix that puts all on one line has no parts", "decompose", "CanvasTransformParts", ListOf(0,0,0,0,0,0)
end TestCanvasTransformParts

on TestCanvasTransformInverse
   CheckShown "the inverse of a scale and a translation", \
         CanvasTransformInverse(ListOf(2,0,0,4,6,8)), "0.5,0,0,0.25,-3,-2"
   CheckShown "the inverse of a rotation by a quarter", \
         CanvasTransformInverse(ListOf(0,1,-1,0,0,0)), "0,-1,1,0,0,0"
end TestCanvasTransformInverse

on TestCanvasTransformSteps
   CheckShown "a scale, then a translation", \
         CanvasTransformSteps(ListOf("scale","translation"), ListOf(ListOf(2,3),ListOf(5,7))), "2,0,0,3,10,21"
   CheckShown "a translation, then a scale", \
         CanvasTransformSteps(ListOf("translation","scale"), ListOf(ListOf(5,7),ListOf(2,3))), "2,0,0,3,5,7"
   CheckShown "a translation, then a rotation by a quarter", \
         CanvasTransformSteps(ListOf("translation","rotation"), ListOf(ListOf(5,7),90)), "0,1,-1,0,5,7"
   CheckShown "a skew, then a concat", \
         CanvasTransformSteps(ListOf("skew","concat"), ListOf(ListOf(0.5,0),ListOf(2,0,0,2,1,1))), "2,0,1,2,1.5,1"
   CheckShown "a concat", \
         CanvasTransformSteps(ListOf("scale","concat"), ListOf(ListOf(2,3),ListOf(1,0,0,1,5,7))), "2,0,0,3,10,21"
   CheckShown "a product", \
         CanvasTransformSteps(ListOf("scale","times"), ListOf(ListOf(2,3),ListOf(1,0,0,1,5,7))), "2,0,0,3,10,21"
end TestCanvasTransformSteps

on TestCanvasTransformWith
   local tMatrix
   put ListOf(2,0,0,3,7,8) into tMatrix
   CheckShown "the scale can be set", CanvasTransformWith(tMatrix, "scale", ListOf(4,5)), "4,0,0,5,7,8"
   CheckShown "the rotation can be set", CanvasTransformWith(tMatrix, "rotation", 90), "0,2,-3,0,7,8"
   CheckShown "the skew can be set", CanvasTransformWith(tMatrix, "skew", ListOf(0.5,0)), "2,0,1.5,3,7,8"
   CheckShown "the translation can be set", CanvasTransformWith(tMatrix, "translation", ListOf(1,2)), "2,0,0,3,1,2"
   CheckShown "the matrix can be set", CanvasTransformWith(tMatrix, "matrix", ListOf(1,2,3,4,5,6)), "1,2,3,4,5,6"
   CheckRefused "a scale of three numbers is refused", "must be a list of 1 or 2 numbers", "CanvasTransformWith", tMatrix, "scale", ListOf(1,2,3)
   CheckRefused "a skew of one number is refused", "must be a list of 2 numbers", "CanvasTransformWith", tMatrix, "skew", ListOf(1)
   CheckRefused "a translation of one number is refused", "must be a list of 2 numbers", "CanvasTransformWith", tMatrix, "translation", ListOf(1)
   CheckRefused "a matrix of five numbers is refused", "must be a list of 6 numbers", "CanvasTransformWith", tMatrix, "matrix", ListOf(1,2,3,4,5)
   local tProperty
   repeat for each item tProperty in "scale,skew,translation"
      CheckRefused "the" && tProperty && "of a matrix that has no parts cannot be set", "decompose", "CanvasTransformWith", ListOf(0,0,0,0,0,0), tProperty, ListOf(1,1)
   end repeat
   CheckRefused "the rotation of a matrix that has no parts cannot be set", "decompose", "CanvasTransformWith", ListOf(0,0,0,0,0,0), "rotation", 10
end TestCanvasTransformWith

on TestCanvasSolidPaint
   CheckShown "a solid paint has its color, and can be given another", \
         CanvasSolidPaint(ListOf(1,0,0), ListOf(0,1,0,0.5)), "1,0,0,1,0,1,0,0.5"
end TestCanvasSolidPaint

private function Pixels
   local tPixels, tIndex
   repeat with tIndex = 1 to the paramCount
      put binaryEncode("H8", param(tIndex)) after tPixels
   end repeat
   return tPixels
end Pixels

on TestCanvasPattern
   local tPixel
   put Pixels("ff112233") into tPixel
   CheckShown "a pattern has the identity", CanvasPattern("plain", 0, tPixel), "1,0,0,1,0,0"
   CheckShown "a pattern with a transform", CanvasPattern("transformed", ListOf(1,2,3,4,5,6), tPixel), "1,2,3,4,5,6"
   CheckShown "a pattern with a scale", CanvasPattern("scaled", ListOf(2,3), tPixel), "2,0,0,3,0,0"
   CheckShown "a pattern with a translation", CanvasPattern("translated", ListOf(2,3), tPixel), "1,0,0,1,2,3"
   CheckShown "a pattern with a rotation", CanvasPattern("rotated", 90, tPixel), "0,1,-1,0,0,0"
   CheckRefused "a pattern with a scale of three numbers is refused", "must be a list of 1 or 2 numbers", "CanvasPattern", "scaled", ListOf(1,2,3), tPixel
   CheckRefused "a pattern with a translation of one number is refused", "must be a list of 2 numbers", "CanvasPattern", "translated", ListOf(1), tPixel
   CheckShown "a pattern that is scaled, then moved", \
         CanvasPatternSteps(ListOf("scale","translation"), ListOf(ListOf(2,3),ListOf(5,7)), tPixel), "2,0,0,3,10,21"
   CheckShown "a pattern that is turned, then transformed", \
         CanvasPatternSteps(ListOf("rotation","transform"), ListOf(90,ListOf(1,0,0,1,5,7)), tPixel), "0,1,-1,0,-7,5"
   CheckShown "a pattern that is given a transform", \
         CanvasPatternSteps(ListOf("set"), ListOf(ListOf(1,2,3,4,5,6)), tPixel), "1,2,3,4,5,6"
   CheckRefused "a pattern cannot be scaled by three numbers", "must be a list of 1 or 2 numbers", "CanvasPatternSteps", ListOf("scale"), ListOf(ListOf(1,2,3)), tPixel
   CheckRefused "a pattern cannot be moved by one number", "must be a list of 2 numbers", "CanvasPatternSteps", ListOf("translation"), ListOf(ListOf(1)), tPixel
   CheckShown "a pattern can be given another image", CanvasPatternImage(tPixel, tPixel & tPixel), "1,2"
end TestCanvasPattern

on TestCanvasGradientStop
   CheckShown "a stop has its place and its color, and can be given others", \
         CanvasGradientStop(0.25, ListOf(1,0,0), 0.75, ListOf(0,0,1,0.5)), "0.25,1,0,0,1,0.75,0,0,1,0.5"
   CheckRefused "a stop cannot be after the end", "must be between 0 and 1", "CanvasGradientRamp", ListOf(0,1.5), ListOf(0,1)
end TestCanvasGradientStop

on TestCanvasGradient
   local tType
   repeat for each item tType in "linear,radial,conical,diamond,spiral,xy,sqrtxy"
      CheckShown "a" && tType && "gradient", CanvasGradientType(tType, "radial"), tType & ",radial"
      CheckShown "a gradient that is made" && tType, CanvasGradientType("radial", tType), "radial," & tType
   end repeat
   CheckRefused "no gradient is square", "gradient type", "CanvasGradientType", "linear", "square"

   CheckShown "a gradient can be given another ramp", CanvasGradientRamp(ListOf(0,1), ListOf(0,0.25,0.5,1)), "0,0.25,0.5,1"
   CheckRefused "a ramp must go up", "order", "CanvasGradientRamp", ListOf(0.5,0.25), ListOf(0,1)
   CheckRefused "a ramp that is set must go up", "order", "CanvasGradientRamp", ListOf(0,1), ListOf(1,0)
   CheckShown "a stop is added at the end", CanvasGradientAddStop(ListOf(0,0.5), 1), "0,0.5,1"
   CheckShown "a stop is added where its offset is", CanvasGradientAddStop(ListOf(0,1), 0.5), "0,0.5,1"
   CheckShown "a stop is added before the first", CanvasGradientAddStop(ListOf(0.5,1), 0), "0,0.5,1"
   CheckShown "a stop is added to those with its offset", CanvasGradientAddStop(ListOf(0,0.5,1), 0.5), "0,0.5,0.5,1"
   -- (Widgets have such ramps, and would paint nothing if they were refused)
   CheckShown "a stop that is before one of the others but not the first is let through", \
         CanvasGradientRamp(ListOf(0,1), ListOf(0,1,0.5)), "0,1,0.5"
   CheckShown "a gradient fills once, and can repeat", CanvasGradientFlags(3, true, true), "1,false,false,3,true,true"
   CheckShown "a gradient goes from a point to a point, and along a third", \
         CanvasGradientPoints(ListOf(10,20), ListOf(30,50), ListOf(0,40)), "10,20,30,50,0,40,20,30,-10,20,10,20"
   CheckShown "a gradient that is scaled, then moved", \
         CanvasGradientSteps(ListOf("scale","translation"), ListOf(ListOf(2,3),ListOf(5,7))), "2,0,0,3,10,21"
   CheckShown "a gradient that is turned, then transformed", \
         CanvasGradientSteps(ListOf("rotation","transform"), ListOf(90,ListOf(1,0,0,1,5,7))), "0,1,-1,0,-7,5"
   CheckRefused "a gradient cannot be scaled by three numbers", "must be a list of 1 or 2 numbers", "CanvasGradientSteps", ListOf("scale"), ListOf(ListOf(1,2,3))
   CheckRefused "a gradient cannot be moved by one number", "must be a list of 2 numbers", "CanvasGradientSteps", ListOf("translation"), ListOf(ListOf(1))
end TestCanvasGradient

on TestCanvasImage
   local tPixels, tList
   put Pixels("ff112233","80402010","00000000","ffffffff","ff000000","ff0000ff") into tPixels
   put CanvasImagePixels(ListOf(3,2), tPixels) into tList
   TestAssertIs "an image of pixels has their width", tList[1], 3
   TestAssertIs "an image of pixels has their height", tList[2], 2
   TestAssertIs "an image of pixels gives back what it was given", byteToHex(tList[4]), byteToHex(tPixels)
   put CanvasImagePixels(ListOf(3,2), byte 1 to 8 of tPixels) into tList
   TestAssertIs "an image of fewer pixels begins with them", byteToHex(byte 1 to 8 of tList[4]), "ff11223380402010"
   TestAssertIs "an image of fewer pixels has its whole size", length(tList[4]), 24
   CheckRefused "an image needs a width and a height", "must be a list of 2 integers", "CanvasImagePixels", ListOf(3), tPixels

   put CanvasImageFromData(url ("binfile:" & TestGetInputFilesFolder() & "/tiny.png")) into tList
   CheckShown "an image of data has the width of its picture", tList[1], 1
   CheckShown "an image of data has the height of its picture", tList[2], 1
   CheckShown "an image that says no density has that of a screen", tList[3], 72
   CheckRefused "data that is no image is refused", "image", "CanvasImageFromData", "not an image"
   CheckRefused "a file that is not there is refused", "image", "CanvasImageFromFile", "/no/such/image.png"
   CheckRefused "a resource that is not there is refused", "image", "CanvasImageFromResource", "no-such-image.png"
end TestCanvasImage

private function byteToHex pData
   local tHex
   get binaryDecode("H*", pData, tHex)
   return tHex
end byteToHex

on TestCanvasPath
   local tPoint
   put ListOf(10,10) into tPoint
   CheckPath "an empty path", CanvasPathOf("empty", ListOf()), ""
   CheckPath "the instructions of a path", CanvasPathOf("instructions", ListOf("M10,20 L30,40 Z")), "M 10 20 L 30 40 Z"
   CheckPath "lines by steps and to places", \
         CanvasPathOf("instructions", ListOf("M10,20 l5,5 h5 H40 v5 V50 m1,1 L0,0 z")), "M 10 20 L 15 25 20 25 40 25 40 30 40 50 M 41 51 L 0 0 Z"
   CheckPath "curves with one point between", \
         CanvasPathOf("instructions", ListOf("M40,50 q5,5,10,0 Q60,60,70,50")), "M 40 50 Q 45 55 50 50 60 60 70 50"
   CheckPath "a curve that goes on mirrors the point before it", \
         CanvasPathOf("instructions", ListOf("M60,50 Q65,60,70,50 t10,0 T90,50")), "M 60 50 Q 65 60 70 50 75 40 80 50 85 60 90 50"
   CheckShown "a curve that goes on from a line is straight", \
         CanvasPathBounds("instructions", ListOf("M60,50 L70,50 T90,50")), "60,50,90,50,30,0"
   CheckPath "   and has the place where it begins as the point between", \
         CanvasPathOf("instructions", ListOf("M60,50 L70,50 T90,60 M0,0 t5,5")), "M 60 50 L 70 50 Q 70 50 90 60 M 0 0 Q 0 0 5 5"
   CheckPath "curves with two points between", \
         CanvasPathOf("instructions", ListOf("M90,50 c1,2,3,4,5,6 C1,2,3,4,5,6")), "M 90 50 C 91 52 93 54 95 56 1 2 3 4 5 6"
   CheckPath "a curve with two points that goes on mirrors the second", \
         CanvasPathOf("instructions", ListOf("M0,0 C1,2,3,4,5,6 s1,2,3,4 S1,2,3,4")), "M 0 0 C 1 2 3 4 5 6 7 8 6 8 8 10 10 12 1 2 3 4"
   CheckPath "   and one that goes on from a line has the place where it begins as the first", \
         CanvasPathOf("instructions", ListOf("M10,10 h10 s10,0,10,10 V40 S10,50,0,40")), "M 10 10 L 20 10 C 20 10 30 10 30 20 L 30 40 C 30 40 10 50 0 40"
   CheckPath "   and so has one that goes on from a curve with one point between", \
         CanvasPathOf("instructions", ListOf("M0,0 Q5,5,10,0 S20,5,20,0 C1,1,2,2,3,3 T8,8")), "M 0 0 Q 5 5 10 0 C 10 0 20 5 20 0 1 1 2 2 3 3 Q 3 3 8 8"
   CheckPath "arcs by steps and to places", \
         CanvasPathOf("instructions", ListOf("M0,0 a5,5,0,0,1,10,0 A5,5,0,0,0,20,0")), "M 0 0 C 0 -2.761 2.239 -5 5 -5 7.761 -5 10 -2.761 10 0 10 2.761 12.239 5 15 5 17.761 5 20 2.761 20 0"
   CheckPath "numbers as a program writes them", \
         CanvasPathOf("instructions", ListOf("M.5-.5L1e1,2E-1 3+4")), "M 0.5 -0.5 L 10 0.2 3 4"
   CheckPath "a rectangle path", CanvasPathOf("rectangle", ListOf(ListOf(1,2,11,22))), "M 1 2 L 11 2 11 22 1 22 Z"
   CheckShown "a rounded rectangle path", CanvasPathBounds("rounded", ListOf(ListOf(0,0,20,20), 5)), "0,0,20,20,20,20"
   CheckShown "a rounded rectangle path with two radii", CanvasPathBounds("rounded radii", ListOf(ListOf(0,0,20,20), ListOf(5,2))), "0,0,20,20,20,20"
   CheckShown "a circle", CanvasPathBounds("circle", ListOf(tPoint, 5)), "5,5,15,15,10,10"
   CheckShown "an ellipse", CanvasPathBounds("ellipse", ListOf(tPoint, ListOf(5,2))), "5,8,15,12,10,4"
   CheckPath "a line", CanvasPathOf("line", ListOf(tPoint, ListOf(1,2))), "M 10 10 L 1 2"
   CheckShown "an arc", CanvasPathBounds("arc", ListOf(tPoint, 5, 0, 90)), "10,10,15,15,5,5"
   CheckShown "an arc with two radii", CanvasPathBounds("arc radii", ListOf(tPoint, ListOf(5,2), 0, 90)), "10,10,15,12,5,2"
   CheckShown "a sector", CanvasPathBounds("sector", ListOf(tPoint, 5, 0, 90)), "10,10,15,15,5,5"
   CheckShown "a sector with two radii", CanvasPathBounds("sector radii", ListOf(tPoint, ListOf(5,2), 0, 90)), "10,10,15,12,5,2"
   CheckShown "a segment", CanvasPathBounds("segment", ListOf(tPoint, 5, 0, 90)), "10,10,15,15,5,5"
   CheckShown "a segment with two radii", CanvasPathBounds("segment radii", ListOf(tPoint, ListOf(5,2), 0, 90)), "10,10,15,12,5,2"
   -- Round ones are written as curves with two points between
   CheckPath "the instructions of a circle", CanvasPathOf("circle", ListOf(tPoint, 5)), \
         "M 15 10 C 15 12.761 12.761 15 10 15 7.239 15 5 12.761 5 10 5 7.239 7.239 5 10 5 12.761 5 15 7.239 15 10 Z"
   CheckPath "the instructions of an ellipse", CanvasPathOf("ellipse", ListOf(tPoint, ListOf(5,2))), \
         "M 15 10 C 15 11.105 12.761 12 10 12 7.239 12 5 11.105 5 10 5 8.895 7.239 8 10 8 12.761 8 15 8.895 15 10 Z"
   CheckPath "the instructions of a rounded rectangle", CanvasPathOf("rounded", ListOf(ListOf(0,0,20,20), 5)), \
         "M 0 15 L 0 5 C 0 2.239 2.239 0 5 0 L 15 0 C 17.761 0 20 2.239 20 5 L 20 15 C 20 17.761 17.761 20 15 20 L 5 20 C 2.239 20 0 17.761 0 15 Z"
   CheckPath "the instructions of an arc", CanvasPathOf("arc", ListOf(tPoint, 5, 0, 90)), \
         "M 15 10 C 15 12.761 12.761 15 10 15"
   CheckPath "the instructions of a short arc", CanvasPathOf("arc", ListOf(tPoint, 5, 0, 60)), \
         "M 15 10 C 15 11.786 14.047 13.437 12.5 14.33"
   CheckPath "the instructions of a sector", CanvasPathOf("sector", ListOf(tPoint, 5, 0, 90)), \
         "M 15 10 C 15 12.761 12.761 15 10 15 L 10 10 Z"
   CheckPath "the instructions of a segment", CanvasPathOf("segment", ListOf(tPoint, 5, 0, 90)), \
         "M 15 10 C 15 12.761 12.761 15 10 15 Z"
   CheckPath "a polygon", CanvasPathOf("polygon", ListOf(ListOf(0,0), ListOf(10,0), ListOf(5,5))), "M 0 0 L 10 0 5 5 Z"
   CheckPath "a polyline", CanvasPathOf("polyline", ListOf(ListOf(0,0), ListOf(10,0), ListOf(5,5))), "M 0 0 L 10 0 5 5"
   local tKind
   repeat for each item tKind in "rounded radii,ellipse,arc radii,sector radii,segment radii"
      if tKind is "rounded radii" then
         CheckRefused "one radius is not two, for" && tKind, "must be a list of 2 numbers", "CanvasPathOf", tKind, ListOf(ListOf(0,0,1,1), ListOf(1,2,3))
      else
         CheckRefused "one radius is not two, for" && tKind, "must be a list of 2 numbers", "CanvasPathOf", tKind, ListOf(tPoint, ListOf(1,2,3), 0, 1)
      end if
   end repeat
   CheckRefused "a path needs points", "point", "CanvasPathWithPoints", ListOf(1,2,3)
   CheckRefused "a path of letters that say nothing is refused", "path", "CanvasPathOf", "instructions", ListOf("M10,10 X5")
   CheckRefused "a path that stops in the middle is refused", "path", "CanvasPathOf", "instructions", ListOf("M10")
end TestCanvasPath

on TestCanvasSubpath
   local tPath
   put "M0,0 L1,1 M2,2 L3,3 M4,4 L5,5" into tPath
   CheckPath "one part of a path", CanvasSubpath(tPath, 1, 1), "M 2 2 L 3 3"
   CheckPath "two parts of a path", CanvasSubpath(tPath, 0, 1), "M 0 0 L 1 1 M 2 2 L 3 3"
   CheckPath "a part that there is not", CanvasSubpath(tPath, 3, 3), ""
   -- From the end
   CheckPath "the last part", CanvasSubpath(tPath, -1, -1), "M 4 4 L 5 5"
   CheckPath "all but the first part", CanvasSubpath(tPath, 1, -1), "M 2 2 L 3 3 M 4 4 L 5 5"
   CheckPath "all but the last part", CanvasSubpath(tPath, 0, -2), "M 0 0 L 1 1 M 2 2 L 3 3"
   CheckPath "the last two parts", CanvasSubpath(tPath, -2, -1), "M 2 2 L 3 3 M 4 4 L 5 5"
   CheckPath "more than all from the end", CanvasSubpath(tPath, -9, -1), "M 0 0 L 1 1 M 2 2 L 3 3 M 4 4 L 5 5"
   CheckPath "up to before the first", CanvasSubpath(tPath, 0, -4), ""
   CheckPath "a part of a path that has none", CanvasSubpath("", 0, 0), ""
   CheckPath "all of a path that has none", CanvasSubpath("", 0, -1), ""
   CheckPath "from before the first to one that is counted from it", CanvasSubpath(tPath, -1, 1), "M 0 0 L 1 1 M 2 2 L 3 3"

   -- One that is round
   local tPoint
   put ListOf(10,10) into tPoint
   CheckPath "what is before a circle", CanvasSubpathOf("circle", ListOf(tPoint, 5), 0), "M 0 0 L 1 1"
   CheckPath "a circle is a part", CanvasSubpathOf("circle", ListOf(tPoint, 5), 1), \
         "M 15 10 C 15 12.761 12.761 15 10 15 7.239 15 5 12.761 5 10 5 7.239 7.239 5 10 5 12.761 5 15 7.239 15 10 Z"
   CheckPath "a rounded rectangle is one", CanvasSubpathOf("rounded", ListOf(ListOf(0,0,20,20), 5), 1), \
         "M 0 15 L 0 5 C 0 2.239 2.239 0 5 0 L 15 0 C 17.761 0 20 2.239 20 5 L 20 15 C 20 17.761 17.761 20 15 20 L 5 20 C 2.239 20 0 17.761 0 15 Z"
   CheckPath "a sector is one", CanvasSubpathOf("sector", ListOf(tPoint, 5, 0, 90), 1), \
         "M 15 10 C 15 12.761 12.761 15 10 15 L 10 10 Z"
end TestCanvasSubpath

on TestCanvasPathSteps
   CheckPath "a line that is drawn, and closed", CanvasPathSteps(ListOf(ListOf("move",ListOf(1,2)), ListOf("line",ListOf(3,4)), ListOf("close"))), "M 1 2 L 3 4 Z"
   CheckPath "a curve through a point, and one through two", CanvasPathSteps(ListOf(ListOf("move",ListOf(1,2)), ListOf("curve",ListOf(3,4),ListOf(5,6)), ListOf("cubic",ListOf(1,1),ListOf(2,2),ListOf(3,3)))), "M 1 2 Q 3 4 5 6 C 1 1 2 2 3 3"
   CheckPath "a corner that is rounded", CanvasPathSteps(ListOf(ListOf("move",ListOf(0,0)), ListOf("arc",ListOf(10,0),ListOf(10,10), 5))), "M 0 0 L 5 0 C 7.761 0 10 2.239 10 5 L 10 10"
   CheckPath "an arc to a point", CanvasPathSteps(ListOf(ListOf("move",ListOf(0,0)), ListOf("elliptic",ListOf(10,0),ListOf(5,5), 0))), "M 0 0 C 0 -2.761 2.239 -5 5 -5 7.761 -5 10 -2.761 10 0"
   CheckPath "an arc whose radii do not reach the point has those that do", CanvasPathSteps(ListOf(ListOf("move",ListOf(0,0)), ListOf("elliptic",ListOf(10,0),ListOf(1,1), 0))), "M 0 0 C 0 -2.761 2.239 -5 5 -5 7.761 -5 10 -2.761 10 0"
   -- Two circles go through both points, and each has a short way and a long one
   CheckPath "the long way clockwise", CanvasPathSteps(ListOf(ListOf("move",ListOf(50,25)), ListOf("largest clockwise",ListOf(25,50),ListOf(25,25), 0))), \
         "M 50 25 C 63.807 25 75 36.193 75 50 75 63.807 63.807 75 50 75 36.193 75 25 63.807 25 50"
   CheckPath "the long way back", CanvasPathSteps(ListOf(ListOf("move",ListOf(50,25)), ListOf("largest anticlockwise",ListOf(25,50),ListOf(25,25), 0))), \
         "M 50 25 C 50 11.193 38.807 0 25 0 11.193 0 0 11.193 0 25 0 38.807 11.193 50 25 50"
   CheckPath "the short way clockwise", CanvasPathSteps(ListOf(ListOf("move",ListOf(50,25)), ListOf("smallest clockwise",ListOf(25,50),ListOf(25,25), 0))), \
         "M 50 25 C 50 38.807 38.807 50 25 50"
   CheckPath "the short way back", CanvasPathSteps(ListOf(ListOf("move",ListOf(50,25)), ListOf("smallest anticlockwise",ListOf(25,50),ListOf(25,25), 0))), \
         "M 50 25 C 36.193 25 25 36.193 25 50"
   CheckRefused "an arc needs two radii", "must be a list of 2 numbers", "CanvasPathSteps", ListOf(ListOf("elliptic",ListOf(10,0),ListOf(5), 0))
   CheckRefused "an arc that says its way needs two radii", "must be a list of 2 numbers", "CanvasPathSteps", ListOf(ListOf("largest clockwise",ListOf(10,0),ListOf(5), 0))
   CheckPath "a path that is added to a path", CanvasPathSteps(ListOf(ListOf("add","M1,2 L3,4"), ListOf("add","M5,6 L7,8"))), "M 1 2 L 3 4 M 5 6 L 7 8"
   CheckPath "a path that is scaled, moved and turned", CanvasPathSteps(ListOf(ListOf("add","M1,2 L3,4"), ListOf("scale",ListOf(2,3)), ListOf("translation",ListOf(10,20)), ListOf("rotation",90))), "M -26 12 L -32 16"
   CheckPath "a path that is transformed", CanvasPathSteps(ListOf(ListOf("add","M1,2 L3,4"), ListOf("transform",ListOf(0,1,-1,0,0,0)))), "M -2 1 L -4 3"
   CheckRefused "a path cannot be scaled by three numbers", "must be a list of 1 or 2 numbers", "CanvasPathSteps", ListOf(ListOf("scale",ListOf(1,2,3)))
   CheckRefused "a path cannot be moved by one number", "must be a list of 2 numbers", "CanvasPathSteps", ListOf(ListOf("translation",ListOf(1)))
end TestCanvasPathSteps

on TestCanvasEffect
   local tType, tProperty, tHas, tDefault, tOther
   repeat for each item tType in "color overlay,inner shadow,outer shadow,inner glow,outer glow"
      TestAssertIs "the type of" && tType, CanvasEffect(tType, "type"), tType
      CheckShown "the color of" && tType && "is black", CanvasEffect(tType, "color"), "0,0,0,1"
      CheckShown "the color of" && tType && "can be set", CanvasEffectWith(tType, "color", ListOf(1,0,0,0.5)), "1,0,0,0.5"
      TestAssertIs "the blend mode of" && tType, CanvasEffect(tType, "blend mode"), "source over"
      TestAssertIs "the blend mode of" && tType && "can be set", CanvasEffectWith(tType, "blend mode", "multiply"), "multiply"
      CheckRefused "a blend mode that there is not, of" && tType, "blend mode", "CanvasEffectWith", tType, "blend mode", "mixer"
      repeat for each line tProperty in "size,5,9" & return & "spread,0,0.5" & return & "distance,5,8" & return & "angle,60,30" & return & "knockout,true,false" & return & "source,edge,center"
         put item 2 of tProperty into tDefault
         put item 3 of tProperty into tOther
         put item 1 of tProperty into tProperty
         switch tProperty
            case "size"
            case "spread"
               put tType is not "color overlay" into tHas
               break
            case "distance"
            case "angle"
               put tType ends with "shadow" into tHas
               break
            case "knockout"
               put tType is "outer shadow" into tHas
               break
            case "source"
               put tType is "inner glow" into tHas
         end switch
         if tHas then
            TestAssertIs "the" && tProperty && "of" && tType, CanvasEffect(tType, tProperty), tDefault
            TestAssertIs "the" && tProperty && "of" && tType && "can be set", CanvasEffectWith(tType, tProperty, ValueOf(tOther)), tOther
         else
            CheckRefused tType && "has no" && tProperty, tProperty, "CanvasEffect", tType, tProperty
            CheckRefused tType && "cannot be given a" && tProperty, tProperty, "CanvasEffectWith", tType, tProperty, ValueOf(tOther)
         end if
      end repeat
   end repeat
   CheckRefused "a source that there is not", "source", "CanvasEffectWith", "inner glow", "source", "middle"
end TestCanvasEffect

on TestCanvasEffectWithProperties
   local tProperties
   put ListOf(0,0,1) into tProperties["color"]
   put "screen" into tProperties["blend mode"]
   CheckShown "the color of an effect with properties", CanvasEffectWithProperties("color overlay", tProperties, "color"), "0,0,1,1"
   CheckShown "the blend mode of an effect with properties", CanvasEffectWithProperties("color overlay", tProperties, "blend mode"), "screen"
   put 3 + 0 into tProperties["size"]
   put 0.25 + 0 into tProperties["spread"]
   CheckShown "the size of an effect with properties", CanvasEffectWithProperties("outer glow", tProperties, "size"), 3
   CheckShown "the spread of an effect with properties", CanvasEffectWithProperties("outer glow", tProperties, "spread"), 0.25
   put 4 + 0 into tProperties["distance"]
   put 45 + 0 into tProperties["angle"]
   CheckShown "the distance of an effect with properties", CanvasEffectWithProperties("inner shadow", tProperties, "distance"), 4
   CheckShown "the angle of an effect with properties", CanvasEffectWithProperties("inner shadow", tProperties, "angle"), 45
   put 1 is 2 into tProperties["knockout"]
   CheckShown "the knockout of an effect with properties", CanvasEffectWithProperties("outer shadow", tProperties, "knockout"), "false"
   delete variable tProperties["knockout"]
   delete variable tProperties["distance"]
   delete variable tProperties["angle"]
   put "center" into tProperties["source"]
   CheckShown "the source of an effect with properties", CanvasEffectWithProperties("inner glow", tProperties, "source"), "center"

   local tBad, tValue
   repeat for each item tBad in "color,blend mode,size,spread,distance,angle,knockout,source"
      delete variable tProperties
      put "no such" into tProperties[tBad]
      CheckRefused "an effect whose" && tBad && "is not one", tBad, "CanvasEffectWithProperties", TypeWith(tBad), tProperties, tBad
      put 7 + 0 into tProperties[tBad]
      if tBad is "color" or tBad is "blend mode" or tBad is "knockout" or tBad is "source" then
         CheckRefused "an effect whose" && tBad && "is a number", tBad, "CanvasEffectWithProperties", TypeWith(tBad), tProperties, tBad
      end if
   end repeat
   delete variable tProperties
   put 1 into tProperties["weight"]
   CheckRefused "no effect has a weight", "weight", "CanvasEffectWithProperties", "outer shadow", tProperties, "type"
end TestCanvasEffectWithProperties

private function TypeWith pProperty
   if pProperty is "source" then
      return "inner glow"
   end if
   return "outer shadow"
end TypeWith

on TestCanvasEffectsEqual
   local tOne, tOther, tType, tProperty
   repeat for each item tType in "color overlay,inner shadow,outer shadow,inner glow,outer glow"
      delete variable tOne
      put ListOf(0,0,1) into tOne["color"]
      put tOne into tOther
      TestAssert "two effects with the same properties are equal:" && tType, CanvasEffectsEqual(tType, tOne, tType, tOther)
      put ListOf(0,1,1) into tOther["color"]
      TestAssert "two effects of other colors are not:" && tType, not CanvasEffectsEqual(tType, tOne, tType, tOther)
   end repeat
   TestAssert "two effects of two types are not equal", not CanvasEffectsEqual("outer glow", tOne, "inner glow", tOne)
   repeat for each item tProperty in "size,spread,distance,angle"
      put tOne into tOther
      put 0.5 + 0 into tOther[tProperty]
      TestAssert "two shadows are not equal with another" && tProperty, not CanvasEffectsEqual("outer shadow", tOne, "outer shadow", tOther)
   end repeat
   put tOne into tOther
   put 1 is 2 into tOther["knockout"]
   TestAssert "two shadows are not equal when one is not cut out", not CanvasEffectsEqual("outer shadow", tOne, "outer shadow", tOther)
   put tOne into tOther
   put "center" into tOther["source"]
   TestAssert "two glows are not equal with another source", not CanvasEffectsEqual("inner glow", tOne, "inner glow", tOther)
end TestCanvasEffectsEqual

on TestCanvasFont
   CheckShown "a font", CanvasFont("plain", "Helvetica", 0), "Helvetica,false,false,12"
   CheckShown "a bold font", CanvasFont("bold", "Helvetica", 0), "Helvetica,true,false,12"
   CheckShown "an italic font", CanvasFont("italic", "Helvetica", 0), "Helvetica,false,true,12"
   CheckShown "a font that is both", CanvasFont("bold italic", "Helvetica", 0), "Helvetica,true,true,12"
   CheckShown "a font of a size", CanvasFont("plain", "Helvetica", 20), "Helvetica,false,false,20"
   CheckShown "a bold font of a size", CanvasFont("bold", "Helvetica", 20), "Helvetica,true,false,20"
   CheckShown "an italic font of a size", CanvasFont("italic", "Helvetica", 20), "Helvetica,false,true,20"
   CheckShown "a font of a size that is both", CanvasFont("bold italic", "Helvetica", 20), "Helvetica,true,true,20"
   CheckShown "a font can be given another name and size, and be made bold", CanvasFontWith("Helvetica", "Courier", true, false, 33), "Courier,true,false,33"
   CheckShown "a font can be made italic", CanvasFontWith("Helvetica", "Courier", false, true, 33), "Courier,false,true,33"
end TestCanvasFont
