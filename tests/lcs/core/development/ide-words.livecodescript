script "CoreDevelopmentIDEWords"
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


-- Words that only the engine of the IDE has: those that read, sort and colour
-- scripts. Each test runs a part of _ide-words.livecodescript in that engine,
-- which is next to that of the apps where the tests run in the folder of a
-- build, and compares what it says.

local sFound

private command RunPart pPart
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
   put "_ide-words.livecodescript" into item -1 of tStack
   get shell(format("\"%s\" -ui \"%s\" %s 2>/dev/null", tEngine, tStack, pPart))
   put it into tOutput
   put empty into sFound
   set the itemDelimiter to tab
   repeat for each line tLine in tOutput
      put textDecode(urlDecode(item 2 of tLine), "UTF-8") into sFound[item 1 of tLine]
   end repeat
   TestAssertIs "the part" && pPart && "has no error", sFound["error"], empty
end RunPart

private command ExpectFound pName, pExpected
   TestAssertIs pName, sFound[pName], pExpected
end ExpectFound

-- the words that the scripts of a theme can name
on TestIDEWordsDescribe
   RunPart "Describe"
   ExpectFound "classes", "error" & return & "whitespace" & return & "continuation" & return & "separator" & return \
         & "singlecomment" & return & "multicomment" & return & "identifier" & return & "literal" & return \
         & "number" & return & "operator" & return & "keyword"
   ExpectFound "keywords", "put" & return & "repeat" & return & "titlewidth"
end TestIDEWordsDescribe

-- a script word by word
on TestIDEWordsTokenize
   RunPart "Tokenize"
   ExpectFound "plain", "put|1|+|2|into|x"
   ExpectFound "plain result", empty
   ExpectFound "text", "put|" & quote & "a b" & quote & "|after|field|" & quote & "F" & quote
   ExpectFound "text result", empty
   ExpectFound "lines", "on|mouseUp|beep|2|end|mouseUp"
   ExpectFound "lines result", empty
   ExpectFound "location", "0,1 on|0,1 mouseUp|1,1 beep|1,3 2"
   ExpectFound "location result", empty
   ExpectFound "escapes", "get|format|(|" & quote & "%s\" & quote & "%d" & quote & "|,|(|1|)|,|x|)|&|" & quote & "b\" & quote
   ExpectFound "escapes result", empty
   ExpectFound "a word that is no call", "put|format|into|x"
   ExpectFound "a word that is no call result", empty
   ExpectFound "nothing", empty
   ExpectFound "nothing result", empty
   ExpectFound "bad", "put " & quote & "open"
   ExpectFound "bad result", "bad script"
end TestIDEWordsTokenize

-- whether a text is a command or an expression for an object
on TestIDEWordsClassify
   RunPart "Classify"
   ExpectFound "a command", "command"
   ExpectFound "a command result", "true"
   ExpectFound "an expression", "expression"
   ExpectFound "an expression result", "true"
   ExpectFound "nothing we know", "neither"
   ExpectFound "nothing we know result", "true"
   ExpectFound "a word more", "neither"
   ExpectFound "a word more result", "true"
   ExpectFound "a bracket left open", "neither"
   ExpectFound "a bracket left open result", "false"
   ExpectFound "a message of the button", "command"
   ExpectFound "a message of the button result", "true"
   ExpectFound "a function of the button", "neither"
   ExpectFound "a function of the button result", "true"
   ExpectFound "a call of a function", "expression"
   ExpectFound "a call of a function result", "true"
   ExpectFound "a message of its stack", "command"
   ExpectFound "a message of its stack result", "true"
   ExpectFound "a message of its behaviour", "command"
   ExpectFound "a message of its behaviour result", "true"
   ExpectFound "before it is in front", "expression"
   ExpectFound "before it is in front result", "true"
   ExpectFound "in front", "command"
   ExpectFound "in front result", "true"
   ExpectFound "at the back", "command"
   ExpectFound "at the back result", "true"
   ExpectFound "before it is a library", "expression"
   ExpectFound "before it is a library result", "true"
   ExpectFound "of a library", "command"
   ExpectFound "of a library result", "true"
end TestIDEWordsClassify

-- the controls of a stack that have something in common
on TestIDEWordsFilters
   RunPart "Filters"
   ExpectFound "name is", "Alpha"
   ExpectFound "name is not", "a card,Beta,Alphabet,a card,Gamma"
   ExpectFound "name contains", "Alpha,Beta,Alphabet,Gamma"
   ExpectFound "name ends with", "Alphabet"
   ExpectFound "name begins with", "Alpha,Alphabet"
   ExpectFound "name less than", "a card,Alpha,Alphabet,a card"
   ExpectFound "name from", "Beta,Gamma"
   ExpectFound "script lines more than", "Alpha"
   ExpectFound "script lines at most", "a card,Beta,Alphabet,a card,Gamma"
   ExpectFound "hidden", "Beta"
   ExpectFound "visible", "a card,Alpha,Alphabet,a card,Gamma"
   ExpectFound "type", "Beta"
   ExpectFound "none", empty
end TestIDEWordsFilters

-- every kind of word has its colour: a brace and the kind open each part
on TestIDEWordsColours
   RunPart "Colours"
   ExpectFound "colours 1 1", "{key:put{spc: {num:1.5{spc: {op:+{spc: {id:foo{spc: {key:into{spc: {id:bar{spc: {one:-- a comment"
   ExpectFound "colours 1 2", "{key:get{spc: {str:" & quote & "text" & quote \
         & "{spc: {op:&{spc: {id:x{op:[{num:3{op:],{spc: {op:({id:y{op:)"
   ExpectFound "colours 1 3", "{key:put{spc: {key:a{sep:;{spc: {key:beep{spc: {one:# and more"
   ExpectFound "colours 1 4", "{key:put{spc: {num:3{spc: {op:-"
   ExpectFound "colours 1 5", "{key:put{spc: {num:1{spc: {con:\"
   ExpectFound "colours 1 6", "{spc:   {op:+{spc: {num:2"
   ExpectFound "colours 1 7", "{key:put{spc: {num:1{spc: {con:\{spc:   {one:-- a comment after it"
   ExpectFound "colours 1 8", "{key:put{spc: {num:1{spc: {con:\{spc: {err:x"
   ExpectFound "colours 1 9", "{multi:/* one"
   ExpectFound "colours 1 10", "{multi:put"
   ExpectFound "colours 1 11", "{multi:two */{key:put{spc: {num:1"
   ExpectFound "colours 1 12", "{one:-- put 1"
   ExpectFound "colours 1 13", "{one:// put 1"
   ExpectFound "colours 1 14", "{multi:/* put */"
   ExpectFound "colours 1 15", "{key:put{spc: {err:" & quote & "never closed"
   ExpectFound "colours 1 16", "{key:get{spc: {id:$#{spc: {op:&{spc: {id:$1{spc: {err:{{spc: {err:}"
   ExpectFound "colours 2 1", "{key:put{spc: {num:1.5{spc: {op:+{spc: {id:foo" & numToCodepoint(0x0416) \
         & "{spc: {key:into{spc: {id:bar{spc: {one:-- a comment --" & numToCodepoint(0x0416)
   ExpectFound "colours 2 2", "{key:get{spc: {str:" & quote & "text" & quote \
         & "{spc: {op:&{spc: {id:x{op:[{num:3{op:],{spc: {op:({id:y{op:){spc: {one:--" & numToCodepoint(0x0416)
   ExpectFound "colours 2 3", "{key:put{spc: {key:a{sep:;{spc: {key:beep{spc: {one:# and more --" & numToCodepoint(0x0416)
   ExpectFound "colours 2 5", "{key:put{spc: {num:1{spc: {con:\{spc: {one:--" & numToCodepoint(0x0416)
   ExpectFound "colours 2 6", "{spc:   {op:+{spc: {num:2{spc: {one:--" & numToCodepoint(0x0416)
   ExpectFound "colours 2 7", "{key:put{spc: {num:1{spc: {con:\{spc:   {one:-- a comment after it --" & numToCodepoint(0x0416)
   ExpectFound "colours 2 8", "{key:put{spc: {num:1{spc: {con:\{spc: {err:x --" & numToCodepoint(0x0416)
   ExpectFound "colours 2 9", "{multi:/* one --" & numToCodepoint(0x0416)
   ExpectFound "colours 2 10", "{multi:put --" & numToCodepoint(0x0416)
   ExpectFound "colours 2 11", "{multi:two */{key:put{spc: {num:1{spc: {one:--" & numToCodepoint(0x0416)
   ExpectFound "colours 2 12", "{one:-- put 1 --" & numToCodepoint(0x0416)
   ExpectFound "colours 2 13", "{one:// put 1 --" & numToCodepoint(0x0416)
   ExpectFound "colours 2 15", "{key:put{spc: {err:" & quote & "never closed --" & numToCodepoint(0x0416)
   ExpectFound "colours 2 16", "{key:get{spc: {id:$#{spc: {op:&{spc: {id:$1{spc: {err:{{spc: {err:}{spc: {one:--" & numToCodepoint(0x0416)
   ExpectFound "styles of a keyword", "bold,strikeout"
end TestIDEWordsColours

-- colours of single words, of some lines, and after a change
on TestIDEWordsColoursOfWords
   RunPart "ColoursOfWords"
   ExpectFound "by letters", "{num:put{spc: {id:it" & return & "get it" & return & "put it"
   ExpectFound "by lines", "{num:put{spc: {id:it" & return & "{:get{spc: {id:it" & return & "put it"
   ExpectFound "its style", "true"
   ExpectFound "with other colours", "{num:put{spc: {id:it" & return & "{id:put{spc: {id:it"
   ExpectFound "replaced", "beep 2" & return & "-- put" & return & "get it" & return & "put it"
   ExpectFound "its colours", "{key:beep{spc: {num:2" & return & "{one:-- put" & return & "{:get{spc: {id:it"
   ExpectFound "stripped", "beep 2" & return & "-- put" & return & "get it" & return & "put it"
end TestIDEWordsColoursOfWords

-- what is no script of a field
on TestIDEWordsColoursOfWhatIsNone
   RunPart "ColoursOfWhatIsNone"
   ExpectFound "a button", "an error"
   ExpectFound "a line below none", "an error"
   ExpectFound "flush a button", "an error"
end TestIDEWordsColoursOfWhatIsNone
