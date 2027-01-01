script "CoreNetworkNetworkSettings"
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

-- The settings for sockets and URLs that scripts make: what each begins as, what
-- it takes, and what a broadcast needs. (What the socketTimeoutInterval and the
-- defaultNetworkInterface do is in socket.livecodescript and
-- socket-timeout.livecodescript, and what the httpHeaders do in the tests of
-- libURL.)

local sBroadcasts, sCertificates, sHeaders, sProxy, sInterval, sInterface, sHeard

on TestSetup
   put the allowDatagramBroadcasts into sBroadcasts
   put the sslCertificates into sCertificates
   put the httpHeaders into sHeaders
   put the httpProxy into sProxy
   put the socketTimeoutInterval into sInterval
   put the defaultNetworkInterface into sInterface
   put empty into sHeard
end TestSetup

on TestTeardown
   local tSocket
   set the allowDatagramBroadcasts to sBroadcasts
   set the sslCertificates to sCertificates
   set the httpHeaders to sHeaders
   set the httpProxy to sProxy
   set the socketTimeoutInterval to sInterval
   set the defaultNetworkInterface to sInterface
   repeat for each line tSocket in the openSockets
      close socket tSocket
   end repeat
end TestTeardown

on TestNetworkSettingsBegin
   TestAssertIs "the allowDatagramBroadcasts", the allowDatagramBroadcasts, false
   TestAssertIs "the sslCertificates", the sslCertificates, empty
   TestAssertIs "the httpHeaders", the httpHeaders, empty
   TestAssertIs "the socketTimeoutInterval", the socketTimeoutInterval, 10000
   TestAssertIs "the defaultNetworkInterface", the defaultNetworkInterface, empty
end TestNetworkSettingsBegin

on TestNetworkSettingsAreKept
   local tValue
   set the allowDatagramBroadcasts to true
   TestAssertIs "the allowDatagramBroadcasts set", the allowDatagramBroadcasts, true
   set the allowDatagramBroadcasts to false
   TestAssertIs "the allowDatagramBroadcasts set back", the allowDatagramBroadcasts, false
   
   repeat for each item tValue in ("one,two" & return & "and three,,four")
      set the sslCertificates to tValue
      TestAssert "the sslCertificates set to" && word 1 of tValue && "(" & the number of lines of tValue & ")", the sslCertificates is tValue
      set the httpHeaders to tValue
      TestAssert "the httpHeaders set to" && word 1 of tValue && "(" & the number of lines of tValue & ")", the httpHeaders is tValue
      set the httpProxy to tValue
      TestAssert "the httpProxy set to" && word 1 of tValue && "(" & the number of lines of tValue & ")", the httpProxy is tValue
   end repeat
   
   -- none of them is another's
   set the sslCertificates to "one"
   set the httpHeaders to "two"
   set the httpProxy to "three"
   TestAssertIs "the three of them", the sslCertificates && the httpHeaders && the httpProxy, "one two three"
end TestNetworkSettingsAreKept

-- It is in milliseconds, and one that is shorter than the shortest is one
on TestSocketTimeoutInterval
   local tPair
   repeat for each word tPair in "1:1 2500:2500 1.5:1.5 0.5:1 0:1 -10:1 100000000:100000000"
      set the socketTimeoutInterval to char 1 to (offset(":", tPair) - 1) of tPair
      TestAssertIs "the socketTimeoutInterval of" && tPair, the socketTimeoutInterval, char (offset(":", tPair) + 1) to -1 of tPair
   end repeat
end TestSocketTimeoutInterval

-- The address of one of this computer's networks. What is not one is an error,
-- and leaves the setting as it was.
on TestDefaultNetworkInterface
   local tValue
   set the defaultNetworkInterface to "127.0.0.1"
   TestAssertIs "an address", the defaultNetworkInterface, "127.0.0.1"
   repeat for each item tValue in "localhost,127.0.0,one"
      TestAssertThrow "the defaultNetworkInterface set to" && tValue, "_SetInterface", the long id of me, "EE_PROPERTY_BADNETWORKINTERFACE", tValue
      TestAssertIs "the defaultNetworkInterface after" && tValue, the defaultNetworkInterface, "127.0.0.1"
   end repeat
   set the defaultNetworkInterface to empty
   TestAssertIs "none", the defaultNetworkInterface, empty
end TestDefaultNetworkInterface

on _SetInterface pValue
   set the defaultNetworkInterface to pValue
end _SetInterface

-- The system refuses a datagram to all of a network's computers from a socket
-- that was opened while the allowDatagramBroadcasts was false. (127.255.255.255
-- is that of the computer itself. Other systems treat it as any other.)
on TestBroadcast
   local tBroadcast
   TestSkipIfNot "platform", "Linux"
   put "127.255.255.255:47631" into tBroadcast
   
   accept datagram connections on port 47631 with message "nsHeard"
   TestAssertIs "the listener", the result, empty
   
   open datagram socket to tBroadcast
   TestAssert "a socket that may not", the result is not empty
   
   set the allowDatagramBroadcasts to true
   open datagram socket to tBroadcast
   TestAssertIs "a socket that may", the result, empty
   write "to all" to socket tBroadcast
   TestAssertIs "the write", the result, empty
   repeat 100 times
      if sHeard is not empty then exit repeat
      wait 20 milliseconds with messages
   end repeat
   TestAssertIs "it was heard", sHeard, "to all"
end TestBroadcast

on nsHeard pSender, pData
   put pData after sHeard
end nsHeard
