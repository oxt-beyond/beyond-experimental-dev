script "CoreToolKit"
/*
Copyright (C) 2027 OXT-Beyond contributors.

This file is part of OXT-Beyond, a fork of LiveCode Community.

LiveCode is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

LiveCode is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with LiveCode.  If not see <http://www.gnu.org/licenses/>.  */

-- OXT-Beyond: revToolKit, the controls of the IDE's tool windows (buttons,
-- check boxes, switches, menus, fields and lists in the look of Home), in a
-- window of the test's own.

constant kKit = "revToolKit"
constant kStack = "TestToolKitStack"
-- A second window, of what the first does not have
constant kMore = "TestToolKitMore"

local sLoaded, sWords

on TestSetup
   put the mainStacks into sLoaded
   put the long id of stack (item 1 to -3 of the filename of this me & "/_windowwords.livecodescript") into sWords
   insert the script of sWords into back
   get the number of cards of stack (revEnvironmentToolsetPath() & "/palettes/learn/revlearnkit.livecodescript")
   get the number of cards of stack (revEnvironmentToolsetPath() & "/palettes/toolkit/revtoolkit.livecodescript")
   create invisible stack kStack
   set the script of stack kStack to __Script()
   set the behavior of stack kStack to the long id of stack kKit
   __Open
end TestSetup

on TestTeardown
   local tStack
   if sWords is not empty then remove the script of sWords from back
   repeat for each item tStack in kStack & comma & kMore & ",revToolKit,revLearnKit"
      if tStack is among the lines of the mainStacks and tStack is not among the lines of sLoaded then
         lock messages
         delete stack tStack
         unlock messages
      end if
   end repeat
end TestTeardown

-- The window: every kind of control, and what it was told (the uTold)
private function __Script
   return "on tkBuild" & return & \
         "tkHeader " & __Q("A Window") & comma & __Q("activity") & return & \
         "tkCheck " & __Q("switch") & comma & __Q("Watching") & ",true,empty," & __Q("switch") & ",empty,true" & return & \
         "tkPanel " & __Q("panel") & return & \
         "tkCheck " & __Q("box") & comma & __Q("Off & on") & ",false" & return & \
         "tkCheck " & __Q("one") & comma & __Q("One") & ",true,empty," & __Q("radio") & ",1" & return & \
         "tkCheck " & __Q("two") & comma & __Q("Two") & ",false,empty," & __Q("radio") & ",1" & return & \
         "tkMenu " & __Q("where") & ", the uItems of me, " & __Q("This Stack") & return & \
         "tkButton " & __Q("OK") & comma & __Q("Replace All") & comma & __Q("check") & comma & __Q("primary") & return & \
         "tkButton " & __Q("no") & comma & __Q("Cancel") & ",empty," & __Q("ghost") & return & \
         "tkButton " & __Q("head") & comma & __Q("Leave Out") & comma & __Q("filter") & comma & __Q("dark") & return & \
         "tkInput " & __Q("words") & comma & __Q("Find a word") & comma & __Q("search") & return & \
         "tkList " & __Q("list") & return & \
         "tkColumns " & __Q("list") & comma & __Q("Name") & " & return & " & __Q("Where") & ",true" & return & \
         "tkLabel " & __Q("label") & comma & __Q("Some words") & return & \
         "end tkBuild" & return & \
         "on tkLayout" & return & \
         "tkPlaceHeader the width of me, 300" & return & \
         "tkPlace " & __Q("switch") & ",200,14,tkWidth(" & __Q("switch") & "),22" & return & \
         "tkPlace " & __Q("head") & ",340,11,tkWidth(" & __Q("head") & "),28" & return & \
         "tkPlace " & __Q("words") & ",12,60,the width of me - 24,30" & return & \
         "tkPlace " & __Q("list") & ",12,98,the width of me - 24,120" & return & \
         "tkColumnsAt " & __Q("list") & comma & __Q("0,200") & comma & "1" & return & \
         "tkPlace " & __Q("panel") & ",12,226,the width of me - 24,160" & return & \
         "tkPlace " & __Q("box") & ",24,236,tkWidth(" & __Q("box") & "),22" & return & \
         "tkPlace " & __Q("one") & ",24,262,tkWidth(" & __Q("one") & "),22" & return & \
         "tkPlace " & __Q("two") & ",24,288,tkWidth(" & __Q("two") & "),22" & return & \
         "tkPlace " & __Q("where") & ",200,236,180,28" & return & \
         "tkPlace " & __Q("label") & ",200,280,180,18" & return & \
         "tkPlace " & __Q("OK") & ",24,340,tkWidth(" & __Q("OK") & "),30" & return & \
         "tkPlace " & __Q("no") & ",200,340,tkWidth(" & __Q("no") & "),30" & return & \
         "end tkLayout" & return & \
         "on tkAction pName, pValue, pNumber" & return & \
         "set the uTold of me to the uTold of me & pName & comma & pValue & comma & pNumber & return" & return & \
         "end tkAction"
end __Script

private function __Q pText
   return quote & pText & quote
end __Q

private command __Open
   set the uItems of stack kStack to "This Card" & return & "This Stack" & return & "-" & return & "All & Every/Open (Stacks)"
   set the defaultStack to kStack
   dispatch "tkOpen" to stack kStack with "100,100,600,500", 500, 400, 440, 300
   __Forget
end __Open

private command __Forget
   set the uTold of stack kStack to empty
end __Forget

private function __Told
   return line 1 to -1 of the uTold of stack kStack
end __Told

-- What the kit's function pName answers in that window
private function __Kit pName, p1, p2, p3
   set the defaultStack to kStack
   dispatch function pName to stack kStack with p1, p2, p3
   return the result
end __Kit

-- As the kit calls a click on one of its controls, or Space on it
private command __Click pName
   set the defaultStack to kStack
   __Forget
   send "mouseUp" to button pName of stack kStack
end __Click

on TestTheControlsHaveTheirNames
   local tName
   repeat for each item tName in "switch,box,one,two,where,OK,no,head"
      TestAssert "a button" && tName, there is a button tName of stack kStack
   end repeat
   repeat for each item tName in "words,list,label"
      TestAssert "a field" && tName, there is a field tName of stack kStack
   end repeat
   TestAssert "the window has the size it asks for", the width of stack kStack is 500 and the height of stack kStack is 400
   TestAssert "and its least size", the minWidth of stack kStack is 440 and the minHeight of stack kStack is 300
end TestTheControlsHaveTheirNames

on TestAClickTellsTheWindow
   __Click "OK"
   TestAssert "a button", __Told() is "OK,,"
   dispatch "tkEnable" to stack kStack with "OK", false
   __Click "OK"
   TestAssert "but not one that is disabled", __Told() is empty
   dispatch "tkEnable" to stack kStack with "OK", true
   __Click "OK"
   TestAssert "and again when it is enabled", __Told() is "OK,,"
end TestAClickTellsTheWindow

-- A disabled button lets the pointer through to what is under it
on TestADisabledButtonIsNotLit
   local tName
   repeat for each item tName in "OK,no"
      dispatch "tkEnable" to stack kStack with tName, true
      dispatch "mouseMove" to graphic (tName & "_bg") of stack kStack with 1, 1
      TestAssert tName && "gives the hand", the lockCursor
      dispatch "tkEnable" to stack kStack with tName, false
      TestAssert tName && "gives it no more when it is disabled", not the lockCursor
      dispatch "mouseMove" to graphic (tName & "_bg") of stack kStack with 2, 2
      TestAssert "nor when the pointer moves on it", not the lockCursor
   end repeat
   unlock cursor
end TestADisabledButtonIsNotLit

on TestTheCheckBoxes
   local tOff
   put the icon of button "box" of stack kStack into tOff
   TestAssert "it is off", not the hilite of button "box" of stack kStack
   dispatch "tkSetCheck" to stack kStack with "box", true
   TestAssert "a script ticks it", the hilite of button "box" of stack kStack
   TestAssert "and the window is not told", __Told() is empty
   TestAssert "its picture shows it", the hilitedIcon of button "box" of stack kStack is not tOff
   TestAssert "the switch is on", the hilite of button "switch" of stack kStack
   -- (radio buttons of one family: one is on, by a script or by a click)
   dispatch "tkSetCheck" to stack kStack with "two", true
   TestAssert "one of two", the hilite of button "two" of stack kStack and not the hilite of button "one" of stack kStack
   lock messages
   set the hilite of button "one" of stack kStack to true
   unlock messages
   __Click "one"
   TestAssert "and the other", the hilite of button "one" of stack kStack and not the hilite of button "two" of stack kStack
   TestAssert "the window is told once", __Told() is "one,true,"
   dispatch "tkEnable" to stack kStack with "box", false
   __Click "box"
   TestAssert "a disabled one tells nothing", __Told() is empty
end TestTheCheckBoxes

-- A button of the engine's that has the focus, or is disabled, shows
-- another icon than it shows at other times: each has to say on or off too
on TestEveryPictureOfACheckBoxSaysOnOrOff
   local tOn, tIcons, tProperty, tShown
   repeat for each item tOn in "false,true"
      dispatch "tkSetCheck" to stack kStack with "box", tOn
      repeat for each item tProperty in "icon,hilitedIcon,armedIcon,disabledIcon"
         put the tProperty of button "box" of stack kStack into tIcons[tOn][tProperty]
         TestAssert tProperty && "is there," && tOn, tIcons[tOn][tProperty] > 0
      end repeat
   end repeat
   TestAssert "with the focus", tIcons["true"]["armedIcon"] is not tIcons["false"]["armedIcon"]
   TestAssert "and disabled", tIcons["true"]["disabledIcon"] is not tIcons["false"]["disabledIcon"]
end TestEveryPictureOfACheckBoxSaysOnOrOff

on TestTheMenus
   local tText
   TestAssert "what is chosen", __Kit("tkChosen", "where") is "This Stack"
   put the text of button "where" of stack kStack into tText
   TestDiagnostic tText
   TestAssert "a line for each item", the number of lines of tText is 4
   __Forget
   send "menuPick 4" to button "where" of stack kStack
   TestAssert "the words as they were given", __Kit("tkChosen", "where") is "All & Every/Open (Stacks)"
   TestAssert "and the window is told", __Told() is "where,All & Every/Open (Stacks),"
   __Forget
   send "menuPick 4" to button "where" of stack kStack
   TestAssert "the same again is no news", __Told() is empty
end TestTheMenus

-- As the user chooses it: the engine reads the line of the menu and sends
-- what is behind its "/|"
on TestEachItemOfAMenu
   local tItems, tItem, tNumber, tWrong, tLabel, tLabels
   put "Plain" & return & "All & Every/Open (Stacks)" & return & "-" & return & "a|b" & return & "back\slash" & return & "!c a mark" & return & \
         "(off)" & return & "/A" & return & "-5 degrees" & return & numToCodepoint(228) & numToCodepoint(0x4E2D) & return & "50 %, and so on" into tItems
   dispatch "tkSetItems" to stack kStack with "where", tItems, "Plain"
   put the number of lines of tItems into tNumber
   repeat until tNumber is 0
      put line tNumber of tItems into tItem
      __Forget
      if tItem is not "-" and tNumber > 1 then
         set the menuHistory of button "where" of stack kStack to tNumber
         if __Told() is not ("where," & tItem & ",") then put tItem && "was" && quote & __Told() & quote & return after tWrong
         -- (as much of it as there is room for)
         put the label of button "where" of stack kStack into tLabel
         if tLabel ends with numToCodepoint(8230) then delete the last char of tLabel
         if tLabel is empty or not (tItem begins with tLabel) then put tItem && "is called" && tLabel & return after tLabels
      end if
      subtract 1 from tNumber
   end repeat
   TestDiagnostic tWrong && tLabels
   TestAssert "the window is told of each item as it is called", tWrong is empty
   TestAssert "and the menu shows it", tLabels is empty
end TestEachItemOfAMenu

-- Space, Return, Enter and Up open a menu from the keyboard. (Down does it
-- by the engine itself. Without a window, as here, the engine refuses to
-- open any, and its error says that it was asked to. The IDE's tour opens
-- one with real keys.)
on TestAMenuFromTheKeyboard
   local tMenu, tKey, tWrong, tError
   put the long id of button "where" of stack kStack into tMenu
   TestAssert "a menu has a border, so that the engine does not paint it as the title of a menu", the showBorder of tMenu
   TestAssert "and nobody sees that", the borderWidth of tMenu is 0
   repeat for each item tKey in "32,65293,65421,65362"
      put empty into tError
      try
         dispatch "rawKeyDown" to tMenu with tKey
         put it && the menuMode of tMenu into tError
      catch tError
      end try
      if tError is not "handled popup" and not (tError contains ",tkOpenMenu") then
         put tKey && tError & return after tWrong
      end if
   end repeat
   TestDiagnostic tWrong
   TestAssert "Space, Return, Enter and Up open it", tWrong is empty
   -- (as "popup" leaves it)
   set the menuMode of tMenu to "popup"
   dispatch "rawKeyDown" to tMenu with 65364
   TestAssert "Down is the engine's", it is "passed"
   TestAssert "which opens a pulldown menu with it", the menuMode of tMenu is "pulldown"
   set the menuMode of tMenu to "popup"
   dispatch "mouseDown" to tMenu with 1
   TestAssert "and with a click", the menuMode of tMenu is "pulldown"
   dispatch "rawKeyDown" to button "OK" of stack kStack with 32
   TestAssert "Space on a button is the engine's", it is "passed"
end TestAMenuFromTheKeyboard

on TestTyping
   __Forget
   put "rab" into field "words" of stack kStack
   dispatch "textChanged" to field "words" of stack kStack
   TestAssert "the window is told what was typed", __Told() is "words,rab,"
   TestAssert "the hint is gone", not the visible of field "words_hint" of stack kStack
   __Forget
   dispatch "tkSetText" to stack kStack with "words", empty
   TestAssert "a script empties it", field "words" of stack kStack is empty and __Told() is empty
   TestAssert "the hint is back", the visible of field "words_hint" of stack kStack
end TestTyping

-- A list that gets the focus with no line chosen chooses one itself, and
-- says nothing
on TestTheLists
   local tList
   put the long id of field "list" of stack kStack into tList
   dispatch "tkSetText" to stack kStack with "list", "one" & return & "two" & return & "three"
   dispatch "tkChoose" to stack kStack with "list", 2
   TestAssert "a script chooses a line", the hilitedLines of tList is 2 and __Told() is empty
   dispatch "tkChoose" to stack kStack with "list", empty
   TestAssert "or none", the hilitedLines of tList is empty

   set the hilitedLines of tList to 1
   dispatch "focusIn" to tList
   TestAssert "a line nobody clicked is not chosen", the hilitedLines of tList is empty and __Told() is empty

   dispatch "rawKeyDown" to tList with 65289
   set the hilitedLines of tList to 1
   dispatch "focusIn" to tList
   TestAssert "by the Tab key it is", the hilitedLines of tList is 1 and __Told() is "list,1,"

   __Forget
   set the hilitedLines of tList to 3
   dispatch "selectionChanged" to tList
   TestAssert "the window is told of a line", __Told() is "list,3,"
   __Forget
   dispatch "lkAction" to stack kStack with "tkSort:list:2"
   TestAssert "and of a click on a column's head", __Told() is "list,sort,2"
end TestTheLists

-- The engine has a line 1 in a list with nothing in it, and the arrow keys
-- choose it
on TestAnEmptyList
   local tList
   put the long id of field "list" of stack kStack into tList
   dispatch "tkSetText" to stack kStack with "list", empty
   __Forget
   set the hilitedLines of tList to 1
   TestAssert "(the engine chooses the line that is not there)", the hilitedLines of tList is 1
   dispatch "selectionChanged" to tList
   TestAssert "an arrow key chooses nothing in an empty list", the hilitedLines of tList is empty and __Told() is empty

   dispatch "tkChoose" to stack kStack with "list", 1
   TestAssert "nor does a script", the hilitedLines of tList is empty

   dispatch "rawKeyDown" to tList with 65289
   set the hilitedLines of tList to 1
   dispatch "focusIn" to tList
   TestAssert "nor the Tab key", the hilitedLines of tList is empty and __Told() is empty

   dispatch "tkSetText" to stack kStack with "list", "one"
   dispatch "tkChoose" to stack kStack with "list", 1
   TestAssert "a list with a line has it", the hilitedLines of tList is 1
end TestAnEmptyList

on TestWordsHaveRoom
   local tCut, tLine, tName
   openUnseen kStack
   -- (without the check boxes: a button's formatted size has room for its
   -- picture twice. They are measured below.)
   repeat for each line tLine in wordsWithoutRoom(kStack)
      if not matchText(tLine, "Off & on|One|Two|Watching") then
         put tLine & return after tCut
      end if
   end repeat
   if tCut is not empty then TestDiagnostic tCut
   TestAssert "the words of the controls have room", tCut is empty
   closeUnseen kStack
   repeat for each item tName in "OK,no,head,box,one,two,switch"
      TestDiagnostic tName & ":" && __Kit("tkWidth", tName)
      TestAssert tName && "asks for more than its words and its box", __Kit("tkWidth", tName) >= 20 + \
            measureText(the label of button tName of stack kStack, the long id of button tName of stack kStack)
      TestAssert tName && "has the room it asks for", the width of button tName of stack kStack + 4 >= __Kit("tkWidth", tName)
   end repeat
end TestWordsHaveRoom

on TestWordsAreCutToARoom
   local tObj, tLong, tCut
   put the long id of field "label" of stack kStack into tObj
   put "a long name of an object that has no room in its column" into tLong
   put __Kit("tkFit", tLong, 120, tObj) into tCut
   TestDiagnostic tCut && measureText(tCut, tObj)
   TestAssert "the words end with a mark", the last char of tCut is numToCodepoint(0x2026)
   TestAssert "and begin as they did", tLong begins with (char 1 to -2 of tCut)
   TestAssert "they fit", measureText(tCut, tObj) <= 120
   TestAssert "and most of the room is used", measureText(tCut, tObj) > 100
   TestAssert "short ones stay", __Kit("tkFit", "short", 120, tObj) is "short"
end TestWordsAreCutToARoom

-- The window is made again for the other appearance, with all that the user
-- did in it
on TestWhatTheUserDidStays
   local tDark, tHead
   repeat for each item tDark in "true,false"
      dispatch "tkSetCheck" to stack kStack with "box", true
      dispatch "tkSetCheck" to stack kStack with "switch", false
      dispatch "tkSetText" to stack kStack with "words", "typed"
      dispatch "tkSetText" to stack kStack with "list", "one" & return & "two" & return & "three"
      dispatch "tkChoose" to stack kStack with "list", 2
      send "menuPick 1" to button "where" of stack kStack
      dispatch "tkEnable" to stack kStack with "no", false
      dispatch "tkShow" to stack kStack with "label", false
      dispatch "lkSetDark" to stack kStack with tDark
      dispatch "tkRebuild" to stack kStack
      if tDark then
         put "dark:" into tHead
      else
         put "light:" into tHead
      end if
      TestAssert tHead && "ticks", the hilite of button "box" of stack kStack and not the hilite of button "switch" of stack kStack
      TestAssert tHead && "words", field "words" of stack kStack is "typed"
      TestAssert tHead && "a list and its line", the number of lines of field "list" of stack kStack is 3 and the hilitedLines of field "list" of stack kStack is 2
      TestAssert tHead && "a menu", __Kit("tkChosen", "where") is "This Card"
      TestAssert tHead && "a disabled button", not the enabled of button "no" of stack kStack
      TestAssert tHead && "a hidden label", not the visible of field "label" of stack kStack
      dispatch "tkShow" to stack kStack with "label", true
      dispatch "tkEnable" to stack kStack with "no", true
   end repeat
end TestWhatTheUserDidStays

-- How far two colours are apart, as WCAG has it: 1 (the same) to 21
private function __Contrast pOne, pOther
   local tLight, tPart, tNumber, i
   repeat with tNumber = 1 to 2
      put 0 into tLight[tNumber]
      repeat with i = 1 to 3
         if tNumber is 1 then
            put item i of pOne / 255 into tPart
         else
            put item i of pOther / 255 into tPart
         end if
         if tPart <= 0.03928 then
            put tPart / 12.92 into tPart
         else
            put ((tPart + 0.055) / 1.055) ^ 2.4 into tPart
         end if
         add tPart * item i of "0.2126,0.7152,0.0722" to tLight[tNumber]
      end repeat
   end repeat
   return (max(tLight[1], tLight[2]) + 0.05) / (min(tLight[1], tLight[2]) + 0.05)
end __Contrast

on TestTheWordsCanBeRead
   local tDark, tName, tInk, tGround, tHow
   repeat for each item tDark in "false,true"
      dispatch "lkSetDark" to stack kStack with tDark
      dispatch "tkRebuild" to stack kStack
      if tDark then
         put "in dark" into tHow
      else
         put "in light" into tHow
      end if
      repeat for each item tName in "OK,no,box,one,where"
         put the effective textColor of button tName of stack kStack into tInk
         if there is a graphic (tName & "_bg") of stack kStack then
            put the backgroundColor of graphic (tName & "_bg") of stack kStack into tGround
         else
            put __Kit("lkColor", "panel") into tGround
         end if
         TestDiagnostic tHow && tName & ":" && tInk && "on" && tGround && round(__Contrast(tInk, tGround), 1)
         TestAssert tName && "can be read" && tHow, __Contrast(tInk, tGround) >= 4.5
      end repeat
      repeat for each item tName in "list,words,label"
         put the effective textColor of field tName of stack kStack into tInk
         put __Kit("lkColor", "panel") into tGround
         TestAssert tName && "can be read" && tHow, __Contrast(tInk, tGround) >= 4.5
      end repeat
      put the hiliteColor of field "list" of stack kStack into tGround
      TestAssert "a chosen line can be read" && tHow, __Contrast("255,255,255", tGround) >= 4.5
   end repeat
   dispatch "lkSetDark" to stack kStack with false
   dispatch "tkRebuild" to stack kStack
end TestTheWordsCanBeRead

################################################################################
#
# What only some windows have: lists that share the work, entry fields of
# several lines, notices, how far a work is
#

private function __MoreScript
   return "on tkBuild" & return & \
         "tkHeader " & __Q("More") & comma & __Q("search") & return & \
         "tkInput " & __Q("several") & comma & __Q("Several lines") & comma & __Q("search") & ",empty,empty,true" & return & \
         "tkLabel " & __Q("beside") & comma & __Q("Find") & return & \
         "tkNotice " & __Q("notice") & comma & __Q("triangle-alert") & return & \
         "tkList " & __Q("things") & ",empty,empty,true" & return & \
         "tkList " & __Q("places") & ",empty,empty,true,true" & return & \
         "tkButton " & __Q("do") & comma & __Q("Replace") & comma & __Q("replace") & comma & __Q("ghost") & return & \
         "tkButton " & __Q("plain") & comma & __Q("Open") & return & \
         "tkList " & __Q("parts") & return & \
         "tkColumns " & __Q("parts") & comma & __Q("A") & "&return&" & __Q("B") & "&return&" & __Q("C") & ",true," & __Q("1,2") & return & \
         "tkDivider " & __Q("between") & comma & __Q("down") & return & \
         "end tkBuild" & return & \
         "on tkLayout" & return & \
         "tkPlaceHeader the width of me, 200" & return & \
         "tkPlaceBeside " & __Q("beside") & ",12,75,40" & return & \
         "tkPlace " & __Q("several") & ",60,60,300,tkLinesHeight(" & __Q("several") & ",4)" & return & \
         "tkPlace " & __Q("notice") & ",12,160,the width of me - 24,34,90" & return & \
         "tkPlace " & __Q("things") & ",12,200,the width of me - 24,80" & return & \
         "tkPlace " & __Q("places") & ",12,290,the width of me - 24,80" & return & \
         "tkPlace " & __Q("do") & ",300,376,160,28" & return & \
         "tkPlace " & __Q("plain") & ",12,376,100,28" & return & \
         "tkPlace " & __Q("parts") & ",12,100,the width of me - 24,56" & return & \
         "tkColumnsAt " & __Q("parts") & comma & __Q("0,100,200") & return & \
         "tkPlace " & __Q("between") & ",12,280,the width of me - 24,9" & return & \
         "end tkLayout" & return & \
         "on tkAction pName, pValue, pNumber" & return & \
         "set the uTold of me to the uTold of me & pName & comma & pValue & comma & pNumber & return" & return & \
         "end tkAction" & return & \
         "on tkFocused pName" & return & \
         "set the uFocused of me to pName" & return & \
         "end tkFocused" & return & \
         "on tkEscape" & return & \
         "if the uEscapes of me is not true then pass tkEscape" & return & \
         "set the uTold of me to the uTold of me & " & __Q("escape") & " & return" & return & \
         "end tkEscape" & return & \
         "on tkRebuilt" & return & \
         "set the uRebuilt of me to the uRebuilt of me + 1" & return & \
         "end tkRebuilt"
end __MoreScript

private command __OpenMore
   create invisible stack kMore
   set the script of stack kMore to __MoreScript()
   set the behavior of stack kMore to the long id of stack kKit
   set the defaultStack to kMore
   dispatch "tkOpen" to stack kMore with "100,100,600,520", 500, 420, 440, 300
   dispatch "tkSetText" to stack kMore with "things", "one" & return & "two" & return & "three"
   dispatch "tkSetText" to stack kMore with "places", "a" & return & "b" & return & "c"
   set the uTold of stack kMore to empty
end __OpenMore

private command __Say pName, p1, p2, p3, p4
   set the defaultStack to kMore
   dispatch pName to stack kMore with p1, p2, p3, p4
end __Say

private function __More pName, p1, p2, p3
   set the defaultStack to kMore
   dispatch function pName to stack kMore with p1, p2, p3
   return the result
end __More

private function __MoreTold
   local tTold
   put line 1 to -1 of the uTold of stack kMore into tTold
   set the uTold of stack kMore to empty
   return tTold
end __MoreTold

on TestOpeningALine
   __OpenMore
   __Say "tkChoose", "things", 2
   send "returnKey" to field "things" of stack kMore
   TestAssert "Return opens the line that is chosen", __MoreTold() is "things,open,2"
   send "enterKey" to field "things" of stack kMore
   TestAssert "and so does Enter", __MoreTold() is "things,open,2"
   __Say "tkChoose", "things", "1,3"
   send "returnKey" to field "things" of stack kMore
   TestAssert "the first of several", __MoreTold() is "things,open,1"
   __Say "tkChoose", "things", empty
   send "returnKey" to field "things" of stack kMore
   TestAssert "none when none is chosen", __MoreTold() is empty
end TestOpeningALine

on TestTheEscapeKey
   dispatch "escapeKey" to button "OK" of stack kStack
   TestAssert "Escape is passed on where the window has no use for it", it is not "handled"
   __OpenMore
   dispatch "escapeKey" to button "plain" of stack kMore
   TestAssert "and where it says so", it is not "handled" and __MoreTold() is empty
   set the uEscapes of stack kMore to true
   dispatch "escapeKey" to button "plain" of stack kMore
   TestAssert "a window that uses it is told", it is "handled" and __MoreTold() is "escape"
   dispatch "escapeKey" to field "several" of stack kMore
   TestAssert "from a field as well", it is "handled" and __MoreTold() is "escape"
end TestTheEscapeKey

on TestSeveralLinesInAField
   local tOne, tThree, tMost
   __OpenMore
   put __More("tkLinesHeight", "several", 4) into tOne
   TestAssert "as high as a field of one line", tOne is 30
   __Say "tkSetText", "several", "a" & return & "b" & return & "c"
   put __More("tkLinesHeight", "several", 4) into tThree
   TestAssert "and higher by its lines", tThree is 30 + 2 * the effective textHeight of field "several" of stack kMore
   __Say "tkSetText", "several", "a" & return & "b" & return & "c" & return
   TestAssert "a line that was begun is one", __More("tkLinesHeight", "several", 4) > tThree
   __Say "tkSetText", "several", "a" & return & "b" & return & "c" & return & "d" & return & "e" & return & "f"
   put __More("tkLinesHeight", "several", 4) into tMost
   TestAssert "up to the most", tMost is 30 + 3 * the effective textHeight of field "several" of stack kMore
   __Say "tkLayout"
   TestAssert "the box is as high", the height of graphic "several_bg" of stack kMore is tMost
   TestAssert "all its lines are seen", the height of field "several" of stack kMore >= 4 * the effective textHeight of field "several" of stack kMore
   TestAssert "the icon stays at its first line", item 2 of the loc of image "several_icon" of stack kMore - the top of graphic "several_bg" of stack kMore <= 17
   TestAssert "a return can be typed in it", not the autoTab of field "several" of stack kMore
end TestSeveralLinesInAField

on TestALabelBesideAField
   local tWords, tField
   __OpenMore
   -- (the middle of a small letter is a third of its size above the line)
   put item 2 of the formattedRect of line 1 of field "beside" of stack kMore into tWords
   put item 2 of the formattedRect of line 1 of field "several" of stack kMore into tField
   TestDiagnostic tWords && tField
   TestAssert "the words of both are on one line", abs(tWords - tField) <= 2
end TestALabelBesideAField

on TestANotice
   local tLong, tObj
   __OpenMore
   put the long id of field "notice" of stack kMore into tObj
   __Say "tkSetText", "notice", "Two stacks were changed"
   TestAssert "its words", the text of tObj is "Two stacks were changed" and the toolTip of tObj is empty
   put "Changed, but not open: a stack with a long name, another with a name as long, and a third that has no room here" into tLong
   __Say "tkSetText", "notice", tLong
   TestAssert "cut to the room they have", the last char of the text of tObj is numToCodepoint(0x2026) and tLong begins with (char 1 to -2 of the text of tObj)
   TestAssert "all of them are its tool tip", the toolTip of tObj is tLong
   TestAssert "the room for a button beside it is free", the right of tObj <= the right of graphic "notice_bg" of stack kMore - 90
   TestAssert "they fit", measureText(the text of tObj, tObj) <= the width of tObj
   lock messages
   set the width of stack kMore to 1100
   unlock messages
   __Say "tkLayout"
   TestAssert "with more room there are more words", the text of tObj is tLong and the toolTip of tObj is empty
   __Say "tkShow", "notice", false
   TestAssert "all of it is hidden", not __More("tkVisible", "notice") and not the visible of graphic "notice_bg" of stack kMore and not the visible of image "notice_icon" of stack kMore
   __Say "tkShow", "notice", true
   TestAssert "and shown", __More("tkVisible", "notice") and the visible of graphic "notice_bg" of stack kMore and the visible of image "notice_icon" of stack kMore
end TestANotice

on TestOtherWordsForAButton
   local tObj, tIcon, tWords, tWas
   __OpenMore
   put the long id of button "do" of stack kMore into tObj
   put the long id of image "do_icon" of stack kMore into tIcon
   __Say "tkSetLabel", "do", "Replace 12 Places"
   TestAssert "its words", the label of tObj is "Replace 12 Places"
   TestAssert "in the same place", the rect of tObj is "300,376,460,404"
   -- (the icon and the words together are in its middle)
   put measureText(the label of tObj, tObj) into tWords
   TestDiagnostic the left of tIcon && tWords
   TestAssert "in its middle", abs((the left of tIcon + (22 + tWords) / 2) - 380) <= 2
   TestAssert "the room for them is another", __More("tkWidth", "do") > tWords + 22
   put the text of tIcon into tWas
   __Say "tkSetIcon", "do", "undo-2"
   TestAssert "another icon", the text of tIcon is not tWas and the text of tIcon is not empty
end TestOtherWordsForAButton

-- Of two lists the one that is worked in has the strong choice
on TestTheListInFront
   local tThings, tPlaces, tStrong, tSoft, tTint, tDark
   __OpenMore
   repeat for each item tDark in "false,true"
      __Say "lkSetDark", tDark
      __Say "tkRebuild"
      -- (the controls are others now)
      put the long id of field "things" of stack kMore into tThings
      put the long id of field "places" of stack kMore into tPlaces
      __Say "tkInFront", "things", true
      __Say "tkInFront", "places", false
      put the hiliteColor of tThings into tStrong
      put the hiliteColor of tPlaces into tTint
      TestAssert "the one in front is in the accent, dark:" && tDark, tStrong is __More("tkAccent")
      TestAssert "its chosen words can be read, dark:" && tDark, __Contrast("255,255,255", tStrong) >= 4.5
      __Say "tkInFront", "things", false
      __Say "tkInFront", "places", true
      put the hiliteColor of tThings into tSoft
      TestAssert "the other is a tint of it, dark:" && tDark, tSoft is not tStrong and __Contrast(tSoft, __More("lkColor", "panel")) < __Contrast(tStrong, __More("lkColor", "panel"))
      TestAssert "with words that can be read, dark:" && tDark, __Contrast(__More("lkColor", "ink"), tSoft) >= 4.5
      -- (a list with colors in its words has a tint in front too)
      TestAssert "a soft one is a tint in front, and a stronger one, dark:" && tDark, the hiliteColor of tPlaces is not tTint and \
            __Contrast(__More("lkColor", "ink"), the hiliteColor of tPlaces) >= 4.5 and __Contrast(the hiliteColor of tPlaces, __More("lkColor", "panel")) > __Contrast(tTint, __More("lkColor", "panel"))
   end repeat
   __Say "lkSetDark", false
   __Say "tkRebuild"
end TestTheListInFront

on TestWhichListHasTheKeyboard
   __OpenMore
   __Say "tkChoose", "places", 1
   send "focusIn" to field "places" of stack kMore
   TestAssert "the window hears which", the uFocused of stack kMore is "places"
   send "focusIn" to field "things" of stack kMore
   TestAssert "and when it is the other", the uFocused of stack kMore is "things"
   send "focusIn" to field "several" of stack kMore
   TestAssert "an entry field is no list", the uFocused of stack kMore is "things"
   -- (a window without that handler needs none)
   send "focusIn" to field "list" of stack kStack
   TestAssert "nothing is the matter with a window that does not ask", the result is empty
end TestWhichListHasTheKeyboard

-- The mouse at pX, pY over the divider pName (a real drag is told of with
-- the same messages)
private command __PointAt pName, pX, pY
   set the defaultStack to kMore
   dispatch "mouseMove" to button pName of stack kMore with pX, pY
end __PointAt

private function __Lit pName
   return the backgroundColor of graphic (pName & "_mark") of stack kMore is __More("tkAccent")
end __Lit

on TestTheEdgeOfAColumn
   local tLeft, tEdge, tMore
   __OpenMore
   put the left of field "parts" of stack kMore + 3 into tLeft
   put "button " & quote & "parts_edge1" & quote & " of stack " & quote & kMore & quote into tEdge
   TestAssert "it is where the next column begins", item 1 of the loc of tEdge is tLeft + 100 and item 1 of the loc of button "parts_edge2" of stack kMore is tLeft + 200
   TestAssert "beside the words of the heads", item 2 of the loc of tEdge > the top of graphic "parts_bg" of stack kMore and the bottom of tEdge <= the top of field "parts" of stack kMore
   TestAssert "the last column has none", there is no button "parts_edge3" of stack kMore

   TestAssert "its mark is no more than a line", not __Lit("parts_edge1") and the width of graphic "parts_edge1_mark" of stack kMore is 1
   __PointAt "parts_edge1", tLeft + 100, 110
   -- (an engine without a screen has no cursor to ask for)
   TestAssert "the pointer over it lights it, and is another pointer", __Lit("parts_edge1") and the lockCursor and __MoreTold() is empty

   dispatch "mouseDown" to tEdge with 1
   TestAssert "a click alone changes nothing", __MoreTold() is empty
   __PointAt "parts_edge1", tLeft + 130, 110
   TestAssert "dragged, the window is told where the edge should be", __MoreTold() is "parts,column,1,130"
   __PointAt "parts_edge1", tLeft - 400, 300
   TestAssert "wherever that is", __MoreTold() is "parts,column,1,-400"
   dispatch "mouseUp" to tEdge with 1
   __PointAt "parts_edge1", tLeft + 90, 110
   TestAssert "let go, it stays where it is", __MoreTold() is empty

   dispatch "mouseMove" to field "things" of stack kMore with 30, 220
   TestAssert "the pointer somewhere else, it is a line again", not __Lit("parts_edge1") and not the lockCursor

   dispatch "mouseDown" to tEdge with 1
   dispatch "mouseRelease" to tEdge with 1
   __PointAt "parts_edge1", tLeft + 60, 110
   TestAssert "let go outside of it is let go too", __MoreTold() is empty
   dispatch "mouseDown" to tEdge with 1
   -- (it is asked for a second later, or when the computer comes to it)
   wait 1000 milliseconds with messages
   repeat 400 times
      if not (the pendingMessages contains "tkRest") then exit repeat
      wait 10 milliseconds with messages
   end repeat
   __PointAt "parts_edge1", tLeft + 60, 110
   TestAssert "and when nobody was told of it", __MoreTold() is empty
   dispatch "mouseDown" to tEdge with 3
   __PointAt "parts_edge1", tLeft + 60, 110
   TestAssert "the right button does not take hold of it", __MoreTold() is empty

   dispatch "mouseDoubleUp" to button "parts_edge2" of stack kMore with 1
   TestAssert "a double click asks for the width that fits", __MoreTold() is "parts,column,2,"

   __Say "tkColumnsAt", "parts", "0,160,210"
   TestAssert "it goes where the column goes", item 1 of the loc of tEdge is tLeft + 160 and item 1 of the loc of button "parts_edge2" of stack kMore is tLeft + 210
   __Say "tkShow", "parts", false
   TestAssert "it is hidden with the list", not the effective visible of tEdge
   __Say "tkShow", "parts", true
   TestAssert "and shown with it", the effective visible of tEdge
   dispatch "mouseMove" to field "things" of stack kMore with 30, 220
end TestTheEdgeOfAColumn

on TestWhatIsBetweenTwoLists
   local tBetween, tMark
   __OpenMore
   put "button " & quote & "between" & quote & " of stack " & quote & kMore & quote into tBetween
   put "graphic " & quote & "between_mark" & quote & " of stack " & quote & kMore & quote into tMark
   TestAssert "it is a grip in the middle", the loc of tBetween is "250,284" and the width of tMark is 32 and the height of tMark is 3 and item 1 of the loc of tMark is 250
   __PointAt "between", 100, 284
   TestAssert "the pointer over it lights it, and is another pointer", __Lit("between") and the lockCursor
   dispatch "mouseDown" to tBetween with 1
   __PointAt "between", 100, 310
   TestAssert "dragged, the window is told where it should be", __MoreTold() is "between,drag,310"
   dispatch "mouseUp" to tBetween with 1
   dispatch "mouseDoubleUp" to tBetween with 1
   TestAssert "a double click puts it back", __MoreTold() is "between,reset,"
   __PointAt "between", 100, 284
   __Say "tkRebuild"
   TestAssert "made anew it is not lit, and the pointer is free", not __Lit("between") and not the lockCursor
   __PointAt "between", 100, 284
   TestAssert "and can be lit", __Lit("between")
   dispatch "mouseLeave" to tBetween
   TestAssert "it goes dark when the pointer leaves", not __Lit("between") and not the lockCursor
end TestWhatIsBetweenTwoLists

on TestHowFarAWorkIs
   local tObj
   __OpenMore
   put the long id of graphic "tk_progress" of stack kMore into tObj
   TestAssert "nothing is shown without one", not the visible of tObj
   __Say "tkProgress", 0.5
   TestAssert "half the window's width", the visible of tObj and the width of tObj is 250
   __Say "tkProgress", 0
   TestAssert "a little is seen from the beginning", the visible of tObj and the width of tObj > 4 and the width of tObj < 20
   __Say "tkProgress", 1.5
   TestAssert "never more than all", the width of tObj is 500
   __Say "tkProgress"
   TestAssert "gone when it is done", not the visible of tObj
end TestHowFarAWorkIs

on TestMarkedWordsCanBeRead
   local tDark, tMark
   __OpenMore
   repeat for each item tDark in "false,true"
      __Say "lkSetDark", tDark
      put __More("tkMarker") into tMark
      TestDiagnostic tMark
      TestAssert "the words on a mark, dark:" && tDark, __Contrast(__More("lkColor", "ink"), tMark) >= 4.5
      TestAssert "the mark is seen, dark:" && tDark, tMark is not __More("lkColor", "panel")
   end repeat
   __Say "lkSetDark", false
end TestMarkedWordsCanBeRead

on TestTheIcons
   local tName, tMissing
   __OpenMore
   repeat for each item tName in "folder-open,list-x,replace,square-arrow-out-up-right,undo-2,triangle-alert,search,x,sliders-horizontal"
      if __More("tkIconPaths", tName) is empty then put tName & space after tMissing
   end repeat
   TestDiagnostic tMissing
   TestAssert "each icon that a window asks for is there", tMissing is empty
   TestAssert "one that is not there is nothing", __More("tkIconPaths", "no such icon") is empty
end TestTheIcons

on TestWhatTheWindowDidStays
   local tDark, tHead, tIcon, tOther
   __OpenMore
   set the uRebuilt of stack kMore to 0
   repeat for each item tDark in "true,false"
      if tDark then put "dark:" into tHead
      else put "light:" into tHead
      __Say "tkSetLabel", "do", "Replace 3 Places"
      __Say "tkSetIcon", "do", "undo-2"
      __Say "tkSetText", "notice", "Something to know"
      __Say "tkShow", "notice", true
      __Say "tkSay", "3 of 4 (" & tDark & ")"
      __Say "tkSetText", "several", "a" & return & "b"
      __Say "tkChoose", "places", "1,3"
      __Say "tkInFront", "things", false
      __Say "tkInFront", "places", true
      __Say "lkSetDark", tDark
      __Say "tkRebuild"
      TestAssert tHead && "the words of a button", the label of button "do" of stack kMore is "Replace 3 Places" and the rect of button "do" of stack kMore is "300,376,460,404"
      put the text of image "do_icon" of stack kMore into tIcon
      __Say "tkSetIcon", "do", "replace"
      put the text of image "do_icon" of stack kMore into tOther
      __Say "tkSetIcon", "do", "undo-2"
      TestAssert tHead && "its icon", tIcon is the text of image "do_icon" of stack kMore and tIcon is not tOther
      TestAssert tHead && "a notice", the text of field "notice" of stack kMore is "Something to know" and __More("tkVisible", "notice")
      TestAssert tHead && "the line in the header", the text of field "tk_line" of stack kMore is "3 of 4 (" & tDark & ")"
      TestAssert tHead && "several lines", the text of field "several" of stack kMore is "a" & return & "b"
      TestAssert tHead && "several that are chosen", the hilitedLines of field "places" of stack kMore is "1,3"
      TestAssert tHead && "the list in front", the hiliteColor of field "things" of stack kMore is not __More("tkAccent")
   end repeat
   TestAssert "the window can put back what the kit does not know", the uRebuilt of stack kMore is 2
end TestWhatTheWindowDidStays
