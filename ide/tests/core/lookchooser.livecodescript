script "CoreLookChooser"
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


-- OXT-Beyond Experimental: the chooser of the IDE's colour
-- (oxtIDEColorChooser), in a window of the test's own and on the page
-- "Appearance" of the Preferences: what is drawn, what a click and a key
-- do, and that it follows a choice made anywhere else.

constant kWindow = "TestLookChooserWindow"
constant kPreferences = "revPreferencesGUI"
constant kChoices = "Default,Blue,Sky,Teal,Green,Gold,Orange,Red,Rose,Pink,Grey,Own"
constant kNames = "Purple,Blue,Sky,Teal,Green,Gold,Orange,Red,Rose,Pink,Gray,Your own"

local sChoice, sOwn, sLoaded

on TestSetup
   put oxtIDEGetPreference("cIDELookAccent") into sChoice
   put oxtIDEGetPreference("cIDELookOwnColor") into sOwn
   put the mainStacks into sLoaded
   oxtIDESetPreference "cIDELookAccent", empty
   oxtIDESetPreference "cIDELookOwnColor", empty
   create invisible stack kWindow
   set the defaultStack to kWindow
   set the rect of stack kWindow to 100, 100, 900, 700
   create group "colors"
   -- (a window that answers clicks and keys itself)
   set the script of card 1 of stack kWindow to "on mouseDown" & return & "set the cHeard of me to the cHeard of me & " & quote & "down," & quote & return & "end mouseDown" & return & \
         "on mouseUp" & return & "set the cHeard of me to the cHeard of me & " & quote & "up," & quote & return & "end mouseUp" & return & \
         "on keyDown pKey" & return & "set the cHeard of me to the cHeard of me & " & quote & "key," & quote & return & "end keyDown"
end TestSetup

on TestTeardown
   local tGroup
   if there is a stack kWindow then
      repeat for each item tGroup in "colors,other"
         if there is a group tGroup of stack kWindow then
            oxtIDEUnsubscribe "ideLookColorChanged", the long id of group tGroup of stack kWindow
            oxtIDEUnsubscribe "ideSystemAppearanceChanged", the long id of group tGroup of stack kWindow
         end if
      end repeat
      delete stack kWindow
   end if
   if kPreferences is among the lines of the openStacks then close stack kPreferences
   if kPreferences is among the lines of the mainStacks and kPreferences is not among the lines of sLoaded then delete stack kPreferences
   oxtIDESetPreference "cIDELookOwnColor", sOwn
   if sChoice is empty then put "Default" into sChoice
   oxtIDESetLookAccent sChoice
   TestSendWaitingMessages
end TestTeardown

private function __Group
   return the long id of group "colors" of stack kWindow
end __Group

-- Whether the rect pInner is in the rect pOuter
private function __IsIn pInner, pOuter
   return item 1 of pInner >= item 1 of pOuter and item 2 of pInner >= item 2 of pOuter and \
         item 3 of pInner <= item 3 of pOuter and item 4 of pInner <= item 4 of pOuter
end __IsIn

private function __Overlap pOne, pOther
   return item 1 of pOne < item 3 of pOther and item 3 of pOne > item 1 of pOther and \
         item 2 of pOne < item 4 of pOther and item 4 of pOne > item 2 of pOther
end __Overlap

-- The choice that has the ring round it, by where the ring is
private function __Ringed pGroup, pRing
   local tChoice
   if not the visible of graphic pRing of pGroup then return "none"
   repeat for each item tChoice in kChoices
      if the loc of graphic pRing of pGroup is the loc of graphic ("swatch_" & tChoice) of pGroup then return tChoice
   end repeat
   return "nowhere"
end __Ringed

private command __Draw pWide, pSmall, pInk
   oxtIDEColorChooser __Group(), "20,30" & comma & 20 + pWide & comma & 30 + oxtIDEColorChooserHeight(pWide, pSmall), pInk, pSmall
   TestAssert "drawn" && pWide && "wide", the result is empty
end __Draw

on TestHowHighItIs
   local tLine
   -- how wide, small or not, and how high: in one row, in two and so on
   repeat for each line tLine in "1000,false,66" & return & "672,false,66" & return & "671,false,140" & return & "336,false,140" & return & \
         "335,false,214" & return & "224,false,214" & return & "384,true,32" & return & "383,true,66" & return & "204,true,66" & return & "192,true,66" & return & "191,true,100"
      TestAssert item 1 to 2 of ("is" && item 1 of tLine & ", small" && item 2 of tLine), oxtIDEColorChooserHeight(item 1 of tLine, item 2 of tLine) is item 3 of tLine
   end repeat
end TestHowHighItIs

on TestWhatIsDrawn
   local tSize, tWide, tSmall, tGroup, tChoice, tCells, tOther, tRect, tTogether, tOut, tCut, tName, tSizes, tPick, tField
   put __Group() into tGroup
   repeat for each line tSize in "720,false" & return & "360,false" & return & "240,false" & return & "400,true" & return & "204,true"
      put item 1 of tSize into tWide
      put item 2 of tSize into tSmall
      __Draw tWide, tSmall, empty
      put "20,30" & comma & 20 + tWide & comma & 30 + oxtIDEColorChooserHeight(tWide, tSmall) into tRect
      put empty into tCells
      put empty into tTogether
      put empty into tOut
      put empty into tCut
      put empty into tSizes
      repeat for each item tChoice in kChoices
         put the long id of button ("pick_" & tChoice) of tGroup into tPick
         if not __IsIn(the rect of tPick, tRect) then put tChoice & comma after tOut
         if not __IsIn(the rect of graphic ("swatch_" & tChoice) of tGroup, the rect of tPick) then put tChoice && "swatch," after tOut
         repeat for each line tOther in tCells
            if __Overlap(the rect of tPick, the rect of button ("pick_" & tOther) of tGroup) then put tChoice && "and" && tOther & comma after tTogether
         end repeat
         put tChoice & return after tCells
         put item itemOffset(tChoice, kChoices) of kNames into tName
         if tSmall then
            if there is a field ("name_" & tChoice) of tGroup then
               put tChoice && "has a name," after tOut
            end if
            if tChoice is not "Own" and the tooltip of tPick is not tName then
               put tChoice && "has no tooltip," after tOut
            end if
            next repeat
         end if
         put the long id of field ("name_" & tChoice) of tGroup into tField
         if the text of tField is not tName or not __IsIn(the rect of tField, tRect) then
            put tChoice & "'s name," after tOut
         end if
         if the formattedWidth of tField > the width of tField or the formattedHeight of tField > the height of tField + 4 then
            put tChoice && the formattedWidth of tField & "x" & the formattedHeight of tField & comma after tCut
         end if
         put the textSize of tField & comma after tSizes
      end repeat
      if tOut & tTogether & tCut is not empty then TestDiagnostic tWide & ":" && tOut & ";" && tTogether & ";" && tCut
      TestAssert "all of it is in its place, in" && tWide, tOut is empty
      TestAssert "nothing is over anything else, in" && tWide, tTogether is empty
      TestAssert "no name is cut, in" && tWide, tCut is empty
      if not tSmall then
         TestAssert "the names have one size, in" && tWide, replaceText(tSizes, item 1 of tSizes & comma, empty) is empty and item 1 of tSizes >= 9
      end if
      TestAssert "the mark is on the choice made, in" && tWide, __Ringed(tGroup, "ring") is "Default" and __IsIn(the rect of graphic "tick" of tGroup, the rect of graphic "swatch_Default" of tGroup)
      TestAssert "no other mark is shown, in" && tWide, __Ringed(tGroup, "over") is "none" and __Ringed(tGroup, "focus") is "none"
      TestAssert "the group is as large as was said, in" && tWide, the rect of tGroup is tRect
   end repeat
end TestWhatIsDrawn

-- The colours that a swatch runs from and to, a line each
private function __Swatch pGroup, pChoice
   local tLine, tColors
   repeat for each line tLine in the fillGradient["ramp"] of graphic ("swatch_" & pChoice) of pGroup
      put item 2 to 4 of tLine & return after tColors
   end repeat
   return char 1 to -2 of tColors
end __Swatch

on TestTheSwatchesAreTheirColors
   local tGroup, tChoice, tPair, tWrong
   __Draw 720, false, "12,34,56"
   put __Group() into tGroup
   repeat for each item tChoice in kChoices
      if tChoice is "Own" then next repeat
      put oxtIDELookSwatch(tChoice) into tPair
      if the number of lines of tPair is not 2 or __Swatch(tGroup, tChoice) is not tPair then
         put tChoice & ":" && __Swatch(tGroup, tChoice) & comma after tWrong
      end if
      if the textColor of field ("name_" & tChoice) of tGroup is not "12,34,56" then
         put tChoice && "ink:" && the textColor of field ("name_" & tChoice) of tGroup & comma after tWrong
      end if
   end repeat
   TestAssert "each swatch is in its choice's colours, and its name in the window's", tWrong is empty
   if tWrong is not empty then TestDiagnostic tWrong
   TestAssert "the one for a colour of one's own has them all, before there is one", the fillGradient["type"] of graphic "swatch_Own" of tGroup is "conical"
   oxtIDESetLookAccent "0,90,160"
   TestSendWaitingMessages
   TestAssert "and then that one", the fillGradient["type"] of graphic "swatch_Own" of tGroup is "linear" and __Swatch(tGroup, "Own") is oxtIDELookSwatch("0,90,160")
   TestAssert "which has the mark", __Ringed(tGroup, "ring") is "Own"
end TestTheSwatchesAreTheirColors

on TestAClick
   local tGroup
   __Draw 720, false
   put __Group() into tGroup
   send "mouseEnter" to button "pick_Teal" of tGroup
   TestAssert "the pointer is on it", __Ringed(tGroup, "over") is "Teal"
   send "mouseDown 1" to button "pick_Teal" of tGroup
   TestAssert "not yet", oxtIDELookAccent() is "Default"
   send "mouseUp 1" to button "pick_Teal" of tGroup
   TestAssert "the choice is made", oxtIDELookAccent() is "Teal" and oxtIDEGetPreference("cIDELookAccent") is "Teal"
   TestAssert "and marked", __Ringed(tGroup, "ring") is "Teal"
   send "mouseLeave" to button "pick_Teal" of tGroup
   TestAssert "the pointer has gone", __Ringed(tGroup, "over") is "none"
   send "mouseUp 3" to button "pick_Blue" of tGroup
   TestAssert "another button of the mouse chooses nothing", oxtIDELookAccent() is "Teal"
   TestAssert "the window hears nothing of the clicks", the cHeard of card 1 of stack kWindow is empty
   send "mouseUp 1" to button "pick_Default" of tGroup
   TestAssert "back to purple", oxtIDELookAccent() is "Default" and oxtIDEGetPreference("cIDELookAccent") is empty and __Ringed(tGroup, "ring") is "Default"
end TestAClick

-- Tab comes to the choice made only; the arrows go on from it, in a row
-- and from one to the next; Space, Return and Enter choose
on TestTheKeyboard
   local tGroup, tLine, tAt
   -- six in a row
   __Draw 360, false
   put __Group() into tGroup
   oxtIDESetLookAccent "Teal"
   TestSendWaitingMessages
   TestAssert "Tab comes to the choice made, and to no other", __Stops(tGroup) is "Teal,"
   send "focusIn" to button "pick_Teal" of tGroup
   TestAssert "it is seen there", __Ringed(tGroup, "focus") is "Teal"
   send "focusOut" to button "pick_Teal" of tGroup
   TestAssert "and not once it has gone on", __Ringed(tGroup, "focus") is "none"
   -- from where, which key, and where to
   repeat for each line tLine in "Teal,left,Sky" & return & "Teal,right,Green" & return & "Teal,down,Pink" & return & "Pink,up,Teal" & return & \
         "Gold,right,Orange" & return & "Orange,left,Gold" & return & "Default,left,Default" & return & "Default,up,Default" & return & "Own,right,Own" & return & "Own,down,Own"
      repeat for each item tAt in kChoices
         set the traversalOn of button ("pick_" & tAt) of tGroup to tAt is item 1 of tLine
      end repeat
      send "arrowKey" && quote & item 2 of tLine & quote to button ("pick_" & item 1 of tLine) of tGroup
      TestAssert item 2 of tLine && "from" && item 1 of tLine, __Stops(tGroup) is item 3 of tLine & comma
      TestAssert "nothing is chosen by" && item 2 of tLine && "from" && item 1 of tLine, oxtIDELookAccent() is "Teal"
   end repeat
   send "keyDown space" to button "pick_Blue" of tGroup
   TestAssert "Space", oxtIDELookAccent() is "Blue" and __Ringed(tGroup, "ring") is "Blue"
   send "returnKey" to button "pick_Red" of tGroup
   TestAssert "Return", oxtIDELookAccent() is "Red" and __Ringed(tGroup, "ring") is "Red"
   send "enterKey" to button "pick_Gold" of tGroup
   TestAssert "Enter", oxtIDELookAccent() is "Gold" and __Ringed(tGroup, "ring") is "Gold"
   TestAssert "the window hears none of these", the cHeard of card 1 of stack kWindow is empty
   send "keyDown" && quote & "x" & quote to button "pick_Gold" of tGroup
   TestAssert "another key is the window's", oxtIDELookAccent() is "Gold" and the cHeard of card 1 of stack kWindow is "key,"
   TestSendWaitingMessages
   TestAssert "Tab comes to the last choice", __Stops(tGroup) is "Gold,"
end TestTheKeyboard

-- The choices that the keyboard can come to by Tab
private function __Stops pGroup
   local tChoice, tStops
   repeat for each item tChoice in kChoices
      if the traversalOn of button ("pick_" & tChoice) of pGroup then put tChoice & comma after tStops
   end repeat
   return tStops
end __Stops

-- Two of them, and one made again in its place
on TestTheyFollowEachOther
   local tGroup, tCount
   set the defaultStack to kWindow
   create group "other"
   __Draw 720, false
   oxtIDEColorChooser the long id of group "other" of stack kWindow, "20,300,420,332", empty, true
   TestAssert "a small one beside it", the result is empty
   send "mouseUp 1" to button "pick_Green" of group "other" of stack kWindow
   TestSendWaitingMessages
   put __Group() into tGroup
   TestAssert "both mark the choice", __Ringed(tGroup, "ring") is "Green" and __Ringed(the long id of group "other" of stack kWindow, "ring") is "Green"
   oxtIDESetLookAccent "Rose"
   TestSendWaitingMessages
   TestAssert "and one made by a script", __Ringed(tGroup, "ring") is "Rose" and __Ringed(the long id of group "other" of stack kWindow, "ring") is "Rose"
   put the number of controls of tGroup into tCount
   __Draw 720, false
   TestAssert "made again, it is there once", the number of controls of tGroup is tCount and __Ringed(tGroup, "ring") is "Rose"
end TestTheyFollowEachOther

on TestNoPlaceForIt
   local tObject, tResult
   repeat for each line tObject in "group" && quote & "gone" & quote && "of stack" && quote & kWindow & quote & return & the long id of stack kWindow & return & empty
      oxtIDEColorChooser tObject, "0,0,720,66"
      put the result into tResult
      TestAssert "refused:" && word 1 of tObject, tResult is not empty
   end repeat
   TestAssert "the window is as it was", the number of controls of stack kWindow is 1 and the behavior of stack kWindow is empty
end TestNoPlaceForIt

-- The page "Appearance" of the Preferences, where the menu of the colours
-- of Home and Learn was
on TestThePreferences
   local tCard, tGroup, tGroups, tRect, tOver, tControl, i
   get the short name of stack kPreferences
   put the long id of card "Appearance" of stack kPreferences into tCard
   lock messages
   modeless stack kPreferences
   hide stack kPreferences
   go tCard
   unlock messages
   -- (the page makes it in its own window, from any other)
   set the defaultStack to kWindow
   send "oxtPrefsLookChooser" to tCard
   TestAssert "the page has the chooser", there is a group "lookChooser" of tCard
   TestAssert "and the window of the test has not", there is not a group "lookChooser" of stack kWindow
   TestAssert "the defaultStack is what it was", the defaultStack is the name of stack kWindow
   put the long id of group "lookChooser" of tCard into tGroup
   TestAssert "and not the menu that it was before", there is not a button "lookAccent" of tCard
   TestAssert "the name of the choice beside it", the text of field "lookAccentLabel" of tCard is "Color of the IDE: Purple"
   TestAssert "the page keeps its size", __IsIn(the rect of tGroup, the rect of tCard)
   put the rect of tGroup into tRect
   repeat with i = 1 to the number of controls of tCard
      put the long id of control i of tCard into tControl
      if tControl is tGroup or the long id of the owner of tControl is tGroup or not the visible of tControl then next repeat
      if word 1 of tControl is among the items of "button,field" and __Overlap(the rect of tControl, tRect) then put the short name of tControl & comma after tOver
   end repeat
   if tOver is not empty then TestDiagnostic tOver
   TestAssert "nothing else is there", tOver is empty
   send "mouseUp 1" to button "pick_Teal" of tGroup
   TestSendWaitingMessages
   TestAssert "a click chooses", oxtIDELookAccent() is "Teal" and __Ringed(tGroup, "ring") is "Teal"
   TestAssert "the name follows", the text of field "lookAccentLabel" of tCard is "Color of the IDE: Teal"
   put the number of groups of tCard into tGroups
   send "oxtPrefsLookChooser" to tCard
   TestAssert "shown again, it is there once", the number of groups of tCard is tGroups and __Ringed(tGroup, "ring") is "Teal" and the id of group "lookChooser" of tCard is the id of tGroup
   oxtIDEUnsubscribe "ideLookColorChanged", tGroup
   oxtIDEUnsubscribe "ideSystemAppearanceChanged", tGroup
   oxtIDEUnsubscribe "ideLookColorChanged", tCard
end TestThePreferences
