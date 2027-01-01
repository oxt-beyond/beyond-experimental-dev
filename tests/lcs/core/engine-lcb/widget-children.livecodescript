script "CoreEngineWidgetChildren"
/*
Copyright (C) 2027 OXT-Beyond contributors.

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
Widgets inside a widget: "place", "unplace" and "my children" of LiveCode Builder, and the
messages that the widgets inside hear. _widget_parent.lcb does one step at a time.
*/

constant kParent = "com.livecode.lcs_tests.core.engine_lcb.widget_parent"

on TestSetup
   TestSkipIfNot "lcb"
   TestLoadAuxiliaryExtension "_widget_child"
   TestLoadAuxiliaryExtension "_widget_parent"
end TestSetup

on TestTearDown
   if there is a stack "WidgetChildren" then
      delete stack "WidgetChildren"
   end if
   choose browse tool
end TestTearDown

private command MakeWidget
   create stack "WidgetChildren"
   set the defaultStack to "WidgetChildren"
   create widget "P" as kParent
end MakeWidget

-- One step after another. Those that fail are in the result, each with what the error says
private command DoSteps pSteps
   local tStep, tError, tErrors
   set the itemDelimiter to ";"
   repeat for each item tStep in pSteps
      put empty into tError
      try
         set the step of widget "P" to tStep
      catch tError
      end try
      if tError is not empty then
         put tStep & ":" && tError & return after tErrors
      end if
   end repeat
   return tErrors
end DoSteps

private command CheckChildren pWhat, pSteps, pNames
   DoSteps pSteps
   TestAssertIs pWhat && "without an error", the result, empty
   TestAssertIs pWhat, the childNames of widget "P", pNames
end CheckChildren

on TestChildrenHaveLayers
   MakeWidget
   CheckChildren "one after the other", "place one;place two", "one;two;"
   CheckChildren "the first above the second", "place one above two", "two;one;"
   CheckChildren "the first below the second", "place one below two", "one;two;"
   CheckChildren "the first at the top", "place one at top", "two;one;"
   CheckChildren "the first at the bottom", "place one at bottom", "one;two;"
   CheckChildren "the first once more", "place one", "two;one;"
   CheckChildren "beside itself it stays", "place one above one", "two;one;"
   CheckChildren "one is taken out", "unplace one", "two;"
end TestChildrenHaveLayers

-- a child that only gets another layer was open before
on TestChildIsOpenedOnce
   MakeWidget
   DoSteps "place one;place two"
   TestAssertIs "placed without an error", the result, empty
   TestAssertIs "placed", the childHeard of widget "P", "open;"
   DoSteps "place one above two;place one at bottom;place one;place one above one"
   TestAssertIs "moved without an error", the result, empty
   TestAssertIs "moved", the childHeard of widget "P", "open;"
   DoSteps "unplace one"
   TestAssertIs "taken out", the childHeard of widget "P", "open;close;"
   DoSteps "place one"
   TestAssertIs "placed again", the childHeard of widget "P", "open;close;open;"
end TestChildIsOpenedOnce

-- (this ended the engine)
on TestTakingOutWhatIsNotInside
   MakeWidget
   DoSteps "unplace one"
   TestAssert "one that was never inside", "Widget is not a child of this widget" is in the result
   DoSteps "place one;place two;unplace one"
   TestAssertIs "it goes in and out", the result, empty
   DoSteps "unplace one"
   TestAssert "a second time", "Widget is not a child of this widget" is in the result
   TestAssertIs "it heard nothing then", the childHeard of widget "P", "open;close;"
   DoSteps "unplace me"
   TestAssert "the widget itself", "Widget is not a child of this widget" is in the result
   TestAssertIs "the other one is still inside", the childNames of widget "P", "two;"
end TestTakingOutWhatIsNotInside

on TestWidgetIsNotInsideItself
   MakeWidget
   DoSteps "place one;place me"
   TestAssert "an error says so", "Widget cannot be placed inside itself" is in the result
   TestAssertIs "what is inside stays", the childNames of widget "P", "one;"
end TestWidgetIsNotInsideItself

-- "OnStartEditing" and "OnStopEditing", to the widget and to those inside it
on TestWidgetHearsOfTheTool
   MakeWidget
   DoSteps "place one"
   set the childHeard of widget "P" to empty
   choose pointer tool
   TestAssertIs "the pointer tool", the heard of widget "P", "start editing;"
   TestAssertIs "the pointer tool, inside", the childHeard of widget "P", "start editing;"
   choose browse tool
   TestAssertIs "the browse tool", the heard of widget "P", "start editing;stop editing;"
   TestAssertIs "the browse tool, inside", the childHeard of widget "P", "start editing;stop editing;"
   choose browse tool
   TestAssertIs "the browse tool once more", the heard of widget "P", "start editing;stop editing;"
end TestWidgetHearsOfTheTool
