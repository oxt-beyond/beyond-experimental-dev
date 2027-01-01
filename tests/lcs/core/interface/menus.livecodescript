script "CoreInterfaceMenus"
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

-- The menu bar of the stack with the keyboard (the menubar), the one that is
-- used where that stack has none (the defaultMenubar), what holds both back
-- (the lockMenus), and the button whose menu is open (the menuObject).
--
-- The stacks "Menus one" and "Menus two" have a menu bar each, "Menus none"
-- has none. The groups write down the messages of their menus. "Menus menu"
-- is a stack that is opened as a menu.

constant kOne = "Menus one"
constant kTwo = "Menus two"
constant kNone = "Menus none"
constant kMenu = "Menus menu"

global gMenuLog

on TestSetup
   put empty into gMenuLog
end TestSetup

on TestTeardown
   local tName
   -- (a menu that a failed test left open would be in the way of all that come after it)
   if the menuObject is not empty then type numToChar(27)
   lock messages
   choose browse tool
   set the lockMenus to false
   repeat for each item tName in kOne & comma & kTwo & comma & kNone & comma & kMenu
      if there is a stack tName then delete stack tName
   end repeat
   unlock messages
end TestTeardown

private command _MakeBar pStack, pRect, pGroup, pMenus
   local tMenu, tX
   create stack pStack
   set the defaultStack to pStack
   set the rect of stack pStack to pRect
   create group pGroup
   set the script of group pGroup to _BarScript()
   put 10 into tX
   repeat for each item tMenu in pMenus
      create button tMenu in group pGroup
      set the style of button tMenu to "menu"
      set the menuMode of button tMenu to "pulldown"
      set the text of button tMenu to "First/1" & return & "Second" & return & "Third"
      set the rect of button tMenu to tX,0,tX + 60,22
      add 60 to tX
   end repeat
end _MakeBar

private function _BarScript
   local tScript
   put "global gMenuLog" into tScript
   put return & "on mouseDown pButton" & return & \
         "put " & quote & "mouseDown" & quote && "&& the short name of the target &" && quote & "," & quote && "& pButton && menusObject() & return after gMenuLog" & return & \
         "end mouseDown" after tScript
   put return & "on menuPick pItem" & return & \
         "put " & quote & "menuPick" & quote && "&& the short name of the target &" && quote & "," & quote && "& pItem && menusObject() & return after gMenuLog" & return & \
         "end menuPick" after tScript
   put return & "on mouseRelease pButton" & return & \
         "put " & quote & "mouseRelease" & quote && "&& the short name of the target &" && quote & "," & quote && "& pButton && menusObject() & return after gMenuLog" & return & \
         "end mouseRelease" after tScript
   put return & "function menusObject" & return & \
         "if the menuObject is empty then return" && quote & "-" & quote & return & \
         "return the menuObject" & return & \
         "end menusObject" after tScript
   return tScript
end _BarScript

private function _Logged
   local tLog
   put gMenuLog into tLog
   put empty into gMenuLog
   if the last char of tLog is return then delete the last char of tLog
   replace return with "; " in tLog
   return tLog
end _Logged

-- The stack comes to the front; the system then gives it the keyboard
private command _GoAndWait pStack, pMenubar
   local tEnd
   go stack pStack
   -- (On a phone a wait this short handles an event or two, and those of all the stacks that the
   -- tests before opened and closed without a wait come first. A slow one took over 5 seconds.
   -- In the page that these tests run in no stack gets the keyboard, so each wait goes on to its
   -- end there, and a test has five of them)
   put the milliseconds + 30000 into tEnd
   if the platform is "HTML5" then put the milliseconds + 5000 into tEnd
   repeat until the menubar is pMenubar or the milliseconds > tEnd
      wait 20 milliseconds with messages
   end repeat
end _GoAndWait

private function _Bar pStack
   if pStack is kOne then return the long name of group "barOne" of stack kOne
   return the long name of group "barTwo" of stack kTwo
end _Bar

-- "Menus one", "Menus two" and "Menus none", one after the other so that each
-- gets the keyboard once
private command _MakeThree
   _MakeBar kOne, "20,60,320,260", "barOne", "File,Edit"
   set the menubar of stack kOne to "barOne"
   _GoAndWait kOne, _Bar(kOne)
   _MakeBar kTwo, "350,60,650,260", "barTwo", "Shapes,Colours"
   set the menubar of stack kTwo to "barTwo"
   _GoAndWait kTwo, _Bar(kTwo)
   create stack kNone
   set the rect of stack kNone to 20,300,320,500
   _GoAndWait kNone, empty
end _MakeThree

on TestNoMenuBarAtTheStart
   TestAssertIs "the menubar", the menubar, empty
   TestAssertIs "the defaultMenubar", the defaultMenubar, empty
   TestAssertIs "the lockMenus", the lockMenus, false
   TestAssertIs "the menuObject", the menuObject, empty
   TestAssertIs "the menuButton", the menuButton, empty
end TestNoMenuBarAtTheStart

on TestDefaultMenubar
   local tError
   _MakeBar kOne, "20,60,320,260", "barOne", "File,Edit"
   _MakeBar kTwo, "350,60,650,260", "barTwo", "Shapes,Colours"
   set the defaultMenubar to "barTwo"
   TestAssertIs "by name", the defaultMenubar, _Bar(kTwo)
   set the defaultMenubar to the long id of group "barOne" of stack kOne
   TestAssertIs "by id", the defaultMenubar, the long name of group "barOne" of stack kOne
   try
      set the defaultMenubar to "no such group"
   catch tError
   end try
   TestAssert "one that is not there", TestErrorMatches(tError, "EE_PROPERTY_NODEFAULTMENUBAR")
   TestAssertIs "it stays", the defaultMenubar, the long name of group "barOne" of stack kOne
   delete group "barTwo" of stack kTwo
   TestAssertIs "another group is deleted", the defaultMenubar, the long name of group "barOne" of stack kOne
   delete group "barOne" of stack kOne
   TestAssertIs "it is deleted", the defaultMenubar, empty
end TestDefaultMenubar

on TestDefaultMenubarOfAStackThatGoes
   _MakeBar kOne, "20,60,320,260", "barOne", "File,Edit"
   set the defaultMenubar to "barOne"
   delete stack kOne
   TestAssertIs "the stack is deleted", the defaultMenubar, empty
end TestDefaultMenubarOfAStackThatGoes

-- A menu that is made without a group goes into the menu bar that is in use
on TestMenusOfTheDefaultMenubar
   local tError
   _MakeBar kOne, "20,60,320,260", "barOne", "File,Edit"
   create stack kNone
   set the defaultStack to kNone
   create menu "on the card"
   TestAssertIs "no menu bar: a menu goes on the card", the long name of the owner of button "on the card", the long name of this card of stack kNone
   try
      get the short name of menu 1
   catch tError
   end try
   TestAssert "no menu bar: there is no menu 1", TestErrorMatches(tError, "EE_CHUNK_NOBACKGROUND")
   set the defaultMenubar to the long id of group "barOne" of stack kOne
   create menu "Help"
   TestAssertIs "a menu goes into the default menu bar", the long name of the owner of button "Help" of stack kOne, the long name of group "barOne" of stack kOne
   TestAssertIs "its first menu", the short name of menu 1, "File"
   TestAssertIs "a menu by its name", the long name of menu "Edit", the long name of button "Edit" of stack kOne
   set the style of button "Help" of stack kOne to "menu"
   set the menuMode of button "Help" of stack kOne to "pulldown"
   TestAssertIs "the new one", the short name of menu 3, "Help"
end TestMenusOfTheDefaultMenubar

on TestLockMenus
   set the lockMenus to true
   TestAssertIs "set", the lockMenus, true
   set the lockMenus to false
   TestAssertIs "set back", the lockMenus, false
   lock menus
   TestAssertIs "locked", the lockMenus, true
   unlock menus
   TestAssertIs "unlocked", the lockMenus, false
end TestLockMenus

on TestTheStackWithTheKeyboard
   local tOne, tTwo
   TestSkipIfNot "ui"
   -- (The page that these tests run in has no menu bar, and its stacks do not get the keyboard)
   TestSkipIf "platform", "HTML5"
   -- (A phone shows no menu bar, so none becomes the default one)
   TestSkipIf "mobile"
   _MakeThree
   put _Bar(kOne) into tOne
   put _Bar(kTwo) into tTwo
   TestAssertIs "a stack without a menu bar", the menubar, empty
   TestAssertIs "a stack without a menu bar: the first there was is the default one", the defaultMenubar, tOne
   TestAssertIs "a stack without a menu bar: menu 1", the short name of menu 1, "File"
   _GoAndWait kOne, tOne
   TestAssertIs "the first", the menubar, tOne
   TestAssertIs "the first: menu 1", the short name of menu 1, "File"
   _GoAndWait kTwo, tTwo
   TestAssertIs "the second", the menubar, tTwo
   TestAssertIs "the second: the default one stays", the defaultMenubar, tOne
   TestAssertIs "the second: menu 1", the short name of menu 1, "Shapes"
   
   set the editMenus of stack kTwo to true
   TestAssertIs "its menu bar is edited", the menubar, empty
   set the editMenus of stack kTwo to false
   TestAssertIs "its menu bar is edited no more", the menubar, tTwo
   choose pointer tool
   TestAssertIs "with the pointer tool the default one is used", the menubar, empty
   choose browse tool
   TestAssertIs "with the browse tool its own", the menubar, tTwo
   set the menubar of stack kTwo to empty
   TestAssertIs "it has none now", the menubar, empty
   set the menubar of stack kTwo to "barTwo"
   TestAssertIs "it has one again", the menubar, tTwo
   
   delete group "barTwo" of stack kTwo
   TestAssertIs "the group is deleted", the menubar, empty
   TestAssertIs "the group is deleted: menu 1", the short name of menu 1, "File"
   delete stack kOne
   TestAssertIs "the stack of the default one is deleted", the defaultMenubar, empty
end TestTheStackWithTheKeyboard

on TestLockedMenusStayAsTheyAre
   local tOne
   TestSkipIfNot "ui"
   -- (The page that these tests run in has no menu bar, and its stacks do not get the keyboard)
   TestSkipIf "platform", "HTML5"
   _MakeBar kOne, "20,60,320,260", "barOne", "File,Edit"
   put _Bar(kOne) into tOne
   set the menubar of stack kOne to "barOne"
   _GoAndWait kOne, tOne
   lock menus
   set the menubar of stack kOne to empty
   TestAssertIs "locked", the menubar, tOne
   unlock menus
   TestAssertIs "unlocked: as it was", the menubar, tOne
   set the menubar of stack kOne to "barOne"
   set the menubar of stack kOne to empty
   TestAssertIs "set again", the menubar, empty
end TestLockedMenusStayAsTheyAre

-- The menu bar in use is asked first, then the default one, then the menus of
-- all stacks. Before the item is picked its group gets a mouseDown, so that
-- it can bring its menus up to date.
on TestMenuKeys
   TestSkipIfNot "ui"
   _MakeThree
   _GoAndWait kOne, _Bar(kOne)
   put empty into gMenuLog
   type "1" with commandKey
   TestAssertIs "the first stack's", _Logged(), "mouseDown barOne, -; menuPick File,First -"
   _GoAndWait kTwo, _Bar(kTwo)
   type "1" with commandKey
   TestAssertIs "the second stack's", _Logged(), "mouseDown barTwo, -; menuPick Shapes,First -"
   _GoAndWait kNone, empty
   type "1" with commandKey
   -- (A phone shows no menu bar, so none has become the default one. The menus of all stacks are
   -- asked then)
   if the platform is among the items of "android,iphone" then
      TestAssertIs "without a default one, the first stack's", _Logged(), "menuPick File,First -"
      exit TestMenuKeys
   end if
   TestAssertIs "the default one's", _Logged(), "mouseDown barOne, -; menuPick File,First -"
end TestMenuKeys

-- The button whose menu is open: from when it opens until its menuPick or
-- mouseRelease has run. It cannot be deleted meanwhile.
on TestTheMenuObject
   local tMode, tError
   TestSkipIfNot "ui"
   repeat for each item tMode in "popup,pulldown"
      _MakeMenuButton tMode
      put empty into gMenuLog
      click at 60,40
      TestAssertIs tMode & ": there is none yet in the mouseDown", _Logged(), "mouseDown Pop,1 -"
      TestAssertIs tMode & ": the menu is open", the menuObject, "button" && quote & "Pop" & quote
      TestAssertIs tMode & ": the menuButton", the menuButton, "button" && quote & "Pop" & quote
      TestAssertIs tMode & ": as an object", the long name of the menuObject, the long name of button "Pop"
      put empty into tError
      try
         delete button "Pop"
      catch tError
      end try
      TestAssert tMode & ": it cannot be deleted", TestErrorMatches(tError, "EE_OBJECT_CANTREMOVE")
      click at 250,150
      TestAssertIs tMode & ": a click elsewhere closes the menu", _Logged(), "mouseRelease Pop,1 button" && quote & "Pop" & quote
      TestAssertIs tMode & ": there is none now", the menuObject, empty
      delete button "Pop"
      TestAssert tMode & ": it can be deleted now", there is no button "Pop"
      delete stack kNone
   end repeat
end TestTheMenuObject

-- A press in the text of a combo box is for the text. The button followed the
-- mouse for it too: a drag out of the text left it hilited, with its arrow
-- drawn as if pressed, when the button pressed before had ended without hilite.
on TestAPressInTheTextOfAComboBox
   TestSkipIfNot "ui"
   _MakeMenuButton "comboBox"
   put empty into gMenuLog
   drag from 40,40 to 250,150
   TestAssertIs "a drag out of its text leaves no hilite", the hilite of button "Pop", false
   drag from 40,40 to 60,40
   TestAssertIs "a drag in its text leaves no hilite", the hilite of button "Pop", false
   TestAssertIs "no menu has opened", the menuObject, empty
end TestAPressInTheTextOfAComboBox

-- A menu can close without a pick and without a mouseRelease. Its button is
-- forgotten then too: it can be deleted, and the next menu has its own.
on TestTheMenuObjectAfterAMenuIsLeft
   local tHow, tMode, tError
   TestSkipIfNot "ui"
   repeat for each item tHow in "Escape,a second click,another card"
      repeat for each item tMode in "pulldown,popup"
         -- a second click on a popup menu's button is a click on the menu
         if tHow is "a second click" and tMode is "popup" then next repeat
         _MakeMenuButton tMode
         create card
         go card 1
         click at 60,40
         TestAssertIs tMode && tHow & ": the menu is open", the menuObject, "button" && quote & "Pop" & quote
         put empty into gMenuLog
         switch tHow
            case "Escape"
               type numToChar(27)
               break
            case "a second click"
               click at 60,40
               break
            case "another card"
               go card 2
               go card 1
               break
         end switch
         TestAssertIs tMode && tHow & ": nothing was picked", _Logged(), empty
         TestAssertIs tMode && tHow & ": there is none now", the menuObject, empty
         put empty into tError
         try
            delete button "Pop"
         catch tError
         end try
         TestAssertIs tMode && tHow & ": it can be deleted", tError, empty
         delete stack kNone
      end repeat
   end repeat
end TestTheMenuObjectAfterAMenuIsLeft

-- After a click on an item that is disabled the menu stays open
on TestTheMenuObjectAfterAClickOnADisabledItem
   local tTop
   TestSkipIfNot "ui"
   _MakeMenuButton "pulldown"
   -- (whether a click is outside the menu is asked with the place in the
   -- stack, so the stack has to be in the corner of the screen)
   set the topLeft of stack kNone to 0,0
   set the script of button "Pop" to empty
   set the script of stack kNone to "global gMenuLog" & return & \
         "on menuPick pItem" & return & "put pItem & comma & the menuObject into gMenuLog" & return & "end menuPick"
   set the text of button "Pop" to "First" & return & "(Second" & return & "Third"
   click at 60,40
   click at 60,90
   TestAssertIs "nothing was picked", _Logged(), empty
   TestAssertIs "the menu is still open", the menuObject, "button" && quote & "Pop" & quote
   -- (How high an item is depends on the font: each place below is still the second or, at
   -- last, the third)
   repeat with tTop = 110 to 200 step 6
      click at 60,tTop
      if the menuObject is empty then
         exit repeat
      end if
   end repeat
   TestAssertIs "the pick of the next one", _Logged(), "Third,button" && quote & "Pop" & quote
   TestAssertIs "there is none now", the menuObject, empty
end TestTheMenuObjectAfterAClickOnADisabledItem

-- The tab key goes from one menu to the one beside it, as the arrow keys do.
-- That one gets a mouseDown first, in which the menu that is left is still the
-- one.
on TestTheMenuObjectOfTheMenuBesideIt
   local tFrom, tTo, tStep
   TestSkipIfNot "ui"
   _MakeBar kOne, "20,60,320,260", "barOne", "File,Edit,View"
   go stack kOne
   _PointerIn kOne
   click at 40,10
   TestAssertIs "the first menu", _Logged(), "mouseDown File,1 -"
   repeat with tStep = 1 to 4
      put item (tStep - 1) mod 3 + 1 of "File,Edit,View" into tFrom
      put item tStep mod 3 + 1 of "File,Edit,View" into tTo
      type tab
      TestAssertIs "tab" && tStep & ": the mouseDown of" && tTo, _Logged(), "mouseDown" && tTo & ",1 button" && quote & tFrom & quote
      TestAssertIs "tab" && tStep & ":" && tTo && "is open", the menuObject, "button" && quote & tTo & quote
   end repeat
   type return
   TestAssertIs "the pick", _Logged(), "menuPick Edit,First button" && quote & "Edit" & quote
   TestAssertIs "there is none now", the menuObject, empty
   delete button "File"
   TestAssert "the first one can be deleted", there is no button "File"
end TestTheMenuObjectOfTheMenuBesideIt

-- A menu that has no items is passed over
on TestAMenuBesideItWithoutItems
   TestSkipIfNot "ui"
   _MakeBar kOne, "20,60,320,260", "barOne", "File,Edit,View"
   set the text of button "Edit" to empty
   go stack kOne
   _PointerIn kOne
   click at 40,10
   get _Logged()
   type tab
   TestAssertIs "both get a mouseDown", _Logged(), "mouseDown Edit,1 button" && quote & "File" & quote & "; mouseDown View,1 button" && quote & "File" & quote
   TestAssertIs "the one after it is open", the menuObject, "button" && quote & "View" & quote
   type numToChar(27)
   TestAssertIs "it is left", the menuObject, empty
   
   set the text of button "View" to empty
   click at 40,10
   get _Logged()
   type tab
   TestAssertIs "none has items: both get a mouseDown", _Logged(), "mouseDown Edit,1 button" && quote & "File" & quote & "; mouseDown View,1 button" && quote & "File" & quote
   TestAssertIs "none has items: no menu is open", the menuObject, empty
end TestAMenuBesideItWithoutItems

-- The menu beside it can go in its mouseDown, and so can any other one
on TestAMenuBesideItIsDeleted
   local tWhich, tLeft
   TestSkipIfNot "ui"
   repeat for each item tWhich in "Edit,View,File"
      _MakeBar kOne, "20,60,320,260", "barOne", "File,Edit,View"
      go stack kOne
      _PointerIn kOne
      click at 40,10
      set the script of group "barOne" to "on mouseDown" & return & \
            "try" & return & "delete button" && quote & tWhich & quote && "of me" & return & \
            "catch e" & return & "end try" & return & "end mouseDown"
      type tab
      set the script of group "barOne" to empty
      -- "File" is the menuObject until the mouseDown is over
      put "File,Edit,View" into tLeft
      if tWhich is not "File" then delete item itemOffset(tWhich, tLeft) of tLeft
      TestAssertIs tWhich & ": the menus that are left", _Menus(), tLeft
      if tWhich is "Edit" then
         TestAssertIs tWhich & ": no menu is open", the menuObject, empty
      else
         TestAssertIs tWhich & ": its menu is open", the menuObject, "button" && quote & "Edit" & quote
         type numToChar(27)
         TestAssertIs tWhich & ": it is left", the menuObject, empty
      end if
      click at 40,10
      TestAssertIs tWhich & ": the first one opens again", the menuObject, "button" && quote & "File" & quote
      type numToChar(27)
      delete stack kOne
   end repeat
end TestAMenuBesideItIsDeleted

-- A button can go in the mouseDown that comes before its own menu
on TestAMenuButtonGoesInItsMouseDown
   local tMode
   TestSkipIfNot "ui"
   repeat for each item tMode in "pulldown,popup,option,comboBox"
      _MakeMenuButton tMode
      set the script of button "Pop" to empty
      set the script of stack kNone to "on mouseDown" & return & "delete the target" & return & "end mouseDown"
      click at 110,40
      TestAssert tMode & ": it is gone", there is no button "Pop"
      TestAssertIs tMode & ": no menu is open", the menuObject, empty
      set the script of stack kNone to empty
      delete stack kNone
   end repeat
end TestAMenuButtonGoesInItsMouseDown

private function _Menus
   local tMenus, tNumber
   repeat with tNumber = 1 to the number of buttons of group "barOne" of stack kOne
      put the short name of button tNumber of group "barOne" of stack kOne & comma after tMenus
   end repeat
   return char 1 to -2 of tMenus
end _Menus

-- Nothing would close a menu that the press of a "drag" opens while the mouse is elsewhere, and its
-- button and its stack could not be deleted. (Where there are no windows the mouse is in none)
on TestADragOfAScriptWithTheMouseInNoWindow
   local tMode, tError
   TestSkipIf "ui"
   repeat for each item tMode in "pulldown,popup,option,comboBox,cascade"
      _MakeMenuButton tMode
      drag from the loc of button "Pop" to 115,40
      TestAssertIs tMode & ": no menu is open", the menuObject, empty
      put empty into tError
      try
         delete button "Pop"
         delete stack kNone
      catch tError
      end try
      TestAssertIs tMode & ": the button and the stack can go", item 1 of tError & "," & (there is a stack kNone), ",false"
   end repeat
end TestADragOfAScriptWithTheMouseInNoWindow

-- A menu opens beside another only while the mouse is in a stack. (A script cannot move the
-- mouse of a web page)
private command _PointerIn pStack
   local tEnd
   TestSkipIf "platform", "HTML5"
   set the screenMouseLoc to globalLoc("290,180")
   put the milliseconds + 5000 into tEnd
   repeat until the mouseStack is pStack or the milliseconds > tEnd
      wait 20 milliseconds with messages
   end repeat
end _PointerIn

on TestTheMenuObjectOfAStackMenu
   local tMode
   TestSkipIfNot "ui"
   repeat for each item tMode in "popup,pulldown"
      _MakeStackMenu
      _MakeMenuButton tMode
      set the menuName of button "Pop" to kMenu
      put empty into gMenuLog
      click at 60,40
      TestAssert tMode & ": the menu is open", the openStacks contains kMenu
      set the defaultStack to kMenu
      click at 50,30
      TestAssertIs tMode & ": the pick of its second item", _Logged(), "mouseDown Pop,1 -; menuPick Pop,Item 2 button" && quote & "Pop" & quote
      TestAssert tMode & ": the menu is closed", not (the openStacks contains kMenu)
      TestAssertIs tMode & ": there is none now", the menuObject, empty
      delete stack kNone
      delete stack kMenu
   end repeat
end TestTheMenuObjectOfAStackMenu

-- popup, pulldown and option stack: the object whose script opens it
on TestTheMenuObjectOfAStackOpenedAsAMenu
   local tMode, tError
   TestSkipIfNot "ui"
   _MakeStackMenu
   repeat for each item tMode in "popup,pulldown,option"
      _MakeMenuButton "none"
      set the script of button "Pop" to "on mouseDown" & return & \
            tMode && "stack" && quote & kMenu & quote & return & "end mouseDown"
      click at 60,40
      TestAssert tMode & ": the menu is open", the openStacks contains kMenu
      TestAssertIs tMode & ": the menuObject", the menuObject, "button" && quote & "Pop" & quote
      put empty into tError
      try
         delete button "Pop"
      catch tError
      end try
      TestAssert tMode & ": it cannot be deleted", TestErrorMatches(tError, "EE_OBJECT_CANTREMOVE")
      set the defaultStack to kMenu
      click at 50,30
      TestAssert tMode & ": the menu is closed", not (the openStacks contains kMenu)
      TestAssertIs tMode & ": there is none now", the menuObject, empty
      set the defaultStack to kNone
      click at 60,40
      TestAssertIs tMode & ": open again", the menuObject, "button" && quote & "Pop" & quote
      click at 250,150
      TestAssertIs tMode & ": a click elsewhere closes it", the menuObject, empty
      delete stack kNone
   end repeat
end TestTheMenuObjectOfAStackOpenedAsAMenu

private command _MakeMenuButton pMode
   create stack kNone
   set the defaultStack to kNone
   set the rect of stack kNone to 20,300,320,500
   create button "Pop"
   set the rect of button "Pop" to 20,20,120,60
   set the script of button "Pop" to _BarScript()
   if pMode is "none" then exit _MakeMenuButton
   set the style of button "Pop" to "menu"
   set the menuMode of button "Pop" to pMode
   set the text of button "Pop" to "First" & return & "Second" & return & "Third"
end _MakeMenuButton

private command _MakeStackMenu
   local tItem, tName
   create stack kMenu
   set the defaultStack to kMenu
   set the rect of stack kMenu to 400,300,500,360
   repeat with tItem = 1 to 3
      put "item" & tItem into tName
      create button tName
      set the style of button tName to "opaque"
      set the autoArm of button tName to true
      set the rect of button tName to 0,(tItem - 1) * 20,100,tItem * 20
      set the label of button tName to "Item" && tItem
   end repeat
   close stack kMenu
end _MakeStackMenu
