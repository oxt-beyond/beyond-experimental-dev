script "CoreArray"
-- Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
-- (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
-- Seth Morrow (2026); its Git history and CHANGELOG.md say what changed.

/*
Copyright (C) 2015 LiveCode Ltd.

This file is part of LiveCode.

LiveCode is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

LiveCode is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with LiveCode.  If not see <http://www.gnu.org/licenses/>.  */

constant kNumericKeys = "1,42,51,72,89"
constant kSequenceKeys = "1,2,3,4,5"

constant kStringArray = "string"
constant kNumericArray = "numeric"
constant kSequenceArray = "sequence"

local sSequenceTemplate
local sStringTemplate
local sNumericTemplate

private function __stringTemplate
   if sStringTemplate is empty then
      local tValues, tKeys
      
      put testArrayData("stringValues") into tValues
      put testArrayData("stringKeys") into tKeys
      
      repeat with x = 1 to 5
         put item x of tValues into sStringTemplate[item x of tKeys]
      end repeat
   end if
   
   return sStringTemplate
end __stringTemplate

private function __sequenceTemplate
   if sSequenceTemplate is empty then
      local tValues
      
      put testArrayData("stringValues") into tValues
      
      repeat with x = 1 to 5
         put item x of tValues into sSequenceTemplate[item x of kSequenceKeys]
      end repeat
   end if
   
   return sSequenceTemplate
end __sequenceTemplate

private function __numericTemplate
   if sNumericTemplate is empty then
      local tValues
      
      put testArrayData("stringValues") into tValues
      
      repeat with x = 1 to 5
         put item x of tValues into sNumericTemplate[item x of kNumericKeys]
      end repeat
   end if
   
   return sNumericTemplate
end __numericTemplate

private function __keysAreEqual pLeftKeys, pRightKeys
   sort pLeftKeys
   sort pRightKeys
   
   return pLeftKeys is pRightKeys
end __keysAreEqual

private function __keysForArray pArrayType
   if pArrayType is kStringArray then
      return testArrayData("stringKeys")
   else if pArrayType is kNUmericArray then
      return kNumericKeys
   else
      return kSequenceKeys
   end if
end __keysForArray

on TestExtents
   local  tSequenceKeys, tStringKeys, tNumericKeys
   put __keysForArray(kStringArray) into tStringKeys
   put __keysForArray(kSequenceArray) into tSequenceKeys
   put __keysForArray(kNumericArray) into tNumericKeys
   
   TestAssert "Extents of non-array", the extents of empty is empty
   TestAssert "Extents of string array",  the extents of __stringTemplate() is empty
   TestAssert "Extents of sequence array", the extents of __sequenceTemplate() is (item 1 of tSequenceKeys, item -1 of tSequenceKeys)
   TestAssert "Extents of numeric array", the extents of __numericTemplate() is (item 1 of tNumericKeys, item -1 of tNumericKeys)
   
   // Get the extents with dimensions
   local tDimensionalArray
   repeat with x = 1 to 5
      local tKey
      put item x of tSequenceKeys, item x of tNumericKeys into tKey
      put "value" into tDimensionalArray[tKey]
   end repeat
   
   local tExpectedExtents
   put item 1 of tSequenceKeys, item -1 of tSequenceKeys & LF & \
         item 1 of tNumericKeys, item -1 of tNumericKeys into tExpectedExtents
   
   TestAssert "Extents of dimensional arrays", the extents of tDimensionalArray is tExpectedExtents
end TestExtents

on TestExtentsDecimal
   local tArray
   repeat with i=1 to 5
      put "true" into tArray[i]
   end repeat
   put "false" into tArray[1.0]
   
   -- LiveCode bug 21476: the extents of an array with a key that is not a
   -- whole number ("1.0" here, pi below) should be empty, but the extents
   -- leave that key out. OXT-Beyond keeps the result old scripts get, so
   -- this checks it (it was an expected failure).
   TestAssert "Extents of array with a decimal key leave the key out (bug 21476)", the extents of tArray is "1,5"
   
   delete variable tArray[1.0]
   local tSequenceKeys
   put __keysForArray(kSequenceArray) into tSequenceKeys
   TestAssert "Extents of array without a decimal key", the extents of tArray is (item 1 of tSequenceKeys, item -1 of tSequenceKeys)
   
   put "false" into tArray[pi]
   TestAssert "Extents of array with another decimal key leave the key out (bug 21476)", the extents of tArray is "1,5"
   
end TestExtentsDecimal

on __testIsAmong pUseIsAmong
   local tArray, tKeyList, tKeys
   
   put __keysForArray(kStringArray) into tKeys
   
   repeat for each item tKey in tKeys
      put tKey & LF after tKeyList
      put "value" into tArray[tKey]
   end repeat
   delete the last character of tKeyList
   
   local tMethodUsed
   if pUseIsAmong then
      put "is among" into tMethodused
   else
      put "is not among" into tMethodUsed
   end if
   
   local tSuccess
   put true into tSuccess
   repeat for each line tKey in tKeyList
      local tIsNotAmong
      if pUseIsAmong then
         put not (tKey is among the keys tArray) into tIsNotAmong
      else
         put tKey is not among the keys of tArray into tIsNotAmong
      end if
      
      if tIsNotAmong then
         put false into tSuccess
         exit repeat
      end if
   end repeat
   
   TestAssert "Every key is among the keys - using" & tMethodUsed, tSuccess
   
   // Test with a key that does not belong in the array keys
   local tInvalidKey
   put "not a valid key name" into tInvalidKey
   if pUseIsAmong then
      put not(tInvalidKey is among the keys of tArray) into tSuccess
   else
      put tInvalidKey is not among the keys of tArray into tSuccess
   end if
   
   TestAssert "Non-existing key is not among the keys - " & tMethodUsed, tSuccess
end __testIsAmong

on TestIsAmongTheKeys
   __testIsAmong true
end TestIsAmongTheKeys

on TestIsNotAmongTheKeys
   __testIsAmong false
end TestIsNotAmongTheKeys

on TestKeys
   local tKeyList, tArray
   repeat for each item tKey in __keysForArray(kStringArray)
      put "value" into tArray[tKey]
      put tKey & LF after tKeyList
   end repeat
   delete last char of tKeyList
   
   local tArrayKeys
   put the keys of tArray into tArrayKeys
   
   sort tArrayKeys
   sort tKeyList
   
   TestAssert "the keys return all the keys", tArrayKeys is tKeyList
end TestKeys

on TestMatrixMultiply
   local tArray1, tArray2, tArrayResult
   
   put 1 into tArray1[1,1]
   put 2 into tArray1[1,2]
   put 3 into tArray1[2,1]
   put 4 into tArray1[2,2]
   
   put 5 into tArray2[1,1]
   put 6 into tArray2[1,2]
   put 7 into tArray2[2,1]
   put 8 into tArray2[2,2]
   
   put 19 into tArrayResult[1,1]
   put 22 into tArrayResult[1,2]
   put 43 into tArrayResult[2,1]
   put 50 into tArrayResult[2,2]
   
   // Check that nothing changed in the params, and that the result is right
   local tArray1Copy, tArray2Copy, tMultiplied
   put tArray1 into tArray1Copy
   put tArray2 into tArray2Copy
   put matrixMultiply(tArray1,tArray2) into tMultiplied
   
   TestAssert "Matrix Multiply", tMultiplied is tArrayResult and tArray1 is tArray1Copy and tArray2 is tArray2Copy
end TestMatrixMultiply


on TestMatrixTranspose
   local tArray1, tArray2
   
   put 1 into tArray1[1,1]
   put 2 into tArray1[1,2]
   put 3 into tArray1[2,1]
   put 4 into tArray1[2,2]
   
   put 1 into tArray2[1,1]
   put 2 into tArray2[2,1]
   put 3 into tArray2[1,2]
   put 4 into tArray2[2,2]
   
   // Check that nothing changed in the param, and that the result is right
   local tArray1Copy, tTransposed
   put tArray1 into tArray1Copy
   put transpose(tArray1) into tTransposed
   
   TestAssert "transpose", tTransposed is tArray2 and tArray1 is tArray1Copy
end TestMatrixTranspose

private command __encodeDecodeArray pArray
   local  tEncodedArray, tDecodedArray
   put arrayEncode(pArray) into tEncodedArray
   put arrayDecode(tEncodedArray) into tDecodedArray
   
   TestAssert merge("[[pArrayType]] encoding / decoding"), tDecodedArray is pArray
end __encodeDecodeArray

private command __encodeDecodeArrayType pArrayType
   local tArray, tKeys, tValues
   
   put __keysForArray(pArrayType) into tKeys
   put testArrayData("stringValues") into tValues
   
   // Fill up the array
   repeat with x = 1 to the number of items in tKeys
      put item x of tValues into tArray[item x of tKeys]
   end repeat
   
   __encodeDecodeArray tArray
end __encodeDecodeArrayType


on TestEncodeDecode
   __encodeDecodeArrayType kStringArray
   __encodeDecodeArrayType kNumericArray
   __encodeDecodeArrayType kSequenceArray
   
   local tEmptyArray
   put 1 into tEmptyArray[1]
   delete local tEmptyArray[1]
   
   __encodeDecodeArray tEmptyArray
end TestEncodeDecode

-- OXT-Beyond: arrayEncode with a version before 7.0 writes a key with a
-- character that has no native form as "?" (those versions keep text
-- native). It changed the key itself, which every array with it shares:
-- the script's own array then had "?" keys, and its key found nothing.
on TestLegacyEncodeKeepsTheKeys
   local tArray, tCopy, tDecoded
   put "v" into tArray[numToCodepoint(26412)]
   put "w" into tArray["n"][numToCodepoint(26085)]
   put tArray into tCopy
   put arrayDecode(arrayEncode(tArray, "6.0")) into tDecoded
   TestAssert "the array keeps its key", tArray[numToCodepoint(26412)] is "v"
   TestAssert "and the key of the array in it", tArray["n"][numToCodepoint(26085)] is "w"
   TestAssert "a copy of it keeps them", \
         tCopy[numToCodepoint(26412)] is "v" and tCopy["n"][numToCodepoint(26085)] is "w"
   TestAssert "the keys encoded are ?, as before", tDecoded["?"] is "v" and tDecoded["n"]["?"] is "w"
   TestAssert "the 7.0 format keeps them", arrayDecode(arrayEncode(tArray)) is tCopy
end TestLegacyEncodeKeepsTheKeys

-- What arrayDecode makes of bytes for a value of each kind that is no array:
-- arrayEncode makes none of these, damage or another program can
private function __bytesForNoArray pKind
   local tText
   put numToByte(0) & numToByte(4) & "text" into tText
   switch pKind
      case "nothing"
         return numToByte(6) & numToByte(0)
      case "false"
         return numToByte(6) & numToByte(1)
      case "true"
         return numToByte(6) & numToByte(2)
      case "integer"
         return numToByte(6) & numToByte(3) & numToByte(0) & numToByte(0) & numToByte(1) & numToByte(2)
      case "real"
         return numToByte(6) & numToByte(4) & numToByte(0) & numToByte(0) & numToByte(0) & \
               numToByte(0) & numToByte(0) & numToByte(0) & numToByte(248) & numToByte(63)
      case "name"
         return numToByte(6) & numToByte(6) & tText
      case "no name"
         return numToByte(6) & numToByte(5)
      case "text"
         return numToByte(6) & numToByte(8) & tText
      case "no text"
         return numToByte(6) & numToByte(7)
      case "bytes"
         return numToByte(6) & numToByte(10) & numToByte(0) & numToByte(0) & numToByte(0) & numToByte(4) & "data"
      case "no bytes"
         return numToByte(6) & numToByte(9)
   end switch
end __bytesForNoArray

-- OXT-Beyond: "the keys of arrayDecode(tBytes)" and "is among the keys of"
-- went through such a value as if it were an array, and could end the
-- engine (LiveCode's too). It has no keys, as when it is in a variable.
on TestDecodeWhatIsNoArray
   local tKind, tBytes, tValue, tExpected
   put "" into tExpected["nothing"]
   put "false" into tExpected["false"]
   put "true" into tExpected["true"]
   put "258" into tExpected["integer"]
   put "1.5" into tExpected["real"]
   put "text" into tExpected["name"]
   put "" into tExpected["no name"]
   put "text" into tExpected["text"]
   put "" into tExpected["no text"]
   put "data" into tExpected["bytes"]
   put "" into tExpected["no bytes"]
   repeat for each key tKind in tExpected
      put __bytesForNoArray(tKind) into tBytes
      TestAssert tKind & ": the keys", the keys of arrayDecode(tBytes) is empty
      TestAssert tKind & ": is among the keys", "text" is not among the keys of arrayDecode(tBytes)
      TestAssert tKind & ": is an array", arrayDecode(tBytes) is not an array
      put arrayDecode(tBytes) into tValue
      TestAssert tKind & ": in a variable", tValue is tExpected[tKind] and tValue is not an array
      TestAssert tKind & ": the keys of the variable", the keys of tValue is empty
   end repeat
end TestDecodeWhatIsNoArray

private command __decodePart pBytes
   get arrayDecode(pBytes)
end __decodePart

-- Bytes that end early are an error, wherever that is
on TestDecodePartOfAnArray
   local tArray, tBytes, tVersion, i, tDecoded, tError
   put "one" into tArray[1]
   put 2.5 into tArray["in"]["number"]
   put true into tArray["in"]["yes"]
   repeat for each item tVersion in "6.0,7.0"
      put arrayEncode(tArray, tVersion) into tBytes
      put empty into tDecoded
      repeat with i = 0 to the number of bytes of tBytes - 1
         put empty into tError
         try
            __decodePart byte 1 to i of tBytes
         catch tError
         end try
         if tError is empty then
            put i & comma after tDecoded
         end if
      end repeat
      TestDiagnostic tVersion && "of" && the number of bytes of tBytes & ":" && tDecoded
      TestAssert "version" && tVersion && "is an error when it ends early", tDecoded is empty
      get arrayDecode(tBytes)
      TestAssert "version" && tVersion && "is whole", it[1] is "one" and it["in"]["number"] is 2.5
   end repeat
end TestDecodePartOfAnArray

-- OXT-Beyond: a number too large for a 32-bit index, computed (so held as
-- a number, not as text), keys an array by its text on every platform.
-- The web engine once made every such key "2147483647", which broke the
-- Geometry Manager's cache of revUniqueIDs (the milliseconds) there.
on TestLargeComputedNumericKeys
   local tArray, tNumber, tKeys
   put 1792873706500 into tNumber
   add 1 to tNumber
   put "a" into tArray[tNumber]
   add 1 to tNumber
   put "b" into tArray[tNumber]
   put the keys of tArray into tKeys
   sort lines of tKeys
   TestAssert "large computed keys stay distinct", tKeys is "1792873706501" & return & "1792873706502"
   TestAssert "large computed key looks up as text", tArray["1792873706502"] is "b"

   delete variable tArray
   put the milliseconds into tNumber
   put "now" into tArray[tNumber]
   TestAssert "the milliseconds as a key", the keys of tArray is tNumber

   delete variable tArray
   put -2147483648 into tNumber
   subtract 5 from tNumber
   put "low" into tArray[tNumber]
   TestAssert "large negative computed key", the keys of tArray is "-2147483653"

   -- the edges of the 32-bit range still key as before
   delete variable tArray
   put 2147483646 into tNumber
   add 1 to tNumber
   put "max" into tArray[tNumber]
   add 1 to tNumber
   put "over" into tArray[tNumber]
   put the keys of tArray into tKeys
   sort lines of tKeys numeric
   TestAssert "the 32-bit edge keys", tKeys is "2147483647" & return & "2147483648"
end TestLargeComputedNumericKeys

-- The key was not found when the text that asked for it had had a special
-- character before, and a second one was made with the same text
on TestKeyWithAMicroSign
   local tKey, tHeld, tArray
   put "5 " & numToCodepoint(0xB5) & "m" into tKey
   put tKey & numToCodepoint(0x3C0) into tHeld
   delete the last char of tHeld
   TestAssert "both texts are the same", tHeld is tKey
   put "plain" into tArray[tKey]
   TestAssertIs "found after a special character", tArray[tHeld], "plain"
   TestAssert "among the keys after a special character", tHeld is among the keys of tArray
   put "other" into tArray[tHeld]
   TestAssertIs "still one key", the number of elements of tArray, 1
   TestAssertIs "its new value", tArray[tKey], "other"
   delete variable tArray[tHeld]
   TestAssertIs "deleted after a special character", the number of elements of tArray, 0
end TestKeyWithAMicroSign
