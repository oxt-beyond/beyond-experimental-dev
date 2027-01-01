script "Numbers"
on startup
   local tNumber, tOut, tText
   put "abcdef" into tText
   put "the version" && the version && the processor & return into tOut
   put line 2 of ("x" & return & "-5" & return & "x") into tNumber
   put "-5 at first:" && (tNumber bitAnd 255) & return after tOut
   put line 2 of ("x" & return & "-5" & return & "x") into tNumber
   get tNumber + 1
   put "-5 after a calculation:" && (tNumber bitAnd 255) & return after tOut
   put line 2 of ("x" & return & "-5" & return & "x") into tNumber
   get char tNumber of tText
   put "-5 after a place:" && (tNumber bitAnd 255) & return after tOut
   put -5 into tNumber
   put "-5 as a number:" && (tNumber bitAnd 255) & return after tOut
   put 0 - 5 into tNumber
   put "0 - 5:" && (tNumber bitAnd 255) & return after tOut
   put 0 - 2.5 into tNumber
   put "-2.5:" && (tNumber bitAnd 255) && (bitNot tNumber) & return after tOut
   put 5000000000 into tNumber
   put "5000000000:" && (tNumber bitAnd 4294967295) && (tNumber bitOr 0) & return after tOut
   put "-5000000000:" && ((0 - tNumber) bitAnd 4294967295) && ((0 - tNumber) bitOr 0) & return after tOut
   put 0 - 3000000000 into tNumber
   put "-3000000000:" && (tNumber bitAnd 4294967295) && (bitNot tNumber) & return after tOut
   put "-5 in a sum with a place:" && (char (0 - 5) of tText) & comma & (char (0 - 2.5) of tText) & return after tOut
   write tOut to stdout
   quit
end startup
