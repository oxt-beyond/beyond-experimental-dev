script "TLSErrorsCheck"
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

-- Run by tools/ci/tls_errors_check.py, which starts this standalone engine
-- headless (-ui) next to TLS servers of its own on this machine, and says what
-- each case is about.
--
-- $OXT_TLSERRORS_PORTS has a line for each server: what it does, a comma and its
-- port. $OXT_TLSERRORS_FOLDER is where the certificates are.
--
-- What is found goes to $OXT_TLSERRORS_LOG, a line for each connection:
--
--   <case> GOT <what was read> ERROR <socketError> ENDED <closed, error or empty>

local sPorts, sFolder
local sGot, sError, sEnded -- of each socket

on startup
   try
      set the socketTimeoutInterval to 4000
      put $OXT_TLSERRORS_PORTS into sPorts
      split sPorts by return and comma
      put $OXT_TLSERRORS_FOLDER into sFolder

      set the sslCertificates to sFolder & "/ca.pem"
      teBesideAnother "ANOTHER-IS-REFUSED", "stranger"
      teBesideAnother "ANOTHER-HANGS-UP", "hangs-up"
      teBesideAnother "ANOTHER-SPEAKS-NO-TLS", "speaks-no-tls"
      teBesideAKey "A-KEY-IS-REFUSED"
      teAKeyAfterAnother "A-KEY-AFTER-ONE-THAT-HANGS-UP"
      teWithoutVerification "TAKEN-WITHOUT-VERIFICATION"
      teSilent "SAYS-NOTHING"
      teThatWait "COMMANDS-THAT-WAIT"
      teAtOnce "A-READ-AT-ONCE"

      set the sslCertificates to sFolder & "/none.pem"
      teCertificates "NO-SUCH-FILE"
      set the sslCertificates to sFolder & "/certificates"
      teCertificates "FOLDER"
      set the sslCertificates to sFolder & "/others"
      teCertificates "FOLDER-WITHOUT-THE-ONE"
      set the sslCertificates to sFolder & "/others/stranger.pem" & return & return & sFolder & "/ca.pem"
      teCertificates "LIST"
      -- More lines than 16 bits count. (It takes a while to go through them)
      set the socketTimeoutInterval to 30000
      set the sslCertificates to teManyLines(sFolder & "/nothing", 65540) & sFolder & "/ca.pem"
      teCertificates "LONG-LIST"
   catch tError
      teLog "SCRIPT-ERROR" && line 1 of tError
   end try
   teLog "QUIT"
   quit 0
end startup

function teSocket pServer, pName
   return "127.0.0.1:" & sPorts[pServer] & "|" & pName
end teSocket

command teOpen pSocket, pUnverified
   put empty into sGot[pSocket]
   put empty into sError[pSocket]
   put empty into sEnded[pSocket]
   if pUnverified then
      open secure socket to pSocket with message "teOpened" without verification
   else
      open secure socket to pSocket with message "teOpened" with verification for host "localhost"
   end if
   -- The handshake waits for something to be written
   write empty to socket pSocket with message "teWritten"
end teOpen

command teUntilEnded pSocket
   local tDeadline
   put the milliseconds + 6000 into tDeadline
   wait until sEnded[pSocket] is not empty or the milliseconds > tDeadline with messages
end teUntilEnded

command teUntilGot pSocket, pWhat
   local tDeadline
   put the milliseconds + 6000 into tDeadline
   wait until pWhat is in sGot[pSocket] or sEnded[pSocket] is not empty \
         or the milliseconds > tDeadline with messages
end teUntilGot

command teEnd pCase, pSocket
   teLog pCase && "GOT" && sGot[pSocket] && "ERROR" && sError[pSocket] && "ENDED" && sEnded[pSocket]
   if pSocket is among the lines of the openSockets then close socket pSocket
   wait 50 milliseconds with messages
end teEnd

-- A connection that has all it needs, and reads a line that its server sends a
-- byte at a time until it is told to send the rest. So the engine finds a part of
-- a record there again and again, while another connection comes to its end.
command teFirst pSocket
   teOpen pSocket
   read from socket pSocket until crlf with message "teGot"
   teUntilGot pSocket, "ONE"
   read from socket pSocket until crlf with message "teGot"
   write "GO ON" & crlf to socket pSocket with message "teWritten"
   wait 50 milliseconds with messages
end teFirst

command teTheRest pSocket
   write "THE REST" & crlf to socket pSocket with message "teWritten"
   teUntilGot pSocket, "TWO"
end teTheRest

command teBesideAnother pCase, pServer
   local tFirst, tOther
   put teSocket("good", "first") into tFirst
   put teSocket(pServer, "other") into tOther
   teFirst tFirst
   teOpen tOther
   read from socket tOther until crlf with message "teGot"
   teUntilGot tOther, "ONE"
   if sEnded[tOther] is empty then
      read from socket tOther until crlf with message "teGot"
      teUntilEnded tOther
   end if
   teTheRest tFirst
   teEnd pCase & "/OTHER", tOther
   teEnd pCase & "/FIRST", tFirst
end teBesideAnother

command teBesideAKey pCase
   local tFirst
   put teSocket("good", "first") into tFirst
   teFirst tFirst
   decrypt "words" using rsa with private key "no key"
   teTheRest tFirst
   teEnd pCase & "/FIRST", tFirst
end teBesideAKey

command teAKeyAfterAnother pCase
   local tOther
   put teSocket("hangs-up", "other") into tOther
   teOpen tOther
   read from socket tOther until crlf with message "teGot"
   teUntilGot tOther, "ONE"
   read from socket tOther until crlf with message "teGot"
   teUntilEnded tOther
   decrypt "words" using rsa with private key "no key"
   teLog pCase & "/KEY GOT ERROR" && the result && "ENDED"
   teEnd pCase & "/OTHER", tOther
end teAKeyAfterAnother

-- One whose certificate is not trusted, which the script takes: then it goes
-- wrong for a reason of its own
command teWithoutVerification pCase
   local tOther
   put teSocket("breaks", "other") into tOther
   teOpen tOther, true
   read from socket tOther until crlf with message "teGot"
   teUntilGot tOther, "ONE"
   read from socket tOther until crlf with message "teGot"
   teUntilEnded tOther
   teEnd pCase & "/OTHER", tOther
end teWithoutVerification

-- One whose server takes the connection and then says nothing
command teSilent pCase
   local tOther
   put teSocket("silent", "other") into tOther
   set the socketTimeoutInterval to 1500
   teOpen tOther
   teUntilEnded tOther
   set the socketTimeoutInterval to 4000
   teEnd pCase & "/OTHER", tOther
end teSilent

-- The same without messages, where each command waits until it is done
command teThatWait pCase
   local tSocket
   put "localhost:" & sPorts["slow"] into tSocket -- (the certificate is for that name)
   put empty into sEnded[tSocket]
   open secure socket to tSocket
   put the result into sError[tSocket]
   put empty into sGot[tSocket]
   write "GO ON" & crlf to socket tSocket
   put the result after sError[tSocket]
   read from socket tSocket until crlf
   teGot tSocket, it
   write "THE REST" & crlf to socket tSocket
   put the result after sError[tSocket]
   read from socket tSocket until crlf
   put the result after sError[tSocket]
   teGot tSocket, it
   teEnd pCase & "/FIRST", tSocket
end teThatWait

-- One that is read from before it can be there
command teAtOnce pCase
   local tSocket
   put "localhost:" & sPorts["good"] into tSocket
   put empty into sEnded[tSocket]
   put empty into sGot[tSocket]
   open secure socket to tSocket
   write empty to socket tSocket with message "teWritten"
   read from socket tSocket until crlf
   put the result into sError[tSocket]
   teGot tSocket, it
   teEnd pCase & "/FIRST", tSocket
end teAtOnce

function teManyLines pLine, pCount
   local tLines
   repeat pCount times
      put pLine & return after tLines
   end repeat
   return tLines
end teManyLines

command teCertificates pCase
   local tSocket
   put teSocket("good", "first") into tSocket
   put empty into sGot[tSocket]
   put empty into sError[tSocket]
   put empty into sEnded[tSocket]
   open secure socket to tSocket with message "teOpened" with verification for host "localhost"
   -- A read that waits comes first here: it has to hear of what goes wrong too
   read from socket tSocket until crlf with message "teGot"
   wait 200 milliseconds with messages
   if sEnded[tSocket] is empty then write empty to socket tSocket with message "teWritten"
   teUntilGot tSocket, "ONE"
   teEnd "CERTIFICATES-" & pCase & "/FIRST", tSocket
end teCertificates

on teOpened pSocket
end teOpened

on teWritten pSocket
end teWritten

on teGot pSocket, pData
   replace crlf with "." in pData
   replace "-" with empty in pData -- (what makes the second line long)
   put pData after sGot[pSocket]
end teGot

on socketError pSocket, pError
   replace return with "; " in pError
   put pError into sError[pSocket]
   put "error" into sEnded[pSocket]
end socketError

on socketClosed pSocket
   put "closed" into sEnded[pSocket]
end socketClosed

on socketTimeout pSocket
   put "timeout" into sEnded[pSocket]
end socketTimeout

command teLog pLine
   put pLine & return after url ("file:" & $OXT_TLSERRORS_LOG)
end teLog
