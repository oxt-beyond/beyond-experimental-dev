script "CoreMultimediaNoMemoryClips"
-- The stack that clips-without-memory.livecodescript starts, in an engine that can have little
-- memory. Each step works with a clip of eight megabytes, once when there is not enough memory
-- and once when there is: a line for each goes into the file that OXT_NO_MEMORY_LOG names.
local sLog, sFill, sPiece, sFile, sDigest

on startUp
   local tStep
   put $OXT_NO_MEMORY_LOG into sLog
   set the errorMode to "stderr"
   _log "started"
   put numToByte(65) into sPiece
   repeat until the number of bytes of sPiece is 16777216
      put sPiece after sPiece
   end repeat

   -- (a WAVE file of eight million samples with 8 bits)
   put the tempName into sFile
   put "RIFF" & binaryEncode("i", 8388644) & "WAVEfmt " & binaryEncode("issiiss", 16, 1, 1, 8000, 8000, 1, 8) & \
         "data" & binaryEncode("i", 8388608) & byte 1 to 8388608 of sPiece into url ("binfile:" & sFile)
   put md5Digest(url ("binfile:" & sFile)) into sDigest
   repeat for each item tStep in "sound,film,filmText,export"
      _tryStep tStep
   end repeat
   delete file sFile
   _log "done"
   quit 0
end startUp

private command _tryStep pStep
   local tError, tGot, tTold, tSame, tWorks, tBefore
   if there is a stack "Clips" then delete stack "Clips"
   create stack "Clips"
   set the destroyStack of stack "Clips" to true
   set the defaultStack to "Clips"
   import audioClip from file sFile
   set the name of the last audioClip to "one"
   import videoClip from file sFile
   set the name of the last videoClip to "film"
   put _state() into tBefore

   _takeMemory
   try
      do "_" & pStep
      put the result into tGot
   catch tError
   end try
   put empty into sFill
   put "silent" into tTold
   if item 1 of line 1 of tError is 1 then put "told" into tTold
   put "changed" into tSame
   if _state() is tBefore then put "same" into tSame

   -- and with memory it works
   put empty into tError
   put empty into tGot
   try
      do "_" & pStep
      put the result into tGot
   catch tError
   end try
   put "fails" into tWorks
   if tError is empty and tGot is "ok" then put "works" into tWorks
   _log pStep & ":" && tTold && tSame && tWorks 
end _tryStep
-- What the clips are
private function _state
   local tState, tClip
   if there is not a stack "Clips" then return "no stack"
   set the defaultStack to "Clips"
   repeat with tClip = 1 to the number of audioClips
      put the short name of audioClip tClip && the size of audioClip tClip & comma after tState
   end repeat
   repeat with tClip = 1 to the number of videoClips
      put the short name of videoClip tClip && the size of videoClip tClip && \
            (md5Digest(the text of videoClip tClip) is sDigest) & comma after tState
   end repeat
   return tState
end _state

command _sound
   import audioClip from file sFile
   if the number of audioClips is 2 then return "ok"
   return the result
end _sound

command _film
   import videoClip from file sFile
   if the number of videoClips is 2 then return "ok"
   return the result
end _film

command _filmText
   if the length of the text of videoClip "film" is 8388652 then return "ok"
   return "too short"
end _filmText

command _export
   local tSound
   export audioClip "one" to tSound
   if the length of tSound > 8388608 then return "ok"
   return the length of tSound
end _export

-- All the memory there is, but for less than 256 KB in one piece, and the 4 MB that the engine
-- keeps for small things
private command _takeMemory
   local tSize, tCount, tError
   put empty into sFill
   repeat for each item tSize in "16777216,4194304,1048576,262144"
      try
         repeat forever
            add 1 to tCount
            put byte 1 to tSize of sPiece into sFill[tCount]
         end repeat
      catch tError
      end try
   end repeat
end _takeMemory

private command _log pLine
   open file sLog for append
   write pLine & return to file sLog
   close file sLog
end _log
