script "CoreInterfaceRealMenusHilite"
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
The colour behind a menu that is open and behind the item that the mouse is on, as the screen shows
it: the system's, or the hiliteColor of the group that is the stack's menubar, of a menu's button in
it or of a pop-up menu's button, when that has its menuUsesHiliteColor set to true. Every other menu keeps the system's, whatever the hiliteColor of
its button, its group, its card and its stack.
*/

-- a dark colour, which has white words on it, and a light one, which has black ones
constant kDark = "15,118,110"
constant kLight = "250,220,120"
constant kOther = "190,24,140"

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
   create stack "HiliteMenus"
   set the defaultStack to "HiliteMenus"
   set the rect of stack "HiliteMenus" to 100,100,500,400
   wait 50 milliseconds with messages
   KeysAndMouse "move 110 390; focus" && the windowId of stack "HiliteMenus"
   set the doubleClickInterval to 40
end TestSetup

on TestTeardown
   if there is a stack sLibrary then
      if the menuObject is not empty then
         KeysAndMouse "key Escape; key Escape; wait 50"
      end if
      KeysAndMouseStop
   end if
   set the doubleClickInterval to 500
   if there is a stack "HiliteMenus" then
      delete stack "HiliteMenus"
   end if
   if there is a stack sLibrary then
      stop using stack sLibrary
      delete stack sLibrary
   end if
end TestTeardown

private command UseMouse pWhat
   KeysAndMouse pWhat
   TestAssertIs "done:" && pWhat, the result, empty
   set the defaultStack to "HiliteMenus"
end UseMouse

private function Over pLoc
   return "move" && PlaceOnTheScreen(pLoc)
end Over

-- A menu bar of two menus in a group, the stack's menubar when pIsTheMenubar
private command MakeBar pIsTheMenubar
   set the defaultStack to "HiliteMenus"
   create group "Bar"
   MakeMenu "File", "pulldown", "20,20,80,45", "New" & return & "!cOpen" & return & "More" & return & tab & "One" & return & tab & "Two", "Bar"
   MakeMenu "Edit", "pulldown", "80,20,140,45", "Undo" & return & "Cut" & return & "Copy", "Bar"
   if pIsTheMenubar then
      set the menubar of stack "HiliteMenus" to "Bar"
      set the menuUsesHiliteColor of group "Bar" to true
   end if
end MakeBar

private command MakeMenu pName, pStyle, pRect, pText, pGroup
   if pGroup is empty then
      create button pName
   else
      create button pName in group pGroup
   end if
   set the style of button pName to "menu"
   set the menuMode of button pName to pStyle
   set the showBorder of button pName to pStyle is "option"
   set the rect of button pName to pRect
   set the text of button pName to pText
end MakeMenu

-- What the screen shows in a rect of the card, as the imageData of a picture of it
private function Shown pRect
   local tData, tTop
   put PlaceOnTheScreen(item 1 to 2 of pRect) into tTop
   lock messages
   import snapshot from rect (word 1 of tTop & comma & word 2 of tTop & comma & \
         word 1 of tTop + item 3 of pRect - item 1 of pRect & comma & word 2 of tTop + item 4 of pRect - item 2 of pRect)
   put the imageData of it into tData
   delete it
   unlock messages
   return tData
end Shown

-- The colour that most of a rect of the card has, and how light and dark the lightest and the darkest
-- of its pixels are (0 to 255)
private command Look pRect, @rMost, @rLightest, @rDarkest
   local tData, tAt, tPixel, tCounts, tLuma
   put Shown(pRect) into tData
   put 0 into rLightest
   put 255 into rDarkest
   repeat with tAt = 1 to the number of bytes of tData step 4
      put byteToNum(byte tAt + 1 of tData) & comma & byteToNum(byte tAt + 2 of tData) & comma & byteToNum(byte tAt + 3 of tData) into tPixel
      add 1 to tCounts[tPixel]
   end repeat
   put empty into rMost
   repeat for each key tPixel in tCounts
      if rMost is empty or tCounts[tPixel] > tCounts[rMost] then
         put tPixel into rMost
      end if
      put (299 * item 1 of tPixel + 587 * item 2 of tPixel + 114 * item 3 of tPixel) / 1000 into tLuma
      put max(rLightest, tLuma) into rLightest
      put min(rDarkest, tLuma) into rDarkest
   end repeat
end Look

-- Opens the menu whose name is at pLoc, and goes to the item that is pDown below that place
private command OpenAndGoTo pLoc, pDown
   UseMouse Over("300,290") & ";" && Over(pLoc) & "; down 1; up 1; wait 300"
   UseMouse Over((item 1 of pLoc + 4) & comma & (item 2 of pLoc + pDown - 3)) & ";" && Over((item 1 of pLoc + 6) & comma & (item 2 of pLoc + pDown)) & "; wait 60"
end OpenAndGoTo

private command Leave
   UseMouse "key Escape; key Escape; wait 60"
end Leave

-- The name of a menu in the bar, and its first item (its middle is 28 below the name's), are both in
-- this colour, with words that can be read on it. On the rest of the menu nothing changes
private command CheckMenu pWhat, pLoc, pNameRect, pColor
   local tMost, tLightest, tDarkest
   OpenAndGoTo pLoc, 28
   Look pNameRect, tMost, tLightest, tDarkest
   TestAssertIs pWhat & ": behind its name", tMost, pColor
   CheckWords pWhat & ": its name", pColor, tLightest, tDarkest
   Look ((item 1 of pNameRect + 4) & comma & "53" & comma & (item 1 of pNameRect + 50) & comma & "67"), tMost, tLightest, tDarkest
   TestAssertIs pWhat & ": behind its first item", tMost, pColor
   CheckWords pWhat & ": its first item", pColor, tLightest, tDarkest
   Look ((item 1 of pNameRect + 4) & comma & "74" & comma & (item 1 of pNameRect + 50) & comma & "88"), tMost, tLightest, tDarkest
   TestAssert pWhat & ": its second item is not lit (" & tMost & ")", tMost is not pColor
   Leave
end CheckMenu

private command CheckWords pWhat, pColor, pLightest, pDarkest
   if pColor is kLight then
      TestAssert pWhat & ", black words (the darkest is" && pDarkest & ")", pDarkest < 60
   else
      TestAssert pWhat & ", white words (the lightest is" && pLightest & ")", pLightest > 225
   end if
end CheckWords

on TestTheMenuBarsColour
   local tColor
   MakeBar true
   repeat for each line tColor in kDark & return & kLight
      set the hiliteColor of group "Bar" to tColor
      CheckMenu "File in" && tColor, "50,32", "21,21,79,44", tColor
      CheckMenu "Edit in" && tColor, "110,32", "81,21,139,44", tColor
   end repeat
end TestTheMenuBarsColour

on TestAMenuOfAnotherColour
   MakeBar true
   set the hiliteColor of group "Bar" to kDark
   set the hiliteColor of button "Edit" of group "Bar" to kOther
   set the menuUsesHiliteColor of button "Edit" of group "Bar" to true
   CheckMenu "the one with its own", "110,32", "81,21,139,44", kOther
   CheckMenu "the one beside it", "50,32", "21,21,79,44", kDark
end TestAMenuOfAnotherColour

-- the second item of the first menu is ticked, and the third one has a submenu
on TestMarksAndSubmenus
   local tColor, tMost, tLightest, tDarkest, tRight, tFound
   MakeBar true
   repeat for each line tColor in kDark & return & kLight
      set the hiliteColor of group "Bar" to tColor
      OpenAndGoTo "50,32", 49
      -- (the tick is left of the words)
      Look "24,74,36,88", tMost, tLightest, tDarkest
      TestAssertIs "behind the tick, in" && tColor, tMost, tColor
      CheckWords "the tick in" && tColor, tColor, tLightest, tDarkest
      Leave
      OpenAndGoTo "50,32", 70
      wait 400 milliseconds with messages
      Look "40,95,70,109", tMost, tLightest, tDarkest
      TestAssertIs "the item with a submenu, in" && tColor, tMost, tColor
      -- into the submenu, which is right of the item: its first item is beside it
      put false into tFound
      repeat with tRight = 80 to 260 step 20
         UseMouse Over(tRight & comma & "102") & "; wait 40"
         Look ((tRight - 6) & comma & "97" & comma & (tRight + 6) & comma & "107"), tMost, tLightest, tDarkest
         if tMost is tColor and the number of lines of the menuObject > 0 then
            put true into tFound
         end if
      end repeat
      TestAssert "an item of the submenu is lit in" && tColor, tFound
      Leave
   end repeat
end TestMarksAndSubmenus

on TestAPopUpMenu
   local tColor, tMost, tLightest, tDarkest
   set the defaultStack to "HiliteMenus"
   MakeMenu "Pop", "popup", "20,100,140,125", "One" & return & "Two" & return & "Three"
   set the menuUsesHiliteColor of button "Pop" to true
   repeat for each line tColor in kDark & return & kLight
      set the hiliteColor of button "Pop" to tColor
      UseMouse Over("300,290") & ";" && Over("60,112") & "; down 1; up 1; wait 300"
      UseMouse Over("66,120") & ";" && Over("70,124") & "; wait 60"
      Look "62,118,110,130", tMost, tLightest, tDarkest
      TestAssertIs "behind an item of a pop-up menu", tMost, tColor
      CheckWords "an item of a pop-up menu", tColor, tLightest, tDarkest
      Leave
   end repeat
end TestAPopUpMenu

-- What the theme has behind a menu that is open, and behind its first item, with no colour given to
-- anything. The same with a hiliteColor for the stack, the card, and for a group or a menu that is not
-- in a menu bar; and for a menu bar, and a menu in it, that do not say that it is meant for them, as
-- those of a stack from before there was a menuUsesHiliteColor
on TestEveryOtherMenuIsAsItWas
   local tName, tItem, tMost, tLightest, tDarkest, tWhat
   if the lookAndFeel is not "Appearance Manager" then
      TestSkip "no theme draws the menus here", "menus drawn by a theme"
      exit TestEveryOtherMenuIsAsItWas
   end if
   MakeBar true
   repeat for each item tWhat in "nothing,the stack,the card,an old menu bar,an old menu in it,a menu bar that is none,a menu in no menu bar"
      if tWhat is "the stack" then
         set the hiliteColor of stack "HiliteMenus" to kDark
      else if tWhat is "the card" then
         set the hiliteColor of stack "HiliteMenus" to empty
         set the hiliteColor of card 1 of stack "HiliteMenus" to kDark
      else if tWhat is "an old menu bar" then
         set the hiliteColor of card 1 of stack "HiliteMenus" to empty
         set the menuUsesHiliteColor of group "Bar" to false
         set the hiliteColor of group "Bar" to kDark
      else if tWhat is "an old menu in it" then
         set the hiliteColor of group "Bar" to empty
         set the hiliteColor of button "File" of group "Bar" to kDark
      else if tWhat is "a menu bar that is none" then
         set the hiliteColor of button "File" of group "Bar" to empty
         set the menuUsesHiliteColor of group "Bar" to true
         set the menuUsesHiliteColor of button "File" of group "Bar" to true
         set the menubar of stack "HiliteMenus" to empty
         set the hiliteColor of group "Bar" to kDark
      else if tWhat is "a menu in no menu bar" then
         set the hiliteColor of group "Bar" to empty
         set the hiliteColor of button "File" of group "Bar" to kDark
      end if
      OpenAndGoTo "50,32", 28
      Look "21,21,79,44", tMost, tLightest, tDarkest
      if tWhat is "nothing" then
         put tMost into tName
      else
         TestAssertIs "behind the name of a menu, with a colour for" && tWhat, tMost, tName
      end if
      Look "24,53,70,67", tMost, tLightest, tDarkest
      if tWhat is "nothing" then
         put tMost into tItem
      else
         TestAssertIs "behind an item, with a colour for" && tWhat, tMost, tItem
      end if
      Leave
   end repeat
   TestAssert "the theme's colour is another", tName is not kDark and tItem is not kDark
end TestEveryOtherMenuIsAsItWas

-- A pop-up menu that has had a hiliteColor since before there was a menuUsesHiliteColor
on TestAnOldPopUpMenuIsAsItWas
   local tWhat, tMost, tLightest, tDarkest, tStock
   set the defaultStack to "HiliteMenus"
   MakeMenu "Pop", "popup", "20,100,140,125", "One" & return & "Two" & return & "Three"
   repeat for each item tWhat in "none,one"
      if tWhat is "one" then
         set the hiliteColor of button "Pop" to kDark
      end if
      UseMouse Over("300,290") & ";" && Over("60,112") & "; down 1; up 1; wait 300"
      UseMouse Over("66,120") & ";" && Over("70,124") & "; wait 60"
      Look "62,118,110,130", tMost, tLightest, tDarkest
      if tWhat is "none" then
         put tMost into tStock
      else
         TestAssertIs "behind an item of an old pop-up menu", tMost, tStock
      end if
      Leave
   end repeat
   TestAssert "the system's colour is another", tStock is not kDark
end TestAnOldPopUpMenuIsAsItWas
