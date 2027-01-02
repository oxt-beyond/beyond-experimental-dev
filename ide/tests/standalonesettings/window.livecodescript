script "StandaloneSettingsWindow"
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

-- OXT-Beyond: the window of Standalone Settings (revStandaloneSettings): that
-- it opens for a stack, that every page can be read in the light and the dark
-- and at several sizes, what is drawn in it by itself, and that looking at
-- the settings changes none of them.

constant kWindow = "revStandaloneSettings"
constant kSettings = "revStandaloneSettingsRows"
constant kStack = "OXTStandaloneWindow"
constant kOther = "OXTStandaloneWindowOther"
constant kSections = "general,stacks,files,inclusions,mac,windows,linux,android,web,errors"
-- What the classic window called its cards, and where that is now
constant kOldNames = "General=general;Stacks=stacks;Copy Files=files;Inclusions=inclusions;OS X=mac;Windows=windows;Unix=linux;Android=android;Emscripten=web;Bug Reports=errors"

local sLoaded, sTools, sFolder, sAtFirst

on TestSetup
   local tName, tSettings
   put the mainStacks into sLoaded
   put the long id of stack (item 1 to -3 of the filename of this me & "/_toolwindows.livecodescript") into sTools
   insert the script of sTools into back
   waitForStartedIDE
   keepPreferences
   oxtIDESetPreference "cStandaloneSettingsSection", "general"
   put the tempName into sFolder
   create folder sFolder
   repeat for each item tName in kStack & comma & kOther
      create stack tName
      save stack tName as sFolder & slash & tName & ".oxtstack"
   end repeat
   -- (each page with all of its rows)
   put "select" into tSettings["inclusions"]
   put true into tSettings["Windows x86-64"]
   put true into tSettings["Linux x64"]
   put true into tSettings["MacOSX x86-32"]
   put true into tSettings["Android"]
   put true into tSettings["Android,arm64"]
   put true into tSettings["Emscripten"]
   put "com.example.window" into tSettings["OSX,identifier"]
   set the customProperties["cRevStandaloneSettings"] of stack kStack to tSettings
   -- (what the window writes at once is written now)
   dispatch function "saTake" to stack kSettings with kStack
   put __Kept() into sAtFirst
   __Open kStack
end TestSetup

on TestTeardown
   local tName
   repeat for each item tName in "revStandaloneSettings,revStandaloneSettingsRows,revStandaloneProgress,revBuildResults,revStandaloneInclusionWarning"
      if tName is among the lines of the mainStacks then
         if tName is among the lines of the openStacks then
            close stack tName
         end if
         lock messages
         delete stack tName
         unlock messages
      end if
   end repeat
   lock messages
   repeat for each item tName in kStack & comma & kOther
      if tName is among the lines of the mainStacks then
         oxtIDESetUnedited tName
         delete stack tName
      end if
   end repeat
   unlock messages
   putPreferencesBack
   remove the script of sTools from back
   if "TestToolWindows" is not among the lines of sLoaded then
      lock messages
      delete stack "TestToolWindows"
      unlock messages
   end if
   revDeleteFolder sFolder
end TestTeardown

private command __Open pStack
   oxtIDEStandaloneSettingsForStack the long id of stack pStack
   __Settle
end __Open

private command __Settle
   repeat 30 times
      wait 10 milliseconds with messages
   end repeat
end __Settle

-- Every setting of the stack, a line each
private function __Kept
   local tSettings
   put the customProperties["cRevStandaloneSettings"] of stack kStack into tSettings
   return __Flat(tSettings, empty)
end __Kept

private function __Flat pArray, pBefore
   local tKey, tKeys, tLines
   put the keys of pArray into tKeys
   sort tKeys
   repeat for each line tKey in tKeys
      if pArray[tKey] is an array then
         put __Flat(pArray[tKey], pBefore & tKey & ">") after tLines
      else
         put pBefore & tKey & "=" & base64Encode(pArray[tKey]) & return after tLines
      end if
   end repeat
   return tLines
end __Flat

private command __Say pName, p1, p2, p3
   set the defaultStack to kWindow
   dispatch pName to stack kWindow with p1, p2, p3
end __Say

private function __Kit pName, p1, p2
   set the defaultStack to kWindow
   dispatch function pName to stack kWindow with p1, p2
   return the result
end __Kit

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

private command __AssertNone pWhat, pWrong
   local tLine
   repeat for each line tLine in pWrong
      TestDiagnostic pWhat & ":" && tLine
   end repeat
   TestAssert pWhat, pWrong is empty
end __AssertNone

private function __Each pSection, pLines
   local tLine, tLines
   repeat for each line tLine in pLines
      if tLine is not empty then
         put pSection & ":" && tLine & return after tLines
      end if
   end repeat
   return tLines
end __Each

private function __RowsOf pSection
   local tAll, tCard, tRows
   dispatch function "saSettings" to stack kSettings
   put the result into tAll
   repeat for each line tCard in tAll["section"][pSection]["cards"]
      if tAll["card"][tCard]["rows"] is not empty then
         put tAll["card"][tCard]["rows"] & return after tRows
      end if
   end repeat
   return line 1 to -1 of tRows
end __RowsOf

on TestItOpens
   local tSection, tPlaces
   TestAssert "it opens", kWindow is among the lines of the openStacks and the mode of stack kWindow is not 0
   __AssertSame "its title", the label of stack kWindow, "Standalone Settings:" && kStack
   __AssertSame "scripts read its stack there", the cRevTargetStack of stack kWindow, kStack
   __AssertSame "on the page it was on", __Kit("skSection"), "general"
   repeat for each item tSection in kSections
      if there is a button ("nav_" & tSection) of stack kWindow then
         put tSection & comma after tPlaces
      end if
   end repeat
   __AssertSame "every section is in the sidebar", tPlaces, kSections & comma
   __AssertSame "opening it changes nothing", __Kept(), sAtFirst
   TestAssert "the button that builds", there is a button "build" of stack kWindow

   -- another stack, while it is open
   __Open kOther
   __AssertSame "it goes over to another stack", the label of stack kWindow, "Standalone Settings:" && kOther
   __AssertSame "whose name it shows", the text of field "name" of stack kWindow, kOther
   close stack kWindow
   __Settle
   lock messages
   oxtIDESetUnedited kOther
   delete stack kOther
   unlock messages
end TestItOpens

-- The stack is renamed, or goes, while the window is open
on TestItsStackChangesMeanwhile
   set the name of stack kOther to "OXTStandaloneWindowRenamed"
   __Open "OXTStandaloneWindowRenamed"
   set the name of stack "OXTStandaloneWindowRenamed" to kOther
   oxtIDEStandaloneSettingsForStack the long id of stack kOther
   __Settle
   __AssertSame "the new name", the cRevTargetStack of stack kWindow, kOther
   oxtIDESetUnedited kOther
   delete stack kOther
   __Settle
   __Say "resumeStack"
   __Settle
   TestAssert "without its stack it closes", kWindow is not among the lines of the openStacks
end TestItsStackChangesMeanwhile

-- Each page at a size: no words are cut, nothing lies over anything else, and
-- all of them can be read
private command __AssertPages pDark, pWidth, pHeight
   local tSection, tMeet, tRoom, tHard, tRows, tHead, tError, tWrong, tSeen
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
      if __Kit("skRows") is not __RowsOf(tSection) then
         put tSection & return after tRows
      end if
      put controlsInSight(kWindow) into tSeen
      put __Each(tSection, controlsThatMeet(kWindow, tSeen)) after tMeet
      put __Each(tSection, wordsWithoutRoom(kWindow, tSeen)) after tRoom
      put __Each(tSection, wordsHardToRead(kWindow, empty, tSeen)) after tHard
   end repeat
   __AssertNone tHead && "each page comes without an error", tWrong
   __AssertNone tHead && "with all of its rows", tRows
   __AssertNone tHead && "nothing lies over anything else", tMeet
   __AssertNone tHead && "the words have room", tRoom
   __AssertNone tHead && "and can be read", tHard
   __AssertSame tHead && "and nothing was changed", __Kept(), sAtFirst
end __AssertPages

on TestEachPageInTheLight
   __AssertPages false, 920, 680
end TestEachPageInTheLight

on TestEachPageInTheDark
   __AssertPages true, 920, 680
end TestEachPageInTheDark

on TestEachPageInASmallWindow
   __AssertPages false, the minWidth of stack kWindow, the minHeight of stack kWindow
end TestEachPageInASmallWindow

on TestEachPageInAWideWindow
   __AssertPages true, 1500, 900
end TestEachPageInAWideWindow

-- As people look for them: some words, and the setting they want
on TestSearching
   local tCase, tCases, tRows
   put "version=win_fileVersion;copyright=mac_copyright;camera=perm_2;icon=win_icon;referenced=copyReferenced;" & \
         "profile=profiles;aab=android_bundle;email=error_email;64-bit=target_Windows x86-64;folder=folder;" & \
         "raspberry=target_Linux ARMv6-HF" into tCases
   replace ";" with return in tCases
   repeat for each line tCase in tCases
      set the itemDelimiter to "="
      __Say "skSearch", item 1 of tCase
      put __Kit("skRows") into tRows
      if item 2 of tCase is not among the lines of tRows then
         TestDiagnostic the number of lines of tRows & ":" && replaceText(tRows, return, space)
      end if
      TestAssert quote & item 1 of tCase & quote && "finds" && item 2 of tCase, item 2 of tCase is among the lines of tRows
   end repeat
   __AssertSame "looking for something changes nothing", __Kept(), sAtFirst
end TestSearching

-- Other parts of the IDE ask for a page by the name of the classic card
on TestThePagesByTheirClassicNames
   local tCase, tCases
   put kOldNames into tCases
   replace ";" with return in tCases
   repeat for each line tCase in tCases
      set the itemDelimiter to "="
      __Say "skGo", "files"
      if item 2 of tCase is "files" then
         __Say "skGo", "general"
      end if
      dispatch "navigateToCard" to stack kWindow with item 1 of tCase
      __AssertSame quote & item 1 of tCase & quote, __Kit("skSection"), item 2 of tCase
   end repeat
end TestThePagesByTheirClassicNames

-- A switch, as a click on it does
on TestAClick
   __Say "skGo", "windows"
   set the defaultStack to kWindow
   __Say "tkAction", "target_Windows", true
   __AssertSame "is kept in the stack", __Setting("Windows"), true
   __Say "tkAction", "target_Windows", false
   __AssertSame "and once more puts it back", __Setting("Windows"), false
end TestAClick

private function __Setting pName
   return the cRevStandaloneSettings[pName] of stack kStack
end __Setting
