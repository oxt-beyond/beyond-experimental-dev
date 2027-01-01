script "CoreExecutionStackLimits"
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
The recursionLimit and the stackLimit, in bytes: how much of the engine's own
stack handlers that call each other can take, and how large that stack is to
be. (How deep handlers go is in recursion-depth.livecodescript.)

Only the engine for Windows makes itself another stack when a script changes
the stackLimit, and only once all handlers are done, so a second engine tries
that (_stack-limits.livecodescript).
*/

on TestRecursionLimitValues
   local tBefore, tLeast, tDeeper
   put the recursionLimit into tBefore

   set the recursionLimit to 500000
   TestAssertIs "the recursionLimit is what a script sets", the recursionLimit, 500000
   set the recursionLimit to 399999.6
   TestAssertIs "   rounded", the recursionLimit, 400000

   -- Too little would leave no handler that could set it back
   set the recursionLimit to 1
   put the recursionLimit into tLeast
   TestAssert "the recursionLimit is never too little to call a handler", tLeast > 1
   TestAssertIs "   and one can be called then", _One(), 1
   set the recursionLimit to 0
   TestAssertIs "   nor when it is set to 0", the recursionLimit, tLeast
   set the recursionLimit to -1
   TestAssertIs "   or to less", the recursionLimit, tLeast

   if the platform is "win32" then
      TestAssert "   and it is 64 KB or more on Windows", tLeast >= 65536
      set the recursionLimit to 8 * 1024 * 1024
      TestAssertIs "the recursionLimit leaves 64 KB of the stack on Windows", \
            the recursionLimit, 8 * 1024 * 1024 - 65536
   else
      put _LeastInAHandler() into tDeeper
      TestAssert "   and more where more of the stack is taken", tDeeper > tLeast
      set the recursionLimit to 8 * 1024 * 1024
      TestAssertIs "the recursionLimit can be all of the stack", \
            the recursionLimit, 8 * 1024 * 1024
   end if

   set the recursionLimit to tBefore
   TestAssertIs "the recursionLimit is put back", the recursionLimit, tBefore
end TestRecursionLimitValues

private function _One
   return 1
end _One

private function _LeastInAHandler
   set the recursionLimit to 1
   return the recursionLimit
end _LeastInAHandler

on TestStackLimitValues
   local tBefore
   put the stackLimit into tBefore
   TestAssertIs "the stackLimit is 8 MB", tBefore, 8 * 1024 * 1024
   TestAssertIs "   and so is the effective one", the effective stackLimit, tBefore

   set the stackLimit to 4 * 1024 * 1024
   TestAssertIs "the stackLimit is what a script sets", the stackLimit, 4 * 1024 * 1024
   TestAssertIs "   and the effective one is still that of this stack", the effective stackLimit, tBefore
   set the stackLimit to 5
   TestAssertIs "   even when that is less than a stack can be", the stackLimit, 5

   set the stackLimit to tBefore
   TestAssertIs "the stackLimit is put back", the stackLimit, tBefore
   TestAssertIs "   and the effective one is what it was", the effective stackLimit, tBefore
end TestStackLimitValues

on TestStackLimitOfTheNextStack
   local tOptions, tLine, tNow, tWhen
   if the environment is "server" then
      throw "SKIP the server engine runs no stack of its own as a test"
   end if
   if the environment contains "command line" then
      put "-ui" into tOptions
   end if
   TestRunStack tOptions, _StacksFile(), empty
   if the result is not empty then
      throw "the engine that changes its stack failed:" && the result
   end if
   repeat for each line tLine in it
      put word 2 of tLine into tNow[word 1 of tLine]["stackLimit"]
      put word 3 of tLine into tNow[word 1 of tLine]["recursionLimit"]
      put word 4 of tLine into tNow[word 1 of tLine]["most"]
      put word 5 of tLine into tNow[word 1 of tLine]["depth"]
   end repeat

   constant kEight = 8388608
   constant kTwo = 2097152
   constant kOne = 1048576
   TestAssertIs "the stackLimit is 8 MB in a new engine", tNow["first"]["stackLimit"], kEight
   TestAssertIs "   and what the script asks for when it asks", tNow["asked"]["stackLimit"], kTwo
   TestAssertIs "   and when its handler is done", tNow["second"]["stackLimit"], kTwo
   TestAssertIs "   and it can ask again", tNow["third"]["stackLimit"], kOne
   TestAssertIs "the recursionLimit is 400000 in a new engine", tNow["first"]["recursionLimit"], 400000

   TestAssertIs "a stack of 128 KB can be asked for", tNow["fourth"]["stackLimit"], 131072
   TestAssertIs "   and is enough to read a script and to run it", tNow["fourth"]["depth"], 7

   -- On Windows, the most that the recursionLimit can be shows how large the
   -- stack is
   if the platform is "win32" then
      TestAssertIs "the first stack is 8 MB", tNow["first"]["most"], kEight - 65536
      TestAssertIs "   until the handler that asks for 2 is done", tNow["asked"]["most"], kEight - 65536
      TestAssertIs "the second stack is 2 MB", tNow["second"]["most"], kTwo - 65536
      TestAssertIs "   and the recursionLimit has come down with it", tNow["second"]["recursionLimit"], kTwo - 65536
      TestAssertIs "the third stack is 1 MB", tNow["third"]["most"], kOne - 65536
      TestAssertIs "   and the recursionLimit has come down with it", tNow["third"]["recursionLimit"], kOne - 65536
   else
      repeat for each item tWhen in "first,asked,second,third"
         TestAssertIs "the recursionLimit can be 8 MB in" && tWhen, tNow[tWhen]["most"], kEight
      end repeat
      TestAssertIs "   and stays so", tNow["third"]["recursionLimit"], kEight
   end if

   -- (it is known where each stack begins)
   repeat for each item tWhen in "second,third"
      TestAssert "handlers go as deep in the" && tWhen && "stack as in the first", \
            tNow[tWhen]["depth"] > 100 and \
            abs(tNow[tWhen]["depth"] / tNow["first"]["depth"] - 1) < 0.1
   end repeat
   TestDiagnostic "deep at 300000:" && tNow["first"]["depth"] && tNow["second"]["depth"] && tNow["third"]["depth"]
end TestStackLimitOfTheNextStack

private function _StacksFile
   local tStack
   put the effective filename of me into tStack
   set the itemDelimiter to slash
   put "_stack-limits.livecodescript" into item -1 of tStack
   return tStack
end _StacksFile
