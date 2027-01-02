script "CoreFieldLayoutAfterEdits"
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
After an edit a field lays out again only what the edit has changed, and draws only
those lines again (engine/src/fieldtext-layout.cpp, fieldtext-painting.cpp). Whatever
was done to it, every line and every letter must be where they are in a field that got the
same text at once, and the screen must show what it shows when all of the window is
drawn again.

TestEditsLaidOut and the four like TestEditsDrawn do many different things to a field, by chance
but the same in every run, and look at it after each. The other tests are the faults
that this has found. All of them are in LiveCode 9.6.3 too.
*/

constant kText = "The quick brown fox jumps over the lazy dog and runs away from the farm; then it comes back.|Second is short||Fourth after an empty one, with enough words to wrap twice at this width, certainly more than once."

local sDone

-- (How many pixels of a picture of the screen are beside each other)
local sScreenWidth

on TestSetup
   -- (with -ui the engine has no fonts on Linux)
   if the platform is "Linux" then TestSkipIfNot "ui"
   set the typingRate to 0
end TestSetup

private command _MakeField
   if there is a stack "LayoutAfterEdits" then delete stack "LayoutAfterEdits"
   create invisible stack "LayoutAfterEdits"
   set the defaultStack to "LayoutAfterEdits"
   set the rect of this stack to 100, 100, 520, 440
   create field "Text"
   set the rect of field "Text" to 10, 10, 210, 210
   set the dontWrap of field "Text" to false
   set the fixedLineHeight of field "Text" to false
   set the textFont of field "Text" to "Arimo"
   set the textSize of field "Text" to 12
   set the text of field "Text" to replaceText(kText, "\|", return)
   put empty into sDone
end _MakeField

-- The same, where it can be seen
private command _ShowField
   _MakeField
   set the backgroundColor of this card to "white"
   set the blinkRate to 60000
   show stack "LayoutAfterEdits"
   wait 50 milliseconds with messages
   -- (A phone takes one of the messages that wait for the engine each time it has drawn the
   -- screen, however long that takes: the one that gives the stack the keyboard, with which
   -- the field shows its caret, could come between two pictures)
   if the platform is among the items of "android,iphone" then
      repeat 30 times
         wait 0 milliseconds with messages
      end repeat
   end if
   -- (A stack that has the keyboard gives it to the field, which shows its caret then)
   focus on nothing
end _ShowField

-- Where all lines and letters are, and how large the text is
private function _Places pField
   local tRects, tText
   set the hScroll of pField to 0
   set the vScroll of pField to 0
   put the text of pField into tText
   put the formattedWidth of pField & comma & the formattedHeight of pField into tRects
   repeat with tLine = 1 to the number of lines of tText
      put comma & the formattedRect of line tLine of pField after tRects
   end repeat
   repeat with tChar = 1 to the number of chars of tText
      put comma & the formattedRect of char tChar of pField after tRects
   end repeat
   return tRects
end _Places

-- Whether two fields have everything in the same places: a pixel is what the sums
-- of fractions of a pixel can differ by
private function _SamePlaces pOne, pOther
   if the number of items of pOne is not the number of items of pOther then return false
   if pOne is pOther then return true
   split pOne by comma
   split pOther by comma
   repeat with tItem = 1 to the number of elements of pOne
      if pOne[tItem] is empty and pOther[tItem] is empty then next repeat
      if not (abs(pOne[tItem] - pOther[tItem]) <= 1) then return false
   end repeat
   return true
end _SamePlaces

-- Whether the field is as a copy of it is, which is laid out from nothing
private function _IsAsFresh
   local tPlaces, tFresh, tCopy
   put _Places(the long id of field "Text") into tPlaces
   clone field "Text"
   put it into tCopy
   set the name of tCopy to "Copy"
   set the topLeft of tCopy to the topLeft of field "Text"
   put _Places(tCopy) into tFresh
   delete tCopy
   return _SamePlaces(tPlaces, tFresh)
end _IsAsFresh

-- What a field looks like when it is drawn for itself
private function _Picture pField
   local tImage, tPicture
   import snapshot from pField
   put it into tImage
   put the imageData of tImage into tPicture
   delete tImage
   return tPicture
end _Picture

-- Whether the field looks as a copy of it does
private function _LooksAsFresh
   local tPicture, tCopied, tCopy
   put _Picture(the long id of field "Text") into tPicture
   clone field "Text"
   put it into tCopy
   set the topLeft of tCopy to the topLeft of field "Text"
   put _Picture(tCopy) into tCopied
   delete tCopy
   if tPicture is tCopied then return true
   TestDiagnostic _Difference(tPicture, tCopied, the width of field "Text")
   return false
end _LooksAsFresh

-- Where two pictures differ, for one who reads what a test found
private function _Difference pOne, pOther, pWidth
   local tPixel, tNumber, tLeft, tTop, tRight, tBottom
   if the number of bytes in pOne is not the number of bytes in pOther then
      return "one picture has" && the number of bytes in pOne && "bytes, the other" && the number of bytes in pOther
   end if
   put 0 into tNumber
   repeat with tPixel = 0 to the number of bytes in pOne div 4 - 1
      if byte tPixel * 4 + 1 to tPixel * 4 + 4 of pOne is byte tPixel * 4 + 1 to tPixel * 4 + 4 of pOther then
         next repeat
      end if
      if tNumber is 0 then
         put tPixel mod pWidth into tLeft
         put tLeft into tRight
         put tPixel div pWidth into tTop
      end if
      put min(tLeft, tPixel mod pWidth) into tLeft
      put max(tRight, tPixel mod pWidth) into tRight
      put tPixel div pWidth into tBottom
      add 1 to tNumber
   end repeat
   return tNumber && "pixels differ, from" && tLeft & comma & tTop && "to" && tRight & comma & tBottom
end _Difference

-- What the screen shows of the window, around the field
private function _Screen
   local tImage, tPicture
   -- (Windows puts the windows together for the screen a frame later)
   if the platform is "Win32" then
      wait 50 milliseconds with messages
   else
      wait 0 milliseconds with messages
   end if
   import snapshot from rect (globalLoc("0,0"), globalLoc("250,230"))
   put it into tImage
   put the imageData of tImage into tPicture
   put the formattedWidth of tImage into sScreenWidth
   delete tImage
   return tPicture
end _Screen

-- Whether the window shows what it shows when all of it is drawn again
private function _IsDrawn
   local tShown, tAnew
   put _Screen() into tShown
   lock screen
   set the backgroundColor of this card to "255,255,254"
   set the backgroundColor of this card to "white"
   unlock screen
   put _Screen() into tAnew
   if tAnew is tShown then return true
   TestDiagnostic "on the screen" && _Difference(tShown, tAnew, sScreenWidth)
   return false
end _IsDrawn

private command _Do pStatements
   do pStatements
   put pStatements & return after sDone
end _Do

private function _Quoted pText
   return quote & pText & quote
end _Quoted

private function _AnyOf pList
   return _Quoted(any item of pList)
end _AnyOf

private function _AnyLists pLists
   local tList
   set the itemDelimiter to "/"
   put any item of pLists into tList
   return _Quoted(tList)
end _AnyLists

-- What can be put into a text: words, white space, and letters of other alphabets
private function _AnyText
   switch random(10)
      case 1
         return "space"
      case 2
         return "return"
      case 3
         return "tab"
      case 4
         return "numToChar(11)"
      case 5
         return _Quoted("a few words more ")
      case 6
         return _Quoted("Supercalifragilisticexpialidocious")
      case 7
         return "numToCodepoint(0x5D0) & numToCodepoint(0x5D1) && numToCodepoint(0x5D2)"
      case 8
         return "numToCodepoint(0x4F60) & numToCodepoint(0x597D) & numToCodepoint(0x3002)"
      case 9
         return _Quoted("x")
      case 10
         return _Quoted("one") && "& return &" && _Quoted("two") && "& tab &" && _Quoted("three") && "& return"
   end switch
end _AnyText

-- One edit, as a script has it
private function _AnyEdit
   local tLength, tFrom, tTo, tField, tChars, tChar, tLine, tOther
   put "field" && _Quoted("Text") into tField
   put the number of chars of field "Text" into tLength
   put random(max(1, tLength)) into tFrom
   put min(tLength, tFrom + random(12) - 1) into tTo
   if random(6) is 1 then put min(tLength, tFrom + random(60)) into tTo
   put "char" && tFrom && "to" && tTo && "of" && tField into tChars
   put "char" && random(max(1, tLength)) && "of" && tField into tChar
   put "line" && random(max(1, the number of lines of field "Text")) && "of" && tField into tLine
   put "line" && random(max(1, the number of lines of field "Text")) && "of" && tField into tOther

   switch random(52)
      case 1
         return "put" && _AnyText() && "after" && tChar
      case 2
         return "put" && _AnyText() && "before" && tChar
      case 3
         return "put" && _AnyText() && "into" && tChars
      case 4
         if tLength < 40 then return empty
         return "delete" && tChars
      case 5
         return "set the textStyle of" && tChars && "to" && _AnyOf("bold,italic,plain,underline,box")
      case 6
         return "set the textSize of" && tChars && "to" && _AnyOf("8,12,18,30,")
      case 7
         return "set the textShift of" && tChars && "to" && _AnyOf("-6,0,4,9")
      case 8
         return "set the textFont of" && tChars && "to" && _AnyOf("Tinos,Cousine,Arimo,")
      case 9
         return "select after" && tChar & return & "type" && _AnyOf("a,b c,w, ")
      case 10
         return "select after" && tChar & return & "type numToChar(13)"
      case 11
         return "select after" && tChar & return & "type numToChar(8)"
      case 12
         return "select" && tChars & return & "type" && _Quoted("z")
      case 13
         return "set the" && any item of "firstIndent,leftIndent,rightIndent,spaceAbove,spaceBelow,padding,borderWidth" && \
               "of" && tLine && "to" && _AnyOf("0,3,17,40,")
      case 14
         return "set the textAlign of" && tLine && "to" && _AnyOf("left,center,right,justify,")
      case 15
         return "set the listStyle of" && tLine && "to" && _AnyOf("disc,decimal,circle,square,")
      case 16
         return "set the tabStops of" && tLine && "to" && _AnyLists("30,90/17,40,60//250")
      case 17
         return "set the width of" && tField && "to" && 120 + random(120)
      case 18
         return "set the dontWrap of" && tField && "to" && (random(3) is 1)
      case 19
         return "set the hidden of" && tLine && "to" && (random(3) is 1)
      case 20
         return "set the" && any item of "leftMargin,rightMargin,topMargin,bottomMargin,borderWidth" && \
               "of" && tField && "to" && _AnyOf("0,2,8,14")
      case 21
         return "set the fixedLineHeight of" && tField && "to" && (random(2) is 1)
      case 22
         return "set the textHeight of" && tField && "to" && _AnyOf("14,17,25,")
      case 23
         return "replace" && _AnyOf("a,e,the, ") && "with" && _AnyOf("u,ee,,XX") && "in" && tField && "preserving styles"
      case 24
         return "set the linkText of" && tChars && "to" && _AnyOf("a link,")
      case 25
         return "set the textSize of" && tField && "to" && _AnyOf("9,12,16")
      case 26
         return "put" && _AnyText() && "into" && tLine
      case 27
         return "set the dontWrap of" && tLine && "to" && (random(2) is 1)
      case 28
         return "set the tabWidths of" && tLine && "to" && _AnyLists("30,90/17,40,60//50")
      case 29
         return "set the" && any item of "foregroundColor,backgroundColor" && "of" && tChars && "to" && _AnyOf("red,yellow,")
      case 30
         return "set the" && any item of "backgroundColor,borderColor" && "of" && tLine && "to" && _AnyOf("yellow,green,")
      case 31
         return "set the" && any item of "hGrid,vGrid" && "of" && tLine && "to" && (random(2) is 1)
      case 32
         return "set the" && any item of "hGrid,vGrid" && "of" && tField && "to" && (random(2) is 1)
      case 33
         return "set the htmlText of" && tLine && "to" && _Quoted("<p><b>Bold</b> and <i>italic</i></p><p>two</p>")
      case 34
         return "set the styledText of" && tLine && "to the styledText of" && tOther
      case 35
         return "sort lines of" && tField && any item of "ascending,descending"
      case 36
         return "undo"
      case 37
         return "select after" && tChar & return & "set the textStyle of the selectedChunk to" && _AnyOf("bold,italic") & return & \
               "type" && any item of ("numToChar(8),numToCodepoint(255),numToChar(13)," & _Quoted("q"))
      case 38
         return "select" && tLine & return & "type numToChar(8)"
      case 39
         return "delete" && any item of (tLine & comma & tOther & comma & "line 1 to 2 of" && tField)
      case 40
         return "set the listBehavior of" && tField && "to" && (random(3) is 1)
      case 41
         return "set the hilitedLines of" && tField && "to" && _AnyLists("2/1,3/2,3,4//5")
      case 42
         return "set the" && any item of "vScrollbar,hScrollbar" && "of" && tField && "to" && (random(2) is 1)
      case 43
         return "set the" && any item of "vScroll,hScroll" && "of" && tField && "to" && random(80) - 1
      case 44
         return "set the" && any item of "firstIndent,shadowOffset" && "of" && tField && "to" && \
               _AnyOf("0,5,12,30")
      case 45
         return "set the" && any item of "showBorder,showFocusBorder,threeD,opaque,shadow,wideMargins,autoTab,lockText" && \
               "of" && tField && "to" && (random(2) is 1)
      case 46
         return "set the textStyle of" && tLine && "to" && _AnyOf("bold,threeDBox,box,plain,")
      case 47
         return "set the textAlign of" && tField && "to" && _AnyOf("left,center,right,justify")
      case 48
         return "set the" && any item of "listIndent,listDepth" && "of" && tLine && "to" && _AnyOf("1,3,7,")
      case 49
         return "set the flagged of" && tChars && "to" && (random(3) is not 1)
      case 50
         return "replace" && any item of "return with space,space with return,space with tab" && "in" && tField
      case 51
         return "select after" && tChar & return & "type numToChar(9)"
      case 52
         return "set the height of" && tField && "to" && 60 + random(140)
   end switch
end _AnyEdit

-- What was done to a field, on one line
private function _Done
   return replaceText(sDone, return, "; ")
end _Done

on TestEditsLaidOut
   local tEdit, tEdits, tGood
   repeat with tSeed = 1 to 16
      _MakeField
      set the randomSeed to tSeed * 7919
      put true into tGood
      repeat 24 times
         put _AnyEdit() into tEdit
         if tEdit is empty then next repeat
         _Do tEdit
         add 1 to tEdits
         put _IsAsFresh() into tGood
         if not tGood then
            TestDiagnostic "not where they are in a new field, after:" && _Done()
            exit repeat
         end if
      end repeat
      TestAssert "after every edit all is where a new field has it, field" && tSeed, tGood
   end repeat
   TestDiagnostic tEdits && "edits"
end TestEditsLaidOut

-- (In several tests, as an emulated phone takes long over so many pictures of its screen)
on TestEditsDrawn
   _TestEditsDrawn 1, 6
end TestEditsDrawn

on TestOtherEditsDrawn
   _TestEditsDrawn 7, 12
end TestOtherEditsDrawn

on TestMoreEditsDrawn
   _TestEditsDrawn 13, 18
end TestMoreEditsDrawn

on TestStillMoreEditsDrawn
   _TestEditsDrawn 19, 24
end TestStillMoreEditsDrawn

private command _TestEditsDrawn pFrom, pTo
   local tEdit, tEdits, tGood, tFrom, tTo
   TestSkipIfNot "ui"
   repeat with tSeed = pFrom to pTo
      _ShowField
      set the randomSeed to tSeed * 7919
      put true into tGood
      repeat 24 times
         put _AnyEdit() into tEdit
         if tEdit is empty then next repeat
         _Do tEdit
         if random(4) is 1 then
            put min(random(200), the number of chars of field "Text") into tFrom
            put min(tFrom + random(80), the number of chars of field "Text") into tTo
            _Do "select char" && tFrom && "to" && tTo && "of field" && _Quoted("Text")
         end if
         add 1 to tEdits
         put _IsDrawn() into tGood
         if not tGood then
            TestDiagnostic "not what is there when all is drawn again, after:" && _Done()
            exit repeat
         end if
      end repeat
      TestAssert "after every edit the screen shows what it should, field" && tSeed, tGood
   end repeat
   TestDiagnostic tEdits && "edits"
end _TestEditsDrawn

-- The vertical lines of a grid are those of the field only below its text. A field that
-- is full has none of them, and an edit drew them on it all the same: above its first
-- line, and across a line that has tabs of its own.
on TestGridBesideAnEdit
   TestSkipIfNot "ui"
   _ShowField
   set the height of field "Text" to 60
   set the vGrid of field "Text" to true
   set the tabStops of field "Text" to 50
   set the tabStops of line 1 of field "Text" to "70,150"
   put "more " before line 1 of field "Text"
   TestAssert "a field that is full", _IsDrawn()

   set the text of field "Text" to "one" & return & "two"
   put "more " before line 1 of field "Text"
   TestAssert "a field that is not", _IsDrawn()
end TestGridBesideAnEdit

-- A style that is chosen where nothing is selected is one for what is typed next. When
-- the next key was one that deletes, and nothing was there to delete, the engine ended.
on TestStyleWithNothingToDelete
   _MakeField
   select before field "Text"
   set the textStyle of the selectedChunk to "bold"
   type numToChar(8)
   TestAssert "the backspace key at the start", _IsAsFresh()

   select after field "Text"
   set the textStyle of the selectedChunk to "bold"
   type numToCodepoint(255)
   TestAssert "the delete key at the end", _IsAsFresh()
   TestAssertIs "all of the text is there", the text of field "Text", replaceText(kText, "\|", return)

   put empty into field "Text"
   select text of field "Text"
   set the textStyle of the selectedChunk to "bold"
   type numToChar(8)
   type "a"
   TestAssertIs "in an empty field", the text of field "Text", "a"
end TestStyleWithNothingToDelete

-- Text put in the place of several runs, in the field that has the focus: the lines
-- still have the runs that are gone, until they are laid out again. The engine looked
-- at those (only an engine with AddressSanitizer always notices).
on TestTextPutIntoSeveralRuns
   _MakeField
   select after field "Text"
   repeat with tWord = 1 to 8 step 2
      set the textStyle of word tWord of line 1 of field "Text" to "bold"
   end repeat
   put "new" into word 2 to 7 of line 1 of field "Text"
   TestAssertIs "the text", word 1 to 3 of field "Text", "The new lazy"
   TestAssert "all is where a new field has it", _IsAsFresh()

   -- and with a line that goes, too
   set the textStyle of word 2 of line 2 of field "Text" to "italic"
   put "one" into char 5 to the number of chars of line 1 of field "Text" + 5 of field "Text"
   TestAssert "over the end of a line", _IsAsFresh()
end TestTextPutIntoSeveralRuns

-- A line that has nothing but white space: a soft break right after another one, or
-- a tab that did not fit into the line before it. The engine ended.
on TestRectOfALineOfSpaces
   _MakeField
   set the text of field "Text" to "first" & numToChar(11) & numToChar(11) & "third"
   TestAssert "two soft breaks", the formattedRect of line 1 of field "Text" is a rect
   set the text of field "Text" to "first" & numToChar(11) & "   " & numToChar(11)
   TestAssert "spaces between two soft breaks", the formattedRect of line 1 of field "Text" is a rect
   set the tabStops of field "Text" to 190
   set the text of field "Text" to "a word" & tab & tab & tab
   TestAssert "tabs that wrap", the formattedRect of line 1 of field "Text" is a rect
end TestRectOfALineOfSpaces

-- A value that a line cannot have is an error, and the text stays as it is. The engine
-- ended when the text was looked at after that, if an edit had left two runs of the
-- line that are the same.
on TestLineWithAValueItCannotHave
   local tText, tError
   _MakeField
   put "one" & return & "two" & tab & "three" & return before field "Text"
   put the text of field "Text" into tText
   try
      set the listDepth of line 3 of field "Text" to 20
   catch tError
   end try
   TestAssert "it is an error", tError is not empty
   TestAssertIs "the text", the text of field "Text", tText
   TestAssert "the line is where it was", _IsAsFresh()
end TestLineWithAValueItCannotHave

-- A return that is typed into a text moves what is after it to a paragraph of its own.
-- A font, size or style that was set afterwards for a text that begins before one of
-- its runs changed only the text up to that run.
on TestSizeAfterATypedReturn
   _MakeField
   set the text of field "Text" to "One two three four"
   set the textStyle of word 3 of field "Text" to "bold"
   select after char 3 of field "Text"
   type return
   TestAssertIs "the text", the text of field "Text", "One" & return & " two three four"
   set the textSize of char 1 to -1 of field "Text" to 24
   TestAssert "all of it has the size", _IsAsFresh()
   repeat with tWord = 1 to 4
      TestAssert "word" && tWord && "is as high as it should be", \
            abs(the formattedHeight of word tWord of field "Text" - the formattedHeight of word 1 of field "Text") <= 1
   end repeat
end TestSizeAfterATypedReturn

-- What is after the selection was drawn in the colour of selected text when only that
-- part of the field was drawn again, such as when something over it went away
on TestTextAfterTheSelection
   TestSkipIfNot "ui"
   _ShowField
   set the text of field "Text" to "One two three four five"
   set the textStyle of word 1 of field "Text" to "bold"
   create graphic "Over"
   set the style of graphic "Over" to "rectangle"
   set the filled of graphic "Over" to true
   set the rect of graphic "Over" to 80, 10, 200, 60
   select word 1 to 2 of field "Text"
   TestAssert "with something over the text", _IsDrawn()
   hide graphic "Over"
   TestAssert "after it went away", _IsDrawn()
end TestTextAfterTheSelection

-- A style, a link or a colour is set for a part of the text, and only its line is laid out
-- again. When that wraps once more or less than before, or gets wider, the field has to know:
-- its formattedHeight, its formattedWidth and its scrollbars were those of before.
on TestSizeOfTheTextAfterAStyle
   local tHeight, tWrong, tOther
   _MakeField
   -- (A web page finds the bold letters of Arimo only under this name. The others are as wide
   -- as the plain ones there)
   set the textFont of field "Text" to "Arial"
   put 0 into tWrong
   put 0 into tOther
   repeat with tWidth = 120 to 210 step 6
      set the textStyle of line 1 of field "Text" to "plain"
      set the width of field "Text" to tWidth
      put the formattedHeight of field "Text" into tHeight
      set the textStyle of line 1 of field "Text" to "bold"
      if the formattedHeight of field "Text" is not tHeight then add 1 to tOther
      if not _IsAsFresh() then add 1 to tWrong
      put the formattedHeight of field "Text" into tHeight
      set the textStyle of line 1 of field "Text" to "plain"
      if the formattedHeight of field "Text" is not tHeight then add 1 to tOther
      if not _IsAsFresh() then add 1 to tWrong
   end repeat
   TestAssert "a style makes the text higher and lower", tOther >= 2
   TestAssertIs "sizes that are not those of a new field", tWrong, 0

   set the dontWrap of field "Text" to true
   set the hScrollbar of field "Text" to true
   put the formattedWidth of field "Text" into tHeight
   set the textStyle of line 1 of field "Text" to "bold"
   TestAssert "a style makes the text wider", the formattedWidth of field "Text" > tHeight
   TestAssert "that is the width of a new field", _IsAsFresh()
   set the hScroll of field "Text" to 5000
   put the hScroll of field "Text" into tHeight
   set the width of field "Text" to the width of field "Text"
   set the hScroll of field "Text" to 5000
   TestAssertIs "it scrolls to the end of the text", tHeight, the hScroll of field "Text"
end TestSizeOfTheTextAfterAStyle

-- Whether the field is as wide as a new one, and scrolls as far: as its widest line is
private function _ScrollsAsFresh
   local tCopy, tFarthest, tFresh
   if not _IsAsFresh() then return false
   set the hScroll of field "Text" to 60000
   put the hScroll of field "Text" into tFarthest
   set the hScroll of field "Text" to 0
   clone field "Text"
   put it into tCopy
   set the hScroll of tCopy to 60000
   put the hScroll of tCopy into tFresh
   delete tCopy
   if tFarthest is tFresh then return true
   TestDiagnostic "it scrolls to" && tFarthest & ", a new field to" && tFresh
   return false
end _ScrollsAsFresh

-- When the widest line gets less wide, or goes, another one may be the widest. The field stayed
-- as wide as it had been after a style, a typed character or return, and text that was
-- selected in several lines and deleted, until all of it was laid out again.
on TestWidthWhenTheWidestLineChanges
   local tWide, tLine
   _MakeField
   set the textFont of field "Text" to "Arial"
   set the dontWrap of field "Text" to true
   set the hScrollbar of field "Text" to true
   put "This is the widest line of them all, and it takes more room than the field has" into tWide
   set the text of field "Text" to "One" & return & tWide & return & "The second widest is not much wider than the field is" & return & "Four"
   TestAssert "at first", _ScrollsAsFresh()

   set the textStyle of line 2 of field "Text" to "bold"
   TestAssert "a style that is wider", _ScrollsAsFresh()
   set the textStyle of word 2 to 9 of line 2 of field "Text" to "plain"
   TestAssert "a style that is less wide", _ScrollsAsFresh()

   select after word 12 of line 2 of field "Text"
   type return
   TestAssert "a typed return", _ScrollsAsFresh()
   type numToChar(8)
   TestAssert "and without it again", _ScrollsAsFresh()
   type numToChar(8)
   TestAssert "a deleted character", _ScrollsAsFresh()

   select word 3 to 9 of line 2 of field "Text"
   type "x"
   TestAssert "one that is typed over several words", _ScrollsAsFresh()
   undo
   TestAssert "undone", _ScrollsAsFresh()

   set the text of field "Text" to "One" & return & tWide & return & "The second widest is not much wider than the field is" & return & "Four"
   select char 2 to (the number of chars of line 1 to 2 of field "Text" + 5) of field "Text"
   type "y"
   TestAssert "one that is typed over several lines", _ScrollsAsFresh()
   undo
   TestAssert "undone, too", _ScrollsAsFresh()

   put 0 into tLine
   repeat while the number of chars of line 2 of field "Text" > 30 and tLine < 60
      add 1 to tLine
      select after line 2 of field "Text"
      type numToChar(8)
      if not _ScrollsAsFresh() then exit repeat
   end repeat
   TestAssertIs "every character of the widest line deleted by a key", the number of chars of line 2 of field "Text", 30
end TestWidthWhenTheWidestLineChanges

-- A line that is wider than 32,767 pixels: an edit that made it less wide did not change the
-- width of the field
on TestWidthOfAVeryWideLine
   local tLine, tCopy
   _MakeField
   set the dontWrap of field "Text" to true
   repeat 4000 times
      put "W" after tLine
   end repeat
   set the text of field "Text" to "One" & return & tLine
   TestAssert "it is that wide", the formattedWidth of field "Text" > 33000
   delete char 1 to 50 of line 2 of field "Text"
   clone field "Text"
   put it into tCopy
   TestAssertIs "the width after an edit", the formattedWidth of field "Text", the formattedWidth of tCopy
end TestWidthOfAVeryWideLine

-- Letters that go from right to left are placed from the right edge of their run. After a
-- setting that needs no layout, such as a colour, its width was not known any more.
on TestRightToLeftTextAfterAColor
   local tHebrew, tRects, tLater, tPicture
   _MakeField
   put numToCodepoint(0x5D0) & numToCodepoint(0x5D1) & numToCodepoint(0x5D2) & numToCodepoint(0x5D3) into tHebrew
   set the text of field "Text" to tHebrew && "abc" && tHebrew & tHebrew
   -- (it is a run of its own from now on)
   set the backgroundColor of char 1 to 4 of field "Text" to "yellow"
   repeat with tChar = 1 to 17
      put the formattedRect of char tChar of field "Text" & return after tRects
   end repeat
   set the backgroundColor of char 1 to 4 of field "Text" to "green"
   repeat with tChar = 1 to 17
      put the formattedRect of char tChar of field "Text" & return after tLater
   end repeat
   TestAssertIs "the letters are where they were", tLater, tRects
   TestAssert "and where a new field has them", _IsAsFresh()

   TestSkipIfNot "ui"
   -- (all of it is laid out again)
   set the width of field "Text" to the width of field "Text" + 20
   select char 2 to 3 of field "Text"
   put _Picture(the long id of field "Text") into tPicture
   set the backgroundColor of char 1 to 4 of field "Text" to "yellow"
   set the backgroundColor of char 1 to 4 of field "Text" to "green"
   TestAssert "what is selected looks the same", _Picture(the long id of field "Text") is tPicture
end TestRightToLeftTextAfterAColor

-- With a fixed height all lines have the baseline that is right for the deepest of
-- them. When that one changes, all lines move.
on TestBaselineOfAllLines
   TestSkipIfNot "ui"
   _ShowField
   set the text of field "Text" to "one two" & return & "three four" & return & "five six"
   set the fixedLineHeight of field "Text" to true
   set the textHeight of field "Text" to 25
   TestAssert "at first", _IsDrawn()
   set the textSize of word 1 of line 3 of field "Text" to 30
   TestAssert "with a deeper line", _IsDrawn()
   delete word 1 of line 3 of field "Text"
   TestAssert "without it", _IsDrawn()
end TestBaselineOfAllLines

-- The edge of a box style is a pixel outside of its text, and text that is higher than
-- a fixed height of the lines is in those beside it. Both were cut off when the line
-- beside them was drawn again.
on TestLinesBesideAnEdit
   TestSkipIfNot "ui"
   _ShowField
   set the text of field "Text" to "one two" & return & "three four" & return & "five six"
   set the textStyle of line 2 of field "Text" to "box"
   TestAssert "a box", _IsDrawn()
   put "more " before line 1 of field "Text"
   TestAssert "a box, after an edit above it", _IsDrawn()
   put "more " before line 3 of field "Text"
   TestAssert "a box, after an edit below it", _IsDrawn()

   set the fixedLineHeight of field "Text" to true
   set the textHeight of field "Text" to 14
   set the textSize of line 2 of field "Text" to 30
   TestAssert "a high line", _IsDrawn()
   put "more " before line 1 of field "Text"
   TestAssert "a high line, after an edit above it", _IsDrawn()
   put "more " before line 3 of field "Text"
   TestAssert "a high line, after an edit below it", _IsDrawn()
end TestLinesBesideAnEdit

-- With a fixed height, the baseline of all lines is right for the deepest of them, which
-- text with a textShift can be by far. When its lower end went exactly as far down as a
-- line is high, the lines were drawn with their own heights, and some of them in the
-- place of others. One pixel further down, no line was drawn any more, or nearly none.
on TestTextLoweredBelowItsLine
   local tBaseline, tLowest, tApart
   TestSkipIfNot "ui"
   _ShowField
   set the text of field "Text" to "HHHH" & return & "HHHH and lowered" & return & "HHHH" & return & "HHHH"
   set the fixedLineHeight of field "Text" to true
   set the textHeight of field "Text" to 14
   put the formattedBaseline of line 4 of field "Text" into tBaseline
   put _LowestRow(4) - tBaseline into tApart
   TestDiagnostic "the letters end" && tApart && "from the baseline"
   repeat with tShift = 1 to 20
      set the textShift of word 3 of line 2 of field "Text" to tShift
      if the formattedBaseline of line 4 of field "Text" is not tBaseline - tShift then
         TestAssertIs "the baseline with a textShift of" && tShift, \
               the formattedBaseline of line 4 of field "Text", tBaseline - tShift
      end if
      if _LowestRow(4) is not tBaseline - tShift + tApart then
         TestAssertIs "where the letters end with a textShift of" && tShift, _LowestRow(4), \
               tBaseline - tShift + tApart
      end if
   end repeat
   TestAssert "at the end", _IsDrawn()
   select after char 2 of line 3 of field "Text"
   type "x"
   TestAssert "a key", _IsDrawn()
end TestTextLoweredBelowItsLine

-- The lowest row in which the first four letters of a line are seen in the picture of the
-- field, as a place in the window. (Their line is the last one)
private function _LowestRow pLine
   local tPicture, tLeft, tRight, tRow
   put item 1 of the formattedRect of char 1 of line pLine of field "Text" - the left of field "Text" into tLeft
   put item 3 of the formattedRect of char 4 of line pLine of field "Text" - the left of field "Text" into tRight
   put _Picture(the long id of field "Text") into tPicture
   -- (within the border)
   repeat with tY = 190 down to 5
      put byte (tY * 200 + tLeft) * 4 + 1 to (tY * 200 + tRight) * 4 of tPicture into tRow
      if tRow is not byte (190 * 200 + tLeft) * 4 + 1 to (190 * 200 + tRight) * 4 of tPicture then exit repeat
   end repeat
   return tY + the top of field "Text"
end _LowestRow

-- Text that is higher than a fixed height of the lines, and then no longer. What it had
-- shown in the line above it stayed on the screen, when the text that came in its place
-- took another number of lines.
on TestTextThatIsHighNoMore
   TestSkipIfNot "ui"
   _ShowField
   set the fixedLineHeight of field "Text" to true
   set the textHeight of field "Text" to 14
   set the textShift of word 1 to 3 of line 4 of field "Text" to -8
   TestAssert "raised words", _IsDrawn()
   put "Other" into line 4 of field "Text"
   TestAssert "without them", _IsDrawn()
end TestTextThatIsHighNoMore

-- The label of a list is in the font of the field, and can be far larger than the text
-- beside it. After an edit the field knew only how large those of the lines are that the
-- edit had changed, and cut off the others when the lines beside them were drawn again.
on TestLargeLabelsOfAList
   local tEdit
   TestSkipIfNot "ui"
   repeat for each line tEdit in "put `more ` before line 1" & return & "delete char 3 of line 1" & return & \
         "put `more ` before line 2" & return & "put `other` into word 1 of line 4"
      _ShowField
      set the dontWrap of field "Text" to true
      set the listStyle of line 1 to 4 of field "Text" to "disc"
      set the textSize of field "Text" to 40
      set the textSize of char 1 to -1 of field "Text" to 10
      TestAssert "at first", _IsDrawn()
      do replaceText(tEdit, "`", quote) && "of field" && _Quoted("Text")
      TestAssert replaceText(tEdit, "`", "'"), _IsDrawn()
      put "more " before line 1 of field "Text"
      TestAssert "and an edit in the first line", _IsDrawn()
   end repeat
end TestLargeLabelsOfAList

-- The first indent and the margins of a field, set for all of it: its text was not
-- wrapped again, unlike after every other setting.
on TestIndentAndMarginsOfTheField
   _MakeField
   set the firstIndent of field "Text" to 60
   TestAssert "the first indent", _IsAsFresh()
   set the wideMargins of field "Text" to true
   TestAssert "wide margins", _IsAsFresh()
   set the wideMargins of field "Text" to false
   TestAssert "and narrow ones", _IsAsFresh()
end TestIndentAndMarginsOfTheField

-- The same settings in a field that is scrolled: its lines are laid out again from the
-- start of the text, but it stays where it is, and its script hears of no scroll.
on TestMarginsOfAScrolledField
   local tLine
   _MakeField
   set the dontWrap of field "Text" to true
   repeat with tLine = 1 to 30
      put return & "Line" && tLine after field "Text"
   end repeat
   set the hScrollbar of field "Text" to true
   set the vScrollbar of field "Text" to true
   set the shadow of field "Text" to true
   set the hScroll of field "Text" to 40
   set the vScroll of field "Text" to 90
   set the script of field "Text" to "on scrollbarDrag pTo" & return & \
         "set the uScrolls of me to the uScrolls of me & pTo & comma" & return & "end scrollbarDrag"
   set the firstIndent of field "Text" to -10
   set the wideMargins of field "Text" to true
   set the wideMargins of field "Text" to false
   set the shadowOffset of field "Text" to 9
   TestAssertIs "messages about a scroll", the uScrolls of field "Text", empty
   TestAssertIs "where it is", the hScroll of field "Text" & comma & the vScroll of field "Text", "40,90"
end TestMarginsOfAScrolledField

-- The thumb of a field's scrollbar is as large as what can be seen of the text. After
-- an edit that made the longest line longer or shorter it was drawn as it was before.
on TestThumbAfterAnEdit
   TestSkipIfNot "ui"
   _ShowField
   set the dontWrap of field "Text" to true
   set the hScrollbar of field "Text" to true
   set the vScrollbar of field "Text" to true
   TestAssert "at first", _IsDrawn()
   put " And it runs on, and on, and on, until it can run no more." after line 1 of field "Text"
   TestAssert "a longer line", _IsDrawn()
   put "Short" into line 1 of field "Text"
   TestAssert "a shorter one", _IsDrawn()
   replace "certainly more than once" with empty in field "Text" preserving styles
   TestAssert "a shorter one, with its styles", _IsDrawn()
   put return & return & return & return & return & return & return & return & return & return after field "Text"
   TestAssert "more lines", _IsDrawn()
end TestThumbAfterAnEdit

-- A colour can make a line wider, as letters that stand closer together (A and V) do not
-- when they have two colours. With another end of a line, all that is below moves, also
-- the selection and the cursor. The field went on to look for them where they had been:
-- an old selection stayed on the screen, and a key did not scroll to the cursor.
on TestSelectionBelowAColour
   TestSkipIfNot "ui"
   _ShowField
   _SetCloseLetters 11
   select word 2 of line 3 of field "Text"
   _ColourThem
   TestAssert "a selection that has moved", _IsDrawn()
   select word 1 to 2 of field "Text"
   TestAssert "another one in its place", _IsDrawn()

   _ShowField
   _SetCloseLetters 11
   select after word 2 of line 3 of field "Text"
   _ColourThem
   TestAssert "a cursor that has moved", _IsDrawn()
   type "q"
   TestAssert "a key", _IsDrawn()
   TestAssert "where all of it is", _IsAsFresh()

   _ShowField
   _SetCloseLetters 80
   select after word 2 of line 3 of field "Text"
   TestAssert "the cursor's line is in the field", _IsInView("word 2 of line 3")
   _ColourThem
   type "q"
   TestAssert "and is again after a key", _IsInView("word 2 of line 3")
   TestAssert "a key in a field that scrolls", _IsDrawn()
end TestSelectionBelowAColour

private command _SetCloseLetters pWords
   local tText
   repeat pWords times
      put "AVAVAV " after tText
   end repeat
   set the text of field "Text" to tText & return & "Second" & return & "Third is selected"
end _SetCloseLetters

private command _ColourThem
   local tHeight
   put the formattedHeight of field "Text" into tHeight
   lock screen
   repeat with tChar = 1 to the length of line 1 of field "Text" step 2
      set the foregroundColor of char tChar of field "Text" to "red"
   end repeat
   unlock screen
   TestDiagnostic "the text was" && tHeight && "high, and is" && the formattedHeight of field "Text"
end _ColourThem

-- Whether all of the height of some text is in the field
private function _IsInView pWhat
   local tRect
   do "put the formattedRect of" && pWhat && "of field" && _Quoted("Text") && "into tRect"
   TestDiagnostic pWhat && "is at" && tRect
   return item 2 of tRect >= the top of field "Text" and item 4 of tRect <= the bottom of field "Text"
end _IsInView

-- A list field's hilite goes away with an edit of the text, and with a setting of its
-- listBehavior, also to what it was. It could still be seen, in part or as a whole.
on TestHiliteThatGoesAway
   TestSkipIfNot "ui"
   _ShowField
   set the listBehavior of field "Text" to true
   select line 4 of field "Text"
   TestAssertIs "the hilited line", the hilitedLines of field "Text", 4
   put "x" before char 1 of field "Text"
   TestAssertIs "the hilited line after an edit", the hilitedLines of field "Text", empty
   TestAssert "an edit", _IsDrawn()

   select line 2 of field "Text"
   set the listBehavior of field "Text" to true
   TestAssertIs "the hilited line after the setting", the hilitedLines of field "Text", empty
   TestAssert "the setting", _IsDrawn()

   -- (text that is selected in more than one paragraph, and no list)
   set the listBehavior of field "Text" to false
   select char 5 to 110 of field "Text"
   set the listBehavior of field "Text" to false
   TestAssert "a field that is no list", _IsDrawn()
end TestHiliteThatGoesAway

-- Without a border the text goes on for two pixels more, to the edge of the field. What
-- was there stayed on the screen when that text changed.
on TestFieldWithoutABorder
   TestSkipIfNot "ui"
   _ShowField
   set the showBorder of field "Text" to false
   set the margins of field "Text" to 0
   set the dontWrap of field "Text" to true
   set the hScroll of field "Text" to 20
   TestAssert "at first", _IsDrawn()
   select line 1 to 3 of field "Text"
   TestAssert "a selection", _IsDrawn()
   select empty
   TestAssert "without it", _IsDrawn()
   delete word 3 to 5 of field "Text"
   TestAssert "an edit", _IsDrawn()
end TestFieldWithoutABorder

-- A shadow takes room from the text and the scrollbar of a field. They stayed as they
-- were when it became wider.
on TestWiderShadow
   _MakeField
   set the vScrollbar of field "Text" to true
   set the shadow of field "Text" to true
   TestAssert "a shadow", _IsAsFresh()
   set the shadowOffset of field "Text" to 30
   TestAssert "a wider one", _IsAsFresh()
   TestAssert "a wider one, as it looks", _LooksAsFresh()
end TestWiderShadow

-- With GTK 3 a scrollbar is as wide as the theme has it. When a field had a horizontal
-- one and got a vertical one too, they were not, until the field was opened again.
on TestBothScrollbars
   local tFirst, tSecond
   TestSkipIfNot "ui"
   repeat for each item tFirst in "hScrollbar,vScrollbar"
      _ShowField
      do "set the" && tFirst && "of field" && _Quoted("Text") && "to true"
      TestAssert tFirst, _LooksAsFresh()
      if tFirst is "hScrollbar" then put "vScrollbar" into tSecond
      else put "hScrollbar" into tSecond
      do "set the" && tSecond && "of field" && _Quoted("Text") && "to true"
      TestAssert tFirst && "and" && tSecond, _LooksAsFresh()
   end repeat
end TestBothScrollbars

-- All of the text of a field with autoTab is selected when it gets the focus. When it
-- got it because a script selected some of its text, the other paragraphs stayed hilited.
on TestSelectionInAFieldWithAutoTab
   local tPlain
   TestSkipIfNot "ui"
   _ShowField
   select char 26 of field "Text"
   put _Picture(the long id of field "Text") into tPlain
   select empty
   set the autoTab of field "Text" to true
   select char 26 of field "Text"
   TestAssertIs "what is selected", the selectedChunk, "char 26 to 26 of field 1"
   TestAssert "nothing else is hilited", _Picture(the long id of field "Text") is tPlain
   TestAssert "nor on the screen", _IsDrawn()
   select empty
   select line 2 to 3 of field "Text"
   TestAssertIs "two lines are selected", the selectedText, line 2 to 3 of field "Text"
   TestAssert "nothing else is on the screen", _IsDrawn()
end TestSelectionInAFieldWithAutoTab

-- A script that sets the styled text of a part of a field which has the focus takes
-- the focus from it and gives it back. With autoTab all of the text is selected then,
-- and a handler of openField can select anything. Of that only what is in the first
-- line is known afterwards: it is what is selected for a script and for the keyboard.
-- All of it was still shown as selected, and stayed so until the field was closed.
on TestSelectionWhenAPartIsSet
   local tPicture, tHow
   TestSkipIfNot "ui"
   repeat for each item tHow in "autoTab,openField"
      _ShowField
      if tHow is "autoTab" then
         set the autoTab of field "Text" to true
      else
         set the script of field "Text" to "on openField" & return & "select line 1 to 2 of me" & return & "end openField"
      end if
      select char 3 to 5 of field "Text"
      set the htmlText of line 4 of field "Text" to "<b>Other</b> words"
      TestAssertIs tHow & ": what is selected", the selectedText, line 1 of field "Text"
      put _Picture(the long id of field "Text") into tPicture
      TestAssert tHow & ": the screen", _IsDrawn()
      set the script of field "Text" to empty
      set the autoTab of field "Text" to false
      select char 1 to (the length of line 1 of field "Text") of field "Text"
      TestAssert tHow & ": nothing else is hilited", _Picture(the long id of field "Text") is tPicture
      select line 2 of field "Text"
      TestAssert tHow & ": the screen after another selection", _IsDrawn()
   end repeat
end TestSelectionWhenAPartIsSet

-- The field sent the messages about the focus when its lines were gone already. The
-- engine crashed when a handler asked how high one of them is.
on TestHandlersWhenAPartIsSet
   local tMessage
   TestSkipIfNot "ui"
   repeat for each item tMessage in "exitField,closeField,openField"
      _ShowField
      set the script of field "Text" to "on" && tMessage & return & \
            "set the cHeights of me to the formattedHeight of line 2 of me, the formattedHeight of me" & return & \
            "set the cSelected of me to the selectedText" & return & "end" && tMessage
      select char 3 to 5 of field "Text"
      if tMessage is "closeField" then
         type "x"
         select char 3 to 5 of field "Text"
      end if
      set the htmlText of line 1 of field "Text" to "<b>Other</b> words"
      TestAssertIs "the height of a line in" && tMessage, item 1 of the cHeights of field "Text", \
            the formattedHeight of line 2 of field "Text"
      if tMessage is not "openField" then
         TestAssertIs "what is still selected in" && tMessage, the length of the cSelected of field "Text", 3
      end if
      TestAssert "after" && tMessage, _IsAsFresh()
   end repeat
end TestHandlersWhenAPartIsSet

-- When it was the text of another card, a script was told that it is the text of the
-- card that is open too, until another card was gone to. What was shown was right.
on TestPartOfTheTextOfAnotherCard
   local tFirst, tFile, tStack
   _MakeField
   put the text of field "Text" into tFirst
   group field "Text"
   set the name of it to "Shared"
   set the backgroundBehavior of group "Shared" to true
   set the sharedText of field "Text" to false
   create card "Second"
   put "one" & return & "two" & return & "three" into field "Text" of card "Second"
   go to card 1
   put tFirst into field "Text"
   set the htmlText of line 2 of field "Text" of card "Second" to "<b>TWO</b>"
   TestAssertIs "the text of the other card", the text of field "Text" of card "Second", \
         "one" & return & "TWO" & return & "three"
   TestAssertIs "that of the card that is open", the text of field "Text" of card 1, tFirst
   TestAssert "as it is there", _IsAsFresh()
end TestPartOfTheTextOfAnotherCard

-- Below the last line the horizontal grid goes on, as high as that line is, or as the
-- field's lines are when it is hidden. In a field whose lines have no fixed height the
-- engine then drew lines without end.
on TestGridBelowAHiddenLine
   local tPicture, tRow, tRows
   _MakeField
   set the hGrid of field "Text" to true
   set the hidden of line 4 of field "Text" to true
   put _Picture(the long id of field "Text") into tPicture
   TestAssert "the field is drawn", the number of bytes of tPicture is 200 * 200 * 4
   set the hidden of line 1 to 4 of field "Text" to true
   put _Picture(the long id of field "Text") into tPicture
   -- (how many rows have a pixel of the grid beside the field's middle)
   repeat with tRow = 5 to 194
      if byte (tRow * 200 + 100) * 4 + 2 to (tRow * 200 + 100) * 4 + 4 of tPicture is not \
            byte (5 * 200 + 100) * 4 + 2 to (5 * 200 + 100) * 4 + 4 of tPicture then add 1 to tRows
   end repeat
   TestDiagnostic tRows && "lines of the grid"
   TestAssert "it has a grid", tRows > 5 and tRows < 30
end TestGridBelowAHiddenLine

-- When only the lower half of the caret is out of view, the upper half is shown. A line
-- was also drawn where the lower half was before.
on TestHalfACaret
   local tText, tLine, tTop, tShown, tWithout
   TestSkipIfNot "ui"
   _ShowField
   repeat with tNumber = 1 to 40
      put "line" && tNumber & return after tText
   end repeat
   set the text of field "Text" to tText
   -- the first line that is out of view
   repeat with tNumber = 1 to 40
      if item 2 of the formattedRect of line tNumber of field "Text" >= the bottom of field "Text" then exit repeat
   end repeat
   put tNumber into tLine
   put item 2 of the formattedRect of line tLine of field "Text" into tTop
   -- (this scrolls the field until all of the line can be seen)
   select after char 3 of line tLine of field "Text"
   -- now the first pixels of it
   set the vScroll of field "Text" to tTop - (the bottom of field "Text" - 6)
   put item 2 of the formattedRect of line tLine of field "Text" into tTop
   TestDiagnostic "line" && tLine && "begins at" && tTop & ", and the field ends at" && the bottom of field "Text"
   put _Rows(_Screen(), 14, tTop - 3) into tShown
   select empty
   put _Rows(_Screen(), 14, tTop - 3) into tWithout
   TestAssert "nothing is drawn above the line of the caret", tShown is tWithout
end TestHalfACaret

private function _PlainField pName, pWhere
   do "create field pName" && pWhere
   set the rect of field pName to 20, 210, 120, 240
   set the showBorder of field pName to false
   set the margins of field pName to 11
   set the opaque of field pName to true
   set the backgroundColor of field pName to "white"
   return the long id of field pName
end _PlainField

-- The insertion point goes with its field. A field that was made where a deleted one had been
-- in memory was drawn with the insertion point that this one had shown.
on TestTheCaretGoesWithItsField
   local tWhat, tPlain, tCaret, tShown, tFields, tDrawn
   TestSkipIfNot "ui"
   _ShowField
   put _Picture(_PlainField("Plain", empty)) into tPlain
   repeat for each item tWhat in "field,group"
      if tWhat is "group" then
         create group "Caret"
         put _PlainField("Caret", "in group" && quote & "Caret" & quote) into tCaret
      else
         put _PlainField("Caret", empty) into tCaret
      end if
      set the text of tCaret to "          "
      select after char 7 of tCaret
      put _Picture(tCaret) is not tPlain into tShown
      TestDiagnostic "the insertion point is shown:" && tShown
      if tWhat is "group" then delete group "Caret"
      else delete tCaret

      put 0 into tDrawn
      repeat with tNumber = 1 to 12
         if _Picture(_PlainField("New" && tNumber, empty)) is not tPlain then add 1 to tDrawn
      end repeat
      TestAssertIs "new fields that are drawn with the insertion point of the deleted" && tWhat, tDrawn, 0
      repeat with tNumber = 1 to 12
         delete field ("New" && tNumber)
      end repeat
   end repeat
end TestTheCaretGoesWithItsField

-- The pixels of some rows of the window, within the field's border
private function _Rows pPicture, pFrom, pTo
   local tPixels
   repeat with tY = pFrom to pTo
      put byte (tY * 250 + 14) * 4 + 1 to (tY * 250 + 206) * 4 of pPicture after tPixels
   end repeat
   return tPixels
end _Rows

-- Text with a box style that begins or ends out of view. The lines of its box went on
-- beside the field, over the card.
on TestBoxStaysInTheField
   local tPlain, tBoxed
   _MakeField
   set the rect of field "Text" to 100, 10, 200, 60
   set the dontWrap of field "Text" to true
   set the text of field "Text" to "One word and another word, and more of them than there is room for"
   set the textStyle of word 3 to 9 of field "Text" to "bold"
   set the hScroll of field "Text" to 90
   put _BesideTheField() into tPlain
   -- (three runs with one box around them)
   set the textStyle of char 1 to -1 of field "Text" to "box"
   set the textStyle of word 3 to 9 of field "Text" to "bold,box"
   set the hScroll of field "Text" to 90
   put _BesideTheField() into tBoxed
   TestAssert "the card is as it was", tBoxed is tPlain
end TestBoxStaysInTheField

-- The card's pixels to the left and to the right of the field
private function _BesideTheField
   local tPixels, tBeside, tRow
   import snapshot from rect 0, 0, 300, 70 of this card
   put the imageData of it into tPixels
   delete it
   repeat with tY = 0 to 69
      put tY * 300 * 4 into tRow
      put byte tRow + 1 to tRow + 100 * 4 of tPixels after tBeside
      put byte tRow + 200 * 4 + 1 to tRow + 300 * 4 of tPixels after tBeside
   end repeat
   return tBeside
end _BesideTheField

-- Where a pixel of the stack is one and a half of the screen's, as it is with the 150% of
-- Windows, the lines of a box went on into the frame of the field
on TestBoxStaysInTheFieldAtAScale
   TestSkipIfNot "ui"
   local tPlain, tStyle
   _ShowFieldAtAScale
   set the dontWrap of field "Text" to true
   put _Frame(_ScreenDrawnAgain()) into tPlain
   repeat for each item tStyle in "box,threeDBox"
      set the textStyle of line 4 of field "Text" to tStyle
      TestAssert tStyle & ": the frame is as it was", _Frame(_Screen()) is tPlain
      TestAssert tStyle & ": and when all is drawn again", _Frame(_ScreenDrawnAgain()) is tPlain
   end repeat
end TestBoxStaysInTheFieldAtAScale

-- A letter that begins in the middle of a pixel of the screen was drawn in the pixel to the
-- left or in the one to the right, whichever it was by where the part that was drawn again
-- began. So the letters of a word were not in line any more
on TestLettersOfAPartAtAScale
   if the platform is not "Linux" then
      TestSkip "the letters of a part, at a scale", "the letters are Pango's"
      exit TestLettersOfAPartAtAScale
   end if
   local tAnew, tShown, tScroll, tLeft
   _ShowFieldAtAScale
   set the dontWrap of field "Text" to true
   create button "Over"
   set the style of button "Over" to "transparent"
   set the showName of button "Over" to false
   set the rect of button "Over" to 0, 0, 9, 200
   repeat with tScroll = 60 to 90 step 3
      set the hScroll of field "Text" to tScroll
      put _ScreenDrawnAgain() into tAnew
      repeat with tLeft = 13 to 200 step 11
         set the left of button "Over" to tLeft
         wait 0 milliseconds with messages
      end repeat
      put _Screen() into tShown
      TestAssert "scrolled by" && tScroll, tShown is tAnew
      if tShown is not tAnew then TestDiagnostic _Difference(tShown, tAnew, sScreenWidth)
   end repeat
end TestLettersOfAPartAtAScale

-- (A theme's frame is a picture, whose shades are not quite the same in a part of it)
private command _ShowFieldAtAScale
   _ShowField
   set the threeD of field "Text" to false
   set the borderWidth of field "Text" to 3
   set the borderColor of field "Text" to "blue"
   set the scaleFactor of this stack to 1.5
   wait 50 milliseconds with messages
end _ShowFieldAtAScale

private function _ScreenDrawnAgain
   lock screen
   set the backgroundColor of this card to "255,255,254"
   set the backgroundColor of this card to "white"
   unlock screen
   return _Screen()
end _ScreenDrawnAgain

-- The right side of the field's frame, without the pixel that the text and the frame share
private function _Frame pPicture
   local tFrame, tRow, tSide
   -- (The window is 250 wide, give or take the part of a pixel that it can't have)
   put round(sScreenWidth / 250 * 16) / 16 into tSide
   repeat with tRow = round(20 * tSide) to round(200 * tSide)
      put byte (tRow * sScreenWidth + ceil(207 * tSide)) * 4 + 1 to (tRow * sScreenWidth + floor(210 * tSide)) * 4 of pPicture after tFrame
   end repeat
   return tFrame
end _Frame
