script "OXTDrawingDiff"
/*
Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

-- Run by tools/ci/drawing_diff.py in a standalone engine, once in the
-- engine before a change and once in the engine after it. It makes the
-- same text and the same shapes in each, and writes what a script can
-- measure of them and a picture of each into $OXT_DRAWING_OUT:
--
--   metrics.txt   one line per measurement: "M", the case, the property
--                 and its value (returns in a value written as "|")
--   <case>.png    export snapshot of the case's card
--   <case>.pdf    the same card printed ("open printing to pdf"), and what
--                 only a PDF has: pages, links, bookmarks (pdfCases)
--   log.txt       INFO and ERROR lines, and DONE with the count of cases
--                 and that of PDFs when every one was made
--
-- With the name of a Windows printer that prints into files in
-- $OXT_DRAWING_PRINTER, it prints the cards of the cases with that instead,
-- a page each, and makes nothing else of them (drawing_diff_printer.py). It
-- does so once, for the kind of page that $OXT_DRAWING_PRINTED names:
--
--   printed.pdf         the cards
--   printed-ideal.pdf   the same, with the stack's formatForPrinting set
--   log.txt             PAGE, the page's number and the case, and DONE
--
-- The Python script compares two such folders. This script decides
-- nothing: it must only make the same cases in the same order whatever
-- engine runs it, so it uses nothing that came after LiveCode 9.6.3.
--
-- In the web engine and on Android there is no $OXT_DRAWING_OUT: see
-- onTheWeb and onAndroid below for where the same lines and pictures go.
--
-- The fonts are loaded from $OXT_DRAWING_FONTS (a return-delimited list of
-- font files of the repository), so that both engines measure the same
-- outlines whatever fonts the machine has. One case of each sample is also
-- made in the engine's own default font, which is the machine's: the two
-- engines run on the same machine, so it must agree too. The pictures that
-- are printed from their files are in $OXT_DRAWING_PICTURES, listed so too.

constant kCardWidth = 420
constant kCardHeight = 300
constant kFieldWidth = 300

local sCases, sPrinted

-- How many pages the printer has, or empty when the cards go to none
local sPages

-- The cases are made twice where the engine prints PDFs: first each one is
-- measured and drawn, and when that is done with all of them each is made
-- again and printed. Up to 0.2.10 a font of Linux that was used for the
-- first time after something had been printed had the height of another, so
-- what is measured must not come after what is printed.
local sPrinting

-- In the web engine there is no folder to write into that anything outside
-- the page can read, so there every line and every picture goes to stdout
-- (the page's console), which tools/ci/drawing_diff_web.py turns back into
-- the same files:
--    DRAWING LOG <line of log.txt>
--    DRAWING M <case> <prop> <value>
--    DRAWING PNG <case> <the picture, base64 on one line>
function onTheWeb
   return the platform is "HTML5" or the platform is "web"
end onTheWeb

-- On Android (tools/ci/drawing_diff_android.py) the files are written as
-- on the desktop, into drawing-out in the app's own documents folder,
-- which the Python script reads back from the device.
function onAndroid
   return the platform is "android"
end onAndroid

-- The name a font of the cases goes by on this platform. Android's engine
-- knows a font of the package by the full name in its file ("Arimo Bold")
-- and by the family and style, so the families are as elsewhere; the
-- combined Droid Sans is "Droid Sans" in its file, which is what the
-- engine there knows it by (and takes before the device's own).
function fontNamed pFont
   if onAndroid() and pFont is "Droid Sans Combined" then
      return "Droid Sans"
   end if
   return pFont
end fontNamed

function outFolder
   if onAndroid() then
      return specialFolderPath("documents") & "/drawing-out"
   end if
   return $OXT_DRAWING_OUT
end outFolder

command webLine pText
   write textEncode(pText & return, "UTF-8") to stdout
end webLine

command logLine pText
   if onTheWeb() then
      webLine "DRAWING LOG" && pText
   else
      put pText & return after URL ("binfile:" & outFolder() & "/log.txt")
   end if
end logLine

command metric pCase, pName, pValue
   if sPages is not empty then
      exit metric
   end if
   -- (the second time all is measured already, but for what only a PDF has)
   if sPrinting and pName is not "printed" and not (pCase begins with "pdf-") then
      exit metric
   end if
   replace return with "|" in pValue
   if onTheWeb() then
      webLine "DRAWING M" && pCase && pName && pValue
   else
      put "M" && pCase && pName && pValue & return after URL ("binfile:" & outFolder() & "/metrics.txt")
   end if
end metric

-- What the desktop's theme draws of a case's picture: areas, each "left,
-- top,right,bottom", with ";" between them. Two engines whose themes are
-- not the same (a GTK 2 and a GTK 3 build) are compared with
-- drawing_diff.py's --other-theme, which lets pixels differ there and
-- nowhere else. The areas are measurements themselves, so both engines
-- must give the same.
command themedAreas pCase, pAreas
   metric pCase, "themedAreas", pAreas
end themedAreas

-- The four sides of a rect's frame, so many pixels wide, as areas
function frameAreas pRect, pWidth
   local tLeft, tTop, tRight, tBottom
   put item 1 of pRect into tLeft
   put item 2 of pRect into tTop
   put item 3 of pRect into tRight
   put item 4 of pRect into tBottom
   return tLeft & comma & tTop & comma & tRight & comma & (tTop + pWidth) & ";" & \
         tLeft & comma & (tBottom - pWidth) & comma & tRight & comma & tBottom & ";" & \
         tLeft & comma & tTop & comma & (tLeft + pWidth) & comma & tBottom & ";" & \
         (tRight - pWidth) & comma & tTop & comma & tRight & comma & tBottom
end frameAreas

-- The samples: a name and the text, as numToCodepoint lists where the
-- text is not ASCII, so that this file stays ASCII
function sampleText pName
   local tText, tCode
   switch pName
      case "latin"
         return "The quick brown fox jumps over the lazy dog, 0123456789 times; AVATAR Wave fi fl ffi."
      case "accents"
         put "0xE9,0xE8,0xEA,0xEB,0x20,0xE0,0xE2,0xE4,0x20,0xF1,0x20,0xFC,0xF6,0xDF,0x20,0xC5,0xF8,0xE6,0x20,0x159,0x17E,0x10D,0x20,0x65,0x301,0x20,0x61,0x308" into tCode
         break
      case "greek"
         put "0x39A,0x3B1,0x3BB,0x3B7,0x3BC,0x3AD,0x3C1,0x3B1,0x20,0x3BA,0x3CC,0x3C3,0x3BC,0x3B5,0x2C,0x20,0x3B1,0x3B2,0x3B3,0x3B4,0x3B5,0x20,0x3A9,0x3C9" into tCode
         break
      case "cyrillic"
         put "0x41F,0x440,0x438,0x432,0x435,0x442,0x2C,0x20,0x43C,0x438,0x440,0x21,0x20,0x416,0x449,0x44D,0x44E,0x44F,0x20,0x401,0x451" into tCode
         break
      case "arabic"
         put "0x645,0x631,0x62D,0x628,0x627,0x20,0x628,0x627,0x644,0x639,0x627,0x644,0x645,0x20,0x31,0x32,0x33,0x20,0x644,0x627" into tCode
         break
      case "hebrew"
         put "0x5E9,0x5DC,0x5D5,0x5DD,0x20,0x5E2,0x5D5,0x5DC,0x5DD,0x20,0x31,0x32,0x33,0x20,0x5D0,0x5D1,0x5D2" into tCode
         break
      case "devanagari"
         put "0x928,0x92E,0x938,0x94D,0x924,0x947,0x20,0x926,0x941,0x928,0x93F,0x92F,0x93E,0x20,0x915,0x94D,0x937" into tCode
         break
      case "thai"
         put "0xE2A,0xE27,0xE31,0xE2A,0xE14,0xE35,0xE0A,0xE32,0xE27,0xE42,0xE25,0xE01,0x20,0xE19,0xE49,0xE33" into tCode
         break
      case "cjk"
         put "0x4F60,0x597D,0xFF0C,0x4E16,0x754C,0x3002,0x3053,0x3093,0x306B,0x3061,0x306F,0x20,0xD55C,0xAE00" into tCode
         break
      case "emoji"
         put "0x61,0x1F600,0x62,0x20,0x1F44D,0x1F3FD,0x20,0x1F1EC,0x1F1E7,0x20,0x2764,0xFE0F" into tCode
         break
      case "mixed"
         put "0x41,0x62,0x63,0x20,0x5D0,0x5D1,0x5D2,0x20,0x64,0x65,0x66,0x20,0x645,0x631,0x20,0x31,0x32,0x33,0x20,0x67,0x68,0x69" into tCode
         break
      case "nofont"
         -- Letters that Unicode does not have: no font has them, whatever fonts
         -- a computer has. The last of them is between two Hebrew letters.
         put "0x41,0x378,0x42,0x20,0x379,0x530,0x20,0x43,0x20,0x5D0,0x5FF,0x5D1" into tCode
         break
      case "tabs"
         return "one" & tab & "two" & tab & "three" & return & "a longer first" & tab & "b" & tab & "c"
      case "long"
         return "Supercalifragilisticexpialidocious-pneumonoultramicroscopicsilicovolcanoconiosis and a URL: https://example.org/a/very/long/path/that/does/not/break/anywhere?with=a&query=string"
      default
         return pName
   end switch
   local tItem
   repeat for each item tItem in tCode
      put numToCodepoint(tItem) after tText
   end repeat
   -- Twice with a space, so that there is something to wrap
   return tText && tText && tText
end sampleText

function sampleNames
   return "latin,accents,greek,cyrillic,arabic,hebrew,devanagari,thai,cjk,emoji,mixed,nofont,tabs,long"
end sampleNames

command clearCard
   repeat while the number of controls of this card > 0
      delete control 1 of this card
   end repeat
end clearCard

-- LiveCode's "export" leaves the result as it was when it has nothing to say,
-- and a function's value may be in it
command clearTheResult
end clearTheResult

-- The picture is of the same rect everywhere: the card's own on the
-- desktop and the web, where the stack has that size, and that much of
-- the card on Android, where the stack is the screen's size
command snapshotCase pCase
   local tFile, tPicture
   if sPages is not empty then
      add 1 to sPages
      if sPages > 1 then
         print break
      end if
      print this card
      if the result is not empty then
         throw "no page of" && pCase && "is printed:" && the result
      end if
      logLine "PAGE" && sPages && pCase
      exit snapshotCase
   end if
   if sPrinting then
      openPDF pCase
      print this card
      closePDF pCase
      exit snapshotCase
   end if
   if onTheWeb() then
      export snapshot from rect (0, 0, kCardWidth, kCardHeight) of this card to tPicture as PNG
      if the result is not empty then
         logLine "ERROR snapshot of" && pCase & ":" && the result
      else
         put base64Encode(tPicture) into tPicture
         replace return with empty in tPicture
         webLine "DRAWING PNG" && pCase && tPicture
      end if
   else
      put outFolder() & "/" & pCase & ".png" into tFile
      clearTheResult
      export snapshot from rect (0, 0, kCardWidth, kCardHeight) of this card to file tFile as PNG
      if the result is not empty then
         logLine "ERROR snapshot of" && pCase & ":" && the result
      end if
   end if
   add 1 to sCases
end snapshotCase

-- Whether the engine prints PDFs here: not the web engine, where the page
-- makes them, and Android's is not asked to yet
function canPrint
   return not onTheWeb() and not onAndroid()
end canPrint

-- (With no PDF open, what follows would go to the machine's printer)
command openPDF pCase, pOptions
   local tFile
   put outFolder() & "/" & pCase & ".pdf" into tFile
   if pOptions is an array then
      open printing to pdf tFile with options pOptions
   else
      open printing to pdf tFile
   end if
   if the result is not empty then
      throw "no PDF of" && pCase && "can be made:" && the result
   end if
end openPDF

-- Whether the case could be printed is a measurement: a font of the machine's
-- may be one that nothing can be taken from, and then neither engine can
command closePDF pCase
   local tFile, tResult
   put outFolder() & "/" & pCase & ".pdf" into tFile
   close printing
   put the result into tResult
   if tResult is empty and there is a file tFile then
      add 1 to sPrinted
      put "yes" into tResult
   else
      if there is a file tFile then
         delete file tFile
      end if
      if tResult is empty then
         put "no file" into tResult
      end if
      logLine "INFO not printed:" && pCase & "," && tResult
   end if
   metric pCase, "printed", tResult
end closePDF

-- What a PDF has and a picture of a card has not
command pdfCases
   local tOptions, tHeights, tScroll, tPage, tText, tLine, tFile, tLeft
   groundCard
   create field "f"
   -- (with nothing of the theme's, so that these are the same whatever it is)
   set the showBorder of field "f" to false
   set the backgroundColor of field "f" to "white"
   set the foregroundColor of field "f" to "black"
   set the rect of field "f" to 20, 20, 300, 200
   set the textFont of field "f" to "Arimo"
   set the text of field "f" to "GitHub and OpenXTalk, and a chapter"
   set the textStyle of word 1 of field "f" to "link"
   set the linkText of word 1 of field "f" to "https://github.com/"
   set the textStyle of word 3 of field "f" to "link"
   set the linkText of word 3 of field "f" to "https://openxtalk.org/"
   set the textStyle of word 6 of field "f" to "link"
   set the linkText of word 6 of field "f" to "chapter"

   -- Links, of a field and drawn over the page, to a page of the web and to
   -- a place in the document; the outline; what the file says of itself
   put "The title" into tOptions["Title"]
   put "The author" into tOptions["Author"]
   put "The subject" into tOptions["Subject"]
   put "drawing,diff" into tOptions["Keywords"]
   put "The creator" into tOptions["Creator"]
   put "The producer" into tOptions["Producer"]
   openPDF "pdf-links", tOptions
   print link to url "https://openxtalk.org/" with rect 10, 210, 200, 240
   print link to anchor "chapter" with rect 210, 210, 400, 240
   print bookmark "One" at 10, 10
   print bookmark "One and a half" with level 2 at 10, 100 initially closed
   print this card
   print break
   print anchor "chapter" at 20, 30
   print bookmark "Two" with level 1 at 20, 30
   print this card
   closePDF "pdf-links"

   -- A part of the card, its size changed, and more than one on a page
   openPDF "pdf-places"
   print this card into 72, 72, 282, 222
   print this card from 40, 40 to 240, 140 into 300, 72, 500, 172
   print this card from 0, 0 to 100, 100 into 72, 300, 472, 700
   closePDF "pdf-places"

   -- The paper: its size, which way up it is, and the card's scale on it
   openPDF "pdf-paper"
   set the printPaperSize to 500, 700
   set the printPaperOrientation to "landscape"
   set the printMargins to 30, 40, 50, 60
   set the printScale to 0.75
   print this card
   closePDF "pdf-paper"
   reset printing

   -- A field longer than a page, printed page by page
   clearCard
   create field "f"
   set the showBorder of field "f" to false
   set the backgroundColor of field "f" to "white"
   set the foregroundColor of field "f" to "black"
   set the textFont of field "f" to "Tinos"
   set the textSize of field "f" to 14
   set the rect of field "f" to 0, 0, kCardWidth, kCardHeight
   repeat with tLine = 1 to 60
      put "<p>Line" && tLine && "<b>bold</b> <i>italic</i> <font color=" & quote & "#C00000" & quote & \
            ">red</font> and enough words to go on to a second line of the field</p>" after tText
   end repeat
   set the htmlText of field "f" to tText
   put the pageHeights of field "f" into tHeights
   metric "pdf-pages", "pageHeights", tHeights
   put 0 into tScroll
   openPDF "pdf-pages"
   repeat with tPage = 1 to the number of lines of tHeights
      if tPage > 1 then
         print break
      end if
      set the height of field "f" to line tPage of tHeights
      set the top of field "f" to 0
      set the scroll of field "f" to tScroll
      add line tPage of tHeights to tScroll
      print this card
   end repeat
   closePDF "pdf-pages"

   -- Pictures from files: a JPEG goes into the PDF as it is
   groundCard
   put 20 into tLeft
   repeat for each line tFile in $OXT_DRAWING_PICTURES
      create image
      set the lockLoc of it to true
      set the repeatCount of it to 0
      set the text of it to URL ("binfile:" & tFile)
      set the rect of it to tLeft, 40, tLeft + 80, 120
      add 100 to tLeft
   end repeat
   if tLeft is 20 then
      logLine "ERROR no pictures to print"
   end if
   openPDF "pdf-pictures"
   print this card
   closePDF "pdf-pictures"
end pdfCases

-- A field of the sample in a font, size and style: everything a script
-- can measure of it, and its picture
command textCase pCase, pSample, pFont, pSize, pStyle, pAlign, pFixedHeight, pBorderColor
   local tText, tWord, tLine, tRects, tCount, tThemed
   clearCard
   put sampleText(pSample) into tText
   create field "f"
   set the rect of field "f" to 10, 10, 10 + kFieldWidth, 200
   set the dontWrap of field "f" to false
   set the opaque of field "f" to true
   set the backgroundColor of field "f" to "white"
   set the foregroundColor of field "f" to "black"
   set the showBorder of field "f" to true
   set the threeD of field "f" to false
   set the borderWidth of field "f" to 1
   if pBorderColor is not empty then
      set the borderColor of field "f" to pBorderColor
   end if
   set the margins of field "f" to 8
   if pFont is not empty then
      set the textFont of field "f" to fontNamed(pFont)
   end if
   set the textSize of field "f" to pSize
   set the textStyle of field "f" to pStyle
   set the textAlign of field "f" to pAlign
   if pFixedHeight is not empty then
      set the fixedLineHeight of field "f" to true
      set the textHeight of field "f" to pFixedHeight
   else
      set the fixedLineHeight of field "f" to false
   end if
   if pSample is "tabs" then
      set the tabStops of field "f" to 80,160
   end if
   set the text of field "f" to tText

   metric pCase, "effectiveTextFont", the effective textFont of field "f"
   metric pCase, "formattedWidth", the formattedWidth of field "f"
   metric pCase, "formattedHeight", the formattedHeight of field "f"
   metric pCase, "effectiveTextHeight", the effective textHeight of field "f"
   -- Where the lines break: the formattedText has a return at each
   metric pCase, "formattedText", textEncode(the formattedText of field "f", "UTF-8")
   metric pCase, "pageHeights", the pageHeights of field "f"
   put the number of words of field "f" into tCount
   repeat with tWord = 1 to tCount
      put the formattedRect of word tWord of field "f" & ";" after tRects
   end repeat
   metric pCase, "wordRects", tRects
   put empty into tRects
   put the number of lines of the formattedText of field "f" into tCount
   metric pCase, "lines", tCount
   repeat with tLine = 1 to the number of lines of field "f"
      put the formattedRect of line tLine of field "f" & ";" after tRects
   end repeat
   metric pCase, "lineRects", tRects
   -- A dontWrap field's width is what the text is wide as one line
   set the dontWrap of field "f" to true
   metric pCase, "unwrappedWidth", the formattedWidth of field "f"
   set the dontWrap of field "f" to false

   -- The same text as a button's label, and as a label field's
   create button "b"
   set the style of button "b" to "standard"
   if pFont is not empty then
      set the textFont of button "b" to pFont
   end if
   set the textSize of button "b" to pSize
   set the textStyle of button "b" to pStyle
   -- (As much of it as the card has room for. Of a label that is cut by the
   -- card's edge, a PDF has the pieces that are on the card, and where a line
   -- is cut into pieces is not a thing to compare: up to release 0.2.10, one
   -- with letters of two fonts is cut at another place each time on Windows)
   repeat with tCount = 4 down to 1
      set the label of button "b" to word 1 to tCount of line 1 of tText
      if the formattedWidth of button "b" <= kCardWidth - 20 then
         exit repeat
      end if
   end repeat
   metric pCase, "buttonFormattedWidth", the formattedWidth of button "b"
   metric pCase, "buttonFormattedHeight", the formattedHeight of button "b"
   set the width of button "b" to the formattedWidth of button "b"
   set the height of button "b" to the formattedHeight of button "b"
   set the topLeft of button "b" to 10, 230
   -- (the button, and the field's border: none of the field's text, but
   -- for the box style, whose lines are of the border's colour)
   put the rect of button "b" into tThemed
   if pBorderColor is empty then
      put ";" & frameAreas(the rect of field "f", 1) after tThemed
      if pStyle is "box" then
         put the formattedRect of char 1 to -1 of field "f" into tRects
         put ";" & (item 1 of tRects - 1) & comma & (item 2 of tRects - 1) & comma & \
               (the right of field "f" - 1) & comma & item 4 of tRects after tThemed
      end if
   end if
   themedAreas pCase, tThemed
   -- (On Windows a line is wider in a PDF than on the screen, where it was
   -- broken, and its last letter can stand outside of the field. Whether the
   -- PDF still has it is not a thing to compare either: up to release 0.2.10,
   -- a line with accents is one piece at one time and two at another, and a
   -- piece of which nothing shows is left out. So the lines end further in)
   if sPrinting then
      set the rightMargin of field "f" to 60
   end if
   snapshotCase pCase
end textCase

command textCases
   local tSample, tFont, tFonts, tSize, tCase, tName
   -- The first is the engine's own default font (the machine's)
   put "default:" & return & \
         "arimo:Arimo" & return & \
         "tinos:Tinos" & return & \
         "cousine:Cousine" & return & \
         "droid:Droid Sans Combined" into tFonts
   repeat for each item tSample in sampleNames()
      repeat for each line tFont in tFonts
         set the itemDelimiter to ":"
         put "text-" & tSample & "-" & item 1 of tFont into tCase
         put item 2 of tFont into tName
         set the itemDelimiter to comma
         textCase tCase & "-12", tSample, tName, 12, "plain", "left", empty
      end repeat
   end repeat
   -- Sizes, styles, alignments and fixed line heights, in one font the
   -- repository carries
   repeat for each item tSize in "8,9,10,11,13,14,18,24,36"
      textCase "text-latin-arimo-" & tSize, "latin", "Arimo", tSize, "plain", "left", empty
      textCase "text-accents-tinos-" & tSize, "accents", "Tinos", tSize, "plain", "left", empty
   end repeat
   textCase "text-latin-arimo-bold", "latin", "Arimo", 12, "bold", "left", empty
   textCase "text-latin-arimo-italic", "latin", "Arimo", 12, "italic", "left", empty
   textCase "text-latin-arimo-bolditalic", "latin", "Arimo", 12, "bold,italic", "left", empty
   textCase "text-latin-arimo-underline", "latin", "Arimo", 12, "underline", "left", empty
   textCase "text-latin-arimo-strikeout", "latin", "Arimo", 12, "strikeout", "left", empty
   textCase "text-latin-arimo-box", "latin", "Arimo", 12, "box", "left", empty
   textCase "text-latin-arimo-box-coloured", "latin", "Arimo", 12, "box", "left", empty, "150,60,20"
   textCase "text-latin-arimo-condensed", "latin", "Arimo", 12, "condensed", "left", empty
   textCase "text-latin-arimo-expanded", "latin", "Arimo", 12, "expanded", "left", empty
   textCase "text-latin-arimo-center", "latin", "Arimo", 12, "plain", "center", empty
   textCase "text-latin-arimo-right", "latin", "Arimo", 12, "plain", "right", empty
   textCase "text-latin-arimo-justify", "latin", "Arimo", 12, "plain", "justify", empty
   textCase "text-latin-arimo-fixed20", "latin", "Arimo", 12, "plain", "left", 20
   textCase "text-mixed-droid-right", "mixed", "Droid Sans Combined", 12, "plain", "right", empty
   textCase "text-hebrew-arimo-right", "hebrew", "Arimo", 14, "plain", "right", empty
   -- The machine's own font bold, and large. Such a font can be many in one
   -- file (macOS' is), of which these are two others.
   textCase "text-latin-default-bold", "latin", empty, 12, "bold", "left", empty
   textCase "text-latin-default-36", "latin", empty, 36, "plain", "left", empty
end textCases

-- Text whose runs have styles of their own, from htmlText, and a list
command styledCases
   local tCase
   clearCard
   put "styled-html" into tCase
   create field "f"
   set the rect of field "f" to 10, 10, 10 + kFieldWidth, 280
   set the opaque of field "f" to true
   set the backgroundColor of field "f" to "white"
   set the textFont of field "f" to "Arimo"
   set the textSize of field "f" to 12
   set the htmlText of field "f" to "<p>Plain <b>bold</b> <i>italic</i> <u>underline</u> " & \
         "<font size=" & quote & "18" & quote & ">big</font> <font face=" & quote & "Cousine" & quote & ">mono</font> " & \
         "<font color=" & quote & "#C00000" & quote & ">red</font> <sup>sup</sup> <sub>sub</sub> " & \
         "<a href=" & quote & "x" & quote & ">a link</a></p>" & \
         "<p>A second paragraph that is long enough to wrap onto another line of the field.</p>"
   set the listStyle of line 2 of field "f" to "disc"
   metric tCase, "formattedWidth", the formattedWidth of field "f"
   metric tCase, "formattedHeight", the formattedHeight of field "f"
   metric tCase, "formattedText", textEncode(the formattedText of field "f", "UTF-8")
   local tWord, tRects
   repeat with tWord = 1 to the number of words of field "f"
      put the formattedRect of word tWord of field "f" & ";" after tRects
   end repeat
   metric tCase, "wordRects", tRects
   metric tCase, "pageHeights", the pageHeights of field "f"
   -- (a field's border is 3 pixels: how much of it is lines, and how much is
   -- filled, is the theme's)
   themedAreas tCase, frameAreas(the rect of field "f", 3)
   snapshotCase tCase
end styledCases

-- One shape on a card, with a property set, and its picture. The card has
-- a two-colour ground so that an ink and a blend have something to mix
-- with.
command groundCard
   clearCard
   create graphic "ground1"
   set the style of graphic "ground1" to "rectangle"
   set the rect of graphic "ground1" to 0, 0, kCardWidth div 2, kCardHeight
   set the opaque of graphic "ground1" to true
   set the lineSize of graphic "ground1" to 0
   set the backgroundColor of graphic "ground1" to "255,255,255"
   create graphic "ground2"
   set the style of graphic "ground2" to "rectangle"
   set the rect of graphic "ground2" to kCardWidth div 2, 0, kCardWidth, kCardHeight
   set the opaque of graphic "ground2" to true
   set the lineSize of graphic "ground2" to 0
   set the backgroundColor of graphic "ground2" to "40,90,160"
end groundCard

command shapeCase pCase, pStyle, pAntialiased
   groundCard
   create graphic "g"
   set the style of graphic "g" to pStyle
   set the antialiased of graphic "g" to pAntialiased
   set the rect of graphic "g" to 60, 40, 360, 260
   set the opaque of graphic "g" to true
   set the backgroundColor of graphic "g" to "220,60,40"
   set the foregroundColor of graphic "g" to "0,0,0"
   set the lineSize of graphic "g" to 3
   switch pStyle
      case "roundrect"
         set the roundRadius of graphic "g" to 30
         break
      case "regular"
         set the polySides of graphic "g" to 7
         set the angle of graphic "g" to 15
         break
      case "polygon"
         set the points of graphic "g" to "60,40" & return & "360,90" & return & "200,260" & return & "120,120" & return & "60,40"
         break
      case "curve"
         set the points of graphic "g" to "60,260" & return & "120,40" & return & "220,250" & return & "360,60"
         set the opaque of graphic "g" to false
         break
      case "line"
         set the points of graphic "g" to "60,40" & return & "360,260"
         break
      case "oval"
         set the startAngle of graphic "g" to 30
         set the arcAngle of graphic "g" to 290
         break
   end switch
   metric pCase, "rect", the rect of graphic "g"
   metric pCase, "effectivePoints", the effective points of graphic "g"
   snapshotCase pCase
end shapeCase

command inkCase pInk
   groundCard
   create graphic "g"
   set the style of graphic "g" to "oval"
   set the rect of graphic "g" to 60, 40, 360, 260
   set the opaque of graphic "g" to true
   set the backgroundColor of graphic "g" to "220,160,40"
   set the lineSize of graphic "g" to 4
   set the foregroundColor of graphic "g" to "20,120,60"
   set the ink of graphic "g" to pInk
   if the ink of graphic "g" is not pInk then
      logLine "INFO ink" && pInk && "is read back as" && the ink of graphic "g"
   end if
   snapshotCase "ink-" & pInk
end inkCase

command gradientCase pCase, pType, pRamp, pMirror, pRepeat, pQuality
   local tGradient
   groundCard
   create graphic "g"
   set the style of graphic "g" to "roundrect"
   set the roundRadius of graphic "g" to 24
   set the rect of graphic "g" to 60, 40, 360, 260
   set the opaque of graphic "g" to true
   set the lineSize of graphic "g" to 2
   put pType into tGradient["type"]
   put pRamp into tGradient["ramp"]
   put "210,150" into tGradient["from"]
   put "330,150" into tGradient["to"]
   put "210,230" into tGradient["via"]
   put pMirror into tGradient["mirror"]
   put pRepeat into tGradient["repeat"]
   put pQuality into tGradient["quality"]
   set the fillGradient of graphic "g" to tGradient
   snapshotCase pCase
end gradientCase

command strokeCase pCase, pLineSize, pDashes, pCap, pJoin, pArrow
   groundCard
   create graphic "g"
   set the style of graphic "g" to "polygon"
   set the points of graphic "g" to "70,250" & return & "140,50" & return & "210,250" & return & "280,50" & return & "350,250"
   set the opaque of graphic "g" to false
   set the antialiased of graphic "g" to true
   set the foregroundColor of graphic "g" to "0,0,0"
   set the lineSize of graphic "g" to pLineSize
   if pDashes is not empty then
      set the dashes of graphic "g" to pDashes
   end if
   if pCap is not empty then
      set the capStyle of graphic "g" to pCap
   end if
   if pJoin is not empty then
      set the joinStyle of graphic "g" to pJoin
   end if
   if pArrow then
      set the startArrow of graphic "g" to true
      set the endArrow of graphic "g" to true
      set the arrowSize of graphic "g" to 4
   end if
   snapshotCase pCase
end strokeCase

command blendCase pCase, pBlend, pEffect
   local tEffect
   groundCard
   create graphic "g"
   set the style of graphic "g" to "oval"
   set the rect of graphic "g" to 80, 60, 340, 240
   set the opaque of graphic "g" to true
   set the backgroundColor of graphic "g" to "240,200,40"
   set the lineSize of graphic "g" to 2
   set the blendLevel of graphic "g" to pBlend
   if pEffect is not empty then
      put "0,0,0" into tEffect["color"]
      put 160 into tEffect["opacity"]
      put 8 into tEffect["size"]
      put 6 into tEffect["distance"]
      put 60 into tEffect["angle"]
      put "normal" into tEffect["blendMode"]
      put "box3pass" into tEffect["filter"]
      if pEffect is "dropShadow" then
         set the dropShadow of graphic "g" to tEffect
      else if pEffect is "outerGlow" then
         set the outerGlow of graphic "g" to tEffect
      else if pEffect is "innerShadow" then
         set the innerShadow of graphic "g" to tEffect
      else if pEffect is "innerGlow" then
         set the innerGlow of graphic "g" to tEffect
      else if pEffect is "colorOverlay" then
         set the colorOverlay of graphic "g" to tEffect
      end if
   end if
   snapshotCase pCase
end blendCase

-- A picture made here from its pixels, shown at its size, scaled and
-- turned
command imageCase pCase, pWidth, pHeight, pAngle, pQuality
   local tData, tX, tY
   groundCard
   create image "i"
   set the rect of image "i" to 100, 80, 164, 144
   repeat with tY = 0 to 63
      repeat with tX = 0 to 63
         put numToByte(255) & numToByte(tX * 4) & numToByte(tY * 4) & numToByte((tX bitXor tY) * 4) after tData
      end repeat
   end repeat
   set the imageData of image "i" to tData
   set the resizeQuality of image "i" to pQuality
   set the lockLoc of image "i" to true
   set the width of image "i" to pWidth
   set the height of image "i" to pHeight
   set the loc of image "i" to 210, 150
   if pAngle is not 0 then
      set the angle of image "i" to pAngle
   end if
   metric pCase, "rect", the rect of image "i"
   metric pCase, "formattedWidth", the formattedWidth of image "i"
   metric pCase, "formattedHeight", the formattedHeight of image "i"
   snapshotCase pCase
end imageCase

-- The controls an old stack is made of, in each style, as they are drawn
command controlCases
   local tStyle, tTop, tThemed
   clearCard
   put 10 into tTop
   repeat for each item tStyle in "standard,rectangle,roundRect,shadow,opaque,transparent,checkbox,radioButton"
      create button ("b" & tStyle)
      set the style of it to tStyle
      set the textFont of it to "Arimo"
      set the textSize of it to 12
      set the label of it to "Button" && tStyle
      set the rect of it to 10, tTop, 200, tTop + 26
      metric "controls-buttons", "formattedWidth-" & tStyle, the formattedWidth of it
      metric "controls-buttons", "formattedHeight-" & tStyle, the formattedHeight of it
      switch tStyle
         case "standard"
            -- (the frame's sides too: with --other-theme an area that held
            -- more than one colour must still hold more than one, and the
            -- label alone gives the whole button that)
            put the rect of it & ";" & frameAreas(the rect of it, 3) & ";" after tThemed
            break
         case "rectangle"
            -- (the engine draws it, its raised edges in the theme's colours)
            put frameAreas(the rect of it, 3) & ";" after tThemed
            break
         case "shadow"
            put frameAreas(the rect of it, 6) & ";" after tThemed
            break
         case "checkbox"
         case "radioButton"
            -- (the mark, and not the label beside it)
            put 10 & comma & tTop & comma & 28 & comma & (tTop + 26) & ";" after tThemed
            break
      end switch
      add 32 to tTop
   end repeat
   create button "menu"
   set the style of button "menu" to "menu"
   set the menuMode of button "menu" to "option"
   set the textFont of button "menu" to "Arimo"
   set the textSize of button "menu" to 12
   set the text of button "menu" to "One" & return & "Two" & return & "Three"
   set the label of button "menu" to "Two"
   set the rect of button "menu" to 220, 10, 400, 36
   create scrollbar "s"
   set the rect of scrollbar "s" to 220, 50, 400, 66
   set the thumbPosition of scrollbar "s" to 20000
   create scrollbar "p"
   set the style of scrollbar "p" to "progress"
   set the rect of scrollbar "p" to 220, 80, 400, 96
   set the thumbPosition of scrollbar "p" to 40000
   create field "list"
   set the rect of field "list" to 220, 110, 400, 250
   set the textFont of field "list" to "Arimo"
   set the textSize of field "list" to 12
   set the listBehavior of field "list" to true
   set the vScrollbar of field "list" to true
   set the text of field "list" to "alpha" & return & "beta" & return & "gamma" & return & "delta" & return & "epsilon" & return & "zeta" & return & "eta" & return & "theta" & return & "iota" & return & "kappa"
   set the hilitedLine of field "list" to 2
   metric "controls-buttons", "listFormattedHeight", the formattedHeight of field "list"
   put the rect of button "menu" & ";" & frameAreas(the rect of button "menu", 3) & ";" after tThemed
   put the rect of scrollbar "s" & ";" & the rect of scrollbar "p" & ";" after tThemed
   -- (the list's border, its scrollbar, and the colour behind the line
   -- that is selected; not the text of the others)
   put frameAreas(the rect of field "list", 3) & ";382,110,400,250;" after tThemed
   put 220 & comma & item 2 of the formattedRect of line 2 of field "list" & comma & 400 & comma & \
         item 4 of the formattedRect of line 2 of field "list" after tThemed
   themedAreas "controls-buttons", tThemed
   snapshotCase "controls-buttons"
end controlCases

command loadFonts
   local tFile, tLoaded, tFiles, tFolder
   put $OXT_DRAWING_FONTS into tFiles
   if onTheWeb() then
      -- the standalone carries them (drawing_diff_web.py), in the order
      -- of their names there, which is the order of the list elsewhere
      put specialFolderPath("resources") & "/drawing-fonts" into tFolder
      put files(tFolder) into tFiles
      sort lines of tFiles
      repeat with tLoaded = 1 to the number of lines of tFiles
         put tFolder & "/" before line tLoaded of tFiles
      end repeat
      put 0 into tLoaded
   end if
   if onAndroid() then
      -- the builder moves every font of the copy files (oxt-tests, whose
      -- files.txt names them in order) to the package's fonts folder, and
      -- the engine registers those as it starts: there is nothing to
      -- load, and "start using font file" is not answered there. What is
      -- checked is that each family the cases name is known.
      local tName, tFace, tKnown, tDroid
      put the fontNames into tKnown
      put 0 into tLoaded
      repeat for each line tName in URL ("file:" & specialFolderPath("engine") & "/oxt-tests/files.txt")
         if tName is not empty then
            add 1 to tLoaded
         end if
      end repeat
      if tLoaded is 0 then
         logLine "ERROR the list of fonts is not in the package"
      end if
      -- (the engine lists a font of the package by its full name)
      repeat for each item tFace in "Arimo Regular,Arimo Bold,Arimo Italic,Arimo Bold Italic,Tinos Regular,Cousine Regular"
         if tFace is not among the lines of tKnown then
            logLine "ERROR font" && tFace && "is not one the engine registered"
         end if
      end repeat
      -- (and "Droid Sans" once whatever the device has: the package's is
      -- the second)
      put 0 into tDroid
      repeat for each line tName in tKnown
         if tName is "Droid Sans" then
            add 1 to tDroid
         end if
      end repeat
      if tDroid < 2 then
         logLine "ERROR font Droid Sans (the combined one) is not one the engine registered"
         logLine "INFO the engine's fonts:" && replaceText(tKnown, return, ", ")
      end if
      put empty into tFiles
   end if
   repeat for each line tFile in tFiles
      if tFile is empty then
         next repeat
      end if
      start using font file tFile
      if the result is not empty then
         logLine "ERROR font" && tFile & ":" && the result
      else
         add 1 to tLoaded
      end if
   end repeat
   logLine "INFO fonts loaded:" && tLoaded
end loadFonts

on openStack
   send "runCases" to me in 200 milliseconds
end openStack

command allCases
   local tInk, tStyle
   textCases
   styledCases
   repeat for each item tStyle in "rectangle,roundrect,oval,regular,polygon,curve,line"
      shapeCase "shape-" & tStyle & "-aa", tStyle, true
      shapeCase "shape-" & tStyle & "-plain", tStyle, false
   end repeat
   repeat for each item tInk in "srcCopy,srcOr,srcXor,srcBic,notSrcCopy,notSrcOr,notSrcXor,notSrcBic,srcAnd,srcAndReverse,noop,blend,addPin,addOver,subPin,transparent,addMax,subOver,adMin,blendClear,blendSrc,blendDst,blendSrcOver,blendDstOver,blendSrcIn,blendDstIn,blendSrcOut,blendDstOut,blendSrcAtop,blendDstAtop,blendXor,blendPlus,blendMultiply,blendScreen,blendOverlay,blendDarken,blendLighten,blendDodge,blendBurn,blendHardLight,blendSoftLight,blendDifference,blendExclusion"
      inkCase tInk
   end repeat
   gradientCase "gradient-linear", "linear", "0,255,0,0" & return & "0.5,255,255,0" & return & "1,0,0,255", false, 1, "normal"
   gradientCase "gradient-linear-good", "linear", "0,255,0,0" & return & "0.5,255,255,0" & return & "1,0,0,255", false, 1, "good"
   gradientCase "gradient-linear-mirror", "linear", "0,255,0,0" & return & "1,0,0,255", true, 3, "normal"
   gradientCase "gradient-radial", "radial", "0,255,255,255" & return & "1,0,0,0", false, 1, "normal"
   gradientCase "gradient-conical", "conical", "0,255,0,0" & return & "0.33,0,255,0" & return & "0.66,0,0,255" & return & "1,255,0,0", false, 1, "normal"
   gradientCase "gradient-diamond", "diamond", "0,255,255,0" & return & "1,0,128,128", false, 2, "normal"
   gradientCase "gradient-spiral", "spiral", "0,0,0,0" & return & "1,255,255,255", false, 1, "normal"
   gradientCase "gradient-xy", "xy", "0,255,0,255" & return & "1,0,255,0", false, 1, "normal"
   gradientCase "gradient-sqrtxy", "sqrtxy", "0,255,0,255" & return & "1,0,255,0", false, 1, "normal"
   gradientCase "gradient-alpha", "linear", "0,255,0,0,255" & return & "1,255,0,0,0", false, 1, "normal"
   strokeCase "stroke-1", 1, empty, empty, empty, false
   strokeCase "stroke-2", 2, empty, empty, empty, false
   strokeCase "stroke-5", 5, empty, empty, empty, false
   strokeCase "stroke-12", 12, empty, empty, empty, false
   strokeCase "stroke-12-round", 12, empty, "round", "round", false
   strokeCase "stroke-12-square", 12, empty, "square", "miter", false
   strokeCase "stroke-12-butt", 12, empty, "butt", "bevel", false
   strokeCase "stroke-dash", 3, "8,4", empty, empty, false
   strokeCase "stroke-dash-long", 5, "20,5,3,5", "round", empty, false
   strokeCase "stroke-arrows", 3, empty, empty, empty, true
   blendCase "blend-0", 0, empty
   blendCase "blend-30", 30, empty
   blendCase "blend-75", 75, empty
   blendCase "effect-dropShadow", 0, "dropShadow"
   blendCase "effect-outerGlow", 0, "outerGlow"
   blendCase "effect-innerShadow", 0, "innerShadow"
   blendCase "effect-innerGlow", 0, "innerGlow"
   blendCase "effect-colorOverlay", 0, "colorOverlay"
   imageCase "image-same", 64, 64, 0, "normal"
   imageCase "image-up-normal", 200, 160, 0, "normal"
   imageCase "image-up-good", 200, 160, 0, "good"
   imageCase "image-up-best", 200, 160, 0, "best"
   imageCase "image-down-best", 40, 24, 0, "best"
   imageCase "image-turned", 64, 64, 30, "good"
   controlCases
end allCases

-- Prints the cases with $OXT_DRAWING_PRINTER, into a file. (Never with another
-- printer: the machine may have a real one.)
command printCases
   local tFile
   put "file:" & outFolder() & "/" & $OXT_DRAWING_PRINTED & ".pdf" into tFile
   set the formatForPrinting of this stack to ($OXT_DRAWING_PRINTED is "printed-ideal")
   set the printerName to $OXT_DRAWING_PRINTER
   set the printerOutput to tFile
   if the printerName is not $OXT_DRAWING_PRINTER or the printerOutput is not tFile then
      throw "the printer is" && the printerName & ", and its output" && the printerOutput
   end if
   set the printTitle to $OXT_DRAWING_PRINTED
   open printing
   if the result is not empty then
      throw "the cards cannot be printed:" && the result
   end if
   put 0 into sPages
   allCases
   close printing
   if the result is not empty then
      throw "the cards are not printed:" && the result
   end if
end printCases

on runCases
   put 0 into sCases
   put 0 into sPrinted
   if onAndroid() and there is not a folder outFolder() then
      create folder outFolder()
   end if
   logLine "INFO platform=" & the platform & " version=" & the version & " build=" & the buildNumber & " processor=" & the processor
   try
      set the rect of this stack to 100, 100, 100 + kCardWidth, 100 + kCardHeight
      set the backgroundColor of this stack to "235,235,235"
      loadFonts
      put false into sPrinting
      if $OXT_DRAWING_PRINTER is not empty and not onTheWeb() then
         printCases
      else
         allCases
         if canPrint() then
            -- The library that prints is beside the engine or, on macOS, where
            -- the engine is in an app, where the Python script found it
            if $OXT_DRAWING_PDF_LIBRARY is not empty then
               set the revLibraryMapping["revpdfprinter"] to $OXT_DRAWING_PDF_LIBRARY
            end if
            put true into sPrinting
            allCases
            pdfCases
         end if
      end if
      logLine "DONE" && sCases && sPrinted
   catch tError
      logLine "ERROR" && tError
   end try
   quit
end runCases
