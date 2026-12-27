script "HiDPIDialogCheck"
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

-- Run by tools/ci/hidpi_check.py on an X server at 1x or at a desktop scale of
-- 2: opens the system's Open dialog and then its Save dialog, and logs to
-- $OXT_HIDPI_LOG that each was cancelled. The Python script measures the
-- dialogs and presses Escape. (The second has the size that the first left.)

command logLine pText
   put pText & return after URL ("binfile:" & $OXT_HIDPI_LOG)
end logLine

on startup
   set the systemFileSelector to true
   set the rect of me to 20, 20, 220, 120
   go me
   send "openDialogs" to me in 200 milliseconds
end startup

on openDialogs
   try
      repeat with tCount = 1 to 2
         if tCount is 1 then
            answer file $OXT_HIDPI_DIALOG && tCount
         else
            ask file $OXT_HIDPI_DIALOG && tCount
         end if
         logLine "ANSWERED" && tCount && "[" & it & "]" && the result
      end repeat
   catch tError
      logLine "ERROR" && tError
   end try
   logLine "QUIT"
   quit
end openDialogs
