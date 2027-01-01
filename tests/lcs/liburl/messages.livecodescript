script "TestLibUrlMessages"
/*
Copyright (C) 2027 OXT-Beyond contributors.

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

-- The message that libURL sends when a URL is loaded, or can't be: it gives
-- the address as the script wrote it, whatever is in it, and the state. The
-- server is one of this process, on a port that the system chooses.

constant kWords = "plain,a b,it's,100%,a&b,(c)"

local sPort, sHeard, sFile

on TestSetup
   local tLibUrl
   TestSkipIfNot "sockets"
   TestSkipIf "stack", "StandaloneTestRunnerMainstack"
   put TestGetEngineRepositoryPath() & "/ide-support/revliburl.livecodescript" into tLibUrl
   send "extensionInitialize" to stack tLibUrl
   accept connections on port 0 with message "messagesAccept"
   put it into sPort
   put the tempName into sFile
   put empty into sHeard
end TestSetup

on TestTearDown
   if sPort is not empty then
      close socket sPort
      put empty into sPort
   end if
   if there is a file sFile then
      delete file sFile
   end if
end TestTearDown

on messagesAccept pSocket
   read from socket pSocket until crlf & crlf with message "messagesAsked"
end messagesAccept

on messagesAsked pSocket
   write "HTTP/1.1 200 OK" & crlf & "Content-Type: text/plain" & crlf & "Content-Length: 5" & \
         crlf & "Connection: close" & crlf & crlf & "hello" to socket pSocket
   close socket pSocket
end messagesAsked

on socketClosed
end socketClosed

on socketError
end socketError

-- What libURL sends
on urlHasCome pUrl, pStatus
   put the paramCount && pStatus && pUrl into sHeard
end urlHasCome

private function _Heard
   local tEnd
   put the milliseconds + 10000 into tEnd
   wait until sHeard is not empty or the milliseconds > tEnd with messages
   return sHeard
end _Heard

private command _TestAddress pWhat, pPath
   local tUrl
   put "http://127.0.0.1:" & sPort & slash & pPath into tUrl
   put empty into sHeard
   load URL tUrl with message "urlHasCome"
   TestAssertIs pWhat && "when it is loaded", _Heard(), "2 cached" && tUrl
   TestAssertIs pWhat && "in the cache", URL tUrl, "hello"
   put empty into sHeard
   load URL tUrl with message "urlHasCome"
   TestAssertIs pWhat && "when it was there already", _Heard(), "2 cached" && tUrl
   unload URL tUrl

   put empty into sHeard
   libURLDownloadToFile tUrl, sFile, "urlHasCome"
   TestAssertIs pWhat && "when its file has come", _Heard(), "2 downloaded" && tUrl
   TestAssertIs pWhat && "in the file", URL ("binfile:" & sFile), "hello"
end _TestAddress

on TestAddressesComeAsTheyAre
   local tWord
   repeat for each item tWord in kWords
      _TestAddress quote & tWord & quote, tWord
   end repeat
   _TestAddress "a comma", "a,b"
   _TestAddress "quotes", "say" & quote & "hi" & quote
   _TestAddress "only a quote", quote
end TestAddressesComeAsTheyAre

-- A connection that is refused ends before the request has gone out, or while
-- it goes, as it happens: so this is done a few times. The message comes in any
-- case, and the address can be loaded again after it.
on TestAnAddressThatIsNotThere
   local tUrl, tPort, tRound, tWrong
   repeat with tRound = 1 to 10
      -- (a port that nothing listens on any more)
      accept connections on port 0 with message "messagesAccept"
      put it into tPort
      close socket tPort
      put "http://127.0.0.1:" & tPort & "/say" & quote & "hi" & quote into tUrl
      repeat 2 times
         put empty into sHeard
         load URL tUrl with message "urlHasCome"
         if _Heard() is not ("2 error" && tUrl) then
            put "round" && tRound & ":" && sHeard & "," && libURLErrorData(tUrl) & return after tWrong
         end if
      end repeat
      unload URL tUrl
   end repeat
   TestDiagnostic tWrong
   TestAssert "the address and the state, each time", tWrong is empty
end TestAnAddressThatIsNotThere
