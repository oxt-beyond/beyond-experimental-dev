script "CoreFieldPropertiesOfChunks"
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
What a part of a field (a char, a word or a line of it) has of its own, and what it
has because of the field or the engine: the first is the property, the second the
effective property. Where the words of the part differ, both are "mixed".
*/

on TestTeardown
   if there is a stack "PropertiesOfChunks" then delete stack "PropertiesOfChunks"
end TestTeardown

private command __Make
   create invisible stack "PropertiesOfChunks"
   set the defaultStack to "PropertiesOfChunks"
   create field "field"
   set the rect of field "field" to 10,10,310,210
   set the text of field "field" to "one two three" & return & "four five six" & return & "seven"
end __Make

private command __AssertRefused pLine, pName, pWhat
   local tError
   try
      do pLine
   catch tError
   end try
   TestAssert pWhat, TestErrorMatches(tError, pName)
end __AssertRefused

on TestTextInItsForms
   __Make
   set the textStyle of word 2 of field "field" to "bold"
   TestAssertIs "htmlText of a part", the htmlText of char 1 to 7 of field "field", \
         "<p>one <b>two</b></p>"
   TestAssertIs "plainText of a part", the plainText of char 5 to 20 of field "field", \
         "two three" & return & "four f"
   TestAssertIs "formattedText of a part", the formattedText of char 5 to 20 of field "field", \
         "two three" & return & "four f"
   repeat for each item tForm in "unicodeText,unicodePlainText,unicodeFormattedText"
      TestAssertIs tForm && "of a part", \
            textDecode(value("the" && tForm && "of char 5 to 20 of field" && quote & "field" & quote), "UTF-16"), \
            "two three" & return & "four f"
   end repeat
end TestTextInItsForms

on TestTextInItsFormsIsSet
   __Make
   set the htmlText of word 2 of field "field" to "<b>zwei</b>"
   TestAssertIs "htmlText", field "field", \
         "one zwei three" & return & "four five six" & return & "seven"
   TestAssertIs "and its style", the textStyle of word 2 of field "field", "bold"
   set the rtfText of word 3 of field "field" to "{\rtf1\ansi {\i drei}}"
   TestAssertIs "rtfText", line 1 of field "field", "one zwei drei"
   TestAssertIs "and its style too", the textStyle of word 3 of field "field", "italic"
   set the unicodeText of word 1 of field "field" to textEncode("eins", "UTF-16")
   TestAssertIs "unicodeText", line 1 of field "field", "eins zwei drei"
   set the text of word 5 of field "field" to "cinq"
   TestAssertIs "text", line 2 of field "field", "four cinq six"
end TestTextInItsFormsIsSet

on TestWhereAPartIs
   __Make
   TestAssertIs "charIndex of the first", the charIndex of char 1 of field "field", 1
   TestAssertIs "charIndex of a word", the charIndex of word 2 of field "field", 5
   TestAssertIs "charIndex of a line", the charIndex of line 2 of field "field", 15
   TestAssertIs "charIndex of a word that is not there", the charIndex of word 9 of field "field", 34
   TestAssertIs "lineIndex of a word", the lineIndex of word 2 of line 2 of field "field", 2
   TestAssertIs "lineIndex of a line", the lineIndex of line 3 of field "field", 3
   __AssertRefused "get the charIndex of field" && quote & "field" & quote, \
         "EE_OBJECT_GETNOPROP", "the field has no charIndex"
   __AssertRefused "set the charIndex of char 1 of field" && quote & "field" & quote && "to 3", \
         "EE_OBJECT_SETNOPROP", "a charIndex is not set"
end TestWhereAPartIs

on TestOneStyleOfAPart
   __Make
   set the textStyle["bold"] of word 2 of field "field" to true
   TestAssertIs "set", the textStyle of word 2 of field "field", "bold"
   TestAssertIs "read", the textStyle["bold"] of word 2 of field "field", true
   TestAssertIs "another style of it", the textStyle["italic"] of word 2 of field "field", false
   TestAssertIs "a word with no style", the textStyle["bold"] of word 1 of field "field", empty
   TestAssertIs "effective", the effective textStyle["bold"] of word 1 of field "field", false
   TestAssertIs "words that differ", the textStyle["bold"] of word 1 to 2 of field "field", "mixed"

   set the textStyle["italic"] of word 2 of field "field" to true
   TestAssertIs "a second style", the textStyle of word 2 of field "field", "bold,italic"
   set the textStyle["bold"] of word 2 of field "field" to false
   TestAssertIs "the first is taken away", the textStyle of word 2 of field "field", "italic"
end TestOneStyleOfAPart

on TestOneStyleOfAField
   __Make
   TestAssertIs "none", the textStyle["bold"] of field "field", false
   set the textStyle["bold"] of field "field" to true
   TestAssertIs "set", the textStyle["bold"] of field "field", true
   TestAssertIs "effective of a word", the effective textStyle["bold"] of word 1 of field "field", true
   TestAssertIs "of the word itself", the textStyle["bold"] of word 1 of field "field", empty
   set the textStyle["underline"] of field "field" to true
   TestAssertIs "a second style", the textStyle of field "field", "bold,underline"
   set the textStyle["bold"] of field "field" to false
   TestAssertIs "the first is taken away", the textStyle of field "field", "underline"
end TestOneStyleOfAField

on TestColoursOfParts
   __Make
   set the backgroundColor of line 2 of field "field" to "yellow"
   set the backgroundColor of word 1 of line 1 of field "field" to "green"
   set the foregroundColor of word 2 of line 1 of field "field" to "red"

   TestAssertIs "background of a line", the backgroundColor of line 2 of field "field", "255,255,0"
   TestAssertIs "effective", the effective backgroundColor of line 2 of field "field", "255,255,0"
   TestAssertIs "a word in it has none", \
         the backgroundColor of word 1 of line 2 of field "field", empty
   TestAssertIs "effective, a word has the field's", \
         the effective backgroundColor of word 1 of line 2 of field "field", \
         the effective backgroundColor of field "field"

   TestAssertIs "background of a word", \
         the backgroundColor of word 1 of line 1 of field "field", "0,255,0"
   TestAssertIs "effective", \
         the effective backgroundColor of word 1 of line 1 of field "field", "0,255,0"
   TestAssertIs "its line has none", the backgroundColor of line 1 of field "field", empty

   TestAssertIs "words with other colours", \
         the foregroundColor of word 1 to 2 of line 1 of field "field", "mixed"
   TestAssertIs "effective", \
         the effective foregroundColor of word 1 to 2 of line 1 of field "field", "mixed"
   TestAssertIs "words with other backgrounds", \
         the backgroundColor of word 1 to 2 of line 1 of field "field", "mixed"
end TestColoursOfParts

on TestEffectiveSettingsOfLines
   __Make
   set the borderWidth of line 2 of field "field" to 3
   set the borderColor of line 2 of field "field" to "red"
   set the padding of line 2 of field "field" to 5
   repeat for each item tCase in "borderWidth/3/0,padding/5/0"
      set the itemDelimiter to "/"
      TestAssertIs "effective" && item 1 of tCase, \
            value("the effective" && item 1 of tCase && "of line 2 of field 1"), item 2 of tCase
      TestAssertIs "effective" && item 1 of tCase && "of a line that has none", \
            value("the effective" && item 1 of tCase && "of line 1 of field 1"), item 3 of tCase
      TestAssertIs item 1 of tCase && "of a line that has none", \
            value("the" && item 1 of tCase && "of line 1 of field 1"), empty
      TestAssertIs "effective" && item 1 of tCase && "of lines that differ", \
            value("the effective" && item 1 of tCase && "of line 1 to 2 of field 1"), "mixed"
      set the itemDelimiter to comma
   end repeat
   TestAssertIs "effective borderColor", the effective borderColor of line 2 of field "field", "255,0,0"
   TestAssertIs "of a line that has none", the effective borderColor of line 1 of field "field", empty

   set the listStyle of line 2 of field "field" to "decimal"
   TestAssertIs "effective listIndex", the effective listIndex of line 2 of field "field", 0
   set the listIndex of line 2 of field "field" to 7
   TestAssertIs "effective listIndex when it is set", the effective listIndex of line 2 of field "field", 7
   TestAssertIs "listIndex", the listIndex of line 2 of field "field", 7
end TestEffectiveSettingsOfLines

on TestTextShift
   __Make
   set the textShift of word 2 of line 1 of field "field" to 4
   TestAssertIs "effective", the effective textShift of word 2 of line 1 of field "field", 4
   TestAssertIs "effective, a word that has none", \
         the effective textShift of word 1 of line 1 of field "field", 0
   TestAssertIs "a word that has none", the textShift of word 1 of line 1 of field "field", empty
   TestAssertIs "words that differ", \
         the effective textShift of line 1 of field "field", "mixed"
end TestTextShift

on TestVisitedLinks
   __Make
   set the linkText of word 3 of line 1 of field "field" to "somewhere"
   set the textStyle of word 3 of line 1 of field "field" to "link"
   TestAssertIs "not visited", the visited of word 3 of line 1 of field "field", false
   set the visited of word 3 of line 1 of field "field" to true
   TestAssertIs "visited", the visited of word 3 of line 1 of field "field", true
end TestVisitedLinks

/*
In LiveCode the engine forgets one use of something else in memory each time that it
answers "mixed" here. It then ends with a crash, at the latest when it quits.
*/
on TestEffectiveBackgroundsThatDiffer
   __Make
   set the backgroundColor of word 1 of line 1 of field "field" to "green"
   local tAll
   repeat 50 times
      put the effective backgroundColor of word 1 to 2 of line 1 of field "field" after tAll
   end repeat
   TestAssertIs "effective", tAll, replaceText(format("%50s", empty), space, "mixed")
end TestEffectiveBackgroundsThatDiffer

-- (A line and an item that are not there are added. What is counted from the end of them is not there
-- then, and is at the start of the text, as in "put x into item -1 of line 9")
on TestPartsOfWhatIsNotThere
   local tPart, tText, tMore, tProperty
   __Make
   put the text of field "field" into tText
   repeat for each item tPart in "item -1 of line 9,item 2 to -1 of line 9,sentence -1 of line 9,trueword -1 of item 3 of line 1,trueword 1 to -1 of line 9,token -1 of line 9,codepoint -1 of item 9,codeunit -2 to -1 of line 9,paragraph -1 of line 9,trueword -1 of item 2 of line 5"
      put tText into tMore
      if tPart contains "line 9" then put "//////" after tMore
      if tPart contains "item 3 of line 1" then put ",," after line 1 of tMore
      if tPart contains "item 9" then put ",,,,,,,," after tMore
      if tPart contains "item 2 of line 5" then put "//," after tMore
      replace "/" with return in tMore
      repeat for each item tProperty in "textStyle,metadata"
         set the text of field "field" to tText
         do "set the" && tProperty && "of" && tPart && "of field" && quote & "field" & quote && "to" && quote & "bold" & quote
         TestAssertIs tProperty && "of" && tPart & ": what is added", the text of field "field", tMore
         TestAssert tProperty && "of" && tPart & ": nothing else changes", \
               "bold" is not in the htmlText of field "field" and "<b>" is not in the htmlText of field "field"
      end repeat
   end repeat
   put "x" after field "field"
   TestAssertIs "the field goes on", the text of field "field", tMore & "x"
end TestPartsOfWhatIsNotThere

-- (The emoji is one byte and two code units, so that the bytes end before the place where the line
-- is added. The last byte was looked for far behind the end of the text, and the engine ended)
on TestBytesOfALineThatIsNotThere
   local tText
   __Make
   put "a" & numToCodepoint(128512) & "b" & return & "end" into tText
   set the text of field "field" to tText
   set the textStyle of byte -1 of line 9 of field "field" to "bold"
   TestAssertIs "the lines are added", the text of field "field", tText & format("\n\n\n\n\n\n\n")
   TestAssertIs "nothing of it is bold", the textStyle of line 1 to 2 of field "field", empty
   put "x" after line 2 of field "field"
   TestAssertIs "the field goes on", line 1 to 2 of field "field", tText & "x"

   set the text of field "field" to tText
   set the textStyle of byte 1 of item 3 of line 1 of field "field" to "bold"
   TestAssertIs "the items are added where they belong", the text of field "field", replaceText(tText, return, ",," & return)
end TestBytesOfALineThatIsNotThere

-- (Bytes go on behind the part that they are counted in. Behind the last line the first one came again,
-- so that it got what was set for them, and a large number went round and round)
on TestBytesBehindTheEndOfTheText
   local tBytes, tBold, tText, tChar
   __Make
   put "one" & return & "two" & return & "end" into tText
   set the itemDelimiter to ":"
   repeat for each item tBytes in "4:9:3 to 4:3 to 9:-2 to 9:2 to 3000000:3000000 to 4000000"
      set the text of field "field" to tText
      do "set the textStyle of byte" && tBytes && "of line 3 of field" && quote & "field" & quote && "to" && quote & "bold" & quote
      put empty into tBold
      repeat with tChar = 1 to the number of chars of tText
         if the textStyle of char tChar of field "field" is "bold" then put char tChar of tText after tBold
      end repeat
      TestAssertIs "bold of byte" && tBytes, tBold, char (word 1 of tBytes) to (word -1 of tBytes) of "end"

      do "set the hidden of byte" && tBytes && "of line 3 of field" && quote & "field" & quote && "to true"
      TestAssertIs "hidden of byte" && tBytes, (the hidden of line 1 of field "field") & (the hidden of line 2 of field "field") & (the hidden of line 3 of field "field"), "falsefalsetrue"
      TestAssertIs "the text with byte" && tBytes, the text of field "field", tText
   end repeat
end TestBytesBehindTheEndOfTheText
