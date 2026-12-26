script "CoreExecutionObjectDeletion"
/*
Copyright (C) 2016 LiveCode Ltd.

This file is part of LiveCode.

LiveCode is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

LiveCode is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with LiveCode.  If not see <http://www.gnu.org/licenses/>.  */


on TestSetup
   create stack "test"
end TestSetup

on TestDeleteLibrary
   start using stack "test"
   delete stack "test"
   TestAssert "Delete library stack", "test" is not among the lines of the stacksInUse
end TestDeleteLibrary

on TestDeleteFrontScript
   local tID
   put the long id of stack "test" into tID
   insert the script of stack "test" into front
   delete stack "test"
   TestAssert "Delete front script", tID is not among the lines of the frontScripts
end TestDeleteFrontScript

on TestDeleteBackScripts
   local tID
   put the long id of stack "test" into tID
   insert the script of stack "test" into back
   delete stack "test"
   TestAssert "Delete back scripts", tID is not among the lines of the backScripts
end TestDeleteBackScripts

-- A clip stayed in the list when it was deleted, and the next message crashed
-- the engine (in LiveCode 9.6.3 too)
on TestDeleteClipsInFrontAndBack
   local tFile, tKind, tWhere, tID, tCount
   put the temporary folder & "/oxt-deleted-clip-test.wav" into tFile
   put binaryEncode("a4Ia4a4IssIIssa4Is", "RIFF", 38, "WAVE", "fmt ", \
         16, 1, 1, 8000, 16000, 2, 16, "data", 2, 0) into url ("binfile:" & tFile)
   set the defaultStack to "test"
   repeat for each item tKind in "audioClip,videoClip"
      repeat for each item tWhere in "front,back"
         do "import" && tKind && "from file tFile"
         do "put the long id of last" && tKind && "into tID"
         set the script of tID to "on _ClipMessage" & return & "end _ClipMessage"
         do "insert the script of tID into" && tWhere
         do "put the number of lines of the" && tWhere & "Scripts into tCount"
         TestAssert tKind && "in" && tWhere, tID is among the lines of the frontScripts or tID is among the lines of the backScripts
         delete tID
         TestAssert tKind && "in" && tWhere & ": is gone", there is not a tID
         TestAssert tKind && "in" && tWhere & ": its script too", \
               tID is not among the lines of the frontScripts and tID is not among the lines of the backScripts
         -- (this goes along all that is in front and back)
         send "_ClipMessage" to this card of stack "test" in 0 milliseconds
         wait 10 milliseconds with messages
         do "put tCount - the number of lines of the" && tWhere & "Scripts into tCount"
         TestAssert tKind && "in" && tWhere & ": the others are still there", tCount is 1
      end repeat
   end repeat
   delete file tFile
end TestDeleteClipsInFrontAndBack

private function _ClipsOf pStack, pKind
   local tNames, tCount
   if there is not a stack pStack then return "no stack"
   do "put the number of" && pKind & "s of stack pStack into tCount"
   repeat with tClip = 1 to tCount
      do "put the short name of" && pKind && tClip && "of stack pStack & space after tNames"
   end repeat
   return char 1 to -2 of tNames
end _ClipsOf

-- Does pAction, with a handler of pMessage that does pScript, and says how often that
-- came and which clips are left. There are two in the stack "clips", and none in "other"
private command _CheckClips pKind, pMessage, pScript, pAction, pExpected
   local tFile, tName
   global gClipMessages
   put the temporary folder & "/oxt-deleted-clip-test.wav" into tFile
   put binaryEncode("a4Ia4a4IssIIssa4Is", "RIFF", 38, "WAVE", "fmt ", \
         16, 1, 1, 8000, 16000, 2, 16, "data", 2, 0) into url ("binfile:" & tFile)
   repeat for each item tName in "clips,other,handlers"
      if there is a stack tName then delete stack tName
      create invisible stack tName
   end repeat
   set the defaultStack to "clips"
   repeat for each item tName in "one,two"
      do "import" && pKind && "from file tFile"
      do "set the name of last" && pKind && "to tName"
   end repeat
   delete file tFile

   put 0 into gClipMessages
   set the script of stack "handlers" to "on" && pMessage & pKind & return & \
         "global gClipMessages" & return & "add 1 to gClipMessages" & return & \
         pScript & return & "end" && pMessage & pKind
   insert the script of stack "handlers" into back
   try
      do pAction
   catch tError
      TestDiagnostic pAction & ":" && line 1 of tError
   end try
   remove the script of stack "handlers" from back
   wait 0 with messages
   TestAssertIs pAction & ", on" && pMessage & pKind & ":" && pScript, \
         gClipMessages & ":" && _ClipsOf("clips", pKind) & "/" & _ClipsOf("other", pKind), pExpected

   repeat for each item tName in "clips,other,handlers"
      if there is a stack tName then delete stack tName
   end repeat
end _CheckClips

-- A handler may delete the clip that its message is about, too (it then got the message
-- again, up to the recursionLimit), or one of the stacks
on TestDeleteClipsInHandlers
   local tKind, tClip, tToOther
   repeat for each item tKind in "audioClip,videoClip"
      put tKind && quote & "one" & quote && "of stack" && quote & "clips" & quote into tClip
      put "to stack" && quote & "other" & quote into tToOther
      _CheckClips tKind, "delete", "delete the target", "delete" && tClip, "1: two/"
      _CheckClips tKind, "delete", "delete the owner of the target", "delete" && tClip, "1: no stack/"
      _CheckClips tKind, "delete", "delete the target", "cut" && tClip && tToOther, "2: two/"
      _CheckClips tKind, "delete", "delete the owner of the target", "cut" && tClip && tToOther, "1: no stack/"
      _CheckClips tKind, "delete", "delete stack" && quote & "other" & quote, "cut" && tClip && tToOther, "1: two/no stack"
      _CheckClips tKind, "new", "delete the target", "cut" && tClip && tToOther, "1: two/"
      _CheckClips tKind, "new", "delete the target", "copy" && tClip && tToOther, "1: one two/"
      _CheckClips tKind, "new", "delete" && tClip, "copy" && tClip && tToOther, "1: two/one"
      _CheckClips tKind, "new", "delete the owner of the target", \
            "copy" && tClip && "and last" && tKind && "of stack" && quote & "clips" & quote && tToOther, "1: one two/no stack"
   end repeat
end TestDeleteClipsInHandlers

on TestDeleteObjectWithPendingMessage
   local tID
   put the long id of stack "test" into tID
   send "TestMessage" to stack "test" in 10 seconds
   delete stack "test"
   TestAssert "Delete object with pending message", tID is not in the pendingMessages
end TestDeleteObjectWithPendingMessage

on TestDeleteObjectInNestedGroup
   set the defaultStack to "test"
   create group "test1"
   create group "test2" in group "test1"
   create button "test" in group "test2"
   set the script of button "test" to \
         "on DeleteIt" & return & \
         "DeleteGroup" & return & \
         "end DeleteIt"
   set the script of stack "test" to \
         "on DeleteGroup" & return & \
         "delete group "& quote & "test1" & quote & return & \
         "end DeleteGroup"
   TestAssertThrow "Delete object executing script in nested group", \ 
      "DeleteIt", the long id of button "test" of stack "test", \
      "EE_OBJECT_CANTREMOVE"
end TestDeleteObjectInNestedGroup

on TestDeleteThisCard
   set the defaultStack to "test"
   create group "test"
   create button "test" in group "test"
   set the script of button "test" to \
         "on DeleteIt" & return & \
         "delete this card" & return & \
         "end DeleteIt"
   TestAssertThrow "Delete card from button on card", "DeleteIt", \ 
      the long id of button "test" of stack "test", "EE_OBJECT_CANTREMOVE"
   
   set the sharedBehavior of group "test" to true
   dispatch "DeleteIt" to button "test"
   TestAssert "Delete card from button in shared group on card", there is not a button "test" of card 1 of stack "test"
end TestDeleteThisCard

on TestDeleteStackWithCantDelete
   set the cantDelete of stack "test" to true
   TestAssertThrow "Delete stack with cantDelete", "__TestDeleteStack", \ 
      the long id me, "EE_OBJECT_CANTREMOVE"
   set the cantDelete of stack "test" to false
end TestDeleteStackWithCantDelete

on TestDeleteSubstackWithCantDelete
   create stack "test substack"
   set the mainstack of stack "test substack" to "test"
   set the cantDelete of stack "test substack" to true
   delete stack "test"
   TestAssert "Delete stack with cantDelete substack", true
end TestDeleteSubstackWithCantDelete

on TestDeleteObjectInBehaviorOfNonTarget
   create button "behavior"
   set the script of button "behavior" to \
         "on DeleteIt" & return & \
         "delete stack "& quote & "lib" & quote  & return & \
         "end DeleteIt"
   create stack "lib"
   set the behavior of stack "lib" to the long id of button "behavior"
   start using stack "lib"
   TestAssertThrow "Delete object from its behavior when not target", \ 
      "DeleteIt", the long id of stack "test", "EE_OBJECT_CANTREMOVE"
end TestDeleteObjectInBehaviorOfNonTarget


on __TestDeleteStack
      delete stack "test"
end __TestDeleteStack

on TestDeleteObjectWithBreakpoint
   create stack "crash test"
   set the script of stack "crash test" to \
         "on Foo" & return & return & "get it" & return & "end Foo"
   create stack "delete"
   set the script of stack "delete" to \
         "on Foo" & return & "delete stack " & quote & "crash test" & quote & return & "get it" & return & "end Foo"
   set the breakpoints to \
         the long id of stack "crash test",3 & return & \
         the long id of stack "delete",3 
   send "Foo" to stack "delete" in 0
   wait 0 with messages
   TestAssert "Delete object with breakpoint", true
end TestDeleteObjectWithBreakpoint

on TestTeardown
   if there is a stack "test" then
      delete stack "test"
   end if
end TestTeardown
