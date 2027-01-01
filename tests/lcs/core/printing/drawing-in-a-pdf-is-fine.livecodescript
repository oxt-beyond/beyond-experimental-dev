script "CorePrintingDrawingInAPDFIsFine"
/*
Copyright (C) 2027 OXT-Beyond contributors.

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

-- An image whose text is a drawing (an icon of the SVG library) is put into a PDF as a
-- picture. It had one dot for each of the card's, 72 for an inch, and has 4 times as many
-- across and down now, as anything else that is put there as a picture

local sFolder

on TestSetup
   TestSkipIfNot "external", "revpdfprinter"
   TestSkipIfNot "write"
   put TestMakeFolder() into sFolder
end TestSetup

on TestTeardown
   if there is a stack "Drawings" then delete stack "Drawings"
   if sFolder is not empty then TestRemoveFolder sFolder
end TestTeardown

-- A drawing of 40 by 30: a red rectangle of 20 by 15 in its corner
private function _Drawing
   return "LCD" & numToByte(0) & binaryEncode("ff", 40, 30) & \
         binaryEncode("I", 8) & binaryEncode("ffffffff", 1, 0, 0, 1, 0, 0, 20, 15) & \
         binaryEncode("I", 4) & numToByte(2) & numToByte(1) & numToByte(13) & numToByte(0)
end _Drawing

private function _PDF
   local tFile
   put sFolder & "/drawing.pdf" into tFile
   open printing to pdf tFile
   print card 1 of stack "Drawings"
   close printing
   return url ("binfile:" & tFile)
end _PDF

on TestDrawingInAPDF
   local tPDF
   create invisible stack "Drawings"
   set the defaultStack to "Drawings"
   set the rect of stack "Drawings" to 0, 0, 200, 100
   create image "drawing"
   set the rect of image "drawing" to 10, 10, 50, 40
   set the text of image "drawing" to _Drawing()
   put _PDF() into tPDF
   TestAssert "four dots for each of the card's", tPDF contains "/Width 160" and tPDF contains "/Height 120"
   TestAssert "and not one", not (tPDF contains "/Width 40" or tPDF contains "/Height 30")
end TestDrawingInAPDF
