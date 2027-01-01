script "CoreInterfaceOtherProgramLibrary"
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

/*
Another program, for tests of what goes from one to another: what is copied, what is dragged, and
pictures of windows that are not ours. It is the same engine, which runs this stack.

A test starts using this stack and calls OtherProgramStart. OtherProgram then does a script there,
and the result is what the script returns. OtherProgramStop ends it.
*/

local sFolder, sLogged

-- Returns why there is none. pOptions are for the engine, and pBefore comes before its command, such
-- as "env" and what is in its environment
function OtherProgramStart pBefore, pOptions
   local tEngine
   put TestMakeFolder() into sFolder
   set the itemDelimiter to colon
   put item 2 to -1 of the address into tEngine
   put sFolder into $OXT_OTHER_PROGRAM
   get shell(pBefore && quote & tEngine & quote && pOptions && quote & the filename of me & quote && "> /dev/null 2>&1 &")
   put empty into $OXT_OTHER_PROGRAM
   OtherProgram "return " & quote & "ready" & quote
   if the result is "ready" then
      return empty
   end if
   return "another program:" && the result
end OtherProgramStart

command OtherProgramStop
   if sFolder is not empty then
      put "quit" into URL ("binfile:" & sFolder & "/asked")
      rename file (sFolder & "/asked") to (sFolder & "/script")
      repeat 100 times
         if there is not a file (sFolder & "/script") then
            exit repeat
         end if
         wait 20 milliseconds with messages
      end repeat
      TestRemoveFolder sFolder
      put empty into sFolder
   end if
end OtherProgramStop

-- Do this script in the other program, and give back what it returns
command OtherProgram pScript
   OtherProgramMeanwhile pScript
   return OtherProgramAnswer()
end OtherProgram

-- and do not wait for it
command OtherProgramMeanwhile pScript
   put textEncode(pScript, "UTF-8") into URL ("binfile:" & sFolder & "/asked")
   rename file (sFolder & "/asked") to (sFolder & "/script")
end OtherProgramMeanwhile

-- (this program goes on meanwhile: the other one may want something from it)
function OtherProgramAnswer
   local tAnswer, tEnd
   put the milliseconds + 20000 into tEnd
   repeat until there is a file (sFolder & "/answer")
      if the milliseconds > tEnd then
         return "no answer"
      end if
      wait 5 milliseconds with messages
   end repeat
   put textDecode(URL ("binfile:" & sFolder & "/answer"), "UTF-8") into tAnswer
   delete file (sFolder & "/answer")
   return tAnswer
end OtherProgramAnswer

-- The other program

on startUp
   if $OXT_OTHER_PROGRAM is empty then
      pass startUp
   end if
   put $OXT_OTHER_PROGRAM into sFolder
   create stack "OtherProgram"
   set the rect of stack "OtherProgram" to 720,100,1020,400
   set the defaultStack to "OtherProgram"
   start using me
   send "OtherProgramListens" to me in 0 milliseconds
end startUp

on OtherProgramListens
   local tScript
   if there is not a folder sFolder then
      quit
   end if
   if there is a file (sFolder & "/script") then
      put textDecode(URL ("binfile:" & sFolder & "/script"), "UTF-8") into tScript
      delete file (sFolder & "/script")
      if tScript is "quit" then
         quit
      end if
      try
         set the script of stack "OtherProgram" to "on DoThis" & return & tScript & return & "end DoThis"
         if the result is empty then
            send "DoThis" to stack "OtherProgram"
         end if
         put the result into tScript
      catch tScript
      end try
      put textEncode(tScript, "UTF-8") into URL ("binfile:" & sFolder & "/answered")
      rename file (sFolder & "/answered") to (sFolder & "/answer")
   end if
   send "OtherProgramListens" to me in 5 milliseconds
end OtherProgramListens

-- the colour of the screen at this place
function OnTheScreen pX, pY
   local tColor
   wait 100 milliseconds with messages
   import snapshot from rect (pX, pY, pX + 1, pY + 1)
   get the imageData of the last image
   put byteToNum(byte 2 of it) & comma & byteToNum(byte 3 of it) & comma & byteToNum(byte 4 of it) into tColor
   delete the last image
   return tColor
end OnTheScreen

-- what its objects say
command Logs pWhat
   put pWhat & ", " after sLogged
end Logs

function WhatWasLogged
   local tLog
   put sLogged into tLog
   put empty into sLogged
   return char 1 to -3 of tLog
end WhatWasLogged

-- the same, once nothing more comes. pExpected is waited for longer
function WhatHappens pExpected
   local tSoFar, tEnd
   put the milliseconds + 10000 into tEnd
   repeat until the milliseconds > tEnd
      put sLogged into tSoFar
      wait 250 milliseconds with messages
      if sLogged is tSoFar and (pExpected is empty or tSoFar is pExpected & ", ") then
         exit repeat
      end if
   end repeat
   return WhatWasLogged()
end WhatHappens
