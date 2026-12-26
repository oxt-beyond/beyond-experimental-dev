script "CoreEngineObjectScripts"
/*
Copyright (C) 2026 OXT-Beyond contributors.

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

-- How an object holds its script: what a script that is set gives back, when it is
-- compiled and who is told that it cannot be, what becomes of its variables, and
-- which messages the engine sends to an object that has a handler for them.
-- (LiveCode 9.6.3 gives the same answers)

constant kStack = "ObjectScripts"

local sTold, sFile

on TestSetup
   lock messages
   insert the script of me into back
   create invisible stack kStack
   set the defaultStack to kStack
   create button "b"
   unlock messages
   put empty into sTold
end TestSetup

on TestTeardown
   lock messages
   remove the script of me from back
   reset the templateButton
   if there is a stack kStack then delete stack kStack
   if sFile is not empty and there is a file sFile then delete file sFile
   put empty into sFile
   unlock messages
end TestTeardown

-- What the scripts of these tests tell
on told pWhat
   put pWhat & comma after sTold
end told

on scriptParsingError pErrors
   put "not compiled:" && the short name of the target & comma after sTold
end scriptParsingError

private function _Told
   local tTold
   put sTold into tTold
   put empty into sTold
   delete the last char of tTold
   return tTold
end _Told

private function _Button pName
   return the long id of button pName of card 1 of stack kStack
end _Button

-- A bar is the end of a line, and ' is a quote
private function _Script pScript
   replace "|" with return in pScript
   replace "'" with quote in pScript
   return pScript
end _Script

-- Send a message, and tell of an error too: none that the object handles
private command _Send pMessage, pButton
   local tError
   try
      send pMessage to pButton
   catch tError
      if item 1 of tError is 573 then
         told "not handled"
      else
         told "error" && item 1 of tError
      end if
   end try
end _Send

constant kHello = "on hello|told 'hello'|end hello"
constant kHelo = "on hello|told 'hello'|end helo"

on TestWhatTheScriptGives
   local tButton, tReturn
   put _Button("b") into tButton
   put numToChar(13) into tReturn
   TestAssertIs "a new object has none", the script of tButton, empty
   set the script of tButton to _Script(kHello)
   TestAssertIs "a return comes after its last line", the script of tButton, _Script(kHello & "|")
   set the script of tButton to _Script(kHello & "|")
   TestAssertIs "   if there is none", the script of tButton, _Script(kHello & "|")
   set the script of tButton to _Script(kHello & "||")
   TestAssertIs "   and more of them stay", the script of tButton, _Script(kHello & "||")
   set the script of tButton to space
   TestAssertIs "a space alone", the script of tButton, space & return
   set the script of tButton to 12
   TestAssertIs "a number", the script of tButton, "12" & return
   set the script of tButton to empty
   TestAssertIs "none again", the script of tButton, empty
   TestAssertIs "   which is no mistake", the result, empty

   set the script of tButton to "-- " & numToCodepoint(0x1F600) & numToCodepoint(0x3B1)
   TestAssertIs "any letter", the script of tButton, "-- " & numToCodepoint(0x1F600) & numToCodepoint(0x3B1) & return

   -- (the ends of lines of the old Mac and of Windows)
   local tScript, tKind
   repeat for each item tKind in "CR,CRLF"
      put _Script(kHello) into tScript
      if tKind is "CR" then
         replace return with tReturn in tScript
      else
         replace return with tReturn & return in tScript
      end if
      set the script of tButton to tScript
      TestAssertIs tKind && "stays", the script of tButton, tScript & return
      TestAssertIs "   and is compiled", the result, empty
      _Send "hello", tButton
      TestAssertIs "   and runs", _Told(), "hello"
   end repeat
end TestWhatTheScriptGives

on TestAScriptWithAMistake
   set the defaultStack to kStack
   local tButton
   put _Button("b") into tButton
   set the script of tButton to _Script(kHello)
   TestAssertIs "one without says nothing", the result, empty
   set the script of tButton to _Script(kHelo)
   TestAssertIs "what is wrong with it", item 1 to 4 of line 1 of the result, "167,3,1,helo"
   TestAssertIs "it is the object's all the same", the script of tButton, _Script(kHelo & "|")
   TestAssertIs "its status", the scriptStatus of tButton, "error"
   _Send "hello", tButton
   dispatch "hello" to tButton
   TestAssertIs "it has no handlers", it && _Told(), "unhandled not handled"

   -- (whoever sets it gets the mistake, so nobody else is told of it)
   clone tButton
   TestAssertIs "a clone's is compiled again", the scriptStatus of it && _Told(), "error not compiled: b"
   _Send "hello", it
   _Send "hello", it
   TestAssertIs "   once", _Told(), "not handled,not handled"

   set the script of tButton to _Script(kHello)
   _Send "hello", tButton
   TestAssertIs "without the mistake it runs", the scriptStatus of tButton && _Told(), "compiled hello"
end TestAScriptWithAMistake

private command _OpenAgain
   lock messages
   if there is a stack kStack then delete stack kStack
   go invisible stack sFile
   set the defaultStack to kStack
   unlock messages
   put empty into sTold
end _OpenAgain

on TestWhenAScriptIsCompiled
   set the defaultStack to kStack
   TestSkipIfNot "write", "disk"
   local tLong, tCount
   set the script of button "b" to _Script(kHello)
   create button "wrong"
   set the script of button "wrong" to _Script(kHelo)
   create button "user"
   set the behavior of button "user" to _Button("wrong")
   create button "long"
   repeat with tCount = 1 to 3000
      put "on h" & tCount & return & "told" && tCount & return & "end h" & tCount & return after tLong
   end repeat
   set the script of button "long" to tLong
   create button "letters"
   set the script of button "letters" to "-- " & numToCodepoint(0x1F600) & numToCodepoint(0x3B1)
   put specialFolderPath("temporary") & "/object-scripts-" & the milliseconds & ".oxtstack" into sFile
   save stack kStack as sFile

   _OpenAgain
   TestAssertIs "not when its stack is opened", the scriptStatus of button "b" && the scriptStatus of button "wrong", \
         "uncompiled uncompiled"
   TestAssertIs "an empty one is as good as compiled", the scriptStatus of button "user", "compiled"
   TestAssert "the script is what it was", the script of button "wrong" is _Script(kHelo & "|")
   TestAssert "   a long one too", the script of button "long" is tLong
   TestAssertIs "   and any letter", the script of button "letters", "-- " & numToCodepoint(0x1F600) & numToCodepoint(0x3B1) & return
   TestAssertIs "that compiles none", the scriptStatus of button "wrong" & _Told(), "uncompiled"
   _Send "hello", _Button("b")
   _Send "h2999", _Button("long")
   TestAssertIs "with the first message", the scriptStatus of button "b" && _Told(), "compiled hello,2999"
   _Send "hello", _Button("wrong")
   TestAssertIs "   and a mistake is told", the scriptStatus of button "wrong" && _Told(), "error not compiled: wrong,not handled"
   _Send "hello", _Button("wrong")
   TestAssertIs "      once", _Told(), "not handled"

   _OpenAgain
   _Send "hello", _Button("user")
   TestAssertIs "that of a behavior too", _Told(), "not compiled: wrong,not handled"
   _Send "hello", _Button("user")
   _Send "hello", _Button("wrong")
   TestAssertIs "      once", _Told(), "not handled,not handled"

   -- (so nobody hears of the mistake after that)
   _OpenAgain
   TestAssertIs "when its handlers are asked for", the revAvailableHandlers of button "wrong" & the scriptStatus of button "wrong", "error"
   _Send "hello", _Button("wrong")
   TestAssertIs "   and no mistake is told", _Told(), "not handled"

   _OpenAgain
   clone button "wrong"
   TestAssertIs "when it is cloned", _Told() && the scriptStatus of button "wrong", "not compiled: wrong uncompiled"
end TestWhenAScriptIsCompiled

on TestAScriptThatIsSetWhileItRuns
   set the defaultStack to kStack
   local tButton, tScript
   put _Button("b") into tButton
   put _Script("on change pScript|set the script of me to pScript|told 'changed'|end change|") into tScript
   set the script of tButton to tScript
   try
      send "change empty" to tButton
      told "no error"
   catch tError
      told item 1 of tError
   end try
   TestAssertIs "an error", _Told(), 360
   TestAssertIs "   and it stays", the script of tButton, tScript

   put _Script("on change|send 'setIt' to me in 0 seconds|wait 50 milliseconds with messages|told 'waited'|end change|" & \
         "on setIt|local tError|try|set the script of me to empty|catch tError|told item 1 of tError|end try|end setIt|") into tScript
   set the script of tButton to tScript
   _Send "change", tButton
   TestAssertIs "from a message that comes while it waits too", _Told(), "360,waited"
   TestAssertIs "   and it stays", the script of tButton, tScript

   -- (the handler of a behavior runs in both, in that of another object it does not)
   create button "behavior"
   set the script of button "behavior" to _Script("on setOf pObject|local tError|try|" & \
         "set the script of pObject to empty|told 'set'|" & \
         "catch tError|told item 1 of tError|end try|end setOf|")
   create button "user"
   set the behavior of button "user" to _Button("behavior")
   dispatch "setOf" to button "user" with _Button("user")
   TestAssertIs "a behavior's handler cannot set the script of who has it", _Told(), 360
   dispatch "setOf" to button "user" with _Button("behavior")
   TestAssertIs "   nor the behavior's", _Told(), 360
   dispatch "setOf" to button "user" with tButton
   TestAssertIs "   but that of another object", _Told() & the script of tButton, "set"
end TestAScriptThatIsSetWhileItRuns

on TestScriptLocals
   set the defaultStack to kStack
   local tButton
   put _Button("b") into tButton
   set the script of tButton to _Script("local sCount = 5|on count|add 1 to sCount|told sCount|end count|")
   _Send "count", tButton
   _Send "count", tButton
   TestAssertIs "they keep their values", _Told(), "6,7"
   clone tButton
   _Send "count", it
   copy tButton to card 1 of stack kStack
   _Send "count", it
   TestAssertIs "a clone and a copy have their own", _Told(), "6,6"
   close stack kStack
   go invisible stack kStack
   _Send "count", tButton
   TestAssertIs "they stay when the stack is closed", _Told(), "8"
   -- (but for the preserveVariables: ../execution/preserve-variables)
   set the script of tButton to the script of tButton
   _Send "count", tButton
   TestAssertIs "they begin again with a script that is set", _Told(), "6"
end TestScriptLocals

on TestTheScriptOfATemplate
   set the defaultStack to kStack
   set the script of the templateButton to _Script(kHello)
   TestAssertIs "it is as it was given", the script of the templateButton, _Script(kHello & "|")
   create button "new"
   _Send "hello", _Button("new")
   TestAssertIs "what is made of it has it", _Told(), "hello"
   set the script of the templateButton to _Script(kHelo)
   TestAssertIs "it is not compiled", the result, empty
   create button "new and wrong"
   TestAssertIs "   but that of what is made of it is", the scriptStatus of button "new and wrong", "error"
   TestAssertIs "      and a mistake is told", char 1 to 13 of _Told(), "not compiled:"
   reset the templateButton
   TestAssertIs "none after a reset", the script of the templateButton, empty
end TestTheScriptOfATemplate

-- Handlers for the messages that the engine sends only to objects that have one
private function _Handlers pBegin
   local tHandlers, tName
   repeat for each item tName in "preOpenControl,openControl,resizeControl,closeControl"
      put merge("[[pBegin]] [[tName]]||told '[[tName]]'||end [[tName]]||") after tHandlers
   end repeat
   replace "||" with "|" in tHandlers
   return _Script(tHandlers)
end _Handlers

private function _ToldWithTheCard
   go card 1 of stack kStack
   set the width of group "g" of card 1 to the width of group "g" of card 1 + 1
   go card 2 of stack kStack
   return _Told()
end _ToldWithTheCard

constant kAll = "preOpenControl,openControl,resizeControl,closeControl"

on TestMessagesForWhoHandlesThem
   set the defaultStack to kStack
   create button "behavior"
   create button "its behavior"
   create group "g"
   create card
   go card 2 of stack kStack
   local tGroup, tBehavior
   put the long id of group "g" of card 1 into tGroup
   put _Button("behavior") into tBehavior
   get _Told()
   TestAssertIs "none without a handler", _ToldWithTheCard(), empty
   set the script of tGroup to _Handlers("on")
   TestAssertIs "a handler of its own", _ToldWithTheCard(), kAll
   set the script of tGroup to _Handlers("on") & "on"
   TestAssertIs "   and a mistake", _ToldWithTheCard(), empty
   set the script of tGroup to _Handlers("private on")
   TestAssertIs "a private one", _ToldWithTheCard(), empty
   set the script of tGroup to empty

   set the script of tBehavior to _Handlers("on")
   TestAssertIs "that of a button", _ToldWithTheCard(), empty
   set the behavior of tGroup to tBehavior
   TestAssertIs "   which is its behavior", _ToldWithTheCard(), kAll
   set the script of tBehavior to _Handlers("before")
   TestAssertIs "   before", _ToldWithTheCard(), kAll
   set the script of tBehavior to _Handlers("after")
   TestAssertIs "   and after", _ToldWithTheCard(), kAll
   set the script of tBehavior to empty
   TestAssertIs "   without a script", _ToldWithTheCard(), empty
   set the script of _Button("its behavior") to _Handlers("on")
   set the behavior of tBehavior to _Button("its behavior")
   TestAssertIs "that of the behavior's behavior", _ToldWithTheCard(), kAll
   set the behavior of tGroup to empty
   TestAssertIs "none again", _ToldWithTheCard(), empty

   go card 1 of stack kStack
   set the script of tGroup to _Handlers("on")
   go card 2 of stack kStack
   TestAssertIs "a script that is set while it is open", _Told(), "closeControl"
   go card 1 of stack kStack
   set the script of tGroup to empty
   go card 2 of stack kStack
   TestAssertIs "   and taken away", _Told(), "preOpenControl,openControl"
end TestMessagesForWhoHandlesThem
