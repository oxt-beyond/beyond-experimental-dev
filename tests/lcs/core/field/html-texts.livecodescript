script "CoreFieldHtmlTexts"
/*
Copyright (C) 2027 OXT-Beyond contributors.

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

/*
What a field makes of each tag and attribute of HTML that it knows, of entities, of tags that are
not closed or are closed in another order, and of what is no HTML. _html-texts.txt has the texts.
*/

on TestSetup
   create invisible stack "HtmlTexts"
   set the defaultStack to "HtmlTexts"
   create field "Text"
end TestSetup

on TestTeardown
   delete stack "HtmlTexts"
end TestTeardown

-- One assertion for all of them, and a diagnostic line for each that differs
on TestHtmlTexts
   local tFile, tLine, tAt, tText, tExpected, tCount, tWrong
   set the defaultStack to "HtmlTexts"
   set the itemDelimiter to "/"
   put the filename of me into tFile
   put "_html-texts.txt" into item -1 of tFile
   repeat for each line tLine in url ("file:" & tFile)
      if tLine is empty or tLine begins with "#" then next repeat
      put offset(" ==> ", tLine) into tAt
      put char 1 to tAt - 1 of tLine into tText
      put char tAt + 5 to -1 of tLine into tExpected
      replace "^" with return in tText
      set the text of field "Text" to empty
      set the htmlText of field "Text" to tText
      get the htmlText of field "Text"
      replace return with "|" in it
      add 1 to tCount
      if it is not tExpected then put tText & ": expected" && tExpected & ", got" && it & return after tWrong
   end repeat
   TestAssert "HTML (" & tCount && "texts)", tCount > 100 and tWrong is empty
   if tWrong is not empty then TestDiagnostic tWrong
end TestHtmlTexts

private function _Html pText
   set the text of field "Text" to empty
   set the htmlText of field "Text" to pText
   return the htmlText of field "Text"
end _Html

-- The meta tag of a page that says "utf-8" counts for bytes, and for text that is made of them
on TestHtmlTextsThatNameTheirCharset
   local tText, tBytes, tMeta
   set the defaultStack to "HtmlTexts"
   put "one " & numToCodepoint(233) & numToCodepoint(8364) & numToCodepoint(128512) into tText
   put "<p>one &eacute;&euro;&#128512;</p>" into tMeta
   TestAssert "text with characters of its own", _Html(tText) is tMeta
   TestAssert "text with characters of its own, and a meta tag", \
         _Html("<meta charset=" & quote & "utf-8" & quote & ">" & tText) is tMeta
   put textEncode(tText, "UTF-8") into tBytes
   TestAssert "bytes after the charset", \
         _Html(textEncode("<meta charset=" & quote & "UTF-8" & quote & ">", "UTF-8") & tBytes) is tMeta
   TestAssert "bytes after a content that names it", \
         _Html(textEncode("<meta http-equiv='x' content='text/html; charset=utf-8'>", "UTF-8") & tBytes) is tMeta
   TestAssert "bytes after another charset", \
         _Html(textEncode("<meta charset='iso-8859-1'>", "UTF-8") & tBytes) is not tMeta
   TestAssert "the last one counts", \
         _Html(textEncode("<meta charset='utf-8'><meta charset='x'>", "UTF-8") & tBytes) is not tMeta
   TestAssert "bytes after none", _Html(tBytes) is not tMeta
   TestAssert "nothing", _Html(empty) is "<p></p>"
end TestHtmlTextsThatNameTheirCharset

-- A line can end in LF, as above, in CR LF or in CR
on TestHtmlTextsWithTheLineEndsOfOtherSystems
   local tName, tEnd
   set the defaultStack to "HtmlTexts"
   repeat for each item tName in "LF,CR LF,CR"
      put numToCodepoint(13) & numToCodepoint(10) into tEnd
      if tName is "LF" then put numToCodepoint(10) into tEnd
      if tName is "CR" then put numToCodepoint(13) into tEnd
      TestAssertIs tName & ", between words", _Html("one" & tEnd & "two" & tEnd & tEnd & "three"), "<p>one two three</p>"
      TestAssertIs tName & ", between tags", \
            _Html("<p>one</p>" & tEnd & "<p>" & tEnd & "two" & tEnd & "</p>" & tEnd), "<p>one</p>" & return & "<p>two</p>"
      TestAssertIs tName & ", in preformatted text", \
            _Html("<pre>one" & tEnd & tEnd & "two" & tEnd & "</pre>"), "<p>one</p>" & return & "<p></p>" & return & "<p>two</p>"
      TestAssertIs tName & ", at the start and the end", _Html(tEnd & "one" & tEnd), "<p>one</p>"
   end repeat
end TestHtmlTextsWithTheLineEndsOfOtherSystems
