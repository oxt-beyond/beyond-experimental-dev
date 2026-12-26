script "oxt_term_check"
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

-- The stack of tools/ci/term_check.py: a window, and what a stack may do when
-- the engine is told to end. $OXT_TERM_CHECK_MODE says what it does:
--
--   idle      nothing: it has nothing to say about shutDownRequest
--   busy      a script runs that never waits
--   refuse    the first shutDownRequest is refused, and the second passed
--   slow      the same, a second after each is asked
--   frozen    a message a millisecond keeps the engine at the display, and
--             shutDownRequest is passed at once
--   display   the same, and shutDownRequest waits with messages, which takes
--             the display too, before it is passed
--   later     one message has the engine go to the display, and none comes
--             after it. The first shutDownRequest is refused and a message is
--             sent, and the second is passed
--   work      a script that never waits takes and gives back memory, moves a
--             button and writes in a field all the time. A hundredth
--             shutDownRequest is passed, and those before it refused
--   dialog    as refuse, with a file dialog open
--   select    as refuse, while a script waits for an area of the screen to be
--             selected
--
-- It writes what happens to $OXT_TERM_CHECK_LOG, a line each.

local sMode, sAsked, sCount

on startup
   put $OXT_TERM_CHECK_MODE into sMode
   put 0 into sAsked
   create stack "Shown"
   set the rect of stack "Shown" to 60, 60, 360, 260
   create button "Moving" in card 1 of stack "Shown"
   create field "Written" in card 1 of stack "Shown"
   go stack "Shown"
   if sMode is among the items of "frozen,display" then
      send "goAgain" to me in 1 millisecond
   end if
   if sMode is "busy" then
      send "neverWait" to me in 200 milliseconds
   else
      send "ready" to me in 200 milliseconds
   end if
end startup

on ready
   logLine "READY"
   switch sMode
      case "later"
         send "goOnce" to me in 1 second
         break
      case "work"
         repeat forever
            work
         end repeat
         break
      case "dialog"
         answer file "Choose"
         break
      case "select"
         import snapshot
         break
   end switch
end ready

private command work
   local tArray
   repeat with i = 1 to 100
      put "abc" & i & "def" into tArray[i]
      giveResult
      -- (the messages that the engine sends for a signal must not change it)
      if the result is not "kept" then
         logLine "LOST the result"
      end if
   end repeat
   get the keys of tArray
   sort lines of it numeric
   replace return with comma in it
   add 1 to sCount
   set the loc of button "Moving" of card 1 of stack "Shown" to 50 + sCount mod 200, 50 + sCount mod 100
   put it into field "Written" of card 1 of stack "Shown"
end work

private command giveResult
   return "kept"
end giveResult

on goOnce
end goOnce

on goAgain
   send "goAgain" to me in 1 millisecond
end goAgain

on neverWait
   logLine "READY"
   repeat forever
      get 1
   end repeat
end neverWait

on shutDownRequest
   if sMode is "idle" then
      pass shutDownRequest
   end if
   add 1 to sAsked
   logLine "ASKED" && sAsked
   if sMode is "work" then
      work
   else if sMode is "slow" then
      wait 1 second with messages
   else if sMode is "display" then
      wait 100 milliseconds with messages
   end if
   if sMode is "later" and sAsked is 1 then
      send "doLater" to me in 0 seconds
   end if
   logLine "ANSWERED" && sAsked
   if sMode is among the items of "refuse,slow,later,dialog,select" and sAsked is 1 then
      exit shutDownRequest
   end if
   if sMode is "work" and sAsked < 100 then
      exit shutDownRequest
   end if
   pass shutDownRequest
end shutDownRequest

on doLater
   logLine "LATER"
end doLater

private command logLine pLine
   open file $OXT_TERM_CHECK_LOG for append
   write pLine & return to file $OXT_TERM_CHECK_LOG
   close file $OXT_TERM_CHECK_LOG
end logLine
