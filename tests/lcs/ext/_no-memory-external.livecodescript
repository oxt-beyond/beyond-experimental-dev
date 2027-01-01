script "NoMemoryExternal"
-- The stack that old-external.livecodescript starts in an engine that can have little memory. Its
-- argument is the external's file. The external asks for a text of eight megabytes, once when
-- there is not enough memory and once when there is: a line for each goes into the file that
-- OXT_NO_MEMORY_LOG names.
global gBig
local sLog, sFill, sPiece

on startUp
   local tArguments, tStep
   put $OXT_NO_MEMORY_LOG into sLog
   set the errorMode to "stderr"
   _log "started"
   put numToByte(65) into sPiece
   repeat until the number of bytes of sPiece is 16777216
      put sPiece after sPiece
   end repeat
   put char 1 to 8388608 of sPiece into gBig

   put the commandArguments into tArguments
   set the externals of the templateStack to tArguments[the number of elements of tArguments]
   create stack "Asks"
   start using stack "Asks"
   set the defaultStack to "Asks"
   repeat for each item tStep in "getGlobal,setGlobal,getVariable,getElement,getArray,value,toUTF8"
      _tryStep tStep
   end repeat
   _log "done"
   quit 0
end startUp

private command _tryStep pStep
   local tGot, tError, tTold, tWorks
   _takeMemory
   try
      put _ask(pStep) into tGot
   catch tError
   end try
   put empty into sFill
   put "silent" into tTold
   if item 1 of line 1 of tError is 1 then put "told" into tTold

   -- and with memory it works
   put empty into tError
   put empty into tGot
   try
      put _ask(pStep) into tGot
   catch tError
   end try
   put "fails" into tWorks
   if tError is empty and tGot is "ok" then put "works" into tWorks
   _log pStep & ":" && tTold && tWorks
end _tryStep

private function _ask pStep
   local tBig, tArray
   switch pStep
      case "getGlobal"
         get oldAskUTF8("getGlobal", "gBig", "", "")
         break
      case "setGlobal"
         get oldAskUTF8("setGlobal", "gBig", gBig, "")
         if it is "yes: " then put "yes: " & gBig into it
         break
      case "getVariable"
         put gBig into tBig
         get oldAskUTF8("getVariable", "tBig", "", "")
         break
      case "getElement"
         put gBig into tArray["big"]
         get oldAskUTF8("getElement", "tArray", "big", "")
         break
      case "getArray"
         put gBig into tArray["big"]
         get oldAskUTF8("getArray", "tArray", "", "")
         if it is "yes: big=" & gBig & ";" then put "yes: " & gBig into it
         break
      case "value"
         get oldAskUTF8("value", "gBig", "", "")
         break
      case "toUTF8"
         get oldAskUTF8("toUTF8", gBig, "", "")
         break
   end switch
   if the length of it is 8388613 and it is "yes: " & gBig then return "ok"
   return char 1 to 20 of it
end _ask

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
