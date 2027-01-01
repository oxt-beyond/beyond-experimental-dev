script "PreferencesPages"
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

-- OXT-Beyond: what the pages of the Preferences show: that each opens, that
-- words, menus and buttons have room, also in a wide font, and that the signs
-- for things that only a Mac can do are on a Mac alone.

constant kWindow = "revPreferencesGUI"

local sWords, sScripts

on TestSetup
   get the short name of stack kWindow
   put __Shared("_windowwords") into sWords
   insert the script of sWords into back
   put empty into sScripts
end TestSetup

on TestTeardown
   local tObject
   if sWords is not empty then remove the script of sWords from back
   repeat for each key tObject in sScripts
      set the script of tObject to sScripts[tObject]
   end repeat
   if kWindow is among the lines of the openStacks then close stack kWindow
end TestTeardown

private function __Shared pName
   local tFile
   set the itemDelimiter to slash
   put item 1 to -3 of the filename of this me & slash & pName & ".livecodescript" into tFile
   return the long id of stack tFile
end __Shared

-- The pages that the list on the left leads to
private function __Pages
   local tLine, tPages
   -- (each line begins with a dot, a picture, and a few spaces)
   repeat for each line tLine in the text of field "Menu" of card 1 of stack kWindow
      put word 1 to -1 of tLine & return after tPages
   end repeat
   delete the last char of tPages
   return tPages
end __Pages

-- (the words of a card that is not the current one have no size)
private command __GoPage pPage
   lock messages
   go card pPage of stack kWindow
   unlock messages
end __GoPage

on TestEachPageOpensWithoutAnError
   local tPage, tError
   openUnseen kWindow
   TestAssert "the list has its pages", the number of lines of __Pages() >= 16
   repeat for each line tPage in __Pages()
      TestAssert "there is a page" && tPage, there is a card tPage of stack kWindow
      __GoPage tPage
      put empty into tError
      try
         send "preOpenCard" to card tPage of stack kWindow
      catch tError
      end try
      TestDiagnostic tPage & ":" && line 1 of tError
      TestAssert tPage && "opens without an error", tError is empty
   end repeat
   closeUnseen kWindow
end TestEachPageOpensWithoutAnError

on TestTheWordsOfThePagesHaveRoom
   local tPage, tFont, tCut, tLow, tName
   openUnseen kWindow
   repeat for each line tFont in fontsToMeasureIn(kWindow)
      set the itemDelimiter to tab
      setWindowFont kWindow, item 1 of tFont, item 2 of tFont
      set the itemDelimiter to comma
      put the effective textFont of stack kWindow into tName
      repeat for each line tPage in __Pages()
         __GoPage tPage
         put wordsWithoutRoom(kWindow, tPage) into tCut
         if tCut is not empty then TestDiagnostic tPage && tName & ":" && tCut
         TestAssert "the words of" && tPage && "have room in" && tName, tCut is empty
         put wordsThatMeet(kWindow, tPage) into tCut
         -- (the cross that empties the Android SDK's field is in the field)
         filter tCut without "*Clear Android SDK*"
         if tCut is not empty then TestDiagnostic tPage && tName & ":" && tCut
         TestAssert "none of" && tPage && "run into others in" && tName, tCut is empty
         put buttonsTooLow(kWindow, tPage) into tLow
         if tLow is not empty then TestDiagnostic tPage & ":" && tLow
         TestAssert "the buttons of" && tPage && "are high enough in" && tName, tLow is empty
      end repeat
   end repeat
   closeUnseen kWindow
end TestTheWordsOfThePagesHaveRoom

-- Debug Properties: a line is as high as its name, which is 16 points and
-- bold, needs. In Windows' font, the highest of all, that is 22 points
on TestTheNamesOfDebugPropertiesAreWhole
   local tField, tNeeded, tFont, tScript
   put the long id of field "fPREFFS" of card "Debug Properties" of stack kWindow into tField
   put the script of tField into tScript
   TestAssert "the names are 16 points", tScript contains ("of cd fld " & quote & "fPREFFS" & quote & " to 16")
   create stack "PreferencesPagesNames"
   set the defaultStack to "PreferencesPagesNames"
   create field "Names"
   set the text of field "Names" to "[cAppBrowserType]" & return & "[cAppBrowserType]"
   repeat for each item tFont in "Helvetica,DejaVu Sans"
      set the textFont of field "Names" to tFont
      set the textSize of field "Names" to 16
      set the textStyle of field "Names" to "bold"
      put the formattedHeight of line 1 of field "Names" into tNeeded
      TestDiagnostic tFont && "16, bold:" && tNeeded && "of" && the textHeight of tField
      TestAssert "a line has room for" && tFont, tNeeded > 0 and tNeeded <= the textHeight of tField
   end repeat
   TestAssert "a line has room for Windows' font", the fixedLineHeight of tField and the textHeight of tField >= 22
   delete stack "PreferencesPagesNames"
end TestTheNamesOfDebugPropertiesAreWhole

-- Gives the object the script it has, as if this were the system pPlatform
private command __On pPlatform, pObject
   local tScript
   put the long id of pObject into pObject
   if sScripts[pObject] is empty then put the script of pObject into sScripts[pObject]
   put sScripts[pObject] into tScript
   replace "the platform" with quote & pPlatform & quote in tScript
   -- (no programs of the Mac are asked)
   replace "shell(devCmd)" with quote & "installed" & quote in tScript
   replace "oxtIDEDeployIOSSanitizeSystemVersion()" with "150000" in tScript
   replace "      updateSimulators" & return & "      updateSDKs" & return & "   end if" with "   end if" in tScript
   set the script of pObject to tScript
end __On

-- Custom icons for stacks: on a Mac the two signs are on a green bar, and
-- elsewhere they are gray check boxes, without the bright red that said that
-- something was wrong
on TestTheMacsSignsForIcons
   local tCard, tName, tPlatform, tButton
   openUnseen kWindow
   __GoPage "Files & Memory"
   put the long id of card "Files & Memory" of stack kWindow into tCard
   repeat for each item tPlatform in "MacOS,Win32,Linux,Web"
      __On tPlatform, the long id of button "ismac" of tCard
      -- (as they are in the file)
      repeat for each item tName in "ismac,developerTools"
         put the long id of button tName of tCard into tButton
         enable tButton
         set the opaque of tButton to true
         set the foregroundColor of tButton to "white"
      end repeat
      send "checkMacCustIcon" to button "ismac" of tCard
      repeat for each item tName in "ismac,developerTools"
         put the long id of button tName of tCard into tButton
         if tPlatform is "MacOS" then
            TestAssert tPlatform & ":" && tName && "is on green", \
                  the opaque of tButton and the backgroundColor of tButton is "darkgreen" and the foregroundColor of tButton is "white"
            TestAssert tPlatform & ":" && tName && "is ticked", the hilite of tButton and the enabled of tButton
         else
            TestAssert tPlatform & ":" && tName && "is on no bar", \
                  not the opaque of tButton and the backgroundColor of tButton is empty and the foregroundColor of tButton is empty
            TestAssert tPlatform & ":" && tName && "is gray and not ticked", not the hilite of tButton and not the enabled of tButton
         end if
      end repeat
      if tPlatform is not "MacOS" then
         TestAssert tPlatform & ": custom icons cannot be chosen", not the enabled of button "customStackIcon" of tCard
      end if
   end repeat
   closeUnseen kWindow
end TestTheMacsSignsForIcons

-- Mobile Support: the light that is green when iOS apps can be built is
-- there on a Mac alone. Elsewhere it was a gray square without a word
on TestTheLightForIOS
   local tCard, tPlatform
   openUnseen kWindow
   __GoPage "Mobile Support"
   put the long id of card "Mobile Support" of stack kWindow into tCard
   repeat for each item tPlatform in "Win32,MacOS,Linux,Web"
      __On tPlatform, tCard
      send "preOpenCard" to tCard
      TestAssert tPlatform & ": the light for iOS", the visible of graphic "SDK Status" of tCard is (tPlatform is "MacOS")
   end repeat
   closeUnseen kWindow
end TestTheLightForIOS
