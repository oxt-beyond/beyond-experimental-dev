script "CoreFieldFillWithoutBorder"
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

/*
What fills an opaque field, with its border and without it: LiveCode
Community's rule, which the stacks made with it are drawn by.

  - A field with a backgroundColor of its own is filled with it, with or
    without a border.
  - One with none is filled with the theme's field colour (white in the
    light appearance) while its border shows, whatever it is on.
  - Without its border it is filled with the colour of the first group,
    card or stack above it that has one. Disabled, with its border, it is
    with a group's or a card's, but not with a stack's.
  - In the look "Motif", the one that Android and iOS have, it is so with
    its border too.

So a new field on a coloured card takes the card's colour when its
showBorder is turned off, which looks like a lost colour (neville,
openxtalk.org p=27935). The Dictionary says so (showBorder,
backgroundColor), and these tests pass in LiveCode 9.6.3 too. What fills a
field when nothing above it has a colour is the theme's to say, and an
engine run with no display may have no theme: the IDE tour checks it on
the screen, light and dark (tools/ci/ui-tour.livecodescript, the step
field-fill).
*/

constant kOwnerColour = "170,210,170"
constant kOwnColour = "255,220,0"

private command _MakeStack
   create stack "FieldFill"
   set the defaultStack to "FieldFill"
   set the rect of stack "FieldFill" to 0, 0, 300, 200
end _MakeStack

private command _MakeField pGroup
   if pGroup is empty then create field "Fill"
   else create field "Fill" in group pGroup
   set the rect of field "Fill" to 20, 20, 120, 80
   set the opaque of field "Fill" to true
end _MakeField

-- The colour the field is filled with ("r,g,b"): a point of its snapshot
-- near its middle (it has no words)
private function _Fill
   local tData, tAt
   import snapshot from field "Fill"
   put the imageData of the last image into tData
   put ((the height of the last image div 2) * the width of the last image + the width of the last image div 2) * 4 into tAt
   delete the last image
   return byteToNum(byte tAt + 2 of tData) & comma & byteToNum(byte tAt + 3 of tData) & comma & \
         byteToNum(byte tAt + 4 of tData)
end _Fill

private command _AssertColour pDescription, pGot, pWant
   if pGot is not pWant then TestDiagnostic pDescription & ": expected" && pWant & ", got" && pGot
   TestAssert pDescription, pGot is pWant
end _AssertColour

-- With its border the field has the field colour, as on a stack with no
-- colours (pFieldColour), but in the look Motif; without it kOwnerColour
private command _CheckInherited pWhat, pFieldColour
   put ", in the look" && the lookAndFeel after pWhat
   if the lookAndFeel is "Motif" then put kOwnerColour into pFieldColour
   set the showBorder of field "Fill" to true
   _AssertColour "with a border," && pWhat, _Fill(), pFieldColour
   set the showBorder of field "Fill" to false
   _AssertColour "without a border," && pWhat, _Fill(), kOwnerColour
   TestAssert "and it is still opaque," && pWhat, the opaque of field "Fill"
   TestAssert "with no colour of its own," && pWhat, the backgroundColor of field "Fill" is empty
   set the showBorder of field "Fill" to true
   _AssertColour "with its border back," && pWhat, _Fill(), pFieldColour
end _CheckInherited

private command _CheckOwners
   local tFieldColour
   _MakeStack
   _MakeField
   put _Fill() into tFieldColour
   TestAssert "a field's colour is not the one the owners are given", tFieldColour is not kOwnerColour

   set the backgroundColor of stack "FieldFill" to kOwnerColour
   _CheckInherited "on a stack with a colour", tFieldColour
   set the backgroundColor of stack "FieldFill" to empty

   set the backgroundColor of this card to kOwnerColour
   _CheckInherited "on a card with a colour", tFieldColour
   delete field "Fill"

   -- the first above the field that has one: the group's, not the card's
   set the backgroundColor of this card to "10,20,30"
   create group "Owner"
   set the backgroundColor of group "Owner" to kOwnerColour
   _MakeField "Owner"
   _CheckInherited "in a group with a colour", tFieldColour
   delete stack "FieldFill"
end _CheckOwners

on TestFieldFillOnColouredOwners
   -- the Dictionary says so (showBorder)
   if the platform is among the items of "android,iphone" then
      TestAssert "the look is Motif on a phone", the lookAndFeel is "Motif"
   end if
   _CheckOwners
end TestFieldFillOnColouredOwners

on TestFieldFillInTheMotifLook
   local tLook
   put the lookAndFeel into tLook
   set the lookAndFeel to "Motif"
   _CheckOwners
   set the lookAndFeel to tLook
end TestFieldFillInTheMotifLook

on TestFieldFillOfItsOwn
   local tBorder
   _MakeStack
   set the backgroundColor of this card to kOwnerColour
   _MakeField
   set the backgroundColor of field "Fill" to kOwnColour
   repeat for each item tBorder in "true,false"
      set the showBorder of field "Fill" to tBorder
      _AssertColour "a field with a colour of its own, its showBorder" && tBorder, _Fill(), kOwnColour
   end repeat
   delete stack "FieldFill"
end TestFieldFillOfItsOwn

on TestFieldFillDisabled
   local tBorder, tFieldColour
   _MakeStack
   _MakeField
   set the disabled of field "Fill" to true
   put _Fill() into tFieldColour
   set the backgroundColor of this card to kOwnerColour
   repeat for each item tBorder in "true,false"
      set the showBorder of field "Fill" to tBorder
      _AssertColour "a disabled field on a card with a colour, its showBorder" && tBorder, _Fill(), kOwnerColour
   end repeat

   set the backgroundColor of this card to empty
   set the backgroundColor of stack "FieldFill" to kOwnerColour
   _CheckInherited "disabled, on a stack with a colour", tFieldColour
   delete stack "FieldFill"
end TestFieldFillDisabled
