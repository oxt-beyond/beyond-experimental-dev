script "CoreGraphicsEffectsGradients"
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

-- What an effect (dropShadow and the others) and a gradient are after a script
-- has given one of their keys a value that is none of its kind. The script gets
-- the error for it, as before; the key got what happened to be in memory, by
-- the platform, the compiler and what had run before.

private command __Make
   create stack "EffectsGradientsTest"
   set the defaultStack to "EffectsGradientsTest"
   create graphic "g"
end __Make

on TestTeardown
   if there is a stack "EffectsGradientsTest" then delete stack "EffectsGradientsTest"
end TestTeardown

-- A value for each key of an effect that the effect does not start with
private function __Effect pEffect
   local tArray
   put "10,20,30" into tArray["color"]
   put "multiply" into tArray["blendMode"]
   put 101 into tArray["opacity"]
   if pEffect is "colorOverlay" then return tArray
   put "gaussian" into tArray["filter"]
   put 11 into tArray["size"]
   put 12 into tArray["spread"]
   if pEffect contains "Shadow" then
      put 13 into tArray["distance"]
      put 14 into tArray["angle"]
   else
      put 15 into tArray["range"]
   end if
   if pEffect is "dropShadow" then put true into tArray["knockOut"]
   if pEffect is "innerGlow" then put "center" into tArray["source"]
   return tArray
end __Effect

private function __Shown pArray
   local tKeys, tShown
   put the keys of pArray into tKeys
   sort lines of tKeys
   repeat for each line tKey in tKeys
      put toLower(tKey) & "=" & toLower(pArray[tKey]) & ";" after tShown
   end repeat
   return tShown
end __Shown

-- What the property of the graphic is after pStatement, and in "result" the
-- number that its error begins with
private function __After pProperty, pStatement, pValue, @rError
   local tArray
   put "none" into rError
   try
      do pStatement
   catch rError
      put item 1 of line 1 of rError into rError
   end try
   do "put the" && pProperty && "of graphic" && quote & "g" & quote && "into tArray"
   return tArray
end __After

constant kEffects = "dropShadow,innerShadow,outerGlow,innerGlow,colorOverlay"

on TestEffectKeyToAWrongValue
   local tRight, tShown, tAfter, tError, tStatement
   __Make
   repeat for each item tEffect in kEffects
      put __Effect(tEffect) into tRight
      do "set the" && tEffect && "of graphic" && quote & "g" & quote && "to tRight"
      do "put the" && tEffect && "of graphic" && quote & "g" & quote && "into tShown"
      TestAssertIs tEffect && "is what it was given", __Shown(tShown), __Shown(tRight)
      repeat for each key tKey in tRight
         put "set the" && tEffect & "[" & quote & tKey & quote & "] of graphic" && \
               quote & "g" & quote && "to pValue" into tStatement
         repeat for each word tValue in "wrong 1,2 -"
            -- What is in memory is another thing the second time
            repeat for each item tTime in "once,again"
               put __After(tEffect, tStatement, tValue, tError) into tAfter
               TestAssert tEffect && tKey && "to" && quote & tValue & quote & "," && tTime & ": error", tError is not "none"
               TestAssertIs tEffect && tKey && "to" && quote & tValue & quote & "," && tTime, __Shown(tAfter), __Shown(tRight)
               get format("%d %s %5.2f", 123456, "abc", 3.14159)
            end repeat
         end repeat
      end repeat
   end repeat
end TestEffectKeyToAWrongValue

-- An array sets the keys it has one after the other, up to the first wrong one
on TestEffectArrayWithAWrongValue
   local tFirst, tArray, tAfter, tError, tOther
   __Make
   repeat for each item tEffect in kEffects
      put __Effect(tEffect) into tFirst
      repeat for each key tWrong in tFirst
         -- (anew each time: the array before it has set the keys that came before
         -- its wrong one, and their order differs from platform to platform)
         do "set the" && tEffect && "of graphic" && quote & "g" & quote && "to tFirst"
         put tFirst into tArray
         put "1,2,3" into tArray["color"]
         put "wrong" into tArray[tWrong]
         put __After(tEffect, "set the" && tEffect && "of graphic" && quote & "g" & quote && "to pValue", \
               tArray, tError) into tAfter
         TestAssert tEffect && "with a wrong" && tWrong & ": error", tError is not "none"
         put empty into tOther
         repeat for each key tKey in tFirst
            if tAfter[tKey] is tFirst[tKey] then next repeat
            if tKey is not tWrong and tAfter[tKey] is tArray[tKey] then next repeat
            put tKey & "=" & tAfter[tKey] & ";" after tOther
         end repeat
         TestAssertIs tEffect && "with a wrong" && tWrong & ": nothing else is in it", tOther, empty
      end repeat
   end repeat
end TestEffectArrayWithAWrongValue

private function __Gradient
   local tArray
   put "linear" into tArray["type"]
   put "good" into tArray["quality"]
   put "true" into tArray["mirror"]
   put "true" into tArray["wrap"]
   put 3 into tArray["repeat"]
   put "0.00000,1,2,3" & return & "1.00000,4,5,6" into tArray["ramp"]
   put "10,20" into tArray["from"]
   put "30,40" into tArray["to"]
   put "50,60" into tArray["via"]
   return tArray
end __Gradient

-- A gradient's mirror and wrap are false after a value that is no boolean, and
-- its repeat is the most it can be after one that is no number, as in LiveCode's
-- versions for Windows. The other keys are what they were.
on TestGradientKeyToAWrongValue
   local tRight, tShown, tAfter, tError, tExpected, tArray
   __Make
   put __Gradient() into tRight
   repeat for each item tGradient in "fillGradient,strokeGradient"
      do "set the" && tGradient && "of graphic" && quote & "g" & quote && "to tRight"
      do "put the" && tGradient && "of graphic" && quote & "g" & quote && "into tShown"
      TestAssertIs tGradient && "is what it was given", __Shown(tShown), __Shown(tRight)
      repeat for each item tKey in "mirror,wrap,repeat"
         put tRight into tExpected
         if tKey is "repeat" then
            put 255 into tExpected[tKey]
         else
            put false into tExpected[tKey]
         end if
         repeat for each word tValue in "wrong 1,2 -"
            repeat for each item tTime in "once,again"
               do "set the" && tGradient && "of graphic" && quote & "g" & quote && "to tRight"
               put __After(tGradient, "set the" && tGradient & "[" & quote & tKey & quote & "] of graphic" && \
                     quote & "g" & quote && "to pValue", tValue, tError) into tAfter
               TestAssert tGradient && tKey && "to" && quote & tValue & quote & "," && tTime & ": error", tError is not "none"
               TestAssertIs tGradient && tKey && "to" && quote & tValue & quote & "," && tTime, __Shown(tAfter), __Shown(tExpected)

               -- In an array: the same, without an error
               do "set the" && tGradient && "of graphic" && quote & "g" & quote && "to tRight"
               put tRight into tArray
               put tValue into tArray[tKey]
               put __After(tGradient, "set the" && tGradient && "of graphic" && quote & "g" & quote && "to pValue", \
                     tArray, tError) into tAfter
               TestAssertIs tGradient && "with" && tKey && quote & tValue & quote & "," && tTime & ": error", tError, "none"
               TestAssertIs tGradient && "with" && tKey && quote & tValue & quote & "," && tTime, __Shown(tAfter), __Shown(tExpected)
               get format("%d %s %5.2f", 123456, "abc", 3.14159)
            end repeat
         end repeat
      end repeat
   end repeat
end TestGradientKeyToAWrongValue
