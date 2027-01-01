script "CoreFieldScrollbarDrag"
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

-- scrollbarDrag is sent to a field or a group that scrolls, also when its text,
-- its size or what is selected in it changes. It comes when the engine is done
-- with that, so a handler of it can do anything: delete the field, close the
-- stack, go to another card, or change the text again. The engine was in the
-- middle of the change, and most of these ended it. (0.2.9 for Linux)

local sHandler, sScrolled

constant kWays = "lines replaced,characters replaced,lines deleted,lines deleted twice,html for some lines,styled text for some lines,smaller text,some smaller lines,hidden lines,a larger field,wrapped lines,no scrollbar,other margins,no fixed line height,a grid and no border,shared text,narrower scrollbars,characters selected,the caret in the first line,all of it selected,something found,a line hilited,typing at the end,a return at the end,a drag to select,the focus with autoTab,smaller text for the card,smaller text for the stack,smaller text for its group,many of its properties"

-- What makes the field scroll
private command _Change pWay
   local tProps
   switch pWay
      case "lines replaced"
         put "x" into line 2 to 5 of field "Text"
         break
      case "characters replaced"
         put "x" into char 3 to 60 of field "Text"
         break
      case "lines deleted"
         delete line 2 to 5 of field "Text"
         break
      case "lines deleted twice"
         delete line 1 to 2 of field "Text" and line 1 to 2 of field "Text"
         break
      case "html for some lines"
         set the htmlText of line 2 to 5 of field "Text" to "<p>x</p>"
         break
      case "styled text for some lines"
         set the styledText of line 2 to 5 of field "Text" to the styledText of line 1 of field "Text"
         break
      case "smaller text"
         set the textSize of field "Text" to 6
         break
      case "some smaller lines"
         set the textSize of line 2 to 5 of field "Text" to 4
         break
      case "hidden lines"
         set the hidden of line 1 to 3 of field "Text" to true
         break
      case "a larger field"
         set the rect of field "Text" to 10,10,400,400
         break
      case "wrapped lines"
         set the dontWrap of field "Text" to false
         break
      case "no scrollbar"
         set the vScrollbar of field "Text" to false
         break
      case "other margins"
         set the margins of field "Text" to 1
         break
      case "no fixed line height"
         set the textHeight of field "Text" to 4
         set the fixedLineHeight of field "Text" to false
         set the fixedLineHeight of field "Text" to true
         break
      case "a grid and no border"
         set the vGrid of field "Text" to true
         set the tabStops of field "Text" to "5,5"
         set the borderWidth of field "Text" to 0
         set the borderWidth of field "Text" to 10
         break
      case "shared text"
         set the sharedText of field "Text" to true
         set the sharedText of field "Text" to false
         break
      case "narrower scrollbars"
         set the hScrollbar of field "Text" to false
         set the scrollbarWidth of field "Text" to 5
         set the hScrollbar of field "Text" to true
         set the scrollbarWidth of field "Text" to 25
         break
      case "characters selected"
         select char 2 to 5 of field "Text"
         break
      case "the caret in the first line"
         select before line 1 of field "Text"
         break
      case "all of it selected"
         select text of field "Text"
         break
      case "something found"
         find "two"
         break
      case "a line hilited"
         set the listBehavior of field "Text" to true
         set the hilitedLine of field "Text" to 1
         break
      case "typing at the end"
         type "abc"
         break
      case "a return at the end"
         type return
         break
      case "a drag to select"
         drag from 20,20 to 20,200
         break
      case "the focus with autoTab"
         focus on field "Text"
         break
      case "smaller text for the card"
         set the textSize of card 1 to 4
         break
      case "smaller text for the stack"
         set the textSize of stack "Scrolled" to 4
         break
      case "smaller text for its group"
         set the textSize of group "Group" to 4
         break
      case "many of its properties"
         put the properties of field "Text" into tProps
         put "x" into tProps["text"]
         put 0 into tProps["scroll"]
         put 5 into tProps["textSize"]
         put "1,1,50,50" into tProps["rect"]
         set the properties of field "Text" to tProps
         break
   end switch
end _Change

private command _Make pWay, pHandler
   create stack "Scrolled"
   set the defaultStack to "Scrolled"
   go stack "Scrolled"
   create field "Text"
   set the vScrollbar of field "Text" to true
   set the hScrollbar of field "Text" to true
   set the dontWrap of field "Text" to true
   set the rect of field "Text" to 10,10,60,50
   set the text of field "Text" to "one two" & return & "three four" & return & "five six" & return & \
         "seven eight nine ten eleven twelve" & return & "thirteen fourteen fifteen sixteen"
   create button "Other"
   create card
   go card 1

   -- (What the change needs before it)
   if pWay ends with "at the end" then
      select after field "Text"
      set the scroll of field "Text" to 0
   else
      set the scroll of field "Text" to 60
      set the hScroll of field "Text" to 100
   end if
   if pWay contains "autoTab" then
      set the autoTab of field "Text" to true
      create field "Second"
      focus on field "Second"
   end if
   if pWay contains "group" then
      group field "Text" and button "Other"
      set the name of last group to "Group"
   end if

   put pHandler into sHandler
   put empty into sScrolled
   set the script of stack "Scrolled" to \
         "on scrollbarDrag pWhere" & return & \
         "   dispatch" && quote & "FieldScrolled" & quote && "to stack" && quote & the short name of me & quote && "with pWhere" & return & \
         "end scrollbarDrag"
end _Make

-- The handler does something the first time
on FieldScrolled pWhere
   put pWhere & comma after sScrolled
   if sScrolled is pWhere & comma then
      set the defaultStack to "Scrolled"
      do sHandler
   end if
end FieldScrolled

-- (What a change does after its first statement may not find the field any more)
private command _Scroll pWay, pHandler
   local tError
   _Make pWay, pHandler
   try
      _Change pWay
   catch tError
   end try
   TestAssert pWay & ": the field scrolls", sScrolled is not empty
end _Scroll

private command _Remove
   set the defaultStack to the short name of me
   if there is a stack "Scrolled" then
      delete stack "Scrolled"
   end if
end _Remove

on TestTeardown
   if there is a stack "Scrolled" then
      delete stack "Scrolled"
   end if
end TestTeardown

on TestScrollbarDragDeletesTheField
   TestSkipIfNot "wait"
   local tWay
   repeat for each item tWay in kWays
      _Scroll tWay, "delete field" && quote & "Text" & quote && "of stack" && quote & "Scrolled" & quote
      TestAssert "   and can be deleted then", there is no field "Text" of card 1 of stack "Scrolled"
      _Remove
   end repeat
end TestScrollbarDragDeletesTheField

on TestScrollbarDragDeletesTheCard
   TestSkipIfNot "wait"
   local tWay
   repeat for each item tWay in kWays
      _Scroll tWay, "delete card 1 of stack" && quote & "Scrolled" & quote
      TestAssertIs "   and its card can be deleted then", the number of cards of stack "Scrolled", 1
      _Remove
   end repeat
end TestScrollbarDragDeletesTheCard

on TestScrollbarDragClosesTheStack
   TestSkipIfNot "wait"
   local tWay
   repeat for each item tWay in kWays
      _Scroll tWay, "close stack" && quote & "Scrolled" & quote
      TestAssert "   and its stack can be closed then", "Scrolled" is not among the lines of the openStacks
      TestAssert "   and still has it", there is a field "Text" of card 1 of stack "Scrolled"
      _Remove
   end repeat
end TestScrollbarDragClosesTheStack

on TestScrollbarDragGoesToAnotherCard
   TestSkipIfNot "wait"
   local tWay
   repeat for each item tWay in kWays
      _Scroll tWay, "go card 2 of stack" && quote & "Scrolled" & quote
      TestAssertIs "   and its card can be left then", the number of this card of stack "Scrolled", 2
      TestAssert "   and still has it", there is a field "Text" of card 1 of stack "Scrolled"
      _Remove
   end repeat
end TestScrollbarDragGoesToAnotherCard

-- (The field was then searched for the paragraph where the selection had begun, for
-- ever, when it was the mouse that selected. So it was when "send in" set the
-- htmlText while somebody did that)
on TestScrollbarDragChangesTheText
   TestSkipIfNot "wait"
   local tWay, tWhat, tCase
   repeat for each line tWhat in \
         "set the text of field 'Text' to 'a b'" & return & \
         "put empty into field 'Text'" & return & \
         "set the htmlText of field 'Text' to '<p>a</p><p>b</p>'" & return & \
         "set the rtfText of field 'Text' to the rtfText of field 'Text'" & return & \
         "put return & 'a' & return & 'b' after field 'Text'" & return & \
         "set the textSize of field 'Text' to 20" & return & \
         "select char 3 to 20 of field 'Text'"
      replace "'" with quote in tWhat
      repeat for each item tWay in kWays
         add 1 to tCase
         if not TestTakesCase(tCase, 11) then
            next repeat
         end if
         _Scroll tWay, tWhat
         TestAssert "   and does so with" && tWhat && "then", there is a field "Text" of card 1 of stack "Scrolled"
         _Remove
      end repeat
   end repeat
end TestScrollbarDragChangesTheText

on TestScrollbarDragTakesTheScrollbarsAway
   TestSkipIfNot "wait"
   local tWay
   repeat for each item tWay in kWays
      _Scroll tWay, "set the vScrollbar of field" && quote & "Text" & quote && "to false" & return & \
            "set the hScrollbar of field" && quote & "Text" & quote && "to false"
      TestAssert "   and can lose its scrollbars then", there is a field "Text" of card 1 of stack "Scrolled"
      _Remove
   end repeat
end TestScrollbarDragTakesTheScrollbarsAway

-- What a script that only looks gets is what it got before: the same messages, in
-- the same order among the others. The field has scrolled as far as it does by then

private command _MakeSteps
   local i, tText, tName, tScript
   create stack "Scrolled"
   set the defaultStack to "Scrolled"
   go stack "Scrolled"
   create field "Text"
   set the vScrollbar of field "Text" to true
   set the dontWrap of field "Text" to true
   set the fixedLineHeight of field "Text" to true
   set the textSize of field "Text" to 12
   set the textHeight of field "Text" to 20
   set the rect of field "Text" to 10,10,210,110
   repeat with i = 1 to 40
      put "line" && i & return after tText
   end repeat
   delete char -1 of tText
   set the text of field "Text" to tText
   repeat for each item tName in "keyDown,returnInField,openField,undoChanged,textChanged,selectionChanged"
      put "on" && tName & return & \
            "   dispatch" && quote & "StepDone" & quote && "to stack" && quote & the short name of me & quote && "with" && quote & tName & quote & return & \
            "   pass" && tName & return & \
            "end" && tName & return after tScript
   end repeat
   put "on scrollbarDrag pWhere" & return & \
         "   dispatch" && quote & "StepDone" & quote && "to stack" && quote & the short name of me & quote && "with" && quote & "scrollbarDrag" & quote & ", pWhere, the vScroll of the target" & return & \
         "end scrollbarDrag" & return after tScript
   set the script of stack "Scrolled" to tScript
   set the scroll of field "Text" to 700
   put empty into sScrolled
end _MakeSteps

local sWhere, sScroll

on StepDone pName, pWhere, pScroll
   put pName & comma after sScrolled
   if pName is "scrollbarDrag" then
      put pWhere into sWhere
      put pScroll & comma after sScroll
   end if
end StepDone

private command _TestSteps pWhat, pMessages
   delete char -1 of sScrolled
   TestAssertIs pWhat && "sends scrollbarDrag among the others as it did", sScrolled, pMessages
   TestAssertIs "   and the last one says where the field is", sWhere, the vScroll of field "Text" of stack "Scrolled"
   TestAssertIs "   which is where every handler finds it", sScroll, \
         replaceText(sScroll, "[0-9]+", the vScroll of field "Text" of stack "Scrolled")
   put empty into sScroll
   _Remove
end _TestSteps

on TestScrollbarDragIsSentAsBefore
   TestSkipIfNot "wait"
   _MakeSteps
   select after line 1 of field "Text"
   set the scroll of field "Text" to 700
   put empty into sScrolled
   put empty into sScroll
   type "x"
   _TestSteps "typing", "keyDown,scrollbarDrag,scrollbarDrag,undoChanged,textChanged"

   _MakeSteps
   select after line 1 of field "Text"
   set the scroll of field "Text" to 700
   put empty into sScrolled
   put empty into sScroll
   type return
   _TestSteps "a return", "returnInField,scrollbarDrag,scrollbarDrag,undoChanged,textChanged"

   _MakeSteps
   put empty into sScroll
   select line 2 of field "Text"
   _TestSteps "selecting text", "openField,scrollbarDrag,scrollbarDrag"

   _MakeSteps
   put empty into sScroll
   put "x" into line 3 to 37 of field "Text"
   _TestSteps "putting text into lines", "scrollbarDrag"

   _MakeSteps
   put empty into sScroll
   delete line 10 to 20 of field "Text"
   _TestSteps "deleting lines", "scrollbarDrag"
end TestScrollbarDragIsSentAsBefore

-- What the handler itself scrolls comes at once, before the next one for its field
on TestScrollbarDragOfWhatItsHandlerScrolls
   TestSkipIfNot "wait"
   local tWay
   repeat for each item tWay in "set the scroll of field 'Text' to 0,put 'x' into line 2 to 40 of field 'Text',select before line 1 of field 'Text',delete line 3 to 39 of field 'Text'"
      replace "'" with quote in tWay
      _MakeSteps
      clone field "Text"
      set the name of it to "Second"
      set the script of field "Text" to "on scrollbarDrag" & return & \
            "   dispatch" && quote & "StepDone" & quote && "to stack" && quote & the short name of me & quote && "with" && quote & "Text" & quote & return & \
            "   set the scroll of field" && quote & "Second" & quote && "to 1 + the scroll of field" && quote & "Second" & quote & return & \
            "   dispatch" && quote & "StepDone" & quote && "to stack" && quote & the short name of me & quote && "with" && quote & "done" & quote & return & \
            "end scrollbarDrag"
      set the script of field "Second" to "on scrollbarDrag" & return & \
            "   dispatch" && quote & "StepDone" & quote && "to stack" && quote & the short name of me & quote && "with" && quote & "Second" & quote & return & \
            "end scrollbarDrag"
      set the script of stack "Scrolled" to empty
      put empty into sScrolled
      do tWay
      TestAssert "a handler that scrolls another field gets that done first:" && tWay, \
            sScrolled is not empty and replaceText(sScrolled, "Text,Second,done,", empty) is empty
      _Remove
   end repeat
end TestScrollbarDragOfWhatItsHandlerScrolls

on TestScrollbarDragIsNotSentLater
   TestSkipIfNot "wait"
   local tWay
   repeat for each item tWay in "set the scroll of field 'Text' to 0,put 'x' into line 2 to 40 of field 'Text',select before line 1 of field 'Text',delete line 3 to 39 of field 'Text'"
      replace "'" with quote in tWay
      _MakeSteps
      lock messages
      do tWay
      unlock messages
      wait 0 milliseconds with messages
      select empty
      TestAssert "it does not come when messages are locked:" && tWay, "scrollbarDrag" is not among the items of sScrolled
      _Remove
   end repeat
end TestScrollbarDragIsNotSentLater

-- An error in the handler is one of the script that sets the scroll, as before, and
-- of nobody when the field scrolls for another reason
private command _SetTheScroll
   set the scroll of field "Text" to 0
end _SetTheScroll

private command _PutText
   put "x" into line 2 to 40 of field "Text"
end _PutText

on TestScrollbarDragError
   TestSkipIfNot "wait"
   local tError
   _MakeSteps
   set the script of stack "Scrolled" to "on scrollbarDrag" & return & \
         "   get" && quote & "a" & quote && "+ 1" & return & \
         "end scrollbarDrag"
   try
      _SetTheScroll
   catch tError
   end try
   TestAssert "an error of the handler reaches the script that sets the scroll", tError is not empty
   put empty into tError
   lock messages
   set the scroll of field "Text" to 700
   unlock messages
   try
      _PutText
   catch tError
   end try
   TestAssert "and not the one that puts text", tError is empty
   TestAssertIs "which has done so", the text of field "Text", "line 1" & return & "x"
   _Remove
end TestScrollbarDragError

-- The field scrolls back to where the text comes back, and is gone then
on TestScrollbarDragOfUndoDeletesTheField
   TestSkipIfNot "wait"
   local tWhat
   repeat for each item tWhat in "char 1 to 3 of line 2,line 2 to 3"
      _MakeSteps
      do "select" && tWhat && "of field" && quote & "Text" & quote
      delete
      set the scroll of field "Text" to 700
      set the script of stack "Scrolled" to "on scrollbarDrag" & return & \
            "   delete field" && quote & "Text" & quote & return & \
            "end scrollbarDrag"
      undo
      TestAssert "the field can be deleted as it scrolls to what is undone:" && tWhat, there is no field "Text"
      undo
      TestAssert "   and stays so", there is no field "Text"
      _Remove
   end repeat
end TestScrollbarDragOfUndoDeletesTheField

-- The text of the field shows an image, so it scrolls when that gets smaller. The handler
-- deletes the image, and what had changed it went on with it, when its memory had been given
-- back

local sImage

constant kImageWays = "height,rect,properties,angle,crop,image data,hidden,in a group,on another card,frames,cloned"

-- (Two frames of eight pixels by eight)
constant kFrames = "R0lGODlhCAAIAIAAAAAAAP///yH/C05FVFNDQVBFMi4wAwEAAAAh+QQACgAAACwAAAAACAAIAAACB4SPqcvtXQAAIfkEAAoAAAAsAAAAAAgACAAAAgeEj6nL7V0AADs="

private command _ChangeImage pWay
   local tProps
   switch pWay
      case "height"
         set the height of image "Picture" to 20
         break
      case "rect"
         set the rect of image "Picture" to 250,10,280,30
         break
      case "properties"
         put the properties of image "Picture" into tProps
         put "250,10,280,30" into tProps["rect"]
         set the properties of image "Picture" to tProps
         break
      case "angle"
         set the lockLoc of image "Picture" to false
         set the angle of image "Picture" to 90
         break
      case "crop"
         crop image "Picture" to 260,20,290,40
         break
      case "image data"
         set the height of image "Picture" to 20
         set the imageData of image "Picture" to numToByte(100)
         break
      case "hidden"
         hide image "Picture"
         set the height of image "Picture" to 20
         break
      case "in a group"
         group image "Picture" and button "Other"
         set the height of image "Picture" to 20
         break
      case "on another card"
         set the height of image "Picture" of card 2 to 20
         break
      case "frames"
         set the text of image "Picture" to base64Decode(kFrames)
         set the repeatCount of image "Picture" to 1
         break
      case "cloned"
         clone image "Picture"
         set the height of image "Picture" to 20
         break
   end switch
end _ChangeImage

private command _MakeWithImage pWay, pHandler
   create stack "Scrolled"
   set the defaultStack to "Scrolled"
   go stack "Scrolled"
   create button "Other"
   create card
   if pWay is not "on another card" then
      go card 1
   end if
   create image "Picture"
   if pWay is not "frames" then
      set the lockLoc of image "Picture" to true
   end if
   set the rect of image "Picture" to 250,10,350,210
   set the imageData of image "Picture" to numToByte(200)
   put the id of image "Picture" into sImage
   go card 1
   create field "Text"
   set the rect of field "Text" to 10,10,210,110
   set the vScrollbar of field "Text" to true
   set the fixedLineHeight of field "Text" to false
   set the text of field "Text" to "one" & return & "a picture" & return & "two"
   set the imageSource of char 2 of line 2 of field "Text" to sImage
   set the vScroll of field "Text" to 120
   TestAssertIs "the image is high enough for the field to scroll by:", the vScroll of field "Text", 120
   put pHandler into sHandler
   put empty into sScrolled
   set the script of stack "Scrolled" to \
         "on scrollbarDrag pWhere" & return & \
         "   dispatch" && quote & "FieldScrolled" & quote && "to stack" && quote & the short name of me & quote && "with pWhere" & return & \
         "end scrollbarDrag"
end _MakeWithImage

private function _CardOfImage pWay
   if pWay is "on another card" then
      return 2
   end if
   return 1
end _CardOfImage

-- (What a change does after its first statement may not find the image any more)
private command _ScrollByImage pWay, pHandler
   local tError
   replace "'" with quote in pHandler
   _MakeWithImage pWay, pHandler
   try
      _ChangeImage pWay
   catch tError
   end try
   TestAssert "   and does so because of its" && pWay, sScrolled is not empty
   if there is a stack "Scrolled" then
      set the defaultStack to "Scrolled"
   end if
end _ScrollByImage

on TestScrollbarDragDeletesAnImageOfTheText
   TestSkipIfNot "wait"
   local tWay
   repeat for each item tWay in kImageWays
      _ScrollByImage tWay, "delete image 'Picture' of card" && _CardOfImage(tWay)
      TestAssert "   and the image can be deleted then", there is no image id sImage of card _CardOfImage(tWay)
      TestAssertIs "   and the text is there", the text of line 1 of field "Text", "one"
      _Remove
   end repeat
end TestScrollbarDragDeletesAnImageOfTheText

on TestScrollbarDragDeletesTheCardOfAnImageOfTheText
   TestSkipIfNot "wait"
   local tWay
   repeat for each item tWay in kImageWays
      _ScrollByImage tWay, "delete card" && _CardOfImage(tWay)
      TestAssertIs "   and its card can be deleted then", the number of cards, 1
      _Remove
   end repeat
end TestScrollbarDragDeletesTheCardOfAnImageOfTheText

-- The image has what the handler gives it, as that comes when the change is done
on TestScrollbarDragChangesAnImageOfTheText
   TestSkipIfNot "wait"
   local tWay, tPicture
   repeat for each item tWay in kImageWays
      if tWay is among the items of "on another card,cloned" then
         next repeat
      end if
      _ScrollByImage tWay, "set the lockLoc of image 'Picture' to true" & return & \
            "set the rect of image 'Picture' to 250,10,254,12" & return & \
            "set the imageData of image 'Picture' to numToByte(0) & 'abc' & numToByte(0) & 'def'"
      put the imageData of image "Picture" into tPicture
      if tWay is "image data" then
         -- (which the script changes again afterwards)
         TestAssertIs "   and the image can be changed then", the number of bytes of tPicture, 32
      else
         TestAssertIs "   and the image can be changed then", byte 2 to 4 of tPicture, "abc"
      end if
      set the height of image "Picture" to 3
      TestAssertIs "   and goes on to be one", the number of bytes of the imageData of image "Picture", 48
      _Remove
   end repeat
end TestScrollbarDragChangesAnImageOfTheText
