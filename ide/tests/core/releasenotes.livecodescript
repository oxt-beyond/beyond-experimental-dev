script "CoreReleaseNotes"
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

-- OXT-Beyond: the side of the Release Notes window. A long version, such as
-- "0.2.10-experimental.1", reached into its date on a Mac; and the words in
-- the search box, the same box as on Home's pages and in Community Stacks,
-- stood five points above its middle.

constant kWindow = "revReleaseNotes"
constant kKit = "revLearnKit"
constant kStack = "TestReleaseNotesStack"
constant kFolders = "/Toolset,/Toolset/palettes,/Toolset/palettes/updates,/Toolset/palettes/updates/notes"
constant kChanges = "/Toolset/palettes/updates/notes/CHANGELOG.md"

local sLoaded, sFolder, sWords

on TestSetup
   local tFolder
   put the mainStacks into sLoaded
   put the long id of stack (item 1 to -3 of the filename of this me & "/_windowwords.livecodescript") into sWords
   insert the script of sWords into back
   put specialFolderPath("temporary") & slash & "oxt-release-notes-" & the milliseconds into sFolder
   create folder sFolder
   repeat for each item tFolder in kFolders
      create folder (sFolder & tFolder)
   end repeat
   get the number of cards of stack (revEnvironmentToolsetPath() & "/palettes/learn/revlearnkit.livecodescript")
   -- (a window that has been open knows its fields by the file it came from.
   -- Here it gets another, and the IDE would ask, in a window that nobody
   -- answers, what to do with the stack that has the first one's name)
   if kWindow is among the lines of the mainStacks then
      lock messages
      delete stack kWindow
      unlock messages
   end if
end TestSetup

on TestTeardown
   local tStack, i
   if sWords is not empty then remove the script of sWords from back
   if kWindow is among the lines of the openStacks then close stack kWindow
   repeat for each item tStack in kWindow & comma & kKit & comma & kStack
      -- (the window in any case: it was filled from a folder that is gone now,
      -- and its columns are those of the releases it was built with)
      if tStack is among the lines of the mainStacks and (tStack is kWindow or tStack is not among the lines of sLoaded) then delete stack tStack
   end repeat
   if there is a file (sFolder & kChanges) then delete file (sFolder & kChanges)
   repeat with i = the number of items of kFolders down to 1
      delete folder (sFolder & item i of kFolders)
   end repeat
   delete folder sFolder
end TestTeardown

-- The window, with the releases pVersions in its list of changes. (It looks
-- for that list in a folder beside its own file.)
private command __Open pVersions
   local tVersion, tChanges
   repeat for each item tVersion in pVersions
      put "## " & tVersion && "(2026-12-28, pre-release)" & return & return & "- A window: a change" & return & return after tChanges
   end repeat
   put tChanges into url ("binfile:" & sFolder & kChanges)
   if there is not a stack kWindow then get the number of cards of stack (revEnvironmentToolsetPath() & "/palettes/updates/revreleasenotes.livecodescript")
   set the filename of stack kWindow to sFolder & "/Toolset/palettes/updates/revreleasenotes.livecodescript"
   dispatch "revReleaseNotesShow" to stack kWindow
   TestAssert "the window opens:" && pVersions, the mode of stack kWindow is not 0 and there is a field "idx" of stack kWindow
end __Open

-- Between the end of a release's version and its date, and between the end
-- of the date and the scrollbar's place, on line pLine of the list
private function __Gaps pLine
   local tField, tText, tVersion, tDate
   put the long id of field "idx" of stack kWindow into tField
   put line pLine of the text of tField into tText
   set the itemDelimiter to tab
   put the number of chars of item 1 of tText + 2 into tVersion
   put tVersion + the number of chars of item 2 of tText + 1 into tDate
   put the formattedRect of char tVersion to (tDate - 2) of line pLine of tField into tVersion
   put the formattedRect of char tDate to -1 of line pLine of tField into tDate
   set the itemDelimiter to comma
   return (item 1 of tDate - item 3 of tVersion) & comma & (the right of tField - 9 - item 3 of tDate)
end __Gaps

on TestTheDatesStandClear
   local tVersions, tGaps, i
   repeat for each item tVersions in "0.2.10-experimental.1|0.2.8,0.2.9-experimental.12|0.2.10-rc.6.18"
      replace "|" with comma in tVersions
      __Open tVersions
      repeat with i = 1 to 2
         put __Gaps(i) into tGaps
         TestDiagnostic item i of tVersions & ":" && item 1 of tGaps && "points before the date," && item 2 of tGaps && "behind it"
         TestAssert "the date stands clear of" && item i of tVersions, item 1 of tGaps >= 6
         TestAssert "and it is whole", item 2 of tGaps >= 0
      end repeat
      -- (where a wide font needs smaller letters, the lines stay as high)
      TestDiagnostic "letters of" && the textSize of field "idx" of stack kWindow && "points in lines of" && the textHeight of field "idx" of stack kWindow
      TestAssert "its lines are as high as ever", the textHeight of field "idx" of stack kWindow is 28
      TestAssert "its letters can be read", the textSize of field "idx" of stack kWindow >= 11
      close stack kWindow
   end repeat
end TestTheDatesStandClear

on TestTheDatesStayWhereTheyWere
   __Open "0.2.10,0.2.8-dp.4"
   TestDiagnostic "the tab stops of the list are" && the tabStops of field "idx" of stack kWindow
   TestAssert "beside short versions the dates are where they were", the tabStops of field "idx" of stack kWindow is "20,148"
end TestTheDatesStayWhereTheyWere

on TestTheWordsInTheSearchBox
   local tMiddle, tRows, tBox, tField, tWhich
   create stack kStack
   __Open "0.2.10,0.2.9"
   put the rect of graphic "searchBg" of stack kWindow into tBox
   put (item 2 of tBox + item 4 of tBox) / 2 into tMiddle
   -- (letters without a tail: from the top of a "d" to the line they are on)
   put "dark" into field "search" of stack kWindow
   put "dark" into field "searchHint" of stack kWindow
   show field "searchHint" of stack kWindow
   repeat for each item tWhich in "search,searchHint"
      put the long id of field tWhich of stack kWindow into tField
      put rowsWithWords(tField, kStack) into tRows
      TestDiagnostic tWhich & ": the words are from" && item 1 of tRows && "to" && item 2 of tRows & ", the middle of the box is" && tMiddle
      TestAssert "the words are in the middle of the box:" && tWhich, abs((item 1 of tRows + item 2 of tRows) / 2 - tMiddle) <= 1.5
   end repeat
end TestTheWordsInTheSearchBox
