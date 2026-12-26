script "OXTPrintDialogs"
-- Opens the print and page setup dialogs, one after the other, and writes what a script has after each
local sOut

on openStack
   send "runDialogs" to me in 300 milliseconds
end openStack

on runDialogs
   local i
   put $PRINT_OUT into sOut
   try
      set the printerName to $PRINT_NAME
      set the printPaperSize to 595, 842
      set the printPaperOrientation to "landscape"
      set the printRanges to "2-3"
      set the printCopies to 2
      facts "before"
      repeat with i = 1 to $PRINT_DIALOGS
         say "DIALOG printer" && i
         answer printer
         say "ANSWER printer" && i && "it [" & it & "] result [" & the result & "]"
         facts "printer" && i
      end repeat
      repeat with i = 1 to 4
         say "DIALOG page" && i
         answer page setup
         say "ANSWER page" && i && "it [" & it & "] result [" & the result & "]"
         facts "page" && i
      end repeat
      say "DONE"
   catch tError
      say "ERROR" && oneLine(tError)
   end try
   quit
end runDialogs

command say pLine
   open file (sOut & "/log.txt") for "UTF-8" append
   write pLine & return to file (sOut & "/log.txt")
   close file (sOut & "/log.txt")
end say

function oneLine pText
   replace return with "|" in pText
   return pText
end oneLine

command facts pWhat
   say "FACTS" && pWhat & ": printer [" & the printerName & "] paper" && the printPaperSize && the printPaperOrientation && "scale" && the printPaperScale && "rectangle" && the printRectangle && "margins" && the printMargins && "copies" && the printCopies && the printCollate && the printDuplex && "colors" && the printColors && "ranges" && the printRanges && "features" && oneLine(the printerFeatures) && "output [" & the printerOutput & "] settings" && the number of bytes of the printerSettings
end facts
