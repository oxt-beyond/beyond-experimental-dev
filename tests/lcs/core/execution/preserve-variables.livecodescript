script "CoreExecutionPreserveVariables"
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

-- The Script Editor sets a script with the preserveVariables, so that what the
-- script has put into its own variables is still there after "Apply". An object
-- with a behavior has its own values of the behavior's variables, and they stay
-- as well.

local sResult

on TestSetup
   lock messages
   create invisible stack "test"
   local tName
   repeat for each item tName in "a,b,behavior,its behavior"
      create button tName in card 1 of stack "test"
   end repeat
   unlock messages
end TestSetup

on TestTeardown
   set the preserveVariables to false
   set the watchedVariables to empty
   lock messages
   if there is a stack "test" then delete stack "test"
   unlock messages
end TestTeardown

private function _Button pName
   return the long id of button pName of stack "test"
end _Button

-- What each script here does with its variables sOne and sTwo
private function _Handlers
   return "on keep pOne, pTwo|put pOne into sOne|put pTwo into sTwo|end keep|" & \
         "function kept|return sOne & slash & sTwo|end kept|"
end _Handlers

-- Sets the script of a button as "Apply" does. A bar is the end of a line, and '
-- is a quote
private command _Apply pButton, pScript
   replace "|" with return in pScript
   replace "'" with quote in pScript
   set the preserveVariables to true
   set the script of _Button(pButton) to pScript
   put the result into sResult
   set the preserveVariables to false
end _Apply

private command _Keep pButton, pOne, pTwo
   dispatch "keep" to _Button(pButton) with pOne, pTwo
end _Keep

private function _Kept pButton, pExpression
   if pExpression is empty then put "kept()" into pExpression
   return value(pExpression, _Button(pButton))
end _Kept

on TestOwnScript
   _Apply "a", "local sOne, sTwo|" & _Handlers()
   _Keep "a", 1, 2
   TestAssertIs "what a script has put into its variables", _Kept("a"), "1/2"
   _Apply "a", "local sOne, sTwo|" & _Handlers() & "on another|end another|"
   TestAssertIs "   is there after its script is set", _Kept("a"), "1/2"
   _Apply "a", "local sFirst, sTwo|local sNext, sOne|" & _Handlers() & \
         "function others|return sFirst & slash & sNext|end others|"
   TestAssertIs "   and in another order", _Kept("a"), "1/2"
   TestAssertIs "   with new ones between, which are empty", _Kept("a", "others()"), "/"
   _Apply "a", "local SONE|local sTWO|" & _Handlers()
   TestAssertIs "   and in capital letters", _Kept("a"), "1/2"
   _Apply "a", "local sTwo|" & _Handlers()
   TestAssertIs "one that is declared no more is a word", _Kept("a"), "sOne/2"
   _Apply "a", "local sOne, sTwo|" & _Handlers()
   TestAssertIs "   and is empty if it is again", _Kept("a"), "/2"
   _Apply "a", "function kept|return 3|end kept|"
   _Apply "a", "local sOne, sTwo|" & _Handlers()
   TestAssertIs "and so are all of them", _Kept("a"), "/"
end TestOwnScript

on TestDeclaredWithAValue
   _Apply "a", "local sOne = 'begins'|local sTwo|" & _Handlers()
   _Keep "a", 1, 2
   _Apply "a", "local sOne = 'begins'|local sTwo|" & _Handlers()
   TestAssertIs "it has that value again", _Kept("a"), "begins/2"
   _Keep "a", 1, 2
   _Apply "a", "local sOne|local sTwo = 'new'|" & _Handlers()
   TestAssertIs "what it was declared with before is of no matter", _Kept("a"), "1/new"
end TestDeclaredWithAValue

on TestArray
   local tArray
   put "a value" into tArray["a key"]["another"]
   _Apply "a", "local sOne, sTwo|" & _Handlers()
   _Keep "a", tArray, 2
   _Apply "a", "local sNew|local sOne, sTwo|" & _Handlers() & \
         "function inArray|return sOne['a key']['another']|end inArray|"
   TestAssertIs "an array stays", _Kept("a", "inArray()"), "a value"
end TestArray

on TestScriptWithAMistake
   -- The object has no script then, and nothing to keep the values in
   _Apply "a", "local sOne, sTwo|" & _Handlers()
   _Keep "a", 1, 2
   _Apply "a", "local sOne, sTwo|" & _Handlers() & "on another|end other|"
   TestAssert "the script does not compile", sResult is not empty
   _Apply "a", "local sOne, sTwo|" & _Handlers()
   TestAssertIs "and the values are gone", _Kept("a"), "/"
end TestScriptWithAMistake

on TestBehavior
   set the behavior of _Button("a") to _Button("behavior")
   set the behavior of _Button("b") to _Button("behavior")
   _Apply "behavior", "local sOne, sTwo|" & _Handlers()
   _Keep "a", 1, 2
   _Keep "behavior", 5, 6
   _Apply "behavior", "local sOne, sTwo|" & _Handlers() & "on another|end another|"
   TestAssertIs "each object's values are there", _Kept("a"), "1/2"
   TestAssertIs "   also those of the behavior's own", _Kept("behavior"), "5/6"
   TestAssertIs "   and none of an object that has not used it", _Kept("b"), "/"
   _Keep "b", 3, 4
   _Apply "behavior", "local sFirst = 'begins'|local sTwo|local sNext, sOne|" & _Handlers() & \
         "on keepOthers pFirst, pNext|put pFirst into sFirst|put pNext into sNext|end keepOthers|" & \
         "function others|return sFirst & slash & sNext|end others|"
   TestAssertIs "in another order", _Kept("a"), "1/2"
   TestAssertIs "   in each", _Kept("b"), "3/4"
   TestAssertIs "a new one has what it was declared with", _Kept("a", "others()"), "begins/"
   dispatch "keepOthers" to _Button("a") with 7, 8
   TestAssertIs "   until it is set", _Kept("a", "others()"), "7/8"
   TestAssertIs "   for that object alone", _Kept("b", "others()"), "begins/"
   _Apply "behavior", "function kept|return 9|end kept|"
   TestAssertIs "with no variables any more", _Kept("a"), 9
   _Apply "behavior", "local sOne, sTwo|" & _Handlers()
   TestAssertIs "   they begin again", _Kept("a"), "/"
   _Keep "a", 1, 2
   TestAssertIs "   and can be set", _Kept("a"), "1/2"
end TestBehavior

on TestBehaviorOfABehavior
   set the behavior of _Button("behavior") to _Button("its behavior")
   set the behavior of _Button("a") to _Button("behavior")
   set the behavior of _Button("b") to _Button("behavior")
   _Apply "its behavior", "local sOne, sTwo|" & _Handlers()
   _Keep "a", 1, 2
   _Keep "b", 3, 4
   _Apply "its behavior", "local sTwo, sNew, sOne|" & _Handlers()
   TestAssertIs "each object's values are there", _Kept("a") && _Kept("b"), "1/2 3/4"
end TestBehaviorOfABehavior

on TestNewVariableOfABehaviorIsSet
   -- The debugger watches another variable meanwhile. (The new one had no name, and
   -- the engine crashed)
   set the behavior of _Button("a") to _Button("behavior")
   _Apply "behavior", "local sOne|on keep pOne|put pOne into sOne|end keep|"
   _Keep "a", 1
   _Apply "behavior", "local sOne, sTwo|" & _Handlers()
   set the watchedVariables to _Button("a") & ",keep,sThree," & return & \
         _Button("behavior") & ",,sThree," & return & ",,gThree,"
   _Keep "a", 3, 4
   set the watchedVariables to empty
   TestAssertIs "in an object that has used it before", _Kept("a"), "3/4"
end TestNewVariableOfABehaviorIsSet

on TestBesideMultiLineText
   -- What is declared in the same line as a text of several lines. (The compiler reads
   -- such a line twice, and the values were gone after the first time)
   local tScript
   put "local sOne, sText = '''|a line|another|''', sTwo|" & _Handlers() & \
         "function longText|return sText|end longText|" into tScript
   _Apply "a", tScript
   TestAssertIs "the text", _Kept("a", "longText()"), "a line" & return & "another"
   _Keep "a", 1, 2
   _Apply "a", tScript
   TestAssertIs "an object's own script", _Kept("a"), "1/2"
   TestAssertIs "   with the text", _Kept("a", "longText()"), "a line" & return & "another"

   set the behavior of _Button("b") to _Button("behavior")
   _Apply "behavior", tScript
   _Keep "b", 3, 4
   _Keep "behavior", 5, 6
   _Apply "behavior", "local sNew|" & tScript
   TestAssertIs "a behavior", _Kept("b") && _Kept("behavior"), "3/4 5/6"
   TestAssertIs "   with the text", _Kept("b", "longText()"), "a line" & return & "another"
end TestBesideMultiLineText
