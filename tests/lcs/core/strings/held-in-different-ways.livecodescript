script "CoreStringsHeldInDifferentWays"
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

-- The engine holds a text with one byte for a character, or with two when a
-- character is (or was) in it that is not one of the platform's own 256. Which of
-- them it is can't be seen, so everything has to give the same for both. This
-- calls the functions, operators and commands for texts with the same text, held
-- in different ways, and compares what they give. (Three of them do give two
-- answers, and that stays: see TestTwoAnswers.)

-- How the text is made. "plain" is what all others are compared with.
constant kWays = "plain,had one,had one and was looked at,out of a longer one,replaced,decoded"

private function _Held pText, pWay
   local tPi, tText
   put numToCodepoint(0x3C0) into tPi
   switch pWay
      case "plain"
         return textDecode(textEncode(pText, "native"), "native")
      case "had one"
         put pText & tPi into tText
         delete the last char of tText
         return tText
      case "had one and was looked at"
         put tPi & pText into tText
         delete char 1 of tText
         get the number of chars of tText
         get the number of trueWords of tText
         return tText
      case "out of a longer one"
         return codeunit 2 to -2 of (tPi & pText & tPi)
      case "replaced"
         put tPi & pText into tText
         replace tPi with empty in tText
         return tText
      case "decoded"
         return textDecode(textEncode(pText, "UTF-16"), "UTF-16")
   end switch
end _Held

-- What gives something for a text (tText), something to look for in it (tFind)
-- and something else (tOther)
private function _Expressions
   return "offset(tFind, tText)" & return & \
         "offset(tFind, tText, 1)" & return & \
         "itemOffset(tFind, tText)" & return & \
         "itemOffset(tFind, tText, 1)" & return & \
         "lineOffset(tFind, tText)" & return & \
         "lineOffset(tFind, tText, 1)" & return & \
         "wordOffset(tFind, tText)" & return & \
         "wordOffset(tFind, tText, 1)" & return & \
         "tokenOffset(tFind, tText)" & return & \
         "trueWordOffset(tFind, tText)" & return & \
         "sentenceOffset(tFind, tText)" & return & \
         "paragraphOffset(tFind, tText)" & return & \
         "codepointOffset(tFind, tText)" & return & \
         "codepointOffset(tFind, tText, 1)" & return & \
         "codeunitOffset(tFind, tText)" & return & \
         "codeunitOffset(tFind, tText, 1)" & return & \
         "byteOffset(tFind, tText)" & return & \
         "tText is tFind" & return & \
         "tText is not tFind" & return & \
         "tText < tFind" & return & \
         "tText > tFind" & return & \
         "tText contains tFind" & return & \
         "tText begins with tFind" & return & \
         "tText ends with tFind" & return & \
         "tFind is in tText" & return & \
         "tFind is among the chars of tText" & return & \
         "tFind is among the items of tText" & return & \
         "tFind is among the lines of tText" & return & \
         "tFind is among the words of tText" & return & \
         "tFind is among the tokens of tText" & return & \
         "tFind is among the trueWords of tText" & return & \
         "tFind is among the codepoints of tText" & return & \
         "tFind is among the keys of tArray" & return & \
         "the number of chars of tText" & return & \
         "the number of items of tText" & return & \
         "the number of lines of tText" & return & \
         "the number of words of tText" & return & \
         "the number of tokens of tText" & return & \
         "the number of trueWords of tText" & return & \
         "the number of sentences of tText" & return & \
         "the number of paragraphs of tText" & return & \
         "the number of codepoints of tText" & return & \
         "the number of codeunits of tText" & return & \
         "the number of bytes of tText" & return & \
         "the length of tText" & return & \
         "char 2 of tText" & return & \
         "char 2 to -2 of tText" & return & \
         "item 2 of tText" & return & \
         "item -1 of tText" & return & \
         "line 2 of tText" & return & \
         "word 2 of tText" & return & \
         "word 1 to -1 of tText" & return & \
         "token 2 of tText" & return & \
         "trueWord 2 of tText" & return & \
         "sentence 1 of tText" & return & \
         "paragraph 2 of tText" & return & \
         "codepoint 2 of tText" & return & \
         "codeunit 2 to 3 of tText" & return & \
         "byte 2 of tText" & return & \
         "toUpper(tText)" & return & \
         "toLower(tText)" & return & \
         "normalizeText(tText, `NFC`)" & return & \
         "normalizeText(tText, `NFD`)" & return & \
         "normalizeText(tText, `NFKC`)" & return & \
         "normalizeText(tText, `NFKD`)" & return & \
         "textEncode(tText, `UTF-8`)" & return & \
         "textEncode(tText, `UTF-16`)" & return & \
         "textEncode(tText, `UTF-16BE`)" & return & \
         "textEncode(tText, `UTF-32`)" & return & \
         "textEncode(tText, `UTF-32BE`)" & return & \
         "textEncode(tText, `native`)" & return & \
         "textEncode(tText, `ISO-8859-1`)" & return & \
         "textEncode(tText, `CP1252`)" & return & \
         "textEncode(tText, `MacRoman`)" & return & \
         "textEncode(tText, `ASCII`)" & return & \
         "textDecode(tText, `UTF-8`)" & return & \
         "textDecode(tText, `UTF-32`)" & return & \
         "replaceText(tText, `[a-c]`, tFind)" & return & \
         "matchText(tText, `(b+)(.*)`, tOne, tTwo) & tOne & tTwo" & return & \
         "matchChunk(tText, `(b+)`, tOne, tTwo) & tOne & tTwo" & return & \
         "base64Encode(tText)" & return & \
         "base64Decode(tText)" & return & \
         "urlEncode(tText)" & return & \
         "urlDecode(tText)" & return & \
         "sha1Digest(tText)" & return & \
         "decompress(compress(tText))" & return & \
         "isoToMac(tText)" & return & \
         "macToISO(tText)" & return & \
         "uniEncode(tText)" & return & \
         "uniDecode(tText)" & return & \
         "nativeCharToNum(tText)" & return & \
         "codepointToNum(char 1 of tText)" & return & \
         "charToNum(tText)" & return & \
         "format(`%s|%5s|%-5s|%.2s`, tText, tFind, tFind, tText)" & return & \
         "format(`%5.1f`, tNumber)" & return & \
         "merge(`<[[tText]]>`)" & return & \
         "tText is a number" & return & \
         "tText is an integer" & return & \
         "tText is a point" & return & \
         "tText is a color" & return & \
         "tText is a date" & return & \
         "tText is an ascii string" & return & \
         "tText is strictly a string" & return & \
         "tText & tFind" & return & \
         "tText && tFind" & return & \
         "tText , tFind" & return & \
         "tNumber + 1" & return & \
         "tNumber * tNumber" & return & \
         "tNumber < 9" & return & \
         "tNumber = 2" & return & \
         "max(tNumber, 9)" & return & \
         "sum(tNumber, tNumber)" & return & \
         "baseConvert(tNumber, 10, 16)" & return & \
         "item tNumber of `a,b,c`" & return & \
         "char tNumber of `abc`" & return & \
         "numToChar(tNumber + 60)" & return & \
         "tArray[tText]" & return & \
         "tArray[tFind]" & return & \
         "isNumber(tText)" & return & \
         "value(tNumber && `+ 1`)" & return & \
         "sentence 1 of (tText & tText)" & return & \
         "length(tText & tText)"
end _Expressions

private function _Commands
   return "replace tFind with tOther in tText" & return & \
         "replace tFind with empty in tText" & return & \
         "replace tFind with tText in tText" & return & \
         "replace `a` with tFind in tText" & return & \
         "replace tFind with `-` preserving styles in tText" & return & \
         "put tOther into char 2 of tText" & return & \
         "put tOther before char 2 of tText" & return & \
         "put tOther after item 2 of tText" & return & \
         "put tOther into item 4 of tText" & return & \
         "put tOther into line 3 of tText" & return & \
         "put tOther into word 2 of tText" & return & \
         "put tText after tText" & return & \
         "put tText before tText" & return & \
         "put tText into char 2 of tText" & return & \
         "put tFind & tText after tText" & return & \
         "put tFind after codepoint 1 of tText" & return & \
         "delete char 2 of tText" & return & \
         "delete item 2 of tText" & return & \
         "delete line 1 of tText" & return & \
         "delete word 1 of tText" & return & \
         "delete codeunit 2 to 3 of tText" & return & \
         "sort chars of tText" & return & \
         "sort items of tText" & return & \
         "sort items of tText descending" & return & \
         "sort lines of tText international" & return & \
         "sort items of tText by char 1 of each" & return & \
         "sort words of tText numeric" & return & \
         "filter items of tText with `*b*`" & return & \
         "filter items of tText with `[ab]?`" & return & \
         "filter items of tText with `*[a-c]*`" & return & \
         "filter items of tText with `[!a]*`" & return & \
         "filter items of tText without `a*`" & return & \
         "filter lines of tText with tFind" & return & \
         "filter lines of tText with (`*` & tFind & `*`)" & return & \
         "filter items of tText with regex pattern `b+`" & return & \
         "add 1 to tNumber" & return & \
         "multiply tNumber by tNumber" & return & \
         "subtract tNumber from tNumber" & return & \
         "add 1 to item 2 of tText" & return & \
         "split tText by tFind" & return & \
         "split tText by comma and tFind" & return & \
         "split tText by tFind and tOther" & return & \
         "split tText as set" & return & \
         "split tText by comma as set" & return & \
         "set the itemDelimiter to tFind;put item 2 of tText into tText" & return & \
         "set the itemDelimiter to tFind;put the number of items of tText into tText" & return & \
         "set the itemDelimiter to tFind;put tOther into item 3 of tText" & return & \
         "set the lineDelimiter to tFind;sort lines of tText" & return & \
         "set the lineDelimiter to tFind;put lineOffset(tOther, tText) into tText" & return & \
         "set the wholeMatches to true;put itemOffset(tFind, tText) into tText" & return & \
         "set the wholeMatches to true;put itemOffset(tFind, tText, 1) into tText" & return & \
         "set the wholeMatches to true;put wordOffset(tFind, tText) into tText" & return & \
         "put empty into tNew;repeat for each char tOne in tText;put tOne & `;` after tNew;end repeat;put tNew into tText" & return & \
         "put empty into tNew;repeat for each item tOne in tText;put tOne & `;` after tNew;end repeat;put tNew into tText" & return & \
         "put empty into tNew;repeat for each word tOne in tText;put tOne & `;` after tNew;end repeat;put tNew into tText" & return & \
         "put empty into tNew;repeat for each token tOne in tText;put tOne & `;` after tNew;end repeat;put tNew into tText" & return & \
         "put empty into tNew;repeat for each trueWord tOne in tText;put tOne & `;` after tNew;end repeat;put tNew into tText" & return & \
         "put empty into tNew;repeat for each sentence tOne in tText;put tOne & `;` after tNew;end repeat;put tNew into tText" & return & \
         "put empty into tNew;repeat for each paragraph tOne in tText;put tOne & `;` after tNew;end repeat;put tNew into tText" & return & \
         "put empty into tNew;repeat for each codepoint tOne in tText;put tOne & `;` after tNew;end repeat;put tNew into tText"
end _Commands

-- A value as a text in which every character and every key can be seen
private function _Shown pValue
   local tKey, tShown, tPoint
   if pValue is an array then
      repeat for each key tKey in pValue
         put "{" & _Shown(tKey) & "=" & _Shown(pValue[tKey]) & "}" & return after tShown
      end repeat
      sort lines of tShown
      replace return with empty in tShown
      return "array" && tShown
   end if
   repeat for each codepoint tPoint in pValue
      if tPoint is in "abcdefghijklmnopqrstuvwxyz0123456789 ,.-+;:|" then
         put tPoint after tShown
      else
         put "<" & codepointToNum(tPoint) & ">" after tShown
      end if
   end repeat
   return "[" & tShown & "]"
end _Shown

-- What an expression or commands give for the text held in one way, and what goes
-- with it held in another
private function _Evaluated pKind, pWhat, pTexts, pWay, pOtherWay, pCase, pForm
   local tText, tFind, tOther, tNumber, tArray, tOne, tTwo, tNew, tResult
   put _Held(pTexts["text"], pWay) into tText
   put _Held(pTexts["find"], pOtherWay) into tFind
   put _Held(pTexts["other"], pOtherWay) into tOther
   put _Held(pTexts["number"], pWay) into tNumber
   put "it" into tArray[pTexts["text"]]
   put "that" into tArray[pTexts["find"] & empty]
   set the caseSensitive to pCase
   set the formSensitive to pForm
   replace "`" with quote in pWhat
   try
      if pKind is "expression" then
         do "put" && pWhat && "into tResult"
      else
         replace ";" with return in pWhat
         do pWhat
         put tNumber & "/" into tResult
         if tText is an array then put tText into tResult else put tText after tResult
      end if
   catch tError
      put "error" && item 1 of line 1 of tError into tResult
   end try
   return _Shown(tResult)
end _Evaluated

private function _Texts
   local tTexts, tCRLF
   put numToChar(13) & numToChar(10) into tCRLF
   put "ab" into tTexts[1]["text"]
   put "b" into tTexts[1]["find"]
   put "B,b,,ab b" & return & "ba" & return into tTexts[2]["text"]
   put "b" into tTexts[2]["find"]
   put "a, bb. 12" & tCRLF & "Ab,c" into tTexts[3]["text"]
   put "ab" into tTexts[3]["find"]
   -- e acute, E acute, the feminine ordinal and one half
   put numToCodepoint(0xE9) & "a,E" & numToCodepoint(0xC9) & " " & numToCodepoint(0xAA) & "," & numToCodepoint(0xBD) into tTexts[4]["text"]
   put numToCodepoint(0xC9) into tTexts[4]["find"]
   put "12" into tTexts[5]["text"]
   put "12.0" into tTexts[5]["find"]
   put "a:b,b:,:a,ab::b" into tTexts[6]["text"]
   put ":" into tTexts[6]["find"]
   put "a" & tCRLF & "b" & tCRLF into tTexts[7]["text"]
   put tCRLF into tTexts[7]["find"]
   put empty into tTexts[8]["text"]
   put "a" into tTexts[8]["find"]
   put "a" & tCRLF & "b" into tTexts[9]["text"]
   put "a" & tCRLF & "b" into tTexts[9]["find"]
   put "a: 1" & return & return & "b: 2" & return & "c:" into tTexts[10]["text"]
   put return into tTexts[10]["find"]
   put ": " into tTexts[10]["other"]
   put "3.5" into tTexts[10]["number"]
   -- sharp s, the micro sign and y with a diaeresis: Unicode has other capitals
   -- for them than the platform's own characters
   put numToCodepoint(0xDF) & "a," & numToCodepoint(0xB5) & "m " & numToCodepoint(0xFF) into tTexts[11]["text"]
   put numToCodepoint(0xB5) & "M" into tTexts[11]["find"]
   return tTexts
end _Texts

-- What gives two answers for some of the texts, by how they are held, and always
-- has. Scripts may count on either of the two, so both stay.
private function _HasTwoAnswers pWhat, pText, pCase
   if pWhat begins with "toUpper" then
      return matchText(pText, "[" & numToCodepoint(0xDF) & numToCodepoint(0xB5) & numToCodepoint(0xFF) & "]")
   else if pWhat contains "NFKC" then
      return matchText(pText, "[" & numToCodepoint(0xAA) & numToCodepoint(0xBD) & numToCodepoint(0xB5) & "]")
   else if pWhat begins with "filter" and pWhat contains "[" then
      return not pCase
   end if
   return false
end _HasTwoAnswers

private command _Compare pKind, pWhats
   local tTexts, tIndex, tWay, tWays, tPair, tPairs, tCase, tForm, tWhat, tPlain, tHeld, tUnlike, tBytes
   put _Texts() into tTexts
   put item 2 to -1 of kWays into tWays
   repeat for each item tWay in tWays
      put tWay & "," & tWay & return & tWay & ",plain" & return & "plain," & tWay & return after tPairs
   end repeat
   repeat for each line tWhat in pWhats
      put empty into tUnlike
      repeat with tIndex = 1 to the number of elements of tTexts
         if tTexts[tIndex]["other"] is empty then put "b" into tTexts[tIndex]["other"]
         if tTexts[tIndex]["number"] is empty then put "2" into tTexts[tIndex]["number"]
         repeat for each item tCase in "false,true"
            if _HasTwoAnswers(tWhat, tTexts[tIndex]["text"], tCase) then next repeat
            repeat for each item tForm in "false,true"
               put _Evaluated(pKind, tWhat, tTexts[tIndex], "plain", "plain", tCase, tForm) into tPlain
               repeat for each line tPair in tPairs
                  put _Evaluated(pKind, tWhat, tTexts[tIndex], item 1 of tPair, item 2 of tPair, tCase, tForm) into tHeld
                  if tHeld is not tPlain and tUnlike is empty then
                     put "text" && tIndex & "," && tPair & ", caseSensitive" && tCase & ", formSensitive" && tForm & ":" && tHeld && "and not" && tPlain into tUnlike
                  end if
               end repeat
            end repeat
         end repeat
      end repeat
      -- One of the texts is empty, and so are many variables, which all have the
      -- same empty text. When that is held as Unicode, bytes behind it are a text.
      put empty into tBytes
      put numToByte(200) after tBytes
      if tBytes is not strictly a binary string and tUnlike is empty then
         put "bytes behind an empty variable are a text" into tUnlike
      end if
      TestAssertIs tWhat, tUnlike, empty
   end repeat
end _Compare

on TestExpressions
   _Compare "expression", _Expressions()
end TestExpressions

on TestCommands
   _Compare "commands", _Commands()
end TestCommands

private function _Codepoints pText
   local tPoint, tPoints
   repeat for each codepoint tPoint in pText
      put codepointToNum(tPoint) & space after tPoints
   end repeat
   return word 1 to -1 of tPoints
end _Codepoints

-- What gives one answer for a plain text and another for the same text when a
-- special character was in it before. It has been so since LiveCode 7, and
-- scripts may count on either, so this holds both.
on TestTwoAnswers
   local tLetters, tWay, tText, tCapitals, tCapitalY, tForms, tFiltered
   put numToCodepoint(0xDF) & numToCodepoint(0xB5) & numToCodepoint(0xFF) & numToCodepoint(0xE9) into tLetters
   -- The capital of a y with a diaeresis is not among the characters that Linux,
   -- Android and the web have of their own. A plain text gets the byte that it has
   -- on Windows: that is right for a text that came from a Windows file and goes
   -- back into one.
   put 159 into tCapitalY
   if the platform is among the items of "MacOS,Win32,iPhone" then put 376 into tCapitalY
   put "223 181" && tCapitalY && "201" into tCapitals["plain"]
   put "83 83 924 376 201" into tCapitals["had one"]
   put "170 189" into tForms["plain"]
   put "97 49 8260 50" into tForms["had one"]
   put "apple" into tFiltered["plain"]
   put "apple,Apple" into tFiltered["had one"]
   
   repeat for each item tWay in "plain,had one"
      TestAssertIs "toUpper," && tWay, _Codepoints(toUpper(_Held(tLetters, tWay))), tCapitals[tWay]
      
      -- What NFKC makes of a half has a character that is in no plain text file.
      put _Codepoints(normalizeText(_Held(numToCodepoint(0xAA) & numToCodepoint(0xBD), tWay), "NFKC")) into tText
      TestAssertIs "NFKC," && tWay, tText, tForms[tWay]
      
      -- What is in brackets has its case minded in a plain text, also without the
      -- caseSensitive.
      put _Held("apple,Apple,3", tWay) into tText
      filter items of tText with "[a-z]*"
      TestAssertIs "filter with brackets," && tWay, tText, tFiltered[tWay]
   end repeat
end TestTwoAnswers

-- To look at a text can change how it is held, and what gives two answers gives the
-- other one from then on: filter no longer minds upper and lower case in brackets.
-- This is as old as the two answers, and scripts may count on it as well, so this
-- holds what changes a text in this way and what does not.
on TestTwoAnswersAfterALook
   local tLook, tText, tItems, tPart, tFiltered
   put "apple" into tFiltered["not changed"]
   put "apple,Apple" into tFiltered["changed"]
   repeat for each item tLook in "none,number of trueWords,trueWord,trueWords,sentence,NFC,NFD,sort,sort key,char,matchText"
      -- (A text of its own each time: what is written in a script is there once.)
      put "apple" & comma & "Apple,3" into tText
      put "not changed" into tPart
      switch tLook
         case "number of trueWords"
            get the number of trueWords of tText
            break
         case "trueWord"
            get trueWord 1 of tText
            put "changed" into tPart
            break
         case "trueWords"
            repeat for each trueWord tPart in tText
            end repeat
            put "changed" into tPart
            break
         case "sentence"
            get sentence 1 of tText
            put "changed" into tPart
            break
         case "NFC"
            get normalizeText(tText, "NFC")
            break
         case "NFD"
            get normalizeText(tText, "NFD")
            put "changed" into tPart
            break
         case "sort"
            sort items of tText international
            break
         case "sort key"
            put "b,a" into tItems
            sort items of tItems international by tText
            put "changed" into tPart
            break
         case "char"
            get char 2 to 7 of tText
            break
         case "matchText"
            get matchText(tText, "[a-c]")
            break
      end switch
      filter items of tText with "[a-z]*"
      TestAssertIs "filter after" && tLook, tText, tFiltered[tPart]
   end repeat
end TestTwoAnswersAfterALook
