script "CoreArrayNestedArrays"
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

-- Arrays that are very deep in each other. A script makes them in no time, and each one
-- took a part of the stack when they were compared, or only let go: 100,000 ended the
-- engine. They go and are compared without it now. Encoding, saving and the recursive
-- union still go from array to array, and are an error when there is no room for more.

constant kDeep = 100000

local sFile

on TestTeardown
   if exists(stack "NestedArrays") then
      delete stack "NestedArrays"
   end if
   if sFile is not empty and there is a file sFile then
      delete file sFile
   end if
   put empty into sFile
end TestTeardown

-- pBottom in an array that is in an array ..., pDepth times
private function _Nested pDepth, pBottom
   local tArray, tOuter
   put pBottom into tArray
   repeat pDepth times
      put empty into tOuter
      put tArray into tOuter["x"]
      put tOuter into tArray
   end repeat
   return tArray
end _Nested

-- What is pDepth arrays further down in pArray
private function _Inside pArray, pDepth
   repeat pDepth times
      put pArray["x"] into pArray
   end repeat
   return pArray
end _Inside

private function _Bytes pNumbers
   local tBytes, tNumber
   repeat for each item tNumber in pNumbers
      put numToByte(tNumber) after tBytes
   end repeat
   return tBytes
end _Bytes

private function _Times pBytes, pCount
   local tBytes, tLength
   put pBytes into tBytes
   put pCount * the number of bytes of pBytes into tLength
   repeat while the number of bytes of tBytes < tLength
      put tBytes after tBytes
   end repeat
   return byte 1 to tLength of tBytes
end _Times

----------------------------------------------------------------

on TestTheyGo
   local tArray, tPart, tIndex
   put _Nested(3 * kDeep, "bottom") into tArray
   put tArray["x"]["x"] into tPart
   put empty into tArray
   TestAssert "a part that something else holds stays", \
         tPart["x"]["x"] is an array and _Inside(tPart, 3 * kDeep - 2) is "bottom"
   put 1 into tPart
   TestAssert "and goes when nothing does", tPart is 1

   repeat with tIndex = 1 to 5
      put _Nested(kDeep / 5, tIndex) into tArray[tIndex]
      put tIndex into tArray["also" & tIndex]
   end repeat
   delete variable tArray[3]
   TestAssert "one of several goes", the number of elements of tArray is 9
   TestAssert "the ones beside it stay", _Inside(tArray[4], kDeep / 5) is 4
   put empty into tArray
   TestAssert "they all go", tArray is empty
end TestTheyGo

on TestCompare
   local tArray, tOther
   put _Nested(kDeep, "bottom") into tArray
   put _Nested(kDeep, "BOTTOM") into tOther
   TestAssert "the same", tArray is tOther
   set the caseSensitive to true
   TestAssert "not when the case counts", tArray is not tOther
   set the caseSensitive to false
   put _Nested(kDeep, "ground") into tOther
   TestAssert "something else at the bottom", tArray is not tOther
   put _Nested(kDeep - 1, "bottom") into tOther
   TestAssert "one less", tArray is not tOther
   put _Nested(kDeep, "bottom") into tOther
   put 1 into tOther["x"]["x"]["y"]
   TestAssert "one key more near the top", tArray is not tOther
   put 1 into tArray["x"]["x"]["y"]
   TestAssert "in both", tArray is tOther
end TestCompare

-- What is equal does not depend on how deep it is
on TestCompareAsAtTheTop
   local tPairs, tPair, tOne, tOther
   put "1,1.0;1,2;a,A;1,true;1e2,100;01,1;,0;a,b" into tPairs
   repeat for each line tPair in replaceText(tPairs, ";", return)
      put item 1 of tPair into tOne["x"]
      put item 2 of tPair into tOther["x"]
      TestAssert "are they equal:" && tPair, (tOne is tOther) is \
            (_Nested(300, item 1 of tPair) is _Nested(300, item 2 of tPair))
   end repeat
end TestCompareAsAtTheTop

on TestChangeACopy
   local tArray, tCopy
   put _Nested(kDeep, "bottom") into tArray
   put tArray into tCopy
   put 1 into tCopy["y"]
   put 2 into tCopy["x"]["x"]["z"]
   TestAssert "the copy", tCopy["y"] is 1 and tCopy["x"]["x"]["z"] is 2 and \
         _Inside(tCopy, kDeep) is "bottom"
   TestAssert "the first one stays as it was", \
         the keys of tArray is "x" and the keys of tArray["x"]["x"] is "x"
   delete variable tCopy["x"]["x"]["x"]
   TestAssert "and when a part of the copy goes", _Inside(tArray, kDeep) is "bottom"
end TestChangeACopy

-- An array can say where a value is in another one: the keys to go by, one after the other
on TestAPathOfVeryManyKeys
   local tPath, tArray, tCopy, tIndex
   repeat with tIndex = 1 to 3 * kDeep
      put "x" into tPath[tIndex]
   end repeat
   put 7 into tArray[tPath]
   TestAssert "a value there", tArray[tPath] is 7 and _Inside(tArray, 3 * kDeep) is 7
   put tArray into tCopy
   TestAssert "a copy", tCopy is tArray
   add 1 to tCopy[tPath]
   TestAssert "another value there in the copy", tCopy[tPath] is 8 and tArray[tPath] is 7
   delete variable tCopy[tPath]
   TestAssert "none there in the copy", tCopy[tPath] is empty and tArray[tPath] is 7
end TestAPathOfVeryManyKeys

-- A part of it can be a list of keys again
on TestAPathInAPath
   local tPath, tOuter, tArray, tDepth, tError
   put "b" into tPath[1]
   put "c" into tPath[2][1]
   put "d" into tPath[2][2]
   put "a" into tOuter[1]
   put tPath into tOuter[2]
   put "e" into tOuter[3]
   put 7 into tArray[tOuter]
   TestAssert "the keys in their order", tArray["a"]["b"]["c"]["d"]["e"] is 7 and tArray[tOuter] is 7

   repeat for each item tDepth in 1000 & comma & 3 * kDeep
      put "k" into tPath
      repeat tDepth times
         put empty into tOuter
         put tPath into tOuter[1]
         put tOuter into tPath
      end repeat
      put empty into tArray
      put empty into tError
      try
         put 7 into tArray[tPath]
      catch tError
      end try
      TestAssert "with" && tDepth && "in each other the value is there, or it is an error", \
            (tArray["k"] is 7 and tError is empty) or (tArray is empty and tError is not empty)
      if tDepth is 1000 then
         TestAssert "there is room for a thousand", tArray["k"] is 7
      end if
   end repeat
end TestAPathInAPath

on TestInACustomProperty
   local tArray
   put _Nested(3 * kDeep, "bottom") into tArray
   create invisible stack "NestedArrays"
   set the uDeep of stack "NestedArrays" to tArray
   TestAssert "it comes back", the uDeep of stack "NestedArrays" is tArray
   set the uDeep of stack "NestedArrays" to 1
   TestAssert "it goes", the uDeep of stack "NestedArrays" is 1
   set the uDeep of stack "NestedArrays" to tArray
   delete stack "NestedArrays"
   TestAssert "it goes with its stack", _Inside(tArray, 3 * kDeep) is "bottom"
end TestInACustomProperty

on TestEncode
   local tArray, tVersion, tBytes, tError
   repeat for each item tVersion in "6.0,7.0"
      put _Nested(1000, "bottom") into tArray
      TestAssert "format" && tVersion & ": 1,000", arrayDecode(arrayEncode(tArray, tVersion)) is tArray
      put _Nested(kDeep, "bottom") into tArray
      put empty into tBytes
      put empty into tError
      try
         put arrayDecode(arrayEncode(tArray, tVersion)) into tBytes
      catch tError
      end try
      TestAssert "format" && tVersion & ": more, or an error", tError is not empty or tBytes is tArray
      TestAssert "format" && tVersion & ": the array stays", _Inside(tArray, kDeep) is "bottom"
   end repeat
end TestEncode

-- What is no array at all can look like very many of them
on TestDecodeMadeUpBytes
   local tBytes, tArray, tError, tFormat
   put _Bytes(6) & _Times(_Bytes("13,0,0,0,1,0,1,107"), 3 * kDeep) & _Bytes(0) into tBytes["7.0"]
   put _Bytes(5) & _Times(_Bytes("0,0,0,1,5,0,0,0,0,107,0"), 3 * kDeep) & _Bytes(0) into tBytes["6.0"]
   repeat for each item tFormat in "6.0,7.0"
      put empty into tArray
      put empty into tError
      try
         put arrayDecode(tBytes[tFormat]) into tArray
      catch tError
      end try
      TestAssert "format" && tFormat & ": an array or an error", tError is not empty or tArray is an array
   end repeat
end TestDecodeMadeUpBytes

on TestUnionAndIntersect
   local tLeft, tRight, tArray, tError
   put "a" into tLeft["one"]
   put "b" into tRight["two"]
   put _Nested(1000, tLeft) into tArray
   union tArray with _Nested(1000, tRight) recursively
   put _Inside(tArray, 1000) into tArray
   TestAssert "union", tArray["one"] is "a" and tArray["two"] is "b"

   put "a" into tRight["one"]
   put _Nested(1000, tRight) into tArray
   intersect tArray with _Nested(1000, tLeft) recursively
   put _Inside(tArray, 1000) into tArray
   TestAssert "intersect", the keys of tArray is "one"

   put _Nested(kDeep, tLeft) into tArray
   try
      union tArray with _Nested(kDeep, tRight) recursively
   catch tError
   end try
   TestAssert "a deeper union, or an error", \
         tError is not empty or the number of elements of _Inside(tArray, kDeep) is 2
   put empty into tError
   put _Nested(kDeep, tRight) into tArray
   try
      intersect tArray with _Nested(kDeep, tLeft) recursively
   catch tError
   end try
   TestAssert "a deeper intersect, or an error", \
         tError is not empty or the keys of _Inside(tArray, kDeep) is "one"
end TestUnionAndIntersect

----------------------------------------------------------------
-- In a stack's file
----------------------------------------------------------------

private command _Save pFormat
   if pFormat is "newest" then
      save stack "NestedArrays" as sFile with newest format
   else
      save stack "NestedArrays" as sFile with format pFormat
   end if
   return the result
end _Save

on TestSave
   local tArray, tFormat, tResult
   put the tempName into sFile
   repeat for each item tFormat in "5.5,7.0,8.0,newest"
      create invisible stack "NestedArrays"
      put _Nested(1000, "bottom") into tArray
      set the uDeep of stack "NestedArrays" to tArray
      _Save tFormat
      TestAssert "format" && tFormat & ": saved", the result is empty
      delete stack "NestedArrays"
      TestAssert "format" && tFormat & ": it comes back", the uDeep of stack sFile is tArray

      -- Too many are an error, and what was saved before stays
      put _Nested(2 * kDeep, "bottom") into tArray
      set the uDeep of stack "NestedArrays" to tArray
      _Save tFormat
      put the result into tResult
      delete stack "NestedArrays"
      if tResult is empty then
         TestAssert "format" && tFormat & ": more are saved too", the uDeep of stack sFile is tArray
      else
         TestAssert "format" && tFormat & ": or are an error, and the file stays as it was", \
               the uDeep of stack sFile is _Nested(1000, "bottom")
      end if
      delete stack "NestedArrays"
      delete file sFile
   end repeat
end TestSave

----------------------------------------------------------------
-- The format of arrays before 7.0
----------------------------------------------------------------

-- An element with no value gave an empty text away that it did not hold, so that a few of
-- them ended the engine some time later
on TestOldFormatElementsWithoutAValue
   local tBytes, tArray
   put _Bytes("5,0,0,0,1") & _Times(_Bytes("1,0,0,0,2,107,0"), 1000) & _Bytes(0) into tBytes
   repeat 20 times
      put arrayDecode(tBytes) into tArray
      TestAssert "a key with an empty value", the keys of tArray is "k" and tArray["k"] is empty
      put empty into tArray
   end repeat
   TestAssert "an empty text is still one", char 2 to 1 of "abc" is empty and the length of "" is 0
end TestOldFormatElementsWithoutAValue

-- A text says how long it is, and there can be fewer bytes than that
on TestOldFormatTextThatIsCutOff
   local tBytes, tArray, tError, tLength
   repeat for each line tLength in "0,0,0,9" & return & "0,1,0,0" & return & \
         "127,255,255,255" & return & "255,255,255,255"
      put _Bytes("5,0,0,0,1,2") & _Bytes(tLength) & _Bytes("107,0") & "abc" into tBytes
      put empty into tError
      put empty into tArray
      try
         put arrayDecode(tBytes) into tArray
      catch tError
      end try
      TestAssert "a length of" && tLength, tError is not empty or tArray is empty or \
            the keys of tArray is "k"
   end repeat
end TestOldFormatTextThatIsCutOff
