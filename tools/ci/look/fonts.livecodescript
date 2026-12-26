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
   put "A word: save 123" into tTexts["english"]
   put "A word:" && lettersOf("1513 1502 1493 1512") && "123" into tTexts["hebrew word in English"]
   put lettersOf("1513 1500 1493 1501") into tTexts["hebrew word"]
   put lettersOf("1513 1500 1493 1501 32 1506 1493 1500 1501") into tTexts["hebrew words"]
   put lettersOf("1513 1500 1493 1501 44 32 1506 1493 1500 1501 46") into tTexts["hebrew sentence"]
   put lettersOf("1489 1513 1504 1514 32") & "2024" & lettersOf("32 1492 1497 1492") into tTexts["hebrew number"]
   put lettersOf("1513 1473 1464 1500 1493 1465 1501") into tTexts["hebrew points"]
   repeat 14
      put tTexts["hebrew words"] & space after tTexts["hebrew lines"]
   end repeat
   put "A word:" && lettersOf("1581 1601 1592") && "123" into tTexts["arabic word in English"]
   put lettersOf("1605 1585 1581 1576 1575 32 1576 1575 1604 1593 1575 1604 1605") into tTexts["arabic words"]
   put lettersOf("1605 1585 1581 1576 1575 1548 32 1575 1604 1593 1575 1604 1605 46") into tTexts["arabic sentence"]
   put lettersOf("1605 1614 1585 1618 1581 1614 1576 1611 1575") into tTexts["arabic marks"]
   repeat 14
      put tTexts["arabic words"] & space after tTexts["arabic lines"]
   end repeat
   put lettersOf("3609 3657 3635") into tTexts["thai"]
   put lettersOf("2344 2350 2360 2381 2340 2375") into tTexts["hindi"]
   put lettersOf("20445 23384") into tTexts["chinese"]
   put "a" & numToChar(0) & "b" into tTexts["null"]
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
      repeat for each item tWhat in "english,hebrew word in English,hebrew word,hebrew words,hebrew sentence,hebrew number,hebrew points,hebrew lines,arabic word in English,arabic words,arabic sentence,arabic marks,arabic lines,thai,hindi,chinese,null,disc,circle,square,decimal"
         if tWhat is among the items of "disc,circle,square,decimal" then
            set the text of field "f" to "One" & cr & "Two"
            set the listStyle of line 1 to 2 of field "f" to tWhat
         else
            set the text of field "f" to tTexts[tWhat]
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
