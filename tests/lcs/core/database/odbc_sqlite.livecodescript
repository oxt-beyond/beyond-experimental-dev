Script "TestODBCSQLite"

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

-- What a script gets from revDB's ODBC driver on Linux, through the ODBC
-- driver manager the driver links (iODBC, thirdparty/libiodbc) and on to
-- a real ODBC driver: the SQLite ODBC driver (Debian and Ubuntu's package
-- libsqliteodbc), on a database file of the test's own.
--
-- Every answer here was given by OXT-Beyond 0.2.8-rc.2, whose iODBC is
-- 3.52.5, with libsqliteodbc 0.99991 (Ubuntu 24.04's). They are held so
-- that an update of iODBC that would change one fails here first: the
-- driver manager is between every call the driver makes and the ODBC
-- driver, it finds the data source (the odbc.ini named by $ODBCINI), it
-- loads the driver, it converts between the wide and narrow calls, and
-- with "emulated static" cursors its own cursor library is asked for.
-- The answers of the test of a file DSN are iODBC 3.52.16's: 3.52.5 did
-- not know what one is. (tools/ci/tests/test_iodbc.py compares the two
-- with pretend drivers of every kind, and needs no engine.)
--
-- Without the SQLite ODBC driver the tests skip, which is not a pass. CI's
-- database job installs it and sets OXT_REQUIRE_ODBC, and then a driver
-- that is not found is a failure.

local sFolder, sDatabaseFile, sDriver, sID

function odbcDriverFile
   local tFile
   repeat for each line tFile in \
         "/usr/lib/x86_64-linux-gnu/odbc/libsqlite3odbc.so" & return & \
         "/usr/lib/aarch64-linux-gnu/odbc/libsqlite3odbc.so" & return & \
         "/usr/lib/i386-linux-gnu/odbc/libsqlite3odbc.so" & return & \
         "/usr/lib/odbc/libsqlite3odbc.so" & return & \
         "/usr/lib64/libsqlite3odbc.so"
      if there is a file tFile then
         return tFile
      end if
   end repeat
   return empty
end odbcDriverFile

on TestSetup
   TestSkipIfNot "platform", "Linux"
   TestSkipIfNot "database", "odbc"
   put odbcDriverFile() into sDriver
   if sDriver is empty then
      if $OXT_REQUIRE_ODBC is not empty then
         throw "OXT_REQUIRE_ODBC is set and there is no SQLite ODBC driver (the package libsqliteodbc)"
      end if
      -- (a throw the runner reads as a skip, as TestSkipIfNot's is: an
      -- "exit to top" here would leave the runner without its quit)
      throw "SKIP there is no SQLite ODBC driver (the package libsqliteodbc)"
   end if
   TestLoadExternal "revdb"

   put the tempname into sFolder
   create folder sFolder
   put sFolder & "/oxt.db" into sDatabaseFile
   -- The data sources, as a user's ~/.odbc.ini names them: iODBC reads
   -- the file $ODBCINI names when a connection is opened
   put "[ODBC Data Sources]" & return & "oxtsqlite = SQLite3" & return & return & \
         "[oxtsqlite]" & return & "Driver = " & sDriver & return & \
         "Database = " & sDatabaseFile & return into URL ("binfile:" & sFolder & "/odbc.ini")
   put sFolder & "/odbc.ini" into $ODBCINI
   put empty into sID
end TestSetup

on TestTeardown
   if sID is an integer then
      revCloseDatabase sID
   end if
   put empty into sID
   if sFolder is not empty then
      delete file sDatabaseFile
      delete file (sFolder & "/odbc.ini")
      delete folder sFolder
   end if
end TestTeardown

command openAndFill pCursorType
   put revOpenDatabase("odbc", "oxtsqlite", , "", "", pCursorType) into sID
   if sID is not an integer then
      throw "the data source did not open:" && sID
   end if
   revExecuteSQL sID, "CREATE TABLE oxt (id INTEGER PRIMARY KEY, name VARCHAR(40), price DOUBLE, born DATE, note TEXT, raw BLOB)"
   revExecuteSQL sID, "INSERT INTO oxt VALUES (1, 'alpha', 1.5, '2026-12-07', 'first', NULL)"
   revExecuteSQL sID, "INSERT INTO oxt VALUES (2, 'be''ta', 0.1, '1999-01-02', '', X'000102FF')"
   revExecuteSQL sID, "INSERT INTO oxt VALUES (3, NULL, -2.25, NULL, 'a longer note, with a comma', X'')"
end openAndFill

on TestOpenByDataSourceName
   put revOpenDatabase("odbc", "oxtsqlite", , "", "") into sID
   TestAssert "a data source of $ODBCINI opens", sID is an integer
   TestAssert "and is listed as open", sID is among the items of revOpenDatabases()
   TestAssert "its type is odbc, and the database's name as the driver gives it", \
         revDatabaseType(sID) is "odbc,SQLite"
   TestAssert "the connection has no error", revDatabaseConnectResult(sID) is empty
end TestOpenByDataSourceName

on TestOpenByConnectionString
   put revOpenDatabase("odbc", "DRIVER=" & sDriver & ";Database=" & sDatabaseFile, , "", "") into sID
   TestAssert "a connection string naming the driver's file opens", sID is an integer
   revExecuteSQL sID, "CREATE TABLE one (n INTEGER)"
   TestAssert "and takes a statement", the result is 0
   TestAssert "the database is the file named", there is a file sDatabaseFile
end TestOpenByConnectionString

on TestOpenByFileDSN
   local tFile, tMissing
   put sFolder & "/oxt.dsn" into tFile
   put "[ODBC]" & return & "DRIVER = " & sDriver & return & \
         "Database = " & sDatabaseFile & return into URL ("binfile:" & tFile)
   put revOpenDatabase("odbc", "FILEDSN=" & tFile, , "", "") into sID
   delete file tFile
   TestAssert "a file DSN opens", sID is an integer
   revExecuteSQL sID, "CREATE TABLE one (n INTEGER)"
   TestAssert "and takes a statement", the result is 0
   TestAssert "the database is the one the file names", there is a file sDatabaseFile
   put revOpenDatabase("odbc", "FILEDSN=" & sFolder & "/none.dsn", , "", "") into tMissing
   TestAssert "a file DSN that is not there is an error", \
         tMissing begins with "[iODBC][Driver Manager]"
end TestOpenByFileDSN

-- Names in every alphabet: a letter that the native encoding (ISO-8859-1 here)
-- hasn't was a "?" in what the driver got
private function __Opened pSource
   if sID is an integer then
      revCloseDatabase sID
   end if
   put revOpenDatabase("odbc", pSource, , "", "") into sID
   return sID is an integer
end __Opened

private function __WordIn pFile
   if not __Opened("DRIVER=" & sDriver & ";Database=" & pFile) then return sID
   return revDataFromQuery(, , sID, "SELECT word FROM words")
end __WordIn

private command __MakeWord pFile, pWord
   TestAssert "a database for" && quote & pWord & quote && "opens", \
         __Opened("DRIVER=" & sDriver & ";Database=" & pFile)
   revExecuteSQL sID, "CREATE TABLE words (word TEXT)"
   revExecuteSQL sID, "INSERT INTO words VALUES ('" & pWord & "')"
end __MakeWord

private command __DeleteFilesIn pFolder
   repeat for each line tFile in files(pFolder)
      delete file (pFolder & "/" & tFile)
   end repeat
   delete folder pFolder
end __DeleteFilesIn

on TestFileInAnotherAlphabet
   local tFolder, tName, tFiles
   put sFolder & "/" & numToCodepoint(0x0141) & numToCodepoint(0x00F3) & "d" & numToCodepoint(0x017A) into tFolder
   put numToCodepoint(0x65E5) & numToCodepoint(0x672C) & ".db" into tName
   create folder tFolder
   __MakeWord tFolder & "/" & tName, "new"
   put files(tFolder) into tFiles
   TestAssertIs "the file has its name", tFiles, tName
   TestAssertIs "and opens by it", __WordIn(tFolder & "/" & tName), "new"

   -- a file DSN in such a folder
   put "[ODBC]" & return & "DRIVER = " & sDriver & return & \
         "Database = " & sDatabaseFile & return into URL ("binfile:" & tFolder & "/oxt.dsn")
   TestAssert "a file DSN in such a folder opens", __Opened("FILEDSN=" & tFolder & "/oxt.dsn")
   __DeleteFilesIn tFolder
end TestFileInAnotherAlphabet

-- Older versions made the file under the name with the "?". It goes on working,
-- until there is one by the right name
on TestFileThatAnOlderVersionMade
   local tFolder, tName
   put sFolder & "/old" into tFolder
   put numToCodepoint(0x65E5) & numToCodepoint(0x672C) & ".db" into tName
   create folder tFolder
   __MakeWord tFolder & "/??.db", "older"
   TestAssertIs "the older file opens", __WordIn(tFolder & "/" & tName), "older"
   TestAssertIs "and no other one is made", files(tFolder), "??.db"
   __MakeWord tFolder & "/made.db", "right"
   rename file (tFolder & "/made.db") to (tFolder & "/" & tName)
   TestAssertIs "one by the right name goes before it", __WordIn(tFolder & "/" & tName), "right"
   __DeleteFilesIn tFolder
end TestFileThatAnOlderVersionMade

-- A script that encodes the text by itself, which was the only way, gets what it got
on TestFileNamedByAScriptInUTF8
   local tFolder, tName
   put sFolder & "/encoded" into tFolder
   create folder tFolder
   repeat for each item tName in "caf" & numToCodepoint(0x00E9) & ".db," & numToCodepoint(0x65E5) & ".db"
      __MakeWord textEncode(tFolder & "/" & tName, "UTF-8"), "encoded"
      TestAssert "the file has its name", there is a file (tFolder & "/" & tName)
      TestAssertIs "and opens by it", __WordIn(textEncode(tFolder & "/" & tName, "UTF-8")), "encoded"
      TestAssertIs "and as it is", __WordIn(tFolder & "/" & tName), "encoded"
   end repeat
   __DeleteFilesIn tFolder
end TestFileNamedByAScriptInUTF8

on TestDataSourceInAnotherAlphabet
   local tName
   put "B" & numToCodepoint(0x00FC) & "ro " & numToCodepoint(0x65E5) into tName
   put textEncode("[ODBC Data Sources]" & return & tName & " = SQLite3" & return & return & \
         "[" & tName & "]" & return & "Driver = " & sDriver & return & \
         "Database = " & sDatabaseFile & return, "UTF-8") into URL ("binfile:" & sFolder & "/odbc.ini")
   TestAssert "a data source with such a name opens", __Opened(tName)
   TestAssert "one by another name does not", not __Opened("x" & tName)
   TestAssert "and the error is iODBC's (" & sID & ")", \
         sID is "[iODBC][Driver Manager]Data source name not found and no default driver specified. Driver could not be loaded"
end TestDataSourceInAnotherAlphabet

on TestOpenFailures
   local tResult
   put revOpenDatabase("odbc", "oxt-no-such-source", , "", "") into tResult
   TestAssert "a data source that is not there: iODBC's own words", \
         tResult is "[iODBC][Driver Manager]Data source name not found and no default driver specified. Driver could not be loaded"
   put revOpenDatabase("odbc", "DRIVER=/oxt/no/such/driver.so;Database=" & sDatabaseFile, , "", "") into tResult
   TestAssert "a driver file that is not there does not open", tResult is not an integer
   TestAssert "and iODBC says the driver could not be loaded", \
         tResult begins with "[iODBC][Driver Manager]" and tResult contains "could not be loaded"
   put revOpenDatabase("odbc", "oxtsqlite", , "", "") into sID
   TestAssert "a connection that opens then has no error", \
         sID is an integer and revDatabaseConnectResult(sID) is empty
end TestOpenFailures

on TestStatements
   openAndFill empty
   revExecuteSQL sID, "UPDATE oxt SET price = price * 2 WHERE id < 3"
   TestAssert "an UPDATE gives the rows it changed", the result is 2
   revExecuteSQL sID, "DELETE FROM oxt WHERE id = 99"
   TestAssert "a DELETE of nothing gives 0", the result is 0
   revExecuteSQL sID, "SELEKT nothing"
   TestAssert "a statement that is wrong: the driver's words, through iODBC", \
         the result is "near " & quote & "SELEKT" & quote & ": syntax error (1)"
   TestAssert "and the connection holds them", \
         revDatabaseConnectResult(sID) is "near " & quote & "SELEKT" & quote & ": syntax error (1)"
   revExecuteSQL sID, "INSERT INTO oxt VALUES (1, 'again', 0, NULL, NULL, NULL)"
   TestAssert "a key used twice: the driver's words", the result is "UNIQUE constraint failed: oxt.id (19)"
   TestAssert "the tables are listed", revDatabaseTableNames(sID) is "oxt"
end TestStatements

on TestPlaceholders
   -- (A number that no value has gives an empty text with this driver, and :0
   -- is left out. 4294967295 is -1 for the driver, which looked it up in the
   -- memory before the values)
   local tText, tOther
   openAndFill empty
   put "one" into tText
   put "two" into tOther
   revExecuteSQL sID, "INSERT INTO oxt (id, name, note) VALUES (4, :2, :1)", "tText", "tOther"
   TestAssert "the values in the order the query names them", \
         revDataFromQuery(tab, "|", sID, "SELECT name, note FROM oxt WHERE id = 4") is "two" & tab & "one"
   revExecuteSQL sID, "INSERT INTO oxt (id, name, note) VALUES (5, :3, :4294967295)", "tText", "tOther"
   TestAssert "a number no value has is an empty text", \
         revDataFromQuery(tab, "|", sID, "SELECT id, name, length(name), note, length(note) FROM oxt WHERE id = 5") is \
         "5" & tab & tab & "0" & tab & tab & "0"
   revExecuteSQL sID, "INSERT INTO oxt (id, name) VALUES (6, :0)", "tText", "tOther"
   TestAssert "nothing is stored for :0", \
         revDataFromQuery(tab, "|", sID, "SELECT count(*) FROM oxt WHERE id = 6") is 0
end TestPlaceholders

on TestDataFromQuery
   local tData
   openAndFill empty
   put revDataFromQuery(tab, "|", sID, "SELECT id, name, price, born, note FROM oxt ORDER BY id") into tData
   TestAssert "text, numbers, dates and NULLs as text", tData is \
         "1" & tab & "alpha" & tab & "1.5" & tab & "2026-12-07" & tab & "first" & "|" & \
         "2" & tab & "be'ta" & tab & "0.1" & tab & "1999-01-02" & tab & "|" & \
         "3" & tab & tab & "-2.25" & tab & tab & "a longer note, with a comma"
   put revDataFromQuery(tab, "|", sID, "SELECT count(*), sum(price), max(name) FROM oxt") into tData
   TestAssert "what the database works out", tData is "3" & tab & "-0.65" & tab & "be'ta"
   put revDataFromQuery(tab, "|", sID, "SELECT id FROM oxt WHERE id > 100") into tData
   TestAssert "no rows is empty", tData is empty
   put revDataFromQuery(tab, "|", sID, "SELECT nothing FROM nowhere") into tData
   TestAssert "a query that is wrong: the driver's words", \
         tData is "revdberr,near " & quote & "nothing" & quote & ": syntax error (1)"
end TestDataFromQuery

-- A cursor of each kind: the columns, the records and moving among them.
-- No kind counts its records with this driver (-1).
command checkCursor pCursorType, pRecords, pMoves
   local tCursor, tLabel
   put "(" & pCursorType & ")" into tLabel
   openAndFill pCursorType
   put revQueryDatabase(sID, "SELECT id, name, price, born, note, raw FROM oxt ORDER BY id") into tCursor
   TestAssert "the query opens a cursor" && tLabel, tCursor is an integer
   if tCursor is not an integer then
      TestDiagnostic tCursor
      exit checkCursor
   end if
   TestAssert "the columns' names" && tLabel, revDatabaseColumnNames(tCursor) is "id,name,price,born,note,raw"
   TestAssert "the columns' types" && tLabel, revDatabaseColumnTypes(tCursor) is "INTEGER,STRING,DOUBLE,DATE,STRING,BLOB"
   TestAssert "the columns' lengths" && tLabel, revDatabaseColumnLengths(tCursor) is "12,42,56,12,64001,64000"
   TestAssert "the number of columns" && tLabel, revDatabaseColumnCount(tCursor) is 6
   TestAssert "the number of records" && tLabel, revNumberOfRecords(tCursor) is pRecords
   TestAssert "it starts on the first record" && tLabel, revCurrentRecord(tCursor) is 0
   TestAssert "a column by its name" && tLabel, revDatabaseColumnNamed(tCursor, "name") is "alpha"
   TestAssert "a column by its number" && tLabel, revDatabaseColumnNumbered(tCursor, 3) is "1.5"
   TestAssert "a NULL is empty" && tLabel, revDatabaseColumnNamed(tCursor, "raw") is empty
   TestAssert "and is said to be NULL" && tLabel, revDatabaseColumnIsNull(tCursor, 6)
   revMoveToNextRecord tCursor
   TestAssert "the next record" && tLabel, the result and revDatabaseColumnNamed(tCursor, "name") is "be'ta"
   TestAssert "an empty text is not NULL" && tLabel, \
         revDatabaseColumnNamed(tCursor, "note") is empty and not revDatabaseColumnIsNull(tCursor, 5)
   -- Bytes come into a variable the script names; asked for as the
   -- function's value they come empty (as LiveCode's driver gave them)
   local tRaw, tHeld
   put revDatabaseColumnNamed(tCursor, "raw") into tRaw
   TestAssert "bytes asked for as a value come empty" && tLabel, tRaw is empty
   get revDatabaseColumnNamed(tCursor, "raw", "tHeld")
   TestAssert "bytes come into a variable as they were stored" && tLabel, \
         it is empty and tHeld is numToByte(0) & numToByte(1) & numToByte(2) & numToByte(255)
   revMoveToNextRecord tCursor
   TestAssert "the last record" && tLabel, revDatabaseColumnNamed(tCursor, "price") is "-2.25"
   TestAssert "a NULL name" && tLabel, revDatabaseColumnIsNull(tCursor, 2)
   TestAssert "it is the end's neighbour, not the end" && tLabel, not revQueryIsAtEnd(tCursor)
   revMoveToNextRecord tCursor
   TestAssert "there is no record after it" && tLabel, the result is false
   TestAssert "and that is the end" && tLabel, revQueryIsAtEnd(tCursor)
   -- Going back is what the kinds of cursor differ in. What each move
   -- says, the name or price the cursor then gives and the record it
   -- says it is on are held as they are, the negative record numbers of
   -- a static cursor too: a script may have been written around them.
   local tMoves
   revMoveToFirstRecord tCursor
   put the result & "," & revDatabaseColumnNamed(tCursor, "name") & "," & revCurrentRecord(tCursor) into tMoves
   revMoveToLastRecord tCursor
   put ";" & the result & "," & revDatabaseColumnNamed(tCursor, "price") & "," & revCurrentRecord(tCursor) after tMoves
   revMoveToPreviousRecord tCursor
   put ";" & the result & "," & revDatabaseColumnNamed(tCursor, "name") & "," & revCurrentRecord(tCursor) after tMoves
   TestDiagnostic "moves" && tLabel & ":" && tMoves
   TestAssert "to the first, the last and the one before it" && tLabel, tMoves is pMoves
   revCloseCursor tCursor
   TestAssert "the cursor closes" && tLabel, the result is empty
end checkCursor

on TestForwardOnlyCursor
   checkCursor "forward only", -1, "false,,3;false,-2.25,3;false,,3"
end TestForwardOnlyCursor

on TestStaticCursor
   checkCursor "static", -1, "true,alpha,0;true,-2.25,-2;true,be'ta,-3"
end TestStaticCursor

on TestEmulatedStaticCursor
   checkCursor "emulated static", -1, "true,alpha,0;true,-2.25,-2;true,be'ta,-3"
end TestEmulatedStaticCursor

on TestDefaultCursor
   -- (no kind named is forward only)
   checkCursor empty, -1, "false,,3;false,-2.25,3;false,,3"
end TestDefaultCursor

on TestTextBeyondASCII
   local tText, tData
   openAndFill empty
   -- e acute, a Greek alpha, a Cyrillic zhe, a CJK character
   put "caf" & numToCodepoint(0xE9) && numToCodepoint(0x3B1) && numToCodepoint(0x416) && numToCodepoint(0x4E16) into tText
   revExecuteSQL sID, "INSERT INTO oxt VALUES (10, '" & tText & "', 0, NULL, NULL, NULL)"
   TestAssert "text beyond ASCII is stored", the result is 1
   put revDataFromQuery(tab, return, sID, "SELECT name, length(name) FROM oxt WHERE id = 10") into tData
   set the itemDelimiter to tab
   TestAssert "and the database counted its characters, not its bytes", item 2 of tData is 10
   -- The statement goes to the driver in the native encoding, so a
   -- character outside it is a "?" in the database (as it always was);
   -- the accented letter, which is in it, comes back whole
   TestAssert "a native accented letter comes back, the others as ?", \
         item 1 of tData is "caf" & numToCodepoint(0xE9) && "?" && "?" && "?"
end TestTextBeyondASCII

-- A text that is longer than revDB's buffer, or than its column, comes in
-- pieces; the last one lost its last character, and there was a zero
-- between those of a longer text
on TestLongText
   local tText, tId, tLength, tCursor
   openAndFill empty
   put 20 into tId
   repeat for each item tLength in "30,63999,64000,64001,90000,150000,200000"
      put empty into tText
      repeat until the length of tText >= tLength
         put "0123456789abcdefghijklmnopqrstuvwxyz" after tText
      end repeat
      put char 1 to tLength of tText into tText
      revExecuteSQL sID, "INSERT INTO oxt VALUES (" & tId & ", 'x', 0, NULL, '" & tText & "', NULL)"
      TestAssert "a text of" && tLength && "characters is stored", the result is 1
      TestAssert "and comes back whole", \
            revDataFromQuery(tab, return, sID, "SELECT note FROM oxt WHERE id =" && tId) is tText
      add 1 to tId
   end repeat

   put "a name of more characters than the forty that its column has, whole" into tText
   revExecuteSQL sID, "INSERT INTO oxt VALUES (30, '" & tText & "', 0, NULL, NULL, NULL)"
   put revQueryDatabase(sID, "SELECT name FROM oxt WHERE id = 30") into tCursor
   TestAssert "a text longer than its column comes back whole", \
         revDatabaseColumnNamed(tCursor, "name") is tText
   TestAssert "and the column's length is the same as before", revDatabaseColumnLengths(tCursor) is 42
   revCloseCursor tCursor
end TestLongText

on TestTwoConnections
   local tOther, tData
   openAndFill empty
   put revOpenDatabase("odbc", "oxtsqlite", , "", "") into tOther
   TestAssert "a second connection to the source opens", tOther is an integer and tOther is not sID
   put revDataFromQuery(tab, "|", tOther, "SELECT count(*) FROM oxt") into tData
   TestAssert "and sees what the first stored", tData is 3
   revCloseDatabase tOther
   TestAssert "closing it leaves the first open", sID is among the items of revOpenDatabases()
   put revDataFromQuery(tab, "|", sID, "SELECT count(*) FROM oxt") into tData
   TestAssert "and working", tData is 3
end TestTwoConnections
