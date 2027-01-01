script "CoreNetworkSocket"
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
What scripts see of "open socket", "accept connections" and the commands that
go with them: the results they set, how much each kind of read takes, which
messages come and in what order, and what is left when one end closes. Both
ends are in this process, so no test needs a network. The answers are those the
engine gave before its socket code was taken apart (engine/src/socket_*.cpp).

Datagrams have tests of their own (datagram.livecodescript), as have secure
sockets (tools/ci/tls_host_check.py, tools/ci/tls_write_check.py) and the
socketTimeoutInterval (socket-timeout.livecodescript).

Every message that a socket sends is a line of sMessages, which _Expect compares.
The number of the port and the name of the accepted end differ from run to run:
they are PORT and PEER there.
*/

constant kWaitSeconds = 20

local sPort, sPeer, sMessages, sOldInterval, sOldInterface
local sOpened, sAnswers

on TestSetup
   -- a browser's page cannot listen on a socket
   TestSkipIf "platform", "HTML5"
   -- the server engine does not watch its sockets
   TestSkipIf "environment", "server"
   put the socketTimeoutInterval into sOldInterval
   put the defaultNetworkInterface into sOldInterface
   put empty into sPort
   put empty into sPeer
   put empty into sMessages
end TestSetup

on TestTeardown
   local tSocket
   if sOldInterval is not empty then
      set the socketTimeoutInterval to sOldInterval
      set the defaultNetworkInterface to sOldInterface
   end if
   repeat for each line tSocket in the openSockets
      close socket tSocket
   end repeat
   _Pause 50
end TestTeardown

----------------------------------------------------------------------
-- The messages

private command _Note pMessage, pSocket, pMore
   local tLine
   put pMessage && pSocket into tLine
   if sPeer is not empty then replace sPeer with "PEER" in tLine
   if sPort is not empty then replace ":" & sPort with ":PORT" in tLine
   if pMore is not empty then put space & pMore after tLine
   put tLine & return after sMessages
end _Note

on skAccepted pSocket, pPort
   put pSocket into sPeer
   _Note "accepted", pSocket
   if pPort is not sPort then _Note "but by", pPort
end skAccepted

on skOpened pSocket
   _Note "opened", pSocket
end skOpened

on skRead pSocket, pData
   _Note "read", pSocket, _Quoted(pData)
end skRead

on skRead2 pSocket, pData
   _Note "read2", pSocket, _Quoted(pData)
end skRead2

on skWrote pSocket
   _Note "wrote", pSocket
end skWrote

on skWrote2 pSocket
   _Note "wrote2", pSocket
end skWrote2

on socketClosed pSocket
   _Note "socketClosed", pSocket
end socketClosed

on socketError pSocket, pError
   _Note "socketError", pSocket, _Quoted(pError)
end socketError

on socketTimeout pSocket
   _Note "socketTimeout", pSocket
end socketTimeout

-- A text of one line that shows where pData begins and ends
private function _Quoted pData
   replace return with "<LF>" in pData
   replace numToCodepoint(13) with "<CR>" in pData
   replace numToCodepoint(0) with "<NUL>" in pData
   return "[" & pData & "]"
end _Quoted

-- Handles messages for pMilliseconds, in short steps: a message that a socket
-- sends must not have to wait for the end of a longer one here
-- (TestMessagesComeDuringAWait has the longer ones).
private command _Pause pMilliseconds
   local tEnd
   put the milliseconds + pMilliseconds into tEnd
   repeat until the milliseconds >= tEnd
      wait 10 milliseconds with messages
   end repeat
end _Pause

-- Waits until the messages that came are pExpected, a line each, and then a
-- moment for one too many. The messages of two sockets can come in either order:
-- with pAnyOrder both are sorted.
private command _Expect pDescription, pExpected, pAnyOrder
   local tEnd, tMessages
   if the last char of pExpected is return then delete the last char of pExpected
   if pAnyOrder then sort lines of pExpected
   put the milliseconds + kWaitSeconds * 1000 into tEnd
   repeat until the milliseconds >= tEnd
      put sMessages into tMessages
      if the last char of tMessages is return then delete the last char of tMessages
      if the number of lines of tMessages >= the number of lines of pExpected then
         exit repeat
      end if
      wait 10 milliseconds with messages
   end repeat
   _Pause 60
   put sMessages into tMessages
   if the last char of tMessages is return then delete the last char of tMessages
   if pAnyOrder then sort lines of tMessages
   TestAssertIs pDescription, tMessages, pExpected
   put empty into sMessages
end _Expect

-- Waits until a message that begins with pMessage has come
private function _WaitFor pMessage
   local tEnd, tLine
   put the milliseconds + kWaitSeconds * 1000 into tEnd
   repeat until the milliseconds >= tEnd
      repeat for each line tLine in sMessages
         if tLine begins with pMessage then
            return true
         end if
      end repeat
      wait 10 milliseconds with messages
   end repeat
   return false
end _WaitFor

----------------------------------------------------------------------
-- The two ends

private command _Listen
   accept connections on port 0 with message "skAccepted"
   if the result is not empty then
      throw "cannot listen:" && the result
   end if
   put it into sPort
end _Listen

-- The name of this end of a connection to the listener
private function _Client pID
   if pID is empty then
      return "127.0.0.1:" & sPort
   end if
   return "127.0.0.1:" & sPort & "|" & pID
end _Client

-- Two ends of one connection: _Client() and sPeer
private command _Connect
   if sPort is empty then _Listen
   open socket to _Client()
   if the result is not empty then
      throw "cannot connect:" && the result
   end if
   if not _WaitFor("accepted") then
      throw "the connection was not accepted"
   end if
   put empty into sMessages
end _Connect

private function _IsOpen pSocket
   return pSocket is among the lines of the openSockets
end _IsOpen

-- Waits until pSocket has left the openSockets
private function _WaitUntilGone pSocket
   local tEnd
   put the milliseconds + kWaitSeconds * 1000 into tEnd
   repeat while _IsOpen(pSocket)
      if the milliseconds >= tEnd then
         return false
      end if
      wait 10 milliseconds with messages
   end repeat
   return true
end _WaitUntilGone

-- Sends pData to the accepted end, and waits until all of it can be read there
private command _Send pData
   write pData to socket _Client()
   if the result is not empty then
      throw "cannot write:" && the result
   end if
   _Pause 50
end _Send

----------------------------------------------------------------------
-- Listening

on TestAcceptOnAnyPort
   accept connections on port 0 with message "skAccepted"
   TestAssertIs "accept: the result", the result, empty
   TestAssert "it is the port", it is an integer and it > 0 and it < 65536
   TestAssertIs "the socket is named after the port", the openSockets, it
   put it into sPort

   close socket sPort
   TestAssertIs "close: the result", the result, empty
   TestAssertIs "a listener that is closed is not listed", the openSockets, empty

   -- what is connected to it keeps nobody from listening there again
   accept connections on port sPort with message "skAccepted"
   TestAssertIs "listen again: the result", the result, empty
   TestAssertIs "and it", it, sPort
   _Connect
   close socket sPort
   _Pause 50
   accept connections on port sPort with message "skAccepted"
   TestAssertIs "listen again with a connection left: the result", the result, empty
   TestAssertIs "and it", it, sPort
end TestAcceptOnAnyPort

on _AcceptOnNoPort
   accept connections on port 70000 with message "skAccepted"
end _AcceptOnNoPort

on TestAcceptOnNoPort
   TestAssertThrow "there is no port 70000", "_AcceptOnNoPort", the long id of me, "EE_ACCEPT_BADEXP"
end TestAcceptOnNoPort

-- How many descriptors the engine has (Linux)
private function _Descriptors
   return the number of lines of shell("ls /proc/" & the processID & "/fd")
end _Descriptors

on TestAcceptWhereItCannot
   local tBefore, tResult
   TestSkipIfNot "platform", "Linux"
   put _Descriptors() into tBefore
   repeat 5 times
      -- another computer's address
      set the defaultNetworkInterface to "192.0.2.1"
      accept connections on port 0 with message "skAccepted"
      put the result into tResult
      set the defaultNetworkInterface to empty
   end repeat
   TestAssertIs "the result", tResult, "Error binding socket"
   TestAssertIs "and it", it, empty
   TestAssertIs "nothing is left of it", _Descriptors(), tBefore
end TestAcceptWhereItCannot

on TestAcceptedEnd
   _Listen
   open socket to _Client() with message "skOpened"
   TestAssertIs "open with message: the result", the result, empty
   _Expect "both ends are told", "accepted PEER" & return & "opened 127.0.0.1:PORT", true

   local tNames
   put the openSockets into tNames
   TestAssertIs "three sockets are listed", the number of lines of tNames, 3
   TestAssertIs "the listener first", line 1 of tNames, sPort
   TestAssert "the connection by the name it was opened with", _Client() is among the lines of tNames
   TestAssert "the accepted end by its address", sPeer is among the lines of tNames
   set the itemDelimiter to ":"
   TestAssertIs "which is this computer's", item 1 of sPeer, "127.0.0.1"

   TestAssertIs "hostAddress of the connection", hostAddress(_Client()), "127.0.0.1"
   TestAssertIs "hostAddress of the accepted end", hostAddress(sPeer), "127.0.0.1"
   TestAssertIs "hostAddress of the listener", hostAddress(sPort), "0.0.0.0"
   TestAssertIs "hostAddress of no socket", hostAddress("nobody:1"), "not an open socket"
   if the platform is not "android" then
      TestAssertIs "peerAddress of the connection", peerAddress(_Client()), "127.0.0.1"
      TestAssertIs "peerAddress of the accepted end", peerAddress(sPeer), "127.0.0.1"
      TestAssertIs "peerAddress of the listener", peerAddress(sPort), empty
      TestAssertIs "peerAddress of no socket", peerAddress("nobody:1"), "not an open socket"
   end if
end TestAcceptedEnd

on TestReadFromAListener
   _Listen
   read from socket sPort until empty
   TestAssertIs "the result", the result, "can't read from this socket"
   TestAssertIs "it", it, empty
end TestReadFromAListener

-- The connections that a listener has accepted go on without it
on TestCloseTheListener
   _Connect
   close socket sPort
   _Pause 50
   TestAssert "the connection is there", _IsOpen(_Client()) and _IsOpen(sPeer)
   _Send "still" & return
   read from socket sPeer until return
   TestAssertIs "and works", it, "still" & return
   _Expect "nobody was told anything", empty
end TestCloseTheListener

----------------------------------------------------------------------
-- Opening

on TestOpenBlocking
   _Listen
   put "before" into it
   open socket to _Client()
   TestAssertIs "open: the result", the result, empty
   TestAssertIs "open leaves it alone", it, "before"
   write "hello" to socket _Client()
   TestAssertIs "write: the result", the result, empty
   TestAssertIs "write leaves it alone", it, "before"
   TestAssert "the listener has it", _WaitFor("accepted PEER")
   read from socket sPeer for 5
   TestAssertIs "read: the result", the result, empty
   TestAssertIs "read", it, "hello"
   _Expect "one message", "accepted PEER"
end TestOpenBlocking

on TestOpenTwice
   _Listen
   open socket to _Client()
   TestAssertIs "the first", the result, empty
   open socket to _Client()
   TestAssertIs "the second", the result, "socket is already open"
   open socket to _Client() with message "skOpened"
   TestAssertIs "the third, with a message", the result, "socket is already open"

   -- "|" and any text make more names for one place
   open socket to _Client("one") with message "skOpened"
   TestAssertIs "with a name of its own", the result, empty
   open socket to _Client("ONE") with message "skOpened"
   TestAssertIs "capitals make no other name", the result, "socket is already open"
   open socket to _Client("two") with message "skOpened"
   TestAssertIs "another", the result, empty
   _Expect "three connections", "accepted PEER" & return & "accepted PEER" & return & \
         "accepted PEER" & return & "opened 127.0.0.1:PORT|one" & return & "opened 127.0.0.1:PORT|two", true

   -- each of them is closed for itself
   close socket _Client("one")
   TestAssert "closed", not _IsOpen(_Client("one"))
   TestAssert "the others are not", _IsOpen(_Client()) and _IsOpen(_Client("two"))
   open socket to _Client("one") with message "skOpened"
   TestAssertIs "its name can be used again at once", the result, empty
end TestOpenTwice

on TestOpenABadName
   local tName, tExpected
   repeat for each item tName in "127.0.0.1:x,127.0.0.1:99999,127.0.0.1:-1,127.0.0.1:1.5,:80"
      if char 1 of tName is ":" then
         put "can't resolve hostname" into tExpected
      else
         put "not a valid port" into tExpected
      end if
      open socket to tName
      TestAssertIs "open" && tName, the result, tExpected
      TestAssert "is not listed", not _IsOpen(tName)
      open socket to tName with message "skOpened"
      TestAssertIs "open with message" && tName, the result, tExpected
      TestAssert "is not listed", not _IsOpen(tName)
   end repeat
   _Expect "no message comes", empty
end TestOpenABadName

on TestOpenAnUnknownHost
   open socket to "no-such-host.invalid:80" with message "skOpened"
   TestAssertIs "the result, before anybody was asked", the result, empty
   TestAssertIs "it has no address of this computer yet", hostAddress("no-such-host.invalid:80"), "0.0.0.0"
   _Expect "socketError tells it", "socketError no-such-host.invalid:80 [can't resolve hostname]"
   TestAssert "the socket is gone", _WaitUntilGone("no-such-host.invalid:80")
end TestOpenAnUnknownHost

-- Nobody listens on the port. What the message says differs: Windows calls it a
-- "select error", the others give the number of the system's error.
on TestOpenWhereNobodyListens
   local tMessages
   _Listen
   close socket sPort
   _Pause 50

   open socket to _Client() with message "skOpened"
   TestAssertIs "the result, before it was tried", the result, empty
   TestAssert "socketError comes", _WaitFor("socketError 127.0.0.1:PORT [")
   TestAssert "the socket is gone", _WaitUntilGone(_Client())
   _Pause 60
   TestDiagnostic sMessages

   -- (Windows tries again for two seconds before it gives up)
   put empty into sMessages
   open socket to _Client()
   TestAssertIs "the result, without a message", the result, empty
   TestAssert "that socket is gone too", _WaitUntilGone(_Client())
   write "hello" to socket _Client()
   TestAssertIs "a write finds no socket", the result, "socket is not open"
end TestOpenWhereNobodyListens

on TestOpenFromAPort
   local tFrom
   -- a port that is free: it was given to a listener just now
   _Listen
   put sPort into tFrom
   close socket sPort
   _Pause 50

   _Listen
   open socket from ("127.0.0.1:" & tFrom) to _Client() with message "skOpened"
   TestAssertIs "the result", the result, empty
   TestAssert "it is accepted", _WaitFor("accepted PEER")
   if the platform is not "Win32" then
      TestAssertIs "the other end sees the port", sPeer, "127.0.0.1:" & tFrom
   end if

   open socket from "127.0.0.1:x" to _Client("bad")
   TestAssert "no such port", the result is not empty
   TestAssert "is not listed", not _IsOpen(_Client("bad"))
end TestOpenFromAPort

-- One port of the other end can have connections to two listeners here. Both
-- accepted ends were named after it and nothing more: what a script said to the
-- second went to the first.
on TestTwoConnectionsFromOnePort
   local tFrom, tFirst, tFirstPeer, tSecond, tSecondPeer
   _Listen
   put sPort into tFrom
   close socket sPort
   _Pause 50

   _Listen
   put _Client("first") into tFirst
   open socket from ("127.0.0.1:" & tFrom) to tFirst with message "skOpened"
   TestAssert "the first is accepted", _WaitFor("accepted PEER")
   put sPeer into tFirstPeer
   _Pause 50
   put empty into sPeer
   put empty into sMessages

   _Listen
   put _Client("second") into tSecond
   open socket from ("127.0.0.1:" & tFrom) to tSecond with message "skOpened"
   TestAssert "the second is accepted", _WaitFor("accepted PEER")
   put sPeer into tSecondPeer
   _Pause 50
   TestDiagnostic "the accepted ends:" && tFirstPeer && "and" && tSecondPeer
   TestAssert "they have two names", tFirstPeer is not empty and tSecondPeer is not tFirstPeer
   if tSecondPeer is tFirstPeer then
      -- (the rest would wait for what never comes)
      exit TestTwoConnectionsFromOnePort
   end if
   if the platform is not "Win32" then
      TestAssertIs "the first is the address and the port", tFirstPeer, "127.0.0.1:" & tFrom
      TestAssertIs "the second has a number after it", tSecondPeer, tFirstPeer & "|2"
   end if
   TestAssert "both are listed", _IsOpen(tFirstPeer) and _IsOpen(tSecondPeer)
   if the platform is not "android" then
      TestAssertIs "peerAddress of the second", peerAddress(tSecondPeer), "127.0.0.1"
   end if

   write "to the second" & return to socket tSecond
   write "to the first" & return to socket tFirst
   read from socket tSecondPeer until return
   TestAssertIs "what was sent to the second is read from it", it, "to the second" & return
   read from socket tFirstPeer until return
   TestAssertIs "and to the first", it, "to the first" & return
   write "from the second" & return to socket tSecondPeer
   write "from the first" & return to socket tFirstPeer
   read from socket tSecond until return
   TestAssertIs "what the second says goes to its own other end", it, "from the second" & return
   read from socket tFirst until return
   TestAssertIs "and what the first says", it, "from the first" & return

   close socket tSecondPeer
   TestAssert "the second can be closed", _WaitUntilGone(tSecond)
   TestAssert "and the first stays open", _IsOpen(tFirst) and _IsOpen(tFirstPeer)
end TestTwoConnectionsFromOnePort

on TestOpenFromAnInterface
   _Listen
   set the defaultNetworkInterface to "127.0.0.1"
   open socket to _Client() with message "skOpened"
   TestAssertIs "open: the result", the result, empty
   _Expect "it is connected", "accepted PEER" & return & "opened 127.0.0.1:PORT", true
   accept connections on port 0 with message "skAccepted"
   TestAssertIs "accept: the result", the result, empty
   TestAssertIs "it listens there", hostAddress(it), "127.0.0.1"
end TestOpenFromAnInterface

----------------------------------------------------------------------
-- Reading and writing

-- What each kind of read takes, one after the other from the same data
on TestReadBlocking
   local tCRLF
   put numToCodepoint(13) & return into tCRLF
   _Connect
   _Send "one two,three" & tCRLF & "four" & return & numToCodepoint(0) & "five;a b" & tCRLF & "c,d" & tCRLF & "e f"

   read from socket sPeer until space
   TestAssertIs "until space: the result", the result, empty
   TestAssertIs "until space", it, "one "
   read from socket sPeer until comma
   TestAssertIs "until comma", it, "two,"
   read from socket sPeer until return
   TestAssertIs "until return, with the CR that is there", it, "three" & tCRLF
   read from socket sPeer until lf
   TestAssertIs "until lf", it, "four" & return
   read from socket sPeer for 2
   TestAssertIs "for 2", it, numToCodepoint(0) & "f"
   read from socket sPeer until "e;"
   TestAssertIs "until two chars", it, "ive;"
   read from socket sPeer for 1 line
   TestAssertIs "for 1 line", it, "a b" & tCRLF
   read from socket sPeer for 1 item
   TestAssertIs "for 1 item", it, "c,"
   read from socket sPeer for 1 word
   TestAssertIs "for 1 word ends at a space only", it, "d" & tCRLF & "e "
   read from socket sPeer until empty
   TestAssertIs "until empty: the result", the result, empty
   TestAssertIs "until empty", it, "f"
   read from socket sPeer until empty
   TestAssertIs "until empty, with nothing there: the result", the result, empty
   TestAssertIs "until empty, with nothing there", it, empty
   _Expect "no message comes", empty
end TestReadBlocking

on TestReadWithMessage
   _Connect
   _Send "one" & return & "two;three"

   read from socket sPeer until return with message "skRead"
   TestAssertIs "the result", the result, empty
   _Expect "until return", "read PEER [one<LF>]"
   read from socket sPeer for 2 with message "skRead"
   read from socket sPeer until ";" with message "skRead2"
   read from socket sPeer for 3 with message "skRead"
   _Expect "three reads are answered in their order", "read PEER [tw]" & return & \
         "read2 PEER [o;]" & return & "read PEER [thr]"
   read from socket sPeer until empty with message "skRead"
   _Expect "until empty", "read PEER [ee]"
   read from socket sPeer until empty with message "skRead"
   _Expect "until empty, with nothing there", "read PEER []"

   -- reads that wait for more
   read from socket sPeer until return with message "skRead"
   read from socket sPeer with message "skRead2"
   _Pause 60
   _Send "fo"
   _Expect "a part of a line is not a line", empty
   _Send "ur" & return
   _Expect "the rest of it is", "read PEER [four<LF>]"
   _Send "whatever"
   _Expect "a read of any length takes what comes", "read2 PEER [whatever]"
end TestReadWithMessage

on TestEveryByteComesAsItIs
   local tByte, tBytes
   repeat with tByte = 0 to 255
      put numToByte(tByte) after tBytes
   end repeat
   _Connect
   _Send tBytes
   read from socket sPeer for 256
   TestAssert "one of each", it is tBytes and the number of bytes of it is 256
end TestEveryByteComesAsItIs

on TestWriteWithMessage
   _Connect
   write "one" to socket _Client() with message "skWrote"
   TestAssertIs "the result", the result, empty
   write empty to socket _Client() with message "skWrote2"
   write "two" to socket _Client() with message "skWrote"
   _Expect "each write is told of, in their order, a write of nothing too", "wrote 127.0.0.1:PORT" & return & \
         "wrote2 127.0.0.1:PORT" & return & "wrote 127.0.0.1:PORT"
   read from socket sPeer for 6
   TestAssertIs "what came", it, "onetwo"

   write empty to socket _Client()
   TestAssertIs "write nothing, blocking: the result", the result, empty
end TestWriteWithMessage

-- More than the system takes at once
on TestWriteMuch
   local tMuch, tCount
   put "0123456789abcde" & return into tMuch
   repeat 16 times
      put tMuch after tMuch
   end repeat
   put the length of tMuch into tCount
   TestAssertIs "how much", tCount, 1048576

   _Connect
   write tMuch to socket _Client() with message "skWrote"
   read from socket sPeer for tCount
   TestAssert "with message, all of it comes", it is tMuch
   _Expect "and is told of", "wrote 127.0.0.1:PORT"

   write tMuch to socket _Client()
   TestAssertIs "blocking: the result", the result, empty
   read from socket sPeer for tCount
   TestAssert "blocking, all of it comes", it is tMuch
end TestWriteMuch

-- Both ways at once, and each end has its own
on TestBothWays
   _Connect
   write "to the listener" & return to socket _Client()
   write "to the client" & return to socket sPeer
   read from socket _Client() until return
   TestAssertIs "the client's", it, "to the client" & return
   read from socket sPeer until return
   TestAssertIs "the listener's", it, "to the listener" & return
end TestBothWays

on TestSocketThatIsNotOpen
   put "before" into it
   read from socket "nobody:1" until empty
   TestAssertIs "read", the result, "socket is not open"
   TestAssertIs "it is left alone", it, "before"
   read from socket "nobody:1" until empty with message "skRead"
   TestAssertIs "read with message", the result, "socket is not open"
   write "hello" to socket "nobody:1"
   TestAssertIs "write", the result, "socket is not open"
   write "hello" to socket "nobody:1" with message "skWrote"
   TestAssertIs "write with message", the result, "socket is not open"
   close socket "nobody:1"
   TestAssertIs "close", the result, "socket is not open"
   _Expect "no message comes", empty
end TestSocketThatIsNotOpen

----------------------------------------------------------------------
-- The end of a connection

on TestReadBlockingToTheEnd
   _Connect
   _Send "left" & return & "over"
   close socket _Client()
   TestAssert "the end that closed is gone", not _IsOpen(_Client())
   _Pause 100
   TestAssert "the other one stays while there is something to read", _IsOpen(sPeer)
   read from socket sPeer until return
   TestAssertIs "a line that is there: the result", the result, empty
   TestAssertIs "a line that is there", it, "left" & return
   read from socket sPeer until return
   TestAssertIs "what is left: the result", the result, "eof"
   TestAssertIs "what is left", it, "over"
   TestAssert "then it is gone", _WaitUntilGone(sPeer)
   _Expect "no message comes", empty
end TestReadBlockingToTheEnd

on TestReadUntilEOFBlocking
   _Connect
   _Send "all" & return & "of it"
   close socket _Client()
   read from socket sPeer until eof
   TestAssertIs "all of it: the result", the result, "eof"
   TestAssertIs "all of it", it, "all" & return & "of it"
end TestReadUntilEOFBlocking

on TestReadWithMessageToTheEnd
   _Connect
   _Send "left" & return & "over"
   close socket _Client()
   _Pause 100
   read from socket sPeer until return with message "skRead"
   _Expect "a line that is there", "read PEER [left<LF>]"
   read from socket sPeer until return with message "skRead"
   _Expect "what is left, and the end", "read PEER [over]" & return & "socketClosed PEER"
   TestAssert "then it is gone", _WaitUntilGone(sPeer)
end TestReadWithMessageToTheEnd

on TestTheOtherEndCloses
   _Connect
   close socket sPeer
   _Expect "socketClosed comes, though nobody reads", "socketClosed 127.0.0.1:PORT"
   TestAssert "the socket is gone", _WaitUntilGone(_Client())

   put empty into sPeer
   _Connect
   read from socket _Client() until return with message "skRead"
   close socket sPeer
   _Expect "a read of nothing is not answered", "socketClosed 127.0.0.1:PORT"

   put empty into sPeer
   _Connect
   _Send "unread"
   close socket _Client()
   _Pause 100
   _Expect "with something to read left, nobody is told", empty
   TestAssert "and the socket stays", _IsOpen(sPeer)
   close socket sPeer
   TestAssert "until it is closed", _WaitUntilGone(sPeer)
end TestTheOtherEndCloses

-- Several connections end at once: each is told of once, and what still waits to
-- read is not answered. (In a Windows app it was answered with nothing, and
-- socketClosed came again, when something else had happened to a socket by then.)
on TestTheOtherEndsCloseAtOnce
   local tNumber, tPeers, tPeer, tExpected
   _Listen
   repeat with tNumber = 1 to 5
      put empty into sPeer
      put empty into sMessages
      open socket to _Client(tNumber)
      TestAssert "connection" && tNumber && "is accepted", _WaitFor("accepted")
      put sPeer & return after tPeers
      read from socket _Client(tNumber) until return with message "skRead"
      put "socketClosed 127.0.0.1:PORT|" & tNumber & return after tExpected
   end repeat
   _Pause 50
   put empty into sMessages
   repeat for each line tPeer in tPeers
      close socket tPeer
   end repeat
   _Expect "each is told of once", tExpected, true
end TestTheOtherEndsCloseAtOnce

-- What was written arrives, though the socket was closed right after
on TestCloseAfterAWrite
   local tMuch
   put "0123456789abcde" & return into tMuch
   repeat 14 times
      put tMuch after tMuch
   end repeat
   _Connect
   write tMuch to socket _Client() with message "skWrote"
   write "the end" to socket _Client() with message "skWrote2"
   close socket _Client()
   TestAssertIs "close: the result", the result, empty
   TestAssert "it is not listed any more", not _IsOpen(_Client())
   read from socket sPeer for the length of tMuch
   TestAssert "all of it comes", it is tMuch
   read from socket sPeer until eof
   TestAssertIs "to the end", it, "the end"
   _Expect "and both writes are told of", "wrote 127.0.0.1:PORT" & return & "wrote2 127.0.0.1:PORT"
end TestCloseAfterAWrite

-- The sockets of an object go with it
on TestTheObjectIsDeleted
   local tScript
   _Listen
   put "command skOpenIt pSocket" & return & "open socket to pSocket" & return & \
         "end skOpenIt" into tScript
   create invisible stack "CoreNetworkSocketOwner"
   set the script of stack "CoreNetworkSocketOwner" to tScript
   dispatch "skOpenIt" to stack "CoreNetworkSocketOwner" with _Client()
   TestAssert "its socket is there", _IsOpen(_Client())
   TestAssert "and connected", _WaitFor("accepted PEER")
   put empty into sMessages
   delete stack "CoreNetworkSocketOwner"
   TestAssert "the socket went with the stack", _WaitUntilGone(_Client())
   _Expect "the other end is told", "socketClosed PEER"
end TestTheObjectIsDeleted

----------------------------------------------------------------------
-- The socketTimeoutInterval

on TestReadBlockingTooLong
   local tStart, tTook
   _Connect
   set the socketTimeoutInterval to 300
   _Send "part"
   put the milliseconds into tStart
   read from socket sPeer until return
   put the milliseconds - tStart into tTook
   TestAssertIs "the result", the result, "timeout"
   TestAssertIs "it", it, empty
   TestAssert "after the interval," && tTook && "ms", tTook >= 250 and tTook < 10000
   _Send " and rest" & return
   read from socket sPeer until return
   TestAssertIs "the part was kept", it, "part and rest" & return
   _Expect "no message comes", empty
end TestReadBlockingTooLong

on TestReadWithMessageTooLong
   _Connect
   set the socketTimeoutInterval to 200
   read from socket sPeer until return with message "skRead"
   TestAssert "socketTimeout comes", _WaitFor("socketTimeout PEER")
   put empty into sMessages
   TestAssert "and again", _WaitFor("socketTimeout PEER")
   set the socketTimeoutInterval to 10000
   -- (this one still has the old interval)
   _Pause 300
   put empty into sMessages
   _Send "late" & return
   _Expect "the read is answered all the same", "read PEER [late<LF>]"
end TestReadWithMessageTooLong

----------------------------------------------------------------------
-- Names and addresses

on TestNamesAndAddresses
   get hostNameToAddress("127.0.0.1")
   TestAssertIs "hostNameToAddress of an address: the result", the result, empty
   TestAssertIs "hostNameToAddress of an address", it, "127.0.0.1"
   TestAssert "of localhost", "127.0.0.1" is among the lines of hostNameToAddress("localhost")
   TestAssertIs "of a socket's name", hostNameToAddress("127.0.0.1:80|one"), "127.0.0.1"
   get hostNameToAddress("no-such-host.invalid")
   TestAssertIs "of no host: the result", the result, "invalid host address"
   TestAssertIs "of no host", it, empty

   TestAssert "hostAddressToName", hostAddressToName("127.0.0.1") is not empty
   TestAssert "the hostName", the hostName is not empty
end TestNamesAndAddresses

on skAddress pName, pAddress
   _Note "address", pName, _Quoted(pAddress)
end skAddress

on TestHostNameToAddressWithMessage
   TestAssertIs "it answers nothing at once", hostNameToAddress("127.0.0.1", "skAddress"), empty
   _Expect "the message brings it", "address 127.0.0.1 [127.0.0.1]"
   get hostNameToAddress("no-such-host.invalid", "skAddress")
   _Expect "a host that is not there has none", "address no-such-host.invalid []"
end TestHostNameToAddressWithMessage

----------------------------------------------------------------------
-- Faults that the engine had

-- The thread that watches the sockets on macOS and Linux found the end of a
-- socket that the script had closed. When the engine was told, the number of
-- its descriptor was already that of a new socket, which got a socketError
-- ("select error") and was closed. A program sends datagrams here, so that the
-- thread has something to look at all the time.
on TestOpenRightAfterAClose
   local tShell, tCommand, tEnd, tError
   TestSkipIf "platform", "Win32,android"
   put "/bin/bash" into tShell
   if there is no file tShell then
      TestSkip "open right after a close", "there is no bash"
      exit TestOpenRightAfterAClose
   end if

   _Listen
   accept datagram connections on port 47611 with message "skHeard"
   TestAssertIs "listen to datagrams: the result", the result, empty
   put tShell && "-c" && quote & "for ((i = 0; i < 1500; i++)); do echo x > /dev/udp/127.0.0.1/47611; sleep 0.001; done" & quote into tCommand
   open process tCommand for neither
   repeat with tTry = 1 to 30
      open socket to _Client("old" & tTry)
      _Pause 10
      close socket _Client("old" & tTry)
      put the milliseconds + 5 into tEnd
      repeat until the milliseconds >= tEnd
         -- the engine is not told yet
      end repeat
      open socket to _Client("new" & tTry) with message "skOpened"
      _Pause 10
   end repeat
   _Pause 200
   kill process tCommand
   filter sMessages with "socketError*" into tError
   TestAssertIs "no socket gets an error", tError, empty
   repeat with tTry = 1 to 30
      if not _IsOpen(_Client("new" & tTry)) then put space & tTry after tError
   end repeat
   TestAssertIs "all 30 are open", tError, empty
end TestOpenRightAfterAClose

on skHeard
end skHeard

-- The other end closes, and before the engine has said so the script closes its own
-- end too, and opens another socket. That one gets the descriptor of the first, and
-- it got what was still to be said about it: it was closed at once, with a
-- socketError or a socketClosed that was not its own. (On Windows that was so in an
-- app, not in an engine without windows.)
on TestOpenInPlaceOfOneThatHasEnded
   local tTry, tEnd, tName, tNames, tWrong
   _Listen
   repeat with tTry = 1 to 10
      put empty into sPeer
      put empty into sMessages
      open socket to _Client("old" & tTry)
      if not _WaitFor("accepted") then
         throw "the connection was not accepted"
      end if
      put empty into sMessages
      close socket sPeer
      write "too late" to socket _Client("old" & tTry) with message "skWrote"
      put the milliseconds + 20 into tEnd
      repeat until the milliseconds >= tEnd
         -- the engine is not told yet
      end repeat
      close socket _Client("old" & tTry)
      -- (two, as the other end has left its descriptor, too)
      repeat for each item tName in "one,two"
         open socket to _Client(tName & tTry) with message "skOpened"
         put _Client(tName & tTry) & return after tNames
      end repeat
      _Pause 60
      filter sMessages with regex pattern "^socket(Error|Closed)"
      if sMessages is not empty then put sMessages & return after tWrong
   end repeat
   TestAssertIs "none of the new ones is told of an end", tWrong, empty
   repeat for each line tName in tNames
      if not _IsOpen(tName) then put tName & return after tWrong
   end repeat
   TestAssertIs "all of them are open", tWrong, empty
end TestOpenInPlaceOfOneThatHasEnded


-- On Linux, and on macOS without a user interface, a message that a socket sent
-- during a wait came when that was over, or when something else woke the engine.
local sWhen
on skReadWhen pSocket, pData
   put the milliseconds into sWhen
   _Note "read", pSocket, _Quoted(pData)
end skReadWhen

on TestMessagesComeDuringAWait
   local tStart
   _Connect
   put empty into sWhen
   read from socket sPeer until return with message "skReadWhen"
   put the milliseconds into tStart
   write "now" & return to socket _Client()
   wait 3 seconds with messages
   _Expect "the read is answered", "read PEER [now<LF>]"
   TestAssert "while the script waits, after" && sWhen - tStart && "ms", sWhen is not empty and sWhen - tStart < 1500
end TestMessagesComeDuringAWait

-- A read that waited when the other end closed was not answered with what was
-- there, only with socketTimeout, again and again.
on TestReadThatWaitsForTheEnd
   _Connect
   read from socket sPeer until eof with message "skRead"
   _Send "all" & return & "of it"
   _Expect "not yet", empty
   close socket _Client()
   _Expect "the end", "read PEER [all<LF>of it]" & return & "socketClosed PEER"
   TestAssert "the socket is gone", _WaitUntilGone(sPeer)

   put empty into sPeer
   _Connect
   read from socket sPeer until return with message "skRead"
   read from socket sPeer until return with message "skRead2"
   _Send "one" & return & "tw"
   close socket _Client()
   _Expect "a line and a part of one", "read PEER [one<LF>]" & return & "read2 PEER [tw]" & return & "socketClosed PEER"
   TestAssert "the socket is gone", _WaitUntilGone(sPeer)
end TestReadThatWaitsForTheEnd

-- The result was empty, as if the socket were open. (The first socket of a
-- program is one of its own: Windows' part for sockets is made ready for it.)
on TestOpenAnUnknownHostBlocking
   open socket to "no-such-host.invalid:80"
   TestAssertIs "the result", the result, "can't resolve hostname"
   TestAssert "there is no socket", not _IsOpen("no-such-host.invalid:80")
   open socket to "no-such-host.invalid:80"
   TestAssertIs "the result, once more", the result, "can't resolve hostname"
   TestAssert "there is no socket then either", not _IsOpen("no-such-host.invalid:80")
end TestOpenAnUnknownHostBlocking

-- A script that wrote many times without a wait for messages stood still for
-- good on macOS and Linux, after some 65,000 times. (Datagrams: the system takes
-- them at once, so that no write has to wait either.)
on TestWriteOftenWithoutAWait
   local tStart
   accept datagram connections on port 47612 with message "skHeard"
   TestAssertIs "listen to datagrams: the result", the result, empty
   open datagram socket to "127.0.0.1:47612"
   TestAssertIs "open: the result", the result, empty
   write "x" to socket "127.0.0.1:47612"
   put the milliseconds + 50 into tStart
   repeat until the milliseconds >= tStart
      -- what has come is noticed, and the engine not told of it yet
   end repeat
   repeat 70000 times
      write "x" to socket "127.0.0.1:47612"
   end repeat
   _Pause 50
   TestAssert "the script goes on", _IsOpen("127.0.0.1:47612") and _IsOpen(47612)
end TestWriteOftenWithoutAWait

-- More than the system takes at once, to a program that takes its time: when the
-- connection had been quiet before, a write without a message waited until its
-- time was up on macOS and Linux, and the rest was lost.
on TestWriteToASlowReader
   local tShell, tCommand, tMuch
   TestSkipIf "platform", "Win32,android"
   put "/bin/bash" into tShell
   if there is no file tShell then
      TestSkip "write to a slow reader", "there is no bash"
      exit TestWriteToASlowReader
   end if

   put "0123456789abcde" & return into tMuch
   repeat 20 times
      put tMuch after tMuch
   end repeat
   _Listen
   put tShell && "-c" && quote & "exec 3<>/dev/tcp/127.0.0.1/" & sPort & "; sleep 1; wc -c <&3" & quote into tCommand
   open process tCommand for read
   TestAssert "it connects", _WaitFor("accepted")
   _Pause 100
   set the socketTimeoutInterval to 5000
   write tMuch to socket sPeer
   TestAssertIs "the result", the result, empty
   close socket sPeer
   read from process tCommand until eof
   TestAssertIs "what the program got", word 1 of it, the length of tMuch
end TestWriteToASlowReader

-- An engine that is started without an input has the number 0 to give, and gave it
-- to its first socket. But 0 stands for none there: the socket did nothing.
on TestAnEngineWithoutAnInput
   local tStack
   TestSkipIfNot "platform", "MacOS,Linux"
   put the effective filename of me into tStack
   set the itemDelimiter to slash
   put "_withoutinput.livecodescript" into item -1 of tStack
   TestRunStack "-ui", tStack, "<&-"
   TestAssertIs "what it says", it, return & "accepted" & return
end TestAnEngineWithoutAnInput

-- A program that the engine started had the engine's sockets too, so a
-- connection was not closed before that program ended.
on TestProgramsDoNotGetTheSockets
   local tProgram
   TestSkipIfNot "platform", "Win32,MacOS,Linux"
   _Connect
   if the platform is "Win32" then
      set the hideConsoleWindows to true
      put "cmd.exe /c ping -n 8 127.0.0.1 >nul" into tProgram
   else
      put "/bin/sleep 7" into tProgram
   end if
   open process tProgram for neither
   TestAssertIs "the program: the result", the result, empty
   _Pause 200
   close socket _Client()
   _Pause 2000
   TestAssert "the program still runs", tProgram is among the lines of the openProcesses
   TestAssertIs "the other end was told", line 1 of sMessages, "socketClosed PEER"
   kill process tProgram
end TestProgramsDoNotGetTheSockets

-- The processor time that the engine has used, in hundredths of a second
private function _ProcessorTime
   local tStat
   put shell("cat /proc/" & the processID & "/stat") into tStat
   -- (the name of the program, in brackets, can have spaces in it)
   put char offset(")", tStat) + 2 to -1 of tStat into tStat
   return word 12 of tStat + word 13 of tStat
end _ProcessorTime

-- The read that a listener refuses stayed with it, and when its time was up the
-- engine did not rest any more.
on TestRefusedReadLeavesTheEngineIdle
   local tBefore, tUsed
   TestSkipIfNot "platform", "Linux"
   set the socketTimeoutInterval to 100
   _Listen
   read from socket sPort until empty
   wait 200 milliseconds with messages
   put _ProcessorTime() into tBefore
   wait 1 second with messages
   put _ProcessorTime() - tBefore into tUsed
   TestAssert "in a second it uses" && tUsed && "hundredths", tUsed < 50
end TestRefusedReadLeavesTheEngineIdle

-- While a command without a message waited for a socket, a read with a message of
-- the same socket was not given what came: only when more came, or the other end
-- closed. If that had happened during the wait too, it was never answered, and
-- socketTimeout came again and again.
on TestReadWhileAWriteWaits
   local tMuch
   _Connect
   read from socket _Client() until return with message "skRead"
   read from socket _Client() until return with message "skRead2"
   write "one" & return & "two" & return to socket sPeer
   -- (more than the system takes at once, so this has to wait)
   put "0123456789abcde" & return into tMuch
   repeat 18 times
      put tMuch after tMuch
   end repeat
   write tMuch to socket _Client()
   TestAssertIs "the write: the result", the result, empty
   _Expect "the reads are answered", "read 127.0.0.1:PORT [one<LF>]" & return & "read2 127.0.0.1:PORT [two<LF>]"
   read from socket sPeer for the length of tMuch
   TestAssert "and all that was written comes", it is tMuch
end TestReadWhileAWriteWaits

-- A read without a message, after one with a message, had to wait until its time
-- was up: what the first was to get was not given to it.
on TestReadWhileAReadWaits
   set the socketTimeoutInterval to 3000
   _Connect
   read from socket sPeer until return with message "skRead"
   write "one" & return & "two" & return to socket _Client()
   read from socket sPeer until return
   TestAssertIs "the second line: the result", the result, empty
   TestAssertIs "the second line", it, "two" & return
   _Expect "the first one", "read PEER [one<LF>]"
end TestReadWhileAReadWaits

-- The other end closes while a read without a message waits
on TestReadWhileAReadWaitsForTheEnd
   _Connect
   read from socket sPeer until return with message "skRead"
   write "tw" to socket _Client()
   close socket _Client()
   read from socket sPeer until return
   TestAssertIs "nothing is left for the second: the result", the result, "eof"
   TestAssertIs "nothing is left for the second", it, empty
   _Expect "the first gets a part of a line", "read PEER [tw]" & return & "socketClosed PEER"
   TestAssert "the socket is gone", _WaitUntilGone(sPeer)
end TestReadWhileAReadWaitsForTheEnd

on skManyOpened pSocket
   add 1 to sOpened
   read from socket pSocket until return with message "skManyAnswered"
end skManyOpened

on skManyAccepted pSocket
   read from socket pSocket until return with message "skManyAsked"
end skManyAccepted

on skManyAsked pSocket, pData
   write "answer to" && pData to socket pSocket
end skManyAsked

on skManyAnswered pSocket, pData
   set the itemDelimiter to "|"
   put item 2 of pSocket & ":" && pData after sAnswers
end skManyAnswered

-- On Windows an engine without windows asked for the first 64 of its sockets only.
-- The others sent no message, not even that they were open.
on TestManyAtOnce
   local i, tExpected, tEnd
   put 0 into sOpened
   put empty into sAnswers
   accept connections on port 0 with message "skManyAccepted"
   put it into sPort
   repeat with i = 1 to 50
      open socket to _Client(i) with message "skManyOpened"
      put the milliseconds + kWaitSeconds * 1000 into tEnd
      repeat until sOpened is i or the milliseconds > tEnd
         wait 1 millisecond with messages
      end repeat
      if sOpened is not i then exit repeat
      put i & ": answer to" && i & return after tExpected
   end repeat
   TestAssertIs "all are open", sOpened, 50
   TestAssert "at both ends", the number of lines of the openSockets >= 101

   repeat with i = 1 to 50
      write i & return to socket _Client(i)
   end repeat
   put the milliseconds + kWaitSeconds * 1000 into tEnd
   repeat until the number of lines of sAnswers >= 50 or the milliseconds > tEnd
      wait 10 milliseconds with messages
   end repeat
   sort lines of sAnswers numeric by word 1 of each
   TestAssertIs "and all are answered", sAnswers, tExpected
end TestManyAtOnce
