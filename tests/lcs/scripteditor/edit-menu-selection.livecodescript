script "TestScriptEditorEditMenuSelection"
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

-- The script editor's Edit menu greyed out Cut and Copy while exactly one
-- char was selected: it took text to be selected only when the first char
-- of the selectedChunk was before the last ("char 5 to 5" is one char).
-- chunkHasSelectedText now decides it: one char or more is a selection, a
-- caret ("char 5 to 4") and nothing at all (empty) are not, as before.
--
-- The editor's behaviors have syntax that compiles only in the IDE, so the
-- handlers are compiled on their own, from their files, as the script of
-- a button.

local sMenubar

on TestSetup
   TestSkipIfNot "desktop"
   create stack "TestEditMenuSelectionStack"
   set the defaultStack to "TestEditMenuSelectionStack"

   local tMenubar
   put __Read("revsemenubarbehavior") into tMenubar
   create button "menubar"
   put the long id of button "menubar" into sMenubar
   set the script of sMenubar to \
         "command oxtSEGetMode" & return & "return " & quote & "edit" & quote & return & "end oxtSEGetMode" & return & \
         "function testHasText pChunk" & return & "return chunkHasSelectedText(pChunk)" & return & "end testHasText" & return & \
         "function testContext" & return & "return buildMenusGetContext()" & return & "end testContext" & return & \
         __Handler(tMenubar, "private function", "chunkHasSelectedText") & return & \
         __Handler(tMenubar, "private function", "buildMenusGetContext")
   TestAssert "the Edit menu's selection check compiles", the result is empty
end TestSetup

on TestTeardown
   if there is a stack "TestEditMenuSelectionStack" then
      delete stack "TestEditMenuSelectionStack"
   end if
end TestTeardown

--------------------------------------------------------------------------------

private function __HasText pChunk
   dispatch function "testHasText" to sMenubar with pChunk
   return the result
end __HasText

on TestOneCharIsASelection
   TestAssert "one char is selected text", __HasText("char 5 to 5 of field 1")
   TestAssert "the first char alone is selected text", __HasText("char 1 to 1 of field 2 of card id 1002 of stack " & quote & "x" & quote)
end TestOneCharIsASelection

on TestManyCharsAreStillASelection
   TestAssert "five chars are selected text", __HasText("char 5 to 9 of field 1")
end TestManyCharsAreStillASelection

on TestCaretAndNothingAreStillNotASelection
   TestAssert "a caret is not selected text", not __HasText("char 5 to 4 of field 1")
   TestAssert "a caret before the first char is not selected text", not __HasText("char 1 to 0 of field 1")
   TestAssert "no selectedChunk is not selected text", not __HasText(empty)
end TestCaretAndNothingAreStillNotASelection

private function __Context
   dispatch function "testContext" to sMenubar
   return the result
end __Context

on TestNoSelectionStillGreysOutCutAndCopy
   -- The menu's own question, with nothing selected (selecting text in a
   -- field needs a window, which the test runner's engine does not have)
   select empty
   local tContext
   put __Context() into tContext
   TestAssert "no selection: Cut and Copy stay greyed out", tContext["textSelected"] is false
   -- and it still answers the other things the menus need
   TestAssert "the context still has the mode", tContext["mode"] is "edit"
   TestAssert "the context still says whether there is text to paste", tContext["clipboardText"] is a boolean
end TestNoSelectionStillGreysOutCutAndCopy

--------------------------------------------------------------------------------

private function __Read pName
   local tText
   put textDecode(url ("binfile:" & TestGetIDERepositoryPath() & \
         "/Toolset/palettes/script editor/behaviors/" & pName & ".livecodescript"), "UTF-8") into tText
   -- (a checkout on Windows ends its lines with CR LF)
   replace numToChar(13) & numToChar(10) with return in tText
   return tText
end __Read

-- One handler of a file, private made public so the test can call it
private function __Handler pText, pKind, pName
   local tStart, tEnd
   put offset(return & pKind && pName, pText) into tStart
   if tStart is 0 then
      throw "the editor has no" && pKind && pName
   end if
   put offset(return & "end" && pName, pText, tStart) into tEnd
   if tEnd is 0 then
      throw "the editor's" && pName && "has no end"
   end if
   local tHandler
   put char tStart + 1 to tStart + tEnd + length("end" && pName) of pText into tHandler
   if word 1 of tHandler is "private" then
      delete word 1 of tHandler
   end if
   return tHandler
end __Handler
