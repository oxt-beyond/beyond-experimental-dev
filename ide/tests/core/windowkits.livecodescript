script "CoreWindowKits"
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

-- OXT-Beyond: how the IDE's own windows come to their look and controls
-- (oxtIDEUseKit), and how they are opened and told of what happens.

constant kStack = "TestWindowKits"
constant kKits = "revLearnKit,revToolKit,revSettingsKit"

local sLoaded, sTools, sPreferences

on TestSetup
   local tName
   put the mainStacks into sLoaded
   put the long id of stack (item 1 to -3 of the filename of this me & "/_toolwindows.livecodescript") into sTools
   insert the script of sTools into back
   repeat for each item tName in "cRecentStackPaths,cPaletteRects,cNumRecent"
      put oxtIDEGetPreference(tName) into sPreferences[tName]
   end repeat
   create invisible stack kStack
end TestSetup

on TestTeardown
   local tName
   lock messages
   if there is a stack kStack then
      delete stack kStack
   end if
   unlock messages
   repeat for each key tName in sPreferences
      oxtIDESetPreference tName, sPreferences[tName]
   end repeat
   remove the script of sTools from back
   __Forget "TestToolWindows"
end TestTeardown

-- Takes a stack out of memory, when it was not there before the test
private command __Forget pName
   if pName is among the lines of the mainStacks and pName is not among the lines of sLoaded then
      lock messages
      delete stack pName
      unlock messages
   end if
end __Forget

private command __ForgetTheKits
   local tName
   lock messages
   repeat for each item tName in kKits
      if tName is among the lines of the mainStacks then
         delete stack tName
      end if
   end repeat
   unlock messages
end __ForgetTheKits

-- Whether the window can ask its kit, and its kit's kits, for something
private function __Works pKit
   local tInk, tWays
   dispatch function "lkColor" to stack kStack with "ink"
   put the number of items of the result is 3 into tInk
   if not tInk then
      return false
   end if
   if pKit is "revLearnKit" then
      return true
   end if
   dispatch function "tkIconPaths" to stack kStack with "search"
   if the result is empty then
      return false
   end if
   if pKit is "revToolKit" then
      return true
   end if
   dispatch function "skRows" to stack kStack
   put it into tWays
   return tWays is "handled"
end __Works

private function __BehaviorOf pStack
   local tObj
   put the behavior of stack pStack into tObj
   return the short name of tObj
end __BehaviorOf

on TestAWindowGetsItsKit
   local tKit
   repeat for each item tKit in kKits
      set the behavior of stack kStack to empty
      oxtIDEUseKit the long id of stack kStack, tKit
      TestAssert tKit && "is its behavior", __BehaviorOf(kStack) is tKit
      TestAssert tKit && "works", __Works(tKit)
   end repeat
   TestAssert "the tools' kit has the look's", __BehaviorOf("revToolKit") is "revLearnKit"
   TestAssert "the settings' kit has the tools'", __BehaviorOf("revSettingsKit") is "revToolKit"
end TestAWindowGetsItsKit

-- (a test before this one, or a script of the user's, may have deleted
-- them: then the engine does not find a behavior again by itself)
on TestAKitThatWasGone
   local tKit
   repeat for each item tKit in kKits
      __ForgetTheKits
      oxtIDEUseKit the long id of stack kStack, tKit
      TestAssert tKit && "is there again, and works", __Works(tKit)
   end repeat
   lock messages
   delete stack "revLearnKit"
   unlock messages
   oxtIDEUseKit the long id of stack kStack, "revSettingsKit"
   TestAssert "also when only the first had gone", __Works("revSettingsKit")
end TestAKitThatWasGone

-- (a window that opens while another is open must not reset what that one
-- keeps in the kit)
on TestAKitThatIsThereIsLeftAlone
   oxtIDEUseKit the long id of stack kStack, "revToolKit"
   dispatch "lkSetDark" to stack kStack with true
   dispatch function "lkDark" to stack kStack
   TestAssert "the window is dark", the result is true
   oxtIDEUseKit the long id of stack kStack, "revToolKit"
   dispatch function "lkDark" to stack kStack
   TestAssert "and stays so", the result is true
end TestAKitThatIsThereIsLeftAlone

-- A window that makes its controls anew when it is told of a change deletes
-- the button whose click has made the change, while its handler runs. What
-- that handler sends after it was lost, with an error.
on TestTellingAfterTheButtonIsGone
   local tError
   create invisible button "sender" in card 1 of stack kStack
   set the script of stack kStack to quotedScript("on sendTwice" & return & \
         "oxtIDESetPreference 'cNumRecent', 7" & return & \
         "ideMessageSend 'ideRecentFilesChanged'" & return & \
         "set the uDone of me to true" & return & "end sendTwice" & return & \
         "on idePreferenceChanged pName" & return & "delete button 'sender' of me" & return & "end idePreferenceChanged" & return & \
         "on ideRecentFilesChanged" & return & "set the uHeard of me to true" & return & "end ideRecentFilesChanged" & return & \
         "command listen" & return & "oxtIDESubscribe 'idePreferenceChanged:cNumRecent'" & return & "oxtIDESubscribe 'ideRecentFilesChanged'" & return & "end listen" & return & \
         "command stopListening" & return & "oxtIDEUnsubscribe 'idePreferenceChanged:cNumRecent'" & return & "oxtIDEUnsubscribe 'ideRecentFilesChanged'" & return & "end stopListening")
   oxtIDESetPreference "cNumRecent", 8
   dispatch "listen" to stack kStack
   try
      send "sendTwice" to button "sender" of stack kStack
   catch tError
      TestDiagnostic line 1 to 4 of tError
   end try
   dispatch "stopListening" to stack kStack
   TestAssert "the button is gone", there is no button "sender" of stack kStack
   TestAssert "its handler went on to its end", the uDone of stack kStack is true and tError is empty
   TestAssert "and what it told was heard", the uHeard of stack kStack is true
end TestTellingAfterTheButtonIsGone

on TestEachWindowOpensByItsName
   local tLine, tName, tStack, tWasOpen
   repeat for each line tLine in "message watcher,revMessageWatcher" & return & "search,revSearch" & return & "preferences,revPreferencesGUI" & return & "recent stacks,revRecentStacks"
      put item 1 of tLine into tName
      put item 2 of tLine into tStack
      put tStack is among the lines of the openStacks into tWasOpen
      TestAssert tName && "has a stack", oxtIDEPaletteToStackName(tName) is tStack and there is a stack tStack
      oxtIDEOpenPalette tName
      TestAssert tName && "opens", the mode of stack tStack is not 0
      TestAssert tName && "has controls then", the number of controls of card 1 of stack tStack > 10
      TestAssert tName && "is one of the IDE's", oxtStackNameIsIDEStack(tStack)
      if not tWasOpen then
         close stack tStack
      end if
      __Forget tStack
   end repeat
end TestEachWindowOpensByItsName

on TestTheReleaseNotesOpen
   local tFolder
   oxtIDEShowReleaseNotes
   TestAssert "the window with the changelog", the mode of stack "revReleaseNotes" is not 0
   TestAssert "the classic one stays closed", "ReleaseNotes" is not among the lines of the openStacks
   close stack "revReleaseNotes"
   -- (its columns are those of the releases it was built with)
   __Forget "revReleaseNotes"
end TestTheReleaseNotesOpen

-- What a drawing of the kits is kept as, and how often one was compiled
private function __Svg pWidth
   return "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24'><path d='M4 4h16v16h-" & pWidth & "z' fill='#3366CC'/></svg>"
end __Svg

private command __CountCompiling
   set the cCompiled of stack kStack to empty
   set the script of stack kStack to quotedScript("function drawingSvgCompile pSvg" & return & \
         "set the cCompiled of stack '" & kStack & "' to the cCompiled of stack '" & kStack & "' & the number of chars of pSvg & return" & return & \
         "pass drawingSvgCompile" & return & "end drawingSvgCompile")
   insert the script of stack kStack into front
end __CountCompiling

private function __Compiled
   return the number of lines of (the cCompiled of stack kStack)
end __Compiled

private command __CountNoMore
   remove the script of stack kStack from front
end __CountNoMore

on TestADrawingIsCompiledOnce
   local tSvg, tFirst, tOther, tLow, tHigh
   -- (one that no test and no window had before)
   put __Svg(9 + random(1000000) / 1000000) into tSvg
   __CountCompiling
   put oxtIDEDrawing(tSvg) into tFirst
   TestAssert "a new drawing is compiled", __Compiled() is 1
   TestAssert "what comes back is what the library makes of it", tFirst is not empty and tFirst is drawingSvgCompile(tSvg)
   set the cCompiled of stack kStack to empty
   TestAssert "the second time it is the same", oxtIDEDrawing(tSvg) is tFirst
   TestAssert "and was not compiled again", __Compiled() is 0
   put oxtIDEDrawing(replaceText(tSvg, "3366CC", "CC6633")) into tOther
   TestAssert "the same in another color is another", tOther is not tFirst and __Compiled() is 1
   -- (in a path M is a place and m is a way from the last one)
   put "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24'><path d='M4 4h4v4zM8 8h4v4z' fill='#123456'/></svg>" into tHigh
   put replaceText(tHigh, "zM", "zm") into tLow
   set the caseSensitive to true
   TestAssert "two that differ in a capital only are two", oxtIDEDrawing(tHigh) is drawingSvgCompile(tHigh) \
         and oxtIDEDrawing(tLow) is drawingSvgCompile(tLow) and oxtIDEDrawing(tHigh) is not oxtIDEDrawing(tLow)
   set the caseSensitive to false
   __CountNoMore
end TestADrawingIsCompiledOnce

-- (a window that made ever new drawings would fill the memory with them)
on TestNotEveryDrawingIsKept
   local tNumber, tSvg, tMany
   put __Svg(7.5) into tSvg
   get oxtIDEDrawing(tSvg)
   __CountCompiling
   get oxtIDEDrawing(tSvg)
   TestAssert "one that is kept is not compiled", __Compiled() is 0
   repeat with tNumber = 1 to 600
      get oxtIDEDrawing(__Svg(1 + tNumber / 1000))
   end repeat
   set the cCompiled of stack kStack to empty
   TestAssert "after many others it is made again, and right", oxtIDEDrawing(tSvg) is drawingSvgCompile(tSvg)
   put __Compiled() into tMany
   TestAssert "(compiled once by the IDE and once by this test)", tMany is 2
   __CountNoMore
end TestNotEveryDrawingIsKept

on TestTwoWindowsHaveOneDrawing
   local tFirst, tSecond, tSvg, tRect
   oxtIDEUseKit the long id of stack kStack, "revToolKit"
   put __Svg(5 + random(1000000) / 1000000) into tSvg
   dispatch function "tkDrawing" to stack kStack with "first", tSvg, "10,20,34,44"
   put the result into tFirst
   TestAssert "the drawing is an image in its place", word 1 of tFirst is "image" and the short name of tFirst is "first" \
         and the rect of tFirst is "10,20,34,44" and the lockLoc of tFirst is true
   TestAssert "of the drawing's own size", the formattedWidth of tFirst is 24 and the formattedHeight of tFirst is 24
   __CountCompiling
   -- (the script of the stack is another now, and its kit is the same)
   create group "home" in card 1 of stack kStack
   dispatch function "tkDrawing" to stack kStack with "second", tSvg, "0,0,24,24", "home"
   put the result into tSecond
   TestAssert "the second is in its group", tSecond contains "group" and the text of tSecond is the text of tFirst
   TestAssert "and nothing was compiled for it", __Compiled() is 0
   dispatch function "lkDrawing" to stack kStack with "third", tSvg, "0,0,24,24"
   TestAssert "it is what the look's own kit draws", the text of tFirst is the text of image "third" of stack kStack
   __CountNoMore
end TestTwoWindowsHaveOneDrawing

-- (a question of a window has an icon of revLearnKit's. revToolKit has more
-- of them, which the window with the question does not know: its badge was
-- empty)
on TestTheIconsOfQuestions
   local tPath, tFile, tText, tLine, tIcon, tCount
   oxtIDEUseKit the long id of stack kStack, "revLearnKit"
   put oxtEnvironmentToolsetPath() & "/palettes/" into tPath
   repeat for each item tFile in "toolkit/revsettingskit,toolkit/revtoolkit,preferences/revpreferencesgui,preferences/revpreferencessettings,recent stacks/revrecentstacks,find and replace/revsearch,message watcher/revmessagewatcher"
      put textDecode(url ("binfile:" & tPath & tFile & ".livecodescript"), "utf-8") into tText
      TestAssert tFile && "is there", tText is not empty
      repeat for each line tLine in tText
         if matchText(tLine, "put .([a-z0-9-]+). into tSpec..icon..$", tIcon) \
               or matchText(tLine, ", .([a-z0-9-]+).\) then$", tIcon) and "psAsk" is in tText and tLine contains quote & tIcon & quote & ")" then
            add 1 to tCount
            dispatch function "lkIconPaths" to stack kStack with tIcon
            TestAssert "the icon" && tIcon && "of a question in" && tFile, the result is not empty
         end if
      end repeat
   end repeat
   TestAssert "some questions have been found", tCount >= 4
end TestTheIconsOfQuestions
