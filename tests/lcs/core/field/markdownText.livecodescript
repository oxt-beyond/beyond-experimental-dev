script "CoreFieldMarkdownText"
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

-- The markdownText of a field, from HyperXTalk (#448). "markdownText" is
-- no word of the language here: it is a field's Markdown only when the
-- field holds no custom property of that name (and uses its default custom
-- property set), so a stack that kept a custom property "markdownText"
-- keeps it, and every other object's custom property of that name is what
-- it was (engine/src/chunk.cpp, OXTChunk::getsetmarkdowntext). Before, the
-- markdownText of a field with no such custom property was empty, and
-- setting it made one: that is the one change, listed in the pull request.

on TestSetup
   create field "md"
end TestSetup

on TestTeardown
   if there is a field "md" then delete field "md"
   if there is a button "md" then delete button "md"
end TestTeardown

--------------------------------------------------------------------------------
-- What scripts that kept a custom property "markdownText" see, as before

on TestCustomPropertyOfAFieldKept
   put "plain words" into field "md"
   -- a field of an older stack, that kept a custom property of that name
   set the customKeys of field "md" to "markdownText"
   set the markdownText of field "md" to "**kept**"
   TestAssert "a field with the custom property keeps it", the markdownText of field "md" is "**kept**"
   TestAssert "and its text is left", field "md" is "plain words"
   local tProps
   put the customProperties of field "md" into tProps
   TestAssert "the custom property holds the value", tProps["markdownText"] is "**kept**"
   TestAssert "in any case", the MARKDOWNTEXT of field "md" is "**kept**"
   set the markdowntext of field "md" to empty
   TestAssert "set to empty, it is still a custom property", "markdownText" is among the lines of the customKeys of field "md" and field "md" is "plain words"
end TestCustomPropertyOfAFieldKept

on TestCustomPropertyOfOtherObjects
   create button "md"
   set the markdownText of button "md" to "# not markdown"
   TestAssert "a button's is a custom property", the markdownText of button "md" is "# not markdown"
   TestAssert "in its custom keys", "markdownText" is among the lines of the customKeys of button "md"
   set the markdownText of this card to "card value"
   TestAssert "a card's is a custom property", the markdownText of this card is "card value"
   set the customKeys of this card to empty
end TestCustomPropertyOfOtherObjects

on TestCustomPropertySetsLeft
   put "text" into field "md"
   set the markdownText["a"] of field "md" to "indexed"
   TestAssert "an index names a custom property set", the markdownText["a"] of field "md" is "indexed"
   TestAssert "the field's text is left", field "md" is "text"
   set the customPropertySet of field "md" to "other"
   set the markdownText of field "md" to "in another set"
   TestAssert "another custom property set in use: a custom property", the markdownText of field "md" is "in another set"
   TestAssert "the field's text is left there too", field "md" is "text"
   set the customPropertySet of field "md" to empty
end TestCustomPropertySetsLeft

on TestVariableNamedMarkdownText
   local markdownText
   put "a variable" into markdownText
   TestAssert "a variable of that name", markdownText is "a variable"
end TestVariableNamedMarkdownText

on TestHandlersStillTakeIt
   set the script of field "md" to "getProp markdownText" & return & \
         "return " & quote & "from the handler" & quote & return & "end markdownText" & return & \
         "setProp markdownText pValue" & return & \
         "set the cSeen of me to pValue" & return & "end markdownText"
   put "text" into field "md"
   TestAssert "getProp is sent", the markdownText of field "md" is "from the handler"
   set the markdownText of field "md" to "**new**"
   TestAssert "setProp is sent", the cSeen of field "md" is "**new**"
   TestAssert "and the handler kept it, so the text is left", field "md" is "text"
   TestAssert "no custom property was made", "markdownText" is not among the lines of the customKeys of field "md"
end TestHandlersStillTakeIt

on TestHandlerThatPasses
   set the script of field "md" to "setProp markdownText pValue" & return & \
         "set the cSeen of me to pValue" & return & "pass markdownText" & return & "end markdownText" & return & \
         "getProp markdownText" & return & "pass markdownText" & return & "end markdownText"
   set the markdownText of field "md" to "**passed**"
   TestAssert "the handler ran", the cSeen of field "md" is "**passed**"
   TestAssert "passed, the field is filled", field "md" is "passed"
   TestAssert "a getProp that passes gives the Markdown", the markdownText of field "md" is "**passed**" & return
end TestHandlerThatPasses

on TestOwnHandlerReadsTheMarkdown
   set the script of field "md" to "getProp markdownText" & return & \
         "return " & quote & "[" & quote & " & the markdownText of me & " & quote & "]" & quote & return & \
         "end markdownText"
   put "x" into field "md"
   TestAssert "inside its own getProp, the field's Markdown", the markdownText of field "md" is "[x" & return & "]"
end TestOwnHandlerReadsTheMarkdown

on TestChunkOfAButtonStops
   create button "md"
   TestAssertThrow "a chunk of a button has no markdownText", "__ChunkOfButton", the long id of me, "EE_CHUNK_NOPROP"
end TestChunkOfAButtonStops

on __ChunkOfButton
   get the markdownText of line 1 of button "md"
end __ChunkOfButton

on TestChunkOfAFieldWithTheCustomPropertyStops
   set the customKeys of field "md" to "markdownText"
   put "a" & return & "b" into field "md"
   TestAssertThrow "a field that keeps the custom property: a chunk stops as before", "__ChunkOfField", the long id of me, "EE_CHUNK_NOPROP"
   TestAssert "and the text is left", field "md" is "a" & return & "b"
end TestChunkOfAFieldWithTheCustomPropertyStops

on __ChunkOfField
   set the markdownText of line 2 of field "md" to "**x**"
end __ChunkOfField

--------------------------------------------------------------------------------
-- The Markdown

on TestPlainText
   put "Hello world" into field "md"
   TestAssert "plain text", the markdownText of field "md" is "Hello world" & return
   set the markdownText of field "md" to "Hello world"
   TestAssert "set back", field "md" is "Hello world"
   TestAssert "no custom property is made", the customKeys of field "md" is empty
end TestPlainText

on TestEmpty
   put "x" into field "md"
   set the markdownText of field "md" to empty
   TestAssert "empty empties the field", field "md" is empty
   TestAssert "an empty field's markdownText is one empty paragraph", the markdownText of field "md" is return
end TestEmpty

on TestHeadings
   set the markdownText of field "md" to "# Title" & return & "## Sub" & return & "body"
   TestAssert "the text, a line each", field "md" is "Title" & return & "Sub" & return & "body"
   TestAssert "level 1 is 34 point", the textSize of line 1 of field "md" is 34
   TestAssert "and bold", the textStyle of line 1 of field "md" is "bold"
   TestAssert "level 2 is 24 point", the textSize of line 2 of field "md" is 24
   TestAssert "body is plain", the textSize of line 3 of field "md" is empty
   TestAssert "back to Markdown", line 1 of the markdownText of field "md" is "# Title"
   TestAssert "the second heading", line 3 of the markdownText of field "md" is "## Sub"
end TestHeadings

on TestSetextHeadings
   set the markdownText of field "md" to "Title" & return & "=====" & return & return & "Sub" & return & "---"
   TestAssert "two lines", field "md" is "Title" & return & "Sub"
   TestAssert "= is level 1", the textSize of line 1 of field "md" is 34
   TestAssert "- is level 2", the textSize of line 2 of field "md" is 24
end TestSetextHeadings

on TestEmphasis
   set the markdownText of field "md" to "**bold** *italic* ***both*** `code`"
   TestAssert "the text", field "md" is "bold italic both code"
   TestAssert "bold", the textStyle of word 1 of field "md" is "bold"
   TestAssert "italic, at the plain weight", the textStyle of word 2 of field "md" is "italic"
   TestAssert "both", the textStyle of word 3 of field "md" is "bold,italic"
   TestAssert "code in Courier", the textFont of word 4 of field "md" is "Courier"
   TestAssert "round trip", line 1 of the markdownText of field "md" is "**bold** *italic* ***both*** `code`"
end TestEmphasis

on TestLinks
   set the markdownText of field "md" to "see [the site](https://example.org/a) here"
   TestAssert "the link's text", field "md" is "see the site here"
   TestAssert "its linkText", the linkText of word 2 to 3 of field "md" is "https://example.org/a"
   TestAssert "round trip", line 1 of the markdownText of field "md" is "see [the site](https://example.org/a) here"
end TestLinks

on TestLists
   set the markdownText of field "md" to "- one" & return & "- two" & return & return & "1. first" & return & "2. second"
   TestAssert "the text", field "md" is "one" & return & "two" & return & "first" & return & "second"
   TestAssert "a bullet list", the listStyle of line 1 of field "md" is "disc"
   TestAssert "a numbered list", the listStyle of line 3 of field "md" is "decimal"
   TestAssert "back to Markdown", line 1 of the markdownText of field "md" is "- one"
end TestLists

on TestListNumbersGoOn
   -- an item after one with a listIndex goes on from it, as the field shows
   local tMarkdown
   put "a" & return & "b" & return & "c" into field "md"
   set the listStyle of line 1 to 3 of field "md" to "decimal"
   set the listIndex of line 1 of field "md" to 5
   put the markdownText of field "md" into tMarkdown
   filter tMarkdown without empty
   TestAssert "numbered as shown", tMarkdown is "5. a" & return & "6. b" & return & "7. c"
   set the markdownText of field "md" to the markdownText of field "md"
   put the markdownText of field "md" into tMarkdown
   filter tMarkdown without empty
   TestAssert "and the same after a round trip", tMarkdown is "5. a" & return & "6. b" & return & "7. c"
   TestAssert "a list after it", the listStyle of line 3 of field "md" is "decimal"
end TestListNumbersGoOn

on TestQuoteAndCode
   set the markdownText of field "md" to "> quoted" & return & return & "```" & return & "if x then *y*" & return & "```"
   TestAssert "the text", field "md" is "quoted" & return & "if x then *y*"
   TestAssert "a quote is indented", the leftIndent of line 1 of field "md" is 30
   TestAssert "code is Courier, with no markup read", the textFont of line 2 of field "md" is "Courier"
end TestQuoteAndCode

on TestCodeAsItIs
   set the markdownText of field "md" to "```" & return & "a *b*" & return & return & "c" & return & "```"
   TestAssert "code keeps its stars and its empty line", field "md" is "a *b*" & return & return & "c"
   TestAssert "in Courier", the textFont of line 1 of field "md" is "Courier" and the textFont of line 3 of field "md" is "Courier"
   set the markdownText of field "md" to "    x _y_"
   TestAssert "an indented line is code too", field "md" is "x _y_" and the textFont of line 1 of field "md" is "Courier"
end TestCodeAsItIs

on TestCodeWithBackticks
   -- code that holds backticks comes back as it was
   local tCases
   put "a ` b" & return & "``x" & return & "x`" & return & "```" & return & "`" & return & "  two  " into tCases
   repeat for each line tCode in tCases
      put tCode into field "md"
      set the textFont of char 1 to -1 of field "md" to "Courier"
      set the markdownText of field "md" to the markdownText of field "md"
      TestAssert "the same code:" && tCode, field "md" is tCode
      TestAssert "still Courier:" && tCode, the textFont of char 1 to -1 of field "md" is "Courier"
   end repeat
   set the markdownText of field "md" to "`a``b`"
   TestAssert "a span closes on a run of its own length", field "md" is "a``b"
end TestCodeWithBackticks

on TestCodeBlock
   -- lines of code in a row are one fenced block, with their empty lines,
   -- so the field comes back as it was (each was a code span, with a blank
   -- line after it, and the empty line was lost)
   local tMarkdown
   put "```" & return & "a *b*" & return & return & "  c" & return & "```" & return into tMarkdown
   set the markdownText of field "md" to tMarkdown
   TestAssert "written as the block it was", the markdownText of field "md" is tMarkdown
   set the markdownText of field "md" to the markdownText of field "md"
   TestAssert "the same text", field "md" is "a *b*" & return & return & "  c"
   TestAssert "the code in Courier", the textFont of line 1 of field "md" is "Courier" and the textFont of line 3 of field "md" is "Courier"

   -- lines a script put in Courier, between other text
   put "Before" & return & "if x then" & return & return & "   put 1" & return & "after" into field "md"
   set the textFont of line 2 to 4 of field "md" to "Courier"
   TestAssert "one block between two paragraphs", the markdownText of field "md" is \
         "Before" & return & return & "```" & return & "if x then" & return & return & "   put 1" & return & "```" & return & return & "after" & return
   set the markdownText of field "md" to the markdownText of field "md"
   TestAssert "and back", field "md" is "Before" & return & "if x then" & return & return & "   put 1" & return & "after"
   TestAssert "Courier again", the textFont of line 4 of field "md" is "Courier" and the textFont of line 5 of field "md" is not "Courier"
end TestCodeBlock

on TestCodeBlockFence
   -- the fence is longer than the backticks a line of the code starts with
   put "```" & return & "````x" into field "md"
   set the textFont of line 1 to 2 of field "md" to "Courier"
   TestAssert "five backticks", line 1 of the markdownText of field "md" is "`````"
   set the markdownText of field "md" to the markdownText of field "md"
   TestAssert "the same code", field "md" is "```" & return & "````x"
end TestCodeBlockFence

on TestOneLineOfCodeIsASpan
   put "put x" & return & "text" into field "md"
   set the textFont of line 1 of field "md" to "Courier"
   TestAssert "one line of code stays a code span", line 1 of the markdownText of field "md" is "`put x`"
   -- an empty line before or after code is not code
   put "a" & return & return & "b" into field "md"
   set the textFont of line 1 of field "md" to "Courier"
   TestAssert "an empty line after one line of code", the markdownText of field "md" is "`a`" & return & return & return & return & "b" & return
end TestOneLineOfCodeIsASpan

on TestListItemsLineByLine
   -- the items of a list follow one another line by line, as the field
   -- shows them (each had a blank line after it, which Markdown shows as
   -- a list with space between its items)
   local tMarkdown
   put "- one" & return & "- two" & return & return & "1. first" & return & "2. second" & return & return & "after" & return into tMarkdown
   set the markdownText of field "md" to tMarkdown
   TestAssert "a list's items, line by line", the markdownText of field "md" is tMarkdown
   set the markdownText of field "md" to the markdownText of field "md"
   TestAssert "the same text", field "md" is "one" & return & "two" & return & "first" & return & "second" & return & "after"
   TestAssert "the same lists", the listStyle of line 2 of field "md" is "disc" and the listStyle of line 3 of field "md" is "decimal"
   TestAssert "and a paragraph after them", the listStyle of line 5 of field "md" is empty
end TestListItemsLineByLine

on TestEscapes
   set the markdownText of field "md" to "\*not italic\* and 2 \* 3"
   TestAssert "escaped stars are stars", field "md" is "*not italic* and 2 * 3"
   TestAssert "and no style", the textStyle of line 1 of field "md" is empty
end TestEscapes

on TestEscapedStarInEmphasis
   -- an escaped star closes no span: italic "a*b" comes back as it was
   put "a*b c" into field "md"
   set the textStyle of char 1 to 3 of field "md" to "italic"
   TestAssert "written with the star escaped", line 1 of the markdownText of field "md" is "*a\*b* c"
   set the markdownText of field "md" to the markdownText of field "md"
   TestAssert "the same text", field "md" is "a*b c"
   TestAssert "italic to the end of the word", the textStyle of char 1 to 3 of field "md" is "italic"
   TestAssert "and plain after it", the textStyle of char 5 of field "md" is empty
   set the markdownText of field "md" to "*x \* y* z"
   TestAssert "read the same way", field "md" is "x * y z" and the textStyle of char 1 to 5 of field "md" is "italic"
end TestEscapedStarInEmphasis

on TestCodeInEmphasis
   -- a code span is read whole before emphasis around it is closed
   set the markdownText of field "md" to "*`a*b` c* d"
   TestAssert "the text", field "md" is "a*b c d"
   TestAssert "the code in Courier", the textFont of char 1 to 3 of field "md" is "Courier"
   TestAssert "italic to the closing star", the textStyle of char 1 to 5 of field "md" is "italic"
   TestAssert "and plain after it", the textStyle of char 7 of field "md" is empty
end TestCodeInEmphasis

on TestPlainTextComesBackPlain
   -- what would start a block at the start of a line is escaped
   local tLines
   put "1. not a list" & return & "# not a heading" & return & "> not a quote" & return & \
         "- not a bullet" & return & "---" & return & "~~~" & return & "+ plus" & return & \
         "a * b _c_ [d](e)" into tLines
   put tLines into field "md"
   set the markdownText of field "md" to the markdownText of field "md"
   TestAssert "the same text", field "md" is tLines
   TestAssert "with no list", the listStyle of line 1 of field "md" is empty
   TestAssert "no heading", the textSize of line 2 of field "md" is empty
   TestAssert "no quote", the leftIndent of line 3 of field "md" is empty or the leftIndent of line 3 of field "md" is 0
end TestPlainTextComesBackPlain

on TestStyledTextRoundTrip
   put "one two three" into field "md"
   set the textStyle of word 1 of field "md" to "bold"
   set the textStyle of word 3 of field "md" to "italic"
   set the markdownText of field "md" to the markdownText of field "md"
   TestAssert "the text", field "md" is "one two three"
   TestAssert "bold kept", the textStyle of word 1 of field "md" is "bold"
   TestAssert "plain kept", the textStyle of word 2 of field "md" is empty
   TestAssert "italic kept", the textStyle of word 3 of field "md" is "italic"
end TestStyledTextRoundTrip

on TestUnicode
   local tText
   put "caf" & numToCodepoint(233) & " " & numToCodepoint(8211) & " " & numToCodepoint(8220) & "quoted" & numToCodepoint(8221) into tText
   set the markdownText of field "md" to "**" & tText & "**"
   TestAssert "not read as bytes of another encoding", field "md" is tText
   TestAssert "bold", the textStyle of char 1 to -1 of field "md" is "bold"
   set the markdownText of field "md" to the markdownText of field "md"
   TestAssert "round trip", field "md" is tText
end TestUnicode

on TestNoHangOrCrash
   -- (HyperXTalk's importer looped for ever on a backslash that escapes
   -- nothing, and read before the line for a heading with no text)
   set the markdownText of field "md" to "C:\Users\me\"
   TestAssert "a backslash that escapes nothing is kept", field "md" is "C:\Users\me\"
   set the markdownText of field "md" to "# "
   TestAssert "a heading with no text", field "md" is empty
   set the markdownText of field "md" to "#" & return & "####### seven"
   TestAssert "not headings", field "md" is "#" & return & "####### seven"
   set the markdownText of field "md" to "[unclosed" & return & "**unclosed" & return & "`unclosed"
   TestAssert "unclosed markup is text", field "md" is "[unclosed" & return & "**unclosed" & return & "`unclosed"
end TestNoHangOrCrash

on TestHeadingKeepsItsHash
   set the markdownText of field "md" to "# C#"
   TestAssert "a hash sign with no space before it is text", field "md" is "C#"
   set the markdownText of field "md" to "# Title ##"
   TestAssert "a closing run is dropped", field "md" is "Title"
end TestHeadingKeepsItsHash

on TestChunks
   put "first" & return & "second" & return & "third" into field "md"
   set the markdownText of line 2 of field "md" to "**bold**"
   TestAssert "the chunk is replaced", field "md" is "first" & return & "bold" & return & "third"
   TestAssert "and styled", the textStyle of line 2 of field "md" is "bold"
   TestAssert "the rest is left", the textStyle of line 1 of field "md" is empty and the textStyle of line 3 of field "md" is empty
   TestAssert "a chunk's markdownText", the markdownText of line 2 of field "md" is "**bold**" & return
   TestAssert "a chunk sets no custom property", the customKeys of field "md" is empty
end TestChunks

on TestCustomPropertyRemovedGivesMarkdown
   set the customKeys of field "md" to "markdownText"
   put "x" into field "md"
   TestAssert "with the custom property: empty", the markdownText of field "md" is empty
   set the customKeys of field "md" to empty
   TestAssert "without it: the Markdown", the markdownText of field "md" is "x" & return
end TestCustomPropertyRemovedGivesMarkdown

--------------------------------------------------------------------------------
-- How a line is read: as CommonMark says (https://spec.commonmark.org/0.31.2),
-- and what older engines wrote as they meant it

-- The htmlText of the field with this Markdown, without its "<p>"s, and with
-- "<c>" for Courier
private function __Read pMarkdown
   set the markdownText of field "md" to pMarkdown
   return __Short(the htmlText of field "md")
end __Read

private function __Short pHtml
   replace "<font face=" & quote & "Courier" & quote & ">" with "<c>" in pHtml
   replace "</font>" with "</c>" in pHtml
   replace "<p>" with empty in pHtml
   replace "</p>" with empty in pHtml
   return pHtml
end __Short

-- The Markdown of a line of the field that has this htmlText
private function __Write pHtml
   replace "<c>" with "<font face=" & quote & "Courier" & quote & ">" in pHtml
   replace "</c>" with "</font>" in pHtml
   set the htmlText of field "md" to "<p>" & pHtml & "</p>"
   return line 1 of the markdownText of field "md"
end __Write

-- Whether the field has the same styles again with its own Markdown
private function __ComesBack
   local tHtml
   put the htmlText of field "md" into tHtml
   set the markdownText of field "md" to the markdownText of field "md"
   return the htmlText of field "md" is tHtml
end __ComesBack

on TestNamesKeepTheirUnderscores
   -- (an underscore was a marker wherever it was: "my_file_name" lost both)
   TestAssert "in a name", __Read("open my_file_name.txt") is "open my_file_name.txt"
   TestAssert "in several", __Read("a_b and c_d, snake_case_") is "a_b and c_d, snake_case_"
   TestAssert "around a word", __Read("_it's_ and __this__") is "<i>it's</i> and <b>this</b>"
   TestAssert "beside a sign", __Read("(_x_) _y_.") is "(<i>x</i>) <i>y</i>."
   TestAssert "around a name", __Read("_my_file_ z") is "<i>my_file</i> z"
end TestNamesKeepTheirUnderscores

on TestStarsThatAreSigns
   TestAssert "stars with spaces on both sides", __Read("2 * 3 * 4") is "2 * 3 * 4"
   TestAssert "one alone", __Read("a * b") is "a * b"
   TestAssert "a star beside an opening one", __Read("3 * 4 *five*") is "3 * 4 <i>five</i>"
   TestAssert "stars in a word are markers", __Read("a*b*c") is "a<i>b</i>c"
   TestAssert "stars that nothing ends", __Read("*a and **b") is "*a and **b"
   TestAssert "and that end nothing", __Read("a* and b**") is "a* and b**"
end TestStarsThatAreSigns

on TestEmphasisInEmphasis
   TestAssert "italic in bold", __Read("**a *b* c**") is "<b>a <i>b</i> c</b>"
   TestAssert "bold in italic", __Read("*a **b** c*") is "<i>a <b>b</b> c</i>"
   TestAssert "the same start", __Read("***a** b*") is "<i><b>a</b> b</i>"
   TestAssert "the same start, the other way round", __Read("***a* b**") is "<i><b>a</b></i><b> b</b>"
   TestAssert "the same end", __Read("**a *b***") is "<b>a <i>b</i></b>"
   TestAssert "the same end, the other way round", __Read("*a **b***") is "<i>a <b>b</b></i>"
   TestAssert "underscores in stars", __Read("**a _b_ c**") is "<b>a <i>b</i> c</b>"
   -- (CommonMark's "rule of 3")
   TestAssert "two stars in italic text", __Read("*foo**bar* _x_") is "<i>foo**bar</i> <i>x</i>"
   TestAssert "one star too many", __Read("**a*** (b)") is "<b>a</b>* (b)"
end TestEmphasisInEmphasis

on TestEmphasisBesideSigns
   -- emphasis starts at the side of a letter: a star between a letter and a
   -- sign starts none (the parentheses say that no engine wrote these)
   local tEuro
   put numToCodepoint(8364) into tEuro
   TestAssert "a quotation mark", __Read("a*" & quote & "b" & quote & "* (c)") is "a*" & quote & "b" & quote & "* (c)"
   TestAssert "the euro is a sign too", __Read("5*" & tEuro & "* (c)") is "5*&euro;* (c)"
   TestAssert "but not a letter of another script", __Read("5*" & numToCodepoint(26085) & "* (c)") is "5<i>&#26085;</i> (c)"
   TestAssert "after a space it starts", __Read("a *" & quote & "b" & quote & "* (c)") is "a <i>" & quote & "b" & quote & "</i> (c)"
end TestEmphasisBesideSigns
on TestTwoStarsBesideSigns
   -- Two stars are markers beside a sign too, where CommonMark shows them
   local tNote, tStop
   TestAssert "a sign at the end", __Read("**Note:**this (c)") is "<b>Note:</b>this (c)"
   TestAssert "at both", __Read("5**" & numToCodepoint(8364) & "**x (c)") is "5<b>&euro;</b>x (c)"
   TestAssert "with italic text", __Read("***Note:***this (c)") is "<i><b>Note:</b></i>this (c)"
   -- Chinese: "Note: please save the file first", without any spaces
   put numToCodepoint(27880) & numToCodepoint(24847) into tNote
   put numToCodepoint(65306) into tStop
   TestAssert "two of them in a text without spaces", \
         __Read("**" & tNote & tStop & "**x**y**z (c)") is \
         "<b>&#27880;&#24847;&#65306;</b>x<b>y</b>z (c)"
   TestAssert "with spaces on both sides they are signs", __Read("2 ** 3 ** 4 (c)") is "2 ** 3 ** 4 (c)"
   TestAssert "and beside one that starts", __Read("f(**a, **b)") is "f(**a, **b)"
end TestTwoStarsBesideSigns

on TestWhatOlderEnginesWrote
   -- They wrote each run of a style on its own, with the spaces at its ends
   -- inside of its stars, and stars between a letter and a sign. All of that
   -- is read as they meant it
   TestAssert "a space at its end", __Read("**Only **text") is "<b>Only </b>text"
   TestAssert "a space at its start", __Read("text** only**") is "text<b> only</b>"
   TestAssert "and one more beside it", __Read("*a * b") is "<i>a </i> b"
   TestAssert "one before it", __Read("a * b* c") is "a <i> b</i> c"
   TestAssert "one style beside another", __Read("**a*****b***") is "<b>a<i>b</i></b>"
   TestAssert "a style with others beside it", __Read("**a *****b***** c** d") is "<b>a <i>b</i> c</b> d"
   TestAssert "a sign at its ends", __Read("say**" & quote & "x" & quote & "**now") is "say<b>" & quote & "x" & quote & "</b>now"
end TestWhatOlderEnginesWrote

on TestLinksAreReadWhole
   local tText
   TestAssert "brackets in its text", __Read("[a [b] c](x)") is "<a name=" & quote & "x" & quote & ">a [b] c</a>"
   TestAssert "parentheses in its address", __Read("[a](b(c)d) e") is "<a name=" & quote & "b(c)d" & quote & ">a</a> e"
   TestAssert "one with a backslash", __Read("[a](b\)c) d") is "<a name=" & quote & "b)c" & quote & ">a</a> d"
   TestAssert "an address in angle brackets", __Read("[a](<b c>)") is "<a name=" & quote & "b c" & quote & ">a</a>"
   TestAssert "a title is left out", __Read("[a](http://b.c " & quote & "d (e)" & quote & ") f") is "<a name=" & quote & "http://b.c" & quote & ">a</a> f"
   TestAssert "one in single quotation marks", __Read("[a](b.html 'd') f") is "<a name=" & quote & "b.html" & quote & ">a</a> f"
   TestAssert "styles in it", __Read("[a **b** `c]d`](x)") is "<a name=" & quote & "x" & quote & ">a <b>b</b> <c>c]d</c></a>"
   TestAssert "emphasis around it", __Read("**a [b](x) c**") is "<b>a <a name=" & quote & "x" & quote & ">b</a></b><b> c</b>"
   TestAssert "no emphasis from within it to after it", __Read("[*a](x) b*") is "<a name=" & quote & "x" & quote & ">*a</a> b*"
   TestAssert "a picture", __Read("![a](b.png)") is "!<a name=" & quote & "b.png" & quote & ">a</a>"
   TestAssert "a picture in a link", __Read("[![a](b.png)](c.html) d") is "<a name=" & quote & "c.html" & quote & ">!a</a> d"
   put "[a] (b) [c] [ ] d [e][f]" into tText
   TestAssert "brackets that are no link", __Read(tText) is tText
   put "[a](b" into tText
   TestAssert "a link without an end", __Read(tText) is tText
end TestLinksAreReadWhole

on TestAnyTextIsAnAddress
   -- a linkText can be any text, and older engines wrote it as it is
   TestAssert "with a space", __Read("[a](page two)") is "<a name=" & quote & "page two" & quote & ">a</a>"
   TestAssert "with quotation marks", __Read("[a](card " & quote & "Main" & quote & ")") is "<a name=" & quote & "card &quot;Main&quot;" & quote & ">a</a>"
   TestAssert "with two words of a script", __Read("[a](say it (now)) b") is "<a name=" & quote & "say it (now)" & quote & ">a</a> b"
end TestAnyTextIsAnAddress

on TestEveryEscape
   -- each of these is itself after a backslash, and nothing else is
   local tSigns, tText
   put "!" & quote & "#$%&'()*+,-./:;<=>?@[\]^_`{|}~" into tSigns
   repeat for each char tChar in tSigns
      put "\" & tChar after tText
   end repeat
   set the markdownText of field "md" to "x" & tText
   TestAssert "every sign", field "md" is "x" & tSigns
   set the markdownText of field "md" to "\a \1 \ \" & numToCodepoint(233)
   TestAssert "a letter, a digit and a space", field "md" is "\a \1 \ \" & numToCodepoint(233)
end TestEveryEscape

on TestCodeOfSpaces
   TestAssert "code that is only spaces keeps them", __Read("a `   ` b") is "a <c>   </c> b"
   TestAssert "other code has one less at each end", __Read("a `  b  ` c") is "a <c> b </c> c"
end TestCodeOfSpaces

on TestLongLinesOfMarksAreReadInNoTime
   -- (each link without an end was read to the end of the line, and 80,000 of
   -- them took eight seconds)
   local tText, tNumber, tStart
   put 0 into tNumber
   repeat for each item tPiece in "[a](<b> " & quote & ",[a](b,[a](b(c),*a _b ,`a``b "
      add 1 to tNumber
      put empty into tText
      repeat 80000
         put tPiece after tText
      end repeat
      put the milliseconds into tStart
      set the markdownText of field "md" to tText
      TestAssert "line" && tNumber, the milliseconds - tStart < 3000
   end repeat
end TestLongLinesOfMarksAreReadInNoTime

--------------------------------------------------------------------------------
-- How a line is written: so that other programs read it as this one does

on TestSpacesAreOutsideOfStars
   -- ("**Only **text" is bold nowhere else)
   TestAssert "a space at the end", __Write("<b>Only </b>text") is "**Only** text"
   TestAssert "at the start", __Write("text<b> only</b>") is "text **only**"
   TestAssert "at both", __Write("a<i> b </i>c") is "a *b* c"
   TestAssert "nothing but spaces", __Write("a<b> </b>b") is "a b"
   TestAssert "between two styles", __Write("<b>a </b><i>b</i>") is "**a** *b*"
   TestAssert "in a link", __Write("<a name=" & quote & "x" & quote & "><b>a </b></a>b") is "[**a** ](x)b"
end TestSpacesAreOutsideOfStars

on TestStarsAreWrittenInPairs
   TestAssert "italic in bold", __Write("<b>a <i>b</i> c</b>") is "**a *b* c**" and __ComesBack()
   TestAssert "bold in italic", __Write("<i>a <b>b</b> c</i>") is "*a **b** c*" and __ComesBack()
   TestAssert "the same start", __Write("<b><i>a</i> b</b>") is "***a* b**"
   TestAssert "the same end", __Write("<b>a <i>b</i></b>") is "**a *b***" and __ComesBack()
   TestAssert "one that goes on when the other ends", __Write("<b>a <i>b</i></b> <i>c</i>") is "**a *b*** *c*" and __ComesBack()
   TestAssert "one that ends where the other starts", __Write("<b>a</b><i>b</i>") is "**a***b*" and __ComesBack()
   -- (between letters, one star in text that two started after an italic
   -- letter would end it, so all stars end there)
   TestAssert "three styles in a word", __Write("<i>a</i><b>b<i>c</i></b>") is "*a***b*****c***" and __ComesBack()
   TestAssert "a color makes no new stars", __Write("<b>a<font color=" & quote & "#FF0000" & quote & ">b</font>c</b>") is "**abc**"
end TestStarsAreWrittenInPairs

on TestHeadingsSayThatTheyAreBold
   local tHtml
   set the markdownText of field "md" to "# A `b` and *c*"
   TestAssert "code and italic text in a heading", line 1 of the markdownText of field "md" is "# A `b` and *c*"
   set the markdownText of field "md" to "##### A `b`"
   TestAssert "the fifth level is italic too", line 1 of the markdownText of field "md" is "##### A `b`"
   TestAssert "a hash sign at its end", __Write("<b><font size=" & quote & "34" & quote & ">The language C #</font></b>") is "# The language C \#"
   TestAssert "which is read back", __ComesBack()
   -- a heading is one from its first letter to its last
   put "<b><font size=" & quote & "34" & quote & ">A</font></b>" into tHtml
   TestAssert "a large letter at the start of a line", __Write(tHtml & "nd so on") is "**A**nd so on"
   TestAssert "one in the middle", __Write("See " & tHtml) is "See **A**"
   TestAssert "one alone", __Write(tHtml) is "# A"
end TestHeadingsSayThatTheyAreBold

on TestLinksAreWrittenWhole
   local tLink
   put "<a name=" & quote & "x" & quote & ">" into tLink
   TestAssert "one link for all of its styles", __Write(tLink & "a <b>b</b> c</a>") is "[a **b** c](x)" and __ComesBack()
   TestAssert "the stars around it", __Write("<b>a " & tLink & "b</a> c</b>") is "**a [b](x) c**" and __ComesBack()
   TestAssert "the stars in it", __Write("a " & tLink & "<b>b</b></a> c") is "a [**b**](x) c" and __ComesBack()
   TestAssert "code in it", __Write("a " & tLink & "<c>b</c></a> c") is "a [`b`](x) c" and __ComesBack()
   TestAssert "two beside each other", __Write(tLink & "a</a><a name=" & quote & "y" & quote & ">b</a>") is "[a](x)[b](y)" and __ComesBack()
end TestLinksAreWrittenWhole

on TestAddressesComeBack
   local tAddresses, tNumber
   put "page two" into tAddresses[1]
   put "card " & quote & "Main" & quote into tAddresses[2]
   put "a)b" into tAddresses[3]
   put "a(b" into tAddresses[4]
   put "<a>" into tAddresses[5]
   put "a\)b" into tAddresses[6]
   put "C:\dir\x" into tAddresses[7]
   put "two" & return & "lines" into tAddresses[8]
   put "http://a.b/c_(d)?e=f&amp;g=*h*" into tAddresses[9]
   put "a>" & quote & "b'" into tAddresses[10]
   repeat with tNumber = 1 to 10
      put "see this now" into field "md"
      set the textStyle of word 2 of field "md" to "link"
      set the linkText of word 2 of field "md" to tAddresses[tNumber]
      set the markdownText of field "md" to the markdownText of field "md"
      TestAssert "address" && tNumber, the linkText of word 2 of field "md" is tAddresses[tNumber] and field "md" is "see this now"
   end repeat
   put "see this now" into field "md"
   set the linkText of word 2 of field "md" to "page two"
   TestAssert "with angle brackets, as others need them", line 1 of the markdownText of field "md" is "see [this](<page two>) now"
   set the linkText of word 2 of field "md" to "http://a.b/c_(d)"
   TestAssert "and without where it goes without them", line 1 of the markdownText of field "md" is "see [this](http://a.b/c_(d)) now"
end TestAddressesComeBack

on TestStylesOfCode
   TestAssert "bold code", __Write("a <b><c>b</c></b> c") is "a **`b`** c" and __ComesBack()
   TestAssert "code in bold text", __Write("<b>a <c>b</c> c</b>") is "**a `b` c**" and __ComesBack()
   TestAssert "code in two colors is one", __Write("<c>a<font color=" & quote & "#FF0000" & quote & ">b</font></c>") is "`ab`"
   -- no stars can be between a letter and a backtick
   TestAssert "bold code beside a letter", __Write("a<b><c>b</c></b>c") is "a`b`c"
   TestAssert "code at the end of a bold word", __Write("<b>a<c>b</c></b> c") is "**a`b`** c" and __ComesBack()
   TestAssert "code between a bold letter and a plain one", __Write("<b>a<c>b</c></b>c") is "**a**`b`c"
end TestStylesOfCode

on TestLinesThatStartWithSpaces
   -- Four spaces, or a tab, make code of a line for every program: plain text
   -- is written as it is, as code shows a backslash. Anything else has some of
   -- them where they make no code
   local tCode
   TestAssert "plain text", __Write("    my_file * 2") is "    my_file * 2"
   set the markdownText of field "md" to "    my_file * 2"
   TestAssert "which is code then", field "md" is "my_file * 2" and the textFont of char 1 of field "md" is "Courier"
   TestAssert "after a tab", __Write("&#9;my_file") is tab & "my_file"
   TestAssert "three spaces are nothing special", __Write("   my_file") is "   my\_file"
   TestAssert "bold text", __Write("<b>    a</b>") is "**    a**" and __ComesBack()
   TestAssert "with plain spaces before it", __Write("    <b>a</b>") is "   ** a**"
   TestAssert "italic text", __Write("<i>    a</i>") is " *   a*"
   set the markdownText of field "md" to " *   a*"
   TestAssert "which is italic, and no item of a list", __Short(the htmlText of field "md") is " <i>   a</i>"
   TestAssert "code", __Write("<c>    a</c>") is "`    a`" and __ComesBack()
   TestAssert "a link", __Write("    <a name=" & quote & "x" & quote & ">a</a>") is "   [ a](x)"
   -- the item of a list is not at the start of a line
   set the markdownText of field "md" to "- a"
   put "    b_c" into field "md"
   set the listStyle of line 1 of field "md" to "disc"
   TestAssert "the item of a list", line 1 of the markdownText of field "md" is "-     b\_c"
end TestLinesThatStartWithSpaces

on TestMarksAlone
   -- a mark with nothing after it is an empty heading or an empty item
   local tNumber
   put 0 into tNumber
   repeat for each item tMark in "#,##,-,+,1.,0."
      add 1 to tNumber
      put tMark into field "md"
      TestAssert "escaped, mark" && tNumber, line 1 of the markdownText of field "md" is not tMark
      TestAssert "and back, mark" && tNumber, __ComesBack() and field "md" is tMark
   end repeat
   put "-" & tab & "a" into field "md"
   TestAssert "a mark before a tab", line 1 of the markdownText of field "md" is "\-" & tab & "a"
   put "-a" & return & "#a" & return & "1.5" & return & "####### a" into field "md"
   TestAssert "what is no mark", the markdownText of field "md" is "-a" & return & return & "#a" & return & return & "1.5" & return & return & "####### a" & return
end TestMarksAlone

on TestWhatTheFieldCannotShowGoesBack
   -- a list in a list, a heading in a quote, and a picture are shown as text,
   -- and are again what they were in the field's Markdown
   local tNumber
   put 0 into tNumber
   repeat for each line tLine in "  - one in a list" & return & "> # in a quote" & return & "> - in a quote" & return & "- # in a list" & return & "See ![a picture](b.png) here"
      add 1 to tNumber
      set the markdownText of field "md" to tLine
      TestAssert "the same, line" && tNumber, line 1 of the markdownText of field "md" is tLine
   end repeat
end TestWhatTheFieldCannotShowGoesBack
