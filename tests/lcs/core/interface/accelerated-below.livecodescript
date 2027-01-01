script "CoreInterfaceAcceleratedBelow"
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

-- acceleratedRendering of a stack that is below another one. On a phone, where one stack at
-- a time is on the screen, it kept pictures of its objects there, and what had made them was
-- made anew when it came to the front. The next change of the stack then ended the app (as
-- in 9.6.3).
-- There, too, an app draws with OpenGL or without it, and the stack below decided on that
-- for the one at the front.

constant kBelow = "AcceleratedBelow"
constant kAbove = "AcceleratedAbove"
constant kRect = "200,150,500,350"

on TestSetup
   TestSkipIfNot "ui"
   TestSkipIf "environment", "server"
end TestSetup

on TestTearDown
   local tName
   repeat for each item tName in kAbove, kBelow
      if there is a stack tName then
         delete stack tName
      end if
   end repeat
end TestTearDown

-- (As in window-of-another-stack.livecodescript)
private command _Settle
   repeat 30 times
      wait 10 milliseconds with messages
   end repeat
end _Settle

private command _Open
   local tName
   repeat for each item tName in kBelow, kAbove
      create stack tName
      set the rect of stack tName to kRect
      go stack tName
      create graphic "Shape"
      set the rect of graphic "Shape" of stack tName to 20, 20, 120, 90
      set the filled of graphic "Shape" of stack tName to true
      set the backgroundColor of graphic "Shape" of stack tName to "red"
   end repeat
   _Settle
   set the acceleratedRendering of stack kBelow to true
   _Settle
end _Open

-- The stack is at the front, and each change draws it
private command _Change pHow
   _Settle
   TestAssertIs pHow & ": the stack is open", kBelow is among the lines of the openStacks, true
   set the backgroundColor of card 1 of stack kBelow to "yellow"
   _Settle
   set the layerMode of graphic "Shape" of stack kBelow to "dynamic"
   set the topLeft of graphic "Shape" of stack kBelow to 60, 50
   _Settle
   TestAssertIs "   and its graphic moves", the topLeft of graphic "Shape" of stack kBelow, "60,50"
   set the acceleratedRendering of stack kBelow to false
   _Settle
   TestAssertIs "   and it goes on without acceleratedRendering", the acceleratedRendering of stack kBelow, false
end _Change

on TestTheStackAboveCloses
   _Open
   close stack kAbove
   _Change "the one above has closed"
end TestTheStackAboveCloses

on TestTheStackAboveIsDeleted
   _Open
   delete stack kAbove
   _Change "the one above is deleted"
end TestTheStackAboveIsDeleted

on TestGoToTheStackBelow
   _Open
   go stack kBelow
   _Change "a script goes there"
end TestGoToTheStackBelow

-- Each of them is above the other again and again
on TestBothAreAccelerated
   _Open
   set the acceleratedRendering of stack kAbove to true
   repeat 3 times
      _Settle
      go stack kBelow
      _Settle
      go stack kAbove
   end repeat
   close stack kAbove
   _Change "both had it"
end TestBothAreAccelerated

-- The stack at the front has it, and the one below gets it and loses it, which took OpenGL
-- away from the one at the front. An effect then draws from its tiles
on TestTheStackBelowLosesIt
   local tHow
   _Open
   set the acceleratedRendering of stack kAbove to true
   _Settle
   repeat for each item tHow in "without,with,deleted"
      if tHow is "deleted" then
         delete stack kBelow
      else
         set the acceleratedRendering of stack kBelow to (tHow is "with")
      end if
      _Settle
      set the defaultStack to kAbove
      lock screen for visual effect
      set the backgroundColor of card 1 of stack kAbove to "yellow"
      set the topLeft of graphic "Shape" of stack kAbove to 60, 50
      unlock screen with visual effect dissolve very fast
      _Settle
      TestAssertIs "the stack at the front goes on, with the other one" && tHow, \
            the topLeft of graphic "Shape" of stack kAbove & comma & line 1 of the openStacks, "60,50," & kAbove
      set the backgroundColor of card 1 of stack kAbove to "white"
      set the topLeft of graphic "Shape" of stack kAbove to 10, 10
      _Settle
   end repeat
end TestTheStackBelowLosesIt

-- A stack has it before it ever had a window
on TestAStackThatIsNotOpen
   create invisible stack kBelow
   close stack kBelow
   set the acceleratedRendering of stack kBelow to true
   set the visible of stack kBelow to true
   create stack kAbove
   set the rect of stack kAbove to kRect
   go stack kAbove
   _Settle
   set the acceleratedRendering of stack kAbove to true
   set the acceleratedRendering of stack kBelow to false
   _Settle
   set the acceleratedRendering of stack kBelow to true
   go stack kBelow
   set the defaultStack to kBelow
   create graphic "Shape"
   _Change "it opens"
end TestAStackThatIsNotOpen

-- What goes into the window of another stack has the other one's way to draw
on TestGoIntoTheWindowOfAnother
   _Open
   go stack kBelow in window of stack kAbove
   _Settle
   TestAssertIs "the stack took the window", kBelow is among the lines of the openStacks, true
   set the acceleratedRendering of stack kBelow to true
   _Settle
   _Change "in the window of another"
end TestGoIntoTheWindowOfAnother
