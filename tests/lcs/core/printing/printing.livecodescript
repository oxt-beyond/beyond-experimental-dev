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
-- them. Each link is an annotation (/Subtype /Link) of the PDF with its URL.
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
   TestAssert "the pdf links three times to its first url", _TestCountOf("/URI (https://openxtalk.org/)", tData) is 3
   TestAssert "the pdf links once to its second url", _TestCountOf("/URI (https://github.com/)", tData) is 1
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
   TestAssert "the pdf links to each of the field's urls", \
         _TestCountOf("/URI (https://github.com/)", tData) is 1 and _TestCountOf("/URI (https://openxtalk.org/)", tData) is 1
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

-- OXT-Beyond: the texts of a PDF, which are those of the options of 'open
-- printing to pdf', of bookmarks, of anchors and of links (a field's too),
-- have any characters. Until 2026-12 the engine gave the PDF printer native
-- text, so a title in another alphabet became question marks, and an accent
-- in a bookmark made the whole print fail.
on TestPDFPrinterTextsHaveAnyCharacters
   TestSkipIfNot "external", "revpdfprinter"

   local tFile, tStack, tText, tEscaped, tOptions, tData, tOpenResult, tCloseResult
   put TestGetTestBuildFolder() & slash & "test-texts.pdf" into tFile
   if there is a file tFile then
      delete file tFile
   end if
   -- (Latin with an accent, Greek, Japanese, and a smiley outside the BMP)
   put "Caf" & numToCodepoint(0xE9) & numToCodepoint(0x3A9) & numToCodepoint(0x65E5) & numToCodepoint(0x1F600) into tText
   put "Caf%C3%A9%CE%A9%E6%97%A5%F0%9F%98%80" into tEscaped
   create stack
   put it into tStack
   set the defaultStack to the short name of tStack
   create field "Links"
   set the rect of field "Links" to 20, 20, 380, 80
   set the text of field "Links" to "web and anchor"
   set the textStyle of word 1 of field "Links" to "link"
   set the linkText of word 1 of field "Links" to "https://example.com/field/" & tText
   set the textStyle of word 3 of field "Links" to "link"
   set the linkText of word 3 of field "Links" to tText

   put tText into tOptions["title"]
   put "An (author) \ with" && quote & "marks" & quote into tOptions["Author"]
   put tText into tOptions["Key" && tText]
   open printing to pdf tFile with options tOptions
   put the result into tOpenResult
   print anchor tText at 10, 20
   print link to anchor tText with rect 10, 100, 200, 140
   print link to url "https://example.com/" & tText with rect 10, 150, 200, 190
   print bookmark tText
   print bookmark "A (bookmark) \ in ASCII"
   print card 1 of tStack
   close printing
   put the result into tCloseResult

   TestAssert "a pdf with texts of any characters prints", \
         there is a file tFile and tOpenResult is empty and tCloseResult is empty
   put URL ("binfile:" & tFile) into tData
   TestAssert "the pdf has the title", tData contains "/Title" && _TestPDFText(tText) & lf & "   /Author"
   TestAssert "the pdf has the author", \
         tData contains "/Author (An \(author\) \\ with" && quote & "marks" & quote & ")"
   TestAssert "the pdf has the entry of its own", \
         tData contains "/Key#20Caf#C3#A9#CE#A9#E6#97#A5#F0#9F#98#80" && _TestPDFText(tText)
   TestAssert "the pdf has the bookmark of any characters", \
         tData contains "<< /Title" && _TestPDFText(tText) & lf & "   /Parent"
   TestAssert "the pdf has the bookmark in ASCII", \
         tData contains "<< /Title (A \(bookmark\) \\ in ASCII)" & lf & "   /Parent"
   TestAssert "the pdf has the anchor", tData contains _TestPDFText(tText) && "["
   TestAssert "a link and the field's link go to the anchor", \
         _TestCountOf("/Dest" && _TestPDFText(tText), tData) is 2
   TestAssert "the pdf links to the url", tData contains "/URI (https://example.com/" & tEscaped & ")"
   TestAssert "the pdf has the field's url", tData contains "/URI (https://example.com/field/" & tEscaped & ")"
   delete file tFile
   delete stack tStack
end TestPDFPrinterTextsHaveAnyCharacters

-- OXT-Beyond: the letters of a PDF have the text that they were printed from
-- behind them, which is what is copied, searched for and read aloud. An "e"
-- with an accent of its own is drawn as the one letter that has both, or as
-- two, and has its own two characters behind it all the same. (cairo writes
-- those from PDF 1.5 on.) The document's objects are in the open, so scripts
-- can look for them.
on TestPDFPrinterTextBehindTheLetters
   TestSkipIfNot "external", "revpdfprinter"

   local tFile, tStack, tFont, tData, tDrawing
   put TestGetTestBuildFolder() & slash & "test-behind.pdf" into tFile
   create stack
   put it into tStack
   set the defaultStack to the short name of tStack
   create field "Words"
   set the rect of field "Words" to 20, 20, 380, 80
   -- (in a font that has the accent too, or it comes from another)
   repeat for each item tFont in "DejaVu Sans,Liberation Sans,Noto Sans,Roboto,Arial"
      if tFont is among the lines of the fontNames or the platform is "Win32" and tFont is "Arial" then
         set the textFont of field "Words" to tFont
         exit repeat
      end if
   end repeat
   set the text of field "Words" to numToCodepoint(0xE9) && "e" & numToCodepoint(0x301)
   open printing to pdf tFile
   print card 1 of tStack
   close printing

   TestAssert "a card with an accent of its own printed to pdf", there is a file tFile
   put URL ("binfile:" & tFile) into tData
   put _TestPDFDrawing(tData) into tDrawing
   TestAssert "the pdf has the two characters behind the letter", \
         _TestCountOf("/ActualText <feff00650301>", tDrawing) is 1
   TestAssert "the pdf's objects are in the open", tData begins with "%PDF-1.5" & lf \
         and tData contains lf & "xref" & lf and not (tData contains "/ObjStm")
   delete file tFile
   delete stack tStack
end TestPDFPrinterTextBehindTheLetters

-- OXT-Beyond: an option is the text of its value: of a number, true or
-- false that the script computed, and of binary data. An option of these
-- made the whole print fail until 2026-12, and so did one that is an
-- array, which has no text and is as an empty one.
on TestPDFPrinterOptionsOfEveryKind
   TestSkipIfNot "external", "revpdfprinter"

   local tFile, tStack, tOptions, tData, tResult
   put TestGetTestBuildFolder() & slash & "test-options.pdf" into tFile
   if there is a file tFile then
      delete file tFile
   end if
   create stack
   put it into tStack

   put 5 + 0.5 into tOptions["title"]
   put 1 + 1 into tOptions["Subject"]
   put (1 is 1) into tOptions["keywords"]
   put numToByte(65) & numToByte(66) into tOptions["Creator"]
   put "text" into tOptions["Producer"]
   put "x" into tOptions["Author"]["y"]
   open printing to pdf tFile with options tOptions
   print card 1 of tStack
   close printing
   put the result into tResult

   TestAssert "a pdf with options of every kind prints", there is a file tFile and tResult is empty
   put URL ("binfile:" & tFile) into tData
   TestAssert "an option that is a number", tData contains "/Title (5.5)"
   TestAssert "an option that is a whole number", tData contains "/Subject (2)"
   TestAssert "an option that is true", tData contains "/Keywords (true)"
   TestAssert "an option that is binary data", tData contains "/Creator (AB)"
   TestAssert "an option that is a text", tData contains "/Producer (text)"
   TestAssert "an option that is an array", tData contains "/Author ()"
   delete file tFile
   delete stack tStack
end TestPDFPrinterOptionsOfEveryKind

-- OXT-Beyond: an option can have a name of its own. Until 2026-12 the PDF
-- printer read past the end of its list of known names for one, which ended
-- the engine on Windows.
on TestPDFPrinterOptionsWithNamesOfTheirOwn
   TestSkipIfNot "external", "revpdfprinter"

   local tFile, tStack, tOptions, tData, tResult
   put TestGetTestBuildFolder() & slash & "test-own-options.pdf" into tFile
   if there is a file tFile then
      delete file tFile
   end if
   create stack
   put it into tStack

   put "Mine" into tOptions["My Key"]
   put "Seven" into tOptions["Edition"]
   put "Known" into tOptions["Title"]
   open printing to pdf tFile with options tOptions
   print card 1 of tStack
   close printing
   put the result into tResult

   TestAssert "a pdf with options of its own prints", there is a file tFile and tResult is empty
   put URL ("binfile:" & tFile) into tData
   TestAssert "an option with a name of its own", tData contains "/Edition (Seven)"
   TestAssert "one with a space in its name", tData contains "/My#20Key (Mine)"
   TestAssert "a known one beside them", tData contains "/Title (Known)"
   delete file tFile
   delete stack tStack
end TestPDFPrinterOptionsWithNamesOfTheirOwn

-- OXT-Beyond: a bookmark can be at most one level deeper than the one
-- before it, so one that asks for more is one deeper (as the first, which
-- has none before it, is at the top). Until 2026-12 one that asked for more
-- made the whole print fail.
on TestPDFPrinterBookmarkLevels
   TestSkipIfNot "external", "revpdfprinter"

   local tFile, tStack, tData, tResult
   put TestGetTestBuildFolder() & slash & "test-levels.pdf" into tFile
   if there is a file tFile then
      delete file tFile
   end if
   create stack
   put it into tStack

   open printing to pdf tFile
   print bookmark "First" with level 2
   print bookmark "Child" with level 2
   print bookmark "Grandchild" with level 7
   print bookmark "Its sibling"
   print bookmark "Second child" with level 2 initially closed
   print bookmark "Hidden" with level 3
   print bookmark "Last" with level 1
   print card 1 of tStack
   close printing
   put the result into tResult

   TestAssert "a pdf with bookmarks of any levels prints", there is a file tFile and tResult is empty
   put URL ("binfile:" & tFile) into tData
   TestAssert "the first bookmark is at the top", _TestPDFParent("First", tData) is empty
   TestAssert "a bookmark one level deeper", _TestPDFParent("Child", tData) is "First"
   TestAssert "a bookmark that asks for five levels more is one deeper", _TestPDFParent("Grandchild", tData) is "Child"
   TestAssert "a bookmark with no level is at that of the one before", _TestPDFParent("Its sibling", tData) is "Child"
   TestAssert "a bookmark one level up", _TestPDFParent("Second child", tData) is "First"
   TestAssert "a bookmark in a closed one", _TestPDFParent("Hidden", tData) is "Second child"
   TestAssert "a bookmark back at the top", _TestPDFParent("Last", tData) is empty
   TestAssert "a closed bookmark counts what it hides as less than none", \
         _TestPDFObjectOf("Second child", tData) contains "/Count -1"
   delete file tFile
   delete stack tStack
end TestPDFPrinterBookmarkLevels

-- OXT-Beyond: links, anchors and bookmarks are where the script puts them
-- on their own page, whatever the sizes of the pages before and after it.
on TestPDFPrinterPlacesOnPagesOfTwoSizes
   TestSkipIfNot "external", "revpdfprinter"

   local tFile, tStack, tData, tSize, tResult
   put TestGetTestBuildFolder() & slash & "test-sizes.pdf" into tFile
   if there is a file tFile then
      delete file tFile
   end if
   create stack
   put it into tStack
   set the defaultStack to the short name of tStack
   put the printPaperSize into tSize

   set the printPaperSize to 300, 400
   open printing to pdf tFile
   print anchor "low" at 10, 100
   print bookmark "Low" at 20, 110
   print link to anchor "high" with rect 10, 20, 110, 50
   print card 1 of tStack
   set the printPaperSize to 500, 900
   print break
   print anchor "high" at 30, 200
   print bookmark "High" at 40, 210
   print link to anchor "low" with rect 10, 20, 110, 50
   print link to anchor "nowhere" with rect 10, 60, 110, 90
   print card 1 of tStack
   close printing
   put the result into tResult
   set the printPaperSize to tSize

   TestAssert "a pdf with pages of two sizes prints", there is a file tFile and tResult is empty
   put URL ("binfile:" & tFile) into tData
   TestAssert "the pages have their sizes", \
         tData contains "/MediaBox [ 0 0 300 400 ]" and tData contains "/MediaBox [ 0 0 500 900 ]"
   TestAssert "the anchor of the first page", tData contains "/XYZ 10 300 0]"
   TestAssert "the bookmark of the first page", _TestPDFObjectOf("Low", tData) contains "/XYZ 20 290 0]"
   TestAssert "the link of the first page", tData contains "/Rect [ 10 350 110 380 ]"
   TestAssert "the anchor of the second page", tData contains "/XYZ 30 700 0]"
   TestAssert "the bookmark of the second page", _TestPDFObjectOf("High", tData) contains "/XYZ 40 690 0]"
   TestAssert "the link of the second page", tData contains "/Rect [ 10 850 110 880 ]"
   TestAssert "a link to an anchor that there is not", tData contains "/Rect [ 10 810 110 840 ]"
   delete file tFile
   delete stack tStack
end TestPDFPrinterPlacesOnPagesOfTwoSizes

-- OXT-Beyond: a group in a group, each with a blendLevel of its own. The
-- PDF printer kept one blendLevel for both, the inner one's.
on TestPDFPrinterGroupsInGroups
   TestSkipIfNot "external", "revpdfprinter"

   local tFile, tStack, tData, tResult
   put TestGetTestBuildFolder() & slash & "test-groups.pdf" into tFile
   if there is a file tFile then
      delete file tFile
   end if
   create stack
   put it into tStack
   set the defaultStack to the short name of tStack
   create group "Outer"
   create group "Inner" in group "Outer"
   create graphic "Red" in group "Inner" of group "Outer"
   set the style of graphic "Red" to "rectangle"
   set the filled of graphic "Red" to true
   set the backgroundColor of graphic "Red" to "red"
   set the rect of graphic "Red" to 20, 20, 120, 120
   set the blendLevel of group "Inner" of group "Outer" to 40
   set the blendLevel of group "Outer" to 80
   open printing to pdf tFile
   print card 1 of tStack
   close printing
   put the result into tResult

   TestAssert "a pdf with a group in a group prints", there is a file tFile and tResult is empty
   put URL ("binfile:" & tFile) into tData
   TestAssert "the inner group's blendLevel", tData contains "/ca 0.6 "
   TestAssert "the outer group's blendLevel", tData contains "/ca 0.2 "
   delete file tFile
   delete stack tStack
end TestPDFPrinterGroupsInGroups

-- OXT-Beyond: beside a graphic of any ink, what is text on the card is text
-- in the PDF, so that it can be selected and searched for. PDF has no words
-- for some of the inks: a page with one of these can only go into the file as
-- a picture, with all its text, unless the PDF printer says it otherwise.
-- (An opaque graphic of the ink blendSrc takes away what is below it on the
-- whole page, as it always did in a PDF.)
on TestPDFPrinterTextBesideInks
   TestSkipIfNot "external", "revpdfprinter"

   local tFile, tStack, tName, tTop, tInk, tPrinted, tResult
   put TestGetTestBuildFolder() & slash & "test-inks.pdf" into tFile
   create stack
   put it into tStack
   set the defaultStack to the short name of tStack
   put 20 into tTop
   repeat for each item tName in "Under,Over"
      create field tName
      set the rect of field tName to 20, tTop, 380, tTop + 40
      set the text of field tName to tName
      add 200 to tTop
      if tName is "Under" then
         create graphic "Ink"
         set the style of graphic "Ink" to "rectangle"
         set the filled of graphic "Ink" to true
         set the backgroundColor of graphic "Ink" to "red"
         set the rect of graphic "Ink" to 40, 100, 200, 180
      end if
   end repeat

   repeat for each item tInk in "srcCopy,blendClear,blendSrc,blendDst,blendSrcOver,blendDstOut,blendMultiply,blendDodge"
      set the ink of graphic "Ink" to tInk
      if there is a file tFile then
         delete file tFile
      end if
      open printing to pdf tFile
      print card 1 of tStack
      close printing
      if the result is not empty then
         put tInk & ":" && the result & return after tResult
      end if
      -- (each text ends so, or with Tj)
      put tInk && _TestCountOf("TJ" & lf & "ET" & lf, _TestPDFDrawing(URL ("binfile:" & tFile))) & comma after tPrinted
   end repeat

   TestAssert "a page with a graphic of any ink prints", tResult is empty
   TestDiagnostic "texts in the pdf:" && tPrinted
   TestAssert "the text on it is text in the pdf", tPrinted is \
         "srcCopy 2,blendClear 2,blendSrc 1,blendDst 2,blendSrcOver 2,blendDstOut 2,blendMultiply 2,blendDodge 2,"
   delete file tFile
   delete stack tStack
end TestPDFPrinterTextBesideInks

-- OXT-Beyond: a printed page leaves the fonts as they are. On Linux the
-- engine reads the height of a font from a face that it shares with the PDF
-- printer, which had set it to another size: a font first asked for after a
-- page had been printed was 1 pixel high, or 2048, and its lines were drawn
-- above their field, on the next pages and in windows. (A family's bold font
-- and the face "<family> Bold" are one font by two names, so the second can
-- be asked for after the page.)
on TestPDFPrinterLeavesTheFontsAsTheyAre
   TestSkipIfNot "external", "revpdfprinter"

   local tFamilies, tFaces, tFace, tFamily, tCount, tHeights, tWrong
   put the fontNames into tFamilies
   put 0 into tCount
   repeat for each line tFace in fontNames("faces")
      if tFace is among the lines of tFamilies then next repeat
      if not (tFace ends with " Bold") then next repeat
      put char 1 to -6 of tFace into tFamily
      if tFamily is not among the lines of tFamilies then next repeat
      add 1 to tCount
      put tFamily & return after tFaces
      if tCount is 6 then exit repeat
   end repeat
   if tCount is 0 then
      TestSkip "a font asked for after a page was printed has its own height", "no family here has a bold face"
      exit TestPDFPrinterLeavesTheFontsAsTheyAre
   end if

   create stack
   set the defaultStack to the short name of it
   repeat for each line tFamily in tFaces
      create field tFamily
      set the fixedLineHeight of field tFamily to false
      set the textFont of field tFamily to tFamily
      set the textStyle of field tFamily to "bold"
      set the textSize of field tFamily to 23
      put "Printed" into field tFamily
      put the formattedHeight of field tFamily into tHeights[tFamily]
   end repeat
   open printing to pdf TestGetTestBuildFolder() & slash & "test-fonts-kept.pdf"
   print this card
   print break
   print this card
   close printing
   repeat for each line tFamily in tFaces
      set the textStyle of field tFamily to empty
      set the textFont of field tFamily to tFamily && "Bold"
      if the formattedHeight of field tFamily is not tHeights[tFamily] then
         put tFamily && "Bold:" && the formattedHeight of field tFamily && "for" && tHeights[tFamily] & "; " after tWrong
      end if
   end repeat
   TestDiagnostic tWrong
   TestAssert "a font asked for after a page was printed has its own height", tWrong is empty
end TestPDFPrinterLeavesTheFontsAsTheyAre

-- OXT-Beyond: each text of a document is in its own font. On Linux the PDF
-- printer knew a font by its address, and kept only the first size of each
-- from being freed. The next font could be put at the address of one that was
-- gone, and was taken for it: its text came out in that font, as other
-- letters. After many sizes of one font, most of the others did.
on TestPDFPrinterManySizesThenOtherFonts
   TestSkipIfNot "external", "revpdfprinter"

   local tFile, tFonts, tFont, tFound, tName, tMissing, tCount
   put TestGetTestBuildFolder() & slash & "test-sizes.pdf" into tFile
   put the fontNames into tFonts
   filter tFonts without empty
   filter tFonts without "(*"
   sort lines of tFonts
   put line 1 to 16 of tFonts into tFonts

   create stack
   set the defaultStack to the short name of it
   create field "Words"
   put "a" into field "Words"
   set the textFont of field "Words" to line 1 of tFonts
   open printing to pdf tFile
   repeat with tSize = 10 to 229
      set the textSize of field "Words" to tSize
      print this card
   end repeat
   set the textSize of field "Words" to 12
   repeat for each line tFont in tFonts
      set the textFont of field "Words" to tFont
      print this card
   end repeat
   close printing
   put _TestPDFFonts(tFile) into tFound

   -- what each is called in a document of its own
   put 0 into tCount
   repeat for each line tFont in tFonts
      set the textFont of field "Words" to tFont
      open printing to pdf tFile
      print this card
      close printing
      repeat for each line tName in _TestPDFFonts(tFile)
         add 1 to tCount
         if tName is not among the lines of tFound then put tFont && "(" & tName & "); " after tMissing
      end repeat
   end repeat
   if tCount is 0 and the platform is not "Linux" then
      -- (as on Windows, where the engine knows no fonts by name when it has no
      -- windows, and PDFs have fonts that cairo makes of the letters' outlines)
      TestSkip "the fonts after many sizes of one are in the document", "no font here has its own name in a PDF"
      exit TestPDFPrinterManySizesThenOtherFonts
   end if
   TestDiagnostic tCount && "fonts; not in the document:" && tMissing
   TestAssert "the fonts after many sizes of one are in the document", tCount > 0 and tMissing is empty
end TestPDFPrinterManySizesThenOtherFonts

-- The names of the fonts in a PDF, without the six letters and the plus sign
-- that a part of a font has before it, and without those that cairo made up
private function _TestPDFFonts pFile
   local tData, tAt, tFound, tName, tNames
   put url ("binfile:" & pFile) into tData
   put 0 into tAt
   repeat forever
      put byteOffset("/BaseFont /", tData, tAt) into tFound
      if tFound is 0 then exit repeat
      add tFound + 10 to tAt
      put word 1 of line 1 of (byte tAt + 1 to tAt + 100 of tData) into tName
      if char 7 of tName is "+" then delete char 1 to 7 of tName
      if tName begins with "CairoFont" or tName is among the lines of tNames then next repeat
      put tName & return after tNames
   end repeat
   return tNames
end _TestPDFFonts

-- The text of a PDF: in brackets if it is ASCII (with none to escape), or
-- else UTF-16 in hexadecimal
private function _TestPDFText pText
   local tHex, tByte
   if the number of bytes of textEncode(pText, "UTF-8") is the number of chars of pText then
      return "(" & pText & ")"
   end if
   put "<FEFF" into tHex
   repeat for each byte tByte in textEncode(pText, "UTF-16BE")
      put format("%02X", byteToNum(tByte)) after tHex
   end repeat
   return tHex & ">"
end _TestPDFText

-- What a PDF's streams say, which is how its pages are drawn. Each is packed
-- as a file of gzip is, but for the header and what comes after it. That is
-- a checksum, which 'decompress' does not look at, and the length: more than
-- there is does no harm.
private function _TestPDFDrawing pData
   local tAt, tFound, tLength, tStream, tDrawing
   put 0 into tAt
   repeat
      put byteOffset("/Filter /FlateDecode", pData, tAt) into tFound
      if tFound is 0 then exit repeat
      add tFound to tAt
      put byteOffset(">>" & lf & "stream" & lf, pData, tAt) into tFound
      if tFound is 0 then exit repeat
      add tFound + 9 to tAt
      put byteOffset(lf & "endstream", pData, tAt) into tLength
      if tLength is 0 then exit repeat
      -- (without zlib's own two bytes before it and four after it)
      put binaryEncode("H*", "1f8b0800000000000003") & byte tAt + 3 to tAt + tLength - 5 of pData \
            & binaryEncode("ii", 0, 100000) into tStream
      put decompress(tStream) after tDrawing
      add tLength to tAt
   end repeat
   return tDrawing
end _TestPDFDrawing

-- The object of a PDF that has a title, from its number to its end
private function _TestPDFObjectOf pTitle, pData
   local tEnd, tStart, tNext
   put offset("<< /Title" && _TestPDFText(pTitle) & lf, pData) into tEnd
   if tEnd is 0 then
      return empty
   end if
   add offset("endobj", pData, tEnd) to tEnd
   put 0 into tStart
   repeat
      put offset(" 0 obj" & lf, pData, tStart) into tNext
      if tNext is 0 or tStart + tNext > tEnd then
         exit repeat
      end if
      add tNext to tStart
   end repeat
   repeat while tStart > 1 and byte tStart - 1 of pData is a number
      subtract 1 from tStart
   end repeat
   return byte tStart to tEnd of pData
end _TestPDFObjectOf

-- The title of the bookmark that a bookmark is in, empty if it is at the top
private function _TestPDFParent pTitle, pData
   local tObject, tNumber, tParent
   put _TestPDFObjectOf(pTitle, pData) into tObject
   if tObject is empty then
      return "no bookmark" && pTitle
   end if
   put word 1 of (byte offset("/Parent", tObject) + 7 to -1 of tObject) into tNumber
   put offset(lf & tNumber && "0 obj" & lf & "<< /Title (", pData) into tParent
   if tParent is 0 then
      return empty
   end if
   put byte tParent to -1 of pData into tObject
   return byte offset("(", tObject) + 1 to offset(")", tObject) - 1 of tObject
end _TestPDFParent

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

-- OXT-Beyond: the printTitle keeps any characters. It was kept as native
-- text, so those of another alphabet became question marks.
on TestThePrintTitleHasAnyCharacters
   TestSkipIfNot "desktop"

   local tTitle, tText
   put the printTitle into tTitle
   put "Caf" & numToCodepoint(0xE9) & numToCodepoint(0x3A9) & numToCodepoint(0x65E5) & numToCodepoint(0x1F600) into tText
   set the printTitle to tText
   TestAssert "the printTitle has the characters that it was set to", the printTitle is tText
   set the printTitle to empty
   TestAssert "the printTitle can be made empty", the printTitle is empty
   set the printTitle to tTitle
end TestThePrintTitleHasAnyCharacters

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
