script "Gtk2ExternalApp"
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

-- Run by gtk2-external.livecodescript in an engine of its own, on the test's screen:
-- uses an external ($OXT_GTK2_EXTERNAL) and an extension ($OXT_GTK2_EXTENSION) that
-- make a label with GTK 2, and writes what comes of it.
on startup
   set the externals of the templateStack to $OXT_GTK2_EXTERNAL
   create stack "Gtk2ExternalHost"
   reset the templateStack
   start using stack "Gtk2ExternalHost"
   write "the external has [" & the externalFunctions of stack "Gtk2ExternalHost" & "]" & LF to stdout
   try
      write "its label says [" & value("oxtGtk2Label(" & quote & "one" & quote & ")") & "]" & LF to stdout
   catch tError
      write "it has no label" & LF to stdout
   end try

   set the revLibraryMapping["oxtgtk2external"] to $OXT_GTK2_EXTERNAL
   load extension from file $OXT_GTK2_EXTENSION
   write "the extension is loaded [" & the result & "]" & LF to stdout
   try
      write "its label says [" & TestGtk2Label("two") & "]" & LF to stdout
   catch tError
      -- (the error is a list, one line for each of its parts)
      replace LF with "; " in tError
      write "it has none: [" & tError & "]" & LF to stdout
   end try
   quit 0
end startup
