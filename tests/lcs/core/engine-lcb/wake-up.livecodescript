script "CoreEngineExtensionsWakeUp"
/*
Copyright (C) 2026 OpenXTalk-Beyond contributors

This file is part of OpenXTalk-Beyond, a fork of LiveCode Community.

LiveCode is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

LiveCode is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with LiveCode.  If not see <http://www.gnu.org/licenses/>.  */

/*
A script that waits sleeps, and what comes meanwhile wakes the engine: another
of its threads has seen something on a socket, for one, or an extension has
logged something (engine/src/notify.cpp). When such a wake-up is lost, the
message about it comes with the next one, a minute later perhaps.
*/

local sPort, sClient, sPeer, sWhen, sCount, sGaveUp

on TestSetup
   TestSkipIfNot "lcb"
   -- a browser's page cannot listen on a socket
   TestSkipIf "platform", "HTML5"
   -- the server engine does not watch its sockets
   TestSkipIf "environment", "server"

   TestLoadAuxiliaryExtension "_engine"
   accept connections on port 0 with message "wkAccepted"
   put it into sPort
   put empty into sPeer
   put 0 into sCount
end TestSetup

on TestTeardown
   local tSocket
   repeat for each line tSocket in the openSockets
      close socket tSocket
   end repeat
   wait 20 milliseconds with messages
end TestTeardown

on wkAccepted pSocket
   put the milliseconds into sWhen
   put pSocket into sPeer
end wkAccepted

on wkOpened pSocket
end wkOpened

on wkAnswered pSocket
   put the milliseconds into sWhen
end wkAnswered

on wkGiveUp
   put true into sGaveUp
end wkGiveUp

-- Sleeps until one of the messages above comes, or for ten seconds. This is how
-- long that took
private function _TimeToHear
   local tStart, tGiveUp
   put the milliseconds into tStart
   put false into sGaveUp
   send "wkGiveUp" to me in 10 seconds
   put the result into tGiveUp
   -- ("wait until" would look at it itself, five times a second)
   repeat until sWhen is not empty or sGaveUp
      wait for messages
   end repeat
   cancel tGiveUp
   if sWhen is empty then return "nothing in 10 seconds"
   return sWhen - tStart
end _TimeToHear

-- Asks the other end for an answer pDelay milliseconds from now
private command _Ask pDelay
   put empty into sWhen
   read from socket sPeer for 1 char with message "wkAnswered"
   write pDelay & return to socket sPeer
end _Ask

private command _CheckTime pDescription, pTime
   TestAssert pDescription && "is told at once", pTime is a number and pTime < 5000
   if pTime is a number then put " ms" after pTime
   TestDiagnostic pDescription & ":" && pTime
end _CheckTime

private command _StartTheOtherEnd
   local tEngine, tStack
   if the platform is "android" then
      throw "SKIP test runs a stack in another engine, which an Android app cannot start"
   end if
   set the itemDelimiter to ":"
   put item 2 to -1 of the address into tEngine
   set the itemDelimiter to slash
   put the effective filename of me into tStack
   put "_answers.livecodescript" into item -1 of tStack
   put empty into sWhen
   open process (quote & tEngine & quote && "-ui" && quote & tStack & quote && sPort) for neither
   get _TimeToHear()
   if sWhen is empty then throw "the other engine has not connected"
end _StartTheOtherEnd

-- What the engine does with a log needs no other thread, but it is woken for it as
-- it is for a socket
on TestASocketAfterALog
   local tLogs, i
   _StartTheOtherEnd
   repeat for each item tLogs in "0,1,1,2,0"
      repeat with i = 1 to tLogs
         TestExtensionLog_String
      end repeat
      wait 20 milliseconds with messages
      _Ask 100
      _CheckTime "an answer after" && tLogs && "logs", _TimeToHear()
   end repeat
end TestASocketAfterALog

-- What comes while the engine draws the screen, just before it sleeps, must wake
-- it as well. With windows it wakes four times a second in any case: one that was
-- lost makes the answer late, by a tenth of a second or two.
on TestASocketWhileTheScreenIsDrawn
   local tTime, tLongest, tLate, tRound, i
   if the environment is "command line" then
      throw "SKIP test needs windows, which the engine has not with -ui"
   end if
   create stack "drawn"
   set the defaultStack to "drawn"
   set the rect of stack "drawn" to 100, 100, 900, 700
   repeat with i = 1 to 200
      create graphic ("g" & i)
      set the style of graphic ("g" & i) to "oval"
      set the filled of graphic ("g" & i) to true
   end repeat
   _StartTheOtherEnd
   put 0 into tLongest
   put 0 into tLate
   repeat with tRound = 1 to 400
      lock screen
      repeat with i = 1 to 200
         set the rect of graphic ("g" & i) to i, i, i + 300 + tRound mod 7, i + 300
      end repeat
      unlock screen
      _Ask tRound mod 12
      put _TimeToHear() into tTime
      if tTime is not a number then exit repeat
      put max(tLongest, tTime) into tLongest
      if tTime > 100 then add 1 to tLate
   end repeat
   delete stack "drawn"
   TestDiagnostic tRound - 1 && "rounds, the longest" && tLongest && "ms," && tLate && "over 100 ms"
   TestAssertIs "each is told", tTime is a number, true
   TestAssert "at once", tLate < 5
end TestASocketWhileTheScreenIsDrawn

on wkRead pSocket, pData
   add 1 to sCount
   read from socket pSocket for 1 char with message "wkRead"
   write "x" to socket sClient
end wkRead

-- A script that is busy looks with a wait of no length what has come. The engine
-- does not sleep then, but is woken all the same, each time
on TestManyMessagesWithoutASleep
   local tMany, tLast, tWhen, tTurns
   put 70000 into tMany
   if the platform is "android" then put 2000 into tMany

   put empty into sWhen
   put "127.0.0.1:" & sPort into sClient
   open socket to sClient with message "wkOpened"
   _CheckTime "a connection", _TimeToHear()
   read from socket sPeer for 1 char with message "wkRead"
   write "x" to socket sClient
   put 0 into tLast
   put the milliseconds into tWhen
   repeat until sCount >= tMany
      wait 0 milliseconds with messages
      if sCount is not tLast then
         put sCount into tLast
         put the milliseconds into tWhen
      else if the milliseconds - tWhen > 10000 then
         exit repeat
      end if
   end repeat
   TestDiagnostic sCount && "messages of" && tMany
   TestAssertIs "all of them come", sCount >= tMany, true

   -- After that a wait sleeps again, and is not woken once more for each of them
   close socket sPeer
   wait 100 milliseconds with messages
   put false into sGaveUp
   send "wkGiveUp" to me in 300 milliseconds
   put 0 into tTurns
   repeat until sGaveUp
      add 1 to tTurns
      wait for messages
   end repeat
   TestDiagnostic "turns in 300 ms without anything new:" && tTurns
   TestAssert "a wait sleeps again", tTurns < 100
end TestManyMessagesWithoutASleep
