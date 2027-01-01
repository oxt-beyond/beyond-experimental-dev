script "CoreServerTextOfPages"
/*
Copyright (C) 2027 OXT-Beyond contributors.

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

/*
What a server page has outside of its scripts: it goes to the browser as it is. The pages are run
by the server engine beside this one. pages.livecodescript has what the scripts in them can do.
*/

local sFolder, sServer

on TestSetup
   local tItems
   TestSkipIfNot "platform", "Linux"
   TestSkipIfNot "shell"
   put the address into tItems
   set the itemDelimiter to ":"
   -- The address is <host>:<engine path>
   put item 2 to -1 of tItems into sServer
   set the itemDelimiter to slash
   put "server-community" into item -1 of sServer
   if there is not a file sServer then
      throw "SKIP there is no server engine beside this one"
   end if
   put TestMakeFolder() into sFolder
end TestSetup

on TestTeardown
   if sFolder is not empty then
      TestRemoveFolder sFolder
   end if
   put empty into sFolder
end TestTeardown

private function Quoted pText
   replace "'" with "'\''" in pText
   return "'" & pText & "'"
end Quoted

-- What the browser gets of this page. A page is written here with a | at the end of each line and a ~ for each quote
private function PageOf pText, pLineEnd
   local tAt, tAnswer
   if pLineEnd is empty then
      put return into pLineEnd
   end if
   replace "|" with pLineEnd in pText
   replace "~" with quote in pText
   put textEncode(pText, "UTF-8") into url ("binfile:" & sFolder & "/page.lc")
   get shell("REQUEST_METHOD=GET GATEWAY_INTERFACE=CGI/1.1 PATH_TRANSLATED=" & Quoted(sFolder & "/page.lc") && \
         Quoted(sServer) && ">" && Quoted(sFolder & "/answer") && "2>" && Quoted(sFolder & "/errors"))
   put url ("binfile:" & sFolder & "/answer") into tAnswer
   put byteOffset(numToByte(10) & numToByte(10), tAnswer) into tAt
   put textDecode(byte tAt + 2 to -1 of tAnswer, "UTF-8") into tAnswer
   replace numToChar(13) with "\r" in tAnswer
   replace return with "|" in tAnswer
   return tAnswer
end PageOf

on TestTextAroundScripts
   TestAssertIs "text alone", PageOf("<p>~A~</p>|<p>B</p>|"), "<p>" & quote & "A" & quote & "</p>|<p>B</p>|"
   TestAssertIs "a script alone", PageOf("<?lc put 1+1 ?>"), "2"
   TestAssertIs "text before and after a script", PageOf("A <?lc put 1+1 ?> B"), "A 2 B"
   TestAssertIs "each way to begin a script", PageOf("<?rev put 1 ?>,<?lc put 2 ?>,<?livecode put 3 ?>"), "1,2,3"
   TestAssertIs "two scripts without a space between", PageOf("<?lc put 1 ?><?lc put 2 ?>"), "12"
   TestAssertIs "what is another language's stays", PageOf("<?php echo 1 ?><?xml version=~1.0~?><? put 1 ?>"), \
         "<?php echo 1 ?><?xml version=" & quote & "1.0" & quote & "?><? put 1 ?>"
   TestAssertIs "variables go from one script to the next", PageOf("<?lc local tA|put 5 into tA ?>x<?lc put tA * 2 ?>"), "x10"
   TestAssertIs "a script that is not closed goes up to the end", PageOf("A<?lc put 7"), "A7"
   TestAssertIs "letters of all languages", PageOf("é☺<?lc put ~ü~ ?>日本"), "é☺ü日本"
end TestTextAroundScripts

-- The line end after a script belongs to the script
on TestLineEndsAroundScripts
   TestAssertIs "a line end after a script goes", PageOf("A|<?lc put 1 ?>|B|"), "A|1B|"
   TestAssertIs "only the first one", PageOf("A|<?lc put 1 ?>||B|"), "A|1|B|"
   TestAssertIs "a space keeps it", PageOf("A|<?lc put 1 ?> |B|"), "A|1 |B|"
   TestAssertIs "each script in its line", PageOf("<?lc put 1 ?>|<?lc put 2 ?>|<?lc put 3 ?>|"), "123"
   TestAssertIs "the text has the line ends of the page", PageOf("A|B|<?lc put 1 ?> C|", numToChar(13) & numToChar(10)), "A\r|B\r|1 C\r|"
end TestLineEndsAroundScripts

-- A script in a comment of HTML does not run
on TestScriptsInComments
   TestAssertIs "a comment", PageOf("A<!-- note -->B<?lc put 1 ?>"), "A<!-- note -->B1"
   TestAssertIs "a script in it", PageOf("A<!-- <?lc put 1 ?> -->B<?lc put 2 ?>"), "A<!-- <?lc put 1 ?> -->B2"
   TestAssertIs "over some lines", PageOf("<!-- |<?lc put 1 ?>|-->|<?lc put 2 ?>"), "<!-- |<?lc put 1 ?>|-->|2"
   TestAssertIs "one that never ends", PageOf("A<!-- <?lc put 1 ?> B"), "A<!-- <?lc put 1 ?> B"
   TestAssertIs "the end of none", PageOf("A --> <?lc put 1 ?>"), "A --> 1"
   TestAssertIs "right behind a script", PageOf("<?lc put 1 ?><!-- <?lc put 2 ?> --><?lc put 3 ?>"), "1<!-- <?lc put 2 ?> -->3"
   TestAssertIs "in the text of a script it is text", PageOf("<?lc put ~<!-- ~ ?>A<?lc put ~ -->~ ?>"), "<!-- A -->"
end TestScriptsInComments

-- What is wrong in a script is said with its line in the page, however the lines of the page end
on TestLinesOfErrors
   local tEnd, tPage, tName
   repeat for each item tName in "lf,crlf,cr"
      switch tName
         case "lf"
            put numToChar(10) into tEnd
            break
         case "cr"
            put numToChar(13) into tEnd
            break
         default
            put numToChar(13) & numToChar(10) into tEnd
      end switch
      put PageOf("one|<!-- two|three --><?lc put 1 ?>|four|<?lc|put 2|put foo of bar of 3|?>|", tEnd) into tPage
      TestAssert "the line, in a page with" && tName && ":" && tPage, "row 7, col 5: script: bad statement (of)" is in tPage
      TestAssert "nothing of the page runs then," && tName, tPage begins with "<pre>|file"
   end repeat
end TestLinesOfErrors

-- what is before a script in its line counts, be it seen in the page or not
on TestColumnsOfErrors
   local tBefore
   repeat for each item tBefore in "a ,<!-- a -->,a <!-- a --> b ,a <? b ,<!-- <?lc put 1 ?> --> ,a < b > c <? ?> "
      TestAssertIs "behind '" & tBefore & "'", ColumnOfError(tBefore) - ColumnOfError(empty), length(tBefore)
   end repeat
end TestColumnsOfErrors

private function ColumnOfError pBefore
   local tPage, tColumn
   put PageOf("one|" & pBefore & "<?lc put foo of bar of 3 ?>|", numToChar(10)) into tPage
   get matchText(tPage, "row 2, col ([0-9]+): script", tColumn)
   return tColumn
end ColumnOfError
