script "TestAndroidDevices"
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

-- revAndroid tells the IDE which Android devices there are. It asks adb, a tool of the Android SDK,
-- which it starts itself. The SDK is in the user's own folder, so the path of adb has the letters of
-- their name. revAndroid got it in the system's own encoding, which has those of one alphabet only.

local sFolder, sDefaultFolder

on TestSetup
   TestSkipIfNot "external", "revandroid"
   TestSkipIfNot "desktop"
   put the defaultFolder into sDefaultFolder
   put TestMakeFolder() into sFolder
   set the defaultFolder to sFolder
end TestSetup

on TestTeardown
   set the defaultFolder to sDefaultFolder
   if sFolder is not empty then TestRemoveFolder sFolder
end TestTeardown

-- A pretend adb, which says in the file "said" what it was asked for
private function _MakeADB
   local tFolder, tADB
   put sFolder & "/" & numToCodepoint(0x141) & numToCodepoint(0xFC) & numToCodepoint(0x65E5) into tFolder
   create folder tFolder
   if the platform is "Win32" then
      -- a program there is no script, so it is an engine. It opens the stack that its first argument
      -- names, in the current folder
      put tFolder & "/adb.exe" into tADB
      put url ("binfile:" & TestGetBinariesPath() & "/standalone-community.exe") into url ("binfile:" & tADB)
      put "script" && quote & "adb" & quote & return & "on startup" & return & \
            "put" && quote & "start-server" & quote && "into url" && quote & "file:said" & quote & return & \
            "quit" & return & "end startup" & return into url ("file:" & sFolder & "/start-server")
   else
      put tFolder & "/adb" into tADB
      put "#!/bin/sh" & numToChar(10) & "printf %s" && quote & "$1" & quote && "> said" & numToChar(10) \
            into url ("binfile:" & tADB)
      get shell("chmod +x '" & tADB & "'")
   end if
   return tADB
end _MakeADB

on TestADBInAFolderOfAnyAlphabet
   local tADB, tLimit, tDevices
   put _MakeADB() into tADB
   TestAssert "the pretend adb is there", there is a file tADB
   TestLoadExternal "revandroid"
   revAndroidSetADBPath tADB
   put the milliseconds + 20000 into tLimit
   repeat until (there is a file (sFolder & "/said") and url ("file:" & sFolder & "/said") is not empty) \
         or the milliseconds > tLimit
      wait 50 milliseconds with messages
   end repeat
   TestAssertIs "adb is started", url ("file:" & sFolder & "/said"), "start-server"
   put revAndroidListDevices() into tDevices
   TestAssert "devices, if there are any, are listed", "error" is not in tDevices
   -- (this waits for the thread that asks adb, which looks for it every five seconds)
   revAndroidSetADBPath empty
end TestADBInAFolderOfAnyAlphabet
