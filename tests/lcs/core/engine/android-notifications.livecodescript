script "CoreEngineAndroidNotifications"
/*
Copyright (C) 2027 OXT-Beyond contributors.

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

-- The notifications that an app gives itself: what is known of each, which of them
-- still wait, and that one arrives. SQLite keeps them, and Java writes their numbers and
-- times for it: on a phone in Arabic, Persian or Bengali those had other digits than 0 to
-- 9, and a notification was never seen, read or cancelled there.
--
-- CI runs these tests a second time with the app in Arabic (android_tests.py run
-- --language).

-- The payloads of the notifications that arrived, a line each
global gNotified

on TestSetup
   TestSkipIfNot "platform", "android"
   put empty into gNotified
   TestDiagnostic "the app is in the language" && mobileCurrentLocale()
end TestSetup

on TestTeardown
   if there is a stack "Notified" then delete stack "Notified"
end TestTeardown

on TestWhatIsKnownOfANotification
   local tTime, tFirst, tSecond, tDetails
   put the seconds + 7 * 24 * 60 * 60 into tTime
   mobileCreateLocalNotification "Water the plants", "Show me", "the plants", tTime, false, 3
   put the result into tFirst
   mobileCreateLocalNotification "Feed the cat", "Show me", "the cat", tTime + 60, false, 0
   put the result into tSecond
   TestAssert "each has a number of its own", tFirst is an integer and tSecond is an integer and tFirst is not tSecond
   TestAssert "both are waiting", tFirst is among the items of mobileGetRegisteredNotifications() \
         and tSecond is among the items of mobileGetRegisteredNotifications()

   put mobileGetNotificationDetails(tFirst) into tDetails
   TestAssert "its text", tDetails["body"] is "Water the plants"
   TestAssert "its title", tDetails["title"] is "Show me"
   TestAssert "what comes to the script", tDetails["payload"] is "the plants"
   TestAssert "when it is due", tDetails["time"] is tTime
   TestAssert "the number beside the app", tDetails["badge value"] is 3
   put mobileGetNotificationDetails(tSecond) into tDetails
   TestAssert "the other one's", tDetails["payload"] is "the cat" and tDetails["time"] is tTime + 60

   mobileCancelLocalNotification tFirst
   TestAssert "one that is cancelled is gone", tFirst is not among the items of mobileGetRegisteredNotifications()
   TestAssert "and the other still waits", tSecond is among the items of mobileGetRegisteredNotifications()
   mobileCancelAllLocalNotifications
   TestAssert "no one waits when all are cancelled", mobileGetRegisteredNotifications() is empty
end TestWhatIsKnownOfANotification

on TestANotificationArrives
   local tEnd
   -- (It comes to the card of the defaultStack)
   create stack "Notified"
   set the script of stack "Notified" to "on localNotificationReceived pPayload" & return & \
         "global gNotified" & return & \
         "put pPayload & return after gNotified" & return & \
         "end localNotificationReceived"
   set the defaultStack to "Notified"
   go stack "Notified"

   -- (Android waits at least five seconds)
   mobileCreateLocalNotification "Water the plants", "Show me", "the plants", the seconds + 2, false, 0
   put the milliseconds + 45000 into tEnd
   repeat until gNotified is not empty or the milliseconds > tEnd
      wait 50 milliseconds with messages
   end repeat
   TestAssert "it arrives", line 1 of gNotified is "the plants"
   wait 200 milliseconds with messages
   TestAssert "once", the number of lines of gNotified is 1
   TestAssert "and waits no longer", mobileGetRegisteredNotifications() is empty
end TestANotificationArrives
