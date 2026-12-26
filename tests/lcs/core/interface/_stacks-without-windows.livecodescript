script "CoreInterfaceStacksWithoutWindowsHelper"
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

-- Run by stacks-without-windows.livecodescript in an engine of its own: opens a
-- stack as the menu that $2 names, and writes to the file $3 what became of it.

on startup
   local tReport, tError
   try
      create stack "Menu"
      set the rect of stack "Menu" to 20, 30, 120, 330
      close stack "Menu"
      do $2 && "stack" && quote & "Menu" & quote
      put "mode" && the mode of stack "Menu" & ", size" && the width of stack "Menu" & comma & \
            the height of stack "Menu" into tReport
      close stack "Menu"
      put ", closed" && the mode of stack "Menu" after tReport
   catch tError
      put "error" && tError after tReport
   end try
   put tReport into URL ("file:" & $3)
   quit 0
end startup
