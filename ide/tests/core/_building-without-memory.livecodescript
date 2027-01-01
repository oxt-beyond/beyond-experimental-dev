script "BuildingWithoutMemory"
/*
Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond, a fork of LiveCode Community.

LiveCode is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

LiveCode is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with LiveCode.  If not see <http://www.gnu.org/licenses/>.  */

-- TestABuildWithoutMemoryHasThatReason (deploying.livecodescript) starts an
-- engine of its own with this, with little memory. OXT_NO_MEMORY_FOLDER has
-- what is built from, and gets the log: a line for each build, with what it
-- says when there is memory for small things only, and when there is enough.

local sFolder, sPiece, sFill

on startUp
   local tBuild, tParameters, tWithout
   put $OXT_NO_MEMORY_FOLDER into sFolder
   -- (bytes, or each piece of it would need memory for all of it)
   put textEncode(format("%16777216s", empty), "native") into sPiece
   repeat for each line tBuild in "windows,engine.exe,small,small.ico" & return & "windows,engine.exe,large" & return \
         & "windows,engine.exe,small,large.ico" & return & "windows,engine.exe,small,sizes.ico" & return \
         & "linux,engine,small" & return & "linux,engine,large" & return & "linux,sections,small"
      put empty into tParameters
      put sFolder & "/app" into tParameters["output"]
      put sFolder & slash & item 2 of tBuild into tParameters["engine"]
      put sFolder & slash & item 3 of tBuild into tParameters["stackfile"]
      if item 4 of tBuild is not empty then
         put sFolder & slash & item 4 of tBuild into tParameters["appicon"]
      end if
      _takeMemory
      _build item 1 of tBuild, tParameters
      put the result into tWithout
      put empty into sFill
      _build item 1 of tBuild, tParameters
      _log "without:" && tWithout & ", with:" && the result
   end repeat
   _log "done"
   quit 0
end startUp

private command _build pPlatform, pParameters
   local tError
   try
      if pPlatform is "windows" then
         _internal deploy windows pParameters
      else
         _internal deploy linux pParameters
      end if
   catch tError
      return "error" && item 1 of line 1 of tError
   end try
   return the result
end _build

-- All the memory there is, but for 512 KB in one piece and what is left
-- beside it, and the 4 MB that the engine keeps for small things
private command _takeMemory
   local tRoom, tSize, tCount, tError
   put byte 1 to 524288 of sPiece into tRoom
   repeat for each item tSize in "16777216,4194304,1048576,262144"
      try
         repeat forever
            add 1 to tCount
            put byte 1 to tSize of sPiece into sFill[tCount]
         end repeat
      catch tError
      end try
   end repeat
end _takeMemory

private command _log pLine
   open file sFolder & "/log" for append
   write pLine & return to file sFolder & "/log"
   close file sFolder & "/log"
end _log
