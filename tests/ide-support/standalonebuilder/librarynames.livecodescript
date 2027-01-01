script "StandaloneLibraryNames"
/*
The handlers of the IDE's libraries and of its externals answer to two names, in a
standalone too: revXMLCreateTree is oxtXMLCreateTree. The builder finds what a stack
needs ("search for required inclusions") by either.
*/

local sSupportStack

on TestSetup
   start using stack "revSBLibrary"

   set the itemDelimiter to slash
   put the filename of me into sSupportStack
   put "_support.livecodescript" into item -1 of sSupportStack
   start using stack sSupportStack
end TestSetup

on TestTeardown
   StandaloneBuilderCleanUpStandalones
   stop using stack sSupportStack
end TestTeardown

-- What the standalone does, with "@" for the beginning of the names. It ends with 1, and
-- the error on stderr, when something is not as it should be.
private function _AppScript pBeginning
   local tScript
   put "on startup" & return & \
         "   set the lockErrorDialogs to true" & return & \
         "   try" & return & \
         "      check" & return & \
         "   catch tError" & return & \
         "      write tError to stderr" & return & \
         "      quit 1" & return & \
         "   end try" & return & \
         "   quit 0" & return & \
         "end startup" & return & \
         "on check" & return & \
         "   local tTree, tRequest, tDatabase" & return & \
         "   put @XMLCreateTree(`<a><b>text</b></a>`, true, true, false) into tTree" & return & \
         "   if @XMLNodeContents(tTree, `/a/b`) is not `text` then throw `XML:` && tTree" & return & \
         "   @XMLDeleteTree tTree" & return & \
         "   put @XMLRPC_CreateRequest(`localhost`, 80, `/RPC2`, `http`) into tRequest" & return & \
         "   @XMLRPC_SetMethod tRequest, `hello`" & return & \
         "   if @XMLRPC_GetMethod(tRequest) is not `hello` then throw `XML-RPC:` && tRequest" & return & \
         "   put @OpenDatabase(`sqlite`, `:memory:`) into tDatabase" & return & \
         "   @ExecuteSQL tDatabase, `CREATE TABLE t(a)`" & return & \
         "   @ExecuteSQL tDatabase, `INSERT INTO t VALUES (7)`" & return & \
         "   if @DataFromQuery(tab, return, tDatabase, `SELECT a FROM t`) is not 7 then throw `database:` && tDatabase" & return & \
         "   if @MacFromUnixPath(`a/b`) is not `:a:b` then throw `common:` && @MacFromUnixPath(`a/b`)" & return & \
         "end check" & return into tScript
   replace "`" with quote in tScript
   replace "@" with pBeginning in tScript
   return tScript
end _AppScript

on TestBothNamesInAStandalone
   local tFolder, tBeginning, tSettingsA, tLast, tKey
   set the itemDelimiter to slash
   set the defaultFolder to item 1 to -2 of the filename of me
   set the itemDelimiter to comma
   put the folder & "/_TestLibraryNames" into tFolder
   create folder tFolder

   put "search" into tSettingsA["inclusions"]
   repeat for each item tBeginning in "rev,oxt"
      StandaloneBuilderTestCreateAndSaveStackAsStandalone "a standalone whose names begin with" && tBeginning, \
            tFolder & "/" & tBeginning & "names.livecode", _AppScript(tBeginning), tSettingsA
      put revStandaloneLastUsedSettings() into tLast
      repeat for each item tKey in "XML,XMLRPC,Database"
         TestAssert "the search finds" && tKey && "by names that begin with" && tBeginning, \
               tKey is among the lines of tLast["scriptLibraries"]
      end repeat
   end repeat

   revDeleteFolder tFolder
end TestBothNamesInAStandalone
