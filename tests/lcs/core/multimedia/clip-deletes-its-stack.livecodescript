script "CoreMultimedia_ClipDeletesItsStack"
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
A handler of an audio or video clip can delete the stack that the clip is
in. (For a handler of a control or a card that is an error.) The clip was
freed with the stack while its handler ran, and the engine ended, in
LiveCode 9.6.3 nearly always. The clip stays in memory now until its handler
is done.
*/

local sHandlers
global gClipSaid, gClipGot, gClipDo

private function ImportedClip pKind
   local tFile
   put the tempName & ".wav" into tFile
   -- (a sound of one sample; a video clip takes any file)
   put binaryEncode("a4Ia4a4IssIIssa4Is", "RIFF", 38, "WAVE", "fmt ", \
         16, 1, 1, 8000, 16000, 2, 16, "data", 2, 0) into url ("binfile:" & tFile)
   do "import" && pKind && "from file tFile"
   delete file tFile
   do "put the long id of last" && pKind && "into tFile"
   return tFile
end ImportedClip

-- A handler "said" of each kind that has pLines
private function Handlers pLines
   local tType, tHandlers
   repeat for each item tType in "on,getProp,setProp,function"
      put tType && "said p" & return & "global gClipSaid, gClipGot, gClipDo" & return & pLines \
            & return & "end said" & return after tHandlers
   end repeat
   return tHandlers
end Handlers

private function DeletesTheStack
   return "if there is a stack " & quote & "ClipOwner" & quote & " then delete stack " & quote & "ClipOwner" & quote
end DeletesTheStack

private command MakeStacks
   create invisible stack "ClipOther"
   set the defaultStack to "ClipOther"
   create button "Behavior"
   create invisible stack "ClipOwner"
   set the defaultStack to "ClipOwner"
   create button "Another"
   put empty into gClipSaid
   put empty into gClipGot
end MakeStacks

private command DeleteStacks
   local tName
   repeat for each item tName in "ClipOwner,ClipOther"
      if there is a stack tName then delete stack tName
   end repeat
end DeleteStacks

on TestTeardown
   DeleteStacks
end TestTeardown

-- Have the handler run, in the way that pHow says
private command Tell pHow, pObject
   local tError
   try
      switch pHow
         case "getProp"
            put the said of pObject into gClipGot
            break
         case "setProp"
            set the said of pObject to 4
            break
         case "function"
            put value("said(1)", pObject) into gClipGot
            break
         case "send"
            send "said 1" to pObject
            break
         case "dispatch"
            dispatch "said" to pObject with 1
            break
      end switch
   catch tError
      put "error" && line 1 of tError into gClipGot
   end try
end Tell

on TestDeletesItsStack
   local tKind, tWhere, tHow, tEnd, tClip, tLines, tCase, tSaid, tGot
   repeat for each item tKind in "audioClip,videoClip"
      repeat for each item tWhere in "its script,front,back,its behavior,its script and its behavior,its script and its stack"
         repeat for each item tHow in "getProp,setProp,function,send,dispatch"
            repeat for each item tEnd in "return 5,pass said,throw " & quote & "mine" & quote
               MakeStacks
               put ImportedClip(tKind) into tClip
               put "put gClipSaid & 1 into gClipSaid" & return & DeletesTheStack() & return \
                     & "put gClipSaid & 2 into gClipSaid" & return \
                     & "put gClipSaid & 3 into gClipSaid" & return & tEnd into tLines
               if tWhere is "its behavior" then
                  set the script of button "Behavior" of stack "ClipOther" to Handlers(tLines)
               else
                  set the script of tClip to Handlers(tLines)
               end if
               put "123" into tSaid
               put empty into tGot
               switch tWhere
                  case "front"
                     insert the script of tClip into front
                     break
                  case "back"
                     insert the script of tClip into back
                     break
                  case "its script and its behavior"
                     -- It goes on to the behavior's, although the clip is gone
                     set the script of button "Behavior" of stack "ClipOther" to \
                           Handlers("put gClipSaid & 7 into gClipSaid" & return & "put gClipSaid & 8 into gClipSaid")
                     if tEnd is "pass said" then put "12378" into tSaid
                     break
                  case "its script and its stack"
                     -- It does not go on to the stack's, which is gone, too
                     set the script of stack "ClipOwner" to Handlers("put gClipSaid & 9 into gClipSaid")
                     break
               end switch
               if tWhere contains "its behavior" then
                  set the behavior of tClip to the long id of button "Behavior" of stack "ClipOther"
               end if
               if tEnd is "return 5" and tHow is among the items of "getProp,function" then
                  put 5 into tGot
               else if tEnd begins with "throw" and not (tWhere is "front" and tHow is "dispatch") then
                  put "error mine" into tGot
               end if

               Tell tHow, tClip
               put tKind & "," && tHow & "," && tWhere & "," && word 1 of tEnd & ":" into tCase
               TestAssertIs tCase && "all of the handler ran", gClipSaid, tSaid
               TestAssertIs tCase && "what it gave", gClipGot, tGot
               TestAssert tCase && "the stack is gone", there is no stack "ClipOwner"
               DeleteStacks
            end repeat
         end repeat
      end repeat
   end repeat
end TestDeletesItsStack

/*
What a handler can still do when it has deleted the stack of its clip. "me" is
the clip, which is nowhere: it has what the engine knows of it, no property of
its own (uProp), and no message comes to it. So "dispatch" gives "unhandled";
it ended the engine.
*/
on TestTheRestOfTheHandler
   local tKind, tHow, tCase, tClip, tLines, tExpected
   repeat for each item tKind in "audioClip,videoClip"
      repeat for each item tHow in "getProp,send,dispatch"
         repeat for each line tCase in \
               "dispatch 'other' to me; put it into gClipSaid / unhandled" & return & \
               "dispatch 'other'; put it into gClipSaid / unhandled" & return & \
               "dispatch 'own' to me with 1; put it into gClipSaid / unhandled" & return & \
               "dispatch function 'own' to me with 1; put it into gClipSaid / unhandled" & return & \
               "put own(1) into gClipSaid / 2" & return & \
               "put the short name of me into gClipSaid / Mine" & return & \
               "set the name of me to 'Yours'; put the short name of me into gClipSaid / Yours" & return & \
               "set the uProp of me to 5; put the uProp of me into gClipSaid / " & return & \
               "put the short name of the defaultStack into gClipSaid / ClipOther" & return & \
               "put the short name of this stack into gClipSaid / ClipOther" & return & \
               "wait 1 millisecond with messages; put 'waited' into gClipSaid / waited" & return & \
               "create invisible stack 'ClipOwner'; put the number of audioClips of stack 'ClipOwner' into gClipSaid / 0" & return & \
               "send 'other' to me / error 573" & return & \
               "other / error 573" & return & \
               "put other(1) into gClipSaid / error 219" & return & \
               "delete me / error 347" & return & \
               "insert the script of me into front / error 265" & return & \
               "insert the script of me into back / error 265" & return & \
               "put the frontScripts & the backScripts contains word 1 of the name of me into gClipSaid / false" & return & \
               "put the name of the target into gClipSaid / error 92"
            MakeStacks
            put ImportedClip(tKind) into tClip
            set the itemDelimiter to "/"
            put word 1 to -1 of item 1 of tCase into tLines
            put word 1 to -1 of item 2 of tCase into tExpected
            set the itemDelimiter to comma
            replace "'" with quote in tLines
            replace "; " with return in tLines
            set the script of tClip to "function own p" & return & "return p + 1" & return & "end own" & return & \
                  Handlers(DeletesTheStack() & return & "if there is a stack " & quote & "ClipOwner" & quote & " then throw " & quote & "still there" & quote & return & tLines)
            set the name of tClip to "Mine"

            Tell tHow, tClip
            if gClipGot begins with "error" then put item 1 of gClipGot into gClipSaid
            replace return with "; " in tLines
            TestAssertIs tKind & "," && tHow & ":" && tLines, gClipSaid, tExpected
            DeleteStacks
         end repeat
      end repeat
   end repeat
end TestTheRestOfTheHandler
