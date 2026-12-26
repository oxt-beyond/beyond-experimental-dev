script "ScriptEditorColorsBesideSpecialLetters"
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

-- The engine colors a line of a script in one way if it has native characters only,
-- and in another if it has a Greek letter, a curly quote or an emoji. The words, the
-- literals and the comments of the line have the same colors either way.

private function _Lines pLetter
   local tText
   put "on mouseUp" & return into tText
   put "   put" && quote & "a" & pLetter & "b" & quote && "into tSome -- a" & pLetter & "b" & return after tText
   put "   # " & pLetter && "put" && quote & "a" & quote & return after tText
   put "   answer" && quote & pLetter & quote && "/*" && pLetter && "put */" && "with" && quote & "OK" & quote & return after tText
   put "   get t" & pLetter && "+ 12" & return after tText
   put "end mouseUp" after tText
   return tText
end _Lines

-- What color each char has, as letters
private function _Colors
   local tChar, tShown
   repeat with tChar = 1 to the number of chars of field "Script"
      if char tChar of field "Script" is return then
         put return after tShown
      else
         switch the foregroundColor of char tChar of field "Script"
            case "200,0,0"
               put "s" after tShown
               break
            case "0,150,0"
               put "c" after tShown
               break
            case "0,0,200"
               put "k" after tShown
               break
            default
               put "." after tShown
         end switch
      end if
   end repeat
   return tShown
end _Colors

on TestSameColorsBesideSpecialLetters
   local tClasses, tKeywords, tPlain, tLetter, tColors
   put "200,0,0" into tClasses["literal color"]
   put "0,150,0" into tClasses["singlecomment color"]
   put "0,150,0" into tClasses["multicomment color"]
   put "0,0,200" into tClasses["keyword color"]
   create invisible stack "ColorsBesideSpecialLetters"
   set the defaultStack to "ColorsBesideSpecialLetters"
   create field "Script"

   repeat for each item tLetter in "0x78,0xE9,0x3B1,0x20AC,0x4E2D"
      set the text of field "Script" to _Lines(numToCodepoint(tLetter))
      _internal script configure classes tClasses
      _internal script configure keywords tKeywords
      _internal script colorize char 1 to (the number of chars of field "Script") of field "Script"
      put _Colors() into tColors
      if tLetter is 0x78 then
         put tColors into tPlain
         TestAssert "a literal and a comment have their colors", tPlain contains "sssss" and tPlain contains "cccccc"
         TestAssert "they have them in the right place", char 8 to 12 of line 2 of tPlain is "sssss" and char 25 to -1 of line 2 of tPlain is "cccccc"
      else
         TestAssert "the same colors with" && tLetter, tColors is tPlain
         if tColors is not tPlain then
            TestDiagnostic tColors
         end if
      end if
      TestAssert "the text stays with" && tLetter, the text of field "Script" is _Lines(numToCodepoint(tLetter))
   end repeat
   delete stack "ColorsBesideSpecialLetters"
end TestSameColorsBesideSpecialLetters
