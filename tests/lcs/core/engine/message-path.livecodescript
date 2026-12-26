script "CoreEngineMessagePath"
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
The way of a message: the front scripts, the object that it is sent to and the
objects that this one is in, the stacks in use, the back scripts. And what is
left of the way when one of these scripts fails, ends it, leaves it or does not
compile.

Each of them has a handler for "walk" which says that it has been here, does
what it is told to do, and passes the message on. An errorDialog goes such a way
as well. (What the text of an error says is in core/execution/errors, and what
an engine sends when it starts and ends in core/engine/messages.)
*/

constant kWay = "Front2 Front1 Button Group Card Background Path PathMain Library2 Library1 Back2 Back1"

local sSeen, sTold

on TestSetup
   create invisible stack "PathMain"
   create invisible stack "Path"
   set the mainStack of stack "Path" to "PathMain"
   create invisible stack "Library1"
   create invisible stack "Library2"
   create invisible stack "Scripts"
   local tName
   repeat for each item tName in "Path,PathMain,Library1,Library2"
      _SetScript the long id of stack tName
   end repeat

   set the defaultStack to "Scripts"
   repeat for each item tName in "Front1,Front2,Back1,Back2"
      create button tName
      _SetScript the long id of button tName
   end repeat

   set the defaultStack to "Path"
   set the name of card 1 to "Card"
   create button "Button"
   group button "Button"
   set the name of it to "Group"
   create group "Background"
   set the backgroundBehavior of group "Background" to true
   repeat for each item tName in "button,group,card"
      _SetScript the long id of (tName && quote & tName & quote)
   end repeat
   _SetScript the long id of group "Background"
end TestSetup

private command _PutOnTheWay
   insert the script of button "Front1" of stack "Scripts" into front
   insert the script of button "Front2" of stack "Scripts" into front
   insert the script of button "Back1" of stack "Scripts" into back
   insert the script of button "Back2" of stack "Scripts" into back
   start using stack "Library1"
   start using stack "Library2"
end _PutOnTheWay

on TestTeardown
   local tName
   repeat for each item tName in "Scripts,Library1,Library2,Path,PathMain"
      if there is a stack tName then delete stack tName
   end repeat
end TestTeardown

-- pMore is more of a script, with a bar where a line ends and ' for a quotation
-- mark
private command _SetScript pObject, pMore
   local tScript
   put "on walk pWhere, pHow" & return & \
         "   dispatch 'Seen' to ME with 'NAME'" & return & \
         "   if pWhere is 'NAME' then" & return & \
         "      if pHow is 'fail' then get 1 / 0" & return & \
         "      if pHow is 'exit' then exit walk" & return & \
         "      if pHow is 'exit to top' then exit to top" & return & \
         "      if pHow is not empty then do pHow" & return & \
         "   end if" & return & \
         "   pass walk" & return & \
         "end walk" & return & \
         "function walked" & return & \
         "   dispatch 'Seen' to ME with 'NAME'" & return & \
         "   pass walked" & return & \
         "end walked" & return & \
         "on errorDialog pError" & return & \
         "   dispatch 'Failed' to ME with 'NAME', the short name of the target, pError" & return & \
         "   if 'NAME' is not 'Back1' then pass errorDialog" & return & \
         "end errorDialog" & return & pMore into tScript
   replace "|" with return in tScript
   replace "'" with quote in tScript
   set the caseSensitive to true
   replace "NAME" with the short name of pObject in tScript
   replace "ME" with the long id of me in tScript
   set the script of pObject to tScript
   if the result is not empty then throw the result
end _SetScript

private function _Button
   return the long id of button "Button" of group "Group" of card 1 of stack "Path"
end _Button

on Seen pName
   put space & pName after sSeen
end Seen

on Failed pName, pTarget, pError
   if sTold is not true then
      put true into sTold
      put "; error in" && _ObjectsOf(pError) & ", errorDialog to" && pTarget & ":" after sSeen
   end if
   put space & pName after sSeen
end Failed

-- The objects that the text of an error names, the innermost first
private function _ObjectsOf pError
   local tLine, tObjects
   repeat for each line tLine in pError
      if item 1 of tLine is 353 then
         put " from" && the short name of (item 4 to -1 of tLine) after tObjects
      end if
   end repeat
   return word 2 to -1 of tObjects
end _ObjectsOf

-- What has seen the message, and what the errorDialog
private function _Walk pWhere, pHow
   replace "'" with quote in pHow
   send "walk pWhere, pHow" to _Button() in 0 seconds
   return _WhatWasSeen()
end _Walk

private function _WhatWasSeen
   put empty into sSeen
   put false into sTold
   wait 0 seconds with messages
   repeat 100 times
      if "errorDialog" is not in the pendingMessages then exit repeat
      wait 1 millisecond with messages
   end repeat
   return char 2 to -1 of sSeen
end _WhatWasSeen

-- The way as far as this one
private function _WayTo pName
   return word 1 to wordOffset(pName, kWay) of kWay
end _WayTo

on TestTheWay
   _PutOnTheWay

   -- The last inserted is the first, in front and in back; and the stack that
   -- came into use last is the first of those
   TestAssertIs "sent", _Walk(), kWay

   -- And so it is with a command that a script calls, and with a function
   _SetScript _Button(), "on calls|   try|      walk|   catch tError|   end try|end calls"
   send "calls" to _Button() in 0 seconds
   TestAssertIs "a command", _WhatWasSeen(), kWay
   _SetScript _Button(), "on calls|   get walked()|end calls"
   send "calls" to _Button() in 0 seconds
   TestAssertIs "a function", _WhatWasSeen(), kWay

   -- To an object further up
   local tFromTheCard, tHow
   put "Front2 Front1 Card Background Path PathMain Library2 Library1 Back2 Back1" into tFromTheCard
   repeat for each item tHow in "send 'walk' to this card,dispatch 'walk' to this card,dispatch function 'walked' to this card,call 'walk' of this card"
      _SetScript _Button(), "on calls|" & tHow & "|end calls"
      send "calls" to _Button() in 0 seconds
      TestAssertIs tHow, _WhatWasSeen(), tFromTheCard
   end repeat
end TestTheWay

private command _AssertWalk pDescription, pWhere, pHow, pExpected
   TestAssertIs pDescription, _Walk(pWhere, pHow), pExpected
end _AssertWalk

on TestAnErrorEndsTheWay
   _PutOnTheWay

   -- The object whose script failed is told, and those that it is in: not the
   -- object that the message was for. The front scripts are first there too, the
   -- one that failed included
   _AssertWalk "a front script", "Front2", "fail", \
         "Front2; error in Front2, errorDialog to Front2:" && \
         "Front2 Front1 Front2 Library2 Library1 Back2 Back1"
   _AssertWalk "another", "Front1", "fail", \
         "Front2 Front1; error in Front1, errorDialog to Front1:" && \
         "Front2 Front1 Front1 Library2 Library1 Back2 Back1"
   _AssertWalk "the object", "Button", "fail", \
         _WayTo("Button") & "; error in Button, errorDialog to Button:" && kWay
   _AssertWalk "its group", "Group", "fail", \
         _WayTo("Group") & "; error in Group, errorDialog to Group:" && \
         "Front2 Front1 Group Card Background Path PathMain Library2 Library1 Back2 Back1"
   _AssertWalk "its card", "Card", "fail", \
         _WayTo("Card") & "; error in Card, errorDialog to Card:" && \
         "Front2 Front1 Card Background Path PathMain Library2 Library1 Back2 Back1"
   _AssertWalk "the background, which is on the card", "Background", "fail", \
         _WayTo("Background") & "; error in Background, errorDialog to Background:" && \
         "Front2 Front1 Background Card Path PathMain Library2 Library1 Back2 Back1"
   _AssertWalk "the stack", "Path", "fail", \
         _WayTo("Path") & "; error in Path, errorDialog to Path:" && \
         "Front2 Front1 Path PathMain Library2 Library1 Back2 Back1"
   _AssertWalk "its main stack", "PathMain", "fail", \
         _WayTo("PathMain") & "; error in PathMain, errorDialog to PathMain:" && \
         "Front2 Front1 PathMain Library2 Library1 Back2 Back1"

   -- These see it twice, as the object that failed and in their place
   _AssertWalk "a stack in use", "Library2", "fail", \
         _WayTo("Library2") & "; error in Library2, errorDialog to Library2:" && \
         "Front2 Front1 Library2 Library2 Library1 Back2 Back1"
   _AssertWalk "another", "Library1", "fail", \
         _WayTo("Library1") & "; error in Library1, errorDialog to Library1:" && \
         "Front2 Front1 Library1 Library2 Library1 Back2 Back1"
   _AssertWalk "a back script", "Back2", "fail", \
         _WayTo("Back2") & "; error in Back2, errorDialog to Back2:" && \
         "Front2 Front1 Back2 Library2 Library1 Back2 Back1"
   -- (Back1 passes no errorDialog on)
   _AssertWalk "the last one", "Back1", "fail", \
         kWay & "; error in Back1, errorDialog to Back1: Front2 Front1 Back1"

   TestAssertIs "and the next message goes its way again", _Walk(), kWay
end TestAnErrorEndsTheWay

on TestAnErrorInACommand
   _PutOnTheWay

   -- What a script calls fails in another script: the error names both, and
   -- errorDialog goes to the one that failed
   local tName, tWhere
   repeat for each item tName in "Front1,Path,Library1,Back2"
      _SetScript _Button(), "on calls|   walk '" & tName & "', 'fail'|end calls"
      send "calls" to _Button() in 0 seconds
      if tName is "Path" then put "Path PathMain" into tWhere
      else put tName into tWhere
      TestAssertIs "of" && tName, _WhatWasSeen(), \
            _WayTo(tName) & "; error in" && tName && "from Button, errorDialog to" && tName & ":" && \
            "Front2 Front1" && tWhere && "Library2 Library1 Back2 Back1"
   end repeat

   -- A command that nobody has is an error of the script that calls it
   _SetScript _Button(), "on calls|   walk|end calls"
   send "calls" to _Button() in 0 seconds
   TestAssertIs "a command that all have passed on", _WhatWasSeen(), \
         kWay & "; error in Button, errorDialog to Button:" && kWay

   -- Who catches it has it: nobody else is told
   _SetScript _Button(), "on calls|   try|      walk 'Library1', 'fail'|   catch tError|" & \
         "      dispatch 'Seen' to ME with '- caught'|   end try|end calls"
   send "calls" to _Button() in 0 seconds
   TestAssertIs "a try", _WhatWasSeen(), _WayTo("Library1") && "- caught"
end TestAnErrorInACommand

on TestTheEndOfTheWay
   _PutOnTheWay

   local tName
   repeat for each item tName in "Front2,Button,Path,Library2,Back2"
      _AssertWalk tName & ": exit", tName, "exit", _WayTo(tName)
      _AssertWalk tName & ": exit to top", tName, "exit to top", _WayTo(tName)
   end repeat
end TestTheEndOfTheWay

on TestOffTheWay
   _PutOnTheWay

   -- A script that leaves the way while a message is on it. What is still to
   -- come is not asked any more; the one that runs passes the message on
   local tScript, tWithout
   put "remove the script of button 'Front1' of stack 'Scripts' from front" into tScript
   put "Front2 Button Group Card Background Path PathMain Library2 Library1 Back2 Back1" into tWithout
   _AssertWalk "a front script takes the next one away", "Front2", tScript, tWithout
   TestAssertIs "and it stays away", _Walk(), tWithout
   insert the script of button "Front1" of stack "Scripts" into front
   put "Front1 Front2 Button Group Card Background Path PathMain Library2 Library1 Back2 Back1" into tWithout
   TestAssertIs "until it is back, in front of all", _Walk(), tWithout
   _AssertWalk "a front script takes itself away", "Front1", tScript, tWithout
   delete word 1 of tWithout
   TestAssertIs "and it stays away", _Walk(), tWithout

   put "remove the script of button 'Back2' of stack 'Scripts' from back" into tScript
   _AssertWalk "a back script takes itself away", "Back2", tScript, tWithout
   delete word -2 of tWithout
   TestAssertIs "and it stays away", _Walk(), tWithout

   put "stop using stack 'Library2'" into tScript
   _AssertWalk "a stack in use ends its use", "Library2", tScript, tWithout
   replace "Library2 " with empty in tWithout
   TestAssertIs "and it is not in use", _Walk(), tWithout
   start using stack "Library2"
   _AssertWalk "one further down ends its use", "Button", tScript, tWithout
   start using stack "Library2"
   -- (It takes the place of the one that has left, so it comes again)
   put "stop using stack 'Library1'" into tScript
   replace "Library1" with "Library2 Library2" in tWithout
   _AssertWalk "a stack in use ends the use of the next one", "Library2", tScript, tWithout
   replace "Library2 Library2" with "Library2" in tWithout
   TestAssertIs "and it is not in use", _Walk(), tWithout
end TestOffTheWay

on TestAScriptThatDoesNotCompile
   _PutOnTheWay

   -- What is on the way already has no handlers then, and the message goes past
   -- it. Nobody is told
   local tObject, tName, tWithout
   put kWay into tWithout
   set the lineDelimiter to "|"
   repeat for each line tObject in "button 'Front2' of stack 'Scripts'|stack 'Path'|stack 'Library2'|button 'Back2' of stack 'Scripts'"
      replace "'" with quote in tObject
      put the short name of tObject into tName
      set the script of tObject to "on walk" & return & "   get 1 +" & return & "end walk"
      TestAssert tName & ": says so when it is set", the result is not empty
      delete word wordOffset(tName, tWithout) of tWithout
      TestAssertIs tName & ": is not on the way", _Walk(), tWithout
   end repeat
end TestAScriptThatDoesNotCompile

-- The number of the error in what a try got, and the objects that it names
private function _Error pError
   return word 1 to -1 of (item 1 of pError && _ObjectsOf(pError))
end _Error

on TestIntoTheWay
   _PutOnTheWay

   -- A script that does not compile is not put into the way, except for a stack
   -- in use that is named as an object
   local tFrontScripts, tBackScripts, tError
   put the frontScripts into tFrontScripts
   put the backScripts into tBackScripts
   create invisible stack "New"
   set the script of stack "New" to "on walk" & return & "   get 1 +" & return & "end walk"
   try
      insert the script of stack "New" into front
   catch tError
   end try
   TestAssertIs "in front: insert: bad target", _Error(tError), 265
   TestAssertIs "and it is not there", the frontScripts, tFrontScripts
   put empty into tError
   try
      insert the script of stack "New" into back
   catch tError
   end try
   TestAssertIs "in back: insert: bad target", _Error(tError), 265
   TestAssertIs "and it is not there", the backScripts, tBackScripts
   put empty into tError
   try
      start using "New"
   catch tError
   end try
   TestAssertIs "in use: start using: script will not compile", _Error(tError), 845
   TestAssert "and it is not there", "New" is not among the lines of the stacksInUse
   put empty into tError
   try
      start using stack "New"
   catch tError
   end try
   TestAssertIs "in use, named as an object", _Error(tError), empty
   TestAssert "and it is there", "New" is among the lines of the stacksInUse
   delete stack "New"
   TestAssert "until it is deleted", "New" is not among the lines of the stacksInUse

   -- A stack that fails when it is told that it is in use, or is not any more
   create invisible stack "New"
   set the script of stack "New" to "on libraryStack" & return & "   get 1 / 0" & return & "end libraryStack"
   put empty into tError
   try
      start using stack "New"
   catch tError
   end try
   TestAssertIs "libraryStack: the error is that of start using", _Error(tError), "153 New"
   TestAssert "but it is there", "New" is among the lines of the stacksInUse
   set the script of stack "New" to "on releaseStack" & return & "   get 1 / 0" & return & "end releaseStack"
   put empty into tError
   try
      stop using stack "New"
   catch tError
   end try
   TestAssertIs "releaseStack: stop using gives no error", _Error(tError), empty
   TestAssert "and it is not there", "New" is not among the lines of the stacksInUse
end TestIntoTheWay

on TestRemoveAllScripts
   -- (An engine crashed here that had never had one)
   remove all scripts from front
   TestAssertIs "from front, where there is none", the frontScripts, empty

   _PutOnTheWay
   local tWithout
   put "Button Group Card Background Path PathMain Library2 Library1 Back2 Back1" into tWithout
   remove all scripts from front
   TestAssertIs "from front", _Walk(), tWithout
   TestAssertIs "none is there", the frontScripts, empty
   remove all scripts from front
   TestAssertIs "from front once more", _Walk(), tWithout

   insert the script of button "Front1" of stack "Scripts" into front
   insert the script of button "Front2" of stack "Scripts" into front
   _AssertWalk "while a front script runs", "Front2", "remove all scripts from front", "Front2" && tWithout

   -- (The back scripts of this test's own library have to come back)
   local tBackScripts, tInBack, tLine
   put line 3 to -1 of the backScripts into tBackScripts
   remove all scripts from back
   put _Walk() into tInBack
   repeat with tLine = the number of lines of tBackScripts down to 1
      insert the script of (line tLine of tBackScripts) into back
   end repeat
   TestAssertIs "from back", tInBack, word 1 to -3 of tWithout
   TestAssertIs "only those are there", the backScripts, tBackScripts
end TestRemoveAllScripts
