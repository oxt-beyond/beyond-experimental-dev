script "CoreInterfaceNumberProperties"
/*
Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond, a fork of LiveCode Community.

LiveCode is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

LiveCode is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with LiveCode.  If not see <http://www.gnu.org/licenses/>.  */

-- Properties that are a small whole number: what a script gets when it sets
-- one to a value that is no number, or to one that does not fit. The error
-- begins with "453" (not a number), then "449" (cannot set it) and the rest,
-- and the property is what it was. For a value that is no number, whether
-- the 453 was there was decided by what happened to be in memory, and so by
-- the compiler: 32-bit Windows versions had it, 64-bit ones by their
-- compiler, and Linux versions for some properties.

private command __Make
   create stack "NumberPropertiesTest"
   set the defaultStack to "NumberPropertiesTest"
   create button "b"
   create graphic "g"
   create image "i"
   create field "f"
   set the text of field "f" to "one two three"
end __Make

on TestTeardown
   if there is a stack "NumberPropertiesTest" then delete stack "NumberPropertiesTest"
end TestTeardown

-- The numbers of an error's first two lines
private function __ErrorsOf pError
   return item 1 of line 1 of pError & comma & item 1 of line 2 of pError
end __ErrorsOf

private command __TryWrong pProperty, pTarget, pValues
   local tBefore, tAfter, tError
   do "put the" && pProperty && "of" && pTarget && "into tBefore"
   repeat for each item tValue in pValues
      put "none" into tError
      try
         do "set the" && pProperty && "of" && pTarget && "to tValue"
      catch tError
         put __ErrorsOf(tError) into tError
      end try
      TestAssertIs pProperty && "of" && pTarget && "to" && quote & tValue & quote, tError, "453,449"
   end repeat
   do "put the" && pProperty && "of" && pTarget && "into tAfter"
   TestAssertIs pProperty && "of" && pTarget && "is what it was", tAfter, tBefore
end __TryWrong

on TestObjectPropertiesThatAreNoNumber
   __Make
   -- (a whole number from 0 to 65535, one from -32768 to 32767, and the same
   -- where empty is allowed too)
   repeat for each item tProperty in "blendLevel,borderWidth,width,height,left,top,right,bottom,shadowOffset,leftMargin,textSize,textHeight,menuLines"
      __TryWrong tProperty, "button 1", "big,a b,-,1.5x,true"
   end repeat
   repeat for each item tProperty in "arrowSize,startAngle,arcAngle,polySides,lineSize"
      __TryWrong tProperty, "graphic 1", "big,a b,-,1.5x,true"
   end repeat
   __TryWrong "xHot", "image 1", "big,a b,-,1.5x,true"
   __TryWrong "firstIndent", "field 1", "big,a b,-,1.5x,true"
end TestObjectPropertiesThatAreNoNumber

on TestTextPropertiesThatAreNoNumber
   __Make
   repeat for each item tProperty in "textSize,textShift,firstIndent,leftIndent,rightIndent,spaceAbove,spaceBelow,listIndent,listIndex,borderWidth,padding"
      __TryWrong tProperty, "char 1 to 3 of field 1", "big,a b,-,1.5x,true"
      __TryWrong tProperty, "line 1 of field 1", "big,a b,-,1.5x,true"
   end repeat
end TestTextPropertiesThatAreNoNumber
