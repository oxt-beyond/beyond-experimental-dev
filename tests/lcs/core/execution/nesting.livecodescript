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

-- Things that are very deep in each other. Each took a part of the stack, so a text that a
-- script makes could need more of it than there is, and that ended the engine. What has to
-- wait for what is inside it (parentheses, functions, "if" in "if") can be as deep as there
-- is room for, and is an error then.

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
   _CheckEveryDepth "a function of a script", "put ", "nestingValue(", 1, ")", " into tFound"
   _CheckEveryDepth "a sum in parentheses", "put (", "0+(", 1, ")", ") into tFound"
   _CheckEveryDepth "powers", "put ", "1^", 1, empty, " into tFound"
   _CheckEveryDepth "a part whose number has a part", "put ", "char (", 1, ") of 1111", " into tFound"
   _CheckEveryDepth "an array in an array", "put the number of elements of ", "[", empty, "]", " into tFound"
   _CheckEveryDepth "an index in an index", "put 1 into tArray[1]" & return & "put ", \
         "tArray[", 1, "]", " into tFound"
end TestEveryDepthOfExpressions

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

function nestingValue pValue
   return pValue
end nestingValue
