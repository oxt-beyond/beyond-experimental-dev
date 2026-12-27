script "CoreEngineLcbCanvasEmoji"
/*
Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT
ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

/*
What a widget writes on its canvas can be turned, let through what is behind it
or be mixed with that, and an emoji in it goes along, in its own colors. (What
tests/lcs/core/field/emoji-drawn.livecodescript has to say of emoji on Linux, and
of the font that these tests use, is true here too.) The widget is a gray square
with the text in its middle.
*/

constant kSquare = 57344

local sFonts

on TestSetup
   local tFolder
   TestSkipIfNot "platform", "Linux"
   -- (with -ui the engine has no fonts)
   TestSkipIfNot "ui"
   TestSkipIfNot "lcb"
   put TestGetEngineRepositoryPath() & "/tools/ci/tests/thirdparty/fonts/" into tFolder
   repeat for each item tName in "colour,layered,painted"
      put tFolder & "oxt-tiny-" & tName & ".ttf.fixture" & return after sFonts
   end repeat
   repeat for each line tFont in sFonts
      start using font file tFont
      if the result is not empty then throw "the font file" && tFont & ":" && the result
   end repeat
   TestLoadAuxiliaryExtension "_widget_text"
end TestSetup

on TestTeardown
   repeat for each line tFont in sFonts
      stop using font file tFont
   end repeat
end TestTeardown

private command __MakeWidget pText
   create stack "Emoji"
   set the defaultStack to "Emoji"
   set the rect of this stack to 0, 0, 200, 200
   create widget "Text" as "com.livecode.lcs_tests.core.engine_lcb.widget_text"
   set the rect of widget "Text" to 0, 0, 200, 200
   set the writtenFamily of widget "Text" to "Oxt Tiny Colour"
   set the writtenText of widget "Text" to pText
end __MakeWidget

private function __Picture
   local tPicture
   import snapshot from this card
   put the imageData of the last image into tPicture
   delete the last image
   return tPicture
end __Picture

private function __Pixel @pPicture, pX, pY
   local tFrom
   put (pY * 200 + pX) * 4 + 2 into tFrom
   return byteToNum(byte tFrom of pPicture) & comma & byteToNum(byte tFrom + 1 of pPicture) & comma & \
         byteToNum(byte tFrom + 2 of pPicture)
end __Pixel

-- The colors in the middle of a square's four quarters. It is the first of the
-- text, which begins in the middle of the widget and is turned around that point.
private function __Quarters @pPicture, pTurn
   local tColors, tX, tY, tAngle
   put pTurn * pi / 180 into tAngle
   repeat for each line tPlace in "10,-22" & return & "30,-22" & return & "10,-2" & return & "30,-2"
      put item 1 of tPlace into tX
      put item 2 of tPlace into tY
      put __Pixel(pPicture, round(100 + tX * cos(tAngle) - tY * sin(tAngle)), \
            round(100 + tX * sin(tAngle) + tY * cos(tAngle))) & return after tColors
   end repeat
   return char 1 to -2 of tColors
end __Quarters

private function __Own
   return "0,0,255" & return & "255,0,0" & return & "255,0,0" & return & "255,0,0"
end __Own

on TestTurned
   local tPicture
   __MakeWidget numToCodepoint(kSquare)
   repeat for each item tTurn in "0,30,45,90,135,180,270,300"
      set the writtenTurn of widget "Text" to tTurn
      put __Picture() into tPicture
      TestAssertIs "turned by" && tTurn, __Quarters(tPicture, tTurn), __Own()
      -- (just outside it, on the other side of the point that it turns around)
      TestAssertIs "turned by" && tTurn && "nothing is before it", __Pixel(tPicture, \
            round(100 - 4 * cos(tTurn * pi / 180)), round(100 - 4 * sin(tTurn * pi / 180))), "128,128,128"
   end repeat
end TestTurned

-- (See tests/lcs/core/field/emoji-drawn.livecodescript for these fonts)
on TestShapesTurned
   local tPicture
   __MakeWidget numToCodepoint(kSquare)
   repeat for each item tFamily in "Oxt Tiny Layered,Oxt Tiny Painted"
      set the writtenFamily of widget "Text" to tFamily
      set the writtenTurn of widget "Text" to 0
      put __Picture() into tPicture
      if tFamily is "Oxt Tiny Painted" and __Quarters(tPicture, 0) is not __Own() then
         TestSkip "what a font paints", "the cairo of this computer may be older than 1.18"
         exit TestShapesTurned
      end if
      repeat for each item tTurn in "0,30,45,90,135,180,270,300"
         set the writtenTurn of widget "Text" to tTurn
         put __Picture() into tPicture
         TestAssertIs tFamily && "turned by" && tTurn, __Quarters(tPicture, tTurn), __Own()
      end repeat
   end repeat
end TestShapesTurned

on TestHalfOfItShows
   local tPicture, tColor, tNear
   __MakeWidget numToCodepoint(kSquare)
   set the writtenOpacity of widget "Text" to 0.5
   put __Picture() into tPicture
   put __Pixel(tPicture, 130, 98) into tColor
   put abs(item 1 of tColor - 192) <= 2 and abs(item 2 of tColor - 64) <= 2 and abs(item 3 of tColor - 64) <= 2 into tNear
   TestDiagnostic "red on gray:" && tColor
   TestAssert "half of it shows", tNear
end TestHalfOfItShows

on TestMixedWithWhatIsBehind
   local tPicture
   __MakeWidget numToCodepoint(kSquare)
   set the writtenBlend of widget "Text" to "multiply"
   put __Picture() into tPicture
   TestAssertIs "multiplied", __Quarters(tPicture, 0), \
         "0,0,128" & return & "128,0,0" & return & "128,0,0" & return & "128,0,0"
   TestAssertIs "beside it nothing is", __Pixel(tPicture, 95, 98), "128,128,128"
end TestMixedWithWhatIsBehind

-- Some ways of mixing are such that a picture would take away what is behind it
-- where nothing of it shows too. A letter does not, and so a picture does not: this
-- one is turned, and beside its corners there is nothing of it.
on TestNothingIsTakenAwayBesideIt
   local tPicture
   __MakeWidget numToCodepoint(kSquare)
   set the writtenTurn of widget "Text" to 45
   repeat for each item tBlend in "source over,copy,source in,source out,destination in,destination atop,clear,multiply"
      set the writtenBlend of widget "Text" to tBlend
      put __Picture() into tPicture
      -- (it is between 94,77 and 151,134)
      repeat for each line tPlace in "97,80" & return & "148,80" & return & "97,131" & return & "148,131"
         TestAssertIs "with" && tBlend && "at" && tPlace, __Pixel(tPicture, item 1 of tPlace, item 2 of tPlace), "128,128,128"
      end repeat
   end repeat
end TestNothingIsTakenAwayBesideIt

on TestLettersAndPicturesAreOneText
   local tPicture, tLetter
   __MakeWidget numToCodepoint(kSquare) & "H" & numToCodepoint(kSquare)
   put __Pixels(__Picture(), "141,68,160,108") into tLetter
   TestAssert "there is a letter between them", "0,0,0" is among the lines of tLetter
   repeat for each item tBlend in "copy,source in"
      set the writtenBlend of widget "Text" to tBlend
      put __Picture() into tPicture
      TestAssertIs "with" && tBlend && "the picture is there", __Quarters(tPicture, 0), __Own()
      TestAssertIs "with" && tBlend && "so is the letter", __Pixels(tPicture, "141,68,160,108"), tLetter
   end repeat
end TestLettersAndPicturesAreOneText

private function __Pixels pPicture, pRect
   local tPixels
   repeat with tY = item 2 of pRect to item 4 of pRect - 1
      repeat with tX = item 1 of pRect to item 3 of pRect - 1
         put __Pixel(pPicture, tX, tY) & return after tPixels
      end repeat
   end repeat
   return tPixels
end __Pixels

-- The paint of a text is that of its letters
on TestInAGradient
   local tPicture, tPixels, tGreen
   __MakeWidget numToCodepoint(kSquare) & "H"
   set the writtenGradient of widget "Text" to true
   put __Picture() into tPicture
   TestAssertIs "a picture has its own colors", __Quarters(tPicture, 0), __Own()
   put __Pixels(tPicture, "141,68,180,108") into tPixels
   put false into tGreen
   repeat for each line tPixel in tPixels
      if item 2 of tPixel > 100 and item 1 of tPixel < 20 and item 3 of tPixel < 20 then put true into tGreen
   end repeat
   TestAssert "a letter has the gradient's", tGreen
end TestInAGradient
