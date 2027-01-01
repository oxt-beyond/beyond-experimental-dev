script "CoreServerEncodedRequests"
/*
Copyright (C) 2027 OXT-Beyond contributors.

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
What a page of the server engine gets of a query whose text is encoded, of a form with a form in
it, and of a session whose id the page gives, or whose time is over; and what a page does with a
signal. The pages are run by the server engine beside this one, as a web server does (CGI).
*/

local sFolder, sServer

on TestSetup
   local tAddress
   TestSkipIfNot "platform", "Linux"
   TestSkipIfNot "shell"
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

-- What a page with this script answers. A script is written here with a | at the end of each line and a ~ for each quote.
-- pRequest has what the web server puts into the environment, and the "body" of the request. In the answer the line ends
-- are seen as \r and \n
private function AnswerTo pScript, pRequest
   local tCommand, tKey, tAnswer
   replace "|" with return in pScript
   replace "~" with quote in pScript
   put "<?lc" & return & pScript & return & "?>" into url ("binfile:" & sFolder & "/page.lc")
   put pRequest["body"] into url ("binfile:" & sFolder & "/body")
   put "GET" into pRequest["REQUEST_METHOD"]
   if pRequest["body"] is not empty then
      put "POST" into pRequest["REQUEST_METHOD"]
      put the number of bytes of pRequest["body"] into pRequest["CONTENT_LENGTH"]
   end if
   delete variable pRequest["body"]
   put "CGI/1.1" into pRequest["GATEWAY_INTERFACE"]
   put sFolder & "/page.lc" into pRequest["PATH_TRANSLATED"]
   repeat for each key tKey in pRequest
      put tKey & "=" & Quoted(pRequest[tKey]) & space after tCommand
   end repeat
   get shell("env" && tCommand && Quoted(sServer) && "<" && Quoted(sFolder & "/body") && ">" && Quoted(sFolder & "/out") && \
         "2>" && Quoted(sFolder & "/log"))
   put url ("binfile:" & sFolder & "/out") into tAnswer
   delete char 1 to offset(return & return, tAnswer) + 1 of tAnswer
   replace numToChar(13) with "\r" in tAnswer
   replace return with "\n" in tAnswer
   return tAnswer
end AnswerTo

-- (A CR goes only when it and the LF after it are the last of what was encoded and nothing stands in front that was not:
-- pages have always had it so)
on TestEncodedText
   local tCase, tRequest
   repeat for each item tCase in "+b+> b ,a%2Bb>a+b,%41%0D%0A%42>A\nB,%0D%0A>\n,x%0D%0A>x\r\n,x%0D%0Ay%0D%0A>x\ny\r\n,%0A%0D>\n\r," & \
         "%0D%0A%0D%0A>\n\r\n,100%>100,%4>,%zz1>1,%3D%26>=&"
      put "a=" & char 1 to offset(">", tCase) - 1 of tCase & "&b=2" into tRequest["QUERY_STRING"]
      TestAssertIs "a query with" && tRequest["QUERY_STRING"], AnswerTo("put $_GET[~a~] & ~/~ & $_GET[~b~]", tRequest), \
            char offset(">", tCase) + 1 to -1 of tCase & "/2"
   end repeat
end TestEncodedText

-- A form can have a part of more parts, as browsers once sent several files. Such a part is one value
on TestAFormWithMoreInOnePart
   local tRequest, tEnd, tInner
   put numToChar(13) & numToChar(10) into tEnd
   put "--inner" & tEnd & "Content-Disposition: file; filename=" & quote & "one.txt" & quote & tEnd & tEnd & "first" & tEnd & "--inner--" into tInner
   put "multipart/form-data; boundary=outer" into tRequest["CONTENT_TYPE"]
   put "--outer" & tEnd & "Content-Disposition: form-data; name=" & quote & "files" & quote & tEnd & \
         "Content-Type: multipart/mixed; boundary=inner" & tEnd & tEnd & tInner & tEnd & \
         "--outer" & tEnd & "Content-Disposition: form-data; name=" & quote & "last" & quote & tEnd & tEnd & "5" & tEnd & \
         "--outer--" & tEnd into tRequest["body"]
   replace tEnd with "\r\n" in tInner
   TestAssertIs "both parts", AnswerTo("put $_POST[~files~] & ~/~ & $_POST[~last~] & ~/~ & the number of elements of $_POST", tRequest), \
         tInner & "/5/2"
end TestAFormWithMoreInOnePart

on TestASessionOfAGivenId
   local tScript
   put "set the sessionSavePath to ~" & sFolder & "~|set the sessionId to ~given~|start session|" & \
         "add 1 to $_SESSION[~visits~]|put the sessionId & ~/~ & $_SESSION[~visits~]|stop session" into tScript
   TestAssertIs "the first visit", AnswerTo(tScript, empty), "given/1"
   TestAssertIs "the second one", AnswerTo(tScript, empty), "given/2"
   replace "given" with "other" in tScript
   TestAssertIs "of another id", AnswerTo(tScript, empty), "other/1"
end TestASessionOfAGivenId

-- Each visit keeps it for the sessionLifetime, which are seconds from then on
on TestASessionThatIsOver
   local tScript, tVisit
   put "set the sessionSavePath to ~" & sFolder & "~|set the sessionLifetime to LIFETIME|set the sessionId to ~short~|start session|" & \
         "add 1 to $_SESSION[~visits~]|put $_SESSION[~visits~]|stop session" into tScript
   repeat for each item tVisit in "3600>1,3600>2,0>3,3600>1,3600>2,0>3,0>1"
      set the itemDelimiter to ">"
      TestAssertIs "a visit that keeps it for" && item 1 of tVisit && "seconds", AnswerTo(replaceText(tScript, "LIFETIME", item 1 of tVisit), empty), item 2 of tVisit
      set the itemDelimiter to comma
   end repeat
end TestASessionThatIsOver

-- The two signals that are for users come to a page as a message. It goes on with what it does
on TestSignalsToAPage
   local tCase
   repeat for each item tCase in "USR1 1,USR2 2"
      TestAssertIs "signal" && word 1 of tCase, \
            AnswerTo("on signal pWhich|put ~signal ~ & pWhich & slash|end signal|put ~begins/~|get shell(~kill -" & word 1 of tCase & " ~ & the processId)|" & \
            "wait 50 milliseconds with messages|put ~goes on~", empty), "begins/signal" && word 2 of tCase & "/goes on"
   end repeat
end TestSignalsToAPage
