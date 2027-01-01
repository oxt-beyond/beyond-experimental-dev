script "CoreDevelopmentAppsThatRun"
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


-- Apps for Linux that the engine of the IDE makes and that are then run: what
-- is beside the stack in them is read by the engine of the app. Both stacks are
-- _apps-that-run.livecodescript.

local sFound, sSaid

-- Makes an app with pEngine, runs it, and has what the two said in sFound
private command MakeAndRun pWhat, pEngine
   local tFolder, tEngines, tStack, tApp, tLine
   TestSkipIfNot "platform", "Linux"
   TestSkipIfNot "environment", "command line"
   TestSkipIfNot "shell"
   put the address into tEngines
   set the itemDelimiter to ":"
   delete item 1 of tEngines
   set the itemDelimiter to slash
   delete item -1 of tEngines
   if there is no file (tEngines & "/LiveCode-Community") or there is no file (tEngines & slash & pEngine) then
      throw "SKIP there is no engine of the IDE here, or no" && pEngine
   end if
   put the effective filename of me into tStack
   put "_apps-that-run.livecodescript" into item -1 of tStack
   put TestMakeFolder() into tFolder
   put tFolder & "/app" into tApp
   put shell(format("\"%s/LiveCode-Community\" -ui \"%s\" \"%s\" \"%s/%s\" \"%s\" \"%s\" 2>&1", \
         tEngines, tStack, pWhat, tEngines, pEngine, tFolder, tStack)) into sSaid
   put shell(format("chmod u+x \"%s\" && \"%s\" -ui 2>&1", tApp, tApp)) after sSaid
   TestRemoveFolder tFolder
   put empty into sFound
   set the itemDelimiter to tab
   repeat for each line tLine in sSaid
      put textDecode(urlDecode(item 2 of tLine), "UTF-8") into sFound[item 1 of tLine]
   end repeat
   TestDiagnostic sSaid
   TestAssertIs "no error", sFound["error"], empty
   TestAssert "the app is made", "made" is among the keys of sFound and sFound["made"] is empty
end MakeAndRun

-- the archive of files that an installer has in it
on TestInstallerListsItsFiles
   MakeAndRun "installer", "installer"
   TestAssert "its archive opens", "opened" is among the keys of sFound and sFound["opened"] is empty
   TestAssertIs "a line for each file", sFound["files"], "one.txt" & return & "a folder/two.txt" & return & "three"
end TestInstallerListsItsFiles

-- An app is made with its extensions in it. It cannot start when one of them is
-- none, and says so (it said that it was out of memory)
on TestAppWithWhatIsNoModule
   MakeAndRun "module", "standalone-community"
   TestAssert "a name that no module has", sSaid contains "Startup error - unknown module 'no.such.module'"
   TestAssertIs "it does not start", sFound["runs"], empty
   MakeAndRun "long module", "standalone-community"
   TestAssert "another file", sSaid contains "Startup error - not a module"
   TestAssertIs "it does not start with that", sFound["runs"], empty
end TestAppWithWhatIsNoModule

-- What is in an app is read before the stack opens. When there is no stack in
-- it, or a part is not what it says, the app cannot start, and says so
on TestAppWithoutItsStack
   local tWhat
   repeat for each item tWhat in "no stack,script first,less than it says,a second that is none,a second script that is none"
      MakeAndRun tWhat, "standalone-community"
      TestAssert tWhat & ": it is changed", "changed" is among the keys of sFound and sFound["changed"] is empty
      TestAssert "   it says that it cannot start", sSaid contains "Startup error"
      TestAssert "   and does not crash", not (sSaid contains "signal")
   end repeat
end TestAppWithoutItsStack
