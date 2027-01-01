script "WebSpeed"
-- What short statements take in a page: each loop 15 times, in turns, and of each the least and the middle one, in milliseconds

function same pValue
   return pValue
end same

private command webWrite pLine
   write textEncode(pLine & return, "UTF-8") to stdout
end webWrite

private function _Time pKind
   local tX, tArray, tStart, tNumber
   repeat with tNumber = 0 to 9
      put tNumber into tArray[tNumber]
   end repeat
   put 5 into tX
   put the long milliseconds into tStart
   switch pKind
      case "none"
         repeat with tNumber = 1 to 60000
            put tNumber into tX
         end repeat
         break
      case "abs"
         repeat with tNumber = 1 to 60000
            put abs(tNumber) into tX
         end repeat
         break
      case "element"
         repeat with tNumber = 1 to 60000
            put tArray[5] into tX
         end repeat
         break
      case "elements"
         repeat with tNumber = 1 to 30000
            put tArray[tArray[tArray[tArray[5]]]] into tX
         end repeat
         break
      case "sum"
         repeat with tNumber = 1 to 60000
            put tNumber + 2 * tNumber into tX
         end repeat
         break
      case "parentheses"
         repeat with tNumber = 1 to 60000
            put (tNumber + (2 * (tNumber + 1))) into tX
         end repeat
         break
      case "call"
         repeat with tNumber = 1 to 30000
            put same(tNumber) into tX
         end repeat
         break
      case "text"
         repeat with tNumber = 1 to 30000
            put "a" & tNumber & "b" into tX
         end repeat
         break
      case "if"
         repeat with tNumber = 1 to 60000
            if tNumber > 5 and tNumber < 7 then
               put tNumber into tX
            end if
         end repeat
         break
   end switch
   return the long milliseconds - tStart
end _Time

on startup
   webWrite "SPEED BEGIN"
   send "run" to me in 100 milliseconds
end startup

on run
   local tKinds, tTimes, tKind, tTurn
   put "none,abs,element,elements,sum,parentheses,call,text,if" into tKinds
   -- (the browser's compiler makes the functions faster that are called often)
   repeat with tTurn = 1 to 3
      repeat for each item tKind in tKinds
         get _Time(tKind)
      end repeat
      wait 200 milliseconds with messages
   end repeat
   repeat with tTurn = 1 to 15
      repeat for each item tKind in tKinds
         put _Time(tKind) & comma after tTimes[tKind]
      end repeat
      wait 1 millisecond with messages
   end repeat
   repeat for each item tKind in tKinds
      webWrite "SPEED KIND" && tKind && min(tTimes[tKind]) && median(tTimes[tKind])
   end repeat
   webWrite "SPEED END"
end run
