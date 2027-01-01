script "CoreStringsOldEncodings"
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
uniEncode and uniDecode with the name of an encoding, as they were used
before textEncode and textDecode; and what codepointProperty tells of a
character.
*/

private function __Utf16 pText
   return textEncode(pText, "UTF-16")
end __Utf16

on TestUniEncodeWithAnEncoding
   local tText
   put "abc" & numToCodepoint(233) & numToCodepoint(0x263A) into tText
   TestAssertIs "UTF8", uniEncode(textEncode(tText, "UTF-8"), "UTF8"), __Utf16(tText)
   TestAssertIs "nothing", uniEncode(empty, "UTF8"), empty
   TestAssertIs "ANSI", uniEncode("abc", "ANSI"), __Utf16("abc")
   repeat for each item tName in "Japanese,Korean,Chinese,Russian,Polish,Greek,Turkish,Hebrew,Arabic,Thai"
      TestAssertIs tName, uniEncode("abc", tName), __Utf16("abc")
   end repeat
   TestAssertIs "the name of none", uniEncode("abc", "nonsense"), __Utf16("abc")
end TestUniEncodeWithAnEncoding

on TestUniDecodeWithAnEncoding
   local tText
   put "abc" & numToCodepoint(233) & numToCodepoint(0x263A) into tText
   TestAssertIs "UTF8", uniDecode(__Utf16(tText), "UTF8"), textEncode(tText, "UTF-8")
   TestAssertIs "nothing", uniDecode(empty, "UTF8"), empty
   TestAssertIs "ANSI", uniDecode(__Utf16("abc"), "ANSI"), "abc"
   repeat for each item tName in "Japanese,Korean,Chinese,Russian,Polish,Greek,Turkish,Hebrew,Arabic,Thai"
      TestAssertIs tName, uniDecode(__Utf16("abc"), tName), "abc"
   end repeat
end TestUniDecodeWithAnEncoding

-- Letters that an encoding has no sign for (a face, and a letter of Hindi), in a text of
-- some length. What is around them comes out
on TestUniDecodeOfLettersThatAreNotThere
   local tName, tText, tResult
   put "before" & numToCodepoint(0x1F600) & "and" & numToCodepoint(0x0905) & "after them, and a few words more" into tText
   repeat for each item tName in "Japanese,Korean,Chinese,Russian,Polish,Greek,Turkish,Hebrew,Arabic,Thai"
      put uniDecode(__Utf16(tText), tName) into tResult
      TestAssert tName && "(" & tResult & ")", \
            tResult begins with "before" and tResult ends with "after them, and a few words more"
   end repeat
end TestUniDecodeOfLettersThatAreNotThere

on TestAccentsInANSI
   TestAssertIs "to UTF-16", uniEncode("caf" & numToCodepoint(233), "ANSI"), __Utf16("caf" & numToCodepoint(233))
   TestAssertIs "from UTF-16", uniDecode(__Utf16("caf" & numToCodepoint(233)), "ANSI"), "caf" & numToCodepoint(233)
end TestAccentsInANSI

-- (Linux takes a byte of each. On a Mac what comes after such a character went to the start
-- of the text, or behind its end)
on TestCharactersThatANSILacks
   local tText
   TestSkipIfNot "platform", "MacOS,Win32"
   put "a" & numToCodepoint(0x4E00) & "b" into tText
   TestAssertIs "one in the middle", uniDecode(__Utf16(tText), "ANSI"), "a?b"
   TestAssertIs "many", uniDecode(__Utf16(tText & tText & tText), "ANSI"), "a?ba?ba?b"
   TestAssertIs "one at the end", uniDecode(__Utf16("abc" & numToCodepoint(0x4E00)), "ANSI"), "abc?"
end TestCharactersThatANSILacks

on TestCodepointProperty
   TestAssertIs "Uppercase of a", codepointProperty("a", "Uppercase"), false
   TestAssertIs "Uppercase of A", codepointProperty("A", "Uppercase"), true
   TestAssertIs "General_Category of a", codepointProperty("a", "General_Category"), "Lowercase_Letter"
   TestAssertIs "General_Category of 1", codepointProperty("1", "General_Category"), "Decimal_Number"
   TestAssertIs "Script of a", codepointProperty("a", "Script"), "Latin"
   TestAssertIs "Script of alpha", codepointProperty(numToCodepoint(0x3B1), "Script"), "Greek"
end TestCodepointProperty

private function __ErrorOfCodepointProperty pText, pProperty
   try
      get codepointProperty(pText, pProperty)
   catch tError
      return tError
   end try
   return empty
end __ErrorOfCodepointProperty

on TestCodepointPropertyRefuses
   TestAssert "two characters", __ErrorOfCodepointProperty("ab", "Uppercase") is not empty
   TestAssert "nothing", __ErrorOfCodepointProperty(empty, "Uppercase") is not empty
   TestAssert "a property there is not", __ErrorOfCodepointProperty("a", "nonsense") is not empty
end TestCodepointPropertyRefuses
