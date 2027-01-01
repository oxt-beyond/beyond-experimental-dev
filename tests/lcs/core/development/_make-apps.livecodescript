script "MakeApps"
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

-- Run by linux-apps.livecodescript in the engine of the IDE, which makes apps and
-- installers. The first argument is a folder. Its file "todo" has an array with what
-- to do, as arrayEncode writes it; what each thing says goes to the file "done".

on startUp
   local tToDo, tDone, tNumber
   put arrayDecode(url ("binfile:" & $1 & "/todo")) into tToDo
   repeat with tNumber = 1 to the number of elements of tToDo
      put empty into tDone[tNumber]
      try
         if tToDo[tNumber]["what"] is "deploy linux" then
            _internal deploy linux tToDo[tNumber]
            put the result into tDone[tNumber]
         else if tToDo[tNumber]["what"] is "deploy android" then
            _internal deploy android tToDo[tNumber]
            put the result into tDone[tNumber]
         else if tToDo[tNumber]["what"] is "deploy windows" then
            _internal deploy windows tToDo[tNumber]
            put the result into tDone[tNumber]
         else if tToDo[tNumber]["what"] is "sign windows" then
            _internal sign windows tToDo[tNumber]
            put the result into tDone[tNumber]
         else if tToDo[tNumber]["what"] is "patch" then
            _internal bsdiff (tToDo[tNumber]["old"]) to (tToDo[tNumber]["new"]) into (tToDo[tNumber]["patch"])
            put the result into tDone[tNumber]
         end if
      catch tError
         put "error:" && tError into tDone[tNumber]
      end try
   end repeat
   put arrayEncode(tDone) into url ("binfile:" & $1 & "/done")
   quit
end startUp

-- A signature gets its time from another computer: "test:" is a file with what that answers.
-- What it is asked goes to the file "asked"
on postURL pData, pURL
   if char 1 to 5 of pURL is not "test:" then
      pass postURL
   end if
   replace return with empty in pData
   put pData & return after url ("binfile:" & $1 & "/asked")
   delete char 1 to 5 of pURL
   if there is no file pURL then
      return "error no answer"
   end if
   return empty with urlResult url ("binfile:" & pURL)
end postURL
