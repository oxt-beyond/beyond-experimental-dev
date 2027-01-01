script "CoreEngineLcbDamaged"
/*
Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT
ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

/*
A compiled extension (a module.lcm file) that is damaged is refused when it is loaded. Its parts
refer to each other by their numbers, and so does its code: a wrong one could end the engine when
the extension was loaded or used.
*/

constant kDamaged = "com.livecode.lcs_tests.core.engine_lcb.damaged"

local sWhole

on TestSetup
   TestSkipIfNot "lcb"

   put url ("binfile:" & TestGetBuiltBytecodeFile("_damaged")) into sWhole
end TestSetup

on TestTeardown
   if kDamaged is among the lines of the loadedExtensions then unload extension kDamaged
end TestTeardown

-- What loading it says, without the names in it
private function _TryLoad pBytes
   local tBefore, tResult
   put the loadedExtensions into tBefore
   load extension from data pBytes
   put line 1 of the result into tResult

   repeat for each line tExtension in the loadedExtensions
      -- (Its name may be damaged, too)
      if tExtension is not among the lines of tBefore then unload extension tExtension
   end repeat

   if tResult is empty then return "loaded"
   repeat for each item tKnown in "malformed bytecode,error reading module,refers to itself"
      if tKnown is in tResult then return tKnown
   end repeat
   return "another reason"
end _TryLoad

private command _AssertWholeIsGood
   load extension from data sWhole
   TestAssertIs "the whole one is loaded", the result, empty
   TestAssertIs "the whole one works", TestDamagedCount(6), "13,text,6,3"
end _AssertWholeIsGood

on TestOneByteChanged
   local tResults
   repeat with tAt = 1 to the number of bytes in sWhole
      local tOld, tDamaged
      put byteToNum(byte tAt of sWhole) into tOld
      repeat for each item tNew in ("0,255," & (tOld + 1) & "," & (tOld + 128))
         put sWhole into tDamaged
         put numToByte(tNew mod 256) into byte tAt of tDamaged
         add 1 to tResults[_TryLoad(tDamaged)]
      end repeat
   end repeat

   repeat for each key tKey in tResults
      TestDiagnostic tResults[tKey] && tKey
   end repeat
   TestAssert "some are refused for their parts", tResults["error reading module"] > 0
   TestAssert "some are refused for their code", tResults["malformed bytecode"] > 0
   TestAssert "some are refused for a type that leads to itself", tResults["refers to itself"] > 0
   _AssertWholeIsGood
end TestOneByteChanged

-- A type where a value is. Nothing could tell of what type it was, and code that had it could end
-- the engine.
on TestATypeIsNoValue
   -- (the "true" of kDamagedValues, by itself and in the list: one byte says that it is that. The
   -- next text begins with its own, and with how long it is)
   local tFound, tAt, tCount
   put "before" & numToByte(1) & numToByte(13) & numToByte(5) & "after" into tFound
   repeat forever
      put byteOffset(tFound, sWhole, tAt) into tCount
      if tCount is 0 then exit repeat
      add tCount to tAt
      -- the types that are one byte
      repeat with tType = 20 to 28
         local tDamaged
         put sWhole into tDamaged
         put numToByte(tType) into byte tAt + 6 of tDamaged
         TestAssertIs "type" && tType && "at" && tAt, _TryLoad(tDamaged), "error reading module"
      end repeat
   end repeat
   TestAssert "the values are in the file", tAt > 0
   _AssertWholeIsGood
end TestATypeIsNoValue

on TestTheEndIsMissing
   local tResults
   repeat with tCount = 0 to the number of bytes in sWhole - 1
      add 1 to tResults[_TryLoad(byte 1 to tCount of sWhole)]
   end repeat
   TestAssertIs "none is loaded", tResults["loaded"], empty
   _AssertWholeIsGood
end TestTheEndIsMissing
