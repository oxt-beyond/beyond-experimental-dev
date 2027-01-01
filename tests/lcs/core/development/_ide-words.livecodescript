script "IDEWords"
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


-- Run by ide-words.livecodescript in the engine of the IDE, which has words
-- that the engines of apps do not: the first argument says which of the parts
-- here, the second is a folder for its files. What a part finds goes to the
-- output, a line for each: a name, a tab, and the value as a URL has it.

on startUp
   local tError
   try
      dispatch $1 to me with $2
      if it is not "handled" then
         Say "error", "there is no part" && $1
      end if
   catch tError
      Say "error", tError
   end try
   quit
end startUp

private command Say pName, pValue
   write pName & tab & urlEncode(textEncode(pValue, "UTF-8")) & return to stdout
end Say

----------------------------------------------------------------
-- The words of scripts

command Describe
   local tClasses, tKeywords
   _internal script describe classes
   put the result into tClasses
   Say "classes", tClasses
   _internal script describe keywords
   put the result into tKeywords
   filter lines of tKeywords with regex pattern "^(put|mouseup|repeat|titlewidth)$"
   sort lines of tKeywords
   Say "keywords", tKeywords
end Describe

private command SayTokens pName, pScript, pWithLocation
   local tResult
   if pWithLocation is true then
      _internal script tokenize pScript with location
   else
      _internal script tokenize pScript
   end if
   put the result into tResult
   replace tab with "|" in pScript
   Say pName, pScript
   Say pName && "result", tResult
end SayTokens

command Tokenize
   SayTokens "plain", "put 1+2 into x -- a comment"
   SayTokens "text", "put" && quote & "a b" & quote && "after field" && quote & "F" & quote
   SayTokens "lines", "on mouseUp" & return & return & "  beep 2" & return & "end mouseUp"
   SayTokens "location", "on mouseUp" & return & "  beep 2", true
   SayTokens "escapes", "get format(" & quote & "%s\" & quote & "%d" & quote & ", (1), x)" && "&" && quote & "b\" & quote
   SayTokens "a word that is no call", "put format into x"
   SayTokens "nothing", empty
   SayTokens "bad", "put" && quote & "open"
end Tokenize

private command SayKind pName, pScript, pObject
   local tResult, tKind
   put "-" into it
   _internal script classify pScript in pObject
   put the result into tResult
   put it into tKind
   Say pName, tKind
   Say pName && "result", tResult is empty
end SayKind

command Classify
   local tStack, tButton, tFolder, tObject
   create invisible stack "Kinds"
   set the defaultStack to "Kinds"
   create button "B"
   put the long id of button "B" into tButton
   SayKind "a command", "put 1 into x", tButton
   SayKind "an expression", "1 + 2 * the width of me", tButton
   SayKind "nothing we know", "zzz 1, 2", tButton
   SayKind "a word more", "1 + 2 3", tButton
   SayKind "a bracket left open", "1 + (2", tButton

   -- a message of the script of each object of the path is a command, and a
   -- function is none
   set the script of button "B" to "on onButton" & return & "end onButton" & return & "function aFunction" & return & "end aFunction"
   SayKind "a message of the button", "onButton 1, 2", tButton
   SayKind "a function of the button", "aFunction 1, 2", tButton
   SayKind "a call of a function", "aFunction(1, 2)", tButton
   set the script of stack "Kinds" to "on onStack" & return & "end onStack"
   SayKind "a message of its stack", "onStack", tButton
   create button "Behaviour"
   set the script of button "Behaviour" to "on onBehaviour" & return & "end onBehaviour"
   set the behavior of button "B" to the long id of button "Behaviour"
   SayKind "a message of its behaviour", "onBehaviour", tButton
   create button "Front"
   set the script of button "Front" to "on onFront" & return & "end onFront"
   SayKind "before it is in front", "onFront", tButton
   insert script of button "Front" into front
   SayKind "in front", "onFront", tButton
   create button "Back"
   set the script of button "Back" to "on onBack" & return & "end onBack"
   insert script of button "Back" into back
   SayKind "at the back", "onBack", tButton
   create invisible stack "Library"
   set the script of stack "Library" to "on onLibrary" & return & "end onLibrary"
   SayKind "before it is a library", "onLibrary", tButton
   start using stack "Library"
   SayKind "of a library", "onLibrary", tButton
end Classify

command Filters
   local tGroup
   create invisible stack "Filters"
   set the defaultStack to "Filters"
   create button "Alpha"
   set the script of it to "on a" & return & "end a" & return
   create field "Beta"
   hide it
   create graphic "Alphabet"
   create card
   create button "Gamma"
   _internal filter controls of stack "Filters" where name = "Alpha"
   Say "name is", NamesOf(it)
   _internal filter controls of stack "Filters" where name <> "Alpha"
   Say "name is not", NamesOf(it)
   _internal filter controls of stack "Filters" where name contains "a"
   Say "name contains", NamesOf(it)
   _internal filter controls of stack "Filters" where name ends with "BET"
   Say "name ends with", NamesOf(it)
   _internal filter controls of stack "Filters" where name begins with "ALPHA"
   Say "name begins with", NamesOf(it)
   _internal filter controls of stack "Filters" where name < "b"
   Say "name less than", NamesOf(it)
   _internal filter controls of stack "Filters" where name >= "beta"
   Say "name from", NamesOf(it)
   _internal filter controls of stack "Filters" where scriptlines > 1
   Say "script lines more than", NamesOf(it)
   _internal filter controls of stack "Filters" where scriptlines <= 1
   Say "script lines at most", NamesOf(it)
   _internal filter controls of stack "Filters" where visible = false
   Say "hidden", NamesOf(it)
   _internal filter controls of stack "Filters" where visible = true
   Say "visible", NamesOf(it)
   _internal filter controls of stack "Filters" where type = "field"
   Say "type", NamesOf(it)
   _internal filter controls of stack "Filters" where type = "scrollbar"
   Say "none", NamesOf(it)
end Filters

-- The short names of what a filter found: an id, and that of its card
private function NamesOf pFound
   local tLine, tNames
   repeat for each line tLine in pFound
      if item 1 of tLine is item 2 of tLine then
         put "a card," after tNames
      else
         put the short name of control id (item 1 of tLine) of card id (item 2 of tLine) of stack "Filters" & comma after tNames
      end if
   end repeat
   return char 1 to -2 of tNames
end NamesOf

----------------------------------------------------------------
-- The colours of scripts

-- A colour for each kind of word, which says its number
private command SetColours pKeywordStyles
   local tClasses, tClass, tColours, tNumber, tEmpty
   _internal script describe classes
   put the result into tClasses
   put 0 into tNumber
   repeat for each line tClass in tClasses
      add 1 to tNumber
      put tNumber & ",0,0" into tColours[tClass && "color"]
   end repeat
   put "bold,strikeout" into tColours["keyword attributes"]
   _internal script configure classes tColours
   _internal script configure keywords pKeywordStyles
end SetColours

-- Each part of a line with the first letters of its kind
private function KindsOf pLine
   local tChar, tNumber, tLast, tKinds, tNames, tColour, tCount
   put "err,spc,con,sep,one,multi,id,str,num,op,key" into tNames
   put the number of chars of line pLine of field "Script" into tCount
   repeat with tChar = 1 to tCount
      put the textColor of char tChar of line pLine of field "Script" into tColour
      if tColour is not tLast then
         if tColour is empty then
            put "{none:" after tKinds
         else
            put "{" & item (item 1 of tColour) of tNames & ":" after tKinds
         end if
         put tColour into tLast
      end if
      put char tChar of line pLine of field "Script" after tKinds
   end repeat
   return tKinds
end KindsOf

command Colours
   local tScript, tNames, tLine, tKeywords, tStyle
   create invisible stack "Colours"
   set the defaultStack to "Colours"
   create field "Script"
   set the width of field "Script" to 800
   SetColours tKeywords
   go invisible stack "Colours"

   put "put 1.5 + foo into bar -- a comment" & return \
         & "get" && quote & "text" & quote && "& x[3], (y)" & return \
         & "put a; beep # and more" & return & "put 3 -" & return \
         & "put 1 \" & return \
         & "   + 2" & return \
         & "put 1 \   -- a comment after it" & return \
         & "put 1 \ x" & return \
         & "/* one" & return & "put" & return & "two */put 1" & return \
         & "-- put 1" & return & "// put 1" & return & "/* put */" & return \
         & "put" && quote & "never closed" & return \
         & "get $# & $1 { }" into tScript
   repeat with tStyle = 1 to 2
      -- the second time with letters that only Unicode has, which are read by
      -- another part of the engine
      if tStyle is 2 then
         replace "foo" with "foo" & numToCodepoint(0x0416) in tScript
         repeat with tLine = 1 to the number of lines of tScript
            put " --" & numToCodepoint(0x0416) after line tLine of tScript
         end repeat
      end if
      set the text of field "Script" to tScript
      _internal script colorize line 1 to (the number of lines of tScript) of field "Script"
      repeat with tLine = 1 to the number of lines of tScript
         Say "colours" && tStyle && tLine, KindsOf(tLine)
      end repeat
   end repeat
   Say "styles of a keyword", the textStyle of word 1 of line 1 of field "Script"
end Colours

command ColoursOfWords
   local tKeywords
   create invisible stack "Colours"
   set the defaultStack to "Colours"
   create field "Script"
   put "9,0,0" into tKeywords["put color"]
   put "italic,underline" into tKeywords["get attributes"]
   SetColours tKeywords
   go invisible stack "Colours"
   set the text of field "Script" to "put it" & return & "get it" & return & "put it"
   -- by letters: the first line, and no more
   _internal script colorize char 1 to 6 of field "Script"
   Say "by letters", KindsOf(1) & return & KindsOf(2) & return & KindsOf(3)
   _internal script colorize line 1 to 2 of field "Script"
   Say "by lines", KindsOf(1) & return & KindsOf(2) & return & KindsOf(3)
   Say "its style", the textStyle of word 1 of line 2 of field "Script" contains "italic"
   -- other colours for a later line; the ones before stay
   put "7,0,0" into tKeywords["put color"]
   SetColours tKeywords
   _internal script colorize line 3 to 3 of field "Script"
   Say "with other colours", KindsOf(1) & return & KindsOf(3)
   _internal script flush field "Script"

   -- one part of a script replaced, which is coloured again
   _internal script replace char 1 to 6 of field "Script" with "beep 2" & return & "-- put"
   Say "replaced", the text of field "Script"
   Say "its colours", KindsOf(1) & return & KindsOf(2) & return & KindsOf(3)
   _internal script strip line 1 to 2 of field "Script"
   Say "stripped", the text of field "Script"
end ColoursOfWords

command ColoursOfWhatIsNone
   local tError
   create invisible stack "Colours"
   set the defaultStack to "Colours"
   create button "B"
   create field "Script"
   try
      _internal script colorize line 1 to 2 of button "B"
      Say "a button", "no error"
   catch tError
      Say "a button", "an error"
   end try
   try
      _internal script colorize line -1 to 2 of field "Script"
      Say "a line below none", "no error"
   catch tError
      Say "a line below none", "an error"
   end try
   try
      _internal script flush button "B"
      Say "flush a button", "no error"
   catch tError
      Say "flush a button", "an error"
   end try
end ColoursOfWhatIsNone
