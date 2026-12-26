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
-- Environment: OXT_WAIT_LOG (the file the lines go to). The window is at
-- 100,100 on the screen, 300 pixels wide and high.

constant kWait = 5000

local sStart, sPort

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
   quit
end beginWaits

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
