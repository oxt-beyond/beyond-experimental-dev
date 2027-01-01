script "CoreNetworkSocketReopen"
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
A script closes a socket and opens another one. The system gives the new one the
descriptor of the old one, by which the engine knew its sockets. So what it had
yet to say about the old one (its other end had closed it, say) was told of the
new one, which ended at once, with a socketError or a socketClosed that was not
its own. LiveCode did that, and OXT-Beyond up to 0.2.10.

An engine without a user interface (-ui), which runs these tests, had the fault on
Linux, macOS and Android. On Windows one with windows had it, which hears of a
socket in another way: the build runs this file there with such an engine
(run_engine_tests.py --with-windows). Both ends are in this process, so no test
needs a network.
*/

local sPort, sPeer, sEnds, sOpened, sHeard, sCame

on TestSetup
   -- a browser's page cannot listen on a socket
   TestSkipIf "platform", "HTML5"
   -- the server engine does not watch its sockets
   TestSkipIf "environment", "server"
   put empty into sPeer
   put empty into sEnds
   put empty into sOpened
   put empty into sHeard
   put 0 into sCame
   accept connections on port 0 with message "srAccepted"
   put it into sPort
end TestSetup

on TestTeardown
   local tSocket
   repeat for each line tSocket in the openSockets
      close socket tSocket
   end repeat
   __Pause 50
end TestTeardown

on srAccepted pSocket
   put pSocket into sPeer
   add 1 to sCame
end srAccepted

on srOpened pSocket
   put pSocket & return after sOpened
   add 1 to sCame
end srOpened

on srWrote pSocket
end srWrote

on srHeard pSocket, pData
   put pData & return after sHeard
end srHeard

on socketError pSocket, pError
   put "socketError" && pSocket && pError & return after sEnds
end socketError

on socketClosed pSocket
   put "socketClosed" && pSocket & return after sEnds
end socketClosed

-- Handles messages for pMilliseconds, in short steps
private command __Pause pMilliseconds
   local tEnd
   put the milliseconds + pMilliseconds into tEnd
   repeat until the milliseconds >= tEnd
      wait 10 milliseconds with messages
   end repeat
end __Pause

-- As long, but without handling anything, so that the engine cannot say what has
-- happened to its sockets
private command __BeBusy pMilliseconds
   local tEnd
   put the milliseconds + pMilliseconds into tEnd
   repeat until the milliseconds >= tEnd
   end repeat
end __BeBusy

-- The engine's thread for its sockets can be late on a busy computer, so a pause is
-- not enough before what is to come. With one of 40 milliseconds the last of what
-- was sent was heard after the test had ended. And the other end of a connection
-- that came only in the next round was taken for that of the next connection, and
-- closed: the test had ended the socket itself.

-- Handles messages until that much has been heard of what was sent
private command __WaitForHeard pCount
   local tEnd
   put the milliseconds + 20000 into tEnd
   repeat until the number of words of sHeard >= pCount or the milliseconds > tEnd
      wait 10 milliseconds with messages
   end repeat
end __WaitForHeard

-- Handles messages until that many ends of connections have come (each has two), or
-- one has ended
private command __WaitForEndsOfConnections pCount
   local tEnd
   put the milliseconds + 20000 into tEnd
   repeat until sCame >= pCount or sEnds is not empty or the milliseconds > tEnd
      wait 10 milliseconds with messages
   end repeat
end __WaitForEndsOfConnections

private function __Client pID
   return "127.0.0.1:" & sPort & "|" & pID
end __Client

-- Opens a socket, and waits until its other end (sPeer) is there
private command __Connect pID
   local tEnd
   put empty into sPeer
   open socket to __Client(pID) with message "srOpened"
   put the milliseconds + 20000 into tEnd
   repeat until sPeer is not empty and __Client(pID) is among the lines of sOpened
      if the milliseconds > tEnd then
         throw "the connection was not made"
      end if
      wait 10 milliseconds with messages
   end repeat
end __Connect

-- Closes the other end of an open socket, and that socket too when the engine knows
-- of its end but has not said so
private command __EndBoth pID
   close socket sPeer
   write "too late" to socket __Client(pID) with message "srWrote"
   __BeBusy 20
   close socket __Client(pID)
end __EndBoth

on TestOpenInPlaceOfOneThatHasEnded
   local tTry, tName, tNames, tGone, tCome
   repeat with tTry = 1 to 10
      __Connect "old" & tTry
      put empty into sEnds
      __EndBoth "old" & tTry
      -- (two, as the other end has left its descriptor, too)
      put sCame + 4 into tCome
      repeat for each item tName in "one,two"
         open socket to __Client(tName & tTry) with message "srOpened"
         put __Client(tName & tTry) & return after tNames
      end repeat
      __Pause 60
      __WaitForEndsOfConnections tCome
      if sEnds is not empty then
         TestDiagnostic "round" && tTry & ":" && line 1 of sEnds
         put sEnds after tGone
      end if
   end repeat
   TestAssert "none of the new sockets is told of an end", tGone is empty
   put empty into tGone
   repeat for each line tName in tNames
      if tName is not among the lines of sOpened or tName is not among the lines of the openSockets then
         put tName & return after tGone
      end if
   end repeat
   TestAssert "all 20 of them are open", tGone is empty and the number of lines of tNames is 20
end TestOpenInPlaceOfOneThatHasEnded

-- A listener in place of a socket that has ended hears those who come
on TestListenInPlaceOfOneThatHasEnded
   local tTry, tFirstPort, tGone, tSent
   put sPort into tFirstPort
   repeat with tTry = 1 to 10
      put tFirstPort into sPort
      __Connect "old" & tTry
      put empty into sEnds
      __EndBoth "old" & tTry
      accept connections on port 0 with message "srAccepted"
      put it into sPort
      __Pause 40
      if sPort is not among the lines of the openSockets or sEnds is not empty then
         TestDiagnostic "round" && tTry & ":" && line 1 of sEnds
         put sPort & return after tGone
         next repeat
      end if
      __Connect "new" & tTry
      read from socket sPeer until return with message "srHeard"
      write tTry & return to socket __Client("new" & tTry) with message "srWrote"
      add 1 to tSent
      __WaitForHeard tSent
      if the number of words of sHeard < tSent then
         TestDiagnostic "round" && tTry & ": not heard in 20 seconds" && line 1 of sEnds
         exit repeat
      end if
      -- (nothing of it is left for the next round: the system now and then uses the same
      -- port for two connections to different listeners, and LiveCode gives them one name:
      -- connections-from-one-port)
      close socket __Client("new" & tTry)
      close socket sPeer
      close socket sPort
   end repeat
   TestAssert "every listener is there", tGone is empty
   replace return & return with return in sHeard
   TestAssert "and hears what is sent to it", the number of lines of sHeard is 10
end TestListenInPlaceOfOneThatHasEnded
