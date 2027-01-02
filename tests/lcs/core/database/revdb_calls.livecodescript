script "CoreDatabaseRevDBCalls"
/*
Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

-- The external's own calls, which the revOpenDatabase of the library stands on.

on TestSetup
   TestSkipIfNot "database", "sqlite"
   TestLoadExternal "revdb"
end TestSetup

-- There is no driver for Valentina any more, but its calls are there still. They said nothing at
-- all, neither a result nor whether that is an error, and the engine took what it found there
on TestTheCallsForValentinaSayNothing
   local tCall, tResult, tError
   repeat for each item tCall in "valentina,valentinadbref,valentinacursorref,valentinadbreftoconnection,getvalentinadbref"
      put "something" into tResult
      put empty into tError
      try
         do "put revdb_" & tCall & "(1) into tResult"
      catch tError
      end try
      TestAssertIs tCall, tResult & tError, empty
   end repeat
end TestTheCallsForValentinaSayNothing

-- What is asked of the program's permissions is where the database is: here nobody says
on TestAConnectionToNowhere
   local tResult, tError
   try
      put revdb_connect("sqlite") into tResult
   catch tError
   end try
   TestAssert "a kind of database, and no place", tResult is not an integer
end TestAConnectionToNowhere

-- What a call gives, or what the external says when it is an error
private function __Answer pCall
   local tAnswer, tError
   try
      do "put" && pCall && "into tAnswer"
   catch tError
      return "error:" && item 4 to -1 of line 1 of tError
   end try
   return tAnswer
end __Answer

-- All of them with the parameters that are in pParameters
private command __EachAnswers pCalls, pParameters, pAnswer
   local tCall
   repeat for each item tCall in pCalls
      TestAssertIs tCall && "(" & pParameters & ")", __Answer(tCall & "(" & pParameters & ")"), pAnswer
   end repeat
end __EachAnswers

on TestACallThatLacksAParameterIsAnError
   __EachAnswers "revdb_connect,revdb_disconnect,revdb_connectionerr,revdb_commit,revdb_rollback,revdb_cursors," & \
         "revdb_dbtype,revdb_tablenames,revdb_execute,revdb_query,revdb_queryblob,revdb_querylist", \
         empty, "error: revdberr,syntax error"
   __EachAnswers "revdb_closecursor,revdb_movenext,revdb_moveprev,revdb_movefirst,revdb_movelast,revdb_iseof," & \
         "revdb_isbof,revdb_recordcount,revdb_currentrecord,revdb_columncount,revdb_cursorerr,revdb_columnnames," & \
         "revdb_columntypes,revdb_columnlengths,revdb_cursorconnection,revdb_columnbynumber,revdb_columnbyname," & \
         "revdb_columnisnull,revCurrentRecordIsFirst,revCurrentRecordIsLast", empty, "error: revdberr,syntax error"
   __EachAnswers "revdb_execute,revdb_query,revdb_columnbynumber,revdb_columnbyname,revdb_columnisnull," & \
         "revdb_querylist", 1, "error: revdberr,syntax error"
end TestACallThatLacksAParameterIsAnError

on TestANumberThatIsNoConnectionIsAnError
   __EachAnswers "revdb_disconnect,revdb_connectionerr,revdb_commit,revdb_rollback,revdb_cursors,revdb_dbtype," & \
         "revdb_tablenames", 99999, "error: revdberr,invalid connection id"
   __EachAnswers "revdb_execute,revdb_query,revdb_queryblob,revdb_columnnames", "99999,1", \
         "error: revdberr,invalid connection id"
   __EachAnswers "revdb_querylist", "1,1,99999,1", "error: revdberr,invalid connection id"
end TestANumberThatIsNoConnectionIsAnError

on TestANumberThatIsNoCursorIsAnError
   local tError
   __EachAnswers "revdb_closecursor,revdb_movenext,revdb_moveprev,revdb_movefirst,revdb_movelast,revdb_iseof," & \
         "revdb_isbof,revdb_recordcount,revdb_currentrecord,revdb_columncount,revdb_cursorerr,revdb_columnnames," & \
         "revdb_columntypes,revdb_columnlengths,revdb_cursorconnection,revCurrentRecordIsFirst," & \
         "revCurrentRecordIsLast", 99999, "error: revdberr,invalid cursor id"
   __EachAnswers "revdb_columnbynumber,revdb_columnbyname,revdb_columnisnull", "99999,1", \
         "error: revdberr,invalid cursor id"
   -- (a command, which there is no function of)
   try
      revMoveToRecord 99999, 1
   catch tError
   end try
   TestAssertIs "revMoveToRecord", item 4 to -1 of line 1 of tError, "revdberr,invalid cursor id"
   put empty into tError
   try
      revMoveToRecord 99999
   catch tError
   end try
   TestAssertIs "revMoveToRecord without a record", item 4 to -1 of line 1 of tError, "revdberr,syntax error"
end TestANumberThatIsNoCursorIsAnError

on TestADatabaseThatNoDriverIsFor
   TestAssertIs "a kind of database", revdb_connect("nosuch", ":memory:"), "revdberr,invalid database type"
end TestADatabaseThatNoDriverIsFor

-- A database in memory with a table of three rows
private function __SomeRows
   local tID
   put revdb_connect("sqlite", ":memory:") into tID
   TestAssert "a database in memory", tID is an integer
   get revdb_execute(tID, "create table some (one integer, two varchar(20), three varchar(20))")
   TestAssertIs "a row", revdb_execute(tID, "insert into some values (1, 'x', 'ten')"), 1
   TestAssertIs "a row with nothing in it", revdb_execute(tID, "insert into some values (2, 'yy', NULL)"), 1
   TestAssertIs "a row with empty texts", revdb_execute(tID, "insert into some values (3, '', '')"), 1
   return tID
end __SomeRows

on TestWhatAConnectionSaysOfItself
   local tID, tCursor, tOther
   put __SomeRows() into tID
   TestAssertIs "the connections", revdb_connections(), tID
   TestAssertIs "the kind", revdb_dbtype(tID), "SQLITE"
   TestAssertIs "the tables", revdb_tablenames(tID), "some"
   TestAssertIs "the columns of a table", revdb_columnnames(tID, "some"), "one,two,three"
   TestAssertIs "the columns of no table", revdb_columnnames(tID, "nowhere"), "revdberr,invalid table name"
   TestAssertIs "and what is wrong with it", revdb_connectionerr(tID), "Database Error: no such table: nowhere"
   -- (the query for the columns has gone again)
   TestAssertIs "no cursors", revdb_cursors(tID), empty
   put revdb_query(tID, "select * from some") into tCursor
   TestAssertIs "one cursor", revdb_cursors(tID), tCursor
   put revdb_query(tID, "select * from some") into tOther
   TestAssertIs "two cursors", revdb_cursors(tID), tCursor & comma & tOther
   TestAssertIs "the connection of the cursor", revdb_cursorconnection(tOther), tID
   TestAssertIs "a cursor is closed", revdb_closecursor(tCursor), empty
   TestAssertIs "the other one is left", revdb_cursors(tID), tOther
   TestAssertIs "the connection is closed", revdb_disconnect(tID), empty
   TestAssertIs "no connections", revdb_connections(), empty
   TestAssertIs "its cursor has gone with it", __Answer("revdb_recordcount(" & tOther & ")"), \
         "error: revdberr,invalid cursor id"
end TestWhatAConnectionSaysOfItself

on TestTheWayThroughTheRows
   local tID, tCursor, tStep, tIndex
   put __SomeRows() into tID
   put revdb_query(tID, "select * from some order by one") into tCursor
   TestAssertIs "how many", revdb_recordcount(tCursor), 3
   -- each step, what it gives, and then the record, and whether that is the start or the end
   repeat for each line tStep in \
         "revdb_movefirst True 0 True False" & return & "revdb_movenext True 1 False False" & return & \
         "revdb_movenext True 2 False False" & return & "revdb_movenext False 2 False True" & return & \
         "revdb_moveprev True 1 False False" & return & "revdb_moveprev True 0 False False" & return & \
         "revdb_moveprev False 0 True False" & return & "revdb_movelast True 2 False True"
      add 1 to tIndex
      TestAssertIs "step" && tIndex & "," && word 1 of tStep, \
            __Answer(word 1 of tStep & "(" & tCursor & ")") && revdb_currentrecord(tCursor) && \
            revdb_isbof(tCursor) && revdb_iseof(tCursor), word 2 to -1 of tStep
   end repeat
   TestAssertIs "the last one", revCurrentRecordIsLast(tCursor) && revCurrentRecordIsFirst(tCursor), "True False"
   revMoveToRecord tCursor, 0
   TestAssertIs "to the first one", the result && revdb_currentrecord(tCursor), "True 0"
   TestAssertIs "which is the first one", revCurrentRecordIsLast(tCursor) && revCurrentRecordIsFirst(tCursor), \
         "False True"
   revMoveToRecord tCursor, 1
   TestAssertIs "to the second one", the result && revdb_currentrecord(tCursor), "True 1"
   revMoveToRecord tCursor, 3
   TestAssertIs "to one that is not there", the result && revdb_currentrecord(tCursor), "False 1"
   revMoveToRecord tCursor, -1
   TestAssertIs "to one before the first one", the result && revdb_currentrecord(tCursor), "False 1"
   get revdb_disconnect(tID)
end TestTheWayThroughTheRows

on TestTheColumnsOfARow
   local tID, tCursor, tVariable, tArray, tColumn
   put __SomeRows() into tID
   put revdb_query(tID, "select * from some order by one") into tCursor
   TestAssertIs "how many", revdb_columncount(tCursor), 3
   TestAssertIs "names", revdb_columnnames(tCursor), "one,two,three"
   TestAssertIs "types", revdb_columntypes(tCursor), "INTEGER,STRING,STRING"
   TestAssertIs "lengths", the number of items of revdb_columnlengths(tCursor), 3
   TestAssertIs "no error", revdb_cursorerr(tCursor), empty
   TestAssertIs "by number", revdb_columnbynumber(tCursor, 1) & comma & revdb_columnbynumber(tCursor, 2) & \
         comma & revdb_columnbynumber(tCursor, 3), "1,x,ten"
   TestAssertIs "by name", revdb_columnbyname(tCursor, "one") & comma & revdb_columnbyname(tCursor, "TWO") & \
         comma & revdb_columnbyname(tCursor, "Three"), "1,x,ten"
   repeat for each item tColumn in "0,-1,4,one"
      TestAssertIs "number" && tColumn, revdb_columnbynumber(tCursor, tColumn), "revdberr,invalid column number"
   end repeat
   TestAssertIs "a name that no column has", revdb_columnbyname(tCursor, "four"), "revdberr,invalid column name"
   -- into a variable, and a key of one
   TestAssertIs "what is put into a variable isn't given", revdb_columnbynumber(tCursor, 3, "tVariable"), empty
   TestAssertIs "it is in the variable", tVariable, "ten"
   TestAssertIs "nor what is put into a key", revdb_columnbyname(tCursor, "two", "tArray[some]"), empty
   TestAssertIs "it is there", tArray["some"], "x"
   -- the second row has nothing in the third column, and the third one an empty text
   TestAssertIs "something", revdb_columnisnull(tCursor, 3), "False"
   get revdb_movenext(tCursor)
   TestAssertIs "nothing", revdb_columnisnull(tCursor, 3) & comma & revdb_columnbynumber(tCursor, 3), "True,"
   get revdb_movenext(tCursor)
   TestAssertIs "an empty text", revdb_columnisnull(tCursor, 3) & comma & revdb_columnbynumber(tCursor, 3), "False,"
   -- and a query that gives no row
   put revdb_query(tID, "select * from some where one = 9") into tCursor
   TestAssertIs "no rows", revdb_recordcount(tCursor) & comma & revdb_iseof(tCursor), "0,True"
   TestAssertIs "but columns", revdb_columnnames(tCursor), "one,two,three"
   TestAssertIs "which are empty", revdb_columnbynumber(tCursor, 1), empty
   get revdb_disconnect(tID)
end TestTheColumnsOfARow

on TestAQueryAsAList
   local tID
   put __SomeRows() into tID
   TestAssertIs "tabs and lines", revdb_querylist(empty, empty, tID, "select * from some order by one"), \
         "1" & tab & "x" & tab & "ten" & return & "2" & tab & "yy" & tab & return & "3" & tab & tab
   TestAssertIs "longer ones", revdb_querylist("::", " // ", tID, "select one, two from some order by one"), \
         "1::x // 2::yy // 3::"
   TestAssertIs "no rows", revdb_querylist(empty, empty, tID, "select * from some where one = 9"), empty
   TestAssertIs "no table", revdb_querylist(empty, empty, tID, "select * from nowhere"), \
         "revdberr,Database Error: no such table: nowhere"
   get revdb_disconnect(tID)
end TestAQueryAsAList

on TestTheValuesOfAQueryInAnArray
   local tID, tCursor, tArray, tValue
   put __SomeRows() into tID
   get revdb_execute(tID, "create table other (one integer, two blob, three varchar(20))")
   -- (the order is that of the numbers, whatever the array's is)
   put "a third one" into tArray[3]
   put numToByte(0) & "a" & numToByte(200) into tArray["*b2"]
   put 1 into tArray[1]
   put "no number behind it" into tArray["*bx"]
   TestAssertIs "an array", revdb_execute(tID, "insert into other values (:1, :2, :3)", "tArray"), 1
   put revdb_query(tID, "select * from other") into tCursor
   TestAssertIs "what came of it", revdb_columnbynumber(tCursor, 1) & comma & revdb_columnbynumber(tCursor, 3), \
         "1,a third one"
   get revdb_columnbynumber(tCursor, 2, "tValue")
   TestAssert "and of the bytes", tValue is numToByte(0) & "a" & numToByte(200)
   get revdb_execute(tID, "delete from other")
   put "a value" into tValue
   TestAssertIs "variables and keys of one", \
         revdb_execute(tID, "insert into other values (:2, '', :1)", "tValue", "tArray[1]"), 1
   TestAssertIs "what came of them", revdb_querylist(",", ";", tID, "select one, three from other"), "1,a value"
   TestAssertIs "a query with a value", \
         revdb_querylist(",", ";", tID, "select one from other where three = :1", "tValue"), 1
   get revdb_disconnect(tID)
end TestTheValuesOfAQueryInAnArray
