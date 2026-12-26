script "CoreGraphicsNewGradients"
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

-- The fillGradient and the strokeGradient of a graphic that has none yet, set
-- one element at a time.

private command _MakeGraphic
   create stack "NewGradients"
   set the defaultStack to "NewGradients"
   create graphic "shape"
   set the style of graphic "shape" to "rectangle"
   set the rect of graphic "shape" to 0, 0, 80, 40
end _MakeGraphic

on TestTearDown
   if there is a stack "NewGradients" then
      delete stack "NewGradients"
   end if
end TestTearDown

command _TestSetAPoint pElement
   set the fillGradient[pElement] of graphic "shape" of stack "NewGradients" to "not a point"
end _TestSetAPoint

command _TestSetAStrokePoint pElement
   set the strokeGradient[pElement] of graphic "shape" of stack "NewGradients" to "not a point"
end _TestSetAStrokePoint

-- (the engine ended here when the graphic had no gradient)
on TestNewGradientWithABadPoint
   local tElement
   repeat for each item tElement in "from,to,via"
      _MakeGraphic
      TestAssertThrow "a fill's" && tElement, "_TestSetAPoint", \
            the long id of me, "EE_PROPERTY_CANTSETOBJECT", tElement
      TestAssertThrow "a stroke's" && tElement, "_TestSetAStrokePoint", \
            the long id of me, "EE_PROPERTY_CANTSETOBJECT", tElement

      set the fillGradient["type"] of graphic "shape" to "radial"
      set the fillGradient[tElement] of graphic "shape" to "3,4"
      TestAssertThrow "a fill's" && tElement && "when there is a gradient", "_TestSetAPoint", \
            the long id of me, "EE_PROPERTY_CANTSETOBJECT", tElement
      TestAssertIs "the point it had stays", the fillGradient[tElement] of graphic "shape", "3,4"
      TestAssertIs "and its type", the fillGradient["type"] of graphic "shape", "radial"
      delete stack "NewGradients"
   end repeat
end TestNewGradientWithABadPoint

on TestNewGradientPoints
   _MakeGraphic
   set the fillGradient["from"] of graphic "shape" to "3,4"
   TestAssertIs "from", the fillGradient["from"] of graphic "shape", "3,4"
   TestAssertIs "to", the fillGradient["to"] of graphic "shape", "70,20"
   TestAssertIs "via", the fillGradient["via"] of graphic "shape", "40,35"
   TestAssertIs "type", the fillGradient["type"] of graphic "shape", "linear"
end TestNewGradientPoints

-- (the second color was never set: it was what was in memory there)
on TestNewGradientColors
   local tIndex, tRamps
   _MakeGraphic
   repeat with tIndex = 1 to 20
      set the fillGradient of graphic "shape" to empty
      set the fillGradient["type"] of graphic "shape" to "linear"
      put the fillGradient["ramp"] of graphic "shape" into tRamps[the fillGradient["ramp"] of graphic "shape"]
      set the strokeGradient of graphic "shape" to empty
      set the strokeGradient["type"] of graphic "shape" to "radial"
      put the strokeGradient["ramp"] of graphic "shape" into tRamps[the strokeGradient["ramp"] of graphic "shape"]
   end repeat
   TestAssertIs "from white to black each time", the keys of tRamps, \
         "0.00000,255,255,255" & return & "1.00000,0,0,0"
end TestNewGradientColors
