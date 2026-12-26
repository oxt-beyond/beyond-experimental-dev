script "LookDrivers"
-- Temporary: what a printer with colours and collating of its own is told, into files in
-- $LOOK_OUT, with the printer $LOOK_PRINTER
on startup
   try
      printAll
   catch tError
      note "ERROR" && tError
   end try
   note "DONE"
   quit
end startup

command note pText
   open file ($LOOK_OUT & "/log.txt") for "UTF-8" append
   write pText & linefeed to file ($LOOK_OUT & "/log.txt")
   close file ($LOOK_OUT & "/log.txt")
end note

command printAll
   local tCase, tSets, tName
   if $LOOK_PRINTER is not among the lines of the availablePrinters then throw "no such printer:" && the availablePrinters
   create stack "Two"
   set the rect of stack "Two" to 100, 100, 400, 300
   set the defaultStack to "Two"
   create graphic "Red"
   set the style of graphic "Red" to "rectangle"
   set the filled of graphic "Red" to true
   set the backgroundColor of graphic "Red" to "255,0,0"
   set the rect of graphic "Red" to 20, 20, 120, 60
   create card
   create graphic "Blue"
   set the style of graphic "Blue" to "rectangle"
   set the filled of graphic "Blue" to true
   set the backgroundColor of graphic "Blue" to "0,0,255"
   set the rect of graphic "Blue" to 20, 20, 120, 60
   put "in colour|set the printColors to true" & cr & "without colours|set the printColors to false" & cr & \
         "together|set the printCopies to 2; set the printCollate to true" & cr & \
         "apart|set the printCopies to 2; set the printCollate to false" into tSets
   repeat for each line tCase in tSets
      set the itemDelimiter to "|"
      put item 1 of tCase into tName
      reset printing
      set the printerName to $LOOK_PRINTER
      do item 2 of tCase
      set the printerOutput to "file:" & $LOOK_OUT & "/" & tName & ".prn"
      open printing
      print card 1 of stack "Two"
      print break
      print card 2 of stack "Two"
      close printing
      note tName & ":" && the result && "colours" && the printColors && "copies" && the printCopies && "collate" && the printCollate && "features" && the printerFeatures
   end repeat
end printAll
