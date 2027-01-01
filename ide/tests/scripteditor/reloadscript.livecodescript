script "ScriptEditorReloadScript"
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

-- OXT-Beyond: a script that is open in the Script Editor and is set by
-- something else, such as the xTalk Assistant (revSEReloadTargetObject).
-- The editor kept showing the old one until its window came to the front,
-- and then asked whether to reload it. It now shows the new one when it is
-- told, unless the person has typed in it.

constant kStack = "ScriptEditorReloadProbe"

local sEditor, sDefaultStack

on TestSetup
   put the defaultStack into sDefaultStack
   create stack kStack
   set the defaultStack to kStack
   create button "One"
   create button "Two"
   set the script of button "One" to TestScript("one")
   set the script of button "Two" to TestScript("two")
   set the defaultStack to sDefaultStack
   edit the script of button "Two" of stack kStack
   edit the script of button "One" of stack kStack
   TestWaitForTheEditor
   put line 1 of revListScriptEditors() into sEditor
   if sEditor is not empty then
      dispatch "revSESetCurrentObject" to sEditor with revRuggedId(TestObject("One"))
   end if
end TestSetup

on TestTeardown
   local tEditor
   repeat for each line tEditor in revListScriptEditors()
      close tEditor
   end repeat
   TestWaitForTheEditor
   delete stack kStack
   TestWaitForTheEditor
   set the defaultStack to sDefaultStack
end TestTeardown

-- The IDE opens an editor's window, gives it its script and takes a closed
-- one out of memory in messages of their own. On a busy computer they come
-- late: the one that opens a window when it was closed already, and the one
-- that deletes it when the next test has made another of the same name.
-- Waits until none is on its way, 10 seconds at most.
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

private function TestScript pWord
   local tScript, tLine
   put "on mouseUp" & return & "   put" && quote & pWord & quote & return & "end mouseUp" & return into tScript
   repeat with tLine = 1 to 200
      put return & "-- line" && tLine after tScript
   end repeat
   return tScript
end TestScript

-- The text the editor shows
private function TestShown
   return the text of field "Script" of group "Editor" of sEditor
end TestShown

private function TestObject pName
   return the long id of button pName of stack kStack
end TestObject

-- What the editor answers when it is told that the script of pName was set
private function TestReload pName
   local tObject
   put TestObject(pName) into tObject
   dispatch "revSEReloadTargetObject" to sEditor with tObject
   return the result
end TestReload

private function TestAsk pMessage, pObject, pPart
   if pPart is not empty then
      dispatch pMessage to group pPart of sEditor with pObject
   else if pMessage is "seGetChecksum" then
      dispatch function pMessage to sEditor with pObject
   else
      dispatch pMessage to sEditor with pObject
   end if
   return the result
end TestAsk

on TestTheScriptInFront
   local tNew
   TestAssert "an editor is open", there is a sEditor
   TestAssert "it shows the script", TestShown() is the script of button "One" of stack kStack
   if not (there is a sEditor) then
      TestDiagnostic the openStacks
   end if

   set the vScroll of field "Script" of group "Editor" of sEditor to 400
   put "-- new" & return & TestScript("uno") into tNew
   set the script of button "One" of stack kStack to tNew
   TestAssert "it is not told yet", TestShown() is not the script of button "One" of stack kStack
   TestAssert "it takes the new script", TestReload("One") is empty
   TestAssert "it shows the new script", TestShown() is the script of button "One" of stack kStack
   TestAssert "it is scrolled as it was", the vScroll of field "Script" of group "Editor" of sEditor is 400
   TestAssert "nothing is unapplied", TestAsk("revSEGetModifiedObjects") is empty
   TestAssert "the tab is as it was", TestAsk("revSEGetCurrentObject") is revRuggedId(TestObject("One"))
end TestTheScriptInFront

-- Where what is selected in a script goes when the script becomes another
private function TestMoved pFrom, pTo, pOld, pNew
   dispatch function "scriptSelectionMoved" to group "Editor" of sEditor with pFrom & comma & pTo, pOld, pNew
   return the result
end TestMoved

on TestWhereASelectionGoes
   -- (a caret is the char after it and the char before it)
   TestAssert "the same script leaves it", TestMoved(3, 5, "abcdef", "abcdef") is "3,5"
   TestAssert "before the change it stays", TestMoved(3, 2, "abcdef", "abcdXXef") is "3,2"
   TestAssert "after the change it moves on", TestMoved(6, 5, "abcdef", "abcdXXef") is "8,7"
   TestAssert "and back", TestMoved(8, 7, "abcdXXef", "abcdef") is "6,5"
   TestAssert "at the end it stays at the end", TestMoved(7, 6, "abcdef", "abcdXXef") is "9,8"
   TestAssert "in what is gone it goes to where that was", TestMoved(6, 5, "abcdXXef", "abcdef") is "5,4"
   TestAssert "what is selected on both sides of the change stays selected", TestMoved(2, 6, "abcdef", "abcdXXef") is "2,8"
   TestAssert "upper and lower case are not the same", TestMoved(6, 5, "abcdef", "aBCDDef") is "7,6"
   TestAssert "an empty script has one place", TestMoved(6, 5, "abcdef", empty) is "1,0"
   TestAssert "from an empty script", TestMoved(1, 0, empty, "abcdef") is "1,0"
end TestWhereASelectionGoes

-- The line and the char of it that the caret of the editor is at, and
-- whether the editor has the keyboard. (Setting the text took the caret to
-- the end of the script, where the next key went.)
private function TestCaret
   local tEditorField, tEnd
   put the long id of field "Script" of group "Editor" of sEditor into tEditorField
   if the focusedObject is not tEditorField then
      return "no keyboard"
   end if
   put word 4 of the selectedChunk into tEnd
   return the number of lines of (char 1 to tEnd of TestShown()) && the number of chars of the last line of (char 1 to tEnd of TestShown())
end TestCaret

on TestTheCaretStays
   local tNew, tEditorField
   put the long id of field "Script" of group "Editor" of sEditor into tEditorField
   focus on tEditorField
   select after char 5 of line 20 of tEditorField
   wait 100 milliseconds with messages
   if TestCaret() is not "20 5" then
      TestSkip "the caret of an open script", "nothing has the keyboard here"
      exit TestTheCaretStays
   end if

   put TestScript("one") into tNew
   replace "-- line 100" with "-- line 100 is changed" in tNew
   set the script of button "One" of stack kStack to tNew
   get TestReload("One")
   TestAssert "a change below it leaves it", TestCaret() is "20 5"

   put "-- a" & return & "-- b" & return before tNew
   set the script of button "One" of stack kStack to tNew
   get TestReload("One")
   TestAssert "a change above it takes it along with its line", TestCaret() is "22 5"

   -- the keyboard is in another window, as when Apply is clicked
   create stack "ScriptEditorReloadOther"
   set the defaultStack to "ScriptEditorReloadOther"
   create field "Typing"
   put "some words" into field "Typing" of stack "ScriptEditorReloadOther"
   select after char 4 of field "Typing" of stack "ScriptEditorReloadOther"
   wait 100 milliseconds with messages
   put "-- c" & return before tNew
   set the script of button "One" of stack kStack to tNew
   get TestReload("One")
   TestAssert "the keyboard stays where it is", \
         the selectedChunk is "char 5 to 4 of field 1" and the short name of the focusedObject is "Typing"
   delete stack "ScriptEditorReloadOther"
   focus on tEditorField
   wait 100 milliseconds with messages
   TestAssert "the caret is at its text when the editor has the keyboard again", TestCaret() is "23 5"
   set the defaultStack to sDefaultStack
end TestTheCaretStays

on TestTheListOfHandlers
   set the script of button "One" of stack kStack to TestScript("one") & return & "on afterwards" & return & "end afterwards"
   get TestReload("One")
   TestAssert "the list beside the script has the new handler", \
         "afterwards" is in the text of field "Handlers" of group "Left Handler List" of group "Left Bar" of sEditor
end TestTheListOfHandlers

on TestATabThatIsNotInFront
   -- its text was kept when the other tab was turned to
   dispatch "revSESetCurrentObject" to sEditor with revRuggedId(TestObject("Two"))
   dispatch "revSESetCurrentObject" to sEditor with revRuggedId(TestObject("One"))

   set the script of button "Two" of stack kStack to TestScript("dos")
   TestAssert "it is taken", TestReload("Two") is empty
   TestAssert "the tab in front stays", TestAsk("revSEGetCurrentObject") is revRuggedId(TestObject("One"))
   TestAssert "and shows its own script", TestShown() is the script of button "One" of stack kStack

   dispatch "revSESetCurrentObject" to sEditor with revRuggedId(TestObject("Two"))
   TestAssert "the other tab has its new script", TestShown() is the script of button "Two" of stack kStack
end TestATabThatIsNotInFront

on TestTypingIsNotLost
   local tTyped, tObject
   put revRuggedId(TestObject("One")) into tObject
   dispatch "textReplace" to group "Editor" of sEditor with 1, empty, "-- typed" & return, tObject, empty, true
   put TestShown() into tTyped
   TestAssert "it is typed", tTyped begins with "-- typed"

   set the script of button "One" of stack kStack to TestScript("uno")
   TestAssert "the editor says why it leaves it", TestReload("One") is "edited"
   TestAssert "what was typed is still there", TestShown() is tTyped
   TestAssert "and is still unapplied", TestAsk("getDirty", tObject, "Editor") is true
   TestAssert "the script is not touched", the script of button "One" of stack kStack is TestScript("uno") & return
   -- (so the editor asks, as before, when its window comes to the front)
   TestAssert "the editor knows the script is another", \
         TestAsk("seGetChecksum", tObject) is not md5Digest(the script of button "One" of stack kStack)
end TestTypingIsNotLost

-- Undo keeps places in the text: after another text came they are the wrong
-- ones
on TestUndoAfterwards
   local tObject
   put revRuggedId(TestObject("One")) into tObject
   dispatch "textReplace" to group "Editor" of sEditor with 1, empty, "-- typed" & return, tObject, empty, true
   dispatch "revSEApplyAll" to sEditor with tObject
   TestAssert "what is typed is applied", the script of button "One" of stack kStack begins with "-- typed"
   TestAssert "it can be undone", TestAsk("undoAvailable", empty, "Editor") is true

   set the script of button "One" of stack kStack to TestScript("uno")
   TestAssert "the new script is taken", TestReload("One") is empty
   dispatch "textUndo" to group "Editor" of sEditor
   TestAssert "Undo does not spoil the new script", TestShown() is the script of button "One" of stack kStack
   dispatch "textRedo" to group "Editor" of sEditor
   TestAssert "nor does Redo", TestShown() is the script of button "One" of stack kStack

   -- and what is typed from now on can be undone as ever
   dispatch "textReplace" to group "Editor" of sEditor with 1, empty, "-- again" & return, tObject, empty, true
   TestAssert "typing goes on", TestShown() begins with "-- again"
   dispatch "textUndo" to group "Editor" of sEditor
   TestAssert "and is undone", TestShown() is the script of button "One" of stack kStack
end TestUndoAfterwards

on TestWhatHasNoTab
   local tCard
   put the long id of card 1 of stack kStack into tCard
   set the script of tCard to TestScript("card")
   dispatch "revSEReloadTargetObject" to sEditor with tCard
   TestAssert "a script that is not open is no trouble", the result is empty
   TestAssert "and is not opened", the number of lines of TestAsk("revSEGetTargetObjects") is 2
   TestAssert "a script that is the same is no trouble", TestReload("One") is empty
end TestWhatHasNoTab

-- The change that the xTalk Assistant makes, and its Undo: the editor
-- follows both, with nothing asked
on TestTheAssistantChangesTheScript
   local tFolder, tCore, tBuild, tJson, tDone, tWas
   put TestGetIDERepositoryPath() & "/Extensions/org.openxtalk.plugin.xtalkassistant" into tFolder
   put tFolder & "/xtalkassistant-core.livecodescript" into tCore
   put tFolder & "/xtalkassistant-build.livecodescript" into tBuild
   start using stack tCore
   start using stack tBuild
   put the script of button "One" of stack kStack into tWas

   put "{`changes`:[{`action`:`set`,`object`:" & the id of button "One" of stack kStack & \
         ",`script`:`on mouseUp\n   beep\nend mouseUp`}]}" into tJson
   replace "`" with quote in tJson
   put xtaBuildApply(xtaBuildPlan(xtaJsonParse(tJson), the long id of stack kStack)) into tDone
   TestAssert "the change is made", tDone["ok"] is true and "beep" is in the script of button "One" of stack kStack
   TestAssert "the editor shows it", TestShown() is the script of button "One" of stack kStack
   TestAssert "and has nothing to ask about", \
         TestAsk("seGetChecksum", revRuggedId(TestObject("One"))) is md5Digest(the script of button "One" of stack kStack)

   put xtaBuildUndo(tDone["entry"]) into tDone
   TestAssert "it is undone", tDone["ok"] is true and the script of button "One" of stack kStack is tWas
   TestAssert "the editor shows that", TestShown() is tWas

   stop using stack tBuild
   stop using stack tCore
end TestTheAssistantChangesTheScript

-- An editor that is closed again right after it was opened is still in
-- memory when it is given its script, in a message of its own: the engine
-- crashed as it colored the text of a field that is not open.
on TestAClosedWindowIsGivenAScript
   local tShown
   if not (there is a sEditor) then
      TestAssert "an editor is open", false
      exit TestAClosedWindowIsGivenAScript
   end if
   put TestShown() into tShown
   set the destroyStack of sEditor to false
   close sEditor
   TestAssert "it is closed, and still there", there is a sEditor and the mode of sEditor is 0

   dispatch "revSESetCurrentObject" to sEditor with revRuggedId(TestObject("Two"))
   TestAssert "a script it is given then is let be", there is a sEditor and the mode of sEditor is 0

   toplevel sEditor
   TestAssert "it shows what it showed when it is opened again", TestShown() is tShown
   -- (it starts afresh as it opens, without tabs)
   dispatch "revSEAddTargetObject" to sEditor with revRuggedId(TestObject("Two"))
   dispatch "revSESetCurrentObject" to sEditor with revRuggedId(TestObject("Two"))
   TestAssert "and then takes the script", TestShown() is the script of button "Two" of stack kStack
   set the destroyStack of sEditor to true
end TestAClosedWindowIsGivenAScript
