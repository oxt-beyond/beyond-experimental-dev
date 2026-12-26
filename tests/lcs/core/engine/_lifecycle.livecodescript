script "_lifecycle"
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

/*
Run by lifecycle.livecodescript in an engine of its own, with -ui: it writes
the messages that it gets as it starts and ends to stdout, one a line, and a
handler's end as "/" and its name. The argument after its file's name says
what else it does, and where. With nothing else to do it asks itself for
_later when it has opened, which quits with status 3.
*/

local sScenario, sArgument, sDone

private command _say pWhat
   write pWhat & return to stdout
end _say

-- True the first time that the scenario is pScenario, and never again
private function _once pScenario
   if sScenario is not pScenario or sDone[pScenario] is true then
      return false
   end if
   put true into sDone[pScenario]
   return true
end _once

on startUp
   -- $0 is the engine in a standalone engine, and this stack's file in the
   -- development one
   local tIndex
   repeat with tIndex = 0 to $#
      if value("$" & tIndex) ends with "_lifecycle.livecodescript" then
         put value("$" & (tIndex + 1)) into sScenario
         put value("$" & (tIndex + 2)) into sArgument
         exit repeat
      end if
   end repeat

   _say "startUp"
   if _once("quit in startUp") then quit 7
   if _once("error in startUp") then get 1 / 0
   if _once("quit after an error in startUp") then
      try
         get 1 / 0
      end try
      quit 5
   end if
   if _once("quit with events waiting") then
      repeat 3 times
         create invisible stack "Gone"
         set the title of stack "Gone" to "One"
         set the title of stack "Gone" to "Two"
         -- (which looks for events, and leaves them)
         get the mouse
         delete stack "Gone"
      end repeat
      get the mouse
      quit 7
   end if
   if _once("quit with a menu") then
      create invisible stack "Menu"
      set the defaultStack to "Menu"
      create button "Menu"
      set the style of button "Menu" to "menu"
      set the menuMode of button "Menu" to "pulldown"
      set the text of button "Menu" to "One/O" & return & "Two/T"
      go invisible stack "Menu"
      quit 7
   end if
   if _once("exit to top in startUp") then
      send "_later" to me in 50 milliseconds
      exit to top
   end if
   if _once("other stacks") then
      _createStack "one"
      _createStack "two"
      set the defaultStack to me
   end if
   if _once("the default stack") then
      _createStack "one"
      set the defaultStack to me
   end if
   _say "/startUp"
end startUp

-- Another stack that is open, which writes the messages it gets as it ends,
-- its name in front, and passes shutDownRequest
private command _createStack pName
   local tScript, tMessage
   repeat for each item tMessage in "closeStackRequest,closeCard,closeStack,shutDownRequest,shutDown"
      put "on" && tMessage & return & \
            "write" && quote & pName && tMessage & quote && "& return to stdout" & return \
            after tScript
      if tMessage is "shutDownRequest" then
         put "pass" && tMessage & return after tScript
      end if
      put "end" && tMessage & return after tScript
   end repeat
   lock messages
   create invisible stack pName
   set the script of stack pName to tScript
   unlock messages
end _createStack

on preOpenStack
   _say "preOpenStack"
   if _once("quit in preOpenStack") then quit 6
   _say "/preOpenStack"
end preOpenStack

on preOpenCard
   _say "preOpenCard"
   _say "/preOpenCard"
end preOpenCard

on openStack
   _say "openStack"
   if _once("quit in openStack") then quit 7
   if _once("error in openStack") then
      send "_later" to me in 50 milliseconds
      get 1 / 0
   end if
   _say "/openStack"
end openStack

on openCard
   _say "openCard"
   if _once("quit in openCard") then quit 7
   if sScenario begins with "close" then
      send "_close" to me in 50 milliseconds
   else
      send "_later" to me in 50 milliseconds
   end if
   _say "/openCard"
end openCard

on _close
   _say "_close"
   if _once("close with a message pending") then
      send "_afterwards" to me in 100 milliseconds
   end if
   close this stack
   _say "/_close"
end _close

on _afterwards
   _say "_afterwards"
   _say "/_afterwards"
end _afterwards

on _later
   _say "_later"
   -- The time of this one has come before the engine is asked to quit
   send "_never" to me in 0 milliseconds
   switch sScenario
      case "the default stack"
         set the defaultStack to "one"
         break
      case "refuse"
         quit 1
         _say "went on"
         break
      case "error in shutDownRequest"
         quit 1
         _say "went on"
         break
      case "quit in try"
         try
            quit 4
            _say "after quit"
         catch tError
            _say "caught" && tError
         finally
            _say "finally"
         end try
         _say "after try"
         break
      case "files left open"
         open file sArgument & "-write" for write
         write "written" & return to file sArgument & "-write"
         put "before" & return into url ("file:" & sArgument & "-append")
         open file sArgument & "-append" for append
         write "written" & return to file sArgument & "-append"
         put "before" & return into url ("file:" & sArgument & "-update")
         open file sArgument & "-update" for update
         read from file sArgument & "-update" until eof
         write "written" & return to file sArgument & "-update"
         break
      case "widget"
         load extension from data url ("binfile:" & sArgument)
         if the result is not empty then _say "not loaded:" && the result
         create widget "Lifecycle" as "com.livecode.lcs_tests.core.lifecycle"
         set the marker of widget "Lifecycle" to sArgument & "-destroyed"
         break
   end switch
   quit 3
   _say "/_later"
end _later

on _never
   _say "_never"
end _never

on closeStackRequest
   _say "closeStackRequest"
   pass closeStackRequest
end closeStackRequest

on closeCard
   _say "closeCard"
   if _once("error in closeCard") then get 1 / 0
   _say "/closeCard"
end closeCard

on closeStack
   _say "closeStack"
   if _once("quit in closeStack") then quit 9
   _say "/closeStack"
end closeStack

on shutDownRequest
   _say "shutDownRequest"
   if _once("refuse") then
      _say "refused"
      exit shutDownRequest
   end if
   if _once("error in shutDownRequest") then get 1 / 0
   pass shutDownRequest
end shutDownRequest

on shutDown
   _say "shutDown"
   if _once("error in shutDown") then get 1 / 0
   if _once("quit in shutDown") then quit 8
   _say "/shutDown"
end shutDown
