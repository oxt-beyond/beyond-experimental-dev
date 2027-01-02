script "CoreRecentStacks"
/*
Copyright (C) 2026-2027 OXT-Beyond contributors.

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

-- OXT-Beyond: the window of recent stacks (File > Browse Recent Files...):
-- a tile with a picture for each stack that was opened last.

constant kWindow = "revRecentStacks"

local sLoaded, sTools, sAsked
-- The preferences as they were, and the tool
local sPreferences, sTool
-- The folder with the stacks of the test, the one with the pictures, the
-- folders that were not there before, and the pictures the test has put in
local sFolder, sPictures, sMade, sMine

on TestSetup
   local tName, tStack
   put the mainStacks into sLoaded
   put the tool into sTool
   put the long id of stack (item 1 to -3 of the filename of this me & "/_toolwindows.livecodescript") into sTools
   insert the script of sTools into back
   repeat for each item tName in "cRecentStackPaths,cRecentSort,cNumRecent,cPaletteRects"
      put oxtIDEGetPreference(tName) into sPreferences[tName]
   end repeat
   oxtIDESetPreference "cNumRecent", 15
   oxtIDESetPreference "cRecentSort", "chronologically"
   -- three stacks, each in a folder of its own
   put the tempName into sFolder
   create folder sFolder
   repeat for each item tName in "Shop,Games,Far Away"
      create folder sFolder & slash & tName
      create invisible stack "TestRecent" & tName
      save stack ("TestRecent" & tName) as sFolder & slash & tName & "/TestRecent" & tName & ".oxtstack"
      lock messages
      delete stack ("TestRecent" & tName)
      unlock messages
   end repeat
   put specialFolderPath("Documents") & "/OXTRecentStacks" into sPictures
   repeat for each line tName in specialFolderPath("Documents") & return & sPictures
      if there is no folder tName then
         create folder tName
         put tName & return before sMade
      end if
   end repeat
   -- who is asked when the window has a question
   create invisible stack "TestRecentAsked"
   put the long id of stack "TestRecentAsked" into sAsked
   set the script of sAsked to quotedScript("function oxtIDEKitDialog pSpec, @rChoice" & return & \
         "set the uAsked of stack 'TestRecentAsked' to pSpec['heading'] & return & pSpec['text']" & return & \
         "put the uAnswer of stack 'TestRecentAsked' into rChoice" & return & "return true" & return & "end oxtIDEKitDialog")
   insert the script of sAsked into front
end TestSetup

on TestTeardown
   local tName, tStack
   if kWindow is among the lines of the openStacks then
      close stack kWindow
   end if
   if sAsked is not empty then
      remove the script of sAsked from front
   end if
   repeat for each key tName in sPreferences
      oxtIDESetPreference tName, sPreferences[tName]
   end repeat
   lock messages
   repeat for each line tStack in the mainStacks
      if tStack is among the items of "revRecentStacks,TestRecentAsked,TestRecentShop,TestRecentGames,TestRecentFar Away" then
         delete stack tStack
      end if
   end repeat
   unlock messages
   repeat for each line tName in sMine
      delete file tName
   end repeat
   repeat for each line tName in sMade
      delete folder tName
   end repeat
   repeat for each item tName in "Shop,Games,Far Away"
      delete file sFolder & slash & tName & "/TestRecent" & tName & ".oxtstack"
      delete folder sFolder & slash & tName
   end repeat
   delete folder sFolder
   if sTools is not empty then
      remove the script of sTools from back
   end if
   lock messages
   if "TestToolWindows" is not among the lines of sLoaded and "TestToolWindows" is among the lines of the mainStacks then
      delete stack "TestToolWindows"
   end if
   unlock messages
   choose sTool
end TestTeardown

private function __File pName
   return sFolder & slash & pName & "/TestRecent" & pName & ".oxtstack"
end __File

-- Opens the window with those stacks as the recent ones (names of __File,
-- or paths)
private command __Open pNames
   local tName, tPaths
   repeat for each item tName in pNames
      if slash is in tName then
         put tName & return after tPaths
      else
         put __File(tName) & return after tPaths
      end if
   end repeat
   delete the last char of tPaths
   oxtIDESetPreference "cRecentStackPaths", tPaths
   oxtIDEOpenPalette "recent stacks"
end __Open

private function __Files
   dispatch function "rsFiles" to stack kWindow
   return the result
end __Files

-- Whether the control pName is shown
private function __Shown pName
   dispatch function "tkVisible" to stack kWindow with pName
   return the result
end __Shown

private command __Type pWords
   set the text of field "Search" of stack kWindow to pWords
   send "textChanged" to field "Search" of stack kWindow
end __Type

private command __Press pKey, pObject
   send "rawKeyDown" && pKey to pObject
end __Press

-- The tile that the arrow keys start from
private function __Front
   local tNumber, tFront
   repeat with tNumber = 1 to 20
      if there is a button ("stack" & tNumber) of stack kWindow and the traversalOn of button ("stack" & tNumber) of stack kWindow then
         put tNumber & comma after tFront
      end if
   end repeat
   delete the last char of tFront
   return tFront
end __Front

on TestNoRecentStack
   __Open empty
   TestAssert "the window opens", the mode of stack kWindow is not 0
   TestAssert "it says that there is none", the visible of field "nothing" of stack kWindow and "No stack was opened yet" is in field "nothing" of stack kWindow
   TestAssert "there is nothing to search or to clear", not __Shown("Search") and not __Shown("Clear")
   TestAssert "and no tile", there is no button "stack1" of stack kWindow
end TestNoRecentStack

on TestTheTiles
   __Open "Shop,Games,/no such folder/Once.oxtstack,Far Away"
   TestAssert "one for each, the last one opened first", __Files() is __File("Shop") & return & __File("Games") & return & "/no such folder/Once.oxtstack" & return & __File("Far Away")
   TestAssert "its file's name", field "stack1_name" of stack kWindow is "TestRecentShop.oxtstack"
   TestAssert "the folder it is in", field "stack1_words" of stack kWindow ends with "/Shop"
   TestAssert "the whole path in the tool tip", the toolTip of button "stack1" of stack kWindow is __File("Shop")
   TestAssert "a file that is gone is said to be", field "stack3_words" of stack kWindow is "Not there any more"
   TestAssert "how many there are", "4 stacks" is in field "tk_line" of stack kWindow
   TestAssert "nothing is said to be missing", not the visible of field "nothing" of stack kWindow
   oxtIDESetPreference "cRecentSort", "alphabetically"
   __Open "Shop,Games"
   close stack kWindow
   oxtIDEOpenPalette "recent stacks"
   TestAssert "by name, when they are listed so", __Files() is __File("Games") & return & __File("Shop") and "by name" is in field "tk_line" of stack kWindow
end TestTheTiles

on TestTheTilesShareTheRoom
   local tWidth, tNumber, tObj, tLast, tRow, tRight, tGap, tGaps
   __Open "Shop,Games,Far Away,/a/1.oxtstack,/a/2.oxtstack,/a/3.oxtstack,/a/4.oxtstack"
   repeat for each item tWidth in "480,700,900,1300"
      set the width of stack kWindow to tWidth
      dispatch "resizeStack" to stack kWindow with tWidth, the height of stack kWindow
      put 0 into tRow
      put empty into tGaps
      put empty into tLast
      repeat with tNumber = 1 to 7
         put the long id of graphic ("stack" & tNumber & "_bg") of stack kWindow into tObj
         if tLast is not empty and the top of tObj is the top of tLast then
            put the left of tObj - the right of tLast into tGap
            if tGap is not among the items of tGaps then
               put tGap & comma after tGaps
            end if
         else
            add 1 to tRow
         end if
         if the right of tObj > the right of stack kWindow - the left of stack kWindow - 16 then
            TestDiagnostic tWidth & ": tile" && tNumber && "ends at" && the right of tObj
            put true into tRight
         end if
         put tObj into tLast
      end repeat
      TestDiagnostic tWidth & ":" && tRow && "rows, tiles" && the width of tObj && "wide"
      TestAssert "at" && tWidth & ": none is out of the window", tRight is not true
      TestAssert "at" && tWidth & ": the same room between all", the number of items of tGaps <= 1
      TestAssert "at" && tWidth & ": each is wide enough for its words", the width of tObj >= 190
      TestAssert "at" && tWidth & ": and no wider than two", the width of tObj < 2 * 190 + 14
   end repeat
end TestTheTilesShareTheRoom

on TestASearch
   __Open "Shop,Games,Far Away"
   __Type "games"
   TestAssert "a name", __Files() is __File("Games")
   TestAssert "the others are hidden", __Shown("stack2") and not __Shown("stack1") and not __Shown("stack3")
   TestAssert "how many of how many", field "tk_line" of stack kWindow is "1 of 3"
   __Type "away testrecent"
   TestAssert "every word, in the folder too", __Files() is __File("Far Away")
   __Type "no such"
   TestAssert "none", __Files() is empty and the visible of field "nothing" of stack kWindow and "no such" is in field "nothing" of stack kWindow
   dispatch "escapeKey" to field "Search" of stack kWindow
   TestAssert "Escape takes the words away", __Files() is __File("Shop") & return & __File("Games") & return & __File("Far Away") and field "Search" of stack kWindow is empty
   TestAssert "the window is still there", the mode of stack kWindow is not 0
   dispatch "escapeKey" to field "Search" of stack kWindow
   TestAssert "and closes the window when there are none", the mode of stack kWindow is 0
   oxtIDEOpenPalette "recent stacks"
   __Type "games"
   close stack kWindow
   oxtIDEOpenPalette "recent stacks"
   TestAssert "a window that is opened again shows all of them", the number of lines of __Files() is 3 and field "Search" of stack kWindow is empty
end TestASearch

on TestTheArrowKeys
   local tTwo
   __Open "Shop,Games,Far Away,/a/1.oxtstack,/a/2.oxtstack,/a/3.oxtstack"
   set the width of stack kWindow to 700
   dispatch "resizeStack" to stack kWindow with 700, the height of stack kWindow
   TestAssert "the Tab key goes to one of them", __Front() is 1
   __Press 65364, the long id of field "Search" of stack kWindow
   TestAssert "Down in the search goes to the first", __Front() is 1
   __Press 65363, the long id of button "stack1" of stack kWindow
   TestAssert "Right", __Front() is 2
   __Press 65364, the long id of button "stack2" of stack kWindow
   TestAssert "Down, a row of three", __Front() is 5
   __Press 65362, the long id of button "stack5" of stack kWindow
   TestAssert "Up", __Front() is 2
   __Press 65362, the long id of button "stack2" of stack kWindow
   TestAssert "Up again stays", __Front() is 2
   __Press 65367, the long id of button "stack2" of stack kWindow
   TestAssert "End", __Front() is 6
   __Press 65363, the long id of button "stack6" of stack kWindow
   TestAssert "Right again stays", __Front() is 6
   __Press 65360, the long id of button "stack6" of stack kWindow
   TestAssert "Home", __Front() is 1
   -- (only those that are shown)
   __Type "testrecent"
   __Press 65367, the long id of button "stack1" of stack kWindow
   TestAssert "the last that is shown", __Front() is 3
   __Type "/a"
   TestAssert "one that is shown has the Tab key, when the other is not", __Front() is 4
end TestTheArrowKeys

on TestTakingOneOff
   __Open "Shop,Games,Far Away"
   __Press 65364, the long id of field "Search" of stack kWindow
   __Press 65363, the long id of button "stack1" of stack kWindow
   __Press 65535, the long id of button "stack2" of stack kWindow
   TestAssert "Delete takes it off the list", oxtIDEGetPreference("cRecentStackPaths") is __File("Shop") & return & __File("Far Away")
   TestAssert "and out of the window", __Files() is __File("Shop") & return & __File("Far Away") and there is no button "stack3" of stack kWindow
   TestAssert "the next one has the keyboard", __Front() is 2
   TestAssert "the stack is where it was", there is a file __File("Games")
   __Press 65288, the long id of button "stack2" of stack kWindow
   TestAssert "of the last one the one before it", __Files() is __File("Shop") and __Front() is 1
   __Press 65535, the long id of button "stack1" of stack kWindow
   TestAssert "until there is none", oxtIDEGetPreference("cRecentStackPaths") is empty and the visible of field "nothing" of stack kWindow
end TestTakingOneOff

on TestClearList
   __Open "Shop,Games,Far Away"
   set the uAnswer of sAsked to "Cancel"
   send "mouseUp" to button "Clear" of stack kWindow
   TestAssert "it asks first", the uAsked of sAsked begins with "Forget all of them?"
   TestAssert "Cancel changes nothing", the number of lines of oxtIDEGetPreference("cRecentStackPaths") is 3
   set the uAnswer of sAsked to "Clear List"
   send "mouseUp" to button "Clear" of stack kWindow
   TestAssert "then it forgets them", oxtIDEGetPreference("cRecentStackPaths") is empty and __Files() is empty
   TestAssert "the stacks are where they were", there is a file __File("Shop") and there is a file __File("Games")
end TestClearList

on TestAStackThatIsGone
   __Open "Shop,/no such folder/Once.oxtstack"
   set the uAnswer of sAsked to "Keep It"
   send "mouseUp" to button "stack2" of stack kWindow
   TestAssert "it says so, and which", the uAsked of sAsked is "This stack is not there any more" & return & "/no such folder/Once.oxtstack"
   TestAssert "it can stay", the number of lines of __Files() is 2
   set the uAnswer of sAsked to "Take It off the List"
   send "mouseUp" to button "stack2" of stack kWindow
   TestAssert "or go", oxtIDEGetPreference("cRecentStackPaths") is __File("Shop") and __Files() is __File("Shop")
end TestAStackThatIsGone

on TestOpeningOne
   __Open "Shop,Games,Far Away"
   -- (its picture is taken when it opens)
   put sPictures & "/TestRecentGames.png" & return after sMine
   send "mouseUp" to button "stack2" of stack kWindow
   TestAssert "a click opens the stack", "TestRecentGames" is among the lines of the openStacks
   TestAssert "the window stays", the mode of stack kWindow is not 0
   TestAssert "and has it first now", line 1 of __Files() is __File("Games")
   TestAssert "no stack is there twice", the number of lines of __Files() is 3
   lock messages
   close stack "TestRecentGames"
   unlock messages
end TestOpeningOne

on TestThePictures
   local tObj, tData, tUntil, tGround
   create invisible stack "TestRecentPicture"
   set the rect of stack "TestRecentPicture" to 0, 0, 1000, 500
   set the backgroundColor of stack "TestRecentPicture" to "20,160,60"
   export snapshot from card 1 of stack "TestRecentPicture" to tData as PNG
   lock messages
   delete stack "TestRecentPicture"
   unlock messages
   put tData into url ("binfile:" & sPictures & "/TestRecentShop.png")
   put "this is no picture" into url ("binfile:" & sPictures & "/TestRecentFar Away.png")
   put sPictures & "/TestRecentShop.png" & return & sPictures & "/TestRecentFar Away.png" & return after sMine
   __Open "Games,Shop,Far Away"
   put the milliseconds + 5000 into tUntil
   repeat until the visible of image "stack2_picture" of stack kWindow or the milliseconds > tUntil
      wait 10 milliseconds with messages
   end repeat
   put the long id of image "stack2_picture" of stack kWindow into tObj
   TestAssert "a stack has the picture that was taken of it", the visible of tObj and not the visible of image "stack2_icon" of stack kWindow
   put the rect of graphic "stack2_ground" of stack kWindow into tGround
   TestDiagnostic "the picture:" && the rect of tObj && "on" && tGround & "; kept with" && the formattedWidth of tObj && "x" && the formattedHeight of tObj && "pixels"
   TestAssert "in its shape", abs(the width of tObj / the height of tObj - 2) < 0.1
   TestAssert "inside its tile", item 1 of the rect of tObj >= item 1 of tGround and item 2 of the rect of tObj >= item 2 of tGround and item 3 of the rect of tObj <= item 3 of tGround and item 4 of the rect of tObj <= item 4 of tGround
   TestAssert "it is kept no larger than it is needed", the formattedWidth of tObj <= 540 and the formattedHeight of tObj <= 260
   TestAssert "one without a picture shows an icon", the visible of image "stack1_icon" of stack kWindow and not the visible of image "stack1_picture" of stack kWindow
   wait 100 milliseconds with messages
   TestAssert "and so does one whose picture is none", the visible of image "stack3_icon" of stack kWindow and not the visible of image "stack3_picture" of stack kWindow
end TestThePictures

on TestTheListChangesWhileItIsOpen
   __Open "Shop"
   __Type "a"
   oxtIDEAddRecentStack __File("Games")
   TestAssert "a stack that is opened elsewhere is added", "stack2" is in the name of button "stack2" of stack kWindow
   TestAssert "what was searched for stays", field "Search" of stack kWindow is "a"
   close stack kWindow
   oxtIDEAddRecentStack __File("Far Away")
   TestAssert "a closed window hears nothing", there is no button "stack3" of stack kWindow
   oxtIDEOpenPalette "recent stacks"
   TestAssert "and has it when it opens", the number of lines of __Files() is 3 and line 1 of __Files() is __File("Far Away")
end TestTheListChangesWhileItIsOpen

on TestItsWordsCanBeRead
   local tDark, tHard
   __Open "Shop,Games,/no such folder/Once.oxtstack"
   repeat for each item tDark in "false,true"
      dispatch "lkSetDark" to stack kWindow with tDark
      dispatch "tkRebuild" to stack kWindow
      put wordsHardToRead(kWindow) into tHard
      if tHard is not empty then TestDiagnostic tHard
      TestAssert "dark:" && tDark, tHard is empty
      __Type "no such thing"
      put wordsHardToRead(kWindow) into tHard
      if tHard is not empty then TestDiagnostic tHard
      TestAssert "when nothing is found, dark:" && tDark, tHard is empty
      __Type empty
   end repeat
   dispatch "lkSetDark" to stack kWindow with false
end TestItsWordsCanBeRead

on TestTheMenuOpensIt
   oxtIDESetPreference "cRecentStackPaths", __File("Shop")
   TestAssert "its name among the IDE's windows", "Recent Stacks" is among the items of oxtIDEAvailablePalettes() and oxtIDEPaletteToStackName("Recent Stacks") is kWindow
   dispatch "oxtMenubarFileMenuPick" to stack "revMenubar" with "Browse Recent Files..."
   TestAssert "File > Browse Recent Files", the mode of stack kWindow is not 0
   TestAssert "the stacks that are made for it are the IDE's", oxtStackNameIsIDEStack(kWindow)
end TestTheMenuOpensIt
