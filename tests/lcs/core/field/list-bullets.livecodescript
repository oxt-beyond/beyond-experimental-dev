script "CoreFieldListBullets"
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

/*
The bullet of a list is one letter. The engine drew two, the second the zero
that ends the string which it has for the bullet (MCParagraph::draw,
engine/src/paragraf.cpp). In a browser that was a replacement sign (U+FFFD)
behind every bullet, in a font that has nothing for a zero, as Arimo has not.
*/

-- How many columns of a field's picture have a dark pixel
private function _DarkColumns pField
   local tData, tPixels, tAlpha, tWidth, tHeight, tX, tY, tOffset, tCount
   export snapshot from field pField to tData as PNG
   set the text of image "Picture" to tData
   put the formattedWidth of image "Picture" into tWidth
   put the formattedHeight of image "Picture" into tHeight
   set the width of image "Picture" to tWidth
   set the height of image "Picture" to tHeight
   put the imageData of image "Picture" into tPixels
   put the alphaData of image "Picture" into tAlpha
   put 0 into tCount
   repeat with tX = 0 to tWidth - 1
      repeat with tY = 0 to tHeight - 1
         put tY * tWidth + tX + 1 into tOffset
         if byteToNum(byte tOffset of tAlpha) > 100 and byteToNum(byte tOffset * 4 - 1 of tPixels) < 128 then
            add 1 to tCount
            exit repeat
         end if
      end repeat
   end repeat
   return tCount
end _DarkColumns

on TestNothingIsBehindABullet
   local tFile, tField, tLine, tInList, tTyped
   put TestGetEngineRepositoryPath() & "/engine/rsrc/emscripten-desktop-fonts/Arimo-Regular.ttf" into tFile
   -- (on Linux the engine that runs tests loads no fonts: there it is any font)
   if there is a file tFile and the platform is not "Linux" then
      start using font file tFile
   end if

   open this stack
   create image "Picture"
   set the visible of image "Picture" to false
   repeat for each item tField in "In a list,Typed"
      create field tField
      set the showBorder of field tField to false
      set the opaque of field tField to false
      set the rect of field tField to 10, 10, 130, 60
      set the textFont of field tField to "Arimo"
      set the textSize of field tField to 24
      set the foregroundColor of field tField to "black"
   end repeat
   set the text of field "In a list" to space
   repeat for each line tLine in "disc 2022" & return & "circle 25E6" & return & "square 25AA"
      set the listStyle of line 1 of field "In a list" to word 1 of tLine
      set the text of field "Typed" to numToCodepoint(baseConvert(word 2 of tLine, 16, 10))
      put _DarkColumns("In a list") into tInList
      put _DarkColumns("Typed") into tTyped
      TestDiagnostic word 1 of tLine & ":" && tInList && "columns in a list," && tTyped && "typed"
      TestAssert "there is a bullet:" && word 1 of tLine, tInList > 0
      TestAssert "nothing is behind it:" && word 1 of tLine, abs(tInList - tTyped) <= 1
   end repeat

   if tFile is among the lines of the fontFilesInUse then
      stop using font file tFile
   end if
end TestNothingIsBehindABullet
