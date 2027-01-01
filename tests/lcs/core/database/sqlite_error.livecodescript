script "TestSQLiteError"
-- Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
-- (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
-- Seth Morrow (2027); its Git history and CHANGELOG.md say what changed.

local sDatabaseID, sDatabaseFile

on TestSetup
	TestSkipIfNot "database", "sqlite"
	TestSkipIfNot "external", "revsecurity"

	TestLoadExternal "revdb"

	put the tempname into sDatabaseFile
	put revOpenDatabase("sqlite",sDatabaseFile,,,,) into sDatabaseID
	revExecuteSQL sDatabaseID, \
		"CREATE TABLE FOO (ROWID INTEGER PRIMARY KEY, VALUE TEXT);"
end TestSetup

on TestTeardown
	revCloseDatabase sDatabaseID
	delete file sDatabaseFile
end TestTeardown

on TestErrorWithPercentInQuery
	revExecuteSQL sDatabaseID, "INSERT INTO FOO VALUES (1, 'oh look a %s');"
	-- use query here because the error message includes the query
	get revDataFromQuery(comma, return, sDatabaseID, \
		"INSERT INTO FOO VALUES (1, 'oh look a %s');")
	TestAssert "check error with '%s' in query", \
		the result contains "'oh look a %s'"
end TestErrorWithPercentInQuery

-- (The names of the drivers were put together in a place for thirty characters)
on TestErrorWithLongDatabaseType
	local tType
	repeat 400 times
		put "x" after tType
	end repeat
	TestAssert "a database type that is too long to be one", \
		revOpenDatabase(tType, sDatabaseFile) is "revdberr,invalid database type"
end TestErrorWithLongDatabaseType

-- It is the variable. (It was taken for an element of an array whose name went on behind the
-- text, which ended the engine.)
on TestVariableWithoutItsBracket
	local tValue
	put "a value" into tValue
	revExecuteSQL sDatabaseID, "INSERT INTO FOO VALUES (2, :1);", "tValue["
	TestAssert "the name of a variable that ends in a bracket", \
		revDataFromQuery(comma, return, sDatabaseID, "SELECT count(*) FROM FOO WHERE VALUE = 'a value'") is 1
end TestVariableWithoutItsBracket
