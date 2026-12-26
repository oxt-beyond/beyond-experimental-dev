script "Runner"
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

-- Run by tools/ci/random_programs.py, with -ui: the programs of random_behaviors.py.
-- $RANDOM_PROGRAMS is a file with them, each after a line "@@@ number how". A program is
-- a list of steps, and runOp says what each of them does. What each program gives is
-- written to stdout after a line "### number": a line for each step, and what the
-- objects have in the script locals of their behaviors.

local sOut, sTurns, sStackNames, sFile

on startup
   local tAll, tProgram, tError
   -- (The first cut in a process with -ui does nothing. This is that one)
   lock messages
   create invisible stack "warm"
   create button "warm" in card 1 of stack "warm"
   cut button "warm" of card 1 of stack "warm"
   delete stack "warm"
   unlock messages
   try
      put textDecode(url ("binfile:" & $RANDOM_PROGRAMS), "utf-8") into tAll
      put $RANDOM_PROGRAMS & ".stack" into sFile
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
   try
      if there is a file sFile then delete file sFile
   end try
   quit 0
end startup

private command runOne pProgram
   local tNumber, tLine
   set the lineDelimiter to return
   put word 1 of line 1 of pProgram into tNumber
   delete line 1 of pProgram
   put tNumber into url ("binfile:" & $RANDOM_PROGRAMS & ".at")
   write return & "### " & tNumber & return to stdout
   put empty into sOut
   put 0 into sTurns
   makeAll
   repeat for each line tLine in pProgram
      runOp tLine
   end repeat
   put 0 into sTurns
   runOp "state"
   removeAll
   write textEncode(sOut, "utf-8") to stdout
end runOne

private command makeAll
   local tName
   lock messages
   put "t1" into sStackNames["t1"]
   put "t2" into sStackNames["t2"]
   create invisible stack "t1"
   create invisible stack "t2"
   set the name of card 1 of stack "t1" to "c1"
   unlock messages
   repeat for each item tName in "o1,o2,o3,o4,o5,o6"
      makeOne tName
   end repeat
end makeAll

private command removeAll
   local tName
   lock messages
   repeat for each item tName in "t1,t2,x1,x2,x3"
      repeat 3 times
         try
            if there is a stack tName then delete stack tName
         end try
      end repeat
   end repeat
   unlock messages
end removeAll

function stackOf pName
   if pName is "t1" or pName is "c1" or (char 1 of pName is "o" and char 2 of pName <= 4) then return sStackNames["t1"]
   return sStackNames["t2"]
end stackOf

function obj pName
   if char 1 of pName is "t" then return the long id of stack stackOf(pName)
   if pName is "c1" then return the long id of card 1 of stack stackOf(pName)
   return the long id of button pName of card 1 of stack stackOf(pName)
end obj

private command makeOne pName
   create button pName in card 1 of stack stackOf(pName)
end makeOne

private function state
   local tName, tAll, tObject
   repeat for each item tName in "o1,o2,o3,o4,o5,o6,t1,t2,c1"
      put empty into tObject
      try
         put obj(tName) into tObject
      end try
      if tObject is empty then next repeat
      dispatch function "kept" to tObject
      if it is not "unhandled" then put tName && the result & "; " after tAll
   end repeat
   return tAll
end state

-- The scripts call it as well, in the middle of using a variable
on runOp pOp
   local tName, tA, tB, tOut, tError, tText
   add 1 to sTurns
   if sTurns > 300 then exit runOp
   put word 1 of pOp into tName
   put word 2 of pOp into tA
   put word 3 of pOp into tB
   put "ok" into tOut
   try
      switch tName
         case "behavior"
            set the behavior of obj(tA) to obj(tB)
            break
         case "nobehavior"
            set the behavior of obj(tA) to empty
            break
         case "script"
            put word 4 to -1 of pOp into tText
            replace "|" with return in tText
            replace "'" with quote in tText
            set the preserveVariables to (tB is "keep")
            set the script of obj(tA) to tText
            put space & item 1 of line 1 of the result after tOut
            break
         case "noscript"
            set the script of obj(tA) to empty
            break
         case "same"
            set the script of obj(tA) to the script of obj(tA)
            break
         case "putIn"
            dispatch "putIn" to obj(tA) with tB, word 4 of pOp
            put space & it after tOut
            break
         case "state"
            put space & state() after tOut
            break
         case "doWithin"
         case "byRef"
         case "counted"
         case "waits"
         case "eachOne"
            dispatch tName to obj(tA) with word 3 to -1 of pOp
            put space & it after tOut
            break
         case "added"
            dispatch function tName to obj(tA) with word 3 to -1 of pOp
            put space & it && the result after tOut
            break
         case "value"
            put space & value("1 + 1", obj(tA)) after tOut
            break
         case "valueWrong"
            put space & value("1 +", obj(tA)) after tOut
            break
         case "send"
            send "get 1 + 1" to obj(tA)
            break
         case "sendWrong"
            send "get 1 / 0" to obj(tA)
            break
         case "sendLater"
            send "get 1 + 1" to obj(tA) in 0 milliseconds
            wait 2 milliseconds with messages
            break
         case "delete"
            delete button tA of card 1 of stack stackOf(tA)
            break
         case "make"
            if there is not a button tA of card 1 of stack stackOf(tA) then makeOne tA
            break
         case "copy"
            if tA is tB then break
            if there is a button tB of card 1 of stack stackOf(tB) then delete button tB of card 1 of stack stackOf(tB)
            copy button tA of card 1 of stack stackOf(tA) to card 1 of stack stackOf(tB)
            set the name of it to tB
            break
         case "rename"
            if there is a stack tB then break
            set the name of stack sStackNames[tA] to tB
            put tB into sStackNames[tA]
            break
         case "reopen"
            save stack sStackNames[tA] as sFile
            put space & the result after tOut
            delete stack sStackNames[tA]
            go invisible stack sFile
            put space & the result after tOut
            break
         case "newid"
            set the id of button tA of card 1 of stack stackOf(tA) to tB
            break
         case "takeid"
            put the id of button tA of card 1 of stack stackOf(tA) into tText
            set the id of button tA of card 1 of stack stackOf(tA) to word 4 of pOp
            set the id of button tB of card 1 of stack stackOf(tB) to tText
            break
         case "close"
            set the destroyStack of stack sStackNames[tA] to true
            close stack sStackNames[tA]
            put space & (there is a stack sStackNames[tA]) after tOut
            if there is not a stack sStackNames[tA] then
               lock messages
               create invisible stack sStackNames[tA]
               if tA is "t1" then set the name of card 1 of stack sStackNames[tA] to "c1"
               unlock messages
               put "o5,o6" into tText
               if tA is "t1" then put "o1,o2,o3,o4" into tText
               repeat for each item tB in tText
                  makeOne tB
               end repeat
            end if
            break
         case "main"
            set the mainStack of stack sStackNames[tA] to sStackNames[tB]
            break
         case "paste"
            cut button tA of card 1 of stack stackOf(tA)
            set the defaultStack to sStackNames[tB]
            paste
            set the name of it to tA
            set the defaultStack to "Runner"
            put space & (there is a button tA of card 1 of stack stackOf(tA)) after tOut
            break
         case "clone"
            clone invisible stack sStackNames[tA]
            put it into tText
            put space & (the behavior of button 1 of card 1 of tText is the behavior of button 1 of card 1 of stack sStackNames[tA]) after tOut
            dispatch function "kept" to button 1 of card 1 of tText
            put space & it && the result after tOut
            if there is a stack "x3" then delete tText
            else set the name of tText to "x3"
            break
         case "group"
            group button 1 of card 1 of stack sStackNames[tA] and button 2 of card 1 of stack sStackNames[tA]
            break
      end switch
   catch tError
      put "error" && item 1 of line 1 of tError into tOut
   end try
   set the preserveVariables to false
   tell tName, tOut
end runOp

on later pOp
   send "runOp" && quote & pOp & quote to me in 0 milliseconds
end later

on tell pWhat, pValue
   if the length of pValue > 700 then put char 1 to 700 of pValue & "..." into pValue
   replace return with "\n" in pValue
   put pWhat & ": " & pValue & return after sOut
end tell
