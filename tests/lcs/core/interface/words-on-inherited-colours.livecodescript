script "WordsOnInheritedColours"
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
The words of a stack with no colours of its own, which is drawn in those of
the stack that owns it (inherited-stack-colours). A main stack that sets
only one of the two, the fill or the words, leaves the other to the
appearance: black words on a dark program's fill, or white words on the
white of a window. LiveCode Community drew them so, and so do Windows and
Linux.

A Mac did not take the fill until December 2026, so those words could be
read there. They still can: where the two were not chosen together and the
words could not be read, they are black or white (MCObject::
getreadablewords). These tests say on each platform which words are drawn
how, and that a stack whose colours are all its own is drawn as it was. The
faces that a Mac draws itself, such as a push button's, need its theme,
which these tests run without: the IDE tour looks at those
(tools/ci/ui-tour.livecodescript, the step window-colours).
*/

constant kDark = "14,17,32"
constant kLight = "240,240,220"

-- An invisible stack with words of each kind that is not drawn by a theme
private command _MakeStack pStack
   local tDefault
   put the defaultStack into tDefault
   create invisible stack pStack
   set the defaultStack to pStack
   set the rect of stack pStack to 0, 0, 320, 80
   create field "Label"
   set the opaque of field "Label" to false
   set the rect of field "Label" to 10, 10, 100, 40
   create field "Filled"
   set the rect of field "Filled" to 110, 10, 200, 40
   repeat with tField = 1 to 2
      set the showBorder of field tField to false
      set the traversalOn of field tField to false
      set the text of field tField to "Words"
   end repeat
   create button "Clear"
   set the style of button "Clear" to "transparent"
   set the rect of button "Clear" to 210, 10, 300, 40
   create button "Filled"
   set the style of button "Filled" to "opaque"
   set the rect of button "Filled" to 10, 46, 100, 72
   create button "Check"
   set the style of button "Check" to "checkbox"
   set the rect of button "Check" to 110, 46, 200, 72
   repeat with tButton = 1 to 3
      set the traversalOn of button tButton to false
   end repeat
   set the defaultStack to tDefault
end _MakeStack

private command _MakeStacks
   _MakeStack "WordsMain"
   _MakeStack "WordsSub"
   set the mainStack of stack "WordsSub" to "WordsMain"
end _MakeStacks

private function _Picture pStack
   local tPicture
   export snapshot from rect (0, 0, 320, 80) of card 1 of stack pStack to tPicture as PNG
   return tPicture
end _Picture

private command _ColourWords pStack, pColour
   repeat with tControl = 1 to the number of controls of card 1 of stack pStack
      if word 1 of the name of control tControl of card 1 of stack pStack is not among the words of "field button" then next repeat
      set the foregroundColor of control tControl of card 1 of stack pStack to pColour
   end repeat
end _ColourWords

-- Whether the words of pStack, which have no colour of their own, are drawn
-- as they are with the colour pColour
private function _DrawnIn pStack, pColour
   local tDrawn, tLike
   put _Picture(pStack) into tDrawn
   _ColourWords pStack, pColour
   put _Picture(pStack) into tLike
   _ColourWords pStack, empty
   return tDrawn is tLike
end _DrawnIn

private function _OnAMac
   return the platform is "MacOS"
end _OnAMac

-- The appearance's words, which read on its window, as a stack with no
-- colours is drawn. (These tests run with no windows, where the
-- systemAppearance of a dark Mac is light, and its words are white)
private function _ThemeWords
   local tWhite
   _MakeStack "WordsPlain"
   put _DrawnIn("WordsPlain", "255,255,255") into tWhite
   delete stack "WordsPlain"
   if tWhite then return "255,255,255"
   return "0,0,0"
end _ThemeWords

on TestWordsOnTheFillOfTheMainStack
   local tWords
   _MakeStacks
   set the backgroundColor of stack "WordsMain" to kDark
   put _ThemeWords() into tWords
   if _OnAMac() then put "255,255,255" into tWords
   TestAssert "with a dark main stack, a substack's words are drawn in" && tWords, _DrawnIn("WordsSub", tWords)
   -- (with no theme it is "black", by name)
   if tWords is "0,0,0" then put return & "black" after tWords
   TestAssert "and their effective foregroundColor is that", \
         the effective foregroundColor of field "Label" of card 1 of stack "WordsSub" is among the lines of tWords
   TestAssert "the main stack's own words are as the appearance has them", _DrawnIn("WordsMain", _ThemeWords())
   set the backgroundColor of stack "WordsMain" to kLight
   TestAssert "with a light main stack, a substack's words are drawn in black", _DrawnIn("WordsSub", "0,0,0")
   delete stack "WordsMain"
end TestWordsOnTheFillOfTheMainStack

on TestWordsOfTheMainStackOnTheWindow
   local tMains, tWords
   _MakeStacks
   -- words that cannot be read on the appearance's window
   put "255,255,255" into tMains
   if _ThemeWords() is "255,255,255" then put "40,40,40" into tMains
   set the foregroundColor of stack "WordsMain" to tMains
   put tMains into tWords
   if _OnAMac() then put _ThemeWords() into tWords
   TestAssert "with words of" && tMains && "alone in the main stack, a substack's are drawn in" && tWords, \
         _DrawnIn("WordsSub", tWords)
   TestAssert "their effective foregroundColor is the main stack's", \
         the effective foregroundColor of field "Label" of card 1 of stack "WordsSub" is tMains
   delete stack "WordsMain"
end TestWordsOfTheMainStackOnTheWindow

on TestWordsOfTheMainStackOnTheSubstacksFill
   local tWords
   _MakeStacks
   set the foregroundColor of stack "WordsMain" to "0,0,0"
   set the backgroundColor of stack "WordsSub" to kDark
   put "0,0,0" into tWords
   if _OnAMac() then put "255,255,255" into tWords
   TestAssert "with black words in the main stack, those of a dark substack are drawn in" && tWords, \
         _DrawnIn("WordsSub", tWords)
   delete stack "WordsMain"
end TestWordsOfTheMainStackOnTheSubstacksFill

on TestWordsOfTheSubstackOnTheMainStacksFill
   local tWords
   _MakeStacks
   set the backgroundColor of stack "WordsMain" to kDark
   set the foregroundColor of stack "WordsSub" to "0,0,0"
   put "0,0,0" into tWords
   if _OnAMac() then put "255,255,255" into tWords
   TestAssert "with a dark main stack, the words of a substack with black ones are drawn in" && tWords, \
         _DrawnIn("WordsSub", tWords)
   delete stack "WordsMain"
end TestWordsOfTheSubstackOnTheMainStacksFill

on TestWordsAndFillOfTheStackItself
   -- a main stack, and a substack that takes neither
   _MakeStacks
   set the foregroundColor of stack "WordsMain" to "200,200,200"
   set the backgroundColor of stack "WordsMain" to "210,210,210"
   set the foregroundColor of stack "WordsSub" to "40,40,40"
   set the backgroundColor of stack "WordsSub" to "50,50,50"
   TestAssert "a main stack's words are drawn in its colour, however hard to read", _DrawnIn("WordsMain", "200,200,200")
   TestAssert "and so are those of a substack with both colours", _DrawnIn("WordsSub", "40,40,40")
   delete stack "WordsMain"
end TestWordsAndFillOfTheStackItself

on TestWordsAndFillOfOneStack
   -- (a contrast of 1.3)
   _MakeStacks
   set the foregroundColor of stack "WordsMain" to "200,200,200"
   set the backgroundColor of stack "WordsMain" to "230,230,230"
   TestAssert "a substack's words are drawn in the main stack's when its fill is too, however pale", \
         _DrawnIn("WordsSub", "200,200,200")
   delete stack "WordsMain"
end TestWordsAndFillOfOneStack

on TestWordsOnAnotherControl
   local tDefault
   _MakeStacks
   put the defaultStack into tDefault
   set the defaultStack to "WordsSub"
   create graphic "Paper"
   set the style of graphic "Paper" to "rectangle"
   set the filled of graphic "Paper" to true
   set the backgroundColor of graphic "Paper" to kLight
   set the rect of graphic "Paper" to 0, 0, 320, 80
   set the layer of graphic "Paper" to 1
   delete field "Filled"
   delete button "Filled"
   set the defaultStack to tDefault
   set the backgroundColor of stack "WordsMain" to kDark
   TestAssert "words on a graphic are drawn as the appearance has them", _DrawnIn("WordsSub", _ThemeWords())
   delete stack "WordsMain"
end TestWordsOnAnotherControl

on TestWordsOnALinesOwnFill
   local tWords, tDrawn, tLike
   _MakeStacks
   set the foregroundColor of stack "WordsMain" to "255,255,255"
   set the backgroundColor of stack "WordsMain" to kDark
   set the text of field "Label" of card 1 of stack "WordsSub" to "One" & return & "Two"
   set the backgroundColor of line 1 of field "Label" of card 1 of stack "WordsSub" to kLight
   put "255,255,255" into tWords
   if _OnAMac() then put "0,0,0" into tWords
   put _Picture("WordsSub") into tDrawn
   set the foregroundColor of line 1 of field "Label" of card 1 of stack "WordsSub" to tWords
   set the foregroundColor of line 2 of field "Label" of card 1 of stack "WordsSub" to "255,255,255"
   put _Picture("WordsSub") into tLike
   TestAssert "a line with a light fill of its own has words in" && tWords & ", and the next the main stack's", tDrawn is tLike
   delete stack "WordsMain"
end TestWordsOnALinesOwnFill

on TestWordsOfADisabledControl
   local tStack, tButton
   _MakeStacks
   repeat for each item tStack in "WordsMain,WordsSub"
      -- (some looks draw a disabled button's words in two colours; the
      -- tour looks at a Mac's)
      repeat for each item tButton in "Clear,Filled,Check"
         delete button tButton of card 1 of stack tStack
      end repeat
      set the disabled of field "Label" of card 1 of stack tStack to true
      set the disabled of field "Filled" of card 1 of stack tStack to true
   end repeat
   set the backgroundColor of stack "WordsMain" to kDark
   TestAssert "on a dark main stack's colour, a substack's disabled words are drawn as the main stack's", \
         _Picture("WordsSub") is _Picture("WordsMain")

   -- the grey that a Mac gives disabled words on its screen (without one, as
   -- in these tests, every platform's is 128,128,128)
   set the backgroundColor of stack "WordsMain" to "136,136,136"
   if _OnAMac() then
      TestAssert "on a grey one, half way from it to black", _DrawnIn("WordsSub", "68,68,68")
   else
      TestAssert "and so they are on a grey one", _Picture("WordsSub") is _Picture("WordsMain")
   end if
   TestAssert "where the main stack's own stay grey", \
         _DrawnIn("WordsMain", "128,128,128") or _DrawnIn("WordsMain", "136,136,136")
   delete stack "WordsMain"
end TestWordsOfADisabledControl

on TestWordsOfASelectedLine
   local tList, tWords, tSelected, tDrawn, tLike
   _MakeStacks
   set the foregroundColor of stack "WordsMain" to "255,255,255"
   set the backgroundColor of stack "WordsMain" to kDark
   -- a list in the appearance's field colour, where a Mac draws the words
   -- in black if that is light
   put the long id of field "Filled" of card 1 of stack "WordsSub" into tList
   set the showBorder of tList to true
   set the listBehavior of tList to true
   set the text of tList to "One" & return & "Two"
   put "255,255,255" into tWords
   if _OnAMac() then put _ThemeWords() into tWords

   -- a Mac draws a selected line's words as the others, and every other
   -- system in the colour behind the list
   set the hiliteColor of tList to kLight
   set the hilitedLine of tList to 1
   put _Picture("WordsSub") into tDrawn
   set the foregroundColor of tList to tWords
   put _Picture("WordsSub") into tLike
   set the foregroundColor of tList to empty
   TestAssert "a list's words are drawn in" && tWords & ", those of a line selected in a light colour too", tDrawn is tLike

   set the hiliteColor of tList to "0,0,128"
   put kDark into tSelected
   if _OnAMac() then put "255,255,255" into tSelected
   put _Picture("WordsSub") into tDrawn
   set the foregroundColor of line 1 of tList to tSelected
   set the foregroundColor of line 2 of tList to tWords
   put _Picture("WordsSub") into tLike
   TestAssert "and of one selected in a dark colour in" && tSelected, tDrawn is tLike
   delete stack "WordsMain"
end TestWordsOfASelectedLine
