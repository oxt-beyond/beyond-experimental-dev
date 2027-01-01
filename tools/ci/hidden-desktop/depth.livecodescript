script "DepthOfExpressions"
-- For this branch only: how much of the stack one thing in a thing takes, when it is read
-- and when it is worked out. $OXT_KIND is the thing, and $OXT_OUT the file for the result.

on startup
   send "goOn" to me in 10 milliseconds
end startup

private function row pText, pCount
   local tRow, tLength
   put pText into tRow
   put pCount * the number of chars of pText into tLength
   repeat while the number of chars of tRow < tLength
      put tRow after tRow
   end repeat
   return char 1 to tLength of tRow
end row

private command tell pText
   open file $OXT_OUT for append
   write pText & return to file $OXT_OUT
   close file $OXT_OUT
end tell

local sBefore, sOpen, sMiddle, sClose, sAfter

private function outcome pCount, pMiddle
   local tFound
   try
      do sBefore & row(sOpen, pCount) & pMiddle & row(sClose, pCount) & sAfter
      return "value"
   catch tFound
      if item 1 of line 1 of tFound is 161 then return "not read"
      return "error"
   end try
end outcome

-- The largest count of which the outcome is none of pWrong
private function most pLow, pHigh, pMiddle, pWrong
   local tHalf
   if outcome(pHigh, pMiddle) is not among the items of pWrong then return ">" && pHigh
   if outcome(pLow, pMiddle) is among the items of pWrong then return "<" && pLow
   repeat while pHigh - pLow > 1
      put (pLow + pHigh) div 2 into tHalf
      if outcome(tHalf, pMiddle) is among the items of pWrong then
         put tHalf into pHigh
      else
         put tHalf into pLow
      end if
   end repeat
   return pLow
end most

on goOn
   local tRead, tWorked
   put "put " into sBefore
   put "nestingValue(1)" into sMiddle
   put " into tFound" into sAfter
   switch $OXT_KIND
      case "abs("
         put "abs(" into sOpen
         put ")" into sClose
         break
      case "the abs of"
         put "the abs of " into sOpen
         break
      case "max("
         put "max(1," into sOpen
         put ")" into sClose
         break
      case "script function"
         put "nestingValue(" into sOpen
         put ")" into sClose
         break
      case "parentheses"
         put "put (" into sBefore
         put "0+(" into sOpen
         put ")" into sClose
         put ") into tFound" into sAfter
         break
      case "powers"
         put "1^" into sOpen
         break
      case "char of"
         put "char (" into sOpen
         put ") of 1111" into sClose
         break
      case "char 1 of"
         put "char 1 of (" into sOpen
         put ")" into sClose
         break
      case "array"
         put "put the number of elements of " into sBefore
         put "[" into sOpen
         put "]" into sClose
         break
      case "index"
         put "put 1 into tArray[1]" & return & "put " into sBefore
         put "tArray[" into sOpen
         put "]" into sClose
         break
      case "format("
         put "format(" & quote & "%s" & quote & "," into sOpen
         put ")" into sClose
         break
      case "merge("
         put "toUpper(" into sOpen
         put ")" into sClose
         break
      case "item of"
         put "item 1 of (" into sOpen
         put ")" into sClose
         break
      case "value("
         put "value(" into sOpen
         put ")" into sClose
         break
      case "there is"
         put "(there is a card " into sOpen
         put ")" into sClose
         break
      case "offset("
         put "offset(1," into sOpen
         put ")" into sClose
         break
      case "if"
         put empty into sBefore
         put "if true then" & return into sOpen
         put "end if" & return into sClose
         put empty into sAfter
         put "get nestingValue(1)" & return into sMiddle
         break
      case "repeat"
         put empty into sBefore
         put "repeat 1 times" & return into sOpen
         put "end repeat" & return into sClose
         put empty into sAfter
         put "get nestingValue(1)" & return into sMiddle
         break
      case "script function in a parameter"
         put "nestingTwo(1, " into sOpen
         put ")" into sClose
         break
   end switch
   -- with the handler in the middle it is the recursionLimit that ends it
   put most(20, 20000, sMiddle, "error,not read") into tWorked
   put most(200, 90000, sMiddle, "not read") into tRead
   tell $OXT_KIND & tab & the recursionLimit & tab & tWorked & tab & tRead
   quit 0
end goOn

function nestingValue pValue
   return 1
end nestingValue

function nestingTwo pOne, pTwo
   return 1
end nestingTwo
