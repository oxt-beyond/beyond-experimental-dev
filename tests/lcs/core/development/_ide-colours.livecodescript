script "IDEColours"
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

-- Run by ide-colours.livecodescript in the engine of the IDE, which has the words that colour a
-- script. What it finds goes to the output, a line for each: a name, a tab, and the value as a
-- URL has it.

on startUp
   local tError
   try
      Colour
   catch tError
      Say "error", tError
   end try
   quit
end startUp

private command Say pName, pValue
   write pName & tab & urlEncode(textEncode(pValue, "UTF-8")) & return to stdout
end Say

-- A colour for each kind of word, which says its number, and styles for some
private command SetColours
   local tClasses, tClass, tStyles, tNumber, tKeywords
   _internal script describe classes
   put the result into tClasses
   put 0 into tNumber
   repeat for each line tClass in tClasses
      add 1 to tNumber
      put tNumber & ",0,0" into tStyles[tClass && "color"]
   end repeat
   put "italic" into tStyles["number attributes"]
   put "bold" into tStyles["literal attributes"]
   put "underline" into tKeywords["get attributes"]
   put "bold,italic" into tKeywords["put attributes"]
   -- (a word with a style of its own has a colour of its own too)
   put "11,0,0" into tKeywords["get color"]
   put "11,0,0" into tKeywords["put color"]
   _internal script configure classes tStyles
   _internal script configure keywords tKeywords
end SetColours

-- Each part of a line with the first letters of its kind before it
private function KindsOf pLine
   local tChar, tNumber, tLast, tKinds, tNames
   put "err,spc,con,sep,one,multi,id,str,num,op,key" into tNames
   repeat with tChar = 1 to the number of chars of line pLine of field "Script"
      put item 1 of the textColor of char tChar of line pLine of field "Script" into tNumber
      if tNumber is not tLast then
         put "{" & item tNumber of tNames & ":" after tKinds
         put tNumber into tLast
      end if
      put char tChar of line pLine of field "Script" after tKinds
   end repeat
   return tKinds
end KindsOf

private command Colour
   local tScript, tTime, tLine, tLetter
   create invisible stack "Colours"
   set the defaultStack to "Colours"
   create field "Script"
   set the width of field "Script" to 800
   SetColours
   go invisible stack "Colours"
   put "put foo-b" & return & \
         "put foo -- b" & return & \
         "put 3-" & return & \
         "put -x-1-(y)" & return & \
         "put /* one */x" & return & \
         "put /* one */ 2" & return & \
         "/* one */put 1" & return & \
         "get 1 \ /* one */ 2" & return & \
         "put 2" & return & \
         "/* one" & return & \
         "/* two */put 3" & return & \
         "put 4" into tScript
   repeat for each item tTime in "native,unicode"
      -- the second time each line has a letter that only Unicode has: another part of the engine
      -- reads such a line
      if tTime is "unicode" then
         put numToCodepoint(0x0416) into tLetter
         repeat with tLine = 1 to the number of lines of tScript
            put " --" & tLetter after line tLine of tScript
         end repeat
         replace "/* two" with "/* " & tLetter in tScript
      end if
      set the text of field "Script" to tScript
      _internal script colorize line 1 to (the number of lines of tScript) of field "Script"
      repeat with tLine = 1 to the number of lines of tScript
         Say tTime && tLine, KindsOf(tLine)
      end repeat
   end repeat
   Say "a number", the textStyle of word 2 of line 9 of field "Script"
   Say "get", the textStyle of word 1 of line 8 of field "Script"
   Say "put", the textStyle of word 1 of line 1 of field "Script"
   Say "a name", the textStyle of char 5 of line 1 of field "Script"
end Colour
