script "CoreNetworkConnectionsFromOnePort"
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
One computer can come to several listeners of a stack from the same port. An FTP server
does that, which sends all its files from port 20, and the system of a client does it by
chance: of every 1,000 connections to this computer about one. LiveCode gave them all one
name, so that what a script read, wrote or closed for the second was the first. On Windows
a name ends in the number of a handle, which no other connection has.
*/

local sCame, sOpened, sHeard, sEnds

on TestSetup
   -- a browser's page cannot listen on a socket
   TestSkipIf "platform", "HTML5"
   -- the server engine does not watch its sockets
   TestSkipIf "environment", "server"
   put empty into sCame
   put empty into sOpened
   put empty into sHeard
   put empty into sEnds
end TestSetup

on TestTeardown
   local tSocket
   repeat for each line tSocket in the openSockets
      close socket tSocket
   end repeat
   wait 50 milliseconds with messages
end TestTeardown

on opCame pSocket, pListener
   put pSocket into sCame[pListener]
end opCame

on opOpened pSocket
   put true into sOpened[pSocket]
end opOpened

on opHeard pSocket, pData
   put line 1 of pData into sHeard[pSocket]
end opHeard

on opWritten pSocket
end opWritten

on socketClosed pSocket
   put "socketClosed" && pSocket & return after sEnds
end socketClosed

on socketError pSocket, pError
   put "socketError" && pSocket && pError & return after sEnds
end socketError

-- Handles messages until the array has that many parts
private command WaitFor @pArray, pCount, pWhat
   local tEnd
   put the milliseconds + 20000 into tEnd
   repeat until the number of elements of pArray >= pCount
      if the milliseconds > tEnd or sEnds is not empty then
         throw pWhat && "did not come" && line 1 of sEnds
      end if
      wait 10 milliseconds with messages
   end repeat
end WaitFor

-- Says something to each of these sockets, and each other end has to hear its own
private command TalkTo pWhat, pTo, pFrom
   local tKey
   put empty into sHeard
   repeat for each key tKey in pFrom
      read from socket pFrom[tKey] until return with message "opHeard"
   end repeat
   repeat for each key tKey in pTo
      write pWhat && tKey & return to socket pTo[tKey] with message "opWritten"
   end repeat
   WaitFor sHeard, the number of elements of pTo, pWhat
   repeat for each key tKey in pTo
      TestAssertIs pWhat && tKey, sHeard[pFrom[tKey]], pWhat && tKey
   end repeat
end TalkTo

on TestThreeListeners
   local tPort, tListener, tServers, tClients, tCount, tIsWindows, tNames
   put the platform is "Win32" into tIsWindows

   -- a port that nobody has
   accept connections on port 0 with message "opCame"
   put it into tPort
   close socket tPort

   repeat with tCount = 1 to 3
      accept connections on port 0 with message "opCame"
      put it into tListener
      put "127.0.0.1:" & tListener & "|client" & tCount into tClients[tCount]
      open socket from ":" & tPort to tClients[tCount] with message "opOpened"
      WaitFor sCame, tCount, "connection" && tCount
      WaitFor sOpened, tCount, "client" && tCount
      put sCame[tListener] into tServers[tCount]
      put tServers[tCount] & return after tNames
      TestAssert "connection" && tCount && "is open", tServers[tCount] is among the lines of the openSockets
   end repeat
   if not tIsWindows then
      TestAssertIs "the names of connections from one port", tNames, \
            "127.0.0.1:" & tPort & return & "127.0.0.1:" & tPort & "|2" & return & "127.0.0.1:" & tPort & "|3" & return
   end if

   TalkTo "said to the other end of", tServers, tClients
   TalkTo "heard from the other end of", tClients, tServers

   -- the second one is closed, and no other
   close socket tServers[2]
   repeat with tCount = 1 to 2000
      if sEnds is not empty then exit repeat
      wait 10 milliseconds with messages
   end repeat
   TestAssertIs "the second connection is closed", sEnds, "socketClosed" && tClients[2] & return
   put empty into sEnds
   delete variable tServers[2]
   delete variable tClients[2]
   TalkTo "said after that to the other end of", tServers, tClients
   TalkTo "heard after that from the other end of", tClients, tServers
end TestThreeListeners
