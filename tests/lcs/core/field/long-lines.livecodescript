script "CoreFieldLongLines"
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

/*
One line of text that is as long as a file, such as a script of a web page that has
been packed. Where a field wraps it, each line on the screen looked for a line break
(numToChar(11)) through all of the text after it. So a line of 400,000 letters took
three seconds, for each letter typed into it, and one of a million letters 18 seconds.
Now it looks no further than the line goes.
*/

on TestSetup
   -- (with -ui the engine has no fonts on Linux)
   if the platform is "Linux" then TestSkipIfNot "ui"
end TestSetup

private command _MakeField
   if there is a stack "LongLines" then delete stack "LongLines"
   create invisible stack "LongLines"
   set the defaultStack to "LongLines"
   set the rect of this stack to 100, 100, 520, 440
   create field "Text"
   set the rect of field "Text" to 10, 10, 210, 210
   set the dontWrap of field "Text" to false
   set the textFont of field "Text" to "Arimo"
   set the textSize of field "Text" to 12
end _MakeField

on TestTeardown
   if there is a stack "LongLines" then delete stack "LongLines"
end TestTeardown

-- pText as the field shows it, with a return where a line ends
private function _Shown pText
   set the text of field "Text" to pText
   return the formattedText of field "Text"
end _Shown

on TestALineOfAMillionLetters
   local tText, tTime, tShort, tLine, tLong
   _MakeField
   repeat 100
      put "abcd efgh " after tText
   end repeat
   put _Shown(tText) into tShort
   put line 2 of tShort into tLine
   TestAssert "it is wrapped", the number of lines of tShort > 10 and the number of chars of tLine > 10

   repeat 10 times
      put tText after tLong
   end repeat
   put tLong into tText
   put empty into tLong
   repeat 100 times
      put tText after tLong
   end repeat
   TestAssertIs "letters", the number of chars of tLong, 1000000
   put the milliseconds into tTime
   set the text of field "Text" to tLong
   get the formattedHeight of field "Text"
   put "x" before char 10 of field "Text"
   get the formattedHeight of field "Text"
   put the milliseconds - tTime into tTime
   TestAssert "it takes a moment, not half a minute:" && tTime, tTime < 15000
   TestAssert "each line is as long as it was", the formattedHeight of field "Text" >= \
         (the number of lines of tShort - 1) * 1000 * the effective textHeight of field "Text"
end TestALineOfAMillionLetters

-- What is between two line breaks is wrapped as if it were alone. (The formattedText has a return for each
-- line break too)
on TestLineBreaksWhereTextIsWrapped
   local tParts, tPart, tText, tShown, tExpected, tBreak, tWidth
   _MakeField
   put numToChar(11) into tBreak
   put "one two three four five six seven eight nine ten eleven twelve|a|| |thirteen fourteen   |" & \
         "fifteensixteenseventeeneighteennineteentwenty twenty-one|the last of them, which is wrapped as well" into tParts
   repeat with tWidth = 60 to 200 step 7
      set the width of field "Text" to tWidth
      put empty into tText
      put empty into tExpected
      set the itemDelimiter to "|"
      repeat for each item tPart in tParts
         if tText is not empty then
            put tBreak after tText
            put return after tExpected
         end if
         put tPart after tText
         put _Shown(tPart) after tExpected
      end repeat
      put _Shown(tText) into tShown
      replace return with "/" in tShown
      replace return with "/" in tExpected
      TestAssertIs "the lines at" && tWidth, tShown, tExpected
   end repeat
end TestLineBreaksWhereTextIsWrapped
