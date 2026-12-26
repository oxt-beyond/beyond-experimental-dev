script "CoreFilesNewScriptOnlyStackHelper"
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

-- Run by new-script-only-stack.livecodescript in an engine of its own: makes
-- script-only stacks and saves them in the folder it is given.

on startup
   local tFolder, tError
   put $2 into tFolder
   try
      create stack "created"
      set the scriptOnly of stack "created" to true
      set the script of stack "created" to "on test" & return & "   beep" & return & "end test"
      save stack "created" as (tFolder & slash & "created.livecodescript")

      clone stack "created"
      set the name of it to "cloned"
      save stack "cloned" as (tFolder & slash & "cloned.livecodescript")

      put "script" && quote & "loaded" & quote & numToByte(10) & "-- a line" & numToByte(10) into \
            URL ("binfile:" & tFolder & slash & "loaded.livecodescript")
      set the script of stack (tFolder & slash & "loaded.livecodescript") to "-- another" & return & "-- line"
      save stack "loaded"

      put "script" && quote & "source" & quote & numToByte(13) & "-- a line" & numToByte(13) into \
            URL ("binfile:" & tFolder & slash & "source.livecodescript")
      clone stack (tFolder & slash & "source.livecodescript")
      set the name of it to "returns"
      save stack "returns" as (tFolder & slash & "returns.livecodescript")
   catch tError
      write "error:" && tError & return to stdout
   end try
   quit 0
end startup
