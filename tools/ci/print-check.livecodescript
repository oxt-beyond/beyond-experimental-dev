script "oxt_print_check"
-- Copyright (C) 2026 OXT-Beyond contributors.
--
-- This file is part of OXT-Beyond.
--
-- OXT-Beyond is free software; you can redistribute it and/or modify it under
-- the terms of the GNU General Public License v3 as published by the Free
-- Software Foundation.
--
-- OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
-- WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
-- FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
-- details.
--
-- You should have received a copy of the GNU General Public License
-- along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.

-- The stack of tools/ci/windows_print_check.py and mac_print_check.py. It prints
-- into files in $OXT_PRINT_CHECK_OUT, and opens the print dialogs, all with the
-- printer $OXT_PRINT_CHECK_PRINTER, or with one of $OXT_PRINT_CHECK_MORE (names with
-- a "|" between them) when a step says so: never with another one, which may be real.
-- Only $OXT_PRINT_CHECK_QUEUE, if there is one, is given pages to print, or no printer
-- when there is none at all. What the script does is in steps.txt there, a line each,
-- its parts with a "|" between them:
--
--   JOB|name|what is set before it|what is printed     into <name>.pdf, if not set
--   DO|title|what opens the dialog of this title, or, without a title, no dialog
--
-- It writes to log.txt there, a line each:
--
--   WORD size|left,top,right,bottom|word    of the first card, where the field has it
--   JOB name|results|what is set|printer    the results of opening, printing and closing
--   OPEN title                              it opens now
--   ANSWER [result] what is set             it was closed
--   DONE or ERROR what
local sOut, sPrinter, sMore, sQueue

on startup
   insert the script of me into back
   put $OXT_PRINT_CHECK_OUT into sOut
   put $OXT_PRINT_CHECK_PRINTER into sPrinter
   put $OXT_PRINT_CHECK_MORE into sMore
   put $OXT_PRINT_CHECK_QUEUE into sQueue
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
   try
      set the itemDelimiter to "|"
      repeat for each line tStep in textDecode(URL ("binfile:" & sOut & "/steps.txt"), "UTF-8")
         if item 1 of tStep is "JOB" then
            runJob item 2 of tStep, item 3 of tStep, item 4 of tStep
         else
            runStatements item 2 of tStep, item 3 of tStep
         end if
      end repeat
      logLine "DONE"
   catch tError
      logLine "ERROR" && tStep && "/" && line 1 of tError
   end try
   quit
end runSteps

-- Four cards, each with its number, a red box and a line in each of a few fonts
-- and sizes, some of whose words are in another style. They fit on every paper.
private command makeCards
   local i, tFonts, tFont, tSize, tLine, tWord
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
   put "Arial,Times New Roman,Courier New,Segoe UI,Verdana,Georgia,Trebuchet MS" into tFonts
   if the platform is "MacOS" then replace "Segoe UI" with "Helvetica Neue" in tFonts
   repeat for each item tFont in tFonts
      if tFont is not among the lines of the fontNames then next repeat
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
   if the formattedHeight of field "Words" > the height of field "Words" then throw "the words do not fit on their card"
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

-- What steps.txt has some jobs print: these cards, a page each
command printCards pFirst, pLast
   local i
   repeat with i = pFirst to pLast
      if i > pFirst then print break
      print card i of stack "Pages"
   end repeat
end printCards

-- What it wants to know of something, as the result
command tell pWhat
   return pWhat
end tell

-- The check does something meanwhile (a function of print_check.steps_text)
command waitForCheck
   wait until there is a file (sOut & "/go on") with messages
end waitForCheck

private command runJob pName, pSets, pPrints
   local tResults, tSet
   reset printing
   set the printerName to sPrinter
   set the printerOutput to "file:" & sOut & "/" & pName & ".pdf"
   -- (with a Polish letter, that is a question mark in native text)
   set the printTitle to "The title of" && pName && numToCodepoint(322)
   do pSets
   checkPrinter
   if not (the printerOutput begins with ("file:" & sOut & "/")) then
      if the printerOutput is not "device" or the printerName is not sQueue then throw "the output is" && the printerOutput
      if sQueue is empty and the availablePrinters is not empty then throw "there is a printer"
   end if
   put whatIsSet() & "|" & the printerName into tSet
   open printing
   put the result into tResults
   do pPrints
   put "," & the result after tResults
   close printing
   put "," & the result after tResults
   logLine "JOB" && pName & "|" & tResults & "|" & tSet
end runJob

private command runStatements pTitle, pStatements
   local tResult
   logLine "OPEN" && pTitle
   do pStatements
   put the result into tResult
   checkPrinter
   logLine "ANSWER [" & tResult & "]" && whatIsSet()
end runStatements

-- Nothing here is for another printer than those of the check
private command checkPrinter
   if the printerName is sPrinter then exit checkPrinter
   set the itemDelimiter to "|"
   if the printerName is empty or the printerName is not among the items of sMore then throw "the printer is" && the printerName
end checkPrinter

private function whatIsSet
   local tOutput
   put the printerOutput into tOutput
   replace (sOut & "/") with empty in tOutput
   return the printPaperSize && the printPaperOrientation & "|" & the printMargins & "|" & the printCopies && the printCollate & "|" & the printColors & "|" & the printRanges & "|" & tOutput
end whatIsSet

private command logLine pLine
   open file (sOut & "/log.txt") for "UTF-8" append
   write pLine & linefeed to file (sOut & "/log.txt")
   close file (sOut & "/log.txt")
end logLine
