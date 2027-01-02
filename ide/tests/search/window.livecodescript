script "FindAndReplaceWindow"
/*
Copyright (C) 2027 OXT-Beyond contributors.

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

-- OXT-Beyond: the window of Find and Replace: what it lists and says, what
-- its buttons do, and what it remembers. (What is found and replaced is
-- tested in finding and replacing.)

constant kWindow = "revSearch"
constant kShop = "find test shop"
constant kOther = "find test other"
constant kPreferences = "cFindOptions,cSearchRect"
constant kBoxes = "Name,Script,Field Text,Button Contents,Custom Properties,All Other Object Properties,Case sensitive searching,Whole words,Term is a regular expression,Obey dontSearch properties"

local sSaved, sFolder, sShowing

on TestSetup
   global gREVShowStacks
   local tName
   put gREVShowStacks into sShowing
   put false into gREVShowStacks
   repeat for each item tName in kPreferences
      put the tName of stack "revPreferences" into sSaved[tName]
      set the tName of stack "revPreferences" to empty
   end repeat
   create invisible stack kShop
   set the defaultStack to kShop
   set the name of card 1 to "One"
   create button "invoice b"
   set the script of button "invoice b" to "on mouseUp" & return & "   answer invoice" & return & "end mouseUp"
   create field "Notes"
   put "An invoice" & return & "and one more Invoice" into field "Notes"
   create card "Two"
   create field "invoice c"
   go card 1
   go stack kShop
   __Open
end TestSetup

on TestTeardown
   global gREVShowStacks
   local tName
   if kWindow is among the lines of the openStacks then close stack kWindow
   -- (one that was in memory before the first test stays there, with what was
   -- typed into it: each test begins with a new one)
   if kWindow is among the lines of the mainStacks then delete stack kWindow
   repeat for each item tName in kShop & comma & kOther
      if there is a stack tName then
         revIDESetUnedited tName
         delete stack tName
      end if
   end repeat
   if sFolder is not empty and there is a folder sFolder then revDeleteFolder sFolder
   put empty into sFolder
   repeat for each item tName in kPreferences
      set the tName of stack "revPreferences" to sSaved[tName]
   end repeat
   put sShowing into gREVShowStacks
end TestTeardown

private command __Open
   revIDEOpenPalette "search"
   __Settle
   set the defaultStack to kShop
   __Choose "This stack"
end __Open

private command __Close
   close stack kWindow
   wait 20 milliseconds with messages
end __Close

-- Until what the window, or the IDE's library, has put off for a moment is
-- done. How long that takes depends on what else the computer does.
private command __Settle
   local tLine, tLeft
   repeat 500 times
      wait 10 milliseconds with messages
      put empty into tLeft
      repeat for each line tLine in the pendingMessages
         if item 3 of tLine is among the items of "frLookAgain,frRelist,frPreview" or item 3 of tLine begins with "ideMessageSend" then
            put tLine into tLeft
            exit repeat
         end if
      end repeat
      if tLeft is empty then exit repeat
   end repeat
end __Settle

-- As a click on a button, or a choice in a list
private command __Do pName, pValue, pNumber
   dispatch "tkAction" to stack kWindow with pName, pValue, pNumber
end __Do

-- As the user types it
private command __Type pName, pText
   dispatch "tkSetText" to stack kWindow with pName, pText
   __Do pName, pText
end __Type

private command __Tick pNames
   local tName
   repeat for each item tName in kBoxes
      dispatch "tkSetCheck" to stack kWindow with tName, (tName is among the items of pNames)
   end repeat
end __Tick

-- Chooses pItem in the menu pMenu, or in the one of where to look, as the
-- user does: the engine reads the menu, and sends what it finds in the line
private command __Choose pItem, pMenu
   local tLine, tNumber
   if pMenu is empty then put "Search In" into pMenu
   put 0 into tNumber
   repeat for each line tLine in the text of button pMenu of stack kWindow
      add 1 to tNumber
      -- (a mark, the words, and what is sent)
      if char 3 to (offset("/|", tLine) - 1) of tLine is pItem then
         if the menuHistory of button pMenu of stack kWindow is tNumber then
            -- (the engine says nothing of what is chosen already)
            send "menuPick" && tNumber to button pMenu of stack kWindow
         else
            set the menuHistory of button pMenu of stack kWindow to tNumber
         end if
         exit __Choose
      end if
   end repeat
   throw "no" && pItem && "in the menu" && pMenu
end __Choose

-- Searches, and waits for the end of it
private command __Find pFor, pIn
   if pIn is not empty then __Tick pIn
   __Type "Search Term", pFor
   __Do "Search"
   __Wait
end __Find

private command __Wait
   repeat 400 times
      if the label of button "Search" of stack kWindow is "Find" then exit repeat
      wait 10 milliseconds with messages
   end repeat
end __Wait

private command __Lines pName, pLines
   dispatch "tkChoose" to stack kWindow with pName, pLines
   __Do pName, pLines
end __Lines

private function __List
   return the text of field "Results" of stack kWindow
end __List

-- The names in the list, in its order
private function __Names
   local tLine, tNames
   set the itemDelimiter to tab
   repeat for each line tLine in __List()
      put item 2 of tLine & comma after tNames
   end repeat
   return char 1 to -2 of tNames
end __Names

private function __Says
   return the text of field "tk_line" of stack kWindow
end __Says

private function __Can pName
   return the enabled of button pName of stack kWindow
end __Can

private function __Shown pName
   dispatch function "tkVisible" to stack kWindow with pName
   return the result
end __Shown

private command __AssertSame pWhat, pIs, pShould
   set the caseSensitive to true
   TestDiagnostic "got:" && pIs
   TestAssert pWhat, ("x" & pIs) is ("x" & pShould)
end __AssertSame

private function __Curly pText
   return numToCodepoint(8220) & pText & numToCodepoint(8221)
end __Curly

on TestTheNamesOfTheOldWindow
   local tName
   repeat for each item tName in "Search Term,Replace,Folder"
      TestAssert "the field" && tName, there is a field tName of stack kWindow
   end repeat
   repeat for each item tName in kBoxes
      TestAssert "the check box" && tName, the style of button tName of stack kWindow is "checkbox"
   end repeat
   TestAssert "the button Search", there is a button "Search" of stack kWindow
   TestAssert "the menu Search In", the style of button "Search In" of stack kWindow is "menu"
   TestAssert "names and scripts are ticked, as they were there", the hilite of button "Name" of stack kWindow and the hilite of button "Script" of stack kWindow \
         and not the hilite of button "Field Text" of stack kWindow and not the hilite of button "Case sensitive searching" of stack kWindow
   TestAssert "its title", the title of stack kWindow is "Find and Replace" or the label of stack kWindow is "Find and Replace"
   TestAssert "it is the IDE's", revStackNameIsIDEStack(kWindow) and kWindow is not among the lines of revFilterStacksList(the openStacks)
   TestAssert "it is kept as text, with no controls", the scriptOnly of stack kWindow
end TestTheNamesOfTheOldWindow

on TestASearch
   local tList
   __AssertSame "what it is for", __Says(), "Look through stacks, folders and variables"
   TestAssert "nothing to replace", not __Can("Replace All") and not __Can("Replace in Chosen") and not __Can("Go There") and not __Can("Inspect") and not __Can("Remove from List")
   __Find "invoice", "Name,Script,Field Text"
   __AssertSame "what was found", __List(), "Button" & tab & "invoice b" & tab & "One" & tab & kShop & tab & 2 & return & \
         "Field" & tab & "invoice c" & tab & "Two" & tab & kShop & tab & 1 & return & \
         "Field" & tab & "Notes" & tab & "One" & tab & kShop & tab & 2
   __AssertSame "how much", __Says(), "5 places in 3 objects"
   TestAssert "the first of it is chosen", the hilitedLines of field "Results" of stack kWindow is 1
   __AssertSame "and described", the text of field "Item Info" of stack kWindow, "Button" && __Curly("invoice b") && "on card" && __Curly("One") && "of stack" && __Curly(kShop)
   __AssertSame "with its places", the text of field "Places" of stack kWindow, "Name" & tab & tab & "invoice b" & return & "Script" & tab & 2 & tab & "answer invoice"
   TestAssert "now there is something to do", __Can("Replace All") and __Can("Replace in Chosen") and __Can("Go There") and __Can("Inspect") and __Can("Remove from List")
   TestAssert "and nothing to take back", not __Shown("Undo")
   __Find "no such word", empty
   __AssertSame "nothing is listed", __List(), empty
   __AssertSame "and why", the text of field "Feedback" of stack kWindow, "Nothing was found for" && __Curly("no such word") & "."
   __AssertSame "above too", __Says(), "Nothing found"
   TestAssert "what was there is gone", the text of field "Places" of stack kWindow is empty and the text of field "Item Info" of stack kWindow is empty
   __Find "invoice", empty
   __AssertSame "the sentence goes with the next search", the text of field "Feedback" of stack kWindow, empty
end TestASearch

on TestWhatWasChangedSinceTheSearch
   __Find "invoice", "Name"
   __AssertSame "two names", __Names(), "invoice b,invoice c"
   __Type "Search Term", "Notes"
   __AssertSame "another word", __Says(), "Changed: press Find to search again"
   TestAssert "what is listed is not replaced by mistake", not __Can("Replace All") and not __Can("Replace in Chosen")
   __AssertSame "it is still listed", __Names(), "invoice b,invoice c"
   __Do "Replace All"
   TestAssert "not by a script either", there is a button "invoice b" of card 1 of stack kShop
   __Do "Search"
   __Wait
   __AssertSame "the other word", __Names(), "Notes"
   __Type "Search Term", "INVOICE"
   __Do "Search"
   __Wait
   __AssertSame "any case", __Names(), "invoice b,invoice c"
   -- a check box searches again by itself, as the last search was quick
   dispatch "tkSetCheck" to stack kWindow with "Case sensitive searching", true
   __Do "Case sensitive searching", true
   __Wait
   __AssertSame "this case", __List(), empty
   dispatch "tkSetCheck" to stack kWindow with "Case sensitive searching", false
   __Do "Case sensitive searching", false
   __Wait
   __AssertSame "any case again", __Names(), "invoice b,invoice c"
   __Choose "This card"
   __AssertSame "another place to look waits for Find", __Says(), "Changed: press Find to search again"
   -- what to put in its place is no other search
   __Find "invoice", empty
   __AssertSame "on this card", __Names(), "invoice b"
   __Type "Replace", "receipt"
   __AssertSame "the words in Replace change nothing", __Says(), "1 place in 1 object"
end TestWhatWasChangedSinceTheSearch

on TestSorting
   __Find "invoice", "Name,Script,Field Text"
   __AssertSame "by name at first", __Names(), "invoice b,invoice c,Notes"
   __Do "Results", "sort", 2
   __AssertSame "the other way round", __Names(), "Notes,invoice c,invoice b"
   __Do "Results", "sort", 1
   __AssertSame "by type", __Names(), "invoice b,Notes,invoice c"
   __Do "Results", "sort", 3
   __AssertSame "by card", item 3 of __Names(), "invoice c"
   __Do "Results", "sort", 5
   __AssertSame "by the number of places", item 1 of __Names(), "invoice c"
   __Do "Results", "sort", 5
   __AssertSame "the most first", item 3 of __Names(), "invoice c"
   -- what is chosen stays chosen
   __Lines "Results", 3
   __Do "Results", "sort", 5
   __AssertSame "what was chosen still is", the hilitedLines of field "Results" of stack kWindow, 1
   __Close
   __Open
   __Find "invoice", "Name,Script,Field Text"
   __AssertSame "and the next time", item 1 of __Names(), "invoice c"
end TestSorting

on TestReplaceAllAndUndo
   __Find "invoice", "Name,Script,Field Text"
   __Type "Replace", "receipt"
   __Do "Replace All"
   __AssertSame "it is told", __Says(), "Replaced in 5 places of 3 objects"
   __AssertSame "and listed, each by its new name", __List(), "Field" & tab & "Notes" & tab & "One" & tab & kShop & tab & "2 replaced" & return & \
         "Button" & tab & "receipt b" & tab & "One" & tab & kShop & tab & "2 replaced" & return & \
         "Field" & tab & "receipt c" & tab & "Two" & tab & kShop & tab & "1 replaced"
   TestAssert "it is so", the script of button "receipt b" of card 1 of stack kShop contains "answer receipt" and field "Notes" of card 1 of stack kShop is "An receipt" & return & "and one more receipt"
   TestAssert "there is nothing left to replace", not __Can("Replace All") and not __Can("Replace in Chosen")
   TestAssert "but something to take back", __Shown("Undo")
   __AssertSame "the one that was chosen still is", the text of field "Item Info" of stack kWindow, "Button" && __Curly("receipt b") && "on card" && __Curly("One") && "of stack" && __Curly(kShop)
   __AssertSame "its places are what was put in", the text of field "Places" of stack kWindow, "Name" & tab & tab & "receipt b" & return & "Script" & tab & 2 & tab & "answer receipt"
   __Do "Undo"
   __AssertSame "taken back is told", __Says(), "Taken back in 5 places of 3 objects"
   __AssertSame "and listed", __Names(), "invoice b,invoice c,Notes"
   TestAssert "nothing more to take back", not __Shown("Undo") and __Can("Replace All")
   __Type "Replace", "INVOICE"
   __Find "INVOICE", "Name"
   __Do "Replace All"
   __Do "Undo"
   __Type "Replace", "invoice"
   __Do "Replace All"
   __AssertSame "the same words", __Says(), "Nothing was changed: it is the same as it was"
end TestReplaceAllAndUndo

on TestUndoOfAnotherSearch
   __Find "invoice", "Name"
   __Type "Replace", "receipt"
   __Do "Replace All"
   __Find "receipt", "Name"
   __AssertSame "another search", __Names(), "receipt b,receipt c"
   TestAssert "it can still be taken back", __Shown("Undo")
   __Do "Undo"
   TestAssert "it is", there is a button "invoice b" of card 1 of stack kShop
   TestAssert "what is listed is not so any more: it is not replaced", not __Can("Replace All")
end TestUndoOfAnotherSearch

on TestWhatTheButtonIsFor
   __Find "invoice", "Name,Script,Field Text"
   __AssertSame "one object", the label of button "Replace in Chosen" of stack kWindow, "Replace in This Object"
   __Lines "Results", "1,2"
   __AssertSame "two", the label of button "Replace in Chosen" of stack kWindow, "Replace in 2 Objects"
   __AssertSame "the first is described", the text of field "Item Info" of stack kWindow, \
         "First of 2: Button" && __Curly("invoice b") && "on card" && __Curly("One") && "of stack" && __Curly(kShop)
   __Lines "Results", 3
   __Lines "Places", 2
   __AssertSame "one place", the label of button "Replace in Chosen" of stack kWindow, "Replace This Place"
   __Type "Replace", "receipt"
   __Do "Replace in Chosen"
   __AssertSame "only that", the text of field "Notes" of card 1 of stack kShop, "An invoice" & return & "and one more receipt"
   __AssertSame "one of its two", item 5 of __Row(3), "1 of 2 replaced"
   __AssertSame "the same place is chosen", the hilitedLines of field "Places" of stack kWindow, 2
   TestAssert "which is done", not __Can("Replace in Chosen") and not __Can("Remove from List")
   __Lines "Places", 1
   TestAssert "the other is not", __Can("Replace in Chosen") and __Can("Remove from List")
   __Lines "Places", "1,2"
   __AssertSame "two places", the label of button "Replace in Chosen" of stack kWindow, "Replace 2 Places"
   __Do "Replace in Chosen"
   __AssertSame "the one that was left", the text of field "Notes" of card 1 of stack kShop, "An receipt" & return & "and one more receipt"
   __AssertSame "told as one", __Says(), "Replaced in 1 place of 1 object"
   __Lines "Results", 1
   __AssertSame "an object again", the label of button "Replace in Chosen" of stack kWindow, "Replace in This Object"
   __Do "Replace in Chosen"
   TestAssert "only in this one", there is a button "receipt b" of card 1 of stack kShop and there is a field "invoice c" of card 2 of stack kShop
end TestWhatTheButtonIsFor

private function __Row pLine
   local tRow
   put line pLine of __List() into tRow
   replace comma with "." in tRow
   replace tab with comma in tRow
   return tRow
end __Row

-- (a click in a list gives it the focus)
on TestTheListThatIsWorkedIn
   __Find "invoice", "Name,Script,Field Text"
   __AssertSame "the objects at first", the label of button "Replace in Chosen" of stack kWindow, "Replace in This Object"
   send "focusIn" to field "Places" of stack kWindow
   __AssertSame "the places, also when their chosen line was clicked", the label of button "Replace in Chosen" of stack kWindow, "Replace This Place"
   send "focusIn" to field "Results" of stack kWindow
   __AssertSame "and the objects again", the label of button "Replace in Chosen" of stack kWindow, "Replace in This Object"
   send "focusIn" to field "Places" of stack kWindow
   __Lines "Results", 2
   __AssertSame "one that was chosen", the label of button "Replace in Chosen" of stack kWindow, "Replace in This Object"
   __Find "no such word", empty
   send "focusIn" to field "Places" of stack kWindow
   __AssertSame "there is no place", the label of button "Replace in Chosen" of stack kWindow, "Replace in This Object"
end TestTheListThatIsWorkedIn

on TestTakingOffTheList
   __Find "invoice", "Name,Script,Field Text"
   __Lines "Results", 2
   __Do "Remove from List"
   __AssertSame "one object less", __Names(), "invoice b,Notes"
   __AssertSame "the next one is chosen", the hilitedLines of field "Results" of stack kWindow, 2
   __AssertSame "and counted", __Says(), "4 places in 2 objects"
   __Lines "Places", 1
   __Do "Remove from List"
   __AssertSame "one place less", the text of field "Places" of stack kWindow, "Text" & tab & 2 & tab & "and one more Invoice"
   __AssertSame "counted too", __Says(), "3 places in 2 objects"
   send "deleteKey" to field "Places" of stack kWindow
   __AssertSame "the Delete key does it: an object with no place left goes", __Names(), "invoice b"
   -- it goes on with the places of the next object, and takes none of the
   -- objects off when the key is pressed once more
   __AssertSame "on with the next", the label of button "Replace in Chosen" of stack kWindow, "Replace This Place"
   send "deleteKey" to field "Places" of stack kWindow
   __AssertSame "place by place", the text of field "Places" of stack kWindow, "Script" & tab & 2 & tab & "answer invoice"
   send "deleteKey" to field "Places" of stack kWindow
   __AssertSame "to the last", __List(), empty
   __AssertSame "with nothing left it is for objects again", the label of button "Replace in Chosen" of stack kWindow, "Replace in This Object"
   __Find "invoice", "Name,Script"
   __Lines "Results", 2
   __Do "Remove from List"
   __AssertSame "one of two", __Names(), "invoice b"
   __Type "Replace", "receipt"
   __Do "Replace All"
   TestAssert "only what is left is replaced", there is a button "receipt b" of card 1 of stack kShop and field "Notes" of card 1 of stack kShop is "An invoice" & return & "and one more Invoice"
   __Do "Undo"
   __Lines "Results", 1
   send "backspaceKey" to field "Results" of stack kWindow
   __AssertSame "nothing left", __List(), empty
   TestAssert "and nothing to do", not __Can("Replace All") and not __Can("Remove from List")
end TestTakingOffTheList

on TestWhatItWouldBe
   local tStyled
   __Find "invoice", "Field Text"
   put the styledText of field "Places" of stack kWindow into tStyled
   TestAssert "what was found is marked", tStyled[1]["runs"][3]["text"] is "invoice" and tStyled[1]["runs"][3]["style"]["backgroundColor"] is not empty
   __Type "Replace", "receipt"
   __Settle
   __AssertSame "what it would be is beside it", the text of field "Places" of stack kWindow, "Text" & tab & 1 & tab & "An invoicereceipt" & return & "Text" & tab & 2 & tab & "and one more Invoicereceipt"
   put the styledText of field "Places" of stack kWindow into tStyled
   TestAssert "what goes is struck out", "strikeout" is in tStyled[1]["runs"][3]["style"]["textStyle"] and tStyled[1]["runs"][4]["text"] is "receipt" \
         and tStyled[1]["runs"][4]["style"]["backgroundColor"] is not tStyled[1]["runs"][3]["style"]["backgroundColor"]
   dispatch "tkSetCheck" to stack kWindow with "Keep Capitals", true
   __Do "Keep Capitals", true
   __Settle
   __AssertSame "with its capitals", line 2 of the text of field "Places" of stack kWindow, "Text" & tab & 2 & tab & "and one more InvoiceReceipt"
   __Do "Replace All"
   __AssertSame "and so it is", the text of field "Notes" of card 1 of stack kShop, "An receipt" & return & "and one more Receipt"
   __AssertSame "the list has it once", line 2 of the text of field "Places" of stack kWindow, "Text" & tab & 2 & tab & "and one more Receipt"
   __Do "Undo"
   __Type "Replace", "a" & return & "b" & tab & "c"
   __Settle
   __AssertSame "several lines in one", line 1 of the text of field "Places" of stack kWindow, "Text" & tab & 1 & tab & "An invoicea b c"
end TestWhatItWouldBe

on TestWhereToLook
   local tScope
   repeat for each item tScope in "The current selection,This card,This stack,This stack file,This stack file and its stack files,All open stacks,All open stack files,All stacks in memory,One of the open stack files,All stack files in a folder,Global variables"
      __Choose tScope
      TestAssert tScope & ": the menu of stacks", __Shown("Specific Stack") is (tScope is "One of the open stack files")
      TestAssert tScope & ": the words beside", __Shown("where") is (tScope is not "One of the open stack files")
      TestAssert tScope & ": the folder", __Shown("Folder") is (tScope is "All stack files in a folder") and __Shown("Choose Folder") is __Shown("Folder") and __Shown("Folders In It") is __Shown("Folder")
      TestAssert tScope & ": which cards", __Shown("Marked or Unmarked") is (tScope is not among the items of "The current selection,Global variables")
      TestAssert tScope & ": what to look at", __Can("Script") is (tScope is not "Global variables")
   end repeat
   __Choose "This card"
   __AssertSame "which card", the text of field "where" of stack kWindow, "card One of" && kShop
   __Choose "This stack"
   __AssertSame "which stack", the text of field "where" of stack kWindow, kShop
   -- (words that have no room are there again when they have)
   -- (the window opens as wide as it was left the last time)
   set the width of stack kWindow to the minWidth of stack kWindow
   set the name of stack kShop to "find test shop with a name that is much longer than the room beside the menu"
   __Settle
   TestAssert "cut to its room", the text of field "where" of stack kWindow ends with numToCodepoint(8230)
   set the width of stack kWindow to 1300
   __AssertSame "and not when there is more of it", the text of field "where" of stack kWindow, "find test shop with a name that is much longer than the room beside the menu"
   set the name of stack "find test shop with a name that is much longer than the room beside the menu" to kShop
   create invisible stack "find test settings"
   set the mainStack of stack "find test settings" to kShop
   set the defaultStack to kShop
   __Choose "This stack file"
   __AssertSame "which file", the text of field "where" of stack kWindow, kShop && "and 1 substack"
   __Choose "One of the open stack files"
   TestAssert "the open ones", kShop is in the text of button "Specific Stack" of stack kWindow
   TestAssert "none of the IDE's", kWindow is not in the text of button "Specific Stack" of stack kWindow
   __Choose "The current selection"
   __AssertSame "what is selected", the text of field "where" of stack kWindow, "Nothing is selected"
end TestWhereToLook

on TestTheIDEsStacks
   global gREVShowStacks
   __Choose "All open stacks"
   __AssertSame "the stacks that are open", the text of field "where" of stack kWindow, the number of lines of revFilterStacksList(the openStacks) && "stacks"
   -- Show IDE Stacks in Lists, and the message that the IDE sends then
   put true into gREVShowStacks
   send "revFeedBack" to stack kWindow
   __Settle
   TestDiagnostic the text of field "where" of stack kWindow
   TestAssert "the IDE's are open too", word 1 of the text of field "where" of stack kWindow is the number of lines of the openStacks and the number of lines of the openStacks > 1
   __Choose "One of the open stack files"
   TestAssert "and can be chosen", kWindow is in the text of button "Specific Stack" of stack kWindow
   put false into gREVShowStacks
   send "revFeedBack" to stack kWindow
   __Settle
   TestAssert "and not any more", kWindow is not in the text of button "Specific Stack" of stack kWindow
end TestTheIDEsStacks

on TestWhatIsWrongIsSaid
   __Find empty, "Name"
   __AssertSame "no word", the text of field "Feedback" of stack kWindow, "Type what to look for."
   __Find "(", "Name,Term is a regular expression"
   __AssertSame "a pattern with a mistake", the text of field "Feedback" of stack kWindow, "There is a mistake in the regular expression."
   __Find "a", "Whole words"
   __AssertSame "nothing to look at", the text of field "Feedback" of stack kWindow, "Tick at least one of the boxes after" && __Curly("Look at") & "."
   __Tick "Name,Script"
   __Choose "The current selection"
   __Find "a", empty
   __AssertSame "no selection", the text of field "Feedback" of stack kWindow, "Nothing is selected."
   __Choose "All stack files in a folder"
   __Type "Folder", "/no/such/folder"
   __Find "a", empty
   __AssertSame "no folder", the text of field "Feedback" of stack kWindow, "There is no such folder."
   set the dontSearch of card 1 of stack kShop to true
   __Choose "This card"
   __Find "invoice", "Name,Obey dontSearch properties"
   __AssertSame "a card not to be searched", the text of field "Feedback" of stack kWindow, "This card says not to search it (its dontSearch is set)."
   set the dontSearch of card 1 of stack kShop to false
   __Choose "Marked cards only", "Marked or Unmarked"
   __Find "invoice", "Name"
   __AssertSame "one that is not marked", the text of field "Feedback" of stack kWindow, "This card is not marked."
   set the mark of card 1 of stack kShop to true
   __Choose "Unmarked cards only", "Marked or Unmarked"
   __Find "invoice", "Name"
   __AssertSame "one that is", the text of field "Feedback" of stack kWindow, "This card is marked."
end TestWhatIsWrongIsSaid

on TestItIsRemembered
   local tRect
   __Tick "Script,Custom Properties,Whole words"
   __Type "Search Term", "one" & return & "two"
   __Type "Replace", "three"
   dispatch "tkSetCheck" to stack kWindow with "Keep Capitals", true
   __Choose "All stack files in a folder"
   __Type "Folder", "/a folder, with a comma"
   dispatch "tkSetCheck" to stack kWindow with "Folders In It", false
   set the rect of stack kWindow to 40,60,840,660
   __Close
   -- (what the next session finds)
   TestAssert "in the preferences", the cFindOptions of stack "revPreferences" is not empty
   revIDEOpenPalette "search"
   wait 20 milliseconds with messages
   TestAssert "the boxes", the hilite of button "Script" of stack kWindow and the hilite of button "Custom Properties" of stack kWindow and the hilite of button "Whole words" of stack kWindow \
         and not the hilite of button "Name" of stack kWindow and the hilite of button "Keep Capitals" of stack kWindow and not the hilite of button "Folders In It" of stack kWindow
   __AssertSame "what was looked for", the text of field "Search Term" of stack kWindow, "one" & return & "two"
   __AssertSame "what was put in", the text of field "Replace" of stack kWindow, "three"
   __AssertSame "the folder", the text of field "Folder" of stack kWindow, "/a folder, with a comma"
   TestAssert "where to look", __Shown("Folder")
   put the rect of stack kWindow into tRect
   __AssertSame "its size", item 3 of tRect - item 1 of tRect & comma & item 4 of tRect - item 2 of tRect, "800,600"
   TestAssert "nothing is listed", __List() is empty and __Says() is "Look through stacks, folders and variables"
end TestItIsRemembered

on TestOpenedAgainWhileOpen
   __Find "invoice", "Name"
   revIDEOpenPalette "search"
   wait 20 milliseconds with messages
   __AssertSame "what is listed stays", __Names(), "invoice b,invoice c"
   TestAssert "in the same window", the mode of stack kWindow is not 0
end TestOpenedAgainWhileOpen

on TestWordsThatAreSelected
   __Close
   set the defaultStack to kShop
   focus on field "Notes"
   select word 2 of line 1 of field "Notes" of card 1 of stack kShop
   TestDiagnostic "selected:" && the selectedText
   if the selectedText is not "invoice" then
      TestSkip "the words that are selected", "nothing can be selected without a window"
      exit TestWordsThatAreSelected
   end if
   __Open
   __AssertSame "are what to look for", the text of field "Search Term" of stack kWindow, "invoice"
   focus on field "Notes" of card 1 of stack kShop
   select line 1 to 2 of field "Notes" of card 1 of stack kShop
   revIDEOpenPalette "search"
   __AssertSame "not if they are several lines", the text of field "Search Term" of stack kWindow, "invoice"
end TestWordsThatAreSelected

on TestGoThere
   local tObject, tOpen, tStack
   -- (this hears what the Property Inspector is asked to show)
   create invisible stack kOther
   set the script of stack kOther to "on listen" & return & "revIDESubscribe " & quote & "ideInspectObjects" & quote & return & "end listen" & return & \
         "on forget" & return & "revIDEUnsubscribe " & quote & "ideInspectObjects" & quote & return & "end forget" & return & \
         "on ideInspectObjects pObjects" & return & "set the cObjects of me to pObjects" & return & "end ideInspectObjects"
   send "listen" to stack kOther
   put the openStacks into tOpen
   create card "Three" in stack kShop
   set the defaultStack to kShop
   go card 1 of stack kShop
   __Find "invoice", "Name,Script,Field Text"
   -- a name: the card it is on, and the Inspector
   __Lines "Results", 2
   __Do "Go There"
   __AssertSame "the card of a field", the short name of this card of stack kShop, "Two"
   __AssertSame "and its properties", the cObjects of stack kOther, the long id of field "invoice c" of card "Two" of stack kShop
   __Lines "Results", 1
   __Do "Inspect"
   __AssertSame "another one's", the cObjects of stack kOther, the long id of button "invoice b" of card "One" of stack kShop
   send "forget" to stack kOther
   repeat for each line tStack in the openStacks
      if tStack is not among the lines of tOpen then close stack tStack
   end repeat
   set the defaultStack to kShop
   -- words in a field
   __Lines "Results", 3
   __Do "Places", "open", 2
   __AssertSame "the card of the words", the short name of this card of stack kShop, "One"
   TestDiagnostic the selectedText
   TestDiagnostic the selectedChunk
   if the selectedChunk is not empty then
      __AssertSame "the words are selected", the selectedText, "Invoice"
   end if
   -- a card
   __Find "Three", "Name"
   __Do "Results", "open", 1
   __AssertSame "a card", the short name of this card of stack kShop, "Three"
   -- one that is gone
   __Find "invoice c", "Name"
   delete card "Two" of stack kShop
   __Do "Go There"
   __AssertSame "one that is not there any more", the text of field "problem" of stack kWindow, "It is not there any more"
   __Type "Replace", "x"
   __Do "Replace All"
   __AssertSame "nor replaced", __Says(), "Replaced in 0 places of 0 objects, 1 could not be"
end TestGoThere

on TestStacksThatAreNotOpen
   local tFile
   put specialFolderPath("temporary") & "/find-window-" & the milliseconds into sFolder
   create folder sFolder
   put sFolder & "/other.livecode" into tFile
   create invisible stack kOther
   create button "invoice" in card 1 of stack kOther
   save stack kOther as tFile
   delete stack kOther
   set the defaultStack to kShop
   __Choose "All stack files in a folder"
   __Type "Folder", sFolder
   __Find "invoice", "Name"
   __AssertSame "found in a file", __List(), "Button" & tab & "invoice" & tab & "card id 1002" & tab & kOther & tab & 1
   __AssertSame "on a card with no name", the text of field "Item Info" of stack kWindow, "Button" && __Curly("invoice") && "on card id 1002 of stack" && __Curly(kOther)
   TestAssert "nothing has to be known", not __Shown("Save Them")
   __Type "Replace", "receipt"
   __Do "Replace All"
   __AssertSame "what was changed and is not open", the text of field "Notice" of stack kWindow, "Changed, but not open:" && kOther
   TestAssert "can be saved here", __Shown("Save Them")
   __Do "Save Them"
   __AssertSame "it is", __Says(), "Saved 1 stack file"
   TestAssert "and the line is gone", not __Shown("Save Them") and not __Shown("Notice")
   __Find "nothing", empty
   __Close
   TestAssert "its file has it", there is a button "receipt" of card 1 of stack tFile
   -- another stack of its name is in memory
   delete stack kOther
   create invisible stack kOther
   set the defaultStack to kShop
   __Open
   __Choose "All stack files in a folder"
   __Find "receipt", "Name"
   __AssertSame "a file that was not looked in", the text of field "Notice" of stack kWindow, "Not looked in, because another stack of the same name is in memory: other.livecode"
   TestAssert "nothing to save", not __Shown("Save Them")
   __Choose "This stack"
   __Find "invoice", empty
   TestAssert "the next search has nothing to say", not __Shown("Notice")
end TestStacksThatAreNotOpen

on TestAScriptWithAnError
   __Find "end mouseUp", "Script"
   __Type "Replace", "end mouseDown"
   __Do "Replace All"
   __AssertSame "told above", __Says(), "Replaced in 1 place of 1 object, 1 script with an error now"
   TestAssert "and beside its name", the text of field "problem" of stack kWindow begins with "Line 3 of its script"
   __Do "Undo"
   __AssertSame "and not after Undo", the text of field "problem" of stack kWindow, empty
end TestAScriptWithAnError

on TestVariables
   global gFindWindowTest
   put "an invoice" into gFindWindowTest
   __Choose "Global variables"
   __Find "an invoice", empty
   __AssertSame "a variable", __List(), "Variable" & tab & "gFindWindowTest" & tab & tab & tab & 1
   __AssertSame "described", the text of field "Item Info" of stack kWindow, "Global variable gFindWindowTest"
   TestAssert "there is no place to go to", not __Can("Go There") and not __Can("Inspect") and __Can("Replace All")
   __Type "Replace", "a receipt"
   __Do "Replace All"
   __AssertSame "replaced", gFindWindowTest, "a receipt"
   delete global gFindWindowTest
end TestVariables

on TestStoppingIt
   local i, tPath, tStack
   set the defaultStack to kShop
   lock screen
   lock messages
   repeat with i = 1 to 2000
      create graphic ("invoice" && i)
   end repeat
   unlock messages
   unlock screen
   __Tick kBoxes
   __Tick "Name,Script,Field Text,Button Contents,Custom Properties,All Other Object Properties"
   __Type "Search Term", "invoice"
   __Do "Search"
   __AssertSame "the button stops it", the label of button "Search" of stack kWindow, "Stop"
   TestAssert "it says where it is", __Says() begins with "Looking in" and the visible of graphic "tk_progress" of stack kWindow
   TestAssert "nothing can be replaced meanwhile", not __Can("Replace All") and not __Can("Remove from List")
   wait 60 milliseconds with messages
   __Do "Search"
   __AssertSame "stopped", the label of button "Search" of stack kWindow, "Find"
   TestAssert "the line along the header is gone", not the visible of graphic "tk_progress" of stack kWindow
   TestDiagnostic __Says()
   TestAssert "what was found until then is listed", __List() is not empty and the number of lines of __List() < 2000
   put __Says() into tPath
   wait 60 milliseconds with messages
   __AssertSame "and it does not go on", __Says(), tPath
   __Do "Search"
   send "escapeKey" to field "Search Term" of stack kWindow
   __AssertSame "Escape stops it too", the label of button "Search" of stack kWindow, "Find"
   TestAssert "and does not close the window then", the mode of stack kWindow is not 0
   __Do "Search"
   __Close
   wait 60 milliseconds with messages
   TestAssert "closing it does", the mode of stack kWindow is 0
end TestStoppingIt

on TestHowFarAReplacingIs
   dispatch "fiReplacing" to stack kWindow with 300, 1200
   TestAssert "a line along the header", the visible of graphic "tk_progress" of stack kWindow and the width of graphic "tk_progress" of stack kWindow is round(the width of stack kWindow / 4)
   TestAssert "and how many", __Says() contains "300 of 1200"
   __Find "invoice", "Name"
   __Type "Replace", "receipt"
   __Do "Replace All"
   TestAssert "gone when it is done", not the visible of graphic "tk_progress" of stack kWindow and __Says() begins with "Replaced in 2 places"
end TestHowFarAReplacingIs

on TestLightAndDark
   local tDark, tHead, tList, tPlaces, tMark
   __Find "invoice", "Name,Script,Field Text"
   __Lines "Results", 3
   __Type "Replace", "receipt"
   __Lines "Places", "1,2"
   __Settle
   put __List() into tList
   put the text of field "Places" of stack kWindow into tPlaces
   repeat for each item tDark in "true,false"
      if tDark then put "dark:" into tHead
      else put "light:" into tHead
      dispatch "lkSetDark" to stack kWindow with tDark
      dispatch "tkRebuild" to stack kWindow
      __AssertSame tHead && "what is listed", __List(), tList
      __AssertSame tHead && "what is chosen", the hilitedLines of field "Results" of stack kWindow && the hilitedLines of field "Places" of stack kWindow, "3 1,2"
      __AssertSame tHead && "its places", the text of field "Places" of stack kWindow, tPlaces
      put the styledText of field "Places" of stack kWindow into tMark[tDark]
      TestAssert tHead && "with their marks", tMark[tDark][1]["runs"][3]["style"]["backgroundColor"] is not empty and tMark[tDark][1]["runs"][4]["style"]["backgroundColor"] is not empty
      __AssertSame tHead && "what the button does", the label of button "Replace in Chosen" of stack kWindow, "Replace 2 Places"
      TestAssert tHead && "what is typed", the text of field "Search Term" of stack kWindow is "invoice" and the text of field "Replace" of stack kWindow is "receipt"
   end repeat
   TestAssert "the marks are of the other look", tMark["true"][1]["runs"][3]["style"]["backgroundColor"] is not tMark["false"][1]["runs"][3]["style"]["backgroundColor"]
   __Do "Replace in Chosen"
   __AssertSame "and it still works", the text of field "Notes" of card 1 of stack kShop, "An receipt" & return & "and one more receipt"
end TestLightAndDark

-- Controls that touch each other, or go out of the window, and words that
-- have no room
private function __Meet
   local tName, tObj, tNames, tRect, tRects, tOne, tTwo, tMeet, tRoom, i, j
   put 0 into i
   repeat with j = 1 to the number of controls of stack kWindow
      put the long id of control j of stack kWindow into tObj
      put the short name of tObj into tName
      if word 1 of tObj is not among the items of "button,field" then next repeat
      if not the effective visible of tObj or tName is among the items of "tk_title,tk_line,Feedback" or tName begins with "tk_" or tName contains "_" then next repeat
      put the rect of tObj into tRect
      if item 1 of tRect < 0 or item 2 of tRect < 0 or item 3 of tRect > the width of stack kWindow or item 4 of tRect > the height of stack kWindow then
         put tName && "is out of the window" & return after tMeet
      end if
      if word 1 of tObj is "button" and the showName of tObj and the formattedWidth of tObj > the width of tObj + 1 and the style of tObj is not "checkbox" then
         put tName && "is too narrow:" && the width of tObj && "for" && the formattedWidth of tObj & return after tMeet
      end if
      add 1 to i
      put tName into tNames[i]
      put tRect into tRects[i]
   end repeat
   repeat with i = 1 to the number of elements of tRects - 1
      repeat with j = i + 1 to the number of elements of tRects
         put tRects[i] into tOne
         put tRects[j] into tTwo
         if min(item 3 of tOne, item 3 of tTwo) > max(item 1 of tOne, item 1 of tTwo) and min(item 4 of tOne, item 4 of tTwo) - max(item 2 of tOne, item 2 of tTwo) > 4 then
            put tNames[i] && "and" && tNames[j] & return after tMeet
         end if
      end repeat
   end repeat
   return tMeet
end __Meet

-- Where the columns of what was found begin, and the widths of those of the
-- name, the card and the stack
private function __Columns
   local tStops
   put the tabStops of field "Results" of stack kWindow into tStops
   return item 2 of tStops - item 1 of tStops, item 3 of tStops - item 2 of tStops, item 4 of tStops - item 3 of tStops
end __Columns

private function __CutOff
   local tLine, tCut
   put 0 into tCut
   repeat for each line tLine in __List()
      if numToCodepoint(8230) is in tLine then add 1 to tCut
   end repeat
   return tCut
end __CutOff

-- As when its edge is dragged; what is listed is written again when the
-- edge has come to rest
private command __SetWidth pWidth
   set the width of stack kWindow to pWidth
   __Settle
end __SetWidth

private function __Sum pNumbers
   return item 1 of pNumbers + item 2 of pNumbers + item 3 of pNumbers
end __Sum

-- The columns are as wide as the words in them need, as far as there is
-- room for that, and grow with the window
on TestTheColumnsOfTheList
   global gFindWindowTest
   local tBefore, tShared, tLong, tObj, tNarrow, tWide, tStops
   -- (it has the width that it had when it was last open)
   __SetWidth 720
   put __Columns() into tShared
   TestAssert "with nothing listed the three share the room", item 1 of tShared > item 3 of tShared and item 3 of tShared > item 2 of tShared and item 2 of tShared > 100

   -- the name is long, and the card's and the stack's are short
   put "An invoice for a customer with a long name" into tLong
   set the name of button "invoice b" of card 1 of stack kShop to tLong
   __Find "invoice", "Name"
   put the long id of field "Results" of stack kWindow into tObj
   put __Columns() into tBefore
   TestDiagnostic "shared:" && tShared & ", with names:" && tBefore
   TestAssert "the long name has the room that it needs", item 1 of tBefore >= item 1 of measureText(tLong, tObj, "size") + 12 and item 1 of tBefore > item 1 of tShared
   TestAssert "which the others did not need", item 2 of tBefore < item 2 of tShared and item 3 of tBefore < item 3 of tShared
   TestAssert "all of the room is used, as before", __Sum(tBefore) is __Sum(tShared)
   TestAssert "nothing is cut off", __CutOff() is 0
   __AssertSame "the title of the third column is where the column is", the left of field "Results_head3" of stack kWindow - the left of field "Results" of stack kWindow - 10, item 2 of the tabStops of field "Results" of stack kWindow

   -- wider: each of them grows; and back
   __SetWidth 1100
   put __Columns() into tWide
   TestAssert "in a wider window each column is wider", item 1 of tWide > item 1 of tBefore and item 2 of tWide > item 2 of tBefore and item 3 of tWide > item 3 of tBefore
   TestAssert "by as much as the window", __Sum(tWide) is __Sum(tBefore) + 1100 - 720
   __SetWidth 720
   __AssertSame "as wide again as it was, so are they", __Columns(), tBefore

   -- a name that is longer than there is room: it is cut, and the others
   -- keep what they need
   set the name of button tLong of card 1 of stack kShop to tLong & ", and one more with another long name, and then some more words"
   __Find "invoice", "Name"
   put __Columns() into tNarrow
   TestAssert "a name that is too long is cut off", __CutOff() is 1
   TestAssert "the others have what they need", item 3 of tNarrow >= item 1 of measureText(kShop, tObj, "size") + 12 and item 2 of tNarrow >= item 1 of measureText("Two", tObj, "size") + 12
   TestAssert "the stack's name is whole", kShop is in line 1 of __List() and kShop is in the last line of __List()
   __SetWidth 1400
   TestAssert "in a window that is wide enough it is whole", __CutOff() is 0
   __SetWidth 720
   TestAssert "and cut again in a narrow one", __CutOff() is 1

   -- names that are others now do not move the columns, unless they need more
   __Type "Replace", "x"
   __Do "Replace All"
   __AssertSame "shorter names after a replacing leave the columns where they are", __Columns(), tNarrow
   __Do "Undo"
   __AssertSame "and so does taking it back", __Columns(), tNarrow
   -- the next search does
   __Find "Notes", "Name"
   TestAssert "the next search has columns of its own", item 1 of __Columns() < item 1 of tNarrow

   -- variables have neither a card nor a stack
   put "an invoice" into gFindWindowTest
   __Choose "Global variables"
   __Find "an invoice", "Name"
   delete global gFindWindowTest
   TestAssert "a variable is found", "gFindWindowTest" is in __List()
   put the tabStops of field "Results" of stack kWindow into tStops
   TestAssert "columns with nothing in them have some room too", item 2 of __Columns() >= 60 and item 3 of __Columns() >= 60
   TestAssert "the places are where they always are", item 4 of tStops is item 1 of tStops + __Sum(tShared)
end TestTheColumnsOfTheList

-- As the edge of a column is dragged: 2 is the name's and 3 the card's
on TestDraggingTheColumns
   local tStops, tFit, tWide, tAll
   __SetWidth 720
   set the name of button "invoice b" of card 1 of stack kShop to "An invoice for a customer with a long name"
   __Find "invoice", "Name"
   put __Columns() into tFit
   put __Sum(tFit) into tAll
   TestAssert "nothing is cut off", __CutOff() is 0

   __Do "Results", "column", "2,178"
   __AssertSame "the name's column is as wide as it was dragged, and the card's has the rest", __Columns(), 100 & comma & item 2 of tFit + item 1 of tFit - 100 & comma & item 3 of tFit
   TestAssert "the words are cut to it at once", __CutOff() is 1
   __Do "Results", "column", "2,-300"
   TestAssert "it is never narrower than its head", item 1 of __Columns() is 60 and __Sum(__Columns()) is tAll
   __Do "Results", "column", "2,5000"
   __AssertSame "nor are the others", __Columns(), tAll - 120 & ",60,60"
   __Do "Results", "column", "3,-300"
   __AssertSame "the card's edge takes the name's along", __Columns(), "60,60," & tAll - 120
   __Do "Results", "column", "3,278"
   __AssertSame "and is where it was dragged", __Columns(), "60,140," & tAll - 200

   __SetWidth 1100
   put __Columns() into tWide
   TestAssert "in a wider window they are wider, as they are to each other", __Sum(tWide) is tAll + 380 and abs(item 1 of tWide - (tAll + 380) * 60 / tAll) <= 1 and abs(item 2 of tWide - (tAll + 380) * 140 / tAll) <= 1
   __SetWidth 720
   __AssertSame "and back", __Columns(), "60,140," & tAll - 200
   __Find "Two", "Name"
   __AssertSame "the next search leaves them", __Columns(), "60,140," & tAll - 200
   __Close
   __Open
   __AssertSame "opened again they are as they were", __Columns(), "60,140," & tAll - 200

   __Find "invoice", "Name"
   __Do "Results", "column", "3,"
   __AssertSame "a double click makes them as wide as their words", __Columns(), tFit
   TestAssert "which are whole again", __CutOff() is 0
   __Close
   __Open
   __Find "invoice", "Name"
   __AssertSame "and that is remembered too", __Columns(), tFit
end TestDraggingTheColumns

private function __Heights
   return the height of graphic "Results_bg" of stack kWindow, the height of graphic "Places_bg" of stack kWindow
end __Heights

on TestSharingTheRoom
   local tFirst, tAll, tTop
   __SetWidth 720
   set the height of stack kWindow to 660
   __Find "invoice", "Name,Script"
   put __Heights() into tFirst
   put item 1 of tFirst + item 2 of tFirst into tAll
   put the top of graphic "Results_bg" of stack kWindow into tTop

   __Do "Share", "drag", tTop + 200
   TestAssert "the upper list ends where it was dragged", abs(item 1 of __Heights() - 200) <= 2
   __AssertSame "the lower one has the rest", item 1 of __Heights() + item 2 of __Heights(), tAll
   TestAssert "what is between them went with it", item 2 of the loc of button "Share" of stack kWindow - tTop - item 1 of __Heights() is 1
   __Do "Share", "drag", 0
   TestAssert "the upper list keeps two lines", the height of field "Results" of stack kWindow >= 44 and item 1 of __Heights() < item 1 of tFirst
   __Do "Share", "drag", 5000
   TestAssert "and so does the lower one", the height of field "Places" of stack kWindow >= 44 and item 2 of __Heights() < item 2 of tFirst
   __Do "Share", "drag", tTop + tAll div 4
   put __Heights() into tFirst
   set the height of stack kWindow to 860
   wait 50 milliseconds with messages
   TestAssert "in a higher window they share as they did", abs(item 1 of __Heights() - item 1 of tFirst - 50) <= 2
   set the height of stack kWindow to 660
   wait 50 milliseconds with messages
   __Close
   __Open
   __AssertSame "opened again it is as it was", __Heights(), tFirst
   __Do "Share", "reset"
   TestAssert "a double click puts it back", abs(item 1 of __Heights() - tAll * 0.52) <= 1
end TestSharingTheRoom

on TestEverythingHasRoom
   local tSize, tScope, tBad, tMeet
   __Find "invoice", "Name,Script,Field Text"
   __Lines "Results", "1,2,3"
   repeat for each item tSize in "720 660,640 540,1400 900"
      lock messages
      set the width of stack kWindow to word 1 of tSize
      set the height of stack kWindow to word 2 of tSize
      unlock messages
      repeat for each item tScope in "This stack file and its stack files,One of the open stack files,All stack files in a folder,Global variables"
         __Choose tScope
         put __Meet() into tMeet
         if tMeet is not empty then put tSize && tScope & ":" && tMeet & return after tBad
      end repeat
      -- fields of several lines, and what has to be known
      __Type "Search Term", "a" & return & "b" & return & "c" & return & "d" & return & "e"
      __Type "Replace", "a" & return & "b"
      dispatch "tkShow" to stack kWindow with "Notice", true
      dispatch "tkShow" to stack kWindow with "Save Them", true
      dispatch "tkSetText" to stack kWindow with "Notice", "Changed, but not open: a stack, another stack, a third stack with a longer name, and one more that has no room in this line any more"
      dispatch "tkLayout" to stack kWindow
      put __Meet() into tMeet
      if tMeet is not empty then put tSize && "with several lines:" && tMeet & return after tBad
      TestAssert "the lists have some lines at" && tSize, the height of field "Results" of stack kWindow >= 44 and the height of field "Places" of stack kWindow >= 44
      -- however they share their room
      repeat for each item tScope in "0,5000"
         __Do "Share", "drag", tScope
         put __Meet() into tMeet
         if tMeet is not empty then put tSize && "shared:" && tMeet & return after tBad
         TestAssert "and also when it is shared at" && tScope, the height of field "Results" of stack kWindow >= 44 and the height of field "Places" of stack kWindow >= 44
      end repeat
      __Do "Share", "reset"
      dispatch "tkShow" to stack kWindow with "Notice", false
      dispatch "tkShow" to stack kWindow with "Save Them", false
      __Type "Search Term", "invoice"
      __Type "Replace", "receipt"
   end repeat
   TestDiagnostic tBad
   TestAssert "nothing is in the way of anything", tBad is empty
end TestEverythingHasRoom
