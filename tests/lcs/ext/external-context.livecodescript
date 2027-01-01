script "TestExternalContext"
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

/*
What an external of the newer kind (made with lcidlc) can ask about the script that has called
it: "me", "it", the delimiters, the value of an expression and so on. When no script has
called it, because the engine has sent the message ("send ... in 5 seconds") or because it
asks later, on its own, the engine crashed at each of these, and at "it" always. LiveCode
9.6.3 did too. The result was "it" as well.

And what it finds in an array and in arrays in it, and that a message it sends has each of its
arguments. Both crashed the engine too, by what lcidlc puts into each external.

A small external, _external-context.cpp, asks them all. It is compiled here, so this needs a
C++ compiler. What it tests is the same on every platform.
*/

local sFolder, sExternal

on TestSetup
   TestSkipIfNot "platform", "Linux"
   if the environment is "server" then
      throw "SKIP test runs a stack with -ui, which the server engine does not"
   end if
   if shell("command -v c++") is empty then
      throw "SKIP test needs a C++ compiler"
   end if

   local tOutput
   put TestMakeFolder() into sFolder
   put sFolder & "/externalcontext.so" into sExternal
   put shell("c++ -shared -fPIC -w -fvisibility=hidden -I" && \
         quote & TestGetEngineRepositoryPath() & "/lcidlc/include" & quote && \
         "-o" && quote & sExternal & quote && \
         quote & _Beside("_external-context.cpp") & quote) into tOutput
   if there is not a file sExternal then throw "the external does not compile:" && tOutput
end TestSetup

on TestTeardown
   if sFolder is not empty then TestRemoveFolder sFolder
end TestTeardown

private function _Beside pName
   local tPath
   put the effective filename of me into tPath
   set the itemDelimiter to slash
   put pName into item -1 of tPath
   return tPath
end _Beside

-- Compares each answer that _external-context.livecodescript gets when it asks as pHow says
-- with the line of pExpected that begins with the question. (With ' for each quote)
private command _AssertAnswers pHow, pExpected
   local tAnswers, tLine
   TestRunStack "-ui", _Beside("_external-context.livecodescript"), \
         quote & sExternal & quote && pHow
   put it into tAnswers
   TestAssertIs "the engine ends as it should", the result, empty
   replace quote with "'" in tAnswers
   repeat for each line tLine in pExpected
      TestAssertIs pHow && char 1 to offset(": ", tLine) - 1 of tLine, line 1 of tAnswers, tLine
      delete line 1 of tAnswers
   end repeat
   TestAssertIs pHow & ": no more than that", tAnswers, empty
end _AssertAnswers

-- What the script that has called it has set, and its variables
on TestCalledByAScript
   _AssertAnswers "call", \
         "me: stack 'ExternalContext'" & return & \
         "target: stack 'ExternalContext'" & return & \
         "defaultStack: stack 'ExternalContext'" & return & \
         "defaultCard: card id 1002" & return & \
         "object button 'Addressee' of stack 'Asks': button 'Addressee'" & return & \
         "object button 'Nobody': error 28" & return & \
         "caseSensitive: true" & return & \
         "convertOctals: true" & return & \
         "wholeMatches: true" & return & \
         "itemDelimiter: |" & return & \
         "lineDelimiter: ;" & return & \
         "columnDelimiter: +" & return & \
         "rowDelimiter: -" & return & \
         "number: 0.67" & return & \
         "result: a result" & return & \
         "it: before" & return & \
         "setIt changed: done" & return & \
         "result: a result" & return & \
         "it: changed" & return & \
         "value 2 * 3: 6.00" & return & \
         "value the short name of me: ExternalContext" & return & \
         "value 2 *: error 32" & return & \
         "value 2 * 3: 6.00" & return & \
         "do put 5 into tSet: done" & return & \
         "do get 1 div 0: error 32" & return & \
         "value tSet: 5"
end TestCalledByAScript

-- The object that the message is for has called, with the settings that every handler begins
-- with. It has no variables: "it" is the external's own, and "do" fails
private function _AnswersOfAnObject
   return "me: button 'Addressee'" & return & \
         "target: button 'Addressee'" & return & \
         "defaultStack: stack 'Asks'" & return & \
         "defaultCard: card 'First'" & return & \
         "object button 'Addressee' of stack 'Asks': button 'Addressee'" & return & \
         "object button 'Nobody': error 28" & return & \
         "caseSensitive: false" & return & \
         "convertOctals: false" & return & \
         "wholeMatches: false" & return & \
         "itemDelimiter: ," & return & \
         "lineDelimiter: character 10" & return & \
         "columnDelimiter: character 9" & return & \
         "rowDelimiter: character 10" & return & \
         "number: 0.666667" & return & \
         "it: " & return & \
         "setIt changed: done" & return & \
         "it: " & return & \
         "value 2 * 3: 6" & return & \
         "value the short name of me: Addressee" & return & \
         "value 2 *: error 32" & return & \
         "value 2 * 3: 6" & return & \
         "do put 5 into tSet: error 32" & return & \
         "do get 1 div 0: error 32" & return & \
         "value tSet: error 32"
end _AnswersOfAnObject

on TestSentByTheEngine
   _AssertAnswers "sendLater", _AnswersOfAnObject()
end TestSentByTheEngine

on TestSentByAHandlerThatTheEngineHasCalled
   _AssertAnswers "sendNow", _AnswersOfAnObject()
end TestSentByAHandlerThatTheEngineHasCalled

-- The first word is what it asks for, the second leads to the array that it asks, and the third
-- is a key of that. (Error 14: that is no array, 12: an array is no text)
on TestWhatIsInAnArray
   _AssertAnswers "arrays", \
         "count: 3" & return & \
         "count a: 2" & return & \
         "count A,B: 2" & return & \
         "count a,e: 0" & return & \
         "count z: 0" & return & \
         "count a,b,c: error 14" & return & \
         "keys: (e),a,n" & return & \
         "keys a,b: c,d" & return & \
         "keys a,e: " & return & \
         "keys n: error 14" & return & \
         "has  n: true" & return & \
         "has a b: true" & return & \
         "has a,b d: true" & return & \
         "has a,b z: false" & return & \
         "has  (e): true" & return & \
         "get  n: 5" & return & \
         "get a,b d: 2" & return & \
         "get a,b z: (nothing)" & return & \
         "get a b: error 12" & return & \
         "get  (e): accent" & return & \
         "getArray a b: {c=1 d=2}" & return & \
         "getArray a z: (nothing)" & return & \
         "getArray  n: error 14" & return & \
         "then: {a={b={c=1 d=2} e=} n=5 (e)=accent}"
end TestWhatIsInAnArray

-- One that is sent arrives at once, one that is posted when nothing else is done
on TestMessagesWithArguments
   local tArrives
   put "hello: true/5/2.5/c/native/utf8(euro)/wide(euro)/bytes/utf8(euro)/wide(euro)/" into tArrives
   _AssertAnswers "messages", \
         tArrives & return & \
         "sent: done" & return & \
         "posted: done" & return & \
         "to nobody: error 28" & return & \
         tArrives
end TestMessagesWithArguments

-- Nothing has called. (Error 23: there is no object, 3: no variable, 32: that has failed)
on TestAskedLater
   _AssertAnswers "askLater", \
         "me: error 23" & return & \
         "target: error 23" & return & \
         "defaultStack: stack 'ExternalContext'" & return & \
         "defaultCard: card id 1002" & return & \
         "object button 'Addressee' of stack 'Asks': button 'Addressee'" & return & \
         "object button 'Nobody': error 28" & return & \
         "caseSensitive: false" & return & \
         "convertOctals: false" & return & \
         "wholeMatches: false" & return & \
         "itemDelimiter: ," & return & \
         "lineDelimiter: character 10" & return & \
         "columnDelimiter: character 9" & return & \
         "rowDelimiter: character 10" & return & \
         "number: 0.666667" & return & \
         "it: error 3" & return & \
         "setIt changed: error 3" & return & \
         "it: error 3" & return & \
         "value 2 * 3: error 32" & return & \
         "value the short name of me: error 32" & return & \
         "value 2 *: error 32" & return & \
         "value 2 * 3: error 32" & return & \
         "do put 5 into tSet: error 32" & return & \
         "do get 1 div 0: error 32" & return & \
         "value tSet: error 32"
end TestAskedLater
