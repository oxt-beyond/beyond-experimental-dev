script "CoreNetworkUrlOwnServer"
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

-- "get url" and "post" to a server the same script keeps, on a socket of
-- its own: the request waits for its answer while the server's messages
-- are delivered, many times over.
--
-- On Android the engine's socket thread tells the engine's thread that a
-- socket has data, and asks that its wait end. In LiveCode 9.6.3 that was
-- lost when the engine's thread was on its way to wait: the server heard
-- of the request only when the wait ended by itself, a minute later for
-- "post", and "get" timed out (now and then, on the emulator). OXT-Beyond
-- keeps it (Engine.breakWait).

constant kRoundTrips = 60
-- how long one round trip may take, with a server that answers at once
constant kTimeoutMilliseconds = 8000

local sPort, sRequests, sOldTimeout

on TestSetup
   local tLibUrl
   -- a "get url" of the server engine sends no messages while it waits
   TestSkipIf "environment", "server"
   if not TestIsInStandalone() then
      put TestGetEngineRepositoryPath() & "/ide-support/revliburl.livecodescript" into tLibUrl
      send "extensionInitialize" to stack tLibUrl
   end if
end TestSetup

on TestTearDown
   if sPort is not empty then
      close socket sPort
      put empty into sPort
   end if
   if sOldTimeout is not empty then
      set the socketTimeoutInterval to sOldTimeout
      put empty into sOldTimeout
   end if
end TestTearDown

private command StartServer
   TestSkipIfNot "sockets"
   put 0 into sRequests
   accept connections on port 0 with message "ownServerAccept"
   put it into sPort
   put the socketTimeoutInterval into sOldTimeout
   set the socketTimeoutInterval to kTimeoutMilliseconds
end StartServer

on ownServerAccept pSocket
   read from socket pSocket until crlf & crlf with message "ownServerHeaders"
end ownServerAccept

on ownServerHeaders pSocket, pData
   local tLength, tLine
   repeat for each line tLine in pData
      if tLine begins with "Content-Length:" then
         put word 2 of tLine into tLength
      end if
   end repeat
   if tLength is an integer and tLength > 0 then
      read from socket pSocket for tLength bytes with message "ownServerBody"
   else
      ownServerBody pSocket, empty
   end if
end ownServerHeaders

on ownServerBody pSocket, pData
   local tBody
   add 1 to sRequests
   put "answer" && sRequests && pData into tBody
   write "HTTP/1.1 200 OK" & crlf & "Content-Type: text/plain" & crlf & \
         "Content-Length:" && the number of bytes of tBody & crlf & "Connection: close" & crlf & crlf & tBody to socket pSocket
   close socket pSocket
end ownServerBody

-- so that the server's sockets are no concern of the test library
on socketClosed
end socketClosed

on socketError
end socketError

on TestGetUrlFromOwnServer
   local tTrip, tWrong, tSlowest, tStart, tTook, tData, tResult
   StartServer
   put 0 into tSlowest
   repeat with tTrip = 1 to kRoundTrips
      put the milliseconds into tStart
      get url ("http://127.0.0.1:" & sPort & "/trip" & tTrip)
      put it into tData
      put the result into tResult
      put the milliseconds - tStart into tTook
      put max(tSlowest, tTook) into tSlowest
      if tResult is not empty or tData is not ("answer" && tTrip & space) or tTook >= kTimeoutMilliseconds then
         put "trip" && tTrip & ":" && tTook && "ms, the result" && quote & tResult & quote & ", the answer" && quote & tData & quote & return after tWrong
      end if
   end repeat
   TestDiagnostic "the slowest of" && kRoundTrips && "took" && tSlowest && "ms"
   TestDiagnostic tWrong
   TestAssert "every get is answered, and none waits out its time", tWrong is empty
   TestAssert "the server heard each once", sRequests is kRoundTrips
end TestGetUrlFromOwnServer

on TestPostToOwnServer
   local tTrip, tWrong, tSlowest, tStart, tTook, tData, tResult
   StartServer
   put 0 into tSlowest
   repeat with tTrip = 1 to kRoundTrips
      put the milliseconds into tStart
      post ("body" & tTrip) to url ("http://127.0.0.1:" & sPort & "/trip")
      put it into tData
      put the result into tResult
      put the milliseconds - tStart into tTook
      put max(tSlowest, tTook) into tSlowest
      if tResult is not empty or tData is not ("answer" && tTrip && "body" & tTrip) or tTook >= kTimeoutMilliseconds then
         put "trip" && tTrip & ":" && tTook && "ms, the result" && quote & tResult & quote & ", the answer" && quote & tData & quote & return after tWrong
      end if
   end repeat
   TestDiagnostic "the slowest of" && kRoundTrips && "took" && tSlowest && "ms"
   TestDiagnostic tWrong
   TestAssert "every post is answered, and none waits out its time", tWrong is empty
   TestAssert "the server heard each once", sRequests is kRoundTrips
end TestPostToOwnServer
