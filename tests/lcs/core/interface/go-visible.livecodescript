script "CoreInterfaceGoVisible"
/*
Copyright (C) 2027 OpenXTalk contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

-- "go visible" and "go invisible" to a stack that is open: whether its window is on the
-- screen is as its visible says

on TestTeardown
   if there is a stack "Seen" then delete stack "Seen"
end TestTeardown

-- Whether the red stack is on the screen at 200,200
private function _IsSeen
   local tPixels
   wait 300 milliseconds with messages
   import snapshot from rect "200,200,210,210"
   put the imageData of the last image into tPixels
   delete the last image
   return byteToNum(byte 2 of tPixels) > 200 and byteToNum(byte 3 of tPixels) < 50
end _IsSeen

on TestGoVisibleShowsIt
   TestSkipIfNot "ui"
   TestSkipIfNot "desktop"
   create stack "Seen"
   set the defaultStack to "Seen"
   set the rect of stack "Seen" to 100, 100, 500, 400
   set the backgroundColor of stack "Seen" to "255,0,0"
   if not _IsSeen() then
      TestSkip "where its window is", "a snapshot of its place does not show it"
      exit TestGoVisibleShowsIt
   end if
   go visible stack "Seen"
   TestAssertIs "one that is seen stays there", _IsSeen(), true
   go invisible stack "Seen"
   TestAssertIs "go invisible hides it", _IsSeen(), false
   TestAssertIs "and its visible", the visible of stack "Seen", false
   go visible stack "Seen"
   TestAssertIs "go visible shows it again", _IsSeen(), true
   TestAssertIs "and its visible", the visible of stack "Seen", true
end TestGoVisibleShowsIt
