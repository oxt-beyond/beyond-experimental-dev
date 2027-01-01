script "CoreExecution_StackLimits"
/*
Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT
ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

/*
The engine that asks for other stacks, for stack-limits.livecodescript. Four
handlers run, one after the other, and each but the last asks for a smaller
stack. Each line that they write to the standard output has: which handler it
is, the stackLimit, the recursionLimit, the most that the recursionLimit can be
(it is left at that), and how often a handler could call itself with a
recursionLimit of 300000. The last one has the smallest stack that a handler
can run on, and writes what it could work out instead.
*/

local sDepth

on startup
   _Report "first"
   set the stackLimit to 2 * 1024 * 1024
   _Report "asked"
   send "second" to me in 0 milliseconds
end startup

on second
   _Report "second"
   set the stackLimit to 1024 * 1024
   send "third" to me in 0 milliseconds
end second

on third
   _Report "third"
   set the stackLimit to 128 * 1024
   send "fourth" to me in 0 milliseconds
end third

on fourth
   local tSum
   try
      do "put value(" & quote & "1 + (2 * 3)" & quote & ") into tSum"
   catch tSum
      put "error" && item 1 of line 1 of tSum into tSum
   end try
   write "fourth" && the stackLimit && the recursionLimit && "0" && tSum & return to stdout
   quit 0
end fourth

private command _Report pWhen
   local tLine
   put pWhen && the stackLimit && the recursionLimit into tLine

   set the recursionLimit to 300000
   put 0 into sDepth
   try
      _Deeper
   catch tError
   end try

   set the recursionLimit to 8 * 1024 * 1024
   write tLine && the recursionLimit && sDepth & return to stdout
end _Report

private command _Deeper
   add 1 to sDepth
   _Deeper
end _Deeper
