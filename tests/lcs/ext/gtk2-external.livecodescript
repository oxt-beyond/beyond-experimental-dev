script "TestGtk2External"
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

-- An old external, or an extension's native code, that uses GTK 2 itself, on Linux.
-- The GTK 2 engine runs it. In the GTK 3 engine (BUILDING.md, "The GTK 3 build") the
-- first widget that it made stopped the program for good: the two GTKs have types of
-- the same names, and a program has one of each name. So that engine does not load it,
-- and says so: on the terminal for an external, as a stack's externals that cannot be
-- loaded are left out without a word, and in the error for an extension.

constant kUnfit = "it uses GTK 2, which cannot be in one program with this engine's GTK 3"

on TestSetup
   TestSkipIfNot "platform", "Linux"
   TestSkipIfNot "ui"
   TestSkipIfNot "lcb"
end TestSetup

private function _Quoted pText
   return "'" & pText & "'"
end _Quoted

-- Builds the external in pFolder with the machine's own compiler, and returns its file
private function _BuildExternal pFolder
   local tRepository, tStandIn, tExternal, tOutput
   put TestGetEngineRepositoryPath() into tRepository
   put pFolder & "/libgtk-x11-2.0.so.0" into tStandIn
   put pFolder & "/gtk2external.so" into tExternal
   put shell("cc -shared -fPIC -Wl,-soname,libgtk-x11-2.0.so.0 -o" && _Quoted(tStandIn) && \
         _Quoted(TestGetInputFile("gtk2-external/gtk2_stand_in.c")) && "2>&1") into tOutput
   put shell("cc -shared -fPIC -I" & _Quoted(tRepository & "/libexternal/include") && \
         "-o" && _Quoted(tExternal) && _Quoted(TestGetInputFile("gtk2-external/gtk2_external.c")) && \
         _Quoted(tRepository & "/libexternal/src/external.c") && _Quoted(tStandIn) && \
         "-Wl,-rpath," & _Quoted(pFolder) && "2>&1") after tOutput
   if there is not a file tExternal then
      throw "the external was not built:" && tOutput
   end if
   return tExternal
end _BuildExternal

on TestAnExternalThatUsesGtk2
   local tFolder, tExternal, tApp, tEngine, tOutput, tStatus, tRefusal, tMaps
   if shell("command -v cc") is empty then
      TestSkip "an external that uses GTK 2", "there is no C compiler (cc) to build it with"
      exit TestAnExternalThatUsesGtk2
   end if

   put the tempName into tFolder
   create folder tFolder
   put _BuildExternal(tFolder) into tExternal

   put the effective filename of me into tApp
   set the itemDelimiter to slash
   put "_gtk2-external.livecodescript" into item -1 of tApp
   -- (the address is <host>:<engine path>)
   set the itemDelimiter to ":"
   put item 2 to -1 of the address into tEngine

   -- Its status is 124 when it has not ended by itself after a minute
   put shell("OXT_GTK2_EXTERNAL=" & _Quoted(tExternal) && \
         "OXT_GTK2_EXTENSION=" & _Quoted(TestGetBuiltBytecodeFile("_gtk2_external")) && \
         "timeout -k 5 60" && _Quoted(tEngine) && _Quoted(tApp) && "2>&1") into tOutput
   put the result into tStatus
   get shell("rm -r" && _Quoted(tFolder))
   TestDiagnostic tOutput

   TestAssertIs "the program ends by itself", tStatus, empty
   -- What this engine has in its memory, which has a window as the other has
   put shell("cat /proc/" & the processID & "/maps") into tMaps
   if tMaps contains "libgtk-3.so" then
      put tEngine & ":" && tExternal && "was not loaded:" && kUnfit into tRefusal
      TestAssertIs "the external has no functions", line 1 of _Said(tOutput), "the external has []"
      TestAssertIs "and a call of one is an error", line 2 of _Said(tOutput), "it has no label"
      TestAssert "the terminal has the reason", tRefusal is among the lines of tOutput
      TestAssertIs "the extension is loaded", line 3 of _Said(tOutput), "the extension is loaded []"
      TestAssert "and the error of its handler has the reason", line 4 of _Said(tOutput) contains \
            "unable to load foreign library 'oxtgtk2external':" && kUnfit
   else
      TestAssert "this engine uses GTK 2", tMaps contains "libgtk-x11-2.0.so"
      TestAssertIs "the external and the extension make their labels", _Said(tOutput), \
            "the external has [oxtGtk2Label]" & LF & "its label says [one]" & LF & \
            "the extension is loaded []" & LF & "its label says [two]"
   end if
end TestAnExternalThatUsesGtk2

-- The script's own lines of what the program wrote
private function _Said pOutput
   filter pOutput with regex pattern "^(the ex|it).*"
   return pOutput
end _Said
