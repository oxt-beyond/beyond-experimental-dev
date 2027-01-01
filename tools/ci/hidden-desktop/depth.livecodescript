script "DepthOfExpressions"
-- For this branch only: how deep things can be in each other. $OXT_KIND is the thing,
-- and $OXT_OUT the file that gets a line before and after each step, as the engine may
-- end in one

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

on goOn
   local tBefore, tOpen, tMiddle, tClose, tAfter, tCount, tFound, tFactor
   put "put " into tBefore
   put 1 into tMiddle
   put " into tFound" into tAfter
   switch $OXT_KIND
      case "abs("
         put "abs(" into tOpen
         put ")" into tClose
         break
      case "the abs of"
         put "the abs of " into tOpen
         break
      case "max("
         put "max(1," into tOpen
         put ")" into tClose
         break
      case "script function"
         put "nestingValue(" into tOpen
         put ")" into tClose
         break
      case "parentheses"
         put "put (" into tBefore
         put "0+(" into tOpen
         put ")" into tClose
         put ") into tFound" into tAfter
         break
      case "powers"
         put "1^" into tOpen
         break
      case "char of"
         put "char (" into tOpen
         put ") of 1111" into tClose
         break
      case "array"
         put "put the number of elements of " into tBefore
         put "[" into tOpen
         put empty into tMiddle
         put "]" into tClose
         break
      case "index"
         put "put 1 into tArray[1]" & return & "put " into tBefore
         put "tArray[" into tOpen
         put "]" into tClose
         break
   end switch
   put 1000 into tCount
   put 1.1 into tFactor
   repeat while tCount < 90000
      tell "TRY" && tCount
      put empty into tFound
      try
         do tBefore & row(tOpen, tCount) & tMiddle & row(tClose, tCount) & tAfter
         tell "VALUE" && tFound
      catch tFound
         tell "ERROR" && line 1 of tFound && "..." && the number of lines of tFound
      end try
      put trunc(tCount * tFactor) into tCount
   end repeat
   tell "DONE"
   quit 0
end goOn

function nestingValue pValue
   return pValue
end nestingValue
