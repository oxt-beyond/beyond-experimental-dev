script "CoreFieldTextBehindATab"
/*
Copyright (C) 2026 OXT-Beyond contributors.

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

/*
Text behind a tab, in a field that wraps its text (OXTSegment::Fit).

When there is no room for its first word, all of it goes to the next line. That was so
only when it had one style. In a text with two, no end was seen in the first part, and
the line went on over the edge of the field until the first word of the second part was
over. So a colour for a few words made the words before them disappear. LiveCode 9.6.3
does the same.
*/

constant kText = "The quick brown ox jumps|over the lazy dog and runs away from the farm; then it comes back."

on TestSetup
   -- (with -ui the engine has no fonts on Linux)
   if the platform is "Linux" then TestSkipIfNot "ui"
end TestSetup

on TestTearDown
   if there is a stack "TextBehindATab" then delete stack "TextBehindATab"
end TestTearDown

private command _Make pText
   if there is a stack "TextBehindATab" then delete stack "TextBehindATab"
   create invisible stack "TextBehindATab"
   set the defaultStack to "TextBehindATab"
   create field "Text"
   set the rect of field "Text" to 10, 10, 210, 300
   set the dontWrap of field "Text" to false
   set the fixedLineHeight of field "Text" to false
   set the textFont of field "Text" to "Arimo"
   set the textSize of field "Text" to 12
   set the text of field "Text" to replaceText(pText, "\|", tab)
end _Make

-- Which lines the text is in
private function _Lines
   return replaceText(the formattedText of field "Text", tab, "<tab>")
end _Lines

-- The first letter that is not in the field, or not all of it
private function _Outside
   local tText, tRect
   put the text of field "Text" into tText
   repeat with tChar = 1 to the number of chars of tText
      if char tChar of tText is among the chars of (space & tab & return & numToChar(11)) then next repeat
      put the formattedRect of char tChar of field "Text" into tRect
      if item 1 of tRect < the left of field "Text" or item 3 of tRect > the right of field "Text" then
         return "char" && tChar && "(" & char tChar of tText & "), which is from" && item 1 of tRect && \
               "to" && item 3 of tRect
      end if
   end repeat
   return empty
end _Outside

on TestAStyleChangesNoLine
   local tPlain, tStyle
   _Make kText
   put _Lines() into tPlain
   TestDiagnostic replaceText(tPlain, return, " / ")
   TestAssertIs "the plain text", _Outside(), empty
   TestAssert "it does not fit behind the tab", word 1 of line 2 of tPlain is "over"

   repeat for each line tStyle in "foregroundColor red" & return & "backgroundColor yellow" & return & \
         "flagged true" & return & "textStyle underline" & return & "metadata some" & return & "linkText there"
      -- (the words "dog and", and then the first one)
      _Make kText
      do "set the" && word 1 of tStyle && "of char 40 to 46 of field" && quote & "Text" & quote && "to" && \
            quote & word 2 of tStyle & quote
      TestAssertIs word 1 of tStyle, _Lines(), tPlain
      _Make kText
      do "set the" && word 1 of tStyle && "of char 26 to 29 of field" && quote & "Text" & quote && "to" && \
            quote & word 2 of tStyle & quote
      TestAssertIs word 1 of tStyle && "for the first word", _Lines(), tPlain
   end repeat

   -- (two letters of the first word, which has no end in the first part then)
   _Make kText
   set the foregroundColor of char 28 to 29 of field "Text" to "red"
   TestAssertIs "a word of two colours", _Lines(), tPlain
end TestAStyleChangesNoLine

-- A larger or a bold text takes more room, and its lines end elsewhere. It stays in the
-- field all the same
on TestAWiderStyleStaysInTheField
   _Make kText
   set the textSize of char 40 to 46 of field "Text" to 16
   TestAssertIs "a larger text", _Outside(), empty
   _Make kText
   set the textStyle of char 40 to 46 of field "Text" to "bold"
   TestAssertIs "a bold one", _Outside(), empty
end TestAWiderStyleStaysInTheField

-- The line that the tab is in was counted as if what had gone to the next one were still
-- in it, and as wide as that. So was the field's formattedWidth. Centred text went out of
-- the field to the left for the most part, and with the alignment "right" all of it did.
on TestAlignedText
   local tAlign
   repeat for each item tAlign in "left,center,right,justify"
      _Make "The quick|brownfoxjumps over the lazy dog" & return & "Second line"
      set the width of field "Text" to 140
      set the tabStops of field "Text" to 60
      set the textAlign of field "Text" to tAlign
      TestAssert tAlign & ": it does not fit behind the tab", word 1 of line 2 of _Lines() is "brownfoxjumps"
      TestAssertIs tAlign, _Outside(), empty
      TestAssert tAlign & ": the text is as wide as the field at most", \
            the formattedWidth of field "Text" <= the width of field "Text" + 8
   end repeat
end TestAlignedText

-- A line separator further on was taken for the end of the line, also in a plain text
on TestALineSeparator
   local tText, tColour
   put replaceText(kText, "farm; ", "farm;" & numToChar(11)) into tText
   repeat for each item tColour in "no,a"
      _Make tText
      if tColour is "a" then set the foregroundColor of char 40 to 46 of field "Text" to "red"
      TestAssertIs tColour && "colour", _Outside(), empty
      TestAssertIs tColour && "colour: behind the separator", word 1 of the last line of _Lines(), "then"
   end repeat
   -- (right behind the tab it ends the line that the tab is in, also when the tab ends
   -- outside of the field)
   repeat for each item tColour in "no,a"
      _Make "one two|" & numToChar(11) & "three four"
      set the tabStops of field "Text" to 300
      if tColour is "a" then set the foregroundColor of word 4 of field "Text" to "red"
      TestAssertIs tColour && "colour: a separator behind the tab", the number of lines of _Lines(), 2
   end repeat
end TestALineSeparator

-- What fits stays where it is, and what is not text does too
on TestWhatStaysBehindTheTab
   local tTop
   _Make "one|two three four five six seven eight nine ten"
   set the foregroundColor of word 4 to 5 of field "Text" to "red"
   TestAssert "the first word fits", "<tab>two" is in line 1 of _Lines()

   create image "Wide"
   set the rect of image "Wide" to 0, 0, 150, 20
   set the visible of image "Wide" to false
   _SetTabAndImage 100, empty
   put item 2 of the formattedRect of char 1 of field "Text" into tTop
   TestAssert "an image that is too wide stays in the line", \
         abs(item 2 of the formattedRect of char 5 of field "Text" - tTop) < 15
   _SetTabAndImage 100, " and more of it"
   TestAssert "an image with text behind it, too", \
         abs(item 2 of the formattedRect of char 5 of field "Text" - tTop) < 15
   _SetTabAndImage 300, " and more of it"
   TestAssert "an image that would begin outside of the field does not", \
         item 2 of the formattedRect of char 5 of field "Text" - tTop >= 15
end TestWhatStaysBehindTheTab

-- "one", a tab, and an image in the place of the next character
private command _SetTabAndImage pTabStop, pMore
   set the text of field "Text" to "one" & tab & "x" & pMore
   set the tabStops of field "Text" to pTabStop
   set the imageSource of char 5 of field "Text" to the id of image "Wide"
end _SetTabAndImage

-- Texts and colours by chance, the same in every run
on TestAnyText
   local tText, tPlain, tNarrower, tStart, tLength, tDone, tCompared, tLeft
   set the randomSeed to 20270101
   _Make empty
   put 0 into tCompared
   repeat with tCase = 1 to 60
      put _AnyWords(random(6) - 1) into tText
      put tab after tText
      put the length of tText into tStart
      put _AnyWords(random(12)) after tText
      put the length of tText - tStart into tLength

      -- The lines of the plain text. Two parts of a text can be a little wider than both
      -- together. So they count only if the text has the same ones in a field that is a
      -- little narrower, and in one that is a little wider
      set the text of field "Text" to tText
      set the rightMargin of field "Text" to 10
      put _Lines() into tNarrower
      set the rightMargin of field "Text" to 6
      put _Lines() into tPlain
      set the rightMargin of field "Text" to 8

      put empty into tDone
      repeat random(3) times
         put random(tLength) into tLeft
         set the foregroundColor of char tStart + tLeft to tStart + tLeft + random(12) of field "Text" to "red"
         put tStart + tLeft & space after tDone
      end repeat
      if _Outside() is not empty then
         TestAssertIs "text" && tCase && "(" & _Shown(tText) & ", red from" && tDone & ")", _Outside(), empty
      end if
      if tPlain is tNarrower then
         add 1 to tCompared
         if _Lines() is not tPlain then
            TestAssertIs "text" && tCase && "(red from" && tDone & ")", _Shown(_Lines()), _Shown(tPlain)
         end if
      end if
   end repeat
   TestAssert "all texts are in the field, and" && tCompared && "of 60 have the lines of a plain text", tCompared > 30
end TestAnyText

private function _AnyWords pNumber
   local tWords
   repeat pNumber times
      put any item of "a,of,the,over,lazy,quick,brown,jumps,AVATAR,Typewriter,fi,1,234" & \
            any item of " , , ,  ,. ,-" after tWords
   end repeat
   return tWords
end _AnyWords

private function _Shown pText
   return replaceText(replaceText(pText, tab, "<tab>"), return, " / ")
end _Shown
