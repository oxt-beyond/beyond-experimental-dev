script "CoreNetworkSecureSocketsReadFirst"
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

-- A secure connection that is read from before anything is written to it. Servers for mail
-- speak first. (The connection began with what was written only, so the read waited for
-- nothing until its time was over.)

local sFolder, sProgram, sCertificates, sInterval
local sRead, sError

on TestSetup
   TestSkipIfNot "platform", "Linux"
   TestSkipIf "environment", "server"
   if shell("python3 -c 'import ssl; print(1)' 2>/dev/null && openssl version >/dev/null 2>&1 && echo 2") is not (1 & return & 2 & return) then
      TestSkip "encrypted connections", "no python3 with ssl, or no openssl command"
      exit to top
   end if
   put the sslCertificates into sCertificates
   put the socketTimeoutInterval into sInterval
   put TestMakeFolder() into sFolder
   local tProgram
   put the effective filename of me into tProgram
   set the itemDelimiter to "/"
   put "_secure-server.py" into item -1 of tProgram
   put "python3" && quote & tProgram & quote && quote & sFolder & quote into sProgram
   open process sProgram for text update
   read from process sProgram until return in 30 seconds
   if it is not ("ready" & return) then throw "no server:" && it
   set the sslCertificates to sFolder & "/authority.pem"
   set the socketTimeoutInterval to 5000
   put empty into sRead
   put empty into sError
end TestSetup

on TestTeardown
   local tSocket
   repeat for each line tSocket in the openSockets
      close socket tSocket
   end repeat
   if sProgram is among the lines of the openProcesses then close process sProgram
   if sFolder is not empty then
      set the sslCertificates to sCertificates
      set the socketTimeoutInterval to sInterval
      TestRemoveFolder sFolder
   end if
end TestTeardown

-- The address of a new server, whose certificate has these names (_secure-server.py says
-- what pHow can be)
private function Server pNames, pHow
   write pNames && pHow & return to process sProgram
   read from process sProgram until return in 30 seconds
   if it is empty then throw "no port"
   return "127.0.0.1:" & line 1 of it
end Server

on rfOpened pSocket
end rfOpened

on rfRead pSocket, pData
   put pData after sRead
end rfRead

on socketError pSocket, pError
   put pError into sError
end socketError

-- until the server has said this much, or an error came
private command WaitForLines pCount
   local tEnd
   put the milliseconds + 8000 into tEnd
   wait until the number of lines of sRead >= pCount or sError is not empty or the milliseconds > tEnd with messages
end WaitForLines

on TestReadFirst
   local tServer
   put Server("IP:127.0.0.1", "tls") into tServer
   open secure socket tServer with verification
   read from socket tServer until lf
   TestAssertIs "what the server says first", the result & "/" & it, "/hello" & lf
   write "and then" & lf to socket tServer
   read from socket tServer until lf
   TestAssertIs "and its answer", the result & "/" & it, "/AND THEN" & lf
end TestReadFirst

on TestReadFirstWithMessage
   local tServer
   put Server("IP:127.0.0.1", "tls") into tServer
   open secure socket tServer with message "rfOpened" with verification
   read from socket tServer until lf with message "rfRead"
   WaitForLines 1
   TestAssertIs "what the server says first", sError & "/" & sRead, "/hello" & lf
   write "and then" & lf to socket tServer with message "rfOpened"
   read from socket tServer until lf with message "rfRead"
   WaitForLines 2
   TestAssertIs "and its answer", sError & "/" & sRead, "/hello" & lf & "AND THEN" & lf
end TestReadFirstWithMessage

-- a while after the connection is there
on TestReadLaterWithMessage
   local tServer
   put Server("IP:127.0.0.1", "tls") into tServer
   open secure socket tServer with message "rfOpened" with verification
   wait 200 milliseconds with messages
   read from socket tServer until lf with message "rfRead"
   WaitForLines 1
   TestAssertIs "what the server says first", sError & "/" & sRead, "/hello" & lf
end TestReadLaterWithMessage

-- one that is made a secure one later, as mail does with STARTTLS
on TestReadFirstOnceItIsSecure
   local tServer, tHow
   repeat for each item tHow in "waits,with a message"
      put empty into sRead
      put Server("IP:127.0.0.1", "later") into tServer
      open socket tServer
      write "STARTTLS" & lf to socket tServer
      read from socket tServer until lf
      TestAssertIs tHow & ": not yet", it, "yes" & lf
      secure socket tServer with verification
      if tHow is "waits" then
         read from socket tServer until lf
         put it into sRead
      else
         read from socket tServer until lf with message "rfRead"
         WaitForLines 1
      end if
      TestAssertIs tHow & ": what the server says then", sError & "/" & sRead, "/hello" & lf
   end repeat
end TestReadFirstOnceItIsSecure

-- A certificate for somebody else is refused, whoever speaks first
on TestReadFirstFromSomebodyElse
   local tServer
   put Server("DNS:somebody.example", "tls") into tServer
   open secure socket tServer with verification
   read from socket tServer until lf
   TestAssertIs "nothing is read, and why", the result & "/" & it, "application verification failure/"

   put Server("DNS:somebody.example", "tls") into tServer
   open secure socket tServer with message "rfOpened" with verification
   read from socket tServer until lf with message "rfRead"
   WaitForLines 1
   TestAssertIs "nothing is read, with a message", sRead, empty
   TestAssertIs "and why, with a message", sError, "application verification failure"
end TestReadFirstFromSomebodyElse
