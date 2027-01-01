script "CoreServerRequests"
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
What a page of the server engine gets from a request, and what the visitor sees when its script
ends with an error. Each test writes a page, asks the server engine beside this one for it as a web
server does (CGI: the request is in the environment, and what the browser sent is the standard
input) and reads the answer.
*/

local sFolder, sServer

on TestSetup
   TestSkipIfNot "platform", "Linux"
   TestSkipIfNot "shell"
   local tAddress
   put the address into tAddress
   -- The address is <host>:<engine path>
   set the itemDelimiter to ":"
   delete item 1 of tAddress
   set the itemDelimiter to slash
   put "server-community" into item -1 of tAddress
   if there is not a file tAddress then
      throw "SKIP there is no server engine beside this one"
   end if
   put tAddress into sServer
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

-- The answer to a request for a page with the script pScript: its "text" without the headers, and
-- what the engine wrote to the "log". pRequest has what the web server puts into the environment,
-- and the "body" of the request.
private function AnswerOf pScript, pRequest
   local tCommand, tKey, tOut, tAnswer
   put "<?lc" & return & pScript & return & "?>" into url ("binfile:" & sFolder & "/page.lc")
   put pRequest["body"] into url ("binfile:" & sFolder & "/body")
   put "GET" into pRequest["REQUEST_METHOD"]
   if pRequest["body"] is not empty then
      put "POST" into pRequest["REQUEST_METHOD"]
      put the number of bytes of pRequest["body"] into pRequest["CONTENT_LENGTH"]
   end if
   delete variable pRequest["body"]
   put "CGI/1.1" into pRequest["GATEWAY_INTERFACE"]
   put "127.0.0.1" into pRequest["REMOTE_ADDR"]
   put sFolder into pRequest["DOCUMENT_ROOT"]
   put sFolder & "/page.lc" into pRequest["PATH_TRANSLATED"]
   repeat for each key tKey in pRequest
      put tKey & "=" & Quoted(pRequest[tKey]) & space after tCommand
   end repeat
   get shell("env" && tCommand && Quoted(sServer) && "<" && Quoted(sFolder & "/body") && ">" && Quoted(sFolder & "/out") \
         && "2>" && Quoted(sFolder & "/log"))
   put url ("binfile:" & sFolder & "/out") into tOut
   put char offset(return & return, tOut) + 2 to -1 of tOut into tAnswer["text"]
   put url ("binfile:" & sFolder & "/log") into tAnswer["log"]
   return tAnswer
end AnswerOf

-- A script that puts each name and value of pVariable, in the order of the names
private function FieldsOf pVariable
   return "put the keys of" && pVariable && "into tKeys" & return & \
         "sort lines of tKeys" & return & \
         "repeat for each line tKey in tKeys" & return & \
         "put tKey & quote &" && pVariable & "[tKey] & slash" & return & \
         "end repeat" & return & \
         "put the number of elements of" && pVariable
end FieldsOf

private command CheckFields pWhat, pVariable, pRequest, pExpected
   local tAnswer
   put AnswerOf(FieldsOf(pVariable), pRequest) into tAnswer
   replace quote with "=" in tAnswer["text"]
   TestAssertIs pWhat, tAnswer["text"], pExpected
end CheckFields

-- A name without "=" is a field with no value, and the next one is another
on TestServerNamesWithoutAValue
   local tRequest
   put "print&page=2&last" into tRequest["QUERY_STRING"]
   CheckFields "a query", "$_GET", tRequest, "last=/page=2/print=/3"
   put "a=1&&b=2&" into tRequest["QUERY_STRING"]
   CheckFields "nothing between two fields", "$_GET", tRequest, "a=1/b=2/2"
   put "a=1=2&b==" into tRequest["QUERY_STRING"]
   CheckFields "a value with =", "$_GET", tRequest, "a=1=2/b==/2"

   put "application/x-www-form-urlencoded" into tRequest["CONTENT_TYPE"]
   put "print&page=2&last" into tRequest["body"]
   CheckFields "a form", "$_POST", tRequest, "last=/page=2/print=/3"
   delete variable tRequest["body"]

   put "seen; a=b;c=d; " into tRequest["HTTP_COOKIE"]
   CheckFields "cookies", "$_COOKIE", tRequest, "a=b/c=d/seen=/3"
end TestServerNamesWithoutAValue

-- Before its first part a form can have a text for programs that do not know of parts
on TestServerTextBeforeTheFirstPart
   local tRequest, tPart, tLine, tText
   put numToByte(13) & numToByte(10) into tLine
   put "multipart/form-data; boundary=XX" into tRequest["CONTENT_TYPE"]
   put "--XX" & tLine & "Content-Disposition: form-data; name=" & quote & "a" & quote & tLine & tLine & "one" & tLine & \
         "--XX" & tLine & "Content-Disposition: form-data; name=" & quote & "b" & quote & tLine & tLine & "two" & tLine & "--XX--" & tLine into tPart
   put tPart into tRequest["body"]
   CheckFields "without one", "$_POST", tRequest, "a=one/b=two/2"
   put tLine & tPart into tRequest["body"]
   CheckFields "an empty line", "$_POST", tRequest, "a=one/b=two/2"
   put "This has parts." & tLine & tPart into tRequest["body"]
   CheckFields "a line", "$_POST", tRequest, "a=one/b=two/2"
   -- (the parts are read by blocks of 4096)
   repeat 1000 times
      put "- -- --X" & tLine after tText
   end repeat
   put tText & tPart into tRequest["body"]
   CheckFields "many lines that begin as the boundary does", "$_POST", tRequest, "a=one/b=two/2"
   put "no line of its own" & tPart into tRequest["body"]
   CheckFields "a boundary that is not at the beginning of a line", "$_POST", tRequest, "0"
end TestServerTextBeforeTheFirstPart

-- A text that a script throws is on the page, as the engine's own errors are, and in the log
on TestServerThrownText
   local tAnswer, tPage
   put "put" && quote & "before" & quote & " & return" & return & "throw" && quote & "no <b> & more" & quote into tPage
   put AnswerOf(tPage) into tAnswer
   TestAssertIs "the page", tAnswer["text"], "before" & return & "<pre>" & return & "no &lt;b&gt; &amp; more" & return & "</pre>" & return
   TestAssertIs "the log", tAnswer["log"], "ERROR:" & return & "no <b> & more" & return & "FILES:" & return & sFolder & "/page.lc" & return

   put AnswerOf("set the errorMode to" && quote & "stderr" & quote & return & tPage) into tAnswer
   TestAssertIs "the page when errors are for the log", tAnswer["text"], "before" & return
   TestAssertIs "the log then", tAnswer["log"], "ERROR:" & return & "no <b> & more" & return & "FILES:" & return & sFolder & "/page.lc" & return

   put AnswerOf("set the errorMode to" && quote & "quiet" & quote & return & tPage) into tAnswer
   TestAssertIs "the page when errors are for nobody", tAnswer["text"], "before" & return
   TestAssertIs "the log then too", tAnswer["log"], empty

   -- (a positive number is one of the engine's own errors)
   put AnswerOf("throw -5") into tAnswer
   TestAssertIs "a negative number", tAnswer["text"], "<pre>" & return & "-5" & return & "</pre>" & return
end TestServerThrownText

-- The page goes on after an error: its "<pre>" has an end
on TestServerErrorsEndTheirPart
   local tAnswer
   put AnswerOf("put 1 +") into tAnswer
   TestAssert "a script that is none", tAnswer["text"] begins with "<pre>" & return & "file &quot;" & sFolder & "/page.lc&quot;" & return & "  row 2, "
   TestAssert "its end", tAnswer["text"] ends with return & "</pre>" & return
   TestAssertIs "and not in the log", tAnswer["log"], empty
   put AnswerOf("put 1 +" && quote & "x" & quote) into tAnswer
   TestAssert "an error", tAnswer["text"] begins with "<pre>" & return & "file &quot;" & sFolder & "/page.lc&quot;" & return & "  row 2, "
   TestAssert "the end of that", tAnswer["text"] ends with return & "</pre>" & return
end TestServerErrorsEndTheirPart
