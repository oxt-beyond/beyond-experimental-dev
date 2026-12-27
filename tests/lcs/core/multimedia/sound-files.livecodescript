script "CoreMultimediaSoundFiles"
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
What an audioClip has of a sound file, and of one that is damaged or was cut off: a
program that writes a sound while it makes it says that it is as long as can be, because
it doesn't know better yet.
*/

local sPath

on TestSetup
   put the tempName & " sound.wav" into sPath
   lock messages
   create invisible stack "Sound Files"
   unlock messages
end TestSetup

on TestTeardown
   lock messages
   play stop
   if there is a stack "Sound Files" then delete stack "Sound Files"
   unlock messages
   if there is a file sPath then delete file sPath
end TestTeardown

private function _Samples pCount
   local tSamples
   repeat with i = 1 to pCount
      put numToByte((i * 37) mod 256) after tSamples
   end repeat
   return tSamples
end _Samples

-- A WAV file with these samples that says that it has pSaid bytes of them
private function _Wave pSamples, pSaid
   return binaryEncode("a4Ia4a4IssIIssa4I", "RIFF", 36 + the number of bytes in pSamples, "WAVE", "fmt ", \
         16, 1, 1, 8000, 16000, 2, 16, "data", pSaid) & pSamples
end _Wave

-- An AIFF file with this chunk in the place of the one with its sound
private function _Aiff pSoundChunk
   return binaryEncode("a4Na4a4NnNnnNN", "FORM", 46 + the number of bytes in pSoundChunk, "AIFF", "COMM", \
         18, 1, 400, 16, 16383 + 12, 8000 * 2 ^ 19, 0) & pSoundChunk
end _Aiff

-- An AU file with these samples that says that they begin at pStart
private function _Au pSamples, pStart
   return binaryEncode("a4NNNNN", ".snd", pStart, the number of bytes in pSamples, 3, 8000, 1) & pSamples
end _Au

-- The size of the clip that there is after this file has been imported, or empty
private function _Imported pFile
   set the defaultStack to "Sound Files"
   put pFile into url ("binfile:" & sPath)
   try
      import audioClip from file sPath
   catch tError
      -- (There is a clip or there is none: that is what is looked at)
   end try
   if there is no audioClip 1 of stack "Sound Files" then return empty
   get the size of audioClip 1 of stack "Sound Files"
   delete audioClip 1 of stack "Sound Files"
   return it
end _Imported

on TestWholeFiles
   TestAssertIs "WAV", _Imported(_Wave(_Samples(400), 400)), 400
   TestAssertIs "AIFF", _Imported(_Aiff(binaryEncode("a4NNN", "SSND", 408, 0, 0) & _Samples(400))), 400
   TestAssertIs "AU", _Imported(_Au(_Samples(400), 24)), 400
   TestAssertIs "none of them", _Imported(_Samples(400)), 400
end TestWholeFiles

-- The samples of the clip that there is after this file has been imported, as WAV files
-- have them
private function _SamplesOf pFile
   local tWave
   set the defaultStack to "Sound Files"
   put pFile into url ("binfile:" & sPath)
   try
      import audioClip from file sPath
   catch tError
      return "no clip"
   end try
   export audioClip 1 of stack "Sound Files" to tWave as wave
   delete audioClip 1 of stack "Sound Files"
   return byte 45 to -1 of tWave
end _SamplesOf

-- Each pair of bytes the other way round
private function _Swapped pSamples
   local tSwapped
   repeat with i = 1 to the number of bytes in pSamples step 2
      put byte i + 1 of pSamples & byte i of pSamples after tSwapped
   end repeat
   return tSwapped
end _Swapped

on TestSamplesOfAFile
   local tSamples
   put _Samples(400) into tSamples
   TestAssert "WAV", _SamplesOf(_Wave(tSamples, 400)) is tSamples
   TestAssert "AIFF", _SamplesOf(_Aiff(binaryEncode("a4NNN", "SSND", 408, 0, 0) & tSamples)) is _Swapped(tSamples)
   TestAssert "AIFF that begins later", \
         _SamplesOf(_Aiff(binaryEncode("a4NNN", "SSND", 408, 100, 0) & tSamples)) is _Swapped(byte 101 to 400 of tSamples)
   TestAssert "AU", _SamplesOf(_Au(tSamples, 24)) is _Swapped(tSamples)
end TestSamplesOfAFile

-- Some programs write what made a sound, and when, before it. That can have an odd number of
-- bytes, and then one more comes after them
on TestWordsBeforeTheSound
   local tWave, tWords
   put _Wave(_Samples(400), 400) into tWave
   repeat for each item tWord in "Four,Seven,Eleven"
      put binaryEncode("a4I", "LIST", the number of bytes in tWord) & tWord into tWords
      if the number of bytes in tWord mod 2 is 1 then
         TestAssert tWord && "without one more", _SamplesOf(byte 1 to 36 of tWave & tWords & byte 37 to -1 of tWave) is _Samples(400)
         put numToByte(0) after tWords
      end if
      TestAssert tWord, _SamplesOf(byte 1 to 36 of tWave & tWords & byte 37 to -1 of tWave) is _Samples(400)
   end repeat
end TestWordsBeforeTheSound

on TestSoundThatIsSaidToBeLonger
   repeat for each item tSaid in "401,2000000,2147483647,4294967295"
      TestAssertIs "WAV of" && tSaid, _Imported(_Wave(_Samples(400), tSaid)), 400
      TestAssertIs "AIFF of" && tSaid, \
            _Imported(_Aiff(binaryEncode("a4NNN", "SSND", max(tSaid, 420), 0, 0) & _Samples(400))), 400
   end repeat
end TestSoundThatIsSaidToBeLonger

on TestSoundThatBeginsBehindTheEnd
   repeat for each item tStart in "425,4000,4294967295"
      TestAssertIs "AU from" && tStart, _Imported(_Au(_Samples(400), tStart)), empty
   end repeat
end TestSoundThatBeginsBehindTheEnd

on TestFileThatWasCutOff
   local tFile
   put _Wave(_Samples(400), 400) into tFile
   TestAssertIs "WAV in its sound", _Imported(byte 1 to 144 of tFile), 100
   TestAssertIs "WAV before its sound", _Imported(byte 1 to 36 of tFile), empty
   TestAssertIs "WAV in its first lines", _Imported(byte 1 to 14 of tFile), empty
   put _Aiff(binaryEncode("a4NNN", "SSND", 408, 0, 0) & _Samples(400)) into tFile
   TestAssertIs "AIFF before its sound", _Imported(byte 1 to 38 of tFile), empty
   TestAssertIs "AIFF in its first lines", _Imported(byte 1 to 14 of tFile), empty
   TestAssertIs "AU in its first lines", _Imported(byte 1 to 14 of _Au(_Samples(400), 24)), empty
end TestFileThatWasCutOff

-- Whether it is an error to play the sound of that file, or from that URL
private function _IsAnErrorToPlay pWhat
   set the defaultStack to "Sound Files"
   try
      play audioClip pWhat
   catch tError
      -- (It is one without words)
      return true
   end try
   return false
end _IsAnErrorToPlay

on TestPlaysNoneThatIsDamaged
   -- (A phone plays the file, and no audioClip)
   TestSkipIf "mobile"
   put _Au(_Samples(400), 4000) into url ("binfile:" & sPath)
   TestAssert "is an error", _IsAnErrorToPlay(sPath)
   TestAssertIs "none plays", the sound, "done"
   TestAssert "from a URL", _IsAnErrorToPlay("binfile:" & sPath)
   TestAssertIs "none plays from it", the sound, "done"
end TestPlaysNoneThatIsDamaged

on TestPlaysFromAURL
   TestSkipIf "mobile"
   -- (As much as is given back to the system at once when it is no longer needed)
   local tSamples
   put _Samples(1000) into tSamples
   repeat 10 times
      put tSamples after tSamples
   end repeat
   repeat for each item tKind in "WAV,AU"
      if tKind is "WAV" then
         put _Wave(tSamples, the number of bytes in tSamples) into url ("binfile:" & sPath)
      else
         put _Au(tSamples, 24) into url ("binfile:" & sPath)
      end if
      TestAssert tKind, not _IsAnErrorToPlay("binfile:" & sPath)
      lock messages
      play stop
      unlock messages
   end repeat
end TestPlaysFromAURL

-- How the stack is kept in a file, and what the clip in it is as a file of its own
private function _Kept
   local tKept
   lock messages
   save stack "Sound Files" as sPath
   unlock messages
   put url ("binfile:" & sPath) into tKept
   export audioClip 1 of stack "Sound Files" to file sPath
   return tKept & url ("binfile:" & sPath)
end _Kept

-- What plays a clip can want its samples in another form
on TestAClipIsTheSameAfterItHasPlayed
   TestSkipIf "mobile"
   local tFile, tBefore
   repeat for each item tKind in "WAV,AIFF,AU,AU of 8 bits,mu-law"
      switch tKind
         case "WAV"
            put _Wave(_Samples(400), 400) into tFile
            break
         case "AIFF"
            put _Aiff(binaryEncode("a4NNN", "SSND", 408, 0, 0) & _Samples(400)) into tFile
            break
         case "AU"
            put _Au(_Samples(400), 24) into tFile
            break
         case "AU of 8 bits"
            put binaryEncode("a4NNNNN", ".snd", 24, 400, 2, 8000, 1) & _Samples(400) into tFile
            break
         default
            put binaryEncode("a4NNNNN", ".snd", 24, 400, 1, 8000, 1) & _Samples(400) into tFile
      end switch
      put tFile into url ("binfile:" & sPath)
      set the defaultStack to "Sound Files"
      import audioClip from file sPath
      put _Kept() into tBefore
      play audioClip 1 of stack "Sound Files"
      wait 60 milliseconds with messages
      lock messages
      play stop
      unlock messages
      TestAssert tKind, _Kept() is tBefore
      delete audioClip 1 of stack "Sound Files"
   end repeat
end TestAClipIsTheSameAfterItHasPlayed
