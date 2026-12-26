script "CoreInterfaceScrollbarHover"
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

-- Where the system draws the part of a scrollbar that is under the mouse in
-- another way, it is the part where the mouse is now. It was the one where
-- the mouse had been before: a mouse that came to an arrow with one move lit
-- nothing, or the part where it had left the scrollbar.

constant kStack = "Scrollbar hover"

on TestSetup
   TestSkipIfNot "ui"
   create stack kStack
   set the defaultStack to kStack
   set the rect of stack kStack to 60,60,360,260
   create scrollbar "across"
   set the rect of scrollbar "across" to 20,20,240,38
   set the startValue of scrollbar "across" to 0
   set the endValue of scrollbar "across" to 100
   set the thumbSize of scrollbar "across" to 20
   set the thumbPos of scrollbar "across" to 40
end TestSetup

on TestTeardown
   if there is a stack kStack then delete stack kStack
end TestTeardown

-- What the scrollbar looks like with the mouse at this place of the stack
private function _With pPlace
   local tImage
   set the screenMouseLoc to globalLoc(pPlace)
   wait 100 milliseconds with messages
   import snapshot from scrollbar "across"
   put the imageData of the last image into tImage
   delete the last image
   return "x" & tImage
end _With

on TestThePartUnderTheMouse
   local tAway, tArrow, tArrowStill, tOther, tOtherStill
   set the caseSensitive to true
   set the defaultStack to kStack
   put _With("150,150") into tAway
   if the mouseLoc is not "150,150" then
      TestSkip "the part of a scrollbar under the mouse", "a script can't move the mouse here"
      exit TestThePartUnderTheMouse
   end if

   -- To the arrow at its end with one move, and a little further on it
   put _With("230,29") into tArrow
   put _With("231,29") into tArrowStill
   if tArrowStill is tAway then
      TestSkip "the part of a scrollbar under the mouse", "it is not drawn in another way here"
      exit TestThePartUnderTheMouse
   end if
   TestAssert "the arrow under the mouse is lit at once", tArrow is tArrowStill

   -- To the other arrow
   put _With("28,29") into tOther
   put _With("29,29") into tOtherStill
   TestAssert "the other arrow under the mouse is lit at once", tOther is tOtherStill
   TestAssert "the two arrows are lit each on its own", tOther is not tArrow

   TestAssert "nothing is lit once the mouse is elsewhere", _With("150,150") is tAway
end TestThePartUnderTheMouse
