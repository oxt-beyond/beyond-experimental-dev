script "CoreEngineLcbHandlers"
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
What goes wrong when handlers of LiveCode Builder extensions are called (libscript). All of it
could end the engine, with LiveCode 9.6.3 too:

- an extension that is unloaded by what one of its own handlers calls
- a handler of a widget that is kept by an extension, and called when the widget is gone
- a handler that calls itself without end, and one that a C function calls which it has called
- "nothing" for a number of a C function that says that it may be left out
- a C function that gives the address of a function where a handler is expected
- a property of a widget whose handler is one of a library, or of C
*/

constant kLibrary = "com.livecode.lcs_tests.core.engine_lcb.handlers"
constant kWidget = "com.livecode.lcs_tests.core.engine_lcb.widget_handlers"

on TestSetup
   TestSkipIfNot "lcb"

   TestLoadAuxiliaryExtension "_handlers"
end TestSetup

on TestTeardown
   -- (A test may have unloaded them)
   if there is a stack "Handlers" then delete stack "Handlers"
   if kWidget is among the lines of the loadedExtensions then unload extension kWidget
   if kLibrary is among the lines of the loadedExtensions then unload extension kLibrary
end TestTeardown

-- The error that a call ends with, or what it gives
private function _TryCall pCall
   local tAnswer
   try
      do "put" && pCall && "into tAnswer"
      return "gives" && tAnswer
   catch tError
      -- (the number of the error, and then what the extension says)
      repeat for each line tLine in tError
         if TestErrorMatches(item 1 of tLine, "EE_EXTENSION_ERROR_DESCRIPTION") then
            return "error:" && item 4 to -1 of tLine
         end if
      end repeat
      return "another error:" && tError
   end try
end _TryCall

private command _AssertError pDescription, pCall, pError
   local tGot
   put _TryCall(pCall) into tGot
   TestDiagnostic pCall && "->" && char 1 to 200 of tGot
   TestAssert pDescription, tGot is "error:" && pError
end _AssertError

------------------------------------------------ an extension that is unloaded

on TestUnloadedByItsOwnHandler
   local tText
   put TestHandlersRunScript("unload extension" && quote & kLibrary & quote) into tText
   TestAssertIs "the handler that has unloaded its extension goes on", tText, "before and after"
   TestAssert "the extension is no longer there", kLibrary is not among the lines of the loadedExtensions
   TestAssertThrow "and its handlers are not", "_CallTheLibrary", the long id of me, "EE_FUNCTION_BADFUNCTION"

   TestLoadAuxiliaryExtension "_handlers"
   TestAssertIs "it can be loaded again", TestHandlersRunScript("get 1"), "before and after"
end TestUnloadedByItsOwnHandler

on _CallTheLibrary
   get TestHandlersRunScript("get 1")
end _CallTheLibrary

------------------------------------------------ a handler that is kept

private command _MakeWidget
   TestLoadAuxiliaryExtension "_widget_handlers"
   create invisible stack "Handlers"
   set the defaultStack to "Handlers"
   create widget "Giver" as kWidget
   TestAssert "the widget has given its handlers", the handlersGiven of widget "Giver"
end _MakeWidget

on TestKeptHandlerOfAWidget
   _MakeWidget
   TestAssertIs "a library calls the handler of a widget", TestHandlersCallKept(), "the widget's"
   set the handlersAnswer of widget "Giver" to "another"
   TestAssertIs "which has the widget's variables", TestHandlersCallKept(), "another"
   TestAssertIs "and C code calls it", TestHandlersCallKeptFromC(), true
   TestHandlersForgetKept
   TestAssertIs "it can be forgotten", TestHandlersCallKept(), "there is none"
end TestKeptHandlerOfAWidget

on TestKeptHandlerOfADeletedWidget
   _MakeWidget
   delete widget "Giver"
   -- (what is deleted goes when the engine is idle)
   wait 100 milliseconds with messages
   _AssertError "the handler of a widget that is gone is not called", "TestHandlersCallKept()", \
         "the handler's widget or extension no longer exists"
   _AssertError "nor by C code", "TestHandlersCallKeptFromC()", \
         "the handler's widget or extension no longer exists"
   TestHandlersForgetKept
   TestAssertIs "it can be forgotten", TestHandlersCallKept(), "there is none"
end TestKeptHandlerOfADeletedWidget

on TestKeptHandlerOfAnUnloadedWidget
   _MakeWidget
   delete stack "Handlers"
   wait 100 milliseconds with messages
   unload extension kWidget
   TestAssertIs "the widget's extension is unloaded", the result, empty
   _AssertError "its handler is not called", "TestHandlersCallKept()", \
         "the handler's widget or extension no longer exists"
   TestHandlersForgetKept
end TestKeptHandlerOfAnUnloadedWidget

------------------------------------------------ properties without a handler of the widget

on TestPropertyWithTheHandlerOfAnother
   _MakeWidget
   local tAnswer, tErrors
   repeat for each item tProperty in "handlersOfC,handlersOfLibrary"
      try
         put the tProperty of widget "Giver" into tAnswer
      catch tError
         put tProperty & comma after tErrors
      end try
   end repeat
   TestAssertIs "none of them can be read", tErrors, "handlersOfC,handlersOfLibrary,"

   put empty into tErrors
   try
      set the handlersOfC of widget "Giver" to 1
   catch tErrors
   end try
   TestAssert "nor be set", tErrors is not empty
   TestAssertIs "the widget's others can be read", the handlersAnswer of widget "Giver", "the widget's"
end TestPropertyWithTheHandlerOfAnother

------------------------------------------------ handlers that call themselves

on TestHandlerThatCallsItself
   TestAssertIs "a handler can call itself often", TestHandlersCallThemselvesThisOften(100000), 100000
   _AssertError "but not without end", "TestHandlersCallThemselves()", "too much recursion"
   TestAssertIs "after that it can as often again", TestHandlersCallThemselvesThisOften(100000), 100000
end TestHandlerThatCallsItself

-- The error says where the first of them were called, not where a million were
on TestErrorOfAHandlerThatCallsItself
   local tError
   try
      get TestHandlersCallThemselves()
   catch tError
   end try
   TestDiagnostic the number of lines of tError && "lines of error"
   TestAssert "there is an error, and it is no longer than one can read", \
         the number of lines of tError is among the items of "1" is false and \
         the number of lines of tError < 1000
end TestErrorOfAHandlerThatCallsItself

on TestHandlerThatCCodeCallsAgain
   _AssertError "a sort in a sort in a sort without end", "TestHandlersSortInASort()", "too much recursion"
   TestDiagnostic TestHandlersCompared() && "comparisons"
   -- (One at each depth: after the error none goes as deep once more)
   TestAssert "ends as soon as it is too deep", TestHandlersCompared() < 20000
end TestHandlerThatCCodeCallsAgain

------------------------------------------------ C functions

on TestNothingForANumberOfC
   TestAssertIs "a number for a number of a C function", TestHandlersANumberForANumber(), 98
   local tGot
   put _TryCall("TestHandlersNothingForANumber()") into tGot
   TestDiagnostic tGot
   TestAssert "nothing is no number for it", tGot begins with \
         "error: Value is not of correct type for passing as argument"
end TestNothingForANumberOfC

on TestAddressOfAFunction
   TestAssertIs "no address is nothing", TestHandlersNoFunctionFromC(), true
   _AssertError "an address is no handler", "TestHandlersFunctionFromC()", \
         "a function of a library cannot be used as a handler"
end TestAddressOfAFunction
