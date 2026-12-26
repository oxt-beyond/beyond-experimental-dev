script "CoreFilesScriptOnlyEncodings"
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

-- A stack that is only a script is a text file. Its text may be in UTF-8 or
-- UTF-16 with a byte order mark, and is the platform's own 256 characters
-- without one; its lines may end as on each system; and a behavior may come after
-- its name. It is saved as UTF-8 with a mark, with its line endings as they were.
-- (bom.livecodescript opens such stacks from strings and URLs, and
-- lineendings.livecodescript has more of line endings.)

local sFiles

on TestTearDown
   local tFile, tStack
   repeat for each item tStack in "ScriptOnly,ScriptOnlyBehavior"
      if there is a stack tStack then
         delete stack tStack
      end if
   end repeat
   repeat for each element tFile in sFiles
      if there is a file tFile then
         delete file tFile
      end if
   end repeat
   put empty into sFiles
end TestTearDown

-- A file to have a stack in, deleted after the test
private function _TempFile
   local tFile
   put the tempName into tFile
   put tFile into sFiles[the number of elements of sFiles + 1]
   return tFile
end _TempFile

-- A text as the bytes of a file: its mark, if it has one, and its characters
private function _Encoded pText, pEncoding
   switch pEncoding
      case "native"
         return textEncode(pText, "native")
      case "UTF-8"
         return numToByte(239) & numToByte(187) & numToByte(191) & textEncode(pText, "UTF-8")
      case "UTF-16LE"
         return numToByte(255) & numToByte(254) & textEncode(pText, "UTF-16LE")
      case "UTF-16BE"
         -- (each two bytes are turned round here: textEncode's "UTF-16BE" was all
         -- zeros on Windows, which is not what is tested here)
         return numToByte(254) & numToByte(255) & _Swapped(textEncode(pText, "UTF-16LE"))
   end switch
end _Encoded

-- The two bytes of each of these numbers in the other order
private function _Swapped pBytes
   local tSwapped, tNumber
   put empty into tSwapped
   repeat with tNumber = 1 to the number of bytes of pBytes div 2
      put byte 2 * tNumber of pBytes & byte 2 * tNumber - 1 of pBytes after tSwapped
   end repeat
   return tSwapped
end _Swapped

on TestEncodings
   TestSkipIfNot "write"
   local tEncoding, tBody, tFile, tSaved, tCaf, tStack
   put "caf" & numToCodepoint(233) into tCaf
   repeat for each item tEncoding in "native,UTF-8,UTF-16LE,UTF-16BE"
      put "on aMessage" & return & "   return" && quote & tCaf into tBody
      if tEncoding is not "native" then
         put space & numToCodepoint(26085) & numToCodepoint(128512) after tBody
      end if
      put quote & return & "end aMessage" & return after tBody
      put _TempFile() into tFile
      put _Encoded("script" && quote & "ScriptOnly" & quote & return & tBody, tEncoding) into URL ("binfile:" & tFile)
      put the long id of stack tFile into tStack
      TestAssertIs tEncoding & ": its name", the short name of tStack, "ScriptOnly"
      TestAssertIs tEncoding & ": its script", the script of tStack, tBody
      TestAssert tEncoding & ": is only a script", the scriptOnly of tStack
      TestAssert tEncoding & ": is not to be seen", not the visible of tStack
      put _TempFile() into tSaved
      save tStack as tSaved
      TestAssertIs tEncoding & ": it is saved", the result, empty
      TestAssert tEncoding & ": as UTF-8", \
            URL ("binfile:" & tSaved) is _Encoded("script" && quote & "ScriptOnly" & quote & return & tBody, "UTF-8")
      delete tStack
   end repeat
end TestEncodings

on TestANameOfOtherThanASCII
   TestSkipIfNot "write"
   local tName, tFile, tStack
   put "ScriptOnly" && numToCodepoint(26085) & numToCodepoint(26412) into tName
   put _TempFile() into tFile
   put _Encoded("script" && quote & tName & quote & return & "-- nothing", "UTF-8") into URL ("binfile:" & tFile)
   put the long id of stack tFile into tStack
   TestAssertIs "its name", the short name of tStack, tName
   -- (its last line gets an end)
   TestAssertIs "its script", the script of tStack, "-- nothing" & return
   save tStack
   TestAssert "it is saved as it was", \
         URL ("binfile:" & tFile) is _Encoded("script" && quote & tName & quote & return & "-- nothing" & return, "UTF-8")
   delete tStack
end TestANameOfOtherThanASCII

on TestABehavior
   TestSkipIfNot "write"
   local tFile, tBehavior, tStack, tText
   put _TempFile() into tBehavior
   put _Encoded("script" && quote & "ScriptOnlyBehavior" & quote & return & "function TheAnswer" & return \
         & "   return 42" & return & "end TheAnswer", "UTF-8") into URL ("binfile:" & tBehavior)
   get the long id of stack tBehavior
   put "script" && quote & "ScriptOnly" & quote && "with behavior" && quote & "ScriptOnlyBehavior" & quote & return \
         & "-- its own script" & return into tText
   put _TempFile() into tFile
   put _Encoded(tText, "UTF-8") into URL ("binfile:" & tFile)
   put the long id of stack tFile into tStack
   TestAssertIs "its behavior", the short name of the behavior of tStack, "ScriptOnlyBehavior"
   TestAssertIs "its script", the script of tStack, "-- its own script" & return
   dispatch function "TheAnswer" to tStack
   TestAssertIs "the behavior's function answers", the result, 42
   save tStack
   TestAssert "it is saved with its behavior", URL ("binfile:" & tFile) is _Encoded(tText, "UTF-8")
   delete tStack
   delete stack "ScriptOnlyBehavior"
end TestABehavior

on TestWhatComesBeforeTheName
   TestSkipIfNot "write"
   local tCase, tBefore, tFile, tStack
   put empty into tBefore["nothing"]
   put space & space into tBefore["spaces"]
   put "/* a comment */" into tBefore["a comment of one line"]
   put "/* a comment" & return & "of two lines */" & space into tBefore["a comment of two lines"]
   repeat for each key tCase in tBefore
      put _TempFile() into tFile
      put tBefore[tCase] & "script" && quote & "ScriptOnly" & quote & return & "on aMessage" & return & "end aMessage" & return \
            into URL ("binfile:" & tFile)
      put the long id of stack tFile into tStack
      TestAssertIs "its name after" && tCase, the short name of tStack, "ScriptOnly"
      TestAssertIs "its script after" && tCase, the script of tStack, "on aMessage" & return & "end aMessage" & return
      delete tStack
   end repeat

   -- a line of its own before the name is not allowed, even an empty one
   local tLine
   put empty into tLine["nothing"]
   put "-- a comment" into tLine["a comment"]
   put "# a comment" into tLine["a comment of the other kind"]
   put "/* a comment */" into tLine["a block comment"]
   repeat for each key tCase in tLine
      put _TempFile() into tFile
      put tLine[tCase] & return & "script" && quote & "ScriptOnly" & quote & return into URL ("binfile:" & tFile)
      TestAssert "no stack after a line of its own:" && tCase, there is not a stack tFile
   end repeat
end TestWhatComesBeforeTheName

-- The first line is as many lines of the file as it has line breaks in comments
-- or after a "\". The script is what comes after them.
on TestAFirstLineOfMoreLines
   TestSkipIfNot "write"
   local tName, tBehavior, tHeader, tCase, tBody, tFile, tStack, tSaved
   put quote & "ScriptOnly" & quote into tName
   put quote & "ScriptOnlyBehavior" & quote into tBehavior
   put "script" && tName && "/* a comment */" into tHeader["a comment"]
   put "script" && tName && "/* a comment" & return & "of two lines */" into tHeader["a comment of two lines"]
   put "script" && tName && "/* a comment" & return & return & "of three */" into tHeader["a comment of three lines"]
   put "script \" & return & space & tName into tHeader["a name on the next line"]
   put "script" && tName && "\" & return & "with behavior" && tBehavior into tHeader["with a behavior on the next line"]
   put "script" && tName && "\" & return & "with \" & return & "behavior" && tBehavior into tHeader["with a behavior on the lines after it"]
   put "-- its own script" & return & return & "on aMessage" & return & "end aMessage" & return into tBody
   repeat for each key tCase in tHeader
      put _TempFile() into tFile
      put tHeader[tCase] & return & tBody into URL ("binfile:" & tFile)
      put the long id of stack tFile into tStack
      TestAssertIs "its name:" && tCase, the short name of tStack, "ScriptOnly"
      TestAssertIs "its script:" && tCase, the script of tStack, tBody
      save tStack
      put "script" && tName into tSaved
      if tCase begins with "with a behavior" then
         put " with behavior" && tBehavior after tSaved
      end if
      -- (what else was in it goes when it is saved, as a comment always did)
      TestAssert "it is saved with one:" && tCase, \
            URL ("binfile:" & tFile) is _Encoded(tSaved & return & tBody, "UTF-8")
      delete tStack
   end repeat
end TestAFirstLineOfMoreLines

-- A file may end with its first line, with or without the line's end
on TestNothingButTheFirstLine
   TestSkipIfNot "write"
   local tName, tHeader, tCase, tEnd, tFile, tStack
   put quote & "ScriptOnly" & quote into tName
   put "script" && tName into tHeader["a name"]
   put "script" && tName && "-- a comment" into tHeader["a name and a comment"]
   put "script" && tName && "/* a comment" & return & "of two lines */" into tHeader["a name and a comment of two lines"]
   put "script" && tName && "with behavior" && quote & "ScriptOnlyBehavior" & quote into tHeader["a name and a behavior"]
   repeat for each key tCase in tHeader
      repeat for each item tEnd in "no line end,a line end"
         put _TempFile() into tFile
         put tHeader[tCase] into URL ("binfile:" & tFile)
         if tEnd is "a line end" then
            put return after URL ("binfile:" & tFile)
         end if
         put the long id of stack tFile into tStack
         TestAssertIs "its name:" && tCase && "and" && tEnd, the short name of tStack, "ScriptOnly"
         TestAssertIs "it has no script:" && tCase && "and" && tEnd, the script of tStack, empty
         delete tStack
      end repeat
   end repeat
end TestNothingButTheFirstLine

on TestLineEndings
   TestSkipIfNot "write"
   local tEnding, tName, tFile, tText, tStack
   put return into tEnding["LF"]
   put numToChar(13) into tEnding["CR"]
   put numToChar(13) & return into tEnding["CRLF"]
   repeat for each key tName in tEnding
      put "script" && quote & "ScriptOnly" & quote & return & "on aMessage" & return & return & "end aMessage" & return into tText
      replace return with tEnding[tName] in tText
      put _TempFile() into tFile
      put _Encoded(tText, "UTF-16LE") into URL ("binfile:" & tFile)
      put the long id of stack tFile into tStack
      TestAssertIs tName & ": its script", the script of tStack, "on aMessage" & return & return & "end aMessage" & return
      save tStack
      TestAssert tName & ": its lines end as before", URL ("binfile:" & tFile) is _Encoded(tText, "UTF-8")
      delete tStack
   end repeat
end TestLineEndings

on TestWhatIsNoScriptOnlyStack
   TestSkipIfNot "write"
   local tText, tFile
   repeat for each line tText in "script" & return & "script ScriptOnly" & return & "scripts" && quote & "ScriptOnly" & quote & return & \
         "script" && quote & "ScriptOnly" & quote && "with" & return & \
         "script" && quote & "ScriptOnly" & quote && "with behavior" & return & \
         "script" && quote & "ScriptOnly" & quote && "with behavior" && "ScriptOnlyBehavior" & return & \
         "script" && quote & "ScriptOnly" & quote && "and more" & return & \
         "just a text"
      put _TempFile() into tFile
      put tText & return & "-- a script" into URL ("binfile:" & tFile)
      TestAssert "not a stack:" && tText, there is not a stack tFile
   end repeat
end TestWhatIsNoScriptOnlyStack
