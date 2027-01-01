script "CoreDatabaseNoMemoryDatabase"
-- The stack that database-without-memory.livecodescript starts, in an engine that can have
-- little memory. Each step works with texts of eight megabytes, once when there is not enough
-- memory and once when there is: a line for each goes into the file that OXT_NO_MEMORY_LOG names.
local sLog, sFill, sPiece, sDatabase, sFile, sLong, sCursor

on startUp
   local tStep
   put $OXT_NO_MEMORY_LOG into sLog
   set the errorMode to "stderr"
   _log "started"
   set the externals of the templateStack to $OXT_NO_MEMORY_LIBRARIES & "/revdb.so"
   create invisible stack "revdb External"
   start using it
   revSetDatabaseDriverPath $OXT_NO_MEMORY_LIBRARIES

   put numToByte(65) into sPiece
   repeat until the number of bytes of sPiece is 16777216
      put sPiece after sPiece
   end repeat
   put char 1 to 8388608 of sPiece into sLong

   put the tempName into sFile
   put revOpenDatabase("sqlite", sFile) into sDatabase
   revExecuteSQL sDatabase, "CREATE TABLE things (id INTEGER PRIMARY KEY, data TEXT)"
   revExecuteSQL sDatabase, "INSERT INTO things VALUES (1, :1)", "sLong"
   repeat for each item tStep in "value,variable,text,insert,insertBinary,statement,query"
      _tryStep tStep
   end repeat
   revCloseDatabase sDatabase
   delete file sFile
   _log "done"
   quit 0
end startUp

private command _tryStep pStep
   local tError, tGot, tTold, tSame, tWorks
   revExecuteSQL sDatabase, "DELETE FROM things WHERE id > 1"
   put revQueryDatabase(sDatabase, "SELECT * FROM things") into sCursor

   _takeMemory
   try
      do "_" & pStep
      put the result into tGot
   catch tError
   end try
   put empty into sFill
   put "silent" into tTold
   if tError is not empty or tGot begins with "revdberr," or tGot is "out of memory" then put "told" into tTold
   put "changed" into tSame
   if _rows() is "1 8388608" then put "same" into tSame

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
   revCloseCursor sCursor
end _tryStep

private function _rows
   return revDataFromQuery(space, return, sDatabase, "SELECT count(*), sum(length(data)) FROM things")
end _rows

private function _ok pText
   if pText begins with "revdberr" then return pText
   if the number of chars of pText < 8388608 then return the number of chars of pText
   return "ok"
end _ok

command _value
   return _ok(revDatabaseColumnNumbered(sCursor, 2))
end _value

command _variable
   local tVariable
   get revDatabaseColumnNamed(sCursor, "data", "tVariable")
   if it is not empty then return it
   return _ok(tVariable)
end _variable

command _text
   return _ok(revDataFromQuery(tab, return, sDatabase, "SELECT * FROM things"))
end _text

command _insert
   local tText
   put char 2 to -1 of sLong into tText
   revExecuteSQL sDatabase, "INSERT INTO things VALUES (2, :1)", "tText"
   if the result is 1 then return "ok"
   return the result
end _insert

command _insertBinary
   local tBytes
   put byte 2 to -1 of sLong into tBytes
   revExecuteSQL sDatabase, "INSERT INTO things VALUES (3, :1)", "*btBytes"
   if the result is 1 then return "ok"
   return the result
end _insertBinary

command _statement
   revExecuteSQL sDatabase, "INSERT INTO things VALUES (4, '" & char 1 to 900000 of sLong & "')"
   if the result is 1 then return "ok"
   return the result
end _statement

command _query
   local tCursor
   put revQueryDatabase(sDatabase, "SELECT '" & char 1 to 900000 of sLong & "'") into tCursor
   if tCursor is not an integer then return tCursor
   revCloseCursor tCursor
   return "ok"
end _query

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
