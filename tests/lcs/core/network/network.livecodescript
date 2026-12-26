script "CoreNetwork"
-- Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
-- (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
-- Seth Morrow (2026); its Git history and CHANGELOG.md say what changed.

/*
Copyright (C) 2015 LiveCode Ltd.

This file is part of LiveCode.

LiveCode is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

LiveCode is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with LiveCode.  If not see <http://www.gnu.org/licenses/>.  */

on TestSetup
   if the platform is "HTML5" then
      return "SKIP DNS and socket APIs unavailable on HTML5"
   end if
end TestSetup

on TestNetworkDNSServers
   TestAssert "dnsservers", the dnsservers is not empty

   repeat for each line tServer in the dnsservers
   	set the itemdelimiter to "."
      local tIPv4Items
      put the number of items in tServer into tIPv4Items
      set the itemdelimiter to ":"
      local tIPv6Items
      put the number of items in tServer into tIPv6Items
   	TestAssert "test", tIPv4Items is 4 or tIPv6Items is 8
      
      if tIPv4Items is 4 then
         set the itemdelimiter to "."
      end if
      
   	repeat for each item tComponent in tServer
         if tIPv4Items is 4 then
      		TestAssert "test", tComponent is an integer
      		TestAssert "test", tComponent >= 0 and tComponent <= 255
         else
            TestAssert "test", tComponent is empty or \
               baseConvert(tComponent, 16, 10) <= 0xffff
         end if
   	end repeat
   end repeat

end TestNetworkDNSServers

-- The dnsServers answers (a list, perhaps empty) and never throws. On
-- Android LiveCode 9.6.3's engine had no way to find them and threw
-- (error 198); Beyond's asks Android for the active network's.
on TestNetworkDNSServersAnswers
   local tServers, tError
   try
      put the dnsservers into tServers
   catch tError
   end try
   TestAssert "the dnsServers does not throw", tError is empty
   repeat for each line tServer in tServers
      TestAssert "no empty line or scope in" && tServer, \
            tServer is not empty and "%" is not in tServer
   end repeat
end TestNetworkDNSServersAnswers

-- What a proxy script is told when it asks for this computer's address (libURL
-- gives such a script the function myIpAddress())
on TestNetworkProxyScriptAsksForTheAddress
   local tAnswer
   TestSkipIfNot "platform", "MacOS,Win32"
   put HTTPProxyForURL("http://example.com/", "example.com", \
         "function __FindProxyForURL(url, host) { return 'at ' + __myIpAddress(); } 1") into tAnswer
   if tAnswer is empty then
      throw "SKIP an engine without windows runs no proxy scripts"
   end if
   TestAssertIs "it is told", char 1 to 3 of tAnswer, "at "
   delete char 1 to 3 of tAnswer
   TestDiagnostic tAnswer
   -- (none, on a computer without a network)
   TestAssert "an address of this computer", \
         tAnswer is empty or tAnswer is among the lines of the networkInterfaces
end TestNetworkProxyScriptAsksForTheAddress

-- OXT-Beyond: the tests that look up livecode.com or google.com and
-- connect to them skip themselves where tools/ci/run_engine_tests.py
-- found no internet (OXT_TEST_NO_INTERNET is 1; "internet" in
-- tests/_testlib.livecodescript), and run as before everywhere else
on TestInternetRequirementFollowsTheRunner
   local tSaved
   put $OXT_TEST_NO_INTERNET into tSaved
   TestAssert "skipped when OXT_TEST_NO_INTERNET is 1", \
         __InternetRequirementWith("1") is "SKIP test requires internet"
   TestAssert "run when OXT_TEST_NO_INTERNET is 0", __InternetRequirementWith("0") is empty
   TestAssert "run when OXT_TEST_NO_INTERNET is not set", __InternetRequirementWith(empty) is empty
   put tSaved into $OXT_TEST_NO_INTERNET
end TestInternetRequirementFollowsTheRunner

-- What TestSkipIfNot "internet" throws when OXT_TEST_NO_INTERNET is
-- pValue, or empty when it throws nothing
private function __InternetRequirementWith pValue
   local tError
   put pValue into $OXT_TEST_NO_INTERNET
   try
      TestSkipIfNot "internet"
   catch tError
   end try
   return tError
end __InternetRequirementWith

on TestNetwork4
   TestSkipIfNot "internet"

TestAssert "hostnametoaddress", hostnametoaddress("google-public-dns-a.google.com") is "8.8.8.8"

end TestNetwork4
on TestNetwork13
   TestSkipIfNot "internet"

put "www.livecode.com:80|" & uuid() into tSock
open socket tSock
TestAssert "test", tSock is among the lines of the openSockets
close socket tSock

end TestNetwork13

on TestPeerAddress
   -- OXT-Beyond: the peerAddress is a desktop and server function; on
   -- Android and iOS it answers empty (TestPeerAddressIsEmptyOnMobile)
   if the platform is among the items of "android,iphone" then
      TestSkip "peeraddress", "the peerAddress is desktop and server only"
      exit TestPeerAddress
   end if
   TestSkipIfNot "internet"
   put "www.livecode.com:80|" & uuid() into tSock
open socket tSock 

local tTimeOut, tTime
put 100 into tTimeout
put the millisecs into tTime
repeat while the millisecs - tTime < tTimeOut
	get the peeraddress of tSock
	if it is not empty then
		TestAssert "peeraddress", it is among the lines of hostnametoaddress(tSock)
		-- OXT-Beyond: what was compared, in a line (on an Android
		-- emulator the address was not among them with OXT-Beyond's
		-- engine, each run, and the connection took longer than the
		-- test waits with LiveCode 9.6.3's)
		local tAddresses
		put hostnametoaddress(tSock) into tAddresses
		replace return with comma in tAddresses
		TestDiagnostic "the peeraddress:" && it & "; hostnametoaddress:" && tAddresses
		close socket tSock
		exit TestPeerAddress
	end if
end repeat

TestSkip "peeraddress", "connection timed out"
close socket tSock
end TestPeerAddress

-- OXT-Beyond: on Android and iOS the peerAddress answers empty, whatever
-- the handler did before it. It used to put nothing into its answer, and
-- the engine handed on what that answer's storage last held: on an
-- Android emulator OXT-Beyond's engine gave "100", the number the handler
-- had just put into a variable (the old TestPeerAddress's timeout), and
-- LiveCode 9.6.3's engine stopped the app (a native crash)
on TestPeerAddressIsEmptyOnMobile
   if the platform is not among the items of "android,iphone" then
      TestSkip "peeraddress on mobile", "not Android or iOS"
      exit TestPeerAddressIsEmptyOnMobile
   end if
   TestSkipIfNot "internet"
   local tSock, tTimeout, tTime, tAddress
   put "www.livecode.com:80|" & uuid() into tSock
   open socket tSock
   put 100 into tTimeout
   put the millisecs into tTime
   repeat while the millisecs - tTime < tTimeout
      put the peeraddress of tSock into tAddress
      if tAddress is not empty then
         exit repeat
      end if
   end repeat
   TestAssert "the peerAddress of an open socket is empty on mobile", tAddress is empty
   TestDiagnostic "the peeraddress:" && tAddress
   close socket tSock
   -- a value the answer's storage could still hold
   put 200 into tTimeout
   put peerAddress("no such socket") into tAddress
   TestAssert "the peerAddress of no socket is empty on mobile", tAddress is empty
end TestPeerAddressIsEmptyOnMobile

on TestOpenSocketFrom
   TestSkipIfNot "internet"
   put "livecode.com|" & uuid() into tSock

   open socket from ":8000" to tSock
   TestAssert "open socket from", tSock is among the lines of the openSockets
   close socket tSock
end TestOpenSocketFrom

-- The path of lsof, or empty when it is not installed: Windows has no
-- lsof, and not every Linux has it (the Linux CI container has none)
private function __LsofPath
   if the platform is not "MacOS" and the platform is not "Linux" then
      return empty
   end if
   local tPath
   repeat for each item tPath in "/usr/sbin/lsof,/usr/bin/lsof"
      if there is a file tPath then
         return tPath
      end if
   end repeat
   put line 1 of shell("command -v lsof") into tPath
   if tPath is not empty and there is a file tPath then
      return tPath
   end if
   return empty
end __LsofPath

on TestOpenSocketFromWithLSOF
   local tLsof
   put __LsofPath() into tLsof
   if tLsof is empty then
      TestSkip "open socket from testing with lsof", "lsof is not installed"
      exit TestOpenSocketFromWithLSOF
   end if

   -- a connection to a server of this process, which needs no outside host
   local tPort, tSock
   accept connections on port "0" with message "connectedPlaceHolder"
   put it into tPort
   put "127.0.0.1:" & tPort into tSock
   open socket from ":8001" to tSock
   TestAssert "open socket result is empty: " & the result, the result is empty

   -- The TCP sockets of this process on port 8001, with addresses and ports
   -- as numbers (-n -P): the one opened from local port 8001 has it before
   -- the "->" (the server's end of the connection has it after)
   local tSockets
   put shell(tLsof && "-nP -a -p" && the processID && "-iTCP:8001") into tSockets
   TestDiagnostic tSockets
   TestAssert "open socket from testing with lsof", tSockets contains ":8001->"
   close socket tSock
   close socket tPort
end TestOpenSocketFromWithLSOF

on TestOpenSocketFromMultipleHostsSamePort
   TestSkipIfNot "internet"
   put "livecode.com|" & uuid() into tSock1
   put "google.com|" & uuid() into tSock2
   open socket from ":8002" to tSock1
   TestAssert "open socket result is empty: " & the result, the result is empty
   TestAssert "open socket from with multiple hosts on same local port", tSock1 is among the lines of the openSockets
   open socket from ":8002" to tSock2
   TestAssert "open socket result is empty: " & the result, the result is empty
   -- the second open looks up its host in a wait that also handles the
   -- first socket, and ends it if its connection failed meanwhile, which
   -- frees the local port: then the two sockets never shared it
   if tSock1 is among the lines of the openSockets then
      TestAssert "open socket from with multiple hosts on same local port", tSock2 is among the lines of the openSockets
   else
      TestSkip "open socket from with multiple hosts on same local port", "the first connection failed before the second socket was opened"
   end if
   close socket tSock1
   close socket tSock2
end TestOpenSocketFromMultipleHostsSamePort

on TestOpenSocketFromSameHostDifferentPort
   TestSkipIfNot "internet"
   put "livecode.com|" & uuid() into tSock1
   put "livecode.com|" & uuid() into tSock2
   open socket from ":8003" to tSock1
   open socket from ":8004" to tSock2
   TestAssert "open socket from with same host on different local port", tSock1 is among the lines of the openSockets
   TestAssert "open socket from with same host on different local port", tSock2 is among the lines of the openSockets
   close socket tSock1
   close socket tSock2
end TestOpenSocketFromSameHostDifferentPort

on TestOpenSocketFromWithAddress
   TestSkipIfNot "internet"
   local tLocalAddress
   repeat for each line tInterface in the networkInterfaces
      if tInterface is not "127.0.0.1" then
         put tInterface into tLocalAddress
         exit repeat
      end if
   end repeat

   if tLocalAddress is not empty then
      put "livecode.com|" & uuid() into tSock
      open socket from tLocalAddress to tSock
      TestAssert "open socket from with local address", tSock is among the lines of the openSockets
      close socket tSock
   end if
end TestOpenSocketFromWithAddress

on TestOpenSocketFromWithAddressAndPort
   TestSkipIfNot "internet"
   local tLocalAddress
   repeat for each line tInterface in the networkInterfaces
      if tInterface is not "127.0.0.1" then
         put tInterface into tLocalAddress
         exit repeat
      end if
   end repeat

   if tLocalAddress is not empty then
      put "livecode.com|" & uuid() into tSock
      open socket from tLocalAddress & ":8005" to tSock
      TestAssert "open socket from with local address and port", tSock is among the lines of the openSockets
      close socket tSock
   end if
end TestOpenSocketFromWithAddressAndPort

on TestOpenSocketFromMultipleHostsSameAddress
   TestSkipIfNot "internet"
   local tLocalAddress
   repeat for each line tInterface in the networkInterfaces
      if tInterface is not "127.0.0.1" then
         put tInterface into tLocalAddress
         exit repeat
      end if
   end repeat

   if tLocalAddress is not empty then
      put "livecode.com|" & uuid() into tSock1
      put "google.com|" & uuid() into tSock2
      open socket from tLocalAddress & ":8006" to tSock1
      TestAssert "open socket result is empty: " & the result, the result is empty
      TestAssert "open socket from with multiple hosts using same local address", tSock1 is among the lines of the openSockets
      open socket from tLocalAddress & ":8006" to tSock2
      TestAssert "open socket result is empty: " & the result, the result is empty
      -- the second open looks up its host in a wait that also handles the
      -- first socket, and ends it if its connection failed meanwhile, which
      -- frees the local port: then the two sockets never shared it
      if tSock1 is among the lines of the openSockets then
         TestAssert "open socket from with multiple hosts using same local address", tSock2 is among the lines of the openSockets
      else
         TestSkip "open socket from with multiple hosts using same local address", "the first connection failed before the second socket was opened"
      end if
      close socket tSock1
      close socket tSock2
   end if
end TestOpenSocketFromMultipleHostsSameAddress

on TestOpenSocketFromSameHostDifferentAddress
   TestSkipIfNot "internet"
   local tLocalAddresses
   put the networkInterfaces into tLocalAddresses
   filter tLocalAddresses without "127.0.0.1"

   if the number of lines in tLocalAddresses > 1 then
      local tSocketCount
      put 1 into tSocketCount
      local tSockets
      repeat for each line tLocalAddress in tLocalAddresses
         put "livecode.com|" & uuid() into tSock
         open socket from tLocalAddress & ":8007" to tSock
         TestAssert "open socket from with same host on different local address", tSock is among the lines of the openSockets
         put tSock into tSockets[tSocketCount]
         add 1 to tSocketCount
      end repeat
      repeat with tSocketCount = 1 to the number of lines in tLocalAddresses
         close socket tSockets[tSocketCount]
      end repeat
   end if
end TestOpenSocketFromSameHostDifferentAddress

on TestOpenSocketFromWithAddressUsingLocalServer
   accept connections on port "8008" with message "connectedPlaceHolder"
   wait until "8008" is among the lines of the openSockets with messages

   open socket from "127.0.0.1" to "127.0.0.1:8008"
   TestAssert "open socket from with local address to local server", "127.0.0.1:8008" is among the lines of the openSockets

   repeat for each line tSocket in the openSockets
      close socket tSocket
   end repeat
end TestOpenSocketFromWithAddressUsingLocalServer

on TestOpenSocketFromWithAddressAndPortUsingLocalServer
   accept connections on port "8009" with message "connectedPlaceHolder"
   wait until "8009" is among the lines of the openSockets with messages

   open socket from "127.0.0.1:8010" to "127.0.0.1:8009"
   TestAssert "open socket from with local address and port to local server", "127.0.0.1:8009" is among the lines of the openSockets

   close socket "127.0.0.1:8010"
   close socket "127.0.0.1:8009"
   close socket "8009"
end TestOpenSocketFromWithAddressAndPortUsingLocalServer

on TestAcceptConnectionsInEphemeralPortRange
   -- in lieu of coming up with a per-OS/config list of ephemeral ranges
   -- we will just test if the port opened is greater than 1024 which
   -- is the bare minimum for BSD sockets then try and connect to it
   local tPort
   accept connections on port "0" with message "connectedPlaceHolder"
   put it into tPort
   
   TestAssert "accept on port 0 binds to socket in ephemeral port range", tPort > 1024
   TestAssert "ephemeral port is in the open sockets", tPort is among the lines of the openSockets
   TestAssert "Port 0 is not in the open sockets", 0 is not among the lines of the openSockets
   
   local tSocket
   put "127.0.0.1:" & tPort into tSocket
   
   open socket to tSocket
   TestAssert "open socket to ephemeral port", tSocket is among the lines of the openSockets
   
   close socket tSocket
   close socket tPort
end TestAcceptConnectionsInEphemeralPortRange

-- OXT-Beyond: a socket name or an address with no host before its colon
-- ("", ":80", "::1") crashed the engine in open socket and in
-- hostAddressToName (LiveCode Community 9.6.3 too).
on TestHostAddressToNameWithNoHost
   -- (the result is read before TestAssert runs: a handler call clears it)
   local tName, tResult
   put hostAddressToName(empty) into tName
   put the result into tResult
   TestAssert "hostAddressToName of empty is empty", tName is empty
   TestAssert "hostAddressToName of empty sets the result", tResult is "invalid host address"
   TestAssert "hostAddressToName of a port alone is empty", hostAddressToName(":80") is empty
   TestAssert "hostAddressToName of an IPv6 address is empty", hostAddressToName("::1") is empty
   TestAssert "hostAddressToName of a bad address is empty, as before", hostAddressToName("999.1.1.1") is empty
end TestHostAddressToNameWithNoHost

on TestOpenSocketWithNoHost
   local tBefore
   put the openSockets into tBefore

   open socket to empty
   TestAssert "open socket to empty reports an error", the result is not empty
   TestAssert "open socket to empty opens nothing", the openSockets is tBefore

   open socket to ":8099"
   TestAssert "open socket to a port alone reports an error", the result is not empty
   TestAssert "open socket to a port alone opens nothing", the openSockets is tBefore

   open datagram socket to ":8099"
   TestAssert "open datagram socket to a port alone reports an error", the result is not empty

   open socket to ":8099" with message "socketOpened"
   TestAssert "open socket with message to a port alone reports an error", the result is not empty
   TestAssert "open socket with message to a port alone opens nothing", the openSockets is tBefore
end TestOpenSocketWithNoHost
