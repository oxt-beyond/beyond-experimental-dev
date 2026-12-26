script "InheritedStackColours"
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
What a stack with no colours of its own is drawn in: the colours of the
stack that owns it, LiveCode Community's rule. A substack is owned by its
main stack, and every other main stack by the first one, which in a
standalone is the program's own: an answer dialog, a main stack too, is
drawn in the program's colours.

The effective ...Color properties have always said so. On a Mac the
drawing did not: OpenXTalk Lite's dark mode code stopped at the stack for
its fill, borders, shadows and buttons' words, but not for a field's words
nor its selected lines, so in a program with white words on blue the
message of an answer dialog was white on white (MCObject::getforecolor,
December 2026).

So a stack is drawn here beside one that has the same controls and has
the colours itself, and their pictures must be the same. These tests pass
in LiveCode 9.6.3 too. The IDE tour looks at the windows on the screen,
light and dark, and at an answer dialog (tools/ci/ui-tour.livecodescript,
the step window-colours). The focusColor is not drawn here: it shows on
the control with the focus alone.
*/

-- (words that read on a light window and on a dark one, and a fill that
-- black words read on and white ones: a Mac draws others in black or white,
-- in the stack that takes only one of the two: words-on-inherited-colours)
constant kColours = "foregroundColor/200,90,60;backgroundColor/90,110,150;hiliteColor/240,120,40;borderColor/160,0,160;topColor/255,255,0;bottomColor/0,120,120;shadowColor/200,0,0"

-- An invisible stack whose controls draw each of those colours: words,
-- filled shapes, a selected line and a lit button, a plain border, a
-- raised one and a shadow. The theme's own push buttons are left out: they
-- are drawn as the window they are in is
private command _MakeStack pStack
   local tDefault
   put the defaultStack into tDefault
   create invisible stack pStack
   set the defaultStack to pStack
   set the rect of stack pStack to 0, 0, 320, 160
   create field "Words"
   set the opaque of field "Words" to false
   set the showBorder of field "Words" to false
   set the text of field "Words" to "Words"
   set the rect of field "Words" to 10, 10, 100, 40
   create field "Plain Border"
   set the threeD of field "Plain Border" to false
   set the text of field "Plain Border" to "Words"
   set the rect of field "Plain Border" to 110, 10, 200, 40
   create field "Shadow"
   set the shadow of field "Shadow" to true
   set the shadowOffset of field "Shadow" to 6
   set the rect of field "Shadow" to 210, 10, 300, 40
   create field "List"
   set the listBehavior of field "List" to true
   set the text of field "List" to "one" & return & "two" & return & "three"
   set the rect of field "List" to 10, 50, 100, 110
   set the hilitedLine of field "List" to 2
   create graphic "Shape"
   set the style of graphic "Shape" to "rectangle"
   set the filled of graphic "Shape" to true
   set the rect of graphic "Shape" to 110, 50, 150, 110
   create graphic "Raised"
   set the style of graphic "Raised" to "rectangle"
   set the filled of graphic "Raised" to true
   set the threeD of graphic "Raised" to true
   set the showBorder of graphic "Raised" to true
   set the borderWidth of graphic "Raised" to 4
   set the rect of graphic "Raised" to 160, 50, 200, 110
   create button "Words"
   set the style of button "Words" to "transparent"
   set the rect of button "Words" to 210, 50, 300, 76
   create button "Lit"
   set the style of button "Lit" to "opaque"
   set the hilite of button "Lit" to true
   set the rect of button "Lit" to 210, 84, 300, 110
   create button "Bordered"
   set the style of button "Bordered" to "rectangle"
   set the threeD of button "Bordered" to false
   set the rect of button "Bordered" to 10, 120, 100, 150
   -- no caret, and no focus border, in one picture and not in the other
   repeat with tField = 1 to the number of fields of card 1 of stack pStack
      set the traversalOn of field tField of card 1 of stack pStack to false
   end repeat
   repeat with tButton = 1 to the number of buttons of card 1 of stack pStack
      set the traversalOn of button tButton of card 1 of stack pStack to false
   end repeat
   set the defaultStack to tDefault
end _MakeStack

private command _MakeSubstack pStack, pMain
   _MakeStack pStack
   set the mainStack of stack pStack to pMain
end _MakeSubstack

private function _Picture pStack
   local tPicture
   export snapshot from rect (0, 0, 320, 160) of card 1 of stack pStack to tPicture as PNG
   return tPicture
end _Picture

-- pColours, "property/colour" each, on the stack pStack; with none, no colours
private command _SetColours pStack, pColours
   local tItem, tProperty
   set the itemDelimiter to ";"
   repeat for each item tItem in kColours
      put char 1 to offset("/", tItem) - 1 of tItem into tProperty
      do "set the" && tProperty && "of stack pStack to empty"
   end repeat
   repeat for each item tItem in pColours
      put char 1 to offset("/", tItem) - 1 of tItem into tProperty
      do "set the" && tProperty && "of stack pStack to char offset(" & quote & "/" & quote & ", tItem) + 1 to -1 of tItem"
   end repeat
end _SetColours

-- Each colour alone, then all of them, on the stack pOwner: the stack
-- pStack, with none, is drawn as the stack pLike, which has them itself.
-- (A pOwner that is pLike is a main stack with pStack as its substack)
private command _CheckEachColour pWhat, pOwner, pStack, pLike
   local tPlain, tItem, tLike, tProperty
   _SetColours pOwner, empty
   _SetColours pLike, empty
   put _Picture(pLike) into tPlain
   TestAssert pWhat & ", with no colours at all", _Picture(pStack) is tPlain
   set the itemDelimiter to ";"
   repeat for each item tItem in kColours & ";all"
      if tItem is "all" then
         put kColours into tItem
         put "with all of them" into tProperty
      else
         put "with a" && char 1 to offset("/", tItem) - 1 of tItem into tProperty
      end if
      _SetColours pOwner, tItem
      _SetColours pLike, tItem
      put _Picture(pLike) into tLike
      -- or the comparison would say nothing
      TestAssert "a stack" && tProperty && "is drawn in it", tLike is not tPlain
      TestAssert pWhat & "," && tProperty, _Picture(pStack) is tLike
   end repeat
   _SetColours pOwner, empty
   _SetColours pLike, empty
end _CheckEachColour

on TestSubstackIsDrawnInItsMainStacksColours
   _MakeStack "ColoursMain"
   _MakeSubstack "ColoursSub", "ColoursMain"
   _CheckEachColour "a substack is drawn as its main stack", "ColoursMain", "ColoursSub", "ColoursMain"
   delete stack "ColoursMain"
end TestSubstackIsDrawnInItsMainStacksColours

on TestMainStackIsDrawnInTheFirstStacksColours
   local tFirst
   put line 1 of the mainStacks into tFirst
   _MakeStack "ColoursLike"
   _MakeStack "ColoursOther"
   _MakeSubstack "ColoursOtherSub", "ColoursOther"
   _CheckEachColour "a further main stack is drawn in the first one's colours", tFirst, "ColoursOther", "ColoursLike"
   _CheckEachColour "and so is its substack", tFirst, "ColoursOtherSub", "ColoursLike"
   delete stack "ColoursLike"
   delete stack "ColoursOther"
end TestMainStackIsDrawnInTheFirstStacksColours

on TestStackKeepsAColourOfItsOwn
   local tOwn
   put "backgroundColor/250,240,200" into tOwn
   _MakeStack "ColoursMain"
   _MakeSubstack "ColoursSub", "ColoursMain"
   _MakeStack "ColoursLike"
   _SetColours "ColoursMain", kColours
   _SetColours "ColoursSub", tOwn
   -- (the last of a colour set twice is the one it has)
   _SetColours "ColoursLike", kColours & ";" & tOwn
   TestAssert "a substack with a backgroundColor keeps it, and has its main stack's other colours", \
         _Picture("ColoursSub") is _Picture("ColoursLike")
   TestAssert "the main stack keeps its own", _Picture("ColoursMain") is not _Picture("ColoursLike")
   delete stack "ColoursMain"
   delete stack "ColoursLike"
end TestStackKeepsAColourOfItsOwn

on TestSubstackIsDrawnInItsMainStacksPattern
   local tPlain, tData, tDefault
   _MakeStack "ColoursMain"
   _MakeSubstack "ColoursSub", "ColoursMain"
   -- a selected line's words are drawn in the colour behind the field,
   -- and a pattern is none
   set the hilitedLine of field "List" of card 1 of stack "ColoursMain" to empty
   set the hilitedLine of field "List" of card 1 of stack "ColoursSub" to empty
   put _Picture("ColoursMain") into tPlain

   put the defaultStack into tDefault
   set the defaultStack to "ColoursMain"
   create invisible image "Stripes"
   set the rect of image "Stripes" to 0, 0, 8, 8
   repeat 32
      put numToByte(255) & numToByte(200) & numToByte(120) & numToByte(40) after tData
   end repeat
   repeat 32
      put numToByte(255) & numToByte(90) & numToByte(160) & numToByte(230) after tData
   end repeat
   set the imageData of image "Stripes" to tData
   set the backgroundPattern of stack "ColoursMain" to the id of image "Stripes"
   set the defaultStack to tDefault

   TestAssert "the main stack is drawn in its pattern", _Picture("ColoursMain") is not tPlain
   TestAssert "and so is its substack", _Picture("ColoursSub") is _Picture("ColoursMain")
   delete stack "ColoursMain"
end TestSubstackIsDrawnInItsMainStacksPattern
