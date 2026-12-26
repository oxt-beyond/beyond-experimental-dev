script "_ShellWithManyFiles"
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

-- Run by shell.livecodescript in an engine of its own, which may open more files than
-- others: opens 1,100 in the folder $OXT_MANY_FILES, and then asks a shell command for
-- its output.
on startup
   local i, tOpen
   repeat with i = 1 to 1100
      open file ($OXT_MANY_FILES & slash & i) for write
      if the result is empty then add 1 to tOpen
   end repeat
   write tOpen && "files are open" & LF to stdout
   -- (it writes a moment later, so that the engine has to wait)
   write "[" & shell("sleep 0.2; printf 'the output'") & "]" & LF to stdout
   quit 0
end startup
