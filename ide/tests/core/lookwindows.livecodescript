script "CoreLookWindows"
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


-- OXT-Beyond Experimental: the IDE's own windows in the colour chosen for
-- it (oxtIDEColors): the toolbar with its menus, the Tools palette and the
-- Script Editor, each in both of its looks where it has two. In another
-- colour nothing in them is purple; back in the default they are, control
-- by control and picture by picture, what they were.
-- (tools/ci/ui-tour.livecodescript looks at them on a real screen.)

constant kEditor = "TestLookWindowsEditor"
constant kInspected = "TestLookWindowsInspected"
-- The purples, and the orange and the blue, that the choice takes the place
-- of: of the toolbar and the palette in the light and the dark
constant kPurples = "124,58,237;237,233,254;221,214,254;46,16,101;59,25,128;167,139,250;79,70,229;255,140,0"

local sChoice, sOwn, sLooks, sBar, sTools

on TestSetup
   put oxtIDEGetPreference("cIDELookAccent") into sChoice
   put oxtIDEGetPreference("cIDELookOwnColor") into sOwn
   put oxtIDEGetPreference("revMenubar_look") into sLooks["revMenubar_look"]
   put oxtIDEGetPreference("revTools_look") into sLooks["revTools_look"]
   put oxtIDEPaletteToStackName("menubar") into sBar
   put oxtIDEPaletteToStackName("tools") into sTools
   __Choose "Default"
end TestSetup

on TestTeardown
   local tName
   remove the script of stack "revseutilities" from back
   if there is a stack kEditor then
      set the behavior of stack kEditor to empty
      delete stack kEditor
   end if
   __CloseTheInspectors
   if there is a stack kInspected then
      choose browse tool
      oxtIDESetUnedited kInspected
      delete stack kInspected
   end if
   repeat for each key tName in sLooks
      __Look tName, sLooks[tName]
   end repeat
   oxtIDESetPreference "cIDELookOwnColor", sOwn
   if sChoice is empty then
      __Choose "Default"
   else
      __Choose sChoice
   end if
end TestTeardown

private command __Choose pName
   oxtIDESetLookAccent pName
   -- (the windows hear of it once this has ended)
   TestSendWaitingMessages
end __Choose

-- A window that is made, or made again, does some of it a little later
private command __Settle pTime
   wait pTime milliseconds with messages
   TestSendWaitingMessages
end __Settle

private command __Look pPreference, pLook
   if oxtIDEGetPreference(pPreference) is not pLook then
      oxtIDESetPreference pPreference, pLook
      TestSendWaitingMessages
   end if
end __Look

-- Every control of a window with the colours that it has of its own, and a
-- picture with what it shows, a line each
private function __Seen pStack
   local tList, tControl, tColors, tName, i
   lock screen
   repeat with i = 1 to the number of controls of card 1 of stack pStack
      put the long id of control i of card 1 of stack pStack into tControl
      put the foregroundColor of tControl && the backgroundColor of tControl && the hiliteColor of tControl && the borderColor of tControl && \
            the focusColor of tControl && the topColor of tControl && the bottomColor of tControl into tColors
      if word 1 of tControl is "image" then
         put space & base64Encode(md5Digest(the text of tControl)) after tColors
      end if
      put the short name of tControl into tName
      -- (one without a name is called by its id, which is another one each
      -- time the palette is made)
      if word 2 of tName is "id" then put word 1 of tName into tName
      put word 1 of tControl && tName & tab & tColors & return after tList
   end repeat
   unlock screen
   -- (the classic palette is not always made in the same order)
   sort lines of tList
   return tList
end __Seen

-- The lines of pList that have one of the purples
private function __Purple pList
   local tLine, tPurple, tFound
   repeat for each line tLine in pList
      set the itemDelimiter to ";"
      repeat for each item tPurple in kPurples
         if space & tPurple & space is in space & replaceText(tLine, tab, space) & space then
            put tLine & return after tFound
            exit repeat
         end if
      end repeat
      set the itemDelimiter to comma
   end repeat
   return tFound
end __Purple

-- The window in its stock colours, in another and in its stock colours
-- again
private command __ThereAndBack pStack, pWhat
   local tBefore, tThere, tAfter, tFound, i
   put __Seen(pStack) into tBefore
   TestAssert pWhat & ": it has controls", the number of lines of tBefore > 20
   __Choose "Teal"
   put __Seen(pStack) into tThere
   TestAssert pWhat & ": it is another", tThere is not tBefore
   put __Purple(tThere) into tFound
   TestAssert pWhat & ": nothing in it is purple", tFound is empty
   if tFound is not empty then TestDiagnostic line 1 to 10 of tFound
   __Choose "Default"
   put __Seen(pStack) into tAfter
   TestAssert pWhat & ": by default it is what it was", tAfter is tBefore
   if tAfter is not tBefore then
      repeat with i = 1 to the number of lines of tBefore
         if line i of tBefore is not line i of tAfter then
            TestDiagnostic line i of tBefore && "|" && line i of tAfter
            exit repeat
         end if
      end repeat
   end if
end __ThereAndBack

on TestTheToolsPalette
   local tDark
   __Look "revTools_look", "modern"
   __ThereAndBack sTools, "the modern palette"
   __Choose "Teal"
   put the cUsingTheme of stack sTools is "dark" into tDark
   TestAssert "its top", the backgroundColor of graphic "tmHeadBg" of stack sTools is oxtIDELookColor("head", tDark)
   TestAssert "the strip for Run and Edit", the backgroundColor of graphic "tmSegBg" of stack sTools is oxtIDELookColor("headTile", tDark)
   TestAssert "the tile under the pointer", the backgroundColor of graphic "tool_hover" of stack sTools is oxtIDELookColor("hover", tDark)
   TestAssert "the names of the sections", the textColor of field "tmCapLabel:widget" of stack sTools is oxtIDELookColor("mark", tDark)
end TestTheToolsPalette

on TestTheClassicToolsPalette
   __Look "revTools_look", "classic"
   __ThereAndBack sTools, "the classic palette"
end TestTheClassicToolsPalette

on TestTheToolbar
   local tLook, tGroup
   repeat for each item tLook in "modern,classic"
      __Look "revMenubar_look", tLook
      put the long id of group "revMenuBar" of stack sBar into tGroup
      TestAssert tLook & ": the menus are lit in the system's colour by default", the hiliteColor of tGroup is empty and the focusColor of tGroup is empty
      __ThereAndBack sBar, "the" && tLook && "toolbar"
      __Choose "Teal"
      TestAssert tLook & ": and in the one chosen", the hiliteColor of tGroup is oxtIDELookColor("selection") and the focusColor of tGroup is oxtIDELookColor("selection")
      __Choose "Default"
      TestAssert tLook & ": and in the system's again", the hiliteColor of tGroup is empty and the focusColor of tGroup is empty
   end repeat
end TestTheToolbar

-- View > IDE Color: the choices with the one made marked, and a pick
on TestTheMenu
   local tLines, tLine, tPick
   __Choose "Teal"
   put __ColorMenu() into tLines
   TestAssert "each choice is in it, by the name shown", \
         tLines is replaceText("!nPurple,!nBlue,!nSky,!cTeal,!nGreen,!nGold,!nOrange,!nRed,!nRose,!nPink,!nGray,-,Choose Your Own...", comma, return)
   if line 4 of tLines is not "!cTeal" then TestDiagnostic tLines
   repeat for each line tLine in "Gray|Grey" & return & "Gold|Gold" & return & "Purple|Default"
      set the itemDelimiter to "|"
      put item 1 of tLine into tPick
      dispatch "oxtMenubarViewMenuPick" to stack sBar with "IDE Color|" & tPick
      TestAssert "a pick of" && tPick, oxtIDELookAccent() is item 2 of tLine
      set the itemDelimiter to comma
      TestSendWaitingMessages
   end repeat
   TestAssert "the mark is on that", "!cPurple" is among the lines of __ColorMenu() and "!cTeal" is not among the lines of __ColorMenu()
   -- a colour of one's own is one of them once there has been one
   __Choose "0,90,160"
   TestAssert "one's own", "!cYour own" is among the lines of __ColorMenu()
   __Choose "Red"
   TestAssert "one's own, to come back to", "!nYour own" is among the lines of __ColorMenu()
   dispatch "oxtMenubarViewMenuPick" to stack sBar with "IDE Color|Your own"
   TestAssert "a pick of it", oxtIDELookAccent() is "Own" and oxtIDELookOwnColor() is "0,90,160"
end TestTheMenu

-- The lines of the submenu IDE Color of the menu View
private function __ColorMenu
   local tView, tLine, tIn, tLines
   dispatch function "oxtMenubarBuildMenu" to stack sBar with "View"
   put the result into tView
   repeat for each line tLine in tView
      if tLine is "IDE Color" then
         put true into tIn
      else if tIn is true then
         if char 1 of tLine is not tab then exit repeat
         put char 2 to -1 of tLine & return after tLines
      end if
   end repeat
   return char 1 to -2 of tLines
end __ColorMenu

-- The Script Editor's menu bar and its two lists of handlers, which hear of
-- a choice and are in it from the start
on TestTheScriptEditor
   local tBehavior, tGroup, tSide, tDrop, tStock
   put TestGetIDERepositoryPath() & "/Toolset/palettes/script editor/behaviors/revsestackbehavior.livecodescript" into tBehavior
   create invisible stack kEditor
   set the defaultStack to kEditor
   create group "Menubar"
   set the menubar of stack kEditor to "Menubar"
   create group "Left Bar"
   create field "handlers" in group "Left Bar"
   create group "Handler List"
   create field "Handlers" in group "Handler List"
   set the behavior of stack kEditor to the long id of stack tBehavior
   -- (the window's helpers, which are behind it in the real one)
   insert the script of stack "revseutilities" into back
   put the long id of group "Menubar" of stack kEditor into tGroup
   put the long id of field 1 of group "Left Bar" of stack kEditor into tSide
   put the long id of field 1 of group "Handler List" of stack kEditor into tDrop
   oxtIDESetPreference "cIDELookAccent", "Teal"
   dispatch "ideLookColorChanged" to stack kEditor with "Teal"
   TestAssert "its menus are lit in the colour chosen", the hiliteColor of tGroup is oxtIDELookColor("selection")
   TestAssert "the chosen handler at the side", the hiliteColor of tSide is not empty
   -- (the words on it are white, and on a Mac the field's own)
   TestAssert "the chosen handler in the list that drops down", the hiliteColor of tDrop is not empty and \
         (the hiliteColor of tDrop is oxtIDELookColor("selection") or the platform is "MacOS")
   put the hiliteColor of tSide into tStock
   oxtIDESetPreference "cIDELookAccent", empty
   dispatch "ideLookColorChanged" to stack kEditor with "Default"
   TestAssert "and by default in the system's", the hiliteColor of tGroup is empty
   TestAssert "the handler at the side too", the hiliteColor of tSide is not tStock and the hiliteColor of tSide is not empty
   TestAssert "the one in the list that drops down is in the system's", the hiliteColor of tDrop is empty
   -- (a window without a menu bar)
   set the menubar of stack kEditor to empty
   dispatch "ideLookColorChanged" to stack kEditor with "Default"
   TestAssert "no menu bar is no error", true
end TestTheScriptEditor

private command __CloseTheInspectors
   local tStack
   repeat for each line tStack in the openStacks
      if tStack begins with "revPropertyInspector" then
         set the cLocked of stack tStack to false
         close stack tStack
      end if
   end repeat
end __CloseTheInspectors

-- The widget that edits pProperty in the open Inspector, or empty
private function __WidgetFor pProperty
   local tStack, tName, i
   repeat for each line tStack in the openStacks
      if tStack begins with "revPropertyInspector" then exit repeat
      put empty into tStack
   end repeat
   if tStack is empty then return empty
   repeat with i = 1 to the number of groups of stack tStack
      put empty into tName
      try
         put the editorProperty["property_name"] of group i of stack tStack into tName
      end try
      if tName is pProperty then return the long id of widget 1 of group i of stack tStack
   end repeat
   return empty
end __WidgetFor

-- The Property Inspector's buttons for the alignment and the style of text:
-- the one that is on is in the colour, when the section is opened and when
-- the choice is made while it is open
on TestTheInspector
   local tStack, tStock, tProperty
   create stack kInspected
   set the rect of stack kInspected to 60,60,360,260
   set the defaultStack to kInspected
   create field "Words"
   set the textAlign of field "Words" to "center"
   choose pointer tool
   __CloseTheInspectors
   oxtIDESelectObjects the long id of field "Words" of stack kInspected
   __Settle 200
   oxtIDEInspectObjects the long id of field "Words" of stack kInspected
   __Settle 500
   repeat for each line tStack in the openStacks
      if tStack begins with "revPropertyInspector" then
         dispatch "inspectorSectionChanged" to stack tStack with "Text"
         exit repeat
      end if
   end repeat
   __Settle 500
   repeat for each item tProperty in "textAlign,textStyle"
      TestAssert tProperty && "has its buttons", __WidgetFor(tProperty) is not empty
      if __WidgetFor(tProperty) is empty then exit TestTheInspector
      put the hiliteColor of __WidgetFor(tProperty) into tStock[tProperty]
   end repeat
   __Choose "Teal"
   __Settle 300
   repeat for each item tProperty in "textAlign,textStyle"
      TestAssert "its button that is on is in the colour:" && tProperty, the hiliteColor of __WidgetFor(tProperty) is oxtIDELookColor("solid") and oxtIDELookColor("solid") is not tStock[tProperty]
   end repeat
   TestAssert "the same button is on", the hilitedItemNames of __WidgetFor("textAlign") is "center"
   __Choose "Default"
   __Settle 300
   repeat for each item tProperty in "textAlign,textStyle"
      TestAssert "and by default as it was:" && tProperty, the hiliteColor of __WidgetFor(tProperty) is tStock[tProperty]
   end repeat
end TestTheInspector

-- The pictures in the Extension Manager's rows
on TestTheExtensionManager
   local tStack, tStock
   oxtIDEOpenPalette "extension manager"
   __Settle 500
   put oxtIDEPaletteToStackName("extension manager") into tStack
   put __RowPictures(tStack) into tStock
   TestAssert "it has rows with pictures, all of one colour", the number of lines of tStock is 1 and tStock is not empty
   __Choose "Teal"
   __Settle 300
   TestAssert "they are in the colour", __RowPictures(tStack) is oxtIDELookColor("softInk")
   if __RowPictures(tStack) is not oxtIDELookColor("softInk") then TestDiagnostic __RowPictures(tStack)
   __Choose "Default"
   __Settle 300
   TestAssert "and by default what they were", __RowPictures(tStack) is tStock
   close stack tStack
end TestTheExtensionManager

-- The chosen row of the Project Browser. An open one hears of a choice; one
-- that was open and is closed again still hears of it too, but has nothing
-- to draw, and is in the colour when it opens
on TestTheProjectBrowser
   local tStack, tStock
   put oxtIDEPaletteToStackName("project browser") into tStack
   oxtIDEOpenPalette "project browser"
   __Settle 300
   put __RowHilite(tStack) into tStock
   __Choose "Teal"
   TestAssert "the chosen row is in the colour", __RowHilite(tStack) is oxtIDEColor("dataView_HiliteColor") and __RowHilite(tStack) is not tStock
   __Choose "Default"
   TestAssert "and by default what it was", __RowHilite(tStack) is tStock
   close stack tStack
   __Settle 100
   __Choose "Red"
   TestAssert "a closed one is not drawn again", __RowHilite(tStack) is tStock
   oxtIDEOpenPalette "project browser"
   __Settle 300
   TestAssert "and is in the colour when it opens", __RowHilite(tStack) is oxtIDEColor("dataView_HiliteColor") and __RowHilite(tStack) is not tStock
   close stack tStack
end TestTheProjectBrowser

-- The colour that the rows of the Project Browser are given for the one that
-- is chosen
private function __RowHilite pStack
   return the viewProp["hilite color"] of group "objectList" of stack pStack
end __RowHilite

-- The colours of the pictures in the list's rows, each once, a line each
private function __RowPictures pStack
   local tList, tColors, i
   put the long id of group "extensionList" of card "list" of stack pStack into tList
   repeat with i = 1 to the number of widgets of tList
      if the short name of widget i of tList is "svgicon" then
         if the foregroundColor of widget i of tList is not among the lines of tColors then
            put the foregroundColor of widget i of tList & return after tColors
         end if
      end if
   end repeat
   return char 1 to -2 of tColors
end __RowPictures
