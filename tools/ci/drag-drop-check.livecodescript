script "oxt_drag_drop_check"
-- Copyright (C) 2026 OXT-Beyond contributors.
--
-- This file is part of OXT-Beyond.
--
-- OXT-Beyond is free software; you can redistribute it and/or modify it under
-- the terms of the GNU General Public License v3 as published by the Free
-- Software Foundation.
--
-- OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
-- WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
-- FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
-- details.
--
-- You should have received a copy of the GNU General Public License
-- along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.

-- The stack of tools/ci/drag_drop_check.py: things to drag and places to
-- drop them, each in a window of its own, so that a drag goes from one
-- window to another of this program, or of a second program that runs this
-- stack too.
--
-- Environment: OXT_DND_LOG (the file the lines go to) and OXT_DND_AT (the
-- left,top on the screen of the first window; the second is 300 pixels to
-- its right). Each window is 260 by 280. The things to drag are the labels
-- Text, Styled, Files (two of them) and File (one), their middles 40, 100,
-- 160 and 220 pixels below the top of the first window and 130 from its left.
-- The places to drop are Takes and Refuses, 60 and 160 pixels below the top of
-- the second. With OXT_DND_COPIES the program has copied that text.
--
-- The lines, one per message: START thing; ENTER, LEAVE and DROP place;
-- DROP's parts, each on a line of its own (PART place kind value), and the
-- text on the clipboard then (CLIPBOARD text); END thing dragAction.

on startup
   insert the script of me into back
   local tLeft, tTop
   put item 1 of $OXT_DND_AT into tLeft
   put item 2 of $OXT_DND_AT into tTop

   create stack "DragFrom"
   set the rect of stack "DragFrom" to tLeft, tTop, tLeft + 260, tTop + 280
   set the defaultStack to "DragFrom"
   dndThing "Text", 40
   dndThing "Styled", 100
   dndThing "Files", 160
   dndThing "File", 220

   create stack "DropOn"
   set the rect of stack "DropOn" to tLeft + 300, tTop, tLeft + 560, tTop + 280
   set the defaultStack to "DropOn"
   dndPlace "Takes", 60
   dndPlace "Refuses", 160

   go stack "DragFrom"
   go stack "DropOn"
   if $OXT_DND_COPIES is not empty then
      set the clipboardData["text"] to $OXT_DND_COPIES
   end if
   logLine "READY"
end startup

private command dndThing pName, pMiddle
   create field pName
   set the style of field pName to "opaque"
   set the lockText of field pName to true
   set the traversalOn of field pName to false
   set the text of field pName to pName
   set the rect of field pName to 30, pMiddle - 20, 230, pMiddle + 20
end dndThing

private command dndPlace pName, pMiddle
   create graphic pName
   set the style of graphic pName to "rectangle"
   set the filled of graphic pName to true
   set the rect of graphic pName to 30, pMiddle - 40, 230, pMiddle + 40
end dndPlace

on dragStart
   local tThing
   put the short name of the target into tThing
   set the allowableDragActions to "copy,move"
   switch tThing
      case "Text"
         set the dragData["text"] to "Plain words, caf" & numToCodepoint(233)
         break
      case "Styled"
         set the dragData["html"] to "<p>Some <b>bold</b> words</p>"
         break
      case "Files"
         set the dragData["files"] to "/etc/hostname" & return & "/etc/hosts"
         break
      case "File"
         set the dragData["files"] to "/etc/hostname"
         break
   end switch
   logLine "START" && tThing
end dragStart

on dragEnter
   logLine "ENTER" && the short name of the target
end dragEnter

on dragMove
   if the short name of the target is "Takes" then
      set the dragAction to "copy"
   else
      set the dragAction to "none"
   end if
end dragMove

on dragLeave
   logLine "LEAVE" && the short name of the target
end dragLeave

on dragDrop
   local tPlace, tKeys, tKind, tPart
   put the short name of the target into tPlace
   logLine "DROP" && tPlace
   put the keys of the dragData into tKeys
   repeat for each item tKind in "text,html,files"
      if tKind is among the lines of tKeys then
         put the dragData[tKind] into tPart
         replace return with "|" in tPart
         logLine "PART" && tPlace && tKind && tPart
      end if
   end repeat
   logLine "CLIPBOARD" && the clipboardData["text"]
end dragDrop

on dragEnd
   logLine "END" && the short name of the target && the dragAction
end dragEnd

on logLine pLine
   open file $OXT_DND_LOG for "UTF-8" append
   write pLine & linefeed to file $OXT_DND_LOG
   close file $OXT_DND_LOG
end logLine
