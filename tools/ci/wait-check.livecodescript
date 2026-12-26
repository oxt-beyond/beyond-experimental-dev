script "oxt_wait_check"
-- Copyright (C) 2026 OXT-Beyond contributors.
--
-- This file is part of OXT-Beyond.
--
-- OXT-Beyond is free software; you can redistribute it and/or modify it under
-- the terms of the GNU General Public License v3 as published by the Free
-- Software Foundation.
--
-- OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
-- WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
-- FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
-- details.
--
-- You should have received a copy of the GNU General Public License
-- along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.

-- The stack of tools/ci/wait_check.py. It waits "with messages" twice, for
-- kWait milliseconds each: once while a socket opens and is answered, and once
-- while that script presses the mouse on it. Every message that comes is a
-- line: how long after the start of its wait it came, and its name.
--
-- Then it does each of kKinds for as long, and that script presses Control-period
-- meanwhile. An error stops the handler, so errorDialog goes on with the next. A
-- read from a socket says in the result that it was interrupted. The last must not
-- be stopped, and the stack gets the key when it has ended.
--
-- Environment: OXT_WAIT_LOG (the file the lines go to). The window is at
-- 100,100 on the screen, 300 pixels wide and high.

constant kWait = 5000
constant kKinds = "wait,loop,shell,read,protected"

local sStart, sPort, sKind

on startup
   insert the script of me into back
   create stack "WaitCheck"
   set the rect of stack "WaitCheck" to 100,100,400,400
   set the defaultStack to "WaitCheck"
   go stack "WaitCheck"
   accept connections on port 0 with message "skAccepted"
   put it into sPort
   send "beginWaits" to me in 1500 milliseconds
end startup

on beginWaits
   put the milliseconds into sStart
   open socket to "127.0.0.1:" & sPort with message "skOpened"
   wait kWait milliseconds with messages
   logLine "WAITED"

   put the milliseconds into sStart
   logLine "READY"
   wait kWait milliseconds with messages
   logLine "WAITED"

   put 0 into sKind
   send "nextKind" to me in 0 milliseconds
end beginWaits

on nextKind
   local tKind, tEnd, tFound
   add 1 to sKind
   put item sKind of kKinds into tKind
   if tKind is empty then
      quit
      exit nextKind
   end if

   set the allowInterrupts to (tKind is not "protected")
   put the milliseconds into sStart
   logLine "BEGIN" && tKind
   switch tKind
      case "wait"
      case "protected"
         wait kWait milliseconds
         break
      case "loop"
         put the milliseconds + kWait into tEnd
         repeat until the milliseconds >= tEnd
            wait 50 milliseconds
         end repeat
         break
      case "shell"
         get shell("sleep" && kWait div 1000)
         break
      case "read"
         read from socket ("127.0.0.1:" & sPort) for 1 line
         put the result into tFound
         break
   end switch
   if tKind is "protected" then put the interrupt into tFound
   logLine "ENDED" && tKind && tFound
   send "nextKind" to me in 500 milliseconds
end nextKind

on errorDialog
   logLine "STOPPED" && item sKind of kKinds
   send "nextKind" to me in 0 milliseconds
end errorDialog

on commandKeyDown pKey
   logLine "KEY" && pKey
end commandKeyDown

on skAccepted pSocket
   read from socket pSocket for 1 line with message "skAsked"
end skAccepted

on skOpened pSocket
   logLine "OPENED"
   write "how are you" & return to socket pSocket
   read from socket pSocket for 1 line with message "skAnswered"
end skOpened

on skAsked pSocket, pData
   write "fine" & return to socket pSocket
end skAsked

on skAnswered pSocket, pData
   logLine "ANSWERED" && pData
end skAnswered

on mouseDown
   logLine "PRESSED"
   send "afterMouseDown" to me in 0 milliseconds
end mouseDown

on afterMouseDown
   logLine "AFTER"
end afterMouseDown

on mouseUp
   logLine "RELEASED"
end mouseUp

private command logLine pLine
   if the last char of pLine is return then delete the last char of pLine
   open file $OXT_WAIT_LOG for append
   write (the milliseconds - sStart) && pLine & linefeed to file $OXT_WAIT_LOG
   close file $OXT_WAIT_LOG
end logLine
