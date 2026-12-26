script "CoreInterfaceIgnoreMouseEvents"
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

-- The ignoreMouseEvents of a stack, also of an open one that has no window,
-- as no stack has in an engine that was started with -ui: the engine ended
-- there on Windows.

on TestTeardown
   local tName
   repeat for each item tName in "IgnoreMouseEvents,IgnoreMouseEventsModal"
      if there is a stack tName then
         delete stack tName
      end if
   end repeat
end TestTeardown

on TestIgnoreMouseEvents
   create stack "IgnoreMouseEvents"
   TestAssertIs "false at first", the ignoreMouseEvents of stack "IgnoreMouseEvents", false
   set the ignoreMouseEvents of stack "IgnoreMouseEvents" to true
   TestAssertIs "of an open stack", the ignoreMouseEvents of stack "IgnoreMouseEvents", true
   set the ignoreMouseEvents of stack "IgnoreMouseEvents" to false
   TestAssertIs "and back", the ignoreMouseEvents of stack "IgnoreMouseEvents", false

   close stack "IgnoreMouseEvents"
   set the ignoreMouseEvents of stack "IgnoreMouseEvents" to true
   TestAssertIs "of a closed stack", the ignoreMouseEvents of stack "IgnoreMouseEvents", true
   open stack "IgnoreMouseEvents"
   TestAssertIs "and when it opens", the ignoreMouseEvents of stack "IgnoreMouseEvents", true
end TestIgnoreMouseEvents
