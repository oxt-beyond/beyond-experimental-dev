script "CoreDevelopmentIDEColours"
/*
Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

-- The colours of a script in the script editor: a letter behind a minus or a comment is no part of
-- it. The words that colour a script are in the engine of the IDE, so _ide-colours.livecodescript
-- is run in that one, which is next to the engine of apps in the folder of a build.

local sFound

on TestSetup
   local tEngine, tStack, tOutput, tLine
   TestSkipIfNot "platform", "Linux"
   TestSkipIfNot "environment", "command line"
   TestSkipIfNot "shell"
   put the address into tEngine
   set the itemDelimiter to ":"
   delete item 1 of tEngine
   set the itemDelimiter to slash
   put "LiveCode-Community" into item -1 of tEngine
   if there is no file tEngine then
      throw "SKIP there is no engine of the IDE here"
   end if
   put the effective filename of me into tStack
   put "_ide-colours.livecodescript" into item -1 of tStack
   get shell(format("\"%s\" -ui \"%s\" 2>/dev/null", tEngine, tStack))
   put it into tOutput
   put empty into sFound
   set the itemDelimiter to tab
   repeat for each line tLine in tOutput
      put textDecode(urlDecode(item 2 of tLine), "UTF-8") into sFound[item 1 of tLine]
   end repeat
end TestSetup

private command ExpectFound pName, pExpected
   TestAssertIs pName, sFound[pName], pExpected
end ExpectFound

-- pEnd is what each line has at its end besides
private command CheckColours pTime, pEnd, pTwo
   -- (where it is a part of what is before it)
   local tPartOfIt
   put pEnd into tPartOfIt
   replace "{spc:" with empty in tPartOfIt
   replace "{one:" with empty in tPartOfIt
   ExpectFound pTime && 1, "{key:put{spc: {id:foo{op:-{id:b" & pEnd
   ExpectFound pTime && 2, "{key:put{spc: {id:foo{spc: {one:-- b" & tPartOfIt
   ExpectFound pTime && 3, "{key:put{spc: {num:3{op:-" & pEnd
   ExpectFound pTime && 4, "{key:put{spc: {op:-{id:x{op:-{num:1{op:-({id:y{op:)" & pEnd
   ExpectFound pTime && 5, "{key:put{spc: {multi:/* one */{id:x" & pEnd
   ExpectFound pTime && 6, "{key:put{spc: {multi:/* one */{spc: {num:2" & pEnd
   ExpectFound pTime && 7, "{multi:/* one */{key:put{spc: {num:1" & pEnd
   -- (behind a comment that follows a backslash the engine reads on, but the colour says that it is
   -- no good idea)
   ExpectFound pTime && 8, "{key:get{spc: {num:1{spc: {con:\{spc: {multi:/* one */{err: 2" & tPartOfIt
   ExpectFound pTime && 9, "{key:put{spc: {num:2" & pEnd
   -- a comment in a comment does not count: the first end is the end of both
   ExpectFound pTime && 11, "{multi:/* " & pTwo && "*/{key:put{spc: {num:3" & pEnd
   ExpectFound pTime && 12, "{key:put{spc: {num:4" & pEnd
end CheckColours

on TestIDEColoursAfterAMinusOrAComment
   ExpectFound "error", empty
   CheckColours "native", empty, "two"
   CheckColours "unicode", "{spc: {one:--" & numToCodepoint(0x0416), numToCodepoint(0x0416)
end TestIDEColoursAfterAMinusOrAComment

-- A style has the normal weight where it says none
on TestIDEColoursWithStyles
   ExpectFound "a number", "italic"
   ExpectFound "get", "underline"
   ExpectFound "put", "bold,italic"
   ExpectFound "a name", empty
end TestIDEColoursWithStyles
