script "CoreInterfaceFocusInOldLooks"
/*
Copyright (C) 2027 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

-- How a button and a graphic show that the keys go to them, in the looks that an app can choose

local sLook

on TestSetup
   TestSkipIfNot "ui"
   put the lookAndFeel into sLook
   create stack "FocusLooks"
   set the defaultStack to "FocusLooks"
   set the rect of stack "FocusLooks" to 100,100,500,300
   set the backgroundColor of stack "FocusLooks" to "white"
   set the textFont of stack "FocusLooks" to "Helvetica"
   create field "other"
   set the rect of field "other" to 250,20,350,60
end TestSetup

on TestTeardown
   set the lookAndFeel to sLook
   if there is a stack "FocusLooks" then
      delete stack "FocusLooks"
   end if
end TestTeardown

private function PictureOf pControl
   local tPicture
   set the defaultStack to "FocusLooks"
   import snapshot from pControl
   put the imageData of the last image into tPicture
   delete the last image
   return tPicture
end PictureOf

-- The pixels that differ: their number, and the rect that they are in, from the left and the top of the control
private function Changed pBefore, pAfter, pWidth
   local tPixel, tX, tY, tNumber, tLeft, tTop, tRight, tBottom
   put 0 into tNumber
   if length(pBefore) is not length(pAfter) then
      return "another size"
   end if
   repeat with tPixel = 0 to length(pBefore) div 4 - 1
      if byte tPixel * 4 + 1 to tPixel * 4 + 4 of pBefore is byte tPixel * 4 + 1 to tPixel * 4 + 4 of pAfter then
         next repeat
      end if
      put tPixel mod pWidth into tX
      put tPixel div pWidth into tY
      add 1 to tNumber
      if tNumber is 1 then
         put tX into tLeft
         put tY into tTop
         put tX into tRight
         put tY into tBottom
      end if
      put min(tX, tLeft) into tLeft
      put max(tX, tRight) into tRight
      put min(tY, tTop) into tTop
      put max(tY, tBottom) into tBottom
   end repeat
   if tNumber is 0 then
      return "nothing"
   end if
   return tNumber && "in" && tLeft, tTop, tRight + 1, tBottom + 1
end Changed

-- What is drawn when the keys go to it
private function Focused pControl, pWidth
   local tBefore
   focus on field "other" of stack "FocusLooks"
   wait 1 millisecond with messages
   put PictureOf(pControl) into tBefore
   focus on pControl
   wait 1 millisecond with messages
   return Changed(tBefore, PictureOf(pControl), pWidth)
end Focused

-- In the look of Windows 95 dots go around the button, three pixels from its edge; around its words alone
-- where a checkbox has one line of them. On a Mac of that time nothing said it.
-- Only Linux and Windows have dots for it. On the other systems (a Mac of today, a phone, a page) it is a line in the
-- background color of the button, so nothing is seen of it on a button that is filled with that color
on TestFocusOfButtons
   local tStyle, tLines, tWhat, tRect, tHasDots
   put the platform is among the items of "Linux,Win32" into tHasDots
   set the defaultStack to "FocusLooks"
   create button "b"
   set the traversalOn of button "b" to true
   set the autoArm of button "b" to false
   repeat for each item tStyle in "rectangle,checkbox,transparent,shadow,roundrect"
      set the style of button "b" to tStyle
      set the rect of button "b" to 20,20,140,60
      repeat for each item tLines in "one,one/two"
         replace slash with return in tLines
         set the label of button "b" to tLines
         put "a button of style" && tStyle && "with" && the number of lines of tLines && "of text" into tWhat
         set the lookAndFeel to "Windows 95"
         put Focused(the long id of button "b", 120) into tRect
         if tRect is not "nothing" then
            put word 3 of tRect into tRect
         end if
         switch
            case not tHasDots and tStyle is among the items of "rectangle,shadow,roundrect"
               TestAssertIs tWhat, tRect, "nothing"
               break
            case tStyle is "checkbox" and the number of lines of tLines is 1
               TestAssert "around its words alone," && tWhat & ":" && tRect, item 1 of tRect > 10 and item 2 of tRect > 5 and \
                     item 3 of tRect < 90 and item 4 of tRect < 35
               break
            case tStyle is "shadow"
               -- (its shadow is not the button)
               TestAssertIs tWhat, tRect, "3,3,113,33"
               break
            default
               TestAssertIs tWhat, tRect, "3,3,117,37"
         end switch
         set the lookAndFeel to "Macintosh"
         TestAssertIs "on a Mac of that time," && tWhat, Focused(the long id of button "b", 120), "nothing"
      end repeat
   end repeat
end TestFocusOfButtons

on TestFocusOfGraphics
   local tRect
   set the defaultStack to "FocusLooks"
   create graphic "g"
   set the style of graphic "g" to "rectangle"
   set the rect of graphic "g" to 20,20,140,60
   set the traversalOn of graphic "g" to true
   set the showName of graphic "g" to true
   set the label of graphic "g" to "one"
   put word 3 of Focused(the long id of graphic "g", 120) into tRect
   TestAssert "around its words:" && tRect, item 1 of tRect > 30 and item 2 of tRect > 5 and item 3 of tRect < 90 and item 4 of tRect < 35
   set the label of graphic "g" to "one" & return & "two"
   TestAssertIs "around all of it when it has two lines", word 3 of Focused(the long id of graphic "g", 120), "3,3,117,37"
end TestFocusOfGraphics
