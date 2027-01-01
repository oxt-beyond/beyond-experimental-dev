script "CoreFieldTallParagraphs"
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

-- A long text without a return in it is one paragraph, and that can be higher than 32,767
-- pixels, and than 65,535. The engine kept its height and the places in it in 16 bits: what
-- was further down than 32,767 was not drawn, no click and no key got there, and from 65,536
-- on the height began again with nothing. A click or a key in such a text went on for ever
-- when another paragraph came after it. And in a text of many short paragraphs the keys went
-- to a wrong line when the insertion point was as far out of view, or the end of the text was
-- as far down. (LiveCode 9.6.3 has all of this.)
--
-- All lines of the texts below have the same letters, and char 11 makes the lines of a
-- paragraph. So what is asked for in one line has the same answer in every other, when it is
-- counted from there: the answers far down are compared with those of a line near the top.
-- It is done with lines of a fixed height and without, as the engine adds them up in two ways.
--
-- The keys are those of Emacs, as in keys-through-mixed-text: a script can type them, but not
-- the arrows. They are none on a Mac.

constant kLine = "ab cd"
constant kChars = 6
constant kNear = 50
constant kDeep = "30000,32700,32800,40000,65400,65600,70000,129000"
-- (a click takes a fifth of a second)
constant kClicks = "32700,40000,65600,129000"

local sRate, sHigh

on TestSetup
   TestSkipIf "mobile"
   -- (with -ui the engine has no fonts)
   if the platform is "Linux" then TestSkipIfNot "ui"

   put the typingRate into sRate
   set the typingRate to 0
   set the emacsKeyBindings to true
   create stack "Tall"
   set the defaultStack to "Tall"
   set the rect of stack "Tall" to 60,80,460,420
   create field "Text"
   set the rect of field "Text" to 20,20,360,320
end TestSetup

on TestTeardown
   set the emacsKeyBindings to false
   if sRate is not empty then set the typingRate to sRate
end TestTeardown

private function _Lines pCount, pBreak
   local tText
   repeat pCount times
      put kLine & pBreak after tText
   end repeat
   delete char -1 of tText
   return tText
end _Lines

-- A text with lines that are about 100 pixels high, down to 131,000 pixels
private command _SetText pFixed, pBreak
   set the defaultStack to "Tall"
   set the lockText of field "Text" to false
   set the text of field "Text" to _Lines(2, pBreak)
   set the fixedLineHeight of field "Text" to pFixed
   if pFixed then
      set the textSize of field "Text" to 20
      set the textHeight of field "Text" to 100
   else
      set the textSize of field "Text" to 80
   end if
   put the formattedHeight of field "Text" into sHigh
   set the text of field "Text" to kLine
   subtract the formattedHeight of field "Text" from sHigh
   set the text of field "Text" to _Lines(131000 div sHigh, pBreak)
   set the scroll of field "Text" to 0
end _SetText

-- The lines that have these places
private function _DeepLines pPlaces
   local tLines, tDeep
   if pPlaces is empty then put kDeep into pPlaces
   repeat for each item tDeep in pPlaces
      put tDeep div sHigh + 1 & comma after tLines
   end repeat
   return char 1 to -2 of tLines
end _DeepLines

-- The number of chars before a line, and the place of its top below that of the first
private function _Before pLine
   return (pLine - 1) * kChars
end _Before

private function _Top pLine
   return (pLine - 1) * sHigh
end _Top

private function _Named pFixed, pWhat
   if pFixed then return pWhat & ", lines of a fixed height"
   return pWhat
end _Named

on TestHeightOfTallParagraphs
   local tFixed, tDeep, tLines, tOne
   repeat for each item tFixed in "true,false"
      _SetText tFixed, numToChar(11)
      set the text of field "Text" to kLine
      put the formattedHeight of field "Text" into tOne
      repeat for each item tDeep in "32000,32767,32768,40000,65535,65536,70000,131000"
         put tDeep div sHigh into tLines
         set the text of field "Text" to _Lines(tLines, numToChar(11))
         TestAssertIs _Named(tFixed, "the height of" && tLines && "lines"), \
               the formattedHeight of field "Text", tOne + _Top(tLines)
         set the scroll of field "Text" to tDeep - 1000
         TestAssertIs _Named(tFixed, "the scroll of" && tLines && "lines"), \
               the scroll of field "Text", tDeep - 1000

         -- and with a paragraph before it and after it
         set the text of field "Text" to kLine & return & the text of field "Text" & return & kLine
         TestAssertIs _Named(tFixed, "the height of" && tLines && "lines between others"), \
               the formattedHeight of field "Text", tOne + _Top(tLines + 2)
      end repeat
   end repeat
end TestHeightOfTallParagraphs

-- The place of a letter, and where it is when the field is scrolled there
private function _PlaceOf pLine
   local tRect
   put the formattedRect of char _Before(pLine) + 4 of field "Text" into tRect
   subtract _Top(pLine) from item 2 of tRect
   subtract _Top(pLine) from item 4 of tRect
   return tRect
end _PlaceOf

on TestPlacesInTallParagraphs
   local tFixed, tLine
   repeat for each item tFixed in "true,false"
      _SetText tFixed, numToChar(11)
      repeat for each item tLine in _DeepLines()
         TestAssertIs _Named(tFixed, "the place of a letter in line" && tLine), _PlaceOf(tLine), _PlaceOf(kNear)
      end repeat
   end repeat
end TestPlacesInTallParagraphs

private command _ScrollTo pLine, pAbove
   set the scroll of field "Text" to _Top(pLine) - pAbove
end _ScrollTo

-- What is clicked at, counted from the line that is at the top of the field
private function _Clicked pLine, pX, pY
   local tChunk
   _ScrollTo pLine, 0
   click at pX, pY
   put the clickCharChunk into tChunk
   if tChunk is empty then return "nothing"
   return word 2 of tChunk - _Before(pLine)
end _Clicked

-- Where a letter of a line begins
private function _LetterLeft pLetter
   return item 1 of the formattedRect of char pLetter of field "Text" + 2
end _LetterLeft

-- Clicks at a letter of a line, counted from the one that is at the top of the field. (Only
-- a stack with a window can be clicked in, and with -ui none has one: each test that clicks
-- skips itself there)
private command _ClickAtLetter pLetter, pLine
   click at _LetterLeft(pLetter), the top of field "Text" + _Top(pLine) + sHigh div 2
end _ClickAtLetter

on TestClicksInTallParagraphs
   TestSkipIfNot "ui"
   local tFixed, tLine, tPlace, tNear
   repeat for each item tFixed in "true,false"
      _SetText tFixed, numToChar(11)
      set the lockText of field "Text" to true
      -- (in the second line from the top, and below the last of its letters in the third)
      repeat for each line tPlace in "60,160" & return & "300,260"
         put _Clicked(kNear, item 1 of tPlace, item 2 of tPlace) into tNear
         repeat for each item tLine in _DeepLines(kClicks)
            TestAssertIs _Named(tFixed, "a click at" && tPlace && "with line" && tLine && "at the top"), \
                  _Clicked(tLine, item 1 of tPlace, item 2 of tPlace), tNear
         end repeat
      end repeat
   end repeat
end TestClicksInTallParagraphs

private function _Insertion pLine
   local tChunk
   put the selectedChunk into tChunk
   return word 2 of tChunk - _Before(pLine) && word 4 of tChunk - _Before(pLine) && \
         "scroll" && the scroll of field "Text" - _Top(pLine)
end _Insertion

-- Where the insertion point and the scroll are after the key, counted from the line that it
-- was in
private function _Typed pLine, pKey
   focus on field "Text"
   select after char _Before(pLine) + 2 of field "Text"
   _ScrollTo pLine, 100
   switch word 2 of pKey
      case "option"
         type word 1 of pKey with optionKey
         break
      case "shift"
         type word 1 of pKey with shiftKey, controlKey
         break
      default
         type word 1 of pKey with controlKey
   end switch
   return _Insertion(pLine)
end _Typed

on TestKeysInTallParagraphs
   TestSkipIf "platform", "MacOS"
   local tFixed, tLine, tKey, tCount
   repeat for each item tFixed in "true,false"
      _SetText tFixed, numToChar(11)
      repeat for each item tKey in "n,p,f,b,a,e,v,v option,n shift,p shift,f shift"
         repeat for each item tLine in _DeepLines()
            TestAssertIs _Named(tFixed, "the key" && tKey && "in line" && tLine), \
                  _Typed(tLine, tKey), _Typed(kNear, tKey)
         end repeat
      end repeat
   end repeat

   -- From the first line to the last and back, one by one
   _SetText true, numToChar(11)
   focus on field "Text"
   select before field "Text"
   put 131000 div sHigh - 1 into tCount
   repeat tCount times
      type "n" with controlKey
   end repeat
   TestAssertIs "down through all lines", word 2 of the selectedChunk, _Before(tCount + 1) + 1
   type "n" with controlKey
   repeat tCount times
      type "p" with controlKey
   end repeat
   TestAssert "up through all lines", word 2 of the selectedChunk <= kChars
end TestKeysInTallParagraphs

-- The keys to the start and to the end of a text, and the others when the text has been
-- scrolled away from the insertion point
private command _TestFromAfar pBreak, pName
   local tLines, tFrom, tScroll, tKey, tLength
   repeat for each item tFrom in "3,50,200,400,800,1300"
      repeat for each item tScroll in "0,20000,40000,66000,129000"
         repeat for each item tKey in "n,p,f,b,a,e"
            TestAssertIs the merge of "[[pName]], from line [[tFrom]], scrolled to [[tScroll]], the key [[tKey]]", \
                  _TypedFrom(tFrom, tScroll, tKey), _TypedFrom(tFrom, _Top(tFrom), tKey)
         end repeat

         _Away tFrom, tScroll
         type "v" with controlKey, optionKey
         TestAssertIs the merge of "[[pName]], from line [[tFrom]], scrolled to [[tScroll]], to the start", \
               word 4 of the selectedChunk && (the scroll of field "Text" < 20), "0 true"
         _Away tFrom, tScroll
         type "]" with controlKey, optionKey
         TestAssertIs the merge of "[[pName]], from line [[tFrom]], scrolled to [[tScroll]], to the end", \
               word 4 of the selectedChunk, the number of chars of field "Text"
      end repeat
   end repeat
end _TestFromAfar

private command _Away pFrom, pScroll
   focus on field "Text"
   select after char _Before(pFrom) + 2 of field "Text"
   set the scroll of field "Text" to pScroll
end _Away

private function _TypedFrom pFrom, pScroll, pKey
   local tChunk, tLoc
   _Away pFrom, pScroll
   type pKey with controlKey
   put the selectedChunk into tChunk
   put the selectedLoc into tLoc
   return word 4 of tChunk - _Before(pFrom) && "seen" && \
         (item 2 of tLoc >= the top of field "Text" and item 2 of tLoc <= the bottom of field "Text" + 100)
end _TypedFrom

on TestKeysFromAfar
   TestSkipIf "platform", "MacOS"
   _SetText true, return
   _TestFromAfar return, "short paragraphs"
   _SetText true, numToChar(11)
   _TestFromAfar numToChar(11), "one paragraph"
end TestKeysFromAfar

-- In a list, the line that has the hilite can be as far away
on TestListFromAfar
   TestSkipIf "platform", "MacOS"
   local tFrom, tScroll
   _SetText true, return
   set the lockText of field "Text" to true
   set the listBehavior of field "Text" to true
   focus on field "Text"
   repeat for each item tFrom in "3,400,800,1300"
      repeat for each item tScroll in "0,40000,66000,129000"
         set the hilitedLine of field "Text" to tFrom
         set the scroll of field "Text" to tScroll
         type "n" with controlKey
         TestAssertIs "a list, line" && tFrom && "scrolled to" && tScroll && "down", the hilitedLine of field "Text", tFrom + 1
         set the hilitedLine of field "Text" to tFrom
         set the scroll of field "Text" to tScroll
         type "p" with controlKey
         TestAssertIs "a list, line" && tFrom && "scrolled to" && tScroll && "up", the hilitedLine of field "Text", tFrom - 1
      end repeat
   end repeat
   set the listBehavior of field "Text" to false
end TestListFromAfar

private function _PictureAt pScroll
   local tPicture
   set the scroll of field "Text" to pScroll
   export snapshot from rect (the rect of field "Text") of card 1 of stack "Tall" to tPicture as png
   return tPicture
end _PictureAt

private function _Picture pLine
   return _PictureAt(_Top(pLine) - 30)
end _Picture

-- A style of the paragraph, of the field, or what is selected
private command _SetStyle pStyle
   set the showLines of field "Text" to (pStyle is "lines")
   switch pStyle
      case "colour"
         set the backgroundColor of line 1 of field "Text" to "yellow"
         break
      case "border"
         set the borderWidth of line 1 of field "Text" to 3
         set the borderColor of line 1 of field "Text" to "red"
         set the padding of line 1 of field "Text" to 5
         break
      case "grid"
         set the hGrid of line 1 of field "Text" to true
         break
      case "selected"
         select char 3 to -3 of field "Text"
         break
   end switch
end _SetStyle

on TestPicturesOfTallParagraphs
   local tFixed, tStyle, tLine, tNear
   repeat for each item tStyle in "plain,colour,border,lines,selected"
      repeat for each item tFixed in "true,false"
         _SetText tFixed, numToChar(11)
         set the lockText of field "Text" to true
         _SetStyle tStyle
         put _Picture(kNear) into tNear
         repeat for each item tLine in _DeepLines()
            TestAssert _Named(tFixed, "the picture of line" && tLine & "," && tStyle), _Picture(tLine) is tNear
         end repeat
         if tStyle is "plain" then
            set the text of field "Text" to empty
            TestAssert _Named(tFixed, "the picture of a line is not that of an empty field"), _PictureAt(0) is not tNear
         end if
      end repeat
   end repeat
end TestPicturesOfTallParagraphs

-- The lower border is where the paragraph ends
on TestPicturesOfTheEnd
   local tFixed, tStyle, tLines, tNear
   repeat for each item tStyle in "plain,colour,border,grid"
      repeat for each item tFixed in "true,false"
         _SetText tFixed, numToChar(11)
         set the lockText of field "Text" to true
         repeat for each item tLines in "20," & _DeepLines()
            set the text of field "Text" to _Lines(tLines, numToChar(11))
            _SetStyle tStyle
            get _PictureAt(the formattedHeight of field "Text" - 200)
            if tLines is 20 then
               put it into tNear
            else
               TestAssert _Named(tFixed, "the picture of the end of" && tLines && "lines," && tStyle), it is tNear
            end if
         end repeat
      end repeat
   end repeat
end TestPicturesOfTheEnd

-- The dotted lines of a field whose lines are lower than its letters are deep
on TestPictureOfLowLines
   local tPlain
   _SetText true, return
   set the textSize of field "Text" to 90
   set the textHeight of field "Text" to 12
   set the text of field "Text" to empty
   put _PictureAt(0) into tPlain
   set the showLines of field "Text" to true
   TestAssert "the dotted lines are drawn when the lines are low", _PictureAt(0) is not tPlain
   set the showLines of field "Text" to false
end TestPictureOfLowLines

-- What is found far down is shown, with the box around it
on TestFoundInATallParagraph
   local tLine
   _SetText true, numToChar(11)
   repeat for each item tLine in _DeepLines()
      put "xyz" into char _Before(tLine) + 1 to _Before(tLine) + 3 of field "Text"
      set the scroll of field "Text" to 0
      find chars "xyz" in field "Text"
      TestAssertIs "found in line" && tLine, word 2 of the foundChunk, _Before(tLine) + 1
      TestAssert "line" && tLine && "is shown when it is found", \
            _Top(tLine) >= the scroll of field "Text" - 30 and _Top(tLine) <= the scroll of field "Text" + 300
      find empty
      put "ab " into char _Before(tLine) + 1 to _Before(tLine) + 3 of field "Text"
   end repeat
end TestFoundInATallParagraph

-- A space of more than 32,767 pixels, which scripts can set
on TestLargeSpaceAroundParagraphs
   local tSpace, tOne
   _SetText true, return
   set the text of field "Text" to _Lines(3, return)
   put the formattedHeight of field "Text" into tOne
   repeat for each item tSpace in "1000,32767,32768,40000,60000"
      set the spaceAbove of line 2 of field "Text" to tSpace
      TestAssertIs "the spaceAbove", the spaceAbove of line 2 of field "Text", tSpace
      TestAssertIs "the height with a space of" && tSpace, the formattedHeight of field "Text", tOne + tSpace
      TestAssertIs "the place of the line with a space of" && tSpace, \
            item 2 of the formattedRect of char kChars + 1 of field "Text", \
            item 2 of the formattedRect of char 1 of field "Text" + 100 + tSpace
      set the spaceAbove of line 2 of field "Text" to empty

      set the spaceBelow of line 2 of field "Text" to tSpace
      TestAssertIs "the height with a space below of" && tSpace, the formattedHeight of field "Text", tOne + tSpace
      set the spaceBelow of line 2 of field "Text" to empty
   end repeat
end TestLargeSpaceAroundParagraphs

on TestClickBelowALargeSpace
   TestSkipIfNot "ui"
   local tSpace
   _SetText true, return
   set the text of field "Text" to _Lines(3, return)
   set the lockText of field "Text" to true
   repeat for each item tSpace in "1000,32767,32768,40000,60000"
      set the spaceAbove of line 2 of field "Text" to tSpace
      set the scroll of field "Text" to tSpace
      _ClickAtLetter 1, 2
      TestAssertIs "a click at the line with a space of" && tSpace, word 2 of the clickCharChunk, kChars + 1
   end repeat
end TestClickBelowALargeSpace

-- A click puts the insertion point there, and the mouse selects from there on. (This is the
-- last of the tests: without the repair it does not end)
on TestClickBetweenTallParagraphs
   TestSkipIfNot "ui"
   local tFixed, tLine, tSpeed, tFrom
   put the dragSpeed into tSpeed
   set the dragSpeed to 0
   repeat for each item tFixed in "true,false"
      _SetText tFixed, numToChar(11)
      set the text of field "Text" to the text of field "Text" & return & the text of field "Text" & return & kLine
      repeat for each item tLine in _DeepLines(kClicks)
         _ScrollTo tLine, 0
         _ClickAtLetter 4, 2
         TestAssertIs _Named(tFixed, "the insertion point after a click with line" && tLine && "at the top"), \
               word 2 of the selectedChunk - _Before(tLine + 1), 4

         put the top of field "Text" + sHigh div 2 into tFrom
         drag from _LetterLeft(2), tFrom to _LetterLeft(4), tFrom + sHigh
         TestAssertIs _Named(tFixed, "what is selected with the mouse with line" && tLine && "at the top"), \
               word 2 of the selectedChunk - _Before(tLine) && word 4 of the selectedChunk - _Before(tLine + 1), "2 3"
      end repeat
   end repeat
   set the dragSpeed to tSpeed
end TestClickBetweenTallParagraphs
