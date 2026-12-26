script "ClipboardExchangeCheck"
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

-- Run by tools/ci/clipboard_exchange_check.py (Linux) and
-- tools/ci/windows_exchange_check.py, which write lines of script into files of
-- the folder $OXT_EXCHANGE: step1, step2 and so on. Each is done when it is
-- there, and what it says goes into said1, said2 and so on. One that says
-- nothing makes an empty file.

local sSaid

on startup
   local tStep
   create stack "Exchange"
   set the rect of stack "Exchange" to 100,100,500,400
   set the label of stack "Exchange" to "Exchange"
   set the defaultStack to "Exchange"
   create field "Words"
   set the rect of field "Words" to 10,10,190,100
   create button "Things"
   set the rect of button "Things" to 210,10,390,100
   insert the script of me into back
   go stack "Exchange"
   put 1 into tStep
   repeat forever
      doStep tStep
      add 1 to tStep
   end repeat
end startup

private command doStep pStep
   local tFile, tScript, tError
   put $OXT_EXCHANGE & "/step" & pStep into tFile
   repeat until there is a file tFile
      wait 10 milliseconds with messages
   end repeat
   -- (Windows refuses a new file for a moment while something else has it open,
   -- as a virus scanner does)
   repeat forever
      put URL ("binfile:" & tFile) into tScript
      if the result is empty then
         exit repeat
      end if
      wait 10 milliseconds with messages
   end repeat
   put empty into sSaid
   try
      do tScript
   catch tError
      say "ERROR" && line 1 of tError
      -- (it can have come before this step's own)
      unlock the clipboard
   end try
   put sSaid into URL ("binfile:" & $OXT_EXCHANGE & "/part" & pStep)
   repeat until there is a file ($OXT_EXCHANGE & "/said" & pStep)
      rename file ($OXT_EXCHANGE & "/part" & pStep) to ($OXT_EXCHANGE & "/said" & pStep)
      if the result is not empty then
         wait 10 milliseconds with messages
      end if
   end repeat
end doStep

command say pText
   put pText & return after sSaid
end say

-- how much it is and which bytes; a short one as it is
function about pData
   local tDigest
   if the number of bytes in pData <= 40 then
      return pData
   end if
   get binaryDecode("H*", md5Digest(pData), tDigest)
   return the number of bytes in pData && tDigest
end about

-- Of a drag onto the button: which kinds of data there are, and what is in them
on dragEnter
   if the short name of the target is "Things" then
      set the dragAction to wantedAction()
   end if
   pass dragEnter
end dragEnter

on dragMove
   if the short name of the target is "Things" then
      set the dragAction to wantedAction()
   end if
   pass dragMove
end dragMove

on dragDrop
   local tKeys
   if the short name of the target is "Things" then
      put the keys of the dragData into tKeys
      replace return with "," in tKeys
      set the uDropped of stack "Exchange" to tKeys && about(the dragData[item 1 of tKeys])
   end if
   pass dragDrop
end dragDrop

private function wantedAction
   if the uAction of stack "Exchange" is empty then
      return "copy"
   end if
   return the uAction of stack "Exchange"
end wantedAction

-- And of one from the button: the script says what
on dragStart
   if the short name of the target is "Things" then
      set the uEnded of stack "Exchange" to empty
      set the allowableDragActions to "copy"
      if the uAllowed of stack "Exchange" is not empty then
         set the allowableDragActions to the uAllowed of stack "Exchange"
      end if
      if the uImage of stack "Exchange" is not empty then
         set the dragImage to the uImage of stack "Exchange"
      end if
      set the dragData[the uKind of stack "Exchange"] to the uData of stack "Exchange"
   end if
   pass dragStart
end dragStart

on dragEnd
   set the uEnded of stack "Exchange" to the dragAction
   pass dragEnd
end dragEnd
