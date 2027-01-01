script "CoreEngineLongAppend"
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
Long texts and binary data that are put together from many pieces. The memory of
a text grows ahead of what is put after it, by an eighth, once it has become too
small twice (__OXTMemoryGrow, libfoundation/src/foundation-memory.cpp), and a copy
of a long one that a script makes on the way leaves it that room. These tests
hold every way of adding to what a script gets: each piece is where it belongs,
a copy never sees what comes later, and where there is no memory for the eighth
the text still gets as long as it can.
*/

local sLong

-- Piece number pIndex: its number, then letters, all of one length. "binary" is
-- data with bytes above 127 (and a NUL in each piece), "wide" has characters
-- that are not in the platform's own set.
private function _Piece pKind, pIndex
   local tPiece
   put format("%06d", pIndex) into tPiece
   repeat 20 times
      put "abcdefghijklmnopqrstuvwxyz." after tPiece
   end repeat
   if pKind is "binary" then
      return textEncode(tPiece, "native") & numToByte(0) & numToByte(200 + pIndex mod 50)
   end if
   if pKind is "wide" then
      return tPiece & numToCodepoint(9786) & numToCodepoint(20000 + pIndex)
   end if
   return tPiece & numToCodepoint(233) & "!"
end _Piece

private command _AddByReference @xText, pPiece
   put pPiece after xText
end _AddByReference

-- pCount pieces put together in the way pWay names
private function _Added pWay, pKind, pCount
   local tText, tArray, tPiece, tCopy, tSeen
   put empty into sLong
   repeat with i = 1 to pCount
      put _Piece(pKind, i) into tPiece
      switch pWay
         case "after"
            put tPiece after tText
            break
         case "before"
            put _Piece(pKind, pCount + 1 - i) before tText
            break
         case "looked at"
            if tText is not empty then
               put tPiece after tText
            else
               put tPiece into tText
            end if
            add the number of codeunits of tText to tSeen
            break
         case "copied"
            put tText into tCopy
            put tPiece after tText
            break
         case "element"
            put tPiece after tArray["k"]
            break
         case "nested element"
            put tPiece after tArray["a"][1]["k"]
            put tArray["a"][1]["k"] into tCopy
            break
         case "by reference"
            _AddByReference tText, tPiece
            break
         case "script local"
            put tPiece after sLong
            break
         case "joined"
            put tText & tPiece into tText
            break
      end switch
   end repeat
   switch pWay
      case "element"
         return tArray["k"]
      case "nested element"
         return tArray["a"][1]["k"]
      case "script local"
         return sLong
   end switch
   return tText
end _Added

-- What is wrong with a text of pCount pieces, or empty. (Code units are found at
-- once, where a char of a text that is not native is counted from its start.)
private function _Wrong pText, pKind, pCount
   local tSize, tAt, tLength
   put the number of codeunits of _Piece(pKind, 1) into tSize
   put the number of codeunits of pText into tLength
   if tLength is not pCount * tSize then
      return "it has" && tLength && "code units, not" && pCount * tSize
   end if
   put 1 into tAt
   repeat with i = 1 to pCount
      if pKind is "binary" then
         if byte tAt to tAt + tSize - 1 of pText is not _Piece(pKind, i) then
            return "piece" && i
         end if
      else if codeunit tAt to tAt + tSize - 1 of pText is not _Piece(pKind, i) then
         return "piece" && i
      end if
      add tSize to tAt
   end repeat
   return empty
end _Wrong

on TestEveryWayOfAdding
   local tKind, tWay
   set the caseSensitive to true
   repeat for each item tKind in "text,wide,binary"
      repeat for each item tWay in "after,before,looked at,copied,element,nested element,by reference,script local,joined"
         TestAssertIs tKind & "," && tWay && ": every piece is in its place", \
               _Wrong(_Added(tWay, tKind, 200), tKind, 200), empty
      end repeat
   end repeat
end TestEveryWayOfAdding

-- A copy has the text of its time, and both go on from there
on TestCopiesOnTheWay
   local tKind, tText, tCopies, tWrong, tOther
   set the caseSensitive to true
   repeat for each item tKind in "text,wide,binary"
      put empty into tText
      put empty into tCopies
      put empty into tWrong
      repeat with i = 1 to 240
         put _Piece(tKind, i) after tText
         if i mod 40 is 0 then
            put tText into tCopies[i]
         end if
      end repeat
      repeat for each key tCount in tCopies
         put _Wrong(tCopies[tCount], tKind, tCount) after tWrong
      end repeat
      TestAssertIs tKind & ": copies made on the way have the text of their time", tWrong, empty

      put tText into tOther
      put _Piece(tKind, 241) after tText
      put "something else, that is longer than a piece is" after tOther
      put _Piece(tKind, 242) after tText
      TestAssertIs tKind & ": a text goes on after it was copied", _Wrong(tText, tKind, 242), empty
      TestAssert tKind & ": and so does the copy", tOther ends with "something else, that is longer than a piece is"
      delete char -46 to -1 of tOther
      TestAssertIs tKind & ": with nothing of the other in it", _Wrong(tOther, tKind, 240), empty
   end repeat
end TestCopiesOnTheWay

-- What a script does to a long text between two additions
on TestChangedOnTheWay
   local tText, tExpected, tPiece
   repeat 3000 times
      put "0123456789" after tText
   end repeat
   put tText into tExpected
   replace "9" with "nine" in tText
   repeat with i = 1 to 200
      put i & comma after tText
      put i & comma after tPiece
   end repeat
   replace "9" with "nine" in tExpected
   TestAssert "a text goes on after a replace", tText is tExpected & tPiece

   put toUpper(tText) into tText
   repeat with i = 1 to 200
      put i & comma after tText
   end repeat
   TestAssert "and after its case has changed", tText is toUpper(tExpected & tPiece) & tPiece

   delete char 1 to 20000 of tText
   repeat with i = 1 to 200
      put i & comma after tText
   end repeat
   put char 20001 to -1 of (toUpper(tExpected & tPiece) & tPiece) & tPiece into tExpected
   TestAssert "and after a part of it is deleted", tText is tExpected

   put numToCodepoint(9786) after tText
   put "end" after tText
   TestAssert "and after a character that is not in the platform's own set", \
         tText is tExpected & numToCodepoint(9786) & "end"
   put tText into tText[1]
   TestAssertIs "a text that becomes an array gives up what it held", the keys of tText, 1
end TestChangedOnTheWay

-- An engine that can have little memory puts pieces of 1 MB together until there
-- is no more: the text is whole up to the last piece that fit, and the script is
-- told (error 1). The piece was left out without a word.
on TestUntilThereIsNoMemory
   TestSkipIfNot "platform", "Linux"
   TestSkipIfNot "shell"
   if the environment is "server" then
      throw "SKIP test runs a stack with -ui, which the server engine does not"
   end if
   local tEngine, tStack, tLog, tText
   set the itemDelimiter to ":"
   -- The address is <host>:<engine path>
   put item 2 to -1 of the address into tEngine
   set the itemDelimiter to slash
   put the effective filename of me into tStack
   put "_low-memory.livecodescript" into item -1 of tStack
   put the tempName into tLog
   get shell(format("ulimit -v 1000000; OXT_LOW_MEMORY_LOG=\"%s\" \"%s\" -ui \"%s\" 2>&1", \
         tLog, tEngine, tStack))
   put url ("file:" & tLog) into tText
   if tText is empty then
      TestSkip "putting pieces after a text until there is no memory", \
            "the engine does not start with 1 GB of address space"
      exit TestUntilThereIsNoMemory
   end if
   delete file tLog
   TestAssertIs "a variable is whole, and the script is told", line 2 of tText, "variable true true 1"
   TestAssertIs "an array's element is whole, and the script is told", line 3 of tText, "element true true 1"
end TestUntilThereIsNoMemory
