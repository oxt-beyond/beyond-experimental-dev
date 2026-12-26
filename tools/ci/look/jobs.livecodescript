script "OXTPrintJobs"
-- Prints cards into files with $PRINT_NAME, one job a case, and writes what a
-- script can read before, during and after each: never to another printer.
local sOut, sPrinter, sExt, sCase

on openStack
   send "runJobs" to me in 200 milliseconds
end openStack

on runJobs
   local tCase, tSaved
   put $PRINT_OUT into sOut
   put $PRINT_NAME into sPrinter
   put $PRINT_EXT into sExt
   try
      say "version" && the version && the platform && the systemVersion && the processor
      say "default printer [" & the printerName & "]"
      say "printers [" & oneLine(the availablePrinters) & "] result [" & the result & "]"
      facts "default"
      set the printerName to "No such printer of anyone"
      say "unknown printer: result [" & the result & "] name [" & the printerName & "]"
      set the printerName to sPrinter
      say "the printer: result [" & the result & "] name [" & the printerName & "]"
      if the printerName is not sPrinter then
         throw "the printer is" && the printerName
      end if
      facts "printer"
      makeCards
      repeat for each item tCase in $PRINT_CASES
         runCase tCase
      end repeat
      say "DONE"
   catch tError
      say "ERROR" && oneLine(tError)
   end try
   quit
end runJobs

command makeCards
   local i
   create stack "Pages"
   set the rect of stack "Pages" to 60, 60, 460, 360
   set the defaultStack to "Pages"
   repeat with i = 1 to 4
      if i > 1 then create card
      create field "Words"
      set the rect of field "Words" to 20, 20, 380, 120
      set the text of field "Words" to "Page" && i & ": Printed by the engine, " & numToCodepoint(233) & numToCodepoint(945) & numToCodepoint(1488) & numToCodepoint(1489)
      set the textStyle of word 3 of field "Words" to "bold"
      set the textColor of word 4 of field "Words" to "red"
      create graphic "Box"
      set the style of graphic "Box" to "rectangle"
      set the filled of graphic "Box" to true
      set the backgroundColor of graphic "Box" to "red"
      set the rect of graphic "Box" to 20, 140, 120, 200
      create graphic "Round"
      set the style of graphic "Round" to "oval"
      set the filled of graphic "Round" to true
      set the backgroundColor of graphic "Round" to "blue"
      set the blendLevel of graphic "Round" to 50
      set the rect of graphic "Round" to 80, 160, 200, 260
      create button "Push"
      set the rect of button "Push" to 240, 140, 340, 164
      create scrollbar "Bar"
      set the rect of scrollbar "Bar" to 240, 200, 380, 220
   end repeat
   go card 1 of stack "Pages"
end makeCards

command runCase pCase
   local tFile, i, tText, tSettings, tResult
   put pCase into sCase
   reset printing
   set the printerName to sPrinter
   set the printTitle to "The title of" && pCase
   put sOut & "/" & pCase & "." & sExt into tFile
   switch pCase
      case "unicode path"
         put sOut & "/unicode " & numToCodepoint(322) & numToCodepoint(945) & numToCodepoint(26085) & "." & sExt into tFile
         break
      case "no folder"
         put sOut & "/there is no such folder/x." & sExt into tFile
         break
      case "existing file"
         put "not what is printed" into URL ("binfile:" & tFile)
         break
   end switch
   if pCase is not "existing file" and there is a file tFile then delete file tFile
   set the printerOutput to "file:" & tFile
   if the printerOutput is not ("file:" & tFile) then
      say pCase & ": the printerOutput is" && the printerOutput
   end if
   if the printerName is not sPrinter or not (the printerOutput begins with "file:") then
      say pCase & ": NOT PRINTED, for the printer is" && the printerName && the printerOutput
      exit runCase
   end if
   switch pCase
      case "a4"
         set the printPaperSize to 595, 842
         break
      case "a4 landscape"
         set the printPaperSize to 595, 842
         set the printPaperOrientation to "landscape"
         break
      case "letter upside down"
         set the printPaperSize to 612, 792
         set the printPaperOrientation to "reverse portrait"
         break
      case "letter landscape turned"
         set the printPaperSize to 612, 792
         set the printPaperOrientation to "reverse landscape"
         break
      case "own paper"
         set the printPaperSize to 400, 500
         break
      case "two copies"
         set the printCopies to 2
         break
      case "two copies apart"
         set the printCopies to 2
         set the printCollate to false
         break
      case "both sides"
         set the printDuplex to "long edge"
         break
      case "no colours"
         set the printColors to false
         break
      case "ranges"
         set the printRanges to "2-3"
         break
      case "ranges apart"
         set the printRanges to "1,4"
         break
      case "paper scale half"
         set the printPaperScale to 0.5
         break
      case "paper scale 1.15"
         set the printPaperScale to 1.15
         break
      case "print scale half"
         set the printScale to 0.5
         break
      case "margins"
         set the printMargins to 100, 20, 30, 40
         break
      case "borders"
         set the printCardBorders to true
         break
      case "columns"
         set the printScale to 0.4
         set the printRowsFirst to false
         set the printGutters to 10, 20
         break
      case "title"
         set the printTitle to "Title" && numToCodepoint(322) & numToCodepoint(945) & numToCodepoint(26085)
         break
      case "settings"
         set the printPaperSize to 595, 842
         set the printPaperOrientation to "landscape"
         set the printCopies to 2
         facts "settings: to save"
         put the printerSettings into tSettings
         reset printing
         facts "settings: after reset printing"
         set the printerSettings to tSettings
         say "settings: result [" & the result & "]"
         facts "settings: set again"
         set the printerSettings to "nonsense"
         say "settings: nonsense, result [" & the result & "]"
         facts "settings: after nonsense"
         set the printerSettings to tSettings
         set the printerOutput to "file:" & tFile
         break
      case "device"
         set the printerOutput to "device"
         say "device: the output is" && the printerOutput
         exit runCase
   end switch
   if the printerName is not sPrinter or the printerOutput is not ("file:" & tFile) then
      say pCase & ": NOT PRINTED, for the printer is" && the printerName && the printerOutput
      exit runCase
   end if
   facts pCase
   open printing
   put the result into tResult
   switch pCase
      case "pages"
      case "ranges"
      case "ranges apart"
      case "two copies"
      case "two copies apart"
      case "both sides"
         repeat with i = 1 to the number of cards of stack "Pages"
            if i > 1 then print break
            print card i of stack "Pages"
         end repeat
         break
      case "print scale half"
      case "columns"
      case "borders"
      case "several on a page"
         print all cards of stack "Pages"
         break
      case "part of a card"
         print card 1 of stack "Pages" from 10, 10 to 210, 110
         break
      case "into"
         print card 1 of stack "Pages" from 0, 0 to 200, 150 into 72, 72, 540, 420
         print card 2 of stack "Pages" from 0, 0 to 200, 150 into 72, 430, 272, 580
         break
      case "nothing"
         break
      case "only a break"
         print break
         break
      case "page set while open"
         print card 1 of stack "Pages"
         set the printPaperOrientation to "landscape"
         print break
         print card 2 of stack "Pages"
         break
      default
         print card 1 of stack "Pages"
   end switch
   put "|" & the result after tResult
   if pCase is "cancelled" then cancel printing
   if pCase is "reset" then
      reset printing
   else
      close printing
   end if
   put "|" & the result after tResult
   say pCase & ": result [" & tResult & "] file" && there is a file tFile
end runCase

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
   say "FACTS" && pWhat & ": paper" && the printPaperSize && the printPaperOrientation && "scale" && the printPaperScale && the printScale && "rectangle" && the printRectangle && "paper rectangle" && the printPaperRectangle && "margins" && the printMargins && "copies" && the printCopies && the printCollate && the printDuplex && "colors" && the printColors && "ranges" && the printRanges && "features" && oneLine(the printerFeatures) && "output" && the printerOutput && "settings" && the number of bytes of the printerSettings && "title" && the printTitle
end facts
