script "RandomPrograms"
/*
Copyright (C) 2027 OXT-Beyond contributors.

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

-- Run by tools/ci/random_programs.py, with -ui: the programs of random_files.py and
-- random_pictures.py. $RANDOM_PROGRAMS is a file with them, each after a line
-- "@@@ number how". A program is a list of statements, which are done one after another
-- in a folder that is made anew for it, and with a stack of its own if it is about
-- pictures. What each gives is written to stdout after a line "### number": for each of
-- its statements the result, it and the variable tV, where they are others than before,
-- and at the end what is in the folder, and the pictures.

local sOut, sHome, sMask, sPictures, sLeft

on startup
   local tAll, tProgram, tError
   try
      put textDecode(url ("binfile:" & $RANDOM_PROGRAMS), "utf-8") into tAll
      put $RANDOM_PROGRAMS & "-folder" into sHome
      put the umask into sMask
      set the lineDelimiter to return & "@@@ "
      repeat for each line tProgram in tAll
         if tProgram is empty then next repeat
         runOne tProgram
      end repeat
   catch tError
      write "The programs were not run:" && tError & return to stderr
      quit 2
      exit startup
   end try
   quit 0
end startup

private command runOne pProgram
   local tNumber, tHow
   set the lineDelimiter to return
   put word 1 of line 1 of pProgram into tNumber
   put word 2 of line 1 of pProgram into tHow
   delete line 1 of pProgram
   -- (What was written to stdout may not be there yet when a program ends the engine)
   put tNumber into url ("binfile:" & $RANDOM_PROGRAMS & ".at")
   write return & "### " & tNumber & return to stdout
   put empty into sOut
   create folder sHome
   set the defaultFolder to sHome
   if tHow is "pictures" then
      makePictures
      runSteps pProgram
      tellPictures
      removePictures
   else
      makeFiles
      runSteps pProgram
      closeAll
      tellAll sHome, ""
   end if
   set the defaultFolder to sHome & "/.."
   set the umask to sMask
   removeAll sHome
   if there is a folder sHome then
      -- (A link that leads to nothing is in neither list. It goes with the folder above, which
      -- random_programs.py has made)
      add 1 to sLeft
      rename folder sHome to (sHome & "-" & sLeft)
      if there is a folder sHome then
         write "A folder can't be taken away:" && sHome & return to stderr
         quit 2
      end if
   end if
   write textEncode(sOut, "utf-8") to stdout
end runOne

private command runSteps pProgram
   local tV, tLine, tStep, tError, tNow, tResult, tIt, tValue
   put "start" into tV
   put "start" into it
   put shown(tV) into tValue
   put tValue into tIt
   repeat for each line tLine in pProgram
      add 1 to tStep
      if word 1 of tLine is "picture" then
         keepPicture word 2 of tLine, word 3 of tLine
         next repeat
      end if
      forgetTheResult
      try
         do tLine
         put shown(the result) into tNow
         if tNow is not tResult then put tStep && "result" && tNow & return after sOut
         put tNow into tResult
      catch tError
         put "error:" && tStep && asOneLine(tError) & return after sOut
      end try
      put shown(it) into tNow
      if tNow is not tIt then put tStep && "it" && tNow & return after sOut
      put tNow into tIt
      put shown(tV) into tNow
      if tNow is not tValue then put tStep && "tV" && tNow & return after sOut
      put tNow into tValue
   end repeat
end runSteps

-- (What a function of this script gave would be told as the result of a statement without one)
private command forgetTheResult
   return empty
end forgetTheResult

private command makeFiles
   local tLong, tBytes, i
   create folder "in"
   create folder "in/deep"
   put "one" & return & "two, three" & return & return & "four 4" & return into url "binfile:f1"
   repeat with i = 0 to 255
      put numToByte(i) after tBytes
   end repeat
   put tBytes into url "binfile:f2"
   repeat with i = 1 to 400
      put i && "words of a line, " & i * 7 & return after tLong
   end repeat
   put tLong into url "binfile:long"
   put textEncode("a" & numToCodepoint(233) & numToCodepoint(8364) & crlf & "b" & crlf, "utf-8") into url ("binfile:" & numToCodepoint(233) && numToCodepoint(8364) & ".txt")
   put "3" into url "binfile:in/f3"
end makeFiles

-- (A name can have returns in it, and the openFiles has nothing else between two names)
private command closeAll
   local tNames, tFirst, tLast
   put the openFiles into tNames
   repeat with tFirst = 1 to the number of lines of tNames
      repeat with tLast = tFirst to the number of lines of tNames
         close file (line tFirst to tLast of tNames)
         close file (line tFirst to tLast of tNames & return)
      end repeat
   end repeat
end closeAll

-- A stack with three images, the first one empty, and with what else can show one
private command makePictures
   local tPixels, tAlpha, i
   put empty into sPictures
   lock messages
   create invisible stack "Pictures"
   set the defaultStack to "Pictures"
   repeat with i = 1 to 3
      create image ("i" & i)
   end repeat
   repeat with i = 1 to 16 * 8
      put binaryEncode("CCCC", 0, i * 2 - 1, 255 - i, i mod 16 * 17) after tPixels
      put numToByte(i * 2 - 1) after tAlpha
   end repeat
   set the rect of image "i2" to 10, 10, 26, 18
   set the imageData of image "i2" to tPixels
   set the rect of image "i3" to 30, 10, 46, 18
   set the imageData of image "i3" to tPixels
   set the alphaData of image "i3" to tAlpha
   create button "b"
   create field "f"
   set the text of field "f" to "a line" & return & "another"
   create graphic "g"
   set the style of graphic "g" to "rectangle"
   set the filled of graphic "g" to true
   set the rect of graphic "g" to 50, 50, 90, 80
   create button "gone"
   delete button "gone"
end makePictures

-- pBytes, in base64, is what the program calls picture(pNumber), and the file pNumber has after a "p"
private command keepPicture pNumber, pBytes
   put base64Decode(pBytes) into sPictures[pNumber]
   put sPictures[pNumber] into url ("binfile:p" & pNumber)
end keepPicture

private command tellPictures
   local i, tName
   if there is not a stack "Pictures" then exit tellPictures
   set the defaultStack to "Pictures"
   repeat with i = 1 to min(the number of images, 12)
      put "image" && i && the short name of image i & ":" && the rect of image i && the formattedWidth of image i && the formattedHeight of image i \
            && the frameCount of image i && the currentFrame of image i && the paintCompression of image i after sOut
      repeat for each item tName in "imageData,alphaData,text"
         put "," && tName && tellPart(tName, i) after sOut
      end repeat
      put return after sOut
   end repeat
end tellPictures

private function tellPart pName, pNumber
   local tError
   try
      switch pName
         case "imageData"
            return shown(the imageData of image pNumber)
         case "alphaData"
            return shown(the alphaData of image pNumber)
         case "text"
            return shown(the text of image pNumber)
      end switch
   catch tError
      return "error:" && asOneLine(tError)
   end try
end tellPart

private command removePictures
   if there is a stack "Pictures" then delete stack "Pictures"
   -- (What a program may have set for the whole engine)
   set the cursor to empty
   set the imageCacheLimit to 268435456
   set the paintCompression to "rle"
   set the JPEGQuality to 100
   set the clipboardData["text"] to empty
   unlock messages
end removePictures

-- What is in a folder, and in all those that are in it. (A link to a folder is not followed:
-- it can lead to the one that it is in.)
private command tellAll pFolder, pName
   local tName, tPath, tNames, tContent
   put files(pFolder) into tNames
   sort lines of tNames
   repeat for each line tName in tNames
      put pFolder & "/" & tName into tPath
      put linkOf(tPath) into tContent
      if tContent is empty then put shown(url ("binfile:" & tPath)) into tContent
      put "file" && pName & tName & ":" && tContent & return after sOut
   end repeat
   put folders(pFolder) into tNames
   sort lines of tNames
   repeat for each line tName in tNames
      if tName is among the lines of (".." & return & ".") then next repeat
      put pFolder & "/" & tName into tPath
      put linkOf(tPath) into tContent
      put "folder" && pName & tName & ":" && tContent & return after sOut
      if tContent is empty then tellAll tPath, pName & tName & "/"
   end repeat
end tellAll

private function linkOf pPath
   local tPath, tOwn
   put the aliasReference of pPath into tPath
   if the result is not empty then return "-> nothing"
   -- (What is no link is its own reference, and so may be a link above it, as /tmp on a Mac)
   set the itemDelimiter to "/"
   put the aliasReference of (item 1 to -2 of pPath) & "/" & the last item of pPath into tOwn
   if tPath is tOwn then return empty
   return "->" && withoutHome(tPath)
end linkOf

private command removeAll pFolder
   local tName, tPath, tNames
   put files(pFolder) into tNames
   repeat for each line tName in tNames
      delete file (pFolder & "/" & tName)
   end repeat
   put folders(pFolder) into tNames
   repeat for each line tName in tNames
      if tName is among the lines of (".." & return & ".") then next repeat
      put pFolder & "/" & tName into tPath
      if linkOf(tPath) is not empty then
         delete file tPath
      else
         removeAll tPath
      end if
   end repeat
   delete folder pFolder
end removeAll

-- What a value is, on one line: its type, and the value or what stands for a long one
private function shown pValue
   local tHex, tType
   put typeOf(pValue) into tType
   if the length of pValue > 300 then
      get binaryDecode("H*", sha1Digest(textEncode(withoutHome(pValue), "utf-8")), tHex)
      return tType && the length of withoutHome(pValue) && tHex
   end if
   return tType && asOneLine(withoutHome(pValue))
end shown

private function typeOf pValue
   if pValue is an array then return "a"
   if pValue is strictly nothing then return "n"
   if pValue is strictly a boolean then return "l"
   if pValue is strictly an integer then return "i"
   if pValue is strictly a real then return "r"
   if pValue is strictly a binary string then return "b"
   if pValue is strictly a string then return "s"
   return "?"
end typeOf

private function asOneLine pValue
   local tHex
   if pValue is strictly a binary string then
      get binaryDecode("H*", pValue, tHex)
      return "<" & tHex & ">"
   end if
   set the caseSensitive to true
   replace "\" with "\\" in pValue
   replace return with "\n" in pValue
   replace numToCodepoint(13) with "\r" in pValue
   replace tab with "\t" in pValue
   replace numToCodepoint(0) with "\0" in pValue
   return pValue
end asOneLine

-- What the programs call

function ownFolder
   return sHome
end ownFolder

-- A path, or a text that has one in it, without the name of the folder, which is another one
-- each time
function withoutHome pText
   if sHome is in pText then replace sHome with "home" in pText
   return pText
end withoutHome

function repeated pText, pTimes
   local tAll
   repeat pTimes times
      put pText after tAll
   end repeat
   return tAll
end repeated

-- The bytes of a picture that the program brought, or empty
function picture pNumber
   return sPictures[pNumber]
end picture

-- Pixels for an image: as many bytes as pCount says, or as many as the image needs
function pixels pCount, pImage
   local tBytes, tNeeded
   put pCount into tNeeded
   if there is an image pImage then put (the width of image pImage) * (the height of image pImage) * pCount into tNeeded
   if tNeeded > 1000000 then return "too many"
   repeat with i = 1 to min(tNeeded, 251)
      put numToByte(i * 37 mod 256) after tBytes
   end repeat
   repeat until the number of bytes of tBytes >= tNeeded
      put tBytes after tBytes
   end repeat
   return byte 1 to tNeeded of tBytes
end pixels

-- The names of what is in a folder, in an order that is the same everywhere, and of what
-- is known beside a name only what no clock has a part in: the size
function listed pWhat, pFolder
   local tNames, tName, tList
   if pFolder is not empty and there is not a folder pFolder then
      return files(pFolder) & "|" & the result
   end if
   switch pWhat
      case "files"
         if pFolder is empty then put the files into tNames
         else put files(pFolder) into tNames
         break
      case "folders"
         if pFolder is empty then put the folders into tNames
         else put folders(pFolder) into tNames
         break
      case "long files"
         if pFolder is empty then put the long files into tNames
         else put files(pFolder, "detailed") into tNames
         break
      default
         if pFolder is empty then put the detailed folders into tNames
         else put folders(pFolder, "long") into tNames
   end switch
   sort lines of tNames
   if pWhat is among the items of "files,folders" then return tNames
   repeat for each line tName in tNames
      put item 1 to 2 of tName & "," & the number of items of tName & "," & item -2 to -1 of tName & return after tList
   end repeat
   return tList
end listed

-- The files that are open, in an order that is the same everywhere
function openOnes
   local tNames
   put withoutHome(the openFiles) into tNames
   sort lines of tNames
   return tNames
end openOnes
