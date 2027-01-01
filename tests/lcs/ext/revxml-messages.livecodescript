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

-- With "true" as its last parameter, revXMLCreateTree sends a message to the
-- card in front for everything that it comes to in a document.

on TestSetup
   TestSkipIfNot "external", "revxml"
   TestLoadExternal "revxml"

   create invisible stack "RevXMLMessages"
   set the script of card 1 of stack "RevXMLMessages" to \
         "on revXMLStartTree" & return & \
         "get _Said(" & quote & "tree" & quote & ")" & return & \
         "end revXMLStartTree" & return & \
         "on revStartXMLNode pName, pAttributes" & return & \
         "get _Said(" & quote & "start" & quote & ", pName, pAttributes)" & return & \
         "end revStartXMLNode" & return & \
         "on revStartXMLData pData" & return & \
         "get _Said(" & quote & "data" & quote & ", pData)" & return & \
         "end revStartXMLData" & return & \
         "on revEndXMLNode pName" & return & \
         "get _Said(" & quote & "end" & quote & ", pName)" & return & \
         "end revEndXMLNode" & return & \
         "on revXMLEndTree" & return & \
         "get _Said(" & quote & "done" & quote & ")" & return & \
         "end revXMLEndTree" & return & \
         "private function _Said" & return & \
         "repeat with i = 1 to the paramCount" & return & \
         "put " & quote & "[" & quote & " & param(i) & " & quote & "]" & quote & \
         " after tLine" & return & \
         "end repeat" & return & \
         "put the uSaid of me into tSaid" & return & \
         "put tLine & return after tSaid" & return & \
         "set the uSaid of me to tSaid" & return & \
         "end _Said"
   go invisible stack "RevXMLMessages"
end TestSetup

on TestTearDown
   delete stack "RevXMLMessages"
   revXMLDeleteAllTrees
end TestTearDown

-- What the card was told about a document
private function _Messages pXML
   local tTree, tSaid
   set the uSaid of card 1 of stack "RevXMLMessages" to empty
   put revXMLCreateTree(pXML, false, true, true) into tTree
   TestAssert "the document is read", tTree is an integer
   put the uSaid of card 1 of stack "RevXMLMessages" into tSaid
   return tSaid
end _Messages

on TestEverythingIsSaid
   TestDiagnostic the topStack
   TestAssertIs "a document's messages", \
         _Messages("<a x='1' y='two'><b>text</b><c/></a>"), \
         "[tree]" & return & "[start][a][x,1" & return & "y,two]" & return & \
         "[start][b][]" & return & "[data][text]" & return & "[end][b]" & return & \
         "[start][c][]" & return & "[end][c]" & return & "[end][a]" & return & \
         "[done]" & return
end TestEverythingIsSaid

-- (libxml2 has room for names of 50000 characters)
on TestLongNames
   local tName, tLength
   repeat for each item tLength in "100,140,141,142,200,256,1000,20000"
      put empty into tName
      repeat tLength times
         put "n" after tName
      end repeat
      TestAssertIs "a name of" && tLength && "characters", \
            _Messages("<a><" & tName & "/></a>"), \
            "[tree]" & return & "[start][a][]" & return & \
            "[start][" & tName & "][]" & return & "[end][" & tName & "]" & return & \
            "[end][a]" & return & "[done]" & return
   end repeat
end TestLongNames
