script "CoreInterfaceKeysAndMouseLibrary"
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
Keys and a mouse for tests in a window on Linux, as the system sends them: the commands click,
drag and type do not go that way. _keys-and-mouse.py has what can be said to them.

A test starts using this stack and calls KeysAndMouseStart, and KeysAndMouseStop at the end.
*/

local sProgram, sLog, sUnread

-- Returns why there is none. (Of another screen than the one of this program, if one is given)
function KeysAndMouseStart pDisplay
   put the filename of me into sProgram
   set the itemDelimiter to slash
   put "_keys-and-mouse.py" into item -1 of sProgram
   put "python3" && quote & sProgram & quote into sProgram
   if pDisplay is not empty then
      put "env DISPLAY=" & pDisplay & space before sProgram
   end if
   put empty into sLog
   put 0 into sUnread
   open process sProgram for text update
   if the result is not empty then
      return the result
   end if
   KeysAndMouse "wait 0"
   return the result
end KeysAndMouseStart

command KeysAndMouseStop
   -- (no key stays down for the next one)
   if sProgram is among the lines of the openProcesses then
      close process sProgram
      wait 10 milliseconds with messages
   end if
end KeysAndMouseStop

-- Do this, and then let the engine have it. What went wrong is the result
command KeysAndMouse pWhat
   local tAnswer, tEnd, tLines
   KeysAndMouseMeanwhile pWhat
   put sUnread into tLines
   put 0 into sUnread
   put the milliseconds + 20000 into tEnd
   repeat until the number of lines of tAnswer is tLines and the last char of tAnswer is return
      if the milliseconds > tEnd then
         return "no answer"
      end if
      wait 2 milliseconds with messages
      read from process sProgram until empty
      put it after tAnswer
   end repeat
   wait 20 milliseconds with messages
   filter tAnswer without "done"
   return line 1 of tAnswer
end KeysAndMouse

-- what it says when it was asked for something
function KeysAndMouseAsked pWhat
   KeysAndMouse pWhat
   return word 2 to -1 of the result
end KeysAndMouseAsked

-- what happens while the script waits for something else, such as a menu that it opens
command KeysAndMouseMeanwhile pWhat
   write pWhat & return to process sProgram
   add 1 to sUnread
end KeysAndMouseMeanwhile

-- The place of a stack, as a place of the screen that the mouse goes to
function PlaceOnTheScreen pLoc
   return replaceText(globalLoc(pLoc), comma, space)
end PlaceOnTheScreen

-- What the window of the defaultStack shows that is not what it shows when all of it is drawn again: empty, or how many pixels
-- there are and where. (Set the blinkRate to 60000 before: the caret of a field is not to blink in between)
function WhatIsNotDrawn
   local tShown, tColor, tAnew, tWidth, tPixel, tNumber, tX, tY, tLeft, tTop, tRight, tBottom
   put PictureOnTheScreen() into tShown
   put the backgroundColor of this card into tColor
   lock screen
   set the backgroundColor of this card to "1,2,3"
   set the backgroundColor of this card to tColor
   unlock screen
   put PictureOnTheScreen() into tAnew
   if tShown is tAnew then
      return empty
   end if
   put the width of this stack into tWidth
   put 0 into tNumber
   repeat with tPixel = 0 to length(tAnew) div 4 - 1
      if byte tPixel * 4 + 1 to tPixel * 4 + 4 of tShown is byte tPixel * 4 + 1 to tPixel * 4 + 4 of tAnew then
         next repeat
      end if
      add 1 to tNumber
      put tPixel mod tWidth into tX
      put tPixel div tWidth into tY
      if tNumber is 1 then
         put tX into tLeft
         put tX into tRight
         put tY into tTop
      end if
      put min(tLeft, tX) into tLeft
      put max(tRight, tX) into tRight
      put tY into tBottom
   end repeat
   return tNumber && "pixels from" && tLeft & comma & tTop && "to" && tRight & comma & tBottom
end WhatIsNotDrawn

private function PictureOnTheScreen
   local tPicture, tImage
   wait 0 milliseconds with messages
   import snapshot from rect (globalLoc("0,0"), globalLoc(the width of this stack & comma & the height of this stack))
   put it into tImage
   put the imageData of tImage into tPicture
   delete tImage
   return tPicture
end PictureOnTheScreen

-- What the objects have said, as a list with a comma between them, and empty from now on
function WhatWasSaid
   local tLog
   put sLog into tLog
   put empty into sLog
   return char 1 to -3 of tLog
end WhatWasSaid

-- (a card is not named, as most of them have no name)
command Say pWhat
   put word 1 to -1 of replaceText(replaceText(pWhat, "card id [0-9]+$", empty), " +", space) & ", " after sLog
end Say

-- A script with a handler for each of these messages, which says its name and its parameters,
-- and then what it is the message of
function ScriptThatSays pMessages
   local tScript, tMessage
   repeat for each item tMessage in pMessages
      put "on" && tMessage && "pOne, pTwo" & return & \
            "Say" && quote & tMessage & quote && "&& pOne && pTwo && the short name of the target" & return & \
            "pass" && tMessage & return & "end" && tMessage & return after tScript
   end repeat
   return tScript
end ScriptThatSays
