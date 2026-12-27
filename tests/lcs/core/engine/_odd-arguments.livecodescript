script "_oddArguments"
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

-- Run by commandargs.livecodescript in an engine of its own: the numbers of the
-- chars of each argument go to stdout.

private function _Numbers pText
   local tChar, tNumbers
   repeat for each codepoint tChar in pText
      put codepointToNum(tChar) & space after tNumbers
   end repeat
   return word 1 to -1 of tNumbers
end _Numbers

on startup
   local tNumber, tText
   -- ($0 is the engine, and $1 this stack)
   repeat with tNumber = 2 to $# - 1
      put _Numbers(value("$" & tNumber)) & return after tText
   end repeat
   write tText to stdout
   quit 0
end startup
