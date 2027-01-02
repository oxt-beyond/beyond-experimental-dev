script "TestRevZipItems"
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

-- What revZip (revzip/) gives back to a script: the items of an archive as
-- they were put in, and the words of each refusal, which scripts compare with.
-- Each of its commands knows by that text whether it failed.

local sFolder, sArchive

on TestSetup
   TestSkipIfNot "external", "revzip"
   TestLoadExternal "revzip"
   put the tempName into sFolder
   create folder sFolder
   put sFolder & "/items.zip" into sArchive
end TestSetup

on TestTearDown
   if sFolder is not empty and there is a folder sFolder then
      revZipCloseArchive sArchive
      repeat for each line tFile in files(sFolder)
         delete file (sFolder & slash & tFile)
      end repeat
      delete folder sFolder
   end if
end TestTearDown

private function _EveryByte
   local tBytes
   repeat with tByte = 0 to 255
      put numToByte(tByte) after tBytes
   end repeat
   return tBytes
end _EveryByte

private function _Item pName
   local tOut
   put "not read" into tOut
   revZipExtractItemToVariable sArchive, pName, "tOut"
   if the result is not empty then
      return the result
   end if
   return tOut
end _Item

private command _WriteArchive
   local tText, tEmpty, tBytes
   put "some text, some text, some text" into tText
   put empty into tEmpty
   put _EveryByte() into tBytes
   revZipOpenArchive sArchive, "write"
   TestAssert "opened to write", the result is empty
   revZipAddItemWithData sArchive, "text", "tText"
   TestAssert "a text is added", the result is empty
   revZipAddItemWithData sArchive, "empty", "tEmpty"
   TestAssert "an empty item is added", the result is empty
   revZipAddUncompressedItemWithData sArchive, "bytes", "tBytes"
   TestAssert "every byte is added", the result is empty
   revZipAddUncompressedItemWithData sArchive, "empty too", "tEmpty"
   TestAssert "an empty item that is stored is added", the result is empty
   revZipCloseArchive sArchive
   TestAssert "written", the result is empty
end _WriteArchive

on TestItemsFromData
   _WriteArchive
   revZipOpenArchive sArchive, "read"
   TestAssert "the items in their order", \
         revZipEnumerateItems(sArchive) is ("text" & return & "empty" & return & "bytes" & return & "empty too" & return)
   TestAssert "the text", _Item("text") is "some text, some text, some text"
   TestAssert "the empty item", _Item("empty") is empty
   TestAssert "every byte", _Item("bytes") is _EveryByte()
   TestAssert "the empty item that is stored", _Item("empty too") is empty
   TestAssert "the size of the text", item 3 of revZipDescribeItem(sArchive, "text") is 31
   TestAssert "the size of every byte", item 3 of revZipDescribeItem(sArchive, "bytes") is 256
   TestAssert "the size of the empty item", item 3 of revZipDescribeItem(sArchive, "empty") is 0
   TestAssert "the text is compressed", item 6 of revZipDescribeItem(sArchive, "text") is "deflate"
   TestAssert "the bytes are stored", item 6 of revZipDescribeItem(sArchive, "bytes") is "none"
   revZipCloseArchive sArchive
end TestItemsFromData

on TestItemsReplaced
   local tShort, tEmpty
   _WriteArchive
   put "short" into tShort
   put empty into tEmpty
   revZipOpenArchive sArchive, "update"
   revZipReplaceItemWithData sArchive, "text", "tEmpty"
   TestAssert "a text replaced with nothing", the result is empty
   revZipReplaceItemWithData sArchive, "empty", "tShort"
   TestAssert "nothing replaced with a text", the result is empty
   revZipRenameItem sArchive, "bytes", "all of them"
   TestAssert "an item renamed", the result is empty
   revZipDeleteItem sArchive, "empty too"
   TestAssert "an item deleted", the result is empty
   revZipCloseArchive sArchive
   TestAssert "updated", the result is empty

   revZipOpenArchive sArchive, "read"
   TestAssert "the items that are left", \
         revZipEnumerateItems(sArchive) is ("text" & return & "empty" & return & "all of them" & return)
   TestAssert "the text is empty", _Item("text") is empty
   TestAssert "the empty item has a text", _Item("empty") is "short"
   TestAssert "the bytes under their new name", _Item("all of them") is _EveryByte()
   revZipCloseArchive sArchive
end TestItemsReplaced

on TestAttributes
   _WriteArchive
   revZipOpenArchive sArchive, "update"
   TestAssert "there are two numbers", \
         the number of items of revZipGetItemAttributes(sArchive, "text") is 2
   -- the longest text they can have
   revZipSetItemAttributes sArchive, "text", 255, 4294967295
   TestAssert "the largest numbers are set", the result is empty
   revZipSetItemAttributes sArchive, "bytes", 0, 0
   TestAssert "the smallest numbers are set", the result is empty
   TestAssert "the largest numbers", revZipGetItemAttributes(sArchive, "text") is "255,4294967295"
   TestAssert "the smallest numbers", revZipGetItemAttributes(sArchive, "bytes") is "0,0"
   revZipCloseArchive sArchive
end TestAttributes

on TestRefusals
   local tText, tOut
   put "text" into tText

   revZipOpenArchive sArchive, "sideways"
   TestAssert "an unknown mode", the result is "ziperr,unknown access mode"
   -- (these two give nothing, and say nothing of a failure)
   TestAssert "the items of an archive that is not open", revZipEnumerateItems(sArchive) is empty
   TestAssert "what an item is, in one that is not open", revZipDescribeItem(sArchive, "text") is empty
   TestAssert "the attributes, in one that is not open", \
         revZipGetItemAttributes(sArchive, "text") is "ziperr,archive not open"
   revZipAddItemWithData sArchive, "text", "tText"
   TestAssert "adding to one that is not open", the result is "ziperr,archive not open"
   revZipReplaceItemWithData sArchive, "text", "tText"
   TestAssert "replacing in one that is not open", the result is "ziperr,archive not open"
   revZipExtractItemToVariable sArchive, "text", "tOut"
   TestAssert "extracting from one that is not open", the result is "ziperr,archive not open"
   revZipRenameItem sArchive, "text", "other"
   TestAssert "renaming in one that is not open", the result is "ziperr,archive not open"
   revZipDeleteItem sArchive, "text"
   TestAssert "deleting from one that is not open", the result is "ziperr,archive not open"

   _WriteArchive
   revZipOpenArchive sArchive, "update"
   TestAssert "what an item is that is not there", revZipDescribeItem(sArchive, "none") is empty
   TestAssert "the attributes of an item that is not there", \
         revZipGetItemAttributes(sArchive, "none") is "ziperr,file not found"
   revZipExtractItemToVariable sArchive, "none", "tOut"
   TestAssert "extracting an item that is not there", the result is "ziperr,file not found"
   revZipExtractItemToFile sArchive, "none", sFolder & "/none"
   TestAssert "extracting to a file an item that is not there", the result is "ziperr,file not found"
   revZipReplaceItemWithData sArchive, "none", "tText"
   TestAssert "replacing an item that is not there", the result is "ziperr,file not found"
   revZipRenameItem sArchive, "none", "other"
   TestAssert "renaming an item that is not there", the result is "ziperr,file not found"
   revZipDeleteItem sArchive, "none"
   TestAssert "deleting an item that is not there", the result is "ziperr,file not found"
   revZipAddItemWithFile sArchive, "none", sFolder & "/none"
   TestAssert "adding a file that is not there", the result begins with "ziperr,"
   revZipCloseArchive sArchive
end TestRefusals

-- The name of each item and the path of the archive, as the callback is told them
local sTold, sOldDefaultStack

on revZipItemsProgress pArchive, pItem, pWhat, pDone, pOf, pAllDone, pAllOf
   -- (on Windows the path is told with that system's own sign between the folders)
   if the platform is "Win32" then replace "\" with "/" in pArchive
   -- (each item has a message as it begins)
   if pDone is 0 and sTold[pItem] is empty then
      put the paramCount && pWhat && pAllOf && pArchive into sTold[pItem]
   end if
end revZipItemsProgress

on TestTheCallbackIsToldEachNameAsItIs
   local tNames, tName, tText, tWrong, tMany, tNumber
   put "plain" into tNames[1]
   put "say" && quote & "hi" & quote into tNames[2]
   put quote into tNames[3]
   put "two" & return & "lines" into tNames[4]
   put numToChar(13) & "a" & numToChar(13) & return & "b" into tNames[5]
   put "caf" & numToCodepoint(233) && quote & numToCodepoint(0x4E2D) & quote into tNames[6]
   -- (a name with very many of them comes another way, and is the same)
   repeat 200 times
      put numToCodepoint(233) & quote after tMany
   end repeat
   put tMany into tNames[7]
   put tMany & "a" into tNames[8]
   put tMany & "ab" into tNames[9]
   put "the text" into tText

   revZipOpenArchive sArchive, "write"
   repeat with tNumber = 1 to 9
      revZipAddItemWithData sArchive, tNames[tNumber], "tText"
      if the result is not empty then
         put "adding" && tNumber & ":" && the result & return after tWrong
      end if
   end repeat
   revZipCloseArchive sArchive
   if the result is not empty then
      put "writing:" && the result & return after tWrong
   end if

   put the defaultStack into sOldDefaultStack
   set the defaultStack to the short name of me
   put empty into sTold
   revZipOpenArchive sArchive, "read"
   revZipSetProgressCallback "revZipItemsProgress"
   repeat with tNumber = 1 to 9
      put empty into tText
      revZipExtractItemToVariable sArchive, tNames[tNumber], "tText"
      if the result is not empty or tText is not "the text" then
         put "reading" && tNumber & ":" && the result && tText & return after tWrong
      end if
      if word 1 to 2 of sTold[tNames[tNumber]] is not "7 unpacking" or word 4 to -1 of sTold[tNames[tNumber]] is not sArchive then
         put "told" && tNumber & ":" && sTold[tNames[tNumber]] & return after tWrong
      end if
   end repeat
   revZipSetProgressCallback empty
   revZipCloseArchive sArchive
   set the defaultStack to sOldDefaultStack
   TestDiagnostic tWrong
   TestAssert "each is added, read and told as it is", tWrong is empty
   TestAssert "nothing else is told", the number of elements of sTold is 9
end TestTheCallbackIsToldEachNameAsItIs
