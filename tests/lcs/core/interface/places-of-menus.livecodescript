script "CoreInterfacePlacesOfMenus"
/*
Copyright (C) 2027 OXT-Beyond contributors.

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
Where a stack opens that is a menu, a menu in a menu or a drawer: in the middle of the screen, and
at its edges, where there is no room for it where it belongs. Every place is the one that the
released engines gave it (0.2.10).
*/

-- what is left free between a menu and the edge of the screen
constant kSpace = 8

local sLibrary, sInterval

on TestSetup
   local tProblem, tName
   TestSkipIfNot "ui"
   TestSkipIfNot "platform", "Linux"
   put the doubleClickInterval into sInterval
   put the effective filename of me into sLibrary
   set the itemDelimiter to slash
   put "_keys-and-mouse.livecodescript" into item -1 of sLibrary
   start using stack sLibrary
   put KeysAndMouseStart() into tProblem
   if tProblem is not empty then
      throw "there is no mouse:" && tProblem
   end if
   repeat for each item tName in "PlacesMenu/PlacesSubmenu/PlacesOwner"
      create stack tName
      create button "more" in card 1 of stack tName
   end repeat
   set the style of button "more" of stack "PlacesMenu" to "menu"
   set the menuMode of button "more" of stack "PlacesMenu" to "cascade"
   set the autoArm of button "more" of stack "PlacesMenu" to true
   set the menuName of button "more" of stack "PlacesMenu" to "stack" && quote & "PlacesSubmenu" & quote
   set the rect of button "more" of stack "PlacesMenu" to 2,2,70,22
   close stack "PlacesSubmenu"
   close stack "PlacesMenu"
   set the rect of button "more" of stack "PlacesOwner" to 20,20,120,44
   -- (a press at the same place soon after the last one is a mouseDown, too)
   set the doubleClickInterval to 1
   wait 50 milliseconds with messages
end TestSetup

on TestTeardown
   local tName
   if there is a stack sLibrary then
      KeysAndMouseStop
   end if
   set the doubleClickInterval to sInterval
   repeat for each item tName in "PlacesSubmenu,PlacesMenu,PlacesOwner"
      if there is a stack tName then
         delete stack tName
      end if
   end repeat
   if there is a stack sLibrary then
      stop using stack sLibrary
      delete stack sLibrary
   end if
end TestTeardown

private command UseMouse pWhat
   KeysAndMouse pWhat
   TestAssertIs "done:" && pWhat, the result, empty
end UseMouse

-- A place of this stack, on the screen
private function Over pStack, pLoc
   set the defaultStack to pStack
   return "move" && PlaceOnTheScreen(pLoc)
end Over

private command SizeOf pStack, pWidth, pHeight
   set the rect of stack pStack to 400,400,400 + pWidth,400 + pHeight
end SizeOf

-- the corners of the screen, and its middle, where the stack is that the menus are of
private function Places
   local tRight, tBottom
   put item 3 of the screenRect into tRight
   put item 4 of the screenRect into tBottom
   return "300,300" & return & tRight - 220 & comma & tBottom - 174 & return & -60 & comma & 300 & return & \
         500 & comma & -40 & return & 20 & comma & tBottom - 124 & return
end Places

private command PutOwnerAt pPlace
   set the rect of stack "PlacesOwner" to item 1 of pPlace, item 2 of pPlace, item 1 of pPlace + 200, item 2 of pPlace + 100
   wait 10 milliseconds with messages
end PutOwnerAt

-- This menu is opened by a press on the button, and is there when this ends
private command OpenMenu pCommand
   set the script of button "more" of stack "PlacesOwner" to "on mouseDown" & return & pCommand & return & "end mouseDown"
   UseMouse Over("PlacesOwner", "70,32") & "; down 1; wait 15"
end OpenMenu

private command CloseMenu
   UseMouse "up 1;" && Over("PlacesOwner", "180,90") & "; down 1; up 1; wait 5"
   close stack "PlacesSubmenu"
   close stack "PlacesMenu"
end CloseMenu

-- What of it is beside the screen goes back to its edge. One that is wider than the screen ends at its right edge
private function AcrossOnScreen pLeft, pWidth
   return min(max(kSpace, pLeft), item 3 of the screenRect - kSpace - pWidth)
end AcrossOnScreen

-- Where a menu is that belongs to what is at pOf: below it, or above it when it has no room there. One that is too long for
-- both goes from what it belongs to up to the edge of the screen
private function BelowOrAbove pOf, pWidth, pHeight
   local tLeft, tTop, tBottom, tEdge
   put item 4 of the screenRect - kSpace into tEdge
   put AcrossOnScreen(item 1 of pOf, pWidth) into tLeft
   if item 4 of pOf + pHeight <= tEdge then
      put max(kSpace, item 4 of pOf) into tTop
      put tTop + pHeight into tBottom
   else if item 2 of pOf - pHeight > kSpace then
      put item 2 of pOf into tBottom
      put tBottom - pHeight into tTop
   else if item 2 of pOf < item 4 of the screenRect div 2 then
      put item 4 of pOf into tTop
      put tEdge into tBottom
   else
      put kSpace into tTop
      put item 2 of pOf + kSpace into tBottom
   end if
   return tLeft, tTop, tLeft + pWidth, tBottom
end BelowOrAbove

-- where one is that opens at a place
private function AtPlace pLoc, pWidth, pHeight
   local tLeft, tTop, tEdge
   put item 4 of the screenRect - kSpace into tEdge
   put AcrossOnScreen(item 1 of pLoc, pWidth) into tLeft
   put min(max(item 2 of pLoc, kSpace), tEdge - pHeight) into tTop
   if tTop < kSpace then
      put kSpace into tTop
      put tEdge - kSpace into pHeight
   end if
   return tLeft, tTop, tLeft + pWidth, tTop + pHeight
end AtPlace

private function ButtonOnScreen
   set the defaultStack to "PlacesOwner"
   return globalLoc("20,20") & comma & globalLoc("120,44")
end ButtonOnScreen

on TestMenus
   local tPlace, tSize, tButton, tWhat
   repeat for each line tPlace in Places()
      PutOwnerAt tPlace
      put ButtonOnScreen() into tButton
      repeat for each item tSize in "90 60,200 400,210 1100,1270 50"
         put "of" && word 1 of tSize && "x" && word 2 of tSize && "at" && tPlace into tWhat
         SizeOf "PlacesMenu", word 1 of tSize, word 2 of tSize
         OpenMenu "pulldown stack" && quote & "PlacesMenu" & quote
         TestAssertIs "a pulldown menu" && tWhat, the rect of stack "PlacesMenu", BelowOrAbove(tButton, word 1 of tSize, word 2 of tSize)
         CloseMenu
         SizeOf "PlacesMenu", word 1 of tSize, word 2 of tSize
         OpenMenu "popup stack" && quote & "PlacesMenu" & quote
         set the defaultStack to "PlacesOwner"
         TestAssertIs "a popup menu" && tWhat, the rect of stack "PlacesMenu", AtPlace(globalLoc("70,32"), word 1 of tSize, word 2 of tSize)
         CloseMenu
         SizeOf "PlacesMenu", word 1 of tSize, word 2 of tSize
         OpenMenu "popup stack" && quote & "PlacesMenu" & quote && "at 50,80"
         set the defaultStack to "PlacesOwner"
         TestAssertIs "one at a place," && tWhat, the rect of stack "PlacesMenu", AtPlace(globalLoc("50,80"), word 1 of tSize, word 2 of tSize)
         CloseMenu
      end repeat
   end repeat
end TestMenus

-- Where a menu in a menu is: on the right of its line, or on the left of it when it has no room there. One that has no room
-- below the line's top goes up from the line's bottom, or is as long as what is left below the line
private function BesideTheLine pLine, pWidth, pHeight
   local tLeft, tTop, tRoom
   put item 3 of pLine - 4 into tLeft
   if tLeft + pWidth > item 3 of the screenRect - kSpace then
      put item 1 of pLine + 4 - pWidth into tLeft
      if tLeft < kSpace then
         put AcrossOnScreen(item 3 of pLine - 4, pWidth) into tLeft
      end if
   end if
   put item 4 of the screenRect - 2 * kSpace into tRoom
   put max(kSpace, item 2 of pLine - 4) into tTop
   if tTop + pHeight > tRoom + kSpace then
      if item 2 of pLine < item 4 of the screenRect div 2 then
         put item 2 of pLine - 2 into tTop
         put tRoom + kSpace - item 4 of pLine into pHeight
      else
         put item 4 of pLine + 2 - pHeight into tTop
      end if
   end if
   return tLeft, tTop, tLeft + pWidth, tTop + pHeight
end BesideTheLine

on TestMenusInMenus
   local tPlace, tSize, tLine, tWhat
   SizeOf "PlacesMenu", 90, 60
   repeat for each line tPlace in Places()
      PutOwnerAt tPlace
      repeat for each item tSize in "90 60,200 400,800 80,1270 50"
         put "a menu of" && word 1 of tSize && "x" && word 2 of tSize && "in one at" && tPlace into tWhat
         SizeOf "PlacesSubmenu", word 1 of tSize, word 2 of tSize
         OpenMenu "pulldown stack" && quote & "PlacesMenu" & quote
         set the defaultStack to "PlacesMenu"
         put globalLoc("2,2") & comma & globalLoc("70,22") into tLine
         UseMouse Over("PlacesMenu", "12,12") & "; wait 15"
         TestAssertIs tWhat, the rect of stack "PlacesSubmenu", BesideTheLine(tLine, word 1 of tSize, word 2 of tSize)
         CloseMenu
      end repeat
   end repeat
end TestMenusInMenus

-- A drawer stands beside the window that it is for, and is not longer than that side of it
on TestDrawers
   local tPlace, tSize, tOwner, tSide, tWidth, tHeight, tLeft, tTop
   repeat for each line tPlace in Places()
      PutOwnerAt tPlace
      put the rect of stack "PlacesOwner" into tOwner
      repeat for each item tSize in "90 60,300 400"
         repeat for each item tSide in "left,right,top,bottom"
            put word 1 of tSize into tWidth
            put word 2 of tSize into tHeight
            SizeOf "PlacesMenu", tWidth, tHeight
            set the defaultStack to "PlacesOwner"
            drawer stack "PlacesMenu" at tSide in stack "PlacesOwner"
            if tSide is among the items of "left,right" then
               put min(tHeight, 100) into tHeight
               put item 2 of tOwner + (100 - tHeight) div 2 into tTop
               put item 1 of tOwner - 18 - tWidth into tLeft
               if tSide is "right" then
                  put item 3 of tOwner + 18 into tLeft
               end if
            else
               put min(tWidth, 200) into tWidth
               put item 1 of tOwner + (200 - tWidth) div 2 into tLeft
               put item 2 of tOwner - 25 - tHeight into tTop
               if tSide is "bottom" then
                  put item 4 of tOwner + 25 into tTop
               end if
            end if
            TestAssertIs "a drawer of" && word 1 of tSize && "x" && word 2 of tSize && "at the" && tSide && "of one at" && tPlace, \
                  the rect of stack "PlacesMenu", (tLeft, tTop, tLeft + tWidth, tTop + tHeight)
            close stack "PlacesMenu"
         end repeat
      end repeat
   end repeat
end TestDrawers

-- What can follow "in stack x" can follow "in this stack", too ("aligned to top" after it did not compile). An alignment
-- makes no difference. After "of" it is the property of the stack, a number, and not a side
on TestDrawersOfThisStack
   local tOwner, tWays, tWay, tLeft, tTop
   put "right aligned to top" & return & \
         "right in stack" && quote & "PlacesOwner" & quote & return & \
         "right in stack" && quote & "PlacesOwner" & quote && "aligned to top" & return & \
         "right in this stack" & return & \
         "right in this stack aligned to top" & return & \
         "right in this stack aligned bottom" & return & \
         "right of this stack" & return & \
         "right of this stack aligned to top" into tWays
   PutOwnerAt line 1 of Places()
   put the rect of stack "PlacesOwner" into tOwner
   put item 2 of tOwner + 20 into tTop
   repeat for each line tWay in tWays
      SizeOf "PlacesMenu", 90, 60
      set the defaultStack to "PlacesOwner"
      do "drawer stack" && quote & "PlacesMenu" & quote && "at" && tWay
      put item 3 of tOwner + 18 into tLeft
      if tWay begins with "right of" then
         put item 1 of tOwner - 18 - 90 into tLeft
      end if
      TestAssertIs tWay, the rect of stack "PlacesMenu", (tLeft, tTop, tLeft + 90, tTop + 60)
      close stack "PlacesMenu"
   end repeat
end TestDrawersOfThisStack
