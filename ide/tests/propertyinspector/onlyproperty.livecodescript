script "InspectorRowOfOneProperty"
/*
Copyright (C) 2026 OXT-Beyond contributors.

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

-- OXT-Beyond: a row of the Inspector that has only one property of its
-- group shows that property's value. A row is named after its group
-- ("Background fill", a color and a pattern), but after its property when
-- that is the only one ("Fill color"): an image has the eight colors and
-- no patterns, and so has a selection of an image and a button. The values
-- came under the group's name alone, which no such row has, so every color
-- of an image showed the swatch's own pale green, whatever the image had,
-- and Clear could not be clicked (0.2.9 and LiveCode Community 9.6.3).

constant kStack = "TestInspectorOnlyProperty"
-- an image's colors, each with a color of its own for the test
constant kColors = "foregroundColor=10,20,30;backgroundColor=200,40,50;hiliteColor=60,170,80;borderColor=90,100,210;topColor=220,130,40;bottomColor=50,160,170;shadowColor=180,90,200;focusColor=120,220,30"

on TestSetup
   create stack kStack
   set the rect of stack kStack to 60,60,360,260
   set the defaultStack to kStack
   create image "Picture"
   set the rect of image "Picture" to 20,20,120,120
   create button "Push"
   set the rect of button "Push" to 140,20,240,50
end TestSetup

on TestTeardown
   __CloseInspectors
   choose browse tool
   if kStack is among the lines of the mainStacks then
      revIDESetUnedited kStack
      delete stack kStack
   end if
end TestTeardown

private command __CloseInspectors
   local tStack
   repeat for each line tStack in the openStacks
      if tStack begins with "revPropertyInspector" then
         set the cLocked of stack tStack to false
         close stack tStack
      end if
   end repeat
end __CloseInspectors

-- The Inspector open on pObjects at its Colors, or empty
private function __Colors pObjects
   local tStack
   __CloseInspectors
   go stack kStack
   choose pointer tool
   revIDESelectObjects pObjects
   wait 200 milliseconds with messages
   revIDEInspectObjects pObjects
   wait 500 milliseconds with messages
   repeat for each line tStack in the openStacks
      if tStack begins with "revPropertyInspector" then
         dispatch "inspectorSectionChanged" to stack tStack with "Colors"
         wait 500 milliseconds with messages
         return tStack
      end if
   end repeat
   return empty
end __Colors

-- The editor of pProperty in the Inspector pInspector, or empty
private function __Editor pInspector, pProperty
   local i, tName
   repeat with i = 1 to the number of groups of stack pInspector
      put empty into tName
      try
         put the editorProperty["property_name"] of group i of stack pInspector into tName
      end try
      if tName is pProperty then return the long id of group i of stack pInspector
   end repeat
   return empty
end __Editor

private function __ImageID
   return the long id of image "Picture" of card 1 of stack kStack
end __ImageID

private function __ButtonID
   return the long id of button "Push" of card 1 of stack kStack
end __ButtonID

-- What the editor of pProperty shows: its value, and "inherited" or
-- "different" when it says so
private function __Shown pInspector, pProperty
   local tEditor
   put __Editor(pInspector, pProperty) into tEditor
   if tEditor is empty then return "no row"
   if the editorConflicted of tEditor is true then return "different"
   if the editorEffective of tEditor is true then return "inherited"
   return the editorValue of tEditor
end __Shown

on TestAnImageShowsItsColors
   local tInspector, tColor, tProperty, tShown, tSwatch
   set the itemDelimiter to "="
   repeat for each line tColor in replaceText(kColors, ";", return)
      put item 1 of tColor into tProperty
      set the tProperty of image "Picture" of card 1 of stack kStack to item 2 of tColor
   end repeat
   put __Colors(__ImageID()) into tInspector
   TestAssert "the Inspector opens", tInspector is not empty
   if tInspector is empty then exit TestAnImageShowsItsColors
   repeat for each line tColor in replaceText(kColors, ";", return)
      put item 1 of tColor into tProperty
      put __Shown(tInspector, tProperty) into tShown
      TestDiagnostic tProperty && "is" && item 2 of tColor & ", the row shows" && tShown
      TestAssert "an image's" && tProperty && "is shown", tShown is item 2 of tColor
      -- (the swatch's color has an alpha too)
      put the swatchColor of control 1 of __Editor(tInspector, tProperty) into tSwatch
      TestAssert "and so is its swatch", tSwatch is item 2 of tColor & ",255"
   end repeat
   TestAssert "Clear can be clicked for an image's own color", \
         the editorClearable of __Editor(tInspector, "backgroundColor") is true
end TestAnImageShowsItsColors

-- An image with no color of its own shows none: neither the swatch's own
-- pale green nor the color of the image inspected before
on TestAnImageWithNoColorOfItsOwn
   local tInspector, tEditor
   put __Colors(__ImageID()) into tInspector
   if tInspector is empty then
      TestAssert "the Inspector opens", false
      exit TestAnImageWithNoColorOfItsOwn
   end if
   put __Editor(tInspector, "borderColor") into tEditor
   TestDiagnostic "the swatch is" && quote & the swatchColor of control 1 of tEditor & quote
   TestAssert "an image with no color of its own shows none", the swatchColor of control 1 of tEditor is empty
   TestAssert "and there is none to clear", the editorClearable of tEditor is false
end TestAnImageWithNoColorOfItsOwn

-- An image and a button have the colors in common and no patterns, so the
-- rows have one property each here too
on TestWhatAnImageAndAButtonShare
   local tInspector
   set the backgroundColor of image "Picture" of card 1 of stack kStack to "200,40,50"
   set the backgroundColor of button "Push" of card 1 of stack kStack to "200,40,50"
   set the borderColor of image "Picture" of card 1 of stack kStack to "1,2,3"
   set the borderColor of button "Push" of card 1 of stack kStack to "4,5,6"
   put __Colors(__ImageID() & return & __ButtonID()) into tInspector
   if tInspector is empty then
      TestAssert "the Inspector opens", false
      exit TestWhatAnImageAndAButtonShare
   end if
   TestDiagnostic "backgroundColor:" && __Shown(tInspector, "backgroundColor") & ", borderColor:" && \
         __Shown(tInspector, "borderColor")
   TestAssert "the color that both have is shown", __Shown(tInspector, "backgroundColor") is "200,40,50"
   TestAssert "a color that differs is shown as different", __Shown(tInspector, "borderColor") is "different"
end TestWhatAnImageAndAButtonShare

-- A button has a pattern for each color: the row has both, is named after
-- their group, and shows both as it did
on TestAButtonsRowsAreAsTheyWere
   local tInspector, tRow
   set the backgroundColor of button "Push" of card 1 of stack kStack to "200,40,50"
   set the borderPattern of button "Push" of card 1 of stack kStack to 1012
   put __Colors(__ButtonID()) into tInspector
   if tInspector is empty then
      TestAssert "the Inspector opens", false
      exit TestAButtonsRowsAreAsTheyWere
   end if
   put the short name of the owner of __Editor(tInspector, "backgroundColor") into tRow
   TestAssert "a color and its pattern are in one row", \
         tRow is "Background fill" and \
         the short name of the owner of __Editor(tInspector, "backgroundPattern") is tRow
   TestAssert "the color is shown", __Shown(tInspector, "backgroundColor") is "200,40,50"
   TestDiagnostic "borderPattern:" && __Shown(tInspector, "borderPattern")
   TestAssert "the pattern is shown", __Shown(tInspector, "borderPattern") is 1012
end TestAButtonsRowsAreAsTheyWere
