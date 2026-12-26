script "LookFonts"
-- Temporary: which texts a PDF can be printed with, in the fonts of Windows, into $LOOK_OUT
on startup
   try
      tryAll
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
      put numToCodepoint(tCode) after tText
   end repeat
   return tText
end lettersOf

command tryAll
   local tFont, tWhat, tTexts, tFile, tHow, tLine, tStyle
   put "save" into tTexts["english"]
   put lettersOf("1513 1502 1493 1512") into tTexts["hebrew"]
   put lettersOf("1581 1601 1592") into tTexts["arabic"]
   put lettersOf("3609 3657 3635") into tTexts["thai"]
   put lettersOf("2344 2350 2360 2381 2340 2375") into tTexts["hindi"]
   put lettersOf("20445 23384") into tTexts["chinese"]
   create stack "F"
   set the rect of stack "F" to 100, 100, 500, 300
   set the defaultStack to "F"
   create field "f"
   set the rect of field "f" to 10, 10, 390, 190
   repeat for each line tFont in ("(default)" & cr & "Segoe UI" & cr & "Arial" & cr & "Times New Roman" & cr & "Tahoma" & cr & "Verdana" & cr & "Courier New" & cr & "Georgia" & cr & "Trebuchet MS" & cr & "Calibri" & cr & "Cambria" & cr & "Consolas" & cr & "Comic Sans MS" & cr & "Impact" & cr & "Lucida Console" & cr & "Microsoft Sans Serif" & cr & "Palatino Linotype")
      if tFont is not "(default)" and tFont is not among the lines of the fontNames then
         note tFont & tab & "is not here"
         next repeat
      end if
      if tFont is "(default)" then
         set the textFont of field "f" to empty
      else
         set the textFont of field "f" to tFont
      end if
      put tFont into tLine
      repeat for each item tWhat in "english,hebrew,arabic,thai,hindi,chinese,disc,circle,square,decimal"
         if tWhat is among the items of "disc,circle,square,decimal" then
            set the text of field "f" to "One" & cr & "Two"
            set the listStyle of line 1 to 2 of field "f" to tWhat
         else
            set the text of field "f" to "A word:" && tTexts[tWhat] && "123"
            set the listStyle of line 1 of field "f" to empty
         end if
         put $LOOK_OUT & "/one.pdf" into tFile
         open printing to pdf tFile
         print this card
         close printing
         put the result into tHow
         if tHow is empty then put "ok" into tHow
         put tab & tWhat & ":" && tHow after tLine
      end repeat
      note tLine
   end repeat
end tryAll
