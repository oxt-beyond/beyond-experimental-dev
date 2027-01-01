script "TestUserFolders"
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

-- The IDE makes a Plugins and an Externals folder in the user folder as it
-- starts, beside Extensions, when they are not there (asked for on the
-- forum, openxtalk.org p=27979). It reads both; it never made them.
--
-- The handlers are the home stack's own (oxtInternal__SetupUserFolders and
-- oxtInternal__EnsureFolder, in ide/Toolset/home.livecodescript), taken from
-- it as text into a stack of this test's, beside stand-ins for the folder
-- the preferences name and the IDE's log, so this runs without the IDE and
-- in a folder of its own.

constant kStack = "TestUserFoldersStack"

local sHome, sFolder, sUser

on TestSetup
   local tHandlers, tStubs
   TestSkipIfNot "desktop"
   put url ("file:" & TestGetIDERepositoryPath() & "/Toolset/home.livecodescript") into sHome
   put __Handler("private command oxtInternal__SetupUserFolders", "end oxtInternal__SetupUserFolders") & \
         __Handler("private command oxtInternal__EnsureFolder", "end oxtInternal__EnsureFolder") & \
         __Handler("function oxtEnvironmentUserPluginsPath", "end oxtEnvironmentUserPluginsPath") & \
         __Handler("function oxtEnvironmentUserExternalsPath", "end oxtEnvironmentUserExternalsPath") \
         into tHandlers

   put specialFolderPath("temporary") & "/oxt-user-folders-" & the milliseconds into sFolder
   put sFolder & "/Documents/OXT-Beyond" into sUser
   create folder sFolder

   put "local sCustomizationPath, sIsWeb" & return & \
         "command oxtInternal__Log" & return & "end oxtInternal__Log" & return & \
         "function oxtEnvironmentIsWeb" & return & "return sIsWeb is true" & return & \
         "end oxtEnvironmentIsWeb" & return & \
         "command testUserFolders pUserFolder, pIsWeb" & return & \
         "put pUserFolder into sCustomizationPath" & return & \
         "put pIsWeb into sIsWeb" & return & \
         "oxtInternal__SetupUserFolders" & return & \
         "end testUserFolders" & return into tStubs
   create stack kStack
   set the script of stack kStack to tStubs & tHandlers
   if the result is not empty then
      throw "the handlers do not compile:" && the result
   end if
end TestSetup

on TestTeardown
   if there is a stack kStack then
      delete stack kStack
   end if
   if sFolder is not empty and there is a folder sFolder then
      __DeleteFolder sFolder
   end if
end TestTeardown

--------------------------------------------------------------------------------

on TestBothMadeOnTheFirstStart
   -- not even the user folder is there yet
   __Start sUser
   TestAssert "Plugins is made", there is a folder (sUser & "/Plugins")
   TestAssert "Externals is made", there is a folder (sUser & "/Externals")
   TestAssert "and nothing else", __Listing(sUser) is ("Externals" & return & "Plugins")
end TestBothMadeOnTheFirstStart

on TestMadeBesideExtensions
   create folder sFolder & "/Documents"
   create folder sUser
   create folder sUser & "/Extensions"
   __Start sUser
   TestAssert "both beside Extensions", \
         __Listing(sUser) is ("Extensions" & return & "Externals" & return & "Plugins")
end TestMadeBesideExtensions

on TestFoldersThereAreLeft
   create folder sFolder & "/Documents"
   create folder sUser
   create folder sUser & "/Plugins"
   put "mine" into url ("file:" & sUser & "/Plugins/My Tool.livecodescript")
   __Start sUser
   __Start sUser
   TestAssert "the plugin is still there", \
         url ("file:" & sUser & "/Plugins/My Tool.livecodescript") is "mine"
   TestAssert "Externals is made beside it", there is a folder (sUser & "/Externals")
end TestFoldersThereAreLeft

on TestFileOfThatNameLeft
   create folder sFolder & "/Documents"
   create folder sUser
   put "a file" into url ("file:" & sUser & "/Plugins")
   __Start sUser
   TestAssert "a file named Plugins is left", url ("file:" & sUser & "/Plugins") is "a file"
   TestAssert "and Externals is still made", there is a folder (sUser & "/Externals")
end TestFileOfThatNameLeft

on TestNoUserFolderNothingMade
   -- a system the IDE has no user folder for: "/Plugins" is not one
   local tBefore
   put there is a folder "/Plugins" into tBefore
   __Start empty
   TestAssert "nothing at the top of the disk", (there is a folder "/Plugins") is tBefore
end TestNoUserFolderNothingMade

on TestNotInTheWebIDE
   __Start sUser, true
   TestAssert "the web IDE makes neither", there is not a folder sUser
end TestNotInTheWebIDE

on TestTheIDEDoesItAsItStarts
   -- after the externals, so that nothing here can keep one from loading
   local tStartup
   put __Handler("on startup", "end startup") into tStartup
   TestAssert "startup makes the folders, after the externals", \
         wordOffset("oxtInternal__SetupUserFolders", tStartup) > \
         wordOffset("oxtInternal__SetupExternals", tStartup)
   TestAssert "and after the user folder is known", \
         wordOffset("oxtInternal__SetupExternals", tStartup) > \
         wordOffset("oxtInternal__SetupCustomizationPath", tStartup)
end TestTheIDEDoesItAsItStarts

--------------------------------------------------------------------------------
-- Helpers

private command __Start pUserFolder, pIsWeb
   dispatch "testUserFolders" to stack kStack with pUserFolder, pIsWeb
   if it is not "handled" then
      throw "the handler was not there"
   end if
end __Start

-- One handler of the home stack, from its first line to its last
private function __Handler pFirst, pLast
   local tStart, tCount
   put lineOffset(pFirst, sHome) into tStart
   put lineOffset(pLast, sHome, tStart) into tCount
   if tStart is 0 or tCount is 0 then
      throw "the home stack has no" && quote & pFirst & quote
   end if
   return line tStart to (tStart + tCount) of sHome & return
end __Handler

private function __Listing pFolder
   local tNames
   put folders(pFolder) & return & files(pFolder) into tNames
   filter tNames without ".*"
   filter tNames without empty
   sort lines of tNames
   return tNames
end __Listing

private command __DeleteFolder pFolder
   repeat for each line tFile in files(pFolder)
      delete file (pFolder & slash & tFile)
   end repeat
   repeat for each line tSub in folders(pFolder)
      if tSub is "." or tSub is ".." then next repeat
      __DeleteFolder pFolder & slash & tSub
   end repeat
   delete folder pFolder
end __DeleteFolder
