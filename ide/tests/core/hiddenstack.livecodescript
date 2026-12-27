script "CoreHiddenStack"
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

-- OXT-Beyond: a stack that a script has hidden stays hidden when the IDE
-- gets the keyboard back. The menu bar's script then brings the topStack to
-- the front with "show", and a hidden stack is the topStack too when it is
-- the only one open: it came back each time the menu bar was clicked, or
-- the user returned to the IDE from another program.

constant kStack = "OXT Test Hidden Stack"
local sToolsShow

on TestSetup
   put the visible of stack "revTools" into sToolsShow
   create stack kStack
   wait 100 milliseconds with messages
end TestSetup

on TestTeardown
   if there is a stack kStack then delete stack kStack
   set the visible of stack "revTools" to sToolsShow
end TestTeardown

-- The menu bar gets the keyboard: its script answers a moment later
private command __MenuBarGetsKeyboard
   dispatch "resumeStack" to card 1 of stack "revMenubar"
   wait 200 milliseconds with messages
end __MenuBarGetsKeyboard

on TestStackHiddenByScript
   hide stack kStack
   TestAssert "a hidden stack is the topStack", the short name of the topStack is kStack
   __MenuBarGetsKeyboard
   TestAssert "it is hidden when the menu bar has got the keyboard", not the visible of stack kStack
   __MenuBarGetsKeyboard
   TestAssert "and when it has got it again", not the visible of stack kStack
   show stack kStack
   __MenuBarGetsKeyboard
   TestAssert "a stack that shows goes on showing", the visible of stack kStack
end TestStackHiddenByScript

-- With Preferences > Compatibility > hiding the IDE's windows with a click
-- on the desktop, the same handler hides and shows them
on TestToolsHiddenByTheIDE
   show stack "revTools"
   hide stack kStack
   dispatch "mbIDEWindows" to stack "revMenubar" with "hide"
   TestAssert "the Tools palette is hidden", not the visible of stack "revTools"
   dispatch "mbIDEWindows" to stack "revMenubar" with "show"
   TestAssert "and shown again", the visible of stack "revTools"
   TestAssert "the stack that a script has hidden is not", not the visible of stack kStack
end TestToolsHiddenByTheIDE
