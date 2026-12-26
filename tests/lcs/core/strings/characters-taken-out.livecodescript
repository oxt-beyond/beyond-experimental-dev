script "CharactersTakenOut"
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

-- The engine keeps a text in a byte a character until one comes in that the
-- platform's own 256 characters do not have. When that one was taken out
-- again, the text stayed marked as having such a character, though 0.2.9 and
-- LiveCode read the mark as if it still did: "12" was no number, and with the
-- formSensitive not equal to "12". What a text is must not depend on what
-- was in it before, or on what looked at it before.

constant kWays = "deleted,emptied,replaced,not there to replace,on a line of its own,the last one"

-- pText, from which a thin space (which people have in numbers they paste) was
-- taken out in one of the ways above. Of these, only "not there to replace"
-- never had it.
private function __Without pWay, pText
   local tSpace, tText
   put numToCodepoint(0x2009) into tSpace
   put char 1 of pText & tSpace & char 2 to -1 of pText into tText
   switch pWay
      case "deleted"
         delete char 2 of tText
         break
      case "emptied"
         put empty into char 2 of tText
         break
      case "replaced"
         replace tSpace with empty in tText
         break
      case "not there to replace"
         put pText into tText
         replace "~" with tSpace in tText
         break
      case "on a line of its own"
         put pText & return & tSpace into tText
         delete line 2 of tText
         break
      case "the last one"
         put pText & tSpace into tText
         delete the last char of tText
         break
   end switch
   return tText
end __Without

on TestNumberTheSpaceWasTakenOutOf
   local tWay, tNumber, tCount, tSum
   repeat for each item tWay in kWays
      put __Without(tWay, "12") into tNumber
      TestAssert "is a number, space" && tWay, tNumber is a number and tNumber is an integer
      put __Without(tWay, "12") into tNumber
      TestAssert "can be added to, space" && tWay, tNumber + 1 is 13
      put __Without(tWay, "12") into tNumber
      put 1 into tSum
      add tNumber to tSum
      TestAssert "can be added, space" && tWay, tSum is 13
      put __Without(tWay, "12") into tNumber
      TestAssert "is compared as a number, space" && tWay, tNumber > 9 and tNumber = "12.0" and max(tNumber, 9) is 12
      put __Without(tWay, "12") into tNumber
      TestAssert "is the number of an item, space" && tWay, item tNumber of "a,b,c,d,e,f,g,h,i,j,k,l,m" is "l"
      put __Without(tWay, "12") into tNumber
      put 0 into tCount
      repeat tNumber times
         add 1 to tCount
         -- (it was none, or went on and on)
         if tCount > 12 then exit repeat
      end repeat
      TestAssert "is the number of times to repeat, space" && tWay, tCount is 12
      put __Without(tWay, "12") into tNumber
      TestAssertIs "is formatted, space" && tWay, format("%05.1f", tNumber), "012.0"
      put __Without(tWay, "12") into tNumber
      TestAssert "is an ascii string, space" && tWay, tNumber is an ascii string
      put __Without(tWay, "10,20") into tNumber
      TestAssert "is a point, space" && tWay, tNumber is a point and tNumber is within "0,0,99,99"
      put __Without(tWay, "-1.5e1") into tNumber
      TestAssert "a real number, space" && tWay, tNumber * 2 is -30
   end repeat
end TestNumberTheSpaceWasTakenOutOf

-- With the formSensitive, each of these was false
on TestTextTheSpaceWasTakenOutOf
   local tWay, tCase, tWhere, tText
   repeat for each item tWay in kWays
      repeat for each item tCase in "false,true"
         set the caseSensitive to tCase
         set the formSensitive to true
         put ", space" && tWay & ", caseSensitive" && tCase into tWhere
         -- (the text made again each time: some of these look at it so closely
         -- that the mark is put right)
         put __Without(tWay, "ab") into tText
         TestAssert "equal" & tWhere, tText is "ab"
         put __Without(tWay, "ab") into tText
         TestAssert "equal the other way round" & tWhere, "ab" is tText
         put __Without(tWay, "ab") into tText
         TestAssert "not unequal" & tWhere, not (tText is not "ab")
         put __Without(tWay, "ab") into tText
         TestAssert "contained" & tWhere, "xaby" contains tText
         put __Without(tWay, "ab") into tText
         TestAssert "at its place" & tWhere, offset(tText, "xaby") is 2
         put __Without(tWay, "ab") into tText
         TestAssert "among items" & tWhere, tText is among the items of "x,ab"
         put __Without(tWay, "ab") into tText
         TestAssert "the item it is" & tWhere, itemOffset(tText, "x,ab") is 2
         put __Without(tWay, "ab") into tText
         TestAssert "text found in it" & tWhere, \
               offset("b", tText) is 2 and tText begins with "a" and tText ends with "b"
         put __Without(tWay, "ab") into tText
         TestAssert "not equal to another" & tWhere, \
               tText is not "ac" and tText is not "abc" and not ("xacy" contains tText)
      end repeat
   end repeat
end TestTextTheSpaceWasTakenOutOf

-- An accented letter can be one character or two, the letter and its accent
-- (macOS gives file names so). They are the same letter unless the
-- formSensitive is true; but not in 0.2.9 when something had looked at the
-- text's characters before.
on TestAccentInTwoParts
   local tOne, tTwo, tLook, tWhere
   put "caf" & numToCodepoint(0xE9) into tOne
   repeat for each item tLook in "nothing,the number of chars,a char,an offset,the codepoints,a comparison"
      put "cafe" & numToCodepoint(0x301) into tTwo
      switch tLook
         case "the number of chars"
            TestAssert "é is one char in two parts", the number of chars of tTwo is 4
            break
         case "a char"
            get char 2 of tTwo
            break
         case "an offset"
            get offset("f", tTwo)
            break
         case "the codepoints"
            TestAssert "and two codepoints", the number of codepoints of tTwo is 5
            break
         case "a comparison"
            set the formSensitive to true
            TestAssert "with the formSensitive they are not the same", tTwo is not tOne and tOne is not tTwo
            set the formSensitive to false
            break
      end switch
      put ", looked at before:" && tLook into tWhere
      TestAssert "equal" & tWhere, tTwo is tOne
      TestAssert "equal the other way round" & tWhere, tOne is tTwo
      TestAssert "contained" & tWhere, ("un" && tOne && "noir") contains tTwo
      TestAssert "at its place" & tWhere, offset(tTwo, "un" && tOne) is 4
      TestAssert "among items" & tWhere, tTwo is among the items of ("a," & tOne)
      TestAssert "begun and ended with" & tWhere, (tOne & "s") begins with tTwo and ("un" && tOne) ends with tTwo
      TestAssert "not equal to another" & tWhere, tTwo is not "cafe" and tTwo is not "caf"
   end repeat
end TestAccentInTwoParts

-- Characters that are not among the platform's own but the same as one that
-- is: the Kelvin sign is a K. (With the caseSensitive too.)
on TestSignThatIsALetter
   local tKelvin, tLook, tWhere
   repeat for each item tLook in "nothing,the number of chars"
      put "1" & numToCodepoint(0x212A) into tKelvin
      if tLook is not "nothing" then get the number of chars of tKelvin
      put ", looked at before:" && tLook into tWhere
      set the caseSensitive to false
      TestAssert "the Kelvin sign is a k" & tWhere, tKelvin is "1k" and "21K" contains tKelvin
      set the caseSensitive to true
      TestAssert "the Kelvin sign is a K" & tWhere, tKelvin is "1K" and offset(tKelvin, "21K") is 2
      TestAssert "and no small one" & tWhere, tKelvin is not "1k" and not ("21k" contains tKelvin)
      set the formSensitive to true
      TestAssert "nor any with the formSensitive" & tWhere, tKelvin is not "1K" and not ("21K" contains tKelvin)
      set the formSensitive to false
   end repeat
end TestSignThatIsALetter

-- One character that is held as the engine holds what is not the platform's
-- own, in a text that is held in a byte a character. The text was read two
-- bytes at a time, and to twice its length: "s" was the 4th character of
-- "abcdefs", and a Chinese character the first of "back".
on TestPlaceOfOneCharacter
   local tWay, tOne, tCase, tForm, tWhere, tChinese
   put numToCodepoint(0x6162) into tChinese
   repeat for each item tCase in "false,true"
      repeat for each item tForm in "false,true"
         set the caseSensitive to tCase
         set the formSensitive to tForm
         put ", caseSensitive" && tCase & ", formSensitive" && tForm into tWhere
         repeat for each item tWay in kWays
            put __Without(tWay, "s") into tOne
            TestAssert "at its place, space" && tWay & tWhere, offset(tOne, "abcdefs") is 7
            put __Without(tWay, "s") into tOne
            TestAssert "not there, space" && tWay & tWhere, offset(tOne, "abcdef") is 0
            put __Without(tWay, "b") into tOne
            TestAssert "the first of two, space" && tWay & tWhere, \
                  offset(tOne, "abcb") is 2 and offset(tOne, "abcb", 2) is 2
         end repeat
         TestAssert "a Chinese character is not in plain text" & tWhere, \
               offset(tChinese, "back") is 0 and offset(tChinese, "ba") is 0 and offset(tChinese, "xxback") is 0
         TestAssert "it is where it is" & tWhere, offset(tChinese, "ba" & tChinese & "ck") is 3
      end repeat
   end repeat
end TestPlaceOfOneCharacter

-- Some characters are the same as another, or as two: the Hindi letter RRA is
-- DDA with a dot below. As one character they were contained in a text that
-- had them, but their offset was 0.
on TestPlaceOfCharacterThatIsWrittenInTwoWays
   local tText, tCase, tCode
   repeat for each item tCase in "false,true"
      set the caseSensitive to tCase
      put "a" & numToCodepoint(0x92C) & numToCodepoint(0x95C) & numToCodepoint(0x93E) into tText
      TestAssert "RRA is the third character, caseSensitive" && tCase, offset(numToCodepoint(0x95C), tText) is 3
      TestAssert "DDA with a dot is too, caseSensitive" && tCase, \
            offset(numToCodepoint(0x921) & numToCodepoint(0x93C), tText) is 3
      -- the Greek question mark, the Kelvin, Angstrom and Ohm signs
      repeat for each item tCode in "894,8490,8491,8486"
         put numToCodepoint(0x2192) & "a" & numToCodepoint(tCode) & "b" into tText
         TestAssert "character" && tCode && "is the third, caseSensitive" && tCase, \
               offset(numToCodepoint(tCode), tText) is 3 and tText contains numToCodepoint(tCode)
      end repeat
   end repeat
end TestPlaceOfCharacterThatIsWrittenInTwoWays

on TestWhatIsStillThereMakesADifference
   local tArrow, tText, tForm
   put numToCodepoint(0x2192) into tArrow
   repeat for each item tForm in "false,true"
      set the formSensitive to tForm
      put "1" & tArrow & "2" & tArrow into tText
      delete the last char of tText
      TestAssert "not equal to text without it, formSensitive" && tForm, \
            tText is not "12" and tText is not "1?2" and not ("12" contains tText) and not ("1?2" contains tText)
      TestAssert "equal to text with it, formSensitive" && tForm, tText is ("1" & tArrow & "2")
      TestAssert "not a number, formSensitive" && tForm, tText is not a number and tText is not an ascii string
      TestAssert "found where it is, formSensitive" && tForm, \
            offset(tArrow, tText) is 2 and offset(tArrow, "1?2") is 0 and not ("1?2" contains tArrow)
   end repeat
end TestWhatIsStillThereMakesADifference
