script "ScriptEditorEscapeMenu"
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

-- OXT-Beyond: Escape closes an open menu of the Script Editor. The engine
-- closes it, but it asks the scripts first, and the editor's own handler for
-- the key (it hides the search bar) never let it go on: on Linux, on Windows
-- and in the web IDE only a click beside a menu closed it.
--
-- While a menu is open, the engine sends every key to the button whose menu
-- it is. The engine that runs these tests has no windows and so opens no
-- menu: the tests send Escape themselves, to a window that has the editor's
-- behavior.

constant kStack = "ScriptEditorEscapeMenuProbe"

local sDefaultStack

on TestSetup
   local tBehavior
   put TestGetIDERepositoryPath() & "/Toolset/palettes/script editor/behaviors/revsestackbehavior.livecodescript" into tBehavior
   put the defaultStack into sDefaultStack
   create invisible stack kStack
   set the defaultStack to kStack
   -- the part of the editor that has the search bar
   create group "Editor"
   set the script of group "Editor" to "on hideInteractiveFind" & return & \
         "   set the cSearchBarHidden of me to true" & return & "end hideInteractiveFind"
   create button "File"
   set the style of button "File" to "menu"
   set the menuMode of button "File" to "pulldown"
   create button "Context Menu"
   set the style of button "Context Menu" to "menu"
   set the menuMode of button "Context Menu" to "popup"
   create button "Apply"
   create field "Script"
   -- a script of the user's own, behind everything
   create button "Back"
   set the script of button "Back" to "on escapeKey" & return & \
         "   set the cAsked of me to true" & return & "   pass escapeKey" & return & "end escapeKey"
   insert the script of button "Back" into back
   set the defaultStack to sDefaultStack
   set the behavior of stack kStack to the long id of stack tBehavior
end TestSetup

on TestTeardown
   remove the script of button "Back" of stack kStack from back
   set the behavior of stack kStack to empty
   delete stack kStack
   set the defaultStack to sDefaultStack
end TestTeardown

-- Escape, sent to pObject of the window: what became of it, whether the
-- search bar was hidden, and whether the user's own script was asked
private function __Escape pObject
   local tKey
   set the cSearchBarHidden of group "Editor" of stack kStack to false
   set the cAsked of button "Back" of stack kStack to false
   dispatch "escapeKey" to pObject
   put it into tKey
   -- (dispatch has no word for a message that went straight to the engine)
   if tKey is empty then put "to the engine" into tKey
   return tKey & comma & the cSearchBarHidden of group "Editor" of stack kStack & comma & \
         the cAsked of button "Back" of stack kStack
end __Escape

on TestEscapeWithAMenuOpen
   local tMenu, tDone
   repeat for each item tMenu in "File,Context Menu"
      put __Escape(the long id of button tMenu of stack kStack) into tDone
      TestAssert "Escape reaches the engine, which closes the menu:" && tMenu, item 1 of tDone is "to the engine"
      TestAssert "the search bar stays:" && tMenu, item 2 of tDone is false
      TestAssert "no script of the user's is asked, as before:" && tMenu, item 3 of tDone is false
      if tDone is not "to the engine,false,false" then TestDiagnostic tDone
   end repeat
end TestEscapeWithAMenuOpen

on TestEscapeWithNoMenuOpen
   local tObject, tDone
   repeat for each item tObject in the long id of field "Script" of stack kStack & comma & the long id of button "Apply" of stack kStack
      put __Escape(tObject) into tDone
      TestAssert "Escape hides the search bar, as before:" && word 1 of tObject, tDone is "handled,true,false"
      if tDone is not "handled,true,false" then TestDiagnostic tDone
   end repeat
end TestEscapeWithNoMenuOpen
