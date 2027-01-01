script "PreferencesAppearance"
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

-- OXT-Beyond: the Preferences, and the two windows that are substacks of
-- their stack, Custom Script Colors and the gallery of recent stacks.

constant kWindow = "revPreferencesGUI"
constant kDarkOffset = 1000000

local sDark

on TestTeardown
   local tStack
   __Dark false
   repeat for each item tStack in "CustomScriptCol,RecentStacksAsGallery"
      if tStack is among the lines of the openStacks then close stack tStack
   end repeat
   if kWindow is among the lines of the openStacks then close stack kWindow
end TestTeardown

-- the dark appearance is stood in for (_darkdesktop.livecodescript)
private command __Dark pDark
   local tFile
   if sDark is not empty then remove the script of sDark from back
   put empty into sDark
   if pDark then
      set the itemDelimiter to slash
      put item 1 to -3 of the filename of this me & "/_darkdesktop.livecodescript" into tFile
      put the long id of stack tFile into sDark
      insert the script of sDark into back
   end if
end __Dark

-- The stack's preOpenStack runs when one of its substacks opens. They have
-- no list of sections, and it stopped with an error there.
on TestTheSubstacksOpen
   local tStack, tError
   get the short name of stack kWindow
   repeat for each item tStack in "CustomScriptCol,RecentStacksAsGallery"
      TestAssert tStack && "is there", there is a stack tStack
      put empty into tError
      try
         send "preOpenStack" to card 1 of stack tStack
      catch tError
      end try
      TestDiagnostic tStack & ":" && line 1 of tError
      TestAssert tStack && "opens without an error", tError is empty
   end repeat
end TestTheSubstacksOpen

-- The button that reads the recent stacks again: a light picture on a dark
-- window, and a dark one on a light window
on TestTheRefreshButton
   local tDark
   get the short name of stack kWindow
   lock messages
   open stack "RecentStacksAsGallery"
   unlock messages
   set the defaultStack to "RecentStacksAsGallery"
   repeat for each item tDark in "true,false"
      __Dark tDark
      dispatch "redrawMainGroup" to card 1 of stack "RecentStacksAsGallery"
      TestAssert "dark" && tDark & ": the picture of the button Refresh", \
            (the icon of button "Refresh" of card 1 of stack "RecentStacksAsGallery" is 225202) is tDark
   end repeat
end TestTheRefreshButton

-- Mobile Support: the place of the Android SDK is on the window itself, and
-- the button that empties its field is a picture alone, in the dark
-- appearance one with no white square around it
on TestMobileSupport
   local tButton, tCard
   get the short name of stack kWindow
   put the long id of card "Mobile Support" of stack kWindow into tCard
   put the long id of button id 1293 of tCard into tButton
   TestAssert "the group of the Android SDK is on the window", not the opaque of group id 1289 of tCard
   TestAssert "the button that empties its field is its picture", \
         not the opaque of tButton and not the showBorder of tButton and not the threeD of tButton
   -- (as the window does when it opens)
   __Dark true
   revIDEIconsForAppearance tCard
   TestAssert "dark: it has the picture for the dark", the icon of tButton is kDarkOffset + 205493
   __Dark false
   dispatch "revIDEIconsForAppearance" to stack "revIDELibrary" with tCard, false
   TestAssert "light: and its own in the light", the icon of tButton is 205493
end TestMobileSupport

-- As the window opens, its script asks for both: the pictures of Mobile
-- Support, and on macOS a frame that is seen all round for its fields
on TestTheWindowAsksForThem
   local tScript
   put the script of stack kWindow into tScript
   TestAssert "the pictures of Mobile Support", \
         tScript contains "oxtIDEIconsForAppearance the long id of card " & quote & "Mobile Support" & quote & " of me"
   TestAssert "the frames of the fields", tScript contains "oxtIDEPlainFieldFrames the long id of me"
end TestTheWindowAsksForThem
