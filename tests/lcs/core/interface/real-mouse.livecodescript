script "CoreInterfaceRealMouse"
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
A mouse that is moved and clicked on the screen, and what it does to the objects of a stack.
*/

local sLibrary

on TestSetup
   local tProblem
   TestSkipIfNot "ui"
   TestSkipIfNot "platform", "Linux"
   put the effective filename of me into sLibrary
   set the itemDelimiter to slash
   put "_keys-and-mouse.livecodescript" into item -1 of sLibrary
   start using stack sLibrary
   put KeysAndMouseStart() into tProblem
   if tProblem is not empty then
      throw "there is no mouse:" && tProblem
   end if
   create stack "RealMouse"
   set the defaultStack to "RealMouse"
   set the rect of stack "RealMouse" to 100,100,700,600
   wait 50 milliseconds with messages
   KeysAndMouse "move 110 110; focus" && the windowId of stack "RealMouse"
   get WhatWasSaid()
end TestSetup

on TestTeardown
   if there is a stack sLibrary then
      KeysAndMouseStop
   end if
   choose browse tool
   if there is a stack "RealMouse" then
      delete stack "RealMouse"
   end if
   if there is a stack sLibrary then
      stop using stack sLibrary
      delete stack sLibrary
   end if
end TestTeardown

private command UseMouse pWhat
   KeysAndMouse pWhat
   TestAssertIs "done:" && pWhat, the result, empty
   set the defaultStack to "RealMouse"
end UseMouse


-- the mouse goes to a place of the card
private function Over pLoc
   return "move" && PlaceOnTheScreen(pLoc)
end Over

on TestClicks
   local tName, tButton, tSaid, tWhat
   set the defaultStack to "RealMouse"
   create button "push"
   set the rect of button "push" to 20,20,100,50
   create field "text"
   set the lockText of field "text" to true
   set the rect of field "text" to 20,60,100,90
   create graphic "shape"
   set the filled of graphic "shape" to true
   set the rect of graphic "shape" to 20,100,100,130
   create scrollbar "bar"
   set the rect of scrollbar "bar" to 20,140,140,156
   create image "picture"
   set the rect of image "picture" to 20,170,100,200
   set the script of this card to ScriptThatSays("mouseDown,mouseUp,mouseDoubleDown,mouseDoubleUp,mouseRelease,mouseEnter,mouseLeave")
   UseMouse Over("400,300")
   get WhatWasSaid()
   repeat for each item tButton in "1,2,3"
      repeat for each item tName in "button 1,field 1,graphic 1,image 1,scrollbar 1"
         do "get the loc of" && tName
         UseMouse Over(it) & "; down" && tButton & "; up" && tButton & "; down" && tButton & "; up" && tButton & "; wait 20"
         do "put tButton && the short name of" && tName && "into tWhat"
         put "mouseEnter" && word 2 of tWhat & ", mouseDown" && tWhat & ", mouseUp" && tWhat & \
               ", mouseDoubleDown" && tWhat & ", mouseDoubleUp" && tWhat into tSaid
         if tWhat is "1 bar" then
            -- (each click is one more step)
            replace "Double" with empty in tSaid
         end if
         TestAssertIs "twice, button" && tButton && "on" && tName, WhatWasSaid(), tSaid
         UseMouse Over("400,300") & ";" && Over(it) & "; down" && tButton & ";" && Over("400,300") & "; wait 20; up" && tButton & "; wait 20"
         put "mouseLeave" && word 2 of tWhat & ", mouseEnter" && word 2 of tWhat & ", mouseDown" && tWhat & \
               ", mouseRelease" && tWhat & ", mouseLeave" && word 2 of tWhat into tSaid
         if tWhat is "2 bar" then
            -- (its thumb is where the mouse is)
            replace "mouseRelease" with "mouseUp" in tSaid
         end if
         TestAssertIs "let go beside it, button" && tButton && "on" && tName, WhatWasSaid(), tSaid
      end repeat
      UseMouse Over("420,300") & "; down" && tButton & "; up" && tButton & "; down" && tButton & "; up" && tButton & "; wait 20"
      TestAssertIs "twice on the card, button" && tButton, WhatWasSaid(), \
            replaceText("mouseDown #, mouseUp #, mouseDoubleDown #, mouseDoubleUp #", "#", tButton)
   end repeat
end TestClicks

on TestMessagesInTime
   set the defaultStack to "RealMouse"
   create button "push"
   set the rect of button "push" to 20,20,100,50
   set the script of button "push" to ScriptThatSays("mouseStillDown,mouseWithin,mouseMove")
   set the idleRate to 20
   UseMouse Over("50,30") & "; wait 100; down 1; wait 100; up 1;" && Over("52,31") & "; wait 20"
   get WhatWasSaid()
   TestAssert "the mouse is there", it contains "mouseWithin push"
   TestAssert "and down", it contains "mouseStillDown push"
   TestAssert "and moves", it contains "mouseMove 50 30 push" and it contains "mouseMove 52 31 push"
   set the script of this card to ScriptThatSays("mouseStillDown,mouseWithin")
   UseMouse Over("300,300") & "; down 1; wait 100; up 1; wait 20"
   TestAssert "on a card", WhatWasSaid() contains "mouseStillDown"
   set the script of button "push" to "on mouseMove" & return & "get 1 + " & quote & "a" & quote & return & "end mouseMove"
   set the idleRate to 200
end TestMessagesInTime

on TestStateOfTheMouse
   local tAnswer
   set the defaultStack to "RealMouse"
   UseMouse Over("150,160") & "; down 1"
   TestAssertIs "where it is", the mouseLoc & colon & the mouseH & colon & the mouseV & colon & the mouseStack, "150,160:150:160:RealMouse"
   TestAssertIs "what is down", the mouse && mouse(1) && mouse(2) && mouse(0), "down down up down"
   UseMouse "up 1; press Shift_L; down 3; up 3; release Shift_L"
   TestAssertIs "what was", the mouse && the clickLoc && the clickStack, "up 150,160 stack" && quote & "RealMouse" & quote
   KeysAndMouseMeanwhile "wait 50;" && Over("170,180") & "; down 1; wait 10; up 1"
   wait until the mouse is down with messages
end TestStateOfTheMouse

on TestWordsAndLinesInFields
   set the defaultStack to "RealMouse"
   create field "text"
   set the rect of field "text" to 20,20,420,140
   set the margins of field "text" to 0
   set the borderWidth of field "text" to 0
   set the textFont of field "text" to "Courier"
   set the textSize of field "text" to 12
   set the textHeight of field "text" to 20
   set the fixedLineHeight of field "text" to true
   put "one two three four five" & return & "six seven eight nine" & return & "ten eleven twelve" & return & "the end" into field "text"
   set the script of field "text" to ScriptThatSays("mouseDown,mouseUp,mouseDoubleDown,mouseDoubleUp,selectionChanged,dragStart,dragEnd,dragDrop")
   UseMouse Over(PlaceOfChar(6)) & "; down 1; up 1; down 1; up 1; wait 20"
   TestAssertIs "two clicks select a word", the selectedText, "two"
   TestAssertIs "and say", WhatWasSaid(), "selectionChanged text, selectionChanged text"
   UseMouse "wait 20; down 1; up 1; wait 20"
   TestAssertIs "three the line", the selectedText, "one two three four five" & return
   get WhatWasSaid()
   UseMouse Over(PlaceOfChar(30)) & "; down 1; up 1; down 1;" && Over(PlaceOfChar(37)) & "; wait 20; up 1; wait 20"
   TestAssertIs "on by words", the selectedText, "seven eight"
   UseMouse Over(PlaceOfChar(37)) & "; down 1; up 1; down 1;" && Over(PlaceOfChar(26)) & "; wait 20; up 1; wait 20"
   TestAssertIs "back by words", the selectedText, "six seven eight"
   UseMouse Over(PlaceOfChar(6)) & "; down 1;" && Over(PlaceOfChar(30)) & "; wait 20; up 1; wait 20"
   TestAssertIs "by chars", the selectedText, "wo three four five" & return & "six s"
   UseMouse Over(PlaceOfChar(50)) & "; press Shift_L; down 1; up 1; release Shift_L; wait 20"
   TestAssertIs "on with the shift key", the selectedText, "wo three four five" & return & "six seven eight nine" & return & "ten "
   select char 5 to 7 of field "text"
   UseMouse Over(PlaceOfChar(20)) & "; down 2; up 2; wait 20"
   TestAssertIs "the second button puts what is selected there", line 1 of field "text", "one two three four twofive"
   get WhatWasSaid()
   UseMouse Over(PlaceOfChar(8)) & "; down 3; up 3; wait 20"
   TestAssertIs "the third", the selectedChunk && WhatWasSaid(), "char 23 to 22 of field 1 mouseDown 3 text, mouseUp 3 text"
end TestWordsAndLinesInFields

private function PlaceOfChar pNumber
   local tRect
   put the formattedRect of char pNumber of field "text" into tRect
   return (item 1 of tRect + 2) & comma & (item 2 of tRect + 8)
end PlaceOfChar

on TestListFields
   local i
   set the defaultStack to "RealMouse"
   create field "list"
   set the rect of field "list" to 20,20,220,140
   set the textHeight of field "list" to 20
   set the fixedLineHeight of field "list" to true
   set the margins of field "list" to 0
   set the borderWidth of field "list" to 0
   repeat with i = 1 to 30
      put "line" && i & return after field "list"
   end repeat
   set the lockText of field "list" to true
   set the listBehavior of field "list" to true
   set the vScrollbar of field "list" to true
   set the script of field "list" to ScriptThatSays("mouseDown,mouseUp,mouseRelease,mouseDoubleDown,mouseDoubleUp,selectionChanged")
   get WhatWasSaid()
   UseMouse Over("60,50") & "; down 1; up 1; wait 20"
   TestAssertIs "one", the hilitedLines of field "list" & colon && WhatWasSaid(), "2: mouseDown 1 list, selectionChanged list, mouseUp 1 list"
   UseMouse Over("60,70") & "; down 1;" && Over("60,110") & "; wait 20; up 1; wait 20"
   TestAssertIs "dragged on", the hilitedLines of field "list" & colon && WhatWasSaid(), "5: mouseDown 1 list, selectionChanged list, mouseUp 1 list"
   set the multipleHilites of field "list" to true
   UseMouse Over("60,30") & "; down 1;" && Over("60,70") & "; wait 20; up 1; wait 20"
   TestAssertIs "several", the hilitedLines of field "list" & colon && WhatWasSaid(), "1,2,3: mouseDown 1 list, selectionChanged list, mouseUp 1 list"
   UseMouse Over("60,110") & "; press Shift_L; down 1; up 1; release Shift_L; wait 20"
   TestAssertIs "up to there", the hilitedLines of field "list", "1,2,3,4,5"
   set the nonContiguousHilites of field "list" to true
   UseMouse Over("60,50") & "; press Control_L; down 1; up 1; release Control_L; wait 20"
   TestAssertIs "without that one", the hilitedLines of field "list", "1,3,4,5"
   UseMouse Over("60,90") & "; press Control_L; down 1;" && Over("60,130") & "; wait 20; up 1; release Control_L; wait 20"
   TestAssertIs "dragged with the control key", the hilitedLines of field "list", "1,3,5"
   set the toggleHilites of field "list" to true
   UseMouse Over("60,30") & "; down 1; up 1; wait 20; down 1; up 1; wait 20"
   TestAssertIs "on and off", the hilitedLines of field "list", "1,3,5"
   UseMouse Over("60,130") & "; down 1;" && Over("60,160") & "; wait 300; up 1; wait 20"
   TestAssert "it follows the mouse out of the field", the vScroll of field "list" > 0
   get WhatWasSaid()
   UseMouse Over("60,70") & "; down 3; up 3; wait 20"
   TestAssertIs "the third button", WhatWasSaid(), "mouseDown 3 list, mouseUp 3 list"
end TestListFields

on TestLinksInFields
   set the defaultStack to "RealMouse"
   create field "text"
   set the rect of field "text" to 20,20,420,140
   set the htmlText of field "text" to "<p>before <a href=" & quote & "there" & quote & ">a link</a> after</p>"
   set the lockText of field "text" to true
   set the script of field "text" to ScriptThatSays("linkClicked,mouseUp")
   UseMouse Over(PlaceOfChar(10)) & "; wait 20; down 1; wait 20; up 1; wait 20"
   TestAssertIs "clicked", WhatWasSaid(), "linkClicked there text, mouseUp 1 text"
   UseMouse Over(PlaceOfChar(3)) & "; wait 20; down 1; up 1; wait 20"
   TestAssertIs "beside it", WhatWasSaid(), "mouseUp 1 text"
   UseMouse Over(PlaceOfChar(10)) & "; down 1;" && Over("300,300") & "; up 1; wait 20"
   TestAssertIs "let go elsewhere", WhatWasSaid(), empty
end TestLinksInFields

-- (one at a time: a scrollbar that was clicked has a part in what the next one does, for a while)
on TestScrollbars
   local tLook, tStyle, tWhich, tBefore
   set the defaultStack to "RealMouse"
   create scrollbar "across"
   set the rect of scrollbar "across" to 20,20,320,40
   create scrollbar "down"
   set the rect of scrollbar "down" to 20,60,40,360
   set the lineInc of scrollbar "across" to 100
   set the script of this card to ScriptThatSays("scrollbarLineInc,scrollbarLineDec,scrollbarPageInc,scrollbarPageDec,mouseDown,mouseUp,mouseRelease")
   repeat for each item tLook in "Motif,Windows 95,Macintosh"
      set the lookAndFeel to tLook
      repeat for each item tStyle in "scrollbar,scale,progress"
         put tStyle && "of" && tLook & ":" into tWhich
         set the style of scrollbar "across" to tStyle
         set the style of scrollbar "down" to tStyle
         set the thumbPos of scrollbar "across" to 30000
         set the thumbPos of scrollbar "down" to 30000
         get WhatWasSaid()

         UseMouse Over("315,30") & "; down 1; wait 400; up 1; wait 20"
         put the thumbPos of scrollbar "across" into tBefore
         if tStyle is "scrollbar" then
            TestAssert tWhich && "an arrow that is held", tBefore >= 30200 and WhatWasSaid() contains "LineInc 30100 across, scrollbarLineInc 30200"
            UseMouse Over("25,30") & "; down 1; up 1; wait 20"
            TestAssertIs tWhich && "the other one", the thumbPos of scrollbar "across", tBefore - 100
         else if tStyle is "scale" then
            TestAssert tWhich && "further by a page", tBefore > 31000 and WhatWasSaid() contains "scrollbarPageInc"
         else
            TestAssertIs tWhich && "stays as it is", tBefore && (WhatWasSaid() contains "scrollbar"), "30000 false"
         end if

         set the thumbPos of scrollbar "across" to 30000
         UseMouse Over("60,30") & "; down 1; up 1; down 1; up 1; wait 20"
         TestAssert tWhich && "two pages back", tStyle is "progress" or the thumbPos of scrollbar "across" < 20000

         UseMouse Over("100,30") & "; down 2; wait 10;" && Over("250,30") & "; wait 20; up 2; wait 20"
         TestAssert tWhich && "where the second button is let go", abs(the thumbPos of scrollbar "across" - 50000) < 4000
         set the thumbPos of scrollbar "down" to 30000
         UseMouse Over("30,300") & "; down 3; up 3; wait 20"
         TestAssertIs tWhich && "the third one does nothing", the thumbPos of scrollbar "down", 30000
         UseMouse "down 1; up 1; wait 20"
         TestAssert tWhich && "further down", tStyle is "progress" or the thumbPos of scrollbar "down" > 31000
      end repeat
   end repeat
   set the lookAndFeel to "Appearance Manager"
end TestScrollbars

on TestScrollbarsThatCountDown
   set the defaultStack to "RealMouse"
   create scrollbar "across"
   set the rect of scrollbar "across" to 20,20,320,40
   set the startValue of scrollbar "across" to 100
   set the endValue of scrollbar "across" to 0
   set the thumbSize of scrollbar "across" to 10
   set the lineInc of scrollbar "across" to 1
   set the pageInc of scrollbar "across" to 10
   set the thumbPos of scrollbar "across" to 50
   UseMouse Over("170,30") & "; down 1;" && Over("200,30") & "; wait 20; up 1; wait 20"
   TestAssert "dragged", the thumbPos of scrollbar "across" > 30 and the thumbPos of scrollbar "across" < 45
   set the traversalOn of scrollbar "across" to true
   set the script of scrollbar "across" to ScriptThatSays("scrollbarLineInc,scrollbarLineDec,scrollbarPageInc,scrollbarPageDec,scrollbarBeginning,scrollbarEnd")
   focus on scrollbar "across"
   get WhatWasSaid()
   UseMouse "key Home; key Right; key Down; key Next; key Left; key Up; key Prior; key End; key a"
   TestAssertIs "with keys", WhatWasSaid(), "scrollbarLineInc 100 across, scrollbarLineInc 99 across, scrollbarLineInc 98 across, scrollbarPageInc 88 across, scrollbarLineDec 89 across, scrollbarLineDec 90 across, scrollbarPageDec 100 across, scrollbarEnd 10 across"
end TestScrollbarsThatCountDown

on TestGroupsThatScroll
   set the defaultStack to "RealMouse"
   create group "box"
   create button "first" in group "box"
   set the rect of button "first" to 30,30,100,60
   create button "last" in group "box"
   set the rect of button "last" to 500,500,600,530
   set the lockLocation of group "box" to true
   set the rect of group "box" to 20,20,220,220
   set the hScrollbar of group "box" to true
   set the vScrollbar of group "box" to true
   set the script of this card to ScriptThatSays("scrollbarDrag,mouseDown,mouseUp,mouseRelease,mouseDoubleDown,mouseDoubleUp,mouseEnter,mouseLeave")
   UseMouse Over("150,120") & "; down 1; up 1; wait 20; down 2; up 2;down 2; up 2; down 3;" && Over("300,300") & "; up 3; wait 20"
   TestAssertIs "in the group, beside the buttons", WhatWasSaid(), "mouseDown 1, mouseUp 1, mouseDown 2, mouseUp 2, mouseDoubleDown 2, mouseDoubleUp 2, mouseDown 3, mouseUp 3"
   UseMouse Over("212,150") & "; down 1; up 1; down 1; up 1;" && Over("150,212") & "; down 1; up 1; down 1; up 1; wait 20"
   TestAssert "scrolled both ways", the vScroll of group "box" > 0 and the hScroll of group "box" > 0
   set the script of group "box" to ScriptThatSays("rawKeyDown,rawKeyUp")
   get WhatWasSaid()
   set the vScroll of group "box" to 0
   set the hScroll of group "box" to 0
   UseMouse Over("60,45") & "; down 4; up 4; down 5; up 5; down 5; up 5; wait 20"
   TestAssertIs "a wheel", WhatWasSaid(), "scrollbarDrag 0 box, scrollbarDrag 0 box, mouseEnter first, rawKeyDown 65309 first, rawKeyDown 65308 first, rawKeyDown 65308 first"
end TestGroupsThatScroll

-- a script that does not let the engine have them can ask for them itself
on TestClicksThatWait
   set the defaultStack to "RealMouse"
   set the script of this card to ScriptThatSays("mouseDown,mouseUp")
   UseMouse Over("200,200")
   get WhatWasSaid()
   TestAssertIs "none", the mouseClick, false
   KeysAndMouseMeanwhile "down 1; up 1"
   wait 300 milliseconds
   TestAssertIs "one that waits", the mouseClick, true
   TestAssertIs "where it was", the clickLoc && the clickStack, "200,200 stack " & quote & "RealMouse" & quote & ""
   TestAssertIs "and no more", the mouseClick, false
   KeysAndMouseMeanwhile "down 1"
   wait 300 milliseconds
   TestAssertIs "one that is not over", the mouseClick, false
   KeysAndMouseMeanwhile "up 1; down 3; up 3"
   wait 300 milliseconds
   TestAssertIs "and when it is", the mouseClick, true
   UseMouse "wait 20"
   TestAssertIs "what the card gets", WhatWasSaid(), "mouseDown 3, mouseUp 3"
   KeysAndMouseMeanwhile "down 1; up 1; down 1; up 1"
   wait 300 milliseconds
   get flushEvents("mouseDown")
   UseMouse "wait 20"
   TestAssertIs "what is left of them", WhatWasSaid(), "mouseUp 1, mouseUp 1"
   KeysAndMouseMeanwhile "down 1; up 1"
   wait 300 milliseconds
   get flushEvents("all")
   UseMouse "wait 20"
   TestAssertIs "and nothing", WhatWasSaid(), empty
end TestClicksThatWait
