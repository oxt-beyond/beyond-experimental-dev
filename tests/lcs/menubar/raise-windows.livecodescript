script "TestMenubarRaiseWindows"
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

-- The windows the IDE's menu bar shows, and so raises, each time one of the
-- IDE's stacks gets the keyboard (mbFixUpRestoreState in
-- ide/Toolset/palettes/menubar/revmenubar.livecodescript). Under Xfce's
-- window manager, which gives a raised window the keyboard, the Tools palette
-- and the Inspector took it from each other for ever: one click on Inspector
-- and the IDE answered no other (0.2.9). These check which windows it shows:
-- all of them as before, only the ones that do not show where a raised window
-- gets the keyboard, and that it notices such a circle by itself.
-- tools/ci/palette_keyboard_check.py runs the IDE under that window manager.
--
-- The menu bar's script has syntax that compiles only in the IDE, so these
-- handlers are compiled on their own, from its file, as the script of a
-- button, with the IDE library's part of it in their place in the message
-- path (the card), and with the command that shows a window writing down
-- which one it was given.

constant kMenubarStack = "revMenubar"
constant kEditor = "revNewScriptEditor 1"
constant kInspector = "revPropertyInspector 1"
constant kTools = "revTools"

local sMenubar

on TestSetup
   local tText, tStart, tEnd, tShow
   if there is a stack kMenubarStack or there is a stack kTools then
      throw "the IDE's own stacks are open"
   end if
   put textDecode(url ("binfile:" & TestGetIDERepositoryPath() & \
         "/Toolset/palettes/menubar/revmenubar.livecodescript"), "UTF-8") into tText
   -- (a checkout on Windows ends its lines with CR LF)
   replace numToChar(13) & numToChar(10) with return in tText
   put offset(return & "constant kMbRestoredStacks", tText) into tStart
   put "end mbMakeStackVisible" & return into tShow
   put offset(return & tShow, tText, tStart) into tEnd
   if tStart is 0 or tEnd is 0 then
      throw "the handlers are not there"
   end if
   put char tStart + 1 to tStart + tEnd + length(tShow) of tText into tText
   -- the command that shows a window
   put "command mbMakeStackVisible pStack" into tShow
   if offset(return & tShow & return, tText) is 0 then
      throw "the command that shows a window is not there"
   end if
   replace return & tShow & return with return & tShow & return & \
         "put pStack & comma after sShown" & return in tText

   create invisible stack kMenubarStack
   create invisible stack kEditor
   create invisible stack kInspector
   create invisible stack kTools
   set the defaultStack to kMenubarStack
   set the script of this card to __LibraryScript()
   TestAssert "the library's part compiles", the result is empty
   create button "menubar"
   put the long id of button "menubar" into sMenubar
   set the script of sMenubar to "local sShown" & return & tText & return & __ReadScript()
   TestAssert "the handlers compile", the result is empty
end TestSetup

on TestTeardown
   local tStack
   repeat for each item tStack in kMenubarStack & comma & kEditor & comma & kInspector & comma & kTools
      if there is a stack tStack then delete stack tStack
   end repeat
end TestTeardown

private function __LibraryScript
   return "local sTakes" & return & \
         "function revIDERaisedWindowTakesKeyboard" & return & \
         "return sTakes is true" & return & \
         "end revIDERaisedWindowTakesKeyboard" & return & \
         "command revIDESetRaisedWindowTakesKeyboard pTakes" & return & \
         "put pTakes into sTakes" & return & \
         "end revIDESetRaisedWindowTakesKeyboard"
end __LibraryScript

private function __ReadScript
   return "function shownSoFar" & return & \
         "local tShown" & return & \
         "put sShown into tShown" & return & \
         "put empty into sShown" & return & \
         "return char 1 to -2 of tShown" & return & \
         "end shownSoFar"
end __ReadScript

-- The windows shown when pStack has got the keyboard
private function __Shown pStack
   dispatch "mbFixUpRestoreState" to sMenubar with pStack
   dispatch function "shownSoFar" to sMenubar
   return the result
end __Shown

private command __Is pWhat, pActual, pExpected
   if pActual is not pExpected then
      TestDiagnostic pWhat & ": expected" && quote & pExpected & quote & ", got" && \
            quote & pActual & quote
   end if
   TestAssert pWhat, pActual is pExpected
end __Is

private command __Show pStacks
   local tStack
   repeat for each item tStack in kEditor & comma & kInspector & comma & kTools
      set the visible of stack tStack to tStack is among the items of pStacks
   end repeat
end __Show

private function __All
   return kEditor & comma & kInspector & comma & kTools
end __All

-- As before everywhere else: each of them, also the ones that show
on TestAllAreRaised
   __Show kTools
   __Is "for a stack of the user's", __Shown("Untitled 1"), __All()
   __Is "for the menu bar", __Shown(kMenubarStack), __All()
   __Is "for one of them", __Shown(kTools), __All()
   __Is "for a caller of the old name, which gives no stack", __Shown(empty), __All()
end TestAllAreRaised

-- Where a raised window gets the keyboard: the ones that do not show
on TestShownOnesAreLeftWhereTheKeyboardGoesToThem
   dispatch "revIDESetRaisedWindowTakesKeyboard" to sMenubar with true
   __Show kTools
   __Is "the two that do not show", __Shown("Untitled 1"), kEditor & comma & kInspector
   __Show __All()
   __Is "none", __Shown("Untitled 1"), empty
   __Show empty
   __Is "all of them", __Shown("Untitled 1"), __All()
end TestShownOnesAreLeftWhereTheKeyboardGoesToThem

-- How many times in a row the windows are raised as the Inspector and the
-- Tools palette get the keyboard in turn after another stack, up to pTimes.
-- After each pEvery times another stack gets it (pPause empty), or nothing
-- does for pPause milliseconds
private function __RaisedInTurn pTimes, pEvery, pPause
   local tTurn, tRaised
   get __Shown("Untitled 1")
   put 0 into tRaised
   repeat with tTurn = 1 to pTimes
      if __Shown(item (tTurn mod 2) + 2 of __All()) is not __All() then exit repeat
      add 1 to tRaised
      if pEvery is empty or tTurn mod pEvery is not 0 then next repeat
      if pPause is empty then
         get __Shown("Untitled 1")
      else
         wait pPause milliseconds
      end if
   end repeat
   return tRaised
end __RaisedInTurn

-- One takes the keyboard from the other, each time at once: the eighth time
-- they are left where they are, and from then on
on TestACircleIsNoticed
   __Show __All()
   __Is "raised seven times", __RaisedInTurn(20), 7
   __Is "nor for the stack that is clicked then", __Shown("Untitled 1"), empty
end TestACircleIsNoticed

-- A hand that goes from one to the other is not taken for that
on TestHandsAreNotACircle
   __Show __All()
   __Is "with another stack between them now and then", __RaisedInTurn(20, 7), 20
   __Is "with a pause now and then", __RaisedInTurn(10, 5, 550), 10
end TestHandsAreNotACircle
