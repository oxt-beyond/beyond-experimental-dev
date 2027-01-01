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
