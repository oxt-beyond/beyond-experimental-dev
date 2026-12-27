script "CoreStringsCodepointProperties"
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
What the Unicode standard says of a character. The answers are those of LiveCode
9.6.3, and those that Python's unicodedata has.
*/

-- One line for each: the character, the property, and its value. "chars" stands
-- before the numbers of the characters that the value consists of.
private function _Properties
   local tList
   put "32,White Space,true" & return after tList
   put "32,Pattern White Space,true" & return after tList
   put "32,POSIX BLANK,true" & return after tList
   put "32,POSIX PRINT,true" & return after tList
   put "32,POSIX GRAPH,false" & return after tList
   put "32,General Category,Space_Separator" & return after tList
   put "40,Bidi Mirrored,true" & return after tList
   put "40,Bidi Mirroring Glyph,chars 41" & return after tList
   put "40,Bidi Paired Bracket,chars 41" & return after tList
   put "40,Bidi Paired Bracket Type,Open" & return after tList
   put "40,General Category,Open_Punctuation" & return after tList
   put "40,Pattern Syntax,true" & return after tList
   put "65,Alphabetic,true" & return after tList
   put "65,ASCII Hex Digit,true" & return after tList
   put "65,Uppercase,true" & return after tList
   put "65,Lowercase,false" & return after tList
   put "65,General Category,Uppercase_Letter" & return after tList
   put "65,Script,Latin" & return after tList
   put "65,Block,Basic_Latin" & return after tList
   put "65,Bidi Class,Left_To_Right" & return after tList
   put "65,East Asian Width,Narrow" & return after tList
   put "65,Line Break,Alphabetic" & return after tList
   put "65,Sentence Break,Upper" & return after tList
   put "65,Word Break,ALetter" & return after tList
   put "65,Simple Lowercase Mapping,chars 97" & return after tList
   put "65,Lowercase Mapping,chars 97" & return after tList
   put "65,Case Folding,chars 97" & return after tList
   put "65,Numeric Type,None" & return after tList
   put "65,CASE SENSITIVE,true" & return after tList
   put "65,Changes When Lowercased,true" & return after tList
   put "188,Decomposition Type,Fraction" & return after tList
   put "188,Numeric Type,Numeric" & return after tList
   put "188,Numeric Value,0.25" & return after tList
   put "188,NFKD Quick Check,No" & return after tList
   put "188,NFC Quick Check,Yes" & return after tList
   put "188,General Category,Other_Number" & return after tList
   put "223,Uppercase Mapping,chars 83 83" & return after tList
   put "223,Simple Uppercase Mapping,chars 223" & return after tList
   put "223,Case Folding,chars 115 115" & return after tList
   put "223,Simple Case Folding,chars 223" & return after tList
   put "453,General Category,Titlecase_Letter" & return after tList
   put "453,Simple Titlecase Mapping,chars 453" & return after tList
   put "453,Uppercase Mapping,chars 452" & return after tList
   put "453,Lowercase Mapping,chars 454" & return after tList
   put "768,Canonical Combining Class,Above" & return after tList
   put "768,Grapheme Extend,true" & return after tList
   put "768,Diacritic,true" & return after tList
   put "768,Joining Type,Transparent" & return after tList
   put "768,NFC Quick Check,Maybe" & return after tList
   put "768,Grapheme Cluster Break,Extend" & return after tList
   put "1488,Bidi Class,Right_To_Left" & return after tList
   put "1488,Script,Hebrew" & return after tList
   put "1632,Numeric Value,0" & return after tList
   put "1632,Numeric Type,Decimal" & return after tList
   put "1632,General Category,Decimal_Number" & return after tList
   put "1632,Bidi Class,Arabic_Number" & return after tList
   put "4352,Hangul Syllable Type,Leading_Jamo" & return after tList
   put "4352,East Asian Width,Wide" & return after tList
   put "65535,Noncharacter Codepoint,true" & return after tList
   put "65535,General Category,Unassigned" & return after tList
   put "66600,Simple Uppercase Mapping,chars 66560" & return after tList
   put "66600,Uppercase Mapping,chars 66560" & return after tList
   put "66600,General Category,Lowercase_Letter" & return after tList
   put "128512,General Category,Other_Symbol" & return after tList
   return tList
end _Properties

on TestCodepointProperties
   local tLine, tValue, tExpected, tChar, tNumbers
   repeat for each line tLine in _Properties()
      put item 3 of tLine into tExpected
      put codepointProperty(numToCodepoint(item 1 of tLine), item 2 of tLine) into tValue
      if tExpected begins with "chars " then
         put "chars" into tNumbers
         repeat for each codepoint tChar in tValue
            put space & codepointToNum(tChar) after tNumbers
         end repeat
         put tNumbers into tValue
      end if
      TestAssertIs item 2 of tLine && "of the character" && item 1 of tLine, tValue, tExpected
   end repeat
end TestCodepointProperties

-- Upper and lower case are the same in a name, and so are a space and a "_".
on TestCodepointPropertyNames
   TestAssertIs "in lower case", codepointProperty("A", "general category"), "Uppercase_Letter"
   TestAssertIs "with a _", codepointProperty("A", "General_Category"), "Uppercase_Letter"
end TestCodepointPropertyNames

on _PropertyOfTwo
   get codepointProperty("AB", "Script")
end _PropertyOfTwo

on _PropertyOfNone
   get codepointProperty(empty, "Script")
end _PropertyOfNone

on _PropertyThatIsNone
   get codepointProperty("A", "Colour")
end _PropertyThatIsNone

on TestCodepointPropertyRefuses
   TestAssertThrow "two characters", "_PropertyOfTwo", the long id of me, "EE_CODEPOINTPROPERTY_BADCODEPOINT"
   TestAssertThrow "no character", "_PropertyOfNone", the long id of me, "EE_CODEPOINTPROPERTY_BADCODEPOINT"
   TestAssertThrow "a property that is none", "_PropertyThatIsNone", the long id of me, "EE_CODEPOINTPROPERTY_BADPROPERTY"
end TestCodepointPropertyRefuses
