script "SmallWindows"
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

-- OXT-Beyond: the IDE's small windows. Words were cut off in Rotate By, in
-- the Menu Builder's "Create a New Menu Bar" and in Plugin Settings, and in
-- Ubuntu's font in Replicate and the icon chooser; buttons and menus were
-- lower than a Mac's, which were cut off; and the groups of three
-- windows had no frame on a Mac. The Tools palette's options cut "Vector
-- Shapes" off, and the Quick Dictionary "Expression"; the words of Restore
-- Development Tools touched the edges of their button. Three windows had no
-- title, so their title bars showed the names they have inside the IDE. And
-- in dark the Menu Builder's arrows and the arrow in one of Replicate's
-- pictures could hardly be seen.

-- Each window's file in Toolset/palettes, and its stack
constant kWindows = "revrotate.livecode:revRotate,revmenumanager.rev:revMenuManager,revmenumanager.rev:revNewMenu,revmenumanager.rev:revMenuDialog,revplugineditor.rev:revPlugInEditor,revaddlibrarystack.livecode:revAddLibraryStack,revmessagewatcher.rev:revSuppressMessages,replicate.oxtstack:revReplicate,reviconchooser.rev:revIconChooser,tools/toolsPopupOptions.oxtstack:toolsPopupOptions,revrestore.livecode:revRestore,../../Plugins/Quick Dictionary.livecode:Quick Dictionary"

-- The windows that had no title
constant kTitled = "tools/revBrushpopup.livecode:revBrushpopup,snippet viewer/revidesnippetviewer.livecode:revIDESnippetViewer,inspector/editors/com.livecode.pi.svgiconfilter.livecode:com.livecode.pi.svgiconfilter"

-- The windows whose groups have the system's frame, and how many
constant kFramed = "revRotate:1,revSuppressMessages:2,revMenuManager:3"

local sWords, sMac, sLoaded

on TestSetup
   local tWindow
   put the mainStacks into sLoaded
   put __Shared("_windowwords") into sWords
   insert the script of sWords into back
   lock messages
   repeat for each item tWindow in kWindows & comma & kTitled
      __Load tWindow
   end repeat
   unlock messages
end TestSetup

on TestTeardown
   local tStack
   if sWords is not empty then remove the script of sWords from back
   if sMac is not empty then remove the script of sMac from back
   put empty into sMac
   lock messages
   repeat for each line tStack in the mainStacks
      if tStack is among the lines of sLoaded then next repeat
      if tStack begins with "rev" or tStack is among the items of "toolsPopupOptions,Quick Dictionary,com.livecode.pi.svgiconfilter" then delete stack tStack
   end repeat
   unlock messages
end TestTeardown

private function __Shared pName
   local tFile
   set the itemDelimiter to slash
   put item 1 to -3 of the filename of this me & slash & pName & ".livecodescript" into tFile
   return the long id of stack tFile
end __Shared

private function __Stack pWindow
   set the itemDelimiter to colon
   return item 2 of pWindow
end __Stack

private command __Load pWindow
   set the itemDelimiter to colon
   if there is a stack (item 2 of pWindow) then exit __Load
   get the number of cards of stack (revEnvironmentToolsetPath() & "/palettes/" & item 1 of pWindow)
end __Load

on TestTheirWordsHaveRoom
   local tWindow, tStack, tFont, tCut
   repeat for each item tWindow in kWindows
      put __Stack(tWindow) into tStack
      TestAssert tStack && "is there", there is a stack tStack
      openUnseen tStack
      repeat for each line tFont in fontsToMeasureIn(tStack)
         set the itemDelimiter to tab
         setWindowFont tStack, item 1 of tFont, item 2 of tFont
         put wordsWithoutRoom(tStack) into tCut
         set the itemDelimiter to comma
         if tCut is not empty then TestDiagnostic tStack && the effective textFont of stack tStack & ":" && tCut
         TestAssert "the words of" && tStack && "have room in" && the effective textFont of stack tStack, tCut is empty
      end repeat
      closeUnseen tStack
   end repeat
end TestTheirWordsHaveRoom

on TestTheirTitleBarsHaveWords
   local tWindow, tStack
   repeat for each item tWindow in kTitled
      put __Stack(tWindow) into tStack
      TestDiagnostic tStack & ":" && the title of stack tStack
      TestAssert tStack && "has a title of its own", the title of stack tStack is not empty and the title of stack tStack is not tStack
   end repeat
end TestTheirTitleBarsHaveWords

on TestTheirButtonsAreAsHighAsAMacs
   local tWindow, tStack, tLow
   repeat for each item tWindow in kWindows
      put __Stack(tWindow) into tStack
      put buttonsTooLow(tStack) into tLow
      if tLow is not empty then TestDiagnostic tStack & ":" && tLow
      TestAssert "the buttons of" && tStack && "are high enough", tLow is empty
   end repeat
end TestTheirButtonsAreAsHighAsAMacs

-- The arrows of the Menu Builder and Replicate, by their pictures: when the
-- window opens, its card gives them those of the appearance
on TestTheirArrowsAreSeenInTheDark
   local tWindow, tStack, tCard, tScript, tOpening, tIcon, tShown, tExpected, tDark, i
   repeat for each item tWindow in "revMenuManager:203282 203284 203285 203283 203281,revReplicate:200721"
      set the itemDelimiter to colon
      put item 1 of tWindow into tStack
      put item 2 of tWindow into tExpected
      set the itemDelimiter to comma
      put the long id of card 1 of stack tStack into tCard
      put the script of tCard into tScript
      put char offset("on preOpenStack", tScript) to offset("end preOpenStack", tScript) of tScript into tOpening
      TestAssert tStack && "asks for its pictures when it opens", tOpening contains "oxtIDEIconsForAppearance"
      repeat for each item tDark in "true,false"
         revIDEIconsForAppearance tCard, tDark
         put empty into tShown
         repeat with i = 1 to the number of buttons of tCard
            put the icon of button i of tCard & space after tShown
         end repeat
         repeat for each word tIcon in tExpected
            if tDark then add 1000000 to tIcon
            TestAssert tStack & ", dark" && tDark & ": picture" && tIcon && "is shown", tIcon is among the words of tShown
         end repeat
      end repeat
   end repeat
   revIDEIconsForAppearance the long id of card 1 of stack "revMenuManager"
   revIDEIconsForAppearance the long id of card 1 of stack "revReplicate"
end TestTheirArrowsAreSeenInTheDark

-- How many groups of the window are framed as the system frames them, and
-- how many plainly
private function __Frames pStack
   local tGroup, tSystem, tPlain, i
   put 0 into tSystem
   put 0 into tPlain
   repeat with i = 1 to the number of groups of card 1 of stack pStack
      put the long id of group i of card 1 of stack pStack into tGroup
      if not the showBorder of tGroup then next repeat
      if the threeD of tGroup then add 1 to tSystem
      if not the threeD of tGroup and the borderWidth of tGroup is 1 and the borderColor of tGroup is "128,128,128" then add 1 to tPlain
   end repeat
   return tSystem & comma & tPlain
end __Frames

on TestTheirGroupsHaveAFrameOnAMac
   local tFramed, tStack, tCount
   put __Shared("_macdesktop") into sMac
   insert the script of sMac into back
   repeat for each item tFramed in kFramed
      set the itemDelimiter to colon
      put item 1 of tFramed into tStack
      put item 2 of tFramed into tCount
      set the itemDelimiter to comma
      TestAssert tStack & "'s groups have the system's frame in its file", __Frames(tStack) is tCount & ",0"
      set the visible of stack tStack to false
      open stack tStack
      wait 100 milliseconds with messages
      TestDiagnostic tStack && __Frames(tStack)
      TestAssert "and a plain one when it opens on a Mac", __Frames(tStack) is "0," & tCount
      lock messages
      close stack tStack
      set the visible of stack tStack to true
      unlock messages
   end repeat
end TestTheirGroupsHaveAFrameOnAMac
