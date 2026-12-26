script "RandomPrograms"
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

-- Run by tools/ci/random_programs.py, with -ui: the programs of random_language.py.
-- $RANDOM_PROGRAMS is a file with them, each after a line "@@@ number how". What each
-- gives is written to stdout after a line "### number": what it tells, a line for each
-- value, with its type before it. With $RANDOM_PROGRAMS_FORMS that says of a text also
-- how it is held.

local sOut, sTurns

on startup
   local tAll, tProgram, tError
   try
      put textDecode(url ("binfile:" & $RANDOM_PROGRAMS), "utf-8") into tAll
      create button "theProgram"
      set the lineDelimiter to return & "@@@ "
      repeat for each line tProgram in tAll
         if tProgram is empty then next repeat
         runOne tProgram
      end repeat
   catch tError
      write "The programs were not run:" && tError & return to stderr
      quit 2
      exit startup
   end try
   quit 0
end startup

private command runOne pProgram
   local tHead, tNumber, tHow, tError
   put line 1 of pProgram into tHead
   put word 1 of tHead into tNumber
   put word 2 of tHead into tHow
   delete line 1 of pProgram
   -- (What was written to stdout may not be there yet when a program ends the engine)
   put tNumber into url ("binfile:" & $RANDOM_PROGRAMS & ".at")
   write return & "### " & tNumber & return to stdout
   put empty into sOut
   put 0 into sTurns
   try
      if tHow is "do" then
         doOne pProgram
      else
         set the script of button "theProgram" of stack "RandomPrograms" to pProgram
         if the result is not empty then tell "does not compile", the result
         dispatch "theProgram" to button "theProgram" of stack "RandomPrograms"
         if it is "unhandled" then tell "no such handler", it
      end if
   catch tError
      tell "error", tError
   end try
   try
      set the script of button "theProgram" of stack "RandomPrograms" to empty
   end try
   write textEncode(sOut, "utf-8") to stdout
end runOne

private command doOne pProgram
   local tA, tB, tC, tD, tE, tError
   try
      do pProgram
      tell "the result", the result
      tell "it", it
   catch tError
      tell "error", tError
   end try
   tell "tA", tA
   tell "tB", tB
   tell "tC", tC
   tell "tD", tD
   tell "tE", tE
end doOne

-- What the programs tell
on tell pWhat, pValue
   put pWhat & ": " & shown(pValue, 0) & return after sOut
end tell

function shown pValue, pDepth
   local tOut, tKeys, tKey, tCount
   if pValue is an array then
      put the keys of pValue into tKeys
      sort lines of tKeys
      sort lines of tKeys numeric
      put "{" into tOut
      repeat for each line tKey in tKeys
         add 1 to tCount
         if tCount > 40 or pDepth > 4 then
            put "..." after tOut
            exit repeat
         end if
         put asOneLine(tKey) & "=" & shown(pValue[tKey], pDepth + 1) & ";" after tOut
      end repeat
      return tOut & "}" & the number of elements of pValue
   end if
   if the length of pValue > 3000 then
      return typeOf(pValue) && the length of pValue && digestOf(pValue)
   end if
   return typeOf(pValue) && asOneLine(pValue)
end shown

private function typeOf pValue
   if pValue is strictly nothing then return "n"
   if pValue is strictly a boolean then return "l"
   if pValue is strictly an integer then return "i"
   if pValue is strictly a real then return "r"
   if pValue is strictly a binary string then return "b"
   if pValue is strictly a string then
      if $RANDOM_PROGRAMS_FORMS is empty then return "s"
      -- (Bytes behind a text make bytes of it if it is held as native characters)
      put numToByte(200) after pValue
      if pValue is strictly a binary string then return "sn"
      return "sw"
   end if
   return "?"
end typeOf

private function digestOf pValue
   local tHex
   get binaryDecode("H*", sha1Digest(textEncode(pValue, "utf-8")), tHex)
   return tHex
end digestOf

private function asOneLine pValue
   local tHex
   if pValue is strictly a binary string then
      get binaryDecode("H*", pValue, tHex)
      return "<" & tHex & ">"
   end if
   set the caseSensitive to true
   replace "\" with "\\" in pValue
   replace return with "\n" in pValue
   replace numToCodepoint(13) with "\r" in pValue
   replace tab with "\t" in pValue
   replace numToCodepoint(0) with "\0" in pValue
   return pValue
end asOneLine

-- What the programs call

-- Each turn of a loop asks for this. So none goes on for ever, and a text that is
-- doubled in each turn does not fill the memory
function turns pAll
   add 1 to sTurns
   if the length of pAll > 20000 then return 100000
   return sTurns
end turns

function twice pNumber
   return pNumber * 2
end twice

function joined pOne, pTwo
   put "+" after pOne
   return pOne & pTwo
end joined

function depth pNumber
   if pNumber <= 0 then return "end"
   return pNumber & depth(pNumber - 1)
end depth

command swap @rOne, @rTwo
   local tOne
   put rOne into tOne
   put rTwo into rOne
   put tOne into rTwo
end swap

command grow @rWhat
   put "!" after rWhat
   return the length of rWhat
end grow

command answers pWhat
   return pWhat
end answers

command answersFor pHow, pWhat
   if pHow is "value" then return pWhat for value
   return pWhat for error
end answersFor

function keysOf pArray
   local tKeys
   put the keys of pArray into tKeys
   sort lines of tKeys
   return tKeys
end keysOf
