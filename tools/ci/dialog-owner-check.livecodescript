script "OXTDialogOwnerCheck"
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

-- The windows for tools/ci/dialog_owner_check.py (see there), on Linux under
-- Xvfb. It runs as the development engine's home stack (copied to
-- <folder>/Startup.rev with REV_TOOLS_PATH set to <folder>): the
-- _ideOverride that makes a stack one of the IDE's is that engine's only.
--
-- $OXT_DOC_DIR is a folder. For each of the stacks in kOwners the script opens
-- the stack, adds "OWNER <name> <window>" to log.txt there, and opens two
-- dialogs while it is the only stack: a stack as a modal dialog, which it
-- closes once the file "seen" is there (and removes that file), and the
-- desktop's own file dialog, which the driver closes. When the first of them
-- is told that it has lost the keyboard, it adds "SUSPENDED". At the end it
-- adds "DONE", or "ERROR <text>".

-- docked: the IDE's, with no title bar, as its menu bar is
-- titled: the IDE's, with one
-- user:   not the IDE's, with no title bar
constant kOwners = "docked,titled,user"
constant kDialog = "OXTDialogOwnerDialog"

local sDir

on startup
   put $OXT_DOC_DIR into sDir
   try
      repeat for each item tOwner in kOwners
         docOwner tOwner
      end repeat
      docLog "DONE"
   catch tError
      docLog "ERROR" && line 1 of tError
   end try
   quit
end startup

private command docOwner pName
   local tStack
   put "OXTDialogOwner_" & pName into tStack
   docStack tStack
   set the _ideOverride of stack tStack to pName is not "user"
   if pName is not "titled" then set the decorations of stack tStack to empty
   go stack tStack
   wait 300 milliseconds with messages
   docLog "OWNER" && pName && the windowID of stack tStack

   docStack kDialog
   send "docPoll" to me in 50 milliseconds
   modal stack kDialog
   delete stack kDialog

   answer file "OXTDialogOwnerFile"
   delete stack tStack
end docOwner

on docPoll
   if there is a file (sDir & "/seen") then
      delete file (sDir & "/seen")
      close stack kDialog
   else
      send "docPoll" to me in 50 milliseconds
   end if
end docPoll

on suspendStack
   if quote & kDialog & quote is in the long name of the target then docLog "SUSPENDED"
end suspendStack

private command docStack pName
   create invisible stack pName
   set the rect of stack pName to 100,100,500,400
   set the visible of stack pName to true
end docStack

private command docLog pLine
   put pLine & return after URL ("file:" & sDir & "/log.txt")
end docLog
