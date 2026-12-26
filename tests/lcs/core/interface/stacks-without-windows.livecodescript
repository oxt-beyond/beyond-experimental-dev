script "CoreInterfaceStacksWithoutWindows"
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

-- Stacks in an engine without windows (one started with -ui). It has no screen,
-- and it ended when a stack was to fill the screen or a menu to be kept on it.

on TestSetup
   TestSkipIf "ui"
end TestSetup

on TestTearDown
   local tName
   repeat for each item tName in "WithoutWindows,WithoutWindowsCopy"
      if there is a stack tName then
         delete stack tName
      end if
   end repeat
end TestTearDown

on TestFullscreenStackWithoutWindows
   local tMode
   repeat for each item tMode in "none,exactFit,letterbox,noBorder,noScale,showAll"
      create stack "WithoutWindows"
      if tMode is not "none" then
         set the fullscreenMode of stack "WithoutWindows" to tMode
      end if
      set the rect of stack "WithoutWindows" to 20, 30, 320, 230
      set the fullscreen of stack "WithoutWindows" to true
      close stack "WithoutWindows"
      open stack "WithoutWindows"
      TestAssertIs "opened, mode" && tMode, the rect of stack "WithoutWindows", "20,30,320,230"
      TestAssertIs "its fullscreen, mode" && tMode, the fullscreen of stack "WithoutWindows", true

      set the rect of stack "WithoutWindows" to 10, 10, 210, 110
      TestAssertIs "its rect set, mode" && tMode, the rect of stack "WithoutWindows", "10,10,210,110"
      set the scaleFactor of stack "WithoutWindows" to 2
      TestAssertIs "its scaleFactor set, mode" && tMode, the scaleFactor of stack "WithoutWindows", 2
      TestAssertIs "and its size, mode" && tMode, \
            the width of stack "WithoutWindows" & comma & the height of stack "WithoutWindows", "200,100"

      clone stack "WithoutWindows"
      set the name of it to "WithoutWindowsCopy"
      TestAssertIs "cloned, mode" && tMode, \
            the width of stack "WithoutWindowsCopy" & comma & the height of stack "WithoutWindowsCopy", "200,100"
      delete stack "WithoutWindowsCopy"
      delete stack "WithoutWindows"
   end repeat
end TestFullscreenStackWithoutWindows

-- (in an engine of its own, as the menu stays attached to the object that opens
-- it until the mouse is clicked)
on TestMenuStacksWithoutWindows
   TestSkipIfNot "shell"
   TestSkipIf "standalone"
   local tStack, tFile, tCommand, tMode
   put the effective filename of me into tStack
   set the itemDelimiter to slash
   put "_stacks-without-windows.livecodescript" into item -1 of tStack
   set the itemDelimiter to comma
   put the temporary folder & slash & "stacks-without-windows-" & random(1000000) & ".txt" into tFile
   repeat for each item tCommand in "pulldown,popup,option"
      add 1 to tMode
      TestRunStack "-ui", tStack, tCommand && quote & tFile & quote
      TestDiagnostic "the engine said:" && the result
      TestAssertIs tCommand && "stack", URL ("file:" & tFile), "mode" && 6 + tMode & ", size 100,300, closed 0"
      if there is a file tFile then
         delete file tFile
      end if
   end repeat
end TestMenuStacksWithoutWindows
