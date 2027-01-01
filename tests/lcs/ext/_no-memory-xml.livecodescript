script "NoMemoryXML"
-- The stack that revxml-edges.livecodescript starts in an engine that can have little memory. Its
-- argument is the external's file. It asks for a text of 32 megabytes from a document in several
-- ways, once when there is not enough memory and once when there is: a line for each goes into the
-- file that OXT_NO_MEMORY_LOG names.
local sLog, sFill, sPiece, sText, sTree, sAttributeTree, sStylesheet

on startUp
   local tArguments, tStep
   put $OXT_NO_MEMORY_LOG into sLog
   set the errorMode to "stderr"
   _log "started"
   put numToByte(65) into sPiece
   repeat until the number of bytes of sPiece is 16777216
      put sPiece after sPiece
   end repeat
   put sPiece & sPiece into sText

   put the commandArguments into tArguments
   set the externals of the templateStack to tArguments[the number of elements of tArguments]
   create stack "Asks"
   start using stack "Asks"
   set the defaultStack to "Asks"
   put revXMLCreateTree("<a>" & sText & "</a>", false, true, false) into sTree
   put revXMLCreateTree("<r><a b='" & sText & "'/></r>", false, true, false) into sAttributeTree
   put xsltLoadStylesheet(revXMLCreateTree("<xsl:stylesheet version='1.0'" && \
         "xmlns:xsl='http://www.w3.org/1999/XSL/Transform'><xsl:output method='text'/>" & \
         "</xsl:stylesheet>", false, true, false)) into sStylesheet
   repeat for each item tStep in "document,node,contents,attribute,attributes,values,query,stylesheet"
      _tryStep tStep
   end repeat
   _log "done"
   quit 0
end startUp

private command _tryStep pStep
   local tGot, tTold, tWorks
   _takeMemory
   try
      put _ask(pStep) into tGot
   catch tGot
      put "an error:" && line 1 of tGot into tGot
   end try
   put empty into sFill
   put "got" && char 1 to 20 of tGot into tTold
   if tGot is "xmlerr, out of memory" or tGot begins with "an error: 1," then put "told" into tTold

   -- and with memory it works
   put _ask(pStep) into tGot
   put "fails" into tWorks
   if the length of tGot is the length of sText and tGot is sText then put "works" into tWorks
   _log pStep & ":" && tTold && tWorks
end _tryStep

-- The text that the document has, without what stands around it. (An error is as it is.)
private function _ask pStep
   local tText
   switch pStep
      case "document"
         put revXMLText(sTree) into tText
         break
      case "node"
         put revXMLText(sTree, "/a") into tText
         break
      case "contents"
         return revXMLNodeContents(sTree, "/a")
      case "attribute"
         return revXMLAttribute(sAttributeTree, "/r/a", "b")
      case "attributes"
         put revXMLAttributes(sAttributeTree, "/r/a", ">", "<") into tText
         break
      case "values"
         return revXMLAttributeValues(sAttributeTree, "/r", "a", "b", "|", -1)
      case "query"
         return revXMLDataFromXPathQuery(sTree, "/a", empty, empty)
      case "stylesheet"
         return xsltApplyStylesheet(sTree, sStylesheet)
   end switch
   if tText begins with "xmlerr" or tText is empty then return tText
   if pStep is "attributes" then return char 3 to -1 of tText
   return char offset("<a>", tText) + 3 to offset("</a>", tText) - 1 of tText
end _ask

-- Nearly all the memory there is
private command _takeMemory
   local tSize, tCount, tError
   put empty into sFill
   repeat for each item tSize in "16777216,4194304,1048576,262144"
      try
         repeat forever
            add 1 to tCount
            put byte 1 to tSize of sPiece into sFill[tCount]
         end repeat
      catch tError
      end try
   end repeat
end _takeMemory

private command _log pLine
   open file sLog for append
   write pLine & return to file sLog
   close file sLog
end _log
