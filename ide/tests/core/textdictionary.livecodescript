script "CoreTextDictionary"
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

-- OXT-Beyond: the text Dictionary (Preferences > Dictionary, "Use Dictionary
-- stack instead of a browser instance") lists its entries and leaves the
-- current folder alone. It made the folder of its pages the current one to
-- list them, and left it so until the IDE quit: a script that named a file
-- without a folder then looked there.

local sFolder, sCurrent, sFiles

-- Writes a file of the test and notes it, for TestTeardown
private command __Write pFile, pText
   put textEncode(pText, "UTF-8") into url ("binfile:" & sFolder & slash & pFile)
   put pFile & return after sFiles
end __Write

-- The page of a word, as tools/oxt/text_dictionary.py lays it out. One of
-- them, chosen at random, is shown as the window opens
private function __Entry pName, pType
   return pName & return & "(" & pType & ")" & return & "A word of the test." & return & return & \
         "Syntax:" & return & pName & return & "----" & return & return & \
         "Synonyms:" & return & return & \
         "Params:" & return & return & \
         "Examples:" & return & pName & return & "----" & return & return & \
         "Description:" & return & "It does nothing." & return
end __Entry

on TestSetup
   -- a checkout has the stack without its pages, so it is tried in a folder
   -- with pages of its own, where it looks for them
   put the defaultFolder into sCurrent
   put empty into sFiles
   put tempName() & "-dictionary" into sFolder
   create folder sFolder
   create folder (sFolder & "/exports")
   create folder (sFolder & "/exports/xtalk")
   create folder (sFolder & "/exports/xtalk/resaved")
   __Write "exports/xtalk/substitutions.txt", "*" & tab & "ASTERISK" & return
   __Write "exports/xtalk/resaved/zero function.txt", __Entry("zero", "function")
   __Write "exports/xtalk/resaved/nothing command.txt", __Entry("nothing", "command")
end TestSetup

on TestTeardown
   local tStack
   put sFolder & "/dictionary.oxtstack" into tStack
   lock messages
   if there is a stack tStack then delete stack tStack
   unlock messages
   -- its favourites are read a moment after it opens: not here
   repeat for each line tMessage in the pendingMessages
      if item 3 of tMessage is "hLoadFavs" then cancel item 1 of tMessage
   end repeat
   set the defaultFolder to sCurrent
   repeat for each line tFile in sFiles
      delete file (sFolder & slash & tFile)
   end repeat
   delete file tStack
   delete folder (sFolder & "/exports/xtalk/plugins")
   delete folder (sFolder & "/exports/xtalk/resaved")
   delete folder (sFolder & "/exports/xtalk")
   delete folder (sFolder & "/exports")
   delete folder sFolder
end TestTeardown

-- Opens the text Dictionary on the test's pages, and says what it lists
private function __Listed
   local tStack
   put sFolder & "/dictionary.oxtstack" into tStack
   put url ("binfile:" & revIDESpecialFolderPath("documentation") & \
         "/html_viewer/resources/data/api/oxt_dictionary.oxtstack") into url ("binfile:" & tStack)
   send "openCard" to card 1 of stack tStack
   return the DICT_xTalk of field "tEntries" of card 1 of stack tStack
end __Listed

on TestCurrentFolderKept
   local tListed
   set the defaultFolder to specialFolderPath("home")
   get the defaultFolder
   put __Listed() into tListed
   TestAssert "the entries are listed", tListed is ("nothing command.txt" & return & "zero function.txt")
   if tListed is not ("nothing command.txt" & return & "zero function.txt") then TestDiagnostic tListed
   TestAssert "the current folder is as it was", the defaultFolder is it
   if the defaultFolder is not it then TestDiagnostic the defaultFolder
end TestCurrentFolderKept

on TestEntriesOfAPerson
   local tListed
   create folder (sFolder & "/exports/xtalk/plugins")
   __Write "exports/xtalk/plugins/mine command.txt", __Entry("mine", "command")
   put __Listed() into tListed
   TestAssert "a person's own entry is listed among them", \
         tListed is ("mine command.txt" & return & "nothing command.txt" & return & "zero function.txt")
   if the number of lines of tListed is not 3 then TestDiagnostic tListed
end TestEntriesOfAPerson
