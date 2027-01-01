script "NoMemoryFiles"
-- The stack that files-without-memory.livecodescript starts, in an engine that can
-- have little memory. A text of 1.2 million chars goes through a file, a program and a
-- connection, once when there is memory, once when there is not enough, and once more
-- when there is: a line for each goes into the file that OXT_NO_MEMORY_LOG names.
local sLog, sFill, sPiece, sText, sFile, sPort, sTold, sCame, sDone

on startUp
   local tStep
   put $OXT_NO_MEMORY_LOG into sLog
   set the errorMode to "stderr"
   _log "started"
   create stack "NoMemory"
   set the defaultStack to "NoMemory"
   repeat with tStep = 1 to 60000
      put tStep * 7919 mod 99991 & tab & "a line of text" & return after sText
   end repeat
   put "0123456789abcdef" into sPiece
   repeat 20 times
      put sPiece after sPiece
   end repeat
   put "." after sPiece
   put the tempName into sFile
   set the socketTimeoutInterval to 5000
   accept connections on port 0 with message "textServerAccept"
   put it into sPort
   repeat for each word tStep in "read binary condition text url binfile written put process socket"
      put sText into url ("binfile:" & sFile)
      _tryStep tStep
   end repeat
   delete file sFile
   _log "done"
   quit 0
end startUp

private command _tryStep pStep
   local tBefore, tNone, tAfter, tError, tTold
   put _Result(pStep) into tBefore

   _takeMemory
   put empty into sTold
   try
      put _Result(pStep) into tNone
   catch tError
      put "error" && item 1 of line 1 of tError into sTold
   end try
   put empty into sFill
   put sTold into tTold
   -- (what the step had open when it ended in an error)
   if sFile is among the lines of the openFiles then close file sFile

   put sText into url ("binfile:" & sFile)
   put _Result(pStep) into tAfter
   -- (What a program said is gone from its output once it is read, so the script has that part)
   _log pStep & ":" && (word 1 of tBefore > 900000 and tAfter is tBefore) && \
         (tNone is empty or word 1 of tNone is 0 or pStep is "process") && tTold
end _tryStep

-- What is made of the text: its length and digest, as a long one could not be kept
private function _Result pStep
   local tValue
   dispatch function ("_" & pStep) to me
   put the result into tValue
   return length(tValue) && base64Encode(md5Digest(textEncode(tValue, "UTF-8")))
end _Result

-- What the last statement says of itself. ("eof" is no mistake)
private command _told pResult
   if pResult is not among the items of ",eof" then put pResult into sTold
end _told

function _read
   open file sFile for read
   read from file sFile until EOF
   _told the result
   close file sFile
   return it
end _read

function _binary
   open file sFile for binary read
   read from file sFile for 1000000
   _told the result
   close file sFile
   return it
end _binary

function _condition
   open file sFile for binary read
   read from file sFile until "there is no such text"
   _told the result
   close file sFile
   return it
end _condition

function _text
   open file sFile for "UTF-8" text read
   read from file sFile until EOF
   _told the result
   close file sFile
   return it
end _text

function _url
   get url ("file:" & sFile)
   _told the result
   return it
end _url

function _binfile
   get url ("binfile:" & sFile)
   _told the result
   return it
end _binfile

function _written
   open file sFile for "UTF-16" text write
   write sText & numToCodepoint(8364) to file sFile
   _told the result
   close file sFile
   return url ("binfile:" & sFile)
end _written

function _put
   put sText & numToCodepoint(8364) into url ("file:" & sFile)
   _told the result
   return url ("binfile:" & sFile)
end _put

function _process
   local tProcess
   put "cat" && sFile into tProcess
   open process tProcess for read
   read from process tProcess until EOF
   _told the result
   close process tProcess
   return it
end _process

function _socket
   local tSocket, tEnd
   put "127.0.0.1:" & sPort into tSocket
   put empty into sCame
   put false into sDone
   open socket to tSocket
   read from socket tSocket for length(sText) with message "textCame"
   put the milliseconds + 5000 into tEnd
   wait until sDone or the milliseconds > tEnd with messages
   close socket tSocket
   return sCame
end _socket

on textCame pSocket, pText
   put pText into sCame
   put true into sDone
end textCame

on socketError pSocket, pError
   put pError into sTold
   put true into sDone
end socketError

on textServerAccept pSocket
   write sText to socket pSocket with message "textServerWrote"
   if the result is not empty then
      _told the result
      close socket pSocket
      put true into sDone
   end if
end textServerAccept

on textServerWrote pSocket
   close socket pSocket
end textServerWrote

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
