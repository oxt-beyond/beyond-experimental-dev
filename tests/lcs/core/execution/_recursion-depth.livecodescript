script "CoreExecution_RecursionDepth"
/*
Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT
ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

/*
The cases of recursion-depth.livecodescript: 28 ways in which handlers
call each other without end. Started as a stack of its own, it runs each
until the engine stops it at the recursionLimit, and writes a line for
each to the standard output: the case, how deep it was then, and the
number of the error. Then the first case again, with the recursionLimit
at half and at twice what it is unless a script sets it.

It keeps to what LiveCode 9.6.3 reads, so that its numbers can be had
from the same file:

   standalone-community -ui _recursion-depth.livecodescript
*/

local sDepth

constant kCases = "command,function,private function,in blocks,in an expression,ref parameters,array elements,send,dispatch,dispatch function,call,library,getProp,setProp,do,value,merge,custom sort,filter where,behavior,try and catch,chunks,each,with,folder walk,if,repeat while,go card"

on startup
   local tLimit, tCase
   create stack "oxt_recursion_depth"
   set the defaultStack to "oxt_recursion_depth"
   create button "calls"
   set the script of button "calls" of stack "oxt_recursion_depth" to callsScript()
   create button "behavior"
   set the script of button "behavior" of stack "oxt_recursion_depth" to behaviorScript()
   create button "behaves"
   set the behavior of button "behaves" of stack "oxt_recursion_depth" to \
         the long id of button "behavior" of stack "oxt_recursion_depth"
   create stack "oxt_recursion_cards"
   set the defaultStack to "oxt_recursion_cards"
   create card
   go stack "oxt_recursion_cards"
   set the script of stack "oxt_recursion_cards" to cardsScript()
   create stack "oxt_recursion_library"
   set the script of stack "oxt_recursion_library" to libraryScript()
   start using stack "oxt_recursion_library"

   repeat for each item tCase in kCases
      write tCase & tab & depthOf(tCase) & return to stdout
   end repeat
   put the recursionLimit into tLimit
   write "recursionLimit" & tab & tLimit & tab & return to stdout
   set the recursionLimit to tLimit div 2
   write "command, half" & tab & depthOf("command") & return to stdout
   set the recursionLimit to tLimit * 2
   write "command, twice" & tab & depthOf("command") & return to stdout
   set the recursionLimit to tLimit
   write "command, again" & tab & depthOf("command") & return to stdout
   quit 0
end startup

-- How deep a case goes, and the number of the error that stops it
private function depthOf pCase
   local tError
   put 0 into sDepth
   try
      runCase pCase
      put "none" into tError
   catch tError
      put item 1 of line 1 of tError into tError
   end try
   return sDepth & tab & tError
end depthOf

private command runCase pCase
   local tOne, tTwo
   switch pCase
      case "command"
         byCommand 1, "a", "b"
         break
      case "function"
         get byFunction(1)
         break
      case "private function"
         get byPrivate(1)
         break
      case "in blocks"
         inBlocks 1
         break
      case "in an expression"
         get inExpression(1)
         break
      case "ref parameters"
         byReference tOne, tTwo
         break
      case "array elements"
         put 1 into tOne["a"]["b"]
         byElement tOne["a"]
         break
      case "send"
         send "sent" to button "calls" of stack "oxt_recursion_depth"
         break
      case "dispatch"
         dispatch "dispatched" to button "calls" of stack "oxt_recursion_depth"
         break
      case "dispatch function"
         dispatch function "dispatchedFunction" to button "calls" of stack "oxt_recursion_depth"
         break
      case "call"
         call "called" of button "calls" of stack "oxt_recursion_depth"
         break
      case "library"
         inLibrary
         break
      case "getProp"
         get the oneProp of button "calls" of stack "oxt_recursion_depth"
         break
      case "setProp"
         set the oneProp of button "calls" of stack "oxt_recursion_depth" to 1
         break
      case "do"
         byDo
         break
      case "value"
         get byValue(1)
         break
      case "merge"
         get byMerge(1)
         break
      case "custom sort"
         get bySort(1)
         break
      case "filter where"
         byFilter 1
         break
      case "behavior"
         dispatch "behaves" to button "behaves" of stack "oxt_recursion_depth"
         break
      case "try and catch"
         byCatch
         break
      case "chunks"
         get byChunk("a,b,c")
         break
      case "each"
         byEach "a,b,c"
         break
      case "with"
         byWith 3
         break
      case "folder walk"
         get byWalk("/top", "one" & return & "two")
         break
      case "if"
         get byIf(1)
         break
      case "repeat while"
         get byRepeatWhile(1)
         break
      case "go card"
         go next card of stack "oxt_recursion_cards"
         break
   end switch
end runCase

-- Counts a level: for the handlers of the objects below, which have no way
-- to this script's locals
on counted
   add 1 to sDepth
end counted

private function countsLevel
   return "dispatch" && quote & "counted" & quote && "to stack" && \
         quote & "CoreExecution_RecursionDepth" & quote & return
end countsLevel

private function callsScript
   local tScript
   put "on sent" & return & countsLevel() & \
         "send" && quote & "sent" & quote && "to me" & return & \
         "end sent" & return after tScript
   put "on dispatched" & return & countsLevel() & \
         "dispatch" && quote & "dispatched" & quote && "to me" & return & \
         "end dispatched" & return after tScript
   put "function dispatchedFunction" & return & countsLevel() & \
         "dispatch function" && quote & "dispatchedFunction" & quote && "to me" & return & \
         "end dispatchedFunction" & return after tScript
   put "on called" & return & countsLevel() & \
         "call" && quote & "called" & quote && "of me" & return & \
         "end called" & return after tScript
   -- (a getProp or setProp handler is not called for its own property
   -- while it runs, so two take turns)
   put "getProp oneProp" & return & countsLevel() & \
         "return the otherProp of me" & return & "end oneProp" & return & \
         "getProp otherProp" & return & countsLevel() & \
         "return the oneProp of me" & return & "end otherProp" & return after tScript
   put "setProp oneProp pValue" & return & countsLevel() & \
         "set the otherProp of me to pValue" & return & "end oneProp" & return & \
         "setProp otherProp pValue" & return & countsLevel() & \
         "set the oneProp of me to pValue" & return & "end otherProp" & return after tScript
   return tScript
end callsScript

-- A message that the engine sends for what its handler does
private function cardsScript
   return "on openCard" & return & countsLevel() & "go next card" & return & "end openCard"
end cardsScript

private function behaviorScript
   return "on behaves" & return & countsLevel() & "behaves" & return & "end behaves"
end behaviorScript

private function libraryScript
   return "on inLibrary" & return & countsLevel() & "inLibrary" & return & "end inLibrary"
end libraryScript

command byCommand pDepth, pOne, pTwo
   local tOne, tTwo
   add 1 to sDepth
   put pOne & pTwo into tOne
   byCommand pDepth + 1, char 1 of tOne, char 2 of tOne
end byCommand

function byFunction pDepth
   add 1 to sDepth
   return byFunction(pDepth + 1)
end byFunction

private function byPrivate pDepth
   add 1 to sDepth
   return byPrivate(pDepth + 1)
end byPrivate

command inBlocks pDepth
   local i
   repeat with i = 1 to 2
      if pDepth > 0 then
         switch pDepth
            case 0
               break
            default
               repeat while pDepth > 0
                  add 1 to sDepth
                  inBlocks pDepth + 1
               end repeat
         end switch
      end if
   end repeat
end inBlocks

function inExpression pDepth
   add 1 to sDepth
   return (1 + (2 * (3 + (4 & inExpression(pDepth + 1)))))
end inExpression

command byReference @rOne, @rTwo
   add 1 to sDepth
   byReference rTwo, rOne
end byReference

command byElement @xArray
   add 1 to sDepth
   put 1 into xArray["b"]["c"]["d"]
   byElement xArray["b"]
end byElement

command byDo
   add 1 to sDepth
   do "byDo"
end byDo

function byValue pDepth
   add 1 to sDepth
   return value("byValue(" & pDepth + 1 & ")")
end byValue

function byMerge pDepth
   add 1 to sDepth
   return merge("a [[ byMerge(" & pDepth + 1 & ") ]] b")
end byMerge

function bySort pDepth
   local tList
   add 1 to sDepth
   put "a" & return & "b" into tList
   sort lines of tList by bySort(pDepth + 1)
   return tList
end bySort

command byFilter pDepth
   local tList
   add 1 to sDepth
   put "a" into tList
   filter lines of tList where filtered(each, pDepth)
end byFilter

function filtered pLine, pDepth
   byFilter pDepth + 1
   return true
end filtered

command byCatch
   local tError
   try
      add 1 to sDepth
      throw "x"
   catch tError
      byCatch
   finally
      put empty into tError
   end try
end byCatch

function byChunk pText
   add 1 to sDepth
   return char 1 to -1 of word 1 to -1 of item 1 to -1 of \
         line 1 to -1 of byChunk(char 1 to -1 of pText)
end byChunk

command byEach pText
   local tItem
   repeat for each item tItem in pText
      add 1 to sDepth
      byEach pText
   end repeat
end byEach

command byWith pCount
   local i
   repeat with i = pCount down to 1
      add 1 to sDepth
      byWith pCount
   end repeat
end byWith

-- As a script that lists a folder and the folders in it
function byWalk pFolder, pNames
   local tName, tFound
   add 1 to sDepth
   repeat for each line tName in pNames
      if tName is not empty then
         put pFolder & slash & tName & return & \
               byWalk(pFolder & slash & tName, pNames) after tFound
      end if
   end repeat
   return tFound
end byWalk

function byIf pDepth
   add 1 to sDepth
   if byIf(pDepth + 1) then
      return true
   end if
   return false
end byIf

function byRepeatWhile pDepth
   add 1 to sDepth
   repeat while byRepeatWhile(pDepth + 1)
      add 1 to pDepth
   end repeat
   return false
end byRepeatWhile
