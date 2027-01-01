script "CoreGraphicsNoMemoryImages"
-- The stack that images-without-memory.livecodescript starts, in an engine that can
-- have little memory. Each step works on a picture of a million pixels, once when
-- there is not enough memory and once when there is: a line for each goes into the
-- file that OXT_NO_MEMORY_LOG names.
local sLog, sFill, sPiece, sPixels, sPoints

on startUp
   local tStep
   put $OXT_NO_MEMORY_LOG into sLog
   set the errorMode to "stderr"
   _log "started"
   create stack "Without memory"
   set the width of it to 1000
   set the height of it to 1000
   set the defaultStack to "Without memory"
   put _makePixels() into sPixels
   put _makePoints() into sPoints
   put numToByte(7) into sPiece
   repeat until the number of bytes of sPiece is 16777216
      put sPiece after sPiece
   end repeat
   repeat for each item tStep in "pixels,alpha,picture,export,snapshot,setPixels,flip,rotate,crop,pattern,effect,polygon"
      _tryStep tStep
   end repeat
   _log "done"
   quit 0
end startUp

-- A million pixels that do not repeat in a way that makes the picture small
private function _makePixels
   local tRow, tRows, i
   repeat with i = 0 to 1008
      put numToByte(0) & numToByte(i mod 251) & numToByte(i mod 241) & numToByte(i mod 239) after tRow
   end repeat
   repeat 1000 times
      put tRow after tRows
   end repeat
   return byte 1 to 4000000 of tRows
end _makePixels

private function _makePoints
   local tPoints, i
   repeat with i = 1 to 20000
      put (i * 7919) mod 1000 & comma & (i * 104729) mod 997 & return after tPoints
   end repeat
   return tPoints
end _makePoints

private command _tryStep pStep
   local tError, tBefore, tAfter, tNone, tGot, tWithout, tWith
   repeat while there is a graphic 1
      delete graphic 1
   end repeat
   if there is an image "To" then delete image "To"
   create image "To"
   set the rect of image "To" to 0,0,1000,1000
   set the imageData of image "To" to sPixels
   put _picture() into tBefore

   _takeMemory
   try
      do "_" & pStep
      put the result into tNone
   catch tError
   end try
   put empty into sFill
   put _picture() into tAfter
   put item 1 of line 1 of tError && (tNone is empty) && (tAfter is tBefore) into tWithout

   -- and with memory it works
   put empty into tError
   try
      do "_" & pStep
      put the result into tGot
   catch tError
   end try
   put (tError is empty) && (tGot is not empty or _picture() is not tBefore) into tWith
   _log pStep & ":" && tWithout && tWith
end _tryStep

private function _picture
   return the width of image "To" && md5Digest(the imageData of image "To")
end _picture

command _pixels
   return the imageData of image "To"
end _pixels

command _alpha
   return the alphaData of image "To"
end _alpha

command _picture
   return the text of image "To"
end _picture

command _export
   local tPicture
   export image "To" to tPicture as png
   return tPicture
end _export

command _snapshot
   local tPicture
   export snapshot from rect 0,0,1000,1000 of this card to tPicture as png
   return tPicture
end _snapshot

command _setPixels
   set the imageData of image "To" to byte 5 to -1 of sPixels & numToByte(0) & numToByte(1) & \
         numToByte(2) & numToByte(3)
end _setPixels

command _flip
   flip image "To" horizontal
end _flip

command _rotate
   rotate image "To" by 30
end _rotate

command _crop
   crop image "To" to 0,0,900,900
end _crop

-- Where a step draws only, what was drawn is what it gives
command _pattern
   create graphic
   set the style of it to "rectangle"
   set the rect of it to 0,0,1000,1000
   set the filled of it to true
   set the backgroundPattern of it to the id of image "To"
   _snapshot
   return the result
end _pattern

command _effect
   local tGlow
   create graphic
   set the style of it to "oval"
   set the rect of it to 100,100,900,900
   set the filled of it to true
   put "20" into tGlow["size"]
   put "255,0,0" into tGlow["color"]
   put "255" into tGlow["opacity"]
   set the outerGlow of it to tGlow
   _snapshot
   return the result
end _effect

command _polygon
   create graphic
   set the style of it to "polygon"
   set the filled of it to true
   set the points of it to sPoints
   _snapshot
   return the result
end _polygon

-- All the memory there is, but for less than 256 KB in one piece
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
