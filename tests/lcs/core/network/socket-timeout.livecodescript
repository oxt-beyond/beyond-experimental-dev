script "CoreNetworkSocketTimeout"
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

-- A socket that waits for a peer that says nothing gets socketTimeout,
-- every time, while the script is in "wait for messages". These tests
-- run without a user interface (-ui), where the wait is OXTUIDC::wait:
-- there, on Windows, a pass of the wait that fell exactly on the
-- socket's time limit kept that time for ever, so no timeout and no
-- pending message came any more and the engine went round in the wait
-- (found 2026-12-12: a libURL post to a server that did not answer
-- hung about two times in three). Many short limits, so that some
-- pass falls on one. The server is this process: a socket that accepts
-- and never answers.

local sPort, sTimeouts, sReads, sOldInterval, sTickling

on TestSetup
   -- a browser's page cannot listen on a socket
   TestSkipIf "platform", "HTML5"
   put the socketTimeoutInterval into sOldInterval
   put 0 into sTimeouts
   put 0 into sReads
   accept connections on port 0 with message "timeoutServerAccept"
   put it into sPort
end TestSetup

on TestTeardown
   local tSocket
   put false into sTickling
   if sOldInterval is not empty then set the socketTimeoutInterval to sOldInterval
   repeat for each line tSocket in the openSockets
      close socket tSocket
   end repeat
   put empty into sPort
end TestTeardown

-- the server: takes the connection and says nothing
on timeoutServerAccept pSocket
end timeoutServerAccept

on timeoutClientOpened pSocket
   read from socket pSocket with message "timeoutClientRead"
end timeoutClientOpened

on timeoutClientRead pSocket, pData
   add 1 to sReads
end timeoutClientRead

on socketTimeout pSocket
   add 1 to sTimeouts
   if pSocket is among the lines of the openSockets then close socket pSocket
end socketTimeout

-- A message that comes round ten times a second while a test waits, as
-- libURL's own (ulTickleMe) does while it has a socket open. On Android
-- a wait with nothing pending is not woken for a socket's time limit
-- (LiveCode 9.6.3's engine does the same), so a script that waits on a
-- socket there keeps a message pending; on Windows the wait stopped
-- with one pending just the same.
on timeoutTickle
   if sTickling is true then send "timeoutTickle" to me in 100 milliseconds
end timeoutTickle

on TestSocketTimeoutWhileWaitingForMessages
   local tTry, tBefore, tStart, tSlowest, tTook
   set the socketTimeoutInterval to 40
   put true into sTickling
   send "timeoutTickle" to me in 100 milliseconds
   put 0 into tSlowest
   repeat with tTry = 1 to 60
      put sTimeouts into tBefore
      put the milliseconds into tStart
      open socket to ("127.0.0.1:" & sPort & "|" & tTry) with message "timeoutClientOpened"
      -- (as libURL waits for a server's answer)
      repeat while sTimeouts is tBefore
         wait for messages
      end repeat
      put the milliseconds - tStart into tTook
      if tTook > tSlowest then put tTook into tSlowest
   end repeat
   put false into sTickling
   TestDiagnostic "60 timeouts of 40 ms, the slowest after" && tSlowest && "ms"
   TestAssert "a socket whose peer says nothing gets socketTimeout, each of 60 times", sTimeouts >= 60
   TestAssert "none of them read anything", sReads is 0
   TestAssert "each in good time", tSlowest < 5000
end TestSocketTimeoutWhileWaitingForMessages

-- A message sent for later comes while a socket waits past its limit:
-- the clock of the wait goes on.
on timeoutLater
   add 1 to sReads
end timeoutLater

on TestPendingMessagesComeWhileASocketWaits
   local tTry, tBefore
   set the socketTimeoutInterval to 30
   put 0 into sReads
   repeat with tTry = 1 to 40
      put sTimeouts into tBefore
      send "timeoutLater" to me in 90 milliseconds
      open socket to ("127.0.0.1:" & sPort & "|later" & tTry) with message "timeoutClientOpened"
      repeat while sReads < tTry
         wait for messages
      end repeat
   end repeat
   TestAssert "a message sent for later came each of 40 times", sReads is 40
   -- (how many of the sockets were timed out before their message came
   -- is a matter of timing: a connection that takes long starts its
   -- limit late, and on Android a limit is noticed only when something
   -- else wakes the wait. The test above holds the timeouts.)
   TestDiagnostic "socket timeouts meanwhile:" && sTimeouts
end TestPendingMessagesComeWhileASocketWaits
