script "TestLinuxPrinter"
/*
Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

-- Printing to a printer on Linux: the pages go to the printer as a PDF, through
-- lp, and lpstat says which printers there are. No page had come out since
-- LiveCode 8.0.2, and nothing said so: the PDF was never written.
--
-- These tests put stand-ins for both programs first in $PATH, in a folder of
-- their own. lp writes down there what it is told and keeps what it prints, and
-- lpstat answers with what a test has put there.
--
-- tools/ci/linux_print_check.py runs them on a screen in the Linux builds, and
-- answers the two print dialogs.

local sFolder, sStack

on TestSetup
   TestSkipIfNot "platform", "Linux"
   TestSkipIfNot "ui"
   TestSkipIfNot "external", "revpdfprinter"

   put the tempName into sFolder
   create folder sFolder
   -- (its name, and then a line for each word)
   put "#!/bin/sh" & return & \
         "cd " & quote & "$(dirname " & quote & "$0" & quote & ")" & quote & return & \
         "for word in " & quote & "$@" & quote & "; do printf '%s\n' " & quote & "$word" & quote & "; done > words.txt" & return & \
         "for file in " & quote & "$@" & quote & "; do :; done" & return & \
         "stat -c %a " & quote & "$file" & quote & " > mode.txt" & return & \
         "cp " & quote & "$file" & quote & " printed.pdf" & return & \
         "[ ! -f fail.txt ]" & return into URL ("file:" & sFolder & "/lp")
   -- (what it writes is in the user's language, unless it is asked in the C locale)
   put "#!/bin/sh" & return & \
         "[ " & quote & "$LC_ALL" & quote & " = C ] || { echo 'keine Ziele'; exit 1; }" & return & \
         "cat " & quote & "$(dirname " & quote & "$0" & quote & ")/answer$1.txt" & quote & return \
         into URL ("file:" & sFolder & "/lpstat")
   get shell("chmod 755" && sFolder & "/lp" && sFolder & "/lpstat")
   put sFolder & ":" & $PATH into $PATH

   create stack "Report"
   put it into sStack
   set the defaultStack to the short name of sStack
   create field "Words"
   set the text of field "Words" to "On paper"
end TestSetup

on TestTeardown
   if sFolder is not empty then
      get shell("rm -rf '" & sFolder & "'")
   end if
end TestTeardown

private function _Told pName
   return URL ("file:" & sFolder & "/" & pName)
end _Told

-- What lp was told but for the last three words: "-t", the title and the file
private function _Words
   local tWords
   put _Told("words.txt") into tWords
   delete line -3 to -1 of tWords
   replace return with space in tWords
   return word 1 to -1 of tWords
end _Words

-- Prints, and returns the result
private function _Print
   if there is a file (sFolder & "/words.txt") then
      delete file (sFolder & "/words.txt")
   end if
   print card 1 of sStack
   return the result
end _Print

on TestPrintToAPrinter
   local tFile
   set the printTitle to "The report"
   TestAssertIs "printing works", _Print(), empty
   put line -1 of _Told("words.txt") into tFile
   TestAssertIs "lp is told the title and the file", _Told("words.txt"), "-t" & return & "The report" & return & tFile & return
   TestAssertIs "the file is a PDF", byte 1 to 5 of URL ("binfile:" & sFolder & "/printed.pdf"), "%PDF-"
   TestAssertIs "nobody else can read it", line 1 of _Told("mode.txt"), "600"
   TestAssertIs "it is gone afterwards", there is a file tFile, false
end TestPrintToAPrinter

on TestPrintToAPrinterWithSettings
   local tCase, tSetting
   set the lineDelimiter to ";"
   set the itemDelimiter to "|"
   repeat for each line tCase in \
         "nothing set||" & \
         ";three copies|-n 3|the printCopies to 3" & \
         ";three copies, one after the other|-n 3 -o collate=true|the printCopies to 3|the printCollate to true" & \
         ";both sides, as a book|-o sides=two-sided-long-edge|the printDuplex to 'long edge'" & \
         ";both sides, as a calendar|-o sides=two-sided-short-edge|the printDuplex to 'short edge'" & \
         ";landscape: the page is a wide one||the printPaperOrientation to 'landscape'" & \
         ";landscape, turned the other way|-o orientation-requested=5|the printPaperOrientation to 'reverse landscape'" & \
         ";upside down|-o orientation-requested=6|the printPaperOrientation to 'reverse portrait'"
      -- (this puts all of them back)
      set the printerName to "Laser"
      repeat for each item tSetting in item 3 to -1 of tCase
         replace "'" with quote in tSetting
         do "set" && tSetting
      end repeat
      TestAssertIs item 1 of tCase & ": printing works", _Print(), empty
      TestAssertIs item 1 of tCase, _Words(), word 1 to -1 of ("-d Laser" && item 2 of tCase)
   end repeat
end TestPrintToAPrinterWithSettings

private function _PageSize
   local tSize
   get matchText(URL ("binfile:" & sFolder & "/printed.pdf"), "/MediaBox \[ *([0-9. ]+?) *\]", tSize)
   return tSize
end _PageSize

on TestPrintToAPrinterPaper
   set the printPaperSize to 595, 842
   TestAssertIs "the printRectangle is the paper", the printRectangle, "0,0,595,842"
   get _Print()
   TestAssertIs "a high page", _PageSize(), "0 0 595 842"
   set the printPaperOrientation to "landscape"
   TestAssertIs "the printRectangle is the paper on its side", the printRectangle, "0,0,842,595"
   get _Print()
   TestAssertIs "a wide page", _PageSize(), "0 0 842 595"
end TestPrintToAPrinterPaper

-- Whatever a name is, it is one word for lp, and no command for the shell
on TestPrintToAPrinterNames
   local tName, tLong
   put "It's $(touch x) `touch y` & " & quote & "%s" & quote & " \ B" & numToCodepoint(252) & "ro; exit" into tName
   set the printerName to tName
   set the printTitle to tName
   TestAssertIs "printing works", _Print(), empty
   TestAssertIs "the printer's name", textDecode(line 2 of _Told("words.txt"), "UTF-8"), tName
   TestAssertIs "the title", textDecode(line -2 of _Told("words.txt"), "UTF-8"), tName

   set the printTitle to empty
   set the defaultStack to the short name of sStack
   get _Print()
   TestAssertIs "without a title, it is the stack's name", line -2 of _Told("words.txt"), "Report"
   set the printTitle to "One" & return & "line" & tab & "of text"
   get _Print()
   TestAssertIs "a title is one line", line -3 to -2 of _Told("words.txt"), "-t" & return & "One line of text"
   repeat 300 times
      put "x" after tLong
   end repeat
   set the printTitle to tLong
   get _Print()
   TestAssertIs "and at most 80 characters", line -2 of _Told("words.txt"), char 1 to 80 of tLong
end TestPrintToAPrinterNames

on TestPrintToAPrinterFails
   put empty into URL ("file:" & sFolder & "/fail.txt")
   TestAssertIs "the printer takes nothing", _Print(), "printing failed"
   TestAssertIs "the file is gone all the same", there is a file (line -1 of _Told("words.txt")), false
   delete file (sFolder & "/fail.txt")
   TestAssertIs "and the next print works", _Print(), empty

   delete file (sFolder & "/lp")
   put sFolder into $PATH
   TestAssertIs "there is no lp", _Print(), "printing failed"
end TestPrintToAPrinterFails

on TestThePrintCommand
   local tFile, tCopy
   put sFolder & "/100% of the B" & numToCodepoint(252) & "ro.pdf" into tCopy
   set the printCommand to "cp %s '" & sFolder & "/100%% of the B" & numToCodepoint(252) & "ro.pdf'"
   TestAssertIs "the printCommand", the printCommand, "cp %s '" & sFolder & "/100%% of the B" & numToCodepoint(252) & "ro.pdf'"
   TestAssertIs "printing works", _Print(), empty
   TestAssertIs "the command has the file", byte 1 to 5 of URL ("binfile:" & tCopy), "%PDF-"
   TestAssertIs "lp was not asked", there is a file (sFolder & "/words.txt"), false

   -- What the command starts may still read the file when the command has ended
   set the printCommand to "echo %s > '" & sFolder & "/path.txt'"
   get _Print()
   put line 1 of _Told("path.txt") into tFile
   TestAssertIs "the file stays", there is a file tFile, true
   get _Print()
   TestAssertIs "until the next one", there is a file tFile, false
   TestAssertIs "which stays too", there is a file (line 1 of _Told("path.txt")), true

   set the printCommand to "exit 3"
   TestAssertIs "a command that fails", _Print(), "printing failed"
   set the printCommand to empty
   get _Print()
   TestAssertIs "lp is asked again", there is a file (sFolder & "/words.txt"), true
end TestThePrintCommand

on TestThePrinterName
   TestAssertIs "no printers: the printerName", the printerName, empty
   TestAssertIs "no printers: the availablePrinters", the availablePrinters, empty

   put textEncode("Laser accepting requests since Fri 25 Dec 2026" & return & \
         "B" & numToCodepoint(252) & "ro accepting requests since Fri 25 Dec 2026" & return & \
         "Broken not accepting requests since Fri 25 Dec 2026 -" & return & tab & "reason unknown" & return, "UTF-8") \
         into URL ("binfile:" & sFolder & "/answer-a.txt")
   put "no system default destination" & return into URL ("file:" & sFolder & "/answer-d.txt")
   set the printerName to empty
   TestAssertIs "no default printer: the printerName", the printerName, empty
   -- (one that takes nothing now is a printer too, and the reason is none)
   TestAssertIs "the availablePrinters", the availablePrinters, "Laser" & return & "B" & numToCodepoint(252) & "ro" & return & "Broken"

   put textEncode("system default destination: B" & numToCodepoint(252) & "ro" & return, "UTF-8") \
         into URL ("binfile:" & sFolder & "/answer-d.txt")
   set the printerName to empty
   TestAssertIs "the printerName is the default printer's", the printerName, "B" & numToCodepoint(252) & "ro"

   local tSettings
   set the printerName to "Laser"
   TestAssertIs "the printerName that is set", the printerName, "Laser"
   put the printerSettings into tSettings
   set the printerName to empty
   TestAssertIs "empty is the default printer", the printerName, "B" & numToCodepoint(252) & "ro"
   set the printerSettings to tSettings
   TestAssertIs "the printerSettings have the name", the printerName, "Laser"
end TestThePrinterName

private function _Settings
   return the printCopies & "|" & the printCollate & "|" & the printDuplex & "|" & the printPaperSize & "|" & the printPaperOrientation
end _Settings

on TestThePrinterNamePutsTheSettingsBack
   local tDefaults, tPrinted
   put _Settings() into tDefaults
   -- (LiveCode put back those of the last print, after one)
   repeat for each item tPrinted in "false,true"
      set the printCopies to 2
      set the printCollate to true
      set the printDuplex to "long edge"
      set the printPaperSize to 595, 842
      set the printPaperOrientation to "landscape"
      TestAssertIs "the settings", _Settings(), "2|true|long edge|595,842|landscape"
      if tPrinted then
         get _Print()
      end if
      set the printerName to "Laser"
      TestAssertIs "the settings of another printer (printed:" && tPrinted & ")", _Settings(), tDefaults
   end repeat
end TestThePrinterNamePutsTheSettingsBack

on TestPrintToAFile
   local tFile
   put sFolder & "/B" & numToCodepoint(252) & "ro.pdf" into tFile
   set the printerOutput to "file:" & tFile
   TestAssertIs "printing works", _Print(), empty
   TestAssertIs "the file is a PDF", byte 1 to 5 of URL ("binfile:" & tFile), "%PDF-"
   TestAssertIs "lp was not asked", there is a file (sFolder & "/words.txt"), false
   set the printerOutput to "file:" & sFolder & "/not there/one.pdf"
   TestAssertIs "a folder that is not there", _Print(), "printing failed"
   set the printerOutput to "device"
   get _Print()
   TestAssertIs "to the printer again", there is a file (sFolder & "/words.txt"), true
end TestPrintToAFile
