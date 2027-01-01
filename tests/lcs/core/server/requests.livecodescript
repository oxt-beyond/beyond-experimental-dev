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

-- The answer to a request for a page with the script pScript: its "headers", its "text", and what the
-- engine wrote to the "log". pRequest has what the web server puts into the environment,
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
   put char 1 to offset(return & return, tOut) of tOut into tAnswer["headers"]
   put char offset(return & return, tOut) + 2 to -1 of tOut into tAnswer["text"]
   put url ("binfile:" & sFolder & "/log") into tAnswer["log"]
   return tAnswer
end AnswerOf

private function TextOf pScript, pRequest
   local tAnswer
   put AnswerOf(pScript, pRequest) into tAnswer
   return tAnswer["text"]
end TextOf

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
   local tText
   put TextOf(FieldsOf(pVariable), pRequest) into tText
   replace quote with "=" in tText
   TestAssertIs pWhat, tText, pExpected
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

-- A form of several parts as a browser sends it. Each element of pParts has the lines of the header of
-- a part, an empty line, and its text.
private function FormOf pParts
   local tForm, tPart, tText
   repeat with tPart = 1 to the number of elements of pParts
      put pParts[tPart] into tText
      replace return with numToByte(13) & numToByte(10) in tText
      replace "'" with quote in tText
      put "--XX" & numToByte(13) & numToByte(10) & tText & numToByte(13) & numToByte(10) after tForm
   end repeat
   return tForm & "--XX--" & numToByte(13) & numToByte(10)
end FormOf

-- Each file of a form, with its text, and the field "a"
private function FilesAndA pRequest
   local tScript, tPart
   put "repeat for each key tKey in $_FILES" & return & "put tKey & slash" & return into tScript
   repeat for each item tPart in "name,type,size,error"
      put "put $_FILES[tKey][" & quote & tPart & quote & "] & slash" & return after tScript
   end repeat
   put "put url (" & quote & "binfile:" & quote & " & $_FILES[tKey][" & quote & "filename" & quote & "]) & slash" & return & \
         "end repeat" & return & "put $_POST[" & quote & "a" & quote & "]" after tScript
   return TextOf(tScript, pRequest)
end FilesAndA

-- A file need not say what its type is, and programs that are no browser often do not. One without a
-- name is passed over, as a field without one is.
on TestServerFilesWithoutATypeOrAName
   local tRequest, tParts
   put "multipart/form-data; boundary=XX" into tRequest["CONTENT_TYPE"]
   put "Content-Disposition: form-data; name='a'" & return & return & "one" into tParts[1]
   put "Content-Disposition: form-data; name='f'; filename='x.txt'" & return & "Content-Type: text/plain" & return & return & "text" into tParts[2]
   put FormOf(tParts) into tRequest["body"]
   TestAssertIs "a file with a type", FilesAndA(tRequest), "f/x.txt/text/plain/4//text/one"
   put "Content-Disposition: form-data; name='f'; filename='x.txt'" & return & return & "text" into tParts[2]
   put FormOf(tParts) into tRequest["body"]
   TestAssertIs "one without", FilesAndA(tRequest), "f/x.txt//4//text/one"
   put "Content-Disposition: form-data; filename='y.txt'" & return & return & "no name" into tParts[3]
   put "Content-Disposition: form-data" & return & return & "no name either" into tParts[4]
   put FormOf(tParts) into tRequest["body"]
   TestAssertIs "parts without a name", FilesAndA(tRequest), "f/x.txt//4//text/one"

   -- (there is no folder for the files then, so there is no file either)
   put "Content-Disposition: form-data; name='f'; filename='x.txt'" & return & return & "text" into tParts[3]
   delete variable tParts[4]
   put FormOf(tParts) into tRequest["body"]
   put sFolder & "/none" into tRequest["TMPDIR"]
   TestAssertIs "no folder for two files", FilesAndA(tRequest), "f/x.txt//0/no upload folder//one"
end TestServerFilesWithoutATypeOrAName

-- What the header of a part says behind its name can have mistakes
on TestServerHeadersOfParts
   local tRequest, tParts
   put "multipart/form-data; boundary=XX;" into tRequest["CONTENT_TYPE"]
   put "Content-Disposition: form-data; name='a';" & return & return & "one" into tParts[1]
   put FormOf(tParts) into tRequest["body"]
   CheckFields "a semicolon at the end", "$_POST", tRequest, "a=one/1"
   put "Content-Disposition: form-data; other; name='a'" & return & return & "one" into tParts[1]
   put FormOf(tParts) into tRequest["body"]
   CheckFields "a word without a value", "$_POST", tRequest, "a=one/1"
   put "Content-Disposition: form-data; name='a'; other" & return & return & "one" into tParts[1]
   put FormOf(tParts) into tRequest["body"]
   CheckFields "one at the end", "$_POST", tRequest, "a=one/1"
   put "Content-Disposition: form-data; name='a" & return & return & "one" into tParts[1]
   put FormOf(tParts) into tRequest["body"]
   CheckFields "a name whose quotes have no end", "$_POST", tRequest, "0"
   put "Content-Disposition: form-data; name='a\" & return & return & "one" into tParts[1]
   put FormOf(tParts) into tRequest["body"]
   CheckFields "a backslash at the end of that", "$_POST", tRequest, "0"
end TestServerHeadersOfParts

-- A request of more than 64 KB is kept in a file when it has been read once. It can be read again,
-- and where there is no folder for that file it stays in memory.
on TestServerLargeRequests
   local tRequest, tParts, tText, tScript, tFolder
   repeat with tText = 1 to 20000
      put tText & comma after tParts[1]
   end repeat
   put the number of bytes of tParts[1] into tText
   put "Content-Disposition: form-data; name='a'" & return & return before tParts[1]
   put "Content-Disposition: form-data; name='b'" & return & return & "two" into tParts[2]
   put "multipart/form-data; boundary=XX" into tRequest["CONTENT_TYPE"]
   put FormOf(tParts) into tRequest["body"]
   repeat for each item tFolder in "the folder,none"
      if tFolder is "none" then
         put sFolder & "/none" into tRequest["TMPDIR"]
      end if
      put "put the number of bytes of $_POST[" & quote & "a" & quote & "] & slash & $_POST[" & quote & "b" & quote & "] & slash" into tScript
      TestAssertIs "the fields, then all," && tFolder, TextOf(tScript & return & "put md5Digest($_POST_RAW)", tRequest), \
            tText & "/two/" & md5Digest(tRequest["body"])
      TestAssertIs "all, then the fields," && tFolder, TextOf("put md5Digest($_POST_RAW)" & return & tScript, tRequest), \
            md5Digest(tRequest["body"]) & tText & "/two/"
   end repeat
end TestServerLargeRequests

-- A browser takes the time of a cookie for that of Greenwich, whatever stands behind it (RFC 6265,
-- 5.1.1), so it is that, wherever the server is
on TestServerCookiesThatEnd
   local tRequest, tAnswer, tZone
   repeat for each item tZone in "UTC,America/New_York,Asia/Kolkata"
      put tZone into tRequest["TZ"]
      put AnswerOf("put cookie" && quote & "a" & quote && "with 1 until 1000000000" & return & \
            "put cookie" && quote & "b" & quote && "with 2 until 2147483648" & return & \
            "put cookie" && quote & "c" & quote && "with 3" & return & "put 1", tRequest) into tAnswer
      TestAssert "one of 2001, in" && tZone, line lineOffset("a=1", tAnswer["headers"]) of tAnswer["headers"] is \
            "Set-Cookie: a=1; Expires=Sun, 09 Sep 2001 01:46:40 GMT"
      TestAssert "one of 2038, in" && tZone, line lineOffset("b=2", tAnswer["headers"]) of tAnswer["headers"] is \
            "Set-Cookie: b=2; Expires=Tue, 19 Jan 2038 03:14:08 GMT"
      TestAssert "one without an end, in" && tZone, line lineOffset("c=3", tAnswer["headers"]) of tAnswer["headers"] is "Set-Cookie: c=3"
   end repeat
end TestServerCookiesThatEnd
