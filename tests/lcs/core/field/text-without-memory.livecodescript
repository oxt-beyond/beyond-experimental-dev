script "CoreFieldTextWithoutMemory"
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

-- Where there is no memory for a field's text in one of its forms the script is
-- told (error 1), and has nothing. Where there is none to set it from one, or to
-- sort its lines, the script is told too, and the field is as it was. They gave
-- what fitted, or ended the engine. (docs/development/memory-and-failures.md)
on TestAFieldsTextWithoutMemory
   TestSkipIfNot "platform", "Linux"
   TestSkipIfNot "shell"
   if the environment is "server" then
      throw "SKIP test runs a stack with -ui, which the server engine does not"
   end if
   local tEngine, tStack, tLog, tText, tForm, tLine, tExpected
   set the itemDelimiter to ":"
   -- The address is <host>:<engine path>
   put item 2 to -1 of the address into tEngine
   set the itemDelimiter to slash
   put the effective filename of me into tStack
   put "_no-memory-fields.livecodescript" into item -1 of tStack
   put the tempName into tLog
   get shell(format("ulimit -v 700000; OXT_NO_MEMORY_LOG=\"%s\" \"%s\" -ui \"%s\" 2>&1", \
         tLog, tEngine, tStack))
   put url ("file:" & tLog) into tText
   if tText is empty then
      TestSkip "a field's text without memory", \
            "the engine does not start with 700 MB of address space"
      exit TestAFieldsTextWithoutMemory
   end if
   delete file tLog
   repeat for each item tForm in "text/plainText/formattedText/unicodeText/htmlText/rtfText/styledText/markdownText"
      filter lines of tText with (tForm & ":*") into tLine
      put tForm & ": 1 true 1 true true true" into tExpected
      -- (that one can't be set)
      if tForm is "plainText" then put "plainText: 1 true" into tExpected
      TestAssertIs "the" && tForm, tLine, tExpected
   end repeat
   -- A link or metadata that there is no memory for was left out without a word
   repeat for each item tForm in "linkText/metadata/metadata of a line/letters"
      filter lines of tText with ("long" && tForm & ":*") into tLine
      TestAssertIs "a text with long" && tForm, tLine, \
            "long" && tForm & ": 1 true true true true true"
   end repeat
   filter lines of tText with "sort:*" into tLine
   TestAssertIs "sort the lines", tLine, "sort: 1 true true true"
   TestAssertIs "the end", the last line of tText, "done"
end TestAFieldsTextWithoutMemory
