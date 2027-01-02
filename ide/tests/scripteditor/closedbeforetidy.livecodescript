script "ScriptEditorClosedBeforeTidy"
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

-- OXT-Beyond: the Script Editor tidies its buttons some milliseconds after it
-- was moved or resized. When the window was gone by then, that was a script
-- error, and the window that shows errors opened.

constant kEditor = "revNewScriptEditor 1"
constant kAside = "ScriptEditorClosedBeforeTidyAside"

on TestNoEditorToTidy
   local tError, tMoved
   -- (an editor an earlier test opened has another name meanwhile)
   lock messages
   put there is a stack kEditor into tMoved
   if tMoved then set the name of stack kEditor to kAside
   try
      send "pFixupMacElements" to stack "revseutilities"
   catch tError
   end try
   if tMoved then set the name of stack kAside to kEditor
   unlock messages
   TestDiagnostic "the error is" && quote & tError & quote
   TestAssert "the script editor's library is there", there is a stack "revseutilities"
   TestAssert "nothing to tidy is no error", tError is empty
end TestNoEditorToTidy
