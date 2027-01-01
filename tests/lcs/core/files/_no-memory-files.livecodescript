script "NoMemoryFiles"
-- The stack that files-without-memory.livecodescript starts, in an engine that can
-- have little memory. A text of 1.2 million chars goes through a file, a program and a
-- connection, and the names of 2000 files are asked for, once when there is memory, then
-- with more and more until there is enough, and once more: a line for each goes into the
-- file that OXT_NO_MEMORY_LOG names.
local sLog, sFill, sFilled, sGiven, sPiece, sText, sFile, sFolder, sPort, sSocket, sOpened, sProcess, sTold, sCame, sDone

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
   put the tempName into sFolder
   create folder sFolder
   repeat with tStep = 1 to 2000
      put empty into url ("binfile:" & sFolder & slash & format("%0200d", tStep))
   end repeat
   set the socketTimeoutInterval to 5000
   accept connections on port 0 with message "textServerAccept"
   put it into sPort
   -- (the socket first: a name is looked up by a thread of its own, and that has no room for its
   -- stack once all of the address space that the limit gives is the heap's)
   repeat for each word tStep in "socket read binary condition text numbers url binfile copied written put process names detailed"
      put sText into url ("binfile:" & sFile)
      _tryStep tStep
   end repeat
   delete file sFile
   repeat for each line tStep in files(sFolder)
      delete file (sFolder & slash & tStep)
   end repeat
   delete folder sFolder
   _log "done"
   quit 0
end startUp

private command _tryStep pStep
   local tBefore, tNone, tEnd, tParts, tAfter, tError, tTold, tNothing, tRight
   set the caseSensitive to true
   put _Result(pStep) into tBefore

   -- With each try there is twice as much as before, until it is enough: the memory ends
   -- at another place of the step each time. It is told, or it is done.
   put true into tNothing
   _takeMemory
   repeat 12 times
      put empty into tNone
      put empty into sTold
      put the milliseconds + 5000 into tEnd
      try
         put _Result(pStep) into tNone
      catch tError
         put "error" && item 1 of line 1 of tError into sTold
      end try
      -- (what the step had open when it ended in an error)
      if sFile is among the lines of the openFiles then close file sFile
      if sProcess is among the lines of the openProcesses then
         close process sProcess
         -- (it is there until it has ended)
         wait until sProcess is not among the lines of the openProcesses or the milliseconds > tEnd
      end if
      if sSocket is among the lines of the openSockets then close socket sSocket
      if sTold is empty then
         put tNone is tBefore into tRight
         exit repeat
      end if
      if sTold is not among the items of tTold then put sTold & comma after tTold
      put tNone into tParts[the number of elements of tParts + 1]
      _giveMemory
   end repeat
   put empty into sFill
   -- (What a program said is gone from its output once it is read, so the script has that
   -- part, and what was read before a text that it reads to)
   repeat for each element tNone in tParts
      if tNone is not empty and not (pStep is among the words of "process condition" and \
            tNone is char 1 to length(tNone) of tBefore) then put false into tNothing
   end repeat

   put sText into url ("binfile:" & sFile)
   put _Result(pStep) into tAfter
   _log pStep & ":" && (length(tBefore) > 400000 and tAfter is tBefore) && tNothing && tRight && \
         char 1 to -2 of tTold
end _tryStep

private function _Result pStep
   dispatch function ("_" & pStep) to me
   return the result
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

function _numbers
   open file sFile for binary read
   read from file sFile for 300000 uint2
   _told the result
   close file sFile
   return it
end _numbers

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

-- From one file into another
function _copied
   local tCopy
   put sFile & "2" into tCopy
   put url ("binfile:" & sFile) into url ("binfile:" & tCopy)
   _told the result
   get url ("binfile:" & tCopy)
   _told the result
   delete file tCopy
   return it
end _copied

function _written
   open file sFile for "UTF-16" text write
   write sText & numToCodepoint(8364) to file sFile
   _told the result
   close file sFile
   return url ("binfile:" & sFile)
end _written

function _put
   put "what was there" into url ("binfile:" & sFile)
   put sText & numToCodepoint(8364) into url ("file:" & sFile)
   _told the result
   -- (when it is told, the file is as it was)
   if sTold is not empty and url ("binfile:" & sFile) is "what was there" then return empty
   return url ("binfile:" & sFile)
end _put

function _process
   put "cat" && sFile into sProcess
   open process sProcess for read
   read from process sProcess until EOF
   _told the result
   close process sProcess
   return it
end _process

-- (The other end is this stack, too. What it does sets the result, so all of this is done with
-- messages.)
function _socket
   local tEnd
   -- (each with a name of its own: the last one is there until all that it has is written)
   add 1 to sOpened
   put "127.0.0.1:" & sPort & "|" & sOpened into sSocket
   put empty into sCame
   put false into sDone
   open socket to sSocket with message "textOpened"
   _told the result
   put the milliseconds + 5000 into tEnd
   wait until sDone or sTold is not empty or the milliseconds > tEnd with messages
   if sSocket is among the lines of the openSockets then close socket sSocket
   return sCame
end _socket

function _names
   return files(sFolder)
end _names

function _detailed
   return files(sFolder, "detailed")
end _detailed

on textOpened pSocket
   read from socket pSocket for length(sText) with message "textCame"
   _told the result
end textOpened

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
   local tSize, tError
   put empty into sFill
   put 0 into sFilled
   put 0 into sGiven
   -- (twice: an error can be for something small that the script did meanwhile)
   repeat for each item tSize in "16777216,4194304,1048576,262144,16777216,4194304,1048576,262144"
      try
         repeat forever
            put char 1 to tSize of sPiece into sFill[sFilled + 1]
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
      subtract the number of codeunits of sFill[sFilled] from tGive
      add the number of codeunits of sFill[sFilled] to sGiven
      delete variable sFill[sFilled]
      subtract 1 from sFilled
   end repeat
end _giveMemory

private command _log pLine
   open file sLog for append
   write pLine & return to file sLog
   close file sLog
end _log
