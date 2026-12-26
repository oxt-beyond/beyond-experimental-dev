script "IdealLook"
-- Pages with letters with accents and a tab, with the formatForPrinting and without: the jobs of $LOOK_JOBS

on startup
   local tJob, tNumber, tText, tCode
   try
      start using font file $LOOK_FONT
      open this stack
      set the rect of this stack to 100, 100, 520, 400
      repeat for each item tCode in "0xE9,0xE8,0x20,0xF1,0x20,0xFC,0xF6,0xDF,0x20,0xC5,0xF8,0xE6,0x20,0x65,0x301,0x20,0x61,0x308"
         put numToCodepoint(tCode) after tText
      end repeat
      create field "f"
      set the rect of field "f" to 10, 10, 400, 60
      set the textFont of field "f" to "Tinos"
      set the textSize of field "f" to 12
      set the fixedLineHeight of field "f" to false
      put tText into field "f"
      create button "b"
      set the textFont of button "b" to "Tinos"
      set the textSize of button "b" to 12
      set the label of button "b" to "one" & tab & "two" & tab & "three"
      set the rect of button "b" to 10, 100, 210, 130
      repeat for each item tJob in $LOOK_JOBS
         add 1 to tNumber
         set the formatForPrinting of this stack to (tJob is "ideal")
         set the printerName to "Microsoft Print to PDF"
         if the printerName is not "Microsoft Print to PDF" then
            throw "the printer is" && the printerName
         end if
         set the printerOutput to "file:" & $LOOK_OUT & "/" & tNumber & "-" & tJob & ".pdf"
         open printing
         print this card
         close printing
         note tNumber && tJob && "result" && the result
      end repeat
      note "DONE"
   catch tError
      note "ERROR" && tError
   end try
   quit
end startup

command note pText
   local tFile
   put $LOOK_OUT & "/log.txt" into tFile
   open file tFile for append
   write pText & return to file tFile
   close file tFile
end note
