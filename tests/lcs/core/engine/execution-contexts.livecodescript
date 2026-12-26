script "CoreEngineExecutionContexts"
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

-- Which handlers wait for one that they have called: the executionContexts,
-- "do ... in caller", and the debugContext with debugDo.

local sNames

-- Two stacks. Button "caller" of the first one has the handler "doIt", which does
-- pWhat in its third line. What it does there leads to a handler that puts the
-- executionContexts into gContexts, wherever that is
private command _MakeStacks pWhat, pMore
   local tSay, tStack
   _DeleteStacks
   repeat for each item tStack in "ContextsMain,ContextsOther,ContextsBehavior,ContextsLibrary,ContextsFront"
      create invisible stack tStack
      set the script of stack tStack to _Script(tStack)
      put char 9 to -1 of tStack into sNames[the long id of stack tStack]
   end repeat
   set the defaultStack to "ContextsMain"
   create button "caller"
   put "caller" into sNames[the long id of button "caller"]
   set the script of button "caller" to \
         _Lines("on doIt", "local tMine", pWhat, "return tMine", "end doIt", pMore)

   set the defaultStack to "ContextsOther"
   create button "called"
   put "called" into sNames[the long id of button "called"]
   set the script of button "called" to _Script("called")
   create button "child"
   put "child" into sNames[the long id of button "child"]
   set the behavior of button "child" to the long id of stack "ContextsBehavior"
   set the defaultStack to "ContextsMain"
end _MakeStacks

private function _Script pName
   switch pName
      case "called"
         return _Lines("on tell", "global gContexts", "put the executionContexts into gContexts", "end tell") & return \
               & _Lines("function told", "tell", "return 1", "end told") & return \
               & _Lines("getProp uTold", "return the executionContexts", "end uTold") & return \
               & _Lines("setProp uTold pValue", "global gContexts", "put the executionContexts into gContexts", "end uTold")
      case "ContextsMain"
         return _Script("called")
      case "ContextsBehavior"
         return _Lines("on tellBehavior", "global gContexts", "put the executionContexts into gContexts", "end tellBehavior")
      case "ContextsLibrary"
         return _Lines("on tellLibrary", "global gContexts", "put the executionContexts into gContexts", "end tellLibrary")
      case "ContextsFront"
         return _Lines("on tellFront", "global gContexts", "put the executionContexts into gContexts", "end tellFront")
   end switch
   return empty
end _Script

private function _Lines
   local tLines
   repeat with i = 1 to the paramCount
      put param(i) & return after tLines
   end repeat
   replace "'" with quote in tLines
   return char 1 to -2 of tLines
end _Lines

private command _DeleteStacks
   local tStack
   if there is a stack "ContextsFront" then remove the script of stack "ContextsFront" from front
   if there is a stack "ContextsLibrary" then stop using stack "ContextsLibrary"
   repeat for each item tStack in "ContextsMain,ContextsOther,ContextsBehavior,ContextsLibrary,ContextsFront"
      if there is a stack tStack then delete stack tStack
   end repeat
   put empty into sNames
end _DeleteStacks

-- What stands in the executionContexts after this test's own handlers, with a
-- short name for each object
private function _Known pContexts
   local tId, tIds, tLine, tKnown, tIsOurs
   -- (A button's long id has that of its stack in it, so the buttons go first)
   put the keys of sNames into tIds
   sort lines of tIds descending by the length of each
   repeat for each line tLine in pContexts
      put false into tIsOurs
      repeat for each line tId in tIds
         if tLine contains tId then
            replace tId with sNames[tId] in tLine
            put true into tIsOurs
         end if
      end repeat
      if tIsOurs then put tLine & "/" after tKnown
   end repeat
   return char 1 to -2 of tKnown
end _Known

private command _AssertContexts pDescription, pWhat, pExpected, pMore
   global gContexts
   put empty into gContexts
   _MakeStacks pWhat, pMore
   insert the script of stack "ContextsFront" into front
   start using stack "ContextsLibrary"
   dispatch "doIt" to button "caller" of stack "ContextsMain"
   TestAssertIs pDescription, _Known(gContexts), pExpected
   _DeleteStacks
end _AssertContexts

on TestWhoHasCalledWhom
   _AssertContexts "a command", "tell", "caller,doIt,3/Main,tell,3"
   _AssertContexts "a function", "get told()", "caller,doIt,3/Main,told,6/Main,tell,3"
   _AssertContexts "a private handler", "_tell", "caller,doIt,3/caller,_tell,8", \
         _Lines("private command _tell", "global gContexts", "put the executionContexts into gContexts", "end _tell")
   _AssertContexts "dispatch", "dispatch 'tell' to button 'called' of stack 'ContextsOther'", \
         "caller,doIt,3/called,tell,3"
   _AssertContexts "dispatch function", "dispatch function 'told' to button 'called' of stack 'ContextsOther'", \
         "caller,doIt,3/called,told,6/called,tell,3"
   _AssertContexts "send", "send 'tell' to button 'called' of stack 'ContextsOther'", \
         "caller,doIt,3/called,tell,3"
   _AssertContexts "call", "call 'tell' of button 'called' of stack 'ContextsOther'", \
         "caller,doIt,3/called,tell,3"
   _AssertContexts "a getProp handler", "global gContexts; put the uTold of button 'called' of stack 'ContextsOther' into gContexts", \
         "caller,doIt,3/called,uTold,10"
   _AssertContexts "a setProp handler", "set the uTold of button 'called' of stack 'ContextsOther' to 1", \
         "caller,doIt,3/called,uTold,14"
end TestWhoHasCalledWhom

on TestWhoHasCalledWhomElsewhere
   _AssertContexts "a handler of a behavior: the object that has it, and where the script is", \
         "dispatch 'tellBehavior' to button 'child' of stack 'ContextsOther'", \
         "caller,doIt,3/child,tellBehavior,3,Behavior"
   _AssertContexts "a stack in use", "tellLibrary", "caller,doIt,3/Library,tellLibrary,3"
   _AssertContexts "a front script", "tellFront", "caller,doIt,3/Front,tellFront,3"
   _AssertContexts "in a loop, in an if and in a try", "try; repeat 1; if true then; tell; end if; end repeat; end try", \
         "caller,doIt,3/Main,tell,3"
end TestWhoHasCalledWhomElsewhere

-- A text that is run or evaluated has the name of the handler that does it
on TestWhoHasCalledWhomInAText
   _AssertContexts "do", "do 'tell'", "caller,doIt,3/caller,doIt,2/Main,tell,3"
   _AssertContexts "value", "get value('told()')", "caller,doIt,0/Main,told,6/Main,tell,3"
   _AssertContexts "value for another object", \
         "get value('told()', button 'called' of stack 'ContextsOther')", \
         "called,eval,2/called,told,6/called,tell,3"
end TestWhoHasCalledWhomInAText

-- What is called deeper runs all the same, but the list ends there
on TestTheListEndsAtAHundred
   global gContexts
   local tDeep
   put empty into gContexts
   put _Deep(150) into tDeep
   TestAssertIs "each of 150 calls has run", item 1 of tDeep, 150
   TestAssertIs "a hundred of them are listed", item 2 of tDeep, 100
   TestAssert "and none stays in the list", the number of lines of the executionContexts < 50
end TestTheListEndsAtAHundred

private function _Deep pCount
   if pCount is 0 then return "0," & the number of lines of the executionContexts
   local tBelow
   put _Deep(pCount - 1) into tBelow
   add 1 to item 1 of tBelow
   return tBelow
end _Deep

-- A handler that ends with an error, or that ends everything, leaves the list too
on TestWhoLeavesTheListWithAnError
   local tBefore
   put the number of lines of the executionContexts into tBefore
   try
      dispatch "_throwDeep" to me with 5
   catch tError
   end try
   TestAssertIs "an error that is caught", the number of lines of the executionContexts, tBefore

   send "_exitDeep" to me in 0 milliseconds
   wait 1 millisecond with messages
   TestAssertIs "exit to top", the number of lines of the executionContexts, tBefore
end TestWhoLeavesTheListWithAnError

on _throwDeep pCount
   if pCount is 0 then throw "deep"
   _throwDeep pCount - 1
end _throwDeep

on _exitDeep pCount
   if pCount is 5 then exit to top
   _exitDeep pCount + 1
end _exitDeep

on TestDoInCaller
   global gContexts
   _MakeStacks "put 1 into tMine; _change", \
         _Lines("on _change", "local tMine", "put 7 into tMine", \
         "do 'put 2 after tMine' in caller", "put tMine into gContexts", "end _change")
   dispatch "doIt" to button "caller" of stack "ContextsMain"
   TestAssertIs "it runs in the handler that has called", the result, 12
   _DeleteStacks
end TestDoInCaller

----------

-- "look" has been called by "doIt": it lets the debugger look at that one
private command _MakeDebugged pLook
   _MakeStacks "put 3 into tMine; look", _Lines("on look", "global gContexts", pLook, "end look")
end _MakeDebugged

private function _Go
   global gContexts
   put empty into gContexts
   dispatch "doIt" to button "caller" of stack "ContextsMain"
   return the result
end _Go

on TestDebugContextByNumber
   global gContexts
   local tResult
   _MakeDebugged "set the debugContext to the number of lines of the executionContexts - 1;" \
         && "put the debugContext into line 1 of gContexts;" \
         && "debugDo 'put 5 after tMine; return tMine';" \
         && "put the result into line 2 of gContexts;" \
         && "set the debugContext to empty;" \
         && "put the debugContext & '.' into line 3 of gContexts"
   put _Go() into tResult
   TestAssertIs "it is the handler that has called", _Known(line 1 of gContexts), "caller,doIt,3"
   TestAssertIs "debugDo has its variables", line 2 of gContexts, 35
   TestAssertIs "and they are the real ones", tResult, 35
   TestAssertIs "none after empty", line 3 of gContexts, "."
   _DeleteStacks
end TestDebugContextByNumber

on TestDebugContextByObjectAndLine
   global gContexts
   local tResult
   _MakeDebugged "set the debugContext to the long id of me & ',3';" \
         && "put the debugContext into line 1 of gContexts;" \
         && "debugDo 'put 6 after tMine';" \
         && "set the debugContext to the long id of me & ',999';" \
         && "put the debugContext into line 2 of gContexts;" \
         && "set the debugContext to empty"
   put _Go() into tResult
   TestAssertIs "it is the handler that waits there", _Known(line 1 of gContexts), "caller,doIt,3"
   TestAssertIs "and debugDo has its variables", tResult, 36
   TestAssertIs "a line in which none waits changes nothing", _Known(line 2 of gContexts), "caller,doIt,3"
   _DeleteStacks

   put empty into tResult
   try
      set the debugContext to "stack 'there is no such stack',1"
   catch tResult
   end try
   TestAssert "an object that is not there is an error", tResult is not empty
end TestDebugContextByObjectAndLine

on TestDebugContextOfNobody
   local tNumber
   repeat for each item tNumber in "0,-1,-100000,2147483647,1000,nobody"
      set the debugContext to tNumber
      TestAssertIs "none is looked at after" && tNumber, the debugContext, empty
      debugDo "put 1 into tNumber"
   end repeat
   set the debugContext to empty
end TestDebugContextOfNobody

-- The handler has ended meanwhile, and what it had is no longer there
on TestDebugContextHasEnded
   global gContexts
   _MakeDebugged "set the debugContext to the number of lines of the executionContexts - 1;" \
         && "put the debugContext into line 1 of gContexts"
   get _Go()
   TestAssertIs "it is the handler that waits", _Known(line 1 of gContexts), "caller,doIt,3"
   TestAssertIs "none is looked at when that has ended", the debugContext, empty
   local tMine
   put 1 into tMine
   debugDo "put 2 into tMine"
   TestAssertIs "debugDo is then in this one", tMine, 2
   set the debugContext to empty
   _DeleteStacks
end TestDebugContextHasEnded
