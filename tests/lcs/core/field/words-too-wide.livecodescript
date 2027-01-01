script "CoreFieldWordsTooWide"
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
A word that is wider than a field that wraps its text.

Such a line goes on over the edge of the field: over the right one if the text is
aligned left, over the left one if it is aligned right, over both if it is centred. A
field moved the lines of such a paragraph twice as far as it had to (LiveCode 9.6.3
does so too): right-aligned text left the right edge as soon as a word was too long,
and with a longer one nothing of it was to be seen.

A line can end in such a word behind a zero width space (U+200B) or an Ethiopic
wordspace (U+1361), the marks for that in scripts that are written without spaces.
*/

constant kLetters = "abcdefghijklmnopqrstuvwxyz"
constant kZeroWidthSpace = 0x200B
constant kEthiopicWordspace = 0x1361
constant kRightToLeft = 0x202E
constant kBeh = 0x0628
constant kZeroWidthJoiner = 0x200D

on TestSetup
   -- (with -ui the engine has no fonts on Linux)
   if the platform is "Linux" then TestSkipIfNot "ui"
end TestSetup

private command _Make pAlign, pText
   open this stack
   if there is a field "Text" then delete field "Text"
   create field "Text"
   set the rect of field "Text" to 100, 10, 300, 310
   set the margins of field "Text" to 8
   set the dontWrap of field "Text" to false
   set the textSize of field "Text" to 24
   set the textAlign of field "Text" to pAlign
   set the text of field "Text" to pText
end _Make

-- Where the text of the field may begin and end
private function _Edges
   return 100 + the borderWidth of field "Text" + 8 & comma & 300 - the borderWidth of field "Text" - 8
end _Edges

private command _IsAbout pWhat, pValue, pExpected
   TestAssert pWhat && "(" & pValue & ", expected about" && pExpected & ")", abs(pValue - pExpected) <= 2
end _IsAbout

-- The line with a short word, to know where such a line begins and ends. The space
-- at the end of a line that goes on in the next one counts, as everywhere in a field
private function _ShortLine pAlign, pAtSpace
   _Make pAlign, "fox"
   if pAtSpace then put space after field "Text"
   return the formattedRect of word 1 of field "Text"
end _ShortLine

on TestRightAligned
   local tShort, tRect
   put _ShortLine("right") into tShort
   _Make "right", kLetters
   put the formattedRect of line 1 of field "Text" into tRect
   TestAssert "the word is wider than the field", item 3 of tRect - item 1 of tRect > 200
   _IsAbout "a word that is too wide ends at the right edge", item 3 of tRect, item 3 of tShort
   -- (nothing of it was to be seen)
   _Make "right", kLetters & kLetters & kLetters
   _IsAbout "a much longer one does too", item 3 of the formattedRect of line 1 of field "Text", item 3 of tShort
end TestRightAligned

on TestCentred
   local tShort, tRect
   put _ShortLine("center") into tShort
   _Make "center", kLetters & kLetters
   put the formattedRect of line 1 of field "Text" into tRect
   _IsAbout "a word that is too wide goes as far over both edges", \
         (item 1 of tRect + item 3 of tRect) / 2, (item 1 of tShort + item 3 of tShort) / 2
end TestCentred

on TestLeftAligned
   local tShort
   put _ShortLine("left") into tShort
   _Make "left", kLetters & kLetters
   _IsAbout "a word that is too wide begins at the left edge", \
         item 1 of the formattedRect of line 1 of field "Text", item 1 of tShort
end TestLeftAligned

-- The other lines of the paragraph went with the one that is too wide
on TestTheOtherLines
   local tShort, tAtSpace, tAlign
   repeat for each item tAlign in "right,center"
      put _ShortLine(tAlign, true) into tAtSpace
      put _ShortLine(tAlign) into tShort
      _Make tAlign, "fox" && kLetters & kLetters && "fox"
      TestAssertIs "three lines, aligned" && tAlign, the number of lines of the formattedText of field "Text", 3
      _IsAbout "the last line, aligned" && tAlign, item 1 of the formattedRect of word 3 of field "Text", item 1 of tShort
      _IsAbout "the first line, aligned" && tAlign, item 1 of the formattedRect of word 1 of field "Text", item 1 of tAtSpace
   end repeat
end TestTheOtherLines

private command _Indent pWhat
   if pWhat is "in a list" then
      set the listStyle of line 1 of field "Text" to "disc"
   else
      set the firstIndent of line 1 of field "Text" to 30
   end if
end _Indent

on TestIndents
   local tWhat, tShort, tAtSpace
   repeat for each item tWhat in "with an indent,in a list"
      _Make "right", "fox"
      _Indent tWhat
      put the formattedRect of word 1 of field "Text" into tShort
      _Make "right", "fox" & space
      _Indent tWhat
      put the formattedRect of word 1 of field "Text" into tAtSpace
      _Make "right", kLetters & kLetters && "fox"
      _Indent tWhat
      _IsAbout tWhat & ": the word that is too wide", item 3 of the formattedRect of word 1 of field "Text", item 3 of tAtSpace
      _IsAbout tWhat & ": the next line", item 3 of the formattedRect of word 2 of field "Text", item 3 of tShort
   end repeat
end TestIndents

-- What is measured is what is drawn: the dark pixels of the field's picture
on TestDrawnWhereItIsMeasured
   local tData, tAlpha, tPixels, tWidth, tHeight, tX, tY, tLast, tOffset
   _Make "right", kLetters & kLetters & kLetters
   set the showBorder of field "Text" to false
   set the opaque of field "Text" to false
   set the foregroundColor of field "Text" to "black"
   export snapshot from field "Text" to tData as PNG
   create image "Picture"
   set the text of image "Picture" to tData
   put the formattedWidth of image "Picture" into tWidth
   put the formattedHeight of image "Picture" into tHeight
   set the width of image "Picture" to tWidth
   set the height of image "Picture" to tHeight
   put the imageData of image "Picture" into tPixels
   put the alphaData of image "Picture" into tAlpha
   delete image "Picture"
   put -1 into tLast
   repeat with tY = 0 to tHeight - 1
      repeat with tX = tWidth - 1 down to tLast + 1
         put tY * tWidth + tX + 1 into tOffset
         if byteToNum(byte tOffset of tAlpha) > 100 and byteToNum(byte tOffset * 4 - 1 of tPixels) < 128 then
            put tX into tLast
            exit repeat
         end if
      end repeat
   end repeat
   TestAssert "the text is drawn up to its right edge (" & tLast && "of" && tWidth & ")", tLast > tWidth * 0.9
end TestDrawnWhereItIsMeasured

private function _Marked pText, pMark
   local tMarked, tChar
   repeat for each char tChar in pText
      put tChar & numToCodepoint(pMark) after tMarked
   end repeat
   return tMarked
end _Marked

on TestMarksWhereALineCanEnd
   local tText, tLines, tMark, tLine, tEdges
   repeat for each item tMark in kZeroWidthSpace & comma & kEthiopicWordspace
      put _Marked(kLetters & kLetters, tMark) into tText
      _Make "left", tText
      put the formattedText of field "Text" into tLines
      TestAssert "with" && tMark & ": it is in more lines than one", the number of lines of tLines > 1
      TestAssertIs "with" && tMark & ": the text is as it was", the text of field "Text", tText
      put _Edges() into tEdges
      TestAssert "with" && tMark & ": no line is too wide", the formattedWidth of field "Text" <= 200
      repeat for each line tLine in tLines
         TestAssertIs "with" && tMark & ": a line ends behind a mark", codepointToNum(codepoint -1 of tLine), tMark + 0
      end repeat
   end repeat
end TestMarksWhereALineCanEnd

-- What has no mark, and what fits, is as it always was
on TestWithoutMarks
   _Make "left", kLetters & kLetters
   TestAssertIs "a word without a mark stays in one line", the number of lines of the formattedText of field "Text", 1
   _Make "left", "ab" & numToCodepoint(kZeroWidthSpace) & "cd"
   TestAssertIs "a word that fits stays in one line", the number of lines of the formattedText of field "Text", 1
   -- The line ends at the space, not in the word that would fit in part: the field
   -- is as wide as that word, whatever the font
   local tWord
   put "abcdef" & numToCodepoint(kZeroWidthSpace) & "ghijklm" into tWord
   _Make "left", tWord
   set the width of field "Text" to the formattedWidth of field "Text" + 4
   TestAssertIs "the word fits in a line", the number of lines of the formattedText of field "Text", 1
   set the text of field "Text" to "fox" && tWord
   TestAssertIs "two lines", the number of lines of the formattedText of field "Text", 2
   TestAssertIs "the line ends at the space", word 1 to -1 of line 1 of the formattedText of field "Text", "fox"
end TestWithoutMarks

-- The marks are in another block than the beginning of the word
on TestMarksInStyledText
   local tText
   put kLetters & numToCodepoint(kZeroWidthSpace) into tText
   delete char 9 to 26 of tText
   put tText & tText & tText & tText into tText
   _Make "left", tText
   set the textStyle of char 2 to 4 of field "Text" to "underline"
   set the textStyle of char 8 to 9 of field "Text" to "underline"
   TestAssert "a styled word goes on in the next line", the number of lines of the formattedText of field "Text" > 1
   TestAssert "none of its lines is too wide", the formattedWidth of field "Text" <= 200
end TestMarksInStyledText

-- Early Ethiopic, from right to left, with a mark behind each letter: the first
-- letter is at the right edge, and the next line is below it
on TestRightToLeft
   local tText, tShort, tLines, tFirst
   put _ShortLine("right") into tShort
   repeat with tNumber = 0 to 39
      put numToCodepoint(0x1200 + tNumber * 8) & numToCodepoint(kZeroWidthSpace) after tText
   end repeat
   _Make "right", numToCodepoint(kRightToLeft) & tText
   put the formattedText of field "Text" into tLines
   TestAssert "it is in more lines than one", the number of lines of tLines > 1
   _IsAbout "the first letter is at the right edge", item 3 of the formattedRect of codepoint 2 of field "Text", item 3 of tShort
   put the number of codepoints of line 1 of tLines + 1 into tFirst
   _IsAbout "so is the first one of the next line", \
         item 3 of the formattedRect of codepoint tFirst of field "Text", item 3 of tShort
end TestRightToLeft

-- A style of its own for one char makes a block of it: a line is broken from block to
-- block, and a zero width space that is one is no wider than what is left of the line,
-- even when nothing is
on TestMarkWithAStyleOfItsOwn
   local tText
   put "abcdefghij" & numToCodepoint(kZeroWidthSpace) into tText
   put tText & tText into tText
   _Make "left", tText
   set the width of field "Text" to the formattedWidth of field "Text"
   TestAssertIs "the word is in two lines", the number of lines of the formattedText of field "Text", 2
   set the textStyle of char -1 of field "Text" to "underline"
   TestAssertIs "so it is when its last mark is underlined", the number of lines of the formattedText of field "Text", 2
   TestAssert "no line is too wide", the formattedWidth of field "Text" <= the width of field "Text"
end TestMarkWithAStyleOfItsOwn

-- A line that begins with a space, in front of a word that is too wide
on TestSpaceBeforeTheWord
   local tText, tLines
   put space & "abcdefghij" & numToCodepoint(kZeroWidthSpace) & kLetters & numToCodepoint(kZeroWidthSpace) into tText
   _Make "left", tText
   set the textStyle of char -4 to -2 of field "Text" to "underline"
   put the formattedText of field "Text" into tLines
   TestAssertIs "the line ends behind the mark", line 1 of tLines, codepoint 1 to 12 of tText
   -- (without marks too, the spaces are a line of their own if the block ends in the word)
   set the textStyle of field "Text" to "plain"
   set the text of field "Text" to tText
   set the textStyle of char 4 to 6 of field "Text" to "underline"
   put the formattedText of field "Text" into tLines
   TestAssertIs "the spaces end a line if their block has no other end", line 1 of tLines, space
   TestAssertIs "and the next one ends behind the mark", line 2 of tLines, codepoint 2 to 12 of tText
end TestSpaceBeforeTheWord

-- An Arabic letter that the next one joins is narrower than one that ends a word, and a
-- zero width space between them does not part them. So what stands up to such a mark can
-- be too wide for a line in which the whole word fits
on TestMarkInAJoinedLetter
   local tText, tPart, tWidth, tPartWidth
   put "abcdef" & numToCodepoint(kZeroWidthSpace) & numToCodepoint(kBeh) & numToCodepoint(kZeroWidthSpace) into tPart
   put tPart & numToCodepoint(kZeroWidthJoiner) into tText
   _Make "left", tPart
   set the dontWrap of field "Text" to true
   put the formattedWidth of field "Text" into tPartWidth
   set the text of field "Text" to tText
   put the formattedWidth of field "Text" into tWidth
   if tPartWidth <= tWidth + 1 then
      TestSkip "a word that is narrower than its first part", "no font here joins the letter"
      exit TestMarkInAJoinedLetter
   end if
   set the dontWrap of field "Text" to false
   set the width of field "Text" to tWidth + 1
   TestAssertIs "the word fits in a line", the number of lines of the formattedText of field "Text", 1
end TestMarkInAJoinedLetter

-- A line goes on up to the last mark that fits, also when what stands up to one before it
-- is wider than that, and the word ends soon behind it
on TestLastMarkThatFits
   local tText, tPart, tFits, tWidth, tPartWidth, tLines
   put "abcdef" & numToCodepoint(kZeroWidthSpace) & numToCodepoint(kBeh) & numToCodepoint(kZeroWidthSpace) into tPart
   put tPart & numToCodepoint(kZeroWidthJoiner) & numToCodepoint(kZeroWidthSpace) into tFits
   put tFits & "gh" into tText
   _Make "left", tPart
   set the dontWrap of field "Text" to true
   put the formattedWidth of field "Text" into tPartWidth
   set the text of field "Text" to tFits
   put the formattedWidth of field "Text" into tWidth
   if tPartWidth <= tWidth + 1 then
      TestSkip "a part of a word that is narrower than its first part", "no font here joins the letter"
      exit TestLastMarkThatFits
   end if
   set the dontWrap of field "Text" to false
   set the width of field "Text" to tWidth + 1
   set the text of field "Text" to tText
   put the formattedText of field "Text" into tLines
   TestAssertIs "the line ends behind the last mark that fits", the number of codepoints of line 1 of tLines, the number of codepoints of tFits
   TestAssertIs "and the rest of the word is in the next one", line 2 of tLines, "gh"
end TestLastMarkThatFits

-- The milliseconds that the field takes for a paragraph of pLength characters, the
-- quickest of three
private function _LayoutTime pWord, pLength
   local tText, tStart, tTime
   repeat until the length of tText >= pLength
      put pWord after tText
   end repeat
   put 1000000 into tTime
   repeat 3 times
      _Make "left", empty
      lock screen
      put the long milliseconds into tStart
      set the text of field "Text" to tText
      get the formattedHeight of field "Text"
      put min(tTime, the long milliseconds - tStart) into tTime
      unlock screen
   end repeat
   return tTime
end _LayoutTime

-- All that was left of the paragraph was looked through for each line that began with a
-- word that is too wide, and was measured if it had marks and no spaces. A long paragraph
-- took many times as long as one whose words fit
on TestLongParagraphs
   local tFits, tWide, tMarked
   put _LayoutTime("fox ", 64000) into tFits
   put _LayoutTime(kLetters & kLetters & space, 64000) into tWide
   put _LayoutTime("abcdefgh" & numToCodepoint(kEthiopicWordspace), 64000) into tMarked
   TestDiagnostic "words that fit:" && tFits && "ms, too wide:" && tWide && "ms, with marks:" && tMarked && "ms"
   TestAssert "words that are too wide take no longer than words that fit", tWide < tFits
   TestAssert "words with marks and no spaces do not take many times as long", tMarked < tFits * 6
end TestLongParagraphs
