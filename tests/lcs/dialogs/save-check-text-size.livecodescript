script "TestSaveCheckTextSize"
/*
Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT
ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

/*
The IDE's "Do you want to save changes" question (oxtSaveCheck,
ide/Toolset/libraries/revbackscriptlibrary.livecodescript) gives its second
line, "If you don't save, your changes will be lost.", a size of its own in
its HTML. It was 11 points whatever Preferences > Appearance > Text size of
dialogs said, so with a larger size chosen the line stayed small
(LittleNemo, openxtalk.org p=27683). oxtSaveCheckSmallSize is that size: 11
as before with no size chosen, two points less than the size chosen
otherwise, and never less than 6.

The handler is taken from the library's text into a button of a stack of
the test's own, beside a stand-in for oxtIDEDialogTextSize (the IDE's
preferences are the user's: not this test's to change).
*/

local sLibrary, sStubSize

on TestSetup
   local tPath, tText, tStart, tEnd, tStubs
   -- (on one line: the Android and web runners copy into their packages
   -- the checkout files a test names this way, tools/ci/android_tests.py)
   put TestGetIDERepositoryPath() & "/Toolset/libraries/revbackscriptlibrary.livecodescript" into tPath
   put textDecode(url ("binfile:" & tPath), "UTF-8") into tText
   -- (a checkout on Windows ends its lines with CR LF)
   replace numToChar(13) & numToChar(10) with return in tText
   put offset(return & "function oxtSaveCheckSmallSize" & return, tText) into tStart
   put offset(return & "end oxtSaveCheckSmallSize", tText, tStart) into tEnd
   if tStart is 0 or tEnd is 0 then
      throw "oxtSaveCheckSmallSize is not there"
   end if

   put "function oxtIDEDialogTextSize" & return & \
         "return the cStubSize of me" & return & \
         "end oxtIDEDialogTextSize" & return into tStubs

   create stack "TestSaveCheckTextSizeStack"
   set the defaultStack to "TestSaveCheckTextSizeStack"
   create button "library"
   put the long id of button "library" into sLibrary
   set the script of sLibrary to tStubs & \
         char tStart + 1 to tStart + tEnd + length("end oxtSaveCheckSmallSize") of tText
   TestAssert "the handlers compile", the result is empty
end TestSetup

on TestTeardown
   if there is a stack "TestSaveCheckTextSizeStack" then
      delete stack "TestSaveCheckTextSizeStack"
   end if
end TestTeardown

private function _SmallSize pChosen
   set the cStubSize of sLibrary to pChosen
   return value("oxtSaveCheckSmallSize()", sLibrary)
end _SmallSize

on TestNoSizeChosen
   TestAssert "Default: 11, as before", _SmallSize("Default") is 11
   TestAssert "nothing: 11, as before", _SmallSize(empty) is 11
end TestNoSizeChosen

on TestSizeChosen
   TestAssert "size 13: 11", _SmallSize(13) is 11
   TestAssert "size 18: 16", _SmallSize(18) is 16
   TestAssert "size 24: 22", _SmallSize(24) is 22
   TestAssert "size 72: 70", _SmallSize(72) is 70
end TestSizeChosen

on TestSmallSizes
   TestAssert "size 7: never less than 6", _SmallSize(7) is 6
   TestAssert "size 6: never less than 6", _SmallSize(6) is 6
end TestSmallSizes

on TestBadSizes
   TestAssert "a size out of range: 11", _SmallSize(200) is 11
   TestAssert "not a number: 11", _SmallSize("big") is 11
end TestBadSizes
