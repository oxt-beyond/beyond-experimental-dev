script "CoreFirstScripts"
/*
Copyright (C) 2027 OXT-Beyond contributors.

This file is part of OXT-Beyond, a fork of LiveCode Community.

LiveCode is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

LiveCode is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with LiveCode.  If not see <http://www.gnu.org/licenses/>.  */

-- OXT-Beyond: the scripts that new objects begin with (Preferences > New
-- Objects > "Begin with a script"). They are in revToolsSnippets, and were
-- custom properties of a button of the classic Preferences.

constant kStack = "TestFirstScripts"
-- What the Tools palette makes, as tPopulateWithScript in revTools names it
constant kKinds = "standard_button,rectangle_button,label_field,checkbox_button,radiobutton_button,optionmenu_button,combobox_button,pulldownmenu_button,menu_button,field_field,scrollingfield_field,table_field,scrollinglistfield_field"

local sLoaded, sStrict

on TestSetup
   put the mainStacks into sLoaded
   put the explicitVariables into sStrict
   create invisible stack kStack
end TestSetup

on TestTeardown
   set the explicitVariables to sStrict
   lock messages
   delete stack kStack
   if "revToolsSnippets" is not among the lines of sLoaded and "revToolsSnippets" is among the lines of the mainStacks then
      delete stack "revToolsSnippets"
   end if
   unlock messages
end TestTeardown

private function __Script pKind
   dispatch function "oxtToolsFirstScript" to stack "revToolsSnippets" with pKind
   return the result
end __Script

private function __Kinds
   dispatch function "oxtToolsFirstScripts" to stack "revToolsSnippets"
   return the result
end __Kinds

on TestEachCompiles
   local tKind, tScript, tObj, tStrict
   create button "maker" in card 1 of stack kStack
   put it into tObj
   TestAssert "there are some", the number of lines of __Kinds() >= 15
   repeat for each line tKind in __Kinds()
      put __Script(tKind) into tScript
      TestAssert tKind && "has a script", "end " is in tScript
      repeat for each item tStrict in "false,true"
         set the explicitVariables to tStrict
         set the script of tObj to empty
         set the script of tObj to tScript
         if the result is not empty then
            TestDiagnostic tKind & ":" && the result
         end if
         TestAssert tKind && "compiles, variables declared:" && tStrict, line 1 to -1 of the script of tObj is tScript
      end repeat
      set the explicitVariables to sStrict
      TestAssert tKind && "has no stand-in left for a quote", "`" is not in tScript
   end repeat
end TestEachCompiles

on TestTheKindsOfTheToolsPalette
   local tKind
   repeat for each item tKind in kKinds
      TestAssert tKind, __Script(tKind) is not empty
   end repeat
   TestAssert "what has none gets nothing", __Script("no such thing") is empty
end TestTheKindsOfTheToolsPalette

-- (a button that has one does what it says)
on TestTheyRun
   local tObj
   create button "ticked" in card 1 of stack kStack
   put it into tObj
   set the style of tObj to "checkBox"
   set the script of tObj to __Script("checkbox_button")
   dispatch "mouseUp" to tObj
   TestAssert "a check box", it is "handled"
   set the style of tObj to "menu"
   set the menuMode of tObj to "option"
   set the text of tObj to "one" & return & "two" & return & "three"
   set the script of tObj to __Script("optionmenu_button")
   set the menuHistory of tObj to 2
   dispatch "mouseUp" to tObj
   TestAssert "an option menu", it is "handled"
end TestTheyRun
