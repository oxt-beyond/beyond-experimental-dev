script "CoreMultimediaClipText"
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
An audio clip has no text, and holds no cards and no controls. "the text of
audioClip 1" has always given the error that says so. What reads the text
of an object without naming it (put audioClip 1 into x) went on with a text
that was never there, and to ask a clip for its first button took it for a
stack: both ended in a crash.
*/

local sClip

on TestSetup
   local tPath
   create invisible stack "ClipTextTest"
   set the defaultStack to "ClipTextTest"
   put the tempName & ".wav" into tPath
   -- one sample
   put binaryEncode("a4Ia4a4IssIIssa4Is", "RIFF", 38, "WAVE", "fmt ", 16, 1, 1, 8000, 16000, 2, 16, "data", 2, 0) \
         into url ("binfile:" & tPath)
   import audioClip from file tPath
   delete file tPath
   put the long id of audioClip 1 into sClip
end TestSetup

on TestTeardown
   if there is a stack "ClipTextTest" then delete stack "ClipTextTest"
end TestTeardown

private function __Gives pError, pLines
   local tError
   try
      do pLines
   catch tError
   end try
   if tError is empty then
      TestDiagnostic "no error"
      return false
   end if
   TestDiagnostic line 1 of tError
   return TestErrorMatches(tError, pError)
end __Gives

on TestAudioClipHasNoText
   local tLines
   set the defaultStack to "ClipTextTest"
   TestAssertIs "there is one", word 1 of sClip, "audioclip"
   repeat for each line tLines in \
         "get the text of audioClip 1" & return & \
         "put audioClip 1 into tText" & return & \
         "get the number of lines of audioClip 1" & return & \
         "get the length of audioClip 1" & return & \
         "get line 1 of audioClip 1" & return & \
         "get audioClip 1 contains " & quote & "x" & quote & return & \
         "put 1 after audioClip 1" & return & \
         "put 1 into line 1 of audioClip 1" & return & \
         "delete line 1 of audioClip 1" & return & \
         "replace 1 with 2 in audioClip 1" & return & \
         "filter lines of audioClip 1 with 1" & return & \
         "select line 1 of audioClip 1"
      TestAssert tLines, __Gives("EE_OBJECT_GETNOPROP", tLines)
   end repeat
   TestAssertIs "it is still there", the long id of audioClip 1, sClip
end TestAudioClipHasNoText

on TestClipsHoldNoControls
   local tLines, tType
   global gClipTextTest
   set the defaultStack to "ClipTextTest"
   put sClip into gClipTextTest
   repeat for each item tType in "button,field,group,control,card"
      put "global gClipTextTest;get the name of" && tType && "1 of gClipTextTest" into tLines
      TestAssert tType && "of a clip", __Gives("EE_CHUNK_OBJECTNOTCONTAINER", tLines)
      put "global gClipTextTest;put there is a" && tType && "1 of gClipTextTest into gClipTextTest" into tLines
      do tLines
      TestAssertIs "there is a" && tType && "of a clip", gClipTextTest, false
      put sClip into gClipTextTest
      repeat for each item tClip in "AudioClip,VideoClip"
         TestAssert tType && "of the template" & tClip, __Gives("EE_CHUNK_OBJECTNOTCONTAINER", \
               "get the name of" && tType && "1 of the template" & tClip)
      end repeat
   end repeat

   -- What is asked of its stack is given
   create group "background"
   set the backgroundBehavior of group "background" to true
   do "global gClipTextTest;put the short name of background 1 of gClipTextTest into gClipTextTest"
   TestAssertIs "a background", gClipTextTest, "background"
   put sClip into gClipTextTest
   do "global gClipTextTest;put the long id of audioClip 1 of gClipTextTest into gClipTextTest"
   TestAssertIs "a clip", gClipTextTest, sClip
end TestClipsHoldNoControls

/*
The text of a video clip is what its file has. A script can set it, and the
memory for the new text came from another part of the engine's memory manager
than the one that it was given back to. That did no harm with the ones of the
systems, but a memory checker stops there.
*/
on TestVideoClipText
   local tPath, tText, tName
   set the defaultStack to "ClipTextTest"
   set the caseSensitive to true
   put the tempName into tPath
   put "Some bytes" & numToByte(0) & numToByte(255) & "." into tText
   put tText into url ("binfile:" & tPath)
   import videoClip from file tPath
   delete file tPath
   TestAssert "it has what the file had", the text of videoClip 1 is tText

   put "other" into tText
   set the text of videoClip 1 to tText
   TestAssert "a shorter text", the text of videoClip 1 is tText
   set the text of videoClip 1 to empty
   TestAssert "none", the text of videoClip 1 is empty
   put "a" & numToByte(0) & "b" & numToByte(200) into tText
   repeat 16 times
      put tText after tText
   end repeat
   put tText into videoClip 1
   TestAssert "a long one", the text of videoClip 1 is tText
   set the text of videoClip 1 to "a" & numToCodepoint(0x4E2D) & "b"
   TestAssert "a character that a byte cannot have", the text of videoClip 1 is "a?b"

   set the text of videoClip 1 to "last"
   put the short name of videoClip 1 into tName
   create invisible stack "ClipTextTest2"
   copy videoClip 1 of stack "ClipTextTest" to stack "ClipTextTest2"
   TestAssert "a copy has it, too", the text of videoClip tName of stack "ClipTextTest2" is "last"
   set the text of videoClip tName of stack "ClipTextTest2" to "its own"
   TestAssert "and can get another one", the text of videoClip 1 of stack "ClipTextTest" is "last"
   delete stack "ClipTextTest2"
   delete videoClip 1 of stack "ClipTextTest"
   TestAssert "the first can be deleted", there is not a videoClip 1 of stack "ClipTextTest"
end TestVideoClipText
