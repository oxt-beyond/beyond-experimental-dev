script "CoreInterfaceCloneStack"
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

-- What a clone of a stack gets from it.

on TestTearDown
   local tName
   repeat for each item tName in "CloneStack,CloneStackCopy"
      if there is a stack tName then
         delete stack tName
      end if
   end repeat
end TestTearDown

private function _LinkColors pStack
   return the linkColor of stack pStack & "/" & the linkHiliteColor of stack pStack & "/" & \
         the linkVisitedColor of stack pStack
end _LinkColors

-- A stack can have each of its three link colors or not. The engine ended when
-- there was a linkHiliteColor and no linkVisitedColor, and a linkVisitedColor
-- without a linkHiliteColor lost its name.
on TestCloneStackLinkColors
   local tSet, tColors
   repeat for each item tSet in "none,link,hilite,visited,link hilite,link visited,hilite visited,link hilite visited"
      create stack "CloneStack"
      if "link" is among the words of tSet then
         set the linkColor of stack "CloneStack" to "green"
      end if
      if "hilite" is among the words of tSet then
         set the linkHiliteColor of stack "CloneStack" to "red"
      end if
      if "visited" is among the words of tSet then
         set the linkVisitedColor of stack "CloneStack" to "navy"
      end if
      put _LinkColors("CloneStack") into tColors

      clone stack "CloneStack"
      set the name of it to "CloneStackCopy"
      TestAssertIs "its link colors:" && tSet, _LinkColors("CloneStackCopy"), tColors

      set the linkColor of stack "CloneStackCopy" to "white"
      set the linkHiliteColor of stack "CloneStackCopy" to "white"
      set the linkVisitedColor of stack "CloneStackCopy" to "white"
      TestAssertIs "which are its own:" && tSet, _LinkColors("CloneStack"), tColors
      delete stack "CloneStackCopy"
      delete stack "CloneStack"
   end repeat
end TestCloneStackLinkColors
