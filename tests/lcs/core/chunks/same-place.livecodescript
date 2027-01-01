script "CoreChunksSamePlace"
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

/*
A statement that takes a part of something and puts it back, as "add 1 to item
random(6) of tList" does, works out once which part that is. The engine worked
it out twice. So it read one item and wrote the sum over another one, and of 600
that were counted with such a statement about 100 were left. A function in the
place ran twice, and the second time it could name another part, another field or
another key of an array.
*/

local sCalls, sOrder, sList, sArray, sTemp

on TestSetup
   create invisible stack "SamePlace"
   set the defaultStack to "SamePlace"
   create button "menu"
   set the style of button "menu" to "menu"
   put specialFolderPath("temporary") & "/same-place-" & the processId & ".txt" into sTemp
end TestSetup

on TestTeardown
   delete stack "SamePlace"
   if there is a file sTemp then delete file sTemp
end TestTeardown

private command _Fill
   set the defaultStack to "SamePlace"
   repeat for each item tName in "one,two"
      if there is not a field tName then create field tName
      set the text of field tName to "3 4 5" & return & "6 7 8" & return & "9 1 2"
   end repeat
   set the text of button "menu" to "3 4 5" & return & "6 7 8" & return & "9 1 2"
   put "3 4 5" into url ("file:" & sTemp)
end _Fill

-- The value, and that it was asked for
function samePlaceCall pName, pValue
   add 1 to sCalls[pName]
   put pName after sOrder
   return pValue
end samePlaceCall

private function _Doublings pList
   local tSum
   repeat for each item tNumber in pList
      add round(log2(tNumber)) to tSum
   end repeat
   return tSum
end _Doublings

private function _Letters pText
   repeat for each char tDigit in "0123456789"
      replace tDigit with empty in pText
   end repeat
   return pText
end _Letters

on TestAPartChosenByChance
   local tList, tText, tArray

   put "0,0,0,0,0,0" into tList
   repeat 300 times
      add 1 to item random(6) of tList
   end repeat
   TestAssertIs "add to item random(6)", sum(tList), 300
   repeat 300 times
      subtract 1 from any item of tList
   end repeat
   TestAssertIs "subtract from any item", sum(tList), 0

   put "1,1,1,1,1,1" into tList
   repeat 60 times
      multiply any item of tList by 2
   end repeat
   TestAssertIs "multiply any item", _Doublings(tList), 60
   put "1048576,1048576,1048576,1048576" into tList
   repeat 20 times
      divide item random(4) of tList by 2
   end repeat
   TestAssertIs "divide item random(4)", _Doublings(tList), 60

   put "0 0 0 0" & return & "0 0 0 0" & return & "0 0 0 0" into tText
   repeat 100 times
      add 1 to any word of tText
      add 1 to word random(4) of any line of tText
      add 1 to any word of line random(3) of tText
   end repeat
   replace return with space in tText
   replace space with comma in tText
   TestAssertIs "any word, and words of any line", sum(tText), 300

   put "0,0,0,0" into tArray["a"]
   put "0,0,0,0" into tArray["b"]
   repeat 100 times
      add 1 to any item of tArray[any item of "a,b"]
   end repeat
   TestAssertIs "any item of any of two elements", sum(tArray["a"]) + sum(tArray["b"]), 100

   -- what is in each part stays in that part
   put "a0,b0,c0,d0,e0,f0" into tList
   repeat 30 times
      replace "0" with "1" in any item of tList
      replace "1" with "0" in item random(6) of tList
   end repeat
   TestAssertIs "replace in any item", _Letters(tList), "a,b,c,d,e,f"

   put "a2,a1,a3" & return & "b2,b1,b3" & return & "c2,c1,c3" & return & "d2,d1,d3" into tText
   repeat 10 times
      sort items of any line of tText
      filter items of line random(4) of tText without "*3"
      sort items of line random(4) of tText descending by char 2 of each
   end repeat
   repeat for each line tLine in tText
      repeat for each item tItem in tLine
         put char 1 of tItem into tArray[char 1 of tItem][tLine]
      end repeat
   end repeat
   put empty into tList
   repeat for each line tLine in tText
      put char 1 of tLine after tList
      if replaceText(_Letters(tLine), "[" & char 1 of tLine & ",]", empty) is not empty then put "!" after tList
   end repeat
   TestAssertIs "sort and filter items of any line", tList, "abcd"
end TestAPartChosenByChance

on TestAnObjectChosenByChance
   local tSum, tList, i
   create stack "SamePlaceCounts"
   set the defaultStack to "SamePlaceCounts"
   repeat with i = 1 to 4
      create field ("count" & i)
      set the text of field ("count" & i) to 0
   end repeat
   repeat 50 times
      add 1 to field ("count" & random(4))
      add 1 to any field
      add 1 to word 1 of any field
      add 1 to line 1 of field random(4) of any card of this stack
   end repeat
   repeat with i = 1 to 4
      add the text of field i to tSum
   end repeat
   TestAssertIs "a field chosen by chance", tSum, 200

   create button "menu"
   set the style of button "menu" to "menu"
   set the text of button "menu" to "0,0,0"
   repeat 50 times
      add 1 to any item of button "menu"
   end repeat
   TestAssertIs "an item of a button", sum(the text of button "menu"), 50

   put "0,0,0" into url ("file:" & sTemp)
   repeat 20 times
      add 1 to item random(3) of url ("file:" & sTemp)
   end repeat
   TestAssertIs "an item of a file", sum(url ("file:" & sTemp)), 20
   set the defaultStack to "SamePlace"
   delete stack "SamePlaceCounts"
end TestAnObjectChosenByChance

private function _Statements
   local tStatements
   put "add 1 to word c('n',1) of field c('f',1)" & return after tStatements
   put "subtract 1 from word c('n',1) of field c('f',1)" & return after tStatements
   put "multiply word c('n',1) of field c('f',1) by 2" & return after tStatements
   put "divide word c('n',1) of field c('f',1) by 2" & return after tStatements
   put "add 1 to word c('n',1) to c('m',1) of line c('l',2) of field c('f','two')" & return after tStatements
   put "add 1 to word c('n',1) of line c('l',1) of tA[c('k',1)]" & return after tStatements
   put "add 1 to char c('o',1) of word c('n',1) of line c('l',1) of tA[c('k','x')][c('j',1)]" & return after tStatements
   put "add 1 to tB[c('k',1)][c('j','a')]" & return after tStatements
   put "add 1 to word c('n',1) of url c('u',tUrl)" & return after tStatements
   put "add 1 to word c('n',1) of button c('b',1)" & return after tStatements
   put "add word c('v',1) of field 1 to word c('n',1) of field c('f',1) of card c('c',1) of stack c('s','SamePlace')" & return after tStatements
   put "add 1 to item c('n',5) of tA[c('k',1)]" & return after tStatements
   put "add tA[c('k','y')] to tB[c('j',1)]['y']" & return after tStatements
   put "put 1 into word c('n',1) of field c('f',1)" & return after tStatements
   put "put 1 before word c('n',1) of field c('f',1)" & return after tStatements
   put "put 1 after word c('n',1) of field c('f',1)" & return after tStatements
   put "put 1 into word c('n',1) of tA[c('k',1)]" & return after tStatements
   put "put 1 before word c('n',1) of tA[c('k',1)]" & return after tStatements
   put "put 1 after word c('n',1) of tA[c('k',1)]" & return after tStatements
   put "put 1 into item c('n',5) of tA[c('k',1)]" & return after tStatements
   put "put 1 into byte c('n',1) of tA[c('k',1)]" & return after tStatements
   put "put 1 into byte c('n',1) of word c('w',1) of field c('f',1)" & return after tStatements
   put "put 1 into any word of tA[c('k',1)]" & return after tStatements
   put "put 1 into tA[c('k',1)]" & return after tStatements
   put "put 1 after tA[c('k',1)]" & return after tStatements
   put "put 1 into word c('n',1) of url c('u',tUrl)" & return after tStatements
   put "put 1 after url c('u',tUrl)" & return after tStatements
   put "put 1 into word c('n',1) of button c('b',1)" & return after tStatements
   put "replace '3' with '9' in field c('f',1)" & return after tStatements
   put "replace '3' with '9' in word c('n',1) of field c('f',1)" & return after tStatements
   put "replace '3' with '9' in tA[c('k',1)]" & return after tStatements
   put "replace '3' with '9' in word c('n',1) of tA[c('k',1)]" & return after tStatements
   put "replace '3' with '9' in field c('f',1) preserving styles" & return after tStatements
   put "replace '3' with '9' in word c('n',1) of field c('f',1) replacing styles" & return after tStatements
   put "replace '3' with '9' in url c('u',tUrl)" & return after tStatements
   put "filter lines of field c('f',1) with '3*'" & return after tStatements
   put "filter lines of tA[c('k',1)] with '3*'" & return after tStatements
   put "filter items of word c('n',1) of tA[c('k',1)] with '3*'" & return after tStatements
   put "filter lines of field c('f',1) with '3*' into tA[c('k',1)]" & return after tStatements
   put "filter lines of tA[c('k',1)] where each is not empty" & return after tStatements
   put "filter elements of tA[c('k','x')] with 'a'" & return after tStatements
   put "convert line c('n',1) of field c('f',1) to short date" & return after tStatements
   put "convert tA[c('k',1)] to short date" & return after tStatements
   put "convert word c('n',1) of tA[c('k',1)] to short date" & return after tStatements
   put "sort lines of field c('f',1)" & return after tStatements
   put "sort lines of field c('f',1) by word 2 of each" & return after tStatements
   put "sort lines of tA[c('k',1)]" & return after tStatements
   put "sort items of word c('n',1) of tA[c('k',1)]" & return after tStatements
   put "sort lines of button c('b',1)" & return after tStatements
   put "sort items of line c('n',1) of button c('b',1)" & return after tStatements
   put "sort cards of stack c('s','SamePlace') by the id of this card" & return after tStatements
   put "delete word c('n',1) of field c('f',1)" & return after tStatements
   put "delete word c('n',1) of tA[c('k',1)]" & return after tStatements
   put "delete word c('n',1) of button c('b',1)" & return after tStatements
   put "delete variable tA[c('k',1)]" & return after tStatements
   put "cut word c('n',1) of field c('f',1)" & return after tStatements
   put "copy word c('n',1) of field c('f',1)" & return after tStatements
   put "set the textStyle of word c('n',1) of field c('f',1) to 'bold'" & return after tStatements
   put "set the text of line c('n',1) of field c('f',1) to 'x'" & return after tStatements
   put "set the foo[c('k',1)] of button c('b',1) to 'x'" & return after tStatements
   put "set the styledText of line c('n',1) of field c('f',1) to the styledText of line c('m',1) of field c('g',2)" & return after tStatements
   put "get the textStyle of word c('n',1) of field c('f',1)" & return after tStatements
   put "get char c('o',1) to c('p',2) of word c('n',1) of tA[c('k',1)]" & return after tStatements
   put "get the number of words of line c('n',1) of field c('f',1)" & return after tStatements
   put "get any word of tA[c('k',1)]" & return after tStatements
   put "split tA[c('k',1)] by c('d',' ') and c('e',',')" & return after tStatements
   put "combine tA[c('k','x')] by c('d',' ')" & return after tStatements
   put "union tA[c('k','x')] with tA[c('l','x')] into tB[c('m',1)]" & return after tStatements
   put "get matchText('abc', '(b)', tA[c('k',1)])" & return after tStatements
   put "repeat for each word w in line c('n',1) of field c('f',1)|end repeat" & return after tStatements
   replace "c('" with "samePlaceCall('" in tStatements
   replace "'" with quote in tStatements
   return tStatements
end _Statements

-- Runs the statement: an error, or how often each function ran that did not run once
private function _NotOnce pStatement
   local tA, tB, tUrl, tError, tKey, tWrong
   put "3 4 5" into tA[1]
   put "6 7 8" into tA[2]
   put "9 1 2" into tA["x"][1]
   put 4 into tA["y"]
   put empty into sCalls
   put "file:" & sTemp into tUrl
   try
      do replaceText(pStatement, "\|", return)
   catch tError
   end try
   if tError is not empty then return item 1 of line 1 of tError
   if sCalls is not an array then return "none ran"
   repeat for each key tKey in sCalls
      if sCalls[tKey] is not 1 then put tKey && sCalls[tKey] & space after tWrong
   end repeat
   return tWrong
end _NotOnce

on TestEachFunctionRunsOnce
   local tStatement, tWrong, tGot, tCount
   repeat for each line tStatement in _Statements()
      _Fill
      add 1 to tCount
      put _NotOnce(tStatement) into tGot
      if tGot is not empty then put tStatement & ":" && tGot & return after tWrong
   end repeat
   TestAssertIs "each function in a place runs once", tWrong, empty
   TestAssertIs "in all statements", tCount, 70
end TestEachFunctionRunsOnce

on TestFunctionsRunInTheirOrder
   local tArray
   _Fill
   put "1 2 3" & return & "4 5 6" into tArray["a"]["b"]
   put empty into sOrder
   add samePlaceCall("v", 1) to char samePlaceCall("c", 1) of word samePlaceCall("w", 2) of line samePlaceCall("l", 2) \
         of tArray[samePlaceCall("j", "a")][samePlaceCall("k", "b")]
   TestAssertIs "of an element", sOrder & ":" & tArray["a"]["b"], "vjklwc:1 2 3" & return & "4 6 6"

   put empty into sOrder
   add samePlaceCall("v", 1) to char samePlaceCall("c", 1) of word samePlaceCall("w", 2) of line samePlaceCall("l", 2) \
         of field samePlaceCall("f", "one") of card samePlaceCall("d", 1)
   TestAssertIs "of a field", sOrder & ":" & line 2 of field "one", "vdflwc:6 8 8"

   put empty into sOrder
   put samePlaceCall("v", "Q") into word samePlaceCall("w", 2) of tArray["a"][samePlaceCall("k", "b")]
   TestAssertIs "of an element that is put into", sOrder & ":" & line 1 of tArray["a"]["b"], "vkw:1 Q 3"
end TestFunctionsRunInTheirOrder

-- The statement in each of these runs again, for the parts after it, while it works
-- out its own
command samePlaceAdd pItem
   add 1 to item samePlaceNested(pItem, "samePlaceAdd") of sList
end samePlaceAdd

command samePlaceAddToElement pItem
   add 1 to item 2 of sArray["x"][samePlaceNested(pItem, "samePlaceAddToElement")]
end samePlaceAddToElement

command samePlaceAddToField pItem
   set the defaultStack to "SamePlace"
   add 1 to word pItem of field samePlaceNested(pItem, "samePlaceAddToField")
end samePlaceAddToField

command samePlacePut pItem
   put "<" & pItem & ">" after item samePlaceNested(pItem, "samePlacePut") of sArray["y"]
end samePlacePut

function samePlaceNested pItem, pHandler
   if pItem < 3 then dispatch pHandler to me with pItem + 1
   return pItem
end samePlaceNested

on TestAStatementThatRunsAgainInItsOwnPlace
   local i
   _Fill
   put "0,0,0" into sList
   samePlaceAdd 1
   TestAssertIs "add to an item", sList, "1,1,1"

   repeat with i = 1 to 3
      put "a,0" into sArray["x"][i]
   end repeat
   samePlaceAddToElement 1
   TestAssertIs "add to a part of an element", sArray["x"][1] & sArray["x"][2] & sArray["x"][3], "a,1a,1a,1"

   put "a,b,c" into sArray["y"]
   samePlacePut 1
   TestAssertIs "put after a part of an element", sArray["y"], "a<1>,b<2>,c<3>"

   create field "three"
   repeat with i = 1 to 3
      set the text of field i to "0 0 0"
   end repeat
   samePlaceAddToField 1
   TestAssertIs "add to a part of a field", field 1 & "," & field 2 & "," & field 3, "1 0 0,0 1 0,0 0 1"
   delete field "three"
end TestAStatementThatRunsAgainInItsOwnPlace

function samePlaceDelete pField, pNumber
   delete field pField
   return pNumber
end samePlaceDelete

function samePlaceGo pCard, pNumber
   go card pCard
   return pNumber
end samePlaceGo

private function _ErrorOf pStatement
   try
      do pStatement
   catch tError
      return item 1 of line 1 of tError
   end try
   return "none"
end _ErrorOf

on TestAFunctionThatTakesThePlaceAway
   local tGot, i
   create stack "SamePlaceTwins"
   set the defaultStack to "SamePlaceTwins"
   create field "twin"
   create field "twin"
   set the text of field 1 to "1 2 3"
   set the text of field 2 to "7 8 9"
   put _ErrorOf("add 1 to word samePlaceDelete(1, 2) of field" && quote & "twin" & quote) into tGot
   TestAssert "a field that is gone is an error", tGot is not "none"
   TestAssertIs "and the other one of its name is left alone", the number of fields & ":" & the text of field "twin", "1:7 8 9"

   -- "field x" is the one of the card that it was when the statement began
   create card
   create field "twin"
   set the text of field "twin" to "4 5 6"
   go card 1
   add 1 to word samePlaceGo(2, 2) of field "twin"
   TestAssertIs "a function that goes to another card", \
         the text of field "twin" of card 1 & "," & the text of field "twin" of card 2, "7 9 9,4 5 6"
   set the defaultStack to "SamePlace"
   delete stack "SamePlaceTwins"
end TestAFunctionThatTakesThePlaceAway

on TestTheListIsReadOnceMore
   -- (what a function in the place does to the text is not lost)
   local tGot
   put "1,2,3" into sList
   add 1 to item samePlaceChange() of sList
   put sList into tGot
   TestAssertIs "the variable is changed by the function", tGot, "1,3,3,new"
end TestTheListIsReadOnceMore

function samePlaceChange
   put ",new" after sList
   return 2
end samePlaceChange

-- Numbers that are variables need nothing kept for the second time, and the engine keeps nothing
-- for them. The place is the one that functions give
global gSamePlaceNumber
local sNumber

function samePlaceValue pNumber
   return pNumber
end samePlaceValue

private function _ByVariables pStatement, pText, pPart, pLine, @xLine
   local tError, tNumbers
   put pPart into it
   put pPart into sNumber
   put pPart into gSamePlaceNumber
   put pPart into tNumbers["i"]
   try
      switch pStatement
         case 1
            add 2 to item pPart of line pLine of pText
            break
         case 2
            subtract 3 from word it of line pLine to pPart of pText
            break
         case 3
            multiply char sNumber of pText by 7
            break
         case 4
            divide item gSamePlaceNumber of line xLine of pText by 2
            break
         case 5
            add 1 to item tNumbers["i"] of line -1 of pText
            break
         case 6
            delete item pPart of line xLine of pText
            break
         case 7
            delete word it of line 1 of pText and char 1 of line xLine of pText
            break
      end switch
   catch tError
   end try
   return pText & "|" & item 1 of line 1 of tError
end _ByVariables

private function _ByFunctions pStatement, pText, pPart, pLine, @xLine
   local tError, tAll
   put pText into tAll["t"]
   try
      switch pStatement
         case 1
            add 2 to item samePlaceValue(pPart) of line samePlaceValue(pLine) of tAll[samePlaceValue("t")]
            break
         case 2
            subtract 3 from word samePlaceValue(pPart) of line samePlaceValue(pLine) to samePlaceValue(pPart) of tAll["t"]
            break
         case 3
            multiply char samePlaceValue(pPart) of tAll["t"] by 7
            break
         case 4
            divide item samePlaceValue(pPart) of line samePlaceValue(xLine) of tAll["t"] by 2
            break
         case 5
            add 1 to item samePlaceValue(pPart) of line -1 of tAll["t"]
            break
         case 6
            delete item samePlaceValue(pPart) of line samePlaceValue(xLine) of tAll["t"]
            break
         case 7
            delete word samePlaceValue(pPart) of line 1 of tAll["t"] and char 1 of line samePlaceValue(xLine) of tAll["t"]
            break
      end switch
   catch tError
   end try
   return tAll["t"] & "|" & item 1 of line 1 of tError
end _ByFunctions

on TestAPlaceByVariables
   local tText, tI, tJ, tK, tOne, tOther, tWrong, tCount, tErrors, tList
   put "3 4,5" & return & "6,7 8,9" & return & "1,2 5,3" into tText
   repeat for each item tI in "1,2,-1,0,4,-4,2.7,+1,1e0,x," & return
      repeat for each item tJ in "1,-1,2,1.2,7,y"
         repeat for each item tK in "2,-2,z"
            repeat with tStatement = 1 to 7
               put _ByVariables(tStatement, tText, tI, tJ, tK) into tOne
               put _ByFunctions(tStatement, tText, tI, tJ, tK) into tOther
               add 1 to tCount
               if char -1 of tOne is not "|" then add 1 to tErrors
               if tOne is not tOther then
                  put tStatement && tI & ";" & tJ & ";" & tK && "gives" && tOne && "and" && tOther & return after tWrong
               end if
            end repeat
         end repeat
      end repeat
   end repeat
   TestAssertIs "a place by variables is the one by functions", tWrong, empty
   TestAssertIs "of so many places", tCount && tErrors, "1386 615"

   -- the number is in the text that changes
   put "3,7" into tList
   add 1 to item (char 1 of tList) of tList
   put 12 into tI
   add 4 to char tI of tI
   put 21 into tJ
   multiply char tJ to 2 of tJ by 3
   put 2 into tK
   delete char tK of tK
   TestAssertIs "a number in the text that changes", tList & "|" & tI & "|" & tJ & "|" & tK, "3,7,1|124|210|2"
end TestAPlaceByVariables

on TestTheResultIsThatOfTheStatement
   local tArray
   put "no date" into tArray["k"]
   convert tArray[samePlaceFails("k")] to seconds
   TestAssertIs "convert what is no date", the result, "invalid date"
   put 86400 * 400 into tArray["k"]
   convert tArray[samePlaceFails("k")] from seconds to short date
   TestAssertIs "convert a date", the result, empty
end TestTheResultIsThatOfTheStatement

function samePlaceFails pKey
   get url ("file:" & sTemp & ".none")
   return pKey
end samePlaceFails

-- What the engine did before it worked out the place once, for a text in a variable, in
-- an array, a field, a menu and a file: # is that, and "/" is a new line. (Field, menu
-- and file are left out where they have another answer: a field's parts can't be sorted,
-- and no part of a file can be deleted.)
private function _Answers
   local tAnswers
   put "add 1 to word 1 of # = 4 4,5/6/71 8,2" & return after tAnswers
   put "add 1 to item 2 of line 1 of # = 3 4,6/6/71 8,2" & return after tAnswers
   put "add 1 to char 3 of # = 3 5,5/6/71 8,2" & return after tAnswers
   put "add 1 to last item of # = 3 4,5/6/71 8,3" & return after tAnswers
   put "add 1 to item 5 of # = 3 4,5/6/71 8,2,,1" & return after tAnswers
   put "add 1 to line 5 of # = 3 4,5/6/71 8,2//1" & return after tAnswers
   put "add 1 to byte 5 of # = 3 4,6/6/71 8,2" & return after tAnswers
   put "add 1 to middle line of # = 3 4,5/7/71 8,2" & return after tAnswers
   put "add 1 to token 2 of line 3 of # = 3 4,5/6/71 9,2" & return after tAnswers
   put "add 1 to # = error 9" & return after tAnswers
   put "subtract 2 from word 1 of # = 1 4,5/6/71 8,2" & return after tAnswers
   put "subtract 2 from item 2 of line 1 of # = 3 4,3/6/71 8,2" & return after tAnswers
   put "subtract 2 from char 3 of # = 3 2,5/6/71 8,2" & return after tAnswers
   put "subtract 2 from last item of # = 3 4,5/6/71 8,0" & return after tAnswers
   put "subtract 2 from item 5 of # = 3 4,5/6/71 8,2,,-2" & return after tAnswers
   put "subtract 2 from line 5 of # = 3 4,5/6/71 8,2//-2" & return after tAnswers
   put "subtract 2 from byte 5 of # = 3 4,3/6/71 8,2" & return after tAnswers
   put "subtract 2 from middle line of # = 3 4,5/4/71 8,2" & return after tAnswers
   put "subtract 2 from token 2 of line 3 of # = 3 4,5/6/71 6,2" & return after tAnswers
   put "subtract 2 from # = error 578" & return after tAnswers
   put "multiply word 1 of # by 3 = 9 4,5/6/71 8,2" & return after tAnswers
   put "multiply item 2 of line 1 of # by 3 = 3 4,15/6/71 8,2" & return after tAnswers
   put "multiply char 3 of # by 3 = 3 12,5/6/71 8,2" & return after tAnswers
   put "multiply last item of # by 3 = 3 4,5/6/71 8,6" & return after tAnswers
   put "multiply item 5 of # by 3 = 3 4,5/6/71 8,2,,0" & return after tAnswers
   put "multiply line 5 of # by 3 = 3 4,5/6/71 8,2//0" & return after tAnswers
   put "multiply byte 5 of # by 3 = 3 4,15/6/71 8,2" & return after tAnswers
   put "multiply middle line of # by 3 = 3 4,5/18/71 8,2" & return after tAnswers
   put "multiply token 2 of line 3 of # by 3 = 3 4,5/6/71 24,2" & return after tAnswers
   put "multiply # by 3 = error 333" & return after tAnswers
   put "divide word 1 of # by 2 = 1.5 4,5/6/71 8,2" & return after tAnswers
   put "divide item 2 of line 1 of # by 2 = 3 4,2.5/6/71 8,2" & return after tAnswers
   put "divide char 3 of # by 2 = 3 2,5/6/71 8,2" & return after tAnswers
   put "divide last item of # by 2 = 3 4,5/6/71 8,1" & return after tAnswers
   put "divide item 5 of # by 2 = 3 4,5/6/71 8,2,,0" & return after tAnswers
   put "divide line 5 of # by 2 = 3 4,5/6/71 8,2//0" & return after tAnswers
   put "divide byte 5 of # by 2 = 3 4,2.5/6/71 8,2" & return after tAnswers
   put "divide middle line of # by 2 = 3 4,5/3/71 8,2" & return after tAnswers
   put "divide token 2 of line 3 of # by 2 = 3 4,5/6/71 4,2" & return after tAnswers
   put "divide # by 2 = error 148" & return after tAnswers
   put "put 'Q' into word 1 of # = Q 4,5/6/71 8,2" & return after tAnswers
   put "put 'Q' into item 2 of line 1 of # = 3 4,Q/6/71 8,2" & return after tAnswers
   put "put 'Q' into char 3 of # = 3 Q,5/6/71 8,2" & return after tAnswers
   put "put 'Q' into last item of # = 3 4,5/6/71 8,Q" & return after tAnswers
   put "put 'Q' into item 5 of # = 3 4,5/6/71 8,2,,Q" & return after tAnswers
   put "put 'Q' into line 5 of # = 3 4,5/6/71 8,2//Q" & return after tAnswers
   put "put 'Q' into byte 5 of # = 3 4,Q/6/71 8,2" & return after tAnswers
   put "put 'Q' into middle line of # = 3 4,5/Q/71 8,2" & return after tAnswers
   put "put 'Q' into token 2 of line 3 of # = 3 4,5/6/71 Q,2" & return after tAnswers
   put "put 'Q' into # = Q" & return after tAnswers
   put "put 'Q' before word 1 of # = Q3 4,5/6/71 8,2" & return after tAnswers
   put "put 'Q' before item 2 of line 1 of # = 3 4,Q5/6/71 8,2" & return after tAnswers
   put "put 'Q' before char 3 of # = 3 Q4,5/6/71 8,2" & return after tAnswers
   put "put 'Q' before last item of # = 3 4,5/6/71 8,Q2" & return after tAnswers
   put "put 'Q' before item 5 of # = 3 4,5/6/71 8,2,,Q" & return after tAnswers
   put "put 'Q' before line 5 of # = 3 4,5/6/71 8,2//Q" & return after tAnswers
   put "put 'Q' before byte 5 of # = 3 4,Q5/6/71 8,2" & return after tAnswers
   put "put 'Q' before middle line of # = 3 4,5/Q6/71 8,2" & return after tAnswers
   put "put 'Q' before token 2 of line 3 of # = 3 4,5/6/71 Q8,2" & return after tAnswers
   put "put 'Q' before # = Q3 4,5/6/71 8,2" & return after tAnswers
   put "put 'Q' after word 1 of # = 3Q 4,5/6/71 8,2" & return after tAnswers
   put "put 'Q' after item 2 of line 1 of # = 3 4,5Q/6/71 8,2" & return after tAnswers
   put "put 'Q' after char 3 of # = 3 4Q,5/6/71 8,2" & return after tAnswers
   put "put 'Q' after last item of # = 3 4,5/6/71 8,2Q" & return after tAnswers
   put "put 'Q' after item 5 of # = 3 4,5/6/71 8,2,,Q" & return after tAnswers
   put "put 'Q' after line 5 of # = 3 4,5/6/71 8,2//Q" & return after tAnswers
   put "put 'Q' after byte 5 of # = 3 4,5Q/6/71 8,2" & return after tAnswers
   put "put 'Q' after middle line of # = 3 4,5/6Q/71 8,2" & return after tAnswers
   put "put 'Q' after token 2 of line 3 of # = 3 4,5/6/71 8Q,2" & return after tAnswers
   put "put 'Q' after # = 3 4,5/6/71 8,2Q" & return after tAnswers
   put "replace '1' with 'QQ' in word 1 of # = 3 4,5/6/71 8,2" & return after tAnswers
   put "replace '1' with 'QQ' in item 2 of line 1 of # = 3 4,5/6/71 8,2" & return after tAnswers
   put "replace '1' with 'QQ' in char 3 of # = 3 4,5/6/71 8,2" & return after tAnswers
   put "replace '1' with 'QQ' in last item of # = 3 4,5/6/71 8,2" & return after tAnswers
   put "replace '1' with 'QQ' in item 5 of # = 3 4,5/6/71 8,2,," & return after tAnswers
   put "replace '1' with 'QQ' in line 5 of # = 3 4,5/6/71 8,2//" & return after tAnswers
   put "replace '1' with 'QQ' in byte 5 of # = 3 4,5/6/71 8,2" & return after tAnswers
   put "replace '1' with 'QQ' in middle line of # = 3 4,5/6/71 8,2" & return after tAnswers
   put "replace '1' with 'QQ' in token 2 of line 3 of # = 3 4,5/6/71 8,2" & return after tAnswers
   put "replace '1' with 'QQ' in # = 3 4,5/6/7QQ 8,2" & return after tAnswers
   put "filter lines of word 1 of # with '*1*' =  4,5/6/71 8,2" & return after tAnswers
   put "filter lines of item 2 of line 1 of # with '*1*' = 3 4,/6/71 8,2" & return after tAnswers
   put "filter lines of char 3 of # with '*1*' = 3 ,5/6/71 8,2" & return after tAnswers
   put "filter lines of last item of # with '*1*' = 3 4,5/6/71 8," & return after tAnswers
   put "filter lines of item 5 of # with '*1*' = 3 4,5/6/71 8,2,," & return after tAnswers
   put "filter lines of line 5 of # with '*1*' = 3 4,5/6/71 8,2//" & return after tAnswers
   put "filter lines of byte 5 of # with '*1*' = 3 4,/6/71 8,2" & return after tAnswers
   put "filter lines of middle line of # with '*1*' = 3 4,5//71 8,2" & return after tAnswers
   put "filter lines of token 2 of line 3 of # with '*1*' = 3 4,5/6/71 ,2" & return after tAnswers
   put "filter lines of # with '*1*' = 71 8,2" & return after tAnswers
   put "filter items of word 1 of # where each > 3 =  4,5/6/71 8,2" & return after tAnswers
   put "filter items of item 2 of line 1 of # where each > 3 = 3 4,5/6/71 8,2" & return after tAnswers
   put "filter items of char 3 of # where each > 3 = 3 4,5/6/71 8,2" & return after tAnswers
   put "filter items of last item of # where each > 3 = 3 4,5/6/71 8," & return after tAnswers
   put "filter items of item 5 of # where each > 3 = 3 4,5/6/71 8,2,," & return after tAnswers
   put "filter items of line 5 of # where each > 3 = 3 4,5/6/71 8,2//" & return after tAnswers
   put "filter items of byte 5 of # where each > 3 = 3 4,5/6/71 8,2" & return after tAnswers
   put "filter items of middle line of # where each > 3 = 3 4,5/6/71 8,2" & return after tAnswers
   put "filter items of token 2 of line 3 of # where each > 3 = 3 4,5/6/71 8,2" & return after tAnswers
   put "filter items of # where each > 3 = 3 4,5/6/71 8" & return after tAnswers
   put "sort items of word 1 of # descending = 3 4,5/6/71 8,2" & return after tAnswers
   put "sort items of item 2 of line 1 of # descending = 3 4,5/6/71 8,2" & return after tAnswers
   put "sort items of char 3 of # descending = 3 4,5/6/71 8,2" & return after tAnswers
   put "sort items of last item of # descending = 3 4,5/6/71 8,2" & return after tAnswers
   put "sort items of item 5 of # descending = 3 4,5/6/71 8,2,," & return after tAnswers
   put "sort items of line 5 of # descending = 3 4,5/6/71 8,2//" & return after tAnswers
   put "sort items of byte 5 of # descending = 3 4,5/6/71 8,2" & return after tAnswers
   put "sort items of middle line of # descending = 3 4,5/6/71 8,2" & return after tAnswers
   put "sort items of token 2 of line 3 of # descending = 3 4,5/6/71 8,2" & return after tAnswers
   put "sort items of # descending = 5/6/71 8,3 4,2" & return after tAnswers
   put "sort lines of word 1 of # by last char of each = 3 4,5/6/71 8,2" & return after tAnswers
   put "sort lines of item 2 of line 1 of # by last char of each = 3 4,5/6/71 8,2" & return after tAnswers
   put "sort lines of char 3 of # by last char of each = 3 4,5/6/71 8,2" & return after tAnswers
   put "sort lines of last item of # by last char of each = 3 4,5/6/71 8,2" & return after tAnswers
   put "sort lines of item 5 of # by last char of each = 3 4,5/6/71 8,2,," & return after tAnswers
   put "sort lines of line 5 of # by last char of each = 3 4,5/6/71 8,2//" & return after tAnswers
   put "sort lines of byte 5 of # by last char of each = 3 4,5/6/71 8,2" & return after tAnswers
   put "sort lines of middle line of # by last char of each = 3 4,5/6/71 8,2" & return after tAnswers
   put "sort lines of token 2 of line 3 of # by last char of each = 3 4,5/6/71 8,2" & return after tAnswers
   put "sort lines of # by last char of each = 71 8,2/3 4,5/6" & return after tAnswers
   put "delete word 1 of # = 4,5/6/71 8,2" & return after tAnswers
   put "delete item 2 of line 1 of # = 3 4/6/71 8,2" & return after tAnswers
   put "delete char 3 of # = 3 ,5/6/71 8,2" & return after tAnswers
   put "delete last item of # = 3 4,5/6/71 8" & return after tAnswers
   put "delete item 5 of # = 3 4,5/6/71 8,2" & return after tAnswers
   put "delete line 5 of # = 3 4,5/6/71 8,2" & return after tAnswers
   put "delete byte 5 of # = 3 4,/6/71 8,2" & return after tAnswers
   put "delete middle line of # = 3 4,5/71 8,2" & return after tAnswers
   put "delete token 2 of line 3 of # = 3 4,5/6/71 ,2" & return after tAnswers
   replace "'" with quote in tAnswers
   return tAnswers
end _Answers

private function _Answer pStatement, pContainer
   local tText, tArray, tUrl, tError, tGot
   put "3 4,5" & return & "6" & return & "71 8,2" into tText
   put tText into tArray["k"]
   put "file:" & sTemp into tUrl
   switch word 1 of pContainer
      case "url"
         put tText into url tUrl
         break
      case "field"
      case "button"
         set the text of control 1 to tText
         do "set the text of" && pContainer && "to tText"
         break
   end switch
   try
      do replaceText(pStatement, "#", pContainer)
   catch tError
   end try
   if tError is not empty then return "error" && item 1 of line 1 of tError
   do "put" && pContainer && "into tGot"
   replace return with "/" in tGot
   return tGot
end _Answer

on TestOtherPlacesAreAsBefore
   local tWrong, tLine, tContainer, tStatement, tExpected, tGot, tAt
   _Fill
   repeat for each line tLine in _Answers()
      put offset(" = ", tLine) into tAt
      put char 1 to tAt - 1 of tLine into tStatement
      put char tAt + 3 to -1 of tLine into tExpected
      repeat for each item tContainer in "tText,tArray['k'],field 'one',button 'menu',url tUrl"
         if tStatement begins with "sort" and tContainer begins with "field" then next repeat
         if tStatement begins with "delete" and tContainer begins with "url" then next repeat
         put _Answer(tStatement, replaceText(tContainer, "'", quote)) into tGot
         if tGot is not tExpected then put tStatement && "of" && tContainer & ":" && tGot & return after tWrong
      end repeat
   end repeat
   TestAssertIs "other places are as before", tWrong, empty
end TestOtherPlacesAreAsBefore
