script "CoreServerPages"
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
Pages of the server engine, as a web server asks for them: the request is in the environment
(CGI), what the browser sent is the standard input, and the answer comes on the standard output.
Each test writes a page, asks the server engine beside this one for it and reads the answer.

tools/ci/server_check.py asks for pages too, also through Apache and on the other platforms.
These tests are for all that a page can say of a request, a session and its output.
*/

local sFolder, sServer
-- what a page asked this test's own web server for
local sPort, sRequests

on TestSetup
   TestSkipIfNot "platform", "Linux"
   TestSkipIfNot "shell"
   local tItems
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
   create folder sFolder & "/sessions"
end TestSetup

on TestTeardown
   if sPort is not empty then
      close socket sPort
   end if
   put empty into sPort
   if sFolder is not empty then
      TestRemoveFolder sFolder
   end if
   put empty into sFolder
end TestTeardown

private function Quoted pText
   replace "'" with "'\''" in pText
   return "'" & pText & "'"
end Quoted

-- A page is written here with a | at the end of each line and a ~ for each quote
private command WritePage pName, pText
   replace "|" with return in pText
   replace "~" with quote in pText
   put textEncode(pText, "UTF-8") into url ("binfile:" & sFolder & slash & pName)
end WritePage

-- The answer to a request for the page pName: its "headers", its "body" in bytes, and what the
-- engine said as an "error". pRequest has what the web server puts in the environment, and
-- the "body" of the request.
private function AnswerOf pName, pRequest
   local tCommand, tKey, tAnswer, tOut, tAt
   if pRequest is not an array then
      put empty into pRequest
   end if
   if pRequest["REQUEST_METHOD"] is empty then
      put "GET" into pRequest["REQUEST_METHOD"]
   end if
   put "CGI/1.1" into pRequest["GATEWAY_INTERFACE"]
   put "127.0.0.1" into pRequest["REMOTE_ADDR"]
   put sFolder into pRequest["DOCUMENT_ROOT"]
   if pRequest["PATH_TRANSLATED"] is empty then
      put sFolder & slash & pName into pRequest["PATH_TRANSLATED"]
   end if
   put pRequest["body"] into url ("binfile:" & sFolder & "/request")
   if pRequest["body"] is not empty and pRequest["CONTENT_LENGTH"] is empty then
      put length(pRequest["body"]) into pRequest["CONTENT_LENGTH"]
   end if
   repeat for each key tKey in pRequest
      if tKey is not "body" then
         put tKey & "=" & Quoted(pRequest[tKey]) & space after tCommand
      end if
   end repeat
   put Quoted(sServer) && "<" && Quoted(sFolder & "/request") && ">" && Quoted(sFolder & "/answer") && \
         "2>" && Quoted(sFolder & "/errors") after tCommand
   get shell(tCommand)
   put the result into tAnswer["status"]
   put url ("file:" & sFolder & "/errors") into tAnswer["error"]
   put url ("binfile:" & sFolder & "/answer") into tOut
   put byteOffset(numToByte(10) & numToByte(10), tOut) into tAt
   put byte 1 to tAt of tOut into tAnswer["headers"]
   put byte tAt + 2 to -1 of tOut into tAnswer["body"]
   return tAnswer
end AnswerOf

-- What a page put after "pName=" and before a semicolon
private function Said pAnswer, pName
   local tText
   put return & pAnswer["body"] into tText
   if return & pName & "=" is not in tText then
      return "(nothing said of" && pName & ")"
   end if
   delete char 1 to offset(return & pName & "=", tText) + length(pName) + 1 of tText
   return char 1 to offset(";" & return, tText) - 1 of tText
end Said

private command CheckSaid pWhat, pAnswer, pName, pExpected
   TestAssertIs pWhat, Said(pAnswer, pName), pExpected
   if Said(pAnswer, pName) is not pExpected then
      TestDiagnostic "the page:" && line 1 to 20 of pAnswer["body"]
      TestDiagnostic "errors:" && pAnswer["error"]
   end if
end CheckSaid

private function Hex pData
   local tHex
   get binaryDecode("H*", pData, tHex)
   return tHex
end Hex

on TestServerPageOfQuery
   local tPage, tRequest, tAnswer
   put "<?lc|" & \
         "put header ~Content-Type: text/plain~|" & \
         "put ~name=~ & $_GET[~name~] & ~;~ & return|" & \
         "put ~two=~ & $_GET[~two~] & ~;~ & return|" & \
         "put ~flag=~ & (~flag~ is among the keys of $_GET) & ~;~ & return|" & \
         "put ~first=~ & $_GET[~list~][1] & ~;~ & return|" & \
         "put ~second=~ & $_GET[~list~][2] & ~;~ & return|" & \
         "put ~x=~ & $_GET[~point~][~x~] & ~;~ & return|" & \
         "put ~deep=~ & $_GET[~point~][~y~][~z~] & ~;~ & return|" & \
         "put ~after=~ & $_GET[~point~][1] & ~;~ & return|" & \
         "put ~binary=~ & length($_GET_BINARY[~word~]) & ~;~ & return|" & \
         "put ~native=~ & length($_GET[~word~]) & ~;~ & return|" & \
         "put ~raw=~ & $_GET_RAW & ~;~ & return|" & \
         "put ~method=~ & $_SERVER[~REQUEST_METHOD~] & ~;~ & return|" & \
         "put ~agent=~ & $_SERVER[~HTTP_USER_AGENT~] & ~;~ & return|" & \
         "put ~other=~ & (~OXT_OTHER~ is among the keys of $_SERVER) & ~;~ & return|" & \
         "?>" into tPage
   WritePage "query.lc", tPage
   put "name=a%20b+c&two=2&two=3&list[]=one&list[]=two&point[x]=5&point[y][z]=6&point[]=7&word=%E9&flag" into tRequest["QUERY_STRING"]
   put "a browser" into tRequest["HTTP_USER_AGENT"]
   put "not for the page" into tRequest["OXT_OTHER"]
   put AnswerOf("query.lc", tRequest) into tAnswer
   CheckSaid "a name's value, decoded", tAnswer, "name", "a b c"
   CheckSaid "the last of two values of a name", tAnswer, "two", "3"
   CheckSaid "a name without a value", tAnswer, "flag", "true"
   CheckSaid "the first value of a name with []", tAnswer, "first", "one"
   CheckSaid "the second value of a name with []", tAnswer, "second", "two"
   CheckSaid "a name with a key", tAnswer, "x", "5"
   CheckSaid "a name with two keys", tAnswer, "deep", "6"
   CheckSaid "a name with [] beside keys", tAnswer, "after", "7"
   CheckSaid "a value in bytes", tAnswer, "binary", "1"
   CheckSaid "a value in text", tAnswer, "native", "1"
   CheckSaid "the query as it came", tAnswer, "raw", tRequest["QUERY_STRING"]
   CheckSaid "the method", tAnswer, "method", "GET"
   CheckSaid "a header of the request", tAnswer, "agent", "a browser"
   CheckSaid "and nothing else of the environment", tAnswer, "other", "false"
   TestAssert "the header that the page put", tAnswer["headers"] contains "Content-Type: text/plain"

   delete variable tRequest["QUERY_STRING"]
   put AnswerOf("query.lc", tRequest) into tAnswer
   CheckSaid "no query has no names", tAnswer, "flag", "false"
   CheckSaid "no query is empty", tAnswer, "raw", empty
end TestServerPageOfQuery

on TestServerPageOfForm
   local tPage, tRequest, tAnswer
   put "<?lc|" & \
         "put header ~Content-Type: text/plain~|" & \
         "put ~a=~ & $_POST[~a~] & ~;~ & return|" & \
         "put ~binary=~ & length($_POST_BINARY[~b~]) & ~;~ & return|" & \
         "put ~native=~ & length($_POST[~b~]) & ~;~ & return|" & \
         "put ~raw=~ & $_POST_RAW & ~;~ & return|" & \
         "put ~keys=~ & the number of elements of $_POST & ~;~ & return|" & \
         "?>" into tPage
   WritePage "form.lc", tPage
   put "POST" into tRequest["REQUEST_METHOD"]
   put "application/x-www-form-urlencoded; charset=windows-1252" into tRequest["CONTENT_TYPE"]
   put "a=b%20c&b=%C3%A9" into tRequest["body"]
   put AnswerOf("form.lc", tRequest) into tAnswer
   CheckSaid "a name's value of a form", tAnswer, "a", "b c"
   CheckSaid "the bytes of a value", tAnswer, "binary", "2"
   CheckSaid "the text of a value", tAnswer, "native", "2"
   CheckSaid "the form as it came", tAnswer, "raw", tRequest["body"]

   put "text/plain" into tRequest["CONTENT_TYPE"]
   put AnswerOf("form.lc", tRequest) into tAnswer
   CheckSaid "what is no form has no names", tAnswer, "keys", "0"
   CheckSaid "what is no form, as it came", tAnswer, "raw", tRequest["body"]
end TestServerPageOfForm

on TestServerPageOfUpload
   local tPage, tRequest, tAnswer, tBody, tEnd
   put numToByte(13) & numToByte(10) into tEnd
   put "<?lc|" & \
         "put header ~Content-Type: text/plain~|" & \
         "put ~field=~ & $_POST[~field~] & ~;~ & return|" & \
         "put ~bytes=~ & $_POST_BINARY[~field~] & ~;~ & return|" & \
         "repeat for each item tFile in ~file,empty,many~|" & \
         "put tFile & ~-name=~ & $_FILES[tFile][~name~] & ~;~ & return|" & \
         "put tFile & ~-type=~ & $_FILES[tFile][~type~] & ~;~ & return|" & \
         "put tFile & ~-size=~ & $_FILES[tFile][~size~] & ~;~ & return|" & \
         "put tFile & ~-error=~ & $_FILES[tFile][~error~] & ~;~ & return|" & \
         "put tFile & ~-data=~ & url (~binfile:~ & $_FILES[tFile][~filename~]) & ~;~ & return|" & \
         "end repeat|" & \
         "put ~path=~ & $_FILES[~file~][~filename~] & ~;~ & return|" & \
         "?>" into tPage
   WritePage "upload.lc", tPage
   put "POST" into tRequest["REQUEST_METHOD"]
   put "multipart/form-data; boundary=" & quote & "-- a b" & quote into tRequest["CONTENT_TYPE"]
   put "---- a b" & tEnd & "Content-Disposition: form-data; name=" & quote & "field" & quote & tEnd & tEnd & "a note" & tEnd & \
         "---- a b" & tEnd & "Content-Disposition: form-data; name=file; filename=" & quote & "re\" & quote & "port.txt" & quote & tEnd & \
         "Content-Type: text/plain; charset=utf-8" & tEnd & "X-Other: one" & tEnd & tEnd & \
         "uploaded" & numToByte(0) & "bytes" & tEnd & "-- and no boundary" & tEnd & \
         "---- a b" & tEnd & "content-disposition: form-data; name=" & quote & "empty" & quote & "; filename=" & quote & quote & tEnd & \
         "Content-Type: application/octet-stream" & tEnd & tEnd & tEnd & \
         "---- a b--" & tEnd into tBody
   put tBody into tRequest["body"]
   put AnswerOf("upload.lc", tRequest) into tAnswer
   CheckSaid "a field beside a file", tAnswer, "field", "a note"
   CheckSaid "the field in bytes", tAnswer, "bytes", "a note"
   CheckSaid "the name of a file, with a quote in it", tAnswer, "file-name", "re" & quote & "port.txt"
   CheckSaid "the type of a file", tAnswer, "file-type", "text/plain"
   CheckSaid "the size of a file", tAnswer, "file-size", "34"
   CheckSaid "a file came whole", tAnswer, "file-error", empty
   CheckSaid "what is in the file", tAnswer, "file-data", "uploaded" & numToByte(0) & "bytes" & tEnd & "-- and no boundary"
   CheckSaid "no file was chosen", tAnswer, "empty-error", "upload failed"
   CheckSaid "and it has no bytes", tAnswer, "empty-size", "0"
   TestAssert "the file is gone once the page has ended", there is not a file Said(tAnswer, "path")

   -- what the browser sent ends in the middle
   put byte 1 to offset("-- and no", tBody) of tBody into tRequest["body"]
   put AnswerOf("upload.lc", tRequest) into tAnswer
   CheckSaid "half a form is none", tAnswer, "field", empty
   CheckSaid "half a file is none", tAnswer, "file-name", empty
end TestServerPageOfUpload

-- the files of a form are kept in the folder that TMPDIR names
on TestServerPageOfUploadIsKept
   local tRequest, tAnswer, tFolder, tEnd
   put numToByte(13) & numToByte(10) into tEnd
   WritePage "kept.lc", "<?lc|" & \
         "put header ~Content-Type: text/plain; charset=utf-8~|" & \
         "set the outputTextEncoding to ~utf-8~|" & \
         "put ~field=~ & $_POST[~field~] & ~;~ & return|" & \
         "put ~name=~ & $_FILES[~file~][~name~] & ~;~ & return|" & \
         "put ~size=~ & $_FILES[~file~][~size~] & ~;~ & return|" & \
         "put ~error=~ & $_FILES[~file~][~error~] & ~;~ & return|" & \
         "put ~path=~ & $_FILES[~file~][~filename~] & ~;~ & return|" & \
         "put ~data=~ & url (~binfile:~ & $_FILES[~file~][~filename~]) & ~;~ & return|" & \
         "?>"
   put "POST" into tRequest["REQUEST_METHOD"]
   put "multipart/form-data; boundary=ab" into tRequest["CONTENT_TYPE"]
   put "--ab" & tEnd & "Content-Disposition: form-data; name=field" & tEnd & tEnd & "a note" & tEnd & \
         "--ab" & tEnd & "Content-Disposition: form-data; name=file; filename=one.txt" & tEnd & \
         "Content-Type: text/plain" & tEnd & tEnd & "uploaded" & tEnd & "--ab--" & tEnd into tRequest["body"]

   -- the system has its names in UTF-8
   put sFolder & "/for " & numToCodepoint(0xE4) & " and " & numToCodepoint(0x65E5) & numToCodepoint(0x672C) into tFolder
   create folder tFolder
   put tFolder into tRequest["TMPDIR"]
   put AnswerOf("kept.lc", tRequest) into tAnswer
   CheckSaid "a folder with other letters", tAnswer, "error", empty
   CheckSaid "the file is in it", tAnswer, "data", "uploaded"
   TestAssert "its name says so", textDecode(Said(tAnswer, "path"), "UTF-8") begins with tFolder & slash

   put sFolder & "/none" into tRequest["TMPDIR"]
   put AnswerOf("kept.lc", tRequest) into tAnswer
   CheckSaid "no folder", tAnswer, "error", "no upload folder"
   CheckSaid "no folder: what is not a file is there", tAnswer, "field", "a note"

   -- nobody makes a file there, not even root
   put "/dev/fd" into tRequest["TMPDIR"]
   put AnswerOf("kept.lc", tRequest) into tAnswer
   CheckSaid "no file can be made", tAnswer, "error", "i/o error"
   CheckSaid "no file can be made: its name", tAnswer, "name", "one.txt"
   CheckSaid "no file can be made: it has no bytes", tAnswer, "size", "0"
   CheckSaid "no file can be made: what is not a file is there", tAnswer, "field", "a note"
end TestServerPageOfUploadIsKept

on TestServerPageOfCookies
   local tPage, tRequest, tAnswer
   put "<?lc|" & \
         "put header ~Content-Type: text/plain~|" & \
         "put cookie ~plain~ with ~yes~|" & \
         "put cookie ~placed~ for ~/shop~ on ~example.org~ with ~1~|" & \
         "put secure cookie ~safe~ with ~1~ until 1000000000|" & \
         "put httponly cookie ~hidden~ with ~1~|" & \
         "put cookie ~plain~ with ~again~|" & \
         "put ~one=~ & $_COOKIE[~one~] & ~;~ & return|" & \
         "put ~two=~ & $_COOKIE[~two~] & ~;~ & return|" & \
         "put ~keys=~ & the number of elements of $_COOKIE & ~;~ & return|" & \
         "?>" into tPage
   WritePage "cookies.lc", tPage
   put "one=from%20a browser;  two=2" into tRequest["HTTP_COOKIE"]
   put AnswerOf("cookies.lc", tRequest) into tAnswer
   CheckSaid "a cookie of the request", tAnswer, "one", "from a browser"
   CheckSaid "the next cookie", tAnswer, "two", "2"
   TestAssert "a cookie of the page has its last value", "Set-Cookie: plain=again" & return is in tAnswer["headers"]
   TestAssert "a cookie with a path and a domain", "Set-Cookie: placed=1; Path=/shop; Domain=example.org" & return is in tAnswer["headers"]
   TestAssert "a cookie for a secure connection, until a day", \
         "Set-Cookie: safe=1; Expires=Sun, 09 Sep 2001 01:46:40 GMT; Secure" & return is in tAnswer["headers"]
   TestAssert "a cookie that no script of the page sees", "Set-Cookie: hidden=1; HttpOnly" & return is in tAnswer["headers"]
   delete variable tRequest["HTTP_COOKIE"]
   put AnswerOf("cookies.lc", tRequest) into tAnswer
   CheckSaid "a request without cookies has none", tAnswer, "keys", "0"
end TestServerPageOfCookies

on TestServerPageOfHeaders
   local tAnswer, tCase
   WritePage "headers.lc", "<?lc|" & \
         "put header ~Content-Type: text/plain; charset=utf-8~|" & \
         "put header ~X-One: first~|" & \
         "put header ~X-One: second~|" & \
         "put new header ~X-Two: first~|" & \
         "put new header ~X-Two: second~|" & \
         "put header ~Status: 404 Not Found~|" & \
         "put ~gone~|" & \
         "?>"
   put AnswerOf("headers.lc") into tAnswer
   TestAssertIs "the headers that the page put", tAnswer["headers"], \
         "Content-Type: text/plain; charset=utf-8" & return & "X-One: second" & return & \
         "X-Two: first" & return & "X-Two: second" & return & "Status: 404 Not Found" & return
   TestAssertIs "and then its text", tAnswer["body"], "gone"
   -- a page that says no type has one of the encoding that it writes in
   repeat for each line tCase in "windows-1252,windows-1252" & return & "macroman,macintosh" & return & \
         "iso-8859-1,iso-8859-1" & return & "utf-8,utf-8"
      WritePage "type.lc", "<?lc|set the outputTextEncoding to ~" & item 1 of tCase & "~|put ~text~|?>"
      put AnswerOf("type.lc") into tAnswer
      TestAssertIs "the type of a page in" && item 1 of tCase, tAnswer["headers"], \
            "Content-Type: text/html; charset=" & item 2 of tCase & return
   end repeat
end TestServerPageOfHeaders

on TestServerPageOfText
   local tAnswer
   -- e acute, which all the encodings have; a smile, which only UTF-8 has
   WritePage "text.lc", "<?lc|" & \
         "local tText, tEncoding|" & \
         "put header ~Content-Type: text/plain~|" & \
         "put numToCodepoint(233) & numToCodepoint(0x263A) & ~<b>&~ into tText|" & \
         "repeat for each item tEncoding in ~windows-1252,macroman,iso-8859-1,utf-8~|" & \
         "set the outputTextEncoding to tEncoding|" & \
         "put tEncoding & ~=~|put tText|put ~;~ & return|" & \
         "put tEncoding & ~-content=~|put content tText|put ~;~ & return|" & \
         "put tEncoding & ~-markup=~|put markup tText|put ~;~ & return|" & \
         "put tEncoding & ~-unicode=~|put unicode textEncode(tText, ~UTF-16~)|put ~;~ & return|" & \
         "put tEncoding & ~-unicodecontent=~|put unicode content textEncode(tText, ~UTF-16~)|put ~;~ & return|" & \
         "put tEncoding & ~-unicodemarkup=~|put unicode markup textEncode(tText, ~UTF-16~)|put ~;~ & return|" & \
         "put tEncoding & ~-binary=~|put binary numToByte(233) & numToByte(0) & ~<~|put ~;~ & return|" & \
         "put tEncoding & ~-native=~|put content ~caf~ & numToCodepoint(233) & ~<~|put ~;~ & return|" & \
         "end repeat|" & \
         "?>"
   put AnswerOf("text.lc") into tAnswer
   local tEncoding, tAcute, tSmile, tEntity
   repeat for each item tEncoding in "windows-1252,macroman,iso-8859-1,utf-8"
      switch tEncoding
         case "macroman"
            put numToByte(0x8E) into tAcute
            break
         case "utf-8"
            put numToByte(0xC3) & numToByte(0xA9) into tAcute
            break
         default
            put numToByte(0xE9) into tAcute
      end switch
      if tEncoding is "utf-8" then
         put numToByte(0xE2) & numToByte(0x98) & numToByte(0xBA) into tSmile
         put tSmile into tEntity
      else
         put "?" into tSmile
         put "&#9786;" into tEntity
      end if
      CheckSaid "text in" && tEncoding, tAnswer, tEncoding, tAcute & tSmile & "<b>&"
      CheckSaid "content in" && tEncoding, tAnswer, tEncoding & "-content", tAcute & tEntity & "&lt;b&gt;&amp;"
      CheckSaid "markup in" && tEncoding, tAnswer, tEncoding & "-markup", tAcute & tEntity & "<b>&"
      CheckSaid "text from UTF-16 in" && tEncoding, tAnswer, tEncoding & "-unicode", tAcute & tSmile & "<b>&"
      CheckSaid "content from UTF-16 in" && tEncoding, tAnswer, tEncoding & "-unicodecontent", tAcute & tEntity & "&lt;b&gt;&amp;"
      CheckSaid "markup from UTF-16 in" && tEncoding, tAnswer, tEncoding & "-unicodemarkup", tAcute & tEntity & "<b>&"
      CheckSaid "bytes beside" && tEncoding, tAnswer, tEncoding & "-binary", numToByte(233) & numToByte(0) & "<"
      CheckSaid "content without a smile in" && tEncoding, tAnswer, tEncoding & "-native", "caf" & tAcute & "&lt;"
   end repeat
end TestServerPageOfText

on TestServerPageOfLineEnds
   local tAnswer, tKind, tEnd
   WritePage "ends.lc", "<?lc|" & \
         "local tKind|" & \
         "put header ~Content-Type: text/plain~|" & \
         "repeat for each item tKind in ~lf,cr,crlf~|" & \
         "set the outputLineEndings to tKind|" & \
         "put tKind & ~=a~ & return & ~b;~|" & \
         "put unicode textEncode(tKind & ~-unicode=a~ & return & ~b;~, ~UTF-16~)|" & \
         "put content tKind & ~-content=a~ & return & ~b;~|" & \
         "put binary tKind & ~-binary=a~ & return & ~b;~|" & \
         "end repeat|" & \
         "?>"
   put AnswerOf("ends.lc") into tAnswer
   repeat for each item tKind in "lf,cr,crlf"
      switch tKind
         case "lf"
            put numToByte(10) into tEnd
            break
         case "cr"
            put numToByte(13) into tEnd
            break
         default
            put numToByte(13) & numToByte(10) into tEnd
      end switch
      TestAssert "a line that ends with" && tKind, (tKind & "=a" & tEnd & "b;") is in tAnswer["body"]
      TestAssert "a line from UTF-16 that ends with" && tKind, (tKind & "-unicode=a" & tEnd & "b;") is in tAnswer["body"]
      TestAssert "a line of content that ends with" && tKind, (tKind & "-content=a" & tEnd & "b;") is in tAnswer["body"]
      TestAssert "bytes are as they are with" && tKind, (tKind & "-binary=a" & numToByte(10) & "b;") is in tAnswer["body"]
   end repeat
end TestServerPageOfLineEnds

-- The value of the cookie pName that an answer sets
private function CookieOf pAnswer, pName
   local tLine
   repeat for each line tLine in pAnswer["headers"]
      if tLine begins with "Set-Cookie:" && pName & "=" then
         delete char 1 to length("Set-Cookie:" && pName & "=") of tLine
         set the itemDelimiter to ";"
         return item 1 of tLine
      end if
   end repeat
   return empty
end CookieOf

on TestServerPageOfSession
   local tAnswer, tRequest, tSession, tOther
   WritePage "session.lc", "<?lc|" & \
         "set the sessionSavePath to ~" & sFolder & "/sessions~|" & \
         "start session|" & \
         "add 1 to $_SESSION[~count~]|" & \
         "put $_GET[~word~] after $_SESSION[~words~]|" & \
         "put ~count=~ & $_SESSION[~count~] & ~;~ & return|" & \
         "put ~words=~ & $_SESSION[~words~] & ~;~ & return|" & \
         "put ~id=~ & the sessionID & ~;~ & return|" & \
         "stop session|" & \
         "put ~after=~ & ($_SESSION is empty) & ~;~ & return|" & \
         "?>"
   WritePage "end.lc", "<?lc|" & \
         "set the sessionSavePath to ~" & sFolder & "/sessions~|" & \
         "start session|" & \
         "put ~count=~ & $_SESSION[~count~] & ~;~ & return|" & \
         "delete session|" & \
         "?>"
   put "word=one" into tRequest["QUERY_STRING"]
   put AnswerOf("session.lc", tRequest) into tAnswer
   put CookieOf(tAnswer, "LCSESSION") into tSession
   CheckSaid "a session begins", tAnswer, "count", "1"
   TestAssertIs "a session has an id of 32 digits", length(tSession), 32
   CheckSaid "and the page knows it", tAnswer, "id", tSession

   put "LCSESSION=" & tSession into tRequest["HTTP_COOKIE"]
   put "word=%2C%20two" into tRequest["QUERY_STRING"]
   put AnswerOf("session.lc", tRequest) into tAnswer
   CheckSaid "the next request goes on", tAnswer, "count", "2"
   CheckSaid "with what was kept", tAnswer, "words", "one, two"
   TestAssertIs "under the same id", CookieOf(tAnswer, "LCSESSION"), tSession

   delete variable tRequest["HTTP_COOKIE"]
   put AnswerOf("session.lc", tRequest) into tAnswer
   CheckSaid "another visitor begins anew", tAnswer, "count", "1"
   put CookieOf(tAnswer, "LCSESSION") into tOther
   TestAssert "under another id", tOther is not tSession

   put "LCSESSION=" & tSession into tRequest["HTTP_COOKIE"]
   put AnswerOf("end.lc", tRequest) into tAnswer
   CheckSaid "a page ends the session", tAnswer, "count", "2"
   put AnswerOf("session.lc", tRequest) into tAnswer
   CheckSaid "the next request begins anew", tAnswer, "count", "1"

   put "LCSESSION=../outside" into tRequest["HTTP_COOKIE"]
   put AnswerOf("session.lc", tRequest) into tAnswer
   TestAssertIs "an id that is no name of a file is not taken", length(Said(tAnswer, "id")), 32
end TestServerPageOfSession

-- What the page counts for the visitor pName, whose session has that id
private function CountFor pName
   local tRequest
   put "LCSESSION=" & pName into tRequest["HTTP_COOKIE"]
   return Said(AnswerOf("count.lc", tRequest), "count")
end CountFor

-- A number of a file of sessions, and a text with its length before it
private function SessionNumber pNumber
   return binaryEncode("I", pNumber)
end SessionNumber

private function SessionText pText
   return SessionNumber(length(pText)) & pText
end SessionText

-- The visitor "one" has asked twice, and then the list of the sessions, which was pList, is damaged
private command CheckDamagedList pKind, pList, pDamaged, pCount
   local tFolder
   put sFolder & "/sessions/" into tFolder
   put pList into url ("binfile:" & tFolder & "lcsessions.idx")
   delete file tFolder & "127.0.0.1_one"
   get CountFor("one")
   get CountFor("one")
   put pDamaged into url ("binfile:" & tFolder & "lcsessions.idx")
   TestAssertIs "a list" && pKind, CountFor("one"), pCount
   TestAssertIs "and the page after that," && pKind, CountFor("one"), pCount + 1
end CheckDamagedList

on TestServerPageOfDamagedSessions
   -- a disk that is full while a session is written leaves files that are cut off
   local tFolder, tIndex, tFile
   put sFolder & "/sessions/" into tFolder
   WritePage "count.lc", "<?lc|" & \
         "set the sessionSavePath to ~" & sFolder & "/sessions~|" & \
         "start session|" & \
         "add 1 to $_SESSION[~count~]|" & \
         "put ~count=~ & $_SESSION[~count~] & ~;~ & return|" & \
         "stop session|" & \
         "?>"
   TestAssertIs "a visitor", CountFor("one"), "1"
   TestAssertIs "and another one", CountFor("two"), "1"
   put url ("binfile:" & tFolder & "lcsessions.idx") into tIndex

   put byte 1 to -2 of tIndex into url ("binfile:" & tFolder & "lcsessions.idx")
   TestAssertIs "a list that is cut off keeps what is before that", CountFor("one"), "2"
   TestAssertIs "and the rest begins anew", CountFor("two"), "1"
   TestAssertIs "once", CountFor("two"), "2"

   CheckDamagedList "cut off in its first number", tIndex, byte 1 to 3 of tIndex, 1
   CheckDamagedList "with an address that is cut off", tIndex, \
         SessionNumber(1) & SessionText("one") & SessionNumber(1000000) & "127", 1
   CheckDamagedList "with a name of 4 billion letters", tIndex, \
         SessionNumber(1) & SessionNumber(4294967295) & byte 9 to -1 of tIndex, 1
   CheckDamagedList "that says it has more sessions than there are", tIndex, \
         SessionNumber(100000000) & byte 5 to -1 of tIndex, 3

   put url ("binfile:" & tFolder & "127.0.0.1_one") into tFile
   put byte 1 to -2 of tFile into url ("binfile:" & tFolder & "127.0.0.1_one")
   TestAssertIs "a session whose own file is cut off begins anew", CountFor("one"), "1"
   TestAssertIs "and goes on", CountFor("one"), "2"
   -- (after its length there is what kind of a value it is)
   put numToByte(99) into byte 5 of tFile
   put tFile into url ("binfile:" & tFolder & "127.0.0.1_one")
   TestAssertIs "so does one whose file has something else in it", CountFor("one"), "1"
   TestAssertIs "which goes on too", CountFor("one"), "2"

   -- a list that no engine wrote
   put SessionNumber(1) & SessionText("eve") & SessionText("127.0.0.1") & SessionText("../outside") & \
         binaryEncode("d", the seconds + 1000) into url ("binfile:" & tFolder & "lcsessions.idx")
   TestAssertIs "a session that has a file of another name begins anew", CountFor("eve"), "1"
   TestAssert "and is not in that file", there is not a file (sFolder & "/outside")
end TestServerPageOfDamagedSessions

on TestServerPageOfSessionSettings
   local tAnswer, tRequest, tFiles, tDefault
   WritePage "settings.lc", "<?lc|" & \
         "put header ~Content-Type: text/plain~|" & \
         "put ~before=~ & the sessionCookieName & comma & the sessionLifetime & comma & the sessionID & ~;~ & return|" & \
         "set the sessionSavePath to ~" & sFolder & "/sessions~|" & \
         "set the sessionCookieName to ~OXTNAME~|" & \
         "set the sessionLifetime to 1|" & \
         "set the sessionID to ~0123456789ABCDEF~|" & \
         "put ~after=~ & the sessionCookieName & comma & the sessionLifetime & comma & the sessionID & ~;~ & return|" & \
         "put ~path=~ & the sessionSavePath & ~;~ & return|" & \
         "put ~mode=~ & the errorMode & ~;~ & return|" & \
         "?>"
   put AnswerOf("settings.lc") into tAnswer
   CheckSaid "the settings of a session, at first", tAnswer, "before", "LCSESSION,1440,"
   CheckSaid "the settings of a session, once they are set", tAnswer, "after", "OXTNAME,1,0123456789ABCDEF"
   CheckSaid "where sessions are kept", tAnswer, "path", sFolder & "/sessions"
   CheckSaid "the mode of errors", tAnswer, "mode", "inline"

   -- a session of a second, which a later request clears away
   WritePage "short.lc", "<?lc|" & \
         "set the sessionSavePath to ~" & sFolder & "/sessions~|" & \
         "set the sessionCookieName to ~OXTNAME~|" & \
         "set the sessionLifetime to 1|" & \
         "set the sessionCookieSecure to true|" & \
         "set the sessionCookieSameSite to ~lax~|" & \
         "set the sessionStrictMode to true|" & \
         "start session|" & \
         "add 1 to $_SESSION[~count~]|" & \
         "put ~count=~ & $_SESSION[~count~] & ~;~ & return|" & \
         "put ~id=~ & the sessionID & ~;~ & return|" & \
         "?>"
   put "OXTNAME=0123456789ABCDEF" into tRequest["HTTP_COOKIE"]
   put AnswerOf("short.lc", tRequest) into tAnswer
   CheckSaid "a session by another name", tAnswer, "count", "1"
   TestAssert "in strict mode an id that no session has is not taken", Said(tAnswer, "id") is not "0123456789ABCDEF"
   TestAssert "a cookie that goes only where it came from, and over a secure connection", \
         "; Secure; HttpOnly; SameSite=Lax" & return is in tAnswer["headers"]
   wait 2100 milliseconds
   put "OXTNAME=" & Said(tAnswer, "id") into tRequest["HTTP_COOKIE"]
   put AnswerOf("short.lc", tRequest) into tAnswer
   CheckSaid "a session that is over begins anew", tAnswer, "count", "1"
end TestServerPageOfSessionSettings

on TestServerPageOfOtherFiles
   local tAnswer
   WritePage "library.lc", "text of the library;<?lc|" & \
         "function LibraryWord pWord|" & \
         "return ~hello~ && pWord|" & \
         "end LibraryWord|" & \
         "?>"
   WritePage "include.lc", "<?lc|" & \
         "include ~library.lc~|" & \
         "put LibraryWord(~include~) & ~;~|" & \
         "require ~library.lc~|" & \
         "require ~library.lc~|" & \
         "put LibraryWord(~require~) & ~;~|" & \
         "try|" & \
         "include ~no-such-file.lc~|" & \
         "catch tError|" & \
         "put ~not found;~|" & \
         "end try|" & \
         "?>"
   put AnswerOf("include.lc") into tAnswer
   TestAssertIs "a page with other files in it", tAnswer["body"], "text of the library;hello include;hello require;not found;"
   -- a page that is part of the address, with more behind it
   local tRequest
   WritePage "path.lc", "<?lc|" & \
         "put ~info=~ & $_SERVER[~PATH_INFO~] & ~;~ & return|" & \
         "put ~file=~ & $_SERVER[~PATH_TRANSLATED~] & ~;~ & return|" & \
         "put ~folder=~ & the defaultFolder & ~;~ & return|" & \
         "?>"
   put sFolder & "/path.lc/more/words" into tRequest["PATH_TRANSLATED"]
   put AnswerOf("path.lc", tRequest) into tAnswer
   CheckSaid "what is behind the page in the address", tAnswer, "info", "/more/words"
   CheckSaid "the page's file", tAnswer, "file", sFolder & "/path.lc"
   CheckSaid "the folder that a page starts in", tAnswer, "folder", sFolder
end TestServerPageOfOtherFiles

on TestServerPageWithError
   local tAnswer
   WritePage "error.lc", "<?lc|set the errorMode to $_GET[~mode~]|put ~before;~|get 1 / 0|put ~after;~|?>"
   local tRequest
   put "mode=inline" into tRequest["QUERY_STRING"]
   put AnswerOf("error.lc", tRequest) into tAnswer
   TestAssert "what the page put before its error is there", tAnswer["body"] begins with "before;"
   TestAssert "an error is in the page, with the line it is in", \
         "divide by zero" is in tAnswer["body"] and "row 4" is in tAnswer["body"]
   TestAssert "and the page has ended", "after;" is not in tAnswer["body"]
   put "mode=stderr" into tRequest["QUERY_STRING"]
   put AnswerOf("error.lc", tRequest) into tAnswer
   TestAssertIs "an error for the log is not in the page", tAnswer["body"], "before;"
   TestAssert "but where the web server writes what goes wrong", "divide by zero" is in tAnswer["error"]
   put "mode=quiet" into tRequest["QUERY_STRING"]
   put AnswerOf("error.lc", tRequest) into tAnswer
   TestAssertIs "a quiet error is not in the page", tAnswer["body"], "before;"
   TestAssertIs "and not in the log", tAnswer["error"], empty

   WritePage "syntax.lc", "<?lc|put ~before;~|put (1 + ) into tValue|put ~after;~|?>"
   put AnswerOf("syntax.lc") into tAnswer
   TestAssert "a line that is no script is named", "missing factor" is in tAnswer["body"] and "row 3" is in tAnswer["body"]
   WritePage "handler.lc", "<?lc|put ~before;~|on fails|throw ~an error of its own~|end fails|fails|?>"
   put AnswerOf("handler.lc") into tAnswer
   TestAssert "an error that a handler throws is told, in the page or in the log", \
         "an error of its own" is in tAnswer["body"] & tAnswer["error"]
   WritePage "twice.lc", "<?lc|on twice|end twice|on twice|end twice|?>"
   put AnswerOf("twice.lc") into tAnswer
   TestAssert "a handler that is there twice", "twice" is in tAnswer["body"]
   WritePage "catch.lc", "<?lc|try|get 1 / 0|catch tError|put ~caught ~ & item 1 of tError & ~;~|finally|put ~finally;~|end try|?>"
   put AnswerOf("catch.lc") into tAnswer
   TestAssert "a page can catch an error", tAnswer["body"] begins with "caught" and tAnswer["body"] ends with "finally;"
end TestServerPageWithError

-- An error is said to be where it is in the page, wherever in its line the script starts
on TestServerPageOfErrorPlaces
   local tPages, tPage, tLine, tRow, tNumber, tEnd, tAnswer, tPlace
   put "<?lc put foo of bar of 3 ?>" & return & \
         "<p><?lc put foo of bar of 3 ?>" & return & \
         "one|<?lc put foo of bar of 3 ?>" & return & \
         "one|two <b><?lc put foo of bar of 3 ?>" & return & \
         "<?lc put 1 ?> and <?lc put foo of bar of 3 ?>" & return & \
         "<?lc put 1 ?><?lc put foo of bar of 3 ?>" & return & \
         "<?lc put 1 ?>|<?lc put foo of bar of 3 ?>" & return & \
         "<?lc put 1   ?>||<i><?livecode put foo of bar of 3 ?>" & return & \
         "<b><?rev put foo of bar of 3 ?>" & return & \
         "<!-- one|two --><?lc put foo of bar of 3 ?>" & return & \
         "one <?lc|put foo of bar of 3 ?>" into tPages
   set the itemDelimiter to "|"
   repeat for each item tEnd in "lf|crlf|cr"
      put 0 into tNumber
      repeat for each line tPage in tPages
         add 1 to tNumber
         put 0 into tRow
         repeat for each item tLine in tPage
            add 1 to tRow
            if "foo" is in tLine then exit repeat
         end repeat
         put "row" && tRow & ", col" && offset("foo", tLine) & ":" into tPlace
         switch tEnd
            case "crlf"
               replace "|" with numToChar(13) & numToChar(10) in tPage
               break
            case "cr"
               replace "|" with numToChar(13) in tPage
               break
         end switch
         WritePage "places.lc", tPage
         put AnswerOf("places.lc") into tAnswer
         TestAssert "the place of the error in page" && tNumber && tEnd, tPlace is in tAnswer["body"]
         if tPlace is not in tAnswer["body"] then
            TestDiagnostic tPage & ":" && tPlace && "and not" && line 1 to 4 of tAnswer["body"]
         end if
      end repeat
   end repeat
end TestServerPageOfErrorPlaces

on TestServerPageStatements
   local tAnswer
   WritePage "statements.lc", "<html>|<?lc|" & \
         "global gShared|" & \
         "local tLocal, tOther = 5|" & \
         "constant kWord = ~constant~|" & \
         "put ~shared~ into gShared|" & \
         "private function Secret pWord|" & \
         "global gShared|" & \
         "return pWord && gShared && kWord|" & \
         "end Secret|" & \
         "on Say pWord|" & \
         "put pWord & ~;~|" & \
         "end Say|" & \
         "function Twice pWord|" & \
         "return pWord & pWord|" & \
         "end Twice|" & \
         "repeat with tLocal = 1 to 3|put tLocal & comma|end repeat|" & \
         "if tOther is 5 then|put ~five;~|else|put ~not five;~|end if|" & \
         "switch tOther|case 5|put ~case five;~|break|default|put ~default;~|end switch|" & \
         "Say Secret(~the~)|Say Twice(~ab~)|" & \
         "-- a comment|/* another ?> */ put ~after a comment;~|" & \
         "put (it is empty) & ~;~|" & \
         "if false then get 1 else put ~on one line;~|" & \
         "?>|text <?lc put ~in a line~ ?> between <?livecode put ~two;~ ?>|<?rev put ~an older tag~ ?></html>"
   put AnswerOf("statements.lc") into tAnswer
   TestAssertIs "statements of a page", tAnswer["body"], \
         "<html>" & return & "1,2,3,five;case five;the shared constant;abab;after a comment;true;on one line;" & \
         "text in a line between two;an older tag</html>"

   -- a file that says that it is a script, and how it is written
   WritePage "script.lc", "#! livecode-server|# -*- coding: utf-8 -*-|" & \
         "set the outputTextEncoding to ~utf-8~|put ~caf" & numToCodepoint(233) & ";~|put length(~" & numToCodepoint(233) & "~)|"
   put AnswerOf("script.lc") into tAnswer
   TestAssertIs "a script without tags, in UTF-8", tAnswer["body"], textEncode("caf" & numToCodepoint(233) & ";1", "UTF-8")
end TestServerPageStatements

on TestServerPageReadsInput
   local tAnswer, tRequest
   WritePage "stdin.lc", "<?lc|" & \
         "put header ~Content-Type: text/plain~|" & \
         "read from stdin until return|put ~line=~ & word 1 to -1 of it & ~;~ & return|" & \
         "read from stdin for 3|put ~three=~ & it & ~;~ & return|" & \
         "read from stdin until eof|put ~rest=~ & it & ~;~ & return|" & \
         "put ~all=~ & $_POST_RAW & ~;~ & return|" & \
         "?>"
   put "POST" into tRequest["REQUEST_METHOD"]
   put "text/plain" into tRequest["CONTENT_TYPE"]
   put "line one" & return & "abcxyz" into tRequest["body"]
   put AnswerOf("stdin.lc", tRequest) into tAnswer
   CheckSaid "a line of what was sent", tAnswer, "line", "line one"
   CheckSaid "three characters", tAnswer, "three", "abc"
   CheckSaid "the rest", tAnswer, "rest", "xyz"
   CheckSaid "and all of it once more", tAnswer, "all", tRequest["body"]
end TestServerPageReadsInput

-- A web server for the pages to ask: it keeps each request and answers by its address
on pageServerAccept pSocket
   read from socket pSocket until crlf & crlf with message "pageServerHeaders"
end pageServerAccept

on pageServerHeaders pSocket, pData
   local tLength, tLine
   repeat for each line tLine in pData
      if tLine begins with "Content-Length:" then
         put word 2 of tLine into tLength
      end if
   end repeat
   put word 1 to 2 of pData & return after sRequests
   repeat for each line tLine in pData
      if tLine begins with "X-Page:" then
         put word 1 to -1 of tLine & return after sRequests
      end if
   end repeat
   if tLength is an integer and tLength > 0 then
      read from socket pSocket for tLength bytes with message "pageServerBody"
   else
      pageServerBody pSocket, empty
   end if
end pageServerHeaders

on pageServerBody pSocket, pData
   local tBody, tStatus, tMore
   if pData is not empty then
      put "body" && pData & return after sRequests
   end if
   put "200 OK" into tStatus
   put "hello page" into tBody
   if sRequests contains "/gone" then
      put "404 Not Found" into tStatus
      put "nothing here" into tBody
   end if
   if line -1 of sRequests is "GET /moved" then
      put "302 Found" into tStatus
      put "Location: /new" & crlf into tMore
   end if
   write "HTTP/1.1" && tStatus & crlf & tMore & "Content-Type: text/plain" & crlf & \
         "Content-Length:" && length(tBody) & crlf & "Connection: close" & crlf & crlf & tBody to socket pSocket
   close socket pSocket
end pageServerBody

on socketClosed
end socketClosed

on socketError
end socketError

-- The answer to a request for a page that asks this test's web server in turn: the page runs
-- while the server's messages come
private function AnswerWhileServing pPage, pText
   local tAnswer, tCommand, tWait
   if sPort is empty then
      accept connections on port 0 with message "pageServerAccept"
      put it into sPort
   end if
   put empty into sRequests
   replace "PORT" with sPort in pText
   WritePage pPage, pText
   put "GATEWAY_INTERFACE=CGI/1.1 REQUEST_METHOD=GET DOCUMENT_ROOT=" & Quoted(sFolder) && "PATH_TRANSLATED=" & Quoted(sFolder & slash & pPage) into tCommand
   put "(" & tCommand && Quoted(sServer) && "<" && "/dev/null" && ">" && Quoted(sFolder & "/answer") && \
         "2>" && Quoted(sFolder & "/errors") & "; echo done >" && Quoted(sFolder & "/done") & ") > /dev/null 2>&1 &" into tCommand
   delete file sFolder & "/done"
   get shell(tCommand)
   repeat with tWait = 1 to 200
      if there is a file (sFolder & "/done") then
         exit repeat
      end if
      wait 50 milliseconds with messages
   end repeat
   local tOut, tAt
   put url ("binfile:" & sFolder & "/answer") into tOut
   put byteOffset(numToByte(10) & numToByte(10), tOut) into tAt
   put byte tAt + 2 to -1 of tOut into tAnswer["body"]
   put url ("file:" & sFolder & "/errors") into tAnswer["error"]
   return tAnswer
end AnswerWhileServing

on TestServerPageOfUrls
   TestSkipIfNot "sockets"
   local tAnswer
   put AnswerWhileServing("urls.lc", "<?lc|" & \
         "put ~get=~ & url ~http://127.0.0.1:PORT/get~ & ~;~ & return|" & \
         "put ~result=~ & the result & ~;~ & return|" & \
         "set the httpHeaders to ~X-Page: one~ & return & ~X-Page: two~|" & \
         "put ~a body~ into url ~http://127.0.0.1:PORT/put~|" & \
         "put ~put=~ & the result & ~;~ & return|" & \
         "set the httpHeaders to empty|" & \
         "post ~a form~ to url ~http://127.0.0.1:PORT/post~|" & \
         "put ~post=~ & it & ~;~ & return|" & \
         "delete url ~http://127.0.0.1:PORT/delete~|" & \
         "put ~delete=~ & the result & ~;~ & return|" & \
         "get url ~http://127.0.0.1:PORT/gone~|" & \
         "put ~gone=~ & the result & ~;~ & return|" & \
         "put ~got=~ & it & ~;~ & return|" & \
         "?>") into tAnswer
   CheckSaid "a page gets a URL", tAnswer, "get", "hello page"
   CheckSaid "without an error", tAnswer, "result", empty
   CheckSaid "a page puts into a URL", tAnswer, "put", empty
   CheckSaid "a page posts to a URL", tAnswer, "post", "hello page"
   CheckSaid "a page deletes a URL", tAnswer, "delete", empty
   CheckSaid "a URL that is not there", tAnswer, "gone", "error 404"
   CheckSaid "what its server said", tAnswer, "got", "nothing here"
   TestAssertIs "what the web server was asked for", sRequests, \
         "GET /get" & return & "PUT /put" & return & "X-Page: one" & return & "X-Page: two" & return & "body a body" & return & \
         "POST /post" & return & "body a form" & return & "DELETE /delete" & return & "GET /gone" & return
   put AnswerWhileServing("moved.lc", "<?lc|" & \
         "put ~moved=~ & url ~http://127.0.0.1:PORT/moved~ & ~;~ & return|" & \
         "get url ~http://127.0.0.1:1/~|put ~refused=~ & char 1 to 5 of the result & ~;~ & return|" & \
         "get url ~gopher://127.0.0.1/~|put ~get=~ & the result & ~;~ & return|" & \
         "put 1 into url ~gopher://127.0.0.1/~|put ~put=~ & the result & ~;~ & return|" & \
         "post 1 to url ~ftp://127.0.0.1/~|put ~post=~ & the result & ~;~ & return|" & \
         "delete url ~gopher://127.0.0.1/~|put ~delete=~ & the result & ~;~ & return|" & \
         "put ~hello~ into url ~file:note.txt~|put ~file=~ & url ~file:note.txt~ & ~;~ & return|" & \
         "put numToByte(0) into url ~binfile:note.bin~|put ~binfile=~ & length(url ~binfile:note.bin~) & ~;~ & return|" & \
         "delete url ~file:note.txt~|put ~deleted=~ & (there is not a file ~note.txt~) & ~;~ & return|" & \
         "?>") into tAnswer
   CheckSaid "a page goes where a URL has moved to", tAnswer, "moved", "hello page"
   TestAssertIs "both of its addresses", sRequests, "GET /moved" & return & "GET /new" & return
   CheckSaid "a URL that no server answers", tAnswer, "refused", "error"
   CheckSaid "a page cannot get from every kind of address", tAnswer, "get", "unsupported protocol"
   CheckSaid "nor put into it", tAnswer, "put", "unsupported protocol"
   CheckSaid "nor post to it", tAnswer, "post", "unsupported protocol"
   CheckSaid "nor delete it", tAnswer, "delete", "unsupported protocol"
   CheckSaid "a file as a URL", tAnswer, "file", "hello"
   CheckSaid "a file of bytes as a URL", tAnswer, "binfile", "1"
   CheckSaid "a file that is deleted as a URL", tAnswer, "deleted", "true"
end TestServerPageOfUrls
