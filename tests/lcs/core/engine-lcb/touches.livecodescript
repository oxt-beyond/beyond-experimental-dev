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

-- What a widget was told of since the last time, each with how many fingers there were
private function _Told pWidget
   local tTold
   put the touchesSaid of widget pWidget of stack "Touches" into tTold
   set the touchesSaid of widget pWidget of stack "Touches" to empty
   return tTold
end _Told

private function _MouseTold pWidget
   return word 1 to -1 of the mouseSaid of widget pWidget of stack "Touches"
end _MouseTold

on TestAWidgetHasTheFingers
   _Finger kDown, 0, kPad
   TestAssertIs "a widget is told of a finger", _Told("Pad"), "start 1, move 1"
   _Finger kDown, 1, kOther
   TestAssertIs "and of the next one, wherever that is", _Told("Pad"), "start 2, move 2"
   _Finger kUp, 0, kPad
   _Finger kUp, 1, kOther
   TestAssertIs "until all are lifted", _Told("Pad"), "finish 2, finish 1"
   TestAssertIs "the widget under the second is not told", _Told("Other"), empty
   _Tap kOther
   TestAssertIs "but of the one after them", _Told("Other"), "start 1, move 1, finish 1"
   TestAssertIs "and that is the mouse too", _MouseTold("Other"), "down up"
end TestAWidgetHasTheFingers

on TestClearTouches
   _Finger kDown, 0, kPad
   get _Told("Pad")
   mobileClearTouches
   TestAssertIs "the widget is told that its finger does not count", _Told("Pad"), "cancel 1"
   _Finger kUp, 0, kPad
   TestAssertIs "and no more of that one", _Told("Pad"), empty
   -- (The app stopped here)
   _Tap kPad
   TestAssertIs "but of the next one", _Told("Pad"), "start 1, move 1, finish 1"
   _Tap kOther
   TestAssertIs "and another widget of one on it", _Told("Other"), "start 1, move 1, finish 1"
end TestClearTouches

on TestClearTouchesOfTheMouse
   _Finger kDown, 0, kPad
   mobileClearTouches
   _Finger kUp, 0, kPad
   TestAssertIs "the widget is told that the press does not count", _MouseTold("Pad"), "down cancel"
   _Tap kOther
   TestAssertIs "another widget has the next one", _MouseTold("Other"), "down up"
end TestClearTouchesOfTheMouse

on TestDeletedWidget
   _Finger kDown, 0, kPad
   delete widget "Pad" of stack "Touches"
   _Finger kMove, 0, kOther
   _Finger kUp, 0, kOther
   TestAssertIs "the finger on a deleted widget is for no other", _Told("Other"), empty
   -- (The app stopped here)
   _Tap kOther
   TestAssertIs "the next one is for the widget that it is on", _Told("Other"), "start 1, move 1, finish 1"
end TestDeletedWidget

on TestDeletedWidgetWithASecondFinger
   _Finger kDown, 0, kPad
   delete widget "Pad" of stack "Touches"
   -- (The app stopped here)
   _Finger kDown, 1, kOther
   TestAssertIs "the second finger is for the widget that it is on", _Told("Other"), "start 1, move 1"
   _Finger kUp, 0, kPad
   TestAssertIs "which is not told of the first", _Told("Other"), empty
   _Finger kUp, 1, kOther
   TestAssertIs "but when its own is lifted", _Told("Other"), "finish 1"
end TestDeletedWidgetWithASecondFinger

on TestWidgetHiddenByItsOwnHandler
   set the scriptOfFinish of widget "Pad" of stack "Touches" to \
         "hide widget" && quote & "Pad" & quote && "of stack" && quote & "Touches" & quote
   _Tap kPad
   TestAssert "the widget is hidden when the finger is lifted", not the visible of widget "Pad" of stack "Touches"
   get _Told("Pad")
   show widget "Pad" of stack "Touches"
   _Tap kPad
   TestAssertIs "the fingers are counted from 1 again", _Told("Pad"), "start 1, move 1, finish 1"
   _Tap kOther
   TestAssertIs "and another widget has the one on it", _Told("Other"), "start 1, move 1, finish 1"
   TestAssertIs "which the first is not told of", _Told("Pad"), empty
end TestWidgetHiddenByItsOwnHandler
