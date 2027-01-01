script "DepthOfFunctions"
-- For this branch only: how much of the stack each function of the engine takes that is in
-- itself, when it is read and when it is worked out. $OXT_OUT is the file for the result, and
-- $OXT_PART of $OXT_PARTS the functions to take.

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

local sOpen, sClose

-- "limit": the handler in the middle was one too many for the recursionLimit
private function outcome pCount
   local tFound
   try
      do "get " & row(sOpen, pCount) & "nestingValue(1)" & row(sClose, pCount)
      return "value"
   catch tFound
      if item 1 of line 1 of tFound is 161 then return "not read"
      if item 1 of line 1 of tFound is 2 then return "limit"
      return "value"
   end try
end outcome

private function most pLow, pHigh, pWrong
   local tHalf
   if outcome(pHigh) is not among the items of pWrong then return 0
   repeat while pHigh - pLow > pLow div 200
      put (pLow + pHigh) div 2 into tHalf
      if outcome(tHalf) is among the items of pWrong then
         put tHalf into pHigh
      else
         put tHalf into pLow
      end if
   end repeat
   return pLow
end most

on goOn
   local tNames, tName, tShape, tShapes, tRead, tWorked, tNumber
   -- (base64encode makes its text longer each time: a Mac finds memory for that for many minutes)
   put "base64encode,shell,setregistry,deleteregistry,setresource,copyresource,deleteresource,mcisendstring,replacetext,hostnametoaddress,hostaddresstoname,openprocesses,mcencrypt,flushevents,hostaddress,tempname,uuid,existence,exists" into tNames
   put the functionNames & return & "nestingValue" into tShapes
   repeat for each line tName in tShapes
      add 1 to tNumber
      if tNumber mod $OXT_PARTS is not $OXT_PART then next repeat
      if tName is among the items of tNames then next repeat
      repeat for each line tShape in "(|)" & return & "(1,|)" & return & "(1,1,|)" & return & "(|,1)" & return & "(|,1,1)"
         set the itemDelimiter to "|"
         put tName & item 1 of tShape into sOpen
         put item 2 of tShape into sClose
         set the itemDelimiter to comma
         tell "TRY" && sOpen & "..." & sClose
         if outcome(20) is "not read" then next repeat
         -- (one that does not work out what is in it says so here)
         put most(20, 20000, "limit,not read") into tWorked
         if outcome(tWorked + 200) is "not read" then put 0 into tWorked
         put most(1000, 90000, "not read") into tRead
         tell sOpen & "..." & sClose & tab & tWorked & tab & tRead
      end repeat
   end repeat
   tell "DONE"
   quit 0
end goOn

function nestingValue pValue
   return 1
end nestingValue
