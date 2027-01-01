script "CorePrintingNoMemoryPrinting"
-- The stack that printing-without-memory.livecodescript starts, in an engine that can have
-- little memory. Each step prints something large, or sets it, once when there is not enough
-- memory and once when there is: a line for each goes into the file that OXT_NO_MEMORY_LOG names.
local sLog, sFill, sPiece, sFile, sLong, sPoints

on startUp
   local tStep
   put $OXT_NO_MEMORY_LOG into sLog
   set the errorMode to "stderr"
   _log "started"
   put numToByte(65) into sPiece
   repeat until the number of bytes of sPiece is 16777216
      put sPiece after sPiece
   end repeat
   put char 1 to 8388608 of sPiece into sLong
   put the tempName into sFile
   create invisible stack "Paper"
   set the defaultStack to "Paper"
   create graphic "shape"
   set the style of it to "polygon"
   set the filled of it to true
   set the points of it to _points()
   -- (The first time, what prints is loaded)
   get _print("print card 1 of stack" && quote & "Paper" & quote)
   repeat for each item tStep in "shape,ranges,anchor,link,bookmark"
      _tryStep tStep
   end repeat
   delete file sFile
   _log "done"
   quit 0
end startUp

private function _points
   local tPoints, tPoint
   repeat with tPoint = 1 to 30000
      put (tPoint * 7919) mod 400 & comma & (tPoint * 104729) mod 397 & return after tPoints
   end repeat
   return tPoints
end _points

private command _tryStep pStep
   local tError, tGot, tTold, tWorks
   _takeMemory
   try
      do "_" & pStep
      put the result into tGot
   catch tError
   end try
   put empty into sFill
   put "silent" into tTold
   if item 1 of line 1 of tError is 1 or tGot is "printing failed" then put "told" into tTold
   reset printing

   -- and with memory it works
   put empty into tError
   put empty into tGot
   try
      do "_" & pStep
      put the result into tGot
   catch tError
   end try
   reset printing
   put "fails" into tWorks
   if tError is empty and tGot is "ok" then put "works" into tWorks
   _log pStep & ":" && tTold && tWorks
end _tryStep

-- What the result is after pLine, in a job of its own
private function _print pLine
   local tResult, tError
   open printing to pdf sFile
   put the result into tResult
   try
      do pLine
      if tResult is empty then put the result into tResult
   catch tError
   end try
   close printing
   if tError is not empty then throw tError
   if tResult is empty then put the result into tResult
   if tResult is empty and url ("binfile:" & sFile) contains "%%EOF" then return "ok"
   return tResult
end _print

command _shape
   return _print("print card 1 of stack" && quote & "Paper" & quote)
end _shape

command _ranges
   local tRanges, tRange
   repeat with tRange = 1 to 60000
      put tRange * 2 & comma after tRanges
   end repeat
   delete the last char of tRanges
   set the printRanges to tRanges
   if the printRanges is tRanges then return "ok"
   return the number of items of the printRanges
end _ranges

command _anchor
   return _print("print anchor sLong at 10,10")
end _anchor

command _link
   return _print("print link to url sLong with rect 10,10,20,20")
end _link

command _bookmark
   return _print("print bookmark sLong with level 1 at 10,10")
end _bookmark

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
