script "MessageWatcherIDEStacks"
/*
Copyright (C) 2026 OXT-Beyond contributors.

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

-- OXT-Beyond: the IDE knows its own stacks from the user's while the Message
-- Watcher is open and active. The watcher leaves out the IDE's messages, so
-- it asks for each one whether the stack is the IDE's. That question lost
-- the IDE its own answer when it asked the same (the engine's part is in
-- tests/lcs/core/debugging/watched-messages): it took each of its windows
-- for the user's, and the Script Editor listed its breakpoints.

constant kUsers = "message watcher test"

local sSuppressIDE

on TestSetup
   put the suppressIDE of stack "revPreferences" into sSuppressIDE
   set the suppressIDE of stack "revPreferences" to true
   create invisible stack kUsers
   revIDEOpenPalette "message watcher"
   wait 100 milliseconds with messages
end TestSetup

on TestTeardown
   if "revMessageWatcher" is among the lines of the openStacks then close stack "revMessageWatcher"
   set the messageMessages to false
   delete stack kUsers
   set the suppressIDE of stack "revPreferences" to sSuppressIDE
end TestTeardown

on TestTheIDEKnowsItsStacksWhileMessagesAreWatched
   local tWatched, tName, tFull, tStack, tUsers
   -- (asked first, and told after: the test's own handlers are watched too)
   put the messageMessages and the hilite of button "Active" of card 1 of stack "revMessageWatcher" into tWatched
   put revIDEStackNameIsIDEStack("revTools") into tName
   put revStackNameIsIDEStack("revMenubar") into tFull
   put revIDEStackIsIDEStack(the long id of stack "revTools") into tStack
   put revIDEStackNameIsIDEStack(kUsers) into tUsers

   TestAssert "the messages are watched", tWatched
   TestAssert "a stack of the IDE's, by its name", tName
   TestAssert "and as the libraries ask", tFull
   TestAssert "and by its long id", tStack
   TestAssert "a stack of the user's is not the IDE's", not tUsers
end TestTheIDEKnowsItsStacksWhileMessagesAreWatched
