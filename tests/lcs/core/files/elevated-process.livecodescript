script "CoreFilesElevatedProcess"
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

/*
Programs that are opened with more rights, on Linux. gksu asks the user for a password and runs
them; here one of that name runs them as they are.
*/

local sFolder, sPath

on TestSetup
   TestSkipIfNot "platform", "Linux"
   TestSkipIfNot "shell"
   put TestMakeFolder() into sFolder
   put $PATH into sPath
   put sFolder & ":" & sPath into $PATH
end TestSetup

on TestTeardown
   if sFolder is not empty then
      put sPath into $PATH
      TestRemoveFolder sFolder
      put empty into sFolder
   end if
end TestTeardown

-- what gksu does here
private command MakeProgram pWhat
   put "#!/bin/sh" & linefeed & pWhat & linefeed into URL ("binfile:" & sFolder & "/gksu")
   get shell("chmod 755" && quote & sFolder & "/gksu" & quote)
end MakeProgram

on TestElevatedProcess
   local tProgram, tCommand
   MakeProgram "eval " & quote & "exec $2" & quote
   put sFolder & "/program" into tProgram
   put "#!/bin/sh" & linefeed & "echo " & quote & "$1+$2" & quote & linefeed & "read line" & linefeed & "echo " & quote & "got $line" & quote & linefeed into URL ("binfile:" & tProgram)
   get shell("chmod 755" && quote & tProgram & quote)
   put tProgram && "one" && quote & "two words" & quote into tCommand
   open elevated process tCommand for update
   TestAssertIs "it opens", the result, empty
   TestAssert "and is one of those that are open", tCommand is among the lines of the openProcesses
   read from process tCommand for 1 line
   TestAssertIs "what it was given", it, "one+two words" & linefeed
   write "a line" & linefeed to process tCommand
   read from process tCommand until eof
   TestAssertIs "what it is told", it, "got a line" & linefeed
   close process tCommand
   TestAssert "and it is closed", tCommand is not among the lines of the openProcesses
end TestElevatedProcess

on TestNobodyGivesMoreRights
   MakeProgram "exit 1"
   open elevated process "/bin/echo words" for read
   TestAssert "the user says no", "/bin/echo words" is not among the lines of the openProcesses
   delete file (sFolder & "/gksu")
   put sFolder into $PATH
   open elevated process "/bin/echo words" for read
   TestAssert "there is no gksu", "/bin/echo words" is not among the lines of the openProcesses
end TestNobodyGivesMoreRights
