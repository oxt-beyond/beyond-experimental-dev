script "CoreLookColors"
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

-- OXT-Beyond Experimental: the colour of the IDE (oxtIDEColors). With none
-- chosen every window is in the colours it had before there was a choice;
-- with any other, a colour of the user's own among them, what is written
-- and marked in it can be read in the light appearance and the dark.

constant kChoices = "Default,Blue,Sky,Teal,Green,Gold,Orange,Red,Rose,Pink,Grey"
-- What the words stand on: a page and a panel of the windows in Learn's
-- look; the window colours of the desktops and the Tools palette's
constant kLightGrounds = "255,255,255;248,250,252;241,245,249"
constant kDarkGrounds = "30,41,59;16,22,36"
constant kLightWindows = "255,255,255;236,236,236;240,240,240;223,223,223;226,232,240"
constant kDarkWindows = "30,30,30;45,45,45;56,56,56;66,66,66;15,23,42"

constant kProbe = "TestLookColorsProbe"

local sChoice, sOwn, sTool

on TestSetup
   put oxtIDEGetPreference("cIDELookAccent") into sChoice
   put oxtIDEGetPreference("cIDELookOwnColor") into sOwn
   put oxtIDEGetPreference("cToolSelectorColor") into sTool
   oxtIDESetPreference "cIDELookAccent", empty
   oxtIDESetPreference "cIDELookOwnColor", empty
end TestSetup

on TestTeardown
   if there is a stack kProbe then
      oxtIDEUnsubscribe "ideLookColorChanged", the long id of stack kProbe
      delete stack kProbe
   end if
   oxtIDESetPreference "cToolSelectorColor", sTool
   oxtIDESetPreference "cIDELookOwnColor", sOwn
   if sChoice is empty then put "Default" into sChoice
   -- (the windows that are open are drawn as they were)
   oxtIDESetLookAccent sChoice
   TestSendWaitingMessages
end TestTeardown

-- How far two colours stand out from each other (WCAG 2), worked out here
-- and not by the library
private function __Contrast pOne, pOther
   local tOne, tOther
   put __Light(pOne) + 0.05 into tOne
   put __Light(pOther) + 0.05 into tOther
   return max(tOne, tOther) / min(tOne, tOther)
end __Contrast

private function __Light pColor
   local tSum, tPart, i
   put 0 into tSum
   repeat with i = 1 to 3
      put item i of pColor / 255 into tPart
      if tPart <= 0.03928 then
         put tPart / 12.92 into tPart
      else
         put ((tPart + 0.055) / 1.055) ^ 2.4 into tPart
      end if
      add tPart * item i of "0.2126,0.7152,0.0722" to tSum
   end repeat
   return tSum
end __Light

-- The least that pColor stands out from any of pGrounds, which are
-- separated by ";"
private function __Least pColor, pGrounds
   local tGround, tLeast
   put 21 into tLeast
   set the itemDelimiter to ";"
   repeat for each item tGround in pGrounds
      set the itemDelimiter to comma
      put min(tLeast, __Contrast(pColor, tGround)) into tLeast
      set the itemDelimiter to ";"
   end repeat
   return tLeast
end __Least

private function __IsColor pColor
   local tPart
   if the number of items of pColor is not 3 then return false
   repeat for each item tPart in pColor
      if tPart is not an integer or tPart < 0 or tPart > 255 then return false
   end repeat
   return true
end __IsColor

-- What is wrong with the shades of the choice made, a line each: nothing,
-- when all that is written or marked in them can be read
private function __Faults
   local tDark, tUse, tColor, tShades, tFaults, tGrounds, tWindows, tName, tWords, tPicture, tRows, tRamp, tStep, tPart, tFrom, tTo, tBetween, i, j
   repeat for each item tDark in "false,true"
      put empty into tShades
      repeat for each item tUse in "accent,accent2,accentHover,accent2Hover,accentPress,accent2Press,accentInk,accent2Ink,soft,softPress," & \
            "softInk,tint,solid,mark,markBack,selection,selectionText,row,badge,head,headTile,hover"
         put oxtIDELookColor(tUse, tDark) into tColor
         if not __IsColor(tColor) then put tUse && "in dark" && tDark && "is no colour:" && tColor & return after tFaults
         put tColor into tShades[tUse]
      end repeat
      if tDark then
         put kDarkGrounds into tGrounds
         put kDarkWindows into tWindows
         put "255,255,255" into tWords
         put "203,213,225" into tPicture
      else
         put kLightGrounds into tGrounds
         put kLightWindows into tWindows
         put "0,0,0" into tWords
         put "71,85,105" into tPicture
      end if
      -- (the Extension Manager's rows)
      if tDark then
         put "30,30,30;42,42,42" into tRows
      else
         put oxtIDEColor("dataView_rowColor") & ";" & oxtIDEColor("dataView_rowAlternateColor") into tRows
      end if
      put "dark" && tDark & ":" into tName
      -- white words on the colour, as a button and a badge have them
      repeat for each item tUse in "accent,accent2,accentHover,accent2Hover,accentPress,accent2Press,solid,badge"
         __Need tFaults, tName && "white words on" && tUse, tShades[tUse], "255,255,255", 4.5
      end repeat
      __Need tFaults, tName && "the words of a chosen row", tShades["selectionText"], tShades["selection"], 4.5
      -- words in the colour, on a page, a panel and a tint of it
      repeat for each item tUse in "accentInk,accent2Ink"
         __Need tFaults, tName && "words in" && tUse, tShades[tUse], tGrounds, 4.5
      end repeat
      __Need tFaults, tName && "words in the colour on its tint", tShades["accentInk"], tShades["tint"], 4.5
      __Need tFaults, tName && "what is on, on its tints", tShades["softInk"], tShades["soft"] & ";" & tShades["softPress"], 4.5
      __Need tFaults, tName && "the mark on a window", tShades["mark"], tWindows, 4.5
      -- the window's own words on a tint of the colour
      __Need tFaults, tName && "plain words on the tint", tWords, tShades["tint"], 7
      __Need tFaults, tName && "plain words on a chosen row", tWords, tShades["row"], 4.5
      __Need tFaults, tName && "a row's picture, on it and on a chosen one", tShades["softInk"], tRows & ";" & tShades["row"], 3
      __Need tFaults, tName && "a black picture on markBack", tShades["markBack"], "0,0,0", 4.5
      -- the toolbar's pictures and the Tools palette's, whose top is dark
      __Need tFaults, tName && "the picture of a pressed button", tPicture, tShades["softPress"], 3
      __Need tFaults, tName && "the words of a pressed button", tWords, tShades["softPress"], 7
      __Need tFaults, tName && "a tool under the pointer", tWords, tShades["hover"], 7
      __Need tFaults, tName && "the top of the tools", "203,213,225", tShades["head"] & ";" & tShades["headTile"], 4.5
   end repeat
   -- the gradients, at every colour of them and half way between two: white
   -- words stand on all of a sidebar, and on the first three quarters of a
   -- banner
   repeat for each item tUse in "side,banner,tile"
      put oxtIDELookRamp(tUse) into tRamp
      set the itemDelimiter to "|"
      put the number of items of tRamp into tStep
      repeat with i = 1 to tStep
         put item i of tRamp into tFrom
         put item min(i + 1, tStep) of tRamp into tTo
         set the itemDelimiter to comma
         if not __IsColor(tFrom) then put "the ramp" && tUse && "has" && tFrom & return after tFaults
         put empty into tBetween
         repeat with j = 1 to 3
            put round((item j of tFrom + item j of tTo) / 2) into item j of tBetween
         end repeat
         put item itemOffset(tUse, "side,banner,tile") of "7,4.5,2.8" into tPart
         if tUse is "banner" and i > 2 then
            put 2.8 into tPart
            if i is 3 then __Need tFaults, "white words on the banner's third colour", tFrom, "255,255,255", 4.5
         end if
         __Need tFaults, "white words on" && tUse && i, tFrom, "255,255,255", tPart
         __Need tFaults, "white words on" && tUse && i & ", half way on", tBetween, "255,255,255", tPart
         set the itemDelimiter to "|"
      end repeat
      set the itemDelimiter to comma
   end repeat
   return tFaults
end __Faults

private command __Need @xFaults, pWhat, pColor, pGrounds, pLeast
   local tHave
   put __Least(pColor, pGrounds) into tHave
   if tHave < pLeast then
      put pWhat & ":" && pColor && "on" && pGrounds && "is" && round(tHave, 2) & ", not" && pLeast & return after xFaults
   end if
end __Need

on TestEveryChoiceCanBeRead
   local tChoice, tFaults
   TestAssert "the choices", oxtIDELookAccents() is kChoices
   repeat for each item tChoice in kChoices
      if tChoice is "Default" then next repeat
      oxtIDESetLookAccent tChoice
      TestAssert tChoice && "is taken", the result is empty and oxtIDELookAccent() is tChoice
      put __Faults() into tFaults
      if tFaults is not empty then TestDiagnostic tFaults
      TestAssert tChoice && "can be read in light and dark", tFaults is empty
   end repeat
end TestEveryChoiceCanBeRead

-- Any colour can be the user's own. Those at the ends of what there is, and
-- a few hundred more: the same ones in every run
on TestAnyColorOfOnesOwnCanBeRead
   local tColors, tColor, tFaults, tBad, tRed, tGreen, tBlue, tCount
   repeat for each item tRed in "0,128,255"
      repeat for each item tGreen in "0,128,255"
         repeat for each item tBlue in "0,128,255"
            put tRed, tGreen, tBlue & return after tColors
         end repeat
      end repeat
   end repeat
   set the randomSeed to 20270101
   repeat 173 times
      put random(256) - 1, random(256) - 1, random(256) - 1 & return after tColors
   end repeat
   put 0 into tCount
   -- (straight into the preference: the open windows need not be drawn in
   -- each of them)
   repeat for each line tColor in tColors
      oxtIDESetPreference "cIDELookAccent", tColor
      if oxtIDELookAccent() is not "Own" then
         put tColor && "was not taken" & return after tBad
         next repeat
      end if
      add 1 to tCount
      put __Faults() into tFaults
      if tFaults is not empty then put tColor & return & tFaults after tBad
   end repeat
   if tBad is not empty then TestDiagnostic line 1 to 20 of tBad
   TestAssert "two hundred colours of one's own can be read in light and dark", tBad is empty and tCount is 200
end TestAnyColorOfOnesOwnCanBeRead

-- A colour's place on the wheel, 0 to 360, or -1 for a grey
private function __Hue pColor
   local tMost, tLeast, tSpan, tHue
   put max(item 1 of pColor, item 2 of pColor, item 3 of pColor) into tMost
   put min(item 1 of pColor, item 2 of pColor, item 3 of pColor) into tLeast
   put tMost - tLeast into tSpan
   if tSpan < 12 then return -1
   if tMost is item 1 of pColor then
      put (item 2 of pColor - item 3 of pColor) / tSpan into tHue
   else if tMost is item 2 of pColor then
      put (item 3 of pColor - item 1 of pColor) / tSpan + 2 into tHue
   else
      put (item 1 of pColor - item 2 of pColor) / tSpan + 4 into tHue
   end if
   return (tHue * 60 + 360) mod 360
end __Hue

-- Darker or lighter, a colour of one's own is still that colour: a yellow
-- does not become an orange. And one that can be read as it is stays as it is
on TestAColorOfOnesOwnKeepsItsHue
   local tColor, tGot, tOff
   repeat for each line tColor in "255,221,0" & return & "0,255,0" & return & "255,182,193" & return & "20,20,90" & return & "90,0,0" & return & \
         "173,216,230" & return & "230,230,250"
      oxtIDESetLookAccent tColor
      put oxtIDELookColor("accent", false) into tGot
      put abs(__Hue(tColor) - __Hue(tGot)) into tOff
      put min(tOff, 360 - tOff) into tOff
      TestDiagnostic tColor && "is drawn as" && tGot & "," && round(tOff, 1) && "degrees off"
      TestAssert "the hue is kept of" && tColor, tOff < 8
   end repeat
   repeat for each line tColor in "0,90,160" & return & "150,30,90" & return & "60,60,60"
      oxtIDESetLookAccent tColor
      if tColor is not "60,60,60" then
         TestAssert "taken as it is:" && tColor, oxtIDELookColor("accent", false) is tColor
      else
         TestAssert "a grey stays a grey", __Hue(oxtIDELookColor("accent", false)) is -1 and __Hue(oxtIDELookColor("accent2", false)) is -1
      end if
      TestAssert "what the chooser opens with:" && tColor, oxtIDELookOwnColor() is tColor
   end repeat
end TestAColorOfOnesOwnKeepsItsHue

-- With no choice made, the colours are the ones of before: in the look of
-- Home and Learn, in the toolbar and the Tools palette, and in the lists
on TestTheDefaultIsAsItWas
   local tUse, tLine, tDark, tTree
   TestAssert "the default is Default", oxtIDELookAccent() is "Default"
   TestAssert "the look keeps its two purples", oxtIDELookAccentColor("indigo") is empty and oxtIDELookAccentColor("violet") is empty
   repeat for each line tLine in "accent;79,70,229;79,70,229" & return & "accent2;124,58,237;124,58,237" & return & \
         "accentHover;107,100,233;107,100,233" & return & "accent2Hover;145,90,240;145,90,240" & return & \
         "accentInk;79,70,229;149,144,239" & return & "accent2Ink;124,58,237;176,137,244" & return & \
         "soft;237,233,254;46,16,101" & return & "softPress;221,214,254;59,25,128" & return & \
         "softInk;124,58,237;167,139,250" & return & "solid;124,58,237;124,58,237"
      set the itemDelimiter to ";"
      TestAssert "light:" && item 1 of tLine, oxtIDELookColor(item 1 of tLine, false) is item 2 of tLine
      TestAssert "dark:" && item 1 of tLine, oxtIDELookColor(item 1 of tLine, true) is item 3 of tLine
      set the itemDelimiter to comma
   end repeat
   -- (a place with a colour of its own keeps that)
   repeat for each item tUse in "accent,soft,tint,mark,markBack,selection,selectionText,row,badge,accentPress"
      TestAssert "a place's own colour for" && tUse, oxtIDELookColor(tUse, false, "1,2,3") is "1,2,3" and oxtIDELookColor(tUse, true, "1,2,3") is "1,2,3"
   end repeat
   TestAssert "the sidebar's ramp", oxtIDELookRamp("side") is "15,23,42|20,24,54|36,27,82"
   TestAssert "the banner's ramp", oxtIDELookRamp("banner") is "67,56,202|124,58,237|219,39,119|249,115,22"
   TestAssert "each tile has its own", oxtIDELookRamp("tile") is empty
   TestAssert "the Project Browser's hilite", oxtIDEColor("dataView_hiliteColor") is "48,160,209"
   TestAssert "its alternate", oxtIDEColor("dataView_alternateHiliteColor") is "34,154,206"
   TestAssert "a script's badge", oxtIDEColor("dataView_scriptBadgeBackgroundColor") is "36,83,128"
   TestAssert "a script", oxtIDEColor("dataView_scriptBackgroundColor") is "34,154,206"
   TestAssert "the edition's colour", oxtIDEColor("edition_color") is oxtEnvironmentEditionProperty("color")
   create invisible stack kProbe
   set the defaultStack to kProbe
   create graphic "Tree"
   put the long id of it into tTree
   oxtIDEColorTreeView tTree, empty, false
   TestAssert "a tree's chosen row", the hiliteColor of tTree is "10,95,244"
   oxtIDEColorTreeView tTree, empty, true
   TestAssert "a tree's chosen row in the dark", the hiliteColor of tTree is "48,160,209"
end TestTheDefaultIsAsItWas

-- What the choice is called: in the menu and in Preferences, in a script,
-- and in the preference, which keeps nothing for the default. Any other
-- name is refused, and the choice stays
on TestTheNamesOfAChoice
   local tLine, tGiven, tName, tLabels, tResult
   set the itemDelimiter to "|"
   repeat for each line tLine in "Teal|Teal|Teal" & return & " teal |Teal|Teal" & return & "GREY|Grey|Grey" & return & "Gray|Grey|Grey" & return & \
         "Purple|Default|" & return & "Default|Default|" & return & "|Default|" & return & "12,34,56|Own|12,34,56" & return & \
         "#0F766e|Own|15,118,110" & return & " 7, 08,9|Own|7,8,9"
      oxtIDESetLookAccent "Red"
      put item 1 of tLine into tGiven
      oxtIDESetLookAccent tGiven
      put the result into tResult
      -- (a test's description has no # in it)
      put "the name" && quote & replaceText(tGiven, "#", "hex") & quote into tGiven
      TestAssert tGiven & ": no complaint", tResult is empty
      TestAssert tGiven & ": the choice", oxtIDELookAccent() is item 2 of tLine
      TestAssert tGiven & ": the preference", oxtIDEGetPreference("cIDELookAccent") is item 3 of tLine
   end repeat
   repeat for each line tGiven in "Beige" & return & "Own2" & return & "1,2" & return & "1,2,256" & return & "1,2,3,4" & return & "-1,2,3" & return & \
         "#12345" & return & "#12345G" & return & "1.5,2,3" & return & "red,green,blue" & return & "Teal,Blue"
      oxtIDESetLookAccent "Red"
      oxtIDESetLookAccent tGiven
      put the result into tResult
      put replaceText(tGiven, "#", "hex") into tGiven
      TestAssert "refused:" && tGiven, tResult is not empty
      TestAssert "the choice stays after" && tGiven, oxtIDELookAccent() is "Red"
   end repeat
   -- each has a name of its own to show
   set the itemDelimiter to comma
   repeat for each item tName in kChoices & ",Own"
      put oxtIDELookAccentLabel(tName) & return after tLabels
   end repeat
   TestAssert "the names shown", tLabels is "Purple,Blue,Sky,Teal,Green,Gold,Orange,Red,Rose,Pink,Gray,Your own," or \
         tLabels is replaceText("Purple,Blue,Sky,Teal,Green,Gold,Orange,Red,Rose,Pink,Gray,Your own,", comma, return)
   TestAssert "the name shown of the choice made", oxtIDELookAccentLabel() is "Red"
end TestTheNamesOfAChoice

-- A colour of one's own is kept when another choice is made, to come back to
on TestTheLastColorOfOnesOwn
   local tResult
   oxtIDESetLookAccent "Own"
   put the result into tResult
   TestAssert "there is none yet", tResult is not empty and oxtIDELookAccent() is "Default"
   TestAssert "nor a swatch of it", oxtIDELookSwatch("Own") is empty and oxtIDELookOwnColor() is empty
   oxtIDESetLookAccent "0,90,160"
   oxtIDESetLookAccent "Blue"
   TestAssert "another choice", oxtIDELookAccent() is "Blue" and oxtIDELookColor("accent", false) is "37,99,235"
   TestAssert "the colour is kept", oxtIDELookOwnColor() is "0,90,160" and line 1 of oxtIDELookSwatch("Own") is "0,90,160"
   oxtIDESetLookAccent "Own"
   TestAssert "and comes back", oxtIDELookAccent() is "Own" and oxtIDELookColor("accent", false) is "0,90,160"
end TestTheLastColorOfOnesOwn

-- The preference can be changed by another than this library (the plugins,
-- a profile of another version): what it says is what is drawn
on TestThePreferenceIsReadAgain
   oxtIDESetPreference "cIDELookAccent", "Green"
   TestAssert "another choice", oxtIDELookAccent() is "Green" and oxtIDELookColor("accent", false) is "21,128,61"
   oxtIDESetPreference "cIDELookAccent", "1,2,3"
   TestAssert "a colour", oxtIDELookAccent() is "Own"
   oxtIDESetPreference "cIDELookAccent", "Beige"
   TestAssert "a name there is no choice for is the default", oxtIDELookAccent() is "Default" and oxtIDELookColor("accent", false) is "79,70,229"
end TestThePreferenceIsReadAgain

-- The windows hear of a choice once, when the script that made it has
-- ended, and not at all when nothing changed
on TestTheWindowsAreToldOnce
   TestAssert "the message is in the list of those that there are", "ideLookColorChanged" is among the items of oxtIDEMessages()
   create invisible stack kProbe
   set the script of stack kProbe to "on probeListen" & return & "oxtIDESubscribe" && quote & "ideLookColorChanged" & quote & return & "end probeListen" & return & \
         "on ideLookColorChanged pName" & return & "set the cHeard of me to the cHeard of me & pName & comma" & return & "end ideLookColorChanged"
   send "probeListen" to stack kProbe
   oxtIDESetLookAccent "Teal"
   TestAssert "not while the script runs", the cHeard of stack kProbe is empty
   TestSendWaitingMessages
   TestAssert "once, with the choice's name", the cHeard of stack kProbe is "Teal,"
   oxtIDESetLookAccent "Teal"
   TestSendWaitingMessages
   TestAssert "the same again is no news", the cHeard of stack kProbe is "Teal,"
   oxtIDESetLookAccent "1,2,3"
   TestSendWaitingMessages
   TestAssert "a colour of one's own", the cHeard of stack kProbe is "Teal,Own,"
   oxtIDESetLookAccent "Default"
   TestSendWaitingMessages
   TestAssert "the default", the cHeard of stack kProbe is "Teal,Own,Default,"
end TestTheWindowsAreToldOnce

-- The menu that is open and the item chosen in it. By default the system's
-- colour, which is no colour of the menu's own
on TestTheColorOfTheMenus
   local tMenu, tObject
   create invisible stack kProbe
   set the defaultStack to kProbe
   create group "Bar"
   create button "Pop"
   repeat for each item tMenu in "group,button"
      if tMenu is "group" then
         put the long id of group "Bar" into tObject
      else
         put the long id of button "Pop" into tObject
      end if
      oxtIDESetPreference "cIDELookAccent", empty
      oxtIDELookMenu tObject
      TestAssert "none by default, of a" && tMenu, the hiliteColor of tObject is empty
      oxtIDESetPreference "cIDELookAccent", "Teal"
      oxtIDELookMenu tObject
      TestAssert "the choice's, of a" && tMenu, the hiliteColor of tObject is "15,118,110"
      TestAssert "which the engine is told to use, of a" && tMenu, the menuUsesHiliteColor of tObject
      oxtIDESetPreference "cIDELookAccent", empty
      oxtIDELookMenu tObject
      TestAssert "and none again, of a" && tMenu, the hiliteColor of tObject is empty and not the menuUsesHiliteColor of tObject
   end repeat
   oxtIDESetPreference "cIDELookAccent", "Teal"
   oxtIDELookMenu "button" && quote & "Gone" & quote && "of stack" && quote & kProbe & quote
   oxtIDELookMenu empty
   TestAssert "a menu that is not there is no error", true
end TestTheColorOfTheMenus

-- The colour of the tool in use has a preference of its own, older than
-- this one: what the user chose there is not changed
on TestTheColorOfTheTools
   local tColor, tDark
   repeat for each item tDark in "false,true"
      oxtIDESetPreference "cIDELookAccent", empty
      repeat for each line tColor in "255,140,0" & return & "1,2,3"
         oxtIDESetPreference "cToolSelectorColor", tColor
         TestAssert "the preference's by default:" && tColor && "dark" && tDark, oxtIDEToolSelectorColor("mark", tDark) is tColor
      end repeat
      oxtIDESetPreference "cIDELookAccent", "Teal"
      TestAssert "the user's own stays, dark" && tDark, oxtIDEToolSelectorColor("mark", tDark) is "1,2,3" and oxtIDEToolSelectorColor("markBack", tDark) is "1,2,3"
      oxtIDESetPreference "cToolSelectorColor", "255,140,0"
      TestAssert "the orange it comes with gives way, dark" && tDark, \
            oxtIDEToolSelectorColor("mark", tDark) is oxtIDELookColor("mark", tDark) and oxtIDELookColor("mark", tDark) is not "255,140,0"
   end repeat
end TestTheColorOfTheTools

-- What a window can ask for with a colour of its own
on TestAColorThatCanBeRead
   local tGot
   TestAssert "black on white", oxtIDEColorContrast("0,0,0", "255,255,255") is 21
   TestAssert "one colour", oxtIDEColorContrast("12,34,56", "12,34,56") is 1
   TestAssert "no colour", oxtIDEColorContrast("red", "0,0,0") is 0 and oxtIDEColorContrast("0,0,0", empty) is 0
   TestAssert "the same as worked out here", abs(oxtIDEColorContrast("200,32,32", "241,245,249") - __Contrast("200,32,32", "241,245,249")) < 0.01
   TestAssert "one that can be read stays", oxtIDEColorReadable("0,90,160", "255,255,255") is "0,90,160"
   put oxtIDEColorReadable("255,221,0", "255,255,255" & return & "241,245,249") into tGot
   TestAssert "darker on light grounds", __Least(tGot, "255,255,255;241,245,249") >= 4.5 and __Light(tGot) < __Light("255,221,0")
   put oxtIDEColorReadable("20,20,90", "30,41,59" & return & "16,22,36", 7) into tGot
   TestAssert "lighter on dark ones, as far as is asked", __Least(tGot, "30,41,59;16,22,36") >= 7 and __Light(tGot) > __Light("20,20,90")
   TestAssert "no colour comes back as it is", oxtIDEColorReadable("red", "0,0,0") is "red"
end TestAColorThatCanBeRead
