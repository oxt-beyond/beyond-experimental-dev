script "CoreMultimediaPlayingClips"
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
The clip that plays: what the sound says, which stack hears that it has
stopped, and what comes of it when the clip or that stack goes first.

One clip plays at a time, for the stack that was the default one when it
began. Where there is nothing to play a sound on, a clip is done as soon as it
has begun, and playStopped comes when it would have ended: the tests that need
one that plays skip what they test there.

On a Mac playStopped never comes, as in LiveCode 9.6.3: the system tells
the engine that the sound has finished, or that "play stop" has stopped it, and
no clip plays any more when the message is to be sent.
*/

constant kOne = "Playing one"
constant kTwo = "Playing two"
constant kSeconds = 0.4
-- (A web page asks its site for a clip that is not there, but not for one with
-- the path of a file)
constant kNoFile = "/there/is/no such clip.wav"

global gPlayingLog

on TestSetup
   -- (A phone plays a sound's file, and no audioClip)
   TestSkipIf "mobile"
   put empty into gPlayingLog
   _MakeStack kOne
   _MakeStack kTwo
   _MakeClip kOne, "first"
   _MakeClip kOne, "second"
   _MakeClip kTwo, "third"
end TestSetup

on TestTeardown
   local tName
   lock messages
   play stop
   repeat for each item tName in kOne & comma & kTwo
      if there is a stack tName then delete stack tName
   end repeat
   unlock messages
end TestTeardown

-- A stack that writes down each playStopped it gets
private command _MakeStack pName
   create invisible stack pName
   set the script of stack pName to "global gPlayingLog" & return & \
         "on playStopped pClip" & return & \
         "put the short name of this stack & " & quote & ":" & quote & " && pClip & return after gPlayingLog" & return & \
         "end playStopped"
end _MakeStack

-- What pStack does with a clip that has stopped, besides that
private command _WhenStopped pStack, pStatement
   local tScript
   put the script of stack pStack into tScript
   put pStatement & return before the last line of tScript
   set the script of stack pStack to tScript
end _WhenStopped

-- A WAV file of silence: 8000 Hz, 16 bits, mono
private function _Silence pSeconds
   local tSize, tZeros
   put 16000 * pSeconds into tSize
   put numToByte(0) into tZeros
   repeat until the number of bytes in tZeros >= tSize
      put tZeros after tZeros
   end repeat
   return binaryEncode("a4Ia4a4IssIIssa4I", "RIFF", 36 + tSize, "WAVE", "fmt ", \
         16, 1, 1, 8000, 16000, 2, 16, "data", tSize) & byte 1 to tSize of tZeros
end _Silence

private function _SilentFile
   local tPath
   put the tempName & " silence.wav" into tPath
   put _Silence(kSeconds) into url ("binfile:" & tPath)
   return tPath
end _SilentFile

private command _MakeClip pStack, pName
   local tPath
   put _SilentFile() into tPath
   set the defaultStack to pStack
   import audioClip from file tPath
   set the name of the last audioClip to pName
   delete file tPath
end _MakeClip

private function _Heard
   local tLog
   put gPlayingLog into tLog
   put empty into gPlayingLog
   if the last char of tLog is return then delete the last char of tLog
   replace return with "; " in tLog
   return tLog
end _Heard

private function _Playing pName
   return "audioclip" && quote & pName & quote
end _Playing

-- Whether a clip can be heard here
private function _CanPlay
   local tCanPlay
   play audioClip "first" of stack kOne looping
   put the sound is not "done" into tCanPlay
   lock messages
   play stop
   unlock messages
   if not tCanPlay then
      -- The playStopped of that clip is still to come
      get _HeardWithin(3)
   end if
   put empty into gPlayingLog
   return tCanPlay
end _CanPlay

-- Whether a stack hears that a clip has stopped
private function _CanHear
   return the platform is not "MacOS"
end _CanHear

-- What is to be heard: pText where a stack hears it
private function _Told pText
   if _CanHear() then return pText
   return empty
end _Told

-- What has been heard once there is something, for pSeconds at most
private function _HeardWithin pSeconds
   local tEnd
   put the milliseconds + pSeconds * 1000 into tEnd
   repeat until gPlayingLog is not empty or the milliseconds > tEnd
      wait 10 milliseconds with messages
      if the sound is "done" and not _CanHear() then
         wait 200 milliseconds with messages
         exit repeat
      end if
   end repeat
   return _Heard()
end _HeardWithin

on TestAClipEnds
   set the defaultStack to kOne
   TestAssertIs "none plays", the sound, "done"
   play audioClip "first"
   TestAssertIs "its stack hears that it has stopped", _HeardWithin(10), _Told(kOne & ": first")
   TestAssertIs "it plays no more", the sound, "done"
   wait 100 milliseconds with messages
   TestAssertIs "it has stopped once", _Heard(), empty
end TestAClipEnds

on TestTheClipThatPlays
   set the defaultStack to kOne
   if not _CanPlay() then
      TestSkip "the clip that plays", "there is nothing to play a sound on"
      exit TestTheClipThatPlays
   end if
   play audioClip "first"
   TestAssertIs "it plays", the sound, _Playing("first")
   TestAssertIs "it plays: nothing has stopped", _Heard(), empty
   -- (The user of a Mac may have turned the sound off)
   if the platform is not "MacOS" then TestAssert "it plays: it has a loudness", the playLoudness > 0
   play audioClip "second"
   TestAssertIs "another stops it", _Heard(), _Told(kOne & ": first")
   TestAssertIs "another plays", the sound, _Playing("second")
   play stop
   TestAssertIs "play stop stops it", _Heard(), _Told(kOne & ": second")
   TestAssertIs "play stop: none plays", the sound, "done"
   play stop
   TestAssertIs "play stop with none that plays", _Heard(), empty
   wait (kSeconds * 1000 + 300) milliseconds with messages
   TestAssertIs "none of them stops again", _Heard(), empty
end TestTheClipThatPlays

on TestTheStackThatHearsOfIt
   set the defaultStack to kOne
   if not _CanHear() then
      TestSkip "the stack that hears of it", "no stack hears of it here"
      exit TestTheStackThatHearsOfIt
   end if
   if not _CanPlay() then
      TestSkip "the stack that hears of it", "there is nothing to play a sound on"
      exit TestTheStackThatHearsOfIt
   end if
   set the defaultStack to kTwo
   play audioClip "first" of stack kOne
   set the defaultStack to kOne
   TestAssertIs "it plays", the sound, _Playing("first")
   play stop
   TestAssertIs "it is the default stack of when it began", _Heard(), _Told(kTwo & ": first")
   play audioClip "third" of stack kTwo
   play audioClip "first"
   TestAssertIs "also when another stops it", _Heard(), _Told(kOne & ": third")
   play stop
   TestAssertIs "and the next has its own", _Heard(), _Told(kOne & ": first")
end TestTheStackThatHearsOfIt

on TestALoopingClip
   set the defaultStack to kOne
   if not _CanPlay() then
      TestSkip "a looping clip", "there is nothing to play a sound on"
      exit TestALoopingClip
   end if
   play audioClip "first" looping
   wait (kSeconds * 1000 * 3) milliseconds with messages
   TestAssertIs "it goes on", the sound, _Playing("first")
   TestAssertIs "it goes on: it has not stopped", _Heard(), empty
   play audioClip "second"
   TestAssertIs "another stops it", _Heard(), _Told(kOne & ": first")
   TestAssertIs "the other ends", _HeardWithin(10), _Told(kOne & ": second")
end TestALoopingClip

-- `the playLoudness` is the computer's own on a Mac and a phone, and Windows keeps one for
-- each program
on TestThePlayLoudness
   TestSkipIfNot "platform", "Linux,HTML5"
   local tWas
   put the playLoudness into tWas
   TestAssertIs "at the start", tWas, 100
   repeat for each item tLoudness in "40,0,100"
      set the playLoudness to tLoudness
      TestAssertIs "set to" && tLoudness, the playLoudness, tLoudness
      play audioClip "first" of stack kOne looping
      TestAssertIs "set to" && tLoudness && "while a clip plays", the playLoudness, tLoudness
      set the playLoudness to 70
      TestAssertIs "changed while a clip plays", the playLoudness, 70
      play stop
      TestAssertIs "changed, after it", the playLoudness, 70
   end repeat
   set the playLoudness to tWas
   TestAssertIs "a clip's own", the playLoudness of audioClip "first" of stack kOne, 100
end TestThePlayLoudness

on TestAStoppedClipIsDeletedByItsStack
   local tCanPlay
   set the defaultStack to kOne
   if not _CanHear() then
      TestSkip "a stopped clip that its stack deletes", "no stack hears of it here"
      exit TestAStoppedClipIsDeletedByItsStack
   end if
   put _CanPlay() into tCanPlay
   _WhenStopped kOne, "delete audioClip pClip"
   play audioClip "first"
   TestAssertIs "it ends", _HeardWithin(10), _Told(kOne & ": first")
   TestAssertIs "it ends: the clips that are left", the number of audioClips of stack kOne, 1
   if not tCanPlay then
      TestSkip "a stopped clip that its stack deletes", "there is nothing to play a sound on"
      exit TestAStoppedClipIsDeletedByItsStack
   end if
   
   _MakeClip kOne, "first"
   play audioClip "first"
   play stop
   TestAssertIs "play stop", _Heard(), _Told(kOne & ": first")
   TestAssertIs "play stop: the clips that are left", the number of audioClips of stack kOne, 1
   TestAssertIs "play stop: none plays", the sound, "done"
   
   _MakeClip kOne, "first"
   play audioClip "first"
   play audioClip "second"
   TestAssertIs "another plays", _Heard(), _Told(kOne & ": first")
   TestAssertIs "another plays: the clips that are left", the number of audioClips of stack kOne, 1
   TestAssertIs "another plays: it is the other", the sound, _Playing("second")
end TestAStoppedClipIsDeletedByItsStack

on TestTheNextClipFromPlayStopped
   set the defaultStack to kOne
   if not _CanHear() then
      TestSkip "a clip that is played when another has stopped", "no stack hears of it here"
      exit TestTheNextClipFromPlayStopped
   end if
   if not _CanPlay() then
      TestSkip "a clip that is played when another has stopped", "there is nothing to play a sound on"
      exit TestTheNextClipFromPlayStopped
   end if
   _WhenStopped kOne, "if pClip is" && quote & "first" & quote && "then play audioClip" && quote & "second" & quote
   play audioClip "first"
   play stop
   TestAssertIs "the first has stopped", _Heard(), _Told(kOne & ": first")
   TestAssertIs "the next one plays", the sound, _Playing("second")
   TestAssertIs "the next one ends", _HeardWithin(10), _Told(kOne & ": second")
end TestTheNextClipFromPlayStopped

on TestAClipIsDeletedWhileItPlays
   set the defaultStack to kOne
   if not _CanPlay() then
      TestSkip "a clip that is deleted while it plays", "there is nothing to play a sound on"
      exit TestAClipIsDeletedWhileItPlays
   end if
   play audioClip "first"
   delete audioClip "first"
   wait 20 milliseconds with messages
   TestAssertIs "it plays no more", the sound, "done"
   wait (kSeconds * 1000 + 300) milliseconds with messages
   TestAssertIs "nobody hears of it", _Heard(), empty
   play audioClip "second"
   TestAssertIs "the next one plays", the sound, _Playing("second")
   TestAssertIs "the next one ends", _HeardWithin(10), _Told(kOne & ": second")
end TestAClipIsDeletedWhileItPlays

-- The stack that a deleted clip had played for was still told of the next clip's
-- end. Without that stack, that was a crash
on TestAStackIsDeletedAfterTheClipItHeardOf
   set the defaultStack to kOne
   if not _CanPlay() then
      TestSkip "a stack that is deleted after the clip that played for it", "there is nothing to play a sound on"
      exit TestAStackIsDeletedAfterTheClipItHeardOf
   end if
   play audioClip "first"
   delete audioClip "first"
   wait 20 milliseconds with messages
   set the defaultStack to kTwo
   delete stack kOne
   wait 20 milliseconds with messages
   play audioClip "third"
   TestAssertIs "the next one plays", the sound, _Playing("third")
   TestAssertIs "its own stack hears of its end", _HeardWithin(10), _Told(kTwo & ": third")
   TestAssertIs "none plays", the sound, "done"
end TestAStackIsDeletedAfterTheClipItHeardOf

on TestAStackIsDeletedWhileItsClipPlays
   set the defaultStack to kOne
   if not _CanPlay() then
      TestSkip "a stack that is deleted while its clip plays", "there is nothing to play a sound on"
      exit TestAStackIsDeletedWhileItsClipPlays
   end if
   play audioClip "third" of stack kTwo
   delete stack kTwo
   wait 20 milliseconds with messages
   TestAssertIs "none plays", the sound, "done"
   play audioClip "first"
   TestAssertIs "the next one ends", _HeardWithin(10), _Told(kOne & ": first")
end TestAStackIsDeletedWhileItsClipPlays

-- The clip before stops first, and the stack that hears of it deletes the one
-- with the clip that is to play
on TestTheStackOfTheNextClipIsDeleted
   local tResult
   set the defaultStack to kOne
   if not _CanHear() then
      TestSkip "a stack that is deleted before its clip plays", "no stack hears of it here"
      exit TestTheStackOfTheNextClipIsDeleted
   end if
   if not _CanPlay() then
      TestSkip "a stack that is deleted before its clip plays", "there is nothing to play a sound on"
      exit TestTheStackOfTheNextClipIsDeleted
   end if
   _WhenStopped kOne, "delete stack" && quote & kTwo & quote
   set the name of audioClip "third" of stack kTwo to kNoFile
   play audioClip "first"
   play audioClip kNoFile of stack kTwo
   put the result into tResult
   TestAssertIs "it hears of the clip before", _Heard(), _Told(kOne & ": first")
   TestAssert "the other stack is gone", there is no stack kTwo
   TestAssertIs "its clip is not found", tResult, "no data in audioClip"
   TestAssertIs "none plays", the sound, "done"
   play audioClip "second"
   TestAssertIs "the next one ends", _HeardWithin(10), _Told(kOne & ": second")
end TestTheStackOfTheNextClipIsDeleted

-- The clip plays for the default stack then, whichever that is
on TestTheStackThatHearsOfItIsDeleted
   set the defaultStack to kOne
   if not _CanPlay() then
      TestSkip "a clip whose stack is deleted", "there is nothing to play a sound on"
      exit TestTheStackThatHearsOfItIsDeleted
   end if
   set the defaultStack to kTwo
   play audioClip "first" of stack kOne
   set the defaultStack to kOne
   delete stack kTwo
   wait 20 milliseconds with messages
   TestAssertIs "it goes on", the sound, _Playing("first")
   TestAssertIs "another stack hears of its end", _HeardWithin(10), _Told(kOne & ": first")
   TestAssertIs "it has ended", the sound, "done"
end TestTheStackThatHearsOfItIsDeleted

on TestAFile
   local tPath, tName, tThere
   set the defaultStack to kOne
   put _SilentFile() into tPath
   set the itemDelimiter to slash
   put the last item of tPath into tName
   play audioClip tPath
   put there is an audioClip tName into tThere
   TestAssertIs "it is in no stack", the number of audioClips of stack kOne, 2
   TestAssertIs "its end has its name", _HeardWithin(10), _Told(kOne & ":" && tName)
   TestAssert "and it is gone then", there is no audioClip tName
   if not _CanPlay() then
      TestSkip "a file that plays", "there is nothing to play a sound on"
   else
      TestAssert "while it plays it is there by its name", tThere
      play audioClip tPath
      TestAssertIs "it plays", the sound, _Playing(tName)
      play stop
      TestAssertIs "play stop stops it", _Heard(), _Told(kOne & ":" && tName)
      TestAssert "play stop: it is gone", there is no audioClip tName
   end if
   delete file tPath
end TestAFile

on TestNoClipAndNoFile
   local tResult
   set the defaultStack to kOne
   play audioClip kNoFile
   put the result into tResult
   TestAssertIs "neither a clip nor a file", tResult, "no data in audioClip"
   TestAssertIs "neither a clip nor a file: none plays", the sound, "done"
   TestAssertIs "neither a clip nor a file: none has stopped", _Heard(), empty
end TestNoClipAndNoFile
