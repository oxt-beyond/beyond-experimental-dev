script "SearchHeadings"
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

-- OXT-Beyond: the headings over the results of Find and Replace (the stack
-- revSearch of Toolset/palettes) are words. Their buttons had the icon 99999
-- saved, to say "no icon", and the engine looks for the number of an icon in
-- every open stack: once one had an image with that number, as the
-- Extension Manager had when it was opened for the first time, the headings
-- showed it, a red warning triangle.

constant kImages = "SearchHeadingsTestImages"
constant kIconProperties = "icon,armedIcon,disabledIcon,hiliteIcon,visitedIcon,hoverIcon"

local sStack

on TestSetup
   put revIDEPaletteToStackName("search") into sStack
end TestSetup

on TestTeardown
   if sStack is not empty and there is a stack sStack then close stack sStack
   if there is a stack kImages then delete stack kImages
end TestTeardown

-- The window opened anew, as a button looks for its icon when it opens
private command __Open
   if there is a stack sStack then close stack sStack
   wait 100 milliseconds with messages
   revIDEOpenPalette "search"
   wait 300 milliseconds with messages
end __Open

-- The pictures of the four headings and of the button at their right end
private function __Pictures
   local tCard, tPicture, tPictures, tID
   put the long id of card 1 of stack sStack into tCard
   repeat for each item tID in the short id of button "Type" of tCard & comma & \
         the short id of button "Name" of group "Tabs" of tCard & comma & \
         the short id of button "Card" of tCard & comma & \
         the short id of button "Stack" of tCard & ",1183"
      export snapshot from button id tID of tCard to tPicture as PNG
      put tID && base64Encode(tPicture) & return & return after tPictures
   end repeat
   return tPictures
end __Pictures

on TestSearchHeadingsStayWords
   local tBefore, tAfter, tDefault
   __Open
   put __Pictures() into tBefore

   put the defaultStack into tDefault
   lock messages
   create invisible stack kImages
   set the defaultStack to kImages
   create image "warning"
   set the filename of image "warning" to \
         revIDESpecialFolderPath("toolset") & "/resources/supporting_files/images/warning.png"
   set the id of image "warning" to 99999
   set the defaultStack to tDefault
   unlock messages
   TestAssert "there is an image with the number that the buttons had", \
         there is an image id 99999 of stack kImages and the width of image id 99999 of stack kImages > 0

   __Open
   put __Pictures() into tAfter
   set the caseSensitive to true
   TestAssert "the headings look the same when a stack has an image with that number", tBefore is tAfter
end TestSearchHeadingsStayWords

on TestSearchIconsAreItsOwn
   local tCard, tIcons, tProperty, tIcon, tStrange, i
   __Open
   put the long id of card 1 of stack sStack into tCard
   put revIDESpecialFolderPath("toolset") & "/palettes/revicons.rev" into tIcons
   repeat with i = 1 to the number of buttons of tCard
      repeat for each item tProperty in kIconProperties
         do "put the" && tProperty && "of button i of tCard into tIcon"
         if tIcon is empty or tIcon is 0 then next repeat
         if there is an image id tIcon of stack sStack then next repeat
         if there is an image id tIcon of stack tIcons then next repeat
         put the name of button i of tCard & ":" && tProperty && tIcon & return after tStrange
      end repeat
   end repeat
   TestDiagnostic tStrange
   TestAssert "every icon of Find and Replace is an image of its own or one of the IDE's", tStrange is empty
end TestSearchIconsAreItsOwn
