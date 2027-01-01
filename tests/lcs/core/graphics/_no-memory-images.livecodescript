script "CoreGraphicsNoMemoryImages"
-- The stack that images-without-memory.livecodescript starts, in an engine that can
-- have little memory. Each step works on a picture of a million pixels, with more and
-- more memory until there is enough, and once when there is plenty: a line for each goes
-- into the file that OXT_NO_MEMORY_LOG names.
local sLog, sFill, sFilled, sGiven, sPiece, sPixels, sPoints, sManyPoints, sFiles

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
   repeat 3 times
      put sPoints after sManyPoints
   end repeat
   _makeFiles
   put numToByte(7) into sPiece
   repeat until the number of bytes of sPiece is 16777216
      put sPiece after sPiece
   end repeat
   repeat for each item tStep in "pixels,alpha,picture,gif,png,jpeg,export,snapshot,setPixels,flip,rotate,crop,points,pattern,effect,polygon"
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

-- The picture as a file of each kind has it. (A GIF has 256 colors at the most)
private command _makeFiles
   _startAgain
   export image "To" to sFiles["png"] as png
   export image "To" to sFiles["jpeg"] as jpeg
   set the paintCompression to "gif"
   export image "To" to sFiles["gif"] as gif
end _makeFiles

private function _makePoints
   local tPoints, i
   repeat with i = 1 to 20000
      put (i * 7919) mod 1000 & comma & (i * 104729) mod 997 & return after tPoints
   end repeat
   return tPoints
end _makePoints

private command _tryStep pStep
   local tGiven, tError, tBefore, tNone, tGot, tTold, tSame, tNothing, tRight, tWith
   _startAgain pStep
   put _picture() into tBefore

   -- With each try there is four times as much as before, until it is enough: the memory ends
   -- at another place of the step each time. It is told and nothing is done, or all of it is.
   put true into tSame
   put true into tNothing
   repeat with tGiven = 0 to 8
      _takeMemory
      repeat tGiven times
         _giveMemory
         _giveMemory
      end repeat
      put empty into tError
      put empty into tNone
      try
         do "_" & pStep
         put the result into tNone
      catch tError
      end try
      put empty into sFill
      if tError is empty then exit repeat
      if item 1 of line 1 of tError is not among the items of tTold then
         put item 1 of line 1 of tError & comma after tTold
      end if
      if tNone is not empty then put false into tNothing
      if _picture() is not tBefore then put false into tSame
      _deleteGraphics
   end repeat
   put _picture() & md5Digest(tNone) into tNone

   -- and with memory it works, and gives the same as with just enough
   _startAgain pStep
   put empty into tError
   try
      do "_" & pStep
      put the result into tGot
   catch tError
   end try
   put tError is empty and (tGot is not empty or _picture() is not tBefore) into tWith
   put tNone is _picture() & md5Digest(tGot) into tRight
   _log pStep & ":" && char 1 to -2 of tTold && tNothing && tSame && tRight && tWith
end _tryStep

private command _startAgain pStep
   _deleteGraphics
   if there is an image "To" then delete image "To"
   create image "To"
   set the rect of image "To" to 0,0,1000,1000
   set the imageData of image "To" to sPixels
   if sFiles[pStep] is empty then exit _startAgain
   if there is an image pStep then delete image pStep
   create image pStep
   set the text of image pStep to sFiles[pStep]
   set the visible of image pStep to false
end _startAgain

private command _deleteGraphics
   repeat while there is a graphic 1
      delete graphic 1
   end repeat
end _deleteGraphics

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

-- Where a file could not be read for want of memory, it is read the next time
command _gif
   return the imageData of image "gif"
end _gif

command _png
   return the imageData of image "png"
end _png

command _jpeg
   return the imageData of image "jpeg"
end _jpeg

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

command _points
   create graphic
   set the style of it to "polygon"
   set the points of it to sManyPoints
   return the points of it
end _points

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
   local tSize, tError
   put empty into sFill
   put 0 into sFilled
   put 0 into sGiven
   -- (twice: an error can be for something small that the script did meanwhile)
   repeat for each item tSize in "16777216,4194304,1048576,262144,16777216,4194304,1048576,262144"
      try
         repeat forever
            put byte 1 to tSize of sPiece into sFill[sFilled + 1]
            add 1 to sFilled
         end repeat
      catch tError
      end try
   end repeat
end _takeMemory

-- Gives back as much as it did before in all, or 256 KB the first time
private command _giveMemory
   local tGive
   put max(262144, sGiven) into tGive
   repeat while tGive > 0 and sFilled > 0
      subtract the number of bytes of sFill[sFilled] from tGive
      add the number of bytes of sFill[sFilled] to sGiven
      delete variable sFill[sFilled]
      subtract 1 from sFilled
   end repeat
end _giveMemory

private command _log pLine
   open file sLog for append
   write pLine & return to file sLog
   close file sLog
end _log
