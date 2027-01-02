script "TestRevXMLEdges"
/*
Copyright (C) 2027 OXT-Beyond contributors.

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

on TestSetup
   TestSkipIfNot "external", "revxml"
   TestLoadExternal "revxml"
end TestSetup

on TestTearDown
   revXMLDeleteAllTrees
end TestTearDown

-- A namespace is listed after the attributes, and lost as many characters
-- as the line delimiter had more than one: "urn:" for "urn:x" with CRLF.
on TestAttributesAndALongLineDelimiter
   local tDelimiter, tTree, tOnly
   put revXMLCreateTree("<a xmlns='urn:x' k='v'/>", false, true, false) into tTree
   put revXMLCreateTree("<a xmlns='urn:x'/>", false, true, false) into tOnly
   repeat for each item tDelimiter in "-,--,-----,----------------------------------------"
      TestAssertIs "an attribute and a namespace, with" && tDelimiter, \
            revXMLAttributes(tTree, "/a", "=", tDelimiter), "k=v" & tDelimiter & "xmlns=urn:x"
      TestAssertIs "a namespace alone, with" && tDelimiter, \
            revXMLAttributes(tOnly, "/a", "=", tDelimiter), "xmlns=urn:x"
   end repeat
   TestAssertIs "no line delimiter", revXMLAttributes(tTree, "/a", "=", empty), "k=vxmlns=urn:x"
   TestAssertIs "CRLF", revXMLAttributes(tTree, "/a", comma, numToChar(13) & numToChar(10)), \
         "k,v" & numToChar(13) & numToChar(10) & "xmlns,urn:x"
end TestAttributesAndALongLineDelimiter

-- "~name" where no user has that name is a file that isn't there.
on TestAPathOfAUserThereIsNoneOf
   local tPath, tResult
   put "~no-user-has-this-name/doc.xml" into tPath
   put revXMLCreateTreeFromFile(tPath, false, true, false) into tResult
   TestAssertIs "a tree from such a file", line 1 of tResult, "xmlerr, can't parse xml"
   put xsltLoadStylesheetFromFile(tPath) into tResult
   TestAssertIs "a stylesheet from such a file", char 1 to 6 of tResult, "xmlerr"
   put revXMLCreateTree("<a/>", false, true, false) into tResult
   TestAssertIs "such a stylesheet applied", char 1 to 6 of xsltApplyStylesheetFile(tResult, tPath), "xmlerr"
end TestAPathOfAUserThereIsNoneOf

-- A list of values that are all empty, without a delimiter, is empty.
on TestAListOfNothing
   local tTree
   put revXMLCreateTree("<a><b/><b/></a>", false, true, false) into tTree
   TestAssertIs "no attribute, no delimiter", revXMLAttributeValues(tTree, "/a", "b", "none", empty, -1), empty
   TestAssertIs "no attribute", revXMLAttributeValues(tTree, "/a", "b", "none", comma, -1), comma
end TestAListOfNothing

private function _TextOf pTree
   return replaceText(revXMLText(pTree, "/", false), "<\?[^>]*\?>|\n", empty)
end _TextOf

-- "Replace the text only" left the node's last child pointing at the text it
-- had taken out, and what was added after it was lost.
on TestReplacingTheTextOnly
   local tTree, tXML, tMiddle
   repeat for each line tXML in "<a>old</a>" & return & "<a><b/>old</a>" & return & "<a/>" & return & "<a>old<b/>old</a>"
      put empty into tMiddle
      if tXML contains "<b/>" then
         put "<b/>" into tMiddle
      end if
      put revXMLCreateTree(tXML, false, true, false) into tTree
      revXMLPutIntoNode tTree, "/a", "new & <text>", true
      TestAssertIs "the text of" && tXML, revXMLNodeContents(tTree, "/a"), "new & <text>"
      revXMLAddNode tTree, "/a", "c", "added"
      TestAssertIs "a node added to" && tXML, _TextOf(tTree), \
            "<a>new &amp; &lt;text&gt;" & tMiddle & "<c>added</c></a>"
      revXMLPutIntoNode tTree, "/a", empty, true
      TestAssertIs "no text in" && tXML, _TextOf(tTree), \
            "<a>" & tMiddle & "<c>added</c></a>"
   end repeat
end TestReplacingTheTextOnly

-- A text that comes next to another becomes a part of it, and the command
-- answers where it is then.
on TestMovingText
   local tTree, tOther
   put revXMLCreateTree("<a><b>one</b><c>two</c></a>", false, true, false) into tTree
   revXMLMoveNode tTree, "/a/c/[1]", "/a/b"
   TestAssertIs "the path of a text added to a text", the result, "/a/b"
   TestAssertIs "the two texts", _TextOf(tTree), "<a><b>onetwo</b><c/></a>"
   revXMLCopyNode tTree, "/a/b/[1]", "/a/b"
   TestAssertIs "a text copied to itself", _TextOf(tTree), "<a><b>onetwoonetwo</b><c/></a>"
   put revXMLCreateTree("<z>three</z>", false, true, false) into tOther
   revXMLCopyRemoteNode tOther, "/z/[1]", tTree, "/a/b"
   TestAssertIs "the path of a text from another tree", the result, "/a/b"
   TestAssertIs "a text from another tree", _TextOf(tTree), "<a><b>onetwoonetwothree</b><c/></a>"
   revXMLMoveNode tTree, "/a/c", "/a/b/[1]"
   TestAssertIs "a text can't hold an element", char 1 to 6 of the result, "xmlerr"
   TestAssertIs "the element is still there", _TextOf(tTree), "<a><b>onetwoonetwothree</b><c/></a>"
end TestMovingText

-- A node keeps its namespace after the node that declared it is gone.
on TestANamespaceDeclaredElsewhere
   local tTree, tBefore
   put revXMLCreateTreeWithNamespaces("<a><b xmlns:p='urn:p'><p:c p:k='v'>t</p:c></b><d/></a>", false, true, false) into tTree
   put revXMLCreateTree("<a><b xmlns:p='urn:p'><p:c p:k='v'>t</p:c></b><d/></a>", false, true, false) into tTree
   revXMLMoveNode tTree, "/a/b/c", "/a/d"
   put _TextOf(tTree) into tBefore
   TestAssertIs "moved", tBefore, "<a><b xmlns:p=" & quote & "urn:p" & quote & "/><d><p:c p:k=" & quote & "v" & quote & ">t</p:c></d></a>"
   revXMLDeleteNode tTree, "/a/b"
   TestAssertIs "the other one deleted", _TextOf(tTree), "<a><d><p:c p:k=" & quote & "v" & quote & ">t</p:c></d></a>"
   put revXMLCreateTree("<a xmlns='urn:a'><b><c/></b></a>", false, true, false) into tTree
   revXMLRemoveAttribute tTree, "/a", "xmlns"
   TestAssertIs "a namespace removed", _TextOf(tTree), "<a><b><c/></b></a>"
   TestAssertIs "the path below", revXMLFirstChild(tTree, "/a/b"), "/a/b/c"
end TestANamespaceDeclaredElsewhere

-- Paths were cut off after 499 characters.
on TestThePathOfALongName
   local tName, tTree
   repeat 1000 times
      put "n" after tName
   end repeat
   put revXMLCreateTree("<a><" & tName & "><b/><b/></" & tName & "></a>", false, true, false) into tTree
   TestAssertIs "the path of a long name", revXMLFirstChild(tTree, "/a"), "/a/" & tName
   TestAssertIs "a path below it", revXMLFirstChild(tTree, "/a/" & tName), "/a/" & tName & "/b[1]"
end TestThePathOfALongName

-- An expression that is none has an answer too.
on TestAnXPathThatIsNone
   local tTree, tPath
   put revXMLCreateTree("<a k='v'><b/></a>", false, true, false) into tTree
   repeat for each item tPath in "///[,//b[,),nosuch(),$v"
      TestAssertIs "the paths of" && tPath, revXMLEvaluateXPath(tTree, tPath), "xmlerr, can't resolve xpath"
      TestAssertIs "the data of" && tPath, revXMLDataFromXPathQuery(tTree, tPath), "xmlerr, can't resolve xpath"
   end repeat
   TestAssertIs "one that is", revXMLEvaluateXPath(tTree, "//b"), "/a/b" & return
end TestAnXPathThatIsNone

-- The text of a document in UTF-16 ended at its first zero byte: three bytes of
-- it were left. So did what a stylesheet makes when it asks for UTF-16.
on TestTextsInUTF16
   local tXML, tEncoding, tPath, tTree, tStylesheet
   put the tempName into tPath
   repeat for each item tEncoding in "UTF-16LE,UTF-16BE"
      put "<?xml version='1.0' encoding='UTF-16'?><a b='1'>text<c/></a>" into tXML
      put textEncode(numToCodepoint(0xFEFF) & tXML, tEncoding) into url ("binfile:" & tPath)
      put revXMLCreateTreeFromFile(tPath, false, true, false) into tTree
      TestAssertIs "a document in" && tEncoding, revXMLNodeContents(tTree, "/a/c"), empty
      TestAssertIs "its text", _WithoutDeclaration(revXMLText(tTree, , false)), "<a b=`1`>text<c/></a>"
      TestAssert "its text says that it is in UTF-8", revXMLText(tTree, , false) contains "UTF-8"
      TestAssertIs "the text of its node", revXMLText(tTree, "/a", false), \
            replaceText("<a b=`1`>text<c/></a>", "`", quote)
   end repeat
   delete file tPath

   -- a text that was read from such a file still says so
   put revXMLCreateTree("<?xml version='1.0' encoding='UTF-16'?><a b='1'>text<c/></a>", false, true, false) into tTree
   TestAssertIs "a text that says that it is in UTF-16", _WithoutDeclaration(revXMLText(tTree, , false)), "<a b=`1`>text<c/></a>"

   repeat for each item tEncoding in "UTF-16,UTF-8"
      put "<xsl:stylesheet version='1.0' xmlns:xsl='http://www.w3.org/1999/XSL/Transform'>" & \
            "<xsl:output encoding='" & tEncoding & "'/>" & \
            "<xsl:template match='/'><made><xsl:value-of select='/a'/></made></xsl:template>" & \
            "</xsl:stylesheet>" into tXML
      put xsltLoadStylesheet(revXMLCreateTree(tXML, false, true, false)) into tStylesheet
      TestAssertIs "what a stylesheet makes in" && tEncoding, \
            _WithoutDeclaration(xsltApplyStylesheet(tTree, tStylesheet)), "<made>text</made>"
      TestAssertIs "and once more", \
            _WithoutDeclaration(xsltApplyStylesheet(tTree, tStylesheet)), "<made>text</made>"
      put tXML into url ("binfile:" & tPath)
      TestAssertIs "what one from a file makes in" && tEncoding, \
            _WithoutDeclaration(xsltApplyStylesheetFile(tTree, tPath)), "<made>text</made>"
      delete file tPath
   end repeat
end TestTextsInUTF16

private function _WithoutDeclaration pText
   replace quote with "`" in pText
   return replaceText(pText, "<\?[^>]*\?>|\n", empty)
end _WithoutDeclaration

-- A text that there is no memory for was an empty one, or had a part less, and a
-- script could write that over a file. It is an error. With memory the same works.
on TestTextsWithoutMemory
   TestSkipIfNot "platform", "Linux"
   TestSkipIfNot "shell"
   if the environment is "server" then
      throw "SKIP test runs a stack with -ui, which the server engine does not"
   end if
   local tEngine, tExternal, tStack, tLog, tText, tStep, tLine
   put the externals of stack "revxml External" into tExternal
   set the itemDelimiter to slash
   put the effective filename of me into tStack
   put "_no-memory-xml.livecodescript" into item -1 of tStack
   set the itemDelimiter to ":"
   -- The address is <host>:<engine path>
   put item 2 to -1 of the address into tEngine
   put the tempName into tLog
   get shell(format("ulimit -v 700000; OXT_NO_MEMORY_LOG=\"%s\" \"%s\" -ui \"%s\" \"%s\" 2>&1", \
         tLog, tEngine, tStack, tExternal))
   put url ("file:" & tLog) into tText
   if tText is empty then
      TestSkip "XML without memory", "the engine does not start with 700 MB of address space"
      exit TestTextsWithoutMemory
   end if
   delete file tLog
   repeat for each word tStep in "document node contents attribute attributes values query stylesheet"
      filter lines of tText with (tStep & ":*") into tLine
      TestAssertIs tStep, tLine, tStep & ": told works"
   end repeat
   TestAssertIs "the end", the last line of tText, "done"
end TestTextsWithoutMemory
