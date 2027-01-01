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
