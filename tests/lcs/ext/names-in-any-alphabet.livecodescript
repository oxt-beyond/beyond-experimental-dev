script "TestNamesInAnyAlphabet"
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

-- The externals find and make files whatever letters the names of these, and of their folders,
-- have. revZip, on Windows, wrote an unpacked file under a garbled name as soon as that had a letter
-- that isn't an English one. revDB and revXML were given a path in the system's own encoding, which
-- has the letters of one alphabet only: there was a "?" for each of the others. And revDB gave the
-- path of a driver's folder on in an encoding that the engine doesn't take it in.
-- (Each of these tests runs in an engine of its own)

local sFolder, sDefaultFolder

on TestSetup
   put the defaultFolder into sDefaultFolder
   put TestMakeFolder() into sFolder
end TestSetup

on TestTeardown
   set the defaultFolder to sDefaultFolder
   if sFolder is not empty then TestRemoveFolder sFolder
end TestTeardown

-- A letter that is in every one of the systems' own encodings, two that are in none of them, and one
-- that takes two of the engine's own characters
private function _Kinds
   return "English" & return & "accented" & return & "Polish" & return & "Japanese" & return & "emoji"
end _Kinds

private function _NameOf pKind
   switch pKind
      case "English"
         return "plain"
      case "accented"
         return "Gr" & numToCodepoint(0xFC) & "n"
      case "Polish"
         return numToCodepoint(0x141) & "odz"
      case "Japanese"
         return numToCodepoint(0x65E5) & numToCodepoint(0x672C)
      case "emoji"
         return numToCodepoint(0x1F642)
   end switch
end _NameOf

-- A folder with that name, for files with that name
private function _FolderFor pKind
   local tFolder
   put sFolder & "/" & _NameOf(pKind) into tFolder
   create folder tFolder
   if the result is not empty then throw "no folder with an" && pKind && "name:" && the result
   return tFolder
end _FolderFor

-- revZip ---------------------------------------------------------------------

on TestUnpackedFileHasItsName
   local tKind, tName, tFolder, tZip, tData, tExpected
   TestSkipIfNot "external", "revzip"
   TestLoadExternal "revzip"
   put "hello" into tData
   repeat for each line tKind in _Kinds()
      put _NameOf(tKind) into tName
      put _FolderFor(tKind) into tFolder
      put tFolder & "/" & tName & ".zip" into tZip
      revZipOpenArchive tZip, "write"
      revZipAddItemWithData tZip, "item", "tData"
      revZipCloseArchive tZip

      revZipOpenArchive tZip, "read"
      TestAssertIs tKind & ": the archive opens", the result, empty
      revZipExtractItemToFile tZip, "item", tFolder & "/" & tName & ".txt"
      TestAssertIs tKind & ": unpacked", the result, empty
      revZipCloseArchive tZip
      TestAssertIs tKind & ": what is in the file", url ("binfile:" & tFolder & "/" & tName & ".txt"), tData

      -- and out of that folder itself
      set the defaultFolder to tFolder
      revZipOpenArchive tName & ".zip", "read"
      TestAssertIs tKind & ": the archive opens in its folder", the result, empty
      revZipExtractItemToFile tName & ".zip", "item", "new" & tName
      TestAssertIs tKind & ": unpacked in its folder", the result, empty
      revZipCloseArchive tName & ".zip"
      set the defaultFolder to sDefaultFolder
      TestAssertIs tKind & ": what is in that file", url ("binfile:" & tFolder & "/new" & tName), tData
      TestAssertIs tKind & ": no other files", the number of lines of files(tFolder), 3
   end repeat
end TestUnpackedFileHasItsName

-- An archive whose item is damaged: what was unpacked of it goes again
on TestHalfUnpackedFileGoes
   local tKind, tZip, tFile, tData, tBytes, tStart
   TestSkipIfNot "external", "revzip"
   TestLoadExternal "revzip"
   repeat 4000 times
      put numToByte(random(256) - 1) after tData
   end repeat
   repeat for each line tKind in _Kinds()
      put _FolderFor(tKind) & "/" & _NameOf(tKind) into tFile
      put tFile & ".zip" into tZip
      revZipOpenArchive tZip, "write"
      revZipAddUncompressedItemWithData tZip, "item", "tData"
      revZipCloseArchive tZip
      put url ("binfile:" & tZip) into tBytes
      put byteOffset(tData, tBytes) into tStart
      put numToByte((byteToNum(byte tStart of tBytes) + 1) mod 256) into byte tStart of tBytes
      put tBytes into url ("binfile:" & tZip)

      revZipOpenArchive tZip, "read"
      revZipExtractItemToFile tZip, "item", tFile & ".txt"
      TestAssertIs tKind & ": the damage is seen", the result, "ziperr,error while reading zipped data"
      revZipCloseArchive tZip
      TestAssert tKind & ": no file is left", there is not a file (tFile & ".txt")
   end repeat
end TestHalfUnpackedFileGoes

-- revDB ----------------------------------------------------------------------

private command _MakeDatabase pFile, pText
   local tDatabase
   put revOpenDatabase("sqlite", pFile) into tDatabase
   if tDatabase is not an integer then throw "no database:" && tDatabase
   revExecuteSQL tDatabase, "CREATE TABLE words (word TEXT)"
   revExecuteSQL tDatabase, "INSERT INTO words VALUES (:1)", "pText"
   revCloseDatabase tDatabase
end _MakeDatabase

private function _WordsIn pFile, pOptions
   local tDatabase, tWords
   put revOpenDatabase("sqlite", pFile, pOptions) into tDatabase
   if tDatabase is not an integer then return tDatabase
   put revDataFromQuery(",", ";", tDatabase, "SELECT word FROM words") into tWords
   revCloseDatabase tDatabase
   return tWords
end _WordsIn

-- ("file:///C:/folder/file" on Windows)
private function _URIOf pFile
   if char 1 of pFile is not "/" then put "/" before pFile
   return "file://" & pFile
end _URIOf

on TestDatabaseHasItsName
   local tKind, tName, tFolder, tFile
   TestSkipIfNot "database", "sqlite"
   TestLoadExternal "revdb"
   repeat for each line tKind in _Kinds()
      put _NameOf(tKind) & ".sqlite" into tName
      put _FolderFor(tKind) into tFolder
      put tFolder & "/" & tName into tFile
      _MakeDatabase tFile, tKind
      TestAssert tKind & ": the file is there", there is a file tFile
      TestAssertIs tKind & ": opened again", _WordsIn(tFile), tKind
      TestAssertIs tKind & ": opened by its URI", _WordsIn(_URIOf(tFile) & "?mode=ro", "uri"), tKind
      set the defaultFolder to tFolder
      TestAssertIs tKind & ": opened in its folder", _WordsIn(tName), tKind
      set the defaultFolder to sDefaultFolder
      TestAssertIs tKind & ": no other files", the number of lines of files(tFolder), 1
   end repeat
end TestDatabaseHasItsName

-- An older version made the database of a file named in another alphabet under a name with a "?" for
-- each of its letters, on all systems but Windows, where no name can have one. What is in such a
-- database is still found
on TestDatabaseOfAnOlderVersion
   local tFile
   TestSkipIfNot "database", "sqlite"
   TestSkipIf "platform", "Win32"
   TestLoadExternal "revdb"
   put sFolder & "/" & _NameOf("Polish") & ".sqlite" into tFile
   _MakeDatabase sFolder & "/?odz.sqlite", "old"
   TestAssertIs "the older database is found", _WordsIn(tFile), "old"
   TestAssertIs "and no other one made", files(sFolder), "?odz.sqlite"

   _MakeDatabase sFolder & "/made.sqlite", "new"
   rename file (sFolder & "/made.sqlite") to tFile
   TestAssertIs "one with the right name goes before it", _WordsIn(tFile), "new"
   TestAssertIs "the older one is as it was", _WordsIn(sFolder & "/?odz.sqlite"), "old"
end TestDatabaseOfAnOlderVersion

-- And it made one letter of a letter and an accent of its own, as names have them that come from a Mac
on TestDatabaseWithAnAccentOfItsOwn
   local tOne, tTwo
   TestSkipIfNot "database", "sqlite"
   TestLoadExternal "revdb"
   put sFolder & "/caf" & numToCodepoint(0xE9) & ".sqlite" into tOne
   put sFolder & "/cafe" & numToCodepoint(0x301) & ".sqlite" into tTwo
   _MakeDatabase tOne, "one letter"
   TestAssertIs "the older database is found", _WordsIn(tTwo), "one letter"
   TestAssertIs "and no other one made", the number of lines of files(sFolder), 1

   _MakeDatabase sFolder & "/made.sqlite", "two characters"
   rename file (sFolder & "/made.sqlite") to tTwo
   TestAssertIs "one with the right name goes before it", _WordsIn(tTwo), "two characters"
end TestDatabaseWithAnAccentOfItsOwn

-- (A driver stays loaded, so there is one folder to a test)
private command _AssertDriverIn pKind, pEncoded
   local tFolder, tDriver, tPath, tDatabase
   TestSkipIfNot "database", "sqlite"
   TestLoadExternal "revdb"
   put _FolderFor(pKind) into tFolder
   switch the platform
      case "MacOS"
         -- (it is a folder)
         get shell("cp -R '" & TestGetBinariesPath() & "/dbsqlite.bundle' '" & tFolder & "/'")
         break
      case "Win32"
         put "dbsqlite.dll" into tDriver
         break
      default
         put "dbsqlite.so" into tDriver
   end switch
   if tDriver is not empty then
      put url ("binfile:" & TestGetBinariesPath() & "/" & tDriver) into url ("binfile:" & tFolder & "/" & tDriver)
   end if

   put tFolder into tPath
   if pEncoded then put textEncode(tFolder, "UTF-8") into tPath
   revSetDatabaseDriverPath tPath
   TestAssertIs "the path is as it was set", revGetDatabaseDriverPath(), tPath
   put revOpenDatabase("sqlite", ":memory:") into tDatabase
   TestAssert "the driver is found", tDatabase is an integer
   if tDatabase is not an integer then TestDiagnostic tDatabase
end _AssertDriverIn

on TestDriverInAnAccentedFolder
   _AssertDriverIn "accented", false
end TestDriverInAnAccentedFolder

on TestDriverInAPolishFolder
   _AssertDriverIn "Polish", false
end TestDriverInAPolishFolder

on TestDriverInAJapaneseFolder
   _AssertDriverIn "Japanese", false
end TestDriverInAJapaneseFolder

-- A script got past that by encoding the path itself
on TestDriverInAFolderWhosePathIsEncoded
   _AssertDriverIn "Japanese", true
end TestDriverInAFolderWhosePathIsEncoded

-- revXML ---------------------------------------------------------------------

private command _AssertTree pDescription, pTree
   TestAssert pDescription, pTree is an integer
   if pTree is an integer then
      TestAssertIs pDescription & ", what is in it", revXMLNodeContents(pTree, "/a/b"), "1"
      revXMLDeleteTree pTree
   else
      TestDiagnostic pTree
   end if
end _AssertTree

on TestXMLFileHasItsName
   local tKind, tName, tFolder, tFile
   TestSkipIfNot "external", "revxml"
   TestLoadExternal "revxml"
   repeat for each line tKind in _Kinds()
      put _NameOf(tKind) & ".xml" into tName
      put _FolderFor(tKind) into tFolder
      put tFolder & "/" & tName into tFile
      put "<a><b>1</b></a>" into url ("binfile:" & tFile)
      _AssertTree tKind, revXMLCreateTreeFromFile(tFile, false, true, false)
      _AssertTree tKind && "with namespaces", revXMLCreateTreeFromFileWithNamespaces(tFile, false, true, false)
      -- (a script got past that by encoding the path itself)
      if the platform is not "MacOS" then
         _AssertTree tKind && "encoded", revXMLCreateTreeFromFile(textEncode(tFile, "UTF-8"), false, true, false)
      end if
      set the defaultFolder to tFolder
      _AssertTree tKind && "in its folder", revXMLCreateTreeFromFile(tName, false, true, false)
      set the defaultFolder to sDefaultFolder

      delete file tFile
      TestAssertIs tKind && "without the file", line 1 of revXMLCreateTreeFromFile(tFile, false, true, false), \
            "xmlerr, can't parse xml"
   end repeat
end TestXMLFileHasItsName

-- An older version looked for a file with a "?" for each of the letters of another alphabet
on TestXMLFileOfAnOlderVersion
   local tFile
   TestSkipIfNot "external", "revxml"
   TestSkipIf "platform", "Win32"
   TestLoadExternal "revxml"
   put "<a><b>1</b></a>" into url ("binfile:" & sFolder & "/?odz.xml")
   put sFolder & "/" & _NameOf("Polish") & ".xml" into tFile
   _AssertTree "the older file is found", revXMLCreateTreeFromFile(tFile, false, true, false)
   put "<a><b>1</b><c/></a>" into url ("binfile:" & tFile)
   get revXMLCreateTreeFromFile(tFile, false, true, false)
   TestAssertIs "one with the right name goes before it", revXMLChildNames(it, "/a", ",", empty, false), "b,c"
end TestXMLFileOfAnOlderVersion

-- "~" and the name of a user are that user's folder, on all systems but Windows. The engine ended when
-- there was no such user
on TestXMLFileOfAUserWhoIsNotThere
   local tFile
   TestSkipIfNot "external", "revxml"
   TestLoadExternal "revxml"
   put "~nosuchuser/words.xml" into tFile
   TestAssertIs "a file", line 1 of revXMLCreateTreeFromFile(tFile, false, true, false), "xmlerr, can't parse xml"
   TestAssert "a stylesheet", xsltLoadStylesheetFromFile(tFile) begins with "xmlerr,"
end TestXMLFileOfAUserWhoIsNotThere

on TestStylesheetHasItsName
   local tKind, tName, tFolder, tFile, tText, tTree, tStylesheet, tExpected
   TestSkipIfNot "external", "revxml"
   TestLoadExternal "revxml"
   put "<xsl:stylesheet version=" & quote & "1.0" & quote && \
         "xmlns:xsl=" & quote & "http://www.w3.org/1999/XSL/Transform" & quote & ">" & \
         "<xsl:output method=" & quote & "text" & quote && "encoding=" & quote & "UTF-8" & quote & "/>" & \
         "<xsl:template match=" & quote & "/" & quote & ">&#233;&#321;<xsl:value-of select=" & quote & "/a/b" & quote & "/>" & \
         "</xsl:template></xsl:stylesheet>" into tText
   put revXMLCreateTree("<a><b>1</b></a>", false, true, false) into tTree
   -- What a stylesheet makes is encoded, by its own word, and the script decodes it
   put numToCodepoint(233) & numToCodepoint(321) & "1" into tExpected
   repeat for each line tKind in _Kinds()
      put _NameOf(tKind) & ".xsl" into tName
      put _FolderFor(tKind) into tFolder
      put tFolder & "/" & tName into tFile
      put tText into url ("binfile:" & tFile)
      put xsltLoadStylesheetFromFile(tFile) into tStylesheet
      TestAssert tKind & ": loaded", tStylesheet is an integer
      TestAssertIs tKind & ": applied", textDecode(xsltApplyStylesheet(tTree, tStylesheet), "UTF-8"), tExpected
      TestAssertIs tKind & ": applied from the file", textDecode(xsltApplyStylesheetFile(tTree, tFile), "UTF-8"), tExpected
      set the defaultFolder to tFolder
      TestAssertIs tKind & ": applied from the file in its folder", \
            textDecode(xsltApplyStylesheetFile(tTree, tName), "UTF-8"), tExpected
      set the defaultFolder to sDefaultFolder
   end repeat
end TestStylesheetHasItsName
