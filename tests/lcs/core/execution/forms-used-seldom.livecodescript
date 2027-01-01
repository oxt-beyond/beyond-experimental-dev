script "CoreExecutionFormsUsedSeldom"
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

-- Forms of everyday statements that few scripts use: parts of a button's text, filter of
-- what is no variable, repeat for each paragraph, a list that changes while it is gone
-- through, and a picture with a palette that goes to a file.

local sFile

on TestTeardown
   if there is a stack "Seldom" then delete stack "Seldom"
   if sFile is not empty and there is a file sFile then delete file sFile
end TestTeardown

private command _Start
   create invisible stack "Seldom"
   set the defaultStack to "Seldom"
end _Start

-- A button, a field and an image are containers, and so are the parts of a button's text
on TestPartsOfAButton
   local tCase
   _Start
   create button "b"
   set the itemDelimiter to "="
   repeat for each line tCase in _ButtonCases()
      set the text of button "b" to "one" & return & "two"
      do item 1 of tCase
      get the text of button "b"
      replace return with "/" in it
      TestAssertIs item 1 of tCase, it, item 2 of tCase
   end repeat
end TestPartsOfAButton

private function _ButtonCases
   return _Quoted("put 'X' into char 2 of button 1=oXe/two" & return & "put 'X' after line 1 of button 1=oneX/two" & return \
         & "put 'X' before line 2 of button 1=one/Xtwo" & return & "put 'X' after button 1=one/twoX" & return \
         & "put 'X' before button 1=Xone/two" & return & "put 'X' into button 1=X" & return & "put 'X' into char 1 to 2 of line 2 of button 1=one/Xo" & return \
         & "put 'X' into word 2 of button 1=one/X" & return & "delete char 1 of button 1=ne/two" & return \
         & "delete line 1 of button 1=two" & return & "replace 'o' with '0' in button 1=0ne/tw0")
end _ButtonCases

private function _Quoted pText
   replace "'" with quote in pText
   return pText
end _Quoted

on TestFilterWhatIsNoVariable
   put "left" into it
   filter lines of ("ab" & return & "cd" & return & "ae") with "a*"
   TestAssertIs "it has what is left", it, "ab" & return & "ae"
   filter lines of ("ab" & return & "cd") with "z*"
   TestAssertIs "nothing is left", it, empty
   filter items of ("ab,cd" & ",ae") without "a*"
   TestAssertIs "items", it, "cd"
end TestFilterWhatIsNoVariable

on TestRepeatForEachParagraph
   local tParagraph, tAll
   repeat for each paragraph tParagraph in "one" & return & "two words" & return & return & "three"
      put "[" & tParagraph & "]" after tAll
   end repeat
   TestAssertIs "each paragraph", tAll, "[one][two words][][three]"
end TestRepeatForEachParagraph

-- What is gone through is what was there when it began
on TestAListThatChanges
   local tList, tIndex, tElement, tKey, tSeen
   repeat with tIndex = 1 to 5
      put "v" & tIndex into tList[tIndex]
   end repeat
   repeat for each element tElement in tList
      put tElement & space after tSeen
      if tElement is "v2" then
         delete variable tList[4]
         put "new" into tList[6]
      end if
   end repeat
   TestAssertIs "each element", tSeen, "v1 v2 v3 v4 v5 "
   TestAssertIs "and what is left of them", the number of elements of tList, 5
   put empty into tSeen
   repeat for each key tKey in tList
      add 1 to tSeen
      put "x" into tList[tKey & "b"]
   end repeat
   TestAssertIs "each key", tSeen, 5
   TestAssertIs "and those that came", the number of elements of tList, 10
end TestAListThatChanges

-- A picture with a palette, in a file. (The palettes themselves are in
-- graphics/export-palettes.)
on TestAPaletteInAFile
   local tData, tDot, tCase, tPalette
   TestSkipIfNot "write"
   _Start
   put the tempName into sFile
   repeat with tDot = 0 to 399
      put binaryEncode("CCCC", 0, tDot mod 256, (tDot * 7) mod 256, (tDot * 13) mod 256) after tData
   end repeat
   create image "i"
   set the rect of image "i" to 0, 0, 20, 20
   set the imageData of image "i" to tData
   create image "From file"
   put "255,0,0" & return & "0,255,0" & return & "0,0,255" into tPalette
   repeat for each item tCase in "with 16 color optimized palette=16,with palette tPalette=3,with standard palette=256"
      set the itemDelimiter to "="
      do "export image 1 to file sFile as GIF" && item 1 of tCase
      TestAssertIs "the export" && item 1 of tCase, the result, empty
      set the filename of image "From file" to empty
      set the filename of image "From file" to sFile
      get _Colours(the imageData of image "From file")
      TestAssert item 1 of tCase && "has" && it && "colours", it > 1 and it <= item 2 of tCase
      set the itemDelimiter to comma
   end repeat
end TestAPaletteInAFile

private function _Colours pData
   local tDot, tColours
   repeat with tDot = 0 to (the number of bytes of pData) div 4 - 1
      get byte tDot * 4 + 2 to tDot * 4 + 4 of pData
      put true into tColours[byteToNum(byte 1 of it), byteToNum(byte 2 of it), byteToNum(byte 3 of it)]
   end repeat
   return the number of elements of tColours
end _Colours
