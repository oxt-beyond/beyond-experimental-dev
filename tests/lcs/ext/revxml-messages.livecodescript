script "TestRevXMLMessages"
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

-- The messages that revXMLCreateTree sends to the current card of the
-- topStack while it parses, with names, attributes and text of every length.

global gXMLMessages

on TestSetup
   TestSkipIfNot "external", "revxml"
   TestLoadExternal "revxml"
end TestSetup

on TestTearDown
   revXMLDeleteAllTrees
   delete global gXMLMessages
end TestTearDown

-- The result of revXMLCreateTree for pXML ("tree" for the number of a tree,
-- which pWithTree asks for) and, below it, what the card was told
private function _MessagesOf pXML, pWithTree
   local tStack, tResult
   put empty into gXMLMessages
   create invisible stack "TestRevXMLMessagesStack"
   put it into tStack
   set the script of card 1 of tStack to \
         "global gXMLMessages" & return & \
         "on revXMLStartTree" & return & "put " & quote & "start" & quote & " & return after gXMLMessages" & return & "end revXMLStartTree" & return & \
         "on revStartXMLNode pName, pAttributes" & return & "put pName & " & quote & "|" & quote & " & pAttributes & return after gXMLMessages" & return & "end revStartXMLNode" & return & \
         "on revEndXMLNode pName" & return & "put " & quote & "/" & quote & " & pName & return after gXMLMessages" & return & "end revEndXMLNode" & return & \
         "on revStartXMLData pData" & return & "put pData & return after gXMLMessages" & return & "end revStartXMLData" & return & \
         "on revXMLEndTree" & return & "put " & quote & "end" & quote & " after gXMLMessages" & return & "end revXMLEndTree"
   go tStack
   put revXMLCreateTree(pXML, pWithTree is not true, pWithTree is true, true) into tResult
   delete stack "TestRevXMLMessagesStack"
   if pWithTree is true and tResult is an integer and tResult > 0 then
      put "tree" into tResult
   end if
   return tResult & return & gXMLMessages
end _MessagesOf

private function _Repeated pString, pCount
   local tResult
   repeat pCount times
      put pString after tResult
   end repeat
   return tResult
end _Repeated

on TestTheMessages
   TestAssertIs "names, attributes and text", \
         _MessagesOf("<a x='1' y='2 3'>text<b/></a>"), \
         "0" & return & "start" & return & "a|x,1" & return & "y,2 3" & return & \
         "text" & return & "b|" & return & "/b" & return & "/a" & return & "end"

   TestAssertIs "the messages of a document that is kept as a tree", \
         _MessagesOf("<a x='1' y='two'><b>text</b><c/></a>", true), \
         "tree" & return & "start" & return & "a|x,1" & return & "y,two" & return & \
         "b|" & return & "text" & return & "/b" & return & "c|" & return & "/c" & return & \
         "/a" & return & "end"
end TestTheMessages

on TestMessagesOfLongNames
   local tLength, tName
   repeat for each item tLength in "1,10,100,140,141,142,200,256,500,1000,20000,70000"
      put _Repeated("n", tLength) into tName
      TestAssertIs "an element with a name of" && tLength && "letters", \
            _MessagesOf("<" & tName && tName & "='v'>t</" & tName & ">"), \
            "0" & return & "start" & return & tName & "|" & tName & ",v" & return & \
            "t" & return & "/" & tName & return & "end"
      TestAssertIs "an element in a tree with a name of" && tLength && "letters", \
            _MessagesOf("<a><" & tName & "/></a>", true), \
            "tree" & return & "start" & return & "a|" & return & tName & "|" & return & \
            "/" & tName & return & "/a" & return & "end"
   end repeat
end TestMessagesOfLongNames
