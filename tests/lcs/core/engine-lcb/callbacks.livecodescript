script "CoreEngineExtensionsCallbacks"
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

-- C code that is given a handler of an extension calls it through a function
-- pointer that the engine makes with libffi, on the web with JavaScript
-- (libfoundation/src/foundation-handler.cpp). MCProperListApply, an engine
-- function, calls one for each element of a list for as long as it returns
-- true, and returns whether it came to the end.

on TestSetup
   TestSkipIfNot "lcb"

   TestLoadAuxiliaryExtension "_callbacks"
end TestSetup

on TestHandlerCalledFromC
   local tResults
   put TestCallbackReturnsTrue() into tResults
   TestDiagnostic "sum:" && tResults[1] & ", came to the end:" && tResults[2]
   TestAssert "C code calls the handler with each element", tResults[1] is 21
   TestAssert "true from the handler is true to it", tResults[2] is true
end TestHandlerCalledFromC

-- A comparison's answer is a C value (a CBool), and the handler hands it back
-- as it is: C code got false, whatever it was
on TestHandlerReturnsAComparison
   local tResults
   put TestCallbackReturnsComparison() into tResults
   TestDiagnostic "sum:" && tResults[1] & ", came to the end:" && tResults[2]
   TestAssert "true from a comparison is true to C code, and false false", tResults[1] is 6
   TestAssert "and false ends what it does", tResults[2] is false
end TestHandlerReturnsAComparison
