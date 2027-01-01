script "CoreDevelopmentWindowsPrograms"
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


-- What the engine of the IDE does with programs for Windows. _windows-programs
-- .livecodescript does it in that engine and says what came of it.

local sFound

private command RunPart pPart, pArgument
   local tEngine, tStack, tOutput, tLine, tFolder
   TestSkipIfNot "platform", "Linux"
   TestSkipIfNot "environment", "command line"
   TestSkipIfNot "shell"
   put the address into tEngine
   set the itemDelimiter to ":"
   delete item 1 of tEngine
   set the itemDelimiter to slash
   put "LiveCode-Community" into item -1 of tEngine
   if there is no file tEngine then
      throw "SKIP there is no engine of the IDE here"
   end if
   put the effective filename of me into tStack
   put "_windows-programs.livecodescript" into item -1 of tStack
   put TestMakeFolder() into tFolder
   put shell(format("\"%s\" -ui \"%s\" %s \"%s\" %s 2>/dev/null", tEngine, tStack, pPart, tFolder, pArgument)) into tOutput
   TestRemoveFolder tFolder
   put empty into sFound
   set the itemDelimiter to tab
   repeat for each line tLine in tOutput
      put textDecode(urlDecode(item 2 of tLine), "UTF-8") into sFound[item 1 of tLine]
   end repeat
   TestAssertIs "no error", sFound["error"], empty
   TestAssert "it has done it", "result" is among the keys of sFound
end RunPart

-- The resources (the icons, the version and what else there is for Windows to
-- find by its name) are copied from the engine that the app is made of
private command CheckResources pBits
   RunPart "app", pBits
   TestAssertIs "the app is made", sFound["result"], empty
   TestAssertIs "what the engine has", the number of lines of sFound["in the engine"], 8
   TestAssert "a name of some length", "WAVE,THE SOUND OF THE END,0,and one more" is among the lines of sFound["in the engine"]
   TestAssertIs "what the app has", sFound["in the app"], sFound["in the engine"]
end CheckResources

on TestWindowsAppKeepsNamedResources
   CheckResources 64
end TestWindowsAppKeepsNamedResources

on TestWindowsAppKeepsNamedResources32
   CheckResources 32
end TestWindowsAppKeepsNamedResources32

-- (the result was empty, as if the app had been signed)
on TestWindowsAppIsNotSignedWithAStore
   RunPart "sign"
   TestAssertIs "it says so", sFound["result"], "certificate stores are not supported"
end TestWindowsAppIsNotSignedWithAStore
