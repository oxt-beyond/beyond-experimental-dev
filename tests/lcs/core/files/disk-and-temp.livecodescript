script "CoreFilesDiskAndTemp"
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

-- What scripts get from the diskSpace, the drives and volumes, the
-- tempName and the temporary folder. These tests write down what the
-- engine does, odd answers too, so that a change to its file code that
-- would alter one shows up here.

local sOldFolder

on TestSetup
   TestSkipIfNot "desktop"
   put the defaultFolder into sOldFolder
end TestSetup

on TestTeardown
   if sOldFolder is not empty then
      set the defaultFolder to sOldFolder
   end if
end TestTeardown

-- The bytes free to the user on the volume of the defaultFolder, asked of
-- the system
private function __SystemFree
   if the platform is "Win32" then
      set the hideConsoleWindows to true
      return word 1 of shell("powershell -NoProfile -Command " & quote & \
            "(New-Object IO.DriveInfo '" & char 1 of the defaultFolder & "').AvailableFreeSpace" & quote)
   end if
   return 1024 * word 4 of line 2 of shell("df -kP .")
end __SystemFree

on TestDiskSpace
   local tEngine, tSystem
   set the defaultFolder to specialFolderPath("temporary")
   put the diskSpace into tEngine
   put __SystemFree() into tSystem
   TestDiagnostic "engine:" && tEngine && "system:" && tSystem
   TestAssert "a whole number", tEngine is an integer
   -- (other programs write to the disk too)
   TestAssert "what the system says, to 1 GB", abs(tEngine - tSystem) < 1073741824
   TestAssertIs "diskSpace() is the same", diskSpace() is a number, true
end TestDiskSpace

on TestDiskSpaceFollowsTheDefaultFolder
   -- /dev/shm is a volume of its own
   local tThere
   TestSkipIfNot "platform", "Linux"
   if there is no folder "/dev/shm" then
      TestSkip "another volume", "no /dev/shm"
      exit TestDiskSpaceFollowsTheDefaultFolder
   end if
   set the defaultFolder to "/dev/shm"
   put the diskSpace into tThere
   TestAssert "is that of the other volume", abs(tThere - __SystemFree()) < 1073741824
end TestDiskSpaceFollowsTheDefaultFolder

-- The disk is gone, as when a stick was pulled out or a network drive went
-- away: here a letter for the temporary folder that is taken back. (The answer
-- was made of what was in memory.)
on TestDiskSpaceOfADiskThatIsGone
   local tDrives, tLetter, tFolder, tThere
   TestSkipIfNot "platform", "Win32"
   set the hideConsoleWindows to true
   put the drives into tDrives
   repeat for each char tLetter in "QRSTUVWXYZ"
      if tLetter & ":" is not among the lines of tDrives then exit repeat
   end repeat
   put specialFolderPath("temporary") into tFolder
   replace slash with "\" in tFolder
   get shell("subst" && tLetter & ":" && quote & tFolder & quote)
   set the defaultFolder to tLetter & ":/"
   put the defaultFolder into tThere
   get shell("subst" && tLetter & ": /D")
   TestAssert "the default folder was on it", tThere begins with (tLetter & ":")
   TestAssertIs "nothing is free there", the diskSpace, 0
end TestDiskSpaceOfADiskThatIsGone

on TestDrivesAndVolumes
   local tDrives, tExpected
   put the drives into tDrives
   TestDiagnostic "drives:" && replaceText(tDrives, return, "|")
   TestAssertIs "the volumes are the same", the volumes, tDrives
   switch the platform
      case "Win32"
         set the hideConsoleWindows to true
         -- "C:", one on a line
         put shell("powershell -NoProfile -Command " & quote & "[IO.Directory]::GetLogicalDrives()" & quote) into tExpected
         replace ":\" with ":" in tExpected
         TestAssertIs "every drive", tDrives, word 1 to -1 of tExpected
         break
      case "MacOS"
         -- the names of the volumes, those the Finder does not show too;
         -- in /Volumes the startup disk is a link to /
         put line 1 of shell("cd /Volumes; IFS=; for v in *; do test $v -ef / && echo $v; done") into tExpected
         TestAssert "the startup disk is one", tExpected is not empty and tExpected is among the lines of tDrives
         break
      default
         TestAssertIs "none on Linux", tDrives, empty
   end switch
end TestDrivesAndVolumes

on TestTempName
   local tName, tOther, tFolder
   put the tempName into tName
   put tempName() into tOther
   TestDiagnostic "tempName:" && tName && tOther
   TestAssert "is another each time", tName is not tOther
   TestAssert "is no file yet", there is no file tName
   TestAssert "has no backslash in it", not (tName contains "\")
   set the itemDelimiter to slash
   put item 1 to -2 of tName into tFolder
   TestAssert "is in a folder that is there", there is a folder tFolder
   if the platform is "Linux" then
      TestAssertIs "which is /tmp", tFolder, "/tmp"
   end if
   put "x" into url ("binfile:" & tName)
   TestAssertIs "a file can be made of it", the result, empty
   delete file tName
   TestAssert "and deleted", there is no file tName
end TestTempName

-- On Windows the folder for temporary files is in the user's own, so the
-- user's name is in it. One with letters that are not in the system's code page
-- (a Polish or a Japanese name on an English Windows) was not found, and the
-- tempName was in the root of the disk, where a user may make no file.
on TestTempNameInAFolderWithOtherLetters
   local tStack, tFile, tFolder, tWindowsPath, tWas, tName, tPart
   TestSkipIfNot "platform", "Win32"
   TestSkipIf "environment", "server"
   TestSkipIf "standalone"
   put the effective filename of me into tStack
   set the itemDelimiter to slash
   put "_tempname.livecodescript" into item -1 of tStack
   put specialFolderPath("temporary") & "/oxt-tempname-" & uuid() into tPart
   put tPart & ".txt" into tFile
   put tPart && numToCodepoint(0x141) & numToCodepoint(0x65E5) into tFolder
   create folder tFolder
   put tFolder into tWindowsPath
   replace slash with "\" in tWindowsPath

   put $TMP into tWas
   put tWindowsPath into $TMP
   put the tempName into tName
   TestAssert "in this engine it stays where it was", not (tName begins with tFolder)
   TestRunStack "-ui", tStack, quote & tFile & quote
   put tWas into $TMP

   put textDecode(url ("binfile:" & tFile), "UTF-8") into tName
   delete file tFile
   TestDiagnostic "tempName:" && textEncode(tName, "UTF-8")
   TestAssert "is in the folder of an engine that starts there", item 1 to -2 of tName is tFolder
   put "x" into url ("binfile:" & tName)
   TestAssertIs "a file can be made of it", the result, empty
   TestAssert "which is there", there is a file tName
   delete file tName
   delete folder tFolder
end TestTempNameInAFolderWithOtherLetters

on TestTemporaryFolder
   local tFolder
   put specialFolderPath("temporary") into tFolder
   TestDiagnostic "temporary:" && tFolder
   TestAssertIs "the temporary folder is the same", the temporary folder, tFolder
   TestAssert "is there", there is a folder tFolder
   TestAssert "has no slash after it", the last char of tFolder is not slash
   switch the platform
      case "Linux"
         TestAssertIs "is /tmp, whatever $TMPDIR is", tFolder, "/tmp"
         break
      case "MacOS"
         TestAssertIs "is in the user's own", tFolder, "/private" & line 1 of shell("getconf DARWIN_USER_TEMP_DIR") & "TemporaryItems"
         break
      case "Win32"
         TestAssertIs "is %TEMP%", tFolder, the longFilePath of replaceText($TEMP, "\\", slash)
         break
   end switch
end TestTemporaryFolder
