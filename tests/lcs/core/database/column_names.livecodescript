Script "TestColumnNames"

/*
Copyright (C) 2027 OXT-Beyond contributors.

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

-- revDB knows a column by the first 249 characters of its name.

on TestLongColumnNames
   local tID, tCursor, tName, tKnown
   TestSkipIfNot "database", "sqlite"
   TestLoadExternal "revdb"
   put revOpenDatabase("sqlite", ":memory:") into tID
   repeat for each item tLength in "248,249,250,251,255,256,300,5000"
      put _Repeated("n", tLength) into tName
      put char 1 to 249 of tName into tKnown
      revExecuteSQL tID, "CREATE TABLE names_" & tLength & " (" & tName & " TEXT, b TEXT)"
      revExecuteSQL tID, "INSERT INTO names_" & tLength & " VALUES ('one', 'two')"
      TestAssert "the names of a table with one of" && tLength && "characters", \
            revDatabaseColumnNames(tID, "names_" & tLength) is tKnown & ",b"
      put revQueryDatabase(tID, "SELECT * FROM names_" & tLength) into tCursor
      TestAssert "and of its records", revDatabaseColumnNames(tCursor) is tKnown & ",b"
      TestAssert "the value of the column", revDatabaseColumnNamed(tCursor, tKnown) is "one"
      TestAssert "and of the one beside it", revDatabaseColumnNamed(tCursor, "b") is "two"
      revCloseCursor tCursor
   end repeat
   revCloseDatabase tID
end TestLongColumnNames

private function _Repeated pText, pTimes
   local tText
   repeat pTimes
      put pText after tText
   end repeat
   return tText
end _Repeated
