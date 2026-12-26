script "CoreFilesFileReading"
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

-- What scripts get from open file, read, write, seek and close, and from
-- file: and binfile: URLs: where each starts, what it leaves, and what it
-- says when it cannot. These tests write down what the engine does, odd
-- answers too, so that a change to its file code that would alter one
-- shows up here. (Line endings are in text-line-endings, and files that
-- cannot be opened in file-errors.)

local sFolder

on TestSetup
   TestSkipIfNot "write"
   put TestMakeFolder() into sFolder
end TestSetup

on TestTeardown
   TestRemoveFolder sFolder
end TestTeardown

-- What is in a URL, or the result when it is not empty: "(why)"
private function __Get pURL
   local tData, tResult
   put url pURL into tData
   put the result into tResult
   if tResult is not empty then
      return "(" & tResult & ")" & tData
   end if
   return tData
end __Get

private function __File pData
   local tPath
   put sFolder & "/file.txt" into tPath
   put pData into url ("binfile:" & tPath)
   return tPath
end __File

private function __Bytes pPath
   return url ("binfile:" & pPath)
end __Bytes

--------------------------------------------------------------------------------
-- The ways to open a file

on TestOpenForRead
   local tPath
   put __File("abcdef") into tPath
   open file tPath for binary read
   TestAssertIs "it is in the openFiles", the openFiles, tPath
   read from file tPath for 2
   TestAssertIs "the result, when there is more", the result, empty
   TestAssertIs "read from the start", it, "ab"
   read from file tPath for 2
   TestAssertIs "and on from there", it, "cd"
   read from file tPath for 10
   TestAssertIs "the result, when there is less", the result, "eof"
   TestAssertIs "what there was", it, "ef"
   read from file tPath for 1
   TestAssertIs "the result at the end", the result, "eof"
   TestAssertIs "nothing at the end", it, empty
   write "x" to file tPath
   TestAssertIs "write", the result, "file is not open for write"
   close file tPath
   TestAssertIs "closed", the openFiles, empty
   TestAssertIs "is as it was", __Bytes(tPath), "abcdef"
end TestOpenForRead

on TestOpenForWrite
   local tPath
   put __File("abcdef") into tPath
   open file tPath for binary write
   TestAssertIs "is emptied when it is opened", __Bytes(tPath), empty
   write "12" to file tPath
   write "34" to file tPath
   read from file tPath for 1
   TestAssertIs "read", the result, "file is not open for read"
   close file tPath
   TestAssertIs "what was written, in turn", __Bytes(tPath), "1234"
end TestOpenForWrite

on TestOpenForAppend
   local tPath
   put __File("abc") into tPath
   open file tPath for binary append
   write "de" to file tPath
   write "f" to file tPath
   read from file tPath for 1
   TestAssertIs "read", the result, "file is not open for read"
   close file tPath
   TestAssertIs "is added to", __Bytes(tPath), "abcdef"
end TestOpenForAppend

on TestOpenForUpdate
   local tPath
   put __File("abcdef") into tPath
   open file tPath for binary update
   write "12" to file tPath
   read from file tPath for 2
   TestAssertIs "read goes on where write stopped", it, "cd"
   write "34" to file tPath
   close file tPath
   -- (on macOS it went on at the end)
   TestAssertIs "and write where read did", __Bytes(tPath), "12cd34"
   open file tPath for binary update
   read from file tPath for 2
   write "CD" to file tPath at 2
   close file tPath
   TestAssertIs "write at a place", __Bytes(tPath), "12CD34"
   put "12cd34" into url ("binfile:" & tPath)
   open file tPath for binary update
   read from file tPath until EOF
   write "56" to file tPath
   close file tPath
   TestAssertIs "past the end, it grows", __Bytes(tPath), "12cd3456"
   open file tPath
   write "ab" to file tPath
   close file tPath
   TestAssertIs "open file alone is for update", __Bytes(tPath), "abcd3456"
end TestOpenForUpdate

on TestOpenManyFiles
   local tCount, tWrong
   put 200 into tCount
   repeat with i = 1 to tCount
      open file (sFolder & slash & i) for binary write
      if the result is not empty then
         put i & comma after tWrong
      end if
   end repeat
   TestAssertIs "files that would not open", tWrong, empty
   TestAssertIs "the openFiles", the number of lines of the openFiles, tCount
   repeat with i = 1 to tCount
      write i to file (sFolder & slash & i)
   end repeat
   repeat with i = 1 to tCount
      close file (sFolder & slash & i)
      if __Bytes(sFolder & slash & i) is not i then
         put i & comma after tWrong
      end if
   end repeat
   TestAssertIs "files with something else in them", tWrong, empty
end TestOpenManyFiles

on TestFileThatIsNotOpen
   local tPath
   put __File("abc") into tPath
   read from file tPath for 1
   TestAssertIs "read", the result, "file is not open for read"
   write "x" to file tPath
   TestAssertIs "write", the result, "file is not open for write"
   close file tPath
   TestAssertIs "close", the result, "file is not open"
   TestAssertThrow "seek", "__SeekInClosedFile", the long id of me, "EE_SEEK_NOFILE", tPath
end TestFileThatIsNotOpen

on __SeekInClosedFile pPath
   seek to 1 in file pPath
end __SeekInClosedFile

--------------------------------------------------------------------------------
-- Where in a file

-- "read from file at" counts from 1, and "write to file at" from 0
on TestReadAt
   local tPath
   put __File("abcdef") into tPath
   open file tPath for binary read
   read from file tPath at 1 for 2
   TestAssertIs "at 1", it, "ab"
   read from file tPath at 3 for 2
   TestAssertIs "at 3", it, "cd"
   read from file tPath for 1
   TestAssertIs "and on from there", it, "e"
   read from file tPath at 0 for 1
   TestAssertIs "at 0 there is nothing", the result, "error seeking in file"
   read from file tPath at -2 for 5
   TestAssertIs "at -2 is from the end", it, "ef"
   read from file tPath at 7 for 1
   TestAssertIs "at the end: the result", the result, "eof"
   TestAssertIs "at the end", it, empty
   read from file tPath at 100 for 1
   if the platform is among the items of "MacOS,Win32,Linux" then
      TestAssertIs "past the end", the result, "error seeking in file"
   else if the platform is "HTML5" then
      TestAssertIs "past the end", the result, "eof"
   end if
   close file tPath
end TestReadAt

-- Lines read and written in turn, in a file longer than what is read ahead
on TestReadAndWriteInTurn
   local tPath, tText, tLine, tWrong
   repeat with tLine = 1 to 4000
      put format("%05d", tLine) & return after tText
   end repeat
   put __File(tText) into tPath
   open file tPath for binary update
   repeat with tLine = 1 to 3999 step 2
      read from file tPath until return
      if it is not format("%05d", tLine) & return then
         put tLine into tWrong
         exit repeat
      end if
      write "x" to file tPath
      put "x" into char (tLine * 6 + 1) of tText
      read from file tPath until return
   end repeat
   close file tPath
   TestAssertIs "a line read wrong", tWrong, empty
   TestAssert "each is written where the read stopped", __Bytes(tPath) is tText
end TestReadAndWriteInTurn

on TestWriteAt
   local tPath
   put __File("abcdef") into tPath
   open file tPath for binary update
   write "1" to file tPath at 0
   write "2" to file tPath at 2
   write "3" to file tPath at -1
   close file tPath
   TestAssertIs "at 0, at 2 and at -1", __Bytes(tPath), "1b2de3"
   open file tPath for binary update
   write "x" to file tPath at 8
   TestAssertIs "past the end: the result", the result, empty
   close file tPath
   TestAssertIs "past the end, what is between is zeros", __Bytes(tPath), "1b2de3" & numToByte(0) & numToByte(0) & "x"
end TestWriteAt

on TestSeek
   local tPath
   put __File("abcdef") into tPath
   open file tPath for binary read
   seek to 3 in file tPath
   read from file tPath for 1
   TestAssertIs "seek to 3", it, "d"
   seek relative 1 in file tPath
   read from file tPath for 1
   TestAssertIs "seek relative 1", it, "f"
   seek relative -3 in file tPath
   read from file tPath for 1
   TestAssertIs "seek relative -3", it, "d"
   seek to eof in file tPath
   read from file tPath for 1
   TestAssertIs "seek to eof", the result, "eof"
   seek to 0 in file tPath
   read from file tPath for 1
   TestAssertIs "seek to 0", it, "a"
   close file tPath
end TestSeek

on TestReadUntil
   local tPath
   put __File("one" & numToByte(10) & "two;three" & numToByte(0) & "four") into tPath
   open file tPath for binary read
   read from file tPath until return
   TestAssertIs "return", it, "one" & return
   read from file tPath until ";"
   TestAssertIs "a character", it, "two;"
   read from file tPath until "ee"
   TestAssertIs "more than one character", it, "three"
   read from file tPath until numToByte(0)
   TestAssertIs "a zero", it, numToByte(0)
   read from file tPath until "none"
   TestAssertIs "what is not there: the result", the result, "eof"
   TestAssertIs "what is not there", it, "four"
   close file tPath
end TestReadUntil

on TestReadUnits
   local tPath
   put __File("one two" & return & "three four, five" & return & "six") into tPath
   open file tPath for binary read
   read from file tPath for 1 word
   TestAssertIs "a word", it, "one "
   read from file tPath for 1 line
   TestAssertIs "a line", it, "two" & return
   read from file tPath for 1 item
   TestAssertIs "an item", it, "three four,"
   read from file tPath for 2 lines
   TestAssertIs "two lines: the result", the result, "eof"
   TestAssertIs "two lines", it, " five" & return & "six"
   close file tPath
   put __File(numToByte(1) & numToByte(0) & numToByte(2) & numToByte(0) & numToByte(255) & numToByte(255)) into tPath
   if the processor is among the items of "x86,x86_64,arm,arm64" then
      open file tPath for binary read
      read from file tPath for 2 uInt2
      TestAssertIs "two uInt2", it, "1,2"
      read from file tPath for 1 int2
      TestAssertIs "an int2", it, "-1"
      close file tPath
   end if
end TestReadUnits

-- Nothing asked for is nothing read, and nothing went wrong. (From a file with
-- an encoding, what the result said was what happened to be in memory.)
private command __ReadNothing pPath, pHow
   read from file pPath for 0 chars
   TestAssertIs pHow & ", 0 chars: the result", the result, empty
   TestAssertIs pHow & ", 0 chars", it, empty
   read from file pPath for 0 codepoints
   TestAssertIs pHow & ", 0 codepoints: the result", the result, empty
   TestAssertIs pHow & ", 0 codepoints", it, empty
   read from file pPath for 2 chars
   TestAssertIs pHow & ", 2 chars after that: the result", the result, empty
   TestAssertIs pHow & ", 2 chars after that", it, "ab"
   -- (with some work before each, which leaves other things in memory)
   repeat with i = 1 to 3
      get format("%d %s %5.2f", 123456, "abc", 3.14159)
      read from file pPath at 1 for 0 chars
      TestAssertIs pHow & ", 0 chars at 1: the result, time" && i, the result, empty
      TestAssertIs pHow & ", 0 chars at 1, time" && i, it, empty
   end repeat
end __ReadNothing

on TestReadNothing
   local tPath
   put __File("abcdef") into tPath
   open file tPath for binary read
   __ReadNothing tPath, "binary"
   close file tPath
   open file tPath for text read
   __ReadNothing tPath, "text"
   close file tPath
   open file tPath for "UTF-8" text read
   __ReadNothing tPath, "UTF-8"
   close file tPath
   put __File(textEncode("abcdef", "UTF-16")) into tPath
   open file tPath for "UTF-16" text read
   __ReadNothing tPath, "UTF-16"
   close file tPath
end TestReadNothing

on TestEmptyFile
   local tPath
   put __File(empty) into tPath
   TestAssert "there is a file", there is a file tPath
   TestAssertIs "url file:", __Get("file:" & tPath), empty
   TestAssertIs "url binfile:", __Get("binfile:" & tPath), empty
   open file tPath for binary read
   TestAssertIs "opens", the result, empty
   read from file tPath until EOF
   TestAssertIs "read: the result", the result, "eof"
   TestAssertIs "read", it, empty
   close file tPath
end TestEmptyFile

--------------------------------------------------------------------------------
-- URLs

on TestURLReplacesTheFile
   local tPath
   put __File("a long text") into tPath
   put "short" into url ("binfile:" & tPath)
   TestAssertIs "binfile:", __Bytes(tPath), "short"
   put "in" into url ("file:" & tPath)
   TestAssertIs "file:", __Bytes(tPath), "in"
   put empty into url ("file:" & tPath)
   TestAssertIs "empty leaves an empty file", __Bytes(tPath), empty
   TestAssert "and does not delete it", there is a file tPath
end TestURLReplacesTheFile

on TestDeleteURL
   local tPath
   put __File("x") into tPath
   delete url ("binfile:" & tPath)
   TestAssertIs "the result", the result, empty
   TestAssert "the file is gone", there is no file tPath
   delete url ("file:" & tPath)
   TestAssertIs "a file that is not there", the result, "can't delete that file"
end TestDeleteURL

-- A file on a full disk is cut short, and what wrote it says so, also when it
-- is only the last of the file that there was no room for
on TestWriteThatFailsPartWay
   local tChild, tEngine, tOptions, tOutput, tWritten, tFailed, tWrong
   TestSkipIfNot "platform", "MacOS,Linux"
   TestSkipIf "standalone"
   put the effective filename of me into tChild
   set the itemDelimiter to slash
   put "_write-file-limited.livecodescript" into item -1 of tChild
   set the itemDelimiter to ":"
   -- (the address is <host>:<engine path>)
   put item 2 to -1 of the address into tEngine
   set the itemDelimiter to comma
   if the environment contains "command line" then put "-ui" into tOptions
   -- (16 blocks are 8 or 16 KB, as the shell counts them)
   put shell(format("ulimit -f 16; trap '' XFSZ; OXT_WRITE_TEST_FILE='%s/file.txt' exec \"%s\" %s \"%s\"", \
         sFolder, tEngine, tOptions, tChild)) into tOutput
   repeat for each line tLine in tOutput
      if item 2 to 3 of tLine is "written,whole" then
         add 1 to tWritten[item 1 of tLine]
      else if item 2 to 3 of tLine is "error writing file,cut short" then
         add 1 to tFailed[item 1 of tLine]
      else
         put tLine & return after tWrong
      end if
   end repeat
   TestAssertIs "each is whole or says it is not", tWrong, empty
   repeat for each item tWay in "binfile,file,open file"
      TestAssert "some are written:" && tWay, tWritten[tWay] > 0
      TestAssert "some are not:" && tWay, tFailed[tWay] > 0
   end repeat
end TestWriteThatFailsPartWay

on TestEveryByte
   local tPath, tBytes
   repeat with i = 0 to 255
      put numToByte(i) after tBytes
   end repeat
   put __File(tBytes) into tPath
   TestAssert "url binfile: gives back what was put", __Bytes(tPath) is tBytes
   open file tPath for binary read
   read from file tPath for 256 bytes
   TestAssert "so does read, in binary", it is tBytes
   close file tPath
end TestEveryByte

on TestOneMegabyte
   -- (more than any buffer between the script and the file)
   local tPath, tText, tHalf
   repeat 65536 times
      put "0123456789abcdef" after tText
   end repeat
   put __File(tText) into tPath
   TestAssert "url binfile:", __Bytes(tPath) is tText
   open file tPath for binary update
   read from file tPath for 524288
   put it into tHalf
   write "*" to file tPath
   close file tPath
   TestAssertIs "half of it read", the length of tHalf, 524288
   TestAssertIs "and a star written in the middle", byte 524287 to 524291 of __Bytes(tPath), "ef*12"
   TestAssertIs "it has the size it had", the number of bytes of __Bytes(tPath), 1048576
end TestOneMegabyte
