script "PaletteKeyboardCheck"
/*
Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond, a fork of LiveCode Community.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

-- The user's stack of tools/ci/palette_keyboard_check.py, which the IDE opens
-- as it opens any stack it is given. It has a field to type into, in a part
-- of the screen where the IDE puts none of its windows. Five times a second it
-- writes what the check reads to the file $OXT_PK_STATE: the text of the field,
-- and where the field, the stack and the IDE's palettes are, and their windows.

constant kStacks = "PaletteKeyboardCheck,revMenubar,revTools,revPropertyInspector 1,revNewScriptEditor 1,message box"

on openStack
   if there is not a field "typed" then
      reset the templateField
      create field "typed"
      set the lockText of field "typed" to false
      reset the templateField
   end if
   set the rect of this stack to 1500, 200, 2200, 640
   -- (a stack that is only a script is not visible of itself)
   set the visible of this stack to true
   set the rect of field "typed" to 300, 300, 680, 420
   pkReport
end openStack

on pkReport
   -- (a stack that is given to the IDE can open with either tool)
   if the tool is not "browse tool" then choose browse tool
   local tState, tStack
   -- (one start in some twenty leaves the Tools palette at the top of the
   -- screen, over the toolbar the check clicks)
   if there is a stack "revTools" and there is a stack "revMenubar" then
      if the top of stack "revTools" < the bottom of stack "revMenubar" then
         set the top of stack "revTools" to the bottom of stack "revMenubar"
      end if
   end if
   put "TEXT" && field "typed" & return into tState
   put "FIELD" && globalLoc(the loc of field "typed") & return after tState
   repeat for each item tStack in kStacks
      if there is a stack tStack then
         if the visible of stack tStack and the mode of stack tStack is not 0 then
            put "SHOWS" && the rect of stack tStack && the windowId of stack tStack \
                  && tStack & return after tState
         end if
      end if
   end repeat
   put "END" & return after tState
   put tState into url ("file:" & $OXT_PK_STATE)
   send "pkReport" to me in 200 milliseconds
end pkReport

on closeStack
   -- (nothing to save, so no question when the IDE ends)
end closeStack
