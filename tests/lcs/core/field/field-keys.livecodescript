script "CoreFieldFieldKeys"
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
Keys and the mouse in fields: where a key puts the insertion point, what it deletes and what
it selects, in text and in lists, in the keys that most programs have and in those of Emacs
(the emacsKeyBindings). On a Mac the keys are others.

The lines of the text begin alike, so that a place above or below another does not depend
on the font.
*/

constant kField = "text"

local sTypeRate, sDragSpeed

on TestSetup
   TestSkipIfNot "ui"
   TestSkipIf "platform", "MacOS"
   -- (A phone types on its screen, and has none of these keys)
   TestSkipIf "mobile"
   create stack "FieldKeys"
   set the defaultStack to "FieldKeys"
   set the rect of stack "FieldKeys" to 20,50,420,350
   create field kField
   set the rect of field kField to 20,20,380,120
   set the textSize of field kField to 12
   set the textHeight of field kField to 20
   set the fixedLineHeight of field kField to true
   set the dontWrap of field kField to true
   set the vScrollbar of field kField to true
   put the typingRate into sTypeRate
   put the dragSpeed into sDragSpeed
   set the typingRate to 0
   set the dragSpeed to 0
   set the emacsKeyBindings to true
   put TheText() into field kField
end TestSetup

on TestTeardown
   set the emacsKeyBindings to false
   if sTypeRate is not empty then
      set the typingRate to sTypeRate
      set the dragSpeed to sDragSpeed
   end if
   if there is a stack "FieldKeys" then
      delete stack "FieldKeys"
   end if
end TestTeardown

-- The lines end after 19, 24, 25, 35, 37, 39, 41, 43 and 45 characters
private function TheText
   return "aaaa bbbb cccc dddd" & return & "aaaa" & return & return & "aaaa bbbb" & return & \
         "a" & return & "b" & return & "c" & return & "d" & return & "e"
end TheText

-- pWith has a letter for each key that is down: s is shift, c is control and o is option
private command Press pKey, pWith
   switch pWith
      case empty
         type pKey
         break
      case "c"
         type pKey with controlKey
         break
      case "o"
         type pKey with optionKey
         break
      case "co"
         type pKey with controlKey, optionKey
         break
      case "s"
         type pKey with shiftKey
         break
      case "cs"
         type pKey with controlKey, shiftKey
         break
      case "cos"
         type pKey with controlKey, optionKey, shiftKey
         break
      default
         throw "no such keys:" && pWith
   end switch
end Press

-- What is selected, as the numbers of characters that come before its start and its end. One
-- number is the insertion point
private function SelectedPlace
   local tFrom, tTo
   if the selectedChunk is empty then
      return "nothing"
   end if
   put word 2 of the selectedChunk - 1 into tFrom
   put word 4 of the selectedChunk into tTo
   if tFrom is tTo then
      return tTo
   end if
   return tFrom & "-" & tTo
end SelectedPlace

-- For each line of pCases: the keys, those that are down meanwhile, where the insertion point
-- is at first, and where it is after each key
private command CheckMoves pCases
   local tCase, tKey, tPlaces
   set the defaultStack to "FieldKeys"
   repeat for each line tCase in pCases
      select after char (item 3 of tCase) of field kField
      if item 3 of tCase is 0 then
         select before field kField
      end if
      put empty into tPlaces
      repeat for each char tKey in item 1 of tCase
         Press tKey, item 2 of tCase
         put SelectedPlace() & space after tPlaces
      end repeat
      TestAssertIs "keys" && item 1 to 3 of tCase, word 1 to -1 of tPlaces, item 4 of tCase
   end repeat
   TestAssertIs "the text is as it was", field kField, TheText()
end CheckMoves

on TestKeysMoveTheInsertionPoint
   -- characters, and from line to line
   CheckMoves "b,c,7,6" & return & "bbb,c,21,20 19 18" & return & "b,c,0,0" & return & \
         "f,c,7,8" & return & "fff,c,18,19 20 21" & return & "f,c,45,45"
   -- words
   CheckMoves "bbb,co,7,5 0 0" & return & "bb,co,20,19 15" & return & "ff,co,7,9 14" & return & "ff,co,19,20 24"
   -- lines and paragraphs, which are the same here
   CheckMoves "a,c,7,0" & return & "a,c,33,26" & return & "e,c,7,19" & return & "e,c,33,35" & return & \
         "[,c,23,20" & return & "],c,23,24" & return & "aa,co,23,20 0" & return & "ee,co,7,19 24" & return & \
         "[,o,33,26" & return & "],o,33,35"
   -- sentences, each of which is a line here, too
   CheckMoves "aa,o,33,26 25" & return & "a,o,7,0" & return & "ee,o,21,24 25" & return & "e,o,45,45"
   -- up and down, which goes on below where it began
   CheckMoves "nnn,c,7,24 25 33" & return & "ppp,c,33,25 24 7" & return & "n,c,23,25" & return & "p,c,23,3" & return & \
         "p,c,7,0" & return & "n,c,45,45"
   -- all of it
   CheckMoves "[],co,23,0 45" & return & "v,co,33,0"
end TestKeysMoveTheInsertionPoint

-- The line that the insertion point is in
private function LineOfIt
   return word 2 of the selectedLine
end LineOfIt

on TestKeysMoveByPages
   local tLine
   set the defaultStack to "FieldKeys"
   repeat with tLine = 1 to 60
      put "line" && tLine into line tLine of field kField
   end repeat
   select before field kField
   Press "v", "c"
   put LineOfIt() into tLine
   TestAssert "a page down", tLine >= 3 and tLine <= 7
   Press "v", "c"
   TestAssert "and another", LineOfIt() > tLine
   TestAssert "which is seen", the scroll of field kField > 0
   Press "v", "o"
   Press "v", "o"
   TestAssertIs "and back", LineOfIt(), 1

   -- the line in the middle of the field
   select before line 30 of field kField
   set the scroll of field kField to 24 * 20
   Press "l", "c"
   TestAssert "the line is in the middle", abs(the scroll of field kField - (29 * 20 - 50)) <= 20
   TestAssertIs "and is where the insertion point is", LineOfIt(), 30
end TestKeysMoveByPages

on TestKeysSelect
   CheckMoves "fff,cs,7,7-8 7-9 7-10" & return & "bbb,cs,7,6-7 5-7 4-7" & return & "fbb,cs,7,7-8 7 6-7"
   -- over the end of a line, to and fro
   CheckMoves "fff,cs,18,18-19 18-20 18-21" & return & "bbb,cs,21,20-21 19-21 18-21" & return & \
         "ffbbb,cs,19,19-20 19-21 19-20 19 18-19"
   -- by words
   CheckMoves "ff,cos,7,7-9 7-14" & return & "bb,cos,7,5-7 0-7" & return & "bb,cos,22,20-22 19-22"
   -- to the ends of lines and of paragraphs
   CheckMoves "e,cs,7,7-19" & return & "a,cs,7,0-7" & return & "ae,cs,23,20-23 20-24" & return & "ea,cs,23,23-24 20-24" & return & \
         "aa,cos,23,20-23 0-23" & return & "ee,cos,7,7-19 7-24"
   -- over whole lines, and back over the place where it began
   CheckMoves "nnn,cs,7,7-24 7-25 7-33" & return & "ppp,cs,33,25-33 24-33 7-33" & return & \
         "nnppp,cs,7,7-24 7-25 7-24 7 0-7" & return & "ppnn,cs,23,3-23 0-23 20-23 23-25"
   CheckMoves "[],cos,23,0-23 23-45"
end TestKeysSelect

-- A key without shift goes on from what is selected
on TestKeysWithASelection
   set the defaultStack to "FieldKeys"
   select char 4 to 8 of field kField
   Press "b", "c"
   TestAssertIs "to the left is its start", SelectedPlace(), 3
   select char 4 to 8 of field kField
   Press "f", "c"
   TestAssertIs "to the right is its end", SelectedPlace(), 8
   select char 4 to 30 of field kField
   Press "b", "c"
   TestAssertIs "the start of some lines", SelectedPlace(), 3
   select char 4 to 30 of field kField
   Press "f", "c"
   TestAssertIs "the end of them", SelectedPlace(), 30
   select char 4 to 30 of field kField
   Press "e", "c"
   TestAssertIs "another key goes on from one of them", SelectedPlace() is among the items of "19,35", true
end TestKeysWithASelection

private command CheckDeletes pCases
   local tCase, tKey
   repeat for each line tCase in pCases
      put TheText() into field kField
      select after char (item 3 of tCase) of field kField
      Press item 1 of tCase, item 2 of tCase
      TestAssertIs "what the keys" && item 1 to 3 of tCase && "leave", line 1 to 2 of field kField, \
            replaceText(item 4 of tCase, "/", return)
      TestAssertIs "and where", SelectedPlace(), item 5 of tCase
   end repeat
end CheckDeletes

on TestKeysDelete
   set the defaultStack to "FieldKeys"
   -- the character after the insertion point, and the one before it
   CheckDeletes "d,c,7,aaaa bbb cccc dddd/aaaa,7" & return & "d,c,19,aaaa bbbb cccc ddddaaaa/,19" & return & \
         "h,c,6,aaaa bbb cccc dddd/aaaa,5" & return & "h,c,20,aaaa bbbb cccc ddddaaaa/,19"
   -- the word
   CheckDeletes "d,o,7,aaaa bb cccc dddd/aaaa,7" & return & "d,o,9,aaaa bbbb dddd/aaaa,9" & return & \
         "d,o,19,aaaa bbbb cccc ddddaaaa/,19" & return & "h,co,7,aaaa bb cccc dddd/aaaa,5" & return & \
         "h,co,10,aaaa cccc dddd/aaaa,5" & return & "h,co,20,aaaa bbbb cccc ddddaaaa/,19"
   -- nothing at the ends of the text
   CheckDeletes "h,co,0,aaaa bbbb cccc dddd/aaaa,0"
   select after field kField
   Press "d", "o"
   TestAssertIs "nothing after it", field kField, TheText()

   -- and nothing of a field that is locked
   set the lockText of field kField to true
   set the traversalOn of field kField to true
   CheckDeletes "d,c,7,aaaa bbbb cccc dddd/aaaa,7" & return & "h,c,7,aaaa bbbb cccc dddd/aaaa,7"
end TestKeysDelete

-- The keys that other programs have
on TestKeysOfMostPrograms
   local tDelete
   set the defaultStack to "FieldKeys"
   set the emacsKeyBindings to false
   select after char 7 of field kField
   Press "a", "c"
   TestAssertIs "all is selected", SelectedPlace(), "0-45"
   select after char 7 of field kField
   Press numToChar(8), "c"
   TestAssertIs "the word before", line 1 of field kField, "aaaa bb cccc dddd"
   Press numToChar(8), "o"
   TestAssertIs "is there again", line 1 of field kField, "aaaa bbbb cccc dddd"
   put numToCodepoint(255) into tDelete
   select after char 7 of field kField
   Press tDelete
   TestAssertIs "the character after", line 1 of field kField, "aaaa bbb cccc dddd"
   Press "z", "c"
   TestAssertIs "is there again, too", line 1 of field kField, "aaaa bbbb cccc dddd"
   select after char 7 of field kField
   Press tDelete, "c"
   TestAssertIs "the rest of the word", line 1 of field kField, "aaaa bb cccc dddd"
end TestKeysOfMostPrograms

on TestKeysCutAndPaste
   set the defaultStack to "FieldKeys"
   set the emacsKeyBindings to false
   select char 6 to 9 of field kField
   Press "x", "c"
   TestAssertIs "what is cut", line 1 of field kField, "aaaa  cccc dddd"
   TestAssertIs "is kept", the clipboardData["text"], "bbbb"
   select after field kField
   Press "v", "c"
   TestAssertIs "and pasted", the last line of field kField, "ebbbb"
   select line 4 of field kField
   Press "c", "c"
   TestAssertIs "what is copied", the clipboardData["text"], "aaaa bbbb"
   TestAssertIs "stays", line 4 of field kField, "aaaa bbbb"
   set the emacsKeyBindings to true
   select before field kField
   Press "y", "c"
   TestAssertIs "and is pasted with the other key", line 1 of field kField, "aaaa bbbbaaaa  cccc dddd"

   -- a field that is locked gives its text, and takes none
   put TheText() into field kField
   set the lockText of field kField to true
   set the traversalOn of field kField to true
   set the emacsKeyBindings to false
   select char 6 to 9 of field kField
   Press "x", "c"
   Press "v", "c"
   TestAssertIs "a field that is locked", field kField, TheText()
end TestKeysCutAndPaste

-- Two fields, and keys that go from one to the other
on TestKeysGoToTheNextField
   set the defaultStack to "FieldKeys"
   create field "other"
   set the rect of field "other" to 20,140,380,180
   select after char 7 of field kField
   Press return, "c"
   TestAssertIs "the next", the short name of the focusedObject, "other"
   Press return, "co"
   TestAssertIs "and the next, which is the first", the short name of the focusedObject, kField
   TestAssertIs "none of them got a return", field kField & field "other", TheText()
end TestKeysGoToTheNextField

private function PlaceOf pChar
   local tRect
   put the formattedRect of char pChar of field kField into tRect
   return (item 1 of tRect + 1), (item 2 of tRect + 8)
end PlaceOf

-- Selecting from before one character to before another, both ways, with a drag and with a
-- click with the shift key
on TestMouseSelects
   local tCase, tWith, tExpected, tFrom, tTo
   set the defaultStack to "FieldKeys"
   repeat for each item tCase in "3-9,3-21,3-30,21-30"
      put replaceText(tCase, "-.*", empty) into tFrom
      put replaceText(tCase, ".*-", empty) into tTo
      put tFrom - 1 & "-" & tTo - 1 into tExpected
      repeat for each item tWith in "drag,drag back,shift,shift back"
         select empty
         switch tWith
            case "drag"
               drag from PlaceOf(tFrom) to PlaceOf(tTo)
               break
            case "drag back"
               drag from PlaceOf(tTo) to PlaceOf(tFrom)
               break
            case "shift"
               click at PlaceOf(tFrom)
               click at PlaceOf(tTo) with shiftKey
               break
            case "shift back"
               click at PlaceOf(tTo)
               click at PlaceOf(tFrom) with shiftKey
               break
         end switch
         TestAssertIs tWith && "from and to" && tCase, SelectedPlace(), tExpected
      end repeat
   end repeat

   -- once more with the shift key moves the end that is nearer
   select empty
   click at PlaceOf(21)
   click at PlaceOf(30) with shiftKey
   click at PlaceOf(28) with shiftKey
   TestAssertIs "less of it", SelectedPlace(), "20-27"
   click at PlaceOf(3) with shiftKey
   TestAssertIs "more of it before", SelectedPlace(), "2-27"
   click at PlaceOf(6) with shiftKey
   TestAssertIs "less of that", SelectedPlace(), "5-27"
   click at PlaceOf(30) with shiftKey
   TestAssertIs "and more after it", SelectedPlace(), "5-29"
end TestMouseSelects

private command ListClick pLine, pWith
   local tPlace
   put the left of field kField + 10, the top of field kField + 15 + 20 * (pLine - 1) into tPlace
   if pWith is "shift" then
      click at tPlace with shiftKey
   else if pWith is "control" then
      click at tPlace with controlKey
   else
      click at tPlace
   end if
end ListClick

private command ListDrag pFrom, pTo
   drag from the left of field kField + 10, the top of field kField + 15 + 20 * (pFrom - 1) to \
         the left of field kField + 10, the top of field kField + 15 + 20 * (pTo - 1)
end ListDrag

private command MakeList
   set the defaultStack to "FieldKeys"
   put "one,two,three,four,five,six,seven,eight,nine" into field kField
   replace comma with return in field kField
   set the lockText of field kField to true
   set the listBehavior of field kField to true
   set the traversalOn of field kField to true
end MakeList

on TestKeysInLists
   local tCase
   MakeList
   repeat for each line tCase in "n,4" & return & "f,4" & return & "p,2" & return & "b,2" & return & "e,3" & return & "a,3"
      set the hilitedLines of field kField to 3
      focus on field kField
      Press item 1 of tCase, "c"
      TestAssertIs "the key" && item 1 of tCase, the hilitedLines of field kField, item 2 of tCase
   end repeat
   set the hilitedLines of field kField to 1
   focus on field kField
   Press "p", "c"
   TestAssertIs "up from the first", the hilitedLines of field kField, 1
   Press "v", "c"
   TestAssert "a page down", the hilitedLines of field kField > 2
   Press "v", "o"
   TestAssertIs "and up", the hilitedLines of field kField, 1
end TestKeysInLists

on TestMouseInLists
   MakeList
   ListClick 2
   TestAssertIs "a click", the hilitedLines of field kField, 2
   ListDrag 2, 4
   TestAssertIs "a drag takes the last", the hilitedLines of field kField, 4
   ListClick 2, "shift"
   TestAssertIs "and so does a click with shift", the hilitedLines of field kField, 2

   set the multipleHilites of field kField to true
   ListDrag 2, 4
   TestAssertIs "a drag over more than one", the hilitedLines of field kField, "2,3,4"
   ListClick 1
   ListDrag 4, 2
   TestAssertIs "and up", the hilitedLines of field kField, "2,3,4"
   ListClick 2
   ListClick 4, "shift"
   TestAssertIs "shift", the hilitedLines of field kField, "2,3,4"
   ListClick 2, "control"
   TestAssertIs "control without gaps", the hilitedLines of field kField, 2

   set the noncontiguousHilites of field kField to true
   ListClick 4
   ListClick 2, "control"
   TestAssertIs "control with gaps", the hilitedLines of field kField, "2,4"
   ListClick 4, "control"
   TestAssertIs "again takes it away", the hilitedLines of field kField, 2
   set the toggleHilites of field kField to true
   ListClick 4
   TestAssertIs "without a key", the hilitedLines of field kField, "2,4"
   ListClick 2
   TestAssertIs "and away", the hilitedLines of field kField, 4
end TestMouseInLists

-- Hebrew is read from the right: the keys go to the left and to the right of what is seen
-- (the characters are 1 to 3 "ab ", 4 to 6 alef bet gimel, 7 to 9 " cd" and 10 to 12 " ef")
on TestKeysInTextToTheLeft
   set the defaultStack to "FieldKeys"
   put "ab " & numToCodepoint(1488) & numToCodepoint(1489) & numToCodepoint(1490) & " cd ef" into field kField
   set the textStyle of char 10 to 12 of field kField to "bold"
   -- (On Windows they go by the order of the text, unless a field asks for the other)
   set the cursorMovement of field kField to "visual"
   CheckPlaces "f", 0, "1 2 3 5 4 3 7 8 9 10 11 12 12"
   CheckPlaces "b", 12, "11 10 9 8 7 6 4 5 6 2 1 0 0"
end TestKeysInTextToTheLeft

private command CheckPlaces pKey, pFrom, pPlaces
   local tPlaces
   if pFrom is 0 then
      select before field kField
   else
      select after char pFrom of field kField
   end if
   repeat the number of words of pPlaces times
      Press pKey, "c"
      put SelectedPlace() & space after tPlaces
   end repeat
   TestAssertIs "where the key" && pKey && "goes", word 1 to -1 of tPlaces, pPlaces
end CheckPlaces
