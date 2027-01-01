script "FindAndReplaceFinding"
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

-- OXT-Beyond: what Find and Replace finds, and where. The search is the
-- stack revSearchStacks, which needs no window; replacing.livecodescript
-- has what it replaces, and window.livecodescript the window.

constant kShop = "find test shop"
constant kSub = "find test settings"
constant kOther = "find test other"

local sStack, sFolder

on TestSetup
   local tFile, tError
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
   if sStack is not empty and there is a sStack and the hcAddressing of sStack then
      set the hcAddressing of sStack to false
   end if
   repeat for each item tName in kOther & comma & kShop
      if there is a stack tName then delete stack tName
   end repeat
   if sFolder is not empty and there is a folder sFolder then
      revDeleteFolder sFolder
   end if
   put empty into sFolder
end TestTeardown

-- Searches for pFor in the whole stack, or as pMore says ("case", "scope"
-- and so on: fiBegin). Returns what fiBegin does.
private function __Search pFor, pIn, pMore
   local tWhat, tKey, tProblem
   put pMore into tWhat
   put pFor into tWhat["for"]
   put pIn into tWhat["in"]
   if tWhat["scope"] is empty then put "stack" into tWhat["scope"]
   if tWhat["stack"] is empty then put sStack into tWhat["stack"]
   dispatch function "fiBegin" to stack "revSearchStacks" with tWhat
   put the result into tProblem
   if tProblem is not empty then return tProblem
   repeat 1000 times
      dispatch function "fiWork" to stack "revSearchStacks" with 1000
      if the result is true then exit repeat
   end repeat
   return empty
end __Search

-- What was found: kind, name and number of places, one a line in the
-- order it was found in
private function __Found
   local tLine, tFound, tTable
   dispatch function "fiTable" to stack "revSearchStacks"
   put the result into tTable
   set the itemDelimiter to tab
   repeat for each line tLine in tTable
      put item 2 of tLine && item 3 of tLine && item 6 of tLine & return after tFound
   end repeat
   delete the last char of tFound
   return tFound
end __Found

-- One thing about what was found as number pNumber
private function __One pNumber, pKey
   local tFound
   dispatch function "fiFound" to stack "revSearchStacks" with pNumber
   put the result into tFound
   return tFound[pKey]
end __One

-- The places of what was found as number pNumber, a line each: what, line,
-- and the words found between brackets
private function __Places pNumber
   local tPlaces, tText, tPlace, i
   dispatch function "fiPlaces" to stack "revSearchStacks" with pNumber
   put the result into tPlaces
   repeat with i = 1 to the number of elements of tPlaces
      put tPlaces[i] into tPlace
      put "]" after char tPlace["to"] of tPlace["text"]
      put "[" before char tPlace["from"] of tPlace["text"]
      put tPlace["what"] & "|" & tPlace["line"] & "|" & tPlace["text"] & return after tText
   end repeat
   delete the last char of tText
   return tText
end __Places

private command __AssertSame pWhat, pIs, pShould
   set the caseSensitive to true
   TestDiagnostic "got:" && pIs
   TestAssert pWhat, pIs is pShould
end __AssertSame

on TestWhereInAnObject
   local tArray
   set the defaultStack to kShop
   create button "invoice"
   create button "b"
   set the script of button "b" to "on mouseUp" & return & "   beep -- invoice" & return & "end mouseUp"
   create field "f"
   put "An invoice" into field "f"
   create button "m"
   set the text of button "m" to "Open" & return & "Invoice"
   create button "c"
   set the cNote of button "c" to "The invoice"
   create button "k"
   set the cInvoice of button "k" to "x"
   create button "s"
   set the customProperties["invoices"] of button "s" to empty
   put "z" into tArray["a"]
   set the customProperties["invoices"] of button "s" to tArray
   create button "a"
   put empty into tArray
   put "invoice" into tArray["list"][1]["name"]
   set the cData of button "a" to tArray
   create button "t"
   set the toolTip of button "t" to "Invoice"
   get __Search("invoice", "name")
   __AssertSame "names", __Found(), "button invoice 1"
   get __Search("invoice", "script")
   __AssertSame "scripts", __Found(), "button b 1"
   get __Search("invoice", "field")
   __AssertSame "the text of fields", __Found(), "field f 1"
   get __Search("invoice", "button")
   __AssertSame "the contents of buttons", __Found(), "button m 1"
   get __Search("invoice", "custom")
   __AssertSame "custom properties: values, names, sets and arrays", __Found(), \
         "button c 1" & return & "button k 1" & return & "button s 1" & return & "button a 1"
   get __Search("invoice", "other")
   __AssertSame "the other properties", __Found(), "button t 1"
   get __Search("invoice", "name,script,field,button,custom,other")
   TestAssert "all of them together", the number of lines of __Found() is 9
   get __Search("nothing of this", "name,script,field,button,custom,other")
   TestAssert "and nothing when there is nothing", __Found() is empty
end TestWhereInAnObject

on TestEveryKindOfObject
   local tKind, tList
   set the defaultStack to kShop
   repeat for each item tKind in "button,field,scrollbar,graphic,image,player"
      do "create" && tKind && quote & "Invoice" && tKind & quote
   end repeat
   group button "Invoice button" and field "Invoice field"
   set the name of last group to "Invoice group"
   set the name of card 1 to "Invoice card"
   create card "Invoice two"
   create stack kSub
   set the visible of stack kSub to false
   set the mainStack of stack kSub to kShop
   get __Search("invoice", "name")
   put __Found() into tList
   sort lines of tList
   __AssertSame "each kind is found", tList, "button Invoice button 1" & return & "card Invoice card 1" & return & "card Invoice two 1" & return & \
         "field Invoice field 1" & return & "graphic Invoice graphic 1" & return & "group Invoice group 1" & return & \
         "image Invoice image 1" & return & "player Invoice player 1" & return & "scrollbar Invoice scrollbar 1"
   -- and the stack itself
   get __Search("find test", "name")
   __AssertSame "the stack", __Found(), "stack" && kShop && "1"
end TestEveryKindOfObject

on TestCaseAndWholeWords
   local tMore
   set the defaultStack to kShop
   create field "f"
   put "Invoice invoice invoices INVOICE _invoice pre-invoice" into field "f"
   get __Search("invoice", "field")
   __AssertSame "any case, within words", __Found(), "field f 6"
   put true into tMore["case"]
   get __Search("invoice", "field", tMore)
   __AssertSame "this case only", __Found(), "field f 4"
   put true into tMore["whole"]
   get __Search("invoice", "field", tMore)
   __AssertSame "whole words in this case", __Found(), "field f 2"
   put false into tMore["case"]
   get __Search("invoice", "field", tMore)
   __AssertSame "whole words in any case", __Found(), "field f 4"
   -- what has a meaning in a pattern has none in words
   put "a+b (c) a+b" into field "f"
   get __Search("a+b (c)", "field", tMore)
   __AssertSame "signs are signs", __Found(), "field f 1"
   put "x\Ey" into field "f"
   get __Search("x\Ey", "field", tMore)
   __AssertSame "and so is the one that ends a quotation", __Found(), "field f 1"
   -- letters of all languages
   put numToCodepoint(0xC4) & "pfel" && numToCodepoint(0xE4) & "pfel" && numToCodepoint(0xE4) & "pfelchen" into field "f"
   get __Search(numToCodepoint(0xE4) & "pfel", "field", tMore)
   __AssertSame "a letter with an accent is a letter, and has capitals", __Found(), "field f 2"
   -- signs of two units, and accents by themselves, before and after it
   put numToCodepoint(0x1F600) & "invoice e" & numToCodepoint(0x301) & " invoice" & numToCodepoint(0x301) & " e" & numToCodepoint(0x301) & "invoice, invoice" & numToCodepoint(0x1F600) into field "f"
   get __Search("invoice", "field", tMore)
   __AssertSame "their places are right among signs of several units", __Places(1), \
         "Text|1|" & numToCodepoint(0x1F600) & "[invoice] e" & numToCodepoint(0x301) & " invoice" & numToCodepoint(0x301) & " e" & numToCodepoint(0x301) & "invoice, invoice" & numToCodepoint(0x1F600) & return & \
         "Text|1|" & numToCodepoint(0x1F600) & "invoice e" & numToCodepoint(0x301) & " invoice" & numToCodepoint(0x301) & " e" & numToCodepoint(0x301) & "invoice, [invoice]" & numToCodepoint(0x1F600)
end TestCaseAndWholeWords

on TestPatterns
   local tMore
   set the defaultStack to kShop
   put true into tMore["pattern"]
   create field "f"
   put "on mouseUp" & return & "   beep 2" & return & "end mouseUp" & return & "on mouseDown" into field "f"
   get __Search("^on \w+$", "field", tMore)
   __AssertSame "^ and $ are the ends of a line", __Places(1), "Text|1|[on mouseUp]" & return & "Text|4|[on mouseDown]"
   __AssertSame "and as many are counted", __Found(), "field f 2"
   get __Search("\bmouse", "field", tMore)
   __AssertSame "a word begins with it", __Found(), "field f 3"
   get __Search("(?<=end )mouse", "field", tMore)
   __AssertSame "what is before it", __Places(1), "Text|3|end [mouse]Up"
   get __Search("(\w)\1", "field", tMore)
   __AssertSame "a group found again", __Places(1), "Text|2|b[ee]p 2"
   get __Search("MOUSE", "field", tMore)
   __AssertSame "any case", __Found(), "field f 3"
   put true into tMore["case"]
   get __Search("MOUSE", "field", tMore)
   __AssertSame "or this case", __Found(), empty
   put false into tMore["case"]
   -- one that finds nothing here and there
   put "abxxc" into field "f"
   get __Search("x*", "field", tMore)
   __AssertSame "x* finds the x's", __Places(1), "Text|1|ab[xx]c"
   __AssertSame "and is one place", __Found(), "field f 1"
   -- mistakes
   TestAssert "a mistake in a pattern is told", __Search("a(b", "field", tMore) is "pattern"
   TestAssert "and nothing is found", __Found() is empty
   -- whole words of a pattern
   put "cat concat cats" into field "f"
   put true into tMore["whole"]
   get __Search("c.t", "field", tMore)
   __AssertSame "whole words", __Places(1), "Text|1|[cat] concat cats"
end TestPatterns

-- A long text is looked through in pieces when a pattern stays in one line.
-- Each of these finds something at the end of every line of it or over it,
-- so that one lost between two pieces is missed.
on TestPatternsInLongTexts
   local tText, tPattern, tMore, tWrong, tCount, tStart, tLast, tPlaces, i
   set the defaultStack to kShop
   repeat with i = 1 to 2000
      put "Line" && i && "of a t" & numToCodepoint(228) & "xt with words, ba" & return after tText
   end repeat
   delete the last char of tText
   create field "f"
   put tText into field "f"
   put true into tMore["pattern"]
   put true into tMore["case"]
   -- (over the end of a line: one less than there are lines)
   repeat for each line tPattern in "a\nL" & return & "a\sL" & return & "a[^x]L" & return & "a[[:space:]]L" & return & "(?s)a.L" & return & "a\x0AL" & return & \
         "a\WL" & return & "a\DL" & return & "a\RL" & return & "a\vL" & return & "a\P{L}L" & return & "a\p{Cc}L" & return & "a[\t-\r]L" & return & "a[" & tab & "-!]L" & return & \
         "ba(?=\s)" & return & "a(?=\nL)" & return & "(?<=\n)L" & return & "a\s*(?:L)" & return & "a\012L" & return & "a\cJL" & return & "a\HL"
      get __Search(tPattern, "field", tMore)
      put word 3 of __Found() into tCount
      if tCount is not 1999 then put tPattern && tCount & return after tWrong
   end repeat
   -- (a literal return)
   get __Search("a" & return & "L", "field", tMore)
   if word 3 of __Found() is not 1999 then put "a return" && word 3 of __Found() & return after tWrong
   TestDiagnostic tWrong
   TestAssert "over the end of a line", tWrong is empty
   put empty into tWrong
   -- (in every line)
   repeat for each line tPattern in "^L" & return & "ba$" & return & "\bL" & return & "ba(?!.)" & return & "ba(?![a-z])" & return & "L\w+" & return & "t\wxt" & return & "T\w*|\bt\p{L}xt" & return & \
         "(?:L)(i)ne" & return & "(?<!x)L" & return & "ba\b" & return & "of a [s-u]" & return & "\\s|L" & return & "L[\w]*" & return & "\S+\h\d+" & return & "(?<first>L)"
      get __Search(tPattern, "field", tMore)
      put word 3 of __Found() into tCount
      if tCount is not 2000 then put tPattern && tCount & return after tWrong
   end repeat
   TestDiagnostic tWrong
   TestAssert "in every line", tWrong is empty
   -- where they are, past the first pieces
   get __Search("Line 3(\d)\1 (.)f", "field", tMore)
   dispatch function "fiPlaces" to stack "revSearchStacks" with 1
   put the result into tPlaces
   __AssertSame "the line and the words", tPlaces[1]["line"] && tPlaces[1]["found"], "300 Line 300 of"
   __AssertSame "the characters", char tPlaces[2]["first"] to tPlaces[2]["last"] of tText, "Line 311 of"
   dispatch function "fiWouldBe" to stack "revSearchStacks" with tPlaces[2], "<\1\2>"
   __AssertSame "and its groups", the result, "<1o>"
   -- a longer one in no time. (Each of its places took the time of all of
   -- the text: five seconds for this.)
   put tText & return & tText & return & tText & return & tText & return & tText into field "f"
   put the milliseconds into tStart
   get __Search("words, \w+", "field", tMore)
   put the milliseconds - tStart into tStart
   TestDiagnostic "10,000 places in" && tStart && "ms"
   TestAssert "ten thousand places", word 3 of __Found() is 10000
   TestAssert "in less than a second", tStart < 1000
end TestPatternsInLongTexts

on TestAStatementOverSeveralLines
   local tMore, tScript
   set the defaultStack to kShop
   put true into tMore["pattern"]
   create button "b"
   put "on mouseUp" & return & "   answer " & quote & "one" & quote & " & \" & return & "      " & quote & "two" & quote & return & "end mouseUp" into tScript
   set the script of button "b" to tScript
   get __Search("one. & .*two", "script", tMore)
   __AssertSame "a statement that goes on is found", __Found(), "button b 1"
   __AssertSame "where it begins", line 1 of __Places(1), "Script|2|answer " & quote & "[one" & quote & " & \]"
end TestAStatementOverSeveralLines

on TestPlaces
   local tPlaces, tText, tLong
   set the defaultStack to kShop
   create field "f"
   set the name of field "f" to "invoice f"
   put "no" & return & "   an invoice and an invoice" & return & return & tab & "Invoice" & tab & "x" into tText
   set the text of field "invoice f" to tText
   set the script of field "invoice f" to "on openField" & return & "   -- invoice" & return & "end openField"
   get __Search("invoice", "name,script,field")
   __AssertSame "each place, its line, and the line without what it begins with", __Places(1), \
         "Name||[invoice] f" & return & "Script|2|-- [invoice]" & return & \
         "Text|2|an [invoice] and an invoice" & return & "Text|2|an invoice and an [invoice]" & return & "Text|4|[Invoice] x"
   dispatch function "fiPlaces" to stack "revSearchStacks" with 1
   put the result into tPlaces
   TestAssert "where it is in the whole text", \
         char tPlaces[5]["first"] to tPlaces[5]["last"] of tText is "Invoice" and tPlaces[5]["first"] is offset(tab & "Invoice", tText) + 1
   TestAssert "what was found there, as it is written", tPlaces[5]["found"] is "Invoice"
   -- a line that is very long is shown round the place
   repeat 300 times
      put "word " after tLong
   end repeat
   put tLong & "invoice " & tLong into field "invoice f"
   get __Search("invoice", "field")
   put __Places(1) into tText
   TestDiagnostic tText
   TestAssert "a long line is cut before and after it", "[invoice]" is in tText and the number of chars of tText < 620
   -- a great many
   put empty into tLong
   repeat 1000 times
      put "invoice" & return after tLong
   end repeat
   put tLong into field "invoice f"
   get __Search("invoice", "field")
   dispatch function "fiPlaces" to stack "revSearchStacks" with 1
   TestAssert "the first 400 of many", the number of elements of the result is 400
   __AssertSame "all of them are counted", __Found(), "field invoice f 1000"
end TestPlaces

on TestCustomProperties
   local tArray, tPlaces
   set the defaultStack to kShop
   create button "b"
   set the cOne of button "b" to "invoice"
   put "the invoice" into tArray["first"]["text"]
   put "x" into tArray["invoices"]
   set the cTwo of button "b" to tArray
   put empty into tArray
   put "invoice" & return & "and invoice" into tArray["note"]
   set the customProperties["cShop"] of button "b" to tArray
   -- the IDE's own, as it keeps them in a stack
   set the customProperties["cREVGeneral"] of button "b" to tArray
   -- a handler for reading one would say something else
   set the script of button "b" to "getProp cOne" & return & "   return " & quote & "other" & quote & return & "end cOne"
   set the customPropertySet of button "b" to "cShop"
   get __Search("invoice", "custom")
   put __Places(1) into tPlaces
   __AssertSame "values, in arrays too, and the keys in them", tPlaces, \
         "cOne|1|[invoice]" & return & "cTwo[first][text]|1|the [invoice]" & return & "Key in an array||[invoice]s" & return & \
         "cShop[note]|1|[invoice]" & return & "cShop[note]|2|and [invoice]"
   TestAssert "the set that was chosen still is", the customPropertySet of button "b" is "cShop"
   set the customPropertySet of button "b" to empty
   local tMore
   put true into tMore["all"]
   get __Search("invoice", "custom", tMore)
   __AssertSame "the IDE's properties when its stacks are searched too", __Found(), "button b 7"
end TestCustomProperties

on TestPartsOfAText
   set the defaultStack to kShop
   create field "f"
   set the name of field "f" to "f"
   put "See the page here" & return & "Second line" into field "f"
   set the linkText of word 3 of line 1 of field "f" to "http://x.org/invoice?a=1&b=2"
   set the textStyle of word 3 of line 1 of field "f" to "link"
   -- (half of the link is bold: it is one link)
   set the textStyle of char 11 to 12 of field "f" to "link,bold"
   set the textFont of word 1 of line 2 of field "f" to "Invoice Sans"
   set the metadata of word 2 of line 2 of field "f" to "invoice 12"
   get __Search("invoice", "other")
   __AssertSame "links, fonts and metadata of words", __Places(1), \
         "linkText|1|http://x.org/[invoice]?a=1&b=2" & return & "textFont|2|[Invoice] Sans" & return & "metadata|2|[invoice] 12"
   __AssertSame "and they are counted", __Found(), "field f 3"
   get __Search("a=1&b", "other")
   __AssertSame "as they are, and not as HTML has them", __Found(), "field f 1"
   -- the text is Field Text's business
   put "invoice" into field "f"
   get __Search("invoice", "other")
   __AssertSame "the text is not an other property", __Found(), empty
   -- and neither are the signs of its HTML
   set the textStyle of word 1 of field "f" to "bold"
   get __Search("<b>", "other")
   __AssertSame "nor is its HTML", __Found(), empty
end TestPartsOfAText

on TestGroupsOnSeveralCards
   local tPlaces
   set the defaultStack to kShop
   create field "shared"
   create field "own"
   set the sharedText of field "shared" to true
   group field "shared" and field "own"
   set the name of last group to "head"
   set the backgroundBehavior of group "head" to true
   put "invoice" into field "shared"
   put "invoice of one" into field "own"
   create card "Two"
   put "invoice of two" into field "own"
   create card "Three"
   put "nothing" into field "own"
   go to card 1
   get __Search("invoice", "field,name")
   -- a shared text once, the other with each card that has it
   __AssertSame "each text once", __Found(), "field shared 1" & return & "field own 1" & return & "field own 1"
   __AssertSame "the one of the first card", __Places(2), "Text|1|[invoice] of one"
   __AssertSame "the one of the second card", __Places(3), "Text|1|[invoice] of two"
   TestAssert "by its card", __One(3, "card") is "Two" and __One(3, "object") contains ("card id" && the short id of card "Two")
end TestGroupsOnSeveralCards

on TestCardsAndDontSearch
   local tMore, i
   set the defaultStack to kShop
   create field "a"
   put "invoice" into field "a"
   create card "Two"
   create field "b"
   put "invoice" into field "b"
   create field "c"
   put "invoice" into field "c"
   group field "c"
   set the name of last group to "g"
   set the mark of card "Two" to true
   put "marked" into tMore["cards"]
   get __Search("invoice", "field", tMore)
   __AssertSame "only the marked cards", __Found(), "field b 1" & return & "field c 1"
   put "unmarked" into tMore["cards"]
   get __Search("invoice", "field", tMore)
   __AssertSame "only the others", __Found(), "field a 1"
   put empty into tMore["cards"]
   set the dontSearch of field "b" to true
   set the dontSearch of group "g" to true
   get __Search("invoice", "field", tMore)
   TestAssert "dontSearch is not obeyed unasked", the number of lines of __Found() is 3
   put true into tMore["obey"]
   get __Search("invoice", "field", tMore)
   __AssertSame "a field and a group that say not to", __Found(), "field a 1"
   set the dontSearch of card "One" to true
   get __Search("invoice", "field", tMore)
   __AssertSame "and a card", __Found(), empty
end TestCardsAndDontSearch

on TestScopeCardAndSelection
   local tMore
   set the defaultStack to kShop
   create button "invoice a"
   create field "invoice b"
   group field "invoice b"
   set the name of last group to "g"
   create card "Two"
   create button "invoice c"
   go to card "One"
   put "card" into tMore["scope"]
   get __Search("invoice", "name", tMore)
   __AssertSame "this card", __Found(), "button invoice a 1" & return & "field invoice b 1"
   set the dontSearch of card "One" to true
   put true into tMore["obey"]
   TestAssert "a card that says not to search it", __Search("invoice", "name", tMore) is "card"
   put "marked" into tMore["cards"]
   put false into tMore["obey"]
   TestAssert "a card that is not marked", __Search("invoice", "name", tMore) is "mark"
   put empty into tMore
   put "selection" into tMore["scope"]
   TestAssert "nothing is selected", __Search("invoice", "name", tMore) is "selection"
   put the long id of group "g" of card "One" of sStack & return & the long id of button "invoice c" of card "Two" of sStack into tMore["objects"]
   get __Search("invoice", "name", tMore)
   __AssertSame "what is selected, and what is in its groups", __Found(), "field invoice b 1" & return & "button invoice c 1"
   TestAssert "each with its card", __One(2, "card") is "Two"
   put the long id of card "Two" of sStack & return & sStack into tMore["objects"]
   get __Search("t", "name", tMore)
   __AssertSame "a card and a stack", __Found(), "card Two 1" & return & "stack" && kShop && "2"
end TestScopeCardAndSelection

on TestScopeFiles
   local tMore, tPath
   set the defaultStack to kShop
   create invisible stack kSub
   create button "invoice sub" in card 1 of stack kSub
   set the mainStack of stack kSub to kShop
   create button "invoice main" in card 1 of stack kShop
   put the long id of stack kSub into tMore["stack"]
   put "stack" into tMore["scope"]
   get __Search("invoice", "name", tMore)
   __AssertSame "one stack", __Found(), "button invoice sub 1"
   put "file" into tMore["scope"]
   get __Search("invoice", "name", tMore)
   __AssertSame "the file it is in, with its main stack", __Found(), "button invoice main 1" & return & "button invoice sub 1"
   -- the stack files of the main stack
   put __Folder() into tPath
   create invisible stack kOther
   create button "invoice other" in card 1 of stack kOther
   save stack kOther as tPath & "/other.livecode"
   delete stack kOther
   set the stackFiles of stack kShop to kOther & comma & tPath & "/other.livecode"
   put "stackFiles" into tMore["scope"]
   get __Search("invoice", "name", tMore)
   __AssertSame "and its stack files", __Found(), "button invoice main 1" & return & "button invoice sub 1" & return & "button invoice other 1"
   TestAssert "no stack", __Search("invoice", "name", __With("scope", "stack", "stack", "stack " & quote & "no such stack" & quote)) is "stack"
end TestScopeFiles

on TestScopeOpenAndMemory
   local tMore, tList
   set the defaultStack to kShop
   create button "find test a" in card 1 of stack kShop
   create invisible stack kOther
   create button "find test b" in card 1 of stack kOther
   create invisible stack kSub
   create button "find test c" in card 1 of stack kSub
   set the mainStack of stack kSub to kOther
   close stack kSub
   put "open" into tMore["scope"]
   get __Search("find test ?", "name", __With("scope", "open", "pattern", true, "whole", true))
   get __Search("^find test [abc]$", "name", __With("scope", "open", "pattern", true))
   put __Found() into tList
   sort lines of tList
   __AssertSame "the stacks that are open", tList, "button find test a 1" & return & "button find test b 1"
   get __Search("^find test [abc]$", "name", __With("scope", "openFiles", "pattern", true))
   put __Found() into tList
   sort lines of tList
   __AssertSame "and their files' other stacks", tList, "button find test a 1" & return & "button find test b 1" & return & "button find test c 1"
   close stack kOther
   get __Search("^find test [abc]$", "name", __With("scope", "openFiles", "pattern", true))
   __AssertSame "not one that is closed", __Found(), "button find test a 1"
   get __Search("^find test [abc]$", "name", __With("scope", "memory", "pattern", true))
   put __Found() into tList
   sort lines of tList
   __AssertSame "which is in memory still", tList, "button find test a 1" & return & "button find test b 1" & return & "button find test c 1"
   -- the IDE's stacks
   get __Search("revmenubar", "name", __With("scope", "memory"))
   TestAssert "the IDE's stacks are left out", __Found() is empty
   get __Search("revmenubar", "name", __With("scope", "memory", "all", true))
   TestAssert "or not", __Found() begins with "stack revMenuBar"
end TestScopeOpenAndMemory

on TestScopeFolder
   local tPath, tBefore, tList, tName
   set the defaultStack to kShop
   put __Folder() into tPath
   create folder (tPath & "/in it")
   create folder (tPath & "/.hidden")
   create invisible stack kOther
   create button "invoice other" in card 1 of stack kOther
   -- (its messages would tell if it was opened)
   set the script of stack kOther to "on preOpenStack" & return & "   global gFindTestOpened" & return & "   put true into gFindTestOpened" & return & "end preOpenStack" & return & \
         "on openStack" & return & "   preOpenStack" & return & "end openStack"
   create invisible stack kSub
   create button "invoice sub" in card 1 of stack kSub
   set the mainStack of stack kSub to kOther
   save stack kOther as tPath & "/other.livecode"
   set the name of stack kOther to "find test deep"
   set the name of stack kSub to "find test deep sub"
   save stack "find test deep" as tPath & "/in it/deep.livecode"
   save stack "find test deep" as tPath & "/.hidden/hidden.livecode"
   delete stack "find test deep"
   put "script " & quote & "FindTestScript" & quote & return & "on invoice" & return & "end invoice" into url ("file:" & tPath & "/script.livecodescript")
   put "an invoice" into url ("file:" & tPath & "/notes.txt")
   put the mainStacks into tBefore
   get __Search("invoice", "name,script", __With("scope", "folder", "folder", tPath))
   __AssertSame "the files of a folder, with what is in them", __Found(), \
         "button invoice other 1" & return & "button invoice sub 1" & return & "stack FindTestScript 2"
   get __Search("invoice", "name,script", __With("scope", "folder", "folder", tPath & "/", "deep", true))
   TestAssert "and the folders in it, but for the hidden ones", the number of lines of __Found() is 5
   global gFindTestOpened
   TestAssert "no stack was opened for it", gFindTestOpened is not true
   delete global gFindTestOpened
   -- what has nothing of it is let go, and the rest with the next search
   get __Search("nothing of this kind", "name,script", __With("scope", "folder", "folder", tPath, "deep", true))
   TestAssert "the stacks are not kept in memory", the mainStacks is tBefore
   get __Search("invoice", "name", __With("scope", "folder", "folder", tPath))
   TestAssert "but for those that are listed", kOther is among the lines of the mainStacks
   dispatch "fiForget" to stack "revSearchStacks"
   TestAssert "until the window closes", the mainStacks is tBefore
   -- a stack of that name is in memory
   create invisible stack kOther
   get __Search("invoice", "name", __With("scope", "folder", "folder", tPath))
   TestAssert "a stack of the name of another in memory is not taken for it", __Found() is empty
   dispatch function "fiNotLoaded" to stack "revSearchStacks"
   __AssertSame "and it is told", the result, tPath & "/other.livecode" & return
   TestAssert "no such folder", __Search("invoice", "name", __With("scope", "folder", "folder", tPath & "/nowhere")) is "folder"
end TestScopeFolder

on TestScopeGlobals
   global gFindTestText, gFindTestArray, gREVFindTest
   set the defaultStack to kShop
   put "an invoice" & return & "and an invoice" into gFindTestText
   put "invoice" into gFindTestArray["a"]["b"]
   put "x" into gFindTestArray["the invoice"]
   put "two invoice" into gFindTestArray["z"]
   put "invoice" into gREVFindTest
   get __Search("invoice", empty, __With("scope", "globals"))
   TestDiagnostic __Found()
   TestAssert "a variable with a text", "global gFindTestText 2" is among the lines of __Found()
   TestAssert "one with an array", "global gFindTestArray 3" is among the lines of __Found()
   __AssertSame "each value in it, and each key", __Places(lineOffset("global gFindTestArray", __Found())), \
         "[a][b]|1|[invoice]" & return & "Key in an array||the [invoice]" & return & "[z]|1|two [invoice]"
   TestAssert "none of the IDE's", __Found() contains "gREVFindTest" is false
   TestAssert "what its places are", __Places(lineOffset("global gFindTestText 2", __Found())) is \
         "Contents|1|an [invoice]" & return & "Contents|2|and an [invoice]"
   get __Search("invoice", empty, __With("scope", "globals", "all", true))
   TestAssert "the IDE's when they are wanted", "global gREVFindTest 1" is among the lines of __Found()
   delete global gFindTestText
   delete global gFindTestArray
   delete global gREVFindTest
end TestScopeGlobals

on TestInPieces
   local tWhole, tPiece, tCount, tProgress, tLast, tBack, tWhat, i
   set the defaultStack to kShop
   lock screen
   repeat with i = 1 to 300
      create button ("invoice" && i)
   end repeat
   create card "Two"
   create button "invoice last"
   unlock screen
   get __Search("invoice", "name")
   put __Found() into tWhole
   TestAssert "all were found", the number of lines of tWhole is 301
   put "invoice" into tWhat["for"]
   put "name" into tWhat["in"]
   put "stack" into tWhat["scope"]
   put sStack into tWhat["stack"]
   dispatch function "fiBegin" to stack "revSearchStacks" with tWhat
   put 0 into tCount
   put 0 into tLast
   put false into tBack
   repeat
      -- (nothing but one step)
      dispatch function "fiWork" to stack "revSearchStacks" with 0
      if the result is true then exit repeat
      add 1 to tCount
      dispatch function "fiProgress" to stack "revSearchStacks"
      put the result into tProgress
      if tProgress < tLast then put true into tBack
      put tProgress into tLast
      if tCount > 5000 then exit repeat
   end repeat
   TestAssert "in many pieces", tCount > 300 and tCount < 5000
   TestAssert "it gets on and never back", not tBack and tLast > 0.9
   __AssertSame "the same is found", __Found(), tWhole
   -- stopped on the way
   dispatch function "fiBegin" to stack "revSearchStacks" with tWhat
   repeat 100 times
      dispatch function "fiWork" to stack "revSearchStacks" with 0
   end repeat
   dispatch "fiStop" to stack "revSearchStacks"
   dispatch function "fiWork" to stack "revSearchStacks" with 1000
   TestAssert "stopped, it is done", the result is true
   put the number of lines of __Found() into tCount
   TestAssert "with what it had found", tCount > 50 and tCount < 301
end TestInPieces

on TestNothingIsChanged
   local tStack, tSelected, tMore
   set the defaultStack to kShop
   create button "invoice 1"
   create button "2"
   set the hcAddressing of sStack to true
   create invisible stack kOther
   set the defaultStack to kOther
   get __Search("invoice", "name,other,custom,script")
   __AssertSame "a stack from HyperCard is searched as any other", __Found(), "button invoice 1 1"
   TestAssert "and is still one", the hcAddressing of sStack is true
   TestAssert "the defaultStack is what it was", the short name of the defaultStack is kOther
   TestAssert "no stack is marked as changed", not revIDEStackIsEdited(kShop)
   set the hcAddressing of sStack to false
end TestNothingIsChanged

on TestNothingToLookFor
   set the defaultStack to kShop
   TestAssert "no words", __Search(empty, "name") is "term"
   TestAssert "nothing is listed", __Found() is empty
end TestNothingToLookFor

on TestAListWithReturnsInNames
   set the defaultStack to kShop
   create button "a"
   set the name of button "a" to "invoice" & tab & "x" & return & "y"
   get __Search("invoice", "name")
   __AssertSame "a name with a tab and a return is in one line", __Found(), "button invoice x_y 1"
end TestAListWithReturnsInNames

-- An array of pairs
private function __With
   local tArray, i
   repeat with i = 1 to paramCount() step 2
      put param(i + 1) into tArray[param(i)]
   end repeat
   return tArray
end __With

-- An empty folder for the test
private function __Folder
   put specialFolderPath("temporary") & "/find-test-" & the milliseconds into sFolder
   create folder sFolder
   return sFolder
end __Folder
