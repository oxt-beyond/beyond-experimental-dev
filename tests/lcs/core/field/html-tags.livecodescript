script "CoreFieldHtmlTags"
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

/*
What a field makes of the tags, the attributes and the characters of HTML: the htmlText that
is set is often that of a page or of another program. What the field has then is read as its
htmlText again. And what the rtfText of such paragraphs says.

In the cases here ' stands for a quotation mark and ~ for a return, both ways.
*/

on TestSetup
   create invisible stack "HtmlTags"
   set the defaultStack to "HtmlTags"
   create field "text"
   set the textFont of field "text" to "Helvetica"
   set the textSize of field "text" to 12
end TestSetup

on TestTeardown
   delete stack "HtmlTags"
end TestTeardown

private command Check pWhat, pHtml, pExpected
   local tHtml
   set the defaultStack to "HtmlTags"
   replace "'" with quote in pHtml
   replace "~" with return in pHtml
   set the htmlText of field "text" to pHtml
   put the htmlText of field "text" into tHtml
   replace quote with "'" in tHtml
   replace return with "~" in tHtml
   TestAssertIs pWhat, tHtml, pExpected
end Check

on TestHtmlBlocks
   Check "headings", "before<h1>one</h1><h2>two</h2><h3>three</h3><h4>four</h4><h5>five</h5><h6>six</h6>after", \
         "<p>before</p>~<p><b><font size='34'>one</font></b></p>~<p><b><font size='24'>two</font></b></p>~" & \
         "<p><b><font size='18'>three</font></b></p>~<p><b><font size='14'>four</font></b></p>~" & \
         "<p><i><b><font size='12'>five</font></b></i></p>~<p><b><font size='10'>six</font></b></p>~<p>after</p>"
   Check "other blocks", "<blockquote>q</blockquote><dl><dt>term</dt><dd>what it is</dd></dl>", "<p>q</p>~<p>term</p>~<p>what it is</p>"
   Check "tags of a table and of a page", "<html><body><table><tr><td>a</td><th>b</th></tr></table><address>c</address></body></html>", "<p>abc</p>"
   Check "text as it is", "<pre>a  b~c&#9;d</pre> e   f~g", "<p>a  b</p>~<p>c&#9;d e   f g</p>"
end TestHtmlBlocks

on TestHtmlStyles
   Check "styles with a tag of their own", "<p>a<strike>s</strike><condensed>c</condensed><expanded>e</expanded><box>b</box><threedbox>3</threedbox></p>", \
         "<p>a<strike>s</strike><condensed>c</condensed><expanded>e</expanded><box>b</box><threedbox>3</threedbox></p>"
   Check "what is as bold and as italic", "<p>a<em>e</em><strong>b</strong></p>", "<p>a<i>e</i><b>b</b></p>"
   Check "tags that say nothing to a field", "<p>a<big>b</big><small>c</small><tt>d</tt><code>e</code><cite>f</cite><var>g</var><def>h</def></p>", "<p>abcdefgh</p>"
   Check "sizes", "<p><font size='+2'>a</font><font size='-1'>b</font><font size='30'>c</font></p>", \
         "<p><font size='20'>a</font><font size='12'>b</font><font size='30'>c</font></p>"
   Check "the colour behind the text", "<p>a<font bgcolor='yellow'>b</font></p>", "<p>a<font bgcolor='#FFFF00'>b</font></p>"
   Check "a font in a font", "<p><font face='Arial'>x<font face='Courier New'>y</font>z</font></p>", \
         "<p><font face='Arial'>x</font><font face='Courier New'>y</font><font face='Arial'>z</font></p>"
   Check "links", "<a href='x'>one</a><a name='y'>two</a><a>three</a>", "<p><a href='x'>one</a><a name='y'>two</a><a>three</a></p>"
   Check "data of the text", "<p metadata='x&quot;y'>a<span metadata='z'>b</span></p><p metadata=''>c</p>", \
         "<p metadata='x&quot;y'>a<span metadata='z'>b</span></p>~<p>c</p>"
end TestHtmlStyles

on TestHtmlParagraphs
   Check "what a paragraph has", \
         "<p align='center' listindent='5' bgcolor='red' borderwidth='2' bordercolor='blue' padding='3' nowrap hgrid vgrid>one</p>" & \
         "<p wrap nohgrid novgrid hidden>two</p>", \
         "<p align='center' listindent='5' bgcolor='#FF0000' borderwidth='2' bordercolor='#0000FF' padding='3' hgrid vgrid nowrap>one</p>~" & \
         "<p nohgrid novgrid wrap hidden>two</p>"
   Check "a break keeps it", "<p align='right'>one<br>two<hr>three</p>", "<p align='right'>one</p>~<p align='right'>two</p>~<p align='right'>three</p>"
   Check "tab stops", "<p tabstops='10,20,30' tabalign='left,right'>a</p><p tabalign='none'>b</p>", \
         "<p tabstops='10,20,30' tabalign='left,right'>a</p>~<p>b</p>"
end TestHtmlParagraphs

on TestHtmlLists
   Check "a break in a list", "<ul><li>a<br>b</li><li>c</li></ul>", \
         "<ul type='disc'>~<li>~<p>a</p>~<p>b</p>~</li>~<li>~<p>c</p>~</li>~</ul>"
   set the defaultStack to "HtmlTags"
   TestAssertIs "the line after it has no number", the listStyle of line 2 of field "text", "skip"
   Check "numbers", "<ol type='a' start='3'><li>d</li><li>e</li></ol><ol type='i'><li value='4'>f</li></ol>", \
         "<ol type='a'>~<li value='3'><p>d</p>~</li>~<li>~<p>e</p>~</li>~</ol><ol type='i'>~<li value='4'><p>f</p>~</li>~</ol>"
end TestHtmlLists

on TestHtmlCharacters
   Check "by number and by name", "<p>&#233; &#xE9; &eacute; &euro; &quot;</p>", "<p>&eacute; &eacute; &eacute; &euro; '</p>"
   -- a number that is none, which pages have for the character of Windows
   Check "a number of Windows", "<p>&#128;</p>", "<p>&euro;</p>"
   Check "what is no character", "<p>&nosuch; &amp &; x & y</p>", "<p>&amp;nosuch; &amp;amp &amp;; x &amp; y</p>"
   Check "what is no tag", "<p>a < b <", "<p>a &lt; b &lt;</p>"
   Check "a page that says that it is UTF-8", \
         "<meta http-equiv='Content-Type' content='text/html; charset=utf-8'><p>" & numToByte(195) & numToByte(169) & "</p>", "<p>&eacute;</p>"
   Check "in another way", "<meta charset='UTF-8'><p>" & numToByte(195) & numToByte(169) & "</p>", "<p>&eacute;</p>"
   Check "a page that says nothing of it", "<meta http-equiv='Content-Type' content='text/html'><p>a</p>", "<p>a</p>"
   Check "the end of a line in Windows", "<p>a" & numToChar(13) & "~b</p>", "<p>a b</p>"
end TestHtmlCharacters

-- The lines of the rtfText from the first paragraph on
private function RtfOf pHtml
   local tRtf
   replace "'" with quote in pHtml
   set the htmlText of field "text" to pHtml
   put the rtfText of field "text" into tRtf
   return char offset(return & "\pard ", tRtf) + 1 to -1 of tRtf
end RtfOf

on TestRtfOfParagraphs
   local tRtf
   set the defaultStack to "HtmlTags"
   put RtfOf("<p align='right' rightindent='7' spaceabove='4' spacebelow='5' bgcolor='red' firstindent='8' leftindent='9'>one</p><p align='center'>two</p>") into tRtf
   TestAssert "on the right", word 1 to 20 of tRtf contains "\qr "
   TestAssert "indented", tRtf contains "\fi160 \li180 \ri140 "
   TestAssert "with space above and below", tRtf contains "\sb80 \sa100 "
   TestAssert "and a colour", tRtf contains "\cbpat"
   TestAssert "in the middle", line 2 of tRtf contains "\qc "

   -- and back
   set the rtfText of field "text" to the rtfText of field "text"
   TestAssertIs "what is read of it", \
         the textAlign of line 1 of field "text" & comma & the textAlign of line 2 of field "text" & comma & the firstIndent of line 1 of field "text" & comma & \
         the leftIndent of line 1 of field "text" & comma & the rightIndent of line 1 of field "text" & comma & \
         the spaceAbove of line 1 of field "text" & comma & the spaceBelow of line 1 of field "text", "right,center,8,9,7,4,5"
end TestRtfOfParagraphs

on TestRtfOfLists
   local tCase, tRtf, tStyle, tSign
   set the defaultStack to "HtmlTags"
   repeat for each line tCase in "disc,\u8226." & return & "circle,\u9702." & return & "square,\u9642." & return & \
         "decimal, 1." & return & "lower latin, a." & return & "upper latin, A." & return & "lower roman, i." & return & "upper roman, I."
      put item 1 of tCase into tStyle
      put item 2 of tCase into tSign
      set the text of field "text" to "none" & return & "one"
      set the listStyle of line 2 of field "text" to tStyle
      put the rtfText of field "text" into tRtf
      TestAssert "the sign of" && tStyle, tRtf contains "{\listtext\tab" & tSign & "\tab}one"
   end repeat
   -- (the number of the kind of list)
   repeat for each item tCase in "decimal 0,upper roman 1,lower roman 2,upper latin 3,lower latin 4"
      set the text of field "text" to "none" & return & "one"
      set the listStyle of line 2 of field "text" to word 1 to -2 of tCase
      TestAssert "the kind of" && word 1 to -2 of tCase, the rtfText of field "text" contains "\levelnfc" & the last word of tCase & "\"
   end repeat
   set the text of field "text" to "one" & return & "two"
   set the listStyle of line 1 of field "text" to "decimal"
   set the listIndent of line 1 of field "text" to 20
   set the listStyle of line 2 of field "text" to "skip"
   put the rtfText of field "text" into tRtf
   TestAssert "a list that is indented", tRtf contains "\fi-400 \li400 "
   TestAssert "a line without a number", tRtf contains "{\listtext\tab\tab}two"
end TestRtfOfLists
