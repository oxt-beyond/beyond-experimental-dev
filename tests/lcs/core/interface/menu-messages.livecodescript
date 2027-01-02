script "CoreInterfaceMenuMessages"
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

-- The messages of a menu that is open, in their order: which objects get them
-- when a key is typed or something is clicked, what is picked, and whether the
-- menu is open still. (menus-and-handlers has handlers that do something then.)
--
-- "Menu messages" has the button "Pop" with the menu and the button "Other".
-- "Menu messages menu" is a stack that can be the menu. A front script writes
-- the messages down. What depends on the desktop is left out: which window has
-- the keyboard (suspendStack, focusIn) and where the mouse is.
--
-- _menu-messages.txt has one line for each case: the menu, what is done, and what
-- comes of it. LiveCode's own menus of macOS and of the phones are not opened here. On a
-- phone only a stack that a command opens is tried: the item where the last touch was is chosen
-- as it opens there, and a click beside it goes to the menu as well.

constant kStack = "Menu messages"
constant kMenu = "Menu messages menu"
constant kFront = "Menu messages front"

global gMenuMessages

local sTypingRate, sMouse, sMouseRests

on TestSetup
   TestSkipIfNot "ui"
   -- (There the mouse of these commands is not in the stack)
   TestSkipIf "platform", "HTML5"
   put empty into gMenuMessages
   put the typingRate into sTypingRate
   set the typingRate to 0
   put empty into sMouse
   put false into sMouseRests
   _MakeFront
end TestSetup

on TestTeardown
   local tName
   if sTypingRate is not empty then set the typingRate to sTypingRate
   if sMouse is not empty then set the screenMouseLoc to sMouse
   if the menuObject is not empty then type numToChar(27)
   lock messages
   if there is a stack kFront then remove script of button "Front" of stack kFront from front
   repeat for each item tName in kStack & comma & kMenu & comma & kFront
      if there is a stack tName then delete stack tName
   end repeat
   unlock messages
end TestTeardown

private command _MakeFront
   local tScript, tMessage
   put "global gMenuMessages" & return into tScript
   repeat for each item tMessage in "mouseDown,mouseUp,mouseRelease,menuPick,preOpenStack,openStack,preOpenCard,openCard,closeCard,closeStack,rawKeyDown,rawKeyUp,keyDown,keyUp,returnKey,escapeKey"
      put "on" && tMessage && "pFirst, pSecond" & return & \
            "put" && quote & tMessage & space & quote && "& the short name of the target & _Rest(the paramCount, pFirst, pSecond) & comma & space after gMenuMessages" & return & \
            "pass" && tMessage & return & \
            "end" && tMessage & return after tScript
   end repeat
   put "private function _Rest pCount, pFirst, pSecond" & return & \
         "if pCount is 0 then return empty" & return & \
         "if pFirst is space then put" && quote & "space" & quote && "into pFirst" & return & \
         "if pCount is 1 then return space & pFirst" & return & \
         "return space & pFirst & space & pSecond" & return & \
         "end _Rest" & return after tScript
   lock messages
   create stack kFront
   set the rect of stack kFront to 0,0,100,50
   set the defaultStack to kFront
   create button "Front"
   set the script of button "Front" of stack kFront to tScript
   if the result is not empty then throw the result
   insert script of button "Front" of stack kFront into front
   unlock messages
end _MakeFront

private function _Logged
   local tLog
   put gMenuMessages into tLog
   put empty into gMenuMessages
   if tLog is empty then return "nothing"
   return char 1 to -3 of tLog
end _Logged

-- A stack of three items, each with a digit to be typed
private command _MakeMenu
   local tItem, tName
   create stack kMenu
   set the defaultStack to kMenu
   set the rect of stack kMenu to 400,300,500,380
   set the name of card 1 of stack kMenu to "Menu"
   repeat with tItem = 1 to 3
      put "item" & tItem into tName
      create button tName
      set the style of button tName to "opaque"
      set the autoArm of button tName to true
      set the rect of button tName to 0,(tItem - 1) * 20,100,tItem * 20
      set the label of button tName to "Item" && tItem
      set the mnemonic of button tName to 6
   end repeat
   close stack kMenu
end _MakeMenu

-- Both stacks anew. pMenu is the menuMode of the button and "text" or "stack", or
-- "by" and the command with which its mouseDown opens the stack
private command _Make pMenu
   local tMode
   put word 1 of pMenu into tMode
   lock messages
   if there is a stack kStack then delete stack kStack
   if there is a stack kMenu then delete stack kMenu
   lock messages
   _MakeMenu
   create stack kStack
   set the defaultStack to kStack
   set the rect of stack kStack to 20,300,320,500
   create button "Pop"
   set the rect of button "Pop" to 20,20,120,60
   if tMode is "by" then
      set the script of button "Pop" to "on mouseDown" & return & \
            word 2 to 3 of pMenu && quote & kMenu & quote & return & "end mouseDown"
   else
      set the style of button "Pop" to "menu"
      set the menuMode of button "Pop" to tMode
      if word 2 of pMenu is "stack" then set the menuName of button "Pop" to kMenu
      else set the text of button "Pop" to "&First" & return & "(S&econd" & return & "T&hird" & return & "Four&th"
   end if
   create button "Other"
   set the rect of button "Other" to 200,150,280,190
   unlock messages
   set the defaultStack to kStack
end _Make

private command _Do pWhat
   local tAt
   switch pWhat
      case "escape"
         type numToChar(27)
         break
      case "return"
         type numToChar(13)
         break
      case "space"
         type space
         break
      case "click item 2"
         set the defaultStack to kMenu
         put globalLoc("50,30") into tAt
         set the defaultStack to kStack
         click at localLoc(tAt)
         break
      case "click elsewhere"
         click at 250,170
         break
      default
         type word 2 of pWhat
   end switch
end _Do

private function _File
   local tFile
   put the filename of me into tFile
   set the itemDelimiter to "/"
   put "_menu-messages.txt" into item -1 of tFile
   return tFile
end _File

-- What comes of a case on a phone, where the file has a line of its own for it, or pDone
private function _OnAPhone pLines, pMenu, pWhat, pDone
   filter lines of pLines with pMenu && "on a phone |" && pWhat && "|*"
   if pLines is empty then return pDone
   set the itemDelimiter to "|"
   return word 1 to -1 of item 3 of line 1 of pLines
end _OnAPhone

-- The cases whose menu is among the lines of pMenus
private command _TestCases pMenus
   local tLines, tLine, tMenu, tWhat, tOpened, tDone, tOpen, tLogged, tCount
   put 0 into tCount
   put textDecode(url ("binfile:" & _File()), "UTF-8") into tLines
   repeat for each line tLine in tLines
      if tLine is empty or char 1 of tLine is "#" then next repeat
      set the itemDelimiter to "|"
      put word 1 to -1 of item 1 of tLine into tMenu
      put word 1 to -1 of item 2 of tLine into tWhat
      put word 1 to -1 of item 3 of tLine into tDone
      set the itemDelimiter to comma
      if tMenu is not among the lines of pMenus then next repeat
      if the platform is among the items of "android,iphone" then put _OnAPhone(tLines, tMenu, tWhat, tDone) into tDone
      add 1 to tCount
      if tWhat is "open" then
         put tDone into tOpened
         next repeat
      end if
      _Make tMenu
      if sMouseRests then
         -- (on the second item, when the menu is there)
         if sMouse is empty then put the screenMouseLoc into sMouse
         if tMenu begins with "popup" then set the screenMouseLoc to globalLoc("90,70")
         else set the screenMouseLoc to globalLoc("50,90")
         wait 50 milliseconds with messages
         -- (Linux says at once which item is under it then, and Windows when the click is
         -- through: the keys go there)
         if the platform is among the items of "Linux,Win32" then replace "item1" with "item2" in tDone
      end if
      put empty into gMenuMessages
      click at 60,40
      TestAssertIs tMenu & "," && tWhat & ": it opens", _Logged(), tOpened
      TestAssertIs tMenu & "," && tWhat & ": it is the menuObject", the menuObject, "button" && quote & "Pop" & quote
      set the defaultStack to kStack
      _Do tWhat
      put _Logged() into tLogged
      put the menuObject is not empty into tOpen
      if tOpen then put ", and it is open" after tLogged
      TestAssertIs tMenu & "," && tWhat, tLogged, tDone
      if tOpen then
         set the defaultStack to kStack
         type numToChar(27)
         TestAssertIs tMenu & "," && tWhat & ": it closes", the menuObject, empty
      end if
   end repeat
   TestAssert "the file has cases of" && line 1 of pMenus, tCount > 5
end _TestCases

-- (A phone has menus of its own for a button: it says nothing of the menuObject then, does not
-- choose the first item, or shows a list and waits until the user picks)
on TestMessagesOfATextMenu
   TestSkipIf "platform", "android,iphone"
   _TestCases "pulldown text" & return & "popup text"
end TestMessagesOfATextMenu

on TestMessagesOfAnOptionMenu
   TestSkipIf "platform", "android,iphone"
   _TestCases "option text"
end TestMessagesOfAnOptionMenu

-- Two clicks of a script: the first opens an option menu, and the second chooses an item of it. (On Windows
-- the first one closed the menu again. Elsewhere the second one counted as a part of the first as long as
-- the system had told of nothing new: nothing was chosen, and the menu stayed open.)
on TestAnItemOfAnOptionMenuIsClicked
   TestSkipIf "platform", "android,iphone"
   local tLine, tLines, tChosen
   repeat with tLine = 1 to 30
      put "Line" && tLine & return after tLines
   end repeat
   _Make "option text"
   set the text of button "Pop" to char 1 to -2 of tLines
   set the menuHistory of button "Pop" to 1
   put empty into gMenuMessages
   click at 60,40
   TestAssertIs "the first click opens the menu", _Logged(), "mouseDown Pop 1"
   TestAssertIs "the menu stays open", the menuObject, "button" && quote & "Pop" & quote
   set the defaultStack to kStack
   click at 60,140
   TestAssertIs "the second click closes it", the menuObject, empty
   put the label of button "Pop" into tChosen
   TestAssert "and chooses the item that is there:" && tChosen, \
         word 1 of tChosen is "Line" and word 2 of tChosen > 1
   TestAssertIs "the button hears of it", _Logged(), "menuPick Pop" && tChosen && "Line 1, mouseUp Pop 1"
end TestAnItemOfAnOptionMenuIsClicked

-- The mouse itself is somewhere while a script clicks: here it rests where the menu opens. What the script
-- clicks and types does the same then. (On Windows the menu closed at once, or its item was chosen: Windows
-- says where the mouse is when a window opens under it.)
on TestTheMouseRestsWhereTheMenuOpens
   TestSkipIf "platform", "android,iphone"
   put true into sMouseRests
   _TestCases "popup text" & return & "pulldown stack" & return & "popup stack"
end TestTheMouseRestsWhereTheMenuOpens

on TestMessagesOfAStackThatIsTheMenu
   TestSkipIf "platform", "android,iphone"
   _TestCases "pulldown stack" & return & "popup stack"
end TestMessagesOfAStackThatIsTheMenu

-- Puts the mouse of a phone where it is when nothing has been touched yet, at 0,0: that is in the
-- first item. (Tests before this one may have touched something)
private command _NothingIsTouched
   _Make "by popup stack"
   set the script of button "Pop" of stack kStack to "on mouseDown" & return & \
         "popup stack" && quote & kMenu & quote && "at 0,0" & return & "end mouseDown"
   send "mouseDown" to button "Pop" of stack kStack
   type numToChar(27)
   TestAssertIs "the menu that puts the mouse at 0,0 is closed again", the menuObject, empty
end _NothingIsTouched

on TestMessagesOfAStackThatACommandOpens
   if the platform is among the items of "android,iphone" then _NothingIsTouched
   _TestCases "by popup stack" & return & "by pulldown stack" & return & "by option stack"
end TestMessagesOfAStackThatACommandOpens
