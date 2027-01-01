script "StandaloneSettingsInclusionsOrder"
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

-- OXT-Beyond: the page Inclusions of Standalone Settings lists its rows
-- in the order of their titles, the same every run. They followed the order
-- the extensions were loaded in (revSBAvailableInclusions collects them
-- with `repeat for each`), so Palette Actions came first in one run and
-- Clock in another. What is saved does not depend on the order.

on TestSetup
   start using stack "revSBLibrary"
end TestSetup

-- The titles of pInclusions, in the order of their keys 1 to N
private function __Titles pInclusions
   local tTitles
   repeat with i = 1 to the number of elements in pInclusions
      put pInclusions[i]["title"] & return after tTitles
   end repeat
   delete the last char of tTitles
   return tTitles
end __Titles

on TestInclusionsByTitleOrder
   local tIn, tOut
   put "Zip" into tIn[1]["title"]
   put "library" into tIn[1]["type"]
   put "clock" into tIn[2]["title"]
   put "widget" into tIn[2]["type"]
   put "Browser" into tIn[3]["title"]
   put "widget" into tIn[3]["type"]
   put "Clock" into tIn[4]["title"]
   put "library" into tIn[4]["type"]
   put "x.y.extra" into tIn[4]["id"]
   put revSBInclusionsByTitle(tIn) into tOut
   TestAssert "four inclusions in, four out", the number of elements in tOut is 4
   TestAssert "titles in alphabetical order, ignoring case, then by type", \
         __Titles(tOut) is "Browser" & return & "Clock" & return & "clock" & return & "Zip"
   TestAssert "an element keeps its keys", tOut[2]["id"] is "x.y.extra"
   TestAssert "an empty array gives an empty array", \
         the number of elements in revSBInclusionsByTitle(empty) is 0
end TestInclusionsByTitleOrder

on TestInclusionsByTitleKeepsEveryInclusion
   local tAll, tSorted, tExpected, tGot
   put revSBAvailableInclusions() into tAll
   put revSBInclusionsByTitle(tAll) into tSorted
   TestAssert "every available inclusion is kept", \
         the number of elements in tSorted is the number of elements in tAll
   put __Titles(tAll) into tExpected
   sort lines of tExpected
   put __Titles(tSorted) into tGot
   TestDiagnostic tGot
   TestAssert "the available inclusions come out in the order of their titles", \
         tGot is tExpected
end TestInclusionsByTitleKeepsEveryInclusion
