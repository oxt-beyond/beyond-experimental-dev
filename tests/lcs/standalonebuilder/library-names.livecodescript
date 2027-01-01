script "TestStandaloneBuilderLibraryNames"
/*
The handlers of the IDE's libraries have names that begin with "oxt", and answer to the
ones that begin with "rev", which they had before. A standalone gets a library as it was
before (oxtSBStandaloneLibraryFile in ide-support/revsblibrary.livecodescript), because its
engine can be an earlier one: the Android engine of LiveCode Community 9.6.3 for one.
*/

-- the files of the libraries. (Each path is written out, so that the test has the file in
-- an Android app and in a browser too: tools/ci/android_tests.py)
private function _Libraries
   local tFiles
   put TestGetEngineRepositoryPath() & "/ide/Toolset/libraries/revcommonlibrary.livecodescript" & return after tFiles
   put TestGetEngineRepositoryPath() & "/ide/Toolset/libraries/revprintlibrary.livecodescript" & return after tFiles
   put TestGetEngineRepositoryPath() & "/ide/Toolset/libraries/revanimationlibrary.livecodescript" & return after tFiles
   put TestGetEngineRepositoryPath() & "/ide/Toolset/libraries/revgeometrylibrary.livecodescript" & return after tFiles
   put TestGetEngineRepositoryPath() & "/ide/Toolset/libraries/revxmlrpclibrary.livecodescript" & return after tFiles
   put TestGetEngineRepositoryPath() & "/ide/Toolset/libraries/revdatabaselibrary.livecodescript" & return after tFiles
   put TestGetEngineRepositoryPath() & "/ide/Toolset/libraries/revprofileslibrary.livecodescript" & return after tFiles
   put TestGetEngineRepositoryPath() & "/ide/Toolset/libraries/revtablelibrary.livecodescript" & return after tFiles
   return tFiles
end _Libraries

-- handlers of an IDE script, in a button in the back scripts (the script as a whole
-- does not compile in the standalone engine that runs these tests)
private command _Handlers pFile, pHandlers
   local tScript, tHandler, tKind, tStart, tEnd, tHandlers
   put url ("file:" & pFile) into tScript
   repeat for each item tHandler in pHandlers
      put lineOffset(return & tHandler, tScript) + 1 into tStart
      put lineOffset(return & "end" && word -1 of tHandler, tScript) + 1 into tEnd
      TestAssert tHandler && "is in" && pFile, tStart > 1 and tEnd > tStart
      put line tStart to tEnd of tScript & return after tHandlers
   end repeat
   create button "handlers"
   set the script of button "handlers" to "local sStandaloneLibrariesA" & return & tHandlers
   insert the script of button "handlers" into back
end _Handlers

-- an app has a library of its own by one of these names, the one it was built with, which
-- the engine would take for the file's. It has another name during the test
constant kAside = "OXTLibraryAside"
local sAside

private command _SetAside pName
   if there is a stack pName then
      put the short name of stack pName into sAside
      set the name of stack pName to kAside
   end if
end _SetAside

private command _PutBack
   if sAside is not empty then set the name of stack kAside to sAside
   put empty into sAside
end _PutBack

on TestTeardown
   if there is a button "handlers" then
      remove the script of button "handlers" from back
      delete button "handlers"
   end if
   _PutBack
end TestTeardown

-- the handlers of a script: a line "type name" for each
private function _Declared pScript
   local tLine, tDeclared
   repeat for each line tLine in pScript
      if matchText(tLine, "^\s*(?i:on|command|function|getProp|setProp)\s+\w") then
         put word 1 to 2 of tLine & return after tDeclared
      end if
   end repeat
   return tDeclared
end _Declared

on TestTheLibraryOfAStandaloneHasTheOldNames
   local tName, tFile, tScript, tCopyFile, tCopy, tOld, tFirst, tHandlers, tCopyButton
   _Handlers TestGetEngineRepositoryPath() & "/ide-support/revsblibrary.livecodescript", "function oxtSBStandaloneLibraryFile," & \
         "private function __LibraryAlias,command oxtSBDeleteStandaloneLibraryFiles"
   put the long id of button "handlers" into tHandlers
   lock messages
   repeat for each line tFile in _Libraries()
      put url ("file:" & tFile) into tScript
      _SetAside char 2 to -2 of word 2 of line 1 of tScript
      put the short name of stack tFile into tName
      dispatch function "oxtSBStandaloneLibraryFile" to tHandlers with tName
      put the result into tCopyFile
      delete stack tName
      _PutBack
      put url ("file:" & tCopyFile) into tCopy

      TestAssert tName & ": it has another name for its handlers", \
            tScript contains "alias" && quote & "rev*" & quote && "for" && quote & "oxt*" & quote
      TestAssert tName & ": a standalone has it as a copy", tCopyFile is not empty and tCopy is not empty and \
            tCopyFile is not tFile
      TestAssertIs tName & ": no name of the copy begins with oxt", \
            matchText(tCopy, "(\boxt[A-Z]\w*)", tFirst) and tFirst is not empty, false
      TestAssert tName & ": which answers to those", \
            tCopy contains "alias" && quote & "oxt*" & quote && "for" && quote & "rev*" & quote

      put _Declared(tScript) into tOld
      replace space & "oxt" with space & "rev" in tOld
      TestAssertIs tName & ": the same handlers by the names from before", _Declared(tCopy), tOld
      TestAssertIs tName & ": it is as long as before", the number of lines of tCopy, the number of lines of tScript
      if tName is "revCommonLibrary" then
         create button "copy"
         put the long id of it into tCopyButton
         set the script of tCopyButton to line 2 to -1 of tCopy
         TestAssertIs "the copy compiles", the result, empty
         -- (not a path from the root: that asks for the drives, which a phone does not have)
         TestAssertIs "and answers to the old name", value("revMacFromUnixPath(" & quote & "a/b" & quote & ")", tCopyButton), ":a:b"
         TestAssertIs "and to the new one", value("oxtMacFromUnixPath(" & quote & "a/b" & quote & ")", tCopyButton), ":a:b"
         delete tCopyButton
      end if
   end repeat
   dispatch "oxtSBDeleteStandaloneLibraryFiles" to tHandlers
   TestAssertIs "the copies are gone after the build", there is a file tCopyFile, false
end TestTheLibraryOfAStandaloneHasTheOldNames

on TestAndroidWarnsOfNewNames
   local tFile, tStack
   _Handlers TestGetEngineRepositoryPath() & "/ide-support/revsaveasandroidstandalone.livecodescript", "command androidWarnNewNames,function androidNewName"
   put the script of button "handlers" & return & "on oxtStandaloneAddWarning pText" & return & \
         "set the cWarning of button" && quote & "handlers" & quote && "to pText" & return & "end oxtStandaloneAddWarning" into tStack
   set the script of button "handlers" to tStack

   put the tempname into tFile
   put "command oxtMine" & return & "end oxtMine" & return & "on mouseUp" & return & "oxtMine" & return & \
         "get oxtXMLCreateTree(field 1, true, true, false)" & return & "end mouseUp" into url ("binfile:" & tFile)
   dispatch "androidWarnNewNames" to button "handlers" with "beyond", tFile
   TestAssertIs "not with OXT-Beyond's engine", the cWarning of button "handlers", empty
   dispatch "androidWarnNewNames" to button "handlers" with empty, tFile
   TestAssert "with 9.6.3's, for a name that is not the app's own", \
         the cWarning of button "handlers" contains "use oxtXMLCreateTree," and \
         the cWarning of button "handlers" contains "write revXMLCreateTree,"
   put "get revXMLCreateTree(field 1, true, true, false)" into url ("binfile:" & tFile)
   set the cWarning of button "handlers" to empty
   dispatch "androidWarnNewNames" to button "handlers" with "9.6.3", tFile
   TestAssertIs "not of the names it has", the cWarning of button "handlers", empty
   delete file tFile
end TestAndroidWarnsOfNewNames
