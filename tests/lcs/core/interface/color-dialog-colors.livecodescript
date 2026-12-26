script "CoreInterfaceColorDialogColors"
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

-- The sixteen colors that the color dialog of Windows offers to keep. The
-- other platforms have none: there the property takes any value and is empty.

local sOldColors

on TestSetup
   put the colorDialogColors into sOldColors
end TestSetup

on TestTeardown
   set the colorDialogColors to sOldColors
end TestTeardown

private command _TestColors pDescription, pColors, pExpected
   set the colorDialogColors to pColors
   if the platform is "Win32" then
      TestAssertIs pDescription, word 1 to -1 of the colorDialogColors, pExpected
      TestAssertIs "with a line for each of the sixteen", \
            the number of lines of (the colorDialogColors & "x"), 16
   else
      TestAssertIs pDescription, the colorDialogColors, empty
   end if
end _TestColors

on TestColorDialogColors
   _TestColors "two colors", "255,0,0" & return & "0,0,255", "255,0,0" & return & "0,0,255"
   _TestColors "by name", "red" & return & "blue", "255,0,0" & return & "0,0,255"
   _TestColors "one left out", "255,0,0" & return & return & "0,0,255", \
         "255,0,0" & return & return & "0,0,255"
   _TestColors "none", empty, empty
end TestColorDialogColors

-- (the engine read the rest of the sixteen from past the end of its list)
on TestColorDialogColorsThatAreNone
   _TestColors "what is no color leaves its place empty", \
         "255,0,0" & return & "not a color" & return & "0,0,255", \
         "255,0,0" & return & return & "0,0,255"
   _TestColors "also when it comes first", "not a color" & return & "0,255,0", "0,255,0"
   _TestColors "or alone", "not a color", empty
end TestColorDialogColorsThatAreNone

-- (each empty place took the engine's own empty string away once, until
-- nothing was left of it and the engine ended)
on TestColorDialogColorsReadManyTimes
   local tColors
   set the colorDialogColors to empty
   repeat 20000
      put the colorDialogColors into tColors
   end repeat
   TestAssertIs "they are still empty", word 1 to -1 of tColors, empty
end TestColorDialogColorsReadManyTimes
