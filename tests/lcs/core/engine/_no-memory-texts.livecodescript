script "NoMemoryTexts"
-- The stack that texts-without-memory.livecodescript starts, in an engine that can
-- have little memory. A text of 1.2 million chars goes through each step, once when
-- there is memory, once when there is not enough, and once more when there is: a
-- line for each goes into the file that OXT_NO_MEMORY_LOG names.
local sLog, sFill, sPiece, sText, sWide, sScript

on startUp
   local tStep
   put $OXT_NO_MEMORY_LOG into sLog
   set the errorMode to "stderr"
   _log "started"
   create stack "NoMemory"
   set the defaultStack to "NoMemory"
   create button "Target"
   _makeText
   put "0123456789abcdef" into sPiece
   repeat 20 times
      put sPiece after sPiece
   end repeat
   put "." after sPiece
   repeat for each word tStep in "joined changed upper replaced filtered split combined sorted chunk bytes charToNum format merge encoded base64 compressed property parameter shell clipboardText clipboardHtml script"
      _tryStep tStep
   end repeat
   _log "done"
   quit 0
end startUp

private command _makeText
   local tLine
   repeat with tLine = 1 to 60000
      put tLine * 7919 mod 99991 & tab & "a line of text" & return after sText
   end repeat
   delete the last char of sText
   -- (one that is not native)
   put sText & numToCodepoint(8364) into sWide
   put "function big" & return & "return 7" & return & "end big" & return & "/*" & sText & "*/" into sScript
end _makeText

private command _tryStep pStep
   local tBefore, tNone, tAfter, tError
   put _Result(pStep) into tBefore

   _takeMemory
   try
      put _Result(pStep) into tNone
   catch tError
   end try
   put empty into sFill

   put _Result(pStep) into tAfter
   _log pStep & ":" && item 1 of line 1 of tError && (tNone is empty) && \
         (tBefore is not empty and tAfter is tBefore)
end _tryStep

-- What is made of the text: its length and digest, as a long one could not be kept
private function _Result pStep
   local tValue
   dispatch function ("_" & pStep) to me
   put the result into tValue
   return length(tValue) && base64Encode(md5Digest(textEncode(tValue, "UTF-8")))
end _Result

function _joined
   return sText & return & sText
end _joined

function _changed
   local tText
   put sText into tText
   put "x" after tText
   return tText
end _changed

function _upper
   return toUpper(sText)
end _upper

function _replaced
   local tText
   put sText into tText
   replace "line" with "longer line" in tText
   return tText
end _replaced

function _filtered
   local tText
   put sText into tText
   filter lines of tText with "*1*"
   return tText
end _filtered

function _split
   local tText
   put sText into tText
   split tText by return and tab
   return the number of elements of tText & tText[7919]
end _split

function _combined
   local tText, tLine
   repeat for each line tLine in line 1 to 20000 of sText
      put sPiece into tText[1]
      put tLine into tText[item 1 of tLine]
   end repeat
   combine tText by return and tab
   return length(tText)
end _combined

function _sorted
   local tText
   put sText into tText
   sort lines of tText numeric by item 1 of each
   return tText
end _sorted

function _chunk
   return line 2 to -2 of sText
end _chunk

function _bytes
   return the number of bytes in byte 2 to -2 of sWide
end _bytes

function _charToNum
   return charToNum(sWide)
end _charToNum

function _format
   return format("%s and %d", sText, 12)
end _format

function _merge
   return merge("[[1 + 1]]" & sText)
end _merge

function _encoded
   return textDecode(textEncode(sText, "UTF-16"), "UTF-16")
end _encoded

function _base64
   return base64Encode(sText)
end _base64

function _compressed
   return decompress(compress(sText))
end _compressed

function _property
   set the cText of button "Target" of stack "NoMemory" to sText & "."
   return the cText of button "Target" of stack "NoMemory"
end _property

function _parameter
   return _Given(sText & ".")
end _parameter

function _Given pText
   put "x" after pText
   return pText
end _Given

function _shell
   return shell("seq 1 60000")
end _shell

function _clipboardText
   set the clipboardData["text"] to sWide
   return the clipboardData["text"]
end _clipboardText

function _clipboardHtml
   set the clipboardData["html"] to "<p>" & sWide & "</p>"
   return the clipboardData["html"]
end _clipboardHtml

-- A script of which a part was left out must not run
function _script
   set the script of button "Target" of stack "NoMemory" to empty
   set the script of button "Target" of stack "NoMemory" to sScript
   local tAnswer
   dispatch function "big" to button "Target" of stack "NoMemory"
   put the result into tAnswer
   return tAnswer && length(the script of button "Target" of stack "NoMemory")
end _script

-- All the memory there is, but for less than 256 KB in one piece
private command _takeMemory
   local tSize, tCount, tError
   put empty into sFill
   repeat for each item tSize in "16777216,4194304,1048576,262144"
      try
         repeat forever
            add 1 to tCount
            put char 1 to tSize of sPiece into sFill[tCount]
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
