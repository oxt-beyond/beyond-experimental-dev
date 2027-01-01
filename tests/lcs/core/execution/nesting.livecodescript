script "CoreExecutionNesting"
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

-- Rows of very many operators, and things that are very deep in each other. Each took a
-- part of the stack, so a text or an array that a script makes could need more of it than
-- there is, and that ended the engine. The operators of a row are worked out one after
-- the other now, and so do arrays go. What has to wait for what is inside it (parentheses,
-- functions, "if" in "if") can be as deep as there is room for, and is an error then.

local sCalls

-- pCount times pText
private function _Row pText, pCount
   local tRow, tLength
   put pText into tRow
   put pCount * the number of chars of pText into tLength
   repeat while the number of chars of tRow < tLength
      put tRow after tRow
   end repeat
   return char 1 to tLength of tRow
end _Row

function nestingCall pValue
   put pValue & comma after sCalls
   return pValue
end nestingCall

----------------------------------------------------------------
-- Rows of operators
----------------------------------------------------------------

-- pFirst with 600 times the operator and pNext after it is the same as one after the other
private command _CheckRow pOperator, pFirst, pNext
   local tRow, tValue
   put value(pFirst & _Row(space & pOperator && pNext, 600)) into tRow
   put value(pFirst) into tValue
   repeat 600 times
      put value("tValue" && pOperator && pNext) into tValue
   end repeat
   set the caseSensitive to true
   TestAssert "a row of" && pOperator, tRow is tValue and tRow is not empty
   if tRow is not tValue then
      TestDiagnostic char 1 to 100 of tRow & ", not" && char 1 to 100 of tValue
   end if
end _CheckRow

on TestRowsOfNumbers
   _CheckRow "+", 0, 1
   _CheckRow "-", 1000, 3
   _CheckRow "*", 1, 1.01
   _CheckRow "/", "1e100", 1.5
   _CheckRow "div", "1e90", 1.3
   _CheckRow "mod", "1e6", 997
   _CheckRow "wrap", "1e6", 997
   _CheckRow "bitAnd", 4294967295, 65535
   _CheckRow "bitOr", 1, 2
   _CheckRow "bitXor", 5, 3
end TestRowsOfNumbers

on TestRowsOfTexts
   _CheckRow "&", 1, quote & "ab" & quote
   _CheckRow "&&", 1, quote & "ab" & quote
   _CheckRow comma, 1, quote & "ab" & quote
   _CheckRow "contains", "true", quote & quote
   _CheckRow "is in", "true", "false"
   _CheckRow "is not in", "true", "false"
   _CheckRow "begins with", "true", quote & "t" & quote
   _CheckRow "ends with", "true", quote & "e" & quote
end TestRowsOfTexts

on TestRowsOfTruths
   _CheckRow "and", "true", "true"
   _CheckRow "or", "false", "false"
   _CheckRow "=", 1, 1
   _CheckRow "<>", 1, 1
   _CheckRow "<", 1, 2
   _CheckRow ">", 1, 2
   _CheckRow "<=", 1, 0
   _CheckRow ">=", 1, 0
   _CheckRow "is", 2, "true"
   _CheckRow "is not", 2, "true"
end TestRowsOfTruths

on TestRowsOfOneSide
   TestAssert "not, 600 times", value(_Row("not ", 600) & "true") is true
   TestAssert "not, 601 times", value(_Row("not ", 601) & "true") is false
   TestAssert "minus, 600 times", value(_Row("-(", 600) & "7" & _Row(")", 600)) is 7
   TestAssert "minus, 601 times", value(_Row("-(", 601) & "7" & _Row(")", 601)) is -7
   TestAssert "bitNot, 601 times", value(_Row("bitNot ", 601) & "7") is bitNot 7
   TestAssert "is a boolean, 600 times", value("1" & _Row(" is a boolean", 600)) is true
   TestAssert "is not a boolean, 600 times", value("1" & _Row(" is not a boolean", 600)) is false
   TestAssert "not there is", value(_Row("not ", 601) & "there is a card 1 of me") is not (there is a card 1 of me)
   TestAssert "not there is a file", value(_Row("not ", 601) & "there is a file" && quote & "/no/such" & quote) is true
end TestRowsOfOneSide

-- What a row is made of has rows, parentheses, functions and other operators in it
on TestRowsOfDifferentOperators
   local tRow, tValue, tTerm, tOperator, tA, tB, tC
   set the randomSeed to 1226
   repeat 20 times
      put 0 into tRow
      put 0 into tValue
      repeat 400 times
         put random(100) into tA
         put random(100) into tB
         put random(100) into tC
         put any item of "+,-" into tOperator
         switch random(8)
            case 1
               put tA && "*" && tB && "mod" && tC into tTerm
               break
            case 2
               put "(" & tA && "-" && tB & ")" && "*" && tC into tTerm
               break
            case 3
               put "- " & tA && "div" && tB into tTerm
               break
            case 4
               put "abs(" & tA && "-" && tB && "*" && tC & ")" into tTerm
               break
            case 5
               put tA && "/" && tB && "/" && tC into tTerm
               break
            case 6
               put "2 ^ 3 ^" && tA mod 3 into tTerm
               break
            case 7
               put "item 2 of (" & tA & "," && tB && "+" && tC & ")" into tTerm
               break
            default
               put tA into tTerm
         end switch
         put space & tOperator && tTerm after tRow
         put value("tValue" && tOperator && tTerm) into tValue
      end repeat
      if value(tRow) is not tValue then
         exit repeat
      end if
      put empty into tRow
   end repeat
   TestAssert "rows of different operators", tRow is empty
   if tRow is not empty then
      TestDiagnostic value(tRow) && "is not" && tValue && "for" && char 1 to 200 of tRow
   end if
end TestRowsOfDifferentOperators

on TestRowsInRows
   local tRow
   put _Row(" + 1", 600) into tRow
   TestAssert "on the right", value("1 + 2 * (0" & tRow & ") - 1") is 1200
   TestAssert "on both sides", value("(0" & tRow & ") * (0" & tRow & ")") is 360000
   TestAssert "in a comparison", value("0" & tRow && "= 600 and 599 < 0" & tRow) is true
   TestAssert "in a function", value("max(1, 0" & tRow & ", 2)") is 600
   TestAssert "in an index", value("item 0" & tRow && "- 598 of" && quote & "a,b,c" & quote) is "b"
   TestAssert "a row of rows", value("0" & _Row(" + (0" & tRow & ")", 300)) is 180000
end TestRowsInRows

on TestTheOrderInRows
   local tRow, tOrder, i
   put empty into sCalls
   put "nestingCall(0)" into tRow
   put "0," into tOrder
   repeat with i = 1 to 400
      put " + nestingCall(" & i & ")" after tRow
      put i & comma after tOrder
   end repeat
   TestAssert "the sum of all", value(tRow) is 80200
   TestAssert "one after the other", sCalls is tOrder

   -- What does not matter any more is not asked for
   put empty into sCalls
   TestAssert "true and false", value("true" & _Row(" and nestingCall(true)", 300) & _Row(" and nestingCall(false)", 300)) is false
   TestAssert "stops at the first false", sCalls is _Row("true,", 300) & "false,"
   put empty into sCalls
   TestAssert "false or true", value("false" & _Row(" or nestingCall(false)", 300) & _Row(" or nestingCall(true)", 300)) is true
   TestAssert "stops at the first true", sCalls is _Row("false,", 300) & "true,"
end TestTheOrderInRows

-- The error of an operator, and then one of each that waits for it
private function _ErrorOf pExpression
   local tError
   try
      get value(pExpression)
      put "no error" && it into tError
   catch tError
   end try
   return tError
end _ErrorOf

on TestAnErrorInARow
   local tShort, tLong, tLine, tSame, tLines
   put _ErrorOf("1 + 2 + nestingNone(1)" & _Row(" + 1", 100)) into tShort
   put _ErrorOf("1 + 2 + nestingNone(1)" & _Row(" + 1", 700)) into tLong
   put the number of lines of tShort into tLines
   TestAssert "an error for each operator after it", the number of lines of tLong is tLines + 600

   put true into tSame
   repeat with tLine = 1 to 101
      if line tLine of tLong is not line tLine of tShort then
         put false into tSame
      end if
   end repeat
   TestAssert "the same errors", tSame
   TestAssert "of one kind", line 100 of tLong is line 650 of tLong

   put empty into sCalls
   put _ErrorOf("1 + nestingNone(1)" & _Row(" + nestingCall(1)", 600)) into tLong
   TestAssert "nothing more is called", sCalls is empty and tLong is not "no error"
end TestAnErrorInARow

-- A function in the row works out the same row, before it is through
on TestARowInItself
   local tScript, tValue
   put "function nestingAgain pNumber" & return & \
         "   if pNumber is 0 then return 0" & return & \
         "   return pNumber" & _Row(" + 1", 400) && "+ nestingAgain(pNumber - 1) * 2" & _Row(" + 1", 200) & return & \
         "end nestingAgain" into tScript
   create invisible stack "NestingRow"
   set the script of stack "NestingRow" to tScript
   dispatch function "nestingAgain" to stack "NestingRow" with 1
   put the result into tValue
   TestAssert "once", tValue is 601
   dispatch function "nestingAgain" to stack "NestingRow" with 2
   TestAssert "twice", the result is 602 + 601 * 2
   dispatch function "nestingAgain" to stack "NestingRow" with 3
   TestAssert "three times", the result is 603 + 2 * (602 + 601 * 2)
   dispatch function "nestingAgain" to stack "NestingRow" with 1
   TestAssert "once more", the result is 601
   delete stack "NestingRow"
end TestARowInItself

on TestAVariableThatARowChanges
   local tNumber
   put 1 into tNumber
   do "put tNumber" & _Row(" + tNumber", 599) && "into tNumber"
   TestAssert "a number", tNumber is 600
   do "put tNumber" & _Row(" & tNumber", 599) && "into tNumber"
   TestAssert "a text", tNumber is _Row("600", 600)
   put 3 into tNumber
   do "add 0" & _Row(" + tNumber", 600) && "to tNumber"
   TestAssert "added to", tNumber is 1803
end TestAVariableThatARowChanges

on TestVeryLongRows
   TestAssert "a sum", value("0" & _Row("+1", 100000)) is 100000
   TestAssert "a difference", value("100000" & _Row("-1", 100000)) is 0
   TestAssert "truths", value("true" & _Row(" and true", 100000)) is true
   TestAssert "not", value(_Row("not ", 100001) & "true") is false
   TestAssert "minus", value(_Row("-(", 100001) & "1" & _Row(")", 100001)) is -1
   TestAssert "parentheses", value(_Row("(", 100000) & "1" & _Row(")", 100000)) is 1
end TestVeryLongRows

-- The sum of a list, as many scripts work it out
-- A constant is worked out while its script is read
on TestVeryLongRowsInConstants
   local tValue
   do "constant kSum = 1" & _Row("+1", 100000) & return & "put kSum into tValue"
   TestAssert "a sum", tValue is 100001
   do "constant kMinus =" && _Row("-(", 100001) & "1" & _Row(")", 100001) & return & \
         "put kMinus into tValue"
   TestAssert "minus", tValue is -1
   do "constant kSame =" && _Row("(", 100000) & "1" & _Row(")", 100000) & return & \
         "put kSame into tValue"
   TestAssert "parentheses", tValue is 1
end TestVeryLongRowsInConstants

on TestTheSumOfALongList
   local tList, tSum, i
   repeat with i = 1 to 50000
      put i & return after tList
   end repeat
   delete the last char of tList
   replace return with "+" in tList
   TestAssert "the sum", value(tList) is 1250025000
end TestTheSumOfALongList

----------------------------------------------------------------
-- What has to wait for what is inside it
----------------------------------------------------------------

-- pCount times pOpen, pMiddle, and pCount times pClose have pValue as their value
private command _CheckNested pWhat, pOpen, pMiddle, pClose, pValue
   local tValue
   put value(_Row(pOpen, 500) & pMiddle & _Row(pClose, 500)) into tValue
   TestAssert pWhat & ", 500 times", tValue is pValue

   -- Very often: there is a value, or an error, and the engine goes on
   try
      put value(_Row(pOpen, 100000) & pMiddle & _Row(pClose, 100000)) into tValue
      put "a value" into tValue
   catch tValue
      if tValue is not empty then
         put "an error" into tValue
      end if
   end try
   TestAssert pWhat & ", very often", tValue is among the items of "a value,an error"
   TestAssert pWhat & ", and once more", value(pOpen & pMiddle & pClose) is not empty
end _CheckNested

on TestExpressionsInExpressions
   _CheckNested "a sum in parentheses", "1+(", 1, ")", 501
   _CheckNested "a function", "abs(", -1, ")", 1
   _CheckNested "the function of", "the abs of ", -1, empty, 1
   _CheckNested "a function with more parameters", "max(1,", 3, ")", 3
   _CheckNested "powers", "1^", 1, empty, 1
   _CheckNested "a part of a part", "char 1 of (", quote & "abc" & quote, ")", "a"
   _CheckNested "a part whose number has a part", "char (", 2, ") of 1234", 2
   _CheckNested "is a number", "(", 1, " is a number)", false
end TestExpressionsInExpressions

on TestObjectsInObjects
   local tValue
   create invisible stack "NestingObjects"
   set the defaultStack to "NestingObjects"
   create group "one"
   create button "two" in group "one"
   put value("the short name of the owner of the owner of button 1 of group 1 of stack " & quote & "NestingObjects" & quote) into tValue
   TestAssert "the owner of the owner", tValue is the short name of card 1 of stack "NestingObjects"
   repeat for each item tCount in "10,1000,40000,100000"
      try
         get value("the short name of" & _Row(" the owner of", tCount) && "button 1 of group 1 of stack " & quote & "NestingObjects" & quote)
         put "a value" into tValue
      catch tValue
         put line 1 of tValue into tValue
      end try
      TestAssert "there are not so many:" && tCount, tValue is not "a value" and tValue is not empty
   end repeat
   delete stack "NestingObjects"
end TestObjectsInObjects

on TestIndexesInIndexes
   local tArray, tValue
   put 1 into tArray[1]
   do "put" && _Row("tArray[", 500) & 1 & _Row("]", 500) && "into tValue"
   TestAssert "an index in an index, 500 times", tValue is 1
   put empty into tValue
   try
      do "put" && _Row("tArray[", 100000) & 1 & _Row("]", 100000) && "into tValue"
   catch tValue
   end try
   TestAssert "an index in an index, very often", tValue is not empty
end TestIndexesInIndexes

private command _CheckStatements pWhat, pOpen, pMiddle, pClose
   local tDone
   put 0 into tDone
   do _Row(pOpen & return, 500) & pMiddle & return & _Row(pClose & return, 500)
   TestAssert pWhat & ", 500 times", tDone is 1

   repeat for each item tCount in "25000,35000,45000,60000,100000"
      put 0 into tDone
      try
         do _Row(pOpen & return, tCount) & pMiddle & return & _Row(pClose & return, tCount)
      catch tDone
      end try
      -- (a "catch" takes an error away)
      TestAssert pWhat & "," && tCount && "times", tDone is not empty
   end repeat

   put 0 into tDone
   do pOpen & return & pMiddle & return & pClose
   TestAssert pWhat & ", and once more", tDone is 1
end _CheckStatements

on TestStatementsInStatements
   _CheckStatements "if", "if true then", "add 1 to tDone", "end if"
   _CheckStatements "else", "if false then" & return & "beep" & return & "else", "add 1 to tDone", "end if"
   _CheckStatements "else if", "if false then" & return & "beep" & return & "else if true then", "add 1 to tDone", "end if"
   _CheckStatements "repeat", "repeat 1 times", "add 1 to tDone", "end repeat"
   _CheckStatements "repeat for", "repeat for each item tItem in 1", "add 1 to tDone", "end repeat"
   _CheckStatements "repeat with", "repeat with tNumber = 1 to 1", "add 1 to tDone", "end repeat"
   _CheckStatements "switch", "switch 1" & return & "case 1", "add 1 to tDone", "end switch"
   _CheckStatements "try", "try", "add 1 to tDone", "catch tError" & return & "end try"
end TestStatementsInStatements

on TestARowOfElseIf
   local tDone, tCount
   -- (a page has a smaller stack)
   if the platform is "HTML5" then
      put 1000 into tCount
   else
      put 5000 into tCount
   end if
   put 0 into tDone
   do "if false then" & return & "beep" & return & _Row("else if false then" & return & "beep" & return, tCount) & \
         "else" & return & "add 1 to tDone" & return & "end if"
   TestAssert "else if," && tCount && "times", tDone is 1
   put 0 into tDone
   try
      do "if false then" & return & "beep" & return & _Row("else if false then" & return & "beep" & return, 100000) & \
            "else" & return & "add 1 to tDone" & return & "end if"
   catch tDone
   end try
   TestAssert "else if, 100000 times", tDone is not 0 and tDone is not empty
end TestARowOfElseIf

-- From what each engine can do to what none can, in small steps: to read something in
-- itself, to work it out and to let it go do not take the same of the stack, and each has to
-- stop in time.
private command _CheckEveryDepth pWhat, pBefore, pOpen, pMiddle, pClose, pAfter
   local tCount, tLast, tFound, tErrors, tFirstError, tWrong
   if the platform is among the items of "HTML5,android,iphone" then
      put 500 into tCount
      put 12000 into tLast
   else
      put 4000 into tCount
      put 90000 into tLast
   end if
   do pBefore & _Row(pOpen, 100) & pMiddle & _Row(pClose, 100) & pAfter
   TestAssertIs pWhat & ", 100 times", tFound, 1
   put 0 into tErrors
   repeat while tCount < tLast
      put empty into tFound
      try
         do pBefore & _Row(pOpen, tCount) & pMiddle & _Row(pClose, tCount) & pAfter
         -- (a "try" takes the error of what is in it away)
         if tFound is not 1 and not (pWhat is "try" and tFound is empty) then
            put tCount & ":" && char 1 to 80 of tFound & return after tWrong
         end if
      catch tFound
         if tErrors is 0 then
            put tCount & ":" && char 1 to 60 of line 1 of tFound into tFirstError
         end if
         add 1 to tErrors
      end try
      put trunc(tCount * 1.15) into tCount
   end repeat
   TestAssertIs pWhat && "is right where there is room for it", tWrong, empty
   TestDiagnostic pWhat & ":" && tErrors && "errors, the first with" && tFirstError
end _CheckEveryDepth

on TestEveryDepthOfExpressions
   _CheckEveryDepth "a function", "put ", "abs(", 1, ")", " into tFound"
   _CheckEveryDepth "the function of", "put ", "the abs of ", 1, empty, " into tFound"
   _CheckEveryDepth "a function with more parameters", "put ", "max(1,", 1, ")", " into tFound"
   _CheckEveryDepth "a function of a list", "put ", "median(", 1, ")", " into tFound"
   _CheckEveryDepth "a function of a text", "put ", "format(", 1, ")", " into tFound"
   _CheckEveryDepth "a function of texts", "put ", "offset(1,", 1, ")", " into tFound"
   _CheckEveryDepth "a function of an object", "put the number of lines of ", \
         "value(" & quote & "me" & quote & ",", "me", ")", " into tFound"
   _CheckEveryDepth "a function of a script", "put ", "nestingValue(", 1, ")", " into tFound"
   _CheckEveryDepth "a function of a script with more parameters", "put ", "nestingValue(1,2,", 1, ")", " into tFound"
   _CheckEveryDepth "a sum in parentheses", "put (", "0+(", 1, ")", ") into tFound"
   _CheckEveryDepth "powers", "put ", "1^", 1, empty, " into tFound"
   _CheckEveryDepth "a part whose number has a part", "put ", "char (", 1, ") of 1111", " into tFound"
   _CheckEveryDepth "an array in an array", "put the number of elements of ", "[", empty, "]", " into tFound"
   _CheckEveryDepth "an index in an index", "put 1 into tArray[1]" & return & "put ", \
         "tArray[", 1, "]", " into tFound"
end TestEveryDepthOfExpressions

-- (1 is no object, so each of these is an error, whether there is room for it or not)
private command _CheckEveryDepthOfAnError pWhat, pOpen, pClose
   local tCount, tFound, tTimes
   if the platform is among the items of "HTML5,android,iphone" then
      put 500 into tCount
   else
      put 4000 into tCount
   end if
   put 0 into tTimes
   repeat 23 times
      put empty into tFound
      try
         do "get" && _Row(pOpen, tCount) & 1 & _Row(pClose, tCount)
      catch tFound
         add 1 to tTimes
      end try
      put trunc(tCount * 1.15) into tCount
   end repeat
   TestAssertIs pWhat && "is an error at every depth", tTimes, 23
end _CheckEveryDepthOfAnError

on TestEveryDepthOfNoObjects
   _CheckEveryDepthOfAnError "intersect", "intersect(", ",1)"
   _CheckEveryDepthOfAnError "within", "within(", ",1)"
   _CheckEveryDepthOfAnError "value", "value(1,", ")"
   _CheckEveryDepthOfAnError "measureText", "measureText(1,", ")"
   _CheckEveryDepthOfAnError "textHeightSum", "textHeightSum(", ")"
   _CheckEveryDepthOfAnError "selectedLoc", "selectedLoc(", ")"
   _CheckEveryDepthOfAnError "a property", "the name of (", ")"
end TestEveryDepthOfNoObjects

on TestEveryDepthOfStatements
   local tMiddle
   put "put 1 into tFound" & return into tMiddle
   _CheckEveryDepth "if", empty, "if true then" & return, tMiddle, "end if" & return, empty
   _CheckEveryDepth "if in a line", empty, "if true then ", tMiddle, empty, empty
   _CheckEveryDepth "else", empty, "if false then" & return & "beep" & return & "else" & return, tMiddle, "end if" & return, empty
   _CheckEveryDepth "else if in a row", "if false then" & return & "beep" & return, \
         "else if false then" & return & "beep" & return, "else" & return & tMiddle, empty, "end if"
   _CheckEveryDepth "repeat", empty, "repeat 1 times" & return, tMiddle, "end repeat" & return, empty
   _CheckEveryDepth "repeat for each", empty, "repeat for each item tItem in 1" & return, tMiddle, "end repeat" & return, empty
   _CheckEveryDepth "repeat with", empty, "repeat with tNumber = 1 to 1" & return, tMiddle, "end repeat" & return, empty
   _CheckEveryDepth "switch", empty, "switch 1" & return & "case 1" & return, tMiddle, "end switch" & return, empty
   _CheckEveryDepth "try", empty, "try" & return, tMiddle, "end try" & return, empty
end TestEveryDepthOfStatements

-- A handler is read where there is room, and then it is called by so many others that there is
-- less of it: what was read can be too much to run there.
private command _CheckWithLessRoom pWhat, pBefore, pOpen, pMiddle, pClose, pAfter
   local tCount, tMost, tFound, tErrors, tWrong
   -- (as often as it can be read, which is not the same in each engine)
   put 9000 into tCount
   repeat until _CanBeRead(pBefore & _Row(pOpen, tCount) & pMiddle & _Row(pClose, tCount) & pAfter)
      put tCount div 2 into tCount
   end repeat
   dispatch function "nestingMost" to stack "NestingLessRoom"
   put the result into tMost
   put 0 into tErrors
   repeat for each item tPart in "0,0.5,0.8,0.9,0.95,0.98,0.99"
      try
         dispatch function "nestingDown" to stack "NestingLessRoom" with trunc(tMost * tPart)
         if the result is not 1 then
            put tPart & ":" && char 1 to 80 of the result & return after tWrong
         end if
      catch tFound
         add 1 to tErrors
         if tPart is 0 then
            put tPart & ":" && line 1 of tFound & return after tWrong
         end if
      end try
   end repeat
   TestAssertIs pWhat && "is right, or an error, with less room", tWrong, empty
   TestDiagnostic pWhat & ":" && tCount && "in each other," && tErrors && "errors, up to" && tMost && "handlers deep"
end _CheckWithLessRoom

private function _CanBeRead pStatements
   set the script of stack "NestingLessRoom" to "local sCalls" & return & \
         "function nestingDown pHandlers" & return & \
         "   local tFound, tArray" & return & \
         "   add 1 to sCalls" & return & \
         "   if pHandlers > 0 then return nestingDown(pHandlers - 1)" & return & \
         pStatements & return & \
         "   return tFound" & return & \
         "end nestingDown" & return & \
         "function nestingMost" & return & \
         "   put 0 into sCalls" & return & \
         "   try" & return & \
         "      get nestingDown(1000000)" & return & \
         "   end try" & return & \
         "   return sCalls" & return & \
         "end nestingMost" & return & \
         "function nestingValue pValue" & return & \
         "   return pValue" & return & \
         "end nestingValue"
   return the result is empty
end _CanBeRead

on TestExpressionsWithLessRoom
   local tLimit
   if the platform is among the items of "HTML5,android,iphone" then
      throw "SKIP a page and a phone have a smaller stack than the recursionLimit here"
   end if
   put the recursionLimit into tLimit
   create invisible stack "NestingLessRoom"
   set the recursionLimit to 7500000
   _CheckWithLessRoom "a function", "put ", "abs(", 1, ")", " into tFound"
   _CheckWithLessRoom "the function of", "put ", "the abs of ", 1, empty, " into tFound"
   _CheckWithLessRoom "a function with more parameters", "put ", "max(1,", 1, ")", " into tFound"
   _CheckWithLessRoom "a function of a text", "put ", "textEncode(", 1, \
         comma & quote & "UTF-8" & quote & ")", " into tFound"
   _CheckWithLessRoom "a function of a script", "put ", "nestingValue(", 1, ")", " into tFound"
   _CheckWithLessRoom "a sum in parentheses", "put (", "0+(", 1, ")", ") into tFound"
   _CheckWithLessRoom "a part whose number has a part", "put ", "char (", 1, ") of 1111", " into tFound"
   _CheckWithLessRoom "an array in an array", "put the number of elements of ", "[", empty, "]", " into tFound"
   _CheckWithLessRoom "an index in an index", "put 1 into tArray[1]" & return & "put ", \
         "tArray[", 1, "]", " into tFound"
   set the recursionLimit to tLimit
   delete stack "NestingLessRoom"
end TestExpressionsWithLessRoom

function nestingValue pValue
   return pValue
end nestingValue
