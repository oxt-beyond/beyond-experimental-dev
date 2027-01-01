script "CoreEngineStartedAgain"
/*
Copyright (C) 2027 OXT-Beyond contributors.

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

/*
An app of Windows that is started while it runs already, as by a double-click on one of its files.
If its main stack has a handler for "relaunch", the new copy gives its command line to the one
that runs, and ends. Each copy looks for the other in a folder of the user's own things, and comes
back from there to the folder that it was started in. It did not if that had a letter in its name
that Windows' old alphabet does not have: the defaultFolder was then that other folder.
*/

local sFolder

on TestSetup
   TestSkipIfNot "platform", "Win32"
   if the environment is "server" then
      throw "SKIP test starts an app, which the server engine is not"
   end if
   put TestMakeFolder() into sFolder
end TestSetup

on TestTeardown
   if sFolder is not empty then TestRemoveFolder sFolder
end TestTeardown

private command _TestIn pName
   local tStack, tFolder, tDefaultFolder, tSaid, tOfSecond
   put the effective filename of me into tStack
   set the itemDelimiter to slash
   put "_started-again.livecodescript" into item -1 of tStack
   put sFolder & slash & pName into tFolder
   create folder tFolder
   put tFolder & "/second " & pName into tOfSecond

   put the defaultFolder into tDefaultFolder
   set the defaultFolder to tFolder
   -- (The engine has windows here: the two find each other by these)
   TestRunStack empty, tStack, "first" && quote & tFolder & "/first" & quote && quote & tOfSecond & quote
   set the defaultFolder to tDefaultFolder

   put textDecode(url ("binfile:" & tFolder & "/first"), "utf-8") into tSaid
   TestAssertIs "the folder of the one that runs", line 1 of tSaid, tFolder
   TestAssertIs "the second one does not run", textDecode(url ("binfile:" & tOfSecond), "utf-8"), empty
   TestAssertIs "the first one gets what the second one was to do", \
         line 3 to 4 of tSaid, "second" & return & tOfSecond
end _TestIn

on TestStartedAgain
   _TestIn "folder"
end TestStartedAgain

on TestStartedAgainInAFolderOfAnyAlphabet
   _TestIn numToCodepoint(0x141) & numToCodepoint(0xFC) & numToCodepoint(0x65E5)
end TestStartedAgainInAFolderOfAnyAlphabet
