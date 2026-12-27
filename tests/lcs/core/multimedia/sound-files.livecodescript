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

on TestSoundThatIsSaidToBeLonger
   repeat for each item tSaid in "401,2000000,2147483647,4294967295"
      TestAssertIs "WAV of" && tSaid, _Imported(_Wave(_Samples(400), tSaid)), 400
      -- (With the four bytes before it that a clip has of an AIFF file)
      TestAssertIs "AIFF of" && tSaid, \
            _Imported(_Aiff(binaryEncode("a4NNN", "SSND", max(tSaid, 420), 0, 0) & _Samples(400))), 404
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

on TestPlaysNoneThatIsDamaged
   -- (A phone plays the file, and no audioClip)
   TestSkipIf "mobile"
   put _Au(_Samples(400), 4000) into url ("binfile:" & sPath)
   -- (That it cannot be read is an error, which has no words)
   local tIsAnError
   put false into tIsAnError
   try
      play audioClip sPath
   catch tError
      put true into tIsAnError
   end try
   TestAssert "is an error", tIsAnError
   TestAssertIs "none plays", the sound, "done"
end TestPlaysNoneThatIsDamaged
