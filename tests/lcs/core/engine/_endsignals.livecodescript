script "_endSignals"
/*
Run by end-signals.livecodescript in an engine of its own (in the server engine
by _endsignals.lc), which gets signals that tell it to end. It writes what
happens to the file named by OXT_END_SIGNALS_LOG, one line each. When
OXT_END_SIGNALS_MODE is "long" it is in one statement for many seconds, and
otherwise it works in short ones, for ever. Both take and give back memory all
the time. It refuses to end while there is a file with ".refuse" after that name.
*/

local sLog, sAsked

on startup
   workUntilTold
end startup

on workUntilTold
   put $OXT_END_SIGNALS_LOG into sLog
   put 0 into sAsked
   if $OXT_END_SIGNALS_MODE is "long" then
      beInOneStatement
   end if
   logLine "READY"
   repeat forever
      work
   end repeat
end workUntilTold

private command work
   local tArray
   repeat with i = 1 to 50
      put "abc" & i & "def" into tArray[i]
      giveResult
      -- (the messages that the engine sends for a signal must not change it)
      if the result is not "kept" then
         logLine "LOST the result"
      end if
   end repeat
   get the keys of tArray
   sort lines of it numeric
   replace return with comma in it
end work

private command giveResult
   return "kept"
end giveResult

-- (many seconds in one sort, which makes an array of a thousand numbers for
-- every line: the engine is in the memory's own code, and holds its lock, for a
-- fifth of the time)
private command beInOneStatement
   local tLines, tArray, tEncoded
   repeat 200000 times
      put "x" & return after tLines
   end repeat
   repeat with i = 1 to 1000
      put i * 1.5 into tArray[i]
   end repeat
   put arrayEncode(tArray) into tEncoded
   logLine "READY"
   sort lines of tLines numeric by the number of elements of arrayDecode(tEncoded)
   logLine "DONE"
end beInOneStatement

on shutDownRequest
   local tRefused
   add 1 to sAsked
   logLine "ASKED" && sAsked
   work
   -- (before the answer is in the file: end-signals.sh takes the ".refuse" away
   -- as soon as it reads the last one that it waits for)
   put there is a file (sLog & ".refuse") into tRefused
   logLine "ANSWERED" && sAsked
   if tRefused then
      exit shutDownRequest
   end if
   pass shutDownRequest
end shutDownRequest

private command logLine pLine
   open file sLog for append
   write pLine & return to file sLog
   close file sLog
end logLine
