script "PreferencesWindow"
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

-- OXT-Beyond: the window of Preferences: each of its pages, light and dark
-- and at several sizes, what is drawn in it by itself, and that looking at
-- the settings changes none of them.

constant kWindow = "revPreferencesGUI"
constant kSettings = "revPreferencesSettings"
constant kSections = "general,files,appearance,editor,objects,profiles,browsers,dictionary,mobile,compatibility,updates,trouble"
-- What the classic window called its pages, and where that is now
constant kOldNames = "General=general;Files & Memory=files;Appearance=appearance;UI Tweaks=appearance;Extras=general;Object Sizes=objects;Script Editor=editor;Property Profiles=profiles;App Browser=browsers;Project Browser=browsers;Dictionary=dictionary;Mobile Support=mobile;Compatibility=compatibility;Automatic Updates=updates;Updates=updates;Troubleshooting=trouble;Debug Properties=trouble"

-- What the IDE fills in by itself when it has just started
constant kOfTheIDE = "revTools_modernSize,cBrowseIconIsArrow"

local sLoaded, sTools, sAtFirst

on TestSetup
   put the mainStacks into sLoaded
   put the long id of stack (item 1 to -3 of the filename of this me & "/_toolwindows.livecodescript") into sTools
   insert the script of sTools into back
   waitForStartedIDE
   keepPreferences
   oxtIDESetPreference "cPreferencesSection", "general"
   __AsItIsThen
   -- (the window puts the grid right when it opens, which has its own test:
   -- TestTheGridIsAsItsSwitchSays. What ran before this may have left it)
   set the grid to oxtIDEGetPreference("cGrid") is true
   put __Kept() into sAtFirst
   __Open
end TestSetup

on TestTeardown
   local tName
   lock messages
   repeat for each item tName in kWindow & "," & kSettings
      if tName is among the lines of the mainStacks then
         if tName is among the lines of the openStacks then
            unlock messages
            close stack tName
            lock messages
         end if
         delete stack tName
      end if
   end repeat
   unlock messages
   answerNoMore
   putPreferencesBack
   remove the script of sTools from back
   if "TestToolWindows" is not among the lines of sLoaded then
      lock messages
      delete stack "TestToolWindows"
      unlock messages
   end if
end TestTeardown

private command __Open
   oxtIDEOpenPalette "preferences"
   __Settle
end __Open

-- Until what was put off for a moment is done
private command __Settle
   local tLine, tLeft
   repeat 500 times
      wait 10 milliseconds with messages
      put empty into tLeft
      repeat for each line tLine in the pendingMessages
         if item 3 of tLine is among the items of "pwLook" or item 3 of tLine begins with "ideMessageSend" then
            put tLine into tLeft
            exit repeat
         end if
      end repeat
      if tLeft is empty then exit repeat
   end repeat
end __Settle

-- The IDE that has just started still sets some. This waits until nothing
-- has been changed for a while.
private command __AsItIsThen
   local tUntil, tSince, tWas, tNow
   put the milliseconds + 5000 into tUntil
   put the milliseconds into tSince
   put __Kept() into tWas
   repeat while the milliseconds < tUntil and the milliseconds - tSince < 250
      wait 50 milliseconds with messages
      put __Kept() into tNow
      if tNow is not tWas then
         put tNow into tWas
         put the milliseconds into tSince
      end if
   end repeat
end __AsItIsThen

-- Every preference, but where the window was and on which page
private function __Kept
   local tAll
   put allPreferences("cPreferencesSection," & kOfTheIDE) into tAll
   filter lines of tAll without "*palette_rect_*"
   return tAll
end __Kept

private command __Say pName, p1, p2, p3
   set the defaultStack to kWindow
   dispatch pName to stack kWindow with p1, p2, p3
end __Say

private function __Kit pName, p1, p2
   set the defaultStack to kWindow
   dispatch function pName to stack kWindow with p1, p2
   return the result
end __Kit

private function __Settings pName, p1, p2
   dispatch function pName to stack kSettings with p1, p2
   return the result
end __Settings

private function __Field pName
   return the text of field pName of stack kWindow
end __Field

private command __Type pName, pText
   set the defaultStack to kWindow
   set the text of field pName of stack kWindow to pText
   dispatch "textChanged" to field pName of stack kWindow
end __Type

private command __Dark pDark
   __Say "lkSetDark", pDark
   __Say "tkRebuild"
end __Dark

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

-- Nothing is wrong: one test, with a line for each thing that is
private command __AssertNone pWhat, pWrong
   local tLine
   repeat for each line tLine in pWrong
      TestDiagnostic pWhat & ":" && tLine
   end repeat
   TestAssert pWhat, pWrong is empty
end __AssertNone

-- The lines of pOne that are not in pOther
private function __Other pOne, pOther
   local tLine, tThere, tLines
   repeat for each line tLine in pOther
      put true into tThere[tLine]
   end repeat
   repeat for each line tLine in pOne
      if tThere[tLine] is not true then put tLine & return after tLines
   end repeat
   return tLines
end __Other

on TestItOpens
   local tSection, tPlaces
   TestAssert "the menu and the toolbar open it", kWindow is among the lines of the openStacks and the mode of stack kWindow is not 0
   __AssertSame "its title", the label of stack kWindow, "Preferences"
   __AssertSame "on the page it was on", __Kit("skSection"), "general"
   __AssertSame "with that page's rows", __Kit("skRows"), __RowsOf("general")
   repeat for each item tSection in kSections
      if there is a button ("nav_" & tSection) of stack kWindow then put tSection & comma after tPlaces
   end repeat
   __AssertSame "every section is in the sidebar", tPlaces, kSections & comma
   __AssertSame "the settings have no other", the number of lines of item 1 of __Sections(), the number of items of kSections
   __AssertNone "opening it changes nothing", __Other(__Kept(), sAtFirst)
   TestAssert "a button resets all", there is a button "resetAll" of stack kWindow
   -- (the library knows the classic name too)
   close stack kWindow
   __Settle
   revIDEOpenPalette "preferences"
   __Settle
   TestAssert "by the library's old name too", kWindow is among the lines of the openStacks
end TestItOpens

private function __Sections
   local tAll
   put __Settings("psSettings") into tAll
   return tAll["sections"]
end __Sections

private function __RowsOf pSection
   local tAll, tCard, tRows
   put __Settings("psSettings") into tAll
   repeat for each line tCard in tAll["section"][pSection]["cards"]
      if tAll["card"][tCard]["rows"] is not empty then put tAll["card"][tCard]["rows"] & return after tRows
   end repeat
   return line 1 to -1 of tRows
end __RowsOf

-- Each page at a width: no words are cut, nothing lies over anything else,
-- and all of them can be read
private command __AssertPages pDark, pWidth, pHeight
   local tSection, tMeet, tRoom, tHard, tRows, tHead, tError, tWrong, tLines, tSeen
   __Dark pDark
   set the rect of stack kWindow to 50, 50, 50 + pWidth, 50 + pHeight
   __Say "tkLayout"
   put "dark:" && pDark & "," && pWidth && "wide," into tHead
   repeat for each item tSection in kSections
      try
         __Say "skGo", tSection
      catch tError
         put tSection & ":" && line 1 of tError & return after tWrong
      end try
      if __Kit("skRows") is not __RowsOf(tSection) then put tSection & return after tRows
      put controlsInSight(kWindow) into tSeen
      put __Each(tSection, controlsThatMeet(kWindow, tSeen)) after tMeet
      put wordsWithoutRoom(kWindow, tSeen) into tLines
      -- (a script in an editor can be wider than its window)
      filter lines of tLines without "field own_sample has*"
      put __Each(tSection, tLines) after tRoom
      put __Each(tSection, wordsHardToRead(kWindow, empty, tSeen)) after tHard
   end repeat
   __AssertNone tHead && "each page comes without an error", tWrong
   __AssertNone tHead && "with all of its rows", tRows
   __AssertNone tHead && "nothing lies over anything else", tMeet
   __AssertNone tHead && "the words have room", tRoom
   __AssertNone tHead && "and can be read", tHard
   __AssertNone tHead && "and nothing was changed", __Other(__Kept(), sAtFirst)
end __AssertPages

private function __Each pSection, pLines
   local tLine, tLines
   repeat for each line tLine in pLines
      if tLine is not empty then put pSection & ":" && tLine & return after tLines
   end repeat
   return tLines
end __Each

on TestEachPageInTheLight
   __AssertPages false, 900, 660
end TestEachPageInTheLight

on TestEachPageInTheDark
   __AssertPages true, 900, 660
end TestEachPageInTheDark

on TestEachPageInASmallWindow
   __AssertPages false, the minWidth of stack kWindow, the minHeight of stack kWindow
end TestEachPageInASmallWindow

on TestEachPageInAWideWindow
   __AssertPages true, 1500, 900
end TestEachPageInAWideWindow

-- As people look for them: some words, and the setting they want
on TestSearching
   local tCase, tCases, tRows, tDark
   put "font=editorFont;proxy=httpProxy;recent=numRecent;grid=gridSize;tooltip=toolTips;tool tip=toolTips;colour accent=accent;" & \
         "color backdrop=backdropColor;tab spaces=editorIndent;sdk=androidSdk;explicit variables=editorStrict;declared=editorStrict;" & \
         "line numbers=editorNumbers;update=updatesAuto;version=updatesVersion;hypercard font=hcFonts;double click control=ab_Controls;" & \
         "button width=sizeButton;player=noPlayer;dark=desktopLook" into tCases
   replace ";" with return in tCases
   repeat for each line tCase in tCases
      set the itemDelimiter to "="
      __Say "skSearch", item 1 of tCase
      put __Kit("skRows") into tRows
      TestAssert quote & item 1 of tCase & quote && "finds" && item 2 of tCase, item 2 of tCase is among the lines of tRows
      if item 2 of tCase is not among the lines of tRows then
         replace return with space in tRows
         TestDiagnostic tRows
      end if
   end repeat
   repeat for each item tDark in "false,true"
      __Dark tDark
      __Say "skSearch", "the"
      __AssertNone "what is found, dark:" && tDark & ", nothing lies over anything else", controlsThatMeet(kWindow)
      __AssertNone "what is found, dark:" && tDark & ", the words have room", wordsWithoutRoom(kWindow)
      __AssertNone "what is found, dark:" && tDark & ", and can be read", wordsHardToRead(kWindow)
   end repeat
   __AssertNone "looking for something changes nothing", __Other(__Kept(), sAtFirst)
end TestSearching

-- Other parts of the IDE, and other people's plugins, ask for a page by the
-- name that the classic window had for it
on TestThePagesByTheirClassicNames
   local tCase, tCases, tSection
   put kOldNames into tCases
   replace ";" with return in tCases
   repeat for each line tCase in tCases
      set the itemDelimiter to "="
      __Say "skGo", "profiles"
      if item 2 of tCase is "profiles" then __Say "skGo", "general"
      __Say "oxtPrefsGoSection", item 1 of tCase
      __AssertSame quote & item 1 of tCase & quote, __Kit("skSection"), item 2 of tCase
   end repeat
   set the itemDelimiter to comma
   repeat for each item tSection in kSections
      __Say "oxtPrefsGoSection", tSection
      __AssertSame tSection, __Kit("skSection"), tSection
   end repeat
   __Say "oxtPrefsGoSection", "No Such Page"
   __AssertSame "one that there is not changes nothing", __Kit("skSection"), "trouble"
end TestThePagesByTheirClassicNames

-- The IDE starts without the grid, whatever the setting is. The switch showed
-- the setting, and the first click on it did nothing
on TestTheGridIsAsItsSwitchSays
   local tOn
   repeat for each item tOn in "true,false"
      close stack kWindow
      oxtIDESetPreference "cGrid", tOn
      set the grid to not tOn
      __Open
      __Say "skGo", "appearance"
      __Settle
      TestAssert "the switch:" && tOn, the hilite of button "grid" of stack kWindow is tOn
      TestAssert "and the grid:" && tOn, the grid is tOn
   end repeat
end TestTheGridIsAsItsSwitchSays

-- The menu bar, a palette or a plugin can change a setting while this is open
on TestASettingThatIsChangedElsewhere
   __Say "skGo", "files"
   oxtIDESetPreference "cNumRecent", 17
   __Settle
   __AssertSame "a number", __Field("numRecent"), "17"
   TestAssert "which can be put back", __Kit("tkVisible", "numRecent_back")
   __Say "skGo", "appearance"
   set the grid to true
   oxtIDESetPreference "cGrid", true
   __Settle
   TestAssert "a switch", the hilite of button "grid" of stack kWindow
   oxtIDEToggle "Grid"
   __Settle
   TestAssert "one in the View menu", the hilite of button "grid" of stack kWindow is oxtIDEGetPreference("cGrid") and not the grid
   __Say "skGo", "files"
   __Type "numRecent", "23"
   oxtIDESetPreference "cRecentSort", "name"
   __Settle
   __AssertSame "what is typed just then stays", __Field("numRecent"), "23"
   close stack kWindow
   __Settle
   __AssertSame "and is kept when the window closes", oxtIDEGetPreference("cNumRecent"), "23"
   oxtIDESetPreference "cNumRecent", 24
   __Settle
   TestAssert "a closed window does not open for it", kWindow is not among the lines of the openStacks
   __Open
   __AssertSame "and shows it the next time", __Field("numRecent"), "24"
end TestASettingThatIsChangedElsewhere

on TestThePlaceIsRemembered
   __Say "skGo", "editor"
   set the rect of stack kWindow to 60, 70, 60 + 800, 70 + 600
   __Settle
   close stack kWindow
   __Settle
   __AssertSame "its page", oxtIDEGetPreference("cPreferencesSection"), "editor"
   __Open
   __AssertSame "which it opens with", __Kit("skSection"), "editor"
   __AssertSame "and its size", the width of stack kWindow & comma & the height of stack kWindow, "800,600"
   close stack kWindow
   -- (as when the IDE starts again)
   lock messages
   delete stack kWindow
   unlock messages
   oxtIDESetPreference "cPreferencesSection", "no such page"
   __Open
   __AssertSame "a page that is not there any more", __Kit("skSection"), "general"
end TestThePlaceIsRemembered

-- The color of the IDE: a menu, or the IDE's own chooser with a swatch for
-- each color where there is one (the stack oxtIDEColorChooser)
on TestTheColorOfTheIDE
   local tGroup, tMenu, tWas
   put oxtIDELookAccent() into tWas
   oxtIDESetLookAccent "Default"
   __Say "skGo", "appearance"
   __Settle
   if there is a stack "oxtIDEColorChooser" then
      TestAssert "swatches, and no menu", there is a button "pick_Teal" of group "lookChooser" of stack kWindow and there is no button "accent" of stack kWindow
      TestAssert "nothing to put back", not __Kit("tkVisible", "accent_back")
      send "mouseUp 1" to button "pick_Teal" of group "lookChooser" of stack kWindow
      __Settle
      __AssertSame "a click on one chooses it", oxtIDELookAccent(), "Teal"
      put the long id of group "lookChooser" of stack kWindow into tGroup
      __AssertSame "the ring is round it", the loc of graphic "ring" of tGroup, the loc of graphic "swatch_Teal" of tGroup
      TestAssert "and the window is drawn in it", oxtIDELookAccentColor("indigo") is in the fillGradient["ramp"] of graphic "sk_tile" of stack kWindow
   else
      put the long id of button "accent" of stack kWindow into tMenu
      __AssertSame "a menu, which says what it is", the label of tMenu, "Default"
      TestAssert "nothing to put back", not __Kit("tkVisible", "accent_back")
      set the menuHistory of tMenu to itemOffset("Teal", oxtIDELookAccents())
      __Settle
      __AssertSame "the one that is picked is the color", oxtIDELookAccent(), "Teal"
   end if
   TestAssert "it can be put back", __Kit("tkVisible", "accent_back")
   send "mouseUp" to button "accent_back" of stack kWindow
   __Settle
   __AssertSame "and is", oxtIDELookAccent(), "Default"
   oxtIDESetLookAccent "Rose"
   __Settle
   TestAssert "one that is chosen elsewhere can be put back too", __Kit("tkVisible", "accent_back")
   oxtIDESetLookAccent tWas
end TestTheColorOfTheIDE

-- The colors that are in the words of a field, one a line
private function __Colors pObj
   local tRuns, tLine, tRun, tColor, tColors
   put the styledText of pObj into tRuns
   repeat for each element tLine in tRuns
      repeat for each element tRun in tLine["runs"]
         put tRun["style"]["textColor"] into tColor
         if tColor is not empty and word 1 to -1 of tRun["text"] is not empty then put true into tColors[tColor]
      end repeat
   end repeat
   return the keys of tColors
end __Colors

on TestTheSampleOfTheEditor
   local tObj, tColor, tBack, tFont, tCase, tHigh, tHard
   __Say "skGo", "editor"
   put the long id of field "own_sample" of stack kWindow into tObj
   __AssertSame "it is the sample", the number of lines of the text of tObj, the number of lines of __Settings("psSample")
   TestDiagnostic the number of lines of __Colors(tObj) && "colors"
   TestAssert "its words have their colors", the number of lines of __Colors(tObj) >= 4
   repeat for each line tCase in "Default,16" & return & "Courier,18" & return & "Default,13"
      get __Settings("psSet", "editorFont", item 1 of tCase)
      get __Settings("psSet", "editorSize", item 2 of tCase)
      __Say "skRefresh"
      put item 1 of tCase into tFont
      if tFont is "Default" then put oxtIDEGetPreference("cScriptEditor,editor,font") into tFont
      __AssertSame "in the editor's font and size:" && tCase, the textFont of tObj & comma & the textSize of tObj, tFont & comma & item 2 of tCase
   end repeat
   repeat for each line tCase in "255,255,255" & return & "30,30,30" & return & "250,240,200"
      get __Settings("psSet", "editorBack", tCase)
      __Say "skRefresh"
      __AssertSame "on its background:" && tCase, the backgroundColor of graphic "own_sample_bg" of stack kWindow, tCase
      TestAssert "where other words can be read:" && tCase, contrastOf(the textColor of tObj, tCase) >= 7
   end repeat
   get __Settings("psSet", "editorBack", empty)
   -- a theme with colors of its own, on its background
   repeat for each item tCase in "Light,Dark"
      get __Settings("psSet", "editorTheme", tCase)
      __Say "skRefresh"
      put the backgroundColor of graphic "own_sample_bg" of stack kWindow into tBack
      put empty into tHard
      repeat for each line tColor in __Colors(tObj)
         if contrastOf(tColor, tBack) < 3 then put tColor && "on" && tBack & return after tHard
      end repeat
      __AssertNone "the theme" && tCase & ": its colors can be read", tHard
   end repeat
   TestAssert "there is a frame round it", the lineSize of graphic "own_sample_bg" of stack kWindow is 1 and the blendLevel of graphic "own_sample_bg" of stack kWindow is 0
end TestTheSampleOfTheEditor

-- The colors of the user's own are in a file, which is put back after this
on TestTheColorsOfTheEditor
   local tObj, tFile, tFolder, tThere, tWas, tCase, tNumber, tBack, tHard, tLine, tColors, tStyled, tDark
   -- (on Linux the file's name begins with that of the folder it should be in)
   put specialFolderPath("home") & "/.runrev/xtalk" into tFolder
   if the platform is "MacOS" then put specialFolderPath("Preferences") & "/xtalk/Preferences/" into tFolder
   if the platform is "Win32" then put specialFolderPath(0x001a) & "/xtalk/Preferences/" into tFolder
   repeat for each line tLine in __Files(tFolder)
      put true into tThere[tLine]
      put url ("binfile:" & tFolder & "/" & tLine) into tWas[tLine]
   end repeat
   try
      __Say "skGo", "editor"
      put the long id of field "own_parts" of stack kWindow into tObj
      put __Settings("psColors") into tColors
      __AssertSame "a line for each part of a script", the number of lines of the text of tObj, the number of lines of tColors
      __AssertSame "the first is chosen", the hilitedLines of tObj & return & __Field("own_part"), 1 & return & line 1 of the text of tObj
      repeat for each item tDark in "255;255;255,30;30;30"
         replace ";" with comma in tDark
         get __Settings("psSet", "editorBack", tDark)
         __Say "skRefresh"
         put the backgroundColor of graphic "own_parts_bg" of stack kWindow into tBack
         if tBack is empty then put the backgroundColor of tObj into tBack
         put the styledText of tObj into tStyled
         put 0 into tHard
         repeat with tNumber = 1 to the number of lines of the text of tObj
            if contrastOf(tStyled[tNumber]["runs"][1]["style"]["textColor"], tBack) < 3 then add 1 to tHard
         end repeat
         TestDiagnostic "an editor on" && tDark & ": the list is on" && tBack & "," && tHard && "of" && the number of lines of the text of tObj && "are hard to read"
         TestAssert "the names can be read, for an editor on" && tDark, tHard <= 2
      end repeat
      __Say "tkAction", "own_parts", 3
      __AssertSame "another part", __Field("own_part"), line 3 of the text of tObj
      set the itemDelimiter to "|"
      __AssertSame "with its color", the backgroundColor of graphic "own_swatch_bg" of stack kWindow, item 2 of line 3 of tColors
      set the itemDelimiter to comma
      get __Settings("psSetColor", 3, "1,200,3")
      __Say "skRefresh"
      __AssertSame "another color for it", the backgroundColor of graphic "own_swatch_bg" of stack kWindow, "1,200,3"
      put the styledText of tObj into tStyled
      __AssertSame "in the list too", tStyled[3]["runs"][1]["style"]["textColor"], "1,200,3"
      __AssertSame "the editor shows them now", __Kit("tkChosen", "editorTheme"), "Your own colors"
      __Say "tkAction", "own_first"
      TestAssert "the button puts them back", the backgroundColor of graphic "own_swatch_bg" of stack kWindow is not "1,200,3"
      __AssertSame "with nothing to say", __Field("editorColors_h") is not empty, true
   catch tCase
      TestAssert "it runs through:" && line 1 of tCase, false
   end try
   repeat for each line tLine in __Files(tFolder)
      if tThere[tLine] is true then
         put tWas[tLine] into url ("binfile:" & tFolder & "/" & tLine)
      else
         delete file (tFolder & "/" & tLine)
      end if
   end repeat
end TestTheColorsOfTheEditor

private function __Files pFolder
   local tFiles
   if there is a folder pFolder then
      put files(pFolder) into tFiles
      filter lines of tFiles without empty
   end if
   return tFiles
end __Files

on TestEverythingThatIsKept
   local tObj, tAll
   __Say "skGo", "trouble"
   put the long id of field "own_values" of stack kWindow into tObj
   put the number of lines of the text of tObj into tAll
   TestAssert "the names and what they are", tAll > 50 and the text of tObj is __Settings("psAll")
   __Type "own_find", "cNumRecent"
   __AssertSame "some of them", the number of lines of the text of tObj, 1
   TestAssert "the one that was looked for", word 1 of the text of tObj is "cNumRecent"
   oxtIDESetPreference "cNumRecent", 19
   __Settle
   TestAssert "as it is now", the text of tObj contains "19"
   __Type "own_find", empty
   TestAssert "and all of them again", the number of lines of the text of tObj >= tAll
end TestEverythingThatIsKept

on TestWhatTheButtonsSay
   set the IDESingleLineMessageHistory of stack "revPreferences" to "put 1"
   __Say "skGo", "general"
   answerQuestionsWith "Cancel"
   __Say "skDo", "clearHistory"
   TestAssert "a button that cannot be taken back asks first", questionAsked("heading") is not empty and the IDESingleLineMessageHistory of stack "revPreferences" is "put 1"
   answerQuestionsWith line -1 of questionAsked("buttons")
   __Say "skDo", "clearHistory"
   TestAssert "what was done stands in the row", __Field("clearHistory_h") is not empty and the IDESingleLineMessageHistory of stack "revPreferences" is empty
   __AssertNone "and has room there", wordsWithoutRoom(kWindow)
end TestWhatTheButtonsSay

on TestResetAll
   __Say "skGo", "files"
   oxtIDESetPreference "cNumRecent", 17
   oxtIDESetPreference "cShowAudioclips", false
   __Settle
   answerQuestionsWith "Cancel"
   __Say "skDo", "resetAll"
   TestAssert "it asks first", questionAsked("heading") is not empty and "Cancel" is among the lines of questionAsked("buttons")
   __AssertSame "and can be left at that", __Field("numRecent") & comma & oxtIDEGetPreference("cShowAudioclips"), "17,false"
   answerQuestionsWith line -1 of questionAsked("buttons")
   __Say "skDo", "resetAll"
   __Settle
   __AssertSame "then all of them are what they were in the beginning", __Field("numRecent") & comma & oxtIDEGetPreference("cShowAudioclips"), "30,true"
   __AssertSame "the page is still there", __Kit("skSection"), "files"
   __AssertSame "nothing on it can be put back", __Kit("skChanged"), empty
   TestAssert "nor is there a button for that", not __Kit("tkVisible", "sk_back")
   TestAssert "and it says that the IDE should start again", __Kit("tkVisible", "sk_restart")
end TestResetAll

-- Something in the IDE can fail when a setting is changed. The window says
-- so, and goes on.
on TestAnErrorWhileASettingIsChanged
   create invisible stack "TestPreferencesFails"
   set the script of stack "TestPreferencesFails" to quotedScript("on oxtIDESetPreference pName, pValue" & return & \
         "if pName is 'cNumRecent' then throw 'the disk is full'" & return & "pass oxtIDESetPreference" & return & "end oxtIDESetPreference")
   insert the script of stack "TestPreferencesFails" into front
   __Say "skGo", "files"
   __Type "numRecent", "18"
   __Say "skKeep"
   remove the script of stack "TestPreferencesFails" from front
   lock messages
   delete stack "TestPreferencesFails"
   unlock messages
   TestAssert "the row says it", __Kit("skWrong", "numRecent") contains "the disk is full" and __Field("numRecent_h") contains "the disk is full"
   __AssertSame "and shows what is kept", __Field("numRecent"), oxtIDEGetPreference("cNumRecent")
   __Type "numRecent", "18"
   __Say "skKeep"
   __AssertSame "the next one works", oxtIDEGetPreference("cNumRecent"), "18"
end TestAnErrorWhileASettingIsChanged
