script "oxt_mac_look"
-- What the released engine prints on a Mac (temporary). It does what is in
-- $OXT_LOOK_OUT/steps.txt, a line each, its parts with a "|" between them:
--
--   SAY|name|statements                    does them
--   JOB|name|what is set|what is printed   sets, opens printing, prints, closes it
--   DIALOG|name|statements                 says that a dialog opens now, then does them
--
-- and writes to log.txt there what the result is, and what is set then.
local sOut, sSettings

on startup
   insert the script of me into back
   put $OXT_LOOK_OUT into sOut
   try
      makeCards
   catch tError
      logLine "ERROR" && line 1 of tError
      quit
   end try
   send "runSteps" to me in 300 milliseconds
end startup

on runSteps
   local tStep
   set the itemDelimiter to "|"
   repeat for each line tStep in textDecode(URL ("binfile:" & sOut & "/steps.txt"), "UTF-8")
      try
         switch item 1 of tStep
            case "SAY"
               runStatements item 2 of tStep, item 3 of tStep
               break
            case "JOB"
               runJob item 2 of tStep, item 3 of tStep, item 4 of tStep
               break
            case "DIALOG"
               logLine "OPEN" && item 2 of tStep
               runStatements item 2 of tStep, item 3 of tStep
               break
         end switch
      catch tError
         logLine "ERROR" && item 2 of tStep & ":" && line 1 to 3 of tError
      end try
   end repeat
   logLine "DONE"
   quit
end runSteps

private command makeCards
   local i, tFont, tSize, tLine, tWord
   create invisible stack "Pages"
   set the rect of stack "Pages" to 60, 60, 500, 500
   set the defaultStack to "Pages"
   create field "Words"
   set the rect of field "Words" to 0, 0, 440, 440
   set the margins of field "Words" to 8
   set the dontWrap of field "Words" to true
   set the fixedLineHeight of field "Words" to false
   put "Page 1" into field "Words"
   set the textFont of line 1 of field "Words" to "Arial"
   set the textSize of line 1 of field "Words" to 24
   put 1 into tLine
   repeat for each item tFont in "Arial,Times New Roman,Courier New,Helvetica Neue,Verdana,Georgia,Trebuchet MS"
      if tFont is not among the lines of the fontNames then
         logLine "NOFONT" && tFont
         next repeat
      end if
      repeat for each item tSize in "9,12,18"
         add 1 to tLine
         put return & "Quick" && char 1 to 4 of tFont & "s" && tSize && "waving over 0123456789 fi" after field "Words"
         set the textFont of line tLine of field "Words" to tFont
         set the textSize of line tLine of field "Words" to tSize
         set the textStyle of word 2 of line tLine of field "Words" to "bold"
         set the textStyle of word 4 of line tLine of field "Words" to "italic"
         set the textColor of word 5 of line tLine of field "Words" to "blue"
         repeat with tWord = 1 to 7
            logLine "WORD" && tSize & "|" & the formattedRect of word tWord of line tLine of field "Words" & "|" & word tWord of line tLine of field "Words"
         end repeat
      end repeat
   end repeat
   logLine "HEIGHT" && the formattedHeight of field "Words" && the height of field "Words"
   create graphic "Box"
   set the style of graphic "Box" to "rectangle"
   set the filled of graphic "Box" to true
   set the backgroundColor of graphic "Box" to "red"
   set the lineSize of graphic "Box" to 0
   set the rect of graphic "Box" to 330, 5, 430, 30
   repeat with i = 2 to 4
      clone card 1 of stack "Pages"
      put i into word 2 of line 1 of field "Words"
   end repeat
   go card 1 of stack "Pages"
end makeCards

command printCards pFirst, pLast
   local i
   repeat with i = pFirst to pLast
      if i > pFirst then print break
      print card i of stack "Pages"
   end repeat
end printCards

command saveSettingsAs pName
   local tResult
   put the result into tResult
   put the printerSettings into URL ("binfile:" & sOut & "/" & pName & ".settings")
   get empty
   return tResult
end saveSettingsAs

private command runJob pName, pSets, pPrints
   local tResults, tSet
   do pSets
   set the printTitle to "The title of" && pName && numToCodepoint(322)
   put whatIsSet() into tSet
   open printing
   put the result into tResults
   do pPrints
   put "," & the result after tResults
   close printing
   put "," & the result after tResults
   logLine "JOB" && pName && "[" & tResults & "]" && tSet
end runJob

private command runStatements pName, pStatements
   local tResult
   get empty
   nothing
   do pStatements
   put the result into tResult
   if it is not empty then logLine "IT" && pName & ":" && replaceText(it, "[\r\n]", " / ")
   logLine "SAID" && pName && "[" & tResult & "]" && whatIsSet()
end runStatements

command nothing
   return empty
end nothing

command saveSettings
   put the printerSettings into sSettings
   logLine "SAVED" && length(sSettings) && "bytes"
end saveSettings

command setSettings
   set the printerSettings to sSettings
end setSettings

private function whatIsSet
   local tOutput
   put the printerOutput into tOutput
   replace (sOut & "/") with empty in tOutput
   return the printerName & "|" & the printPaperSize && the printPaperOrientation & "|" & the printMargins & "|" & the printCopies && the printCollate && the printDuplex & "|" & the printColors & "|" & the printRanges & "|" & tOutput & "|" & the printRectangle & "|" & the printPaperScale & "|" & the printerFeatures
end whatIsSet

private command logLine pLine
   open file (sOut & "/log.txt") for "UTF-8" append
   write pLine & linefeed to file (sOut & "/log.txt")
   close file (sOut & "/log.txt")
end logLine
