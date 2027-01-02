script "MenuBarButtons"
/*
Copyright (C) 2027 OXT-Beyond contributors.

This file is part of OXT-Beyond, a fork of LiveCode Community.

LiveCode is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

LiveCode is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with LiveCode.  If not see <http://www.gnu.org/licenses/>.  */

-- OXT-Beyond: the menu bar brings its buttons up to date once for all that
-- happens in one go. It did so for each object that was made, renamed or
-- deleted, and looked through the list of the waiting messages each time,
-- which grows with each renamed object: a thousand new names took the
-- square of a thousand.

constant kUser = "TestMenuBarUser"

local sTools

on TestSetup
   set the itemDelimiter to slash
   put the long id of stack (item 1 to -3 of the filename of this me & "/_toolwindows.livecodescript") into sTools
   insert the script of sTools into back
   waitForStartedIDE
   if there is no stack kUser then
      create stack kUser
   end if
end TestSetup

on TestTeardown
   if there is a stack kUser then
      delete stack kUser
   end if
   wait 50 milliseconds with messages
   remove the script of sTools from back
end TestTeardown

-- How often the buttons wait to be brought up to date
private function __Waiting
   local tLine, tCount
   put 0 into tCount
   repeat for each line tLine in the pendingMessages
      if item 3 of tLine is "mbButtonsDue" then
         add 1 to tCount
      end if
   end repeat
   return tCount
end __Waiting

-- The button "Inspector" can be used while a stack of the user's is in front
private function __CanInspect
   return the disabled of button "Inspector" of group "toolbar" of stack "revMenuBar" is false
end __CanInspect

-- Does what waits from before, and makes the button one that cannot be used
private command __DisableIt
   set the defaultStack to kUser
   wait 100 milliseconds with messages
   lock messages
   disable button "Inspector" of group "toolbar" of stack "revMenuBar"
   unlock messages
end __DisableIt

-- Waits until nothing waits, for 10 seconds at the most: a busy computer
-- takes its time
private command __WaitForIt
   local tUntil
   put the milliseconds + 10000 into tUntil
   repeat
      wait 100 milliseconds with messages
      if __Waiting() is 0 or the milliseconds > tUntil then exit repeat
   end repeat
end __WaitForIt

on TestOnceForAll
   local i
   __DisableIt
   TestAssert "nothing waits", __Waiting() is 0 and not __CanInspect()
   repeat with i = 1 to 5
      create button ("old" && i)
      set the name of button ("old" && i) of stack kUser to "new" && i
   end repeat
   TestDiagnostic "waiting after ten changes:" && __Waiting()
   TestAssert "once for ten changes, and not yet", __Waiting() is 1 and not __CanInspect()
   __WaitForIt
   TestAssert "then the buttons are as they should be", __CanInspect() and __Waiting() is 0
   delete button "new 1" of stack kUser
   __DisableIt
   create button "another"
   __WaitForIt
   TestAssert "the next change brings them up to date again", __CanInspect() and __Waiting() is 0
end TestOnceForAll

-- (the Message Box can cancel what waits)
on TestCanceled
   local tLine
   __DisableIt
   create button "one"
   repeat for each line tLine in the pendingMessages
      if item 3 of tLine is "mbButtonsDue" then
         cancel item 1 of tLine
      end if
   end repeat
   TestAssert "canceled", __Waiting() is 0
   wait 1100 milliseconds with messages
   TestAssert "so nothing came", not __CanInspect()
   create button "two"
   TestAssert "the next change puts them off anew", __Waiting() is 1
   __WaitForIt
   TestAssert "and they are as they should be", __CanInspect()
end TestCanceled

-- (a second for two hundred is ten times what the buttons took before for
-- forty of them)
on TestManyNames
   local i, tStart
   set the defaultStack to kUser
   lock screen
   repeat with i = 1 to 200
      create button ("old" && i)
   end repeat
   __WaitForIt
   put the milliseconds into tStart
   repeat with i = 1 to 200
      dispatch "ideActiveStacksChanged" to stack "revMenuBar"
   end repeat
   put the milliseconds - tStart into tStart
   unlock screen
   TestDiagnostic "two hundred times told:" && tStart && "ms"
   TestAssert "telling it takes no time", tStart < 200
end TestManyNames
