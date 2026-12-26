script "LookPictures"
-- Before-and-after pictures for the list of what changes: labels on the screen, a
-- printed page, and two PDFs, into $LOOK_OUT. With the printer that prints into files.
on startup
   try
      makeAll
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

private function lettersOf pCodes
   local tText, tCode
   repeat for each word tCode in pCodes
      if tCode is a number then put numToCodepoint(tCode) after tText
      else put tCode after tText
   end repeat
   return tText
end lettersOf

command makeAll
   local tHebrew, tArabic, tThai, tTexts, i, tFont, tLine, tData
   put lettersOf("1513 1502 1493 1512") into tHebrew -- "save"
   put lettersOf("1581 1601 1592") into tArabic -- "save"
   put lettersOf("3609 3657 3635 32 3604 3639 3656 3617") into tThai -- "drinking water"
   if the printerName is not "Microsoft Print to PDF" then set the printerName to "Microsoft Print to PDF"
   if the printerName is not "Microsoft Print to PDF" then throw "the printer is" && the printerName

   -- 1. labels on the screen
   create stack "Labels"
   set the rect of stack "Labels" to 100, 100, 580, 400
   set the defaultStack to "Labels"
   set the backgroundColor of stack "Labels" to "white"
   put tHebrew && "123" & cr & "Save" && tHebrew && "now" & cr & tArabic && "25" && "(" & tArabic & ")" into tTexts
   repeat with i = 1 to 3
      create button ("L" & i)
      set the style of it to "rectangle"
      set the showBorder of it to true
      set the textFont of it to "Segoe UI"
      set the textSize of it to 24
      set the rect of it to 20, 20 + (i - 1) * 70, 300, 75 + (i - 1) * 70
      set the label of it to line i of tTexts
   end repeat
   wait 500 milliseconds with messages
   export snapshot from rect "0,0,320,230" of card 1 of stack "Labels" to tData as PNG
   put tData into url ("binfile:" & $LOOK_OUT & "/labels.png")
   note "labels made"

   -- 2. a printed page: a line in three styles, in five fonts
   create stack "Page"
   set the rect of stack "Page" to 100, 100, 580, 500
   set the defaultStack to "Page"
   create field "Words"
   set the rect of field "Words" to 0, 0, 470, 380
   set the showBorder of field "Words" to false
   set the fixedLineHeight of field "Words" to false
   put 0 into i
   repeat for each item tFont in "Segoe UI,Georgia,Verdana,Tahoma,Times New Roman"
      add 1 to i
      put "The quick brown fox jumps over the lazy dog, again and again" into line i of field "Words"
      set the textFont of line i of field "Words" to tFont
      set the textSize of line i of field "Words" to 14
      set the textStyle of word 3 to 4 of line i of field "Words" to "bold"
      set the textStyle of word 6 to 7 of line i of field "Words" to "italic"
      set the backgroundColor of word 9 of line i of field "Words" to "yellow"
   end repeat
   reset printing
   set the printerName to "Microsoft Print to PDF"
   set the printPaperSize to 612, 792
   set the printMargins to 36, 36, 36, 36
   set the printerOutput to "file:" & $LOOK_OUT & "/printed.pdf"
   open printing
   print card 1 of stack "Page"
   close printing
   note "printed:" && the result

   -- 3. a PDF with a list, Hebrew and Arabic; 4. one with Thai
   create stack "Lists"
   set the rect of stack "Lists" to 100, 100, 580, 500
   set the defaultStack to "Lists"
   create field "Words"
   set the rect of field "Words" to 0, 0, 470, 380
   set the showBorder of field "Words" to false
   set the fixedLineHeight of field "Words" to false
   set the textFont of field "Words" to "Segoe UI"
   set the textSize of field "Words" to 24
   put "Apples" & cr & "Pears" & cr & tHebrew && "123" & cr & tArabic && "25" into field "Words"
   set the listStyle of line 1 to 2 of field "Words" to "disc"
   open printing to pdf ($LOOK_OUT & "/lists.pdf")
   print card 1 of stack "Lists"
   close printing
   note "lists:" && the result
   put tThai into field "Words"
   set the listStyle of line 1 of field "Words" to empty
   set the textFont of field "Words" to "Leelawadee UI"
   set the textSize of field "Words" to 48
   open printing to pdf ($LOOK_OUT & "/marks.pdf")
   print card 1 of stack "Lists"
   close printing
   note "marks:" && the result && the fontNames contains "Leelawadee UI"
end makeAll
