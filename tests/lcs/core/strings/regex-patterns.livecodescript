script "RegexPatterns"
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

-- What patterns match, and what their groups are, must not change: stacks
-- are written around it. The library that matches did change, from PCRE 8.45
-- to PCRE2 (thirdparty/libpcre2/ORIGIN says how the answers were kept), and
-- all that is here but for the last two handlers gave the same in 0.2.9.

-- The lines of _regex-patterns.txt are a pattern, a text, the groups that
-- matchChunk gives and the text after replaceText(text, pattern, "#"), with
-- a tab between them. A line that begins with "-- " is a heading, which is
-- one assertion here.
on TestRegexPatterns
   local tText, tLine, tHeading, tWrong, tCount, tSubject, tPattern, tExpected, tAnswer
   set the caseSensitive to true

   set the itemDelimiter to "/"
   put textDecode(url ("binfile:" & item 1 to -2 of the filename of me & "/_regex-patterns.txt"), "UTF-8") into tText
   -- (Windows checks the file out with CRLF line endings)
   replace numToChar(13) with empty in tText
   set the itemDelimiter to tab
   TestAssert "the file of patterns is there", the number of lines of tText > 700

   put 0 into tCount
   repeat for each line tLine in (tText & "-- " & return)
      if char 1 to 3 of tLine is "-- " then
         if tCount > 0 then
            TestAssert tHeading && "(" & tCount & ")", tWrong is empty
            TestDiagnostic tWrong
         end if
         put char 4 to -1 of tLine into tHeading
         put empty into tWrong
         put 0 into tCount
         next repeat
      end if
      if tLine is empty then next repeat
      add 1 to tCount
      put __FromPictures(item 1 of tLine) into tPattern
      put __FromPictures(item 2 of tLine) into tSubject
      -- (not item 3 to -1, which leaves out an empty last one)
      put char the number of chars of item 1 to 2 of tLine + 2 to -1 of tLine into tExpected
      put __Answer(tPattern, tSubject) into tAnswer
      -- (as UTF-8, so that an accented letter in two parts is not taken for
      -- the same letter in one)
      if textEncode("x" & tAnswer, "UTF-8") is not textEncode("x" & tExpected, "UTF-8") then
         put item 1 of tLine && "on" && quote & item 2 of tLine & quote & ": expected" && \
               tExpected & ", got" && tAnswer & return after tWrong
      end if
   end repeat
end TestRegexPatterns

-- In the file, a control character is its picture (U+2400 and up), and one
-- that cannot be seen its number in hexadecimal between U+2039 and U+203A.
private function __FromPictures pText
   local i, tEnd
   repeat with i = 0 to 31
      replace numToCodepoint(0x2400 + i) with numToCodepoint(i) in pText
   end repeat
   repeat while pText contains numToCodepoint(0x2039)
      put offset(numToCodepoint(0x2039), pText) into i
      put i + offset(numToCodepoint(0x203A), pText, i) into tEnd
      put numToCodepoint(baseConvert(char i + 1 to tEnd - 1 of pText, 16, 10)) into char i to tEnd of pText
   end repeat
   return pText
end __FromPictures

private function __ToPictures pText
   local i
   repeat with i = 0 to 31
      replace numToCodepoint(i) with numToCodepoint(0x2400 + i) in pText
   end repeat
   repeat for each item i in "85,A0,2003,2028,2029,300,301,35A,650,7F"
      replace numToCodepoint(baseConvert(i, 16, 10)) with \
            numToCodepoint(0x2039) & i & numToCodepoint(0x203A) in pText
   end repeat
   return pText
end __ToPictures

-- What the file has after a pattern and a text: "error", "no", or the groups
-- up to the last one that is set, a tab, and the replaced text.
private function __Answer pPattern, pSubject
   local tMatch, tVariables, tGroup, tGroups, tSet, i
   repeat with i = 1 to 98
      put ", tGroup[" & i & "]" after tVariables
   end repeat
   try
      do "put matchChunk(pSubject, pPattern" & tVariables & ") into tMatch"
   catch tError
      return "error"
   end try
   if not tMatch then return "no"
   repeat with i = 1 to 97 step 2
      if tGroup[i] is empty then
         put "- " after tGroups
      else
         put tGroup[i] & "-" & tGroup[i + 1] & space after tGroups
         put the number of chars of tGroups - 1 into tSet
      end if
   end repeat
   if tSet is empty then put 0 into tSet
   return char 1 to tSet of tGroups & tab & __ToPictures(replaceText(pSubject, pPattern, "#"))
end __Answer

private function __Times pText, pCount
   local tAll
   repeat pCount times
      put pText after tAll
   end repeat
   return tAll
end __Times

-- 49 groups can be had. A 50th variable gets all that was matched, and the
-- ones after it begin at the first group again.
on TestRegexGroups
   local tText, tPattern, tExpected, tGroup, tVariables, tMatch, tIs, i
   repeat with i = 1 to 60
      put numToChar(32 + i) after tText
      put "(\x{" & baseConvert(32 + i, 10, 16) & "})" after tPattern
      put ", tGroup[" & i & "]" after tVariables
   end repeat
   put char 1 to 49 of tText & tText & char 1 to 10 of tText into tExpected
   do "put matchText(tText, tPattern" & tVariables & ") into tMatch"
   TestAssert "a pattern with 60 groups matches", tMatch
   repeat with i = 1 to 60
      put tGroup[i] after tIs
   end repeat
   TestAssertIs "the variables get 49 groups, the match, and the groups again", tIs, tExpected

   -- groups that are not set, and variables without a group, are empty
   get matchText("b", "(a)?(b)", tGroup["1"], tGroup["2"], tGroup["3"])
   TestAssertIs "what is not set is empty", tGroup["1"] & "," & tGroup["2"] & "," & tGroup["3"], ",b,"
   get matchText("c", "(a)?(b)", tGroup["1"], tGroup["2"], tGroup["3"])
   TestAssertIs "no match leaves the variables as they are", \
         tGroup["1"] & "," & tGroup["2"] & "," & tGroup["3"], ",b,"
end TestRegexGroups

-- A pattern sees UTF-16: a character above U+FFFF is two to it
on TestRegexSurrogates
   local tFace, tText, tStart, tEnd, tFound
   put numToCodepoint(0x1F600) into tFace
   put "a" & tFace & "b" into tText
   TestAssert "a face is two dots", matchText(tText, "^a..b$") and not matchText(tText, "^a.b$")
   TestAssert "matchChunk counts it as one character", matchChunk(tText, "(b)", tStart, tEnd)
   TestAssertIs "where the b is", tStart & "," & tEnd, "3,3"
   TestAssert "a face in a pattern", matchText(tText, "(a" & tFace & ")b", tFound)
   TestAssertIs "what it finds", tFound, "a" & tFace
   TestAssertIs "replaceText with a face", replaceText(tText, tFace, "-"), "a-b"
   TestAssert "a class of two faces holds their halves", \
         matchText(tFace, "^[" & tFace & numToCodepoint(0x1F601) & "]{2}$")
end TestRegexSurrogates

on TestRegexFilter
   local tLines, tArray, tKept
   put "one" & return & "Two" & return & "three" & return & "TWENTY" & return & empty into tLines
   set the caseSensitive to false
   filter lines of tLines with regex "^tw|e$" into tKept
   TestAssertIs "without case", tKept, "one" & return & "Two" & return & "three" & return & "TWENTY"
   filter lines of tLines with regex "[[:upper:]]" into tKept
   TestAssertIs "a class without case", tKept, "one" & return & "Two" & return & "three" & return & "TWENTY"
   filter lines of tLines with regex "\p{Lu}" into tKept
   TestAssertIs "a property is the same without case", tKept, "Two" & return & "TWENTY"
   filter lines of tLines without regex "(?-i)^tw|e$" into tKept
   TestAssertIs "without, and case put back by the pattern", tKept, "Two" & return & "TWENTY" & return
   set the caseSensitive to true
   filter lines of tLines with regex "^Tw|e$" into tKept
   TestAssertIs "with case", tKept, "one" & return & "Two" & return & "three"
   put "x1" into tArray["a"]
   put "y1" into tArray["b2"]
   put "x2" into tArray["c"]
   filter elements of tArray with regex "^x\d$"
   TestAssertIs "elements of an array", tArray["a"] & "," & tArray["b2"] & "," & tArray["c"], "x1,,x2"
   filter keys of tArray with regex "^[ab]"
   TestAssertIs "keys of an array", tArray["a"] & "," & tArray["b2"] & "," & tArray["c"], "x1,,"
end TestRegexFilter

-- More patterns, turn by turn, than the engine keeps
on TestRegexManyPatterns
   local tPatterns, tWrong, tFound, i
   repeat with i = 1 to 60
      put "(" & i & "x+)$" into tPatterns[i]
   end repeat
   repeat 3 times
      repeat with i = 1 to 60
         if not matchText("0" & i & "xxx", tPatterns[i], tFound) or tFound is not (i & "xxx") then
            put i & space after tWrong
         end if
         if matchText("0" & i & "xxx", tPatterns[(i mod 60) + 1]) then put "-" & i & space after tWrong
      end repeat
   end repeat
   TestAssertIs "every one of 60 patterns, three times over", tWrong, empty
end TestRegexManyPatterns

-- Long texts, and patterns with many groups or deep ones
on TestRegexLong
   local tMany, tText, tFound
   put __Times("a", 100000) into tMany
   TestAssert "a long text", matchText(tMany & "b", "^(?:a|c)*(b)$", tFound)
   TestAssertIs "the group at its end", tFound, "b"
   TestAssert "a long text of lines", matchText(__Times("line" & return, 20000) & "end", "(?s)^(?:.*?\n)+(end)$")
   TestAssertIs "every one replaced", the number of chars of replaceText(tMany, "a{10}", "b"), 10000

   -- The b that this one looks ahead for and the b at its end can be the
   -- same one, but PCRE 1 looked for two of them when there were less than
   -- 1000 characters from the first one to the end of the text.
   TestAssert "(?=b)a*b on one b", not matchText("b", "(?=b)a*b")
   TestAssert "(?=b)a*b on 999 characters", not matchText("b" & __Times("a", 998), "(?=b)a*b")
   TestAssert "(?=b)a*b on 1000 characters", matchText("b" & __Times("a", 999), "(?=b)a*b")

   TestAssert "a pattern with 2500 groups", matchText(__Times("a", 2500), "^" & __Times("(a)", 2500) & "$", tFound)
   TestAssertIs "the first of them", tFound, "a"
   TestAssert "a look behind over 2500 groups", \
         matchText(__Times("a", 2500) & "b", "(?<=" & __Times("(a)", 2500) & ")(b)")
   TestAssert "brackets 250 deep", matchText("a", __Times("(?:", 250) & "a" & __Times(")", 250))
end TestRegexLong

-- After ten million steps the engine gives a pattern up: no match, though
-- this one has one, the "a" that its second alternative finds
on TestRegexSteps
   TestAssert "a pattern that would take too long", not matchText(__Times("a", 40), "(?:a+)+b|a")
   TestAssert "one that is done in time", matchText(__Times("a", 10), "(?:a+)+b|a")
end TestRegexSteps

on __Match pPattern
   get matchText("abc", pPattern)
end __Match

on __MatchChunk pPattern
   get matchChunk("abc", pPattern)
end __MatchChunk

on __Replace pPattern
   get replaceText("abc", pPattern, "x")
end __Replace

on __Filter pPattern
   local tText
   put "abc" into tText
   filter lines of tText with regex pPattern
end __Filter

-- A mistake in a pattern is the same error wherever it is. In 0.2.9 one that
-- was 50 characters or more into the pattern could give false instead, or
-- end the engine.
on TestRegexMistakes
   local tPosition, tPattern
   repeat for each item tPosition in "0,10,49,50,51,55,64,65,100,600,2000,10000,60000"
      put __Times("a", tPosition) & "(" into tPattern
      TestAssertThrow "matchText, a mistake after" && tPosition && "characters", \
            "__Match", the long id of me, "EE_MATCH_BADPATTERN", tPattern
      TestAssertThrow "matchChunk, a mistake after" && tPosition && "characters", \
            "__MatchChunk", the long id of me, "EE_MATCH_BADPATTERN", tPattern
      TestAssertThrow "replaceText, a mistake after" && tPosition && "characters", \
            "__Replace", the long id of me, "EE_REPLACETEXT_BADPATTERN", tPattern
      TestAssertThrow "filter, a mistake after" && tPosition && "characters", \
            "__Filter", the long id of me, "EE_MATCH_BADPATTERN", tPattern
   end repeat
   TestAssertThrow "brackets 251 deep", "__Match", the long id of me, "EE_MATCH_BADPATTERN", \
         __Times("(?:", 251) & "a" & __Times(")", 251)
end TestRegexMistakes

-- Errors in 0.2.9, and correct since
on TestRegexNoLongerMistakes
   local tFound
   TestAssert "ASCII letters only", matchText("aB", "(?a)(\w)B", tFound)
   TestAssert "a look behind that is not of one length", matchText("a" & return & "b", "(?<=a\R|x)(b)", tFound)
   TestAssertIs "what it finds", tFound, "b"
   TestAssert "(*NOTEMPTY)", matchText("ba", "(*NOTEMPTY)(a*)", tFound)
   TestAssertIs "what (*NOTEMPTY) finds", tFound, "a"
   TestAssert "a pattern of 40,000 characters", matchText(__Times("ab", 20000), "^" & __Times("ab", 20000) & "$")
end TestRegexNoLongerMistakes
