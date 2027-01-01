script "CoreFilesMoreRights"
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

-- "open elevated process" on Linux, with a gksu that is made here

local sFolder, sPath

on TestSetup
   TestSkipIfNot "platform", "Linux"
   TestSkipIfNot "write"
   put TestMakeFolder() into sFolder
   put $PATH into sPath
   put sFolder & ":" & sPath into $PATH
end TestSetup

on TestTeardown
   local tProcess
   if sFolder is not empty then
      repeat for each line tProcess in the openProcesses
         close process tProcess
      end repeat
      put sPath into $PATH
      TestRemoveFolder sFolder
   end if
end TestTeardown

private command MakeGksu pScript
   put "#!/bin/sh" & lf & pScript & lf into url ("binfile:" & sFolder & "/gksu")
   get shell("chmod u+x" && quote & sFolder & "/gksu" & quote)
end MakeGksu

-- (An engine without windows waited for ever.)
on TestTheUserSaysNo
   local tStart
   MakeGksu "sleep 0.2; exit 1"
   put the milliseconds into tStart
   open elevated process "/bin/echo" for read
   TestAssertIs "nothing is opened", the openProcesses, empty
   TestAssert "and it is known at once", the milliseconds - tStart < 10000
end TestTheUserSaysNo

on TestTheUserSaysYes
   MakeGksu "sleep 0.2; eval " & quote & "$2" & quote
   open elevated process "/bin/echo" for read
   TestAssertIs "it is opened", the openProcesses, "/bin/echo"
   read from process "/bin/echo" until eof
   TestAssertIs "and read from", it, lf
end TestTheUserSaysYes
