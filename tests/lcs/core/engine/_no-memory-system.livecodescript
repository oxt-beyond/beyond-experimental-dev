script "NoMemorySystem"
-- The stack that system-without-memory.livecodescript starts, in an engine that can
-- have little memory. Something large comes from the system in each step, or goes to it,
-- once when there is memory, once when there is not enough, and once more when there is:
-- a line for each goes into the file that OXT_NO_MEMORY_LOG names.
local sLog, sFill, sPiece, sText, sProgram

on startUp
   local tStep
   put $OXT_NO_MEMORY_LOG into sLog
   set the errorMode to "stderr"
   _log "started"
   create stack "NoMemory"
   set the defaultStack to "NoMemory"
   _makeText
   put "0123456789abcdef" into sPiece
   repeat 20 times
      put sPiece after sPiece
   end repeat
   put "." after sPiece
   repeat for each word tStep in "files folders clipboardFiles clipboardRtf clipboardPage clipboardWords environment program"
      _tryStep tStep
   end repeat
   _log "done"
   quit 0
end startUp

private command _makeText
   local tLine
   repeat with tLine = 1 to 12000
      put tLine * 7919 mod 99991 && "a line of text that is as long as some others are, and no longer than they are" & return after sText
   end repeat
   delete the last char of sText
   put sText into sProgram
   replace space with "_" in sProgram
   put "echo" && sProgram into sProgram
end _makeText

private command _tryStep pStep
   local tBefore, tNone, tAfter, tError
   _prepare pStep
   put _result(pStep) into tBefore

   _takeMemory
   try
      put _result(pStep) into tNone
   catch tError
   end try
   put empty into sFill

   put _result(pStep) into tAfter
   -- (Never a part of it. It is all there where the engine gave up the memory that it
   -- keeps back, and the script is told of that too)
   _log pStep & ":" && item 1 of line 1 of tError && (tNone is empty or tNone is tBefore) && \
         (length(tBefore) > 500000 and tAfter is tBefore)
end _tryStep

-- What another program would have put on the clipboard, in that form alone
private command _prepare pStep
   local tFiles
   lock clipboard
   set the fullClipboardData to empty
   switch pStep
      case "clipboardFiles"
         put slash & sText into tFiles
         replace return with return & slash in tFiles
         set the fullClipboardData["files"] to tFiles
         break
      case "clipboardRtf"
         set the fullClipboardData["rtf"] to "{\rtf1\ansi{\fonttbl{\f0 Arial;}}\f0\b " & sText & "}"
         break
      case "clipboardPage"
      case "clipboardWords"
         set the fullClipboardData["html"] to "<p><b>" & sText & "</b></p>"
         break
   end switch
   unlock clipboard
end _prepare

private function _result pStep
   local tValue
   switch pStep
      case "files"
         return files($OXT_NO_MEMORY_FOLDER)
      case "folders"
         return folders($OXT_NO_MEMORY_FOLDER)
      case "clipboardFiles"
         return the clipboardData["files"]
      case "clipboardRtf"
         return the clipboardData["html"]
      case "clipboardPage"
         return the clipboardData["rtf"]
      case "clipboardWords"
         return the clipboardData["text"]
      case "environment"
         put sText into $OXT_NO_MEMORY_TEXT
         put $OXT_NO_MEMORY_TEXT into tValue
         -- (No program starts with one of more than 128 KB)
         put empty into $OXT_NO_MEMORY_TEXT
         return tValue
      case "program"
         -- (One that there was no memory to start can be started later)
         open process sProgram for read
         read from process sProgram until eof
         close process sProgram
         return it
   end switch
end _result

-- All the memory there is, but for 600 pieces of 60,000 bytes: there is room for what
-- is small, and for nothing that is large
private command _takeMemory
   local tSize, tCount, tError
   put empty into sFill
   repeat with tCount = 1 to 1200
      put char 1 to 60000 of sPiece into sFill["small"][tCount]
   end repeat
   repeat for each item tSize in "16777216,4194304,1048576,262144,1048576,262144,65536"
      try
         repeat forever
            add 1 to tCount
            put char 1 to tSize of sPiece into sFill[tCount]
         end repeat
      catch tError
      end try
   end repeat
   -- (A script hears it once when there is so little left. That can be here, so that
   -- a step hears only of what it lacks itself)
   repeat with tCount = 1 to 1200 step 2
      try
         delete variable sFill["small"][tCount]
      catch tError
      end try
   end repeat
end _takeMemory

private command _log pLine
   open file sLog for append
   write pLine & return to file sLog
   close file sLog
end _log
