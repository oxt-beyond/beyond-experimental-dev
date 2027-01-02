script "ExternalContext"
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
Run by external-context.livecodescript in an engine of its own, with -ui, because a test is
itself called by a script. It asks the external, whose file is the first argument after this
file's name, all that _external-context.cpp can answer, and writes each question and its
answer to stdout, a line each. The second argument says how it asks:

  call       a handler of this stack calls the external
  sendLater  the engine sends the message to a button, as its time has come
  sendNow    a handler sends it to the button that the engine has called
  askLater   the external asks later, when none of its handlers runs

With "arrays" it asks what the external finds in an array, and with "messages" the external
sends the button messages.
*/

local sHow, sAsked

-- (With ' for each quote)
private function _Questions
   local tQuestions
   put "me/target/defaultStack/defaultCard/object button 'Addressee' of stack 'Asks'/object button 'Nobody'" & \
         "/caseSensitive/convertOctals/wholeMatches/itemDelimiter/lineDelimiter" & \
         "/columnDelimiter/rowDelimiter/number/it/setIt changed/it/value 2 * 3" & \
         "/value the short name of me/value 2 */value 2 * 3/do put 5 into tSet/do get 1 div 0" & \
         "/value tSet" into tQuestions
   -- (Without a handler that calls, the result is that of any handler before)
   if sHow is "call" then replace "/it/" with "/result/it/" in tQuestions
   replace "/" with return in tQuestions
   replace "'" with quote in tQuestions
   return tQuestions
end _Questions

private command _say pWhat
   write pWhat & return to stdout
end _say

on startUp
   -- $0 is the engine in a standalone engine, and this stack's file in the
   -- development one
   local tIndex
   repeat with tIndex = 0 to $#
      if value("$" & tIndex) ends with "_external-context.livecodescript" then exit repeat
   end repeat
   put value("$" & (tIndex + 2)) into sHow

   set the externals of the templateStack to value("$" & (tIndex + 1))
   create invisible stack "Asks"
   start using it
   set the defaultStack to "Asks"
   set the name of this card to "First"
   create button "Addressee"
   if sHow is "arrays" then
      _AskArrays
      quit 0
   end if
   if sHow is "messages" then
      _AskMessages
      exit startUp
   end if

   put 0 into sAsked
   send "askNext" to me in 0 milliseconds
end startUp

-- The answer to the last question, and then the next one
on askNext
   local tQuestion, tWhat, tText, tAnswer
   if sAsked > 0 then
      put xtFound() into tAnswer
      if length(tAnswer) is 1 and charToNum(tAnswer) < 33 then
         put "character" && charToNum(tAnswer) into tAnswer
      end if
      _say line sAsked of _Questions() & ":" && tAnswer
   end if
   add 1 to sAsked
   put line sAsked of _Questions() into tQuestion
   if tQuestion is empty then quit 0
   put word 1 of tQuestion into tWhat
   put word 2 to -1 of tQuestion into tText

   switch sHow
      case "call"
         _Call tWhat, tText
         break
      case "sendLater"
         send "xtAsk tWhat, tText" to button "Addressee" of stack "Asks" in 0 milliseconds
         break
      case "sendNow"
         send "xtAsk tWhat, tText" to button "Addressee" of stack "Asks"
         break
      case "askLater"
         xtLater tWhat, tText
         break
   end switch
   send "askNext" to me in 5 milliseconds
end askNext

private command _AskArrays
   local tArray, tAccent, tQuestions, tQuestion, tAnswer
   put numToCodepoint(233) into tAccent
   put 1 into tArray["a"]["b"]["c"]
   put 2 into tArray["a"]["b"]["d"]
   put empty into tArray["a"]["e"]
   put 5 into tArray["n"]
   put "accent" into tArray[tAccent]
   put "count/count a/count A,B/count a,e/count z/count a,b,c/keys/keys a,b/keys a,e/keys n" & \
         "/has  n/has a b/has a,b d/has a,b z/has  (e)/get  n/get a,b d/get a,b z/get a b/get  (e)" & \
         "/getArray a b/getArray a z/getArray  n" into tQuestions
   replace "/" with return in tQuestions
   repeat for each line tQuestion in tQuestions
      set the itemDelimiter to space
      put xtArray(tArray, item 1 of tQuestion, item 2 of tQuestion, \
            replaceText(item 3 of tQuestion, "^\(e\)$", tAccent)) into tAnswer
      if tAnswer is an array then
         put _Shown(tAnswer) into tAnswer
      else if item 1 of tQuestion is "getArray" then
         put xtFound() into tAnswer
      else if item 1 of tQuestion is "keys" then
         replace tAccent with "(e)" in tAnswer
         set the itemDelimiter to comma
         sort items of tAnswer
      end if
      _say tQuestion & ":" && tAnswer
   end repeat
   _say "then:" && _Shown(tArray)
end _AskArrays

private function _Shown pValue
   local tShown, tKey, tKeys
   if pValue is not an array then return pValue
   put the keys of pValue into tKeys
   sort lines of tKeys
   repeat for each line tKey in tKeys
      put tKey & "=" & _Shown(pValue[tKey]) & space after tShown
   end repeat
   replace numToCodepoint(233) with "(e)" in tShown
   return "{" & word 1 to -1 of tShown & "}"
end _Shown

private command _AskMessages
   set the script of button "Addressee" of stack "Asks" to "on hello" & return & \
         "local tAll, tIndex" & return & \
         "repeat with tIndex = 1 to the paramCount" & return & \
         "put param(tIndex) & slash after tAll" & return & \
         "end repeat" & return & \
         "replace numToCodepoint(8364) with " & quote & "(euro)" & quote & " in tAll" & return & \
         "write " & quote & "hello: " & quote & " & tAll & return to stdout" & return & \
         "end hello"
   xtSend the long id of button "Addressee" of stack "Asks", "send"
   _say "sent:" && xtFound()
   xtSend the long id of button "Addressee" of stack "Asks", "post"
   _say "posted:" && xtFound()
   xtSend "button" && quote & "Nobody" & quote, "send"
   _say "to nobody:" && xtFound()
   send "quitNow" to me in 200 milliseconds
end _AskMessages

on quitNow
   quit 0
end quitNow

private command _GiveResult
   return "a result"
end _GiveResult

-- (Variables that stay: a question may be about what the one before has changed)
local tSet, sIt
private command _Call pWhat, pText
   set the caseSensitive to true
   set the convertOctals to true
   set the wholeMatches to true
   set the itemDelimiter to "|"
   set the lineDelimiter to ";"
   set the columnDelimiter to "+"
   set the rowDelimiter to "-"
   set the numberFormat to "0.00"
   if sIt is empty then put "before" into sIt
   _GiveResult
   get sIt
   xtAsk pWhat, pText
   put it into sIt
end _Call

on errorDialog pError
   _say "error:" && item 1 of line 1 of pError
end errorDialog
