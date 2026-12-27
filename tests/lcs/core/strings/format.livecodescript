script "CoreStringsFormat"
-- Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
-- (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
-- Seth Morrow (2026); its Git history and CHANGELOG.md say what changed.

/*
Copyright (C) 2017 LiveCode Ltd.

This file is part of LiveCode.

LiveCode is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

LiveCode is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with LiveCode.  If not see <http://www.gnu.org/licenses/>.  */

on TestFormatMultipleHex
   TestAssert "Format multiple hex", format("\xaa\xbb") is numToByte(0xaa)&numToByte(0xbb)
end TestFormatMultipleHex

-- OXT-Beyond: whole numbers too large for 32 bits. format("%d", 3000000000)
-- gave -2147483648 on x86 and 2147483647 on ARM (LiveCode Community 9.6.3
-- too).
on TestFormatWideIntegers
   TestAssert "format %d above 32 bits", format("%d", 3000000000) is "3000000000"
   TestAssert "format %d of 2^40", format("%d", 2^40) is "1099511627776"
   TestAssert "format %d below 32 bits", format("%d", -3000000000) is "-3000000000"
   TestAssert "format %i above 32 bits", format("%i", 3000000000) is "3000000000"
   TestAssert "format %d rounds a wide number as a narrow one", format("%d", 3000000000.5) is "3000000001"
   TestAssert "format %8d pads a wide number", format("%14d|", 3000000000) is "    3000000000|"
   TestAssert "format %u above 31 bits", format("%u", 3000000000) is "3000000000"
   TestAssert "format %u above 32 bits", format("%u", 2^40) is "1099511627776"
   TestAssert "format %x above 31 bits", format("%x", 3000000000) is "b2d05e00"
   TestAssert "format %X above 32 bits", format("%X", 2^40) is "10000000000"
   TestAssert "format %o above 32 bits", format("%o", 2^33) is "100000000000"
   TestAssert "format two wide numbers and text", format("%d %s %d", 2^40, "and", 2^41) is "1099511627776 and 2199023255552"
end TestFormatWideIntegers

-- What format gave before for numbers that fit in 32 bits, which is not to
-- change.
on TestFormatNarrowIntegersUnchanged
   TestAssert "format %d", format("%d", 42) is "42"
   TestAssert "format %d negative", format("%d", -42) is "-42"
   TestAssert "format %d rounds", format("%d", 2.5) is "3" and format("%d", -2.5) is "-3"
   TestAssert "format %d largest 32-bit", format("%d", 2147483647) is "2147483647"
   TestAssert "format %d smallest 32-bit", format("%d", -2147483648) is "-2147483648"
   TestAssert "format %05d", format("%05d", 42) is "00042"
   TestAssert "format %x of -1", format("%x", -1) is "ffffffff"
   TestAssert "format %u of -1", format("%u", -1) is "4294967295"
   TestAssert "format %c", format("%c", 65) is "A"
   TestAssert "format %hd", format("%hd", 70000) is "4464"
end TestFormatNarrowIntegersUnchanged

-- OXT-Beyond: "\x" with one hexadecimal digit after it, as in LiveCode 6.
-- The engine ended with a crash. (The formats are not literals, as an escape
-- that a literal format has is the compiler's to read.)
on TestFormatOneHexDigit
   local tFormat
   put "a\x4" into tFormat
   TestAssertIs "one digit at the end", format(tFormat), "a" & numToChar(4)
   put "a\x4z" into tFormat
   TestAssertIs "one digit and a letter", format(tFormat), "a" & numToChar(4) & "z"
   put "a\xfg" into tFormat
   TestAssertIs "one digit that is a letter", format(tFormat), "a" & numToChar(15) & "g"
   put "a\x414" into tFormat
   TestAssertIs "two digits and a digit", format(tFormat), "aA4"
   put "a\x4" & numToCodepoint(0x0664) into tFormat
   TestAssertIs "one digit and another script's", format(tFormat), "a" & numToChar(4) & numToCodepoint(0x0664)
end TestFormatOneHexDigit

-- Leaves other text in the memory that the next short texts are put in.
private command _WriteOverMemory
   local tTexts, tIndex
   repeat with tIndex = 1 to 300
      put char 1 to 23 of "xyzxyzxyzxyzxyzxyzxyzxyzxyz" into tTexts[tIndex]
   end repeat
end _WriteOverMemory

-- OXT-Beyond: a format that ends in "\" or in "\x" was read on past its end,
-- into whatever was in memory there. What comes out is what came out when
-- that was nothing: a null character.
on TestFormatEndsInBackslash
   local tFormat
   put "\" into tFormat
   TestAssertIs "a backslash alone", format(tFormat), null
   put "abcdefg\" into tFormat
   _WriteOverMemory
   TestAssertIs "a backslash at the end", format(tFormat), "abcdefg" & null
   put "abcdef\x" into tFormat
   _WriteOverMemory
   TestAssertIs "a backslash and an x at the end", format(tFormat), "abcdef" & null
end TestFormatEndsInBackslash

-- OXT-Beyond: flags that are given again and again change nothing. There was
-- room for some thirty, and the engine ended when there were more.
on TestFormatManyFlags
   local tFlags
   repeat 60 times
      put "-" after tFlags
   end repeat
   TestAssertIs "sixty minus signs", format("%" & tFlags & "5d|", 12), "12   |"
   TestAssertIs "and for a string", format("%" & tFlags & "5s|", "ab"), "ab   |"
   put empty into tFlags
   repeat 5000 times
      put "+0" after tFlags
   end repeat
   TestAssertIs "ten thousand flags", format("%" & tFlags & "5d|", 12), "+0012|"
   TestAssertIs "a few", format("%-+5d|%05d|%#x", 12, 12, 255), "+12  |00012|0xff"
end TestFormatManyFlags

-- OXT-Beyond: where a number ends half-way between two texts, the C library
-- decides. The one in the Windows engine takes the half away from zero, as in
-- LiveCode; those of the other platforms go to the even digit. In a newer
-- Windows SDK it goes to the even digit too, so that an engine built with that
-- one would give other text for the same numbers (BUILDING.md, section 2.1).
private function _OnWindowsOrElsewhere pOnWindows, pElsewhere
   if the platform is "win32" then
      return pOnWindows
   end if
   return pElsewhere
end _OnWindowsOrElsewhere

on TestFormatHalves
   TestAssertIs "format %.0f of 0.5", format("%.0f", 0.5), _OnWindowsOrElsewhere("1", "0")
   TestAssertIs "format %.0f of 1.5", format("%.0f", 1.5), "2"
   TestAssertIs "format %.0f of 2.5", format("%.0f", 2.5), _OnWindowsOrElsewhere("3", "2")
   TestAssertIs "format %.0f of -2.5", format("%.0f", -2.5), _OnWindowsOrElsewhere("-3", "-2")
   TestAssertIs "format %.2f of 0.125", format("%.2f", 0.125), _OnWindowsOrElsewhere("0.13", "0.12")
   TestAssertIs "format %.2f of 1.005, which is a little less", format("%.2f", 1.005), "1.00"
   TestAssertIs "format %.2e of 12.25", format("%.2e", 12.25), _OnWindowsOrElsewhere("1.23e+01", "1.22e+01")
   TestAssertIs "format %.2g of 0.125", format("%.2g", 0.125), _OnWindowsOrElsewhere("0.13", "0.12")
end TestFormatHalves

on TestHalvesAsText
   TestAssertIs "text of 3 / 128", (3 / 128) & empty, "0.023438"
   TestAssertIs "text of 5 / 128", (5 / 128) & empty, _OnWindowsOrElsewhere("0.039063", "0.039062")
   TestAssertIs "text of -5 / 128", (-5 / 128) & empty, _OnWindowsOrElsewhere("-0.039063", "-0.039062")
   set the numberFormat to "0.00"
   TestAssertIs "text of 0.125 with two places", (0.125 + 0) & empty, _OnWindowsOrElsewhere("0.13", "0.12")
   set the numberFormat to "0"
   TestAssertIs "text of 2.5 without places", (2.5 + 0) & empty, _OnWindowsOrElsewhere("3", "2")
   TestAssertIs "text of -2.5 without places", (-2.5 + 0) & empty, _OnWindowsOrElsewhere("-3", "-2")
end TestHalvesAsText

-- With a width that no text can have the C library makes none. The engine took
-- the -1 that it says then for the length of the text, and ended. LiveCode's
-- 32-bit engines said that there is an error in what "get" got: 223.
on TestFormatWidthThatNoTextHas
   local tWidth, tError, tFormat
   repeat for each item tWidth in "3000000000,-3000000000,1e308"
      repeat for each item tFormat in "%*d,%*x,%0*d"
         try
            get format(tFormat, tWidth, 1)
            put "no error" into tError
         catch tError
         end try
         TestAssertIs tFormat && "with a width of" && tWidth, item 1 of line 1 of tError, 223
      end repeat
   end repeat
   TestAssertIs "a width of 5", format("%*d", 5, 1), "    1"
   TestAssertIs "a width of -5, which puts the spaces behind", format("%*d|", -5, 1), "1    |"
end TestFormatWidthThatNoTextHas

-- The engine rounds to a number of places with a power of ten, which the C
-- library of a newer Windows SDK works out differently in its last digit:
-- round(2147483649, 2) would be 2147483648.999999 there.
on TestRoundLargeNumberOnWindows
   if the platform is not "win32" then
      TestSkip "a large number rounded to two places", "what is held here is the answer of the Windows engine"
      exit TestRoundLargeNumberOnWindows
   end if
   TestAssertIs "round of a large number to two places", round(2147483649, 2), "2147483649"
   TestAssertIs "statRound of a large number to two places", statRound(2147483649, 2), "2147483649"
end TestRoundLargeNumberOnWindows
