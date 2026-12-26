script "CoreChunksContainerErrors"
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

-- A part of an array's element whose key has a mistake in it, such as
-- "last line of tArray[1 / 0]". There is no text then in which the line could be
-- looked for, so the statement ends with the error of the key. The engine looked
-- all the same, in whatever the memory held, and most often crashed: OXT-Beyond
-- 0.2.9 with 288 of 2,448 statements like the ones here, LiveCode 9.6.3 with 92.

function chunkErrorsKey
   throw "from the key"
end chunkErrorsKey

function chunkErrorsNumber
   return 1
end chunkErrorsNumber

private function _Chunks
   local tChunks
   repeat for each item tKind in "line,item,word,trueWord,sentence,paragraph,token,char,codepoint,codeunit,byte"
      repeat for each item tWhich in "first,last,middle,any"
         put tWhich && tKind & return after tChunks
      end repeat
      put tKind && "1" & return after tChunks
      put tKind && "-1" & return after tChunks
      put tKind && "2 to 3" & return after tChunks
   end repeat
   put "char 1 of last line" & return after tChunks
   put "last char of line 1" & return after tChunks
   put "last word of last item of last line" & return after tChunks
   put "byte 1 of last word" after tChunks
   return tChunks
end _Chunks

private function _Statements
   local tStatements
   put "put `x` into CHUNK" & return after tStatements
   put "put `x` before CHUNK" & return after tStatements
   put "put `x` after CHUNK" & return after tStatements
   put "add 1 to CHUNK" & return after tStatements
   put "delete CHUNK" & return after tStatements
   put "get CHUNK" & return after tStatements
   put "get the number of chars of CHUNK" after tStatements
   replace "`" with quote in tStatements
   return tStatements
end _Statements

-- What a statement about tArray gives: the number of its first error, or the text
-- that was thrown, and whether the array is as it was
private function _Try pStatement
   local tArray, tAnArray, tError
   put "one two" & return & "a,b" into tArray["here"]
   put 1 into tAnArray["a"]
   try
      do pStatement
   catch tError
   end try
   if the keys of tArray is not "here" or tArray["here"] is not "one two" & return & "a,b" then
      return "the array has changed"
   end if
   return item 1 of line 1 of tError
end _Try

private function _Wrong pKey
   local tExpected, tStatement, tGot, tWrong
   put _Try("get tArray[" & pKey & "]") into tExpected
   if tExpected is empty then
      return "no error for the key alone"
   end if
   repeat for each line tForm in _Statements()
      repeat for each line tChunk in _Chunks()
         put tForm into tStatement
         replace "CHUNK" with tChunk && "of tArray[" & pKey & "]" in tStatement
         put _Try(tStatement) into tGot
         if tGot is not tExpected then
            put tStatement & ":" && tGot & return after tWrong
         end if
      end repeat
   end repeat
   return tWrong
end _Wrong

private command _Check pDescription, pWrong
   repeat for each line tLine in line 1 to 10 of pWrong
      TestDiagnostic tLine
   end repeat
   TestAssert pDescription, pWrong is empty
end _Check

on TestDivisionByZeroInTheKey
   _Check "the error of 1 / 0 as a key, for each part and statement", _Wrong("1 / 0")
end TestDivisionByZeroInTheKey

on TestArrayAsTheKey
   _Check "the error of an array as a key, for each part and statement", _Wrong("tAnArray")
end TestArrayAsTheKey

on TestThrowInTheKey
   _Check "the text thrown by a function in the key, for each part and statement", _Wrong("chunkErrorsKey()")
end TestThrowInTheKey

on TestSecondKeyIsWrong
   _Check "the error of the second key, for each part and statement", _Wrong(quote & "here" & quote & "][1 / 0")
end TestSecondKeyIsWrong

-- A function without parameters that gives the number takes the error away, so the
-- engine went on without a text
on TestNumbersOfThePart
   local tArray, tError
   put "one" into tArray["here"]
   try
      put "x" into line chunkErrorsNumber() of tArray[1 / 0]
   catch tError
   end try
   TestAssert "an error in the key ends 'put into line theNumber()'", tError is not empty
   TestAssert "and it is the one of the key", item 1 of line 1 of tError is _Try("get tArray[1 / 0]")
   
   put empty into tError
   try
      delete item chunkErrorsNumber() to chunkErrorsNumber() of tArray[1 / 0]
   catch tError
   end try
   TestAssert "an error in the key ends 'delete item theNumber() to theNumber()'", tError is not empty
   TestAssert "and it is the one of the key too", item 1 of line 1 of tError is _Try("get tArray[1 / 0]")
   TestAssert "the array is as it was", the keys of tArray is "here" and tArray["here"] is "one"
end TestNumbersOfThePart

-- A part of an object without text, and of a url that cannot be read. These never
-- crashed. What they give for a number that comes from a function is held in
-- ../execution/after-an-error.livecodescript.
on getURL pURL
   if pURL begins with "chunkerrors:" then
      throw "from getURL"
   end if
   pass getURL
end getURL

on TestOtherContainers
   local tError, tExpected, tWrong
   create invisible stack "ChunkErrors"
   set the defaultStack to "ChunkErrors"
   create graphic "drawing"
   try
      put "x" into line 1 of graphic "drawing"
   catch tExpected
   end try
   TestAssert "a graphic has no lines", tExpected is not empty

   repeat for each line tStatement in "put `x` into last line of graphic `drawing`" & return & \
            "put `x` after char 2 to 3 of graphic `drawing`" & return & \
            "delete line 1 of graphic `drawing`" & return & "delete any word of graphic `drawing`"
      replace "`" with quote in tStatement
      put empty into tError
      try
         do tStatement
      catch tError
      end try
      if item 1 of line 1 of tError is not item 1 of line 1 of tExpected then
         put tStatement & ":" && line 1 of tError & return after tWrong
      end if
   end repeat
   _Check "a part of it gives the same error in other statements", tWrong
   delete stack "ChunkErrors"

   put empty into tWrong
   repeat for each line tStatement in "put `x` into line 1 of url `chunkerrors:one`" & return & \
            "put `x` into last line of url `chunkerrors:one`" & return & \
            "put `x` before any word of url `chunkerrors:one`"
      replace "`" with quote in tStatement
      put empty into tError
      try
         do tStatement
      catch tError
      end try
      if tError is not "from getURL" then
         put tStatement & ":" && line 1 of tError & return after tWrong
      end if
   end repeat
   _Check "a part of a url gives the error of getURL", tWrong
end TestOtherContainers
