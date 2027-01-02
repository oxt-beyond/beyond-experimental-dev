script "StandaloneBuilderWindows"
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

-- OXT-Beyond: the small windows of the standalone builder: what it is doing,
-- what there is to know when it is done, its question about an inclusion, and
-- the window that an application shows for an error of a script.

constant kProgress = "revStandaloneProgress"
constant kResults = "revBuildResults"
constant kQuestion = "revStandaloneInclusionWarning"
constant kReport = "revErrorReport"
constant kSettings = "revStandaloneSettings"

local sLoaded, sTools, sSeen, sAnswer, sDark

on TestSetup
   put the mainStacks into sLoaded
   put the long id of stack (item 1 to -3 of the filename of this me & "/_toolwindows.livecodescript") into sTools
   insert the script of sTools into back
   waitForStartedIDE
   keepPreferences
   start using stack "revSBLibrary"
   put empty into sSeen
end TestSetup

on TestTeardown
   local tName
   repeat for each item tName in kProgress & comma & kResults & comma & kQuestion & comma & kReport & ",copy of" && kReport & comma & kSettings & ",revStandaloneSettingsRows"
      if tName is among the lines of the mainStacks then
         if tName is among the lines of the openStacks then
            close stack tName
         end if
         lock messages
         delete stack tName
         unlock messages
      end if
   end repeat
   putPreferencesBack
   remove the script of sTools from back
   if "TestToolWindows" is not among the lines of sLoaded then
      lock messages
      delete stack "TestToolWindows"
      unlock messages
   end if
end TestTeardown

private command __AssertNone pWhat, pWrong
   local tLine
   repeat for each line tLine in pWrong
      TestDiagnostic pWhat & ":" && tLine
   end repeat
   TestAssert pWhat, pWrong is empty
end __AssertNone

-- What can be wrong with how a window looks
private function __Wrong pStack
   return controlsThatMeet(pStack) & return & wordsWithoutRoom(pStack) & return & wordsHardToRead(pStack)
end __Wrong

private command __AssertLooks pStack
   local tDark, tWrong, tSaved
   put the defaultStack into tSaved
   repeat for each item tDark in "true,false"
      set the defaultStack to pStack
      dispatch "lkSetDark" to stack pStack with tDark
      dispatch "tkRebuild" to stack pStack
      put __Wrong(pStack) into tWrong
      filter lines of tWrong without empty
      __AssertNone pStack & ", dark:" && tDark & ", can be read", tWrong
   end repeat
   set the defaultStack to tSaved
end __AssertLooks

on TestTheProgress
   local tAt, tStack, tNow, tUntil
   create stack "OXTBuilderMine"
   put the short name of it into tStack
   set the defaultStack to tStack
   lock messages
   -- as the builder says it, with the messages locked
   dispatch "revUpdateStandaloneProgress" to stack kSettings with "Saving the application" & numToCodepoint(8230)
   TestAssert "the messages are locked still", the lockMessages
   unlock messages
   TestAssert "the window is open", the mode of stack kProgress is not 0 and the visible of stack kProgress
   TestAssert "it says what is done", the text of field 1 of stack kProgress is "Saving the application" & numToCodepoint(8230)
   put the defaultStack into tNow
   TestAssert "the stack in front is as it was", the short name of tNow is tStack
   TestAssert "nothing was drawn in that", the number of controls of stack tStack is 0
   put the left of graphic "part" of stack kProgress into tAt
   -- (a busy computer takes longer than one step)
   put the milliseconds + 10000 into tUntil
   repeat while the left of graphic "part" of stack kProgress is tAt and the milliseconds < tUntil
      wait 20 milliseconds with messages
   end repeat
   TestAssert "it moves", the left of graphic "part" of stack kProgress is not tAt
   __AssertLooks kProgress
   dispatch "oxtShowProgress" to stack kProgress with "Copying" && "/a/very/long/path/of/a/folder/that/does/not/fit/into/the/window/because/it/has/so/many/others/in/it.oxtstack"
   __AssertNone "a long one has room", wordsWithoutRoom(kProgress)
   -- (as oxtStandaloneProgressFinished does, which leaves it to a build that
   -- shows its windows)
   close stack kProgress
   wait 200 milliseconds with messages
   TestAssert "the builder closes it", kProgress is not among the lines of the openStacks
   TestAssert "nothing goes on then", not (the pendingMessages contains "spMove")
   dispatch "revUpdateStandaloneProgress" to stack kSettings with "Again"
   TestAssert "and opens it again", the mode of stack kProgress is not 0
   close stack kProgress
   lock messages
   delete stack tStack
   unlock messages
end TestTheProgress

-- Somebody who sees a window that waits, and answers it
on seeIt pStack
   local tError
   if there is not a stack pStack or the mode of stack pStack is 0 then
      exit seeIt
   end if
   try
      put the mode of stack pStack into sSeen["mode"]
      if there is a field "Warnings" of stack pStack then
         put the text of field "Warnings" of stack pStack into sSeen["words"]
      else if there is a field "Warning" of stack pStack then
         put the text of field "Warning" of stack pStack into sSeen["words"]
      end if
      __AssertLooks pStack
   catch tError
      put tError into sSeen["error"]
   end try
   if there is a button "Check" of stack pStack and sAnswer["check"] is true then
      set the hilite of button "Check" of stack pStack to true
   end if
   set the defaultStack to pStack
   dispatch "tkAction" to stack pStack with sAnswer["button"]
end seeIt

on TestTheResults
   local tWords
   put "ok" into sAnswer["button"]
   put "The icon was not found." & return & "A library that the application uses is not there, and so it may not do all that it does here." into tWords
   send "seeIt kResults" to me in 300 milliseconds
   set the cWarnings of stack kResults to tWords & return
   TestAssert "it waits until it is closed", sSeen["mode"] is 5
   TestAssert "and lists what there is to know", sSeen["words"] is tWords
   __AssertNone "without an error", sSeen["error"]
   TestAssert "OK closes it", the mode of stack kResults is 0
   put empty into sSeen
   send "seeIt kResults" to me in 300 milliseconds
   set the cWarnings of stack kResults to "Another"
   TestAssert "the next time it lists that", sSeen["words"] is "Another"
end TestTheResults

on TestTheQuestion
   local tInclude, tSilence
   put "Include" into sAnswer["button"]
   put true into sAnswer["check"]
   send "seeIt kQuestion" to me in 300 milliseconds
   dispatch "revConfirmInclusion" to stack kSettings with "Internet", tInclude, tSilence
   TestAssert "it waits for the answer", sSeen["mode"] is 5
   TestAssert "it names the inclusion", sSeen["words"] contains quote & "Internet" & quote
   __AssertNone "without an error", sSeen["error"]
   TestAssert "included, and not asked again", tInclude is true and tSilence is true
   put "Remove" into sAnswer["button"]
   put false into sAnswer["check"]
   send "seeIt kQuestion" to me in 300 milliseconds
   dispatch "revConfirmInclusion" to stack kSettings with "Browser", tInclude, tSilence
   TestAssert "left out, and asked again", tInclude is false and tSilence is false
   TestAssert "about the other one", sSeen["words"] contains quote & "Browser" & quote
end TestTheQuestion

private function __Remove pButton, pLibraries
   local tSettings
   put empty into sSeen
   put pButton into sAnswer["button"]
   put "select" into tSettings["inclusions"]
   put pLibraries into tSettings["scriptLibraries"]
   send "seeIt kQuestion" to me in 300 milliseconds
   revSBRemoveInclusions "OXTBuilderAsks", "android", true, tSettings
   wait 400 milliseconds with messages
   return tSettings["scriptLibraries"]
end __Remove

on TestTheBuilderAsks
   local tBoth, tLeft
   put "Animation" & return & "Internet" into tBoth
   put false into sAnswer["check"]
   create invisible stack "OXTBuilderAsks"
   -- a script that builds is never asked
   put __Remove("Include", tBoth) into tLeft
   TestAssert "a script that builds is not asked", sSeen["mode"] is empty
   TestAssert "and the library is left out for it, as it was", tLeft is "Animation"
   -- the IDE's own command is
   dispatch "revSBAskAboutInclusions" with true
   put __Remove("Include", tBoth) into tLeft
   TestAssert "the question is seen", sSeen["mode"] is 5
   TestAssert "about the library", sSeen["words"] contains quote & "Internet" & quote
   TestAssert "the library stays when that is the answer", tLeft is tBoth
   put __Remove("Remove", tBoth) into tLeft
   TestAssert "and goes when that is", sSeen["mode"] is 5 and tLeft is "Animation"
   put __Remove("Include", "Animation") into tLeft
   TestAssert "nothing is asked about a library that was not chosen", sSeen["mode"] is empty and tLeft is "Animation"
   dispatch "revSBAskAboutInclusions" with false
   lock messages
   delete stack "OXTBuilderAsks"
   unlock messages
end TestTheBuilderAsks

-- As in an application: a copy of it that is a library
on TestTheErrorReport
   local tCopy, tReport, tName, tWrong
   dispatch "oxtBuildErrorReport" to stack kReport
   dispatch "oxtBuildErrorReport" to stack kReport
   repeat for each item tName in "field info,button icon,group comments,field comments,button email,button save,button Close"
      if word 1 of tName is "field" then
         TestAssert tName, there is a field (word 2 of tName) of stack kReport
      else if word 1 of tName is "group" then
         TestAssert tName, there is a group (word 2 of tName) of stack kReport
      else
         TestAssert tName, there is a button (word 2 of tName) of stack kReport
      end if
   end repeat
   TestAssert "it is made once", the number of buttons of stack kReport is 4
   TestAssert "and is not seen", the mode of stack kReport is 0
   set the cErrorsList of stack kReport to the scriptExecutionErrors
   set the cScriptErrors of stack kReport to the scriptParsingErrors
   set the text of field "info" of stack kReport to "An error has occurred in this application."
   put "copy of" && kReport into tCopy
   lock messages
   clone invisible stack kReport
   set the name of it to tCopy
   unlock messages
   create invisible stack "OXTReportWho"
   set the script of stack "OXTReportWho" to "on mouseUp" & return & "get 1 / noSuch" & return & "end mouseUp"
   set the uObject of stack tCopy to the long id of stack "OXTReportWho"
   set the executionError of stack tCopy to "219,2,4,noSuch" & return & "241,2,1,mouseUp" & return & "353,0,0," & the long id of stack "OXTReportWho"
   dispatch "preOpenCard" to card 1 of stack tCopy
   put the cReport of stack tCopy into tReport
   TestDiagnostic replaceText(tReport, return, " | ")
   TestAssert "what kind of error", tReport contains "Type:" && line 219 of the scriptExecutionErrors
   TestAssert "the object", tReport contains "Object:" && the long name of stack "OXTReportWho"
   TestAssert "the line", tReport contains "Line: get 1 / noSuch"
   TestAssert "its number", tReport contains "Line Num: 2"
   TestAssert "the hint", tReport ends with "Hint: noSuch"
   show stack tCopy
   modeless stack tCopy
   -- (the words were there until the window opened, and gone then)
   TestAssert "the words above it are there", the text of field "info" of stack tCopy is "An error has occurred in this application."
   TestAssert "and those beside the comments", the text of field "commentsLabel" of stack tCopy is "Comments:"
   put wordsWithoutRoom(tCopy) & return & controlsThatMeet(tCopy) into tWrong
   filter lines of tWrong without empty
   __AssertNone "the words have room", tWrong
   -- what a script has thrown
   set the uObject of stack tCopy to the long id of stack "OXTReportWho"
   set the executionError of stack tCopy to "no money left"
   dispatch "preOpenCard" to card 1 of stack tCopy
   TestAssert "what a script throws", the cReport of stack tCopy contains "Error: no money left"
   -- the clicks of the application's own stacks are not the library's
   start using stack tCopy
   set the executionError of stack tCopy to "1,2,3"
   dispatch "preOpenCard" to card 1 of stack "OXTReportWho"
   TestAssert "another stack's messages are not its own", the executionError of stack tCopy is "1,2,3"
   stop using stack tCopy
   dispatch "mouseUp" to button "Close" of stack tCopy with 1
   TestAssert "Close closes it", the mode of stack tCopy is 0
   lock messages
   delete stack "OXTReportWho"
   unlock messages
end TestTheErrorReport
