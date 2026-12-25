script "CoreFilesFileLists"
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

-- What scripts get in lists of files and folders: every item of the
-- detailed files and folders, hidden files, things that are neither a file
-- nor a folder, a folder with very many files, very large files, and the
-- order of a list. These tests write down what the engine does, odd
-- answers too, so that a change to its file code that would alter one
-- shows up here. (The names in a list are in file-names, and links in
-- file-links.)

local sFolder

on TestSetup
   TestSkipIfNot "write"
   put TestMakeFolder() into sFolder
end TestSetup

on TestTeardown
   TestRemoveFolder sFolder
end TestTeardown

private function __Shell pCommand
   local tNative
   put sFolder into tNative
   if the platform is "Win32" then
      replace "/" with "\" in tNative
      set the hideConsoleWindows to true
      return shell("cd /d " & quote & tNative & quote & " && " & pCommand)
   end if
   return shell("cd '" & tNative & "' && " & pCommand)
end __Shell

private function __PowerShell pCommand
   return __Shell("powershell -NoProfile -Command " & quote & pCommand & quote)
end __PowerShell

-- Is a time in a detailed list within a minute of now?
private function __IsNow pSeconds
   return pSeconds is an integer and abs(pSeconds - the seconds) < 60
end __IsNow

-- The line of a detailed list for a name
private function __Line pName, pList
   filter pList with (pName & ",*")
   return pList
end __Line

--------------------------------------------------------------------------------
-- The detailed files: name, size, resource size, creation, modification,
-- access and backup time, user, group, permissions, creator and type

on TestDetailedFilesOnLinux
   local tLine
   TestSkipIfNot "platform", "Linux"
   put "12345" into url ("binfile:" & sFolder & "/file.txt")
   get __Shell("chmod 751 file.txt; TZ=UTC touch -m -d '2001-02-03 04:05:06' file.txt; TZ=UTC touch -a -d '2002-03-04 05:06:07' file.txt")
   put files(sFolder, "detailed") into tLine
   TestDiagnostic tLine
   TestAssertIs "eleven items, the last empty", tLine, "file.txt,5,,,981173106,1015218367,," & \
         word 1 of shell("id -u") & comma & word 1 of shell("id -g") & ",751,"
   TestAssertIs "the detailed-utf8 files are the same", files(sFolder, "detailed-utf8"), tLine
   set the defaultFolder to sFolder
   TestAssertIs "so are the detailed files of the defaultFolder", the detailed files, tLine
   TestAssertIs "and the long files", the long files, tLine
end TestDetailedFilesOnLinux

on TestDetailedFilesOnMac
   local tLine
   TestSkipIfNot "platform", "MacOS"
   put "12345" into url ("binfile:" & sFolder & "/file.txt")
   get __Shell("chmod 751 file.txt; TZ=UTC touch -m -t 200102030405.06 file.txt; TZ=UTC touch -a -t 200203040506.07 file.txt")
   put files(sFolder, "detailed") into tLine
   TestDiagnostic tLine
   TestAssertIs "eleven items", the number of items of tLine, 11
   TestAssertIs "the name", item 1 of tLine, "file.txt"
   TestAssertIs "the size", item 2 of tLine, 5
   TestAssertIs "the size of the resource fork", item 3 of tLine, 0
   -- (touch takes the creation time back with the modification time)
   TestAssertIs "the creation time", item 4 of tLine, word 1 of __Shell("stat -f %B file.txt")
   TestAssertIs "the modification time", item 5 of tLine, 981173106
   TestAssertIs "the access time", item 6 of tLine, 1015218367
   TestAssertIs "the backup time", item 7 of tLine, 0
   TestAssertIs "the user", item 8 of tLine, word 1 of shell("id -u")
   TestAssertIs "the group", item 9 of tLine, word 1 of __Shell("stat -f %g file.txt")
   TestAssertIs "the permissions", item 10 of tLine, 751
   TestAssertIs "the creator and the type", item 11 of tLine, "ttxtTEXT"
   TestAssertIs "the detailed-utf8 files are the same", files(sFolder, "detailed-utf8"), tLine
   set the defaultFolder to sFolder
   TestAssertIs "so are the detailed files of the defaultFolder", the detailed files, tLine
end TestDetailedFilesOnMac

on TestDetailedFilesOnWindows
   local tLine
   TestSkipIfNot "platform", "Win32"
   put "12345" into url ("binfile:" & sFolder & "/file.txt")
   get __PowerShell("$f = Get-Item file.txt; $f.CreationTimeUtc = [DateTime]'2000-01-02 03:04:05'; " & \
         "$f.LastWriteTimeUtc = [DateTime]'2001-02-03 04:05:06'; $f.LastAccessTimeUtc = [DateTime]'2002-03-04 05:06:07'")
   TestDiagnostic it
   put files(sFolder, "detailed") into tLine
   TestDiagnostic tLine
   TestAssertIs "all of them", tLine, "file.txt,5,,946782245,981173106,1015218367,,,,777,"
   TestAssertIs "the detailed-utf8 files are the same", files(sFolder, "detailed-utf8"), tLine
   set the defaultFolder to sFolder
   TestAssertIs "so are the detailed files of the defaultFolder", the detailed files, tLine
   get __Shell("attrib +r file.txt")
   TestAssertIs "a read-only file's permissions", item 10 of files(sFolder, "detailed"), 555
end TestDetailedFilesOnWindows

on TestTimesOfANewFile
   local tLine
   put "x" into url ("binfile:" & sFolder & "/file.txt")
   put files(sFolder, "detailed") into tLine
   TestAssert "the modification time is now", __IsNow(item 5 of tLine)
   TestAssert "the access time is now", __IsNow(item 6 of tLine)
   if the platform is among the items of "MacOS,Win32" then
      TestAssert "the creation time is now", __IsNow(item 4 of tLine)
   end if
end TestTimesOfANewFile

--------------------------------------------------------------------------------
-- The detailed folders have the same items, and ".." is alone on its line

on TestDetailedFolders
   local tList, tLine
   TestSkipIfNot "desktop"
   create folder (sFolder & "/one")
   put folders(sFolder, "detailed") into tList
   TestDiagnostic tList
   TestAssertIs "two lines", the number of lines of tList, 2
   TestAssertIs "the first is ..", line 1 of tList, ".."
   put line 2 of tList into tLine
   TestAssertIs "eleven items at most", the number of items of tLine is among the items of "10,11", true
   TestAssertIs "the name", item 1 of tLine, "one"
   TestAssert "the modification time is now", __IsNow(item 5 of tLine)
   switch the platform
      case "Win32"
         TestAssertIs "the size", item 2 of tLine, 0
         TestAssertIs "the permissions", item 10 of tLine, 777
         TestAssertIs "the last item", item 11 of tLine, empty
         break
      case "MacOS"
         TestAssertIs "the size", item 2 of tLine, 0
         TestAssertIs "the size of the resource fork", item 3 of tLine, 0
         TestAssertIs "the permissions", item 10 of tLine, word 1 of __Shell("stat -f %Lp one")
         TestAssertIs "the creator and the type", item 11 of tLine, "????????"
         break
      case "Linux"
         TestAssertIs "the size", item 2 of tLine, word 1 of __Shell("stat -c %s one")
         TestAssertIs "the permissions", item 10 of tLine, word 1 of __Shell("stat -c %a one")
         TestAssertIs "the last item", item 11 of tLine, empty
         break
   end switch
   TestAssertIs "the detailed-utf8 folders are the same", folders(sFolder, "detailed-utf8"), tList
   set the defaultFolder to sFolder
   TestAssertIs "so are the detailed folders of the defaultFolder", the detailed folders, tList
end TestDetailedFolders

on TestFoldersInAndOutOfLists
   put "x" into url ("binfile:" & sFolder & "/file")
   create folder (sFolder & "/folder")
   create folder (sFolder & "/folder/inner")
   TestAssertIs "a folder is not in the files", files(sFolder), "file"
   TestAssertIs "a file is not in the folders", folders(sFolder), ".." & return & "folder"
   TestAssertIs "what is further in is in neither", folders(sFolder & "/folder"), ".." & return & "inner"
end TestFoldersInAndOutOfLists

on TestFoldersOfTheRoot
   -- (".." is there too, though nothing is above the root)
   TestSkipIfNot "desktop"
   local tRoot
   put "/" into tRoot
   if the platform is "Win32" then
      put char 1 to 3 of sFolder into tRoot
   end if
   TestAssertIs "begin with ..", line 1 of folders(tRoot), ".."
   set the defaultFolder to tRoot
   TestAssertIs "as the defaultFolder's do", the folders, folders(tRoot)
end TestFoldersOfTheRoot

--------------------------------------------------------------------------------
-- Hidden files, and things that are neither a file nor a folder

on TestHiddenFiles
   TestSkipIfNot "desktop"
   put "x" into url ("binfile:" & sFolder & "/.hidden")
   TestAssertIs "a name that begins with a dot is listed", files(sFolder), ".hidden"
   delete file (sFolder & "/.hidden")
   create folder (sFolder & "/.folder")
   TestAssertIs "so is a folder's", folders(sFolder), ".." & return & ".folder"
   delete folder (sFolder & "/.folder")
   if the platform is "Linux" then exit TestHiddenFiles
   put "x" into url ("binfile:" & sFolder & "/hidden.txt")
   create folder (sFolder & "/hidden")
   if the platform is "MacOS" then
      get __Shell("chflags hidden hidden.txt hidden")
   else
      get __Shell("attrib +h +s hidden.txt & attrib +h +s hidden")
   end if
   TestAssertIs "a file the system hides is listed", files(sFolder), "hidden.txt"
   TestAssertIs "a folder the system hides is listed", folders(sFolder), ".." & return & "hidden"
   TestAssert "there is a file", there is a file (sFolder & "/hidden.txt")
end TestHiddenFiles

on TestPipeOnMacAndLinux
   -- a named pipe is in the files; macOS says there is a file, Linux not
   TestSkipIfNot "platform", "MacOS,Linux"
   get __Shell("mkfifo pipe")
   TestAssertIs "is in the files", files(sFolder), "pipe"
   TestAssertIs "is not in the folders", folders(sFolder), ".."
   TestAssertIs "is a file", there is a file (sFolder & "/pipe"), the platform is "MacOS"
   delete file (sFolder & "/pipe")
   if the platform is "MacOS" then
      TestAssertIs "is deleted", the result, empty
      TestAssertIs "is gone", files(sFolder), empty
   else
      TestAssertIs "is not deleted", the result, "can't delete that file"
      TestAssertIs "is still there", files(sFolder), "pipe"
   end if
end TestPipeOnMacAndLinux

on TestDevicesInAList
   TestSkipIfNot "platform", "MacOS,Linux"
   -- (macOS' engine listed nothing of /dev, and not .. either)
   TestAssert "/dev/null is in the files of /dev", "null" is among the lines of files("/dev")
   TestAssert "/dev/fd is in the folders of /dev", "fd" is among the lines of folders("/dev")
   TestAssertIs "the first of the folders", line 1 of folders("/dev"), ".."
end TestDevicesInAList

--------------------------------------------------------------------------------
-- Very many files, very large files, and the order

on TestVeryManyFiles
   local tFiles, tCount, tDetails, tNames, tWrong
   put 3000 into tCount
   repeat with i = 1 to tCount
      put empty into url ("binfile:" & sFolder & "/a file with a name of some length" && i & ".txt")
   end repeat
   put files(sFolder) into tFiles
   TestAssertIs "all are listed", the number of lines of tFiles, tCount
   repeat for each line tFile in tFiles
      put true into tNames[tFile]
   end repeat
   TestAssertIs "each once", the number of lines of the keys of tNames, tCount
   put files(sFolder, "detailed") into tDetails
   TestAssertIs "all are in the detailed files", the number of lines of tDetails, tCount
   repeat for each line tLine in tDetails
      if item 2 of tLine is not 0 or urlDecode(item 1 of tLine) is not among the keys of tNames then
         put tLine & return after tWrong
      end if
   end repeat
   TestAssertIs "each with its own details", tWrong, empty
   TestAssertIs "none is in the folders", folders(sFolder), ".."
end TestVeryManyFiles

-- The engine gives a list in the order the system does. For NTFS that is
-- the alphabet's; for others, that of the shell's own listing
on TestOrderOfAList
   local tShell
   TestSkipIfNot "desktop"
   repeat for each item tName in "delta,Bravo,alpha,charlie,echo2,echo10,Zulu,_under,mike"
      put "x" into url ("binfile:" & sFolder & slash & tName)
   end repeat
   if the platform is "Win32" then
      put replaceText("alpha,Bravo,charlie,delta,echo10,echo2,mike,Zulu,_under", comma, return) into tShell
   else
      put __Shell("ls -f | grep -v '^\.\.*$'") into tShell
      delete last char of tShell
   end if
   TestAssertIs "the files", files(sFolder), tShell
end TestOrderOfAList

-- A file of zeros that takes no time to make, "large" in sFolder
private function __MakeLargeFile pSize
   switch the platform
      case "Linux"
         return __Shell("truncate -s" && pSize && "large && ls large")
      case "MacOS"
         return __Shell("mkfile -n" && pSize && "large && ls large")
      case "Win32"
         return __Shell("fsutil file createnew large" && pSize)
   end switch
end __MakeLargeFile

on TestVeryLargeFile
   local tPath
   TestSkipIfNot "desktop"
   put sFolder & "/large" into tPath
   get __MakeLargeFile("5000000000")
   if there is no file tPath then
      TestSkip "a very large file", "it could not be made:" && line 1 of it
      exit TestVeryLargeFile
   end if
   TestAssertIs "its size, past 4 GB", item 2 of files(sFolder, "detailed"), "5000000000"
   open file tPath for binary update
   -- (write counts the bytes before the place from 0, and read from 1)
   write "end" to file tPath at 4999999997
   TestAssertIs "written near its end: the result", the result, empty
   read from file tPath at 4999999997 for 4
   TestAssertIs "read near its end", it, numToByte(0) & "end"
   seek to EOF in file tPath
   write "!" to file tPath
   close file tPath
   TestAssertIs "its size, once added to", item 2 of files(sFolder, "detailed"), "5000000001"
   open file tPath for binary read
   read from file tPath at 4999999998 for 10
   TestAssertIs "read near its end, open for read", it, "end!"
   close file tPath
end TestVeryLargeFile

-- One value has room for less than 4 GB. Of a larger file a script gets the
-- start, as many bytes as the file has over 4 GB, and the result says that it
-- is not the whole file
on TestUrlOfVeryLargeFile
   local tPath
   TestSkipIfNot "desktop"
   put sFolder & "/large" into tPath
   get __MakeLargeFile("4294967296")
   if there is no file tPath then
      TestSkip "a very large file", "it could not be made:" && line 1 of it
      exit TestUrlOfVeryLargeFile
   end if
   open file tPath for binary update
   write "0123456789abc" to file tPath
   close file tPath
   get url ("binfile:" & tPath)
   TestAssertIs "a file of 4 GB as a binfile URL: the result", the result, "error reading file"
   TestAssertIs "a file of 4 GB as a binfile URL", it, empty
   get url ("file:" & tPath)
   TestAssertIs "a file of 4 GB as a file URL: the result", the result, "error reading file"
   TestAssertIs "a file of 4 GB as a file URL", it, empty
   open file tPath for binary append
   write "the end..." to file tPath
   close file tPath
   get url ("binfile:" & tPath)
   TestAssertIs "a file of ten bytes more as a binfile URL: the result", the result, "error reading file"
   TestAssertIs "a file of ten bytes more as a binfile URL", it, "0123456789"
   get url ("file:" & tPath)
   TestAssertIs "a file of ten bytes more as a file URL: the result", the result, "error reading file"
   TestAssertIs "a file of ten bytes more as a file URL", it, "0123456789"
   -- (the result is of the last file, and a small one has none)
   put "small" into url ("binfile:" & sFolder & "/small")
   get url ("binfile:" & sFolder & "/small")
   TestAssertIs "a small file as a binfile URL: the result", the result, empty
   TestAssertIs "a small file as a binfile URL", it, "small"
   get url ("file:" & sFolder & "/small")
   TestAssertIs "a small file as a file URL: the result", the result, empty
   TestAssertIs "a small file as a file URL", it, "small"
end TestUrlOfVeryLargeFile
