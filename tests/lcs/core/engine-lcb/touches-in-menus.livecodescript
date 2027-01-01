script "CoreEngineLcbTouchesInMenus"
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
A finger in a stack that is open as a menu ("popup stack", engine/src/attachedmenu.cpp). On a phone
each stack has the whole screen: the stack with the button goes, and the menu comes. The tests tell
the engine of fingers as its Java part does.

Where the stack with the button is shown in another size (its fullscreenMode), the place of a finger
in it is not that in the menu. In LiveCode 9.6.3 the item that a finger was on did not hear of it: the
menu closed, and that was all. It could also close as the finger was lifted that had opened it.
*/

constant kLibrary = "com.livecode.lcs_tests.core.engine_lcb.touches"
constant kStack = "Touches in menus"
constant kMenu = "Touches in menus menu"

-- (Android's numbers for what a finger does)
constant kDown = 0
constant kUp = 1

-- On the screen: in the second item of the menu, and below all of them
constant kSecondItem = "60,120"
constant kBelowTheItems = "60,350"

-- How long what a finger does may take
constant kWaitSeconds = 10

global gTouchesInMenusLog

on TestSetup
   TestSkipIfNot "platform", "android"

   TestLoadAuxiliaryExtension "_touches"
   put empty into gTouchesInMenusLog
end TestSetup

on TestTeardown
   local tName
   if the menuObject is not empty then type numToChar(27)
   lock messages
   repeat for each item tName in kStack & comma & kMenu
      if there is a stack tName then
         try
            delete stack tName
         catch tError
            -- (One whose menu is still open cannot be deleted)
            TestDiagnostic tName && "is still there"
         end try
      end if
   end repeat
   unlock messages
   if kLibrary is among the lines of the loadedExtensions then
      mobileClearTouches
      unload extension kLibrary
   end if
end TestTeardown

-- A menu of three items, each 80 high, and a small stack that one button fills, which opens it
private command _Make pFullscreenMode
   local tItem, tName
   lock messages
   create stack kMenu
   set the defaultStack to kMenu
   set the rect of stack kMenu to 0,0,200,240
   repeat with tItem = 1 to 3
      put "item" & tItem into tName
      create button tName
      set the style of button tName to "opaque"
      set the autoArm of button tName to true
      set the rect of button tName to 0,(tItem - 1) * 80,200,tItem * 80
      set the script of button tName to "global gTouchesInMenusLog" & return & "on mouseUp" & return & \
            "put the short name of me & return after gTouchesInMenusLog" & return & "end mouseUp"
   end repeat
   close stack kMenu

   create stack kStack
   set the defaultStack to kStack
   -- (The mode is first: a stack without one is as big as the screen, whatever it is given)
   set the fullscreenMode of stack kStack to pFullscreenMode
   set the rect of stack kStack to 0,0,160,160
   create button "Pop"
   set the rect of button "Pop" to 0,0,the width of stack kStack,the height of stack kStack
   set the script of button "Pop" to "on mouseDown" & return & \
         "popup stack" && quote & kMenu & quote & return & "end mouseDown"
   unlock messages
   set the defaultStack to kStack
   wait 200 milliseconds with messages
end _Make

-- The engine is told of a finger that comes down at a place on the screen and is lifted again, and
-- does what comes of that
private command _Tap pPlace
   local tScale, tWhat
   put the screenPixelScale into tScale
   repeat for each item tWhat in kDown & comma & kUp
      TestTouchesTell tWhat, 0, round(item 1 of pPlace * tScale), round(item 2 of pPlace * tScale)
      wait 200 milliseconds with messages
   end repeat
end _Tap

-- The place of the button's middle on the screen: the stack is in the middle of it, or fills it
private function _TheButton
   local tScreen
   put the effective working screenRect into tScreen
   return (item 1 of tScreen + item 3 of tScreen) div 2 & comma & (item 2 of tScreen + item 4 of tScreen) div 2
end _TheButton

private function _IsOpen
   return kMenu is among the lines of the openStacks
end _IsOpen

private command _WaitUntilOpenIs pOpen
   local tEnd
   put the milliseconds + kWaitSeconds * 1000 into tEnd
   repeat until _IsOpen() is pOpen or the milliseconds > tEnd
      wait 10 milliseconds with messages
   end repeat
   wait 50 milliseconds with messages
end _WaitUntilOpenIs

private command _TestTheMenu pFullscreenMode
   _Make pFullscreenMode
   TestDiagnostic "the screen is" && the screenRect & ", the stack" && the rect of stack kStack

   _Tap _TheButton()
   _WaitUntilOpenIs true
   TestAssert "the menu opens, and stays when the finger is lifted", _IsOpen()
   TestAssertIs "it is the button's", the menuObject, "button" && quote & "Pop" & quote
   _Tap kSecondItem
   _WaitUntilOpenIs false
   TestAssertIs "the next finger is for the item that it is on", line 1 to -1 of gTouchesInMenusLog, "item2"
   TestAssert "and the menu closes", not _IsOpen()
   TestAssertIs "and is nobody's any more", the menuObject, empty

   put empty into gTouchesInMenusLog
   _Tap _TheButton()
   _WaitUntilOpenIs true
   TestAssert "it opens again", _IsOpen()
   _Tap kBelowTheItems
   _WaitUntilOpenIs false
   TestAssert "a finger beside the items closes it", not _IsOpen()
   TestAssertIs "and no item is told", gTouchesInMenusLog, empty
end _TestTheMenu

on TestAStackThatFillsTheScreen
   _TestTheMenu empty
end TestAStackThatFillsTheScreen

on TestAStackInAnotherSize
   _TestTheMenu "showAll"
end TestAStackInAnotherSize

on TestAStackInTheMiddle
   _TestTheMenu "noScale"
end TestAStackInTheMiddle
