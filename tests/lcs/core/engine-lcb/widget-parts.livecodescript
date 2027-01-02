script "CoreEngineLcbWidgetParts"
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


-- Widgets inside a widget: how they are placed and taken out again, what each
-- is told of the mouse, timers of their own, and widgets and menus that pop
-- up. The widget (_widget_parts.lcb) says all that happens to it and to its
-- parts as "partsSay", which the script of this stack hears as a back script.

constant kKind = "com.livecode.lcs_tests.core.engine_lcb.widget_parts"
constant kStack = "Parts"

local sSaid, sLate

on TestSetup
   TestSkipIfNot "lcb"
   TestLoadAuxiliaryExtension "_widget_parts"
   insert the script of me into back
   create invisible stack kStack
   set the rect of stack kStack to 100,100,500,400
   set the defaultStack to kStack
   create widget "Parts" as kKind
   set the rect of widget "Parts" to 20,20,220,140
   get _Said()
end TestSetup

on TestTeardown
   if there is a stack kStack then delete stack kStack
   remove the script of me from back
   if kKind is among the lines of the loadedExtensions then unload extension kKind
end TestTeardown

on partsSay pText
   if sSaid is not empty then put "; " after sSaid
   put pText after sSaid
end partsSay

private function _Said
   local tSaid
   put sSaid into tSaid
   put empty into sSaid
   return tSaid
end _Said

-- What the widget and its parts say after a property of it is set, or what
-- the extension says that is wrong with it
private function _Ask pProperty, pValue
   local tError
   set the defaultStack to kStack
   try
      set the pProperty of widget "Parts" to pValue
   catch tError
      get _Said()
      repeat for each line tLine in tError
         if TestErrorMatches(item 1 of tLine, "EE_EXTENSION_ERROR_DESCRIPTION") then
            return "error:" && item 4 to -1 of tLine
         end if
      end repeat
      return "another error:" && tError
   end try
   return _Said()
end _Ask

private command _Names pDescription, pExpected
   TestAssertIs pDescription, the partNames of widget "Parts" of stack kStack, pExpected
end _Names

-- Two parts, at 10,10 and 100,10 of the widget
private command _TwoParts
   get _Ask("addPart", "a")
   get _Ask("addPart", "b")
   get _Ask("partRect", "a:10,10,40,40")
   get _Ask("partRect", "b:100,10,140,40")
end _TwoParts

private command _OnScreen
   set the defaultStack to kStack
   show stack kStack
   wait 200 milliseconds with messages
   get _Said()
end _OnScreen

------------------------------------------------ parts

on TestPartsOrder
   TestAssertIs "a part is opened when it is placed", _Ask("addPart", "a"), "a: open"
   get _Ask("addPart", "b")
   _Names "the next one is above", "a,b"
   get _Ask("addAtTop", "c")
   _Names "at top", "a,b,c"
   get _Ask("addAtBottom", "d")
   _Names "at bottom", "d,a,b,c"
   get _Ask("addBelowFirst", "f")
   _Names "below another", "d,f,a,b,c"

   get _Ask("placeFirstAgain", "top")
   _Names "again at top", "d,f,b,c,a"
   get _Ask("placeFirstAgain", "bottom")
   _Names "again at bottom", "a,d,f,b,c"
   get _Ask("placeFirstAgain", "itself")
   _Names "below itself", "a,d,f,b,c"
   get _Ask("placeFirstAgain", "b")
   _Names "again below another", "d,f,a,b,c"

   get _Ask("unplacePart", "c")
   _Names "a part that is taken out", "d,f,a,b"
   TestAssertIs "a part of one widget cannot be that of another", _Ask("placeInsideFirst", "b"), \
         "error: Widget is already placed inside another widget"
   get _Ask("placeInsideFirst", "c")
   _Names "a part that is taken out can be that of another", "d,f,a,b"
end TestPartsOrder

on TestPartsPlace
   _TwoParts
   TestAssertIs "where the parts are", the partGeometry of widget "Parts" of stack kStack, \
         "a=10,10,40,40/30x30@25,25;b=100,10,140,40/40x30@120,25;"
   TestAssertIs "a part that gets another size is told", _Ask("doing", "larger"), \
         "a: size 0,0,50,30; a: size 0,0,50,40"
   TestAssertIs "and one that gets another place", _Ask("doing", "elsewhere"), "a: size 0,0,50,40"
   TestAssertIs "both keep the middle where it was", the partGeometry of widget "Parts" of stack kStack, \
         "a=35,30,85,70/50x40@60,50;b=100,10,140,40/40x30@120,25;"
   get _Ask("doing", "this widget")
   TestAssertIs "the widget's own place is that on its card", the answer of widget "Parts" of stack kStack, \
         "20,20,220,140"
end TestPartsPlace

on TestPartsProperties
   _TwoParts
   TestAssertIs "a part that is disabled", _Ask("doing", "off") & "/" & the answer of widget "Parts", \
         "a: parent's property/true,false"
   TestAssertIs "and enabled", _Ask("doing", "on") & "/" & the answer of widget "Parts", \
         "a: parent's property/false,true"
   get _Ask("doing", "annotations")
   TestAssertIs "a note on a part, and another one", the answer of widget "Parts", "a,renamed"
   get _Ask("doing", "no annotation")
   TestAssertIs "a note that is not there", the answer of widget "Parts", "nothing"
   TestAssertIs "a property that a part does not have", _Ask("doing", "unknown property"), \
         "error: No property none in module" && kKind
   get _Ask("doing", "within")
   TestAssertIs "a point in its rectangle, and one that is not", the answer of widget "Parts", \
         "true,false,false,true"
end TestPartsProperties

on TestPartsHearOfTheirCard
   _TwoParts
   set the visible of widget "Parts" to false
   TestAssertIs "hidden", _Said(), "outer: visible false"
   set the visible of widget "Parts" to true
   TestAssertIs "shown", _Said(), "outer: visible true"
   set the textSize of widget "Parts" to 30
   TestAssertIs "another text size", _Said(), \
         "outer: parent's property; a: parent's property; b: parent's property"
   create button "Below"
   set the layer of widget "Parts" to 2
   TestAssertIs "another layer", _Said(), "outer: layer"
   TestAssertIs "a part that is taken out", _Ask("unplacePart", "a"), "a: close"
   delete widget "Parts"
   TestAssertIs "deleted", _Said(), "b: close; outer: close"
end TestPartsHearOfTheirCard

on TestPartsTimers
   _TwoParts
   get _Ask("doing", "timer")
   TestAssertIs "the widget's timer", _SaidSoon("outer: timer"), "outer: timer"
   get _Ask("doing", "part's timer")
   TestAssertIs "a part's timer", _SaidSoon("a: timer"), "a: timer"
   get _Ask("doing", "no timer")
   wait 100 milliseconds with messages
   TestAssertIs "a timer that is called off", _Said(), empty
end TestPartsTimers

private function _SaidSoon pWhat
   put empty into sLate
   wait until sSaid contains pWhat or _Late() with messages
   return _Said()
end _SaidSoon

private function _Late
   if sLate is empty then put the milliseconds + 5000 into sLate
   return the milliseconds > sLate
end _Late

------------------------------------------------ the mouse

-- No finger is on the screen, and there is no popup to close
on TestWithoutEvents
   get _Ask("doing", "touches")
   TestAssertIs "touches", the answer of widget "Parts", "0 no id no position no first no ids"
   TestAssertIs "the button that is down now", _Ask("doing", "not pressed"), \
         "error: 'the current click button' is not implemented yet"
   TestAssertIs "the clicks until now", _Ask("doing", "current count"), \
         "error: 'the current click count' is not implemented yet"
   get _Ask("doing", "close no popup")
   TestAssertIs "closing a popup where there is none", the answer of widget "Parts", "goes on"
end TestWithoutEvents

private function _Click pWhere
   click at pWhere
   return _Said()
end _Click

on TestPartsMouse
   TestSkipIfNot "ui"
   _TwoParts
   _OnScreen

   -- (each part has places of its own: 35,35 is 15,15 of the widget and 5,5 of its part "a")
   TestAssertIs "a click on a part", _Click("35,35"), \
         "a: enter 5,5; outer: enter 15,15; a: move 5,5/5,5; outer: move 15,15/15,15;" && \
         "a: down 1 5,5 times 1; a: up 5,5; a: click; outer: is told of a click at 5,5 on a"
   TestAssertIs "a second one soon after", _Click("35,35"), \
         "a: down 1 5,5 times 2; a: up 5,5; a: click; outer: is told of a click at 5,5 on a"
   TestAssertIs "a click beside the parts", _Click("75,120"), \
         "a: leave; outer: leave; outer: enter 55,100; outer: move 55,100/55,100;" && \
         "outer: down 1 55,100 times 1; outer: up 55,100; outer: click"
   click button 3 at 125,35
   TestAssertIs "a click of another button", _Said(), \
         "outer: leave; b: enter 5,5; outer: enter 105,15; b: move 5,5/5,5; outer: move 105,15/105,15;" && \
         "b: down 3 5,5 times 1; b: up 5,5; b: click; outer: is told of a click at 5,5 on b"

   TestAssertIs "a click beside the widget", _Click("300,300"), "b: leave; outer: leave"

   set the dragSpeed to 0
   drag from 35,35 to 130,40
   TestAssertIs "the mouse is taken to another part with its button down", _Said(), \
         "a: enter 5,5; outer: enter 15,15; a: move 5,5/5,5; outer: move 15,15/15,15;" && \
         "a: down 1 5,5 times 1; a: leave; outer: leave; a: move 100,10/100,10; outer: move 110,20/110,20;" && \
         "a: up 5,5; a: click; outer: is told of a click at 100,10 on a"
end TestPartsMouse

-- A part can have a part of its own: 47,50 is 27,30 of the widget, 17,20 of its part "a" and 5,6 of the part "c" in there
on TestPartsOfAPart
   TestSkipIfNot "ui"
   _TwoParts
   -- (a widget can place only parts of its own)
   get _Ask("addPart", "c")
   get _Ask("partRect", "c:12,14,24,26")
   get _Ask("unplacePart", "c")
   TestAssertIs "a part gets a part", _Ask("placeInsideFirst", "c"), "c: open"
   _OnScreen
   TestAssertIs "a click on it", _Click("47,50"), \
         "c: enter 5,6; a: enter 17,20; outer: enter 27,30; c: move 5,6/5,6; a: move 17,20/17,20; outer: move 27,30/27,30;" && \
         "c: down 1 5,6 times 1; c: up 5,6; c: click; a: is told of a click at 5,6 on c"
   TestAssertIs "a click beside it", _Click("37,50"), \
         "c: leave; a: leave; outer: leave; a: enter 7,20; outer: enter 17,30; a: move 7,20/7,20; outer: move 17,30/17,30;" && \
         "a: down 1 7,20 times 1; a: up 7,20; a: click; outer: is told of a click at 7,20 on a"
   get _Ask("doing", "whose")
   TestAssertIs "after a click there is no target", the answer of widget "Parts" of stack kStack, "nobody's"
end TestPartsOfAPart

-- A part whose handlers return true lets the widget have the click too
on TestPartsPassTheClickOn
   TestSkipIfNot "ui"
   _TwoParts
   get _Ask("doing", "goes on")
   _OnScreen
   get _Click("35,35")
   TestAssertIs "the widget has the click of its part", _Click("35,35"), \
         "a: down 1 5,5 times 2; outer: down 1 15,15 times 2; a: up 5,5; outer: up 15,15;" && \
         "a: click; outer: is told of a click at 5,5 on a; outer: click"
end TestPartsPassTheClickOn

-- While it is edited a widget is an object like others
on TestPartsAreEdited
   TestSkipIfNot "ui"
   _TwoParts
   _OnScreen
   choose pointer tool
   TestAssertIs "the pointer tool", _Said(), "outer: edit true; a: edit true; b: edit true"
   TestAssertIs "a click", _Click("35,35"), empty
   TestAssert "selects it", the selectedObject contains "widget"
   get _Ask("doing", "timer")
   get _Ask("doing", "part's timer")
   wait 100 milliseconds with messages
   TestAssertIs "timers wait", _Said(), empty
   choose browse tool
   wait until sSaid contains "a: timer" and sSaid contains "outer: timer" or _Late() with messages
   TestAssertIs "until the browse tool is chosen again", _Said(), \
         "outer: run false; a: run false; b: run false; outer: timer; a: timer"
end TestPartsAreEdited

-- What is under the mouse goes away while the button is down
on TestPartsLeaveDuringAClick
   TestSkipIfNot "ui"
   _TwoParts
   _OnScreen
   get _Ask("doing", "hide at a click")
   click at 35,35
   get _Said()
   TestAssert "hidden", not the visible of widget "Parts"
   set the visible of widget "Parts" to true
   get _Said()
   TestAssertIs "the next click is a new one", _Click("75,120"), \
         "outer: enter 55,100; outer: move 55,100/55,100;" && \
         "outer: down 1 55,100 times 1; outer: up 55,100; outer: click"
end TestPartsLeaveDuringAClick

------------------------------------------------ what pops up

on TestPartsPopup
   TestSkipIfNot "ui"
   TestSkipIfNot "desktop"
   local tPopup, tResult
   _OnScreen
   put "pop" into tPopup["label"]
   put "chosen" into tPopup["answer"]
   put 30 * 2 into tPopup["preferredSize"][1]
   put 20 * 2 into tPopup["preferredSize"][2]
   TestAssertIs "a widget of its own size pops up, and goes by itself", _Ask("popupAnswer", tPopup), \
         "pop: size 0,0,60,40; pop: open; pop: timer; pop: close"
   TestAssertIs "with an answer", the answer of widget "Parts" of stack kStack, "chosen"

   delete variable tPopup["answer"]
   get _Ask("popupAnswer", tPopup)
   TestAssertIs "and without one", the answer of widget "Parts" of stack kStack, "nothing"

   set the defaultStack to kStack
   popup widget kKind at 50,50 with properties tPopup
   put the result into tResult
   TestAssertIs "a script can do the same", _Said() & "/" & tResult, \
         "pop: size 0,0,60,40; pop: open; pop: timer; pop: close/Cancel"

   put "x" into tPopup["preferredSize"]
   TestAssertIs "a size that is none", _Ask("popupAnswer", tPopup), "error: Size must be a list of two numbers"
end TestPartsPopup

-- (On the other systems such a menu is the system's own, which a script cannot click)
on TestPartsPopupMenu
   TestSkipIfNot "ui"
   TestSkipIfNot "platform", "Linux"
   _OnScreen
   send "_ClickAt 300,200" to me in 300 milliseconds
   get _Ask("menuPick", "One" & return & "Two")
   TestAssertIs "a click beside the menu", the answer of widget "Parts" of stack kStack, "nothing"
   send "_ClickAt 45,40" to me in 300 milliseconds
   get _Ask("menuPick", "One" & return & "Two")
   TestAssertIs "a click on a line of the menu", the answer of widget "Parts" of stack kStack, "One"
end TestPartsPopupMenu

on _ClickAt pX, pY
   set the defaultStack to kStack
   click at pX,pY
end _ClickAt

------------------------------------------------ what it looks like

on TestPartsDrawn
   local tImage
   _TwoParts
   set the defaultStack to kStack
   export snapshot from widget "Parts" to tImage as PNG
   create image "Drawn"
   set the text of image "Drawn" to tImage
   TestAssertIs "beside the parts", _Colour(5,5), "0,0,0"
   TestAssertIs "the part a", _Colour(15,15) & "/" & _Colour(38,38), "255,0,0/255,0,0"
   TestAssertIs "its edge", _Colour(41,20), "0,0,0"
   TestAssertIs "the part b", _Colour(105,15) & "/" & _Colour(138,38), "0,255,0/0,255,0"
end TestPartsDrawn

private function _Colour pX, pY
   local tData, tPixel
   put the imageData of image "Drawn" into tData
   put (pY * the formattedWidth of image "Drawn" + pX) * 4 into tPixel
   return byteToNum(byte tPixel + 2 of tData) & "," & byteToNum(byte tPixel + 3 of tData) & "," & \
         byteToNum(byte tPixel + 4 of tData)
end _Colour
