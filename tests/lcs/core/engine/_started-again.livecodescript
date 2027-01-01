script "StartedAgain"
/*
Copyright (C) 2027 OXT-Beyond contributors.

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

/*
Run by started-again.livecodescript in an engine of its own, with "first", a file for what it
says and one for what a second copy says. It starts that one: this engine with this stack and
"second". As this stack has a "relaunch", the second copy gives its command line to the first
one, which still runs, and ends.
*/

local sParameters

private command _Write pPath, pText
   put textEncode(pText, "utf-8") into url ("binfile:" & pPath)
end _Write

on startup
   local tEngine, tFolder, tLimit
   if $2 is "second" then
      -- (where it does not come when all is well)
      _Write $3, "it runs itself, in" && the defaultFolder
      quit
      exit startup
   end if

   put the defaultFolder into tFolder
   put the address into tEngine
   delete char 1 to offset(":", tEngine) of tEngine
   open process (quote & tEngine & quote && quote & $1 & quote && "second" && quote & $4 & quote) for neither
   put the milliseconds + 20000 into tLimit
   repeat while sParameters is empty and there is not a file $4 and the milliseconds < tLimit
      wait 50 milliseconds with messages
   end repeat
   _Write $3, tFolder & return & sParameters
   quit
end startup

on relaunch
   local tNumber
   repeat with tNumber = 1 to the paramCount
      put param(tNumber) & return after sParameters
   end repeat
   return "background"
end relaunch
