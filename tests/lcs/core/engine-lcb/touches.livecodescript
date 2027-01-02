script "CoreEngineLcbTouches"
/*
Copyright (C) 2027 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT
ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

/*
The fingers on a phone's screen, and a widget of a LiveCode Builder extension. A widget that takes
touches has every finger from the first that comes down on it to the last that is lifted
(engine/src/mbltouch.cpp, widget-events.cpp). The tests tell the engine of fingers as its Java part
does.

With LiveCode 9.6.3 too, the app stopped when the next finger came down after

- mobileClearTouches, when a finger was on such a widget
- the deletion of such a widget with a finger on it
*/

constant kLibrary = "com.livecode.lcs_tests.core.engine_lcb.touches"
constant kWidget = "com.livecode.lcs_tests.core.engine_lcb.widget_touches"

-- (Android's numbers for what a finger does)
constant kDown = 0
constant kUp = 1
constant kMove = 2

-- Where the two widgets are
constant kPad = "50,50"
constant kOther = "50,150"

-- How long what a widget is told of may take to come
constant kWaitSeconds = 10

on TestSetup
   TestSkipIfNot "platform", "android"

   TestLoadAuxiliaryExtension "_touches"
   TestLoadAuxiliaryExtension "_widget_touches"

   create stack "Touches"
   set the defaultStack to "Touches"
   create widget "Pad" as kWidget
   set the rect of widget "Pad" to 0,0,100,100
   create widget "Other" as kWidget
   set the rect of widget "Other" to 0,100,100,200
   wait 100 milliseconds with messages
end TestSetup

on TestTeardown
   if there is a stack "Touches" then
      -- (No finger stays for the next test)
      mobileClearTouches
      delete stack "Touches"
   end if
   if kWidget is among the lines of the loadedExtensions then unload extension kWidget
   if kLibrary is among the lines of the loadedExtensions then unload extension kLibrary
end TestTeardown

-- Tells the engine of a finger at a place in the stack, and has it do what comes of that
private command _Finger pWhat, pFinger, pPlace
   local tScale
   put the screenPixelScale into tScale
   TestTouchesTell pWhat, pFinger, round(item 1 of pPlace * tScale), round(item 2 of pPlace * tScale)
   wait 50 milliseconds with messages
end _Finger

-- Down and up again
private command _Tap pPlace
   _Finger kDown, 0, pPlace
   _Finger kUp, 0, pPlace
end _Tap

-- Waits until a property of a widget is pExpected, and then a moment for one thing too many
private command _WaitUntil pProperty, pWidget, pExpected
   local tEnd
   put the milliseconds + kWaitSeconds * 1000 into tEnd
   repeat until word 1 to -1 of the pProperty of widget pWidget of stack "Touches" is pExpected \
         or the milliseconds > tEnd
      wait 10 milliseconds with messages
   end repeat
   wait 50 milliseconds with messages
end _WaitUntil

-- What a widget is told of since the last time, each with how many fingers there were. (A finger
-- that comes down has moved there, too, and the engine can tell it a moment later)
private command _ExpectTold pDescription, pWidget, pExpected
   _WaitUntil "touchesSaid", pWidget, pExpected
   TestAssertIs pDescription, the touchesSaid of widget pWidget of stack "Touches", pExpected
   set the touchesSaid of widget pWidget of stack "Touches" to empty
end _ExpectTold

-- What it is told of the mouse, from the start of the test on
private command _ExpectMouse pDescription, pWidget, pExpected
   _WaitUntil "mouseSaid", pWidget, pExpected
   TestAssertIs pDescription, word 1 to -1 of the mouseSaid of widget pWidget of stack "Touches", pExpected
end _ExpectMouse

on TestAWidgetHasTheFingers
   _Finger kDown, 0, kPad
   _ExpectTold "a widget is told of a finger", "Pad", "start 1, move 1"
   _Finger kDown, 1, kOther
   _ExpectTold "and of the next one, wherever that is", "Pad", "start 2, move 2"
   _Finger kUp, 0, kPad
   _Finger kUp, 1, kOther
   _ExpectTold "until all are lifted", "Pad", "finish 2, finish 1"
   _ExpectTold "the widget under the second is not told", "Other", empty
   _Tap kOther
   _ExpectTold "but of the one after them", "Other", "start 1, move 1, finish 1"
   _ExpectMouse "and that is the mouse too", "Other", "down up"
end TestAWidgetHasTheFingers

on TestClearTouches
   _Finger kDown, 0, kPad
   _ExpectTold "a widget has a finger", "Pad", "start 1, move 1"
   mobileClearTouches
   _ExpectTold "it is told that its finger does not count", "Pad", "cancel 1"
   _Finger kUp, 0, kPad
   _ExpectTold "and no more of that one", "Pad", empty
   -- (The app stopped here)
   _Tap kPad
   _ExpectTold "but of the next one", "Pad", "start 1, move 1, finish 1"
   _Tap kOther
   _ExpectTold "and another widget of one on it", "Other", "start 1, move 1, finish 1"
end TestClearTouches

on TestClearTouchesOfTheMouse
   _Finger kDown, 0, kPad
   _ExpectTold "a widget has a finger", "Pad", "start 1, move 1"
   _ExpectMouse "which is the mouse too", "Pad", "down"
   mobileClearTouches
   _Finger kUp, 0, kPad
   _ExpectMouse "it is told that the press does not count", "Pad", "down cancel"
   -- (The app stopped here)
   _Tap kOther
   _ExpectMouse "another widget has the next one", "Other", "down up"
end TestClearTouchesOfTheMouse

on TestDeletedWidget
   _Finger kDown, 0, kPad
   _ExpectTold "a widget has a finger", "Pad", "start 1, move 1"
   delete widget "Pad" of stack "Touches"
   _Finger kMove, 0, kOther
   _Finger kUp, 0, kOther
   _ExpectTold "the finger on a deleted widget is for no other", "Other", empty
   -- (The app stopped here)
   _Tap kOther
   _ExpectTold "the next one is for the widget that it is on", "Other", "start 1, move 1, finish 1"
end TestDeletedWidget

on TestDeletedWidgetWithASecondFinger
   _Finger kDown, 0, kPad
   _ExpectTold "a widget has a finger", "Pad", "start 1, move 1"
   delete widget "Pad" of stack "Touches"
   -- (The app stopped here)
   _Finger kDown, 1, kOther
   _ExpectTold "the second finger is for the widget that it is on", "Other", "start 1, move 1"
   _Finger kUp, 0, kPad
   _ExpectTold "which is not told of the first", "Other", empty
   _Finger kUp, 1, kOther
   _ExpectTold "but when its own is lifted", "Other", "finish 1"
end TestDeletedWidgetWithASecondFinger

on TestWidgetHiddenByItsOwnHandler
   set the scriptOfFinish of widget "Pad" of stack "Touches" to \
         "hide widget" && quote & "Pad" & quote && "of stack" && quote & "Touches" & quote
   _Tap kPad
   _WaitUntil "visible", "Pad", false
   TestAssert "the widget is hidden when the finger is lifted", not the visible of widget "Pad" of stack "Touches"
   set the touchesSaid of widget "Pad" of stack "Touches" to empty
   show widget "Pad" of stack "Touches"
   _Tap kPad
   _ExpectTold "the fingers are counted from 1 again", "Pad", "start 1, move 1, finish 1"
   _Tap kOther
   _ExpectTold "and another widget has the one on it", "Other", "start 1, move 1, finish 1"
   _ExpectTold "which the first is not told of", "Pad", empty
end TestWidgetHiddenByItsOwnHandler
