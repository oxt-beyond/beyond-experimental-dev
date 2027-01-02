script "CoreInterfaceVerySmallControls"
/*
Copyright (C) 2027 OXT-Beyond contributors.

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

-- Controls that are hardly larger than their borders, or smaller than these. What is left
-- inside of them can have no room for a single line of a grip, or less than nothing.

constant kStack = "VerySmallControls"

-- What each is made of: its type, and then properties with their values
constant kButtons = "button;style rectangle/button;style roundrect/button;style shadow/button;style standard/button;style oval/button;style checkbox/button;style radioButton/button;style menu;menuMode option/button;style menu;menuMode comboBox/button;style menu;menuMode cascade/button;style menu;menuMode tabbed;text one/button;style rectangle;default true/button;style rectangle;labelWidth 1000/button;style rectangle;hilite true;showFocusBorder true"
constant kOthers = "field;style rectangle/field;style shadow/field;style scrolling;hScrollbar true/field;style scrolling;scrollbarWidth 100/field;threeDHilite true;listBehavior true;hilitedLine 1/scrollbar;style scrollbar/scrollbar;style scale;showValue true/scrollbar;style progress/graphic;style rectangle;filled true/graphic;style roundrect;filled true;roundRadius 40/graphic;style oval;filled true/image;/group;hScrollbar true;vScrollbar true/group;showName true;label one"

on TestSetup
   create invisible stack kStack
   set the rect of stack kStack to 50,50,350,250
end TestSetup

on TestTeardown
   set the lookAndFeel to "Appearance Manager"
   if there is a stack kStack then delete stack kStack
end TestTeardown

-- Makes the control "small" of a kind, with a border that looks 3D
private command _Make pKind
   local tProperty
   set the defaultStack to kStack
   set the itemDelimiter to ";"
   do "create" && item 1 of pKind && quote & "small" & quote
   if item 1 of pKind is "field" then
      set the text of field "small" to "one" & return & "two"
   end if
   set the threeD of control "small" to true
   set the showBorder of control "small" to true
   repeat for each item tProperty in (item 2 to -1 of pKind)
      do "set the" && word 1 of tProperty && "of control" && quote & "small" & quote && \
            "to" && quote & word 2 to -1 of tProperty & quote
   end repeat
end _Make

private function _Picture pWidth, pHeight
   local tPicture
   set the rect of control "small" of stack kStack to 30,30,30 + pWidth,30 + pHeight
   export snapshot from rect "0,0,100,100" of card 1 of stack kStack to tPicture as PNG
   return tPicture
end _Picture

-- Each kind in each look and in many sizes. (A scrollbar of 9 pixels in the Macintosh look
-- ended the engine)
on TestEveryKindIsDrawn
   local tLook, tKinds, tKind, tWidth, tHeight, tWrong, tCount
   put kButtons & "/" & kOthers into tKinds
   replace "/" with return in tKinds
   put 0 into tCount
   repeat for each item tLook in "Motif,Windows 95,Macintosh,Appearance Manager"
      set the lookAndFeel to tLook
      repeat for each line tKind in tKinds
         _Make tKind
         repeat for each item tWidth in "0,1,2,3,4,5,6,7,8,9,10,12,16,30,60"
            repeat for each item tHeight in "0,1,2,3,4,5,6,7,8,9,10,12,16,30,60"
               add 1 to tCount
               if _Picture(tWidth, tHeight) is empty then
                  put tLook, tKind, tWidth, tHeight & return after tWrong
               end if
            end repeat
         end repeat
         delete control "small" of stack kStack
      end repeat
   end repeat
   TestDiagnostic tCount && "controls"
   TestAssertIs "every one is drawn", tWrong, empty
end TestEveryKindIsDrawn

-- A button has its border beside its label. With a labelWidth that is larger than the button
-- there is less than nothing for it, and what is seen of it is one edge at the right
on TestTheBorderBesideAWideLabel
   local tLooks, tLook, tPixels, tEdge, tBeside
   put "Motif,Windows 95,Macintosh" into tLooks
   -- (macOS draws the whole button in its own look, and nothing of one with a label this wide:
   -- so it is in every release)
   if the platform is not "MacOS" then put ",Appearance Manager" after tLooks
   repeat for each item tLook in tLooks
      set the lookAndFeel to tLook
      _Make "button;style rectangle;labelWidth 1000;showName false"
      set the rect of button "small" of stack kStack to 30,30,90,60
      import snapshot from rect "0,0,100,100" of card 1 of stack kStack
      put the imageData of the last image of card 1 of stack kStack into tPixels
      delete the last image of card 1 of stack kStack
      put byte (45 * 100 + 89) * 4 + 1 to (45 * 100 + 89) * 4 + 4 of tPixels into tEdge
      put byte (45 * 100 + 92) * 4 + 1 to (45 * 100 + 92) * 4 + 4 of tPixels into tBeside
      TestAssert tLook & ": the edge at the right", tEdge is not tBeside
      delete button "small" of stack kStack
   end repeat
end TestTheBorderBesideAWideLabel
