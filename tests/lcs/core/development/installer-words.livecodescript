script "CoreDevelopmentInstallerWords"
/*
Copyright (C) 2027 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */


-- What the words do that the engine of installers alone has: an installer for
-- Linux is made, with an archive of files in it, and then run. Its stack is
-- _installer-words.livecodescript.

local sFound

-- Makes the installer, runs it, and has what it said in sFound
private command MakeAndRun
   local tFolder, tEngines, tStack, tSaid, tLine
   TestSkipIfNot "platform", "Linux"
   TestSkipIfNot "environment", "command line"
   TestSkipIfNot "shell"
   put the address into tEngines
   set the itemDelimiter to ":"
   delete item 1 of tEngines
   set the itemDelimiter to slash
   delete item -1 of tEngines
   if there is no file (tEngines & "/LiveCode-Community") or there is no file (tEngines & "/installer") then
      throw "SKIP there is no engine of the IDE here, or none of installers"
   end if
   put the effective filename of me into tStack
   put "_installer-words.livecodescript" into item -1 of tStack
   put TestMakeFolder() into tFolder
   put shell(format("\"%s/LiveCode-Community\" -ui \"%s\" \"%s/installer\" \"%s\" \"%s\" 2>&1", \
         tEngines, tStack, tEngines, tFolder, tStack)) into tSaid
   put shell(format("chmod u+x \"%s/app\" && \"%s/app\" -ui \"%s\" 2>&1", tFolder, tFolder, tFolder)) after tSaid
   TestRemoveFolder tFolder
   put empty into sFound
   set the itemDelimiter to tab
   repeat for each line tLine in tSaid
      put textDecode(urlDecode(item 2 of tLine), "UTF-8") into sFound[item 1 of tLine]
   end repeat
   TestDiagnostic char 1 to 2000 of tSaid
   TestAssertIs "no error", sFound["error"], empty
   TestAssert "the installer is made", "made" is among the keys of sFound and sFound["made"] is empty
   TestAssertIs "it ran to its end", sFound["done"], "true"
end MakeAndRun

-- The result of a word, and what it has afterwards
private command AssertAnswer pWhat, pResult, pIt
   TestAssertIs pWhat, sFound[pWhat], pResult & return & pIt
end AssertAnswer

private function LongText
   local tText, tNumber
   repeat with tNumber = 1 to 30000
      put tNumber & comma after tText
   end repeat
   return tText
end LongText

on TestInstallerTellsOfItsFiles
   local tText
   MakeAndRun
   AssertAnswer "list, not open", "payload not open", "as before"
   AssertAnswer "open", empty, "as before"
   AssertAnswer "open again", empty, "as before"
   AssertAnswer "list", empty, format("stored.txt\npacked.txt\nempty.txt\ndamaged.txt\ndamaged too.txt\nold.txt\nchange")

   -- the checksum, the size and how long it is in the archive
   put sFound["describe packed.txt"] into tText
   TestAssertIs "describe: the size", item 3 of line 2 of tText, 168894
   TestAssert "describe: it is shorter in the archive", item 5 of line 2 of tText > 1000 and item 5 of line 2 of tText < 168894
   AssertAnswer "describe stored.txt", empty, ",3593874203,14,,14,"
   AssertAnswer "describe empty.txt", empty, ",0,0,,0,"
   TestAssertIs "describe PACKED.TXT", sFound["describe PACKED.TXT"], tText
   AssertAnswer "describe nothing", "describe failed", "as before"

   AssertAnswer "close", empty, "as before"
   AssertAnswer "close again", empty, "as before"
   AssertAnswer "list, closed", "payload not open", "as before"
   AssertAnswer "describe, closed", "payload not open", "as before"
   AssertAnswer "extract, closed", "payload not open", "as before"
   AssertAnswer "patch, closed", "payload not open", "as before"
end TestInstallerTellsOfItsFiles

on TestInstallerTakesItsFilesOut
   local tLong, tWhere
   MakeAndRun
   AssertAnswer "extract stored.txt", empty, "it is as it is"
   AssertAnswer "to a file stored.txt", empty, return & "it is as it is"
   AssertAnswer "extract empty.txt", empty, empty
   AssertAnswer "to a file empty.txt", empty, return

   -- a long one comes in parts, and the script is told of each
   put LongText() into tLong
   TestAssert "a long one", sFound["extract packed.txt"] is return & tLong
   TestAssert "a long one in a file", sFound["to a file packed.txt"] is return & return & tLong
   repeat for each item tWhere in "progress,progress of the file"
      TestAssertIs tWhere, sFound[tWhere && "packed.txt"], \
            format("packed.txt 65536 168894\npacked.txt 131072 168894\npacked.txt 168894 168894\n")
      TestAssertIs tWhere && "at once", sFound[tWhere && "stored.txt"], format("stored.txt 14 14\n")
      TestAssertIs tWhere && "of what isn't there", sFound[tWhere && "nothing"], empty
   end repeat

   -- what is not as it was comes out as well, and the result says so
   AssertAnswer "extract damaged.txt", "extract failed", "it was not this"
   AssertAnswer "to a file damaged.txt", "extract failed", return & "it was not this"
   AssertAnswer "extract damaged too.txt", "extract failed", "nor was it this"
   AssertAnswer "to a file damaged too.txt", "extract failed", return & "nor was it this"
   AssertAnswer "extract nothing", "extract failed", empty
   AssertAnswer "to a file nothing", "extract failed", return
   AssertAnswer "to a file in no folder", "could not open file", empty
end TestInstallerTakesItsFilesOut

on TestInstallerPatchesFiles
   MakeAndRun
   AssertAnswer "patch", empty, format("as before\nbcdexyfgh")
   AssertAnswer "patch with what is none", "patch failed", format("as before\n")
   AssertAnswer "patch with nothing", "patch failed", format("as before\nfalse")
   AssertAnswer "patch nothing", "patch failed", format("as before\nfalse")
   AssertAnswer "patch in no folder", "patch failed", "as before"

   -- what it asks of the system. (A key is one of Windows' registry)
   AssertAnswer "file to delete", "true", "as before"
   AssertAnswer "file in no folder to delete", "false", "as before"
   AssertAnswer "key to delete", "false", "as before"
   AssertAnswer "programs with a library", empty, "as before"
end TestInstallerPatchesFiles
