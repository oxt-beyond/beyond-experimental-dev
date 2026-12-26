script "LibraryMessages"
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

/*
Run by library-messages.livecodescript in an engine of its own, with -ui, because a test is
itself called by a script. The arguments after this file's name: the files of the library and
of the widget, how the message comes, and the message. It comes to a button when no script has
called, and leads to the library:

  sendLater  the engine sends it, as its time has come
  sendNow    a handler sends it that the engine has called
  askWidget  (the message is a property of the widget)

What this writes to stdout, a line each: who was "told" something, the number of each "error",
and what the library "got".
*/

local sMessage

private command _say pWhat
   write pWhat & return to stdout
end _say

on startUp
   -- $0 is the engine in a standalone engine, and this stack's file in the
   -- development one
   local tIndex
   repeat with tIndex = 0 to $#
      if value("$" & tIndex) ends with "_library-messages.livecodescript" then exit repeat
   end repeat
   repeat for each item tOffset in "1,2"
      load extension from file value("$" & (tIndex + tOffset))
      if the result is not empty then _say "not loaded:" && the result
   end repeat
   put value("$" & (tIndex + 4)) into sMessage

   create invisible stack "Library Messages"
   set the defaultStack to "Library Messages"
   create button "Addressee"
   create widget "Asks" as "com.livecode.lcs_tests.core.engine_lcb.widget_caller"
   insert the script of me into back

   send value("$" & (tIndex + 3)) to me in 0 milliseconds
   send "finish" to me in 100 milliseconds
end startUp

on sendLater
   send sMessage to button "Addressee" of stack "Library Messages" in 0 milliseconds
end sendLater

on sendNow
   send sMessage to button "Addressee" of stack "Library Messages"
end sendNow

on askWidget
   do "get the" && sMessage && "of widget" && quote & "Asks" & quote && \
         "of stack" && quote & "Library Messages" & quote
end askWidget

on told
   _say "told:" && the short name of the target
end told

on finish
   _say "got:" && TestLibraryMessageLog()
   quit 0
end finish

on errorDialog pError
   _say "error:" && item 1 of line 1 of pError
end errorDialog
