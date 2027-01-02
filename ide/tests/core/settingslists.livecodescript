script "CoreSettingsLists"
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

-- OXT-Beyond: what revSettingsKit has for windows that work with files and
-- for what comes and goes: lists with buttons below them, files dropped on
-- a list or a path, check marks in the sidebar, and other rows while the
-- window is open.

constant kKit = "revSettingsKit"
constant kStack = "TestSettingsLists"
constant kDots = 8230

local sLoaded, sTools, sFolder

on TestSetup
   local tPath, tStack
   put the mainStacks into sLoaded
   put the long id of stack (item 1 to -3 of the filename of this me & "/_toolwindows.livecodescript") into sTools
   insert the script of sTools into back
   put revEnvironmentToolsetPath() & "/palettes/" into tPath
   repeat for each item tStack in "learn/revlearnkit,toolkit/revtoolkit,toolkit/revsettingskit"
      get the number of cards of stack (tPath & tStack & ".livecodescript")
   end repeat
   -- (a folder with a file of each kind)
   put the tempName into sFolder
   create folder sFolder
   create folder (sFolder & "/a folder")
   repeat for each item tStack in "app.ico,app.png,notes.txt"
      put tStack into url ("file:" & sFolder & "/" & tStack)
   end repeat
   create invisible stack kStack
   set the script of stack kStack to quotedScript(__Script())
   set the behavior of stack kStack to the long id of stack kKit
   __Begin
   __Say "skTake", __Window(), "files"
   __Say "tkOpen", "100,100,960,740", 860, 640, 720, 480
   __Say "skRefresh"
   set the uTold of stack kStack to empty
end TestSetup

on TestTeardown
   local tStack, tFile
   set the dragData["files"] to empty
   remove the script of sTools from back
   repeat for each item tStack in kStack & ",revSettingsKit,revToolKit,revLearnKit,TestToolWindows"
      if tStack is among the lines of the mainStacks and tStack is not among the lines of sLoaded then
         lock messages
         delete stack tStack
         unlock messages
      end if
   end repeat
   repeat for each line tFile in files(sFolder)
      delete file (sFolder & "/" & tFile)
   end repeat
   delete folder (sFolder & "/a folder")
   delete folder sFolder
end TestTeardown

private command __Begin
   local tValues
   put "Zoo.oxtstack" & tab & "The main stack" & return & "parts/Birds.oxtstack" & return & \
         "parts/Fish.oxtstack" & tab & "Not found" & tab & "bad" & return & "parts/Snakes.oxtstack" into tValues["fi"]
   put "../pictures/app.ico" into tValues["ic"]
   put "/some/where" into tValues["fo"]
   put "1001" into tValues["ch"]
   put empty into tValues["few"]
   put true into tValues["on"]
   put false into tValues["win"]
   put true into tValues["mac"]
   put "words" into tValues["te"]
   set the customKeys["uValue"] of stack kStack to empty
   set the customProperties["uValue"] of stack kStack to tValues
end __Begin

-- The window. Its row "about" is about the line that is chosen in the list,
-- and its first line cannot be taken away.
private function __Script
   return "function skGet pKey" & return & \
         "if pKey is 'about' then" & return & \
         "if skChosen('fi') is empty then return 'Nothing is chosen'" & return & \
         "return 'Chosen:' && skChosen('fi')" & return & \
         "end if" & return & \
         "if pKey is 'fi_del' then return 1 is not among the items of skChosen('fi')" & return & \
         "return the uValue[pKey] of me" & return & \
         "end skGet" & return & \
         "function skDefault pKey" & return & \
         "return empty" & return & \
         "end skDefault" & return & \
         "function skSet pKey, pValue" & return & \
         "set the uTold of me to the uTold of me & pKey & '=' & pValue & return" & return & \
         "set the uValue[pKey] of me to pValue" & return & \
         "end skSet" & return & \
         "command skDo pKey" & return & \
         "set the uTold of me to the uTold of me & 'do' && pKey & return" & return & \
         "end skDo" & return & \
         "on skDropped pKey, pFiles" & return & \
         "replace return with '+' in pFiles" & return & \
         "set the uTold of me to the uTold of me & 'dropped' && pKey && pFiles & return" & return & \
         "end skDropped" & return & \
         "on skPicked pKey, pLines" & return & \
         "set the uTold of me to the uTold of me & 'picked' && pKey && pLines & return" & return & \
         "end skPicked" & return & \
         "on skOpen pKey, pLine" & return & \
         "set the uTold of me to the uTold of me & 'open' && pKey && pLine & return" & return & \
         "end skOpen"
end __Script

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
   local tWindow
   put "Zoo" into tWindow["title"]
   put "Of a test" into tWindow["text"]
   put "settings" into tWindow["icon"]
   put "Search" into tWindow["hint"]
   put "files" & return & "win" & return & "mac" into tWindow["sections"]
   put "foot" into tWindow["foot"]
   put "button" into tWindow["row"]["foot"]["kind"]
   put "Build" into tWindow["row"]["foot"]["button"]
   put "primary" into tWindow["row"]["foot"]["style"]
   put "Files" into tWindow["section"]["files"]["label"]
   put "What goes with it" into tWindow["section"]["files"]["text"]
   put "folder" into tWindow["section"]["files"]["icon"]
   put "one" & return & "two" into tWindow["section"]["files"]["cards"]
   put "Windows" into tWindow["section"]["win"]["label"]
   put "file" into tWindow["section"]["win"]["icon"]
   put "win" into tWindow["section"]["win"]["mark"]
   put "three" into tWindow["section"]["win"]["cards"]
   put "Mac" into tWindow["section"]["mac"]["label"]
   put "file" into tWindow["section"]["mac"]["icon"]
   put "mac" into tWindow["section"]["mac"]["mark"]
   put "four" into tWindow["section"]["mac"]["cards"]
   put "Stack Files" into tWindow["card"]["one"]["title"]
   __Row tWindow, "one", "on", "switch", "Take files along", "The list needs it."
   __Row tWindow, "one", "fi", "list", "These files", "They go into its folder.", \
         "many=true;note=110;drop=true;needs=on;delete=fi_del;hint=Drop files here, or add them below.;buttons=fi_add|Add Files|plus" & return & \
         "fi_folder|Add Folder|folder-open" & return & "fi_del|Remove|x|chosen"
   __Row tWindow, "one", "about", "words", "About it"
   __Row tWindow, "two", "ic", "path", "An icon", "A file.", "ask=file;types=Icons|ico,icns|" & return & "Pictures|png|;folder=" & sFolder
   __Row tWindow, "two", "fo", "path", "A folder", "Of something.", "ask=folder"
   __Row tWindow, "two", "ch", "path", "One of its own", "The window asks.", "ask=own"
   __Row tWindow, "two", "few", "list", "A plain list", empty, "least=2;most=4;hint=Nothing yet"
   __Row tWindow, "two", "te", "text", "A text", empty
   __Row tWindow, "three", "win", "switch", "Build for it", empty
   __Row tWindow, "four", "mac", "switch", "Build for that", empty
   return tWindow
end __Window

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

private command __Value pKey, pValue
   set the uValue[pKey] of stack kStack to pValue
   __Say "skRefresh"
end __Value

private function __Field pName
   return the text of field pName of stack kStack
end __Field

private function __Shown pName
   return __Kit("tkVisible", pName) is true
end __Shown

private function __On pButton
   return the enabled of button pButton of stack kStack
end __On

private function __Inside pRect, pOther
   return item 1 to 2 of pRect is within pOther and item 3 to 4 of pRect is within pOther
end __Inside

-- As a click on lines of a list does it
private command __Choose pName, pLines
   set the defaultStack to kStack
   set the hilitedLines of field pName of stack kStack to pLines
   send "selectionChanged" to field pName of stack kStack
end __Choose

private command __Click pName
   local tObj
   set the defaultStack to kStack
   put the long id of button pName of stack kStack into tObj
   if the style of tObj is "checkbox" then
      set the hilite of tObj to not the hilite of tObj
   end if
   send "mouseUp" to tObj
end __Click

-- Files over a field, and dropped there
private command __Drag pMessage, pField, pFiles
   set the defaultStack to kStack
   set the dragData["files"] to pFiles
   dispatch pMessage to field pField of stack kStack
end __Drag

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

private function __ManyLines pCount
   local tNumber, tLines
   repeat with tNumber = 1 to pCount
      put "File number" && tNumber & return after tLines
   end repeat
   delete the last char of tLines
   return tLines
end __ManyLines

on TestAListShowsItsLines
   local tObj, tHeight
   put the long id of field "fi" of stack kStack into tObj
   __AssertSame "its lines, with their notes", the text of tObj, "Zoo.oxtstack" & tab & "The main stack" & return & "parts/Birds.oxtstack" & return & \
         "parts/Fish.oxtstack" & tab & "Not found" & return & "parts/Snakes.oxtstack"
   TestAssert "a note is at the right", item 1 of the tabStops of tObj > the width of tObj - 150 and item 1 of the tabStops of tObj < the width of tObj - 100
   __AssertSame "a note is in soft words", the textColor of word 2 of line 1 of tObj, __Kit("lkAccentInk", __Kit("lkColor", "muted"))
   __AssertSame "one that warns is in its color", the textColor of word -1 of line 3 of tObj, __Kit("lkAccentInk", __Kit("lkColor", "bad"))
   TestAssert "the words before it are not", the textColor of word 1 of line 3 of tObj is empty
   TestAssert "the list is as high as its lines", the height of graphic "fi_bg" of stack kStack > 4 * 22 and the height of graphic "fi_bg" of stack kStack < 6 * 22
   TestAssert "and does not scroll", not the visible of graphic "fi_thumb" of stack kStack
   TestAssert "it says nothing of being empty", not __Shown("fi_none")
   TestAssert "an empty one does", __Shown("few_none") and __Field("few_none") is "Nothing yet"
   put the height of graphic "few_bg" of stack kStack into tHeight
   TestAssert "and is as high as it has to be at the least", tHeight >= 2 * 22 and tHeight < 4 * 22
   __Value "few", __ManyLines(3)
   TestAssert "with lines it is higher", the height of graphic "few_bg" of stack kStack is tHeight + 22 and not __Shown("few_none")
   TestAssert "what is below goes down", the top of field "te_l" of stack kStack > the bottom of graphic "few_bg" of stack kStack
   __Value "few", __ManyLines(30)
   TestAssert "but not higher than it may be", the height of graphic "few_bg" of stack kStack is tHeight + 2 * 22
   __Say "skGo", "files", "few"
   __Say "skRefresh"
   TestAssert "then it scrolls by itself", the visible of graphic "few_thumb" of stack kStack
   __Value "few", empty
   TestAssert "empty again it says so", __Shown("few_none") and the height of graphic "few_bg" of stack kStack is tHeight
   __AssertSame "looking changes nothing", __Told(), empty
end TestAListShowsItsLines

on TestALongPathIsCutAtItsBeginning
   local tLong, tShown, tObj, tWide
   put "pictures/of/animals/that/live/in/houses/and/in/gardens/and/nowhere/else/in/the/world/A Cat.png" into tLong
   __Value "fi", tLong & tab & "Not found" & tab & "bad" & return & "b.txt"
   put the long id of field "fi" of stack kStack into tObj
   set the itemDelimiter to tab
   put item 1 of line 1 of the text of tObj into tShown
   TestAssert "its end is there", tShown ends with "A Cat.png" and tShown is not tLong
   TestAssert "after three points", codepointToNum(char 1 of tShown) is kDots and tLong ends with (char 2 to -1 of tShown)
   TestAssert "the note stays in its column", item 2 of line 1 of the text of tObj is "Not found" and \
         item 1 of measureText(tShown, tObj, "size") < item 1 of the tabStops of tObj
   __AssertSame "a short one is whole", line 2 of the text of tObj, "b.txt"
   put the number of chars of tShown into tWide
   set the rect of stack kStack to 100, 100, 840, 740
   __Say "tkLayout"
   put the number of chars of item 1 of line 1 of the text of tObj into tShown
   TestAssert "a lower width shows less of it", tShown < tWide and the textColor of word -1 of line 1 of tObj is not empty
   set the rect of stack kStack to 100, 100, 960, 740
   __Say "tkLayout"
   __AssertSame "and the first one as much as before", the number of chars of item 1 of line 1 of the text of tObj, tWide
   __AssertSame "the kit's function alone", __Kit("tkFitEnd", "abc", 200, tObj), "abc"
   __AssertSame "with no room at all", __Kit("tkFitEnd", "abcdefghij", 3, tObj), numToCodepoint(kDots)
end TestALongPathIsCutAtItsBeginning

on TestChoosingLines
   __AssertSame "nothing is chosen at first", __Kit("skChosen", "fi"), empty
   __AssertSame "and the rows know it", __Field("about"), "Nothing is chosen"
   TestAssert "the button for what is chosen is off", not __On("fi_del")
   TestAssert "the others are on", __On("fi_add") and __On("fi_folder")
   __Choose "fi", "2"
   __AssertSame "the window is told", __Told(), "picked fi 2"
   __AssertSame "which one", __Kit("skChosen", "fi"), "2"
   __AssertSame "and the rows below are about it", __Field("about"), "Chosen: 2"
   TestAssert "the button is on", __On("fi_del")
   __Choose "fi", "2,3,4"
   __AssertSame "several", __Kit("skChosen", "fi"), "2,3,4"
   __Choose "fi", "1,2"
   TestAssert "the window can have a button that is off", not __On("fi_del")
   __Choose "fi", empty
   TestAssert "nothing chosen again", not __On("fi_del") and __Field("about") is "Nothing is chosen"
   get __Told()
   __Say "skChoose", "fi", "3"
   __AssertSame "the window can choose", __Told(), "picked fi 3"
   __AssertSame "and it is as if it was clicked", the hilitedLines of field "fi" of stack kStack & __Field("about"), "3Chosen: 3"
   send "mouseDoubleUp 1" to field "fi" of stack kStack
   __AssertSame "a double click where there is no line opens nothing", __Told(), empty
   send "returnKey" to field "fi" of stack kStack
   __AssertSame "Return opens the one that is chosen", __Told(), "open fi 3"
end TestChoosingLines

on TestTheButtonsBelow
   local tRight, tTop
   __Click "fi_add"
   __AssertSame "the window does it", __Told(), "do fi_add"
   __Choose "fi", "4"
   get __Told()
   __Click "fi_del"
   __AssertSame "with what is chosen too", __Told(), "do fi_del"
   put the top of button "fi_add" of stack kStack into tTop
   TestAssert "they are below the list", tTop > the bottom of graphic "fi_bg" of stack kStack
   put the right of graphic "fi_bg" of stack kStack into tRight
   TestAssert "the one for what is chosen is at the right", the right of button "fi_del" of stack kStack is tRight and the top of button "fi_del" of stack kStack is tTop
   TestAssert "the others at the left", the left of button "fi_add" of stack kStack is the left of graphic "fi_bg" of stack kStack \
         and the left of button "fi_folder" of stack kStack > the right of button "fi_add" of stack kStack
   TestAssert "and the next row is below them", the top of field "about_l" of stack kStack > the bottom of button "fi_add" of stack kStack
end TestTheButtonsBelow

on TestTheDeleteKey
   set the defaultStack to kStack
   __Choose "fi", "2"
   get __Told()
   send "deleteKey" to field "fi" of stack kStack
   __AssertSame "it is the button", __Told(), "do fi_del"
   send "backspaceKey" to field "fi" of stack kStack
   __AssertSame "so is the one that goes back", __Told(), "do fi_del"
   __Choose "fi", "1"
   get __Told()
   send "deleteKey" to field "fi" of stack kStack
   __AssertSame "not when the button is off", __Told(), empty
   __Value "few", "a" & return & "b"
   __Choose "few", "1"
   get __Told()
   send "deleteKey" to field "few" of stack kStack
   __AssertSame "nor in a list that has none for it", __Told(), empty
end TestTheDeleteKey

on TestWhatIsChosenStaysChosen
   local tLines
   put the uValue["fi"] of stack kStack into tLines
   __Choose "fi", "2,4"
   __Value "fi", "first.txt" & return & tLines
   __AssertSame "the same lines, further down", __Kit("skChosen", "fi") & "/" & the hilitedLines of field "fi" of stack kStack, "3,5/3,5"
   __AssertSame "and the rows below know it", __Field("about"), "Chosen: 3,5"
   delete line 3 of tLines
   delete line 2 of tLines
   __Value "fi", tLines
   __AssertSame "one that is gone is not", __Kit("skChosen", "fi"), "2"
   __Value "fi", "Zoo.oxtstack"
   __AssertSame "nor is another in its place", __Kit("skChosen", "fi") & the hilitedLines of field "fi" of stack kStack, empty
   __Value "fi", empty
   TestAssert "and an empty list has none", __Kit("skChosen", "fi") is empty and the hilitedLines of field "fi" of stack kStack is empty
   -- (two that differ in a capital only are two files)
   __Value "fi", "a.txt" & return & "A.txt"
   __Choose "fi", "2"
   __Value "fi", "b.txt" & return & "a.txt" & return & "A.txt"
   __AssertSame "the one it was, not the other", __Kit("skChosen", "fi"), "3"
end TestWhatIsChosenStaysChosen

on TestFilesDroppedOnAList
   local tFiles, tEdge, tLine
   put sFolder & "/app.ico" & return & sFolder & "/a folder" into tFiles
   put the foregroundColor of graphic "fi_bg" of stack kStack into tEdge
   __Drag "dragEnter", "fi", tFiles
   __AssertSame "the list takes them", the dragAction, "copy"
   TestAssert "and is lit", the foregroundColor of graphic "fi_bg" of stack kStack is __Kit("tkAccent") and the lineSize of graphic "fi_bg" of stack kStack is 2
   __Drag "dragMove", "fi", tFiles
   __AssertSame "while they move too", the dragAction, "copy"
   __Drag "dragLeave", "fi", tFiles
   TestAssert "and not when they have gone", the foregroundColor of graphic "fi_bg" of stack kStack is tEdge and the lineSize of graphic "fi_bg" of stack kStack is 1
   __AssertSame "nothing was dropped yet", __Told(), empty
   __Drag "dragEnter", "fi", tFiles
   __Drag "dragDrop", "fi", tFiles
   put tFiles into tLine
   replace return with "+" in tLine
   __AssertSame "the window gets them", __Told(), "dropped fi" && tLine
   TestAssert "and the light is out", the lineSize of graphic "fi_bg" of stack kStack is 1
   -- an empty one, over its words
   __Value "fi", empty
   __Drag "dragEnter", "fi_none", tFiles
   TestAssert "over the words of an empty list it is lit too", the lineSize of graphic "fi_bg" of stack kStack is 2
   __Drag "dragDrop", "fi_none", sFolder & "/notes.txt"
   __AssertSame "and gets them", __Told(), "dropped fi" && sFolder & "/notes.txt"
   -- not every list, and not every time
   set the dragAction to "none"
   __Drag "dragEnter", "few_none", tFiles
   __Drag "dragDrop", "few", tFiles
   TestAssert "a list that is not for files takes none", __Told() is empty and the lineSize of graphic "few_bg" of stack kStack is 1 and the dragAction is "none"
   __Click "on"
   get __Told()
   __Drag "dragEnter", "fi", tFiles
   __Drag "dragDrop", "fi", tFiles
   TestAssert "nor does one that is off", __Told() is empty and the lineSize of graphic "fi_bg" of stack kStack is 1 and the dragAction is "none"
   __Click "on"
   get __Told()
   __Drag "dragEnter", "fi", empty
   TestAssert "what is no file is not taken", the lineSize of graphic "fi_bg" of stack kStack is 1 and the dragAction is "none"
end TestFilesDroppedOnAList

on TestAFileDroppedOnAPath
   __Drag "dragEnter", "ic", sFolder & "/app.png"
   TestAssert "the field is lit", the lineSize of graphic "ic_bg" of stack kStack is 2
   __Drag "dragDrop", "ic", sFolder & "/app.png" & return & sFolder & "/notes.txt"
   __AssertSame "the first of them is the path", __Told(), "ic=" & sFolder & "/app.png"
   __AssertSame "and is shown", __Field("ic"), sFolder & "/app.png"
   TestAssert "the light is out", the lineSize of graphic "ic_bg" of stack kStack is 1
   __Drag "dragDrop", "ic", sFolder & "/notes.txt"
   __AssertSame "one of another kind is not taken", __Told(), empty
   __AssertSame "and the row says what it takes", __Field("ic_h"), "That takes a file whose name ends in .ico, .icns or .png."
   __AssertSame "what is wrong is known", __Kit("skWrong", "ic"), __Field("ic_h")
   __Drag "dragDrop", "ic", sFolder & "/a folder"
   __AssertSame "nor a folder", __Told() & __Field("ic_h"), "That takes a file."
   __Drag "dragDrop", "ic", sFolder & "/app.ico"
   __AssertSame "the next one is", __Told(), "ic=" & sFolder & "/app.ico"
   __AssertSame "and the explanation is back", __Field("ic_h"), "A file."
   __Drag "dragDrop", "fo", sFolder & "/app.ico"
   __AssertSame "where a folder is wanted a file is not", __Told() & __Kit("skWrong", "fo"), "That takes a folder."
   __Drag "dragDrop", "fo", sFolder & "/a folder"
   __AssertSame "and a folder is", __Told(), "fo=" & sFolder & "/a folder"
   __Drag "dragDrop", "ch", sFolder & "/app.ico"
   TestAssert "what the window asks for itself takes none", __Told() is empty
   __Drag "dragEnter", "te", sFolder & "/app.ico"
   TestAssert "nor does a text", the lineSize of graphic "te_bg" of stack kStack is 1
end TestAFileDroppedOnAPath

on TestWherePathsBegin
   __AssertSame "a path from the row's folder", __Kit("skWholePath", "ic", "../pictures/app.ico"), sFolder & "/../pictures/app.ico"
   __AssertSame "with none the folder itself", __Kit("skWholePath", "ic", empty), sFolder & "/"
   __AssertSame "a whole one is left", __Kit("skWholePath", "ic", "/a/b.ico"), "/a/b.ico"
   __AssertSame "one of Windows too", __Kit("skWholePath", "ic", "C:/a/b.ico"), "C:/a/b.ico"
   __AssertSame "and one of a network", __Kit("skWholePath", "ic", "\\\\server\\b.ico"), "\\\\server\\b.ico"
   __AssertSame "a row without one has what it has", __Kit("skWholePath", "fo", "a/b"), "a/b"
   __Click "ch_choose"
   __AssertSame "the window asks for its own", __Told(), "do ch"
end TestWherePathsBegin

on TestAListThatIsOff
   __Choose "fi", "2,3"
   __Click "on"
   TestAssert "its buttons are off", not __On("fi_add") and not __On("fi_folder") and not __On("fi_del")
   TestAssert "it is paler", the blendLevel of field "fi" of stack kStack > 0 and the blendLevel of graphic "fi_bg" of stack kStack > 0
   TestAssert "no line can be chosen", not the listBehavior of field "fi" of stack kStack and the hilitedLines of field "fi" of stack kStack is empty
   TestAssert "the keyboard goes past it", __Kit("tkCanFocus", "fi") is false
   __AssertSame "what was chosen is known", __Kit("skChosen", "fi"), "2,3"
   __Click "on"
   TestAssert "its buttons are on again", __On("fi_add") and __On("fi_folder") and __On("fi_del")
   TestAssert "so is the list", the blendLevel of field "fi" of stack kStack is 0 and the listBehavior of field "fi" of stack kStack and __Kit("tkCanFocus", "fi") is true
   __AssertSame "with what was chosen", the hilitedLines of field "fi" of stack kStack, "2,3"
end TestAListThatIsOff

on TestTheTabKeysWay
   local tOrder
   put __Kit("skOrder") into tOrder
   replace return with comma in tOrder
   TestAssert "the list, then its buttons from the left", tOrder contains ",on,on_back,fi,fi_none,fi_add,fi_folder,fi_del,"
   TestAssert "the field of a path before its button", tOrder contains ",ic,ic_choose,"
end TestTheTabKeysWay

on TestCheckMarksInTheSidebar
   local tObj
   TestAssert "the one that is on has its mark", the visible of image "nav_mac_tick" of stack kStack and the text of image "nav_mac_tick" of stack kStack is not empty
   TestAssert "the one that is off has none", not the visible of image "nav_win_tick" of stack kStack
   TestAssert "one without a mark never has", not the visible of image "nav_files_tick" of stack kStack
   __Say "skGo", "win"
   __Click "win"
   TestAssert "it comes with the change", the visible of image "nav_win_tick" of stack kStack
   __Click "win"
   TestAssert "and goes", not the visible of image "nav_win_tick" of stack kStack
   put the long id of image "nav_mac_tick" of stack kStack into tObj
   TestAssert "it is inside its button", __Inside(the rect of tObj, the rect of button "nav_mac" of stack kStack) \
         and the left of tObj > the left of button "nav_mac" of stack kStack + 120
   -- (a click on it is one on the button)
   TestAssert "and below it", the layer of tObj < the layer of button "nav_mac" of stack kStack
   __Say "skGo", "mac"
   TestAssert "in the section in front too", the visible of tObj and the blendLevel of tObj is 0
   __Click "mac"
   TestAssert "where it goes as well", not the visible of image "nav_mac_tick" of stack kStack
end TestCheckMarksInTheSidebar

on TestAButtonAtTheFoot
   TestAssert "it can be the main one", the backgroundColor of graphic "foot_bg" of stack kStack is __Kit("tkAccent")
   __Click "foot"
   __AssertSame "and does what it says", __Told(), "do foot"
end TestAButtonAtTheFoot

-- Which controls there are, without those of pRows
private function __Controls
   local tNumber, tAll
   set the defaultStack to kStack
   repeat with tNumber = 1 to the number of controls
      put the short id of control tNumber && the short name of control tNumber & return after tAll
   end repeat
   return tAll
end __Controls

on TestOtherRowsWhileItIsOpen
   local tWindow, tWas, tId, tLine, tNew, tLeft
   put __Window() into tWindow
   put __Controls() into tWas
   put the short id of field "fi" of stack kStack into tId
   __Say "skTakeAgain", tWindow
   __AssertSame "the same again changes nothing", __Controls(), tWas
   __Choose "fi", "2"
   get __Told()
   put "Other words" into tWindow["row"]["fi"]["label"]
   put "And another explanation." into tWindow["row"]["fi"]["help"]
   put "Another Card" into tWindow["card"]["one"]["title"]
   __Say "skTakeAgain", tWindow
   __AssertSame "other words come into the same controls", the short id of field "fi" of stack kStack, tId
   __AssertSame "the name", __Field("fi_l"), "Other words"
   __AssertSame "the explanation", __Field("fi_h"), "And another explanation."
   __AssertSame "the card's", __Field("sk_card1"), "Another Card"
   __AssertSame "what is chosen stays", __Kit("skChosen", "fi"), "2"
   -- a row that had no explanation, and one that has none any more
   put "Now it has one." into tWindow["row"]["about"]["help"]
   put empty into tWindow["row"]["fi"]["help"]
   __Say "skTakeAgain", tWindow
   TestAssert "an explanation that comes", __Shown("about_h") and __Field("about_h") is "Now it has one."
   TestAssert "and one that goes", not __Shown("fi_h")
   -- rows that come
   __Row tWindow, "one", "extra", "switch", "One more", "It was not there."
   __Row tWindow, "three", "later", "switch", "On another page", empty
   __Say "skTakeAgain", tWindow
   TestAssert "a row that comes is there", __Shown("extra") and __Kit("skRows") contains (return & "extra" & return)
   TestAssert "below the one before it", the top of button "extra" of stack kStack > the bottom of field "about_l" of stack kStack
   TestAssert "one of another page is made when it is seen", there is no button "later" of stack kStack
   __Click "extra"
   __AssertSame "and it works", __Told(), "extra=true"
   -- rows that go
   put __Window() into tWindow
   __Say "skTakeAgain", tWindow
   TestAssert "a row that goes is gone", there is no button "extra" of stack kStack and there is no field "extra_l" of stack kStack and "extra" is not among the lines of __Kit("skRows")
   put __Controls() into tNew
   repeat for each line tLine in tNew
      if tLine is not among the lines of tWas and not (word 2 of tLine ends with "_h") then
         put tLine & return after tLeft
      end if
   end repeat
   __AssertSame "with all it was made of", tLeft, empty
   -- a row that is of another kind now
   put "switch" into tWindow["row"]["te"]["kind"]
   __Say "skTakeAgain", tWindow
   TestAssert "one of another kind is made anew", there is a button "te" of stack kStack and there is no field "te" of stack kStack
   put "text" into tWindow["row"]["te"]["kind"]
   __Say "skTakeAgain", tWindow
   TestAssert "and back", there is no button "te" of stack kStack and __Field("te") is "words"
end TestOtherRowsWhileItIsOpen

on TestOtherCardsWhileItIsOpen
   local tWindow, tNumber, tMost
   put __Window() into tWindow
   repeat with tNumber = 1 to 6
      put return & "more" & tNumber after tWindow["section"]["files"]["cards"]
      put "Card" && tNumber into tWindow["card"]["more" & tNumber]["title"]
      __Row tWindow, "more" & tNumber, "m" & tNumber, "switch", "In card" && tNumber, empty
   end repeat
   __Say "skTakeAgain", tWindow
   __AssertSame "there are more cards than there were", __Field("sk_card8"), "Card 6"
   TestAssert "each with its panel", the visible of graphic "sk_panel8" of stack kStack
   TestAssert "behind its row", the layer of graphic "sk_panel8" of stack kStack < the layer of button "m6" of stack kStack \
         and __Inside(the rect of button "m6" of stack kStack, the rect of graphic "sk_panel8" of stack kStack)
   __Say "skTakeAgain", __Window()
   TestAssert "and those that are not needed are hidden", not the visible of graphic "sk_panel8" of stack kStack and not the visible of field "sk_card8" of stack kStack
   TestAssert "their rows are gone", there is no button "m6" of stack kStack
end TestOtherCardsWhileItIsOpen

on TestThePageStaysWhereItIs
   local tWindow, tScroll
   put __Window() into tWindow
   __Say "skReveal", "te"
   put the vScroll of group "sk_page" of stack kStack into tScroll
   TestAssert "(the page is scrolled)", tScroll > 20
   put "Another name" into tWindow["row"]["te"]["label"]
   __Say "skTakeAgain", tWindow
   __AssertSame "with other words it stays scrolled", the vScroll of group "sk_page" of stack kStack, tScroll
   __Say "skGo", "files"
   __AssertSame "the section again begins at its top", the vScroll of group "sk_page" of stack kStack, 0
end TestThePageStaysWhereItIs

on TestWhatIsTypedIsNotLost
   local tWindow
   put __Window() into tWindow
   set the defaultStack to kStack
   set the text of field "te" of stack kStack to "typed"
   dispatch "textChanged" to field "te" of stack kStack
   put "Another name" into tWindow["row"]["te"]["label"]
   __Say "skTakeAgain", tWindow
   __AssertSame "it is kept first", __Told(), "te=typed"
   __AssertSame "and is still there", __Field("te"), "typed"
   -- while something is searched for
   __Say "skSearch", "folder"
   __Row tWindow, "three", "later", "switch", "A folder on another page", empty
   __Say "skTakeAgain", tWindow
   TestAssert "a search has the row that came", "later" is among the lines of __Kit("skRows") and __Kit("skWords") is "folder"
end TestWhatIsTypedIsNotLost

on TestAnotherNameAtTheTop
   local tWindow, tId, tLong
   put __Window() into tWindow
   put the short id of field "fi" of stack kStack into tId
   put "A Stack With A Very Long Name That Nobody Would Give It" into tLong
   put tLong into tWindow["title"]
   __Say "skTakeAgain", tWindow
   TestAssert "a long name is cut", tLong begins with (word 1 to 2 of __Field("sk_name")) and the last char of __Field("sk_name") is numToCodepoint(kDots)
   TestAssert "to the room there is", the formattedWidth of field "sk_name" of stack kStack <= the width of field "sk_name" of stack kStack
   __AssertSame "and its tool tip has all of it", the toolTip of field "sk_name" of stack kStack, tLong
   put "Zoo 2" into tWindow["title"]
   put "Another line" into tWindow["text"]
   __Say "skTakeAgain", tWindow
   __AssertSame "a short one is whole", __Field("sk_name") & the toolTip of field "sk_name" of stack kStack, "Zoo 2"
   __AssertSame "with the line below", __Field("sk_line"), "Another line"
   __AssertSame "the controls are the same", the short id of field "fi" of stack kStack, tId
end TestAnotherNameAtTheTop

on TestOtherSections
   local tWindow, tId
   put __Window() into tWindow
   put the short id of field "fi" of stack kStack into tId
   put return & "web" after tWindow["sections"]
   put "Web" into tWindow["section"]["web"]["label"]
   put "file" into tWindow["section"]["web"]["icon"]
   put "five" into tWindow["section"]["web"]["cards"]
   __Row tWindow, "five", "web", "switch", "Build for the web", empty
   __Say "skTakeAgain", tWindow
   TestAssert "a section that comes", there is a button "nav_web" of stack kStack and __Shown("nav_web")
   TestAssert "the window was built again", the short id of field "fi" of stack kStack is not tId and __Field("fi") is not empty
   __Say "skGo", "web"
   TestAssert "and it can be gone to", __Shown("web") and __Kit("skSection") is "web"
   __Say "skTakeAgain", __Window()
   TestAssert "one that goes", there is no button "nav_web" of stack kStack
   __AssertSame "the first is in front then", __Kit("skSection"), "files"
   TestAssert "with its page", __Shown("fi") and not __Shown("win")
end TestOtherSections

-- Light and dark: the window is built again
on TestALookThatChanges
   local tDark
   __Choose "fi", "3"
   repeat for each item tDark in "true,false"
      __Say "lkSetDark", tDark
      __Say "tkRebuild"
      TestAssert "its lines, dark" && tDark, __Field("fi") contains "parts/Birds.oxtstack" and the number of lines of __Field("fi") is 4
      __AssertSame "the note's color, dark" && tDark, the textColor of word -1 of line 3 of field "fi" of stack kStack, __Kit("lkAccentInk", __Kit("lkColor", "bad"))
      __AssertSame "what is chosen, dark" && tDark, __Kit("skChosen", "fi") & the hilitedLines of field "fi" of stack kStack, "33"
      TestAssert "its buttons, dark" && tDark, __On("fi_del") and __On("fi_add")
      TestAssert "the check marks, dark" && tDark, the visible of image "nav_mac_tick" of stack kStack and not the visible of image "nav_win_tick" of stack kStack
      __AssertSame "words that are hard to read, dark" && tDark, wordsHardToRead(kStack), empty
      __AssertSame "words without room, dark" && tDark, wordsWithoutRoom(kStack), empty
      __AssertSame "controls over each other, dark" && tDark, controlsThatMeet(kStack), empty
   end repeat
   __Click "on"
   __Say "tkRebuild"
   TestAssert "a list that was off still is", not __On("fi_add") and not the listBehavior of field "fi" of stack kStack and the blendLevel of field "fi" of stack kStack > 0
   __AssertSame "and knows what was chosen", __Kit("skChosen", "fi"), "3"
end TestALookThatChanges

-- The wheel over a list on a page that scrolls too
on TestTheWheel
   local tList, tAt, tPage
   __Value "few", __ManyLines(30)
   __Say "skReveal", "few"
   put the long id of group "sk_page" of stack kStack into tPage
   put the long id of field "few" of stack kStack into tList
   put the loc of tList into tAt
   TestAssert "(both scroll)", the vScroll of tPage > 0 and the visible of graphic "few_thumb" of stack kStack
   __AssertSame "down scrolls the list", __Kit("lkScrollerAt", tAt, true), "few_thumb"
   __AssertSame "up at its beginning the page", __Kit("lkScrollerAt", tAt, false), "sk_page_thumb"
   set the vScroll of tList to 100
   __AssertSame "up in its middle the list", __Kit("lkScrollerAt", tAt, false), "few_thumb"
   set the vScroll of tList to 100000
   set the vScroll of tPage to the vScroll of tPage - 10
   put the loc of tList into tAt
   __AssertSame "down at its end the page", __Kit("lkScrollerAt", tAt, true), "sk_page_thumb"
   __AssertSame "beside the list the page", __Kit("lkScrollerAt", item 1 of tAt & comma & the bottom of tList + 12, true), "sk_page_thumb"
   __AssertSame "over the sidebar nothing", __Kit("lkScrollerAt", "20,300", true), empty
   -- a list that is as high as its lines
   __Say "skReveal", "on"
   __AssertSame "over a list with nothing to scroll the page", __Kit("lkScrollerAt", the loc of field "fi" of stack kStack, true), "sk_page_thumb"
   -- and one that the page does not show now: its place may be over the header
   set the vScroll of tList to 0
   set the vScroll of tPage to the vScroll of tPage + the top of field "few" of stack kStack - 20
   if the top of field "few" of stack kStack < the top of tPage - 10 then
      __AssertSame "what the page does not show is not under the pointer", __Kit("lkScrollerAt", item 1 of the loc of tList & comma & the top of tList + 4, true), empty
   end if
end TestTheWheel

-- A control that is taken out leaves nothing behind
on TestTakingAControlOut
   local tWas, tKind
   put __Controls() into tWas
   set the defaultStack to kStack
   __Say "tkButton", "gone", "A button", "check", "ghost", "sk_page"
   __Say "tkCheck", "gone2", "A box", true, "sk_page"
   __Say "tkInput", "gone3", "A hint", "search", "sk_page"
   __Say "tkList", "gone4", "sk_page"
   __Say "tkColumns", "gone4", "One" & return & "Two", true, "1"
   __Say "tkMenu", "gone5", "a" & return & "b", "a", "sk_page"
   __Say "tkLabel", "gone6", "Words", 13, "text", "sk_page"
   __Say "tkNotice", "gone7", "info", "warn", "sk_page"
   TestAssert "(they are there)", there is a button "gone" of stack kStack and there is a field "gone4" of stack kStack and "gone5" is among the lines of __Kit("tkIn", "sk_page")
   repeat for each item tKind in "gone,gone2,gone3,gone4,gone5,gone6,gone7"
      __Say "tkTakeOut", tKind
   end repeat
   -- (but for the pictures of check boxes, which the window keeps)
   repeat for each line tKind in __Controls()
      if tKind is not among the lines of tWas and not (word 2 of tKind begins with "tk_picture") then
         TestDiagnostic tKind
         put "left" into tWas
      end if
   end repeat
   TestAssert "nothing of them is left", tWas is not "left"
   TestAssert "nor in what the kit knows", not (__Kit("tkIn", "sk_page") contains "gone")
   __Say "lkEnter", "side"
   __Say "tkTakeOut", "nobody"
   TestAssert "and one that is not there is no error", true
end TestTakingAControlOut
