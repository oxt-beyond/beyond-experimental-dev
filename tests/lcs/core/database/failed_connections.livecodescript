script "CoreDatabaseFailedConnections"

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

-- A program may try to connect again and again while its server is away,
-- so a connection that fails must give back all the memory it took. The
-- client libraries leave that to the driver: MariaDB Connector/C holds some
-- 590 bytes and libpq some 11,000 until the connection is closed, also when
-- it could not be made. (MySQL Connector/C 6.0, the MySQL driver's library
-- until 0.2.7, held nothing.)
--
-- No server is needed: nobody listens on port 1, and the system says so at
-- once. What the process holds is asked of Linux, in kilobytes, so the
-- tests run there only.

on TestMySQLFailedConnections
   -- 590 bytes each would be 11.8 MB
   __TestDriver "mysql", 20000
end TestMySQLFailedConnections

on TestPostgreSQLFailedConnections
   -- 11,000 bytes each would be 22 MB
   __TestDriver "postgresql", 2000
end TestPostgreSQLFailedConnections

private command __TestDriver pDriver, pTimes
   local tBefore, tAfter
   TestSkipIfNot "platform", "linux"
   TestSkipIfNot "database", pDriver
   if $ASAN_OPTIONS is not empty then
      throw "SKIP AddressSanitizer holds on to freed memory"
   end if
   if __Resident() is not a number then
      throw "SKIP the system does not say what a process holds"
   end if
   TestLoadExternal "revdb"
   -- the first ones load the driver and what it needs, which stays
   __FailToConnect pDriver, pTimes div 10
   put __Resident() into tBefore
   __FailToConnect pDriver, pTimes
   put __Resident() into tAfter
   TestAssert pDriver & ": failed connections keep no memory (" & tBefore && "KB, and after" && \
         pTimes && "more" && tAfter && "KB)", tAfter - tBefore < 4000
end __TestDriver

private command __FailToConnect pDriver, pTimes
   local tAnswer
   repeat pTimes
      put revOpenDatabase(pDriver, "127.0.0.1:1", "d", "u", "p") into tAnswer
   end repeat
   -- the client library's own error, so the driver was there and asked it
   TestAssert pDriver & ": nobody listens (" & line 1 of tAnswer & ")", \
         tAnswer is not empty and tAnswer is not an integer and not (tAnswer begins with "revdberr")
end __FailToConnect

-- (Linux gives this file no length)
private function __Resident
   local tStatus
   open file "/proc/self/status" for binary read
   if the result is not empty then return empty
   read from file "/proc/self/status" for 4000
   put it into tStatus
   close file "/proc/self/status"
   filter tStatus with "VmRSS:*"
   return word 2 of tStatus
end __Resident
