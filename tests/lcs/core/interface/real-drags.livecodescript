script "CoreInterfaceRealDrags"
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
Things that are dragged with a mouse on the screen: text and other controls, from one to another,
and to windows of this and of another program.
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
   create stack "RealDrags"
   set the defaultStack to "RealDrags"
   set the rect of stack "RealDrags" to 100,100,700,600
   wait 50 milliseconds with messages
   KeysAndMouse "move 110 110; focus" && the windowId of stack "RealDrags"
   get WhatWasSaid()
end TestSetup

on TestTeardown
   if there is a stack sLibrary then
      KeysAndMouseStop
   end if
   choose browse tool
   if there is a stack "RealDrags" then
      delete stack "RealDrags"
   end if
   if there is a stack sLibrary then
      stop using stack sLibrary
      delete stack sLibrary
   end if
end TestTeardown

private command UseMouse pWhat
   KeysAndMouse pWhat
   TestAssertIs "done:" && pWhat, the result, empty
   set the defaultStack to "RealDrags"
end UseMouse


-- the mouse goes to a place of the card
private function Over pLoc
   return "move" && PlaceOnTheScreen(pLoc)
end Over

-- what is dragged, along these places, with the button let go at the last. What takes it is asked at
-- each place, and has to answer before it goes on
private function DragAlong
   local tWhat, tIndex
   put Over(param(1)) & "; wait 20; down 1; wait 20;" && Over((item 1 of param(1) + 3) & comma & (item 2 of param(1) + 3)) & ";" && \
         Over((item 1 of param(1) + 6) & comma & (item 2 of param(1) + 6)) & "; wait 120; " into tWhat
   repeat with tIndex = 2 to the paramCount
      put Over(param(tIndex)) & "; wait 80;" && Over((item 1 of param(tIndex) + 1) & comma & item 2 of param(tIndex)) & "; wait 80; " after tWhat
   end repeat
   return tWhat & "up 1; wait 150"
end DragAlong

-- a button that gives words to what takes it, and one that takes what it is given
private command MakeButtons
   create button "giver"
   set the rect of button "giver" to 20,20,120,60
   set the script of button "giver" to "on dragStart" & return & \
         "Say " & quote & "dragStart" & quote & return & \
         "set the dragData[" & quote & "text" & quote & "] to " & quote & "some words" & quote & return & \
         "end dragStart" & return & \
         "on dragEnd" & return & \
         "Say " & quote & "dragEnd" & quote & " && the dragAction & colon & word 3 of the dragSource & colon & word 3 of the dragDestination" & return & \
         "end dragEnd"
   create button "taker"
   set the rect of button "taker" to 200,20,300,60
   set the script of button "taker" to "on dragEnter" & return & \
         "Say " & quote & "dragEnter" & quote & return & \
         "set the dragAction to " & quote & "copy" & quote & return & \
         "end dragEnter" & return & \
         "on dragMove" & return & \
         "set the dragAction to " & quote & "copy" & quote & return & \
         "end dragMove" & return & \
         "on dragLeave" & return & \
         "Say " & quote & "dragLeave" & quote & return & \
         "end dragLeave" & return & \
         "on dragDrop" & return & \
         "Say " & quote & "dragDrop" & quote & " && the dragData[" & quote & "text" & quote & "] & colon & the dragAction" & return & \
         "end dragDrop"
end MakeButtons

on TestControlsAreDragged
   set the defaultStack to "RealDrags"
   MakeButtons
   UseMouse DragAlong("50,40", "250,40")
   TestAssertIs "to what takes it", WhatWasSaid(), "dragStart, dragEnter, dragDrop some words:copy, dragEnd copy:1003:1004"
   UseMouse DragAlong("50,40", "250,40", "250,200")
   TestAssertIs "over it, to the card", WhatWasSaid(), "dragStart, dragEnter, dragLeave, dragEnd none:1003:"
   UseMouse DragAlong("50,40", "400,200")
   TestAssertIs "to the card", WhatWasSaid(), "dragStart, dragEnd none:1003:"
   UseMouse DragAlong("50,40", "800,200")
   TestAssertIs "out of the window", WhatWasSaid(), "dragStart, dragEnd none:1003:"
   set the script of button "giver" to replaceText(the script of button "giver", "Say .dragStart.", "set the allowableDragActions to " & quote & "move,link" & quote)
   UseMouse DragAlong("50,40", "250,40")
   TestAssertIs "with a copy that is not allowed", WhatWasSaid(), "dragEnter, dragDrop some words:copy, dragEnd copy:1003:1004"
   set the script of button "giver" to empty
   UseMouse DragAlong("50,40", "250,40")
   TestAssertIs "one that has nothing to give", WhatWasSaid(), empty
end TestControlsAreDragged

-- a debugger has to get the mouse and the keys: a drag is over when a script stops at a breakpoint
on TestABreakpointEndsADrag
   set the defaultStack to "RealDrags"
   MakeButtons
   set the script of button "taker" to replaceText(the script of button "taker", "on dragEnter", "on dragEnter" & return & "breakpoint")
   UseMouse DragAlong("50,40", "250,40")
   TestAssertIs "over a control that has one", WhatWasSaid(), "dragStart, dragEnter, dragEnd none:1003:1004, dragLeave"
   UseMouse DragAlong("50,40", "400,200")
   TestAssertIs "and the next drag", WhatWasSaid(), "dragStart, dragEnd none:1003:"
end TestABreakpointEndsADrag

-- the middle of a character of a field, in the card
private function TextAt pChar, pField
   get the formattedRect of char pChar of field pField
   return (item 1 of it + item 3 of it) div 2 & comma & (item 2 of it + item 4 of it) div 2
end TextAt

private command MakeFields
   create field "one"
   set the rect of field "one" to 20,20,300,120
   create field "two"
   set the rect of field "two" to 320,20,590,120
   set the script of this card to ScriptThatSays("dragStart,dragEnter,dragLeave,dragDrop,textChanged")
end MakeFields

private command FillFields
   put "abcd efgh ijkl" & return & "second line" into field "one"
   put "other text" into field "two"
   select char 1 to 4 of field "one"
end FillFields

-- what was said (but dragEnd, which a field that gives to itself does not get), and the text of both fields after that, with what is selected
private function NowThereIs
   local tText
   put WhatWasSaid() & "; " & field "one" & " | " & field "two" & " | " & the selectedChunk into tText
   return replaceText(tText, return, "/")
end NowThereIs

-- what is expected: the same for both, and then what is there when it was moved, or copied
private function Either pAction, pBoth, pMoved, pCopied
   if pAction is "moved" then
      return pBoth & SpaceAfter(pBoth) & pMoved
   end if
   return pBoth & SpaceAfter(pBoth) & pCopied
end Either

private function SpaceAfter pText
   if pText ends with ";" then
      return space
   end if
   return empty
end SpaceAfter

on TestTextIsDragged
   local tAction, tKey, tDone, tSaid
   set the defaultStack to "RealDrags"
   MakeFields
   repeat for each item tAction in "moved,copied"
      -- (control copies)
      put empty into tKey
      put empty into tDone
      if tAction is "copied" then
         put "press Control_L; " into tKey
         put "; release Control_L" into tDone
      end if
      FillFields
      UseMouse tKey & DragAlong(TextAt(2, "one"), TextAt(12, "one")) & tDone
      put "dragStart one, dragEnter one, dragDrop one, textChanged one;" into tSaid
      TestAssertIs tAction & ", further in its field", NowThereIs(), Either(tAction, tSaid, \
            " efgh ijabcdkl/second line | other text | char 9 to 12 of field 1", \
            "abcd efgh ijabcdkl/second line | other text | char 13 to 16 of field 1")
      FillFields
      select char 11 to 14 of field "one"
      UseMouse tKey & DragAlong(TextAt(12, "one"), TextAt(2, "one")) & tDone
      TestAssertIs tAction & ", to where it came from before", NowThereIs(), Either(tAction, tSaid, \
            "abijklcd efgh /second line | other text | char 3 to 6 of field 1", \
            "abijklcd efgh ijkl/second line | other text | char 3 to 6 of field 1")
      FillFields
      UseMouse tKey & DragAlong(TextAt(2, "one"), TextAt(18, "one")) & tDone
      TestAssertIs tAction & ", to another line", NowThereIs(), Either(tAction, tSaid, \
            " efgh ijkl/secabcdond line | other text | char 15 to 18 of field 1", \
            "abcd efgh ijkl/secabcdond line | other text | char 19 to 22 of field 1")
      FillFields
      UseMouse tKey & DragAlong(TextAt(2, "one"), TextAt(12, "one"), TextAt(3, "one")) & tDone
      TestAssertIs tAction & ", to where it is", NowThereIs(), \
            "dragStart one, dragEnter one, dragDrop one; abcd efgh ijkl/second line | other text | char 1 to 4 of field 1"
      FillFields
      UseMouse tKey & DragAlong(TextAt(2, "one"), TextAt(12, "one"), TextAt(6, "two")) & tDone
      TestAssertIs tAction & ", to another field", NowThereIs(), Either(tAction, \
            "dragStart one, dragEnter one, dragLeave one, dragEnter two, dragDrop two, textChanged two", \
            ", textChanged two;  efgh ijkl/second line | other abcdtext | char 7 to 10 of field 2", \
            "; abcd efgh ijkl/second line | other abcdtext | char 7 to 10 of field 2")
      FillFields
      UseMouse tKey & DragAlong(TextAt(2, "one"), TextAt(6, "two"), "300,300") & tDone
      TestAssertIs tAction & ", to nowhere", NowThereIs(), \
            "dragStart one, dragEnter two, dragLeave two, dragLeave; abcd efgh ijkl/second line | other text | char 1 to 4 of field 1"
   end repeat
end TestTextIsDragged

on TestFieldsThatRefuse
   set the defaultStack to "RealDrags"
   MakeFields
   FillFields
   set the lockText of field "two" to true
   UseMouse DragAlong(TextAt(2, "one"), TextAt(6, "two"))
   TestAssertIs "a field that is locked", NowThereIs(), "dragStart one, dragEnter two, dragLeave two; abcd efgh ijkl/second line | other text | char 1 to 4 of field 1"
   set the lockText of field "two" to false
   FillFields
   set the script of field "two" to "on dragDrop" & return & "Say the dropChunk" & return & "end dragDrop"
   UseMouse DragAlong(TextAt(2, "one"), TextAt(6, "two"))
   TestAssertIs "a field that does it itself", NowThereIs(), "dragStart one, dragEnter two, char 7 to 6 of field 2, textChanged one;  efgh ijkl/second line | other text | char 1 to 0 of field 1"
   FillFields
   set the script of field "two" to "on dragEnter" & return & "set the dragAction to " & quote & "none" & quote & return & "end dragEnter"
   UseMouse DragAlong(TextAt(2, "one"), TextAt(6, "two"))
   TestAssertIs "a field that does not want it", NowThereIs(), "dragStart one, dragLeave two; abcd efgh ijkl/second line | other text | char 1 to 4 of field 1"
   FillFields
   set the script of field "one" to "on dragStart" & return & "end dragStart"
   UseMouse DragAlong(TextAt(2, "one"), TextAt(12, "one"))
   TestAssertIs "a field that does not give it", NowThereIs(), "; abcd efgh ijkl/second line | other text | char 3 to 2 of field 1"
   set the script of field "one" to empty
   -- (a field that is locked gives its text when it is selected)
   FillFields
   set the lockText of field "one" to true
   set the script of field "two" to empty
   select char 1 to 4 of field "one"
   UseMouse DragAlong(TextAt(2, "one"), TextAt(6, "two"))
   TestAssertIs "from a field that is locked", NowThereIs(), "dragStart one; abcd efgh ijkl/second line | other text | char 3 to 14 of field 1"
end TestFieldsThatRefuse

-- what a control gives, and says
private function ScriptThatGives pWords
   return "on dragStart" & return & "set the dragData[" & quote & "text" & quote & "] to " & quote & pWords & quote & return & \
         "end dragStart" & return & "on dragEnd" & return & "Say " & quote & "dragEnd" & quote & " && the dragAction && the short name of the target" & return & "end dragEnd"
end ScriptThatGives

on TestWhatIsDragged
   local tName
   set the defaultStack to "RealDrags"
   MakeButtons
   create field "text"
   set the rect of field "text" to 20,80,120,110
   set the lockText of field "text" to true
   create graphic "shape"
   set the filled of graphic "shape" to true
   set the rect of graphic "shape" to 20,120,120,150
   create scrollbar "bar"
   set the rect of scrollbar "bar" to 20,160,180,176
   create image "picture"
   set the rect of image "picture" to 20,190,120,220
   repeat for each item tName in "field 1,graphic 1,scrollbar 1,image 1"
      do "set the script of" && tName && "to ScriptThatGives(the short name of" && tName & ")"
      do "get the loc of" && tName
      UseMouse DragAlong(it, "250,40")
      do "put the short name of" && tName && "into tName"
      TestAssertIs tName, WhatWasSaid(), "dragEnter, dragDrop" && tName & ":copy, dragEnd copy" && tName
   end repeat
   set the script of this card to ScriptThatGives("the card")
   UseMouse DragAlong("400,300", "250,40")
   TestAssertIs "the card", WhatWasSaid(), "dragEnd none"
   set the script of this card to empty
   -- (with another tool it is the control that goes)
   choose pointer tool
   UseMouse DragAlong("70,135", "75,140")
   TestAssertIs "with the pointer tool", WhatWasSaid() && the loc of graphic "shape", " 70,135"
end TestWhatIsDragged

on TestGroupsAreDragged
   set the defaultStack to "RealDrags"
   MakeButtons
   create group "parts"
   set the rect of group "parts" to 20,100,160,240
   create button "part" in group "parts"
   set the rect of button "part" to 30,110,120,140
   set the filled of button "part" to true
   create field "long" in group "parts"
   set the rect of field "long" to 30,150,120,230
   set the lockText of field "long" to true
   set the vScrollbar of field "long" to true
   put "a" & return & "b" & return & "c" & return & "d" & return & "e" & return & "f" & return & "g" & return & "h" into field "long"
   set the script of group "parts" to ScriptThatGives("a part")
   UseMouse DragAlong("60,120", "250,40")
   TestAssertIs "a control of it", WhatWasSaid(), "dragEnter, dragDrop a part:copy, dragEnd copy part"
   UseMouse DragAlong("50,170", "250,40")
   TestAssertIs "a field of it", WhatWasSaid(), "dragEnter, dragDrop a part:copy, dragEnd copy long"
   UseMouse DragAlong("112,190", "250,40")
   TestAssertIs "but not by its scrollbar", WhatWasSaid(), empty
   UseMouse DragAlong("140,230", "250,40")
   TestAssertIs "where it has no control", WhatWasSaid(), empty
   -- a control of the group takes it too
   set the script of button "part" to the script of button "taker"
   UseMouse DragAlong("50,40", "60,120")
   TestAssertIs "to a control of it", WhatWasSaid(), "dragStart, dragEnter, dragDrop some words:copy, dragEnd copy:1003:1006"
   set the script of button "part" to empty
   set the vScrollbar of group "parts" to true
   set the height of group "parts" to 80
   UseMouse DragAlong("152,140", "250,40")
   TestAssertIs "the scrollbar of the group", WhatWasSaid(), empty
end TestGroupsAreDragged


on TestAnotherWindow
   set the defaultStack to "RealDrags"
   MakeButtons
   create stack "OtherDrags"
   set the rect of stack "OtherDrags" to 720,100,1100,400
   set the defaultStack to "OtherDrags"
   create field "other"
   set the rect of field "other" to 20,20,300,100
   put "other" into field "other"
   wait 100 milliseconds with messages
   set the defaultStack to "RealDrags"
   set the script of field "other" of stack "OtherDrags" to ScriptThatSays("dragEnter,dragLeave,dragDrop,textChanged")
   UseMouse DragAlong("50,40", "670,40")
   TestAssertIs "to a field of another window", WhatWasSaid() & "; " & field "other" of stack "OtherDrags", "dragStart, dragEnter other, dragDrop other, textChanged other, dragEnd copy:1003:1003; othsome wordser"
   UseMouse DragAlong("50,40", "670,40", "250,40")
   TestAssertIs "over it", WhatWasSaid() & "; " & field "other" of stack "OtherDrags", "dragStart, dragEnter other, dragLeave other, dragEnter, dragDrop some words:copy, dragEnd copy:1003:1004; othsome wordser"
   set the script of button "giver" to replaceText(the script of button "giver", "Say .dragEnd.[^\n]*", "delete stack " & quote & "OtherDrags" & quote)
   UseMouse DragAlong("50,40", "670,40")
   TestAssertIs "and it goes", WhatWasSaid() & "; " & there is a stack "OtherDrags", "dragStart, dragEnter other, dragDrop other, textChanged other; false"
end TestAnotherWindow
