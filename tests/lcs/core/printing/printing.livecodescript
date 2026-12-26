script "CorePrinting"
-- Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
-- (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
-- Seth Morrow (2026); its Git history and CHANGELOG.md say what changed.

/*
Copyright (C) 2018 LiveCode Ltd.

This file is part of LiveCode.

LiveCode is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

LiveCode is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with LiveCode.  If not see <http://www.gnu.org/licenses/>.  */

on TestPDFPrinter
   TestSkipIfNot "external", "revpdfprinter"
   
   local tFile, tStack
   put TestGetTestBuildFolder() & slash & "test.pdf" into tFile
   create stack
   put it into tStack
   open printing to pdf tFile
   print card 1 of tStack
   close printing
   TestAssert "print stack to pdf", there is a file tFile
end TestPDFPrinter

-- OXT-Beyond: a card with text and a filled graphic must print as more than
-- a blank card does, with the text's font in the PDF (on 0.2.7-rc.6.4, a
-- PDF printed on macOS 12 came out white, openxtalk.org, October 2026).
-- On Linux a blank card's PDF is about 1 KB, and this card's about 3.6 KB.
on TestPDFPrinterDrawsTheCard
   TestSkipIfNot "external", "revpdfprinter"

   local tBlank, tDrawn, tStack, tBlankSize, tDrawnSize
   put TestGetTestBuildFolder() & slash & "test-blank.pdf" into tBlank
   put TestGetTestBuildFolder() & slash & "test-drawn.pdf" into tDrawn
   create stack
   put it into tStack
   set the defaultStack to the short name of tStack

   open printing to pdf tBlank
   print card 1 of tStack
   close printing

   create field "Words"
   set the rect of field "Words" to 20, 20, 300, 80
   set the text of field "Words" to "Printed by the engine's tests"
   create graphic "Box"
   set the style of graphic "Box" to "rectangle"
   set the filled of graphic "Box" to true
   set the backgroundColor of graphic "Box" to "red"
   set the rect of graphic "Box" to 20, 100, 120, 160
   open printing to pdf tDrawn
   print card 1 of tStack
   close printing

   TestAssert "a blank card printed to pdf", there is a file tBlank
   TestAssert "a card with text printed to pdf", there is a file tDrawn
   put the number of bytes of URL ("binfile:" & tBlank) into tBlankSize
   put the number of bytes of URL ("binfile:" & tDrawn) into tDrawnSize
   TestDiagnostic "pdf of a blank card:" && tBlankSize && "bytes; with text and a graphic:" && tDrawnSize
   TestAssert "a card with text prints more than a blank card", tDrawnSize > tBlankSize + 1000
   TestAssert "the pdf of a card with text has its font", URL ("binfile:" & tDrawn) contains "/Font"
end TestPDFPrinterDrawsTheCard

-- OXT-Beyond: the PDF printer draws a line, a rectangle, a rounded
-- rectangle and an oval, filled (a segment) and not (an arc), each through
-- a path it keeps for the next (MCPath's caches, path.cpp). Those paths are
-- made with malloc, and the engine deleted the ones it kept when it quit:
-- under ASan, every engine that had printed a shape ended with a report.
on TestPDFPrinterDrawsEveryShape
   TestSkipIfNot "external", "revpdfprinter"

   local tBlank, tFile, tStack, tStyle, tFilled, tBlankSize, tSize
   put TestGetTestBuildFolder() & slash & "test-shapes-blank.pdf" into tBlank
   put TestGetTestBuildFolder() & slash & "test-shapes.pdf" into tFile
   create stack
   put it into tStack
   set the defaultStack to the short name of tStack
   open printing to pdf tBlank
   print card 1 of tStack
   close printing

   repeat for each item tStyle in "line,rectangle,roundrect,oval"
      repeat for each item tFilled in "false,true"
         create graphic (tStyle && tFilled)
         set the style of it to tStyle
         set the filled of it to tFilled
         set the backgroundColor of it to "blue"
         set the lineSize of it to 2
         set the rect of it to 10 + the number of graphics * 40, 20, 40 + the number of graphics * 40, 60
         if tStyle is "line" then
            set the points of it to 10 + the number of graphics * 40, 20 & cr & 40 + the number of graphics * 40, 60
         end if
      end repeat
   end repeat
   set the arcAngle of graphic "oval false" to 270
   set the arcAngle of graphic "oval true" to 270
   open printing to pdf tFile
   print card 1 of tStack
   close printing

   TestAssert "the shapes printed to pdf", there is a file tFile
   put the number of bytes of URL ("binfile:" & tBlank) into tBlankSize
   put the number of bytes of URL ("binfile:" & tFile) into tSize
   TestDiagnostic "pdf of a blank card:" && tBlankSize && "bytes; with the shapes:" && tSize
   TestAssert "the pdf of the shapes draws more than a blank card", tSize > tBlankSize + 100
   delete file tBlank
   delete file tFile
   delete stack tStack
end TestPDFPrinterDrawsEveryShape

-- OXT-Beyond: a PDF with more than one link must print. On 0.2.7-rc.6.4
-- the second link of a document crashed the engine with signal 11 at the
-- end of its page, whether it was a second print link (to the same URL
-- or another), a link on a later page or a field's second link text
-- (openxtalk.org, October 2026): the PDF printer's cairo kept
-- 8 bytes of each URL's action and read the rest of it from memory past
-- them. Each link is an annotation (/Subtype /Link) of the PDF, and each
-- URL one action (/S /URI) that every link to it shares.
on TestPDFPrinterLinks
   TestSkipIfNot "external", "revpdfprinter"

   local tFile, tStack, tData
   put TestGetTestBuildFolder() & slash & "test-links.pdf" into tFile
   create stack
   put it into tStack
   set the defaultStack to the short name of tStack

   open printing to pdf tFile
   print link to url "https://openxtalk.org/" with rect 10, 10, 200, 40
   print link to url "https://openxtalk.org/" with rect 10, 50, 200, 80
   print link to url "https://github.com/" with rect 10, 90, 200, 120
   print card 1 of tStack
   print break
   print link to url "https://openxtalk.org/" with rect 10, 10, 200, 40
   print card 1 of tStack
   close printing

   TestAssert "a pdf with four links printed", there is a file tFile
   put URL ("binfile:" & tFile) into tData
   TestDiagnostic "pdf with four links:" && the number of bytes of tData && "bytes"
   TestAssert "the pdf has its four links", _TestCountOf("/Subtype /Link", tData) is 4
   TestAssert "the pdf has one action for each of its two urls", _TestCountOf("/S /URI", tData) is 2
   TestAssert "the pdf links to its first url", tData contains "(https://openxtalk.org/)"
   TestAssert "the pdf links to its second url", tData contains "(https://github.com/)"
end TestPDFPrinterLinks

on TestPDFPrinterFieldLinks
   TestSkipIfNot "external", "revpdfprinter"

   local tFile, tStack, tData
   put TestGetTestBuildFolder() & slash & "test-field-links.pdf" into tFile
   create stack
   put it into tStack
   set the defaultStack to the short name of tStack

   create field "Links"
   set the rect of field "Links" to 20, 20, 380, 80
   set the text of field "Links" to "GitHub and OpenXTalk"
   set the textStyle of word 1 of field "Links" to "link"
   set the linkText of word 1 of field "Links" to "https://github.com/"
   set the textStyle of word 3 of field "Links" to "link"
   set the linkText of word 3 of field "Links" to "https://openxtalk.org/"
   open printing to pdf tFile
   print card 1 of tStack
   close printing

   TestAssert "a card with a field of two links printed to pdf", there is a file tFile
   put URL ("binfile:" & tFile) into tData
   TestAssert "the pdf has the field's two links", _TestCountOf("/Subtype /Link", tData) is 2
   TestAssert "the pdf has an action for each of the field's urls", _TestCountOf("/S /URI", tData) is 2
end TestPDFPrinterFieldLinks

-- OXT-Beyond: cancel printing a PDF with links must leave no file, and
-- reset printing too. The PDF printer freed its links' URLs and anchor
-- names before the PDF it was writing, which writes the page being
-- printed, with its links, as it is destroyed: so they were read from
-- freed memory (valgrind on 0.2.7-rc.6.5's engine: invalid reads in
-- strcmp and in writing the page's links). The page has one link to a
-- URL and one to an anchor
on TestPDFPrinterCancelWithLinks
   TestSkipIfNot "external", "revpdfprinter"

   local tFile, tStack
   put TestGetTestBuildFolder() & slash & "test-cancel.pdf" into tFile
   create stack
   put it into tStack
   set the defaultStack to the short name of tStack
   create field "Words"
   set the rect of field "Words" to 20, 20, 300, 80
   set the text of field "Words" to "A page that is never finished"

   open printing to pdf tFile
   print anchor "top" at 10, 10
   print link to url "https://openxtalk.org/" with rect 10, 10, 200, 40
   print link to anchor "top" with rect 10, 50, 200, 80
   print card 1 of tStack
   TestAssert "a pdf with links that is cancelled is being written", there is a file tFile
   cancel printing
   close printing
   TestAssert "a cancelled pdf with links leaves no file", there is not a file tFile

   open printing to pdf tFile
   print anchor "top" at 10, 10
   print link to url "https://openxtalk.org/" with rect 10, 10, 200, 40
   print link to anchor "top" with rect 10, 50, 200, 80
   print card 1 of tStack
   TestAssert "a pdf with links that is reset is being written", there is a file tFile
   reset printing
   TestAssert "a reset pdf with links leaves no file", there is not a file tFile
end TestPDFPrinterCancelWithLinks

-- OXT-Beyond: a page that is printed again makes the same PDF, but for the
-- time it was made. On Windows, the fonts that a line's letters are in were
-- looked for by bytes that nothing had set, so a line with accents was one
-- piece of text in one PDF and two in another (engine/src/w32textlayout.cpp)
on TestPDFPrinterTheSameEachTime
   TestSkipIfNot "external", "revpdfprinter"

   local tFile, tStack, tCode, tText, tPDF, tFirst, tFrom, tDiffer, tTime
   put TestGetTestBuildFolder() & slash & "test-same.pdf" into tFile
   create stack
   put it into tStack
   set the defaultStack to the short name of tStack
   create field "Words"
   set the rect of field "Words" to 20, 20, 380, 380
   -- (Latin with accents, two of them characters of their own, Greek and
   -- Cyrillic, with plain words between)
   repeat for each item tCode in "E9,E8,20,159,17E,20,65,301,20,61,308,20,3B1,3B2,3AD,20,430,431,451"
      put numToCodepoint(baseConvert(tCode, 16, 10)) after tText
   end repeat
   set the text of field "Words" to tText && "plain words," && tText && "and more of them" & return & tText

   repeat with tTime = 1 to 6
      open printing to pdf tFile
      print card 1 of tStack
      close printing
      put URL ("binfile:" & tFile) into tPDF
      delete file tFile
      put byteOffset("/CreationDate (", tPDF) into tFrom
      if tFrom is 0 then
         put "no date in the PDF of time" && tTime & return after tDiffer
         next repeat
      end if
      delete byte tFrom to tFrom + 14 + byteOffset(")", tPDF, tFrom + 14) of tPDF
      if tTime is 1 then
         put tPDF into tFirst
      else if tPDF is not tFirst then
         put "time" && tTime && "differs" & return after tDiffer
      end if
   end repeat
   TestDiagnostic tDiffer
   TestAssert "the same page makes the same pdf each time", tDiffer is empty and tFirst begins with "%PDF"
end TestPDFPrinterTheSameEachTime

-- OXT-Beyond: "~" names the home folder in the path of a PDF, as it does
-- in any file's (open file, URL "file:"). "open printing to pdf" took it
-- for a folder named "~" in the default folder, so printing to "~/x.pdf"
-- failed (0.2.7-rc.6.4 on Linux). The home folder is $HOME, set here to
-- the test folder. Windows paths have no "~"
on TestPDFPrinterHomeFolder
   TestSkipIfNot "external", "revpdfprinter"
   TestSkipIf "platform", "Win32"

   local tFile, tStack, tHome
   put TestGetTestBuildFolder() & slash & "test-home.pdf" into tFile
   if there is a file tFile then
      delete file tFile
   end if
   create stack
   put it into tStack

   put $HOME into tHome
   put TestGetTestBuildFolder() into $HOME
   open printing to pdf "~/test-home.pdf"
   print card 1 of tStack
   close printing
   put tHome into $HOME

   TestAssert "a pdf printed to ~/ is in the home folder", there is a file tFile
end TestPDFPrinterHomeFolder

-- OXT-Beyond: a relative path still names a file in the default folder
-- (TestPDFPrinterHomeFolder)
on TestPDFPrinterRelativePath
   TestSkipIfNot "external", "revpdfprinter"

   local tFile, tStack, tFolder
   put TestGetTestBuildFolder() & slash & "test-relative.pdf" into tFile
   if there is a file tFile then
      delete file tFile
   end if
   create stack
   put it into tStack

   put the defaultFolder into tFolder
   set the defaultFolder to TestGetTestBuildFolder()
   open printing to pdf "test-relative.pdf"
   print card 1 of tStack
   close printing
   set the defaultFolder to tFolder

   TestAssert "a pdf printed to a relative path is in the default folder", there is a file tFile
end TestPDFPrinterRelativePath

-- OXT-Beyond: 'open printing' nests, and inside 'open printing to pdf' the
-- 'close printing' that answers an inner 'open printing' must not end the
-- PDF. Until 2026-12 it threw the PDF printer away there, so no file was
-- written and no error was given: revPrintField and revPrintText open and
-- close printing themselves, and a field printed with them inside 'open
-- printing to pdf' made no PDF at all (on Windows and Linux).
on TestPDFPrinterNestedOpenPrinting
   TestSkipIfNot "external", "revpdfprinter"

   local tFile, tStack, tData
   put TestGetTestBuildFolder() & slash & "test-nested.pdf" into tFile
   if there is a file tFile then
      delete file tFile
   end if
   create stack
   put it into tStack
   set the defaultStack to the short name of tStack
   create field "Words"
   set the text of field "Words" to "Printed inside a nested open printing"

   open printing to pdf tFile
   open printing
   print card 1 of tStack
   close printing
   TestAssert "the inner close printing leaves the pdf job open", the printerName is "pdf"
   print break
   print card 1 of tStack
   close printing

   TestAssert "a pdf with a nested open printing is written", there is a file tFile
   put URL ("binfile:" & tFile) into tData
   TestAssert "the pdf has the page from inside the nested job and the one after it", \
         _TestCountOf("/Type /Page" & lf, tData) is 2
   TestAssert "the outer close printing ends the pdf job", the printerName is not "pdf"
end TestPDFPrinterNestedOpenPrinting

-- OXT-Beyond: a long field with styled text printed page by page, the way
-- revPrintText does it (its own open and close printing, the field's
-- pageHeights, one card a page), inside 'open printing to pdf'.
on TestPDFPrinterFieldPages
   TestSkipIfNot "external", "revpdfprinter"

   local tFile, tStack, tHtml, tPages, tScroll, tData
   put TestGetTestBuildFolder() & slash & "test-field-pages.pdf" into tFile
   if there is a file tFile then
      delete file tFile
   end if
   create stack
   put it into tStack
   set the defaultStack to the short name of tStack
   set the height of tStack to 400
   create field "Body"
   set the rect of field "Body" to the rect of card 1 of tStack
   repeat with i = 1 to 120
      put "<p>Line" && i && "<b>bold</b> <i>italic</i>" && \
            "<font color=" & quote & "#FF0000" & quote & ">red</font></p>" after tHtml
   end repeat
   set the htmlText of field "Body" to tHtml
   put the pageHeights of field "Body" into tPages

   open printing to pdf tFile
   open printing
   put 0 into tScroll
   repeat with i = 1 to the number of lines of tPages
      if i > 1 then print break
      set the height of field "Body" to line i of tPages
      set the scroll of field "Body" to tScroll
      add line i of tPages to tScroll
      print card 1 of tStack
   end repeat
   close printing
   close printing

   TestAssert "the field needs more than one page", the number of lines of tPages > 1
   TestAssert "a field printed page by page makes a pdf", there is a file tFile
   put URL ("binfile:" & tFile) into tData
   TestDiagnostic "field pages:" && the number of lines of tPages & "; pdf:" && \
         the number of bytes of tData && "bytes"
   TestAssert "the pdf has a page for each of the field's pages", \
         _TestCountOf("/Type /Page" & lf, tData) is the number of lines of tPages
end TestPDFPrinterFieldPages

private function _TestCountOf pNeedle, pData
   local tCount, tSkip, tFound
   put 0 into tCount
   put 0 into tSkip
   repeat
      put offset(pNeedle, pData, tSkip) into tFound
      if tFound is 0 then exit repeat
      add 1 to tCount
      add tFound to tSkip
   end repeat
   return tCount
end _TestCountOf

command _TestOpenPrintingBadDest
   local tFile
   put TestGetTestBuildFolder() & slash & "test" into tFile
   open printing to baddest tFile
end _TestOpenPrintingBadDest

on TestOpenPrintingBadDest
   TestAssertThrow "open printing to bad dest throws", \
      _TestOpenPrintingBadDest, the long id of me, \
      EE_PRINT_UNKNOWNDST
end TestOpenPrintingBadDest

-- OXT-Beyond: the printer's settings that are text (the printerOutput's
-- file, the printTitle, the printCommand and the printFontTable) and its
-- printRanges, each set again. The engine freed the text with delete when
-- malloc had made it, and the ranges with delete when new[] had: harmless
-- with the allocators the engine runs on, so these results are the ones an
-- older engine gives, but an engine built with AddressSanitizer ended on
-- each (.github/workflows/asan.yml runs these tests on one every night).
on TestThePrinterSettingsCanBeSetAgain
   TestSkipIfNot "desktop"

   local tOutput, tTitle, tCommand, tFontTable, tRanges, tFolder
   put the printerOutput into tOutput
   put the printTitle into tTitle
   put the printCommand into tCommand
   put the printFontTable into tFontTable
   put the printRanges into tRanges
   put TestGetTestBuildFolder() into tFolder

   set the printerOutput to "file:" & tFolder & "/first.ps"
   set the printerOutput to "file:" & tFolder & "/second.ps"
   TestAssert "the printerOutput set last", the printerOutput is "file:" & tFolder & "/second.ps"
   set the printTitle to "One"
   set the printTitle to "Two"
   TestAssert "the printTitle set last", the printTitle is "Two"
   set the printCommand to "lpr"
   set the printCommand to "lp -d office"
   TestAssert "the printCommand set last", the printCommand is "lp -d office"
   set the printCommand to empty
   TestAssert "the printCommand emptied", the printCommand is empty
   set the printFontTable to "Helvetica Helvetica"
   set the printFontTable to "Times Times-Roman"
   TestAssert "the printFontTable set last", the printFontTable is "Times Times-Roman"
   set the printRanges to "1-2"
   set the printRanges to "3,5-6"
   TestAssert "the printRanges set last", the printRanges is "3,5-6"
   set the printRanges to "all"
   TestAssert "the printRanges back to all", the printRanges is "all"

   set the printerOutput to tOutput
   set the printTitle to tTitle
   set the printCommand to tCommand
   set the printFontTable to tFontTable
   set the printRanges to tRanges
   TestAssert "the printerOutput as it was", the printerOutput is tOutput
end TestThePrinterSettingsCanBeSetAgain

private function _PrintRanges pRanges
   set the printRanges to pRanges
   return the printRanges
end _PrintRanges

-- OXT-Beyond: a list that ends in a page of its own, after a comma. The
-- engine read that page again for ever ("1,2"), or ended when the list was
-- that page alone ("5").
on TestThePrintRangesWithSinglePages
   TestSkipIfNot "desktop"

   local tRanges
   put the printRanges into tRanges
   TestAssertIs "one page", _PrintRanges("5"), "5"
   TestAssertIs "two pages", _PrintRanges("1,5"), "1,5"
   TestAssertIs "two pages that follow each other", _PrintRanges("1,2"), "1-2"
   TestAssertIs "three pages", _PrintRanges("2,4,6"), "2,4,6"
   TestAssertIs "a range and a page", _PrintRanges("3-4,9"), "3-4,9"
   TestAssertIs "a page and a range", _PrintRanges("1,3-4"), "1,3-4"
   TestAssertIs "the dictionary's example", _PrintRanges("1-5,10,12-20"), "1-5,10,12-20"
   TestAssertIs "spaces", _PrintRanges(" 1 - 3 , 5"), "1-3,5"
   set the printRanges to "1-2"
   TestAssertIs "all of them", _PrintRanges("all"), "all"
   set the printRanges to tRanges
end TestThePrintRangesWithSinglePages

command _TestPrintRangesThatAreNone pRanges
   set the printRanges to pRanges
end _TestPrintRangesThatAreNone

-- OXT-Beyond: "x-1" was taken, with whatever was in memory for the "x".
on TestThePrintRangesThatAreNone
   TestSkipIfNot "desktop"

   local tRanges, tBad
   put the printRanges into tRanges
   set the printRanges to "3-4"
   set the itemDelimiter to "|"
   repeat for each item tBad in "x|1-x|x-1|x-1,2|1,x|1,x-3|1-2-3"
      TestAssertThrow "an error for" && quote & tBad & quote, \
            "_TestPrintRangesThatAreNone", the long id of me, "EE_PROPERTY_BADPRINTPROP", tBad
   end repeat
   TestAssertIs "the printRanges are as they were", the printRanges, "3-4"
   set the printRanges to tRanges
end TestThePrintRangesThatAreNone
