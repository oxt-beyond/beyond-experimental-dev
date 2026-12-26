script "CoreGraphicsTextBehindEmoji"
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
Emoji are shown, and what comes behind them is there. On Android a text ended
at its first emoji, up to OXT-Beyond 0.2.10: nothing more of it was drawn, and
none of it counted for its width. The font of the emoji there is pictures of
one size, and that it takes no other was taken for the end of the text
(MCHarfbuzzCompatSetSize, libgraphics/src/harfbuzz-compat.h). The pictures are
PNG, which the engine's own FreeType could not read (libfreetype.gyp).
*/

constant kWords = "WWWW"

private function _Emoji
   -- a face, a hand of a skin colour, and a flag, which is two letters
   return numToCodepoint(0x1F600) & numToCodepoint(0x1F44D) & numToCodepoint(0x1F3FD) & \
         numToCodepoint(0x1F1EC) & numToCodepoint(0x1F1E7)
end _Emoji

private command _Make
   open this stack
   create graphic "Text"
   set the style of graphic "Text" to "rectangle"
   set the showName of graphic "Text" to true
   create button "Text"
   create field "Text"
   create group "Text"
   set the lockLocation of group "Text" to true
   set the showName of group "Text" to true
   local tKind
   repeat for each item tKind in "graphic,button,field,group"
      do "set the rect of" && tKind && quote & "Text" & quote && "to 10, 10, 390, 70"
      do "set the textSize of" && tKind && quote & "Text" & quote && "to 24"
   end repeat
end _Make

private command _SetText pKind, pText
   if pKind is "field" then
      put pText into field "Text"
   else
      do "set the label of" && pKind && quote & "Text" & quote && "to pText"
   end if
end _SetText

private function _Picture pKind, pText
   local tPicture
   _SetText pKind, pText
   do "export snapshot from" && pKind && quote & "Text" & quote && "to tPicture as PNG"
   return tPicture
end _Picture

private function _Width pKind, pText
   _SetText pKind, pText
   do "return the formattedWidth of" && pKind && quote & "Text" & quote
   return the result
end _Width

-- Whether there is something as yellow as a face in a picture
private function _HasYellow pPicture
   local tData, i, tHasYellow
   create image "Picture"
   set the text of image "Picture" to pPicture
   put the imageData of image "Picture" into tData
   delete image "Picture"
   put false into tHasYellow
   repeat with i = 1 to the number of bytes of tData - 3 step 4
      if byteToNum(byte i + 1 of tData) > 200 and byteToNum(byte i + 2 of tData) > 150 and \
            byteToNum(byte i + 3 of tData) < 100 then
         put true into tHasYellow
         exit repeat
      end if
   end repeat
   return tHasYellow
end _HasYellow

on TestAnEmojiIsDrawn
   TestSkipIfNot "ui"

   local tKind, tPicture
   _Make
   repeat for each item tKind in "graphic,button,field,group"
      put _Picture(tKind, numToCodepoint(0x1F600)) into tPicture
      TestAssert "an emoji shows in a" && tKind, tPicture is not _Picture(tKind, space)
      if the platform is "android" then
         TestAssert "it is in colour in a" && tKind, _HasYellow(tPicture)
      end if
   end repeat
end TestAnEmojiIsDrawn

on TestTextBehindAnEmojiIsDrawn
   TestSkipIfNot "ui"

   local tKind
   _Make
   repeat for each item tKind in "graphic,button,field,group"
      TestAssert "text behind an emoji shows in a" && tKind, \
            _Picture(tKind, kWords & _Emoji() & kWords) is not _Picture(tKind, kWords & _Emoji())
   end repeat
end TestTextBehindAnEmojiIsDrawn

on TestTextBehindAnEmojiIsMeasured
   TestSkipIfNot "ui"

   local tKind, tNone, tWords, tAll
   _Make
   repeat for each item tKind in "button,field"
      put _Width(tKind, empty) into tNone
      put _Width(tKind, kWords) - tNone into tWords
      put _Width(tKind, kWords & _Emoji() & kWords) - tNone into tAll
      TestDiagnostic tKind & ": the words" && tWords & ", with the emoji between them" && tAll
      -- (a pixel for each part that is rounded)
      TestAssert "a" && tKind && "is as wide as all of its text", tWords > 20 and tAll >= 2 * tWords - 3
   end repeat
end TestTextBehindAnEmojiIsMeasured
