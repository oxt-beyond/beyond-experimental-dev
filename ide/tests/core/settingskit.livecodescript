script "CoreSettingsKit"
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

-- OXT-Beyond: revSettingsKit, what a window of settings is made of: its
-- sections, its rows, and what happens when one of them is changed.

constant kKit = "revSettingsKit"
constant kStack = "TestSettingsKit"
-- A sign that is not in these files' alphabet: three points
constant kPoints = 8230

local sLoaded, sTools

on TestSetup
   local tPath, tStack
   put the mainStacks into sLoaded
   put the long id of stack (item 1 to -3 of the filename of this me & "/_toolwindows.livecodescript") into sTools
   insert the script of sTools into back
   put revEnvironmentToolsetPath() & "/palettes/" into tPath
   repeat for each item tStack in "learn/revlearnkit,toolkit/revtoolkit,toolkit/revsettingskit"
      get the number of cards of stack (tPath & tStack & ".livecodescript")
   end repeat
   create invisible stack kStack
   set the script of stack kStack to quotedScript(__Script())
   set the behavior of stack kStack to the long id of stack kKit
   __Begin
   __Say "skTake", __Window(), "kinds"
   __Say "tkOpen", "100,100,960,740", 860, 640, 720, 480
   __Say "skRefresh"
   set the uTold of stack kStack to empty
   set the script of stack "TestSettingsKitAnswers" to quotedScript(__Answers())
   insert script of stack "TestSettingsKitAnswers" into front
end TestSetup

on TestTeardown
   local tStack
   remove script of stack "TestSettingsKitAnswers" from front
   if sTools is not empty then
      remove the script of sTools from back
   end if
   repeat for each item tStack in kStack & ",TestSettingsKitAnswers,revSettingsKit,revToolKit,revLearnKit,TestToolWindows"
      if tStack is among the lines of the mainStacks and tStack is not among the lines of sLoaded then
         lock messages
         delete stack tStack
         unlock messages
      end if
   end repeat
end TestTeardown

-- What the settings are, and what they were to begin with
private command __Begin
   local tValues, tNumber
   put true into tValues["sw"]
   put "b" into tValues["me"]
   put 12 into tValues["nu"]
   put "640,480" into tValues["si"]
   put "some words" into tValues["te"]
   put "http://example.com/a" into tValues["wi"]
   put "/home/some one/a folder" into tValues["pa"]
   put "10,20,30" into tValues["co"]
   put "It says something" into tValues["wo"]
   put "Version 7" into tValues["wb"]
   put false into tValues["base"]
   put 5 into tValues["needs"]
   put "x" into tValues["needsnot"]
   put false into tValues["restart"]
   put "old" into tValues["free"]
   put 3 into tValues["bare"]
   put "1,2" into tValues["range"]
   repeat with tNumber = 1 to 45
      put false into tValues["many" & tNumber]
   end repeat
   set the customKeys["uValue"] of stack kStack to empty
   set the customProperties["uValue"] of stack kStack to tValues
   set the customProperties["uFirst"] of stack kStack to tValues
   create invisible stack "TestSettingsKitAnswers"
end __Begin

-- The window, which writes down what it is told. A value that is the same
-- as its uRefused is not taken.
private function __Script
   return "function skGet pKey" & return & \
         "return the uValue[pKey] of me" & return & \
         "end skGet" & return & \
         "function skDefault pKey" & return & \
         "return the uFirst[pKey] of me" & return & \
         "end skDefault" & return & \
         "function skSet pKey, pValue" & return & \
         "set the uTold of me to the uTold of me & pKey & '=' & pValue & return" & return & \
         "if the uRefused of me is not empty and pValue is the uRefused of me then" & return & \
         "return 'Not that one.'" & return & \
         "end if" & return & \
         "set the uValue[pKey] of me to pValue" & return & \
         "end skSet" & return & \
         "command skDo pKey" & return & \
         "set the uTold of me to the uTold of me & 'do' && pKey & return" & return & \
         "end skDo" & return & \
         "on skShown pSection" & return & \
         "set the uTold of me to the uTold of me & 'shown' && pSection & return" & return & \
         "end skShown" & return & \
         "on skEscape" & return & \
         "set the uTold of me to the uTold of me & 'escape' & return" & return & \
         "end skEscape" & return & \
         "on skAction pName, pValue, pNumber" & return & \
         "set the uTold of me to the uTold of me & 'action' && pName & return" & return & \
         "end skAction" & return & \
         "function skHeight pKey, pWidth" & return & \
         "return 70" & return & \
         "end skHeight" & return & \
         "command skDraw pKey, pGroup, pRect" & return & \
         "if there is no button 'own_press' of me then" & return & \
         "tkButton 'own_press', 'Press', empty, 'ghost', the short name of pGroup" & return & \
         "end if" & return & \
         "tkPlace 'own_press', item 1 of pRect, item 2 of pRect, 120, 30" & return & \
         "set the uDrawn of me to pKey & return & pRect" & return & \
         "end skDraw" & return & \
         "command skRefreshOwn pKey, pGroup" & return & \
         "set the uRefreshed of me to pKey" & return & \
         "end skRefreshOwn"
end __Script

-- Answers the questions, and keeps what was asked
private function __Answers
   return "function oxtIDEKitDialog pSpec, @rChoice" & return & \
         "set the customProperties['uAsked'] of stack 'TestSettingsKitAnswers' to pSpec" & return & \
         "put the uAnswer of stack 'TestSettingsKitAnswers' into rChoice" & return & \
         "return true" & return & \
         "end oxtIDEKitDialog"
end __Answers

private command __Row @xWindow, pCard, pKey, pKind, pLabel, pHelp, pMore
   local tPart
   if xWindow["card"][pCard]["rows"] is not empty then
      put return after xWindow["card"][pCard]["rows"]
   end if
   put pKey after xWindow["card"][pCard]["rows"]
   put pKind into xWindow["row"][pKey]["kind"]
   put pLabel into xWindow["row"][pKey]["label"]
   put pHelp into xWindow["row"][pKey]["help"]
   set the itemDelimiter to ";"
   repeat for each item tPart in pMore
      put char (offset("=", tPart) + 1) to -1 of tPart into xWindow["row"][pKey][char 1 to (offset("=", tPart) - 1) of tPart]
   end repeat
end __Row

private function __Window
   local tWindow, tNumber
   put "Settings" into tWindow["title"]
   put "Of a test" into tWindow["text"]
   put "settings" into tWindow["icon"]
   put "Search" into tWindow["hint"]
   put "kinds" & return & "rules" & return & "many" into tWindow["sections"]
   put "foot" into tWindow["foot"]
   put "button" into tWindow["row"]["foot"]["kind"]
   put "Reset All" & numToCodepoint(kPoints) into tWindow["row"]["foot"]["button"]
   put "undo-2" into tWindow["row"]["foot"]["icon"]
   put "Of all of them" into tWindow["row"]["foot"]["help"]
   put "Every Kind" into tWindow["section"]["kinds"]["label"]
   put "One of each" into tWindow["section"]["kinds"]["text"]
   put "folder" into tWindow["section"]["kinds"]["icon"]
   put "first" & return & "second" into tWindow["section"]["kinds"]["cards"]
   put "The Rules" into tWindow["section"]["rules"]["label"]
   put "What needs what" into tWindow["section"]["rules"]["text"]
   put "code" into tWindow["section"]["rules"]["icon"]
   put "third" into tWindow["section"]["rules"]["cards"]
   put "A Long One" into tWindow["section"]["many"]["label"]
   put "It scrolls" into tWindow["section"]["many"]["text"]
   put "file" into tWindow["section"]["many"]["icon"]
   put "fourth" & return & "fifth" into tWindow["section"]["many"]["cards"]
   put "Plain Ones" into tWindow["card"]["first"]["title"]
   put "These are all in one card, and this line says so." into tWindow["card"]["first"]["text"]
   __Row tWindow, "first", "sw", "switch", "A switch", "On or off, and nothing else."
   __Row tWindow, "first", "me", "menu", "A menu", "One of three.", "items=a|The First One" & return & "b|Second & Best" & return & "c|Third"
   __Row tWindow, "first", "nu", "number", "A number", "Up to twenty.", "min=1;max=20;unit=minutes"
   __Row tWindow, "first", "si", "size", "A size", "As wide and as high as this.", "min=100;max=900"
   __Row tWindow, "first", "te", "text", "A name", empty, "hint=Nobody;also=zebra"
   __Row tWindow, "first", "co", "color", "A color", "Of something.", "items=10,20,30|Dark" & return & "200,0,0|Red"
   __Row tWindow, "first", "bu", "button", "A button", "It does something.", "button=Do It;icon=check"
   __Row tWindow, "first", "wb", "words", "The version", empty, "beside=true"
   __Row tWindow, "second", "wi", "text", "An address", "A long one has the whole width.", "wide=true;hint=https://"
   __Row tWindow, "second", "pa", "path", "A folder", "Where things are.", "ask=folder"
   __Row tWindow, "second", "wo", "words", "What is known", "Nobody can change it."
   __Row tWindow, "second", "ow", "own", "Its own", "The window draws it."
   __Row tWindow, "third", "base", "switch", "The others need this", "While it is on."
   __Row tWindow, "third", "needs", "number", "Needs it on", "Only then.", "min=0;max=9;needs=base"
   __Row tWindow, "third", "needsnot", "text", "Needs it off", "Only then.", "needs=not base;none=nothing at all"
   __Row tWindow, "third", "restart", "switch", "Takes a restart", empty, "restart=true"
   __Row tWindow, "third", "free", "text", "Has no first value", empty, "free=true"
   __Row tWindow, "third", "bare", "number", "A number with no explanation", empty, "min=0;max=9"
   __Row tWindow, "third", "range", "size", "From and to", empty, "min=0;max=9;sign=to"
   put "The Long One" into tWindow["card"]["fourth"]["title"]
   repeat with tNumber = 1 to 45
      __Row tWindow, item (1 + tNumber div 30) of "fourth,fifth", "many" & tNumber, "switch", "Lots, number" && tNumber, "There are forty-five of these."
   end repeat
   return tWindow
end __Window

-- A window with more sections than it is high: each has a switch, and one
-- that needs it
private function __Many pCount
   local tWindow, tNumber, tSection
   put "Settings" into tWindow["title"]
   put "Of a test" into tWindow["text"]
   put "settings" into tWindow["icon"]
   put "Search" into tWindow["hint"]
   put true into tWindow["many"]
   put "foot" into tWindow["foot"]
   put "button" into tWindow["row"]["foot"]["kind"]
   put "The Foot" into tWindow["row"]["foot"]["button"]
   repeat with tNumber = 1 to pCount
      put "s" & tNumber into tSection
      if tNumber > 1 then
         put return after tWindow["sections"]
      end if
      put tSection after tWindow["sections"]
      put "Section" && tNumber into tWindow["section"][tSection]["label"]
      put "The one with the number" && tNumber into tWindow["section"][tSection]["text"]
      put "folder" into tWindow["section"][tSection]["icon"]
      put "c" & tNumber into tWindow["section"][tSection]["cards"]
      __Row tWindow, "c" & tNumber, "a" & tNumber, "switch", "The first of" && tNumber, "On or off."
      __Row tWindow, "c" & tNumber, "b" & tNumber, "switch", "The second of" && tNumber, empty, "needs=a" & tNumber
   end repeat
   put "A section whose name is longer than the sidebar is wide" into tWindow["section"]["s2"]["label"]
   put "zebra" into tWindow["row"]["a7"]["also"]
   put "zebra" into tWindow["row"]["b33"]["also"]
   return tWindow
end __Many

-- The sections that the sidebar shows, and whether one is seen: it scrolls
private function __Sections
   local tNumber, tAll
   repeat with tNumber = 1 to 40
      if __Shown("nav_s" & tNumber) then
         put "s" & tNumber & comma after tAll
      end if
   end repeat
   return char 1 to -2 of tAll
end __Sections

private function __InSight pSection
   local tNav, tObj
   put the long id of group "sk_nav" of stack kStack into tNav
   put the long id of button ("nav_" & pSection) of stack kStack into tObj
   return the top of tObj >= the top of tNav and the bottom of tObj <= the bottom of tNav
end __InSight

private command __Say pName, p1, p2, p3, p4, p5, p6
   set the defaultStack to kStack
   dispatch pName to stack kStack with p1, p2, p3, p4, p5, p6
end __Say

private function __Kit pName, p1, p2, p3
   set the defaultStack to kStack
   dispatch function pName to stack kStack with p1, p2, p3
   return the result
end __Kit

private function __Told
   local tTold
   put line 1 to -1 of the uTold of stack kStack into tTold
   set the uTold of stack kStack to empty
   return tTold
end __Told

private function __Value pKey
   return the uValue[pKey] of stack kStack
end __Value

private function __Field pName
   return the text of field pName of stack kStack
end __Field

private function __Rows
   local tRows
   put __Kit("skRows") into tRows
   replace return with comma in tRows
   return tRows
end __Rows

-- As a click does it
private command __Click pName
   local tObj
   set the defaultStack to kStack
   put the long id of button pName of stack kStack into tObj
   if the style of tObj is "checkbox" then
      set the hilite of tObj to not the hilite of tObj
   end if
   send "mouseUp" to tObj
end __Click

private command __Pick pName, pNumber
   set the defaultStack to kStack
   send "menuPick" && pNumber to button pName of stack kStack
end __Pick

-- As when it is typed: the field is not left yet
private command __Type pName, pText
   set the defaultStack to kStack
   set the text of field pName of stack kStack to pText
   dispatch "textChanged" to field pName of stack kStack
end __Type

private command __Return pName
   set the defaultStack to kStack
   dispatch "returnInField" to field pName of stack kStack
end __Return

private function __Shown pName
   return __Kit("tkVisible", pName) is true
end __Shown

private command __AssertSame pWhat, pIs, pShould
   local tSame
   put ("x" & pIs) is ("x" & pShould) into tSame
   if not tSame then
      repeat for each line pIs in pIs
         TestDiagnostic "is:" && pIs
      end repeat
      repeat for each line pShould in pShould
         TestDiagnostic "should be:" && pShould
      end repeat
   end if
   TestAssert pWhat, tSame
end __AssertSame

on TestWhatTheWindowBeginsWith
   local tSection
   __AssertSame "its name", __Field("sk_name"), "Settings"
   __AssertSame "what it is of", __Field("sk_line"), "Of a test"
   repeat for each item tSection in "kinds,rules,many"
      TestAssert "a place in the sidebar for" && tSection, there is a button ("nav_" & tSection) of stack kStack
   end repeat
   __AssertSame "with the section's name", the label of button "nav_rules" of stack kStack, "The Rules"
   __AssertSame "a button at the foot", the label of button "foot" of stack kStack, "Reset All" & numToCodepoint(kPoints)
   __AssertSame "which says what it is for", the toolTip of button "foot" of stack kStack, "Of all of them"
   __AssertSame "the section it opens with", __Kit("skSection"), "kinds"
   __AssertSame "its name over the page", __Field("sk_title"), "Every Kind"
   __AssertSame "and what it is about", __Field("sk_about"), "One of each"
   __AssertSame "its rows, in their order", __Rows(), "sw,me,nu,si,te,co,bu,wb,wi,pa,wo,ow"
   TestAssert "nothing is searched for", __Kit("skWords") is empty
   TestAssert "nothing is to be put back", not __Shown("sk_back") and __Kit("skChanged") is empty
   TestAssert "nor is a restart needed", not __Shown("sk_restart")
   __AssertSame "a card has its name", __Field("sk_card1"), "Plain Ones"
   __AssertSame "and its words", __Field("sk_cardtext1"), "These are all in one card, and this line says so."
   TestAssert "one without them has none", not the visible of field "sk_card2" of stack kStack and not the visible of field "sk_cardtext2" of stack kStack
   TestAssert "a card for each", the visible of graphic "sk_panel1" of stack kStack and the visible of graphic "sk_panel2" of stack kStack
   TestAssert "and no more", not the visible of graphic "sk_panel3" of stack kStack
   -- (a section can have more of them than there are sections, and what is
   -- found has one for each section)
   TestAssert "as many as a page can have", there is a graphic "sk_panel3" of stack kStack and there is no graphic "sk_panel4" of stack kStack
end TestWhatTheWindowBeginsWith

on TestEveryKindShowsItsValue
   TestAssert "a switch", the hilite of button "sw" of stack kStack
   __AssertSame "a screen reader has its name", the label of button "sw" of stack kStack, "A switch"
   __AssertSame "a menu", the label of button "me" of stack kStack, "Second & Best"
   __AssertSame "a number", __Field("nu"), "12"
   __AssertSame "and what it counts", __Field("nu_u"), "minutes"
   __AssertSame "a size", __Field("si") & comma & __Field("si_2"), "640,480"
   __AssertSame "with a times sign", __Field("si_x"), numToCodepoint(215)
   __AssertSame "words", __Field("te"), "some words"
   __AssertSame "long ones", __Field("wi"), "http://example.com/a"
   __AssertSame "a path", __Field("pa"), "/home/some one/a folder"
   __AssertSame "a color, by its name", the label of button "co" of stack kStack, "Dark"
   __AssertSame "and as it is", the backgroundColor of graphic "co_swatch_bg" of stack kStack, "10,20,30"
   __AssertSame "a button's words", the label of button "bu" of stack kStack, "Do It"
   __AssertSame "what is only said", __Field("wo"), "It says something"
   __AssertSame "and that beside its name", __Field("wb"), "Version 7"
   __AssertSame "the window draws its own", line 1 of the uDrawn of stack kStack, "ow"
   TestAssert "in its place", line 2 of the uDrawn of stack kStack is the rect of group "ow_own" of stack kStack and the height of group "ow_own" of stack kStack is 70
   __AssertSame "and shows its value itself", the uRefreshed of stack kStack, "ow"
   __AssertSame "looking changes nothing", __Told(), empty
   __Say "skGo", "rules"
   __AssertSame "another sign between two numbers", __Field("range_x"), "to"
end TestEveryKindShowsItsValue

on TestAValueThatTheWindowDoesNotKnow
   set the uValue["me"] of stack kStack to "z"
   set the uValue["co"] of stack kStack to "1,2,3"
   set the uValue["nu"] of stack kStack to empty
   __Say "skRefresh"
   __AssertSame "a menu shows it as it is", the label of button "me" of stack kStack, "z"
   __AssertSame "a color by its numbers", the label of button "co" of stack kStack, "1, 2, 3"
   TestAssert "which are in its menu, above the last", "1, 2, 3/|3" is in line 3 of the text of button "co" of stack kStack and line 4 of the text of button "co" of stack kStack begins with "!nOther"
   __AssertSame "a number that there is not", __Field("nu"), empty
   set the uValue["me"] of stack kStack to empty
   set the uValue["co"] of stack kStack to empty
   __Say "skRefresh"
   __AssertSame "nothing is the first of a menu", the label of button "me" of stack kStack, "The First One"
   TestAssert "and no color has no swatch", not __Shown("co_swatch")
   __AssertSame "looking changes nothing", __Told(), empty
   set the uValue["co"] of stack kStack to "4,5,6"
   __Say "skRefresh"
   __AssertSame "one color of the user's own is in the menu, not each there was", the number of lines of the text of button "co" of stack kStack, 4
   TestAssert "with its swatch", __Shown("co_swatch")
   set the uValue["co"] of stack kStack to "no color at all"
   __Say "skRefresh"
   TestAssert "what is no color has none", not __Shown("co_swatch")
   __AssertSame "and is shown as it is", the label of button "co" of stack kStack, "no color at all"
end TestAValueThatTheWindowDoesNotKnow

on TestWhatIsChangedIsKeptAtOnce
   __Click "sw"
   __AssertSame "a switch", __Told(), "sw=false"
   __AssertSame "once", __Value("sw"), "false"
   -- (its name and its explanation are as good as the switch)
   set the defaultStack to kStack
   dispatch "mouseUp" to field "sw_l" of stack kStack with 1
   __AssertSame "by its name", __Told(), "sw=true"
   dispatch "mouseUp" to field "sw_h" of stack kStack with 1
   __AssertSame "by its explanation", __Told(), "sw=false"
   TestAssert "which the switch shows", not the hilite of button "sw" of stack kStack
   dispatch "mouseUp" to field "sw_l" of stack kStack with 3
   dispatch "mouseUp" to field "me_l" of stack kStack with 1
   __AssertSame "not with the other button, nor by another row's name", __Told(), empty
   __Pick "me", 3
   __AssertSame "a menu", __Told(), "me=c"
   __Pick "co", 2
   __AssertSame "a color", __Told(), "co=200,0,0"
   __AssertSame "which the swatch shows", the backgroundColor of graphic "co_swatch_bg" of stack kStack, "200,0,0"
   __Click "bu"
   __AssertSame "a button", __Told(), "do bu"
   __Click "own_press"
   __AssertSame "a control of the window's own", __Told(), "action own_press"
   __Click "foot"
   __AssertSame "and the one at the foot", __Told(), "do foot"
end TestWhatIsChangedIsKeptAtOnce

on TestWhatIsTypedIsKeptWhenItIsDone
   __Type "nu", "7"
   __AssertSame "not with each letter", __Told(), empty
   __AssertSame "nor does it come back while another setting changes", __Typing("nu"), "7"
   __Return "nu"
   __AssertSame "with Return", __Told(), "nu=7"
   __Return "nu"
   __AssertSame "once", __Told(), empty
   __Type "te", "  two words  "
   dispatch "closeField" to field "te" of stack kStack
   __AssertSame "when its field is left, without the room round it", __Told(), "te=two words"
   __AssertSame "which the field shows", __Field("te"), "two words"
   __Type "wi", "http://example.com/b"
   __Click "sw"
   __AssertSame "when something else is changed", __Told(), "wi=http://example.com/b" & return & "sw=false"
   __Type "si", "300"
   __Return "si"
   __AssertSame "a size's width, with the height it had", __Told(), "si=300,480"
   __Type "si_2", "200"
   __Return "si_2"
   __AssertSame "and its height", __Told(), "si=300,200"
   __Type "pa", "/tmp"
   __Say "skGo", "rules"
   __AssertSame "when the page is left", line 1 of __Told(), "pa=/tmp"
   __Type "free", "new"
   __Say "skSearch", "number"
   __AssertSame "when something is searched for", __Told(), "free=new"
   __Say "skSearch", empty
   __Type "free", "newer"
   __Say "suspendStack"
   __AssertSame "when another window comes to the front", __Told(), "free=newer"
   __Type "free", "newest"
   __Say "skKeep"
   __AssertSame "when the window says so", __Told(), "free=newest"
   __Type "free", "newest"
   __Say "skKeep"
   __AssertSame "what is the same is no news", __Told(), empty
   __Type "bare", "4"
   __Type "free", "other"
   __Return "free"
   __AssertSame "what was typed in two fields, one after the other", __Told(), "bare=4" & return & "free=other"
   __Type "free", empty
   __Return "free"
   __AssertSame "nothing is something too", __Told(), "free="
end TestWhatIsTypedIsKeptWhenItIsDone

-- What a field shows that is typed in, after the other rows were written anew
private function __Typing pName
   __Say "skRefresh"
   return __Field(pName)
end __Typing

on TestNumbersThatCannotBe
   local tWrong, tHigh, tSay
   put "That takes a whole number from 1 to 20." into tSay
   repeat for each item tWrong in "0,21,-3,1.5,x,1e1," & space
      __Type "nu", tWrong
      __Return "nu"
      __AssertSame "of" && quote & tWrong & quote && "nobody is told", __Told(), empty
      __AssertSame "of" && quote & tWrong & quote && "it says why", __Field("nu_h"), tSay
      __AssertSame "of" && quote & tWrong & quote && "the field has what is kept", __Field("nu"), "12"
   end repeat
   TestAssert "in another color than an explanation", the textColor of field "nu_h" of stack kStack is not the textColor of field "me_h" of stack kStack
   __AssertSame "the kit knows it", __Kit("skWrong", "nu"), tSay
   __Type "nu", "1"
   __Return "nu"
   __AssertSame "the least is one of them", __Told(), "nu=1"
   __AssertSame "the explanation is back", __Field("nu_h"), "Up to twenty."
   TestAssert "in its own color", the textColor of field "nu_h" of stack kStack is the textColor of field "me_h" of stack kStack
   TestAssert "and nothing is wrong", __Kit("skWrong", "nu") is empty
   __Type "nu", "20"
   __Return "nu"
   __AssertSame "and so is the most", __Told(), "nu=20"
   __Type "nu", "007"
   __Return "nu"
   __AssertSame "what begins with a zero is a number too", __Told() && __Field("nu"), "nu=7 7"
   __Type "si", "99"
   __Return "si"
   __AssertSame "each of two", __Told() & __Field("si_h"), "That takes a whole number from 100 to 900."
   __Type "si_2", "901"
   __Return "si_2"
   __AssertSame "the other too", __Told() & __Field("si_2"), "480"
   -- a row without an explanation gets a line for it
   __Say "skGo", "rules"
   put the height of graphic "sk_panel1" of stack kStack into tHigh
   TestAssert "a row with no explanation has no line for one", there is no field "bare_h" of stack kStack
   __Type "bare", "10"
   __Return "bare"
   __AssertSame "it has one then", __Field("bare_h"), "That takes a whole number from 0 to 9."
   TestAssert "which is seen", __Shown("bare_h")
   TestAssert "its card grows with it", the height of graphic "sk_panel1" of stack kStack > tHigh
   __Type "bare", "9"
   __Return "bare"
   TestAssert "and it goes", not __Shown("bare_h") and the height of graphic "sk_panel1" of stack kStack is tHigh
end TestNumbersThatCannotBe

-- What was wrong is no news any more on the way back
on TestWhatWasWrongGoesWithThePage
   __Say "skGo", "rules"
   __Type "bare", "10"
   __Return "bare"
   TestAssert "it says so", __Shown("bare_h")
   __Say "skGo", "kinds"
   TestAssert "it is not on another page", not __Shown("bare_h")
   __Say "skGo", "rules"
   TestAssert "nor there when that comes back", not __Shown("bare_h") and __Kit("skWrong", "bare") is empty
   __Type "bare", "10"
   __Say "skGo", "kinds"
   __Say "skGo", "rules"
   TestAssert "unless the page was left with it", __Shown("bare_h")
   __AssertSame "the setting is what it was", __Field("bare") & __Value("bare"), "33"
   __Say "skSearch", "explanation"
   TestAssert "a search is another page", not __Shown("bare_h")
end TestWhatWasWrongGoesWithThePage

on TestWhatTheWindowDoesNotTake
   set the uRefused of stack kStack to "bad"
   __Type "te", "bad"
   __Return "te"
   __AssertSame "it was asked", __Told(), "te=bad"
   __AssertSame "it says why not", __Field("te_h"), "Not that one."
   __AssertSame "the field has what is kept", __Field("te"), "some words"
   __Type "te", "good"
   __Return "te"
   __AssertSame "another is taken", __Value("te"), "good"
   TestAssert "and nothing is said any more", not __Shown("te_h")
   set the uRefused of stack kStack to "c"
   __Pick "me", 3
   __AssertSame "a menu is where it was", the label of button "me" of stack kStack, "Second & Best"
   __AssertSame "and it says why", __Field("me_h"), "Not that one."
   set the uRefused of stack kStack to "false"
   __Click "sw"
   TestAssert "a switch too", the hilite of button "sw" of stack kStack and __Field("sw_h") is "Not that one."
end TestWhatTheWindowDoesNotTake

on TestPuttingASettingBack
   local tKey, tTip, tChange, tObj
   repeat for each item tKey in "sw,me,nu,si,te,co,wi,pa"
      TestAssert tKey & ": no button while it is what it was", not __Shown(tKey & "_back")
   end repeat
   put "false" into tChange["sw"]
   put "a" into tChange["me"]
   put "3" into tChange["nu"]
   put "200,200" into tChange["si"]
   put "other" into tChange["te"]
   put "9,9,9" into tChange["co"]
   put "other" into tChange["wi"]
   put empty into tChange["pa"]
   put "On" into tTip["sw"]
   put "Second & Best" into tTip["me"]
   put "12 minutes" into tTip["nu"]
   put "640" && numToCodepoint(215) && "480" into tTip["si"]
   put "some words" into tTip["te"]
   put "Dark" into tTip["co"]
   put "http://example.com/a" into tTip["wi"]
   put "/home/some one/a folder" into tTip["pa"]
   repeat for each item tKey in "sw,me,nu,si,te,co,wi,pa"
      set the uValue[tKey] of stack kStack to tChange[tKey]
      __Say "skRefresh"
      TestAssert tKey & ": a button when it is not", __Shown(tKey & "_back")
      __AssertSame tKey & ": which says to what", the toolTip of button (tKey & "_back") of stack kStack, "Back to" && tTip[tKey]
      __AssertSame tKey & ": it is the one that is changed", __Kit("skChanged"), tKey
      TestAssert tKey & ": the section has one too", __Shown("sk_back")
      put controlsThatMeet(kStack) into tObj
      if tObj is not empty then
         TestDiagnostic tObj
      end if
      TestAssert tKey & ": there is room for it", tObj is empty
      __Click tKey & "_back"
      __AssertSame tKey & ": it puts the setting back", __Told(), tKey & "=" & the uFirst[tKey] of stack kStack
      TestAssert tKey & ": and goes", not __Shown(tKey & "_back") and not __Shown("sk_back")
   end repeat
   set the uValue["wo"] of stack kStack to "Other words"
   set the uValue["wb"] of stack kStack to "Version 8"
   __Say "skRefresh"
   TestAssert "words that only say something have none", there is no button "wo_back" of stack kStack and not __Shown("sk_back")
   __AssertSame "and are the new ones", __Field("wo") & __Field("wb"), "Other wordsVersion 8"
   __Say "skGo", "rules"
   set the uValue["free"] of stack kStack to "other"
   __Say "skRefresh"
   TestAssert "nor has what has no first value", there is no button "free_back" of stack kStack and not __Shown("sk_back")
   set the uFirst["needsnot"] of stack kStack to empty
   __Say "skRefresh"
   __AssertSame "one whose first value is none says so", the toolTip of button "needsnot_back" of stack kStack, "Back to nothing at all"
   __Say "skPutBack", "free"
   __Say "skPutBack", "wo"
   __AssertSame "which nobody can put back", line -1 of __Told(), "shown rules"
end TestPuttingASettingBack

-- On a page that is scrolled, a button that comes is in its row
on TestTheButtonOfARowThatIsFarDown
   local tRow, tBack
   __Say "skGo", "many", "many44"
   TestAssert "the page is scrolled", the vScroll of group "sk_page" of stack kStack > 400
   __Click "many44"
   put the rect of button "many44" of stack kStack into tRow
   put the rect of button "many44_back" of stack kStack into tBack
   TestDiagnostic tRow && "and" && tBack
   TestAssert "it is beside its switch", abs((item 2 of tRow + item 4 of tRow) - (item 2 of tBack + item 4 of tBack)) <= 2 and item 3 of tBack < item 1 of tRow and item 1 of tRow - item 3 of tBack < 12
   __Click "many44_back"
   __AssertSame "and works", __Value("many44"), "false"
   TestAssert "the page stays where it is", the vScroll of group "sk_page" of stack kStack > 400
end TestTheButtonOfARowThatIsFarDown

on TestPuttingASectionBack
   local tAsked, tNumber, tNames
   set the uValue["sw"] of stack kStack to false
   set the uValue["nu"] of stack kStack to 1
   set the uValue["base"] of stack kStack to true
   __Say "skRefresh"
   __AssertSame "what is changed on this page", __Kit("skChanged"), "sw" & return & "nu"
   __AssertSame "the button", the label of button "sk_back" of stack kStack, "Reset Section"
   set the uAnswer of stack "TestSettingsKitAnswers" to "Cancel"
   __Click "sk_back"
   put the customProperties["uAsked"] of stack "TestSettingsKitAnswers" into tAsked
   __AssertSame "it asks first", tAsked["heading"], "Reset Every Kind?"
   put numToCodepoint(8226) && "A switch" & return & numToCodepoint(8226) && "A number" into tNames
   __AssertSame "and says which they are", tAsked["text"], tNames
   __AssertSame "with a button that changes nothing", tAsked["cancel"] & comma & tAsked["buttons"], "Cancel,Cancel" & return & "Reset"
   __AssertSame "which changes nothing", __Told(), empty
   set the uAnswer of stack "TestSettingsKitAnswers" to "Reset"
   __Click "sk_back"
   __AssertSame "the other puts them back", __Told(), "sw=true" & return & "nu=12"
   TestAssert "and the button goes", not __Shown("sk_back") and __Kit("skChanged") is empty
   __AssertSame "what is on another page stays", __Value("base"), "true"
   __Say "skGo", "many"
   repeat with tNumber = 1 to 12
      set the uValue["many" & tNumber] of stack kStack to true
   end repeat
   __Say "skRefresh"
   set the uAnswer of stack "TestSettingsKitAnswers" to "Cancel"
   __Click "sk_back"
   put the customProperties["uAsked"] of stack "TestSettingsKitAnswers" into tAsked
   __AssertSame "of many it names nine", the number of lines of tAsked["text"] & return & line -1 of tAsked["text"], "10" & return & "and 3 more"
   get __Told()
   __Say "skPutSectionBack"
   __AssertSame "all of them are put back", the number of lines of __Told(), 12
end TestPuttingASectionBack

on TestWhatNeedsAnother
   local tInk
   __Say "skGo", "rules"
   get __Told()
   TestAssert "what needs a switch is off while that is", not __Kit("tkCanFocus", "needs") and __Kit("tkCanFocus", "base")
   TestAssert "what needs it off is on", __Kit("tkCanFocus", "needsnot")
   put the textColor of field "needs_l" of stack kStack into tInk
   TestAssert "its name is paler", tInk is not the textColor of field "needsnot_l" of stack kStack
   __Click "base"
   TestAssert "then they change places", __Kit("tkCanFocus", "needs") and not __Kit("tkCanFocus", "needsnot")
   TestAssert "the names too", the textColor of field "needs_l" of stack kStack is not tInk and the textColor of field "needsnot_l" of stack kStack is tInk
   __AssertSame "nobody is told of more than the switch", __Told(), "base=true"
   set the uValue["needsnot"] of stack kStack to "y"
   __Say "skRefresh"
   TestAssert "what is off has no button that puts it back", not __Shown("needsnot_back")
   __Click "base"
   TestAssert "and has it when it is on", __Shown("needsnot_back")
end TestWhatNeedsAnother

-- The window is built again, as when its look changes: it has what is so now
on TestWhatIsSoNowAfterTheWindowWasBuiltAgain
   local tWindow
   __Say "skGo", "rules"
   set the uValue["base"] of stack kStack to true
   put __Window() into tWindow
   put "The New Rules" into tWindow["section"]["rules"]["label"]
   __Say "skTake", tWindow
   __Say "tkRebuild"
   TestAssert "a row that can be changed now", __Kit("tkCanFocus", "needs") and the enabled of field "needs" of stack kStack
   TestAssert "and one that cannot", not __Kit("tkCanFocus", "needsnot")
   __AssertSame "the value of the switch", the hilite of button "base" of stack kStack, true
   TestAssert "their names", the textColor of field "needs_l" of stack kStack is not the textColor of field "needsnot_l" of stack kStack
   __AssertSame "a section's new name", the label of button "nav_rules" of stack kStack & return & __Field("sk_title"), "The New Rules" & return & "The New Rules"
end TestWhatIsSoNowAfterTheWindowWasBuiltAgain

on TestWhatTakesARestart
   local tPage
   __Say "skGo", "rules"
   put the height of group "sk_page" of stack kStack into tPage
   __Click "base"
   TestAssert "most settings do not", not __Shown("sk_restart")
   set the uRefused of stack kStack to "true"
   __Click "restart"
   TestAssert "nor what was not taken", not __Shown("sk_restart")
   set the uRefused of stack kStack to empty
   __Click "restart"
   TestAssert "what does is said at the foot", __Shown("sk_restart") and "starts again" is in __Field("sk_restart")
   TestAssert "the page makes room for it", the height of group "sk_page" of stack kStack < tPage and the bottom of group "sk_page" of stack kStack <= the top of graphic "sk_restart_bg" of stack kStack
   __Say "skGo", "kinds"
   TestAssert "on the other pages too", __Shown("sk_restart")
   __Say "tkRebuild"
   TestAssert "and when the window is made again", __Shown("sk_restart")
end TestWhatTakesARestart

on TestSearching
   local tRow
   __Say "skSearch", "zebra"
   __AssertSame "a word that is not shown finds its row", __Rows(), "te"
   __AssertSame "the page says what it is", __Field("sk_title"), "Search"
   __AssertSame "and how many there are", __Field("sk_about"), "1 setting with" && __Curly("zebra")
   __AssertSame "the card has its section's name", __Field("sk_card1"), "Every Kind"
   __AssertSame "behind its name is the card it comes from", __Field("te_l"), "A name  " & numToCodepoint(183) & "  Plain Ones"
   TestAssert "no section is in front", the blendLevel of graphic "nav_kinds_bg" of stack kStack is 100
   __Say "skSearch", "only then"
   __AssertSame "words of an explanation", __Rows(), "needs,needsnot"
   __Say "skSearch", "THEN only"
   __AssertSame "in any order and case", __Rows(), "needs,needsnot"
   __Say "skSearch", "off nothing"
   __AssertSame "each has to be there", __Rows(), "sw"
   __Say "skSearch", "only nothing"
   __AssertSame "one alone is not enough", __Rows(), empty
   __Say "skSearch", "do it"
   TestAssert "a button's words", "bu" is among the items of __Rows()
   __Say "skSearch", "plain"
   __AssertSame "a card's name finds all that is in it", __Rows(), "sw,me,nu,si,te,co,bu,wb"
   __Say "skSearch", "rules"
   __AssertSame "and a section's", __Rows(), "base,needs,needsnot,restart,free,bare,range"
   __Say "skSearch", "a number"
   repeat for each item tRow in "nu,bare"
      TestAssert tRow && "is one of two sections", tRow is among the items of __Rows()
   end repeat
   __AssertSame "with a card for each section", __Field("sk_card1") & return & __Field("sk_card2"), "Every Kind" & return & "The Rules"
   __Say "skSearch", "xylophone"
   __AssertSame "nothing", __Rows(), empty
   __AssertSame "it says so", __Field("sk_about"), "Nothing has" && __Curly("xylophone") && "in it"
   TestAssert "and what to do", the visible of field "sk_nothing" of stack kStack and the text of field "sk_nothing" of stack kStack is not empty
   TestAssert "no card is there", not the visible of graphic "sk_panel1" of stack kStack
   __Say "skSearch", empty
   __AssertSame "then the section is back", __Rows() & return & __Field("sk_title"), "sw,me,nu,si,te,co,bu,wb,wi,pa,wo,ow" & return & "Every Kind"
   __AssertSame "with its rows' own names", __Field("te_l"), "A name"
   TestAssert "and its place in the sidebar", the blendLevel of graphic "nav_kinds_bg" of stack kStack is 0
   __AssertSame "looking for something changes nothing", __Told(), empty
end TestSearching

private function __Curly pText
   return numToCodepoint(8220) & pText & numToCodepoint(8221)
end __Curly

on TestTypingInTheSearch
   __Type "sk_search", "zebra"
   __AssertSame "each letter searches", __Rows(), "te"
   __Type "sk_search", "zebra "
   __AssertSame "a space is no other word", __Field("sk_search"), "zebra "
   __Type "te", "found"
   __Return "te"
   __AssertSame "what was found can be changed there", __Told(), "te=found"
   TestAssert "and put back", __Shown("te_back")
   TestAssert "a search has no button for all of them", not __Shown("sk_back")
   __Click "nav_rules"
   __AssertSame "a section ends it", __Field("sk_search") & __Kit("skWords") & return & __Kit("skSection"), return & "rules"
   __AssertSame "and the window is told", __Told(), "shown rules"
   __Type "sk_search", "zebra"
   __Say "tkEscape"
   __AssertSame "the Escape key too", __Field("sk_search") & __Kit("skWords") & return & __Kit("skSection"), return & "rules"
   __AssertSame "which the window does not get then", __Told(), empty
   __Say "tkEscape"
   __AssertSame "but the next time", __Told(), "escape"
end TestTypingInTheSearch

on TestTheWordsThatWereFoundAreMarked
   local tRuns, tAt
   __Say "skSearch", "only then"
   put the styledText of field "needs_h" of stack kStack into tRuns
   TestAssert "in the explanation", tRuns[1]["runs"][1]["style"]["backgroundColor"] is not empty and tRuns[1]["runs"][1]["text"] is "Only"
   __Say "skSearch", "number"
   put the styledText of field "needs_h" of stack kStack into tRuns
   put the styledText of field "nu_l" of stack kStack into tRuns
   put 0 into tAt
   repeat while tAt < the number of elements of tRuns[1]["runs"]
      add 1 to tAt
      if tRuns[1]["runs"][tAt]["text"] is "number" then
         exit repeat
      end if
   end repeat
   TestAssert "in a name", tRuns[1]["runs"][tAt]["text"] is "number" and tRuns[1]["runs"][tAt]["style"]["backgroundColor"] is not empty
   __Say "skSearch", empty
   put the styledText of field "nu_l" of stack kStack into tRuns
   TestAssert "and not any more when the search is over", tRuns[1]["runs"][1]["style"]["backgroundColor"] is empty and tRuns[1]["runs"][1]["text"] is "A number"
end TestTheWordsThatWereFoundAreMarked

on TestASearchThatFindsMuch
   local tTime
   put the milliseconds into tTime
   __Say "skSearch", "there"
   TestDiagnostic the milliseconds - tTime && "ms for the first time"
   __AssertSame "it shows forty", the number of items of __Rows(), 40
   __AssertSame "and says that there are more", word 1 to 5 of __Field("sk_about"), "The first 40 of 45"
   __AssertSame "one card for a section of several", __Field("sk_card1"), "A Long One"
   TestAssert "no second one", not the visible of graphic "sk_panel2" of stack kStack
end TestASearchThatFindsMuch

on TestGoingToARow
   local tPage
   put the long id of group "sk_page" of stack kStack into tPage
   __Say "skGo", "many", "many40"
   __AssertSame "its section is in front", __Kit("skSection"), "many"
   TestAssert "and the row in view", the top of button "many40" of stack kStack >= the top of tPage and the bottom of button "many40" of stack kStack <= the bottom of tPage
   __Say "skGo", "many", "fifth"
   TestAssert "a card comes to the top", abs(the top of graphic "sk_panel2" of stack kStack - the top of tPage) < 40
   __Say "skGo", "many"
   __AssertSame "without one the page begins at its top", the vScroll of tPage, 0
   __Say "skGo", "nowhere"
   __AssertSame "a section that there is not", __Kit("skSection") & return & line -1 of __Told(), "many" & return & "shown many"
   __Say "skGo", "many", "nothing"
   __AssertSame "a row that there is not", __Kit("skSection") & the vScroll of tPage, "many0"
end TestGoingToARow

-- The place of a row that gets the keyboard
on TestTheKeyboardWhenAButtonGoes
   local tKey, tNext
   repeat for each item tKey in "nu=nu,si=si,pa=pa,co=co_swatch,sw=sw"
      set the itemDelimiter to "="
      put item 2 of tKey into tNext
      put item 1 of tKey into tKey
      set the itemDelimiter to comma
      set the uValue[tKey] of stack kStack to "200,300"
      if tKey is "co" then
         set the uValue[tKey] of stack kStack to "200,0,0"
      end if
      __Say "skRefresh"
      __Say "tkFocus", tKey & "_back"
      __AssertSame tKey & ": the button that puts it back has it", the short name of the focusedObject, tKey & "_back"
      __Say "skPutBack", tKey
      __AssertSame tKey & ": then its row goes on with it", the short name of the focusedObject, tNext
   end repeat
end TestTheKeyboardWhenAButtonGoes

on TestWhatHasTheKeyboardIsInView
   local tPage
   __Say "skGo", "many"
   put the long id of group "sk_page" of stack kStack into tPage
   dispatch "focusIn" to button "many30" of stack kStack
   TestAssert "a switch below", the top of button "many30" of stack kStack >= the top of tPage and the bottom of button "many30" of stack kStack <= the bottom of tPage
   dispatch "focusIn" to button "many2" of stack kStack
   TestDiagnostic the vScroll of tPage
   TestAssert "one above", the top of button "many2" of stack kStack >= the top of tPage and the vScroll of tPage < 100
end TestWhatHasTheKeyboardIsInView

on TestTheWayOfTheTabKey
   local tAll
   put __Kit("skOrder") into tAll
   replace return with comma in tAll
   __AssertSame "as the window is read", tAll, "sk_search,nav_kinds,sw,sw_back,me,me_back,nu,nu_u,nu_back,si,si_x,si_2,si_back,te,te_back,co_swatch,co,co_back,bu,bu_back,wb,wb_back,wi,wi_back,pa,pa_choose,pa_back,wo,wo_back,own_press,ow_back,sk_back,foot"
end TestTheWayOfTheTabKey

on TestTheArrowKeysInTheSidebar
   set the defaultStack to kStack
   dispatch "rawKeyDown" to button "nav_kinds" of stack kStack with 65364
   __AssertSame "down", __Kit("skSection"), "rules"
   dispatch "rawKeyDown" to button "nav_rules" of stack kStack with 65364
   dispatch "rawKeyDown" to button "nav_many" of stack kStack with 65364
   __AssertSame "to the last", __Kit("skSection"), "many"
   dispatch "rawKeyDown" to button "nav_many" of stack kStack with 65362
   __AssertSame "up", __Kit("skSection"), "rules"
   dispatch "rawKeyDown" to button "nav_rules" of stack kStack with 65362
   dispatch "rawKeyDown" to button "nav_kinds" of stack kStack with 65362
   __AssertSame "to the first", __Kit("skSection"), "kinds"
   dispatch "rawKeyDown" to button "sw" of stack kStack with 65364
   __AssertSame "not from elsewhere", __Kit("skSection"), "kinds"
   dispatch "rawKeyDown" to field "sk_search" of stack kStack with 65364
   __AssertSame "from the search, while it is empty", __Kit("skSection"), "rules"
   dispatch "rawKeyDown" to field "sk_search" of stack kStack with 65362
   __AssertSame "and back", __Kit("skSection"), "kinds"
   __Say "skSearch", "number"
   dispatch "rawKeyDown" to field "sk_search" of stack kStack with 65364
   __AssertSame "not while there are words in it", __Kit("skSection") && __Kit("skWords"), "kinds number"
end TestTheArrowKeysInTheSidebar

on TestMoreSectionsThanTheWindowIsHigh
   local tNav, tHigh, tScroll, tMeet, tLine
   __Say "skTake", __Many(3), "s1"
   __Say "tkRebuild"
   put __Kit("skLeastHeight") into tHigh
   put the long id of group "sk_nav" of stack kStack into tNav
   TestAssert "a few do not scroll", the formattedHeight of tNav <= the height of tNav
   __Say "skTake", __Many(40), "s1"
   __Say "tkRebuild"
   put the long id of group "sk_nav" of stack kStack into tNav
   TestAssert "many do, above what is at the foot", the formattedHeight of tNav > the height of tNav and the bottom of tNav <= the top of button "foot" of stack kStack
   TestAssert "with a thumb that shows it", there is a graphic "sk_nav_thumb" of stack kStack and the height of graphic "sk_nav_thumb" of stack kStack < the height of tNav
   __AssertSame "the window need not be higher for them", __Kit("skLeastHeight"), tHigh
   __AssertSame "all of them are there", the number of items of __Sections(), 40
   TestAssert "the first is seen, the last is not", __InSight("s1") and not __InSight("s40")
   __Say "skGo", "s40"
   TestAssert "the one in front comes into view", __InSight("s40") and not __InSight("s1")
   put the vScroll of tNav into tScroll
   __Say "skGo", "s39"
   __AssertSame "nothing moves for one that is seen", the vScroll of tNav, tScroll
   dispatch "rawKeyDown" to button "nav_s39" of stack kStack with 65362
   __AssertSame "the arrow keys", __Kit("skSection"), "s38"
   __Say "skGo", "s20"
   TestAssert "up again", __InSight("s20")
   TestAssert "a name that is too long is cut, and its tool tip has it", the label of button "nav_s2" of stack kStack begins with "A section whose" and the label of button "nav_s2" of stack kStack ends with numToCodepoint(kPoints) and the toolTip of button "nav_s2" of stack kStack is "A section whose name is longer than the sidebar is wide"
   __AssertSame "one that is not has none", the label of button "nav_s3" of stack kStack & the toolTip of button "nav_s3" of stack kStack, "Section 3"
   __Say "tkOpen", "100,100,960,700", 860, 640, 720, 480
   TestAssert "in a window of another height", __InSight("s20") and the bottom of tNav <= the top of button "foot" of stack kStack
   put controlsThatMeet(kStack) into tMeet
   repeat for each line tLine in tMeet
      TestDiagnostic tLine
   end repeat
   TestAssert "nothing meets", tMeet is empty
end TestMoreSectionsThanTheWindowIsHigh

on TestASearchLeavesTheSectionsItFound
   local tNav, tTop
   __Say "skTake", __Many(40), "s20"
   __Say "tkRebuild"
   put the long id of group "sk_nav" of stack kStack into tNav
   TestAssert "the one in front is seen from the start", __InSight("s20")
   __Say "tkRebuild"
   TestAssert "and after the window was built again", __InSight("s20")
   set the vScroll of group "sk_nav" of stack kStack to 0
   __Say "tkRebuild"
   put the long id of group "sk_nav" of stack kStack into tNav
   __AssertSame "which leaves it where the user has it", the vScroll of tNav & comma & __InSight("s20"), "0,false"
   __Say "skGo", "s1"
   put the top of button "nav_s1" of stack kStack into tTop
   __Say "skGo", "s20"
   __Say "skSearch", "zebra"
   __AssertSame "those with something that was found", __Sections(), "s7,s33"
   __AssertSame "below each other, from the top", the top of button "nav_s7" of stack kStack & comma & the top of button "nav_s33" of stack kStack, tTop & comma & tTop + 34
   TestAssert "they do not scroll", the formattedHeight of tNav <= the height of tNav
   __Say "skSearch", "giraffe"
   __AssertSame "none when nothing was", __Sections(), empty
   __Say "skSearch", "zebra"
   __Click "nav_s33"
   __AssertSame "a click on one goes to it", __Kit("skSection") & __Kit("skWords"), "s33"
   TestAssert "and the others are there again, with this one in sight", the number of items of __Sections() is 40 and __InSight("s33")
   __Say "skSearch", "zebra"
   dispatch "rawKeyDown" to button "nav_s7" of stack kStack with 65364
   __AssertSame "the arrow keys go on among all", __Kit("skSection") & __Kit("skWords"), "s8"
   __Say "skSearch", "zebra"
   __Say "tkEscape"
   TestAssert "the Escape key ends it", the number of items of __Sections() is 40 and __InSight("s8")
   -- (without many of them all stay)
   __Say "skTake", __Window(), "kinds"
   __Say "tkRebuild"
   __Say "skSearch", "zebra"
   TestAssert "a sidebar that does not scroll keeps all", __Shown("nav_kinds") and __Shown("nav_rules") and __Shown("nav_many")
end TestASearchLeavesTheSectionsItFound

on TestSayingSomethingInARow
   local tHigh
   put the height of graphic "sk_panel1" of stack kStack into tHigh
   __Say "skSay", "bu", "It was done, and this is a long line that says what was done, how long it took, and what there is to do now, so that it needs more than one line in a window that is as narrow as this one."
   TestAssert "it stands where the explanation was", __Field("bu_h") begins with "It was done"
   TestAssert "the card has room for it", the height of graphic "sk_panel1" of stack kStack > tHigh and wordsWithoutRoom(kStack) is empty
   __Say "skSay", "bu"
   __AssertSame "then the explanation is back", __Field("bu_h") & return & the height of graphic "sk_panel1" of stack kStack, "It does something." & return & tHigh
   __Say "skSay", "te", "Something"
   TestAssert "in a row that has no explanation", __Shown("te_h") and __Field("te_h") is "Something"
   __Type "te", "other"
   __Return "te"
   TestAssert "it goes when the setting is changed", not __Shown("te_h")
   __Say "skSay", "bu", "It was done"
   __Say "skGo", "rules"
   __Say "skGo", "kinds"
   __AssertSame "and when the page is left", __Field("bu_h"), "It does something."
   __Say "skSay", "nothing", "Something"
   __AssertSame "a row that there is not", __Told(), "te=other" & return & "shown rules" & return & "shown kinds"
end TestSayingSomethingInARow

-- A path has no spaces to go on to the next line at
on TestAValueThatIsLong
   local tObj, tHigh
   put the long id of field "wo" of stack kStack into tObj
   set the uValue["wo"] of stack kStack to "/short/path"
   __Say "skRefresh", "wo"
   put the height of tObj into tHigh
   set the uValue["wo"] of stack kStack to "/a-folder-with-a-long-name/another-folder-with-a-long-name/a-third-folder/and-one-more-of-them-with-a-long-name/preferences/and-the-last-one/oxt-beyond7.rev"
   __Say "skRefresh", "wo"
   TestAssert "it goes on in a line more", the height of tObj > tHigh + 10
   TestAssert "all of it is there", wordsWithoutRoom(kStack) is empty and the formattedWidth of tObj <= the width of tObj
   TestAssert "and the rows under it are lower", the top of field "ow_l" of stack kStack > the bottom of tObj and controlsThatMeet(kStack) is empty
end TestAValueThatIsLong

on TestOtherItemsForAMenu
   local tWide
   put the width of button "me" of stack kStack into tWide
   __Say "skSetItems", "me", "a|One" & return & "b|The second of them, which is much longer now" & return & "q|Quite new"
   __AssertSame "it shows the words of its value", __Kit("tkChosen", "me"), "The second of them, which is much longer now"
   TestAssert "and has room for more of them", the width of button "me" of stack kStack > tWide
   __Pick "me", 3
   __AssertSame "the new ones work", __Told(), "me=q"
   __Say "skSetItems", "restart", empty
   __AssertSame "a row that was not shown yet", __Told(), empty
end TestOtherItemsForAMenu

-- Another window can change a setting while this one is open
on TestASettingThatIsChangedElsewhere
   set the uValue["nu"] of stack kStack to 15
   set the uValue["te"] of stack kStack to "from elsewhere"
   __Say "resumeStack"
   __AssertSame "it is shown when the window comes to the front", __Field("nu") & comma & __Field("te"), "15,from elsewhere"
   __Type "te", "being typed"
   set the uValue["te"] of stack kStack to "once more"
   set the uValue["nu"] of stack kStack to 16
   __Say "skRefresh", "nu" & return & "te"
   __AssertSame "what is being typed is left alone", __Field("nu") & comma & __Field("te"), "16,being typed"
   __AssertSame "nobody is told", __Told(), empty
end TestASettingThatIsChangedElsewhere

-- Every row is in its card, and nothing lies over anything else
on TestTheLayout
   local tWidth, tSection, tMeet, tRoom, tPage, tRow, tPanel, tOut
   repeat for each item tWidth in "720,860,1300"
      __Say "tkOpen", "100,100," & 100 + tWidth & ",700", 860, 640, 720, 480
      __AssertSame "at" && tWidth & ": the window has the width", the width of stack kStack, tWidth
      repeat for each item tSection in "kinds,rules,many"
         __Say "skGo", tSection
         put controlsThatMeet(kStack) into tMeet
         put wordsWithoutRoom(kStack) into tRoom
         repeat for each line tRow in tMeet & return & tRoom
            if tRow is not empty then
               TestDiagnostic tWidth && tSection & ":" && tRow
            end if
         end repeat
         TestAssert "at" && tWidth && tSection & ": nothing meets", tMeet is empty
         TestAssert "at" && tWidth && tSection & ": the words have room", tRoom is empty
         put the long id of graphic "sk_panel1" of stack kStack into tPanel
         put empty into tOut
         repeat for each item tRow in __Rows()
            if the left of field (tRow & "_l") of stack kStack < the left of tPanel or the right of field (tRow & "_l") of stack kStack > the right of tPanel then
               put tRow & space after tOut
            end if
         end repeat
         TestAssert "at" && tWidth && tSection & ": the rows are in their card", tOut is empty
      end repeat
      put the long id of group "sk_page" of stack kStack into tPage
      TestAssert "at" && tWidth & ": the page is beside the sidebar", the left of tPage is the right of graphic "sk_side" of stack kStack and the right of tPage is tWidth and the bottom of tPage is the height of stack kStack
      TestAssert "at" && tWidth & ": a page that is long scrolls", the formattedHeight of tPage > the height of tPage and there is a graphic "sk_page_thumb" of stack kStack
      if tWidth is 1300 then
         TestAssert "the rows are not as wide as a wide window", the width of tPanel < 800
      end if
   end repeat
end TestTheLayout

on TestLightAndDark
   local tDark, tHead, tHard, tSection, tLine
   repeat for each item tDark in "false,true"
      put "dark:" && tDark & "," into tHead
      __Say "lkSetDark", tDark
      __Say "skGo", "many"
      set the vScroll of group "sk_page" of stack kStack to 300
      __Say "tkRebuild"
      __AssertSame tHead && "the section and its place", __Kit("skSection") && the vScroll of group "sk_page" of stack kStack, "many 300"
      __Say "skSearch", "number"
      __Type "nu", "10"
      __Return "nu"
      __Type "bare", "x"
      __Return "bare"
      __Say "tkRebuild"
      __AssertSame tHead && "the words that are searched for", __Field("sk_search") & comma & __Kit("skWords"), "number,number"
      __AssertSame tHead && "what was changed", __Field("nu"), "10"
      TestAssert tHead && "and can be put back", __Shown("nu_back")
      repeat for each item tSection in "kinds,rules,many,search"
         if tSection is "search" then
            __Say "skSearch", "number"
         else
            __Say "skGo", tSection
         end if
         __Type "bare", "x"
         __Return "bare"
         put wordsHardToRead(kStack) into tHard
         repeat for each line tLine in tHard
            TestDiagnostic tHead && tSection & ":" && tLine
         end repeat
         TestAssert tHead && tSection & ": the words can be read", tHard is empty
      end repeat
   end repeat
   __Say "lkSetDark", false
   __Say "tkRebuild"
end TestLightAndDark
