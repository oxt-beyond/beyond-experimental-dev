script "_debugger-messages"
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
Run by debugger-messages.livecodescript in an engine of its own, with -ui. It
is a debugger of the simplest kind: it runs a handler of a button, and writes
each message that the engine sends about it to stdout, one a line.

The argument after its file's name is, in words, what the debugger does at such
a message, and last the handler to run:

   none         there is no debugger
   on           it has a breakpoint, but in no line of the script
   break <line> it has a breakpoint in that line
   step         it goes from statement to statement, from the breakpoint in the
                first line of the handler "steps" on
   over         it stays in the handler that it stepped into first
   leaves       it lets the script go at its end too: a script that is stepped
                through stands still there as well
   abort        it ends the script
   pass         it has nothing to do with an error, and passes traceError on
   read <name>  it reads a variable of the handler that runs
   repair       it gives the variable that is at fault a value, and lets the
                script go on
   repairStep   the same, and it steps on to the next statement
   wait         it lets the script go on after a while, not at once
   gone         it deletes the stack "Elsewhere" before it lets the script go on
   quit         it quits, and does not let the script go on
   watch        it watches the variable tValue of the handler "steps"
   watched <a>  it watches this ("a" at the start is the button, and "b" the
                one with its behavior; a bar is where a line ends), and has no
                breakpoint
   contexts     it writes who has called whom
   behavior     (the handler is in the behavior of the button)
   applied      (the script is set as the Script Editor's "Apply" does, and has a
                variable that is new in it)
   opens        (there is a stack "Opened", which writes when it opens and, if
                it is a modal one, closes itself)

The next argument, if there is one, is what the handler "body" does, with a bar
where a line ends. There can be several of them, with a semicolon between them:
then each is run in its turn, after a line with "= " and its number.
*/

-- A debugger that is told more than this is told for ever
constant kTooMany = 40

local sWords, sBodies, sBody, sButton, sScripted, sStandsStill, sMessages

private command _say pWhat
   write pWhat & return to stdout
end _say

private function _does pWhat
   return pWhat is among the words of sWords
end _does

on startUp
   -- $0 is the engine in a standalone engine, and this stack's file in the
   -- development one
   local tIndex
   repeat with tIndex = 0 to $#
      if value("$" & tIndex) ends with "_debugger-messages.livecodescript" then
         put value("$" & (tIndex + 1)) into sWords
         put value("$" & (tIndex + 2)) into sBodies
         exit repeat
      end if
   end repeat

   lock messages
   create invisible stack "Debugged"
   set the defaultStack to "Debugged"
   create button "a"
   unlock messages
   put the long id of button "a" into sButton
   put sButton into sScripted
   if _does("behavior") then
      lock messages
      create button "b"
      unlock messages
      put the long id of button "b" into sScripted
      set the behavior of sButton to sScripted
   end if
   if _does("opens") then
      _createOpened "Opened"
      -- (what "answer file" opens when it is not the system's)
      _createOpened "File Selector"
   end if
   set the script of stack "Debugged" to _ScriptOfTheStack()
   if the result is not empty then _say "the stack's script:" && the result
   _next
end startUp

private command _createOpened pName
   lock messages
   create invisible stack pName
   set the script of stack pName to \
         "on openStack" & return & \
         "write the short name of me & " & quote & " opened" & quote & " & return to stdout" & return & \
         "if the mode of me is 5 then close me" & return & \
         "end openStack"
   close stack pName
   set the defaultStack to "Debugged"
   unlock messages
end _createOpened

-- Runs the handler, for the next body if there is one
private command _next
   add 1 to sBody
   put 0 into sMessages
   set the itemDelimiter to ";"
   if _does("applied") then
      set the script of sScripted to "local sBefore" & return & \
            "on uses" & return & "put 1 into sBefore" & return & "end uses"
      dispatch "uses" to sButton
      set the preserveVariables to true
   end if
   set the script of sScripted to _ScriptOfTheButton(item sBody of sBodies)
   if the result is not empty then _say "the button's script:" && the result
   set the preserveVariables to false
   if the number of items of sBodies > 1 then _say "=" && sBody

   if _does("on") then set the breakpoints to sButton & ",5000"
   if _does("break") then
      set the breakpoints to sScripted & comma & word 2 of sWords & ",info"
   end if
   if _does("step") then
      set the breakpoints to sButton & ",5000"
      set the traceStack to "Debugged"
   end if
   if _does("watch") then
      set the breakpoints to sButton & ",5000"
      set the watchedVariables to sButton & ",steps,tValue,"
   end if
   if _does("watched") then
      local tWatched, tEach, tLines
      put word (wordOffset("watched", sWords) + 1) of sWords into tWatched
      replace "|" with return in tWatched
      repeat for each line tEach in tWatched
         if char 1 of tEach is "a" then
            put sButton into char 1 of tEach
         else if char 1 of tEach is "b" then
            put sScripted into char 1 of tEach
         end if
         put tEach & return after tLines
      end repeat
      delete the last char of tLines
      set the watchedVariables to tLines
   end if
   send the last word of sWords to sButton in 0 seconds
   send "_done" to me in 20 milliseconds
end _next

private function _ScriptOfTheStack
   local tMessage, tScript
   repeat for each item tMessage in "trace,traceBreak,traceError,traceDone,updateVariable,errorDialog"
      put "on" && tMessage && "p1, p2, p3, p4" & return & \
            "dispatch" && quote & "Told" & quote && "to stack" && quote & \
            "_debugger-messages" & quote && "with" && quote & tMessage & quote & \
            ", p1, p2, p3, p4" & return after tScript
      if tMessage is "traceError" and _does("pass") then
         put "pass traceError" & return after tScript
      end if
      put "end" && tMessage & return after tScript
   end repeat
   return tScript
end _ScriptOfTheStack

-- (debugger-messages.livecodescript names these lines by their number)
private function _ScriptOfTheButton pBody
   local tScript
   put "local sNumber|" & \
         "on fails|" & \
         "   get divided(1)|" & \
         "   write 'fails goes on|' to stdout|" & \
         "end fails|" & \
         "function divided pNumber|" & \
         "   return pNumber / (sNumber + 0)|" & \
         "end divided|" & \
         "on catches|" & \
         "   try|" & \
         "      get divided(1)|" & \
         "   catch tError|" & \
         "      write 'caught|' to stdout|" & \
         "   end try|" & \
         "end catches|" & \
         "on failsInCatch|" & \
         "   try|" & \
         "      get divided(1)|" & \
         "   catch tError|" & \
         "      get 2 / (sNumber + 0)|" & \
         "   end try|" & \
         "end failsInCatch|" & \
         "on failsHere|" & \
         "   get 2 / (sNumber + 0)|" & \
         "   write 'failsHere goes on|' to stdout|" & \
         "end failsHere|" & \
         "on steps|" & \
         "   local tValue|" & \
         "   put 1 into tValue|" & \
         "   put more(tValue) into tValue|" & \
         "   write 'steps goes on|' to stdout|" & \
         "end steps|" & \
         "function more pNumber|" & \
         "   return pNumber + 1|" & \
         "end more|" & \
         "function counted|" & \
         "   write 'counted|' to stdout|" & \
         "   return 0|" & \
         "end counted|" & \
         "function leaves|" & \
         "   exit to top|" & \
         "end leaves|" & \
         "on body|" & \
         pBody & "|" & \
         "end body|" & \
         "on addsToGlobal|" & \
         "   global gValue|" & \
         "   add 1 to gValue|" & \
         "end addsToGlobal|" into tScript
   replace "counted|' to" with "counted' & return to" in tScript
   replace "goes on|" with "goes on' & return & '" in tScript
   replace "caught|" with "caught' & return & '" in tScript
   replace "|" with return in tScript
   replace "'" with quote in tScript
   return tScript
end _ScriptOfTheButton

on Told pMessage, p1, p2, p3, p4
   add 1 to sMessages
   if sMessages is kTooMany then
      _say "and so on"
      _end
   end if
   if pMessage is "errorDialog" or (pMessage is "traceError" and p4 is not empty) then
      -- The numbers of the error's lines are enough
      local tError, tLine, tNumbers
      if pMessage is "errorDialog" then put p1 into tError
      else put p4 into tError
      repeat for each line tLine in tError
         put space & item 1 of tLine after tNumbers
      end repeat
      if pMessage is "errorDialog" then
         _say pMessage & ":" & tNumbers
      else
         _say pMessage && p1 && p2 && p3 & ":" & tNumbers
      end if
   else if pMessage is "traceError" then
      _say pMessage && p1 && p2 && p3 & ":"
   else
      _say word 1 to -1 of (pMessage && p1 && p2 && p3 && p4)
   end if

   if pMessage is "traceDone" and _does("leaves") then set the traceReturn to true
   if pMessage is among the words of "trace traceBreak traceError updateVariable" then
      if _does("contexts") then _sayContexts
      if _does("read") then _sayVariable word (wordOffset("read", sWords) + 1) of sWords
      if _does("over") then
         -- The two last are this handler and the one that called it
         set the traceUntil to the number of lines of the executionContexts - 3
      end if
      if pMessage is "traceError" and (_does("repair") or _does("repairStep")) then
         set the debugContext to the number of lines of the executionContexts - 2
         debugDo "put 1 into sNumber"
         set the debugContext to empty
         if _does("repairStep") then
            set the traceStack to "Debugged"
         end if
      else if _does("repairStep") then
         set the traceStack to empty
      end if
      if _does("abort") then set the traceAbort to true
      if _does("gone") and there is a stack "Elsewhere" then
         delete stack "Elsewhere"
      end if
      if _does("quit") and not _does("wait") then
         quit
      else if _does("wait") then
         put true into sStandsStill
         send "_goOn" to me in 100 milliseconds
      else
         set the traceReturn to true
      end if
   end if
end Told

-- The handlers that run, the outermost first, without this debugger's
private command _sayContexts
   local tLine, tContexts
   repeat for each line tLine in line 1 to -4 of the executionContexts
      replace sButton with "a" in tLine
      put space & tLine after tContexts
   end repeat
   _say "contexts:" & tContexts
end _sayContexts

private command _sayVariable pName
   -- The last two are Told and this handler
   set the debugContext to the number of lines of the executionContexts - 3
   debugDo "return" && pName
   local tValue
   put the result into tValue
   set the debugContext to empty
   _say pName && "is" && tValue
end _sayVariable

on _goOn
   _say "after a while"
   if _does("quit") then
      quit
      exit _goOn
   end if
   put false into sStandsStill
   set the traceReturn to true
end _goOn

-- The script is over, but traceDone and errorDialog are still to come. (What
-- comes after "= the end" is of no interest)
on _done
   if sStandsStill is true then
      send "_done" to me in 50 milliseconds
   else
      send "_end" to me in 50 milliseconds
   end if
end _done

on _end
   set the breakpoints to empty
   set the watchedVariables to empty
   set the traceStack to empty
   set the itemDelimiter to ";"
   if sBody < the number of items of sBodies and sMessages < kTooMany then
      _next
   else
      _say "= the end"
      quit
   end if
end _end
