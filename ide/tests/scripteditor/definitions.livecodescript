script "ScriptEditorDefinitions"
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

-- OXT-Beyond: "Go to definition" in the Script Editor's shortcut menu, for a word that is the
-- name of a handler, or another name that its script gives it (alias "old*" for "new*")

constant kStack = "ScriptEditorDefinitionsProbe"

local sEditor, sDefaultStack

on TestSetup
   put the defaultStack into sDefaultStack
   create stack kStack
   set the defaultStack to kStack
   create button "Library"
   create button "Caller"
   set the script of button "Library" to TestText("alias 'old*' for 'new*'||command newCommand|end newCommand||" & \
         "private command newSecret|end newSecret||function newValue|end newValue|")
   set the behavior of button "Caller" to the long id of button "Library"
   set the script of button "Caller" to TestText("on mouseUp|   oldCommand|   get oldValue()|end mouseUp||on newOwn|end newOwn|")
   set the defaultStack to sDefaultStack
   edit the script of button "Caller" of stack kStack
   TestWaitForTheEditor
   put line 1 of oxtListScriptEditors() into sEditor
end TestSetup

on TestTeardown
   local tEditor
   repeat for each line tEditor in oxtListScriptEditors()
      close tEditor
   end repeat
   TestWaitForTheEditor
   delete stack kStack
   TestWaitForTheEditor
   set the defaultStack to sDefaultStack
end TestTeardown

-- As in reloadscript: the IDE opens and deletes an editor's window in messages of their own
private command TestWaitForTheEditor
   local tStart
   put the milliseconds into tStart
   repeat
      wait 50 milliseconds with messages
      if the milliseconds - tStart > 10000 then
         exit repeat
      end if
      if not (the pendingMessages contains "oxtGoScriptEditor") and not (the pendingMessages contains "oxtSESetCurrentObject") \
            and not (the pendingMessages contains "oxtSEDeleteSubstack") then
         exit repeat
      end if
   end repeat
end TestWaitForTheEditor

private function TestText pText
   replace "'" with quote in pText
   replace "|" with return in pText
   return pText
end TestText

-- What the menu finds for a word in the script of the caller: kind, name, line and object
private function TestDefinitions pWord
   dispatch function "seMatchingDefinitions" to sEditor with pWord, the long id of button "Caller" of stack kStack, "M,mouseUp"
   return the result
end TestDefinitions

private function TestInLibrary pKind, pName, pLine
   return "handler" & comma & pKind & comma & pName & comma & pLine & comma & the long id of button "Library" of stack kStack
end TestInLibrary

on TestAHandlerByItsName
   TestAssertIs "a command", TestDefinitions("newCommand"), TestInLibrary("command", "newCommand", 3)
   TestAssertIs "a function", TestDefinitions("newValue"), TestInLibrary("function", "newValue", 9)
   TestAssertIs "no handler", TestDefinitions("newNothing"), empty
end TestAHandlerByItsName

on TestAHandlerByItsOtherName
   TestAssertIs "a command", TestDefinitions("oldCommand"), TestInLibrary("command", "newCommand", 3)
   TestAssertIs "a function", TestDefinitions("OldValue"), TestInLibrary("function", "newValue", 9)
   TestAssertIs "a private handler has no other name", TestDefinitions("oldSecret"), empty
   TestAssertIs "nor has one of a script without the line", TestDefinitions("oldOwn"), empty
   TestAssertIs "no handler", TestDefinitions("oldNothing"), empty
end TestAHandlerByItsOtherName

-- The IDE's own libraries, whose names began with rev
on TestALibrarysHandlerByTheNameItHad
   local tNew
   put TestDefinitions("oxtMacFromUnixPath") into tNew
   TestAssertIs "it is in a library", item 1 to 3 of tNew, "handler,function,oxtMacFromUnixPath"
   TestAssertIs "and found by the old name", TestDefinitions("revMacFromUnixPath"), tNew
end TestALibrarysHandlerByTheNameItHad
