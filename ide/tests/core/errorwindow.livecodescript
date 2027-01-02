script "CoreErrorWindow"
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

-- OXT-Beyond: the warning signs in the window that shows a script's error:
-- a yellow one for the last error, a grey one for those before it. They
-- are drawn on white, and stood on a white square in the dark appearance.
-- And its title: it had none, so its title bar showed its name inside the
-- IDE.

constant kStack = "OXTErrorWindowProbe"
constant kYellow = 202696
constant kGrey = 202697
constant kDarkOffset = 1000000

local sDark, sRect, sScreenRect

on TestSetup
   put revIDEGetPreference("cErrorDisplayRect") into sRect
   put revIDEGetPreference("cErrorDisplayScreenRect") into sScreenRect
end TestSetup

on TestTeardown
   __Dark false
   if there is a stack "revErrorDisplay" then close stack "revErrorDisplay"
   if kStack is among the lines of the mainStacks then
      revIDESetUnedited kStack
      delete stack kStack
   end if
   revIDESetPreference "cErrorDisplayRect", sRect
   revIDESetPreference "cErrorDisplayScreenRect", sScreenRect
end TestTeardown

-- the dark appearance is stood in for (_darkdesktop.livecodescript)
private command __Dark pDark
   local tFile
   if sDark is not empty then remove the script of sDark from back
   put empty into sDark
   if pDark then
      set the itemDelimiter to slash
      put item 1 to -3 of the filename of this me & "/_darkdesktop.livecodescript" into tFile
      put the long id of stack tFile into sDark
      insert the script of sDark into back
   end if
end __Dark

-- A script of the test's button that fails, and the window that says so
private command __Fail
   local tButton, tError
   if there is not a stack kStack then create stack kStack
   set the defaultStack to kStack
   if there is not a button "Fails" of card 1 of stack kStack then create button "Fails"
   put the long id of button "Fails" of card 1 of stack kStack into tButton
   set the script of tButton to "on oxtFail" & return & "   put 1 into field " & quote & "none" & quote & return & "end oxtFail"
   try
      dispatch "oxtFail" to tButton
   catch tError
   end try
   TestAssert "the script fails", tError is not empty
   -- (where the window was and how large the screen was then: without a
   -- display the screen is 0 by 0, and the window divides by its size)
   revIDESetPreference "cErrorDisplayRect", empty
   revIDESetPreference "cErrorDisplayScreenRect", empty
   revIDEErrorDialog tError, empty
   wait 500 milliseconds with messages
   TestSendWaitingMessages
end __Fail

private command __CancelWaiting
   local tMessage
   repeat for each line tMessage in the pendingMessages
      if item 3 of tMessage is "oxtLineColors" then cancel item 1 of tMessage
   end repeat
end __CancelWaiting

private function __Sign pLine
   if there is not a stack "revErrorDisplay" then return "no window"
   return the imageSource of char 1 of line pLine of field "Error" of group "errorDisplay" of stack "revErrorDisplay"
end __Sign

on TestTheSigns
   local tDark, tOffset
   repeat for each item tDark in "false,true"
      __Dark tDark
      put 0 into tOffset
      if tDark then put kDarkOffset into tOffset
      __Fail
      TestDiagnostic "dark" && tDark & ": the sign is" && __Sign(1)
      TestAssert "dark" && tDark & ": the last error has the yellow sign", __Sign(1) is kYellow + tOffset
      -- 20 seconds after an error the window gives it the grey sign: here
      -- at once, and with no other error waiting for its turn, as each of
      -- those moves the line on by an error's six
      __CancelWaiting
      send "revLineColors" to stack "revErrorDisplay"
      TestAssert "dark" && tDark & ": an error before it has the grey one", __Sign(1) is kGrey + tOffset
      close stack "revErrorDisplay"
   end repeat
end TestTheSigns

on TestItsTitle
   __Fail
   TestDiagnostic "the title is" && quote & the title of stack "revErrorDisplay" & quote
   TestAssert "the window has a title of its own", the title of stack "revErrorDisplay" is "Script Error"
   __CancelWaiting
end TestItsTitle

-- Where the window was is kept with the size the screen had then, and that
-- is 0 by 0 when there was no display. The window divided by it, and opened
-- with nothing in it
on TestAfterAScreenWithoutASize
   local tError
   if there is a stack "revErrorDisplay" then
      close stack "revErrorDisplay"
      if there is a group "errorDisplay" of stack "revErrorDisplay" then delete group "errorDisplay" of stack "revErrorDisplay"
   end if
   revIDESetPreference "cErrorDisplayRect", "40,60,640,400"
   revIDESetPreference "cErrorDisplayScreenRect", "0,0,0,0"
   try
      send "preOpenStack" to stack "revErrorDisplay"
   catch tError
   end try
   unlock messages
   TestDiagnostic "the error is" && quote & tError & quote
   TestAssert "the window opens without an error", tError is empty
   TestAssert "it has its field", there is a field "Error" of group "errorDisplay" of stack "revErrorDisplay"
   TestAssert "it is where it was", the rect of stack "revErrorDisplay" is "40,60,640,400"
end TestAfterAScreenWithoutASize
