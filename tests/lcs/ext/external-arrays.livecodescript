script "TestExternalArrays"
/*
Copyright (C) 2027 OXT-Beyond contributors.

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
What an external of the newer kind (made with lcidlc) does to an array of the script that has
called it. Since LiveCode 7 a variable that it had looked up by a key was one of its own, so
what it stored there was lost: the array had the key, with nothing in it. And an array was
not copied where it has to be: a key that the external took out was gone from every other
variable with that array, and an array that it kept, or had set as a property, went on
changing with the script's variable, which in the end crashed the engine.

A small external, _external-arrays.cpp, does it all, and _external-arrays.livecodescript
writes what the arrays are after it. The external is compiled here, so this needs a C++
compiler. What it tests is the same on every platform.
*/

local sFolder, sExternal

on TestSetup
   TestSkipIfNot "platform", "Linux"
   if the environment is "server" then
      throw "SKIP test runs a stack with -ui, which the server engine does not"
   end if
   if shell("command -v c++") is empty then
      throw "SKIP test needs a C++ compiler"
   end if

   local tOutput
   put TestMakeFolder() into sFolder
   put sFolder & "/externalarrays.so" into sExternal
   put shell("c++ -shared -fPIC -w -fvisibility=hidden -I" && \
         quote & TestGetEngineRepositoryPath() & "/lcidlc/include" & quote && \
         "-o" && quote & sExternal & quote && \
         quote & _Beside("_external-arrays.cpp") & quote) into tOutput
   if there is not a file sExternal then throw "the external does not compile:" && tOutput
end TestSetup

on TestTeardown
   if sFolder is not empty then TestRemoveFolder sFolder
end TestTeardown

private function _Beside pName
   local tPath
   put the effective filename of me into tPath
   set the itemDelimiter to slash
   put pName into item -1 of tPath
   return tPath
end _Beside

on TestWhatAnExternalDoesToArrays
   local tLines, tExpected, tLine
   -- What was done, and then the script's array, and mostly another variable which had the same
   -- one before, or what the external has returned before that
   put "stored: {a=new b=other letters c=made in={x=3}} {a=1 b=2 in={x=3}}" & return & \
         "stored in an element: {a=1 b=2 in={x=new} more={y=made}} {a=1 b=2 in={x=3}}" & return & \
         "an array in itself: {a=1 b=2 in={self={a=1 b=2 in={self= x=3}} x=3}}" & return & \
         "stored in an empty variable: {a=made}" & return & \
         "exchanged: {a=1 b=2 in={a=1 b=2 in={x=other}}} {x=3}" & return & \
         "numbers: {1=1 2=2 3=3}" & return & \
         "many numbers: 5000" & return & \
         "it and the result: {a=new} {a=new}" & return & \
         "taken out: 1 {b=2 in={x=3}} {a=1 b=2 in={x=3}}" & return & \
         "taken out of an element: more {a=1 b=2 in={x=3}} {a=1 b=2 in={x=3 y=more}}" & return & \
         "an array is taken out: {x=later} {a=1 b=2} {a=1 b=2 in={x=3 y=more}}" & return & \
         "without: {b=2 in={x=3 y=more}} {a=1 b=2 in={x=3 y=more}}" & return & \
         "kept: {a=1 b=2 in={x=3}}" & return & \
         "what a key has is kept: {x=3}" & return & \
         "given back: {a=1 b=2 in={x=3}} {a=later b=2 in={x=3}}" & return & \
         "a property: {a=1 b=2 in={x=3}}" & return & \
         "sent to a handler: {a=1 b=2 in={x=3}}" & return & \
         "sent to an external: {a=1 b=2 in={x=3}}" & return & \
         "stored on a path: {a=new b=2 further={down={z=made}} in={x=new y=made}} {a=1 b=2 in={x=3}}" & return & \
         "taken out on a path: {a=new further={down={z=made}} in={y=made}} {a=1 b=2 in={x=3}}" & return & \
         "stored in a text: 14 text" & return & \
         "stored under a text: 14 {a=1 b=2 in={x=3}}" \
         into tExpected

   TestRunStack "-ui", _Beside("_external-arrays.livecodescript"), quote & sExternal & quote
   put it into tLines
   TestAssertIs "the engine ends as it should", the result, empty
   repeat for each line tLine in tExpected
      TestAssertIs char 1 to offset(": ", tLine) - 1 of tLine, line 1 of tLines, tLine
      delete line 1 of tLines
   end repeat
   TestAssertIs "no more than that", tLines, empty
end TestWhatAnExternalDoesToArrays
