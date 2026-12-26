script "_WithoutInput"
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

-- Connects to itself and says how that went, for TestAnEngineWithoutAnInput in
-- socket.livecodescript
local sAccepted

on skAccepted pSocket
   put "accepted" into sAccepted
end skAccepted

on startup
   local tPort
   accept connections on port 0 with message "skAccepted"
   put it into tPort
   open socket to "127.0.0.1:" & tPort
   write the result & return to stdout
   repeat 300 times
      if sAccepted is not empty then exit repeat
      wait 10 milliseconds with messages
   end repeat
   write sAccepted & return to stdout
   quit 0
end startup
