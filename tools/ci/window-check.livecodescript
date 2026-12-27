script "OXTWindowCheck"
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

-- The part of tools/ci/window_check.py that runs in the engine: it makes the stacks
-- of a scenario, says what a script sees of them, and notes each message about a
-- window. clipboard-exchange-check.livecodescript does the steps of the check, and
-- uses this as a library.

constant kMessages = "preOpenStack,openStack,preOpenCard,openCard,closeCard,closeStackRequest,closeStack,destroyStack,deleteStack,resizeStack,moveStack,suspendStack,resumeStack,suspend,resume,iconifyStack,unIconifyStack,desktopChanged,openField,closeField,exitField,focusIn,focusOut,mouseDown,mouseUp,rawKeyDown,shutdownRequest,mouseDownInBackdrop,mouseUpInBackdrop"
constant kStacks = "Main,Other,Third,Dialog,Palette"

-- What has come, when the last of it did, what a script saw of each stack and of all of
-- them the last time, and where each stack is known to be
local sGot, sLast, sSeen, sPlace

on windowCheckStart
   local tScript, tMessage
   create invisible stack "Messages"
   -- (a front script, which sees each message before the stack has it)
   repeat for each item tMessage in kMessages
      put "on " & tMessage & " p1, p2, p3, p4" & return & \
            "windowCheckNote " & quote & tMessage & quote & ", the long id of the target, p1, p2, p3, p4" & return & \
            "pass " & tMessage & return & "end " & tMessage & return after tScript
   end repeat
   -- (a popup that an object opens, whose script need not run for it: the steps go on
   -- while it is open, and a stack whose script runs cannot be deleted)
   put "on windowCheckPopup pStack, pAt" & return & "popup stack pStack at pAt" & return & \
         "end windowCheckPopup" & return after tScript
   set the script of stack "Messages" to tScript
   insert the script of stack "Messages" into front
   put the milliseconds into sLast
end windowCheckStart

on windowCheckNote pMessage, pTarget, p1, p2, p3, p4
   local tStack, tValues
   put word -1 of pTarget into tStack
   replace quote with empty in tStack
   if tStack is not among the items of kStacks then
      -- (what is about the whole program can go to the defaultStack)
      if pMessage is not among the items of "suspend,resume,desktopChanged,shutdownRequest" then
         exit windowCheckNote
      end if
      put "another stack" into tStack
   end if
   -- (the steps go on while a dialog is open)
   if pMessage is "openStack" and the mode of stack tStack is among the items of "5,6,8" then
      send "doStepsWhileOpen" && quote & tStack & quote to stack "Exchange" in 1 millisecond
   end if
   if pMessage is "preOpenStack" then
      put the topLeft of stack tStack into sPlace[tStack]
   else if pMessage is "moveStack" then
      -- (one that opens can be told that it has moved to where it is: when the window
      -- manager puts its frame around it, the window is somewhere else for a moment)
      if sPlace[tStack] is p1 & "," & p2 then
         exit windowCheckNote
      end if
      put p1 & "," & p2 into sPlace[tStack]
   end if
   put p1 & "," & p2 & "," & p3 & "," & p4 into tValues
   repeat while the last char of tValues is ","
      delete the last char of tValues
   end repeat
   if tValues is not empty then put "(" & tValues & ")" into tValues
   put pMessage & tValues && "of" && tStack & return after sGot
   put the milliseconds into sLast
end windowCheckNote

-- A line that a step of the check writes among the messages
on windowCheckSay pText
   if pText is empty then put "(nothing)" into pText
   put shown(pText) & return after sGot
end windowCheckSay

-- A line of script that runs when the step is over: one that opens a dialog does not end
-- before that is closed
on windowCheckLater pLine
   send "windowCheckDo" && quote & urlEncode(pLine) & quote to me in 10 milliseconds
end windowCheckLater

on windowCheckDo pLine
   local tError
   try
      do urlDecode(pLine)
   catch tError
      windowCheckSay "ERROR" && line 1 of tError
   end try
   put "done:" && urlDecode(pLine) & return after sGot
end windowCheckDo

-- Waits until nothing has come for a moment
on windowCheckSettle
   put the milliseconds into sLast
   repeat until the milliseconds - sLast > 150
      wait 10 milliseconds with messages
   end repeat
end windowCheckSettle

-- What has come since the last time, once nothing comes any more
function windowCheckGot
   local tGot
   put sGot into tGot
   put empty into sGot
   if tGot is not empty then delete the last char of tGot
   return tGot
end windowCheckGot

-- The stacks of a scenario

-- One that is closed, as if it were on disk
on makeStack pName, pRect, pColor
   lock messages
   create invisible stack pName
   set the title of stack pName to pName
   set the rect of stack pName to pRect
   set the backgroundColor of stack pName to pColor
   set the name of card 1 of stack pName to toLower(pName)
   close stack pName
   set the visible of stack pName to true
   unlock messages
   set the defaultStack to "Exchange"
end makeStack

-- New stacks, one after the other: how many of them have the rect that a script gave them
on windowCheckMany pCount
   local tNumber, tRight
   lock messages
   repeat with tNumber = 1 to pCount
      create stack ("Many" & tNumber)
      set the rect of stack ("Many" & tNumber) to 200,150,500,350
      go stack ("Many" & tNumber)
      wait tNumber mod 7 * 5 milliseconds with messages
   end repeat
   wait 500 milliseconds with messages
   -- (a window manager with much to do takes longer until each has its place)
   repeat 60 times
      put 0 into tRight
      repeat with tNumber = 1 to pCount
         if the rect of stack ("Many" & tNumber) is "200,150,500,350" then
            add 1 to tRight
         end if
      end repeat
      if tRight is pCount then exit repeat
      wait 50 milliseconds with messages
   end repeat
   repeat with tNumber = 1 to pCount
      delete stack ("Many" & tNumber)
   end repeat
   unlock messages
   windowCheckSay tRight && "of" && pCount && "new stacks have the rect that a script gave them"
end windowCheckMany

-- An image for the windowShape of stack "Main": its left half, but for a part that is seen
-- through at the top of it
on makeShape
   local tPixels, tAlpha, tRow, tColumn
   repeat 300 times
      put numToByte(255) & numToByte(0) & numToByte(0) & numToByte(0) after tRow
   end repeat
   repeat 200 times
      put tRow after tPixels
   end repeat
   put empty into tRow
   repeat with tRow = 1 to 200
      repeat with tColumn = 1 to 300
         if tColumn > 150 then
            put numToByte(0) after tAlpha
         else if tRow <= 50 then
            put numToByte(128) after tAlpha
         else
            put numToByte(255) after tAlpha
         end if
      end repeat
   end repeat
   set the defaultStack to "Main"
   create invisible image "shape"
   set the rect of image "shape" to 0,0,300,200
   set the imageData of image "shape" to tPixels
   set the alphaData of image "shape" to tAlpha
   set the defaultStack to "Exchange"
end makeShape

-- An image for the backdrop, of four colors
on makeTile
   local tPixels, tRow, tColumn
   repeat with tRow = 0 to 7
      repeat with tColumn = 0 to 7
         put numToByte(0) & numToByte(255 * (tRow div 4)) & numToByte(255 * (tColumn div 4)) & numToByte(128) after tPixels
      end repeat
   end repeat
   set the defaultStack to "Main"
   create invisible image "tile"
   set the rect of image "tile" to 0,0,8,8
   set the imageData of image "tile" to tPixels
   set the defaultStack to "Exchange"
end makeTile

-- A field that has the keyboard
on makeField
   set the defaultStack to "Main"
   create field "text"
   set the rect of field "text" to 10,10,200,60
   put "one" into field "text"
   select after text of field "text"
   set the defaultStack to "Exchange"
end makeField

function windowCheckField
   return "the text is" && field "text" of card 1 of stack "Main" & ", selected is" && the selectedChunk & \
         ", the keyboard has" && word 1 to 2 of the focusedObject
end windowCheckField

on windowCheckEnd
   local tStack
   lock messages
   set the backdrop to "none"
   repeat for each item tStack in kStacks
      if there is a stack tStack then
         delete stack tStack
      end if
   end repeat
   unlock messages
   set the defaultStack to "Exchange"
   put empty into sSeen
   put empty into sPlace
   put empty into sGot
end windowCheckEnd

-- What a script sees of the stacks, where it is something else than the last time
on windowCheckLook
   local tStack, tNow
   repeat for each item tStack in kStacks
      put aboutStack(tStack) into tNow
      if tNow is not sSeen[tStack] then
         put "a script sees" && tStack & ":" && tNow & return after sGot
         put tNow into sSeen[tStack]
      end if
      if there is a stack tStack then
         put the topLeft of stack tStack into sPlace[tStack]
      end if
   end repeat
   put "open are" && openOnes() & "; the topStack is" && nameOf(the topStack) into tNow
   put ", the defaultStack" && nameOf(the defaultStack) after tNow
   if tNow is not sSeen["all"] then
      put tNow & return after sGot
      put tNow into sSeen["all"]
   end if
end windowCheckLook

-- How many windows there should be on the screen, as far as a script knows
function windowCheckWindows
   local tStack, tCount
   put 0 into tCount
   repeat for each item tStack in kStacks
      if there is no stack tStack then next repeat
      if the mode of stack tStack is not 0 and the visible of stack tStack and not the iconic of stack tStack then
         add 1 to tCount
      end if
   end repeat
   if the backdrop is not "none" then
      add 1 to tCount
   end if
   return tCount
end windowCheckWindows

private function openOnes
   local tLine, tOut
   repeat for each line tLine in the openStacks
      if tLine is among the items of kStacks then
         put tLine & "," after tOut
      end if
   end repeat
   if tOut is empty then return "none"
   delete the last char of tOut
   return tOut
end openOnes

private function nameOf pStack
   replace quote with empty in pStack
   if word 1 of pStack is "stack" then
      put word 2 of pStack into pStack
   end if
   if pStack is empty then return "none"
   return pStack
end nameOf

private function aboutStack pName
   local tOut, tRect, tFrame, tSide, tIsAtBottom
   if there is no stack pName then
      return empty
   end if
   put the rect of stack pName into tRect
   put item 3 of tRect - item 1 of tRect & "x" & item 4 of tRect - item 2 of tRect && \
         "at" && item 1 to 2 of tRect into tOut
   if the mode of stack pName is 0 then
      return tOut & ", closed"
   end if
   put the effective rect of stack pName into tFrame
   -- (a palette that is minimized is where Windows has the next free place for it)
   put the platform is "win32" and the iconic of stack pName and item 1 of tFrame > -32000 into tIsAtBottom
   repeat with tSide = 1 to 4
      put abs(item tSide of tFrame - item tSide of tRect) into item tSide of tFrame
   end repeat
   if tIsAtBottom then
      put ", at the bottom of the screen" after tOut
   else
      put ", frame" && tFrame after tOut
   end if
   put ", mode" && the mode of stack pName after tOut
   if not the visible of stack pName then put ", not visible" after tOut
   if the iconic of stack pName then put ", iconic" after tOut
   if the fullscreen of stack pName then put ", full screen" after tOut
   if the windowId of stack pName is 0 or the windowId of stack pName is empty then
      put ", without a window" after tOut
   end if
   return tOut
end aboutStack

private function shown pText
   local tShown, tChar
   repeat for each codeunit tChar in pText
      if codepointToNum(tChar) < 32 or codepointToNum(tChar) > 126 then
         put "<" & codepointToNum(tChar) & ">" after tShown
      else
         put tChar after tShown
      end if
   end repeat
   return tShown
end shown
