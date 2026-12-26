script "CoreExecutionBehaviorChanges"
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

-- What an object has as its behavior changes while a handler of that behavior
-- runs: its stack gets another name, the behavior has another behavior now, or
-- the object has. The handler goes on with the variables that it has, and the
-- message goes on its way as it was. Each of these tests ended LiveCode 9.6.3

constant kNames = "test,library,other,old library"

on TestSetup
   lock messages
   create invisible stack "test"
   create invisible stack "library"
   local tName
   repeat for each item tName in "a,b"
      create button tName in card 1 of stack "test"
   end repeat
   repeat for each item tName in "behavior,its behavior,another,one more"
      create button tName in card 1 of stack "library"
   end repeat
   unlock messages
   set the behavior of _Button("a") to _Behavior("behavior")
end TestSetup

on TestTeardown
   local tName
   lock messages
   repeat for each item tName in kNames
      if there is a stack tName then delete stack tName
   end repeat
   unlock messages
end TestTeardown

private function _Button pName
   return the long id of button pName of stack "test"
end _Button

private function _Behavior pName
   if there is a button pName of stack "library" then return the long id of button pName of stack "library"
   return the long id of button pName of stack "other"
end _Behavior

-- A bar is the end of a line, and ' is a quote
private command _SetScript pBehavior, pScript
   replace "|" with return in pScript
   replace "'" with quote in pScript
   set the script of _Behavior(pBehavior) to pScript
   if the result is not empty then TestDiagnostic "script:" && the result
end _SetScript

private function _Asked pButton, pFunction, pParameter
   dispatch function pFunction to _Button(pButton) with pParameter
   if it is not "handled" then return it
   return the result
end _Asked

private command _SetRenameScript
   _SetScript "behavior", "local sOne = 'begins', sTwo|" & \
         "command renames|set the name of the owner of the owner of the behavior of me to 'other'|end renames|" & \
         "function plain|put 'kept' into sOne|renames|put '!' after sOne|return sOne|end plain|" & \
         "function first|renames|put sTwo & 'new' into sTwo|return sOne & slash & sTwo|end first|" & \
         "private function secret pValue|put pValue after sTwo|return sTwo|end secret|" & \
         "function private_|put 'x' into sTwo|renames|get secret('y')|return it & secret('z')|end private_|" & \
         "on changes @rOne|put 'a text of some length' into rOne|renames|put '!' after rOne|end changes|" & \
         "function reference|changes sOne|return sOne|end reference|" & \
         "function counted|local tAll|repeat with sOne = 1 to 3|" & \
         "if there is a stack 'library' then renames|put sOne & '.' after tAll|" & \
         "if the length of tAll > 9 then exit repeat|end repeat|return tAll|end counted|" & \
         "function eachOne|local tAll|repeat for each item sOne in 'x,y,z'|" & \
         "if there is a stack 'library' then renames|put sOne & '.' after tAll|end repeat|return tAll|end eachOne|" & \
         "function contexts|renames|return the executionContexts|end contexts|" & \
         "function tells|renames|dispatch function 'kept' to me|return it|end tells|" & \
         "function kept|return sOne & slash & sTwo|end kept|"
end _SetRenameScript

private command _TestRenamed pWhat, pFunction, pExpected
   if there is a stack "other" then set the name of stack "other" to "library"
   set the behavior of _Button("a") to empty
   set the behavior of _Button("a") to _Behavior("behavior")
   _SetRenameScript
   TestAssertIs pWhat, _Asked("a", pFunction), pExpected
   TestAssert "   the stack has its other name", there is a stack "other"
end _TestRenamed

on TestBehaviorsStackIsRenamed
   _TestRenamed "a variable", "plain", "kept!"
   _TestRenamed "variables that are used for the first time then", "first", "begins/new"
   _TestRenamed "a private handler", "private_", "xyxyz"
   _TestRenamed "a variable that is passed as a reference", "reference", "a text of some length!"
   _TestRenamed "one that a loop counts with", "counted", "1.2.3."
   _TestRenamed "one that a loop goes through a text with", "eachOne", "x.y.z."
end TestBehaviorsStackIsRenamed

on TestContextsWhenTheStackIsRenamed
   _SetRenameScript
   local tContexts, tLine
   put _Asked("a", "contexts") into tContexts
   put the last line of tContexts into tLine
   TestAssert "the object is there", tLine begins with _Button("a")
   TestAssert "and its behavior, with the stack's new name", \
         tLine ends with (comma & _Behavior("behavior")) and tLine contains quote & "other" & quote
end TestContextsWhenTheStackIsRenamed

on TestAfterTheStackWasRenamed
   -- The behavior is known by the name of its stack. The object does not find it
   -- any more, in the middle of the handler too. That is as it always was
   _SetRenameScript
   TestAssertIs "in the middle", _Asked("a", "tells"), "unhandled"
   TestAssertIs "after it", _Asked("a", "kept"), "unhandled"
   set the name of stack "other" to "library"
   TestAssertIs "with the old name", _Asked("a", "kept"), "unhandled"
   set the behavior of _Button("b") to _Behavior("behavior")
   TestAssertIs "when another object has it", _Asked("a", "kept"), "begins/"
end TestAfterTheStackWasRenamed

on TestAnotherStackGetsTheOldName
   -- The handler that runs has its own variables, and not those of the other script
   _SetScript "behavior", "local sOne = 'begins'|" & \
         "function plain|put 'kept' into sOne|dispatch 'exchange' to stack 'test' with the behavior of me|" & \
         "put '!' after sOne|dispatch function 'kept' to me|return sOne & slash & the result|end plain|" & \
         "function kept|return sOne|end kept|"
   local tScript
   put "on exchange pBehavior|local tId|put the id of pBehavior into tId|" & \
         "set the name of stack 'library' to 'old library'|lock messages|create invisible stack 'library'|" & \
         "create button 'behavior' in card 1 of stack 'library'|unlock messages|" & \
         "set the id of button 'behavior' of stack 'library' to tId|" & \
         "set the script of button 'behavior' of stack 'library' to the uScript of stack 'test'|" & \
         "set the behavior of button 'b' of stack 'test' to the long id of button 'behavior' of stack 'library'|" & \
         "end exchange|" into tScript
   replace "|" with return in tScript
   replace "'" with quote in tScript
   set the script of stack "test" to tScript
   put "local sFirst, sSecond, sThird, sOne = 'of the other'|function kept|return sOne|end kept|" into tScript
   replace "|" with return in tScript
   replace "'" with quote in tScript
   set the uScript of stack "test" to tScript
   TestAssertIs "in the middle", _Asked("a", "plain"), "kept!/of the other"
   TestAssertIs "after it", _Asked("a", "kept"), "of the other"
   TestAssertIs "in the object that got it", _Asked("b", "kept"), "of the other"
end TestAnotherStackGetsTheOldName

private command _SetScriptsOfTwo
   -- The first one passes all, the second one changes what the object has
   set the behavior of _Behavior("behavior") to _Behavior("its behavior")
   _SetScript "behavior", "local sTurns|function plain pTo|add 1 to sTurns|pass plain|end plain|" & \
         "function kept|return 'first'|end kept|"
   _SetScript "its behavior", "local sOne = 'begins'|" & \
         "function plain pTo|put 'kept' into sOne|set the behavior of the long id of me to pTo|" & \
         "put '!' after sOne|return sOne|end plain|" & \
         "function first pTo|set the behavior of the long id of me to pTo|return sOne|end first|" & \
         "function counted pTo|local tAll|repeat with sOne = 1 to 3|" & \
         "set the behavior of the long id of me to pTo|put sOne & '.' after tAll|" & \
         "if the length of tAll > 9 then exit repeat|end repeat|return tAll|end counted|" & \
         "function passes pTo|set the behavior of the long id of me to pTo|put 'passed' into sOne|pass passes|end passes|" & \
         "function kept|return 'second' && sOne|end kept|"
   _SetScript "another", "function passes|return 'another'|end passes|function kept|return 'another'|end kept|"
end _SetScriptsOfTwo

private command _TestChanged pTo, pAfter
   local tFunction, tExpected
   repeat for each item tFunction in "plain,first,counted,passes"
      set the behavior of _Button("a") to empty
      _SetScriptsOfTwo
      set the behavior of _Button("a") to _Behavior("behavior")
      put item itemOffset(tFunction, "plain,first,counted,passes") of "kept!,begins,1.2.3.,passed" into tExpected
      TestAssertIs tFunction, _Asked("a", tFunction, pTo), tExpected
      TestAssertIs "   after it", _Asked("a", "kept"), pAfter
   end repeat
end _TestChanged

on TestBehaviorIsTakenAwayByItsBehavior
   _TestChanged empty, "unhandled"
end TestBehaviorIsTakenAwayByItsBehavior

on TestBehaviorIsReplacedByItsBehavior
   _TestChanged _Behavior("another"), "another"
end TestBehaviorIsReplacedByItsBehavior

on TestBehaviorOfTheBehaviorIsReplaced
   -- The third one gives the first one another behavior. That is how all objects
   -- with the first one lose the second and the third
   _SetScript "behavior", "local sTurns|function plain pTo|add 1 to sTurns|pass plain|end plain|" & \
         "function turns|return sTurns|end turns|"
   _SetScript "another", "local sOne = 'begins'|" & \
         "function plain pTo|put 'kept' into sOne|set the behavior of the behavior of me to pTo|" & \
         "put '!' after sOne|dispatch function 'kept' to me|return sOne & slash & the result|end plain|" & \
         "function kept|return 'third' && sOne|end kept|"
   _SetScript "one more", "local sOne = 'more'|function kept|return sOne|end kept|"
   set the behavior of _Behavior("its behavior") to _Behavior("another")
   set the behavior of _Behavior("behavior") to _Behavior("its behavior")
   set the behavior of _Button("b") to _Behavior("behavior")
   TestAssertIs "before it", _Asked("a", "kept") & comma & _Asked("b", "kept"), "third begins,third begins"
   TestAssertIs "in the middle", _Asked("a", "plain", _Behavior("one more")), "kept!/more"
   TestAssertIs "after it", _Asked("a", "kept") & comma & _Asked("b", "kept"), "more,more"
   TestAssertIs "the first one's variables", _Asked("a", "turns"), 1
end TestBehaviorOfTheBehaviorIsReplaced

on TestBehaviorOfTheBehaviorIsTakenAway
   -- What has the first one finds the second as long as the stack is open. That is
   -- as it always was
   _SetScript "its behavior", "function kept|return 'second'|end kept|"
   set the behavior of _Behavior("behavior") to _Behavior("its behavior")
   TestAssertIs "with it", _Asked("a", "kept"), "second"
   set the behavior of _Behavior("behavior") to empty
   dispatch function "kept" to _Behavior("behavior")
   TestAssertIs "the first one does not find it", it, "unhandled"
   TestAssertIs "what has the first one does", _Asked("a", "kept"), "second"
   set the behavior of _Button("b") to _Behavior("behavior")
   TestAssertIs "and what gets it now does not", _Asked("b", "kept"), "unhandled"
end TestBehaviorOfTheBehaviorIsTakenAway

on TestPassedToTheThirdBehavior
   -- The message goes on to the behavior that the second one has
   set the behavior of _Behavior("its behavior") to _Behavior("another")
   set the behavior of _Behavior("behavior") to _Behavior("its behavior")
   _SetScript "its behavior", "function plain pTo|set the behavior of the long id of me to pTo|pass plain|end plain|"
   _SetScript "another", "local sOne = 'begins'|function plain pTo|put '!' after sOne|return 'third' && sOne|end plain|"
   TestAssertIs "with none", _Asked("a", "plain", empty), "third begins!"
   TestAssertIs "   after it", _Asked("a", "plain", empty), "unhandled"
   set the behavior of _Button("a") to _Behavior("behavior")
   TestAssertIs "with another", _Asked("a", "plain", _Behavior("another")), "third begins!"
   TestAssertIs "   after it", _Asked("a", "plain", empty), "third begins!"
end TestPassedToTheThirdBehavior

private command _OpenTheLibraryAgain pFile
   save stack "library" as pFile
   delete stack "library"
   go invisible stack pFile
   delete file pFile
end _OpenTheLibraryAgain

on SetTheBehaviorOfAnother pTo
   set the behavior of _Behavior("another") to pTo
end SetTheBehaviorOfAnother

on TestBehaviorsInACircle
   -- "a" does not find its behavior when the stack with that is opened again. So the
   -- behavior can get one that has "a" as its behavior, and that makes a circle as
   -- soon as "a" finds it
   local tFile
   put the tempName into tFile
   set the behavior of _Button("b") to _Button("a")
   set the script of _Button("a") to "function whoA" & return & "return 1" & return & "end whoA"
   _SetScript "behavior", "function who|return 'the behavior'|end who|"
   _OpenTheLibraryAgain tFile
   TestAssertIs "it is not found", _Asked("a", "who"), "unhandled"
   set the behavior of _Behavior("behavior") to _Button("b")
   dispatch function "whoA" to _Behavior("behavior")
   TestAssertIs "it has one over another one", the result, 1
   TestAssertThrow "another object cannot get it", "SetTheBehaviorOfAnother", \
         the long id of me, "EE_PARENTSCRIPT_CYCLICOBJECT", _Behavior("behavior")
   TestAssertIs "   and has none", the behavior of _Behavior("another"), empty

   _OpenTheLibraryAgain tFile
   TestAssert "the stack can be opened", there is a stack "library"
   TestAssertIs "it is not found", _Asked("a", "who"), "unhandled"
   dispatch function "whoA" to _Behavior("behavior")
   TestAssertIs "it has one over another one", the result, 1

   set the behavior of _Behavior("behavior") to empty
   set the behavior of _Behavior("another") to _Behavior("behavior")
   TestAssertIs "with no circle all is as it was", \
         _Asked("a", "who") & comma & _Asked("b", "who"), "the behavior,the behavior"
end TestBehaviorsInACircle

private function _Listed
   -- What has the behavior, as the Script Editor asks for it
   local tUses, tKey, tList
   put the revBehaviorUses of _Behavior("behavior") into tUses
   repeat for each key tKey in tUses
      put the short name of tUses[tKey] & return after tList
   end repeat
   sort lines of tList
   delete the last char of tList
   replace return with comma in tList
   return tList
end _Listed

private command _SetScriptOf pCount
   local tNames, tPuts, tAt
   repeat with tAt = 1 to pCount
      put ", sV" & tAt after tNames
      put "if pName is 'sV" & tAt & "' then put pValue into sV" & tAt & "|" after tPuts
   end repeat
   delete char 1 to 2 of tNames
   _SetScript "behavior", "local" && tNames & "|on putIn pName, pValue|" & tPuts & "end putIn|" & \
         "function kept|return sV1 & slash & sV" & pCount & "|end kept|"
end _SetScriptOf

private function _KeptInBoth
   return _Asked("a", "kept") & comma & _Asked("b", "kept")
end _KeptInBoth

private command _KeepInBoth pCount, pA, pB
   dispatch "putIn" to _Button("a") with "sV1", item 1 of pA
   dispatch "putIn" to _Button("a") with "sV" & pCount, item 2 of pA
   dispatch "putIn" to _Button("b") with "sV1", item 1 of pB
   dispatch "putIn" to _Button("b") with "sV" & pCount, item 2 of pB
end _KeepInBoth

on TestBehaviorGetsAnotherId
   -- What has the behavior by its old id keeps it as long as the stack is open
   local tOld
   _SetScriptOf 2
   put the behavior of _Button("a") into tOld
   set the id of _Behavior("behavior") to 5000
   TestAssertIs "the object tells the old id", the behavior of _Button("a"), tOld
   set the behavior of _Button("b") to _Behavior("behavior")
   TestAssertIs "another one tells the new id", the behavior of _Button("b"), \
         "button id 5000 of stack" && quote & "library" & quote
   TestAssertIs "both are listed", _Listed(), "a,b"
   _KeepInBoth 2, "1,2", "3,4"
   TestAssertIs "each has its own variables", _KeptInBoth(), "1/2,3/4"

   _SetScriptOf 200
   TestAssertIs "with another script they are empty", _KeptInBoth(), "/,/"
   _KeepInBoth 200, "5,6", "7,8"
   TestAssertIs "   and can be set", _KeptInBoth(), "5/6,7/8"

   set the preserveVariables to true
   _SetScriptOf 300
   set the preserveVariables to false
   TestAssertIs "with the preserveVariables they stay", _KeptInBoth(), "5/,7/"
   _KeepInBoth 300, "9,10", "11,12"
   TestAssertIs "   and can be set", _KeptInBoth(), "9/10,11/12"
end TestBehaviorGetsAnotherId

on TestBehaviorOfAChangedIdIsDeleted
   _SetScriptOf 2
   set the id of _Behavior("behavior") to 5000
   set the behavior of _Button("b") to _Behavior("behavior")
   _KeepInBoth 2, "1,2", "3,4"
   delete button "behavior" of stack "library"
   TestAssertIs "no object finds it", _KeptInBoth(), "unhandled,unhandled"
end TestBehaviorOfAChangedIdIsDeleted

on TestBehaviorOfAChangedIdIsUsedAndDeleted
   _SetScriptOf 2
   set the id of _Behavior("behavior") to 5000
   set the behavior of _Button("b") to _Behavior("behavior")
   _KeepInBoth 2, "1,2", "3,4"
   set the behavior of _Button("b") to empty
   TestAssertIs "the other one still has it", _KeptInBoth(), "1/2,unhandled"
   delete button "behavior" of stack "library"
   TestAssertIs "no object finds it", _KeptInBoth(), "unhandled,unhandled"
end TestBehaviorOfAChangedIdIsUsedAndDeleted

on TestBehaviorOfAChangedIdGetsABehavior
   _SetScriptOf 1
   _SetScript "another", "function who|return 'another'|end who|"
   set the id of _Behavior("behavior") to 5000
   set the behavior of _Button("b") to _Behavior("behavior")
   set the behavior of _Behavior("behavior") to _Behavior("another")
   TestAssertIs "both find its behavior", _Asked("a", "who") & comma & _Asked("b", "who"), "another,another"
end TestBehaviorOfAChangedIdGetsABehavior

on TestAnotherButtonGetsTheOldId
   -- It is the behavior of what tells that id, as soon as it is the behavior of one more
   local tOld
   _SetScriptOf 200
   put the id of _Behavior("behavior") into tOld
   dispatch "putIn" to _Button("a") with "sV200", 1
   set the id of _Behavior("behavior") to 5000
   set the id of _Behavior("another") to tOld
   TestAssertIs "it still has the first one", _Asked("a", "kept"), "/1"
   _SetScript "another", "local sOne = 'another'|function kept|return sOne|end kept|"
   set the behavior of _Button("b") to _Behavior("another")
   TestAssertIs "both have the other one", _KeptInBoth(), "another,another"
end TestAnotherButtonGetsTheOldId

-- The templateStack is no behavior: it has no name that one could be found by.
-- (This ended LiveCode 9.6.3 too)
command _SetToTheTemplateStack
   set the behavior of button "a" of stack "test" to "the templateStack"
end _SetToTheTemplateStack

on TestTheTemplateStackIsNoBehavior
   local tBefore
   put the behavior of _Button("a") into tBefore
   TestAssertThrow "the templateStack cannot be a behavior", "_SetToTheTemplateStack", \
         the long id of me, "EE_PARENTSCRIPT_BADOBJECT"
   TestAssertIs "   and the object keeps the one that it has", the behavior of _Button("a"), tBefore
end TestTheTemplateStackIsNoBehavior

on TestManyBehaviors
   -- More than the engine's table of them has places at first
   constant kCount = 1200
   local tAt, tWrong
   lock messages
   create invisible stack "other"
   set the defaultStack to "other"
   set the uFunction of stack "other" to "function kept" & return & "return the short name of this me" & return & "end kept"
   repeat with tAt = 1 to kCount
      create button ("b" & tAt)
      set the script of it to the uFunction of stack "other"
      create button ("o" & tAt)
      set the behavior of it to the long id of button ("b" & tAt) of stack "other"
   end repeat
   unlock messages
   repeat with tAt = kCount down to 1
      dispatch function "kept" to button ("o" & tAt) of stack "other"
      if the result is not ("b" & tAt) then add 1 to tWrong
      if tAt mod 3 is 0 then
         set the behavior of button ("o" & tAt) of stack "other" to empty
      else if tAt mod 3 is 1 then
         delete button ("b" & tAt) of stack "other"
      end if
   end repeat
   TestAssertIs "each has its own", tWrong, empty
   repeat with tAt = 1 to kCount
      dispatch function "kept" to button ("o" & tAt) of stack "other"
      if it is not item (tAt mod 3 + 1) of "unhandled,unhandled,handled" then add 1 to tWrong
   end repeat
   TestAssertIs "and those that are left too", tWrong, empty
end TestManyBehaviors
