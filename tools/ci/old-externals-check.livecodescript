script "oxt_old_externals"
-- What externals made years ago do in the engine that runs this script.
--
-- An external is a library that a compiler of its own day made, and the
-- engine calls it, and is called back by it, through tables of C functions;
-- revDB and its database drivers call each other through C++ classes as
-- well. This script loads the externals of a folder and uses them that way:
-- arguments and results, an error the external reports, a variable it reads
-- and one it writes, arrays, binary data, and the messages it sends to the
-- script while its own call is running.
--
-- tools/ci/old_externals_check.py runs it, says which externals and which
-- drivers, and where the old ones come from. It uses only what the
-- externals of LiveCode Community 9.6.3 (2021) have, with the results they
-- gave, so what fails here is what a stack with old externals would meet.
-- Every value is printed, so that two runs can be compared line by line.
--
-- Environment variables:
--    OXT_EXTERNALS        the externals to load and use, comma-separated,
--                         of revxml, revzip, revdb, revspeech
--    OXT_EXTERNALS_DIR    the folder they are in
--    OXT_DRIVERS_DIR      the folder revDB's database drivers are in
--    OXT_DRIVERS          the drivers to load, comma-separated, of
--                         dbsqlite, dbmysql, dbodbc, dbpostgresql
--    OXT_EXTERNAL_SUFFIX  .dll (the default), .so or .bundle
--    OXT_WORK_DIR         a folder to write in
--
-- One PASS or FAIL line a check, then a SUMMARY line; the exit status is
-- the number of failed checks.

local sFails, sPasses
-- What the externals sent back while they worked
local sMessages, sCancel

command check pName, pOK, pDetail
   if pOK then
      add 1 to sPasses
      write "PASS " & pName & ": " & shown(pDetail) & return to stdout
   else
      add 1 to sFails
      write "FAIL " & pName & ": " & shown(pDetail) & return to stdout
   end if
end check

-- A value on one line, with what cannot be printed written out
private function shown pText
   local tOut, tCode
   if the number of chars in pText > 300 then
      put the number of chars in pText & " chars" into pText
   end if
   repeat for each char tChar in pText
      put charToNum(tChar) into tCode
      if tChar is return then
         put "\n" after tOut
      else if tCode < 32 or tCode > 126 then
         put "\x" & toLower(char -2 to -1 of ("0" & baseConvert(tCode, 10, 16))) after tOut
      else
         put tChar after tOut
      end if
   end repeat
   return "[" & tOut & "]"
end shown

on startup
   local tFolder, tSuffix, tList, tPaths, tNames
   put 0 into sFails
   put 0 into sPasses
   try
      put $OXT_EXTERNALS_DIR into tFolder
      replace "\" with "/" in tFolder
      put $OXT_EXTERNAL_SUFFIX into tSuffix
      if tSuffix is empty then put ".dll" into tSuffix
      put $OXT_EXTERNALS into tList
      write "INFO version=" & the version & " build=" & the buildNumber & " platform=" & the platform & " processor=" & the processor & return to stdout
      write "INFO externals=" & tList & " from " & tFolder & return to stdout
      repeat for each item tName in tList
         put tFolder & "/" & tName & tSuffix & return after tPaths
      end repeat
      delete char -1 of tPaths
      set the externals of the templateStack to tPaths
      create stack "oxt_external_host"
      reset the templateStack
      start using stack "oxt_external_host"
      put the externalFunctions of stack "oxt_external_host" & return & the externalCommands of stack "oxt_external_host" into tNames
      -- The messages an external sends go to the current card of the
      -- topStack; this script is in the message path behind it
      start using me
      repeat for each item tName in tList
         switch tName
            case "revxml"
               check "revXML is loaded", "revXMLCreateTree" is among the lines of tNames, "revXMLCreateTree" is among the lines of tNames
               checkXML
               break
            case "revzip"
               check "revZip is loaded", "revZipOpenArchive" is among the lines of tNames, "revZipOpenArchive" is among the lines of tNames
               checkZip
               break
            case "revdb"
               check "revDB is loaded", "revOpenDatabase" is among the lines of tNames, "revOpenDatabase" is among the lines of tNames
               checkDatabases
               break
            case "revspeech"
               check "revSpeech is loaded", "revSpeechVoices" is among the lines of tNames, "revSpeechVoices" is among the lines of tNames
               checkSpeech
               break
            default
               check "an external this script knows", false, tName
         end switch
      end repeat
   catch tError
      check "no script error", false, tError
   end try
   write "SUMMARY passed=" & sPasses & " failed=" & sFails & return to stdout
   quit sFails
end startup

-- revXML ---------------------------------------------------------------------

private command checkXML
   local tXML, tTree, tValue, tPath, tNative
   try
      put "<library name='city'><book id='1'><title>Moby Dick</title><pages>635</pages></book>" & \
            "<book id='2'><title>Emma &amp; Co</title></book><empty/></library>" into tXML
      put revXMLCreateTree(tXML, true, true, false) into tTree
      check "revXML makes a tree", tTree is an integer, tTree
      put revXMLRootNode(tTree) into tValue
      check "revXML root", tValue is "library", tValue
      put revXMLChildNames(tTree, "/library", return, empty, true) into tValue
      check "revXML child names", tValue is ("book[1]" & return & "book[2]" & return & "empty[1]"), tValue
      put revXMLNumberOfChildren(tTree, "/library", "book", 0) into tValue
      check "revXML number of children", tValue is 2, tValue
      put revXMLNodeContents(tTree, "/library/book[2]/title") into tValue
      check "revXML node contents", tValue is "Emma & Co", tValue
      put revXMLAttribute(tTree, "/library/book[2]", "id") into tValue
      check "revXML attribute", tValue is "2", tValue
      put revXMLAttributes(tTree, "/library/book[1]", tab, return) into tValue
      check "revXML attributes", tValue is ("id" & tab & "1"), tValue
      put revXMLAttributeValues(tTree, "/library", "book", "id", comma, -1) into tValue
      check "revXML attribute values", tValue is "1,2", tValue
      put revXMLFirstChild(tTree, "/library") & comma & revXMLNextSibling(tTree, "/library/book[1]") & comma & \
            revXMLPreviousSibling(tTree, "/library/book[2]") & comma & revXMLParent(tTree, "/library/book[2]/title") into tValue
      check "revXML relatives", tValue is "/library/book[1],/library/book[2],/library/book[1],/library/book[2]", tValue
      put revXMLMatchingNode(tTree, "/library", "book", "id", "2", -1) into tValue
      check "revXML matching node", tValue is "/library/book[2]", tValue

      -- Changes
      revXMLAddNode tTree, "/library", "book", "Persuasion"
      check "revXML adds a node", the result is "/library/book[3]" and revXMLNodeContents(tTree, "/library/book[3]") is "Persuasion", the result
      revXMLSetAttribute tTree, "/library/book[3]", "id", "3"
      check "revXML sets an attribute", the result is empty and revXMLAttribute(tTree, "/library/book[3]", "id") is "3", the result
      revXMLPutIntoNode tTree, "/library/book[3]", "1 < 2"
      check "revXML puts text into a node", the result is empty and revXMLNodeContents(tTree, "/library/book[3]") is "1 < 2", the result
      revXMLDeleteNode tTree, "/library/book[1]/pages"
      check "revXML deletes a node", the result is empty, the result
      revXMLAppend tTree, "/library/empty", "<extra a='b'>t</extra>"
      check "revXML appends XML", the result is "/library/empty/extra", the result
      put revXMLText(tTree, "/library") into tValue
      check "revXML writes the tree", tValue is ("<library name=" & quote & "city" & quote & "><book id=" & quote & "1" & quote & \
            "><title>Moby Dick</title></book><book id=" & quote & "2" & quote & "><title>Emma &amp; Co</title></book><empty><extra a=" & \
            quote & "b" & quote & ">t</extra></empty><book id=" & quote & "3" & quote & ">1 &lt; 2</book></library>"), tValue

      -- Queries
      put revXMLEvaluateXPath(tTree, "/library/book[@id='2']") into tPath
      check "revXML XPath", tPath is ("/library/book[2]" & return), tPath
      put revXMLDataFromXPathQuery(tTree, "/library/book/title", ",", "|") into tValue
      check "revXML XPath data", tValue is "Moby Dick,|Emma & Co,|", tValue
      put revXMLValidateDTD(tTree, "<!ELEMENT library (magazine*)><!ELEMENT magazine EMPTY>") into tValue
      check "revXML refuses a tree its DTD does not allow", tValue is not empty, tValue is not empty

      -- What the external reports as an error, as a value and as a result
      put revXMLNodeContents(tTree, "/library/none") into tValue
      check "revXML error of a missing node", tValue is "xmlerr, can't find element", tValue
      revXMLPutIntoNode tTree, "/library/none", "x"
      check "revXML result of a missing node", the result is "xmlerr, can't find element", the result
      put revXMLCreateTree("<a><b></a>", true, true, false) into tValue
      check "revXML error of bad XML", tValue begins with "xmlerr, can't parse xml", line 1 of tValue

      -- Text in the native encoding, byte for byte
      put "caf" & numToChar(233) into tNative
      put revXMLCreateTree("<?xml version='1.0' encoding='ISO-8859-1'?><p a='" & tNative & "'>x</p>", true, true, false) into tValue
      check "revXML makes a second tree", tValue is an integer and tValue is not tTree, tValue
      revXMLDeleteTree tTree
      check "revXML deletes a tree", the result is empty, the result
      check "revXML trees left", revXMLTrees() is tValue, revXMLTrees()
      revXMLDeleteAllTrees
      check "revXML deletes every tree", revXMLTrees() is empty, revXMLTrees()

      -- The messages it sends while it reads: names, attributes and text
      -- handed over in a global, in the order of the document
      put empty into sMessages
      get revXMLCreateTree("<root a='1' b='two'><item>one</item><item>two</item></root>", true, false, true)
      check "revXML sends messages", sMessages is ("start tree" & return & "start root a,1|b,two" & return & "start item " & return & \
            "data one" & return & "end item" & return & "start item " & return & "data two" & return & "end item" & return & \
            "end root" & return & "end tree" & return), sMessages
   catch tError
      check "no script error (revXML)", false, tError
   end try
end checkXML

on revXMLStartTree
   put "start tree" & return after sMessages
end revXMLStartTree

on revXMLEndTree
   put "end tree" & return after sMessages
end revXMLEndTree

on revStartXMLNode pName, pAttributes
   replace return with "|" in pAttributes
   put "start " & pName & " " & pAttributes & return after sMessages
end revStartXMLNode

on revEndXMLNode pName
   put "end " & pName & return after sMessages
end revEndXMLNode

on revStartXMLData pText
   put "data " & pText & return after sMessages
end revStartXMLData

-- revZip ---------------------------------------------------------------------

private command checkZip
   local tZip, tData, tBinary, tItems, tFile, tValue, tOut, tName, tLast
   try
      put $OXT_WORK_DIR into tZip
      replace "\" with "/" in tZip
      put tZip & "/old externals.txt" into tFile
      put tZip & "/old externals.zip" into tZip
      if there is a file tZip then delete file tZip
      -- Binary data with zeros in it, in a variable the external reads
      put empty into tBinary
      repeat with i = 0 to 255
         put numToByte(i) after tBinary
      end repeat
      put empty into tData
      repeat 2000 times
         put "the quick brown fox" & return after tData
      end repeat
      put tData into URL ("binfile:" & tFile)
      revZipOpenArchive tZip, "write"
      check "revZip opens an archive to write", the result is empty, the result
      revZipAddItemWithData tZip, "binary.dat", "tBinary"
      check "revZip adds a variable", the result is empty, the result
      revZipAddItemWithFile tZip, "folder/fox.txt", tFile
      check "revZip adds a file", the result is empty, the result
      put "stored" into tValue
      revZipAddUncompressedItemWithData tZip, "stored.txt", "tValue"
      check "revZip adds an uncompressed item", the result is empty, the result
      put empty into sMessages
      put empty into sCancel
      revZipSetProgressCallback "oxtZipProgress"
      revZipCloseArchive tZip
      check "revZip writes the archive", the result is empty, the result
      -- The callback's last word on each item: all of it is packed
      put "binary.dat packing 256/256,folder/fox.txt packing 40000/40000,stored.txt packing 6/6" into tLast
      check "revZip reports its progress", lastOfEach(sMessages) is tLast, lastOfEach(sMessages)
      revZipSetProgressCallback empty

      revZipOpenArchive tZip, "read"
      check "revZip opens an archive to read", the result is empty, the result
      -- On Windows it gives the path back with backslashes
      put revZipOpenArchives() into tValue
      replace "\" with "/" in tValue
      check "revZip names the open archive", tValue is (tZip & return), tValue is (tZip & return)
      put revZipEnumerateItems(tZip) into tItems
      check "revZip lists the items", tItems is ("binary.dat" & return & "folder/fox.txt" & return & "stored.txt" & return), tItems
      put revZipDescribeItem(tZip, "folder/fox.txt") into tValue
      check "revZip describes a deflated item", item 1 of tValue is 1 and item 3 of tValue is 40000 and item 5 of tValue < 4000 and item 6 of tValue is "deflate", \
            item 1 to 3 of tValue & comma & item 6 of tValue
      put revZipDescribeItem(tZip, "stored.txt") into tValue
      check "revZip describes a stored item", item 1 of tValue is 2 and item 3 of tValue is 6 and item 5 to 6 of tValue is "6,none", item 1 to 3 of tValue & comma & item 5 to 6 of tValue
      revZipExtractItemToVariable tZip, "binary.dat", "tOut"
      check "revZip gives back every byte", the result is empty and tOut is tBinary and the number of bytes in tOut is 256, the number of bytes in tOut
      delete file tFile
      revZipExtractItemToFile tZip, "folder/fox.txt", tFile
      check "revZip extracts to a file", the result is empty and URL ("binfile:" & tFile) is tData, the result
      revZipExtractItemToVariable tZip, "none.txt", "tOut"
      check "revZip error of a missing item", the result begins with "ziperr", the result
      -- A callback that cancels the operation it is called from
      put empty into sMessages
      put true into sCancel
      revZipSetProgressCallback "oxtZipProgress"
      revZipExtractItemToVariable tZip, "folder/fox.txt", "tOut"
      put the result into tValue
      put empty into sCancel
      revZipSetProgressCallback empty
      check "revZip is cancelled from its callback", tValue is "cancelled", tValue
      revZipCloseArchive tZip
      check "revZip closes the archive", the result is empty and revZipOpenArchives() is empty, the result

      -- Names that are not ASCII go through as UTF-8
      put "caf" & numToCodepoint(233) & " " & numToCodepoint(0x4E2D) & ".txt" into tName
      revZipOpenArchive tZip, "update"
      revZipRenameItem tZip, "stored.txt", tName
      check "revZip renames an item", the result is empty, the result
      revZipDeleteItem tZip, "folder/fox.txt"
      check "revZip deletes an item", the result is empty, the result
      revZipCloseArchive tZip
      check "revZip updates the archive", the result is empty, the result
      revZipOpenArchive tZip, "read"
      put revZipEnumerateItems(tZip) into tItems
      check "revZip lists a name in Unicode", tItems is ("binary.dat" & return & tName & return), the number of lines of tItems & comma & (line 2 of tItems is tName)
      revZipCloseArchive tZip
      delete file tZip
      delete file tFile
   catch tError
      check "no script error (revZip)", false, tError
   end try
end checkZip

on oxtZipProgress pArchive, pItem, pType, pDone, pSize, pAllDone, pAllSize
   put pItem & " " & pType & " " & pDone & "/" & pSize & return after sMessages
   if sCancel then revZipCancel
end oxtZipProgress

-- The last line for each item of a list of lines, in order, by comma
private function lastOfEach pLines
   local tLast, tOrder, tOut
   repeat for each line tLine in pLines
      if word 1 of tLine is not among the lines of tOrder then put word 1 of tLine & return after tOrder
      put tLine into tLast[word 1 of tLine]
   end repeat
   repeat for each line tItem in tOrder
      put tLast[tItem] & comma after tOut
   end repeat
   delete char -1 of tOut
   return tOut
end lastOfEach

-- revDB and its drivers ------------------------------------------------------

private command checkDatabases
   local tFile, tDrivers, tID, tCursor, tValue, tBinary, tRow, tArray, tOther
   try
      put $OXT_DRIVERS_DIR into tDrivers
      replace "\" with "/" in tDrivers
      write "INFO drivers=" & $OXT_DRIVERS & " from " & tDrivers & return to stdout
      revSetDatabaseDriverPath tDrivers
      check "revDB takes the drivers' folder", revGetDatabaseDriverPath() is tDrivers, revGetDatabaseDriverPath() is tDrivers
      if "dbsqlite" is among the items of $OXT_DRIVERS then
         put $OXT_WORK_DIR into tFile
         replace "\" with "/" in tFile
         put tFile & "/old externals.sqlite" into tFile
         if there is a file tFile then delete file tFile
         put revOpenDatabase("sqlite", tFile, "binary") into tID
         check "revDB opens SQLite", tID is an integer, tID
         check "revDB names the database type", revDatabaseType(tID) is "SQLITE", revDatabaseType(tID)
         check "revDB lists its connections", revOpenDatabases() is tID, revOpenDatabases() is tID

         -- Statements, with values from variables and from an array
         revExecuteSQL tID, "CREATE TABLE things (id INTEGER PRIMARY KEY, name TEXT, size REAL, data BLOB)"
         check "revDB creates a table", the result is 0, the result
         put empty into tBinary
         repeat with i = 0 to 255
            put numToByte(i) after tBinary
         end repeat
         put 1.5 into tValue
         revExecuteSQL tID, "INSERT INTO things VALUES (1, 'plain', :1, :2)", "tValue", "*btBinary"
         check "revDB inserts from variables", the result is 1, the result
         put "from an array" into tArray[1]
         put 2.25 into tArray[2]
         put tBinary & tBinary into tArray[3]
         revExecuteSQL tID, "INSERT INTO things VALUES (2, :1, :2, :3)", "tArray"
         check "revDB inserts from an array", the result is 1, the result
         revExecuteSQL tID, "INSERT INTO things VALUES (3, 'no data', NULL, NULL)"
         check "revDB inserts a null", the result is 1, the result
         revExecuteSQL tID, "UPDATE things SET size = size * 2"
         check "revDB counts the changed rows", the result is 3, the result

         -- Rows
         put revDataFromQuery(",", "|", tID, "SELECT id, name, size FROM things ORDER BY id") into tValue
         check "revDB data of a query", tValue is "1,plain,3.0|2,from an array,4.5|3,no data,", tValue
         put revQueryDatabase(tID, "SELECT * FROM things ORDER BY id") into tCursor
         check "revDB opens a cursor", tCursor is an integer, tCursor is an integer
         check "revDB lists the cursors", revDatabaseCursors(tID) is tCursor, revDatabaseCursors(tID) is tCursor
         check "revDB knows a cursor's connection", revDatabaseID(tCursor) is tID, revDatabaseID(tCursor) is tID
         check "revDB counts the columns", revDatabaseColumnCount(tCursor) is 4, revDatabaseColumnCount(tCursor)
         check "revDB names the columns", revDatabaseColumnNames(tCursor) is "id,name,size,data", revDatabaseColumnNames(tCursor)
         check "revDB names the columns' types", revDatabaseColumnTypes(tCursor) is "INTEGER,STRING,FLOAT,BLOB", revDatabaseColumnTypes(tCursor)
         check "revDB counts the records", revNumberOfRecords(tCursor) is 3, revNumberOfRecords(tCursor)
         put revDatabaseColumnNamed(tCursor, "name") & comma & revDatabaseColumnNumbered(tCursor, 3) into tValue
         check "revDB reads the first record", tValue is "plain,3.0", tValue
         get revDatabaseColumnNamed(tCursor, "data", "tRow")
         check "revDB gives back every byte", tRow is tBinary and the number of bytes in tRow is 256, the number of bytes in tRow
         revMoveToNextRecord tCursor
         check "revDB moves on", revCurrentRecord(tCursor) is 1 and revDatabaseColumnNumbered(tCursor, 1) is 2, revCurrentRecord(tCursor)
         check "revDB column lengths", the number of items of revDatabaseColumnLengths(tCursor) is 4, revDatabaseColumnLengths(tCursor)
         revMoveToLastRecord tCursor
         check "revDB moves to the end", revCurrentRecordIsLast(tCursor) and revDatabaseColumnIsNull(tCursor, 3), revCurrentRecordIsLast(tCursor) & comma & revDatabaseColumnIsNull(tCursor, 3)
         revMoveToNextRecord tCursor
         check "revDB reaches the end", revQueryIsAtEnd(tCursor), revQueryIsAtEnd(tCursor)
         revMoveToFirstRecord tCursor
         revMoveToRecord tCursor, 1
         check "revDB moves to a record", revDatabaseColumnNumbered(tCursor, 1) is 2, revDatabaseColumnNumbered(tCursor, 1)
         revMoveToPreviousRecord tCursor
         check "revDB moves back", revCurrentRecordIsFirst(tCursor), revCurrentRecordIsFirst(tCursor)
         -- Two cursors and two connections, closed out of order
         get revQueryDatabase(tID, "SELECT count(*) AS n FROM things WHERE id > :1", "tArray")
         check "revDB opens a second cursor", it is an integer and it is not tCursor, it is an integer
         revCloseCursor tCursor
         check "revDB closes the first cursor", revDatabaseCursors(tID) is it, revDatabaseCursors(tID) is it
         revCloseCursor it
         check "revDB closes the second cursor", revDatabaseCursors(tID) is empty, revDatabaseCursors(tID)
         put revOpenDatabase("sqlite", tFile) into tOther
         check "revDB opens the file again", tOther is an integer and tOther is not tID, tOther is an integer
         put revDatabaseTableNames(tOther) into tValue
         check "revDB names the tables", tValue is "things", tValue
         revCloseDatabase tOther
         check "revDB closes one of two connections", revOpenDatabases() is tID, revOpenDatabases() is tID

         -- Transactions
         revExecuteSQL tID, "BEGIN TRANSACTION"
         revExecuteSQL tID, "DELETE FROM things WHERE id > 0"
         check "revDB deletes in a transaction", the result is 3, the result
         -- Not revRollBackDatabase: until OXT-Beyond, revDB committed there
         revExecuteSQL tID, "ROLLBACK"
         put revDataFromQuery(",", "|", tID, "SELECT count(*) FROM things") into tValue
         check "revDB rolls back", tValue is 3, tValue
         revExecuteSQL tID, "BEGIN TRANSACTION"
         revExecuteSQL tID, "DELETE FROM things WHERE id = 3"
         revCommitDatabase tID
         put revDataFromQuery(",", "|", tID, "SELECT count(*) FROM things") into tValue
         check "revDB commits", tValue is 2, tValue

         -- Errors: a statement's, a query's, a cursor's that is not there
         revExecuteSQL tID, "INSERT INTO missing VALUES (1)"
         check "revDB error of a statement", the result contains "no such table: missing", the result
         put revQueryDatabase(tID, "SELECT * FROM missing") into tValue
         check "revDB error of a query", tValue contains "no such table: missing", tValue
         put empty into tValue
         try
            get revDatabaseColumnNames(99999)
         catch tValue
         end try
         check "revDB throws the error of a missing cursor", line 1 of tValue contains "revdberr,invalid cursor id", line 1 of tValue
         revCloseDatabase tID
         check "revDB closes the database", revOpenDatabases() is empty, revOpenDatabases()
         delete file tFile
      end if
      -- The other drivers are loaded and asked to connect where nothing
      -- answers: what they say comes from the driver, not from revDB
      if "dbmysql" is among the items of $OXT_DRIVERS then
         put revOpenDatabase("mysql", "127.0.0.1:1", "none", "none", "none") into tValue
         check "revDB loads the MySQL driver", tValue contains "connect to" and tValue contains "127.0.0.1", tValue
      end if
      if "dbpostgresql" is among the items of $OXT_DRIVERS then
         put revOpenDatabase("postgresql", "127.0.0.1:1", "none", "none", "none") into tValue
         check "revDB loads the PostgreSQL driver", tValue contains "connect to" and tValue contains "127.0.0.1", tValue
      end if
      if "dbodbc" is among the items of $OXT_DRIVERS then
         put revOpenDatabase("odbc", "oxt_no_such_source", "none", "none", "none") into tValue
         check "revDB loads the ODBC driver", tValue contains "Driver Manager", tValue
      end if
   catch tError
      check "no script error (revDB)", false, tError
   end try
end checkDatabases

-- revSpeech ------------------------------------------------------------------

private command checkSpeech
   local tVoices, tVolume
   try
      put revSpeechVoices() into tVoices
      check "revSpeech lists the voices", tVoices is not empty, tVoices
      revSetSpeechVoice line 1 of tVoices
      check "revSpeech takes a voice", the result is empty, the result
      revSetSpeechVolume 40
      put revGetSpeechVolume() into tVolume
      check "revSpeech keeps the volume", tVolume is 40, tVolume
      revSetSpeechVolume 100
      check "revSpeech is silent", revIsSpeaking() is false, revIsSpeaking()
      revUnloadSpeech
   catch tError
      check "no script error (revSpeech)", false, tError
   end try
end checkSpeech
