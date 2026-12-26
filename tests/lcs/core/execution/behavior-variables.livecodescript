script "CoreExecutionBehaviorVariables"
/*
Copyright (C) 2026 OpenXTalk-Beyond contributors

This file is part of OpenXTalk-Beyond, a fork of LiveCode Community.

LiveCode is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

LiveCode is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with LiveCode.  If not see <http://www.gnu.org/licenses/>.  */

-- Each object has its own values of the variables that its behavior's script
-- declares. They were gone in all of them as soon as a script sent a statement to
-- the behavior, or asked for a value() there: the engine compiled that as if the
-- behavior had a new script.

on TestSetup
   lock messages
   create invisible stack "test"
   local tName
   repeat for each item tName in "a,b,behavior,its behavior"
      create button tName in card 1 of stack "test"
   end repeat
   unlock messages
   set the behavior of _Button("a") to _Button("behavior")
   set the behavior of _Button("b") to _Button("behavior")
   _SetScript "behavior", "local sOne, sTwo = 'begins'|" & \
         "on keep pOne, pTwo|put pOne into sOne|put pTwo into sTwo|end keep|" & \
         "function kept|return sOne & slash & sTwo|end kept|"
end TestSetup

on TestTeardown
   lock messages
   if there is a stack "test" then delete stack "test"
   unlock messages
end TestTeardown

private function _Button pName
   return the long id of button pName of stack "test"
end _Button

-- A bar is the end of a line, and ' is a quote
private command _SetScript pButton, pScript
   replace "|" with return in pScript
   replace "'" with quote in pScript
   set the script of _Button(pButton) to pScript
   if the result is not empty then TestDiagnostic "script:" && the result
end _SetScript

private function _Kept
   local tKept, tButton
   repeat for each item tButton in "a,b,behavior"
      dispatch function "kept" to _Button(tButton)
      put tButton && the result & comma after tKept
   end repeat
   delete the last char of tKept
   return tKept
end _Kept

private command _KeepInEach
   dispatch "keep" to _Button("a") with 1, 2
   dispatch "keep" to _Button("b") with 3, 4
   dispatch "keep" to _Button("behavior") with 5, 6
end _KeepInEach

constant kInEach = "a 1/2,b 3/4,behavior 5/6"

on TestEachHasItsOwn
   TestAssertIs "they begin with what they are declared with", _Kept(), \
         "a /begins,b /begins,behavior /begins"
   dispatch "keep" to _Button("a") with 1, 2
   TestAssertIs "one that is set", _Kept(), "a 1/2,b /begins,behavior /begins"
   _KeepInEach
   TestAssertIs "all of them", _Kept(), kInEach
   set the script of _Button("behavior") to the script of _Button("behavior")
   TestAssertIs "they begin again when the script is set", _Kept(), \
         "a /begins,b /begins,behavior /begins"
end TestEachHasItsOwn

on TestTheBehaviorIsAsked
   _KeepInEach
   TestAssertIs "for a value", value("1 + 1", _Button("behavior")), 2
   TestAssertIs "   they stay", _Kept(), kInEach
   TestAssertIs "what its handler gives", value("kept()", _Button("behavior")), "5/6"
   TestAssertIs "   they stay", _Kept(), kInEach
   TestAssertIs "for a value of an object that has it", value("kept()", _Button("a")), "1/2"
   TestAssertIs "   they stay", _Kept(), kInEach
end TestTheBehaviorIsAsked

on TestSomethingIsSentToTheBehavior
   _KeepInEach
   send "get 1 + 1" to _Button("behavior")
   TestAssertIs "a statement", _Kept(), kInEach
   send "get 1" & return & "get 2" to _Button("behavior")
   TestAssertIs "two statements", _Kept(), kInEach
   send "keep 7, 8" to _Button("behavior")
   TestAssertIs "a message", _Kept(), "a 1/2,b 3/4,behavior 7/8"
   _KeepInEach
   send "get 1 + 1" to _Button("behavior") in 0 seconds
   wait 20 milliseconds with messages
   TestAssertIs "a statement that comes later", _Kept(), kInEach
end TestSomethingIsSentToTheBehavior

on TestSomethingWrongIsSentToTheBehavior
   _KeepInEach
   local tError
   try
      get value("1 +", _Button("behavior"))
   catch tError
   end try
   TestAssertIs "a value that is none", _Kept(), kInEach
   try
      send "get 1 +" to _Button("behavior")
   catch tError
   end try
   TestAssertIs "a statement that is none", _Kept(), kInEach
   try
      send "get 1 / 0" to _Button("behavior")
   catch tError
   end try
   TestAssertIs "one that fails", _Kept(), kInEach
end TestSomethingWrongIsSentToTheBehavior

on TestBehaviorOfABehavior
   set the behavior of _Button("behavior") to _Button("its behavior")
   _SetScript "its behavior", "local sThree|" & \
         "on keepThree pValue|put pValue into sThree|end keepThree|" & \
         "function keptThree|return sThree|end keptThree|"
   _KeepInEach
   dispatch "keepThree" to _Button("a") with 7
   dispatch "keepThree" to _Button("b") with 8
   get value("1 + 1", _Button("behavior"))
   send "get 1 + 1" to _Button("its behavior")
   TestAssertIs "the behavior's variables", _Kept(), kInEach
   TestAssertIs "   and those of its own behavior", \
         value("keptThree()", _Button("a")) && value("keptThree()", _Button("b")), "7 8"
end TestBehaviorOfABehavior

private function _Runs pHandler
   dispatch function pHandler to _Button("a")
   return the result
end _Runs

on TestAskedWhileItRuns
   -- The handler of the behavior is in the middle of using the variable. (The engine
   -- could crash here, and the loop never ended)
   _SetScript "behavior", "local sOne|" & \
         "function passed|put 'a text of some length' into sOne|changes sOne|return sOne|end passed|" & \
         "on changes @rOne|get value('1 + 1', the behavior of me)|put 'another text' into rOne|" & \
         "put '!' after rOne|end changes|" & \
         "function counted|local tAll|repeat with sOne = 1 to 3|get value('1 + 1', the behavior of me)|" & \
         "put sOne & '.' after tAll|if the length of tAll > 9 then exit repeat|end repeat|" & \
         "return tAll|end counted|" & \
         "function eachOne|local tAll|repeat for each item sOne in 'x,y,z'|" & \
         "send 'get 1 + 1' to the behavior of me|put sOne & '.' after tAll|end repeat|" & \
         "return tAll|end eachOne|" & \
         "function added|put 'x' into sOne|put value('1 + 1', the behavior of me) after sOne|" & \
         "return sOne|end added|"
   TestAssertIs "one that is passed as a reference", _Runs("passed"), "another text!"
   TestAssertIs "one that a loop counts with", _Runs("counted"), "1.2.3."
   TestAssertIs "one that a loop goes through a text with", _Runs("eachOne"), "x.y.z."
   TestAssertIs "one that the value is added to", _Runs("added"), "x2"
end TestAskedWhileItRuns
