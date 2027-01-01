script "TestRunnerCurrentFolder"
/*
Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

-- The test runner's own clean-up (tests/_testrunnerbehavior): where many
-- tests run in one engine (in a standalone, on Android, in the web engine),
-- the next test gets what the one before it left. Here the runner that runs
-- this test is given another one, in a file of its own.

-- The stack that runs this test: the one with the runner's behavior
private function theRunner
   local tName, tBehavior
   repeat for each line tName in the mainStacks
      put the behavior of stack tName into tBehavior
      if tBehavior is not empty and the short name of tBehavior is "TestRunnerBehavior" then
         return the long id of stack tName
      end if
   end repeat
   return empty
end theRunner

-- Has the runner run a test that makes the folder pFolder, goes into it,
-- and then does pThen
private command runATestIn pFolder, pThen
   local tFile
   put pFolder & ".livecodescript" into tFile
   -- (in UTF-8, after the mark that says so: the folder's name can have any
   -- letter in it, as the user's name can)
   put numToByte(0xEF) & numToByte(0xBB) & numToByte(0xBF) & textEncode("script" && quote & "TestRunnerInner" & quote & return & \
         "on TestInner" & return & \
         "   local tFolder" & return & \
         "   put" && quote & pFolder & quote && "into tFolder" & return & \
         "   create folder tFolder" & return & \
         "   set the defaultFolder to tFolder" & return & \
         "   " & pThen & return & \
         "end TestInner" & return, "UTF-8") into url ("binfile:" & tFile)
   dispatch "TestRunnerInvokeTestCommand" to theRunner() with tFile, "TestInner"
   delete file tFile
end runATestIn

-- A name for a folder of this test's own
private function newFolder
   return specialFolderPath("temporary") & "/oxt-runner-" & the milliseconds & "-" & random(1000000)
end newFolder

-- A test that deleted the folder it was in left none to the next: the
-- first that read the defaultFolder failed ("put: error in expression"),
-- for a test in another file
on TestADeletedCurrentFolderIsNotLeft
   local tFolder, tWas, tBefore, tAfter, tError
   TestAssert "the runner is found", theRunner() is not empty
   put the defaultFolder into tWas
   set the defaultFolder to specialFolderPath("temporary")
   put the defaultFolder into tBefore
   put newFolder() into tFolder
   runATestIn tFolder, "delete folder tFolder"
   if there is a folder tFolder then
      -- (as on Windows)
      set the defaultFolder to tWas
      delete folder tFolder
      TestSkip "a deleted folder is not left as the current one", "a current folder cannot be deleted here"
      exit TestADeletedCurrentFolderIsNotLeft
   end if
   try
      put the defaultFolder into tAfter
   catch tError
      put empty into tAfter
   end try
   set the defaultFolder to tWas
   TestDiagnostic tAfter
   TestAssert "a deleted folder is not left as the current one", tAfter is tBefore and tBefore is not empty
end TestADeletedCurrentFolderIsNotLeft

-- As before: a folder that is still there is not taken back
on TestACurrentFolderThatIsThereIsLeft
   local tFolder, tWas, tAfter
   put the defaultFolder into tWas
   put newFolder() into tFolder
   runATestIn tFolder, "get tFolder"
   put the defaultFolder into tAfter
   set the defaultFolder to tWas
   TestDiagnostic tAfter
   set the itemDelimiter to slash
   TestAssert "a folder that is there stays the current one", the last item of tAfter is the last item of tFolder
   delete folder tFolder
end TestACurrentFolderThatIsThereIsLeft
