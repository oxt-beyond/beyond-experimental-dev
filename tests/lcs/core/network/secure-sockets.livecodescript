script "CoreNetworkSecureSockets"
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

-- Encrypted connections, to a server of this computer with certificates of its own
-- (_secure-server.py makes both): what is written and read, which certificates are
-- taken, and what a script is told when one is not.
--
-- The names of certificates, and refusals at every moment of a connection, are looked
-- at in tools/ci/tls_host_check.py and its neighbours too.

local sFolder, sProgram, sCertificates, sInterval
local sRead, sError, sOpened, sClosed, sCame

on TestSetup
   local tProgram
   TestSkipIfNot "platform", "Linux"
   TestSkipIf "environment", "server"
   if shell("python3 -c 'import ssl; print(1)' 2>/dev/null && openssl version >/dev/null 2>&1 && echo 2") is not (1 & return & 2 & return) then
      TestSkip "encrypted connections", "no python3 with ssl, or no openssl command"
      exit to top
   end if
   put the sslCertificates into sCertificates
   put the socketTimeoutInterval into sInterval
   set the socketTimeoutInterval to 15000
   put TestMakeFolder() into sFolder
   put the filename of me into tProgram
   set the itemDelimiter to "/"
   put "_secure-server.py" into item -1 of tProgram
   put "python3" && quote & tProgram & quote && quote & sFolder & quote into sProgram
   open process sProgram for text update
   read from process sProgram until return in 30 seconds
   if it is not ("ready" & return) then throw "no server:" && it
   _Forget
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

private command _Forget
   put empty into sRead
   put empty into sError
   put empty into sOpened
   put empty into sClosed
   put empty into sCame
end _Forget

-- The address of a new server; what pNames and pHow are is in _secure-server.py
private function _Server pNames, pHow
   write pNames && pHow & return to process sProgram
   read from process sProgram until return in 30 seconds
   if it is empty then throw "no port"
   return "127.0.0.1:" & line 1 of it
end _Server

on scOpened pSocket
   put "opened" into sOpened
end scOpened

on scRead pSocket, pData
   put pData after sRead
end scRead

on scWrote pSocket
end scWrote

on scCame pSocket
   put pSocket into sCame
end scCame

on socketError pSocket, pError
   put pError into sError
end socketError

on socketClosed pSocket
   put "closed" into sClosed
end socketClosed

-- Until something was read, or an error came
private command _WaitForAnswer
   local tEnd
   put the milliseconds + 15000 into tEnd
   wait until sRead is not empty or sError is not empty or sClosed is not empty or the milliseconds > tEnd with messages
end _WaitForAnswer

-- pSaid in one line
private function _Line pSaid
   replace return with " / " in pSaid
   return pSaid
end _Line

-- What a server says to somebody who connects with pHow ("with verification" ...), or
-- "error:" and what the script is told
private function _Connect pServer, pHow
   local tSocket, tSaid
   _Forget
   put pServer & "|" & the number of lines of the openSockets + random(1000000) into tSocket
   do "open secure socket tSocket with message" && quote & "scOpened" & quote && pHow
   write "good morning" & lf to socket tSocket with message "scWrote"
   read from socket tSocket until lf with message "scRead"
   _WaitForAnswer
   if sError is empty and sRead is not empty then
      read from socket tSocket until lf
      put sRead & it into tSaid
   else put "error:" && sError into tSaid
   if tSocket is among the lines of the openSockets then close socket tSocket
   wait 20 milliseconds with messages
   return tSaid
end _Connect

private command _Trust
   set the sslCertificates to sFolder & "/authority.pem"
end _Trust

on TestTalk
   local tServer, tSocket, tText
   put _Server("IP:127.0.0.1", "tls") into tServer
   _Trust
   TestAssertIs "with verification", _Connect(tServer, "with verification"), "hello" & lf & "GOOD MORNING" & lf
   TestAssertIs "without verification", _Connect(tServer, "without verification"), "hello" & lf & "GOOD MORNING" & lf
   -- and more than a packet has, both ways
   open secure socket tServer with message "scOpened" with verification
   write "one" & lf to socket tServer
   repeat 3000
      put "abcdefghijklmnopqrstuvwxyz 0123456789" after tText
   end repeat
   write tText & lf to socket tServer
   TestAssertIs "a long text is written", the result, empty
   read from socket tServer until lf
   TestAssertIs "the first line", it, "hello" & lf
   read from socket tServer until lf
   TestAssertIs "a short one comes back", it, "ONE" & lf
   read from socket tServer until lf
   TestAssertIs "the long text comes back", md5Digest(it), md5Digest(toUpper(tText) & lf)
   TestAssertIs "the script was told that it is open", sOpened, "opened"
   close socket tServer
end TestTalk

-- Without a message, each command waits until it is done
on TestTalkWithoutMessages
   local tServer
   put _Server("IP:127.0.0.1", "tls") into tServer
   _Trust
   open secure socket tServer with verification
   TestAssertIs "it is open", the result, empty
   write "one" & lf & "two" & lf to socket tServer
   read from socket tServer until lf
   TestAssertIs "the first line", it, "hello" & lf
   read from socket tServer for 4 chars
   TestAssertIs "what is read by its length", it, "ONE" & lf
   read from socket tServer until lf
   TestAssertIs "the rest", it, "TWO" & lf
   close socket tServer
   TestAssertIs "it is closed", tServer is among the lines of the openSockets, false
end TestTalkWithoutMessages

-- A connection that is encrypted later, as mail servers have it
on TestSecureAnOpenSocket
   local tServer, tHow
   put _Server("IP:127.0.0.1", "later") into tServer
   _Trust
   repeat for each item tHow in "with verification,without verification"
      open socket tServer
      write "STARTTLS" & lf to socket tServer
      read from socket tServer until lf
      TestAssertIs "the server is ready", it, "yes" & lf
      do "secure socket tServer" && tHow
      TestAssertIs "it is encrypted now", the result, empty
      read from socket tServer until lf
      TestAssertIs "the first line," && tHow, it, "hello" & lf
      write "secret" & lf to socket tServer
      read from socket tServer until lf
      TestAssertIs "an answer," && tHow, it, "SECRET" & lf
      close socket tServer
   end repeat
   secure socket tServer
   TestAssertIs "one that is not open", the result, "socket is not open"
end TestSecureAnOpenSocket

-- A certificate that nobody here trusts. The script is told whose it is
on TestUntrusted
   local tServer, tSaid
   put _Server("IP:127.0.0.1", "tls") into tServer
   set the sslCertificates to empty
   put _Connect(tServer, "with verification") into tSaid
   TestAssert "it is refused:" && _Line(tSaid), tSaid begins with "error: "
   TestAssert "and the script is told whose certificate it is", "Test authority" is in tSaid and "Error with certificate" is in tSaid
   TestAssertIs "without verification it is taken", _Connect(tServer, "without verification"), "hello" & lf & "GOOD MORNING" & lf
end TestUntrusted

-- A list with more lines than 16 bits can count. The second of them has no file
on TestVeryManyCertificates
   local tLines, tSaid
   put "no-such-file" & return into tLines
   repeat 17 times
      put tLines after tLines
   end repeat
   set the sslCertificates to sFolder & "/authority.pem" & return & tLines
   put _Connect(_Server("IP:127.0.0.1", "tls"), "with verification") into tSaid
   TestAssert "the script is told which has no file:" && _Line(tSaid), tSaid begins with "error: " and "no-such-file" is in tSaid
   _Trust
   TestAssertIs "a short list is read again", _Connect(_Server("IP:127.0.0.1", "tls"), "with verification"), "hello" & lf & "GOOD MORNING" & lf
end TestVeryManyCertificates

private command _CheckName pNames, pHost, pTaken
   local tSaid, tServer
   put _Server(pNames, "tls") into tServer
   put _Connect(tServer, "with verification for host" && quote & pHost & quote) into tSaid
   if pTaken then TestAssertIs pNames && "is" && pHost, tSaid, "hello" & lf & "GOOD MORNING" & lf
   else TestAssert pNames && "is not" && pHost & ":" && _Line(tSaid), tSaid begins with "error: "
end _CheckName

on TestNames
   _Trust
   _CheckName "DNS:one.example", "one.example", true
   _CheckName "DNS:one.example", "ONE.example", true
   _CheckName "DNS:one.example", "two.example", false
   _CheckName "DNS:one.example,DNS:two.example", "two.example", true
   _CheckName "DNS:*.example.org", "www.example.org", true
   _CheckName "DNS:*.example.org", "example.org", false
   _CheckName "CN=three.example", "three.example", true
   _CheckName "CN=three.example", "one.example", false
   _CheckName "CN=*.example.org", "mail.example.org", true
end TestNames

on TestNamesOfAddresses
   _Trust
   _CheckName "IP:127.0.0.1", "127.0.0.1", true
   _CheckName "IP:127.0.0.2", "127.0.0.1", false
   -- (the host is the one of the socket, when no other is asked for)
   TestAssert "a name for another host", _Connect(_Server("DNS:one.example", "tls"), "with verification") begins with "error: "
end TestNamesOfAddresses

-- A server that doesn't speak as one should
on TestNoSecureServer
   local tSaid
   _Trust
   put _Connect(_Server("-", "plain"), "with verification") into tSaid
   TestAssert "a server that doesn't encrypt:" && _Line(tSaid), tSaid begins with "error:"
   put _Connect(_Server("-", "ends"), "with verification") into tSaid
   TestAssert "a server that ends the connection:" && _Line(tSaid), tSaid begins with "error:"
end TestNoSecureServer

-- The engine has no certificate to show. A server that wants one ends the connection,
-- and nobody can connect to a secure port of a script
on TestNoCertificateOfOurs
   local tSaid, tPort, tServer
   _Trust
   put _Connect(_Server("IP:127.0.0.1", "asks"), "with verification") into tSaid
   TestAssert "a server that wants a certificate:" && _Line(tSaid), tSaid begins with "error:"
   _Forget
   accept secure connections on port 0 with message "scCame"
   put it into tPort
   TestAssert "the port" && tPort, tPort is an integer
   put "127.0.0.1:" & tPort into tServer
   open secure socket tServer with message "scOpened" without verification
   write "hello" & lf to socket tServer with message "scWrote"
   _WaitForAnswer
   TestAssert "somebody came", sCame is not empty
   if sCame is not empty then
      read from socket sCame until lf with message "scRead"
      _WaitForAnswer
   end if
   TestAssertIs "nothing was said", sRead, empty
   TestAssert "and the script was told:" && _Line(sError & sClosed), sError is not empty or sClosed is not empty
end TestNoCertificateOfOurs
