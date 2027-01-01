Script "TestSQLiteValues"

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

-- The text a script gets back from SQLite for numbers, as SQLite 3.51
-- writes it. revDB reads every value as text (sqlite3_column_text), so
-- SQLite's own number-to-text conversion decides what a script sees.
-- SQLite 3.53.0 changed it from 15 significant digits to 17: under it
-- "SELECT 0.1 + 0.2" gives 0.30000000000000004 and "4.35 * 100" gives
-- 434.99999999999994, where 3.51 gives 0.3 and 435.0. These tests hold
-- the 3.51 answers, so that an update of thirdparty/libsqlite that would
-- change them fails here first (OXT-Beyond moved from 3.51.1 to 3.51.3,
-- whose answers are the same, in 0.2.7-rc.6.18). The expected text was
-- produced by SQLite 3.51.1, the version 0.2.7-rc.6.17 shipped.
--
-- OXT-Beyond 0.2.8-dp.2 moved to SQLite 3.54.1 and kept these answers:
-- the driver sets SQLITE_DBCONFIG_FP_DIGITS to 15 on every connection
-- (thirdparty/libsqlite/src/sqlitedataset.cpp), and OXT-Beyond's change
-- in sqlite3.c makes quote() and the JSON functions follow it, as they
-- wrote 15 digits too (thirdparty/libsqlite/ORIGIN). Without the setting
-- most of these tests fail; without the change in sqlite3.c, TestCastAndJSON,
-- TestJSONArrays and TestQuote do (checked with the 3.54.1 amalgamation). 3.54.1 rounds the 15th
-- digit of a number above about 1e29 or below about 1e-29 correctly where
-- 3.51 was sometimes one off; no test here depends on that.

local sDatabaseID, sDatabaseFile

on TestSetup
   TestSkipIfNot "database", "sqlite"
   TestLoadExternal "revdb"
   put the tempname into sDatabaseFile
   put revOpenDatabase("sqlite", sDatabaseFile,,,,) into sDatabaseID
   if sDatabaseID is not an integer then
      throw "the database did not open:" && sDatabaseID
   end if
   revExecuteSQL sDatabaseID, "CREATE TABLE oxt_values (id INTEGER, r REAL, t TEXT, n NUMERIC)"
   revExecuteSQL sDatabaseID, "INSERT INTO oxt_values VALUES (1, 0.1, '0.1', '1.10')"
   revExecuteSQL sDatabaseID, "INSERT INTO oxt_values VALUES (2, 1.0/3, 'x', 3.0)"
   revExecuteSQL sDatabaseID, "INSERT INTO oxt_values VALUES (3, 100.0, '1e3', 2.5)"
   revExecuteSQL sDatabaseID, "INSERT INTO oxt_values VALUES (4, 9007199254740993, 'abc', '9007199254740993')"
end TestSetup

on TestTeardown
   revCloseDatabase sDatabaseID
   delete file sDatabaseFile
end TestTeardown

private function __Query pSQL
   return revDataFromQuery(tab, return, sDatabaseID, pSQL)
end __Query

private command __AssertQuery pDescription, pSQL, pExpected
   local tActual
   put __Query(pSQL) into tActual
   TestDiagnostic pSQL && "->" && tActual
   TestAssert pDescription, tActual is pExpected
end __AssertQuery

on TestRealLiterals
   __AssertQuery "real literals keep 15 significant digits", \
         "SELECT 0.1, 0.1 + 0.2, 1.0/3, 2.0/3, 123456789.123456789", \
         "0.1" & tab & "0.3" & tab & "0.333333333333333" & tab & \
         "0.666666666666667" & tab & "123456789.123457"
end TestRealLiterals

on TestRealArithmetic
   __AssertQuery "arithmetic on reals is rounded to 15 digits", \
         "SELECT 4.35 * 100, 1.1 * 1.1, 100 * 1.1, 0.07 * 100, 3.3 / 1.1, 1 - 0.9", \
         "435.0" & tab & "1.21" & tab & "110.0" & tab & "7.0" & tab & "3.0" & tab & "0.1"
end TestRealArithmetic

on TestLargeAndSmallReals
   __AssertQuery "large and small reals use the exponent form", \
         "SELECT 1e15, 1e16, 1e100, 1.5e-7, 12345678901234567890.0", \
         "1.0e+15" & tab & "1.0e+16" & tab & "1.0e+100" & tab & "1.5e-07" & tab & \
         "1.23456789012346e+19"
end TestLargeAndSmallReals

on TestStoredValues
   __AssertQuery "stored values come back as they did", \
         "SELECT id, r, t, n FROM oxt_values ORDER BY id", \
         "1" & tab & "0.1" & tab & "0.1" & tab & "1.1" & return & \
         "2" & tab & "0.333333333333333" & tab & "x" & tab & "3" & return & \
         "3" & tab & "100.0" & tab & "1e3" & tab & "2.5" & return & \
         "4" & tab & "9.00719925474099e+15" & tab & "abc" & tab & "9007199254740993"
end TestStoredValues

on TestAggregates
   __AssertQuery "sums and averages of reals", \
         "SELECT sum(r), avg(r) FROM oxt_values WHERE id < 4", \
         "100.433333333333" & tab & "33.4777777777778"
   __AssertQuery "group_concat of reals", \
         "SELECT group_concat(r, ',') FROM oxt_values WHERE id < 4", \
         "0.1,0.333333333333333,100.0"
end TestAggregates

on TestCastAndJSON
   __AssertQuery "CAST of a real to text", \
         "SELECT CAST(1.0/3 AS TEXT), 'a' || 1.5", \
         "0.333333333333333" & tab & "a1.5"
   __AssertQuery "reals in JSON", \
         "SELECT json_object('a', 0.1, 'b', 1.0/3)", \
         "{" & quote & "a" & quote & ":0.1," & quote & "b" & quote & ":0.333333333333333}"
end TestCastAndJSON

-- A column that the row does not have. revDatabaseColumnIsNull took a number
-- below 0 as any other, and the engine ended at what lay in memory there
on TestColumnsThatAreNotThere
   local tCursor, tColumn, tValue
   put revQueryDatabase(sDatabaseID, "SELECT NULL AS n, 'x' AS x") into tCursor
   TestAssert "the cursor opens", tCursor is an integer
   TestAssert "the first column is NULL", revDatabaseColumnIsNull(tCursor, 1)
   TestAssert "the second is not", not revDatabaseColumnIsNull(tCursor, 2)
   TestAssert "column 0 is the first one", revDatabaseColumnIsNull(tCursor, 0)
   repeat for each item tColumn in "-1,-2,-1000,3,99"
      TestAssert "column" && tColumn && "is not NULL", not revDatabaseColumnIsNull(tCursor, tColumn)
   end repeat
   repeat for each item tColumn in "-1,-2,-1000,0,3,99"
      put "as it was" into tValue
      put revDatabaseColumnNumbered(tCursor, tColumn) into tValue
      TestDiagnostic "column" && tColumn & ":" && tValue
      TestAssert "column" && tColumn && "has no value", tValue is empty or tValue begins with "revdberr"
   end repeat
   revCloseCursor tCursor
end TestColumnsThatAreNotThere

on TestCursorValues
   -- A cursor (revQueryDatabase) reads values through another path of
   -- the driver (sqlitedataset), which must agree with revDataFromQuery.
   local tCursor, tValue
   put revQueryDatabase(sDatabaseID, "SELECT r FROM oxt_values WHERE id = 2") into tCursor
   TestAssert "the cursor opens", tCursor is an integer
   put revDatabaseColumnNamed(tCursor, "r") into tValue
   revCloseCursor tCursor
   TestAssert "a cursor reads a real as revDataFromQuery does", tValue is "0.333333333333333"
end TestCursorValues

on TestJSONArrays
   __AssertQuery "reals in JSON arrays", \
         "SELECT json_array(0.1 + 0.2, 4.35 * 100, 1e100, -0.5)", \
         "[0.3,435.0,1.0e+100,-0.5]"
   __AssertQuery "json_group_array of reals", \
         "SELECT json_group_array(r) FROM oxt_values WHERE id < 4", \
         "[0.1,0.333333333333333,100.0]"
   __AssertQuery "a real read from JSON text", \
         "SELECT json_extract('[0.30000000000000004]', '$[0]')", \
         "0.3"
end TestJSONArrays

on TestQuote
   -- quote() writes a real with 15 digits when they give the value back
   __AssertQuery "quote() of reals that 15 digits hold", \
         "SELECT quote(0.1), quote(100.0), quote(1e100), quote(-2.5), quote(4.35)", \
         "0.1" & tab & "100.0" & tab & "1.0e+100" & tab & "-2.5" & tab & "4.35"
   -- and otherwise in the exponent form, which gives the value back. SQLite
   -- 3.51 wrote 19 digits there (3.333333333333333148e-01) and 3.54.1
   -- writes 18 (3.33333333333333315e-01), so only the form is pinned.
   __AssertQuery "quote() of a real that 15 digits do not hold", \
         "SELECT quote(1.0/3) LIKE '3.33333333333333%e-01', CAST(quote(1.0/3) AS REAL) = 1.0/3", \
         "1" & tab & "1"
end TestQuote

on TestNumbersFromText
   -- Text read as a number, then written back as text
   __AssertQuery "text cast to a real", \
         "SELECT CAST('0.1' AS REAL), CAST('4.35' AS REAL) * 100, '0.1' + '0.2', CAST('1e-7' AS REAL)", \
         "0.1" & tab & "435.0" & tab & "0.3" & tab & "1.0e-07"
end TestNumbersFromText

on TestTextOfAVariable
   -- An accent that stands alone in a text becomes a part of its letter for an external.
   -- The text had its old length then, and bytes from behind it went into the database
   local tText, tWanted, tDatabaseID, tCursor, tBytes
   repeat 40
      put "e" & numToCodepoint(0x0301) after tText
      put textEncode(numToCodepoint(0xE9), "native") after tWanted
   end repeat
   put revOpenDatabase("sqlite", sDatabaseFile, "binary",,,) into tDatabaseID
   revExecuteSQL tDatabaseID, "INSERT INTO oxt_values (id, t) VALUES (5, :1)", "*btText"
   put revQueryDatabase(tDatabaseID, "SELECT t FROM oxt_values WHERE id = 5") into tCursor
   get revDatabaseColumnNumbered(tCursor, 1, "tBytes")
   revCloseCursor tCursor
   revCloseDatabase tDatabaseID
   TestDiagnostic "bytes:" && the number of bytes of tBytes
   TestAssert "the text and no more", tBytes is tWanted
end TestTextOfAVariable

on TestNoRecords
   -- A query that finds nothing has its columns and no value for them
   local tCursor, tValue
   put revQueryDatabase(sDatabaseID, "SELECT id, t FROM oxt_values WHERE id = 99") into tCursor
   TestAssert "a cursor", tCursor is an integer
   TestAssert "its columns", revDatabaseColumnNames(tCursor) is "id,t"
   TestAssert "no records", revNumberOfRecords(tCursor) is 0
   TestAssert "a column by its number", revDatabaseColumnNumbered(tCursor, 2) is empty
   TestAssert "a column by its name", revDatabaseColumnNamed(tCursor, "t") is empty
   put "before" into tValue
   get revDatabaseColumnNumbered(tCursor, 2, "tValue")
   TestAssert "a column into a variable", tValue is empty
   revCloseCursor tCursor
   TestAssert "the list of them", \
         revDataFromQuery(,, sDatabaseID, "SELECT id, t FROM oxt_values WHERE id = 99") is empty
   -- (a list can also start with a value of no length)
   TestAssert "values without a text", \
         revDataFromQuery(comma, "|", sDatabaseID, "SELECT '', NULL, 'x', '' UNION ALL SELECT '', '', '', ''") is ",,x,|,,,"
   TestAssert "one value without a text", \
         revDataFromQuery(,, sDatabaseID, "SELECT ''") is empty
end TestNoRecords

on TestPlaceholdersWithoutAValue
   -- :1 is the first value. A placeholder whose number no value has is left
   -- out of the query. (The last number is -1 for the driver, which looked it
   -- up in the memory before the values)
   local tText, tOther, tResult
   put "one" into tText
   put "two" into tOther
   revExecuteSQL sDatabaseID, "INSERT INTO oxt_values (id, t) VALUES (:2, :1)", "tText", "tOther"
   TestAssert "the values in the order the query names them", the result is 1
   TestAssert "are stored", __Query("SELECT id, t FROM oxt_values WHERE t = 'one'") is "two" & tab & "one"
   repeat for each item tNumber in "0,3,99,4294967295"
      revExecuteSQL sDatabaseID, "INSERT INTO oxt_values (id, t) VALUES (99, :" & tNumber & ")", "tText", "tOther"
      put the result into tResult
      TestDiagnostic ":" & tNumber && "->" && tResult
      TestAssert "no value has the number :" & tNumber, tResult is not empty and tResult is not an integer
      TestAssert "and nothing is stored for :" & tNumber, __Query("SELECT count(*) FROM oxt_values WHERE id = 99") is 0
   end repeat
end TestPlaceholdersWithoutAValue
