script "CoreFilesReadingAtAPlace"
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
Reading a file at a place until something, writing at its end, the folders of the person
who is logged in, a program that is running already, and the words of the registry where
there is none.
*/

local sFolder

on TestSetup
   put TestMakeFolder() into sFolder
end TestSetup

on TestTeardown
   if sFolder is not empty then TestRemoveFolder sFolder
end TestTeardown

-- (A command that says nothing, so that the result is empty after it)
private command __SayNothing
end __SayNothing

on TestReadAtUntil
   local tFile, tSaid
   put sFolder & "/lines.txt" into tFile
   put "one" & lf & "two" & lf & "three four five" & lf into url ("binfile:" & tFile)
   open file tFile for binary read
   read from file tFile at 5 until return
   TestAssertIs "from a place to the end of a line", it, "two" & lf
   read from file tFile until "f"
   TestAssertIs "it goes on from there", it, "three f"
   read from file tFile at -5 until return
   TestAssertIs "from a place counted from the end", it, "five" & lf
   read from file tFile at 1 until "three"
   put the result into tSaid
   TestAssertIs "until a word, with that word", it, "one" & lf & "two" & lf & "three"
   TestAssertIs "which says nothing", tSaid, empty
   read from file tFile at 9 until "nowhere"
   put the result into tSaid
   TestAssertIs "until what does not come", it, "three four five" & lf
   TestAssertIs "which says so", tSaid, "eof"
   read from file tFile at 9 until eof
   TestAssertIs "until the end", it, "three four five" & lf
   read from file tFile at 9 for 5
   TestAssertIs "a number of characters", it, "three"
   read from file tFile at 9 for 2 words
   TestAssertIs "a number of words", it, "three four "
   read from file tFile at end until return
   put the result into tSaid
   TestAssertIs "at the end there is nothing", it, empty
   TestAssertIs "and it says so", tSaid, "eof"
   -- (on a desktop a file that is only read is in memory as a whole, which has no such place;
   -- on Android and in a browser it is read piece by piece, and nothing more comes from there)
   read from file tFile at 100 until return
   put the result into tSaid
   if the platform is among the items of "android,HTML5" then
      TestAssertIs "behind the end", tSaid, "eof"
   else
      TestAssertIs "behind the end", tSaid, "error seeking in file"
   end if
   close file tFile
end TestReadAtUntil

command _ReadForNot
   read from file (sFolder & "/end.txt") for not
end _ReadForNot

command _ReadStdinForNot
   read from stdin for not
end _ReadStdinForNot

-- "not empty" is not text, and no number. Until "not empty", a file is read as what a
-- program writes is: as far as the word "end".
on TestReadWithNot
   local tFile, tSaid
   put sFolder & "/end.txt" into tFile
   put "one end two" & lf into url ("binfile:" & tFile)
   open file tFile for binary read
   read from file tFile until not empty
   put the result into tSaid
   TestAssertIs "until not empty", it, "one end"
   TestAssertIs "which says nothing", tSaid, empty
   read from file tFile until not empty
   put the result into tSaid
   TestAssertIs "and until the end of the file", it, " two" & lf
   TestAssertIs "which says so", tSaid, "eof"
   read from file tFile at 9 until not empty
   TestAssertIs "from a place", it, "two" & lf
   close file tFile

   TestAssertThrow "a number of characters that is none", "_ReadForNot", the long id of me, "EE_READ_NONUMBER"
   TestAssertThrow "and so without a file", "_ReadStdinForNot", the long id of me, "EE_READ_NONUMBER"
end TestReadWithNot

on TestWriteAtEnd
   local tFile
   put sFolder & "/written.txt" into tFile
   open file tFile for binary update
   write "first" to file tFile
   write "second" to file tFile at 1 -- (behind the first character)
   write "end" to file tFile at end
   TestAssertIs "write at end says nothing", the result, empty
   write "E" to file tFile at -1
   write "." to file tFile at end
   close file tFile
   TestAssertIs "what is in the file", url ("binfile:" & tFile), "fsecondenE."
end TestWriteAtEnd

on TestFoldersOfThePerson
   TestSkipIfNot "desktop"
   TestAssert "the home folder is there", there is a folder (the home folder)
   TestAssert "the documents folder has a path", the documents folder contains slash
   TestAssert "the desktop folder has a path", the desktop folder contains slash
   TestAssertIs "the same with the word directory", the home directory, the home folder
end TestFoldersOfThePerson

on TestShortFilesAndFolders
   -- (as "the long files" says more of each)
   local tBefore, tFiles, tFolders
   create folder (sFolder & "/inside")
   put "x" into url ("binfile:" & sFolder & "/a.txt")
   put the defaultFolder into tBefore
   set the defaultFolder to sFolder
   put the short files into tFiles
   put the short folders into tFolders
   set the defaultFolder to tBefore
   TestAssertIs "the short files", tFiles, "a.txt"
   TestAssert "the short folders", "inside" is among the lines of tFolders
end TestShortFilesAndFolders

on TestADriver
   TestSkipIfNot "platform", "linux"
   local tFile
   put sFolder & "/device.txt" into tFile
   put "one" & lf & "two" & lf into url ("binfile:" & tFile)
   __SayNothing
   open driver tFile for read
   TestAssertIs "it is opened", the result, empty
   read from driver tFile until return
   TestAssertIs "a line of it", it, "one" & lf
   read from driver tFile at 5 until return
   TestAssertIs "a line at a place", it, "two" & lf
   __SayNothing
   close driver tFile
   TestAssertIs "it is closed", the result, empty
   close driver tFile
   TestAssertIs "it was closed already", the result, "file is not open"
   open driver (sFolder & "/nowhere") for read
   TestAssertIs "one that is not there", the result, "can't open that file"
end TestADriver

on TestLaunchAProgramTwice
   TestSkipIfNot "platform", "linux"
   local tProgram, tLog, tEnd
   put sFolder & "/program" into tProgram
   put sFolder & "/log.txt" into tLog
   put "#!/bin/sh" & lf & "echo " & quote & "$1" & quote & " >> '" & tLog & "'" & lf & "sleep 2" & lf \
         into url ("binfile:" & tProgram)
   get shell("chmod 755 '" & tProgram & "'")

   __SayNothing
   launch (sFolder & "/a document") with tProgram
   TestAssertIs "the first time", the result, empty
   TestAssert "it is among the openProcesses", tProgram is among the lines of the openProcesses
   launch (sFolder & "/another") with tProgram
   TestAssertIs "the second time", the result, "process is already open"
   -- (so the person is not asked for a password)
   open elevated process tProgram for read
   TestAssertIs "with the rights of the administrator", the result, "process is already open"

   put the milliseconds + 8000 into tEnd
   repeat while tProgram is among the lines of the openProcesses and the milliseconds < tEnd
      wait 50 milliseconds with messages
   end repeat
   TestAssert "it has ended", tProgram is not among the lines of the openProcesses
   TestAssertIs "what it was given", url ("file:" & tLog), sFolder & "/a document" & lf
end TestLaunchAProgramTwice

on TestNoRegistry
   -- (what they do where there is one is in registry.livecodescript)
   TestSkipIf "platform", "win32"
   local tKey, tType, tValue, tSaid
   put "HKEY_CURRENT_USER\Software\OXT-Beyond tests" into tKey
   put queryRegistry(tKey & "\none") into tValue
   put the result into tSaid
   TestAssertIs "queryRegistry", tValue, empty
   TestAssertIs "queryRegistry says", tSaid, "not supported"
   TestAssertIs "queryRegistry with a type", queryRegistry(tKey & "\none", tType), empty
   put setRegistry(tKey & "\none", "x") into tValue
   put the result into tSaid
   TestAssertIs "setRegistry", tValue, false
   TestAssertIs "setRegistry says", tSaid, "not supported"
   TestAssertIs "setRegistry with a type", setRegistry(tKey & "\none", "x", "string"), false
   put deleteRegistry(tKey) into tValue
   put the result into tSaid
   TestAssertIs "deleteRegistry", tValue, false
   TestAssertIs "deleteRegistry says", tSaid, "not supported"
   put listRegistry(tKey) into tValue
   put the result into tSaid
   TestAssertIs "listRegistry", tValue, empty
   TestAssertIs "listRegistry says", tSaid, "not supported"
end TestNoRegistry
