script "FindAndReplaceReplacing"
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

-- OXT-Beyond: what Find and Replace replaces, and how it takes it back.
-- The work is done by the stack revSearchStacks, which needs no window.

constant kShop = "find test shop"
constant kSub = "find test settings"
constant kOther = "find test other"

local sStack, sFolder, sReport

on TestSetup
   local tFile
   if there is no stack "revSearchStacks" then
      put revEnvironmentToolsPath() & "/palettes/find and replace/revsearchstacks.livecodescript" into tFile
      get the short name of stack tFile
   end if
   dispatch "fiForget" to stack "revSearchStacks"
   create invisible stack kShop
   put the long id of stack kShop into sStack
   set the defaultStack to kShop
   set the name of card 1 to "One"
end TestSetup

on TestTeardown
   local tName
   dispatch "fiForget" to stack "revSearchStacks"
   repeat for each item tName in kOther & comma & kShop & comma & "find test store"
      if there is a stack tName then
         revIDESetUnedited tName
         delete stack tName
      end if
   end repeat
   if sFolder is not empty and there is a folder sFolder then
      revDeleteFolder sFolder
   end if
   put empty into sFolder
end TestTeardown

-- Searches for pFor in the whole stack, or as pMore says (fiBegin)
private command __Search pFor, pIn, pMore
   local tWhat
   put pMore into tWhat
   put pFor into tWhat["for"]
   put pIn into tWhat["in"]
   if tWhat["scope"] is empty then put "stack" into tWhat["scope"]
   if tWhat["stack"] is empty then put sStack into tWhat["stack"]
   dispatch function "fiBegin" to stack "revSearchStacks" with tWhat
   repeat 1000 times
      dispatch function "fiWork" to stack "revSearchStacks" with 1000
      if the result is true then exit repeat
   end repeat
end __Search

-- Replaces in everything that was found, or in the numbers pNumbers
private command __Replace pWith, pNumbers, pCapitals, pPlaces
   local tTable, tLine
   if pNumbers is empty then
      dispatch function "fiTable" to stack "revSearchStacks"
      put the result into tTable
      set the itemDelimiter to tab
      repeat for each line tLine in tTable
         put item 1 of tLine & return after pNumbers
      end repeat
   end if
   dispatch function "fiReplace" to stack "revSearchStacks" with pNumbers, pWith, pCapitals, pPlaces
   put the result into sReport
end __Replace

private command __Undo
   dispatch function "fiUndo" to stack "revSearchStacks"
   put the result into sReport
end __Undo

private function __CanUndo
   dispatch function "fiCanUndo" to stack "revSearchStacks"
   return the result
end __CanUndo

-- What is listed: name, places, replaced, and what can still be replaced,
-- one a line
private function __Listed
   local tTable, tLine, tListed
   dispatch function "fiTable" to stack "revSearchStacks"
   put the result into tTable
   set the itemDelimiter to tab
   repeat for each line tLine in tTable
      put item 3 of tLine & ":" && item 6 of tLine & "," && item 7 of tLine & "," && item 9 of tLine & return after tListed
   end repeat
   delete the last char of tListed
   return tListed
end __Listed

private function __One pNumber, pKey
   local tFound
   dispatch function "fiFound" to stack "revSearchStacks" with pNumber
   put the result into tFound
   return tFound[pKey]
end __One

private function __AllPlaces pNumber
   dispatch function "fiPlaces" to stack "revSearchStacks" with pNumber
   return the result
end __AllPlaces

-- Some of the places of what was found as pNumber, by their numbers
private function __SomePlaces pNumber, pWhich
   local tPlaces, tSome, tItem
   put __AllPlaces(pNumber) into tPlaces
   repeat for each item tItem in pWhich
      put tPlaces[tItem] into tSome[tItem]
   end repeat
   return tSome
end __SomePlaces

-- The places as they are: what was found, or with "=" what was put in, and
-- with "-" what is not replaced
private function __Places pNumber
   local tPlaces, tText, tPlace, i
   put __AllPlaces(pNumber) into tPlaces
   repeat with i = 1 to the number of elements of tPlaces
      put tPlaces[i] into tPlace
      if tPlace["new"] is true then put "=" after tText
      if tPlace["kept"] is true then put "-" after tText
      put tPlace["found"] & comma after tText
   end repeat
   delete the last char of tText
   return tText
end __Places

private command __AssertSame pWhat, pIs, pShould
   set the caseSensitive to true
   TestDiagnostic "got:" && pIs
   TestAssert pWhat, ("x" & pIs) is ("x" & pShould)
end __AssertSame

private function __With
   local tArray, i
   repeat with i = 1 to paramCount() step 2
      put param(i + 1) into tArray[param(i)]
   end repeat
   return tArray
end __With

private function __Folder
   put specialFolderPath("temporary") & "/find-test-" & the milliseconds into sFolder
   create folder sFolder
   return sFolder
end __Folder

on TestEveryKindThereAndBack
   local tObject, tScript, tArray, tStyled
   set the defaultStack to kShop
   create field "invoice f"
   put the long id of field "invoice f" into tObject
   put "on openField" & return & "   -- the invoice" & return & "end openField" into tScript
   set the script of tObject to tScript
   put "An invoice" & return & "and another invoice" into field "invoice f"
   set the textStyle of word 2 of line 1 of field "invoice f" to "bold"
   set the linkText of word 3 of line 2 of field "invoice f" to "invoice.html"
   set the textStyle of word 3 of line 2 of field "invoice f" to "link"
   put the styledText of tObject into tStyled
   set the toolTip of tObject to "An invoice"
   set the cNote of tObject to "invoice & more"
   set the cInvoiceDate of tObject to "1 May"
   put "invoice" into tArray["deep"]["down"]
   put "x" into tArray["invoice"]
   set the cList of tObject to tArray
   set the customProperties["invoices"] of tObject to __With("total", "invoice 12")
   __Search "invoice", "name,script,field,button,custom,other"
   __AssertSame "all its places", __Listed(), "invoice f: 12, 0, 11"
   __Replace "receipt"
   TestAssert "the name", the short name of tObject is "receipt f"
   TestAssert "the script", the script of tObject is "on openField" & return & "   -- the receipt" & return & "end openField" & return
   TestAssert "the text", the text of tObject is "An receipt" & return & "and another receipt"
   TestAssert "its styles", the textStyle of word 2 of line 1 of tObject is "bold" and the textStyle of word 1 of line 1 of tObject is not "bold" \
         and the textStyle of word 3 of line 2 of tObject is "link"
   TestAssert "a link in it", the linkText of word 3 of line 2 of tObject is "receipt.html"
   TestAssert "the tool tip", the toolTip of tObject is "An receipt"
   TestAssert "a custom property", the cNote of tObject is "receipt & more"
   TestAssert "the name of one", the creceiptDate of tObject is "1 May" and "cInvoiceDate" is not among the lines of the customKeys of tObject
   put the cList of tObject into tArray
   TestAssert "a value in an array", tArray["deep"]["down"] is "receipt"
   TestAssert "but no key of it", tArray["invoice"] is "x"
   TestAssert "a set, and what is in it", the customProperties["receipts"] of tObject is __With("total", "receipt 12") and "invoices" is not among the lines of the customPropertySets of tObject
   TestAssert "what was done is told", sReport["places"] is 11 and sReport["objects"] is 1 and sReport["failed"] is 0 and sReport["broken"] is 0
   __AssertSame "in which stack", sReport["stacks"], sStack
   __AssertSame "and it is listed", __Listed(), "receipt f: 12, 11, 0"
   TestAssert "the stack is marked as changed", revIDEStackIsEdited(kShop)
   TestAssert "it can be taken back", __CanUndo()
   __Undo
   TestAssert "the name is back", the short name of tObject is "invoice f"
   TestAssert "the script is back", the script of tObject is tScript & return
   TestAssert "the text and its styles are back", the styledText of tObject is tStyled
   TestAssert "the tool tip is back", the toolTip of tObject is "An invoice"
   TestAssert "the custom properties are back", the cNote of tObject is "invoice & more" and the cInvoiceDate of tObject is "1 May" \
         and "cReceiptDate" is not among the lines of the customKeys of tObject
   put the cList of tObject into tArray
   TestAssert "the array is back", tArray["deep"]["down"] is "invoice"
   TestAssert "the set is back", the customProperties["invoices"] of tObject is __With("total", "invoice 12") and "receipts" is not among the lines of the customPropertySets of tObject
   __AssertSame "and so is the list", __Listed(), "invoice f: 12, 0, 11"
   TestAssert "what was taken back is told", sReport["places"] is 11 and sReport["objects"] is 1 and sReport["skipped"] is 0 and sReport["listed"] is true
   TestAssert "there is nothing else to take back", not __CanUndo()
end TestEveryKindThereAndBack

on TestButtonsAndOtherKinds
   local tKind
   set the defaultStack to kShop
   create button "b"
   set the style of button "b" to "menu"
   set the text of button "b" to "New Invoice" & return & "Print Invoice" & return & "-"
   set the label of button "b" to "Invoices"
   create graphic "invoice g"
   create scrollbar "invoice s"
   create image "invoice i"
   set the filename of image "invoice i" to "pictures/invoice.png"
   create card "invoice c"
   __Search "invoice", "name,button,other"
   __Replace "receipt"
   TestAssert "a menu's items", the text of button "b" of card "One" is "New receipt" & return & "Print receipt" & return & "-"
   TestAssert "a label", the label of button "b" of card "One" is "receipts"
   repeat for each item tKind in "graphic,scrollbar,image"
      TestAssert "the name of a" && tKind, (char 1 of tKind is "g" and there is a graphic "receipt g" of card "One") or \
            (char 1 of tKind is "s" and there is a scrollbar "receipt s" of card "One") or (char 1 of tKind is "i" and there is a image "receipt i" of card "One")
   end repeat
   TestAssert "a file's name", the filename of image "receipt i" of card "One" is "pictures/receipt.png"
   TestAssert "the name of a card", there is a card "receipt c"
   __Undo
   TestAssert "all back", the text of button "b" of card "One" is "New Invoice" & return & "Print Invoice" & return & "-" and \
         there is a graphic "invoice g" of card "One" and there is a card "invoice c" and the filename of image "invoice i" of card "One" is "pictures/invoice.png"
end TestButtonsAndOtherKinds

on TestWhatIsPutInHasTheWordItself
   set the defaultStack to kShop
   create field "f"
   put "an invoice, an invoice" into field "f"
   __Search "invoice", "field"
   __Replace "invoices"
   __AssertSame "replaced once", the text of field "f", "an invoices, an invoices"
   __AssertSame "it is done", __Listed(), "f: 2, 2, 0"
   __Replace "invoices"
   __AssertSame "and not again", the text of field "f", "an invoices, an invoices"
   TestAssert "nothing is told", sReport["places"] is 0 and sReport["objects"] is 0
   __AssertSame "the places are what is there now", __Places(1), "=invoices,=invoices"
   __Undo
   __AssertSame "one step takes it back", the text of field "f", "an invoice, an invoice"
   TestAssert "the only one", not __CanUndo()
end TestWhatIsPutInHasTheWordItself

on TestPlaceByPlace
   set the defaultStack to kShop
   create field "f"
   put "a1 a2 a3 a4 a5" into field "f"
   __Search "a", "field"
   __AssertSame "five places", __Listed(), "f: 5, 0, 5"
   -- the second and the fourth, with what is longer
   __Replace "bcd", 1, false, __SomePlaces(1, "2,4")
   __AssertSame "only these two", the text of field "f", "a1 bcd2 a3 bcd4 a5"
   __AssertSame "three are left", __Listed(), "f: 5, 2, 3"
   __AssertSame "each in its state", __Places(1), "a,=bcd,a,=bcd,a"
   TestAssert "two were told", sReport["places"] is 2 and sReport["objects"] is 1
   -- the first, with nothing
   __Replace empty, 1, false, __SomePlaces(1, "1")
   __AssertSame "one taken out", the text of field "f", "1 bcd2 a3 bcd4 a5"
   -- one of the others is taken off the list
   dispatch "fiLeaveOut" to stack "revSearchStacks" with 1, __SomePlaces(1, "3")
   __AssertSame "without the one that was there", __Listed(), "f: 4, 3, 1"
   __AssertSame "it is not among them", __Places(1), "=,=bcd,=bcd,a"
   __Replace "ab"
   __AssertSame "the rest", the text of field "f", "1 bcd2 a3 bcd4 ab5"
   __AssertSame "done", __Listed(), "f: 4, 4, 0"
   -- and back, one after the other
   __Undo
   __AssertSame "the last one back", the text of field "f", "1 bcd2 a3 bcd4 a5"
   __AssertSame "listed", __Listed(), "f: 4, 3, 1"
   __AssertSame "and the one left out still is", __Places(1), "=,=bcd,=bcd,a"
   __Undo
   __AssertSame "the one before", the text of field "f", "a1 bcd2 a3 bcd4 a5"
   __Undo
   __AssertSame "the first", the text of field "f", "a1 a2 a3 a4 a5"
   __AssertSame "all but the one left out", __Places(1), "a,a,a,a"
   __AssertSame "can be replaced", __Listed(), "f: 4, 0, 4"
   __Replace "b"
   __AssertSame "and are", the text of field "f", "b1 b2 a3 b4 b5"
end TestPlaceByPlace

on TestLeavingOut
   local tPlaces
   set the defaultStack to kShop
   create field "f"
   put "a a" into field "f"
   create field "g"
   put "a" into field "g"
   create button "a"
   set the script of button "a" to "on a" & return & "end a"
   __Search "a", "name,script,field"
   __AssertSame "three objects", __Listed(), "f: 2, 0, 2" & return & "g: 1, 0, 1" & return & "a: 3, 0, 3"
   dispatch "fiLeaveOut" to stack "revSearchStacks" with 2
   __AssertSame "one off the list", __Listed(), "f: 2, 0, 2" & return & "a: 3, 0, 3"
   dispatch "fiLeaveOut" to stack "revSearchStacks" with 1, __SomePlaces(1, "1,2")
   __AssertSame "one of which every place is off the list", __Listed(), "a: 3, 0, 3"
   dispatch "fiLeaveOut" to stack "revSearchStacks" with 3, __SomePlaces(3, "1,3")
   __AssertSame "its name, and one in its script", __Listed(), "a: 1, 0, 1"
   __Replace "b"
   TestAssert "only the rest is replaced", the script of button "a" is "on b" & return & "end a" & return and the text of field "f" is "a a" and the text of field "g" is "a"
end TestLeavingOut

on TestKeepCapitals
   local tText
   set the defaultStack to kShop
   create field "f"
   put "Invoice invoice INVOICE iNVOICE 1" into field "f"
   __Search "invoice", "field"
   __Replace "receipt", empty, true
   __AssertSame "as what was there", the text of field "f", "Receipt receipt RECEIPT receipt 1"
   __Undo
   __Replace "Receipt", empty, true
   __AssertSame "whatever is typed", the text of field "f", "Receipt receipt RECEIPT receipt 1"
   __Undo
   __Replace "ReCeipt", empty, false
   __AssertSame "or as it is typed", the text of field "f", "ReCeipt ReCeipt ReCeipt ReCeipt 1"
   __Undo
   __Replace "mcDonald", empty, true
   __AssertSame "only the first letter of it", the text of field "f", "McDonald mcDonald MCDONALD mcDonald 1"
   -- what it would be is told before
   put "I x 1" into field "f"
   __Search "i", "field"
   __AssertSame "one capital is a word with a capital", __WouldBe(1, "we", true), "We"
   __Search "1", "field"
   __AssertSame "a number has none", __WouldBe(1, "one", true), "one"
end TestKeepCapitals

-- What the place pPlace of the first that was found would be
private function __WouldBe pPlace, pWith, pCapitals
   local tPlaces
   put __AllPlaces(1) into tPlaces
   dispatch function "fiWouldBe" to stack "revSearchStacks" with tPlaces[pPlace], pWith, pCapitals
   return the result
end __WouldBe

on TestPatterns
   local tMore
   set the defaultStack to kShop
   put true into tMore["pattern"]
   create field "f"
   put "width=12 height=7" into field "f"
   __Search "(\w+)=(\d+)", "field", tMore
   __AssertSame "what it would be", __WouldBe(2, "\2:\1", false), "7:height"
   __Replace "\2:\1"
   __AssertSame "what its groups found", the text of field "f", "12:width 7:height"
   __Undo
   __Replace "<\0>\t\\1\n"
   __AssertSame "all of it, a tab, a backslash and a return", the text of field "f", "<width=12>" & tab & "\1" & return & " <height=7>" & tab & "\1" & return
   __Undo
   __AssertSame "and back", the text of field "f", "width=12 height=7"
   __Search "^", "field", tMore
   __AssertSame "a pattern that finds nothing", __Listed(), "f: 1, 0, 0"
   __AssertSame "has a place that is not replaced", __Places(1), "-"
   __Replace "x"
   __AssertSame "and is not", the text of field "f", "width=12 height=7"
   __Search "x*", "field", tMore
   __Replace "y"
   __AssertSame "nor is one that finds nothing here", the text of field "f", "width=12 height=7"
   -- (not a pattern: the signs are what they are)
   put "a\1b" into field "f"
   __Search "\1", "field"
   __Replace "\2"
   __AssertSame "words are no pattern", the text of field "f", "a\2b"
   -- with what is before it
   put "aaa" into field "f"
   __Search "(?<=a)a", "field", tMore
   __Replace "b"
   __AssertSame "what is before a place is what was there", the text of field "f", "abb"
   put "one" & return & "two" into field "f"
   __Search "^(.)", "field", tMore
   __Replace "-\1"
   __AssertSame "at the beginning of each line", the text of field "f", "-one" & return & "-two"
end TestPatterns

on TestJoinedStatementsAreNotReplaced
   local tScript
   set the defaultStack to kShop
   create button "b"
   put "on mouseUp" & return & "   put 1 + \" & return & "      2 into x" & return & "end mouseUp" & return into tScript
   set the script of button "b" to tScript
   __Search "1 \+ +2", "script", __With("pattern", true)
   __AssertSame "found", __Listed(), "b: 1, 0, 0"
   TestAssert "and said not to be replaced", __Places(1) begins with "-"
   __Replace "3"
   __AssertSame "it is as it was", the script of button "b", tScript
   dispatch "fiLeaveOut" to stack "revSearchStacks" with 1, __SomePlaces(1, "1")
   __AssertSame "it can be taken off the list", __Listed(), empty
end TestJoinedStatementsAreNotReplaced

on TestStylesOfAText
   local tField, tStyled
   set the defaultStack to kShop
   create field "f"
   put the long id of field "f" into tField
   put "one two three" & return & "four five" & return & "six" into field "f"
   set the textStyle of word 2 of line 1 of tField to "bold"
   set the textColor of word 1 of line 2 of tField to "255,0,0"
   set the textAlign of line 2 of tField to "right"
   set the metadata of line 2 of tField to "two"
   put the styledText of tField into tStyled
   __Search "two", "field"
   __Replace "2"
   TestAssert "a bold word alone stays bold", the textStyle of word 2 of line 1 of tField is "bold" and the textStyle of word 1 of line 1 of tField is not "bold" and the textStyle of word 3 of line 1 of tField is not "bold"
   __Undo
   -- a word after the bold one
   __Search " three", "field"
   __Replace " 3"
   TestAssert "what is after it does not become bold", the textStyle of word 2 of line 1 of tField is "bold" and the textStyle of word 3 of line 1 of tField is not "bold"
   __Undo
   TestAssert "nothing is left of it", the styledText of tField is tStyled
   -- half bold: it has the style it begins with
   __Search "ne tw", "field"
   __Replace "X"
   __AssertSame "over two styles", the text of line 1 of tField, "oXo three"
   TestAssert "the rest keeps its own", the textStyle of char 2 of tField is not "bold" and the textStyle of char 3 of tField is "bold"
   __Undo
   -- over the end of a line
   __Search "three" & return & "four", "field"
   __Replace "3-4"
   __AssertSame "over the end of a line", the text of tField, "one two 3-4 five" & return & "six"
   __Undo
   TestAssert "and back: the color, the alignment, the metadata", the styledText of tField is tStyled
   -- a return put in
   __Search "four", "field"
   __Replace "4a" & return & "4b"
   __AssertSame "a line more", the text of tField, "one two three" & return & "4a" & return & "4b five" & return & "six"
   TestAssert "like the one it was", the textAlign of line 2 of tField is "right" and the textAlign of line 3 of tField is "right" and the textAlign of line 4 of tField is not "right"
   TestAssert "in its color", the textColor of word 1 of line 3 of tField is "255,0,0"
   __Undo
   TestAssert "back again", the styledText of tField is tStyled
   -- the returns themselves
   __Search return, "field"
   __Replace ", "
   __AssertSame "all in one line", the text of tField, "one two three, four five, six"
   __Undo
   TestAssert "and in three again", the styledText of tField is tStyled
   -- all of it
   __Search the text of tField, "field"
   __Replace empty
   __AssertSame "nothing left", the text of tField, empty
   __Undo
   TestAssert "and all of it again", the styledText of tField is tStyled
end TestStylesOfAText

-- Many texts with styles here and there, replaced in all ways: the text
-- has to be what a replace in a variable gives, and every sign that was
-- not replaced has to keep its style
on TestStylesOfManyTexts
   local tField, tText, tFor, tWith, tShould, tStyled, tStyles, tNow, tRound, tWrong, tLost, tBack, tCount, i, k, tAt
   set the defaultStack to kShop
   create field "f"
   put the long id of field "f" into tField
   put 0 into tCount
   set the randomSeed to 4711
   repeat with tRound = 1 to 120
      put empty into tText
      repeat (random(40)) times
         put any item of "a,b,ab, ,ba,x" after tText
         if random(6) is 1 then put return after tText
      end repeat
      set the text of tField to tText
      repeat (random(6)) times
         if the number of chars of tText is 0 then exit repeat
         put random(the number of chars of tText) into i
         set the textStyle of char i to i + random(4) of tField to any item of "bold,italic,underline"
      end repeat
      put any item of "a,b,ab,ba,bab, " into tFor
      if random(5) is 1 then put return into tFor
      if random(8) is 1 then put "b" & return into tFor
      put any item of "a,yy,,ab,zzz" into tWith
      if random(5) is 1 then put "y" & return & "y" into tWith
      if random(9) is 1 then put return into tWith
      put the styledText of tField into tStyled
      -- the style of each sign that stays
      put empty into tStyles
      put 1 into tAt
      repeat while tAt <= the number of chars of tText
         if char tAt to tAt + the number of chars of tFor - 1 of tText is tFor then
            add the number of chars of tFor to tAt
            next repeat
         end if
         if char tAt of tText is not return then
            put char tAt of tText & the textStyle of char tAt of tField & "/" after tStyles
         end if
         add 1 to tAt
      end repeat
      put tText into tShould
      replace tFor with tWith in tShould
      if tFor is not in tText then next repeat
      add 1 to tCount
      __Search tFor, "field", __With("case", true)
      __Replace tWith
      if ("x" & the text of tField) is not ("x" & tShould) then
         put tRound && quote & tText & quote && quote & tFor & quote && quote & tWith & quote & ":" && the text of tField & return after tWrong
      end if
      -- (the same again, without what was put in)
      put __StylesWithout(tField) into tNow
      if tNow is not tStyles then put tRound && tStyles && "|" && tNow & return after tLost
      __Undo
      if the styledText of tField is not tStyled then put tRound & return after tBack
   end repeat
   TestDiagnostic tCount && "texts"
   TestAssert "enough of them had it", tCount > 60
   TestDiagnostic line 1 to 6 of tWrong
   TestAssert "each text is right", tWrong is empty
   TestDiagnostic line 1 to 6 of tLost
   TestAssert "what was not replaced has its style", tLost is empty
   TestDiagnostic tBack
   TestAssert "each is as it was after Undo", tBack is empty
end TestStylesOfManyTexts

private function __StylesWithout pField
   local tPlaces, tNew, tStyles, tText, i, k
   put __AllPlaces(1) into tPlaces
   repeat with i = 1 to the number of elements of tPlaces
      repeat with k = tPlaces[i]["first"] to tPlaces[i]["last"]
         put true into tNew[k]
      end repeat
   end repeat
   put the text of pField into tText
   repeat with i = 1 to the number of chars of tText
      if tNew[i] is not true and char i of tText is not return then
         put char i of tText & the textStyle of char i of pField & "/" after tStyles
      end if
   end repeat
   return tStyles
end __StylesWithout

on TestAFieldStaysAsItIsScrolled
   local i, tText
   set the defaultStack to kShop
   create field "f"
   repeat with i = 1 to 200
      put "line" && i && "a" & return after tText
   end repeat
   put tText into field "f"
   set the listBehavior of field "f" to true
   set the hilitedLines of field "f" to 50
   set the vScroll of field "f" to 300
   __Search " a", "field"
   __Replace " bb"
   TestAssert "all 200", the text of line 200 of field "f" is "line 200 bb" and sReport["places"] is 200
   TestAssert "the scroll and the chosen line are what they were", the vScroll of field "f" is 300 and the hilitedLines of field "f" is 50
   __Undo
   TestAssert "after Undo too", the vScroll of field "f" is 300 and the hilitedLines of field "f" is 50 and the text of line 200 of field "f" is "line 200 a"
end TestAFieldStaysAsItIsScrolled

on TestNamesOfStacks
   local tObject
   set the defaultStack to kShop
   create button "find test b" in card 1 of stack kShop
   create invisible stack "find test profile"
   create button "find test c" in card 1 of stack "find test profile"
   set the mainStack of stack "find test profile" to kShop
   set the script of sStack to "-- find test"
   __Search "find test", "name,script", __With("scope", "file")
   __AssertSame "the names of two stacks among others", __Listed(), kShop & ": 2, 0, 2" & return & "find test b: 1, 0, 1" & return & \
         "find test profile: 1, 0, 1" & return & "find test c: 1, 0, 1"
   __Replace "my"
   __AssertSame "all of it, by the new names", __Listed(), "my shop: 2, 2, 0" & return & "my b: 1, 1, 0" & return & "my profile: 1, 1, 0" & return & "my c: 1, 1, 0"
   TestAssert "the stacks are called so", there is a stack "my shop" and the mainStack of stack "my profile" is "my shop" and there is a button "my c" of card 1 of stack "my profile"
   __AssertSame "the changed stack by its new name", sReport["stacks"], the long id of stack "my shop"
   put __One(4, "object") into tObject
   TestAssert "what is in it is found by it", there is a tObject and the short name of tObject is "my c" and __One(4, "stack") is "my profile"
   TestAssert "it is marked as changed", revIDEStackIsEdited("my shop")
   __Undo
   __AssertSame "and back", __Listed(), kShop & ": 2, 0, 2" & return & "find test b: 1, 0, 1" & return & "find test profile: 1, 0, 1" & return & "find test c: 1, 0, 1"
   TestAssert "the stacks too", there is a stack kShop and the mainStack of stack "find test profile" is kShop and the script of stack kShop begins with "-- find test"
   if there is a stack "my shop" then delete stack "my shop"
end TestNamesOfStacks

on TestNamesThatCannotBe
   set the defaultStack to kShop
   create invisible stack kOther
   set the defaultStack to kShop
   __Search "shop", "name"
   __Replace "other"
   __AssertSame "the name of another stack", the short name of sStack, kShop
   TestDiagnostic __One(1, "problem")
   TestAssert "is told", "already" is in __One(1, "problem") and sReport["failed"] is 1 and sReport["places"] is 0
   __AssertSame "it can be tried again", __Listed(), kShop & ": 1, 0, 1"
   TestAssert "nothing is to be taken back", not __CanUndo()
   create button "b"
   __Search "b", "name", __With("whole", true)
   __Replace empty
   TestAssert "no name at all", the short name of button "b" is "b" and "empty" is in __One(1, "problem")
   set the cOne of button "b" to 1
   set the cTwo of button "b" to 2
   __Search "one", "custom"
   __Replace "Two"
   TestAssert "two custom properties of one name", the cOne of button "b" is 1 and the cTwo of button "b" is 2 and "already" is in __One(1, "problem")
   __Replace "One"
   TestAssert "the same word is no change", sReport["places"] is 0 and sReport["failed"] is 0
   __Replace "ONE"
   TestAssert "another case is one", the customKeys of button "b" contains "ONE" and the cOne of button "b" is 1 and sReport["places"] is 1
   set the customProperties["aSet"] of button "b" to __With("x", 1)
   set the customProperties["bSet"] of button "b" to __With("x", 2)
   __Search "aSet", "custom"
   __Replace "bSet"
   TestAssert "two sets of one name", "already" is in __One(1, "problem") and the customProperties["aSet"] of button "b" is __With("x", 1)
end TestNamesThatCannotBe

on TestPropertiesThatCannotBe
   local tId
   set the defaultStack to kShop
   create button "b"
   put the short id of button "b" into tId
   __Search tId, "other"
   TestAssert "an id is found", __One(1, "places") >= 1
   TestAssert "and not replaced", __One(1, "open") is 0
   __Replace "99999"
   TestAssert "it is the same", the short id of button "b" is tId
   set the style of button "b" to "standard"
   __Search "standard", "other"
   __Replace "nonsense"
   TestDiagnostic __One(1, "problem")
   TestAssert "one the engine does not take", the style of button "b" is "standard" and __One(1, "problem") is not empty and sReport["failed"] is 1
   __Replace "roundrect"
   TestAssert "one that it takes", the style of button "b" is "roundrect" and __One(1, "problem") is empty
   __Undo
   TestAssert "and back", the style of button "b" is "standard"
end TestPropertiesThatCannotBe

on TestAScriptWithAnError
   set the defaultStack to kShop
   create button "b"
   set the script of button "b" to "on mouseUp" & return & "   if true then" & return & "      beep" & return & "   end if" & return & "end mouseUp"
   __Search "end if", "script"
   __Replace "endif"
   TestAssert "it is replaced", "endif" is in the script of button "b"
   TestDiagnostic __One(1, "broken")
   TestAssert "the line with the error is told", __One(1, "broken") is an integer and sReport["broken"] is 1
   __Undo
   TestAssert "and it is right again", "end if" is in the script of button "b" and __One(1, "broken") is empty
end TestAScriptWithAnError

on TestUndoLeavesWhatWasChangedSince
   local tPlaces
   set the defaultStack to kShop
   create field "f"
   put "a one" into field "f"
   create field "g"
   put "a two a" into field "g"
   create button "b"
   set the toolTip of button "b" to "a"
   __Search "a", "field,other", __With("whole", true)
   __Replace "xyz"
   put "xyz three" into field "f"
   set the toolTip of button "b" to "other"
   -- (only its style)
   set the textStyle of word 2 of field "g" to "italic"
   __Undo
   __AssertSame "what was written since", the text of field "f", "xyz three"
   TestAssert "and set since", the toolTip of button "b" is "other"
   __AssertSame "the rest is taken back", the text of field "g", "a two a"
   TestAssert "with the style it was given since", the textStyle of word 2 of field "g" is "italic"
   TestAssert "that is told", sReport["skipped"] is 2 and sReport["places"] is 2 and sReport["objects"] is 1
end TestUndoLeavesWhatWasChangedSince

on TestPlacesFollowWhatIsChangedSince
   set the defaultStack to kShop
   create button "b"
   set the script of button "b" to "on a" & return & "   put a into b" & return & "   put a into c" & return & "end a"
   __Search "a", "script", __With("whole", true)
   __Replace "a1 & a", 1, false, __SomePlaces(1, "2")
   __AssertSame "one of four", __Places(1), "a,=a1 & a,a,a"
   -- a line put in before it, as in the Script Editor
   set the script of button "b" to "-- a note" & return & the script of button "b"
   __AssertSame "what was put in is still known", __Places(1), "a,a,=a1 & a,a,a"
   __Replace "z"
   __AssertSame "and not replaced again", the script of button "b", "-- z note" & return & "on z" & return & "   put a1 & a into b" & return & "   put z into c" & return & "end z" & return
   __Undo
   TestAssert "taken back to what it was", "-- a note" is in the script of button "b" and "a1 & a into b" is in the script of button "b"
   __Undo
   TestAssert "the one before was changed since", sReport["skipped"] is 1 and "a1 & a into b" is in the script of button "b"
end TestPlacesFollowWhatIsChangedSince

on TestUndoOverSearches
   local i
   set the defaultStack to kShop
   create field "f"
   put "a" into field "f"
   __Search "a", "field"
   __Replace "b"
   __Search "b", "field"
   __Replace "c"
   __Search "c", "field"
   __AssertSame "three searches", __Listed(), "f: 1, 0, 1"
   __Undo
   __AssertSame "the last one back", the text of field "f", "b"
   TestAssert "which was of another search", sReport["listed"] is false
   __AssertSame "the list is not touched", __Listed(), "f: 1, 0, 1"
   __Undo
   __AssertSame "and the one before", the text of field "f", "a"
   -- twenty, and no more
   __Search "a", "field"
   put "n0" into field "f"
   repeat with i = 1 to 25
      __Search "n", "field"
      __Replace "m"
      __Search "m", "field"
      __Replace "n"
   end repeat
   put 0 into i
   repeat while __CanUndo()
      __Undo
      add 1 to i
      if i > 60 then exit repeat
   end repeat
   TestAssert "twenty can be taken back", i is 20
   dispatch "fiForget" to stack "revSearchStacks"
   TestAssert "none once the window is closed", not __CanUndo()
end TestUndoOverSearches

on TestUndoGivesBackInTheRightOrder
   local tObject
   -- a custom property in a set, all three of which are renamed
   set the defaultStack to kShop
   create button "b"
   put the long id of button "b" into tObject
   set the customProperties["old set"] of tObject to __With("old key", "old value")
   __Search "old", "custom"
   __AssertSame "three", __Listed(), "b: 3, 0, 3"
   __Replace "new"
   TestAssert "all three", the customProperties["new set"] of tObject is __With("new key", "new value")
   __AssertSame "their places are known by the new names", __Places(1), "=new,=new,=new"
   __Undo
   TestAssert "and back", the customProperties["old set"] of tObject is __With("old key", "old value") and "new set" is not among the lines of the customPropertySets of tObject
   __AssertSame "the places too", __Places(1), "old,old,old"
   __Replace "new", 1, false, __SomePlaces(1, "2")
   TestAssert "only the key", the customProperties["old set"] of tObject is __With("new key", "old value")
   __AssertSame "the others are open", __Places(1), "old,=new,old"
   __Replace "new"
   TestAssert "then the rest", the customProperties["new set"] of tObject is __With("new key", "new value")
   __Undo
   __Undo
   TestAssert "two steps back", the customProperties["old set"] of tObject is __With("old key", "old value")
end TestUndoGivesBackInTheRightOrder

on TestSetPropHandlersAreNotAsked
   set the defaultStack to kShop
   create button "b"
   set the cNote of button "b" to "a"
   set the script of button "b" to "setProp cNote pWhat" & return & "   set the cNote of me to " & quote & "handler" & quote & return & "end cNote"
   __Search "a", "custom", __With("case", true)
   __Replace "b"
   __AssertSame "the value is what was asked for", the cNote of button "b", "b"
   TestAssert "messages are as they were", the lockMessages is false
end TestSetPropHandlersAreNotAsked

on TestGlobals
   global gFindTestText, gFindTestArray
   local tValue
   put "a " & quote & "quoted" & quote & " invoice" & return & "-- and an invoice" into tValue
   put tValue into gFindTestText
   put "invoice" into gFindTestArray["a"]["b"]
   __Search "invoice", empty, __With("scope", "globals")
   __Replace "receipt"
   TestAssert "a text with quotation marks and returns", gFindTestText is "a " & quote & "quoted" & quote & " receipt" & return & "-- and an receipt"
   TestAssert "a value in an array", gFindTestArray["a"]["b"] is "receipt"
   __Undo
   TestAssert "and back", gFindTestText is tValue and gFindTestArray["a"]["b"] is "invoice"
   TestAssert "no stack was changed", sReport["stacks"] is empty
   delete global gFindTestText
   delete global gFindTestArray
end TestGlobals

on TestTextsThatLookLikeNumbers
   set the defaultStack to kShop
   create field "f"
   put "01.50" into field "f"
   __Search "0", "field"
   __Replace empty, 1, false, __SomePlaces(1, "1")
   __AssertSame "texts that are the same number are not the same", the text of field "f", "1.50"
   __Undo
   __AssertSame "and back", the text of field "f", "01.50"
   create button "b"
   set the label of button "b" to "1.0"
   __Search ".0", "other"
   __Replace empty
   __AssertSame "nor in a label", the label of button "b", "1"
   __Undo
   __AssertSame "back again", the label of button "b", "1.0"
end TestTextsThatLookLikeNumbers

on TestStacksThatAreNotOpen
   local tPath, tFile, tUnsaved
   set the defaultStack to kShop
   put __Folder() into tPath
   put tPath & "/other.livecode" into tFile
   create invisible stack kOther
   create button "invoice" in card 1 of stack kOther
   save stack kOther as tFile
   delete stack kOther
   __Search "invoice", "name", __With("scope", "folder", "folder", tPath)
   dispatch function "fiUnsaved" to stack "revSearchStacks"
   TestAssert "nothing is to be saved", the result is empty
   __Replace "receipt"
   dispatch function "fiUnsaved" to stack "revSearchStacks"
   put the result into tUnsaved
   __AssertSame "a changed stack that is not open", tUnsaved, "stack " & quote & tFile & quote
   -- the next search does not lose it
   __Search "nothing of it", "name"
   TestAssert "it stays in memory with its change", there is a stack kOther and there is a button "receipt" of card 1 of stack kOther
   dispatch function "fiUnsaved" to stack "revSearchStacks"
   TestAssert "and is still to be saved", the result is tUnsaved
   dispatch function "fiSave" to stack "revSearchStacks"
   TestAssert "one is saved", the result is 1
   dispatch function "fiUnsaved" to stack "revSearchStacks"
   TestAssert "and none is left", the result is empty
   -- what can still be taken back stays in memory
   __Search "nothing of it", "name"
   TestAssert "it is there for Undo", there is a stack kOther
   __Undo
   TestAssert "which takes it back", there is a button "invoice" of card 1 of stack kOther
   dispatch function "fiUnsaved" to stack "revSearchStacks"
   TestAssert "and then it is to be saved again", the result is tUnsaved
   dispatch function "fiSave" to stack "revSearchStacks"
   dispatch "fiForget" to stack "revSearchStacks"
   TestAssert "the window closes: it is let go", kOther is not among the lines of the mainStacks
   TestAssert "its file has what was saved last", there is a button "invoice" of card 1 of stack tFile
   -- an open one is its user's to save
   delete stack kOther
   __Search "invoice", "name", __With("scope", "folder", "folder", tPath)
   go invisible stack tFile
   __Replace "receipt"
   dispatch function "fiUnsaved" to stack "revSearchStacks"
   TestAssert "an open stack is not among them", the result is empty and revIDEStackIsEdited(kOther)
   dispatch "fiForget" to stack "revSearchStacks"
   TestAssert "and is not taken out of memory", there is a stack kOther and there is a button "receipt" of card 1 of stack kOther
end TestStacksThatAreNotOpen

-- (without messages, which the IDE's other windows take some milliseconds
-- for with each name: this is about the time that the replacing takes)
on TestManyObjects
   local tCount, tMade, tStart, tTook
   set the defaultStack to kShop
   lock screen
   lock messages
   put 0 into tMade
   repeat for each item tCount in "300,1500"
      repeat with tMade = tMade + 1 to tCount
         create button ("invoice" && tMade)
      end repeat
      put tCount into tMade
      __Search "invoice", "name"
      put the milliseconds into tStart
      __Replace "receipt"
      put the milliseconds - tStart into tTook[tCount]
      TestDiagnostic tCount && "names in" && tTook[tCount] && "ms"
      TestAssert "all of them:" && tCount, sReport["objects"] is tCount and there is a button ("receipt" && tCount) and \
            line tCount of __Listed() is "receipt" && tCount & ": 1, 1, 0"
      __Undo
      TestAssert "and back:" && tCount, there is a button ("invoice" && tCount) and line 1 of __Listed() is "invoice 1: 1, 0, 1"
   end repeat
   unlock messages
   unlock screen
   -- naming each in a list of all took the square of their number, minutes:
   -- five times the names, twenty-five times as long. Against each other, as
   -- some of the engines that are tested are many times slower than others
   -- (the second is for the few milliseconds of a fast one)
   TestAssert "five times the names do not take the square of it", tTook[1500] < 12 * tTook[300] + 1000
end TestManyObjects
